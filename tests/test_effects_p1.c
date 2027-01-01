/* P1 T07: controlled, real native simulation; no profile, renderer, or mixer required. */
#include "game.h"
#include "config_256.h"
#include "system_256.h"
#include "training_drills_256.h"
#include "environment_effects_p1.h"
#include "environment_256.h"
#include "item_effects.h"
#include "throwing.h"
#include "throwing_runtime.h"
#include "tactical_tools.h"
#include "tactical_256.h"
#include "sound_event.h"
#include "suspicion.h"
#include "vertical258.h"
#include "monster_evolution.h"
#include "loop_private.h"
#include "loop_api.h"
#include "tutorial.h"
#include "entity.h"
#include "lang.h"
extern int EnvP1PracticeFixture(int kind,float x,float y,float ax,float ay);
static int checks,fails;
#define CHECK(x) do{++checks;if(!(x)){++fails;printf("FAIL %d: %s\n",__LINE__,#x);}}while(0)
static const float X=22.5f,Y=18.5f;
static EnvWorldObject *setup(int kind){
    Env256ResetFloor();SuspicionReset();DecoyResetFloor();SoundEventResetStats();VerticalNewRun(0);
    TrainingBuildArena();
    memset(shot,0,sizeof shot);memset(smokes,0,sizeof smokes);memset(glues,0,sizeof glues);memset(thrown,0,sizeof thrown);
    memset(monHunters,0,sizeof monHunters);memset(lightBeasts,0,sizeof lightBeasts);memset(tactical.acoustic,0,sizeof tactical.acoustic);
    posX=X-2;posY=Y;dirX=1;dirY=0;hiddenIn=-1;levelEvent=-1;sprinting=0;
    int i=EnvP1PracticeFixture(kind,X,Y,1,0);if(i<0){puts("unable to construct isolated fixture");exit(2);}
    return EnvP1WorldObjectMutable(i);
}
static void shoot(float x,float y){
    shot[0]=(Shot){.kind=1,.x=x,.y=y,.z=1,.vx=10,.vz=0,.life=3,.active=1};
    for(int i=0;i<180&&shot[0].active;i++)UpdateShots(.01f);
}
static void stones(void){
    EnvWorldObject*o=setup(ENV_OBJ_IRON_CHAIN);shoot(X-1,Y);
    CHECK(!shot[0].active && o->sway>0 && SoundEventLastKind()==SK_PIPE);
    CHECK(SoundEventTotalEmitted()==1);
    FinishShot(0);CHECK(SoundEventTotalEmitted()==1);
    CHECK(SuspicionBestReach(X-14,Y,.1f,35,NULL)>=0);
    CHECK(SuspicionBestReach(X-19,Y,.1f,35,NULL)<0);
    o=setup(ENV_OBJ_METAL_PIPE);shoot(X-1,Y);CHECK(o->sway>0 && SoundEventTotalEmitted()==1);
    CHECK(fabsf(noiseSrcX-X)<.5f && fabsf(noiseSrcX-X)>.01f);
    o=setup(ENV_OBJ_MECH_CLOCK);shoot(X-1,Y);CHECK(o->state&&fabsf(o->timer-4)<.01);
    Env256Tick(.4f);float left=o->timer;shoot(X-1,Y);CHECK(fabsf(o->timer-left)<.001);
    Env256Tick(0);CHECK(o->timer==left);Env256Tick(left+.01f);
    CHECK(!o->state&&SoundEventTotalEmitted()==1&&SoundEventLastKind()==SK_PIPE);
    o=setup(ENV_OBJ_IRON_CHAIN);/* separate parallel corridor, no through-wall contacts */
    worldMap[18][21]=1;shoot(X-2,Y);CHECK(!o->sway);CHECK(SoundEventLastKind()!=SK_PIPE);
    CHECK(EnvP1StoneContact(X,Y,4)<0);
    setup(ENV_OBJ_IRON_CHAIN);shoot(X-1,Y+1.2f);CHECK(SoundEventLastKind()==SK_LURE);
    setup(ENV_OBJ_METAL_PIPE);containerCount=1;containers[0]=(Container){.active=1,.locked=1,.x=X,.y=Y};
    shoot(X-1,Y);CHECK(!containers[0].locked&&SoundEventLastKind()!=SK_PIPE);
}
static void damp(void){
    int ids[]={ENV_OBJ_IRON_CHAIN,ENV_OBJ_BROKEN_GLASS,ENV_OBJ_PUDDLE,ENV_OBJ_BIO_MEMBRANE};
    for(int k=0;k<4;k++){
        EnvWorldObject*o=setup(ids[k]);EnvP1EffectsTick(.02f);posX=X;
        EnvP1EffectsTick(.02f);CHECK(o->sway>0&&SoundEventTotalEmitted()==1);
        for(int f=0;f<30;f++)EnvP1EffectsTick(.02f);
        CHECK(SoundEventTotalEmitted()==1);
        if(k==2){posX=X+.8f;EnvP1EffectsTick(.1f);CHECK(EnvP1WetPrint(0,NULL,NULL,NULL));EnvP1EffectsTick(7.f);CHECK(!EnvP1WetPrint(0,NULL,NULL,NULL));}
        if(k==3){posX=X+1;EnvP1EffectsTick(.02f);CHECK(EnvP1MoveScale(-1,posX,Y)<1);EnvP1EffectsTick(1.3f);CHECK(EnvP1MoveScale(-1,posX,Y)==1);}
        if(k>1)continue;
        SuspicionReset();posX=X-1;EnvP1EffectsTick(.1f);
        tactical.acoustic[0]=(ToolZone){.x=X,.y=Y,.ttl=1};sprinting=1;posX=X;EnvP1EffectsTick(.1f);
        CHECK(o->sway>0 && SoundEventTotalEmitted()==2);
        CHECK(SuspicionBestReach(X-5,Y,.1f,35,NULL)<0);
        SuspicionReset();posX=X-1;EnvP1EffectsTick(.1f);tactical.acoustic[0].ttl=0;posX=X;EnvP1EffectsTick(.1f);
        CHECK(SuspicionBestReach(X-5,Y,.1f,35,NULL)>=0);
        SuspicionReset();monHunters[0]=(Monster){.active=1,.x=X-1.8f,.y=Y};EnvP1EffectsTick(.1f);
        monHunters[0].x=X;EnvP1EffectsTick(.1f);
        CHECK(SuspicionFreshAudibleForHunter(0,X,Y,18,0,0,-1,0,0)==-1);
        CHECK(SuspicionFreshAudibleForHunter(1,X-1,Y,18,0,0,-1,0,0)>=0);
    }
}
static void fields(void){
    EnvWorldObject*o=setup(ENV_OBJ_VENT_FAN);SpawnSmoke(X+1,Y);UpdateSmokes(.75f);
    CHECK(PointInSmoke(X+1,Y)&&SegmentInSmoke(X,Y,X+2,Y));char msg[190];
    posX=X-1;CHECK(Env256InteractObject(0,posX,Y,msg,sizeof msg));Env256Tick(.51f);
    CHECK(o->state==2);SpawnSmoke(X+3,Y);float early=SmokeCloudDensity(&smokes[1]);UpdateSmokes(.005f);
    CHECK(SmokeCloudDensity(&smokes[1])<=early);CHECK(fabsf(EnvP1FanNoise(X,Y,1.f)-.55f)<.001f);
    tactical.acoustic[0]=(ToolZone){.x=X,.y=Y,.ttl=5};
    CHECK(fabsf(EnvP1FanNoise(X,Y,TacticalFootstepMul(X,Y,1))-.25f)<.001f);
    float life=smokes[0].life;UpdateSmokes(0);CHECK(smokes[0].life==life);
    for(int k=0;k<9;k++)UpdateSmokes(.05f);
    CHECK(!PointInSmoke(X+1,Y)&&!SegmentInSmoke(X,Y,X+2,Y));
    o->state=0;life=smokes[0].life;UpdateSmokes(.05f);CHECK(fabsf(life-smokes[0].life-.05f)<.001f);
    o=setup(ENV_OBJ_BIO_MEMBRANE);CHECK(fabsf(Tact256GlueSpeedMulFor(-1,X,Y)-.75f)<.001f);
    CHECK(fabsf(Tact256GlueSpeedMulFor(0,X,Y)-.85f)<.001f);
    thrown[0]=(Thrown){.x=X-2,.y=Y,.life=10,.active=1};worldMap[18][21]=1;EnvP1EffectsTick(.1f);CHECK(!o->p1.auxTime);
    worldMap[18][21]=0;EnvP1EffectsTick(.1f);CHECK(o->p1.auxTime==3&&Tact256GlueSpeedMulFor(-1,X,Y)==1);
    thrown[0].active=0;EnvP1EffectsTick(2);CHECK(Tact256GlueSpeedMulFor(-1,X,Y)==1);
    EnvP1EffectsTick(1.1f);CHECK(Tact256GlueSpeedMulFor(-1,X,Y)<1);
    o->state=1;EnvP1EffectsTick(.1f);CHECK(Tact256GlueSpeedMulFor(-1,X,Y)==1);
    o=setup(ENV_OBJ_LEAK_PIPE);o->state=1;o->timer=5;SpawnSmoke(X+.1f,Y);SpawnSmoke(X,Y+1);
    CHECK(fabsf(Tact256GlueSpeedMulFor(0,X+.5f,Y)-.55f)<.001f);
    for(int k=0;k<60;k++)UpdateSmokes(.05f);
    CHECK(smokes[0].x>X+2&&smokes[0].x<X+2.102f&&smokes[1].x==X);
    CHECK(PointInSmoke(smokes[0].x,smokes[0].y));
    CHECK(fabsf(EnvP1SmokeTravel(0)-2.f)<.001f);
    EnvP1SmokeBorn(0);CHECK(EnvP1SmokeTravel(0)==0);
    EnvP1RestoreSmokeTravel(0,1.8f);CHECK(fabsf(EnvP1SmokeTravel(0)-1.8f)<.001f);
    EnvP1RestoreSmokeTravel(0,NAN);CHECK(fabsf(EnvP1SmokeTravel(0)-1.8f)<.001f);
    o=setup(ENV_OBJ_LEAK_PIPE);o->state=1;o->timer=5;SpawnSmoke(X+.1f,Y);worldMap[18][23]=1;
    for(int k=0;k<20;k++)UpdateSmokes(.1f);
    CHECK(smokes[0].x<23);
    o=setup(ENV_OBJ_BROADCAST);o->usesLeft=1;o->p1.pairX=X-13;o->p1.pairY=Y;
    PlaceDecoy(X,Y+.1f);CHECK(!o->state&&!decoysArr[0].armed);
    CHECK(ArmDecoy()>0&&o->state==1&&o->usesLeft==0);CHECK(ArmDecoy()==0);
    DecoyTick(.1f);CHECK(SoundEventTotalEmitted()==0);
    for(int i=0;i<35;i++){Env256Tick(.1f);DecoyTick(.1f);}
    CHECK(o->state!=1&&SoundEventTotalEmitted()>0&&fabsf(noiseSrcX-o->p1.pairX)<.1f);
    CHECK(!EnvP1HitFixture(-1,X,Y));
    o=setup(ENV_OBJ_BROADCAST);o->usesLeft=1;o->p1.pairX=X-13;o->p1.pairY=Y;
    PlaceDecoy(X-3,Y);ArmDecoy();DecoyTick(.1f);
    CHECK(!o->state&&o->usesLeft==1&&SoundEventLastKind()==SK_VOICE);
}
/* Adversarial "near in atlas but different elevation" seam, plus identical
   deck-local coordinates translated by VHOffset. All actors remain in a fresh
   isolated practice. No authored map or player's save is written. */
