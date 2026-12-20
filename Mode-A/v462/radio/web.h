#pragma once
#include <esp_http_server.h>
#include "frame.h"
#include "page.h"
static std::atomic<unsigned> confirms{0},requests{0};
static Direct parser;
static Preview latest;
static SemaphoreHandle_t lock46;
static std::atomic<unsigned> sent{0},errors{0},bad{0},rxcount{0},rate10{0};
static httpd_handle_t server=nullptr;
static bool serialReady=false;
#include "command.h"
static void receive46(){
 static uint32_t last=0;
 uint8_t block[512];
 for(int j=0;j<24;j++){
  size_t n=Serial1.read(block,sizeof block);
  if(!n)return;
  uint32_t now=millis();
  if(parser.n&&now-last>180){parser.n=0;parser.bad++;}
  last=now;
  for(size_t i=0;i<n;i++)if(parser.put(block[i])){
   xSemaphoreTake(lock46,portMAX_DELAY);
   latest.accept(parser,now);rxcount=latest.seq;rate10=latest.rx;
   xSemaphoreGive(lock46);
  }
  bad=parser.bad;
 }
}
static esp_err_t frame46(httpd_req_t*r){
 static uint8_t reply[4838]; // Single HTTP worker. Never hold the frame lock while sending.
 char buf[16]={};
 bool has=httpd_req_get_hdr_value_str(r,"X-Frame",buf,sizeof buf)==ESP_OK;
 uint32_t prev=strtoul(buf,nullptr,10);
 uint32_t id=number46(r,"X-Page");
 ++requests;
 static uint32_t acknowledged=0;
 if(has&&prev!=acknowledged){++confirms;acknowledged=prev;}
 httpd_resp_set_hdr(r,"Cache-Control","no-store");
 xSemaphoreTake(lock46,portMAX_DELAY);
 uint32_t now=millis();
 bool ok=latest.live(now);
 if(has&&usable46(now))lease.renew(id,prev,latest.seq,now);
 uint32_t version=lease.version;
 size_t n=ok&&(!has||prev!=latest.seq)?latest.size:0;
 if(n)memcpy(reply,latest.data,n);
 xSemaphoreGive(lock46);
 char ver[16];snprintf(ver,sizeof ver,"%u",(unsigned)version);
 httpd_resp_set_hdr(r,"X-Version",ver);
 if(!n){
  httpd_resp_set_status(r,ok?"204 No Content":"503 Service Unavailable");
  return httpd_resp_send(r,nullptr,0);
 }
 httpd_resp_set_type(r,"application/octet-stream");
 auto result=httpd_resp_send(r,(char*)reply,n);
 if(result==ESP_OK)++sent;
 return result;
}
static esp_err_t root46(httpd_req_t*r){
 httpd_resp_set_type(r,"text/html; charset=utf-8");
 httpd_resp_set_hdr(r,"Cache-Control","no-store");
 return httpd_resp_send(r,page46,sizeof(page46)-1);
}
static bool open46(){
 httpd_config_t cfg=HTTPD_DEFAULT_CONFIG();
 cfg.max_open_sockets=5;cfg.lru_purge_enable=true;cfg.send_wait_timeout=1;cfg.recv_wait_timeout=2;
 if(httpd_start(&server,&cfg)!=ESP_OK){server=nullptr;return false;}
 httpd_uri_t home={},image={};
 home.uri="/";home.handler=root46;home.method=HTTP_GET;
 image.uri="/frame";image.handler=frame46;image.method=HTTP_GET;
 httpd_uri_t cmd={};cmd.uri="/cmd";cmd.method=HTTP_POST;cmd.handler=command46;
 if(httpd_register_uri_handler(server,&cmd)||httpd_register_uri_handler(server,&home)||httpd_register_uri_handler(server,&image)){
  httpd_stop(server);server=nullptr;return false;
 }
 return true;
}
static void service46(){
 static uint32_t retry=0,hb=0;
 uint32_t now=millis();
 if(!server&&now-retry>=1000){
  retry=now;
  if(WiFi.softAPgetStationNum()&&!open46())++errors;
 }
 if(!server)return;
 if(!serialReady){
  Serial1.setRxBufferSize(32768);
  Serial1.begin(1000000,SERIAL_8N1,5,6);
  Serial1.setRxFIFOFull(32);
  Serial1.onReceiveError([](hardwareSerial_error_t){++errors;});
  serialReady=true;
 }
 if(now-hb>=450){
  hb=now;
  const uint8_t heartbeat[]={0xa5,'?',0xc0};
  Serial1.write(heartbeat,3);
 }
 receive46();guard46();
}
