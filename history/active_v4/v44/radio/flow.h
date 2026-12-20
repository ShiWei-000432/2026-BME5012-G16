#pragma once
#include <stdint.h>
#include <string.h>
struct Flow {
 struct Pending{uint32_t id,at;};
 Pending q[2]={};
 uint32_t id=0;
 uint16_t rtt=0;
 uint8_t used=0;
 bool started=false;
 bool ready(uint32_t n)const{return used<(rtt>400?1:2)&&(!started||id!=n);}
 void sent(uint32_t n,uint32_t now){if(!ready(n))return;started=true;id=n;q[used++]={n,now};}
 bool confirm(uint32_t n,uint32_t now){
  if(!used||q[0].id!=n)return false;
  uint32_t elapsed=now-q[0].at;
  rtt=elapsed>65535?65535:elapsed;
  if(--used)q[0]=q[1];
  return true;
 }
 bool expired(uint32_t now)const{return used&&now-q[0].at>4000;}
};
struct Rate {
 uint32_t start=0,count=0;
 uint16_t tenths=0;
 void frame(uint32_t now){
  if(!count){start=now;count=1;return;}
  uint32_t dt=now-start;
  if(dt>=2000){tenths=(count*10000u+dt/2)/dt;start=now;count=1;}
  else ++count;
 }
};
inline void header43(uint8_t* out,uint32_t seq,uint16_t fps,uint16_t rtt){
 memcpy(out,&seq,4);memcpy(out+4,&fps,2);memcpy(out+6,&rtt,2);
}
