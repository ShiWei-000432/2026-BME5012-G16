#include <algorithm>
#include <cassert>
#include <vector>
#include <cstdio>
#include <atomic>
#include "radio/direct.h"
#include "radio/flow.h"
std::vector<uint8_t> wire;
unsigned at=0,now=0,seq=0,stamp=0,rxTime=0;
int frameLock,portMAX_DELAY,inboxLen;
std::atomic<unsigned> badFrames;
uint8_t inbox[9630];Direct direct;Rate rate;
unsigned millis(){return now;}
void xSemaphoreTake(int,int){}
void xSemaphoreGive(int){}
struct Port{size_t read(uint8_t*p,size_t n){
 size_t k=std::min({wire.size()-at,n,1ul+(at%512)});
 if(!k)return 0;
 memcpy(p,wire.data()+at,k);at+=k;now=at/100;return k;
}}Serial1;
void delay(int){if(at==wire.size())throw 1;}
static void receiveTask(void*){
 uint8_t block[512];
 for(;;){
  for(int k=0;k<24;k++){
   size_t count=Serial1.read(block,sizeof block);
   if(!count)break;
   uint32_t now=millis();
   if(direct.n&&now-rxTime>180){direct.n=0;direct.bad++;}
   rxTime=now;
   for(size_t i=0;i<count;i++){
    if(!direct.put(block[i]))continue;
    xSemaphoreTake(frameLock,portMAX_DELAY);
    inboxLen=direct.limit-1;
    memcpy(inbox,direct.body+1,inboxLen);
    stamp=millis();++seq;rate.frame(stamp);
    xSemaphoreGive(frameLock);
   }
   badFrames.store(direct.bad);
  }
  delay(1);
 }
}
int main(){
 for(int i=0;i<100;i++){
  int len=i%2?2430:9630;
  wire.insert(wire.end(),{'C','U','P','4'});
  uint8_t a=i%2?30:60,b=a;wire.push_back(a);
  for(int j=0;j<len;j++){wire.push_back(i);a+=i;b+=a;}
  wire.push_back(a);wire.push_back(i%10?b:b^1);
 }
 try{receiveTask(nullptr);}catch(int){}
 assert(seq==90&&badFrames==10&&inboxLen==2430&&inbox[2429]==99);
 printf("receiver: %u bytes, %u good, %u rejected, recovered last frame PASS\n",at,seq,badFrames.load());
}
