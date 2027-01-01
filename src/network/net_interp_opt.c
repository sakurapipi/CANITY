/* CANITY 2.6.0 Connection (C6 Balance & Stability)
 * Adaptive 80-120ms jitter interpolation buffer & distant entity update tiering. */

#include "network/net_interp_opt.h"
#include "coop/coop_session.h"
#include "common.h"
#include "entity.h"
#include "station_combat_p6.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY

void NetInterpInit(NetInterpBuffer *buf) {
    if (!buf) return;
    memset(buf, 0, sizeof(*buf));
    buf->targetDelayMs = 90.0f;
}

void NetInterpPush(NetInterpBuffer *buf, double nowSec, const NetWorldSnapshot *snap, int rttMs) {
    if (!buf || !snap) return;
    if (buf->count) {
        const NetWorldSnapshot *prev = &buf->samples[buf->count - 1].snap;
        if (snap->matchId != prev->matchId || snap->floor != prev->floor) NetInterpInit(buf);
        else if ((int32_t)(snap->tickCount - prev->tickCount) <= 0) return;
    }
    if (buf->lastRecvSec > 0.0) {
        double gapMs = (nowSec - buf->lastRecvSec) * 1000.0;
        double errMs = fabs(gapMs - 40.0); /* Expected 25Hz = 40ms spacing */
        buf->jitterEwmaMs = buf->jitterEwmaMs * 0.85f + (float)errMs * 0.15f;
    }
    buf->lastRecvSec = nowSec;

    /* Adapt smoothly between 80ms and 120ms based on RTT + jitter. */
    float desired = 80.0f + buf->jitterEwmaMs * 1.4f + (rttMs > 120 ? 15.0f : 0.0f);
    if (desired < NET_INTERP_MIN_MS) desired = NET_INTERP_MIN_MS;
    if (desired > NET_INTERP_MAX_MS) desired = NET_INTERP_MAX_MS;
    buf->targetDelayMs += (desired - buf->targetDelayMs) * 0.20f;

    if (buf->count < NET_INTERP_BUF_SLOTS) {
        buf->samples[buf->count].valid = 1;
        buf->samples[buf->count].recvTimeSec = nowSec;
        buf->samples[buf->count].snap = *snap;
        buf->count++;
    } else {
        memmove(&buf->samples[0], &buf->samples[1], sizeof(NetInterpSample) * (NET_INTERP_BUF_SLOTS - 1));
        buf->samples[NET_INTERP_BUF_SLOTS - 1].valid = 1;
        buf->samples[NET_INTERP_BUF_SLOTS - 1].recvTimeSec = nowSec;
        buf->samples[NET_INTERP_BUF_SLOTS - 1].snap = *snap;
    }
}

static float LerpF(float a, float b, float t) { return a + (b - a) * t; }

