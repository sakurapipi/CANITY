#include "daily_candidate.h"
#include "world_api.h"
#include "tactical_tools.h"
#include "skills.h"
#include "save.h"
/* Room controls prepare a choice; only the special hatch charges and commits it. */
#include "common.h"
#include "sound_event.h"
#include "room_theme.h"
#include "room_archetype.h"
#include "map_rooms.h"
#include "hatch.h"
#include "entity.h"
#include "player_tick.h"
#include "loop_api.h"
#include "player_api.h"
#include "world_api.h"
#include "present_api.h"
#include "wallet.h"
#include "audio.h"
#include "lang.h"
#include "config_256.h"
#include "environment_256.h"
#include "environment_facility_p1.h"
int RoomThemeIsCurrent(int idx) {
    if(idx<0 || idx>=hatchCount)return 0;
    for(int i=0;i<roomPropCount;i++)if(roomProps[i].active &&
       roomProps[i].kind==ROOMPROP_LANDMARK_FIRST+hatches[idx].kind)return 1;
    return 0;
}
int RoomThemeGoldCost(int kind,int gold) {
    if (kind == HATCH_STORAGE && CanityRules256Active()) return Config256VaultStake(gold);
    if(kind==HATCH_HELL && CanityRules256Active()){
        if(gold<=0)return 0;
        return gold/4+(gold%4!=0);
    }
    int percent=kind==HATCH_STORAGE?25:kind==HATCH_HELL?35:0;
    if(!percent)return 0;
    if(gold<0)gold=0;
    /* Divide before multiplying to avoid overflow at the wallet ceiling. */
    int cost=(gold/100)*percent+((gold%100)*percent+99)/100;
    int minimum=kind==HATCH_STORAGE?40:80;
    return cost<minimum?minimum:cost;
}
static int openingTarget[MAX_HATCHES];
/* Display, focus, and activation share the exact three world-space controls. */
int EnvP5F8ControlPoint(int mode,float *x,float *y){
    if(!EnvP5Generation()||!hatchCount||!Env256IsFinalContainmentFloor(currentLevel)||
       mode<F8_CTRL_POWER||mode>F8_CTRL_LOCKDOWN)return 0;
    float ax=1,ay=0;int left=-1,right=-1;
    for(int i=0;i<roomPropCount;i++)if(roomProps[i].active){
        if(roomProps[i].kind==ROOMPROP_CONTROL_FIRST+roomTheme.theme*2)left=i;
        if(roomProps[i].kind==ROOMPROP_CONTROL_FIRST+roomTheme.theme*2+1)right=i;
    }
    if(left>=0&&right>=0){float dx=roomProps[right].x-roomProps[left].x,dy=roomProps[right].y-roomProps[left].y;
        float l=hypotf(dx,dy);if(l>.01f){ax=dx/l;ay=dy/l;}}
    *x=hatches[0].x+.47f*(mode-2)*ax;*y=hatches[0].y+.47f*(mode-2)*ay;return 1;
}
int EnvP5F8Focused(void){
    int choice=0;float best=.28f;
    for(int k=F8_CTRL_POWER;k<=F8_CTRL_LOCKDOWN;k++){float x,y;if(!EnvP5F8ControlPoint(k,&x,&y))continue;
        float dx=x-posX,dy=y-posY,along=dx*dirX+dy*dirY,err=fabsf(dx*dirY-dy*dirX);
        if(along<.01f||along>2.6f||err>best||!HasLOS(posX,posY,x,y))continue;
        best=err;choice=k;
    }return choice;
}

static int FleshOffering(int item) {
    if (CanityRules256Active() && item == 6) return 0; /* 9.8: Phase Beacon forbidden */
    return item>=0 && item<ITEM_SLOT_COUNT &&
        item!=TOOL_FIRST_ITEM+TOOL_TETHER &&
        item!=TOOL_FIRST_ITEM+TOOL_REVEAL && item!=TOOL_FIRST_ITEM+TOOL_TRACE &&
        InventoryCount(item)>0;
}

