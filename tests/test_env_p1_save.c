/* T11: actual native SaveGame, disk LoadSettings and cold ContinueRun.
   Rows force only the start conditions of mid-action fixtures, not a gameplay
   success. Archive validation and exact payload checks use shipping functions. */
#include "common.h"
#include "game.h"
#include "save.h"
#include "save_format.h"
#include "config_256.h"
#include "environment_p1_wire.h"
#include "environment_effects_p1.h"
#include "achievements.h"
#include "loop_api.h"
#include "loop_private.h"
#include "render.h"
#include "state.h"
#include "room_theme.h"
#include "map_rooms.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void __wrap_PlatShowCursor(int visible){(void)visible;}
void __wrap_PlatSetCapture(int enabled){(void)enabled;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}
#define CHECK(x) do {if(!(x)){fprintf(stderr,"T11 fail %d: %s (save=%d err=%d n=%d floor=%d)\n",__LINE__,#x,g_saveState,g_saveError,Env256WorldObjectCount(),currentLevel);return 1;}}while(0)
static unsigned char expected[P1_ENV_MAX],actual[P1_ENV_MAX],tmp[P1_ENV_MAX];
static int write_e(const char *path,const void* b,int n){
    FILE *f=fopen(path,"wb");if(!f)return 0;int a=fwrite(b,1,n,f)==(size_t)n;return !fclose(f)&&a;
}
static int read_e(const char* path,unsigned char *buf,size_t cap){
    FILE *f=fopen(path,"rb");if(!f)return 0;size_t n=fread(buf,1,cap,f);int extra=fgetc(f);fclose(f);
    return extra==EOF?(int)n:0;
}
static void repair_crc(unsigned char *b,int n){
    P1Put(b+40,SaveFnv1a(b+P1_ENV_HEADER_BASE,n-P1_ENV_HEADER_BASE));
}
static int corrupt_cases(int n){
    P1FloorKey key;EnvWorldObject os[ENV_WORLD_OBJ_MAX];int c=0;
    CHECK(P1Decode(expected,n,&key,os,&c) && c>=5);
    CHECK(!P1Decode(expected,n-1,NULL,NULL,NULL));
    memcpy(tmp,expected,n);tmp[n-1]^=1;CHECK(!P1Decode(tmp,n,NULL,NULL,NULL));
    memcpy(tmp,expected,n);P1Put(tmp+P1_ENV_HEAD+P1_ENV_STRIDE,P1Get(tmp+P1_ENV_HEAD));repair_crc(tmp,n);
    CHECK(!P1Decode(tmp,n,NULL,NULL,NULL));
    memcpy(tmp,expected,n);P1Put(tmp+20,1u+P1Get(tmp+20));
    CHECK(!EnvP1RestoreInstances(tmp,n));
    memcpy(tmp,expected,n);P1Put(tmp+P1_ENV_HEAD+12,0x7fc00000u);repair_crc(tmp,n);
    CHECK(!EnvP1RestoreInstances(tmp,n));
    memcpy(tmp,expected,n);P1Put(tmp+P1_ENV_HEAD+15*4,MAX_CONTAINERS+1);repair_crc(tmp,n);
    CHECK(!EnvP1RestoreInstances(tmp,n));
    memcpy(tmp,expected,n);P1Put(tmp+12,ENV_WORLD_OBJ_MAX+1);CHECK(!P1Decode(tmp,n,NULL,NULL,NULL));
    /* Valid-looking coordinates on an actual solid tile must fail atomically. */
    int wallX=-1,wallY=-1;
    for(int y=1;y<MAP_HEIGHT-1&&wallX<0;y++)for(int x=1;x<MAP_WIDTH-1;x++)
        if(worldMap[y][x]){wallX=x;wallY=y;break;}
    CHECK(wallX>0);
    memcpy(tmp,expected,n);P1Put(tmp+P1_ENV_HEAD+16*4,Cart260FloatBits(wallX+.5f));
    P1Put(tmp+P1_ENV_HEAD+17*4,Cart260FloatBits(wallY+.5f));repair_crc(tmp,n);
    CHECK(P1Decode(tmp,n,NULL,NULL,NULL) && !EnvP1RestoreInstances(tmp,n));
    memcpy(tmp,expected,n);P1Put(tmp+P1_ENV_HEADER_BASE,Cart260FloatBits(2.001f));repair_crc(tmp,n);
    CHECK(!EnvP1RestoreInstances(tmp,n));
    int cartIdx=-1;for(int i=0;i<c;i++)if(os[i].cart.mode==CART260_ROLLING){cartIdx=i;break;}
    CHECK(cartIdx>=0);
    memcpy(tmp,expected,n);P1Put(tmp+P1_ENV_HEAD+cartIdx*P1_ENV_STRIDE+5*4,Cart260FloatBits(.5f));
    repair_crc(tmp,n);CHECK(!EnvP1RestoreInstances(tmp,n));
    CHECK(EnvP1CaptureInstances(actual,sizeof actual)==n && !memcmp(actual,expected,n));
    EnvWorldObject full[ENV_WORLD_OBJ_MAX];
    for(int i=0;i<ENV_WORLD_OBJ_MAX;i++){full[i]=os[0];full[i].p1.stableId=i+1;}
    CHECK(P1Encode(tmp,sizeof tmp,key,full,ENV_WORLD_OBJ_MAX)==P1_ENV_MAX);
    CHECK(!P1Encode(tmp,P1_ENV_MAX-1,key,full,ENV_WORLD_OBJ_MAX));
    CHECK(P1Encode(tmp,sizeof tmp,key,NULL,0)==P1_ENV_HEAD && P1Decode(tmp,P1_ENV_HEAD,NULL,NULL,NULL));
    return 0;
}
int main(int ac,char **av){
    const char *dir=getenv("CANITY_DATA_DIR");
    if(ac!=2 || !dir || !strstr(dir,"p1-save-proof") || !getenv("CANITY_DATA_DIR_AUTO") ||
       strcmp(getenv("CANITY_DATA_DIR_AUTO"),"0"))return 2;
    char exp[MAX_PATH];snprintf(exp,sizeof exp,"%s/expected.bin",dir);
    srand(742);InitAchievements();InitPixels();
    if(!strcmp(av[1],"write")){
        LoopQueueStart(START_NORMAL,0);StartGame();
        if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
        CHECK(runInProgress && EnvP1FloorActive());
        int nObjects=Env256WorldObjectCount();
        CHECK(nObjects>=5 && nObjects<=ENV_WORLD_OBJ_MAX && containerCount>0);
        EnvWorldObject *a=EnvP1WorldObjectMutable(0),*b=EnvP1WorldObjectMutable(1),
                       *cart=EnvP1WorldObjectMutable(2),*box=EnvP1WorldObjectMutable(3),
                       *power=EnvP1WorldObjectMutable(4);
        for(int i=0;i<nObjects && i<7;i++){
            EnvWorldObject *o=EnvP1WorldObjectMutable(i);
            o->cart=(EnvCart260State){0};o->p1=(EnvP1State){.stableId=(unsigned)i+1,.originX=o->x,.originY=o->y};
        }
        a->kind=b->kind=ENV_OBJ_EMERG_GEN;
        a->timer=7.25f;b->timer=19.75f;a->usesLeft=1;b->usesLeft=0;
        a->p1.variant=2;b->p1.variant=1;b->p1.flags=2;b->state=1;
        int rail=0;for(int y=1;y<MAP_HEIGHT-1&&!rail;y++)for(int x=1;x<MAP_WIDTH-4&&!rail;x++)
            if(!worldMap[y][x]&&!worldMap[y][x+1]&&!worldMap[y][x+2]&&!worldMap[y][x+3]){
                cart->x=x+.5f;cart->y=y+.5f;rail=1;
            }
        CHECK(rail);cart->p1.originX=cart->x;cart->p1.originY=cart->y;
        cart->kind=ENV_OBJ_MINE_CART;cart->dirX=1;cart->dirY=0;
        cart->cart=(EnvCart260State){.ax=cart->x,.ay=cart->y,.length=3,.remaining=2.375f,
               .mode=CART260_ROLLING,.sign=1,.cargoSlot=0,.trip=3,.hitMask=2,.variant=1,.wheel=.625f};
        cart->x+=.625f;
        box->kind=ENV_OBJ_MOVABLE_SHELF;box->p1.reward=1;box->p1.containerRef=1;box->p1.choice=1;
        box->p1.flags=15;box->usesLeft=0;box->p1.pairX=box->x;box->p1.pairY=box->y;
        power->kind=ENV_OBJ_DISTRIBUTION_BOX;power->timer=8.75f;power->cooldown=6.5f;
        power->state=1;power->p1.variant=1;
        if(nObjects>5){EnvWorldObject *p=EnvP1WorldObjectMutable(5);p->kind=ENV_OBJ_EMERGENCY_LOCKER;
            p->state=1;p->usesLeft=0;p->p1.choice=2;}
        if(nObjects>6){EnvWorldObject *p=EnvP1WorldObjectMutable(6);p->kind=ENV_OBJ_DECAYED_PLANK;
            p->state=1;p->usesLeft=0;p->timer=0;p->p1.flags=1;}
        EnvWorldObject t=*a;*a=*b;*b=t; /* reordering cannot swap stable identities */
        EnvP1RestoreSmokeTravel(1,1.625f);carryGold=123;int n=EnvP1CaptureInstances(expected,sizeof expected);CHECK(n>0);
        CHECK(!corrupt_cases(n));CHECK(write_e(exp,expected,n));
        SaveGame();CHECK(g_saveState==1);printf("T11 new run: objects=%d bytes=%d counters=123\n",nObjects,n);
    }else if(!strcmp(av[1],"cold")){
        CHECK(LoadSettings());ContinueRun();CHECK(runInProgress && EnvP1FloorActive());
        int n=read_e(exp,expected,sizeof expected);CHECK(n>0);
        CHECK(EnvP1CaptureInstances(actual,sizeof actual)==n && !memcmp(actual,expected,n));
        CHECK(EnvP1SmokeTravel(1)==1.625f);
        CHECK(carryGold==123 && Env256WorldObjectAt(0)->p1.stableId==2 && Env256WorldObjectAt(1)->p1.stableId==1);
        SaveGame();CHECK(g_saveState==1);puts("T11 cold cycle: byte-identical state, no duplicate cost/reward");
    }else if(!strcmp(av[1],"old")){
        CHECK(LoadSettings());ContinueRun();CHECK(runInProgress && !EnvP1FloorActive());
        CHECK(!EnvP1CaptureInstances(actual,sizeof actual));SaveGame();CHECK(g_saveState==1);
        currentLevel++;GenerateLevel();CHECK(EnvP1FloorActive());SaveGame();CHECK(g_saveState==1);
        puts("T11 legacy: original floor remained legacy, next generated floor P1");
    }else if(!strcmp(av[1],"bad")){
        (void)LoadSettings();CHECK(g_saveState==2 && SaveStatusProtected(g_saveError));
        SaveGame();CHECK(g_saveState==2);puts("T11 invalid record: protected error; overwrite refused");
    }else if(!strcmp(av[1],"profile")){
        CHECK(LoadSettings());runInProgress=0;SaveGame();CHECK(g_saveState==1);
        puts("T11 menu-only save: retained pending slot");
    }else return 2;
    return 0;
}
