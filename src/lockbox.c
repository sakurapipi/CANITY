/* Lock puzzles own transient controls; Container owns persistent lock fields. */
#include "ui_field_style.h"
#include "common.h"
#include "run_stats.h"
#include "wallet.h"
#include "room_theme.h"
#include "lockbox.h"
#include "loop_api.h"
#include "player_api.h"
#include "world_api.h"
#include "present_api.h"
#include "entity.h"
#include "ui.h"
#include "audio.h"
#include "lang.h"
#include "config_256.h"
#include "environment_256.h"

#define LOCK_DIALS 3
#define LOCK_DIGITS 8
#define LOCK_WIRES 3
#define LOCK_EQ_BANDS 3
#define LOCK_EQ_STEPS 8
#define LOCK_TUNE_KNOBS 3
#define LOCK_TUNE_STEPS 8

/* 过载：目标区半宽（0..1 的比例）与红线 */
#define LOCK_OV_ZONE_W   0.10f
#define LOCK_OV_RED      1.00f
/* 锯锁：进度换算与卡锯阈值 */
#define LOCK_SAW_GAIN    0.00035f
#define LOCK_SAW_LOSS    0.00012f
#define LOCK_SAW_BEAT_HZ 0.34f     /* 节拍往返频率（Hz），越小越慢 */
#define LOCK_SAW_STALL   0.28f     /* 反向硬顶多久算卡锯（秒） */



typedef struct { int x0, y0, x1, y1; } LockBox;

/* Internal hit codes shared by pointer routing and the overlay. */
enum {
    LOCK_HIT_NONE = 0,
    LOCK_HIT_DIAL,
    LOCK_HIT_UP,
    LOCK_HIT_DOWN,
    LOCK_HIT_NODE_L,
    LOCK_HIT_NODE_R,
    LOCK_HIT_BAR_UP,
    LOCK_HIT_BAR_DOWN,
    LOCK_HIT_KNOB_INC,
    LOCK_HIT_KNOB_DEC,
    LOCK_HIT_HANDLE,      /* 2026-11-05：过载 / 锯锁的「按住」区域 */
    LOCK_HIT_BACK
};

static int LockHitTest(int mx, int my, int* action);

/* v3.0：**锁盘用自己的 UI 基准**。
   上游的 LUIS(v) 是 v*(winH/600)，我的 LUIS(v) 是 v*(renderH/458)。
   锁盘坐标是按上游 600 基准设计的，用我的 UIS 会放大 1.55 倍 ——
   调波器面板 LUIS(520)=807px 超过屏幕 711px，整个界面就崩了。
   这里恢复成 600 基准，只作用于锁盘内部。 */
#define LUIS(v) ((int)((v) * winH / 600 + 0.5f))   /* winH == renderH（SyncWindowSize 保证） */

/* 上游的全局状态 */
int lockActive = 0;
static int lockTarget = -1;
static int lockCursor = 0;
static int lockType = LOCK_TYPE_DIAL;
static int lockCode;  /* Identifies the puzzle at opening; never written back. */
static int lockDigits[LOCK_DIALS] = {0, 0, 0};
static int lockWireSel = -1;
static int lockWireLink[LOCK_WIRES] = {-1, -1, -1};
static int lockEqVal[LOCK_EQ_BANDS] = {0, 0, 0};
static int lockTuneVal[LOCK_TUNE_KNOBS] = {0, 0, 0};
int lockIgnoreVK = 0;
static int tunerFocus=0;

/* ==================================================================
 * 2026-11-05：**两种新锁的状态**
 * ------------------------------------------------------------------
 * 这两种和原来四种的根本区别：原来四种都是「点一下就变一个值」，
 * 这两种是**按住不放**才有意义 —— 所以需要一个逐帧的 LockTick()。
 *
 * 设计意图（对照旧四种的三个缺陷）：
 *   · 旧四种没有失败代价  → SAW 拖太快会卡锯（发噪音）
 *   · 旧四种零世界联动    → SAW 卡锯 / OVERLOAD 过载都会 MakeNoise
 *   · 旧四种技能维度单一  → 一个是节奏、一个是蓄力控制
 * ================================================================ */
static int   lockMouseDown   = 0;
static float lockOvVal       = 0.0f;
static float lockOvTarget    = 0.60f;
static float lockOvFlash     = 0.0f;
static float lockSawProgress = 0.0f;
static float lockSawBeat     = 0.0f;
static float lockSawStall    = 0.0f;
static float lockSawLastX = 0.0f;   /* 上一帧鼠标 X（算拖动量） */
static int   lockSawArm   = 0;      /* 已经按下过才算拖动 */

int locksOpened = 0;
/* 对外的开关 */
void LockOpenFor(int idx, int type) {
    if (idx < 0 || idx >= containerCount || idx >= MAX_CONTAINERS ||
        type < 0 || type >= LOCK_TYPE_COUNT) return;
    const Container* box = &containers[idx];
    if (!box->active || !box->locked || box->lockType != type) return;
    lockTarget = idx;
    lockType = type;
    lockCode = box->lockCode;
    lockActive = 1;
    /* 打开锁盘的就是交互键。它现在还是按下状态，WM_KEYDOWN 的自动重复
       会立刻命中「任意键退出」，锁盘刚出现就被关掉。记录这个键，
       等它松开之后才允许它再次关闭锁盘。 */
    lockIgnoreVK = g_bindings[ACT_INTERACT];
    lockCursor = 0;
    tunerFocus=0;
    lockWireSel = -1;
    for (int i = 0; i < LOCK_DIALS; i++) lockDigits[i] = 0;   /* v3.0：开新锁必须清空拨盘 */
    for (int i = 0; i < LOCK_WIRES; i++) lockWireLink[i] = -1;
    for (int i = 0; i < LOCK_EQ_BANDS; i++) lockEqVal[i] = 0;
    for (int i = 0; i < LOCK_TUNE_KNOBS; i++) lockTuneVal[i] = 0;
    /* 2026-11-05：新锁的状态也要清 —— 否则上一次过载的充能会带进来，
       OPEN 的瞬间就直接判成过红线。 */
    lockMouseDown   = 0;
    lockOvVal       = 0.0f;
    lockOvFlash     = 0.0f;
    lockSawProgress = 0.0f;
    lockSawStall    = 0.0f;
    lockSawArm      = 0;
    /* 过载的绿区位置由这个箱子的 lockCode 决定，同一个箱子每次重开位置一致 */
    lockOvTarget = 0.42f + (float)((lockCode >> 2) % 34) * 0.01f;
    /* v3.0：**必须释放鼠标** —— 上游 OpenLockOverlay 有这段，我移植时漏了。
       不释放的话：光标还在隐藏（游戏内 ForceCursor(0)），
       鼠标还被锁在屏幕中心做视角控制，玩家既看不到指针也移不动，
       于是「锁盘每一个按钮都点不到」。 */
    {



        isCharging = 0;          /* 开锁时不能带着投掷蓄力 */
        mouseCharge = 0.0f;
        ForceCursor(1);
        ForceCursor(1);   /* 2026-11-06（R4）：光标样式归平台层 */
        firstMouseMove = 1;
        PlaySfx(SFX_SEARCH, 0.4f);
    }
    uiDirty = 1;
}
static int LockDigit(int code, int dial) {
    if (dial < 0 || dial >= LOCK_DIALS) return 0;
    return (code >> (dial * 4)) & (LOCK_DIGITS - 1);
}

/* 比对「位置正确」的位数，用于给玩家反馈 */
static int LockCorrectCount(int code, const int* digits) {
    if (!digits) return 0;
    int n = 0;
    for (int d = 0; d < LOCK_DIALS; d++)
        if (digits[d] == LockDigit(code, d)) n++;
    return n;
}

static void LockAdjustDigit(int dial, int delta) {
    if (dial < 0 || dial >= LOCK_DIALS) return;
    int v = lockDigits[dial] + delta;
    v %= LOCK_DIGITS;
    if (v < 0) v += LOCK_DIGITS;   /* C 的 % 对负数取负，这里补回环形 */
    lockDigits[dial] = v;
}

