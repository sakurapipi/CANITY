#include "common.h"
#include "game.h"
#include "save.h"
#include "airlock.h"
#include "airlock_p6.h"
#include "state.h"
#include "loop_api.h"
#include <stdio.h>
#include <string.h>
static int n,fail;
#define C(e) do{++n;if(!(e)){++fail;printf("FAIL %d %s\n",__LINE__,#e);}}while(0)
int __wrap_PlatFocused(void){return 1;}
void __wrap_PlatShowCursor(int v){(void)v;}
void __wrap_PlatSetCapture(int v){(void)v;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}
int main(int argc,char**argv){
 int entry=argc>1 && argv[1][0]=='e';
 C(LoadSettings());C(SaveHasPendingRun());const SaveBlob *b=SaveTestBlob();int floor=b->level,seed=b->roomSeed;
 ContinueRun();C(runInProgress&&currentLevel==floor&&roomSeedUsed==seed);
 AirStationWireP6 w={0};C(AirP6Capture(&w));C(AirP6Validate(&w));C(AirP6CompatibleSave(&w,b));
 C(w.region==AIR_P6_EAST);C(air.phase==(entry?AIR_ENTRY:AIR_READY));
 int entered=0,mask=0;for(int i=0;i<AIR_P6_SPECIAL_COUNT;i++){entered+=w.special[i].entered;mask|=w.special[i].entered<<i;}
 /* The current entry fixture includes all five specials. Keep the old
    four-special fixture as a separate migration case. */
 int legacy=argc>1 && !strcmp(argv[1],"entry-legacy");
 C(entry?(legacy?entered==4&&mask==27:entered==5&&mask==31):(entered==0&&mask==0));
 C(AirThreatCount()==(entry?(legacy?9:10):0));
 printf("P6 independent station cold %s: %d/%d phase=%d special=%d total=%d\n",entry?"entry":"ready",n-fail,n,air.phase,entered,AirThreatCount());
 return !!fail;
}
