/* Real generated F4 routes and remaining-objective discoverability.
   Test profile must be isolated. No player save is required or accessed.
   The captured F4 seed is included alongside other seeds and both layout markers.
   Link this test to the normal native game object set with
   --wrap=PlatFocused --wrap=PlatShowCursor --wrap=PlatSetCapture
   --wrap=PlatSetCursorPos plus gdi32, user32 and winmm.
   Run in an empty isolated CANITY_DATA_DIR with CANITY_DATA_DIR_AUTO=0. */
#include "rc4_room_walk_helpers.h"
#include "airlock.h"
#include "spatial_anchor.h"
#include "lockbox.h"
#include "wallet.h"
#include "entity.h"
#include "warden.h"
#include "mimic.h"
#include "spider.h"
#include "event_runtime.h"
#include "system_256.h"
static int checks,fail,complete,overloads;
#define CHECK(c) do{checks++;if(!(c)){fprintf(stderr,"FAIL seed=%d mapgen=%d line=%d %s\n",g_c256.floorSeed256,g_c256.mapGenVersion,__LINE__,#c);fail++;}}while(0)
static int dist[MAP_HEIGHT*MAP_WIDTH];
static void reach(float x,float y){
    enum{N=MAP_WIDTH*MAP_HEIGHT};int q[N],head=0,tail=0;
    memset(dist,-1,sizeof dist);if(Blocked(x,y))return;
    int start=(int)y*MAP_WIDTH+(int)x;q[tail++]=start;dist[start]=0;
    static const int dx[4]={1,0,-1,0},dy[4]={0,1,0,-1};
    while(head<tail){int i=q[head++],cx=i%MAP_WIDTH,cy=i/MAP_WIDTH;
        for(int k=0;k<4;k++){int a=cx+dx[k],b=cy+dy[k],j=b*MAP_WIDTH+a;
            if(a<1||b<1||a>=MAP_WIDTH-1||b>=MAP_HEIGHT-1||dist[j]>=0||Blocked(a+.5f,b+.5f))continue;
            int legal=1;for(int t=1;t<10;t++)if(Blocked(cx+.5f+(a-cx)*t*.1f,cy+.5f+(b-cy)*t*.1f))legal=0;
            if(legal){dist[j]=dist[i]+1;q[tail++]=j;}
        }
    }
}
static int approach(int i){
    const Container *c=&containers[i];const SpatialAnchor *a=SpatialAnchorFind(ANCHOR_CONTAINER,i);
    for(int y=(int)c->y-1;y<=(int)c->y+1;y++)for(int x=(int)c->x-1;x<=(int)c->x+1;x++){
        if(x<1||y<1||x>=MAP_WIDTH-1||y>=MAP_HEIGHT-1||dist[y*MAP_WIDTH+x]<0)continue;
        float px=x+.5f,py=y+.5f;
        if(a&&a->recess && Dist2(px,py,a->approachX,a->approachY)>.001f)continue;
        float dx=c->x-px,dy=c->y-py,d=hypotf(dx,dy);
        if(d<.001f){if(a){dx=-cosf(a->yawDeg*.0174533f);dy=-sinf(a->yawDeg*.0174533f);}else dx=1.f;d=1.f;}
        posX=px;posY=py;dirX=dx/d;dirY=dy/d;planeX=-dirY*.66f;planeY=dirX*.66f;
        InteractionRefreshTargets();if(hoverKind==1&&hoverIndex==i)return 1;
    }
    return 0;
}
static void quiet(void){
    memset(monHunters,0,sizeof monHunters);memset(lightBeasts,0,sizeof lightBeasts);
    WardenReset();SpiderReset();CollectorReset();ScavengerReset();MimicReset();
    sanity=SanityMax();flashTime=0;hiddenIn=-1;LoopClearInputEdges();
}
static int setup(unsigned seed,int marker){
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;runInProgress=0;
    LoopQueueStart(START_NORMAL,0);StartGame();if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    if(currentState!=STATE_PLAYING)return 0;
    currentLevel=4;CanitySetRuleVersion(CANITY_RULES_256_RC1);Config256ResetRun(seed,1);
    g_c256.mapGenVersion=marker;Sys256ResetRun(seed);EventResetRun();g_forceMod=-2;
    air.enabled=1;air.phase=0;air.span=32;Config256SetSeedOverride(1,seed);GenerateLevel();Config256SetSeedOverride(0,0);
    quiet();return currentState==STATE_PLAYING;
}
static void e_down(void){CanityKeyDown(g_bindings[ACT_INTERACT],0);Update(.01f);}
static void e_up(void){CanityKeyUp(g_bindings[ACT_INTERACT]);Update(.01f);}
static int solve(int i){
    Container *c=&containers[i];if(!c->locked)return 1;
    int code=c->lockCode,t=c->lockType;e_down();e_up();CHECK(lockActive && c->locked);
    if(!lockActive)return 0;
    if(t==LOCK_TYPE_OVERLOAD){
        CanityMouseClick(winW/2,(winH-(int)(440*winH/600.f+.5f))/2+(int)(216*winH/600.f+.5f));
        float v=0,target=.42f+(float)((code>>2)%34)*.01f;
        while(v<target){Update(.01f);v+=.01f*(.30f+.55f*v);}LockHoldEnd();
        overloads++;CHECK(!c->locked&&!lockActive);
    }else if(t==LOCK_TYPE_DIAL){
        const int box=96*winH/600,gap=34*winH/600,total=3*box+2*gap;
        const int xx=(winW-total)/2+box/2,yy=(winH-440*winH/600)/2+122*winH/600+box/2;
        for(int d=0;d<3&&lockActive;d++){int n=(code>>(4*d))&7;if(!d&&!(code&0x777))n=8;
            for(int k=0;k<n&&lockActive;k++)LockClick(xx+d*(box+gap),yy);}
        CHECK(!c->locked&&!lockActive);
    }else {CloseLockOverlay();return 0;}
    return !c->locked&&!lockActive;
}
static void collect(int i){
    int before=fusesHeld;Container *c=&containers[i];CHECK(!c->locked&&!c->searched);
    e_up();LoopClearInputEdges();InteractionRefreshTargets();CHECK(hoverKind==1&&hoverIndex==i);
    e_down();for(int t=0;t<300&&!c->searched;t++)Update(.01f);e_up();
    CHECK(c->searched && fusesHeld==before+1 && pickupMsg && !strcmp(pickupMsg,"+FUSE"));
    e_down();for(int t=0;t<130;t++)Update(.01f);e_up();CHECK(fusesHeld==before+1);
}
static void floor_case(unsigned seed,int marker){
    CHECK(setup(seed,marker));reach(posX,posY);
    int count=0,ids[MAX_CONTAINERS],canSolve=1;
    for(int i=0;i<containerCount;i++)if(containers[i].active&&containers[i].content==1&&!containers[i].mimicHost&&!containers[i].mimicShell){
        ids[count++]=i;CHECK(approach(i));
        if(containers[i].locked){
            int t=containers[i].lockType;e_down();e_up();CHECK(lockActive&&containers[i].locked);if(lockActive)CloseLockOverlay();
            if(t!=LOCK_TYPE_DIAL&&t!=LOCK_TYPE_OVERLOAD)canSolve=0;
        }
    }
    CHECK(count==fusesNeeded&&count>=2);
    if(!canSolve || count!=fusesNeeded)return;
    for(int j=0;j<count;j++){
        /* Prioritize unlocked boxes so a mandatory locked one remains last.
           The final hint depends on actual consumed rewards, not test counters. */
        for(int k=j+1;k<count;k++)if(containers[ids[j]].locked&&!containers[ids[k]].locked){int t=ids[j];ids[j]=ids[k];ids[k]=t;}
        const int i=ids[j];quiet();CHECK(approach(i));
        if(j==count-1){
            int x=(int)containers[i].x,y=(int)containers[i].y;explored[y][x]=0;
            CHECK(InteractionKnownFinalFuse()==-1);explored[y][x]=1;
            CHECK(InteractionKnownFinalFuse()==i);
        }
        if(!solve(i))return;
        collect(i);
    }
    CHECK(fusesHeld==fusesNeeded && InteractionKnownFinalFuse()==-1);
    if(complete<2){
        SaveGame();CHECK(g_saveState==1);CHECK(LoadSettings());ContinueRun();
        CHECK(fusesHeld==fusesNeeded&&g_c256.mapGenVersion==marker);
        for(int i=0;i<count;i++)CHECK(containers[ids[i]].searched);
    }
    complete++;
}
int main(void){
    (void)capture;(void)aim;
    if(!getenv("CANITY_DATA_DIR"))return 2;
    winW=1200;winH=600;renderScaleIndex=0;LoadSettings();
    for(int m=0;m<2;m++)for(unsigned i=0;i<18;i++)
        floor_case(i==0?1645583786u:87131u+i*7919u,m?CANITY_MAPGEN_256_DENSE:CANITY_MAPGEN_256_ALCOVE);
    CHECK(complete>0 && overloads>0);
    printf("fuse route checks=%d failures=%d floors=36 actual complete=%d overloads=%d\n",checks,fail,complete,overloads);
    return fail?1:0;
}
