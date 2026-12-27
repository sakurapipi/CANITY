#include "save_legacy.h"
#include "event_runtime.h"
#include "story_visual.h"
#include "protocol.h"
#include "evolution_save.h"
#include "threat_tier.h"
#include "evolution_art.h"
/*
 * Canity — 存档层实现：SaveBlob 读写 / 版本迁移 / 继续游戏
 *
 * 代码从原 main.c 原样搬出，函数体未做任何逻辑改动。
 */
#include "common.h"
#include "run_economy.h"
#include "player_tick.h"
#include "wallet.h"
#include "room_theme.h"
#include "hush.h"
#include "loop_private.h"
#include "cell_meta.h"
#include "control_effect.h"
#include "core_rng.h"
#include "difficulty.h"
#include "economy.h"
#include "hatch.h"
#include "item_effects.h"
#include "echo_marks.h"
#include "throwing.h"
#include "map_rooms.h"
#include "neutral.h"
#include "phase.h"
#include "run_stats.h"
#include "spider.h"
#include "state.h"
#include "campaign.h"
#include "achievements.h"
#include "save.h"
#include "config_256.h"
#include "spatial_anchor.h"
#include "calibration.h"
#include "mimic.h"
#include "warden.h"
#include "plat.h"
#include "daily.h"
#include "threat.h"
#include "steam_zone.h"
extern int carryAtRunStart;
#include "bench.h"
#include "upgrade_run.h"
#include "lang.h"
#include "weapons.h"
#include "shop.h"
#include "loop_api.h"
#include "player_api.h"
#include "world_api.h"
#include "present_api.h"
#include "entity.h"
#include "render.h"
#include "skills.h"
#include "plan20_prototypes.h"
#include "bestiary.h"
#include "lockbox.h"   /* v3.0：读档要关锁盘 */

/* ProtocolRun.used is already the run-flag wire word. Bits 0..5 are
   existing flags; 8..9 hold role rank. Keep the v47 layout unchanged. */
enum {
    SAVE_PERF_DAMAGE = 1u<<10,
    SAVE_PERF_SPOTTED = 1u<<11,
    SAVE_PERF_LIGHT = 1u<<12,
    SAVE_PERF_FLOOR_DAMAGE = 1u<<13,
    SAVE_PERF_FLOOR_SPOTTED = 1u<<14,
    SAVE_PERF_PRESENT = 1u<<15,
    SAVE_PERF_FLAGS = SAVE_PERF_DAMAGE | SAVE_PERF_SPOTTED | SAVE_PERF_LIGHT |
                      SAVE_PERF_FLOOR_DAMAGE | SAVE_PERF_FLOOR_SPOTTED
};
static unsigned CaptureRunPerformance(void) {
    return SAVE_PERF_PRESENT |
        (tookDamage ? SAVE_PERF_DAMAGE : 0u) |
        (runSpotted ? SAVE_PERF_SPOTTED : 0u) |
        (runLightUse ? SAVE_PERF_LIGHT : 0u) |
        (floorTookDamage ? SAVE_PERF_FLOOR_DAMAGE : 0u) |
        (floorSpotted ? SAVE_PERF_FLOOR_SPOTTED : 0u);
}
static int RunPerformanceValid(unsigned bits) {
    if (!(bits & SAVE_PERF_PRESENT)) return !(bits & SAVE_PERF_FLAGS);
    return (!(bits & SAVE_PERF_FLOOR_DAMAGE) || (bits & SAVE_PERF_DAMAGE)) &&
           (!(bits & SAVE_PERF_FLOOR_SPOTTED) || (bits & SAVE_PERF_SPOTTED));
}
static void RestoreRunPerformance(unsigned bits) {
    /* Older v47 runs never recorded these facts. Retain the legacy clean
       default for those runs; do not infer from sanity or current light. */
    if (!(bits & SAVE_PERF_PRESENT)) bits=0;
    tookDamage=!!(bits & SAVE_PERF_DAMAGE);
    runSpotted=!!(bits & SAVE_PERF_SPOTTED);
    runLightUse=!!(bits & SAVE_PERF_LIGHT);
    floorTookDamage=!!(bits & SAVE_PERF_FLOOR_DAMAGE);
    floorSpotted=!!(bits & SAVE_PERF_FLOOR_SPOTTED);
}

static void CaptureV48Tail(SaveBlob* dst, int activeRun) {
    memset(&dst->v48, 0, sizeof dst->v48);
    dst->v48.tailMagic = CANITY_256_TAIL_MAGIC;
    if (!activeRun) return;
    dst->v48.ruleVersion          = CanityRuleVersion();
    dst->v48.mapGenVersion        = g_c256.mapGenVersion;
    dst->v48.floorSeed256         = g_c256.floorSeed256;
    dst->v48.noDirectSupplyStreak = g_c256.noDirectSupplyStreak;
    dst->v48.repairUsesRun        = hideRepairCount;
    dst->v48.stagedFloorBonus     = g_c256.stagedFloorBonus;
    dst->v48.stagedFloorMask      = g_c256.stagedFloorMask;
    dst->v48.hideSegmentTime      = g_c256.hideSegmentTime;
    dst->v48.hideOutsideTime      = g_c256.hideOutsideTime;
    dst->v48.mapDrainElapsed      = g_c256.mapDrainElapsed;
    dst->v48.mapDrainCool         = g_c256.mapDrainCool;
    dst->v48.floorLightUsed       = g_c256.floorLightUsed ? 1 : 0;
    dst->v48.runUidLo             = g_c256.runUidLo;
    dst->v48.runUidHi             = g_c256.runUidHi;
    dst->v48.settleCommitted      = g_c256.settleCommitted ? 1 : 0;
}

static int ValidateV48Tail(const SaveBlob* b) {
    if (b->v48.tailMagic == 0u) return 1; /* Pre-v48 migrated tail zero-filled */
    if (b->v48.tailMagic != CANITY_256_TAIL_MAGIC) return 0;
    if (b->v48.ruleVersion != CANITY_RULES_LEGACY &&
        b->v48.ruleVersion != CANITY_RULES_256_RC1) return 0;
    if (b->v48.mapGenVersion != 0 &&
        b->v48.mapGenVersion != CANITY_RULES_256_RC1) return 0;
    if (b->v48.noDirectSupplyStreak < 0 || b->v48.noDirectSupplyStreak > 1000) return 0;
    if (b->v48.repairUsesRun < 0 || b->v48.repairUsesRun > HIDESPOT_REPAIR_MAX) return 0;
    if (b->v48.stagedFloorBonus < 0) return 0;
    if (!isfinite(b->v48.hideSegmentTime) || b->v48.hideSegmentTime < 0.f) return 0;
    if (!isfinite(b->v48.hideOutsideTime) || b->v48.hideOutsideTime < 0.f) return 0;
    if (!isfinite(b->v48.mapDrainElapsed) || b->v48.mapDrainElapsed < 0.f) return 0;
    if (!isfinite(b->v48.mapDrainCool) || b->v48.mapDrainCool < 0.f) return 0;
    if (b->v48.floorLightUsed != 0 && b->v48.floorLightUsed != 1) return 0;
    if (b->v48.settleCommitted != 0 && b->v48.settleCommitted != 1) return 0;
    return 1;
}

static void RestoreV48Tail(const SaveBlob* b) {
    memset(&g_c256, 0, sizeof g_c256);
    if (b->v48.tailMagic != CANITY_256_TAIL_MAGIC) {
        CanitySetRuleVersion(CANITY_RULES_LEGACY);
        return;
    }
    CanitySetRuleVersion(b->v48.ruleVersion);
    g_c256.mapGenVersion        = b->v48.mapGenVersion;
    g_c256.floorSeed256         = b->v48.floorSeed256;
    g_c256.noDirectSupplyStreak = b->v48.noDirectSupplyStreak;
    if (b->v48.repairUsesRun >= 0 && b->v48.repairUsesRun <= HIDESPOT_REPAIR_MAX)
        hideRepairCount = b->v48.repairUsesRun;
    g_c256.stagedFloorBonus     = b->v48.stagedFloorBonus;
    g_c256.stagedFloorMask      = b->v48.stagedFloorMask;
    g_c256.hideSegmentTime      = b->v48.hideSegmentTime;
    g_c256.hideOutsideTime      = b->v48.hideOutsideTime;
    g_c256.mapDrainElapsed      = b->v48.mapDrainElapsed;
    g_c256.mapDrainCool         = b->v48.mapDrainCool;
    g_c256.floorLightUsed       = b->v48.floorLightUsed ? 1 : 0;
    g_c256.runUidLo             = b->v48.runUidLo;
    g_c256.runUidHi             = b->v48.runUidHi;
    g_c256.settleCommitted      = b->v48.settleCommitted ? 1 : 0;
}

static SaveBlob g_save;
static void ContinueSavedRun(int fromCheckpoint);

/* ------------------------------------------------------------------ */
/* 存档路径                                                            */
/* ------------------------------------------------------------------ */
/* 之前 SAVE_FILE 是**相对路径**，靠进程的 CWD 决定落点；
   而且只要那个目录对进程只读，fopen 就静默失败 —— 表现是
   "玩了一整局，重开什么都没了"，而且没有任何提示。

   现在给四个候选，写：第一个能写的；读：第一个存在的。
     ① exe 同目录        —— 便携版习惯，玩家能自己看到 / 备份
     ② %APPDATA%\Canity  —— 漫游配置，正常安装该用这个
     ③ %LOCALAPPDATA%\Canity
     ④ %TEMP%
   实测这台机器上 ①② 都被拦（ACCESS_DENIED），所以列表要往多处退。 */
/* SAVE_CAND_COUNT is shared through save.h. */

int g_saveSlot = 0;   /* v2.0：当前存档槽 0..2 */

static const char* SavePathCandSlot(int i, int slot, char* buf, size_t n);

/* 当前槽的候选路径（内部用） */
static const char* SavePathCand(int i, char* buf, size_t n) {
    return SavePathCandSlot(i, g_saveSlot, buf, n);
}

/* 2026-11-05：导出给存档后端用 —— 云同步要按槽号逐个算路径，
   不能靠临时改 g_saveSlot（那会影响正在进行的对局）。 */
const char* SavePathForSlot(int i, int slot, char* buf, size_t n) {
    return SavePathCandSlot(i, slot, buf, n);
}

/* v2.0：写盘前把旧档复制成 .bak */


int SaveUsesPreviewProfile(void) {
#ifdef CANITY_WEB
    return 0;
#else
    const char *preview = getenv("CANITY_PLAN20_PROFILE");
    const char *dir = getenv("CANITY_DATA_DIR");
    const char *automatic = getenv("CANITY_DATA_DIR_AUTO");
    return preview && !strcmp(preview,"1") && dir && *dir &&
           (!automatic || !*automatic || *automatic=='0');
#endif
}

static const char* SavePathCandSlot(int i, int slot, char* buf, size_t n) {
    buf[0] = 0;
    char filename[32];
    snprintf(filename, sizeof filename, SaveUsesPreviewProfile() ?
             "canity-p20-%d.sav" : "canity%d.sav", slot);
    const char* isolated = getenv("CANITY_DATA_DIR");
    if (isolated && isolated[0]) {
        /* 用户指定的目录只作为**首选**，不再独占整张候选表。
           原来环境变量一旦设置，六个候选全变成同一个路径：目录只读或
           被沙箱拦住时，一次都写不进去，而 exe 目录/用户目录明明可写。
           现在保留用户目录的优先级，失败后仍按标准位置逐个兜底。
           但只有 main.c 自动设定的默认目录（CANITY_DATA_DIR_AUTO=1）
           才允许兜底；外部显式指定目录时它仍是权威，不能悄悄写到别处。 */
        const char* autoDir = getenv("CANITY_DATA_DIR_AUTO");
        if (!autoDir || !autoDir[0] || autoDir[0] == '0') {
            snprintf(buf, n, "%s\\%s", isolated, filename);
            return buf;
        }
        if (i == 0) {
            snprintf(buf, n, "%s\\%s", isolated, filename);
            return buf;
        }
        i -= 1;
    }
    if (i > 6) i = 6;   /* 兼容多出来的候选槽 */
    if (i == 0) {
        /* 2026-11-06（R3）：目录名由平台层给（网页端为空 = 用相对名） */
        PlatExeDir(buf, (int)n);
        strncat(buf, filename, n - strlen(buf) - 1);
        return buf;
    }
    const char* base = NULL;
    const char* sub = NULL;
    if (i == 1)      { base = getenv("APPDATA");      sub = "Canity"; }
    else if (i == 2) { base = getenv("LOCALAPPDATA"); sub = "Canity"; }
    else if (i == 3) { base = getenv("TEMP");         sub = NULL;     }
    /* v3.0：**再补两条** —— 实测从某些启动方式下前四个候选全部返回
       ERROR_ACCESS_DENIED(5)，存档一次都没写成功（g_saveState=2）。
       Documents 和 TEMP 子目录是权限最稳的两个位置。 */
    else if (i == 4) { base = getenv("USERPROFILE");  sub = "Documents\\Canity"; }
    else if (i == 5) { base = getenv("TEMP");         sub = "Canity"; }
    /* RC4 起单 EXE 的默认落点（main.c 也会把它写进 CANITY_DATA_DIR）。
       这里显式保留一份，便于没有嵌入音乐资源、或环境变量被外部清掉的构建。 */
    else             { base = getenv("LOCALAPPDATA"); sub = "Canity\\saves"; }
    if (!base || !*base) base = getenv("TEMP");
    if (!base || !*base) {
        size_t need = strlen(filename) + 1;
        if (n >= need) memcpy(buf, filename, need);
        else if (n) buf[0] = 0;
        return buf;
    }
    if (sub) {
        char dir[MAX_PATH];
        snprintf(dir, sizeof(dir), "%s\\%s", base, sub);
        /* v3.0：sub 里可能带反斜杠（Documents\Canity），逐级建 */
#ifndef CANITY_WEB
        PlatMakeDir(dir);              /* 网页端是空操作 */
#else
        (void)dir;
#endif
        {
            char* slash = strchr(sub, '\\');
            if (slash) {
                char lvl1[MAX_PATH];
                snprintf(lvl1, sizeof(lvl1), "%s\\%.*s", base, (int)(slash - sub), sub);
                PlatMakeDir(lvl1);
            }
        }
        char suffix[32]; snprintf(suffix,sizeof(suffix),"\\%s",filename);
        if(strlen(dir)+strlen(suffix)<n) { strcpy(buf,dir); strcat(buf,suffix); }
    } else {
        snprintf(buf, n, "%s\\%s", base, filename);
    }
    return buf;
}

/* ------------------------------------------------------------------ */
/* 文件读写：直接走 Win32，不经过 stdio                                 */
/* ------------------------------------------------------------------ */
/* fopen 失败只会给一个 NULL：路径拼错、被权限拦、文件名非法，全都长一个样，
   errno 和 GetLastError 还是两套。存档又属于"失败也没人看得见"的那种，
   结果就是玩一整局、重开全没了。
   这里换成 CreateFileA + WriteFile：失败时能拿到确切的 GetLastError，
   并且把结果记到全局，UI 上可以直接告诉玩家"没存上"。 */
int  g_saveState = 0;          /* 0 还没试过  1 成功  2 失败 */
int  g_saveError = 0;          /* 失败时的 GetLastError */
int  g_saveErrAll[SAVE_CAND_COUNT] = {0};  /* 每个候选的失败码，排查用 */
char g_savePath[MAX_PATH] = "";/* 最近一次写入成功的路径 */

/* Compatibility wrappers delegate all byte I/O to the save backend. */
#include "save_format.h"
#include "save_carry.h"

/* Diagnostics never change save state. Prefer the user's explicit data
   directory, then the executable directory, then writable user locations. */
char g_saveLogPath[MAX_PATH + 32] = "";

#ifndef CANITY_WEB
static FILE* SaveDiagOpen(const char* base, const char* child, size_t messageBytes) {
    char dir[MAX_PATH + 32], path[MAX_PATH + 32];
    if (!base || !base[0]) return NULL;
    int n = snprintf(dir, sizeof(dir), "%s%s%s", base,
        child && child[0] ? "/" : "", child ? child : "");
    if (n < 0 || (size_t)n >= sizeof(dir)) return NULL;
    if (child && child[0]) PlatMakeDir(dir);
    size_t length = strlen(dir);
    int separator = length && dir[length - 1] != '/' && dir[length - 1] != '\\';
    n = snprintf(path, sizeof(path), "%s%scanity_plan20_save.log", dir, separator ? "/" : "");
    if (n < 0 || (size_t)n >= sizeof(path)) return NULL;
    FILE* file = fopen(path, "a+b");
    if (!file) return NULL;
    if (fseek(file, 0, SEEK_END)) { fclose(file); return NULL; }
    long bytes = ftell(file);
    if (bytes < 0) { fclose(file); return NULL; }
    if ((size_t)bytes + messageBytes + sizeof(path) + 96 > 256u * 1024u) {
        fclose(file);
        file = fopen(path, "wb");
        if (!file) return NULL;
        bytes = 0;
    }
    if (!bytes) fprintf(file, "CANITY save diagnostics; path=%s\n", path);
    snprintf(g_saveLogPath, sizeof(g_saveLogPath), "%s", path);
    return file;
}
#endif

void SaveDiag(const char* fmt, ...) {
    if (!fmt) return;
    char line[600];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
#ifdef CANITY_WEB
    snprintf(g_saveLogPath, sizeof(g_saveLogPath), "%s", "browser console");
    PlatLog(line);
#else
    char exe[MAX_PATH];
    PlatExeDir(exe, sizeof(exe));
    const char* bases[] = { getenv("CANITY_DATA_DIR"), exe,
        getenv("LOCALAPPDATA"), getenv("APPDATA"), getenv("TEMP") };
    const char* children[] = { "", "", "CanityPlan20", "CanityPlan20", "CanityPlan20" };
    g_saveLogPath[0] = 0;
    for (size_t i = 0; i < sizeof(bases) / sizeof(bases[0]); i++) {
        FILE* file = SaveDiagOpen(bases[i], children[i], strlen(line));
        if (!file) continue;
        int ok = fprintf(file, "%ld %s\n", (long)time(NULL), line) >= 0;
        if (fclose(file)) ok = 0;
        if (ok) return;
        g_saveLogPath[0] = 0;
    }
#endif
}

static long ReadWholeFile(const char* path, void* buf, size_t cap) {
    return SaveBackendRead(path, buf, cap);
}

/* ==================================================================
 * 2026-11-05：**存档分区的序列化入口**
 * ------------------------------------------------------------------
 * 旧格式：文件 = SaveBlob 裸字节（magic = SAVE_MAGIC）
 * 新格式：
 *      [SaveEnvelope 20 字节]           ← Steam 专区认的就是这个头
 *      [payload: 块表 + SC_LEGACY29 块] ← SaveBlob 整体，暂时不动字段
 *
 * 为什么要套信封：steam_zone.c 的 SteamZoneCloudSync 要求文件本身
 * 以 SaveEnvelope 开头，否则直接返回 STEAM_SYNC_ERROR。
 * 以前是上传时临时包一层（ReadLocalEnvelope），现在由存档分区在写盘时封好，
 * 于是「本地文件」和「云端对象」是同一份字节。
 *
 * 为什么不现在拆块：本阶段目标是**建立契约 + 不丢老档**。
 * SaveBlob 整体作为 SC_LEGACY29 一块，第二阶段再逐块迁出。
 * ================================================================ */
#define SAVE_BLOB_MAX   ((int)sizeof(SaveBlob) + 4096)

