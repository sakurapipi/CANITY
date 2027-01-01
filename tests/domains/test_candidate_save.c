/* Domain regression. Real candidate/Win32 storage under a per-test temporary directory. */
#include "../test_common.h"
#include "plat.h"
#include "protocol.h"
#include "player_api.h"
#include "world_api.h"
#include "economy.h"
#include "run_stats.h"
#include "config_256.h"
#include "vertical258.h"
#include "save_format.h"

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
static void test_saved_performance(const char *path, const char *bak) {
    static const int masks[]={7,1,2,4,3,0};
    /* Standard contract (1.10x) whole-run profit quotes on 1000 gold (1.35 * 1.25 * 1.15, cap 1.940625). */
    static const int profit256[]={1100,1581,1708,1856,1265,2135};
    for (unsigned i=0;i<sizeof masks/sizeof masks[0];i++) {
        ResetRunModeFlags();currentState=STATE_MAIN_MENU;
        clear_meta();bankRiskPlan=1;StartFreshTestRun();
        /* The last case additionally seeds the actual pre-vertical layout for
         * the historical v47 wire below. A current P6 atlas with its station
         * chunk erased is malformed, not a historical v47 fixture. */
        if(i+1==sizeof masks/sizeof masks[0]){
            VerticalRestore((StorySave258){0});GenerateLevel();
            CHECK(VerticalCapture(1,posX,posY).generation==0,"generate genuine pre-vertical legacy geometry");
        }
        CHECK(!tookDamage && !runSpotted && !runLightUse && !floorTookDamage && !floorSpotted,
              "a new run does not inherit the previous run's performance or floor flags");
        int mask=masks[i];
        carryAtRunStart=0;carryGold=1000;
        tookDamage=!!(mask&1);runSpotted=!!(mask&2);runLightUse=!!(mask&4);
        /* The 3 fixture models events on an earlier floor, not this floor. */
        floorTookDamage=tookDamage && mask!=3;floorSpotted=runSpotted && mask!=3;
        g_c256.floorLightUsed=runLightUse;
        int expectedProfit=profit256[i];
        int expectedStaged=Config256FloorStagedBonus(currentLevel,!floorTookDamage,!floorSpotted,!g_c256.floorLightUsed);
        int expected=expectedProfit+expectedStaged;
        CHECK(BankPreviewGain(1)==expected,"standard contract settlement quote (profit + unmultiplied floor staged bonus)");
        SaveGame();CHECK(g_saveState==1,"save current floor and run performance");
        ResetRunModeFlags();currentState=STATE_SETTINGS;
        tookDamage=runSpotted=runLightUse=floorTookDamage=floorSpotted=0;
        CHECK(LoadSettings(),"cold hub reads the pending extraction run");
        SaveGame();CHECK(g_saveState==1,"pending hub update never replaces performance bits");
        /* Distinguish explicit clean flags from uninitialized/stale process state. */
        tookDamage=runSpotted=runLightUse=floorTookDamage=floorSpotted=1;
        CHECK(LoadSettings(),"reopen the run after settings save");ContinueRun();
        CHECK(tookDamage==!!(mask&1) && runSpotted==!!(mask&2) && runLightUse==!!(mask&4) &&
              floorTookDamage==((mask&1)!=0 && mask!=3) && floorSpotted==((mask&2)!=0 && mask!=3) &&
              g_c256.floorLightUsed==!!(mask&4),
              "Continue restores this floor and whole-run evidence, not stale process globals");
        CHECK(BankPreviewGain(1)==expected,"reload cannot change the existing payout formula result");
        int original=WalletBank();
        WalletSettle(1,EconomyRewardedProfit(1,NULL));
        CHECK(WalletBank()-original==expectedProfit,"actual wallet profit credit equals the 2.56 profit quote");
    }

    SaveBlob blob=*SaveTestBlob(); unsigned char *bytes=NULL;
    /* The protocol only wrote 10 low bits before this snapshot extension; simulate an older v47 active run. */
    unsigned legacyBits = blob.protocolRunSave.used & ((1u<<10)-1u);
    unsigned markedBits=blob.protocolRunSave.used;
    /* Write the actual historical v47 prefix, not a v50 body relabeled v47. */
    SaveBlob historic=blob;historic.version=47;historic.protocolRunSave.used=legacyBits;
    SaveChunkDesc desc={SC_LEGACY29,1,(unsigned)offsetof(SaveBlob,v48)};
    const void *body[]={&historic};
    SaveEnvelope head;unsigned char legacyFile[sizeof head+SAVE_PAYLOAD_HEAD_SIZE+sizeof desc+offsetof(SaveBlob,v48)];
    int pay=SaveContainerPack(&desc,body,1,legacyFile+sizeof head,(int)(sizeof legacyFile-sizeof head),NULL);
    CHECK(pay>0,"serialize actual v47 prefix in legacy envelope");
    SaveEnvelopeSeal(&head,legacyFile+sizeof head,pay,1);memcpy(legacyFile,&head,sizeof head);
    SaveTestClearReadOnly();
    int n=(int)sizeof head+pay;
    CHECK(SaveValidateStatus(legacyFile,(size_t)n)==1 && SaveBackendWrite(path,legacyFile,(size_t)n)==0,
          "write synthetic pre-extension v47 active run");
    remove(bak);
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;
    tookDamage=runSpotted=runLightUse=floorTookDamage=floorSpotted=1;
    CHECK(LoadSettings(),"older v47 active save remains readable");ContinueRun();
    CHECK(!tookDamage && !runSpotted && !runLightUse && !floorTookDamage && !floorSpotted &&
          !CanityRules256Active() && BankPreviewGain(1)==2340,
          "older v47 has no history; preserve legacy 2.55 clean default (2340) instead of inventing flags");

    /* Use a valid envelope/body generated by the native writer, changing
       only the known flag combinations to exercise semantic validation. */
    blob.version=SAVE_VERSION;
    const unsigned malformed[]={legacyBits|(1u<<10),markedBits|(1u<<13),markedBits|(1u<<14)};
    for (unsigned i=0;i<sizeof malformed/sizeof malformed[0];i++) {
        SaveTestClearReadOnly();g_saveSlot=0;ResetRunModeFlags();currentState=STATE_MAIN_MENU;
        blob.protocolRunSave.used=malformed[i];bytes=NULL;n=SaveTestSerialize(&blob,&bytes);
        CHECK(n>0 && SaveBackendWrite(path,bytes,(size_t)n)==0,"write a checksummed contradictory flag fixture");
        free(bytes);remove(bak);
        CHECK(!LoadSettings() && !SaveHasPendingRun() && g_saveError==SAVE_ERR_CANDIDATE,
              "unmarked performance or floor evidence contradicting run evidence fails validation");
    }
    SaveTestClearReadOnly();g_saveSlot=0;ResetRunModeFlags();currentState=STATE_MAIN_MENU;
    blob.protocolRunSave.used=markedBits;bytes=NULL;n=SaveTestSerialize(&blob,&bytes);
    CHECK(n>0 && SaveBackendWrite(path,bytes,(size_t)n)==0,"restore valid synthetic run after validation checks");
    free(bytes);
}

