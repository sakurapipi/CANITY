#include "training_drills_256.h"
#include "room_theme.h"
#include "system_256.h"
#include "protocol.h"
#include "tactical_tools.h"
/*
 * Canity — 网页版入口（Emscripten）
 * ---------------------------------------------------------------------
 * 对应桌面端的 src/main.c（WinMain）：初始化顺序一样，只是没有建窗与
 * 消息循环，改成 emscripten_set_main_loop。
 *
 * 分区规则：入口文件属于"平台入口"这一格 ——
 *   src/main.c              Win32 入口（WinMain + 消息循环）
 *   src/platform/main_web.c 网页入口（main + rAF 主循环）
 * 两个入口都只调用游戏层公开的东西，不自己实现任何玩法。
 */
#include "common.h"
#include "wrench.h"
#include "loop_private.h"
#include "tactical_256.h"
#include "entity.h"
#include "music.h"
#include "music_frame.h"
#include "monster_rules.h"
#include "calibration.h"
#include "lockbox.h"
#include "shop.h"
#include "airlock.h"
#include "phase.h"
#include "state.h"
#include "bench.h"
#include "loop_private.h"
#include "sprites.h"
#include "plat.h"
#include "loop_api.h"
#include "player_api.h"
#include "world_api.h"
#include "present_api.h"
#include "help_book.h"
#include "tutorial.h"
#include "render.h"
#include "ui.h"
#include "ui_theme.h"
#include "lang.h"
#include "save.h"
#include "audio.h"

/* ---------------------------------------------------------------------
 * 网页入口
 * -------------------------------------------------------------------
 * 对应 WinMain 的初始化顺序，去掉建窗/消息循环部分。
 * ------------------------------------------------------------------- */
#define WEB_LOGIC_STEP (1.0 / 120.0)

/* Same-translation-unit probe state; only the probe functions are exported. */
double g_probeDt = 0.0;     /* 上一帧的 dt（秒） */
int g_probeKeysDown = 0;
int g_probeUpdates = 0;     /* Update() 被调用的累计次数 */
void CanityProbeSampleKeys(void);

static int g_selftest = 0;
static double s_accum = 0.0;
static double s_prev = 0.0;
static int    s_booted = 0;

EM_JS(int, js_menu_command, (void), {
    return Module._menuQueue && Module._menuQueue.length ? Module._menuQueue.shift() : 0;
});
/* Browser modifier events carry both a side and the Win32-compatible
   aggregate. In the binding dialog prefer the real side; in gameplay do
   not dispatch an otherwise unused alias as an extra button press. */
static int WebDispatchInputKey(int vk) {
    if (vk >= VK_SHIFT && vk <= VK_MENU && currentState==STATE_SETTINGS && rebindingAct>=0) {
        const int left=VK_LSHIFT+(vk-VK_SHIFT)*2;
        if (PlatKeyDown(left) || PlatKeyDown(left+1)) return 0;
    }
    if (vk >= VK_LSHIFT && vk <= VK_RMENU) {
        if (currentState==STATE_SETTINGS && rebindingAct>=0) return 1;
        for (int action=0;action<ACT_COUNT;action++) if (g_bindings[action]==vk) return 1;
        return 0;
    }
    return 1;
}

