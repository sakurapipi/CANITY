/* Native actual-event dossier contract, linked against the real game objects.
 * logic: isolated observation/tool/AI/lighting routes, no profile mutation outside test.
 * write + read: separate processes, same freshly isolated profile; real save/continue.
 * future-file: after read, mutate only that isolated copy and verify read-only rejection.
 * legacy-write + legacy-read: separate, empty directory; never invent old observations.
 * No foreground window or audio device. Requires explicit CANITY_QA_DOSSIER=1,
 * CANITY_DATA_DIR and CANITY_DATA_DIR_AUTO=0. The runner owns those directories. */
#include "game.h"
#include "common.h"
#include "config_256.h"
#include "system_256.h"
#include "dossier_wire.h"
#include "bestiary.h"
#include "save.h"
#include "save_status.h"
#include "save_format.h"
#include "entity.h"
#include "state.h"
#include "player_api.h"
#include "world_api.h"
#include "loop_api.h"
#include "monster_evolution.h"
#include "predatory_256.h"
#include "threat_tier.h"
#include "protocol.h"
#include "suspicion.h"
#include "sound_event.h"
#include "sound_propagation.h"
#include "environment_256.h"
#include "item_effects.h"
#include "tactical_tools.h"
#include "control_effect.h"
#include "spider.h"
#include "mimic.h"
#include "warden.h"
#include "map_rooms.h"
#include "event_runtime.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks, failures;
#define CHECK(c,msg) do { ++checks;if(!(c)){++failures;fprintf(stderr,"FAIL %d: %s\n",__LINE__,msg);} } while(0)
static const float dt=1.0f/120.0f;
static int ProfileGuard(void) {
    const char *dir=getenv("CANITY_DATA_DIR"),*ok=getenv("CANITY_QA_DOSSIER"),*aut=getenv("CANITY_DATA_DIR_AUTO");
    return !g_hwnd && dir && *dir && ok && !strcmp(ok,"1") && aut && !strcmp(aut,"0");
}
static int ExistingPrimary(void) {
    char file[MAX_PATH];SavePathForSlot(0,0,file,sizeof file);
    FILE *fp=fopen(file,"rb");if(fp){fclose(fp);return 1;}return 0;
}
static void Face(float x,float y) {
    float dx=x-posX,dy=y-posY,d=hypotf(dx,dy);
    dirX=dx/d;dirY=dy/d;planeX=-dirY*.66f;planeY=dirX*.66f;
}
static void Flat(int tier,int modern) {
    Sys256ResetAll();ResetRunModeFlags();
    CanitySetRuleVersion(modern?CANITY_RULES_256_RC1:CANITY_RULES_LEGACY);
    g_c256.mapGenVersion=modern?CANITY_MAPGEN_256_DENSE:0;
    trainingMode=0;protocolRun.story=0;protocolProfile.endings=0;
    memset(monHunters,0,sizeof monHunters);
    memset(lightBeasts,0,sizeof lightBeasts);
    memset(thrown,0,sizeof thrown);memset(smokes,0,sizeof smokes);
    memset(glues,0,sizeof glues);roomPropCount=0;containerCount=0;hideSpotCount=0;
    WardenReset();SpiderReset();ScavengerReset();CollectorReset();MimicReset();
    Env256ResetRun();EvolutionResetFloor();ControlReset();TacticalResetFloor();
    SuspicionReset();SoundPropReset();SoundEventResetStats();
    for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++)
        worldMap[y][x]=(x==0||y==0||x==MAP_WIDTH-1||y==MAP_HEIGHT-1);
    currentLevel=6;currentState=STATE_PLAYING;ThreatTierRestore(6,tier,tier*4.0f);
    posX=12.5f;posY=12.5f;dirX=1;dirY=0;planeX=0;planeY=.66f;
    exitX=25.5f;exitY=25.5f;breakerOpen=0;hiddenIn=-1;playerInSafe=0;
    battery=100;flashlightOn=1;sanity=100;stamina=100;monsterMuted=1;levelEvent=-1;
    modNoiseMul=1;modSpeedMul=1;
}
static Monster *PlaceHunter(float x,float y) {
    Monster *m=&monHunters[0];memset(m,0,sizeof *m);
    m->active=1;m->x=m->prevX=x;m->y=m->prevY=y;
    m->tx=x;m->ty=y;m->state=0;m->suspTarget=-1;
    m->wanderTimer=m->growlTimer=60;
    return m;
}
static void ObserveTicks(int n) {
    for(int i=0;i<n;i++)EvolutionTick(dt);
}
static int DossierEqual(const SysMonsterDossier *a,const SysMonsterDossier *b) {
    return a->seenTierMask==b->seenTierMask && a->effectiveEncounters==b->effectiveEncounters &&
        a->escapes==b->escapes && a->counterMask==b->counterMask;
}
/* actual game-event side: the visible actor, not merely a generated slot */
static void Observation(void) {
    Flat(2,1);
    Monster *m=PlaceHunter(14.5f,12.5f);
    worldMap[12][13]=1;ObserveTicks(30);
    CHECK(!Sys256DossierRecorded(BST_ID_HUNTER),"wall obscures unused spawned actor from archive");
    worldMap[12][13]=0;Face(m->x,m->y);ObserveTicks(1);
    CHECK(Sys256DossierStage(BST_ID_HUNTER)==1 && Sys256DossierTierSeen(BST_ID_HUNTER,2),
          "first actual visible Tier III appearance recorded");
    CHECK(Sys256DossierGet(BST_ID_HUNTER)->seenTierMask==4u,"no fabricated other tiers");
    m->state=1;m->tx=posX;m->ty=posY;
    ObserveTicks(180);
    CHECK(Sys256DossierGet(BST_ID_HUNTER)->effectiveEncounters==1,"continuous chase does not farm repeated frames");
    /* Isolated evidence transition; no claim of complete movement or economy
       escape proof. The paid RunEconomy path is covered separately. */
    m->state=0;m->tx=m->x;m->ty=m->y;
    Pred256SetAction(EVO_HUNTER,PRED_ACT_PATROL,1);
    posX=5.5f;posY=5.5f;dirX=-1;dirY=0;ObserveTicks(760);
    CHECK(Sys256DossierGet(BST_ID_HUNTER)->escapes==1 &&
          Sys256DossierStage(BST_ID_HUNTER)==2,"actual separation observer closes one pursuit");
    ObserveTicks(760);
    CHECK(Sys256DossierGet(BST_ID_HUNTER)->escapes==1,"quiet duration cannot repeat escape");
    SysMonsterDossier snapshot=*Sys256DossierGet(BST_ID_HUNTER);
    trainingMode=1;posX=12.5f;posY=12.5f;Face(m->x,m->y);ObserveTicks(50);
    CHECK(DossierEqual(&snapshot,Sys256DossierGet(BST_ID_HUNTER)),"training observation cannot alter official profile");
    trainingMode=0;protocolRun.story=1;protocolProfile.endings=PROTOCOL_STORY_COMPLETE;
    ObserveTicks(50);
    CHECK(DossierEqual(&snapshot,Sys256DossierGet(BST_ID_HUNTER)),"completed story replay cannot alter official profile");
}
static void Counters(void) {
    Flat(2,1);
    Monster *l=&lightBeasts[0];
    l->active=1;l->x=14.5f;l->y=12.5f;l->state=1;l->tx=posX;l->ty=posY;ObserveTicks(2);
    unsigned initial=Sys256DossierGet(BST_ID_LIGHT)->counterMask;
    TacticalImpact(TOOL_SHOT_FIRST+TOOL_PRISM,20.5f,20.5f);
    CHECK(Sys256DossierGet(BST_ID_LIGHT)->counterMask==initial,"prism miss cannot claim matched counter");
    TacticalImpact(TOOL_SHOT_FIRST+TOOL_PRISM,l->x,l->y);
    CHECK((evolution.actors[EVO_LIGHT].flags&8u) &&
          (Sys256DossierGet(BST_ID_LIGHT)->counterMask&(1u<<BST_COUNTER_PRISM)),
          "actual successful prism blindness writes precisely prism bit");
    CHECK(!(Sys256DossierGet(BST_ID_LIGHT)->counterMask&(1u<<BST_COUNTER_PULSE)),
          "a prism is not a jammer counter");
    CHECK(Pred256PlaceWebPatch(15.5f,15.5f,.75f,20,0),"real spider web patch exists");
    int before=Pred256WebPatchCount();
    TacticalImpact(TOOL_SHOT_FIRST+TOOL_SOLVENT,15.5f,15.5f);
    CHECK(Pred256WebPatchCount()<before &&
          (Sys256DossierGet(BST_ID_SPIDER)->counterMask&(1u<<BST_COUNTER_SOLVENT)),
          "actual solvent removes web and unlocks matched method");
}
static int CueAt(int tier,int modern) {
    Flat(tier,modern);Monster *m=PlaceHunter(8.5f,8.5f);
    posX=20.5f;posY=20.5f;
    int accepted=0;
    for(int i=0;i<3;i++){
        SoundEventTick();
        MakeActionNoise(9.5f,8.5f,10.0f,modern?NOISE_LURE:NOISE_WORLD);
        int idx=SuspicionFreshAudibleForHunter(0,m->x,m->y,22,14,
                         evolution.actors[0].event,-1,0,0);
        if(idx<0)break;
        CHECK(susp[idx].source==(modern?SUSP_THROW:SUSP_SEARCH),"actual noise emission has correct source category");
        EvolutionHunterHeard(0,idx);
        accepted++;
    }
    return accepted;
}
static void Hearing(void) {
    CHECK(CueAt(2,1)==2,"III modern repeated actual lure loses authority before third retarget");
    CHECK(CueAt(1,1)==3,"II modern does not prematurely apply III lure decay");
    CHECK(CueAt(2,0)==3,"legacy actual stone/world cue keeps old selection semantics");
    Flat(3,1);Monster *h=PlaceHunter(8.5f,8.5f);posX=11.5f;posY=8.5f;
    for(int y=1;y<MAP_HEIGHT-1;y++)worldMap[y][10]=1;
    MakeFootstepNoise(posX,posY,20);
    for(int i=0;i<30;i++){SuspicionTick(dt);EvolutionTick(dt);UpdateMonster(dt);}
    CHECK(h->state==0 && !h->sightHold,"blind hunter cannot read isolated player coordinates or disconnected sound");
}
static void Eclipse(void) {
    Flat(3,1);
    Monster *l=&lightBeasts[0];l->active=1;l->x=16.5f;l->y=12.5f;
    l->tx=l->x;l->ty=l->y;l->state=0;
    for(int i=0;i<300&&!Pred256EclipseActive();i++){EvolutionTick(dt);UpdateLightBeast(dt);}
    CHECK(Pred256EclipseActive(),"actual light-hunter evolution casts IV eclipse");
    if(!Pred256EclipseActive())return;
    float x=l->x,y=l->y,before=battery;
    Pred256Tick(.25f);
    CHECK(Pred256EclipseLampMul(x,y,0)<.2f && Pred256EclipseLampMul(x+4,y,255)>.9f,
          "near and far ambient lamps extinguish at different times");
    Pred256Tick(1.4f);
    CHECK(Pred256EclipseLampMul(x,y,0)<.07f && Pred256EclipseLampMul(x+4,y,255)<.07f &&
          Pred256EclipseLampMul(x+6,y,0)==1,"individual local lamps off outside radius normal");
    CHECK(Pred256LightDimFactor()==1 && battery==before,"eclipse does not consume battery or extinguish flashlight");
    Pred256ShortenEclipse(99);
    Pred256Tick(.2f);
    CHECK(Pred256EclipseLampMul(x,y,0)>.9f && Pred256EclipseLampMul(x+4,y,255)<.2f,
          "per-lamp recovery staged rather than all bright abruptly");
    Pred256Tick(1.5f);
    CHECK(Pred256EclipseLampMul(x+4,y,255)==1,"per-lamp recovery completes");
    CanitySetRuleVersion(CANITY_RULES_LEGACY);
    CHECK(Pred256EclipseLampMul(x,y,0)==1,"legacy mode has no eclipse fixture overlay");
}
static void ScavengerEvidence(void) {
    Flat(3,1);
    float hx=posX,hy=posY;
    Pred256ScavSetAlertForTest(100);
    ScavengerTickTrigger(dt);
    CHECK(ScavengerActive(),"real alert trigger creates a scavenger");
    if(!ScavengerActive())return;
    float sx=ScavengerX(),sy=ScavengerY();
    /* Preserve actor and triggering hotspot on one side while player moves
       across an acoustically/visually sealed partition. No new cue. */
    int wall=fmaxf(hx,sx)<24?24:3;
    for(int y=1;y<MAP_HEIGHT-1;y++)worldMap[y][wall]=1;
    posX=wall==24?26.5f:1.5f;posY=12.5f;
    float old=Dist2(sx,sy,hx,hy);
    for(int i=0;i<150;i++){EvolutionTick(dt);UpdateScavenger(dt);}
    CHECK(ScavengerActive(),"scavenger still investigating within its hunt budget");
    CHECK(Dist2(ScavengerX(),ScavengerY(),hx,hy)<old &&
          Pred256GetAction(EVO_SCAV)==PRED_ACT_SEARCH,
          "without sensory evidence actor approaches triggered region rather than hidden player's live coordinates");
    CHECK(wall==24?ScavengerX()<24:ScavengerX()>4,"actor does not cross the physical wall");
}
static void PermanentNight(void) {
    Flat(3,1);isEndlessRun=1;int depth=20,stage=Sys256EndlessStageFor(depth),picked=0;
    for(unsigned int seed=1;seed<5000&&!picked;seed++){
        int a[3],n=Sys256EndlessRollAnomalies(seed,stage,a),dark=0,rust=0;
        for(int i=0;i<n;i++){dark|=a[i]==END_ANOM_PERMA_DARK;rust|=a[i]==END_ANOM_RUST_FACILITY;}
        if(dark&&!rust)picked=(int)seed;
    }
    CHECK(picked>0,"deterministic actual anomaly pool selects permanent night");if(!picked)return;
    Sys256ResetRun((unsigned)picked);Sys256EndlessBeginFloor(depth);
    CHECK(Sys256EndlessHasAnomaly(END_ANOM_PERMA_DARK),"actual active anomaly is permanent night");
    int lit=0;
    for(unsigned i=0;i<50;i++)lit+=Env256PermanentNightLampMul(12.5f,12.5f,i)==1;
    CHECK(lit>0&&lit<25,"uncontrolled ambient lamps truly mostly off with stable fixture IDs");
    currentLevel=depth;g_c256.floorSeed256=(unsigned)picked;
    int switchIndex=-1;
    for(int theme=0;theme<7 && switchIndex<0;theme++){
        Env256BuildFloor(depth,theme);
        for(int i=0;i<Env256WorldObjectCount();i++){
            const EnvWorldObject *o=Env256WorldObjectAt(i);
            if(o&&o->active&&(o->kind==ENV_OBJ_LIGHT_SWITCH||o->kind==ENV_OBJ_BREAKER_SUB)&&!Env256FixtureNeedsRepair(i)){
                switchIndex=i;break;
            }
        }
    }
    CHECK(switchIndex>=0,"fixture generator produced a working physical light control");
    if(switchIndex>=0){
        const EnvWorldObject *o=Env256WorldObjectAt(switchIndex);float x=o->x,y=o->y;
        CHECK(o->state==0&&Env256PermanentNightLampMul(x,y,123)==0,"new permanent-night physical circuit starts off");
        char text[120];
        int toggled=Env256InteractObject(switchIndex,x,y,text,sizeof text);
        CHECK(toggled&&Env256WorldObjectAt(switchIndex)->state==1&&Env256PermanentNightLampMul(x,y,123)==1,
              "actual interaction restores controlled fixture emission");
        CHECK(Pred256EclipseLampMul(x,y,123)==1,"no spurious eclipse without active effect");
        Pred256TriggerEclipse(x,y,6);Pred256Tick(.45f);
        CHECK(Env256WorldObjectAt(switchIndex)->state==1 &&
              Env256PermanentNightLampMul(x,y,123)*Pred256EclipseLampMul(x,y,123)<.07f,
              "temporary eclipse darkens a restored circuit without rewriting the physical switch");
        Pred256ShortenEclipse(99);Pred256Tick(1.7f);
        CHECK(Env256WorldObjectAt(switchIndex)->state==1 &&
              Env256PermanentNightLampMul(x,y,123)*Pred256EclipseLampMul(x,y,123)==1,
              "eclipse restores only the circuit that was legitimately enabled");
    }
    g_c256.mapGenVersion=CANITY_MAPGEN_256_ALCOVE;
    CHECK(Env256PermanentNightLampMul(12.5f,12.5f,1)==1,"older generation version preserves its ambient behavior");
}
static int WireReceipt(int required) {
    const SaveBlob *b=SaveTestBlob();
    unsigned char *bytes=NULL;
    int n=SaveTestSerialize(b,&bytes);
    CHECK(n>(int)sizeof(SaveEnvelope)&&bytes,"actual save envelope serializes");if(n<=(int)sizeof(SaveEnvelope)||!bytes){free(bytes);return 0;}
    unsigned char *payload=bytes+sizeof(SaveEnvelope);
    int len=n-(int)sizeof(SaveEnvelope),count=SaveContainerCount(payload,len),found=-1;
    const void *body=NULL;SaveChunkDesc d={0};
    for(int i=0;i<count;i++)if(SaveContainerAt(payload,len,i,&d,&body)&&d.id==SC_DOSSIER_256){found=i;break;}
    CHECK(required?(found>=0):(found<0),"observed archive sidecar presence matches fixture");
    if(found>=0) {
        CHECK(d.schema==1&&d.size==DOSSIER_WIRE_BYTES&&DossierWireValid(body,d.size),"real persisted schema-1 body exactly 140 bytes, valid masks");
        const unsigned char *p=body;
        CHECK(DossierWireRead(p)==4 && DossierWireRead(p+4)==1,"wire stores actual tier III/one encounter");
        const unsigned char *tail=p+DOSSIER_PROFILE_WORDS*4;
        CHECK(DossierWireRead(tail)==g_c256.runUidLo && DossierWireRead(tail+4)==g_c256.runUidHi &&
              DossierWireRead(tail+8)==(unsigned)currentLevel && (DossierWireRead(tail+12)&1u),
              "wire UID/floor/active chase retained");
        SaveEnvelope h;memcpy(&h,bytes,sizeof h);
        const size_t off=SAVE_PAYLOAD_HEAD_SIZE+(size_t)found*sizeof(SaveChunkDesc);
        SaveChunkDesc changed=d;changed.schema=2;
        memcpy(payload+off,&changed,sizeof changed);
        SaveEnvelopeSeal(&h,payload,len,h.stamp);memcpy(bytes,&h,sizeof h);
        CHECK(SaveValidateStatus(bytes,(size_t)n)==SAVE_ERR_SCHEMA,"future archive schema is protected by container validation");
        memcpy(payload+off,&d,sizeof d);
        DossierWireWrite((unsigned char*)body+DOSSIER_PROFILE_WORDS*4+12,0x80000000u);
        SaveEnvelopeSeal(&h,payload,len,h.stamp);memcpy(bytes,&h,sizeof h);
        CHECK(SaveValidateStatus(bytes,(size_t)n)!=1,"malformed archive actor mask rejected");
    }
    free(bytes);return found>=0;
}
static int PickStrip(float *hx,float *hy) {
    static const int xx[]={1,-1,0,0},yy[]={0,0,1,-1};
    for(int y=3;y<MAP_HEIGHT-3;y++)for(int x=3;x<MAP_WIDTH-3;x++)
        for(int k=0;k<4;k++){
            float a=x+.5f,b=y+.5f,c=a+2*xx[k],d=b+2*yy[k];
            if(Blocked(a,b)||Blocked(c,d)||Blocked(a+xx[k],b+yy[k])||!HasLOS(a,b,c,d)||
               Env256SightBlockedBySteamOrCurtain(a,b,c,d)||Dist2(a,b,exitX,exitY)<16)continue;
            posX=a;posY=b;*hx=c;*hy=d;Face(c,d);return 1;
        }
    return 0;
}
static void WriteSave(int legacy) {
    CHECK(!ExistingPrimary(),"new isolated profile may not contain any primary save");if(failures)return;
    // C's default PRNG state was used by the verified actual generated-floor route;
    // make the fixture repeatable even if a subsequent test driver initialises rand.
    srand(1);CanitySetRuleVersion(CANITY_RULES_256_RC1);StartGame();
    CHECK(currentState==STATE_PLAYING&&runInProgress&&!LoopRunReplacementPending(),"actual StartGame creates an ongoing run");
    if(failures)return;
    if(legacy){
        /* A previous-release profile has old discovery bits but no observed
           dossier sidecar; intentionally do not synthesize any tier. */
        BestiaryMarkSeen(BST_ID_MIMIC);
        CHECK(!Sys256DossierRecorded(BST_ID_MIMIC),"legacy knowledge is not a fabricated modern tier");
    }else{
        currentLevel=4;GenerateLevel(); /* legitimate generated hunter-eligible floor */
        Sys256DossierResetAll();EvolutionResetFloor();SuspicionReset();SoundPropReset();
        ThreatTierRestore(currentLevel,2,8);float hx=0,hy=0;
        CHECK(PickStrip(&hx,&hy),"real generated floor has actual traversable facing strip");
        if(failures)return;
        hiddenIn=-1;playerInSafe=0;flashlightOn=1;monsterMuted=1;
        memset(monHunters,0,sizeof monHunters);Monster *m=PlaceHunter(hx,hy);
        const int protectedBefore=EventEntranceProtected();
        int entranceFrames=0;
        for(;entranceFrames<600 && EventEntranceProtected();entranceFrames++)EventTick(dt);
        fprintf(stderr,"generated event=%d protected_before=%d frames=%d protected_after=%d, path=(%.2f,%.2f)->(%.2f,%.2f) LOS=%d\n",
                levelEvent,protectedBefore,entranceFrames,EventEntranceProtected(),posX,posY,hx,hy,HasLOS(hx,hy,posX,posY));
        CHECK(!EventEntranceProtected(),"real generated event entrance protection elapses via EventTick");
        sprinting=1;
        MakeFootstepNoise(posX,posY,9.0f);
        int cue=SuspicionFreshAudibleForHunter(0,m->x,m->y,EvolutionHunterRange(),(CanityRules256Active()?12.f:15.f)/HunterHearMulAt(0),0,-1,0,0);
        fprintf(stderr,"sprint actual event strength=%.2f route=%.3f sequence=%u cue=%d\n",
                SoundEventLastStrength(),SoundReach(m->x,m->y,posX,posY,EvolutionHunterRange()),evolution.sequence,cue);
        CHECK(cue>=0,"actual sprint cue exceeds hearing threshold on traversable strip");
        for(int i=0;i<15;i++){SuspicionTick(dt);EvolutionTick(dt);UpdateMonster(dt);}
        fprintf(stderr,"actual chase state=%d active=%d x=%.2f y=%.2f tx=%.2f ty=%.2f chaseGate=%d\n",
                m->state,m->active,m->x,m->y,m->tx,m->ty,Pred256CanChase(0));
        CHECK(m->active&&m->state==1,"real player footstep starts actual hunter chase");
        CHECK(Sys256DossierGet(BST_ID_HUNTER)->seenTierMask==4&&
              Sys256DossierGet(BST_ID_HUNTER)->effectiveEncounters==1,"actual generated-floor encounter recorded exactly once");
    }
    SaveGame();CHECK(g_saveState==1,"real native SaveGame succeeds");
    if(!failures)WireReceipt(!legacy);
}
static void ReadSave(int legacy) {
    CHECK(ExistingPrimary(),"previous process produced a save");
    CHECK(LoadSettings()&&SaveHasPendingRun(),"fresh process cold-loads saved run");
    if(failures)return;
    if(legacy){
        CHECK(BestiaryIsSeen(BST_ID_MIMIC)&&!Sys256DossierRecorded(BST_ID_MIMIC),
              "cold old profile retains legacy identity but actual modern tier unknown");
    } else {
        CHECK(Sys256DossierGet(BST_ID_HUNTER)->seenTierMask==4 &&
              Sys256DossierGet(BST_ID_HUNTER)->effectiveEncounters==1,"cold process rehydrates physical encounter profile");
        CHECK(!runInProgress && currentState!=STATE_PLAYING && currentState!=STATE_PAUSED &&
              currentState!=STATE_GAMEOVER,"cold hub does not yet own the active world");
        SaveGame();CHECK(g_saveState==1,"real menu save preserves pending checkpoint and archive");
        CHECK(LoadSettings() && SaveHasPendingRun(),"cold menu rewrite remains a readable pending run");
        if(failures)return;
    }
    ContinueRun();CHECK(currentState==STATE_PLAYING,"actual Continue resumes world");
    if(!legacy) {
        CHECK(monHunters[0].active&&monHunters[0].state==1,"same active encounter restored");
        ObserveTicks(40);
        CHECK(Sys256DossierGet(BST_ID_HUNTER)->effectiveEncounters==1,"same resumed chase cannot farm another encounter");
    } else CHECK(!Sys256DossierRecorded(BST_ID_MIMIC),"legacy continue stays unknown");
}
static void FutureFile(void) {
    CHECK(ExistingPrimary(),"previous write produced isolated candidate");if(failures)return;
    char file[MAX_PATH];SavePathForSlot(0,0,file,sizeof file);
    unsigned char *bytes=malloc(SAVE_MAX_FILE_BYTES),*again=malloc(SAVE_MAX_FILE_BYTES);
    CHECK(bytes&&again,"bounded independent file buffers");
    if(!bytes||!again){free(bytes);free(again);return;}
    long n=SaveBackendRead(file,bytes,SAVE_MAX_FILE_BYTES);
    CHECK(n>(long)sizeof(SaveEnvelope)&&SaveValidateStatus(bytes,(size_t)n)==1,"known current disk candidate");
    if(failures){free(bytes);free(again);return;}
    unsigned char *payload=bytes+sizeof(SaveEnvelope);
    int len=(int)n-(int)sizeof(SaveEnvelope),count=SaveContainerCount(payload,len),found=0;
    for(int i=0;i<count;i++){
        SaveChunkDesc desc;const void *body;
        if(!SaveContainerAt(payload,len,i,&desc,&body)||desc.id!=SC_DOSSIER_256)continue;
        desc.schema=2;
        memcpy(payload+SAVE_PAYLOAD_HEAD_SIZE+(size_t)i*sizeof desc,&desc,sizeof desc);
        found=1;break;
    }
    CHECK(found,"future mutation targets only actual archive sidecar");
    if(!found){free(bytes);free(again);return;}
    SaveEnvelope h;memcpy(&h,bytes,sizeof h);SaveEnvelopeSeal(&h,payload,len,h.stamp);
    memcpy(bytes,&h,sizeof h);
    CHECK(SaveValidateStatus(bytes,(size_t)n)==SAVE_ERR_SCHEMA,"future on-disk archive version is a protected failure");
    CHECK(SaveBackendWrite(file,bytes,(size_t)n)==0,"write only synthesized isolated future profile");
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;runInProgress=0;
    CHECK(!LoadSettings() && g_saveError,"real loader rejects unsupported archive schema");
    SaveGame();
    long got=SaveBackendRead(file,again,SAVE_MAX_FILE_BYTES);
    CHECK(got==n&&!memcmp(bytes,again,(size_t)n),"attempted game save cannot overwrite future archive bytes");
    free(bytes);free(again);
}
int main(int argc,char **argv) {
    if(argc!=2||!ProfileGuard())return 2;
    if(!strcmp(argv[1],"logic")){Observation();Counters();Hearing();Eclipse();ScavengerEvidence();PermanentNight();}
    else if(!strcmp(argv[1],"write"))WriteSave(0);
    else if(!strcmp(argv[1],"read"))ReadSave(0);
    else if(!strcmp(argv[1],"legacy-write"))WriteSave(1);
    else if(!strcmp(argv[1],"legacy-read"))ReadSave(1);
    else if(!strcmp(argv[1],"future-file"))FutureFile();
    else return 2;
    printf("actor focused %s: %d/%d passed\n",argv[1],checks-failures,checks);
    return failures?1:0;
}
