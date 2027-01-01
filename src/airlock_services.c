#include "common.h"
#include "airlock.h"
#include "station_geometry_p6.h"
#include "state.h"
#include "plat.h"
#include "world_api.h"
#include "player_api.h"
#include "present_api.h"
#include "shop.h"
#include "station7.h"
#include "tactical_tools.h"
#include "wallet.h"
#include "bench.h"
#include "save.h"
#include "audio.h"
#include "lang.h"

unsigned airServices;
static float drawers[4],confirmTime,receipt;
static int focus=-1,chargeChoice,prior,armed;
static const char *note;
static int chargeFocus,releaseFence;
int AirP6ChargeFocused(void){return AirP6External() && (chargeFocus||releaseFence);}
static int dirDown(void){
    return ActionIsDown(ACT_MOVE_LEFT)||ActionIsDown(ACT_MOVE_RIGHT)||
      ActionIsDown(ACT_MENU_LEFT)||ActionIsDown(ACT_MENU_RIGHT);
}

void CounterReset(void){
    ShopStationCancel();
    memset(drawers,0,sizeof drawers);
    releaseFence=chargeFocus;chargeFocus=0;focus=-1;chargeChoice=2;confirmTime=receipt=0;prior=7;armed=0;
}
void CounterReady(void){
    CounterReset();
    ShopOpen(currentLevel);
    shopPage=SHP_SHOP;
}
int CounterRow(void){return (air.phase==AIR_READY || AirOpenMarket())?focus:-1;}
/* A partial treatment and a full refill share AIR_CHARGED. Never quote
 * the expensive service when the cheaper one gives exactly the same result. */
static float therapy7(void){
    return fminf(fmaxf(0,SanityMax()-sanity),35.f*BenchHealMul());
}
static int fullOnly7(void){return therapy7()<=.01f;}
static int canChoose7(void){
    return !fullOnly7() && (battery<BatteryMax()-.01f || sanity+therapy7()<SanityMax()-.01f);
}
static int fullSelected7(void){return fullOnly7() || (canChoose7() && chargeChoice==2);}
int CounterStepCharge(int step){
    if(CounterRow()!=4 || AirOpenMarket() || !step || (AirP6External()&&!chargeFocus))return 0;
    if(AirP6External()){
        if(canChoose7())chargeChoice=chargeChoice==2?0:2;
        uiDirty=1;return 1;
    }
    chargeChoice=(chargeChoice+(step<0?2:1))%3;uiDirty=1;return 1;
}
int CounterMenu(void){return CounterRow()>=0 && (focus<4 || focus==6);}
float CounterDrawer(int i){return sinf(drawers[i]*3.141593f);}
int CounterItem(int i){
    if((unsigned)i>=SHOP_OFFERS)return -1;
    static const int ids[]={1,0,2,3,4,5,14,15,6};
    if(air.phase!=AIR_READY && !AirOpenMarket())return -1;
    int k=shopOffer[i];
    return k>=TOOL_SHOP_FIRST?7+k-TOOL_SHOP_FIRST:k>=0 && k<9?ids[k]:-1;
}
/* Only the four goods share the south counter. The two services retain
 * their old transaction IDs, but live on the opposite wall. */
