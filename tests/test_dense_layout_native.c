/* Native 258 world specialization. The only linker wraps are passive
 * topology receipts and no-window UI adapters. Every floor is generated
 * by the real entry, deterministic run seed and GenerateLevel(). */
#include "vertical258.h"
#include "game.h"
#include "env_shelf260.h"
#include "config_256.h"
#include "system_256.h"
#include "spatial_anchor.h"
#include "environment_256.h"
#include "world_api.h"
#include "player_api.h"
#include "player_tick.h"
#include "loop_api.h"
#include "loop_private.h"
#include "protocol.h"
#include "core_rng.h"
#include "map_validator.h"
#include "map_topology.h"
#include "map_rooms.h"
#include "room_theme.h"
#include "event_runtime.h"
#include "ai_steering.h"
#include "save.h"
#include "plat.h"
#include "present_api.h"
#include "difficulty.h"
#include <stdio.h>
#include <stdlib.h>

void __wrap_PlatShowCursor(int yes){(void)yes;}
void __wrap_PlatSetCapture(int yes){(void)yes;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}
int __wrap_PlatFocused(void){return 1;}
static int checks,failures;
#define CHECK(v,s) do{checks++;if(!(v)){failures++;fprintf(stderr,"FAIL floor=%d marker=%d line=%d %s\n",currentLevel,g_c256.mapGenVersion,__LINE__,s);}}while(0)
typedef struct {int open,closed,shortcuts,legal;} TopologyReceipt;
static TopologyReceipt topo;
static int beforeTopo[MAP_HEIGHT][MAP_WIDTH];
static const int dx4[]={1,0,-1,0},dy4[]={0,1,0,-1};

