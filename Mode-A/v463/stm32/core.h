// Portrait coordinates. 60 x 80 RGB input, 16 x 16 observations.
typedef struct {int y,u,v;} Pixel;
typedef struct {Pixel p[256];int mean,energy,edge;} Patch;
typedef struct {int score,x,y,w,ncc,color,edge;} Match;
static int delta(int a){return a<0?-a:a;}
static int root(int a){
 int b=1<<28,r=0;
 while(b){if(a>=r+b){a-=r+b;r=(r>>1)+b;}else r>>=1;b>>=2;}
 return r;
}
static void sample(Patch *a,const uint8_t *rgb,int x,int y,int w){
 int sum=0,sq=0,e=0;
 for(int j=0;j<16;j++)for(int i=0;i<16;i++){
  int k=j*16+i;
  const uint8_t *c=rgb+3*(60*(y+w/5+((2*j+1)*w*8)/160)+x+w/4+((2*i+1)*w)/64);
  int l=(c[0]+2*c[1]+c[2])/4;
  a->p[k]=(Pixel){l,c[0]-c[1],c[2]-c[1]};
  sum+=l;sq+=l*l;
  if(i){int d=l-a->p[k-1].y;e+=d*d;}
  if(j){int d=l-a->p[k-16].y;e+=d*d;}
 }
 a->mean=sum/256;a->energy=root(sq-2*a->mean*sum+256*a->mean*a->mean);a->edge=root(e);
}
static int corr(int dot,int a,int b){
 if(dot<=0||!a||!b)return 0;
 if(dot>=a*b)return 100;
 return (dot/4)*100/(a*b/4+1);
}
static void compare(const Patch *a,const Patch *b,Match *m,int x,int y,int w){
 // Bound the exposure correction so unrelated flat areas do not match.
 int shift=a->mean-b->mean;
 if(shift>36)shift=36;
 if(shift< -36)shift=-36;
 int dot=0,e=0,d=0;
 for(int k=0;k<256;k++){
  Pixel u=a->p[k],v=b->p[k];
  dot+=(u.y-a->mean)*(v.y-b->mean);
  d+=delta(u.u-v.u)+delta(u.v-v.v)+delta(u.y-v.y-shift)/2;
  if(k%16)e+=(u.y-a->p[k-1].y)*(v.y-b->p[k-1].y);
  if(k>=16)e+=(u.y-a->p[k-16].y)*(v.y-b->p[k-16].y);
 }
 int n=corr(dot,a->energy,b->energy),g=corr(e,a->edge,b->edge);
 int c=100-d/115;if(c<0)c=0;
 int q=(4*n+5*c+g)/10;
 if(q>m->score)*m=(Match){q,x,y,w,n,c,g};
}
#ifdef HOST_TEST
static int windows;
#endif
static void scan(const uint8_t *rgb,Patch *refs,int count,Patch *tmp,Match *best,int px,int py,int pw){
 *best=(Match){0};
 if(!count)return;
 for(int w=16;w<=24;w+=2) if(!pw||delta(w-pw)<=4)
 for(int y=0;y<=80-2*w;y+=2)
 for(int x=0;x<=60-w;x+=2){
  if(pw&&(delta(x+w/2-px)>12||delta(y+w-py)>8))continue;
#ifdef HOST_TEST
  windows++;
#endif
  sample(tmp,rgb,x,y,w);
  if(tmp->energy<128)continue;
  for(int i=0;i<count;i++)compare(refs+i,tmp,best,x,y,w);
 }

 // Refine the best window at unit stride and intermediate sizes.
 if(best->score<36)return;
 int cx=best->x+best->w/2,cy=best->y+best->w,scale=best->w;
 for(int w=scale-2;w<=scale+2;w++)
 for(int dy=-2;dy<=2;dy++)
 for(int dx=-2;dx<=2;dx++){
  int x=cx-w/2+dx,y=cy-w+dy;
  if(x<0||y<0||x+w>60||y+2*w>80)continue;
#ifdef HOST_TEST
  windows++;
#endif
  sample(tmp,rgb,x,y,w);
  if(tmp->energy<128)continue;
  for(int i=0;i<count;i++)compare(refs+i,tmp,best,x,y,w);
 }
}
