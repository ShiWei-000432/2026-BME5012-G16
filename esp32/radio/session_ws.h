#pragma once
#include "session.h"
static Admission admission;
static esp_err_t admit(httpd_req_t* r){
 char origin[64]={},hdr[8]={};
 if(httpd_req_get_hdr_value_str(r,"Origin",origin,sizeof origin)!=ESP_OK||
    strcmp(origin,"http://192.168.4.1")||
    httpd_req_get_hdr_value_str(r,"X-Cup",hdr,sizeof hdr)!=ESP_OK||strcmp(hdr,"3"))
  return httpd_resp_send_err(r,HTTPD_403_FORBIDDEN,"Origin");
 xSemaphoreTake(admissionLock,portMAX_DELAY);
 auto& slot=admission.issue(millis());
 esp_fill_random(slot.bytes,sizeof slot.bytes);
 xSemaphoreGive(admissionLock);
 httpd_resp_set_hdr(r,"Cache-Control","no-store");
 httpd_resp_set_type(r,"application/octet-stream");
 return httpd_resp_send(r,(const char*)slot.bytes,sizeof slot.bytes);
}
static esp_err_t socket43(httpd_req_t* r){
 // IDF 5.5.5 handles the upgrade itself. Only incoming frames reach this handler.
 httpd_ws_frame_t in={};uint8_t data[17]={};in.payload=data;
 if(httpd_ws_recv_frame(r,&in,sizeof data)!=ESP_OK||in.type!=HTTPD_WS_TYPE_BINARY)return ESP_FAIL;
 auto* flow=static_cast<Flow*>(r->sess_ctx);
 if(!flow){
  xSemaphoreTake(admissionLock,portMAX_DELAY);
  bool ok=admission.accept(data,in.len,millis());
  xSemaphoreGive(admissionLock);
  if(!ok)return ESP_FAIL;
  int on=1;setsockopt(httpd_req_to_sockfd(r),IPPROTO_TCP,TCP_NODELAY,&on,sizeof on);
  r->sess_ctx=new(std::nothrow) Flow;
  r->free_ctx=releaseFlow;
  return r->sess_ctx?ESP_OK:ESP_FAIL;
 }
 if(in.len!=4)return ESP_FAIL;
 uint32_t id;memcpy(&id,data,4);
 if(!flow->confirm(id,millis()))return ESP_FAIL;
 ++ackCount;return ESP_OK;
}
