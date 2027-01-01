#include "common.h"
#include "combat_p6_wire.h"
#include "monster_evolution.h"
#include "threat_tier.h"
#include "config_256.h"
#include "predatory_256.h"
#include "mimic.h"
#include "entity.h"
#include "player_tick.h"
#include "player_api.h"
#include "world_api.h"
#include "audio.h"

static int MimicPickMigrationTarget256(const Mimic* m, float* outX, float* outY) {
    /* 7.8 IV-tier Mimic Hunter: choose a lawful walkable cell 4..8 cells away,
     * never occupying another container slot or sealing a single-cell choke,
     * with a clear path so movement is genuine (>=3s) and never a teleport. */
    static const float dirs[16][2] = {
        { 1.0f, 0.0f }, { -1.0f, 0.0f }, { 0.0f, 1.0f }, { 0.0f, -1.0f },
        { 0.707f, 0.707f }, { -0.707f, 0.707f }, { 0.707f, -0.707f }, { -0.707f, -0.707f },
        { 0.924f, 0.383f }, { -0.924f, 0.383f }, { 0.924f, -0.383f }, { -0.924f, -0.383f },
        { 0.383f, 0.924f }, { -0.383f, 0.924f }, { 0.383f, -0.924f }, { -0.383f, -0.924f }
    };
    static const float dists[4] = { 6.4f, 5.6f, 7.2f, 4.8f };
    for (int r = 0; r < 4; r++) {
        for (int k = 0; k < 16; k++) {
            float tx = m->x + dirs[k][0] * dists[r];
            float ty = m->y + dirs[k][1] * dists[r];
            if (!Pred256CellSafeForHazard(tx, ty)) continue;
            if (Dist2(tx, ty, posX, posY) < 25.0f) continue; /* stay >=5 cells from player */
            if (!HasLOS(m->x, m->y, tx, ty)) continue;
            int overlapsContainer = 0;
            for (int c = 0; c < containerCount && c < MAX_CONTAINERS; c++) {
                if (c == m->containerIdx || !containers[c].active) continue;
                if (Dist2(tx, ty, containers[c].x, containers[c].y) < 2.56f) {
                    overlapsContainer = 1;
                    break;
                }
            }
            if (overlapsContainer) continue;
            *outX = tx;
            *outY = ty;
            return 1;
        }
    }
    return 0;
}

