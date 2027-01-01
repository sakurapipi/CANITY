/*
 * Canity — 纯 C + Win32 GDI 软件光栅化恐怖生存小引擎
 *
 * 架构要点：
 *   - 逻辑与渲染分离：固定 120Hz 逻辑步进（dt 驱动），渲染受帧数上限控制。
 *   - 内部分辨率渲染（Render Scale）：3D 与后处理都跑在 renderW×renderH，
 *     最后 StretchDIBits 放大到窗口；HUD / 菜单文字仍用 GDI 按窗口分辨率绘制。
 *   - 本文件只剩程序入口 WinMain 与主循环。
 *
 * 模块划分见 common.h 顶部注释。
 */
#include "common.h"
#include "diagnostics.h"
#include "skills.h"
#include "entity.h"
#include "loop_api.h"
#include "player_api.h"
#include "world_api.h"
#include "present_api.h"
#include "plat.h"
#include "sprites.h"
#include "render.h"
#include "ui.h"
#include "audio.h"
#include "save.h"
#include "steam_zone.h"
#include "music.h"
#include "music_frame.h"
#include "monster_rules.h"
#include "calibration.h"
#include "shop.h"
#include "coop/coop_session.h"
#include "coop/coop_immersion.h"
#include "network/net_lan.h"
#include "network/net_online.h"
#include "network/net_steam_adapter.h"
#include "network/net_server_metrics.h"
#include "domain/ui/ui_multiplayer.h"

/* ==================================================================
 * 2026-11-06（R4）：**桌面入口是 Win32 专属**
 * ------------------------------------------------------------------
 * 网页端的 main() 在 src/platform/plat_web.c —— 它要做的事一样，
 * 但没有 CreateWindowEx / 消息循环，改成 emscripten_set_main_loop。
 * ================================================================ */
#ifndef CANITY_WEB
#include <imm.h>
#include "desktop_pacing.h"

typedef BOOL (WINAPI *CanityImeAssociate)(HWND, HIMC, DWORD);

/* The Handbook search accepts text. Elsewhere letter keys are controls,
 * not Pinyin/IME composition. Change only this window, never the user's IME. */
