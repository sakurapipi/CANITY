#include "common.h"
#include "art.h"
#include "control_effect.h"
#include "game.h"
#include "help_book.h"
#include "lang.h"
#include "loop_api.h"
#include "loop_private.h"
#include "perception.h"
#include "plat.h"
#include "present_api.h"
#include "render.h"
#include "state.h"
#include "shop.h"
#include "calibration.h"
#include "tactical_tools.h"
#include "ui.h"
#include "ui_theme.h"
#include "ui_menu.h"
#include "wrench.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int assertions, failures, cues, context, queries, noMatch, skillDescription, skillPrice, eventX, eventY;
static int testWidth=1280, testHeight=720;
typedef struct { int x,y,w,h,seen; } HudGeometry;
static HudGeometry hudLine[3];
static int hudProbe,subtitleProbe;
static int rhythmProbe, rhythmJudge, rhythmGain, rhythmAggregate;
int __wrap_MusicPrepareForCalibration(void){return 1;} /* Audio hardware is not needed for chart timing. */
static RECT subtitleInkBox;
#define VERIFY(x) do { ++assertions; if (!(x)) { ++failures; fprintf(stderr,"line %d: %s\n",__LINE__,#x); } } while(0)

int __wrap_PlatFocused(void){return 1;}
static int leftMouseHeld,rightMouseHeld;
int __wrap_PlatKeyDown(int k){
    return k==VK_LBUTTON?leftMouseHeld:k==VK_RBUTTON?rightMouseHeld:0;
}
void __wrap_PlatShowCursor(int visible){(void)visible;}
void __wrap_PlatSetCapture(int capture){(void)capture;}
void __wrap_PlatCenterCursor(void){}
void __wrap_PlatWindowSize(int*w,int*h){if(w)*w=testWidth;if(h)*h=testHeight;}
unsigned* __wrap_PlatAcquireTarget(int w,int h){
    static unsigned buffer[2560*1440];(void)w;(void)h;return buffer;
}
void __real_UiDrawFloatingText(int,int,const char*,unsigned,int);
void __wrap_UiDrawFloatingText(int x,int y,const char *text,unsigned color,int scale){
    if(hudProbe){
        int i=!strncmp(text,"LEVEL ",6)?0:!strncmp(text,"PRESSURE ",9)?1:
              !strncmp(text,"SANITY:",7)?2:-1;
        if(i>=0){
            const int w=((TextSmallLiteralWidth(text)-2)*scale*winW+renderW-1)/renderW;
            const int h=(FONT_H*scale*winH+renderH-1)/renderH;
            hudLine[i]=(HudGeometry){x,y,w,h,1};
        }
    }
    __real_UiDrawFloatingText(x,y,text,color,scale);
}
void __real_DrawTextWin(int x,int y,const char *text,unsigned color);
void __wrap_DrawTextWin(int x,int y,const char *text,unsigned color){
    if(!strcmp(text,"COST 250"))++skillPrice;
    __real_DrawTextWin(x,y,text,color);
}
void __real_DrawTextSmallLiteralWin(int x,int y,const char *text,unsigned color);
void __wrap_DrawTextSmallLiteralWin(int x,int y,const char *text,unsigned color){

    __real_DrawTextSmallLiteralWin(x,y,text,color);
}

void __real_UiDrawLiteralAtScale(int,int,const char*,unsigned,int);
void __wrap_UiDrawLiteralAtScale(int x,int y,const char *text,unsigned color,int scale){
    if(!strcmp(text,"QUICK PRESSES SHORTEN THE WEB"))++context;
    if(!strncmp(text,"MASH H",6) || !strncmp(text,"WAIT ",5))++cues;
    if(subtitleProbe && !strcmp(text,Tr("QUICK PRESSES SHORTEN THE WEB","快速连按可缩短束缚")))
        subtitleInkBox=(RECT){x,y,x+((TextSmallLiteralWidth(text)-2)*scale*winW+renderW-1)/renderW,
                             y+(FONT_H*scale*winH+renderH-1)/renderH};
    if(!strcmp(text,"SEARCH: SILENTQQQ") || !strcmp(text,"SEARCH: SILENT"))++queries;
    if(!strcmp(text,"NO MATCHING SKILL"))++noMatch;
    if(rhythmProbe){
        if(!strcmp(text,Tr("GOOD","良好")))++rhythmJudge;
        if(strstr(text,"1.2") && strstr(text,"2.2"))++rhythmGain;
        if(strstr(text,Tr("RECOVERED","已恢复")) || strstr(text,Tr("SAN +","理智+")))++rhythmAggregate;
    }
    __real_UiDrawLiteralAtScale(x,y,text,color,scale);
}