void CloseLockOverlay(void) {
    int wasActive = lockActive;
    lockActive = 0;
    lockTarget = -1;
    lockIgnoreVK = 0;
    /* v3.0：**解锁后短暂禁止进藏身点** ——
       用户实测「长按解锁箱完之后会被自动吸附到柜子里」：
       E 还按着 -> 自动重复再置 keyPressed -> 藏身分支接管。
       这里上 0.4 秒封锁，等玩家松手。 */
    {

        hideBlockTimer = 0.4f;
    }
    if (wasActive) {
        /* 鼠标交还视角控制，并复位输入边沿 ——
           否则「点 BACK」的那一下左键会被当成投掷起手。 */
        ForceCursor(0);
        resetInputState = 1;
        firstMouseMove = 1;
    }
    uiDirty = 1;
}

static int LockTargetMatches(void) {
    if (lockTarget < 0 || lockTarget >= containerCount || lockTarget >= MAX_CONTAINERS) return 0;
    const Container* box = &containers[lockTarget];
    return box->active && box->locked && box->lockType == lockType && box->lockCode == lockCode;
}

static int LockKeepLive(void) {
    if (!lockActive) return 0;
    if (LockTargetMatches()) return 1;
    CloseLockOverlay();  /* Another owner retired or changed the lock. */
    return 0;
}

static void LockUnlock(void) {
    if (!LockKeepLive()) return;
    const int idx = lockTarget;
    Container* box = &containers[idx];
    box->locked = 0;
    box->lockType = LOCK_TYPE_DIAL;
    box->lockCode = 0;
    locksOpened++;              /* LOCKSMITH 成就 */
    /* Vault receipts already include the puzzle: no extra gold outside its pool. */
    static char receipt[96];
    if(!RoomThemeVaultChest(idx)) {
        int nominal=(int)((GOLD_LOCK_BASE+GOLD_LOCK_STEP*(float)currentLevel)*
                          (CanityRules256Active()?Env256CovenantRewardMul():1.0f)+0.5f);
        int before=WalletRun(); WalletAddRun(nominal);
        int credited=WalletRun()-before;
        totalGoldEarned=credited>INT_MAX-totalGoldEarned?INT_MAX:totalGoldEarned+credited;
        snprintf(receipt,sizeof receipt,Tr("UNLOCKED | +%d GOLD","已开锁 ｜ +%d 金币"),credited);
        pickupMsg=receipt;
    }else pickupMsg=Tr("UNLOCKED","已开锁");
    PlaySfx(SFX_CRANK,.30f);PlaySfx(SFX_ECHO,.49f);
    pickupMsgTimer=2.f;
    CloseLockOverlay();
}

/* 某个拨盘是不是已经停在正确数字上。
   声音是主反馈，这个给的是视觉兜底（静音玩家 / 没听清时也能确认）。 */
static int LockDialSolved(int dial) {
    if (!lockActive || lockTarget < 0 || lockTarget >= containerCount) return 0;
    if (dial < 0 || dial >= LOCK_DIALS) return 0;
    return lockDigits[dial] == LockDigit(lockCode, dial);
}

/* 三个拨盘是否都停在正确数字上 */
static int LockAllCorrect(void) {
    if (lockTarget < 0 || lockTarget >= containerCount) return 0;
    return LockCorrectCount(lockCode, lockDigits) == LOCK_DIALS;
}

/* ---- 拨盘锁 ---- */
/* 拨一格：这一格**拨对了**给清脆的「咔哒」，拨错给沉闷的一声。
   玩家靠耳朵找数字，不需要任何密码提示；三个盘都对了直接开锁。 */
static void LockTurnDial(int dial, int delta) {
    if (!lockActive || lockType != LOCK_TYPE_DIAL) return;
    if (lockTarget < 0 || lockTarget >= containerCount) return;
    if (dial < 0 || dial >= LOCK_DIALS) return;

    LockAdjustDigit(dial, delta);
    lockCursor = dial;
    int right = (lockDigits[dial] == LockDigit(lockCode, dial));
    PlaySfx(right ? SFX_PICKUP : SFX_GLASS, right ? 0.60f : 0.45f);

    if (LockAllCorrect()) LockUnlock();
    uiDirty = 1;
}

/* ---- 接线锁 ----
   左端子颜色固定（上到下 0/1/2），右端子是它的一种排列。
   点左端再点右端：颜色相同就接上，不同就断开重选。 */
static const int kWirePerm[6][LOCK_WIRES] = {
    {0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}
};

static int LockWireColor(int leftIdx) {
    if (leftIdx < 0 || leftIdx >= LOCK_WIRES) return -1;
    return leftIdx;
}

static int LockWireRightColor(int rightIdx) {
    if (rightIdx < 0 || rightIdx >= LOCK_WIRES) return -1;
    if (lockTarget < 0 || lockTarget >= containerCount) return -1;
    int p = lockCode % 6;
    if (p < 0) p += 6;
    return kWirePerm[p][rightIdx];
}

/* 返回 1 = 配色正确、已连上；0 = 颜色不对（拨错，给沉闷声） */
static int LockWireConnect(int left, int right) {
    if (!lockActive || lockType != LOCK_TYPE_WIRE) return 0;
    if (left < 0 || left >= LOCK_WIRES || right < 0 || right >= LOCK_WIRES) return 0;
    if (lockWireLink[left] >= 0) return 0;          /* 这根已经接好了 */

    if (LockWireColor(left) != LockWireRightColor(right)) {
        PlaySfx(SFX_GLASS, 0.50f);
        lockWireSel = -1;
        return 0;
    }
    lockWireLink[left] = right;
    lockWireSel = -1;
    PlaySfx(SFX_PICKUP, 0.60f);

    int all = 1;
    for (int i = 0; i < LOCK_WIRES; i++) if (lockWireLink[i] < 0) all = 0;
    if (all) LockUnlock();
    uiDirty = 1;
    return 1;
}

static void LockWireClickNode(int idx, int side) {
    if (side == 0) {
        lockWireSel = idx;
        PlaySfx(SFX_PICKUP, 0.30f);
        uiDirty = 1;
    } else if (lockWireSel >= 0) {
        LockWireConnect(lockWireSel, idx);
    }
}

/* ---- 均衡器锁 ----
   3 根推子各 0..LOCK_EQ_STEPS-1 档，目标高度藏在 lockCode 里。
   拨到正确档位给「咔哒」，否则沉闷；三根都对自动开锁。 */
static int LockEqTarget(int band) {
    if (band < 0 || band >= LOCK_EQ_BANDS) return 0;
    if (lockTarget < 0 || lockTarget >= containerCount) return 0;
    return (lockCode >> (band * 3)) & 7;
}

static int LockEqSolved(void) {
    if (lockTarget < 0 || lockTarget >= containerCount) return 0;
    for (int b = 0; b < LOCK_EQ_BANDS; b++)
        if (lockEqVal[b] != LockEqTarget(b)) return 0;
    return 1;
}

static void LockEqAdjust(int band, int delta) {
    if (!lockActive || lockType != LOCK_TYPE_EQ) return;
    if (lockTarget < 0 || lockTarget >= containerCount) return;
    if (band < 0 || band >= LOCK_EQ_BANDS) return;
    int v = lockEqVal[band] + delta;
    v %= LOCK_EQ_STEPS;
    if (v < 0) v += LOCK_EQ_STEPS;
    lockEqVal[band] = v;

    PlaySfx(v == LockEqTarget(band) ? SFX_PICKUP : SFX_GLASS, 0.50f);
    if (LockEqSolved()) LockUnlock();
    uiDirty = 1;
}

/* ---- 调波器锁 ----
   示波器上叠着两条波形：目标是暗色，玩家的是亮色。
   三个旋钮（振幅 / 频率 / 相位）拧到目标值，两条曲线就完全重合。
   旋钮到位给「咔哒」，没到位给沉闷声 —— 和另外两种锁一致。 */
static int LockTuneTarget(int knob) {
    if (knob < 0 || knob >= LOCK_TUNE_KNOBS) return 0;
    if (lockTarget < 0 || lockTarget >= containerCount) return 0;
    return (lockCode >> (knob * 3)) & 7;
}

