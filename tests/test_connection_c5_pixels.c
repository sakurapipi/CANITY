/* Offscreen user-facing layer specialization. Captures no physical devices. */
#define main ConnectionOriginalBenchMain
#include "../tools/connection_perf_smoke.c"
#undef main
#include "network/net_protocol.h"
#include <assert.h>
static unsigned *base;static int npx;
static int different(void){
    int n=0;for(int i=0;i<npx;i++) n+=pixels[i]!=base[i];return n;
}
static uint64_t draw_hash(void){
    memcpy(pixels,base,(size_t)npx*sizeof(*base));CoopRenderWorldAvatarsAndLights();
    uint64_t h=1469598103934665603ULL;
    for(int i=0;i<npx;i++)h=(h^pixels[i])*1099511628211ULL;
    return h;
}
static unsigned long long motion_row_signature(void){
    int left=(winW/2-UIS(64))*renderW/winW,top=(winH-UIS(146))*renderH/winH;
    unsigned long long hash=1469598103934665603ULL;
    /* Same spot on a reset scene in both languages; we only measure the status row. */
    for(int y=top;y<top+18&&y<renderH;y++)for(int x=left;x<left+255&&x<renderW;x++)
        hash=(hash^pixels[y*renderW+x])*1099511628211ULL;
    return hash;
}
static unsigned long long draw_status(CoopWorldState *w,int lang,float web,float slowed){
    g_lang=lang;w->special.webRemain[0]=web;w->special.slow[0]=slowed;
    memcpy(pixels,base,(size_t)npx*sizeof(*base));CoopWristDrawHud();
    return motion_row_signature();
}
#ifdef C5_HAND_STREAM
/* Observe only hand-tagged geometry submitted to the real volume backend.
   It must actually accept the frame. Neither camera nor scene data are replaced. */
