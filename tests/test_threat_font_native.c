/* Scoped native framebuffer check, no real window/audio/save. Trigger paths
   and final RenderFrame are production; compact/fullscreen client is modeled. */
#include "common.h"
#include "game.h"
#include "state.h"
#include "loop_api.h"
#include "loop_private.h"
#include "render.h"
#include "ui.h"
#include "ui_text.h"
#include "lang.h"
#include "sprites.h"
#include "plat.h"
#include "present_api.h"
#include "protocol.h"
#include "threat.h"
#include "warden.h"
#include "threat_tier.h"
#include "player_api.h"
#include "lockbox.h"
#include "map_rooms.h"
#include "world_api.h"
#include "../src/domain/ui/ui_overlay.h"
#include "ui_theme.h"
#include <stdio.h>

#define CHECK(c) do{++checks;if(!(c)){++errors;fprintf(stderr,"line %d failed: %s\n",__LINE__,#c);}}while(0)
static int width,height,n,checks,errors,base;
static RECT mapPanel,alertPanel;
typedef struct { RECT p; int scale; char text[96]; } Ink;
static Ink rows[4];

void __wrap_PlatShowCursor(int visible){(void)visible;}
void __wrap_PlatSetCapture(int active){(void)active;}
void __wrap_PlatCenterCursor(void){}
int __wrap_PlatFocused(void){return 1;}
int __wrap_PlatKeyDown(int k){(void)k;return 0;}
void __wrap_PlatWindowSize(int *w,int *h){if(w)*w=width;if(h)*h=height;}
void __wrap_PlatPresentFrame(const PlatPresentRect *r,const unsigned int *p,int w,int h){
    CHECK(r && p && w==renderW && h==renderH && r->dw==width && r->dh==height);
}
void __wrap_UiTrack(int x,int y,int w,int h,const char* text){
    extern void __real_UiTrack(int,int,int,int,const char*);
    if(text && !strcmp(text,"map panel"))mapPanel=(RECT){x,y,x+w,y+h};
    if(text && !strcmp(text,"threat alert panel"))alertPanel=(RECT){x,y,x+w,y+h};
    __real_UiTrack(x,y,w,h,text);
}
static void Record(int x,int y,const char *text,unsigned color,int scale){
    if(color!=UI_WARN || (base && strcmp(text,"Something is coming.") && strcmp(text,"You have been targeted.") &&
       strcmp(text,"有某种不明生物正在靠近。") && strcmp(text,"你已被守门人锁定。")))return;
    CHECK(n<4);if(n>=4)return;
    int x0=x*renderW/winW,y0=y*renderH/winH;
    rows[n].p=(RECT){x0,y0,x0+(TextSmallLiteralWidth(text)-2)*scale,y0+FONT_H*scale};
    rows[n].scale=scale;snprintf(rows[n++].text,sizeof rows[0].text,"%s",text);
}
void __wrap_UiDrawLiteralAtScale(int x,int y,const char* text,unsigned color,int scale){
    extern void __real_UiDrawLiteralAtScale(int,int,const char*,unsigned,int);
    /* The tracked card is reserved before painting; exclude other HUD ink. */
    if(!base && alertPanel.right>0 && y>=alertPanel.top && y<alertPanel.bottom &&
       x>=alertPanel.left && x<alertPanel.right)Record(x,y,text,color,scale);
    __real_UiDrawLiteralAtScale(x,y,text,color,scale);
}
void __wrap_DrawTextSmallLiteralWin(int x,int y,const char* text,unsigned color){
    extern void __real_DrawTextSmallLiteralWin(int,int,const char*,unsigned);
    if(base)Record(x,y,text,color,1);
    __real_DrawTextSmallLiteralWin(x,y,text,color);
}

static int Overlap(RECT a,RECT b){
    return a.right>b.left && a.left<b.right && a.bottom>b.top && a.top<b.bottom;
}
static void Capture(const char *dir,const char *name){
    if(!dir || !*dir)return;
    char path[1024];snprintf(path,sizeof path,"%s/%s.ppm",dir,name);
    FILE *f=fopen(path,"wb");CHECK(f!=NULL);if(!f)return;
    unsigned char rgb[MAX_SCREEN*3];
    fprintf(f,"P6\n%d %d\n255\n",renderW,renderH);
    for(int y=0;y<renderH;y++){
        for(int x=0;x<renderW;x++){
            unsigned p=pixels[(size_t)y*renderW+x];
            rgb[x*3]=(unsigned char)(p>>16);rgb[x*3+1]=(unsigned char)(p>>8);rgb[x*3+2]=(unsigned char)p;
        }
        if(fwrite(rgb,1,(size_t)renderW*3,f)!=(size_t)renderW*3){CHECK(0);break;}
    }
    CHECK(fclose(f)==0);
}

