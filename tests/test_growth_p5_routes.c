/* UI-level acceptance independent of the skill logic harness: drive production
   menu/keyboard/mouse and verify the bank, ranks, reload and actual reward selection. */
#define main p5_inherited_fixture
#include "test_airlock257_native.c"
#undef main
#include "skills.h"
#include "achievements.h"
#include "lang.h"
#include "ui.h"
#include "ui_menu.h"
#include "relics.h"
#include "game.h"
static void paintTree(void){UiLayoutBegin();DrawSkillTree();}
static void buyTree(int language){
    currentState=STATE_MAIN_MENU;runInProgress=0;g_lang=language;
    InitAchievements();for(int i=0;i<ACH_COUNT;i++){g_achievements[i].unlocked=1;g_achievements[i].progress=kAchDefs[i].target;}SkillInitOnce();
    MainMenuRefocus(MENU_UPGRADES);CHECK(MainMenuResolve()==MENU_UPGRADES);
    CanityKeyDown(VK_RETURN,0);CanityKeyUp(VK_RETURN);CHECK(currentState==STATE_HUB);paintTree();
    int visited=0,total=0,spent=0,ranks=0;WalletAddBank(400000);
    for(int id=0;id<SKILL_COUNT;id++){
        if(!SkillIsPlayerFacing(id))continue;
        SkillCenterOn(id);RECT r=SkillNodeRect(id);CHECK(r.right>r.left && r.bottom>r.top);
        int mx=(r.right+r.left)/2,my=(r.bottom+r.top)/2;
        int hit=SkillNodeHitTest(mx,my);
        if(hit!=id)fprintf(stderr,"NODE CENTER AMBIGUOUS id=%d hit=%d %dx%d\n",id,hit,winW,winH);
        int clickable=hit==id;
        for(int x=r.left+1;!clickable && x<r.right;x+=3)for(int y=r.top+1;y<r.bottom;y+=3)if(SkillNodeHitTest(x,y)==id){clickable=1;break;}
        CHECK(clickable);visited++;
    }
    RECT retired=SkillNodeRect(SK_GHOST_FORM);CHECK(retired.left==retired.right && retired.top==retired.bottom);
    for(int pass=0;pass<12;pass++)for(int id=0;id<SKILL_COUNT;id++){
        if(!SkillCanBuy(id))continue;
        int old=skillRank[id],funds=WalletBank(),price=SkillCost(id)+1000*skillDefs[id].coreCost;
        SkillCenterOn(id);RECT r=SkillNodeRect(id);int x=(r.left+r.right)/2,y=(r.top+r.bottom)/2;
        CanityMouseMove(x,y);
        if(hubSelection!=id){
            for(int i=r.left+1;i<r.right && hubSelection!=id;i+=2)for(int j=r.top+1;j<r.bottom && hubSelection!=id;j+=2){if(SkillNodeHitTest(i,j)==id){CanityMouseMove(i,j);x=i;y=j;}}
        }
        CHECK(hubSelection==id);CanityMouseClick(x,y);
        CHECK(skillRank[id]==old+1 && g_saveState==1);
        if(WalletBank()!=funds-price)fprintf(stderr,"PURCHASE id=%d rank=%d before=%d after=%d price=%d\n",id,old,funds,WalletBank(),price);
        CHECK(WalletBank()==funds-price);spent+=price;ranks++;
    }
    for(int i=0;i<SKILL_COUNT;i++)if(SkillIsPlayerFacing(i)){total++;CHECK(skillRank[i]==skillDefs[i].maxRank);}
    CHECK(total==49 && visited==49 && spent==170750);
    memset(skillRank,0,sizeof skillRank);int pending=LoadSettings();CHECK(!pending || SaveHasPendingRun());CHECK(skillRank[SK_FUSE_LESS]==1&&skillRank[SK_PLAYDEAD]==1&&skillRank[SK_GHOST_FORM]==0);
    printf("HUB lang=%d %dx%d: all %d drawn nodes hit, %d purchases, bank debits=%d, reload valid\n",language,winW,winH,total,ranks,spent);
    CHECK(SkillResetAll()==spent);CanityKeyDown(VK_ESCAPE,0);CanityKeyUp(VK_ESCAPE);
}
static void pickCard(int language){
    fresh(START_NORMAL);quiet();g_lang=language;currentLevel=2;GenerateLevel();
    fusesHeld=0;breakerOpen=0;RunSkillsReset();currentState=STATE_PLAYING;
    for(int i=0;i<100;i++){
        OpenSkillPick();int found=0;for(int j=0;j<3;j++)found|=skillPickOptions[j]==IR_LUCKYFUSE;
        if(found)break;
        currentState=STATE_PLAYING; /* sample another uncharged draft before forcing one */
    }
    CHECK(currentState==STATE_SKILL_PICK);
    int j=0;while(j<3 && skillPickOptions[j]!=IR_LUCKYFUSE)j++;
    CHECK(j<3);
    RECT r=RowRect(GetMenuGeo(),j);int x=(r.left+r.right)/2,y=(r.top+r.bottom)/2;
    CHECK(SkillPickAt(x,y)==j);CanityMouseMove(x,y);CHECK(skillPickSel==j);CanityMouseClick(x,y);
    CHECK(currentState!=STATE_SKILL_PICK && RunSkillOwned(IR_LUCKYFUSE) && fusesHeld==1);
    printf("DRAFT lang=%d %dx%d: real 3-card draft / hover / click -> spare fuse\n",language,winW,winH);
}
int main(void){
    CHECK(getenv("CANITY_DATA_DIR"));LoadSettings();CanitySetRuleVersion(CANITY_RULES_256_RC1);
    Config256SetSeedOverride(1,257071u);winW=1280;winH=720;InitPixels();CHECK(pixels);
    buyTree(LANG_EN);pickCard(LANG_EN);
    winW=800;winH=600;InitPixels();CHECK(pixels);buyTree(LANG_ZH);pickCard(LANG_ZH);
    printf("P5 growth actual UI route checks=%d\n",n);return 0;
}
