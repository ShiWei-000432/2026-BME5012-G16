#define main simulated
#include "sim.c"
#undef main
int main(void){
 initialize();render(30);step('T');step('3');
 M.tracking=1;
 for(int i=0;i<4800;i++){
  M.rgb[3*i]=i/60%2?255:0;M.rgb[3*i+1]=0;M.rgb[3*i+2]=255-M.rgb[3*i];
 }
 assert(corrupt());
 for(int i=0;i<5;i++){step(0);assert(M.tracking&&M.misses==0&&M.angle==90);}
 step(0);assert(!M.mode&&!M.tracking);
 step(201);assert(M.angle==90);
 render(30);step(201);assert(M.angle==95);
 step(176);assert(M.angle==95);
 M.link=2;step(196);assert(M.angle==95);
 M.link=0;M.mode=3;step(196);assert(M.angle==95);
 step('X');for(int i=0;i<20;i++)step(0);assert(M.angle==95&&!M.mode);
 puts("bad-frame hold/stop, bounds, ownership, idle PASS");
}
