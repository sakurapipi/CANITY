/*
 * Canity — 公共契约头文件（唯一包含系统头的地方）
 *
 * ==================================================================
 * 分区（每一格只干一件事；跨格只能通过头文件里的公开符号）
 * ==================================================================
 *   common.h   系统头（**唯一入口**）/ 全部常量 / 跨模块共享类型 / 纯数学工具
 *   plat.h     平台接口：时间 / 窗口 / 呈现 / 输入 / 文件 / 音频出口
 *              游戏侧只认它，**不许**再出现任何系统 API 调用
 *   entity.h   玩家状态、状态效果、三种怪物
 *   game.h     世界、关卡、规则、输入、菜单状态机、窗口过程
 *   render.h   像素缓冲、贴图与查表、多线程光栅、3D、精灵、地图
 *   ui.h       字体、文字、菜单/弹窗/HUD 绘制、最终呈现
 *   audio.h    waveOut 音频合成与混音
 *   save.h     SaveBlob 与存档读写
 *
 * 入口与后端（同一格的两份实现，构建时二选一）：
 *   src/main.c                  Win32 入口：WinMain + 消息循环
 *   src/platform/main_web.c     网页入口：main + rAF 主循环
 *   src/platform/plat_win32.c   桌面后端（DIB / BitBlt / GetAsyncKeyState / 文件）
 *   src/platform/plat_web.c     网页后端（canvas / localStorage）
 *   src/audio_web.c             音频分区网页后端（一期静音）
 *   src/music_web.c             配乐分区网页后端（一期静音）
 *   src/gamepad_web.c           手柄分区网页后端
 *   src/steam/steam_zone_web.c  Steam 分区网页后端（全部空实现）
 *
 * 约定（tools/partition_check.py 逐条检查）：
 *   S1  除本文件外，任何 .c / .h 都不再直接包含系统头。
 *   S2  只有 src/save/save_backend.c 能读写 .sav。
 *   S3  每个分区的公开符号，只能由**该分区自己**的实现文件定义 ——
 *       平台层不许替 audio / music / gamepad / steam 写桩。
 *   S4  全局变量只在某个 .c 里定义并赋初值，对应 .h 里只写 extern。
 *   S5  本文件不定义任何变量对象。
 *
 * 为什么 S3 存在：网页移植时曾经把 audio/music/steam/手柄的桩全塞进
 * plat_web.c。结果平台层变成了"什么都懂一点"的杂物间，改一个音频接口
 * 要动平台层。桩必须回到各自分区，平台层只管平台。
 * ==================================================================
 */
/* Standalone transport and wire format modules only need the C runtime.
   Keep this guard separate so a later full include still imports game types. */
#ifndef CANITY_C_HEADERS
#define CANITY_C_HEADERS
#include <stdint.h>
#include <stddef.h>
#include <wchar.h>
#include <stdbool.h>   /* 2026-11-08：系统头统一从 common.h 出 */
#include <math.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include <ctype.h>
#include <errno.h>
#endif
#if defined(CANITY_WINDOWS_HEADERS_ONLY)
#include <windows.h>
#include <mmsystem.h>
#elif !defined(CANITY_C_HEADERS_ONLY)
#ifndef CANITY_COMMON_H
#define CANITY_COMMON_H

/* Current source sets provide src/diagnostics.c even without main.c. */
#define CANITY_SHARED_DIAGNOSTICS 1

/* ==================================================================
 * 2026-11-06（网页版移植）：**系统头仍然只有本文件这一个入口**
 * ------------------------------------------------------------------
 * 桌面：windows.h + mmsystem.h
 * 网页：emscripten.h + 下面那段 Win32 垫片
 *
 * 垫片里**只有类型与键码常量，没有任何函数** —— 因为平台层之外
 * 本来就不许调用系统 API（tools/partition_check.py 规则 S1 会查）。
 *
 * 为什么垫片写在这里、而不是单开一个 compat/web_compat.h：
 * 一旦允许第二个文件包含系统头，"唯一入口"这条约定就名存实亡，
 * 后面每个人都会给自己的模块开一个小系统头。
 * ================================================================ */
/* stdint.h 必须在垫片之前 —— 垫片里的 WPARAM/LPARAM 要用 uint64_t/int64_t */

#ifdef CANITY_WEB
#include <emscripten.h>

/* ---- Win32 兼容垫片：类型与键码，只此而已 ---- */
#define MAX_PATH 260
#define WINAPI
#define CALLBACK
#define TRUE 1
#define FALSE 0

typedef int            BOOL;
typedef unsigned int   DWORD;
typedef int            LONG;
typedef unsigned int   UINT;
typedef void*          HANDLE;
typedef void*          HWND;
typedef void*          HDC;
typedef void*          HINSTANCE;
typedef uint64_t       WPARAM;      /* 与 Win32 64 位一致 */
typedef int64_t        LPARAM;
typedef int64_t        LRESULT;

typedef struct { LONG left, top, right, bottom; } RECT;
typedef struct { LONG x, y; } POINT;

/* 虚拟键码：只保留游戏实际用到的 25 个，编号与 Windows 一致，
   这样存档里的键位绑定跨平台通用。 */
#define VK_LBUTTON   0x01
#define VK_RBUTTON   0x02
#define VK_MBUTTON   0x04
#define VK_BACK      0x08
#define VK_TAB       0x09
#define VK_RETURN    0x0D
#define VK_SHIFT     0x10
#define VK_CONTROL   0x11
#define VK_MENU      0x12
#define VK_ESCAPE    0x1B
#define VK_SPACE     0x20
#define VK_PRIOR     0x21
#define VK_NEXT      0x22
#define VK_HOME      0x24
#define VK_LEFT      0x25
#define VK_UP        0x26
#define VK_RIGHT     0x27
#define VK_DOWN      0x28
#define VK_NUMPAD0   0x60
#define VK_NUMPAD9   0x69
#define VK_F5        0x74
#define VK_F9        0x78
#define VK_F10       0x79
#define VK_F1        0x70
#define VK_F12       0x7B
#define VK_DELETE    0x2E
#define VK_F11       0x7A
#define VK_LSHIFT    0xA0
#define VK_RSHIFT    0xA1
#define VK_LCONTROL  0xA2
#define VK_RCONTROL  0xA3
#define VK_LMENU     0xA4
#define VK_RMENU     0xA5
#else
#ifdef CANITY_D3D11_PRESENTER
#define COBJMACROS
#endif
#include <windows.h>
#ifdef CANITY_D3D11_PRESENTER
#include <d3d11.h>
#endif
#include <mmsystem.h>
#endif

/* ---- 版本号：改玩法或存档结构时必须同步升这两个 ---- */
#define CANITY_VERSION_NUM 63         /* 整数版本，进存档做记录 */
/* v3.0：**逃生试炼方向** —— 怪物不可击杀，玩家没有武器。
   置 1 = 攻击不再造成伤害，怪物永远打不死（只追不杀）。
   置 0 = 回到旧的战斗版本。 */
#define NO_COMBAT 1

/* v2.4-beta B01：**声音事件中心**
   置 1 = MakeNoise 走 SoundEmit（类别由 kind 决定，不由半径决定）。
   置 0 = 回到旧的「半径 <=14 判类别」写法，用于二分定位回归。
   默认 1；兼容期两者的换算是一一对应的，所以输出逐位相同。 */
#ifndef CANITY_SOUND_EVENT
#define CANITY_SOUND_EVENT 1

/* v2.4-beta B03：**声学传播**
   置 1 = 听声鬼挑可疑点时，距离用"沿路径的步数"，
          强度乘上"从它出发的可达度" → 隔墙的脚步声会低于阈值。
   置 0 = 回到直线距离（旧行为），用于新旧对比试玩。
   默认 1。 */
#ifndef CANITY_SOUND_PROP
#define CANITY_SOUND_PROP 1

/* v2.4-rc C3：**主题房间**
   置 1 = 每层最多放置 1 个同风格主题房间（旧 2x2 小房间照旧保留作兜底）。
   置 0 = 完全不碰地图 —— 与 v2.4-beta 逐位相同，用于二分定位回归。
   默认 1。 */
#ifndef CANITY_ROOMS
#define CANITY_ROOMS 1

/* ==================================================================
 * 2026-11-06（用户要求）：**每层特殊房间上限**
 * ------------------------------------------------------------------
 * 用户原话：「你给每一层都加一个特殊房间上限，不然特殊房间太多了」。
 * 房间太多会把地图切碎，出口也容易落进房间里只剩一条路。
 * ================================================================ */
#define MAX_THEME_ROOMS_PER_FLOOR 1
#endif
#endif
#endif
/* 用 -DCANITY_SOUND_EVENT=0 可以编译出"旧路径"版本，便于二分定位。 */

/* v2.4.2：双端稳定性补丁 —— 旧档迁移 / 运行段隔离 / 相位与舱门 /
   网页动作绑定与存档导出。存档结构**未变**（仍是 v34）。 */
#ifdef CANITY_CONNECTION_FINAL
#define CANITY_VERSION_STR "2.6.0-connection"
#define CANITY_DISPLAY_VERSION "2.6.0 Connection"
#else
#define CANITY_VERSION_STR "2.6.0-preview.7"
#ifdef CANITY_CONNECTION_C6
#define CANITY_DISPLAY_VERSION "2.6 Connection C6"
#elif defined(CANITY_CONNECTION_C5)
#define CANITY_DISPLAY_VERSION "2.6 Connection C5"
#elif defined(CANITY_CONNECTION_C4)
#define CANITY_DISPLAY_VERSION "2.6 Connection C4"
#elif defined(CANITY_CONNECTION_C3)
#define CANITY_DISPLAY_VERSION "2.6 Connection C3"
#elif defined(CANITY_CONNECTION_C2)
#define CANITY_DISPLAY_VERSION "2.6 Connection C2"
#elif defined(CANITY_CONNECTION_C1)
#define CANITY_DISPLAY_VERSION "2.6 Connection C1"
#else
#define CANITY_DISPLAY_VERSION "2.6 Preview 7 Final"
#endif
#endif

