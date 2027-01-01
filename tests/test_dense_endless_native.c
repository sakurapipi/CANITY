/* Fixed-seed, two-depth production effects specialization. Fixture inputs
 * set only initial resource/stance/actor conditions, never the tested
 * outcome, selected anomaly or boon rank. New mode entry and generated
 * floor are real. Each row exposes raw observations and an explicit gate. */
#include "game.h"
#include "state.h"
#include "lockbox.h"
#include "config_256.h"
#include "system_256.h"
#include "world_api.h"
#include "player_api.h"
#include "player_tick.h"
#include "loop_api.h"
#include "loop_private.h"
#include "environment_256.h"
#include "event_runtime.h"
#include "spatial_anchor.h"
#include "interaction.h"
#include "tactical_256.h"
#include "tactical_tools.h"
#include "core_rng.h"
#include "protocol.h"
#include "difficulty.h"
#include "map_rooms.h"
#include "room_theme.h"
#include "ai_steering.h"
#include "sound_event.h"
#include "suspicion.h"
#include "entity.h"
#include "predatory_256.h"
#include "spider.h"
#include "warden.h"
#include "mimic.h"
#include "wallet.h"
#include "wrench.h"
#include "wrist_target.h"
#include "run_economy.h"
#include "threat.h"
#include "threat_tier.h"
#include "render.h"
#include "sprites.h"
#include "present_api.h"
#include "save.h"
#include "plat.h"
#include <stdio.h>
#include <stdlib.h>

void __wrap_PlatShowCursor(int yes){(void)yes;}
void __wrap_PlatSetCapture(int yes){(void)yes;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}
int __wrap_PlatFocused(void){return 1;}

