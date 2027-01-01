#include "airlock.h"
#include "event_runtime.h"
/* tests/domains/test_save.c —— save 域的集成测试
 *
 * 第 5 轮（2026-11-08）从 test_runtime.c 原样搬过来，断言一条没改。
 * 入口：TestSuite_save()
 */
#include "../test_common.h"
#include "present_api.h"
#include "loop_private.h"
#include "config_256.h"
#include "plat.h"
#include "threat_tier.h"
#include "throwing.h"
#include "calibration.h"
#include "echo_marks.h"
#include "mimic.h"
#include "run_stats.h"
#include "state.h"
#include "world_api.h"
#include "economy.h"
#include <stddef.h>

/* Produce a synthetic *hub* variant without touching the checked-in source.
   Retain every other byte and recompute the envelope checksum when present. */
static int fixture_hub_copy(const char *src,const char *dst) {
    unsigned char data[65536];
    int n=(int)SaveBackendRead(src,data,sizeof data);
    if(n<80)return 0;
    void *blob=data;int bytes=n;SaveEnvelope h;memcpy(&h,data,sizeof h);
    if(h.magic==SAVE_ENVELOPE_MAGIC) {
        const void *body=NULL;
        if(!SaveContainerFind(data+sizeof h,n-(int)sizeof h,SC_LEGACY29,&body,&bytes))return 0;
        blob=(void *)body;
    }
    if(bytes<(int)offsetof(SaveBlob,hasRun)+4)return 0;
    memset((char*)blob+offsetof(SaveBlob,hasRun),0,4);
    if(h.magic==SAVE_ENVELOPE_MAGIC){
        SaveEnvelopeSeal(&h,data+sizeof h,n-(int)sizeof h,h.stamp);memcpy(data,&h,sizeof h);
    }
    return SaveBackendWrite(dst,data,(size_t)n)==0;
}
static int same_files(const char *a,const char *b){
    unsigned char x[65536],y[65536];int n=(int)SaveBackendRead(a,x,sizeof x);
    return n>0 && SaveBackendRead(b,y,sizeof y)==n && !memcmp(x,y,(size_t)n);
}
static void test_legacy_fixture_one(const char* file, int oldVer, int wantPayload,
                                    int* ok, int* total) {
    extern const char* SavePathForSlot(int, int, char*, size_t);
    char dst[MAX_PATH];
    char src[MAX_PATH];
    int loaded;
    int same = 1;

    snprintf(src, sizeof(src), "tests/fixtures/saves/%s", file);
    SavePathForSlot(0, 0, dst, sizeof(dst));

    ++(*total);
    if (!fixture_copy(src, dst)) {
        fprintf(stderr, "  [fixture] %-20s 复制失败（夹具缺失？）\n", file);
        return;
    }

    loaded=LoadSettings();
    CHECK(!loaded && g_saveError==SAVE_ERR_CANDIDATE,"legacy in-flight is refused before gameplay");
    SaveGame();
    CHECK(same_files(src,dst),"attempted autosave never touches legacy in-flight bytes");
    CHECK(fixture_hub_copy(src,dst),"create a settled-profile fixture in the isolated directory");
    loaded=LoadSettings();
    if (loaded || g_saveError || SaveTestBlob()->migratedFromV47!=(unsigned)oldVer) {
        fprintf(stderr, "  [fixture] %-20s 读档被拒\n", file);
        return;
    }

    /* S-04：读档必须报告**真实载荷长度**，不是 sizeof(SaveBlob)。
       期望值来自夹具里 SC_LEGACY29 块的实际字节数。 */
    {
        extern long SaveTestPayloadLen(void);
        long got = SaveTestPayloadLen();
        if (wantPayload > 0 && got != (long)wantPayload) {
            same = 0;
            fprintf(stderr, "  [fixture] %-20s 载荷长度 %ld != 期望 %d\n",
                    file, got, wantPayload);
        }
    }

    const SaveBlob *m=SaveTestBlob();
    if (m->level!=3 || fabsf(m->sanity-61.5f)>=.5f ||
        fabsf(m->posX-12.5f)>=.05f || fabsf(m->posY-9.5f)>=.05f) same=0;

    /* 迁移前必须留下原件：<存档>.v<旧版本>.bak。
       这条比"读出来对"更基础 —— 读错还能回滚，没备份就只能认栽。 */
    if (oldVer > 0 && oldVer <= 30) {
        char bk[MAX_PATH + 24];
        FILE* fp;
        snprintf(bk, sizeof(bk), "%s.v%d.bak", dst, oldVer);
        fp = fopen(bk, "rb");
        if (!fp) { same = 0; fprintf(stderr, "  [fixture] %-20s 缺少备份 %s\n", file, bk); }
        else fclose(fp);
    }

    fprintf(stderr, "  [fixture] %-20s %s  level=%d sanity=%.1f pos=(%.1f,%.1f)\n",
            file, same ? "OK  " : "错位", m->level, m->sanity, m->posX, m->posY);
    if (same) ++(*ok);
}

static void test_save_v34_items(void) {
    extern int echoBolts, decoys, phaseBeacons, jumperSpawnedRun;

    clear_meta(); StartFreshTestRun();
    echoBolts = 3; decoys = 2; phaseBeacons = 4; jumperSpawnedRun = 3;
    runInProgress = 1;
    SaveGame();
    CHECK(g_saveState == 1, "v34 save write succeeds");

    echoBolts = 0; decoys = 0; phaseBeacons = 0; jumperSpawnedRun = 0;
    CHECK(LoadSettings(), "v34 save can be loaded");
    ContinueRun();

    CHECK(echoBolts == 3,        "echo bolts must survive a restart");
    CHECK(decoys == 2,           "decoys must survive a restart");
    CHECK(phaseBeacons == 4,     "phase beacons must survive a restart");
    CHECK(jumperSpawnedRun == 3, "the facehugger per-run budget must survive a restart");
}

static void test_training_items_do_not_leak(void) {
    extern int phaseBeacons;

    /* trainingMode / pendingStartMode 都是 game.c 的内部状态，
       测试不去伪造入口，而是直接验证**不变量**：
       StartGame 必须无条件重置本局库存，再按模式发放。

       旧实现的缺陷正是"只在训练场赋值、普通局从不重置"：
       同一个进程里先玩训练场（发 5 枚），再开正式局 —— 5 枚被带过去。
       所以这里手工把库存摆成 5，再走一次普通开局。 */
    clear_meta();
    phaseBeacons = 5;
    StartFreshTestRun();
    CHECK(phaseBeacons == 0, "training: stock must not leak into a normal run");

    /* 再来一次，确认不是偶发（上一局残留也不允许带） */
    phaseBeacons = 3;
    StartFreshTestRun();
    CHECK(phaseBeacons == 0, "training: a second normal start also resets the stock");
}

static void test_menu_save_keeps_run(void) {
    extern int echoBolts, decoys, phaseBeacons, jumperSpawnedRun;
    extern int hudDetail;
    int hudBefore;

    clear_meta();
    StartFreshTestRun();

    /* ① 造一个"正在进行"的局面，并记下特征值 */
    currentLevel = 5;GenerateLevel(); /* generation identity and station metadata agree with saved floor */
    sanity  = 42.0f;
    battery = 33.0f;
    float expectedX=posX,expectedY=posY;
    CHECK(!Blocked(expectedX,expectedY),"menu-save starts at a valid player position");
    dirX = 0.6f; dirY = 0.8f;
    flares = 3;
    /* 注意 CLAMP_ITEM_RARE 上限是 4、CLAMP_ITEM 是 8，
       测试值必须落在合法区间，否则读回时被夹取是**正确行为**。 */
    echoBolts = 4; decoys = 3; phaseBeacons = 2; jumperSpawnedRun = 2;
    runInProgress = 1;
    SaveGame();
    CHECK(g_saveState == 1, "menu-save: the in-run save is written");

    /* ② 模拟回到主菜单：运行时全局被清空，runInProgress 归零 */
    currentLevel = 1;
    sanity = 100.0f;
    battery = 100.0f;
    posX = 0.0f; posY = 0.0f;
    flares = 0;
    echoBolts = 0; decoys = 0; phaseBeacons = 0; jumperSpawnedRun = 0;
    runInProgress = 0;
    currentState = STATE_MAIN_MENU;

    /* ③ 改一个设置项再保存（这就是"菜单存档"那条路径） */
    hudBefore = hudDetail;
    hudDetail = hudDetail ? 0 : 1;          /* 随便改一个设置字段 */
    SaveGame();
    CHECK(g_saveState == 1, "menu-save: the menu save is written");

    /* ④ 读回来核对：运行段必须一模一样 */
    CHECK(LoadSettings(), "menu-save: save can be reloaded");
    ContinueRun();

    CHECK(currentLevel == 5,          "menu-save: level survives a menu save");
    CHECK(fabsf(sanity - 42.0f) < 0.5f,   "menu-save: sanity survives a menu save");
    CHECK(fabsf(posX-expectedX)<.05f && fabsf(posY-expectedY)<.05f,
                                      "menu-save: position survives a menu save");
    CHECK(flares == 3,                "menu-save: flares survive a menu save");
    CHECK(echoBolts == 4,             "menu-save: echo bolts survive a menu save");
    CHECK(decoys == 3,                "menu-save: decoys survive a menu save");
    CHECK(phaseBeacons == 2,          "menu-save: phase beacons survive a menu save");
    CHECK(jumperSpawnedRun == 2,      "menu-save: facehugger budget survives a menu save");
    CHECK(hudDetail == (hudBefore ? 0 : 1),
                                      "menu-save: the setting change itself is kept");
}

static void test_corrupt_save_is_never_overwritten(void) {
    extern const char* SavePathForSlot(int, int, char*, size_t);
    char dst[MAX_PATH];
    char src[MAX_PATH];
    char bak[MAX_PATH + 24];
    unsigned char orig[64];
    long n;
    long cut;
    FILE* f;
    int sameBytes = 0;

    snprintf(src, sizeof(src), "tests/fixtures/saves/sav_v2_4_1.sav");
    SavePathForSlot(0, 0, dst, sizeof(dst));

    /* 先清场：LoadSettings 在主档读不出来时会回退 .bak，
       上一轮用例留下的 .bak 会让"坏档"看起来能读 —— 那是测试污染，不是产品行为。 */
    {
        int v;
        char side[MAX_PATH + 24];
        remove(dst);
        snprintf(side, sizeof(side), "%s.bak", dst);
        remove(side);
        for (v = 0; v <= 40; v++) {
            snprintf(side, sizeof(side), "%s.v%d.bak", dst, v);
            remove(side);
        }
    }
    CHECK(fixture_copy(src, dst), "corrupt-save test: fixture copied");

    /* 读原文件长度并备份一份原始字节用于比对 */
    f = fopen(dst, "rb");
    CHECK(f != NULL, "corrupt-save test: can open fixture");
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fclose(f);
    CHECK(n > 200, "corrupt-save test: fixture is large enough");

    /* 截断到一半：信封校验和必然对不上 */
    cut = n / 2;
    f = fopen(dst, "rb");
    CHECK(fread(orig, 1, sizeof(orig), f) == sizeof(orig), "corrupt-save test: head read");
    fclose(f);

    {
        unsigned char* all = (unsigned char*)malloc((size_t)cut);
        CHECK(all != NULL, "corrupt-save test: alloc");
        f = fopen(dst, "rb");
        CHECK(fread(all, 1, (size_t)cut, f) == (size_t)cut, "corrupt-save test: read half");
        fclose(f);
        f = fopen(dst, "wb");
        CHECK(fwrite(all, 1, (size_t)cut, f) == (size_t)cut, "corrupt-save test: truncate");
        fclose(f);
        free(all);
    }

    CHECK(!LoadSettings(), "corrupt save must not load as if it were fine");

    /* 原件要么还在原处，要么被改名成 .v*.bak —— 两种都接受，但字节必须一致 */
    f = fopen(dst, "rb");
    if (f) {
        unsigned char now[64];
        if (fread(now, 1, sizeof(now), f) == sizeof(now) &&
            memcmp(now, orig, sizeof(now)) == 0) sameBytes = 1;
        fclose(f);
    }
    if (!sameBytes) {
        int v;
        for (v = 0; v <= 40 && !sameBytes; v++) {
            snprintf(bak, sizeof(bak), "%s.v%d.bak", dst, v);
            f = fopen(bak, "rb");
            if (!f) continue;
            {
                unsigned char now[64];
                if (fread(now, 1, sizeof(now), f) == sizeof(now) &&
                    memcmp(now, orig, sizeof(now)) == 0) sameBytes = 1;
            }
            fclose(f);
        }
    }
    CHECK(sameBytes, "corrupt save bytes must still exist on disk (never silently overwritten)");
}

static void test_legacy_fixtures(void) {
    /* 裸档（v27）与四个 CSAV 信封档（v29 / v30 / v33 / v34）。
       每个夹具录入时的状态都是 level=3 / sanity=61.5 / pos=(12.5,9.5)。 */
    /* wantPayload = 该夹具里 SC_LEGACY29 块的真实字节数（裸档取文件长度） */
    static const struct { const char* file; int ver; int payload; } files[] = {
        { "sav_v2_3_6.sav",   27,  6404 },
        { "sav_v2_3_9.sav",   29,  6480 },
        { "sav_v2_4-rc.sav",  30,  6488 },
        { "sav_v2_4.sav",     33, 12412 },
        { "sav_v2_4_1.sav",   34, 12428 }
    };
    int ok = 0, total = 0;
    size_t i;

    fprintf(stderr, "  ---- 历史存档迁移（tests/fixtures/saves）----\n");
    for (i = 0; i < sizeof(files) / sizeof(files[0]); i++)
        test_legacy_fixture_one(files[i].file, files[i].ver, files[i].payload, &ok, &total);

    fprintf(stderr, "  ---- 迁移结果: %d/%d 正确 ----\n", ok, total);
    checks += total;   /* 每个夹具都算一次检查，别让汇总把覆盖数吃掉 */
    CHECK(ok == total, "every historical save must migrate with identical key state");
    /* 第 2 轮：读完老档之后难度必须是"标准"，不能因为字段缺失变成轻松 */
    { extern int difficulty; CHECK(difficulty == 1,
        "a legacy save without a difficulty field must load as NORMAL"); }
}

