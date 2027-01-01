/* Real purchases and production actions in isolated deterministic fixtures. */
#define main base_rc3_main
#include "test_rc3_256_native.c"
#undef main
#include "bench.h"
#include "vertical258.h"
#include "airlock.h"
#include "relics.h"
#include "lang.h"
#include "combat_p6_wire.h"
static int paid(int id){
    if(BenchHas(id))return 1;
    int parent=BenchPrereqId(id);
    if(parent>=0&&!paid(parent))return 0;
    int before=WalletRun();
    int cost=BenchNodeCost(id);
    return BenchTryBuy(id)==1 && WalletRun()==before-cost;
}
static void setup(int tier){
    SetupArena(4,tier,DIFF_NORMAL);BenchResetRun();ProtocolFloorReset();RelicResetRun();
    ClearFx();protocolRun.role=0;protocolRun.nodes=0;protocolRun.cooldown=0;trainingMode=1;WalletAddRun(50000);
}
static void swing(float *push,float *stun,float *cd){
    monHunters[0]=(Monster){.active=1,.x=13.8f,.y=12.5f};
    monHunters[1]=(Monster){.active=1,.x=16.5f,.y=12.5f,.tx=9,.ty=9,.memAge=5};
    WrenchStartSwing(1.0f);for(int i=0;i<20;i++)WrenchTick(.02f);
    *push=monHunters[0].x-13.8f;*stun=monHunters[0].stun;*cd=wrenchCd;
}
static void checkWrench(void){
    float push0,stun0,cd0,push,stun,cd;
    setup(1);swing(&push0,&stun0,&cd0);
    setup(1);RC3_CHECK(paid(BENCH_RETURN_SPRING)&&paid(BENCH_LONG_HANDLE)&&paid(BENCH_HEAVY_HEAD)&&paid(BENCH_SHOCK),"paid four real wrench nodes");
    monHunters[0].memAge=5;
    swing(&push,&stun,&cd);
    printf("wrench base/paid push %.3f/%.3f stun %.3f/%.3f cooldown %.3f/%.3f\n",push0,push,stun0,stun,cd0,cd);
    RC3_CHECK(push>push0+2.4f&&fabsf(stun/stun0-1.8f)<.02f&&cd>=5,"paid push +2.5, stiffness x1.8 & cooldown minimum");
    RC3_CHECK(monHunters[1].memAge==5&&monHunters[1].x==16.5f,"out-of-range hunter not purged");
    setup(1);RC3_CHECK(paid(BENCH_HEAVY_HEAD),"paid tempered prerequisites");swing(&push0,&stun0,&cd0);
    setup(1);RC3_CHECK(paid(BENCH_TEMPERED),"paid tempered branch");
    float san=sanity;swing(&push,&stun,&cd);RC3_CHECK(fabsf(stun/stun0-2.f)<.02f&&sanity==san,"tempered x2 control with zero direct player damage");
    setup(1);RC3_CHECK(paid(BENCH_RETURN_SPRING)&&paid(BENCH_TOOL_COOLING),"actual cooldown nodes paid");
    for(int lv=0;lv<3;lv++)RC3_CHECK(RunUpgTryBuy(4)==0,"actual wrench upgrade rank paid");
    WrenchStartSwing(.2f);RC3_CHECK(Tact256LastWrenchAction()==WRENCH_ACT_LIGHT&&fabsf(wrenchCd-5)<.01f,"normal light cooldown never below five");
    wrenchCd=wrenchSwingT=0;WrenchStartSwing(1.f);RC3_CHECK(Tact256LastWrenchAction()==WRENCH_ACT_HEAVY&&fabsf(wrenchCd-5)<.01f,"normal heavy cooldown never below five");
}
static void checkRole(void){
    for(int role=0;role<4;role++){
        setup(1);protocolRun.role=role;
        for(int lang=0;lang<2;lang++){g_lang=lang;for(int id=0;id<10;id++)RC3_CHECK(strlen(ProtocolNodeDetail(id))>4&&strlen(ProtocolNodeName(id))>1,"all role node labels populated");}
    }
    setup(1);hiddenIn=0;RC3_CHECK(ProtocolBuyNode(0)==1&&ProtocolBuyNode(2)==1,"Survivor paid reset");hiddenIn=-1;
    ProtocolActivate();RC3_CHECK(fabsf(protocolRun.cooldown-35)<.01f,"Survivor 35s");
    setup(1);protocolRun.role=1;hiddenIn=0;RC3_CHECK(ProtocolBuyNode(0)==1&&ProtocolBuyNode(1)==1,"Mason paid coil");hiddenIn=-1;ProtocolActivate();RC3_CHECK(fabsf(battery-88)<.01f,"Mason -12 electric");
    setup(1);protocolRun.role=3;hiddenIn=0;RC3_CHECK(ProtocolBuyNode(0)==1&&ProtocolBuyNode(1)==1,"Ward paid stance and efficiency");hiddenIn=-1;ProtocolActivate();
    RC3_CHECK(fabsf(stamina-91)<.01f&&fabsf(ProtocolAbilityRemaining()-5)<.01f,"Ward 9 stamina,5 seconds");
    setup(1);protocolRun.role=3;hiddenIn=0;RC3_CHECK(ProtocolBuyNode(0)==1&&ProtocolBuyNode(2)==1&&ProtocolBuyNode(3)==1&&ProtocolBuyNode(4)==1,"Ward paid rapid brace");
    hiddenIn=-1;ProtocolActivate();RC3_CHECK(fabsf(protocolRun.cooldown-29)<.01f&&fabsf(ProtocolContactLoss(100,100)-45)<.01f,"Ward 29s 55% block");
}
static void checkDust(void){
    setup(1);containerCount=MAX_CONTAINERS;
    for(int i=0;i<containerCount;i++)containers[i]=(Container){.active=1,.x=12.5f+(i%3)*.15f,.y=12.5f+(i/3)*.15f};
    TacticalImpact(TOOL_SHOT_FIRST+TOOL_REVEAL,12.5f,12.5f);
    RC3_CHECK(CombatDustRemaining(containers[0].x,containers[0].y)>14&&CombatDustRemaining(containers[containerCount-1].x,containers[containerCount-1].y)>14,"first and last real container revealed");
    Container t=containers[0];containers[0]=containers[containerCount-1];containers[containerCount-1]=t;
    RC3_CHECK(CombatDustRemaining(t.x,t.y)>14,"reorder preserves identity");
    /* The actual support-motion transaction transfers all marks and does
       not reveal replacement boxes at the old pose. */
    float ox=containers[0].x,oy=containers[0].y;
    Env256SyncMovedSupport(ox,oy,ox+4.f,oy);
    RC3_CHECK(containers[0].x==ox+4.f&&CombatDustRemaining(containers[0].x,containers[0].y)>14&&!CombatDustRemaining(ox,oy),"moved support carries stable dust association");
    CombatDustReset();
    for(int i=0;i<COMBAT_DUST_LIMIT;i++)CombatDustMark(1.5f+i%8,1.5f+i/8,15.f);
    CombatP6Wire w;CombatP6Capture(&w);RC3_CHECK(CombatP6Validate(&w),"64 entries wire valid");
    for(int i=0;i<COMBAT_DUST_LIMIT;i++)RC3_CHECK(CombatDustRemaining(1.5f+i%8,1.5f+i/8)==15,"full synthetic capacity");
    CombatDustTick(4);CombatP6Restore(&w);RC3_CHECK(CombatDustRemaining(1.5f+12%8,1.5f+12/8)==15,"13th stable mark restored");
    CombatDustTick(15);RC3_CHECK(!CombatDustRemaining(1.5f,1.5f),"expiry clears first");
    ScavengerSlowApply(120);ApplyHunterSlow(.2f,60);RC3_CHECK(ScavengerSlowRemaining()==40,"cap old source");
    UpdateFx(20);ScavengerSlowApply(40);RC3_CHECK(ScavengerSlowRemaining()==40,"repeat refresh no stack");
    CombatP6Capture(&w);ScavengerSlowClear();RC3_CHECK(fabsf(FxStrength(FX_SLOW)-.2f)<.001f,"clear scav preserves hunter slow");
    CombatP6Restore(&w);RC3_CHECK(ScavengerSlowRemaining()==40,"40s source roundtrip");
}
static void checkPhase(void){
    setup(1);posX=11.4f;posY=10.5f;for(int y=1;y<MAP_HEIGHT-1;y++)worldMap[y][12]=1;
    PhaseGive();PhaseOnThrowLanded(12,12.05f,10.5f);RC3_CHECK(phasePlaced&&phaseX<12&&!Blocked(phaseX,phaseY),"thin wall near side only");
    PhaseReset();PhaseGive();ThrowItem(6,.6f);for(int j=0;j<200;j++)UpdateShots(.01f);
    RC3_CHECK(phasePlaced&&phaseX<12&&!Blocked(phaseX,phaseY),"real shot thin wall near side only");
}
/* Narrow fixed incident witnesses. The production projectile and phase trace
   are used, with one changed orientation/obstacle at a time. */
