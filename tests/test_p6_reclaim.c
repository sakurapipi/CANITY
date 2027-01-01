/* Paired geometry/occupancy audit: same explicit run and floor inputs, no
   claim of a station departure here (test_p6_station_departure.c owns that). */
#include "common.h"
#include "loop_api.h"
#include "loop_private.h"
#include "protocol.h"
#include "state.h"
#include "entity.h"
#include "save.h"
#include "world_api.h"
#include "player_api.h"
#include "present_api.h"
#include "core_rng.h"
#include "config_256.h"
#include "airlock.h"
#include "vertical258.h"
#include "environment_256.h"
#include "map_validator.h"
#include "spider.h"
#include "warden.h"
#include "neutral.h"
#include "mimic.h"
#include "hatch.h"
#include "cell_meta.h"
#include "map_rooms.h"
#include "event_runtime.h"
#include "events.h"
#include <stdio.h>
#include <stdlib.h>
int __wrap_PlatFocused(void){return 1;}
#define N (MAP_WIDTH*MAP_HEIGHT)
static void reach(unsigned char *mask){
    int q[N],head=0,tail=0;
    memset(mask,0,N);
    if(Blocked(1.5f,1.5f))return;
    q[tail++]=MAP_WIDTH+1;mask[q[0]]=1;
    const int dx[]={1,-1,0,0},dy[]={0,0,1,-1};
    while(head<tail){
        int cell=q[head++],x=cell%MAP_WIDTH,y=cell/MAP_WIDTH;
        for(int d=0;d<4;d++){
            int a=x+dx[d],b=y+dy[d],next=b*MAP_WIDTH+a;
            if(a<1||b<1||a>=MAP_WIDTH-1||b>=MAP_HEIGHT-1||mask[next]||Blocked(a+.5f,b+.5f)||
               !VerticalContact(x+.5f,y+.5f,a+.5f,b+.5f)||
               Env256MovementSegmentBlocked(x+.5f,y+.5f,a+.5f,b+.5f))continue;
            mask[next]=1;q[tail++]=next;
        }
    }
}
static void printMask(FILE *out,const unsigned char *bits){
    static const char hex[]="0123456789abcdef";
    for(int i=0;i<N;i+=4)fputc(hex[!!bits[i]+2*!!bits[i+1]+4*!!bits[i+2]+8*!!bits[i+3]],out);
}
static int reservedAt(float x,float y){
    if(!isfinite(x)||!isfinite(y)||x<0||y<0||x>=MAP_WIDTH||y>=MAP_HEIGHT)return 0;
    return AirReserved((int)x,(int)y);
}
static void violation(const char *name,int id,float x,float y,int *count){
    if(!reservedAt(x,y))return;
    ++*count;fprintf(stderr,"F%d actual=%d: reserved %s %d %.2f,%.2f\n",currentLevel,g_c256.floorSeed256,name,id,x,y);
}
static int audit(FILE *out,int group,int requested,int strict){
    unsigned char raw[N]={0},open[N]={0},reachable[N],reserved[N]={0};
    int area=0,physical=0,connected=0,restr=0,wet=0,object=0,actor=0,residue=0,loot=0,circuit=0,room=0;
    reach(reachable);
    for(int y=1;y<MAP_HEIGHT-1;y++)for(int x=1;x<MAP_WIDTH-1;x++){
        int index=y*MAP_WIDTH+x;
        area+=(raw[index]=!worldMap[y][x]);physical+=(open[index]=!Blocked(x+.5f,y+.5f));connected+=!!reachable[index];
        restr+=(reserved[index]=!!AirReserved(x,y));
        if(reserved[index]&&EventWetCell(x,y))wet++;
        if(reserved[index]&&cellMeta[y][x].roomId)room++;
    }
    /* Old pockets intentionally contain a booth and props; record overlap but
       only enforce no facility/actor occupancy in new exterior reservations. */
    if(strict){
        for(int i=0;i<containerCount;i++)if(containers[i].active)violation("container",i,containers[i].x,containers[i].y,&loot);
        for(int i=0;i<hideSpotCount;i++)if(hideSpots[i].active)violation("hide",i,hideSpots[i].x,hideSpots[i].y,&object);
        for(int i=0;i<roomPropCount;i++)if(roomProps[i].active)violation("room",i,roomProps[i].x,roomProps[i].y,&object);
        for(int i=0;i<hatchCount;i++)violation("theme",i,hatches[i].x,hatches[i].y,&object);
        for(int i=0;i<Env256WorldObjectCount();i++){const EnvWorldObject *o=Env256WorldObjectAt(i);if(o&&o->active)violation("facility",o->kind,o->x,o->y,&object);}
        if(breaker.active)violation("breaker",0,breaker.x,breaker.y,&circuit);
        for(int i=0;i<grid257.count;i++)violation("relay",i,grid257.panel[i].x,grid257.panel[i].y,&circuit);
        for(int i=0;i<MON_HUNTER_MAX;i++)if(monHunters[i].active)violation("hunter",i,monHunters[i].x,monHunters[i].y,&actor);
        for(int i=0;i<LIGHTBEAST_MAX;i++)if(lightBeasts[i].active)violation("light",i,lightBeasts[i].x,lightBeasts[i].y,&actor);
        if(SpiderActive())violation("spider",0,SpiderX(),SpiderY(),&actor);
        if(CollectorActive())violation("collector",0,CollectorX(),CollectorY(),&actor);
        if(ScavengerActive())violation("cleaner",0,ScavengerX(),ScavengerY(),&actor);
        if(WardenActive())violation("warden",0,WardenX(),WardenY(),&actor);
        for(int i=0;i<NeutralCount();i++)violation("mote",i,NeutralX(i),NeutralY(i),&actor);
        for(int i=0;i<mimicCount;i++)if(mimics[i].state==MIM_ANGRY)violation("mimic",i,mimics[i].x,mimics[i].y,&actor);
        if(levelEvent==EV_WHISPER||levelEvent==EV_MIRROR){EventTick(7.1f);for(int i=0;i<2;i++){float x,y;if(EventResidue(i,&x,&y))violation("residue",i,x,y,&residue);}}
    }
    int doorOk=1;
#ifdef CANITY_P6_RECLAIM
    AirStationWireP6 w={0};doorOk=AirP6Capture(&w)&&AirP6Validate(&w);
    if(doorOk)doorOk=(w.westX>=0)==(currentLevel>1)&&(w.eastX>=0)==(currentLevel<8);
    if(doorOk)for(int side=0;side<2;side++){
        const int x=side?w.westX:w.eastX,y=side?w.westY:w.eastY,nx=side?-1:1,depth=side?3:2;
        if(x<0)continue;
        if(!worldMap[y][x+nx]||!AirReserved(x+nx,y)){doorOk=0;break;}
        for(int step=0;step<depth;step++){
            int a=x-step*nx;
            if(a<1||a>=35||worldMap[y][a]||VHDeck(a,y)||VerticalStair(a,y)||
               !AirReserved(a,y)||!reachable[y*MAP_WIDTH+a]){doorOk=0;break;}
        }
    }
#endif
    MapCheck m={0};int route=MapValidateRequiredRoute256(&m);
    fprintf(out,"%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,",group,currentLevel,290000+43*group,requested,g_c256.floorSeed256,roomSeedUsed,area,physical,connected,restr,route,doorOk,room,loot,object,circuit,actor,wet,residue);
    printMask(out,raw);fputc(',',out);printMask(out,open);fputc(',',out);printMask(out,reachable);fputc(',',out);printMask(out,reserved);fputc('\n',out);
    return !strict || (doorOk&&route&&!room&&!loot&&!object&&!circuit&&!actor&&!wet&&!residue);
}
int main(int argc,char **argv){
    if(argc!=4||!getenv("CANITY_DATA_DIR"))return 2;
    int samples=atoi(argv[1]),strict=atoi(argv[2]),passed=0;
    FILE *out=fopen(argv[3],"w");if(!out)return 3;
    fputs("sample,floor,request_start,request_floor,actual_floor,actual_room,rawOpen,physicalOpen,explorable,reserved,route,doorOk,roomBan,lootBan,objectBan,circuitBan,actorBan,wetBan,residueBan,rawMask,openMask,reachMask,reservedMask\n",out);
    LoadSettings();CanitySetRuleVersion(CANITY_RULES_256_RC1);ResetRunModeFlags();currentState=STATE_MAIN_MENU;runInProgress=0;
    LoopQueueStart(START_NORMAL,0);StartGame();if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    if(currentState!=STATE_PLAYING||!runInProgress)return 4;
    for(int group=0;group<samples;group++){
        int seed=290000+43*group;Env256ResetRun();Config256ResetRun((unsigned)seed,55);
        for(int f=1;f<=8;f++){
            int requested=seed+19*f;AirNewRun(1);VerticalNewRun(1);currentLevel=f;
            Config256SetSeedOverride(1,requested);breakerOpen=0;air.span=(f==1||f==2||f==5)?28:36;
            GenerateLevel();passed+=audit(out,group,requested,strict);fflush(out);
        }
    }
    fclose(out);printf("P6 paired reclaim geometry/occupancy %d/%d\n",passed,samples*8);return passed!=samples*8;
}
