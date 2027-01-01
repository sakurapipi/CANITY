#include "relics.h"
#include "combat_p6_wire.h"
#include "airlock.h"
#include "protocol.h"
#include "cart260.h"
#include "field_p4.h"
#include "vertical258.h"
#include "environment_p1_wire.h"
#include "loop_api.h"
#include "system_256.h"
#include "common.h"
#include "sound_event.h"
#include "environment_256.h"
#include "environment_effects_p1.h"
#include "mimic.h"
#include "echo_marks.h"
#include "config_256.h"
#include "barrier_view.h"
#include "predatory_256.h"
#include "tactical_256.h"
#include "phase.h"
#include "item_effects.h"
#include "tactical_tools.h"
#include "spatial_anchor.h"
#include "room_theme.h"
#include "room_archetype.h"
#include "cell_meta.h"
#include "map_rooms.h"
#include "hatch.h"
#include "wallet.h"
#include "player_tick.h"
#include "player_api.h"
#include "world_api.h"
#include "entity.h"
#include "state.h"
#include "campaign.h"
#include "daily.h"
#include "spider.h"
#include "neutral.h"
#include "warden.h"
#include "mimic.h"
#include "audio.h"
#include "lang.h"

/* ================================================================== */
/* 10.4 Structured 194-asset registry (honest reuse + procedural new) */
/* ================================================================== */
static const EnvAssetGroup kAssetGroups[ENV_ASSET_GROUP_COUNT] = {
    { "Wall Architecture",       "墙体建筑",       24, 14, 10 },
    { "Beams & Brackets",        "梁柱支架连接",   18,  8, 10 },
    { "Pipes & Cables",          "管道电缆",       16,  6, 10 },
    { "Lighting & Electrical",   "灯具电气",       14,  8,  6 },
    { "Furniture & Shelving",    "家具货架",       16,  8,  8 },
    { "Searchable Containers",   "搜索容器",       12,  7,  5 },
    { "Hide Spots",              "藏身点",          8,  4,  4 },
    { "Interactive Mechanisms",  "交互机关",       18,  5, 13 },
    { "Core Facility Devices",   "核心装置",        7,  7,  0 },
    { "Large Theme Machinery",   "主题大型设备",   21, 14,  7 },
    { "Bio & Anomalous Forms",   "生物与异常结构", 16,  8,  8 },
    { "Floor Clutter & Grates",  "地面杂物",       24, 12, 12 }
};

/* ================================================================== */
/* Runtime state (pure runtime; never breaks SaveBlob ABI)            */
/* ================================================================== */
typedef struct {
    int   isFinalFloor;
    float f4StabilizeT;
    int   f3CrankUsed;

    EnvSpatialGate gate;
    float gateBlockedPulse;
    int gateBlockedEnd;

    EnvMadnessCovenant covenant; /* Persists across floors within the same run */
    float madnessHallucinationCd;

    EnvF8ControlKind f8Used;
    float f8Timer;
    float f8LureX, f8LureY, f8LurePulseT;
    float f8LockX, f8LockY;
    int   f8LockActive;

    /* 10.1 Hide animation timer (0.63s enter / 0.30s emergency exit; never delays protection) */
    float hideAnimT;
    float hideAnimDur;

    /* 10.3 World interactive objects */
    EnvWorldObject objs[ENV_WORLD_OBJ_MAX];
    int objCount;
    float cartStun[9];
    int previewFloor;
} Env256Runtime;

static Env256Runtime s_e;
/* Run-scoped generation epoch, not the base labyrinth ABI. Frozen P4 carries
   restore bit-clear. Persist epoch with every generated fixture instance. */
static int p5Legacy;
void EnvP5RestoreOldGeneration(void){p5Legacy=1;}
int EnvP5Generation(void){return s_e.previewFloor&&!p5Legacy&&!trainingMode&&!dailyMode&&!campaignMode&&!protocolRun.story;}
static unsigned p5OlderMask(void);

static void p1Invalidate(void);
static int p1InteractionSight(const EnvWorldObject *o,float x,float y);

/* A failed collapse must put movable shelves, cart tracks and switches
   back on the same cells as the restored cables. This copy stays in RAM. */
static Env256Runtime preCollapse;
static void p4Reset(void);
static void p4Snapshot(void);
static void p4Restore(void);
static void p4CartStart(EnvWorldObject *o);
static void p4CartMove(EnvWorldObject *o);
static void p4CartStop(void);
static void p4Commit(int i,int cost);
static unsigned p4PreviousMask(void);
void Env256TakeCollapseSnapshot(void){preCollapse=s_e;p4Snapshot();}
void Env256RestoreCollapseSnapshot(void){s_e=preCollapse;p4Restore();p1Invalidate();}

void Env256ResetFloor(void) {
    EnvP1EffectsReset();
    EnvMadnessCovenant keepCov = s_e.covenant;
    memset(&s_e, 0, sizeof s_e);p1Invalidate();
    s_e.covenant = keepCov;
    s_e.madnessHallucinationCd = 18.0f;
}

void Env256ResetRun(void) {
    p5Legacy=0;
    p4Reset();
    EnvP1EffectsReset();
    memset(&s_e, 0, sizeof s_e);p1Invalidate();
    s_e.madnessHallucinationCd = 18.0f;
}

/* ================================================================== */
/* 9.1 Five-stage facility lifecycle                                  */
/* ================================================================== */
EnvFacilityStage Env256FacilityStage(void) {
    if (!roomTheme.active || hatchCount <= 0) return ENV_STAGE_DORMANT;
    if (hatches[0].state == HATCH_OPENING) return ENV_STAGE_STARTING;
    if (roomTheme.spent || hatches[0].state == HATCH_FIRED) {
        if ((RoomThemeEventKind() == roomTheme.theme && RoomThemeEventRemaining() > 0.0f) ||
            (s_e.isFinalFloor && s_e.f8Timer > 0.0f))
            return ENV_STAGE_RUNNING;
        return ENV_STAGE_EXHAUSTED;
    }
    const RoomArchetype *def = RoomArchetypeGet(roomTheme.theme);
    if (def && roomTheme.prepared &&
        (roomTheme.prepared & def->preparationMask) == def->preparationMask)
        return ENV_STAGE_PREPARED;
    return ENV_STAGE_DORMANT;
}

int Env256IsFinalContainmentFloor(int level) {
    return CanityRules256Active() && !campaignMode && !dailyMode && !isEndlessRun && level == 8;
}

/* ================================================================== */
/* 9.4 F3 Option B: 4s crank -> up to +65 battery (0 if full)         */
/* ================================================================== */
int Env256F3ChooseCrankOption(void) {
    if (s_e.f3CrankUsed || roomTheme.spent) return 0;
    if (battery >= (float)BatteryMax() - 0.5f) return 0; /* Full battery never consumes */
    float before = battery;
    battery = fminf((float)BatteryMax(), battery + 65.0f);
    if (battery <= before + 0.01f) return 0;
    s_e.f3CrankUsed = 1;
    roomTheme.spent = 1;
    if (hatchCount > 0) HatchSetState(0, HATCH_FIRED);
    MakeNoise(roomTheme.landmarkX, roomTheme.landmarkY, 14.0f);
    AudioPlayWorld(SFX_CRANK, roomTheme.landmarkX, roomTheme.landmarkY, 0.50f, 14.0f, 2);
    return 1;
}

/* ================================================================== */
/* 9.5 F4 Option 3: Emergency Stabilize (+45 sanity, 30s -20% drain)  */
/* ================================================================== */
int Env256F4EmergencyStabilize(void) {
    if (roomTheme.spent) return 0;
    if (sanity >= SanityMax() - 0.5f && s_e.f4StabilizeT > 0.0f) return 0;
    /* No extra med-inventory system added (9.5): clear 80 run-gold fee. */
    if (!WalletSpendRun(80)) return 0;
    sanity = fminf(SanityMax(), sanity + 45.0f);
    s_e.f4StabilizeT = 30.0f; /* Non-stacking 30s -20% natural drain */
    roomTheme.spent = 1;
    if (hatchCount > 0) HatchSetState(0, HATCH_FIRED);
    AudioPlayWorld(SFX_POWER, roomTheme.landmarkX, roomTheme.landmarkY, 0.50f, 12.0f, 1);
    return 1;
}
float Env256F4SanityDrainMul(void) {
    return (CanityRules256Active() && s_e.f4StabilizeT > 0.0f) ? 0.80f : 1.00f;
}
float Env256F4StabilizeRemaining(void) { return s_e.f4StabilizeT; }

/* ================================================================== */
/* 9.6 F5 Fixed two-way spatial corridor gate (16..40 cells)          */
/* ================================================================== */
static int FractureSocketSafe(float wx,float wy){
    int x=(int)wx,y=(int)wy;
    if(x<1||y<1||x>=MAP_WIDTH-1||y>=MAP_HEIGHT-1||worldMap[y][x]||
       AirReserved(x,y)||VerticalReserved(x,y)||VerticalStair(x,y)||VHAperture(x,y)||
       Blocked(wx,wy)||!SpotClear(wx,wy,.8f,0,-1))return 0;
    const CellMeta *cell=CellMetaAt(x,y);
    if(cell->roomId||(cell->flags&CELLFLAG_ROOMWALL))return 0;
    return Dist2(wx,wy,exitX,exitY)>=9.f &&
           (!breaker.active||Dist2(wx,wy,breaker.x,breaker.y)>=4.f);
}
static void BuildSpatialGateForFloor(float anchorX, float anchorY,int fracture) {
    memset(&s_e.gate, 0, sizeof s_e.gate);
    /* Pick Terminal B at 16..40 Manhattan cells away on walkable floor, never inside exit/breaker. */
    float bestX = 0.0f, bestY = 0.0f;
    int bestDist = 0;
    int ax = (int)anchorX, ay = (int)anchorY;
    for (int y = 2; y < MAP_HEIGHT - 2; y++) {
        for (int x = 2; x < MAP_WIDTH - 2; x++) {
            if (worldMap[y][x] || PropBlocksAt(x, y)) continue;
            float wx = x + 0.5f, wy = y + 0.5f;
            if(VHCompactLayout() && (AirReserved(x,y)||VHAperture(x,y)||VerticalStair(x,y)))continue;
            if(VerticalActive() && (VerticalReserved(x,y) ||
               VHDeck(x,y)!=VHDeck(ax,ay)))continue;
            if (Blocked(wx, wy)) continue;
            if(fracture && VHCompactLayout() && !FractureSocketSafe(wx,wy))continue;
            if (Dist2(wx, wy, exitX, exitY) < 9.0f) continue;
            if (breaker.active && Dist2(wx, wy, breaker.x, breaker.y) < 4.0f) continue;
            int md = abs(x - ax) + abs(y - ay);
            if (md >= 16 && md <= 40) {
                if (bestDist == 0 || abs(md - 24) < abs(bestDist - 24)) {
                    bestDist = md; bestX = wx; bestY = wy;
                }
            }
        }
    }
    if (bestDist >= 16) {
        s_e.gate.active = 1;
        s_e.gate.ax = anchorX; s_e.gate.ay = anchorY;
        s_e.gate.bx = bestX;   s_e.gate.by = bestY;
        s_e.gate.gridDist = bestDist;
        s_e.gate.usesLeft = 2;
    }
}

/* New external stations reserve the real spawn's approach. A fracture
   anomaly may not materialize its terminal on that corridor. Find a legal
   same-deck reachable pair in deterministic BFS order; avoid theme walls,
   shafts, stairs, objective faces and normal interactable footprints.
   Retained layouts keep the existing anchor convention. */
static void BuildFractureGate(void){
    if(!VHCompactLayout()){BuildSpatialGateForFloor(posX,posY,0);return;}
    int sx=(int)posX,sy=(int)posY,deck=VHDeck(sx,sy);
    if(sx<1||sy<1||sx>=MAP_WIDTH-1||sy>=MAP_HEIGHT-1)return;
    const int dx[]={1,-1,0,0},dy[]={0,0,1,-1};
    unsigned char seen[MAP_HEIGHT][MAP_WIDTH]={{0}};
    int q[MAP_WIDTH*MAP_HEIGHT],head=0,tail=1;q[0]=sy*MAP_WIDTH+sx;seen[sy][sx]=1;
    while(head<tail){
        int v=q[head++],x=v%MAP_WIDTH,y=v/MAP_WIDTH;
        float wx=x+.5f,wy=y+.5f;
        if(FractureSocketSafe(wx,wy)){
            BuildSpatialGateForFloor(wx,wy,1);
            if(s_e.gate.active)return;
        }
        for(int k=0;k<4;k++){
            int a=x+dx[k],b=y+dy[k];
            if(a<1||b<1||a>=MAP_WIDTH-1||b>=MAP_HEIGHT-1||seen[b][a]||
               worldMap[b][a]||VHDeck(a,b)!=deck||VerticalStair(a,b)||VHAperture(a,b)||
               Blocked(a+.5f,b+.5f)||Env256MovementSegmentBlocked(wx,wy,a+.5f,b+.5f))continue;
            seen[b][a]=1;q[tail++]=b*MAP_WIDTH+a;
        }
    }
}
const EnvSpatialGate *Env256SpatialGateState(void) { return &s_e.gate; }

static int DestinationSafe(float x, float y,int departingScavenger) {
    if (Blocked(x, y)) return 0;
    /* Refuse teleport if an active monster occupies the arrival pad (<= 0.9 cells). */
    for (int i = 0; i < MON_HUNTER_MAX; i++)
        if (monHunters[i].active && Dist2(x, y, monHunters[i].x, monHunters[i].y) <= 0.81f) return 0;
    for (int i = 0; i < LIGHTBEAST_MAX; i++)
        if (lightBeasts[i].active && Dist2(x, y, lightBeasts[i].x, lightBeasts[i].y) <= 0.81f) return 0;
    if (WardenActive() && Dist2(x, y, WardenX(), WardenY()) <= 0.81f) return 0;
    if (!departingScavenger && ScavengerActive() && Dist2(x, y, ScavengerX(), ScavengerY()) <= 0.81f) return 0;
    return 1;
}

