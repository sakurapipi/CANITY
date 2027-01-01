#include "../test_common.h"
static void test_training_supplies_do_not_leak_into_normal_run(void);
void TestRunReplacementLabels(void);
#include "loop_api.h"
#include "loop_private.h"
#include "plat.h"
#include "run_rewards.h"
#include "phase.h"
#include "calibration.h"
#include "present_api.h"

static unsigned checksum(void){
    unsigned h=2166136261u;for(int i=0;i<renderW*renderH;i++)h=(h^pixels[i])*16777619u;return h;
}
static void image(const char* path){
    FILE* f=fopen(path,"wb");CHECK(f!=NULL,"can write native render evidence");
    fprintf(f,"P6\n%d %d\n255\n",renderW,renderH);
    for(int i=0;i<renderW*renderH;i++){unsigned c=pixels[i];unsigned char p[3]={(unsigned char)(c>>16),(unsigned char)(c>>8),(unsigned char)c};fwrite(p,1,3,f);}fclose(f);
}
/* Only the RGB relief should change in these startup-baked concealment
 * points. The f2e4c89 native alpha signatures include their AA/ground contact
 * mask, so an expanded billboard or extra opaque pixels fail this gate. */
static void test_themed_hide_alpha_contract(void) {
    static const uint32_t baseline[7]={
        0x12fe1943u,0x38ff06d5u,0x24de788fu,0x06cc303fu,
        0xd4bef43eu,0xb849c591u,0xf2eee07bu
    };
    for(int theme=0;theme<7;theme++){
        const Sprite* s=SpriteGet(SPR_THEME_HIDE_BASE+theme);
        CHECK(s && s->px && s->w==128 && s->h==128,"hide keeps the native atlas size");
        uint32_t hash=2166136261u;
        for(int p=0;p<s->w*s->h;p++)hash=(hash^(s->px[p]>>24))*16777619u;
        CHECK(hash==baseline[theme],"hide keeps the native alpha/occlusion mask");
    }
}
/* Breaker cladding must leave both their footprint and which pixels
 * signal the on/off state alone. The original switching region includes the
 * LED and the three throw levers; everything else is cosmetic. */
static void test_themed_breaker_art_contract(void) {
    static const uint32_t mask[7]={
        0xb1258da8u,0xb1258da8u,0xb1258da8u,0xb1258da8u,
        0xb1258da8u,0x849b5d2bu,0x76653312u
    };
    for(int theme=0;theme<7;theme++){
        const Sprite* off=SpriteGet(SPR_THEME_BREAKER_BASE+theme*2);
        const Sprite* on=SpriteGet(SPR_THEME_BREAKER_BASE+theme*2+1);
        CHECK(off && on && off->px && on->px && off->w==128 && off->h==128 &&
              on->w==128 && on->h==128,"both breaker states keep the native atlas size");
        uint32_t offAlpha=2166136261u,onAlpha=offAlpha,state=offAlpha;
        for(int p=0;p<128*128;p++){
            offAlpha=(offAlpha^(off->px[p]>>24))*16777619u;
            onAlpha=(onAlpha^(on->px[p]>>24))*16777619u;
            state=(state^(unsigned)(off->px[p]!=on->px[p]))*16777619u;
        }
        CHECK(offAlpha==mask[theme] && onAlpha==mask[theme],"breaker keeps both alpha masks");
        CHECK(state==0x31aa2c99u,"breaker preserves the original switching cue region");
    }
}
void TestSuite_delivery(void){
    test_training_supplies_do_not_leak_into_normal_run();
    winW=800;winH=600;renderScaleIndex=0;InitPixels();SpritesInit();CHECK(SpritesReady(),"all sprite assets initialize");
    test_themed_hide_alpha_contract();
    test_themed_breaker_art_contract();
    int ids[]={SPR_MON_HUNTER,SPR_MON_HUNTER2,SPR_MON_HUNTER3,SPR_MON_LIGHT,SPR_MON_LEECH,SPR_MON_SHADE,SPR_MON_SPIDER,SPR_MON_WARDEN_CHASE,SPR_MON_MIMIC,SPR_MON_PARASITE,SPR_PROP_SPIDER,SPR_PROP_CRATE_MIMIC};
    for(unsigned n=0;n<sizeof(ids)/sizeof(ids[0]);n++){
        Sprite* sp=SpriteGet(ids[n]);CHECK(sp && sp->w==512 && sp->h==512,"creature really bakes to 512px");
        CHECK(sp->bx1>sp->bx0 && sp->by1>sp->by0,"creature has a valid visible silhouette");
    }
    CHECK(memcmp(SpriteGet(SPR_MON_LEECH_W)->px,SpriteGet(SPR_MON_WARDEN_CHASE)->px,512*512*sizeof(unsigned))!=0,"collector walk and Warden chase remain separate");
    for(int i=0;i<renderW;i++)zBuffer[i]=100;
    SpritePose pose={.activity=.6f};memset(pixels,0,renderW*renderH*sizeof(*pixels));
    DrawSpriteCreature(SPR_MON_HUNTER,200,60,400,500,1,1,1,2,0,0,&pose);unsigned first=checksum();
    const char* dir=getenv("CANITY_EVIDENCE_DIR");char path[1024];if(dir){snprintf(path,sizeof(path),"%s/hunter_native.ppm",dir);image(path);}
    pose.time=1;memset(pixels,0,renderW*renderH*sizeof(*pixels));DrawSpriteCreature(SPR_MON_HUNTER,200,60,400,500,1,1,1,2,0,0,&pose);
    CHECK(checksum()!=first,"idle animation changes actual rendered pixels");
    clear_meta();DeleteSave();LoopQueueStart(START_NORMAL,0);StartGame();
    currentState=STATE_MAIN_MENU;CanityMouseClick(1,1);CHECK(currentState==STATE_MAIN_MENU,"blank main-menu click does not start a run");
    currentState=STATE_PLAYING;RewardResetPending();RunSkillsReset();OpenSkillPick();CHECK(currentState==STATE_SKILL_PICK,"draft opens");
    MenuGeo g=GetMenuGeo();RECT card=RowRect(g,0);CanityMouseClick((card.left+card.right)/2,(card.top+card.bottom)/2);
    CHECK(currentState==STATE_PLAYING,"mouse card click really submits choice");
    for(int stage=0;stage<CAMPAIGN_STAGE_COUNT;stage++){
        ResetRunModeFlags();DeleteSave();LoopQueueStart(START_CAMPAIGN,stage);StartGame();
        CHECK(currentState==STATE_PLAYING && campaignMode,"campaign chapter starts");
        CHECK(containerCount>=fusesNeeded && containerCount<=12,"campaign has enough fuse containers and respects 12 slots");
        CHECK(breaker.active,"campaign breaker exists");
        CHECK(!worldMap[(int)posY][(int)posX],"campaign spawn is walkable");
    }
    flashlightOn=1;battery=100;g_timeSec=1;Render3D();unsigned long long bright=0,dark=0;
    for(int i=0;i<renderW*renderH;i++)bright+=(pixels[i]&255)+((pixels[i]>>8)&255)+((pixels[i]>>16)&255);
    if(dir){snprintf(path,sizeof(path),"%s/torch_on.ppm",dir);image(path);}
    flashlightOn=0;Render3D();for(int i=0;i<renderW*renderH;i++)dark+=(pixels[i]&255)+((pixels[i]>>8)&255)+((pixels[i]>>16)&255);
    if(dir){snprintf(path,sizeof(path),"%s/torch_off.ppm",dir);image(path);}
    printf("LIGHT LUMINANCE: on=%llu off=%llu\n",bright,dark);CHECK(dark<bright*7/10,"torch-off scene is measurably darker");
    for(int id=0;id<SKILL_COUNT;id++)skillRank[id]=SkillIsPlayerFacing(id)?skillDefs[id].maxRank:0;
    SaveGame();int expected[SKILL_COUNT];memcpy(expected,skillRank,sizeof(expected));
    memset(skillRank,0,sizeof(expected));ContinueRun();
    CHECK(!memcmp(expected,skillRank,sizeof(expected)),"all current player skills survive save/continue");
    SaveGame();currentState=STATE_MAIN_MENU;LoopQueueStart(START_DAILY,0);StartGame();CHECK(LoopRunReplacementPending(),"existing progress prompts before replacement");
    TestRunReplacementLabels();
    RECT keep;RunReplacementButtonRect(0,&keep);
    CanityMouseClick((keep.left+keep.right)/2,(keep.top+keep.bottom)/2);
    CHECK(currentState==STATE_MAIN_MENU && SaveHasPendingRun(),"click on keep preserves progress");
}