/* ==================================================================
 * 2026-11-06（v2.4-alpha R9-R11）：**未知块原样保留**
 * ------------------------------------------------------------------
 * 旧行为：写盘只写 SC_LEGACY29，读盘只取它。
 * 于是任何新块（将来拆出来的 SC_SETTINGS / SC_WORLD）只要被旧版本
 * 读一次再存一次就**没了** —— 而"块表支持未知块"只是容器层的能力，
 * 不等于游戏完整读写流程会保留它。这是两件事。
 *
 * 现在的契约：
 *   读 → 把**完整的有序块目录**记下来（未知块数据独立拷贝）
 *   写 → 按原顺序重建；SC_LEGACY29 原位替换；未知块原样 memcpy
 *   首次运行 / 裸档升级 → 没有目录，只写一块
 *
 * 为什么存"全部块"而不是"只存未知块"：
 *   只存未知块会丢掉 SC_LEGACY29 在表里的位置。目前没有消费者依赖
 *   顺序，但**没证明过**——所以按原位替换做，代价只是多记一条表项。
 *
 * 重复 ID：默认 REJECT_AND_KEEP_ORIGINAL —— 不写盘、保留原文件、
 *   生成 .dup-id-<hex>.bak、报明确错误。在处理玩家存档时静默挑一份
 *   等于替玩家做决定。
 * ================================================================ */
static SaveCarryDirectory s_carry;
static int retiredStoryPending;
static char retiredStoryArchive[MAX_PATH+96];
static int            s_saveReadOnly = 0;   /* 读档发现结构异常 → 拒绝改写 */

/* ==================================================================
 * 打包：**唯一的 SaveBlob → 文件字节出口**
 * ------------------------------------------------------------------
 * SaveSettingsOnly 与 SaveGame 保留各自的业务入口（它们改的字段不同），
 * 但序列化/容量计算/封信封只有这一份实现。
 * 原来两处各有一份 static 缓冲 sizeof(SaveBlob)+256 ——
 * 加未知块之后必然不够，而且改一处漏一处就是"设置能存、对局不能存"。
 *
 * 成功返回总字节数，*out 由 malloc 分配（调用方 free）。
 * 失败返回 SAVE_ERR_*（负数）。
 * ================================================================ */
/* A future known extension can be preserved, but cannot be played or rewritten
 * by this executable. This applies to settings-only writes as well. */
static int SaveCarriedSchemasSupported(void) {
    for (int i = 0; i < s_carry.count; i++) {
        if (!SaveChunkSchemaSupported(s_carry.chunks[i].id,s_carry.chunks[i].schema))
            return 0;
    }
    return 1;
}

static int SaveWriteRestriction(void) {
    if (retiredStoryPending) return SAVE_ERR_RETIRED_STORY;
    if (s_saveReadOnly) return s_saveReadOnly < 0 ? s_saveReadOnly : SAVE_ERR_DUP_CHUNK;
    if (!SaveCarriedSchemasSupported()) return SAVE_ERR_SCHEMA;
    return 0;
}

static int SaveFileBytes(const SaveBlob* blob, unsigned char** out) {
    if (!blob || !out) return SAVE_ERR_CAPACITY;
    *out = NULL;
    int restriction = SaveWriteRestriction();
    if (restriction) return restriction;

    int containsLegacy = 0;
    for (int i = 0; i < s_carry.count; i++)
        if (s_carry.chunks[i].id == SC_LEGACY29) containsLegacy = 1;
    int nChunks = s_carry.count + (containsLegacy ? 0 : 1);
    if (nChunks > SAVE_MAX_CHUNKS) return SAVE_ERR_CAPACITY;

    SaveChunkDesc desc[SAVE_MAX_CHUNKS + 1];
    const void*   body[SAVE_MAX_CHUNKS + 1];

    int n = 0;
    int hadLegacy = 0;
    for (int i = 0; i < s_carry.count; i++) {
        desc[n].id     = s_carry.chunks[i].id;
        desc[n].schema = s_carry.chunks[i].schema;
        if (s_carry.chunks[i].id == SC_LEGACY29) {
            /* **原位替换**：位置不变，内容换成当前 SaveBlob */
            desc[n].size = (unsigned int)sizeof(SaveBlob);
            body[n] = (const void*)blob;
            hadLegacy = 1;
        } else {
            desc[n].size = s_carry.chunks[i].size;
            body[n] = s_carry.chunks[i].data;
        }
        n++;
    }
    if (!hadLegacy) {
        /* 首次运行 / 裸档升级：没有原目录，把已知块追加到末尾 */
        desc[n].id = SC_LEGACY29;
        desc[n].schema = 1;
        desc[n].size = (unsigned int)sizeof(SaveBlob);
        body[n] = (const void*)blob;
        n++;
    }

    /* Enforce the same exact on-disk limit as the reader. Unused allocation
       padding must not make a valid file impossible to rewrite. */
    size_t need = sizeof(SaveEnvelope) + SAVE_PAYLOAD_HEAD_SIZE
                + (size_t)n * sizeof(SaveChunkDesc)
                + sizeof(SaveBlob) + (size_t)SaveCarryDirectoryBytes(&s_carry);
    if (need > SAVE_MAX_FILE_BYTES) return SAVE_ERR_CAPACITY;

    unsigned char* buf = (unsigned char*)malloc(need);
    if (!buf) return SAVE_ERR_CAPACITY;

    int pay = SaveContainerPack(desc, body, n, buf + sizeof(SaveEnvelope),
                                (int)(need - sizeof(SaveEnvelope)), NULL);
    if (pay <= 0) { free(buf); return SAVE_ERR_CAPACITY; }

    SaveEnvelope h;
    SaveEnvelopeSeal(&h, buf + sizeof(SaveEnvelope), pay, (unsigned int)time(NULL));
    memcpy(buf, &h, sizeof(h));

    *out = buf;
    return (int)sizeof(SaveEnvelope) + pay;
}

/* 从文件字节里取出 SaveBlob。
   返回 1 = 成功（*isEnvelope = 1 表示是新格式），0 = 不是可识别的存档。
   兼容：没有信封的裸档（SAVE_MAGIC）也认，交给老路径继续处理。
   失败时把具体原因写进 g_saveError。 */
static int ExtractSaveFile(const void* buf, long n, SaveBlob* out, int* isEnvelope,
                           int* payloadLen) {
    if (isEnvelope) *isEnvelope = 0;
    if (payloadLen) *payloadLen = 0;
    /* ==================================================================
     * 2026-11-06（v2.4-rc）：**每次读档都重新判定只读**
     * ------------------------------------------------------------------
     * 原来 s_saveReadOnly 一旦被置 1 就**再也不会清零** ——
     * 玩家只要遇到过一次结构异常的存档，这台机器上就再也存不了档
     * （所有写入都返回 SAVE_ERR_DUP_CHUNK）。
     * 这个标志描述的是"当前载入的这份存档可疑"，所以每次读档都要重算。
     * ================================================================ */
    s_saveReadOnly = 0;
    int status=buf && n>0 && out?SaveValidateStatus(buf,(size_t)n):0;
    if(status!=1) {
        s_saveReadOnly = status<0?status:1;
        g_saveError = status<0?status:SAVE_ERR_PAYLOAD;
        return 0;
    }

    const unsigned char* p = (const unsigned char*)buf;

    /* ---- 新格式：信封 + 块表 ---- */
    if (n > (long)sizeof(SaveEnvelope)) {
        SaveEnvelope h;
        memcpy(&h, p, sizeof(h));
        if (h.magic == SAVE_ENVELOPE_MAGIC) {
            int payLen = (int)(n - (long)sizeof(SaveEnvelope));
            if (!SaveEnvelopeValid(&h, p + sizeof(h), payLen)) {
                g_saveError = SAVE_ERR_PAYLOAD;
                return 0;                                   /* 校验和不对 = 损坏 */
            }

            /* 先捕获完整目录（含未知块），再取已知块 */
            int cap = SaveCarryCapture(&s_carry, p + sizeof(h), payLen);
            if (cap < 0) {
                SaveCarryDirectoryClear(&s_carry);
                s_saveReadOnly = 1;                          /* 拒绝后续改写 */
                g_saveError = cap;
                return 0;
            }

            const void* b = NULL;
            int sz = 0;
            if (!SaveContainerFind(p + sizeof(h), payLen, SC_LEGACY29, &b, &sz) || !b || sz <= 0) {
                SaveCarryDirectoryClear(&s_carry);
                g_saveError = SAVE_ERR_PAYLOAD;
                return 0;
            }
            memset(out, 0, sizeof(*out));
            int copy = (sz < (int)sizeof(*out)) ? sz : (int)sizeof(*out);
            memcpy(out, b, (size_t)copy);
            /* 2026-11-07（B1 / S-04）：**报告真实块长度**，不是 sizeof(SaveBlob)。
               v33 档的 SC_LEGACY29 比当前结构短 16 字节，
               若这里一律返回 sizeof，下游会认为"字段齐全"，
               于是 v34 新增的四项不会被当成"文件里没有"。 */
            if (payloadLen) *payloadLen = sz;
            if (isEnvelope) *isEnvelope = 1;
            g_saveError = 0;
            return 1;
        }
    }

    /* ---- 旧格式：裸 SaveBlob（没有块目录，写盘时按"首次运行"处理） ---- */
    if (n >= (long)sizeof(unsigned int) + (long)sizeof(int)) {
        unsigned int magic = 0;
        memcpy(&magic, p, sizeof(magic));
        if (magic == SAVE_MAGIC) {
            SaveCarryDirectoryClear(&s_carry);
            int copy = ((int)n < (int)sizeof(*out)) ? (int)n : (int)sizeof(*out);
            memset(out, 0, sizeof(*out));
            memcpy(out, p, (size_t)copy);
            if (payloadLen) *payloadLen = copy;
            g_saveError = 0;
            return 1;
        }
    }
    return 0;
}

/* 读一个存档文件并解出 SaveBlob。
   返回值语义和旧的 ReadWholeFile 保持兼容：
     >0  = **逻辑**文件字节数（信封格式返回 sizeof(SaveBlob)，
           裸档返回真实字节数 —— 后面的前缀迁移全靠这个数）
     -1  = 读不到 / 认不出 */
/* ==================================================================
 * 2026-11-07（v2.4.2 / B1）：**取出真正的旧载荷字节**
 * ------------------------------------------------------------------
 * 缺陷（用真实历史存档实测复现）：
 *   v2.3.9（v29）与 v2.4-rc（v30）的存档是 CSAV 信封格式，
 *   而迁移路径原来是：
 *       ReadWholeFile(usedPath, raw, ...);
 *       LoadLegacyBlob(raw, rn, ...);          // 拿整份文件当裸 blob
 *   前 20 字节是信封 + 后面是块表，LoadLegacyBlob 必然解析失败
 *   -> migrated = 0 -> version 归零 -> 走归档拒绝。
 *   玩家表现：**v2.3.9 / v2.4-rc 的存档升级后读不进来**。
 *
 * 为什么 v27 没坏：v2.3.6 写的是裸档，整份文件正好就是 blob。
 * 为什么 v33/v34 没坏：不在 25..30 的迁移区间，走正常信封解码。
 *
 * 本函数把两种格式统一成「旧载荷字节 + 真实长度」：
 *   信封档 -> SC_LEGACY29 块的字节
 *   裸  档 -> 整份文件字节
 * ================================================================== */
static long ExtractLegacyPayload(const char* path, unsigned char* out, long cap,
                                 int* isEnvelope) {
    unsigned char* raw;
    long n;

    if (isEnvelope) *isEnvelope = 0;
    if (!path || !path[0] || !out || cap <= 0) return 0;

    raw = (unsigned char*)malloc(SAVE_MAX_FILE_BYTES);
    if (!raw) return 0;
    n = ReadWholeFile(path, raw, SAVE_MAX_FILE_BYTES);
    if (n <= 0) { free(raw); return 0; }

    /* ---- 信封档：只取 SC_LEGACY29 块 ---- */
    if (n > (long)sizeof(SaveEnvelope)) {
        SaveEnvelope h;
        memcpy(&h, raw, sizeof(h));
        if (h.magic == SAVE_ENVELOPE_MAGIC) {
            int payLen = (int)(n - (long)sizeof(SaveEnvelope));
            const void* b = NULL;
            int sz = 0;
            if (SaveEnvelopeValid(&h, raw + sizeof(h), payLen) &&
                SaveContainerFind(raw + sizeof(h), payLen, SC_LEGACY29, &b, &sz) &&
                b && sz > 0) {
                long copy = ((long)sz < cap) ? (long)sz : cap;
                memcpy(out, b, (size_t)copy);
                if (isEnvelope) *isEnvelope = 1;
                free(raw);
                return copy;
            }
            free(raw);
            return 0;
        }
    }

    /* ---- 裸档 ---- */
    {
        unsigned int magic = 0;
        if (n >= (long)sizeof(magic)) memcpy(&magic, raw, sizeof(magic));
        if (magic == SAVE_MAGIC) {
            long copy = (n < cap) ? n : cap;
            memcpy(out, raw, (size_t)copy);
            free(raw);
            return copy;
        }
    }

    free(raw);
    return 0;
}

/* 最近一次读档的真实载荷长度（S-04：信封档不能报 sizeof） */
static long s_lastPayloadLen = 0;

static long ReadSaveFile(const char* path, SaveBlob* out) {
    if (!path || !out) return -1;
    size_t cap = SAVE_MAX_FILE_BYTES;
    unsigned char* raw = (unsigned char*)malloc(cap);
    if (!raw) return -1;

    long n = ReadWholeFile(path, raw, cap);
    if (n <= 0) { free(raw); return -1; }

    long ret = -1;
    int isEnv = 0;
    int payLen = 0;
    if (ExtractSaveFile(raw, n, out, &isEnv, &payLen)) {
        /* 2026-11-07（B1 / S-04）：返回**真实载荷长度**。
           原来信封档一律返回 sizeof(SaveBlob)，等于宣称"所有字段都在文件里"。
           对 v33 档（载荷比当前结构短 16 字节）这个谎会让 isOldSave 恒假，
           新字段的"缺失默认值"逻辑永远不会触发。
           注：bindings 的重置判据用的是 bindNeed（远小于 v29 载荷），
           所以返回真实长度不会误伤键位表。 */
        ret = (payLen > 0) ? (long)payLen : (long)sizeof(SaveBlob);
        s_lastPayloadLen = ret;
    }
    free(raw);
    return ret;
}

static int SavePathStatus(const char* path) {
    unsigned char* data = malloc(SAVE_MAX_FILE_BYTES);
    if (!data) return 0;
    long length = ReadWholeFile(path, data, SAVE_MAX_FILE_BYTES);
    int valid = length > 0 ? SaveValidateStatus(data,(size_t)length) : 0;
    free(data);
    return valid;
}
static int WriteSaveWithBackup(const char* path,const void* data,size_t length) {
    unsigned char* prior=malloc(SAVE_MAX_FILE_BYTES);
    if(!prior) return SAVE_ERR_CAPACITY;
    long n=ReadWholeFile(path,prior,SAVE_MAX_FILE_BYTES);
    const int status=n>0?SaveValidateStatus(prior,(size_t)n):0;
    /* A file restored while the game is open also deserves the same
       protection as one discovered at startup. Never back it up over
       a healthy previous copy or use another candidate after observing it. */
    if(status==SAVE_ERR_DUP_CHUNK) {
        s_saveReadOnly=status;
        free(prior);return status;
    }
    if(status==1) {
        char backup[MAX_PATH+16];
        snprintf(backup,sizeof backup,"%s.bak",path);
        /* Atomic replacement also keeps the previous .bak intact on failure. */
        int error=SaveBackendWrite(backup,prior,(size_t)n);
        if(error){free(prior);return error;}
    }
    free(prior);
    return SaveBackendWrite(path,data,length);
}

/* ==================================================================
 * 2026-11-06（R12）：测试钩子 —— 原样转发到真实的 static 实现。
 * 存在意义：让 test_runtime 能用**真正的**捕获/重建逻辑做往返测试，
 * 而不是另写一份测试专用的序列化（那样测不到实际代码）。
 * ================================================================ */
/* 仅测试用：复位"只读"标志。
   生产路径里它由 ExtractSaveFile 每次读档重算；
   测试里没有真实读档，所以需要一个显式复位入口。 */
/* 仅测试用：读回"最近一次载入的 blob"。
   LoadSettings 填的就是它；运行时的 worldMap 要到 ContinueRun 才灌回，
   所以验证迁移结果必须看这份数据。 */
const SaveBlob* SaveTestBlob(void) { return &g_save; }

/* 仅测试用：最近一次读档的**真实载荷长度**（S-04 的验收点）。 */
long SaveTestPayloadLen(void) { return s_lastPayloadLen; }

void SaveTestClearReadOnly(void) {
    s_saveReadOnly = 0;
    SaveCarryDirectoryClear(&s_carry);
}

int SaveTestSerialize(const SaveBlob* blob, unsigned char** out) {
    return SaveFileBytes(blob, out);
}
int SaveTestDeserialize(const void* buf, long n, SaveBlob* out) {
    int isEnv = 0;
    int ok = ExtractSaveFile(buf, n, out, &isEnv, NULL);
    return ok ? (isEnv ? 2 : 1) : 0;
}

/* 显示 / 音频 / 键位这些设置项是所有存档共用的，
   单独抽出来，训练场里也能只写设置、不动正式进度。 */
/* 2026-11-16：Vertical Look 开关由 render.c 拥有（默认 0）。 */

static void CopyDisplaySettings(SaveBlob* s) {
    s->resIndex = resIndex;
    s->fullscreen = isFullscreen;
    s->fpsCap = fpsCapIndex;
    s->scale = renderScaleIndex;
    s->dynamicRes = g_save.dynamicRes; /* v45 reserved: preserve historical bytes. */
    s->fov = fovIndex;
    s->vignette = vignetteOn;
    s->showFps = showFps;
    s->hudDetail = hudDetail;
    s->qteHint = qteHint;
    s->pitchLook = pitchLookEnabled ? 1 : 0;   /* v2.4.5-rc1：新功能必须能存住 */
    s->gamma = gammaValue;
    s->sens = mouseSens;
    s->volume = volumeF;
    s->musicVolume = musicVolumeF;
    for (int a = 0; a < BINDING_SLOTS; a++)
        s->bindings[a] = (a < ACT_COUNT) ? g_bindings[a] : 0;
    /* 2026-11-06：在最后一槽写绑定表版本，读档时据此判断要不要补默认键 */
    s->bindings[BINDING_SLOTS - 1] = BINDING_SCHEMA;
    s->lang = g_langPreference;
    s->saveSlot = g_saveSlot;
    int bankCarry,risk;
    LoopBankSavedPreferences(&bankCarry,&risk);
    s->bankRiskPlanPlus1=risk+1;
    s->bankCarryPctSave=bankCarry;
    s->difficultyPlus1=difficulty+1;
}

/* 训练场里 SaveGame 会整份跳过；但设置是在训练场里改的也得存。
   把当前存档读出来（没有就新建一份空档），只覆盖设置字段。 */
