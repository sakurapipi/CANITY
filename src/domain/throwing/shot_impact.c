#include "training_drills_256.h"
#include "vertical258.h"
#include "system_256.h"
#include "throwing_runtime.h"
#include "render.h"
#include "airlock.h"
#include "station_combat_p6.h"
#include "echo_marks.h"
#include "phase.h"
#include "player_api.h"
#include "loop_api.h"
#include "world_api.h"
#include "present_api.h"
#include "item_effects.h"
#include "throwing.h"
#include "environment_effects_p1.h"
#include "audio.h"
#include "entity.h"
#include "state.h"
#include "tactical_tools.h"
#include "weapons.h"
#include "spider.h"
#include "config_256.h"
#include "predatory_256.h"
#include "tactical_256.h"
#include "environment_256.h"
#include "warden.h"
#include "mimic.h"
#include "lang.h"
#include "run_stats.h"

extern int chargeBonus(float);

/* ==================================================================
 * 2026-11-05：**投石 → 破门石**（方案 B）
 * ------------------------------------------------------------------
 * 用户原话：「局里有个叫投石的技能的设计是怎么样的」→ 结论是它没有
 * 不可替代的功能（噪音输给诱饵、功能性输给烟雾/胶水）。
 *
 * 现在给它一件**别的道具都做不到**的事：
 *     丢过去的石头砸在锁箱上 → 锁直接崩开，跳过锁盘小游戏。
 *
 * 为什么这个功能该归它：
 *   · 物理上最自然 —— 抛物线扔一块石头砸锁，本来就是这件事
 *   · 锁盘现在有 6 种、开一把 8~15 秒，而它提供「用噪音换时间」的解法
 *   · 代价明确且够痛：20 格噪音，砸完就得跑
 *
 * 和「宝箱怪的扳手解法」是同一族设计：
 *   同一个障碍（锁/伪装），给两种完全不同的应对（动手 / 动脑）。
 * ================================================================ */
#define STONE_LOCK_RADIUS   1.35f
#define STONE_LOCK_NOISE   20.0f     /* 砸锁的噪音 —— 这是它的代价 */

/* 落点 x,y 附近有没有锁箱；有就砸开。返回 1 = 砸开了。
   ⚠ 只处理 `locked`，不碰 `mimicHost`（宝箱怪不是锁箱）。 */
/* 2026-11-06 仅测试用：StoneBreakLockAt 原来是 static，
   而"一次落点只解一把锁"这条契约必须能被直接验证（弹道落点不可控）。
   沿用 SaveTestBlob / SpiderDebugPlace 的先例，只导出不改行为。 */
static int StoneBreakLockAt(float x, float y);

int StoneBreakLockAtTest(float x, float y) { return StoneBreakLockAt(x, y); }

int ShotStoneLockNear(float x, float y, float radius) {
    int best = -1;
    float bestD = radius * radius;
    for (int i = 0; i < containerCount && i < MAX_CONTAINERS; i++) {
        if (!containers[i].active || !containers[i].locked || containers[i].mimicHost) continue;
        float d = Dist2(x, y, containers[i].x, containers[i].y);
        if (d < bestD && VerticalContact(x,y,containers[i].x,containers[i].y) && HasLOS(x, y, containers[i].x, containers[i].y)) {
            bestD = d;
            best = i;
        }
    }
    return best;
}

static int StoneBreakLockAt(float x, float y) {
    int best = ShotStoneLockNear(x, y, STONE_LOCK_RADIUS);
    if (best < 0) return 0;

    containers[best].locked   = 0;      /* 锁崩开 */
    containers[best].lockType = 0;
    containers[best].lockCode = 0;
    containers[best].searched = 0;

    float boxX = containers[best].x, boxY = containers[best].y;
    MakeNoise(boxX, boxY, STONE_LOCK_NOISE);
    AudioPlayWorld(SFX_IMPACT, boxX, boxY, .90f, 20, 3);
    AudioPlayWorld(SFX_METAL_SCRAPE, boxX, boxY, .72f, 22, 3);
    SpawnParticles(boxX, boxY, 2);
    float kick = 1 / (1 + .24f * sqrtf(Dist2(posX, posY, boxX, boxY)));
    AddShake(.21f, .23f * kick);

    pickupMsg = (g_lang == LANG_ZH) ? "石头砸开了锁！" : "THE STONE BROKE THE LOCK!";
    pickupMsgTimer = 1.6f;
    {  uiDirty = 1; }
    return 1;
}

