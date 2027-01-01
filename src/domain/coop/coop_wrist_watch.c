/* CANITY 2.6.0 Connection (C5 Characters, Immersion & Comms)
 * 5-tier priority cooperative wrist watch HUD:
 *   P1 Downed Teammate SOS
 *   P2 Station Seal / Rally
 *   P3 Active Teammate Tactical Ping
 *   P4 Floor Objective (Fuse / Breaker / Exit)
 *   P5 Unsearched Container within 11x11 (Chebyshev <= 5.5 tiles) */

#include "coop/coop_immersion.h"
#include "coop/coop_closure.h"
#include "coop/coop_session.h"
#include "common.h"
#include "world_api.h"
#include "airlock.h"
#include "present_api.h"
#include "ui.h"
#include "plat.h"
#include "state.h"
#include "ui_theme.h"
#include "lang.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY

static float ComputeRelAngle(float px, float py, float dx, float dy, float tx, float ty) {
    float vx = tx - px, vy = ty - py;
    float targetAng = atan2f(vy, vx);
    float lookAng = atan2f(dy, dx);
    float rel = targetAng - lookAng;
    while (rel > 3.14159265f) rel -= 6.2831853f;
    while (rel < -3.14159265f) rel += 6.2831853f;
    return rel;
}

int CoopWristEvaluate(CoopWristGuidance *out) {
    if (!out) return 0;
    memset(out, 0, sizeof(*out));
    if (!CoopIsActive()) return 0;

    const CoopWorldState *w = CoopWorld();
    int lpid = w->localView.localPlayerId;
    if (lpid < 0 || lpid >= COOP_MAX_PLAYERS || !w->players[lpid].active) return 0;
    const CoopPlayerState *me = &w->players[lpid];
    float mx = (me->region == COOP_REGION_MAZE) ? me->posX : me->airX;
    float my = (me->region == COOP_REGION_MAZE) ? me->posY : me->airY;

    /* P1: Downed teammate SOS (highest priority; picks shortest bleedout timer) */
    int downedPid = -1;
    float minBleed = 1e9f;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        const CoopPlayerState *p = &w->players[i];
        if (i == lpid || !p->active || p->life != COOP_LIFE_DOWNED) continue;
        if (p->bleedoutTimer < minBleed) { minBleed = p->bleedoutTimer; downedPid = i; }
    }
    if (downedPid >= 0) {
        const CoopPlayerState *dp = &w->players[downedPid];
        float tx = (dp->region == COOP_REGION_MAZE) ? dp->posX : dp->airX;
        float ty = (dp->region == COOP_REGION_MAZE) ? dp->posY : dp->airY;
        if (me->region != dp->region) {
            /* Point to the next traversable portal on THIS side of the boundary. */
            if (me->region != COOP_REGION_MAZE) { tx=1.08f; ty=2.5f; }
            else { AirDoor d; if (AirGetDoor(dp->region == COOP_REGION_AIRLOCK_WEST,&d)) {tx=d.x;ty=d.y;}
                   else {tx=exitX;ty=exitY;} }
        }
        out->prio = WRIST_PRIO_DOWNED;
        out->subjectPid = downedPid;
        out->targetX = tx; out->targetY = ty;
        out->dist = hypotf(tx - mx, ty - my);
        out->relAngleRad = ComputeRelAngle(mx, my, me->dirX, me->dirY, tx, ty);
        snprintf(out->labelEn, sizeof(out->labelEn), "P1 SOS #%d (%.0fs)", downedPid + 1, (double)dp->bleedoutTimer);
        snprintf(out->labelZh, sizeof(out->labelZh), "P1 倒地求救 #%d (%.0fs)", downedPid + 1, (double)dp->bleedoutTimer);
        return 1;
    }

    /* P2: Station Seal / Emergency Rally */
    int anyInCabin = 0;
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        if (w->players[i].active && w->players[i].region == COOP_REGION_AIRLOCK_EAST &&
            w->players[i].life == COOP_LIFE_ALIVE) {
            anyInCabin = 1; break;
        }
    }
    if ((w->emergency.alarmActive || (w->sharedBreakerOpen && anyInCabin)) &&
        me->region == COOP_REGION_MAZE) {
        AirDoor d0;
        float tx = exitX, ty = exitY;
        if (AirGetDoor(0, &d0)) { tx = d0.x; ty = d0.y; }
        out->prio = WRIST_PRIO_SEAL;
        out->subjectPid = -1;
        out->targetX = tx; out->targetY = ty;
        out->dist = hypotf(tx - mx, ty - my);
        out->relAngleRad = ComputeRelAngle(mx, my, me->dirX, me->dirY, tx, ty);
        snprintf(out->labelEn, sizeof(out->labelEn), "%s",
                 w->emergency.alarmActive ? "P2 EMERGENCY SEAL" : "P2 SEAL RALLY");
        snprintf(out->labelZh, sizeof(out->labelZh), "%s",
                 w->emergency.alarmActive ? "P2 紧急封门集结" : "P2 封门集结");
        return 1;
    }

    /* P3: Active Teammate Tactical Ping */
    const CoopTacticalPing *bestPing = NULL;
    int pCount = CoopPingCount();
    for (int i = 0; i < pCount; i++) {
        const CoopTacticalPing *pg = CoopPingAt(i);
        if (!pg || pg->region != me->region) continue;
        if (!bestPing || pg->ttl > bestPing->ttl) bestPing = pg;
    }
    if (bestPing) {
        static const char *kEn[4] = { "P3 PING RALLY", "P3 PING DANGER", "P3 PING LOOT", "P3 PING AID" };
        static const char *kZh[4] = { "P3 标点：集结", "P3 标点：危险", "P3 标点：物资", "P3 标点：支援" };
        out->prio = WRIST_PRIO_PING;
        out->subjectPid = bestPing->senderPid;
        out->targetX = bestPing->x; out->targetY = bestPing->y;
        out->dist = hypotf(bestPing->x - mx, bestPing->y - my);
        out->relAngleRad = ComputeRelAngle(mx, my, me->dirX, me->dirY, bestPing->x, bestPing->y);
        snprintf(out->labelEn, sizeof(out->labelEn), "%s #%d", kEn[(int)bestPing->kind & 3], bestPing->senderPid + 1);
        snprintf(out->labelZh, sizeof(out->labelZh), "%s #%d", kZh[(int)bestPing->kind & 3], bestPing->senderPid + 1);
        return 1;
    }

    /* P4: Floor Objective (Breaker / Exit) */
    if (me->region == COOP_REGION_MAZE) {
        if (w->sharedBreakerOpen) {
            out->prio = WRIST_PRIO_OBJECTIVE;
            out->targetX = exitX; out->targetY = exitY;
            out->dist = hypotf(exitX - mx, exitY - my);
            out->relAngleRad = ComputeRelAngle(mx, my, me->dirX, me->dirY, exitX, exitY);
            snprintf(out->labelEn, sizeof(out->labelEn), "P4 EXIT STATION");
            snprintf(out->labelZh, sizeof(out->labelZh), "P4 目标：撤离中转站");
            return 1;
        } else if (w->sharedFusesHeld >= w->sharedFusesNeeded && breaker.active) {
            out->prio = WRIST_PRIO_OBJECTIVE;
            out->targetX = breaker.x; out->targetY = breaker.y;
            out->dist = hypotf(breaker.x - mx, breaker.y - my);
            out->relAngleRad = ComputeRelAngle(mx, my, me->dirX, me->dirY, breaker.x, breaker.y);
            snprintf(out->labelEn, sizeof(out->labelEn), "P4 MASTER BREAKER");
            snprintf(out->labelZh, sizeof(out->labelZh), "P4 目标：配电总闸");
            return 1;
        }
    }

    /* A discovered fuse outranks anonymous nearby loot without leaking unexplored rooms. */
    if (me->region == COOP_REGION_MAZE && w->sharedFusesHeld < w->sharedFusesNeeded) {
        int best=-1; float nearest=1e9f;
        for(int i=0;i<containerCount && i<MAX_CONTAINERS;i++){
            const Container *c=&containers[i]; int x=(int)c->x,y=(int)c->y;
            if(!c->active || c->searched || c->content!=1 || w->crateClaims[i].contentsTaken ||
               x<0||y<0||x>=MAP_WIDTH||y>=MAP_HEIGHT||!explored[y][x]) continue;
            float dist=hypotf(c->x-mx,c->y-my); if(dist<nearest){nearest=dist;best=i;}
        }
        if(best>=0){
            out->prio=WRIST_PRIO_OBJECTIVE;out->subjectPid=-1;out->dist=nearest;
            out->targetX=containers[best].x;out->targetY=containers[best].y;
            out->relAngleRad=ComputeRelAngle(mx,my,me->dirX,me->dirY,out->targetX,out->targetY);
            snprintf(out->labelEn,sizeof out->labelEn,"P4 FUSE CHEST");
            snprintf(out->labelZh,sizeof out->labelZh,"P4 保险丝箱");
            return 1;
        }
    }
    /* P5: Unsearched Container within 11x11 (Chebyshev <= 5.5 tiles) */
    if (me->region == COOP_REGION_MAZE) {
        int bestCrate = -1;
        float bestD2 = 1e9f;
        for (int i = 0; i < containerCount && i < MAX_CONTAINERS; i++) {
            if (!containers[i].active || containers[i].searched) continue;
            if (w->crateClaims[i].contentsTaken) continue;
            float dx = fabsf(containers[i].x - mx);
            float dy = fabsf(containers[i].y - my);
            if (dx > 5.5f || dy > 5.5f) continue; /* Strict 11x11 window */
            float d2 = dx * dx + dy * dy;
            if (d2 < bestD2) { bestD2 = d2; bestCrate = i; }
        }
        if (bestCrate >= 0) {
            out->prio = WRIST_PRIO_CRATE11;
            out->targetX = containers[bestCrate].x;
            out->targetY = containers[bestCrate].y;
            out->dist = sqrtf(bestD2);
            out->relAngleRad = ComputeRelAngle(mx, my, me->dirX, me->dirY, out->targetX, out->targetY);
            snprintf(out->labelEn, sizeof(out->labelEn), "P5 CRATE (11x11)");
            snprintf(out->labelZh, sizeof(out->labelZh), "P5 附近宝箱 (11x11)");
            return 1;
        }
    }

    return 0;
}

