// Reject broad residual bursts of rapidly changing saturated colors.
// M.rgb uses portrait coordinates; test along the original sensor lines.
static int corrupt(void){
 int bad=0;
 for(int x=0;x<60;x++){
  int n=0;
  for(int y=1;y<80;y+=2){
   const uint8_t *p=M.rgb+3*(60*y+x);
   if(dist(p[0],p[2])+dist(p[1],p[2])>100 &&
      dist(p[0],p[-180])+dist(p[2],p[-178])+dist(p[1],p[-179])>70)n++;
  }
  if(n>=7)bad++;
 }
 return bad>=5;
}
