#pragma once
#include "lease.h"
static Lease lease;
static unsigned observedLoss=0;
static uint32_t number46(httpd_req_t*r,const char *key){
 char buf[16]={};
 if(httpd_req_get_hdr_value_str(r,key,buf,sizeof buf)!=ESP_OK)return 0;
 return strtoul(buf,nullptr,10);
}
static bool usable46(uint32_t now){return latest.size&&now-latest.stamp<800;}
static esp_err_t command46(httpd_req_t*r){
 char op[4]={},origin[64]={},host[40]={};
 if(httpd_req_get_hdr_value_str(r,"X-Cup",op,sizeof op)!=ESP_OK||!op[0]||op[1]||
    httpd_req_get_hdr_value_str(r,"Origin",origin,sizeof origin)!=ESP_OK||strcmp(origin,"http://192.168.4.1")||
    httpd_req_get_hdr_value_str(r,"Host",host,sizeof host)!=ESP_OK||strcmp(host,"192.168.4.1"))
   return httpd_resp_send_err(r,HTTPD_403_FORBIDDEN,"origin");
 uint32_t id=number46(r,"X-Page"),v=number46(r,"X-Version"),ref=number46(r,"X-Frame");
 xSemaphoreTake(lock46,portMAX_DELAY);
 uint32_t now=millis();
 bool ok=lease.request(op[0],id,v,ref,latest.seq,now,usable46(now)&&observedLoss==leaves.load(),
   latest.data[9],latest.data[11]);
 xSemaphoreGive(lock46);
 if(!ok)httpd_resp_set_status(r,"409 Conflict");
 return httpd_resp_sendstr(r,ok?"accepted":"rejected");
}
static void guard46(){
 xSemaphoreTake(lock46,portMAX_DELAY);
 unsigned l=leaves.load();
 char c=lease.poll(millis(),usable46(millis()),observedLoss!=l,latest.data[9]);
 observedLoss=l;
 xSemaphoreGive(lock46);
 if(c){const uint8_t msg[]={0xa5,(uint8_t)c,(uint8_t)~c};Serial1.write(msg,3);}
}
