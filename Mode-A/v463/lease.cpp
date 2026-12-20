#include "radio/lease.h"
#include <cassert>
#include <cstdio>
int main(){
 for(char c='1';c<='3';c++){
  Lease l;
  assert(!l.request(c,7,1,10,10,0,true,0,0));
  assert(!l.request(c,7,1,1,10,0,true,0,1));
  assert(l.request(c,7,1,10,10,0,true,0,1));
  assert(l.poll(1,true,false,0)==c);
  l.renew(8,11,11,400);l.renew(7,10,11,500);assert(l.tick==0);
  l.renew(7,12,12,600);assert(l.tick==600);
  assert(l.poll(650,true,false,c-'0')=='K');
  assert(l.poll(2200,true,false,c-'0')=='X');
  assert(!l.owner);l.renew(7,12,12,2201);assert(!l.owner);
  assert(l.poll(2400,true,false,0)=='X'&&l.poll(2600,true,false,0)=='X');
  assert(!l.request(c,7,1,12,12,2700,true,0,1));
  assert(l.request(c,7,l.version,12,12,2800,true,0,1));
  assert(l.poll(2801,true,true,0)=='X');
 }
 Lease l;
 assert(l.request('3',8,1,15,15,0xfffffff0,true,0,1));
 assert(l.poll(0,true,false,0)=='3');
 assert(l.poll(1,false,false,3)=='X');
 Lease p;assert(p.request('H',7,1,5,5,0,true,0,1));
 assert(p.request('X',8,0,0,0,1,false,3,0)&&p.poll(1,false,false,3)=='X');
 puts("owner, replay, stop priority, stale frame, Wi-Fi leave, wraparound PASS");
}