void NetApplySeatPose(CoopPlayerState *p,const NetSnapPlayer *sp,int local){
    int discontinuity=!p->active || p->seat!=(CoopSeatState)sp->seat ||
        p->region!=(CoopRegion)sp->region || p->life!=(CoopLifeState)sp->life ||
        p->hiddenIn!=sp->hiddenIn || p->cabinBoothSlot!=sp->cabinBoothSlot ||
        p->dragTargetId!=sp->dragTargetId;
    float dist=sp->region==COOP_REGION_MAZE?hypotf(sp->posX-p->posX,sp->posY-p->posY):
                                               hypotf(sp->airX-p->airX,sp->airY-p->airY);
    float gain=(!local||discontinuity||dist>.60f)?1.f:(dist>.18f?.65f:.35f);
    p->posX+=(sp->posX-p->posX)*gain;p->posY+=(sp->posY-p->posY)*gain;
    p->airX+=(sp->airX-p->airX)*gain;p->airY+=(sp->airY-p->airY)*gain;
    if(!local||discontinuity){p->dirX=sp->dirX;p->dirY=sp->dirY;p->pitch=sp->pitch;}
}
int NetInterpApply(const NetInterpBuffer *buf, double nowSec, int localPid) {
    if (!buf || buf->count < 2) return 0;
    double renderT = nowSec - ((double)buf->targetDelayMs / 1000.0);

    int idxA = 0, idxB = buf->count - 1;
    for (int i = 0; i < buf->count - 1; i++) {
        if (buf->samples[i].recvTimeSec <= renderT && buf->samples[i + 1].recvTimeSec >= renderT) {
            idxA = i;
            idxB = i + 1;
            break;
        }
    }
    if (renderT >= buf->samples[buf->count - 1].recvTimeSec) {
        idxA = buf->count - 2;
        idxB = buf->count - 1;
    } else if (renderT <= buf->samples[0].recvTimeSec) {
        idxA = 0;
        idxB = 1;
    }

    const NetInterpSample *sa = &buf->samples[idxA];
    const NetInterpSample *sb = &buf->samples[idxB];
    double span = sb->recvTimeSec - sa->recvTimeSec;
    float alpha = (span > 0.0005) ? (float)((renderT - sa->recvTimeSec) / span) : 1.0f;
    if (alpha < 0.0f) alpha = 0.0f;
    if (alpha > 1.0f) alpha = 1.0f;

    CoopWorldState *w = CoopWorld();
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        if (i == localPid) continue; /* Local player uses client prediction + authoritative reconcile */
        const NetSnapPlayer *pa = &sa->snap.players[i];
        const NetSnapPlayer *pb = &sb->snap.players[i];
        if (!pb->active) continue;
        CoopPlayerState *dst = &w->players[i];
        if (!dst->active || dst->region != (CoopRegion)pb->region || dst->life != (CoopLifeState)pb->life ||
            dst->seat!=(CoopSeatState)pb->seat || dst->hiddenIn!=pb->hiddenIn ||
            dst->cabinBoothSlot!=pb->cabinBoothSlot || pa->seat!=pb->seat ||
            pa->hiddenIn!=pb->hiddenIn || pa->cabinBoothSlot!=pb->cabinBoothSlot ||
            pa->dragTargetId!=pb->dragTargetId ||
            hypotf(pa->airX-pb->airX,pa->airY-pb->airY)>.95f ||
            !pa->active || pa->region != pb->region || pa->life != pb->life ||
            hypotf(pa->posX - pb->posX, pa->posY - pb->posY) > .95f) continue;
        {
            dst->posX = LerpF(pa->posX, pb->posX, alpha);
            dst->posY = LerpF(pa->posY, pb->posY, alpha);
            dst->airX = LerpF(pa->airX, pb->airX, alpha);
            dst->airY = LerpF(pa->airY, pb->airY, alpha);
        }
        float dx = LerpF(pa->dirX, pb->dirX, alpha);
        float dy = LerpF(pa->dirY, pb->dirY, alpha);
        float len = hypotf(dx, dy);
        if (len > 0.001f) { dst->dirX = dx / len; dst->dirY = dy / len; }
        dst->pitch = LerpF(pa->pitch, pb->pitch, alpha);
    }

    for (int i = 0; i < MON_HUNTER_MAX; i++) {
        const NetSnapHunter *ha = &sa->snap.hunters[i];
        const NetSnapHunter *hb = &sb->snap.hunters[i];
        if (!ha->active || !hb->active || !monHunters[i].active ||
            ha->lastRegion != hb->lastRegion || hypotf(hb->x-ha->x,hb->y-ha->y)>3.0f) continue;
        monHunters[i].x = LerpF(ha->x, hb->x, alpha);
        monHunters[i].y = LerpF(ha->y, hb->y, alpha);
    }
    return 1;
}

/* Section 09.2 frequency tiering:
 *   - Near same-region entities (<= 12 tiles): full 25Hz (every snapshot)
 *   - Mid-range (12..20 tiles): ~12.5Hz (every 2nd snapshot)
 *   - Far (> 20 tiles) or cross-region: ~6.25Hz (every 4th snapshot) */
int NetServerEntityRelevanceDue(uint32_t snapSeq, int sameRegion, float distTiles) {
    if (sameRegion && distTiles <= 12.0f) return 1;
    if (sameRegion && distTiles <= 20.0f) return (snapSeq & 1u) == 0u;
    return (snapSeq & 3u) == 0u;
}

/* Preserve last *visible* sample between distant refreshes. An occluded/other-region
 * hunter never carries exact live coordinates, even on a far update tick. */
void NetFilterVisibleHunters(NetWorldSnapshot *out, NetSnapHunter history[MON_HUNTER_MAX],
                             const CoopPlayerState *observer, uint32_t seq) {
    if (!out || !history || !observer) return;
    for (int i = 0; i < MON_HUNTER_MAX; ++i) {
        NetSnapHunter *h = &out->hunters[i];
        const int cabin=(h->lastRegion&0x80u)!=0;
        int visible=cabin?(observer->region==COOP_REGION_AIRLOCK_EAST && observer->cabinBoothSlot<0 &&
                            AirP6LocalClear(observer->airX,observer->airY,h->x,h->y)):
                           (observer->region==COOP_REGION_MAZE && HasLOS(observer->posX,observer->posY,h->x,h->y));
        if (!h->active || !visible) {
            memset(h,0,sizeof(*h)); h->targetPid = -1;
            history[i] = *h;
        } else {
            float d = hypotf(h->x - (cabin?observer->airX:observer->posX), h->y - (cabin?observer->airY:observer->posY));
            if (history[i].active && history[i].lastRegion==h->lastRegion && !NetServerEntityRelevanceDue(seq, 1, d)) *h = history[i];
            else history[i] = *h;
        }
    }
}