static void test_training_supplies_do_not_leak_into_normal_run(void){
    LoopQueueStart(START_TRAINING,0);StartFreshTestRun();
    Update(.02f);
    CHECK(trainingMode && flares==1 && bottles==1 && carryGold==999999,"free training intentionally provides practice supplies");
    LoopQueueStart(START_NORMAL,0);StartFreshTestRun();
    CHECK(!trainingMode && !guideMode && !dailyMode && !campaignMode,"normal new run clears every practice/mode flag");
    CHECK(flares<99 && bottles<99 && smokeBombs<99 && carryGold!=999999,"practice supplies do not become normal-run inventory");
}

void TestSuite_existing_save(void){
    const char* source=getenv("CANITY_EXISTING_SAVE");
    if(!source || !source[0]){
        source="tests/fixtures/saves/synthetic_v44.sav";
        puts("EXISTING SAVE INPUT: synthetic v44 contract fixture, not a private player save");
    }
    char target[MAX_PATH];SavePathForSlot(0,0,target,sizeof(target));
    CHECK(fixture_copy(source,target),"user-save probe copies into isolated test data");
    int pending=LoadSettings();
    if(!pending && g_saveError==SAVE_ERR_CANDIDATE){
        CHECK(!SaveHasPendingRun(),"old in-flight run remains on v2.5 rather than adopting new rules");
        unsigned char a[65536],b[65536];long n=SaveBackendRead(source,a,sizeof a);
        SaveGame();
        CHECK(n>0 && SaveBackendRead(target,b,sizeof b)==n && !memcmp(a,b,(size_t)n),"refused run remains byte-identical");
        puts("EXISTING SAVE: legacy run safely deferred to original EXE");return;
    }
    CHECK(SaveTestBlob()->magic==SAVE_MAGIC && SaveTestBlob()->version==SAVE_VERSION,"existing user save migrates to the current format");
    if(pending){ContinueRun();CHECK(currentState==STATE_PLAYING,"existing progress resumes");CHECK(posX>0 && posY>0 && posX<MAP_WIDTH && posY<MAP_HEIGHT,"existing player position remains bounded");}
    printf("EXISTING SAVE: pending=%d level=%d version=%d\n",pending,currentLevel,SaveTestBlob()->version);
}
