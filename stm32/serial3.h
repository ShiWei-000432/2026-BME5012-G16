// STM32H750 USART3 on PD8 TX, PD9 RX. PCLK1 = 120 MHz, AF7.
#define U3(off) REG(0x40004800u+(off))
#define PD(off) REG(0x58020c00u+(off))
static void init3(void){
 REG(0x580244e0)|=8u;
 (void)REG(0x580244e0);
 REG(0x580244e8)|=1u<<18;
 (void)REG(0x580244e8);
 PD(36)=(PD(36)&~255u)|0x77u;
 PD(4)&=~(3u<<8);
 PD(8)=(PD(8)&~(15u<<16))|(2u<<16);
 PD(12)=(PD(12)&~(15u<<16))|(5u<<16);
 PD(0)=(PD(0)&~(15u<<16))|(10u<<16);
 U3(0)=0;U3(4)=0;U3(8)=0;U3(44)=0;U3(12)=120;
 U3(0)=(1u<<29)|13u;
}
static int direct_command(void){
 int c=0;
 U3(32)=15;
 for(int k=0;k<32&&(U3(28)&32);k++){
  unsigned b=U3(36)&255;
  M.rx=(M.rx<<8)|b;
  if((M.rx&0xff0000)==0xa50000&&(((M.rx>>8)^b)&255)==255){
   int a=(M.rx>>8)&255;
   if(a=='?'||a=='T'||a=='A'||a=='3'||a=='X'||a=='H'){
    M.link=10;
    if(a!='?'&&c!='X')c=a;
   }
  }
 }
 return c;
}
static int put3(uint8_t b){
 for(unsigned k=0;k<50000;k++)if(U3(28)&128){U3(40)=b;return 1;}
 return 0;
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
