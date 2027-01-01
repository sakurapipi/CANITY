/* Real v2.5.9 writer + P1 Continue HUD/placement compatibility. Compile the
 * writer against the unmodified retail source; only the P1 reader knows IDs. */
#include "game.h"
#include "config_256.h"
#include "environment_256.h"
#include "loop_api.h"
#include "loop_private.h"
#include "world_api.h"
#include "state.h"
#include "save.h"
#include "render.h"
#include "interaction.h"
#include "ui.h"
#include "lang.h"
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
void __wrap_PlatShowCursor(int v){(void)v;} void __wrap_PlatSetCapture(int v){(void)v;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;} int __wrap_PlatFocused(void){return 1;}
static int probing;static char caption[256],bad[256];
void __real_UiDrawLiteralAtScale(int x,int y,const char *t,unsigned color,int scale);
void __wrap_UiDrawLiteralAtScale(int x,int y,const char *t,unsigned color,int scale){
    if(probing){if(strstr(t,"SHIFT SHELF")||strstr(t,"shift shelf"))snprintf(caption,sizeof caption,"%s",t);
      if(strstr(t,"NO TARGET"))snprintf(bad,sizeof bad,"%s",t);}
    __real_UiDrawLiteralAtScale(x,y,t,color,scale);
}
static unsigned mapHash(void){
    unsigned h=2166136261u;for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++)h=(h^(unsigned)worldMap[y][x])*16777619u;
    return h;
}
static int shelf(void){for(int i=0;i<Env256WorldObjectCount();i++){const EnvWorldObject*o=Env256WorldObjectAt(i);if(o->active&&o->kind==ENV_OBJ_MOVABLE_SHELF&&!o->state)return i;}return -1;}
static void hud(void){caption[0]=bad[0]=0;g_lang=LANG_EN;probing=1;DrawHUD();probing=0;printf("actual HUD caption='%s' error='%s'\n",caption,bad);}
typedef struct{unsigned map,words[ENV256_SAVE_WORDS];int n,level;} Snapshot;
static Snapshot snapshot(void){Snapshot s={0};s.map=mapHash();s.n=Env256WorldObjectCount();s.level=currentLevel;Env256Capture(s.words);return s;}
#define CK(v) do{if(!(v)){fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#v);return 1;}}while(0)
#ifdef P1_RETAIL_WRITER
static int viewpoint(int i){const EnvWorldObject*o=Env256WorldObjectAt(i);
    for(int d=0;d<5;d++)for(int a=0;a<16;a++){
        float m=1.35f-d*.12f,dx=cosf(a*.3926991f),dy=sinf(a*.3926991f);
        if(Blocked(o->x+m*dx,o->y+m*dy))continue;
        posX=o->x+m*dx;posY=o->y+m*dy;dirX=-dx;dirY=-dy;ApplyFov();InteractionRefreshTargets();
        if(Env256FindNearestObject(posX,posY,1.8f)==i&&!hoverKind&&hideSpotNear<0)return 1;
    }return 0;
}
#endif
int main(int argc,char **argv){
    CK(argc==2&&getenv("CANITY_DATA_DIR")&&!g_hwnd);
    setvbuf(stdout,NULL,_IOLBF,0);resIndex=2;winW=1280;winH=720;renderScaleIndex=0;g_lang=LANG_EN;
    InitPixels();InitAchievements();
#ifdef P1_RETAIL_WRITER
    LoopQueueStart(START_NORMAL,0);StartGame();if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    CK(currentState==STATE_PLAYING);int seed,i=-1;
    for(seed=2600402;seed<2600450;seed+=8){
        currentLevel=2;Config256SetSeedOverride(1,(unsigned)seed);GenerateLevel();Config256SetSeedOverride(0,0);
        i=shelf();if(i>=0&&viewpoint(i))break;i=-1;
    }
    CK(i>=0);hud();CK(caption[0]&&!bad[0]);
    Snapshot s=snapshot();printf("retail seed=%d F%d actual shelf=%d fixtures=%d map=%08x\n",seed,currentLevel,i,s.n,s.map);
    FILE*f=fopen(argv[1],"wb");CK(f);CK(fwrite(&s,1,sizeof s,f)==sizeof s);fclose(f);SaveGame();CK(g_saveState==1&&!g_saveError);
#else
    CK(LoadSettings());ContinueRun();CK(runInProgress&&!EnvP1FloorActive());
    Snapshot ref={0};FILE*f=fopen(argv[1],"rb");CK(f);CK(fread(&ref,1,sizeof ref,f)==sizeof ref);fclose(f);
    int i=shelf();CK(i>=0);InteractionRefreshTargets();hud();
    Snapshot s=snapshot();int badIds=0;
    for(int k=0;k<s.n;k++){const EnvWorldObject*o=Env256WorldObjectAt(k);badIds+=o->p1.stableId!=0||o->p1.originX!=0||o->p1.originY!=0||o->cart.mode!=0;}
    printf("continue F%d actual shelf=%d fixtures=%d map=%08x oldMapMatch=%d fixtureRecordMatch=%d legacyPidErrors=%d\n",
       s.level,i,s.n,s.map,s.map==ref.map,!memcmp(s.words,ref.words,sizeof s.words),badIds);
    CK(s.level==ref.level&&s.map==ref.map&&s.n==ref.n&&!memcmp(s.words,ref.words,sizeof s.words));
    CK(!badIds&&caption[0]&&!bad[0]);SaveGame();CK(g_saveState==1&&!g_saveError);
    currentLevel++;GenerateLevel();CK(EnvP1FloorActive());
    unsigned ids=0;int ns=Env256WorldObjectCount(),shelves=0;
    for(int k=0;k<ns;k++){const EnvWorldObject*o=Env256WorldObjectAt(k);CK(o->p1.stableId>=1&&o->p1.stableId<=24);
        unsigned bit=1u<<(o->p1.stableId-1u);CK(!(ids&bit));ids|=bit;shelves+=o->kind==ENV_OBJ_MOVABLE_SHELF&&o->p1.reward!=0;}
    printf("next F%d P1 active=%d fixtures=%d ordinalMask=%08x shelves=%d\n",currentLevel,EnvP1FloorActive(),ns,ids,shelves);
    CK(shelves>0);SaveGame();CK(g_saveState==1&&!g_saveError);CK(LoadSettings());ContinueRun();CK(EnvP1FloorActive()&&Env256WorldObjectCount()==ns);
    printf("real retail old floor and next P1 PASS\n");
#endif
    return 0;
}
