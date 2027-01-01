/* CANITY 2.6.0 Connection (C3 Online)
 * Server-authoritative online account ledger & client identity persistence. */

#include "network/net_online_ledger.h"
#include "network/net_transport.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define CANITY_WINDOWS_HEADERS_ONLY
#include "common.h"
#undef CANITY_WINDOWS_HEADERS_ONLY
#include <io.h>
#endif

#define ONLINE_LEDGER_MAGIC   0x434F4C33u /* "COL3" */
#define ONLINE_IDENTITY_MAGIC 0x434F4933u /* "COI3" */
#define ONLINE_SAVE_VER       1u

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t nextAccountId;
    int32_t  accountCount;
    int32_t  receiptCount;
} LedgerDiskHeader;

static uint64_t GenSecret64(uint32_t salt) {
    static uint32_t s_seq = 0x260C03u;
    s_seq += 0x9E3779B9u;
    uint32_t raw[4];
    raw[0] = NetNowMs();
    raw[1] = (uint32_t)time(NULL);
    raw[2] = salt;
    raw[3] = s_seq;
    uint64_t v = NetSipHash24(0x43414E4954593236ull, 0x323630334F4E4C49ull, raw, sizeof(raw));
    return v ? v : 1ull;
}

static void LedgerPath(const OnlineServerLedger *L, const char *leaf, char *out, size_t cap) {
    if (L && L->dataDir[0]) {
        snprintf(out, cap, "%s\\%s", L->dataDir, leaf);
    } else {
        const char *env = getenv("CANITY_DATA_DIR");
        if (env && env[0]) snprintf(out, cap, "%s\\%s", env, leaf);
        else snprintf(out, cap, "%s", leaf);
    }
}

static int LedgerSaveDisk(const OnlineServerLedger *L) {
    char path[512], tmp[532];
    LedgerPath(L, "online_server_ledger.dat", path, sizeof(path));
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *f = fopen(tmp, "wb");
    if (!f) return 0;
    LedgerDiskHeader hdr;
    hdr.magic = ONLINE_LEDGER_MAGIC;
    hdr.version = 2u;
    hdr.nextAccountId = L->nextAccountId;
    hdr.accountCount = L->accountCount;
    hdr.receiptCount = L->receiptCount;
    int ok = (fwrite(&hdr, 1, sizeof(hdr), f) == sizeof(hdr));
    if (ok) ok = fwrite(&L->lastMatchId,sizeof(L->lastMatchId),1,f)==1;
    if (ok && L->accountCount > 0) {
        ok = (fwrite(L->accounts, sizeof(OnlineAccountRecord), (size_t)L->accountCount, f) == (size_t)L->accountCount);
    }
    if (ok && L->receiptCount > 0) {
        ok = (fwrite(L->receipts, sizeof(OnlineTxReceiptRecord), (size_t)L->receiptCount, f) == (size_t)L->receiptCount);
    }
    if (ok) ok = fflush(f) == 0;
#ifdef _WIN32
    if (ok) ok = _commit(_fileno(f)) == 0;
#endif
    if (fclose(f) != 0) ok = 0;
#ifdef _WIN32
    if (ok) ok = MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    if (ok) ok = rename(tmp, path) == 0;
#endif
    if (!ok) remove(tmp);
    return ok;
}

void OnlineLedgerInit(OnlineServerLedger *L, const char *dataDir) {
    if (!L) return;
    memset(L, 0, sizeof(*L));
    L->nextAccountId = 10001u;
    L->lastMatchId = 5000u;
    if (dataDir && dataDir[0]) snprintf(L->dataDir, sizeof(L->dataDir), "%s", dataDir);
    L->loaded = 1;

    char path[512];
    LedgerPath(L, "online_server_ledger.dat", path, sizeof(path));
    FILE *f = fopen(path, "rb");
    if (!f) { L->loaded = errno == ENOENT; return; }
    L->loaded = 0;
    LedgerDiskHeader hdr;
    if (fread(&hdr, 1, sizeof(hdr), f) != sizeof(hdr) ||
        hdr.magic != ONLINE_LEDGER_MAGIC || (hdr.version != 1u && hdr.version != 2u) ||
        hdr.accountCount < 0 || hdr.accountCount > ONLINE_LEDGER_MAX_ACCOUNTS ||
        hdr.receiptCount < 0 || hdr.receiptCount > ONLINE_LEDGER_MAX_RECEIPTS) {
        fclose(f);
        return;
    }
    if (hdr.version == 2u && fread(&L->lastMatchId, sizeof(L->lastMatchId), 1, f)!=1) { fclose(f); return; }
    L->nextAccountId = hdr.nextAccountId ? hdr.nextAccountId : 10001u;
    L->accountCount = hdr.accountCount;
    L->receiptCount = hdr.receiptCount;
    if (L->accountCount > 0) {
        if (fread(L->accounts, sizeof(OnlineAccountRecord), (size_t)L->accountCount, f) != (size_t)L->accountCount) {
            L->accountCount = 0; fclose(f); return;
        }
    }
    if (L->receiptCount > 0) {
        if (fread(L->receipts, sizeof(OnlineTxReceiptRecord), (size_t)L->receiptCount, f) != (size_t)L->receiptCount) {
            L->receiptCount = 0; fclose(f); return;
        }
    }
    for (int i=0; i<L->receiptCount; ++i) if (L->lastMatchId<L->receipts[i].matchId) L->lastMatchId=L->receipts[i].matchId;
    L->loaded=1;
    fclose(f);
}

