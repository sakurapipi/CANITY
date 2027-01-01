/* CANITY 2.6.0 Connection (C5 Characters, Immersion & Comms)
 * 3D articulated 4-role teammate rendering (shared action clock, depth-tested against
 * zBuffer for both CPU and Combine paths), duplicate-role distinction (slot number +
 * outline geometry + shoulder beacon pattern), multi-player dynamic flashlight cones,
 * tactical ping world markers, local sanity phantoms, and adaptive low-spec LOD. */

#include "coop/coop_immersion.h"
#include "coop/coop_session.h"
#include "common.h"
#include "render.h"
#include "world_api.h"
#include "entity.h"
#include "present_api.h"
#include "ui.h"
#include "lang.h"
#include "airlock.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY

/* Role industrial palettes (color is secondary; silhouette + badge + shoulder beacon lead) */
#ifndef CANITY_CREW2
static const unsigned int kRoleSuitMain[4]   = { 0x00526476u, 0x00465A86u, 0x005C4A7Au, 0x006A4B4Eu };
static const unsigned int kRoleSuitTrim[4]   = { 0x008FA6BCu, 0x0078B6F0u, 0x00B892F8u, 0x00DF9C68u };
#endif
static const unsigned int kSlotBeaconCol[4]  = { 0x007BE8D8u, 0x00B898FFu, 0x00F4C86Eu, 0x00FF7B89u };

CoopVisualQualityTier CoopRenderQualityTier(void) {
    int cq = RenderCosmeticQuality();
    if (cq <= 0 || lastRenderMs > 18.0) return COOP_VIS_LOW;
    if (cq == 1 || lastRenderMs > 12.5) return COOP_VIS_MEDIUM;
    return COOP_VIS_HIGH;
}

CoopAvatarPose CoopEvalAvatarPose(const CoopPlayerState *p, float speed) {
    if (!p) return COOP_ANIM_IDLE;
    if (p->life == COOP_LIFE_DOWNED) return COOP_ANIM_DOWNED;
    if (p->revivingTargetPid >= 0) return COOP_ANIM_REVIVE;
    if (p->dragTargetId >= 0) return COOP_ANIM_DRAG;
    if (p->wrenchFxT > 0.f) return COOP_ANIM_WRENCH;
    if (p->isCharging) return COOP_ANIM_CHARGE;
    if (p->throwCd > 0.20f) return COOP_ANIM_THROW;
    if (p->prevButtons & (COOP_BTN_INTERACT | COOP_BTN_SEAL_SHORT | COOP_BTN_SEAL_LONG)) return COOP_ANIM_INTERACT;
    if (p->abilityActiveT > 0.0f) return COOP_ANIM_ABILITY;
    if (p->sprinting) return COOP_ANIM_SPRINT;
    if (speed > 0.2f) return COOP_ANIM_WALK;
    return COOP_ANIM_IDLE;
}

/* Presentation cache is not checkpointed and cannot change movement, damage or camera. */
static struct { uint32_t match,tick,begin; int floor; uint8_t cue; } g_visualCue[COOP_MAX_PLAYERS];
void CoopRememberPose(int pid, uint8_t cue, unsigned int match, int floor, unsigned int tick) {
    if (pid < 0 || pid >= COOP_MAX_PLAYERS) return;
    if(g_visualCue[pid].cue!=cue || g_visualCue[pid].match!=match || g_visualCue[pid].floor!=floor ||
       (int32_t)(tick-g_visualCue[pid].tick)<0 || (tick-g_visualCue[pid].tick)>COOP_TICK_HZ)
        g_visualCue[pid].begin=tick;
    g_visualCue[pid].cue = cue;
    g_visualCue[pid].match = match;
    g_visualCue[pid].floor = floor;
    g_visualCue[pid].tick = tick;
}
CoopAvatarPose CoopDisplayPose(const CoopWorldState *w, int pid) {
    if (!w || pid < 0 || pid >= COOP_MAX_PLAYERS) return COOP_ANIM_IDLE;
    if (g_visualCue[pid].match == w->matchId && g_visualCue[pid].floor == w->floor &&
        g_visualCue[pid].tick == w->tickCount && g_visualCue[pid].cue >= 1 &&
        g_visualCue[pid].cue <= 1 + COOP_ANIM_THROW) return (CoopAvatarPose)(g_visualCue[pid].cue-1);
    return CoopEvalAvatarPose(&w->players[pid], 0.f);
}
float CoopAvatarClock(const CoopWorldState *w) {
    return (float)(w->tickCount % (COOP_TICK_HZ * 3600u)) / (float)COOP_TICK_HZ;
}