static int LockTuneSolved(void) {
    if (lockTarget < 0 || lockTarget >= containerCount) return 0;
    for (int k = 0; k < LOCK_TUNE_KNOBS; k++)
        if (lockTuneVal[k] != LockTuneTarget(k)) return 0;
    return 1;
}

static void LockTuneAdjust(int knob, int delta) {
    if (!lockActive || lockType != LOCK_TYPE_TUNE) return;
    if (lockTarget < 0 || lockTarget >= containerCount) return;
    if (knob < 0 || knob >= LOCK_TUNE_KNOBS) return;
    int v = lockTuneVal[knob] + delta;
    v %= LOCK_TUNE_STEPS;
    if (v < 0) v += LOCK_TUNE_STEPS;
    lockTuneVal[knob] = v;

    PlaySfx(v == LockTuneTarget(knob) ? SFX_PICKUP : SFX_GLASS, 0.50f);
    if (LockTuneSolved()) LockUnlock();
    uiDirty = 1;
}

int LockTuneInput(int vk,int wheel) {
    /* Unrelated keys are consumed by the modal router, never a request to
     * retire it, and other lock types own their own liveness policy. */
    if(!wheel && vk!='A' && vk!='D' && vk!='W' && vk!='S' &&
       vk!=VK_LEFT && vk!=VK_RIGHT && vk!=VK_UP && vk!=VK_DOWN)return 0;
    if(lockType!=LOCK_TYPE_TUNE || !LockKeepLive())return 0;
    if(vk=='A'||vk==VK_LEFT)tunerFocus=(tunerFocus+LOCK_TUNE_KNOBS-1)%LOCK_TUNE_KNOBS;
    else if(vk=='D'||vk==VK_RIGHT)tunerFocus=(tunerFocus+1)%LOCK_TUNE_KNOBS;
    else if(vk=='W'||vk==VK_UP||wheel>0)LockTuneAdjust(tunerFocus,1);
    else if(vk=='S'||vk==VK_DOWN||wheel<0)LockTuneAdjust(tunerFocus,-1);
    else return 0;
    uiDirty=1;return 1;
}
/* 鼠标点击锁盘：按锁型分派到各自的控件。
   布局由 ui.c 的 LockHitTest 提供，和绘制共用同一套几何。 */
/* ==================================================================
 * 2026-11-05：**过载 OVERLOAD 与 锯锁 SAW**
 * ================================================================== */

/* ---- 共用：几何。铁律二十一 [AD-21]：布局 / 绘制 / 命中同一份几何 ---- */
static LockBox LockPanelBox(void);   /* 定义在下面（命中测试那一节） */

static LockBox LockHandleBarBox(void) {
    LockBox p = LockPanelBox();
    LockBox b;
    b.x0 = p.x0 + LUIS(60);
    b.x1 = p.x1 - LUIS(60);
    b.y0 = p.y0 + LUIS(196);
    b.y1 = b.y0 + LUIS(40);
    return b;
}

/* ---- 过载：过红线的惩罚 ---- */
static void OverloadBlow(void) {


    lockOvFlash = 0.45f;
    lockOvVal   = 0.0f;
    battery -= 10.0f;
    if (battery < 0.0f) battery = 0.0f;
    if(sanity>0)floorTookDamage=tookDamage=1;
    sanity -= 3.0f;
    if (sanity < 0.0f) sanity = 0.0f;
    MakeActionNoise(posX,posY,15.0f,NOISE_LOCK);
    PlaySfx(SFX_GLASS, 0.75f);
    uiDirty = 1;
}

/* ---- 过载：松手判定 ---- */
static void OverloadRelease(void) {
    float d = lockOvVal - lockOvTarget;
    if (d < 0.0f) d = -d;

    if (d <= LOCK_OV_ZONE_W) {
        LockUnlock();
    } else {
        /* 没进绿区就松手 = 空放：不炸，但要重来 */
        lockOvVal = 0.0f;
        PlaySfx(SFX_GLASS, 0.35f);
    }
    uiDirty = 1;
}

/* ---- 锯锁：卡锯惩罚 ---- */
static void SawStall(void) {
    lockSawStall    = 0.0f;
    lockSawProgress -= 0.06f;
    if (lockSawProgress < 0.0f) lockSawProgress = 0.0f;
    MakeActionNoise(posX,posY,18.0f,NOISE_LOCK);      /* 锯卡住 = 一声刺耳巨响 */
    PlaySfx(SFX_GLASS, 0.7f);
    uiDirty = 1;
}

int LockUsesHold(void) {
    return lockActive && (lockType==LOCK_TYPE_OVERLOAD || lockType==LOCK_TYPE_SAW);
}
void LockHoldCancel(void) {
    lockMouseDown=0;
    lockSawArm=0;
    uiDirty=1;
}

void LockHoldBegin(void) {
    if (!LockKeepLive()) return;
    lockMouseDown = 1;
    lockSawArm    = 1;
    lockSawLastX  = (float)g_mousePos.x;
    uiDirty = 1;
}

void LockHoldEnd(void) {
    if (!LockKeepLive()) return;
    lockMouseDown = 0;
    lockSawArm    = 0;
    if (lockType == LOCK_TYPE_OVERLOAD) OverloadRelease();
    uiDirty = 1;
}

void LockTick(float dt) {
    if (!LockKeepLive()) return;
    if (dt < 0.0f) dt = 0.0f;
    if (dt > 0.10f) dt = 0.10f;          /* 掉帧时不要把充能一次性推过头 */

    if (lockOvFlash > 0.0f) {
        lockOvFlash -= dt;
        if (lockOvFlash < 0.0f) lockOvFlash = 0.0f;
        uiDirty = 1;
    }

    if (lockType == LOCK_TYPE_OVERLOAD) {
        /* 充能**越往后越快**：玩家必须提前预判松手，而不是匀速等 */
        if (lockMouseDown) {
            lockOvVal += dt * (0.30f + 0.55f * lockOvVal);
            if (lockOvVal >= LOCK_OV_RED) OverloadBlow();
            uiDirty = 1;
        }
        return;
    }

    if (lockType == LOCK_TYPE_SAW) {

        /* 节拍标记来回摆 —— 玩家要「跟着节拍的方向」拖鼠标 */
        float ph = gameTime * (2.0f * 3.14159265f * LOCK_SAW_BEAT_HZ);
        lockSawBeat = 0.5f + 0.5f * sinf(ph);
        int beatDir = (cosf(ph) >= 0.0f) ? 1 : -1;

        if (lockMouseDown && lockSawArm) {
            float dx = (float)g_mousePos.x - lockSawLastX;
            float adx = dx < 0.0f ? -dx : dx;
            int   dir = (dx > 0.5f) ? 1 : (dx < -0.5f ? -1 : 0);

            /* 阈值 = 一帧拖动 LUIS(55)。约 3300 px/秒 ——
               正常来回拖到不了，猛甩一下就会卡住。 */
            if (adx > (float)LUIS(55)) {
                /* 一下拖太远 = 锯子卡住 */
                SawStall();
            } else if (dir == beatDir && dir != 0) {
                lockSawProgress += adx * LOCK_SAW_GAIN;
                lockSawStall = 0.0f;
            } else if (dir != 0) {
                /* 逆着节拍锯：进度倒退一点，不惩罚也不给 */
                lockSawProgress -= adx * LOCK_SAW_LOSS;
                lockSawStall += dt;
                if (lockSawStall > LOCK_SAW_STALL) SawStall();
            }
            if (lockSawProgress < 0.0f) lockSawProgress = 0.0f;
            if (lockSawProgress >= 1.0f) {
                lockSawProgress = 1.0f;
                LockUnlock();
            }
            uiDirty = 1;
        }
        lockSawLastX = (float)g_mousePos.x;
        return;
    }
}

