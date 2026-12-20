#pragma once
#include <atomic>
#include <stdint.h>
struct LinkStats {
 std::atomic<uint32_t> starts{0},stops{0},joins{0},leaves{0},reason{0},attempts{0};
 std::atomic<bool> down{false};
 void up(){++starts;down=false;}
 void stopped(){++stops;down=true;}
 void departed(uint32_t why){reason=why;++leaves;}
 uint32_t lastTry=0,delayMs=1500;
 bool pending=false;
 bool retry(uint32_t now){
  if(!down.load()){pending=false;delayMs=1500;return false;}
  if(!pending){pending=true;lastTry=now;return false;}
  if(now-lastTry<delayMs)return false;
  lastTry=now;++attempts;
  delayMs=delayMs>=15000?30000:delayMs*2;
  return true;
 }
};
