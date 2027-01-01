/* CANITY 2.6.0 Connection (C6 Balance & Stability)
 * Write-Ahead Journal (WAL) for server crash recovery, idempotent receipt replay,
 * and automatic pending-debit refund when no safe checkpoint exists. */

#include "network/net_tx_recovery.h"
#include "coop/coop_types.h"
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

#define NET_WAL_MAGIC 0x4357414Cu /* "CWAL" */

typedef struct {
    uint32_t magic;
    uint32_t count;
} WalDiskHeader;

static char        g_walDir[260];
static NetWalEntry g_wal[NET_WAL_MAX_ENTRIES];
static uint32_t    g_walCount = 0u;
static uint32_t    g_walNextSeq = 1u;

static uint16_t ComputeEntryChecksum(const NetWalEntry *e) {
    const uint8_t *p = (const uint8_t *)e;
    size_t n = offsetof(NetWalEntry, checksum);
    uint32_t sum = 0x5A17u;
    for (size_t i = 0; i < n; i++) sum = ((sum << 5) + sum) ^ p[i];
    return (uint16_t)(sum & 0xFFFFu);
}

static void BuildWalPath(char *out, size_t cap) {
    if (g_walDir[0]) snprintf(out, cap, "%s\\online_wal_journal.dat", g_walDir);
    else {
        const char *env = getenv("CANITY_DATA_DIR");
        if (env && env[0]) snprintf(out, cap, "%s\\online_wal_journal.dat", env);
        else snprintf(out, cap, "online_wal_journal.dat");
    }
}