void __real_DrawTextMediumLiteralWin(int x,int y,const char *text,unsigned color);
void __wrap_DrawTextMediumLiteralWin(int x,int y,const char *text,unsigned color){
    if(strstr(text,"6/8/10 cells"))++skillDescription;
    if(!strcmp(text,"BLOOD MOON") || !strcmp(text,"BLOOD")){eventX=x;eventY=y;}
    __real_DrawTextMediumLiteralWin(x,y,text,color);
}

static void text(const char *s){while(*s)HelpBookText((unsigned char)*s++);}
static void search_contract(void){
    currentState=STATE_HELP;
    HelpBookKey('3');HelpBookText('3');
    text("SILENTQQQ");
    queries=noMatch=0;
    HelpBookDraw();
    VERIFY(queries==1 && noMatch==1);
    HelpBookKey(VK_BACK);HelpBookKey(VK_BACK);HelpBookKey(VK_BACK);
    queries=noMatch=0;
    HelpBookDraw();
    VERIFY(queries==1 && noMatch==0);
}
static int setting_row(int *val) {
    int ids[SETTING_COUNT];
    int n=PageItems(ids);
    for(int i=0;i<n;i++)if(settings[ids[i]].value==val)return i;
    return -1;
}
static void setting_key(int key){
    CanityKeyDown(key,0);CanityKeyUp(key);
}
static void click_logical(int x,int y){
    PlatPresentRect frame=PresentRectForClient(testWidth,testHeight);
    int cx=frame.dx+(x*frame.dw+winW-1)/winW;
    int cy=frame.dy+(y*frame.dh+winH-1)/winH;
    WindowProc(NULL,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(cx,cy));
    WindowProc(NULL,WM_LBUTTONUP,0,MAKELPARAM(cx,cy));
}
static void display_contract(void){
    currentState=STATE_SETTINGS;
    settingsPage=SETPAGE_DISPLAY;
    int resolution=setting_row(&resIndex),quality=setting_row(&renderScaleIndex);
    VERIFY(resolution>=0 && quality>=0 && resolution!=quality);
    if(resolution<0 || quality<0)return;
    int twoK=-1;
    for(int i=0;i<RES_COUNT;i++)if(resolutions[i][0]==2560 && resolutions[i][1]==1440)twoK=i;
    VERIFY(twoK>=0);
    if(twoK<0)return;

    /* Default Auto remains valid and Fullscreen no longer disables the picker. */
    testWidth=800;testHeight=600;isFullscreen=1;
    VERIFY(resIndex==RES_AUTO);
    InitPixels();SyncWindowSize();
    VERIFY(strstr(UiMenuAccessibleLabel(resolution),"Render Resolution: Auto")!=NULL);
    settingsSelection=resolution;setting_key(VK_RETURN);
    VERIFY(settingsPopupOpen && popupSelection==RES_AUTO);
    if(!settingsPopupOpen)return;
    setting_key(VK_UP); /* The existing preset order puts 2560x1440 before Auto. */
    VERIFY(popupSelection==twoK);
    setting_key(VK_RETURN);
    VERIFY(isFullscreen && resIndex==twoK && renderW==2560 && renderH==1440);
    VERIFY(strstr(UiMenuAccessibleLabel(resolution),"2560x1440")!=NULL);
    unsigned *target2K=pixels;
    for(int n=0;n<5;n++){
        int i=n%4;  /* Verify the return trip Minimal -> High restores live detail. */
        settingsSelection=quality;setting_key(VK_RETURN);
        VERIFY(settingsPopupOpen && settings[popupItem].value==&renderScaleIndex);
        if(!settingsPopupOpen)return;
        while(popupSelection!=i)setting_key(VK_DOWN);
        setting_key(VK_RETURN);
        VERIFY(renderScaleIndex==i && resIndex==twoK && renderW==2560 && renderH==1440 && pixels==target2K);
        if (ArtStyleDoll()) VERIFY((craftTex!=NULL)==(i<3));
        VERIFY(strstr(UiMenuAccessibleLabel(quality),"Graphics Quality:")!=NULL &&
               strchr(UiMenuAccessibleLabel(quality),'%')==NULL);
    }

    /* At 800x600 every selected list value fits the visible modal bounds.
       Mouse clicks use those exact same rows, including after keyboard scroll. */
    resIndex=0;InitPixels();SyncWindowSize();settingsPopupOpen=0;
    settingsSelection=resolution;setting_key(VK_RETURN);
    VERIFY(settingsPopupOpen && renderW==800 && renderH==600);
    if(!settingsPopupOpen)return;
    for(int i=0;i<settings[popupItem].count;i++){
        popupSelection=i;
        MenuGeo p=GetPopupGeo();RECT r=RowRect(p,i);
        VERIFY(i>=p.scrollOffset && i<p.scrollOffset+p.maxVisibleRows && r.top>=p.panel.top &&
               r.bottom<=p.panel.bottom && TextWidthWin(settings[popupItem].options[i])<=r.right-r.left);
    }
    popupSelection=twoK;
    RECT r=RowRect(GetPopupGeo(),twoK);
    int y=(r.top+r.bottom)/2;
    click_logical(r.right,y);
    VERIFY(settingsPopupOpen && resIndex==0);
    click_logical((r.left+r.right)/2,y);
    VERIFY(!settingsPopupOpen && resIndex==twoK && isFullscreen && renderScaleIndex==0 &&
           renderW==2560 && renderH==1440);
    printf("Native resolution settings tested: Auto, fullscreen 2560x1440, independent quality, narrow mouse picker\n");
}

