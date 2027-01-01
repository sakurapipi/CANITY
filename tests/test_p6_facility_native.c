/* New actions on naturally generated modern facilities, real inventory,
   saved instance transactions, and arranged legal range edge fixtures. */
#define main base_rc3_entry
#include "test_rc3_256_native.c"
#undef main
#include "bench.h"
#include "airlock.h"
#include "vertical258.h"
#include "environment_p1_wire.h"
#include "environment_facility_p1.h"
#include "environment_effects_p1.h"
#include "lang.h"
static void tick(float time){while(time>0.0001f){float dt=fminf(time,.02f);Env256Tick(dt);time-=dt;}}
static void newfloor(int seed,int floor){
    ResetRunModeFlags();trainingMode=dailyMode=campaignMode=isEndlessRun=0;protocolRun.story=0;currentState=STATE_PLAYING;
    CanitySetRuleVersion(CANITY_RULES_256_RC1);Env256ResetRun();AirNewRun(1);VerticalNewRun(1);
    Config256ResetRun((unsigned)seed,55);g_c256.mapGenVersion=CANITY_MAPGEN_256_DENSE;
    currentLevel=floor;Config256SetSeedOverride(1,seed);GenerateLevel();hiddenIn=-1;
    memset(monHunters,0,sizeof monHunters);memset(lightBeasts,0,sizeof lightBeasts);ScavengerReset();WardenReset();SpiderReset();CollectorReset();
}
static int locate(EnvObjectKind kind,unsigned flag){
    for(int f=1;f<=6;f++)for(int s=0;s<100;s++){
        newfloor(61000+s*9+f,f);
        for(int i=0;i<Env256WorldObjectCount();i++){
            const EnvWorldObject *o=Env256WorldObjectAt(i);
            if(o->active&&o->kind==kind&&(!flag||(o->p1.flags&flag))){
                printf("natural fixture kind=%d floor=%d seed=%d id=%u\n",kind,f,roomSeedUsed,o->p1.stableId);return i;
            }
        }
    }return -1;
}
static void glass(void){
    int i=locate(ENV_OBJ_BROKEN_GLASS,P5_STONE);RC3_CHECK(i>=0,"generated glass with reserved stone");if(i<0)return;
    EnvWorldObject *o=EnvP1WorldObjectMutable(i);int cap=RunItemCap(1);bottles=cap;char txt[200];
    posX=o->x;posY=o->y;dirX=1;dirY=0;
    RC3_CHECK(Env256InteractObject(i,posX,posY,txt,sizeof txt)&&o->state==1&&o->p1.auxTime==1&&bottles==cap,"full pack clears hazard without losing stone");
    RC3_CHECK(Env256FindNearestObject(posX,posY,1.8f)==i,"pending glass remains focusable");
    RC3_CHECK(!Env256InteractObject(i,posX,posY,txt,sizeof txt)&&o->p1.auxTime==1,"full repeated request leaves reward");
    unsigned char wire[P1_ENV_MAX];int n=EnvP1CaptureInstances(wire,sizeof wire);RC3_CHECK(n>0&&EnvP1RestoreInstances(wire,n)&&o->p1.auxTime==1,"pending glass instance save+resume");
    bottles=cap-1;RC3_CHECK(Env256InteractObject(i,posX,posY,txt,sizeof txt)&&bottles==cap&&!o->p1.auxTime,"actual claim once");
    bottles=cap-1;RC3_CHECK(!Env256InteractObject(i,posX,posY,txt,sizeof txt)&&bottles==cap-1,"no repeated claim");
    n=EnvP1CaptureInstances(wire,sizeof wire);RC3_CHECK(n>0&&EnvP1RestoreInstances(wire,n)&&!o->p1.auxTime,"claimed remains empty on restore");
}
static int paidFac(int id){if(BenchHas(id))return 1;int p=BenchPrereqId(id);if(p>=0&&!paidFac(p))return 0;int old=WalletRun();return BenchTryBuy(id)==1&&WalletRun()==old-BenchNodeCost(id);}
static void chain(void){
    int i=locate(ENV_OBJ_IRON_CHAIN,P5_EPOCH);RC3_CHECK(i>=0,"generated P5 chain");if(i<0)return;
    EnvWorldObject *o=EnvP1WorldObjectMutable(i);const float x=o->x,y=o->y;char txt[160];
    posX=x;posY=y;dirX=1;dirY=0;EnvP1EffectsReset();EnvP1EffectsTick(.01f);
    SoundEventResetStats();RC3_CHECK(Env256InteractObject(i,x,y,txt,sizeof txt)&&o->timer==3.5f&&o->p1.hold>0,"chain 3.5s armed at trigger");
    EnvP1EffectsReset();posX=x+.02f;EnvP1EffectsTick(.01f);posX=x;EnvP1EffectsTick(.01f);
    RC3_CHECK(o->state==1&&o->timer==3.5f&&!SoundEventTotalEmitted(),"armer turns/moves locally without early ring");
    tick(3.4f);RC3_CHECK(o->state==1&&o->timer>0,"not before 3.5s");
    tick(.11f);RC3_CHECK(o->state==0&&o->cooldown>11.8f&&SoundEventTotalEmitted()==1,"one timed sound");
    RC3_CHECK(!EnvP1HitFixture(i,x,y)&&SoundEventTotalEmitted()==1,"same-frame impact cannot double ring");
    tick(12.1f);RC3_CHECK(Env256InteractObject(i,x,y,txt,sizeof txt),"re-arm after cooldown");
    SoundEventResetStats();monHunters[0]=(Monster){.active=1,.x=x,.y=y};EnvP1EffectsTick(.01f);
    monHunters[0].x=x+.01f;EnvP1EffectsTick(.01f);
    /* Arrange an actor entering from an adjacent valid point rather than spawn
       directly into contact, which intentionally never counts as movement. */
    float bx=0,by=0;int found=0;
    for(int d=0;d<16&&!found;d++){float ax=x+.85f*cosf(d*.392699f),ay=y+.85f*sinf(d*.392699f);if(!Blocked(ax,ay)&&HasLOS(ax,ay,x,y)&&VerticalContact(ax,ay,x,y)){bx=ax;by=ay;found=1;}}
    RC3_CHECK(found,"open chain approach");
    if(found){monHunters[0].x=bx;monHunters[0].y=by;EnvP1EffectsTick(.01f);monHunters[0].x=x;monHunters[0].y=y;EnvP1EffectsTick(.01f);
       RC3_CHECK(!o->state&&SoundEventTotalEmitted()==1,"monster contact triggers one armed chain");
       tick(3.5f);RC3_CHECK(SoundEventTotalEmitted()==1,"old timer cannot replay after contact");}
}
static void magnet(void){
    int i=locate(ENV_OBJ_MECH_CLOCK,P5_EPOCH);RC3_CHECK(i>=0,"generated mechanical clock");if(i<0)return;
    EnvWorldObject *o=EnvP1WorldObjectMutable(i);
    /* Arrange the generated fixture on legal single-deck flat open floor. */
    VerticalNewRun(0);memset(worldMap,0,sizeof worldMap);
    for(int z=0;z<MAP_WIDTH;z++){worldMap[0][z]=worldMap[MAP_HEIGHT-1][z]=worldMap[z][0]=worldMap[z][MAP_WIDTH-1]=1;}
    for(int j=0;j<Env256WorldObjectCount();j++)if(j!=i)EnvP1WorldObjectMutable(j)->active=0;
    o->x=18.5f;o->y=18.5f;dirX=1;dirY=0;posY=o->y;BenchResetRun();trainingMode=1;WalletAddRun(50000);
    for(int j=0;j<4;j++){
        if(j==2)RC3_CHECK(paidFac(BENCH_MAGNET_REEL),"paid real magnet reel");
        float edge[]={4.99f,5.01f,5.99f,6.01f};posX=o->x-edge[j];o->state=0;o->timer=o->cooldown=0;
        tactical.inventory[TOOL_TETHER]=1;SoundEventResetStats();
        int ok=TacticalTryUse(TOOL_FIRST_ITEM+TOOL_TETHER,.5f);
        RC3_CHECK(ok==!(j&1)&&tactical.inventory[TOOL_TETHER]==(j&1),"distance boundary and inventory only on hit");
        if(ok)RC3_CHECK(o->cooldown==10&&o->timer==0&&SoundEventTotalEmitted()==1,"magnet clock rings immediately once");
    }
    posX=o->x-4;worldMap[18][16]=1;o->cooldown=0;tactical.inventory[TOOL_TETHER]=1;
    RC3_CHECK(!TacticalTryUse(TOOL_FIRST_ITEM+TOOL_TETHER,.5f)&&tactical.inventory[TOOL_TETHER]==1,"magnet cannot cross wall");
}
int main(void){glass();chain();magnet();printf("P6 facilities %d passed/%d failed\n",g_checks-g_fails,g_fails);return !!g_fails;}
