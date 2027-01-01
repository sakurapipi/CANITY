#include "airlock.h"
#include "env_shelf260.h"
/* Target selection only; input edges are consumed by the caller. */
#include "campaign_ops.h"
#include "campaign.h"
#include "common.h"
#include "entity.h"
#include "tutorial.h"
#include "interaction.h"
#include "loop_api.h"
#include "protocol.h"
#include "entity.h"
#include "state.h"
#include "world_api.h"
#include "present_api.h"
#include "hatch.h"
#include "map_rooms.h"
#include "room_theme.h"
#include "skills.h"
#include "run_economy.h"
#include "environment_256.h"
#include "config_256.h"
#include "spatial_anchor.h"

float HeldInteractionSeconds(int kind) {
    if(kind==2 && grid257.count)return CircuitHold();
    if(kind==2 && SkillOwned(SK_FUSE_LESS) && !(GrowthFuseBenefits()&1))return SEARCH_TIME*.85f;
    if(kind==3 && campaignMode){float op=CampaignOpSeconds(hoverIndex);if(op>0)return op;}
    if(kind==4 && hoverIndex==0 && CanityRules256Active() && roomTheme.active &&
       roomTheme.theme==HATCH_POWER && !Env256IsFinalContainmentFloor(currentLevel) &&
       RoomThemeIsCurrent(0) && roomTheme.prepared!=3)return 4.f;
    return kind==1 || kind==3 ? SEARCH_TIME*RunSearchTimeMul()*BenchSearchTimeMul() : SEARCH_TIME;
}

/* Devices cannot be operated through the enclosing room wall. */
static int RoomDeviceVisible(float x,float y) {
    float dx=x-posX,dy=y-posY;
    int steps=(int)(sqrtf(dx*dx+dy*dy)*12)+1;
    if(steps>64)return 0;
    for(int i=1;i<=steps;i++) {
        int cx=(int)floorf(posX+dx*i/steps),cy=(int)floorf(posY+dy*i/steps);
        if(cx<0 || cy<0 || cx>=MAP_WIDTH || cy>=MAP_HEIGHT || worldMap[cy][cx])return 0;
    }
    return 1;
}

/* A new wall recess is an actual object behind a front opening. Keep
   old runs' interaction ranges; do not mistake its walkable approach for
   the object itself or grant access through an adjacent wall. */
int InteractionCanFocus(int anchorKind,int slot,float x,float y,float maxRange,float minFacing) {
    const float dx=x-posX,dy=y-posY,d2=dx*dx+dy*dy;
    if (!(d2<maxRange*maxRange) || !HasLOS(posX,posY,x,y))return 0;
    if (CanityMapGenUsesAlcoves(g_c256.mapGenVersion)) {
        const SpatialAnchor *a=anchorKind?SpatialAnchorFind(anchorKind,slot):NULL;
        /* Rebuilt anchors always share their entity position. Never apply an
           old anchor to a replaced or newly moved object. */
        if (a && Dist2(x,y,a->x,a->y)<.0001f) {
            if (a->recess && ((anchorKind==ANCHOR_HIDESPOT &&
                  (g_c256.mapGenVersion==CANITY_MAPGEN_256_DENSE?
                   Blocked(a->approachX,a->approachY):Blocked(x,y))) ||
                (posX-x)*(a->approachX-x)+(posY-y)*(a->approachY-y)<-.02f))
                return 0;
            if (a->recess || a->supportKind!=SUPPORT_STANDALONE)
                minFacing=fmaxf(minFacing,.35f);
        } else if (!anchorKind) {
            minFacing=fmaxf(minFacing,.35f);
        }
    }
    return minFacing<=-1.f || !d2 || dx*dirX+dy*dirY>=minFacing*sqrtf(d2);
}

int InteractionKnownFinalFuse(void) {
    if (!CanityRules256Active() || trainingMode || protocolRun.story || grid257.count ||
        breakerOpen || fusesNeeded - fusesHeld != 1) return -1;
    int known = -1;
    for (int i=0; i<containerCount; i++) {
        const Container *c=&containers[i];
        if (!c->active || c->searched || c->content != 1 || c->mimicHost || c->mimicShell ||
            RoomThemeVaultChest(i)) continue;
        int x=(int)c->x, y=(int)c->y;
        if (known >= 0 || (unsigned)x >= MAP_WIDTH || (unsigned)y >= MAP_HEIGHT || !explored[y][x])
            return -1;
        known=i;
    }
    return known;
}

