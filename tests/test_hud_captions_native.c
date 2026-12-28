/* Native production framebuffer regression for secondary in-play captions.
   No visible window, host cursor, audio device, or user-owned save. */
#include "common.h"
#include "game.h"
#include "tactical_tools.h"
#include "state.h"
#include "loop_api.h"
#include "loop_private.h"
#include "sprites.h"
#include "player_api.h"
#include "world_api.h"
#include "render.h"
#include "ui.h"
#include "lang.h"
#include "plat.h"
#include "protocol.h"
#include "skills.h"
#include "event_runtime.h"
#include "control_effect.h"
#include "present_api.h"
#include "airlock.h"
#ifdef CANITY_FIELD_HUD_PROBE
#include "ui_field_style.h"
#include "ui_text.h"
#include "threat_tier.h"
#include "tutorial.h"
static int route,disposition,nativeDevice;
int __real_PlatGpuWallRoute(void);
int __real_PlatGpuWallDisposition(void);
static unsigned seenSearch,seenRepair;
static RECT guideFrame,alertFrame,coinFrame,walletDigits;
static int sawHeaderScale;
static int inspectedMeters;static unsigned headerAccent;
void __real_UiDrawFloatingText(int x,int y,const char *text,unsigned ink,int scale);
int __wrap_PlatGpuWallRoute(void){return nativeDevice?__real_PlatGpuWallRoute():route;}
int __wrap_PlatGpuWallDisposition(void){return nativeDevice?__real_PlatGpuWallDisposition():disposition;}
static void InspectWords(const char *raw,int scale){
    const char *text=Transl(raw);
    if(strstr(text,"HOLD F  SEARCH") || strstr(text,"长按 F 搜索"))seenSearch++;
    if(strstr(text,"HOLD F / REPAIR") || strstr(text,"按住 F 修理") || strstr(text,"PRESS F - REPAIR") || strstr(text,"按 F 修理"))seenRepair++;
    if(strstr(text,"LEVEL ")||strstr(text," 层"))sawHeaderScale=scale;
}
void __wrap_UiDrawFloatingText(int x,int y,const char *t,unsigned c,int sc){
    InspectWords(t,sc);
    if(!strcmp(t,"2345"))walletDigits=(RECT){x,y,x+(TextSmallLiteralWidth(t)-2)*sc*winW/renderW,y+FONT_H*sc*winH/renderH};
    if(strstr(t,"THREAT ") || strstr(t,"威胁 "))headerAccent=c;
    if(!strcmp(t,Tr("RUN","冲刺")) || !strcmp(t,Tr("LIGHT","手电"))) ++inspectedMeters;
    __real_UiDrawFloatingText(x,y,t,c,sc);
}
void __wrap_DrawTextWin(int x,int y,const char *t,unsigned c){
    extern void __real_DrawTextWin(int,int,const char*,unsigned);
    InspectWords(t,TextScale());__real_DrawTextWin(x,y,t,c);
}
#endif

typedef struct { RECT win,fb; unsigned color; int scale; char text[192]; } Word;
static Word words[256];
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
#ifdef CANITY_FIELD_HUD_PROBE
    if(s&&!strcmp(s,"run wallet coin"))coinFrame=(RECT){x,y,x+w,y+h};
    if(s&&!strcmp(s,"training objective card"))guideFrame=(RECT){x,y,x+w,y+h};
    if(s&&!strcmp(s,"threat alert panel"))alertFrame=(RECT){x,y,x+w,y+h};
