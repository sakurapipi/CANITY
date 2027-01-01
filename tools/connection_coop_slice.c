/* Controlled production-consumer check, not a live two-computer playthrough. */
#include "common.h"
#include "airlock.h"
#include "entity.h"
#include "ai_steering.h"
#include "present_api.h"
#include "state.h"
#include "sound_event.h"
#include "threat_tier.h"
#include "item_effects.h"
#include "airlock_effects_p6.h"
#include "world_api.h"
void CollectorDebugPlace(float,float,int,float);
#include "environment_facility_p1.h"
#include "environment_256.h"
#include "coop/coop_session.h"
#include "coop/coop_sim.h"
#include "coop/coop_closure.h"
#include <stdio.h>
#include <math.h>
static int total, fail;
static int physical[256];
int __wrap_PlatKeyDown(int vk){return (unsigned)vk<256u && physical[vk];}
#define CHECK(x) do { total++; if (!(x)) { ++fail; fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x); } } while (0)
int main(void) {
    const float dt=1.0f/120;
    CoopSimStartMatch(COOP_MODE_NORMAL,COOP_TIER_1,2,26381);
    CoopWorldState *w=CoopWorld();
    CoopPlayerState *a=&w->players[0], *b=&w->players[1];
    CoopInputFrame f;
    CoopInputClear(&f);
    AirDoor d;
    if (!AirGetDoor(0,&d)) { puts("no production exit generated"); return 2; }
    a->posX=d.x-.26f*d.nx; a->posY=d.y-.26f*d.ny;
    a->dirX=(float)d.nx; a->dirY=(float)d.ny; a->pitch=.13f;
    f.moveForward=1; w->sharedBreakerOpen=0; CHECK(AirEntryOpening()==0);
    CoopSimStepPlayer(0,&f,dt); CHECK(a->region==COOP_REGION_MAZE);
    w->sharedBreakerOpen=1; CHECK(AirEntryOpening()>.99f);CoopSimStepPlayer(0,&f,dt);
    CHECK(a->region==COOP_REGION_AIRLOCK_EAST); CHECK(a->dirX>.99f); CHECK(b->region==COOP_REGION_MAZE);
    f.moveForward=-1;
    for(int i=0;i<40 && a->region!=COOP_REGION_MAZE;i++) CoopSimStepPlayer(0,&f,dt);
    CHECK(a->region==COOP_REGION_MAZE); CHECK(fabsf(a->pitch-.13f)<.001f);
    CHECK(fabsf(a->dirX-d.nx)<.01f && fabsf(a->dirY-d.ny)<.01f);
    CoopInputClear(&f);
    a->hiddenIn=b->hiddenIn=-1; a->region=b->region=COOP_REGION_MAZE;
    a->posX=b->posX; a->posY=b->posY; b->seat=COOP_SEAT_EXTRACTED;
    for(int h=0;h<MON_HUNTER_MAX;h++) monHunters[h].active=0;
    Monster *m=&monHunters[0]; m->active=1; m->x=a->posX; m->y=a->posY; m->stun=0;
    a->sanity=100;
    for(int i=0;i<260;i++) CoopSimTickSoundsAndHunters(dt);
    CHECK(a->sanity<=32.1f); CHECK(w->hunters[0].targetOwnerPlayerId==0);
    m->active=0; a->sanity=70;
    a->life=COOP_LIFE_DOWNED; a->bleedoutTimer=.04f; a->abilityCd=3; f.focusLost=1;
    for(int i=0;i<10;i++) CoopSimStepPlayer(0,&f,dt);
    CHECK(a->life==COOP_LIFE_DEAD); CHECK(a->abilityCd<3);
    a->life=COOP_LIFE_ALIVE; a->seat=COOP_SEAT_DISCONNECTED; a->disconnectTimer=120;
    CHECK(!CoopSquadHasNoRescuePath());
    a->disconnectTimer=119.999f; a->abilityCd=3; CoopSimStepPlayer(0,&f,dt);
    CHECK(a->seat==COOP_SEAT_DISCONNECTED && a->disconnectTimer==119.999f && a->abilityCd<3);
    a->disconnectTimer=0; CHECK(CoopSquadHasNoRescuePath());
    a->seat=COOP_SEAT_MIA; /* Online/LAN network timers mark expiry, not the game loop. */
    CHECK(a->seat==COOP_SEAT_MIA); CHECK(CoopSquadHasNoRescuePath());
    a->seat=b->seat=COOP_SEAT_CONNECTED; a->life=b->life=COOP_LIFE_ALIVE;
    a->region=b->region=COOP_REGION_AIRLOCK_EAST; a->airX=b->airX=2.5f;
    a->airY=b->airY=2.5f;
    CoopInputClear(&f); f.buttons=COOP_BTN_SEAL_LONG;
    for(int i=0;i<80;i++) { CoopSimStepPlayer(0,&f,dt); CoopSimStepPlayer(1,&f,dt); }
    CHECK(!w->doorSealed);
    f.buttons=0; CoopSimStepPlayer(0,&f,dt); CoopSimStepPlayer(1,&f,dt);
    f.buttons=COOP_BTN_SEAL_LONG;
    for(int i=0;i<80;i++) CoopSimStepPlayer(0,&f,dt);
    CHECK(!w->doorSealed);
    for(int i=0;i<50;i++) CoopSimStepPlayer(0,&f,dt);
    CHECK(w->doorSealed && AirEntryOpening()==0); CHECK(w->floorPhase==COOP_TRANS_SEALED_STAGE);
    w->roster.mode=COOP_MODE_ENDLESS; w->floor=4;
    CHECK(!CoopSubmitFloorVote(0,2)); CHECK(!CoopSubmitFloorVote(0,73));
    w->floor=5; w->floorPhase=COOP_TRANS_ENDLESS_NODE;
    CHECK(CoopSubmitFloorVote(0,2)); CHECK(a->seat==COOP_SEAT_EXTRACTED);
    CHECK(CoopSubmitFloorVote(1,1)); CoopTickFloorTransition(dt);
    CHECK(w->floorPhase==COOP_TRANS_READY_NEXT);
    CoopInputRecordLook(.12f,-.08f); CoopInputRecordLook(.04f,.02f);
    CoopInputConsumeLook(&f); CHECK(fabsf(f.turnYawDelta-.16f)<.001f && fabsf(f.turnPitchDelta+.06f)<.001f);
    CoopInputConsumeLook(&f); CHECK(f.turnYawDelta==0 && f.turnPitchDelta==0);
    CoopSimStartMatch(COOP_MODE_NORMAL,COOP_TIER_1,3,26381);
    CoopPlayerState *c=&w->players[2];
    a->region=b->region=c->region=COOP_REGION_AIRLOCK_EAST;
    a->carryGold=70;b->carryGold=60; c->life=COOP_LIFE_DEAD;
    CHECK(CoopRecallStartOrContribute(0,2,70)); CHECK(CoopRecallStartOrContribute(1,2,50));
    CHECK(c->life==COOP_LIFE_DEAD && !w->recall.confirmMask);
    CHECK(CoopRecallConfirm(0)); CHECK(c->life==COOP_LIFE_DEAD);
    CHECK(CoopRecallConfirm(1)); CHECK(c->life==COOP_LIFE_ALIVE && c->recallCount==1);
    a->region=b->region=c->region=COOP_REGION_MAZE;
    a->role=3; a->dirX=1; a->dirY=0; b->posX=a->posX-.8f; c->posX=a->posX+.35f;
    b->posY=c->posY=a->posY;
    CHECK(CoopTryRoleAbility(0,0)); CHECK(b->wardShieldProtected && !c->wardShieldProtected);
    a->abilityActiveT=0; b->sanity=70; CoopApplyPlayerDamage(1,10,1);
    CHECK(b->sanity==60);
    CoopSimSetupFloor(8,1309); w->sharedBreakerOpen=1; w->doorSealed=1;
    CoopEnterSealedStaging(); CHECK(w->floorPhase==COOP_TRANS_EXPLORE);
    w->doorSealed=0; float x=0,y=0; int found=EnvP5F8ControlPoint(F8_CTRL_POWER,&x,&y);
    CHECK(found); if(found) {
        a->posX=x-.60f;a->posY=y;a->dirX=1;a->dirY=0;
        CoopInputClear(&f); f.buttons=COOP_BTN_INTERACT; CoopSimStepPlayer(0,&f,dt);
        CHECK(Env256F8UsedController()!=F8_CTRL_NONE && w->finalControl==(int)Env256F8UsedController());
        float before=Env256F8Remaining();CoopSimStep(NULL,dt);
        CHECK(before>0 && Env256F8Remaining()<before);
        w->doorSealed=1; CoopEnterSealedStaging(); CHECK(w->floorPhase==COOP_TRANS_MATCH_WON);
    }
    CoopSimStartMatch(COOP_MODE_NORMAL,COOP_TIER_1,3,26381);
    a->role=2;b->role=1;c->role=0;
    a->posX=b->posX=c->posX; a->posY=b->posY=c->posY;
    /* Controlled emitters on actual generated walkable map, one eligible target. */
    for(int h=0;h<MON_HUNTER_MAX;h++) monHunters[h].active=0;
    m->active=1; m->x=a->posX+.2f; m->y=a->posY;
    CoopSimEmitSound(1,COOP_REGION_MAZE,b->posX,b->posY,17,8,.8f,SK_WALK);
    CHECK(CoopTryRoleAbility(0,0));
    CHECK(w->threatMarkedT[0]>2.9f && w->sounds[w->soundCount-1].kind==SK_VOICE);
    a->abilityCd=a->abilityActiveT=0; w->activeLumenDecoys=0;
    CoopInputClear(&f);f.buttons=COOP_BTN_ECHO_OPT_IN;
    CoopSimStepPlayer(1,&f,dt); CHECK(w->echoConsentMask & (1u<<1));
    CHECK(CoopTryRoleAbility(0,0)); CHECK(w->sounds[w->soundCount-1].kind==SK_LURE);
    CHECK(fabsf(w->sounds[w->soundCount-1].x-b->posX)<.01f);
    b->dirX=1;b->dirY=0;
    CHECK(CoopTryRoleAbility(1,0)); CHECK(CoopBarrierPace(0,w->castX[1],w->castY[1])<.7f);
    b->abilityActiveT=0; w->baseBarrierSlow[0]=0;
    CHECK(CoopBarrierPace(0,w->castX[1],w->castY[1])==1);
    m->active=0; a->flashlightOn=0; b->flashlightOn=1; c->flashlightOn=0;
    Monster *light=&lightBeasts[0]; light->x=b->posX+.2f;light->y=b->posY;
    light->active=1;light->state=0;light->hitCooldown=0;light->stun=0;
    b->sanity=a->sanity=90; for(int t=0;t<50;t++)CoopAiDirectorTick(dt);
    CHECK(w->aiDirector.lightTargetPid[0]==1 && b->sanity<90 && a->sanity==90);
    b->hiddenIn=1; CoopAiDirectorTick(dt); CHECK(w->aiDirector.lightTargetPid[0]==-1);
    light->active=0; a->carryGold=105; b->carryGold=999; c->carryGold=5;
    CollectorDebugPlace(a->posX+.2f,a->posY,0,0); CoopAiDirectorTick(dt);
    CHECK(w->aiDirector.scavengerTargetPid==0 && a->carryGold<105 && b->carryGold==999 && c->carryGold==5);
    /* Independent real hatch spaces; game clock, replica/render source &
     * normal/emergency sealing cannot erase an actual cabin threat. */
    CoopSimStartMatch(COOP_MODE_NORMAL,COOP_TIER_1,2,26381);
    CHECK(AirGetDoor(0,&d)); w->sharedBreakerOpen=1;
    a->region=b->region=COOP_REGION_AIRLOCK_EAST;
    a->airX=1.7f;a->airY=2.5f;b->airX=4.f;b->airY=2.5f;b->cabinBoothSlot=0;
    a->sanity=100;
    for(int h=1;h<MON_HUNTER_MAX;h++)monHunters[h].active=0;
    m->active=1;m->x=d.x-.28f*d.nx;m->y=d.y-.28f*d.ny;m->stun=0;
    CoopSimEmitSound(0,COOP_REGION_AIRLOCK_EAST,a->airX,a->airY,92,16,.6f,SK_WALK);
    for(int i=0;i<65;i++)CoopSimTickSoundsAndHunters(dt);
    float fx,fy;
    CHECK((w->hunterCabinMask&1u) && AirFollowerAt(0,&fx,&fy));
    CHECK(w->hunters[0].targetPlayerId==0 && a->sanity<100 && b->sanity==b->sanityMax);
    CoopInputClear(&f);f.buttons=COOP_BTN_SEAL_LONG;
    for(int t=0;t<135;t++)CoopTickStationDoorClosure(0,&f,dt);
    CHECK(!w->doorSealed);
    a->cabinBoothSlot=1;
    for(int t=0;t<450;t++)CoopSimTickSoundsAndHunters(dt);
    CHECK(!w->hunterCabinMask && !AirFollowerAt(0,NULL,NULL));
    m->active=0;a->cabinBoothSlot=b->cabinBoothSlot=-1;
    b->region=COOP_REGION_MAZE;b->life=COOP_LIFE_DOWNED;
    for(int t=0;t<650;t++)CoopTickStationDoorClosure(0,&f,dt);
    CHECK(!w->doorSealed && !w->emergency.alarmActive);
    b->seat=COOP_SEAT_MIA;b->life=COOP_LIFE_DEAD;
    for(int t=0;t<200;t++)CoopTickStationDoorClosure(0,&f,dt);
    CHECK(!w->doorSealed && w->emergency.alarmActive);
    for(int t=0;t<650;t++)CoopTickStationDoorClosure(0,&f,dt);
    CHECK(w->doorSealed);
    CoopSimStartMatch(COOP_MODE_NORMAL,COOP_TIER_4,2,713);
    CHECK(CurrentRunThreatTier()==3);
    CoopSimSetupFloor(3,713);CHECK(CurrentRunThreatTier()==3);
    a->region=b->region=COOP_REGION_MAZE; b->flashlightOn=0;b->sanity=60; a->sanity=60;
    for(int k=0;k<3;k++){
        int it=k==0?0:k==1?2:3; a->items[it]=1;
        CoopInputClear(&f);f.selectedItem=it; f.buttons=COOP_BTN_THROW;
        a->throwCd=0; CoopSimStepPlayer(0,&f,dt);
        f.buttons=0; CoopSimStepPlayer(0,&f,dt);
        CHECK(a->items[it]==0);
    }
    CHECK(w->fields[0].owner==0 && thrown[0].active && w->fields[4].ttl>0 && smokes[0].active && glues[0].active);
    b->posX=w->fields[0].x;b->posY=w->fields[0].y;
    a->flashlightOn=b->flashlightOn=0;
    CHECK(CoopAiSelectLightTarget(0,b->posX,b->posY)==-1 && w->lightFieldPlusOne[0]==1);
    light->active=1;light->x=b->posX;light->y=b->posY;light->stun=0;CoopAiDirectorTick(dt);
    CHECK(light->state==1 && light->tx==w->fields[0].x && b->sanity==60);
    light->active=0;
    float san=b->sanity;CoopFieldsTick(1);
    CHECK(b->sanity>san && b->sanity-san<=FLARE_HEAL_RATE+.001f);
    const CoopField *cloud=&w->fields[4],*glue=&w->fields[7];
    CHECK(CoopFieldBlocksSight(COOP_REGION_MAZE,cloud->x-.2f,cloud->y,cloud->x+.2f,cloud->y));
    CHECK(!CoopFieldBlocksSight(COOP_REGION_AIRLOCK_EAST,cloud->x-.2f,cloud->y,cloud->x+.2f,cloud->y));
    CHECK(CoopFieldPace(COOP_REGION_MAZE,0,glue->x,glue->y)<.7f &&
          CoopFieldPace(COOP_REGION_AIRLOCK_EAST,0,glue->x,glue->y)==1);
    b->flashlightOn=1;CHECK(CoopAiSelectLightTarget(0,cloud->x,cloud->y)==-1 && !w->lightFieldPlusOne[0]);
    CHECK(AirP6EffectAt(0,NULL,NULL,NULL,NULL,NULL)==0);
    a->region=COOP_REGION_AIRLOCK_EAST;a->airX=3;a->airY=2.5f;a->dirX=1;a->dirY=0;
    a->items[2]=1;a->throwCd=0;CoopInputClear(&f);f.selectedItem=2;f.buttons=COOP_BTN_THROW;
    CoopSimStepPlayer(0,&f,dt);f.buttons=0;CoopSimStepPlayer(0,&f,dt);
    CoopFieldsTick(1);CHECK(AirP6EffectAt(5,NULL,&fx,&fy,NULL,NULL) && CoopFieldBlocksSight(COOP_REGION_AIRLOCK_EAST,fx-.1f,fy,fx+.1f,fy));
    CoopFieldsTick(30);CHECK(!thrown[0].active && !smokes[0].active && !glues[0].active && !AirP6EffectAt(5,NULL,NULL,NULL,NULL,NULL));
    CHECK(CoopEndlessFuseCountEffective(1)==2 && CoopEndlessFuseCountEffective(15)==5 && CoopEndlessFuseCountEffective(25)==6);
    CHECK(fabsf(CoopEndlessBatteryMulEffective(10)-1.10f)<.001f && fabsf(CoopEndlessSanityDrainEffective(25)-.83f)<.001f);
    /* Locate a real generated U bend: opposite sides of one closed cell, with
     * an open walkable detour. No synthetic map or monster-position oracle. */
    CoopSimStartMatch(COOP_MODE_NORMAL,COOP_TIER_1,2,26381);
    float sx=0,sy=0,tx=0,ty=0;int elbow=0;
    for(int yy=2;yy<MAP_HEIGHT-3 && !elbow;yy++)for(int xx=2;xx<MAP_WIDTH-3&&!elbow;xx++){
      for(int turn=0;turn<4&&!elbow;turn++){
        int dx=turn&1?0:1,dy=1-dx,side=turn&2?-1:1;
        float x=xx+.5f,y=yy+.5f,ox=dy*side,oy=dx*side;
        if(!worldMap[yy+dy][xx+dx] || Blocked(x,y) || Blocked(x+2*dx,y+2*dy))continue;
        if(AiLaneClear(x,y,x+ox,y+oy) && AiLaneClear(x+ox,y+oy,x+ox+2*dx,y+oy+2*dy) &&
           AiLaneClear(x+ox+2*dx,y+oy+2*dy,x+2*dx,y+2*dy) &&
           !AiLaneClear(x,y,x+2*dx,y+2*dy)){
               sx=x;sy=y;tx=x+2*dx;ty=y+2*dy;elbow=1;
           }
      }
    }
    CHECK(elbow);
    if(elbow){
        a->posX=sx;a->posY=sy;a->dirX=(tx-sx)*.5f;a->dirY=(ty-sy)*.5f;
        a->selectedItem=2;a->items[2]=1;a->throwCd=0;
        CoopInputClear(&f);f.selectedItem=2;f.throwCharge=.20f;f.buttons=COOP_BTN_THROW;
        CoopSimStepPlayer(0,&f,dt);f.buttons=0;CoopSimStepPlayer(0,&f,dt);
        CHECK(w->fields[4].ttl>0 && hypotf(w->fields[4].x-sx,w->fields[4].y-sy)<.51f);
        w->soundCount=0;
        a->region=b->region=COOP_REGION_AIRLOCK_EAST;
        for(int i=0;i<MON_HUNTER_MAX;i++) monHunters[i].active=0;
        m->active=1;m->x=sx;m->y=sy;m->stun=0;m->speed=1.65f;m->pathLen=m->pathIdx=0;m->repath=0;
        CoopSimEmitSound(1,COOP_REGION_MAZE,tx,ty,90,16,14,SK_LURE);
        int clipped=0;
        for(int t=0;t<1200 && hypotf(m->x-tx,m->y-ty)>.30f;t++){
            float px=m->x,py=m->y;CoopSimTickSoundsAndHunters(dt);
            if(Blocked(m->x,m->y)|| !AiLaneClear(px,py,m->x,m->y)){clipped=1;break;}
        }
        CHECK(!clipped && hypotf(m->x-tx,m->y-ty)<=.30f && m->walkPhase>0);
        CHECK(w->hunters[0].targetIsDecoy && w->hunters[0].targetPlayerId==-1);
    }
    /* Two seats in a four-capacity lobby are a duo. A dropped chase invalidates
     * warning/consent and the running rescue grace, even with no held input. */
    CoopSimStartMatch(COOP_MODE_NORMAL,COOP_TIER_1,2,713);
    w->roster.maxPlayers=4; a->region=COOP_REGION_AIRLOCK_EAST;a->airX=3;a->airY=2.5f;
    b->region=COOP_REGION_MAZE; b->posX=b->posY=2.5f;
    m->active=1; w->hunters[0].chasing=1;
    CoopInputClear(&f);f.buttons=COOP_BTN_SEAL_LONG;
    w->sharedBreakerOpen=0;
    CoopTickStationDoorClosure(0,&f,dt);
    CHECK(!w->emergency.alarmActive && !w->doorSealed);
    w->sharedBreakerOpen=1;
    for(int t=0;t<650;t++)CoopTickStationDoorClosure(0,&f,dt);
    CHECK(w->emergency.alarmActive && !w->doorSealed);
    m->active=0;w->aiDirector.activeChasers=0;CoopTickEmergencyTimers(dt);
    CHECK(!w->emergency.alarmActive && w->doorEmergencyHoldT==0);
    m->active=1;w->hunters[0].chasing=1;CoopTickStationDoorClosure(0,&f,dt);
    CoopInputFrame vote;CoopInputClear(&vote);vote.buttons=COOP_BTN_EMERG_AGREE;
    CoopTickStationDoorClosure(1,&vote,dt);
    for(int t=0;t<650;t++) CoopTickStationDoorClosure(0,&f,dt);
    CHECK(w->doorSealed && b->life==COOP_LIFE_DEAD && b->seat==COOP_SEAT_CONNECTED);
    /* From the maze, only the open aperture/illumination is observable: a
     * shut hatch, away-facing torch, side wall or cabin smoke blocks it. */
    CoopSimStartMatch(COOP_MODE_NORMAL,COOP_TIER_1,2,26381);CHECK(AirGetDoor(0,&d));
    float mx=d.x-.55f*d.nx,my=d.y-.55f*d.ny;
    a->region=b->region=COOP_REGION_AIRLOCK_EAST;
    a->airX=2.f;a->airY=2.5f;a->dirX=-1;a->dirY=0;a->flashlightOn=1;b->flashlightOn=0;
    w->sharedBreakerOpen=1;w->doorOpen=1;w->doorSealed=0;
    CHECK(CoopAiSelectLightTarget(0,mx,my)==0);
    a->dirX=1;CHECK(CoopAiSelectLightTarget(0,mx,my)==-1);
    a->dirX=-1;w->doorTempLockT=8;CHECK(CoopAiSelectLightTarget(0,mx,my)==-1);
    w->doorTempLockT=0;w->doorSealed=1;CHECK(CoopAiSelectLightTarget(0,mx,my)==-1);
    w->doorSealed=0;a->airY=4.45f;CHECK(CoopAiSelectLightTarget(0,mx,my)==-1);
    a->airY=2.5f;a->sanity=92;light->active=1;light->x=mx;light->y=my;light->stun=0;light->hitCooldown=0;
    for(int t=0;t<100;t++)CoopAiDirectorTick(dt);
    CHECK(a->sanity==92 && light->state==1 && hypotf(light->tx-(d.x-.28f*d.nx),light->ty-(d.y-.28f*d.ny))<.1f);
    a->flashlightOn=0;CHECK(CoopFieldLand(0,0,COOP_REGION_AIRLOCK_EAST,1.8f,2.5f));
    CHECK(CoopAiSelectLightTarget(0,mx,my)==-1 && w->lightFieldPlusOne[0]==1);
    CHECK(CoopFieldLand(1,2,COOP_REGION_AIRLOCK_EAST,1.6f,2.5f));CoopFieldsTick(1);
    CHECK(CoopAiSelectLightTarget(0,mx,my)==-1 && w->lightFieldPlusOne[0]==0);
    CoopSimStartMatch(COOP_MODE_NORMAL,COOP_TIER_1,2,26381);
    a->role=1;a->battery=130;b->battery=40;
    a->region=b->region=COOP_REGION_AIRLOCK_EAST;a->airX=b->airX=3;a->airY=b->airY=2.5f;
    keys['G']=physical['G']=1;physical[VK_MENU]=1;CoopInputSampleDesktop(&f,20,dt);
    CHECK((f.buttons & (COOP_BTN_EMERG_AGREE|COOP_BTN_ABILITY|COOP_BTN_ALT_ABILITY))==
           (COOP_BTN_EMERG_AGREE|COOP_BTN_ABILITY|COOP_BTN_ALT_ABILITY));
    CoopSimStepPlayer(0,&f,dt);CHECK(a->abilityCd>37 && b->battery==65 && a->battery==100 && w->echoConsentMask==0);
    keys['G']=physical['G']=0;physical[VK_MENU]=0; CoopInputSampleDesktop(&f,21,dt);CoopSimStepPlayer(0,&f,dt);
    physical[VK_MENU]=physical['Y']=1;CoopInputSampleDesktop(&f,22,dt);CoopSimStepPlayer(0,&f,dt);
    CHECK((w->echoConsentMask&1) && a->battery==100 && !(f.buttons & (COOP_BTN_ABILITY|COOP_BTN_EMERG_AGREE)));
    physical[VK_MENU]=physical['Y']=0;CoopInputSampleDesktop(&f,23,dt);CoopSimStepPlayer(0,&f,dt);
    a->region=COOP_REGION_MAZE;a->abilityCd=0;a->flashlightOn=0;w->emergency.alarmActive=1;
    keys['G']=physical['G']=1;CoopInputSampleDesktop(&f,24,dt);CoopSimStepPlayer(0,&f,dt);
    CHECK(w->emergency.outsideConsent && a->abilityCd==0 && a->battery==100);
    keys['G']=physical['G']=0;
    /* Real input-to-authority: default V is both revive and wrench. */
    CoopSimStartMatch(COOP_MODE_NORMAL,COOP_TIER_1,2,26381);
    a->region=b->region=COOP_REGION_AIRLOCK_EAST;
    a->airX=2.4f;b->airX=2.75f;a->airY=b->airY=2.5f;a->dirX=1;a->dirY=0;
    a->reviveProtectT=3;a->hiddenIn=b->hiddenIn=-1;b->life=COOP_LIFE_DOWNED;b->bleedoutTimer=45;
    keys['V']=physical['V']=1;CoopInputSampleDesktop(&f,30,dt);
    CHECK((f.buttons&(COOP_BTN_WRENCH|COOP_BTN_REVIVE))==(COOP_BTN_WRENCH|COOP_BTN_REVIVE));
    for(int n=0;n<40;n++)CoopSimStepPlayer(0,&f,dt);
    CHECK(b->reviveProgress>.06f && a->revivingTargetPid==1 && a->wrenchCd==0 && a->wrenchFxT==0 && a->reviveProtectT>2);
    keys['V']=physical['V']=0;CoopInputSampleDesktop(&f,31,dt);CoopSimStepPlayer(0,&f,dt);
    CHECK(b->reviveProgress==0 && a->wrenchCd==0 && a->wrenchFxT==0 && w->wrench[0].charge==0);
    b->life=COOP_LIFE_ALIVE;b->sanity=90;
    w->hunterCabinMask=1;w->hunterWindupPid[0]=-1;
    m->active=1;m->x=3.0f;m->y=2.5f;m->stun=0;a->stamina=80;
    keys['V']=physical['V']=1;CoopInputSampleDesktop(&f,32,dt);CoopSimStepPlayer(0,&f,dt);
    CHECK(a->wrenchFxT==0 && m->stun==0);
    keys['V']=physical['V']=0;CoopInputSampleDesktop(&f,33,dt);CoopSimStepPlayer(0,&f,dt);
    CHECK(a->wrenchCd==6 && fabsf(a->wrenchFxT-.266f)<.001f && a->reviveProtectT==0 && m->stun==0);
    for(int n=0;n<8;n++)CoopSimStepPlayer(0,&f,dt);
    CHECK(m->x>3.8f && m->stun>.99f && b->sanity==90 && w->wrench[0].pending==0);
    CHECK(a->wrenchFxT>0 && a->wrenchFxT<.23f);
    f.buttons=COOP_BTN_WRENCH;CoopSimStepPlayer(0,&f,dt);f.buttons=0;CoopSimStepPlayer(0,&f,dt);
    CHECK(a->wrenchCd<6 && w->wrench[0].charge==0 && w->wrench[0].pending==0);
    a->wrenchCd=0;a->stamina=100;m->x=3.f;m->stun=0;
    f.buttons=COOP_BTN_WRENCH;for(int n=0;n<57;n++)CoopSimStepPlayer(0,&f,dt);
    a->stamina=98;a->staminaIdle=0;f.buttons=0;CoopSimStepPlayer(0,&f,dt);
    CHECK(a->wrenchCd==8 && fabsf(a->stamina-86)<.05f && m->stun==0);
    for(int n=0;n<9;n++)CoopSimStepPlayer(0,&f,dt);
    CHECK(m->x>4.5f && m->stun>1.9f);
    a->wrenchCd=0;a->stamina=85;a->staminaIdle=0;m->x=3.f;m->stun=0;w->hunterWindupPid[0]=0;w->hunterWindup[0]=.1f;
    f.buttons=COOP_BTN_WRENCH;CoopSimStepPlayer(0,&f,dt);f.buttons=0;CoopSimStepPlayer(0,&f,dt);
    CHECK(a->wrenchCd==5 && a->stamina==85 && m->stun>2.4f && w->hunterWindupPid[0]<0);
    a->wrenchCd=0;a->dirX=-1;m->x=3.f;m->stun=0;
    f.buttons=COOP_BTN_WRENCH;CoopSimStepPlayer(0,&f,dt);f.buttons=0;
    for(int n=0;n<12;n++)CoopSimStepPlayer(0,&f,dt);
    CHECK(a->wrenchCd>5.5f && m->stun==0 && m->x==3.f);
    a->wrenchCd=0;a->dirX=1;w->hunterCabinMask=0;f.buttons=COOP_BTN_WRENCH;CoopSimStepPlayer(0,&f,dt);f.buttons=0;
    for(int n=0;n<12;n++)CoopSimStepPlayer(0,&f,dt);
    CHECK(m->stun==0 && m->x==3.f);
    a->wrenchCd=0;f.buttons=COOP_BTN_WRENCH;CoopSimStepPlayer(0,&f,dt);f.focusLost=1;CoopSimStepPlayer(0,&f,dt);
    CHECK(a->wrenchCd==0 && w->wrench[0].charge==0);f.focusLost=0;
    /* Stolen money is not credited until a physical bag is recovered with E. */
    a->region=COOP_REGION_MAZE;a->carryGold=0;
    CHECK(CoopDropStolenAt(a->posX,a->posY,24));
    CHECK(CoopTryWorldInteract(0,1) && a->carryGold==24);
    CoopTryWorldInteract(0,1);CHECK(a->carryGold==24);
    /* Production contacts, controlled positions on an actual generated corridor. */
    CoopSimStartMatch(COOP_MODE_NORMAL,COOP_TIER_1,2,26381);CoopInputClear(&f);
    int cx=-1,cy=-1;
    for(int y=2;y<MAP_HEIGHT-2 && cx<0;y++)for(int x=2;x<MAP_WIDTH-4;x++){
        if(!Blocked(x+.5f,y+.5f)&&!Blocked(x+1.5f,y+.5f)&&!Blocked(x+2.5f,y+.5f)&&
           AiLaneClear(x+.5f,y+.5f,x+2.5f,y+.5f)){cx=x;cy=y;break;}
    }
    CHECK(cx>=0);
    a->posX=cx+.5f;a->posY=cy+.5f;a->dirX=1;a->dirY=0;a->hiddenIn=-1;
    b->posX=a->posX+.35f;b->posY=a->posY;b->region=a->region;
    for(int n=0;n<MON_HUNTER_MAX;n++)monHunters[n].active=0;
    for(int n=0;n<LIGHTBEAST_MAX;n++)lightBeasts[n].active=0;
    CoopSpecialActor *guard=&w->special.actor[COOP_SPECIAL_WARDEN],*sp=&w->special.actor[COOP_SPECIAL_SPIDER],*sc=&w->special.actor[COOP_SPECIAL_SCAV];
    *guard=(CoopSpecialActor){.active=1,.phase=4,.x=a->posX+.42f,.y=a->posY,.timer=17};
    *sp=(CoopSpecialActor){.active=1,.phase=1,.x=a->posX+.45f,.y=a->posY,.target=1,.timer=.7f};
    *sc=(CoopSpecialActor){.active=1,.phase=1,.x=a->posX+.48f,.y=a->posY,.target=1,.timer=.7f};
    w->special.webRemain[1]=3;light->active=1;light->x=a->posX+.5f;light->y=a->posY;light->stun=0;
    CollectorDebugPlace(a->posX+.52f,a->posY,55,0);
    a->carryGold=0;f.buttons=COOP_BTN_WRENCH;CoopSimStepPlayer(0,&f,dt);f.buttons=0;
    for(int n=0;n<10;n++)CoopSimStepPlayer(0,&f,dt);
    CHECK(w->special.webRemain[1]==0 && sp->active && sp->staggerT>0 && sc->staggerT>0);
    CHECK(guard->staggerT==0&&guard->timer==17&&guard->phase==4);
    CHECK(light->stun>.9f && CollectorBounty()==0 && a->carryGold==0);
    int bag=-1;for(int n=0;n<COOP_BAG_SLOTS;n++)if(w->bags[n].active && w->bags[n].stolenGold==55)bag=n;
    CHECK(bag>=0);
    if(bag>=0){a->posX=w->bags[bag].x;a->posY=w->bags[bag].y;f.buttons=COOP_BTN_INTERACT;CoopSimStepPlayer(0,&f,dt);CHECK(a->carryGold==55);}
    a->wrenchCd=0;a->posX=cx+.5f;a->posY=cy+.5f;sp->x=a->posX+.45f;sp->y=a->posY;
    f.buttons=COOP_BTN_WRENCH;for(int n=0;n<56;n++)CoopSimStepPlayer(0,&f,dt);f.buttons=0;
    for(int n=0;n<10;n++)CoopSimStepPlayer(0,&f,dt);
    CHECK(!sp->active && guard->phase==4);
    CoopC1ScenarioReport report={0};
    CHECK(CoopSimRunC1BaselineScenario(&report) && report.doorSealedCleanly);
    printf("COOP_WORLD_SLICE %d/%d\n",total-fail,total);
    return fail?1:0;
}
