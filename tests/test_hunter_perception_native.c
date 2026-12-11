/* Production actor entry points at 120 Hz. No save, window or audio device is opened. */
#include "common.h"
#include "game.h"
#include "entity.h"
#include "state.h"
#include "player_api.h"
#include "world_api.h"
#include "monster_evolution.h"
#include "threat_tier.h"
#include "threat.h"
#include "mimic.h"
#include "sound_event.h"
#include "sound_propagation.h"
#include "suspicion.h"

#include <stdio.h>
#include <string.h>

static const float dt = 1.0f/120;
static int failures, checks;
#define CHECK(v) do { ++checks; if (!(v)) { ++failures; fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #v); } } while (0)
static void scene(int tier) {
    for (int y=0;y<MAP_HEIGHT;y++) for (int x=0;x<MAP_WIDTH;x++)
        worldMap[y][x]=(x==0||y==0||x==MAP_WIDTH-1||y==MAP_HEIGHT-1);
    memset(monHunters,0,sizeof monHunters);
    memset(mimics,0,sizeof mimics);
    mimicCount=0;
    EvolutionResetFloor(); SuspicionReset(); SoundPropReset();
    currentLevel=1; levelEvent=-1; trainingMode=0; currentState=STATE_PLAYING;
    ThreatTierRestore(1,tier,tier*4.f);
    posX=19.5f; posY=18.5f; hiddenIn=-1; playerInSafe=0; breakerOpen=0;
    monsterMuted=1; sanity=100; stamina=100; modSpeedMul=1; modNoiseMul=1;
    CatchCountRestore(0,0);
}
static Monster *hunter(float x,float y) {
    Monster *m=&monHunters[0];m->active=1;m->suspTarget=-1;
    m->x=x;m->y=y;m->prevX=x;m->prevY=y;m->wanderTimer=60;m->growlTimer=60;
    return m;
}
static void hunterTick(void) {
    SuspicionTick(dt);EvolutionTick(dt);UpdateMonster(dt);
}
static void emit(float x,float y,float strength) {
    SoundEvent e={0};e.kind=SK_IMPACT;e.x=x;e.y=y;e.strength=strength;e.sourceEntityId=-1;
    SoundEmit(&e);
}
static void subcell_lure(void) {
    for(int tier=0;tier<4;tier++){
        scene(tier);Monster *m=hunter(8.13f,8.15f);
        posX=6.55f;posY=8.15f; /* silent player opposite a same-cell impact */
        emit(8.89f,8.89f,55);for(int i=0;i<7;i++)hunterTick();
        printf("tier %d same-cell sound: x %.3f -> %.3f target %.2f,%.2f state %d\n",tier,8.13,m->x,m->tx,m->ty,m->state);
        CHECK(m->x>8.13f && m->y>8.15f && m->tx>8.8f && m->ty>8.8f);
    }
}
static void auditory_cues(void) {
    scene(0);Monster *m=hunter(6.5f,8.5f);
    posX=7.75f;posY=8.5f;
    for(int i=0;i<100;i++)hunterTick();
    CHECK(m->state==0 && m->sightHold==0 && m->x==6.5f && sanity==100);
    /* A normal footstep out of reach must not wake it; search around a connected corner must. */
    MakeFootstepNoise(21.5f,21.5f,9);hunterTick();CHECK(m->state==0);
    posX=17.5f;posY=17.5f;worldMap[8][8]=1;
    MakeNoise(9.5f,8.5f,20);
    for(int i=0;i<45;i++)hunterTick();
    CHECK(m->state==1 && m->tx==9.5f && m->ty==8.5f);
    for(int i=0;i<600 && m->state==1;i++)hunterTick();
    CHECK(m->state==2 && m->memX==9.5f && m->memY==8.5f);
    scene(0);m=hunter(6.5f,8.5f);for(int y=1;y<MAP_HEIGHT-1;y++)worldMap[y][8]=1;
    MakeNoise(9.5f,8.5f,20);for(int i=0;i<80;i++)hunterTick();
    CHECK(m->state==0);
    scene(0);m=hunter(6.5f,8.5f);emit(9.5f,8.5f,50);
    for(int i=0;i<1000;i++)SuspicionTick(dt);
    hunterTick();CHECK(m->state==0);
}
static void fresh_deadline(void) {
    scene(0);Monster *m=hunter(6.5f,8.5f);
    /* Carry-over after an older search; every legitimately heard new sound gets a fresh deadline. */
    m->huntTimer=HUNT_CHASE_MAX+ThreatChaseBonus()-4*dt;
    emit(12.5f,8.5f,85);for(int i=0;i<12;i++)hunterTick();
    printf("new noise after earlier chase: state %d, chase age %.3fs, destination %.2f\n",m->state,m->huntTimer,m->tx);
    CHECK(m->state==1 && m->huntTimer<.12f && m->tx==12.5f);
}
static void repeated_cues(void) {
    /* Walk and search under the real state machine between five separate noisy impacts.
       No synthetic timer initialization or direct movement of the hunter. */
    scene(0);Monster *m=hunter(6.5f,8.5f);
    int received=0,earlyGiveUp=0,fresh=0;
    for(int track=0;track<5;track++){
        float dest=floorf(m->x)+(m->x<12?7.5f:-6.5f),y=floorf(m->y)+.5f;
        emit(dest,y,98);
        for(int i=0;i<360 && m->state==0;i++)hunterTick();
        if(m->state!=1)break;
        ++received;
        if(m->huntTimer<2*dt)++fresh;
        for(int i=0;i<3000 && m->state==1;i++)hunterTick();
        if(Dist2(m->x,m->y,dest,y)>1.f)++earlyGiveUp;
        for(int i=0;i<3000 && m->state!=0;i++)hunterTick();
    }
    printf("five ordinary clue/search cycles: received=%d fresh=%d early give-ups=%d\n",received,fresh,earlyGiveUp);
    CHECK(received==5 && fresh==5 && earlyGiveUp==0);
}
static void last_known_retreat(void) {
    float x[2],y[2];
    for(int i=0;i<2;i++) {
        scene(0);Monster *m=hunter(11.5f,11.5f);
        posX=i?18.5f:4.5f;posY=11.5f;
        m->state=1;m->tx=11.5f;m->ty=15.5f;
        m->huntTimer=HUNT_CHASE_MAX+ThreatChaseBonus();
        hunterTick();CHECK(m->state==2);
        x[i]=m->tx;y[i]=m->ty;
    }
    printf("same last cue, different silent player: retreat (%.2f,%.2f) / (%.2f,%.2f)\n",x[0],y[0],x[1],y[1]);
    CHECK(x[0]==x[1] && y[0]==y[1] && y[0]<11.5f);
}
static void contact(void) {
    scene(0);Monster *m=hunter(7.70f,8.26f);
    /* Adjacent diagonal corners, distance < catch radius but a wall breaks LOS. */
    worldMap[7][7]=1;posX=8.26f;posY=7.70f;
    CHECK(!HasLOS(m->x,m->y,posX,posY));
    hunterTick();CHECK(sanity==100 && CatchCountThisFloor()==0);
    scene(0);m=hunter(8.5f,8.5f);posX=8.8f;posY=8.5f;
    hiddenIn=0;for(int i=0;i<80;i++)hunterTick();
    CHECK(sanity==100 && CatchCountThisFloor()==0);
    hiddenIn=-1;hunterTick();CHECK(sanity<100 && CatchCountThisFloor()==1);
}
static void mimic_tell(int interrupt,int sidestep) {
    scene(3);mimicCount=1;Mimic *m=&mimics[0];m->state=MIM_ANGRY;m->containerIdx=-1;
    m->x=8.5f;m->y=8.5f;m->noiseT=100;posX=9.85f;posY=8.5f;
    EvoActor *a=&evolution.actors[EVO_MIMIC];
    for(int i=0;i<101;i++){EvolutionTick(dt);MimicTick(dt);}
    CHECK(a->phase==1 && stamina==100 && a->timer>0);
    if(interrupt)MimicOnGlue(m->x,m->y);
    if(sidestep){posX=8.5f;posY=9.85f;}
    if(interrupt){
        EvolutionTick(dt);MimicTick(dt);
        CHECK(a->phase==0 && a->signal==0);
        CHECK(EvolutionPermit(EVO_LIGHT,m->x,m->y,1));
        EvolutionRelease(EVO_LIGHT);
    }
    int ticks=interrupt?269:18;
    for(int i=0;i<ticks;i++){EvolutionTick(dt);MimicTick(dt);}
    printf("tongue interrupted=%d sidestep=%d: stamina %.1f phase %d\n",interrupt,sidestep,stamina,a->phase);
    CHECK(stamina==((interrupt||sidestep)?100:92));
    if(!interrupt)CHECK(a->phase==2);
    if(!interrupt){for(int i=0;i<63;i++){EvolutionTick(dt);MimicTick(dt);}CHECK(!a->phase && stamina==(sidestep?100:92));}
}
int main(void){
    subcell_lure();auditory_cues();fresh_deadline();repeated_cues();last_known_retreat();contact();
    mimic_tell(0,0);mimic_tell(0,1);mimic_tell(1,0);
    printf("Native hearing and attack routes: %d/%d passed\n",checks-failures,checks);
    return failures?1:0;
}
