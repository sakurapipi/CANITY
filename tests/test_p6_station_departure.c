/* P6 design §10.2: the generated floor matrix is not a departure test
 * until actual cabin open/leave movement has crossed into the new maze. */
#include "rc4_room_walk_helpers.h"
#include "airlock.h"
#include "ai_steering.h"
#include "warden.h"
#include "spider.h"
#include "vertical258.h"
#include "events.h"
#include "event_runtime.h"
int main(int argc,char **argv){
    if(argc!=2||!getenv("CANITY_DATA_DIR"))return 2;
    (void)aim;(void)capture;
    FILE *out=fopen(argv[1],"w");if(!out)return 3;
    fputs("sample,floor,initialRequested,initialAdopted,requested,actual,roomSeed,west,phase,x,y,dx,dy,front09,front2,collision,occupants,spawnBan,wetBan,steps,throatClear,planeResidual,bodyClearSteps,ok\n",out);
    int pass=0,n=0,departures=0;
    for(int sample=0;sample<25;sample++){
        int initial=290000+43*sample;
        runInProgress=0;currentState=STATE_MAIN_MENU;Config256SetSeedOverride(1,(unsigned)initial);
        LoopQueueStart(START_NORMAL,0);StartGame();
        if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
        if(!runInProgress||!AirP6External())return 4;
        int adoptedInitial=g_c256.floorSeed256;
        for(int floor=1;floor<=8;floor++){
        int seed=290000+43*sample+19*floor;
        AirNewRun(1);VerticalNewRun(1);currentLevel=floor;
        Config256SetSeedOverride(1,(unsigned)seed);air.span=(floor==1||floor==2||floor==5)?28:36;
        currentState=STATE_PLAYING;GenerateLevel();
        AirDoor d={0};int west=AirGetDoor(1,&d),spawns=0,wetBan=0;
#define BANNED(A) do{if((A).active&&AirP6SpawnReserved((A).x,(A).y))spawns++;}while(0)
        for(int j=0;j<MON_HUNTER_MAX;j++)BANNED(monHunters[j]);
        for(int j=0;j<LIGHTBEAST_MAX;j++)BANNED(lightBeasts[j]);
        if(WardenActive()&&AirP6SpawnReserved(WardenX(),WardenY()))spawns++;
        if(SpiderActive()&&AirP6SpawnReserved(SpiderX(),SpiderY()))spawns++;
        if(ScavengerActive()&&AirP6SpawnReserved(ScavengerX(),ScavengerY()))spawns++;
        if(CollectorActive()&&AirP6SpawnReserved(CollectorX(),CollectorY()))spawns++;
        for(int y=1;y<MAP_HEIGHT-1;y++)for(int x=1;x<MAP_WIDTH-1;x++)if(AirReserved(x,y)&&EventWetCell(x,y))wetBan++;
        int clear09=0,clear2=0,steps=0,throatClear=0,bodyClearSteps=0;float planeResidual=0;
        if(floor>1&&west){
            air.phase=AIR_READY;air.x=5.5f;air.y=2.5f;
            AirAfterSwap();
            for(int t=0;t<65&&air.phase==AIR_OPEN;t++)AirTick(.02f);
            keys[g_bindings[ACT_MOVE_FWD]]=1;
            while(air.phase==AIR_LEAVE && steps++<100)AirTick(.02f);
            throatClear=AirP6PlayerPositionClear(posX,posY);
            planeResidual=AirPortalDepth(d,posX,posY);
            /* Preserve the true low-frame residual instead of snapping .51m.
               Keep moving until the full radius clears the portal throat. */
            while(Blocked(posX,posY)&&bodyClearSteps++<16)Update(.02f);
            keys[g_bindings[ACT_MOVE_FWD]]=0;departures++;
            clear09=AiLaneClear(posX,posY,posX+.9f,posY);
            clear2=AiLaneClear(posX,posY,posX+2.f,posY);
        }
        int blocked=Blocked(posX,posY),occupants=AirThreatCount();
        int ok=AirP6External()&&!spawns&&!wetBan&&!blocked&&!occupants&&
            (floor==1?!west:west&&d.nx==-1&&air.phase==AIR_OUT&&dirX>.95f&&fabsf(dirY)<.05f&&clear09&&clear2&&throatClear&&planeResidual>=-.001f&&planeResidual<.25f&&bodyClearSteps<=16);
        fprintf(out,"%d,%d,%d,%d,%d,%d,%d,%d,%d,%.3f,%.3f,%.3f,%.3f,%d,%d,%d,%d,%d,%d,%d,%d,%.3f,%d,%d\n",
            sample,floor,initial,adoptedInitial,seed,g_c256.floorSeed256,roomSeedUsed,west,air.phase,posX,posY,dirX,dirY,clear09,clear2,blocked,occupants,spawns,wetBan,steps,throatClear,planeResidual,bodyClearSteps,ok);
        if(ok)pass++;else fprintf(stderr,"departure failed requested=%d level=%d x=%.3f,y=%.3f front %d/%d spawn=%d wet=%d\n",seed,floor,posX,posY,clear09,clear2,spawns,wetBan);
        n++;fflush(out);
        }
    }
    fclose(out);printf("P6 departures %d/%d (actual station departures %d; F1 no-arrival checked 25)\n",pass,n,departures);return pass!=n;
}