uint32_t OnlineLedgerNextMatchId(OnlineServerLedger *L) {
    if (!L || !L->loaded || L->lastMatchId == UINT32_MAX) return 0;
    ++L->lastMatchId;
    if (!LedgerSaveDisk(L)) { --L->lastMatchId; return 0; }
    return L->lastMatchId;
}

OnlineAccountRecord *OnlineLedgerFindById(OnlineServerLedger *L, uint32_t accountId) {
    if (!L || accountId == 0u) return NULL;
    for (int i = 0; i < L->accountCount; i++) {
        if (L->accounts[i].accountId == accountId) return &L->accounts[i];
    }
    return NULL;
}

OnlineAccountRecord *OnlineLedgerFindSession(OnlineServerLedger *L,
                                             uint32_t accountId, uint64_t sessionToken,
                                             uint32_t nowUnixSec) {
    OnlineAccountRecord *rec = OnlineLedgerFindById(L, accountId);
    if (!rec || sessionToken == 0ull) return NULL;
    if (rec->sessionToken != sessionToken) return NULL;
    if (nowUnixSec > rec->sessionExpireSec) return NULL;
    return rec;
}

int OnlineLedgerAuthOrCreate(OnlineServerLedger *L,
                             uint32_t reqAccountId, uint64_t reqSecret,
                             const char *displayName, uint32_t nowUnixSec,
                             OnlineAccountRecord **outRec) {
    if (!L || !L->loaded || !outRec) return 0;
    int oldCount=L->accountCount;
    uint32_t oldNext=L->nextAccountId;
    OnlineAccountRecord oldRecord={0};
    OnlineAccountRecord *rec = NULL;
    if (reqAccountId != 0u) {
        rec = OnlineLedgerFindById(L, reqAccountId);
        if (rec) {
            if (rec->accountSecret != reqSecret) return 0; /* Wrong secret for existing account */
        }
    }
    if (rec) oldRecord=*rec;
    if (!rec) {
        if (L->accountCount >= ONLINE_LEDGER_MAX_ACCOUNTS) return 0;
        rec = &L->accounts[L->accountCount++];
        memset(rec, 0, sizeof(*rec));
        rec->accountId = L->nextAccountId++;
        rec->accountSecret = GenSecret64(rec->accountId);
        /* Section 08: Fresh online account ALWAYS starts with 1,500G server-side.
         * Never imports offline single-player or LAN bank gold. */
        rec->bankGold = COOP_START_BANK_GOLD;
        rec->lastTxSeq = 0u;
    }

    if (displayName && displayName[0]) {
        snprintf(rec->displayName, sizeof(rec->displayName), "%.24s", displayName);
    } else if (!rec->displayName[0]) {
        snprintf(rec->displayName, sizeof(rec->displayName), "OP-%u", (unsigned int)rec->accountId);
    }

    rec->sessionToken = GenSecret64(rec->accountId ^ nowUnixSec);
    rec->sessionExpireSec = nowUnixSec + 7200u; /* 2-hour renewable session */
    if (!LedgerSaveDisk(L)) { *rec=oldRecord; L->accountCount=oldCount; L->nextAccountId=oldNext; return 0; }
    *outRec = rec;
    return 1;
}

int OnlineLedgerHasCommittedTx(const OnlineServerLedger *L, uint32_t matchId, int32_t floor,
                               uint32_t kind, uint32_t accountId) {
    if (!L || accountId == 0u) return 0;
    for (int i = 0; i < L->receiptCount; i++) {
        const OnlineTxReceiptRecord *r = &L->receipts[i];
        if (r->matchId == matchId && r->kind == kind && r->accountId == accountId) {
            if (kind == COOP_TX_REFUND || kind == COOP_TX_SETTLEMENT || kind == COOP_TX_MATCH_START || r->floor == floor) return 1;
        }
    }
    return 0;
}