int EvolutionMimicUpdate(int index, float dt) {
    Mimic *m = &mimics[index];
    EvoActor *a = &evolution.actors[EVO_MIMIC + index];
    if (!MonsterTierAtLeast(1))
        return 0;

    if (CanityRules256Active()) {
        if (m->state == MIM_DISGUISED) {
            float dx = m->x - posX, dy = m->y - posY;
            float d2 = dx * dx + dy * dy;
            float dist = sqrtf(fmaxf(0.0001f, d2));
            float facingDot = (dx * dirX + dy * dirY) / dist;
            int visibleToPlayer = (facingDot > 0.25f && HasLOS(posX, posY, m->x, m->y));

            /* II-tier Breather: faint breath when player's back is turned; flashlight twitch. */
            if (!visibleToPlayer && d2 < 17.64f && a->cooldown <= 0.0f) {
                a->cooldown = 8.0f;
                AudioPlayWorld(SFX_GLASS, m->x, m->y, 0.14f, 5.0f, 1);
                Pred256SetAction(EVO_MIMIC + index, PRED_ACT_BREATHE, 0.8f);
            }
            if (flashlightOn && battery > 0.0f && d2 < 36.0f && facingDot > 0.86f &&
                HasLOS(posX, posY, m->x, m->y)) {
                a->signal = fmaxf(a->signal, 0.45f);
                Pred256SetAction(EVO_MIMIC + index, PRED_ACT_SENSE, 0.4f);
            }

            /* III-tier Imitator: fake metallic coin chime while retaining latch/breath tells. */
            if (MonsterTierAtLeast(2)) {
                if (d2 < 6.76f && !(a->flags & 2u) && a->cooldown <= 0.0f &&
                    HasLOS(m->x, m->y, posX, posY)) {
                    a->flags |= 2u;
                    a->cooldown = 12.0f;
                    AudioPlayWorld(SFX_PICKUP, m->x, m->y, 0.16f, 5.0f, 1);
                }
                if (d2 > 16.0f) a->flags &= ~2u;
            }

            /* IV-tier Mimic Hunter: once per floor lawful walk (4..8 cells, >=3s) out of sight. */
            PredMimicState *pm = Pred256MimicState(index);
            if (MonsterTierAtLeast(3) && pm && !pm->migratedThisFloor) {
                if (pm->moving) {
                    if (visibleToPlayer) {
                        /* Immediately halt and settle in place if spotted mid-walk. */
                        pm->moving = 0;
                        pm->migratedThisFloor = 1;
                        Pred256SetAction(EVO_MIMIC + index, PRED_ACT_IDLE, 0.5f);
                    } else {
                        pm->moveTimer += dt;
                        float mdx = pm->targetX - m->x, mdy = pm->targetY - m->y;
                        float md = hypotf(mdx, mdy);
                        float step = 1.6f * dt; /* >=3s for 4.8+ cells; never teleports */
                        if (md <= step + 0.05f && pm->moveTimer >= 3.0f) {
                            if (!Blocked(pm->targetX, pm->targetY)) {
                                m->x = pm->targetX;
                                m->y = pm->targetY;
                            }
                            pm->moving = 0;
                            pm->migratedThisFloor = 1;
                            Pred256SetAction(EVO_MIMIC + index, PRED_ACT_IDLE, 0.5f);
                        } else if (md > 0.05f) {
                            float nx = m->x + (mdx / md) * fminf(step, md);
                            float ny = m->y + (mdy / md) * fminf(step, md);
                            if (!Blocked(nx, ny)) {
                                m->x = nx;
                                m->y = ny;
                            } else {
                                pm->moving = 0;
                                pm->migratedThisFloor = 1;
                            }
                        } else if (pm->moveTimer >= 3.0f) {
                            pm->moving = 0;
                            pm->migratedThisFloor = 1;
                        }
                        if (m->containerIdx >= 0 && m->containerIdx < containerCount) {
                            CombatDustRelocate(containers[m->containerIdx].x,containers[m->containerIdx].y,m->x,m->y);
                            containers[m->containerIdx].x = m->x;
                            containers[m->containerIdx].y = m->y;
                        }
                    }
                } else {
                    if (!visibleToPlayer && d2 >= 25.0f) {
                        pm->unseenTime += dt;
                        if (pm->unseenTime >= 5.0f) {
                            float tx = 0.0f, ty = 0.0f;
                            if (MimicPickMigrationTarget256(m, &tx, &ty)) {
                                pm->moving = 1;
                                pm->moveTimer = 0.0f;
                                pm->targetX = tx;
                                pm->targetY = ty;
                                Pred256SetAction(EVO_MIMIC + index, PRED_ACT_TIER4_SPECIAL, 3.2f);
                            } else {
                                pm->unseenTime = 2.0f;
                            }
                        }
                    } else {
                        pm->unseenTime = 0.0f;
                    }
                }
            }
            return 0;
        }

        float limit256 = MonsterTierAtLeast(2) ? 9.0f : MIM_CHASE_TIME;
        if (m->state != MIM_ANGRY || m->stun > 0 || hiddenIn >= 0 || m->timer >= limit256) {
            if (a->phase) {
                a->phase = 0;
                a->timer = a->signal = 0;
            }
            Pred256ReleaseSpecial(EVO_MIMIC + index);
            EvolutionRelease(EVO_MIMIC + index);
            return 0;
        }
        if (a->phase) {
            a->timer -= dt;
            if (a->phase == 1 && a->timer <= 0.0005f) {
                float dx = posX - m->x, dy = posY - m->y, d = sqrtf(dx * dx + dy * dy);
                int hit = (!PlayerInsidePoweredExitSafety() && d <= 1.65f && d > .01f &&
                           (dx * a->aimX + dy * a->aimY) / d > .85f &&
                           HasLOS(m->x, m->y, posX, posY));
                if (hit) {
                    PlayerSpendStamina(8);
                    Pred256SetAction(EVO_MIMIC + index, PRED_ACT_ATTACK, 0.35f);
                } else {
                    Pred256SetAction(EVO_MIMIC + index, PRED_ACT_WHIFF, 0.55f);
                }
                a->phase = 2;
                a->timer = 0.55f;
            } else if (a->phase == 2 && a->timer <= 0.0f) {
                a->phase = 0;
                Pred256ReleaseSpecial(EVO_MIMIC + index);
                EvolutionRelease(EVO_MIMIC + index);
            }
            return 1;
        }
        /* IV-tier close lunge: at most once per encounter, 1.0s telegraph. */
        float dx = posX - m->x, dy = posY - m->y, d = sqrtf(dx * dx + dy * dy);
        if (MonsterTierAtLeast(3) && !(a->flags & 1u) && d >= 1.0f && d <= 1.65f &&
            HasLOS(m->x, m->y, posX, posY) &&
            Pred256AcquireSpecial(EVO_MIMIC + index, PRED_SPEC_TIER4 | PRED_SPEC_LUNGE, 1.6f) &&
            EvolutionPermit(EVO_MIMIC + index, m->x, m->y, 2)) {
            a->flags |= 1u;
            a->aimX = dx / d;
            a->aimY = dy / d;
            a->phase = 1;
            a->timer = 1.0f;
            a->signal = 1.0f;
            Pred256SetAction(EVO_MIMIC + index, PRED_ACT_WINDUP, 1.0f);
            AudioPlayWorld(SFX_METAL_SCRAPE, m->x, m->y, .6f, 10, 3);
            return 1;
        }
        return 0;
    }

    if (m->state == MIM_DISGUISED) {
        float d = Dist2(m->x, m->y, posX, posY);
        if (d < 6.76f && !(a->flags & 2u) && a->cooldown <= 0 && HasLOS(m->x, m->y, posX, posY)) {
            a->flags |= 2;
            a->cooldown = 12;
            AudioPlayWorld(SFX_GLASS, m->x, m->y, .15f, 5, 1);
        }
        if (d > 16)
            a->flags &= ~2u;
        return 0;
    }
    if (m->state != MIM_ANGRY || m->stun > 0 || hiddenIn >= 0 || m->timer >= 8.4f) {
        if (a->phase) {
            a->phase = 0;
            a->timer = a->signal = 0;
        }
        EvolutionRelease(EVO_MIMIC + index);
        return 0;
    }
    if (a->phase) {
        a->timer -= dt;
        if (a->phase == 1 && a->timer <= 0) {
            float dx = posX - m->x, dy = posY - m->y, d = sqrtf(dx * dx + dy * dy);
            if (!PlayerInsidePoweredExitSafety() && d <= 1.6f && d > .01f && (dx * a->aimX + dy * a->aimY) / d > .85f &&
                HasLOS(m->x, m->y, posX, posY))
                PlayerSpendStamina(8);
            a->phase = 2;
            a->timer = .5f;
        } else if (a->phase == 2 && a->timer <= 0) {
            a->phase = 0;
            EvolutionRelease(EVO_MIMIC + index);
        }
        return 1;
    }
    float dx = posX - m->x, dy = posY - m->y, d = sqrtf(dx * dx + dy * dy);
    if (MonsterTierAtLeast(3) && !(a->flags & 1u) && d >= 1 && d <= 1.6f &&
        HasLOS(m->x, m->y, posX, posY) && EvolutionPermit(EVO_MIMIC + index, m->x, m->y, 2)) {
        a->flags |= 1;
        a->aimX = dx / d;
        a->aimY = dy / d;
        a->phase = 1;
        a->timer = .95f;
        a->signal = .95f;
        AudioPlayWorld(SFX_METAL_SCRAPE, m->x, m->y, .6f, 10, 3);
        return 1;
    }
    return 0;
}