/* One action source drives world limbs, CPU hands and Combine hand geometry; camera stays independent. */
static float wrenchViewTime(const CoopWorldState*w,int pid){
    const CoopPlayerState*p=&w->players[pid];
    if(p->wrenchFxT>0)return fminf(.266f,p->wrenchFxT);
    if(g_visualCue[pid].cue!=1+COOP_ANIM_WRENCH||g_visualCue[pid].match!=w->matchId||
       g_visualCue[pid].floor!=w->floor||g_visualCue[pid].tick!=w->tickCount)return 0;
    return fmaxf(0,.266f-(float)(w->tickCount-g_visualCue[pid].begin)/(float)COOP_TICK_HZ);
}
int CoopViewHandMotion(CoopViewHands*out){
    if(!out||!CoopIsActive())return 0;
    const CoopWorldState*w=CoopWorld();int pid=w->localView.localPlayerId;
    if((unsigned)pid>=COOP_MAX_PLAYERS||!w->players[pid].active)return 0;
    const CoopPlayerState*local=&w->players[pid];
    if(local->life==COOP_LIFE_DEAD||local->seat==COOP_SEAT_EXTRACTED||local->seat==COOP_SEAT_MIA){
        int follow=w->localView.spectatePlayerId;if((unsigned)follow<COOP_MAX_PLAYERS&&w->players[follow].active)pid=follow;
    }
    const CoopPlayerState*p=&w->players[pid];*out=(CoopViewHands){.pid=pid,.role=p->role&3,.pose=CoopDisplayPose(w,pid)};
    float t=CoopAvatarClock(w),s=sinf(t*6.f);
    switch(out->pose){
    case COOP_ANIM_WALK: case COOP_ANIM_SPRINT:{
        float wave=sinf(t*(out->pose==COOP_ANIM_SPRINT?13.f:8.f));out->side=.006f*wave;out->lift=.007f*fabsf(wave);break;}
    case COOP_ANIM_WRENCH:out->swing=wrenchViewTime(w,pid);break;
    case COOP_ANIM_INTERACT:out->reach=.046f+.008f*s;out->side=-.012f;break;
    case COOP_ANIM_REVIVE:out->reach=.052f;out->lift=.018f+.015f*s;break;
    case COOP_ANIM_DRAG:out->reach=-.035f;out->side=-.016f;out->lift=.028f+.007f*s;break;
    case COOP_ANIM_DOWNED:out->lift=.068f;out->side=.018f;break;
    case COOP_ANIM_CHARGE:out->reach=-.037f;out->lift=-.021f;break;
    case COOP_ANIM_THROW:out->reach=.066f;out->lift=-.015f;break;
    case COOP_ANIM_ABILITY:out->reach=.039f;out->lift=-.025f;break;
    default:break;
    }
    if(out->pose==COOP_ANIM_ABILITY){
        static const float len[4]={5.f,5.f,7.f,4.f};out->abilityLeft=p->abilityActiveT;
        if(out->abilityLeft>0)out->abilityAge=fmaxf(0,len[out->role]-out->abilityLeft);
        else{out->abilityAge=(w->tickCount-g_visualCue[pid].begin)/(float)COOP_TICK_HZ;out->abilityLeft=fmaxf(.01f,len[out->role]-out->abilityAge);}
    }
    return 1;
}

