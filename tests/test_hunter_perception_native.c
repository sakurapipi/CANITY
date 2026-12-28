/* Production actor entry points at 120 Hz. No window or audio device. Save fixture uses an isolated temporary profile. */
#include "common.h"
#include "game.h"
#include "config_256.h"
#include "run_stats.h"
#include "loop_api.h"
#include "save.h"
#include "room_theme.h"
#include "warden.h"
#include "player_tick.h"
#include "map_rooms.h"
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
    floorSpotted=0;memset(mimics,0,sizeof mimics); memset(lightBeasts,0,sizeof lightBeasts);
    memset(thrown,0,sizeof thrown);roomPropCount=0;WardenReset();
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
    printf("same last cue, different silent player: search anchor (%.2f,%.2f) / (%.2f,%.2f)\n",x[0],y[0],x[1],y[1]);
    CHECK(x[0]==x[1] && y[0]==y[1] && y[0]==15.5f && x[0]==11.5f);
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
static void typed(SoundKind kind,float x,float y,float power){
    SoundEvent e={0};e.kind=kind;e.x=x;e.y=y;e.strength=power;e.sourceEntityId=-1;SoundEmit(&e);
}
static void allTicks(int n){
    for(int i=0;i<n;i++){SuspicionTick(dt);EvolutionTick(dt);UpdateMonster(dt);UpdateMonster2(dt);UpdateMonster3(dt);}
}
static void pursuit_tests(void){
    for(int t=0;t<4;t++){
        scene(t); Monster *m=hunter(6.5f,8.5f); monHunters[1]=monHunters[2]=*m;
        typed(SK_WALK,11.5f,8.5f,85);allTicks(12);
        for(int h=0;h<3;h++)CHECK(monHunters[h].state==1 && monHunters[h].tx==11.5f);
        typed(SK_WALK,12.5f,8.5f,85);allTicks(35);
        for(int h=0;h<3;h++)CHECK(monHunters[h].state==1 && monHunters[h].tx==12.5f);
        posX=7.9f;posY=11.5f;hiddenIn=0;
        /* A new strong decoy beats the old foot trail. A subsequent weak footfall does not. */
        typed(SK_VOICE,5.5f,11.5f,100);allTicks(35);
        for(int h=0;h<3;h++)CHECK(monHunters[h].tx==5.5f && monHunters[h].ty==11.5f);
        typed(SK_WALK,7.8f,11.5f,24);allTicks(25);
        for(int h=0;h<3;h++)CHECK(monHunters[h].tx==5.5f && monHunters[h].ty==11.5f);
        CHECK(sanity==100 && !floorSpotted);
        for(int i=0;i<1800 && m->state!=2;i++)allTicks(1);
        CHECK(m->state==2 && m->memX==5.5f && m->memY==11.5f);
        typed(SK_IMPACT,8.5f,14.5f,95);allTicks(34);
        CHECK(m->state==1 && m->tx==8.5f && m->ty==14.5f);
        /* Drop every physical sound; no moving target may be invented. */
        SuspicionReset();float endX=m->tx,endY=m->ty;posX=16.5f;posY=12.5f;hiddenIn=-1;
        allTicks(28);CHECK(m->tx==endX && m->ty==endY);
        for(int i=0;i<2700 && m->state!=0;i++)allTicks(1);
        CHECK(m->state==0);
    }
}
static void blocked_door(void){
    scene(0); Monster *m=hunter(4.5f,8.5f);
    for(int y=1;y<MAP_HEIGHT-1;y++)for(int x=1;x<MAP_WIDTH-1;x++)
        worldMap[y][x]=!(y==8 && x>=4 && x<=13) && !(y==10 && x>=5 && x<=10)
                        && !(y==9 && (x==5||x==10));
    emit(13.5f,8.5f,100);allTicks(45);
    CHECK(m->state==1 && m->pathLen);
    worldMap[8][7]=1; /* close the primary route after initial BFS */
    int crossed=0,blocked=0;
    for(int i=0;i<2400 && m->state==1;i++){
        allTicks(1);crossed|=((int)m->y==10);blocked|=Blocked(m->x,m->y);
    }
    CHECK(crossed && !blocked && m->state==2 && m->memX==13.5f);
    scene(0);m=hunter(6.5f,8.5f);
    for(int y=1;y<MAP_HEIGHT-1;y++)worldMap[y][8]=1;
    typed(SK_VOICE,10.5f,8.5f,100);allTicks(90);CHECK(m->state==0);
    worldMap[10][8]=0;typed(SK_VOICE,10.5f,8.5f,100);allTicks(36);
    CHECK(m->state==1 && m->tx==10.5f);
    worldMap[10][8]=1;allTicks(1500);
    CHECK(m->state==0 && m->x<8 && !Blocked(m->x,m->y));
}
static void relay_is_latched(void){
    scene(3); Monster *m=hunter(6.5f,8.5f); monHunters[1]=*m;monHunters[1].x=9.5f;
    typed(SK_IMPACT,12.5f,8.5f,99);UpdateMonster(dt);
    unsigned original=evolution.actors[0].event;
    CHECK(original && evolution.actors[0].aux>0);
    typed(SK_VOICE,4.5f,9.5f,100);
    for(int i=0;i<170;i++)hunterTick(); /* receiver idle, sender hears a newer cue */
    CHECK(evolution.actors[0].event!=original && monHunters[0].ty==9.5f);
    CHECK(monHunters[1].state==2 && monHunters[1].memX==12.5f &&
          monHunters[1].memY==8.5f && evolution.actors[1].event==original);
}
static void training_and_tier(void){
    scene(0);Monster *m=hunter(8.5f,8.5f);monHunters[1]=monHunters[2]=*m;
    trainingMode=1;typed(SK_IMPACT,11.5f,8.5f,90);allTicks(75);
    CHECK(m->state==0 && m->speed==0 && m->x==8.5f);
    trainingMode=0;ThreatTierRestore(1,3,12);allTicks(30);
    CHECK(m->state==1 && m->tx==11.5f);
    scene(0);m=hunter(8.5f,8.5f);monHunters[1]=monHunters[2]=*m;
    typed(SK_WALK,9.5f,8.5f,23.f);allTicks(2);
    CHECK(m->state==1 && monHunters[1].state==1 && monHunters[2].state==0);
    ThreatTierRestore(1,3,12);typed(SK_WALK,9.5f,8.5f,23.f);allTicks(27);
    CHECK(monHunters[2].state==1);
}
static void specialists(void){
    scene(0); Monster *l=&lightBeasts[0];l->x=l->prevX=9.5f;l->y=l->prevY=8.5f;l->active=1;
    flashlightOn=0;thrown[0].active=thrown[1].active=1;thrown[0].x=17.5f;thrown[0].y=8.5f;
    thrown[1].x=12.5f;thrown[1].y=8.5f;UpdateLightBeast(dt);
    CHECK(l->state==1 && fabsf(l->tx-12.5f)<.4f);
    flashlightOn=1;battery=100;posX=6.5f;posY=8.5f;UpdateLightBeast(dt);
    CHECK(l->state==1 && fabsf(l->tx-6.5f)<.4f);
    flashlightOn=0;memset(thrown,0,sizeof thrown);typed(SK_VOICE,6.5f,8.5f,95);
    UpdateLightBeast(dt);CHECK(l->state==0);
    scene(0); WardenSnapshot w={.active=1,.state=4,.x=5.5f,.y=8.5f,.tx=10.5f,.ty=8.5f};
    CHECK(WardenRestore(&w)); posX=5.5f;posY=14.5f;playerMoveSpeedNow=0;
    for(int k=0;k<45;k++)UpdateWarden(dt);
    WardenCapture(&w);CHECK(w.state==4 && w.tx==10.5f && w.ty==8.5f && w.x>5.5f);
    WardenHearFootstep(5.5f,10.5f,9,1);UpdateWarden(dt);WardenCapture(&w);
    CHECK(w.state==4 && w.tx==5.5f && w.ty==10.5f);
    for(int x=1;x<MAP_WIDTH-1;x++)worldMap[11][x]=1;
    WardenHearFootstep(6.5f,12.5f,9,1);UpdateWarden(dt);WardenCapture(&w);
    CHECK(w.tx==5.5f && w.ty==10.5f);
}
/* This optional branch runs only in a newly created, explicitly isolated
   profile. Normal hunter tests remain completely read-only. */