static uint64_t handMesh;static int acceptedHands;
int __real_PlatVolumeDraw(const VolVertex*,int,const VolView*,const unsigned*,uint32_t,unsigned*,int,int);
int __wrap_PlatVolumeDraw(const VolVertex*v,int n,const VolView*c,const unsigned*a,uint32_t g,unsigned*d,int w,int h){
    uint64_t hash=1469598103934665603ULL;int hands=0;
    for(int i=0;i<n;i++)if(v[i].mat==VOL_HAND||v[i].mat==VOL_HAND_LIT){
        const unsigned char*b=(const unsigned char*)&v[i];for(size_t j=0;j<sizeof v[i];j++)hash=(hash^b[j])*1099511628211ULL;hands++;
    }
    int ok=__real_PlatVolumeDraw(v,n,c,a,g,d,w,h);if(ok&&hands){handMesh=hash;acceptedHands=hands;}return ok;
}
static uint64_t first_person_signature(int gpu){
    if(gpu){acceptedHands=0;Render3D();assert(acceptedHands>0);return handMesh;}
    memset(pixels,0,(size_t)npx*sizeof *pixels);DrawViewModel();
    uint64_t hash=1469598103934665603ULL;for(int i=0;i<npx;i++)hash=(hash^pixels[i])*1099511628211ULL;return hash;
}
static void first_person_actions(CoopWorldState*w,int gpu){
    CoopPlayerState*p=&w->players[0];w->localView.localPlayerId=0;p->life=COOP_LIFE_ALIVE;p->role=0;
    CoopViewHands motion;w->tickCount=137;
    uint64_t seen[COOP_ANIM_THROW+1]={0};float x=posX,y=posY,dx=dirX,dy=dirY;
    for(int i=0;i<=COOP_ANIM_THROW;i++){
        CoopRememberPose(0,(uint8_t)(i+1),w->matchId,w->floor,w->tickCount);
        p->wrenchFxT=i==COOP_ANIM_WRENCH?.14f:0;p->abilityActiveT=i==COOP_ANIM_ABILITY?4.8f:0;
        assert(CoopViewHandMotion(&motion)&&(int)motion.pose==i&&motion.pid==0);
        seen[i]=first_person_signature(gpu);
    }
    int distinct=0;for(int i=0;i<=COOP_ANIM_THROW;i++){int fresh=1;for(int j=0;j<i;j++)if(seen[j]==seen[i])fresh=0;distinct+=fresh;}
    assert(distinct>=9&&seen[COOP_ANIM_IDLE]!=seen[COOP_ANIM_WRENCH]&&seen[COOP_ANIM_REVIVE]!=seen[COOP_ANIM_WRENCH]);
    assert(posX==x&&posY==y&&dirX==dx&&dirY==dy);
    /* Long gameplay cooldown is not an eight-second swing. The public cue alone
       carries the phase for a normal remote viewer with no private clock. */
    p->wrenchCd=8;p->wrenchFxT=0;assert(CoopEvalAvatarPose(p,0)==COOP_ANIM_IDLE);
    CoopRememberPose(0,1+COOP_ANIM_WRENCH,w->matchId,w->floor,++w->tickCount);
    assert(CoopViewHandMotion(&motion)&&motion.swing>.26f);
    w->tickCount+=12;CoopRememberPose(0,1+COOP_ANIM_WRENCH,w->matchId,w->floor,w->tickCount);
    assert(CoopViewHandMotion(&motion)&&motion.swing>.15f&&motion.swing<.18f);
    w->tickCount+=24;CoopRememberPose(0,1+COOP_ANIM_IDLE,w->matchId,w->floor,w->tickCount);
    assert(CoopViewHandMotion(&motion)&&motion.swing==0);
    p->life=COOP_LIFE_DEAD;w->localView.spectatePlayerId=2;
    CoopRememberPose(2,1+COOP_ANIM_DRAG,w->matchId,w->floor,w->tickCount);
    assert(CoopViewHandMotion(&motion)&&motion.pid==2&&motion.pose==COOP_ANIM_DRAG);
    printf("PASS shared action source: %d first-person outputs/11, wrench != rescue, .266s swing not 8s cooldown, spectator follows subject, camera untouched; %s\n",
           distinct,gpu?"actual D3D11 hand vertices":"CPU view-model framebuffer");
    p->life=COOP_LIFE_ALIVE;w->localView.spectatePlayerId=-1;
    /* Real mapped V is both wrench and contextual revive. Authority, not a
       test-selected pose, must choose the nearby downed player without any hit. */
    w->tickCount++;p->wrenchCd=p->wrenchFxT=0;p->prevButtons=0;p->dragTargetId=-1;
    w->players[1].life=COOP_LIFE_DOWNED;w->players[1].region=p->region;
    w->players[1].posX=p->posX+.3f;w->players[1].posY=p->posY;
    w->players[1].draggedByPid=w->players[1].revivedByPid=-1;
    p->reviveProtectT=2;p->stamina=100;
    CoopInputFrame v={.buttons=COOP_BTN_WRENCH|COOP_BTN_REVIVE,.selectedItem=-1};
    CoopSimStepPlayer(0,&v,1.f/COOP_TICK_HZ);assert(p->revivingTargetPid==1);
    assert(CoopViewHandMotion(&motion)&&motion.pose==COOP_ANIM_REVIVE&&!motion.swing);
    assert(p->wrenchCd==0&&p->wrenchFxT==0&&p->reviveProtectT>1.9f);
    puts("PASS actual mapped V beside downed teammate uses revive pose and does not swing or remove protection.");
}
#endif

