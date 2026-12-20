static int strategy(int c){return c>='1'&&c<='3';}
static int selectCommand(int usb,int wireless){
 int c=usb=='X'?'X':(wireless?wireless:usb);
 if(strategy(c)){M.directOwner=strategy(wireless)?8:0;}
 else if(c=='X'||c=='H'||c=='T'||c=='A')M.directOwner=0;
 else if(M.directOwner&&!--M.directOwner)c='X';
 return c;
}
static int receiveByte(int c,unsigned b){
 M.rx=(M.rx<<8)|b;
 if((M.rx&0xff0000)==0xa50000&&(((M.rx>>8)^b)&255)==255){
  int a=(M.rx>>8)&255;
  if(a=='?'||a=='K'||a=='T'||a=='A'||strategy(a)||a=='X'||a=='H'){
   M.link=10;
   if(a=='K'){if(M.directOwner)M.directOwner=8;}
   else if(a!='?'&&c!='X')c=a;
  }
 }
 return c;
}