static void WebFrame(void) {
    double now = PlatNow();
    double dt = now - s_prev;
    s_prev = now;
    if (dt > 0.25) dt = 0.25;
    if (dt < 0.0) dt = 0.0;
    {  g_probeDt = dt; }

    /* ==================================================================
     * 2026-11-06（用户实测：**UI 错位**）
     * ------------------------------------------------------------------
     * 桌面循环每帧调 SyncWindowSize()，而它末尾有一条关键约定：
     *     if (winW != renderW || winH != renderH) { winW = renderW; ... }
     * 也就是 **UI 空间 == 渲染空间**。
     *
     * 我原来在网页循环里把 winW/winH 直接设成 canvas 的 CSS 尺寸
     * （1708x960），而 renderW/renderH 只有 ~640x360 ——
     * DrawTextWin 会做 x*renderW/winW 的换算，两边比例一错，
     * 整个菜单就整体偏移、溢出面板（用户截图里的样子）。
     *
     * 正确做法：调同一个 SyncWindowSize()，别自己维护一套。
     * ================================================================ */
    /* ==================================================================
     * 2026-11-06（用户实测：**手机横屏后画面只有中间窄窄一条**）
     * ------------------------------------------------------------------
     * InitPixels 只在启动时算一次内部渲染尺寸。手机先竖屏打开、
     * 再横过来时没人重算 —— 渲染缓冲还是竖的，canvas 用
     * object-fit: contain 一缩，就变成屏幕正中一条竖着的窄带，
     * 左右全黑。
     *
     * 这里每帧比对 canvas 尺寸，变了就重新分配渲染缓冲。
     * InitPixels 内部会走 PlatAcquireTarget，指针会自动更新。
     * ================================================================ */
    {
        static int lastW = -1, lastH = -1, pendingW=0,pendingH=0;
        static double resizeAt=0;
        int cw = 0, ch = 0;
        PlatWindowSize(&cw, &ch);
        if(cw!=pendingW || ch!=pendingH){pendingW=cw;pendingH=ch;resizeAt=now;}
        if ((cw != lastW || ch != lastH) && (lastW<0 || now-resizeAt>=.18)) {
            lastW = cw;
            lastH = ch;

            InitPixels();          /* 按新宽高比重算 renderW/renderH */

            SyncWindowSize();
        } else {

            SyncWindowSize();
        }
    }

    /* 时间基准：桌面端在 WinMain 里维护 g_timeSec，网页端也得给。 */
    {

        g_timeSec = now;
    }


    PlatPollInput();
    CanityProbeSampleKeys();
    /* One queued command per frame survives fast taps and submenu transitions. */
    {
        int command=js_menu_command();
        static const int canonical[]={VK_UP,VK_DOWN,VK_LEFT,VK_RIGHT,VK_RETURN,VK_ESCAPE};
        for(int i=0;i<6;i++)if(command==canonical[i]){
            CanityGamepadMenuAction((ActionId)(ACT_MENU_UP+i));
            break;
        }
    }






    /* ==================================================================
     * 2026-11-06（用户实测：**局内鼠标左右滑没反应**）
     * ------------------------------------------------------------------
     * 桌面端的视角旋转只在"光标被锁在窗口中心"时才生效。
     * 网页端原来根本没人去要 Pointer Lock —— Module.requestLock 一直是
     * 假，_locked 永远 false，于是 CanityMouseLook 一次都没被调用。
     *
     * 现在：进入局内就请求锁定（浏览器要求用户手势，所以真正的
     * requestPointerLock 由 canvas 的 click 处理器触发），
     * 离开局内就释放。
     * ================================================================ */
    {
        static int s_lockWanted = -1;   /* currentState 在 game.h 里已有正确类型 */
        int want = (currentState == STATE_PLAYING && PlatFocused() && !ProtocolCinematicActive() && !LoopRunReplacementPending() && !(guideMode && tutorialDone) && !calibActive && !lockActive && !exitChoiceOpen && !TacticalPanelOpen() && !UiTrainingControlsActive() && !(isMapOpen && mapFullScreen)) ? 1 : 0;
        if (want != s_lockWanted) {
            PlatSetCursorLock(want);
            s_lockWanted = want;
        }
    }
    {

        int mdx = 0, mdy = 0;
        PlatMouseDelta(&mdx, &mdy);
        /* 局内就转，不要求 Pointer Lock 已生效（见上面那段注释） */
        if ((mdx || mdy) && currentState==STATE_PLAYING && PlatFocused() && !ProtocolCinematicActive() &&
            !LoopRunReplacementPending() && !(guideMode && tutorialDone) && !calibActive && !lockActive &&
            !exitChoiceOpen && !TacticalPanelOpen() && !UiTrainingControlsActive() && !(isMapOpen && mapFullScreen)) {
            CanityMouseLook(mdx, mdy);
        }
    }

    /* ==================================================================
     * 2026-11-06（用户实测：**按键全失效**）
     * ------------------------------------------------------------------
     * 桌面端的按键有两个入口：PollInput（轮询，喂 keys[]/keyPressed[]）
     * 和 WindowProc 的 WM_KEYDOWN（菜单导航/确认/取消/快捷键全在那儿）。
     * 网页端只有前者 —— 所以走动可能正常，但菜单一点反应都没有。
     *
     * 现在补上第二条：这里做 0->1 边沿检测，交给同一个 CanityKeyDown。
     * ================================================================ */
    /* 鼠标：菜单悬停 + 点击（渲染空间坐标，已由平台层反算） */
    {


        int mx = 0, my = 0;
        if(!PlatKeyDown(VK_LBUTTON))CanityMouseRelease();
        if (PlatTakeMouseClick(&mx, &my)) CanityMouseClick(mx, my);
        else if (PlatTakeMouseMove(&mx, &my)) CanityMouseMove(mx, my);
        {

            int d = 0, wx = 0, wy = 0;
            if (PlatTakeWheel(&d, &wx, &wy)) CanityMouseWheel(d, wx, wy);
        }
    }

    {
        static int prevKey[256];
        for (int vk = 1; vk < 256; vk++) {
            int down = PlatKeyDown(vk);
            if (down && !prevKey[vk] && WebDispatchInputKey(vk)) CanityKeyDown(vk, 0);
            if (!down && prevKey[vk]) CanityKeyUp(vk);
            prevKey[vk] = down;
        }
    }

    s_accum += dt;
    int steps = 0;
    while (s_accum >= WEB_LOGIC_STEP && steps < 16) {
        PollInput();
        UpdatePitch();
        Update((float)WEB_LOGIC_STEP);
        PlatConsumeKeyPulses();
        {  g_probeUpdates++; }
        s_accum -= WEB_LOGIC_STEP;
        steps++;
    }
    if (steps >= 16) s_accum = 0.0;
    ClearKeyEdges();

    /* 渲染前再对齐一次：Update 里可能刚调用过 ApplyDisplayMode 之类
       会碰窗口尺寸的路径（按 F11、恢复默认设置、切换全屏）。
       这一行保证"画出来的那一帧"UI 空间和渲染空间一定相等 ——
       用户报的"退出对局后 UI 又错乱"就是从这类路径漏进来的。 */
    {

        SyncWindowSize();
    }

    MusicGameFrame((float)dt,0,PlatFocused());
    static double nextRender,measureAt;
    static int drawn,ready,lastCap=-1;
    int cap=fpsCaps[fpsCapIndex];
    if(cap!=lastCap){lastCap=cap;nextRender=0;}
    if(gammaValue!=gammaBuilt){BuildShadeTables();gammaBuilt=gammaValue;}
    if(!measureAt)measureAt=now;
    if(now-measureAt>=.5){
        currentFps=(int)(drawn/(now-measureAt)+.5);
        drawn=0;measureAt=now;frameMsMax=lastRenderMs;
    }
    if(now>=nextRender){
        double renderStart=PlatNow();
        RenderFrame();
        lastRenderMs=(PlatNow()-renderStart)*1000;
        if(lastRenderMs>frameMsMax)frameMsMax=lastRenderMs;
        drawn++;
        double interval=cap>0?1.0/cap:0;
        nextRender=nextRender+interval>now?nextRender+interval:now+interval;
        if(!ready){ready=1;PlatMarkReady();}
    }
}