static int old_distance(int sx,int sy,int tx,int ty){
    int dist[MAP_HEIGHT*MAP_WIDTH],q[MAP_HEIGHT*MAP_WIDTH],h=0,t=0;
    for(int i=0;i<MAP_HEIGHT*MAP_WIDTH;i++)dist[i]=-1;
    int n=sy*MAP_WIDTH+sx;dist[n]=0;q[t++]=n;
    while(h<t){
        n=q[h++];int x=n%MAP_WIDTH,y=n/MAP_WIDTH;
        if(x==tx&&y==ty)return dist[n];
        for(int k=0;k<4;k++){
            int a=x+dx4[k],b=y+dy4[k],j=b*MAP_WIDTH+a;
            if(a<1||b<1||a>=MAP_WIDTH-1||b>=MAP_HEIGHT-1||beforeTopo[b][a]||
               PropBlocksAt(a,b)||dist[j]>=0)continue;
            dist[j]=dist[n]+1;q[t++]=j;
        }
    }
    return -1;
}
void __real_SpatialLayoutApplyEndlessAnomalies(void);
void __wrap_SpatialLayoutApplyEndlessAnomalies(void){
    memcpy(beforeTopo,worldMap,sizeof beforeTopo);
    __real_SpatialLayoutApplyEndlessAnomalies();
    topo=(TopologyReceipt){0};
    topo.legal=MapTopologyAccepts(MapTopologyMeasure(&worldMap[0][0],MAP_WIDTH,MAP_HEIGHT));
    for(int y=1;y<MAP_HEIGHT-1;y++)for(int x=1;x<MAP_WIDTH-1;x++){
        if(!beforeTopo[y][x]&&worldMap[y][x])topo.closed++;
        if(!beforeTopo[y][x]||worldMap[y][x])continue;
        topo.open++;
        for(int k=0;k<2;k++){
            int a=x+dx4[k],b=y+dy4[k],c=x-dx4[k],d=y-dy4[k];
            if(!beforeTopo[b][a]&&!beforeTopo[d][c]&&old_distance(a,b,c,d)>=8){
                topo.shortcuts++;break;
            }
        }
    }
}
static unsigned mask(unsigned seed,int floor){
    int a[3],n=Sys256EndlessRollAnomalies(seed,Sys256EndlessStageFor(floor),a);
    unsigned m=0;for(int i=0;i<n;i++)m|=1u<<a[i];return m;
}
static unsigned choose_seed(int depth,int target,int ordinal){
    unsigned exclude=1u<<(target==END_ANOM_LIVING_WALLS?END_ANOM_FRACTURE_SPACE:END_ANOM_LIVING_WALLS);
    for(unsigned s=1;s<100000;s++){
        unsigned m=mask(s,depth);
        if((m&(1u<<target))&&!(m&exclude)&&ordinal--==0)return s;
    }
    return 0;
}
static int start_floor(int mode,int depth,int marker,unsigned run,unsigned map){
    /* Use accepted actual normal/endless entry for every new fixture.
       Explicit old rule/marker below constructs a historical save fixture,
       not a shortcut to proving a gameplay outcome. */
    LoopQueueStart(mode,0);StartGame();
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    if(currentState!=STATE_PLAYING||g_c256.mapGenVersion!=CANITY_MAPGEN_256_DENSE)return 0;
    /* Historical generators predate the deck metadata in v50. */
    if(marker<CANITY_MAPGEN_256_DENSE)VerticalNewRun(0);
    CanitySetRuleVersion(marker?CANITY_RULES_256_RC1:CANITY_RULES_LEGACY);
    Config256ResetRun(run,1);g_c256.mapGenVersion=marker;Sys256ResetRun(run);
    currentLevel=depth;difficulty=DIFF_NORMAL;g_forceMod=-2;EventResetRun();
    Config256SetSeedOverride(1,map);RunRngSeed(run);srand(map);rng_set_version(2);rng_world_seed(map);
    GenerateLevel();Config256SetSeedOverride(0,0);
    CanityKeyUp(g_bindings[ACT_MOVE_FWD]);CanityKeyUp(g_bindings[ACT_SPRINT]);
    return currentState==STATE_PLAYING&&g_c256.mapGenVersion==marker;
}
static int reach[MAP_HEIGHT*MAP_WIDTH],parent[MAP_HEIGHT*MAP_WIDTH];
static int live_reach(void){
    int q[MAP_WIDTH*MAP_HEIGHT],h=0,t=0;
    for(int i=0;i<MAP_WIDTH*MAP_HEIGHT;i++){reach[i]=-1;parent[i]=-1;}
    int sx=(int)posX,sy=(int)posY;
    if(Blocked(sx+.5f,sy+.5f))return 0;
    int n=sy*MAP_WIDTH+sx;reach[n]=0;q[t++]=n;
    while(h<t){
        n=q[h++];int x=n%MAP_WIDTH,y=n/MAP_WIDTH;
        for(int k=0;k<4;k++){
            int a=x+dx4[k],b=y+dy4[k],j=b*MAP_WIDTH+a;
            if(a<1||b<1||a>=MAP_WIDTH-1||b>=MAP_HEIGHT-1||
               reach[j]>=0||Blocked(a+.5f,b+.5f)||!AiLaneClear(x+.5f,y+.5f,a+.5f,b+.5f))continue;
            reach[j]=reach[n]+1;parent[j]=n;q[t++]=j;
        }
    }
    return t;
}
static int CanApproachFixture(float tx,float ty,float range){
    int x=(int)tx,y=(int)ty;
    for(int dy=-2;dy<=2;dy++)for(int dx=-2;dx<=2;dx++){
        int a=x+dx,b=y+dy;
        if(a<1||b<1||a>=MAP_WIDTH-1||b>=MAP_HEIGHT-1||reach[b*MAP_WIDTH+a]<0)continue;
        if(Dist2(a+.5f,b+.5f,tx,ty)<=range*range&&HasLOS(a+.5f,b+.5f,tx,ty))return 1;
    }
    return 0;
}
/* The centre of a closed panel is opaque. Aim at the near face from
   a reachable tile and require the real interaction picker to select it. */
