/* The cabin has its own 7x5 coordinate frame. The sector player remains
   on a valid tile throughout, even if a save happens between two ticks. */
#include "vertical258.h"
#include "airlock.h"
#include "landmarks_259.h"
#include "training_drills_256.h"
#include "common.h"
#include "state.h"
#include "plat.h"
#include "world_api.h"
#include "player_api.h"
#include "player_tick.h"
#include "wrench.h"
#include "shop.h"
#include "loop_api.h"
#include "loop_private.h"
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
    TrailReset259();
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
static void endPursuit(void){
    clearPursuit();
    WrenchFenceSpace();
    sprinting=0;
    LoopCancelTransientInput();
}
void AirEnter(void){
    air.level=currentLevel;
    endPursuit();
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
    endPursuit();
    air.level=currentLevel;
    airServices=0;CounterReset();
    chamberDraft();
    SaveGame();
}
void AirResume(void){
    TrailReset259();
    held=1;actionTime=0;
    AirPlanDoors();
    if(!air.phase){clearPursuit();return;}
    endPursuit();
    if(air.level!=currentLevel || air.phase<AIR_ENTRY || air.phase>AIR_LEAVE){step(AIR_OUT);return;}
    if(air.phase==AIR_ENTRY || air.phase==AIR_SEAL)calcDoorDistances();
    air.y=cabinY(air.x,air.y);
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
    int rank=Sys256EndlessBoonRank(ids[i]);
    if(title)snprintf(title,n,"%s   Lv.%d > %d / %d",Sys256EndlessBoonName(ids[i]),rank,rank+1,Sys256EndlessBoonMaxRank(ids[i]));
    if(detail)Sys256EndlessBoonDesc(ids[i],detail,cap);
    return 1;
}
int AirTarget(void){
    int i=terminal();
    return AirOption(i,NULL,0,NULL,0)?i:-1;
}
static void walk(float dt){
    PlayerFrameInput input=PlayerCabinMovement(dt);
    float f=input.forward,s=input.strafe;
    float d=PlayerMoveDistance(dt,1)*(f && s?.7071068f:1);
    float x=air.x+d*(dirX*f-dirY*s),y=air.y+d*(dirY*f+dirX*s);
    if(air.x>5.76f)y=fminf(2.82f,fmaxf(2.18f,y));
    float maxX=(air.phase==AIR_LEAVE && fabsf(y-2.5f)<.33f)?6.66f:5.76f;
    air.x=fminf(maxX,fmaxf(1.24f,x));
    air.y=cabinY(air.x,y);
}
static int atEntryLever(void){
    /* Actual lever grip on the west jamb, not a button anywhere on entry. */
    float dx=1.30f-air.x,dy=3.54f-air.y,d=hypotf(dx,dy);
    return d<=1.55f && dx*dirX+dy*dirY>.30f*d;
}
float AirExitOpening(void){
    return air.phase==AIR_LEAVE?1.f:air.phase==AIR_OPEN?fminf(1,air.time/.9f):0;
}
static int atExtraction(void){
    if(air.phase!=AIR_READY || !canExtract() || air.x>=2.2f ||
       fabsf(air.y-2.5f)>=.72f || dirX>=-.35f)return 0;
    float y=air.y+(1.f-air.x)*dirY/dirX;
    return fabsf(y-2.5f)<.56f;
}
static int atEast(void){
    return air.phase==AIR_READY && air.x>4.65f && dirX>.35f;
}
int AirCanInteract(void){
    if(air.phase==AIR_ENTRY)return atEntryLever();
    if(air.phase==AIR_DRAFT)return AirTarget()>=0;
    if(air.phase!=AIR_READY)return 0;
    int ids[3];
    if(CounterMenu())return ShopCooldownOf(CounterRow())<=0;
    return CounterRow()>=0 || atExtraction() || AirTarget()>=0 ||
           (atEast() && !Sys256EndlessOffer(currentLevel,ids,NULL));
}
int AirTick(float dt){
    if(!PlatFocused()){actionTime=0;held=1;return 0;}
    if(resetInputState){
        actionTime=0;held=1;
        if(air.phase==AIR_READY)CounterReset();
    }
    const int practice=PracticeDrillActive256() && Sys256TrainingCfg()->activeDrill==TRAIN_DRILL_SEAL;
    int use=ActionIsDown(ACT_INTERACT);
    int press=use && !held;held=use;
    if(!AirCombatActive())resetInputState=0;
    air.time+=dt;
    walk(dt);
    if(AirCombatActive()){
        WrenchKnockUpdate(dt);
        resetInputState=0;
        WrenchTick(dt);
        /* The release pulse wins ties with a bite on the final pressure tick. */
        if(air.phase==AIR_PRESSURE && air.time>=1.2f)pressurePulse();
        else if(!practice || !Sys256TrainingCfg()->aiPaused)AirTickAdmitted(dt);
        if(practice)sanity=SanityMax();
        else sanity+=Sys256EmergencyBreath(currentLevel,sanity);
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
            PlaySfx(SFX_GATE,.72f);if(!practice)SaveGame();
        }break;
    case AIR_PRESSURE:
        if(air.time-dt<.19f && air.time>=.19f)PlaySfx(SFX_IMPACT,.34f);
        if(air.time-dt<.76f && air.time>=.76f)PlaySfx(SFX_METAL_SCRAPE,.18f);
        if(practice && air.time>=1.2f){
            endPursuit();PracticeSealComplete259();PlaySfx(SFX_POWER,.45f);
            return 0;
        }
        if(air.time>=1.2f){step(AIR_READY);CounterReady();SaveGame();PlaySfx(SFX_POWER,.45f);}
        break;
    case AIR_READY:{
        if(CounterTick(dt,press,use)){actionTime=0;break;}
        if(atExtraction() && use && (press || actionTime>0)){
            actionTime+=dt;
            if(actionTime>=1.15f){endPursuit();step(AIR_OUT);AirExtract();}
            break;
        }
        actionTime=0;
        int ids[3],n=Sys256EndlessOffer(currentLevel,ids,NULL);
        if(n){
            int t=terminal();
            if(press && t>=0 && t<n && Sys256EndlessPickBoon(currentLevel/5,t)){
                PlaySfx(SFX_PICKUP,.48f);SaveGame();
            }
        }else if(press && atEast()){
            clearPursuit();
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
            endPursuit();step(AIR_OUT);PlaySfx(SFX_GATE,.45f);
            memset(keyPressed,0,sizeof keyPressed);SaveGame();
        }break;
    }
    return 0;
}
void AirLabel(char *line,int size){
    if(CounterLabel(line,size))return;
    const char *key=VkName(g_bindings[ACT_INTERACT]);
    if(atExtraction()){
        snprintf(line,size,Tr("[%s] Hold to extract  %d%%","[%s] 长按撤离  %d%%"),key,(int)(actionTime*100/1.15f));return;
    }
    int t=AirTarget();
    if(t>=0){
        char name[160];
        AirOption(t,name,sizeof name,NULL,0);
        snprintf(line,size,"[%s]  %s",key,name);return;
    }
    const char *label="";
    switch(air.phase){
    case AIR_ENTRY:
        label=atEntryLever()?Tr("Seal west shutter","关闭西门卷帘"):
              Tr("Approach and face the lever beside the west door","靠近并面向西门旁的入口拉杆");break;
    case AIR_SEAL:label=Tr("Sealing","正在关闭");break;
    case AIR_PRESSURE:label=Tr("Equalizing","气压平衡");break;
    case AIR_READY:{
        int ids[3];
        if(Sys256EndlessOffer(currentLevel,ids,NULL))
            label=Tr("North terminals: choose a boon before continuing","前往北侧终端选择恩赐后可开启东门");
        else if(atEast())label=Tr("Open east door","开启东门深入");
        else if(dirY<-.55f)label=Tr("North terminals offline  /  Open east door for next draft","北侧终端待机  /  开启东门后查看下一区奖励");
        else label=canExtract()?Tr("East: continue   /   South: trade   /   West: extract","东门深入   /   南侧商人   /   西门撤离"):
            Tr("East: continue   /   South: trade","东门深入   /   南侧商人");
        break;}
    case AIR_DRAFT:label=Tr("Choose a reward at the north terminals","面向北侧终端选择奖励");break;
    case AIR_OPEN:label=Tr("Opening east door","东门正在开启");break;
    case AIR_LEAVE:label=Tr("Walk through the green east door","穿过绿色东门");break;
    }
    if(AirCanInteract())snprintf(line,size,"%02d   /   [%s]  %s",currentLevel,key,label);
    else snprintf(line,size,"%02d   /   %s",currentLevel,label);
}
