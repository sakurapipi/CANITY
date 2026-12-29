#include "common.h"
#include "airlock.h"
#include "state.h"
#include "world_api.h"
#include "player_api.h"
#include "present_api.h"
#include "shop.h"
#include "tactical_tools.h"
#include "wallet.h"
#include "save.h"
#include "audio.h"
#include "lang.h"

unsigned airServices;
static float drawers[4],confirmTime,receipt;
static int focus=-1,chargeChoice,prior,armed;
static const char *note;

void CounterReset(void){
    memset(drawers,0,sizeof drawers);
    focus=-1;chargeChoice=2;confirmTime=receipt=0;prior=7;armed=0;
}
void CounterReady(void){
    CounterReset();
    ShopOpen(currentLevel);
    shopPage=SHP_SHOP;
}
int CounterRow(void){return air.phase==AIR_READY?focus:-1;}
int CounterMenu(void){return CounterRow()>=0 && focus<4;}
float CounterDrawer(int i){return sinf(drawers[i]*3.141593f);}
int CounterItem(int i){
    static const int ids[]={1,0,2,3,4,5,14,15,6};
    if(air.phase!=AIR_READY)return -1;
    int k=shopOffer[i];
    return k>=TOOL_SHOP_FIRST?7+k-TOOL_SHOP_FIRST:k>=0 && k<9?ids[k]:-1;
}
/* Facing south, screen-right points towards decreasing cabin X. The shop
   remains in offer order. Only the physical placement projects that order. */
