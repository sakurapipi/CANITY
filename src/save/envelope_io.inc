/* Private save envelope codec and transactional file access. */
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
    /* Validate the complete candidate (including cross-chunk P6 semantics)
       before touching either primary or backup. A transient invalid runtime
       snapshot is retryable, unlike a protected file placed on disk. */
    int candidate=SaveValidateStatus(data,length);
    if(candidate!=1)return candidate<0?candidate:SAVE_ERR_PAYLOAD;
    unsigned char* prior=malloc(SAVE_MAX_FILE_BYTES);
    if(!prior) return SAVE_ERR_CAPACITY;
    long n=ReadWholeFile(path,prior,SAVE_MAX_FILE_BYTES);
    const int status=n>0?SaveValidateStatus(prior,(size_t)n):0;
    /* A file restored while the game is open also deserves the same
       protection as one discovered at startup. Never back it up over
       a healthy previous copy or use another candidate after observing it. */
    if(SaveStatusProtected(status)) {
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