static void test_v33_save_is_accepted(void) {
    extern int echoBolts, decoys, phaseBeacons, jumperSpawnedRun;
    extern const char* SavePathForSlot(int, int, char*, size_t);

    clear_meta(); StartFreshTestRun();
    runInProgress = 1;
    SaveGame();                       /* 先把目录和路径建出来 */
    CHECK(g_saveState == 1, "prerequisite save written");

    /* 自己造一份 v33 档：当前布局的前缀 + 版本号 33 */
    {
        SaveBlob b;
        memset(&b, 0, sizeof(b));
        b.magic   = SAVE_MAGIC;
        b.version = 33;               /* 上一版 */
        /* 必须标成"有进行中的对局"，否则 LoadSettings 读成功之后
           会按"没有可继续的存档"返回 0 —— 那是另一条退出路径，
           会让这条用例看起来像"v33 被版本校验拒了"。 */
        b.hasRun = 0;
        b.flares  = 7;                /* 用来证明"前缀字段没丢" */
        b.bankGoldSave = 4242;
        b.echoBolts = 9;              /* 老档里这几个字段**不存在**，填垃圾值 */
        b.decoys = 9;
        b.phaseBeacons = 9;
        b.jumperSpawnedRun = 9;

        /* ==================================================================
         * 写遍**所有候选路径 × 所有槽**。
         * 第一次只写了槽 0 的候选 0，结果 LoadSettings 读的是别的路径，
         * 拿到的还是上一步的 v34 档 —— 用例假失败。
         * SavePathForSlot 是导出的，所以这里可以老老实实全覆盖。
         * ================================================================ */
        /* v33 档 = 一直写到 echoBolts 之前（v34 才开始有那四个字段）。
           用 offsetof 表达，以后再加字段也不会算错 —— 原来是
           sizeof - 4*int，v35 多了一个 int 之后就偏了 4 字节。 */
        size_t legacyLen = offsetof(SaveBlob, echoBolts);
        int written = 0;
        for (int slot = 0; slot < 3; slot++) {
            for (int cand = 0; cand < 6; cand++) {
                char p[MAX_PATH];
                SavePathForSlot(cand, slot, p, sizeof(p));
                if (!p[0]) continue;
                FILE* f = fopen(p, "wb");
                if (!f) continue;
                fwrite(&b, 1, legacyLen, f);
                fclose(f);
                written++;
                char bak[MAX_PATH + 16];
                snprintf(bak, sizeof(bak), "%s.bak", p);
                FILE* fb = fopen(bak, "wb");
                if (fb) { fwrite(&b, 1, legacyLen, fb); fclose(fb); }
            }
        }
        CHECK(written > 0, "the v33 fixture must reach at least one real save path");
    }

    echoBolts = decoys = phaseBeacons = jumperSpawnedRun = -1;
    CHECK(!LoadSettings() && !g_saveError && SaveTestBlob()->migratedFromV47==33, "a v33 save must NOT be rejected by the version gate");
    /* LoadSettings 只把数据填进 g_save；全局变量是在 ContinueRun 里灌回来的。
       不调这一步，断言检查的还是测试自己设的 -1。 */
    ContinueRun();

    /* 尾部四项在老档里不存在 → 必须是 0，而不是垃圾值 */
    CHECK(SaveTestBlob()->echoBolts == 0 && SaveTestBlob()->decoys == 0 && SaveTestBlob()->phaseBeacons == 0 && SaveTestBlob()->jumperSpawnedRun == 0,
          "fields appended in v34 must read as 0 from a v33 save");
    /* 前缀字段必须原样保留 */
    {
        extern const SaveBlob* SaveTestBlob(void);
        const SaveBlob* blob = SaveTestBlob();
        CHECK(blob->flares == 7,
              "v33 prefix fields must survive the v33->v34 hand-off");
        CHECK(blob->bankGoldSave == 4242,
              "v33 economy fields must survive the v33->v34 hand-off");
    }
}

static void test_wallet_save(void) {
    clear_meta();bankGold=1000;bankHistMax=1000;LoopBeginBankEdit();bankCarryPct=5;
    LoopConfirmBankEdit();CHECK(LoopBankWarn() && bankGold==1000,"25 percent needs confirmation");
    CanityKeyDown(VK_RIGHT,0);CanityKeyUp(VK_RIGHT);LoopConfirmBankEdit();
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    CHECK(bankGold==750 && carryGold==250 && carryAtRunStart==250,"opening withdrawal stays in the player's pocket");
    carryGold=350;WalletSettle(1,100);CHECK(bankGold==1125,"settlement returns principal plus multiplied profit once");
    static const int refundsLegacy[]={35,28,21,15};
    static const int refunds256[]={40,32,24,15};
    const int* refunds=CanityRules256Active()?refunds256:refundsLegacy;
    for(int tier=0;tier<4;tier++) {
        ThreatTierRestore(currentLevel,tier,ThreatTierCommittedPlan());
        carryGold=101;
        CHECK(WalletPreviewSettle(0,0)==refunds[tier],"death refund follows the floor tier");
    }
    WalletSettle(0,0);CHECK(bankGold==1140,"highest tier pays the rounded 15 percent refund");
    CHECK(carryGold==0 && carryAtRunStart==0,"settlement cannot be paid a second time");
    bankGold=6543;bankHistMax=8000;LoopBankRestoreReference(3,1);carryGold=321;carryAtRunStart=200;
    knockCountRun=7;throwHitCountRun=8;echoCellsTotalRun=99;
    skillRank[29]=2;g_achievements[4].unlocked=1;g_achievements[4].progress=15;
    bestiarySeen=1;BestiaryMarkEscaped(0);BestiaryMarkEscaped(0);BestiaryMarkEscaped(0);
    runInProgress=1;SaveGame();CHECK(g_saveState==1,"save write succeeds");
    bankGold=0;carryGold=0;carryAtRunStart=0;skillRank[29]=0;g_achievements[4].unlocked=0;
    CHECK(LoadSettings(),"unfinished run can be loaded");
    int savedCarry,savedPlan;LoopBankSavedPreferences(&savedCarry,&savedPlan);
    CHECK(bankGold==6543 && bankCarryPct==0 && savedCarry==3,"restore reference but never withdraw on startup");
    CHECK(g_achievements[4].unlocked && skillRank[29]==2,"persistent achievements and new skills survive restart");
    InitAchievements();CHECK(g_achievements[4].unlocked,"opening achievements preserves unlocks");
    CHECK(BestiaryStage(0)==BST_COUNTER,"bestiary knowledge survives restart");
    ContinueRun();CHECK(carryGold==321 && carryAtRunStart==200,"saved carry and principal are distinct");
    CHECK(knockCountRun==7 && throwHitCountRun==8 && echoCellsTotalRun==99,"run counters survive resume");
    /* ==================================================================
     * v25 夹具：**必须是真正的 v25 布局**
     * ------------------------------------------------------------------
     * v25 与当前布局有**两处**不同，必须同时还原：
     *   ① Container 32 字节（现在是 40）—— 差 64 字节
     *   ② 地图 24x24（现在是 36x36）—— worldMap + explored 差 5760 字节
     *
     * 而且地图那一处**不能整段拷**：老档是 y*24+x 的行主序，
     * 新结构是 y*36+x，必须逐格重排（这正是 LoadLegacyBlob 做的事）。
     * 这个夹具是它的逆变换 —— 所以这条用例同时验证方向两边都对。
     * ================================================================ */
    {
        SaveBlob cur;
        memset(&cur, 0, sizeof(cur));
        cur.magic = SAVE_MAGIC;
        cur.version = 25;
        cur.bankGoldSave = 4567;
        cur.bankHistMaxSave = 8000;
        cur.skillRank[1] = 1;
        cur.hasRun = 0;
        /* 地图里放点可辨认的内容，用来验证"逐格重排"真的对 */
        cur.worldMap[1][1] = 0;
        cur.worldMap[5][7] = 0;
        cur.worldMap[20][18] = 0;
        cur.worldMap[1][2] = 1;   /* 一格墙：验证"原本是墙的仍然是墙" */
        cur.explored[3][4] = 1;

        static unsigned char legacy[sizeof(SaveBlob) * 2];
        memset(legacy, 0, sizeof(legacy));

        const size_t contOff    = offsetof(SaveBlob, cont);
        /* 老档只有 **8** 个槽位；MAX_CONTAINERS 现在是 12，
           这里若跟着新常量走，夹具就不是 v25 而是"v25 但 12 槽"，测不出真问题。 */
        const size_t oldContSz  = 32u * 8u;                  /* 256 */
        const int    oldMapW    = 24, oldMapH = 24;
        const size_t oldMapSz   = (size_t)oldMapW * oldMapH * sizeof(int);
        const size_t newTailOff = offsetof(SaveBlob, flares);
        const size_t cutOff     = offsetof(SaveBlob, dailyQuestDate);
        size_t w = 0;

        /* ① 前缀（cont 之前完全相同） */
        memcpy(legacy, &cur, contOff);
        w = contOff;

        /* ② 8 条 32 字节 Container */
        for (int ci = 0; ci < 8; ci++) {
            unsigned char* dst = legacy + w;
            const Container* src = &cur.cont[ci];
            memcpy(dst + 0,  &src->x,        sizeof(float));
            memcpy(dst + 4,  &src->y,        sizeof(float));
            memcpy(dst + 8,  &src->active,   sizeof(int));
            memcpy(dst + 12, &src->searched, sizeof(int));
            memcpy(dst + 16, &src->content,  sizeof(int));
            memcpy(dst + 20, &src->locked,   sizeof(int));
            memcpy(dst + 24, &src->lockType, sizeof(int));
            memcpy(dst + 28, &src->lockCode, sizeof(int));
            w += 32u;
        }

        /* ③ worldMap 24x24（逐格） */
        for (int y = 0; y < oldMapH; y++)
            for (int x = 0; x < oldMapW; x++) {
                int v = cur.worldMap[y][x];
                memcpy(legacy + w, &v, sizeof(int));
                w += sizeof(int);
            }
        /* ④ explored 24x24 */
        for (int y = 0; y < oldMapH; y++)
            for (int x = 0; x < oldMapW; x++) {
                int v = cur.explored[y][x];
                memcpy(legacy + w, &v, sizeof(int));
                w += sizeof(int);
            }
        CHECK(w == contOff + oldContSz + 2 * oldMapSz,
              "the v25 fixture must lay out exactly like the old struct");

        /* ⑤ 尾部（flares 之后到 v25 截断点） */
        {
            size_t tailLen = cutOff - newTailOff;
            memcpy(legacy + w, (const unsigned char*)&cur + newTailOff, tailLen);
            w += tailLen;
        }

        const char* dir = getenv("CANITY_DATA_DIR");
        char path[MAX_PATH];
        for (int slot = 0; slot < 3; slot++) {
            char p3[MAX_PATH];
            snprintf(p3, sizeof(p3), "%s\\canity-p20-%d.sav", dir, slot);
            remove(p3);
            snprintf(p3, sizeof(p3), "%s\\canity-p20-%d.sav.bak", dir, slot);
            remove(p3);
        }
        snprintf(path, sizeof(path), "%s\\canity-p20-0.sav", dir);
        FILE* f = fopen(path, "wb");
        CHECK(f != NULL, "create isolated v25 fixture");
        CHECK(fwrite(legacy, 1, w, f) == w, "write the whole v25 fixture");
        fclose(f);

        CHECK(sizeof(SaveBlob) > w,
              "the legacy fixture must be shorter than the current struct");
    }
    CHECK(!LoadSettings() && !g_saveError && SaveTestBlob()->migratedFromV47==25, "v25 hub stays readable");
    CHECK(bankGold == 4567 && skillRank[1] == 1,
          "v25 migration keeps bank and skill progress");
    /* 地图逐格重排必须对：这三格是空地，其余边缘必须是墙 */
    {
        /* 查的是 **g_save**（LoadSettings 填的就是它）——
           运行时的 worldMap 要到 ContinueRun 才灌回，这里查它会读到旧值。 */
        const SaveBlob* b = SaveTestBlob();
        CHECK(b != NULL, "the loaded blob must be readable");
        if (b) {
            CHECK(b->worldMap[1][1] == 0, "legacy map cell (1,1) must survive the re-index");
            CHECK(b->worldMap[5][7] == 0, "legacy map cell (5,7) must survive the re-index");
            CHECK(b->worldMap[20][18] == 0, "legacy map cell (20,18) must survive the re-index");
            CHECK(b->worldMap[1][2] == 1,
                  "cells that were walls in the legacy map must stay walls");
            CHECK(b->worldMap[MAP_HEIGHT - 1][MAP_WIDTH - 1] == 1,
                  "the area outside a 24x24 legacy map must be filled with walls");
        }
    }
}

