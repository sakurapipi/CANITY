#include "game.h"
#include "protocol.h"
#include "config_256.h"
#include "environment_256.h"
#include "room_theme.h"
#include "room_archetype.h"
#include "hatch.h"
#include "map_rooms.h"
#include "cell_meta.h"
#include "world_api.h"
#include "loop_api.h"
#include "core_rng.h"
#include "state.h"
#include "player_api.h"
#include "spatial_anchor.h"
#include <stdio.h>
#include <stdlib.h>
static int flood(int sx,int sy,int skipx,int skipy){
    static int seen[MAP_HEIGHT][MAP_WIDTH],q[MAP_HEIGHT*MAP_WIDTH];int head=0,tail=0;
    memset(seen,0,sizeof seen);
    if(sx==skipx&&sy==skipy)return 0;
    seen[sy][sx]=1;q[tail++]=sy*MAP_WIDTH+sx;
    const int d[4][2]={{1,0},{-1,0},{0,1},{0,-1}};
    while(head<tail){int c=q[head++],x=c%MAP_WIDTH,y=c/MAP_WIDTH;
    for(int k=0;k<4;k++){int a=x+d[k][0],b=y+d[k][1];if(a<1||b<1||a>=MAP_WIDTH-1||b>=MAP_HEIGHT-1||seen[b][a]||(a==skipx&&b==skipy)||Blocked(a+.5f,b+.5f))continue;
    seen[b][a]=1;q[tail++]=b*MAP_WIDTH+a;}}
    return seen[(int)exitY][(int)exitX];}
int main(void){
    ResetRunModeFlags();trainingMode=dailyMode=campaignMode=isEndlessRun=0;protocolRun.story=0;CanitySetRuleVersion(CANITY_RULES_256_RC1);Env256ResetRun();
    int covered=0,boxes=0,heights=0,hideTypes=0,shutters=0,traps=0,shelves=0,unblocked=0,unreachable=0;
    for(int seed=31;seed<100;seed++)for(int f=1;f<=8;f++){
        if(seed>=36 && f!=2 && f!=8){continue;} currentLevel=f;Config256SetSeedOverride(1,seed);GenerateLevel();if(!flood((int)posX,(int)posY,-1,-1))unreachable++;int th=roomTheme.theme;
        if(f==5){const EnvSpatialGate *g=Env256SpatialGateState(); printf("gate seed=%d A=%.1f,%.1f blocked=%d B=%.1f,%.1f blocked=%d safeA=%d safeB=%d\n",seed,g->ax,g->ay,Blocked(g->ax,g->ay),g->bx,g->by,Blocked(g->bx,g->by),Env256SpatialGateDestinationSafe(g->ax,g->ay),Env256SpatialGateDestinationSafe(g->bx,g->by));} if(seed==31) printf("floor=%d seed=%d th=%d mat=%d hatchCount=%d gate.active=%d final=%d fixtures=%d roomseed=%d\n",f,seed,th,RoomThemeMaterialForFloor(f),hatchCount,Env256SpatialGateState()->active,Env256IsFinalContainmentFloor(f),Env256WorldObjectCount(),roomSeedUsed);
        for(int j=0;j<containerCount;j++)if(containers[j].active){const SpatialAnchor *a=SpatialAnchorFind(ANCHOR_CONTAINER,j);if(a){heights|=1<<a->mountLayer;boxes|=1<<Env256ContainerArchetypeFor(RoomThemeMaterialForFloor(f),containers[j].content,j);}}
        for(int j=0;j<hideSpotCount;j++)if(hideSpots[j].active)hideTypes|=1<<Env256HideArchetypeFor(RoomThemeMaterialForFloor(f),j);
        for(int j=0;j<Env256WorldObjectCount();j++){const EnvWorldObject *o=Env256WorldObjectAt(j);covered|=1<<o->kind;
        if(o->kind==ENV_OBJ_MOVABLE_SHELF){shelves++;unblocked+=!Blocked(o->x,o->y);}
        if(o->kind==ENV_OBJ_ROLL_SHUTTER){shutters++;int x=(int)o->x,y=(int)o->y;int prev=flood((int)posX,(int)posY,-1,-1);int after=flood((int)posX,(int)posY,x,y);if(prev&&!after){printf("isolate seed=%d floor=%d pad=(%d,%d) player=(%.1f,%.1f) exit=(%.1f,%.1f)\n",seed,f,x,y,posX,posY,exitX,exitY);traps++;}}}}
    printf("observed masks fixtures=%x hides=%x boxes=%x heights=%x potential shutter cuts to exit=%d/%d unblocked shelves=%d/%d\n",covered,hideTypes,boxes,heights,traps,shutters,unblocked,shelves);printf("unreachable exits: %d\n",unreachable);return covered!=0x3ffff || hideTypes!=0xff || boxes!=0xfff || heights!=0x3f || traps || unblocked || !shelves || !shutters || unreachable;}
