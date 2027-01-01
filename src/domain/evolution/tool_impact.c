#include "bench.h"
#include "combat_p6_wire.h"
#include "map_rooms.h"
#include "airlock.h"
#include "station_combat_p6.h"
#include "throwing_runtime.h"
#include "training_drills_256.h"
#include "vertical258.h"
#include "render.h"
#include "bestiary.h"
#include "system_256.h"
#include "skills.h"
#include "progression.h"
#include "run_stats.h"
/* Inventory commits only after successful direct application or pool allocation.
 * Ordinary thrown tools can miss; tether/trace/solvent validate before use. */
#include "common.h"
#include "tactical_tools.h"
#include "monster_evolution.h"
#include "config_256.h"
#include "predatory_256.h"
#include "tactical_256.h"
#include "threat_tier.h"
#include "state.h"
#include "player_api.h"
#include "world_api.h"
#include "entity.h"
#include "control_effect.h"
#include "audio.h"
#include "loop_api.h"
#include "lang.h"
#include "present_api.h"
#include "mimic.h"
#include "warden.h"
static ToolZone jammerEffect;
void TacticalResetJammer(void) { jammerEffect.ttl=0;CombatDustReset(); }
static CombatDustWire combatDust[COMBAT_DUST_LIMIT];
typedef char DustMatchesContainerCapacity[(COMBAT_DUST_LIMIT>=MAX_CONTAINERS)?1:-1];
static uint32_t FloatBits(float value){uint32_t bits;memcpy(&bits,&value,sizeof bits);return bits;}
static float BitsFloat(uint32_t bits){float value;memcpy(&value,&bits,sizeof bits);return value;}
static int DustPointValid(float x,float y){return isfinite(x)&&isfinite(y)&&x>=0&&x<MAP_WIDTH&&y>=0&&y<MAP_HEIGHT;}
void CombatDustReset(void){memset(combatDust,0,sizeof combatDust);}
void CombatDustTick(float dt){
    for(int i=0;i<COMBAT_DUST_LIMIT;i++)if(combatDust[i].ttl){
        float t=BitsFloat(combatDust[i].ttl)-dt;
        if(t<=.0001f)combatDust[i]=(CombatDustWire){0};
        else combatDust[i].ttl=FloatBits(t);
    }
}
/* Crates are keyed by floor-local birth coordinates, updated only when
   the owning movement transaction relocates them; array reorder is irrelevant. */
float CombatDustRemaining(float x,float y){
    const uint32_t a=FloatBits(x),b=FloatBits(y);
    for(int i=0;i<COMBAT_DUST_LIMIT;i++)if(combatDust[i].ttl && combatDust[i].x==a && combatDust[i].y==b)return BitsFloat(combatDust[i].ttl);
    return 0;
}
void CombatDustMark(float x,float y,float seconds){
    if(!DustPointValid(x,y)||!isfinite(seconds)||seconds<=0)return;
    const uint32_t a=FloatBits(x),b=FloatBits(y);
    int vacant=-1;
    for(int i=0;i<COMBAT_DUST_LIMIT;i++){
        if(!combatDust[i].ttl){if(vacant<0)vacant=i;}
        else if(combatDust[i].x==a && combatDust[i].y==b){combatDust[i].ttl=FloatBits(fmaxf(seconds,BitsFloat(combatDust[i].ttl)));return;}
    }
    if(vacant>=0)combatDust[vacant]=(CombatDustWire){a,b,FloatBits(seconds)};
}
void CombatDustRelocate(float ox,float oy,float x,float y){
    if((ox==x&&oy==y)||!DustPointValid(x,y))return;
    const uint32_t a=FloatBits(ox),b=FloatBits(oy);
    for(int i=0;i<COMBAT_DUST_LIMIT;i++)if(combatDust[i].ttl&&combatDust[i].x==a&&combatDust[i].y==b){
        float t=BitsFloat(combatDust[i].ttl);combatDust[i]=(CombatDustWire){0};
        CombatDustMark(x,y,t);return;
    }
}
void CombatP6Capture(CombatP6Wire *w){
    memset(w,0,sizeof *w);w->version=1;w->floor=currentLevel;w->seed=(uint32_t)roomSeedUsed;
    w->scavSeconds=FloatBits(ScavengerSlowRemaining());
    memcpy(w->dust,combatDust,sizeof combatDust);
}

