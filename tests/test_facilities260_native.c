/* T05/T06: use live generated fixtures and production hold/use/tick entry points.
 * No player data and no warmed gameplay outcome is imported. Target positioning is
 * directed; this is not a natural full-playthrough or an aesthetic acceptance. */
#include "game.h"
#include "state.h"
#include "spatial_anchor.h"
#include "event_runtime.h"
#include "tactical_tools.h"
#include "airlock.h"
#include "airlock_p6.h"
#include "protocol.h"
#include "config_256.h"
#include "environment_facility_p1.h"
#include "env_shelf260.h"
#include "environment_p1_wire.h"
#include "entity.h"
#include "map_rooms.h"
#include "room_theme.h"
#include "tactical_256.h"
#include "sound_event.h"
#include "world_api.h"
#include "player_api.h"
#include "loop_api.h"
#include "loop_private.h"
#include "shop.h"
#include "present_api.h"
#include "vertical258.h"
#include "lockbox.h"
#include <stdio.h>
static int failed,checks, exercised[24],present[24],alts[3],lockers[3],maps;
#define CHECK(c) do{checks++;if(!(c)){failed++;fprintf(stderr,"FAIL line %d seed %d kind %d slot %d: %s\n",__LINE__,roomSeedUsed,o?(int)o->kind:-1,idx,#c);}}while(0)
static void tick(float t){for(int i=0,n=(int)ceilf(t*60);i<n;i++)Env256Tick(t/n);}
int __wrap_PlatFocused(void){return 1;}
static int refused[24];
static float startX,startY;
static int reachFromSpawn(float tx,float ty){
    int q[MAP_WIDTH*MAP_HEIGHT],prev[MAP_WIDTH*MAP_HEIGHT],path[MAP_WIDTH*MAP_HEIGHT],cnt=0,h=0,t=0;
    int a=(int)startY*MAP_WIDTH+(int)startX,b=(int)ty*MAP_WIDTH+(int)tx;
    memset(prev,-1,sizeof prev);prev[a]=a;q[t++]=a;
    int d[]={1,-1,MAP_WIDTH,-MAP_WIDTH};
    while(h<t&&prev[b]<0){int v=q[h++];for(int k=0;k<4;k++){
        int u=v+d[k];if(u<0||u>=MAP_HEIGHT*MAP_WIDTH||prev[u]>=0)continue;
        float x=u%MAP_WIDTH+.5f,y=u/MAP_WIDTH+.5f;
        if(Blocked(x,y)||Env256MovementSegmentBlocked(v%MAP_WIDTH+.5f,v/MAP_WIDTH+.5f,x,y))continue;
        prev[u]=v;q[t++]=u;
    }}
    if(prev[b]<0)return 0;
    for(int v=b;v!=a;v=prev[v])path[cnt++]=v;
    posX=startX;posY=startY;
    while(cnt>=0){float x=posX,y=posY,gx=tx,gy=ty;
        if(cnt>0){int u=path[cnt-1];gx=u%MAP_WIDTH+.5f;gy=u/MAP_WIDTH+.5f;}
        for(int i=1;i<=8;i++){float px=x+(gx-x)*i/8,py=y+(gy-y)*i/8;
            if(Blocked(px,py)||Env256MovementSegmentBlocked(posX,posY,px,py))return 0;
            posX=px;posY=py;
        }cnt--;
    }return 1;
}
static int face(const EnvWorldObject *o,int idx){
    const float rr[]={.78f,1.04f,1.38f,.55f};
    for(int r=0;r<4;r++)for(int j=0;j<24;j++){
        float ang=j*.26179939f,x=o->x+rr[r]*cosf(ang),y=o->y+rr[r]*sinf(ang);
        if(o->kind==ENV_OBJ_ROLL_SHUTTER && rr[r]<1.f)continue;
        if(Blocked(x,y)||VHDeck((int)x,(int)y)!=VHDeck((int)o->x,(int)o->y))continue;
        dirX=-cosf(ang);dirY=-sinf(ang);
        if(Env256FindNearestObject(x,y,1.8f)!=idx||!reachFromSpawn(x,y))continue;
        if(Env256FindNearestObject(posX,posY,1.8f)==idx)return 1;
    }return 0;
}
static int use(int idx){char msg[128]={0};int ok=Env256InteractObject(idx,posX,posY,msg,sizeof msg);if(!ok&&Env256WorldObjectAt(idx)->kind==ENV_OBJ_ROLL_SHUTTER)printf("shutter refusal: %s\n",msg);return ok;}
static int hold(int idx,float *sec){if(!Tact256FixtureStart(idx))return 0;
    int finished=0;for(int i=1;i<=300&&!finished;i++){
        if(Tact256EnvTick(1.f/60)){finished=1;*sec=i/60.f;}
    }return finished;
}
static void roundtrip(int idx,EnvWorldObject *o){
    unsigned char bytes[P1_ENV_MAX];int len=EnvP1CaptureInstances(bytes,sizeof bytes);
    int state=o->state,uses=o->usesLeft,source=SoundEventTotalEmitted(),money=carryGold;
    unsigned id=o->p1.stableId;float time=o->timer,power=battery,health=sanity;
    CHECK(len>P1_ENV_HEAD);if(len<=P1_ENV_HEAD)return;
    /* Change only the model-owned POJO after capture; force decoder to recover
       rather than accidentally checking the same undisturbed live instance. */
    o->state=29;o->timer=0;o->usesLeft=250;
    CHECK(EnvP1RestoreInstances(bytes,(size_t)len));
    CHECK(o->p1.stableId==id&&o->state==state&&o->usesLeft==uses&&o->timer==time);
    CHECK(battery==power&&sanity==health&&carryGold==money&&SoundEventTotalEmitted()==source);
}
static int grantCount(int code){return code==2?(int)battery:code==3?(int)sanity:code==10?carryGold:InventoryCount(code<6?1:code-4);}
static void lockerMatrix(void){
    for(int code=2;code<=6;code+=code==2?1:3){
        /* Controlled isolated ledger, each seeded ordinary lender and retained
           survival donor represented by a different real container. */
        int idx=0;trainingMode=1;roomTheme.active=0;currentState=STATE_PLAYING;
        float x=startX,y=startY;
        if(EnvP1PracticeFixture(ENV_OBJ_EMERGENCY_LOCKER,x,y,1,0)<0){failed++;return;}
        EnvWorldObject *o=EnvP1WorldObjectMutable(idx);if(!o){failed++;return;}
        /* Different real donor indices are available for each case. Retain
           ample optional offers plus at least one protected direct supply. */
        containerCount=MAX_CONTAINERS;memset(containers,0,sizeof containers);
        for(int j=0;j<containerCount;j++)containers[j]=(Container){.active=1,.content=code,.x=x,.y=y};
        CHECK(EnvP1FacilitySpawnPlan(o,8)&&o->p1.reward==code);
        if(!o->p1.containerRef)continue;
        int ref=o->p1.containerRef-1;posX=o->x;posY=o->y;CHECK(use(idx)&&o->state==1);
        int *stock=code==6?&smokeBombs:NULL;battery=5;sanity=5;if(stock)*stock=0;
        int old=grantCount(code);containers[ref].searched=0;
        CHECK(!use(idx)&&grantCount(code)==old&&o->state==1);
        containers[ref].searched=1;CHECK(use(idx)&&grantCount(code)>old&&!use(idx));roundtrip(idx,o);CHECK(!use(idx));
    }
}
static void rejectAtDistance(int idx,EnvWorldObject *o){
    if(refused[o->kind])return;
    EnvWorldObject before=*o;int gold=carryGold,sfx=SoundEventTotalEmitted();float power=battery,hp=sanity,st=stamina;
    char msg[128];
    CHECK(!Env256InteractObject(idx,o->x+16,o->y,msg,sizeof msg)
        &&!memcmp(&before,o,sizeof before)&&carryGold==gold&&hp==sanity&&power==battery&&st==stamina&&sfx==SoundEventTotalEmitted());
    /* Force an active cooldown entry once, then restore it so the positive
       natural placement tests continue with the original generation snapshot. */
    float old=o->cooldown;o->cooldown=5;
    CHECK(!Env256InteractObject(idx,o->x,o->y,msg,sizeof msg)&&msg[0]&&carryGold==gold&&power==battery&&st==stamina);
    o->cooldown=old;refused[o->kind]=1;
}
static void modalClock(void){
    int idx=0;ResetRunModeFlags();currentState=STATE_MAIN_MENU;runInProgress=0;
    LoopQueueStart(START_NORMAL,0);StartGame();if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    trainingMode=1;roomTheme.active=0;
    EnvP1PracticeFixture(ENV_OBJ_MECH_CLOCK,posX,posY,1,0);EnvWorldObject *o=EnvP1WorldObjectMutable(idx);
    CHECK(o&&o->kind==ENV_OBJ_MECH_CLOCK);if(!o)return;
    CHECK(use(idx)&&o->state==1);hideSpotCount=1;hideSpots[0]=(HideSpot){.active=1,.x=posX,.y=posY};hiddenIn=0;
    trainingMode=0;safeRoom.active=0;
    StorySave258 retained=VerticalCapture(1,posX,posY);retained.generation=3;VerticalRestore(retained);AirP6Restore(NULL);
    CanityKeyDown(g_bindings[ACT_UPGRADE],0);CanityKeyUp(g_bindings[ACT_UPGRADE]);
    Update(.02f);
    CHECK(currentState==STATE_SAFEHOUSE);float before=o->timer;
    for(int i=0;i<8;i++)Update(.02f);
    CHECK(currentState==STATE_SAFEHOUSE&&fabsf(o->timer-(before-.16f))<.004f);
    PauseGame();before=o->timer;for(int i=0;i<8;i++)Update(.02f);
    CHECK(currentState==STATE_PAUSED&&o->timer==before);
    currentState=STATE_PLAYING;hiddenIn=-1;containers[0]=(Container){.active=1,.locked=1,.x=posX+.5f,.y=posY,.lockType=LOCK_TYPE_OVERLOAD};
    containerCount=1;LockOpenFor(0,LOCK_TYPE_OVERLOAD);CHECK(lockActive);
    before=o->timer;for(int i=0;i<8;i++)Update(.02f);
    CHECK(lockActive&&fabsf(o->timer-(before-.16f))<.004f);CloseLockOverlay();
}
static void testOne(int idx,EnvWorldObject *o){
    if(o->kind==ENV_OBJ_MINE_CART||o->kind==ENV_OBJ_MOVABLE_SHELF)return;
    if(o->kind==ENV_OBJ_PUDDLE){char msg[128];posX=o->x;posY=o->y;SoundEventResetStats();
        CHECK(Env256FindNearestObject(posX,posY,1.8f)!=idx&&!Env256InteractObject(idx,posX,posY,msg,sizeof msg)&&SoundEventTotalEmitted()==0);exercised[o->kind]=1;return;}
    if(!face(o,idx))return;
    float sec=0;battery=1;sanity=35;hiddenIn=-1;lockActive=0;int before=breakerOpen;
    switch(o->kind){
        case ENV_OBJ_LEAK_PIPE:CHECK(hold(idx,&sec)&&o->state==1&&o->timer==5);
            roundtrip(idx,o);CHECK(EnvP1JetAt(o,o->x+o->dirX*.6f,o->y+o->dirY*.6f)&&!EnvP1JetAt(o,o->x-o->dirX,o->y-o->dirY));tick(5.1f);CHECK(o->state==2&&!use(idx));break;
        case ENV_OBJ_HANGING_CARGO:CHECK(hold(idx,&sec)&&o->state==1);
            posX=o->x;posY=o->y;tick(.82f);CHECK(o->state==1);
            posX+=3;monHunters[0].active=1;monHunters[0].x=o->x;monHunters[0].y=o->y;monHunters[0].stun=0;tick(.26f);
            roundtrip(idx,o);CHECK(o->state==2&&monHunters[0].stun>=2.49f&&Env256CellBlockedByShutterOrShelf(o->x,o->y));
            tick(8.05f);CHECK(o->state==3&&!Env256CellBlockedByShutterOrShelf(o->x,o->y));monHunters[0].active=0;break;
        case ENV_OBJ_BROADCAST: {
            CHECK(EnvP1FixtureLocalReach(o->x,o->y,o->p1.pairX,o->p1.pairY,24));
            CHECK(!EnvP1FixtureLocalReach(o->x,o->y,o->p1.pairX,o->p1.pairY,11));
            SoundEventResetStats();CHECK(use(idx)&&o->state==1&&!use(idx));tick(2.91f);roundtrip(idx,o);CHECK(o->state==1&&SoundEventTotalEmitted()==0);tick(.15f);CHECK(o->state==2&&SoundEventLastKind()==SK_REMOTE);tick(6.02f);CHECK(o->state==3&&!use(idx));break;
        }
        case ENV_OBJ_DISTRIBUTION_BOX:
            CHECK(use(idx)&&o->state==1);CHECK(!use(idx)&&o->state==1&&o->usesLeft==1);tick(.17f);CHECK(EnvP1FacilityChoice(idx,1));battery=BatteryMax();
            CHECK(!use(idx)&&o->usesLeft==1&&o->state==1);
            EnvP1CancelFacilityChoices();CHECK(!o->state&&use(idx));tick(.17f);CHECK(EnvP1FacilityChoice(idx,-1)&&use(idx));
            CHECK(o->state==4&&!o->usesLeft);roundtrip(idx,o);tick(1.93f);CHECK(o->state==4);tick(.10f);CHECK(o->state==5&&!use(idx));break;
        case ENV_OBJ_EMERGENCY_LOCKER:{
            int item=o->p1.reward,ref=o->p1.containerRef;if(EnvP5Generation()){CHECK(!ref && (o->p1.flags&P5_STOCK) && (item==2||item==4));}
            else {CHECK(ref>0&&ref<=containerCount&&EnvP1OptionalStockReserved(ref,item));}
            CHECK(use(idx)&&o->state==1);
            battery=BatteryMax();sanity=SanityMax();int *tool=NULL;
            if(item==4||item==5)tool=&bottles;else if(item==6)tool=&smokeBombs;else if(item==7)tool=&gluePots;else if(item==8)tool=&echoBolts;else if(item==9)tool=&decoys;
            if(tool)*tool=RunItemCap(item<6?1:item-4);
            CHECK(!use(idx)&&o->state==1);if(tool)*tool=0;battery=2;sanity=10;int prior=grantCount(item);
            CHECK(use(idx)&&o->state==2&&grantCount(item)>prior&&!use(idx));roundtrip(idx,o);CHECK(!use(idx));break;
        }
        case ENV_OBJ_DECAYED_PLANK:
            CHECK(Env256CellBlockedByShutterOrShelf(o->x,o->y));CHECK(hold(idx,&sec)&&fabsf(sec-2)<.05f&&o->state);
            roundtrip(idx,o);CHECK(!Env256CellBlockedByShutterOrShelf(o->x,o->y)&&!Env256HardSightBlocked(o->x-.2f,o->y-.2f,o->x+.2f,o->y+.2f));break;
        case ENV_OBJ_ACCESS_DOOR:{
            CHECK(hold(idx,&sec)&&o->state==1);
            if(o->p1.variant==1){int prior=grantCount(o->p1.reward);CHECK(use(idx)&&grantCount(o->p1.reward)>prior&&!use(idx));}
            else if(o->p1.variant==2){CHECK(o->p1.containerRef>0&&hideSpots[o->p1.containerRef-1].active);}
            else CHECK(!Env256CellBlockedByShutterOrShelf(o->x,o->y));
            break;
        }
        case ENV_OBJ_SERVICE_CAB:CHECK(hold(idx,&sec)&&fabsf(sec-2)<.05f&&o->state&&fabsf(battery-(1+.15f*BatteryMax()))<.01f);
            CHECK(EnvP1ServiceLamp(o->x,o->y)>0&&!use(idx)&&breakerOpen==before);break;
        case ENV_OBJ_VENT_FAN: CHECK(use(idx)&&o->state==1&&!EnvP1FanArea(o->x,o->y,6));tick(.55f);
            CHECK(o->state==2&&EnvP1FanArea(o->x,o->y,6));tick(12.02f);CHECK(!o->state&&o->cooldown>34.6f&&!use(idx));break;
        case ENV_OBJ_BROKEN_GLASS:case ENV_OBJ_BIO_MEMBRANE:
            CHECK(hold(idx,&sec)&&o->state&&fabsf(sec-(o->kind==ENV_OBJ_BROKEN_GLASS?1.5f:1.3f))<.05f);CHECK(!use(idx));break;
        case ENV_OBJ_EMERG_GEN: battery=BatteryMax();CHECK(!use(idx));battery=0;CHECK(use(idx)&&fabsf(battery-.25f*BatteryMax())<.01f);break;
        case ENV_OBJ_MECH_CLOCK:CHECK(use(idx)&&!use(idx)&&o->timer==4);tick(4.05f);CHECK(o->state==0);break;
        case ENV_OBJ_FIRE_ALARM:{int left=o->usesLeft;CHECK(use(idx)&&o->timer==10&&o->usesLeft==left-1);tick(10.10f);CHECK(!o->state);break;}
        case ENV_OBJ_ROLL_SHUTTER:CHECK(use(idx)&&o->timer==8);tick(8.1f);CHECK(o->state==0);break;
        case ENV_OBJ_BREAKER_SUB:case ENV_OBJ_STEAM_VALVE:CHECK(hold(idx,&sec));break;
        default:CHECK(use(idx));break;
    }
    exercised[o->kind]=1;
}
static void branchPower(void){
    ResetRunModeFlags();currentLevel=3;Config256SetSeedOverride(1,4018);GenerateLevel();
    int idx=1;EnvWorldObject *b=EnvP1WorldObjectMutable(0),*o=EnvP1WorldObjectMutable(idx);
    CHECK(o&&b);if(!o||!b)return;for(int i=0;i<Env256WorldObjectCount();i++)EnvP1WorldObjectMutable(i)->active=0;
    g_c256.mapGenVersion=CANITY_MAPGEN_256_DENSE;grid257.count=0;levelEvent=-1;
    currentState=STATE_PLAYING;trainingMode=dailyMode=campaignMode=isEndlessRun=0;
    memset(worldMap,1,sizeof worldMap);for(int x=3;x<=17;x++)worldMap[8][x]=0;
    *b=(EnvWorldObject){.active=1,.kind=ENV_OBJ_BREAKER_SUB,.x=5.5f,.y=8.5f,.usesLeft=8};
    *o=(EnvWorldObject){.active=1,.kind=ENV_OBJ_VENT_FAN,.x=7.5f,.y=8.5f,.usesLeft=8};
    int mainPower=breakerOpen;posX=o->x;posY=o->y;char msg[128];
    CHECK(!Env256InteractObject(idx,posX,posY,msg,sizeof msg)&&msg[0]&&!o->state);
    CHECK(Env256InteractObject(0,b->x,b->y,msg,sizeof msg)&&b->state&&breakerOpen==mainPower);
    CHECK(use(idx));tick(.55f);CHECK(o->state==2&&EnvP1FanArea(o->x,o->y,6));
    CHECK(Env256InteractObject(0,b->x,b->y,msg,sizeof msg)&&!b->state);tick(.02f);
    CHECK(!o->state&&o->cooldown>34.9f&&!EnvP1FanArea(o->x,o->y,6)&&breakerOpen==mainPower);
    /* Starts behind an actual solid tile. These cells are just 2 apart in
       space, but not reachable via a competing route -> unrelated circuit. */
    b->x=9.5f;worldMap[8][8]=1;o->cooldown=0;
    CHECK(use(idx));tick(.55f);CHECK(o->state==2);
    levelEvent=EV_BLACKOUT;tick(.02f);CHECK(!o->state);o->cooldown=0;CHECK(!use(idx));levelEvent=-1;
}
/* Compare the same gameplay collision graph with/without one physical side
   barrier. Check interactions from player spawn, not just Euclidean distance. */