static void test_save_unknown_chunk_roundtrip(void) {
    extern int SaveTestSerialize(const SaveBlob*, unsigned char**);
    extern int SaveTestDeserialize(const void*, long, SaveBlob*);

    /* ---- ① 手搓：已知块 + 未知块 ---- */
    static SaveBlob blob;
    memset(&blob, 0, sizeof(blob));
    blob.magic = SAVE_MAGIC;
    blob.version = SAVE_VERSION;
    blob.lang = 0;

    static const unsigned char unknown[12] = {
        0xDE, 0xAD, 0xBE, 0xEF, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08
    };

    static unsigned char buf[sizeof(SaveBlob)+sizeof(SaveEnvelope)+sizeof(SaveChunkDesc)*2+sizeof(unknown)+256];
    SaveChunkDesc d[2];
    const void* body[2];
    d[0].id = SC_LEGACY29; d[0].schema = 1; d[0].size = (unsigned)sizeof(blob);
    body[0] = &blob;
    d[1].id = 0x7777;      d[1].schema = 9; d[1].size = (unsigned)sizeof(unknown);
    body[1] = unknown;

    int pay = SaveContainerPack(d, body, 2, buf + sizeof(SaveEnvelope),
                                (int)(sizeof(buf) - sizeof(SaveEnvelope)), NULL);
    CHECK(pay > 0, "test fixture: two-chunk payload must pack");
    SaveEnvelope h;
    SaveEnvelopeSeal(&h, buf + sizeof(SaveEnvelope), pay, 1111u);
    memcpy(buf, &h, sizeof(h));
    int total = (int)sizeof(SaveEnvelope) + pay;

    /* ---- ② 反序列化 ---- */
    static SaveBlob loaded;
    CHECK(SaveTestDeserialize(buf, total, &loaded) != 0,
          "a valid two-chunk CSAV must load");
    CHECK(loaded.lang == 0, "test fixture: lang starts at 0");

    /* ---- ③ 改一个已知字段 ---- */
    loaded.lang = 7;

    /* ---- ④ 重新序列化 ---- */
    unsigned char* out = NULL;
    int outLen = SaveTestSerialize(&loaded, &out);
    CHECK(outLen > 0 && out != NULL, "re-serializing a loaded save must succeed");

    if (outLen > 0 && out) {
        /* ---- ⑤ 未知块必须逐字节保留 ---- */
        const void* got = NULL;
        int gotLen = 0;
        CHECK(SaveContainerFind(out + sizeof(SaveEnvelope), outLen - (int)sizeof(SaveEnvelope),
                                0x7777, &got, &gotLen) == 1,
              "unknown chunk 0x7777 must survive a load-modify-save cycle");
        CHECK(gotLen == (int)sizeof(unknown),
              "unknown chunk must keep its size");
        CHECK(got && memcmp(got, unknown, sizeof(unknown)) == 0,
              "unknown chunk must keep its bytes exactly");

        /* ---- ⑥ 已知块是新内容 ---- */
        SaveEnvelope nh;
        memcpy(&nh, out, sizeof(nh));
        CHECK(SaveEnvelopeValid(&nh, out + sizeof(SaveEnvelope),
                                outLen - (int)sizeof(SaveEnvelope)) == 1,
              "re-serialized envelope must carry a valid checksum");

        const void* kb = NULL;
        int klen = 0;
        CHECK(SaveContainerFind(out + sizeof(SaveEnvelope), outLen - (int)sizeof(SaveEnvelope),
                                SC_LEGACY29, &kb, &klen) == 1,
              "known chunk must still be present");
        if (kb && klen >= (int)sizeof(SaveBlob)) {
            SaveBlob check;
            memcpy(&check, kb, sizeof(check));
            CHECK(check.lang == 7, "the modified field must be persisted in the known chunk");
        }

        /* 块顺序：已知块在前、未知块在后（原位替换） */
        {
            SaveChunkDesc first;
            CHECK(SaveContainerAt(out + sizeof(SaveEnvelope),
                                  outLen - (int)sizeof(SaveEnvelope), 0, &first, NULL) == 1,
                  "chunk 0 must be readable");
            CHECK(first.id == SC_LEGACY29,
                  "chunk order must be preserved (known chunk stays in place)");
        }

        free(out);
    }

    /* ---- ⑦ 重复 ID 必须被拒绝，而不是静默挑一份 ---- */
    {
        unsigned char dup[4096];
        SaveChunkDesc dd[2];
        const void* db[2];
        dd[0].id = 0x7777; dd[0].schema = 1; dd[0].size = 4; db[0] = unknown;
        dd[1].id = 0x7777; dd[1].schema = 1; dd[1].size = 4; db[1] = unknown + 4;
        int dp = SaveContainerPack(dd, db, 2, dup + sizeof(SaveEnvelope),
                                   (int)(sizeof(dup) - sizeof(SaveEnvelope)), NULL);
        CHECK(dp > 0, "test fixture: duplicate-id payload must pack");
        SaveEnvelope dh;
        SaveEnvelopeSeal(&dh, dup + sizeof(SaveEnvelope), dp, 2222u);
        memcpy(dup, &dh, sizeof(dh));

        static SaveBlob dloaded;
        CHECK(SaveTestDeserialize(dup, (int)sizeof(SaveEnvelope) + dp, &dloaded) == 0,
              "a save with duplicate chunk ids must be rejected");
    }

    /* 收尾：让后续用例从干净状态开始（carry 已被置为只读） */
    {
        static SaveBlob clean;
        memset(&clean, 0, sizeof(clean));
        clean.magic = SAVE_MAGIC;
        clean.version = SAVE_VERSION;
        unsigned char* cout = NULL;
        int cl = SaveTestSerialize(&clean, &cout);
        if (cout) free(cout);
        (void)cl;
    }
}

static void test_save_backend_errors(void) {
    extern int SaveBackendWrite(const char*, const void*, size_t);
    unsigned char buf[32];
    memset(buf, 0x5A, sizeof(buf));

    CHECK(SaveBackendWrite(NULL, buf, sizeof(buf)) != 0,
          "SaveBackendWrite must reject a NULL path");
    CHECK(SaveBackendWrite("", buf, sizeof(buf)) != 0,
          "SaveBackendWrite must reject an empty path");

    /* 目录不存在 → CreateFile 失败 → 必须返回系统错误码，不能返回 0 */
    {
        const char* dir = getenv("CANITY_DATA_DIR");
        CHECK(dir != NULL, "CANITY_DATA_DIR must be set");
        if (dir) {
            char bad[MAX_PATH];
            snprintf(bad, sizeof(bad), "%s\\__no_such_dir__\\x.sav", dir);
            CHECK(SaveBackendWrite(bad, buf, sizeof(buf)) != 0,
                  "SaveBackendWrite must fail when the directory does not exist");
        }
    }
}


/* ==================================================================
 * 2026-11-08（第 2 轮）：难度档位
 * ------------------------------------------------------------------
 * 玩家反馈分两类：「太难，每次都硬吃」和「不恐怖，好安全」。
 * 同一套参数满足不了两端 → 做成三档，只调六个可感知的量。
 * 这里锁的是"三档必须真的不同"和"存档往返不丢"。
 * ================================================================ */

#include "difficulty.h"

static void test_difficulty_multipliers_differ(void) {
    int saved = difficulty;

    difficulty = DIFF_EASY;
    {
        float t = DiffThreatIntervalMul(), s2 = DiffSanityDrainMul();
        float w = DiffWardenBlockAdd(), q = DiffQteWindowMul();
        difficulty = DIFF_NORMAL;
        CHECK(t > DiffThreatIntervalMul(), "easy must spawn threats less often than normal");
        CHECK(s2 < DiffSanityDrainMul(), "easy must drain sanity slower than normal");
        CHECK(w < DiffWardenBlockAdd(), "easy must shorten the warden block");
        CHECK(q > DiffQteWindowMul() && q > 0.0f, "easy must widen the QTE window");
    }

    difficulty = DIFF_HARD;
    {
        float t = DiffThreatIntervalMul(), s2 = DiffSanityDrainMul();
        difficulty = DIFF_NORMAL;
        CHECK(t < DiffThreatIntervalMul(), "hardcore must spawn threats more often");
        CHECK(s2 > DiffSanityDrainMul(), "hardcore must drain sanity faster");
    }

    /* 标准档必须是恒等值 —— 否则"默认手感"就被悄悄改了 */
    difficulty = DIFF_NORMAL;
    CHECK(DiffThreatIntervalMul() == 1.0f && DiffSanityDrainMul() == 1.0f &&
          DiffWrenchWindowMul() == 1.0f,
          "the normal difficulty must be the identity (no hidden rebalance)");
    CHECK(DiffWardenBlockAdd() == 0.0f, "normal must not shift the warden block");

    difficulty = saved;
}

static void test_difficulty_roundtrips_through_save(void) {
    extern const SaveBlob* SaveTestBlob(void);
    int saved = difficulty;

    clear_meta(); StartFreshTestRun();
    runInProgress = 1;
    difficulty = DIFF_HARD;
    SaveGame();
    {
        const SaveBlob* b = SaveTestBlob();
        CHECK(b->difficultyPlus1 == DIFF_HARD + 1,
              "hardcore must be stored as 3 (difficulty+1), not 2");
    }

    /* 读回来 */
    difficulty = DIFF_EASY;
    CHECK(LoadSettings(), "save must load back");
    CHECK(difficulty == DIFF_HARD, "difficulty must survive a save/load round trip");

    /* 老档语义：字段为 0 → 标准，不是轻松 */
    difficulty = saved;
}

static void test_continue_rejects_invalid_exit_and_facing(void) {
    clear_meta(); StartFreshTestRun();
    runInProgress = 1;
    SaveTestClearReadOnly();
    exitX = -1000.0f; exitY = NAN;
    dirX = NAN; dirY = 0.0f;
    SaveGame();
    ContinueRun();
    CHECK(exitX >= 1.0f && exitX <= MAP_WIDTH - 1.0f &&
          exitY >= 1.0f && exitY <= MAP_HEIGHT - 1.0f,
          "clamped saved exits cannot be overwritten by raw coordinates later");
    CHECK(dirX == 1.0f && dirY == 0.0f,
          "invalid saved facing falls back to a finite camera direction");
    exitX = 2.5f; exitY = 3.5f;
    dirX = 3.0f; dirY = 4.0f;
    SaveGame();
    ContinueRun();
    CHECK(fabsf(dirX - 0.6f) < 0.0001f && fabsf(dirY - 0.8f) < 0.0001f,
          "finite nonunit saved facing is normalized before camera setup");
}

static void test_saving_preserves_live_skill_ranks(void) {
    clear_meta(); StartFreshTestRun(); SaveTestClearReadOnly();
    runInProgress = 1;
    int expected[SKILL_COUNT];
    for (int id = 0; id < SKILL_COUNT; id++) {
        expected[id] = SkillIsPlayerFacing(id) ? skillDefs[id].maxRank : 0;
        skillRank[id] = expected[id];
    }
    SaveGame();
    CHECK(memcmp(expected, skillRank, sizeof(expected)) == 0,
          "serialization must not restore zeroed saved ranks into live skills");
    const SaveBlob* blob = SaveTestBlob();
    for (int id = 0; id < SKILL_COUNT; id++) {
        if(!SkillIsPlayerFacing(id))continue;
        int stored = id < 26 ? blob->skillRank[id] :
                     id < 30 ? blob->extraSkillRanks[id-26] :
                     id < 41 ? blob->archetypeRanks[id-30] :
                     id < 45 ? blob->metaExpansionRanks[id-41] : blob->commonSkillRanks[id-45];
        CHECK(stored == expected[id], "every player skill persists to its stable storage region");
    }
    memset(skillRank, 0, sizeof(skillRank));
    ContinueRun();
    CHECK(memcmp(expected, skillRank, sizeof(expected)) == 0,
          "all player skills, including archetypes, survive a save/continue roundtrip");
}

static void test_v37_prefix_is_migrated_to_current(void) {
    clear_meta(); StartFreshTestRun(); SaveTestClearReadOnly();
    runInProgress = 1;
    SaveGame();
    SaveBlob legacy = *SaveTestBlob();
    legacy.version = 37; legacy.hasRun=0;
    legacy.archetypeRanks[0] = 1;
    legacy.musicVolume = 0.65f;
    int written = 0;
    for (int slot = 0; slot < 3; slot++) for (int cand = 0; cand < 6; cand++) {
        char path[MAX_PATH];
        SavePathForSlot(cand, slot, path, sizeof(path));
        FILE* file = fopen(path, "wb");
        if (!file) continue;
        size_t size = offsetof(SaveBlob, bestiaryExtraKnowledge);
        int ok = fwrite(&legacy, 1, size, file) == size;
        fclose(file);
        written += ok;
    }
    CHECK(written > 0, "v37 migration fixture must be written");
    CHECK(!LoadSettings() && !g_saveError && SaveTestBlob()->migratedFromV47==37, "v37 hub prefix migrates");
    CHECK(SaveTestBlob()->version == SAVE_VERSION, "v37 must be promoted without archiving a supported save");
    CHECK(skillRank[SK_GHOST_BREATH] == 1, "v37 archetype ranks keep their original slots");
    CHECK(fabsf(SaveTestBlob()->musicVolume - 0.65f) < 0.0001f, "migration keeps independent music volume");
    CHECK(SaveTestBlob()->bestiaryExtraKnowledge[0] == 0 &&
          SaveTestBlob()->bestiaryExtraKnowledge[1] == 0 &&
          SaveTestBlob()->bestiaryExtraKnowledge[2] == 0,
          "missing mimic extension defaults to zero, never reads adjacent settings bytes");
}