void CombatP6Restore(const CombatP6Wire *w){
    CombatDustReset();ScavengerSlowClear();
    if(CombatP6Validate(w) && w->floor==currentLevel && w->seed==(uint32_t)roomSeedUsed){
        memcpy(combatDust,w->dust,sizeof combatDust);
        ScavengerSlowApply(BitsFloat(w->scavSeconds));
        memset(tactical.dust,0,sizeof tactical.dust);
    }else if(!w && CanityRules256Active()){
        for(int i=0;i<containerCount&&i<12;i++)
            if(containers[i].active&&!containers[i].searched)CombatDustMark(containers[i].x,containers[i].y,tactical.dust[i]);
        memset(tactical.dust,0,sizeof tactical.dust);
        ScavengerSlowMigrate();
    }
    if(air.phase==AIR_READY)ScavengerSlowClear();
}

float TacticalJammerEffect(float *x,float *y) {
    *x=jammerEffect.x;*y=jammerEffect.y;
    return jammerEffect.ttl/.72f;
}
static void Failed(const char *en, const char *zh) {
    pickupMsg = Tr(en, zh);
    pickupMsgTimer = 1.5f;
    uiDirty = 1;
}
#include "vertical258.h"
#include "environment_256.h"
#include "environment_facility_p1.h"
int EnvP5MagneticTrigger(int index,int commit);
float TacticalFootstepMul(float x, float y, float hush) {
    float footMul = CanityRules256Active() ? 0.10f : 0.20f; /* 8.2: -90% footsteps */
    float best = ProgressionInAcousticLink(x, y) ? fminf(hush, footMul) : hush;
    for (int i = 0; i < 2; i++)
        if (tactical.acoustic[i].ttl > 0 &&
            Dist2(x, y, tactical.acoustic[i].x, tactical.acoustic[i].y) <=
                ProgressionToolValue(PG_DAMP_RADIUS) * ProgressionToolValue(PG_DAMP_RADIUS) &&
            (!EnvP1FloorActive() || VerticalContact(x,y,tactical.acoustic[i].x,tactical.acoustic[i].y)) && HasLOS(x, y, tactical.acoustic[i].x, tactical.acoustic[i].y))
            best = fminf(best, footMul);
    return best / fmaxf(.01f, hush);
}
/* Newly emitted non-footstep sounds are absorbed too; existing heard events
 * and contact attacks are deliberately not erased. Solid walls block the field. */
