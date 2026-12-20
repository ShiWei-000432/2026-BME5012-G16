#pragma once
#include <stdint.h>
#include <string.h>
constexpr char school[]="SUSTech-802.1x";
enum Stage {AP_ONLY,SCANNING,NO_RADIO,NEED_PROFILE,AUTH,DHCP_OK,LAN_READY,FAILED,CONFLICT};
struct CampusState{
 Stage stage=AP_ONLY;uint32_t since=0;
 bool scan(bool hasProfile,bool busy,uint32_t now){
  if(busy||stage==AUTH||stage==SCANNING||stage==LAN_READY||stage==DHCP_OK)return false;
  configured=hasProfile;stage=SCANNING;since=now;return true;
 }
 bool result(bool found,uint32_t now){
  if(stage!=SCANNING)return false;
  stage=!found?NO_RADIO:configured?AUTH:NEED_PROFILE;since=now;return stage==AUTH;
 }
 void tick(uint32_t now){
  if((stage==SCANNING&&now-since>15000)||(stage==AUTH&&now-since>25000))stage=FAILED;
 }
 void address(bool overlaps){if(stage==AUTH)stage=overlaps?CONFLICT:DHCP_OK;}
 bool configured=false;
};
inline bool eligible(const char* name,int ch,bool enterprise){
 return name&&!strcmp(name,school)&&ch>=1&&ch<=13&&enterprise;
}
inline bool domainOK(const char* d){
 size_t n=strlen(d);
 if(n<=15||n>120||strcmp(d+n-15,".sustech.edu.cn"))return false;
 for(size_t i=0;i<n;i++){
  char c=d[i];if((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='.')continue;
  return false;
 }
 return d[0]!='.'&&!strstr(d,"..");
}
struct Input{
 uint8_t buf[6200];unsigned n=0,len=0;
 void clear(){volatile unsigned char* p=buf;for(size_t i=0;i<sizeof buf;i++)p[i]=0;n=len=0;}
 bool put(uint8_t c){
  if(n<4){n=c=="C45!"[n]?n+1:(c=='C');return false;}
  if(n==4){len=c;n++;return false;}
  if(n==5){len+=256u*c;n++;if(!len||len>sizeof buf)clear();return false;}
  buf[n++-6]=c;return n==len+6;
 }
};