float CounterSlotX(int row){
    if(AirP6External()){
        if(row==4||row==5)return StationFaceAt(row-1).x;
        if((unsigned)row<4)return StationTrayX(row);
    }
    return row==4?1.57f:row==5?5.43f:4.625f-.75f*row;
}
int CounterSlotAt(float x){
    if(AirP6External())return StationTrayHit(x);
    if(!isfinite(x) || x<1.2f || x>5.8f)return -1;
    if(x<2)return 4;
    if(x>=5)return 5;
    for(int i=0;i<4;i++)if(x>=CounterSlotX(i)-.375f)return i;
    return -1;
}
static int target(void){
    if(AirP6External()){
        int id=AirStationFace();
        if(id==ST_VAULT)return id+1;
    }
    if(dirY<.28f || air.y<1.85f)return -1;
    float x=air.x+(ST_S_FACE-air.y)*dirX/dirY;
    if(ShopStationActive() && fabsf(x-ST_RETURN_X)<=ST_RETURN_HALF)return 7;
    if(ShopStationActive() && fabsf(x-3.5f)<.172f)return 6;
    return CounterSlotAt(x);
}
static void notify(const char *s){note=s;receipt=1.45f;}
static int quote(float *gain){
    if(AirP6External()){*gain=0;return 0;}
    float max=(float)BatteryMax(),missing=max-battery;
    if(airServices&AIR_CHARGED)return 0;
    if(AirP6External()){
        if(!isfinite(missing) || !isfinite(sanity) || (missing<=.01f && fullOnly7()))return 0;
        if(!fullSelected7()){*gain=0;return 35;}
        *gain=fmaxf(0,missing);return 100;
    }
    if(missing<=0)return 0;
    float portion=chargeChoice==0?.2f:chargeChoice==1?.5f:1;
    *gain=fminf(missing,portion*max);
    if(*gain>=missing)return (int)ceilf(100*missing/max);
    return chargeChoice==0?25:55;
}
#include "loop_api.h"
static int sealAmount(void){
    if(trainingMode)return 0;
    const char *setting=getenv("CANITY_SEAL");
    if((setting && !strcmp(setting,"0")) || (airServices&AIR_BANKED))return 0;
    return WalletRun()/5;
}
static int fee(int n){return (n*3LL+19)/20;}
float CounterBankProgress(void){
    if(air.phase!=AIR_READY)return 0;
    if(airServices&AIR_BANKED)return 1;
    return focus==5 && armed?fminf(1,confirmTime/1.15f):0;
}
int CounterBankNet(void){int n=sealAmount();return n-fee(n);}
int CounterRestoreCost(void){float gain=0;return quote(&gain);}
int CounterMedicalOptions(char *line,int size){
    if(!ShopStationActive() || CounterRow()!=4 || !canChoose7() ||
       (airServices&AIR_CHARGED) || !line || size<=0)return 0;
    const char *small=fullSelected7()?"":"> ";
    const char *both=fullSelected7()?"> ":"";
    snprintf(line,size,Tr("%s35 G  SAN +%.1f     /     %s100 G  SAN +%.1f  BAT +%.1f",
        "%s35 G  理智 +%.1f     /     %s100 G  理智 +%.1f  电量 +%.1f"),
        small,therapy7(),both,fmaxf(0,SanityMax()-sanity),fmaxf(0,BatteryMax()-battery));
    return 1;
}
static void commitService(int bank){
    if(!PlatFocused() || air.phase!=AIR_READY || BankSettlementStaging())return;
    float delta=0,old=battery,oldSanity=sanity;
    int cost=bank?sealAmount():quote(&delta),net=cost-fee(cost);
    if(cost<=0 || (bank && (net<=0 || WalletBank()>INT_MAX-net)))return;
    WalletRunSnapshot snapshot=WalletCaptureRun();
    WalletBankCredit credit={0};
    unsigned bit=bank?AIR_BANKED:AIR_CHARGED;
    if(!WalletSpendRun(cost)){notify(Tr("Not enough gold","金币不够"));return;}
    if(bank)credit=WalletGrantBankCredit(net);
    else if(AirP6External()){
        if(cost==35)sanity=fminf(SanityMax(),sanity+therapy7());
        else {battery=BatteryMax();sanity=SanityMax();}
    }
    else battery=fminf(BatteryMax(),battery+delta);
    airServices|=bit;
    int ok=!bank || credit.added==net;
    if(ok)SaveGame();
    if(!ok || g_saveState!=1){
        airServices&=~bit;
        if(bank)WalletRollbackBankCredit(credit);
        WalletRestoreRun(snapshot);battery=old;sanity=oldSanity;
        notify(Tr("Not saved - cancelled","存档失败，已取消"));return;
    }
    PlaySfx(bank?SFX_PICKUP:SFX_POWER,.44f);
    notify(bank?Tr("Gold secured","金币已存入"):Tr("Restored","恢复完成"));
}
int CounterTick(float dt,int press,int use){
    if(AirP6External() && !PlatFocused()){CounterReset();return 0;}
    if(air.phase==AIR_READY)ShopTickCooldown(dt);
    receipt=fmaxf(0,receipt-dt);
    for(int i=0;i<4;i++)drawers[i]=fmaxf(0,drawers[i]-dt*1.5f);
    int row=target();
    if(AirOpenMarket() && row>=4)row=-1;
    if(releaseFence && !dirDown()&&!use)releaseFence=0;
    if(AirP6External() && chargeFocus && (row!=4 || !PlatFocused() || ActionIsDown(ACT_MENU_CANCEL) || ActionIsDown(ACT_PAUSE))){
        chargeFocus=0;releaseFence=1;armed=0;confirmTime=0;return 1;
    }
    int down=((keys[VK_LEFT] || (row==4 && keys['A']))?1:0)|((keys[VK_RIGHT] || (row==4 && keys['D']))?2:0)|(keys[VK_F5]?4:0);
    if(AirP6External())down=(ActionIsDown(ACT_MENU_LEFT)||ActionIsDown(ACT_MOVE_LEFT)?1:0)|
      (ActionIsDown(ACT_MENU_RIGHT)||ActionIsDown(ACT_MOVE_RIGHT)?2:0)|(keys[VK_F5]?4:0);
    int taps=down&~prior;prior=down;
    if(row!=focus){
        ShopStationCancel();receipt=0;focus=row;armed=0;confirmTime=0;
        if(AirP6External())chargeChoice=0;
    }
    if(!use){armed=0;confirmTime=0;}
    if(row<0)return 0;
    if(AirP6External() && CounterMenu() && ((taps&4)||keyPressed[VK_F5]) && !AirOpenMarket()){
        keyPressed[VK_F5]=0;ShopRefresh();notify(pickupMsg);return 1;
    }
    if(row==6 || row==7){
        if(press){AirRequestShop();if(row==7 && ShopStationDetail())StationFocus7(2);}
        return 1;
    }
    if(row==5){
        if(press){receipt=0;armed=CounterBankNet()>0;}
        if(armed && use && CounterBankNet()>0){
            confirmTime+=dt;
            if(confirmTime>=1.15f){commitService(1);armed=0;confirmTime=0;}
        }
    }else if(row==4){
        if(taps&3)CounterStepCharge(taps&1?-1:1);
        if(press){
            receipt=0;
            if(!AirP6External())commitService(0);
            else if(!chargeFocus){float gain=0;if(quote(&gain)>0){chargeFocus=1;prior=down;}}
            else {commitService(0);chargeFocus=0;releaseFence=1;}
        }
    }else if(AirP6External()){
        if(press){
            int success=ShopStationBuy(row);
            if(success)drawers[row]=1;
            if(!ShopStationPending(row))notify(pickupMsg);
            else receipt=0;
        }
    }else if(!AirOpenMarket() && (taps&4) && !shopRefreshUsed && ShopRefreshCooldown()<=0){
        ShopRefresh();SaveGame();
        notify(g_saveState==1?Tr("Stock refreshed","补给已刷新"):Tr("Save failed","存档失败"));
    }else if(press && ShopCooldownOf(row)<=0){
        if(ShopCanBuyProduct(row)){
            shopPage=SHP_SHOP;shopRow=row;ShopActivate();drawers[row]=1;
            SaveGame();notify(g_saveState==1?Tr("Purchased","购买成功"):Tr("Save failed","存档失败"));
        }else notify(AirP6External()?ShopP6Availability(row):Tr("Check gold, capacity and stock","检查金币、背包和补货时间"));
    }
    return 1;
}
void CounterText(int row,char *line,int size){
    if(row==4 && AirOpenMarket()){
        snprintf(line,size,"%s",Tr("West open / Stay alert","西门开放 / 警戒追兵"));return;
    }
    if(row==4){snprintf(line,size,"%s",shopRefreshUsed?Tr("Refresh used","已刷新"):Tr("F5  Refresh once","F5  刷新一次"));return;}
    int cd=(int)ceilf(ShopCooldownOf(row));
    snprintf(line,size,"%s   %d%s",ShopProductName(row),cd?cd:ShopPriceAt(row),cd?"s":"G");
}
int CounterLabel(char *line,int size){
    if(CounterRow()<0)return 0;
    const char *key=VkName(g_bindings[ACT_INTERACT]);
    if(receipt>0)snprintf(line,size,"%s",note);
    else if(focus==7)snprintf(line,size,Tr("[%s] Return chute","[%s] 回收滑槽"),key);
    else if(focus==6)snprintf(line,size,Tr("[%s] Browse all four trays","[%s] 查看四格货盘"),key);
    else if(focus==5){
        int n=sealAmount();
        if(n>1 && n>fee(n)){
            if(AirP6External())snprintf(line,size,Tr("Hold [%s] 1.15s   Deposit %dG   Fee %dG",
                "长按 [%s] 1.15秒   存入 %dG   手续费 %dG"),key,n,fee(n));
            else snprintf(line,size,Tr("[%s] Hold %d%%   Net %dG","[%s] 长按 %d%%   到账 %dG"),key,(int)(confirmTime*100/1.15f),n-fee(n));
        }
        else snprintf(line,size,"%s",airServices&AIR_BANKED?Tr("Deposit complete","已存入"):Tr("Deposit unavailable","无法存入"));
    }else if(focus==4){
        float gain=0;int cost=quote(&gain);
        if(AirP6External()){
            if(!cost)snprintf(line,size,"%s",airServices&AIR_CHARGED?Tr("Recovery used","本层已恢复"):Tr("Sanity and battery full","理智和电量已满"));
            else if(canChoose7()){
                if(chargeFocus)snprintf(line,size,Tr("A/D or wheel   [%s] Pay %d G   Esc cancel",
                    "左右键或滚轮切换   [%s] 支付 %d G   Esc 取消"),key,cost);
                else snprintf(line,size,Tr("[%s] Choose treatment   /   One paid visit",
                    "[%s] 选择治疗   /   本站限付费一次"),key);
            }else{
                float mind=cost==35?therapy7():fmaxf(0,SanityMax()-sanity);
                const char *mode=chargeFocus?Tr("Confirm","确认"):Tr("Review","查看");
                snprintf(line,size,Tr("[%s] %s %dG   SAN +%.1f   BAT +%.1f",
                   "[%s] %s %dG   理智 +%.1f   电量 +%.1f"),key,mode,cost,mind,gain);
            }
        }
        else if(cost)snprintf(line,size,Tr("<  >   [%s] Charge +%.0f%%   %dG","<  >   [%s] 充电 +%.0f%%   %dG"),key,gain*100/BatteryMax(),cost);
        else snprintf(line,size,"%s",airServices&AIR_CHARGED?Tr("Charger used","已充电"):Tr("Battery full","电量已满"));
    }else if(ShopStationPending(focus)){
        snprintf(line,size,Tr("[%s] Confirm %s  %dG  / Esc cancel","[%s] 确认购买 %s  %dG  / Esc 取消"),
            key,ShopProductName(focus),ShopPriceAt(focus));
    }else if(ShopCooldownOf(focus)>0){
        snprintf(line,size,Tr("%s   Restocking %.0fs","%s   补货中 %.0f秒"),ShopProductName(focus),ceilf(ShopCooldownOf(focus)));
    }else if(AirP6External()){
        int price=ShopPriceAt(focus);const char *reason=ShopP6Availability(focus);
        snprintf(line,size,"[%s] %s / %s / %dG (%dG)",key,ShopProductName(focus),reason,price,WalletRun());
    }else snprintf(line,size,"[%s]  %s   %dG",key,ShopProductName(focus),ShopPriceAt(focus));
    return 1;
}

#ifdef _WIN32
#include "network/net_room_image.h"
void RoomFields_airlock_services(RoomImageVisitor visit,void *ctx) {
#define FIELD(v) visit(ctx,&(v),sizeof(v))
    FIELD(airServices); FIELD(armed); FIELD(chargeChoice); FIELD(chargeFocus); FIELD(confirmTime); FIELD(drawers); FIELD(focus); FIELD(prior); FIELD(receipt); FIELD(releaseFence);
#undef FIELD
}
#endif