int Env256SpatialGateDestinationSafe(float x,float y){
    if(!DestinationSafe(x,y,0))return 0;
    if (SpiderActive() && Dist2(x,y,SpiderX(),SpiderY())<=.81f) return 0;
    if (CollectorActive() && Dist2(x,y,CollectorX(),CollectorY())<=.81f) return 0;
    for(int i=0;i<mimicCount;i++)
        if(mimics[i].state==MIM_ANGRY && Dist2(x,y,mimics[i].x,mimics[i].y)<=.81f)return 0;
    for(int i=0;i<NeutralCount();i++)
        if(Dist2(x,y,NeutralX(i),NeutralY(i))<=.81f)return 0;
    if(parasite.active&&Dist2(x,y,parasite.x,parasite.y)<=.81f)return 0;
    return 1;
}

int EnvP5BlockedGateEnd(void){return s_e.gateBlockedPulse>0?s_e.gateBlockedEnd:0;}
float EnvP5GateBlockedPulse(void){return s_e.gateBlockedPulse;}
const char *EnvP5GateStatus(void){
    const EnvSpatialGate *g=&s_e.gate;static char info[196];
    if(!g->active)return "";
    if(!g->unlocked&&(roomTheme.prepared&3u)!=3u){
        const int mask=roomTheme.prepared&3;
        const char *side=!(mask&1)?Tr("LEFT","左"):Tr("RIGHT","右");
        snprintf(info,sizeof info,Tr("CALIBRATE %s RELAY / %d/2","校准%s继电器 / %d/2"),side,!!mask);
    }else if(s_e.gateBlockedPulse>0)return Tr("DESTINATION BLOCKED / TRY AGAIN","落点受阻，稍后再试");
    else if(g->castT>0)snprintf(info,sizeof info,Tr("TRANSFER / %.1fs","正在传送 / %.1f秒"),g->castT);
    else if(g->cooldown>0)snprintf(info,sizeof info,Tr("COOLING / %.1fs","冷却 / %.1f秒"),g->cooldown);
    else snprintf(info,sizeof info,Tr("TWO-WAY GATE / %d LEFT / %.1fs + %d STAMINA","双向空间门 / 剩余%d次 / %.1f秒 + %d体力"),
         g->usesLeft,1.2,g->unlocked?0:25);
    return info;
}
static int gateRequest(float px,float py,char *reason,int cap,int commit) {
    if (reason && cap > 0) reason[0] = 0;
    if (!s_e.gate.active) {
        if (reason && cap > 0) snprintf(reason, (size_t)cap, "%s", Tr("GATE INACTIVE", "空间门未激活"));
        return 0;
    }
    if(EnvP5Generation() && !s_e.gate.unlocked && roomTheme.active &&
       roomTheme.theme==HATCH_BRICK && RoomThemeIsCurrent(0) && (roomTheme.prepared&3u)!=3u){
        if(reason&&cap>0)snprintf(reason,(size_t)cap,"%s",EnvP5GateStatus());
        return 0;
    }
    if(s_e.gate.castT>0){
        if(reason && cap>0)snprintf(reason,(size_t)cap,"%s",Tr("TRANSFER IN PROGRESS","正在传送"));
        return 0;
    }
    if (s_e.gate.usesLeft <= 0) {
        if (reason && cap > 0) snprintf(reason, (size_t)cap, "%s", Tr("GATE DEPLETED", "空间门已耗尽"));
        return 0;
    }
    if (s_e.gate.cooldown > 0.0f) {
        if (reason && cap > 0) snprintf(reason, (size_t)cap, Tr("GATE COOLDOWN %.1fs", "空间门冷却 %.1f秒"), (double)s_e.gate.cooldown);
        return 0;
    }
    int nearA = Dist2(px, py, s_e.gate.ax, s_e.gate.ay) <= 6.25f;
    int nearB = Dist2(px, py, s_e.gate.bx, s_e.gate.by) <= 6.25f;
    if(nearA && !HasLOS(px,py,s_e.gate.ax,s_e.gate.ay))nearA=0;
    if(nearB && !HasLOS(px,py,s_e.gate.bx,s_e.gate.by))nearB=0;
    if (!nearA && !nearB) {
        if (reason && cap > 0) snprintf(reason, (size_t)cap, "%s", Tr("STEP CLOSER TO GATE", "请靠近空间门"));
        return 0;
    }
    if (!s_e.gate.unlocked) {
        if (stamina < 25.0f) {
            if (reason && cap > 0) snprintf(reason, (size_t)cap, "%s", Tr("NEED 25 STAMINA", "需要25点体力激活"));
            return 0;
        }
    }
    float destX = nearA ? s_e.gate.bx : s_e.gate.ax;
    float destY = nearA ? s_e.gate.by : s_e.gate.ay;
    if (!Env256SpatialGateDestinationSafe(destX, destY)) {
        if(EnvP5Generation()&&commit){s_e.gateBlockedPulse=3.f;s_e.gateBlockedEnd=nearA?2:1;}
        /* 9.6: destination occupied -> refuse without consuming a use! */
        if (reason && cap > 0) snprintf(reason, (size_t)cap, "%s", Tr("ARRIVAL OCCUPIED - NO CHARGE USED", "落点被占，未消耗次数"));
        return 0;
    }
    if(!commit)return 1;
    if (!s_e.gate.unlocked && !EnvP5Generation()) {
        PlayerSpendStamina(25.0f);
        s_e.gate.unlocked = 1;
    }
    s_e.gate.castT = 1.2f;
    s_e.gate.castFromB = nearB ? 1 : 0;
    MakeNoise(px, py, 20.0f);
    AudioPlayWorld(SFX_GATE, px, py, 0.72f, 20.0f, 3);
    return 1;
}

/* ================================================================== */
int EnvP5GateReady(float x,float y,char *reason,int cap){return gateRequest(x,y,reason,cap,0);}
int Env256SpatialGateTrigger(float x,float y,char *reason,int cap){return gateRequest(x,y,reason,cap,1);}

/* 9.7 F6 Three-way Madness Covenant                                  */
/* ================================================================== */
void Env256SetCovenant(EnvMadnessCovenant cov) {
    if (s_e.covenant != COV_NONE) return; /* Irreversible once signed this run */
    if (cov >= COV_GREED && cov <= COV_PREY) s_e.covenant = cov;
}
EnvMadnessCovenant Env256Covenant(void) { return s_e.covenant; }
float Env256CovenantNoiseMul(void)        { return (CanityRules256Active() && s_e.covenant == COV_GREED) ? 1.30f : 1.00f; }
float Env256CovenantCrateGoldMul(void)    { return (CanityRules256Active() && s_e.covenant == COV_GREED) ? 1.40f : 1.00f; }
float Env256CovenantFlashDrainMul(void)   { return (CanityRules256Active() && s_e.covenant == COV_DARK)  ? 1.30f : 1.00f; }
float Env256CovenantSanityDrainMul(void)  { return (CanityRules256Active() && s_e.covenant == COV_DARK)  ? 0.75f : 1.00f; }
float Env256CovenantMonsterSearchMul(void){ return (CanityRules256Active() && s_e.covenant == COV_PREY)  ? 1.20f : 1.00f; }
float Env256CovenantRewardMul(void)       { return (CanityRules256Active() && s_e.covenant == COV_PREY)  ? 1.35f : 1.00f; }

/* ================================================================== */
/* 9.8 F7 Borrowed Heart: 10/15/20s tiers, no Phase Beacon, BPM       */
/* ================================================================== */
int Env256F7ItemStallSeconds(int itemSlot) {
    if (itemSlot == 6) return 0; /* 9.8: Phase Beacon forbidden */
    if (itemSlot == 0 || itemSlot == 1) return 10; /* Flare / Sling */
    if (itemSlot == 2 || itemSlot == 3 || itemSlot == 7) return 15; /* Smoke / Glue / Dampener */
    if (itemSlot >= 4 && itemSlot < ITEM_SLOT_COUNT) return 20; /* Decoy, Echo & other legal specialists */
    return 0;
}

int Env256F7HeartBpm(void) {
    if (RoomThemeEventKind() == HATCH_FLESH && RoomThemeEventRemaining() > 0.0f) {
        if (RoomThemeEventRemaining() <= 3.0f) return 100; /* Final 3s warning */
        return 72;
    }
    EnvFacilityStage st = Env256FacilityStage();
    if (st == ENV_STAGE_PREPARED || st == ENV_STAGE_STARTING) return 72;
    if (roomTheme.active && Dist2(posX, posY, roomTheme.landmarkX, roomTheme.landmarkY) < 36.0f) return 54;
    return 36;
}

/* ================================================================== */
/* 9.9 F8 Final Containment Sector three-way controller               */
/* ================================================================== */
int Env256F8TriggerController(EnvF8ControlKind kind, char *reason, int cap) {
    if (reason && cap > 0) reason[0] = 0;
    if (!s_e.isFinalFloor) {
        if (reason && cap > 0) snprintf(reason, (size_t)cap, "%s", Tr("ONLY IN F8 CONTAINMENT", "仅最终收容区可用"));
        return 0;
    }
    if (s_e.f8Used != F8_CTRL_NONE) {
        if (reason && cap > 0) snprintf(reason, (size_t)cap, "%s", Tr("F8 CONTROLLER ALREADY USED", "终局控制器每层仅限一次"));
        return 0;
    }
    if (kind == F8_CTRL_POWER) {
        s_e.f8Used = F8_CTRL_POWER;
        s_e.f8Timer = 30.0f;
        hatchLightsT = fmaxf(hatchLightsT, 30.0f);
        RoomThemeStartEvent(HATCH_POWER, 30.0f);
        AudioPlayWorld(SFX_POWER, posX, posY, 0.70f, 18.0f, 2);
        return 1;
    }
    if (kind == F8_CTRL_LURE) {
        s_e.f8Used = F8_CTRL_LURE;
        s_e.f8Timer = 25.0f;
        s_e.f8LureX = roomTheme.active ? roomTheme.landmarkX : exitX;
        s_e.f8LureY = roomTheme.active ? roomTheme.landmarkY : exitY;
        /* Route the siren to a remote speaker, away from the operator. */
        float farthestD2=0;
        for(int i=0;i<s_e.objCount;i++){
            const EnvWorldObject *speaker=&s_e.objs[i];
            float d=Dist2(posX,posY,speaker->x,speaker->y);
            if(speaker->active && d>farthestD2 && Dist2(exitX,exitY,speaker->x,speaker->y)>16){
                farthestD2=d;s_e.f8LureX=speaker->x;s_e.f8LureY=speaker->y;
            }
        }
        s_e.f8LurePulseT = 1.0f;
        SoundFixturePulse(SK_REMOTE,s_e.f8LureX,s_e.f8LureY);
        AudioPlayWorld(SFX_ECHO, s_e.f8LureX, s_e.f8LureY, 0.80f, 30.0f, 3);
        return 1;
    }
    if (kind == F8_CTRL_LOCKDOWN) {
        /* Choose a bypassable side-lane cell (>= 2 open neighbours, away from exit/breaker). */
        float lx = 0.0f, ly = 0.0f;
        int found = 0;
        for (int y = 2; y < MAP_HEIGHT - 2 && !found; y++) {
            for (int x = 2; x < MAP_WIDTH - 2 && !found; x++) {
                float wx = x + 0.5f, wy = y + 0.5f;
                if(VerticalActive() && (VerticalReserved(x,y) ||
                   VHDeck(x,y)!=VHDeck((int)posX,(int)posY)))continue;
                if (worldMap[y][x] || !Pred256CellSafeForHazard(wx, wy)) continue;
                if (Dist2(wx, wy, posX, posY) < 4.0f || Dist2(wx, wy, posX, posY) > 100.0f) continue;
                int openN = (!worldMap[y][x+1]) + (!worldMap[y][x-1]) + (!worldMap[y+1][x]) + (!worldMap[y-1][x]);
                /* A clear ring connects every adjacent lane without crossing the seal. */
                int ring=1;
                for(int j=-1;j<=1;j++)for(int k=-1;k<=1;k++)
                    if((j||k)&&Blocked(wx+j,wy+k))ring=0;
                if (openN >= 3 && ring && SpotClear(wx,wy,1.2f,0,-1)) { lx = wx; ly = wy; found = 1; }
            }
        }
        if (!found) {
            if(reason && cap>0)snprintf(reason,(size_t)cap,"%s",Tr("NO SAFE BYPASS / SELECT ANOTHER RELAY","没有安全绕行路线，请改选其他控制器"));
            return 0;
        }
        s_e.f8Used = F8_CTRL_LOCKDOWN;
        s_e.f8Timer = 12.0f;
        s_e.f8LockX = lx; s_e.f8LockY = ly; s_e.f8LockActive = 1;
        AudioPlayWorld(SFX_GATE, lx, ly, 0.70f, 18.0f, 2);
        return 1;
    }
    return 0;
}

