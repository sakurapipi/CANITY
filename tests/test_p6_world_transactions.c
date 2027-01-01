/* Production entry plus controlled state injection after a real generation.
   No user save paths. Wrappers inject faults, never replace normal validator
   logic or the gate/event commit code. */
#include "common.h"
#include "loop_api.h"
#include "loop_private.h"
#include "state.h"
#include "world_api.h"
#include "player_api.h"
#include "present_api.h"
#include "entity.h"
#include "save.h"
#include "audio.h"
#include "config_256.h"
#include "airlock.h"
#include "vertical258.h"
#include "environment_256.h"
#include "environment_facility_p1.h"
#include "room_theme.h"
#include "map_rooms.h"
#include "hatch.h"
#include "warden.h"
#include "spider.h"
#include "mimic.h"
#include "neutral.h"
#include "monster_evolution.h"
#include "map_validator.h"
#include "collapse.h"
#include "event_runtime.h"
#include "events.h"
#include "field_p4.h"
#include "lang.h"
#include <stdio.h>
#include <stdlib.h>
extern void SpiderDebugPlace(float,float);
extern void CollectorDebugPlace(float,float,int,float);
extern void ScavengerForcePlace(float,float);
static int checks,bad,fault,generated,validation,blocked;
#define C(expr) do{++checks;if(!(expr)){++bad;fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#expr);}}while(0)
int __wrap_PlatFocused(void){return 1;}
void __real_GenerateLevel(void);
void __real_MapValidate(MapCheck *);
int __real_Blocked(float,float);
void __real_AirResumeLayout(int);
void __wrap_GenerateLevel(void){
    __real_GenerateLevel();if(!fault)return;
    generated=1;
    if(fault==1)worldMap[1][1]=1;
    if(fault==3)monHunters[0]=(Monster){.active=1,.x=-1,.y=0};
}
void __wrap_MapValidate(MapCheck *out){
    __real_MapValidate(out);
    if(!generated)return;
    validation++;
    if(fault==2)out->ok=0;
    if(fault==4 && out->ok)blocked=1;
}
int __wrap_Blocked(float x,float y){return blocked?1:__real_Blocked(x,y);}
void __wrap_AirResumeLayout(int n){blocked=0;__real_AirResumeLayout(n);}
static int breaths;
static float cueX,cueY;
void __real_AudioPlayWorld(int,float,float,float,float,int);
void __wrap_AudioPlayWorld(int id,float x,float y,float vol,float radius,int pri){
    if(id==SFX_BREATH){breaths++;cueX=x;cueY=y;}
    __real_AudioPlayWorld(id,x,y,vol,radius,pri);
}
static void cleared(void){
    memset(monHunters,0,sizeof monHunters);memset(lightBeasts,0,sizeof lightBeasts);
    memset(mimics,0,sizeof mimics);mimicCount=0;parasite.active=0;
    SpiderReset();CollectorReset();ScavengerReset();WardenReset();NeutralReset();
}
static void actor(int id,float x,float y){
    switch(id){
    case 0:case 1:case 2:monHunters[id]=(Monster){.active=1,.x=x,.y=y};break;
    case 3:case 4:lightBeasts[id-3]=(Monster){.active=1,.x=x,.y=y};break;
    case 5:SpiderDebugPlace(x,y);break;
    case 6:CollectorDebugPlace(x,y,7,3);break;
    case 7:ScavengerForcePlace(x,y);break;
    case 8:{WardenSnapshot w={.active=1,.state=0,.x=x,.y=y,.tx=x,.ty=y};C(WardenRestore(&w));break;}
    case 9:mimicCount=1;mimics[0]=(Mimic){.state=MIM_ANGRY,.x=x,.y=y,.timer=3};break;
    case 10:NeutralDebugPlace(x,y);break;
    }
}
static void floorAt(int f,int seed){
    currentLevel=f;breakerOpen=0;air.span=(f==1||f==2||f==5)?28:36;
    Config256SetSeedOverride(1,seed);GenerateLevel();cleared();hiddenIn=-1;air.phase=0;
}
static void gate(void){
    floorAt(5,315000);const EnvSpatialGate *g=Env256SpatialGateState();
    C(g->active && hatchCount==1);if(!g->active || hatchCount!=1)return;
    for(int side=0;side<2;side++){
        int slot=-1;for(int i=0;i<roomPropCount;i++)
            if(roomProps[i].active&&roomProps[i].kind==ROOMPROP_CONTROL_FIRST+HATCH_BRICK*2+side)slot=i;
        C(slot>=0);
        if(slot>=0){RoomProp *p=roomProps+slot;posX=p->x;posY=p->y;C(RoomThemeInteractFixture(slot));}
    }
    C((roomTheme.prepared&3u)==3u);
    char reason[160];
    for(int direction=0;direction<2;direction++){
        float ax=direction?g->bx:g->ax,ay=direction?g->by:g->ay;
        float bx=direction?g->ax:g->bx,by=direction?g->ay:g->by;
        for(int id=0;id<11;id++){
            posX=ax;posY=ay;stamina=80;
            int left=g->usesLeft,unlocked=g->unlocked;
            cleared();actor(id,bx,by);
            C(!EnvP5GateReady(posX,posY,reason,sizeof reason));
            C(!Env256SpatialGateTrigger(posX,posY,reason,sizeof reason));
            C(g->usesLeft==left&&g->cooldown==0&&g->unlocked==unlocked&&stamina==80);
            cleared();
            C(Env256SpatialGateTrigger(posX,posY,reason,sizeof reason));
            actor(id,bx,by);Env256Tick(1.21f);
            C(g->usesLeft==left&&g->cooldown==0&&g->unlocked==unlocked&&stamina==80&&Dist2(posX,posY,ax,ay)<.001f);
        }
        cleared();stamina=80;C(Env256SpatialGateTrigger(posX,posY,reason,sizeof reason));
        Env256Tick(1.21f);C(g->usesLeft==1-direction&&Dist2(posX,posY,bx,by)<.001f&&g->cooldown>=11.9f);
        C(stamina==(direction?80:55));Env256Tick(12.1f);
    }
}
static void whisper(void){
    floorAt(3,313021);unsigned char w[EVENT_WIRE_BYTES]={0};
    float x1=0,y1=0,x2=0,y2=0;int got=0;
    for(unsigned s=1;s<300&&!got;s++){
        uint32_t words[14]={1,3,EV_WHISPER+1,0,s,42,ACTIVATED,7100,0,0,0,0,0,0};
        for(int i=0;i<14;i++)for(int j=0;j<4;j++)w[4*i+j]=(unsigned char)(words[i]>>(8*j));
        C(EventWireRestore(w,sizeof w,3));EventPlaceFloor();
        C(EventResidue(0,&x1,&y1)&&EventResidue(1,&x2,&y2));
        got=VHDeck((int)x1,(int)y1)!=VHDeck((int)x2,(int)y2)&&!Blocked(x1,y1)&&!Blocked(x2,y2);
    }
    C(got);if(!got)return;
    const float nearby=FieldP4Resolved()?1.25f:1.40f,base=1.f;
    posX=x2;posY=y2;dirX=1;dirY=0;breaths=0;
    C(fabsf(EventSanityScale()-nearby)<.01f&&EventPhaseLine()!=NULL);
    EventTick(.01f);C(breaths==1&&Dist2(cueX,cueY,x2,y2)<.001f);
    for(int k=0;k<5;k++)EventTick(.01f);
    C(breaths==1);posX=x1;posY=y1;C(EventPhaseLine()!=NULL&&fabsf(EventSanityScale()-nearby)<.01f);
    int unseen=0;
    for(int y=1;y<35&&!unseen;y++)for(int x=1;x<35;x++)if(!Blocked(x+.5f,y+.5f)&&
      (!HasLOS(x+.5f,y+.5f,x1,y1)||VHDeck(x,y)!=VHDeck((int)x1,(int)y1))&&
      (!HasLOS(x+.5f,y+.5f,x2,y2)||VHDeck(x,y)!=VHDeck((int)x2,(int)y2))){
        posX=x+.5f;posY=y+.5f;unseen=1;break;
      }
    C(unseen&&EventPhaseLine()==NULL&&fabsf(EventSanityScale()-base)<.01f);
}
static int unchanged(float a,float b){return fabsf(a-b)<.00001f;}
static void collapse(void){
    for(int f=1;f<=4;f++){
        floorAt(4,314000+f*17);
        float sx=posX,sy=posY;int n=0;
        for(int y=1;y<35&&n<10;y++)for(int x=1;x<35&&n<10;x++)if(!Blocked(x+.5f,y+.5f)&&Dist2(sx,sy,x+.5f,y+.5f)>4)actor(n++,x+.5f,y+.5f);
        C(n==10);evolution.actors[EVO_SPIDER].phase=2;evolution.actors[EVO_SPIDER].timer=.37f;
        Monster h[MON_HUNTER_MAX],l[LIGHTBEAST_MAX];Mimic m[MIM_MAX];EvolutionState e=evolution;
        memcpy(h,monHunters,sizeof h);memcpy(l,lightBeasts,sizeof l);memcpy(m,mimics,sizeof m);
        float spX=SpiderX(),spY=SpiderY(),coX=CollectorX(),coY=CollectorY(),scX=ScavengerX(),scY=ScavengerY();
        WardenSnapshot before={0},after={0};WardenCapture(&before);
        int map[MAP_HEIGHT][MAP_WIDTH];memcpy(map,worldMap,sizeof map);
        int level=collapsedLevel;fault=f;generated=validation=blocked=0;
        float clock=EventElapsed();
        CollapseBegin();CollapseTick(.85f);
        C(generated&&validation>0);
        C(level==collapsedLevel&&memcmp(map,worldMap,sizeof map)==0);
        C(!memcmp(h,monHunters,sizeof h)&&!memcmp(l,lightBeasts,sizeof l)&&!memcmp(m,mimics,sizeof m));
        C(!memcmp(&e,&evolution,sizeof e)&&unchanged(clock,EventElapsed()));
        C(SpiderActive()&&SpiderX()==spX&&SpiderY()==spY);
        C(CollectorActive()&&CollectorX()==coX&&CollectorY()==coY&&CollectorBounty()==7);
        C(ScavengerActive()&&ScavengerX()==scX&&ScavengerY()==scY);WardenCapture(&after);
        C(before.active==after.active&&before.state==after.state&&before.x==after.x&&before.y==after.y&&before.tx==after.tx&&before.ty==after.ty);
        C(!Blocked(posX,posY));
        fault=generated=validation=blocked=0;CollapseTick(1.2f);
    }
}
static int validAfter(float x,float y){
    return !Blocked(x,y)&&(!VHCompactLayout()||!AirReserved((int)x,(int)y));
}
static void acceptedCollapse(void){
    int accepted=0;
    for(int seed=314200;seed<=314300&&!accepted;seed+=17){
        floorAt(4,seed);
        CollapseBegin();CollapseTick(.85f);accepted=collapsedLevel;
        if(accepted){
            MapCheck ck={0};MapValidate(&ck);C(ck.ok&&!Blocked(posX,posY));
            for(int i=0;i<MON_HUNTER_MAX;i++)if(monHunters[i].active)C(validAfter(monHunters[i].x,monHunters[i].y));
            for(int i=0;i<LIGHTBEAST_MAX;i++)if(lightBeasts[i].active)C(validAfter(lightBeasts[i].x,lightBeasts[i].y));
            if(SpiderActive())C(validAfter(SpiderX(),SpiderY()));
            if(CollectorActive())C(validAfter(CollectorX(),CollectorY()));
            if(WardenActive())C(validAfter(WardenX(),WardenY()));
            if(ScavengerActive())C(validAfter(ScavengerX(),ScavengerY()));
            for(int i=0;i<NeutralCount();i++)C(validAfter(NeutralX(i),NeutralY(i)));
        }
        CollapseTick(1.2f);
    }
    C(accepted);
}
int main(void){
    if(!getenv("CANITY_DATA_DIR"))return 2;
    LoadSettings();CanitySetRuleVersion(CANITY_RULES_256_RC1);ResetRunModeFlags();currentState=STATE_MAIN_MENU;runInProgress=0;
    LoopQueueStart(START_NORMAL,0);StartGame();if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    C(currentState==STATE_PLAYING&&runInProgress);g_lang=LANG_EN;
    gate();whisper();collapse();acceptedCollapse();printf("P6 gate/whisper/collapse transaction: %d checks %d failures\n",checks,bad);
    return !!bad;
}