static int SwapCandidate(int index) {
    if(index<0 || index>=MON_HUNTER_MAX)return 0;
    Monster* actor=&monHunters[index];
    if(!actor->active || !isfinite(actor->x) || !isfinite(actor->y))return 0;
    float d=Dist2(posX,posY,actor->x,actor->y);
    if(d<36 || d>784 || Blocked(actor->x,actor->y) || Blocked(posX,posY))return 0;
    for(int j=0;j<MON_HUNTER_MAX;j++)if(j!=index && monHunters[j].active &&
       Dist2(actor->x,actor->y,monHunters[j].x,monHunters[j].y)<.64f)return 0;
    return 1;
}
int RoomThemeSwapTarget(void) {
    if(RoomThemeIsCurrent(0) && SwapCandidate(roomTheme.target))return roomTheme.target;
    int best=-1;float distance=35;
    for(int i=0;i<MON_HUNTER_MAX;i++)if(SwapCandidate(i)) {
        float d=Dist2(posX,posY,monHunters[i].x,monHunters[i].y);
        if(d>distance){best=i;distance=d;}
    }
    return best;
}
void RoomThemeLatchTarget(int idx) {
    if(idx<0 || idx>=hatchCount)return;
    openingTarget[idx]=-1;
    if(EnvP5Generation()&&idx==0&&Env256IsFinalContainmentFloor(currentLevel)){
        openingTarget[idx]=EnvP5F8Focused();return;
    }
    if(hatches[idx].kind==HATCH_BRICK)openingTarget[idx]=RoomThemeSwapTarget();
    if(hatches[idx].kind==HATCH_FLESH && FleshOffering(throwSelected))openingTarget[idx]=throwSelected;
}