float TacticalNoiseMul(float x, float y) {
    float noiseMul = CanityRules256Active() ? 0.25f : 0.30f; /* 8.2: -75% other new sounds */
    if (ProgressionInAcousticLink(x, y))
        return noiseMul;
    for (int i = 0; i < 2; i++) {
        const ToolZone *z = &tactical.acoustic[i];
        if (z->ttl > 0 &&
            Dist2(x, y, z->x, z->y) <=
                ProgressionToolValue(PG_DAMP_RADIUS) * ProgressionToolValue(PG_DAMP_RADIUS) &&
            (!EnvP1FloorActive() || VerticalContact(x,y,z->x,z->y)) && HasLOS(x, y, z->x, z->y))
            return noiseMul;
    }
    return 1;
}
int TacticalEmergencySolvent(void) {
    if (ControlCurrent() != CTRL_SPIDER_WEB || tactical.inventory[TOOL_SOLVENT] <= 0)
        return 0;
    int bound = SkillOwned(SK_NIGHTWALKER) || throwSelected == TOOL_FIRST_ITEM + TOOL_SOLVENT;
    for (int i = 0; i < 4; i++)
        bound |= tactical.quick[i] == TOOL_FIRST_ITEM + TOOL_SOLVENT;
    if (!bound || !ControlUseSolvent(ProgressionToolValue(PG_SOLVENT_TIME)))
        return 0;
    InventoryConsume(TOOL_FIRST_ITEM+TOOL_SOLVENT);
    Sys256DossierCounterType(BST_ID_SPIDER,BST_COUNTER_SOLVENT);
    return 1;
}
void TacticalTick(float dt) {
    if (CanityRules256Active()) Tact256Tick(dt);
    jammerEffect.ttl=fmaxf(0,jammerEffect.ttl-dt);
    if (tactical.solvent.ttl > 0) {
        tactical.solvent.ttl = fmaxf(0, tactical.solvent.ttl - dt);
        if(EvolutionClearWeb(tactical.solvent.x, tactical.solvent.y, 2.5f)>0)
            Sys256DossierCounterType(BST_ID_SPIDER,BST_COUNTER_SOLVENT);
    }
    for (int i = 0; i < 2; i++)
        tactical.acoustic[i].ttl = fmaxf(0, tactical.acoustic[i].ttl - dt);
    CombatDustTick(dt);
    for (int i = 0; i < 12; i++)
        tactical.dust[i] = fmaxf(0, tactical.dust[i] - dt);
    tactical.prismFlicker = fmaxf(0, tactical.prismFlicker - dt);
}
int TacticalTetherTarget(void){
    if(CollectorMagneticPull(0))return -3;
    if(!CanityRules256Active())return -1;
    if(Tact256TetherDetectFakeCoins(posX,posY,ProgressionToolValue(PG_TETHER_RANGE)))return -2;
    int best=-1;float score=1e9f;
    float reach=ProgressionToolValue(PG_TETHER_RANGE);
    if(!EnvP1FloorActive())return -1;
    for(int i=0;i<Env256WorldObjectCount();i++){
        const EnvWorldObject *o=Env256WorldObjectAt(i);
        if(!o || !o->active || (o->kind!=ENV_OBJ_IRON_CHAIN && o->kind!=ENV_OBJ_MECH_CLOCK))continue;
        float x=o->x-posX,y=o->y-posY,d2=x*x+y*y,t=x*dirX+y*dirY;
        if(d2>reach*reach || t<=0 || fabsf(x*dirY-y*dirX)>.28f ||
           VHDeck((int)posX,(int)posY)!=VHDeck((int)o->x,(int)o->y)||
           !VerticalContact(posX,posY,o->x,o->y)||!HasLOS(posX,posY,o->x,o->y)||
           !EnvP5MagneticTrigger(i,0))continue;
        if(d2<score){best=i;score=d2;}
    }
    return best;
}
int TacticalTryUse(int item, float charge) {
    if(AirP6External()&&air.phase)return 0; /* station input owns local effects */
    int tool = item - TOOL_FIRST_ITEM;
    if (tool < 0 || tool >= TOOL_COUNT || tactical.inventory[tool] <= 0)
        return 0;
    if (tool == TOOL_TETHER) {
        int target=TacticalTetherTarget();
        if(target==-3 && CollectorMagneticPull(1))
            Sys256DossierCounterActor(EVO_COLLECTOR,BST_COUNTER_MAGNET);
        else if(target==-2 && Tact256TetherDisruptFakeCoins(posX,posY,ProgressionToolValue(PG_TETHER_RANGE))){
            Sys256DossierCounterType(BST_ID_COLLECTOR,BST_COUNTER_MAGNET);PlaySfx(SFX_GLASS,.5f);
        }else if(target>=0 && EnvP5MagneticTrigger(target,1)){
            const EnvWorldObject *o=Env256WorldObjectAt(target);
            pickupMsg=o&&o->kind==ENV_OBJ_MECH_CLOCK?((o->p1.flags&P5_EPOCH)?Tr("CLOCK RANG","钟已敲响"):Tr("CLOCK WOUND","钟已上弦")):Tr("CHAIN ARMED","铁链已启动");pickupMsgTimer=1.2f;
        }else{
            Failed("NO VALID MAGNETIC TARGET","没有可牵引的目标");return 0;
        }
        InventoryConsume(TOOL_FIRST_ITEM+tool);return 1;
    }
    if (tool == TOOL_TRACE) {
        if (!MonsterTierAtLeast(1) && !CanityRules256Active()) {
            Failed("NO OLD HIDE TRACE", "当前档位没有回查痕迹");
            return 0;
        }
        int best = -1;
        float dist = ProgressionToolValue(PG_TRACE_RANGE) * ProgressionToolValue(PG_TRACE_RANGE);
        for (int i = 0; i < hideSpotCount; i++)
            if (hideSpots[i].active && EvolutionHideRemembered(i) &&
                HasLOS(posX, posY, hideSpots[i].x, hideSpots[i].y)) {
                float d = Dist2(posX, posY, hideSpots[i].x, hideSpots[i].y);
                if (d <= dist) {
                    best = i;
                    dist = d;
                }
            }
        int canCalmAlert = CanityRules256Active() && Pred256ScavAlert() > 0.0f && Pred256ScavAlert() < 100.0f;
        if (best < 0 && !canCalmAlert) {
            Failed("NO OLD HIDE TRACE", "附近没有旧藏点痕迹");
            return 0;
        }
        if (best >= 0) EvolutionForgetHide(best);
        Sys256DossierCounterType(BST_ID_SCAVENGER,BST_COUNTER_ERASER);
        if (CanityRules256Active()) {
            /* 8.2 Trace Eraser: alert -25 when below 100 + 8s -60% new traces; never erases witnessed chase. */
            if (Pred256ScavAlert() < 100.0f)
                Pred256ScavSetAlertForTest(Pred256ScavAlert() - 25.0f);
            Tact256TriggerTraceSuppress(8.0f);
        }
        InventoryConsume(TOOL_FIRST_ITEM+tool);
        return 1;
    }
    if (tool == TOOL_SOLVENT) {
        if (TacticalEmergencySolvent())
            return 1;
        float tx = 0.0f, ty = 0.0f;
        int found = 0;
        float nearest=25;
        for(int i=0;i<2;i++) {
            const EvoZone *zone=&evolution.zones[i];
            float dx=zone->x-posX,dy=zone->y-posY,distance=dx*dx+dy*dy;
            if(zone->ttl<=0 || distance>nearest ||
                dx*dirX+dy*dirY<sqrtf(distance)*.6f ||
                !HasLOS(posX,posY,zone->x,zone->y))continue;
            tx=zone->x; ty=zone->y; found=1;
            nearest=distance;
        }
        if (CanityRules256Active()) {
            for (int i = 0; i < PRED_WEB_MAX; i++) {
                const PredWebPatch *w = Pred256WebPatchAt(i);
                if (!w || w->ttl <= 0.0f) continue;
                float dx = w->x - posX, dy = w->y - posY, distance = dx * dx + dy * dy;
                if (distance > nearest || dx * dirX + dy * dirY < sqrtf(distance) * .6f ||
                    !HasLOS(posX, posY, w->x, w->y)) continue;
                tx = w->x; ty = w->y; found = 1;
                nearest = distance;
            }
        }
        if (!found) {
            Failed("NO WEB IN REACH", "投掷范围内没有蛛网");
            return 0;
        }
        if(nearest<=6.25f){
            TacticalImpact(TOOL_SHOT_FIRST+tool,tx,ty);
            InventoryConsume(TOOL_FIRST_ITEM+tool);
            totalThrown++;
            PlaySfx(SFX_THROW,.4f);
            return 1;
        }
    }
    int freeSlot = -1, acoustic = 0;
    for (int i = 0; i < MAX_SHOTS; i++) {
        if (!shot[i].active)
            freeSlot = i;
        else if (shot[i].kind == TOOL_SHOT_FIRST + TOOL_ACOUSTIC)
            acoustic++;
    }
    if (tool == TOOL_ACOUSTIC) {
        for (int i = 0; i < 2; i++)
            acoustic += tactical.acoustic[i].ttl > 0;
        if (acoustic >= 2) {
            Failed("DAMPENER AREAS FULL", "吸声区域已满");
            return 0;
        }
    }
    float x = posX + dirX * .25f, y = posY + dirY * .25f;
    if(VHVolume()){x=posX;y=posY;}
    if (freeSlot < 0 || Blocked(x, y)) {
        Failed("NO ROOM", "没有安全投掷空间");
        return 0;
    }
    Shot q;
    if(!ThrowBuildFlight(item,charge,x,y,dirX,dirY,&q))return 0;
    shot[freeSlot]=q;
    InventoryConsume(TOOL_FIRST_ITEM+tool);
    totalThrown++;
    PlaySfx(SFX_THROW, .4f);
    return 1;
}
static int ResolveToolLanding(float *x,float *y) {
    if (!isfinite(*x) || !isfinite(*y) || ShotBlocked(*x,*y)) return 0;
    if (!Blocked(*x,*y)) return 1;
    /* Old in-flight saves can start beside a corner. Stay on the same side. */
    static const float direction[8][2]={{1,0},{.707f,.707f},{0,1},{-.707f,.707f},
        {-1,0},{-.707f,-.707f},{0,-1},{.707f,-.707f}};
    for (int step=1;step<=6;step++) for (int i=0;i<8;i++) {
        float px=*x+direction[i][0]*step*.10f, py=*y+direction[i][1]*step*.10f;
        if (!Blocked(px,py) && HasLOS(*x,*y,px,py)) {
            *x=px; *y=py;
            return 1;
        }
    }
    return 0;
}