/* Checked-in synthetic prefix files exercise every supported append-only version.
 * They are independent bytes, not generated from SaveBlob while tests run. */
static void test_append_only_migration_contract_files(void){
    for(int version=35;version<=43;version++){
        char source[128],target[MAX_PATH],backup[MAX_PATH+32];
        snprintf(source,sizeof(source),"tests/fixtures/saves/synthetic_v%d.sav",version);
        SavePathForSlot(0,0,target,sizeof(target));
        CHECK(fixture_hub_copy(source,target),"synthetic hub migration contract exists");
        unsigned char before[65536];long z=SaveBackendRead(target,before,sizeof before);
        SaveTestClearReadOnly();g_saveSlot=0;trainingMode=0;runInProgress=0;currentState=STATE_MAIN_MENU;
        CHECK(!LoadSettings() && !g_saveError && SaveTestBlob()->migratedFromV47==(unsigned)version,"v35-v43 hub migration commits");
        const SaveBlob* blob=SaveTestBlob();
        CHECK(blob->version==SAVE_VERSION && blob->level==3,"migration promotes version without losing level");
        CHECK(blob->resIndex==1 && blob->scale==1,"migration preserves explicit display choices");
        CHECK(fabsf(blob->musicVolume-.65f)<.0001f,"migration preserves independent music volume");
        snprintf(backup,sizeof(backup),"%s.v%d.bak",target,version);
        unsigned char old[65536],copy[65536];
        long n=SaveBackendRead(source,old,sizeof(old)),m=SaveBackendRead(backup,copy,sizeof(copy));
        CHECK(n>0 && z==m && !memcmp(before,copy,(size_t)m),"migration retains byte-identical imported hub backup");
        if(version<40)CHECK(blob->commonSkillRanks[0]==0,"missing newer ranks default to zero");
        SaveGame();
        CHECK(g_saveState==1,"migrated progress can be saved in the new format");
        CHECK(!LoadSettings() && !g_saveError && SaveTestBlob()->migratedFromV47==(unsigned)version,"migrated hub reopens");
        CHECK(SaveTestBlob()->resIndex==1 && SaveTestBlob()->scale==1,"display choices survive a second round trip");
    }
    CHECK(SaveBackendPreserveVersion("tests/fixtures/saves/does-not-exist.sav",37)!=0,
          "a missing original cannot be reported as backed up");
}


#include "player_tick.h"
#include "loop_private.h"
#include "lockbox.h"
#include "calibration.h"
static void test_stable_training_and_snapshot(void){
    clear_meta();StartFreshTestRun();carryGold=10000;
    CHECK(BenchTryBuy(BENCH_ENDURANCE)==1,"training reset fixture buys a real run node");
    for(int rank=0;rank<RUN_UPG_MAX;rank++){CHECK(RunUpgTryBuy(0)==0,"fixture buys each upgrade rank");}ThreatAdd(5);counterKillUsed=1;
    lockActive=1;int beforeLevel=currentLevel;CanityKeyDown('B',0);
    CHECK(!guideMode && lockActive && currentLevel==beforeLevel,"B cannot escape a lock modal into training");lockActive=0;
    LoopQueueStart(START_GUIDE,0);StartGame();
    CHECK(trainingMode && guideMode,"guide entry succeeds outside modals");
    CHECK(!BenchHas(BENCH_ENDURANCE) && RunUpgLevel(0)==0 && ThreatValue()==0,"training resets all per-run upgrades and threat");
    CHECK(counterKillUsed==0,"a new run rearms the once-per-run counter");
    sanity=61;battery=47;hiddenIn=-1;PlayerTickVitals(300,0);PlayerTickBattery(300);
    CHECK(sanity==61 && battery==47,"training cannot lose passive sanity or battery");
    int bank=WalletBank();carryGold=1200;WalletSettle(0,0);
    CHECK(WalletBank()==bank && carryGold==0,"practice money never enters real death settlement");
    StartFreshTestRun();counterKillUsed=1;
    MoneyBagDropAt(posX,posY,73);SaveGame();CHECK(g_saveState==1,"money and counter snapshot saves");
    MoneyBagsResetForNewFloor();counterKillUsed=0;CHECK(LoadSettings(),"v45 money snapshot loads");ContinueRun();
    int total=0;for(int i=0;i<MAX_MONEYBAG;i++)total+=MoneyBagAmount(i);
    CHECK(total==73 && counterKillUsed==1,"ground money and consumed counter survive continue");
    LoopQueueStart(START_DAILY,0);StartGame();
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    /* No-wrench days legitimately reject saved knock objectives. Test the
       independent save/guide behavior with an always-valid cumulative task. */
    int daily[15]={DQ_THROW,8,4,0,0,(int)DailySeedToday(),0,0};daily[7+DQ_THROW]=4;
    DailyResetProfile();DailyLoadFrom(daily);throwHitCountRun=4;
    CHECK(DailyCurrent()==4,"valid cumulative sample accepted before guide detour");
    SaveGame();CHECK(g_saveState==1,"daily observation snapshot commits");
    LoopQueueStart(START_GUIDE,0);StartGame();ContinueRun();DailyObserve(DQ_THROW,5);
    CHECK(DailyCurrent()==5,"guide detour and continue restore daily observation baseline");
    CalibResetRun();ResetRunModeFlags();
}
static void test_stable_slots_and_backups(void){
    clear_meta();StartFreshTestRun();SaveGame();ResetRunModeFlags();currentState=STATE_MAIN_MENU;
    int oldBank=WalletBank();
    CHECK(SaveSelectSlot(1),"selecting another slot is an explicit load transaction");
    CHECK(g_saveSlot==1 && WalletBank()==0,"empty slot cannot inherit the outgoing bank");
    WalletAddBank(321);SaveGame();
    CHECK(SaveSelectSlot(0) && WalletBank()==oldBank,"switch back loads the first profile without overwriting it");
    CHECK(SaveSelectSlot(1) && WalletBank()==321,"second profile retains its own bank");
    runInProgress=1;CHECK(!SaveSelectSlot(2) && g_saveSlot==1,"changing slot is blocked during a live run");
    runInProgress=0;CHECK(SaveSelectSlot(0),"slot zero restored for following tests");
    StartFreshTestRun();SaveGame();SaveGame();
    char path[MAX_PATH],backup[MAX_PATH+8];SavePathForSlot(0,0,path,sizeof(path));snprintf(backup,sizeof(backup),"%s.bak",path);
    unsigned char* old=malloc(65536);unsigned char* now=malloc(65536);
    CHECK(old && now,"backup comparison buffers allocated");
    if(old && now){
        long n=SaveBackendRead(backup,old,65536);CHECK(n>0,"good previous save is backed up");
        FILE* f=fopen(path,"wb");if(f){fwrite("bad",1,3,f);fclose(f);}
        SaveGame();long m=SaveBackendRead(backup,now,65536);
        CHECK(g_saveState==1 && n==m && n>0 && !memcmp(old,now,(size_t)n),"bad primary cannot overwrite a good backup during save");
    }
    free(old);free(now);
}

static void test_historical_v31_v32_layouts(void){
    for(int version=31;version<=32;version++){
        char source[MAX_PATH],target[MAX_PATH],backup[MAX_PATH+8];
        snprintf(source,sizeof(source),"tests/fixtures/saves/layout_contract_v%d.sav",version);
        g_saveSlot=0;trainingMode=0;runInProgress=0;currentState=STATE_MAIN_MENU;
        SavePathForSlot(0,0,target,sizeof(target));snprintf(backup,sizeof(backup),"%s.bak",target);remove(backup);
        CHECK(fixture_hub_copy(source,target),"historical-header hub layout contract copied");
        SaveTestClearReadOnly();CHECK(!LoadSettings() && !g_saveError && SaveTestBlob()->migratedFromV47==(unsigned)version,"v31 and v32 settled profiles migrate");
        CHECK(SaveTestBlob()->version==SAVE_VERSION,"historical-header layout promotes to current save format");
        CHECK(fabsf(musicVolumeF-.65f)<.001f && SaveTestBlob()->dynamicRes==0 && gameCleared==1,"post-repack presence flags preserve music display and completion settings");
        ContinueRun();
        CHECK(SaveTestBlob()->level==3 && SaveTestBlob()->nContainers==2 && fabsf(SaveTestBlob()->cont[0].x-8.5f)<.01f,"v31 container expansion preserves map and container positions");
        CHECK(fabsf(SaveTestBlob()->posX-3.5f)<.01f && fabsf(SaveTestBlob()->posY-3.5f)<.01f,"historical map coordinates survive migration");
    }
}
/* 2.4.6-RC deletion and bounded-diagnostics regressions. */
static void test_rc246_delete_results(void) {
    clear_meta();SaveTestClearReadOnly();StartFreshTestRun();SaveGame();
    CHECK(g_saveState==1,"delete fixture has a real save");
    char path[MAX_PATH];SavePathForSlot(0,g_saveSlot,path,sizeof(path));
    CHECK(PlatPathExists(path)==1,"existing save is distinguished from missing");
#ifndef CANITY_WEB
    hasSave=1;
    HANDLE held=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,
                            FILE_ATTRIBUTE_NORMAL,NULL);
    CHECK(held!=INVALID_HANDLE_VALUE,"fixture holds the save without delete sharing");
    if(held!=INVALID_HANDLE_VALUE){
        DeleteSave();
        CHECK(g_saveState==2 && g_saveError==ERROR_SHARING_VIOLATION,
              "delete reports the real sharing error");
        CHECK(hasSave && runInProgress && SaveHasPendingRun(),
              "failed cleanup keeps all in-memory run flags");
        CHECK(PlatPathExists(path)==1,"locked primary remains available for recovery");
        CloseHandle(held);
    }
#endif
    DeleteSave();
    CHECK(g_saveState==1 && g_saveError==0,"successful cleanup is not reported as failure");
    CHECK(!hasSave && !runInProgress && !SaveHasPendingRun(),"successful cleanup clears run flags");
    CHECK(PlatPathExists(path)==0 && PlatDeletePath(path)==1,
          "already missing is an explicit non-error deletion outcome");
    DeleteSave();CHECK(g_saveState==1,"repeated deletion is idempotent");
}

static void test_rc246_log_bound(void) {
#ifndef CANITY_WEB
    const char* directory=getenv("CANITY_DATA_DIR");
    CHECK(directory && directory[0],"log fixture uses an isolated save directory");
    if(!directory || !directory[0])return;
    char message[560];memset(message,'x',sizeof(message)-1);message[sizeof(message)-1]=0;
    for(int i=0;i<700;i++)SaveDiag("ROTATION %d %s",i,message);
    CHECK(g_saveLogPath[0]!=0,"diagnostics expose the actual log destination");
    FILE* file=fopen(g_saveLogPath,"rb");
    CHECK(file!=NULL,"diagnostic output is available");
    if(file){fseek(file,0,SEEK_END);long bytes=ftell(file);fclose(file);
        CHECK(bytes>0 && bytes<=256L*1024L,"long-running diagnostics are bounded to 256 KiB");}
#endif
}

static void test_full_chunk_capacity_and_schemas(void) {
    extern int SaveTestSerialize(const SaveBlob*, unsigned char**);
    extern int SaveTestDeserialize(const void*, long, SaveBlob*);
    static SaveBlob blob, loaded;
    memset(&blob,0,sizeof(blob));blob.magic=SAVE_MAGIC;blob.version=SAVE_VERSION;
    SaveChunkDesc chunks[SAVE_MAX_CHUNKS];const void* bodies[SAVE_MAX_CHUNKS];
    unsigned char values[SAVE_MAX_CHUNKS];
    chunks[0]=(SaveChunkDesc){SC_LEGACY29,1,sizeof(blob)};bodies[0]=&blob;
    for(int i=1;i<SAVE_MAX_CHUNKS;i++) {
        values[i]=(unsigned char)i;bodies[i]=&values[i];
        chunks[i]=(SaveChunkDesc){(unsigned short)(0x7000+i),9,1};
    }
    size_t cap=sizeof(blob)+4096;unsigned char* bytes=malloc(cap);
    CHECK(bytes!=NULL,"64-chunk fixture allocation");if(!bytes)return;
    int pay=SaveContainerPack(chunks,bodies,SAVE_MAX_CHUNKS,bytes+sizeof(SaveEnvelope),
                              (int)(cap-sizeof(SaveEnvelope)),NULL);
    CHECK(pay>0,"exactly 64 chunks pack");
    SaveEnvelope h;SaveEnvelopeSeal(&h,bytes+sizeof(h),pay,1000);memcpy(bytes,&h,sizeof(h));
    CHECK(SaveValidateBytes(bytes,sizeof(h)+pay),"64-chunk save passes shared validation");
    CHECK(SaveTestDeserialize(bytes,sizeof(h)+pay,&loaded),"64-chunk save loads");
    unsigned char* out=NULL;int n=SaveTestSerialize(&loaded,&out);
    CHECK(n>0 && out,"64-chunk save can be saved again without a phantom 65th chunk");
    if(n>0 && out) {
        CHECK(SaveContainerCount(out+sizeof(h),n-(int)sizeof(h))==SAVE_MAX_CHUNKS,
              "round trip preserves all 64 chunks");
        CHECK(SaveValidateBytes(out,n) && SaveTestDeserialize(out,n,&loaded),
              "64-chunk output validates and loads again");
        for(int i=1;i<SAVE_MAX_CHUNKS;i++) {
            SaveChunkDesc d;const void* body=NULL;
            CHECK(SaveContainerAt(out+sizeof(h),n-(int)sizeof(h),i,&d,&body) &&
                  d.id==chunks[i].id && d.schema==9 && d.size==1 &&
                  body && *(const unsigned char*)body==values[i],"opaque chunk schema and bytes survive");
        }
    }
    free(out);
    unsigned short known[]={SC_SETTINGS,SC_LOBBY,SC_RUN,SC_WORLD};
    for(size_t k=0;k<sizeof(known)/sizeof(known[0]);k++)for(int schema=1;schema<=2;schema++) {
        chunks[1]=(SaveChunkDesc){known[k],(unsigned short)schema,1};
        pay=SaveContainerPack(chunks,bodies,2,bytes+sizeof(h),(int)(cap-sizeof(h)),NULL);
        SaveEnvelopeSeal(&h,bytes+sizeof(h),pay,1000);memcpy(bytes,&h,sizeof(h));
        CHECK(SaveValidateBytes(bytes,sizeof(h)+pay)==(schema==1),
              "known chunk schema accepts version one and rejects unsupported versions");
    }
    /* Reset carried opaque blocks through a valid single-block load. */
    pay=SaveContainerPack(chunks,bodies,1,bytes+sizeof(h),(int)(cap-sizeof(h)),NULL);
    SaveEnvelopeSeal(&h,bytes+sizeof(h),pay,1000);memcpy(bytes,&h,sizeof(h));
    CHECK(SaveTestDeserialize(bytes,sizeof(h)+pay,&loaded),"chunk fixture restores clean carry state");
    free(bytes);
}