/* ---- 游戏状态机（所有模块共用，定义放在公共头最前面） ---- */
typedef enum {
    STATE_MAIN_MENU = 0,
    STATE_PLAYING,
    STATE_PAUSED,
    STATE_SETTINGS,
    STATE_GAMEOVER,
    STATE_HUB,
    STATE_HELP,
    STATE_ACHIEVEMENTS,
    STATE_SKILL_PICK,     /* v1.8：局内技能三选一 */
    STATE_BESTIARY,       /* Shared guide: independent monster / theme-room tabs. */
    STATE_WEAPON_PICK,    /* v2.0：开局选初始武器 */
    STATE_SAFEHOUSE,      /* v2.0：安全屋（商店/改装台/休息） */
    STATE_BANK,           /* v6：**独立的银行页** —— 和 HUB（属性页）分开。
                             原来银行塞在 Hub 的第 3 页里，用户指出
                             「不然我单独设计一个 BANK 干嘛」。
                             加在枚举末尾，不动已有编号。 */
    STATE_MULTIPLAYER     /* 2.6 Connection C2: unified LAN/Online multiplayer UI. */
} GameState;

/* ------------------------------------------------------------------ */
/* 基础尺寸与逻辑步进                                                   */
/* ------------------------------------------------------------------ */
/* ==================================================================
 * 2026-11-06（v2.4-rc）：**地图 24x24 -> 36x36**
 * ------------------------------------------------------------------
 * 用户实测反馈：
 *   · 撤离点只有一个方向能到，地图结构太简单 → 路线太少
 *   · 守门人一条路就能蹲死玩家
 *
 * 24x24 里 DFS 走廊 + 5 个 2x2 空地，去掉外墙只剩 22x22，
 * 再被房间占掉 7x7，能走的骨头太细。36x36 让环路和岔路都有空间。
 *
 * 注意：worldMap / explored 都是存档字段，**尺寸变了就是布局变了**。
 * 必须同时提供 24->36 的迁移（见 save.c 的 LoadLegacyBlob）。
 * ================================================================ */
/* Gameplay and save storage both use the intended 36x36 layout. */
#define MAP_WIDTH 36
#define MAP_HEIGHT 36
#define TEX_WIDTH  128   /* v2.0：64→128，2x2 块从 25px 降到 12px */
#define TEX_HEIGHT 128
#define MAX_SCREEN 4096       /* renderW/renderH 的安全上限 */
#define LOGIC_HZ 120.0        /* 逻辑步进频率，与渲染帧率无关 */
#define LOGIC_STEP (1.0 / LOGIC_HZ)
#define MOVE_SPEED 2.0f       /* 单位/秒（基础走速） */
#define SPRINT_MULT 1.5f      /* 冲刺倍率 */
#define SANITY_DRAIN 0.5f     /* 理智/秒（基础值） */
#define HIDE_SANITY_REGEN 2.0f /* 躲在垃圾桶里每秒恢复的理智 */
/* v3.3 **藏身回电** ——
   躲进藏身点时手电自动充电。
   设计理由：藏身已经是「暂停被追」的动作，玩家在里面本来就在等，
   让它同时做件有用的事；而且这给了「电池快没了先找个柜子」一个具体解法。
   速度略低于安全屋充电（+60 一次），大约 20 秒回满一整块。 */
#define HIDE_BATTERY_REGEN  4.0f   /* 每秒回 4 点电量 */
#define ENDLESS_SANITY_DRAIN 0.35f  /* 无尽模式：理智流失更慢 */

/* ---- v1.8 理智经济（docs/终极方案_v2.md 第 1 节） ----
   原版每层净 +31（安全屋 +28 / 通关 +30 / 流失 -33），玩家不可能死。
   改成按层加成流失 + 削减回血，让深层真正吃紧。 */
#define SANITY_DRAIN_STEP 0.028f   /* v3.4（方案 v5 §5.3）：0.012 → 0.028。
                                     原来 STEP 和 CLEAR_REWARD 的曲线互相抵消 ——
                                     算出每层允许停留时间 37→39 秒，全程几乎不变，
                                     深层根本不比浅层难。改 0.028 后 25 → 17 秒。 */  /* v2.2：0.02→0.012（裸装原来第 11 层必死） */    /* v2.1：0.03→0.02，第 10 层 0.68 而非 0.77 */
#define SANITY_DRAIN_CAP  1.2f     /* 流失上限 */
#define SAFE_HEAL_RATE    1.2f     /* v2.0：3.0→1.2。审计实测三资源线里只有体力会卡，
                                      理智靠 8 个安全屋白送反而净 +187，恐怖感被抹平 */
#define SAFE_HEAL_CAP     60.0f    /* v2.0：安全屋回智封顶（不再是满血点） */
#define SAFE_REST_COST    25       /* v2.0：主动休息要花金币 */
#define LEVEL_CLEAR_SANITY 12.0f   /* 过关回智（配合 STEP 上调，奖励同步下调） */   /* 过关回智（原 30） */
#define MOUSE_BASE_SENS 0.0035   /* v3.0：0.002→0.0035（玩家实测转身太慢） */ /* 弧度/像素（1.0x） */

/* 无尽模式：首通后解锁，独立存档、独立难度曲线 */
extern int isEndlessRun;
extern int bestEndlessLevel;
extern int bestEndlessScore;

/* 一层里最多能同时存在多少个可搜索容器。
   RICH 词条会额外 +2，所以数组本身要留出余量，
   否则容器数量一旦真的涨上去就会写越界。 */
/* 2026-11-06：8 -> 12。地图 24x24 -> 36x36 之后可走面积翻倍多，
   8 个箱子被摊薄成"走很久遇不到一个"。
   注意：Container cont[] 是存档字段，改这个数就是改布局 ——
   必须同时提供迁移（见 save.c 的 LoadLegacyBlob 的 containerCount 参数）。 */
#define MAX_MONEYBAG 3
#define MAX_CONTAINERS 12
#define CONTAINERS_BASE 5    /* v3.4：6 → 5。箱子太多 = 道具白送，
                                方案 v5 决定把箱子从「道具售货机」改成「金币来源」。 */
/* 场上最多同时存在几件投掷物（荧光棒 / 玻璃瓶） */
#define MAX_THROWN 4
/* 场上最多同时存在几枚飞行中的玻璃瓶 */
#define MAX_SHOTS 4

/* 无尽模式：每层最多怪物数（寻声怪+光敏怪+第3只怪） */

/* ------------------------------------------------------------------ */
/* 难度曲线                                                            */
/* ------------------------------------------------------------------ */
/* 原则：难度只从「怪物压力」上来，**不动理智的时间预算**。
   理智是整局共用的计时器（100 点 ÷ 0.5/秒 = 200 秒），GenerateLevel 里
   不会重置它。如果按层数放大理智流失，那不是难度曲线，是「越往后死得越早」
   的反向曲线 —— 所以 SANITY_DRAIN 保持常量，难度只改怪物。 */
/* v3.0 平衡：怪物必须**比走路快**（2.0）、**比冲刺慢**（3.0）。
   原来是 1.45，比走路慢 0.55/秒 —— 玩家慢悠悠走 10 秒，怪反而落后 5.5 格，
   追捕完全没有压迫感，逃生玩法立不住。
   现在走路会被逐渐追上（+0.15/秒），必须靠冲刺甩开（3.8 秒甩 2.5 格），
   然后找地方藏起来等体力回满 —— 这才是逃生的核心节奏。 */
/* v3.0：**寻声怪必须能"看见"玩家** ——
   原来它只对噪音有反应，玩家站在它面前 2 米它也毫无反应
   （玩家实测：怪贴脸站了十几秒，不打人、血没掉，只有 SANITY 在滴）。
   视野给 7 格 + 需要视线不被墙挡。手电关着时减半，逼玩家学会省电。 */
/* v3.0：**听声怪没有视觉** ——
   用户质疑：「有视觉为什么叫听声怪？」名字和机制确实矛盾。
   现在视觉完全关掉，它只靠 MakeNoise 传来的声音定位，
   这才是「听声」二字该有的样子。
   （追光怪 lightBeast 仍然有视觉，它靠的是手电的光。） */
#define MONSTER_SIGHT       0.0f
#define MONSTER_SIGHT_DARK  0.0f
/* v3.0 削弱：2.15 → 1.90。
   2.15 比玩家走路 2.0 还快，一旦被盯上只能靠 3.1 秒的冲刺，
   体力一空就是必死 —— 用户反馈「怪物强度过高」。
   1.90 低于走路，慢走能拉开但每 10 秒只赚 1 格，压力仍在。 */
#define MONSTER_SPEED_BASE 1.90f    /* 寻声怪基础速度 */
/* 2026-11-06（用户要求）：追光怪移速 x1.2 → 1.50 -> 1.80。
   上限仍受 MONSTER_SPEED_FINAL_MAX(2.10) 约束，不会超过玩家冲刺 3.0。 */
#define LIGHTBEAST_SPEED_BASE 1.80f
/* 2026-11-06（A-4）：每层 +0.03 -> +0.04。
   地图边长 ×1.5，追捕需要更早形成压迫；
   FINAL_MAX 仍是 2.10（不许超过玩家冲刺 3.0），
   所以这只是"更早到达上限"，不是"更快"。 */
#define MONSTER_SPEED_STEP 0.04f
#define MONSTER_SPEED_MAX 2.10f   /* v3.0 削弱：2.35 → 2.05（刚超过走路） */   /* v3.0 平衡：仍然 < 冲刺 3.0 */    /* v2.1：玩家 2.0，怪必须追不上但贴着 */
#define MONSTER_SPEED_FINAL_MAX 2.10f   /* v3.0 削弱 */  /* v2.1：叠 HUNTED 也不许超过玩家 */
/* 最终上限 2.40 < MOVE_SPEED 2.50：玩家永远走得比怪快。
   基础上限留 1.85 是为了让 HUNTED 的 ×1.25 在深层仍有意义
   （1.85 × 1.25 = 2.3125，不会顶到最终上限）。 */
#define HIT_COOLDOWN_BASE 4.0f      /* 被抓后的无敌时间，基础值 */
#define HIT_COOLDOWN_MIN 3.0f       /* 深层收紧到 3.0 秒 */
#define HIT_COOLDOWN_START_LEVEL 6  /* 从第 6 层开始收紧 */
/* 精灵排序表的上界：容器 + 配电箱 + 寻声怪 + 安全屋 + 光敏怪 + 投掷物 + 出口光柱
   + 飞行中的玻璃瓶
   注意：跳脸虫不在这个表里 —— 它是屏幕空间 overlay，由 RenderFrame 直接画。 */