static int FlushWalDisk(void) {
    char path[512], tmp[532];
    BuildWalPath(path, sizeof(path));
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *f = fopen(tmp, "wb");
    if (!f) return 0;
    WalDiskHeader h;
    h.magic = NET_WAL_MAGIC;
    h.count = g_walCount;
    int ok = (fwrite(&h, 1, sizeof(h), f) == sizeof(h));
    if (ok && g_walCount > 0u) {
        ok = (fwrite(g_wal, sizeof(NetWalEntry), g_walCount, f) == g_walCount);
    }
    if(ok) ok=fflush(f)==0;
#ifdef _WIN32
    if(ok) ok=_commit(_fileno(f))==0;
#endif
    if(fclose(f)!=0) ok=0;
#ifdef _WIN32
    if(ok) ok=MoveFileExA(tmp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
#else
    if(ok) ok=rename(tmp,path)==0;
#endif
    if(!ok) remove(tmp);
    return ok;
}

static int AppendWalEntry(uint32_t kind, uint32_t matchId, int32_t floor,
                           uint32_t seed, uint32_t accountId, int32_t amountGold,
                           uint8_t mode, uint8_t tier) {
    for(uint32_t i=0;i<g_walCount;i++) if(g_wal[i].matchId==matchId && g_wal[i].kind==kind &&
        g_wal[i].accountId==accountId && (kind!=NET_WAL_KIND_CHECKPOINT || g_wal[i].floor==floor))
        return kind!=NET_WAL_KIND_SETTLE || g_wal[i].amountGold==amountGold;
    int full=g_walCount>=NET_WAL_MAX_ENTRIES; NetWalEntry old=g_wal[0];
    if (g_walCount >= NET_WAL_MAX_ENTRIES) {
        memmove(&g_wal[0], &g_wal[1], sizeof(NetWalEntry) * (NET_WAL_MAX_ENTRIES - 1));
        g_walCount = NET_WAL_MAX_ENTRIES - 1;
    }
    NetWalEntry *e = &g_wal[g_walCount++];
    memset(e, 0, sizeof(*e));
    e->seq = g_walNextSeq++;
    e->unixSec = (uint32_t)time(NULL);
    e->kind = kind;
    e->matchId = matchId;
    e->floor = floor;
    e->seed = seed;
    e->accountId = accountId;
    e->amountGold = amountGold;
    e->mode = mode;
    e->tier = tier;
    e->checksum = ComputeEntryChecksum(e);
    if(FlushWalDisk()) return 1;
    --g_walCount; --g_walNextSeq;
    if(full) { memmove(g_wal+1,g_wal,g_walCount*sizeof *g_wal); g_wal[0]=old; ++g_walCount; }
    return 0;
}

void NetRecoveryInit(const char *dataDir) {
    memset(g_wal, 0, sizeof(g_wal));
    g_walCount = 0u;
    g_walNextSeq = 1u;
    if (dataDir && dataDir[0]) snprintf(g_walDir, sizeof(g_walDir), "%s", dataDir);
    else g_walDir[0] = '\0';

    char path[512];
    BuildWalPath(path, sizeof(path));
    FILE *f = fopen(path, "rb");
    if (!f) return;
    WalDiskHeader h;
    if (fread(&h, 1, sizeof(h), f) != sizeof(h) ||
        h.magic != NET_WAL_MAGIC || h.count > NET_WAL_MAX_ENTRIES) {
        fclose(f);
        return;
    }
    if (h.count > 0u) {
        uint32_t got = (uint32_t)fread(g_wal, sizeof(NetWalEntry), h.count, f);
        uint32_t valid = 0u;
        for (uint32_t i = 0; i < got; i++) {
            if (g_wal[i].checksum == ComputeEntryChecksum(&g_wal[i])) {
                if (valid != i) g_wal[valid] = g_wal[i];
                if (g_wal[valid].seq >= g_walNextSeq) g_walNextSeq = g_wal[valid].seq + 1u;
                valid++;
            }
        }
        g_walCount = valid;
    }
    fclose(f);
}

int NetRecoveryAppendDebit(uint32_t matchId, int32_t floor, uint32_t accountId, int32_t debitPositive) {
    if (debitPositive < 0) return 0;
    return AppendWalEntry(NET_WAL_KIND_DEBIT, matchId, floor, 0u, accountId, -debitPositive, 0u, 0u);
}

void NetRecoveryAppendCheckpoint(uint32_t matchId, int32_t floor, uint32_t seed, uint8_t mode, uint8_t tier) {
    AppendWalEntry(NET_WAL_KIND_CHECKPOINT, matchId, floor, seed, 0u, 0, mode, tier);
}

int NetRecoveryAppendSettlement(uint32_t matchId, int32_t floor, uint32_t accountId, int32_t payoutGold) {
    return AppendWalEntry(NET_WAL_KIND_SETTLE, matchId, floor, 0u, accountId, payoutGold, 0u, 0u);
}

static int HasEntryForMatchAccount(uint32_t matchId, uint32_t accountId, uint32_t kind) {
    for (uint32_t i = 0; i < g_walCount; i++) {
        if (g_wal[i].matchId == matchId && g_wal[i].accountId == accountId && g_wal[i].kind == kind) {
            return 1;
        }
    }
    return 0;
}

void NetRecoveryReplayOnBoot(OnlineServerLedger *ledger, NetRecoveryReport *outReport) {
    NetRecoveryReport rep;
    memset(&rep, 0, sizeof(rep));
    if (!ledger) {
        if (outReport) *outReport = rep;
        return;
    }

    /* 1. Idempotently replay ONLY committed WAL settlements missing from the ledger. */
    for (uint32_t i = 0; i < g_walCount; i++) {
        const NetWalEntry *e = &g_wal[i];
        if (e->kind == NET_WAL_KIND_SETTLE && e->accountId != 0u) {
            if (OnlineLedgerHasCommittedTx(ledger,e->matchId,1,COOP_TX_MATCH_START,e->accountId) &&
                !OnlineLedgerHasCommittedTx(ledger, e->matchId, e->floor, COOP_TX_SETTLEMENT, e->accountId)) {
                int32_t bal = 0;
                if (OnlineLedgerCommitTx(ledger, e->matchId, e->floor, COOP_TX_SETTLEMENT,
                                         e->accountId, e->seq, e->amountGold, &bal)) {
                    rep.replayedCount++;
                }
            }
        } else if (e->kind == NET_WAL_KIND_CHECKPOINT) {
            rep.recoveredCheckpoints++;
        }
    }

    /* 2. Refund interrupted debits when a match never settled AND has no recoverable checkpoint.
     * Strictly forbids re-settling completed runs or double-refunding. */
    uint32_t refundedMatchIds[64];
    int refundedMatchCount = 0;
    uint32_t initialCount = g_walCount;
    for (uint32_t i = 0; i < initialCount; i++) {
        const NetWalEntry *e = &g_wal[i];
        if (e->kind != NET_WAL_KIND_DEBIT || e->accountId == 0u || e->amountGold >= 0) continue;
        if (HasEntryForMatchAccount(e->matchId, e->accountId, NET_WAL_KIND_SETTLE)) continue;
        if (HasEntryForMatchAccount(e->matchId, e->accountId, NET_WAL_KIND_REFUND)) continue;
        /* Existing checkpoints contain metadata only, not an actually restorable world.
         * Never strand a debit or manufacture a refund from an uncommitted WAL intent. */
        if (!OnlineLedgerHasCommittedTx(ledger,e->matchId,1,COOP_TX_MATCH_START,e->accountId) ||
             OnlineLedgerHasCommittedTx(ledger,e->matchId,e->floor,COOP_TX_SETTLEMENT,e->accountId)) continue;
        if (OnlineLedgerHasCommittedTx(ledger, e->matchId, e->floor, COOP_TX_REFUND, e->accountId)) continue;

        int32_t refundAmt = -e->amountGold;
        int32_t balAfter = 0;
        if (OnlineLedgerCommitTx(ledger, e->matchId, e->floor, COOP_TX_REFUND,
                                 e->accountId, 0x80000000u | e->seq, refundAmt, &balAfter)) {
            AppendWalEntry(NET_WAL_KIND_REFUND, e->matchId, e->floor, 0u, e->accountId, refundAmt, 0u, 0u);
            rep.refundedAccounts++;
            int seen = 0;
            for (int m = 0; m < refundedMatchCount; m++) {
                if (refundedMatchIds[m] == e->matchId) { seen = 1; break; }
            }
            if (!seen) {
                if (refundedMatchCount < 64) refundedMatchIds[refundedMatchCount++] = e->matchId;
                rep.refundedMatches++;
            }
        }
    }

    /* If the bounded WAL rotated, an unretired, open ledger debit is authoritative.
     * Settled/refunded pairs are retired together, so they can never be synthesized again. */
    NetWalEntry pending[ONLINE_LEDGER_MAX_RECEIPTS]; unsigned nPending=0;
    for(int i=0;i<ledger->receiptCount;i++){
        const OnlineTxReceiptRecord *r=&ledger->receipts[i];
        if(r->kind!=COOP_TX_MATCH_START || r->deltaGold>=0 ||
           OnlineLedgerHasCommittedTx(ledger,r->matchId,0,COOP_TX_SETTLEMENT,r->accountId) ||
           OnlineLedgerHasCommittedTx(ledger,r->matchId,0,COOP_TX_REFUND,r->accountId) ||
           HasEntryForMatchAccount(r->matchId,r->accountId,NET_WAL_KIND_SETTLE))continue;
        pending[nPending++]=(NetWalEntry){.matchId=r->matchId,.floor=r->floor,.accountId=r->accountId,.amountGold=r->deltaGold,.seq=r->opSeq};
    }
    for(unsigned j=0;j<nPending;j++){
        const NetWalEntry *e=&pending[j];
        if(OnlineLedgerCommitTx(ledger,e->matchId,e->floor,COOP_TX_REFUND,e->accountId,e->seq,-e->amountGold,NULL)){
            AppendWalEntry(NET_WAL_KIND_REFUND,e->matchId,e->floor,0,e->accountId,-e->amountGold,0,0);
            ++rep.refundedAccounts;int seen=0;
            for(int k=0;k<refundedMatchCount;k++)if(refundedMatchIds[k]==e->matchId)seen=1;
            if(!seen){if(refundedMatchCount<64)refundedMatchIds[refundedMatchCount++]=e->matchId;++rep.refundedMatches;}
        }
    }
    if (outReport) *outReport = rep;
}

int NetRecoveryFindLatestReceipt(uint32_t matchId, uint32_t accountId, NetOnlineReceipt *out) {
    if (!out || accountId == 0u) return 0;
    for (int i = (int)g_walCount - 1; i >= 0; i--) {
        const NetWalEntry *e = &g_wal[i];
        if (e->matchId == matchId && e->accountId == accountId &&
            (e->kind == NET_WAL_KIND_SETTLE || e->kind == NET_WAL_KIND_DEBIT || e->kind == NET_WAL_KIND_REFUND)) {
            memset(out, 0, sizeof(*out));
            out->accountId = accountId;
            out->lastTxSeq = e->seq;
            out->matchId = e->matchId;
            out->deltaGold = e->amountGold;
            out->settled = (uint8_t)(e->kind == NET_WAL_KIND_SETTLE || e->kind == NET_WAL_KIND_REFUND);
            out->survived = (uint8_t)(e->kind == NET_WAL_KIND_SETTLE && e->amountGold > 0);
            return 1;
        }
    }
    return 0;
}
