/* tests/domains/test_ui.c —— UI 页面层（几何缓存 / 文本工具）
 *
 * 第 1 轮（2026-11-08）：成就页从 ui.c 搬到 domain/ui/ui_pages.c 时加的。
 * AchCompute 同时服务"页面绘制"和"菜单命中测试"——它算错，
 * 玩家点得到的位置和看到的位置就会错位，所以必须有用例。
 */
#include "../test_common.h"
#include "ui.h"
#include "ui_pages.h"

extern int winW, winH;

static void test_ach_geo_stays_inside_window(void) {
    static const int sizes[3][2] = { { 1280, 720 }, { 800, 600 }, { 1920, 1080 } };
    int i;
    for (i = 0; i < 3; i++) {
        AchGeo A;
        winW = sizes[i][0];
        winH = sizes[i][1];
        AchCompute(&A);
        CHECK(A.panel.left >= 0, "achievement panel must not start left of the screen");
        CHECK(A.panel.top >= 0, "achievement panel must not start above the screen");
        CHECK(A.panel.right <= winW, "achievement panel must not overflow right");
        CHECK(A.panel.bottom <= winH, "achievement panel must not overflow bottom");
        CHECK(A.rowH > 0, "row height must be positive");
        CHECK(A.visible > 0, "at least one row must fit");
        CHECK(A.stripY2 <= A.panel.bottom, "the description strip must stay inside the panel");
    }
    winW = 1280; winH = 720;      /* 还原，别影响后面的用例 */
}

static void test_ach_geo_shrinks_rows_on_short_windows(void) {
    AchGeo big, small;
    winW = 1280; winH = 1080;
    AchCompute(&big);
    winW = 1280; winH = 400;      /* 很矮的窗口 */
    AchCompute(&small);
    CHECK(small.rowH <= big.rowH, "a shorter window must not produce taller rows");
    CHECK(small.panel.bottom <= 400, "the panel must fit the short window");
    winW = 1280; winH = 720;
}

static void test_clamp_row_text_never_overflows(void) {
    char buf[128];
    int avail;
    for (avail = 20; avail <= 200; avail += 30) {
        strcpy(buf, "ACHIEVEMENT UNLOCKED: FIRST STEPS");
        ClampRowText(buf, avail);
        CHECK(TextWidthWin(buf) <= avail, "clamped text must fit the available width");
    }
    /* 空字符串与 0 宽度不能崩 */
    ClampRowText(buf, 0);
    CHECK(buf[0] == 0, "zero available width must produce an empty string");
}


/* ==================================================================
 * 菜单截图（AD-66）
 * ------------------------------------------------------------------
 * 第 2 轮把 1,357 行菜单代码搬到 domain/ui/ui_menu.c。
 * 只跑数据测试证明不了"菜单还画得出来"——必须出图。
 * 设 CANITY_SHOT=<目录> 跑 test_runtime 就会写出 shot_menu.ppm。
 * ================================================================ */

extern void UiDrawMenuPages(void);
extern unsigned int* pixels;
extern int renderW, renderH;
extern GameState currentState;