int Env256F8Advance(float dt,float *soundX,float *soundY){
    int pulse=0;
    /* F8 active controller timers */
    if (s_e.f8Timer > 0.0f) {
        s_e.f8Timer = fmaxf(0.0f, s_e.f8Timer - dt);
        if (s_e.f8Used == F8_CTRL_LURE && s_e.f8Timer > 0.0f) {
            s_e.f8LurePulseT -= dt;
            if (s_e.f8LurePulseT <= 0.0f) {
                s_e.f8LurePulseT = 2.5f;
                if(soundX && soundY){*soundX=s_e.f8LureX;*soundY=s_e.f8LureY; pulse=1;}
                SoundFixturePulse(SK_REMOTE,s_e.f8LureX,s_e.f8LureY);
                AudioPlayWorld(SFX_ECHO,s_e.f8LureX,s_e.f8LureY,.62f,30.f,2);
            }
        }
        if (s_e.f8Timer <= 0.0f) s_e.f8LockActive = 0;
    }

    return pulse;
}
EnvF8ControlKind Env256F8UsedController(void) { return s_e.f8Used; }
int Env256SealPosition(float *x,float *y){
    if(!s_e.f8LockActive || s_e.f8Timer<=0)return 0;
    *x=s_e.f8LockX;*y=s_e.f8LockY;return 1;
}
float Env256F8Remaining(void) { return s_e.f8Timer; }
int Env256F8SideLaneBlockedAt(float x, float y) {
    return s_e.f8LockActive && s_e.f8Timer > 0.0f && Dist2(x, y, s_e.f8LockX, s_e.f8LockY) < 0.64f;
}

/* ================================================================== */
/* 10.1 Eight hide spot archetypes & wall-inset clearance             */
/* ================================================================== */
EnvHideArchetype Env256HideArchetypeFor(int themeId, int spotIndex) {
    switch (themeId) {
    case 5: return HIDE_ARCH_MINE_CABINET;
    case 1: return HIDE_ARCH_STORAGE_LOCKER;
    case 4: return HIDE_ARCH_POWER_BAY;
    case 3: return (spotIndex & 1) ? HIDE_ARCH_MED_BED : HIDE_ARCH_MED_ISO;
    case 0: return HIDE_ARCH_STONE_ALCOVE;
    case 2: return HIDE_ARCH_MURAL_NICHE;
    case 6: return HIDE_ARCH_FLESH_CAVITY;
    default: return (EnvHideArchetype)(spotIndex % HIDE_ARCH_COUNT);
    }
}

const char *Env256HideArchetypeName(EnvHideArchetype arch) {
    static const char *en[HIDE_ARCH_COUNT] = {
        "Wall Maintenance Cabinet", "Double Storage Locker", "Electrical Maintenance Bay",
        "Medical Isolation Cabinet", "Under Hospital Bed", "Stone Wall Alcove",
        "Mural Secret Niche", "Biological Cavity"
    };
    static const char *zh[HIDE_ARCH_COUNT] = {
        "嵌墙维修柜", "双开储物柜", "配电维护间", "医疗隔离柜",
        "病床下", "石墙暗室", "壁画暗格", "生物空腔"
    };
    if ((unsigned)arch >= HIDE_ARCH_COUNT) return "";
    return Tr(en[arch], zh[arch]);
}

int Env256WallInsetBackClear(int cx, int cy, int wallDx, int wallDy) {
    /* Verify the recess wall exists and the cell behind it is also solid so
     * embedding a cabinet never punches a hole into an adjacent corridor! */
    int wx = cx + wallDx, wy = cy + wallDy;
    int bx = cx + wallDx * 2, by = cy + wallDy * 2;
    if (wx < 0 || wy < 0 || wx >= MAP_WIDTH || wy >= MAP_HEIGHT) return 0;
    if (!worldMap[wy][wx]) return 0;
    if (bx < 0 || by < 0 || bx >= MAP_WIDTH || by >= MAP_HEIGHT) return 1; /* Outer boundary wall */
    return worldMap[by][bx] != 0;
}

int Env256HideMouth(int spot,float *mx,float *my,float *fx,float *fy) {
    if(!CanityRules256Active() || !CanityMapGenUsesAlcoves(g_c256.mapGenVersion) ||
       spot<0 || spot>=hideSpotCount || !hideSpots[spot].active)return 0;
    if(AirBooth(spot)){
        if(mx)*mx=hideSpots[spot].x;
        if(my)*my=hideSpots[spot].y+.19f;
        if(fx)*fx=0;
        if(fy)*fy=1;
        return 1;
    }
    float hx=hideSpots[spot].x,hy=hideSpots[spot].y,ax,ay,dx,dy;
    const SpatialAnchor *a=SpatialAnchorFind(ANCHOR_HIDESPOT,spot);
    if(a && Dist2(a->x,a->y,hx,hy)<.0001f){
        if(!a->recess)return 0;
        ax=a->approachX;ay=a->approachY;
        float n=hypotf(ax-hx,ay-hy);
        if(n<.1f)return 0;
        dx=(ax-hx)/n;dy=(ay-hy)/n;
    }else if(!SpatialAlcoveGeometryAt(hx,hy,&dx,&dy,&ax,&ay))return 0;
    if(mx)*mx=ax;
    if(my)*my=ay;
    if(fx)*fx=dx;
    if(fy)*fy=dy;
    return 1;
}
float Env256HideYawDelta(int spot,float current,float delta){
    float x,y;
    if(!Env256HideMouth(spot,NULL,NULL,&x,&y))return delta;
    const float limit=.95993109f, tau=6.28318531f;
    float offset=remainderf(current-atan2f(y,x),tau);
    return fmaxf(-limit,fminf(limit,offset+delta))-offset;
}
/* Trace the player footprint from the cabinet's corridor mouth. Checking
 * only the final point could hop a chair or the end of a shutter. */
static int HideExitLane(float ax,float ay,float tx,float ty){
    int steps=1+(int)ceilf(8.f*hypotf(tx-ax,ty-ay));
    for(int j=0;j<=steps;j++){
        float u=(float)j/(float)steps;
        if(Blocked(ax+(tx-ax)*u,ay+(ty-ay)*u))return 0;
    }
    return !Env256MovementSegmentBlocked(ax,ay,tx,ty);
}
static int FindHideExit(int spotIndex,float *outX,float *outY,int emergency) {
    if (spotIndex < 0 || spotIndex >= hideSpotCount) return 0;
    const float hx=hideSpots[spotIndex].x,hy=hideSpots[spotIndex].y;
    if(AirBooth(spotIndex)){
        if(Blocked(hx,hy+.88f))return 0;
        if(outX)*outX=hx;
        if(outY)*outY=hy+.88f;
        return 1;
    }
    float fx=0,fy=0,ax=0,ay=0;
    int alcove=Env256HideMouth(spotIndex,&ax,&ay,&fx,&fy);
    if(alcove) {
        /* First normal exit is the actual corridor outside the alcove. If
           that landing is occupied, try nearby accessible space through
           this same opening. Never teleport into the neighbouring corridor. */
        const float offsets[][2]={{0,0},{0,.42f},{0,-.42f},{.42f,0},
                                   {.42f,.42f},{.42f,-.42f},{-.34f,0},
                                   {1,0},{0,1},{0,-1},{1,1},{1,-1},{1.6f,0},{0,1.6f},{0,-1.6f}};
        for(int i=0;i<(emergency?(int)(sizeof offsets/sizeof offsets[0]):7);i++){
            float tx=ax+fx*offsets[i][0]-fy*offsets[i][1];
            float ty=ay+fy*offsets[i][0]+fx*offsets[i][1];
            int occupied=(SpiderActive() && Dist2(tx,ty,SpiderX(),SpiderY())<.81f) ||
                (CollectorActive() && Dist2(tx,ty,CollectorX(),CollectorY())<.81f);
            for(int m=0;m<mimicCount && !occupied;m++)if(mimics[m].state==MIM_ANGRY &&
                Dist2(tx,ty,mimics[m].x,mimics[m].y)<.81f)occupied=1;
            if(!occupied && !Env256CellBlockedByShutterOrShelf(tx,ty) && HasLOS(hx,hy,tx,ty) &&
               DestinationSafe(tx,ty,emergency) && HideExitLane(ax,ay,tx,ty)){
                if(outX)*outX=tx;
                if(outY)*outY=ty;
                return 1;
            }
        }
        return 0; /* preserve output coordinates; retry after an obstruction clears */
    }
    static const float offs[9][2] = {
        { 0.0f, 0.0f }, { 0.65f, 0.0f }, { -0.65f, 0.0f }, { 0.0f, 0.65f }, { 0.0f, -0.65f },
        { 0.65f, 0.65f }, { -0.65f, 0.65f }, { 0.65f, -0.65f }, { -0.65f, -0.65f }
    };
    for (int i = 0; i < 9; i++) {
        float tx = hx + offs[i][0], ty = hy + offs[i][1];
        if (!Blocked(tx, ty) && !Env256CellBlockedByShutterOrShelf(tx, ty) && HasLOS(hx, hy, tx, ty)) {
            if (outX) *outX = tx;
            if (outY) *outY = ty;
            return 1;
        }
    }
    if(!emergency){if (outX) *outX = hx; if (outY) *outY = hy;}
    return 0;
}

int Env256FindSafeExitSpot(int spot,float *x,float *y){return FindHideExit(spot,x,y,0);}
int Env256FindEmergencyExitSpot(int spot,float *x,float *y){return FindHideExit(spot,x,y,1);}

void Env256HideBeginEnter(int spotIndex) {
    (void)spotIndex;
    /* 10.1: 0.18 + 0.25 + 0.20 = 0.63s visual animation (never delays protection). */
    s_e.hideAnimT = 0.0f;
    s_e.hideAnimDur = 0.63f;
}
void Env256HideBeginExit(int emergency) {
    s_e.hideAnimT = 0.0f;
    s_e.hideAnimDur = emergency ? 0.30f : 0.45f;
}
float Env256HideAnimProgress(void) {
    if (s_e.hideAnimDur <= 0.001f) return 1.0f;
    float p = s_e.hideAnimT / s_e.hideAnimDur;
    return p > 1.0f ? 1.0f : p;
}

EnvHideVisualState Env256HideVisualStateAt(int spotIndex) {
    if (spotIndex < 0 || spotIndex >= hideSpotCount) return HIDE_VIS_NORMAL;
    if (hideSpots[spotIndex].broken) return HIDE_VIS_BROKEN;
    if (Pred256CoverTempBrokenLeft(spotIndex) > 0.0f) return HIDE_VIS_BROKEN;
    if (ScavengerActive() && Dist2(ScavengerX(), ScavengerY(), hideSpots[spotIndex].x, hideSpots[spotIndex].y) < 2.25f)
        return HIDE_VIS_INSPECTED;
    if (hideRepairCount > 0 && spotIndex < hideRepairCount) return HIDE_VIS_PATCHED;
    return HIDE_VIS_NORMAL;
}

/* ================================================================== */
/* 10.2 Twelve containers & movable support sync                      */
/* ================================================================== */
EnvContainerArchetype Env256ContainerArchetypeFor(int themeId, int content, int slot) {
    if (content == 11) return CONT_ARCH_WALL_SAFE;
    if (content == 3)  return CONT_ARCH_MED_KIT;
    switch (themeId) {
    case 5: return (slot & 1) ? CONT_ARCH_METAL_TOOLBOX : CONT_ARCH_PARTS_CABINET;
    case 1: return (slot & 1) ? CONT_ARCH_IND_SUPPLY : CONT_ARCH_WOOD_CRATE;
    case 4: return (slot & 1) ? CONT_ARCH_POWER_BOX : CONT_ARCH_METAL_TOOLBOX;
    case 3: return (slot & 1) ? CONT_ARCH_MED_KIT : CONT_ARCH_DESK_DRAWER;
    case 0: return (slot & 1) ? CONT_ARCH_STONE_COFFER : CONT_ARCH_BACKPACK;
    case 2: return (slot & 1) ? CONT_ARCH_SUITCASE : CONT_ARCH_DESK_DRAWER;
    case 6: return CONT_ARCH_BIO_POD;
    default: return (EnvContainerArchetype)(slot % CONT_ARCH_COUNT);
    }
}

const char *Env256ContainerArchetypeName(EnvContainerArchetype arch) {
    static const char *en[CONT_ARCH_COUNT] = {
        "Wood Crate", "Metal Toolbox", "Industrial Supply Case", "Medical First-Aid Box",
        "Desk Drawer", "Wall-Inset Safe", "Power Maintenance Box", "Abandoned Backpack",
        "Mechanical Parts Cabinet", "Stone Coffer", "Damaged Suitcase", "Biological Pod"
    };
    static const char *zh[CONT_ARCH_COUNT] = {
        "木箱", "金属工具箱", "工业物资箱", "医疗急救箱",
        "办公桌抽屉", "嵌墙保险柜", "配电维护箱", "废弃背包",
        "机械零件柜", "石质储物匣", "破损行李箱", "生物包裹物"
    };
    if ((unsigned)arch >= CONT_ARCH_COUNT) return "";
    return Tr(en[arch], zh[arch]);
}

float Env256ContainerHeightM(EnvContainerArchetype arch, int mountLayer) {
    (void)arch;
    switch (mountLayer) {
    case MOUNT_FLOOR:      return 0.12f; /* 0-0.2m */
    case MOUNT_LOW_SHELF:  return 0.50f; /* 0.35-0.65m */
    case MOUNT_BENCH:      return 0.85f; /* 0.75-0.95m */
    case MOUNT_MID_SHELF:  return 1.10f; /* 0.9-1.3m */
    case MOUNT_WALL_INSET: return 1.25f; /* 1.0-1.5m */
    case MOUNT_HIGH_SHELF: return 1.50f; /* 1.4-1.65m */
    default:               return 0.15f;
    }
}