/* 只给探针用：统计当前按下的虚拟键数量 */
void CanityProbeSampleKeys(void) {
    int n = 0;
    for (int vk = 1; vk < 256; vk++) if (PlatKeyDown(vk)) n++;
    g_probeKeysDown = n;
}

/* ==================================================================
 * 调试探针（2026-11-06）
 * ------------------------------------------------------------------
 * 网页端出问题，控制台和截图都只能看个大概。这两个函数让自动化脚本
 * 直接读到游戏内部状态，判断"按键到底有没有进到游戏里"。
 * 只读、无副作用，正式构建里留着也无害（不画、不写）。
 * ================================================================ */
/* 触屏按钮直接调这两个，不合成按键 */
/* ==================================================================
 * 2026-11-07（v2.4.2 / B4）：**触屏按钮按动作名找键位**
 * ------------------------------------------------------------------
 * 原来 web/shell.html 里写死 data-key="69"（E）、"86"（V）这种虚拟键码。
 * 游戏支持改键 —— 玩家一改，触屏按钮就指向错的键。
 *
 * 现在按钮写 data-act="INTERACT"，由这里把动作名翻译成**当前绑定**的键码。
 * 之后按住/松开仍然走同一套 Module._keys[] 通道，所以 Menu / 死亡界面等
 * 只认 keys[] 的逻辑完全不用改。
 *
 * 找不到动作名返回 -1（前端会隐藏该按钮，而不是绑定到一个错的键）。
 * ================================================================== */