int TacticalInterruptWarden(float x,float y,float radius) {
    if (!WardenActive() || AirP6LocalActor(5,NULL,NULL) || Dist2(x,y,WardenX(),WardenY())>radius*radius ||
        !VerticalContact(x,y,WardenX(),WardenY()) || !HasLOS(x,y,WardenX(),WardenY())) return 0;
    EvoActor *actor=&evolution.actors[EVO_WARDEN];
    if (actor->resist>0) return -1;
    float scale = CanityRules256Active() ? Pred256ControlScale(EVO_WARDEN, PRED_CC_JAM) : 1.0f;
    if (scale <= 0.0f) return -1;
    actor->resist = CanityRules256Active() ? 18.0f : (float)JAMMER_RESIST_SECONDS;
    actor->signal=ProgressionToolValue(PG_JAM_TIME);
    actor->flags|=8;
    if (actor->phase==2 || (CanityRules256Active() && actor->phase==3)) {
        actor->phase=0;
        actor->flags|=2;
        EvolutionRelease(EVO_WARDEN);
    }
    if (CanityRules256Active()) {
        actor->signal *= scale;
        Pred256ControlRecord(EVO_WARDEN, PRED_CC_JAM, actor->signal);
        Pred256SetWardenScanning(0);
        Pred256ReleaseSpecial(EVO_WARDEN);
        Pred256SetAction(EVO_WARDEN, PRED_ACT_STAGGER, actor->signal);
    }
    actor->aux=0;
    return 1;
}

