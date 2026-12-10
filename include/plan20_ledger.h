#ifndef CANITY_PLAN20_LEDGER_H
#define CANITY_PLAN20_LEDGER_H

/* Fixed-width save wire (one v47 subrecord); no pointers, owned by economy.
 * All-zero represents an older slot with unknown run opening balance. */
typedef struct {
    int known, bankStart, cashFromPlay, cashSpent, cashStolen, bankSpent;
    int countersSaturated;
    int sealedFloor, sealedCratePlusOne, sealedBase, sealedBonus;
} P20LedgerState;
typedef char P20LedgerWireSize[(sizeof(P20LedgerState) == 44) ? 1 : -1];
void EconomyStateExport(P20LedgerState *out);
int EconomyStateValid(const P20LedgerState *s);
void EconomyStateImport(const P20LedgerState *s);
void EconomyLedgerBegin(int bankStart);
void EconomyReceiptSet(int known,int bankStart,int baseCredit,int sealAward,int rate);
int EconomyReceiptGet(int *bankStart,int *baseCredit,int *sealAward,int *rate);
void EconomyNoteCashGain(int amount);
void EconomyNoteCashSpend(int amount);
void EconomyNoteCashTheft(int amount);
void EconomyNoteBankSpend(int amount);
int EconomySealOffer(int floor, int crateIndex, int base);
int EconomySealClose(int survived);

typedef struct {
    int principal, wallet, histPeak, actualBaseGain;
    float performance, depth, contract, skill;
    int survived;
} P20ShadowInput;
typedef struct { int rawProfit, principalReturned, b, c; float carriedRatio; } P20ShadowResult;
/* Pure: B/C return hypothetical wallet credit only, never transferable. */
P20ShadowResult EconomyPriceShadows(P20ShadowInput i);
void TelemetryPlan20Settle(const P20LedgerState *s, P20ShadowInput i, P20ShadowResult options,
                           int bankBefore, int bankAfter, int endingBonus, int sealAward,
                           int floor, int mode, int role, int tier, int seed, float seconds);
#endif