typedef struct { const char* name; int act; } ActionNameRow;

static const ActionNameRow kActionNames[] = {
    { "MOVE_FWD",     ACT_MOVE_FWD },
    { "MOVE_BACK",    ACT_MOVE_BACK },
    { "MOVE_LEFT",    ACT_MOVE_LEFT },
    { "MOVE_RIGHT",   ACT_MOVE_RIGHT },
    { "SPRINT",       ACT_SPRINT },
    { "INTERACT",     ACT_INTERACT },
    { "CRANK",        ACT_CRANK },
    { "FLASHLIGHT",   ACT_FLASHLIGHT },
    { "MAP",          ACT_MAP },
    { "MINIMAP", ACT_MINIMAP }, { "BACKPACK", ACT_BACKPACK },
    { "WORKBENCH", ACT_UPGRADE }, {"ARM_DECOY", ACT_ARM_DECOY}, {"ROOM_DETAILS", ACT_ROOM_DETAILS},
    { "THROW",        ACT_THROW },
    { "CANCEL_CHARGE",ACT_CANCEL_CHARGE },
    { "PAUSE",        ACT_PAUSE },
    { "MENU_CONFIRM", ACT_MENU_CONFIRM },
    { "MENU_CANCEL",  ACT_MENU_CANCEL },
    { "DODGE",        ACT_DODGE },
    { "ULTIMATE",     ACT_SWING },
    { "SWING",        ACT_CANCEL_CHARGE },
    { "ABILITY",      ACT_DECOY },
    { "DECOY",        ACT_DECOY },
    { "WRIST",        ACT_WRIST },
    { "WHEEL", ACT_WHEEL }, { "PAWN", ACT_PAWN }, { "DROP_GOLD", ACT_DROP_GOLD },
    { "PHASE_TELE",   ACT_PHASE_TELE },
    { "SELECT_1",     ACT_SELECT_1 },
    { "SELECT_2",     ACT_SELECT_2 },
    { "SELECT_3",     ACT_SELECT_3 }
};

/* ==================================================================
 * 2026-11-07（B6）：**声像运行期探针**
 * ------------------------------------------------------------------
 * AudioPlayWorld 里的"算 pan -> StereoPannerNode"这条链，
 * 只读代码没法证明它真的通了。这里直接在世界坐标放一声，
 * 再把 js_play 实际下发的 pan 取回来。
 *
 * 返回值：-1（完全偏左）.. +1（完全偏右）
 * ================================================================== */
EM_JS(float, js_last_pan, (void), {
    return (Module._lastPan === undefined) ? 99.0 : Module._lastPan;
});
EM_JS(int, js_panner_supported, (void), {
    return Module._pannerSupported ? 1 : 0;
});

EMSCRIPTEN_KEEPALIVE float CanityProbeWorldSound(float dx, float dy) {


    AudioPlayWorld(SFX_STEP, posX + dx, posY + dy, 1.0f, 20.0f, 3);
    return js_last_pan();
}

EMSCRIPTEN_KEEPALIVE int CanityProbePanner(void) { return js_panner_supported(); }

EMSCRIPTEN_KEEPALIVE void CanityWebWrenchEdge(int vk,int down){WrenchCancelEdgeP6(vk,down);}
EMSCRIPTEN_KEEPALIVE int CanityWebOwnsF5(void){return ShopRefreshAvailable();}

EMSCRIPTEN_KEEPALIVE int CanityActionVk(const char* name) {
    int i;
    if (!name) return -1;
    for (i = 0; i < (int)(sizeof(kActionNames) / sizeof(kActionNames[0])); i++) {
        const char* a = kActionNames[i].name;
        const char* b = name;
        while (*a && *a == *b) { a++; b++; }
        if (*a == 0 && *b == 0) {

            int vk = g_bindings[kActionNames[i].act];
            return (vk > 0 && vk < 256) ? vk : -1;
        }
    }
    return -1;
}

EMSCRIPTEN_KEEPALIVE void CanityActionPause(void) { CanityPauseToggle(); }
EMSCRIPTEN_KEEPALIVE void CanityActionMenu(void) { CanityMenuAction(); }
EMSCRIPTEN_KEEPALIVE void CanityActionFlashlight(void) { CanityToggleFlashlight(); }

