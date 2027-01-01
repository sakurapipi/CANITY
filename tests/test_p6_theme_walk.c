/* Reuse the exact production-input movement witness; every test starts a
   normal run and generates the requested compact floor. Threats are disabled
   deliberately to separate structural/control affordance from combat. */
#define main previousWalkWitness
#include "test_p5_world_walk.c"
#undef main
#include "wallet.h"
#include "core_rng.h"
#include "tactical_tools.h"
#include "warden.h"
#include "spider.h"
#include "neutral.h"
#include "save.h"
#include "cell_meta.h"
static int roomChecks;
#define NEED(expr) do{roomChecks++;if(!(expr)){fprintf(stderr,"F%d room witness line %d: %s (xy %.2f,%.2f deck=%d hover=%d/%d prepared=%u spent=%d hatch=%d)\n",currentLevel,__LINE__,#expr,posX,posY,VHDeck((int)posX,(int)posY),hoverKind,hoverIndex,roomTheme.prepared,roomTheme.spent,hatchCount?hatches[0].state:-1);return 0;}}while(0)
static void clearActors(void){
    memset(monHunters,0,sizeof monHunters);memset(lightBeasts,0,sizeof lightBeasts);
    SpiderReset();WardenReset();ScavengerReset();CollectorReset();NeutralReset();
    parasite.active=0;
}
static int startTheme(int f,int kind){
    const int seed=310000+1000*f;
    currentState=STATE_MAIN_MENU;RunRngSeed((unsigned)seed);
    Config256SetSeedOverride(1,(unsigned)seed);rng_world_seed((unsigned)seed);
    LoopQueueStart(START_NORMAL,0);StartGame();if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    NEED(currentState==STATE_PLAYING&&runInProgress);
    currentLevel=f;air.span=36;air.phase=AIR_OUT;Config256SetSeedOverride(1,seed);GenerateLevel();
    NEED(VHCompactLayout()&&VerticalActive()&&hatchCount==1&&roomTheme.active&&roomTheme.theme==kind);
    clearActors();sanity=100;battery=100;stamina=100;travel=0;frames=0;waitn(6);
    return 1;
}
/* Choose a stance inside the generated room, not its hall/door mouth;
   still move via the real mouse/keyboard path and collision simulation. */
