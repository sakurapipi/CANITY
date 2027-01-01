/* Keep independent extension schemas; never grow the historical SaveBlob. */
#include "airlock_p6.h"
#include "station_combat_p6.h"
#include "airlock_effects_p6.h"
#include "visual_p6_wire.h"
#include "combat_p6_wire.h"
#include "achievement_p6_wire.h"
static int P6CaptureRun(int keepPendingRun){
    if(keepPendingRun && g_save.hasRun && !runInProgress)return 1;
    if(!g_save.hasRun || !runInProgress || protocolRun.story){
        return P6Put(SC_P6_STATION,NULL,0) && P6Put(SC_P6_VISUAL,NULL,0) && P6Put(SC_P6_COMBAT,NULL,0) && P6Put(SC_P6_ACHIEVEMENT,NULL,0) && P6Put(SC_P6_FLIGHTS,NULL,0) && P6Put(SC_P6_STATION_EFFECTS,NULL,0);
    }
    AirStationWireP6 airwire={0};VisualP6Wire visual={0};
    int hasAir=AirP6Capture(&airwire);
    AirP6FlightWire flight={0};int hasFlight=AirP6FlightCapture(&flight);
    AirP6EffectWire effect={0};int hasEffect=AirP6EffectCapture(&effect);
    if(hasEffect && (!hasAir || !AirP6EffectValidate(&effect) || !P6StationLocalCompatible(&airwire,&g_save,effect.floor,effect.seed,effect.region) ||
                     (effect.role.role&&effect.role.role!=(uint32_t)g_save.protocolRunSave.role)))return 0;
    if(hasFlight && (!hasAir || !AirP6FlightValidate(&flight) || !P6StationLocalCompatible(&airwire,&g_save,flight.floor,(uint32_t)flight.roomSeed,flight.region)))return 0;
    if(P6StationRequired(&g_save)&&!hasAir)return 0;
    VisualP6Capture(&visual);
    CombatP6Wire combat={0};AchievementP6Wire achieve={0};
    CombatP6Capture(&combat);AchievementP6Capture(&achieve);
    int hasCombat=combat.scavSeconds!=0;
    for(int i=0;i<COMBAT_DUST_LIMIT;i++)hasCombat|=combat.dust[i].ttl!=0;
    int hasAchievement=achieve.cleanCandidate||achieve.witnessArmed||achieve.finished;
    if((hasCombat&&!CombatP6Validate(&combat)) || !AchievementP6Validate(&achieve))return 0;
    if(hasAir && !AirP6CompatibleSave(&airwire,&g_save))return 0;
    if(!VisualP6Validate(&visual))return 0;
    int hasVisual=visual.count[0]||visual.count[1]||visual.count[2];
    return P6Put(SC_P6_STATION,hasAir?&airwire:NULL,sizeof airwire) &&
           P6Put(SC_P6_VISUAL,hasVisual?&visual:NULL,sizeof visual) &&
           P6Put(SC_P6_COMBAT,hasCombat?&combat:NULL,sizeof combat) &&
           P6Put(SC_P6_ACHIEVEMENT,hasAchievement?&achieve:NULL,sizeof achieve) &&
           P6Put(SC_P6_FLIGHTS,hasFlight?&flight:NULL,sizeof flight) &&
           P6Put(SC_P6_STATION_EFFECTS,hasEffect?&effect:NULL,sizeof effect);
}
static int P6RestoreStation(int fromCheckpoint){
    const SaveCarryChunk *c=fromCheckpoint?NULL:P6Chunk(SC_P6_STATION);
    if(!c)return !P6StationRequired(&g_save)&&AirP6Restore(NULL);
    AirStationWireP6 wire;
    if(c->schema!=1 || c->size!=sizeof wire)return 0;
    memcpy(&wire,c->data,sizeof wire);
    return AirP6CompatibleSave(&wire,&g_save) && AirP6Restore(&wire);
}
static void P6RestoreRun(int fromCheckpoint){
    const SaveCarryChunk *c=fromCheckpoint?NULL:P6Chunk(SC_P6_VISUAL);
    VisualP6Wire wire;
    if(c && c->schema==1 && c->size==sizeof wire){memcpy(&wire,c->data,sizeof wire);VisualP6Restore(&wire);}
    else VisualP6Restore(NULL);
    c=fromCheckpoint?NULL:P6Chunk(SC_P6_COMBAT);CombatP6Wire combat;
    if(c && c->schema==1 && c->size==sizeof combat){memcpy(&combat,c->data,sizeof combat);CombatP6Restore(&combat);}
    else CombatP6Restore(NULL);
    c=fromCheckpoint?NULL:P6Chunk(SC_P6_ACHIEVEMENT);AchievementP6Wire achieve;
    if(c && c->schema==1 && c->size==sizeof achieve){memcpy(&achieve,c->data,sizeof achieve);AchievementP6Restore(&achieve);}
    else AchievementP6Restore(NULL);
}

/* Late apply after sectors/actor/portal state and generic projectile chunks:
 * no coordinate conversion is allowed to index the atlas for local flights. */
static int P6RestoreStationLocal(int fromCheckpoint){
    const SaveCarryChunk *c=fromCheckpoint?NULL:P6Chunk(SC_P6_FLIGHTS);
    AirP6FlightWire flight;
    if(c){
        if(c->schema!=1 || c->size!=sizeof flight)return 0;
        memcpy(&flight,c->data,sizeof flight);
        if(!AirP6FlightValidate(&flight)||!AirP6FlightRestore(&flight))return 0;
    }else if(!AirP6FlightRestore(NULL))return 0;
    c=fromCheckpoint?NULL:P6Chunk(SC_P6_STATION_EFFECTS);
    AirP6EffectWire effect;
    if(c){
        if(c->schema!=1 || c->size!=sizeof effect)return 0;
        memcpy(&effect,c->data,sizeof effect);
        if(!AirP6EffectValidate(&effect)||!AirP6EffectRestore(&effect))return 0;
    }else if(!AirP6EffectRestore(NULL))return 0;
    return 1;
}