static void rebind_contract(void){
    currentState=STATE_SETTINGS;
    g_bindings[ACT_MAP]='M';tactical.key[0]='U';
    rebindingAct=ACT_MAP;rebindConflict=-1;
    CanityKeyDown('U',0);
    VERIFY(rebindingAct==ACT_MAP && rebindConflict>=ACT_COUNT &&
           g_bindings[ACT_MAP]=='M' && tactical.key[0]=='U');
    CanityKeyDown('U',1);
    VERIFY(rebindingAct==ACT_MAP && tactical.key[0]=='U');
    CanityKeyUp('U');CanityKeyDown(VK_ESCAPE,0);CanityKeyUp(VK_ESCAPE);
    VERIFY(rebindingAct<0 && g_bindings[ACT_MAP]=='M' && tactical.key[0]=='U');

    rebindingAct=ACT_MAP;rebindConflict=-1;
    CanityKeyDown('U',0);CanityKeyUp('U');CanityKeyDown('U',0);CanityKeyUp('U');
    VERIFY(rebindingAct<0 && g_bindings[ACT_MAP]=='U' && tactical.key[0]==0);
    tactical.key[1]='I';
    rebindingAct=ACT_MAP;rebindConflict=-1;
    int pawnKey=g_bindings[ACT_PAWN];VERIFY(pawnKey>0);
    CanityKeyDown(pawnKey,0);CanityKeyUp(pawnKey);
    VERIFY(rebindingAct==ACT_MAP && rebindConflict==ACT_PAWN);
    CanityKeyDown(pawnKey,0);CanityKeyUp(pawnKey);
    VERIFY(rebindingAct<0 && g_bindings[ACT_MAP]==pawnKey && tactical.key[1]=='I');
}

static void mouse_rebinding_contract(void){
    int saved[ACT_COUNT];
    memcpy(saved,g_bindings,sizeof saved);
    currentState=STATE_PLAYING;
    isMapOpen=mapFullScreen=0;
    CanityKeyDown(VK_TAB,0);
    VERIFY(isMapOpen && !mapFullScreen);
    CanityKeyUp(VK_TAB);
    VERIFY(!isMapOpen && !mapFullScreen);
    CanityKeyDown(VK_TAB,0);CanityKeyUp(VK_TAB);
    VERIFY(!isMapOpen && !mapFullScreen);
    CanityKeyDown(VK_ESCAPE,0);
    VERIFY(currentState==STATE_PAUSED);
    CanityKeyDown(VK_ESCAPE,1);
    VERIFY(currentState==STATE_PAUSED);
    CanityKeyUp(VK_ESCAPE);
    CanityKeyDown(VK_ESCAPE,0);
    VERIFY(currentState==STATE_PLAYING);
    CanityKeyUp(VK_ESCAPE);

    /* Settings capture and ordinary gameplay both use actual Win32 dispatch. */
    currentState=STATE_SETTINGS; rebindingAct=ACT_MAP; rebindConflict=-1;
    WindowProc(NULL,WM_MBUTTONDOWN,0,0);
    VERIFY(rebindingAct<0 && g_bindings[ACT_MAP]==VK_MBUTTON);
    currentState=STATE_PLAYING;
    WindowProc(NULL,WM_MBUTTONDOWN,0,0);
    VERIFY(isMapOpen && mapFullScreen);
    WindowProc(NULL,WM_MBUTTONUP,0,0);
    WindowProc(NULL,WM_MBUTTONDOWN,0,0);
    VERIFY(!isMapOpen && !mapFullScreen);
    WindowProc(NULL,WM_MBUTTONUP,0,0);

    g_bindings[ACT_THROW]='T';
    g_bindings[ACT_PAUSE]=VK_RBUTTON;
    WindowProc(NULL,WM_RBUTTONDOWN,0,0);
    VERIFY(currentState==STATE_PAUSED);
    g_bindings[ACT_MENU_CANCEL]=VK_RBUTTON;
    WindowProc(NULL,WM_RBUTTONUP,0,0);
    WindowProc(NULL,WM_RBUTTONDOWN,0,0);
    VERIFY(currentState==STATE_PLAYING);
    WindowProc(NULL,WM_RBUTTONUP,0,0);

    g_bindings[ACT_CANCEL_CHARGE]='J';
    g_bindings[ACT_FLASHLIGHT]=VK_LBUTTON;
    flashlightOn=0;battery=80;
    WindowProc(NULL,WM_LBUTTONDOWN,0,0);
    VERIFY(flashlightOn);
    WindowProc(NULL,WM_LBUTTONUP,0,0);
    WindowProc(NULL,WM_LBUTTONDOWN,0,0);
    VERIFY(!flashlightOn);
    WindowProc(NULL,WM_LBUTTONUP,0,0);

    const char *wrench=NULL,*ultimate=NULL;
    for(int j=0;j<SETTING_COUNT;j++){
        if(settings[j].value==&g_bindings[ACT_CANCEL_CHARGE])wrench=settings[j].name;
        if(settings[j].value==&g_bindings[ACT_SWING])ultimate=settings[j].name;
    }
    VERIFY(wrench && !strcmp(wrench,"Wrench / Cancel Throw"));
    VERIFY(ultimate && !strcmp(ultimate,"Run Ultimate"));
    memcpy(g_bindings,saved,sizeof saved);
    LoopClearInputEdges();
}

