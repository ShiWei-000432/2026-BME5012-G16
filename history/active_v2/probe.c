#include <stdint.h>
#include "matcher.h"
static Patch ref,tmp;
void run(uint8_t *rgb,Match *m,int train){
 if(train)sample(&ref,rgb,20,22,20);
 locate(rgb,&ref,1,&tmp,m);
}
