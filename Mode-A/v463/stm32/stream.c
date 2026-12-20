// OV7725: RGB565 high byte first. Match the current preview's D4/D5 LUT.
#include <stdint.h>
static inline unsigned swap45(unsigned v) {
    return v ^ ((((v >> 4) ^ (v >> 5)) & 1u) * 0x30u);
}
#include "quality.h"
// Keep the original DMA image intact for ST-Link snapshots.
void reduce_frame(uint8_t *frame, uint8_t *out) {
    unsigned n=0;
    for (unsigned y=0; y<240; y+=4) {
        int flip[4];for(int j=0;j<4;j++)flip[j]=phase(frame+640*(y+j));
        for (unsigned x=0; x<320; x+=4) {
            unsigned r=8,g=8,b=8; // round to nearest after averaging 16 pixels
            for (unsigned j=0; j<4; ++j) {
                const uint8_t *p=frame+2*((y+j)*320+x);
                for (unsigned i=0; i<8; i+=2) {
                    unsigned rgb=(swap45(p[i+flip[j]])<<8)|swap45(p[i+1-flip[j]]);
                    r+=rgb>>11;
                    g+=(rgb>>5)&63;
                    b+=rgb&31;
                }
            }
            unsigned avg=((r>>4)<<11)|((g>>4)<<5)|(b>>4);
            // Keep original wire bit order for compatibility with camera_preview.py.
            out[n++]=(uint8_t)swap45(avg>>8);
            out[n++]=(uint8_t)swap45(avg&255);
        }
    }
}
#include "core.h"
typedef struct {
 Patch refs[3],tmp;
 uint8_t rgb[80*60*3];
 Match hit;
 int pos,count,result,mode,steps,seed,last,x,y,best,bestpos;
 unsigned rx,link,seq,directOwner;
 int tracking,misses,rounds,confirm,angle;
 int rejected;
 int visits[9],sum[9],width;
} Memory;
#ifdef HOST_TEST
static Memory M;
#else
#define M (*(Memory*)0x24030000)
#define REG(a) (*(volatile uint32_t*)(a))
#endif
_Static_assert(sizeof(M)<65536,"scratch space");
static void clear_search(void){
 M.steps=M.mode=M.result=M.best=0;M.last=-1;M.bestpos=M.pos;
 for(int i=0;i<9;i++)M.visits[i]=M.sum[i]=0;
}
#include "ownership.h"
#ifndef HOST_TEST
#include "serial3.h"
#endif
void initialize(void){
 M.rejected=0;M.rx=M.link=M.seq=M.directOwner=0;
#ifndef HOST_TEST
 init3();
#endif
M.angle=90;M.tracking=M.misses=M.rounds=M.confirm=0;M.pos=4;M.count=0;M.seed=17;clear_search();}
static int choose(void){
 static const uint8_t order[]={4,2,6,0,8,1,3,5,7};
 if(M.mode==1){M.seed=(M.seed*25173+13849)&65535;return M.seed%9;}
 if(M.mode==2)return (M.pos+1)%9;
 int next=4,top=-9999;
 for(int k=0;k<9;k++){
  int i=order[k],n=M.visits[i];
  int value=n?M.sum[i]/n-10*n:(i%2?60:85);
  if(!n && i%2 && delta(i-M.bestpos)==1 && M.best>=45)value+=30;
  // Prefer a nearby direction on ties to reduce servo travel.
  value=10*value-delta(i-M.pos);
  if(value>top){top=value;next=i;}
 }
 return next;
}
#include "control.h"
#include "guard.h"
static void step(int c){
 // One-shot Mac USB command, idle only. No queued moves, no autonomous continuation.
 if(c>=0xB0&&c<=0xD8){
  if(!M.mode&&!M.link&&!corrupt()){
   int goal=70+c-0xB0;
   if(delta(goal-M.angle)<=6)aim(goal);
  }
  return;
 }
 if(c!='X'&&c!='H'&&corrupt()){
  M.hit=(Match){0};M.confirm=0;M.last=-1;
  if(++M.rejected>=6){clear_search();reset_tracking();M.rejected=0;}
  return;
 }
 M.rejected=0;
 if(c=='T'||c=='A'||c=='X'||c=='H'||(c>='1'&&c<='3'))reset_tracking();
 if(c=='X'||c=='H'){clear_search();if(c=='H')aim(90);}
 if(c=='T'||c=='A'){
  clear_search();
  sample(&M.tmp,M.rgb,20,22,20);
  if(M.tmp.energy<160)M.result=4;
  else if(c=='A'&&M.count==3)M.result=5;
  else{
   if(c=='T')M.count=0;
   sample(&M.refs[M.count++],M.rgb,20,22,20);M.result=1;
  }
 }
 if(c>='1'&&c<='3'&&M.count){clear_search();M.mode=c-'0';}
 // No idle matching while the phone has the link. Keep templates for the next command.
 if(M.link&&!M.mode){M.hit=(Match){0};return;}
 // Prefer the previous target, fall back to full search after a miss.
 int local=M.tracking&&!M.misses;
 scan(M.rgb,M.refs,M.count,&M.tmp,&M.hit,local?M.x:0,local?M.y:0,local?M.width:0);
 decide();
}
#ifndef HOST_TEST
typedef int (*Write)(const uint8_t*,unsigned);
__attribute__((section(".entry"))) void preview(void){
 uint8_t *f=(uint8_t*)0x24000000,*out=f+153600;
 Write send=(Write)0x08001dc5;
 reduce_frame(f,out);
 for(int j=0;j<60;j++)for(int i=0;i<80;i++){
  int k=2*(80*j+i),p=(swap45(out[k])<<8)|swap45(out[k+1]);
  int r=p>>11,g=(p>>5)&63,b=p&31;
  uint8_t *v=M.rgb+3*(60*i+59-j);
  v[0]=(r<<3)|(r>>2);v[1]=(g<<2)|(g>>4);v[2]=(b<<3)|(b>>2);
 }
 int pos=M.pos,angle=M.angle;
 int c=(REG(0x4001101c)&32)?(REG(0x40011024)&255):0;
 REG(0x40011020)=15;
 if(M.link)M.link--;
 int wireless=direct_command();
 c=selectCommand(c,wireless);
 step(c);
 if(!M.mode)M.directOwner=0;
 REG(0x40000034)=1500+(M.angle-90)*100/9;
 uint8_t info[34]={'A','S','V','3',pos,M.mode,M.steps,M.count,M.result,M.hit.score,M.pos,
 M.hit.x,M.hit.y,M.hit.w,M.hit.ncc,M.hit.color,M.hit.edge,M.best,M.bestpos};
 for(int i=0;i<9;i++)info[19+i]=M.visits[i];
 static const uint8_t header[]={'O','V','F','2',80,0,60,0,0x81,0x25,0,0,0};
 info[28]=angle;info[29]=M.angle;info[30]=M.tracking;info[31]=M.misses;
 info[32]=M.rounds;info[33]=M.confirm;
 // Stream continuously to XIAO. Preserve occasional USB telemetry.
 transmit3(info,out,M.mode!=0);
 if(M.link && (++M.seq%6)!=0)return;
 send(info,sizeof info);
 if(M.link||M.mode){
  // Decimate after recognition. In-place writes stay behind the input cursor.
  for(int j=0;j<30;j++)for(int i=0;i<40;i++){
   int d=2*(40*j+i),src=2*(160*j+2*i);
   out[d]=out[src];out[d+1]=out[src+1];
  }
  static const uint8_t small[]={'O','V','F','2',40,0,30,0,0x61,9,0,0,0};
  if(send(small,sizeof small))send(out,2400);
  return;
 }
 if(send(header,sizeof header))send(out,9600);
}
#endif
#ifndef HOST_TEST
#include <stddef.h>
void *memset(void *p,int v,size_t n){
 volatile unsigned char *d=p;
 while(n--)*d++=(unsigned char)v;
 return p;
}
#endif