static void CaptureSkillRanks(SaveBlob* blob);
static void SaveProfileAndSettings(int saveBank,int saveSkills) {
    SaveBlob tmp = g_save;
    if (tmp.magic != SAVE_MAGIC || tmp.version != SAVE_VERSION ||
        tmp.saveSlot != g_saveSlot) {
        memset(&tmp, 0, sizeof(tmp));
        tmp.magic = SAVE_MAGIC;
        tmp.version = SAVE_VERSION;
        tmp.gameVersion = CANITY_VERSION_NUM;
        tmp.hasRun = 0;
    }
    CopyDisplaySettings(&tmp);
    tmp.protocolProfileSave=protocolProfile;
    if(saveBank) {
        tmp.bankGoldSave=WalletBank();
        tmp.bankHistMaxSave=bankHistMax;
    }
    /* 训练场不写进度，但「通关过」和「无尽已解锁」是跨局记录，
       不能被一次只写设置的存档覆盖掉。 */
    tmp.gameClearedSave = gameCleared;
    if(saveSkills){CaptureSkillRanks(&tmp);tmp.activeKeystone=activeKeystone;}

    char p[MAX_PATH];
    for (int i = 0; i < SAVE_CAND_COUNT; i++) {
        SavePathCand(i, p, sizeof(p));
        /* v2.4-alpha R10：走唯一序列化出口，容量按未知块动态算 */
        unsigned char* wbuf = NULL;
        int wn = SaveFileBytes(&tmp, &wbuf);
        int werr = (wn > 0) ? WriteSaveWithBackup(p, wbuf, (size_t)wn) : wn;
        int wok = (wn > 0) && werr == 0;
        if(!wok)g_saveError=werr;
        if (wbuf) { free(wbuf); wbuf = NULL; }
        SaveDiag("SETTINGS cand[%d]=%s bytes=%d err=%d ok=%d", i, p, wn, werr, wok);
        if (werr==SAVE_ERR_DUP_CHUNK) break;
        if (wok) {
            g_save = tmp;
            g_saveState = 1; SaveBackendUpload(p);
            g_saveError = 0;
            strncpy(g_savePath, p, sizeof(g_savePath) - 1);
            g_savePath[sizeof(g_savePath) - 1] = 0;
            return;
        }
    }
    SaveDiag("SETTINGS FAILED all %d candidates", (int)SAVE_CAND_COUNT);
    g_saveState = 2;
}
static void SaveSettingsOnly(void) { SaveProfileAndSettings(0,0); }
int SaveHubSkills(void) { SaveProfileAndSettings(1,1); return g_saveState==1; }

int SaveRetiredStoryPending(void) { return retiredStoryPending; }
const char* SaveRetiredStoryArchiveName(void) {
    const char *name = retiredStoryArchive;
    for (const char *c = name; *c; c++) if (*c == '/' || *c == 92) name = c + 1;
    return name;
}
int SaveConfirmRetiredStory(void) {
    if(!retiredStoryPending)return 1;
    retiredStoryPending=0;
    SaveSettingsOnly();
    if(g_saveState==1)return 1;
    retiredStoryPending=1;
    return 0;
}

/* 训练/教程退出后，菜单要知道「真正的存档里还有没有一局」。
   直接读 g_save.hasRun，而不是沿用训练局强行置上的 hasSave。 */
int SavePendingThreatTier(void) { return EvolutionPendingTier(&s_carry,g_save.level); }
int SavePendingFloor(void) { return g_save.level; }
int SavePendingStory(void) { return g_save.protocolRunSave.story; }
int SavePendingRole(void) {
    int role=g_save.protocolRunSave.role;
    return role>=0 && role<4?role:0;
}
int SaveHasPendingRun(void) {
    return g_save.hasRun ? 1 : 0;
}

/* Three stable storage regions; serialization must never restore live ranks. */
typedef char save_skill_capacity_check[(SKILL_COUNT <= 41+4+6) ? 1 : -1];
typedef char save_skill_regions_check[(sizeof(g_save.skillRank)/sizeof(int) == 26 &&
    sizeof(g_save.extraSkillRanks)/sizeof(int) == 4 &&
    sizeof(g_save.archetypeRanks)/sizeof(int) >= 11 &&
    sizeof(g_save.metaExpansionRanks)/sizeof(int) == 4 && sizeof(g_save.commonSkillRanks)/sizeof(int) >= SKILL_COUNT-45) ? 1 : -1];
typedef char save_bestiary_regions_check[(sizeof(g_save.bestiaryKnowledge)/sizeof(int) == BESTIARY_LEGACY_VALUES &&
    sizeof(g_save.bestiaryExtraKnowledge)/sizeof(int) == BESTIARY_EXTRA_VALUES) ? 1 : -1];
static void CaptureSkillRanks(SaveBlob* blob) {
    for (int id = 0; id < SKILL_COUNT; id++) {
        int rank = SkillClampRank(id, skillRank[id]);
        if (id < 26) blob->skillRank[id] = rank;
        else if (id < 30) blob->extraSkillRanks[id-26] = rank;
        else if(id<41)blob->archetypeRanks[id-30] = rank;
        else if(id<45)blob->metaExpansionRanks[id-41]=rank;
        else blob->commonSkillRanks[id-45]=rank;
    }
}
static void RestoreSkillRanks(void) {
    for (int id = 0; id < SKILL_COUNT; id++) {
        int rank = id < 26 ? g_save.skillRank[id] :
                   id < 30 ? g_save.extraSkillRanks[id-26] :
                   id < 41 ? g_save.archetypeRanks[id-30] :
                   id < 45 ? g_save.metaExpansionRanks[id-41] : g_save.commonSkillRanks[id-45];
        skillRank[id] = SkillClampRank(id, rank);
    }
    SkillInitOnce();
}

static void CaptureSaveWorld(void) {
    uint64_t sourceVersion=g_save.migratedFromV47;
    int refund=g_save.fuseRefundV47;
    int graduated=g_save.trainingGraduated;
    int legacyDynamicRes=g_save.dynamicRes;
    int archive[4];memcpy(archive,g_save.archivedJumperKnowledge,sizeof(archive));
    memset(&g_save, 0, sizeof(g_save));
    g_save.migratedFromV47=sourceVersion;g_save.fuseRefundV47=refund;
    memcpy(g_save.archivedJumperKnowledge,archive,sizeof(archive));
    g_save.dynamicRes=legacyDynamicRes;
    g_save.trainingGraduated=graduated;g_save.runMadness=RoomThemeMadness();
    g_save.roomEventSpent=roomTheme.spent;
    g_save.restCooldownSave=ShopRestCooldown();g_save.refreshCooldownSave=ShopRefreshCooldown();
    g_save.protocolProfileSave=protocolProfile;
    g_save.protocolRunSave=protocolRun;
    if (playDeadUsed) g_save.protocolRunSave.used|=SAVE_RUN_PLAY_DEAD_USED;
    if (shortcutUsed) g_save.protocolRunSave.used|=SAVE_RUN_SHORTCUT_USED;
    if (runInProgress) g_save.protocolRunSave.used|=CaptureRunPerformance();
    /* The high bits extend the existing wire field without moving v46 data. */
    g_save.protocolRunSave.used |= (unsigned)RunUpgLevel(RUN_UPG_ROLE)<<PROTOCOL_ROLE_RANK_SHIFT;
    g_save.protocolRunSave.threatRaw=ThreatRaw();
    g_save.commonRuntimeMask=HushRuntimeMask();g_save.commonRuntimeFloor=HushRuntimeFloor();
    g_save.magic = SAVE_MAGIC;
    g_save.version = SAVE_VERSION;
    g_save.gameVersion = CANITY_VERSION_NUM;

    CopyDisplaySettings(&g_save);
    g_save.carryGold = carryGold;
    g_save.upgBattery = upgBattery;
    g_save.upgSpeed = upgSpeed;
    g_save.upgQuiet = upgQuiet;
    g_save.upgSanity = upgSanity;
    g_save.upgEco = upgEco;
    g_save.upgRest = upgRest;
    g_save.bestLevel = bestLevel;

    g_save.hasRun = runInProgress;
    if(runInProgress) {
        RoleRuntimeCapture(&g_save.candidateRun.role);
        DailyCandidateCapture(&g_save.candidateRun.daily);
        PrototypeCapture(&g_save.candidateRun.trial);
        EconomyStateExport(&g_save.candidateRun.ledger);
        BalanceGhostCapture(g_save.candidateRun.ghost);
    }
    CaptureV48Tail(&g_save, runInProgress);
    g_save.level = currentLevel;
    g_save.sanity = sanity;
    g_save.battery = battery;
    g_save.stamina = stamina;
    g_save.energy = energy;
    g_save.benchOwnedSave = (unsigned)benchOwned;
    g_save.decorV43=1;memcpy(g_save.cellsV43,cellMeta,sizeof(cellMeta));
    g_save.propCountV43=roomPropCount;memcpy(g_save.propsV43,roomProps,sizeof(roomProps));
    g_save.hatchCountV43=hatchCount;memcpy(g_save.hatchesV43,hatches,sizeof(hatches));
    RoomThemeSaveEvent(&g_save.roomEventKindV43,&g_save.roomEventTimeV43);
    CollectorSaveRun(g_save.collectorRunV44);
    MoneyBagsSave(&g_save.moneyBagPositionsV45[0][0],g_save.moneyBagAmountsV45);
    g_save.collectorBountyV45=CollectorActive()?CollectorBounty():0;
    g_save.collectorPositionV45[0]=CollectorX();g_save.collectorPositionV45[1]=CollectorY();
    g_save.counterKillUsedV45=counterKillUsed?1:0;
    g_save.benchOwnedV42=benchOwned;ShopCaptureServices(g_save.serviceUsesV42);
    RunEconomyCapture(&g_save.rewardFloorV42,&g_save.escapeRewardMaskV42,&g_save.rhythmGoldV42);
    g_save.hideSpotSaveCount = hideSpotCount;
    for (int i = 0; i < 6; i++) g_save.hideSpotSave[i] = hideSpots[i];
    g_save.hiddenInSave = hiddenIn;
    /* v3.3：安全屋每层限一次的标记也要存，否则读档后可以同层再免费充一次 */
    {

        g_save.safeHealLvSave    = ShopSafeHealLv();
        g_save.safeChargeLvSave  = ShopSafeChargeLv();
        g_save.safeStaminaLvSave = ShopSafeStaminaLv();
    }
    /* v3.3：跨局累计的成就计数器 */
    {




        g_save.achFloorsNoLight    = floorsNoLight;
        g_save.achFloorsFlawless   = floorsFlawless;
        g_save.achFloorsPacifist   = floorsPacifist;
        g_save.achFloorsFast       = floorsFast;
        g_save.achMapsExplored     = mapsFullyExplored;
        g_save.achFusesRun         = fusesCollectedRun;
        g_save.achLocksOpened      = locksOpened;
        g_save.achHideCount        = hideCount;
        g_save.achTotalThrown      = totalThrown;
        g_save.achCrankSecondsTotal= crankSecondsTotal;
        g_save.achLowSanitySeconds = lowSanitySeconds;
    }
    /* v3.4 银行 */
    {

        g_save.bankGoldSave    = bankGold;
        g_save.bankHistMaxSave = bankHistMax;
        g_save.runPrincipalSave = carryAtRunStart;
        g_save.carryGoldSave   = carryGold;   /* v6：本局本金 */
    }
    /* v7 第 ㊿ 轮：数组是 runUpgSave[5]，原来只存 4 个 → 第 5 项（扳手）永远丢 */
    for (int i = 0; i < 5; i++) g_save.runUpgSave[i] = RunUpgLevel(i);
    /* v29：第 6 条单独存（数组不能加长，见 save.h 的注释） */
    { 
      g_save.runUpgMinimapSave = RunUpgMapDrainLevel(); }
    g_save.flashlightOn = flashlightOn;
    g_save.posX = posX; g_save.posY = posY;
    g_save.dirX = dirX; g_save.dirY = dirY;
    g_save.exitX = exitX; g_save.exitY = exitY;
    g_save.fusesHeld = fusesHeld;
    g_save.fusesNeeded = fusesNeeded;
    g_save.breakerOpen = breakerOpen;
    g_save.breakerActive = breaker.active;
    g_save.breakerX = breaker.x;
    g_save.breakerY = breaker.y;
    g_save.searchedCount = searchedCount;
    g_save.runTime = runTime;
    g_save.nContainers = containerCount;
    for (int i = 0; i < MAX_CONTAINERS; i++) g_save.cont[i] = containers[i];
    memcpy(g_save.worldMap, worldMap, sizeof(worldMap));
    /* v2.4-rc：房间重放种子也进档 */
    {  
      g_save.roomSeed = roomSeedUsed;
    /* 第 6 轮：记下本档用的是哪套随机序列 —— 读档时按它重放房间 */
    {  g_save.rngVersion = rng_version(); }
    /* 第 2 轮：难度存 difficulty+1 —— 老档缺这个字段读到 0，
       明确表示"没设过 → 用标准"，不会误判成轻松。 */
    {  g_save.difficultyPlus1 = difficulty + 1; }
      g_save.roomCount = RoomCount();
      /* v33：舱门已用状态（位掩码，按**种类**记，不记坐标） */
      {  g_save.hatchUsedMask = HatchUsedMask(); } }
    memcpy(g_save.explored, explored, sizeof(explored));

    /* v6 新增字段 */
    g_save.flares = flares;
    g_save.bottles = bottles;
    g_save.safeActive = safeRoom.active;
    g_save.safeX = safeRoom.x;
    g_save.safeY = safeRoom.y;
    g_save.levelMod = levelMod;
    g_save.modSanityMul = modSanityMul;
    g_save.modSpeedMul = modSpeedMul;
    g_save.themeId = themeId;
    g_save.nThrown = 0;
    for (int i = 0; i < MAX_THROWN; i++) {
        g_save.thr[i] = thrown[i];
        if (thrown[i].active) g_save.nThrown++;
    }
}

static void CaptureDailyProfile(void) {
      int da[15] = {0};
      DailySaveTo(da);
      g_save.dailyGoalId    = da[0];
      g_save.dailyGoalParam = da[1];
      g_save.dailyProgress  = da[2];
      g_save.dailyDone      = da[3];
      g_save.dailyStreak    = da[4];
      g_save.dailyQuestDate = (unsigned)da[5];
      g_save.dailyLastCompletedDate = (unsigned)da[6];
      for (int j=0;j<8;++j) g_save.dailySamples[j] = da[7+j];
}

static void CaptureSaveProgress(void) {
    /* v7 新增：成就系统 */
    for (int i = 0; i < ACH_COUNT; i++) {
        g_save.achUnlocked[i] = g_achievements[i].unlocked;
        g_save.achProgress[i] = g_achievements[i].progress;
    }

    /* v9：投掷物 / 待上缴金币 / 局内技能，以前完全没存 */
    g_save.bricks = bricks;
    g_save.acids = acids;
    g_save.smokeBombs = smokeBombs;
    g_save.carryGold = carryGold;
    g_save.runSkillMask = runSkillMask;
    g_save.lang = g_langPreference;
    g_save.saveSlot = g_saveSlot;
    /* v13：v2.0 新系统 */
    for (int i = 0; i < RELIC_COUNT; i++) g_save.relicOwned[i] = relicOwned[i];
    g_save.relicTotal = relicTotal;
    g_save.dailyMode = dailyMode;
    /* v7：每日任务进度存盘 */
    CaptureDailyProfile();
    { 



      g_save.knockRunSave=knockCountRun; g_save.throwHitRunSave=throwHitCountRun;
      g_save.echoRunSave=echoCellsTotalRun; g_save.dailyEscapeRunSave=dailyEscapeCount;
      g_save.cleanFloorsSave=floorsNoSanityLoss; g_save.wardenFloorsSave=wardenCleanFloors;
      g_save.fullHideSave=fullHideDone; g_save.doubleHuntSave=doubleHuntSeconds;
      g_save.lastRunGoldSave=lastRunGold; g_save.lastRunKeptSave=lastRunKept; g_save.lastRunCaughtSave=lastRunCaught; }
    /* 2026-11-08：26..29 进老字段，30..33 进新字段（v37 追加） */
    /* v37：幽灵流派 30..33 */
    { 
      g_save.shopRefreshFloorSave=shopRefreshFloor; g_save.shopRefreshUsedSave=shopRefreshUsed;
      g_save.contractKindSave=contractKind; g_save.contractLockedSave=shopContractUsed;
      g_save.threatSave=ThreatValue(); }
    BestiarySave(g_save.bestiaryKnowledge);
    BestiarySaveExtra(g_save.bestiaryExtraKnowledge);
    g_save.dailySeed = dailySeed;
    g_save.campaignMode = campaignMode;
    g_save.campaignStage = campaignStage;
    g_save.firePots = firePots;
    g_save.gluePots = gluePots;
    g_save.mirrors = mirrors;
    /* v34：2026-11-06 —— 这三类投掷物以前完全没进档，读档即消失。
       同一处写齐，避免以后再漏一个。 */
    { 
      g_save.echoBolts        = echoBolts;
      g_save.decoys           = decoys;
      g_save.phaseBeacons     = phaseBeacons;
      g_save.jumperSpawnedRun = jumperSpawnedRun; }
    g_save.bankStreak = bankStreak;
    g_save.modBatteryMul = modBatteryMul;
    g_save.modShardMul = modShardMul;
    g_save.modNoiseMul = modNoiseMul;
    /* v11：武器局外成长 */
    for (int i = 0; i < 3; i++) {
        g_save.weaponRank[i] = weaponRank[i];
        g_save.weaponXp[i] = weaponXp[i];
        g_save.weaponAttach[i][0] = weaponAttach[i][0];
        g_save.weaponAttach[i][1] = weaponAttach[i][1];
    }
    for (int i = 0; i < ATTACH_COUNT; i++) g_save.attachOwned[i] = attachOwned[i];
    g_save.curWeapon = curWeapon;
    g_save.runUltimate = runUltimate;

    CaptureSkillRanks(&g_save);
    g_save.cores = cores;
    g_save.activeKeystone = activeKeystone;
    g_save.bestMainScore = bestMainScore;
    g_save.seenMonsters = bestiarySeen;

    /* v8 新增：无尽模式进度 */
    g_save.bestEndlessLevel = bestEndlessLevel;
    g_save.bestEndlessScore = bestEndlessScore;
    g_save.isEndlessRunSaved = isEndlessRun;
    /* v28：通关记录必须持久化，否则重启后 Endless 又从菜单里消失 */
    g_save.gameClearedSave = gameCleared;
}

/* Replace both known extension chunks atomically in the carry directory.
 * Opaque chunks keep their original order/bytes, including future schemas. */