static void Frame(void){n=0;alertPanel=(RECT){0};mapPanel=(RECT){0};RenderFrame();}
static void Alert(const char *want){
    char joined[384]={0};
    const int target=base?1:width==2560?3:2;
    CHECK(n>0 && n<=4);
    if(!base){
        CHECK(alertPanel.left>0 && alertPanel.right<winW && alertPanel.top>0 && alertPanel.bottom<=winH/2);
        CHECK(!Overlap(mapPanel,alertPanel));CHECK(mapPanel.right-mapPanel.left==(width==2560?432:180));
    }
    int minX=renderW,minY=renderH,maxX=0,maxY=0;
    for(int i=0;i<n;i++){
        const RECT p=rows[i].p;
        CHECK(rows[i].scale==target);
        if(i && g_lang==LANG_EN)strcat(joined," ");
        strcat(joined,rows[i].text);
        CHECK(p.left>=0 && p.top>=0 && p.right<=renderW && p.bottom<=renderH);
        if(i)CHECK(!Overlap(p,rows[i-1].p));
        if(!base)CHECK(p.left>alertPanel.left && p.top>alertPanel.top &&
                       p.right<alertPanel.right && p.bottom<alertPanel.bottom);
        const char *q=rows[i].text;
        while(*q){unsigned cp=CjkDecodeOne(&q);if(cp>=128)CHECK(CjkRows(cp,rows[i].scale)!=NULL);}
        int ink=0;
        for(int y=p.top;y<p.bottom && y<renderH;y++)for(int x=p.left;x<p.right && x<renderW;x++)
            if(x>=0 && y>=0 && pixels[(size_t)y*renderW+x]==UI_WARN){
                if(x<minX)minX=x;
                if(y<minY)minY=y;
                if(x>maxX)maxX=x;
                if(y>maxY)maxY=y;
                ink++;
            }
        CHECK(ink>0);
    }
    CHECK(!strcmp(want,joined));
    printf("  label=%s lines=%d cell=%d ink=%d,%d..%d,%d card=%ld,%ld..%ld,%ld map=%ld,%ld..%ld,%ld\n",
           joined,n,n?rows[0].scale*FONT_H:0,minX,minY,maxX,maxY,
           alertPanel.left,alertPanel.top,alertPanel.right,alertPanel.bottom,
           mapPanel.left,mapPanel.top,mapPanel.right,mapPanel.bottom);
}
int main(int argc,char **argv){
    if(argc!=5)return 2;
    const int compact=atoi(argv[1]),zh=atoi(argv[2]);
    const char *out=argv[3];base=atoi(argv[4]);
    width=compact?640:2560;height=compact?360:1440;
    resIndex=compact?RES_AUTO:6;isFullscreen=1;renderScaleIndex=0;g_lang=zh?LANG_ZH:LANG_EN;
    InitPixels();SyncWindowSize();SpritesInit();BuildShadeTables();InitWorkers();
    srand(252);RunRngSeed(252);LoopQueueStart(START_NORMAL,0);StartGame();
    CHECK(currentState==STATE_PLAYING && renderW==width && renderH==height);
    CanityKeyDown(VK_TAB,0);CHECK(isMapOpen && !mapFullScreen);
    g_timeSec=10;ScavengerReset();
    hideStreak=2;ScavengerTickTrigger(.016f);Frame();CHECK(n==0);
    hideStreak=3;ScavengerTickTrigger(.016f);Frame();
    Alert(Tr("Something is coming.","有某种不明生物正在靠近。"));Capture(out,"scavenger");
    g_timeSec=13.5;Frame();CHECK(n>0);
    g_timeSec=13.50001;Frame();CHECK(n==0);

    /* Use the same powered-exit NW chamber fixture as the existing native
       Warden detection assertions; retain world boundaries for the raycaster. */
    ScavengerReset();ProtocolFloorReset();
    memset(&protocolRun,0,sizeof protocolRun);memset(worldMap,0,sizeof worldMap);
    for(int i=0;i<MAP_WIDTH;i++)worldMap[0][i]=worldMap[MAP_HEIGHT-1][i]=1;
    for(int i=0;i<MAP_HEIGHT;i++)worldMap[i][0]=worldMap[i][MAP_WIDTH-1]=1;
    roomPropCount=0;currentLevel=4;levelEvent=-1;hiddenIn=-1;playerInSafe=0;
    dailyMode=trainingMode=campaignMode=0;protocolRun.story=8;
    breakerOpen=breaker.active=1;exitX=exitY=15.5f;ThreatTierRestore(currentLevel,0,0);
    WardenReset();WardenSpawnIfPowered();
    posX=WardenX()+2;posY=WardenY();playerMoveSpeedNow=2;
    g_timeSec=20;UpdateWarden(2.f);CHECK(WardenActive() && WardenChasing());
    Frame();Alert(Tr("You have been targeted.","你已被守门人锁定。"));Capture(out,"warden");
    if(compact && !zh && !base)CHECK(n==2);
    calibActive=1;UiLayoutBegin();n=0;alertPanel=(RECT){0};UiDrawThreatNotice();CHECK(n==0);calibActive=0;
    lockActive=1;UiDrawThreatNotice();CHECK(n==0);lockActive=0;
    exitChoiceOpen=1;UiDrawThreatNotice();CHECK(n==0);exitChoiceOpen=0;
    currentState=STATE_PAUSED;UiDrawThreatNotice();CHECK(n==0);
    currentState=STATE_MAIN_MENU;UiDrawThreatNotice();currentState=STATE_PLAYING;
    Frame();CHECK(n==0);
    CanityKeyUp(VK_TAB);CHECK(isMapOpen);CanityKeyDown(VK_TAB,0);CanityKeyUp(VK_TAB);CHECK(!isMapOpen);
    printf("THREATS %dx%d %s live scavenger + warden, timer/modals, corner-map: %d checks %d failures\n",renderW,renderH,zh?"zh":"en",checks,errors);
    ShutdownWorkers();return errors?1:0;
}