static void ShotImpact(int i, float x, float y) {
    const ShotSpec *sp = ShotSpecFor(shot[i].kind);
    int kind = shot[i].kind;
    float noise = sp->noise;
    if (sp->noiseScaled) noise += shot[i].charge * 12.0f;
    if (noise > 0) MakeNoise(x, y, noise);
    if (sp->effect == FX_TACTICAL) { TacticalImpact(kind, x, y); return; }
    if (sp->effect == FX_SMOKE) {
        SpawnSmoke(x, y);
        return;
    }
    if (sp->effect == FX_GLUE) {
        SpawnGlue(x, y);
        PlaySfx(SFX_GLUE, 0.85f);
        SpawnShards(x, y, shot[i].vx, shot[i].vy, shot[i].charge);
        return;
    }
    if (sp->effect == FX_ECHO_SCAN) {
        /* 回声弹：2.56 为静音 7 格 3 波（间隔 0.8s）5 秒扫描，不透视普通箱内物资 */
        int cx0 = (int)x, cy0 = (int)y;
        int rad = CanityRules256Active() ? 7 : 14;
        int gy, gx;

        echoScanT = CanityRules256Active() ? 5.0f : 6.0f;
        echoScanX = x;
        echoScanY = y;
        if (CanityRules256Active()) Tact256StartEchoScan(x, y);

        for (gy = cy0 - rad; gy <= cy0 + rad; gy++) {
            if (gy < 0 || gy >= MAP_HEIGHT) continue;
            for (gx = cx0 - rad; gx <= cx0 + rad; gx++) {
                int ddx, ddy;
                if (gx < 0 || gx >= MAP_WIDTH) continue;
                ddx = gx - cx0; ddy = gy - cy0;
                if (ddx * ddx + ddy * ddy > rad * rad) continue;
                if(!explored[gy][gx]){explored[gy][gx]=1;echoCellsTotalRun++;}
            }
        }
        {
          EchoMarksScan(x, y, CanityRules256Active() ? 7.0f : ECHO_RADIUS); }
        pickupMsg = CanityRules256Active()
            ? ((g_lang == LANG_ZH) ? "回声叉：静音三波扫描（7格）" : "ECHO FORK: SILENT 3-WAVE SCAN (7M)")
            : ((g_lang == LANG_ZH) ? "声呐扫描：资源已标出（有声）" : "SONAR: RESOURCES MARKED (LOUD)");
        pickupMsgTimer = 1.8f;
        {
          AudioPlayWorld(SFX_ECHO, x, y, CanityRules256Active() ? 0.35f : 0.85f,
                         CanityRules256Active() ? 7.0f : 22.0f, CanityRules256Active() ? 1 : 2); }
        return;
    }
    if (sp->effect == FX_DECOY) {
        if (!Blocked(x,y)) PlaceDecoy(x,y);
        else if (!Blocked(posX,posY)) PlaceDecoy(posX,posY);
        return;
    }
    if (sp->effect == FX_PHASE) {

        if(kind==12 && CanityRules256Active())PhaseFlightLand(i,kind);
        else PhaseOnThrowLanded(kind,x,y);
        return;
    }

    SpawnShards(x, y, shot[i].vx, shot[i].vy, shot[i].charge);
}

static Monster *StoneTarget(int slot) {
    return slot < MON_HUNTER_MAX ? &monHunters[slot] : &lightBeasts[slot-MON_HUNTER_MAX];
}

