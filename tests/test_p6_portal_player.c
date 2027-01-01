/* Real generated classic sockets, controlled actor/goal fixtures, native
   PlayerApplyMovement/AirTick/Update and disk save. No synthetic portals. */
#include "rc4_room_walk_helpers.h"
#include "airlock.h"
#include "station_combat_p6.h"
#include "player_tick.h"
#include "warden.h"
#include "spider.h"
#include "neutral.h"
#include "mimic.h"
#include "event_runtime.h"
static int tests,bad;
#define Q(expr) do{tests++;if(!(expr)){bad++;fprintf(stderr,"portal assertion %d line%d %s F%d phase%d atlas %.3f %.3f cabin %.3f %.3f yaw %.3f %.3f\n",tests,__LINE__,#expr,currentLevel,air.phase,posX,posY,air.x,air.y,dirX,dirY);return 0;}}while(0)
static void calm(void){
    memset(monHunters,0,sizeof monHunters);memset(lightBeasts,0,sizeof lightBeasts);
    WardenReset();SpiderReset();ScavengerReset();CollectorReset();NeutralReset();MimicReset();parasite.active=0;EventClearFloor();
}
static void yaw(float rad){dirX=cosf(rad);dirY=sinf(rad);ApplyFov();}
static int begin(int floor,unsigned seed,AirDoor *d){
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;runInProgress=0;
    Config256SetSeedOverride(1,seed);LoopQueueStart(START_NORMAL,0);StartGame();
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    Q(runInProgress&&currentState==STATE_PLAYING&&AirP6External());
    if(floor>1){
        currentLevel=floor;Config256SetSeedOverride(1,seed);GenerateLevel();
    }
    Q(AirGetDoor(floor>1,d));calm();
    sanity=SanityMax();battery=BatteryMax();stamina=StaminaMax();sprinting=0;hiddenIn=-1;cranking=0;
    memset(keys,0,sizeof keys);memset(keyPressed,0,sizeof keyPressed);
    if(floor==1){breakerOpen=1;fusesHeld=fusesNeeded;for(int i=0;i<70;i++){AirSyncGate(.02f);}Q(AirEntryOpening()==1.f);}
    return 1;
}
static void forward(float t){
    PlayerFrameInput input={1,0,1};PlayerApplyMovement(t,&input);
}
static int closef(float a,float b){return fabsf(a-b)<.016f;}
static int highE(void){
    AirDoor d;Q(begin(1,290019,&d));Q(d.nx==1);
    posX=d.x-.46f;posY=d.y-.10f;yaw(.17f);
    Q(!Blocked(posX,posY));float fx=dirX,fy=dirY,sp=PlayerMoveDistance(.34f,0);
    Q(sp*fx>.46f&&sp*fy<.4f);
    forward(.34f);
    Q(air.phase==AIR_ENTRY&&closef(air.x,1.f+sp*fx-.46f)&&closef(air.y,2.4f+sp*fy));
    Q(closef(dirX,fx)&&closef(dirY,fy)&&!Blocked(posX,posY));
    float u=air.x,v=air.y;float ax,ay;Q(AirP6PortalToMaze(d,u,v,&ax,&ay)&&closef(ax,d.x+u-1.f));
    printf("east high step %.3f -> u %.3f v %.3f yaw %.3f %.3f\n",sp,u,v,fx,fy);
    /* Actual retreat uses opposed input. No fixed .36m re-center. */
    air.x=1.40f;air.y=2.58f;fx=dirX;fy=dirY;sp=PlayerMoveDistance(.31f,1);
    keys[g_bindings[ACT_MOVE_BACK]]=1;AirTick(.31f);keys[g_bindings[ACT_MOVE_BACK]]=0;
    Q(air.phase==AIR_OUT&&closef(posX,d.x+.4f-sp*fx)&&closef(posY,d.y+.08f-sp*fy));
    Q(closef(dirX,fx)&&closef(dirY,fy)&&AirP6PlayerPositionClear(posX,posY));
    printf("east retreat fraction atlas %.3f %.3f depth %.3f\n",posX,posY,AirPortalDepth(d,posX,posY));return 1;
}
static int lowE(void){
    AirDoor d;Q(begin(1,290062,&d));posX=d.x-.28f;posY=d.y+.05f;yaw(0);
    Q(!Blocked(posX,posY));Update(.02f);Q(air.phase==AIR_OUT); /* old proximity auto-entry would fire */
    keys[g_bindings[ACT_MOVE_FWD]]=1;int frames=0;
    while(air.phase==AIR_OUT&&frames++<80){float x=posX;Update(.01f);if(air.phase==AIR_OUT)Q(posX>x);}
    keys[g_bindings[ACT_MOVE_FWD]]=0;
    Q(air.phase==AIR_ENTRY&&air.x>=1.f&&air.x<1.12f&&closef(air.y,2.55f)&&closef(dirX,1.f));
    float u=air.x,v=air.y;
    SaveGame();Q(g_saveState==1&&LoadSettings());ContinueRun();
    Q(runInProgress&&currentLevel==1&&air.phase==AIR_ENTRY&&closef(air.x,u)&&closef(air.y,v)&&closef(dirX,1.f));
    keys[g_bindings[ACT_MOVE_FWD]]=1;int n=0;while(air.x<1.24f&&n++<30)AirTick(.02f);keys[g_bindings[ACT_MOVE_FWD]]=0;
    Q(air.phase==AIR_ENTRY&&air.x>=1.24f);
    printf("east low steps %d residual %.4f, saved exact local pose and cleared sill\n",frames,u-1.f);return 1;
}
static int blockedMouth(void){
    AirDoor d;Q(begin(1,290105,&d));
    posX=d.x-.42f;posY=d.y;yaw(0);air.time=.40f;Q(AirEntryOpening()<1.f);
    forward(.60f);Q(air.phase==AIR_OUT&&AirPortalDepth(d,posX,posY)>=PLAYER_RADIUS-.01f&&!Blocked(posX,posY));
    for(int i=0;i<70;i++){AirSyncGate(.02f);}Q(AirEntryOpening()==1.f);
    posX=d.x-.42f;posY=d.y+.30f;yaw(0);Q(!Blocked(posX,posY));
    forward(.45f);Q(air.phase==AIR_OUT&&AirPortalDepth(d,posX,posY)>=0&&AirP6PlayerPositionClear(posX,posY));
    posX=d.x-.42f;posY=d.y;yaw(0);monHunters[0]=(Monster){0};monHunters[0].active=1;monHunters[0].x=d.x-.1f;monHunters[0].y=d.y;
    forward(.45f);Q(air.phase==AIR_OUT&&AirPortalDepth(d,posX,posY)>=0);
    calm();posX=d.x-1.42f;posY=d.y;yaw(0);Q(!Blocked(posX,posY));
    int x=(int)d.x,y=(int)d.y,wall=worldMap[y][x];worldMap[y][x]=1;forward(.57f);worldMap[y][x]=wall;
    Q(air.phase==AIR_OUT&&AirPortalDepth(d,posX,posY)>.20f&&AirP6PlayerPositionClear(posX,posY));
    printf("east corner/actor/solid sill reject, no tunneling\n");return 1;
}
static int retreatWithPursuer(void){
    AirDoor d;Q(begin(1,290277,&d));posX=d.x-.42f;posY=d.y;yaw(0);forward(.35f);
    Q(air.phase==AIR_ENTRY);
    /* Admit via the real AI doorway path, then move it inward by its
       actual local chase; its mirrored maze anchor is not a second enemy. */
    air.x=4.f;air.y=2.5f;monHunters[0]=(Monster){.active=1,.x=d.x-.259f,.y=d.y,.speed=2.f,.state=1};
    float ax=0,ay=0;int n=0;
    while(n++<100&&(!AirFollowerAt(0,&ax,&ay)||ax<2.f))AirTick(.02f);
    Q(AirFollowerAt(0,&ax,&ay)&&ax>=2.f);
    air.x=1.40f;air.y=2.5f;yaw(0);
    /* A distinct non-admitted actor actually occupying the exterior
       landing blocks retreat without displacing the admitted body. */
    monHunters[1]=(Monster){.active=1,.x=d.x-.35f,.y=d.y,.speed=1.f,.stun=2.f,.state=1};
    keys[g_bindings[ACT_MOVE_BACK]]=1;AirTick(.31f);keys[g_bindings[ACT_MOVE_BACK]]=0;
    Q(air.phase==AIR_ENTRY&&AirFollowerAt(0,NULL,NULL)&&monHunters[1].active);
    monHunters[1].active=0;
    AirFollowerAt(0,&ax,&ay);Q(ax>1.48f);
    keys[g_bindings[ACT_MOVE_BACK]]=1;AirTick(.36f);keys[g_bindings[ACT_MOVE_BACK]]=0;
    Q(air.phase==AIR_OUT&&AirP6PlayerPositionClear(posX,posY)&&!AirFollowerAt(0,NULL,NULL));
    Q(monHunters[0].active&&!Blocked(monHunters[0].x,monHunters[0].y)&&Dist2(posX,posY,monHunters[0].x,monHunters[0].y)>=.48f*.48f);
    printf("real pursuer admitted then transactional retreat; body %.3f from player after occupied-sill denial\n",
           sqrtf(Dist2(posX,posY,monHunters[0].x,monHunters[0].y)));
    return 1;
}
static int westArrival(int low){
    AirDoor d;Q(begin(2,low?290191:290148,&d));Q(d.nx==-1);
    air.phase=AIR_READY;air.x=5.5f;air.y=2.5f;AirAfterSwap();
    for(int i=0;i<65&&air.phase==AIR_OPEN;i++)AirTick(.02f);
    Q(air.phase==AIR_LEAVE);
    air.x=low?5.95f:5.65f;air.y=2.45f;yaw(.13f);
    float fx=dirX,fy=dirY,ux=air.x,uy=air.y,t=low?.03f:.32f;
    float sp=PlayerMoveDistance(t,1);Q(ux+sp*fx>6.f);
    keys[g_bindings[ACT_MOVE_FWD]]=1;AirTick(t);keys[g_bindings[ACT_MOVE_FWD]]=0;
    Q(air.phase==AIR_OUT&&closef(posX,d.x+ux+sp*fx-6.f)&&closef(posY,d.y+uy+sp*fy-2.5f));
    Q(closef(dirX,fx)&&closef(dirY,fy)&&AirP6PlayerPositionClear(posX,posY)&&g_saveState==1);
    float x=posX,y=posY;
    if(low){
        Q(AirPortalDepth(d,posX,posY)<PLAYER_RADIUS);
        Q(LoadSettings());ContinueRun();
        Q(runInProgress&&currentLevel==2&&air.phase==AIR_OUT&&AirP6PlayerPositionClear(posX,posY));
        Q(closef(posX,x)&&closef(posY,y)&&closef(dirX,fx)&&closef(dirY,fy));
        keys[g_bindings[ACT_MOVE_BACK]]=1;Update(.02f);keys[g_bindings[ACT_MOVE_BACK]]=0;
        Q(air.phase==AIR_OUT&&AirPortalDepth(d,posX,posY)>=-.001f&&AirP6PlayerPositionClear(posX,posY));
        keys[g_bindings[ACT_MOVE_FWD]]=1;int n=0;while(Blocked(posX,posY)&&n++<20)Update(.02f);keys[g_bindings[ACT_MOVE_FWD]]=0;
        Q(!Blocked(posX,posY)&&AirPortalDepth(d,posX,posY)>=PLAYER_RADIUS);
    }
    printf("west %s mapped %.3f %.3f yaw %.3f %.3f, %s\n",low?"low":"high",x,y,fx,fy,low?"saved/resumed exact":"saved legal");return 1;
}
static int blockedWest(void){
    AirDoor d;Q(begin(2,290234,&d));
    air.phase=AIR_READY;air.x=5.5f;air.y=2.5f;AirAfterSwap();
    for(int i=0;i<65&&air.phase==AIR_OPEN;i++)AirTick(.02f);
    Q(air.phase==AIR_LEAVE);
    air.x=5.68f;air.y=2.5f;yaw(0);monHunters[0]=(Monster){0};monHunters[0].active=1;monHunters[0].x=d.x+.35f;monHunters[0].y=d.y;
    keys[g_bindings[ACT_MOVE_FWD]]=1;AirTick(.32f);keys[g_bindings[ACT_MOVE_FWD]]=0;
    Q(air.phase==AIR_LEAVE&&air.x<=6.0001f&&fabsf(air.y-2.5f)<.01f);
    calm();keys[g_bindings[ACT_MOVE_FWD]]=1;AirTick(.34f);keys[g_bindings[ACT_MOVE_FWD]]=0;
    Q(air.phase==AIR_OUT&&AirP6PlayerPositionClear(posX,posY));printf("west occupied landing rejected then legal retry\n");return 1;
}
int main(void){
    const char *profile=getenv("CANITY_DATA_DIR");if(!profile||!strstr(profile,"isolated-"))return 2;
    (void)aim;(void)capture;
    LoadSettings();int n=highE()+lowE()+blockedMouth()+retreatWithPursuer()+westArrival(0)+westArrival(1)+blockedWest();
    printf("P6 swept player portal %d/7 paths; %d checks, %d failed\n",n,tests,bad);
    return n!=7||bad;
}



