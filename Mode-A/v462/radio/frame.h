#pragma once
#include "direct.h"
#include "compact.h"
struct Preview {
 uint32_t seq=0,stamp=0,base=0,total=0,rx=0;
 uint8_t data[4838]={};size_t size=0;
 void accept(const Direct &d,uint32_t now){
  if(!size||now-stamp>1500){base=now;total=seq+1;rx=0;}
  stamp=now;++seq;
  if(now-base>=1500){rx=(seq-total)*10000u/(now-base);base=now;total=seq;}
  size=8+compact(data+8,d.body+1,d.limit-1);
  for(int i=0;i<4;i++)data[i]=seq>>(8*i);
  data[4]=rx;data[5]=rx>>8;data[6]=d.body[0];data[7]=1;
 }
 bool live(uint32_t now)const{return size&&now-stamp<1500;}
};