EMSCRIPTEN_KEEPALIVE int CanityProbeFlashlight(void) {


    return (flashlightOn ? 1 : 0) * 1000 + (int)battery;
}

EMSCRIPTEN_KEEPALIVE int CanityWebSaveStatus(const void *data, unsigned length) {
    int status = SaveValidateStatus(data, length);
    return SaveStatusProtected(status) ? -1 : status;
}

EMSCRIPTEN_KEEPALIVE int CanityProbeState(void) {
    return (int)currentState;      /* currentState 在 game.h 里已有正确类型 */
}

EMSCRIPTEN_KEEPALIVE int CanityProbeMenu(void) {

    return menuSelection;
}

/* 游戏内部真正在用的按键数组（不是 JS 那份原始状态） */
EMSCRIPTEN_KEEPALIVE int CanityProbeGameKey(int vk) {


    if (vk < 0 || vk > 255) return -1;
    return (keys[vk] ? 1 : 0) | (keyPressed[vk] ? 2 : 0);
}

/* UI 布局的关键量：winW/winH 必须等于 renderW/renderH */
EMSCRIPTEN_KEEPALIVE int CanityProbeLayout(int which) {

    switch (which) {
    case 0: return winW;
    case 1: return winH;
    case 2: return renderW;
    case 3: return renderH;
    default: return 0;
    }
}

/* 朝向探针：验证鼠标视角是否真的改了方向 */
EMSCRIPTEN_KEEPALIVE int CanityProbeDir(int which) {

    if (which == 0) return (int)(dirX * 1000.0f);
    if (which == 1) return (int)(dirY * 1000.0f);
    return 0;
}

EMSCRIPTEN_KEEPALIVE int CanityProbeUpdates(void) {

    return g_probeUpdates;
}

EMSCRIPTEN_KEEPALIVE double CanityProbeDt(void) {

    return g_probeDt;
}

EMSCRIPTEN_KEEPALIVE int CanityProbeKeys(void) {
    /* 当前有多少个键被按下（含绑定键与菜单键） */

    return g_probeKeysDown;
}

int main(void) {
    PlatInit();

    srand((unsigned int)time(NULL));











    InitAchievements();
    hasSave = LoadSettings();
    /* Fixed startup budget, not frame-by-frame dynamic resolution. */
    pixelBudget=emscripten_run_script_int("(Module._usingTouch ? 360000 : 540000)");
    InitAudio();
    MusicInit();
    MusicLoadGameTracks();

    /* 先把逻辑窗口尺寸设成 canvas 尺寸，InitPixels 才知道宽高比 */
    {
        int cw = 0, ch = 0;
        PlatWindowSize(&cw, &ch);
        if (cw > 0 && ch > 0) { winW = cw; winH = ch; }
    }

    /* 2026-11-06：**分步计时** —— 网页版加载慢必须先知道慢在哪。
       ?perf=1 时把各阶段耗时写进页面标题，截图就能读。 */
    double tPix = 0.0, tSpr = 0.0, tTex = 0.0;
    {
        double t0 = PlatNow();
        InitPixels();
        tPix = PlatNow() - t0;

        t0 = PlatNow();
        SpritesInit();
        tSpr = PlatNow() - t0;

        t0 = PlatNow();
        GenerateThemeTextures(0);
        tTex = PlatNow() - t0;
    }
    InitWorkers();
    if (PlatShowPerf(tPix * 1000.0, tSpr * 1000.0, tTex * 1000.0,
                     (tPix + tSpr + tTex) * 1000.0)) {
        g_selftest = 1;   /* 复用"别收遮罩"这条：perf 模式下要让数字可见 */
    }

    s_prev = PlatNow();
    s_booted = 1;
    (void)s_booted;

    /* ==================================================================
     * 存档自检（?selftest=1）
     * ------------------------------------------------------------------
     * 网页端存档落在 localStorage。无头浏览器没法点菜单进游戏，
     * 所以给一条可自动化的验证路径：写一份、读回来、比对，
     * 结果写进 document.title —— Chrome --dump-dom 能直接读到。
     * ================================================================ */
    if (PlatSelfTestRequested()) {
        const char* probe = "canity-selftest-payload";
        char back[64];
        int wr = PlatWriteFileBytes("selftest.bin", probe, (int)strlen(probe));
        int rd = PlatReadFileBytes("selftest.bin", back, (int)sizeof(back) - 1);
        const char* verdict = "savetest-fail";
        if (back[0] == 0) back[0] = 0;
        if (wr == 0 && rd == (int)strlen(probe)) {
            back[rd] = 0;
            if (strcmp(back, probe) == 0) verdict = "savetest-ok";
        }
        /* 结论同时写进 title 和加载遮罩里的那行字：
           无头浏览器截一张图就能读到，不需要 DevTools。 */
        {
            /* 三个位置都写：title（--dump-dom 可读）、status 行、大标题。
               无头截图只要能看见其中任意一个就算通过。 */
            char js[320];
            snprintf(js, sizeof(js),
                     "try{document.title='%s';"
                     "var s=document.getElementById('status');if(s)s.textContent='%s';"
                     "var h=document.querySelector('#boot h1');if(h)h.textContent='%s';"
                     "var sub=document.querySelector('#boot .sub');if(sub)sub.textContent='%s';"
                     "}catch(e){console.error(e);}", verdict, verdict, verdict, verdict);
            emscripten_run_script(js);
        }
        g_selftest = 1;
    }

    /* 2026-11-06（R4）：**从 C 里收掉加载遮罩**。
       原来靠 JS 的 Module.onRuntimeInitialized 隐藏，实测那个回调
       在本配置下不触发，遮罩就一直压在游戏上（截图确认过大字 CANITY）。
       从 C 里显式收掉是确定的：走到这里说明初始化和首帧都准备好了。 */
    if (!g_selftest)
    emscripten_run_script(
        "var b=document.getElementById('boot');"
        "if(b){b.classList.add('hidden');setTimeout(function(){b.style.display='none';},400);}"
        "if(Module.canvas)Module.canvas.focus();");

    emscripten_set_main_loop(WebFrame, 0, 1);
    return 0;
}