static EnvWorldObject *seam(int kind){
    EnvWorldObject *o=setup(kind);VerticalNewRun(1);VerticalSector(3,1);
    o->x=18.5f;o->y=17.94f;o->dirX=0;o->dirY=1;
    worldMap[17][18]=worldMap[18][18]=0;posX=o->x;posY=18.1f;
    CHECK(!VerticalContact(o->x,o->y,posX,posY));
    return o;
}
static void decks(void){
    const int kinds[]={ENV_OBJ_IRON_CHAIN,ENV_OBJ_METAL_PIPE,ENV_OBJ_MECH_CLOCK};
    for(unsigned i=0;i<sizeof kinds/sizeof *kinds;i++){
        EnvWorldObject *o=seam(kinds[i]);
        CHECK(EnvP1StoneContact(o->x,o->y,1)==0 && EnvP1StoneContact(posX,posY,1)<0);
        CHECK(!EnvP1HitFixture(0,posX,posY)&&SoundEventTotalEmitted()==0);
    }
    EnvWorldObject *o=seam(ENV_OBJ_VENT_FAN);o->state=2;o->timer=20;
    SpawnSmoke(posX,posY);UpdateSmokes(.45f);
    CHECK(smokes[0].life>9.f && EnvP1FanNoise(posX,posY,1)==1);
    o=seam(ENV_OBJ_BIO_MEMBRANE);
    thrown[0]=(Thrown){.x=posX,.y=posY,.life=10,.active=1};
    EnvP1EffectsTick(.1f);CHECK(o->p1.auxTime==0 && EnvP1MoveScale(-1,posX,posY)==1);
    o=seam(ENV_OBJ_LEAK_PIPE);o->state=1;o->timer=6;SpawnSmoke(posX,posY);
    UpdateSmokes(.1f);CHECK(smokes[0].y==posY && EnvP1SmokeTravel(0)==0);
    o=seam(ENV_OBJ_BROADCAST);o->usesLeft=1;o->p1.pairX=5.5f;o->p1.pairY=6.5f;
    PlaceDecoy(posX,posY);ArmDecoy();DecoyTick(.1f);
    CHECK(o->state==0&&o->usesLeft==1&&SoundEventLastKind()==SK_VOICE);
    o=seam(ENV_OBJ_BROKEN_GLASS);
    tactical.acoustic[0]=(ToolZone){.x=posX,.y=posY,.ttl=10};
    CHECK(TacticalNoiseMul(o->x,o->y)==1&&TacticalNoiseMul(posX,posY)<1);
    int ox,oy;VHOffset(1,&ox,&oy);
    o->x=10.5f;o->y=10.5f;posX=o->x+ox;posY=o->y+oy;
    StoryCell258 a=VerticalCell(o->x,o->y),b=VerticalCell(posX,posY);
    CHECK(a.story==0&&b.story==1&&a.x==b.x&&a.y==b.y);
    EnvP1EffectsTick(.01f);posX+=.07f;EnvP1EffectsTick(.01f);
    CHECK(SoundEventTotalEmitted()==0 && !o->sway);
}
static void drills(void){
    Sys256TrainingCfg()->activeDrill=TRAIN_DRILL_SOUND_FIELD;
    for(int d=TRAIN_DRILL_CART;d<=TRAIN_DRILL_FAN;d++){
        CHECK(PracticeDrillInput256(VK_F9,0));CHECK(Sys256TrainingCfg()->activeDrill==d);
        EnvWorldObject*o=EnvP1WorldObjectMutable(0);CHECK(o&&o->active&&o->p1.stableId);
        int k=o?(int)o->kind:-1;CHECK(k==(d==TRAIN_DRILL_CART?ENV_OBJ_MINE_CART:d==TRAIN_DRILL_SHELF?ENV_OBJ_MOVABLE_SHELF:ENV_OBJ_VENT_FAN));
        CHECK(PracticeDrillPrompt256()[0]&&Sys256TrainingDrillName(d)[0]);
        if(!o)continue;
        /* Native action from the player's starting handle, with the ordinary
           game-loop priority/hold routing, rather than calling a debug toggle. */
        int key=g_bindings[ACT_INTERACT];CanityKeyDown(key,0);keys[key]=keyPressed[key]=1;
        for(int t=0;t<160;t++)Update(.016f);
        keys[key]=keyPressed[key]=0;
        if(d==TRAIN_DRILL_CART)CHECK(o->cart.trip>0 && fabsf(o->x-X)>1);
        if(d==TRAIN_DRILL_SHELF)CHECK(o->state && Dist2(o->x,o->y,X,Y)>.7f);
        if(d==TRAIN_DRILL_FAN)CHECK(o->state==2 && !PointInSmoke(X+2,Y));
        o->cooldown=19;gluePots=0;keys[VK_SHIFT]=1;CHECK(PracticeDrillInput256(VK_F9,0));keys[VK_SHIFT]=0;
        o=EnvP1WorldObjectMutable(0);CHECK(Sys256TrainingCfg()->activeDrill==d&&o&&o->cooldown==0);
        if(d==TRAIN_DRILL_CART)CHECK(gluePots==3&&o->cart.mode==CART260_PARKED);
        if(d==TRAIN_DRILL_FAN)CHECK(smokeBombs==3&&smokes[0].active);
    }
}
static void inputThrow(int slot){
    /* Use the supported remapped keyboard path; native default RMB queries the real desktop. */
    throwSelected=slot;int old=g_bindings[ACT_THROW];int vk=g_bindings[ACT_THROW]=0x7e;keys[vk]=0;
    Update(.016f);keys[vk]=1;
    for(int i=0;i<22;i++)Update(.016f);
    keys[vk]=0;Update(.016f);g_bindings[ACT_THROW]=old;
}
static void actualClassic(void){
    /* Move from a live practice effect into a fresh classic run. The preview
       geometry is generated normally; only the start pose and supplies near the
       chosen fixture are positioned as a repeatable, controlled encounter. */
    EnvP1RestoreSmokeTravel(0,1.4f);
    EnvP1FixtureSound(SK_PIPE,posX,posY,18,-1);
    LoopQueueStart(START_NORMAL,0);Config256SetSeedOverride(1,207);
    StartGame();if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    CHECK(!trainingMode&&currentState==STATE_PLAYING&&EnvP1FloorActive());
    CHECK(EnvP1SmokeTravel(0)==0&&!smokes[0].active&&!EnvP1WetPrint(0,NULL,NULL,NULL));
    int audible=0;for(int i=0;i<SUSP_MAX;i++)audible|=susp[i].ttl>0&&susp[i].source==SUSP_PIPE;
    CHECK(!audible);
    int found=0;float fx=0,fy=0;EnvWorldObject *o=NULL;
    for(int seed=207;seed<227&&!found;seed++){
        if(seed!=207){Config256SetSeedOverride(1,seed);currentLevel=1;GenerateLevel();}
        for(int j=0;j<Env256WorldObjectCount()&&!found;j++){
            o=EnvP1WorldObjectMutable(j);if(!o||!(o->kind==ENV_OBJ_IRON_CHAIN||o->kind==ENV_OBJ_METAL_PIPE))continue;
            for(int a=0;a<4&&!found;a++){
                static const int dx[]={1,-1,0,0},dy[]={0,0,1,-1};
                fx=o->x-1.05f*dx[a];fy=o->y-1.05f*dy[a];
                if(Blocked(fx,fy)||!HasLOS(fx,fy,o->x,o->y))continue;
                found=1;posX=fx;posY=fy;dirX=dx[a];dirY=dy[a];
                printf("Classic stage 1 seed %d, real fixture %d at %.2f,%.2f.\n",seed,(int)o->kind,o->x,o->y);
            }
        }
    }
    CHECK(found);if(!found)return;
    bottles=3;stamina=80;throwCd=0;SoundEventResetStats();inputThrow(1);
    CHECK(bottles==2);
    int reacted=0;for(int i=0;i<30;i++){Update(.016f);reacted|=o->sway>0;}
    CHECK(reacted&&SoundEventTotalEmitted()>0);
    int pipe=0;for(int i=0;i<SUSP_MAX;i++)pipe|=susp[i].ttl>0&&susp[i].source==SUSP_PIPE&&Dist2(o->x,o->y,susp[i].x,susp[i].y)<.32f;
    CHECK(pipe);
    /* Unlinked decoy remains a decoy, ordinary smoke and glue consume exactly
       once through the normal charge/release path and create the gameplay field. */
    for(int k=2;k<=3;k++){
        for(int i=0;i<35;i++)Update(.016f);
        if(k==2)smokeBombs=3;else gluePots=3;
        inputThrow(k);CHECK(InventoryCount(k)==2);
        for(int i=0;i<80;i++)Update(.016f);
        int ok=0;if(k==2){for(int i=0;i<MAX_SMOKE;i++)if(smokes[i].active&&PointInSmoke(smokes[i].x,smokes[i].y))ok=1;}
        else{for(int i=0;i<MAX_GLUE;i++)if(glues[i].active&&MonsterInGlue(glues[i].x,glues[i].y))ok=1;}
        CHECK(ok);
    }
    LoopQueueStart(START_TRAINING,0);StartGame();if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    printf("Classic -> practice: training=%d drift=%.1f active smoke/glue %d/%d\n",trainingMode,EnvP1SmokeTravel(0),smokes[0].active,glues[0].active);
    CHECK(trainingMode&&EnvP1SmokeTravel(0)==0&&!smokes[0].active&&!glues[0].active);
    for(int i=0;i<SUSP_MAX;i++)CHECK(!(susp[i].ttl>0&&susp[i].source==SUSP_PIPE));
}
int main(void){
    Sys256ResetAll();CanitySetRuleVersion(CANITY_RULES_256_RC1);
    LoopQueueStart(START_TRAINING,0);StartGame();CHECK(trainingMode&&currentState==STATE_PLAYING);
    stones();damp();fields();decks();VerticalNewRun(0);drills();actualClassic();
    printf("P1 T07 effects + practice: %d checks, %d failed. Glue/cart wheel path is covered by the independent rail test.\n",checks,fails);
    return fails?1:0;
}