void StoneHitTargets(Shot *stone, float radius, int landed) {
    for (int slot=0;slot<MON_HUNTER_MAX+LIGHTBEAST_MAX;slot++) {
        Monster *actor=StoneTarget(slot);
        unsigned bit=1u<<slot;
        if (!actor->active || (AirP6External()&&AirFollowerAt(slot,NULL,NULL)) || (stone->hitMask & bit) ||
            Dist2(stone->x, stone->y, actor->x, actor->y) >= radius*radius ||
            !VerticalContact(stone->x,stone->y,actor->x,actor->y) || !HasLOS(stone->x, stone->y, actor->x, actor->y)) continue;
        stone->hitMask |= bit;
        Sys256DossierCounterActor(slot,BST_COUNTER_SLING);
        if (landed) {
            actor->stun=fmaxf(actor->stun,.35f);
        } else {
            ApplyDamage(actor,0,DT_SHARD,stone->x,stone->y);
            SpawnShards(stone->x,stone->y,0,0,.25f);
        }
    }
}

static void EndStoneFlight(int index) {
    Shot *stone = &shot[index];
    float x = stone->x, y = stone->y;
    if (!StoneBreakLockAt(x, y) && !EnvP1HitFixture(EnvP1StoneContact(x,y,stone->z),x,y)) {
        float noiseR = CanityRules256Active()
            ? Tact256StoneNoiseRadius(Tact256SurfaceAt(x, y))
            : (8.0f + 12.0f * stone->charge);
        MakeActionNoise(x,y,noiseR,CanityRules256Active()?NOISE_LURE:NOISE_WORLD);
        if(trainingMode)PracticeStoneImpact259(index,x,y,stone->z<=0.f);
        if(PracticeDrillActive256() && Sys256TrainingCfg()->activeDrill==TRAIN_DRILL_LURE_SOUND){
            pickupMsg=Tr("STONE IMPACT / SOUND SOURCE","投石落地 / 制造声源");pickupMsgTimer=1.6f;
        }
        AudioPlayWorld(SFX_IMPACT, x, y, .45f + .25f * stone->charge, noiseR, 2);
        AddShake(.09f, .06f / (1 + .3f * sqrtf(Dist2(posX, posY, x, y))));
    }
    SpawnShards(x, y, stone->vx * .25f, stone->vy * .25f, stone->charge);
    if (CanityRules256Active()) {
        Pred256NotifyWebVibration(x, y);
        if(!EnvP1FloorActive())(void)Env256StoneHitObject(x, y);
    }
    if (CollectorActive() && !AirP6LocalActor(8,NULL,NULL) && Dist2(x,y,CollectorX(),CollectorY())<1.44f &&
        VerticalContact(x,y,CollectorX(),CollectorY()) && HasLOS(x,y,CollectorX(),CollectorY())) CollectorBurstBounty();
    if (!trainingMode) StoneHitTargets(stone,1.5f,1);
    stone->active = 0;
}

static int NearActor(float x, float y, float ax, float ay, float radius) {
    return Dist2(x,y,ax,ay) < radius*radius && VerticalContact(x,y,ax,ay) && HasLOS(x,y,ax,ay);
}

static int OtherActorNear(float x, float y, float radius) {
    if (SpiderActive() && !AirP6LocalActor(6,NULL,NULL) && NearActor(x,y,SpiderX(),SpiderY(),radius)) return 1;
    if (CollectorActive() && !AirP6LocalActor(8,NULL,NULL) && NearActor(x,y,CollectorX(),CollectorY(),radius)) return 1;
    if (ScavengerActive() && !AirP6LocalActor(7,NULL,NULL) && NearActor(x,y,ScavengerX(),ScavengerY(),radius)) return 1;
    if (WardenActive() && !AirP6LocalActor(5,NULL,NULL) && NearActor(x,y,WardenX(),WardenY(),radius)) return 1;
    for (int i=0;i<LEECH_MAX;i++)
        if (leeches[i].active && NearActor(x,y,leeches[i].x,leeches[i].y,radius)) return 1;
    for (int i=0;i<MIM_MAX;i++)
        if (mimics[i].state==MIM_ANGRY && NearActor(x,y,mimics[i].x,mimics[i].y,radius)) return 1;
    return 0;
}