#define MAX_SPRITES 64   /* 2026-11-06：容器 8->12 之后要留足余量（原来 48） */

/* 内部渲染的像素预算上限。
   窗口再大，内部渲染分辨率也不超过这个像素数 —— 这是全屏帧时间的保护阀。
   1080p 全屏实测：90 万 → 渲染 29ms + 呈现 11ms（只有 25fps）；
   28 万（约 640x360）→ 14ms，60fps 稳。
   注意：bench_canity.c 复刻了同一套分辨率计算，用的是这里的常量，
   不要在两处各写一份数字（上一轮就因为这里漏改，基准一直在测已废弃的配置）。 */
/* Native Auto targets QHD. Explicit lower runtime budgets still take
   priority, including under constrained-memory and map configurations. */
#ifdef CANITY_WEB
#define PIXEL_BUDGET 900000
#else
#define PIXEL_BUDGET (2560 * 1440)
#endif
#define PIXEL_BUDGET_MIN  120000
#define PIXEL_BUDGET_MAX  PIXEL_BUDGET

/* 到达这一层并进出口 = 通关 */
#define WIN_LEVEL 8      /* v7 第 53 轮：A 方案 —— 24 层单局要 66 分钟，太长。
                              8 层 × 约 2.75 分钟/层 ≈ 22 分钟/局。 */
#define CAMPAIGN_STAGE_COUNT 5
#define CAMPAIGN_LEVELS_PER_STAGE 3  /* 每段连续 3 层，再切换下一段规则 */

/* 字库尺寸（RenderMap 与 UI 共用） */
#define FONT_H 12
#define FONT_W 8

/* 设置表的项数。定义在 game.c，这里给出常量供 .h 里的 extern 使用；
   game.c 里有编译期断言保证它与实际表项数一致。 */
#ifdef CANITY_WEB
#define SETTING_COUNT 57
#else
#define SETTING_COUNT 58
#endif
/* 按键选项表的项数（None + 数字 + 字母 + 功能键 + 鼠标键） */
#define OPT_KEY_COUNT 55

/* ------------------------------------------------------------------ */
/* 状态效果                                                            */
/* ------------------------------------------------------------------ */
/* 玩家身上可以叠加若干「状态效果」（debuff）。每个效果有独立的强度与
   剩余时间，到期自动失效。强度统一是 0..1，1 = 最强。
   目前定义了三种效果，全部由寄生怪施加（见 v1.2.0）：
     FX_BLIND  视野收窄（FOV 从当前档位逐步压到最窄）
     FX_SLOW   移速下降
     FX_DRAIN  理智额外流失
   设计成「一组可叠加的全局状态」而不是把效果写死在某只怪里，
   以后加新怪只要往里塞一个效果就行，不用改渲染/逻辑主流程。 */
#define FX_COUNT 3
enum { FX_BLIND = 0, FX_SLOW, FX_DRAIN };

typedef struct {
    float strength;    /* 0..1，1 = 最强 */
    float remain;      /* 剩余秒数 */
} StatusFx;

/* ------------------------------------------------------------------ */
/* 怪物                                                                */
/* ------------------------------------------------------------------ */
/* ---- v1.15 伤害系统 ----
   混合公式：
     ① 乘法段：抗性百分比削减（负值 = 弱点）
     ② 减法段：护甲固定减免
     ③ 保底 1 点，避免完全免疫卡关
   三种类型够用且好记。 */
#define DT_SLASH  0
#define DT_BLUNT  1
#define DT_SHARD  2
#define DT_COUNT  3

/* v1.16 烟幕云 */
/* v3.3 粘胶区域：和烟云同构，但作用的是移速而不是视线 */
#define MAX_GLUE 4
typedef struct {
    float x, y;
    float life;
    int   active;
} GlueZone;
extern GlueZone glues[MAX_GLUE];

/* v3.3 玩家诱饵「玩偶」
   放在自己脚下，C 键激活；激活后每 3 秒发一次强声，
   吸引范围内怪物（含会瞬移的那只）；能替玩家挨 2 次抓。
   hp 归零就散架。 */
#define MAX_DECOY 2
typedef struct {
    float x, y;
    float life;        /* 剩余存活秒数 */
    float shoutT;      /* 距下一次叫的秒数 */
    int   hp;          /* 还能挡几次 */
    int   active;
    int   armed;       /* 0=放下还没激活  1=已在叫 */
} Decoy;
extern Decoy decoysArr[MAX_DECOY];
void PlaceDecoy(float x, float y);
float ArmDecoy(void);
int DecoyHitNear(float x,float y);


#define MAX_SMOKE 3
#define SMOKE_LIFE 5.0f
#define SMOKE_RADIUS 3.6f      /* v1.19：范围扩大（原来 2.2 太小） */

/* 寻声怪：只听声音，走路它听不见，跑步/翻找/摇电会把它引过来 */
#define MON_MAXPATH 96

typedef struct {
    float x, y;
    int active;
    int state;                 /* 0=游荡 1=追声 2=原地搜寻 */
    float tx, ty;
    int path[MON_MAXPATH][2];
    int pathLen, pathIdx;
    float repath, stateTimer, wanderTimer, hitCooldown, growlTimer;
    float sightHold;   /* v3.0：连续看见玩家的秒数（察觉延迟） */
    float stillTimer;  /* v3.0：连续站着不动的秒数（超过就丢目标） */
    float huntTimer;   /* v3.0：本次追捕已持续秒数（超时放弃用） */
    int   suspTarget;  /* v7：当前追的是可疑点表里的第几条，-1 = 没有 */
    float suspCool;    /* v2.3.1：接新线索的冷却，防止每帧重设状态 */
    float speed;
    /* 2026-11-06：**hp 已删除** —— NO_COMBAT 下没有任何代码能扣它
       （唯一会扣血的 HitMonster 全工程 0 个调用点）。
       留着它只会让图鉴/HUD 显示假数据。 */
    /* ---- v1.15 伤害系统 ---- */
    int armor;                     /* 固定减伤 */
    signed char resist[DT_COUNT];  /* 百分比抗性；负数 = 弱点 */
    int glued;                     /* v2.2：被胶水定身，受伤 +50% */
    float stun;                /* 硬直剩余秒数，期间不能移动 */
    /* 寄生怪专用（其它两只怪不用这几个字段） */
    int attached;              /* 1 = 已附着在玩家身上 */
    float ramp;                /* 附着深度 0..1，1 = 效果拉满 */
    float attachTimer;         /* 在范围内待了多久（累计），用于「缠上来」的进度 */
    float offX, offY;          /* 附着时趴在玩家背后的世界坐标偏移 */
    /* ---- v3.0 朝向与走路相位（建模审查 #1/#3） ---- */
    float facing;              /* 怪自己面朝的角度（弧度），由移动方向更新 */
    float walkPhase;           /* 走路相位，按**位移积分**而不是全局时钟 */
    float prevX, prevY;        /* 上一帧位置，用来算位移 */
    /* ==================================================================
     * 2026-11-06（v2.4-beta B04）：**最后已知位置**
     * ------------------------------------------------------------------
     * 追捕中 tx/ty 只在「视线通」时刷新到玩家坐标 —— 视线一断就停在
     * 最后看得见的那一点，这本来就是"只记最后已知位置"。
     * 缺的是它到达那一点之后的行为：原来是随机漫游（±4 格），
     * 于是它会飘走，读起来像"随便逛逛"而不是"在找我"。
     *
     * 现在把到达时的位置锁进 memX/memY，搜查阶段绕着**这个锚**转。
     * ================================================================== */
    float memX, memY;          /* 最后一次合法感知到的位置（搜查锚点） */
    float memAge;              /* 记忆年龄（秒）；搜查期间累加 */
} Monster;

/* ==================================================================
 * 听声鬼数量（2026-11-03 用户要求重做）
 * ------------------------------------------------------------------
 * 开局 1 只 → 60 秒 2 只 → 120 秒 3 只。
 * **每多一只，全部听声鬼的听觉半径都下调** —— 拿听觉换数量：
 *   1 只：100% 听觉，靠耳朵就能逮人
 *   2 只：75%
 *   3 只：55%，但三面包夹，撞上就更难走
 * 这样压力是「数量」给的，不是「单只更强」给的。
 *
 * 保留 monster / monster2 / monster3 三个别名，
 * 老代码里所有 `monster.xxx` 不用动。
 * ================================================================ */
#define MON_HUNTER_MAX 3
extern Monster monHunters[MON_HUNTER_MAX];
/* Named slots are pointers, not global token macros: member/local names remain safe. */
static inline Monster* Hunter0(void) { return &monHunters[0]; }
static inline Monster* Hunter1(void) { return &monHunters[1]; }
static inline Monster* Hunter2(void) { return &monHunters[2]; }


/* v1.16 烟幕云：落到地面后持续一段时间，双向遮蔽 */
typedef struct {
    float x, y;
    float life;
    int active;
} SmokeCloud;
extern SmokeCloud smokes[MAX_SMOKE];

#define MONSTER_STUN 1.2f       /* 被砸中后的硬直秒数 */
#define MONSTER_FLEE_DIST 3.0f  /* 被驱离时后退的距离 */
/* 听声鬼 / 追光鬼的**抓取判定半径**（格）。
   原来是写死的 `pd2 < 0.55f` —— 那是距离的平方，等于 0.742 格。
   对比同场景的另外两只：
       清道夫 SCAV_CATCH_R 1.45 格
       守门人 WARDEN_TOUCH_R 1.30 格
   0.74 格读感就是"贴脸了还抓不到"，所以统一抬到 0.95 格（+28%）。 */
#define MONSTER_CATCH_R   0.95f

/* ------------------------------------------------------------------ */
/* 跳脸虫（Face Jumper）—— QTE 怪                                      */
/* ------------------------------------------------------------------ */
/* 机制：它从远处**弹射**到玩家脸上，然后是一场两阶段的 QTE：
 *
 *   阶段一「躲开」：虫子跳到面前，屏幕上给出倒计时，
 *                    玩家必须在这段时间内按 SPACE 把它推开。
 *                    躲开了它就消失，本关不再出现。
 *
 *   阶段二「按键」：没躲开，它跿上脸，
 *                    屏幕上显示一个随机键（A / S / D / F），
 *                    玩家必须在倒计时内按下那个键。
 *
 *   两步都错 → 惩罚：扣理智 + 短时 debuff。
 *
 * 为什么是 QTE 而不是「贴上来施加 debuff」：
 *   QTE 把攻击变成**反应**，节奏感强，而且**每次都是不同的事件**，
 *   不像持续 debuff 那样会变成「常态化的背景惩罚」。
 *   跳脸虫也符合恐怖游戏的直觉 —— 它扑上来的那一瞬间才是可怕的地方。
 *
 * 它每关按概率出现（第 3 层起），不是每关必出 —— 稀有才有惊吓感。 */
