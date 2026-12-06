#include "common.h"
#include "plan20_prototypes.h"
#include "balance_prototype_save.h"
#include "protocol.h"
#include "tactical_tools.h"
#include "control_effect.h"
#include "loop_api.h"
#include "player_api.h"
#include "world_api.h"
#include "present_api.h"
#include "entity.h"
#include "skills.h"
#include "calibration.h"
#include "lockbox.h"
#include "wallet.h"
#include "lang.h"
#include "save.h"

static const char *const names[P20_FEATURE_COUNT]={"","ghost","sealed","rescue",
    "slow120","slow30","slow15","slow8","warden","mimic","warden-control"};
/* The proposed data directory must be explicitly selected, not the production
 * default, and its leaf must identify the exact trial. Use one trial per run. */
static int SelectedTrial(void) {
#ifdef CANITY_WEB
    return P20_OFF;
#else
    const char *d=getenv("CANITY_DATA_DIR"),*name=getenv("CANITY_PLAN20_TRIAL");
    const char *autoDir=getenv("CANITY_DATA_DIR_AUTO"), *leaf;
    if(!d || !*d || !name || !*name || (autoDir && !strcmp(autoDir,"1")))return P20_OFF;
    leaf=d;
    for(const char *p=d; *p; ++p)if(*p=='/' || *p=='\\')leaf=p+1;
    if(leaf==d || strncmp(leaf,"plan20-trial-",13) || strcmp(leaf+13,name)) return P20_OFF;
    for(int i=1;i<P20_FEATURE_COUNT;i++)if(!strcmp(name,names[i]))return i;
    return P20_OFF;
#endif
}
int Plan20TrialProfile(Plan20Feature feature){return feature>P20_OFF && (int)feature==SelectedTrial();}
static int activeMode,usedFloor;
static int quoteFloor;
static unsigned quoteTick;
void Plan20CancelRescueQuote(void){ quoteFloor=0;quoteTick=0; }
void Plan20PrototypeNewRun(void){
    activeMode=(dailyMode || trainingMode || campaignMode || protocolRun.story)?0:SelectedTrial(); usedFloor=0; Plan20CancelRescueQuote();
}
int Plan20PrototypeEnabled(Plan20Feature feature){
    return feature>0 && (int)feature==activeMode && !dailyMode && !trainingMode &&
           !campaignMode && !protocolRun.story;
}
void PrototypeCapture(PrototypeWire *out){
    if(!out)return;
    out->mode=activeMode;out->rescueUsedFloor=usedFloor;out->rescueCooldown=fmaxf(0,pawnCd);
}
int PrototypeValidate(const PrototypeWire *in){
    if(!in || in->mode<0 || in->mode>=P20_FEATURE_COUNT || in->rescueUsedFloor<0)return 0;
    if(!isfinite(in->rescueCooldown) || in->rescueCooldown<0 || in->rescueCooldown>30)return 0;
    if(in->rescueUsedFloor && in->mode!=P20_RESCUE)return 0;
    return in->mode==0 || in->mode==SelectedTrial();
}
void PrototypeRestore(const PrototypeWire *in){
    activeMode=usedFloor=0;pawnCd=0;Plan20CancelRescueQuote();
    if(PrototypeValidate(in)){activeMode=in->mode;usedFloor=in->rescueUsedFloor;pawnCd=in->rescueCooldown;}
}
float Plan20ScavSlowTime(float baseline){
    if(Plan20PrototypeEnabled(P20_SCAV_30))return 30;
    if(Plan20PrototypeEnabled(P20_SCAV_15))return 15;
    if(Plan20PrototypeEnabled(P20_SCAV_8))return 8;
    return baseline;
}
int Plan20WardenGap(float remaining){
    return Plan20PrototypeEnabled(P20_WARDEN_GAP) && remaining>4 && remaining<=7;
}
static void TrialMessage(const char *en,const char *zh){
    pickupMsg=Tr(en,zh);pickupMsgTimer=2;uiDirty=1;
}
int Plan20RescuePress(unsigned now,int repeated){
    int trial=Plan20PrototypeEnabled(P20_RESCUE), cost, gain;
    static char message[240];
    if(currentState!=STATE_PLAYING || dailyMode || trainingMode || ProtocolPeacefulStory() ||
       !SkillRaiderPawnOwned() || !runInProgress || currentLevel<=0 || currentLevel>INT_MAX/200 ||
       lockActive || calibActive || exitChoiceOpen || ProtocolCinematicActive() || TacticalPanelOpen() ||
       (isMapOpen && mapFullScreen) || ControlActive()){
        Plan20CancelRescueQuote();return 0;
    }
    if(repeated)return 1;
    cost=trial?100:200*currentLevel;gain=trial?15:20;
    if(!isfinite(sanity) || sanity<=0 || sanity>=30 ||
       (trial?usedFloor==currentLevel:pawnCd>0) || !WalletCanPayRun(cost)){
        Plan20CancelRescueQuote();
        if(trial && usedFloor==currentLevel)TrialMessage("Rescue already used on this floor.","本层救急次数已用完。");
        else if(!trial && pawnCd>0)TrialMessage("Rescue is cooling down.","救急正在冷却。");
        else if(!isfinite(sanity) || sanity<=0 || sanity>=30)TrialMessage("Rescue requires sanity below 30.","理智低于30时才能使用救急。");
        else {snprintf(message,sizeof(message),Tr("Rescue requires %d CARRIED gold.","救急需要%d携带金币。"),cost);
              pickupMsg=message;pickupMsgTimer=2;uiDirty=1;}
        return 1;
    }
    if(quoteFloor!=currentLevel || (unsigned)(now-quoteTick)>2000u){
        quoteFloor=currentLevel;quoteTick=now;
        snprintf(message,sizeof(message),Tr("Spend %d CARRIED gold for up to %d sanity? Press F8 again within 2s.",
                       "花%d携带金币恢复最多%d理智？2秒内再按F8确认。"),cost,gain);
        pickupMsg=message;pickupMsgTimer=2;uiDirty=1;return 1;
    }
    Plan20CancelRescueQuote();
    if(!WalletSpendRun(cost))return 1;
    if(trial)usedFloor=currentLevel;else pawnCd=30;
    sanity=fminf(SanityMax(),sanity+(float)gain);
    TrialMessage("Rescue used. Your bank was not charged.","救急已使用，未扣除银行金币。");
    SaveGame();return 1;
}