static void phaseArena(void){
    setup(1);VerticalNewRun(0);Env256ResetFloor();RoomPropReset();AirNewRun(0);
    g_c256.mapGenVersion=CANITY_MAPGEN_256_DENSE;
    memset(shot,0,sizeof shot);PhaseGive();
}
static void checkPhaseOrientations(void){
    for(int n=0;n<5;n++){
        phaseArena();int axis=n==1||n==3;float sign=n==2||n==3?-1.f:1.f;
        if(n==4){
            posX=11.4f;posY=11.4f;dirX=dirY=.70710678f;
            worldMap[11][12]=worldMap[12][11]=worldMap[12][12]=1;
        }else if(axis){posX=10.5f;posY=sign>0?11.4f:13.6f;dirX=0;dirY=sign;
            for(int x=1;x<MAP_WIDTH-1;x++)worldMap[12][x]=1;
        }else{posX=sign>0?11.4f:13.6f;posY=10.5f;dirX=sign;dirY=0;
            for(int y=1;y<MAP_HEIGHT-1;y++)worldMap[y][12]=1;}
        ApplyFov();int old=phaseCharges;ThrowItem(6,.6f);for(int t=0;t<200;t++)UpdateShots(.01f);
        int nearSide=n==4?(phaseX<12&&phaseY<12):axis?(sign>0?phaseY<12:phaseY>13):(sign>0?phaseX<12:phaseX>13);
        RC3_CHECK(phasePlaced&&nearSide&&!Blocked(phaseX,phaseY)&&phaseCharges==old&&!Tact256PhaseCooldownLeft(),"real projectile stays safe side in each orientation");
    }
    phaseArena();posX=11.4f;posY=10.5f;dirX=1;dirY=0;
    containerCount=1;containers[0]=(Container){.active=1,.x=12.5f,.y=10.5f};
    /* Call the actual modern projectile-flight segment and landing, with the
       impact at the chest centre (not the unrelated global walk collision). */
    PhaseFlightBegin(0,posX,posY);(void)PhaseFlightAdvance(0,12.5f,10.5f);PhaseFlightLand(0,12);
    printf("phase chest anchor %.3f %.3f placed=%d\n",phaseX,phaseY,phasePlaced);
    RC3_CHECK(!phasePlaced||fabsf(phaseX-12.5f)>.40f,"phase trace cannot anchor in active chest footprint");
    phaseArena();posX=11.4f;posY=10.5f;dirX=1;dirY=0;
    RC3_CHECK(RoomPropAdd(12.5f,10.5f,ROOMPROP_CRATES),"actual room crate fixture");
    PhaseFlightBegin(0,posX,posY);(void)PhaseFlightAdvance(0,12.5f,10.5f);PhaseFlightLand(0,12);
    printf("phase furniture anchor %.3f %.3f placed=%d\n",phaseX,phaseY,phasePlaced);
    RC3_CHECK(!phasePlaced||fabsf(phaseX-12.5f)>.40f,"phase trace cannot anchor in decorative crate footprint");
    phaseArena();posX=12.5f;posY=10.5f;containerCount=1;
    containers[0]=(Container){.active=1,.searched=1,.x=14.5f,.y=10.5f};
    RC3_CHECK(PhaseTryPlace(),"legal anchor before moved support");posX=11.3f;
    Env256SyncMovedSupport(14.5f,10.5f,12.5f,10.5f);int left=phaseCharges;
    RC3_CHECK(containers[0].x==12.5f&&!PhaseTryTeleport()&&phaseCharges==left&&phasePlaced&&!Tact256PhaseCooldownLeft(),"moved searched container occupies anchor, no charge/cooldown");
    PhaseResetPlacement();posX=12.5f;
    RC3_CHECK(!PhaseTryPlace()&&phaseCharges==left&&!phasePlaced,"unsafe origin cannot publish anchor over searched container");
    phaseArena();int i=EnvP1PracticeFixture(ENV_OBJ_ROLL_SHUTTER,12.5f,10.5f,0,1);
    posX=12.5f;posY=10.5f;RC3_CHECK(i>=0&&PhaseTryPlace(),"place phase at open shutter");
    posX=11.4f;posY=10.5f;char msg[160];int old=phaseCharges;
    int ok=Env256InteractObject(i,posX,posY,msg,sizeof msg);
    printf("phase shutter close=%d blocked=%d %s\n",ok,Blocked(phaseX,phaseY),msg);
    RC3_CHECK(ok&&Blocked(phaseX,phaseY),"actual shutter closes without a body in lane");
    RC3_CHECK(!PhaseTryTeleport()&&phasePlaced&&phaseCharges==old&&!Tact256PhaseCooldownLeft(),"closed shutter rejects saved exact anchor with no cost");
    phaseArena();posX=11.4f;posY=10.5f;RC3_CHECK(PhaseTryPlace(),"unobstructed anchor");
    /* The player detoured around this wall; return remains intentionally
       legal because only the anchor's footprint, not current LOS, matters. */
    posX=13.5f;posY=10.5f;worldMap[10][12]=1;
    RC3_CHECK(!HasLOS(posX,posY,phaseX,phaseY)&&PhaseTryTeleport()&&fabsf(posX-11.4f)<.001f,"valid detour return remains legal");
}
static void checkRelicDamage(void){
    setup(1);
    RC3_CHECK(BenchFearDamageMul()==1,"100 percent baseline");RC3_CHECK(paid(BENCH_THICK_SKIN),"paid thick skin");
    RC3_CHECK(fabsf(BenchFearDamageMul()-.8f)<.001f,"80 percent");
    RC3_CHECK(paid(BENCH_IRON_MIND)&&fabsf(BenchFearDamageMul()-.56f)<.001f,"paid iron mind stacked 56");
    uint64_t purchased=benchOwned;benchOwned=(UINT64_C(1)<<BENCH_IRON_MIND);
    RC3_CHECK(fabsf(BenchFearDamageMul()-.70f)<.001f,"isolated iron mind multiplier is 70 percent");benchOwned=purchased;
    RelicTake(0);RelicTake(0);RelicTake(6);RelicTake(6);RC3_CHECK(relicOwned[0]==1&&relicOwned[6]==1,"new acquisitions unique");
    relicOwned[0]=3;relicOwned[6]=3;RC3_CHECK(fabsf(RelicSpeedMul()-.95f*.97f)<.001f&&fabsf(RelicStepScale(1)-.35f)<.001f,"old counts retained without extra penalties");
    RC3_CHECK(fabsf(RelicContactLoss(100,4)-60)<.001f&&RelicContactLoss(100,4)==100&&fabsf(RelicContactLoss(100,5)-60)<.001f,"first hit per floor once");
}
static void checkJamPrism(void){
    for(int tier=1;tier<=4;tier++){
        setup(tier-1);RC3_CHECK(paid(BENCH_PRISM_COATING),"paid prism");trainingMode=0;ThreatTierRestore(4,tier-1,1);
        lightBeasts[0]=(Monster){.active=1,.x=13.1f,.y=12.5f};
        TacticalImpact(TOOL_SHOT_FIRST+TOOL_PRISM,13.1f,12.5f);
        float expect[]={4.5f,4.5f,4.f,3.5f};float actual=evolution.actors[EVO_LIGHT].signal;
        printf("prism tier %d actual %.3f expected %.3f\n",tier,actual,expect[tier-1]);
        RC3_CHECK(fabsf(actual-expect[tier-1])<.01f,"tier blind actual");
    }
    setup(3);breakerOpen=1;WardenSpawnIfPowered();WardenSnapshot w;WardenCapture(&w);w.x=13.1f;w.y=12.5f;w.state=2;w.blockT=10;WardenRestore(&w);
    EvoActor *a=&evolution.actors[EVO_WARDEN];a->phase=2;
    Pred256ControlRecord(EVO_WARDEN,PRED_CC_JAM,2);
    RC3_CHECK(TacticalInterruptWarden(posX,posY,3)<0&&a->phase==2&&a->resist==0,"full immune doesn't cancel or refresh");
    Pred256Tick(4);RC3_CHECK(TacticalInterruptWarden(posX,posY,3)>0&&a->phase==0&&a->resist==18,"decayed eligible hit applies and interrupts");
    RC3_CHECK(TacticalInterruptWarden(posX,posY,3)<0&&a->resist==18,"same frame rehit cannot extend");
}
static void checkAcoustic(void){
    setup(1);trainingMode=0;currentLevel=6;AirNewRun(1);VerticalNewRun(1);VerticalSector(6,1);
    RC3_CHECK(VHDeckCount()==3,"real F6 vertical model");
    memset(worldMap,1,sizeof worldMap);worldMap[8][17]=worldMap[8][18]=0;
    RC3_CHECK(!VerticalContact(17.5f,8.5f,18.5f,8.5f),"unfolded adjacent cells separated by slab");
    SoundPropBuild(17.5f,8.5f);RC3_CHECK(SoundPropCostAt(18.5f,8.5f)==PROP_UNREACHABLE&&SoundReachBuilt(17.5f,8.5f,18.5f,8.5f,30)==0,"unfolded slab no false acoustic BFS edge");
    SuspicionReset();SuspicionAdd(18.5f,8.5f,100,0,8,SUSP_WALK);float reach=0;
    RC3_CHECK(SuspicionBestReach(17.5f,8.5f,.9f,30,&reach)<0,"actual AI cue rejects unreachable slab");
    float tx=18.5f,ty=8.5f;
    RC3_CHECK(!SoundPropRouteWorld(17.5f,8.5f,&tx,&ty,30),"native/Web audio source cannot leak through unreachable folded slab");
    memset(worldMap,1,sizeof worldMap);
    for(int x=14;x<=22;x++)worldMap[4][x]=0;
    RC3_CHECK(VerticalStair(17,4)&&VerticalStair(18,4),"actual staircase treads");
    SoundPropBuild(15.5f,4.5f);int cost=SoundPropCostAt(20.5f,4.5f);
    RC3_CHECK(cost==5&&SoundReachBuilt(15.5f,4.5f,20.5f,4.5f,30)>0,"authentic stair edge retains sound");
    SuspicionReset();SuspicionAdd(20.5f,4.5f,100,0,8,SUSP_WALK);
    RC3_CHECK(SuspicionBestReach(15.5f,4.5f,.9f,30,&reach)>=0&&reach>0,"actual AI sees valid stair-routed cue");
    tx=20.5f;ty=4.5f;
    RC3_CHECK(SoundPropRouteWorld(15.5f,4.5f,&tx,&ty,30)&&fabsf(tx-20.5f)<.01f&&fabsf(ty-4.5f)<.01f,"audio routed along first legal stair step at total physical distance");
    VerticalNewRun(0);SoundPropReset();
}
static float contactCase(int type,int paidTier){
    setup(1);trainingMode=0;ThreatTierRestore(4,0,0);Env256ResetFloor();VerticalNewRun(0);
    RunSkillsReset();RunUpgReset();benchOwned=0;CatchCountResetFloor();roomPropCount=0;playerInSafe=exitChoiceOpen=breakerOpen=0;
    trainingMode=1;WalletAddRun(50000);
    if(paidTier>0)RC3_CHECK(paid(BENCH_THICK_SKIN),"thick skin purchased legally");
    if(paidTier>1)RC3_CHECK(paid(BENCH_IRON_MIND),"iron mind purchased legally");
    trainingMode=0;float before=90;sanity=before;tookDamage=floorTookDamage=0;
    switch(type){
      case 0:
        monHunters[0]=(Monster){.active=1,.x=posX+.2f,.y=posY,.wanderTimer=10};
        UpdateMonster(.016f);Pred256Tick(.37f);UpdateMonster(.016f);break;
      case 1:
        lightBeasts[0]=(Monster){.active=1,.x=posX+.2f,.y=posY,.wanderTimer=10};UpdateLightBeast(.016f);break;
      case 2:
        ScavengerForcePlace(posX+.2f,posY);UpdateScavenger(.016f);
        RC3_CHECK(ScavengerSlowRemaining()==40,"actual field catch applies 40 second penalty");break;
      case 3:case 4:
        MimicReset();mimicCount=1;containerCount=1;
        containers[0]=(Container){.active=1,.mimicHost=1,.x=posX+.2f,.y=posY};
        mimics[0]=(Mimic){.state=type==3?MIM_DISGUISED:MIM_ANGRY,.x=posX+.2f,.y=posY,.containerIdx=0};
        if(type==3)RC3_CHECK(MimicOnSearchStep(0,1),"actual mimic reveal bite");
        else {MimicTick(.016f);}
        break;
    }
    RC3_CHECK(sanity<before&&tookDamage&&floorTookDamage,"genuine positive hit marks damage");
    return before-sanity;
}
static void checkPaidContacts(void){
    for(int i=0;i<5;i++){
        float raw=contactCase(i,0),skin=contactCase(i,1),both=contactCase(i,2);
        printf("actual contact type %d loss raw=%.3f skin=%.3f both=%.3f\n",i,raw,skin,both);
        RC3_CHECK(raw>0&&fabsf(skin/raw-.8f)<.001f&&fabsf(both/raw-.56f)<.001f,"actual contact receives paid modifiers once");
    }
}
static void checkOldRoles(void){
    setup(1);CanitySetRuleVersion(CANITY_RULES_LEGACY);hiddenIn=0;
    RC3_CHECK(ProtocolBuyNode(0)==1&&ProtocolBuyNode(2)==1,"old survivor reset bought");
    hiddenIn=-1;ProtocolActivate();
    RC3_CHECK(fabsf(protocolRun.cooldown-38)<.01f,"legacy survivor retains 38 seconds");
    setup(1);CanitySetRuleVersion(CANITY_RULES_LEGACY);protocolRun.role=1;hiddenIn=0;
    RC3_CHECK(ProtocolBuyNode(0)==1&&ProtocolBuyNode(1)==1,"old Mason efficiency bought");
    hiddenIn=-1;ProtocolActivate();RC3_CHECK(fabsf(battery-91)<.01f,"old Mason retains 9 battery");
    setup(1);CanitySetRuleVersion(CANITY_RULES_LEGACY);protocolRun.role=3;hiddenIn=0;
    RC3_CHECK(ProtocolBuyNode(0)==1&&ProtocolBuyNode(1)==1&&ProtocolBuyNode(3)==1&&ProtocolBuyNode(4)==1,"old Ward branch bought");
    hiddenIn=-1;ProtocolActivate();
    RC3_CHECK(fabsf(stamina-88)<.01f&&fabsf(ProtocolAbilityRemaining()-4)<.01f&&fabsf(ProtocolContactLoss(100,100)-55)<.01f,"old Ward retains 12 stamina,4s,45 percent block");
    setup(1);hiddenIn=0;
    RC3_CHECK(ProtocolBuyNode(0)==1&&ProtocolBuyNode(2)==1,"modern quick reset bought");int before=WalletRun(),cost=RunUpgCost(RUN_UPG_ROLE);
    RC3_CHECK(RunUpgTryBuy(RUN_UPG_ROLE)==0&&WalletRun()==before-cost,"actual role tuning purchased");
    hiddenIn=-1;g_lang=LANG_EN;RC3_CHECK(strstr(ProtocolNodeDetail(2),"32s")!=NULL,"preview includes paid tuning");
    ProtocolActivate();RC3_CHECK(fabsf(protocolRun.cooldown-32)<.01f&&fabsf(ProtocolAbilityRemaining()-5.5f)<.01f,"actual tuning same as preview, duration increased");
}
static void checkRoleSpatial(void){
    setup(1);AirNewRun(1);currentLevel=6;VerticalNewRun(1);VerticalSector(6,1);
    posX=16.25f;posY=8.5f;dirX=1;dirY=0;protocolRun.role=1;
    ProtocolActivate();float x,y;
    RC3_CHECK(ProtocolAbilityMarker(&x,&y)==1&&fabsf(x-17.75f)<.01f,"actual Mason marker beside folded deck edge");
    Monster same={.active=1,.x=17.85f,.y=8.5f},upper={.active=1,.x=18.10f,.y=8.5f};
    RC3_CHECK(ProtocolHunterMul(&same,0)<1 && ProtocolHunterMul(&upper,0)==1,"same-field actor slowed, false adjacent upper deck actor immune");
    setup(1);AirNewRun(1);currentLevel=6;VerticalNewRun(1);VerticalSector(6,1);
    posX=16.25f;posY=8.5f;dirX=1;dirY=0;protocolRun.role=2;hiddenIn=0;
    RC3_CHECK(ProtocolBuyNode(0)==1&&ProtocolBuyNode(1)==1&&ProtocolBuyNode(3)==1&&ProtocolBuyNode(5)==1,"actual Lumen false light purchased");
    hiddenIn=-1;flashlightOn=0;ProtocolActivate();RC3_CHECK(ProtocolOpticalTarget(&x,&y),"actual Lumen decoy optical marker");
    lightBeasts[0]=(Monster){.active=1,.x=18.2f,.y=8.5f,.wanderTimer=10};
    UpdateLightBeast(.016f);RC3_CHECK(lightBeasts[0].state==0,"light hunter across slab not redirected");
    lightBeasts[0]=(Monster){.active=1,.x=17.4f,.y=10.f,.wanderTimer=10};
    UpdateLightBeast(.016f);RC3_CHECK(lightBeasts[0].state==1,"same-deck clear LOS light hunter redirected");
    VerticalNewRun(0);
}
static void checkRoleObstructionStairs(void){
    phaseArena();posX=12.f;posY=8.65f;dirX=1;dirY=0;protocolRun.role=1;hiddenIn=0;
    RC3_CHECK(ProtocolBuyNode(0)==1,"paid Mason field width");hiddenIn=-1;ProtocolActivate();float x,y;
    RC3_CHECK(ProtocolAbilityMarker(&x,&y)==1&&fabsf(x-13.5f)<.01f,"actual Mason field aim");
    Monster a={.active=1,.x=13.5f,.y=10.25f};worldMap[9][13]=1;
    RC3_CHECK(!Blocked(a.x,a.y)&&!HasLOS(x,y,a.x,a.y)&&ProtocolHunterMul(&a,0)==1,"same-layer wall shields Mason field");
    worldMap[9][13]=0;RC3_CHECK(ProtocolHunterMul(&a,0)<1,"same actor after removing wall receives field");
    phaseArena();AirNewRun(1);currentLevel=6;VerticalNewRun(1);VerticalSector(6,1);
    posX=16.15f;posY=4.5f;dirX=1;dirY=0;protocolRun.role=1;ProtocolActivate();
    a=(Monster){.active=1,.x=18.0f,.y=4.5f};
    RC3_CHECK(ProtocolAbilityMarker(&x,&y)&&VerticalStair((int)x,(int)y)&&VerticalStair((int)a.x,(int)a.y)&&VerticalContact(x,y,a.x,a.y)&&ProtocolHunterMul(&a,0)<1,"Mason field affects adjacent real stair tread");
    for(int scene=0;scene<2;scene++){
        phaseArena();if(scene){AirNewRun(1);currentLevel=6;VerticalNewRun(1);VerticalSector(6,1);}
        posX=scene?16.15f:12.f;posY=scene?4.5f:8.65f;dirX=1;dirY=0;protocolRun.role=2;hiddenIn=0;
        RC3_CHECK(ProtocolBuyNode(0)==1&&ProtocolBuyNode(1)==1&&ProtocolBuyNode(3)==1&&ProtocolBuyNode(5)==1,"paid Lumen optical chain");
        hiddenIn=-1;flashlightOn=0;ProtocolActivate();RC3_CHECK(ProtocolOpticalTarget(&x,&y),"actual optical marker");
        if(!scene){worldMap[9][13]=1;lightBeasts[0]=(Monster){.active=1,.x=13.5f,.y=10.25f,.wanderTimer=10};
            UpdateLightBeast(.016f);RC3_CHECK(lightBeasts[0].state==0,"same-deck wall shields optical target");
            worldMap[9][13]=0;lightBeasts[0]=(Monster){.active=1,.x=13.5f,.y=10.25f,.wanderTimer=10};
            UpdateLightBeast(.016f);RC3_CHECK(lightBeasts[0].state==1,"same-deck optical target visible after opening");
        }else{lightBeasts[0]=(Monster){.active=1,.x=18.0f,.y=4.5f,.wanderTimer=10};UpdateLightBeast(.016f);
            RC3_CHECK(VerticalStair((int)x,(int)y)&&VerticalContact(x,y,18.0f,4.5f)&&lightBeasts[0].state==1,"light hunter on adjacent real stair tread sees optical target");}
    }
    VerticalNewRun(0);
}
int main(void){checkWrench();checkRole();checkDust();checkPhase();checkPhaseOrientations();checkRelicDamage();checkJamPrism();checkAcoustic();checkPaidContacts();checkOldRoles();checkRoleSpatial();checkRoleObstructionStairs();printf("P6 combat %d passed/%d failed\n",g_checks-g_fails,g_fails);return !!g_fails;}
