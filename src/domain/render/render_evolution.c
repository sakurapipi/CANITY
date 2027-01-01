#include "combat_p6_wire.h"
#include "progression.h"
#include "present_api.h"
/* Local world-space cues only: existing projection/depth, never camera motion. */
#include "common.h"
#include "render.h"
#include "monster_evolution.h"
#include "config_256.h"
#include "predatory_256.h"
#include "tactical_256.h"
#include "environment_256.h"
#include "environment_facility_p1.h"
#include "room_theme.h"
#include "tactical_tools.h"
#include "threat_tier.h"
#include "player_api.h"
#include "world_api.h"
#include "entity.h"
#include "state.h"
#include "spider.h"
#include "mimic.h"
#include "warden.h"
#include "sprites.h"
static void GroundMark(float x, float y, float r, unsigned color, int broken) {
#ifndef CANITY_WEB
    if(VolumeActive()){
        if(Dist2(posX,posY,x,y)<=144&&HasLOS(posX,posY,x,y))VolumeGround(x,y,r,color,broken);
        return;
    }
#endif
    if (Dist2(posX, posY, x, y) > 144 || !HasLOS(posX, posY, x, y))
        return;
    for (int i = 0; i < 48; i++) {
        if (broken && i % 6 < 2)
            continue;
        float angle = i * 6.2831853f / 48;
        float wx = x + cosf(angle) * r, wy = y + sinf(angle) * r;
        if (Blocked(wx, wy))
            continue;
        SpriteBox b = ProjectSprite(wx, wy, .025f, .02f);
        if (!b.ok || b.ty < .2f || b.centerX < 0 || b.centerX >= renderW ||
            b.ty > zBuffer[b.centerX])
            continue;
        int size = (int)RenderProjectionScale(b.ty) / 100 + 1;
        if (size > 3)
            size = 3;
        for (int dy = 0; dy < size; dy++)
            for (int dx = 0; dx < size; dx++)
                PutPixelBlend(b.centerX + dx, b.baseY + dy, color, .7f);
    }
}
static int ActorPosition(int i, float *x, float *y) {
    if (i < 3) {
        if (!monHunters[i].active)
            return 0;
        *x = monHunters[i].x;
        *y = monHunters[i].y;
    } else if (i < 5) {
        if (!lightBeasts[i - 3].active)
            return 0;
        *x = lightBeasts[i - 3].x;
        *y = lightBeasts[i - 3].y;
    } else if (i == EVO_SPIDER) {
        if (!SpiderActive())
            return 0;
        *x = SpiderX();
        *y = SpiderY();
    } else if (i == EVO_COLLECTOR) {
        if (!CollectorActive())
            return 0;
        *x = CollectorX();
        *y = CollectorY();
    } else if (i == EVO_MIMIC || i == EVO_MIMIC + 1) {
        if (mimics[i - EVO_MIMIC].state != MIM_ANGRY)
            return 0;
        *x = mimics[i - EVO_MIMIC].x;
        *y = mimics[i - EVO_MIMIC].y;
    } else if (i == EVO_SCAV) {
        if (!ScavengerActive())
            return 0;
        *x = ScavengerX();
        *y = ScavengerY();
    } else {
        if (!WardenActive())
            return 0;
        *x = WardenX();
        *y = WardenY();
    }
    return 1;
}
void EvolutionDrawWorld(void) {
    for (int i = 0; i < EVO_ACTORS; i++) {
        EvoActor *a = &evolution.actors[i];
        float x, y;
        if ((a->signal <= 0 && !a->phase) || !ActorPosition(i, &x, &y))
            continue;
        int blinded = i>=EVO_LIGHT && i<EVO_LIGHT+2 && (a->flags & 8u) && a->signal>0;
        GroundMark(x, y, .4f, blinded ? 0xD8F5FC : ThreatTierColor(CurrentRunThreatTier()), 0);
        if (a->phase && (i == EVO_WARDEN || i == EVO_MIMIC || i == EVO_MIMIC + 1)) {
            float range = i == EVO_WARDEN ? 4.0f : 1.6f;
            for (float step = .35f; step < range; step += .35f)
                GroundMark(x + a->aimX * step, y + a->aimY * step, .06f,
                           ThreatTierColor(CurrentRunThreatTier()), 1);
        }
        if (i == EVO_SPIDER && a->phase == 1) {
            GroundMark(a->aimX - .65f, a->aimY, .35f, 0xC5B0E2, 1);
            GroundMark(a->aimX + .65f, a->aimY, .35f, 0xC5B0E2, 1);
        }
    }
    for (int i = 0; i < EVO_ZONES; i++) {
        EvoZone *z = &evolution.zones[i];
        if (z->ttl <= 0)
            continue;
        GroundMark(z->x, z->y, z->radius, z->kind == EVO_ZONE_WEB ? 0xA3A9BA : 0xC7AE78,
                   z->kind == EVO_ZONE_COINS);
    }
    if (CanityRules256Active()) {
        /* 7.4 Spider 2.56 ground webs (2x20s) & Brood Mother nest webs (4x35s). */
        for (int i = 0; i < PRED_WEB_MAX; i++) {
            const PredWebPatch *w = Pred256WebPatchAt(i);
            if (!w || w->ttl <= 0.0f) continue;
            int steamLit = Env256SteamRevealsWebAt(w->x, w->y) || Tact256DustRevealsAt(w->x,w->y);
            GroundMark(w->x, w->y, w->radius,
                       steamLit ? 0xE8F4FA : (w->fromNest ? 0xB89ED8 : 0x9CA9BD),
                       steamLit ? 0 : 1);
        }
        const PredSpiderNest *nest = Pred256SpiderNestState();
        if (nest && nest->active)
            GroundMark(nest->x, nest->y, 3.5f, 0x8F68A8, 1);
        /* 7.4 III-tier Hanging Hunter 1.2s ceiling drop shadow warning (1.1-cell zone). */
        const PredSpiderCeiling *ceil = Pred256SpiderCeilingState();
        if (ceil && ceil->active && ceil->phase == 1) {
            GroundMark(ceil->targetX, ceil->targetY, 1.1f, 0xE67856, 0);
            GroundMark(ceil->targetX, ceil->targetY, 0.45f, 0xF5D2A4, 1);
        }
        /* 7.5 III-tier Collector metallic trail & hidden 80% stash marker. */
        int trailN = Pred256CollectorTrailCount();
        for (int i = 0; i < trailN; i++) {
            float tx = 0.0f, ty = 0.0f;
            Pred256CollectorTrailAt(i, &tx, &ty);
            GroundMark(tx, ty, 0.22f, 0xC4B47A, 1);
        }
        const PredCollectorStash *st = Pred256CollectorStashState();
        if (st && st->active && !st->collected && st->amount > 0) {
            float pulse = 0.34f + 0.05f * sinf((float)g_timeSec * 4.0f);
            GroundMark(st->x, st->y, pulse, 0xE5C662, 0);
        }
        /* 7.7 III-tier Warden 3s guaranteed pass-through window green ring. */
        if (WardenActive()) {
            WardenSnapshot ws;
            WardenCapture(&ws);
            if (ws.blockT > 0.0f && Pred256WardenInPassWindow(ws.blockT, 12.0f))
                GroundMark(WardenX(), WardenY(), 0.72f, 0x76D89B, 1);
        }
        /* 7.3 IV-tier Light Beast Eclipse local 5-cell ring. */
        if (Pred256EclipseActive()) {
            for (int i = 0; i < LIGHTBEAST_MAX; i++) {
                if (lightBeasts[i].active) {
                    GroundMark(lightBeasts[i].x, lightBeasts[i].y, 4.9f, 0x4E5C78, 1);
                    break;
                }
            }
        }
        /* 9.6 F5 Fixed two-way spatial corridor gate A/B markers. */
        const EnvSpatialGate *sg = Env256SpatialGateState();
        if (sg && sg->active) {
            unsigned gateCol = sg->usesLeft <= 0 ? 0x525B62 :
                               (sg->cooldown > 0.0f ? 0xC89D54 : 0x62D6F0);
            int brokenRing = (sg->usesLeft <= 0 || sg->cooldown > 0.0f) ? 1 : 0;
            float r = sg->castT > 0.0f ? (0.58f + 0.08f * sinf((float)g_timeSec * 12.0f)) : 0.52f;
            int blockedEnd=EnvP5BlockedGateEnd();
            unsigned warn=sinf((float)g_timeSec*10.f)>0?0xffc982:0xb85b43;
            GroundMark(sg->ax, sg->ay, r, blockedEnd==1?warn:gateCol, brokenRing);
            GroundMark(sg->bx, sg->by, r, blockedEnd==2?warn:gateCol, brokenRing);
        }
        /* 9.9 F8 Final Containment Sector active controller aura. */
        if (Env256IsFinalContainmentFloor(currentLevel) && roomTheme.active) {
            unsigned f8Col = Env256F8UsedController() == F8_CTRL_NONE ? 0xF0A854 :
                             (Env256F8Remaining() > 0.0f ? 0x6BE0B8 : 0x5B6268);
            GroundMark(roomTheme.landmarkX, roomTheme.landmarkY, 0.78f, f8Col,
                       Env256F8UsedController() != F8_CTRL_NONE);
        }
        /* 10.3 Active environment objects (steam zone / shutter barrier / interactive cues). */
        float sealX,sealY;
        if(Env256SealPosition(&sealX,&sealY))GroundMark(sealX,sealY,.8f,0xd6974b,0);
        int envN = Env256WorldObjectCount();
        for (int i = 0; i < envN; i++) {
            const EnvWorldObject *eo = Env256WorldObjectAt(i);
            if (!eo || !eo->active || Dist2(posX, posY, eo->x, eo->y) > 81.0f) continue;
            if (eo->kind == ENV_OBJ_STEAM_VALVE && eo->state && eo->timer > 0.0f) {
                GroundMark(eo->x, eo->y, 1.50f, 0xC8DCE4, 1);
            /* Directional curtains and shutters are now actual upright
               geometry in both backends, not circular ground obstacles. */
            } else if (eo->kind == ENV_OBJ_ROLL_SHUTTER || eo->kind == ENV_OBJ_ISO_CURTAIN) {
                continue;
            } else if (eo->kind == ENV_OBJ_LIGHT_SWITCH || eo->kind == ENV_OBJ_MOVABLE_SHELF ||
                       eo->kind == ENV_OBJ_METAL_PIPE ||
                       eo->kind == ENV_OBJ_STEAM_VALVE) {
                unsigned c = eo->kind == ENV_OBJ_LIGHT_SWITCH ? (eo->state ? 0xD8D486 : 0x545A62) :
                             eo->kind == ENV_OBJ_STEAM_VALVE  ? 0x9AC2CE :
                             eo->kind == ENV_OBJ_METAL_PIPE   ? 0xB89B74 :
                             eo->kind == ENV_OBJ_MOVABLE_SHELF ? 0x8AA68E : 0xA8C0B4;
                if(Dist2(posX,posY,eo->x,eo->y)<5.76f)
                    GroundMark(eo->x,eo->y,.26f,c,1);
            }
        }
    }
}
void TacticalDrawWorld(void) {
    float ax,ay,bx,by;
    if(ProgressionAcousticLink(&ax,&ay,&bx,&by)) {
        float length=sqrtf(Dist2(ax,ay,bx,by));
        for(float step=0;step<length;step+=.55f)
            GroundMark(ax+(bx-ax)*step/length,ay+(by-ay)*step/length,.08f,0x86BFC0,1);
    }

    if (tactical.solvent.ttl > 0)
        GroundMark(tactical.solvent.x, tactical.solvent.y, 2.5f, 0xA1C1A7, 1);
    if (CanityRules256Active() && Tact256EchoWaveActive()) {
        float ex = 0.0f, ey = 0.0f, er = Tact256EchoRadiusNow();
        if (er > 0.2f && Tact256EchoOrigin(&ex, &ey)) GroundMark(ex, ey, er, 0x76D4D8, 1);
    }
    for (int i = 0; i < 2; i++) {
        if (tactical.acoustic[i].ttl <= 0) continue;
        ToolZone *z=&tactical.acoustic[i];
        GroundMark(z->x,z->y,ProgressionToolValue(PG_DAMP_RADIUS),0x8FC8D2,1);
        if(Dist2(posX,posY,z->x,z->y)<144 && HasLOS(posX,posY,z->x,z->y))
        {
#ifndef CANITY_WEB
            if(VolumeActive())VolumeDampener(z->x,z->y);
            else
#endif
            DrawBakedProp(SPR_TOOL_BASE+TOOL_ACOUSTIC,z->x,z->y,0,.15f,1);
        }
    }
    for (int i = 0; i < containerCount && i < MAX_CONTAINERS; i++)
        if (containers[i].active && !containers[i].searched && (CanityRules256Active()?CombatDustRemaining(containers[i].x,containers[i].y)>0:(i<12 && tactical.dust[i]>0))) {
            Container *c = &containers[i];
            GroundMark(c->x, c->y, .38f, 0xD7D4B8, 1);
            if (c->mimicHost) {
                float wave = .03f * sinf((float)g_timeSec * 3);
                GroundMark(c->x + wave, c->y, .23f + wave, 0xC7BCA3, 0);
            }
        }
}
static int ActorIdFromSprite(int sprite) {
    if (sprite >= SPR_MON_HUNTER && sprite <= SPR_MON_HUNTER_SW)
        return EVO_HUNTER;
    if (sprite >= SPR_MON_HUNTER2 && sprite <= SPR_MON_HUNTER2_SW)
        return EVO_HUNTER + 1;
    if (sprite >= SPR_MON_HUNTER3 && sprite <= SPR_MON_HUNTER3_SW)
        return EVO_HUNTER + 2;
    if (sprite >= SPR_MON_LIGHT && sprite <= SPR_MON_LIGHT_SW)
        return EVO_LIGHT;
    if (sprite == SPR_PROP_SPIDER)
        return EVO_SPIDER;
    if (sprite >= SPR_MON_LEECH && sprite <= SPR_MON_LEECH_SW)
        return EVO_COLLECTOR;
    if (sprite == SPR_MON_SHADE)
        return EVO_SCAV;
    if (sprite == SPR_MON_SPIDER || sprite == SPR_MON_WARDEN_CHASE)
        return EVO_WARDEN;
    if (sprite == SPR_MON_MIMIC || sprite == SPR_PROP_CRATE_MIMIC)
        return EVO_MIMIC;
    return -1;
}
float EvolutionPoseSignal(int sprite) {
    int actor = ActorIdFromSprite(sprite);
    if (actor < 0) return 0;
    float s = evolution.actors[actor].signal;
    if (CanityRules256Active()) {
        float ps = Pred256ActionSignal(actor);
        if (ps > s) s = ps;
    }
    return fminf(1, s);
}
void EvolutionPoseAction(int sprite, int *outPhase, float *outProgress) {
    int actor = ActorIdFromSprite(sprite);
    if (actor < 0 || !CanityRules256Active()) {
        if (outPhase) *outPhase = 0;
        if (outProgress) *outProgress = 0.0f;
        return;
    }
    if (outPhase) *outPhase = (int)Pred256GetAction(actor);
    if (outProgress) *outProgress = Pred256ActionProgress(actor);
}
