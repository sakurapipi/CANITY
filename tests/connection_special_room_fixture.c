/* Four-seat loopback integration: authored positions, actual path/room controller/AI.
   No packet or serializer mocking. The only exceptional relocation is explicitly
   tagged on the fixture arrangement tick as a game-authored move. */
#include "coop/coop_sim.h"
#include "coop/coop_special.h"
#include "coop/coop_session.h"
#include "world_api.h"
#include "player_api.h"
#include "ai_steering.h"
#include "state.h"
#include "loop_private.h"
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <string.h>
void __real_CoopSimStep(const CoopInputFrame f[4],float dt);
void __wrap_CoopSimStep(const CoopInputFrame f[4],float dt){
 static unsigned first;static int set,captured,struggled;
 CoopWorldState*w=CoopWorld();
 if(!getenv("CANITY_NET_LOOPBACK_ONLY")||!getenv("CANITY_DATA_DIR"))exit(70);
 if(!set&&w->active&&w->players[0].active&&w->players[1].active&&w->players[2].active&&w->players[3].active){
  float x=0,y=0,ox=0,oy=0;int found=0;
  for(int j=2;j<MAP_HEIGHT-2&&!found;j++)for(int i=2;i<MAP_WIDTH-4&&!found;i++){
   if(Blocked(i+.5f,j+.5f)||Blocked(i+1.5f,j+.5f)||Blocked(i+2.5f,j+.5f)||!AiVisualLOS(i+.5f,j+.5f,i+2.5f,j+.5f))continue;
   for(int b=1;b<MAP_HEIGHT-1&&!found;b++)for(int a=1;a<MAP_WIDTH-1&&!found;a++){
    if(!Blocked(a+.5f,b+.5f)&&hypotf(a-i-1.f,b-j)<6&&!AiVisualLOS(a+.5f,b+.5f,i+1.5f,j+.5f)
       &&!AiVisualLOS(a+.5f,b+.5f,i+2.5f,j+.5f)){x=i+.5f;y=j+.5f;ox=a+.5f;oy=b+.5f;found=1;}
   }
  }
  if(!found||hideSpotCount<=0){fputs("fixture needs valid sight/occlusion geometry\n",stderr);exit(71);}
  for(int i=0;i<4;i++){CoopPlayerState*p=&w->players[i];p->region=i==2?COOP_REGION_AIRLOCK_EAST:COOP_REGION_MAZE;
   p->posX=i==3?ox:x;p->posY=i==3?oy:y;p->dirX=1;p->dirY=0;p->planeX=0;p->planeY=.66f;
   p->airX=2.3f;p->airY=2.5f;p->hiddenIn=p->cabinBoothSlot=-1;p->reviveProtectT=i==1?20:0;
   w->special.relocatedAt[i]=w->tickCount+1;}
  for(int i=0;i<3;i++){CoopSpecialActor*a=&w->special.actor[i];memset(a,0,sizeof *a);
   a->active=1;a->x=a->lastX=i==1?x+1:x+2;a->y=a->lastY=y;a->target=-1;
   a->spot=0;a->phase=i==0?3:i==2?1:0;a->timer=24;a->life=25;}
  set=1;first=w->tickCount;printf("STAGED seats=4 sight=[0,1] room=2 opaque=3 actualMesh=%d\n",found);
 }
 float prev=w->special.webRemain[0];__real_CoopSimStep(f,dt);
 if(set&&w->special.webRemain[0]>4.6f&&!captured){captured=1;printf("CAPTURE target0=%.3f protected1=%.3f cabin2=%.3f occluded3=%.3f tick=%u\n",
  w->special.webRemain[0],w->special.webRemain[1],w->special.webRemain[2],w->special.webRemain[3],w->tickCount-first);fflush(stdout);}
 if(set&&prev-w->special.webRemain[0]>.45f&&f&&(f[0].buttons&COOP_BTN_INTERACT)){struggled++;
 printf("INPUT live-struggle #%d target=0 %.3f -> %.3f tick=%u\n",struggled,prev,w->special.webRemain[0],w->tickCount-first);fflush(stdout);}
}