static int failures,rows,depends;
static int topOpen,topClosed;
static int oldTerrain[MAP_HEIGHT][MAP_WIDTH];
void __real_SpatialLayoutApplyEndlessAnomalies(void);
void __wrap_SpatialLayoutApplyEndlessAnomalies(void){
    memcpy(oldTerrain,worldMap,sizeof oldTerrain);
    __real_SpatialLayoutApplyEndlessAnomalies();
    topOpen=topClosed=0;
    for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++){
        topOpen+=oldTerrain[y][x]&&!worldMap[y][x];
        topClosed+=!oldTerrain[y][x]&&worldMap[y][x];
    }
}
static unsigned mask(unsigned seed,int depth){
    int a[3],n=Sys256EndlessRollAnomalies(seed,Sys256EndlessStageFor(depth),a);
    unsigned m=0;for(int i=0;i<n;i++)m|=1u<<a[i];return m;
}
#define BIT(a) (1u<<(a))
static unsigned seed_with(int d,int target,unsigned forbidden,unsigned required){
    for(unsigned seed=1;seed<100000;seed++){unsigned m=mask(seed,d);
        if((m&BIT(target))&&!(m&forbidden)&&(m&required)==required)return seed;}
    return 0;
}
static unsigned seed_off(int d,int target,unsigned exclude,unsigned sameMask,unsigned relevant){
    for(unsigned seed=1;seed<100000;seed++){unsigned m=mask(seed,d);
        if(!(m&(BIT(target)|exclude))&&(m&relevant)==sameMask)return seed;}
    return 0;
}
static unsigned seed_boon(int d,int id){
    for(unsigned r=1;r<100000;r++){
        int a[3];Sys256ResetRun(r);int n=Sys256EndlessRollBoons(r,(d-1)/5,a);
        for(int i=0;i<n;i++)if(a[i]==id)return r;
    }return 0;
}
static void peaceful(void){
    /* Geometry and mechanism isolation only: no opponent or event consumes
       the test's expected input, while existing map/fixtures/locks stay live. */
    memset(monHunters,0,sizeof monHunters);memset(lightBeasts,0,sizeof lightBeasts);
    SpiderReset();WardenReset();CollectorReset();ScavengerReset();MimicReset();
    EventClearFloor();
}
static int floor_start(int d,unsigned run,unsigned map,int marker){
    LoopQueueStart(START_ENDLESS,0);StartGame();
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    if(!isEndlessRun||currentState!=STATE_PLAYING||g_c256.mapGenVersion!=CANITY_MAPGEN_256_DENSE)return 0;
    Config256ResetRun(run,1);g_c256.mapGenVersion=marker;Sys256ResetRun(run);
    currentLevel=d;difficulty=DIFF_NORMAL;g_forceMod=-2;EventResetRun();
    /* Forced maps bypass RollLevelMod. StartGame may already have applied
       an unrelated first-floor anomaly, including a 1.20x gold bonus.
       Start both sides from neutral multipliers before generating the floor. */
    modBatteryMul=modShardMul=modNoiseMul=1.f;
    RunRngSeed(run);srand(map);rng_set_version(2);rng_world_seed(map);GenerateLevel();
    return currentState==STATE_PLAYING&&g_c256.mapGenVersion==marker;
}
static int pick_boon(int d,int id,unsigned seed){
    /* Legacy ranks remain effective even though playable drafts are retired. */
    int a[3],n=Sys256EndlessRollBoons(seed,(d-1)/5,a);
    for(int i=0;i<n;i++)if(a[i]==id){
        int old=Sys256EndlessBoonRank(id);
        return Sys256EndlessPickBoon((d-1)/5,i)&&Sys256EndlessBoonRank(id)==old+1&&
            !Sys256EndlessPickBoon((d-1)/5,i);
    }return 0;
}
static int aim_position(float x,float y,float a,float b){
    float d=hypotf(x-a,y-b);
    if(d<.25f||Blocked(a,b)||!HasLOS(a,b,x,y))return 0;
    posX=a;posY=b;dirX=(x-a)/d;dirY=(y-b)/d;planeX=-dirY*.66f;planeY=dirX*.66f;
    InteractionRefreshTargets();return 1;
}
static int target_matches(int kind,int i){
    if(kind==0){
        /* The actual hide candidate is refreshed by the frame input
           handler, not InteractionRefreshTargets (which owns boxes). */
        CanityKeyUp(g_bindings[ACT_INTERACT]);Update(.016f);
        return hideSpotNear==i&&hoverKind==0;
    }
    if(kind==-1)return Env256FindNearestObject(posX,posY,1.8f)==i&&!hoverKind&&hideSpotNear<0;
    return hoverKind==kind&&hoverIndex==i;
}
static int stand_target(float x,float y,int kind,int i){
    float a,b;
    if(SpatialAlcoveGeometryAt(x,y,NULL,NULL,&a,&b)&&aim_position(x,y,a,b)&&target_matches(kind,i))return 1;
    for(int r=2;r<=5;r++)for(int k=0;k<16;k++){
        float angle=k*.3926990817f,d=r*.30f;
        if(aim_position(x,y,x+cosf(angle)*d,y+sinf(angle)*d)&&target_matches(kind,i))return 1;
    }return 0;
}
static void key_release(void){
    CanityKeyUp(g_bindings[ACT_INTERACT]);Update(.016f);
}
static void key_hold(float seconds){
    CanityKeyDown(g_bindings[ACT_INTERACT],0);
    int n=(int)ceilf(seconds/.02f);for(int i=0;i<n;i++)Update(.02f);
    key_release();
}
static int ordinary(int i){
    const Container *c=&containers[i];
    return c->active&&!c->mimicHost&&!c->mimicShell&&!RoomThemeVaultChest(i)&&c->content!=EVENT_CACHE_CONTENT;
}
static int find_box(int deep){
    for(int i=0;i<containerCount;i++){
        Container *c=&containers[i];
        if(!ordinary(i)||c->searched||c->locked||c->content==1||c->content==2)continue;
        if(deep&&((unsigned)roomSeedUsed*2654435761u+(unsigned)i*2246822519u)%100u>=12u)continue;
        if(stand_target(c->x,c->y,1,i))return i;
    }return -1;
}
static int search_gold(int deep,float *batteryGain){
    peaceful();int i=find_box(deep);if(i<0)return -1;
    battery=45.f;flashlightOn=0;int gold=WalletRun();
    key_hold(HeldInteractionSeconds(1)+.20f);
    if(!containers[i].searched)return -1;
    if(batteryGain)*batteryGain=battery-45.f;
    return WalletRun()-gold;
}
static int search_slot(int i){
    if(i<0||i>=containerCount||!ordinary(i)||containers[i].locked||containers[i].searched||
       !stand_target(containers[i].x,containers[i].y,1,i))return -1;
    carryGold=0;flashlightOn=0;int gold=WalletRun();
    key_hold(HeldInteractionSeconds(1)+.20f);
    return containers[i].searched?WalletRun()-gold:-1;
}
static int paired_gold(int depth,unsigned run,unsigned pair,unsigned *selected,float *before,float *after){
    for(unsigned m=57;m<89;m++){
        if(!floor_start(depth,run,m,CANITY_MAPGEN_256_DENSE))return 0;
        peaceful();int slot=find_box(0);if(slot<0)continue;
        int content=containers[slot].content;
        int themed=!!RoomThemeContains(containers[slot].x,containers[slot].y);
        int live=search_slot(slot);if(live<0)continue;
        if(!floor_start(depth,pair,m,CANITY_MAPGEN_256_DENSE))return 0;
        peaceful();
        if(slot>=containerCount||!ordinary(slot)||containers[slot].content!=content||
           !!RoomThemeContains(containers[slot].x,containers[slot].y)!=themed)continue;
        int control=search_slot(slot);if(control<0)continue;
        *selected=m;*before=(float)control;*after=(float)live;
        printf("detail,matched_ordinary_box,%d,%u,%d,%d,%d\n",depth,m,slot,content,themed);
        return 1;
    }return 0;
}
static float noise(NoiseKind kind){
    /* Compare the same zero-wallet opening stance, not a carry tier raised
       by an earlier real gold settlement in this isolated profile. */
    carryGold=0;
    EventClearFloor();SuspicionReset();SoundEventResetStats();MakeActionNoise(posX,posY,3,kind);
    return SoundEventLastStrength();
}
static float drain(void){
    battery=90;flashlightOn=1;hiddenIn=-1;PlayerTickBattery(1.f);flashlightOn=0;return 90-battery;
}
static float regen(void){
    stamina=30;staminaIdle=0;hiddenIn=-1;
    (void)PlayerPrepareMovement(1.f);return stamina-30;
}
static float cover_regen(void){
    peaceful();
    for(int i=0;i<hideSpotCount;i++)if(hideSpots[i].active&&!hideSpots[i].broken&&stand_target(hideSpots[i].x,hideSpots[i].y,0,i)){
        key_hold(.04f);if(hiddenIn!=i)continue;
        sanity=30;battery=30;flashlightOn=0;
        PlayerTickVitals(1.f,0);return sanity-30;
    }
    return -1;
}
static const EnvWorldObject *find_env(EnvObjectKind kind,int *slot){
    for(int i=0;i<Env256WorldObjectCount();i++){
        const EnvWorldObject*o=Env256WorldObjectAt(i);
        if(o->active&&o->kind==kind){if(slot)*slot=i;return o;}
    }return NULL;
}
static int light_probe(float *off,float *on,float *circuits){
    peaceful();int n=0,lit=0;
    for(int i=0;i<Env256WorldObjectCount();i++){
        const EnvWorldObject *o=Env256WorldObjectAt(i);
        if(o->active&&(o->kind==ENV_OBJ_LIGHT_SWITCH||o->kind==ENV_OBJ_BREAKER_SUB)){n++;lit+=o->state!=0;}
    }
    *circuits=(float)n;
    int i;const EnvWorldObject*o=find_env(ENV_OBJ_LIGHT_SWITCH,&i);
    if(!o||n<1||lit!=0||!stand_target(o->x,o->y,-1,i))return 0;
    *off=Env256PermanentNightLampMul(o->x,o->y,127u);
    key_hold(3.0f);*on=Env256PermanentNightLampMul(o->x,o->y,127u);
    return *off==0&&*on==1&&o->state==1;
}
static int rust_probe(float *before,float *after,float *timer){
    peaceful();int i;const EnvWorldObject*o=find_env(ENV_OBJ_STEAM_VALVE,&i);
    if(!o||!stand_target(o->x,o->y,-1,i)||!Env256FixtureNeedsRepair(i))return 0;
    *before=(float)o->usesLeft;
    char text[80];if(Env256InteractObject(i,posX,posY,text,sizeof text))return 0;
    key_hold(.08f);if(!Env256FixtureNeedsRepair(i))return 0;
    key_hold(3.0f);*after=(float)o->usesLeft;
    if(Env256FixtureNeedsRepair(i)||o->state||o->timer>0)return 0;
    /* A second independent E activation starts the real effect. */
    for(int t=0;t<30;t++)Update(.02f);
    if(!stand_target(o->x,o->y,-1,i))return 0;
    key_hold(2.8f);*timer=o->timer;return *before==99&&*after==98&&o->state&&*timer>8.f;
}
static int reward_fixture(float *paid){
    /* Find valid generated approach and far occluded point. Set an initial
       real actor pursuit condition, not any economy credit or paid flags. */
    peaceful();
    float nearX=0,nearY=0,monX=0,monY=0,farX=0,farY=0;int found=0;
    for(int y=2;y<MAP_HEIGHT-2&&!found;y++)for(int x=2;x<MAP_WIDTH-2&&!found;x++){
        float p=x+.5f,q=y+.5f;if(Blocked(p,q))continue;
        for(int k=0;k<4&&!found;k++){
            const int dx[]={1,0,-1,0},dy[]={0,1,0,-1};
            float a=p+dx[k]*2.f,b=q+dy[k]*2.f;
            if(Blocked(a,b)||!HasLOS(a,b,p,q))continue;
            for(int fy=2;fy<MAP_HEIGHT-2&&!found;fy++)for(int fx=2;fx<MAP_WIDTH-2;fx++){
                float u=fx+.5f,v=fy+.5f;
                if(Blocked(u,v)||Dist2(a,b,u,v)<49.f||HasLOS(a,b,u,v))continue;
                nearX=p;nearY=q;monX=a;monY=b;farX=u;farY=v;found=1;break;
            }
        }
    }
    if(!found)return 0;
    posX=nearX;posY=nearY;hiddenIn=-1;
    monHunters[0]=(Monster){.active=1,.state=1,.x=monX,.y=monY,.tx=nearX,.ty=nearY};
    int before=WalletRun();
    for(int j=0;j<41;j++)RunEconomyTick(.1f);
    posX=farX;posY=farY;monHunters[0].state=0;
    for(int j=0;j<61;j++)RunEconomyTick(.1f);
    *paid=(float)(WalletRun()-before);return 1;
}
static int hunt_reward(float *first,float *repeat){
    if(!reward_fixture(first)||*first<=0)return 0;
    SaveGame();if(g_saveState!=1||g_saveError||!LoadSettings()||!SaveHasPendingRun())return 0;
    ContinueRun();return reward_fixture(repeat)&&*repeat==0;
}
static int gate_probe(float *before,float *after){
    peaceful();const EnvSpatialGate*g=Env256SpatialGateState();
    if(!g->active||!g->unlocked||g->usesLeft<1||Blocked(g->ax,g->ay))return 0;
    posX=g->ax;posY=g->ay;hiddenIn=-1;*before=(float)g->usesLeft;
    float x=g->bx,y=g->by;
    char why[96];if(!Env256SpatialGateTrigger(posX,posY,why,sizeof why))return 0;
    for(int i=0;i<13;i++)Env256Tick(.1f);
    *after=(float)g->usesLeft;return Dist2(posX,posY,x,y)<.001f&&*after==*before-1;
}
static int loot_count(int category){
    int n=0;for(int i=0;i<containerCount;i++)if(ordinary(i)){
        int id=containers[i].content;
        if(category==2?id==2:(id==5||id==9))n++;
    }return n;
}
static float wrist_charge(void){
    peaceful();lockActive=0;isCharging=0;wrenchCd=0;wrenchSwingT=0;
    g_bindings[ACT_CANCEL_CHARGE]='V';CanityKeyUp('V');WrenchKnockUpdate(.01f);
    resetInputState=0;CanityKeyDown('V',0);WrenchKnockUpdate(.1f);float v=wrenchCharge;
    CanityKeyUp('V');WrenchConsumeCancelPress();WrenchKnockUpdate(.01f);return v;
}
static float fast_hold(void){
    peaceful();
    /* Progress only needs an unlocked searchable box, not a gold drop.
       Compact sectors may contain only fuses and batteries. */
    int found=0;
    for(int i=0;i<containerCount;i++){
        Container *box=&containers[i];
        if(ordinary(i) && !box->locked && !box->searched && stand_target(box->x,box->y,1,i)){found=1;break;}
    }
    if(!found)return -1;
    CanityKeyDown(g_bindings[ACT_INTERACT],0);Update(.1f);float p=holdTimer;
    key_release();return p;
}
static float throw_count(void){
    peaceful();throwCd=0;holdingNow=cranking=lockActive=0;
    throwSelected=1;g_bindings[ACT_THROW]='Y';CanityKeyUp('Y');Update(.016f);
    CanityKeyDown('Y',0);for(int i=0;i<12;i++)Update(.02f);
    CanityKeyUp('Y');Update(.016f);return (float)bottles;
}
static float breath(void){
    peaceful();sanity=15;hiddenIn=-1;Update(.02f);return sanity;
}
static float response(void){
    /* Directly exercise the actual shared wrist renderer's settling function
       with the selected production boon, not just its scale getter. */
    WristNeedleState needle={0};
    float s=Sys256BoonScale(END_BOON_MECH_INSTINCT,.15f);
    (void)WristNeedleResponse(&needle,0.f,0.f,123u,s,1);
    return WristNeedleResponse(&needle,1.f,.05f,123u,s,1);
}
static float knock(void){
    peaceful();float x0=0,y0=0,ax=0,ay=0;int found=0;
    const int dx[]={1,0,-1,0},dy[]={0,1,0,-1};
    for(int y=2;y<MAP_HEIGHT-2&&!found;y++)for(int x=2;x<MAP_WIDTH-2&&!found;x++){
        float px=x+.5f,py=y+.5f;
        if(Blocked(px,py))continue;
        for(int k=0;k<4;k++)if(AiLaneClear(px,py,px+dx[k]*4.f,py+dy[k]*4.f)){
            x0=px;y0=py;ax=(float)dx[k];ay=(float)dy[k];found=1;break;
        }
    }
    if(!found)return -1;
    posX=x0;posY=y0;dirX=ax;dirY=ay;float mx=x0+ax*.8f,my=y0+ay*.8f;
    monHunters[0]=(Monster){.active=1,.x=mx,.y=my};sanity=20;stamina=StaminaMax();wrenchCd=0;wrenchSwingT=0;
    WrenchStartSwing(1);WrenchTick(1.f);return hypotf(monHunters[0].x-mx,monHunters[0].y-my);
}
static float luminance(void){
    flashlightOn=0;Render3D();if(!pixels||renderW<=0||renderH<=0)return -1;
    double total=0;int n=0;
    for(int y=renderH/4;y<3*renderH/4;y+=3)for(int x=renderW/4;x<3*renderW/4;x+=3){
        unsigned c=pixels[y*renderW+x];total+=.2126*((c>>16)&255)+.7152*((c>>8)&255)+.0722*(c&255);n++;
    }
    return n?(float)(total/n):-1.f;
}
static int near_ratio(float a,float b,float want,float tolerance){
    return a>0&&b>=0&&fabsf(b/a-want)<tolerance;
}
static void row(const char *section,int depth,int id,unsigned seed,unsigned pair,unsigned map,
                const char *metric,float base,float live,float other,int ok){
    rows++;if(ok==0)failures++;if(ok<0)depends++;
    printf("%s,%d,%d,%u,%u,%u,%s,%.5f,%.5f,%.5f,%s\n",section,depth,id,seed,pair,map,metric,
        base,live,other,ok>0?"PASS":ok<0?"EXTERNAL":"FAIL");fflush(stdout);
}
static int sample_loot(int depth,unsigned run,int category,int *prior,int *dense){
    *prior=*dense=0;
    for(unsigned seed=101;seed<117;seed++){
        if(!floor_start(depth,run,seed,CANITY_MAPGEN_256_ALCOVE))return 0;
        *prior+=loot_count(category);
        if(!floor_start(depth,run,seed,CANITY_MAPGEN_256_DENSE))return 0;
        *dense+=loot_count(category);
    }return 1;
}
static void anomaly(int depth,int id){
    const unsigned topo=BIT(END_ANOM_LIVING_WALLS)|BIT(END_ANOM_FRACTURE_SPACE);
    unsigned exclude=0,relevant=0,forbidden=0,map=57;
    if(id==END_ANOM_METAL_ECHO||id==END_ANOM_MUTE_ZONE)relevant=BIT(END_ANOM_METAL_ECHO)|BIT(END_ANOM_MUTE_ZONE);
    if(id==END_ANOM_GOLD_CURSE||id==END_ANOM_METAL_ECHO||id==END_ANOM_PERMA_DARK)
        relevant|=BIT(END_ANOM_GOLD_CURSE)|BIT(END_ANOM_METAL_ECHO)|BIT(END_ANOM_PERMA_DARK);
    if(id==END_ANOM_POWER_FAIL||id==END_ANOM_SILENT_PACT||id==END_ANOM_GOLD_CURSE||
       id==END_ANOM_PERMA_DARK||id==END_ANOM_METAL_ECHO)
        forbidden=topo|(id==END_ANOM_POWER_FAIL?BIT(END_ANOM_SILENT_PACT):BIT(END_ANOM_POWER_FAIL));
    if(id==END_ANOM_LIVING_WALLS)forbidden=BIT(END_ANOM_FRACTURE_SPACE);
    if(id==END_ANOM_FRACTURE_SPACE)forbidden=BIT(END_ANOM_LIVING_WALLS);
    if(id==END_ANOM_SILENT_PACT)forbidden|=BIT(END_ANOM_SPIDER_NEST);
    if(id==END_ANOM_SPIDER_NEST)forbidden=BIT(END_ANOM_SILENT_PACT)|BIT(END_ANOM_GOLD_CURSE)|topo;
    unsigned seed=seed_with(depth,id,forbidden,0);
    relevant&=~BIT(id);
    exclude=forbidden;
    unsigned pair=seed?seed_off(depth,id,exclude,mask(seed,depth)&relevant,relevant):0;
    float a=-1,b=-1,c=-1;int ok=0;
    const char *metric="entry";
    if(!seed||!pair||!floor_start(depth,seed,map,CANITY_MAPGEN_256_DENSE)||
       !Sys256ExpandedAnomaly(id))goto done;
    switch(id){
    case END_ANOM_PERMA_DARK:{
        metric="actual_circuit_off_E_on_ambient_and_floor_credit";
        int light=light_probe(&a,&b,&c);
        /* Reward path stays independent of the lamp's interactive state. */
        int g=WalletRun();RunEconomyFloorGold();int gain=WalletRun()-g;
        if(!floor_start(depth,pair,map,CANITY_MAPGEN_256_DENSE))break;
        peaceful();g=WalletRun();RunEconomyFloorGold();int normal=WalletRun()-g;
        printf("detail,dark_floor_gold,%d,%d,%d\n",depth,normal,gain);
        ok=light&&gain>normal;break;
    }
    case END_ANOM_METAL_ECHO:
    case END_ANOM_MUTE_ZONE:{
        metric=id==END_ANOM_METAL_ECHO?"walk_event_multiplier_and_ordinary_box_credit":"walk_event_multiplier_audio_route_external";
        b=noise(NOISE_WALK);float other=noise(NOISE_SEARCH);
        if(!floor_start(depth,pair,map,CANITY_MAPGEN_256_DENSE))break;
        a=noise(NOISE_WALK);c=other-noise(NOISE_SEARCH);
        if(id==END_ANOM_METAL_ECHO){
            float normal=-1,g=-1;
            int matched=paired_gold(depth,seed,pair,&map,&normal,&g);
            printf("detail,metal_box_gold,%d,%.0f,%.0f,noise_seed57\n",depth,normal,g);
            ok=near_ratio(a,b,1.25f,.04f)&&fabsf(c)<.01f&&matched&&g>normal;
        }else ok=near_ratio(a,b,.8f,.04f)&&fabsf(c)<.01f?-1:0; /* route/listening gate owned by integration */
        break;
    }
    case END_ANOM_POWER_FAIL:{
        metric="actual_battery_drain_and_16_paired_loot_generations";
        b=drain();if(!floor_start(depth,pair,map,CANITY_MAPGEN_256_DENSE))break;
        a=drain();int old,n;
        if(!sample_loot(depth,seed,2,&old,&n))break;
        c=n-old;printf("detail,power_battery_boxes,%d,%d,%d\n",depth,old,n);
        ok=near_ratio(a,b,1.25f,.04f)&&n>old;break;
    }
    case END_ANOM_HYPOTHERMIA:{
        metric="actual_stamina_and_entered_cover_recovery";
        b=regen();float boosted=cover_regen();
        if(!floor_start(depth,pair,map,CANITY_MAPGEN_256_DENSE))break;
        a=regen();float normal=cover_regen();c=boosted-normal;
        ok=near_ratio(a,b,.85f,.04f)&&normal>0&&boosted>normal;break;
    }
    case END_ANOM_SPIDER_NEST:{
        metric="actual_counter_supply_and_live_spider_population_web";
        float maxWeb=0;int on=0,off=0;b=(float)tactical.inventory[TOOL_SOLVENT];
        for(unsigned m=57;m<69;m++){
            if(!floor_start(depth,seed,m,CANITY_MAPGEN_256_DENSE))goto done;
            on+=SpiderActive();
            for(int t=0;t<30&&SpiderActive()&&Pred256WebPatchCount()==0;t++)SpiderTick(.1f);
            for(int i=0;i<Pred256WebPatchCount();i++){
                const PredWebPatch *p=Pred256WebPatchAt(i);if(p&&!p->fromNest)maxWeb=fmaxf(maxWeb,p->ttl);
            }
            if(!floor_start(depth,pair,m,CANITY_MAPGEN_256_DENSE))goto done;
            off+=SpiderActive();
        }
        a=(float)off;c=maxWeb;printf("detail,spider_spawn_pairs,%d,%d,%d,%.2f\n",depth,off,on,maxWeb);
        ok=b>=1&&on>=off&&maxWeb>=29.5f;break;
    }
    case END_ANOM_GOLD_CURSE:{
        metric="actual_ordinary_box_gold_and_committed_threat_step";
        int matched=paired_gold(depth,seed,pair,&map,&a,&b);
        if(!matched)break;
        carryAtRunStart=650;carryGold=650;ThreatSet(0);ThreatTierRestore(depth,0,0);CommitThreatTierForFloor(depth);int normal=CurrentRunThreatTier();
        if(!floor_start(depth,seed,map,CANITY_MAPGEN_256_DENSE))break;
        carryAtRunStart=650;carryGold=650;ThreatSet(0);ThreatTierRestore(depth,0,0);CommitThreatTierForFloor(depth);c=(float)(CurrentRunThreatTier()-normal);
        ok=a>=0&&b>a&&c>0;break;
    }
    case END_ANOM_RUST_FACILITY:
        metric="real_E_cancel_repair_99_to98_then_independent_E_activate";
        /* The themed fixture pool rotates. Keep the anomaly and depth fixed;
           use the first map containing a steam valve, never retry a failed repair. */
        while(!find_env(ENV_OBJ_STEAM_VALVE,NULL) && map<89){
            if(!floor_start(depth,seed,++map,CANITY_MAPGEN_256_DENSE))goto done;
        }
        ok=rust_probe(&a,&b,&c);break;
    case END_ANOM_LIVING_WALLS:{
        metric="actual_generation_terrain_delta_optional_boxes";
        for(map=57;map<73;map++){
            if(!floor_start(depth,seed,map,CANITY_MAPGEN_256_DENSE))goto done;
            if(topOpen>0)break;
        }
        int positive=topOpen,closed=topClosed;b=(float)containerCount;
        if(!floor_start(depth,pair,map,CANITY_MAPGEN_256_DENSE))break;
        a=(float)containerCount;c=(float)positive;ok=positive>0&&!closed&&b<=12;
        break;
    }
    case END_ANOM_HUNT_NIGHT:{
        metric="actual_4s_pursuit_6s_escape_credit_cold_Continue_no_repeat";
        int gain=hunt_reward(&b,&c);
        if(!floor_start(depth,pair,map,CANITY_MAPGEN_256_DENSE))break;
        int control=reward_fixture(&a);ok=gain&&control&&near_ratio(a,b,1.25f,.04f)&&c==0;
        break;
    }
    case END_ANOM_FRACTURE_SPACE:{
        metric="actual_generation_terrain_and_space_gate_cast";
        for(map=57;map<73;map++){
            if(!floor_start(depth,seed,map,CANITY_MAPGEN_256_DENSE))goto done;
            if(topOpen>0)break;
        }
        c=(float)topOpen;int closed=topClosed;
        ok=c>0&&!closed&&gate_probe(&a,&b);break;
    }
    case END_ANOM_SILENT_PACT:{
        metric="actual_existing_inventory_preserved_and_16_paired_lure_drop_tables";
        bottles=3;srand(map);rng_set_version(2);rng_world_seed(map);GenerateLevel();
        c=(float)bottles;int acoustic=tactical.inventory[TOOL_ACOUSTIC];
        int old,n;if(!sample_loot(depth,seed,0,&old,&n))break;
        a=(float)old;b=(float)n;ok=acoustic>=1&&c==3&&n<old;break;
    }
    default:break;
    }
done:
    row("anomaly",depth,id,seed,pair,map,metric,a,b,c,ok);
}

