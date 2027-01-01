/* Real fixed-step production controllers on isolated generated floors; controlled positions for rare encounters. */
#include "coop/coop_special.h"
#include "coop/coop_sim.h"
#include "coop/coop_closure.h"
#include "network/net_visible_specials.h"
#include "world_api.h"
#include "player_api.h"
#include "environment_256.h"
#include "loop_private.h"
#include "state.h"
#include "spatial_anchor.h"
#include "spider.h"
#include "warden.h"
#include "item_effects.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
static int run,fail;
#define CK(x) do{++run;int ok=!!(x);printf("%s: %s\n",ok?"PASS":"FAIL",#x);if(!ok)++fail;}while(0)
static void steps(int n){for(int i=0;i<n;i++)CoopSpecialsTick(COOP_TICK_DT);}
static CoopWorldState replica;
static void press(int pid,unsigned buttons){CoopInputFrame in[4];for(int i=0;i<4;i++)CoopInputClear(&in[i]);
 CoopSimStep(in,COOP_TICK_DT);in[pid].buttons=buttons;CoopSimStep(in,COOP_TICK_DT);}

static void fresh(CoopSpecialActor*a,float x,float y){memset(a,0,sizeof *a);a->target=a->spot=-1;a->active=1;a->x=a->lastX=x;a->y=a->lastY=y;}
int main(void){
 if(!getenv("CANITY_DATA_DIR"))return 2;
 srand(21);CK(CoopSimStartMatch(COOP_MODE_NORMAL,COOP_TIER_4,4,893));CoopWorldState*w=CoopWorld();
 w->sharedBreakerOpen=1;CoopSimStep(NULL,COOP_TICK_DT);CK(!WardenActive());
 int spawned=0,legal=0; for(unsigned seed=130;seed<170&&!spawned;seed++){if(!CoopSimSetupFloor(7,seed))continue;legal++;
 if(SpiderActive())spawned=1;} CK(legal>0);CK(spawned);
 CoopPlayerState*p=&w->players[1];float x=p->posX,y=p->posY; int good=-1;
 for(int j=0;j<hideSpotCount;j++){float sx,sy;if(hideSpots[j].active&&!hideSpots[j].broken&&Env256FindEmergencyExitSpot(j,&sx,&sy)){good=j;break;}}
 CK(good>=0);
 for(int i=0;i<4;i++)if(i!=1)w->players[i].region=COOP_REGION_AIRLOCK_EAST;
 CoopSpecialActor*sp=&w->special.actor[1],*wd=&w->special.actor[0],*sc=&w->special.actor[2];
 fresh(sp,x,y); float hp=p->sanity;w->sharedBreakerOpen=0;CoopSimStep(NULL,COOP_TICK_DT);
 CK(sp->phase==1&&sp->target==1);float t=sp->timer;CoopSimStep(NULL,COOP_TICK_DT);CK(fabsf(t-sp->timer-COOP_TICK_DT)<.001f);
 steps(50);CK(!w->special.webRemain[1]);p->hiddenIn=good;steps(55);
 CK(!w->special.webRemain[1]);p->hiddenIn=-1;steps(200);CK(w->special.webRemain[1]>3);
 CK(!w->special.webRemain[0]&&!w->special.webRemain[2]&&!w->special.webRemain[3]);
 CK(fabsf(p->sanity-hp)<.1f);
 w->special.webRemain[1]=5;w->special.webElapsed[1]=0;float f=CoopSpecialMoveFactor(1,COOP_BTN_INTERACT);
 CK(f==0&&w->special.webRemain[1]==4.5f);for(int i=0;i<11;i++)CoopSpecialMoveFactor(1,COOP_BTN_INTERACT);
 CK(w->special.webRemain[1]>=1);CK(CoopSpecialMoveFactor(0,0)==1);sp->active=0;
 memset(wd,0,sizeof *wd);w->sharedBreakerOpen=1;w->pressureFixed1000=13500;steps(1);CK(WardenActive());fresh(wd,x,y);
 int gold=p->carryGold;p->reviveProtectT=3;steps(1);CK(wd->target<0);p->reviveProtectT=0;steps(1);
 CK(wd->phase==1&&wd->target==1);steps(30);CK(fabsf(p->posX-x)<.01f&&fabsf(p->posY-y)<.01f);
 steps(180);CK(hypotf(p->posX-x,p->posY-y)>2&&p->carryGold==gold&&!Blocked(p->posX,p->posY));
 CK(w->special.relocatedAt[1]==w->tickCount+1);w->sharedBreakerOpen=0;wd->active=0;
 if(good>=0){p->posX=x;p->posY=y;int h=good;w->special.hideVisits[1]=0;w->special.previousHide[1]=-1;
 const SpatialAnchor*fixture=SpatialAnchorFind(ANCHOR_HIDESPOT,h);
 p->posX=fixture&&fixture->recess?fixture->approachX:hideSpots[h].x;
 p->posY=fixture&&fixture->recess?fixture->approachY:hideSpots[h].y;
 float fx=hideSpots[h].x-p->posX,fy=hideSpots[h].y-p->posY,fd=hypotf(fx,fy);
 if(fd>.01f){p->dirX=fx/fd;p->dirY=fy/fd;}
 w->special.webRemain[1]=.8f;press(1,COOP_BTN_HIDE|COOP_BTN_INTERACT);CK(p->hiddenIn<0);
 w->special.webRemain[1]=0;w->aiDirector.activeChasers=0;
 for(int i=1;i<=3;i++){press(1,COOP_BTN_HIDE);CK(p->hiddenIn==h);if(i<3){CK(!sc->active);press(1,COOP_BTN_HIDE);CK(p->hiddenIn<0);}}

 CK(sc->active&&sc->spot==h&&sc->target==1);int walk=0;
 for(;walk<2400&&sc->active&&sc->phase!=1;walk++)steps(1);
 CK(walk>0&&sc->active&&sc->phase==1);hp=p->sanity;steps(60);CK(p->hiddenIn==h&&!hideSpots[h].broken);
 steps(320);CK(!sc->active&&p->hiddenIn<0&&hideSpots[h].broken);
 CK(!Blocked(p->posX,p->posY)&&p->sanity<hp&&p->carryGold==gold);
 }
 p->region=COOP_REGION_MAZE;p->hiddenIn=-1;for(int k=0;k<3;k++)fresh(&w->special.actor[k],p->posX,p->posY);
 uint8_t b[32];size_t n=NetWriteVisibleSpecials(b,sizeof b,w,1);CK(n==27&&b[2]==7);
 CK(NetReadVisibleSpecials(b,n,&replica)&&replica.special.actor[2].active&&replica.special.actor[2].target==-1);
 CK(!NetReadVisibleSpecials(b,n-1,&replica)&&replica.special.actor[2].active);
 b[1]=42;CK(!NetReadVisibleSpecials(b,n,&replica));p->region=COOP_REGION_AIRLOCK_EAST;
 n=NetWriteVisibleSpecials(b,sizeof b,w,1);CK(n==3&&b[2]==0&&NetReadVisibleSpecials(b,n,&replica)&&!replica.special.actor[2].active);
 p->region=COOP_REGION_MAZE;p->hiddenIn=good;
 n=NetWriteVisibleSpecials(b,sizeof b,w,1);CK(n==3&&b[2]==0);
 p->hiddenIn=-1;w->aiDirector.activeChasers=4;w->aiDirector.activeChaserCap=4;
 sp->active=sc->active=0;fresh(wd,p->posX,p->posY);steps(1);
 CK(wd->active&&wd->phase==0);w->aiDirector.activeChasers=3;steps(1);CK(wd->phase==1);
 unsigned char badxy[]={0xb7,1,1,255,255,0,0,1,2,0,0};
 CK(!NetReadVisibleSpecials(badxy,sizeof badxy,&replica));
 /* The 120-second reserved body remains a real target, never an input owner. */
 for(int i=0;i<4;i++)if(i!=1)w->players[i].region=COOP_REGION_AIRLOCK_EAST;
 w->aiDirector.activeChasers=0;p->seat=COOP_SEAT_DISCONNECTED;p->disconnectTimer=120;
 p->reviveProtectT=1;fresh(wd,p->posX,p->posY);steps(1);CK(wd->target<0);
 p->reviveProtectT=0;steps(1);CK(wd->target==1&&wd->phase==1);
 p->disconnectTimer=.01f;steps(1);CK(wd->target==1);
 p->disconnectTimer=0;steps(1);CK(wd->target<0);
 p->seat=COOP_SEAT_MIA;p->disconnectTimer=120;steps(1);CK(wd->target<0);
 CoopSimShutdown();CK(CoopSpecialView(1)==NULL);
 printf("special-focused %d/%d\n",run-fail,run);return !!fail;
}
