/* The cabin has its own 7x5 coordinate frame. The sector player remains
   on a valid tile throughout, even if a save happens between two ticks. */
#include "vertical258.h"
#include "airlock.h"
#include "common.h"
#include "state.h"
#include "plat.h"
#include "world_api.h"
#include "player_api.h"
#include "loop_api.h"
#include "present_api.h"
#include "run_rewards.h"
#include "skills.h"
#include "relics.h"
#include "system_256.h"
#include "config_256.h"
#include "save.h"
#include "audio.h"
#include "render.h"
#include "lang.h"
#include "entity.h"
#include "ai_common.h"
#include "protocol.h"
#include "map_rooms.h"
#include "run_stats.h"

Airlock257 air;
static int held;
static float actionTime;
#include "domain/rooms/airlock_portal.inc"
static int canExtract(void){return !isEndlessRun || !(currentLevel%5);}
static int spanFor(int n){
    if(VerticalPlanned(n) || !air.enabled || (!isEndlessRun && n>=8))return 36;
    n=VHSlot(n);
    return n==1 || n==2 || n==5 ? 28 : 32;
}
void AirForecast(char *line,int size){
    int pending=air.phase<AIR_DRAFT;
    int level=currentLevel+pending;
    int count=pending?CircuitPlan(level):grid257.count;
    int span=pending?spanFor(level):AirSpan();
    const char *goal=count?Tr("GRID","回路复电"):Tr("FUSES","保险丝");
    if(VHSeries()){
        const char *names[]={Tr("WELL","声源诱导井"),Tr("VAULT","债务密库"),Tr("BEACON","过载灯塔"),
            Tr("WARD","生命转换舱"),Tr("GATE","双向空间门"),Tr("COVENANT","疯癫契约"),
            Tr("HEART","借时心室"),isEndlessRun?Tr("RELAY","供电"):Tr("CONTAINMENT","最终收容区")};
        int id=VHSlot(level);
        char state[40];
        if(count)snprintf(state,sizeof state,Tr("GRID %d/3","回路 %d/3"),pending?0:grid257.done);
        else snprintf(state,sizeof state,"%s",goal);
        snprintf(line,size,"%02d / %s / %dF / %s",level,names[id-1],VHStories(level),state);
    }else if(VerticalPlanned(level))snprintf(line,size,"%02d   /   %dF   /   %s",level,VHStories(level),goal);
    else snprintf(line,size,"%02d   /   %d x %d   /   %s",level,span,span,goal);
    if(isEndlessRun && size>0){
        int ids[3];
        int n=Sys256EndlessRollAnomalies(g_c256.runUidLo?g_c256.runUidLo:0x2565u,Sys256EndlessStageFor(level),ids);
        if(n>0)snprintf(line+strlen(line),size-strlen(line),"   /   %s",Sys256EndlessAnomalyName(ids[0]));
    }
}
int AirSpan(void){return air.enabled && air.span ? air.span : 36;}
void AirNewRun(int enabled){
    VerticalNewRun(0);
    resetPortal();
    grid257=(Circuit257){0};
    air=(Airlock257){.enabled=enabled};
    air.span=spanFor(1);
    WristTick257(-1);
    airServices=0;CounterReset();
    held=0;actionTime=0;
}
int AirDraft(void){return air.phase==AIR_DRAFT;}
float AirPressure(void){
    if(air.phase==AIR_ENTRY)return 0;
    if(air.phase==AIR_SEAL)return fminf(1,air.time/.85f);
    if(air.phase==AIR_PRESSURE)return fmaxf(0,1-air.time/1.2f);
    return 0;
}
static void step(int phase){
    air.phase=phase;air.time=actionTime=0;
}
static void faceEast(void){
    dirX=1;dirY=0;ApplyFov();
}
void AirEnter(void){
    air.level=currentLevel;
    memset(&followers,0,sizeof followers);
    calcDoorDistances();
    air.x=1.32f;air.y=transferY(posX,posY);
    isMapOpen=0;mapFullScreen=0;
    held=1;step(AIR_ENTRY);
    AirDoor d;
    if(AirGetDoor(0,&d) && dirX*d.nx+dirY*d.ny>.25f){
        float forward=dirX*d.nx+dirY*d.ny,right=dirY*d.nx-dirX*d.ny;
        dirX=forward;dirY=right;ApplyFov();
    }else faceEast();
    PlaySfx(SFX_GATE,.42f);
}
static void chamberDraft(void){
    if(currentState==STATE_SKILL_PICK){
        currentState=STATE_PLAYING;
        ForceCursor(0);step(AIR_DRAFT);
    }else{
        step(AIR_OPEN);PlaySfx(SFX_GATE,.6f);
    }
    held=1;
}
void AirAfterSwap(void){
    air.level=currentLevel;
    airServices=0;CounterReset();
    chamberDraft();
    SaveGame();
}
void AirResume(void){
    held=1;actionTime=0;
    AirPlanDoors();
    memset(&followers,0,sizeof followers);
    if(air.phase==AIR_ENTRY || air.phase==AIR_SEAL)calcDoorDistances();
    if(!air.phase)return;
    if(air.level!=currentLevel){step(AIR_OUT);return;}
    if(air.phase==AIR_READY)CounterReady();
    if(AirDraft())chamberDraft();
    /* Loading must not seal an open hatch or skip the lever. */
}
static int terminal(void){
    if(air.y>2.83f || dirY>-.23f)return -1;
    float at=air.x+(air.y-1.12f)*dirX/(-dirY);
    return at>=2 && at<5 ? (int)at-2 : -1;
}
int AirOption(int i,char *title,int n,char *detail,int cap){
    if(i<0 || i>2)return 0;
    if(AirDraft()){
        int id=skillPickOptions[i];
        if(id<0)return 0;
        if(title)snprintf(title,n,"%d/%d   %s",skillPickRound,skillPickTotal,
            pickMode?Tr(relicDefs[id].nameEn,relicDefs[id].nameZh):Tr(inRunDefs[id].name,inRunDefs[id].nameZh));
        if(detail)snprintf(detail,cap,"%s",pickMode?Tr(relicDefs[id].descEn,relicDefs[id].descZh):Tr(inRunDefs[id].desc,inRunDefs[id].descZh));
        return 1;
    }
    int ids[3];
    if(air.phase!=AIR_READY || i>=Sys256EndlessOffer(currentLevel,ids,NULL))return 0;
    if(title)snprintf(title,n,"%s",Sys256EndlessBoonName(ids[i]));
    if(detail)snprintf(detail,cap,"%s",Tr("Endless boon","无尽奖励"));
    return 1;
}
int AirTarget(void){
    int i=terminal();
    return AirOption(i,NULL,0,NULL,0)?i:-1;
}
static void walk(float dt){
    float f=ActionIsDown(ACT_MOVE_FWD)-ActionIsDown(ACT_MOVE_BACK);
    float s=ActionIsDown(ACT_MOVE_RIGHT)-ActionIsDown(ACT_MOVE_LEFT);
    float d=dt*MOVE_SPEED*(f && s?.7071068f:1);
    float x=air.x+d*(dirX*f-dirY*s),y=air.y+d*(dirY*f+dirX*s);
    float maxX=(air.phase==AIR_LEAVE && fabsf(y-2.5f)<.33f)?6.66f:5.76f;
    if(air.x>5.76f)y=fminf(2.82f,fmaxf(2.18f,y));
    air.x=fminf(maxX,fmaxf(1.24f,x));
    air.y=fminf(3.28f,fmaxf(1.32f,y));
}
static int atEntryLever(void){
    /* Actual lever grip on the west jamb, not a button anywhere on entry. */
    float dx=1.30f-air.x,dy=3.54f-air.y,d=hypotf(dx,dy);
    return d<1.13f && dx*dirX+dy*dirY>.42f*d;
}
int AirTick(float dt){
    if(!PlatFocused())return 0;
    int use=ActionIsDown(ACT_INTERACT);
    int press=use && !held;held=use;
    air.time+=dt;
    stamina=fminf(StaminaMax(),stamina+12*dt);
    walk(dt);
    {
        AirTickAdmitted(dt);
        if(sanity<=0)return -1;
    }
    switch(air.phase){
    case AIR_ENTRY:
        if(press && atEntryLever()){
            step(AIR_SEAL);PlaySfx(SFX_CRANK,.6f);
        }break;
    case AIR_SEAL:
        if(air.time>=.85f){
            step(AIR_PRESSURE);flashlightOn=0;
            PlaySfx(SFX_GATE,.72f);SaveGame();
        }break;
    case AIR_PRESSURE:
        if(air.time-dt<.19f && air.time>=.19f)PlaySfx(SFX_IMPACT,.34f);
        if(air.time-dt<.76f && air.time>=.76f)PlaySfx(SFX_METAL_SCRAPE,.18f);
        if(air.time>=1.2f){step(AIR_READY);CounterReady();SaveGame();PlaySfx(SFX_POWER,.45f);}
        break;
    case AIR_READY:{
        if(CounterTick(dt,press,use)){actionTime=0;break;}
        if(canExtract() && air.x<2.2f && dirX<-.35f && use){
            actionTime+=dt;
            if(actionTime>=1.15f){step(AIR_OUT);AirExtract();}
            break;
        }
        actionTime=0;
        int ids[3],n=Sys256EndlessOffer(currentLevel,ids,NULL);
        if(n){
            int t=terminal();
            if(press && t>=0 && t<n && Sys256EndlessPickBoon(currentLevel/5,t)){
                PlaySfx(SFX_PICKUP,.48f);SaveGame();
            }
        }else if(press && air.x>4.65f && dirX>.35f){
            air.span=spanFor(currentLevel+1);
            return 1;
        }
        break;}
    case AIR_DRAFT:{
        int t=terminal();
        if(press && t>=0 && skillPickOptions[t]>=0){
            skillPickSel=t;currentState=STATE_SKILL_PICK;
            CloseSkillPick();chamberDraft();SaveGame();
        }
        break;}
    case AIR_OPEN:
        if(air.time>=.9f)step(AIR_LEAVE);
        break;
    case AIR_LEAVE:
        if(air.x>=6.5f){
            AirDoor d;
            if(AirGetDoor(1,&d)){
                float side=air.y-2.5f;
                float x=d.x-d.nx*.51f,y=d.y-d.ny*.51f;
                float lx=x+side*d.ny,ly=y-side*d.nx;
                if(!Blocked(lx,ly)){posX=lx;posY=ly;}
                else if(!Blocked(x,y)){posX=x;posY=y;}
                else {air.x=5.74f;break;}
                float dx=-d.nx*dirX+d.ny*dirY,dy=-d.ny*dirX-d.nx*dirY;
                dirX=dx;dirY=dy;ApplyFov();
            }
            step(AIR_OUT);PlaySfx(SFX_GATE,.45f);
            memset(keyPressed,0,sizeof keyPressed);SaveGame();
        }break;
    }
    return 0;
}
void AirLabel(char *line,int size){
    if(CounterLabel(line,size))return;
    const char *label="";
    int k=g_bindings[ACT_INTERACT],t=terminal(),ids[3],n=0;
    if(air.phase==AIR_READY && canExtract() && air.x<2.2f && dirX<-.35f){
        snprintf(line,size,Tr("Hold to extract  %d%%","长按撤离  %d%%"),(int)(actionTime*100/1.15f));return;
    }
    if(air.phase==AIR_READY)n=Sys256EndlessOffer(currentLevel,ids,NULL);
    if(AirDraft() || n){
        if(t>=0 && n && t<n)label=Sys256EndlessBoonName(ids[t]);
        else if(t>=0 && AirDraft() && skillPickOptions[t]>=0){
            int id=skillPickOptions[t];
            label=pickMode?Tr(relicDefs[id].nameEn,relicDefs[id].nameZh):Tr(inRunDefs[id].name,inRunDefs[id].nameZh);
        }else label=Tr("Face the three amber terminals on the north wall","面向左侧三台终端选择奖励");
        if(t<0 || (n?t>=n:skillPickOptions[t]<0)){
            snprintf(line,size,"%02d   /   %s",currentLevel,Tr("Face the three terminals on the north wall","面向左侧三台终端选择奖励"));
            return;
        }
    }else switch(air.phase){
    case AIR_ENTRY:label=atEntryLever()?Tr("Seal entry","关闭入口"):Tr("Return to the entry lever","返回入口拉杆");break;
    case AIR_SEAL:label=Tr("Sealing","正在关闭");break;
    case AIR_PRESSURE:label=Tr("Equalizing","气压平衡");break;
    case AIR_READY:
        if(actionTime>0){snprintf(line,size,Tr("Hold to extract  %d%%","长按撤离  %d%%"),(int)(actionTime*100/1.15f));return;}
        label=canExtract()?Tr("East: continue   /   South: trade   /   West: extract","向前深入   /   右侧商店   /   入口长按撤离"):Tr("Open the east door","向前开门深入");break;
    case AIR_OPEN:label=Tr("Opening","正在开启");break;
    case AIR_LEAVE:label=Tr("Walk through the green door","走过绿色出口");break;
    }
    if(air.phase==AIR_SEAL || air.phase==AIR_PRESSURE || air.phase>=AIR_OPEN){
        snprintf(line,size,"%02d   /   %s",currentLevel,label);return;
    }
    snprintf(line,size,"%02d   /   [%c]  %s",currentLevel,k>=32&&k<127?k:'*',label);
}