static int ProjectWorldPoint(float wx, float wy, float *outDepth, int *outScreenX) {
    float sx = wx - posX;
    float sy = wy - posY;
    float invDet = 1.0f / (planeX * dirY - dirX * planeY);
    float tx = invDet * (dirY * sx - dirX * sy);
    float ty = invDet * (-planeY * sx + planeX * sy);
    if (ty <= 0.18f || ty > 28.0f) return 0;
    int screenX = (int)((float)(renderW / 2) * (1.0f + tx / ty));
    if (screenX < -renderW / 2 || screenX >= renderW + renderW / 2) return 0;
    *outDepth = ty;
    *outScreenX = screenX;
    return 1;
}

static void FillRectZ(int x0, int y0, int x1, int y1, float depth, unsigned int col, float alpha) {
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > renderW) x1 = renderW;
    if (y1 > renderH) y1 = renderH;
    for (int x = x0; x < x1; x++) {
        if (depth >= zBuffer[x]) continue;
        for (int y = y0; y < y1; y++) {
            if (alpha >= 0.99f) PutPixel(x, y, col);
            else PutPixelBlend(x, y, col, alpha);
        }
    }
}

static void AddGlowZ(int cx, int cy, int rad, float depth, unsigned int col, float peakAlpha) {
    if (rad < 2) rad = 2;
    int x0 = cx - rad, x1 = cx + rad;
    int y0 = cy - rad, y1 = cy + rad;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > renderW) x1 = renderW;
    if (y1 > renderH) y1 = renderH;
    float invR2 = 1.0f / (float)(rad * rad);
    for (int x = x0; x < x1; x++) {
        if (depth >= zBuffer[x]) continue;
        int dx = x - cx;
        for (int y = y0; y < y1; y++) {
            int dy = y - cy;
            float d2 = (float)(dx * dx + dy * dy) * invR2;
            if (d2 >= 1.0f) continue;
            float a = (1.0f - d2) * peakAlpha;
            PutPixelBlend(x, y, col, a);
        }
    }
}

#ifndef CANITY_CREW2
/* Duplicate-role outline badge (#1 solid, #2 corner brackets, #3 dashed, #4 bevel thick) */
static void DrawDistinctSlotOutline(int pid, int x0, int y0, int x1, int y1, float depth, unsigned int col) {
    int style = pid & 3;
    for (int x = x0; x <= x1; x++) {
        if (x < 0 || x >= renderW || depth >= zBuffer[x]) continue;
        int drawEdge = 1;
        if (style == 1) drawEdge = (x - x0 < 5 || x1 - x < 5);
        else if (style == 2) drawEdge = (((x - x0) / 3) & 1) == 0;
        if (drawEdge) {
            PutPixelBlend(x, y0, col, 0.85f);
            PutPixelBlend(x, y1, col, 0.85f);
            if (style == 3) {
                PutPixelBlend(x, y0 + 1, col, 0.65f);
                PutPixelBlend(x, y1 - 1, col, 0.65f);
            }
        }
    }
    for (int y = y0; y <= y1; y++) {
        if (y < 0 || y >= renderH) continue;
        int drawSide = 1;
        if (style == 1) drawSide = (y - y0 < 5 || y1 - y < 5);
        else if (style == 2) drawSide = (((y - y0) / 3) & 1) == 0;
        if (drawSide) {
            if (x0 >= 0 && x0 < renderW && depth < zBuffer[x0]) PutPixelBlend(x0, y, col, 0.85f);
            if (x1 >= 0 && x1 < renderW && depth < zBuffer[x1]) PutPixelBlend(x1, y, col, 0.85f);
        }
    }
}