int SaveEvolutionCanPersist(void) {
    int missing = 2, legacy = 0;
    for (int i = 0; i < s_carry.count; i++) {
        if (s_carry.chunks[i].id == SC_LEGACY29)
            legacy = 1;
        if (s_carry.chunks[i].id == SC_EVOLUTION_V1 || s_carry.chunks[i].id == SC_TACTICAL_ITEMS_V1) {
            if (s_carry.chunks[i].schema != 1)
                return 0;
            missing--;
        }
    }
    return s_carry.count + missing + !legacy <= SAVE_MAX_CHUNKS;
}
static int CaptureEvolutionChunks(void) {
    if (!SaveCarriedSchemasSupported()) return 0;
    if (!g_save.hasRun || !runInProgress)
        return 1;
    if (!SaveEvolutionCanPersist()) {
        if (CurrentRunThreatTier() != 0)
            return 0;
        for (int i = 0; i < TOOL_COUNT; i++)
            if (tactical.inventory[i] > 0)
                return 0;
        return 1; /* Retain all 64 old chunks; legacy play remains saveable. */
    }

    unsigned char evo[EVOLUTION_WIRE_BYTES], items[TACTICAL_WIRE_BYTES];
    EvolutionSnapshot snapshot = {currentLevel, CurrentRunThreatTier(), ThreatTierCommittedPlan(),
                                  evolution};
    int sizes[2] = {EvolutionWireEncode(&snapshot, evo, sizeof(evo)),
                    TacticalWireEncode(&tactical, shot, items, sizeof(items))};
    unsigned short ids[2] = {SC_EVOLUTION_V1, SC_TACTICAL_ITEMS_V1};
    const unsigned char *bytes[2] = {evo, items};
    int positions[2] = {-1, -1}, needed = 0;
    for (int k = 0; k < 2; k++) {
        if (sizes[k] <= 0 || !EvolutionChunkValid(ids[k], 1, bytes[k], sizes[k]))
            return 0;
        for (int i = 0; i < s_carry.count; i++)
            if (s_carry.chunks[i].id == ids[k]) {
                if (s_carry.chunks[i].schema != 1)
                    return 0;
                positions[k] = i;
            }
        needed += positions[k] < 0;
    }
    int legacy = 0;
    for (int i = 0; i < s_carry.count; i++)
        legacy |= s_carry.chunks[i].id == SC_LEGACY29;
    if (s_carry.count + needed + !legacy > SAVE_MAX_CHUNKS)
        return 0;
    unsigned char *allocated[2] = {NULL, NULL};
    for (int k = 0; k < 2; k++) {
        allocated[k] = (unsigned char *)malloc((size_t)sizes[k]);
        if (!allocated[k]) {
            free(allocated[0]);
            free(allocated[1]);
            return 0;
        }
        memcpy(allocated[k], bytes[k], (size_t)sizes[k]);
    }
    for (int k = 0; k < 2; k++) {
        int index = positions[k];
        if (index < 0)
            index = s_carry.count++;
        else
            free(s_carry.chunks[index].data);
        s_carry.chunks[index] = (SaveCarryChunk){ids[k], 1, (unsigned)sizes[k], allocated[k]};
    }
    return 1;
}
static int RestoreEvolutionChunks(int tierOnly) {
    int adjustedKeys=0;
    int restored = 0;
    EvolutionSnapshot snapshot;
    for (int i = 0; i < s_carry.count; i++)
        if (s_carry.chunks[i].id == SC_EVOLUTION_V1 && s_carry.chunks[i].schema == 1 &&
            EvolutionWireDecode(&snapshot, s_carry.chunks[i].data, (int)s_carry.chunks[i].size) &&
            snapshot.floor == g_save.level) {
            restored = 1;
            break;
        }
    ThreatTierRestore(restored ? snapshot.floor : g_save.level, restored ? snapshot.tier : 0,
                      restored ? snapshot.plan : 0);
    if (tierOnly)
        return 0;
    EvolutionResetFloor();
    TacticalResetRun();
    if (restored) {
        evolution = snapshot.state;
        for (int i = 0; i < EVO_ACTORS; i++) {
            EvoActor *a = &evolution.actors[i];
            if (a->phase && i >= EVO_LIGHT && i < EVO_LIGHT + 2)
                a->cooldown = fmaxf(a->cooldown, 14);
            int disrupted = (a->flags & 8u) &&
                ((i >= EVO_LIGHT && i < EVO_LIGHT + 2) || i == EVO_WARDEN);
            a->phase = 0;
            a->aux = 0;
            if (!disrupted) a->signal = 0;
        }
        evolution.previousHide = hiddenIn;
        for (int i = 0; i < EVO_ZONES; i++)
            if (evolution.zones[i].ttl > 0 && Blocked(evolution.zones[i].x, evolution.zones[i].y))
                evolution.zones[i].ttl = 0;
    }
    for (int i = 0; i < s_carry.count; i++)
        if (s_carry.chunks[i].id == SC_TACTICAL_ITEMS_V1 && s_carry.chunks[i].schema == 1) {
            TacticalState state;
            Shot flying[MAX_SHOTS];
            if (TacticalWireDecode(&state, flying, s_carry.chunks[i].data, (int)s_carry.chunks[i].size)) {
                tactical = state;
                for (int slot=0;slot<4;slot++) {
                    if (!TacticalQuickKeyConflicts(tactical.key[slot])) continue;
                    tactical.key[slot]=0;
                    adjustedKeys=1;
                }
                for (int k = 0; k < 2; k++)
                    if (tactical.acoustic[k].ttl > 0 &&
                        Blocked(tactical.acoustic[k].x, tactical.acoustic[k].y))
                        tactical.acoustic[k].ttl = 0;
                for (int k = 0; k < MAX_SHOTS; k++)
                    if (flying[k].active && !Blocked(flying[k].x, flying[k].y))
                        shot[k] = flying[k];
            }
            break;
        }
    SpritesSetEvolutionTier(CurrentRunThreatTier());
    return adjustedKeys;
}

static int captureStoryEntry;

static int StoryCheckpointIndex(void) {
    for (int i=0;i<s_carry.count;i++) if (s_carry.chunks[i].id==SC_PROTOCOL_CHECKPOINT) return i;
    return -1;
}
static int CaptureStoryEntry(void) {
    int i=StoryCheckpointIndex();
    unsigned char *bytes=malloc(sizeof g_save);
    if (!bytes) return 0;
    if (i<0) {
        int legacy=0;
        for (int n=0;n<s_carry.count;n++) legacy|=s_carry.chunks[n].id==SC_LEGACY29;
        if (s_carry.count+!legacy>=SAVE_MAX_CHUNKS) {free(bytes);return 0;}
        i=s_carry.count++;
    } else free(s_carry.chunks[i].data);
    memcpy(bytes,&g_save,sizeof g_save);
    s_carry.chunks[i]=(SaveCarryChunk){SC_PROTOCOL_CHECKPOINT,1,sizeof g_save,bytes};
    return 1;
}

static int FloorRulesIndex(void) {
    for (int i = 0; i < s_carry.count; i++)
        if (s_carry.chunks[i].id == SC_FLOOR_RULES) return i;
    return -1;
}

static int CaptureFloorRules(void) {
    if (!g_save.hasRun || !runInProgress) return 1;
    int index = FloorRulesIndex();
    float budget = FlareHealBudgetLeft();
    if (index < 0) {
        if (budget == FLARE_HEAL_FLOOR_BUDGET) return 1;
        int hasLegacy = 0;
        for (int i = 0; i < s_carry.count; i++)
            hasLegacy |= s_carry.chunks[i].id == SC_LEGACY29;
        if (s_carry.count + !hasLegacy >= SAVE_MAX_CHUNKS) return 0;
    } else if (s_carry.chunks[index].schema != 1) {
        return 0;
    }

    unsigned char *bytes = malloc(SAVE_FLOOR_RULES_BYTES);
    if (!bytes) return 0;
    bytes[0] = 0; /* Older builds must not reinterpret a V1 event. */
    memcpy(bytes + 1, &budget, sizeof budget);
    if (index < 0) index = s_carry.count++;
    else free(s_carry.chunks[index].data);
    s_carry.chunks[index] = (SaveCarryChunk){SC_FLOOR_RULES, 1, SAVE_FLOOR_RULES_BYTES, bytes};
    return 1;
}

static void RestoreFloorRules(int fromCheckpoint) {
    EventResetRun();
    FlareHealReset();
    if (fromCheckpoint) return; /* Story checkpoints capture a fresh chapter. */
    int index = FloorRulesIndex();
    if (index < 0) return;
    const SaveCarryChunk *chunk = &s_carry.chunks[index];
    if (chunk->schema != 1 || chunk->size != SAVE_FLOOR_RULES_BYTES) return;
    float budget;
    memcpy(&budget, chunk->data + 1, sizeof budget);
    FlareHealRestoreBudget(budget);
}

typedef struct {
    int floor, searched, catches, floorCatches, bounties, mimics, hiding, selected;
    float elapsed, wrench, calibration;
    ShopStockSnapshot shop;
    int ultimateUsed;
    unsigned modifiersSeen;
    float ghostStill, echoTime, echoX, echoY;
    StatusFx effects[FX_COUNT];
    SmokeCloud smoke[MAX_SMOKE];
    GlueZone glue[MAX_GLUE];
    struct {
        float x, y, remaining;
        int kind;
    } echo[ECHO_MARK_MAX];
    int wardenCaught,wardenClean,echoCells;
    WardenSnapshot wardenSnapshot;
    Mimic floorMimics[MIM_MAX];
    PursuitCredit pursuit[MON_HUNTER_MAX+LIGHTBEAST_MAX];
    unsigned bestiaryFloorMask;
    StatusFx hunterSlow;
    StoryTrial storyTrial;
    float scavengerQuiet;
    int sprintExhausted;
} SaveRunProgress;

static int RunProgressIndex(void) {
    for(int i=0;i<s_carry.count;i++)if(s_carry.chunks[i].id==SC_RUN_PROGRESS)return i;
    return -1;
}

static int CaptureRunProgress(void) {
    int index=RunProgressIndex();
    if(!g_save.hasRun || !runInProgress) {
        if(index>=0){
            free(s_carry.chunks[index].data);
            --s_carry.count;
            memmove(s_carry.chunks+index,s_carry.chunks+index+1,
                    (size_t)(s_carry.count-index)*sizeof(s_carry.chunks[0]));
        }
        return 1;
    }
    if(index<0 && s_carry.count>=SAVE_MAX_CHUNKS-1)return 0;
    SaveRunProgress progress={
        .floor=currentLevel,.searched=runSearched,.catches=CatchCountThisRun(),
        .floorCatches=CatchCountThisFloor(),.bounties=bountyRecovered,.mimics=mimicsEscapedThisRun,
        .hiding=hideStreak,.selected=throwSelected,.elapsed=floorTime,.wrench=wrenchCd,
        .calibration=calibCooldown,.ultimateUsed=ultUsed,.modifiersSeen=modsSeenMask
    };
    ShopCaptureStock(&progress.shop);
    for(int i=0;i<mimicCount && i<MIM_MAX;i++)progress.floorMimics[i]=mimics[i];
    RunEconomyCapturePursuit(progress.pursuit);
    progress.bestiaryFloorMask=BestiaryFloorMask(currentLevel);
    progress.storyTrial=ProtocolCaptureTrial();
    progress.scavengerQuiet=ScavengerQuietTime();
    progress.sprintExhausted=PlayerSprintExhausted();
    WardenCapture(&progress.wardenSnapshot);
    progress.wardenCaught=WardenCaughtOnFloor();
    progress.wardenClean=wardenCleanFloors;
    progress.echoCells=echoCellsTotalRun;
    progress.ghostStill=ghostStillT;
    progress.echoTime=echoScanT;
    progress.echoX=echoScanX;
    progress.echoY=echoScanY;
    memcpy(progress.smoke,smokes,sizeof smokes);
    memcpy(progress.glue,glues,sizeof glues);
    for(int i=0;i<FX_COUNT;i++)
        progress.effects[i]=FxSnapshot(i,0);
    progress.hunterSlow=FxSnapshot(FX_SLOW,1);
    for(int i=0;i<ECHO_MARK_MAX;i++)if(echoMarkActive[i]) {
        progress.echo[i].x=echoMarkX[i];
        progress.echo[i].y=echoMarkY[i];
        progress.echo[i].remaining=echoMarkT[i];
        progress.echo[i].kind=echoMarkKind[i];
    }
    unsigned char *bytes=malloc(sizeof progress);
    if(!bytes)return 0;
    memcpy(bytes,&progress,sizeof progress);
    if(index<0)index=s_carry.count++;
    else free(s_carry.chunks[index].data);
    s_carry.chunks[index]=(SaveCarryChunk){SC_RUN_PROGRESS,1,sizeof progress,bytes};
    return 1;
}

static int SavedFloorPosition(float x,float y) {
    return x>=0 && x<MAP_WIDTH && y>=0 && y<MAP_HEIGHT;
}

static void RestoreRunProgress(int fromCheckpoint) {
    int index=RunProgressIndex();
    SaveRunProgress progress={0};
    if(!fromCheckpoint && index>=0){
        const SaveCarryChunk *chunk=&s_carry.chunks[index];
        if(chunk->schema==1 && (chunk->size==offsetof(SaveRunProgress,ultimateUsed)
                              || chunk->size==offsetof(SaveRunProgress,bestiaryFloorMask)
                              || chunk->size==offsetof(SaveRunProgress,hunterSlow)
                              || chunk->size==offsetof(SaveRunProgress,storyTrial)
                              || chunk->size==offsetof(SaveRunProgress,scavengerQuiet)
                              || chunk->size==offsetof(SaveRunProgress,sprintExhausted)
                              || chunk->size==sizeof progress))
            memcpy(&progress,chunk->data,chunk->size);
    }
    PlayerRestoreSprintExhaustion(progress.floor==currentLevel && progress.sprintExhausted==1);
    wardenCleanFloors=progress.wardenClean<0?0:progress.wardenClean;
    echoCellsTotalRun=progress.echoCells<0?0:progress.echoCells;
    runSearched=progress.searched<0?0:progress.searched;
    bountyRecovered=progress.bounties<0?0:progress.bounties;
    mimicsEscapedThisRun=progress.mimics<0?0:progress.mimics>MIM_MAX?MIM_MAX:progress.mimics;
    CatchCountRestore(progress.catches,progress.floor==currentLevel?progress.floorCatches:0);
    MimicReset();
    for(int i=0;i<MIM_MAX;i++) {
        Mimic actor=progress.floorMimics[i];
        int slot=actor.containerIdx;
        if(progress.floor!=currentLevel || actor.state<MIM_DISGUISED || actor.state>MIM_ANGRY ||
           slot<0 || slot>=containerCount || !containers[slot].mimicHost ||
           !SavedFloorPosition(actor.x,actor.y) || Blocked(actor.x,actor.y) ||
           !(actor.timer>=0 && isfinite(actor.timer) && actor.stun>=0 && isfinite(actor.stun) &&
             actor.hideTime>=0 && isfinite(actor.hideTime) && isfinite(actor.breathPh) && isfinite(actor.noiseT)))
            continue;
        Mimic *restored=&mimics[mimicCount++];
        *restored=actor;
        containers[slot].active=actor.state!=MIM_ANGRY;
    }
    for(int i=0;i<containerCount;i++) {
        if(!containers[i].mimicHost)continue;
        int found=0;
        for(int j=0;j<mimicCount;j++)if(mimics[j].containerIdx==i)found=1;
        if(found)continue;
        if(mimicCount==MIM_MAX){containers[i].mimicHost=0;continue;}
        containers[i].active=1;
        mimics[mimicCount++]=(Mimic){.state=MIM_DISGUISED,.x=containers[i].x,
            .y=containers[i].y,.containerIdx=i};
    }
    ScavengerRestoreQuietTime(progress.floor==currentLevel ? progress.scavengerQuiet : 0.0f);
    hideStreak=0;floorTime=0;wrenchCd=0;ghostStillT=0;
    echoScanT=0;
    EchoMarksReset();
    memset(smokes,0,sizeof smokes);
    memset(glues,0,sizeof glues);
    ultUsed=!!progress.ultimateUsed;ultTimer=0;ultKind=-1;
    modsSeenMask=progress.modifiersSeen&((1u<<MOD_COUNT)-1u);
    modsSeenCount=0;
    for(int id=0;id<MOD_COUNT;id++)if(modsSeenMask&(1u<<id))modsSeenCount++;
    ShopRestoreStock(&progress.shop,currentLevel);
    if(progress.floor!=currentLevel || !WardenRestore(&progress.wardenSnapshot)){
        if(breakerOpen)WardenSpawnIfPowered();
    }
    if(progress.floor!=currentLevel)return;
    WardenRestoreCatch(progress.wardenCaught);
    ProtocolRestoreTrial(&progress.storyTrial);
    BestiaryRestoreFloorMask(currentLevel,progress.bestiaryFloorMask);
    RunEconomyRestorePursuit(progress.pursuit);
    if(progress.ghostStill>0 && progress.ghostStill<=100)ghostStillT=progress.ghostStill;
    if(progress.echoTime>0 && progress.echoTime<=6 && SavedFloorPosition(progress.echoX,progress.echoY)) {
        echoScanT=progress.echoTime;
        echoScanX=progress.echoX;
        echoScanY=progress.echoY;
    }
    for(int i=0;i<FX_COUNT;i++) {
        const StatusFx *effect=&progress.effects[i];
        if(effect->strength>0 && effect->strength<=1 && effect->remain>0 && effect->remain<=300)
            ApplyFx(i,effect->strength,effect->remain);
    }
    if(progress.hunterSlow.strength>0 && progress.hunterSlow.strength<=1 &&
       progress.hunterSlow.remain>0 && progress.hunterSlow.remain<=300)
        ApplyHunterSlow(progress.hunterSlow.strength,progress.hunterSlow.remain);
    for(int i=0;i<MAX_SMOKE;i++) {
        const SmokeCloud *cloud=&progress.smoke[i];
        if(cloud->active==1 && cloud->life>0 && cloud->life<=SMOKE_LIFE &&
           SavedFloorPosition(cloud->x,cloud->y))
            smokes[i]=*cloud;
    }
    for(int i=0;i<MAX_GLUE;i++) {
        const GlueZone *zone=&progress.glue[i];
        if(zone->active==1 && zone->life>0 && zone->life<=GLUE_LIFE &&
           SavedFloorPosition(zone->x,zone->y))
            glues[i]=*zone;
    }
    for(int i=0;i<ECHO_MARK_MAX;i++) {
        if(!(progress.echo[i].remaining>0 && progress.echo[i].remaining<=30 &&
             progress.echo[i].kind>=0 && progress.echo[i].kind<=3 &&
             SavedFloorPosition(progress.echo[i].x,progress.echo[i].y))) continue;
        echoMarkActive[i]=1;
        echoMarkKind[i]=progress.echo[i].kind;
        echoMarkT[i]=progress.echo[i].remaining;
        echoMarkX[i]=progress.echo[i].x;
        echoMarkY[i]=progress.echo[i].y;
    }
    if(progress.selected>=0 && progress.selected<ITEM_SLOT_COUNT)throwSelected=progress.selected;
    hideStreak=progress.hiding<0?0:progress.hiding;
    if(isfinite(progress.elapsed) && progress.elapsed>0)floorTime=progress.elapsed;
    if(isfinite(progress.wrench) && progress.wrench>0)wrenchCd=fminf(progress.wrench,300);
    if(isfinite(progress.calibration) && progress.calibration>0)calibCooldown=fminf(progress.calibration,300);
}

static int CaptureEvents(void) {
    if (!g_save.hasRun || !runInProgress) return 1;
    int index=-1, legacy=0;
    for(int i=0;i<s_carry.count;i++) {
        if(s_carry.chunks[i].id==SC_EVENT_V1) index=i;
        if(s_carry.chunks[i].id==SC_LEGACY29) legacy=1;
    }
    unsigned char bytes[EVENT_WIRE_BYTES];
    if (!EventWireEncode(bytes)) {
        if (levelEvent >= 0 || eventBonus != 0) return 0;
        if (index >= 0) {
            free(s_carry.chunks[index].data);
            --s_carry.count;
            memmove(&s_carry.chunks[index], &s_carry.chunks[index + 1],
                    (size_t)(s_carry.count - index) * sizeof(s_carry.chunks[0]));
        }
        return 1;
    }
    if(index<0 && s_carry.count+!legacy>=SAVE_MAX_CHUNKS) return levelEvent<0 && eventBonus==0;
    unsigned char *copy=malloc(sizeof bytes);
    if(!copy)return 0;
    memcpy(copy,bytes,sizeof bytes);
    if(index<0)index=s_carry.count++;
    else free(s_carry.chunks[index].data);
    s_carry.chunks[index]=(SaveCarryChunk){SC_EVENT_V1,1,sizeof bytes,copy};
    return 1;
}

static void RestoreEvents(int fromCheckpoint) {
    if(fromCheckpoint || trainingMode || campaignMode || dailyMode || protocolRun.story) return;
    for(int i=0;i<s_carry.count;i++) {
        const SaveCarryChunk *chunk=&s_carry.chunks[i];
        if(chunk->id!=SC_EVENT_V1 || chunk->schema!=1)continue;
        if(EventWireRestore(chunk->data,(int)chunk->size,currentLevel)) EventPlaceFloor();
        return;
    }
}

static int CaptureBountyRecovery(void) {
    int index=-1,legacy=0;
    for(int i=0;i<s_carry.count;i++) {
        if(s_carry.chunks[i].id==SC_BOUNTY_RECOVERY)index=i;
        if(s_carry.chunks[i].id==SC_LEGACY29)legacy=1;
    }
    int values[2+MAX_MONEYBAG]={0};
    int active=g_save.hasRun && runInProgress;
    if(active) {
        values[0]=currentLevel;
        values[1]=CollectorRecoveredEncounter();
        MoneyBagsCaptureBounty(values+2);
    }
    int needed=values[1]!=0;
    for(int i=0;i<MAX_MONEYBAG;i++)needed|=values[i+2]!=0;
    if(!needed) {
        if(index>=0) {
            free(s_carry.chunks[index].data);
            --s_carry.count;
            memmove(s_carry.chunks+index,s_carry.chunks+index+1,
                    (size_t)(s_carry.count-index)*sizeof(s_carry.chunks[0]));
        }
        return 1;
    }
    if(index<0 && s_carry.count+!legacy>=SAVE_MAX_CHUNKS)return 0;
    unsigned char *bytes=malloc(sizeof values);
    if(!bytes)return 0;
    memcpy(bytes,values,sizeof values);
    if(index<0)index=s_carry.count++;
    else free(s_carry.chunks[index].data);
    s_carry.chunks[index]=(SaveCarryChunk){SC_BOUNTY_RECOVERY,1,sizeof values,bytes};
    return 1;
}