void Env256SyncMovedSupport(float oldX, float oldY, float newX, float newY) {
    float dx = newX - oldX, dy = newY - oldY;
    for (int i = 0; i < containerCount && i < MAX_CONTAINERS; i++) {
        if (!containers[i].active) continue;
        if (Dist2(containers[i].x, containers[i].y, oldX, oldY) < 0.81f) {
            const float cx=containers[i].x,cy=containers[i].y;
            const SpatialAnchor *fixed=SpatialAnchorFind(ANCHOR_CONTAINER,i);
            if(fixed&&fixed->flushVault)continue; /* not cargo on a mobile rack */
            if(CanityMapGenUsesAlcoves(g_c256.mapGenVersion) &&
               SpatialAlcoveGeometryAt(cx,cy,NULL,NULL,NULL,NULL))continue; /* fixed wall mount */
            float nx = cx + dx, ny = cy + dy;
            if (!Blocked(nx, ny)) {
                CombatDustRelocate(cx,cy,nx,ny);
                containers[i].x = nx;
                containers[i].y = ny;
                for(int m=0;m<mimicCount;m++)if(mimics[m].containerIdx==i &&
                    (mimics[m].state==MIM_DISGUISED || mimics[m].state==MIM_SEEN)){
                    mimics[m].x=nx;mimics[m].y=ny;
                }
                for(int e=0;e<ECHO_MARK_MAX;e++)if(echoMarkActive[e] && echoMarkKind[e]!=0 &&
                    Dist2(echoMarkX[e],echoMarkY[e],cx,cy)<.1f){
                    echoMarkX[e]=nx;echoMarkY[e]=ny;
                }
            }
        }
    }
    /* Keep SpatialAnchor & Wrist coordinates atomically synced with moved support. */
    SpatialAnchorRebuildForFloor(roomSeedUsed, currentLevel);
}

/* ================================================================== */
/* 10.3 Eighteen interactive environment objects                      */
/* ================================================================== */
const char *Env256ObjectName(EnvObjectKind kind) {
    static const char *en[ENV_OBJ_COUNT] = {
        "Light Switch", "Sub Breaker", "Steam Valve", "Metal Pipe", "Mine Cart",
        "Movable Shelf", "Roll Shutter", "Isolation Curtain", "Fire Alarm",
        "Emergency Generator", "Service Cabinet", "Vent Fan", "Iron Chain",
        "Broken Glass", "Water Puddle", "Bio Membrane", "Access Door", "Mechanical Clock", "Pressure Leak Pipe", "Suspended Cargo", "Emergency Broadcast", "Distribution Box", "Emergency Locker", "Decayed Planks"
    };
    static const char *zh[ENV_OBJ_COUNT] = {
        "电灯开关", "断路器", "蒸汽阀", "金属管道", "运输矿车",
        "移动货架", "卷帘门", "隔离帘", "消防报警器",
        "应急发电机", "维修电柜", "通风扇", "铁链",
        "碎玻璃", "水洼", "生物薄膜", "检修门", "机械钟", "高压泄漏管", "悬挂货物", "紧急广播终端", "废弃配电箱", "应急储物柜", "腐朽木板"
    };
    if ((unsigned)kind >= ENV_OBJ_COUNT) return "";
    return Tr(en[kind] ? en[kind] : "", zh[kind] ? zh[kind] : "");
}

static void PushObj(EnvObjectKind kind, float x, float y, float dx, float dy, int uses) {
    if (s_e.objCount >= ENV_WORLD_OBJ_MAX) return;
    unsigned ordinal=(unsigned)s_e.objCount+1;
    s_e.objs[s_e.objCount++] = (EnvWorldObject){
        1, kind, x, y, dx, dy,
        ((kind == ENV_OBJ_LIGHT_SWITCH && !s_e.previewFloor) || kind == ENV_OBJ_BREAKER_SUB) &&
        !Sys256ExpandedAnomaly(END_ANOM_PERMA_DARK) ? 1 : 0,
        0.0f, 0.0f, uses, 0.0f,
        .p1={.stableId=s_e.previewFloor?ordinal:0u,
             .originX=s_e.previewFloor?x:0.f,.originY=s_e.previewFloor?y:0.f}
    };
}

/* A solid fixture must not cut off a corridor. On generation and interaction
 * only, prove a local walk-around for all currently open adjacent cells.
 * Conservative on long detours; no new work in per-frame path searches. */
static int FixtureAllowsBypass(float x,float y) {
    const int dx[4]={1,-1,0,0},dy[4]={0,0,1,-1};
    int cx=(int)x,cy=(int)y;
    int q[25],seen[25]={0},head=0,tail=0,adj=0;
    seen[12]=1;
    for(int k=0;k<4;k++) {
        if(Blocked(cx+.5f+dx[k],cy+.5f+dy[k]))continue;
        adj++;
        if(!tail){int n=12+dx[k]+5*dy[k];q[tail++]=n;seen[n]=1;}
    }
    if(!adj)return 0;
    while(head<tail){
        int n=q[head++],a=n%5,b=n/5;
        for(int k=0;k<4;k++){
            int u=a+dx[k],v=b+dy[k];
            if(u<0||u>4||v<0||v>4||seen[v*5+u]||Blocked(cx+u-1.5f,cy+v-1.5f))continue;
            seen[v*5+u]=1; q[tail++]=v*5+u;
        }
    }
    for(int k=0;k<4;k++)
        if(!Blocked(cx+.5f+dx[k],cy+.5f+dy[k]) && !seen[12+dx[k]+5*dy[k]])return 0;
    return 1;
}

/* In new layouts the rail points across travel rather than taking a
 * fixed compass orientation. In an open hall choose its shorter span;
 * a hard shutter still has to leave a verified alternate route. */
static int FixturePanelAxis(int x,int y,float* ax,float* ay) {
    int east=!worldMap[y][x+1], west=!worldMap[y][x-1];
    int south=!worldMap[y+1][x], north=!worldMap[y-1][x];
    if(north&&south&&!east&&!west){*ax=1;*ay=0;return 2;}
    if(east&&west&&!north&&!south){*ax=0;*ay=1;return 2;}
    int spanX=0,spanY=0;
    for(int d=-1;d<=1;d+=2){
        for(int a=1;a<=4;a++){int q=x+d*a;if(q<1||q>=MAP_WIDTH-1||worldMap[y][q])break;spanX++;}
        for(int a=1;a<=4;a++){int q=y+d*a;if(q<1||q>=MAP_HEIGHT-1||worldMap[q][x])break;spanY++;}
    }
    *ax=spanX<=spanY?1.f:0.f;*ay=1.f-*ax;
    return east&&west&&north&&south?1:0;
}

/* A fixed utility fits a blind service recess. Mobile equipment, floor
 * hazards and transverse barriers need their original open-lane function. */
static int FixtureCanInlay(EnvObjectKind kind){
    return kind!=ENV_OBJ_MINE_CART && kind!=ENV_OBJ_MOVABLE_SHELF &&
        kind!=ENV_OBJ_ROLL_SHUTTER && kind!=ENV_OBJ_ISO_CURTAIN &&
        kind!=ENV_OBJ_BROKEN_GLASS && kind!=ENV_OBJ_PUDDLE &&
        (!EnvP1FloorActive()||kind!=ENV_OBJ_ACCESS_DOOR) && kind!=ENV_OBJ_HANGING_CARGO && kind!=ENV_OBJ_DECAYED_PLANK;
}

static EnvObjectKind FixtureFloorKind(int theme,int index){
    static const EnvObjectKind baseSet[5]={
        ENV_OBJ_LIGHT_SWITCH,ENV_OBJ_STEAM_VALVE,ENV_OBJ_METAL_PIPE,
        ENV_OBJ_MOVABLE_SHELF,ENV_OBJ_ISO_CURTAIN
    };
    static const EnvObjectKind themeExtras[7][2]={
        {ENV_OBJ_MINE_CART,ENV_OBJ_VENT_FAN},
        {ENV_OBJ_ROLL_SHUTTER,ENV_OBJ_FIRE_ALARM},
        {ENV_OBJ_BREAKER_SUB,ENV_OBJ_EMERG_GEN},
        {ENV_OBJ_PUDDLE,ENV_OBJ_SERVICE_CAB},
        {ENV_OBJ_IRON_CHAIN,ENV_OBJ_ACCESS_DOOR},
        {ENV_OBJ_BROKEN_GLASS,ENV_OBJ_MECH_CLOCK},
        {ENV_OBJ_BIO_MEMBRANE,ENV_OBJ_PUDDLE}
    };
    return index<5?baseSet[index]:themeExtras[theme>=0&&theme<7?theme:0][index-5];
}

static int FixtureDefaultUses(EnvObjectKind kind){
    return kind==ENV_OBJ_FIRE_ALARM||kind==ENV_OBJ_EMERG_GEN?2:99;
}

static float FixtureSpace(float x,float y){
    float space=64.f;
    for(int k=0;k<s_e.objCount;k++)
        space=fminf(space,Dist2(x,y,s_e.objs[k].x,s_e.objs[k].y));
    return space;
}

static int FixtureNearGate(float x,float y){
    return s_e.gate.active && (Dist2(x,y,s_e.gate.ax,s_e.gate.ay)<4 ||
                              Dist2(x,y,s_e.gate.bx,s_e.gate.by)<4);
}

typedef struct{float x,y,dx,dy,score;} DenseFixtureCandidate;
static int s_buildGeneratedFloor;
static int FixtureTryDensePocket(EnvObjectKind kind,unsigned seed,int i,float cx,float cy,const unsigned char *reach){
    if(!FixtureCanInlay(kind)||g_c256.mapGenVersion!=CANITY_MAPGEN_256_DENSE)return 0;
    DenseFixtureCandidate pick[2]={{.score=-1.f},{.score=-1.f}};
    const int dx[4]={1,0,-1,0},dy[4]={0,1,0,-1};
    for(int y=2;y<MAP_HEIGHT-2;y++)for(int x=2;x<MAP_WIDTH-2;x++)
        for(int k=0;k<4;k++){
            float wx,wy,ax,ay;
            if(!SpatialLayoutDensePocket(x,y,k,s_buildGeneratedFloor,&wx,&wy,&ax,&ay) ||
               !Pred256CellSafeForHazard(ax,ay))continue;
            if(Dist2(wx,wy,cx,cy)<2.25f||FixtureNearGate(wx,wy)||FixtureNearGate(ax,ay))continue;
            if(reach && (!reach[(int)ay*MAP_WIDTH+(int)ax] || Blocked(ax,ay) ||
               CircuitReserved(x,y) || CircuitReserved((int)ax,(int)ay) ||
               EnvCart260RailReserved(wx,wy) || EnvCart260RailReserved(ax,ay) ||
               (VerticalActive() && (VerticalReserved(x,y)||VerticalReserved((int)ax,(int)ay)))))continue;
            float space=FixtureSpace(wx,wy);
            if(space<6.25f || FixtureSpace(ax,ay)<1.21f)continue;
            unsigned h=seed^(unsigned)x*73856093u^(unsigned)y*19349663u^(unsigned)i*83492791u;
            h=(h^(h>>16))*2246822519u;
            float score=space*.4f+(float)(h>>24)*.04f;
            if(i>=5)score+=32.f/(1.f+Dist2(wx,wy,cx,cy)*.055f);
            int entry=!!worldMap[y][x];
            if(score>pick[entry].score)pick[entry]=(DenseFixtureCandidate){wx,wy,(float)dx[k],(float)dy[k],score};
        }
    /* Use existing pockets first and reserve excavation for generation:
       Continue reconstructs the saved positions, never cuts a new wall. */
    for(int q=0;q<2;q++){
        DenseFixtureCandidate c=pick[q];
        if(c.score<0.f)continue;
        if(q && (!s_buildGeneratedFloor||!SpatialLayoutCommitPocket(c.x,c.y)))continue;
        if(!q&&!SpatialAlcoveGeometryAt(c.x,c.y,NULL,NULL,NULL,NULL))continue;
        PushObj(kind,c.x,c.y,c.dx,c.dy,FixtureDefaultUses(kind));
        return 1;
    }
    return 0;
}

static int FixtureWideSide(int x,int y){
    int n=0;
    const int dx[4]={1,-1,0,0},dy[4]={0,0,1,-1};
    for(int k=0;k<4;k++)if(!worldMap[y+dy[k]][x+dx[k]]&&!PropBlocksAt(x+dx[k],y+dy[k]))n++;
    return n==3;
}

static int FixtureWallMount(EnvObjectKind kind,int x,int y,float* px,float* py,float* dx,float* dy){
    int dense=g_c256.mapGenVersion==CANITY_MAPGEN_256_DENSE;
    int extra=dense && (kind==ENV_OBJ_IRON_CHAIN||kind==ENV_OBJ_ACCESS_DOOR||
                        kind==ENV_OBJ_MECH_CLOCK||kind==ENV_OBJ_BIO_MEMBRANE);
    if(kind!=ENV_OBJ_LIGHT_SWITCH && kind!=ENV_OBJ_STEAM_VALVE &&
       kind!=ENV_OBJ_METAL_PIPE && kind!=ENV_OBJ_BREAKER_SUB &&
       kind!=ENV_OBJ_FIRE_ALARM && kind!=ENV_OBJ_SERVICE_CAB &&
       kind!=ENV_OBJ_VENT_FAN && !extra)return 0;
    const int ox[4]={1,0,-1,0},oy[4]={0,1,0,-1};
    for(int k=0;k<4;k++)if(worldMap[y+oy[k]][x+ox[k]]){
        /* Keep the operating point accessible, with the bracket behind it
           attached to the actual wall. Facing points towards the passage. */
        float offset=dense?.20f:.26f;
        *px=x+.5f+offset*ox[k];*py=y+.5f+offset*oy[k];
        *dx=-(float)ox[k];*dy=-(float)oy[k];
        return 1;
    }
    return 0;
}

/* A reachable corridor can still be the only operating point of a
   cabinet. Keep these mouths clear of carts, racks and solid panels. */
