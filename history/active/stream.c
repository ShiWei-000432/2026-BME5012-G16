// OV7725: RGB565 high byte first. Match the current preview's D4/D5 LUT.
#include <stdint.h>
static inline unsigned swap45(unsigned v) {
    return v ^ ((((v >> 4) ^ (v >> 5)) & 1u) * 0x30u);
}
// Keep the original DMA image intact for ST-Link snapshots.
void reduce_frame(uint8_t *frame, uint8_t *out) {
    unsigned n=0;
    for (unsigned y=0; y<240; y+=4) {
        for (unsigned x=0; x<320; x+=4) {
            unsigned r=8,g=8,b=8; // round to nearest after averaging 16 pixels
            for (unsigned j=0; j<4; ++j) {
                const uint8_t *p=frame+2*((y+j)*320+x);
                for (unsigned i=0; i<8; i+=2) {
                    unsigned rgb=(swap45(p[i])<<8)|swap45(p[i+1]);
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
typedef int (*Write)(const uint8_t*,unsigned);
void transmit(uint8_t *frame, Write send) {
    // OVF2, 80x60, payload 9601 bytes including method 0 (uncompressed).
    static const uint8_t header[]={'O','V','F','2',80,0,60,0,0x81,0x25,0,0,0};
    uint8_t *out=frame+153600;
    reduce_frame(frame,out);
    if (send(header,sizeof header)) send(out,9600);
}
// Servo positions in degrees. RAM is allocated above the QVGA DMA buffer.
typedef struct {
 int mode,pos,steps,ready,result,seed;
 int n[5],sum[5],hits[5];
 int ref[256],obs[256];
} Memory;
#ifndef HOST_TEST
#define M (*(Memory*)0x24030000)
#define REG(a) (*(volatile uint32_t*)(a))
#else
Memory M;
#endif
void initialize(void) {
 M.pos=2; M.mode=M.steps=M.ready=M.result=0; M.seed=17;
 for(int i=0;i<5;i++) M.n[i]=M.sum[i]=M.hits[i]=0;
}
static int absval(int a){return a<0?-a:a;}
static int similarity(void){
 int err=0,contrast=0,mean=0;
 for(int i=0;i<256;i++) mean+=M.ref[i];
 for(int i=0;i<256;i++){
  contrast+=absval(M.ref[i]-mean/256);
  err+=absval(M.ref[i]-M.obs[i]);
 }
 if(contrast<256*8)return -1;
 int loss=err*60/contrast;
 return loss>=100?0:100-loss;
}
static int choose(void){
 if(M.mode==1){
  M.seed=(M.seed*25173+13849)&65535;
  return M.seed%5;
 }
 if(M.mode==2)return (M.pos+1)%5;
 int best=-1,priority=-10000;
 for(int i=0;i<5;i++){
  int n=M.n[i],avg=n?M.sum[i]/n:0;
  int uncertainty=100-absval(avg-75);
  int p=n?(avg+uncertainty)/(n+1):78;
  if(n==1 && avg>=65)p+=20;
  if(n>=3)continue;
  if(p>priority){priority=p;best=i;}
 }
 return best;
}
static void command(int c){
 if(c=='X'||c=='H'){M.mode=0;M.result=0;if(c=='H')M.pos=2;}
 if(c=='T'){
  for(int i=0;i<256;i++)M.ref[i]=M.obs[i];
  M.ready=similarity()>=0; M.mode=0; M.result=M.ready?1:4;
 }
 if(c>='1'&&c<='3'&&M.ready){
  M.steps=0;M.mode=c-'0';M.result=0;
  for(int i=0;i<5;i++)M.n[i]=M.sum[i]=M.hits[i]=0;
 }
}
static void observe(int score){
 if(!M.mode)return;
 int i=M.pos;
 M.steps++; M.n[i]++; M.sum[i]+=score;
 if(score>=75)M.hits[i]++;
 if(M.hits[i]>=2 && M.sum[i]>=70*M.n[i]){
  M.result=2;M.mode=0;return;
 }
 int next=choose();
 if(next<0||M.steps>=15){M.mode=0;M.result=3;return;}
 M.pos=next;
}
#ifndef HOST_TEST
__attribute__((section(".entry"))) void preview(void){
 uint8_t *f=(uint8_t*)0x24000000;
 Write send=(Write)0x08001dc5;
 // Central 128 x 128 region -> 16 x 16 luminance samples.
 for(int y=0;y<16;y++)for(int x=0;x<16;x++){
  int acc=0;
  for(int j=0;j<8;j++)for(int k=0;k<8;k++){
   int i=2*((56+8*y+j)*320+96+8*x+k);
   unsigned p=(swap45(f[i])<<8)|swap45(f[i+1]);
   acc+=2*(p>>11)+2*((p>>5)&63)+2*(p&31);
  }
  M.obs[y*16+x]=acc/64;
 }
 int pos=M.pos;
 int c=(REG(0x4001101c)&32)?(REG(0x40011024)&255):0;
 REG(0x40011020)=15;
 command(c);
 int score=M.ready?similarity():0;
 observe(score);
 REG(0x40000034)=1500+(M.pos-2)*111;
 uint8_t info[]={'A','S','V','1',pos,M.mode,M.steps,M.ready,M.result,score,M.pos,
 M.n[0],M.n[1],M.n[2],M.n[3],M.n[4]};
 send(info,sizeof info);
 transmit(f,send);
}
#endif
