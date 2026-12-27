/* Win32 worker pool, shared across software 3D, classic rendering and post-processing. */
enum { WALL_REPLAY_PHASE=4, VOLUME_PREPARE=5, VOLUME_DRAW=6, SANITY_ECHO=7, VOLUME_SCALE=8 };
static void volumeWork(int phase,int part);
static void RenderWallReplayBand(int x0,int x1);
#define MAX_PARTS 9   /* 1 主线程 + 最多 8 个工作线程 */
typedef struct {
    HANDLE hThread;
    HANDLE hStart;   /* 自动复位：主线程派活 */
    HANDLE hDone;    /* 自动复位：工作线程完工 */
    int y0, y1;      /* 地板 / 后处理的行范围 */
    int x0, x1;      /* 墙体的列范围 */
    int phase;       /* 1=地板 2=墙体 3=后处理 */
} Worker;

static Worker g_workers[MAX_PARTS];
static int g_workerCount = 0;   /* 不含主线程 */
static int g_parts = 1;
static volatile LONG g_stop = 0;

static DWORD WINAPI WorkerMain(LPVOID param) {
    Worker* w = (Worker*)param;
    for (;;) {
        if (WaitForSingleObject(w->hStart, INFINITE) != WAIT_OBJECT_0) break;
        if (g_stop) break;
        if (w->phase == 1) RenderFloorBand(w->y0, w->y1);
        else if (w->phase == 2) RenderWallBand(w->x0, w->x1);
        else if (w->phase == 3) RenderPostBand(w->y0, w->y1);
        else if(w->phase==SANITY_ECHO)SanityEchoSource(w->y0,w->y1);
        else if (w->phase == WALL_REPLAY_PHASE) RenderWallReplayBand(w->x0,w->x1);
        else if (w->phase==VOLUME_PREPARE || w->phase==VOLUME_DRAW || w->phase==VOLUME_SCALE) volumeWork(w->phase,(int)(w-g_workers));
        SetEvent(w->hDone);
    }
    return 0;
}

void InitWorkers(void) {
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    int want = (int)si.dwNumberOfProcessors - 1;
    if (want > MAX_PARTS - 1) want = MAX_PARTS - 1;
    if (want < 0) want = 0;

    g_workerCount = 0;
    g_stop = 0;   /* 允许重复初始化（例如重启线程池） */
    for (int i = 0; i < want; i++) {
        Worker* w = &g_workers[i];
        w->hStart = CreateEvent(NULL, FALSE, FALSE, NULL);
        w->hDone = CreateEvent(NULL, FALSE, FALSE, NULL);
        if (!w->hStart || !w->hDone) break;
        w->phase = 0;
        w->hThread = CreateThread(NULL, 0, WorkerMain, w, 0, NULL);
        if (!w->hThread) break;
        g_workerCount++;
    }
    g_parts = g_workerCount + 1;
}

void ShutdownWorkers(void) {
    g_stop = 1;
    for (int i = 0; i < g_workerCount; i++) SetEvent(g_workers[i].hStart);
    for (int i = 0; i < g_workerCount; i++) {
        WaitForSingleObject(g_workers[i].hThread, 1000);
        CloseHandle(g_workers[i].hThread);
        CloseHandle(g_workers[i].hStart);
        CloseHandle(g_workers[i].hDone);
    }
    g_workerCount = 0;
    g_parts = 1;
}

static void SplitRange(int lo, int hi, int part, int parts, int* outLo, int* outHi) {
    int n = hi - lo;
    if (n < 0) n = 0;
    *outLo = lo + n * part / parts;
    *outHi = lo + n * (part + 1) / parts;
}

/* 派活并等所有分片画完；worker 数可以是 0（单线程退化） */
/* 一旦某次等 worker 超时，就永久降级成单线程渲染 */
static int g_workersBroken = 0;

void RunPhase(int phase) {
    int y0, y1;
    if (g_workersBroken) {          /* 不用线程了：整帧主线程画，宁可掉帧不崩 */
        if (phase==VOLUME_PREPARE || phase==VOLUME_DRAW || phase==VOLUME_SCALE) { volumeWork(phase,0);return; }
        if (phase == 1) { RenderFloorBand(0, renderH); return; }
        if (phase == 2) { RenderWallBand(0, renderW); return; }
        if (phase == WALL_REPLAY_PHASE) { RenderWallReplayBand(0,renderW); return; }
        if(phase==SANITY_ECHO){SanityEchoSource(0,renderH);return;}
        RenderPostBand(0, renderH);
        return;
    }
    for (int i = 0; i < g_workerCount; i++) {
        /* v2.0：三个相位统一按 (workerCount+1) 等分，主线程吃最后一份。
           原来 phase 1 让主线程独画上半屏、8 个 worker 只分下半屏 ——
           实际加速比只有 ~2× 而不是 9×。 */
        if (phase == 1) { SplitRange(0, renderH, i, g_parts, &g_workers[i].y0, &g_workers[i].y1); }
        else if (phase == 2 || phase == WALL_REPLAY_PHASE) { SplitRange(0, renderW, i, g_parts, &g_workers[i].x0, &g_workers[i].x1); }
        else { SplitRange(0, renderH, i, g_parts, &g_workers[i].y0, &g_workers[i].y1); }
        g_workers[i].phase = phase;
        SetEvent(g_workers[i].hStart);
    }

    int p = g_workerCount;
    if (phase == 1) {
        /* 主线程吃第 g_workerCount 份（最后一段），和 worker 不重叠 */
        int a0, a1;
        SplitRange(0, renderH, g_workerCount, g_parts, &a0, &a1);
        RenderFloorBand(a0, a1);
    }
    else if (phase == 2 || phase == WALL_REPLAY_PHASE) {
        int x0,x1;SplitRange(0,renderW,p,g_parts,&x0,&x1);
        if(phase==2)RenderWallBand(x0,x1);
        else RenderWallReplayBand(x0,x1);
    }
    else if (phase==VOLUME_PREPARE || phase==VOLUME_DRAW || phase==VOLUME_SCALE) volumeWork(phase,p);
    else { SplitRange(0, renderH, p, g_parts, &y0, &y1);
        if(phase==SANITY_ECHO)SanityEchoSource(y0,y1);else RenderPostBand(y0, y1); }

    for (int i = 0; i < g_workerCount; i++) {
        /* v2.7：超时绝不能再往下走 —— worker 还在往 pixels/zBuffer 写，
           下一相位（甚至 InitPixels 重建 DIB）会跟它并发写同一块缓冲。 */
        /* Do not reuse the mesh bins until every writer has retired. */
        DWORD waitMs=phase==VOLUME_PREPARE||phase==VOLUME_DRAW||phase==VOLUME_SCALE||phase==SANITY_ECHO ? INFINITE:2000;
        if (WaitForSingleObject(g_workers[i].hDone, waitMs) != WAIT_OBJECT_0) {
            g_workersBroken = 1;
            break;
        }
    }
    if (g_workersBroken) {
        /* 兜底：这一帧剩下的部分全部在主线程补完 */
        if (phase == 1) RenderFloorBand(0, renderH);
        else if (phase == 2) RenderWallBand(0, renderW);
        else if (phase == WALL_REPLAY_PHASE) RenderWallReplayBand(0,renderW);
        else if(phase==SANITY_ECHO)SanityEchoSource(0,renderH);
        else RenderPostBand(0, renderH);
    }
}
