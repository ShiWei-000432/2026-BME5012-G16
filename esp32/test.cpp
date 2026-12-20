#include "radio/link.h"
#include "radio/flow.h"
#include <deque>
#include <cassert>
#include <cstdio>
struct Ack {uint32_t id,when;};
double simulate(unsigned window,unsigned delay){
 Flow f;std::deque<Ack> a;int n=0;
 for(unsigned t=0;t<60000;t+=20){
  while(!a.empty()&&a.front().when<=t){
   assert(f.confirm(a.front().id,t));a.pop_front();++n;
  }
  auto id=t/151;
  if(f.used<window&&f.ready(id)){
   f.sent(id,t);a.push_back({id,t+delay});
  }
  assert(f.used<=2&&f.used==a.size());
 }
 return n/60.;
}
int main(){
 LinkStats s;s.up();++s.joins;s.departed(8);
 for(int t=0;t<60000;t+=50)assert(!s.retry(t));
 s.stopped();assert(!s.retry(60000)&&!s.retry(61499)&&s.retry(61500));
 assert(!s.retry(64499)&&s.retry(64500));s.up();assert(!s.retry(99999)&&s.attempts==2);
 s.stopped();assert(!s.retry(0xfffffff0)&&s.retry(1500));s.up();assert(!s.retry(2000));
 assert(s.starts==3&&s.stops==2&&s.reason==8);
 puts("phone leave: no reset; AP retry, recovery and clock rollover PASS");
 Flow f;f.sent(1,0);f.sent(2,100);assert(!f.ready(3)&&!f.confirm(2,150));
 assert(f.confirm(1,500)&&!f.ready(3));assert(f.confirm(2,600)&&f.ready(4));
 f.sent(4,620);assert(!f.ready(5)&&f.expired(4621));
 for(unsigned ms:{20,200,300,600}){
  double a=simulate(1,ms),b=simulate(2,ms);
  printf("%u ms single %.2f double %.2f FPS\n",ms,a,b);
  if(ms==200)assert(a<5.1&&b>6.4);
 }
}