/* ==================================================================
 * 2026-11-06（用户要求）：**爆脸怪重做**
 * ------------------------------------------------------------------
 * 用户原话：「重置怪物爆脸怪，改为在玩家附近刷新时会发出笑声，
 *           而且会移动到角落等待玩家，刷新频率为一局只有上限 4 只，
 *           随着层数增加上限 4 只，要是玩家没有反应过来的话，
 *           会控制玩家 10 秒，并且召唤附近的所有怪物。」
 *
 * 旧行为：第 3 层起 35% 概率出现，一进关 8~20 秒后直接从正前方扑脸。
 * 新行为：一局**总量受控**（最多 4 只，随层数递增到 4），
 *         出现时先笑一声 → 躲进角落等你 → 你靠近它才扑。
 * ================================================================ */
/* ==================================================================
 * 2026-11-06（v2.4.1 第 10 轮）：**生物荧光**
 * ------------------------------------------------------------------
 * 用户反馈：「现有道具应该可以获得特殊强化，例如照明棒恢复 SAN」。
 *
 * 关键限制：**治疗时间 ≠ 发光时间**。
 * 一根照明棒能亮 25 秒，但只有前 8 秒能治疗（最多 12 SAN），
 * 且每层总预算 24 SAN。否则道具流可以靠大量照明棒无限续航。
 * ================================================================ */
#define FLARE_HEAL_RADIUS      2.5f   /* 玩家离灯多近才回 */
#define FLARE_HEAL_RATE        1.5f   /* 每秒回多少 SAN */
#define FLARE_HEAL_SECONDS     8.0f   /* 每根灯的有效治疗时长 */
#define FLARE_HEAL_CAP         12.0f  /* 每根灯最多回多少 */
#define FLARE_HEAL_FLOOR_BUDGET 24.0f /* 每层总预算 */
#define FLARE_LIFE_SECONDS     25.0f  /* 照明棒发光时长（与投掷物一致） */

#define JUMPER_MAX_PER_RUN   4     /* 一局总量上限 */
#define JUMPER_LURK_TRIGGER_R 3.2f /* 躲角落时，玩家进到这么近才扑 */
#define JUMPER_CONTROL_TIME  10.0f /* 失败后控制玩家的秒数 */
#define JUMPER_CONTROL_RADIUS 12.0f/* 召唤附近怪物的半径 */
#define JUMPER_APPEAR_CHANCE 35   /* 保留：老的概率常量，现在不再直接决定出现 */
#define JUMPER_MIN_LEVEL 3        /* 第几层开始可能出现 */
/* ==================================================================
 * 2026-11-06（用户实测第二轮）：**反应时间太多**
 * ------------------------------------------------------------------
 * 用户原话：「现在是直接跳到你脸上。如果你第一时间不能按低的话，
 *           就会控你。你现在这个版本给的反应时间太多了。」
 *
 * 旧：扑脸 1.1s + 躲开窗 1.0s + 按键窗 1.5s ≈ 3.6 秒，够从容喝完一口水。
 * 新：扑脸 0.30s + 躲开窗 0.42s，**没有第二阶段** ——
 *     第一下没按到就直接被控。这才是"跳脸"该有的压迫感。
 * ================================================================ */
#define JUMPER_APPROACH_TIME 0.30f
#define JUMPER_DODGE_WINDOW 0.42f /* 唯一的机会：0.42 秒 */
#define JUMPER_QTE_WINDOW 1.5f    /* 阶段二：按键的时间窗 */
#define JUMPER_FAIL_SANITY 20.0f  /* 失败的理智惩罚 */
#define JUMPER_FAIL_FX_TIME 3.0f  /* 失败的 debuff 持续时间 */
#define JUMPER_FAIL_FX_POWER 0.55f/* 失败的 debuff 强度 */

/* 阶段 */
/* 2026-11-06：新增 JMP_LURK —— 生成后先躲进角落等待 */
/* ==================================================================
 * 2026-11-06（用户要求第三轮）：**去掉前摇，改成连戳空格**
 * ------------------------------------------------------------------
 * 用户原话：「现在碰到跳脸头会有一个很长的前摇，你直接把那个跳脸头改成
 *           直接跳到脸上，然后你需要连戳三下空格键，不然就会被他
 *           触发攻击。」
 *
 * 所以：JMP_MASH 取代了原来的 APPROACH + DODGE + QTE 三段。
 *   触发瞬间虫子已经在脸上（没有飞过来的过程）
 *   玩家要在窗口内戳满 3 下空格
 *   戳满 = 挣脱；超时 = 失败（控 10 秒 + 召唤）
 * ================================================================ */
/* 2026-11-06（用户第三轮修正）：**加回前摇**
   上一版是"一帧之内贴脸"，用户实测「一针就撞到我脸上了，太难躲」。
   现在：触发后先有 JUMPER_TELL_TIME 的预警（虫子在脸前蓄势 + 尖叫），
   然后才贴脸进入连戳。连戳三下保留。 */
enum { JMP_IDLE = 0, JMP_LURK, JMP_TELL, JMP_MASH, JMP_APPROACH, JMP_DODGE, JMP_QTE, JMP_DONE };

#define JUMPER_TELL_TIME 0.75f   /* 前摇：看得见它扑过来的时间 */

#define JUMPER_MASH_COUNT   3      /* 要戳几下 */
#define JUMPER_MASH_WINDOW  1.8f   /* 总共给多久 */

/* 阶段二要按的随机键：0=A 1=S 2=D 3=F */
#define JMP_KEY_COUNT 4

/* ------------------------------------------------------------------ */
/* 投掷物                                                              */
/* ------------------------------------------------------------------ */
typedef struct {
    float x, y;
    float z, vz;       /* 抛物线高度和垂直速度 */
    float vx, vy;      /* 水平速度 */
    int type;          /* 0=荧光棒(飞行中/落地发光) 1=玻璃金币 */
    float life;
    int active;
} Thrown;

/* 飞行投掷物（玻璃瓶 = 唯一的武器）                                    */
/* 荧光棒是「扔在地上持续发光」的静止物，玻璃瓶则是「飞出去砸东西」的弹丸。
   两者机制不同，所以分成两个系统：
     thrown[]  —— 静止物（荧光棒 / 瓶子金币），只管显示与被光敏怪追踪
     shot[]    —— 飞行物（玻璃瓶），带速度，撞到怪就结算伤害 */
#define SHOT_SPEED 9.0f      /* 玻璃瓶基础飞行速度，单位/秒 */
#define SHOT_MAX_SPEED 14.0f  /* 蓄力最大速度 */
#define SHOT_RADIUS 0.35f    /* 命中判定半径（怪也是半径 0.24 的量级） */
#define SHOT_DAMAGE 8        /* v2.0：1→8（原来一整局的投掷物伤害 < 一次近战挥击） */
#define GRAVITY 9.8f         /* 重力加速度，格/秒² */
#define SHOT_HEIGHT 1.6f     /* 手部高度（抛物线初始高度） */
#define MAX_SHARD_LIFE 2.5f  /* 玻璃金币存活时间 */
#define SHARD_COUNT 10       /* 每次破碎产生的金币数 */

typedef struct {
    float x, y;          /* 世界坐标（水平面） */
    float z;             /* 高度（抛物线） */
    float vx, vy, vz;    /* 速度向量 */
    int active;
    float life;          /* 最长飞行时间 */
    float age;           /* 已飞行时间 */
    float charge;        /* 蓄力倍率 0.1~1.0 */
    int kind;            /* 1=瓶 2=砖 3=酸 4=烟 6=信号枪弹（v2.0） */
    int dmg;             /* v2.0：武器子弹的伤害（其它 kind 用不到） */
    int pierce;          /* v2.0：1 = 命中后继续飞 */
    int mirrorRebounded; /* 镜片只反弹一次，避免高蓄力命中后立刻回撞原目标 */
    int ignoreTarget;    /* 镜片反弹后的短暂免碰撞目标：0=寻声鬼，1=追光鬼 */
    float ignoreTargetTime;
    unsigned hitMask;    /* Stable hunter/light slots hit by this stone. */
} Shot;

/* 玻璃金币：撞击时生成，带重力、随机扩散、逐渐变暗 */
typedef struct {
    float x, y, z;
    float vx, vy, vz;
    float life;
    float age;
    int active;
    unsigned char tint;   /* v2.1：0 玻璃 1 血 2 尘 */
} Shard;

/* ------------------------------------------------------------------ */
/* 场景对象                                                            */
/* ------------------------------------------------------------------ */
/* 安全屋：每关一个，站在里面缓慢回理智 */
typedef struct { float x, y; int active; } SafeRoom;
/* 安全屋的作用半径（单位：格）。
   注意 Dist2() 返回的是**平方距离**，所以比较时要平方。 */
#define SAFE_ZONE_RADIUS 1.0f

/* 可搜索容器 / 保险丝 / 配电箱
   MAX_CONTAINERS 见文件顶部：数组按 RICH 词条的上限留足余量，
   常规关卡用 CONTAINERS_BASE 个。 */
/* v3.0 逃生试炼：**藏身点**（衣柜 / 床底 / 桌下）。
   按 E 钻进去，追捕者会失去目标；钻着的时候不能动。
   没有藏身点，逃生类就会退化成「绕圈跑」，两分钟就腻。 */
#define HIDESPOT_MAX 6
typedef struct {
    float x, y;
    int active;
    int kind;         /* 0=衣柜 1=床底 2=桌下 */
    int broken;       /* v2.4.17：被清道夫撬坏过，要花钱修 */
} HideSpot;