#define FH_N (MAP_WIDTH*MAP_HEIGHT)
static void accessibility(unsigned char *d){
    int q[FH_N],h=0,t=0,a=(int)startY*MAP_WIDTH+(int)startX,ds[]={1,-1,MAP_WIDTH,-MAP_WIDTH};
    memset(d,0,FH_N);d[a]=1;q[t++]=a;
    while(h<t){int v=q[h++];for(int k=0;k<4;k++){int u=v+ds[k];if(u<0||u>=FH_N||d[u])continue;
        float x=u%MAP_WIDTH+.5f,y=u/MAP_WIDTH+.5f;if(Blocked(x,y)||
            Env256MovementSegmentBlocked(v%MAP_WIDTH+.5f,v/MAP_WIDTH+.5f,x,y))continue;
        d[u]=1;q[t++]=u;}}
}
static int approach(const unsigned char *d,float x,float y){
    int i=(int)x,j=(int)y;
    for(int k=-1;k<=1;k++)for(int z=-1;z<=1;z++){
        int a=i+k,b=j+z;if(a<0||b<0||a>=MAP_WIDTH||b>=MAP_HEIGHT||!d[b*MAP_WIDTH+a])continue;
        if(Dist2(x,y,a+.5f,b+.5f)<2.56f&&HasLOS(a+.5f,b+.5f,x,y))return 1;
    }return 0;
}
static int routeComparisons[24],objectiveComparisons;
static void compareRoutes(int idx,EnvWorldObject *o){
    int kind=o->kind;if(routeComparisons[kind]>=4)return;
    int closed=kind==ENV_OBJ_HANGING_CARGO?2:kind==ENV_OBJ_ROLL_SHUTTER?1:
        kind==ENV_OBJ_DECAYED_PLANK||(kind==ENV_OBJ_ACCESS_DOOR&&o->p1.variant==0)?0:-1;
    if(closed<0)return;
    int open=kind==ENV_OBJ_ROLL_SHUTTER?0:kind==ENV_OBJ_HANGING_CARGO?3:1,orig=o->state;
    unsigned char parked[FH_N],blocked[FH_N];o->state=open;accessibility(parked);o->state=closed;accessibility(blocked);o->state=orig;
    float xx[MAX_CONTAINERS+2],yy[MAX_CONTAINERS+2];int n=0;
    xx[n]=exitX;yy[n++]=exitY;if(breaker.active){xx[n]=breaker.x;yy[n++]=breaker.y;}
    for(int i=0;i<containerCount;i++)if(containers[i].active&&containers[i].content==1){xx[n]=containers[i].x;yy[n++]=containers[i].y;}
    for(int i=0;i<n;i++)if(approach(parked,xx[i],yy[i])){CHECK(approach(blocked,xx[i],yy[i]));objectiveComparisons++;}
    routeComparisons[kind]++;
}
static void lockerThemes(void){
    int counts[3]={0},seeds[3]={0},n=0;
    for(int nseed=3204;nseed<3332;nseed++){currentLevel=2;Config256SetSeedOverride(1,nseed);GenerateLevel();n++;
        for(int i=0;i<Env256WorldObjectCount();i++){const EnvWorldObject *o=Env256WorldObjectAt(i);
            if(o->active&&o->kind==ENV_OBJ_EMERGENCY_LOCKER&&(unsigned)o->p1.variant<3){
                int j=o->p1.variant;counts[j]++;if(!seeds[j])seeds[j]=nseed;
            }}
        if(counts[0]&&counts[1]&&counts[2])break;
    }
    printf("F2 extras: maps %d; power/tool/sanity %d/%d/%d; first seeds %d/%d/%d\n",
        n,counts[0],counts[1],counts[2],seeds[0],seeds[1],seeds[2]);
    if(!(counts[0]&&counts[1]&&(EnvP5Generation()?counts[2]==0:counts[2]>0)))failed++;
}
int main(void){
    if(!getenv("CANITY_DATA_DIR")||!getenv("CANITY_DATA_DIR")[0])return 2;
    ResetRunModeFlags();trainingMode=dailyMode=campaignMode=isEndlessRun=0;protocolRun.story=0;currentState=STATE_PLAYING;
    CanitySetRuleVersion(CANITY_RULES_256_RC1);g_c256.mapGenVersion=CANITY_MAPGEN_256_DENSE;
    if(getenv("CANITY_P4_LAYOUT"))EnvP5RestoreOldGeneration();
    for(int s=1;s<=84;s++){maps++;currentLevel=1+(s-1)%7;Config256SetSeedOverride(1,s);GenerateLevel();startX=posX;startY=posY;
        memset(monHunters,0,sizeof monHunters);memset(lightBeasts,0,sizeof lightBeasts);
        int n=Env256WorldObjectCount();for(int j=0;j<n;j++){EnvWorldObject *o=EnvP1WorldObjectMutable(j);
          if(o&&o->active&&EnvP1FloorActive()){present[o->kind]++;rejectAtDistance(j,o);compareRoutes(j,o);
            if(o->kind==ENV_OBJ_ACCESS_DOOR&&o->p1.variant>=0&&o->p1.variant<3)alts[o->p1.variant]++;
            if(o->kind==ENV_OBJ_EMERGENCY_LOCKER&&o->p1.variant>=0&&o->p1.variant<3)lockers[o->p1.variant]++;
            if(!exercised[o->kind])testOne(j,o);}}
        int missing=0;for(int k=0;k<24;k++)if(k!=4&&k!=5&&!exercised[k])missing++;if(!missing&&s>=56)break;
    }
    lockerThemes();lockerMatrix();modalClock();branchPower();
    printf("Barrier state pairs: shutter/cargo/plank/access %d/%d/%d/%d, previously reachable objective approaches checked %d\n",
        routeComparisons[6],routeComparisons[19],routeComparisons[23],routeComparisons[16],objectiveComparisons);
    if(!objectiveComparisons||!routeComparisons[6]||!routeComparisons[19]||!routeComparisons[23]||!routeComparisons[16])failed++;
    for(int k=0;k<24;k++)if(!refused[k]){fprintf(stderr,"missing refusal: id=%d\n",k);failed++;}
    for(int k=0;k<24;k++)if(k!=4&&k!=5){printf("id=%02d generated=%d operated=%d\n",k,present[k],exercised[k]);failed+=!exercised[k];}
    printf("natural maps=%d; access shortcut/supply/hide=%d/%d/%d; locker power/tool/sanity=%d/%d/%d\n",maps,alts[0],alts[1],alts[2],lockers[0],lockers[1],lockers[2]);
    printf("T05/T06 native: %d checks, %d failures incl missing coverage\n",checks,failed);return failed!=0;
}
