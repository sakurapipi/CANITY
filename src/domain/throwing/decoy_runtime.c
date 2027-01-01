#include "decoy_runtime.h"
#include "world_api.h"
#include "state.h"
#include "present_api.h"
#include "item_effects.h"
#include "lang.h"
#include "audio.h"
#include "tactical_tools.h"
#include "config_256.h"
#include "tactical_256.h"
#include "sound_event.h"
#include "events.h"
#include "entity.h"
#include "spider.h"
#include "warden.h"
#include "mimic.h"

#include "environment_effects_p1.h"
#include "environment_256.h"
int EnvP1BroadcastStart(int index);
static unsigned binding[MAX_DECOY];
static float relayMute[MAX_DECOY];
Decoy decoysArr[MAX_DECOY];

void DecoyResetFloor(void) { memset(decoysArr,0,sizeof decoysArr);memset(binding,0,sizeof binding);memset(relayMute,0,sizeof relayMute); }

void PlaceDecoy(float x, float y) {
    int slot = -1;
    for (int i = 0; i < MAX_DECOY; i++) {
        if (!decoysArr[i].active) { slot = i; break; }
    }
    if (slot < 0) {
        /* 顶掉最老的那个 */
        float oldest = 1e9f;
        for (int i = 0; i < MAX_DECOY; i++)
            if (decoysArr[i].life < oldest) { oldest = decoysArr[i].life; slot = i; }
    }
    if (slot < 0) return;
    const EnvWorldObject *terminal=Env256WorldObjectAt(EnvP1RelayAt(x,y));
    binding[slot]=terminal?terminal->p1.stableId:0;relayMute[slot]=0;
    decoysArr[slot].x = x;
    decoysArr[slot].y = y;
    decoysArr[slot].life = CanityRules256Active() ? 14.0f : DECOY_LIFE;
    decoysArr[slot].shoutT = DECOY_SHOUT_EVERY;
    decoysArr[slot].hp = DECOY_HP;
    if (CanityRules256Active()) decoysArr[slot].hp = 2; /* 8.1: endures 2 hits */
    decoysArr[slot].active = 1;
    decoysArr[slot].armed = 0;
}

float ArmDecoy(void) {
    /* 激活最近的一个未激活玩偶 */
    int best = -1; float bd = 1e9f;
    for (int i = 0; i < MAX_DECOY; i++) {
        if (!decoysArr[i].active || decoysArr[i].armed) continue;
        float d = Dist2(decoysArr[i].x, decoysArr[i].y, posX, posY);
        if (d < bd) { bd = d; best = i; }
    }
    if (best >= 0) {
        int ix=EnvP1RelayAt(decoysArr[best].x,decoysArr[best].y);
        const EnvWorldObject *terminal=Env256WorldObjectAt(ix);
        if(binding[best] && terminal && binding[best]==terminal->p1.stableId &&
           EnvP1BroadcastStart(ix))relayMute[best]=9.f;
        binding[best]=0;
        decoysArr[best].armed = 1;
        decoysArr[best].shoutT = 0.0f;   /* 激活立刻叫第一声 */
        return decoysArr[best].life;
    }
    return 0;
}

void ShatterDecoy(int slot) {
    if ((unsigned)slot>=MAX_DECOY || !decoysArr[slot].active) return;
    Decoy *decoy = &decoysArr[slot];
    decoy->active = decoy->armed = 0;
    decoy->hp = 0;
    AudioPlayWorld(SFX_GLASS, decoy->x, decoy->y, .84f, 17, 3);
    UiShowActionError(Tr("DECOY DESTROYED","玩偶已被击毁"));
    uiDirty = 1;
}

int DecoyHitNear(float x,float y) {
    int best=-1;float nearest=.49f;
    for (int i=0;i<MAX_DECOY;i++) {
        const Decoy *d=&decoysArr[i];
        if (!d->active || Dist2(x,y,d->x,d->y)>nearest || !HasLOS(x,y,d->x,d->y)) continue;
        best=i;nearest=Dist2(x,y,d->x,d->y);
    }
    if(best<0)return 0;
    if (CanityRules256Active() && decoysArr[best].hp > 1) {
        decoysArr[best].hp--;
        AudioPlayWorld(SFX_IMPACT, decoysArr[best].x, decoysArr[best].y, 0.55f, 12.0f, 2);
        return 1;
    }
    ShatterDecoy(best);
    return 1;
}

void DecoyTick(float dt) {
    if(!(dt>0)||!isfinite(dt))return;
    if (SpiderActive()) DecoyHitNear(SpiderX(), SpiderY());
    if (CollectorActive()) DecoyHitNear(CollectorX(), CollectorY());
    if (ScavengerActive()) DecoyHitNear(ScavengerX(), ScavengerY());
    if (WardenActive()) DecoyHitNear(WardenX(), WardenY());
    for (int i = 0; i < MIM_MAX; i++)
        if (mimics[i].state == MIM_ANGRY) DecoyHitNear(mimics[i].x, mimics[i].y);

    /* v3.3：诱饵心跳 —— 每 DECOY_SHOUT_EVERY 秒叫一次，把怪引过去 */
    for (int i = 0; i < MAX_DECOY; i++) {
        if (!decoysArr[i].active) continue;
        decoysArr[i].life -= dt;
        if (decoysArr[i].life <= 0.0f) { decoysArr[i].active = 0; continue; }
        if (!decoysArr[i].armed) continue;
        if(relayMute[i]>0){relayMute[i]=fmaxf(0,relayMute[i]-dt);continue;}
        decoysArr[i].shoutT -= dt;
        if (decoysArr[i].shoutT <= 0.0f) {
            decoysArr[i].shoutT = DECOY_SHOUT_EVERY;
            const EventDef *event=EventDefinition(levelEvent);
            float hearing=event?event->hearing:1;
            float baseR = CanityRules256Active() ? 14.0f : DECOY_SHOUT_R;
            float radius=baseR*hearing;
            int stage = CanityRules256Active() ? Tact256DecoyStage(14.0f - decoysArr[i].life) : 0;
            float stageMul = (stage == 2) ? 1.15f : (stage == 1 ? 0.85f : 1.0f);
            float strength=95.f*stageMul*hearing*TacticalNoiseMul(decoysArr[i].x,decoysArr[i].y);
            if (strength > 0) {
                SoundEvent ev={.kind=SK_VOICE,.x=decoysArr[i].x,.y=decoysArr[i].y,
                    .strength=strength,.decay=5,.ttl=DECOY_SHOUT_EVERY+.35f,
                    .maxRadius=radius,.sourceEntityId=-1};
                SoundEmit(&ev);

            }
            AudioPlayWorld(stage == 0 || stage == 2 ? SFX_STEP : SFX_DECOY,
                           decoysArr[i].x,decoysArr[i].y,.70f,baseR,3);
        }
    }
}