void LockClick(int mx, int my) {
    if (!LockKeepLive()) return;
    int a = -1;
    int hit = LockHitTest(mx, my, &a);
    if (hit == LOCK_HIT_BACK) { CloseLockOverlay(); return; }
    if (a < 0 && hit != LOCK_HIT_BACK) return;

    if (lockType == LOCK_TYPE_DIAL) {
        if (hit == LOCK_HIT_UP) LockTurnDial(a, +1);
        else if (hit == LOCK_HIT_DOWN) LockTurnDial(a, -1);
        else if (hit == LOCK_HIT_DIAL) LockTurnDial(a, +1);   /* 点数字格 = 快转一格 */
    } else if (lockType == LOCK_TYPE_WIRE) {
        if (hit == LOCK_HIT_NODE_L) LockWireClickNode(a, 0);
        else if (hit == LOCK_HIT_NODE_R) LockWireClickNode(a, 1);
    } else if (lockType == LOCK_TYPE_EQ) {
        if (hit == LOCK_HIT_BAR_UP) LockEqAdjust(a, +1);
        else if (hit == LOCK_HIT_BAR_DOWN) LockEqAdjust(a, -1);
    } else if (lockType == LOCK_TYPE_TUNE) {
        if(a>=0 && a<LOCK_TUNE_KNOBS)tunerFocus=a;
        if (hit == LOCK_HIT_KNOB_INC) LockTuneAdjust(a, +1);
        else if (hit == LOCK_HIT_KNOB_DEC) LockTuneAdjust(a, -1);
    } else if (lockType == LOCK_TYPE_OVERLOAD || lockType == LOCK_TYPE_SAW) {
        if (hit == LOCK_HIT_HANDLE) LockHoldBegin();
    }
}

static int LockIn(LockBox b, int x, int y) {
    return x >= b.x0 && x < b.x1 && y >= b.y0 && y < b.y1;
}

static LockBox LockPanelBox(void) {
    /* 调波器的三个完整控件（- / 旋钮 / +）需要比旧版 540 基准更宽。
       其它锁型保留原尺寸，避免无关布局随调波器一起变形。 */
    /* v3.0：**面板加宽** ——
       原来 540 装不下 "EVERY DIAL MUST CLICK" 这类说明，
       文字中心对齐在 winW/2，两侧直接溢出到面板外面。
       540 → 660（调波器 680 → 760）。 */
    int pw = (lockType == LOCK_TYPE_TUNE) ? LUIS(760) : LUIS(660);
    /* 调波器要放下示波器 + 三个旋钮，面板比别的锁高一点 */
    int ph = (lockType == LOCK_TYPE_TUNE) ? LUIS(540) : LUIS(440);

    /* ===== v3.0：**这里原来会把程序卡死** =====
       上一版是「先夹上限、再抬下限」：
           if (pw > winW - LUIS(40)) pw = winW - LUIS(40);   // 窗口小时压到很小
           if (pw < LUIS(360))       pw = LUIS(360);         // ← 又抬回去
       窗口窄的时候两条互相打架，最终 pw 恒等于 LUIS(360)，
   **比窗口还宽**。于是 p.x0 变成负数、p.x1 远超 winW，
       面板里每一次 BlendRectWin 都被夹取成「覆盖整个屏幕」——
       一次调用就是 800x600 = 48 万次像素混合。
       我的脏污层有 130 多次调用，一帧就是 6000 万次像素操作，
       界面直接卡死、系统报「未响应」。

       正确做法：**上限永远优先**，下限不得超过上限。 */
    {
        int maxW = winW - LUIS(40), maxH = winH - LUIS(40);
        if (maxW < 60) maxW = winW;          /* 极窄窗口就别留边了 */
        if (maxH < 60) maxH = winH;
        if (pw > maxW) pw = maxW;
        if (ph > maxH) ph = maxH;
        /* 下限只在「上限允许」的前提下抬起来 */
        {
            int minW = LUIS(360), minH = LUIS(320);
            if (minW < pw) minW = pw;        /* 不强行放大 */
            else if (minW > maxW) minW = maxW;
            if (minH < ph) minH = ph;
            else if (minH > maxH) minH = maxH;
            pw = minW; ph = minH;
        }
        if (pw < 8) pw = 8;
        if (ph < 8) ph = 8;
    }
    LockBox p;
    p.x0 = (winW - pw) / 2;
    p.y0 = (winH - ph) / 2;
    p.x1 = p.x0 + pw;
    p.y1 = p.y0 + ph;
    return p;
}

/* 第 d 个拨盘的三块：上箭头 / 数字格 / 下箭头 */
static void LockDialBox(int d, LockBox* up, LockBox* digit, LockBox* down) {
    LockBox p = LockPanelBox();
    int box = LUIS(96), gap = LUIS(34);
    int total = LOCK_DIALS * box + (LOCK_DIALS - 1) * gap;
    int bx = p.x0 + (p.x1 - p.x0 - total) / 2 + d * (box + gap);
    int by = p.y0 + LUIS(122);
    up->x0 = bx; up->y0 = by - LUIS(38); up->x1 = bx + box; up->y1 = by - LUIS(10);
    digit->x0 = bx; digit->y0 = by; digit->x1 = bx + box; digit->y1 = by + box;
    down->x0 = bx; down->y0 = by + box + LUIS(10); down->x1 = bx + box; down->y1 = by + box + LUIS(38);
}

/* 接线锁：左右两列端子。side 0 = 左，1 = 右 */
static void LockWireNodeBox(int side, int idx, LockBox* b) {
    LockBox p = LockPanelBox();
    int size = LUIS(44);
    int x = (side == 0) ? (p.x0 + LUIS(110)) : (p.x1 - LUIS(110) - size);
    int y = p.y0 + LUIS(132) + idx * LUIS(70);
    b->x0 = x; b->y0 = y; b->x1 = x + size; b->y1 = y + size;
}

/* 均衡器：第 band 根推子的柱体 / 上箭头 / 下箭头 */
static void LockEqBarBox(int band, LockBox* bar) {
    LockBox p = LockPanelBox();
    int bw = LUIS(64), bh = LUIS(170), gap = LUIS(46);
    int total = LOCK_EQ_BANDS * bw + (LOCK_EQ_BANDS - 1) * gap;
    int x0 = p.x0 + (p.x1 - p.x0 - total) / 2 + band * (bw + gap);
    int y1 = p.y0 + LUIS(295);
    bar->x0 = x0; bar->y0 = y1 - bh; bar->x1 = x0 + bw; bar->y1 = y1;
}

static void LockEqArrowBox(int band, int isUp, LockBox* b) {
    LockBox bar;
    LockEqBarBox(band, &bar);
    b->x0 = bar.x0;
    b->x1 = bar.x1;
    if (isUp) { b->y1 = bar.y0 - LUIS(8); b->y0 = b->y1 - LUIS(30); }
    else      { b->y0 = bar.y1 + LUIS(8); b->y1 = b->y0 + LUIS(30); }
}

/* 调波器：示波器区域 + 三个旋钮（每个旋钮左右各一个 - / + 按钮） */
static void LockTuneScopeBox(LockBox* s) {
    LockBox p = LockPanelBox();
    s->x0 = p.x0 + LUIS(90);
    s->y0 = p.y0 + LUIS(82);
    s->x1 = p.x1 - LUIS(90);
    s->y1 = p.y0 + LUIS(282);
}

static void LockTuneBoxes(int i, LockBox* dec, LockBox* knob, LockBox* inc) {
    LockBox p = LockPanelBox();
    int ks = LUIS(76), bs = LUIS(36);
    int buttonGap = LUIS(8), controlGap = LUIS(24);
    int controlW = bs + buttonGap + ks + buttonGap + bs;
    int total = LOCK_TUNE_KNOBS * controlW + (LOCK_TUNE_KNOBS - 1) * controlGap;
    int x0 = p.x0 + (p.x1 - p.x0 - total) / 2 + i * (controlW + controlGap);
    int ky = p.y0 + LUIS(312);
    dec->x0 = x0;
    dec->y0 = ky + (ks - bs) / 2;
    dec->x1 = dec->x0 + bs;
    dec->y1 = dec->y0 + bs;

    knob->x0 = dec->x1 + buttonGap;
    knob->y0 = ky;
    knob->x1 = knob->x0 + ks;
    knob->y1 = knob->y0 + ks;

    inc->x0 = knob->x1 + buttonGap;
    inc->y0 = dec->y0;
    inc->x1 = inc->x0 + bs;
    inc->y1 = inc->y0 + bs;
}