static int alignInside(float x,float y){
    const float rr[]={1.05f,.8f,1.38f,.52f,1.65f};
    float best=1e10f,ax=0,ay=0;int s=span();
    for(int q=0;q<5;q++)for(int j=0;j<32;j++){
        float ang=j*.19634954f,px=x-cosf(ang)*rr[q],py=y-sinf(ang)*rr[q];
        if(px<1||py<1||px>MAP_WIDTH-1||py>MAP_HEIGHT-1||rr[q]>INTERACT_RANGE-.1f)continue;
        int b=(int)py*MAP_WIDTH+(int)px;
        if(prev[b]<0||Blocked(px,py)||!RoomThemeContains(px,py)||VHDeck((int)px,(int)py)!=VHDeck((int)x,(int)y)||!HasLOS(px,py,x,y))continue;
        int cost=0;for(int u=b;u!=s;u=prev[u])cost++;
        float score=cost+fabsf(rr[q]-1.f)*.6f+.15f*hypotf(px-posX,py-posY);
        if(score<best){best=score;ax=px;ay=py;}
    }
    if(best>=1e9f||!approachMove(ax,ay))return 0;
    look(x,y);frame();look(x,y);frame();
    return RoomThemeContains(posX,posY);
}
static int control(int side){
    int idx=-1;for(int i=0;i<roomPropCount;i++)
        if(roomProps[i].active&&roomProps[i].kind==ROOMPROP_CONTROL_FIRST+roomTheme.theme*2+side)idx=i;
    NEED(idx>=0);
    NEED(alignInside(roomProps[idx].x,roomProps[idx].y));
    NEED(RoomThemeContains(posX,posY));NEED(hoverKind==3&&hoverIndex==idx);
    NEED(usekey(140));NEED(roomTheme.prepared&(1u<<side));return 1;
}
static int hatchApproach(void){
    NEED(alignInside(hatches[0].x,hatches[0].y));
    NEED(RoomThemeContains(posX,posY));
    NEED(VHDeck((int)posX,(int)posY)==VHDeck((int)hatches[0].x,(int)hatches[0].y));
    NEED(HasLOS(posX,posY,hatches[0].x,hatches[0].y));
    return 1;
}
static int beacon(void){
    NEED(startTheme(3,HATCH_POWER));NEED(control(0));NEED(control(1));
    NEED(hatchApproach());clearActors();battery=80;sanity=100;
    NEED(usekey(155));NEED(roomTheme.spent&&hatches[0].state==HATCH_FIRED);
    NEED(battery>=52.f&&battery<=55.01f);
    NEED(RoomThemeEventRemaining()>36.f&&RoomThemeEventRemaining()<=40.f&&RoomThemeFreeMapRemaining()>11.f);
    printf("F3 actual seeded room beacon: adopted=%d battery=%.2f reveal=%.2f freeMap=%.2f deck=%d walked=%.2f frames=%d\n",g_c256.floorSeed256,battery,RoomThemeEventRemaining(),RoomThemeFreeMapRemaining(),VHDeck((int)posX,(int)posY),travel,frames);
    return 1;
}
static int ward(void){
    NEED(startTheme(4,HATCH_WARD));NEED(hatchApproach());clearActors();WalletAddRun(200);
    int gold=WalletRun();sanity=40;NEED(!roomTheme.choice&&usekey(155));
    NEED(roomTheme.spent&&hatches[0].state==HATCH_FIRED&&WalletRun()==gold-80);
    NEED(sanity>=82.f&&sanity<=85.01f);NEED(fabsf(Env256F4SanityDrainMul()-.8f)<.001f&&Env256F4StabilizeRemaining()>26.f);
    printf("F4 actual seeded room stabilize: adopted=%d sanity=%.2f cost=%d remaining=%.2f deck=%d walked=%.2f frames=%d\n",g_c256.floorSeed256,sanity,gold-WalletRun(),Env256F4StabilizeRemaining(),VHDeck((int)posX,(int)posY),travel,frames);
    return 1;
}
static int covenant(void){
    NEED(startTheme(6,HATCH_HELL));NEED(control(1));NEED(hatchApproach());clearActors();
    NEED(Env256Covenant()==COV_NONE&&usekey(155));
    NEED(roomTheme.spent&&hatches[0].state==HATCH_FIRED&&Env256Covenant()==COV_DARK);
    NEED(fabsf(Env256CovenantFlashDrainMul()-1.30f)<.001f&&fabsf(Env256CovenantSanityDrainMul()-.75f)<.001f);
    NEED(!RoomThemeCanActivate(0,NULL,0));
    printf("F6 actual seeded covenant DARK: adopted=%d flashMul=%.2f sanityMul=%.2f deck=%d walked=%.2f frames=%d\n",g_c256.floorSeed256,Env256CovenantFlashDrainMul(),Env256CovenantSanityDrainMul(),VHDeck((int)posX,(int)posY),travel,frames);
    return 1;
}
static int heart(void){
    NEED(startTheme(7,HATCH_FLESH));NEED(control(0));NEED(control(1));NEED(hatchApproach());clearActors();
    throwSelected=1;bottles=2;int count=InventoryCount(1);
    NEED(count==2&&usekey(155));
    NEED(roomTheme.spent&&hatches[0].state==HATCH_FIRED&&InventoryCount(1)==count-1);
    NEED(RoomThemeEventKind()==HATCH_FLESH&&RoomThemeEventRemaining()>6.f&&RoomThemeEventRemaining()<=10.f);
    NEED(Env256F7HeartBpm()==72);
    printf("F7 actual seeded heart sacrifice: adopted=%d item=%d->%d remaining=%.2f bpm=%d deck=%d walked=%.2f frames=%d\n",g_c256.floorSeed256,count,InventoryCount(1),RoomThemeEventRemaining(),Env256F7HeartBpm(),VHDeck((int)posX,(int)posY),travel,frames);
    return 1;
}
int main(void){
    const char *profile=getenv("CANITY_DATA_DIR");if(!profile||!strstr(profile,"isolated-"))return 2;
    LoadSettings();ResetRunModeFlags();currentState=STATE_MAIN_MENU;
    int b=beacon(),w=ward(),c=covenant(),h=heart();
    printf("P6 actual generated themed-room witnesses %d/4; assertions=%d; combat deliberately cleared\n",b+w+c+h,roomChecks);
    return b+w+c+h!=4;
}

