#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <new>
#include <cstring>
#include <cstdio>
using esp_err_t=int;
enum {ESP_OK,ESP_FAIL,HTTPD_403_FORBIDDEN,IPPROTO_TCP,TCP_NODELAY,HTTPD_WS_TYPE_BINARY};
struct httpd_req_t {void* sess_ctx=nullptr; void (*free_ctx)(void*)=nullptr;bool local=true;uint8_t buf[17];size_t len=0;};
struct httpd_ws_frame_t{uint8_t* payload;int type;size_t len;};
int httpd_req_get_hdr_value_str(httpd_req_t*r,const char*k,char*out,size_t n){snprintf(out,n,"%s",*k=='X'?"3":r->local?"http://192.168.4.1":"bad");return ESP_OK;}
int httpd_resp_send_err(httpd_req_t*,int,const char*){return ESP_FAIL;}
uint32_t now=0;uint32_t millis(){return now;}
void esp_fill_random(void*p,size_t n){arc4random_buf(p,n);}
void httpd_resp_set_hdr(httpd_req_t*,const char*,const char*){}
void httpd_resp_set_type(httpd_req_t*,const char*){}
int httpd_resp_send(httpd_req_t*r,const char*p,size_t n){memcpy(r->buf,p,n);r->len=n;return ESP_OK;}
int httpd_req_to_sockfd(httpd_req_t*){return 1;}
void setsockopt(int,int,int,int*,size_t){}
int httpd_ws_recv_frame(httpd_req_t*r,httpd_ws_frame_t*f,size_t cap){assert(r->len<=cap);memcpy(f->payload,r->buf,r->len);f->len=r->len;f->type=HTTPD_WS_TYPE_BINARY;return ESP_OK;}
#include "radio/session.h"
void releaseFlow(void*p){delete static_cast<Flow*>(p);}
int admissionLock,portMAX_DELAY,ackCount;
void xSemaphoreTake(int,int){}
void xSemaphoreGive(int){}
#include "radio/session_ws.h"
int main(){
 httpd_req_t h,ws,other;
 h.local=false;assert(admit(&h)==ESP_FAIL);
 h.local=true;assert(admit(&h)==ESP_OK);
 ws.len=h.len;memcpy(ws.buf,h.buf,h.len);other=ws;
 assert(!ws.sess_ctx&&socket43(&ws)==ESP_OK&&ws.sess_ctx);
 assert(socket43(&other)==ESP_FAIL);
 auto f=(Flow*)ws.sess_ctx;
 assert(f->ready(1));f->sent(1,now);
 now+=32;ws.len=4;uint32_t id=1;memcpy(ws.buf,&id,4);
 assert(socket43(&ws)==ESP_OK&&f->ready(2)&&f->rtt==32);
 ws.free_ctx(ws.sess_ctx);
 assert(admit(&other)==ESP_OK);now+=11000;assert(socket43(&other)==ESP_FAIL);
 puts("IDF-style no GET callback: first message, ACK, origin, replay, expiry PASS");
}
