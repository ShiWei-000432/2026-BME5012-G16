// pos indexes the closest 5 degree search bin. angle is the actual command.
enum {IDLE,TAUGHT,FOUND,TIMEOUT,FLAT,FULL,CENTERING,CENTERED,MISSING,RESCAN,LIMIT};
static int clamp(int a,int lo,int hi){return a<lo?lo:a>hi?hi:a;}
static void aim(int a){
 M.angle=clamp(a,70,110);
 M.pos=(M.angle-70+2)/5;
}
static void reset_tracking(void){
 M.tracking=M.misses=M.rounds=M.confirm=0;
}
static void follow(int valid,int x,int y){
 if(!valid){
  M.confirm=0;
  M.result=MISSING;
  if(++M.misses>=3){
   M.tracking=0;M.misses=0;
   int mode=M.mode;clear_search();
   M.mode=mode;M.result=RESCAN;
  }
  return;
 }
 M.misses=0;M.y=y;M.x=x;M.width=M.hit.w;
 int error=30-x;
 if(delta(error)<=3){
  if(M.confirm<2)M.confirm++;
  M.result=M.confirm==2?CENTERED:CENTERING;return;
 }
 M.confirm=0;
 int step_size=clamp((delta(error)+1)/2,2,6);
 int prev=M.angle;
 aim(prev+(error>0?step_size:-step_size));
 M.result=M.angle==prev?LIMIT:CENTERING;
}
static void decide(void){
 if(!M.mode)return;
 int i=M.pos,q=M.hit.score,x=M.hit.x+M.hit.w/2,y=M.hit.y+M.hit.w;
 int candidate=q>=60 && M.hit.ncc>=55 && M.hit.color>=40;
 if(M.tracking){
  // Hysteresis for a previously confirmed target. Reject sudden identity jumps.
  int stable=delta(x-M.x)<=17 && delta(y-M.y)<=10 && delta(M.hit.w-M.width)<=6;
  follow(stable&&(candidate||(q>=56&&M.hit.ncc>=58&&M.hit.color>=40)),x,y);
  return;
 }
 M.steps++;M.sum[i]+=q;M.visits[i]++;
 if(q>M.best){M.best=q;M.bestpos=i;}
 if(candidate&&M.last==i&&delta(x-M.x)<=4&&delta(y-M.y)<=5&&delta(M.hit.w-M.width)<=4){
  // All three policies share confirmation, tracking and loss handling.
  M.tracking=1;M.confirm=M.rounds=0;follow(1,x,y);return;
 }
 if(M.steps>=15){
  if(M.rounds<2){int mode=M.mode;M.rounds++;clear_search();M.mode=mode;M.result=RESCAN;}
  else{M.mode=0;M.result=TIMEOUT;}
  return;
 }
 if(candidate&&M.last!=i){M.last=i;M.x=x;M.y=y;M.width=M.hit.w;return;}
 M.last=-1;aim(70+5*choose());
}
