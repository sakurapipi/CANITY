/* Real observed encounters, independent of spawn bookkeeping and UI.
 * Nothing here drives AI perception or awards money. */
#include "common.h"
#include "system_256.h"
#include "dossier_wire.h"
#include "config_256.h"
#include "bestiary.h"
#include "entity.h"
#include "state.h"
#include "world_api.h"
#include "protocol.h"
#include "loop_api.h"
#include "monster_evolution.h"
#include "predatory_256.h"
#include "environment_256.h"
#include "item_effects.h"
#include "threat_tier.h"
#include "spider.h"
#include "mimic.h"
#include "warden.h"

typedef struct { int active,engaged,caught,countered; float quiet; } DossierEpisode;
static SysMonsterDossier profile[DOSSIER_TYPES];
static DossierEpisode live[EVO_ACTORS];
static int lastSession[DOSSIER_TYPES]={-1,-1,-1,-1,-1,-1,-1};

static int DossierType(int evoId) {
    if (evoId<0 || evoId>=EVO_ACTORS) return -1;
    if (evoId<EVO_LIGHT) return BST_ID_HUNTER;
    if (evoId<EVO_SPIDER) return BST_ID_LIGHT;
    if (evoId==EVO_SPIDER) return BST_ID_SPIDER;
    if (evoId==EVO_COLLECTOR) return BST_ID_COLLECTOR;
    if (evoId<EVO_SCAV) return BST_ID_MIMIC;
    return evoId==EVO_SCAV ? BST_ID_SCAVENGER : BST_ID_WARDEN;
}
static void Increment(int *n) { if (*n<INT_MAX) ++*n; }
static int Official(void) {
    return CanityRules256Active() && !trainingMode && currentState==STATE_PLAYING &&
           !(protocolRun.story && (protocolProfile.endings&PROTOCOL_STORY_COMPLETE));
}
void Sys256DossierResetLive(void) {
    memset(live,0,sizeof live);
    for (int i=0;i<DOSSIER_TYPES;i++) lastSession[i]=-1;
}
void Sys256DossierResetAll(void) {
    memset(profile,0,sizeof profile); Sys256DossierResetLive();
}
void Sys256DossierTrainingEncounter(int id) {
    if ((unsigned)id<DOSSIER_TYPES) Increment(&profile[id].trainingOnlyCount);
}
void Sys256DossierBeginChase(int id,int tier,int session) {
    if ((unsigned)id>=DOSSIER_TYPES) return;
    if (trainingMode) { Sys256TrainingRecordEncounter(id); return; }
    if (tier>=0 && tier<4) profile[id].seenTierMask|=1u<<tier;
    if (session>=0 && lastSession[id]==session) return;
    lastSession[id]=session;
    Increment(&profile[id].effectiveEncounters);
}
void Sys256DossierRecordEscape(int id) {
    if (!trainingMode && (unsigned)id<DOSSIER_TYPES) Increment(&profile[id].escapes);
}
void Sys256DossierRecordCounter(int id,int method) {
    if (!trainingMode && (unsigned)id<DOSSIER_TYPES && (unsigned)method<30)
        profile[id].counterMask|=1u<<method;
}
const SysMonsterDossier *Sys256DossierGet(int id) { return (unsigned)id<DOSSIER_TYPES ? &profile[id] : NULL; }
int Sys256DossierTierSeen(int id,int tier) {
    return (unsigned)id<DOSSIER_TYPES && (unsigned)tier<4 && !!(profile[id].seenTierMask&(1u<<tier));
}
int Sys256DossierRecorded(int id) {
    return (unsigned)id<DOSSIER_TYPES && profile[id].seenTierMask!=0;
}
int Sys256DossierStage(int id) {
    if ((unsigned)id>=DOSSIER_TYPES) return 0;
    const SysMonsterDossier *d=&profile[id];
    if (d->effectiveEncounters>=5) return 4;
    if (d->effectiveEncounters>=3) return 3;
    if (d->escapes>=1) return 2;
    return d->seenTierMask || d->effectiveEncounters ? 1 : 0;
}
/* Same active actor/episode remains one encounter even when perception
   flickers, the chase changes state or the player resumes a saved floor. */
