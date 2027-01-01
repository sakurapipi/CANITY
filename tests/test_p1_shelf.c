/* T04/T08 preregistered cohort: 2600400 + 8*round + floor for 25 rounds
   x F1..F8 (200). First 15 rounds x F1..F7 = 105 shelf trials, no substitution.
   Motion per waypoint uses production PlayerApplyMovement, followed by a real
   held bound action via Update. No direct reposition for shelf or goal checks. */
#include "game.h"
#include "environment_256.h"
#include "env_shelf260.h"
#include "config_256.h"
#include "room_theme.h"
#include "hatch.h"
#include "protocol.h"
#include "entity.h"
#include "control_effect.h"
#include "lang.h"
#include "airlock.h"
#include "core_rng.h"
#include "state.h"
#include "loop_api.h"
#include "loop_private.h"
#include "player_api.h"
#include "player_tick.h"
#include "world_api.h"
#include "tactical_256.h"
#include "interaction.h"
#include "spatial_anchor.h"
#include "event_runtime.h"
#include "present_api.h"
#include "render.h"
#include "save.h"
#include <stdlib.h>
#include <stdio.h>
void __wrap_PlatShowCursor(int v){(void)v;}void __wrap_PlatSetCapture(int v){(void)v;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}int __wrap_PlatFocused(void){return 1;}
enum{N=MAP_WIDTH*MAP_HEIGHT};static int pre[N],q[N],steps,errors,counts[6],lowDensity,attempts,success,walked,fall,dupe,charge,blockedInterrupt;
static int dir[8][2]={{1,0},{0,1},{-1,0},{0,-1},{1,1},{-1,1},{-1,-1},{1,-1}};
static void flood(void){
    int a=(int)posX,b=(int)posY,head=0,tail=0;for(int i=0;i<N;i++)pre[i]=-1;
    if(a<0||b<0||a>=MAP_WIDTH||b>=MAP_HEIGHT)return;
    int first=b*MAP_WIDTH+a;pre[first]=first;q[tail++]=first;
    while(head<tail){int n=q[head++],x=n%MAP_WIDTH,y=n/MAP_WIDTH;
        for(int k=0;k<4;k++){
            a=x+dir[k][0];b=y+dir[k][1];int j=b*MAP_WIDTH+a;
            if(a<1||b<1||a>=MAP_WIDTH-1||b>=MAP_HEIGHT-1||pre[j]>=0||Blocked(a+.5f,b+.5f)||
               Env256MovementSegmentBlocked(x+.5f,y+.5f,a+.5f,b+.5f))continue;
            pre[j]=n;q[tail++]=j;
        }
    }
}
static int entryCues,enteredHides,collected[6],webInterruptions,failedSpend;
static int useReach(float x,float y,float radius){
    for(int b=(int)y-2;b<=(int)y+2;b++)for(int a=(int)x-2;a<=(int)x+2;a++){
        if(a<0||b<0||a>=MAP_WIDTH||b>=MAP_HEIGHT||pre[b*MAP_WIDTH+a]<0)continue;
        if(Dist2(x,y,a+.5f,b+.5f)<=radius*radius&&HasLOS(a+.5f,b+.5f,x,y))return 1;
    }return 0;
}
static int route(const char*stage,int seed){
    flood();int bad=0;
    if(!useReach(exitX,exitY,.81f))bad|=1;
    if(breaker.active&&!useReach(breaker.x,breaker.y,1.45f))bad|=2;
    for(int i=0;i<containerCount;i++)if(containers[i].active&&containers[i].content==1&&!RoomThemeVaultChest(i)&&
        !useReach(containers[i].x,containers[i].y,1.45f))bad|=4;
    for(int j=0;j<grid257.count;j++)if(!useReach(grid257.panel[j].x,grid257.panel[j].y,1.55f))bad|=8;
    if(bad){printf("ROUTEFAIL seed=%d f=%d state=%s mask=%d exit=%.2f,%.2f\n",seed,currentLevel,stage,bad,exitX,exitY);errors++;}
    return !bad;
}
static int walkTo(int n){
    int path[N],len=0;
    while(n>=0&&pre[n]!=n&&len<N){path[len++]=n;n=pre[n];}
    if(n<0||len==N)return 0;
    while(len){n=path[--len];float x=n%MAP_WIDTH+.5f,y=n/MAP_WIDTH+.5f;
        PlayerFrameInput v={.forward=1,.moving=1};
        int done=0;for(int tick=0;tick<140;tick++){
            float dx=x-posX,dy=y-posY,d=hypotf(dx,dy);if(d<.04f){done=1;break;}
            dirX=dx/d;dirY=dy/d;float sp=PlayerMoveDistance(.03f,0);
            if(!(sp>.0001f))return 0;
            PlayerApplyMovement(fminf(.03f,.03f*d/sp),&v);
        }if(!done)return 0;steps++;
    }return 1;
}
static void claimSample(const EnvWorldObject*o){
    int type=o->p1.reward,ref=o->p1.choice-1,key=g_bindings[ACT_INTERACT],hide=type==SHELF_HIDE;
    if(ref<0||(!hide && type!=SHELF_CACHE&&type!=SHELF_SUPPLY)||(hide?enteredHides:collected[type]))return;
    float x=hide?hideSpots[ref].x:containers[ref].x,y=hide?hideSpots[ref].y:containers[ref].y;
    for(int k=0;k<8;k++){
        int a=(int)x+dir[k][0],b=(int)y+dir[k][1],j=b*MAP_WIDTH+a;
        if(a<1||a>=MAP_WIDTH-1||b<1||b>=MAP_HEIGHT-1||Dist2(a+.5f,b+.5f,x,y)>1.45f*1.45f)continue;
        flood();if(pre[j]<0||!walkTo(j))continue;
        float d=hypotf(x-posX,y-posY);dirX=(x-posX)/d;dirY=(y-posY)/d;ApplyFov();InteractionRefreshTargets();
        if(hide){if(hoverKind==1||!InteractionCanFocus(ANCHOR_HIDESPOT,ref,x,y,1.2f,.35f))continue;}
        else if(hoverKind!=1||hoverIndex!=ref)continue;
        keys[key]=keyPressed[key]=0;Update(.02f);keys[key]=keyPressed[key]=1;Update(.02f);keyPressed[key]=0;
        if(hide){
            keys[key]=0;Update(.02f);if(hiddenIn!=ref)continue;
            keys[key]=keyPressed[key]=1;Update(.02f);keys[key]=keyPressed[key]=0;Update(.02f);
            if(hiddenIn<0&&!Blocked(posX,posY))enteredHides++;else errors++;
        }else{
            for(int n=0;n<310&&!containers[ref].searched;n++)Update(.02f);
            keys[key]=0;Update(.02f);if(!containers[ref].searched)continue;
            /* Re-aim at the same spent drawer. It cannot dispense twice. */
            InteractionRefreshTargets();if(hoverKind==1&&hoverIndex==ref)errors++;
            else collected[type]++;
        }break;
    }
}
static int operate(int ix,int seed){
    const EnvWorldObject*o=Env256WorldObjectAt(ix);int tried=0,ctrl=0;char abortReason[140]="";float ss=sanity;float t0=stamina,ox=o->x,oy=o->y;
    for(int k=0;k<8;k++){
        int a=(int)o->x+dir[k][0],b=(int)o->y+dir[k][1],j=b*MAP_WIDTH+a;
        if(a<1||b<1||a>=MAP_WIDTH-1||b>=MAP_HEIGHT-1)continue;
        const char *why;float x,y;
        if(!EnvP1ShelfPreview(ix,a+.5f,b+.5f,&x,&y,&why))continue;
        flood();if(pre[j]<0||!walkTo(j))continue;
        float d=hypotf(o->x-posX,o->y-posY);dirX=(o->x-posX)/d;dirY=(o->y-posY)/d;ApplyFov();InteractionRefreshTargets();
        if(hoverKind||Env256FindNearestObject(posX,posY,1.8f)!=ix)continue;
        if(!EnvP1ShelfPreview(ix,posX,posY,&x,&y,&why))continue;
        int key=g_bindings[ACT_INTERACT];keys[key]=keyPressed[key]=1;Update(.02f);keyPressed[key]=0;
        if(!Tact256EnvActive()){keys[key]=0;Update(.02f);continue;}
        tried=1;
        if(!blockedInterrupt){
            Monster old=monHunters[0];monHunters[0].x=x;monHunters[0].y=y;monHunters[0].active=1;
            float st=stamina;Tact256EnvTick(.15f);monHunters[0]=old;
            if(Tact256EnvActive()||stamina!=st||o->state)errors++;else blockedInterrupt=1;
            keys[key]=0;Update(.02f);keys[key]=keyPressed[key]=1;Update(.02f);keyPressed[key]=0;
        }
        float start=stamina;
        for(int tick=0;tick<110&&!o->state&&Tact256EnvActive();tick++)Update(.02f);
        keys[key]=0;
        if(o->state){
            float cost=start-stamina;if(cost<14.5f||cost>15.5f)charge++;
            float old=stamina;int reward=o->p1.reward,ref=o->p1.choice-1;
            char msg[96]={0};if(EnvP1ShelfCommit(ix,posX,posY,x,y,msg,sizeof msg)||old!=stamina)dupe++;
            if(hypotf(o->x-ox,o->y-oy)<.95f||hypotf(o->x-ox,o->y-oy)>1.2f)errors++;
            if((reward==SHELF_CACHE||reward==SHELF_SUPPLY)&&(ref<0||ref>=containerCount||!containers[ref].active))errors++;
            if(reward==SHELF_HIDE&&(ref<0||ref>=hideSpotCount||!hideSpots[ref].active))errors++;
            if(reward>=1&&reward<=5)counts[reward]++;else errors++;
            walked++;claimSample(o);return 1;
        }
        ctrl=(int)ControlCurrent();snprintf(abortReason,sizeof abortReason,"%s",pickupMsg?pickupMsg:"NO HUD TEXT");
        Update(.02f);
    }
    if(t0-stamina>.01f){failedSpend++;errors++;}
    if(ctrl==CTRL_SPIDER_WEB&&strstr(abortReason,Tr("BREAK FREE BEFORE PRYING","先挣脱控制再操作")))webInterruptions++;

    printf("SHELFFAIL s=%d F%d ix=%d pos=%.2f,%.2f mask=%x ranHold=%d hover=%d ctrl=%d sanityLoss=%.2f cost=%.2f firstAbort=%s lastHUD=%s\n",seed,currentLevel,ix,posX,posY,o->p1.flags,tried,hoverKind,ctrl,ss-sanity,t0-stamina,abortReason,pickupMsg?pickupMsg:"-");return 0;
}
int main(void){
    if(!getenv("CANITY_DATA_DIR")||g_hwnd)return 2;
    setvbuf(stdout,NULL,_IOLBF,0);
    ResetRunModeFlags();LoopQueueStart(START_NORMAL,0);StartGame();if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    if(currentState!=STATE_PLAYING)return 3;
    int legacy=getenv("CANITY_P4_LAYOUT")!=NULL;
    if(legacy)EnvP5RestoreOldGeneration();
    int min=999,max=0,restored=0,controllers=0,safeDenials=0,closures=0,closedPanels=0;
    int rounds=25;const char *probe=getenv("CANITY_SHELF_SHORT_PROBE");if(probe)rounds=atoi(probe);
    for(int r=0;r<rounds;r++)for(int f=1;f<=8;f++){
        int seed=2600400+8*r+f;currentLevel=f;Config256SetSeedOverride(1,(unsigned)seed);
        GenerateLevel();if(EnvP5Generation()==legacy)errors++;Config256SetSeedOverride(0,0);stamina=100;sanity=100;
        int size=Env256WorldObjectCount(),ix=-1;
        for(int i=0;i<size;i++){const EnvWorldObject *c=Env256WorldObjectAt(i);
            int k=c->kind;if((k==ENV_OBJ_MINE_CART||k==ENV_OBJ_MOVABLE_SHELF||k==ENV_OBJ_LIGHT_SWITCH||
                k==ENV_OBJ_STEAM_VALVE||k==ENV_OBJ_METAL_PIPE||k==ENV_OBJ_IRON_CHAIN||k==ENV_OBJ_SERVICE_CAB||
                k==ENV_OBJ_MECH_CLOCK||k==ENV_OBJ_EMERG_GEN)&&Dist2(c->x,c->y,posX,posY)<=36.f&&HasLOS(posX,posY,c->x,c->y)){entryCues++;break;}
        }
        if(size<min)min=size;
        if(size>max)max=size;
        if(size<10||size>16)lowDensity++;
        for(int i=0;i<size;i++)if(Env256WorldObjectAt(i)->kind==ENV_OBJ_MOVABLE_SHELF)ix=i;
        route("initial",seed);
        if(r<15&&f<=7){
            attempts++;if(ix>=0&&operate(ix,seed))success++;
            else if(ix<0)printf("MISSING s=%d f=%d n=%d\n",seed,f,size);
        }else if(ix>=0)operate(ix,seed);
        route("after push",seed);
        if(f==8){char msg[96];EnvF8ControlKind relay=(EnvF8ControlKind)(F8_CTRL_POWER+r%3);
            int once=Env256F8TriggerController(relay,msg,sizeof msg);
            if(!once && relay==F8_CTRL_LOCKDOWN && msg[0] && Env256F8UsedController()==F8_CTRL_NONE){
                /* Refusing an unsafe lockdown lane is the intended contract.
                   A stale/partial debit is not: another relay must still work. */
                relay=F8_CTRL_POWER;safeDenials++;once=Env256F8TriggerController(relay,msg,sizeof msg);
            }
            if(!once||Env256F8UsedController()!=relay||Env256F8TriggerController(relay==F8_CTRL_LURE?F8_CTRL_POWER:F8_CTRL_LURE,msg,sizeof msg))errors++;
            else controllers++;
        }
        EnvWorldObject *sh=NULL;
        for(int i=0;i<size;i++)if(Env256WorldObjectAt(i)->kind==ENV_OBJ_ROLL_SHUTTER)sh=EnvP1WorldObjectMutable(i);
        if(sh){sh->state=1;sh->timer=8;route("temporarily sealed",seed);Env256Tick(8.1f);}
        /* Differential obstacle-state proof. Actual runtime collision registry,
           not an approximate navigation bitmap. Snapshot only optional obstacle
           timers; no spawn/goal/actor movement or save data edits. */
        for(int k=0;k<size;k++){
            EnvWorldObject *fx=EnvP1WorldObjectMutable(k);
            if(fx->kind==ENV_OBJ_HANGING_CARGO){int before=fx->state;float t=fx->timer;
                fx->state=2;fx->timer=8;route("fallen cargo",seed);closures++;
                fx->state=before;fx->timer=t;
            }else if(fx->kind==ENV_OBJ_DECAYED_PLANK||(fx->kind==ENV_OBJ_ACCESS_DOOR&&fx->p1.variant==0)){
                int before=fx->state;fx->state=0;route("intact optional gate",seed);
                fx->state=1;route("opened optional gate",seed);fx->state=before;closedPanels++;
            }
        }
        route("after release",seed);
        const EnvWorldObject *o=Env256WorldObjectAt(ix);float x=o?o->x:0,y=o?o->y:0;
        unsigned id=o?o->p1.stableId:0;int reward=o?o->p1.reward:0,choice=o?o->p1.choice:0,state=o?o->state:0;
        int disk=!getenv("CANITY_SHELF_SKIP_DISK_PROBE");
        if(disk){
            SaveGame();if(g_saveState!=1){printf("save refused %d\n",seed);errors++;continue;}
            currentState=STATE_MAIN_MENU;runInProgress=0;LoadSettings();ContinueRun();
            const EnvWorldObject*z=NULL;for(int i=0;i<Env256WorldObjectCount();i++)if(Env256WorldObjectAt(i)->p1.stableId==id)z=Env256WorldObjectAt(i);
            if(currentLevel!=f||!EnvP1FloorActive()||Env256WorldObjectCount()!=size||
               (id&&(!z||z->kind!=ENV_OBJ_MOVABLE_SHELF||z->state!=state||z->p1.reward!=reward||z->p1.choice!=choice||Dist2(x,y,z->x,z->y)>.0001f))){
                errors++;printf("RESTOREFAIL seed=%d f=%d expected=%d actual=%d\n",seed,f,size,Env256WorldObjectCount());
            }else restored++;
            route("disk continue",seed);
        }
        printf("row=%d floor=%d seed=%d points=%d shelf=%d moved=%d reward=%d errors=%d\n",r,f,seed,size,ix>=0,state,reward,errors);
    }
    printf("T04 %d/%d T08 maps=%d density=%d..%d exceptions=%d realE=%d walkedCells=%d midholdBlock=%d badCosts=%d duplicates=%d diskRestores=%d F8exclusive=%d safeRefusals=%d webInterruptions=%d failedSpend=%d entryCues=%d claimedCache=%d claimedSupply=%d enteredHide=%d rewards=%d/%d/%d/%d/%d debris=%d gatePairs=%d errors=%d\n",success,attempts,rounds*8,min,max,lowDensity,walked,steps,blockedInterrupt,charge,dupe,restored,controllers,safeDenials,webInterruptions,failedSpend,entryCues,collected[SHELF_CACHE],collected[SHELF_SUPPLY],enteredHides,counts[1],counts[2],counts[3],counts[4],counts[5],closures,closedPanels,errors);
    return errors||charge||dupe||fall||(attempts==105&&(success<103||!enteredHides||(legacy?(!collected[SHELF_CACHE]||!collected[SHELF_SUPPLY]||!counts[SHELF_PLATE]):(counts[SHELF_PLATE]||!counts[SHELF_SHORTCUT]))));
}
