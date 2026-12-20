#define main component_test
#include "stm32/sim.c"
#undef main
static int wireless;
void boardInit(void){initialize();wireless=0;}
void boardByte(unsigned b){wireless=receiveByte(wireless,b);}
void boardFrame(int center){
 render(center);
 if(M.link)M.link--;
 step(selectCommand(0,wireless));wireless=0;
 if(!M.mode)M.directOwner=0;
}
int boardMode(void){return M.mode;}
int angle(void){return M.angle;}
int tracked(void){return M.tracking;}
