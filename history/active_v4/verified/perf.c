#include "test.c"
int count_scan(int local){
 windows=0;
 scan(M.rgb,M.refs,M.count,&M.tmp,&M.hit,local?M.x:0,local?M.y:0,local?M.width:0);
 return windows;
}
int score(void){return M.hit.score;}
