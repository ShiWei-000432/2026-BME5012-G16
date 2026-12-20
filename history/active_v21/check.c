#define HOST_TEST
#include "stream.c"
#include <string.h>
void run(uint8_t *rgb,Match *m,int c){
 memcpy(M.rgb,rgb,sizeof M.rgb);
 step(c);*m=M.hit;
}
int state(int i){
 int data[]={M.mode,M.pos,M.steps,M.result,M.count,M.best};
 return data[i];
}
