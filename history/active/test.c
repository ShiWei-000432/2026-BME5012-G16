#define HOST_TEST
#include "stream.c"
#include <assert.h>
int main(void){
 initialize();
 command('T');assert(!M.ready);
 for(int i=0;i<256;i++)M.obs[i]=i;
 command('T');assert(M.ready&&similarity()==100);
 for(int a='1';a<='3';a++){
  command(a);while(M.mode){assert(M.pos>=0&&M.pos<=4);observe(10);}
  assert(M.result==3&&M.steps<=15);
  command(a);while(M.mode) observe(90);
  assert(M.result==2);
 }
 command('H');command('3');observe(10);assert(M.pos!=2);
 observe(80);int p=M.pos;observe(79);assert(M.result==2&&p==M.pos);
}
