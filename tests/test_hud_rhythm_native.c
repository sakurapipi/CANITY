/* Native isolated input and pixel/layout gate. Media readiness and host
   focus are modeled inputs; all chart/game/HUD code is production. */
#include "common.h"
#include "game.h"
#include "state.h"
#include "loop_api.h"
#include "loop_private.h"
#include "render.h"
#include "ui.h"
#include "lang.h"
#include "music.h"
#include "calibration.h"
#include "sprites.h"
#include "plat.h"
#include "present_api.h"
#include <stdio.h>

static int width,height,maps,n,phase,checks,errors;
static RECT mapPanel;
typedef struct { RECT r; unsigned color; int scale; char label[128]; } Caption;
static Caption words[40];
#define CHECK(c) do{++checks;if(!(c)){++errors;fprintf(stderr,"line %d failed: %s\n",__LINE__,#c);}}while(0)
int __wrap_PlatFocused(void){return 1;}
int __wrap_PlatKeyDown(int vk){(void)vk;return 0;}
void __wrap_PlatShowCursor(int visible){(void)visible;}
void __wrap_PlatSetCapture(int active){(void)active;}
void __wrap_PlatCenterCursor(void){}
void __wrap_PlatWindowSize(int *w,int *h){if(w)*w=width;if(h)*h=height;}
void __wrap_PlatPresentFrame(const PlatPresentRect *r,const unsigned int *p,int w,int h){
    CHECK(r && p && w==renderW && h==renderH);
}
int __wrap_MusicPrepareForCalibration(void){return 1;}
void __wrap_MusicSeekSeconds(float seconds){(void)seconds;}
void __wrap_UiTrack(int x,int y,int w,int h,const char* text){
    extern void __real_UiTrack(int,int,int,int,const char*);
    if(!phase && text && !strcmp(text,"map panel")) {
        mapPanel=(RECT){x,y,x+w,y+h};maps++;
    }
    __real_UiTrack(x,y,w,h,text);
}
void __wrap_UiDrawLiteralAtScale(int x,int y,const char* text,unsigned color,int scale){
    extern void __real_UiDrawLiteralAtScale(int,int,const char*,unsigned,int);
    if(phase && calibActive && n<40 &&
       (n || !strcmp(text,"RESONANCE / CALIBRATION") || !strcmp(text,"CALIBRATION") || !strcmp(text,"节律校准台"))){
        int x0=x*renderW/winW,y0=y*renderH/winH;
        words[n].r=(RECT){x0,y0,x0+(TextSmallLiteralWidth(text)-2)*scale,y0+FONT_H*scale};
        words[n].color=color;words[n].scale=scale;
        snprintf(words[n].label,sizeof words[n].label,"%s",text);n++;
    }
    __real_UiDrawLiteralAtScale(x,y,text,color,scale);
}
static void Capture(const char* dir,const char* tag) {
    if(!dir)return;
    char file[1024];snprintf(file,sizeof file,"%s/%s.ppm",dir,tag);
    FILE *out=fopen(file,"wb");CHECK(out!=NULL);if(!out)return;
    fprintf(out,"P6\n%d %d\n255\n",renderW,renderH);
    unsigned char row[MAX_SCREEN*3];
    for(int y=0;y<renderH;y++) {
        for(int x=0;x<renderW;x++){
            unsigned v=pixels[(size_t)y*renderW+x];
            row[3*x]=(unsigned char)(v>>16);row[3*x+1]=(unsigned char)(v>>8);row[3*x+2]=(unsigned char)v;
        }
        if(fwrite(row,1,(size_t)renderW*3,out)!=(size_t)renderW*3){CHECK(0);break;}
    }
    CHECK(!fclose(out));
}
static void tap(int k){CanityKeyDown(k,0);CanityKeyUp(k);}
static int in(const char *s){for(int i=0;i<n;i++)if(strstr(words[i].label,s))return 1;return 0;}
static int exactly(const char *s){
    for(int i=0;i<n;i++)if(!strcmp(words[i].label,s))return 1;
    return 0;
}
static void VerifyGoodGlyph(void) {
    const char *good=g_lang==LANG_ZH?"良好":"GOOD";
    const Caption *mark=NULL;
    for(int i=0;i<n;i++)if(!strcmp(words[i].label,good)){mark=&words[i];break;}
    CHECK(mark!=NULL);
    if(!mark || g_lang!=LANG_ZH)return; /* Captions already checked English ink and bounds. */
    if(mark->r.left<0 || mark->r.top<0 || mark->r.right>renderW || mark->r.bottom>renderH)return;
    const int cell=FONT_H*mark->scale;
    for(const char *p=mark->label;*p;){
        const int index=p==mark->label?0:1;
        const unsigned cp=CjkDecodeOne(&p);
        const unsigned long long *rows=CjkRows(cp,mark->scale);
        CHECK(rows!=NULL);
        if(!rows)continue;
        const int x0=mark->r.left+index*cell,y0=mark->r.top;
        int bitmapInk=0,matched=0;
        for(int y=0;y<cell;y++)for(int x=0;x<cell;x++){
            if(!(rows[y]&(1ull<<(cell-1-x))))continue;
            bitmapInk++;
            matched+=pixels[(size_t)(y0+y)*renderW+x0+x]==mark->color;
        }
        CHECK(bitmapInk>0 && matched==bitmapInk);
    }
}
static void Captions(void) {
    n=0;RenderFrame();
    CHECK(n>=9 && words[0].scale>=2);
    CHECK(in("ESC") && in("Q") && in("W") && in("E") && in("R"));
    if(g_lang==LANG_ZH)CHECK(in("失误") && in("理智") && in("电量") && in("节律校准台"));
    for(int i=0;i<n;i++) {
        RECT r=words[i].r;int ink=0;
        CHECK(r.left>=0 && r.top>=0 && r.right<=renderW && r.bottom<=renderH);
        for(int j=0;j<i;j++){
            RECT q=words[j].r;
            CHECK(r.left>=q.right || r.right<=q.left || r.top>=q.bottom || r.bottom<=q.top);
        }
        const char *p=words[i].label;
        while(*p){unsigned cp=CjkDecodeOne(&p);if(cp>=128)CHECK(CjkRows(cp,words[i].scale)!=NULL);}
        for(int y=r.top;y<r.bottom && y<renderH;y++)for(int x=r.left;x<r.right && x<renderW;x++)
            if(x>=0 && y>=0 && pixels[(size_t)y*renderW+x]==words[i].color)ink++;
        CHECK(ink>0);
    }
}
int main(int argc,char **argv) {
    if(argc<3)return 2;
    const int compact=atoi(argv[1]),zh=atoi(argv[2]);
    const char *out=argc>3?argv[3]:NULL;
    width=compact?640:2560;height=compact?360:1440;
    resIndex=compact?RES_AUTO:6;isFullscreen=1;renderScaleIndex=0;g_lang=zh?LANG_ZH:LANG_EN;
    InitPixels();SyncWindowSize();SpritesInit();BuildShadeTables();InitWorkers();
    srand(252);RunRngSeed(252);LoopQueueStart(START_NORMAL,0);StartGame();
    CHECK(currentState==STATE_PLAYING && renderW==width && renderH==height);
    CanityKeyDown(VK_TAB,0);CHECK(isMapOpen && !mapFullScreen);RenderFrame();
    CHECK(maps==1 && mapPanel.right<winW && mapPanel.left>=0 && mapPanel.top>=0);
    CHECK(mapPanel.bottom<=winH-UIS(152));
    const int size=mapPanel.right-mapPanel.left;
    CHECK(compact?size>=72 && size<=width/3:size==432);
    printf("MAP %dx%d fullscreen %s size=%d bounds=%ld/%ld/%ld/%ld\n",renderW,renderH,zh?"zh":"en",size,
           mapPanel.left,mapPanel.top,mapPanel.right,mapPanel.bottom);
    Capture(out,"corner-map");CanityKeyUp(VK_TAB);CHECK(isMapOpen);CanityKeyDown(VK_TAB,0);CanityKeyUp(VK_TAB);CHECK(!isMapOpen);
    tap(g_bindings[ACT_MAP]);CHECK(isMapOpen && mapFullScreen);
    RenderFrame();tap(g_bindings[ACT_MAP]);CHECK(!isMapOpen && !mapFullScreen);

    CHECK(hideSpotCount>0);
    hiddenIn=0;posX=hideSpots[0].x;posY=hideSpots[0].y;calibCooldown=0;
    CanityKeyDown(VK_SPACE,0);keyPressed[VK_SPACE]=1;CalibHandleInput(0);CanityKeyUp(VK_SPACE);
    CHECK(calibActive && CalibReadyState()==1);
    phase=1;Captions();const int title=words[0].scale*FONT_H;
    CHECK(in(zh?"开始":"START"));Capture(out,"rhythm-ready");
    tap('Q');CHECK(CalibReadyState()==2);Captions();CHECK(in(zh?"准备":"READY"));
    for(int f=0;f<3000 && calibActive && CalibCombo()==0;f++){
        CalibTick(1.f/240.f);
        for(int i=0;i<CalibNoteCount() && calibActive;i++){
            if(fabsf(CalibNoteOffset(i))<=.0028f && !CalibReadyState()){
                tap("QWER"[CalibNoteLane(i)]);
                if(CalibCombo()>0)break;
            }
        }
    }
    CHECK(calibActive && CalibCombo()==1);
    phase=2;Captions();CHECK(zh?exactly("精准"):(exactly("PERF")||exactly("PERFECT")));
    Capture(out,"rhythm-hit");
    int goodLane=-1;
    for(int f=0;f<3000 && calibActive && goodLane<0;f++){
        CalibTick(1.f/240.f);
        for(int i=0;i<CalibNoteCount() && calibActive;i++){
            const float offset=CalibNoteOffset(i);
            if(offset>=.14f && offset<=.16f){
                const int lane=CalibNoteLane(i);
                tap("QWER"[lane]);
                if(CalibLaneJudgement(lane)==1){goodLane=lane;break;}
            }
        }
    }
    CHECK(calibActive && goodLane>=0 && CalibCombo()>=2);
    Captions();VerifyGoodGlyph();Capture(out,"rhythm-good");
    tap(VK_ESCAPE);CHECK(!calibActive && hiddenIn>=0);
    printf("RHYTHM %dx%d %s title=%dpx ready/lead-in/perfect/good/escape; %d assertions %d failures\n",
           renderW,renderH,zh?"zh":"en",title,checks,errors);
    ShutdownWorkers();return errors?1:0;
}