static void cancel_throw_edge_contract(void){
    const int savedThrow=g_bindings[ACT_THROW],savedWrench=g_bindings[ACT_CANCEL_CHARGE];
    const float dt=1.f/120.f;
    currentState=STATE_PLAYING;
    isMapOpen=mapFullScreen=0;
    throwCd=wrenchCd=wrenchSwingT=0;
    g_bindings[ACT_THROW]='U';g_bindings[ACT_CANCEL_CHARGE]='Y';
    LoopClearInputEdges();LoopCancelTransientInput();
    Update(dt);
    CanityKeyDown('U',0);
    for(int i=0;i<8;i++)Update(dt);
    VERIFY(isCharging);
    CanityKeyDown('Y',0);
    Update(dt);
    VERIFY(!isCharging);
    for(int i=0;i<8;i++)Update(dt);
    VERIFY(wrenchCharge==0);
    CanityKeyUp('Y');CanityKeyUp('U');Update(dt);
    VERIFY(wrenchSwingT==0 && wrenchCd==0);
    PlatSleepMs(260);
    CanityKeyDown('Y',0);
    for(int i=0;i<8;i++)Update(dt);
    VERIFY(wrenchCharge>0);
    CanityKeyUp('Y');Update(dt);
    VERIFY(wrenchSwingT>0 && wrenchCd>0);

    /* Same-frame press of both bindings gives cancellation ownership too. */
    wrenchSwingT=wrenchCd=throwCd=0;
    CanityKeyDown('U',0);CanityKeyDown('Y',0);Update(dt);
    VERIFY(!isCharging);
    for(int i=0;i<8;i++)Update(dt);
    CanityKeyUp('Y');CanityKeyUp('U');Update(dt);
    VERIFY(wrenchSwingT==0 && wrenchCd==0);
    g_bindings[ACT_THROW]=savedThrow;g_bindings[ACT_CANCEL_CHARGE]=savedWrench;
    LoopClearInputEdges();LoopCancelTransientInput();
}

static void cancel_throw_mouse_contract(void){
    const int savedThrow=g_bindings[ACT_THROW],savedWrench=g_bindings[ACT_CANCEL_CHARGE];
    const float dt=1.f/120.f;
    currentState=STATE_PLAYING;
    throwCd=wrenchCd=wrenchSwingT=0;
    g_bindings[ACT_THROW]=VK_RBUTTON;g_bindings[ACT_CANCEL_CHARGE]=VK_LBUTTON;
    LoopClearInputEdges();LoopCancelTransientInput();Update(dt);
    rightMouseHeld=1;WindowProc(NULL,WM_RBUTTONDOWN,0,0);
    for(int i=0;i<8;i++)Update(dt);
    VERIFY(isCharging);
    leftMouseHeld=1;WindowProc(NULL,WM_LBUTTONDOWN,0,0);
    Update(dt);
    VERIFY(!isCharging);
    for(int i=0;i<8;i++)Update(dt);
    VERIFY(wrenchCharge==0);
    leftMouseHeld=rightMouseHeld=0;
    WindowProc(NULL,WM_LBUTTONUP,0,0);WindowProc(NULL,WM_RBUTTONUP,0,0);
    Update(dt);
    VERIFY(wrenchSwingT==0 && wrenchCd==0);
    PlatSleepMs(260);
    leftMouseHeld=1;WindowProc(NULL,WM_LBUTTONDOWN,0,0);
    for(int i=0;i<8;i++)Update(dt);
    VERIFY(wrenchCharge>0);
    leftMouseHeld=0;WindowProc(NULL,WM_LBUTTONUP,0,0);
    Update(dt);
    VERIFY(wrenchSwingT>0 && wrenchCd>0);
    g_bindings[ACT_THROW]=savedThrow;g_bindings[ACT_CANCEL_CHARGE]=savedWrench;
    LoopClearInputEdges();LoopCancelTransientInput();
}