float CounterSlotX(int row){
    return row==4?1.57f:row==5?5.43f:4.625f-.75f*row;
}
int CounterSlotAt(float x){
    if(!isfinite(x) || x<1.2f || x>5.8f)return -1;
    if(x<2)return 4;
    if(x>=5)return 5;
    for(int i=0;i<4;i++)if(x>=CounterSlotX(i)-.375f)return i;
    return -1;
}
static int target(void){
    if(dirY<.28f || air.y<1.85f)return -1;
    return CounterSlotAt(air.x+(3.66f-air.y)*dirX/dirY);
}
static void notify(const char *s){note=s;receipt=1.45f;}
static int quote(float *gain){
    float max=(float)BatteryMax(),missing=max-battery;
    if(missing<=0 || (airServices&AIR_CHARGED))return 0;
    float portion=chargeChoice==0?.2f:chargeChoice==1?.5f:1;
    *gain=fminf(missing,portion*max);
    if(*gain>=missing)return (int)ceilf(100*missing/max);
    return chargeChoice==0?25:55;
}
static int sealAmount(void){
    const char *setting=getenv("CANITY_SEAL");
    if((setting && !strcmp(setting,"0")) || (airServices&AIR_BANKED))return 0;
    return WalletRun()/5;
}
static int fee(int n){return (n*3LL+19)/20;}
static void commitService(int bank){
    float delta=0,old=battery;
    int cost=bank?sealAmount():quote(&delta),net=cost-fee(cost);
    if(cost<=0 || (bank && (net<=0 || WalletBank()>INT_MAX-net)))return;
    WalletRunSnapshot snapshot=WalletCaptureRun();
    WalletBankCredit credit={0};
    unsigned bit=bank?AIR_BANKED:AIR_CHARGED;
    if(!WalletSpendRun(cost)){notify(Tr("Not enough gold","金币不够"));return;}
    if(bank)credit=WalletGrantBankCredit(net);
    else battery=fminf(BatteryMax(),battery+delta);
    airServices|=bit;
    int ok=!bank || credit.added==net;
    if(ok)SaveGame();
    if(!ok || g_saveState!=1){
        airServices&=~bit;
        if(bank)WalletRollbackBankCredit(credit);
        WalletRestoreRun(snapshot);battery=old;
        notify(Tr("Not saved - cancelled","存档失败，已取消"));return;
    }
    PlaySfx(bank?SFX_PICKUP:SFX_POWER,.44f);
    notify(bank?Tr("Gold secured","金币已存入"):Tr("Charged","充电完成"));
}
int CounterTick(float dt,int press,int use){
    ShopTickCooldown(dt);
    receipt=fmaxf(0,receipt-dt);
    for(int i=0;i<4;i++)drawers[i]=fmaxf(0,drawers[i]-dt*1.5f);
    int row=target();
    int down=(keys[VK_LEFT]?1:0)|(keys[VK_RIGHT]?2:0)|(keys[VK_F5]?4:0);
    int taps=down&~prior;prior=down;
    if(row!=focus){receipt=0;focus=row;armed=0;confirmTime=0;}
    if(!use){armed=0;confirmTime=0;}
    if(row<0)return 0;
    if(row==5){
        if(press)armed=1;
        if(armed && use && sealAmount()>1){
            confirmTime+=dt;
            if(confirmTime>=1.15f){commitService(1);armed=0;confirmTime=0;}
        }
    }else if(row==4){
        if(taps&3)chargeChoice=(chargeChoice+(taps&1?2:1))%3;
        if(press)commitService(0);
    }else if((taps&4) && !shopRefreshUsed && ShopRefreshCooldown()<=0){
        ShopRefresh();SaveGame();
        notify(g_saveState==1?Tr("Stock refreshed","补给已刷新"):Tr("Save failed","存档失败"));
    }else if(press && ShopCooldownOf(row)<=0){
        if(ShopCanBuyProduct(row)){
            shopPage=SHP_SHOP;shopRow=row;ShopActivate();drawers[row]=1;
            SaveGame();notify(g_saveState==1?Tr("Purchased","购买成功"):Tr("Save failed","存档失败"));
        }else notify(Tr("Check gold, capacity and stock","检查金币、背包和补货时间"));
    }
    return 1;
}
void CounterText(int row,char *line,int size){
    if(row==4){snprintf(line,size,"%s",shopRefreshUsed?Tr("Refresh used","已刷新"):Tr("F5  Refresh once","F5  刷新一次"));return;}
    int cd=(int)ceilf(ShopCooldownOf(row));
    snprintf(line,size,"%s   %d%s",ShopProductName(row),cd?cd:ShopPriceAt(row),cd?"s":"G");
}
int CounterLabel(char *line,int size){
    if(CounterRow()<0)return 0;
    const char *key=VkName(g_bindings[ACT_INTERACT]);
    if(receipt>0)snprintf(line,size,"%s",note);
    else if(focus==5){
        int n=sealAmount();
        if(n>1)snprintf(line,size,Tr("[%s] Hold %d%%   Seal %dG   Fee %dG   Net %dG","[%s] 长按 %d%%   存入 %dG   手续费 %dG   到账 %dG"),key,(int)(confirmTime*100/1.15f),n,fee(n),n-fee(n));
        else snprintf(line,size,"%s",airServices&AIR_BANKED?Tr("Deposit complete","已存入"):Tr("Deposit unavailable","无法存入"));
    }else if(focus==4){
        float gain=0;int cost=quote(&gain);
        if(cost)snprintf(line,size,Tr("<  >   [%s] Charge +%.0f%%   %dG","<  >   [%s] 充电 +%.0f%%   %dG"),key,gain*100/BatteryMax(),cost);
        else snprintf(line,size,"%s",airServices&AIR_CHARGED?Tr("Charger used","已充电"):Tr("Battery full","电量已满"));
    }else if(ShopCooldownOf(focus)>0){
        snprintf(line,size,Tr("%s   Restocking %.0fs","%s   补货中 %.0f秒"),ShopProductName(focus),ceilf(ShopCooldownOf(focus)));
    }else snprintf(line,size,"[%s]  %s   %dG",key,ShopProductName(focus),ShopPriceAt(focus));
    return 1;
}
