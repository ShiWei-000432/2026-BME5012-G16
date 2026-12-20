#include "../esp32/radio/direct.h"
#include <cassert>
#include <vector>
#include <cstdio>
std::vector<uint8_t> wire;
int put3(uint8_t b){wire.push_back(b);return 1;}
static inline unsigned swap45(unsigned v) {
    return v ^ ((((v >> 4) ^ (v >> 5)) & 1u) * 0x30u);
}
static void transmit3(const uint8_t *info,const uint8_t *out,int small){
 uint8_t s1=0,s2=0;
 const uint8_t magic[4]={'C','U','P','4'};
 for(int i=0;i<4;i++)if(!put3(magic[i]))return;
 // Portrait RGB565, big endian, corrected bit order. Checksum covers size, status and frame.
 int bytes=small?2400:9600;
 for(int i=-31;i<bytes;i++){
  uint8_t b;
  if(i==-31)b=small?30:60;
  else if(i<0)b=info[i+34];
  else{
   int w=small?30:60,k=i/2,x=k%w,y=k/w;
   int scale=small?2:1,src=(60-scale*(x+1))*80+scale*y;
   b=swap45(out[2*src+(i&1)]);
  }
  s1+=b;s2+=s1;if(!put3(b))return;
 }
 if(put3(s1))put3(s2);
}
int main(){
 uint8_t info[34],out[9600];
 for(int i=0;i<34;i++)info[i]=i;
 for(int i=0;i<9600;i++)out[i]=(i*13+i/256);
 for(int s=1;s<=2;s++){
 wire.clear();transmit3(info,out,s==2);
 Direct d; int ok=0;
 for(auto b:wire)ok+=d.put(b);
 assert(ok==1&&d.body[0]==60/s);
 for(int i=0;i<30;i++)assert(d.body[i+1]==i+4);
 for(int j=0;j<60;j+=s)for(int i=0;i<80;i+=s)for(int c=0;c<2;c++)
 assert(d.body[31+2*((i/s)*(60/s)+60/s-1-j/s)+c]==swap45(out[2*(j*80+i)+c]));
 wire[100]^=1; for(auto b:wire)assert(!d.put(b));
 printf("%zu bytes OK\n",wire.size());
 }}
