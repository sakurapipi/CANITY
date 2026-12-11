/* Native production framebuffer regression for secondary in-play captions.
   No visible window, host cursor, audio device, or user-owned save. */
#include "common.h"
#include "game.h"
#include "state.h"
#include "loop_api.h"
#include "loop_private.h"
#include "sprites.h"
#include "player_api.h"
#include "render.h"
#include "ui.h"
#include "lang.h"
#include "plat.h"
#include "protocol.h"
#include "skills.h"
#include "event_runtime.h"
#include "control_effect.h"
#include "present_api.h"

typedef struct { RECT win,fb; unsigned color; int scale; char text[192]; } Word;
static Word words[64];
static RECT mapBox;
static int width,height,n,checks,errors;
#define CHECK(c) do{++checks;if(!(c)){++errors;fprintf(stderr,"line %d failed: %s\n",__LINE__,#c);}}while(0)
int __wrap_PlatFocused(void){return 1;}
int __wrap_PlatKeyDown(int vk){(void)vk;return 0;}
void __wrap_PlatShowCursor(int on){(void)on;}
void __wrap_PlatSetCapture(int on){(void)on;}
void __wrap_PlatCenterCursor(void){}
void __wrap_PlatWindowSize(int *w,int *h){if(w)*w=width;if(h)*h=height;}
void __wrap_PlatPresentFrame(const PlatPresentRect *r,const unsigned int *p,int w,int h){
    CHECK(r&&p&&w==renderW&&h==renderH);
}
void __wrap_UiTrack(int x,int y,int w,int h,const char* s){
    extern void __real_UiTrack(int,int,int,int,const char*);
    if(s&&!strcmp(s,"map panel"))mapBox=(RECT){x,y,x+w,y+h};
    __real_UiTrack(x,y,w,h,s);
}
void __wrap_UiDrawLiteralAtScale(int x,int y,const char* text,unsigned color,int scale){
    extern void __real_UiDrawLiteralAtScale(int,int,const char*,unsigned,int);
    if(n<64){
        const int px=x*renderW/winW,py=y*renderH/winH;
        const int w=(TextSmallLiteralWidth(text)-2)*scale,h=FONT_H*scale;
        Word *s=&words[n++];
        s->fb=(RECT){px,py,px+w,py+h};
        s->win=(RECT){x,y,x+(w*winW+renderW-1)/renderW,y+(h*winH+renderH-1)/renderH};
        s->color=color;s->scale=scale;snprintf(s->text,sizeof s->text,"%s",text);
    }
    __real_UiDrawLiteralAtScale(x,y,text,color,scale);
}
static int Apart(RECT a,RECT b){
    return a.right<=b.left||a.left>=b.right||a.bottom<=b.top||a.top>=b.bottom;
}
static Word *Find(const char *text,int prefix){
    for(int i=0;i<n;i++)if(prefix?!strncmp(words[i].text,text,strlen(text)):!strcmp(words[i].text,text))return &words[i];
    fprintf(stderr,"missing caption <%s>; emitted:\n",text);
    for(int i=0;i<n;i++)fprintf(stderr,"  <%s>\n",words[i].text);
    CHECK(0);return NULL;
}
static void Verify(Word *s,int scale){
    if(!s)return;
    RECT r=s->fb;
    CHECK(s->scale>=scale && r.left>=0 && r.top>=0 && r.right<=renderW && r.bottom<=renderH);
    if(r.left<0 || r.top<0 || r.right>renderW || r.bottom>renderH)return;
    const char* p=s->text;
    int x=r.left;
    while(*p){
        unsigned cp=CjkDecodeOne(&p);
        const int advance=(cp<128?FONT_W:12)*s->scale;
        const unsigned long long *rows=cp>=128?CjkRows(cp,s->scale):NULL;
        if(cp>=128)CHECK(rows!=NULL);
        int ink=0,maskOK=1;
        for(int y=r.top;y<r.bottom;y++)for(int i=x;i<x+advance;i++){
            const int colored=pixels[(size_t)y*renderW+i]==s->color;
            if(rows&&(rows[y-r.top]&(1ull<<(x+advance-1-i)))&&!colored)maskOK=0;
            ink+=colored;
        }
        if(rows)CHECK(maskOK);
        if(cp!=' ')CHECK(ink>0);
        x+=advance;
    }
    if(isMapOpen&&!mapFullScreen){
        CHECK(mapBox.right>mapBox.left&&mapBox.bottom>mapBox.top);
        CHECK(Apart(s->win,mapBox));
    }
}
static void Frame(void){n=0;mapBox=(RECT){0};RenderFrame();}
static void Capture(const char* dir,const char* tag) {
    if(!dir)return;
    char file[1024];snprintf(file,sizeof file,"%s/%s.ppm",dir,tag);
    FILE *out=fopen(file,"wb");CHECK(out!=NULL);if(!out)return;
    fprintf(out,"P6\n%d %d\n255\n",renderW,renderH);
    unsigned char row[MAX_SCREEN*3];
    for(int y=0;y<renderH;y++){
        for(int x=0;x<renderW;x++){
            const unsigned v=pixels[(size_t)y*renderW+x];
            row[3*x]=(unsigned char)(v>>16);row[3*x+1]=(unsigned char)(v>>8);row[3*x+2]=(unsigned char)v;
        }
        if(fwrite(row,1,(size_t)renderW*3,out)!=(size_t)renderW*3){CHECK(0);break;}
    }
    CHECK(!fclose(out));
}
int main(int argc,char **argv){
    if(argc<3)return 2;
    const int size=atoi(argv[1]),zh=atoi(argv[2]);
    const char *out=argc>3?argv[3]:NULL;
    width=size?2560:640;height=size?1440:360;
    resIndex=size==2?2:size?6:RES_AUTO;isFullscreen=size!=0;renderScaleIndex=size==2?2:0;
    g_lang=zh?LANG_ZH:LANG_EN;
    InitPixels();SyncWindowSize();SpritesInit();BuildShadeTables();InitWorkers();
    srand(252);RunRngSeed(252);LoopQueueStart(START_NORMAL,0);StartGame();
    CHECK(currentState==STATE_PLAYING && clientW==width && clientH==height && winW==renderW && winH==renderH);
    const int scale=renderH>=1080?3:renderH>=540?2:1;
    levelEvent=EV_GRID_SURGE;EventActivateFloor();EventTick(8.1f);
    CHECK(EventPhaseLine()!=NULL);
    protocolRun.role=0;ProtocolActivate();CHECK(ProtocolAbilityRemaining()>0);
    runUltimate=11;
    for(int i=0;i<INRUN_COUNT;i++)if(inRunDefs[i].kind==IRK_ULTIMATE) {runUltimate=i;break;}
    ultUsed=0;hudDetail=2;
    /* Populate three real inventory rows and expose the actual corner map. */
    flares=bottles=smokeBombs=1;hiddenIn=-1;
    CanityKeyDown(VK_TAB,0);CHECK(isMapOpen&&!mapFullScreen);
    Frame();
    Word *title=Find(zh?"\xe7\x89\xb9\xe6\xae\x8a\xe4\xba\x8b\xe4\xbb\xb6":"EVENT: ",1);
    Word *detail=Find(EventPhaseLine()?EventPhaseLine():"",0);
    Verify(title,scale);Verify(detail,scale);if(title&&detail)CHECK(Apart(title->win,detail->win));
    char effect[112];ProtocolAbilityEffect(effect,sizeof effect);Verify(Find(effect,0),scale);
    char ub[80];snprintf(ub,sizeof ub,"%s: %s",VkName(g_bindings[ACT_SWING]),
                         Tr(inRunDefs[runUltimate].name,inRunDefs[runUltimate].nameZh));
    Word *ult=Find(ub,0);Verify(ult,scale);if(ult)CHECK(ult->win.bottom<=winH-UIS(14));
    Capture(out,"event-skill-map");

    CHECK(ControlBeginTimed(CTRL_SPIDER_WEB,5.f,.5f,1.f));qteHint=1;
    Frame();
    Verify(Find(Tr("QUICK PRESSES SHORTEN THE WEB",
                  "\xe5\xbf\xab\xe9\x80\x9f\xe8\xbf\x9e\xe6\x8c\x89\xe5\x8f\xaf\xe7\xbc\xa9\xe7\x9f\xad\xe6\x9d\x9f\xe7\xbc\x9a"),0),scale);
    Capture(out,"web-map");ControlReset();

    breakerOpen=playerInSafe=1;posX=exitX+1.18f;posY=exitY;
    Frame();
    Verify(Find(Tr("STEP INTO THE LIGHT","\xe8\xb5\xb0\xe8\xbf\x9b\xe5\x85\x89\xe6\x9f\xb1"),0),scale);
    Capture(out,"powered-exit");
    breakerOpen=0;playerInSafe=0;protocolRun.story=1;hoverKind=0;
    const char *hint=ProtocolExitHint();CHECK(hint&&*hint);
    Frame();if(hint&&*hint)Verify(Find(hint,0),scale);
    Capture(out,"story-map");
    CanityKeyUp(VK_TAB);

    printf("HUD %s window=%dx%d backing=%dx%d caption=%dpx: %d assertions, %d failures\n",
           zh?"zh":"en",width,height,renderW,renderH,scale*FONT_H,checks,errors);
    ShutdownWorkers();return errors?1:0;
}