static int CanOperatePanel(int i,const EnvWorldObject *o){
    float sx=dirX,sy=dirY; int ok=0;
    for(int y=(int)o->y-2;y<=(int)o->y+2&&!ok;y++)for(int x=(int)o->x-2;x<=(int)o->x+2;x++){
        if(x<1||y<1||x>=MAP_WIDTH-1||y>=MAP_HEIGHT-1||reach[y*MAP_WIDTH+x]<0)continue;
        float dx=o->x-x-.5f,dy=o->y-y-.5f,d=hypotf(dx,dy);
        if(d<.01f||d>1.8f)continue;
        dirX=dx/d;dirY=dy/d;
        if(EnvP1FixtureStillFocused(i,x+.5f,y+.5f)&&Env256FindNearestObject(x+.5f,y+.5f,1.8f)==i){ok=1;break;}
    }
    dirX=sx;dirY=sy;return ok;
}
static int point_reached(float x,float y){
    int a=(int)x,b=(int)y;
    return a>=1&&b>=1&&a<MAP_WIDTH-1&&b<MAP_HEIGHT-1&&reach[b*MAP_WIDTH+a]>=0;
}
static int walk_to_center(int id,int *ticks){
    float x=id%MAP_WIDTH+.5f,y=id/MAP_WIDTH+.5f;
    for(int i=0;i<180;i++){
        float a=x-posX,b=y-posY,d=hypotf(a,b);
        if(d<.055f)return 1;
        dirX=a/d;dirY=b/d;planeX=-dirY*.66f;planeY=dirX*.66f;
        float dt=fminf(.08f,fmaxf(.001f,d/9.f));
        PlayerFrameInput in=PlayerPrepareMovement(dt);
        if(!in.forward)return 0;
        float px=posX,py=posY;
        PlayerApplyMovement(dt,&in);(*ticks)++;
        if(Blocked(posX,posY)||!AiLaneClear(px,py,posX,posY)||Dist2(px,py,posX,posY)<.00000001f)return 0;
    }
    return 0;
}
static int traverse_roundtrip(int *edges,int *ticks){
    /* Walk the actual live collision BFS route to the exit, back to spawn.
       Input and move are production, but no enemy AI/vitals are advanced:
       this is a geometry traversal rather than a survival playthrough. */
    int ex=(int)exitX,ey=(int)exitY,goal=ey*MAP_WIDTH+ex;
    if(ex<1||ey<1||ex>=MAP_WIDTH-1||ey>=MAP_HEIGHT-1||reach[goal]<0)return 0;
    int route[MAP_WIDTH*MAP_HEIGHT],n=0;
    for(int at=goal;at>=0&&n<MAP_WIDTH*MAP_HEIGHT;at=parent[at])route[n++]=at;
    if(n<2)return 0;
    CanityKeyDown(g_bindings[ACT_MOVE_FWD],0);CanityKeyDown(g_bindings[ACT_SPRINT],0);
    int ok=1;
    for(int i=n-2;i>=0&&ok;i--){ok=walk_to_center(route[i],ticks);if(ok)(*edges)++;}
    for(int i=1;i<n&&ok;i++){ok=walk_to_center(route[i],ticks);if(ok)(*edges)++;}
    CanityKeyUp(g_bindings[ACT_SPRINT]);CanityKeyUp(g_bindings[ACT_MOVE_FWD]);
    return ok;
}
typedef struct {int boxes,eligible,boxRecess,hides,hideRecess,fixtures,fixed,fixtureRecess,breakerRecess;} Counts;
static int fixed_kind(int k){
    return k!=ENV_OBJ_MINE_CART&&k!=ENV_OBJ_MOVABLE_SHELF&&k!=ENV_OBJ_ROLL_SHUTTER&&
           k!=ENV_OBJ_ISO_CURTAIN&&k!=ENV_OBJ_BROKEN_GLASS&&k!=ENV_OBJ_PUDDLE;
}
static Counts inspect(int strict){
    Counts c={0};
    for(int i=0;i<containerCount;i++)if(containers[i].active){
        const Container *o=&containers[i];const SpatialAnchor *a=SpatialAnchorFind(ANCHOR_CONTAINER,i);
        c.boxes++;
        c.eligible+=!o->mimicHost&&!o->mimicShell&&!RoomThemeVaultChest(i)&&o->content!=EVENT_CACHE_CONTENT;
        if(a&&a->recess)c.boxRecess++;
        if(strict&&!o->mimicHost&&!o->mimicShell&&!RoomThemeVaultChest(i))
            CHECK(CanApproachFixture(o->x,o->y,INTERACT_RANGE),"reachable ordinary box actual LOS/range");
    }
    for(int i=0;i<hideSpotCount;i++)if(hideSpots[i].active){
        const SpatialAnchor *a=SpatialAnchorFind(ANCHOR_HIDESPOT,i);
        c.hides++;if(a&&a->recess)c.hideRecess++;
        if(strict)CHECK(CanApproachFixture(hideSpots[i].x,hideSpots[i].y,1.2f),"reachable hiding furniture");
    }
    const SpatialAnchor *b=SpatialAnchorFind(ANCHOR_BREAKER,0);
    c.breakerRecess=!!(b&&b->recess);
    if(strict)for(int i=0;i<SpatialAnchorCount();i++){
        const SpatialAnchor *a=SpatialAnchorAt(i);
        if(!a->recess)continue;
        float x=0,y=0;
        CHECK(SpatialAlcoveGeometryAt(a->x,a->y,NULL,NULL,&x,&y),"independent actual blind-wall geometry");
        CHECK(point_reached(x,y)&&!Blocked(x,y)&&HasLOS(x,y,a->x,a->y)&&
            !AiLaneClear(x,y,a->x,a->y)&&Blocked(a->x,a->y),"front stays reachable; occupied recess is solid to a swept actor");
    }
    for(int i=0;i<Env256WorldObjectCount();i++){
        const EnvWorldObject *o=Env256WorldObjectAt(i);
        if(!o||!o->active)continue;
        c.fixtures++;c.fixed+=fixed_kind(o->kind);
        float x,y;int recess=SpatialAlcoveGeometryAt(o->x,o->y,NULL,NULL,&x,&y);
        if(recess&&fixed_kind(o->kind))c.fixtureRecess++;
        if(strict){
            int panel=o->kind==ENV_OBJ_DECAYED_PLANK||o->kind==ENV_OBJ_ACCESS_DOOR;
            CHECK(panel?CanOperatePanel(i,o):CanApproachFixture(o->x,o->y,1.8f),"actual fixture accessible from reachable corridor");
            if(recess)CHECK(point_reached(x,y)&&HasLOS(x,y,o->x,o->y),"fixture recess true walk/LOS");
        }
    }
    if(strict)CHECK(CanApproachFixture(breaker.x,breaker.y,INTERACT_RANGE),"breaker actual approach");
    return c;
}
static unsigned hash_mix(unsigned h,const void *p,size_t n){
    const unsigned char *b=p;for(size_t i=0;i<n;i++)h=(h^b[i])*16777619u;return h;
}
static unsigned digest(void){
    unsigned h=hash_mix(2166136261u,worldMap,sizeof worldMap);
    h=hash_mix(h,&containerCount,sizeof containerCount);h=hash_mix(h,&hideSpotCount,sizeof hideSpotCount);
    for(int i=0;i<containerCount;i++){
        unsigned q[6]={(unsigned)containers[i].active,(unsigned)(containers[i].x*100+.5f),(unsigned)(containers[i].y*100+.5f),
            (unsigned)containers[i].content,(unsigned)containers[i].locked,(unsigned)containers[i].mimicHost};
        h=hash_mix(h,q,sizeof q);
    }
    for(int i=0;i<hideSpotCount;i++){
        unsigned q[3]={(unsigned)hideSpots[i].active,(unsigned)(hideSpots[i].x*100+.5f),(unsigned)(hideSpots[i].y*100+.5f)};
        h=hash_mix(h,q,sizeof q);
    }
    unsigned b[4]={(unsigned)(breaker.x*100+.5f),(unsigned)(breaker.y*100+.5f),
                  (unsigned)(exitX*100+.5f),(unsigned)(exitY*100+.5f)};
    return hash_mix(h,b,sizeof b);
}
static void legacy_roundtrip(void){
    const int markers[]={0,CANITY_RULES_256_RC1,CANITY_MAPGEN_256_ALCOVE,CANITY_MAPGEN_256_DENSE};
    for(int i=0;i<4;i++){
        int marker=markers[i];
        if(!start_floor(START_NORMAL,3,marker,991,8541)){CHECK(0,"historical generated fixture entry");continue;}
        unsigned first=digest();
        if(!start_floor(START_NORMAL,3,marker,991,8541)){CHECK(0,"historical repeat entry");continue;}
        CHECK(digest()==first,"same seed produces same required map/object coordinates");
        SaveGame();CHECK(g_saveState==1&&!g_saveError,"actual native save");
        CHECK(LoadSettings()&&SaveHasPendingRun(),"actual native LoadSettings");
        ContinueRun();CHECK(g_c256.mapGenVersion==marker&&digest()==first,"cold Continue exact marker and coordinates");
        printf("legacy,%d,3,991,8541,%08x\n",marker,first);
        currentLevel=4;Config256SetSeedOverride(1,9474);GenerateLevel();Config256SetSeedOverride(0,0);
        CHECK(g_c256.mapGenVersion==marker,"existing run retains layout marker on next floor");
    }
}
int main(void){
    if(!getenv("CANITY_DATA_DIR")||!getenv("CANITY_DATA_DIR")[0]||g_hwnd)return 2;
    int positives[2]={0},cases[2]={0},count=0;
    int boxes=0,eligible=0,br=0,hides=0,hr=0,fixtures=0,fixed=0,fr=0,oldBoxes=0,oldBR=0,oldHides=0,oldHR=0,edges=0,ticks=0;
    puts("mode,floor,run_seed,map_seed,anomaly,actual_room_seed,prior_total_boxes,prior_recess_boxes,prior_all_fixed_fixtures,prior_recess_fixed_fixtures,all_boxes,eligible_boxes,recess_boxes,all_hide,hide_recess,all_fixtures,fixed_fixtures,fixture_recess,breaker_recess,opened_by_anomaly,certified_shortcuts,removed_by_anomaly,walk_edges,walk_ticks,digest");
    for(int mode=0;mode<2;mode++)for(int f=1;f<=(mode?4:8);f++)for(int k=0;k<6;k++){
        int depth=mode?(int[]){11,18,26,36}[f-1]:f;
        int target=mode?(k<3?END_ANOM_LIVING_WALLS:END_ANOM_FRACTURE_SPACE):-1;
        unsigned run=mode?choose_seed(depth,target,k%3):991u+k;
        unsigned map=(unsigned)(k+1)*7919u+(unsigned)depth*311u;
        if(!run||!start_floor(mode?START_ENDLESS:START_NORMAL,depth,CANITY_MAPGEN_256_ALCOVE,run,map)){
            CHECK(0,"actual 257 paired floor");continue;
        }
        Counts old=inspect(0);CHECK(topo.open==0&&topo.closed==0,"historical generation unchanged by new anomaly cutting");
        if(!start_floor(mode?START_ENDLESS:START_NORMAL,depth,CANITY_MAPGEN_256_DENSE,run,map)){
            CHECK(0,"actual 258 entry");continue;
        }
        count++;CHECK(!topo.closed,"actual anomaly never closes existing terrain");
        if(mode){
            int a=target==END_ANOM_LIVING_WALLS?0:1;cases[a]++;
            CHECK(Sys256ExpandedAnomaly(target),"selected seed really has target anomaly");
            if(topo.open>0){positives[a]++;CHECK(topo.legal,"actual anomaly cuts legal topology");}
            if(target==END_ANOM_FRACTURE_SPACE&&topo.open>0)CHECK(topo.shortcuts>0,"real shortcut joins previously distant walkable endpoints");
        }
        CHECK(live_reach()>0,"actual start can walk");
        MapCheck m;CHECK(MapValidateRequiredRoute256(&m)&&SpatialAnchorAllRequiredReachable(),"real required route");
        CHECK(MapTopologyAccepts(MapTopologyMeasure(&worldMap[0][0],MAP_WIDTH,MAP_HEIGHT)),"final raw terrain topology legal");
        Counts c=inspect(1);int e=0,t=0;CHECK(traverse_roundtrip(&e,&t),"real movement to exit and return");
        boxes+=c.boxes;eligible+=c.eligible;br+=c.boxRecess;hides+=c.hides;hr+=c.hideRecess;
        fixtures+=c.fixtures;fixed+=c.fixed;fr+=c.fixtureRecess;oldBoxes+=old.boxes;oldBR+=old.boxRecess;oldHides+=old.hides;oldHR+=old.hideRecess;edges+=e;ticks+=t;
        printf("%d,%d,%u,%u,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%08x\n",
            mode,depth,run,map,target,roomSeedUsed,old.boxes,old.boxRecess,old.fixed,old.fixtureRecess,c.boxes,c.eligible,c.boxRecess,c.hides,c.hideRecess,c.fixtures,c.fixed,c.fixtureRecess,c.breakerRecess,topo.open,topo.shortcuts,topo.closed,e,t,digest());
        fflush(stdout);
    }
    CHECK(count==72,"all 72 actual paired floors executed");
    CHECK(positives[0]>0&&positives[1]>0,"both new anomalies have actual edited terrain (safe fallbacks recorded)");
    CHECK(hides>0&&boxes>0&&fixed>0&&hr*oldHides>oldHR*hides&&br*oldBoxes>oldBR*boxes&&fr>0,
          "higher true alcove rates vs same-seed 257 and actual fixed fixture recesses");
    fprintf(stderr,"dense layout %d cases: boxes %d/%d eligible %d vs old %d/%d, hide %d/%d vs old %d/%d, fixtures recess %d/%d fixed, %d total; living %d/%d fracture %d/%d; actual walk edges %d ticks %d\n",
        count,br,boxes,eligible,oldBR,oldBoxes,hr,hides,oldHR,oldHides,fr,fixed,fixtures,positives[0],cases[0],positives[1],cases[1],edges,ticks);
    legacy_roundtrip();
    fprintf(stderr,"dense world checks=%d failures=%d\n",checks,failures);
    return failures?1:0;
}
