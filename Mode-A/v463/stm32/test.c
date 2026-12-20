#define HOST_TEST
#include "stream.c"
#include <assert.h>
#include <stdio.h>
#include <string.h>
void run(uint8_t *rgb,Match *m,int c){memcpy(M.rgb,rgb,sizeof M.rgb);step(c);*m=M.hit;}
int state(int i){
 int data[]={M.mode,M.angle,M.tracking,M.result,M.steps,M.misses};
 return data[i];
}
static void hit(int x){M.hit=(Match){80,x-10,20,20,85,75,80};decide();assert(M.angle>=70&&M.angle<=110);}
int main(void){
 initialize();M.mode=3;
 hit(12);assert(!M.tracking);hit(12);assert(M.tracking&&M.angle==96);
 hit(18);hit(24);hit(28);hit(31);assert(M.result==CENTERED);
 int start=M.angle;hit(42);assert(M.angle<start);
 for(int i=0;i<10;i++)hit(45);
 assert(M.angle==70&&M.result==LIMIT);
 for(int i=0;i<2;i++){M.hit.score=0;decide();assert(M.tracking&&M.result==MISSING);}
 decide();assert(M.mode==3&&!M.tracking&&M.result==RESCAN);
 hit(15);hit(15);assert(M.tracking);
 step('X');assert(M.mode==0&&!M.tracking);
 step('H');assert(M.angle==90);
 M.mode=3;
 for(int i=0;i<45;i++){M.hit.score=0;decide();}
 assert(M.result==TIMEOUT&&!M.mode);
 for(int target=72;target<=108;target+=3){
  for(int gain=6;gain<=18;gain+=2){
   initialize();M.mode=3;
   for(int j=0;j<30;j++){
    int x=30+(M.angle-target)*gain/10;
    if(x<8||x>52){M.hit.score=0;decide();}else hit(x);
    if(M.result==CENTERED)break;
   }
   assert(M.result==CENTERED);
  }
 }
 puts("91 simulated closed loops OK; limit, misses, reacquisition, timeout, stop, home OK");
}