static void rhythm_contract(void){
    currentState=STATE_SAFEHOUSE;
    shopPage=SHP_REST;shopRow=4;
    /* Model the chart's final frame with the key still physically held. */
    calibActive=1;CanityKeyDown('W',0);
    calibActive=0;
    CanityKeyDown('W',1);CanityKeyDown('W',1);
    VERIFY(shopRow==4);
    CanityKeyUp('W');CanityKeyDown('W',0);
    VERIFY(shopRow==3);
}

/* Detect a field of the panel's composite color, left of the rhythm chart. */
static int cover_status_panel_pixel(void){
    int matches=0;
    for(int y=renderH*58/100;y<renderH*98/100;y++)
        for(int x=5;x<renderW/20;x++)
            {
                unsigned c=pixels[(size_t)y*renderW+x];
                int r=(c>>16)&255,g=(c>>8)&255,b=c&255;
                /* P5 uses 96% #10151a composited over the slit mask. */
                if(r>=14&&r<=17&&g>=19&&g<=22&&b>=23&&b<=27&&++matches>=64)return 1;
            }
    return 0;
}

static void rhythm_frame_capture(const char *tag,const char *stage){
    const char *dir=getenv("CANITY_TEST_RHYTHM_FRAMES");
    if(!dir || !*dir)return;
    char path[1024];
    snprintf(path,sizeof path,"%s/%s-%s.ppm",dir,tag,stage);
    FILE *out=fopen(path,"wb");
    VERIFY(out!=NULL);
    if(!out)return;
    fprintf(out,"P6\n%d %d\n255\n",renderW,renderH);
    for(size_t i=0;i<(size_t)renderW*renderH;i++){
        const unsigned c=pixels[i];
        const unsigned char rgb[]={(unsigned char)(c>>16),(unsigned char)(c>>8),(unsigned char)c};
        fwrite(rgb,1,3,out);
    }
    VERIFY(fclose(out)==0);
}

static void rhythm_cover_status_contract(int language,int compact,const char *tag){
    CalibResetRun();
    LoopClearInputEdges();
    currentState=STATE_PLAYING;g_lang=language;hiddenIn=0;
    const int savedResolution=resIndex;
    isFullscreen=0;renderScaleIndex=compact?3:0;
    testWidth=compact?800:2560;testHeight=compact?600:1440;
    for(int i=0;i<RES_COUNT;i++)
        if(resolutions[i][0]==testWidth && resolutions[i][1]==testHeight){resIndex=i;break;}
    InitPixels();SyncWindowSize();
    VERIFY(renderW==testWidth && renderH==testHeight);
    sanity=22;battery=10;stamina=40;
    RenderFrame();
    VERIFY(cover_status_panel_pixel());
    rhythm_frame_capture(tag,"cover");

    CanityKeyDown(VK_SPACE,0);
    CalibHandleInput(0);
    CanityKeyUp(VK_SPACE);
    VERIFY(calibActive && CalibReadyState()==1);
    RenderFrame();
    VERIFY(!cover_status_panel_pixel());
    rhythm_frame_capture(tag,"ready");

    CanityKeyDown('Q',0);CanityKeyUp('Q');
    CalibTick(1.3f);
    int first=-1;
    float firstOffset=1e5f;
    for(int i=0;i<CalibNoteCount();i++){
        const float offset=CalibNoteOffset(i);
        if(offset>0 && offset<firstOffset){first=i;firstOffset=offset;}
    }
    VERIFY(first>=0);
    if(first>=0){
        const int lane=CalibNoteLane(first), key="QWER"[lane];
        CalibTick(firstOffset-.15f);
        sanity=22;battery=10; /* Isolate per-note gain from passive recovery. */
        CanityKeyDown(key,0);CanityKeyUp(key);
        VERIFY(CalibLaneJudgement(lane)==1 && CalibCombo()==1);
        VERIFY(fabsf(CalibLastGain(lane,0)-1.2f)<.001f && fabsf(sanity-23.2f)<.001f);
        VERIFY(fabsf(CalibLastGain(lane,1)-2.2f)<.001f && fabsf(battery-12.2f)<.001f);
        rhythmJudge=rhythmGain=rhythmAggregate=0; rhythmProbe=1;
        RenderFrame();
        rhythmProbe=0;
        VERIFY(!cover_status_panel_pixel() && rhythmJudge==1 && rhythmGain==1 && rhythmAggregate==1);
        rhythm_frame_capture(tag,"good");
    }
    CanityKeyDown(VK_ESCAPE,0);CanityKeyUp(VK_ESCAPE);
    VERIFY(!calibActive && hiddenIn==0 && calibCooldown>0.0f && pickupMsg!=NULL);
    RenderFrame();
    VERIFY(cover_status_panel_pixel());
    rhythm_frame_capture(tag,"exit");
    hiddenIn=-1;CalibResetRun();LoopClearInputEdges();
    g_lang=LANG_EN;resIndex=savedResolution;
    printf("Rhythm cover HUD: %s backing %dx%d, client %dx%d\n",tag,renderW,renderH,clientW,clientH);
}