int main(int argc,char**argv){
    if(argc!=2||!getenv("CANITY_DATA_DIR")||g_hwnd)return 2;
    int gpu=atoi(argv[1]);winW=1280;winH=720;resIndex=RES_AUTO;
    for (int i=0;i<RES_COUNT;i++)if(resolutions[i][0]==winW&&resolutions[i][1]==winH)resIndex=i;
    renderScaleIndex=0;g_lang=LANG_ZH;CanitySetRuleVersion(CANITY_RULES_256_RC1);
    rng_world_seed(53);RunRngSeed(53);PlatPresentLoadPreference();InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
    LoopQueueStart(START_NORMAL,0);StartGame();if(currentState!=STATE_PLAYING)return 3;
    if(!PlatPresentSetMode(gpu?PRESENT_GPU_COMBINE:PRESENT_CPU_ONLY))return 4;
    for(int t=0;t<160;t++){Render3D();if(!gpu||UiFieldCombine())break;Sleep(10);}
    if(!!UiFieldCombine()!=!!gpu){fprintf(stderr,"backend unavailable requested=%d actual=%d\n",gpu,UiFieldCombine());return 5;}
    SetupMatchedArena();SetupCoopPeers(4);CoopWorldState*w=CoopWorld();w->matchId=77;w->tickCount=123;
    CoopImmersionResetFloor();Render3D();npx=renderW*renderH;base=malloc((size_t)npx*sizeof(*base));assert(base);
    memcpy(base,pixels,(size_t)npx*sizeof(*base));uint64_t all=draw_hash();int visible=different();assert(visible>20);
    for(int pid=1;pid<=3;pid++){w->players[pid].hiddenIn=1;assert(draw_hash()!=all);w->players[pid].hiddenIn=-1;}
    w->players[2].hiddenIn=w->players[3].hiddenIn=1;
    uint64_t prev[11]={0};int unique=0;
    for(int role=0;role<4;role++){
        w->players[1].role=role;uint64_t h=draw_hash();for(int j=0;j<role;j++)assert(prev[j]!=h);prev[role]=h;
    }
    for(int i=0;i<=COOP_ANIM_THROW;i++){
        CoopRememberPose(1,(uint8_t)(i+1),77,w->floor,123);assert(CoopDisplayPose(w,1)==(CoopAvatarPose)i);
        uint64_t h=draw_hash();int isNew=1;for(int j=0;j<i;j++)if(prev[j]==h)isNew=0;unique+=isNew;prev[i]=h;
    }assert(unique==11);
    w->players[1].hiddenIn=1;float low=CoopAvatarClock(w);w->tickCount+=12;assert(CoopAvatarClock(w)>low);
    assert(different()>=0);draw_hash();assert(different()==0);
    w->bags[0]=(CoopDroppedBag){.active=1,.region=COOP_REGION_MAZE,
        .x=w->players[1].posX,.y=w->players[1].posY};
    draw_hash();int bagPixels=different();assert(bagPixels>10);
    w->bags[0].region=COOP_REGION_AIRLOCK_EAST;draw_hash();assert(different()==0);
    w->bags[0].active=0;printf("same-region grounded salvage bag pixels=%d; cross-region=0; ",bagPixels);
    CoopPlayerState *p=&w->players[1];p->hiddenIn=-1;assert(CoopEvalAvatarPose(p,.8f)==COOP_ANIM_WALK);
    p->prevButtons=COOP_BTN_INTERACT;assert(CoopEvalAvatarPose(p,0)==COOP_ANIM_INTERACT);
    p->prevButtons=0;p->throwCd=.45f;assert(CoopEvalAvatarPose(p,0)==COOP_ANIM_THROW);
    NetWorldSnapshot tx={0},rx={0};tx.voiceAttractsMonsters=1;uint8_t buf[1500];
    for(int j=0;j<4;j++)tx.visualPose[j]=(uint8_t)(j+1);
    size_t sz=NetEncodeWorldSnapshot(buf,sizeof buf,&tx);assert(sz>5&&NetDecodeWorldSnapshot(buf,sz,&rx));
    assert(rx.voiceAttractsMonsters==1&&!memcmp(tx.visualPose,rx.visualPose,4));
    assert(NetDecodeWorldSnapshot(buf,sz-5,&rx)&&!rx.voiceAttractsMonsters&&!rx.visualPose[1]);
    assert(!NetDecodeWorldSnapshot(buf,sz-1,&rx));buf[sz-1]=255;assert(!NetDecodeWorldSnapshot(buf,sz,&rx));
    printf("PASS 4 roles + 3 visible, individually removable peers; %d distinct action images/11 poses; backend=%s changed pixels=%d; hidden=0; snapshot new+legacy ok\n",unique,gpu?"D3D11 Combine":"CPU",visible);
    unsigned long long ground=draw_status(w,LANG_EN,0,0);
    w->special.webRemain[1]=3;assert(draw_status(w,LANG_EN,0,0)==ground);
    unsigned long long ew=draw_status(w,LANG_EN,3,0),zw=draw_status(w,LANG_ZH,3,0);
    unsigned long long es=draw_status(w,LANG_EN,0,1),zs=draw_status(w,LANG_ZH,0,1);
    assert(ew!=ground&&zw!=ground&&es!=ground&&zs!=ground&&ew!=zw&&es!=zs&&ew!=es&&zw!=zs);
    assert(draw_status(w,LANG_EN,3,1)==ew&&draw_status(w,LANG_EN,0,0)==ground);
    printf("PASS private HUD row draws/clears in both languages via actual CoopWristDrawHud; other player's effect never appears; web supersedes slow.\n");
    #ifdef C5_HAND_STREAM
    first_person_actions(w,gpu);
#endif
    free(base);ShutdownWorkers();return 0;
}