/* Fixture at the real format limit, not just the maximum directory count. */
static void test_exact_file_capacity_roundtrip(void) {
    static SaveBlob blob, loaded;
    memset(&blob,0,sizeof blob);
    blob.magic=SAVE_MAGIC;
    blob.version=SAVE_VERSION;
    const size_t overhead=sizeof(SaveEnvelope)+SAVE_PAYLOAD_HEAD_SIZE+2*sizeof(SaveChunkDesc);
    const unsigned extent=(unsigned)(SAVE_MAX_FILE_BYTES-overhead-sizeof blob);
    const size_t v46=offsetof(SaveBlob,migratedFromV47);
    unsigned char *extension=calloc(1,extent+sizeof blob-v46);
    unsigned char *input=malloc(SAVE_MAX_FILE_BYTES), *output=NULL;
    if (!extension || !input) {
        CHECK(0,"allocate synthetic max-size envelope");
        goto done;
    }
    extension[0]=0x71;
    extension[extent/2]=0x3e;
    extension[extent-1]=0xa2;
    SaveChunkDesc desc[]={{SC_LEGACY29,1,sizeof blob},{0x7080,9,extent}};
    const void *parts[]={&blob,extension};
    int n=SaveContainerPack(desc,parts,2,input+sizeof(SaveEnvelope),
                            SAVE_MAX_FILE_BYTES-(int)sizeof(SaveEnvelope),NULL);
    if (n!=(int)(SAVE_MAX_FILE_BYTES-sizeof(SaveEnvelope))) {
        CHECK(0,"pack synthetic envelope exactly at the save size limit");
        goto done;
    }
    SaveEnvelope h;
    SaveEnvelopeSeal(&h,input+sizeof h,n,1000);
    memcpy(input,&h,sizeof h);
    if (SaveTestDeserialize(input,SAVE_MAX_FILE_BYTES,&loaded)!=2) {
        CHECK(0,"load v47 fixture exactly at the save size limit");
        goto done;
    }
    loaded.lang=1;
    n=SaveTestSerialize(&loaded,&output);
    CHECK(n==(int)SAVE_MAX_FILE_BYTES && output,
          "rewrite a valid max-size v47 file without charging non-wire padding");
    if (n==(int)SAVE_MAX_FILE_BYTES && output) {
        SaveChunkDesc got;
        const void *body=NULL;
        CHECK(SaveValidateBytes(output,(size_t)n),"max-size output validates");
        CHECK(SaveContainerAt(output+sizeof h,n-(int)sizeof h,1,&got,&body) &&
              got.id==desc[1].id && got.schema==desc[1].schema && got.size==extent &&
              body && !memcmp(body,extension,extent),"max-size extension survives byte-for-byte");
        CHECK(SaveTestDeserialize(output,n,&loaded)==2 && loaded.lang==1,
              "known setting and max-size extension round trip together");
    }

    /* A shorter previous blob can physically fit, yet legitimately exceed
       the bound when expanded to v47. Do not truncate its opaque extension. */
    blob.version=46;
    desc[0].size=(unsigned)v46;
    desc[1].size=extent+(unsigned)(sizeof blob-v46);
    n=SaveContainerPack(desc,parts,2,input+sizeof h,SAVE_MAX_FILE_BYTES-(int)sizeof h,NULL);
    if (n!=(int)(SAVE_MAX_FILE_BYTES-sizeof h)) {
        CHECK(0,"pack synthetic previous-version envelope at the save size limit");
        goto done;
    }
    SaveEnvelopeSeal(&h,input+sizeof h,n,1000);
    memcpy(input,&h,sizeof h);
    if (SaveTestDeserialize(input,SAVE_MAX_FILE_BYTES,&loaded)!=2) {
        CHECK(0,"older envelope is valid before v47 expansion");
        goto done;
    }
    loaded.version=SAVE_VERSION;
    free(output);
    output=NULL;
    CHECK(SaveTestSerialize(&loaded,&output)==SAVE_ERR_CAPACITY && !output,
          "reject true byte growth beyond the size limit");

done:
    blob.version=SAVE_VERSION;
    free(output);
    free(input);
    free(extension);
    CHECK(SaveTestDeserialize(&blob,sizeof blob,&loaded)==1,"reset synthetic carry state");
}

#include "system_256.h"
static void test_daily_clear_reward_persists(void) {
    ResetRunModeFlags();
    dailyMode=1; dailySeed=(int)DailySeedToday();
    DailyGenerateForDate((unsigned)dailySeed);
    currentState=STATE_GAMEOVER;gameWon=1;runInProgress=0;
    currentLevel=Sys256RunLastFloor()-1;bankGold=500;
    CHECK(SaveAwardDailyClear()==0 && bankGold==500,"daily clear reward cannot be claimed before the final floor");
    currentLevel=WIN_LEVEL;
    int amount=CanityRules256Active()?100:GOLD_PER_CORE;
    CHECK(SaveAwardDailyClear()==amount && bankGold==500+amount,
          "first final daily clear deposits one fixed reward");
    bankGold=0;
    int resumable=LoadSettings();
    CHECK(!resumable && bankGold==500+amount,"final daily clear reloads the bank with no resumable run");
    dailyMode=1; dailySeed=(int)DailySeedToday();
    currentState=STATE_GAMEOVER;gameWon=1;runInProgress=0;currentLevel=WIN_LEVEL;
    CHECK(SaveAwardDailyClear()==0 && bankGold==500+amount,
          "reloading the same date cannot pay the bonus twice");
    dailySeed=20990101;DailyGenerateForDate((unsigned)dailySeed);
    CHECK(SaveAwardDailyClear()==amount && bankGold==500+2*amount,
          "another date has an independent final clear reward");
    if(CanityRules256Active()){
        DailySetProgress(DailyGoalParam());
        CHECK(bankGold==500+amount+500 && SaveAwardDailyClear()==0,
              "goal after clear pays only the remaining 400 including completion");
        dailySeed=20990102;DailyGenerateForDate((unsigned)dailySeed);
        DailySetProgress(DailyGoalParam());
        CHECK(bankGold==500+amount+750 && SaveAwardDailyClear()==250 && bankGold==500+amount+1000,
              "clear after goal pays 100+150 once with total capped at 500");
        DailySetProgress(DailyGoalParam());
        CHECK(SaveAwardDailyClear()==0 && bankGold==500+amount+1000,"neither dated award repeats");
    }
}

static void test_floor_rules_and_flare_roundtrip(void) {
    clear_meta();
    StartFreshTestRun();
    int normalCap=BatteryMax();
    unsigned char event[EVENT_WIRE_BYTES]={0};
    event[0]=1;event[4]=(unsigned char)currentLevel;
    event[8]=EV_BLACKOUT+1;
    CHECK(EventWireRestore(event,sizeof event,currentLevel),"blackout fixture restores");
    battery=120;
    EventActivateFloor();
    CHECK(battery==60 && BatteryMax()==normalCap,"blackout halves charge once without lowering its cap");

    sanity = 25.0f;
    thrown[0] = (Thrown){.active=1, .type=0, .x=posX, .y=posY,
                         .life=FLARE_LIFE_SECONDS - 2.0f};
    FlareHealTick(1.0f);
    float remaining = FlareHealBudgetLeft();
    CHECK(remaining < FLARE_HEAL_FLOOR_BUDGET, "landed flare spends part of the floor budget");

    SaveGame();
    CHECK(g_saveState == 1, "floor rules save successfully");
    FlareHealReset();
    memset(thrown, 0, sizeof thrown);
    levelEvent = -1;

    CHECK(LoadSettings(), "floor rules save can be loaded");
    ContinueRun();
    EventActivateFloor();
    CHECK(levelEvent==EV_BLACKOUT && BatteryMax()==normalCap && battery==60,
          "continue restores blackout without repeating the entry charge penalty");
    CHECK(fabsf(FlareHealBudgetLeft() - remaining) < 0.001f,
          "continue retains the spent flare healing budget");
    CHECK(thrown[0].active && thrown[0].type == 0 &&
          thrown[0].life == FLARE_LIFE_SECONDS - 2.0f && thrown[0].z == 0.0f,
          "continue retains the landed flare and its remaining life");
}

static void test_role_reward_persists_once(void) {
    clear_meta();
    ResetRunModeFlags();
    currentState=STATE_MAIN_MENU;
    bankGold=2*PROTOCOL_ROLE_PRICE;
    protocolProfile=(ProtocolProfile){.briefSeen=1};
    SaveGame();
    CHECK(SaveUnlockRole(1) && WalletBank()==PROTOCOL_ROLE_PRICE,
          "buying a character without completing the story charges exactly one price");
    protocolProfile.endings|=PROTOCOL_STORY_COMPLETE;
    SaveGame();
    CHECK(ProtocolFreeRoleReward() && SaveUnlockRole(2) && WalletBank()==PROTOCOL_ROLE_PRICE,
          "the completed story grants one unowned character for free");
    LoadSettings();
    CHECK(ProtocolRoleUnlocked(1) && ProtocolRoleUnlocked(2) && !ProtocolFreeRoleReward(),
          "role ownership and the spent free choice persist");
    CHECK(SaveUnlockRole(3) && WalletBank()==0 && !SaveUnlockRole(3),
          "the remaining character has a separate price and cannot be bought again");
}

