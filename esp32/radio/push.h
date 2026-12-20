#pragma once
#include "flow.h"
#include <atomic>
#include <lwip/sockets.h>
#include <lwip/tcp.h>
static httpd_handle_t web=nullptr;
static std::atomic<bool> queued(false);
static QueueHandle_t webCommands;
static std::atomic<bool> stopRequested(false);
#include "compact.h"
static uint8_t packet[4838],backupPacket[4838];
static std::atomic<uint32_t> ackCount{0},sendErrors{0},healthHits{0};
static SemaphoreHandle_t admissionLock;
static httpd_handle_t controlHttp=nullptr;
static Rate rate;
static esp_err_t homepage(httpd_req_t* r){
 httpd_resp_set_hdr(r,"Cache-Control","no-store");
 httpd_resp_set_type(r,"text/html; charset=utf-8");
 return httpd_resp_send(r,PAGE,HTTPD_RESP_USE_STRLEN);
}
static void releaseFlow(void* p){delete static_cast<Flow*>(p);}
#include <esp_random.h>
#include "session_ws.h"
static esp_err_t snapshot(httpd_req_t* r){
 char hdr[8]={};
 if(httpd_req_get_hdr_value_str(r,"X-Cup",hdr,sizeof hdr)!=ESP_OK||strcmp(hdr,"3"))
  return httpd_resp_send_err(r,HTTPD_403_FORBIDDEN,"Origin");
 httpd_resp_set_hdr(r,"Cache-Control","no-store");
 size_t n=0;
 xSemaphoreTake(frameLock,portMAX_DELAY);
 if(inboxLen&&millis()-stamp<3500){
  header43(backupPacket,seq,rate.tenths,0);n=compact(backupPacket+8,inbox,inboxLen)+8;
 }
 xSemaphoreGive(frameLock);
 if(!n){httpd_resp_set_status(r,"503 Offline");return httpd_resp_sendstr(r,"Offline");}
 httpd_resp_set_type(r,"application/octet-stream");return httpd_resp_send(r,(const char*)backupPacket,n);
}
// HTTP POST remains independent of image acknowledgements.
static esp_err_t command43(httpd_req_t* r){
 char hdr[8]={},query[16]={};
 if(httpd_req_get_hdr_value_str(r,"X-Cup",hdr,sizeof hdr)!=ESP_OK||strcmp(hdr,"3")||
    httpd_req_get_url_query_str(r,query,sizeof query)!=ESP_OK||strlen(query)!=3||
    strncmp(query,"c=",2)||(!allowed(query[2])&&query[2]!='B'))
  return httpd_resp_send_err(r,HTTPD_403_FORBIDDEN,"Rejected");
 char c=query[2];
 xSemaphoreTake(frameLock,portMAX_DELAY);
 bool current=inboxLen&&millis()-stamp<3500;
 xSemaphoreGive(frameLock);
 if(c=='X')stopRequested=true;
 else if(!current||xQueueSend(webCommands,&c,0)!=pdTRUE){
  httpd_resp_set_status(r,"503 Unavailable");return httpd_resp_sendstr(r,"Offline or busy");
 }
 httpd_resp_set_status(r,"204 No Content");return httpd_resp_send(r,nullptr,0);
}
static void pushWork(void*){
 int fds[8];size_t n=8;
 if(httpd_get_client_list(web,&n,fds)==ESP_OK){
  for(size_t i=0;i<n;i++){
   int fd=fds[i];
   if(httpd_ws_get_fd_info(web,fd)!=HTTPD_WS_CLIENT_WEBSOCKET)continue;
   auto* f=static_cast<Flow*>(httpd_sess_get_ctx(web,fd));
   if(!f)continue;
   if(f->expired(millis())){httpd_sess_trigger_close(web,fd);continue;}
   size_t len=0;uint32_t id=0;
   xSemaphoreTake(frameLock,portMAX_DELAY);
   if(inboxLen&&millis()-stamp<3500&&f->ready(seq)){
    id=seq;len=inboxLen;
    header43(packet,id,rate.tenths,f->rtt);
    len=compact(packet+8,inbox,len);
   }
   xSemaphoreGive(frameLock);
   if(!len)continue;
   httpd_ws_frame_t out={};out.type=HTTPD_WS_TYPE_BINARY;out.payload=packet;out.len=len+8;
   f->sent(id,millis());
   if(httpd_ws_send_frame_async(web,fd,&out)!=ESP_OK){++sendErrors;httpd_sess_trigger_close(web,fd);}
  }
 }
 queued=false;
}
static esp_err_t health(httpd_req_t* r){
 ++healthHits;
 char b[232];
 xSemaphoreTake(frameLock,portMAX_DELAY);
 uint32_t id=seq,age=millis()-stamp;
 xSemaphoreGive(frameLock);
 snprintf(b,sizeof b,"[%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu]",(unsigned long)id,(unsigned long)age,
  (unsigned long)overflows.load(),(unsigned long)lineErrors.load(),(unsigned long)badFrames.load(),
  (unsigned long)linkStats.starts.load(),(unsigned long)linkStats.stops.load(),
  (unsigned long)linkStats.joins.load(),(unsigned long)linkStats.leaves.load(),
  (unsigned long)linkStats.reason.load(),(unsigned long)linkStats.attempts.load(),
  (unsigned long)(millis()/1000));
 httpd_resp_set_hdr(r,"Cache-Control","no-store");
 httpd_resp_set_type(r,"application/json");return httpd_resp_sendstr(r,b);
}
static void enableWeb(){
 webCommands=xQueueCreate(4,sizeof(char));
 httpd_config_t cfg=HTTPD_DEFAULT_CONFIG();
 cfg.stack_size=6144;cfg.max_open_sockets=4;cfg.lru_purge_enable=true;
 cfg.send_wait_timeout=1;cfg.recv_wait_timeout=1;
 admissionLock=xSemaphoreCreateMutex();
 if(!webCommands||!admissionLock||httpd_start(&controlHttp,&cfg)!=ESP_OK)abort();
 cfg.server_port=81;cfg.ctrl_port++;cfg.max_open_sockets=3;
 if(httpd_start(&web,&cfg)!=ESP_OK)abort();
 httpd_uri_t stats={};
 stats.uri="/health";stats.method=HTTP_GET;stats.handler=health;
 ESP_ERROR_CHECK(httpd_register_uri_handler(controlHttp,&stats));
 httpd_uri_t init={},snap={};
 init.uri="/open";init.method=HTTP_POST;init.handler=admit;
 snap.uri="/frame";snap.method=HTTP_GET;snap.handler=snapshot;
 ESP_ERROR_CHECK(httpd_register_uri_handler(controlHttp,&init));
 ESP_ERROR_CHECK(httpd_register_uri_handler(controlHttp,&snap));
 httpd_uri_t page={},ws={},cmd={};
 page.uri="/";page.method=HTTP_GET;page.handler=homepage;
 ws.uri="/live";ws.method=HTTP_GET;ws.handler=socket43;ws.is_websocket=true;
 cmd.uri="/cmd";cmd.method=HTTP_POST;cmd.handler=command43;
 ESP_ERROR_CHECK(httpd_register_uri_handler(controlHttp,&page));
 ESP_ERROR_CHECK(httpd_register_uri_handler(web,&ws));
 ESP_ERROR_CHECK(httpd_register_uri_handler(controlHttp,&cmd));
}
static void service43(){
 static uint32_t tick=0;
 if(millis()-tick>=20&&!queued.exchange(true)){
  tick=millis();
  if(httpd_queue_work(web,pushWork,nullptr)!=ESP_OK)queued=false;
 }
 char c;
 if(stopRequested.exchange(false)){
  xQueueReset(webCommands);xQueueReset(commands);uartCommand('X');return;
 }
 if(xQueueReceive(webCommands,&c,0)&&linked&&fresh()){
  if(c=='B')armTime=millis();else tell(c);
 }
}