static void rhythm_cover_status_all(void){
    rhythm_cover_status_contract(LANG_EN,0,"en-qhd");
    rhythm_cover_status_contract(LANG_ZH,0,"zh-qhd");
    rhythm_cover_status_contract(LANG_EN,1,"en-compact");
    rhythm_cover_status_contract(LANG_ZH,1,"zh-compact");
}

static void details_contract(void){
    currentState=STATE_HUB;
    isFullscreen=0;renderScaleIndex=0;
    testWidth=2251;testHeight=1203;InitPixels();SyncWindowSize();
    hubSelection=0;skillDescription=skillPrice=0;
    DrawSkillTree();
    VERIFY(skillDescription==1 && skillPrice==1);

    /* The real event card must be outside the real pause-menu panel. */
    currentState=STATE_PAUSED;levelEvent=EV_BLOOD_MOON;
    renderScaleIndex=3;testWidth=800;testHeight=600;InitPixels();SyncWindowSize();
    MenuGeo pause=GetMenuGeo();
    eventX=eventY=-1;RenderFrame();
    VERIFY(eventY<0 || eventX>=pause.panel.right || eventY>=pause.panel.bottom);
}

static void campaign_header_contract(void){
    const int oldRes=resIndex;
    const int w=testWidth,h=testHeight,quality=renderScaleIndex,prev=campaignMode,stage=campaignStage,level=currentLevel;
    const GameState state=currentState;
    campaignMode=1;campaignStage=2;currentLevel=4;carryGold=1931;currentState=STATE_PLAYING;
    const int sizes[][3]={{1503,829,0},{800,600,0},{800,600,3}};
    for(unsigned n=0;n<sizeof sizes/sizeof sizes[0];n++){
        testWidth=sizes[n][0];testHeight=sizes[n][1];renderScaleIndex=sizes[n][2];
        resIndex=n==0?RES_AUTO:0; /* Distinct actual rasters even after an explicit 2K test. */
        InitPixels();SyncWindowSize();memset(hudLine,0,sizeof hudLine);hudProbe=1;
        DrawHUD();hudProbe=0;
        for(int i=0;i<3;i++){
            HudGeometry a=hudLine[i];
            VERIFY(a.seen && a.x>=0 && a.x+a.w<=winW && a.y>=0 && a.y+a.h<=winH);
            for(int j=0;j<i;j++){
                const HudGeometry b=hudLine[j];
                VERIFY(a.x+a.w<=b.x || b.x+b.w<=a.x || a.y+a.h<=b.y || b.y+b.h<=a.y);
            }
        }
    }
    resIndex=oldRes;testWidth=w;testHeight=h;renderScaleIndex=quality;campaignMode=prev;campaignStage=stage;currentLevel=level;currentState=state;
    InitPixels();SyncWindowSize();
}


/* Inspect the actual bitmap glyphs painted by the menu, not strlen/estimated
 * widths. A throwaway native framebuffer also exercises pointer geometry. */