static void test_protected_event_schema_and_retired_story(void) {
    SaveTestClearReadOnly();
    g_saveSlot=0;
    char path[MAX_PATH],archive[MAX_PATH+32];
    SavePathForSlot(0,0,path,sizeof path);
    snprintf(archive,sizeof archive,"%s.retired-story.bak",path);
    SaveBlob blob=*SaveTestBlob();
    blob.magic=SAVE_MAGIC;blob.version=SAVE_VERSION;blob.saveSlot=0;blob.hasRun=1;
    blob.level=7;RoleRuntimeCapture(&blob.candidateRun.role);blob.candidateRun.role.floor=7;blob.candidateRun.role.roomSeed=blob.roomSeed;blob.candidateRun.role.role=blob.protocolRunSave.role;blob.protocolRunSave.story=7;blob.protocolRunSave.flags=0;
    blob.bankGoldSave=3210;
    unsigned char *original=NULL;
    int n=SaveTestSerialize(&blob,&original);
    CHECK(n>0 && original && SaveBackendWrite(path,original,(size_t)n)==0,"legacy story fixture writes");
    CHECK(PlatSetFileTime(path,PlatFileTime(path)+60)==0,"legacy story becomes selected fixture");
    CHECK(!LoadSettings() && SaveRetiredStoryPending() && WalletBank()==3210,"retired route archives before asking for consent");
    unsigned char *copy=malloc((size_t)n);
    CHECK(copy && SaveBackendRead(archive,copy,(size_t)n)==n && !memcmp(copy,original,(size_t)n),
          "legacy backup is byte-for-byte identical");
    SaveGame();
    CHECK(SaveBackendRead(path,copy,(size_t)n)==n && !memcmp(copy,original,(size_t)n),
          "save attempts before consent leave the original intact");
    CHECK(SaveConfirmRetiredStory() && !SaveRetiredStoryPending() && !SaveHasPendingRun(),
          "confirmation retires the active route");
    char backup[MAX_PATH+16];
    snprintf(backup,sizeof backup,"%s.bak",path);
    CHECK(SaveBackendWrite(backup,original,(size_t)n)==0 &&
          PlatDeletePath(path)==0,"a retired story can be recovered when only its backup remains");
    CHECK(!LoadSettings() && SaveRetiredStoryPending() &&
          !strcmp(SaveRetiredStoryArchiveName(),"canity-p20-0.sav.retired-story.bak"),
          "backup migration shows the real archive under the primary slot name");
    CHECK(SaveConfirmRetiredStory(),"migrating a backup preserves the current profile");
    free(copy);free(original);

    const unsigned short ids[]={SC_EVENT_V1,SC_FLOOR_RULES,SC_INVENTORY_ORDER,
        SC_EVOLUTION_V1,SC_TACTICAL_ITEMS_V1,SC_DAILY_CLEAR,SC_PROTOCOL_CHECKPOINT};
    unsigned char data[sizeof(SaveBlob)+512],event[EVENT_WIRE_BYTES]={0};
    const void* bodies[]={&blob,event};
    SaveChunkDesc chunks[]={{SC_LEGACY29,1,sizeof blob},{0,2,sizeof event}};
    for(unsigned i=0;i<sizeof ids/sizeof ids[0];i++){
        chunks[1].id=ids[i];
        int pay=SaveContainerPack(chunks,bodies,2,data+sizeof(SaveEnvelope),sizeof data-sizeof(SaveEnvelope),NULL);
        SaveEnvelope h;SaveEnvelopeSeal(&h,data+sizeof h,pay,1000);memcpy(data,&h,sizeof h);
        CHECK(SaveValidateStatus(data,sizeof h+pay)==SAVE_ERR_SCHEMA,"every known future schema is protected");
    }
    chunks[1]=(SaveChunkDesc){SC_EVENT_V1,1,sizeof event};
    event[0]=1;event[4]=7;event[8]=99;
    int pay=SaveContainerPack(chunks,bodies,2,data+sizeof(SaveEnvelope),sizeof data-sizeof(SaveEnvelope),NULL);
    SaveEnvelope h;SaveEnvelopeSeal(&h,data+sizeof h,pay,1000);memcpy(data,&h,sizeof h);
    CHECK(SaveValidateStatus(data,sizeof h+pay)==SAVE_ERR_EVENT,"sealed but invalid event wire is rejected");
    CHECK(SaveBackendWrite(path,data,sizeof h+pay)==0 && !LoadSettings() && g_saveError==SAVE_ERR_EVENT,
          "invalid primary event archive is protected even when a valid backup exists");
    SaveGame();
    unsigned char later[sizeof data];
    CHECK(SaveBackendRead(path,later,sizeof later)==(long)(sizeof h+pay) && !memcmp(data,later,sizeof h+pay),
          "invalid primary retains original bytes after write attempts");
    SaveTestClearReadOnly();

    /* Test both the raw and enveloped prefix. Older valid backups cannot win. */
    blob.version=SAVE_VERSION+1;
    CHECK(SaveValidateStatus(&blob,sizeof blob)==SAVE_ERR_FUTURE_BLOB,"future raw blob is recognized");
    chunks[1].id=60000;
    pay=SaveContainerPack(chunks,bodies,2,data+sizeof h,sizeof data-sizeof h,NULL);
    SaveEnvelopeSeal(&h,data+sizeof h,pay,1000);memcpy(data,&h,sizeof h);
    CHECK(SaveValidateStatus(data,sizeof h+pay)==SAVE_ERR_FUTURE_BLOB,"future enveloped blob with unknown extension is recognized");
    CHECK(SaveBackendWrite(path,data,sizeof h+pay)==0 && !LoadSettings() &&
          g_saveError==SAVE_ERR_FUTURE_BLOB,"future primary cannot fall back to a valid older save");
    SaveGame();
    CHECK(SaveBackendRead(path,later,sizeof later)==(long)(sizeof h+pay) && !memcmp(data,later,sizeof h+pay),
          "normal save leaves future primary untouched");
    CHECK(PlatDeletePath(backup)==0 && !LoadSettings() && g_saveError==SAVE_ERR_FUTURE_BLOB,
          "future primary stays protected without a backup");
    SaveGame();
    CHECK(SaveBackendRead(path,later,sizeof later)==(long)(sizeof h+pay) && !memcmp(data,later,sizeof h+pay),
          "normal save leaves the only future file untouched");
    SaveTestClearReadOnly();
}

static void test_duplicate_chunk_primary_protection(void) {
    g_saveSlot=0;
    ResetRunModeFlags();
    currentState=STATE_MAIN_MENU;
    SaveTestClearReadOnly();
    static SaveBlob blob;
    memset(&blob,0,sizeof blob);
    blob.magic=SAVE_MAGIC;
    blob.version=SAVE_VERSION;
    blob.bankGoldSave=456;
    blob.bankHistMaxSave=456;
    unsigned char opaque[]={0x2a,0x4c};
    SaveChunkDesc chunks[]={{SC_LEGACY29,1,sizeof blob},{0x7081,1,1},{0x7081,1,1}};
    const void *parts[]={&blob,&opaque[0],&opaque[1]};
    static unsigned char invalid[sizeof blob+128],valid[sizeof blob+128],onDisk[sizeof invalid];
    SaveEnvelope h;
    int n=SaveContainerPack(chunks,parts,3,invalid+sizeof h,sizeof invalid-sizeof h,NULL);
    int good=SaveContainerPack(chunks,parts,2,valid+sizeof h,sizeof valid-sizeof h,NULL);
    if (n<=0 || good<=0) { CHECK(0,"pack synthetic duplicate and healthy envelopes"); return; }
    SaveEnvelopeSeal(&h,invalid+sizeof h,n,1000);
    memcpy(invalid,&h,sizeof h);
    SaveEnvelopeSeal(&h,valid+sizeof h,good,900);
    memcpy(valid,&h,sizeof h);
    n+=(int)sizeof h;
    good+=(int)sizeof h;

    char primary[MAX_PATH],backup[MAX_PATH+16];
    SavePathForSlot(0,0,primary,sizeof primary);
    snprintf(backup,sizeof backup,"%s.bak",primary);
    if (SaveBackendWrite(primary,invalid,(size_t)n) || SaveBackendWrite(backup,valid,(size_t)good)) {
        CHECK(0,"write duplicate primary beside a sound older synthetic backup");
        return;
    }
    const double newest=PlatFileTime(primary)+120.0;
    CHECK(PlatSetFileTime(primary,newest)==0,"select synthetic duplicate-primary slot");
    int resumable=LoadSettings();
    int blocked=!resumable && g_saveSlot==0 && g_saveState==2 && g_saveError==SAVE_ERR_DUP_CHUNK;
    SaveGame();
    CHECK(SaveBackendRead(primary,onDisk,sizeof onDisk)==n && !memcmp(onDisk,invalid,(size_t)n),
          "autosave must not overwrite an ambiguous duplicate primary");
    CHECK(blocked && g_saveState==2 && g_saveError==SAVE_ERR_DUP_CHUNK,
          "a good backup must not hide ambiguous chunks in the primary");
    CHECK(SaveValidateStatus(invalid,(size_t)n)==SAVE_ERR_DUP_CHUNK,
          "sealed duplicate directory reports a specific error");
    CHECK(SaveBackendRead(backup,onDisk,sizeof onDisk)==good && !memcmp(onDisk,valid,(size_t)good),
          "the healthy backup remains intact for recovery");

    /* Ordinary truncation still permits fallback; an ambiguous old sidecar
       must not block a valid authoritative primary. */
    CHECK(SaveBackendWrite(primary,"bad",3)==0 && PlatSetFileTime(primary,newest)==0 &&
          !LoadSettings() && g_saveSlot==0 && !g_saveError && WalletBank()==456,
          "ordinary damaged primary still falls back to the healthy backup");
    CHECK(SaveBackendWrite(primary,valid,(size_t)good)==0 &&
          SaveBackendWrite(backup,invalid,(size_t)n)==0 &&
          PlatSetFileTime(primary,newest)==0 && PlatSetFileTime(backup,newest+60)==0 &&
          !LoadSettings() && g_saveSlot==0 && !g_saveError && WalletBank()==456,
          "explicit recovery restores write access even with an ambiguous stale sidecar");
    SaveGame();
    CHECK(g_saveState==1 && !g_saveError &&
          SaveBackendRead(primary,onDisk,sizeof onDisk)>0,
          "a recovered profile can be saved normally");

    /* Disk can change after the verified load, e.g. a copy restored by a
       backup utility. Exercise both progress and settings-only writes. */
    for (int settingsOnly=0; settingsOnly<2; ++settingsOnly) {
        CHECK(SaveBackendWrite(primary,invalid,(size_t)n)==0 &&
              SaveBackendWrite(backup,valid,(size_t)good)==0 &&
              PlatSetFileTime(primary,newest)==0,"replace the primary while a healthy slot is open");
        trainingMode=settingsOnly;
        SaveGame();
        trainingMode=0;
        CHECK(SaveBackendRead(primary,onDisk,sizeof onDisk)==n && !memcmp(onDisk,invalid,(size_t)n),
              "an on-disk duplicate primary discovered during save stays intact");
        CHECK(g_saveState==2 && g_saveError==SAVE_ERR_DUP_CHUNK &&
              SaveBackendRead(backup,onDisk,sizeof onDisk)==good && !memcmp(onDisk,valid,(size_t)good),
              "both write paths retain the duplicate diagnosis and recovery backup");
        CHECK(!LoadSettings() && g_saveSlot==0 && g_saveError==SAVE_ERR_DUP_CHUNK,
              "reopening still protects the ambiguous source");
        CHECK(SaveBackendWrite(primary,valid,(size_t)good)==0 &&
              PlatSetFileTime(primary,newest)==0 && !LoadSettings() &&
              g_saveSlot==0 && !g_saveError && WalletBank()==456,
              "explicit replacement with the known-good backup clears protection");
    }

    char other[MAX_PATH];
    SavePathForSlot(0,2,other,sizeof other);
    snprintf(backup,sizeof backup,"%s.bak",other);
    const int empty=PlatPathExists(other)==0 && PlatPathExists(backup)==0;
    CHECK(empty,"isolated slot for orphaned backup starts empty");
    if (empty) {
        CHECK(SaveBackendWrite(backup,invalid,(size_t)n)==0,"write only an ambiguous synthetic sidecar");
        const int switched=SaveSelectSlot(2);
        CHECK(!switched && g_saveSlot==0 && PlatPathExists(other)==0 &&
              SaveBackendRead(backup,onDisk,sizeof onDisk)==n && !memcmp(onDisk,invalid,(size_t)n),
              "switching slots cannot treat an orphaned duplicate backup as a new profile");
        CHECK(PlatDeletePath(backup)==0,"remove the synthetic orphaned backup");
        if (switched) SaveSelectSlot(0);
    }
}