#endif
    if(s&&!strcmp(s,"map panel"))mapBox=(RECT){x,y,x+w,y+h};
    __real_UiTrack(x,y,w,h,s);
}
void __wrap_UiDrawLiteralAtScale(int x,int y,const char* text,unsigned color,int scale){
    extern void __real_UiDrawLiteralAtScale(int,int,const char*,unsigned,int);
#ifdef CANITY_FIELD_HUD_PROBE
    InspectWords(text,scale);
#endif
    if(n<(int)(sizeof(words)/sizeof(words[0]))){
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
    const char *out=argc>3 && strcmp(argv[3],"-")?argv[3]:NULL;
#ifdef CANITY_FIELD_HUD_PROBE
    if(argc<5)return 2;
    nativeDevice=!strcmp(argv[4],"d3d11") || !strcmp(argv[4],"physical_cpu");
    if(nativeDevice){
        PlatPresentLoadPreference();
        CHECK(PlatPresentSetMode(!strcmp(argv[4],"d3d11")?PRESENT_GPU_COMBINE:PRESENT_CPU_ONLY));
    }
    if(!strcmp(argv[4],"combine")){route=PLAT_GPU_WALL_ACTIVE;disposition=PLAT_GPU_WALL_DISP_VOLUME;}
    if(!strcmp(argv[4],"fallback")){route=PLAT_GPU_WALL_FALLBACK;disposition=PLAT_GPU_WALL_DISP_REPLAY;}
    if(!nativeDevice)CHECK(UiFieldCombine()==!strcmp(argv[4],"combine"));
    CHECK(!UiFieldRouteIsCombine(PLAT_GPU_WALL_PENDING,PLAT_GPU_WALL_DISP_VOLUME));
    CHECK(!UiFieldRouteIsCombine(PLAT_GPU_WALL_ACTIVE,PLAT_GPU_WALL_DISP_FAST));
#endif
    width=size?2560:640;height=size?1440:360;
    resIndex=size==2?2:size?6:RES_AUTO;isFullscreen=size!=0;renderScaleIndex=size==2?2:0;
    g_lang=zh?LANG_ZH:LANG_EN;
    InitPixels();SyncWindowSize();SpritesInit();BuildShadeTables();InitWorkers();
    srand(252);RunRngSeed(252);LoopQueueStart(START_NORMAL,0);StartGame();
    CHECK(currentState==STATE_PLAYING && clientW==width && clientH==height && winW==renderW && winH==renderH);
#ifdef CANITY_FIELD_HUD_PROBE
    const float spawnX=posX,spawnY=posY,spawnDX=dirX,spawnDY=dirY;
    if(nativeDevice){
        for(int i=0;i<100;i++) {
            Render3D();
            if(strcmp(argv[4],"d3d11") || UiFieldCombine() || PlatGpuWallRoute()==PLAT_GPU_WALL_FALLBACK)break;
            Sleep(15);
        }
        printf("native receipt mode=%d route=%d disposition=%d\n",PlatPresentMode(),PlatGpuWallRoute(),PlatGpuWallDisposition());
        CHECK(UiFieldCombine()==!strcmp(argv[4],"d3d11"));
    }
#endif
    int scale=renderH>=1080?3:renderH>=540?2:1;
#ifdef CANITY_FIELD_HUD_PROBE
    if(UiFieldCombine()&&scale>2)scale=2;
#endif
    levelEvent=EV_GRID_SURGE;EventActivateFloor();EventTick(8.1f);
    CHECK(EventPhaseLine()!=NULL);
    protocolRun.role=0;ProtocolActivate();CHECK(ProtocolAbilityRemaining()>0);
    runUltimate=11;
    for(int i=0;i<INRUN_COUNT;i++)if(inRunDefs[i].kind==IRK_ULTIMATE) {runUltimate=i;break;}
    ultUsed=0;hudDetail=2;
    /* Populate three real inventory rows and expose the actual corner map. */
    flares=bottles=smokeBombs=1;hiddenIn=-1;
    throwSelected=0;
    Frame();Capture(out,"rack");
    CanityMouseWheel(60,0,0);CHECK(throwSelected==0);
    CanityMouseWheel(60,0,0);CHECK(throwSelected==InventoryCycle(0,1) && throwSelected!=0);
    CanityMouseWheel(-120,0,0);CHECK(throwSelected==0);
    CanityMouseWheel(-240,0,0);CHECK(throwSelected==InventoryCycle(0,-2));
    CanityMouseWheel(240,0,0);CHECK(throwSelected==0);
    CanityKeyDown(VK_TAB,0);CHECK(isMapOpen&&!mapFullScreen);
    Frame();
    Word *title=Find(zh?"\xe7\x89\xb9\xe6\xae\x8a\xe4\xba\x8b\xe4\xbb\xb6":"EVENT: ",1);
    Word *detail=Find(EventPhaseLine()?EventPhaseLine():"",0);
    Verify(title,scale);Verify(detail,scale);if(title&&detail)CHECK(Apart(title->win,detail->win));
    char effect[112];ProtocolAbilityEffect(effect,sizeof effect);Verify(Find(effect,0),scale);
    char ub[80];snprintf(ub,sizeof ub,"%s: %s",VkName(g_bindings[ACT_SWING]),
                         Tr(inRunDefs[runUltimate].name,inRunDefs[runUltimate].nameZh));
    Word *ult=Find(ub,0);Verify(ult,scale);if(ult)CHECK(ult->win.bottom<=winH-UIS(14));
    CHECK(mapBox.bottom<=winH-UIS(235));
    Capture(out,"event-skill-map");

    CHECK(ControlBeginTimed(CTRL_SPIDER_WEB,5.f,.5f,1.f));qteHint=1;
    Frame();
    Verify(Find(Tr("QUICK PRESSES SHORTEN THE WEB",
                  "\xe5\xbf\xab\xe9\x80\x9f\xe8\xbf\x9e\xe6\x8c\x89\xe5\x8f\xaf\xe7\xbc\xa9\xe7\x9f\xad\xe6\x9d\x9f\xe7\xbc\x9a"),0),scale);
    Capture(out,"web-map");ControlReset();

    /* A powered wall portal in the current rules is an open threshold, not
       a magical safe circle. Test its actual generated approach and UI. */
    const Airlock257 savedAir=air;const Circuit257 savedGrid=grid257;
    const float savedExitX=exitX,savedExitY=exitY,savedX=posX,savedY=posY,savedDX=dirX,savedDY=dirY;
    AirDoor exitDoor={0};CHECK(air.enabled && AirGetDoor(0,&exitDoor));
    breakerOpen=1;posX=exitX;posY=exitY;dirX=(float)exitDoor.nx;dirY=(float)exitDoor.ny;
    CHECK(!Blocked(posX,posY) && PlayerAtExit() && !PlayerInsidePoweredExitSafety());
    playerInSafe=PlayerInsidePoweredExitSafety();Frame();
    Word *destination=Find(Tr("REACH EXIT","\xe5\x89\x8d\xe5\xbe\x80\xe5\x87\xba\xe5\x8f\xa3"),0);
    Verify(destination,1);
    const char *legacyHint=Tr("STEP INTO THE LIGHT","\xe8\xb5\xb0\xe8\xbf\x9b\xe5\x85\x89\xe6\x9f\xb1");
    int oldHintShown=0;for(int i=0;i<n;i++)oldHintShown|=!strcmp(words[i].text,legacyHint);
    CHECK(!oldHintShown);Capture(out,"powered-wall-portal");

    /* Historical no-airlock mode retains a real powered-exit ring. Select
       a legal pose within the old protection radius but outside entry. */
    AirNewRun(0);breakerOpen=1;
    int ringPose=0;
    for(int k=0;k<16 && !ringPose;k++){
        float theta=(float)k*.3926991f;
        float px=exitX+1.18f*cosf(theta),py=exitY+1.18f*sinf(theta);
        if(Blocked(px,py) || !HasLOS(px,py,exitX,exitY))continue;
        posX=px;posY=py;ringPose=1;
    }
    CHECK(ringPose && !PlayerAtExit() && PlayerInsidePoweredExitSafety());
    playerInSafe=PlayerInsidePoweredExitSafety();Frame();
    Verify(Find(legacyHint,0),scale);Capture(out,"powered-exit");
    AirNewRun(savedAir.enabled);air=savedAir;grid257=savedGrid;
    exitX=savedExitX;exitY=savedExitY;AirPlanDoors();
    /* Keep the legal nearby ring pose for the next story-exit caption. */
    breakerOpen=0;playerInSafe=0;protocolRun.story=1;hoverKind=0;
    const char *hint=ProtocolExitHint();CHECK(hint&&*hint);
    Frame();if(hint&&*hint)Verify(Find(hint,0),scale);
    Capture(out,"story-map");
    posX=savedX;posY=savedY;dirX=savedDX;dirY=savedDY;
    CanityKeyUp(VK_TAB);
#ifdef CANITY_FIELD_HUD_PROBE
    g_bindings[ACT_INTERACT]='F';protocolRun.story=0;hoverKind=1;hoverIndex=0;containers[0].locked=0;mapFullScreen=0;isMapOpen=0;
    hideSpotNear=-1;seenSearch=seenRepair=0;sawHeaderScale=0;
    DrawHUD();CHECK(seenSearch>0);CHECK(sawHeaderScale==(UiFieldCombine()&&TextScale()>2?2:TextScale()));
    hoverKind=0;hideSpotNear=0;hideSpots[0].broken=1;hideRepairCount=0;carryGold=99999;
    DrawHUD();CHECK(seenRepair>0);
    hideSpotNear=-1;trainingMode=guideMode=1;tutorialDone=0;tutorialStep=TUT_MOVE;protocolRun.story=0;
    CHECK(TutorialStepTotal()==20);
    UiThreatNotice(1);Frame();
    CHECK(guideFrame.right>guideFrame.left);CHECK(alertFrame.right>alertFrame.left);
    CHECK(Apart(guideFrame,alertFrame));CHECK(alertFrame.bottom<=winH/2 || alertFrame.top>=winH*65/100);
    CHECK(alertFrame.top>=0 && alertFrame.bottom<=winH);
    Capture(out,"course-alert");
    /* Real ASCII/CJK raster, not a string-only test. The glyph body changes
       scene pixels, but the compositor must not replace them with opaque ink
       or a rectangular backdrop. Test with a nonzero known background. */
    {
        const char *sample=Tr("LIGHT","手电");
        const int sx=18,sy=18,sw=TextSmallLiteralWidth(sample)+4,sh=FONT_H+3;
        const unsigned bg=0x283441u,ink=0xe2d3bcu;
        for(int yy=sy;yy<sy+sh;++yy)for(int xx=sx;xx<sx+sw;++xx)pixels[(size_t)yy*renderW+xx]=bg;
        UiDrawFloatingText(sx,sy,sample,ink,1);
        int blended=0,unchanged=0,opaque=0;
        for(int yy=sy;yy<sy+sh;++yy)for(int xx=sx;xx<sx+sw;++xx){
            const unsigned c=pixels[(size_t)yy*renderW+xx];
            unchanged+=c==bg;opaque+=c==ink;blended+=((c>>16)&255)>120 && c!=ink;
        }
        CHECK(blended>10);CHECK(opaque==0);CHECK(unchanged>sw*sh/3);
    }
    if(nativeDevice){
        /* Real world pixels, unobstructed negative space between the two
           bottom meters, all four tier palettes and both native backends. */
        trainingMode=guideMode=protocolRun.story=isMapOpen=0;levelEvent=-1;hudDetail=1;
        posX=spawnX;posY=spawnY;dirX=spawnDX;dirY=spawnDY;ApplyFov();flashlightOn=1;battery=73;stamina=64;
        isCharging=0;hideSpotNear=-1;hoverKind=0;carryGold=12;
        for(int tier=0;tier<4;++tier){
            static const unsigned historical[]={0x79CDF2u,0xA99AFFu,0xF0C45Au,0xF12B1Cu};
            ThreatTierRestore(currentLevel,tier,0);
            CHECK(UiThemeTier()==tier && UiFieldAccent()==historical[tier]);
            const int scaleNow=UiFieldCombine()&&TextScale()>2?2:TextScale();
            const int lineH=FONT_H*scaleNow,gap=lineH+UIS(8);
            const int bottom=gap+lineH>UIS(60)?gap+lineH:UIS(60);
            const int label=(TextSmallLiteralWidth(Tr("LIGHT","手电"))-2)*scaleNow;
            const int x0=UIS(20)+label+UIS(14),x1=x0+UIS(100),y=winH-bottom-UIS(5);
            Render3D();
            unsigned snapshot[MAX_SCREEN];CHECK(x1>x0 && x1<=renderW && y>0 && y<renderH);
            for(int x=x0;x<x1;++x)snapshot[x]=pixels[(size_t)y*renderW+x];
            inspectedMeters=0;headerAccent=0;DrawHUD();CHECK(inspectedMeters==2);CHECK(headerAccent==historical[tier]);
            int restored=0;
            for(int x=x0;x<x1;++x)if(snapshot[x]==pixels[(size_t)y*renderW+x])++restored;
            CHECK(restored==x1-x0); /* historical slab changed every pixel here */
            Frame();
            char name[32];snprintf(name,sizeof name,"horror-tier-%d",tier+1);Capture(out,name);
        }
    }
#endif

#ifdef CANITY_FIELD_HUD_PROBE
    /* Read the *painted* objective in both languages on real and forced routes.
       One floor can use a fuse counter, an unpowered breaker, three independent
       feeder lines, or an open exit. Carry an amount unrelated to the bank. */
    trainingMode=guideMode=protocolRun.story=isMapOpen=0;
    protocolRun.flags=0;hudDetail=1;hiddenIn=-1;air.phase=AIR_OUT;air.enabled=1;
    carryGold=2345;fusesHeld=1;fusesNeeded=3;breakerOpen=0;grid257=(Circuit257){0};
    n=0;DrawHUD();CHECK(Find(Tr("FIND FUSES 1/3","搜集保险丝 1/3"),0)!=NULL);
    CHECK(coinFrame.left>winW*3/4 && coinFrame.right<walletDigits.left && walletDigits.right<=winW);
    CHECK(coinFrame.top<winH/8 && coinFrame.bottom<=winH);
    int toneMask=0;const unsigned brass[]={0x604025,0xa16b37,0xdaab58,0xffdd8b};
    for(int y=coinFrame.top*renderH/winH;y<coinFrame.bottom*renderH/winH;y++)
        for(int x=coinFrame.left*renderW/winW;x<coinFrame.right*renderW/winW;x++)
            for(int c=0;c<4;c++)if((pixels[(size_t)y*renderW+x]&0xffffff)==brass[c])toneMask|=1<<c;
    CHECK(toneMask==15);
    fusesHeld=3;n=0;DrawHUD();CHECK(Find(Tr("ACTIVATE BREAKER","接通配电箱"),0)!=NULL);
    currentLevel=2;posX=spawnX;posY=spawnY;breaker.active=1;CircuitBuild();
    CHECK(CircuitIndependent() && grid257.count==3);
    if(grid257.count==3){
        n=0;DrawHUD();CHECK(Find(Tr("CONNECT LINES 0/3","接通回路 0/3"),0)!=NULL);
        CHECK(CircuitPull(2));n=0;DrawHUD();
        CHECK(Find(Tr("CONNECT LINES 1/3","接通回路 1/3"),0)!=NULL);
        CHECK(CircuitPanelDone(2) && !CircuitPanelDone(0));
        CHECK(Find("1",0)!=NULL && Find("2",0)!=NULL && Find("3",0)!=NULL);
    }
    breakerOpen=1;n=0;DrawHUD();CHECK(Find(Tr("REACH EXIT","前往出口"),0)!=NULL);
#endif

    printf("HUD %s window=%dx%d backing=%dx%d caption=%dpx: %d assertions, %d failures\n",
           zh?"zh":"en",width,height,renderW,renderH,scale*FONT_H,checks,errors);
    ShutdownWorkers();return errors?1:0;
}
