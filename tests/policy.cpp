#include "../experiments/v45/radio/policy.h"
#include <cassert>
int main(){
 assert(eligible(school,1,true)&&!eligible(school,36,true)&&!eligible(school,6,false));
 CampusState s;
 assert(!s.scan(true,true,0)&&s.scan(false,false,0));
 assert(!s.result(true,1)&&s.stage==NEED_PROFILE);
 assert(s.scan(true,false,2)&&s.result(true,3));
 s.tick(25004);assert(s.stage==FAILED);
 assert(s.scan(true,false,30000)&&s.result(true,30001));
 s.address(true);assert(s.stage==CONFLICT);
 Input i; for(char c: "C45!")if(c)assert(!i.put(c));
 assert(!i.put(1)&&!i.put(0)&&i.put(42));i.clear();assert(!i.n&&!i.buf[0]);
}
