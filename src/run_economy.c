#include "event_runtime.h"
#include "common.h"
#include "run_economy.h"
#include "entity.h"
#include "loop_api.h"
#include "player_api.h"
#include "world_api.h"
#include "wallet.h"
#include "bench.h"
#include "state.h"
#include "control_effect.h"
#include "bestiary.h"
#include "skills.h"
#include "relics.h"
#include "room_theme.h"
#include "daily.h"
#include "config_256.h"
#include "environment_256.h"
#include "system_256.h"
static PursuitCredit credit[MON_HUNTER_MAX+LIGHTBEAST_MAX];
static int ledgerFloor=0,rhythmPaid=0;
static unsigned paidMask=0;
static void BindFloor(void){if(ledgerFloor!=currentLevel){ledgerFloor=currentLevel;paidMask=0;rhythmPaid=0;memset(credit,0,sizeof(credit));}}
void RunEconomyReset(void){ledgerFloor=0;paidMask=0;rhythmPaid=0;memset(credit,0,sizeof(credit));}
void RunEconomyTick(float dt){
    if(trainingMode || currentState!=STATE_PLAYING || !(dt>0))return;
    BindFloor();
    for(int i=0;i<MON_HUNTER_MAX+LIGHTBEAST_MAX;i++){
        Monster* m=i<MON_HUNTER_MAX?&monHunters[i]:&lightBeasts[i-MON_HUNTER_MAX];
        PursuitCredit* c=&credit[i];
        if(!m->active || (paidMask&(1u<<i))){memset(c,0,sizeof(*c));continue;}
        float distance=Dist2(m->x,m->y,posX,posY);
        int sight=HasLOS(m->x,m->y,posX,posY);
        if(ControlActive() || m->hitCooldown>c->contactCooldown+.1f){memset(c,0,sizeof(*c));c->contactCooldown=m->hitCooldown;continue;}
        c->contactCooldown=m->hitCooldown;
        int targeted=m->state==1 && m->stun<=0 && hiddenIn<0 && distance<64 && sight && Dist2(m->tx,m->ty,posX,posY)<4;
        if(targeted){c->engaged+=dt;c->quiet=0;if(c->engaged>=4)c->armed=1;}
        else if(!c->armed)c->engaged=fmaxf(0,c->engaged-dt*.5f);
        if(c->armed){
            if(m->state==0 && (hiddenIn>=0 || !sight) && distance>=36)c->quiet+=dt;else c->quiet=0;
            if(c->quiet>=6){
                int reward=(int)((35+fminf(65,currentLevel*4))*BenchEscapeGoldMul()*
                                 (CanityRules256Active() ? Env256CovenantRewardMul() : 1.0f)*
                                 (Sys256ExpandedAnomaly(END_ANOM_HUNT_NIGHT)?1.25f:1.0f));
                BestiaryMarkEscaped(i<MON_HUNTER_MAX?BST_ID_HUNTER:BST_ID_LIGHT);
                Sys256DossierEscapeActor(i);
                WalletAddRun(reward);totalGoldEarned+=reward;paidMask|=1u<<i;memset(c,0,sizeof(*c));
            }
        }
    }
}
int RunEconomyRhythmRemaining(void){
    return trainingMode?0:(ledgerFloor==currentLevel?90-rhythmPaid:90);
}
int RunEconomyRhythmGold(int hits,int bestCombo){
    if(trainingMode || hits<8)return 0;
    BindFloor();
    int amount=12+hits/4+bestCombo/5;
    if(BenchHas(BENCH_POCKET_CHANGE))amount=amount*6/5;
    if(amount>45)amount=45;
    if(rhythmPaid>=90)amount=0;
    else if(amount>90-rhythmPaid)amount=90-rhythmPaid;
    if(amount<0)amount=0;
    rhythmPaid+=amount;if(rhythmPaid>90)rhythmPaid=90;WalletAddRun(amount);totalGoldEarned+=amount;return amount;
}
void RunEconomyCapture(int* floor,unsigned* mask,int* gold){*floor=ledgerFloor;*mask=paidMask;*gold=rhythmPaid;}
void RunEconomyRestore(int floor,unsigned mask,int gold){ledgerFloor=floor;paidMask=mask&(31u|0x80000000u);rhythmPaid=gold<0?0:gold>90?90:gold;memset(credit,0,sizeof(credit));}

void RunEconomyCapturePursuit(PursuitCredit out[MON_HUNTER_MAX+LIGHTBEAST_MAX]) {
    if(ledgerFloor==currentLevel)memcpy(out,credit,sizeof credit);
}

void RunEconomyRestorePursuit(const PursuitCredit saved[MON_HUNTER_MAX+LIGHTBEAST_MAX]) {
    if(ledgerFloor!=currentLevel)return;
    for(int i=0;i<MON_HUNTER_MAX+LIGHTBEAST_MAX;i++) {
        PursuitCredit item=saved[i];
        if(!(item.engaged>=0 && isfinite(item.engaged) && item.quiet>=0 && item.quiet<=6 &&
             (item.armed==0 || item.armed==1) && item.contactCooldown>=0 &&
             isfinite(item.contactCooldown))) continue;
        credit[i]=item;
    }
}

void RunEconomyFloorGold(void){
    if(trainingMode)return;
    BindFloor();if(paidMask&0x80000000u)return;
    float floorGold=modShardMul/DailyCrateOnlyGoldMul();
    int reward=(int)(GoldExitAt(currentLevel)*BenchExitGoldMul()*RelicShardMul()*floorGold*
                     RoomThemeLootMul()*SkillGoldMul()*(RunFuseLess()?.9f:1)+.5f);
    reward+=containerCount*GOLD_NEWROOM;
    reward+=EventGoldCredit(EVENT_EXIT,reward,0);
    if(reward>0){WalletAddRun(reward);totalGoldEarned+=reward;}
    paidMask|=0x80000000u;
}
