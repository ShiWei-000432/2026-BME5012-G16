#pragma once
#include <esp_wifi.h>
#include "link.h"
static LinkStats linkStats;
static void onRadio(WiFiEvent_t event,WiFiEventInfo_t info){
 switch(event){
 case ARDUINO_EVENT_WIFI_AP_START: linkStats.up();break;
 case ARDUINO_EVENT_WIFI_AP_STOP: linkStats.stopped();break;
 case ARDUINO_EVENT_WIFI_AP_STACONNECTED: ++linkStats.joins;break;
 case ARDUINO_EVENT_WIFI_AP_STADISCONNECTED:
  linkStats.departed(info.wifi_ap_stadisconnected.reason);break;
 default:break;
 }
}
static void tuneRadio(){
 esp_wifi_set_bandwidth(WIFI_IF_AP,WIFI_BW_HT20);
 esp_wifi_set_ps(WIFI_PS_NONE);
}
static void maintainAP(){
 // Never reset a functioning AP when a phone leaves or a browser closes.
 if(!linkStats.retry(millis())||!linkStats.down.load())return;
 if(esp_wifi_start()==ESP_OK)tuneRadio();
}
