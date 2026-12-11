/* Stage a native room on the production game raster, not a portrait viewer.
 * No WinMain, window, input or user data. Use an isolated CANITY_DATA_DIR. */
#include "common.h"
#include "game.h"
#include "entity.h"
#include "state.h"
#include "render.h"
#include "sprites.h"
#include "loop_api.h"
#include "loop_private.h"
#include "core_rng.h"
#include "map_rooms.h"
#include "cell_meta.h"
#include "art.h"
#include "ui.h"
#include "player_api.h"
#include "monster_evolution.h"
#include <stdint.h>

static int Image(const char* dir,int family,int pose,int full) {
    if(!dir)return 1;
    char filename[768];
    snprintf(filename,sizeof filename,"%s/room-%d-%03d.ppm",dir,family,pose);
    FILE* f=fopen(filename,"wb");if(!f)return 0;
    int l=full?0:800,t=full?0:415,w=full?2560:960,h=full?1440:790;
    unsigned char row[2560*3];
    fprintf(f,"P6\n%d %d\n255\n",w,h);
    for(int y=0;y<h;y++){
        for(int x=0;x<w;x++){
            unsigned c=pixels[(size_t)(y+t)*renderW+x+l];
            row[x*3]=(unsigned char)(c>>16);row[x*3+1]=(unsigned char)(c>>8);row[x*3+2]=(unsigned char)c;
        }
        if(fwrite(row,3,(size_t)w,f)!=(size_t)w){fclose(f);return 0;}
    }
    return fclose(f)==0;
}
static uint32_t Rgn(void){
    uint32_t h=2166136261u;
    for(int y=500;y<1030;y+=2)for(int x=1140;x<1415;x++)
        h=(h^pixels[(size_t)y*renderW+x])*16777619u;
    return h;
}
static void PlaceCamera(float x,float y,float a,float d){
    float px=cosf(a*.0174532925199433f),py=sinf(a*.0174532925199433f);
    posX=x+px*d;posY=y+py*d;dirX=-px;dirY=-py;ApplyFov();
}
int main(int argc,char**argv){
    if(argc>2||g_hwnd||!getenv("CANITY_DATA_DIR"))return 2;
    const char* dir=argc>1?argv[1]:NULL;
    winW=2560;winH=1440;resIndex=6;renderScaleIndex=0;
    rng_world_seed(252);RunRngSeed(252);
    InitPixels();SpritesInit();GenerateThemeTextures(0);BuildShadeTables();InitWorkers();
    LoopQueueStart(START_NORMAL,0);StartGame();
    if(!SpritesReady()||!pixels||renderW!=2560||renderH!=1440||currentState!=STATE_PLAYING)return 3;
    for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++)
        worldMap[y][x]=(y>=6&&y<=19&&x>=6&&x<=19)?0:1;
    memset(cellMeta,0,sizeof cellMeta);
    for(int j=0;j<MON_HUNTER_MAX;j++)monHunters[j].active=0;
    for(int j=0;j<LIGHTBEAST_MAX;j++)lightBeasts[j].active=0;
    containerCount=roomPropCount=hideSpotCount=0;
    flashlightOn=1;battery=99;smokeDim=1;sanity=SanityMax();showFps=0;vignetteOn=0;levelEvent=0;
    memset(&evolution,0,sizeof evolution);
    SpritesSetEvolutionTier(0);
    Monster* active[3]={&monHunters[0],&monHunters[2],&lightBeasts[0]};
    const int views[]={0,45,90,135,180,270};
    for(int j=0;j<3;j++){
        Monster* m=active[j];
        m->active=1;m->x=12.5f;m->y=12.5f;m->facing=0.f;m->walkPhase=0.f;m->stun=0;m->state=1;
        uint32_t front=0,side=0,rear=0;
        for(int i=0;i<6;i++){
            int a=views[i];
            g_timeSec=5+(j*6+i)*.94;
            PlaceCamera(m->x,m->y,(float)a,2.18f);
            RenderFrame();
            if(a==0)front=Rgn();
            if(a==90)side=Rgn();
            if(a==180)rear=Rgn();
            if(!Image(dir,j,a,j==2&&a==45))return 5;
        }
        if(front==side||front==rear||side==rear)return 6;
        printf("ROOM %d front %08x side %08x rear %08x\n",j,front,side,rear);
        m->active=0;
    }
    Monster* a=active[2];a->active=1;a->x=12.5f;a->y=12.5f;a->facing=0;a->walkPhase=0;
    PlaceCamera(a->x,a->y,38,2.12f);
    uint32_t before=0,walking=0;
    for(int i=0;i<33;i++){
        g_timeSec=28+i/60.0;
        if(i>=4 && !(i&1))a->x+=.025f;
        a->walkPhase=(a->x-12.5f)*3.5f;
        RenderFrame();
        if(i==0)before=Rgn();
        if(i==20 || i==32){
            walking=Rgn();
            if(!Image(dir,2,360+i,0))return 5;
        }
    }
    if(before==walking)return 7;
    a->x=12.5f;a->y=12.5f;g_timeSec=37;
    PlaceCamera(a->x,a->y,0,2.2f);
    worldMap[12][13]=1; /* actual production wall between camera and root */
    Render3D();uint32_t covered=Rgn();
    a->active=0;Render3D();
    if(covered!=Rgn())return 8;
    ShutdownWorkers();
    printf("PASS 2K production room three rigs six headings moving & wall mode %d\n",CreatureReliefMode());
    return 0;
}
