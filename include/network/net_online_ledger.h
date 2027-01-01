#ifndef CANITY_NET_ONLINE_LEDGER_H
#define CANITY_NET_ONLINE_LEDGER_H

#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
#include "network/net_online_protocol.h"

/* CANITY 2.6.0 Connection (C3 Online)
 * 1) Server-side authoritative online account ledger & idempotent tx receipts
 *    (strictly rejects offline/LAN gold imports; fresh account = 1,500G).
 * 2) Client-side identity & reconnect ticket storage (stores NO trusted gold). */

#define ONLINE_LEDGER_MAX_ACCOUNTS   256
#define ONLINE_LEDGER_MAX_RECEIPTS   1024

typedef struct {
    uint32_t accountId;
    uint64_t accountSecret;
    uint64_t sessionToken;
    uint32_t sessionExpireSec;
    int32_t  bankGold;
    uint32_t lastTxSeq;
    char     displayName[NET_NAME_MAX];
} OnlineAccountRecord;

typedef struct {
    uint32_t matchId;
    int32_t  floor;
    uint32_t kind;
    uint32_t accountId;
    uint32_t opSeq;
    int32_t  deltaGold;
    int32_t  balanceAfter;
} OnlineTxReceiptRecord;

typedef struct {
    int                   loaded;
    char                  dataDir[260];
    uint32_t              nextAccountId;
    int                   accountCount;
    OnlineAccountRecord   accounts[ONLINE_LEDGER_MAX_ACCOUNTS];
    int                   receiptCount;
    OnlineTxReceiptRecord receipts[ONLINE_LEDGER_MAX_RECEIPTS];
    uint32_t lastMatchId;
} OnlineServerLedger;

/* Client-side online identity & reconnect ticket (isolated from LAN & SP saves). */
typedef struct {
    int      hasResume;
    uint32_t roomId;
    char     roomCode[NET_ONLINE_CODE_BUF];
    char     roomName[NET_NAME_MAX];
    char     gameAddr[32];
    int32_t  pid;
    uint32_t tokenLo;
    uint32_t tokenHi;
    uint32_t savedUnixSec;
} OnlineResumeTicket;

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t accountId;
    uint64_t accountSecret;
    int32_t  preferredRegion;
    int32_t  preferredRole;
    int32_t  preferredPrincipal;
    char     displayName[NET_NAME_MAX];
    char     directoryAddr[48];
    OnlineResumeTicket resume;
} OnlineClientIdentity;

/* Server ledger API */
uint32_t OnlineLedgerNextMatchId(OnlineServerLedger *L);
int OnlineLedgerStartParty(OnlineServerLedger *L, uint32_t matchId, const uint32_t accounts[4], const int principal[4]);
void OnlineLedgerInit(OnlineServerLedger *L, const char *dataDir);
int  OnlineLedgerAuthOrCreate(OnlineServerLedger *L,
                              uint32_t reqAccountId, uint64_t reqSecret,
                              const char *displayName, uint32_t nowUnixSec,
                              OnlineAccountRecord **outRec);
OnlineAccountRecord *OnlineLedgerFindSession(OnlineServerLedger *L,
                                             uint32_t accountId, uint64_t sessionToken,
                                             uint32_t nowUnixSec);
OnlineAccountRecord *OnlineLedgerFindById(OnlineServerLedger *L, uint32_t accountId);

/* Idempotent authoritative debit/credit with receipt persistence. */
int  OnlineLedgerHasCommittedTx(const OnlineServerLedger *L, uint32_t matchId, int32_t floor,
                                uint32_t kind, uint32_t accountId);
int  OnlineLedgerCommitTx(OnlineServerLedger *L, uint32_t matchId, int32_t floor,
                          uint32_t kind, uint32_t accountId, uint32_t opSeq,
                          int32_t deltaGold, int32_t *outBalanceAfter);

/* Client identity persistence API (strictly separated from SP & LAN profiles). */
void OnlineIdentityLoad(OnlineClientIdentity *out);
int  OnlineIdentitySave(const OnlineClientIdentity *id);
void OnlineIdentityClearResume(OnlineClientIdentity *id);

#endif /* CANITY_NET_ONLINE_LEDGER_H */