static void RestoreBountyRecovery(int fromCheckpoint) {
    if(fromCheckpoint)return;
    for(int i=0;i<s_carry.count;i++) {
        const SaveCarryChunk *chunk=&s_carry.chunks[i];
        if(chunk->id!=SC_BOUNTY_RECOVERY || chunk->schema!=1 || chunk->size!=SAVE_BOUNTY_RECOVERY_BYTES)continue;
        int values[2+MAX_MONEYBAG];
        memcpy(values,chunk->data,sizeof values);
        if(values[0]!=currentLevel)return;
        CollectorRestoreRecoveredEncounter(values[1]);
        MoneyBagsRestoreBounty(values+2);
        return;
    }
}

static int CandidateRunValid(const SaveBlob *b);
static void WriteSaveCandidates(void) {
    if(!CaptureEvolutionChunks()){g_saveState=2;g_saveError=SaveCarriedSchemasSupported()?SAVE_ERR_CAPACITY:SAVE_ERR_PAYLOAD;return;}
    if (!CaptureFloorRules() || !CaptureRunProgress() || !CaptureEvents() || !CaptureBountyRecovery() ||
        (captureStoryEntry && !CaptureStoryEntry())) {
        g_saveState=2;g_saveError=SAVE_ERR_CAPACITY;return;
    }
    /* 逐个候选试写，第一个成功的就用它 */
    char p[MAX_PATH];
    int firstErr = 0;
    for (int i = 0; i < SAVE_CAND_COUNT; i++) {
        SavePathCand(i, p, sizeof(p));
        /* v2.4-alpha R10：同一个出口；失败返回 SAVE_ERR_*（负数），
           这里映射成一个非 0 值给下面的错误累积逻辑。 */
        unsigned char* wbuf2 = NULL;
        int wn2 = SaveFileBytes(&g_save, &wbuf2);
        int err;
        if (wn2 > 0) {
            err = WriteSaveWithBackup(p, wbuf2, (size_t)wn2);
        } else {
            err = wn2;
            g_saveError = wn2;
        }
        if (wbuf2) { free(wbuf2); wbuf2 = NULL; }
        if (err == 0) {
            g_saveState = 1; SaveBackendUpload(p);
            g_saveError = 0;
            strncpy(g_savePath, p, sizeof(g_savePath) - 1);
            g_savePath[sizeof(g_savePath) - 1] = 0;
            return;
        }
        if (i == 0 || err==SAVE_ERR_DUP_CHUNK) firstErr = err;
        g_saveErrAll[i] = err;
        SaveDiag("PROGRESS cand[%d]=%s bytes=%d err=%d", i, p, wn2, err);
        if (err==SAVE_ERR_DUP_CHUNK) break;
    }
    /* 一个都写不进去：记下 exe 目录那次的错误码 + 路径，UI 会显示出来 */
    SaveDiag("PROGRESS FAILED all %d candidates firstErr=%d", (int)SAVE_CAND_COUNT, firstErr);
    g_saveState = 2;
    g_saveError = firstErr;
    SavePathCand(0, p, sizeof(p));
    strncpy(g_savePath, p, sizeof(g_savePath) - 1);
    g_savePath[sizeof(g_savePath) - 1] = 0;
}

int SaveInventoryOrder(void) {
    int index=-1,legacy=0;
    for (int i=0;i<s_carry.count;i++) {
        if(s_carry.chunks[i].id==SC_INVENTORY_ORDER) index=i;
        if(s_carry.chunks[i].id==SC_LEGACY29) legacy=1;
    }
    if (index>=0 && s_carry.chunks[index].schema!=1) return 0;
    int reserve=(!legacy)+2;
    for (int i=0;i<s_carry.count;i++)
        if (s_carry.chunks[i].id==SC_EVOLUTION_V1 || s_carry.chunks[i].id==SC_TACTICAL_ITEMS_V1) reserve--;
    if(index<0 && s_carry.count+reserve>=SAVE_MAX_CHUNKS) return 0;
    unsigned char *order=malloc(ITEM_SLOT_COUNT);
    if (!order)return 0;
    InventoryOrderSave(order);
    if (index<0) index=s_carry.count++;
    else free(s_carry.chunks[index].data);
    s_carry.chunks[index]=(SaveCarryChunk){SC_INVENTORY_ORDER,1,ITEM_SLOT_COUNT,order};
    SaveGame();
    return g_saveState!=2;
}

void SaveGame(void) {
    if(BankSettlementStaging())return;
    int restriction = SaveWriteRestriction();
    if (restriction) {
        g_saveState = 2;
        g_saveError = restriction;
        return;
    }
    /* 训练场不是正式进度：写进去的话 Continue 会读出一张走廊图。
       但设置项仍然要落盘，否则在教程里改完设置重开就白改了。 */
    if (trainingMode || (currentState==STATE_GAMEOVER && protocolRun.story && !gameWon)) {
        SaveSettingsOnly();
        return;
    }
    /* ==================================================================
     * v28：**在菜单里改设置时，别用空的世界覆盖掉 Continue**
     * ------------------------------------------------------------------
     * SaveGame 会把「运行时世界」整份序列化。但启动后如果玩家还没点
     * Continue，运行时世界根本没加载（currentLevel/地图都是初值），
     * 在菜单里改一下语言、买个技能也会走到这里 —— 原来就会写出一份
     * hasRun=0、地图全空的存档，把可继续的进度毁掉。
     *
     * 结构体里从 hasRun 到 thr[] 正好是**连续的一整段进度字段**，
     * 所以没有活动对局时把这一段从上一份 blob 原样搬回来即可；
     * 大厅/银行/成就/设置仍然按当前运行时写。
     * ================================================================ */
    SaveBlob prev = g_save;
    int keepPendingRun =
        (!runInProgress && prev.magic == SAVE_MAGIC && prev.hasRun &&
         prev.saveSlot == g_saveSlot &&   /* 刚切换存档槽时不要把旧槽的进度带过来 */
         currentState != STATE_PLAYING && currentState != STATE_PAUSED &&
         currentState != STATE_GAMEOVER);
    if (keepPendingRun) {
        /* A cold hub has not restored the world yet. Keep the complete pending
           checkpoint (including unknown chunks) and overlay only profile data
           that the menu actually loads or may change. Never recapture a world
           from menu defaults, even for an otherwise harmless settings change. */
        CopyDisplaySettings(&g_save);
        g_save.difficultyPlus1=difficulty+1;
        g_save.bankGoldSave=WalletBank();
        g_save.bankHistMaxSave=bankHistMax;
        g_save.protocolProfileSave=protocolProfile;
        g_save.cores=cores; g_save.activeKeystone=activeKeystone;
        g_save.gameClearedSave=gameCleared;
        CaptureSkillRanks(&g_save);
        BestiarySave(g_save.bestiaryKnowledge); BestiarySaveExtra(g_save.bestiaryExtraKnowledge);
        g_save.seenMonsters=bestiarySeen;
        for (int i=0;i<ACH_COUNT;i++) {
            g_save.achUnlocked[i]=g_achievements[i].unlocked;
            g_save.achProgress[i]=g_achievements[i].progress;
        }
        CaptureDailyProfile();
    } else {
        CaptureSaveWorld();
        CaptureSaveProgress();
    }
    if(!CandidateRunValid(&g_save)){
        g_save=prev;g_saveState=2;g_saveError=SAVE_ERR_CANDIDATE;return;
    }
    WriteSaveCandidates();
    if(g_saveState!=1 && g_saveError)g_save=prev;
}

void SaveStoryEntry(void) {
    captureStoryEntry=1;
    SaveGame();
    captureStoryEntry=0;
}

int SaveRetryStory(void) {
    int i=StoryCheckpointIndex();
    if (!ProtocolPeacefulStory() || i<0 || s_carry.chunks[i].schema!=1) return 0;
    const SaveCarryChunk *chunk=&s_carry.chunks[i];
    int legacy46=chunk->size==offsetof(SaveBlob,migratedFromV47) && g_save.migratedFromV47==46;
    int legacy47=chunk->size==offsetof(SaveBlob,v48);
    if(!legacy46 && !legacy47 && chunk->size!=sizeof g_save) return 0;
    SaveBlob entry={0};
    memcpy(&entry,chunk->data,chunk->size);
    if((legacy46 && entry.version==46) || (legacy47 && entry.version==47)) entry.version=SAVE_VERSION;
    if (entry.magic!=SAVE_MAGIC || entry.version!=SAVE_VERSION || !entry.hasRun ||
        entry.saveSlot!=g_saveSlot || !(entry.protocolRunSave.flags&PROTOCOL_MISSIONS) ||
        entry.protocolRunSave.story!=protocolRun.story) return 0;

    /* Retry restores the run. Profile grants and the player's settings remain committed. */
    memcpy(&g_save.hasRun,&entry.hasRun,offsetof(SaveBlob,hudDetail)-offsetof(SaveBlob,hasRun));
    memcpy(&g_save.roomSeed,&entry.roomSeed,offsetof(SaveBlob,rngVersion)+sizeof(int)-offsetof(SaveBlob,roomSeed));
    memcpy(&g_save.roomEventSpent,&entry.roomEventSpent,offsetof(SaveBlob,protocolProfileSave)-offsetof(SaveBlob,roomEventSpent));
    g_save.candidateRun=entry.candidateRun;
    g_save.v48=entry.v48;
    g_save.threatSave=entry.threatSave;
    g_save.isEndlessRunSaved=0;
    g_save.campaignMode=0;
    g_save.bankGoldSave=WalletBank();
    g_save.bankHistMaxSave=bankHistMax;
    ContinueSavedRun(1);
    ThreatTierRestore(currentLevel,ProtocolTier(0),0);
    CommitThreatTierForFloor(currentLevel);
    EvolutionResetFloor();
    TacticalResetFloor();
    SaveGame();
    return 1;
}

/* v3.2：选择「最近保存过」的存档槽。
   原来 g_saveSlot 永远从 0 开始，玩家在槽 2 里改的设置/进度
   重启后会去读槽 0，看起来就是「设置没保存」。
   这里扫一遍 3 个槽的主档和 .bak，取修改时间最新的那个。 */
/* 2026-11-06（R4）：修改时间改走平台层（桌面 GetFileAttributesExA，
   网页端 localStorage 里的时间戳）。返回秒，0 = 取不到。 */
static double PathWriteTime(const char* path) {
    return PlatFileTime(path);
}

/* A duplicate in an old backup is corruption, not a reason to hide a
   healthy primary. Other protected backups (e.g. newer format) stay visible. */
static int SaveBackupProtectedWithValidPrimary(int status) {
    return status != SAVE_ERR_DUP_CHUNK && SaveStatusProtected(status);
}

static int FindNewestSaveSlot(const int recovery[SAVE_SLOTS]) {
    int oldSlot = g_saveSlot;
    double bestTime = 0.0;
    int bestSlot = SaveBackendReadSlotChoice(&bestTime);
    if (bestSlot >= 0 && recovery[bestSlot]) { bestSlot = -1; bestTime = 0.0; }
    for (int slot = 0; slot < SAVE_SLOTS; slot++) {
        if (recovery[slot]) continue;
        g_saveSlot = slot;
        for (int i = 0; i < SAVE_CAND_COUNT; i++) {
            char p[MAX_PATH];
            SavePathCand(i, p, sizeof(p));
            for (int bak = 0; bak < 2; bak++) {
                char path[MAX_PATH];
                if (bak) { if(strlen(p)+4>=sizeof(path)) continue; strcpy(path,p); strcat(path,".bak"); }
                else     snprintf(path, sizeof(path), "%s", p);
                double ft = PathWriteTime(path);
                if (ft <= 0.0) continue;
                if (bestSlot >= 0 && slot!=bestSlot && SavePathStatus(path)!=1) continue;
                if (bestSlot < 0 || ft > bestTime) {
                    /* With a healthy primary, neither an old nor an unreadable
                       backup may choose this slot. Keep protected versions visible. */
                    if (bak && SavePathStatus(p)==1 && !SaveBackupProtectedWithValidPrimary(SavePathStatus(path))) continue;
                    bestSlot = slot;
                    bestTime = ft;
                }
            }
        }
    }

    g_saveSlot = (bestSlot >= 0) ? bestSlot : oldSlot;
    return bestSlot;
}

/* 只读设置（启动时），返回是否还有可继续的进度 */
/* ===== v6 **银行状态恢复（LoadSettings / ContinueRun 共用）** =====
   原来只在 ContinueRun 里恢复，但 SaveGame 无条件写 bankGold 等字段。
   后果：启动后不进 Continue（直接看 BANK 页、改设置、或关窗口）就触发
        SaveGame，把存款覆盖成 0 —— 玩家全部存款静默消失。
   现在启动读设置时也恢复，写回去的值就是对的。 */
static void RestoreBankFromSave(void) {

    int rawGold = g_save.bankGoldSave;
    int rawHist = g_save.bankHistMaxSave;
    int rawPct  = g_save.bankCarryPctSave;

    bankGold     = rawGold > 0 ? rawGold : 0;
    bankHistMax  = rawHist > 0 ? rawHist : 1;
    bankCarryPct = rawPct;
    bankRiskPlan=g_save.bankRiskPlanPlus1>=1 && g_save.bankRiskPlanPlus1<=4?g_save.bankRiskPlanPlus1-1:1;

    /* Supported profiles store an explicit carry choice: zero means zero. */
    if (bankCarryPct < 0) bankCarryPct = 0;
    if (bankCarryPct >= BANK_CARRY_STEPS) bankCarryPct = BANK_CARRY_STEPS - 1;
    if (bankHistMax < bankGold) bankHistMax = bankGold;
    if (bankHistMax < 1) bankHistMax = 1;

    /* v6：本局本金 —— 老档没有这个字段（读出 0），此时按当前金币兜底，
       保证 profit = carryGold - carryGold 不会把全部余额当成利润。 */
    carryGold = g_save.carryGoldSave;
    carryAtRunStart = g_save.runPrincipalSave;
    /* v7 第 65 轮：**这里原来是一句自比较**
       `if (carryGold > carryGold) carryGold = carryGold;`
       —— 局部 extern 把全局自己遮住，条件永远为假（编译器 -Wtautological-compare 直接报）。
       本意应该是「夹到合法范围」，负值已经在上一条处理掉了，这句删掉即可。 */
    {  if (carryGold < 0) carryGold = 0; }
}

#define LEGACY_CONTAINER_BYTES 32      /* v28 及以前的 Container 大小 */
/* 2026-11-06：v31 及以前的槽位数。MAX_CONTAINERS 8 -> 12 之后，
   老档里仍然只有 8 条记录 —— 迁移必须知道这个数，不能读新常量。 */
#define LEGACY_CONTAINER_COUNT 8
#define LEGACY_MAP_W 24
#define LEGACY_MAP_H 24

typedef char container_must_be_40[(sizeof(Container) == 40) ? 1 : -1];
typedef char map_must_be_at_least_24[((MAP_WIDTH >= 24) && (MAP_HEIGHT >= 24)) ? 1 : -1];

typedef struct {
    size_t fileSize;
    int hasMusicField, hasDynamicResField, hasGameClearedField;
    int fromBackup;
    int hasPitchLookField;   /* v2.4.5-rc1：结构末尾追加字段是否存在 */
    char usedPath[MAX_PATH];
} LoadedSaveInfo;

static int forcedSaveSlot=-1;
static int s_recoveredFromBackup;
int SaveRecoveredFromBackup(void) { return s_recoveredFromBackup; }
static int ReadSettingsCandidate(LoadedSaveInfo* info) {
    retiredStoryPending=0;
    retiredStoryArchive[0]=0;
    s_saveReadOnly=0;
    g_saveState=g_saveError=0;
    s_recoveredFromBackup=0;
    int recovery[SAVE_SLOTS];
    for(int slot=0;slot<SAVE_SLOTS;slot++) recovery[slot]=SaveBackendRecoverDelete(slot);
    memset(&g_save,0,sizeof(g_save));SaveCarryDirectoryClear(&s_carry);
    if(forcedSaveSlot>=0)g_saveSlot=forcedSaveSlot;else FindNewestSaveSlot(recovery);
    if(recovery[g_saveSlot]){g_saveState=2;g_saveError=recovery[g_saveSlot];s_saveReadOnly=1;return 0;}
    char p[MAX_PATH],best[MAX_PATH]={0};double newest=-1;int unreadable=0;
    for(int i=0;i<SAVE_CAND_COUNT;i++){
        SavePathCand(i,p,sizeof(p));
        int primaryStatus=0;
        for(int backup=0;backup<2;backup++){
            char path[MAX_PATH];if(backup){size_t k=strlen(p);if(k+4>=sizeof(path))continue;memcpy(path,p,k);memcpy(path+k,".bak",5);}else snprintf(path,sizeof(path),"%s",p);
            int status=SavePathStatus(path);
            if(!backup)primaryStatus=status;
            if(!status && PlatPathExists(path)!=0)unreadable=1;
            if(SaveStatusProtected(status) &&
               (!backup || primaryStatus!=1 || SaveBackupProtectedWithValidPrimary(status))){
                g_saveState=2;g_saveError=s_saveReadOnly=status;
                SaveCarryDirectoryClear(&s_carry);
                return 0;
            }
            if(status!=1)continue;
            /* This .bak is a previous copy, not another primary. An external
               copy or restore can make its filesystem timestamp newer. */
            if(backup && primaryStatus==1)continue;
            double time=PathWriteTime(path);
            SaveDiag("LOAD cand[%d]%s exists time=%.0f", i, backup ? ".bak" : "", time, path);
            if(!best[0] || time>newest){newest=time;info->fromBackup=backup;snprintf(best,sizeof(best),"%s",path);}
        }
    }
    if(!best[0]){
        if(unreadable){g_saveState=2;g_saveError=s_saveReadOnly=SAVE_ERR_PAYLOAD;}
        return 0;
    }
    long size=ReadSaveFile(best,&g_save);
    SaveDiag("LOAD picked=%s size=%ld version=%d pitchLook=%d", best, size, g_save.version, g_save.pitchLook);
    if(size<=0)return 0;
    /* A restored file may have come from another slot. Its payload must
       never redirect later writes into that other slot. Retarget only a
       matching current-format story checkpoint, not unrelated opaque data. */
    if(g_save.saveSlot!=g_saveSlot){
        int i=StoryCheckpointIndex(),from=g_save.saveSlot;
        if(i>=0 && s_carry.chunks[i].schema==1 &&
           (s_carry.chunks[i].size==sizeof g_save ||
            s_carry.chunks[i].size==offsetof(SaveBlob,v48) ||
            s_carry.chunks[i].size==offsetof(SaveBlob,migratedFromV47))){
            unsigned char *at=s_carry.chunks[i].data;
            int version,slot;memcpy(&version,at+offsetof(SaveBlob,version),sizeof version);
            memcpy(&slot,at+offsetof(SaveBlob,saveSlot),sizeof slot);
            if((version==SAVE_VERSION || version==47 || version==46) && slot==from) memcpy(at+offsetof(SaveBlob,saveSlot),&g_saveSlot,sizeof g_saveSlot);
        }
        g_save.saveSlot=g_saveSlot;
    }
    info->fileSize=(size_t)size;snprintf(info->usedPath,sizeof(info->usedPath),"%s",best);
    return 1;
}