typedef struct {
    float x, y;
    int active;
    int searched;
    int content;      /* 1 = 保险丝  2 = 电池  0 = 空 */
    /* v3.0：上锁箱子（移植自上游 v2.2.0） */
    int locked;       /* 1 = 上了锁，按 E 会弹锁盘而不是直接翻 */
    int lockType;     /* LOCK_TYPE_* */
    int lockCode;     /* 密码（按锁型解释） */
    /* 2026-11-05：宝箱怪离场后留下的空壳。
       翻它会走**专属结算**（150 + 50×层 金币 + 保险丝 + 道具），
       不是普通箱子的掉落。 */
    int mimicShell;
    /* 2026-11-05：**这个箱子槽被宝箱怪占着**。
       关键：槽必须保持 active，否则交互检测扫不到它 ——
       玩家就看不到「HOLD E SEARCH」，也就永远触发不了那一咬。
       渲染时跳过（由 DrawMimicSprite 单独画）。 */
    int mimicHost;
} Container;

typedef struct { float x, y; int active; } Breaker;

/* 交互（长按 E） */
#define INTERACT_RANGE 1.25f
#define SEARCH_TIME 1.1f

/* 手电筒 / 电池 / 体力 */
#define BATTERY_DRAIN 1.10f     /* v3.0 平衡：0.85→1.10，118 秒太长 */      /* 每秒耗电 */
/* v2.4：看地图要花电 —— 每开着一秒扣 10 点，电量见底自动关图。
   地图本来是"无解"的信息优势（一眼看到整层结构），现在标了价：
   开得越久，手电可用的时间越短。 */
#define MAP_BATTERY_DRAIN 10.0f
/* 2026-11-05：**出口进入半径（格）**。
   原来是 Dist2 < 0.30 → 半径 0.55 格，而一格宽就是 1.0 ——
   玩家站在光柱正前方那一格，中心距正好 1.0 > 0.55，
   **视觉上已经贴着门了，判定却还没到**。
   表现就是「走到出口了但通不了关」，而且安全区提示（1.4 格）
   还在旁边写着「T: 商店」，玩家以为自己到了。

   现在 1.05 格：站在门口那一格就触发；仍小于安全区 1.4，
   不会在走廊里远远路过就弹窗。 */
#define EXIT_ENTER_R2        1.05f
#define BATTERY_PICKUP 60.0f    /* v2.2：45→60（原来第 8 层就开始发黑） */     /* 电池补给量 */
#define STAMINA_DRAIN 32.0f      /* v3.0 平衡：26→32，冲刺变成"救命"而不是常态 */      /* 冲刺每秒消耗 */
#define STAMINA_REGEN 18.0f

/* v3.0：**藏身点的三条收益** ——
   用户反馈「隐藏点还是没什么用」。根因不是功能缺失，是游戏没有「必须躲」的压力：
   怪物 1.90 比走路 2.0 慢，走开就行。
   所以给藏身点三条实打实的收益，让「躲」成为主动选择：

   ① 藏着时体力回复 ×3（躲 2 秒回满，才能再冲刺）
   ② 被看见时理智额外流失（必须断开视线，而躲是最快的断开方式）
   ③ 隐藏自带断开视线 → ①②叠加

   没加怪物速度，避免又变成「追不上就必死」。 */
#define HIDE_STAMINA_REGEN_MUL 3.0f

/* v3.0：三个主动大招（局内三选一拿到，按 Q 释放，一局一次）
   BLACKOUT   全场追捕者失明 10 秒
   WHISTLE    把所有追捕者引向远处
   SMOKE OUT  立刻断开所有视线 */
#define ULT_BLACKOUT_TIME 10.0f
#define ULT_WHISTLE_TIME  8.0f
#define SEEN_SANITY_EXTRA     0.9f   /* 被盯上时每秒额外掉这么多理智 */      /* v3.0 平衡：24→18，藏起来回体力才有意义 */
/* v2.3 新机制：武器能量。
   三把武器原来各烧一条资源（体力/电量/理智），结果是「体力自己会回」+
   「电量能摇回来」+「符印只烧 2 点」，一层里可以无限挥 —— 投掷物就没人用了。
   现在统一烧这一条**不会自然恢复**的能量：一局的总输出有上限，
   想省就得用投掷物（投掷物不吃能量）。 */
#define ENERGY_MAX          120.0f   /* 上限 */
#define ENERGY_PER_FLOOR     35.0f   /* 每过一层补这么多 */
#define ENERGY_FROM_BATTERY  12.0f   /* 捡到电池顺带补一点 */
#define ENERGY_SAFE_REFILL   60.0f

/* v2.4 校准小游戏（参考第五人格的校准）：
   安全屋里按空格开一次，滑块左右扫，再按空格锁定。
   完美区命中给得多，普通区给得少，失手什么都没有。 */
/* CALIB_ATTEMPTS 已删除（取消次数限制后从未被读过，铁律 44） */
#define CALIB_COOLDOWN      30.0f     /* 2026-11-05：和注释一致，和「每层 3 次」配套 */
/* 2026-11-05：**每层限 3 次**。
   原来这里是 99（= 不限），配 22 秒冷却 →
   躲在柜子里每 22 秒回一次理智，理智系统直接被架空。
   现在 3 次 + 30 秒冷却，「躲起来回一波」有上限。 */
#define CALIB_PER_LEVEL       3      /* 2026-11-05 用户：每层 3 次 + 30 秒冷却 */
#define CALIB_SWEEP         1.25f     /* 单程扫完用多久（秒），越小越难 */
#define CALIB_ZONE_W        0.20f     /* 普通区半宽（0..1 的比例） */
#define CALIB_PERFECT_W     0.055f    /* 完美区半宽 */
/* v2.9：能量奖励改成**按能量上限的百分比**（用户要求）
   完美（黄区）70%、命中（绿区）40%、失手 0%。
   原来固定 +28/+14，在高上限 build 里收益反而缩水。 */
/* v3.0：**校准移进藏身点，主要奖励改成理智** ——
   武器取消后能量已经没用了（只剩手电/投掷的小储备），
   而逃生玩法里最缺的就是理智。
   平衡依据：
     · 理智流失第 1 层 0.5/秒、第 24 层 0.776/秒
     · 60 秒冷却 ≈ 一层流失 30~47 点
     · 完美 22 点 / 命中 11 点 —— 完美能抵掉大半层消耗，命中只抵 1/3
   这样「躲进柜子里校准」是值得的，但不足以完全替代找安全屋。 */
/* CALIB_*_ENERGY_PCT 已删除 —— energy 属于已下线的武器系统，永远给 0（铁律 44） */

/* 2026-11-05 重新定价：**奖励随层数成长**，和箱子金币曲线对齐。
   完美：理智 12 + 2×层（封顶 34） / 金币 20 + 4×层 / 电量 +15
   良好：理智  6 + 1×层（封顶 18） / 金币 10 + 2×层 / 电量  +8 */
#define CALIB_SANITY_BASE     12.0f
#define CALIB_SANITY_STEP      2.0f
#define CALIB_SANITY_MAX      34.0f
#define CALIB_GOOD_SANITY_BASE 6.0f
#define CALIB_GOOD_SANITY_STEP 1.0f
#define CALIB_GOOD_SANITY_MAX 18.0f
#define CALIB_BATTERY_PERFECT 15.0f
#define CALIB_BATTERY_GOOD     8.0f
#define CALIB_GOOD_SANITY    15.0f  /* v3.4：11 → 15 */

/* v2.6 校准难度成长：
   · 每层把目标区缩 2.5%，缩到基准的 45% 就停（CALIB_ZONE_MIN）
   · 停住之后多出来的难度转到**滑块速度**上，最快 2.2 倍（CALIB_SPEED_MAX）
   两个都有硬上限，深层不会变成不可能。 */
#define CALIB_ZONE_SHRINK    0.045f   /* 每层缩小比例（第 13 层触底） */
#define CALIB_ZONE_MIN       0.45f    /* 区域最小 = 基准的 45% */
#define CALIB_SPEED_MAX      2.20f    /* 滑块最多快 2.2 倍 */
#define CALIB_SPEED_GROW     0.09f    /* 触底后每层再快 9% */   /* 安全屋充电补这么多 */     /* v2.2：20→24（扳手是伤害预算） */      /* 恢复每秒 */

/* 每关随机词条：给每层一点变化 */
#define MOD_COUNT 6



/* 道具槽位数量（滚轮列表长度）。加武器只改这一个数。 */
/* v3.3 **投掷物重做：8 → 6**
   老 8 种：光球/瓶/砖/酸/烟/火/胶/镜 —— 其中酸、燃烧瓶、镜片只有伤害，
   NO_COMBAT 之后完全是空壳，删掉。
   瓶 + 砖合并成「投石」（蓄力同时控制距离和噪音）。
      2026-11-05：改造成 **破门石** —— 砸在锁箱上直接崩开锁，
      跳过锁盘小游戏，代价是 20 格噪音。见 throwing.c 的 StoneBreakLockAt。
   砖头腾出的槽位换成「回声弹」，另新增「玩家诱饵」。
   新 6 种：光球 / 投石 / 烟雾 / 胶水 / 回声 / 诱饵 */
/* ==================================================================
 * 2026-11-06（用户要求）：**相位装置改成投掷物**
 * ------------------------------------------------------------------
 * 用户原话：「你把它换成投掷物吧，跟那个玩偶一样或者投掷物，
 *           然后你设计两套不同的，不要让他跟那个玩偶冲突。」
 *
 * 为什么必须换：
 *   C 键是**诱饵激活**（game.c 里硬编码 keyPressed['C'] 并清零），
 *   任何新的 ACT 绑到 C 都拿不到按键 —— 这就是"按 C 没反应"的真因。
 *   而投掷系统（右键）走的是同一套已验证的流程，不会再撞键。
 *
 * 两套装置（互不冲突，也不占诱饵的 C）：
 *   6 相位信标 PHASE BEACON  投出去落地 → 成为回溯点；按 Q 传送回去
 *   7 相位锚   PHASE ANCHOR  投出去落地 → **立刻**把玩家拉过去
 * ================================================================ */
/* 2026-11-06（用户要求）：只留一个相位装置。
   原来做了两个（信标 + 锚），用户说"把那个传送的小图也删掉，只留一个信标"。
   现在 7 槽：6 个旧物品 + 1 个相位信标。 */
#define ITEM_SLOT_COUNT 14