/* 调波器的高反差数值读数，放在旋钮内部，避免再抢占旋钮行下面的标签空间。 */
static void LockTuneReadout(LockBox knob, int value, int onTarget) {
    char buf[16];
    sprintf(buf, "%d/7", value);
    int pad = LUIS(5);
    int rw = TextWidthWin(buf) + pad * 2;
    int rh = TextHeightWin() + LUIS(4);
    int x0 = (knob.x0 + knob.x1 - rw) / 2;
    int y0 = knob.y1 - rh - LUIS(5);
    BlendRectWin(x0, y0, x0 + rw, y0 + rh, onTarget?0x0038FAFFu:0x00141920u, 0.96f);
    FrameRectWin(x0, y0, x0 + rw, y0 + rh,
                 onTarget ? 0x0038FAFFu : 0x00546167u, 0.95f, LUIS(1));
    DrawTextCenterWin((knob.x0 + knob.x1) / 2, y0 + LUIS(2), buf,
                      onTarget ? 0x0005252Au : 0x00ACA598u);
}

/* 底部只有一个 BACK 按钮：谜题一解开就自动开锁，不需要 TRY */
static LockBox LockBackBox(void) {
    LockBox p = LockPanelBox();
    int bw = LUIS(200), bh = LUIS(48);
    int x0 = p.x0 + (p.x1 - p.x0 - bw) / 2;
    int y0 = p.y1 - LUIS(95);
    LockBox b = { x0, y0, x0 + bw, y0 + bh };
    return b;
}

static int LockHitTest(int mx, int my, int* a) {
    if (a) *a = -1;
    if (LockIn(LockBackBox(), mx, my)) return LOCK_HIT_BACK;

    if (lockType == LOCK_TYPE_DIAL) {
        for (int d = 0; d < LOCK_DIALS; d++) {
            LockBox up, dg, dn;
            LockDialBox(d, &up, &dg, &dn);
            if (LockIn(dg, mx, my)) { if (a) *a = d; return LOCK_HIT_DIAL; }
            if (LockIn(up, mx, my)) { if (a) *a = d; return LOCK_HIT_UP; }
            if (LockIn(dn, mx, my)) { if (a) *a = d; return LOCK_HIT_DOWN; }
        }
    } else if (lockType == LOCK_TYPE_WIRE) {
        for (int i = 0; i < LOCK_WIRES; i++) {
            LockBox b;
            LockWireNodeBox(0, i, &b);
            if (LockIn(b, mx, my)) { if (a) *a = i; return LOCK_HIT_NODE_L; }
            LockWireNodeBox(1, i, &b);
            if (LockIn(b, mx, my)) { if (a) *a = i; return LOCK_HIT_NODE_R; }
        }
    } else if (lockType == LOCK_TYPE_EQ) {
        for (int band = 0; band < LOCK_EQ_BANDS; band++) {
            LockBox up, dn;
            LockEqArrowBox(band, 1, &up);
            LockEqArrowBox(band, 0, &dn);
            if (LockIn(up, mx, my)) { if (a) *a = band; return LOCK_HIT_BAR_UP; }
            if (LockIn(dn, mx, my)) { if (a) *a = band; return LOCK_HIT_BAR_DOWN; }
        }
    } else if (lockType == LOCK_TYPE_TUNE) {
        for (int k = 0; k < LOCK_TUNE_KNOBS; k++) {
            LockBox dec, kn, inc;
            LockTuneBoxes(k, &dec, &kn, &inc);
            if (LockIn(dec, mx, my)) { if (a) *a = k; return LOCK_HIT_KNOB_DEC; }
            if (LockIn(inc, mx, my)) { if (a) *a = k; return LOCK_HIT_KNOB_INC; }
        }
    } else if (lockType == LOCK_TYPE_OVERLOAD || lockType == LOCK_TYPE_SAW) {
        /* 两种新锁都只有一个「按住」区域，几何和绘制共用 LockHandleBarBox() */
        LockBox bar = LockHandleBarBox();
        if (LockIn(bar, mx, my)) { if (a) *a = 0; return LOCK_HIT_HANDLE; }
    }
    return LOCK_HIT_NONE;
}

/* 一个带悬停反馈的按钮 */
#include "field_hardware.h"
#include "domain/ui/lock_instrument.inc"

static void LockDrawButton(LockBox b, const char* label, int hot, unsigned int accent) {
    BlendRectWin(b.x0, b.y0, b.x1, b.y1, hot ? 0x00323A42u : 0x001A2026u, 0.98f);
    FrameRectWin(b.x0, b.y0, b.x1, b.y1, hot ? accent : 0x004A525Au, 0.95f, hot ? 2 : 1);
    FieldLip(b.x0+1,b.y0+1,b.x1-1,b.y1-1,LUIS(2),hot);
    DrawTextCenterWin((b.x0 + b.x1) / 2, (b.y0 + b.y1) / 2 - TextHeightWin() / 2,
                      label, hot ? 0x00FFE080u : 0x00C8D0D8u);
}

/* 开锁覆盖层（v1.8.0）：游戏**不暂停** —— 只是挡住移动与搜索，怪照常过来。
   所以先把整屏压暗，让面板从场景里浮出来，而不是在花花绿绿的背景上叠半透明块。 */
static void LockDrawDialBody(int hit, int ha) {
    for (int d = 0; d < LOCK_DIALS; d++) {
        LockBox up, dg, dn;
        LockDialBox(d, &up, &dg, &dn);
        int sel = (d == lockCursor);
        int hotUp = (hit == LOCK_HIT_UP && ha == d);
        int hotDn = (hit == LOCK_HIT_DOWN && ha == d);
        int hotDg = (hit == LOCK_HIT_DIAL && ha == d);

        LockDrawButton(up, "^", hotUp, 0x00E0C060u);
        LockDrawButton(dn, "v", hotDn, 0x00E0C060u);

        int seated=LockDialSolved(d);
        unsigned int fill=seated?0x083c46u:sel?0x202832u:0x13181du;
        unsigned int edge=sel?0xe0c060u:hotDg?0x988a50u:0x4a525au;
        BlendRectWin(dg.x0,dg.y0,dg.x1,dg.y1,fill,.98f);
        LockDrumTeeth(dg);
        FrameRectWin(dg.x0,dg.y0,dg.x1,dg.y1,edge,.98f,sel?LUIS(2):1);
        if(seated){
            int t=LUIS(3),cx=(dg.x0+dg.x1)/2;
            FrameRectWin(dg.x0+t,dg.y0+t,dg.x1-t,dg.y1-t,0x38faff,1,t);
            /* A lit, seated latch below the digit remains readable without colour. */
            int y=dg.y1-3*t;
            BlendRectWin(cx-4*t,y,cx+4*t,y+t,0xe6ffff,1);
            BlendRectWin(cx-t,y-t,cx+t,y,0x38faff,1);
        }
        char dbuf[8];
        sprintf(dbuf, "%d", lockDigits[d] % LOCK_DIGITS);
        int ss=1;
        while(ss<2&&(FONT_H*(ss+1)*winH/renderH)<=dg.y1-dg.y0-2*LUIS(6)
              &&(TextSmallLiteralWidth(dbuf)*(ss+1)*winW/renderW)<=dg.x1-dg.x0-2*LUIS(5))++ss;
        int dw=TextSmallLiteralWidth(dbuf)*ss*winW/renderW,dh=FONT_H*ss*winH/renderH;
        UiDrawLiteralAtScale((dg.x0+dg.x1-dw)/2,(dg.y0+dg.y1-dh)/2,dbuf,
                             seated?0xe6ffffu:sel?0xffe080u:0xd0d8e0u,ss);
    }

    /* 解谜提示：声音是主反馈，亮青框和白色刻线是视觉兜底。
       拆成两行短句，避免在 800×600 下撑出 540px 面板。 */
    LockBox p = LockPanelBox();
    DrawTextCenterWin(winW / 2, p.y0 + LUIS(274), Tr("CYAN FRAME = RIGHT DIGIT","青色边框 = 数字正确"), 0x00B0B8C0u);
    DrawTextCenterWin(winW / 2, p.y0 + LUIS(302), Tr("THUD = WRONG","闷响表示数字不对"), 0x00889098u);
}

