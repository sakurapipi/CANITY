/* Headless native probe: same AI, embedded geometry and vertex path as the player.
 * Link in place of src/render.c. No window, preferences, save or audio endpoint. */
#include "../src/render.c"
#include "difficulty.h"
#include "core_rng.h"
#include "sound_event.h"
#include "sound_propagation.h"
#include <float.h>
extern void SpiderDebugPlace(float x,float y); /* existing native fixture */
static int checks,bad;
#define EXPECT(x) do { ++checks; if(!(x)){++bad;fprintf(stderr,"FAIL line %d %s\n",__LINE__,#x);} }while(0)
static void arena(int tier) {
    for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++)
        worldMap[y][x]=(x==0||y==0||x==MAP_WIDTH-1||y==MAP_HEIGHT-1);
    memset(monHunters,0,sizeof monHunters);roomPropCount=0;
    SoundPropReset();SuspicionReset();EvolutionResetFloor();SpiderReset();ControlReset();
    currentLevel=1;levelEvent=-1;trainingMode=0;currentState=STATE_PLAYING;
    hiddenIn=-1;playerInSafe=0;breakerOpen=0;monsterMuted=1;modSpeedMul=modNoiseMul=1;
    posX=12.5f;posY=12.5f;dirX=1;dirY=0;sanity=stamina=100;g_timeSec=7;clock3=7;
    ThreatTierRestore(1,tier,tier*4.f);memset(creatureGaits,0,sizeof creatureGaits);
}
static void hunters(void){
    void (*update[])(float)={UpdateMonster,UpdateMonster2,UpdateMonster3};
    EXPECT(MONSTER_SIGHT==0 && MONSTER_SIGHT_DARK==0);
    for(int tier=0;tier<4;tier++)for(int lamp=0;lamp<2;lamp++)for(int i=0;i<3;i++){
        arena(tier);flashlightOn=lamp;battery=80;
        Monster *m=&monHunters[i];m->active=1;m->x=m->prevX=14.9f;m->y=m->prevY=12.5f;
        m->suspTarget=-1;m->wanderTimer=60;m->growlTimer=60;m->facing=3.14159f;
        EXPECT(HasLOS(posX,posY,m->x,m->y));
        for(int k=0;k<120;k++)update[i](1.f/120);
        EXPECT(m->state!=1 && m->sightHold==0 && m->suspTarget<0);
        SoundEvent noise={0};noise.kind=SK_IMPACT;noise.x=m->x+1;noise.y=m->y;
        noise.strength=95;noise.sourceEntityId=-1;SoundEmit(&noise);
        for(int k=0;k<12;k++){SuspicionTick(1.f/120);EvolutionTick(1.f/120);update[i](1.f/120);}
        EXPECT(m->state==1 && m->sightHold==0);
    }
}
static void feet(float *out){
    vertCount=0;sceneFailed=0;
    actor3(7,EVO_SPIDER,SpiderX(),SpiderY(),3.14159f,0,.5f,.87f,0);
    EXPECT(!sceneFailed && vertCount>0);
    const VolPiece *fig=figures[7+10*CurrentRunThreatTier()];
    int start=vertCount;for(int j=0;j<10;j++)if(fig[j].part)start-=(int)fig[j].part->nf*3;
    EXPECT(start>=0);
    for(int j=0;j<10;j++){
        const VolPart *p=fig[j].part;if(!p)continue;
        out[j]=FLT_MAX;
        for(unsigned v=0;v<p->nf*3;v++)out[j]=fminf(out[j],verts[start++].p.z);
    }
}
static void spider(void){
    const float waits[]={1.28f,.8f,.6f},holds[]={3.75f,5.f,6.f},dt=.01f;
    for(int d=0;d<3;d++)for(int t=0;t<4;t++){
        arena(t);difficulty=d;SpiderDebugPlace(14.5f,12.5f);
        float rest[10]={0},raised[10]={0};feet(rest);
        SpiderTick(dt);EXPECT(SpiderState()==SPIDER_AIM);
        int n=0,photo=0;
        while(SpiderState()==SPIDER_AIM && n<150){
            SpiderTick(dt);n++;
            if(!photo && SpiderForelegLift()>.99f){feet(raised);photo=1;}
        }
        EXPECT(photo && fabsf(n*dt-waits[d])<.011f);
        EXPECT(raised[2]>rest[2]+.12f && raised[6]>rest[6]+.12f);
        EXPECT(fabsf(raised[5]-rest[5])<.001f && fabsf(raised[9]-rest[9])<.001f);
        SpiderTick(dt);EXPECT(ControlCurrent()==CTRL_SPIDER_WEB && fabsf(ControlTimeLeft()-holds[d])<.001f);
        EXPECT(fabsf(sanity-100)<.001f);
        for(int j=0;j<20;j++)SpiderTick(dt);
        EXPECT(SpiderForelegLift()==0);
        printf("difficulty %d tier %d: reaction %.2f hold %.2f feet +%.3f/+%.3f world units\n",
               d,t+1,n*dt,holds[d],raised[2]-rest[2],raised[6]-rest[6]);
        arena(t);difficulty=d;SpiderDebugPlace(14.5f,12.5f);SpiderTick(dt);SpiderTick(.25f);
        worldMap[12][13]=1;SpiderTick(dt);
        EXPECT(SpiderState()==SPIDER_COOLDOWN && !ControlActive());
        for(int k=0;k<18;k++)SpiderTick(dt);
        EXPECT(!ControlActive() && SpiderForelegLift()==0);
    }
}
static void facing(void){
    arena(0);
    float h=initialFacing3(4,14.5f,12.5f),p=0,s=1;
    ArtGaitSample(EVO_COLLECTOR,14.5f,12.5f,&h,&p,&s);
    const float idle=h;posY+=1.f;dirY=-1;dirX=0;
    g_timeSec+=.1;h=initialFacing3(4,14.5f,12.5f);s=1;
    ArtGaitSample(EVO_COLLECTOR,14.5f,12.5f,&h,&p,&s);
    EXPECT(fabsf(h-idle)<.001f);
    for(int n=1;n<=40;n++){g_timeSec+=.025;s=1;ArtGaitSample(EVO_COLLECTOR,14.5f,12.5f+.03f*n,&h,&p,&s);}
    EXPECT(fabsf(h-1.570796f)<.02f);
    leeches[0].x=10.5f;leeches[0].y=13.5f;leechTrack3[0].valid=0;(void)leechFacing3(0);
    leeches[0].x+=.1f;EXPECT(fabsf(leechFacing3(0))<.001f);posX=7;posY=8;EXPECT(fabsf(leechFacing3(0))<.001f);
}
int main(void){
    if(!load3()){fputs("embedded creature geometry unavailable\n",stderr);return 2;}
    hunters();spider();facing();free(verts);
    printf("renewal native creature rules/mesh: %d/%d passed\n",checks-bad,checks);
    return bad?1:0;
}
