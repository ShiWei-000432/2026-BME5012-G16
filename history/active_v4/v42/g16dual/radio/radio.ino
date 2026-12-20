#include <WiFi.h>
#include <WebServer.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLE2902.h>
#include "protocol.h"
#include "page.h"
#include "direct.h"
#include <Preferences.h>
static Preferences prefs;
static Direct direct;
static uint32_t lastDirect,rxTime;
static bool linked=false;
static void uartCommand(uint8_t c){
 uint8_t msg[]={0xa5,c,(uint8_t)~c};
 Serial1.write(msg,3);
}

static WebServer http(80);
static Parser parser;
static uint8_t latest[20000];
static size_t length;
static uint32_t lastFrame, lastByte;
static bool ap=false;
static BLECharacteristic *statusChar;
static QueueHandle_t commands;
static volatile uint32_t armTime=0;
static volatile bool restartAdv=false;
static bool fresh(){return length&&millis()-lastFrame<4500;}
static bool armed(){return armTime&&millis()-armTime<60000;}
class OnWrite:public BLECharacteristicCallbacks{
 void onWrite(BLECharacteristic *ch) override{
  auto v=ch->getValue();
  if(v.length()!=1||!armed())return;
  char c=v[0];if(allowed(c))xQueueSend(commands,&c,0);
 }
};
class ServerEvents:public BLEServerCallbacks{
 void onDisconnect(BLEServer*) override{restartAdv=true;}
};
static void enableBle(){
 BLEDevice::init("2026-BME5012-G16");
 auto server=BLEDevice::createServer();
 server->setCallbacks(new ServerEvents());
 auto svc=server->createService("ac180000-4f53-4323-a5bf-ba1501010101");
 statusChar=svc->createCharacteristic("ac180001-4f53-4323-a5bf-ba1501010101",BLECharacteristic::PROPERTY_READ|BLECharacteristic::PROPERTY_NOTIFY);
 statusChar->addDescriptor(new BLE2902());
 auto control=svc->createCharacteristic("ac180002-4f53-4323-a5bf-ba1501010101",BLECharacteristic::PROPERTY_WRITE);
 control->setCallbacks(new OnWrite());
 svc->start();
 auto adv=BLEDevice::getAdvertising();
 adv->addServiceUUID(svc->getUUID());adv->setScanResponse(true);adv->start();
}
static void tell(char c){
 if(fresh()&&linked&&allowed(c))uartCommand(c);
}
static uint32_t webSeq;
static void enableWeb(){
 const char *headers[]={"X-Cup"};
 http.collectHeaders(headers,1);
 http.on("/",HTTP_GET,[]{http.sendHeader("Cache-Control","no-store");http.send_P(200,"text/html; charset=utf-8",PAGE);});
 http.on("/data",HTTP_GET,[]{
  http.sendHeader("Cache-Control","no-store");
  if(!fresh()||!linked){http.send(503,"text/plain","No UART frame");return;}
  http.sendHeader("X-Frame",String(webSeq));
  if(http.hasArg("prev")&&http.arg("prev")==String(webSeq)){http.send(204);return;}
  http.send_P(200,"application/octet-stream",(const char*)latest,length);
 });
 http.on("/cmd",HTTP_POST,[]{
  String arg=http.arg("c");
  if(!fresh()||!linked){http.send(503);return;}
  if(http.header("X-Cup")!="3"||arg.length()!=1){http.send(403);return;}
  if(arg[0]=='B')armTime=millis();
  else if(allowed(arg[0]))tell(arg[0]);
  else{http.send(400);return;}
  http.send(204);
 });
 http.begin();
}
static bool startAP(const char *key){
 WiFi.mode(WIFI_AP);
 if(!WiFi.softAP("2026-BME5012-G16",key,6,0,3))return false;
 enableWeb();
 return true;
}
static SemaphoreHandle_t frameLock;
static uint8_t inbox[9630];
static size_t inboxLen;
static uint32_t stamp,seq,seen;
static void receiveTask(void*){
 for(;;){

 
 if(direct.n&&millis()-rxTime>150)direct.n=0;
 for(int i=0;i<12000&&Serial1.available();i++){
  rxTime=millis();
  if(!direct.put(Serial1.read()))continue;
  xSemaphoreTake(frameLock,portMAX_DELAY);
  inboxLen=direct.limit-1;
  memcpy(inbox,direct.body+1,inboxLen);
  stamp=millis();++seq;
  xSemaphoreGive(frameLock);
 }
 delay(1);
 }
}
static void readDirect(){
 xSemaphoreTake(frameLock,portMAX_DELAY);
 if(seen!=seq){
  seen=seq;webSeq=seen;
  memcpy(latest,inbox,inboxLen);
  length=inboxLen;lastFrame=lastDirect=stamp;linked=true;
 }
 xSemaphoreGive(frameLock);
 if(linked&&millis()-lastDirect>3500){linked=false;length=0;armTime=0;}
}
void setup(){
 Serial1.setRxBufferSize(32768);
 Serial1.begin(1000000,SERIAL_8N1,5,6);
 frameLock=xSemaphoreCreateMutex();
 if(!frameLock||xTaskCreatePinnedToCore(receiveTask,"cupRX",4096,nullptr,3,nullptr,1)!=pdPASS)abort();
 commands=xQueueCreate(4,sizeof(char));
 WiFi.persistent(false);
 enableBle();
 prefs.begin("cup-v4",false);
 if(prefs.isKey("ap"))ap=startAP(prefs.getString("ap","").c_str());
 if(!ap){Serial.setRxBufferSize(4096);Serial.begin(115200);}
}
void loop(){
 static uint32_t hello=0,notify=0;
 static bool handshake=false;
 static uint32_t heartbeat=0;
 if(millis()-heartbeat>=450){uartCommand('?');heartbeat=millis();}
 readDirect();
 if(!ap){
 if(!Serial){handshake=false;if(!linked){length=0;armTime=0;}}
 if(Serial&&!handshake&&millis()-hello>2500){
  Serial.println(ap?"CUP4 CONFIGURED":"CUP4 READY");hello=millis();
 }
 if(parser.n&&millis()-lastByte>1000)parser.n=0;
 for(int i=0;i<4096&&Serial.available();i++){
  lastByte=millis();
  if(!parser.put(Serial.read()))continue;
  handshake=true;
  if(parser.kind=='P'){
   parser.buf[parser.len]=0;
   if(!ap){
    ap=startAP((char*)parser.buf);
    if(ap&&prefs.putString("ap",(char*)parser.buf)==0)Serial.println("CUP4 VOLATILE");
   }
   memset(parser.buf,0,parser.len);
   Serial.println(ap?"CUP4 AP":"CUP4 FAIL");
  }else if(!linked&&!memcmp(parser.buf+30,"\x89PNG\r\n\x1a\n",8)){
   length=parser.len;memcpy(latest,parser.buf,length);lastFrame=millis();
  }
 }
 }
 if(ap)http.handleClient();
 if(restartAdv){restartAdv=false;BLEDevice::startAdvertising();}
 if(armTime&&!armed())armTime=0;
 char c;
 if(xQueueReceive(commands,&c,0)&&armed())tell(c);
 if(millis()-notify>=750){
  notify=millis();
  char msg[21]="OFFLINE";
  if(fresh())snprintf(msg,sizeof msg,"A%03u S%03u R%02u B%u",latest[25],latest[5],latest[4],armed()?1:0);
  statusChar->setValue((uint8_t*)msg,strlen(msg));statusChar->notify();
 }
 delay(1);
}
