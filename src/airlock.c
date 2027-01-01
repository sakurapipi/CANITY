#include "plan20_prototypes.h"
/* Native annex for new sectors. Old saves and practice retain the original cabin. */
#include "field_p4.h"
#include "vertical258.h"
#include "airlock.h"
#include "wallet.h"
#include "landmarks_259.h"
#include "training_drills_256.h"
#include "common.h"
#include "achievement_p6_wire.h"
#include "state.h"
#include "plat.h"
#include "world_api.h"
#include "player_api.h"
#include "player_tick.h"
#include "wrench.h"
#include "throwing.h"
#include "shop.h"
#include "station7.h"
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
#include "cell_meta.h"
#include "run_stats.h"
#include "warden.h"
#include "mimic.h"
#include "neutral.h"
#include "station_combat_p6.h"
#include "predatory_256.h"
#include "monster_evolution.h"
#include "bench.h"
#include "spider.h"
#include "cart260.h"
#include "control_effect.h"
#include "lockbox.h"
#include "calibration.h"
#include "environment_256.h"
#include "spatial_anchor.h"

Airlock257 air;
#include "station_geometry_p6.h"
static int held,shopRequested;
static float sealHold7,westTimeout7,westLeaf7;
static int hiding7;
static float lost7,doorGrace7,hideDirX7,hideDirY7;
static float wind7[12],strikeX7[12],strikeY7[12];
static int retiring7(void){return hiding7 && air.phase==AIR_ENTRY && lost7>1.6f;}
static int backOutside7(int slot,float x,float y,float dt);
static int contact7(int slot,float x,float y,float dt,float *cd);
int AirLocker7(void){return hiding7 && (air.phase==AIR_ENTRY||air.phase==AIR_READY);}
static void resetWest7(void){hiding7=0;lost7=doorGrace7=0;memset(wind7,0,sizeof wind7);sealHold7=westTimeout7=westLeaf7=0;}
static int lockerFocus7(void){
    if(!AirP6External() || dirY>=-.23f || air.y>2.65f)return 0;
    return StationFaceHit(air.x+(ST_N_FACE-air.y)*dirX/dirY)==ST_REST;
}
enum { STATION_SILENT7, STATION_GRATE7, STATION_POWER7 };
static int stationEvent7,guideOn7;
int StationGuide7(void){
    if(!guideOn7 || !hudDetail || air.phase!=AIR_READY || currentLevel!=1 ||
       !AirP6External() || air.time>=4.8f || air.time<0)return 0;
    return air.time<1.6f?1:air.time<3.2f?2:3;
}
int StationEvent7(void){return AirP6External() && air.phase==AIR_PRESSURE?stationEvent7:0;}
float StationFlicker7(void){
    if(StationEvent7()!=STATION_POWER7)return 1.f;
    return air.time>=.28f && air.time<.58f?.16f:1.f;
}
/* Only a physical second press in the same open station can confirm. */
static int skipQuoteFloor;
static float skipQuoteTime;
static float actionTime;
static void step(int phase);
static int atEntryLever(void);
static void endPursuit(void);
#include "run_economy.h"
#include "tactical_tools.h"
#include "tactical_256.h"
static void nativeDoors(void);
static int extLayout,extRest,extSkip;
static AirDoor socketsP6[2];
static AirP6ActorWire specials6[AIR_P6_SPECIAL_COUNT],loadedSpecials6[AIR_P6_SPECIAL_COUNT];
static int specialRestore6;
static void moveSpecial6(int i,float x,float y,float stun);
static void tickSpecials6(float dt);
static int ejectPursuers6(void);
static int mazePlayerActors(float x,float y);
static void retirePursuers6(void);
static int closeSill6(void);
static void resetStationCombat6(void);
static void fenceStationCombat6(void);
static void tickStationCombat6(float dt);
static void planExternal(void);
int AirP6HasOutgoing(void){return extLayout && (isEndlessRun || currentLevel<Sys256RunLastFloor());}
int AirP6External(void){return extLayout;}
#include "station_combat_p6.h"
#include "airlock_effects_p6.h"
#include "domain/rooms/airlock_portal.inc"
#include "domain/rooms/airlock_external_p6.inc"
#include "domain/rooms/airlock_followers_p6.inc"
#include "domain/rooms/airlock_combat_p6.inc"
#include "domain/rooms/airlock_annex_p3.inc"
static int canExtract(void){return !trainingMode && (!isEndlessRun || !(currentLevel%5));}
static int spanFor(int n){
    if(VerticalPlanned(n) || !air.enabled || (!isEndlessRun && n>=8))return 36;
    n=VHSlot(n);
    return n==1 || n==2 || n==5 ? 28 : 32;
}
/* Predict rules only. Never seed a sector here, even on a reroll. */
int StationIntel7(int level){
    if(!isEndlessRun && level>Sys256RunLastFloor())return P7_END;
    if(CircuitPlan(level))return P7_GRID;
    if(VHSeries() && VHSlot(level)==1)return P7_RAIL;
    if(VerticalPlanned(level) && VHStories(level)>1)return P7_VERTICAL;
    return P7_QUIET;
}
void StationForecast7(char *fact,int size,char *tip,int cap){
    int level=currentLevel+1,type=StationIntel7(level);
    const char *what=Tr("FUSES","保险丝"),*how=Tr("SCAN WALLS","沿墙搜索");
    if(type==P7_GRID){what=Tr("GRID","电网");how=Tr("POWER UP","需复电");}
    if(type==P7_RAIL){what=Tr("MINE ?","或有矿车");how=Tr("FAST/LOUD","捷径有噪声");}
    if(type==P7_VERTICAL){what=Tr("STAIRS","多层");how=Tr("FIND FUSES","寻找保险丝");}
    if(type==P7_END){snprintf(fact,size,"%s",Tr("END","终点"));how=Tr("EXTRACT","撤离");}
    else snprintf(fact,size,"%02d %s",level,what);
    if(isEndlessRun && canExtract())how=Tr("EXIT WEST","西门可撤离");
    snprintf(tip,cap,"%s",how);
}
static int atGrate7(AirDoor d,float x,float y){
    float depth=AirPortalDepth(d,x,y);
    return depth>=-.01f && depth<1.15f && fabsf(AirPortalSide(d,x,y))<.48f;
}
static int sealEvent7(void){
    AirDoor d;
    if(AirGetDoor(0,&d)){
        for(int i=0;i<MON_HUNTER_MAX;i++)if(monHunters[i].active && !AirFollowerAt(i,NULL,NULL)
            && atGrate7(d,monHunters[i].x,monHunters[i].y))return STATION_GRATE7;
        for(int i=0;i<LIGHTBEAST_MAX;i++)if(lightBeasts[i].active && !AirFollowerAt(MON_HUNTER_MAX+i,NULL,NULL)
            && atGrate7(d,lightBeasts[i].x,lightBeasts[i].y))return STATION_GRATE7;
    }
    return StationIntel7(currentLevel+1)==P7_GRID?STATION_POWER7:STATION_SILENT7;
}
void AirForecast(char *line,int size){
    int pending=air.phase<AIR_DRAFT || air.phase==AIR_TRANSFER;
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
        if(count && (pending || CircuitIsolated()))snprintf(state,sizeof state,"%s",Tr("3 LINES + MAIN","三分闸 + 总闸"));
        else if(count)snprintf(state,sizeof state,Tr("GRID %d/3","回路 %d/3"),grid257.done);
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
    resetWest7();TrailReset259();
    VerticalNewRun(0);
    resetPortal();AirResumeLayout(0);
    grid257=(Circuit257){0};
    air=(Airlock257){.enabled=enabled};
    air.span=spanFor(1);
    WristTick257(-1);
    airServices=0;CounterReset();resetStationCombat6();
    held=0;actionTime=0;
}
#include "tutorial.h"
void AirTrainingDock7(void){
    if(!trainingMode || guideMode)return;
    AirNewRun(1);
    extLayout=1;air.span=36;
    socketsP6[0]=dock6(32,18,1);
    socketsP6[1]=(AirDoor){0};
    exitX=socketsP6[0].x-.259f;exitY=18.5f;
    AirPlanDoors();breakerOpen=1;air.time=1.f;
}
int AirDraft(void){return air.phase==AIR_DRAFT;}
float AirPressure(void){
    if(air.phase==AIR_ENTRY)return 0;
    if(air.phase==AIR_SEAL)return fminf(1,air.time/.85f);
    if(air.phase==AIR_PRESSURE)return fmaxf(0,1-air.time/1.2f);
    return 0;
}
static void step(int phase){
    guideOn7=phase==AIR_READY && air.phase==AIR_PRESSURE && currentLevel==1 && !shopRequested;
    stationEvent7=phase==AIR_PRESSURE && extLayout?sealEvent7():STATION_SILENT7;
    if(phase!=AIR_SEAL && phase!=AIR_PRESSURE && phase!=AIR_READY)shopRequested=0;
    if(phase!=AIR_ENTRY)resetWest7();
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
    AchievementP6CancelSeal();
    skipQuoteFloor=0;skipQuoteTime=0;
    air.level=currentLevel;
    if(extLayout)clearPursuit();else endPursuit();
    calcDoorDistances();
    air.x=1.32f;air.y=transferY(posX,posY);
    isMapOpen=0;mapFullScreen=0;
    resetWest7();held=1;step(AIR_ENTRY);
    AirDoor d;
    if(AirGetDoor(0,&d) && dirX*d.nx+dirY*d.ny>.25f){
        float forward=dirX*d.nx+dirY*d.ny,right=dirY*d.nx-dirX*d.ny;
        dirX=forward;dirY=right;ApplyFov();
    }else faceEast();
    if(extLayout){
        /* A coordinate crossing is not a seal, a purchase or a combat reset. */
        chargeItem6=isCharging?throwSelected:-1;
        throwHeld6=ActionIsDown(ACT_THROW);
    }else PlaySfx(SFX_GATE,.42f);
}
static void chamberDraft(void){
    if(DRAFT_ENABLED_P6 && currentState==STATE_SKILL_PICK){
        currentState=STATE_PLAYING;
        ForceCursor(0);step(AIR_DRAFT);
    }else{
        step(AIR_OPEN);PlaySfx(SFX_GATE,.6f);
    }
    held=1;
}
void AirAfterSwap(void){
    AchievementP6CancelSeal();
    endPursuit();
    air.level=currentLevel;
    airServices=0;extRest=extSkip=0;CounterReset();
    chamberDraft();
    if(extLayout){faceEast();resetStationCombat6();}
    /* Only rebase while both doors are closed. The camera, furnishings
       and player move together; neither doorway teleports the player. */
    if(AirNative()){
        deckTiles(0,26,0);worldMap[28][6]=1;
        seatPlayer();
    }
    SaveGame();
}
void AirResume(void){
    shopRequested=0;
    if(!DRAFT_ENABLED_P6 && air.phase==AIR_DRAFT){
        step(AIR_OPEN);currentState=STATE_PLAYING;ForceCursor(0);RewardResetPending();
    }
    skipQuoteFloor=0;skipQuoteTime=0;
    TrailReset259();
    resetWest7();held=1;actionTime=0;
    AirPlanDoors();
    if(AirNative())AirLayoutRestore();
    if(!air.phase){clearPursuit();return;}
    endPursuit();
    if(extLayout){fenceStationCombat6();if(specialRestore6){memcpy(specials6,loadedSpecials6,sizeof specials6);specialRestore6=0;}}
    if(air.level!=currentLevel || air.phase<AIR_ENTRY || air.phase>AIR_TRANSFER){step(AIR_OUT);return;}
    if(!AirNative() && (air.phase==AIR_ENTRY || air.phase==AIR_SEAL))calcDoorDistances();
    if(!AirNative())air.y=cabinY(air.x,air.y);
    if(air.phase==AIR_READY){CounterReady();
#ifdef SCAVENGER_SLOW_CLEAR_P6
        if(extLayout)ScavengerSlowClear();
#endif
    }
    if(AirDraft()){
        if(extLayout){
            /* Resume the saved reward list in its physical northern panel.
               The generic reward loader restores STATE_SKILL_PICK; cabin
               input is owned by STATE_PLAYING, so leave the generic overlay
               without rerolling or resetting either pending round. */
            currentState=STATE_PLAYING;ForceCursor(0);
        }else chamberDraft();
    }
    /* Loading must not seal an open hatch or skip the lever. */
}
static int terminal(void){
    if(air.y>3.32f || dirY>-.23f)return -1;
    float at=air.x+(air.y-1.23f)*dirX/(-dirY);
    return at>=2 && at<5 ? (int)at-2 : -1;
}
int AirOption(int i,char *title,int n,char *detail,int cap){
    if(i<0 || i>2)return 0;
    if(AirDraft()){
        int id=skillPickOptions[i];
        if(id<0)return 0;
        if(title)snprintf(title,n,"%d/%d   %s",skillPickRound,skillPickTotal,
            pickMode?Tr(relicDefs[id].nameEn,relicDefs[id].nameZh):Tr(inRunDefs[id].name,inRunDefs[id].nameZh));
        if(detail)snprintf(detail,cap,"%s",pickMode?Tr(relicDefs[id].descEn,relicDefs[id].descZh):GrowthCardDescription(id));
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
#include "domain/rooms/airlock_player_p6.inc"
/* An enemy must telegraph, then connect with the position it attacked.
   Stepping away or stepping into cover defeats the strike. */
static int contact7(int slot,float x,float y,float dt,float *cd){
    if((unsigned)slot>=12)return 0;
    if(hiding7 || *cd>0){wind7[slot]=0;return 0;}
    if(wind7[slot]>0){
        wind7[slot]-=dt;
        if(wind7[slot]>0)return 0;
        if(Dist2(strikeX7[slot],strikeY7[slot],air.x,air.y)>.39f*.39f ||
           Dist2(x,y,air.x,air.y)>.69f*.69f || !cabinClear(x,y,air.x,air.y)){
            *cd=.74f;return 0;
        }
        return 1;
    }
    if(Dist2(x,y,air.x,air.y)<.60f*.60f && cabinClear(x,y,air.x,air.y)){
        strikeX7[slot]=air.x;strikeY7[slot]=air.y;
        wind7[slot]=slot<3?.42f:slot<5?.34f:.51f;PlaySfx(SFX_STEP,.52f);
    }
    return 0;
}
/* Hand each body back separately. Never clear the whole group or spawn a
   replacement. A closed leaf and a busy landing both delay the retreat. */
static int backOutside7(int slot,float x,float y,float dt){
    (void)dt;
    if(!retiring7()||x>1.36f || fabsf(y-2.5f)>.30f || AirEntryOpening()<.92f)return 0;
    AirDoor door;if(!AirGetDoor(0,&door))return 0;
    for(int step=0;step<12;step++){
        float px=door.x-.75f-.45f*step,py=door.y;
        if(Blocked(px,py)||!AiLaneClear(door.x-.30f,py,px,py)||!mazePlayerActors(px,py))continue;
        if(slot<AIR_THREAT_SLOTS){
            Monster *m=slot<3?&monHunters[slot]:&lightBeasts[slot-3];
            m->x=m->prevX=m->memX=m->tx=px;m->y=m->prevY=m->memY=m->ty=py;
            m->state=0;m->repath=0;m->facing=3.14159f;
            followers.actors[slot]=(AirFollower){0};followers.stun[slot]=0;
        }else{
            int k=slot-AIR_THREAT_SLOTS;
            moveSpecial6(k,px,py,0);specials6[k]=(AirP6ActorWire){0};
        }
        doorGrace7=4.f;return 1;
    }
    return 0;
}
static void walk(float dt){
    PlayerFrameInput input=PlayerCabinMovement(dt);
    float f=input.forward,s=input.strafe;
    float d=PlayerMoveDistance(dt,1)*(f && s?.7071068f:1);
    if(extLayout){d*=AirP6EffectSpeed(-1,air.x,air.y);walkExternalPlayer(d*(dirX*f-dirY*s),d*(dirY*f+dirX*s));return;}
    float x=air.x+d*(dirX*f-dirY*s),y=air.y+d*(dirY*f+dirX*s);
    if(air.x>5.76f){
        float limit=AirNative()?.25f:.32f;
        y=fminf(2.5f+limit,fmaxf(2.5f-limit,y));
    }
    float maxX=(air.phase==AIR_LEAVE && fabsf(y-2.5f)<(AirNative()?.26f:.33f))?(AirNative()?7.32f:6.66f):5.76f;
    air.x=fminf(maxX,fmaxf(1.24f,x));
    air.y=cabinY(air.x,y);
    if(AirNative()){
        if(air.x>5.04f)air.y=fmaxf(1.76f,air.y);
        seatPlayer();
    }
}
static int atEntryLever(void){
    if(extLayout && air.x<1.24f)return 0; /* Do not close a leaf across the player. */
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
    if(air.phase!=AIR_READY || air.x<=4.65f || dirX<=.35f)return 0;
    if(extLayout){
        float targetY=air.y+(6.f-air.x)*dirY/dirX;
        float leverY=air.y+(5.69f-air.x)*dirY/dirX;
        return fabsf(targetY-2.5f)<.60f || (air.x<=5.69f && fabsf(leverY-3.54f)<.59f);
    }
    if(!AirNative())return 1;
    float dx=5.69f-air.x,dy=3.54f-air.y;
    return dx*dirX+dy*dirY>.22f*hypotf(dx,dy) && dy<1.58f;
}
int AirP6RestUsed(void){return extLayout && extRest;}
/* FIXED_RESULT: Manual recovery retired. Sealed rooms regenerate automatically. */
int AirP6Rest(void){return 0;} /* Old manual action retired. */
int AirShopPending(void){return shopRequested&&(air.phase==AIR_SEAL||air.phase==AIR_PRESSURE);}
void AirRequestShop(void){
    if(AirLocker7())return;
    if(air.phase==AIR_READY){
        int row=CounterRow();
        if(AirP6OpenBench() && extLayout){
            shopPage=SHP_SHOP;shopRow=(unsigned)row<SHOP_OFFERS?row:0;
        }
        return;
    }
    if(air.phase==AIR_SEAL||air.phase==AIR_PRESSURE){shopRequested=1;uiDirty=1;}
}
int AirP6OpenBench(void){
    if(AirLocker7())return 0;
    if(air.phase!=AIR_READY || currentState!=STATE_PLAYING || TacticalPanelOpen() || Tact256WheelOpen())return 0;
    shopRequested=0;
    LoopClearInputEdges();LoopClearPurchaseConfirmations();
    guideOn7=0;CounterReset();ShopOpen(currentLevel);StationClear7();StationInspect7(-1);
    shopPage=extLayout?SHP_UPGRADE:SHP_TREE;shopRow=0;currentState=STATE_SAFEHOUSE;
    held=1;ForceCursor(1);uiDirty=1;return 1;
}
int AirStationFace(void){
    if(!extLayout || air.phase!=AIR_READY || dirY>=-.23f || air.y>3.34f)return -1;
    return StationFaceHit(air.x+(ST_N_FACE-air.y)*dirX/dirY);
}
int AirP6Terminal(void){
    int ids[3],id=AirStationFace();
    return id>=0 && id<=ST_TUNE && !Sys256EndlessOffer(currentLevel,ids,NULL)?id:-1;
}
int AirCanInteract(void){
    if(AirP6Terminal()>=0)return 1;
    if(AirOpenMarket())return (air.x>=1.24f && atEntryLever()) || CounterRow()>=0;
    if(air.phase==AIR_ENTRY)return atEntryLever()||lockerFocus7()||AirLocker7();
    if(air.phase==AIR_DRAFT)return AirTarget()>=0;
    if(air.phase!=AIR_READY)return 0;
    int ids[3];
    if(CounterMenu())return CounterRow()==6 || ShopCooldownOf(CounterRow())<=0;
    return CounterRow()>=0 || atExtraction() || AirTarget()>=0 ||
           (atEast() && !Sys256EndlessOffer(currentLevel,ids,NULL));
}
int AirTick(float dt){
    if(!PlatFocused()){sealHold7=0;shopRequested=0;if(extLayout){CounterReset();fenceStationCombat6();}actionTime=0;held=1;skipQuoteFloor=0;return 0;}
    if(resetInputState){
        actionTime=0;held=1;
        if(air.phase==AIR_READY)CounterReset();
    }
    const int practice=PracticeDrillActive256() && Sys256TrainingCfg()->activeDrill==TRAIN_DRILL_SEAL;
    int use=ActionIsDown(ACT_INTERACT);
    int press=use && !held;held=use;
    if(!AirCombatActive())resetInputState=0;
    air.time+=dt;
    skipQuoteTime=fmaxf(0,skipQuoteTime-dt);
    if(!atEast() || !skipQuoteTime)skipQuoteFloor=0;
    if(extLayout && air.phase==AIR_ENTRY){
        westTimeout7=fmaxf(0,westTimeout7-dt);
        westLeaf7=fminf(1,fmaxf(0,westLeaf7+(westTimeout7>0?1.f:-1.f)*dt*3.5f));
    }
    if(extLayout && (air.phase==AIR_ENTRY||air.phase==AIR_READY) &&
       press && !TacticalPanelOpen() && !Tact256WheelOpen() &&
       (hiding7 || (lockerFocus7() && !ControlActive() && (air.phase==AIR_ENTRY || AirP6Terminal()==ST_REST)))){
        hiding7=!hiding7;sealHold7=0;press=0;lost7=0;
        if(hiding7){
            hideDirX7=dirX;hideDirY7=dirY;dirX=0;dirY=1;flashlightOn=0;
            memset(wind7,0,sizeof wind7);
        }else{dirX=hideDirX7;dirY=hideDirY7;}
        ApplyFov();
        CounterReset();fenceStationCombat6();PlaySfx(SFX_GATE,.28f);uiDirty=1;
    }
    if(hiding7){
        lost7+=dt;
        if(dirY<.59f){dirX=copysignf(.8f,dirX);dirY=.6f;ApplyFov();}
        PlayerModalIdle(dt);
    }
    doorGrace7=fmaxf(0,doorGrace7-dt);
    if(extLayout)tickStationCombat6(dt);
    if(extLayout&&air.phase==AIR_READY&&(TacticalPanelOpen()||Tact256WheelOpen())){CounterReset();held=1;return 0;}
    if(!AirLocker7() && !AirP6ChargeFocused())walk(dt);
    if(extLayout && air.phase==AIR_SEAL && air.time-dt<.29f && air.time>=.29f && !closeSill6()){
        step(AIR_ENTRY);held=1;return 0; /* Reopen and permit bodies to move, then require another lever edge. */
    }
    if(AirNative() && (air.phase==AIR_SEAL || air.phase==AIR_PRESSURE)){
        AirTickSeal(dt);
        return sanity<=0?-1:0;
    }
    if(AirCombatActive()){
        if(extLayout)Pred256Tick(dt);
        WrenchKnockUpdate(dt);
        resetInputState=0;
        if(!AirLocker7())WrenchTick(dt);
        /* The release pulse wins ties with a bite on the final pressure tick. */
        if(air.phase==AIR_PRESSURE && air.time>=1.2f){if(air.time-dt<1.2f || !extLayout)pressurePulse();}
        else if(!practice || !Sys256TrainingCfg()->aiPaused){AirTickAdmitted(dt);if(extLayout)tickSpecials6(dt);}
        if(practice)sanity=SanityMax();
        else sanity+=Sys256EmergencyBreath(currentLevel,sanity);
        if(sanity<=0)return -1;
    }
    if(AirLocker7())return 0;
    switch(air.phase){
    case AIR_ENTRY:
        if(extLayout){
            if(!atEntryLever() || ControlActive() || TacticalPanelOpen() || Tact256WheelOpen())sealHold7=0;
            else if(press || sealHold7>0){
                if(use){
                    sealHold7+=dt;
                    if(sealHold7>=1.f){
                        if(westLeaf7>0){sealHold7=0;westTimeout7=0;AchievementP6SealRequested();
                            CounterReset();step(AIR_SEAL);air.time=.85f;PlaySfx(SFX_CRANK,.6f);}
                        else {AchievementP6SealRequested();CounterReset();step(AIR_SEAL);PlaySfx(SFX_CRANK,.6f);}
                    }
                }else{
                    sealHold7=0;
                    if(westTimeout7>0)westTimeout7=0;
                    else if(closeSill6())westTimeout7=8.f;
                    PlaySfx(SFX_GATE,.48f);
                }
                break;
            }
        }
        if(press && extLayout && AirP6CombatInputAllowed() && AirP6EffectInteract())break;
        if(press && !extLayout && atEntryLever()){
            AchievementP6SealRequested();
            CounterReset();step(AIR_SEAL);PlaySfx(SFX_CRANK,.6f);
        }else if(extLayout){counterAccess=1;CounterTick(dt,press,use);counterAccess=0;}break;
    case AIR_SEAL:
        if(air.time>=.85f){
            step(AIR_PRESSURE);flashlightOn=0;if(extLayout){resetStationCombat6();if(!trainingMode){TrailExit259();RunEconomyFloorGold();}ControlReset();}
            PlaySfx(SFX_GATE,.72f);if(!practice)SaveGame();
        }break;
    case AIR_PRESSURE:
        if(air.time-dt<.19f && air.time>=.19f)PlaySfx(SFX_IMPACT,.34f);
        if(air.time-dt<.34f && air.time>=.34f){
            if(StationEvent7()==STATION_GRATE7)PlaySfx(SFX_METAL_SCRAPE,.25f);
            else if(StationEvent7()==STATION_POWER7)PlaySfx(SFX_POWER,.16f);
        }
        if(practice && air.time>=1.2f){
            endPursuit();PracticeSealComplete259();PlaySfx(SFX_POWER,.45f);
            return 0;
        }
        if(extLayout && air.time>=1.2f && air.time<7.2f){
            int trappedCount=0;for(int i=0;i<AirP6ThreatSlots();i++)trappedCount+=AirFollowerAt(i,NULL,NULL);if(trappedCount)break;
        }
        if(air.time>=1.2f){if(extLayout){ControlReset();retirePursuers6();clearPursuit();}
#ifdef SCAVENGER_SLOW_CLEAR_P6
            if(extLayout)ScavengerSlowClear();
#endif
            step(AIR_READY);if(extLayout)FieldP4Seal();CounterReady();SaveGame();PlaySfx(SFX_POWER,.45f);
            if(shopRequested)AirRequestShop();}
        break;
    case AIR_READY:{
        if(press)guideOn7=0;
        int north=AirP6Terminal();
        /* Always retire stale holds before handing a press to another face. */
        if(CounterTick(dt,press,use)){actionTime=0;break;}
        if(press&&north==ST_BENCH){AirP6OpenBench();break;}
        if(press&&north==ST_REST)break;
        if(press&&north==ST_TUNE){if(AirP6OpenBench()){StationInspect7(P7_WATCH);shopRow=2;}break;}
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
            if(trainingMode){
                clearPursuit();LoopCancelTransientInput();AirTrainingDock7();
                posX=29.5f;posY=18.5f;dirX=-1;dirY=0;ApplyFov();
                return 0;
            }
            if(ActionIsDown(ACT_SPRINT) && GrowthCanSkipFloor(currentLevel+1)){
                if(skipQuoteFloor!=currentLevel){
                    skipQuoteFloor=currentLevel;skipQuoteTime=3.f;uiDirty=1;break;
                }
                skipQuoteFloor=0;clearPursuit();
                if(extLayout){extSkip=1;step(AIR_TRANSFER);PlaySfx(SFX_CRANK,.45f);SaveGame();break;}
                air.span=spanFor(currentLevel+2);
                return 2;
            }
            skipQuoteFloor=0;clearPursuit();
            if(AirNative() || extLayout){
                extSkip=0;
                /* Show the motor engaging before generating the next sector
                   on the simulation thread, with both shutters closed. */
                step(AIR_TRANSFER);PlaySfx(SFX_CRANK,.45f);
            }else{air.span=spanFor(currentLevel+1);return 1;}
        }
        break;}
    case AIR_TRANSFER:
        if(air.time>=.32f){
            int jump=extSkip && GrowthCanSkipFloor(currentLevel+1)?2:1;
            extSkip=0;step(AIR_READY);
            /* Checkpoint the fully sealed old station before any mutating
               generation. Do not advance on a failed write. */
            if(extLayout){SaveGame();if(g_saveState!=1){pickupMsg=Tr("Transfer cancelled: save failed","存档失败，已取消转运");pickupMsgTimer=1.5f;return 0;}}
            air.span=spanFor(currentLevel+jump);return jump;
        }
        break;
    case AIR_DRAFT:{
        int t=terminal();
        if(press && t>=0 && skillPickOptions[t]>=0){
            skillPickSel=t;currentState=STATE_SKILL_PICK;
            CloseSkillPick();chamberDraft();SaveGame();
        }
        break;}
    case AIR_OPEN:
        if(air.time>=.9f){step(AIR_LEAVE);if(AirNative())worldMap[28][6]=0;}
        break;
    case AIR_LEAVE:
        if(AirNative()){
            if(air.x>=7.25f)AirClearDock();
            break;
        }
        if(!extLayout&&air.x>=6.5f){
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
    const char *action=VkName(g_bindings[ACT_INTERACT]);
    if(AirLocker7()){snprintf(line,size,Tr("[%s] Leave locker","[%s] 离开藏身点"),action);return;}
    if(extLayout && air.phase==AIR_ENTRY){
        if(lockerFocus7()){snprintf(line,size,Tr("[%s] Hide","[%s] 藏身"),action);return;}
        if(sealHold7>0){snprintf(line,size,Tr("Seal west door  %.0f%%","封闭西门  %.0f%%"),sealHold7*100);return;}
        if(westTimeout7>0){snprintf(line,size,Tr("West closed %.1fs / Hold %s to seal","西门临时关闭 %.1f秒 / 长按 %s 封舱"),westTimeout7,action);return;}
        if(atEntryLever()){snprintf(line,size,Tr("[%s] Close 8s / Hold 1s to seal","[%s] 短按关闭8秒 / 长按1秒封舱"),action);return;}
    }
    if(CounterLabel(line,size))return;
    int north=AirP6Terminal();
    if(north>=0){snprintf(line,size,"[%s] %s",action,north==ST_REST?Tr("Hide","藏身"):north==ST_TUNE?Tr("Resonator","共振台"):Tr("Workbench","改造工作台"));return;}
    const char *key=VkName(g_bindings[ACT_INTERACT]);
    if(AirShopPending()){snprintf(line,size,"%s",Tr("Counter opens after sealing","封舱完成后自动打开补给柜"));return;}
    if(AirOpenMarket()){
        if(air.x>=1.24f && atEntryLever())snprintf(line,size,Tr("[%s] Seal west shutter","[%s] 锁闭西门"),key);
        else if(AirThreatCount())snprintf(line,size,"%s",Tr("PURSUIT INSIDE / NE SERVICE BOOTH","追兵已入站 / 东北角检修柜"));
        else snprintf(line,size,"%s",Tr("WEST OPEN / SEAL AT WEST LEVER","西门开放 / 西侧拉杆封舱"));
        return;
    }
    if(AirNative() && air.phase==AIR_PRESSURE && air.time>=1.2f){
        snprintf(line,size,Tr("DISCHARGE  /  %d stunned  %.1fs","均压脉冲  /  已震晕 %d  %.1f秒"),AirThreatCount(),fmaxf(0,7.2f-air.time));
        return;
    }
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
        else if(atEast() && GrowthCanSkipFloor(currentLevel+1)){
            char useName[40];snprintf(useName,sizeof useName,"%s",key);
            snprintf(line,size,skipQuoteFloor==currentLevel?
                Tr("Confirm %s + %s: go to F%d; forfeit F%d loot and clearance","再次按 %s + %s：前往%d层，放弃%d层物资和结算"):
                Tr("East: continue / %s + %s: skip to F%d, forfeit F%d rewards","东门深入 / %s + %s：直达%d层，放弃%d层收益"),
                VkName(g_bindings[ACT_SPRINT]),useName,currentLevel+2,currentLevel+1);
            return;
        }else if(atEast())label=Tr("Open east door","开启东门深入");
        else if(extLayout && (dirY<-.55f || dirY>.55f)){line[0]=0;return;}
        else if(extLayout)label=canExtract()?Tr("East: continue   /   West: extract","东门深入   /   西门撤离"):
            Tr("East: continue","东门深入");
        else label=canExtract()?Tr("East: continue   /   South: trade   /   West: extract","东门深入   /   南侧商人   /   西门撤离"):
            Tr("East: continue   /   South: trade","东门深入   /   南侧商人");
        break;}
    case AIR_DRAFT:label=Tr("Choose a reward at the north terminals","面向北侧终端选择奖励");break;
    case AIR_TRANSFER:label=Tr("Docking next sector","正在对接下一区域");break;
    case AIR_OPEN:label=Tr("Opening east door","东门正在开启");break;
    case AIR_LEAVE:label=Tr("Walk through the green east door","穿过绿色东门");break;
    }
    if(AirCanInteract())snprintf(line,size,"%02d   /   [%s]  %s",currentLevel,key,label);
    else snprintf(line,size,"%02d   /   %s",currentLevel,label);
}

#ifdef _WIN32
#include "network/net_room_image.h"
/* Mutable room-owned simulation state; do not include OS handles or profiles. */
void RoomFields_airlock(RoomImageVisitor visit,void *ctx) {
#define FIELD(v) visit(ctx,&(v),sizeof(v))
    FIELD(actionTime); FIELD(air); FIELD(chargeItem6); FIELD(counterAccess);
    FIELD(distanceToHatch); FIELD(doorGrace7); FIELD(doors); FIELD(extLayout);
    FIELD(extRest); FIELD(extSkip); FIELD(flight6); FIELD(flightFloor6);
    FIELD(flightSeed6); FIELD(followers); FIELD(guideOn7); FIELD(hatchFieldRefresh);
    FIELD(held); FIELD(hideDirX7); FIELD(hideDirY7); FIELD(hiding7);
    FIELD(imported6); FIELD(leverLatch); FIELD(loadedSpecials6); FIELD(lost7);
    FIELD(marketLive); FIELD(nativeFloor); FIELD(sealHold7); FIELD(shopRequested);
    FIELD(shutterOpen); FIELD(skipQuoteFloor); FIELD(skipQuoteTime); FIELD(socketsP6);
    FIELD(specialRestore6); FIELD(specials6); FIELD(stationEvent7); FIELD(strikeX7);
    FIELD(strikeY7); FIELD(throwHeld6); FIELD(westLeaf7); FIELD(westTimeout7);
    FIELD(wind7);
#undef FIELD
}
#endif