/* Fail closed even for later settings autosaves. No in-memory refund leaks. */
static int CandidateRefuse(int error) {
    memset(&g_save,0,sizeof g_save);
    hasSave=0;g_saveState=2;g_saveError=error;s_saveReadOnly=error<0?error:SAVE_ERR_CANDIDATE;
    return 0;
}
static int CandidateRunValid(const SaveBlob *b) {
    if(!b->hasRun)return 1;
    const float *g=b->candidateRun.ghost;
    /* A migrated run may lack the runtime data first written by v47. */
    const int migrated=!SaveUsesPreviewProfile() && b->migratedFromV47>=25 &&
                       b->migratedFromV47<SAVE_VERSION;
    const RoleRuntimeWire emptyRole={0};
    return ValidateV48Tail(b) && RunPerformanceValid(b->protocolRunSave.used) &&
      (RoleRuntimeValid(&b->candidateRun.role,b->protocolRunSave.role,b->level,b->roomSeed) ||
       (migrated && !memcmp(&b->candidateRun.role,&emptyRole,sizeof emptyRole))) &&
      DailyCandidateValidate(&b->candidateRun.daily) &&
      ((b->dailyMode==1)==(b->candidateRun.daily.rules!=0) ||
       (migrated && !b->candidateRun.daily.rules)) &&
      (!b->candidateRun.daily.rules || (b->candidateRun.daily.day==(uint32_t)b->dailySeed && b->candidateRun.daily.floor==(uint32_t)b->level)) && PrototypeValidate(&b->candidateRun.trial) &&
      EconomyStateValid(&b->candidateRun.ledger) &&
      (!b->candidateRun.ledger.sealedFloor || (b->candidateRun.trial.mode==P20_SEALED && b->candidateRun.ledger.sealedFloor<=b->level)) &&
      isfinite(g[0]) && g[0]>=0 && g[0]<=3 && isfinite(g[1]) && g[1]>=0 && g[1]<=2 &&
      isfinite(g[2]) && g[2]>=0 && g[2]<=12 && (g[3]==0||g[3]==1) &&
      !(g[2]>0&&(g[3]!=0||g[0]>0||g[1]>0)) && !(g[3]!=0&&(g[0]<3||g[1]>0)) && !(g[1]>0&&g[0]>0);
}

/* Rank, money and receipt live in the SAME atomically replaced envelope.
   No separate success flag, temporary runtime credit, or original-file rename. */
static int CommitCandidateProfile(LoadedSaveInfo *info,int source) {
    if(source<47) {
        int raw=g_save.skillRank[14],refund=SkillLegacyFuseRefund(raw);
        if(refund<0 || g_save.bankGoldSave<0)return CandidateRefuse(SAVE_ERR_CANDIDATE);
        if(refund>INT_MAX-g_save.bankGoldSave){
            if(SaveUsesPreviewProfile())return CandidateRefuse(SAVE_ERR_CANDIDATE);
            refund=INT_MAX-g_save.bankGoldSave;
        }
        g_save.skillRank[14]=raw>0?1:0;
        g_save.bankGoldSave+=refund;
        if(g_save.bankGoldSave>g_save.bankHistMaxSave)g_save.bankHistMaxSave=g_save.bankGoldSave;
        g_save.migratedFromV47=(uint64_t)source;g_save.fuseRefundV47=refund;
        memset(&g_save.candidateRun,0,sizeof g_save.candidateRun);
    } else {
        if(g_save.bankGoldSave<0)return CandidateRefuse(SAVE_ERR_CANDIDATE);
        if(g_save.migratedFromV47==0)g_save.migratedFromV47=(uint64_t)source;
    }
    g_save.gameVersion=CANITY_VERSION_NUM;
    /* Migrated pre-v48 runs keep legacy 2.55 rules; fresh runs start on 2.56. */
    memset(&g_save.v48,0,sizeof g_save.v48);
    g_save.v48.tailMagic=CANITY_256_TAIL_MAGIC;
    g_save.v48.ruleVersion=CANITY_RULES_LEGACY;
    g_save.v48.mapGenVersion=0;
    if(!CandidateRunValid(&g_save))return CandidateRefuse(SAVE_ERR_CANDIDATE);
    char primary[MAX_PATH];snprintf(primary,sizeof primary,"%s",info->usedPath);
    size_t len=strlen(primary);if(len>4&&!strcmp(primary+len-4,".bak"))primary[len-4]=0;
    unsigned char *bytes=NULL;
    int n=SaveFileBytes(&g_save,&bytes);
    int err=n<=0?(n<0?n:SAVE_ERR_CANDIDATE):!SaveValidateBytes(bytes,(size_t)n)?SAVE_ERR_CANDIDATE:SaveBackendWrite(primary,bytes,(size_t)n);
    free(bytes);
    if(err)return CandidateRefuse(err);
    SaveBackendUpload(primary);
    return 1;
}
static int MigrateSettingsCandidate(LoadedSaveInfo* info) {
    int originalVersion=g_save.version;
    if(originalVersion==SAVE_VERSION)return CandidateRunValid(&g_save)?1:CandidateRefuse(SAVE_ERR_CANDIDATE);
    /* The isolated preview importer only accepts a settled pre-v47 profile;
       in-flight v47 candidate saves migrate forward to v48 preserving legacy rules. */
    if(SaveUsesPreviewProfile() && originalVersion<47 && g_save.hasRun)return CandidateRefuse(SAVE_ERR_CANDIDATE);
    if((originalVersion>=25 && originalVersion<=30) || (originalVersion>=31 && originalVersion<SAVE_VERSION)){
        int error=SaveBackendPreserveVersion(info->usedPath,originalVersion);
        if(error){g_saveState=2;g_saveError=error;s_saveReadOnly=1;return 0;}
    }
    /* v25–31 need the old container and map layouts decoded before applying settings. */
    if ((g_save.version >= 25 && g_save.version <= 30) || g_save.version == 31) {
        int legacyCont = (g_save.version <= 28) ? 32 : (int)sizeof(Container);
        int oldWidth=g_save.version==31?MAP_WIDTH:LEGACY_MAP_W;
        int oldHeight=g_save.version==31?MAP_HEIGHT:LEGACY_MAP_H;
        unsigned char* raw = (unsigned char*)malloc(sizeof(SaveBlob) + 4096);
        int migrated = 0;
        /* Original bytes were preserved before entering this migration. */
        if (raw && info->usedPath[0]) {
            long rn = ExtractLegacyPayload(info->usedPath, raw, (long)sizeof(SaveBlob) + 4096, NULL);
            if (rn > 0) {
                migrated = LoadLegacyBlob(raw, (size_t)rn, legacyCont,
                                          LEGACY_CONTAINER_COUNT,
                                          oldWidth, oldHeight, &g_save);
                if (migrated)
                    info->fileSize = LegacyValidBytes((size_t)rn, legacyCont,
                                                LEGACY_CONTAINER_COUNT,
                                                oldWidth, oldHeight);
            }
        }
        if (raw) free(raw);
        if (!migrated) {
            /* 重排失败：不解释，走下面的归档路径 */
            g_save.version = 0;
        } else {
            if (info->fileSize < sizeof(g_save))
                memset((char*)&g_save + info->fileSize, 0, sizeof(g_save) - info->fileSize);
            g_save.version = SAVE_VERSION;
            if (g_save.runPrincipalSave == 0) g_save.runPrincipalSave = g_save.carryGoldSave;
        }
    }
    /* Later versions only appended fields; ReadSaveFile zero-fills the missing tail. */
    if (g_save.version >= 31 && g_save.version <= 36) g_save.version = SAVE_VERSION;
    if (g_save.version == 37 || g_save.version == 38 || g_save.version == 39 ||
        g_save.version == 40 || g_save.version == 41 || g_save.version == 42 ||
        g_save.version == 43 || g_save.version == 44 || g_save.version == 45 ||
        g_save.version == 46 || g_save.version == 47) g_save.version = SAVE_VERSION;
    if(originalVersion>=25 && originalVersion<40){
        g_save.archivedJumperKnowledge[0]=(g_save.seenMonsters>>2)&1;
        for(int i=0;i<3;i++){g_save.archivedJumperKnowledge[i+1]=g_save.bestiaryKnowledge[i*6+2];g_save.bestiaryKnowledge[i*6+2]=0;}
        g_save.seenMonsters&=~(1<<2);
        /* A historical face-jumper encounter cannot unlock the new spider. */
    }
    if(g_save.version!=SAVE_VERSION)return CandidateRefuse(SAVE_ERR_CANDIDATE);
    return CommitCandidateProfile(info,originalVersion);
}

static void ApplyLoadedSettings(const LoadedSaveInfo* info) {
    /* 旧档没有音乐音量字段：在下面读到 volumeF 之后回退到音效音量。 */
    if (!info->hasMusicField) g_save.musicVolume = 0.0f;
    int isOldSave = (info->fileSize < sizeof(SaveBlob));

    /* 迁移：老存档缺的字段给默认值。
       v5 及更早没有键位表和 ECO/REST 升级 —— 键位取出厂默认（比
       全 0 好得多：全 0 意味着「没有绑定」，游戏直接没法玩），
       新升级从 0 级开始。 */
    if (isOldSave) {
        /* v6 之前没有 bindings/upgEco/upgRest 字段。
           判据：文件没包含**完整的** bindings 数组（老 v5 文件的长度
           正好等于 bindings 的偏移量，不能用严格小于偏移量来判断）。 */
        size_t bindOff  = (size_t)((char*)&g_save.bindings[0] - (char*)&g_save);
        size_t bindNeed = bindOff + sizeof(g_save.bindings);
        if (info->fileSize < bindNeed) {
            static const int defBindings[ACT_COUNT] = BINDINGS_DEFAULT;
            for (int a = 0; a < ACT_COUNT; a++) g_save.bindings[a] = defBindings[a];
            g_save.upgEco = 0;
            g_save.upgRest = 0;
        }
        if (g_save.version < 5) {
            g_save.hudDetail = 1;    /* Normal */
            g_save.qteHint = 1;      /* Full */
        }
    }
    /* 边界检查：存档可能被外部改坏，数值必须夹回合法范围 */
    if (g_save.hudDetail < 0 || g_save.hudDetail > 2) g_save.hudDetail = 1;
    if (g_save.qteHint < 0 || g_save.qteHint > 1) g_save.qteHint = 1;

    /* 注意这跟 gameVersion 是两回事 ——
       gameVersion 只是记录「这份存档是哪个应用版本写的」，
       升个补丁版本（比如 1.0.0 -> 1.0.1）不该让玩家丢进度，
       所以这里**不**拿它做加载门槛，只有 SAVE_VERSION 才是。 */

    resIndex = g_save.resIndex;
#ifndef CANITY_WEB
    isFullscreen = g_save.fullscreen==0?0:1;
#endif
    fpsCapIndex = g_save.fpsCap;
    renderScaleIndex = g_save.scale;
    /* v28：Dynamic Res 以前完全没有进存档，重启后总是回到默认开。 */
    /* dynamicRes remains serialized for compatibility; it no longer controls rendering. */
    fovIndex = g_save.fov;
    vignetteOn = g_save.vignette;
    showFps = g_save.showFps;
    hudDetail = g_save.hudDetail;
    qteHint = g_save.qteHint;
    /* v2.4.5-rc1：Vertical Look 恢复。旧档没有这一段 → 保持默认关。 */
#ifdef CANITY_WEB
    pitchLookEnabled=0;
#else
    pitchLookEnabled=g_save.pitchLook==1;
#endif
    pitchRatio=0;horizon=0;
    /* Restore difficulty even before Continue. Legacy value 0 means normal. */
    { 
      int dv = g_save.difficultyPlus1;
      difficulty = (dv >= 1 && dv <= 3) ? (dv - 1) : 1; }
    /* Existing EN/ZH bytes are explicit choices; never guess their origin. */
    LangSetPreference(info->fileSize >= offsetof(SaveBlob,lang)+sizeof g_save.lang
                      ? g_save.lang : LANG_PREF_AUTO);
    gammaValue = g_save.gamma;
    mouseSens = g_save.sens;
    carryGold = g_save.carryGold;
    upgBattery = g_save.upgBattery;
    upgSpeed = g_save.upgSpeed;
    upgQuiet = g_save.upgQuiet;
    upgSanity = g_save.upgSanity;
    upgEco = g_save.upgEco;
    upgRest = g_save.upgRest;
    bestLevel = g_save.bestLevel;
    volumeF = g_save.volume;
    /* v2.7：写成 !(x >= lo && x <= hi) 才能挡住 NaN（NaN 的所有比较都是假） */
    if (!(volumeF >= 0.0f && volumeF <= 1.0f)) volumeF = 0.8f;
    musicVolumeF = info->hasMusicField ? g_save.musicVolume : volumeF;
    if (!(musicVolumeF >= 0.0f && musicVolumeF <= 1.0f)) musicVolumeF = volumeF;
    if (carryGold < 0) carryGold = 0;
    if (upgBattery < 0 || upgBattery > UPG_MAX) upgBattery = 0;
    if (upgSpeed < 0 || upgSpeed > UPG_MAX) upgSpeed = 0;
    if (upgQuiet < 0 || upgQuiet > UPG_MAX) upgQuiet = 0;
    if (upgSanity < 0 || upgSanity > UPG_MAX) upgSanity = 0;
    if (upgEco < 0 || upgEco > UPG_MAX) upgEco = 0;
    if (upgRest < 0 || upgRest > UPG_MAX) upgRest = 0;

    /* 键位：逐项夹取。非 0 的值必须能在 optKeyVKs 里找到，否则还原成默认 ——
       防止损坏的存档把「移动」绑成一个不存在的键，玩家被锁死。 */
    {
        static const int defBindings[BINDING_SLOTS] = BINDINGS_DEFAULT;
        /* 存档里有 32 个槽，但运行时数组只有 ACT_COUNT 个 —— 只能拷前 ACT_COUNT 个 */
        /* 2026-11-06：**先看这份存档认不认识新动作**
           旧存档没有这个标记（那一槽是 0）→ 0 必须补成默认值，
           否则新加的动作永远是"没绑定"，功能做了也按不出来。 */
        int saveSchema = g_save.bindings[BINDING_SLOTS - 1];
        int needDefaults = (saveSchema != BINDING_SCHEMA);

        for (int a = 0; a < ACT_COUNT; a++) {
            int vk = g_save.bindings[a];
            if (vk == 0) {
                /* 老存档：用默认键补上；新存档：尊重玩家的"显式无绑定" */
                g_bindings[a] = needDefaults ? defBindings[a] : 0;
                continue;
            }
            g_bindings[a]=strcmp(VkName(vk),"?")?vk:defBindings[a];
        }
    }

    /* v2.7：resolutions[] 有 RES_COUNT=8 档，原来夹 0..4，
       选 1920x1080 / 2560x1440 重启就被重置回 800x600。 */
    if (resIndex < 0 || resIndex >= RES_COUNT) resIndex = RES_AUTO;
    if (fpsCapIndex < 0 || fpsCapIndex > 4) fpsCapIndex = 4;
    if (renderScaleIndex < 0 || renderScaleIndex > 3) renderScaleIndex = 0;
    if (fovIndex < 0 || fovIndex > 4) fovIndex = 2;
    if (!(gammaValue >= 0.7f && gammaValue <= 1.6f)) gammaValue = 1.0f;
    if (!(mouseSens >= 0.2f && mouseSens <= 3.0f)) mouseSens = 1.0f;
}

static void RestoreLoadedProgress(const LoadedSaveInfo* info) {
    if(g_save.hasRun && g_save.protocolRunSave.story &&
       (!(g_save.protocolRunSave.flags&PROTOCOL_MISSIONS) || (unsigned)(g_save.protocolRunSave.story-1)>=3)){
        int error=SaveBackendPreserveRetiredStory(info->usedPath, retiredStoryArchive, sizeof retiredStoryArchive);
        if(error){g_saveState=2;g_saveError=s_saveReadOnly=SAVE_ERR_RETIRED_STORY;}
        else retiredStoryPending=1;
        g_save.hasRun=0;
    }
    InventoryOrderRestore(NULL,0);
    for (int i=0;i<s_carry.count;i++) if(s_carry.chunks[i].id==SC_INVENTORY_ORDER && s_carry.chunks[i].schema==1){
        InventoryOrderRestore(s_carry.chunks[i].data,(int)s_carry.chunks[i].size);
        break;
    }
    protocolProfile=g_save.protocolProfileSave;
    if (info->fileSize < offsetof(SaveBlob,protocolProfileSave)+sizeof(ProtocolProfile))
        protocolProfile.briefSeen=1;
    protocolProfile.unlocked &= PROTOCOL_SPECIAL_ROLE_MASK;
    protocolProfile.endings &= 3u|PROTOCOL_STORY_COMPLETE|PROTOCOL_STORY_ROLE_CLAIMED;
    if (protocolProfile.guide<0 || protocolProfile.guide>2) protocolProfile.guide=0;
    if (!ProtocolSelectRole((int)protocolProfile.selected)) protocolProfile.selected=0;
    /* v7 新增：恢复成就数据（如果存档里有）。
       v6 **判据改成「成就段是否完整在文件里」** ——
       原来用 info->fileSize >= sizeof(SaveBlob)，等于「文件必须包含当前结构体的全部尾部字段」。
       于是每次往 SaveBlob 尾巴追加字段，都会把所有历史存档判成老档，
       把成就 / 技能树 / cores / 图鉴 / 无尽进度整段清零，哪怕那些字段其实读得到。
       现在用成就段的起始偏移做判据：只要文件覆盖到该段就正常读。 */
        size_t achOff = (size_t)((char*)&g_save.achUnlocked[0] - (char*)&g_save);
    if (info->fileSize >= achOff) {
        for (int i = 0; i < ACH_COUNT; i++) {
            g_achievements[i].unlocked = g_save.achUnlocked[i];
            g_achievements[i].progress = g_save.achProgress[i];
            if (!g_achievements[i].unlocked && kAchDefs[i].kind == AK_BESTIARYMASTER) g_achievements[i].progress = 0;
        }
        /* 1.8.0：技能树 / 核心 / keystone */
        for (int i = 0; i < 26; i++) {
            int r = g_save.skillRank[i];
            if (r < 0) r = 0;
            if (r > skillDefs[i].maxRank) r = skillDefs[i].maxRank;
            skillRank[i] = r;
        }
        cores = g_save.cores < 0 ? 0 : g_save.cores;
        activeKeystone = g_save.activeKeystone;
        if (activeKeystone != -1 && !SkillIsPlayerFacing(activeKeystone)) activeKeystone = -1;
        if (activeKeystone >= 0 && !skillDefs[activeKeystone].isKeystone) activeKeystone = -1;
        bestMainScore = g_save.bestMainScore < 0 ? 0 : g_save.bestMainScore;
        /* P0-2：图鉴解锁位掩码只保留真实存在的位 ——
       坏档里 104857600 这种值会让"已解锁数量"变成荒谬的数字。 */
    {
        int mask = g_save.seenMonsters;
        int valid = 0;
        for (int bi = 0; bi < BESTIARY_COUNT && bi < 31; bi++) valid |= (1 << bi);
        bestiarySeen = mask & valid;
    }

        /* v8 新增：恢复无尽模式进度 */
        bestEndlessLevel = g_save.bestEndlessLevel;
        bestEndlessScore = g_save.bestEndlessScore;
        isEndlessRun = (g_save.isEndlessRunSaved == 1);
    }
    else {  /* 老档没有成就数据 */
        /* 老存档没有成就数据，全置 0 */
        for (int i = 0; i < ACH_COUNT; i++) {
            g_achievements[i].unlocked = 0;
            g_achievements[i].progress = 0;
        }
        bestEndlessLevel = 0;
        bestEndlessScore = 0;
        isEndlessRun = 0;
    }

    /* v28：恢复「曾经通关」记录。
       v27 及更早没有这个字段 —— 用 FIRST EXIT 成就回填，老玩家升级后
       不会突然失去已经解锁的无尽模式（这个成就正好在成功撤离/通关时解锁）。 */
    if (info->hasGameClearedField) {
        gameCleared = g_save.gameClearedSave ? 1 : 0;
    } else {
        gameCleared = (g_achievements[1].unlocked != 0);
    }

    /* v37：幽灵流派 30..33 */
    SkillInitOnce();
    RestoreSkillRanks();
    BestiaryLoad(g_save.bestiaryKnowledge);
    BestiaryLoadExtra(g_save.bestiaryExtraKnowledge);
    RestoreBankFromSave();
    { int da[15] = {g_save.dailyGoalId, g_save.dailyGoalParam, g_save.dailyProgress,
        g_save.dailyDone, g_save.dailyStreak, (int)g_save.dailyQuestDate,
        (int)g_save.dailyLastCompletedDate};
      for (int j=0;j<8;++j) da[7+j]=g_save.dailySamples[j];
      DailyLoadFrom(da); }
}

