#pragma once
#include <stdint.h>
#include <string.h>
struct Flow {
 uint32_t sentAt=0,id=0;
 uint16_t rtt=0;
 bool waiting=false,started=false;
 bool ready(uint32_t n) const {return !waiting&&(!started||id!=n);}
 void sent(uint32_t n,uint32_t now){started=waiting=true;id=n;sentAt=now;}
 bool confirm(uint32_t n,uint32_t now){
  if(!waiting||id!=n)return false;
  uint32_t elapsed=now-sentAt;
  rtt=elapsed>65535?65535:elapsed;
  waiting=false;
  return true;
 }
 bool expired(uint32_t now) const {return waiting&&now-sentAt>4000;}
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