static void test_p30_profile_preservation(void) {
    /* The synthetic profiles never leave the isolated runtime suite directory. */
    char a[MAX_PATH],b[MAX_PATH],bak[MAX_PATH+16];static SaveBlob profile;
    static unsigned char before[sizeof profile+1024],after[sizeof before];
    g_saveSlot=0;ResetRunModeFlags();currentState=STATE_MAIN_MENU;
    SaveTestClearReadOnly();SavePathForSlot(0,0,a,sizeof a);SavePathForSlot(0,2,b,sizeof b);
    memset(&profile,0,sizeof profile);profile.magic=SAVE_MAGIC;profile.version=SAVE_VERSION;
    profile.saveSlot=0;profile.bankGoldSave=profile.bankHistMaxSave=701;
    unsigned char *wire=NULL;int na=SaveTestSerialize(&profile,&wire);
    if(na<=0 || (size_t)na>sizeof before || SaveBackendWrite(a,wire,(size_t)na)){CHECK(0,"P30 create slot 0");free(wire);return;}
    memcpy(before,wire,(size_t)na);free(wire);wire=NULL;
    profile.bankGoldSave=profile.bankHistMaxSave=930;
    int nb=SaveTestSerialize(&profile,&wire);
    if(nb<=0 || (size_t)nb>sizeof before || SaveBackendWrite(b,wire,(size_t)nb)){CHECK(0,"P30 restore separately archived profile into slot 2");free(wire);return;}
    free(wire);
    const double newest=PlatFileTime(b)+7200;CHECK(PlatSetFileTime(b,newest)==0,"P30 select restored profile by file timestamp");
    int pending=LoadSettings();
    CHECK(!pending && !g_saveError && WalletBank()==930 && g_saveSlot==2 && SaveTestBlob()->saveSlot==2,
          "P30 restored profile in slot 2 cannot switch the active destination to slot 0");
    SaveGame();
    CHECK(g_saveState==1 && SaveBackendRead(a,after,sizeof after)==na && !memcmp(before,after,(size_t)na),
          "P30 autosave after a restore cannot replace a different slot's primary");

#ifndef CANITY_WEB
    /* A backup reader may hold .bak open; losing the only prior primary while
       reporting success is not equivalent to a completed rotation. */
    g_saveSlot=0;SaveTestClearReadOnly();CHECK(SaveBackendWrite(a,before,(size_t)na)==0,"P30 set up locked-backup primary");
    snprintf(bak,sizeof bak,"%s.bak",a);CHECK(SaveBackendWrite(bak,before,(size_t)na)==0,"P30 set up backup");
    CHECK(PlatDeletePath(b)==0,"P30 finish alternate synthetic slot");
    CHECK(PlatSetFileTime(a,newest+60)==0,"P30 select backup-lock source");
    LoadSettings();
    HANDLE held=CreateFileA(bak,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    CHECK(held!=INVALID_HANDLE_VALUE,"P30 take a real shared Windows read handle on .bak");
    if(held!=INVALID_HANDLE_VALUE){
        WalletAddBank(12);SaveGame();
        CHECK(g_saveState==2 && SaveBackendRead(a,after,sizeof after)==na && !memcmp(before,after,(size_t)na),
              "P30 failed backup rotation reports failure and preserves the existing primary");
        CloseHandle(held);SaveGame();
        CHECK(g_saveState==1 && SaveBackendRead(bak,after,sizeof after)==na && !memcmp(before,after,(size_t)na),
              "P30 retry after the backup is released preserves the previous primary bytes");
    }
#else
    (void)bak;
#endif
}


static void test_selected_profile_updates_display(void){
#ifndef CANITY_WEB
    char alternate[MAX_PATH],backup[MAX_PATH+16];
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;SaveTestClearReadOnly();g_saveSlot=0;
    resIndex=0;isFullscreen=0;renderScaleIndex=0;fovIndex=2;
    SaveGame();CHECK(g_saveState==1,"save primary with 800x600 and high visual quality");
    SavePathForSlot(0,2,alternate,sizeof alternate);snprintf(backup,sizeof backup,"%s.bak",alternate);
    CHECK(PlatPathExists(alternate)==0 && PlatDeletePath(backup)>=0,"discard prior fixture's shadow in isolated slot");
    CHECK(SaveSelectSlot(2),"prepare second profile through slot API");
    resIndex=6;isFullscreen=0;renderScaleIndex=1;fovIndex=3;SaveGame();
    CHECK(g_saveState==1 && SaveSelectSlot(0),"save alternate and return to primary");
    winW=800;winH=600;dirX=1;dirY=0;
    /* A previous budget must not silently override an explicit native resolution. */
    const int oldBudget=pixelBudget;
    pixelBudget=800*600;
    InitPixels();ApplyFov();const float oldPlane=planeY;
    CHECK(renderW==800 && renderH==600 && renderScaleIndex==0,"primary profile restores exact pixels and high quality");
    int row=-1,qualityRow=-1;
    for(int i=0;i<SETTING_COUNT;i++){
        if(settings[i].value==&g_saveSlot)row=i;
        if(settings[i].value==&renderScaleIndex)qualityRow=i;
    }
    CHECK(row>=0 && qualityRow>=0,"find the actual profile and quality settings");
    currentState=STATE_SETTINGS;ApplySetting(row,2);
    CHECK(g_saveSlot==2 && resIndex==6 && renderScaleIndex==1 && fovIndex==3,"Settings applies independent target values");
    CHECK(renderW==2560 && renderH==1440,"changing profiles immediately rebuilds the exact 2K framebuffer");
    CHECK(fabsf(planeY-oldPlane)>0.01f,"changing profiles immediately rebuilds camera projection");
    ApplySetting(qualityRow,3);
    CHECK(g_saveState==1 && renderScaleIndex==3 && renderW==2560 && renderH==1440,
          "changing native quality on the same profile saves without changing its resolution");
    ApplySetting(row,0);
    CHECK(g_saveSlot==0 && resIndex==0 && renderScaleIndex==0 && renderW==800 && renderH==600 &&
          fabsf(planeY-oldPlane)<0.001f,"switching back restores independent preferences and projection");
    currentState=STATE_MAIN_MENU;
    CHECK(PlatDeletePath(alternate)==0 && PlatDeletePath(backup)>=0,"clear temporary test profile");
    pixelBudget=oldBudget;
#endif
}


static void test_display_preferences_keep_pending_run(void){
#ifndef CANITY_WEB
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;SaveTestClearReadOnly();g_saveSlot=0;
    clear_meta();resIndex=0;renderScaleIndex=0;isFullscreen=0;
    LoopQueueStart(START_NORMAL,0);StartFreshTestRun();
    carryGold=135;
    SaveGame();
    CHECK(g_saveState==1 && SaveHasPendingRun(),"display test has a real pending run");
    const int expectedFloor=currentLevel;
    const float savedX=posX,savedY=posY;
    ResetRunModeFlags();currentState=STATE_SETTINGS;
    int resRow=-1,qualityRow=-1,fullscreenRow=-1;
    for(int i=0;i<SETTING_COUNT;i++){
        if(settings[i].value==&resIndex)resRow=i;
        if(settings[i].value==&renderScaleIndex)qualityRow=i;
        if(settings[i].value==&isFullscreen)fullscreenRow=i;
    }
    CHECK(resRow>=0 && qualityRow>=0 && fullscreenRow>=0,"Actual display settings are available");
    ApplySetting(fullscreenRow,1);ApplySetting(resRow,5);ApplySetting(qualityRow,3);
    CHECK(g_saveState==1 && SaveHasPendingRun() && isFullscreen && renderW==1920 && renderH==1080,
          "1080p and low quality apply in fullscreen without discarding the pending run");
    currentState=STATE_MAIN_MENU;resIndex=RES_AUTO;renderScaleIndex=0;isFullscreen=0;carryGold=0;
    CHECK(LoadSettings() && resIndex==5 && renderScaleIndex==3 && isFullscreen,
          "resolution, quality and fullscreen reload independently from disk");
    ContinueRun();
    CHECK(currentLevel==expectedFloor && fabsf(posX-savedX)<.01f && fabsf(posY-savedY)<.01f && carryGold==135,
          "loading display settings did not alter the saved map position or carry");
#endif
}

static void test_selected_profile_survives_plain_close(void){
#ifndef CANITY_WEB
    char chosen[MAX_PATH],other[MAX_PATH],backup[MAX_PATH+16],choice[MAX_PATH+24];
    static unsigned char before[65536],after[65536];
    /* Previous case left a valid pending P6 run; preserve its sidecars as a real hub does. */
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;g_saveSlot=0;
    SavePathForSlot(0,0,chosen,sizeof chosen);SavePathForSlot(0,2,other,sizeof other);
    snprintf(backup,sizeof backup,"%s.bak",other);snprintf(choice,sizeof choice,"%s.selected-slot",chosen);
    CHECK(PlatPathExists(other)==0 && PlatDeletePath(backup)>=0,"older profile fixture has a spare isolated slot");
    WalletAddBank(30);SaveGame();const int expected=WalletBank();
    CHECK(g_saveState==1 && SaveSelectSlot(2),"set up second profile through normal save/select");
    WalletAddBank(expected+73);SaveGame();
    CHECK(g_saveState==1 && PlatSetFileTime(chosen,PlatFileTime(other)-20)==0,
          "target existing profile starts older than the outgoing profile");
    long bytes=SaveBackendRead(chosen,before,sizeof before);
    CHECK(bytes>0,"read the ordinary target profile before selecting it");
    int row=-1;
    for(int i=0;i<SETTING_COUNT;i++)if(settings[i].value==&g_saveSlot){row=i;break;}
    CHECK(row>=0,"locate Profile Slot in Settings");currentState=STATE_SETTINGS;ApplySetting(row,0);
    CHECK(g_saveSlot==0 && WalletBank()==expected,"the requested selection takes effect in session");
    CHECK(SaveBackendRead(chosen,after,sizeof after)==bytes && !memcmp(before,after,(size_t)bytes),
          "persisting the preference does not rewrite the selected profile's bytes");
    /* Native shutdown from settings does not run another SaveGame. Cold
       loading must honor the selection, not the previous slot just flushed. */
    currentState=STATE_MAIN_MENU;g_saveSlot=0;LoadSettings();
    CHECK(g_saveSlot==0 && !g_saveError && WalletBank()==expected,
          "explicit selection survives closing the window before any other save");
    CHECK(PlatSetFileTime(other,PlatFileTime(chosen)+3600)==0,"simulate intentionally restoring a newer archive");
    g_saveSlot=0;LoadSettings();CHECK(g_saveSlot==2,"newer externally restored profiles remain discoverable");
    CHECK(SaveBackendWrite(choice,"bad",3)==0 && PlatSetFileTime(choice,PlatFileTime(other)+60)==0,
          "make the preference unreadable while leaving genuine profiles valid");
    g_saveSlot=0;LoadSettings();CHECK(g_saveSlot==2,"invalid preference cannot affect fallback or hide a healthy save");
    HANDLE locked=CreateFileA(choice,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    CHECK(locked!=INVALID_HANDLE_VALUE,"ordinary backup has preference record open");
    const int selected=SaveSelectSlot(0);CloseHandle(locked);
    CHECK(selected && g_saveSlot==0,"unwritable optional preference never blocks an otherwise valid in-session switch");
    CHECK(SaveSelectSlot(2) && SaveSelectSlot(0),"restore primary fixture after releasing preference lock");
    CHECK(PlatDeletePath(other)==0 && PlatDeletePath(backup)>=0 && PlatDeletePath(choice)>=0,
          "remove isolated alternate and preference fixture");
#endif
}


static void test_recovery_error_stays_in_its_slot(void) {
#ifndef CANITY_WEB
    char active[MAX_PATH],blocked[MAX_PATH],journal[MAX_PATH+32];
    static unsigned char before[65536],after[65536];
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;g_saveSlot=0; /* keep pending run sidecars */
    SavePathForSlot(0,0,active,sizeof active);SavePathForSlot(0,2,blocked,sizeof blocked);
    char prior[MAX_PATH+16];snprintf(prior,sizeof prior,"%s.bak",blocked);
    CHECK(PlatPathExists(blocked)==0 && PlatDeletePath(prior)>=0,"journal isolation fixture clears the prior test shadow");
    CHECK(SaveSelectSlot(2),"journal fixture selects secondary slot");
    WalletAddBank(245);SaveGame();CHECK(g_saveState==1,"create genuine secondary profile");
    CHECK(SaveSelectSlot(0),"return to normal primary slot");
    StartFreshTestRun();SaveGame();ResetRunModeFlags();currentState=STATE_MAIN_MENU;
    CHECK(g_saveState==1 && SaveHasPendingRun(),"healthy slot zero has saved run");
    const double activeTime=PlatFileTime(active),otherTime=PlatFileTime(blocked);
    CHECK(PlatSetFileTime(active,otherTime+20)==0,"healthy slot would win automatic selection");
    const long n=SaveBackendRead(active,before,sizeof before);
    CHECK(n>0 && SaveValidateBytes(before,(size_t)n),"healthy source is a valid authored save");
    HANDLE held=CreateFileA(blocked,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    CHECK(held!=INVALID_HANDLE_VALUE,"hold secondary profile with ordinary backup-reader sharing");
    CHECK(SaveBackendDeleteSlot(2)==ERROR_SHARING_VIOLATION,"real delete leaves prepared recovery journal");
    CloseHandle(held);
    snprintf(journal,sizeof journal,"%s.delete-journal",blocked);
    held=CreateFileA(journal,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    CHECK(held!=INVALID_HANDLE_VALUE,"hold the genuine sidecar while backup software reads");
    SaveBackendSyncAll();
    const int startupError=g_saveState==2 ? g_saveError : 0;
    const int loaded=LoadSettings();
    CloseHandle(held);
    CHECK(loaded && g_saveSlot==0 && !g_saveError && !startupError && SaveHasPendingRun(),
          "secondary journal failure never prevents loading an independent healthy run");
    CHECK(SaveBackendRead(active,after,sizeof after)==n && !memcmp(before,after,(size_t)n),
          "isolated recovery cannot change healthy player bytes");
    held=CreateFileA(journal,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    CHECK(held!=INVALID_HANDLE_VALUE,"pin the secondary journal again");
    CHECK(!SaveSelectSlot(2) && g_saveSlot==0,"the affected slot itself remains unavailable and cannot replace the current slot");
    CloseHandle(held);
    const int retry=SaveBackendRecoverDelete(2);
    const int switched=retry==0 ? SaveSelectSlot(2) : 0;
    if(retry || !switched || WalletBank()!=245)fprintf(stderr,"P35 recovery diagnostics ret=%d selected=%d bank=%d state=%d error=%d pending=%d\n",retry,switched,WalletBank(),g_saveState,g_saveError,SaveHasPendingRun());
    CHECK(!retry && switched && WalletBank()==245,
          "closed handle lets the genuine secondary profile recover and switch normally");
    CHECK(SaveSelectSlot(0),"restore test slot");
    CHECK(PlatSetFileTime(active,activeTime)==0 && PlatDeletePath(blocked)==0,"reset test-only primary and time");
    CHECK(PlatDeletePath(prior)>=0,"reset test-only secondary backup");
#endif
}


#include "plan20_ledger.h"
static void test_hub_purchase_requires_durable_save(void){
#ifndef CANITY_WEB
    char path[MAX_PATH];
    static unsigned char before[65536],after[65536];
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;g_saveSlot=0; /* keep pending run sidecars */
    clear_meta();StartFreshTestRun();SaveGame();ResetRunModeFlags();currentState=STATE_HUB;
    WalletAddBank(20000);SaveGame();
    CHECK(g_saveState==1 && SaveHasPendingRun(),"prepare affordable native hub profile with a valid pending run");
    static SaveBlob saved;memcpy(&saved,SaveTestBlob(),sizeof saved);
    SkillInitOnce();hubSelection=-1;
    for(int i=0;i<SKILL_COUNT;i++)if(SkillCanBuy(i)){hubSelection=i;break;}
    CHECK(hubSelection>=0,"choose an available normal skill");
    const int bank=WalletBank(),rank=skillRank[hubSelection],keystone=activeKeystone;
    P20LedgerState oldLedger,afterLedger;EconomyLedgerBegin(bank);EconomyStateExport(&oldLedger);
    EconomyReceiptSet(1,bank,12,3,25);
    SavePathForSlot(0,0,path,sizeof path);
    const long n=SaveBackendRead(path,before,sizeof before);
    CHECK(n>0,"capture exact committed profile bytes");
    HANDLE held=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    CHECK(held!=INVALID_HANDLE_VALUE,"ordinary backup reads the active save");
    ActivateHubRow();CloseHandle(held);
    CHECK(g_saveState==2 && g_saveError && WalletBank()==bank && skillRank[hubSelection]==rank && activeKeystone==keystone,
          "failed disk write cannot grant a hub purchase or charge gold");
    CHECK(currentState==STATE_HUB && g_saveSlot==0 && SaveHasPendingRun() &&
          !memcmp(&saved,SaveTestBlob(),sizeof saved),
          "failure preserves the pending run, exact in-memory save blob, slot, and hub state");
    EconomyStateExport(&afterLedger);int start=0,base=0,seal=0,rate=0;
    CHECK(afterLedger.bankSpent==oldLedger.bankSpent && afterLedger.countersSaturated==oldLedger.countersSaturated &&
          EconomyReceiptGet(&start,&base,&seal,&rate) && start==bank && base==12 && seal==3 && rate==25,
          "failed skill purchase also restores all affected accounting and receipt data");
    CHECK(SaveBackendRead(path,after,sizeof after)==n && !memcmp(before,after,(size_t)n),
          "already saved profile remains byte-identical after failure");
    ActivateHubRow();CHECK(g_saveState==1 && WalletBank()<bank && skillRank[hubSelection]==rank+1,
          "the same purchase works once after the lock clears");
    currentState=STATE_MAIN_MENU;LoadSettings();
    CHECK(skillRank[hubSelection]==rank+1 && WalletBank()<bank && SaveHasPendingRun() &&
          SaveTestBlob()->level==saved.level && SaveTestBlob()->posX==saved.posX && SaveTestBlob()->posY==saved.posY,
          "the successful retry is durable across cold load without rewriting pending run progress");
#endif
}


/* Use only a generated test profile and ordinary production save/load paths. */
static void test_existing_run_progress_roundtrip(void) {
    ResetRunModeFlags();
    clear_meta();
    StartFreshTestRun();
    carryGold=1000001;
    runSearched=9;
    CatchCountRestore(2,2);
    bountyRecovered=2;
    mimicsEscapedThisRun=1;
    calibCooldown=25.0f;
    wrenchCd=7.5f;
    ghostStillT=5.05f;
    throwSelected=ITEM_SLOT_COUNT-1;
    ApplyFx(FX_SLOW,0.30f,112.0f);
    smokes[0]=(SmokeCloud){.active=1,.x=posX,.y=posY,.life=3.0f};
    glues[0]=(GlueZone){.active=1,.x=posX,.y=posY,.life=4.0f};
    echoMarkActive[0]=1;
    echoMarkKind[0]=0;
    echoMarkT[0]=3.5f;
    echoMarkX[0]=posX;
    echoMarkY[0]=posY;

    SaveGame();
    CHECK(g_saveState==1,"run counters and active effects save successfully");
    carryGold=runSearched=bountyRecovered=mimicsEscapedThisRun=throwSelected=0;
    CatchCountRestore(0,0);
    calibCooldown=wrenchCd=ghostStillT=0.0f;
    ClearFx();
    memset(smokes,0,sizeof smokes);
    memset(glues,0,sizeof glues);
    EchoMarksReset();

    CHECK(LoadSettings(),"run progress fixture loads from disk");
    ContinueRun();
    CHECK(carryGold==1000001,"SAVE01: carry above one million remains valid");
    CHECK(runSearched==9,"SAVE03: run-wide search count persists");
    CHECK(CatchCountThisRun()==2 && CatchCountThisFloor()==2,"SAVE04: catch counts persist");
    CHECK(bountyRecovered==2,"SAVE06: recovered bounty count persists");
    CHECK(fabsf(calibCooldown-25.0f)<0.001f,"SAVE08: rhythm cooldown persists");
    CHECK(mimicsEscapedThisRun==1,"SAVE09: the Mimic escape count persists");
    CHECK(smokes[0].active && glues[0].active && smokes[0].life==3.0f && glues[0].life==4.0f,
          "SAVE23: smoke and glue remaining lives persist");
    CHECK(throwSelected==ITEM_SLOT_COUNT-1,"SAVE26: selected item persists");
    const StatusFx slow=FxSnapshot(FX_SLOW,0);
    CHECK(fabsf(slow.strength-0.30f)<0.001f && fabsf(slow.remain-112.0f)<0.001f,
          "SAVE34: active slow keeps strength and remaining duration");
    CHECK(fabsf(wrenchCd-7.5f)<0.001f,"SAVE35: wrench cooldown persists");
    CHECK(echoMarkActive[0] && echoMarkT[0]==3.5f && echoMarkKind[0]==0,"SAVE37: threat marks persist");
    CHECK(fabsf(ghostStillT-5.05f)<0.001f,"SAVE41: stationary history persists");
}

static void test_backup_recovery_notice_is_not_a_write_error(void) {
    char path[MAX_PATH];
    ResetRunModeFlags();
    clear_meta();
    SaveTestClearReadOnly();
    StartFreshTestRun();
    carryGold=100;
    SaveGame();
    CHECK(g_saveState==1,"first active checkpoint is durable");
    carryGold=230;
    SaveGame();
    CHECK(g_saveState==1,"second active checkpoint rotates its predecessor");
    CHECK(LoadSettings() && !SaveRecoveredFromBackup(),"healthy primary has no recovery notice");
    ContinueRun();
    CHECK(carryGold==230,"healthy primary restores the latest balance");

    SavePathForSlot(0,g_saveSlot,path,sizeof path);
    CHECK(SaveBackendWrite(path,"bad",3)==0,"simulate interruption only in the test primary");
    CHECK(LoadSettings(),"previous valid checkpoint remains playable");
    CHECK(SaveRecoveredFromBackup() && g_saveState!=2 && !g_saveError,
          "backup resume has a recovery notice, not a write failure");
    ContinueRun();
    CHECK(carryGold==100 && SaveRecoveredFromBackup(),"older balance is explained after Continue");

    carryGold=125;
    SaveGame();
    CHECK(g_saveState==1,"the recovered checkpoint can save normally");
    CHECK(LoadSettings() && !SaveRecoveredFromBackup(),"new healthy primary clears recovery on a new load");
    ContinueRun();
    CHECK(carryGold==125,"rewritten primary retains newly saved balance");
}

static void test_scavenger_quiet_history_survives_continue(void) {
    extern float ScavengerQuietTTest(void);
    extern void Pred256ScavSetAlertForTest(float value);
    ResetRunModeFlags();
    clear_meta();
    StartFreshTestRun();
    CanitySetRuleVersion(CANITY_RULES_LEGACY);
    /* This regression is for an actual legacy rule/map pair, not a new
       alcove map forcibly relabelled as legacy. The latter must not save. */
    g_c256.mapGenVersion=0;
    GenerateLevel();
    CHECK(CanityRuleVersion()==CANITY_RULES_LEGACY && g_c256.mapGenVersion==0,
          "Scavenger quiet-history fixture has an actual legacy layout");
    ScavengerReset();
    hideStreak=2;
    ScavengerTickTrigger(6.75f);
    CHECK(!ScavengerActive() && fabsf(ScavengerQuietTTest()-6.75f)<0.001f,
          "two hides and quiet time before saving are recorded");
    SaveGame();
    CHECK(g_saveState==1,"Scavenger history save succeeds");
    ScavengerReset();
    hideStreak=0;
    CHECK(LoadSettings(),"Scavenger history profile loads from disk");
    ContinueRun();
    CHECK(CanityRuleVersion()==CANITY_RULES_LEGACY && g_c256.mapGenVersion==0,
          "Continue preserves legacy rule/map pairing");
    CHECK(hideStreak==2,"Continue preserves the prior two hides");
    CHECK(fabsf(ScavengerQuietTTest()-6.75f)<0.001f,
          "Continue preserves elapsed quiet time for the Scavenger trigger");
    ++hideStreak;
    ScavengerTickTrigger(1.0f/60.0f);
    CHECK(ScavengerActive(),"the next hide still summons a Scavenger");
    ScavengerReset();
    hideStreak=0;
    /* 2.56 alert model also summons cleanly at alert == 100. */
    CanitySetRuleVersion(CANITY_RULES_256_RC1);
    g_c256.mapGenVersion=CANITY_RULES_256_RC1;
    GenerateLevel();
    ScavengerReset();
    Pred256ScavSetAlertForTest(100.0f);
    ScavengerTickTrigger(1.0f/60.0f);
    CHECK(ScavengerActive(),"2.56 alert 100 summons a Scavenger");
    ScavengerReset();
}

static void test_bank_intensity_preference_is_independent_of_pending_run(void) {
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;SaveTestClearReadOnly();
    clear_meta();bankGold=bankHistMax=0;bankCarryPct=0;bankRiskPlan=1;
    LoopQueueStart(START_NORMAL,0);
    StartFreshTestRun();
    CHECK(CurrentRunThreatTier()==1 && ThreatTierCommittedPlan()==4 && contractKind==1,
          "a zero-carry standard run starts at II");
    AirNewRun(0); /* save with pre-airlock exit semantics */
    SaveGame();
    CHECK(g_saveState==1 && SaveHasPendingRun(),"persist the old standard run");
    ResetRunModeFlags();

    currentState=STATE_BANK;LoopBeginBankEdit();
    CanityKeyDown(VK_DOWN,0);CanityKeyDown(VK_RIGHT,0);CanityKeyDown(VK_RIGHT,0);
    CHECK(bankRiskPlan==3 && PreviewThreatTier()==3,"unconfirmed next-run preview changes to IV");
    CanityKeyDown(VK_ESCAPE,0);
    CHECK(currentState==STATE_MAIN_MENU && bankRiskPlan==3 && !bankCarryPct,"Back keeps risk without spending");

    currentState=STATE_BANK;LoopBeginBankEdit();
    CanityKeyDown(VK_DOWN,0);CanityKeyDown(VK_RIGHT,0);CanityKeyDown(VK_RIGHT,0);
    CanityKeyDown(VK_RETURN,0);
    CHECK(LoopRunReplacementPending() && !g_saveError,"replacement must be confirmed before committing a new risk");
    CanityKeyDown(VK_ESCAPE,0);
    CHECK(currentState==STATE_MAIN_MENU && bankRiskPlan==3 && !bankCarryPct,"Cancel replacement preserves risk IV only");

    bankRiskPlan=1;ThreatTierRestore(0,0,0);contractKind=0;
    CHECK(LoadSettings() && bankRiskPlan==3 && PreviewThreatTier()==3,
          "loading disk restores IV without altering the old run");
    ContinueRun();
    CHECK(CurrentRunThreatTier()==1 && ThreatTierCommittedPlan()==4 && contractKind==1,
          "Continue restores the old standard run, not the bank preview");

    /* Stage location and power only; the production frame and keys handle the gate. */
    breakerOpen=1;posX=exitX;posY=exitY;Update(.02f);
    CHECK(exitChoiceOpen,"old powered run can choose to advance");
    RunExitChoiceTick(.3f);CanityKeyDown('1',0);Update(.02f);
    CHECK(currentLevel==2 && CurrentRunThreatTier()==1 && ThreatTierCommittedPlan()==4 && contractKind==1,
          "old standard run remains separate from the new preference on F2");

    ResetRunModeFlags();currentState=STATE_MAIN_MENU;LoopBeginBankEdit();bankRiskPlan=3;
    LoopConfirmBankEdit();if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    CHECK(currentLevel==1 && CurrentRunThreatTier()==3 && ThreatTierCommittedPlan()==13 && contractKind==3,
          "new run applies the saved IV selection");
    SaveGame();
    CHECK(g_saveState==1 && SaveHasPendingRun(),"persist the new IV run");
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;bankRiskPlan=1;ThreatTierRestore(0,0,0);contractKind=0;
    CHECK(LoadSettings() && bankRiskPlan==3 && PreviewThreatTier()==3,"IV persists after explicit selection");
    int carry,risk;LoopBankSavedPreferences(&carry,&risk);CHECK(carry==0 && risk==3,"IV survives while principal defaults to zero");
    ContinueRun();
    CHECK(CurrentRunThreatTier()==3 && ThreatTierCommittedPlan()==13 && contractKind==3,
          "new run resumes with its IV pressure and contract");
}

void TestSuite_candidate_save(void);
void TestSuite_save(void) {
    TestSuite_candidate_save();
    test_full_chunk_capacity_and_schemas();
    test_exact_file_capacity_roundtrip();
    test_rc246_delete_results();
    test_rc246_log_bound();
    test_historical_v31_v32_layouts();
    test_stable_training_and_snapshot();
    test_stable_slots_and_backups();
    test_append_only_migration_contract_files();
    test_saving_preserves_live_skill_ranks();
    test_v37_prefix_is_migrated_to_current();
    test_continue_rejects_invalid_exit_and_facing();
    test_save_v34_items();
    test_floor_rules_and_flare_roundtrip();
    test_backup_recovery_notice_is_not_a_write_error();
    test_scavenger_quiet_history_survives_continue();
    test_existing_run_progress_roundtrip();
    test_training_items_do_not_leak();
    test_menu_save_keeps_run();
    test_corrupt_save_is_never_overwritten();
    test_legacy_fixtures();
    test_v33_save_is_accepted();
    test_difficulty_multipliers_differ();
    test_difficulty_roundtrips_through_save();
    test_wallet_save();
    test_bank_intensity_preference_is_independent_of_pending_run();
    test_daily_clear_reward_persists();
    test_role_reward_persists_once();
    test_protected_event_schema_and_retired_story();
    test_duplicate_chunk_primary_protection();
    test_p30_profile_preservation();
    test_selected_profile_updates_display();
    test_display_preferences_keep_pending_run();
    test_selected_profile_survives_plain_close();
    test_recovery_error_stays_in_its_slot();
    test_hub_purchase_requires_durable_save();
    test_save_unknown_chunk_roundtrip();
    test_save_backend_errors();
}

void TestSuite_legacy_fixtures(void){test_legacy_fixtures();}