static void Observe(int slot,int engaged) {
    int id=DossierType(slot);
    if (id<0 || !Official()) return;
    DossierEpisode *e=&live[slot];
    if (!e->active) {
        *e=(DossierEpisode){1,0,0,0,0};
        Increment(&profile[id].effectiveEncounters);
    }
    int tier=CurrentRunThreatTier();
    if ((unsigned)tier<4) profile[id].seenTierMask|=1u<<tier;
    BestiaryMarkSeen(id);BestiaryNoteFloor(id,currentLevel); /* real legacy achievement bookkeeping */
    e->engaged|=engaged;
    e->quiet=0;
}
void Sys256DossierEncounterActor(int slot) { Observe(slot,0); }
void Sys256DossierCounterActor(int slot,int method) {
    if (!Official() || DossierType(slot)<0) return;
    Observe(slot,0);
    live[slot].countered=1;
    Sys256DossierRecordCounter(DossierType(slot),method);
}
void Sys256DossierCounterType(int id,int method) {
    /* A leftover spider web, e.g., proves a counter without claiming another
       body encounter or inventing an unobserved tier. */
    if (Official()) Sys256DossierRecordCounter(id,method);
}
void Sys256DossierCaughtActor(int slot) {
    if (!Official() || DossierType(slot)<0) return;
    Observe(slot,1);
    live[slot].caught=1;
}
void Sys256DossierEscapeActor(int slot) {
    int id=DossierType(slot);
    if (id<0 || !Official()) return;
    DossierEpisode *e=&live[slot];
    if (e->active && e->engaged && !e->caught) {
        Sys256DossierRecordEscape(id);
        if(!e->countered)Sys256DossierRecordCounter(id,BST_COUNTER_NATURAL);
    }
    memset(e,0,sizeof *e);
}
static int ActorPosition(int slot,float *x,float *y,int *pursuing) {
    PredActionPhase ph=Pred256GetAction(slot);
    *pursuing=ph==PRED_ACT_CHASE || ph==PRED_ACT_WINDUP ||
        ph==PRED_ACT_ATTACK || ph==PRED_ACT_TIER4_SPECIAL;
    if (slot<EVO_SPIDER) {
        Monster *m=slot<EVO_LIGHT ? &monHunters[slot] : &lightBeasts[slot-EVO_LIGHT];
        if(!m->active) return 0;
        *x=m->x;*y=m->y;
        /* Pursuit of a lure alone is not pursuit of the player. */
        *pursuing=(m->state==1 || *pursuing) && Dist2(m->tx,m->ty,posX,posY)<4.0f;
        return 1;
    }
    switch(slot) {
    case EVO_SPIDER: *x=SpiderX();*y=SpiderY();
        *pursuing|=SpiderState()==SPIDER_AIM || SpiderState()==SPIDER_FIRE;
        return SpiderActive();
    case EVO_COLLECTOR: *x=CollectorX();*y=CollectorY();return CollectorActive();
    case EVO_SCAV: *x=ScavengerX();*y=ScavengerY();return ScavengerActive();
    case EVO_WARDEN: *x=WardenX();*y=WardenY();*pursuing|=WardenChasing();return WardenActive();
    default: {
        Mimic *m=&mimics[slot-EVO_MIMIC];
        *x=m->x;*y=m->y;*pursuing=m->state==MIM_ANGRY;
        return m->state==MIM_SEEN || m->state==MIM_ANGRY;
    }}
}
void Sys256DossierObserveLive(float dt) {
    if (!Official() || !isfinite(dt) || dt<=0) return;
    for(int slot=0;slot<EVO_ACTORS;slot++) {
        float x=0,y=0;int pursuit=0;
        DossierEpisode *e=&live[slot];
        if(!ActorPosition(slot,&x,&y,&pursuit)) {
            if(e->active) memset(e,0,sizeof *e); /* Explicit dispel/evade hooks own real disappearances. */
            continue;
        }
        float d2=Dist2(x,y,posX,posY);
        /* Use actual clear line, facing, light and proximity; no spawn count,
           no remote ground truth in darkness and no monster AI side effects. */
        int closeEnough=d2<=2.25f, clear=0;
        if(d2<=81.0f && hiddenIn<0)
            clear=HasLOS(posX,posY,x,y) && !SegmentInSmoke(posX,posY,x,y) &&
                  !Env256SightBlockedBySteamOrCurtain(posX,posY,x,y);
        float dot=(x-posX)*dirX+(y-posY)*dirY;
        int seen=clear && (closeEnough || (flashlightOn && dot>0 && dot*dot>=d2*.38f));
        int engaged=pursuit && (seen || (closeEnough && hiddenIn<0 && HasLOS(posX,posY,x,y)));
        if(seen || engaged) {
            Observe(slot,engaged);
            if(pursuit && MonsterInGlue(x,y))Sys256DossierCounterActor(slot,BST_COUNTER_GLUE);
        } else if(e->active) {
            /* Search and continued pursuit are not a new encounter. Require
               sustained separation even after an apparent disengagement. */
            PredActionPhase ph=Pred256GetAction(slot);
            int searching=ph==PRED_ACT_SEARCH && Pred256ActionRemaining(slot)>0;
            if(pursuit || searching || (d2<16.0f && hiddenIn<0)) e->quiet=0;
            else if((e->quiet+=dt)>=6.0f) Sys256DossierEscapeActor(slot);
        }
    }
}
void Sys256DossierExport(unsigned char out[DOSSIER_WIRE_BYTES],int captureRun) {
    memset(out,0,DOSSIER_WIRE_BYTES);
    for(int i=0;i<DOSSIER_TYPES;i++) {
        const SysMonsterDossier *d=&profile[i];unsigned char *p=out+i*16;
        DossierWireWrite(p,d->seenTierMask);DossierWireWrite(p+4,(unsigned)d->effectiveEncounters);
        DossierWireWrite(p+8,(unsigned)d->escapes);DossierWireWrite(p+12,d->counterMask);
    }
    if(captureRun && currentLevel>0) {
        unsigned active=0,engaged=0,caught=0,countered=0;
        for(int i=0;i<EVO_ACTORS;i++) if(live[i].active) {
            active|=1u<<i;if(live[i].engaged)engaged|=1u<<i;if(live[i].caught)caught|=1u<<i;
            if(live[i].countered)countered|=1u<<i;
        }
        unsigned char *p=out+DOSSIER_PROFILE_WORDS*4;
        DossierWireWrite(p,g_c256.runUidLo);DossierWireWrite(p+4,g_c256.runUidHi);
        DossierWireWrite(p+8,(unsigned)currentLevel);DossierWireWrite(p+12,active);
        DossierWireWrite(p+16,engaged);DossierWireWrite(p+20,caught);DossierWireWrite(p+24,countered);
    }
}
void Sys256DossierApplyKnown(void) {
    for(int i=0;i<DOSSIER_TYPES;i++)if(profile[i].seenTierMask)bestiarySeen|=1u<<i;
}
void Sys256DossierImportProfile(const unsigned char *bytes) {
    Sys256DossierResetAll();
    if(!DossierWireValid(bytes,DOSSIER_WIRE_BYTES)) return;
    for(int i=0;i<DOSSIER_TYPES;i++) {
        SysMonsterDossier *d=&profile[i];const unsigned char *p=bytes+i*16;
        d->seenTierMask=DossierWireRead(p);d->effectiveEncounters=(int)DossierWireRead(p+4);
        d->escapes=(int)DossierWireRead(p+8);d->counterMask=DossierWireRead(p+12);
    }
    Sys256DossierApplyKnown();
}
void Sys256DossierImportLive(const unsigned char *bytes) {
    Sys256DossierResetLive();
    if(!DossierWireValid(bytes,DOSSIER_WIRE_BYTES)) return;
    const unsigned char *p=bytes+DOSSIER_PROFILE_WORDS*4;
    if(DossierWireRead(p)!=g_c256.runUidLo || DossierWireRead(p+4)!=g_c256.runUidHi ||
       DossierWireRead(p+8)!=(unsigned)currentLevel) return;
    unsigned active=DossierWireRead(p+12),engaged=DossierWireRead(p+16),caught=DossierWireRead(p+20),countered=DossierWireRead(p+24);
    for(int i=0;i<EVO_ACTORS;i++) if(active&(1u<<i))
        live[i]=(DossierEpisode){1,!!(engaged&(1u<<i)),!!(caught&(1u<<i)),!!(countered&(1u<<i)),0};
}