static int P1ProtectedMouth(float x,float y){
    for(int i=0;i<SpatialAnchorCount();i++){
        const SpatialAnchor *a=SpatialAnchorAt(i);float ax,ay;
        if(a->recess && SpatialAlcoveGeometryAt(a->x,a->y,NULL,NULL,&ax,&ay) &&
           Dist2(x,y,ax,ay)<.81f)return 1;
    }
    return 0;
}
#include "cart260.inc"
#include "cart260_motion.inc"
/* A claim is born once, persists in P1 wire and does not touch chest data.
   A replacement map on the same floor cannot replenish exhausted rewards. */
static unsigned p5FloorBudget(void);
static int p5Reserve(EnvWorldObject *o,unsigned flag){
    unsigned allotted=0;
    for(int i=0;i<s_e.objCount;i++)if(s_e.objs[i].active&&(s_e.objs[i].p1.flags&P5_STOCK))allotted++;
    if(allotted>=p5FloorBudget() || (o->p1.flags&P5_STOCK))return 0;
    o->p1.flags|=flag;o->p1.auxTime=flag==P5_BATTERY?8.f:1.f;return 1;
}
static int p5Collect(EnvWorldObject *o){
    float amount=o->p1.auxTime;
    if(!(amount>0))return 0;
    if(o->p1.flags&P5_BATTERY){amount=fminf(amount,fmaxf(0.f,BatteryMax()-battery));
        if(!(amount>.00001f))return 0;
        battery+=amount;
    }else if(o->p1.flags&P5_STONE){if(InventoryCount(1)>=RunItemCap(1))return 0;
        ++bottles;amount=1;
    }else return 0;
    o->p1.auxTime=fmaxf(0.f,o->p1.auxTime-amount);return 1;
}
#include "shelf260.inc"
/* Match P5 placement's 7x7 search at both prompt and commit, rechecking
   current obstacles. Older layouts retain their original 5x5 rule. */
static int ShutterBypassNow(const EnvWorldObject *o){
    return (o->p1.flags&P5_EPOCH)?ShBypass(o->x,o->y,o):FixtureAllowsBypass(o->x,o->y);
}
#include "p1_layout.inc"

void Env256BuildFloor(int level, int roomThemeId) {
    Env256ResetFloor();
    s_e.previewFloor=s_buildGeneratedFloor;
    s_e.isFinalFloor = Env256IsFinalContainmentFloor(level);

    float cx = roomTheme.active ? roomTheme.landmarkX : posX + 3.0f;
    float cy = roomTheme.active ? roomTheme.landmarkY : posY;

    /* F5 Spatial Gate */
    if (CanityRules256Active() && roomThemeId == HATCH_BRICK && !s_e.isFinalFloor)
        BuildSpatialGateForFloor(cx, cy,0);
    if(Sys256EndlessHasAnomaly(END_ANOM_FRACTURE_SPACE)){
        if(!s_e.gate.active)BuildFractureGate();
        if(s_e.gate.active)s_e.gate.unlocked=1;
    }

    /* Spread fixtures through the playable area. Use a local deterministic
       tie breaker so furniture never advances the loot or encounter RNG. */
    unsigned seed=(unsigned)roomSeedUsed ^ (unsigned)level*2654435761u;
    if(EnvP1FloorActive()){P1BuildFixtures(roomThemeId,seed,cx,cy);return;}
    for(int i=0;i<7;i++){
        EnvObjectKind kind=FixtureFloorKind(roomThemeId,i);
        if(FixtureTryDensePocket(kind,seed,i,cx,cy,NULL))continue;
        float best=-1.f,bx=0,by=0,dx=1,dy=0;
        for(int y=1;y<MAP_HEIGHT-1;y++)for(int x=1;x<MAP_WIDTH-1;x++){
            if(worldMap[y][x] || (VerticalActive() && VerticalReserved(x,y)))continue;
            float wx=x+.5f,wy=y+.5f;
            float mountDx=1.f,mountDy=0.f;
            int wallMounted=0,panelQuality=0;
            if(CanityMapGenUsesAlcoves(g_c256.mapGenVersion)){
                wallMounted=FixtureWallMount(kind,x,y,&wx,&wy,&mountDx,&mountDy);
                if(kind==ENV_OBJ_ISO_CURTAIN || kind==ENV_OBJ_ROLL_SHUTTER)
                    panelQuality=FixturePanelAxis(x,y,&mountDx,&mountDy);
            }
            if(Dist2(wx,wy,posX,posY)<4 || Dist2(wx,wy,cx,cy)<2.25f)continue;
            if(s_e.gate.active && (Dist2(wx,wy,s_e.gate.ax,s_e.gate.ay)<4 ||
                                    Dist2(wx,wy,s_e.gate.bx,s_e.gate.by)<4))continue;
            float space=64;
            for(int k=0;k<s_e.objCount;k++)
                space=fminf(space,Dist2(wx,wy,s_e.objs[k].x,s_e.objs[k].y));
            if(space<6.25f)continue;
            unsigned h=seed^(unsigned)x*73856093u^(unsigned)y*19349663u^(unsigned)i*83492791u;
            h=(h^(h>>16))*2246822519u;
            float score=space*.4f+(float)(h>>24)*.04f;
            if(i>=5)score+=32.f/(1+Dist2(wx,wy,cx,cy)*.055f);
            score+=wallMounted*64.f+panelQuality*48.f;
            if(g_c256.mapGenVersion==CANITY_MAPGEN_256_DENSE &&
               kind!=ENV_OBJ_ISO_CURTAIN && kind!=ENV_OBJ_ROLL_SHUTTER)
                score+=FixtureWideSide(x,y)?56.f:0.f;
            if(score<=best || !Pred256CellSafeForHazard(wx,wy) || !SpotClear(wx,wy,1.15f,0,-1))continue;
            if((kind==ENV_OBJ_MOVABLE_SHELF || kind==ENV_OBJ_ROLL_SHUTTER) &&
               !FixtureAllowsBypass(wx,wy))continue;
            int len=0,ax=(int)mountDx,ay=(int)mountDy;
            if(kind==ENV_OBJ_MOVABLE_SHELF || kind==ENV_OBJ_MINE_CART){
                static const int step[4][2]={{1,0},{0,1},{-1,0},{0,-1}};
                for(int j=0;j<4;j++){
                    int n=0;
                    for(int t=1;t<=4;t++){
                        float tx=wx+t*step[j][0],ty=wy+t*step[j][1];
                        if(Blocked(tx,ty)||!SpotClear(tx,ty,.85f,0,-1))break;
                        n=t;
                    }
                    if(n>len){len=n;ax=step[j][0];ay=step[j][1];}
                }
                if(!len)continue;
                if(kind==ENV_OBJ_MOVABLE_SHELF && !FixtureAllowsBypass(wx+ax,wy+ay))continue;
            }
            best=score;bx=wx;by=wy;dx=(float)ax;dy=(float)ay;
        }
        if(best>=0)PushObj(kind,bx,by,dx,dy,FixtureDefaultUses(kind));
    }
}

void Env256BuildGeneratedFloor(int level,int roomThemeId){
    s_buildGeneratedFloor=1;
    Env256BuildFloor(level,roomThemeId);
    s_buildGeneratedFloor=0;
    if(g_c256.mapGenVersion==CANITY_MAPGEN_256_DENSE)
        SpatialAnchorRebuildForFloor(g_c256.floorSeed256?g_c256.floorSeed256:roomSeedUsed,level);
}

int EnvP1PracticeFixture(int kind,float x,float y,float dx,float dy) {
    if(!trainingMode || (unsigned)kind>=ENV_OBJ_COUNT || !P1InMap(x,y) ||
       !isfinite(dx)||!isfinite(dy)||fabsf(dx)+fabsf(dy)!=1.f||
       (dx!=0.f && dy!=0.f))return -1;
    s_e.objCount=0;s_e.previewFloor=1;
    PushObj((EnvObjectKind)kind,x,y,dx,dy,FixtureDefaultUses((EnvObjectKind)kind));
    if(kind==ENV_OBJ_MINE_CART)s_e.objs[0].cart=(EnvCart260State){
        .ax=x,.ay=y,.length=3,.mode=CART260_PARKED,.sign=1,.cargoSlot=-1,.variant=0};
    return 0;
}
static P1FloorKey EnvP1Key(void){
    return (P1FloorKey){g_c256.runUidLo,g_c256.runUidHi,(unsigned)roomSeedUsed,
                        (unsigned)currentLevel,(unsigned)g_c256.mapGenVersion};
}
int EnvP1CaptureInstances(unsigned char *out,int capacity){
    if(!s_e.previewFloor)return 0;
    int n=P1Encode(out,capacity,EnvP1Key(),s_e.objs,s_e.objCount);
    if(!n)return 0;
    for(int i=0;i<MAX_SMOKE;i++){
        float travel=EnvP1SmokeTravel(i);if(!P1Finite(travel,0,2))return 0;
        P1Put(out+P1_ENV_HEADER_BASE+4*i,Cart260FloatBits(travel));
    }
    P1Put(out+40,SaveFnv1a(out+P1_ENV_HEADER_BASE,n-P1_ENV_HEADER_BASE));return n;
}
int EnvP1RestoreInstances(const void *data,size_t size){
    EnvWorldObject stage[ENV_WORLD_OBJ_MAX];int n;P1FloorKey key;
    if(!P1Decode(data,size,&key,stage,&n) || !P1KeyEqual(key,EnvP1Key()))return 0;
    if(!P1WorldValid(stage,n,(const int (*)[MAP_WIDTH])worldMap,containerCount,hideSpotCount))return 0;
    memset(s_e.objs,0,sizeof s_e.objs);
    p5Legacy=!n||!(stage[0].p1.flags&P5_EPOCH);
    memcpy(s_e.objs,stage,(size_t)n*sizeof *stage);s_e.objCount=n;s_e.previewFloor=1;
    for(int i=0;i<MAX_SMOKE;i++)EnvP1RestoreSmokeTravel(i,Cart260BitsFloat(P1Get((const unsigned char *)data+P1_ENV_HEADER_BASE+4*i)));
    p1Invalidate();
    return 1;
}
int EnvP1FloorActive(void) { return s_e.previewFloor; }
EnvWorldObject *EnvP1WorldObjectMutable(int i) { return i>=0 && i<s_e.objCount ? &s_e.objs[i] : NULL; }
int Env256WorldObjectCount(void) { return s_e.objCount; }
const EnvWorldObject *Env256WorldObjectAt(int index) {
    return (index >= 0 && index < s_e.objCount) ? &s_e.objs[index] : NULL;
}

static int p1InteractionSight(const EnvWorldObject *o,float x,float y){
    if(!EnvP1FloorActive())return HasLOS(x,y,o->x,o->y);
    if((VHOpen()||VerticalActive())&&VHDeck((int)x,(int)y)!=VHDeck((int)o->x,(int)o->y))return 0;
    EnvBarrierGeometry g;if(!RoomP1Panel(o,&g))return HasLOS(x,y,o->x,o->y);
    float dx=x-o->x,dy=y-o->y,dist=hypotf(dx,dy);if(dist<.01f)return 1;
    float normal=fabsf(dx*g.axisY-dy*g.axisX)/dist,along=fabsf(dx*g.axisX+dy*g.axisY)/dist;
    float t=fminf(dist,fminf(g.halfDepth/fmaxf(.001f,normal),g.halfWidth/fmaxf(.001f,along))+.014f);
    return HasLOS(x,y,o->x+dx/dist*t,o->y+dy/dist*t);
}
int EnvP1FixtureStillFocused(int i,float x,float y){
    const EnvWorldObject *o=Env256WorldObjectAt(i);if(!o||!o->active)return 0;
    float dx=o->x-x,dy=o->y-y,d2=dx*dx+dy*dy;
    return d2<=3.24f&&(d2<=.16f||dx*dirX+dy*dirY>=.55f*sqrtf(d2))&&p1InteractionSight(o,x,y);
}
int Env256FindNearestObject(float px, float py, float maxDist) {
    int best = -1;
    float bestD2 = maxDist * maxDist;
    for (int i = 0; i < s_e.objCount; i++) {
        if (!s_e.objs[i].active) continue;
        if(EnvP1FloorActive()){
            const EnvWorldObject *o=&s_e.objs[i];
            if(o->kind==ENV_OBJ_PUDDLE || ((o->kind==ENV_OBJ_BROKEN_GLASS||o->kind==ENV_OBJ_BIO_MEMBRANE||o->kind==ENV_OBJ_DECAYED_PLANK)&&o->state&&
                !(o->kind==ENV_OBJ_BROKEN_GLASS&&(o->p1.flags&P5_STONE)&&o->p1.auxTime>0)))continue;
        }
        float d2 = Dist2(px, py, s_e.objs[i].x, s_e.objs[i].y);
        if (d2>.16f && (s_e.objs[i].x-px)*dirX+(s_e.objs[i].y-py)*dirY<.55f*sqrtf(d2))continue;
        if (d2 < bestD2 && p1InteractionSight(&s_e.objs[i],px,py)) {
            bestD2 = d2; best = i;
        }
    }
    return best;
}

/* Refuse a close on a real body, including a monster caught under the
   moving panel. Keep historical resume safety on pre-layout-257 maps. */
static int ShapeOccupied(const RoomBarrierShape *b,float px,float py){
    if(RoomBarrierContains(b,px,py))return 1;
    for(int i=0;i<MON_HUNTER_MAX;i++)
        if(monHunters[i].active&&RoomBarrierContains(b,monHunters[i].x,monHunters[i].y))return 1;
    for(int i=0;i<LIGHTBEAST_MAX;i++)
        if(lightBeasts[i].active&&RoomBarrierContains(b,lightBeasts[i].x,lightBeasts[i].y))return 1;
    if(SpiderActive()&&RoomBarrierContains(b,SpiderX(),SpiderY()))return 1;
    if(CollectorActive()&&RoomBarrierContains(b,CollectorX(),CollectorY()))return 1;
    if(ScavengerActive()&&RoomBarrierContains(b,ScavengerX(),ScavengerY()))return 1;
    if(WardenActive()&&RoomBarrierContains(b,WardenX(),WardenY()))return 1;
    for(int i=0;i<mimicCount;i++)
        if(mimics[i].state==MIM_ANGRY&&RoomBarrierContains(b,mimics[i].x,mimics[i].y))return 1;
    return 0;
}

