/* Native isolated state-machine regression. Link the production ghost_shift.c unchanged. */
#include "common.h"
#include "skills.h"
#include "plan20_prototypes.h"
#include <math.h>
static int selected,owned;
int flashlightOn;
static float otherSilence;
int Plan20PrototypeEnabled(Plan20Feature f){return selected && f==P20_GHOST_STEP;}
int SkillGhostFormOwned(void){return owned;}
float PlayerQuietStepTime(void){return otherSilence;}
static unsigned n;
#define MUST(P) do{++n;if(!(P)){fprintf(stderr,"ghost: failed line %d: %s\n",__LINE__,#P);return 1;}}while(0)
int main(void){
 float w[4],v[4];
 BalanceGhostReset(); BalanceGhostCapture(w);MUST(w[3]==0);
 BalanceGhostTick(3,0);MUST(!BalanceGhostSuppressFootstep());
 selected=1;BalanceGhostTick(3,0);MUST(!BalanceGhostSuppressFootstep());
 owned=1;BalanceGhostTick(2.99f,0);BalanceGhostTick(.01f,1);BalanceGhostCapture(w);MUST(w[0]==0 && !w[3]);
 BalanceGhostTick(2,0);flashlightOn=1;BalanceGhostTick(.1f,0);BalanceGhostCapture(w);MUST(w[0]==0);
 flashlightOn=0;BalanceGhostTick(3,0);BalanceGhostCapture(w);MUST(w[0]==3 && w[3]==1);
 BalanceGhostReset();MUST(BalanceGhostRestore(w));otherSilence=3;flashlightOn=1;
 BalanceGhostTick(.01f,1);MUST(!BalanceGhostSuppressFootstep());
 otherSilence=0;BalanceGhostTick(.01f,1);BalanceGhostCapture(v);MUST(v[1]==2 && !v[3]);
 BalanceGhostReset();MUST(BalanceGhostRestore(v));MUST(BalanceGhostSuppressFootstep());MUST(!BalanceGhostSuppressFootstep());
 BalanceGhostCapture(w);MUST(w[2]==12);BalanceGhostTick(11,0);BalanceGhostCapture(w);MUST(w[2]==1);
 BalanceGhostTick(1,0);flashlightOn=0;BalanceGhostTick(3,0);BalanceGhostTick(.01f,1);
 BalanceGhostTick(2.01f,1);MUST(!BalanceGhostSuppressFootstep());
 {const float bad[][4]={{NAN,0,0,0},{0,3,0,0},{0,0,13,0},{3,0,0,2},{3,2,0,1},{2,0,9,0}};
  for(size_t i=0;i<sizeof(bad)/sizeof(*bad);++i)MUST(!BalanceGhostRestore(bad[i]));}
 BalanceGhostCapture(v);MUST(v[0]==0 && v[1]==0 && v[2]==0 && v[3]==0);
 printf("ghost state machine PASS: %u assertions\n",n);return 0;
}