static int StageLedgerTx(OnlineServerLedger *L, uint32_t matchId, int32_t floor,
                         uint32_t kind, uint32_t accountId, uint32_t opSeq,
                         int32_t deltaGold, int32_t *outBalanceAfter) {
    if (!L || !L->loaded || !matchId || accountId == 0u) return 0;
    OnlineAccountRecord *rec = OnlineLedgerFindById(L, accountId);
    if (!rec) return 0;

    /* Idempotency check:
     *   - Exact (matchId, floor, kind, accountId, opSeq) replay -> return recorded balance.
     *   - COOP_TX_SETTLEMENT is strictly once per (matchId, accountId) regardless of opSeq
     *     (prevents WAL crash replay from ever double-paying a completed match).
     *   - COOP_TX_REFUND is strictly once per (matchId, accountId) regardless of opSeq. */
    for (int i = 0; i < L->receiptCount; i++) {
        const OnlineTxReceiptRecord *r = &L->receipts[i];
        int sameKey = (r->matchId == matchId && r->kind == kind && r->accountId == accountId);
        if (r->matchId==matchId && r->accountId==accountId &&
            ((r->kind==COOP_TX_REFUND && kind==COOP_TX_SETTLEMENT) || (r->kind==COOP_TX_SETTLEMENT && kind==COOP_TX_REFUND))) return 0;
        if (!sameKey) continue;
        if ((r->floor == floor && r->opSeq == opSeq) ||
            (kind == COOP_TX_SETTLEMENT || kind == COOP_TX_MATCH_START) ||
            (kind == COOP_TX_REFUND)) {
            if (outBalanceAfter) *outBalanceAfter = r->balanceAfter;
            return 1;
        }
    }

    if ((kind==COOP_TX_SETTLEMENT || kind==COOP_TX_REFUND) &&
        !OnlineLedgerHasCommittedTx(L,matchId,1,COOP_TX_MATCH_START,accountId)) return 0;
    if((kind==COOP_TX_MATCH_START && deltaGold>0) ||
       ((kind==COOP_TX_SETTLEMENT || kind==COOP_TX_REFUND) && deltaGold<0))return 0;
    /* When the receipt window fills, retire one *whole* finished seat/match pair.
     * Never evict a live debit, nor a terminal receipt while leaving its old debit replayable. */
    if(L->receiptCount==ONLINE_LEDGER_MAX_RECEIPTS){
        int victim=-1;
        for(int j=0;j<L->receiptCount;j++)if(L->receipts[j].kind==COOP_TX_SETTLEMENT||L->receipts[j].kind==COOP_TX_REFUND){victim=j;break;}
        if(victim<0)return 0;
        uint32_t oldM=L->receipts[victim].matchId,oldA=L->receipts[victim].accountId;
        int n=0;for(int j=0;j<L->receiptCount;j++)if(L->receipts[j].matchId!=oldM||L->receipts[j].accountId!=oldA)L->receipts[n++]=L->receipts[j];
        L->receiptCount=n;
    }

    /* Debit check: server rejects spending more than authoritative online bankGold. */
    int64_t nextBal = (int64_t)rec->bankGold + (int64_t)deltaGold;
    if (nextBal < 0) return 0;
    if (nextBal > 100000000) nextBal = 100000000;

    rec->bankGold = (int32_t)nextBal;
    rec->lastTxSeq++;

    int slot = L->receiptCount;
    L->receiptCount++;
    OnlineTxReceiptRecord *nr = &L->receipts[slot];
    nr->matchId = matchId;
    nr->floor = floor;
    nr->kind = kind;
    nr->accountId = accountId;
    nr->opSeq = opSeq;
    nr->deltaGold = deltaGold;
    nr->balanceAfter = rec->bankGold;

    if (outBalanceAfter) *outBalanceAfter = rec->bankGold;
    if (L->lastMatchId<matchId) L->lastMatchId=matchId;
    return 1;
}

int OnlineLedgerCommitTx(OnlineServerLedger *L, uint32_t matchId, int32_t floor,
                         uint32_t kind, uint32_t accountId, uint32_t opSeq,
                         int32_t amount, int32_t *outBalance) {
    if (!L || !L->loaded) return 0;
    OnlineServerLedger *next=malloc(sizeof *next);
    if (!next) return 0;
    *next=*L;
    int32_t bal=0;
    int ok=StageLedgerTx(next,matchId,floor,kind,accountId,opSeq,amount,&bal);
    if (ok && memcmp(L,next,sizeof *L)) { ok=LedgerSaveDisk(next); if(ok) *L=*next; }
    free(next);
    if (ok && outBalance) *outBalance=bal;
    return ok;
}

/* All occupied seats debit in one file replacement or none debit. Zero principal is still
 * recorded: recovery distinguishes a real, zero-stake match from a pre-commit WAL intent. */