static void SetControl(int theme,int side,int value) {
    for(int i=0;i<roomPropCount;i++)if(roomProps[i].active &&
       roomProps[i].kind==ROOMPROP_CONTROL_FIRST+theme*2+side)roomProps[i].searched=value;
}
int RoomThemeInteractFixture(int index) {
    if(index<0 || index>=roomPropCount || !roomProps[index].active ||
       !RoomPropIsControl(roomProps[index].kind))return 0;
    RoomProp* control=&roomProps[index];
    int theme=(control->kind-ROOMPROP_CONTROL_FIRST)/2;
    int side=(control->kind-ROOMPROP_CONTROL_FIRST)%2;
    if(!roomTheme.active || theme!=roomTheme.theme || !RoomThemeIsCurrent(0))return 1;
    if(EnvP5Generation()&&Env256IsFinalContainmentFloor(currentLevel)){
        RoomThemeNotify(Tr("USE THE THREE CONTROLS ON THE CENTRAL DESK","请使用中央台上的三个控制件"));return 1;
    }
    if((roomTheme.spent || hatches[0].state!=HATCH_SEALED)) {
        RoomThemeNotify(Tr("CIRCUIT ALREADY COMMITTED", "回路已启动，不能再修改"));return 1;
    }
    if(CanityRules256Active() && (Env256IsFinalContainmentFloor(currentLevel) ||
        theme==HATCH_WARD || theme==HATCH_HELL)){
        int select=!control->searched;
        SetControl(theme,0,0);SetControl(theme,1,0);control->searched=select;
    }else if(theme==HATCH_WARD) {
        SetControl(theme,0,0);SetControl(theme,1,0);control->searched=1;
    } else if(theme==HATCH_STORAGE || theme==HATCH_HELL) {
        SetControl(theme,0,side==0);SetControl(theme,1,0);
    } else control->searched=1;
    roomTheme.awaitingRelease=1;
    RoomThemeRebuildControls();roomTheme.timer=.8f;
    AudioPlayWorld(theme==HATCH_BOILER?SFX_ECHO:SFX_CRANK,control->x,control->y,.32f,9,2);
    RoomThemeNotify(RoomThemeFixtureLine(index));uiDirty=1;
    return 1;
}
static int Missing(char* reason,int cap,const char* text) {
    if(reason && cap>0)snprintf(reason,(size_t)cap,"%s",text);
    return 0;
}
int RoomThemeCanActivate(int idx,char* reason,int cap) {
    if(reason && cap>0)reason[0]=0;
    if(idx<0 || idx>=hatchCount || !hatches[idx].active)return 0;
    Hatch* hatch=&hatches[idx];
    if((idx==0 && roomTheme.spent) || hatch->state==HATCH_FIRED || hatch->state==HATCH_OPEN)
        return Missing(reason,cap,Tr("ALREADY USED", "本层已使用"));
    if(hiddenIn>=0)return Missing(reason,cap,Tr("LEAVE THE HIDE SPOT FIRST", "请先离开隐藏点"));
    int current=RoomThemeIsCurrent(idx),kind=hatch->kind;
    if(current) {
        RoomThemeRebuildControls();
        if(CanityRules256Active() && idx==0){
            if(Env256IsFinalContainmentFloor(currentLevel)){
                if(Env256F8UsedController()!=F8_CTRL_NONE)return Missing(reason,cap,Tr("CONTROLLER ALREADY USED","此台已使用"));
                if(EnvP5Generation() && !(hatch->state==HATCH_OPENING?openingTarget[idx]:EnvP5F8Focused()))
                    return Missing(reason,cap,Tr("AIM AT A CONTROL","请对准一处控制件"));
                return 1;
            }
            if(kind==HATCH_POWER && roomTheme.prepared!=3)
                return battery<BatteryMax()-.5f || Missing(reason,cap,Tr("BATTERY FULL / CHARGE BOTH TOWERS FOR MAP","已满电，可启动双塔揭示地图"));
            if(kind==HATCH_WARD && !roomTheme.choice)
                return WalletCanPayRun(80) || Missing(reason,cap,Tr("NEED 80 GOLD OR SELECT A SIDE POD","需80金币，或改选侧舱"));
            if(kind==HATCH_HELL){
                if(RoomThemeMadness() || Env256Covenant()!=COV_NONE)
                    return Missing(reason,cap,Tr("ALREADY SIGNED","契约已生效"));
                if(roomTheme.prepared==1 && carryGold<=0)
                    return Missing(reason,cap,Tr("GREED REQUIRES GOLD","贪婪契约需要携带金币"));
                return 1;
            }
        }
        const RoomArchetype* def=RoomArchetypeGet(kind);
        if(!def)return 0;
        if(!(kind==HATCH_STORAGE && RoomLayoutVersion(roomSeedUsed)==ROOM_LAYOUT_LEGACY) && (roomTheme.prepared&def->preparationMask)!=def->preparationMask) {
            if(CanityRules256Active()&&kind==HATCH_BRICK&&Env256SpatialGateState()->active)
                return Missing(reason,cap,EnvP5Generation()?EnvP5GateStatus():Tr("CALIBRATE BOTH SPATIAL RELAYS FIRST","请先校准双侧空间门继电器"));
            static const char* en[7]={"TUNE BOTH SOUND PIPES FIRST","AUTHORIZE THE PERCENTAGE INVESTMENT FIRST","CHARGE BOTH TOWERS FIRST","SELECT AN EXCHANGE","CALIBRATE BOTH SWAP RELAYS FIRST","CONFIRM THE IRREVERSIBLE COVENANT FIRST","WIND THE HEART AND PREPARE AN OFFERING FIRST"};
            static const char* zh[7]={"先校准两根声管","先在柜台确认比例风险投资","先给左右两座电塔充电","先选择转换方向","先校准左右两台换位装置","先确认本局不可撤销的契约","先为心脏上弦并准备投掷物"};
            return Missing(reason,cap,g_lang==LANG_ZH?zh[kind]:en[kind]);
        }
    }
    char need[144];need[0]=0;
    switch(kind) {
    case HATCH_BOILER: {
        float boilerBat = CanityRules256Active() ? 15.0f : 20.0f; /* 9.2: 20 -> 15 */
        if(battery>=boilerBat)return 1;
        snprintf(need,sizeof(need),Tr("NEED %.0f BATTERY; HAVE %.2f", "需要%.0f电量，当前%.2f"),(double)boilerBat,battery);break;
    }
    case HATCH_STORAGE:case HATCH_HELL:
        if(kind==HATCH_STORAGE) {
            int eligible=0;
            for(int c=0;c<containerCount;c++)if(RoomThemeVaultChest(c) && !containers[c].searched)eligible++;
            if(!eligible)return Missing(reason,cap,Tr("NO UNOPENED VAULT CHESTS / NO FEE CHARGED", "没有可投资的未开密库箱，不会收费"));
        }
        if(kind==HATCH_HELL && RoomThemeMadness())return Missing(reason,cap,Tr("COVENANT ALREADY ACTIVE THIS RUN", "本局已签订契约"));
        {
            int cost=RoomThemeGoldCost(kind,carryGold);
            if(WalletCanPayRun(cost))return 1;
            snprintf(need,sizeof(need),Tr("NEED %d RUN GOLD; HAVE %d", "需要%d局内金币，当前%d"),cost,carryGold);break;
        }
    case HATCH_POWER:
        if(battery>=25)return 1;
        snprintf(need,sizeof(need),Tr("NEED 25 BATTERY; HAVE %.2f", "需要25电量，当前%.2f"),battery);break;
    case HATCH_WARD:
        if(current && !roomTheme.choice)return Missing(reason,cap,Tr("SELECT LEFT: BATTERY TO SANITY / RIGHT: SANITY TO BATTERY", "左侧选电量换理智，右侧选理智换电量"));
        if((!current || roomTheme.choice==1) && battery>=20 && sanity<SanityMax()-1)return 1;
        if((!current || roomTheme.choice==2) && sanity>=25 && battery<BatteryMax()-1)return 1;
        return Missing(reason,cap,Tr("SELECTED EXCHANGE NEEDS RESOURCES AND RECOVERY SPACE", "所选转换需要足够资源和恢复空间"));
    case HATCH_BRICK:
        if (CanityRules256Active() && Env256SpatialGateState()->active) {
            if(EnvP5Generation())return EnvP5GateReady(posX,posY,reason,cap);
            if (Env256SpatialGateState()->usesLeft > 0 && (Env256SpatialGateState()->unlocked || stamina >= 25.0f))
                return 1;
            return Missing(reason, cap, Tr("NEED 25 STAMINA FOR TWO-WAY SPATIAL GATE", "双向空间门需要25体力激活"));
        }
        if(stamina>=40){
            if(hatch->state==HATCH_OPENING){
                if(SwapCandidate(openingTarget[idx]))return 1;
                return Missing(reason,cap,Tr("SWAP TARGET LOST. TRY AGAIN.","换位目标已离开范围，请重试。"));
            }
            if(RoomThemeSwapTarget()>=0)return 1;
        }
        return Missing(reason,cap,Tr("NEED 40 STAMINA AND A SAFE TARGET 6-28 CELLS AWAY", "需要40体力和六至二十八格内的安全换位目标"));
    case HATCH_FLESH:
        if(FleshOffering(hatch->state==HATCH_OPENING?openingTarget[idx]:throwSelected))return 1;
        return Missing(reason,cap,Tr("SELECT A THROWABLE TO OFFER","请选择要献出的投掷物"));
    default:return 0;
    }
    return Missing(reason,cap,need);
}
int RoomThemeActivate(int idx) {
    if(!RoomThemeCanActivate(idx,NULL,0) || hatches[idx].state!=HATCH_OPENING)return 0;
    Hatch* hatch=&hatches[idx];int current=RoomThemeIsCurrent(idx);
    /* Side relays only select. Commit once on completion of the centre animation. */
    if(CanityRules256Active() && current && idx==0){
        const unsigned mask=roomTheme.prepared;
        const char *receipt=NULL;
        if(Env256IsFinalContainmentFloor(currentLevel)){
            char why[160];
            EnvF8ControlKind mode=mask==1?F8_CTRL_LURE:mask==2?F8_CTRL_LOCKDOWN:F8_CTRL_POWER;
            if(EnvP5Generation())mode=(EnvF8ControlKind)openingTarget[idx];
            if(!Env256F8TriggerController(mode,why,sizeof why)){
                RoomThemeNotify(why);return 0;
            }
            receipt=mode==F8_CTRL_POWER?Tr("POWER RESTORED / 30s","应急供电 30秒"):
                mode==F8_CTRL_LURE?Tr("REMOTE SIREN / 25s","远端警报 25秒"):Tr("SIDE LANE SEALED / 12s","侧道封锁 12秒");
        }else if(hatch->kind==HATCH_POWER && mask!=3){
            float before=battery;
            if(!Env256F3ChooseCrankOption())return 0;
            char msg[96];
            snprintf(msg,sizeof msg,Tr("CRANK / +%.1f BATTERY","手摇供电 / 电量 +%.1f"),(double)(battery-before));
            RoomThemeNotify(msg);return 1;
        }else if(hatch->kind==HATCH_WARD && !roomTheme.choice){
            if(!Env256F4EmergencyStabilize())return 0;
            RoomThemeStartEvent(HATCH_WARD,30);
            RoomThemeNotify(Tr("STABLE / DRAIN -20% FOR 30s","应急稳定 / 30秒内自然流失降低20%"));return 1;
        }else if(hatch->kind==HATCH_HELL){
            EnvMadnessCovenant cov=mask==1?COV_GREED:mask==2?COV_DARK:COV_PREY;
            if(cov==COV_GREED && !WalletSpendRun(RoomThemeGoldCost(HATCH_HELL,carryGold)))return 0;
            Env256SetCovenant(cov);
            MakeNoise(hatch->x,hatch->y,24);
            receipt=cov==COV_GREED?Tr("SIGNED / GREED","已签订 / 贪婪"):
                cov==COV_DARK?Tr("SIGNED / DARK","已签订 / 黑暗"):Tr("SIGNED / PREY","已签订 / 猎物");
        }
        if(receipt){
            HatchSetState(idx,HATCH_FIRED);roomTheme.spent=1;roomTheme.timer=.8f;
            RoomThemeNotify(receipt);return 1;
        }
    }
    switch(hatch->kind) {
    case HATCH_BOILER:
        battery -= CanityRules256Active() ? 15.0f : 20.0f;
        RoomThemeStartEvent(0,45);SoundFixturePulse(SK_WELL,roomTheme.landmarkX,roomTheme.landmarkY);break;
    case HATCH_STORAGE: {
        int stake=RoomThemeGoldCost(hatch->kind,carryGold);
        if(!WalletCanPayRun(stake))return 0;
        if(!RoomThemeVaultPrepare(stake,dailyMode ? (unsigned)DailyCandidateLootRandom() : RunRngNext()))return 0;
        if(!WalletSpendRun(stake))return 0;
        RoomThemeStartEvent(1,75);MakeNoise(hatch->x,hatch->y,18);break;
    }
    case HATCH_POWER: {
        float powerSec = CanityRules256Active() ? 40.0f : 35.0f; /* 9.4: 35 -> 40s, first 15s free minimap */
        battery-=25;hatchLightsT=powerSec;RoomThemeStartEvent(2,powerSec);
        if(SkillOwned(SK_SHORTCUTJR) && SaveEvolutionCanPersist())ToolReceive(TOOL_PRISM);
        MakeNoise(hatch->x,hatch->y,32);break;
    }
    case HATCH_WARD: {
        int direction=current?roomTheme.choice:
            ((sanity/SanityMax()<battery/fmaxf(1,BatteryMax()) && battery>=20)?1:2);
        if(!current && direction==2 && (sanity<25 || battery>=BatteryMax()-1))direction=1;
        if(direction==1){battery-=20;sanity=fminf(SanityMax(),sanity+35);}
        else {sanity-=20;battery=fminf((float)BatteryMax(),battery+50);}
        RoomThemeStartEvent(3,4);break;
    }
    case HATCH_BRICK: {
        if (CanityRules256Active() && Env256SpatialGateState()->active) {
            if (!Env256SpatialGateTrigger(posX, posY, NULL, 0)) return 0;
            if(EnvP5Generation()){HatchSetState(idx,HATCH_SEALED);return 1;}
            RoomThemeStartEvent(4, 12);
            break;
        }
        int best=openingTarget[idx];if(!SwapCandidate(best))return 0;
        Monster* actor=&monHunters[best];float oldX=posX,oldY=posY;
        posX=actor->x;posY=actor->y;actor->x=oldX;actor->y=oldY;
        actor->stun=fmaxf(actor->stun,5.0f);actor->pathLen=actor->pathIdx=0;actor->repath=0;
        PlayerSpendStamina(40);
        RoomThemeStartEvent(4,5);MakeNoise(oldX,oldY,22);break;
    }
    case HATCH_HELL:
        if(!WalletSpendRun(RoomThemeGoldCost(hatch->kind,carryGold)))return 0;
        RoomThemeSetMadness(1);MakeNoise(hatch->x,hatch->y,24);break;
    case HATCH_FLESH: {
        int offered = openingTarget[idx];
        if(!FleshOffering(offered) || !InventoryConsume(offered))return 0;
        float stall = CanityRules256Active() ? (float)Env256F7ItemStallSeconds(offered) : 20.0f;
        if (stall <= 0.0f) stall = 10.0f;
        MonsterStunAll(stall);RoomThemeStartEvent(6,stall);break;
    }
    default:return 0;
    }
    /* Commit the persisted terminal state before returning to any caller. */
    HatchSetState(idx,HATCH_FIRED);roomTheme.spent=1;roomTheme.timer=.8f;
    AudioPlayWorld(hatch->kind==HATCH_HELL?SFX_IMPACT:SFX_POWER,hatch->x,hatch->y,.55f,18,3);
    RoomThemeNotify(hatch->kind==HATCH_POWER?
        (CanityRules256Active()
            ? Tr("FLOOR REVEALED FOR 40s / BEACON ROUTE FOR 15s","全层已揭示40秒，路线引导15秒")
            : Tr("FLOOR REVEALED FOR 35s / BEACON ROUTE","全层已揭示35秒，路线引导")):
        Tr("ACTIVATED / ONCE PER FLOOR","装置已生效，本层不可重复使用"));
    uiDirty=1;
    return 1;
}