EMSCRIPTEN_KEEPALIVE void CanityWebFullscreenState(int enabled) {
    if(isFullscreen!=!!enabled){
        isFullscreen=!!enabled;
        uiDirty=1;
    }
}
EMSCRIPTEN_KEEPALIVE int CanityWebLanguage(void){return g_lang==LANG_ZH;}
EMSCRIPTEN_KEEPALIVE void CanityWebMapClose(void) {
    if(currentState==STATE_PLAYING && isMapOpen && mapFullScreen)
        CanityKeyDown(g_bindings[ACT_MAP],0);
}
EM_JS(void, WebPublishMenu, (const char *label), {
    var live=document.getElementById('accessibleMenu');
    var text=label?UTF8ToString(label):"";
    if(live && live.textContent!==text)live.textContent=text;
});
EMSCRIPTEN_KEEPALIVE void CanityWebAnnounceMenu(void) {
    if(ShopStationDetail() && (unsigned)shopRow<SHOP_OFFERS){
        char detail[512];
        snprintf(detail,sizeof detail,Tr("%d. %s, %d G. Owned %d. %s. %s",
                 "%d. %s，%d 金币。持有 %d。%s。%s"),shopRow+1,ShopProductName(shopRow),
                 ShopPriceAt(shopRow),ShopStockCount(shopRow),ShopProductDescription(shopRow),
                 ShopStationPending(shopRow)?Tr("Confirm purchase","请确认购买"):ShopP6Availability(shopRow));
        WebPublishMenu(detail);return;
    }
    if(currentState!=STATE_MAIN_MENU && currentState!=STATE_PAUSED){WebPublishMenu(NULL);return;}
    char text[640]="";
    MenuGeo geometry=GetMenuGeo();
    size_t used=0;
    for(int i=0;i<geometry.count && used<sizeof(text)-1;i++){
        int added=snprintf(text+used,sizeof(text)-used,"%s%s. ",
            i==menuSelection?Tr("Selected: ","已选："):"",UiMenuAccessibleLabel(i));
        if(added<0 || (size_t)added>=sizeof(text)-used)break;
        used+=(size_t)added;
    }
    WebPublishMenu(text);
}
EMSCRIPTEN_KEEPALIVE int CanityUiFlags(void){return
    (currentState==STATE_PLAYING && AirP6External() &&
     (air.phase==AIR_READY || air.phase==AIR_SEAL || air.phase==AIR_PRESSURE)?2048:0)|
    (currentState==STATE_PLAYING && AirP6ChargeFocused()?4096:0)|
    (currentState==STATE_PLAYING && trainingMode && !guideMode && !lockActive && !calibActive && !exitChoiceOpen && !TacticalPanelOpen() && !UiTrainingControlsActive() && !(isMapOpen&&mapFullScreen)?1024:0)|(currentState==STATE_PLAYING && TacticalPanelOpen()?512:0)|(currentState==STATE_PLAYING && guideMode && !tutorialDone && !LoopGameplayKeyBound('B')?256:0)| (currentState==STATE_HELP && HelpBookSearching()?64:0)|(currentState==STATE_ACHIEVEMENTS?128:0)| (currentState==STATE_PLAYING && !ProtocolCinematicActive() && !(guideMode && tutorialDone) && !calibActive && !lockActive && !exitChoiceOpen && !TacticalPanelOpen() && !UiTrainingControlsActive() && !(isMapOpen && mapFullScreen)?1:0)|(calibActive?2:0)|(hiddenIn>=0?4:0)|((currentState==STATE_HUB || (currentState==STATE_SAFEHOUSE && shopPage==SHP_TREE))?8:0)|(currentState==STATE_PLAYING && RoomThemeGuideVisible()?16:0)|((currentState==STATE_MAIN_MENU || currentState==STATE_PAUSED) && !LoopRunReplacementPending()?32:0);}