static void SyncWindowIme(void) {
    static CanityImeAssociate associate;
    static int initialized, enabled = -1;
    const int wanted = currentState == STATE_HELP;
    if (!initialized) {
        initialized = 1;
        HMODULE ime = LoadLibraryExW(L"imm32.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (ime) associate = (CanityImeAssociate)(void *)GetProcAddress(ime, "ImmAssociateContextEx");
    }
    if (associate && enabled != wanted && associate(g_hwnd, NULL, wanted ? IACE_DEFAULT : 0))
        enabled = wanted;
}
/* ------------------------------------------------------------------ */
/* 入口：固定步长逻辑 + 可限帧渲染                                      */
/* ------------------------------------------------------------------ */

/* 正常构建时这里就是标准的程序入口。
   离线自检程序会用 `#define WinMain CanityAppMain` 把本函数改名，
   这样它就能 include 整个 canity_unity.c 并自己定义 main() —— 但那不影响本文件的独立性，
   单独编译 main.c 依然得到完整的游戏。 */
static void DesktopTick(void) {
    PollInput();
    UpdatePitch();
    Update((float)LOGIC_STEP);
}

static int FileExists(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

/* ===== 崩溃定位器 =====
   崩溃时把「异常地址 - 模块基址」写进 canity-plan20-crash.txt。
   canity.exe 没有 strip，拿到 RVA 就能用 nm 反查到函数名。 */
LONG WINAPI CanityCrashHandler(EXCEPTION_POINTERS* ep) {
    /* v6 第 ㊽ 轮：**崩溃日志必须落在 exe 旁边**
       原来写的是当前工作目录 —— 从别处启动就找不到，
       "没有日志"会被误判成"没崩溃"。和遥测同一个坑。 */
    char cpath[MAX_PATH + 32];
    {
        char exe[MAX_PATH];
        DWORD n = GetModuleFileNameA(NULL, exe, sizeof(exe));
        char* slash = (n > 0 && n < sizeof(exe)) ? strrchr(exe, '\\') : NULL;
        if (slash) slash[1] = '\0'; else exe[0] = '\0';
        snprintf(cpath, sizeof(cpath), "%scanity-plan20-crash.txt", exe);
    }
    FILE* f = fopen(cpath, "a");
    /* exe 目录只读（装在 Program Files / 只读介质）时，退到用户数据目录，
       宁可换个位置也**不能没有日志**。 */
    if (!f) {
        /* main() 早就会把默认数据目录写进 CANITY_DATA_DIR，直接读它即可，
           不需要新增跨模块接口（S3：不制造新的符号归属）。 */
        const char* dataDir = getenv("CANITY_DATA_DIR");
        if (dataDir && dataDir[0]) {
            char alt[MAX_PATH + 48];
            snprintf(alt, sizeof(alt), "%s\\canity-plan20-crash.txt", dataDir);
            f = fopen(alt, "a");
        }
    }
    if (f) {
        /* 2026-11-16（审计修复）：64 位 Windows 上 unsigned long 只有 32 位，
           原来的转换会把地址截断，RVA 反查就失效了。改用 uintptr_t + %p。 */
        uintptr_t base = (uintptr_t)GetModuleHandleA(NULL);
        uintptr_t addr = 0;
        unsigned long code = 0;
        if (ep && ep->ExceptionRecord) {
            addr = (uintptr_t)ep->ExceptionRecord->ExceptionAddress;
            code = (unsigned long)ep->ExceptionRecord->ExceptionCode;
        }
        fprintf(f, "code=0x%08lX base=0x%p addr=0x%p rva=0x%p mark=%d\n",
                code, (void*)base, (void*)addr, (void*)(addr - base), g_dbgMark);
        fclose(f);
    }
    return EXCEPTION_EXECUTE_HANDLER;
}

/* Embedded MP3s are materialized atomically into the user's cache. Saves use a
 * different directory, and an externally supplied data directory is respected. */
static int PrepareBundledMusic(void) {
    wchar_t base[MAX_PATH], cache[MAX_PATH], path[MAX_PATH], temp[MAX_PATH];
    static const wchar_t* names[]={L"menu",L"explore",L"chase",L"safe",L"victory",L"defeat"};
    DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",base,MAX_PATH);
    if(!n || n>MAX_PATH-90)return 0;
    _snwprintf(cache,MAX_PATH,L"%ls\\CANITY",base);CreateDirectoryW(cache,NULL);
    if(!GetEnvironmentVariableW(L"CANITY_DATA_DIR",path,MAX_PATH)) {
        _snwprintf(path,MAX_PATH,L"%ls\\saves",cache);CreateDirectoryW(path,NULL);
        SetEnvironmentVariableW(L"CANITY_DATA_DIR",path);
        /* CRT getenv uses its own environment snapshot. */
        _wputenv_s(L"CANITY_DATA_DIR",path);
        /* 只有“程序自己挑的默认目录”才允许在不可写时继续尝试兜底位置。
           外部显式设置的 CANITY_DATA_DIR 是玩家的明确选择，保持权威，
           避免测试或玩家指定目录时悄悄写到别处。 */
        SetEnvironmentVariableW(L"CANITY_DATA_DIR_AUTO",L"1");
        _wputenv_s(L"CANITY_DATA_DIR_AUTO",L"1");
    }
    _snwprintf(cache,MAX_PATH,L"%ls\\CANITY\\audio-2.4.3",base);CreateDirectoryW(cache,NULL);
    for(int i=0;i<6;i++) {
        HRSRC res=FindResourceW(NULL,MAKEINTRESOURCEW(3000+i),MAKEINTRESOURCEW(10));
        if(!res)return 0;
        DWORD size=SizeofResource(NULL,res),written=0;
        const void* data=LockResource(LoadResource(NULL,res));if(!data || !size)return 0;
        _snwprintf(path,MAX_PATH,L"%ls\\%ls.mp3",cache,names[i]);
        _snwprintf(temp,MAX_PATH,L"%ls\\%ls-%lu.tmp",cache,names[i],GetCurrentProcessId());
        HANDLE f=CreateFileW(temp,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
        if(f==INVALID_HANDLE_VALUE)return 0;
        int ok=WriteFile(f,data,size,&written,NULL) && written==size;
        CloseHandle(f);
        if(!ok || !MoveFileExW(temp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) {
            DeleteFileW(temp);return 0;
        }
    }
    _wputenv_s(L"CANITY_AUDIO_DIR",cache);return 1;
}

/* This local experiment is deliberately not a drop-in stock executable.
   Fail before startup touches save or cloud state unless the launcher selects
   the adjacent, physical preview profile. */
static int CombinePreviewProfileIsolated(void) {
    wchar_t exe[MAX_PATH],picked[MAX_PATH],resolved[MAX_PATH],expected[MAX_PATH],value[8];
    DWORD n=GetModuleFileNameW(NULL,exe,MAX_PATH);
    if(!n || n>=MAX_PATH)return 0;
    wchar_t *leaf=wcsrchr(exe,L'\\');
    if(!leaf)return 0;
    *leaf=0;
    int len=swprintf(expected,MAX_PATH,L"%ls\\TestProfile",exe);
    if(len<=0 || len>=MAX_PATH)return 0;
    n=GetEnvironmentVariableW(L"CANITY_DATA_DIR",picked,MAX_PATH);
    if(!n || n>=MAX_PATH)return 0;
    n=GetFullPathNameW(picked,MAX_PATH,resolved,NULL);
    if(!n || n>=MAX_PATH || _wcsicmp(expected,resolved))return 0;
    if(GetEnvironmentVariableW(L"CANITY_PLAN20_PROFILE",value,8)!=1 || value[0]!=L'1')return 0;
    if(GetEnvironmentVariableW(L"CANITY_DATA_DIR_AUTO",value,8)!=1 || value[0]!=L'0')return 0;
    const DWORD attrs=GetFileAttributesW(expected);
    return attrs!=INVALID_FILE_ATTRIBUTES && (attrs&FILE_ATTRIBUTE_DIRECTORY) &&
           !(attrs&FILE_ATTRIBUTE_REPARSE_POINT);
}

#ifdef CANITY_LOCAL_RENEWAL
#include "qa_score_receipt.inc"
#endif
/* P4 is a local preview. Even if launched with a retail data path in its
   inherited environment, operate only in a distinct child profile. Deny
   redirection via junctions and fail closed if the folder is inaccessible. */
static int SelectCandidateProfile(void){
    wchar_t base[MAX_PATH],resolved[MAX_PATH],path[MAX_PATH];
    DWORD n=GetEnvironmentVariableW(L"CANITY_DATA_DIR",base,MAX_PATH);
    if(!n)n=GetEnvironmentVariableW(L"LOCALAPPDATA",base,MAX_PATH);
    if(!n || n>=MAX_PATH)return 70;
    n=GetFullPathNameW(base,MAX_PATH,resolved,NULL);
    if(!n || n>MAX_PATH-32)return 70;
#ifdef FINAL1_LOCAL
    if(swprintf(path,MAX_PATH,L"%ls\\CANITY-2.60-Final5",resolved)<0)return 70;
#elif defined(CANITY_CONNECTION_FINAL)
    if(swprintf(path,MAX_PATH,L"%ls\\CANITY-2.6.0-Connection",resolved)<0)return 70;
#elif defined(CANITY_CONNECTION_C6)
    if(swprintf(path,MAX_PATH,L"%ls\\CANITY-2.6-Connection-C6",resolved)<0)return 70;
#elif defined(CANITY_CONNECTION_C5)
    if(swprintf(path,MAX_PATH,L"%ls\\CANITY-2.6-Connection-C5",resolved)<0)return 70;
#elif defined(CANITY_CONNECTION_C4)
    if(swprintf(path,MAX_PATH,L"%ls\\CANITY-2.6-Connection-C4",resolved)<0)return 70;
#elif defined(CANITY_CONNECTION_C3)
    if(swprintf(path,MAX_PATH,L"%ls\\CANITY-2.6-Connection-C3",resolved)<0)return 70;
#elif defined(CANITY_CONNECTION_C2)
    if(swprintf(path,MAX_PATH,L"%ls\\CANITY-2.6-Connection-C2",resolved)<0)return 70;
#elif defined(CANITY_CONNECTION_C1)
    if(swprintf(path,MAX_PATH,L"%ls\\CANITY-2.6-Connection-C1",resolved)<0)return 70;
#else
    if(swprintf(path,MAX_PATH,L"%ls\\CANITY-2.6-Preview-7-Training",resolved)<0)return 70;
#endif
    if(!CreateDirectoryW(path,NULL) && GetLastError()!=ERROR_ALREADY_EXISTS)return 70;
    DWORD attr=GetFileAttributesW(path);
    if(attr==INVALID_FILE_ATTRIBUTES || !(attr&FILE_ATTRIBUTE_DIRECTORY) ||
       (attr&FILE_ATTRIBUTE_REPARSE_POINT))return 70;
    if(!SetEnvironmentVariableW(L"CANITY_DATA_DIR",path) || _wputenv_s(L"CANITY_DATA_DIR",path) ||
       !SetEnvironmentVariableW(L"CANITY_DATA_DIR_AUTO",L"0") || _wputenv_s(L"CANITY_DATA_DIR_AUTO",L"0") ||
       !SetEnvironmentVariableW(L"CANITY_DEPTH_LOCAL",L"1") || _wputenv_s(L"CANITY_DEPTH_LOCAL",L"1"))return 70;
    return 0;
}
#include "platform/legacy_launch_dialog.inc"

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
#ifdef CANITY_LOCAL_RENEWAL
    if(lpCmdLine && !strcmp(lpCmdLine,"--qa-audio-device"))return AudioEndpointProbe();
    if(lpCmdLine && !strcmp(lpCmdLine,"--qa-score"))return ScoreReceiptRun(0);
    if(lpCmdLine && !strcmp(lpCmdLine,"--qa-score-cues"))return ScoreReceiptRun(1);
#endif
    if(SelectCandidateProfile())return 70;
    /* The normal Windows release uses the standard save path. Keep the
       old opt-in preview namespace fail-closed, never required for play. */
    wchar_t previewProfile[8];
    if(GetEnvironmentVariableW(L"CANITY_PLAN20_PROFILE",previewProfile,8)==1 &&
       previewProfile[0]==L'1' && !CombinePreviewProfileIsolated())return 71;
    SetUnhandledExceptionFilter(CanityCrashHandler);
    /* Failure leaves the existing built-in music fallback available. */
    const int useDefaultProfile=!GetEnvironmentVariableW(L"CANITY_DATA_DIR",NULL,0);
    PrepareBundledMusic();
    PlatPresentLoadPreference();

    /* The application manifest sets per-monitor awareness before startup.
       Do not downgrade it with the process-wide legacy DPI call. */
    (void)hPrevInstance;
    (void)lpCmdLine;

    srand((unsigned int)time(NULL));
    timeBeginPeriod(1);

    if (!SaveUsesPreviewProfile() && !getenv("CANITY_DEPTH_LOCAL")) SteamZoneInit();
    /* 2026-11-05：云->本地的回写搬到存档分区了。
       顺序很重要：必须在 LoadSettings() **之前**跑完，
       否则读到的还是旧档、云端赢的那份要等下次启动才生效。 */
    {  SaveBackendSyncAll(); }
    int startupCloudError = g_saveState == 2 ? g_saveError : 0;
    if (SteamZoneReady()) for (int slot = 0; slot < SAVE_SLOTS; slot++) {
        if (!SaveBackendCloudBlocked(slot)) continue;
        int choice = PlatCloudConflictChoice(slot);
        if (choice) {
            int error = SaveBackendResolveCloud(slot, choice);
            SaveDiag("CLOUD explicit-choice slot=%d choice=%d error=%d", slot, choice, error);
            if (error) startupCloudError = error;
            else if (startupCloudError == SAVE_ERR_CLOUD_CONFLICT || startupCloudError == SAVE_ERR_CLOUD_BACKUP)
                startupCloudError = 0;
        }
    }
    if (SteamZoneReady()) for (int slot = 0; slot < SAVE_SLOTS; slot++)
        if (SaveBackendCloudBlocked(slot) && !startupCloudError) startupCloudError = SAVE_ERR_CLOUD_CONFLICT;
    if (useDefaultProfile && !startupCloudError && !SaveUsesPreviewProfile()) {
        int manual=0;
        const char *args=lpCmdLine?lpCmdLine:"";
        while(*args) {
            args+=strspn(args," \t");
            size_t n=strcspn(args," \t");
            if(n==sizeof("--recover-253")-1 && !strncmp(args,"--recover-253",n))manual=1;
            args+=n;
        }
        OfferLauncherRecovery(manual);
    }
    InitAchievements();
    CoopSessionReset();
    CoopImmersionInit();
    NetMetricsInit();
    NetSteamAdapterInit();
    NetLanInit();
    NetOnlineInit();
    SaveDiag("BOOT start exe=%s", (const char*)"");
    hasSave = LoadSettings();
    if (startupCloudError && (g_saveState != 2 || !g_saveError)) {
        g_saveState = 2; g_saveError = startupCloudError;
    }
    SaveDiag("BOOT LoadSettings done hasSave=%d state=%d err=%d", hasSave, g_saveState, g_saveError);

    /* ==================================================================
     * v6 第 ㉕ 轮：**UI 调试入口**（自检用，不影响正常游玩）
     * ==================================================================
     * 为什么要有这个
     *   「配色 / 布局好不好看」这件事，我一直说"需要你看"。
     *   但其实我可以自己截图 —— 只要能让程序**直接开到那一页**。
     *
     *   设了 CANITY_UI 环境变量就直接进那一页：
     *       set CANITY_UI=skills      技能树
     *       set CANITY_UI=ach         成就墙
     *       set CANITY_UI=bestiary    图鉴
     *       set CANITY_UI=bank        银行
     *   没设就正常启动。
     *
     *   这只是**读一个环境变量**，不影响存档、不影响正常玩家。
     * ================================================================ */
    {
        const char* ui = getenv("CANITY_UI");
        if (ui && ui[0]) {

            SkillInitOnce();
            if (strcmp(ui, "skills") == 0 || strcmp(ui, "hub") == 0)
                currentState = STATE_HUB;
            else if (strcmp(ui, "ach") == 0)
                currentState = STATE_ACHIEVEMENTS;
            else if (strcmp(ui, "bestiary") == 0)
                currentState = STATE_BESTIARY;
            else if (strcmp(ui, "bank") == 0)
                currentState = STATE_BANK;
            else if (strcmp(ui, "multiplayer") == 0 || strcmp(ui, "lan") == 0 || strcmp(ui, "online") == 0)
                UiMultiplayerOpen();
            /* v6 第 ㉚ 轮：**shop / bench 的调试入口已删除**
               它们要先进一局（StartGame → GenerateLevel），
               而这段代码跑在 CreateWindowEx **之前** ——
               实测直接进程无窗口（连开 6 个都没有 MainWindowTitle）。
               要看商店就在游戏里按 T，别在这里造第二套启动路径。 */
        }
    }

    InitAchievements();
    CoopSessionReset();
    CoopImmersionInit();
    NetMetricsInit();
    NetSteamAdapterInit();
    NetLanInit();
    NetOnlineInit();          /* 只填静态字段，不覆盖存档里的进度 */
    MusicInit();
    MusicLoadGameTracks();
    InitAudio();

    InitPixels();
    SpritesInit();   /* v2.1：烘焙精灵（一次性，约 40~80ms） */
    GenerateThemeTextures(0);   /* 启动用 BRICK 主题 */
    InitWorkers();

    const char CLASS_NAME[] = "CanityEngine";
    WNDCLASS wc;
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClass(&wc);

#ifdef FINAL1_LOCAL
    const char *windowTitle="CANITY 2.6.0 Connection";
#else
    const char *windowTitle="CANITY " CANITY_DISPLAY_VERSION " - Training Update";
#endif
    g_hwnd = CreateWindowEx(0, CLASS_NAME, windowTitle,
                            WS_OVERLAPPEDWINDOW & ~WS_THICKFRAME,   /* v1.8：保留最大化按钮（原来被 ~WS_MAXIMIZEBOX 禁掉） */
                            CW_USEDEFAULT, CW_USEDEFAULT, 816, 639,
                            NULL, NULL, hInstance, NULL);
    if (!g_hwnd) return 1;
    SyncWindowIme();

    ShowWindow(g_hwnd, nCmdShow);
    /* ==================================================================
     * 修：**启动后要手动点一下窗口键盘才生效**
     * ==================================================================
     * `ShowWindow` 只负责显示，不保证拿到**前台焦点**。
     * 从别的程序（终端 / 启动器 / 桌面快捷方式）拉起来时，
     * 窗口会开在后面，键盘消息全落在原来的前台窗口上 ——
     * 玩家看到画面了，但按什么键都没反应，得先用鼠标点一下。
     *
     * 三步把它拉到前台：
     *   ① 提到 Z 序最上（不移动、不改大小）
     *   ② 请求前台
     *   ③ 显式把键盘焦点给客户区
     * ②有可能被系统拒绝（前台锁），后面 ForceCursor + 首帧的
     * SetFocus 兜底，至少鼠标点一下之后不会再丢。
     * ================================================================== */
    SetWindowPos(g_hwnd, HWND_TOP, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    SetForegroundWindow(g_hwnd);
    SetFocus(g_hwnd);
    ForceCursor(1);
    ApplyDisplayMode();
    { const char* preview=getenv("CANITY_UI");
      if(preview && (!strcmp(preview,"shop") || !strcmp(preview,"tree") || !strcmp(preview,"upgrade"))) {
        StartGame();ShopOpen(currentLevel);currentState=STATE_SAFEHOUSE;
        shopPage=!strcmp(preview,"tree")?SHP_TREE:(!strcmp(preview,"upgrade")?SHP_UPGRADE:SHP_SHOP);
        ForceCursor(1);uiDirty=1;
      }
    }

    /* 2026-11-06（R1）：时钟归平台层，主循环只拿单调秒数 */

    double accum = 0.0;       /* 逻辑累加器 */
    double clock = 0.0;       /* 呈现排程时钟（秒，绝对；睡眠处会刷新） */
    double clockPrev = PlatNow();   /* 上一次循环顶部的采样，仅用于算 dt */
    DesktopFramePacer pacer = {-1, 0.0};
    double fpsStart = clockPrev;
    int fpsFrames = 0;

    int running = 1;
    MSG msg;

    while (running) {
        SyncWindowIme();

        SyncWindowSize();   /* v2.2：每帧对齐 winW/winH（DPI/最大化/改窗口都能兜住） */
        int guard = 0;
        while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) { running = 0; break; }
            TranslateMessage(&msg);
            DispatchMessage(&msg);
            SyncWindowIme();
            if (++guard > 256) break;   /* 防止任何消息风暴把渲染饿死 */
        }
        if (!running) break;

        double absNow = PlatNow();
        /* dt 必须基于「上一次循环顶部」的采样：睡眠/自旋里刷新的 clock 不能参与，
           否则一帧的真实时长会被算少，逻辑就变慢动作 */
        double dt = absNow - clockPrev;
        clockPrev = absNow;
        clock = absNow;
        g_timeSec = absNow;
        SteamZoneTick((float)dt);
        SteamZoneMusicDuckTick((float)dt);
        MusicGameFrame((float)dt,g_hwnd && IsIconic(g_hwnd),PlatFocused());
        AudioMaintain();
        if (dt > 0.25) dt = 0.25;
        if (dt < 0.0) dt = 0.0;

        /* gamma 变动时重建查表（只在改动的那一帧做） */
        if (gammaValue != gammaBuilt) { BuildShadeTables(); gammaBuilt = gammaValue; }

        /* --- 逻辑：固定 120Hz 步进，与渲染帧率完全无关 --- */
        DesktopAdvanceLogic(&accum, dt, LOGIC_STEP, DesktopTick, ClearKeyEdges);

        /* --- 渲染：按绝对时刻排程，帧数上限不会被渲染耗时吃掉 --- */
        int cap = fpsCaps[fpsCapIndex];
        int minimized = PlatMinimized();
        int active = (currentState == STATE_PLAYING) && !minimized && PlatFocused();
        int presentationDirty = !minimized && PlatPresentNeedsFrame();
        int doRender = DesktopFrameReady(&pacer, active, cap, clock, uiDirty || presentationDirty);

        if (doRender) {
            /* 最小化时只清脏标记，避免 uiDirty 常挂导致忙等空转 */
            if (!minimized) {
                /* 2026-11-06（R1）：渲染耗时也走平台时钟 */
                double rt0 = PlatNow();
                RenderFrame();
                lastRenderMs = (PlatNow() - rt0) * 1000.0;
                NetMetricsRecordClientFrameMs(lastRenderMs);
                if (lastRenderMs > frameMsMax) frameMsMax = lastRenderMs;
                fpsFrames++;
            }
            uiDirty = 0;
        }

        /* v1.9：UI 布局自检 —— exe 同目录放一个 dump_ui.flag，
           游戏就会每 30 帧把当前帧的文字矩形写进 ui_layout.txt。
           这样不依赖键盘，脚本也能触发。 */
        {
            static int uiCheckFrames = 0;
            static int uiFlagChecked = 0;
            if (!uiFlagChecked) {
                char probe[MAX_PATH];
                GetModuleFileNameA(NULL, probe, MAX_PATH);
                char* sl = strrchr(probe, '\\');
                if (sl) sl[1] = 0; else probe[0] = 0;
                strncat(probe, "dump_ui.flag", MAX_PATH - strlen(probe) - 1);
                uiFlagChecked = FileExists(probe) ? 1 : -1;
            }
            if (uiFlagChecked > 0 && (++uiCheckFrames % 30) == 0) {
                DumpUILayout("ui_layout.txt");
            }
        }


        /* Count frames completed by this renderer, not monitor refreshes.
           FPS uses wall time even if the simulation truncated a long stall. */
        double finished = PlatNow();
        if (finished - fpsStart >= 0.5) {
            currentFps = (int)(fpsFrames / (finished - fpsStart) + 0.5);
            fpsFrames = 0;
            fpsStart = finished;
            frameMsMax = lastRenderMs;
        }

        /* Unlimited foreground play goes straight back to the message pump.
           Optional caps wait for input, the next logic tick or the render deadline. */
        unsigned waitMs = DesktopFrameWaitMs(&pacer, clock + (LOGIC_STEP - accum), finished);
        if (waitMs)
            MsgWaitForMultipleObjectsEx(0, NULL, (DWORD)waitMs, QS_ALLINPUT, MWMO_INPUTAVAILABLE);

    }

    if (currentState == STATE_PLAYING || currentState == STATE_PAUSED) SaveGame();
    CoopImmersionShutdown();
    NetOnlineShutdown();
    NetLanShutdown();
    NetSteamAdapterShutdown();
    PlatShutdown();
    free(vignetteMask);
    ShutdownAudio();
    MusicShutdown();
    SteamZoneStoreStats();
    SteamZoneShutdown();
    ShutdownWorkers();
    timeEndPeriod(1);
    return 0;
}

#endif /* CANITY_WEB */