static int ShutterOccupied(const EnvWorldObject *o,float px,float py){
    if(!RoomBarrierNewLayout())return Dist2(posX,posY,o->x,o->y)<.64f;
    RoomBarrierShape shape={.rectangular=1};
    if(!Env256BarrierGeometry(o,&shape.g))return 1;
    return ShapeOccupied(&shape,px,py);
}
static int ShelfOccupied(float x,float y,float px,float py){
    RoomBarrierShape shape={.x=x,.y=y,.r2=.36f};
    return RoomBarrierNewLayout()&&ShapeOccupied(&shape,px,py);
}

#include "environment_facility_p1.inc"
#include "field_p4.inc"
#include "environment_facility_actions_p1.inc"

int Env256FixtureNeedsRepair(int index){
    const EnvWorldObject *o=Env256WorldObjectAt(index);
    return o && o->active && o->usesLeft==99 &&
           (o->kind==ENV_OBJ_STEAM_VALVE || o->kind==ENV_OBJ_BREAKER_SUB) &&
           Sys256ExpandedAnomaly(END_ANOM_RUST_FACILITY);
}
int Env256FinishFixtureRepair(int index){
    if(!Env256FixtureNeedsRepair(index))return 0;
    EnvWorldObject *o=&s_e.objs[index];
    if(o->cooldown>0 || Env256FindNearestObject(posX,posY,1.8f)!=index)return 0;
    /* Persist through the existing per-kind use counter. First hold only repairs;
       it does not toggle power/start smoke or bypass any main-path condition. */
    o->usesLeft=98;
    FieldP4Row *r=p4Row(index);if(r)r->repairs++;
    return 1;
}
static int interactFixture(int index, float px, float py, char *feedback, int cap) {
    if (feedback && cap > 0) feedback[0] = 0;
    if (index < 0 || index >= s_e.objCount || !s_e.objs[index].active) return 0;
    EnvWorldObject *o = &s_e.objs[index];
    if(o->kind==ENV_OBJ_MINE_CART && o->cart.mode && EnvP1FloorActive())return Cart260TryStart(o,px,py,feedback,cap);
    if(Dist2(px,py,o->x,o->y)>3.24f || !p1InteractionSight(o,px,py))return 0;
    if (o->cooldown > 0.0f) {
        if(EnvP1FloorActive()&&feedback&&cap>0)snprintf(feedback,(size_t)cap,"%s %.1fs",Tr("COOLDOWN","冷却中"),o->cooldown);
        return 0;
    }
    if(Env256FixtureNeedsRepair(index)){
        if(feedback && cap>0)snprintf(feedback,(size_t)cap,"%s",Tr("REPAIR DEVICE FIRST","请先维修装置"));
        return 0;
    }

    if(EnvP1FloorActive()){int handled=p1SpecialUse(index,o,feedback,cap);if(handled>=0)return handled;}
    switch (o->kind) {
    case ENV_OBJ_LIGHT_SWITCH:
    case ENV_OBJ_BREAKER_SUB:
        o->state = !o->state;
        if(o->kind==ENV_OBJ_LIGHT_SWITCH && EnvP1FloorActive())o->timer=o->state?60.f:0.f;
        o->cooldown = 0.5f;
        AudioPlayWorld(SFX_PICKUP, o->x, o->y, 0.45f, 8.0f, 1);
        if (feedback && cap > 0)
            snprintf(feedback, (size_t)cap, "%s", o->state ? (o->timer>0?Tr("LIGHT CIRCUIT  /  60 s","照明回路已接通  /  60 秒"):Tr("FLOOR LIGHTS ON", "本层照明回路已接通")) : Tr("FLOOR LIGHTS OFF", "本层照明回路已关闭"));
        return 1;
    case ENV_OBJ_STEAM_VALVE:
        /* ★ 8s steam: obscures sight, reveals spider webs, emits sound (dampener cuts valve noise). */
        o->state = 1;
        o->timer = Sys256EndlessHasAnomaly(END_ANOM_RUST_FACILITY)?11.0f:8.0f;
        o->cooldown = 12.0f;
        MakeNoise(o->x, o->y, 12.0f);
        AudioPlayWorld(SFX_HUM, o->x, o->y, 0.55f, 12.0f, 2);
        if (feedback && cap > 0) snprintf(feedback, (size_t)cap, "%s", o->timer>8?Tr("STEAM VENTING 11s","蒸汽喷射11秒（遮挡视线、显露蛛网）"):Tr("STEAM VENTING 8s", "蒸汽喷射8秒（遮挡视线、显露蛛网）"));
        return 1;
    case ENV_OBJ_METAL_PIPE:
        /* ★ Pipe knock: 18-cell far echo */
        o->cooldown = 2.0f;
        SoundFixturePulse(SK_PIPE,o->x,o->y);
        AudioPlayWorld(SFX_METAL_SCRAPE, o->x, o->y, 0.72f, 18.0f, 3);
        if (feedback && cap > 0) snprintf(feedback, (size_t)cap, "%s", Tr("PIPE ECHO (18 CELLS)", "敲管远距回声（18格）"));
        return 1;
    case ENV_OBJ_MINE_CART: {
        /* Push 3..5 cells along open lane, making noise & creating cover. */
        float oldX = o->x, oldY = o->y;
        float nx = oldX, ny = oldY;
        for (int s = 1; s <= 4; s++) {
            float tx = oldX + o->dirX * (float)s, ty = oldY + o->dirY * (float)s;
            if (!Blocked(tx, ty) && Dist2(tx,ty,px,py)>.64f && SpotClear(tx,ty,.75f,0,-1)) { nx = tx; ny = ty; } else break;
        }
        if (Dist2(oldX, oldY, nx, ny) < 0.25f) return 0;
        o->x = nx; o->y = ny; o->state = 1; o->cooldown = 4.0f;
        Env256SyncMovedSupport(oldX, oldY, nx, ny);
        MakeNoise(nx, ny, 16.0f);
        AudioPlayWorld(SFX_METAL_SCRAPE, nx, ny, 0.70f, 16.0f, 3);
        if (feedback && cap > 0) snprintf(feedback, (size_t)cap, "%s", Tr("MINE CART MOVED / NOISE GENERATED","矿车已移动，产生噪音"));
        return 1;
    }
    case ENV_OBJ_MOVABLE_SHELF: {
        /* Preview shelves can only be committed by the latched wrench hold. */
        if(EnvP1FloorActive())return 0;
        /* ★ 15 stamina -> shift shelf to open side passage & sync mounted containers. */
        if (o->state || stamina < 15.0f) return 0;
        float oldX = o->x, oldY = o->y;
        float nx = oldX + o->dirX * 1.2f, ny = oldY + o->dirY * 1.2f;
        if (Blocked(nx, ny) || Dist2(nx,ny,px,py)<.64f || !SpotClear(nx,ny,.75f,0,-1) || !FixtureAllowsBypass(nx,ny) || ShelfOccupied(nx,ny,px,py)) { nx = oldX - o->dirX * 1.2f; ny = oldY - o->dirY * 1.2f; }
        if (Blocked(nx, ny) || Dist2(nx,ny,px,py)<.64f || !SpotClear(nx,ny,.75f,0,-1) || !FixtureAllowsBypass(nx,ny) || ShelfOccupied(nx,ny,px,py)) return 0;
        PlayerSpendStamina(15.0f);
        Env256SyncMovedSupport(oldX, oldY, nx, ny);
        o->x = nx; o->y = ny; o->state = 1;
        MakeNoise(nx, ny, 14.0f);
        AudioPlayWorld(SFX_CRANK, nx, ny, 0.65f, 14.0f, 2);
        if (feedback && cap > 0) snprintf(feedback, (size_t)cap, "%s", Tr("SIDE PASSAGE OPENED", "移动货架：侧通道已开启"));
        return 1;
    }
    case ENV_OBJ_ROLL_SHUTTER:
        /* 8s temporary two-way barrier; checks player isn't crushed inside shutter cell. */
        if (ShutterOccupied(o,px,py) || !ShutterBypassNow(o)) {
            if(EnvP1FloorActive()&&feedback&&cap>0)snprintf(feedback,(size_t)cap,"%s",Tr("CLEAR THE SHUTTER PATH","请让开门口"));
            return 0;
        }
        o->state = 1; o->timer = 8.0f; o->cooldown = 16.0f;p1Invalidate();
        MakeNoise(o->x, o->y, 16.0f);
        AudioPlayWorld(SFX_GATE, o->x, o->y, 0.70f, 16.0f, 3);
        if (feedback && cap > 0) snprintf(feedback, (size_t)cap, "%s", Tr("ROLL SHUTTER CLOSED FOR 8 SECONDS","卷帘门已关闭，持续8秒"));
        return 1;
    case ENV_OBJ_ISO_CURTAIN:
        /* ★ Soft sight blocker (monsters can pass; sways visibly). */
        o->state = !o->state;
        o->sway = 1.0f;
        o->cooldown = 0.4f;
        if (feedback && cap > 0) snprintf(feedback, (size_t)cap, "%s", o->state?Tr("ISOLATION CURTAIN CLOSED / SIGHT OBSCURED","隔离帘已拉上，可遮挡视线"):Tr("ISOLATION CURTAIN OPENED","隔离帘已拉开"));
        return 1;
    case ENV_OBJ_FIRE_ALARM:
        if (o->usesLeft <= 0) return 0;
        o->usesLeft--;
        o->state = 1; o->timer = 10.0f; o->cooldown = 20.0f;
        SoundFixturePulse(SK_ALARM,o->x,o->y);
        AudioPlayWorld(SFX_SCREAM, o->x, o->y, 0.65f, 26.0f, 3);
        if (feedback && cap > 0) snprintf(feedback, (size_t)cap, "%s", Tr("FIRE ALARM ACTIVE FOR 10 SECONDS","火警铃已启动，持续10秒"));
        return 1;
    case ENV_OBJ_EMERG_GEN:
        if (o->usesLeft <= 0 || battery >= (float)BatteryMax() - 0.5f) return 0;
        o->usesLeft--;
        battery = fminf((float)BatteryMax(), battery + 25.0f);
        o->cooldown = 10.0f;
        MakeNoise(o->x, o->y, 15.0f);
        AudioPlayWorld(SFX_CRANK, o->x, o->y, 0.55f, 15.0f, 2);
        if (feedback && cap > 0) snprintf(feedback, (size_t)cap, "%s", Tr("EMERGENCY GENERATOR RECHARGED FLASHLIGHT","应急发电机已为手电补电"));
        return 1;
    case ENV_OBJ_SERVICE_CAB:
    case ENV_OBJ_ACCESS_DOOR:
        o->state = 1; o->cooldown = 3.0f;
        AudioPlayWorld(SFX_CRANK, o->x, o->y, 0.45f, 10.0f, 1);
        if (feedback && cap > 0) snprintf(feedback, (size_t)cap, "%s", o->kind==ENV_OBJ_SERVICE_CAB?Tr("SERVICE CABINET ADJUSTED","维修电柜已检修"):Tr("ACCESS DOOR MECHANISM SERVICED","检修门机构已处理"));
        return 1;
    case ENV_OBJ_VENT_FAN:
        o->state = !o->state; o->cooldown = 1.0f;
        AudioPlayWorld(SFX_HUM, o->x, o->y, 0.30f, 8.0f, 1);
        if (feedback && cap > 0) snprintf(feedback, (size_t)cap, "%s", o->state?Tr("VENTILATION FAN ON","通风扇已启动"):Tr("VENTILATION FAN OFF","通风扇已关闭"));
        return 1;
    case ENV_OBJ_MECH_CLOCK:
        /* Delayed sound lure after 4.0s */
        o->state = 1; o->timer = 4.0f; o->cooldown = 10.0f;
        AudioPlayWorld(SFX_PICKUP, o->x, o->y, 0.40f, 6.0f, 1);
        if (feedback && cap > 0) snprintf(feedback, (size_t)cap, "%s", Tr("MECHANICAL CLOCK SET / SOUND IN 4 SECONDS","机械钟已设定，4秒后发出声响"));
        return 1;
    default:
        /* Passive reactive objects (chain, glass, puddle, bio membrane) also react cleanly. */
        o->sway = 1.0f;
        MakeNoise(o->x, o->y, 8.0f);
        if (feedback && cap > 0) snprintf(feedback, (size_t)cap, "%s", Tr("OBJECT DISTURBED / NOISE GENERATED","物件受到扰动，产生噪音"));
        return 1;
    }
}

