#define main prior_shelf_exercise_main
/* Use the target checkout’s walk helpers via -Itests so the P4 arm only calls P4 APIs. */
#include <test_p1_shelf.c>
#undef main
#include "wallet.h"
static int getBox(int ix){
  Container *c=&containers[ix];float x=c->x,y=c->y;int key=g_bindings[ACT_INTERACT];
  for(int k=0;k<8;k++){
    int a=(int)x+dir[k][0],b=(int)y+dir[k][1],j=b*MAP_WIDTH+a;
    if(a<1||a>=MAP_WIDTH-1||b<1||b>=MAP_HEIGHT-1||Dist2(a+.5f,b+.5f,x,y)>1.45f*1.45f)continue;
    flood();if(pre[j]<0||!walkTo(j))continue;
    float d=hypotf(x-posX,y-posY);if(d<.001f)continue;
    dirX=(x-posX)/d;dirY=(y-posY)/d;ApplyFov();InteractionRefreshTargets();
    if(hoverKind!=1||hoverIndex!=ix)continue;
    keys[key]=keyPressed[key]=0;Update(.02f);keys[key]=keyPressed[key]=1;Update(.02f);keyPressed[key]=0;
    for(int n=0;n<310&&currentState==STATE_PLAYING&&!c->searched;n++)Update(.02f);
    keys[key]=0;Update(.02f);if(c->searched)return 1;
  }return 0;
}
int main(int argc,char**argv){
 if(argc!=3||!getenv("CANITY_DATA_DIR")||g_hwnd)return 2;
 int seed=atoi(argv[1]),floor=atoi(argv[2]);
 ResetRunModeFlags();LoopQueueStart(START_NORMAL,0);StartGame();if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
 if(currentState!=STATE_PLAYING)return 3;
 currentLevel=floor;Config256SetSeedOverride(1,(unsigned)seed);srand((unsigned)seed);GenerateLevel();Config256SetSeedOverride(0,0);srand((unsigned)seed);
 int w=WalletRun(),n=0,tries=0,sig=0;unsigned shape=2166136261u;
 for(int i=0;i<containerCount&&tries<3&&currentState==STATE_PLAYING;i++){
   if(!containers[i].active||containers[i].locked||containers[i].searched||containers[i].content==1||RoomThemeVaultChest(i))continue;
   tries++;shape^=(unsigned)((int)(containers[i].x*16)*257+(int)(containers[i].y*16));shape*=16777619u;
   n+=getBox(i);if(containers[i].searched)sig|=1<<(tries-1);
 }
 printf("ECON seed=%d floor=%d locations=%u attempted=%d opened=%d mask=%d walletDelta=%d steps=%d state=%d\n",seed,floor,shape,tries,n,sig,WalletRun()-w,steps,currentState);
 return 0;
}