void TacticalImpact(int kind, float x, float y) {
    int tool = kind - TOOL_SHOT_FIRST;
    if (tool < 0 || tool >= TOOL_COUNT)
        return;
    if (!ResolveToolLanding(&x,&y))
        return;
    if (tool == TOOL_ACOUSTIC) {
        for (int i = 0; i < 2; i++)
            if (tactical.acoustic[i].ttl <= 0) {
                tactical.acoustic[i] =
                    (ToolZone){x, y, ProgressionToolValue(PG_DAMP_TIME), TOOL_ACOUSTIC};
                    if(PracticeDrillActive256() && Sys256TrainingCfg()->activeDrill==TRAIN_DRILL_LURE_SOUND){
                        pickupMsg=Tr("DAMPENER ACTIVE / SOUND REDUCED","吸声区域已开启 / 声音减弱");pickupMsgTimer=1.6f;
                    }
                break;
            }
    } else if (tool == TOOL_SOLVENT) {
        if(EvolutionClearWeb(x, y, 2.5f)>0)Sys256DossierCounterType(BST_ID_SPIDER,BST_COUNTER_SOLVENT);
        tactical.solvent = (ToolZone){x, y, 1.5f, TOOL_SOLVENT};
        if (CanityRules256Active())
            Tact256AddWebBanZone(x, y, 2.5f, 6.0f); /* 8.2: 6s local web-ban */
    } else if (tool == TOOL_PRISM) {
        float prismR2 = CanityRules256Active() ? (1.8f * 1.8f) : 2.25f;
        if (CanityRules256Active()) {
            int wasDim=Pred256LightDimFactor()<1.0f;
            float before=Pred256EclipseRemaining();
            Pred256CancelLightDim();
            Pred256ShortenEclipse(3.0f);
            if(wasDim || Pred256EclipseRemaining()<before)
                Sys256DossierCounterType(BST_ID_LIGHT,BST_COUNTER_PRISM);
        }
        for (int i = 0; i < LIGHTBEAST_MAX; i++)
            if (lightBeasts[i].active && !AirP6LocalActor(EVO_LIGHT+i,NULL,NULL) && Dist2(x, y, lightBeasts[i].x, lightBeasts[i].y) <= prismR2 &&
                VerticalContact(x,y,lightBeasts[i].x,lightBeasts[i].y) && HasLOS(x, y, lightBeasts[i].x, lightBeasts[i].y)) {
                EvoActor *a = &evolution.actors[EVO_LIGHT + i];
                if (a->resist > 0)
                    continue;
                float blindDur = CanityRules256Active()
                    ? Tact256PrismBlindSeconds(CurrentRunThreatTier()) + BenchTacticalBonus(BENCH_BLIND_TIME)
                    : ProgressionToolValue(PG_BLIND_TIME);
                if (CanityRules256Active()) {
                    float scale = Pred256ControlScale(EVO_LIGHT + i, PRED_CC_BLIND);
                    if (scale <= 0.0f) continue;
                    blindDur *= scale;
                    Pred256ControlRecord(EVO_LIGHT + i, PRED_CC_BLIND, blindDur);
                    Pred256ReleaseSpecial(EVO_LIGHT + i);
                    Pred256SetAction(EVO_LIGHT + i, PRED_ACT_STAGGER, blindDur);
                }
                a->resist=10;
                Sys256DossierCounterActor(EVO_LIGHT+i,BST_COUNTER_PRISM);
                a->signal = blindDur;
                if (SkillOwned(SK_BREAKER)) {
                    a->flags |= 16u;
                    a->x = x;
                    a->y = y;
                }
                a->flags |= 8;
                a->phase = 0;
                a->aux = 0;
                a->timer = 0;
                lightBeasts[i].pathLen = lightBeasts[i].pathIdx = 0;
                lightBeasts[i].state = 0;
                lightBeasts[i].tx = lightBeasts[i].x;
                lightBeasts[i].ty = lightBeasts[i].y;
                EvolutionRelease(EVO_LIGHT + i);
            }
        if (flashlightOn && Dist2(posX, posY, x, y) < 2.25f)
            tactical.prismFlicker = .5f;
    } else if (tool == TOOL_REVEAL) {
        if (CanityRules256Active()) {
            /* 8.2 Reveal Dust: 1.8-cell visible field for 15s (crates, webs, mimic trails). */
            float dur = ProgressionToolValue(PG_DUST_TIME);
            Tact256AddDustField(x, y, 1.8f, dur);
            for(int m=0;m<mimicCount;m++)if(mimics[m].state==MIM_DISGUISED &&
                Dist2(x,y,mimics[m].x,mimics[m].y)<=1.8f*1.8f &&
                HasLOS(x,y,mimics[m].x,mimics[m].y))
                    Sys256DossierCounterActor(EVO_MIMIC+m,BST_COUNTER_DUST);
            for (int i = 0; i < containerCount && i < MAX_CONTAINERS; i++)
                if (containers[i].active && !containers[i].searched &&
                    Dist2(x, y, containers[i].x, containers[i].y) <= 1.8f * 1.8f &&
                    VerticalContact(x,y,containers[i].x,containers[i].y) && HasLOS(x, y, containers[i].x, containers[i].y))
                    CombatDustMark(containers[i].x,containers[i].y,dur);
        } else {
            int best = -1;
            float dist = 6.25f;
            for (int i = 0; i < containerCount; i++)
                if (containers[i].active && !containers[i].searched &&
                    HasLOS(x, y, containers[i].x, containers[i].y)) {
                    float d = Dist2(x, y, containers[i].x, containers[i].y);
                    if (d < dist) {
                        best = i;
                        dist = d;
                    }
                }
            if (best >= 0 && best<12)
                tactical.dust[best] = ProgressionToolValue(PG_DUST_TIME);
        }
    } else if (tool==TOOL_JAMMER) {
        jammerEffect=(ToolZone){x,y,.72f,TOOL_JAMMER};
        float jamR = CanityRules256Active()
            ? (RunSkillOwned(IR_WIDEPULSE) ? 3.5f : 3.0f)
            : (RunSkillOwned(IR_WIDEPULSE) ? 3.0f : 2.5f);
        int interrupted=TacticalInterruptWarden(x,y,jamR);
        if(interrupted>0)Sys256DossierCounterActor(EVO_WARDEN,BST_COUNTER_PULSE);
        if (interrupted<0) Failed("WARDEN RESISTS JAMMER", "守门人抵抗干扰");
        /* 8.2 Circuit Jammer produces a loud burst (risky vs Hunter unless covered by Dampener). */
        if (CanityRules256Active())
            MakeNoise(x, y, 16.0f);
        AudioPlayWorld(SFX_POWER,x,y,.45f,6,1);
        SpawnParticles(x,y,0);
        return;
    }
    AudioPlayWorld(SFX_ECHO, x, y, .25f, 5, 1);
}