int Env256InteractObject(int index,float px,float py,char *feedback,int cap){
    FieldP4Row *r=p4Row(index);
    if(!r)return interactFixture(index,px,py,feedback,cap);
    float b=battery,s=sanity,e=energy;
    int gold=carryGold,items=p4Inventory();
    int ok=interactFixture(index,px,py,feedback,cap);
    if(!ok)return 0;
    const EnvWorldObject *o=s_e.objs+index;
    /* The choice menu, motor preparation and loot door are not payouts. */
    if(((o->p1.flags&P5_EPOCH)&&(o->kind==ENV_OBJ_IRON_CHAIN||o->kind==ENV_OBJ_MECH_CLOCK||
          (o->kind==ENV_OBJ_DISTRIBUTION_BOX&&o->state==4)))||
       (o->kind==ENV_OBJ_DISTRIBUTION_BOX && o->state==1)||
       (o->kind==ENV_OBJ_EMERGENCY_LOCKER && o->state==1)||
       (o->kind==ENV_OBJ_MINE_CART && o->cart.mode)||
       (o->kind==ENV_OBJ_VENT_FAN && o->state==1)||
       o->kind==ENV_OBJ_BROADCAST || o->kind==ENV_OBJ_HANGING_CARGO)return 1;
    r->battery10+=p4Tenths(battery-b);r->sanity10+=p4Tenths(sanity-s);r->energy10+=p4Tenths(energy-e);
    if(carryGold>gold)r->gold+=(unsigned)(carryGold-gold);
    int gained=p4Inventory()-items;if(gained>0)r->items+=(unsigned)gained;
    if(o->kind==ENV_OBJ_VENT_FAN && !o->state)r->uses++;
    else p4Commit(index,0);
    return 1;
}

/* Projectile centre and height are local to the same supporting deck.
   Do not reuse the walker's padded footprint or infinite vertical column. */
int Env256FlightBlocked(float x,float y,float height){
    if(height>1.46f || !CanityRules256Active())return 0;
    if(Env256F8SideLaneBlockedAt(x,y))return 1;
    for(int i=0;i<s_e.objCount;i++){
        const EnvWorldObject *o=&s_e.objs[i];
        if(!o->active || fabsf(x-o->x)>1 || fabsf(y-o->y)>1)continue;
        if(o->kind==ENV_OBJ_MINE_CART&&o->cart.mode&&height<.65f&&Cart260Overlap(o,o->x,o->y,x,y,.01f))return 1;
        EnvBarrierGeometry pg;if(RoomP1Panel(o,&pg)&&height<=pg.height&&RoomPointInRectangle(&pg,x,y,.02f))return 1;
        if(o->kind==ENV_OBJ_ROLL_SHUTTER){
            EnvBarrierGeometry g;
            if(!Env256BarrierGeometry(o,&g) || height>g.height+.09f ||
               !RoomPointInRectangle(&g,x,y,.02f))continue;
            float side=fabsf((x-g.x)*g.axisX+(y-g.y)*g.axisY);
            if((o->state && o->timer>0) || height>=g.height-.15f || side>=g.halfWidth-.06f)return 1;
        }else if(o->kind==ENV_OBJ_MOVABLE_SHELF && height<=.94f &&
                 fabsf(x-o->x)<=.30f && fabsf(y-o->y)<=.18f)return 1;
        else if(height<1.1f && g_c256.mapGenVersion==CANITY_MAPGEN_256_DENSE &&
                FixtureCanInlay(o->kind) && (int)x==(int)o->x && (int)y==(int)o->y &&
                SpatialAlcoveGeometryAt(o->x,o->y,NULL,NULL,NULL,NULL))return 1;
    }
    return 0;
}

int Env256CellBlockedByShutterOrShelf(float x, float y) {
    if (Env256F8SideLaneBlockedAt(x, y)) return 1;
    for (int i = 0; i < s_e.objCount; i++) {
        const EnvWorldObject *o = &s_e.objs[i];
        /* Filled service alcoves are touchable from the open side, but are
           not extra player walkspace. Broad phase avoids testing geometry
           for distant objects; do not affect steam/curtain sight rules. */
        if(g_c256.mapGenVersion==CANITY_MAPGEN_256_DENSE && o->active && FixtureCanInlay(o->kind) &&
           fabsf(x-((int)o->x+.5f))<.5f+PLAYER_RADIUS &&
           fabsf(y-((int)o->y+.5f))<.5f+PLAYER_RADIUS &&
           SpatialAlcoveGeometryAt(o->x,o->y,NULL,NULL,NULL,NULL))return 1;
        RoomBarrierShape b;
        if(RoomBarrierFromObject(o,&b) && RoomBarrierContains(&b,x,y))return 1;
    }
    return 0;
}

int Env256MovementSegmentBlocked(float x0,float y0,float x1,float y1){
    if(!CanityRules256Active()||!RoomBarrierNewLayout())return 0;
    RoomBarrierShape b[ENV_WORLD_OBJ_MAX+1];
    int count=RoomBarriersForNavigation(b);
    return RoomBarriersCutLane(b,count,x0,y0,x1,y1);
}
int Env256HardSightBlocked(float x0,float y0,float x1,float y1){
    if(!CanityRules256Active()||!RoomBarrierNewLayout())return 0;
    for(int i=0;i<s_e.objCount;i++){
        const EnvWorldObject *o=&s_e.objs[i];EnvBarrierGeometry g;
        if(RoomP1Panel(o,&g)&&RoomRectangleCutsLane(&g,x0,y0,x1,y1,0))return 1;
        if(o->kind==ENV_OBJ_ROLL_SHUTTER&&o->state&&o->timer>0&&
           Env256BarrierGeometry(o,&g)&&RoomRectangleCutsLane(&g,x0,y0,x1,y1,0))return 1;
    }
    return 0;
}

int Env256SightBlockedBySteamOrCurtain(float x0, float y0, float x1, float y1) {
    for (int i = 0; i < s_e.objCount; i++) {
        const EnvWorldObject *o = &s_e.objs[i];
        if (!o->active) continue;
        int blocks = (o->kind == ENV_OBJ_STEAM_VALVE && o->state && o->timer > 0.0f) ||
                     (o->kind == ENV_OBJ_ISO_CURTAIN && o->state);
        if (!blocks) continue;
        if(EnvP1FloorActive() && o->kind==ENV_OBJ_STEAM_VALVE){
            float dx=x1-x0,dy=y1-y0,len=hypotf(dx,dy);if(len<.001f)continue;
            float projection=((o->x-x0)*dx+(o->y-y0)*dy)/len;
            float first=fmaxf(0,projection-3.4f),last=fminf(len,projection+3.4f);
            for(float s=first;s<=last+.1f;s+=.22f){float t=fminf(last,s)/len;
                float x=x0+dx*t,y=y0+dy*t;if(EnvP1JetAt(o,x,y)&&!EnvP1FanArea(x,y,6))return 1;}
            continue;
        }
        if(o->kind==ENV_OBJ_ISO_CURTAIN&&RoomBarrierNewLayout()){
            EnvBarrierGeometry g;
            if(Env256BarrierGeometry(o,&g)&&RoomCurtainCutsSight(&g,x0,y0,x1,y1))return 1;
            continue;
        }
        float r2 = (o->kind == ENV_OBJ_STEAM_VALVE) ? 2.25f : 0.64f;
        float dx = x1 - x0, dy = y1 - y0, len2 = dx * dx + dy * dy;
        if (len2 < 0.0001f) continue;
        float t = ((o->x - x0) * dx + (o->y - y0) * dy) / len2;
        if (t < 0.0f) t = 0.0f;
        if (t > 1.0f) t = 1.0f;
        float px = x0 + t * dx, py = y0 + t * dy;
        if (Dist2(px, py, o->x, o->y) <= r2) return 1;
    }
    return 0;
}

/* Split the floor into deterministic, interleaved feeds. A switch owns
   its own bay as well as distant fittings, independent of draw order. */
float EnvLampFeed7(float x,float y){
    if(!CanityRules256Active() || !EnvP1FloorActive())return 1.f;
    if(!p1LightingPower(x,y) || !p1BranchOn(x,y))return 0.f;
    int ids[ENV_WORLD_OBJ_MAX],n=0,local=-1;float nearest=4.f;
    for(int j=0;j<s_e.objCount;j++){
        const EnvWorldObject *o=s_e.objs+j;
        if(!o->active || o->kind!=ENV_OBJ_LIGHT_SWITCH)continue;
        ids[n++]=j;
        float d=Dist2(x,y,o->x,o->y);
        if(d<nearest){nearest=d;local=j;}
    }
    if(!n)return 0.f;
    unsigned hash=(unsigned)(int)x*73856093u^(unsigned)(int)y*19349663u^(unsigned)roomSeedUsed;
    hash^=hash>>16;
    /* One short pool by the switch, sparse relays across the rest of the floor. */
    if(local<0 && hash%10u>=4u)return 0.f;
    int owner=local>=0?local:ids[(hash/10u)%(unsigned)n];
    const EnvWorldObject *bus=s_e.objs+owner;
    return bus->state?fminf(1.f,bus->timer*2.f):0.f;
}
float Env256LightSwitchAmbientMul(float x, float y) {
    if(EnvP1FloorActive())return EnvLampFeed7(x,y)>0.f?(EnvP1ServiceLamp(x,y)?1.16f:1.f):.47f;
    if(EnvP1ServiceLamp(x,y))return 1.16f;
    for (int i = 0; i < s_e.objCount; i++) {
        const EnvWorldObject *o = &s_e.objs[i];
        if (o->active && (o->kind == ENV_OBJ_LIGHT_SWITCH || o->kind == ENV_OBJ_BREAKER_SUB) &&
            !o->state && (EnvP1FloorActive()?p1Reach(o,x,y,5):Dist2(x,y,o->x,o->y)<=25.f))
            return 0.45f; /* Local lights switched off */
    }
    return 1.00f;
}

float Env256PermanentNightLampMul(float x,float y,unsigned stableId){
    if(!Sys256ExpandedAnomaly(END_ANOM_PERMA_DARK))return 1.f;
    const EnvWorldObject *nearest=NULL;
    float nearD2=25.f;
    for(int i=0;i<s_e.objCount;i++){
        const EnvWorldObject *o=&s_e.objs[i];
        if(!o->active || (o->kind!=ENV_OBJ_LIGHT_SWITCH && o->kind!=ENV_OBJ_BREAKER_SUB))continue;
        float d=Dist2(x,y,o->x,o->y);
        if(d<nearD2){nearD2=d;nearest=o;}
    }
    if(nearest)return nearest->state?1.f:0.f;
    /* Stable remaining lights outside controllable circuits. No gameplay RNG. */
    unsigned h=stableId*2654435761u ^ (unsigned)roomSeedUsed;
    return h%5u==0?1.f:0.f;
}
int Env256SteamRevealsWebAt(float x, float y) {
    for (int i = 0; i < s_e.objCount; i++) {
        const EnvWorldObject *o = &s_e.objs[i];
        if (o->active && o->kind == ENV_OBJ_STEAM_VALVE && o->state && o->timer > 0.0f &&
            (EnvP1FloorActive()?(EnvP1JetAt(o,x,y)&&!EnvP1FanArea(x,y,6)):Dist2(x,y,o->x,o->y)<=6.25f))
            return 1;
    }
    return 0;
}

void Env256OnActorMoveThrough(float x, float y, int isPlayer) {
    /* P1 passive contacts tracked per actor, not per moving frame. */
    for (int i = 0; i < s_e.objCount; i++) {
        EnvWorldObject *o = &s_e.objs[i];
        if(!o->active)continue;
        if(EnvP1FloorActive() && o->kind!=ENV_OBJ_ISO_CURTAIN)continue;
        if(o->kind==ENV_OBJ_ISO_CURTAIN&&RoomBarrierNewLayout()){
            EnvBarrierGeometry g;
            if(!Env256BarrierGeometry(o,&g)||!RoomPointInRectangle(&g,x,y,PLAYER_RADIUS))continue;
        }else if(Dist2(x,y,o->x,o->y)>.64f)continue;
        if (o->kind == ENV_OBJ_ISO_CURTAIN || o->kind == ENV_OBJ_IRON_CHAIN || o->kind == ENV_OBJ_BIO_MEMBRANE) {
            o->sway = 1.0f;
            if (o->kind == ENV_OBJ_IRON_CHAIN && o->cooldown <= 0.0f) {
                o->cooldown = 2.0f;
                MakeNoise(o->x, o->y, 10.0f);
            }
        } else if (isPlayer && (o->kind == ENV_OBJ_BROKEN_GLASS || o->kind == ENV_OBJ_PUDDLE) && o->cooldown <= 0.0f) {
            o->cooldown = 1.5f;
            MakeNoise(o->x, o->y, (o->kind == ENV_OBJ_BROKEN_GLASS ? 12.0f : 7.0f)*RelicStepScale(1));
        }
    }
}

int Env256StoneHitObject(float x, float y) {
    for (int i = 0; i < s_e.objCount; i++) {
        EnvWorldObject *o = &s_e.objs[i];
        if (!o->active || Dist2(x, y, o->x, o->y) > 2.25f) continue;
        if (o->kind == ENV_OBJ_METAL_PIPE) {
            SoundFixturePulse(SK_PIPE,o->x,o->y);
            AudioPlayWorld(SFX_METAL_SCRAPE, o->x, o->y, 0.78f, 18.0f, 3);
            return 1;
        }
        if (o->kind == ENV_OBJ_SERVICE_CAB) {
            MakeNoise(o->x, o->y, 15.0f);
            AudioPlayWorld(SFX_POWER, o->x, o->y, 0.65f, 15.0f, 2);
            return 1;
        }
    }
    return 0;
}

/* ================================================================== */
/* 10.4 194-asset registry queries                                    */
/* ================================================================== */
const EnvAssetGroup *Env256AssetGroupAt(int idx) {
    return (idx >= 0 && idx < ENV_ASSET_GROUP_COUNT) ? &kAssetGroups[idx] : NULL;
}
int Env256AssetTotalTarget(void) {
    int sum = 0;
    for (int i = 0; i < ENV_ASSET_GROUP_COUNT; i++) sum += kAssetGroups[i].targetCount;
    return sum;
}
int Env256AssetTotalCovered(void) {
    int sum = 0;
    for (int i = 0; i < ENV_ASSET_GROUP_COUNT; i++)
        sum += kAssetGroups[i].reusedCount + kAssetGroups[i].proceduralNewCount;
    return sum;
}