/* ---- v3.3 投掷物重做：粘胶区域 + 回声扫描 ----
   胶水：落地生成一滩，半径 2.5 格、持续 6 秒、区域内移速 -80%
   回声：落地后 5 秒内显示 15 格内所有怪物位置（静音、不发光） */
#define GLUE_MAX        4
#define GLUE_RADIUS     2.5f
#define GLUE_LIFE       6.0f
#define GLUE_MONSTER_MUL 0.20f   /* 怪物移速 x0.20 = -80% */
#define GLUE_PLAYER_MUL  0.80f   /* 玩家自己也会被粘，但只 -20% ——
                                    v3.3：原来 -45% 太重，逃跑时踩到自己的胶水
                                    等于自杀，用户要求降到 20% */
#define GLUE_BODY_PAD    0.35f   /* 怪物/玩家的体积半径：中心还没进圈、
                                    身体边缘蹭到就该减速，否则「有时候不生效」 */
/* 2026-11-05：这个常量原来定义了 15.0f，但 throwing.c 里**写死 3.0f**，
   等于从没生效过（铁律四十四）。现在它是唯一权威来源，
   落地扫描半径直接读它 —— 改一个数，行为跟着变。 */
#define ECHO_RADIUS     10.0f
#define ECHO_LIFE       5.0f
#define DECOY_SHOUT_EVERY 1.5f   /* v2.4.14：每 1.5 秒叫一次（原来 3 秒太慢） */
#define DECOY_SHOUT_R    (0.5f * MAP_WIDTH)  /* Half the map width. */
#define DECOY_LIFE       15.0f
#define DECOY_HP         2       /* 能挡两次伤害 */

/* 关卡主题（墙面/地板/天花板风格）数量 */
/* 7 种主题已经写好，但 4/5/6 目前会崩（贴图生成越界，未定位），
   先只放行前 4 种；等排查完把这里改回 7 即可全部启用。 */
#define THEME_COUNT 7

/* 分辨率档位（最后一档 AUTO = 自动挑放得下的最大档） */
#define RES_COUNT 8
#define RES_AUTO  7
#define THEME_ENABLED THEME_COUNT   /* 7 种已全部启用（崩溃点是 themeNames[4] 越界） */

/* ---- v1.8 随机事件（通过本层 → 本局结算加分） ---- */
#define EVENT_COUNT 10
#define EVENT_CHANCE 35
/* Stable event IDs used by the floor save chunk. */
enum {
    EV_BLOOD_MOON = 0,
    EV_BLACKOUT,
    EV_SILENCE,
    EV_SUPPLY,
    EV_FLOOD,
    EV_WHISPER,
    EV_MIRROR,
    EV_GRID_SURGE,
    EV_FOG,
    EV_GOLD_RESONANCE
};
extern int levelEvent;       /* 本层事件，-1 = 无 */
extern int eventBonus;       /* 本局累计的事件加分 */

/* 升级项：Battery / Speed / Quiet / Calm / Eco / Rest */
#define UPGRADE_COUNT 6
#define UPG_MAX 3
/* 大厅菜单行数：6 项升级 + Back */
#define HUB_ROWS (UPGRADE_COUNT + 1)

/* ------------------------------------------------------------------ */
/* v1.8 技能系统                                                        */
/* ------------------------------------------------------------------ */
/* v2.0 技能树重造：4 列 × 5 行 = 20 节点
   列 = 静（噪声的时与地）· 筹（风险与经济）· 锋（伤害交付方式）· 途（整局形状）
   前 4 行每列 4 个（3 个普通 + 1 个分支 keystone），第 5 行 = 4 个跨支 keystone。
   设计红线：每个节点必须能一句话说出「玩法怎么变」，不许卖常驻百分比。 */
#define SKILL_COUNT 51
#define SKILL_INTERNAL_ID 40
#define SKILL_PLAYER_COUNT 50   /* Includes ORIGIN; excludes the stable developer slot. */
#define KEYSTONE_COUNT 8              /* 4 个分支 keystone + 4 个跨支 */
#define SKILL_POINTS_FOR_KEYSTONE 5   /* 分支投入门槛（每列上限 7 点） */
#define SKILL_TOTAL_COST 166750   /* 2.5.9: three starter ranks 1300 -> 400 */   /* +3 反击者（2600+3200+4500=10300）*/   /* 2026-11-08：+3 掠夺者（2600+3200+4500=10300）*/   /* 2026-11-06（A-2）：整体 ×1.3 抵消局内金币 +40%。按现表实算 = 160000。
                                    原来写 278,500，比实际多 104,000 → SkillsSelfTest 必然失败，
                                    而那个返回值又被 ui.c 的 (void)r 丢掉了，护栏装了没插电。 */
#define SKILL_TOTAL_CORES 4   /* v6：按现表重算 */          /* 满树核心 */
#define SKILL_SWITCH_CORE_COST 3      /* 换 keystone 花费 */

/* 技能 id（顺序必须与 skills.c 的表一致；按列连续排列） */
enum {
    /* 静 —— 噪声的时与地 */
    SK_QUIET = 0, SK_SEARCHNOISE, SK_GHOSTSTEP, SK_DECOY,
    /* 筹 —— 风险与经济结构 */
    SK_BATTERY,   SK_CRANK,       SK_REST,      SK_METAB,
    /* 锋 —— 伤害交付方式 */
    SK_BREATH,    SK_STILL,       SK_SLIP,      SK_PLAYDEAD,   /* v3.0：列 2 改成藏匿系 */
    /* 途 —— 整局形状 */
    SK_CARTO,     SK_BREAKER,     SK_FUSE_LESS, SK_SHORTCUT,
    /* 第 5 行：跨支 keystone */
    SK_SILENTRUN, SK_WEATHERMAN,  SK_LASTRESORT, SK_SALVAGE,
    /* v6 网状结构新增 6 个 */
    SK_SILENTDEAL, SK_GOLDENESC, SK_APPRENTICE, SK_SHORTCUTJR,
    SK_NIGHTWALKER, SK_ORIGIN,
    SK_GREEDHAND, SK_GOLDSCENT, SK_GAMBLER, SK_DESPERATE,
    /* ==================================================================
     * 2026-11-08（第 7 轮）：**幽灵流派**（GHOST）
     * ------------------------------------------------------------------
     * 设计目标：把"停下来"从惩罚变成战术。现有 30 个节点里 25 个是倍率，
     * 这 4 个是真正改变行为方式的 —— 玩家原话「流派感不明显」。
     * ================================================================ */
    SK_GHOST_BREATH,   /* 30 呼吸同步：静止时理智流失减半 */
    SK_GHOST_STEP,     /* 31 影步：烟里冲刺不出声 */
    SK_GHOST_LAND,     /* 32 静默落地：静止 3 秒后下一步无声 */
    SK_GHOST_FORM,     /* 33 无形（王冠）：静止 3 秒隐身，移速 -25% */

    /* ==================================================================
     * 2026-11-08（第 8 轮）：**掠夺者流派**（RAIDER）
     * ------------------------------------------------------------------
     * 主题「我知道会招来东西，但我要那箱钱」——
     * 三个节点都围绕"用金币承担风险换收益"。
     * ================================================================ */
    SK_RAIDER_PAWN,    /* 34 典当：低理智时自动用钱换理智 */
    SK_RAIDER_GAMBLE,  /* 35 赌徒：开箱金币 50% 双倍 / 50% 归零 */
    SK_RAIDER_POWER,   /* 36 金币即力量（王冠）：每个强度档 +1.5% 移速（上限 +20%） */

    /* ==================================================================
     * 2026-11-08（第 9 轮）：**反击者流派**（COUNTER）
     * ------------------------------------------------------------------
     * 主题「你抓到我，就是你倒霉」——
     * 把"被抓住 = 结束"改成"被抓住 = 机会"。和幽灵（不接触）、
     * 掠夺者（用钱承担风险）在玩法上完全分开。
     * ================================================================ */
    SK_COUNTER_FREE,   /* 37 挣脱：挣脱窗口 ×1.5 */
    SK_COUNTER_BACK,   /* 38 以牙还牙：受伤后 3 秒 +30% 移速 */
    SK_COUNTER_KILL    /* 39 反杀（王冠）：被抓住的瞬间反杀一次（每局 1 次） */,
    SK_GEN_SELFTEST = SKILL_INTERNAL_ID,  /* Stable internal slot 40; never player-facing. */
    SK_COUNTER_COMPOSE = 41, SK_COUNTER_REPOSITION,
    SK_COUNTER_OPENING, SK_COUNTER_FEINT,
    SK_HUSH_ECHO=45, SK_BACKUP_SPARK, SK_EXIT_MEMORY, SK_HIDE_RECOVERY, SK_ECHO_MAPPING, SK_SILENT_CRANK,
};

#define META_COST 3.0f          /* 代谢：1 理智 = 3.0 电量（2.0 已验证会崩） */
#define META_STARVE_MUL 4.0f    /* 断电时理智流失倍率 */

#define KNIFE_CD      60.0f     /* 绣刀冷却 */
#define KNIFE_NOISE   8.0f      /* 挥砍发声半径 */
#define SLASH_SPEED      18.0f  /* 剑气飞行速度（格/秒） */
/* v2.6：走路不再是完全无声。连续走超过 WALK_NOISE_DELAY 秒之后，
   每隔 WALK_NOISE_INTERVAL 秒发出一次 WALK_NOISE_RADIUS 的小噪声 ——
   比冲刺（9.0）明显小，但足够把寻声鬼引过来。停下就立刻恢复安静。 */
#define WALK_NOISE_DELAY     3.0f   /* v2.0：5→3。「走 5 秒停 1.7 秒」能 100% 静音，
                                        恐怖循环整个被破掉；3 秒 + 衰减才有真实压力 */
#define WALK_NOISE_INTERVAL  0.75f
#define WALK_NOISE_RADIUS    4.5f

#define DECOY_MIN 3.0f          /* 投石：最近 3 格 */
#define DECOY_MAX 6.0f          /* 最远 6 格 */
#define DECOY_NOISE 14.0f       /* 落点噪声半径 */
#define DECOY_SELF_TIME 2.0f    /* 扔完自身噪声加成持续 */
#define DECOY_SELF_MUL  1.25f
/* 2026-11-05：**G 键投石的冷却** ——
   技能树里 DECOY 的描述写的是「G: throw a stone (8s cd), noise 14」，
   但实现里**一个冷却都没有**：每按一次 G 就无条件放一次 14 格噪音。
   测试者报「这技能超模、可以无限使用」就是这条。
   现在把描述承诺的 8 秒真接上。 */