static void write_ppm(const char* path, int w, int h, const unsigned int* px) {
    FILE* f = fopen(path, "wb");
    int i;
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (i = 0; i < w * h; i++) {
        unsigned int p = px[i];
        unsigned char rgb[3];
        rgb[0] = (unsigned char)((p >> 16) & 0xFF);
        rgb[1] = (unsigned char)((p >> 8) & 0xFF);
        rgb[2] = (unsigned char)(p & 0xFF);
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    fprintf(stderr, "  [shot] wrote %s\n", path);
}

static void test_menu_draws_without_crashing(void) {
    GameState savedState = currentState;
    int i, nonBlack = 0;

    currentState = STATE_MAIN_MENU;
    if (pixels && renderW > 0 && renderH > 0) {
        for (i = 0; i < renderW * renderH; i++) pixels[i] = 0;
        UiDrawMenuPages();
        for (i = 0; i < renderW * renderH; i++) {
            if (pixels[i] != 0) { nonBlack++; }
        }
        CHECK(nonBlack > 500, "drawing the main menu must actually put pixels on screen");
    }

    {
        const char* dir = getenv("CANITY_SHOT");
        if (dir && dir[0] && pixels && renderW > 0 && renderH > 0) {
            char path[512];
            snprintf(path, sizeof(path), "%s/shot_menu.ppm", dir);
            write_ppm(path, renderW, renderH, pixels);
        }
    }
    currentState = savedState;
}


/* ==================================================================
 * HUD 截图（AD-66）
 * ------------------------------------------------------------------
 * DrawHUD 是 1,299 行的单函数，以前没有任何视觉回归。
 * 设 CANITY_SHOT=<目录> 跑 test_runtime 会写出 shot_hud.ppm。
 * ================================================================ */

extern void DrawHUD(void);

static void test_hud_draws_without_crashing(void) {
    GameState savedState = currentState;
    int i, nonBlack = 0;

    currentState = STATE_PLAYING;
    /* 2026-11-08（实机反馈）：注入一条**长播报** + 打开 Full 档，
       这样 BOOST 行真的存在、播报也真的长 —— 才能验"压字"。
       原来这条用例的播报是空的，所以永远看不出问题。 */
    {
        extern const char* pickupMsg;
        extern float pickupMsgTimer;
        extern int hudDetail;
        extern int exitChoiceOpen, settingsPopupOpen;
        pickupMsg = "THREAT: SOUND HUNTER - blind, walks to the last sound it heard";
        pickupMsgTimer = 5.0f;
        hudDetail = 2;
        /* DrawPickupToast 有两个早退守卫：模态面板打开就不画。
           前面的用例可能把它们留成 1 —— 不清理就永远画不出来。 */
        exitChoiceOpen = 0;
        settingsPopupOpen = 0;
    }
    if (pixels && renderW > 0 && renderH > 0) {
        /* 每帧开头清矩形表 —— RenderFrame 里本来会调，测试没走那条路径。
           不清的话 dump 会把上一帧的菜单和这一帧的 HUD 混在一起，
           布局工具就会报"Hub 压在播报行上"这种假重叠。 */
        { extern void UiLayoutBegin(void); UiLayoutBegin(); }
        for (i = 0; i < renderW * renderH; i++) pixels[i] = 0;
        DrawHUD();
        /* v2.4.53 起播报是**独立函数**（DrawPickupToast），不归 DrawHUD 管。
           只画 DrawHUD 的话，这条永远进不了截图和布局 dump ——
           实机报告说"dump 里没有播报行"，一半原因就在这里。 */
        { extern void DrawPickupToast(void); DrawPickupToast(); }
        for (i = 0; i < renderW * renderH; i++) {
            if (pixels[i] != 0) { nonBlack++; }
        }
        CHECK(nonBlack > 500, "drawing the HUD must actually put pixels on screen");
    }

    {
        const char* dir = getenv("CANITY_SHOT");
        if (dir && dir[0] && pixels && renderW > 0 && renderH > 0) {
            char path[512];
            snprintf(path, sizeof(path), "%s/shot_hud.ppm", dir);
            write_ppm(path, renderW, renderH, pixels);
            /* 同时把这一帧的文字矩形落盘 —— tools/ui_layout_check.py 直接查压字 */
            { extern void DumpUILayout(const char*); DumpUILayout("ui_layout.txt"); }
        }
    }
    currentState = savedState;
}


/* ==================================================================
 * 2026-11-08（第 2 轮）：**躲柜子时不许有空白区**
 * ------------------------------------------------------------------
 * 实机反馈：进柜子后 0s / 8s / 16s 三张图都没有任何威胁提示 ——
 * 因为源码只在 <8 或 >12 格画，8~12 是空白。
 * ================================================================ */

#include "ui_pages.h"

static void test_hide_status_has_no_blank_band(void) {
    CHECK(HideStatusBand(3.0f) == 0, "3 tiles must read as 'looking for you'");
    CHECK(HideStatusBand(7.9f) == 0, "7.9 tiles is still the near band");
    CHECK(HideStatusBand(8.0f) == 1, "8.0 tiles must switch to the middle band");
    CHECK(HideStatusBand(12.0f) == 1, "12.0 tiles is still the middle band");
    CHECK(HideStatusBand(12.1f) == 2, "12.1 tiles must read as quiet");
    CHECK(HideStatusBand(1.0e9f) == 2, "no monsters at all must read as quiet");
    /* 关键：中间档必须存在，不能像以前那样"什么都不画" */
    CHECK(HideStatusBand(10.0f) >= 0, "the old 8-12 gap must be covered by a band");
}


#include "ui_theme.h"
#include "render.h"
#include "loop_api.h"
static void test_pause_has_no_dream_overflow(void){
    GameState state=currentState,previous=prevState;
    if(!pixels)InitPixels();
    size_t bytes=(size_t)renderW*renderH*sizeof(*pixels);
    unsigned int* original=malloc(bytes);
    CHECK(original!=NULL,"pause visual regression snapshot allocated");
    if(!original)return;
    memcpy(original,pixels,bytes);
    currentState=STATE_PAUSED;UiDreamFrame();
    CHECK(!memcmp(original,pixels,bytes),"pause cannot receive stray dream eye pixels");
    currentState=STATE_SETTINGS;prevState=STATE_PAUSED;UiDreamFrame();
    CHECK(!memcmp(original,pixels,bytes),"paused settings cannot receive stray dream eye pixels");
    currentState=state;prevState=previous;free(original);
}

#include "../../src/domain/render/map_markers.h"
#include "airlock.h"
#include "vertical258.h"
#include "field_p4.h"
#include "protocol.h"
#include "difficulty.h"
#include "room_theme.h"
#include "lang.h"

static void test_map_legend_modes(void) {
    const int savedStory=protocolRun.story,savedFlags=protocolRun.flags,savedStation=air.enabled;
    const int objective[]={-1,MAP_ICON_COIL,MAP_ICON_RECEIVER,MAP_ICON_SHUTTER};
    /* Legacy shelter and P6 native station, chapter previews and all three
     * active missions. New vertical/circuit/patrol icons follow actual state. */
    for(int station=0;station<=1;station++)for(int story=0;story<=3;story++)for(int active=0;active<=1;active++){
        air.enabled=station;protocolRun.story=story;
        protocolRun.flags=PROTOCOL_EVAC_LAYOUT|(active?PROTOCOL_MISSIONS:0);
        float mx,my;const int patrol=FieldP4Marker(&mx,&my)!=0;
        unsigned mask=MapLegendIconMask();
        for(int kind=0;kind<MAP_ICON_COUNT;kind++){
            int visible=1;
            if(kind==MAP_ICON_COIL||kind==MAP_ICON_RECEIVER||kind==MAP_ICON_SHUTTER)
                visible=active&&kind==objective[story];
            else if(kind==MAP_ICON_TERMINAL)visible=station||story!=0;
            else if(kind==MAP_ICON_RECORD)visible=active&&story!=0;
            else if(kind==MAP_ICON_SAFE)visible=!station;
            else if(kind==MAP_ICON_UP||kind==MAP_ICON_DOWN)visible=VerticalActive()!=0;
            else if(kind==MAP_ICON_WIRE)visible=CircuitIsolated()!=0;
            else if(kind==MAP_ICON_PATROL)visible=patrol;
            unsigned actual=(mask>>kind)&1u;
            if(actual!=(unsigned)visible)
                fprintf(stderr,"MAP ICON station=%d story=%d active=%d kind=%d expected=%d actual=%u\n",station,story,active,kind,visible,actual);
            CHECK(actual==(unsigned)visible,"map legend only shows the current mode's icons");
        }
    }
    protocolRun.story=savedStory;protocolRun.flags=savedFlags;air.enabled=savedStation;
}

static void test_spider_timer_view(void) {
    const int savedDifficulty = difficulty;
    for (difficulty = DIFF_EASY; difficulty < DIFF_COUNT; difficulty++) {
        const float window = SPIDER_WEB_WINDOW * DiffWebHoldMul();
        const float floor = SPIDER_WEB_MIN;
        ControlReset();
        CHECK(ControlBeginTimed(CTRL_SPIDER_WEB, window, SPIDER_WEB_REDUCE, floor),
              "spider timer accepts the capture's difficulty-specific duration");
        ControlTimerView view = ControlReadTimer();
        CHECK(view.secondsLeft == window && view.fractionAboveFloor == 1.0f && view.canShorten,
              "each difficulty begins with a full-strength web and accurate seconds");
        ControlTick((window - floor) * 0.5f);
        view = ControlReadTimer();
        CHECK(fabsf(view.fractionAboveFloor - 0.5f) < 0.0001f,
              "web presentation fades halfway through the variable-length range");
        ControlPress();
        const ControlTimerView shortened = ControlReadTimer();
        CHECK(fabsf(shortened.secondsLeft - (view.secondsLeft - SPIDER_WEB_REDUCE)) < 0.0001f &&
              shortened.fractionAboveFloor < view.fractionAboveFloor,
              "press changes the displayed remaining seconds and strength in the same tick");
        for (int press = 0; press < 20; press++) ControlPress();
        view = ControlReadTimer();
        CHECK(view.secondsLeft == floor && view.fractionAboveFloor == 0.0f && !view.canShorten,
              "HUD switches to wait only when pressing can no longer shorten this timer");
        ControlTick(floor);
        CHECK(ControlReadTimer().secondsLeft == 0.0f, "HUD shares expired control timer");
        ControlTimeout();
        view = ControlReadTimer();
        CHECK(view.secondsLeft == 0.0f && view.fractionAboveFloor == 0.0f && !view.canShorten,
              "release does not leak a stale timer view");
    }
    ControlReset();
    CHECK(ControlBeginTimed(CTRL_SPIDER_WEB, 1.0f, 0.75f, 5.0f), "accept clamped timer floor");
    CHECK(ControlReadTimer().fractionAboveFloor == 0.0f && !ControlReadTimer().canShorten,
          "clamped floor uses actual window without dividing by zero");
    ControlReset();
    CHECK(ControlBeginTimed(CTRL_SPIDER_WEB, 2.0f, 0.5f, 1.0f), "accept custom timed capture");
    ControlTick(0.99f);
    CHECK(ControlReadTimer().canShorten, "a remaining valid press must not show WAIT early");
    ControlPress();
    CHECK(!ControlReadTimer().canShorten, "same press that reaches the control floor updates the hint");
    ControlReset();
    difficulty = savedDifficulty;
}

#include "config_256.h"
static void test_map_status_text(void) {
    int rule=CanityRuleVersion();CanitySetRuleVersion(CANITY_RULES_256_RC1);
    const int savedKey=g_bindings[ACT_MAP],savedStory=protocolRun.story,savedFlags=protocolRun.flags;
    const int savedLevel=RunUpgMapDrainLevel();
    const int savedMinimap=g_bindings[ACT_MINIMAP];g_bindings[ACT_MINIMAP]=VK_TAB;
    const float savedAmbient=roomTheme.ambientClock,savedElapsed=roomTheme.elapsed;
    int savedEvent;
    float savedTime;
    RoomThemeSaveEvent(&savedEvent,&savedTime);
    char hint[80];
    RoomThemeLoadEvent(-1,0);
    protocolRun.story=0;
    protocolRun.flags=0;
    RunUpgSetLevel(RUN_UPG_MINIMAP,0);

    g_bindings[ACT_MAP]='M';
    MapStatusText(hint,sizeof hint,1);
    CHECK(!strcmp(hint,"MAP FREE  M: CLOSE"),"default full-map title retains its standard binding");
    MapStatusText(hint,sizeof hint,0);
    CHECK(!strcmp(hint,"Tab MAP / -2/s / M FULL"),"held map advertises starting drain");

    g_bindings[ACT_MAP]='K';
    RunUpgSetLevel(RUN_UPG_MINIMAP,3);
    MapStatusText(hint,sizeof hint,1);
    CHECK(!strcmp(hint,"MAP FREE  K: CLOSE"),"full map shows the rebound close key");
    MapStatusText(hint,sizeof hint,0);
    CHECK(!strcmp(hint,"Tab MAP / -2/s / K FULL"),"minimap shows the rebound full-map key");

    RoomThemeLoadEvent(HATCH_POWER,35.0f);
    MapStatusText(hint,sizeof hint,0);
    CHECK(!strcmp(hint,"FREE 10s / K FULL"),"power grants a timed free map");
    RoomThemeLoadEvent(HATCH_POWER,19.0f);
    MapStatusText(hint,sizeof hint,0);
    CHECK(!strcmp(hint,"Tab MAP / -2/s / K FULL"),"drain resumes when grace ends");

    protocolRun.story=2;
    protocolRun.flags=PROTOCOL_MISSIONS;
    MapStatusText(hint,sizeof hint,0);
    CHECK(!strcmp(hint,"Tab MAP / -2/s / K FULL"),"retired story flags do not override drain");
    RoomThemeLoadEvent(HATCH_POWER,35.0f);
    MapStatusText(hint,sizeof hint,0);
    CHECK(!strcmp(hint,"FREE 10s / K FULL"),"peaceful minimap does not imply charging after a grid timer");

    /* A 160px buffer must fit the status and the rebound key together. */
    g_bindings[ACT_MAP]=VK_RSHIFT;
    MapStatusTextMode(hint,sizeof hint,0,1);
    CHECK(!strcmp(hint,"FREE 10s RShift +") && TextWidthRaw(hint)<=156,"compact free map keeps full-map key");
    MapStatusTextMode(hint,sizeof hint,1,1);
    CHECK(!strcmp(hint,"FREE RShift: CLOSE") && TextWidthRaw(hint)<=156,"compact active map keeps close key");
    protocolRun.story=protocolRun.flags=0;
    MapStatusTextMode(hint,sizeof hint,0,1);
    CHECK(!strcmp(hint,"FREE 10s RShift +") && TextWidthRaw(hint)<=156,"compact route timer never implies payment");
    RoomThemeLoadEvent(-1,0); MapStatusTextMode(hint,sizeof hint,0,1);
    CHECK(!strcmp(hint,"-2/s  RShift FULL") && TextWidthRaw(hint)<=156,"compact map shows cost after scan");
    MapStatusTextMode(hint,sizeof hint,0,0);
    CHECK(!strcmp(hint,"Tab MAP / -2/s / RShift FULL"),"wide mode retains long text");
    CanitySetRuleVersion(rule);
    g_bindings[ACT_MAP]=savedKey;g_bindings[ACT_MINIMAP]=savedMinimap;
    protocolRun.story=savedStory;protocolRun.flags=savedFlags;
    RunUpgSetLevel(RUN_UPG_MINIMAP,savedLevel);
    RoomThemeLoadEvent(savedEvent,savedTime);
    roomTheme.ambientClock=savedAmbient;roomTheme.elapsed=savedElapsed;
}

static void test_thick_hide_copy(void) {
    const int savedLang=g_lang;
    const InRunDef* card=&inRunDefs[IR_ARMOR];
    g_lang=LANG_EN;
    CHECK(!strcmp(Tr(card->desc,card->descZh),"-35% sanity loss on Sound Hunter/Scavenger grabs"),
          "English draft limits sanity reduction to Sound Hunter and Scavenger grabs");
    g_lang=LANG_ZH;
    CHECK(!strcmp(Transl(card->desc), "被听声鬼或清道夫抓到时，理智损失 -35%") &&
          !strcmp(Tr(card->desc,card->descZh),card->descZh),
          "Chinese draft, translation table and fallback name the same affected grabs");
    for (const char* glyph=card->descZh; *glyph; ) {
        const unsigned int cp=CjkDecodeOne(&glyph);
        if (cp>=0x80) CHECK(CjkRows(cp,1)!=NULL,"compact Chinese card has every required glyph");
    }
    g_lang=savedLang;
}

static void test_medium_map_legend_fits(void) {
    const int savedW=winW,savedH=winH,savedScale=renderScaleIndex,savedFull=mapFullScreen;
    const int savedLang=g_lang,savedStory=protocolRun.story,savedFlags=protocolRun.flags;
    const int oldRes=resIndex,oldBudget=pixelBudget;
    /* Exercise the original upscaled 600x450 legend geometry, without relying
       on Medium to shrink resolution: only the Auto budget owns that choice. */
    resIndex=RES_AUTO;pixelBudget=600*450;
    winW=800;winH=600;renderScaleIndex=1;mapFullScreen=1;
    protocolRun.story=2;protocolRun.flags=PROTOCOL_MISSIONS;
    InitPixels();
    CHECK(pixels && renderW==600 && renderH==450,"native Auto map regression uses its real 600x450 framebuffer at Medium detail");
    for (g_lang=LANG_EN;g_lang<LANG_COUNT;g_lang++) {
        memset(pixels,0,(size_t)renderW*renderH*sizeof *pixels);
        UiLayoutBegin();RenderMap();
        int ink=0,atEdge=0;
        /* P6 labels use semantic neutral ink, not the retired blue-grey
         * constant. The legend is entirely inside the right third, so the
         * map title and player markers cannot satisfy this check. */
        for(int y=0;y<renderH;y++)for(int x=renderW*2/3;x<renderW;x++){
            unsigned p=pixels[(size_t)y*renderW+x];
            if(p!=UI_INK&&p!=UI_INK_DIM)continue;
            ink++;
            if(x>=renderW-5)atEdge++;
        }
        if(ink<=100||atEdge)fprintf(stderr,"MAP LEGEND lang=%d ink=%d gutter=%d\n",g_lang,ink,atEdge);
        CHECK(ink>100&&!atEdge,"English and Chinese map legends draw without reaching the right gutter");
    }
    resIndex=oldRes;pixelBudget=oldBudget;
    winW=savedW;winH=savedH;renderScaleIndex=savedScale;mapFullScreen=savedFull;
    g_lang=savedLang;protocolRun.story=savedStory;protocolRun.flags=savedFlags;
    InitPixels();UiLayoutBegin();
}
static void test_low_resolution_text_and_minimap(void) {
    const int savedW=winW,savedH=winH,savedScale=renderScaleIndex,savedFull=mapFullScreen,savedLang=g_lang;
    const float savedX=posX,savedY=posY;
    winW=800;winH=600;mapFullScreen=0;g_lang=LANG_EN;
    for (renderScaleIndex=0;renderScaleIndex<=3;renderScaleIndex++) {
        InitPixels();
        if (!pixels) {CHECK(0,"low-resolution layout needs the native framebuffer");break;}
        memset(pixels,0,(size_t)renderW*renderH*sizeof *pixels);
        DrawTextCenterWin(winW/2,100,"MMMMMMMMMM",0xABCDEF);
        int lo=renderW,hi=-1;
        for (int y=0;y<renderH;y++) for (int x=0;x<renderW;x++)
            if (pixels[(size_t)y*renderW+x]==0xABCDEF) {if(x<lo)lo=x;if(x>hi)hi=x;}
        CHECK(hi>lo && abs((lo+hi)-(renderW-1))<=4,"centered menu text remains centered in the rendered image");
        memset(pixels,0,(size_t)renderW*renderH*sizeof *pixels);
        posX=MAP_WIDTH/2+.5f;posY=MAP_HEIGHT-1.5f;
        UiLayoutBegin();RenderMap();
        int playerInk=0;
        for (int i=0;i<renderW*renderH;i++) if(pixels[i]==0x30FF60)playerInk++;
        CHECK(playerInk>0,"holding the minimap still shows a player in its southernmost walkable row");
    }
    winW=savedW;winH=savedH;renderScaleIndex=savedScale;mapFullScreen=savedFull;g_lang=savedLang;
    posX=savedX;posY=savedY;InitPixels();UiLayoutBegin();
}

void TestUiScaledOverlays(void);
void TestSuite_ui(void) {
    TestUiScaledOverlays();
    test_low_resolution_text_and_minimap();
    test_medium_map_legend_fits();
    test_thick_hide_copy();
    test_map_status_text();
    test_spider_timer_view();
    test_map_legend_modes();
    test_pause_has_no_dream_overflow();
    test_ach_geo_stays_inside_window();
    test_ach_geo_shrinks_rows_on_short_windows();
    test_clamp_row_text_never_overflows();
    test_menu_draws_without_crashing();
    test_hud_draws_without_crashing();
    test_hide_status_has_no_blank_band();
}