int LoadSettings(void) {
    LangSetPreference(LANG_PREF_AUTO); /* Safe default even for empty or unreadable profiles. */
    InventoryOrderRestore(NULL,0);
    LoadedSaveInfo info;
    memset(&info, 0, sizeof(info));
    if (!ReadSettingsCandidate(&info)) {
        memset(&protocolProfile,0,sizeof protocolProfile);
        for (int i=0;i<SAVE_CAND_COUNT;i++) {
            char path[MAX_PATH];
            SavePathCand(i,path,sizeof path);
            if (PlatFileTime(path)>0 || g_saveState==2) protocolProfile.briefSeen=1;
        }
        return 0;
    }
    if (!MigrateSettingsCandidate(&info)) return 0;
    s_recoveredFromBackup=info.fromBackup;
    info.hasMusicField=info.fileSize>=offsetof(SaveBlob,musicVolume)+sizeof(float);
    info.hasDynamicResField=info.fileSize>=offsetof(SaveBlob,dynamicRes)+sizeof(int);
    info.hasPitchLookField=info.fileSize>=(long)(offsetof(SaveBlob,pitchLook)+sizeof(int));
    info.hasGameClearedField=info.fileSize>=offsetof(SaveBlob,gameClearedSave)+sizeof(int);
    ApplyLoadedSettings(&info);
    RestoreLoadedProgress(&info);
    RestoreEvolutionChunks(1);
    return g_save.hasRun;
}

int SaveSelectSlot(int slot){
    if(slot<0 || slot>=SAVE_SLOTS)return 0;
    if(slot==g_saveSlot)return 1;
    if(runInProgress || trainingMode)return 0;
    int previous=g_saveSlot;
    if(!s_saveReadOnly){SaveSettingsOnly();if(g_saveState!=1)return 0;}
    g_saveSlot=slot;forcedSaveSlot=slot;
    LoadedSaveInfo info;memset(&info,0,sizeof(info));
    int found=ReadSettingsCandidate(&info);
    if(found && !MigrateSettingsCandidate(&info))found=-1;
    if(!found && g_saveState==2)found=-1;
    if(!found){
        for(int i=0;i<SAVE_CAND_COUNT;i++){char path[MAX_PATH];SavePathCand(i,path,sizeof(path));if(PlatFileTime(path)>0)found=-1;}
    }
    if(found<0){g_saveSlot=previous;forcedSaveSlot=previous;LoadSettings();forcedSaveSlot=-1;return 0;}
    if(!SaveBackendWriteSlotChoice(slot)){
        SaveDiag("PROFILE SLOT selection saved in session only: slot=%d",slot);
        g_saveState=2;g_saveError=SAVE_ERR_SLOT_CHOICE;
    }
    if(!found){
        memset(&g_save,0,sizeof(g_save));g_save.magic=SAVE_MAGIC;g_save.version=SAVE_VERSION;g_save.gameVersion=CANITY_VERSION_NUM;
        CopyDisplaySettings(&g_save);g_save.difficultyPlus1=difficulty+1;
        g_save.bankRiskPlanPlus1=2;g_save.bankCarryPctSave=10;
        info.fileSize=sizeof(g_save);s_saveReadOnly=0;SaveCarryDirectoryClear(&s_carry);
    }
    if(!found) g_save.protocolProfileSave.briefSeen=0;
    g_save.saveSlot=slot;
    info.hasMusicField=info.fileSize>=offsetof(SaveBlob,musicVolume)+sizeof(float);
    info.hasDynamicResField=info.fileSize>=offsetof(SaveBlob,dynamicRes)+sizeof(int);
    info.hasPitchLookField=info.fileSize>=(long)(offsetof(SaveBlob,pitchLook)+sizeof(int));
    info.hasGameClearedField=info.fileSize>=offsetof(SaveBlob,gameClearedSave)+sizeof(int);
    DailyResetProfile();ApplyLoadedSettings(&info);RestoreLoadedProgress(&info);
    g_saveSlot=slot;forcedSaveSlot=-1;hasSave=g_save.hasRun!=0;runInProgress=0;
    return 1;
}

/* 把存档里的进度灌回运行时 */
static void RestoreRunGeometry(void) {
    StoryGuideInvalidate();
    /* v3.0：坐标必须夹在地图内且非 NaN */
    #define CLAMP_POS(v, wrap) do { \
        if (!((v) == (v)) || (v) < 1.0f || (v) > (float)(wrap) - 1.0f) (v) = 1.5f; \
    } while (0)
    posX = g_save.posX; posY = g_save.posY;
    CLAMP_POS(posX, MAP_WIDTH);
    CLAMP_POS(posY, MAP_HEIGHT);
    exitX = g_save.exitX; exitY = g_save.exitY;
    CLAMP_POS(exitX, MAP_WIDTH);
    CLAMP_POS(exitY, MAP_HEIGHT);
    #undef CLAMP_POS
    dirX = g_save.dirX; dirY = g_save.dirY;
    /* NaN/zero/overflow-facing data must never reach camera projection. */
    {
        double length2 = (double)dirX * dirX + (double)dirY * dirY;
        if (!(length2 >= 0.000001 && length2 <= 1000000.0)) {
            dirX = 1.0f; dirY = 0.0f;
        } else if (fabs(length2 - 1.0) > 0.000001) {
            float inverseLength = (float)(1.0 / sqrt(length2));
            dirX *= inverseLength; dirY *= inverseLength;
        }
    }
    fusesHeld = g_save.fusesHeld<0?0:g_save.fusesHeld>MAX_CONTAINERS?MAX_CONTAINERS:g_save.fusesHeld;
    fusesNeeded = (protocolRun.flags&PROTOCOL_MISSIONS)?0:g_save.fusesNeeded<1?1:g_save.fusesNeeded>MAX_CONTAINERS?MAX_CONTAINERS:g_save.fusesNeeded;
    breakerOpen = g_save.breakerOpen;
    breaker.active = g_save.breakerActive;
    breaker.x = g_save.breakerX;
    breaker.y = g_save.breakerY;
    searchedCount = g_save.searchedCount<0?0:g_save.searchedCount>MAX_CONTAINERS?MAX_CONTAINERS:g_save.searchedCount;
    runTime = g_save.runTime;
    containerCount = g_save.nContainers;
    /* 防呆：被改坏的存档可能写出越界的容器数。
       负数 = 完全无效，清零；超出上限 = 截断到 MAX_CONTAINERS（保住已有进度），
       不要直接清零 —— 清零会让整层的箱子全没。 */
    if (containerCount < 0) containerCount = 0;
    if (containerCount > MAX_CONTAINERS) containerCount = MAX_CONTAINERS;
    for (int i = 0; i < MAX_CONTAINERS; i++) containers[i] = g_save.cont[i];
    memcpy(worldMap, g_save.worldMap, sizeof(worldMap));
    /* ==================================================================
     * v2.4-rc：**读档后重建房间**
     * ------------------------------------------------------------------
     * worldMap 已经恢复，房间的墙本来就在里面；但 cellMeta（色调/声学）
     * 和 roomProps（家具 + 碰撞）是运行时数据，必须用保存的种子重放。
     * roomSeed == 0（v29 老档）→ 当作"无房间层"，什么都不做。
     * ================================================================== */
    { 

      /* 第 6 轮：**先定引擎再重放** —— 老档（0）走 C 标准库 rand 序列，
         新档（2）走 xorshift32。顺序反了房间就会重放成另一套布局。 */
      rng_set_version(g_save.rngVersion);
      roomSeedUsed = g_save.roomSeed;
      if(g_save.decorV43==1 && g_save.propCountV43>=0 && g_save.propCountV43<=MAX_ROOM_PROPS && g_save.hatchCountV43>=0 && g_save.hatchCountV43<=MAX_HATCHES){
          memcpy(cellMeta,g_save.cellsV43,sizeof(cellMeta));roomPropCount=g_save.propCountV43;memcpy(roomProps,g_save.propsV43,sizeof(roomProps));hatchCount=g_save.hatchCountV43;memcpy(hatches,g_save.hatchesV43,sizeof(hatches));
          for(int prop=0;prop<roomPropCount;prop++)roomProps[prop].blocks=0;
          RoomSetCount(g_save.roomCount);RoomThemeBind();
      }else if (g_save.roomSeed != 0 && g_save.roomCount > 0)
          (void)RoomReplay(g_save.roomSeed, g_save.roomCount);
      else {  CellMetaReset(); }
      /* ================================================================
       * v33：**重放之后**才能标已用 —— RoomReplay 会先 HatchReset 清表，
       * 标早了就没有门可以标。老档这个字段是 0，行为与旧版一致。
       * ================================================================ */
      { 
        HatchApplyUsedMask(g_save.hatchUsedMask); } }
    memcpy(explored, g_save.explored, sizeof(explored));
}

static void RestoreRunInventory(void) {
    const int capacity=BottleCap();
    #define CLAMP_ITEM(v) do { if ((v) < 0) (v) = 0; if ((v) > capacity) (v) = capacity; } while (0)
    flares = g_save.flares;      CLAMP_ITEM(flares);
    bottles = g_save.bottles;    CLAMP_ITEM(bottles);
    /* v13：v2.0 新系统（不读回来 = 中途退出丢光遗物/Boss 状态/每日战役） */
    for (int i = 0; i < RELIC_COUNT; i++) relicOwned[i] = g_save.relicOwned[i]<0?0:g_save.relicOwned[i]>99?99:g_save.relicOwned[i];
    relicTotal=0;for(int i=0;i<RELIC_COUNT;i++)relicTotal+=relicOwned[i];
    /* v8: boss 字段已移除。bossLevel 恒为 0，下面两行本就永不成立。 */
    /* ==================================================================
     * 2026-11-06（**P0-2 读档字段没有合法性夹取**）
     * ------------------------------------------------------------------
     * 现象：普通局启动后手电永远打不开 —— 因为 dailyMode 读成了 -1，
     *       而 DailyForbidLight() 的判据是 `dailyMode && ...`，
     *       -1 是真值，于是"每日模式的禁灯限制"漏进了普通模式。
     *
     * 根因：这几个是**布尔/枚举**语义，但读档时原样赋值，没有归一。
     *       存档被错误迁移过一次（P0-1）就会留下任意值，
     *       而一个"看起来像真"的垃圾值会静默改变整个玩法。
     *
     * 原则：**布尔只接受 0/1，枚举夹进合法区间**。
     *       宁可把坏值当成"关"，也不要让它带出一个不存在的规则。
     * ================================================================ */
    dailyMode = (g_save.dailyMode == 1) ? 1 : 0;
    dailySeed = g_save.dailySeed;
    campaignMode = (g_save.campaignMode == 1) ? 1 : 0;
    campaignStage = g_save.campaignStage;
    if (campaignStage < 0) campaignStage = 0;
    /* CAMPAIGN_STAGE_COUNT 是段数，关卡序号不设上限，这里只防负数与荒谬值 */
    if (campaignStage > 1000) campaignStage = 0;
    firePots = g_save.firePots;   CLAMP_ITEM(firePots);
    gluePots = g_save.gluePots;   CLAMP_ITEM(gluePots);
    mirrors = g_save.mirrors;   CLAMP_ITEM(mirrors);
    /* v34：三类投掷物 + 爆脸怪计数。v33 短档读进来是 0，夹取不改变语义。 */
    { 
      echoBolts    = g_save.echoBolts;     CLAMP_ITEM(echoBolts);
      decoys       = g_save.decoys;        CLAMP_ITEM(decoys);
      phaseBeacons = g_save.phaseBeacons;  CLAMP_ITEM(phaseBeacons);
      jumperSpawnedRun = g_save.jumperSpawnedRun;
      if (jumperSpawnedRun < 0) jumperSpawnedRun = 0;
      if (jumperSpawnedRun > JUMPER_MAX_PER_RUN) jumperSpawnedRun = JUMPER_MAX_PER_RUN; }
    bankStreak = g_save.bankStreak;
    modBatteryMul = g_save.modBatteryMul;
    if (!(modBatteryMul > 0.0f)) modBatteryMul = 1.0f;
    modShardMul = g_save.modShardMul;
    if (!(modShardMul > 0.0f)) modShardMul = 1.0f;
    modNoiseMul = g_save.modNoiseMul;
    if (!(modNoiseMul > 0.0f)) modNoiseMul = 1.0f;
    /* 读档后 Boss 状态要重建：已清的 Boss 不能再站起来 */
    if (flares < 0) flares = 0;
    if (bottles < 0) bottles = 0;
    /* v6 **旧安全区已删除** ——
       存档里 safeActive 还是 1 的老档，读回来会让旧安全区重新出现
       （用户：「有时候会冒出旧版本的安全区 / 旧道具旧模型」）。
       这里无条件清零，不管存档里写的是什么。 */
    safeRoom.active = 0;
    safeRoom.x = g_save.safeX;
    safeRoom.y = g_save.safeY;
    levelMod = g_save.levelMod;
    if (levelMod < -1 || levelMod >= MOD_COUNT) levelMod = -1;
    modSanityMul = g_save.modSanityMul;
    modSpeedMul = g_save.modSpeedMul;
    /* v2.7：NaN-safe。存档里混进 NaN 时 `<= 0` 判不出来，
       它会一路乘进理智流失，sanity 变 NaN → `sanity <= 0` 永不成立 → 死不掉。 */
    if (!(modSanityMul > 0.0f)) modSanityMul = 1.0f;
    if (!(modSpeedMul > 0.0f)) modSpeedMul = 1.0f;
    themeId = g_save.themeId;
    if (themeId < 0 || themeId >= THEME_COUNT) themeId = 0;

    /* v9：把新存的进度接回来（顺手夹一下，坏存档不至于把数量弄成负数） */
    bricks      = g_save.bricks;      CLAMP_ITEM(bricks);
    acids       = g_save.acids;       CLAMP_ITEM(acids);
    smokeBombs  = g_save.smokeBombs;  CLAMP_ITEM(smokeBombs);
    carryGold = g_save.carryGold < 0 ? 0 : g_save.carryGold;
    runSkillMask = g_save.runSkillMask;
    /* Language is a live profile setting, not a run/checkpoint field. */
}

static void RestoreRunEquipment(void) {
    /* v11：恢复武器局外成长 */
    for (int i = 0; i < 3; i++) {
        weaponRank[i] = (g_save.weaponRank[i] >= 0 && g_save.weaponRank[i] <= 3) ? g_save.weaponRank[i] : 0;
        weaponXp[i] = (g_save.weaponXp[i] >= 0 && g_save.weaponXp[i] < 1000) ? g_save.weaponXp[i] : 0;
        weaponAttach[i][0] = (g_save.weaponAttach[i][0] >= -1 && g_save.weaponAttach[i][0] < ATTACH_COUNT)
                             ? g_save.weaponAttach[i][0] : -1;
        weaponAttach[i][1] = (g_save.weaponAttach[i][1] >= -1 && g_save.weaponAttach[i][1] < ATTACH_COUNT)
                             ? g_save.weaponAttach[i][1] : -1;
    }
    for (int i = 0; i < ATTACH_COUNT; i++)
        attachOwned[i] = (g_save.attachOwned[i] > 0) ? g_save.attachOwned[i] : 0;
    if (g_save.curWeapon >= 0 && g_save.curWeapon < WPN_COUNT) curWeapon = g_save.curWeapon;
    runSkillCount = 0;
    for (unsigned int b = 0; b < 32u; b++)
        if (runSkillMask & (1u << b)) runSkillCount++;
    runUltimate = (g_save.runUltimate >= 0 && g_save.runUltimate < INRUN_COUNT)
                  ? g_save.runUltimate : -1;

    ApplyFov();
    /* Preserve saved geometry, but use the room's own material for the whole floor. */
    if(hatchCount==1 && hatches[0].active && hatches[0].themeId>=0 && hatches[0].themeId<THEME_COUNT)
        themeId=hatches[0].themeId;
    GenerateThemeTextures(ProtocolPeacefulStory()?ProtocolFloorMaterial():themeId);
    if (ProtocolPeacefulStory()) ProtocolClearStoryActors();
    else {
        SpawnMonster();
        SpawnLightBeast();
        SpawnLightBeast2();
    }
    isEndlessRun = (g_save.isEndlessRunSaved == 1);  /* 恢复无尽模式标记 */
}

/* Repair only invalid loaded positions. Preserve IDs, contents and intact hiding places. */
static int LoadedFloorCell(int x,int y){
    return x>0 && y>0 && x<MAP_WIDTH-1 && y<MAP_HEIGHT-1 && !worldMap[y][x] && !PropBlocksAt(x,y);
}
static int LoadedHidePosition(float x,float y){
    if(!isfinite(x) || !isfinite(y) || x<1 || y<1 || x>=MAP_WIDTH-1 || y>=MAP_HEIGHT-1)return 0;
    if(RoomThemeContains(x,y) || !LoadedFloorCell((int)x,(int)y) || Blocked(x,y))return 0;
    /* A closet silhouette needs more room than the player's center point. */
    const float edge=.43f;
    return !worldMap[(int)(y-edge)][(int)(x-edge)] && !worldMap[(int)(y-edge)][(int)(x+edge)] &&
           !worldMap[(int)(y+edge)][(int)(x-edge)] && !worldMap[(int)(y+edge)][(int)(x+edge)];
}
static void RestoreUsableHideSpots(void){
    hideSpotNear=-1;
    if(!isfinite(posX) || !isfinite(posY) || posX<1 || posY<1 || posX>=MAP_WIDTH-1 || posY>=MAP_HEIGHT-1 ||
       Blocked(posX,posY) || !LoadedFloorCell((int)posX,(int)posY)){
        float best=1e30f,bx=posX,by=posY;
        float ox=isfinite(posX)?posX:1.5f,oy=isfinite(posY)?posY:1.5f;
        for(int y=1;y<MAP_HEIGHT-1;y++)for(int x=1;x<MAP_WIDTH-1;x++)if(LoadedFloorCell(x,y)){
            float d=Dist2(x+.5f,y+.5f,ox,oy);if(d<best){best=d;bx=x+.5f;by=y+.5f;}
        }
        if(best<1e29f){posX=bx;posY=by;}
    }
    unsigned char seen[MAP_HEIGHT][MAP_WIDTH]={{0}};int queue[MAP_WIDTH*MAP_HEIGHT],head=0,tail=0;
    int px=(int)posX,py=(int)posY;
    if(LoadedFloorCell(px,py)){seen[py][px]=1;queue[tail++]=py*MAP_WIDTH+px;}
    const int dx[4]={1,-1,0,0},dy[4]={0,0,1,-1};
    while(head<tail){int cell=queue[head++],x=cell%MAP_WIDTH,y=cell/MAP_WIDTH;
        for(int d=0;d<4;d++){int nx=x+dx[d],ny=y+dy[d];if(LoadedFloorCell(nx,ny) && !seen[ny][nx]){seen[ny][nx]=1;queue[tail++]=ny*MAP_WIDTH+nx;}}
    }
    for(int i=0;i<hideSpotCount;i++){
        HideSpot* h=&hideSpots[i];if(!h->active)continue;
        if(h->kind<0 || h->kind>2)h->kind=0;
        h->broken=h->broken?1:0;
        int valid=LoadedHidePosition(h->x,h->y);
        if(valid)valid=seen[(int)h->y][(int)h->x];
        if(valid)continue;
        float best=1e30f,bx=0,by=0,ox=isfinite(h->x)?h->x:posX,oy=isfinite(h->y)?h->y:posY;
        for(int y=1;y<MAP_HEIGHT-1;y++)for(int x=1;x<MAP_WIDTH-1;x++)if(seen[y][x]){
            float tx=x+.5f,ty=y+.5f;
            if(!LoadedHidePosition(tx,ty) || Dist2(tx,ty,exitX,exitY)<4 || (breaker.active && Dist2(tx,ty,breaker.x,breaker.y)<2))continue;
            int clash=0;
            for(int j=0;j<containerCount;j++)if(containers[j].active && Dist2(tx,ty,containers[j].x,containers[j].y)<1)clash=1;
            for(int j=0;j<hideSpotCount;j++)if(i!=j && hideSpots[j].active && isfinite(hideSpots[j].x) && isfinite(hideSpots[j].y) && Dist2(tx,ty,hideSpots[j].x,hideSpots[j].y)<4)clash=1;
            if(clash)continue;
            float distance=Dist2(tx,ty,ox,oy);if(distance<best){best=distance;bx=tx;by=ty;}
        }
        if(best<1e29f){h->x=bx;h->y=by;}else h->active=0;
    }
    if(hiddenIn<0 || hiddenIn>=hideSpotCount || !hideSpots[hiddenIn].active || hideSpots[hiddenIn].broken)hiddenIn=-1;
    else {posX=hideSpots[hiddenIn].x;posY=hideSpots[hiddenIn].y;}
    playerInSafe=hiddenIn>=0;holdTimer=0;hoverKind=0;hoverIndex=-1;
}

