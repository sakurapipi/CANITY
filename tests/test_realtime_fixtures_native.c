/* Native acceptance: staged poses; production shop key, lock opening,
   Update, acoustic graph, fixtures and actual hunter target/movement. */
#include "common.h"
#include "state.h"
#include "loop_api.h"
#include "loop_private.h"
#include "world_api.h"
#include "player_api.h"
#include "present_api.h"
#include "config_256.h"
#include "system_256.h"
#include "environment_256.h"
#include "room_theme.h"
#include "room_archetype.h"
#include "hatch.h"
#include "shop.h"
#include "lockbox.h"
#include "monster_evolution.h"
#include "predatory_256.h"
#include "sound_event.h"
#include "suspicion.h"
#include "entity.h"
#include "airlock.h"
#include "airlock_p6.h"
#include "vertical258.h"
#include "save.h"
#include "warden.h"
#include <stdio.h>

int __wrap_PlatFocused(void){return 1;}
static int n;
#define CHECK(x) do {n++;if(!(x)){fprintf(stderr,"FAIL line %d %s, state=%d run=%.3f floor=%.3f sanity=%.3f hid=%d\n",__LINE__,#x,currentState,runTime,floorTime,sanity,hiddenIn);exit(1);}}while(0)
static void advance(int ticks){while(ticks-->0)Update(.02f);}
static void reset(void){
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;runInProgress=0;
    LoopQueueStart(START_NORMAL,0);StartGame();
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    CHECK(currentState==STATE_PLAYING && runInProgress);
    WardenReset();Pred256ResetFloor();EvolutionResetFloor();SuspicionReset();
    flashTime=0;safeRoom.active=breakerOpen=isMapOpen=mapFullScreen=0;
    sanity=83;battery=85;flashlightOn=1;playerInSafe=0;hiddenIn=-1;
    LoopClearInputEdges();memset(keys,0,sizeof keys);LoopCancelTransientInput();
    memset(monHunters,0,sizeof monHunters);memset(lightBeasts,0,sizeof lightBeasts);
    memset(worldMap,0,sizeof worldMap);
    for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++)
        if(x==0||y==0||x==MAP_WIDTH-1||y==MAP_HEIGHT-1)worldMap[y][x]=1;
    posX=5.5f;posY=8.5f;dirX=1;dirY=0;exitX=32.5f;exitY=32.5f;
}
static void hunter(float x,float y){
    monHunters[0]=(Monster){0};monHunters[0].active=1;monHunters[0].x=x;monHunters[0].y=y;
    monHunters[0].suspTarget=-1;monHunters[0].suspCool=0;
    EvolutionResetFloor();Pred256ResetFloor();SuspicionReset();playerInSafe=0;
}
static void lock(void){
    reset();containerCount=1;
    containers[0]=(Container){.active=1,.locked=1,.x=6.5f,.y=8.5f,.lockType=LOCK_TYPE_OVERLOAD};
    LockOpenFor(0,LOCK_TYPE_OVERLOAD);CHECK(lockActive);
    hunter(12.5f,8.5f);MakeNoise(7.5f,8.5f,25);float a=runTime,b=floorTime,c=sanity,d=battery;
    stamina=12;staminaIdle=0;keys[g_bindings[ACT_MOVE_FWD]]=1;advance(40);CHECK(stamina>12);
    CHECK(lockActive && fabsf(runTime-a-.8f)<.003f && fabsf(floorTime-b-.8f)<.003f);
    CHECK(sanity<c && battery<d && posX==5.5f && posY==8.5f);
    CHECK(monHunters[0].state==1 && monHunters[0].x<12.45f);
    /* True pause must freeze that same hunter, puzzle and clocks. */
    currentState=STATE_PAUSED;a=runTime;b=floorTime;c=sanity;d=battery;float hx=monHunters[0].x;
    advance(40);CHECK(runTime==a && floorTime==b && sanity==c && battery==d && monHunters[0].x==hx);
    currentState=STATE_PLAYING;hunter(posX+.08f,posY);float hp=sanity;
    MakeNoise(posX,posY,30);advance(170);CHECK(sanity<hp-5 && tookDamage && lockActive);
    sanity=0;advance(1);CHECK(currentState==STATE_GAMEOVER && !lockActive);
}
static void shop(void){
    reset();hideSpotCount=1;hideSpots[0].active=1;hideSpots[0].x=posX;hideSpots[0].y=posY;hiddenIn=0;
    StorySave258 retained=VerticalCapture(1,posX,posY);retained.generation=3;VerticalRestore(retained);AirP6Restore(NULL);
    CanityKeyDown(g_bindings[ACT_UPGRADE],0);CanityKeyUp(g_bindings[ACT_UPGRADE]);advance(1);CHECK(currentState==STATE_SAFEHOUSE);
    hunter(12.5f,8.5f);MakeNoise(9.5f,8.5f,25);float a=runTime,b=floorTime;
    keys[g_bindings[ACT_MOVE_FWD]]=1;advance(40);
    CHECK(currentState==STATE_SAFEHOUSE && fabsf(runTime-a-.8f)<.003f && fabsf(floorTime-b-.8f)<.003f);
    CHECK(posX==5.5f && posY==8.5f && monHunters[0].x<12.45f && monHunters[0].state==1);
    hiddenIn=-1;advance(1);CHECK(currentState==STATE_PLAYING);
}
static void cue(int kind,float x,float y){
    int j=SuspicionStrongest();CHECK(j>=0 && susp[j].source==kind);
    CHECK(fabsf(x-susp[j].x)<.01f && fabsf(y-susp[j].y)<.01f);
    monHunters[0].suspCool=0;UpdateMonster(.02f);
    CHECK(monHunters[0].state==1 && fabsf(monHunters[0].tx-x)<.01f && fabsf(monHunters[0].ty-y)<.01f);
}
static int object(EnvObjectKind kind,int theme){
    Env256BuildFloor(theme+1,theme);
    for(int i=0;i<Env256WorldObjectCount();i++)if(Env256WorldObjectAt(i)->kind==kind)return i;
    return -1;
}
static void devices(void){
    reset();int ids[]={ENV_OBJ_METAL_PIPE,ENV_OBJ_FIRE_ALARM,ENV_OBJ_MECH_CLOCK};
    int themes[]={0,1,5};char notice[128];
    for(int k=0;k<3;k++){
        int i=object((EnvObjectKind)ids[k],themes[k]);CHECK(i>=0);
        const EnvWorldObject *o=Env256WorldObjectAt(i);
        float x=o->x,y=o->y; hunter(x<12?x+3:x-3,y);SoundEventResetStats();
        CHECK(Env256InteractObject(i,x,y,notice,sizeof notice));
        if(k==2){CHECK(SoundEventTotalEmitted()==0);Env256Tick(3.9f);CHECK(!SoundEventTotalEmitted());Env256Tick(.12f);}
        cue(k==1?SUSP_ALARM:SUSP_PIPE,x,y);
        if(k==1){int emitted=SoundEventTotalEmitted();Env256Tick(2.1f);CHECK(SoundEventTotalEmitted()==emitted+1);
            CHECK(!Env256InteractObject(i,x,y,notice,sizeof notice));Env256Tick(8.1f);int last=SoundEventTotalEmitted();Env256Tick(2.1f);CHECK(SoundEventTotalEmitted()==last);}
    }
    /* The rest of the audible machinery is ordinary noise, not a guaranteed
       long-range lure. Exercise both real E operations and foot contacts;
       surroundings should not make a silent switch into a loud distraction. */
    int ordinary[]={ENV_OBJ_STEAM_VALVE,ENV_OBJ_MINE_CART,ENV_OBJ_MOVABLE_SHELF,
                    ENV_OBJ_ROLL_SHUTTER,ENV_OBJ_EMERG_GEN,ENV_OBJ_IRON_CHAIN,
                    ENV_OBJ_BROKEN_GLASS,ENV_OBJ_PUDDLE,ENV_OBJ_BIO_MEMBRANE};
    int floors[]={0,0,1,1,2,4,5,3,6};
    for(int k=0;k<9;k++){
        int i=object((EnvObjectKind)ordinary[k],floors[k]);CHECK(i>=0);
        const EnvWorldObject *o=Env256WorldObjectAt(i);
        float x=o->x,y=o->y;hunter(x<12?x+2:x-2,y);battery=40;stamina=90;
        if(k>=5 && k<=7)Env256OnActorMoveThrough(x,y,1);
        else {float px=x,py=y;if(ordinary[k]==ENV_OBJ_ROLL_SHUTTER){px+=o->dirX*1.1f;py+=o->dirY*1.1f;}int used=Env256InteractObject(i,px,py,notice,sizeof notice);if(!used)fprintf(stderr,"ordinary %d kind %d target %.1f,%.1f: %s\n",k,ordinary[k],x,y,notice);CHECK(used);}
        CHECK(SuspicionStrongest()>=0);
        /* A moved cart and shelf emit from their new location. */
        monHunters[0].x=o->x<12?o->x+1.1f:o->x-1.1f;monHunters[0].y=o->y;
        cue(SUSP_SEARCH,o->x,o->y);
    }
    int quietKinds[]={ENV_OBJ_LIGHT_SWITCH,ENV_OBJ_BREAKER_SUB,ENV_OBJ_VENT_FAN,
                      ENV_OBJ_SERVICE_CAB,ENV_OBJ_ACCESS_DOOR,ENV_OBJ_ISO_CURTAIN};
    int quietFloor[]={0,2,0,3,4,0};
    for(int k=0;k<6;k++){
        int i=object((EnvObjectKind)quietKinds[k],quietFloor[k]);CHECK(i>=0);
        const EnvWorldObject *o=Env256WorldObjectAt(i);SuspicionReset();
        CHECK(Env256InteractObject(i,o->x,o->y,notice,sizeof notice));
        CHECK(SuspicionStrongest()<0);
    }
    /* Well after player leaves acoustic range. Check both sides of the real
       28-cell boundary and confirm a sealed room never receives the lure. */
    roomTheme.active=1;roomTheme.layoutVersion=ROOM_LAYOUT_COMPACT;roomTheme.theme=HATCH_BOILER;
    roomTheme.landmarkX=2.5f;roomTheme.landmarkY=4.5f;posX=33.5f;posY=28.5f;
    hunter(30.5f,4.5f);RoomThemeStartEvent(HATCH_BOILER,45);RoomThemeTick(.2f);cue(SUSP_WELL,2.5f,4.5f);
    CHECK(SuspicionBestReach(31.5f,4.5f,.9f,22,NULL)<0);
    for(int y=1;y<MAP_HEIGHT-1;y++)worldMap[y][16]=1;
    CHECK(SuspicionBestReach(17.5f,4.5f,.9f,22,NULL)<0);
    reset();roomTheme.active=1;roomTheme.theme=HATCH_FLESH;
    roomTheme.landmarkX=9.5f;roomTheme.landmarkY=8.5f;
    hunter(12.5f,8.5f);RoomThemeStartEvent(HATCH_FLESH,.04f);RoomThemeTick(.05f);
    cue(SUSP_SEARCH,9.5f,8.5f); /* expired heart, not the ambience track */
    reset();currentLevel=8;Env256BuildFloor(8,HATCH_FLESH);hunter(12.5f,8.5f);
    CHECK(Env256F8TriggerController(F8_CTRL_LURE,notice,sizeof notice));
    int j=SuspicionStrongest();CHECK(j>=0);float x=susp[j].x,y=susp[j].y;
    monHunters[0].x=x<12?x+3:x-3;monHunters[0].y=y;cue(SUSP_REMOTE,x,y);
    int pulses=SoundEventTotalEmitted();Env256Tick(1.08f);CHECK(SoundEventTotalEmitted()==pulses+1);
}
int main(void){
    LoadSettings();CanitySetRuleVersion(CANITY_RULES_256_RC1);
    Config256SetSeedOverride(1,257071u);lock();shop();devices();
    printf("Realtime fixtures PASS (%d)\n",n);return 0;
}
