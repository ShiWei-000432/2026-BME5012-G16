#include <WiFi.h>
#include <Preferences.h>
#include <esp_system.h>
#include <atomic>
static std::atomic<unsigned> joins{0},leases{0},leaves{0},reason{0},starts{0},stops{0};
static bool ready=false;
static void events(WiFiEvent_t e, WiFiEventInfo_t i){
 switch(e){
 case ARDUINO_EVENT_WIFI_AP_START: ++starts;break;
 case ARDUINO_EVENT_WIFI_AP_STOP: ++stops;break;
 case ARDUINO_EVENT_WIFI_AP_STACONNECTED: ++joins;break;
 case ARDUINO_EVENT_WIFI_AP_STAIPASSIGNED: ++leases;break;
 case ARDUINO_EVENT_WIFI_AP_STADISCONNECTED: ++leaves;reason=i.wifi_ap_stadisconnected.reason;break;
 default:break;
 }
}
#include "web.h"
void setup(){
 Serial.begin(115200);
 WiFi.persistent(false);
 WiFi.onEvent(events);
 Preferences cfg;
 if(!cfg.begin("cup-v4",true))return;
 String saved=cfg.getString("ap","");
 cfg.end();
 if(saved.length()<12||saved.length()>63)return;
 ready=WiFi.mode(WIFI_AP)&&WiFi.softAP("2026-BME5012-G16",saved.c_str(),6,0,3,false,WIFI_AUTH_WPA2_PSK,WIFI_CIPHER_TYPE_CCMP);
}
void loop(){
 static uint32_t last=0;
 if(ready){
  if(!lock46){lease.version=esp_random()|1u;lock46=xSemaphoreCreateMutex();}
  if(lock46)service46();
 }
 if(millis()-last>=1000){
  last=millis();
  if(Serial&&Serial.availableForWrite()>=96)
   Serial.printf("V462 %lu %d %d %u %u %u %u %u %u %u %d %u %u %u %u %u %u %u\n",
    (unsigned long)(last/1000),(int)esp_reset_reason(),(int)ready,starts.load(),stops.load(),joins.load(),leases.load(),
    leaves.load(),reason.load(),ready?(unsigned)WiFi.softAPgetStationNum():0u,server!=nullptr,rxcount.load(),
    rate10.load(),sent.load(),bad.load(),errors.load(),requests.load(),confirms.load());
 }
 delay(1);
}