/* 端子颜色：0 红 / 1 绿 / 2 蓝 */
static unsigned int LockTermColor(int c) {
    if (c == 0) return 0x00E05050u;
    if (c == 1) return 0x0050D060u;
    if (c == 2) return 0x005090E0u;
    return 0x00909090u;
}

/* 粗线（Bresenham），用于接线锁的导线 */
static void LockDrawLine(int x0, int y0, int x1, int y1, unsigned int c) {
    int dx = x1 - x0, dy = y1 - y0;
    int adx = (dx < 0) ? -dx : dx, ady = (dy < 0) ? -dy : dy;
    int sx = (dx < 0) ? -1 : 1, sy = (dy < 0) ? -1 : 1;
    int err = adx - ady;
    for (int guard = 0; guard < 4000; guard++) {
        BlendRectWin(x0, y0, x0 + LUIS(3), y0 + LUIS(3), c, 0.95f);
        if (x0 == x1 && y0 == y1) break;
        int e2 = err * 2;
        if (e2 > -ady) { err -= ady; x0 += sx; }
        if (e2 < adx) { err += adx; y0 += sy; }
    }
}

static void LockDrawWireBody(int hit, int ha) {
    LockBox p = LockPanelBox();

    /* 先画已经接好的线，压在端子下面 */
    for (int i = 0; i < LOCK_WIRES; i++) {
        if (lockWireLink[i] < 0) continue;
        LockBox lb, rb;
        LockWireNodeBox(0, i, &lb);
        LockWireNodeBox(1, lockWireLink[i], &rb);
        LockDrawLine((lb.x0 + lb.x1) / 2, (lb.y0 + lb.y1) / 2,
                     (rb.x0 + rb.x1) / 2, (rb.y0 + rb.y1) / 2,
                     LockTermColor(LockWireColor(i)));
    }

    for (int i = 0; i < LOCK_WIRES; i++) {
        LockBox b;
        LockWireNodeBox(0, i, &b);
        BlendRectWin(b.x0, b.y0, b.x1, b.y1, LockTermColor(LockWireColor(i)), 0.95f);
        int selHere = (lockWireSel == i);
        unsigned int edge = selHere ? 0x00FFE080u
                          : (hit == LOCK_HIT_NODE_L && ha == i) ? 0x00FFFFFFu : 0x00202020u;
        FrameRectWin(b.x0, b.y0, b.x1, b.y1, edge, 0.95f, selHere ? LUIS(3) : LUIS(2));

        LockJack(b,LockWireColor(i));
        LockWireNodeBox(1, i, &b);
        BlendRectWin(b.x0, b.y0, b.x1, b.y1, LockTermColor(LockWireRightColor(i)), 0.95f);
        FrameRectWin(b.x0, b.y0, b.x1, b.y1,
                     (hit == LOCK_HIT_NODE_R && ha == i) ? 0x00FFFFFFu : 0x00202020u,
                     0.95f, LUIS(2));
        LockJack(b,LockWireRightColor(i));
    }

    DrawTextCenterWin(winW / 2, p.y0 + LUIS(96),
                      (lockWireSel >= 0) ? Tr("PICK A MATCHING TERMINAL","选择同色的右端子") : Tr("PICK A LEFT TERMINAL","选择左端子"),
                      (lockWireSel >= 0) ? 0x00E0C060u : 0x00a1aba9u);
}

static void LockDrawEqBody(int hit, int ha) {
    for (int band = 0; band < LOCK_EQ_BANDS; band++) {
        LockBox bar, up, dn;
        LockEqBarBox(band, &bar);
        LockEqArrowBox(band, 1, &up);
        LockEqArrowBox(band, 0, &dn);

        int solved = (lockEqVal[band] == LockEqTarget(band));
        LockDrawButton(up, "^", hit == LOCK_HIT_BAR_UP && ha == band, 0x00E0C060u);
        LockDrawButton(dn, "v", hit == LOCK_HIT_BAR_DOWN && ha == band, 0x00E0C060u);

        /* 槽 */
        BlendRectWin(bar.x0, bar.y0, bar.x1, bar.y1, 0x0013181Du, 0.98f);
        FrameRectWin(bar.x0, bar.y0, bar.x1, bar.y1, 0x004A525Au, 0.9f, 1);

        /* 当前高度 */
        int barH = bar.y1 - bar.y0;
        int hgt = barH * (lockEqVal[band] + 1) / LOCK_EQ_STEPS;
        BlendRectWin(bar.x0 + LUIS(4), bar.y1 - hgt, bar.x1 - LUIS(4), bar.y1 - LUIS(4),
                     solved ? 0x0038FAFFu : 0x00536370u, 0.95f);

        /* 目标高度：一条绿色标线 —— 这就是视觉线索 */
        int thgt = barH * (LockEqTarget(band) + 1) / LOCK_EQ_STEPS;
        /* Real fader shoe rides the live rail, keeping the target readable. */
        int mx=(bar.x0+bar.x1)/2,fy=bar.y1-hgt;
        if(fy<bar.y0+LUIS(5))fy=bar.y0+LUIS(5);
        BlendRectWin(mx-LUIS(11),fy-LUIS(4),mx+LUIS(11),fy+LUIS(4),0xa6a39a,.95f);
        FieldLip(mx-LUIS(11),fy-LUIS(4),mx+LUIS(11),fy+LUIS(4),LUIS(2),0);
        for(int j=1;j<LOCK_EQ_STEPS;j++) {int yy=bar.y1-barH*j/LOCK_EQ_STEPS;
            BlendRectWin(bar.x0+2,yy,bar.x0+LUIS(8),yy+1,0xd4cbb7,.81f);}
        int ty = bar.y1 - thgt;
        BlendRectWin(bar.x0 - LUIS(6), ty, bar.x1 + LUIS(6), ty + LUIS(3), 0x0040FF80u, 0.9f);
    }
}

/* 调波器：画一条正弦波。amp/freq/phase 都是 0..7 的整数档。 */
static void LockTuneWave(LockBox a, int amp, int freq, int phase, unsigned int color) {
    int w = a.x1 - a.x0;
    if (w <= 0) return;
    int midY = (a.y0 + a.y1) / 2;
    float cycles = 1.0f + (float)freq * 3.0f / 7.0f;              /* 1 ~ 4 个周期 */
    float ph = (float)phase * 6.2831853f / (float)LOCK_TUNE_STEPS;
    float ampScale = 0.18f + 0.82f * (float)amp / 7.0f;
    float maxAmp = (float)(a.y1 - a.y0) * 0.42f;
    int prevX = 0, prevY = 0;
    for (int i = 0; i <= w; i += 2) {
        float u = (float)i / (float)w;
        float s = sinf(6.2831853f * cycles * u + ph);
        int x = a.x0 + i;
        int y = midY - (int)(s * maxAmp * ampScale);
        if (i > 0) LockDrawLine(prevX, prevY, x, y, color);
        prevX = x;
        prevY = y;
    }
}