void InteractionRefreshTargets(void) {
    hoverKind = 0;
    hoverIndex = -1;
    if (protocolRun.story) {
        int device=ProtocolNearestDevice();
        if (device>=0) {hoverKind=INTERACT_STORY_DEVICE;hoverIndex=device;return;}
    }
    /* Campaign fixtures get priority only within their own reachable surface. */
    if(campaignMode){
        float best=INTERACT_RANGE*INTERACT_RANGE;
        for(int p=0;p<roomPropCount;p++){
            if(!roomProps[p].active||!roomProps[p].searchLeft||CampaignOpAtProp(p)<0)continue;
            float d=Dist2(posX,posY,roomProps[p].x,roomProps[p].y);
            if(d<best&&RoomDeviceVisible(roomProps[p].x,roomProps[p].y) &&
               (!CanityMapGenUsesAlcoves(g_c256.mapGenVersion) ||
                InteractionCanFocus(0,p,roomProps[p].x,roomProps[p].y,INTERACT_RANGE,-1.f))){hoverKind=3;hoverIndex=p;best=d;}
        }
        if(hoverKind)return;
    }
    /* The saved hatch controller is co-located with the central mechanism. */
    float deviceDistance=INTERACT_RANGE*INTERACT_RANGE;
    for(int i=0;i<hatchCount;i++)if(RoomThemeIsCurrent(i) && hatches[i].state==HATCH_SEALED && RoomDeviceVisible(hatches[i].x,hatches[i].y)) {
        float d=Dist2(posX,posY,hatches[i].x,hatches[i].y);
        if(d<deviceDistance &&
           (!CanityMapGenUsesAlcoves(g_c256.mapGenVersion) ||
            InteractionCanFocus(0,i,hatches[i].x,hatches[i].y,INTERACT_RANGE,-1.f))){
            deviceDistance=d;hoverKind=4;hoverIndex=i;
        }
    }
    for (int i=0;i<roomPropCount;i++) {
        if (roomTheme.theme==HATCH_POWER && roomProps[i].searched) continue;
        if (!(roomProps[i].active && RoomPropIsControl(roomProps[i].kind) &&
        hatchCount &&
        hatches[0].state==HATCH_SEALED && RoomDeviceVisible(roomProps[i].x,roomProps[i].y))) continue;
        float d=Dist2(posX,posY,roomProps[i].x,roomProps[i].y);
        if(d<deviceDistance &&
           (!CanityMapGenUsesAlcoves(g_c256.mapGenVersion) ||
            InteractionCanFocus(0,i,roomProps[i].x,roomProps[i].y,INTERACT_RANGE,-1.f))){
            deviceDistance=d;hoverKind=3;hoverIndex=i;
        }
    }

    if (hoverKind==0 && !breakerOpen && breaker.active && (!guideMode || tutorialStep>=TUT_BREAKER)) {
        if(grid257.count){
            float best=INTERACT_RANGE*INTERACT_RANGE;
            if(CircuitIsolated() && InteractionCanFocus(ANCHOR_BREAKER,0,breaker.x,breaker.y,INTERACT_RANGE,.35f)){
                hoverKind=2;hoverIndex=CIRCUIT_MASTER;
            }
            for(int n=0;n<grid257.count;n++)if(CircuitPanelReady(n)){
                Relay257 r=grid257.panel[n];float d=Dist2(posX,posY,r.x,r.y);
                if(d<best && InteractionCanFocus(CircuitPanelIsBreaker(n)?ANCHOR_BREAKER:0,0,r.x,r.y,INTERACT_RANGE,.45f)){
                    hoverKind=2;hoverIndex=n;best=d;
                }
            }
        }else if (InteractionCanFocus(ANCHOR_BREAKER,0,breaker.x,breaker.y,INTERACT_RANGE,-1.f)) {
            hoverKind = 2;
            hoverIndex = -1;
        }
    }

    if (hoverKind == 0) {
        float bestD = INTERACT_RANGE * INTERACT_RANGE;
        int bestLocked = -1;      /* 锁箱候选，先记下来垫底 */
        float bestLockedD = 0.0f;
        for (int i = 0; i < containerCount; i++) {
            if (!containers[i].active || containers[i].searched || EnvP1ShelfHandlePreferred(i,posX,posY,dirX,dirY)) continue;
            float d = Dist2(posX, posY, containers[i].x, containers[i].y);
            if (!InteractionCanFocus(ANCHOR_CONTAINER,i,containers[i].x,containers[i].y,INTERACT_RANGE,-1.f)) continue;
            if (containers[i].locked) {
                if (bestLocked < 0 || d < bestLockedD) { bestLocked = i; bestLockedD = d; }
            } else if (d < bestD) {
                bestD = d; hoverKind = 1; hoverIndex = i;
            }
        }
        /* 没有未上锁的箱子、但有锁箱 → 才轮到锁箱 */
        if (hoverKind == 0 && bestLocked >= 0) {
            hoverKind = 1;
            hoverIndex = bestLocked;
        }
    }

    /* ==================================================================
     * 2026-11-06：**家具也可以搜**
     * ------------------------------------------------------------------
     * 用户提议：「把它做成一个箱子，特殊箱子可以搜查两次，
     *           或者那个货架可以搜查三次。」
     *
     * 这也是这次"精灵过多导致掉帧"的补偿：每个家具只画 1 个精灵，
     * 但内容量由可搜查次数承担 ——
     *   货架 3 次 / 木箱堆 2 次 / 控制台 2 次
     *
     * 优先级：**永远排在容器之后**，家具不许抢箱子的 E。
     * ================================================================ */
    /* 2026-11-06：舱门（主题控制器）—— **排在最后**，不抢箱子和家具的 E */
    if (hoverKind == 0) {
        int hi = HatchNearest(posX, posY, INTERACT_RANGE * INTERACT_RANGE);
        if(CanityMapGenUsesAlcoves(g_c256.mapGenVersion)) {
            hi=-1;float best=INTERACT_RANGE*INTERACT_RANGE;
            for(int i=0;i<hatchCount;i++) {
                if(!hatches[i].active || hatches[i].state!=HATCH_SEALED ||
                   !InteractionCanFocus(0,i,hatches[i].x,hatches[i].y,INTERACT_RANGE,-1.f))continue;
                float d=Dist2(posX,posY,hatches[i].x,hatches[i].y);
                if(d<best){hi=i;best=d;}
            }
        }
        if (hi >= 0 && hatches[hi].state == HATCH_SEALED &&
            (!RoomThemeIsCurrent(hi) || RoomDeviceVisible(hatches[hi].x,hatches[hi].y))) {
            hoverKind = 4;
            hoverIndex = hi;
        }
    }

    if (hoverKind == 0) {
        
        
        float bestD = INTERACT_RANGE * INTERACT_RANGE;
        for (int i = 0; i < roomPropCount && i < MAX_ROOM_PROPS; i++) {
            if (!roomProps[i].active || roomProps[i].searchLeft <= 0 || RoomPropIsLandmark(roomProps[i].kind)) continue;
            if(RoomPropIsControl(roomProps[i].kind) &&
               (!hatchCount || hatches[0].state!=HATCH_SEALED ||
                (roomTheme.theme==HATCH_POWER && roomProps[i].searched) ||
                !RoomDeviceVisible(roomProps[i].x,roomProps[i].y)))continue;
            float d = Dist2(posX, posY, roomProps[i].x, roomProps[i].y);
            if (d >= INTERACT_RANGE * INTERACT_RANGE ||
                (CanityMapGenUsesAlcoves(g_c256.mapGenVersion) &&
                 !InteractionCanFocus(0,i,roomProps[i].x,roomProps[i].y,INTERACT_RANGE,-1.f))) continue;
            if (d < bestD) { bestD = d; hoverKind = 3; hoverIndex = i; }
        }
    }


}
