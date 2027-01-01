#include "plat.h"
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
    if(!SaveUsesPreviewProfile() || !d || !*d || !name || !*name ||
       (autoDir && !strcmp(autoDir,"1")))return P20_OFF;
    leaf=d;
    for(const char *p=d; *p; ++p)if(*p=='/' || *p=='\\')leaf=p+1;
    if(leaf==d || strncmp(leaf,"plan20-trial-",13) || strcmp(leaf+13,name)) return P20_OFF;
    for(int i=1;i<P20_FEATURE_COUNT;i++)if(!strcmp(name,names[i]))return i;
    return P20_OFF;
#endif
}
int Plan20TrialProfile(Plan20Feature feature){return feature>P20_OFF && (int)feature==SelectedTrial();}
static int activeMode,usedFloor;
static int quoteFloor,holdBlocked;
static float holdTime;
/* One transient clock for both the displayed confirmation and the transaction. */
enum { RESCUE_WINDOW_MS=2000 };
static unsigned quoteTick,noticeTick;
static int noticeFloor;
static Plan20RescueCard notice;
void Plan20CancelRescueQuote(void){
    quoteFloor=0;quoteTick=0;holdTime=0;
    if(notice.kind==P20_RESCUE_CONFIRM)notice.kind=P20_RESCUE_NONE;
}
static void ClearRescueUi(void){ Plan20CancelRescueQuote();notice.kind=P20_RESCUE_NONE; }
void Plan20PrototypeNewRun(void){
    activeMode=(dailyMode || trainingMode || campaignMode || protocolRun.story)?0:SelectedTrial(); usedFloor=0; ClearRescueUi();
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
    if(in->rescueUsedFloor>INT_MAX/200)return 0;
    return in->mode==0 || in->mode==SelectedTrial();
}
void PrototypeRestore(const PrototypeWire *in){
    activeMode=usedFloor=0;pawnCd=0;ClearRescueUi();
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
static int RescueInputAvailable(void){
    return currentState==STATE_PLAYING && !dailyMode && !trainingMode && !ProtocolStoryActive() &&
        SkillRaiderPawnOwned() && runInProgress && currentLevel>0 && currentLevel<=INT_MAX/200 &&
        !lockActive && !calibActive && !exitChoiceOpen && !ProtocolCinematicActive() && !TacticalPanelOpen() &&
        !(isMapOpen && mapFullScreen) && !ControlActive();
}
int Plan20PawnHint(int *cost,int *gain,float *progress){
    if(!RescueInputAvailable() || Plan20PrototypeEnabled(P20_RESCUE) ||
       !isfinite(sanity) || sanity<=0 || sanity>=30 || usedFloor==currentLevel || pawnCd>0)return 0;
    if(cost)*cost=75;
    if(gain)*gain=(int)fminf(20,fmaxf(0,SanityMax()-sanity));
    if(progress)*progress=fminf(1.f,fmaxf(0.f,holdTime/.6f));
    return 1;
}
static void ShowRescueNotice(Plan20RescueNotice kind,unsigned now,int cost,int gain){
    notice=(Plan20RescueCard){kind,cost,gain,0};noticeFloor=currentLevel;noticeTick=now;uiDirty=1;
}
int Plan20GetRescueCard(unsigned now,Plan20RescueCard *out){
    if(!out)return 0;
    *out=(Plan20RescueCard){0};
    unsigned elapsed=now-noticeTick;
    if(notice.kind==P20_RESCUE_NONE || elapsed>RESCUE_WINDOW_MS ||
       noticeFloor!=currentLevel || !RescueInputAvailable())return 0;
    *out=notice;out->remainingMs=RESCUE_WINDOW_MS-elapsed;return 1;
}
int Plan20RescuePress(unsigned now,int repeated){
    int trial=Plan20PrototypeEnabled(P20_RESCUE), cost, gain;
    if(!RescueInputAvailable()){ClearRescueUi();return 0;}
    if(repeated)return 1;
    cost=trial?100:75;gain=trial?15:20;
    if(!isfinite(sanity) || sanity<=0 || sanity>=30 ||
       (usedFloor==currentLevel || pawnCd>0) || !WalletCanPayRun(cost)){
        Plan20CancelRescueQuote();
        Plan20RescueNotice reason=usedFloor==currentLevel ? P20_RESCUE_FLOOR_USED :
            !trial && pawnCd>0 ? P20_RESCUE_COOLDOWN :
            !isfinite(sanity) || sanity<=0 || sanity>=30 ? P20_RESCUE_LOW_SANITY : P20_RESCUE_NEED_GOLD;
        ShowRescueNotice(reason,now,cost,gain);
        return 1;
    }
    if(quoteFloor!=currentLevel || (unsigned)(now-quoteTick)>RESCUE_WINDOW_MS){
        quoteFloor=currentLevel;quoteTick=now;
        ShowRescueNotice(P20_RESCUE_CONFIRM,now,cost,gain);return 1;
    }
    Plan20CancelRescueQuote();
    if(!WalletSpendRun(cost))return 1;
    usedFloor=currentLevel;
    sanity=fminf(SanityMax(),sanity+(float)gain);
    ShowRescueNotice(P20_RESCUE_USED,now,cost,gain);
    SaveGame();return 1;
}

#include "station7.h"
float Plan20PawnInterruptHit(float loss){
    loss=StationCatch7(loss);
    if(loss>0){Plan20CancelRescueQuote();holdBlocked=1;}return loss;
}
void Plan20PawnFence(void){holdTime=0;holdBlocked=1;Plan20CancelRescueQuote();}
void Plan20PawnHold(int down,float dt){
    if(!down){holdTime=0;holdBlocked=0;return;}
    if(holdBlocked)return;
    if(!RescueInputAvailable()||Plan20PrototypeEnabled(P20_RESCUE)||!isfinite(dt)||dt<0){
        holdTime=0;holdBlocked=1;return;
    }
    holdTime+=dt;
    if(holdTime+.00001f<.6f)return;
    holdTime=0;holdBlocked=1;
    unsigned now=PlatTicksMs();quoteFloor=currentLevel;quoteTick=now;
    Plan20RescuePress(now,0);
}