static void LockDrawTuneBody(int hit, int ha) {
    const char* knobNames[LOCK_TUNE_KNOBS] = {
        Tr("1.AMPLITUDE","1.振幅"),Tr("2.FREQUENCY","2.频率"),Tr("3.PHASE","3.相位")
    };
    LockBox scope;
    LockTuneScopeBox(&scope);

    /* 示波器：底 + 边框 + 中线和竖分隔 */
    BlendRectWin(scope.x0, scope.y0, scope.x1, scope.y1, 0x00060C0Au, 0.96f);
    FrameRectWin(scope.x0, scope.y0, scope.x1, scope.y1, 0x00384A44u, 0.9f, LUIS(2));
    int midY = (scope.y0 + scope.y1) / 2;
    int glass=LUIS(5),depth=scope.y1-scope.y0;
    for(int stripe=0;stripe<6;stripe++){
        int a=scope.y0+glass+(depth-2*glass)*stripe/12;
        int b=scope.y0+glass+(depth-2*glass)*(stripe+1)/12;
        BlendRectWin(scope.x0+glass,a,scope.x1-glass,b,0x669486,.14f-.021f*stripe);
    }
    for(int i=1;i<8;i++)if(i!=4){
        int y=scope.y0+depth*i/8;
        BlendRectWin(scope.x0+glass,y,scope.x1-glass,y+1,0x568876,.34f);
    }
    for(int j=1;j<32;j++){
        int x=scope.x0+(scope.x1-scope.x0)*j/32,d=LUIS(j%4?3:7);
        BlendRectWin(x,midY-d,x+LUIS(1),midY+d,0x547663,.68f);
    }
    BlendRectWin(scope.x0 + LUIS(4), midY, scope.x1 - LUIS(4), midY + 1, 0x001A2624u, 0.9f);
    for (int q = 1; q <= 3; q++) {
        int gx = scope.x0 + (scope.x1 - scope.x0) * q / 4;
        BlendRectWin(gx, scope.y0 + LUIS(4), gx + 1, scope.y1 - LUIS(4), 0x001A2624u, 0.9f);
    }

    /* 目标波形（暗）+ 玩家波形（亮）：重合即匹配 */
    FieldLip(scope.x0+1,scope.y0+1,scope.x1-1,scope.y1-1,LUIS(3),1);
    LockTuneWave(scope, LockTuneTarget(0), LockTuneTarget(1), LockTuneTarget(2), 0x004A5A62u);
    LockTuneWave(scope, lockTuneVal[0], lockTuneVal[1], lockTuneVal[2], 0x0060FFC0u);

    for (int k = 0; k < LOCK_TUNE_KNOBS; k++) {
        LockBox dec, kn, inc;
        LockTuneBoxes(k, &dec, &kn, &inc);
        int onTarget = (lockTuneVal[k] == LockTuneTarget(k));

        LockDrawButton(dec, "-", hit == LOCK_HIT_KNOB_DEC && ha == k, 0x00E0C060u);
        LockDrawButton(inc, "+", hit == LOCK_HIT_KNOB_INC && ha == k, 0x00E0C060u);

        BlendRectWin(kn.x0, kn.y0, kn.x1, kn.y1, 0x001A2026u, 0.98f);
        FrameRectWin(kn.x0, kn.y0, kn.x1, kn.y1,
                     onTarget ? 0x0038FAFFu : 0x005A6268u, 0.95f, onTarget ? LUIS(2) : 1);

        /* 指针：0 档朝上，顺时针一圈 */
        /* Reserve the numeric readout below the dial at every angle. */
        LockBox dial=kn;
        int space=kn.y1-kn.y0-TextHeightWin()-LUIS(10);
        if(space>=LUIS(20) && space<kn.x1-kn.x0){
            dial.x0=(kn.x0+kn.x1-space)/2;dial.x1=dial.x0+space;
            dial.y1=dial.y0+space;
        }
        LockDialFace(dial,onTarget);
        float ang = (float)lockTuneVal[k] * 6.2831853f / (float)LOCK_TUNE_STEPS - 1.5707963f;
        int cx = (dial.x0 + dial.x1) / 2, cy = (dial.y0 + dial.y1) / 2;
        int r = (dial.x1 - dial.x0) / 2 - LUIS(5);
        LockDrawLine(cx, cy, cx + (int)(cosf(ang) * r), cy + (int)(sinf(ang) * r),
                     onTarget ? 0x0038FAFFu : 0x00E0C060u);

        if(k==tunerFocus)FrameRectWin(kn.x0-1,kn.y0-1,kn.x1+1,kn.y1+1,0xcba160,1,2);
        if(onTarget){ /* closed brass clasp and aligned white witness marks */
            int mid=(kn.x0+kn.x1)/2,yy=kn.y0+LUIS(3);
            BlendRectWin(mid-LUIS(8),yy,mid+LUIS(8),yy+LUIS(5),0xba904d,1);
            BlendRectWin(mid-1,yy-2,mid+1,yy+LUIS(7),0xfcf6db,1);
        }
        LockTuneReadout(kn, lockTuneVal[k], onTarget);

        UiFitSettingLine((RECT){dec.x0+3,kn.y1+LUIS(6),inc.x1-3,kn.y1+LUIS(6)+TextHeightWin()},
                         knobNames[k],onTarget?0x00BCFFFFu:0x00A8B0B8u,0);
    }
}

/* 开锁覆盖层总入口：四种锁型共用同一块面板与底栏 */

/* ==================================================================
 * 2026-11-05：过载 / 锯锁的绘制
 * 铁律：只画「玩家需要读的信息」，不加装饰性噪点。
 * 三种状态各有明确语义色（AD-19）：
 *   绿 = 命中区    黄 = 当前位置    红 = 失败线
 * ================================================================ */

/* ==================================================================
 * 2026-11-05：**锁盘文案一律不许出界**
 * ------------------------------------------------------------------
 * 用户截图：「SAW BACK AND FORTH WITH THE BEAT」左右都顶到面板外面。
 * 根因是标题用 DrawTextCenterWin(winW/2, ...) 居中到**窗口**，
 * 而面板只有 LUIS(660) 宽 —— 文字一长就必然溢出。
 *
 * 这里统一收口：先量面板内宽，超了就截断加 ".."。
 * 以后再加锁型也不会重犯（铁律十四：文案要读得出来）。
 * ================================================================ */
static void LockHintFit(int y, const char* s, unsigned int col) {
    LockBox p = LockPanelBox();
    int maxW = (p.x1 - p.x0) - LUIS(56);
    if (maxW < LUIS(120)) maxW = LUIS(120);
    if (!s) return;
    /* Fit localized glyphs, never truncate in the middle of a UTF-8 character. */
    RECT line={winW/2-maxW/2,y,winW/2+maxW/2,y+TextHeightWin()*winH/(renderH?renderH:1)+2};
    if(TextSmallLiteralWidth(s)*winW/(renderW?renderW:1)>maxW) {
        char shortText[160];snprintf(shortText,sizeof shortText,"%s",s);
        UiTrimSmallText(shortText,maxW*renderW/(winW?winW:1));
        UiFitSettingLine(line,shortText,col,0);
    } else UiFitSettingLine(line,s,col,0);
}

static void LockDrawOverloadBody(int hit, int ha) {
    LockBox p   = LockPanelBox();
    LockBox bar = LockHandleBarBox();
    (void)ha;
    int hot = (hit == LOCK_HIT_HANDLE);
    int bh  = bar.y1 - bar.y0;

    /* 底槽 */
    BlendRectWin(bar.x0, bar.y0, bar.x1, bar.y1, 0x00141A20u, 0.98f);

    /* 绿区（目标） */
    {
        int zx0 = bar.x0 + (int)((lockOvTarget - LOCK_OV_ZONE_W) * (float)(bar.x1 - bar.x0));
        int zx1 = bar.x0 + (int)((lockOvTarget + LOCK_OV_ZONE_W) * (float)(bar.x1 - bar.x0));
        if (zx0 < bar.x0) zx0 = bar.x0;
        if (zx1 > bar.x1) zx1 = bar.x1;
        BlendRectWin(zx0, bar.y0 + 2, zx1, bar.y1 - 2, 0x00207040u, 0.92f);
        FrameRectWin(zx0, bar.y0 + 2, zx1, bar.y1 - 2, 0x0060E080u, 0.90f, 1);
    }

    /* 已充能的部分：从左边填到当前位置 */
    {
        int fx = bar.x0 + (int)(lockOvVal * (float)(bar.x1 - bar.x0));
        if (fx > bar.x1) fx = bar.x1;
        unsigned int fill = (lockOvFlash > 0.0f) ? 0x00A03028u : 0x00A08040u;
        BlendRectWin(bar.x0, bar.y0 + 4, fx, bar.y1 - 4, fill, 0.95f);
    }

    /* 红线（=1.0，就在右端）—— 只画一条细竖线，它本身就是「不许超过」 */
    BlendRectWin(bar.x1 - LUIS(3), bar.y0 - LUIS(4),
                 bar.x1, bar.y1 + LUIS(4), 0x00C03030u, 0.95f);

    /* 当前位置游标 */
    {
        int cx = bar.x0 + (int)(lockOvVal * (float)(bar.x1 - bar.x0));
        if (cx > bar.x1) cx = bar.x1;
        BlendRectWin(cx - LUIS(3), bar.y0 - LUIS(6),
                     cx + LUIS(3), bar.y1 + LUIS(6), 0x00FFE070u, 0.98f);
    }

    FrameRectWin(bar.x0, bar.y0, bar.x1, bar.y1,
                 hot ? 0x00FFE080u : 0x004A525A, 0.95f, hot ? 2 : 1);

    /* 读数：百分比 + 状态 —— 文案必须反映真实值（AD-14） */
    {
        char buf[64];
        sprintf(buf, "%d%%", (int)(lockOvVal * 100.0f));
        DrawTextCenterWin(winW / 2, bar.y0 - TextHeightWin() - LUIS(10), buf,
                          lockOvFlash > 0.0f ? 0x00FF6050u : 0x00D8E0E8u);
    }
    LockPhysicalScale(bar,0);
    LockHintFit(bar.y1 + LUIS(14),
                lockMouseDown ? Tr("RELEASE INSIDE THE GREEN","进入绿区时松开") : Tr("HOLD THE BAR TO CHARGE","按住充能"),
                lockMouseDown ? 0x00FFE070u : 0x0090A0A8u);
    (void)p; (void)bh;
}