static const char *CompassArrow(float relAngle) {
    if (relAngle > -0.45f && relAngle < 0.45f) return "^";
    if (relAngle >= 0.45f && relAngle < 1.15f) return "/>";
    if (relAngle >= 1.15f && relAngle < 2.00f) return ">";
    if (relAngle <= -0.45f && relAngle > -1.15f) return "<\\";
    if (relAngle <= -1.15f && relAngle > -2.00f) return "<";
    return "v";
}

int CoopLocalMotionHint(int english,char *out,int cap){
    if(!out||cap<=0)return 0;
    *out=0;
    const CoopWorldState*w=CoopWorld();int pid=w->localView.localPlayerId;
    if(!w->active||(unsigned)pid>=COOP_MAX_PLAYERS||!w->players[pid].active||w->players[pid].life!=COOP_LIFE_ALIVE)return 0;
    if(w->special.webRemain[pid]>0.f)
        snprintf(out,(size_t)cap,english?"Trapped in web: tap E  %.1fs":"蛛网：连按 E 挣脱  %.1f秒",(double)w->special.webRemain[pid]);
    else if(w->special.slow[pid]>0.f)
        snprintf(out,(size_t)cap,english?"Slowed  %.1fs":"减速  %.1f秒",(double)w->special.slow[pid]);
    return *out!=0;
}

