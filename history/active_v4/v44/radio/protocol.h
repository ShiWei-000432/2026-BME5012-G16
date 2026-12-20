#pragma once
#include <stdint.h>
#include <stddef.h>
// Binary packets: CUP3 | type | little-endian payload length | payload.
// P: transient user-supplied AP settings; F: 30 telemetry bytes + upright PNG.
struct Parser{
 uint8_t buf[20000],kind=0;
 unsigned n=0,len=0;
 bool put(uint8_t b){
  if(n<4){n=b=="CUP3"[n]?n+1:(b=='C');return false;}
  if(n==4){kind=b;n++;return false;}
  if(n==5){len=b;n++;return false;}
  if(n==6){
   len+=256u*b;
   if(!((kind=='F'&&len>38&&len<=sizeof buf)||(kind=='P'&&len>=12&&len<=63))){n=0;return false;}
   n++;return false;
  }
  buf[n++-7]=b;
  if(n==len+7){n=0;return true;}
  return false;
 }
};
static inline bool allowed(char c){
 return c=='3'||c=='T'||c=='A'||c=='H'||c=='X';
}
