/* src/domain/detect_alert.c —— 被发现预警（第 4 轮）
 *
 * 只读 AI 状态：state 从 0 变成非 0 = 这一帧它把你从"不知道"切到"追"。
 */
#include "common.h"
#include "detect_alert.h"
#include "audio.h"
#include "entity.h"
#include "loop_api.h"
#include "player_api.h"
#include "world_api.h"
#include "present_api.h"
#include "lang.h"

static int   s_prevState[MON_HUNTER_MAX];
static int   s_prevLight[LIGHTBEAST_MAX];
static int   s_prevParasite;
static int   s_init = 0;
static float s_age = 1.0e9f;

/* Per-family rest plus one global gap: three hunters arriving on the same
   frame must not sum into a blast. Presentation only, never emit world noise. */
static float laughRest[2],laughGap;
static void NearbyWarnings(float dt){
    float best[2]={36.f,36.f};const Monster *who[2]={0};
    if(!(dt>0)||!isfinite(dt))return;
    laughGap=fmaxf(0,laughGap-dt);
    for(int c=0;c<2;c++)laughRest[c]=fmaxf(0,laughRest[c]-dt);
    if(monsterMuted || hiddenIn>=0 || playerInSafe || laughGap>0)return;
    for(int c=0;c<2;c++){
        if(laughRest[c]>0)continue;
        int n=c?LIGHTBEAST_MAX:MON_HUNTER_MAX;
        for(int i=0;i<n;i++){
            const Monster *m=c?&lightBeasts[i]:&monHunters[i];
            if(!m->active || m->stun>0)continue;
            float d=Dist2(m->x,m->y,posX,posY);
            if(d<best[c]){best[c]=d;who[c]=m;}
        }
    }
    int c=best[1]<best[0]?1:0;
    if(!who[c])return;
    AudioPlayWorld(c?SFX_LIGHT_LAUGH:SFX_HUNTER_VOICE,who[c]->x,who[c]->y,NEARBY_LAUGH_GAIN,16.f,4);
    laughRest[c]=c?6.8f:7.4f;laughGap=1.30f;
}
void DetectAlertReset(void) {
    int i;
    for (i = 0; i < MON_HUNTER_MAX; i++) s_prevState[i] = 0;
    for (i = 0; i < LIGHTBEAST_MAX; i++) s_prevLight[i] = 0;
    s_prevParasite = 0;
    laughGap=.45f;laughRest[0]=laughRest[1]=0;
    s_init = 0;
    s_age = 1.0e9f;
}

float DetectAlertAge(void) { return s_age; }

/* 一个实体：上一帧没在追、这一帧在追 → 它刚发现你 */
static int TrackingPlayer(const Monster *actor) {
    return actor->active && actor->state==1 && hiddenIn<0 &&
        Dist2(actor->tx,actor->ty,posX,posY)<1 && HasLOS(actor->x,actor->y,posX,posY);
}
static int checkOne(int prev, int now, int active, float x, float y,int generic) {
    if (!active) return 0;
    if (prev == 0 && now != 0) {
        if(generic)AudioPlayWorld(SFX_SCREAM, x, y, 0.45f, 16.0f, 2);
        return 1;
    }
    return 0;
}

int DetectAlertTick(float dt) {
    int i, found = 0;

    if (!s_init) {
        DetectAlertReset();
        for (i = 0; i < MON_HUNTER_MAX; i++) s_prevState[i] = TrackingPlayer(&monHunters[i]);
        for (i = 0; i < LIGHTBEAST_MAX; i++) s_prevLight[i] = TrackingPlayer(&lightBeasts[i]);
        s_prevParasite = parasite.state;
        s_init = 1;
        return 0;
    }

    NearbyWarnings(dt);
    for (i = 0; i < MON_HUNTER_MAX; i++) {
        const Monster *actor=&monHunters[i];
        int tracking=TrackingPlayer(actor);
        found+=checkOne(s_prevState[i],tracking,actor->active,actor->x,actor->y,0);
        s_prevState[i]=tracking;
    }
    for (i = 0; i < LIGHTBEAST_MAX; i++) {
        const Monster *actor=&lightBeasts[i];
        int tracking=TrackingPlayer(actor);
        found+=checkOne(s_prevLight[i],tracking,actor->active,actor->x,actor->y,0);
        s_prevLight[i]=tracking;
    }
    found += checkOne(s_prevParasite, parasite.state, parasite.active,
                      parasite.x, parasite.y,1);
    s_prevParasite = parasite.state;

    if (found > 0) {
        s_age = 0.0f;
        /* 玩家反馈「不知道被谁盯上」——这里给一句能立刻照做的提示 */
        /* Encounter narration removed; preserve detection age for mechanics. */
    } else if (s_age < 1.0e8f) {
        s_age += dt;
    }
    return found;
}
