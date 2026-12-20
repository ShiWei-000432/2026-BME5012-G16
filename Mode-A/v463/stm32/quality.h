// Estimate RGB565 phase once per scanline before averaging. Never modify DMA.
static int dist(int a,int b){return a>b?a-b:b-a;}
static int cost(unsigned p,unsigned last){
 int r=(p>>11)*8,g=((p>>5)&63)*4,b=(p&31)*8;
 return 5*(dist(r,(last>>11)*8)+dist(g,((last>>5)&63)*4)+dist(b,(last&31)*8))
       +dist(r,g)+dist(g,b)+dist(b,r);
}
static int phase(const uint8_t *p){
 int c=0,d=0; unsigned prev=0,q=0;
 for(int x=0;x<320;x+=4){
  unsigned a=swap45(p[2*x])*256+swap45(p[2*x+1]),b=(a>>8)|((a&255)<<8);
  if(x){c+=cost(a,prev);d+=cost(b,q);}
  prev=a;q=b;
 }
 return c>150*79 && c>2*d+50*79;
}
