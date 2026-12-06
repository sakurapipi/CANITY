/* CANITY settlement observations. No wallet mutation in this module. */
#include "common.h"
#include "plan20_ledger.h"

static P20LedgerState state;
static int receiptKnown,receiptStart,receiptBase,receiptSeal,receiptRate;
void EconomyReceiptSet(int known,int start,int base,int seal,int rate){
    receiptKnown=!!known;receiptStart=start;receiptBase=base;receiptSeal=seal;receiptRate=rate;
}
int EconomyReceiptGet(int *start,int *base,int *seal,int *rate){
    if(!receiptKnown)return 0;
    *start=receiptStart;*base=receiptBase;*seal=receiptSeal;*rate=receiptRate;return 1;
}
static void addCounter(int *n,int x) {
    if (x <= 0) return;
    if (*n > INT_MAX - x) { *n = INT_MAX; state.countersSaturated = 1; }
    else *n += x;
}
void EconomyLedgerBegin(int bankStart) {
    receiptKnown=0; memset(&state,0,sizeof(state)); state.known=1; state.bankStart=bankStart<0?0:bankStart;
}
void EconomyStateExport(P20LedgerState *out) { if(out)*out=state; }
int EconomyStateValid(const P20LedgerState *s) {
    if (!s || (s->known!=0 && s->known!=1) || s->bankStart<0 || s->cashFromPlay<0 ||
        s->cashSpent<0 || s->cashStolen<0 || s->bankSpent<0 ||
        (s->countersSaturated!=0 && s->countersSaturated!=1) ||
        s->sealedFloor<0 || s->sealedCratePlusOne<0 || s->sealedCratePlusOne>MAX_CONTAINERS ||
        s->sealedBase<0 || s->sealedBonus<0 || s->sealedBonus>s->sealedBase/5 ||
        s->sealedBonus>INT_MAX-s->sealedBase || (long long)s->sealedBonus>(long long)s->sealedFloor*35)
        return 0;
    if ((!s->sealedFloor)!=(!s->sealedCratePlusOne) || (!s->sealedFloor)!=(!s->sealedBase))return 0;
    if(!s->known && (s->bankStart || s->cashFromPlay || s->cashSpent || s->cashStolen ||
        s->bankSpent || s->countersSaturated || s->sealedFloor)) return 0;
    return 1;
}
void EconomyStateImport(const P20LedgerState *s) {
    receiptKnown=0; if(EconomyStateValid(s))state=*s;else memset(&state,0,sizeof(state));
}
void EconomyNoteCashGain(int n) { if(state.known)addCounter(&state.cashFromPlay,n); }
void EconomyNoteCashSpend(int n) { if(state.known)addCounter(&state.cashSpent,n); }
void EconomyNoteCashTheft(int n) { if(state.known)addCounter(&state.cashStolen,n); }
void EconomyNoteBankSpend(int n) { if(state.known)addCounter(&state.bankSpent,n); }
/* Strictly increasing floor numbers and searched-container world state prevent
 * re-using either the same floor or a reloaded completed crate. Counted only
 * when the exact ordinary floating cash slice is actually forfeited. */
int EconomySealOffer(int floor,int crateIndex,int base) {
    if (!state.known || floor<=state.sealedFloor || crateIndex<0 || crateIndex>=MAX_CONTAINERS || base<=0)
        return 0;
    int bonus=base/5; if(bonus>35)bonus=35;
    long long total=(long long)state.sealedBase+base+state.sealedBonus+bonus;
    if(total>INT_MAX)return 0;
    state.sealedFloor=floor; state.sealedCratePlusOne=crateIndex+1;
    state.sealedBase+=base; state.sealedBonus+=bonus;
    return 1;
}
int EconomySealClose(int survived) {
    int award=survived?state.sealedBase+state.sealedBonus:0;
    state.sealedBase=state.sealedBonus=state.sealedFloor=state.sealedCratePlusOne=0;
    return award;
}
static int cents(double n) {
    if(!isfinite(n) || n<=0)return 0;
    return n>=INT_MAX-.5?INT_MAX:(int)(n+.5);
}
P20ShadowResult EconomyPriceShadows(P20ShadowInput i) {
    P20ShadowResult s={0}; int p=i.principal>0?i.principal:0, w=i.wallet>0?i.wallet:0;
    float r=i.histPeak>0?(float)p/(float)i.histPeak:1.0f; r=fminf(1,fmaxf(0,r)); s.carriedRatio=r;
    s.rawProfit=w>p?w-p:0; s.principalReturned=i.survived?(w<p?w:p):0;
    if(!i.survived){s.b=s.c=i.actualBaseGain;return s;}
    /* Keep exact current staged rounding when this cross-term is zero. */
    if(i.skill==1.0f || r==0)s.b=i.actualBaseGain;
    else {
        int q=cents((double)s.rawProfit*(i.performance*i.depth*i.contract));
        s.b=cents((double)s.principalReturned+(double)q*(i.skill+r));
    }
    /* Stress test only: neutral SAFE must remain 0.8, not 1 or 0. */
    double bonus=fmax(0.0,i.performance-1.0)+fmax(0.0,i.depth-1.0)+fmax(0.0,i.skill-1.0)+r;
    double multiplier=i.contract+fmin(.50,bonus);
    s.c=cents((double)s.principalReturned+s.rawProfit*multiplier);
    return s;
}