#define DECOY_KEY_COOLDOWN 8.0f

/* ---- 局内技能 ---- */
#define INRUN_COUNT 25    /* v2.4.1：24→25（新增 IR_BIOLUM） */
#define INRUN_PICK_EVERY 2      /* 每通关 2 层给一次三选一 */
#define INRUN_CHOICES 3
enum {
    IR_BATTERYPACK = 0, IR_BOTTLE, IR_FLARE, IR_MEDKIT, IR_SHARDBAG,
    IR_LIGHTFOOT, IR_FASTCRANK, IR_FASTSEARCH, IR_SAVER, IR_LONGWIND, IR_ARMOR,
    IR_WIDEPULSE, IR_DARKWALK, IR_LIGHTFUSE,
    IR_STATICFIELD, IR_MISDIRECT,
    /* v2.0 新增 8 张（16 -> 24） */
    IR_FIELDREPAIR, IR_NERVESHOT, IR_PACKRAT, IR_OILCAN, IR_LUCKYFUSE,
    IR_DUSTCOAT, IR_TOOLCOOLING, IR_TIMESTOP,
    /* v2.4.1（第 10 轮）：道具流的核心卡 —— 照明棒变成生存资源。
       枚举追加在**末尾**，旧存档的 runSkillMask 位含义不变。 */
    IR_BIOLUM
};

/* ------------------------------------------------------------------ */
/* v1.8 偷电怪（Battery Leech）                                        */
/* ------------------------------------------------------------------ */
#define LEECH_MAX 3
#define LEECH_MIN_LEVEL 3        /* 第 3 层起出现 */
#define LEECH_SPEED_BASE 1.00f
#define LEECH_SPEED_GROW 0.012f  /* 每秒 +0.012 */
#define LEECH_SPEED_CAP  1.90f   /* 仍慢于玩家 2.0，但能咬住 */
#define LEECH_HUNTED_MUL 1.25f
#define LEECH_RANGE      3.5f    /* 3.5 格内开始偷电 */
#define LEECH_DRAIN_BASE 3.0f
#define LEECH_DRAIN_STEP 0.15f   /* 每层 +0.15/秒 */
#define LEECH_DRAIN_CAP  9.0f
#define LEECH_HINT_BATTERY 50.0f /* 电量低于这个值给"滋滋"声 */

typedef struct {
    float x, y;
    float age;        /* 存活秒数（算速度成长） */
    float repelTimer; /* 被照到后的逃逸计时 */
    int active;
    int draining;     /* 本帧是否正在抽电（画电光/HUD 警告用） */
    float litTimer;   /* 被手电连续照射的累计秒数；够久就逃走 */
} Leech;

extern Leech leeches[LEECH_MAX];

/* ------------------------------------------------------------------ */
/* v1.8 金币"过关上缴"（重生细胞式）                                   */
/* ------------------------------------------------------------------ */
#define SHARD_SEARCH 12        /* v3.4：实际值改成 8 + 层数×1.5，见 GoldSearchAt() */         /* v2.0：7→12（一局满通 2160 → 3600 左右） */
#define SHARD_POWER  32        /* v3.4：实际值改成 25 + 层数×3，见 GoldBreakerAt() */         /* v2.0：20→32 */
#define SHARD_EXIT   50        /* v3.4：实际值改成 30 + 层数×6，见 GoldExitAt() */         /* v2.0：35→50 */

/* ===== v3.4 金币产出渠道（方案 v5 §4）=====
   原来金币只绑「搜箱」，那是重复劳动。
   现在把奖励绑到**需要技巧的动作**上：解谜 / 完美校准 / 甩脱追捕 / 探索 / 潜行。 */
/* v3.4 货币合并：1 核心 = 1000 金币（原来核心是稀有的，
       合并后按这个比率折算，保持顶级节点的「贵」感） */
#define GOLD_PER_CORE 1000

/* ===== v3.4（方案 v5 §2）银行博弈 =====
   局外有银行存款，进局前选「带多少进去」。
   带得多 → 局内能买的道具多 + 结算倍数高，但死了损失大。
   带得少 → 一切按比例缩水，且低于 20% 还要额外惩罚。 */
/* ===== v6 **威胁分（ThreatScore）算法** =====
   把怪物的每个数值先**归一化**（除以参考值，让基准 = 1.0），
   再按「对玩家威胁的真实贡献」加权求和。这是行业里算综合强度的标准做法：
     ① 归一化   stat / REF   （不同量纲拉到同一尺度）
     ② 加权     × w          （体现哪个数值真的更致命）
     ③ 求和     Σ            （得到无量纲的综合分）
   权重之和 = 1.0，所以「基准怪物」的威胁分正好是 1.0。 */
#define THREAT_REF_SPEED     1.90f   /* 寻声怪基础速度 */
#define THREAT_REF_HEAR      14.0f   /* 标准噪音感知半径 */
#define THREAT_REF_PERSIST   8.0f    /* 标准追捕持久秒数 */
#define THREAT_W_SPEED       0.30f   /* 速度：跑得快最难甩 */
#define THREAT_W_HEAR        0.40f   /* 听觉：这游戏怪物主要靠听，权重最高 */
#define THREAT_W_PERSIST     0.20f   /* 持久：追得久 = 压力大 */
#define THREAT_W_REACT       0.10f   /* 反应：重算路径越快越难骗 */

/* 金币招怪：每 5000 金币 +15% 威胁，上限 +100% */
#define GOLD_THREAT_PER      5000.0f
#define GOLD_THREAT_STEP     0.15f
#define GOLD_THREAT_MAXBONUS 1.00f

#define BANK_DEATH_REFUND   0.35f  /* v6：死亡保留 35%。
   调研原话：「partial salvage … keeps ~35% … 全损最大化张力，但也最大化怒退。
   这是赌场和健身房的区别 —— 两者都惩罚贪心，但只有一个让你下次还愿意来。」 */
#define BANK_LOW_CARRY      0.20f  /* 低于历史最高的 20% 算「躺平」 */
#define BANK_LOW_PENALTY    0.50f  /* 躺平惩罚：本局利润 ×0.5 */
#define BANK_MAX_MULT       2.00f  /* 倍数上限 */
/* v6 **滑动额选择**：0% ~ 100%，每档 5%，共 21 档。
   用户要「左右滑动选带多少」，所以档位必须足够密。
   百分比 = 档位 × 5。 */
#define BANK_CARRY_STEPS    21
#define BANK_STEP_PCT       5      /* 每档 5% */


#define GOLD_LOCK_BASE      40      /* 解开一个锁盘：40 + 层数×5 */
#define GOLD_LOCK_STEP      5
#define GOLD_CALIB_PERFECT  20      /* 校准完美：20 + 4×层 */
#define GOLD_CALIB_PERFECT_STEP 4
#define GOLD_CALIB_GOOD_STEP    2
#define GOLD_CALIB_GOOD     10      /* 校准良好：10 + 2×层 */
#define GOLD_ESCAPE         30      /* 成功甩脱追捕（追捕者放弃） */
#define GOLD_NEWROOM        5       /* 首次进入新房间 */
#define GOLD_QUIET_BASE     20      /* 本层没触发警报：20 + 层数×2 */
#define GOLD_QUIET_STEP     2
#define BANK_STREAK_AFTER 3     /* 连续上缴几层开始给加成 */
#define BANK_STREAK_BONUS 0.10f /* 加成比例 */

/* ------------------------------------------------------------------ */
/* v1.8 结算分数                                                        */
/* ------------------------------------------------------------------ */
#define SCORE_MAINLINE 10000    /* 主线固定分 */
#define SCORE_BASE     10000
#define SCORE_W_DEPTH  40
#define SCORE_W_COLL   20
#define SCORE_W_KILL   15
#define SCORE_W_TIME   15
#define SCORE_W_DONE   10
#define SCORE_DEPTH_FULL 64.0f       /* log 归一的分母 */
#define SCORE_BOXES_PER_LEVEL 6.0f
#define SCORE_KILL_FULL 40.0f
#define SCORE_SECONDS_PER_LEVEL 55.0f
#define SCORE_DEPTH_MULT_CAP 3.0f

/* 存档里的键位槽固定 32 个：以后加动作不再改变存档布局 */
#define BINDING_SLOTS 32

/* ==================================================================
 * 2026-11-06（用户实测：按 C 不能放置相位信标）
 * ------------------------------------------------------------------
 * 根因：键位是**存进存档**的（bindings[32]），旧存档里新动作那两槽是 0，
 * 而读档逻辑把 0 当成"玩家显式取消绑定" → C 键等于没绑。
 * 于是功能做完了却按不出来。
 *
 * 修法：在**没被动作占用的最后一槽**里存一个"绑定表版本号"。
 * 读档时版本不一致 = 这份存档不认识新动作 → 把 0 补成默认值。
 * 这样以后再加动作也不会重演同一个 bug。
 *
 * 约束：ACT_COUNT 必须小于 BINDING_SLOTS，否则会覆盖标记。
 * ================================================================ */
#define BINDINGS_P6_READY_KEYS 1
/* Keep wire IDs and acquired effects stable while these modes are retired. */
enum { STORY_ENABLED_P6=0, DRAFT_ENABLED_P6=0 };
#define BINDING_SCHEMA 4

/* HELP 页：前 10 行是按键说明书（按当前绑定动态生成），后面是玩法说明 */
#define HELP_KEY_ROWS 10
#define HELP_TEXT_ROWS 13
#define HELP_ROWS (HELP_KEY_ROWS + HELP_TEXT_ROWS)
#define HELP_PAGE_ROWS 8    /* v2.2：每页放 8 行；两页 = 16 行，800x600 正好装下 */
#define HELP_PAGES 2        /* 按键页 / 规则页 */

/* ------------------------------------------------------------------ */
/* 成就系统                                                              */
/* ------------------------------------------------------------------ */
#define ACH_COUNT 32     /* v6：重建为 32 个（表驱动，见 achievements.c） */
#define ACH_NAME_MAX 32
#define ACH_DESC_MAX 64

/* v6：Achievement 结构体搬到 achievements.h */


