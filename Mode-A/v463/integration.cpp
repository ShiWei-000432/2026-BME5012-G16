#include "radio/lease.h"
#include <cassert>
#include <cstdio>
extern "C" {
void boardInit();
void boardByte(unsigned b);
void boardFrame(int center);
int boardMode();
int angle();
int tracked();
}
void deliver(char c){
 if(c){boardByte(0xa5);boardByte(c);boardByte(255^c);}
}
int main(){
 for(char c='1';c<='3';++c)for(int fault=0;fault<5;fault++){
  boardInit();Lease l;
  deliver('T');boardFrame(30);
  assert(l.request(c,44,1,20,20,0,true,0,1));
  for(unsigned t=0;t<1200;t+=100){
   unsigned seq=20+t/100;
   l.renew(44,seq,seq,t);
   deliver(l.poll(t,true,false,boardMode()));
   boardFrame(t<600?30:22);
  }
  assert(boardMode()==c-'0'&&tracked()&&angle()>90);
  for(unsigned t=1200;t<=3400;t+=100){
   if(fault==4&&t==1200)assert(l.request('X',44,1,0,0,t,false,boardMode(),1));
   char op=l.poll(t,fault!=1,fault==2&&t==1200,boardMode());
   if(fault!=3)deliver(op);
   deliver('?');boardFrame(38);
   if(fault==1||fault==2||fault==4)assert(!boardMode());
   if(fault==3&&t>=1900)assert(!boardMode());
   if(t>=2700)assert(!boardMode());
  }
  int parked=angle();
  for(int n=0;n<10;n++){deliver('K');boardFrame(20);assert(!boardMode()&&angle()==parked);}
 }
 puts("15 cross-board cases PASS: page silence, camera stale, Wi-Fi loss, UART control loss, explicit stop; no restart");
}
