#ifndef CANITY_NET_TX_RECOVERY_H
#define CANITY_NET_TX_RECOVERY_H

#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
#include "network/net_online_ledger.h"

/* CANITY 2.6.0 Connection (C6 Balance & Stability)
 * Write-Ahead Transaction & Safe-Checkpoint Recovery Journal (section 09.3):
 *   - Persists committed debits, payouts, and safe floor checkpoints to WAL
 *   - On server restart: replays unapplied receipts idempotently by sequence ID,
 *     and auto-refunds interrupted matches lacking a recoverable checkpoint
 *     (forbids re-settling an entire completed run or double-charging on reconnect) */

#define NET_WAL_MAX_ENTRIES  2048
#define NET_WAL_KIND_DEBIT       1u
#define NET_WAL_KIND_CHECKPOINT  2u
#define NET_WAL_KIND_SETTLE      3u
#define NET_WAL_KIND_REFUND      4u

typedef struct {
    uint32_t seq;
    uint32_t unixSec;
    uint32_t kind;
    uint32_t matchId;
    int32_t  floor;
    uint32_t seed;
    uint32_t accountId;
    int32_t  amountGold; /* Positive for payout/refund, negative for debit */
    uint8_t  mode;
    uint8_t  tier;
    uint16_t checksum;
} NetWalEntry;

typedef struct {
    int replayedCount;
    int refundedMatches;
    int refundedAccounts;
    int recoveredCheckpoints;
} NetRecoveryReport;

void NetRecoveryInit(const char *dataDir);
int NetRecoveryAppendDebit(uint32_t matchId, int32_t floor, uint32_t accountId, int32_t debitPositive);
void NetRecoveryAppendCheckpoint(uint32_t matchId, int32_t floor, uint32_t seed, uint8_t mode, uint8_t tier);
int NetRecoveryAppendSettlement(uint32_t matchId, int32_t floor, uint32_t accountId, int32_t payoutGold);

/* Runs once during server startup before accepting connections. */
void NetRecoveryReplayOnBoot(OnlineServerLedger *ledger, NetRecoveryReport *outReport);

/* Looks up the latest committed receipt for reconnect resend (prevents double charge). */
int  NetRecoveryFindLatestReceipt(uint32_t matchId, uint32_t accountId, NetOnlineReceipt *out);

#endif /* CANITY_NET_TX_RECOVERY_H */
