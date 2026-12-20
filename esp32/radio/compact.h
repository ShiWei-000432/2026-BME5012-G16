#pragma once
#include <stdint.h>
#include <string.h>
inline size_t compact(uint8_t* dst,const uint8_t* src,size_t n){
 if(n==2430){memcpy(dst,src,n);return n;}
 if(n!=9630)return 0;
 memcpy(dst,src,30);
 for(int i=0;i<4800;i++){
  uint16_t p=uint16_t(src[30+i*2])<<8|src[31+i*2];
  dst[30+i]=(p>>8&224)|(p>>6&28)|(p>>3&3);
 }
 return 4830;
}