int ThrowableActorNear(float x, float y, float radius) {
    for (int i=0;i<MON_HUNTER_MAX+LIGHTBEAST_MAX;i++) {
        Monster *actor=StoneTarget(i);
        if (actor->active && !AirP6LocalActor(i,NULL,NULL) && NearActor(x,y,actor->x,actor->y,radius)) return 1;
    }
    return OtherActorNear(x,y,radius);
}

int ShotHitsActor(Shot *projectile, const ShotSpec *spec) {
    const float radius = SHOT_RADIUS + .24f;
    if (projectile->z >= (projectile->kind==TOOL_SHOT_FIRST+TOOL_PRISM?2.6f:1.9f)) return 0;
    for (int slot=0;slot<MON_HUNTER_MAX+LIGHTBEAST_MAX;slot++) {
        Monster *actor=StoneTarget(slot);
        if (!actor->active || AirP6LocalActor(slot,NULL,NULL) || (projectile->ignoreTargetTime>0 && projectile->ignoreTarget==slot) ||
            !NearActor(projectile->x,projectile->y,actor->x,actor->y,radius)) continue;
        if(!trainingMode && spec->effect==FX_TACTICAL)++throwHitCountRun;
        if (spec->effect==FX_GLUE) {
            actor->stun=fmaxf(actor->stun,2.f);
            actor->glued=1;
            /* Unlike shard hits, this impact never calls ApplyDamage. */
            if (!trainingMode) ++throwHitCountRun;
        }
        if (spec->effect!=FX_SHARDS) return 1;
        if (projectile->kind==9 && projectile->charge>.5f && !projectile->mirrorRebounded) {
            float vx=projectile->vx,vy=projectile->vy;
            float scale=.8f/sqrtf(1.f+.22f*.22f);
            projectile->vx=(-vx-vy*.22f)*scale;
            projectile->vy=(-vy+vx*.22f)*scale;
            projectile->charge=0;
            projectile->mirrorRebounded=1;
            projectile->ignoreTarget=slot;
            projectile->ignoreTargetTime=.18f;
            return 0;
        }
        if (spec->dmg<=0) return 1;
        int bonus=projectile->kind==2?3:projectile->kind==3?2:0;
        int damage=spec->dmg+chargeBonus(projectile->charge)*bonus;
        int type=spec->dmgType;
        if (projectile->kind==6) {
            if (projectile->dmg>0) damage=projectile->dmg;
            type=WeaponDamageType(curWeapon);
        }
        g_dmgIgnoreArmor=spec->ignoresArmor;
        ApplyDamage(actor,damage,type,projectile->x,projectile->y);
        g_dmgIgnoreArmor=0;
        if (projectile->pierce) {projectile->pierce=0;return 0;}
        return 1;
    }
    int hit=OtherActorNear(projectile->x,projectile->y,radius);
    if(hit && !trainingMode && (spec->effect==FX_GLUE || spec->effect==FX_TACTICAL))
        ++throwHitCountRun;
    return hit;
}

void FinishShot(int index) {
    if ((unsigned)index>=MAX_SHOTS || !shot[index].active)return;
    Shot *projectile=&shot[index];
    if (projectile->kind==1) { EndStoneFlight(index);return; }
    ShotImpact(index,projectile->x,projectile->y);
    if (ShotSpecFor(projectile->kind)->effect==FX_SHARDS)
        AudioPlayWorld(SFX_GLASS,projectile->x,projectile->y,.7f,16,2);
    projectile->active=0;
}