EMSCRIPTEN_KEEPALIVE void CanityWebHelpClear(void) {
    if(currentState==STATE_HELP && HelpBookSearching())HelpBookClearSearch();
}
EMSCRIPTEN_KEEPALIVE void CanityWebAchievementCategory(int direction) {
    if(currentState==STATE_ACHIEVEMENTS)CanityKeyDown(direction<0?'Q':'E',0);
}
EMSCRIPTEN_KEEPALIVE void CanityWebPointer(int phase,int x,int y){
    if(phase==0)CanityPointerDown(x,y);else if(phase==1)CanityPointerMove(x,y);else if(phase==2)CanityPointerUp(x,y);else CanityPointerCancel();
}
EMSCRIPTEN_KEEPALIVE void CanityWebZoom(int direction){CanityTreeZoom(direction);}
EMSCRIPTEN_KEEPALIVE int CanityUiAccent(void){return (int)UiThemeColor(0);}

/* Read-only input diagnostics for browser regressions; no gameplay mutation. */
EMSCRIPTEN_KEEPALIVE int CanityWebInputState(int field){
    switch(field){
    case 0:return isMapOpen | (mapFullScreen?2:0);
    case 1:return (int)(wrenchCharge*1000);
    case 2:return wrenchSwingT>0;
    case 3:return SkillViewZoom();
    case 4:return (int)(treeVK*1000);
    case 5:return SkillIsDragging() || treeDragging;
    case 6:return (int)(pitchRatio*1000);
    case 7:return trainingMode && !guideMode ? Sys256TrainingCfg()->activeDrill : -2;
    case 8:return trainingMode && !guideMode ? protocolRun.role : -1;
    case 9:return trainingMode && !guideMode ? Sys256TrainingCfg()->tierOverride : -1;
    case 20:return Tact256WheelOpen();
    case 21:return Tact256WheelPending();
    case 22:return throwSelected;
    case 23:return (int)(Tact256WheelSlowLeft()*1000);
    case 24:return isCharging;
    case 25:return InventoryCount(throwSelected);
    case 26:return carryGold;
    case 27:return MoneyGetDropPreview().amount;
    case 28:return currentLevel;
    case 29:return roomSeedUsed;
    case 30:return phaseCharges;
    case 31:{int n=0;for(int i=0;i<MAX_DECOY;i++)n+=decoysArr[i].active&&decoysArr[i].armed;return n;}
    case 32:return air.phase;
    case 33:return trainingMode;
    case 34:return shopPage;
    case 10:return trainingMode && !guideMode ? Sys256TrainingCfg()->aiPaused : -1;
    default:return -1;
    }
}

EMSCRIPTEN_KEEPALIVE int CanityWebSaveSlot(void){return g_saveSlot;}
EMSCRIPTEN_KEEPALIVE void CanityWebVisibility(int hidden){
    if(hidden)CalibSuspendClock();
    if(hidden && currentState==STATE_PLAYING){LoopFenceStoryInput();PauseGame();autoPaused=0;resetInputState=1;firstMouseMove=1;CanityPointerCancel();}
}