/* ================================================================== */
/* Per-frame tick                                                     */
/* ================================================================== */
void Env256Tick(float dt) {
    if (!(dt > 0.0f) || !isfinite(dt)) return;
    if(field.notice>0 && !air.phase)field.notice=fmaxf(0,field.notice-dt);
    if(EnvP1FloorActive())EnvP1EffectsTick(dt);
    if (s_e.f4StabilizeT > 0.0f) s_e.f4StabilizeT = fmaxf(0.0f, s_e.f4StabilizeT - dt);
    if (s_e.hideAnimDur > 0.0f && s_e.hideAnimT < s_e.hideAnimDur)
        s_e.hideAnimT = fminf(s_e.hideAnimDur, s_e.hideAnimT + dt);

    /* F5 Spatial Gate 1.2s activation & 12s cooldown */
    s_e.gateBlockedPulse=fmaxf(0,s_e.gateBlockedPulse-dt);
    if (s_e.gate.cooldown > 0.0f) s_e.gate.cooldown = fmaxf(0.0f, s_e.gate.cooldown - dt);
    if (s_e.gate.castT > 0.0f) {
        s_e.gate.castT -= dt;
        if (s_e.gate.castT <= 0.0f) {
            s_e.gate.castT = 0.0f;
            float dx = s_e.gate.castFromB ? s_e.gate.ax : s_e.gate.bx;
            float dy = s_e.gate.castFromB ? s_e.gate.ay : s_e.gate.by;
            float sx=s_e.gate.castFromB?s_e.gate.bx:s_e.gate.ax;
            float sy=s_e.gate.castFromB?s_e.gate.by:s_e.gate.ay;
            if (hiddenIn<0 && Dist2(posX,posY,sx,sy)<=6.25f && HasLOS(posX,posY,sx,sy) &&
                Env256SpatialGateDestinationSafe(dx, dy) && s_e.gate.usesLeft > 0 &&
                (s_e.gate.unlocked||stamina>=25.f)) {
                if(EnvP5Generation()&&!s_e.gate.unlocked){s_e.gate.unlocked=1;PlayerSpendStamina(25);}
                if(EnvP5Generation()&&hatchCount&&roomTheme.theme==HATCH_BRICK){
                    HatchSetState(0,HATCH_FIRED);roomTheme.spent=1;
                }
                posX = dx; posY = dy;
                s_e.gate.usesLeft--;
                s_e.gate.cooldown = 12.0f;
                MakeNoise(dx, dy, 18.0f);
                AudioPlayWorld(SFX_POWER, dx, dy, 0.70f, 18.0f, 2);
            }else if(EnvP5Generation()){
                if(!Env256SpatialGateDestinationSafe(dx,dy)){s_e.gateBlockedPulse=3.f;s_e.gateBlockedEnd=s_e.gate.castFromB?1:2;}
                if(!s_e.gate.unlocked&&hatchCount&&roomTheme.theme==HATCH_BRICK)HatchSetState(0,HATCH_SEALED);
            }
        }
    }

    Env256F8Advance(dt,NULL,NULL);

    /* F6 low-frequency non-lethal atmospheric hallucinations */
    if (CanityRules256Active() && s_e.covenant != COV_NONE) {
        s_e.madnessHallucinationCd -= dt;
        if (s_e.madnessHallucinationCd <= 0.0f) {
            s_e.madnessHallucinationCd = 24.0f;
            AudioPlayWorld(SFX_STEP, posX + 3.0f, posY - 2.0f, 0.20f, 10.0f, 1);
        }
    }

    for(int k=5;k<9;k++)s_e.cartStun[k]=fmaxf(0,s_e.cartStun[k]-dt);
    /* 18 interactive environment objects */
    for (int i = 0; i < s_e.objCount; i++) {
        EnvWorldObject *o = &s_e.objs[i];
        if (!o->active) continue;
        if (o->cooldown > 0.0f) o->cooldown = fmaxf(0.0f, o->cooldown - dt);
        if(o->kind==ENV_OBJ_MINE_CART && o->cart.mode && EnvP1FloorActive()){Cart260Tick(o,dt);continue;}
        if (o->sway > 0.0f) o->sway = fmaxf(0.0f, o->sway - dt * 1.5f);
        if(EnvP1FloorActive()&&p1SpecialTick(i,o,dt))continue;
        if (o->timer > 0.0f) {
            float previous=o->timer;
            o->timer -= dt;
            /* Real 10s alarm, not a single start click: 8/6/4/2s remaining.
               Derive phase from the saved timer; no duplicate pulse on load. */
            if(o->kind==ENV_OBJ_FIRE_ALARM && o->state && o->timer>0 &&
               (int)ceilf(o->timer*.5f)<(int)ceilf(previous*.5f)) {
                SoundFixturePulse(SK_ALARM,o->x,o->y);
                AudioPlayWorld(SFX_SCREAM,o->x,o->y,.55f,26.f,2);
            }
            if (o->timer <= 0.0f) {
                o->timer = 0.0f;
                if (o->kind == ENV_OBJ_MECH_CLOCK && o->state) {
                    if(o->p1.flags&P5_EPOCH)p4Commit(i,0);
                    if(EnvP1FloorActive())EnvP1FixtureSound(SK_PIPE,o->x,o->y,18.f,-1);
                    else SoundFixturePulse(SK_PIPE,o->x,o->y);
                    AudioPlayWorld(SFX_ECHO, o->x, o->y, 0.65f, 18.0f, 2);
                }
                if(o->kind==ENV_OBJ_ROLL_SHUTTER)p1Invalidate();
                if (o->kind == ENV_OBJ_LIGHT_SWITCH || o->kind == ENV_OBJ_STEAM_VALVE || o->kind == ENV_OBJ_ROLL_SHUTTER ||
                    o->kind == ENV_OBJ_FIRE_ALARM || o->kind == ENV_OBJ_MECH_CLOCK)
                    o->state = 0;
            }
        }
    }
}

/* Rehydrate by fixture identity, never deserialize an in-memory C struct. */
static unsigned EnvMs(float t){
    return (unsigned)(fminf(120.f,fmaxf(0.f,t))*1000.f+.5f);
}
static float EnvSeconds(unsigned ms){return ms<=120000?ms*.001f:0.f;}
static unsigned EnvPoint(float x,float y){
    return ((unsigned)(x*100.f+.5f)&65535u)|((unsigned)(y*100.f+.5f)<<16);
}
static int EnvReadPoint(unsigned key,float *x,float *y){
    float a=(key&65535u)*.01f,b=(key>>16)*.01f;
    if(a<1||b<1||a>=MAP_WIDTH-1||b>=MAP_HEIGHT-1||worldMap[(int)b][(int)a])return 0;
    *x=a;*y=b;return 1;
}
void Env256Capture(unsigned int *w){
    memset(w,0,ENV256_SAVE_WORDS*sizeof *w);
    w[0]=currentLevel;w[1]=(unsigned)roomSeedUsed;
    w[2]=g_c256.runUidLo;w[3]=g_c256.runUidHi;
    w[4]=s_e.covenant;w[5]=EnvMs(s_e.f4StabilizeT);
    w[6]=s_e.gate.unlocked;w[7]=s_e.gate.usesLeft;w[8]=EnvMs(s_e.gate.cooldown);
    w[9]=s_e.f8Used;w[10]=EnvMs(s_e.f8Timer);
    w[11]=EnvPoint(s_e.f8LureX,s_e.f8LureY);w[12]=EnvPoint(s_e.f8LockX,s_e.f8LockY);
    w[13]=EnvMs(s_e.f8LurePulseT);
    w[14]=phaseOwned && phaseBeacons>0 ? (unsigned)phaseCharges : 0;
    w[15]=EnvMs(Tact256PhaseCooldownLeft());
    if(isEndlessRun)Sys256ExportBoons(w+ENV256_BASE_WORDS);
    for(int i=0;i<s_e.objCount;i++){
        const EnvWorldObject *o=&s_e.objs[i];
        if((unsigned)o->kind>=18 ||
           (g_c256.mapGenVersion==CANITY_MAPGEN_256_DENSE && !o->active))continue;
        unsigned *q=w+16+6*o->kind;
        q[0]=EnvPoint(o->x,o->y);q[1]=o->state;q[2]=EnvMs(o->timer);
        q[3]=EnvMs(o->cooldown);q[4]=o->usesLeft;
        q[5]=o->dirX>0?1:o->dirX<0?2:o->dirY>0?3:4;
    }
}
static void RestoreDenseObjectLayout(const unsigned int* w){
    if(g_c256.mapGenVersion!=CANITY_MAPGEN_256_DENSE)return;
    s_e.objCount=0;
    int theme=roomTheme.active?roomTheme.theme:0;
    for(int i=0;i<7;i++){
        EnvObjectKind kind=FixtureFloorKind(theme,i);
        const unsigned *q=w+16+6*kind;
        float x,y;
        if(q[1]>1 || q[5]<1 || q[5]>4 || !EnvReadPoint(q[0],&x,&y))continue;
        float dx=q[5]==1?1.f:q[5]==2?-1.f:0.f;
        float dy=q[5]==3?1.f:q[5]==4?-1.f:0.f;
        PushObj(kind,x,y,dx,dy,FixtureDefaultUses(kind));
    }
}
static void Env256RestoreShared(const unsigned int *w,int bodies){
    if(w[0]!=(unsigned)currentLevel || w[1]!=(unsigned)roomSeedUsed ||
       w[2]!=g_c256.runUidLo || w[3]!=g_c256.runUidHi)return;
    Tact256RestorePhaseCooldown(w[15]);
    if(isEndlessRun)Sys256ImportBoons(w+ENV256_BASE_WORDS,currentLevel);
    if(phaseBeacons>0 && w[14]>=1 && w[14]<=2){phaseOwned=1;phaseCharges=(int)w[14];}
    if(w[4]<=COV_PREY)s_e.covenant=(EnvMadnessCovenant)w[4];
    s_e.f4StabilizeT=fminf(30.f,EnvSeconds(w[5]));
    if(s_e.gate.active && w[6]==1 && w[7]<=2){
        s_e.gate.unlocked=1;s_e.gate.usesLeft=(int)w[7];
        s_e.gate.cooldown=fminf(12.f,EnvSeconds(w[8]));
    }
    if(s_e.isFinalFloor && w[9]>=F8_CTRL_POWER && w[9]<=F8_CTRL_LOCKDOWN){
        s_e.f8Used=(EnvF8ControlKind)w[9];s_e.f8Timer=fminf(30,EnvSeconds(w[10]));
        s_e.f8LurePulseT=EnvSeconds(w[13]);
        if(w[9]==F8_CTRL_LURE && !EnvReadPoint(w[11],&s_e.f8LureX,&s_e.f8LureY))s_e.f8Timer=0;
        if(w[9]==F8_CTRL_LOCKDOWN && EnvReadPoint(w[12],&s_e.f8LockX,&s_e.f8LockY))
            s_e.f8LockActive=s_e.f8Timer>0 && Dist2(posX,posY,s_e.f8LockX,s_e.f8LockY)>.64f;
    }
    if(!bodies)return;
    RestoreDenseObjectLayout(w);
    for(int i=0;i<s_e.objCount;i++){
        EnvWorldObject *o=&s_e.objs[i];
        if((unsigned)o->kind>=18)continue;
        int duplicates=0;
        for(int j=0;j<s_e.objCount;j++)if(s_e.objs[j].active && s_e.objs[j].kind==o->kind)duplicates++;
        if(duplicates!=1)continue; /* No stable ordinal in old records: never fan one reward out. */
        const unsigned *q=w+16+6*o->kind;
        float x,y;
        if(q[1]>1 || q[5]<1 || q[5]>4 || !EnvReadPoint(q[0],&x,&y))continue;
        /* Old installations allowed walking through a shelf. Never restore a
           new solid underneath a saved player or across a required passage. */
        if(o->kind==ENV_OBJ_MOVABLE_SHELF &&
           (Dist2(posX,posY,x,y)<.36f || !FixtureAllowsBypass(x,y))){
            if(g_c256.mapGenVersion==CANITY_MAPGEN_256_DENSE ||
               Dist2(posX,posY,o->x,o->y)<.36f)o->active=0;
            continue;
        }
        o->x=x;o->y=y;
        o->state=(int)q[1];o->timer=EnvSeconds(q[2]);o->cooldown=EnvSeconds(q[3]);
        if(EnvP1FloorActive() && o->kind==ENV_OBJ_LIGHT_SWITCH){
            o->timer=o->state?fminf(60.f,o->timer):0.f;
            o->state=o->timer>0.f;
        }
        if(q[4]<=(unsigned)o->usesLeft)o->usesLeft=(int)q[4];
        o->dirX=q[5]==1?1:q[5]==2?-1:0;o->dirY=q[5]==3?1:q[5]==4?-1:0;
        if(o->kind==ENV_OBJ_ROLL_SHUTTER && o->state &&
           (ShutterOccupied(o,posX,posY) || !ShutterBypassNow(o))){
            o->state=0;o->timer=0;
        }
    }
}

void Env256Restore(const unsigned *w){Env256RestoreShared(w,1);}
void EnvP1RestoreLegacyHeader(const unsigned *w){Env256RestoreShared(w,0);}

#ifdef _WIN32
#include "network/net_room_image.h"
/* Mutable room-owned simulation state; do not include OS handles or profiles. */
void RoomFields_environment_256(RoomImageVisitor visit,void *ctx) {
#define FIELD(v) visit(ctx,&(v),sizeof(v))
    FIELD(s_e); FIELD(field); FIELD(fieldBeforeCollapse); FIELD(preCollapse);
    FIELD(p1Epoch); FIELD(p5Legacy); FIELD(s_buildGeneratedFloor);
#undef FIELD
}
#endif