void CoopWristDrawHud(void) {
    if (!CoopIsActive()) return;

    /* 1. 5-tier priority wrist watch readout (bottom-left industrial module; 10Hz cached eval) */
    static CoopWristGuidance s_cachedG;
    static int s_cachedHas = 0;
    static double s_lastEvalT = -10.0;
    if (g_timeSec - s_lastEvalT >= 0.10 || g_timeSec < s_lastEvalT) {
        s_cachedHas = CoopWristEvaluate(&s_cachedG);
        s_lastEvalT = g_timeSec;
    }
    int m = UIS(12);
    int wBox = UIS(248);
    int hBox = UIS(54);
    int x0 = m;
    int y0 = winH - UIS(222);
    int detailed = ActionIsDown(ACT_WRIST) || PlatKeyDown(VK_TAB);
    if (s_cachedHas && (detailed || s_cachedG.prio<=WRIST_PRIO_SEAL)) {
        const CoopWristGuidance *g = &s_cachedG;
        unsigned int col = (g->prio == WRIST_PRIO_DOWNED) ? UI_DANGER :
                           (g->prio == WRIST_PRIO_SEAL)   ? UI_WARN :
                           (g->prio == WRIST_PRIO_PING)   ? 0x00C8ADFFu :
                           (g->prio == WRIST_PRIO_OBJECTIVE) ? UI_OK : UI_GOLD;
        BlendRectWin(x0, y0, x0 + wBox, y0 + hBox, 0x00130E20u, 0.88f);
        FrameRectWin(x0, y0, x0 + wBox, y0 + hBox, col, 0.92f, 1);

        char topLine[128], botLine[128];
        snprintf(topLine, sizeof(topLine), "[%s] %.60s", CompassArrow(g->relAngleRad),
                 g_lang == LANG_ZH ? g->labelZh : g->labelEn);
        snprintf(botLine, sizeof(botLine), Tr("DIST: %.1fm | Z/X/C/T PING", "距离: %.1f 格 | Z/X/C/T 标点"),
                 (double)g->dist);
        DrawTextSmallLiteralWin(x0 + UIS(8), y0 + UIS(6), topLine, col);
        DrawTextSmallLiteralWin(x0 + UIS(8), y0 + UIS(30), botLine, UI_INK_DIM);
    }

    /* 2. Proximity voice PTT / Mute / Monster-Attract status pill */
    const CoopVoiceState *vs = CoopVoiceGetState();
    {
    /* Keep the entire lower-right wrist dial outside the PTT overlay.
       On narrow displays scale the actual label into the remaining rail. */
    int vw = winW*21/100;
    if(vw>UIS(230))vw=UIS(230);
    int vx0 = winW-m-vw, vy0 = winH - UIS(47), vh = UIS(26);
    BlendRectWin(vx0, vy0, vx0 + vw, vy0 + vh, 0x00120D1Eu, 0.84f);
    unsigned int vCol = vs->selfMuted ? UI_DANGER : (vs->pttActive ? UI_OK : UI_INK_DIM);
    FrameRectWin(vx0, vy0, vx0 + vw, vy0 + vh, vCol, 0.85f, 1);
    char vLine[96];
    snprintf(vLine,sizeof vLine,Tr("[%s] Talk  [%s] Mute  %s","[%s] 说话  [%s] 静音  %s"),
        CoopKeyLabel(CK_VOICE),CoopKeyLabel(CK_MUTE),
        vs->selfMuted?Tr("MUTED","已静音"):vs->pttActive?Tr("LIVE","发话中"):vs->voiceAttractsMonsters?Tr("Noise","招怪"):"");
    if (PlatKeyDown(VK_TAB)) {
        snprintf(vLine,sizeof vLine,Tr("F1-4 MUTE %s%s%s%s  [ ] VOL %d%%","F1-4 静音 %s%s%s%s  [ ] 音量 %d%%"),
            (vs->mutedPeerMask&1)?"1":"-", (vs->mutedPeerMask&2)?"2":"-",
            (vs->mutedPeerMask&4)?"3":"-", (vs->mutedPeerMask&8)?"4":"-", (int)(vs->outputVolume*100.f+.5f));
    }
    UiFitSettingLine((RECT){vx0+UIS(5),vy0+UIS(3),vx0+vw-UIS(5),vy0+vh-UIS(3)},vLine,vCol,-1);
    }

    char interact[128];
    if(CoopLocalMotionHint(g_lang!=LANG_ZH,interact,sizeof interact))
        DrawTextSmallLiteralWin(winW/2-UIS(64),winH-UIS(146),interact,UI_WARN);
    int own=CoopWorld()->localView.localPlayerId;
    if((unsigned)own<COOP_MAX_PLAYERS && CoopWorld()->special.webRemain[own]<=0 &&
       CoopInteractPrompt(CoopWorld()->localView.localPlayerId,g_lang!=LANG_ZH,interact,sizeof interact))
        DrawTextSmallLiteralWin(winW/2-UIS(64),winH-UIS(122),interact,UI_GOLD);
    /* 3. Per-player local sanity stress vignette pulse (purely local, never hits teammates) */
    const CoopLocalHallucination *hl = CoopHallucinationState();
    if (hl->hallucinationIntensity > 0.05f) {
        float pulse = hl->hallucinationIntensity * (0.14f + 0.08f * sinf((float)g_timeSec * 5.2f));
        int band = UIS(16);
        BlendRectWin(0, 0, winW, band, 0x002B0C3Cu, pulse);
        BlendRectWin(0, winH - band, winW, winH, 0x002B0C3Cu, pulse);
    }
}