static void LockDrawSawBody(int hit, int ha) {
    LockBox bar = LockHandleBarBox();
    (void)ha;
    int hot = (hit == LOCK_HIT_HANDLE);

    /* 底槽 */
    BlendRectWin(bar.x0, bar.y0, bar.x1, bar.y1, 0x00141A20u, 0.98f);

    /* 进度 */
    {
        int fx = bar.x0 + (int)(lockSawProgress * (float)(bar.x1 - bar.x0));
        BlendRectWin(bar.x0, bar.y0 + 4, fx, bar.y1 - 4, 0x0050A0C0u, 0.95f);
    }

    /* 节拍标记：一条竖线在槽里来回摆 —— 玩家要跟着它的方向拖 */
    {
        int bx = bar.x0 + (int)(lockSawBeat * (float)(bar.x1 - bar.x0));
        BlendRectWin(bx - LUIS(2), bar.y0 - LUIS(8),
                     bx + LUIS(2), bar.y1 + LUIS(8), 0x00E8C040u, 0.98f);
    }

    FrameRectWin(bar.x0, bar.y0, bar.x1, bar.y1,
                 hot ? 0x00FFE080u : 0x004A525A, 0.95f, hot ? 2 : 1);

    {
        char buf[64];
        sprintf(buf, "%d%%", (int)(lockSawProgress * 100.0f));
        DrawTextCenterWin(winW / 2, bar.y0 - TextHeightWin() - LUIS(10), buf, 0x00D8E0E8u);
    }
    LockPhysicalScale(bar,1);
    LockHintFit(bar.y1 + LUIS(14),
                lockMouseDown ? Tr("TOO FAST WILL STALL IT","过快会卡住") : Tr("HOLD AND FOLLOW THE BEAT","按住并跟随节拍"),
                lockMouseDown ? 0x00FFE070u : 0x0090A0A8u);
}

void DrawLockOverlay(void) {
    if (!lockActive || !LockTargetMatches()) return;   /* v3.0：没开锁盘就什么都不画 */
    /* v3.0：**面板尺寸兜底** ——
       用户反馈开锁后程序崩溃。锁盘的坐标全部走 LUIS()（按 winH 缩放），
       窗口很小时 LOCK_TYPE_TUNE 的 LUIS(680) 可能算出倒挂的矩形
       （x1 < x0 / y1 < y0），后续所有绘制都在反的矩形里循环。
       这里先保证面板至少有 4 个逻辑像素宽高，且不倒挂。 */
    if (winW < 32 || winH < 32) return;
    LockBox p = LockPanelBox();
    int mx = g_mousePos.x, my = g_mousePos.y;
    int ha = -1;
    int hit = LockHitTest(mx, my, &ha);

    BlendRectWin(0, 0, winW, winH, 0x00000000u, 0.55f);

    /* Pressed and folded sheet. One bounded fill per pixel, no texture
       allocation or per-pixel noise while a puzzle is running. */
    const int w=p.x1-p.x0,h=p.y1-p.y0;
    if(w<4 || h<4)return;
    const int field=UiFieldCombine();
    const unsigned enamel=field?UiFieldEdge():0x805734;
    for(int strip=0;strip<16;strip++){
        int v=17+(15-strip)*(15-strip)/14;
        unsigned color=(unsigned)((v<<16)|((v+4)<<8)|(v+4));
        color+=((enamel&0xf8f8f8u)>>3);
        BlendRectWin(p.x0,p.y0+strip*h/16,p.x1,p.y0+(strip+1)*h/16,color,.98f);
    }
    if(w>LUIS(300) && h>LUIS(160)){
        int rim=LUIS(14),y=p.y0+LUIS(34),span=w/6;
        for(int side=0;side<2;side++){
            int a=side?p.x1-rim-span:p.x0+rim;
            for(int notch=0;notch<4;notch++){
                int yy=y+(notch-2)*LUIS(6);
                BlendRectWin(a,yy,a+span,yy+LUIS(2),0x070909,.88f);
                BlendRectWin(a,yy+LUIS(2),a+span,yy+LUIS(2)+1,0xa29679,.55f);
            }
        }
        BlendRectWin(p.x0+rim,p.y0+rim,p.x0+rim+span/2,p.y0+rim+LUIS(4),
                     field?UiFieldAccent():0xb8925b,.85f);
        int bevel=LUIS(5);
        int railBottom=p.y1-LUIS(38)-TextHeightWin()/2;
        if(railBottom>p.y0+rim)FieldLip(p.x0+rim,p.y0+rim,p.x1-rim,railBottom,bevel,1);
        BlendRectWin(p.x0+rim,p.y0+rim,p.x1-rim,p.y0+rim+bevel,0x040607,.51f);
    }
    FieldChassis(p.x0,p.y0,p.x1,p.y1,lockType);
    const char *heads[LOCK_TYPE_COUNT]={Tr("DIAL LOCK","数字拨盘"),Tr("WIRE PANEL","接线面板"),
        Tr("EQUALIZER","均衡面板"),Tr("TUNER","调波器"),Tr("OVERLOAD","过载锁"),Tr("SAW LOCK","锯锁")};
    DrawTextCenterWin(winW/2,p.y0+LUIS(24),heads[lockType],UiFieldAccent());

    if (lockType == LOCK_TYPE_DIAL) {
        LockHintFit(p.y0 + LUIS(52), Tr("TURN EACH DIAL UNTIL IT CLICKS","转动拨盘，听到轻响时停下"), 0x0090A0A8u);
        LockDrawDialBody(hit, ha);
    } else if (lockType == LOCK_TYPE_WIRE) {
        LockHintFit(p.y0 + LUIS(52), Tr("MATCH LEFT TERMINALS BY COLOR","按颜色连接两侧端子"), 0x0090A0A8u);
        LockDrawWireBody(hit, ha);
    } else if (lockType == LOCK_TYPE_EQ) {
        LockHintFit(p.y0 + LUIS(52), Tr("PUSH BARS TO THEIR GREEN LINES","将各推杆调到绿线"), 0x0090A0A8u);
        LockDrawEqBody(hit, ha);
    } else if (lockType == LOCK_TYPE_OVERLOAD) {
        LockHintFit(p.y0 + LUIS(52), Tr("LET GO INSIDE THE GREEN","进入绿区时松开"), 0x0090A0A8u);
        LockDrawOverloadBody(hit, ha);
    } else if (lockType == LOCK_TYPE_SAW) {
        LockHintFit(p.y0 + LUIS(52), Tr("SAW WITH THE BEAT","跟随节拍来回锯动"), 0x0090A0A8u);
        LockDrawSawBody(hit, ha);
    } else {
        LockHintFit(p.y0 + LUIS(52), Tr("A/D: SELECT   W/S OR WHEEL: TUNE","左右选盘 上下或滚轮调节"), 0x0090A0A8u);
        LockDrawTuneBody(hit, ha);
    }

    LockDrawButton(LockBackBox(), Tr("BACK","返回"), hit == LOCK_HIT_BACK, 0x00C05050u);

    DrawTextCenterWin(winW / 2,p.y1-LUIS(8)-TextHeightWin(),Tr("MOUSE TO OPERATE / ESC OR M TO EXIT","鼠标操作 / ESC 或 M 退出"),0x00a1aba9u);
}