int OnlineLedgerStartParty(OnlineServerLedger *L, uint32_t matchId, const uint32_t accounts[4], const int principal[4]) {
    if (!L || !L->loaded || !matchId || !accounts || !principal) return 0;
    OnlineServerLedger *next=malloc(sizeof *next);
    if (!next) return 0;
    *next=*L;
    int ok=1, seats=0;
    for (int i=0;i<4 && ok;++i) if(accounts[i]) {
        for(int j=0;j<i;++j) if(accounts[j]==accounts[i]) ok=0;
        ++seats;
        if(principal[i]<0 || !ok || !StageLedgerTx(next,matchId,1,COOP_TX_MATCH_START,accounts[i],1,-principal[i],NULL)) ok=0;
    }
    if(ok && seats) ok=LedgerSaveDisk(next); else ok=0;
    if(ok) *L=*next;
    free(next);
    return ok;
}

/* ==================== Client Identity Storage ==================== */
static void IdentityPath(char *out, size_t cap) {
    const char *dir = getenv("CANITY_DATA_DIR");
    if (dir && dir[0]) snprintf(out, cap, "%s\\coop_online_identity.dat", dir);
    else snprintf(out, cap, "coop_online_identity.dat");
}

static void InitDefaultIdentity(OnlineClientIdentity *id) {
    memset(id, 0, sizeof(*id));
    id->magic = ONLINE_IDENTITY_MAGIC;
    id->version = ONLINE_SAVE_VER;
    id->preferredRegion = NET_REGION_CN_EAST;
    id->preferredRole = 0;
    id->preferredPrincipal = 0;
    const char *user = getenv("USERNAME");
    snprintf(id->displayName, sizeof(id->displayName), "%.20s", (user && user[0]) ? user : "OPERATOR");
    const char *dirEnv = getenv("CANITY_ONLINE_DIR");
    snprintf(id->directoryAddr, sizeof(id->directoryAddr), "%s",
             (dirEnv && dirEnv[0]) ? dirEnv : "127.0.0.1:26300");
}

void OnlineIdentityLoad(OnlineClientIdentity *out) {
    if (!out) return;
    InitDefaultIdentity(out);
    char path[512];
    IdentityPath(path, sizeof(path));
    FILE *f = fopen(path, "rb");
    if (!f) return;
    OnlineClientIdentity tmp;
    size_t n = fread(&tmp, 1, sizeof(tmp), f);
    fclose(f);
    if (n != sizeof(tmp) || tmp.magic != ONLINE_IDENTITY_MAGIC || tmp.version != ONLINE_SAVE_VER) {
        return;
    }
    if (tmp.preferredRegion < NET_REGION_CN_EAST || tmp.preferredRegion >= NET_REGION_COUNT) {
        tmp.preferredRegion = NET_REGION_CN_EAST;
    }
    if (tmp.preferredRole < 0 || tmp.preferredRole > 3) tmp.preferredRole = 0;
    if (tmp.preferredPrincipal < 0 || tmp.preferredPrincipal > 5) tmp.preferredPrincipal = 0;
    tmp.displayName[NET_NAME_MAX - 1] = '\0';
    tmp.directoryAddr[47] = '\0';
    tmp.resume.roomCode[NET_ONLINE_CODE_BUF - 1] = '\0';
    tmp.resume.roomName[NET_NAME_MAX - 1] = '\0';
    tmp.resume.gameAddr[31] = '\0';
    if (!tmp.displayName[0]) snprintf(tmp.displayName, sizeof(tmp.displayName), "OPERATOR");
    if (!tmp.directoryAddr[0]) snprintf(tmp.directoryAddr, sizeof(tmp.directoryAddr), "127.0.0.1:26300");
    *out = tmp;
}

int OnlineIdentitySave(const OnlineClientIdentity *id) {
    if (!id) return 0;
    char path[512], tmpPath[532];
    IdentityPath(path, sizeof(path));
    snprintf(tmpPath, sizeof(tmpPath), "%s.tmp", path);
    FILE *f = fopen(tmpPath, "wb");
    if (!f) return 0;
    OnlineClientIdentity copy = *id;
    copy.magic = ONLINE_IDENTITY_MAGIC;
    copy.version = ONLINE_SAVE_VER;
    size_t n = fwrite(&copy, 1, sizeof(copy), f);
    fclose(f);
    if (n != sizeof(copy)) { remove(tmpPath); return 0; }
    remove(path);
    return rename(tmpPath, path) == 0;
}

void OnlineIdentityClearResume(OnlineClientIdentity *id) {
    if (!id) return;
    memset(&id->resume, 0, sizeof(id->resume));
    OnlineIdentitySave(id);
}