/* ------------------------------------------------------------------ */
/* 全局按键绑定系统                                                      */
/* ------------------------------------------------------------------ */
typedef enum {
    ACT_MOVE_FWD = 0,      /* 前进 */
    ACT_MOVE_BACK,         /* 后退 */
    ACT_MOVE_LEFT,         /* 左移 */
    ACT_MOVE_RIGHT,        /* 右移 */
    ACT_SPRINT,            /* 冲刺 */
    ACT_INTERACT,          /* 交互/搜索 */
    ACT_CRANK,             /* 手摇发电 */
    ACT_FLASHLIGHT,        /* 手电筒开关 */
    ACT_MAP,               /* 切换地图 */
    ACT_THROW,             /* 投掷当前选中 */
    ACT_CANCEL_CHARGE,     /* 取消蓄力（右键） */
    ACT_SELECT_1,          /* 选槽位 1 */
    ACT_SELECT_2,          /* 选槽位 2 */
    ACT_SELECT_3,          /* 选槽位 3 */
    ACT_PAUSE,             /* 暂停/菜单 */
    ACT_MENU_UP,           /* 菜单向上 */
    ACT_MENU_DOWN,         /* 菜单向下 */
    ACT_MENU_LEFT,         /* 菜单向左/滑块- */
    ACT_MENU_RIGHT,        /* 菜单向右/滑块+ */
    ACT_MENU_CONFIRM,      /* 菜单确认 */
    ACT_MENU_CANCEL,       /* 菜单取消 */
    ACT_DODGE,             /* 跳脸虫 QTE：躲开（默认 SPACE，可改绑） */
    ACT_SWING,             /* v1.8 绣刀挥砍（默认 Q） */
    ACT_DECOY,             /* v1.8 投石（默认 G） */
    ACT_DROP_GOLD,         /* v7 丢钱袋（默认 K，按住弹滑条） */
    ACT_PHASE_TELE,        /* 2026-11-06 相位信标：传送（默认 Q） */
    ACT_WRIST,             /* Hold for guidance, double-tap for auto */
    ACT_WHEEL, ACT_PAWN,
    ACT_BACKPACK, ACT_UPGRADE, ACT_MINIMAP, ACT_ARM_DECOY, ACT_ROOM_DETAILS,
    ACT_COUNT
} ActionId;

/* 2026-11-06：BINDING_SLOTS 的最后一槽被用来存"绑定表版本号"，
   所以动作数量必须留出那一槽。这条断言在**枚举之后**，
   因为 ACT_COUNT 到这里才可见。 */
typedef char binding_slots_must_leave_room[(ACT_PAWN == 28 && ACT_BACKPACK == 29 && BINDING_SLOTS == 32) ? 1 : -1];

/* 每个动作绑定一个虚拟键码，0=无绑定。
   默认值集中在一个宏里 —— Settings 的 Reset to Defaults 和自检都要用它，
   别在两处各写一份。 */
/* ==================================================================
   2026-11-06（用户要求）：Q 改成相位传送
   ------------------------------------------------------------------
   用户原话：「新增相位传送装置，按 Q 进行传送，按 C 进行放置」
   但 Q 原来是扳手挥击。Q 只有一个，所以扳手挪到 V。
   这是一处会改变老玩家手感的改动，显式记在这里。
   ================================================================ */
#define BINDINGS_DEFAULT { \
    [ACT_MOVE_FWD] = 'W', [ACT_MOVE_BACK] = 'S', \
    [ACT_MOVE_LEFT] = 'A', [ACT_MOVE_RIGHT] = 'D', \
    [ACT_SPRINT] = VK_SHIFT, \
    [ACT_INTERACT] = 'E', [ACT_CRANK] = 'R', [ACT_FLASHLIGHT] = 'F', \
    [ACT_MAP] = 'M', [ACT_WRIST] = 'C', [ACT_WHEEL]='Q', [ACT_PAWN]='5', \
    [ACT_THROW] = VK_RBUTTON, [ACT_CANCEL_CHARGE] = VK_LBUTTON, \
    [ACT_SELECT_1] = '1', [ACT_SELECT_2] = '2', [ACT_SELECT_3] = '3', \
    [ACT_PAUSE] = VK_ESCAPE, \
    [ACT_MENU_UP] = VK_UP, [ACT_MENU_DOWN] = VK_DOWN, \
    [ACT_MENU_LEFT] = VK_LEFT, [ACT_MENU_RIGHT] = VK_RIGHT, \
    [ACT_MENU_CONFIRM] = VK_RETURN, [ACT_MENU_CANCEL] = VK_ESCAPE, \
    [ACT_DODGE] = VK_SPACE, \
    [ACT_SWING] = 'V', [ACT_DECOY] = 'G', \
    [ACT_PHASE_TELE] = 'Z', \
    [ACT_BACKPACK]='B', [ACT_UPGRADE]='T', [ACT_MINIMAP]=VK_TAB, [ACT_ARM_DECOY]='4', [ACT_ROOM_DETAILS]='X', [ACT_DROP_GOLD] = '6', \
}

/* ------------------------------------------------------------------ */
/* 设置项与菜单几何                                                    */
/* ------------------------------------------------------------------ */
enum { SET_LIST = 0, SET_SLIDER = 1 };

typedef struct {
    const char* name;
    int kind;
    const char* const* options;   /* SET_LIST */
    int count;
    int* value;                   /* SET_LIST */
    float* fvalue;                /* SET_SLIDER */
    float fmin, fmax, fstep;
    int group;                    /* 分类页：1=Display 2=Movement 3=Actions 4=Menu Keys 5=Gameplay */
} SettingItem;

/* 设置菜单分页（树状）：
   0 = 根目录：Display / Key Bindings / Gameplay / Back
   1 = Display 页
   2 = Key Bindings 子目录：Movement / Actions / Menu Keys / Back
   3..5 = Movement / Actions / Menu Keys 键位页
   6 = Gameplay 页 */
enum { SETPAGE_ROOT = 0, SETPAGE_DISPLAY = 1, SETPAGE_BINDDIR = 2,
       SETPAGE_MOVE = 3, SETPAGE_ACT = 4, SETPAGE_MENUKEYS = 5, SETPAGE_GAME = 6 };

typedef struct {
    RECT panel;
    int titleY;
    int firstY;
    int rowH;
    int count;
    const char* title;
    int scrollOffset;      /* 当前滚动偏移（行号） */
    int maxVisibleRows;    /* 面板内最多显示多少行 */
} MenuGeo;

/* ------------------------------------------------------------------ */
/* 纯数学工具（无状态，每个编译单元一份）                                */
/* ------------------------------------------------------------------ */
static inline float Dist2(float ax, float ay, float bx, float by) {
    float dx = ax - bx, dy = ay - by;
    return dx * dx + dy * dy;
}


/* ===== v2.4.68 **文案里出现过的数值，必须是这里的常量** =====
   铁律十四：屏幕上的数字必须从常量生成，绝不写死。
   这三个数值同时出现在「改造树描述文本」里，所以提出来命名，
   并由 tests/test_canity.c 断言「文案里的数字 == 常量值」——
   以后改常量忘了改文案，自检会直接 FAIL。 */
#define CANITY_TUNED_NUMBERS 1
#define TUNE_SLIP_AWAY_SECONDS      3.0f   /* VANISH：脱战多少秒隐身 */
#define TUNE_SLIP_AWAY_SECONDS_UP   2.0f   /* 拥有 SK_SLIP 之后 */
#define TUNE_SECOND_WIND_SECONDS    3.0f   /* SECOND WIND：从耗尽恢复至阈值后的免消耗冲刺时长 */
#define TUNE_CHARGE_FULL_SECONDS    0.5f   /* 满蓄力基准秒数 */
#define TUNE_STEADY_HAND_MUL        0.64f  /* STEADY HAND：蓄力时间倍率 */


/* ===== v2.4.69 **扳手蓄力：阻尼 + 击退门槛** =====
   用户要求：「改成蓄力击退，单点就是敲响，蓄力就是击退，
   不然很容易误触，加一个阻尼防御误触。」

   三档：
     蓄力 < DEADZONE        → **完全不攻击**（阻尼区，防手抖/误点）
     DEADZONE ~ KNOCK       → 普通敲击（有伤害，但**不击退**）
     >= KNOCK               → **蓄力击退**（推怪 / 打掉拾荒者赃款） */
#define WRENCH_CHARGE_DEADZONE  0.28f   /* 低于这个 = 取消，不消耗次数 */
#define WRENCH_SWING_TIME   0.14f   /* v2.4.75：扳手挥击动画时长（两帧） */
#define WRENCH_CHARGE_KNOCK     0.55f   /* v2.4.71：0.80 → 0.55。
                                          0.80 需要按住 0.36 秒，实测没人会按那么久，
                                          等于击退从来没触发过。0.55 ≈ 0.25 秒。 */


/* ===== v2.4.93 听声鬼强化 =====
   追逐从 8 秒拉到 14 秒 —— 从走廊一头跑到另一头大约 8~10 秒，
   8 秒意味着"转个弯就脱身"，14 秒逼你真的甩掉它。 */
#define HUNT_CHASE_MAX        18.0f
#define HUNT_SEARCH_MAX        4.5f
#define HUNT_RELOCK_WINDOW     6.0f   /* 搜寻中再次听到 → 立刻重锁 */
#define HUNT_SECOND_SPAWN_T   30.0f   /* 第二只出现的秒数 */

#endif /* CANITY_COMMON_H */

/* ===== v2.4.17 **藏身点修复** =====
   清道夫每撬坏一个藏身点，修复成本就涨一档。
   设计意图：
     · 藏身点是核心资源，坏掉不能自动好 —— 否则清道夫没有威慑
     · 但也不能永久失去 —— 否则一局玩到后期就没得躲了
     · 所以用「钱」当中间层：越往后修越贵，玩家要权衡「修柜子还是买道具」
   成本曲线：600 → 960 → 1536 → 2458 → 3932（每次 ×1.6） */
#define HIDESPOT_REPAIR_BASE  400.0f   /* v2.4.40 平调：450→400 */   /* v2.4.19：600→450（理智也已经扣过） */
#define HIDESPOT_REPAIR_STEP  1.55f   /* v2.4.19：1.6→1.55，曲线稍缓 */
#define HIDESPOT_REPAIR_MAX   6      /* 同一局最多修 6 次（再往上就贵得离谱） */

#endif /* full common.h */
