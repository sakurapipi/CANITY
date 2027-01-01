#include "loop_api.h"
/*
 * Canity — 钱包（v6 货币统一的唯一入口）
 *
 * 为什么要有这个模块
 * ──────────────────
 * 统一前项目里有三个货币变量（shards / pendingShards / carryGold），
 * 同一个"钱"在不同系统里是两个变量 —— 改一处忘一处就会算错。
 *
 * 现在只有两个位置：
 *
 *      carryGold   局内携带（可花、可被偷、决定强度档）
 *      bankGold    银行（跨局、不参与局内消费）
 *
 * **所有花钱的地方都必须走这里**。好处：
 *   · 以后加"折扣 / 税 / 手续费"只改这一个文件
 *   · 永远不会出现"某个系统忘了检查余额"
 *   · 自检可以扫源码：除了本文件，不许出现 `carryGold -=` / `bankGold -=`
 *
 * 收入（+=）不强制走这里 —— 收入的来源点很分散且语义各异
 * （箱子 / 撤离 / 成就 / 每日任务），强行统一反而不好读。
 */
#include "common.h"
#include "threat_tier.h"
#include "loop_api.h"
#include "state.h"
#include "world_api.h"
#include "wallet.h"
#include "plan20_ledger.h"

/* Mere transfers are not purchases or earned cash. */
static int plan20Transferring;

/* ---- 查询 ---- */

int WalletRun(void)  {  return carryGold > 0 ? carryGold : 0; }
int WalletBank(void) {   return bankGold > 0 ? bankGold : 0;  }

int WalletTotal(void) {
    int run = WalletRun() > 0 ? WalletRun() : 0;
    int bank = WalletBank() > 0 ? WalletBank() : 0;
    return run > INT_MAX - bank ? INT_MAX : run + bank;
}

int WalletCanPayRun(int n) {
    if(trainingMode && n>=0)return 1;
    if (n < 0) return 0;
    if (n == 0) return 1;
    return WalletRun() >= n;
}

int WalletCanPayBank(int n) {
    if (n < 0) return 0;
    if (n == 0) return 1;
    return WalletBank() >= n;
}

/* ---- 花钱 ---- */

WalletRunSnapshot WalletCaptureRun(void) {
    WalletRunSnapshot snapshot={.balance=carryGold};
    EconomyStateExport(&snapshot.ledger);
    return snapshot;
}

void WalletRestoreRun(WalletRunSnapshot snapshot) {
    carryGold=snapshot.balance;
    EconomyStateImport(&snapshot.ledger);
}

int WalletSpendRun(int n) {
    if(trainingMode && n>=0)return 1;

    if (n < 0) return 0;
    if (n == 0) return 1;
    if (carryGold < n) return 0;
    carryGold -= n;
    EconomyNoteCashSpend(n);
    return 1;
}

int WalletSpendBank(int n) {

    if (n < 0) return 0;
    if (n == 0) return 1;
    if (bankGold < n) return 0;
    bankGold -= n;
    if(!plan20Transferring)EconomyNoteBankSpend(n);
    return 1;
}

/* ---- 收钱 ---- */

void WalletAddRun(int n) {

    if (n <= 0) return;
    if (carryGold < 0) carryGold = 0;
    if(!plan20Transferring)EconomyNoteCashGain(n > INT_MAX-carryGold ? INT_MAX-carryGold : n);
    carryGold = n > INT_MAX - carryGold ? INT_MAX : carryGold + n;
}

void WalletAddBank(int n) {

    if (n <= 0) return;
    if (bankGold < 0) bankGold = 0;
    bankGold = n > INT_MAX - bankGold ? INT_MAX : bankGold + n;
    {  if(bankGold>bankHistMax) bankHistMax=bankGold; }
}

WalletBankCredit WalletGrantBankCredit(int n) {
    WalletBankCredit credit = {bankGold, bankHistMax, 0};
    int before = WalletBank();
    WalletAddBank(n);
    credit.added = WalletBank() - before;
    return credit;
}
void WalletRollbackBankCredit(WalletBankCredit credit) {
    bankGold = credit.previousBalance;
    bankHistMax = credit.previousPeak;
}


/* ---- 被偷（拾荒者）---- */

int WalletStealRun(int n) {

    if (n <= 0) return 0;
    if (carryGold <= 0) return 0;
    if (n > carryGold) n = carryGold;
    carryGold -= n;
    EconomyNoteCashTheft(n);
    return n;
}

/* ---- 转账：银行 → 携带（开局取款）---- */

int WalletWithdraw(int n) {
    if (n <= 0) return 0;
    if (carryGold < 0) carryGold = 0;
    if (n > INT_MAX - carryGold) n = INT_MAX - carryGold;
    if(n<=0)return 0;
    plan20Transferring=1;
    int ok=WalletSpendBank(n);
    if(ok)WalletAddRun(n);
    plan20Transferring=0;
    if(!ok)return 0;
    return n;
}


/* ---- 结算：撤离 / 死亡 ---- */

int WalletDeathRefund(int amount,int percent){
    return (int)(((long long)(amount>0?amount:0)*percent+50)/100);
}
int WalletPreviewSettle(int survived, int profit) {


    int gain;
    if (survived) {
        int p = profit;
        if (p < 0) p = 0;
        /* 银行博弈：携带越多，倍数越高（保留原有机制） */
        float ratio = (bankHistMax > 0)
                    ? (float)carryAtRunStart / (float)bankHistMax : 1.0f;
        if (ratio < 0.0f) ratio = 0.0f;
        if (ratio > 1.0f) ratio = 1.0f;
        float mult = 1.0f + ratio;
        if (mult > BANK_MAX_MULT) mult = BANK_MAX_MULT;
        int principal = carryGold < carryAtRunStart ? carryGold : carryAtRunStart;
        if (principal < 0) principal = 0;
        double value = (double)principal + (double)p * mult + 0.5;
        gain = value >= INT_MAX ? INT_MAX : (int)value;

    } else {
        gain = WalletDeathRefund(carryGold,ThreatTierRefundPercent(CurrentRunThreatTier()));

    }

    if (gain>INT_MAX-bankGold) gain=INT_MAX-bankGold;
    return gain;
}

void WalletSettle(int survived,int profit) {
    WalletApplySettlement(survived,WalletPreviewSettle(survived,profit));
}

void WalletApplySettlement(int survived,int gain) {
    if(trainingMode){carryGold=0;carryAtRunStart=0;return;}

    if (survived) { if (bankStreak < INT_MAX) bankStreak++; } else bankStreak = 0;
    WalletAddBank(gain);
    if (bankGold > bankHistMax) bankHistMax = bankGold;

    carryGold = 0;
    carryAtRunStart = 0;
}