#endif
#ifdef CANITY_CREW2
#include "crew_final2.inc"
static int crewReady;
#endif
static void DrawTeammateAvatar(int pid, const CoopPlayerState *p, CoopVisualQualityTier qual, float animClock) {
    float wx = (p->region == COOP_REGION_MAZE) ? p->posX : posX+p->airX-air.x;
    float wy = (p->region == COOP_REGION_MAZE) ? p->posY : posY+p->airY-air.y;

    float depth = 0.0f;
    int sx = 0;
    if (!ProjectWorldPoint(wx, wy, &depth, &sx)) return;

    float unit = RenderProjectionScale(depth);
    int role = p->role & 3;
    CoopAvatarPose pose = CoopDisplayPose(CoopWorld(), pid);

    /* Distance darkening + lighting boost if teammate flashlight is ON */
    float lit = fmaxf(0.28f, fminf(1.0f, 1.45f / (0.65f + depth * 0.18f)));
    if (p->flashlightOn) lit = fminf(1.0f, lit + 0.35f);

#ifndef CANITY_CREW2
    int bodyW = (int)(unit * (role == 3 ? 0.38f : (role == 2 ? 0.28f : 0.32f)));
    if (bodyW < 4) bodyW = 4;

#endif
    float footZ = 0.0f;
    float heightWorld = (pose == COOP_ANIM_DOWNED) ? 0.28f :
                        (pose == COOP_ANIM_REVIVE) ? 0.62f : 0.90f;
    float bob = (pose == COOP_ANIM_SPRINT) ? sinf(animClock * 13.0f) * 0.045f :
                (pose == COOP_ANIM_WALK)   ? sinf(animClock * 8.0f) * 0.025f :
                                             sinf(animClock * 2.2f + (float)pid) * 0.008f;

    int yFeet = (int)RenderProjectHeight(footZ, unit);
    int yHeadTop = (int)RenderProjectHeight(heightWorld + bob, unit);
    int totalH = yFeet - yHeadTop;
    if (totalH < 6) return;

    unsigned int beaconCol = kSlotBeaconCol[pid & 3];
#ifdef CANITY_CREW2
    if(!crewReady)return;
    /* Hysteresis in projected pixels. Near actors and portraits retain the full mesh. */
    static unsigned char distant[COOP_MAX_PLAYERS];
    if(unit<300.f)distant[pid]=1;
    else if(unit>344.f)distant[pid]=0;
    int mesh=role+(distant[pid]?4:0);
    if(!LoadCrew(mesh)){mesh=role;if(!LoadCrew(mesh))return;}
    int radius=(int)(unit*(pose==COOP_ANIM_DOWNED?.55f:.36f))+2;
    int visible=0;
    for(int x=sx-radius;x<=sx+radius;x++){
        if((unsigned)x<(unsigned)renderW && zBuffer[x]>depth-.45f){visible=1;break;}
    }
    if(!visible)return;
    DrawCrew(mesh,p,pose,wx,wy,animClock,lit);
#else
    unsigned int mainCol = kRoleSuitMain[role];
    unsigned int trimCol = kRoleSuitTrim[role];
    /* Low-spec distant simplification (> 9 tiles in LOW mode) */
    if (qual == COOP_VIS_LOW && depth > 9.0f) {
        FillRectZ(sx - bodyW / 2, yHeadTop, sx + bodyW / 2, yFeet, depth, mainCol, lit);
        AddGlowZ(sx, yHeadTop + totalH / 5, bodyW / 3, depth - 0.02f, beaconCol, 0.85f);
        DrawDistinctSlotOutline(pid, sx-bodyW/2-1, yHeadTop, sx+bodyW/2+1, yFeet, depth-0.03f, beaconCol);
        return;
    }

    int torsoTop = yHeadTop + totalH * 22 / 100;
    int hipY     = yHeadTop + totalH * 62 / 100;
    int headW    = bodyW * 52 / 100;
    if (headW < 3) headW = 3;

    if (pose == COOP_ANIM_DOWNED) {
        /* Crawling / downed horizontal industrial silhouette */
        int wDown = (int)(unit * 0.56f);
        FillRectZ(sx - wDown / 2, yHeadTop, sx + wDown / 2, yFeet, depth, mainCol, lit);
        FillRectZ(sx - wDown / 2 + 2, yHeadTop + 2, sx - wDown / 4, yFeet - 2, depth - 0.01f, trimCol, lit);
        /* Urgent pulsing SOS beacon above downed teammate */
        float pulse = 0.45f + 0.55f * fabsf(sinf(animClock * 6.0f));
        AddGlowZ(sx, yHeadTop - bodyW / 3, bodyW / 2, depth - 0.03f, 0x00FF3B30u, pulse);
    } else {
        /* 1. Legs with gait stride */
        int legW = bodyW * 34 / 100;
        if (legW < 2) legW = 2;
        int stride = (pose == COOP_ANIM_SPRINT) ? (int)(sinf(animClock * 13.0f) * (float)totalH * 0.09f) :
                     (pose == COOP_ANIM_WALK)   ? (int)(sinf(animClock * 8.0f)  * (float)totalH * 0.05f) : 0;
        FillRectZ(sx - bodyW * 42 / 100, hipY, sx - bodyW * 42 / 100 + legW, yFeet - (stride > 0 ? stride : 0), depth, 0x00242A36u, lit);
        FillRectZ(sx + bodyW * 42 / 100 - legW, hipY, sx + bodyW * 42 / 100, yFeet + (stride < 0 ? stride : 0), depth, 0x00242A36u, lit);

        /* 2. Torso + role-specific silhouette gear */
        FillRectZ(sx - bodyW / 2, torsoTop, sx + bodyW / 2, hipY, depth, mainCol, lit);
        if (role == 1) {
            /* 01 Cheng Mo: shoulder battery capacitor pack */
            FillRectZ(sx - bodyW * 62 / 100, torsoTop, sx - bodyW / 2 + 2, torsoTop + totalH / 4, depth - 0.01f, 0x0052C8FFu, lit);
        } else if (role == 2) {
            /* 02 Lin Cen: long coat tail + violet prism core */
            FillRectZ(sx - bodyW * 46 / 100, hipY, sx + bodyW * 46 / 100, hipY + totalH * 18 / 100, depth, 0x003B2C52u, lit);
            FillRectZ(sx - 2, torsoTop + totalH / 10, sx + 2, torsoTop + totalH / 5, depth - 0.01f, 0x00D2A8FFu, 0.95f);
        } else if (role == 3) {
            /* 03 Shen Yan: heavy armored pauldrons & tactical shield */
            FillRectZ(sx - bodyW * 64 / 100, torsoTop - 2, sx + bodyW * 64 / 100, torsoTop + totalH / 6, depth - 0.01f, trimCol, lit);
        }

        /* 3. Arms with pose animation (charge / wrench / drag / revive / flashlight) */
        int armW = bodyW * 22 / 100;
        if (armW < 2) armW = 2;
        int armLift = (pose == COOP_ANIM_CHARGE || pose == COOP_ANIM_WRENCH) ? -totalH / 6 :
                      (pose == COOP_ANIM_REVIVE) ? totalH / 8 : 0;
        if (pose == COOP_ANIM_WRENCH) armLift -= (int)(sinf((1.f-wrenchViewTime(CoopWorld(),pid)/.266f)*3.14159f)*totalH*.20f);
        if (pose == COOP_ANIM_THROW) armLift = -totalH/3;
        if (pose == COOP_ANIM_INTERACT) armLift = -totalH/8;
        if (pose == COOP_ANIM_DRAG) armLift = totalH/5;
        if (pose == COOP_ANIM_ABILITY) armLift = -totalH/4;
        FillRectZ(sx - bodyW / 2 - armW, torsoTop + 2 + armLift, sx - bodyW / 2, hipY + armLift / 2, depth, trimCol, lit);
        FillRectZ(sx + bodyW / 2, torsoTop + 2, sx + bodyW / 2 + armW, hipY, depth, trimCol, lit);

        /* A metallic wrench and open jaw distinguish the first wind-up frame
         * from a charged throw; both share the same raised-arm silhouette. */
        if (pose == COOP_ANIM_WRENCH) {
            int gx=sx-bodyW/2-armW/2, gy=torsoTop+3+armLift;
            int reach=bodyW/3+2, jaw=armW/2+1;
            FillRectZ(gx-reach,gy,gx+1,gy+2,depth-.035f,0x009BB0ADu,lit);
            FillRectZ(gx-reach-2,gy-jaw,gx-reach+2,gy+jaw,depth-.036f,0x00A6C0B7u,lit);
            FillRectZ(gx-reach-jaw,gy-jaw,gx-reach-1,gy-jaw+1,depth-.036f,0x00C1D1BFu,lit);
            FillRectZ(gx-reach-jaw,gy+jaw-1,gx-reach-1,gy+jaw,depth-.036f,0x008FA49Cu,lit);
        }

        /* 4. Helmet & visor */
        FillRectZ(sx - headW / 2, yHeadTop, sx + headW / 2, torsoTop, depth, trimCol, lit);
        FillRectZ(sx - headW * 35 / 100, yHeadTop + (torsoTop - yHeadTop) / 3,
                  sx + headW * 35 / 100, yHeadTop + (torsoTop - yHeadTop) * 2 / 3, depth - 0.01f, 0x00101824u, 0.92f);

        /* 5. Role active ability VFX aura (Cheng Mo field / Lin Cen echo / Shen Yan shield) */
        if (pose == COOP_ANIM_ABILITY) {
            if (role == 1) AddGlowZ(sx, (torsoTop + hipY) / 2, bodyW, depth - 0.02f, 0x004EB8FFu, 0.35f);
            else if (role == 2) FillRectZ(sx + bodyW / 2, yHeadTop, sx + bodyW, yFeet, depth + 0.04f, 0x00B88CFFu, 0.38f);
            else if (role == 3) FillRectZ(sx - bodyW * 75 / 100, torsoTop, sx + bodyW * 75 / 100, hipY, depth - 0.04f, 0x0066E8C8u, 0.40f);
        }
    }

    /* Duplicate-role distinction: unique outline shape + distinct shoulder beacon placement & cadence */
    DrawDistinctSlotOutline(pid, sx - bodyW / 2 - 2, yHeadTop - 2, sx + bodyW / 2 + 2, yFeet, depth - 0.02f, beaconCol);

    int bx = sx, by = torsoTop;
    float beaconAlpha = 0.90f;
    if ((pid & 3) == 0) { bx = sx - bodyW / 2; by = torsoTop; }
    else if ((pid & 3) == 1) { bx = sx + bodyW / 2; by = torsoTop; beaconAlpha = ((int)(animClock * 4.0f) & 1) ? 0.95f : 0.35f; }
    else if ((pid & 3) == 2) { bx = sx + (((int)(animClock * 3.0f) & 1) ? bodyW / 2 : -bodyW / 2); by = torsoTop; }
    else { bx = sx; by = yHeadTop - 3; beaconAlpha = 0.55f + 0.45f * sinf(animClock * 5.0f); }
    AddGlowZ(bx, by, (bodyW / 4 > 3 ? bodyW / 4 : 3), depth - 0.03f, beaconCol, beaconAlpha);

#endif
    /* Teammate slot badge (#1-#4) & active speaker indicator */
    if (sx >= 16 && sx < renderW - 16 && yHeadTop > 16 && depth < zBuffer[sx]) {
        char tag[16];
        const CoopVoiceState *vs = CoopVoiceGetState();
        snprintf(tag, sizeof(tag), "#%d%s", pid + 1, vs->peerSpeakTimer[pid] > 0.0f ? " *" : "");
        int halfWidth=TextWidthRaw(tag)/2,clear=1;
        for(int x=sx-halfWidth;x<=sx+halfWidth;x++){
            if((unsigned)x>=(unsigned)renderW || zBuffer[x]<=depth){clear=0;break;}
#ifdef CANITY_CREW2
            if(crewDepth[(size_t)(yHeadTop-9)*renderW+x]*depth>1.02f){clear=0;break;}
#endif
        }
        if(clear)PutTextRaw(sx-halfWidth,yHeadTop-14,tag,beaconCol);
    }

    /* Multi-player dynamic flashlight beam cone (projected forward along teammate dir) */
    if (p->flashlightOn && p->life == COOP_LIFE_ALIVE) {
        int steps = (qual == COOP_VIS_HIGH) ? 4 : (qual == COOP_VIS_MEDIUM ? 2 : 1);
        for (int st = 1; st <= steps; st++) {
            float d = (float)st * 1.15f;
            float lx = wx + p->dirX * d;
            float ly = wy + p->dirY * d;
            if (p->region == COOP_REGION_MAZE && Blocked(lx, ly)) break;
            float ld = 0.0f;
            int lsx = 0;
            if (ProjectWorldPoint(lx, ly, &ld, &lsx)) {
                int lrad = (int)(RenderProjectionScale(ld) * (0.14f + 0.08f * (float)st));
                if (lrad > renderW / 5) lrad = renderW / 5;
                int lcy = (int)RenderProjectHeight(0.45f, RenderProjectionScale(ld));
                AddGlowZ(lsx, lcy, lrad, ld - 0.02f, 0x00FFF2C8u, 0.22f / (float)st);
            }
        }
    }
}