static float aimSlope258(void){
    if(!VHVolume() || !pitchLookEnabled)return 0;
    float degrees=pitchRatio*50.f;
    float mix=fmaxf(0,(fabsf(degrees)-6.f)/44.f);
    return tanf(mix*(degrees>0?.61086524f:-.6981317f));
}
static void aimThrow258(Shot *s){
    if(!VHVolume())return;
    float speed=hypotf(s->vx,s->vy),scale=s->kind==1?1:2;
    s->vz+=speed*aimSlope258()/(.44f*scale);
}

/* Canonical parameters shared by atlas and local station flight. No allocation, cost or world lookup. */
int ThrowBuildFlight(int item,float charge,float x,float y,float dx,float dy,Shot *out){
    if(!out||item<0||item>=ITEM_SLOT_COUNT||!isfinite(x)||!isfinite(y)||!isfinite(dx)||!isfinite(dy)||!isfinite(charge))return 0;
    charge=fminf(1.f,fmaxf(.1f,charge));
    float speed=SHOT_SPEED+(SHOT_MAX_SPEED-SHOT_SPEED)*charge,angle=.35f*charge;
    Shot q={.active=1,.x=x,.y=y,.z=SHOT_HEIGHT,.life=2,.charge=charge,.ignoreTarget=-1};
    if(item==0){speed=6.5f+charge*3.f;angle=.12f+charge*.10f;q.z=SHOT_HEIGHT*.45f;q.kind=0;}
    else if(item==1){float power=(charge-.1f)/.9f;q.kind=1;q.vx=dx*(6.75f+8.45f*power);q.vy=dy*(6.75f+8.45f*power);q.vz=2.15f-.8f*power;aimThrow258(&q);*out=q;return 1;}
    else if(item==2){q.kind=4;speed*=1.05f;angle=angle*1.25f+.06f;}
    else if(item==3){q.kind=8;speed*=.88f;angle*=.75f;q.z*=.94f;}
    else if(item==4){q.kind=10;speed*=1.10f;angle*=.80f;q.z*=.9f;q.life=1.6f;}
    else if(item==5)q.kind=SHOT_KIND_DECOY;
    else if(item==6)q.kind=12;
    else{
        int tool=item-TOOL_FIRST_ITEM;if(tool==TOOL_TETHER||tool==TOOL_TRACE)return 0;
        q.kind=TOOL_SHOT_FIRST+tool;speed=tool==TOOL_PRISM?9.f+5.f*charge:5.f+4.f*charge;
        q.vx=dx*speed;q.vy=dy*speed;q.vz=tool==TOOL_PRISM?.15f:2.f;
        if(VHVolume())q.vz+=speed*aimSlope258()/.44f;
        *out=q;return 1;
    }
    q.vx=dx*speed*cosf(angle);q.vy=dy*speed*cosf(angle);q.vz=speed*sinf(angle);
    if(item==0){if(VHVolume())q.vz+=speed*aimSlope258();}else aimThrow258(&q);
    *out=q;return 1;
}
int ThrowFlightItem(int kind){
    switch(kind){case 0:return 0;case 1:return 1;case 4:return 2;case 8:return 3;case 10:return 4;case SHOT_KIND_DECOY:return 5;case 12:return 6;default:break;}
    return kind>=TOOL_SHOT_FIRST&&kind<TOOL_SHOT_FIRST+TOOL_COUNT?TOOL_FIRST_ITEM+kind-TOOL_SHOT_FIRST:-1;
}
float ThrowFlightVerticalScale(int kind){return kind==0?1.f:kind==1||ShotSpecFor(kind)->effect==FX_TACTICAL?.44f:.88f;}
float ThrowFlightGravity(int kind){return kind==0?GRAVITY:kind==1?14.2f:ShotSpecFor(kind)->effect==FX_TACTICAL?(kind==TOOL_SHOT_FIRST+TOOL_PRISM?GRAVITY*.08f:GRAVITY):16.f+GRAVITY;}