void DrawPopupPanel(void);
void DrawPopupText(void);
static RECT ink_bounds(unsigned ink, int y0, int y1) {
    RECT b={renderW,renderH,-1,-1};
    if(y0<0)y0=0;
    if(y1>renderH)y1=renderH;
    for(int y=y0;y<y1;y++)for(int x=0;x<renderW;x++)
        if(pixels[(size_t)y*renderW+x]==ink){
            if(x<b.left)b.left=x;
            if(x>b.right)b.right=x;
            if(y<b.top)b.top=y;
            if(y>b.bottom)b.bottom=y;
        }
    return b;
}
static int ink_inside(RECT ink,RECT box){
    return ink.right>=ink.left && ink.left>=box.left && ink.right<box.right &&
           ink.top>=box.top && ink.bottom<box.bottom;
}
static void settings_ink_contract(void){
    const int sizes[][2]={{640,360},{800,600},{1920,1080},{2560,1440}};
    const int pages[]={SETPAGE_DISPLAY,SETPAGE_GAME,SETPAGE_ACT};
    const int oldBudget=pixelBudget; pixelBudget=2560*1440;
    currentState=STATE_SETTINGS;renderScaleIndex=0;resIndex=RES_AUTO;
    for(size_t n=0;n<sizeof sizes/sizeof sizes[0];n++){
        testWidth=sizes[n][0];testHeight=sizes[n][1];InitPixels();SyncWindowSize();
        VERIFY(renderW==testWidth && renderH==testHeight);
        for(int lang=LANG_EN;lang<=LANG_ZH;lang++){
            g_lang=lang;
            currentState=STATE_PLAYING;ControlReset();ControlBeginTimed(CTRL_SPIDER_WEB,5,.5f,1);qteHint=1;
            subtitleInkBox=(RECT){0};subtitleProbe=1;DrawHUD();subtitleProbe=0;
            VERIFY(subtitleInkBox.right>subtitleInkBox.left && subtitleInkBox.left>=0 &&
                   subtitleInkBox.right<=winW && subtitleInkBox.top>=0 &&
                   subtitleInkBox.bottom<=winH/2-UIS(64));
            ControlReset();currentState=STATE_SETTINGS;
            for(size_t j=0;j<sizeof pages/sizeof pages[0];j++){
                settingsPage=pages[j];settingsPopupOpen=0;
                int ids[SETTING_COUNT],count=PageItems(ids);
                for(int i=0;i<count;i++){
                    settingsSelection=i;menuScrollOffsets[STATE_SETTINGS]=i;
                    MenuGeo g=GetMenuGeo();RECT box=RowRect(g,i);
                    memset(pixels,0,(size_t)renderW*renderH*sizeof(*pixels));
                    UiDrawMenuPages();
                    /* Focus ink is now a theme role rather than the old fixed green.
                       Still require actual ink pixels wholly inside the hit rectangle. */
                    RECT ink=ink_bounds(UI_EDGE_HOT,box.top-4,box.bottom+4);
                    VERIFY(ink_inside(ink,box));
                    VERIFY(MenuPointerRowAt(g,(box.left+box.right)/2,(box.top+box.bottom)/2)==i);
                    VERIFY(MenuPointerRowAt(g,box.right,(box.top+box.bottom)/2)==-1);
                    if(settings[ids[i]].fvalue==&gammaValue){
                        settingsPopupOpen=1;popupItem=ids[i];MenuGeo m=GetPopupGeo();
                        memset(pixels,0,(size_t)renderW*renderH*sizeof(*pixels));
                        DrawPopupPanel();DrawPopupText();
                        const int gap=UIS(3),h=TextHeightWin();
                        RECT a=ink_bounds(UI_INK_DIM,m.panel.bottom-gap-h,m.panel.bottom-gap);
                        RECT b=ink_bounds(UI_INK_DIM,m.panel.bottom-2*gap-2*h,m.panel.bottom-2*gap-h);
                        VERIFY(ink_inside(a,m.panel) && ink_inside(b,m.panel) && b.bottom<a.top);
                        VERIFY(b.top>=SliderTrackRect(m).bottom+UIS(10)+h);
                        settingsPopupOpen=0;
                    }
                    if(settings[ids[i]].value==&pitchLookEnabled){
                        const char* inputHint=Tr("Mouse Y","鼠标纵向");
                        VERIFY(strstr(UiMenuAccessibleLabel(i),inputHint)!=NULL);
                        printf("Pitch %s %dx%d: ink [%ld,%ld] inside row [%ld,%ld)\n",
                               lang==LANG_EN?"EN":"ZH",renderW,renderH,ink.left,ink.right,box.left,box.right);
                        settingsPopupOpen=1;popupItem=ids[i];
                        for(int v=0;v<2;v++){
                            popupSelection=v;MenuGeo m=GetPopupGeo();RECT r=RowRect(m,v);
                            memset(pixels,0,(size_t)renderW*renderH*sizeof(*pixels));
                            DrawPopupPanel();DrawPopupText();
                            RECT warningInk=ink_bounds(UI_WARN,m.panel.top,m.firstY);
                            VERIFY(ink_inside(warningInk,m.panel) && warningInk.bottom<m.firstY);
                            VERIFY(ink_inside(ink_bounds(UI_EDGE_HOT,r.top-2,r.bottom+2),r));
                            VERIFY(MenuPointerRowAt(m,(r.left+r.right)/2,(r.top+r.bottom)/2)==v);
                        }
                        settingsPopupOpen=0;
                    }
                }
            }
        }
    }
    pixelBudget=oldBudget;g_lang=LANG_EN;
}
/* P6 replaces the eye cutout with peripheral red/copper breathing.
   Assert actual painted pixels, intensity/temporal variation, no center
   obstruction, and mute/map/HUD modal fences rather than accepting absence. */
