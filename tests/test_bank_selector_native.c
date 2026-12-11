/* Exercise the outside risk selector through real menu input and floor entry.
 * Synthetic local slot only; never run against a player's profile. */
#include "game.h"
#include "loop_api.h"
#include "loop_private.h"
#include "present_api.h"
#include "ui_menu.h"
#include "ui_archive.h"
#include "state.h"
#include "threat_tier.h"
#include "economy.h"
#include "protocol.h"
#include "render.h"
#include "save.h"
#include <stdio.h>
#include <stdlib.h>

static int checks,failures;
#define C(expr) do { ++checks; if(!(expr)){++failures;fprintf(stderr,"FAIL %d: %s\n",__LINE__,#expr);} } while(0)
static void enter_bank(void){
    currentState=STATE_MAIN_MENU;
    menuSelection=hasSave?6:5;
    C(MainMenuResolve()==MENU_BANK);
    CanityKeyDown(VK_RETURN,0); CanityKeyUp(VK_RETURN);
    C(currentState==STATE_BANK);
}
static void click(int x,int y){CanityMouseClick(x,y);CanityMouseRelease();}
static void back(void){
    RECT r;BankBackRect(&r);
    click((r.left+r.right)/2,(r.top+r.bottom)/2);
    C(currentState==STATE_MAIN_MENU);
}
static void draft(int plan){
    RECT r;BankSliderRect(1,&r);
    click(r.left+(r.right-r.left)*plan/3,(r.top+r.bottom)/2);
    C(bankRiskPlan==plan);
}
static void saved_is(int expected){
    int carry,risk;LoopBankSavedPreferences(&carry,&risk);
    C(carry==0 && risk==expected);
}
int main(void){
    if(!getenv("CANITY_DATA_DIR"))return 2;
    winW=800;winH=600;InitPixels();
    ResetRunModeFlags();
    protocolProfile.briefSeen=1;
    hasSave=0;bankGold=1000;bankCarryPct=0;bankRiskPlan=0;
    ThreatTierRestore(3,1,4);
    enter_bank();draft(3);saved_is(0);
    C(PreviewThreatTier()==3 && CurrentRunThreatTier()==1);
    back();C(bankRiskPlan==0 && PreviewThreatTier()==0);
    enter_bank();draft(3);
    /* Visible Save occupies the right-hand mirror of the existing Back.
       Keeping this anchor constant also proves 2.5.2 lacks the click path. */
    RECT b;BankBackRect(&b);
    int sx=winW-(b.left+b.right)/2,sy=(b.top+b.bottom)/2;
    click(sx,sy);saved_is(3);
    C(currentState==STATE_MAIN_MENU && g_saveState==1 && CurrentRunThreatTier()==1);
    enter_bank();C(bankRiskPlan==3 && PreviewThreatTier()==3);back();
    enter_bank();draft(3);
    CanityKeyDown(VK_RETURN,0);CanityKeyUp(VK_RETURN);saved_is(3);back();
    enter_bank();draft(0);
    CanityPointerDown(sx,sy);CanityPointerUp(sx,sy);saved_is(0);
    C(currentState==STATE_MAIN_MENU && bankRiskPlan==0 && PreviewThreatTier()==0);
    enter_bank();draft(2);CanityKeyDown(VK_ESCAPE,0);CanityKeyUp(VK_ESCAPE);
    C(currentState==STATE_MAIN_MENU && bankRiskPlan==0 && PreviewThreatTier()==0);
    enter_bank();draft(3);
    CanityKeyDown(VK_RETURN,0);CanityKeyUp(VK_RETURN);saved_is(3);back();
    currentState=STATE_BESTIARY;UiArchiveOpen();
    C(UiArchiveTierKey('1') && bankRiskPlan==3 && CurrentRunThreatTier()==1);
    currentState=STATE_MAIN_MENU;menuSelection=hasSave?2:1;
    C(MainMenuResolve()==MENU_CLASSIC);
    CanityKeyDown(VK_RETURN,0);CanityKeyUp(VK_RETURN);
    C(currentState==STATE_PLAYING && currentLevel==1 && !dailyMode);
    C(CurrentRunThreatTier()==3 && ThreatTierCommittedPlan()>=13 && contractKind==3);
    printf("Outside risk selector: %d/%d passed\n",checks-failures,checks);
    return failures?1:0;
}