static void DrawWorldTacticalPings(CoopRegion myRegion, float animClock) {
    static const unsigned int kPingCols[4] = { 0x0066E8C8u, 0x00FF4A42u, 0x00F2C864u, 0x00B892FFu };
    static const char *kPingTags[4] = { "[RALLY]", "[DANGER]", "[LOOT]", "[AID]" };

    int count = CoopPingCount();
    for (int i = 0; i < count; i++) {
        const CoopTacticalPing *pg = CoopPingAt(i);
        if (!pg || pg->region != myRegion) continue;
        float depth = 0.0f;
        int sx = 0;
        if (!ProjectWorldPoint(pg->x+(myRegion?posX-air.x:0), pg->y+(myRegion?posY-air.y:0), &depth, &sx)) continue;
        float unit = RenderProjectionScale(depth);
        int cy = (int)RenderProjectHeight(0.65f + 0.08f * sinf(animClock * 5.0f), unit);
        unsigned int col = kPingCols[(int)pg->kind & 3];
        AddGlowZ(sx, cy, 8, depth - 0.05f, col, 0.75f);
        if (sx >= 24 && sx < renderW - 24 && cy > 18 && cy < renderH - 18 && depth < zBuffer[sx]) {
            static const char *kZh[4] = {"[集合]","[危险]","[物资]","[支援]"};
            const char *tag = Tr(kPingTags[(int)pg->kind & 3],kZh[(int)pg->kind & 3]);
            PutTextRaw(sx - TextWidthRaw(tag) / 2, cy - 14, tag, col);
        }
    }
}