static int save_roundtrip(void){
    const char *profile=getenv("CANITY_DATA_DIR"),*opt=getenv("CANITY_QA_TRACKING_SAVE");
    if(!profile || !*profile || !opt || strcmp(opt,"1"))return 2;
    char file[MAX_PATH];SavePathForSlot(0,0,file,sizeof file);
    FILE *existing=fopen(file,"rb");if(existing){fclose(existing);return 2;}
    StartGame();
    if(LoopRunReplacementPending())return 2;
    int found=0;float hx=0,hy=0,tx=0,ty=0;
    /* Select a real traversable strip on the generated floor. Do not manufacture
       a map and then ask the loader to regenerate a different seed. */
    for(int y=2;!found && y<MAP_HEIGHT-2;y++)for(int x=2;!found && x<MAP_WIDTH-6;x++){
        int ok=1;for(int z=0;z<5;z++)ok&=!Blocked(x+z+.5f,y+.5f);
        if(ok && Dist2(posX,posY,x+.5f,y+.5f)>9){found=1;hx=x+.5f;hy=y+.5f;tx=hx+4;ty=hy;}
    }
    CHECK(found);if(!found)return 1;
    SuspicionReset();EvolutionResetFloor();SoundPropReset();hiddenIn=-1;playerInSafe=0;
    memset(monHunters,0,sizeof monHunters);Monster *m=hunter(hx,hy);
    emit(tx,ty,95);for(int i=0;i<15;i++)hunterTick();
    CHECK(m->state==1 && m->tx==tx && m->ty==ty);
    float before=m->x;
    SaveGame();CHECK(g_saveState==1);
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;memset(monHunters,0,sizeof monHunters);
    CHECK(LoadSettings());ContinueRun();
    CHECK(m->active && m->state==1 && fabsf(m->x-before)<.001f && m->tx==tx && m->ty==ty);
    CHECK(m->suspTarget==-1 && !m->pathLen);
    for(int i=0;i<30;i++)hunterTick();
    CHECK(m->x>before && m->tx==tx && m->ty==ty);
    printf("isolated StartGame > hear > SaveGame > LoadSettings > Continue: %d/%d\n",checks-failures,checks);
    return failures?1:0;
}
static void extended_hearing(void){
    CanitySetRuleVersion(CANITY_RULES_256_RC1);
    scene(0);
    Monster *m=hunter(4.5f,8.5f);posX=4.5f;posY=12.5f;
    /* 36 strength footstep @ 10 walkable cells: before <= 15 (ignored).
     * Source is in the opposite direction to the actual silent player. */
    SoundEvent foot={0};foot.kind=SK_WALK;foot.x=14.5f;foot.y=8.5f;foot.strength=36;foot.sourceEntityId=-1;
    CHECK(SoundEmit(&foot));hunterTick();
    CHECK(m->state==1 && m->tx==14.5f && m->ty==8.5f && m->sightHold==0);
    scene(0);m=hunter(4.5f,8.5f);
    for(int y=1;y<MAP_HEIGHT-1;y++)worldMap[y][9]=1;
    SoundPropReset();CHECK(SoundEmit(&foot));hunterTick();
    CHECK(m->state==0 && m->sightHold==0);
}
static void specialists_reappear(void){
    CanitySetRuleVersion(CANITY_RULES_256_RC1);
    for(int h=1;h<3;h++){
        scene(0);containerCount=hideSpotCount=hatchCount=0;breaker.active=safeRoom.active=0;
        ClearFx();playDeadUsed=1;posX=5.5f;posY=8.5f;
        Monster *m=&monHunters[h];
        *m=(Monster){.active=1,.x=5.72f,.y=8.5f,.suspTarget=-1,.wanderTimer=120.f};
        allTicks(1);
        CHECK(sanity<100 && CatchCountThisFloor()==1); /* no contact windup */
        CHECK(m->active && Dist2(m->x,m->y,posX,posY)>=64.f && !Blocked(m->x,m->y) &&
              !m->stun && m->hitCooldown>0 && m->state==0 && m->suspTarget==-1);
        CHECK(h!=1 || FxStrength(FX_SLOW)>0); /* retain #2's ongoing penalty */
        CHECK(h!=2 || FxStrength(FX_SLOW)==0);
        float hp=sanity,tx=m->tx,ty=m->ty;allTicks(45);
        CHECK(sanity==hp && m->state==0 && m->tx==tx && m->ty==ty); /* silent player not acquired */

        scene(0);ClearFx();*m=(Monster){.active=1,.x=5.7f,.y=8.5f,.suspTarget=-1,.wanderTimer=120.f};
        posX=5.5f;posY=8.5f;hiddenIn=0;allTicks(1);
        CHECK(m->active && m->x==5.7f && sanity==100 && CatchCountThisFloor()==0);
        hiddenIn=-1;posX=8.26f;posY=7.70f;m->x=7.70f;m->y=8.26f;worldMap[7][7]=1;
        m->wanderTimer=120.f;allTicks(1);
        CHECK(sanity==100 && CatchCountThisFloor()==0 && m->active && m->x==7.70f);

        scene(0);posX=4.5f;posY=8.5f;
        for(int y=1;y<MAP_HEIGHT-1;y++)for(int x=1;x<MAP_WIDTH-1;x++)worldMap[y][x]=1;
        worldMap[8][4]=worldMap[8][5]=0;
        *m=(Monster){.active=1,.x=4.7f,.y=8.5f,.suspTarget=-1,.wanderTimer=120.f};
        allTicks(1);CHECK(!m->active && sanity<100 && CatchCountThisFloor()==1);
        /* No legal far landing: stay gone, not a frozen attacker in the wall. */
        allTicks(150);CHECK(!m->active);
        for(int x=6;x<=19;x++)worldMap[8][x]=0;
        allTicks(150);
        CHECK(m->active && !Blocked(m->x,m->y) && Dist2(m->x,m->y,posX,posY)>=64.f &&
              CatchCountThisFloor()==1);
    }
}
int main(int argc,char **argv){
    if(argc==2 && !strcmp(argv[1],"--save-roundtrip"))return save_roundtrip();
    pursuit_tests(); blocked_door();relay_is_latched();training_and_tier();specialists();
    subcell_lure();auditory_cues();fresh_deadline();repeated_cues();last_known_retreat();contact();
    mimic_tell(0,0);mimic_tell(0,1);mimic_tell(1,0);
    extended_hearing();specialists_reappear();
    printf("Native hearing and attack routes: %d/%d passed\n",checks-failures,checks);
    return failures?1:0;
}