#ifndef CANITY_WEB
static void test_slot_after_pause_exit(const char *base) {
    char dir[MAX_PATH],src[MAX_PATH],dst[MAX_PATH];
    CHECK(strlen(base)+20<sizeof dir,"slot-exit isolated path fits");
    snprintf(dir,sizeof dir,"%s\\slot-pause-exit",base);PlatMakeDir(dir);
    _putenv_s("CANITY_DATA_DIR",dir);
    SaveTestClearReadOnly();ResetRunModeFlags();currentState=STATE_MAIN_MENU;g_saveSlot=0;
    CHECK(!LoadSettings() && !g_saveError,"slot-exit starts with isolated empty profile");
    CHECK(SaveSelectSlot(1),"initialize second slot before source run");
    WalletAddBank(103);hudDetail=2;SaveGame();
    CHECK(g_saveState==1 && !SaveHasPendingRun(),"persist settled destination");
    SavePathForSlot(0,0,src,sizeof src);SavePathForSlot(0,1,dst,sizeof dst);
    CHECK(SaveSelectSlot(0),"return to empty source slot");
    clear_meta();StartFreshTestRun();WalletAddBank(71);
    sanity=83.5f;bricks=2;SaveGame();
    CHECK(g_saveState==1 && SaveHasPendingRun(),"establish ordinary archived Continue");
    unsigned char *bytes=malloc(4u*65536u);
    CHECK(bytes,"allocate native file readback buffers");
    unsigned char *oldSrc=bytes,*oldDst=bytes+65536,*newSrc=bytes+131072,*newDst=bytes+196608;
    long n=SaveBackendRead(src,oldSrc,65536),m=SaveBackendRead(dst,oldDst,65536);
    CHECK(n>0 && m>0,"read both legitimate native saves");

    PauseGame();menuSelection=1;ActivateMenuItem();
    CHECK(currentState==STATE_SETTINGS && !SaveSelectSlot(1) && g_saveSlot==0,
          "settings opened from a live pause cannot switch slots");
    sanity=72.5f;
    HANDLE blocked=CreateFileA(src,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    CHECK(blocked!=INVALID_HANDLE_VALUE,"temporarily hold source save against native replacement");
    PauseGame();menuSelection=2;ActivateMenuItem();
    CHECK(currentState==STATE_PAUSED && runInProgress && sanity==72.5f && bricks==2 &&
          g_saveState==2 && g_saveError && !SaveSelectSlot(1),
          "failed write keeps the paused run live and the slot locked");
    CloseHandle(blocked);
    CHECK(SaveBackendRead(src,newSrc,65536)==n && !memcmp(oldSrc,newSrc,(size_t)n) &&
          SaveBackendRead(dst,newDst,65536)==m && !memcmp(oldDst,newDst,(size_t)m),
          "neither primary save changes when the source write fails");

    menuSelection=2;ActivateMenuItem();
    CHECK(currentState==STATE_MAIN_MENU && !runInProgress && g_saveState==1 && SaveHasPendingRun(),
          "successful retry commits progress and drops the live run from the hub");
    long written=SaveBackendRead(src,oldSrc,65536);
    CHECK(written>0,"read committed source profile");
    CHECK(SaveSelectSlot(1) && g_saveSlot==1 && !SaveHasPendingRun() && WalletBank()==103 && hudDetail==2,
          "same-session hub switch immediately restores destination settings and profile");
    CHECK(SaveBackendRead(dst,newDst,65536)==m && !memcmp(oldDst,newDst,(size_t)m),
          "loading the destination never rewrites the destination save");
    CHECK(SaveSelectSlot(0) && g_saveSlot==0 && SaveHasPendingRun() && WalletBank()==71,
          "switch back to the original pending save");
    ContinueRun();
    CHECK(runInProgress && sanity==72.5f && bricks==2,
          "archived Continue resumes the saved progress including the successful retry");
    free(bytes);
    _putenv_s("CANITY_DATA_DIR",base);
    SaveTestClearReadOnly();ResetRunModeFlags();currentState=STATE_MAIN_MENU;g_saveSlot=0;LoadSettings();
}
#endif

#ifndef CANITY_WEB
static void test_backup_recovery_pair(const char *base) {
    char dir[MAX_PATH],path[MAX_PATH],other[MAX_PATH],bak[MAX_PATH+16];
    CHECK(strlen(base)+20<sizeof dir,"backup-pair isolated path fits");
    snprintf(dir,sizeof dir,"%s\\backup-pair",base);PlatMakeDir(dir);
    _putenv_s("CANITY_DATA_DIR",dir);
    SaveTestClearReadOnly();ResetRunModeFlags();currentState=STATE_MAIN_MENU;g_saveSlot=0;
    CHECK(!LoadSettings() && !g_saveError,"backup pair starts with an empty isolated profile");
    bankGold=0;bankHistMax=1;bankCarryPct=0;
    clear_meta();StartFreshTestRun();WalletAddBank(71);
    sanity=83.5f;bricks=2;hudDetail=0;SaveGame();
    WalletAddBank(17);sanity=72.25f;bricks=4;hudDetail=2;SaveGame();
    CHECK(g_saveState==1,"create genuine primary and older automatic backup");
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;
    SavePathForSlot(0,0,path,sizeof path);SavePathForSlot(0,1,other,sizeof other);
    snprintf(bak,sizeof bak,"%s.bak",path);
    unsigned char *oldBytes=malloc(65536);
    CHECK(oldBytes,"allocate temporary older-backup copy");
    long oldSize=SaveBackendRead(bak,oldBytes,65536);
    CHECK(oldSize>0,"read earlier legitimate automatic backup");
    CHECK(SaveSelectSlot(1),"create independent settled slot");
    WalletAddBank(103);SaveGame();CHECK(g_saveState==1,"save independent slot");
    CHECK(SaveBackendWrite(bak,oldBytes,(size_t)oldSize)==0,"restore the earlier backup copy after slot switch");
    free(oldBytes);
    const double t=PlatFileTime(path);
    CHECK(t>0 && PlatSetFileTime(other,t+60)==0 && PlatSetFileTime(bak,t+120)==0,
          "simulate copying an older backup with a fresh filesystem timestamp");
    CHECK(!LoadSettings() && !g_saveError && g_saveSlot==1 && WalletBank()==103,
          "re-dated backup cannot make cold launch select the wrong healthy slot");
    /* A failed restore/copy can create a more recent but unusable sidecar. */
    FILE *empty=fopen(bak,"wb");
    CHECK(empty && fclose(empty)==0 && PlatSetFileTime(bak,t+120)==0,
          "prepare an empty re-dated backup paired with a healthy primary");
    CHECK(!LoadSettings() && !g_saveError && g_saveSlot==1 && WalletBank()==103,
          "empty backup cannot make cold launch select the wrong healthy slot");
    const unsigned char badBackup[]={0x43,0x53,0x41};
    CHECK(SaveBackendWrite(bak,badBackup,sizeof badBackup)==0 && PlatSetFileTime(bak,t+120)==0,
          "prepare a truncated re-dated backup paired with a healthy primary");
    CHECK(!LoadSettings() && !g_saveError && g_saveSlot==1 && WalletBank()==103,
          "truncated backup cannot make cold launch select the wrong healthy slot");
    unsigned char untouched[sizeof badBackup];
    CHECK(SaveBackendRead(bak,untouched,sizeof untouched)==sizeof untouched &&
          !memcmp(badBackup,untouched,sizeof untouched),"startup does not rewrite the damaged backup");
    CHECK(SaveSelectSlot(0) && SaveHasPendingRun() && WalletBank()==88 && hudDetail==2,
          "valid same-path primary wins over re-dated backup");
    /* A settings save in the unloaded hub must not commit the older run. */
    currentState=STATE_SETTINGS;hudDetail=1;SaveGame();
    CHECK(g_saveState==1,"normal settings save is still permitted");
    CHECK(SaveSelectSlot(1) && SaveSelectSlot(0),"reload pending slot after settings save");
    ContinueRun();
    CHECK(sanity==72.25f && bricks==4 && WalletBank()==88 && hudDetail==1,
          "Continue retains actual current progress and new settings");

    /* The first settings save kept the previous healthy main as its .bak. */
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;
    CHECK(SaveSelectSlot(1) && PlatDeletePath(path)==0 && SaveSelectSlot(0) &&
          SaveHasPendingRun() && WalletBank()==88,"missing primary falls back to its healthy backup");
    ContinueRun();CHECK(sanity==72.25f && bricks==4,"backup-only Continue restores the run");
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;
    /* The backup-only read must be tested with an unreadable primary too.
       A minimal truncated file models an interrupted copy; no real data. */
    const unsigned char truncated[]={0x43,0x53,0x41};
    CHECK(SaveBackendWrite(path,truncated,sizeof truncated)==0 && PlatSetFileTime(path,PlatFileTime(other)+60)==0,
          "prepare interrupted-copy fixture in the selected newest slot");
    CHECK(LoadSettings() && g_saveSlot==0 && !g_saveError && WalletBank()==88,
          "truncated primary does not prevent recovery from its healthy backup");
    SaveBlob newer=*SaveTestBlob();newer.version=SAVE_VERSION+1;
    SaveGame();CHECK(g_saveState==1,"restore a valid healthy primary first");
    CHECK(SaveBackendWrite(bak,&newer,sizeof newer)==0 && PlatSetFileTime(bak,PlatFileTime(other)+60)==0,
          "seed valid game header from an unsupported later edition in backup");
    CHECK(!LoadSettings() && g_saveError==SAVE_ERR_FUTURE_BLOB,
          "a protected newer-edition backup still blocks writes to its pair");
    SaveGame();
    SaveBlob preserved;
    CHECK(SaveBackendRead(bak,&preserved,sizeof preserved)==sizeof preserved &&
          !memcmp(&preserved,&newer,sizeof newer),"protected backup preserves its exact bytes");

    _putenv_s("CANITY_DATA_DIR",base);
    SaveTestClearReadOnly();ResetRunModeFlags();currentState=STATE_MAIN_MENU;g_saveSlot=0;LoadSettings();
}
#endif

#ifndef CANITY_WEB
static void test_production_upgrade(const char *base) {
    char dir[MAX_PATH],path[MAX_PATH],archive[MAX_PATH+16];
    CHECK(strlen(base)+24<sizeof dir,"production upgrade fixture path fits");
    snprintf(dir,sizeof dir,"%s\\production-upgrade",base);
    PlatMakeDir(dir);
    _putenv_s("CANITY_DATA_DIR",dir);
    _putenv_s("CANITY_PLAN20_PROFILE","");
    SavePathForSlot(0,0,path,sizeof path);
    CHECK(!SaveUsesPreviewProfile() && strstr(path,"\\canity0.sav"),"production uses the published slot filename");
    snprintf(archive,sizeof archive,"%s.v46.bak",path);
    for (int daily=0;daily<=1;daily++) {
        ResetRunModeFlags();currentState=STATE_MAIN_MENU;
        SaveTestClearReadOnly();g_saveSlot=0;
        remove(path);remove(archive);
        if(daily)StartDailyRun();else StartFreshTestRun();
        if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
        const int floor=currentLevel,seed=dailySeed;
        bricks=3;energy=63;SaveGame();
        CHECK(g_saveState==1 && SaveTestBlob()->hasRun,"create a live native save");
        SaveBlob legacy=*SaveTestBlob();
        legacy.version=46;
        legacy.protocolRunSave.used&=(1u<<10)-1;
        size_t size=offsetof(SaveBlob,migratedFromV47);
        CHECK(!SaveBackendWrite(path,&legacy,size),"write the published save prefix to the production slot");
        ResetRunModeFlags();currentState=STATE_MAIN_MENU;
        CHECK(LoadSettings() && !g_saveError,"production opens the existing active v46 slot");
        unsigned char archived[sizeof legacy];
        CHECK(SaveBackendRead(archive,archived,sizeof archived)==(long)size &&
              !memcmp(archived,&legacy,size),"migration archives the original bytes");
        ContinueRun();
        CHECK(runInProgress && dailyMode==daily && currentLevel==floor && bricks==3 &&
              fabsf(energy-63)<.01f && (!daily || dailySeed==seed),"old run resumes with its floor, inventory and mode");
        SaveGame();
        CHECK(g_saveState==1 && SaveTestBlob()->version==SAVE_VERSION && SaveTestBlob()->candidateRun.role.present,
              "continued run saves the new snapshot");
        ResetRunModeFlags();currentState=STATE_MAIN_MENU;
        CHECK(LoadSettings(),"updated production save reopens");
    }
    _putenv_s("CANITY_PLAN20_PROFILE","1");
    _putenv_s("CANITY_DATA_DIR",base);
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;
    SaveTestClearReadOnly();g_saveSlot=0;LoadSettings();
}
#endif

void TestSuite_candidate_save(void) {
    char base[MAX_PATH],dir[MAX_PATH+20],path[MAX_PATH],stock[MAX_PATH+36],bak[MAX_PATH+16];
    const char *root=getenv("CANITY_DATA_DIR");CHECK(root && *root && strlen(root)+32<sizeof base,"requires isolated validation root");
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
    test_saved_performance(path,bak);

    _putenv_s("CANITY_DATA_DIR",base);SaveTestClearReadOnly();g_saveSlot=0;runInProgress=0;LoadSettings();
#ifndef CANITY_WEB
    test_slot_after_pause_exit(base);
    test_backup_recovery_pair(base);
    test_production_upgrade(base);
#endif
}
