#define HOST_TEST
#include "stream.c"
#include <stdio.h>
#include <string.h>
#include <assert.h>
static int wire(int c){
 int op=receiveByte(0,165);
 op=receiveByte(op,c);
 return receiveByte(op,c^255);
}
static void cmd(int c){
 if(M.link)M.link--;
 step(selectCommand(0,wire(c)));
 if(!M.mode)M.directOwner=0;
 assert(M.angle>=70&&M.angle<=110);
}
// Synthetic cup-shaped striped object, fixed height in portrait coordinates.
static void render(int center){
 memset(M.rgb,22,sizeof M.rgb);
 for(int y=0;y<40;y++)for(int x=0;x<20;x++){
  int u=center-10+x;
  if(u<0||u>=60||x<y/15||x>=20-y/15)continue;
  uint8_t *p=M.rgb+3*((y+22)*60+u);
  p[0]=210-x*5;p[1]=y<5||y>33?190:55;p[2]=y%10<3?180:65;
 }
}
int main(){
 for(int k=1;k<=3;k++){
  initialize();render(30);cmd('T');assert(M.count==1);
  cmd('A');assert(M.count==2);
  cmd('0'+k);cmd('K');assert(M.tracking&&M.mode==k);
  cmd('K');assert(M.result==CENTERED);
  render(22);cmd('K');assert(M.angle>90);
  render(30);cmd('K');render(38);cmd('K');assert(M.angle<94);
  render(22);cmd('K');
  for(int j=0;j<5&&(!M.tracking||M.misses||M.x>25);j++)cmd('K');
  assert(M.tracking&&!M.misses&&M.x<26);
  render(-100);for(int j=0;j<3;j++)cmd('K');
  assert(M.result==RESCAN&&!M.tracking&&M.mode==k);
  const int origin=M.pos;for(int j=0;j<8;j++){cmd('K');if(k==2)assert(M.pos==(origin+1+j)%9);}
  assert(M.steps==8);
  render(30);cmd('K');cmd('K');assert(M.tracking);
  for(int j=0;j<8;j++)cmd('?');
  assert(!M.mode&&!M.tracking);
  cmd('K');assert(!M.mode);
  cmd('H');assert(M.angle==90);
  render(-100);cmd('0'+k);for(int j=1;j<45;j++)cmd('K');
  assert(!M.mode&&M.result==TIMEOUT);
  assert(selectCommand('X',wire('3'))=='X');
  printf("strategy %d: teach, append, center, follow, lost, rescan, reacquire, heartbeat expiry, budget PASS\n",k);
 }
 return 0;
}
