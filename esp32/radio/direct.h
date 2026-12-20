#pragma once
#include <stdint.h>
struct Direct {
 uint8_t body[9631],a=0,b=0;
 unsigned bad=0,n=0,limit=0;
 bool put(uint8_t v){
  if(n<4){n=v=="CUP4"[n]?n+1:(v=='C');return false;}
  if(n==4){
   if(v!=60&&v!=30){n=0;return false;}
   limit=31+(v==60?9600:2400);a=b=0;
  }
  if(n-4<limit){body[n++-4]=v;a+=v;b+=a;return false;}
  if(n-4==limit){if(v!=a){bad++;n=0;}else n++;return false;}
  n=0;if(v!=b)bad++;return v==b;
 }
};
