/* Exercise the outside risk selector through real menu input and floor entry.
 * Synthetic local slot only; never run against a player's profile. */
#include "game.h"
#include "loop_api.h"
#include "loop_private.h"
#include "present_api.h"
#include "ui_menu.h"
#include "ui.h"
#include "wallet.h"
#include "ui_archive.h"
#include "ui_theme.h"
#include "state.h"
#include "threat_tier.h"
#include "economy.h"
#include "protocol.h"
#include "difficulty.h"
#include "render.h"
#include "save.h"
#include <stdio.h>
#include <stdlib.h>

static int checks,failures;
#define C(expr) do { ++checks; if(!(expr)){++failures;fprintf(stderr,"FAIL %d: %s\n",__LINE__,#expr);} } while(0)
static void key(int vk){CanityKeyDown(vk,0);CanityKeyUp(vk);}
static void tap(RECT r,int pointer){
    int x=(r.left+r.right)/2,y=(r.top+r.bottom)/2;
    if(pointer){CanityPointerDown(x,y);CanityPointerUp(x,y);}else{
        WindowProc(NULL,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y));
        WindowProc(NULL,WM_LBUTTONUP,0,MAKELPARAM(x,y));
    }
}
static void enter(MainMenuAction action){
    currentState=STATE_MAIN_MENU;MainMenuRefocus(action);C(MainMenuResolve()==action);key(VK_RETURN);
    int pct,risk;LoopBankSavedPreferences(&pct,&risk);
    C(currentState==STATE_BANK && bankCarryPct==0 && bankRiskPlan==risk);
}
int main(void){
    if(!getenv("CANITY_DATA_DIR"))return 2;
    winW=800;winH=600;InitPixels();ResetRunModeFlags();protocolProfile.briefSeen=1;
    RECT save,back,reuse,chip,slide;BankSaveRect(&save);BankBackRect(&back);BankReuseRect(&reuse);
    for(int backend=0;backend<2;backend++){
        ResetRunModeFlags();DeleteSave();currentState=STATE_MAIN_MENU;hasSave=0;
        bankGold=bankHistMax=50000;LoopBankRestoreReference(10,2);ThreatTierRestore(3,1,4);
        enter(MENU_BANK);tap(reuse,backend);C(bankCarryPct==10 && bankRiskPlan==2);
        BankSliderRect(0,&slide);CanityMouseClick(slide.right-1,(slide.top+slide.bottom)/2);CanityMouseRelease();
        C(bankCarryPct==BANK_CARRY_STEPS-1);
        for(int tier=0;tier<4;tier++){
            BankTierRect(tier,&chip);int y=(chip.top+chip.bottom)/2;
            C(BankTierAt(chip.left,y)==tier && BankTierAt(chip.right,y)==-1);
            tap(chip,backend);C(bankRiskPlan==tier && BankSelectedControl()==1);
            UiLayoutBegin();UiDrawMenuPages();
            for(int k=0;k<4;k++){RECT rc;BankTierRect(k,&rc);
                int x=(rc.right-8)*renderW/winW,py=((rc.top+rc.bottom)/2)*renderH/winH;
                C((pixels[py*renderW+x]&0xffffffu)==(k==tier?UI_BG_SEL:UI_BG_ROW));}
            C(CurrentRunThreatTier()==1); /* Draft and chip paint cannot alter an existing active tier. */
        }
        tap(back,backend);int carry,risk;LoopBankSavedPreferences(&carry,&risk);C(carry==10 && risk==3 && bankRiskPlan==3 && bankCarryPct==0);
        C(currentState==STATE_MAIN_MENU);
        enter(MENU_CLASSIC);tap(reuse,backend);BankTierRect(3,&chip);tap(chip,backend);
        tap(save,backend);C(LoopBankWarn() && !LoopBankWarnChoice() && bankGold==50000);
        key(VK_RETURN);C(!LoopBankWarn() && currentState==STATE_BANK);
        tap(save,backend);tap(save,backend);C(currentState==STATE_PLAYING && g_saveState==1);
        C(CurrentRunThreatTier()==3 && contractKind==3 && carryAtRunStart==25000 && bankGold==25000);
        ResetRunModeFlags();currentState=STATE_MAIN_MENU;hasSave=LoadSettings();C(hasSave);enter(MENU_BANK);tap(back,backend);
        MainMenuRefocus(MENU_CONTINUE);C(MainMenuResolve()==MENU_CONTINUE);key(VK_RETURN);
        C(currentState==STATE_PLAYING && CurrentRunThreatTier()==3 && contractKind==3 && bankGold==25000);
        currentState=STATE_BESTIARY;UiArchiveOpen();C(UiArchiveTierKey('1') && CurrentRunThreatTier()==3);
    }
    /* Classic launch: draft selection remains local until an authorized start.
     * Isolated profile contains Mason only as an additional unlocked role. */
    for(int backend=0;backend<2;backend++){
        ResetRunModeFlags();DeleteSave();hasSave=0;runInProgress=0;
        bankGold=bankHistMax=50000;protocolProfile.unlocked=3u;
        C(ProtocolSelectRole(0));difficulty=DIFF_NORMAL;
        enter(MENU_CLASSIC);C(BankLaunchChoices()&&BankDraftRole()==0&&BankDraftDifficulty()==DIFF_NORMAL);
        RECT role,diff;BankLaunchChoiceRect(2,&role);BankLaunchChoiceRect(3,&diff);
        int cy=(role.top+role.bottom)/2;
        C(BankLaunchChoiceAt(role.left,cy)==2&&BankLaunchChoiceAt(role.right,cy)==-1);
        C(BankLaunchChoiceAt(diff.left,cy)==3&&BankLaunchChoiceAt(diff.right,cy)==-1);
        C(BankSliderAt((role.left+role.right)/2,cy)==-1);
        key(VK_TAB);key(VK_TAB);C(BankSelectedControl()==2);
        key(VK_RIGHT);C(BankDraftRole()==1);
        key(VK_RIGHT);C(BankDraftRole()==0); /* locked roles skipped */
        role.left=(role.left+role.right)/2+1;
        diff.left=(diff.left+diff.right)/2+1;
        tap(role,backend);tap(diff,backend);
        C(BankDraftRole()==1&&BankDraftDifficulty()==DIFF_HARD);
        C(protocolProfile.selected==0&&difficulty==DIFF_NORMAL&&WalletBank()==50000);
        tap(back,backend);
        C(currentState==STATE_MAIN_MENU&&protocolProfile.selected==0&&difficulty==DIFF_NORMAL&&WalletBank()==50000);
        enter(MENU_CLASSIC);C(BankDraftRole()==0&&BankDraftDifficulty()==DIFF_NORMAL);
        tap(role,backend);tap(diff,backend);
        C(BankDraftRole()==1&&BankDraftDifficulty()==DIFF_HARD&&bankCarryPct==0);
        tap(save,backend);
        C(currentState==STATE_PLAYING&&protocolRun.role==1&&protocolProfile.selected==1&&difficulty==DIFF_HARD);
        C(carryAtRunStart==0&&WalletBank()==50000&&g_saveState==1);
        /* With an existing run, cancellation must still preserve its role,
         * difficulty, funds and save. */
        enter(MENU_CLASSIC);key(VK_TAB);key(VK_TAB);key(VK_RIGHT);
        key(VK_TAB);key(VK_LEFT);
        C(BankDraftRole()==0&&BankDraftDifficulty()==DIFF_NORMAL);
        tap(save,backend);C(LoopRunReplacementPending());
        C(protocolProfile.selected==1&&difficulty==DIFF_HARD&&WalletBank()==50000);
        key(VK_ESCAPE);C(!LoopRunReplacementPending()&&protocolProfile.selected==1&&difficulty==DIFF_HARD&&WalletBank()==50000);
    }
    printf("Outside risk selector: %d/%d passed\n",checks-failures,checks);return failures?1:0;
}
