/* Domain regression. Real candidate/Win32 storage under a per-test temporary directory. */
#include "../test_common.h"
#include "plat.h"
#include "protocol.h"
#include "player_api.h"
#include "world_api.h"

static void fresh_v46(const char *path,int rank,int bank,int active) {
    SaveBlob legacy={0};
    legacy.magic=SAVE_MAGIC;legacy.version=46;legacy.bankGoldSave=bank;legacy.bankHistMaxSave=bank;
    legacy.saveSlot=0;legacy.hasRun=active;legacy.skillRank[14]=rank;
    size_t oldSize=offsetof(SaveBlob,migratedFromV47);
    /* Recorded from GCC against the unmodified v2.5.0 tag on Windows. */
    CHECK(oldSize==18576 && offsetof(SaveBlob,hasRun)==76 && offsetof(SaveBlob,saveSlot)==11744,
          "published v46 Windows ABI remains fixed");
    CHECK(SaveBackendWrite(path,&legacy,oldSize)==0,"prepare a synthetic candidate-side copy");
}
static void probe_input(const char *a,const char *b){
    unsigned char x[65536],y[65536];long n=SaveBackendRead(a,x,sizeof x);
    CHECK(n==18576 && SaveBackendRead(b,y,sizeof y)==n && !memcmp(x,y,(size_t)n),"original v46 bytes unchanged");
}
void TestSuite_candidate_save(void) {
    char base[MAX_PATH],dir[MAX_PATH],path[MAX_PATH],stock[MAX_PATH],bak[MAX_PATH+16];
    const char *root=getenv("CANITY_DATA_DIR");CHECK(root && *root && strlen(root)+32<sizeof dir,"requires isolated validation root");
    snprintf(base,sizeof base,"%s",root);
    snprintf(dir,sizeof dir,"%s\\candidate-profile",base);PlatMakeDir(dir);
    _putenv_s("CANITY_DATA_DIR",dir);
    SavePathForSlot(0,0,path,sizeof path);snprintf(stock,sizeof stock,"%s\\canity0.sav",dir);
    snprintf(bak,sizeof bak,"%s.bak",path);
    CHECK(strcmp(path,stock) && strstr(path,"canity-p20-0.sav"),"native slot excludes stock basename");
    int expected[]={0,0,2600,6500};
    for(int rank=0;rank<4;rank++){
        fresh_v46(stock,rank,700,0);CHECK(fixture_copy(stock,path),"copy v46 hub to candidate");
        remove(bak);
        CHECK(!LoadSettings() && !g_saveError,"settled v46 imports without fabricating active run");
        CHECK(bankGold==700+expected[rank] && skillRank[14]==(rank>0),"raw old rank determines exact refund");
        CHECK(SaveTestBlob()->migratedFromV47==46 && SaveTestBlob()->fuseRefundV47==expected[rank],"refund receipt sealed beside profile");
        CHECK(!LoadSettings() && !g_saveError && bankGold==700+expected[rank],"second boot cannot mint another refund");
        SaveGame();CHECK(g_saveState==1 && !LoadSettings() && !g_saveError && bankGold==700+expected[rank],"autosave preserves refund exactly once");
        CHECK(SaveTestBlob()->migratedFromV47==46 && SaveTestBlob()->fuseRefundV47==expected[rank],"receipt survives profile resave");
    }
    /* A stale legacy backup with a future timestamp may not regress a migrated primary. */
    fresh_v46(bak,0,0,0);CHECK(PlatSetFileTime(bak,PlatFileTime(path)+3600)==0,"make imported legacy backup artificially newer");
    CHECK(!LoadSettings() && !g_saveError && bankGold==7200,"committed v47 is authoritative over legacy backup");
    remove(bak);
    for(int bad=0;bad<3;bad++){
        fresh_v46(stock,bad==1?99:3,bad==2?INT_MAX:700,bad==0);
        CHECK(fixture_copy(stock,path),"copy bad/in-flight v46 into candidate only");remove(bak);
        CHECK(!LoadSettings() && g_saveError==SAVE_ERR_CANDIDATE && !SaveHasPendingRun(),"unsupported in-flight, rank or refund overflow is fail-closed");
        SaveGame(); trainingMode=1;SaveGame();trainingMode=0;probe_input(stock,path);
    }
#ifndef CANITY_WEB
    fresh_v46(stock,2,1000,0);CHECK(fixture_copy(stock,path),"copy legacy for sharing fault");remove(bak);
    HANDLE locked=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    CHECK(locked!=INVALID_HANDLE_VALUE,"hold imported profile against rename");
    CHECK(!LoadSettings() && g_saveError && !SaveHasPendingRun(),"atomic rename fails without exposing converted state");
    CloseHandle(locked);probe_input(stock,path);
    CHECK(!LoadSettings() && !g_saveError && bankGold==3600 && skillRank[14]==1,"retry after rollback succeeds once");
#endif
    clear_meta();StartFreshTestRun();protocolRun.role=0;protocolRun.cooldown=0;hiddenIn=-1;sanity=95;ControlReset();
    ProtocolActivate();ProtocolTick(.25f);float left=ProtocolAbilityRemaining(),cool=protocolRun.cooldown;
    CHECK(left>0 && cool>0 && ProtocolSprintBonus()>0,"real role ability activated before save");
    int savedLevel=currentLevel;SaveGame();CHECK(g_saveState==1,"active role saves");
    ProtocolFloorReset();CHECK(ProtocolAbilityRemaining()==0,"runtime cleared to simulate reload");
    CHECK(LoadSettings(),"v47 run loads");ContinueRun();
    CHECK(currentLevel==savedLevel && ProtocolAbilityRemaining()==left && protocolRun.cooldown==cool && ProtocolSprintBonus()>0,
          "resume recovers both effect and cooldown, not just cooldown");
    ProtocolTick(.25f);CHECK(fabsf(ProtocolAbilityRemaining()-(left-.25f))<.001f,"restored effect resumes ticking");

    RoleRuntimeWire valid;RoleRuntimeCapture(&valid);
    CHECK(RoleRuntimeValid(&valid,valid.role,valid.floor,valid.roomSeed),"captured population is valid");
    valid.affected[0]=1;valid.affected[1]=1;
    CHECK(!RoleRuntimeValid(&valid,valid.role,valid.floor,valid.roomSeed),"duplicate stable actor identities rejected");
    valid.affected[1]=0;
    CHECK(!RoleRuntimeValid(&valid,valid.role,valid.floor+1,valid.roomSeed),"floor mismatch cannot rebind actor effect");
    valid.role=1;valid.timers[0]=2;valid.timers[6]=1;valid.slowUntil[0]=1.5f;
    valid.actors[0].active=1;valid.actors[0].x=posX;valid.actors[0].y=posY;
    protocolRun.role=1;RoleRuntimeApply(&valid);
    CHECK(ProtocolHunterMul(&monHunters[0],0)<1 && monHunters[0].x==posX,"bound slow resumes on original saved actor");
    ProtocolTick(.6f);CHECK(ProtocolHunterMul(&monHunters[0],0)==1,"spent actor does not reacquire expired slow");
    /* Simulate a cold main menu: the pending run has not populated live globals. */
    for(int mode=0; mode<2; mode++){
        ResetRunModeFlags(); currentState=STATE_MAIN_MENU;
        if(mode) StartDailyRun(); else StartFreshTestRun();
        if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
        int originalFloor=currentLevel;
        hudDetail=0; bricks=3; energy=63.0f; SaveGame();
        CHECK(g_saveState==1 && SaveTestBlob()->hasRun,"seed a legitimate pending run");
        ResetRunModeFlags();currentState=STATE_SETTINGS;runInProgress=0;
        bricks=0;energy=0;hudDetail=0;
        CHECK(LoadSettings(),"cold hub reads a resumable snapshot");
        int bankBefore=WalletBank(), index=-1;
        WalletAddBank(7);
        for(int j=0;j<SETTING_COUNT;j++)if(settings[j].value==&hudDetail)index=j;
        CHECK(index>=0,"HUD detail exists in the native options menu");
        ApplySetting(index,2);
        CHECK(g_saveState==1 && !g_saveError,"pending-mode settings save is accepted");
        hudDetail=0;
        CHECK(LoadSettings() && hudDetail==2 && WalletBank()==bankBefore+7,"cold reload keeps menu settings and bank edits");
        ContinueRun();
        CHECK(runInProgress && dailyMode==mode && currentLevel==originalFloor && bricks==3 &&
              fabsf(energy-63.0f)<.01f,"unloaded hub cannot replace run mode, inventory or energy");
    }
    _putenv_s("CANITY_DATA_DIR",base);SaveTestClearReadOnly();g_saveSlot=0;runInProgress=0;LoadSettings();
}