static void DrawLocalSanityPhantom(CoopRegion myRegion, float animClock) {
    const CoopLocalHallucination *hl = CoopHallucinationState();
    if (!hl->phantomActive || myRegion != COOP_REGION_MAZE) return;
    float depth = 0.0f;
    int sx = 0;
    if (!ProjectWorldPoint(hl->phantomX, hl->phantomY, &depth, &sx)) return;
    float unit = RenderProjectionScale(depth);
    int w = (int)(unit * 0.28f);
    if (w < 4) w = 4;
    int yFeet = (int)RenderProjectHeight(0.0f, unit);
    int yTop = (int)RenderProjectHeight(0.92f, unit);
    float flicker = 0.16f + 0.14f * fabsf(sinf(animClock * 11.0f));
    FillRectZ(sx - w / 2, yTop, sx + w / 2, yFeet, depth, 0x001E102Cu, flicker * hl->hallucinationIntensity);
    AddGlowZ(sx, yTop + (yFeet - yTop) / 5, w / 3, depth - 0.01f, 0x00A86BFFu, flicker * 0.75f);
}

void CoopRenderWorldAvatarsAndLights(void) {
    if (!CoopIsActive() || !pixels || renderW <= 0 || renderH <= 0) return;
    const CoopWorldState *w = CoopWorld();
    int lpid = w->localView.localPlayerId;
    if (lpid < 0 || lpid >= COOP_MAX_PLAYERS) lpid = 0;

    int viewPid = lpid;
    if ((w->players[lpid].life == COOP_LIFE_DEAD || w->players[lpid].seat == COOP_SEAT_EXTRACTED) &&
        w->localView.spectatePlayerId >= 0 && w->localView.spectatePlayerId < COOP_MAX_PLAYERS) {
        viewPid = w->localView.spectatePlayerId;
    }
    CoopRegion myRegion = w->players[viewPid].region;
    CoopVisualQualityTier qual = CoopRenderQualityTier();
    float animClock = CoopAvatarClock(w);

    /* Salvage satchels sit on their own region's floor; no floating label through walls. */
    for(int i=0;i<COOP_BAG_SLOTS;i++){
        const CoopDroppedBag*b=&w->bags[i];if(!b->active||b->region!=(int)myRegion)continue;
        float z;int x;
        if(!ProjectWorldPoint(b->x+(myRegion?posX-air.x:0),b->y+(myRegion?posY-air.y:0),&z,&x))continue;
        float u=RenderProjectionScale(z);int sz=(int)fmaxf(4,.17f*u),base=(int)RenderProjectHeight(0,u);
        int top=(int)RenderProjectHeight(.24f,u),h=base-top;
        FillRectZ(x-sz/2,top-h/4,x+sz/2,top,z,0x00534C40u,1);
        FillRectZ(x-sz/3,top-h/7,x+sz/3,top,z,0x001B1917u,1);
        FillRectZ(x-sz,top,x+sz,base,z,0x0064563Fu,1);
        FillRectZ(x-sz,top,x+sz,top+h/3,z,0x008E7851u,1);
        FillRectZ(x-sz/2,top,x-sz/4,base,z,0x0035302Au,1);
        FillRectZ(x+sz/4,top,x+sz/2,base,z,0x0035302Au,1);
        FillRectZ(x+sz/4,top+h/4,x+sz/2,top+h/2,z,0x00C5B989u,1);
    }

    /* Sort remote teammates back-to-front by squared distance so near overlaps far cleanly. */
    int order[COOP_MAX_PLAYERS];
    float dist2[COOP_MAX_PLAYERS];
    int count = 0;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        if (i == viewPid) continue;
        const CoopPlayerState *p = &w->players[i];
        if (!p->active || p->life == COOP_LIFE_DEAD) continue;
        if (p->seat == COOP_SEAT_EXTRACTED || p->seat == COOP_SEAT_MIA) continue;
        if (p->region != myRegion) continue;
        if (p->hiddenIn >= 0 || p->cabinBoothSlot >= 0) continue;
        float wx = (p->region == COOP_REGION_MAZE) ? p->posX : posX+p->airX-air.x;
        float wy = (p->region == COOP_REGION_MAZE) ? p->posY : posY+p->airY-air.y;
        order[count] = i;
        dist2[count] = (wx - posX) * (wx - posX) + (wy - posY) * (wy - posY);
        count++;
    }
    for (int i = 0; i < count; i++) {
        for (int j = i + 1; j < count; j++) {
            if (dist2[j] > dist2[i]) {
                float td = dist2[i]; dist2[i] = dist2[j]; dist2[j] = td;
                int ti = order[i]; order[i] = order[j]; order[j] = ti;
            }
        }
    }

#ifdef CANITY_CREW2
    crewReady=count && BeginCrew();
#endif
    for (int i = 0; i < count; i++) {
        int pid = order[i];
        DrawTeammateAvatar(pid, &w->players[pid], qual, animClock);
    }

    DrawWorldTacticalPings(myRegion, animClock);
    DrawLocalSanityPhantom(myRegion, animClock);
}
