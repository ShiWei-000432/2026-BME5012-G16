#include "radio/compact.h"
#include <cassert>
#include <cstdio>
int main(){
 uint8_t src[9630]={},dst[4830]={};
 for(int p=0;p<65536;p+=4800){
  for(int i=0;i<4800;i++){src[30+i*2]=(i+p)>>8;src[31+i*2]=i+p;}
  assert(compact(dst,src,9630)==4830);
  for(int i=0;i<4800;i++){
   unsigned v=(i+p)&65535;
   assert(dst[i+30]==((v>>13)*32+((v>>8)&7)*4+((v>>3)&3)));
  }
 }
 assert(compact(dst,src,2430)==2430&&!memcmp(dst,src,2430));
 puts("65536 colors, tracking data PASS");
}