static void boon(int depth,int id){
    unsigned seed=seed_boon(depth,id),map=57;
    float a=-1,b=-1,c=-1;int ok=0;
    const char *metric="entry";
    if(!seed||!floor_start(depth,seed,map,CANITY_MAPGEN_256_DENSE))goto done;
    switch(id){
    case END_BOON_EMERG_POWER:
        metric="actual_battery_cap";a=(float)BatteryMax();if(!pick_boon(depth,id,seed))break;
        b=(float)BatteryMax();ok=b==a+20;break;
    case END_BOON_CALM_WILL:
        metric="actual_sanity_cap";a=SanityMax();if(!pick_boon(depth,id,seed))break;
        b=SanityMax();ok=b==a+10;break;
    case END_BOON_MECH_WRIST:
        metric="actual_input_charge_0.1_seconds";a=wrist_charge();if(!pick_boon(depth,id,seed))break;
        b=wrist_charge();ok=near_ratio(a,b,1.f/.85f,.06f);break;
    case END_BOON_LIGHT_PACK:
        metric="actual_bag_capacity";a=(float)BottleCap();if(!pick_boon(depth,id,seed))break;
        b=(float)BottleCap();ok=b==a+1;break;
    case END_BOON_DARK_ADAPT:
        metric="actual_renderer_same_view_central_luminance";
        a=luminance();if(!pick_boon(depth,id,seed))break;b=luminance();
        ok=a>=0&&b>a;break;
    case END_BOON_SILENT_STEP:{
        metric="actual_walking_event_only_not_search_or_sprint";
        a=noise(NOISE_WALK);float search=noise(NOISE_SEARCH),spr=noise(NOISE_SPRINT);
        if(!pick_boon(depth,id,seed))break;
        b=noise(NOISE_WALK);
        c=fabsf(search-noise(NOISE_SEARCH))+fabsf(spr-noise(NOISE_SPRINT));
        ok=near_ratio(a,b,.85f,.04f)&&c<.01f;break;
    }
    case END_BOON_FAST_REPAIR:
        metric="real_E_hold_progress_at_generated_box";
        a=fast_hold();if(a<=0||!pick_boon(depth,id,seed))break;
        b=fast_hold();ok=near_ratio(a,b,1.15f,.07f);break;
    case END_BOON_DEEP_SEARCH:{
        metric="actual_unlocked_ordinary_box_search_extra_battery";
        int g=-1;
        /* Shelves reserve some natural drops. Search more real maps,
           keeping both arms on the same eligible ordinary chest. */
        for(map=57;map<313;map++){
            if(!floor_start(depth,seed,map,CANITY_MAPGEN_256_DENSE))goto done;
            if((g=search_gold(1,&a))>=0)break;
        }
        if(g<0||!floor_start(depth,seed,map,CANITY_MAPGEN_256_DENSE)||!pick_boon(depth,id,seed))break;
        int h=search_gold(1,&b);
        c=(float)h;ok=h>=0&&b-a>=11.9f;break;
    }
    case END_BOON_EMERG_BREATH:
        metric="actual_low_sanity_first_second_update";
        a=breath();if(!pick_boon(depth,id,seed))break;
        b=breath();c=breath();ok=b-a>7.8f&&fabsf(c-a)<.2f;break;
    case END_BOON_MECH_INSTINCT:
        metric="actual_shared_wrist_response_same_goal_0.05_seconds";
        a=response();if(!pick_boon(depth,id,seed))break;
        b=response();ok=a>0&&b>a&&b<1.f;break;
    case END_BOON_TACT_SALVAGE:
        metric="actual_bound_throw_key_inventory_first_second";
        bottles=3;a=throw_count();if(a!=2||!pick_boon(depth,id,seed))break;
        bottles=3;throwCd=0;b=throw_count();throwCd=0;c=throw_count();ok=b==3&&c==2;break;
    case END_BOON_DESP_COUNTER:
        metric="actual_wrench_hit_displacement_on_generated_clear_lane";
        a=knock();if(a<=0||!pick_boon(depth,id,seed))break;
        b=knock();ok=near_ratio(a,b,1.15f,.06f);break;
    default:break;
    }
    if(ok){
        SaveGame();
        if(g_saveState!=1||g_saveError||!LoadSettings()||!SaveHasPendingRun())ok=0;
        else{ContinueRun();ok=Sys256EndlessBoonRank(id)==1&&!Sys256EndlessOffer(depth-1,(int[3]){0},NULL);}
    }
done:
    row("boon",depth,id,seed,0,map,metric,a,b,c,ok);
}
int main(void){
    if(!getenv("CANITY_DATA_DIR")||!getenv("CANITY_DATA_DIR")[0]||g_hwnd)return 2;
    resIndex=2;winW=1280;winH=720;renderScaleIndex=0;
    PlatPresentLoadPreference();
    if(!PlatPresentSetMode(PRESENT_CPU_ONLY)||PlatPresentMode()!=PRESENT_CPU_ONLY)return 3;
    InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
    puts("section,depth,id,run_seed,comparison_seed,map_seed,metric,baseline,actual,other,status");
    for(int depth=11;depth<=36;depth+=25){
        for(int i=0;i<END_ANOM_COUNT;i++)anomaly(depth,i);
        for(int i=0;i<END_BOON_COUNT;i++)boon(depth,i);
    }
    ShutdownWorkers();
    fprintf(stderr,"dense endless: %d probes, %d failures, %d external audio evidence rows\n",rows,failures,depends);
    return rows!=48||failures?1:0;
}