static void ResumeRestoredRun(void) {
    /* Pickup notices are transient and only belong to the previous session. */
    pickupMsg=NULL;
    pickupMsgTimer=0.0f;
    DecoyResetFloor();
    memset(thrown, 0, sizeof thrown);
    for (int i = 0; i < MAX_THROWN; i++) {
        const Thrown *flare = &g_save.thr[i];
        if (!flare->active || flare->type != 0 || !isfinite(flare->z) ||
            flare->z < 0 || flare->z > SHOT_HEIGHT ||
            !(flare->life > 0 && flare->life <= FLARE_LIFE_SECONDS) ||
            !(fabsf(flare->vx) <= SHOT_MAX_SPEED && fabsf(flare->vy) <= SHOT_MAX_SPEED &&
              fabsf(flare->vz) <= SHOT_MAX_SPEED) ||
            !(flare->x >= 0 && flare->x < MAP_WIDTH && flare->y >= 0 && flare->y < MAP_HEIGHT) ||
            ShotBlocked(flare->x, flare->y))
            continue;
        thrown[i] = *flare;
    }
    /* 读档不重掷跳脸虫：本关不会突然蹦出来。
       触发器留成 -1，等下一层进关时再掷。 */
    jumperTrigger = -1.0f;
    jumperPhase = JMP_IDLE;
    jumperTimer = 0.0f;
    parasite.active = 0;
    runInProgress = 1;
    /* v3.0：读档前先关掉锁盘 —— 否则 lockActive 残留，
       ui.c 无条件画锁盘会盖住游戏画面，且 WM_LBUTTONDOWN 先把点击全吞掉。 */
    if (lockActive) CloseLockOverlay();
    currentState = STATE_PLAYING;
    isMapOpen = 0;
    mapFullScreen = 0;
    flashTime = 0.0f;
    healFlash = 0.0f;
    resetInputState = 1;   /* 读档回游戏：主菜单点击的左键不能带进游戏 */
    ForceCursor(0);
    firstMouseMove = 1;
    uiDirty = 1;

    /* 恢复成就追踪变量 */
    bottlesKilled = 0;
    faceDodged = 0;
    crankTimeTotal = 0;
    fusesCollectedRun = 0;
    mapsFullyExplored = 0;
    RestoreRunPerformance(g_save.protocolRunSave.used);
    flashlightOffLevel = 0;
    sprintedThisLevel = 0;
    #undef CLAMP_ITEM
}

static void ContinueSavedRun(int fromCheckpoint) {
    if(!CandidateRunValid(&g_save)){CandidateRefuse(SAVE_ERR_CANDIDATE);return;}
    if (!SaveCarriedSchemasSupported()) {
        g_saveState = 2;
        g_saveError = SAVE_ERR_SCHEMA;
        return;
    }
    LoopResetHuntAchievements();
    /* ==================================================================
     * 2026-11-06（审计补）：**读档要清掉"场上的临时系统"**
     * ------------------------------------------------------------------
     * 蜘蛛 / 拾光虫 / 控制效果 / 信标放置 都是各自模块的 static 状态，
     * 不随存档走。读档时如果不重置，会把上一次运行的残留带进来：
     *   · 一进游戏就"被蛛网抓住"，场上却没有任何蜘蛛
     *     （而且旧代码里蛛网**没有挣脱路径**，等于永久卡死）
     *   · 蜘蛛坐标还停在上一次的位置，可能已经在墙里
     *   · 上一层放的信标坐标被当成这一层的
     * ================================================================== */
    {  ControlReset(); }
    /* 审计·低 11：抱脸虫的 10 秒锁定不随存档走，读档必须清掉，
       否则在锁定期间存档退出，读档后会莫名其妙继续不能动。 */
    {  jumperControlT = 0.0f; }
    {   SpiderReset(); }
    {  NeutralReset(); }
    {  PhaseResetPlacement(); }

    /* v28：**读档前必须先清模式标志**。
       原来越野：每日/战役 → 暂停 → 主菜单（标志还留着）→ 教程 → 退出教程
       （trainingMode 留着）→ Continue → 读出来的挑战地图上，
       trainingMode 仍是 1：道具无限、出口判定被跳过，于是卡在关卡里。
       现在训练/教程/每日/战役/无尽全部清零，再由存档决定这一局是什么模式。 */
    if (!g_save.hasRun) {
        /* 存档里没有可继续的进度（例如只写过设置的档）：别造一局空世界。 */
        hasSave = 0;
        runInProgress = 0;
        return;
    }
    ResetRunModeFlags();
    RestoreV48Tail(&g_save);
    RestoreFloorRules(fromCheckpoint);
    { 


      knockCountRun=g_save.knockRunSave; throwHitCountRun=g_save.throwHitRunSave;
      echoCellsTotalRun=g_save.echoRunSave; dailyEscapeCount=g_save.dailyEscapeRunSave;
      floorsNoSanityLoss=g_save.cleanFloorsSave; wardenCleanFloors=g_save.wardenFloorsSave;
      fullHideDone=g_save.fullHideSave; doubleHuntSeconds=g_save.doubleHuntSave; }
    { 
      shopRefreshFloor=g_save.shopRefreshFloorSave; shopRefreshUsed=g_save.shopRefreshUsedSave;
      contractKind=g_save.contractKindSave; shopContractUsed=g_save.contractLockedSave;
      /* Restore threat after the skill ranks below: saved totals include GREEDY HAND. */ }
    currentLevel = g_save.level;
    /* v3.0：**读档必须夹取** ——
       外部改过的档可能带 NaN：sanity=NaN 时 `sanity <= 0` 永不成立（死不掉），
       pos=NaN 时 Blocked() 失效（可以穿墙）。 */
    if (currentLevel < (campaignMode ? 0 : 1)) currentLevel = campaignMode ? 0 : 1;
    if(!g_save.isEndlessRunSaved && currentLevel>999)currentLevel=999;
    protocolRun=g_save.protocolRunSave;
    playDeadUsed=!!(protocolRun.used&SAVE_RUN_PLAY_DEAD_USED);
    shortcutUsed=!!(protocolRun.used&SAVE_RUN_SHORTCUT_USED);
    ProtocolRestore();
    if (protocolRun.story) currentLevel=protocolRun.story;
    sanity=g_save.sanity;
    battery=g_save.battery;
    stamina=g_save.stamina;
    energy = g_save.energy;
    benchOwned=(g_save.benchOwnedV42?g_save.benchOwnedV42:g_save.benchOwnedSave)&((UINT64_C(1)<<BENCH_COUNT)-1);
    hideSpotCount = g_save.hideSpotSaveCount;
    if (hideSpotCount < 0) hideSpotCount = 0;
    if (hideSpotCount > 6) hideSpotCount = 6;
    for (int i = 0; i < 6; i++) hideSpots[i] = g_save.hideSpotSave[i];
    hiddenIn = g_save.hiddenInSave;
    /* v3.3：恢复安全屋每层限一次的标记（老档没有这几个字段，读到 0 也安全） */
    {

        ShopSetSafeLv(g_save.safeHealLvSave,
                      g_save.safeChargeLvSave,
                      g_save.safeStaminaLvSave);
    }
    /* v3.3：恢复跨局累计的成就计数器（老档读到 0，安全） */
    {




        floorsNoLight      = g_save.achFloorsNoLight;
        floorsFlawless     = g_save.achFloorsFlawless;
        floorsPacifist     = g_save.achFloorsPacifist;
        floorsFast         = g_save.achFloorsFast;
        mapsFullyExplored  = g_save.achMapsExplored;
        fusesCollectedRun  = g_save.achFusesRun;
        locksOpened        = g_save.achLocksOpened;
        hideCount          = g_save.achHideCount;
        totalThrown        = g_save.achTotalThrown;
        crankSecondsTotal  = g_save.achCrankSecondsTotal;
        lowSanitySeconds   = g_save.achLowSanitySeconds;
    }
    /* v3.4/v6 银行：统一走 RestoreBankFromSave，只有一份逻辑 */
    /* v37：幽灵流派 30..33 */
    SkillInitOnce();
    RestoreSkillRanks();
    ThreatRestoreTotal(g_save.threatSave);
    BestiaryLoad(g_save.bestiaryKnowledge);
    BestiaryLoadExtra(g_save.bestiaryExtraKnowledge);
    ShopRestoreCooldowns(g_save.restCooldownSave,g_save.refreshCooldownSave);
    HushRestoreRuntime(g_save.commonRuntimeFloor,g_save.commonRuntimeMask);
    RestoreBankFromSave();
    if (hiddenIn >= hideSpotCount) hiddenIn = -1;
    RunUpgLoadFromSave(g_save.runUpgSave);
    RunUpgSetLevel(RUN_UPG_ROLE,(int)((g_save.protocolRunSave.used>>PROTOCOL_ROLE_RANK_SHIFT)&3u));
    { 
      RunUpgLoadExtra(g_save.runUpgMinimapSave); }   /* v2.3：老存档没有这个字段（读出 0）→ 下面补满 */
    energy=isfinite(energy)?fmaxf(0,fminf((float)EnergyMax(),energy)):(float)EnergyMax();
    flashlightOn = g_save.flashlightOn;
    RestoreRunGeometry();
    WardenReset();
    RestoreUsableHideSpots();
    RestoreRunInventory();
    RestoreRunEquipment();
    RestoreEvents(fromCheckpoint);
    roomTheme.spent=g_save.roomEventSpent?1:0;
    RoomThemeSetMadness(g_save.runMadness);
    RoomThemeLoadEvent(g_save.roomEventKindV43,g_save.roomEventTimeV43);
    CollectorLoadRun(g_save.collectorRunV44);
    MoneyBagsLoad(&g_save.moneyBagPositionsV45[0][0],g_save.moneyBagAmountsV45);
    RestoreBountyRecovery(fromCheckpoint);
    if(g_save.collectorBountyV45>0){
        /* A transient thief becomes a recoverable bag instead of deleting stolen money. */
        float x=g_save.collectorPositionV45[0],y=g_save.collectorPositionV45[1];
        if(!isfinite(x) || !isfinite(y) || x<1 || y<1 || x>=MAP_WIDTH-1 || y>=MAP_HEIGHT-1 || Blocked(x,y)){x=posX;y=posY;}
        MoneyBagDropBountyAt(x,y,g_save.collectorBountyV45);
    }
    counterKillUsed=g_save.counterKillUsedV45==1;
    {int data[15]={g_save.dailyGoalId,g_save.dailyGoalParam,g_save.dailyProgress,g_save.dailyDone,g_save.dailyStreak,(int)g_save.dailyQuestDate,(int)g_save.dailyLastCompletedDate};
     for(int i=0;i<8;i++){data[7+i]=g_save.dailySamples[i];}
     DailyLoadFrom(data);}
    if (DailyForbidLight()) flashlightOn=0;
    else if (CampaignFlashlightLocked()) flashlightOn=1;
    CalibResetRun();
    ShopRestoreServices(g_save.serviceUsesV42);RunEconomyRestore(g_save.rewardFloorV42,g_save.escapeRewardMaskV42,g_save.rhythmGoldV42);
    RoleRuntimeApply(&g_save.candidateRun.role);
    ClearFx();
    memset(shot,0,sizeof shot);
    int adjustedKeys=RestoreEvolutionChunks(0);
    if (g_save.protocolRunSave.threatRaw > 0) ThreatSet(protocolRun.threatRaw);
    sanity=isfinite(sanity)?fminf(SanityMax(),fmaxf(0,sanity)):SanityMax();
    battery=isfinite(battery)?fminf((float)BatteryMax(),fmaxf(0,battery)):(float)BatteryMax();
    stamina=isfinite(stamina)?fminf(StaminaMax(),fmaxf(0,stamina)):StaminaMax();
    ResumeRestoredRun();
    if(protocolRun.story)LoopFenceStoryInput();
    RestoreRunProgress(fromCheckpoint);
    PrototypeRestore(&g_save.candidateRun.trial);
    EconomyStateImport(&g_save.candidateRun.ledger);
    (void)BalanceGhostRestore(g_save.candidateRun.ghost);
    DailyCandidateRestore(&g_save.candidateRun.daily);
    SpatialAnchorRebuildForFloor(g_c256.floorSeed256, currentLevel);
    if(dailyMode && dailySeed>0 && !g_save.candidateRun.daily.rules){
        DailyCandidateBegin((uint32_t)dailySeed);
        DailyCandidateSeedFloor(currentLevel,0);
    }
    if (adjustedKeys) {
        UiShowActionError(Tr("Conflicting item shortcuts cleared. Rebind in inventory.",
                             "已清除冲突的道具快捷键，可在背包重新绑定。"));
        SaveGame();
    }
}

void ContinueRun(void) { ContinueSavedRun(0); }

void DeleteSave(void) {
    int error = SaveBackendDeleteSlot(g_saveSlot);
    if (error) { g_saveState = 2; g_saveError = error; return; }
    s_recoveredFromBackup=0;
    g_save.hasRun = 0;
    hasSave = 0;
    runInProgress = 0;
    g_saveState = 1;
    g_saveError = 0;
}

/* Gold and its claim marker share one atomic profile save. */
int SaveAwardSettlementBankAchievement(int idx) {
    if ((unsigned)idx>=ACH_COUNT || kAchDefs[idx].kind!=AK_BANK || trainingMode ||
        runInProgress || g_saveState!=1 || SaveWriteRestriction() ||
        g_achievements[idx].unlocked || WalletBank()<kAchDefs[idx].target) return -1;
    int bank=bankGold,peak=bankHistMax,progress=g_achievements[idx].progress;
    SaveBlob previous=g_save;
    g_achievements[idx].unlocked=1;
    g_achievements[idx].progress=kAchDefs[idx].target;
    WalletAddBank(kAchDefs[idx].reward);
    SaveGame();
    if (g_saveState==1) return WalletBank()-bank;
    /* No HUD/Steam award is published before the durable save succeeds. */
    g_achievements[idx].unlocked=0;
    g_achievements[idx].progress=progress;
    bankGold=bank;bankHistMax=peak;g_save=previous;
    return -1;
}

static int AwardDailyClear(int *attempted) {
    if (!DailyCanProgress() || currentState != STATE_GAMEOVER || !gameWon ||
        runInProgress || currentLevel < WIN_LEVEL || s_saveReadOnly)
        return 0;
    unsigned date = (unsigned)dailySeed;
    int index = -1, hasLegacy = 0;
    for (int i = 0; i < s_carry.count; i++) {
        if (s_carry.chunks[i].id == SC_DAILY_CLEAR) index = i;
        if (s_carry.chunks[i].id == SC_LEGACY29) hasLegacy = 1;
    }
    SaveCarryChunk previous = {0};
    int appended = index < 0;
    if (appended) {
        if(s_carry.count+1+!hasLegacy>SAVE_MAX_CHUNKS){
            if(attempted)*attempted=1;
            g_saveState=2;g_saveError=SAVE_ERR_CAPACITY;return 0;
        }
        index = s_carry.count;
    } else {
        previous = s_carry.chunks[index];
        if (previous.schema != 1 || previous.size != 4 || !previous.data) return 0;
        unsigned claimed = 0;
        for (int b = 0; b < 4; b++) claimed |= (unsigned)previous.data[b] << (8*b);
        if (claimed >= date) return 0;
    }
    if(attempted)*attempted=1;
    unsigned char *bytes = malloc(4);
    if(!bytes){g_saveState=2;g_saveError=SAVE_ERR_CAPACITY;return 0;}
    for (int b = 0; b < 4; b++) bytes[b] = (unsigned char)(date >> (8*b));
    s_carry.chunks[index] = (SaveCarryChunk){SC_DAILY_CLEAR, 1, 4, bytes};
    if (appended) s_carry.count++;

    int before = bankGold, history = bankHistMax, kept = lastRunKept;
    WalletAddBank(GOLD_PER_CORE);
    if (bankGold > bankHistMax) bankHistMax = bankGold;
    int awarded = bankGold - before;
    lastRunKept = awarded > INT_MAX - kept ? INT_MAX : kept + awarded;
    SaveGame();
    if (g_saveState == 1) {
        free(previous.data);
        return awarded;
    }
    bankGold = before; bankHistMax = history; lastRunKept = kept;
    g_save.bankGoldSave = before; g_save.bankHistMaxSave = history; g_save.lastRunKeptSave = kept;
    s_carry.chunks[index] = previous;
    if (appended) s_carry.count--;
    free(bytes);
    return 0;
}

int SaveAwardDailyClear(void) { return AwardDailyClear(NULL); }

int SaveCommitSettlement(int dailyClear) {
    int attempted=0;
    if(dailyClear)(void)AwardDailyClear(&attempted);
    if(!attempted)SaveGame();
    return g_saveState==1;
}

int SaveUnlockRole(int role) {
    if(role<1 || role>3 || ProtocolRoleUnlocked(role))return 0;
    ProtocolProfile before=protocolProfile;
    int bankBefore=WalletBank();
    int freeReward=ProtocolFreeRoleReward();
    if(!freeReward && !WalletSpendBank(PROTOCOL_ROLE_PRICE))return 0;
    if(freeReward)protocolProfile.endings|=PROTOCOL_STORY_ROLE_CLAIMED;
    protocolProfile.unlocked|=1u<<role;
    ProtocolSelectRole(role);
    SaveProfileAndSettings(1,0);
    if(g_saveState==1)return 1;
    protocolProfile=before;
    bankGold=bankBefore;
    return 0;
}

int SaveAwardTrainingGraduation(void) {
    SaveSettingsOnly();
    if(g_saveState==2)return 0;
    if(g_save.trainingGraduated)return 2;
    int before=bankGold,beforeMax=g_save.bankHistMaxSave,beforeHistory=bankHistMax;
    WalletAddBank(1500);
    g_save.trainingGraduated=1;g_save.bankGoldSave=bankGold;
    if(g_save.bankHistMaxSave<bankGold)g_save.bankHistMaxSave=bankGold;
    SaveSettingsOnly();
    if(g_saveState==2){bankGold=before;bankHistMax=beforeHistory;g_save.bankGoldSave=before;g_save.bankHistMaxSave=beforeMax;g_save.trainingGraduated=0;return 0;}
    return 1;
}