static int sample_edge(double t,int *interior,unsigned *hash){
    g_timeSec=t;
    memset(pixels,0,(size_t)renderW*renderH*sizeof(*pixels));UiDreamFrame();
    const int guard=UIS(8)*renderW/winW+2;
    int count=0;*hash=2166136261u;*interior=0;
    for(int y=0;y<renderH;y++)for(int x=0;x<renderW;x++){
        unsigned pix=pixels[(size_t)y*renderW+x];
        if(x>=guard && x<renderW-guard){*interior+=pix!=0;continue;}
        if(pix){*hash=(*hash^pix)*16777619u;count++;}
    }
    return count;
}
static void eyes_contract(void){
    unsigned h0,h1,h2;int interior;
    resIndex=0;testWidth=800;testHeight=600;InitPixels();SyncWindowSize();
    currentState=STATE_PLAYING;vignetteOn=1;hiddenIn=-1;isMapOpen=mapFullScreen=0;
    sanity=.621f*SanityMax();
    VERIFY(sample_edge(0,&interior,&h0)==0 && !interior);
    sanity=.2f*SanityMax();
    int open=sample_edge(0,&interior,&h0);
    VERIFY(open>0 && !interior);
    VERIFY(sample_edge(1.4,&interior,&h1)>0 && h0!=h1 && !interior);
    VERIFY(sample_edge(0,&interior,&h2)==open && h0==h2 && !interior);
    vignetteOn=0;VERIFY(sample_edge(0,&interior,&h1)==0 && !interior);
    vignetteOn=1;isMapOpen=mapFullScreen=1;VERIFY(sample_edge(1,&interior,&h1)==0 && !interior);
    isMapOpen=mapFullScreen=0;currentState=STATE_PAUSED;
    VERIFY(sample_edge(0,&interior,&h1)==0 && !interior);
    printf("Peripheral stress: %d painted edge pixels, no center obstruction\n",open);
}
int main(int argc,char **argv){
    g_lang=LANG_EN;
    InitPixels();SyncWindowSize();
    if(argc==2 && !strcmp(argv[1],"--rhythm-cover-status")){
        LoopQueueStart(START_NORMAL,0);StartGame();
        VERIFY(currentState==STATE_PLAYING);
        rhythm_cover_status_all();
        printf("Native rhythm cover HUD: %d/%d pass\n",assertions-failures,assertions);
        return failures?1:0;
    }
    search_contract();
    LoopQueueStart(START_NORMAL,0);StartGame();
    VERIFY(currentState==STATE_PLAYING);
    g_bindings[ACT_DODGE]='H';
    ControlReset();
    VERIFY(ControlBeginTimed(CTRL_SPIDER_WEB,5.0f,.5f,1.0f));
    qteHint=0;cues=context=0;DrawHUD();VERIFY(cues==1 && context==0);
    qteHint=1;cues=context=0;DrawHUD();VERIFY(cues==1 && context==1);
    ControlReset();
    BuildShadeTables();sanity=3;vignetteOn=1;g_timeSec=4;Render3D();
    g_timeSec=5;Render3D();VERIFY(perception.stress>0.5f);
    vignetteOn=0;g_timeSec=5.01;Render3D();
    VERIFY(perception.stress==0 && perception.grain==0 &&
           perception.distortion==0 && perception.contamination==0 &&
           perception.flicker==1);
    rhythm_contract();
    rhythm_cover_status_all();
    rebind_contract();
    mouse_rebinding_contract();
    cancel_throw_edge_contract();
    cancel_throw_mouse_contract();
    details_contract();
    display_contract();
    campaign_header_contract();
    settings_ink_contract();
    eyes_contract();
    printf("Windows native UI regression: %d/%d pass\n",assertions-failures,assertions);
    return failures?1:0;
}
