#pragma once
#include <stdint.h>
// Only a new, recent frame echoed by the originating page renews motion.
struct Lease {
 uint32_t owner=0,version=1,ack=0,tick=0,last=0,issued=0;
 unsigned stops=0;
 char pending=0;
 bool seenMotion=false;
 void stop(){version++;owner=0;pending=0;stops=3;seenMotion=false;}
 void expire(uint32_t now,bool fresh,bool lost){
  if((owner||pending)&&(lost||!fresh||(owner&&now-tick>=1600)||(pending&&now-issued>=450)))stop();
  if(lost)version++;
 }
 bool request(char c,uint32_t id,uint32_t v,uint32_t ref,uint32_t seq,uint32_t now,bool fresh,int mode,int count){
  if(c=='X'){stop();return true;}
  bool run=c>='1'&&c<='3';
  if(!id||!fresh||v!=version||seq-ref>4||mode||owner||pending||stops)return false;
  if(run?!count:!(c=='A'||c=='T'||c=='H'))return false;
  if(c=='A'&&count>=3)return false;
  pending=c;issued=now;version++;
  if(run){owner=id;tick=now;ack=seq;seenMotion=false;}
  return true;
 }
 void renew(uint32_t id,uint32_t ref,uint32_t seq,uint32_t now){
  if(owner&&id==owner&&now-tick<1600&&int32_t(ref-ack)>0&&seq-ref<=4){
   ack=ref;tick=now;
  }
 }
 char poll(uint32_t now,bool fresh,bool lost,int mode){
  expire(now,fresh,lost);
  if(stops){if(stops==3||now-last>=160){--stops;last=now;return 'X';}return 0;}
  if(pending){char c=pending;pending=0;last=now;return c;}
  if(owner){
   if(mode)seenMotion=true;
   else if(seenMotion||now-issued>1100){owner=0;version++;seenMotion=false;return 0;}
   if(now-last>=180){last=now;return 'K';}
  }
  return 0;
 }
};
