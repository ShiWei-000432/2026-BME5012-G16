#pragma once
#include "flow.h"
// HTTP and WS handlers run serially on the HTTP server task.
struct Admission {
 struct Slot {uint8_t bytes[16];uint32_t time;bool valid;};
 Slot slots[6]={};unsigned next=0;
 Slot& issue(uint32_t now){
  auto& s=slots[next++%6];s.valid=true;s.time=now;return s;
 }
 bool accept(const uint8_t* data,size_t len,uint32_t now){
  if(len!=16)return false;
  for(auto& s:slots)if(s.valid&&now-s.time<10000&&!memcmp(data,s.bytes,16)){
   s.valid=false;return true;
  }
  return false;
 }
};
