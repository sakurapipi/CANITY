#include "common.h"
#include "monster_rules.h"
#include "entity.h"
#include "world_api.h"
#include "loop_api.h"
#include "economy.h"
#include "threat.h"
#include "threat_tier.h"
#include "config_256.h"
int MonsterMinimumFloor(int kind){
    static const int minimum[SPAWN_KIND_COUNT]={1,1,2,1,2,1,2};
    return kind>=0 && kind<SPAWN_KIND_COUNT?minimum[kind]:INT_MAX;
}
float MonsterMovementCap(void){return fminf(THREAT_SPEED_HARD_CAP,MOVE_SPEED*.97f);}
int MonsterFloorChance(int kind,int level) {
    if(!MonsterEligible(kind,level))return 0;
    if(kind==SPAWN_COLLECTOR){int chance=14+level*7;return chance>90?90:chance;}
    if(kind==SPAWN_SCAVENGER)return 100; /* Trigger/time policy decides when. */
    if(kind==SPAWN_SPIDER){int chance=55+(level-2)*6+GoldTier()*2+(int)ThreatEffective();return chance>85?85:chance;}
    if(kind==SPAWN_MIMIC){
        if(CanityRules256Active()){
            int basePct=Config256FloorQuota(level)->mimicBasePct;
            if(basePct<=0)return 0;
            int chance=basePct+GoldTier()*2+(int)ThreatEffective();
            return chance>88?88:chance;
        }
        return (int)fminf(88,48+5*(level-2)+GoldTier()*2+ThreatEffective());
    }
    if(kind==SPAWN_LIGHT && CanityRules256Active()){
        int base = level >= 6 ? 70 : 60;
        int chance = base + GoldTier() * 2 + (int)ThreatEffective();
        return chance > 95 ? 95 : chance;
    }
    static const int initial[SPAWN_KIND_COUNT]={100,65,32,65,25,100,100};
    int chance=initial[kind]+GoldTier()*2+(int)ThreatEffective();return chance>100?100:chance;
}
float HunterSpawnDelay(int level) {
    if(level<1)level=1;
    if(CanityRules256Active() && !isEndlessRun)return Config256SecondHunterDelay(level);
    return fmaxf(isEndlessRun?16.0f:24.0f,60.0f-(level-1)*2.0f-GoldTier()*1.3f-ThreatEffective()*.8f);
}
float HunterMoveSpeed(int index,int level,float modifier,float threat) {
    if(level<1)level=1;
    if(!isfinite(modifier) || modifier<.1f)modifier=1;
    if(!isfinite(threat) || threat<0)threat=0;
    float base=1.30f+fminf(.35f,(level-1)*.035f)+fminf(.12f,threat*.006f);
    float cap=MonsterMovementCap()/(index==2?1:1.26f);
    /* Committed floor tier only. No additional multiplier during training. */
    static const float pace[4]={.96f,1.f,1.02f,1.04f};
    float speed=base*modifier*(index==2?1.26f:1.0f)*(trainingMode?1.f:pace[CurrentRunThreatTier()]);
    /* Final caps remain below base walking speed, including HUNTED. */
    return fminf(cap,speed);
}
int MonsterChaseActive(void) {
    for(int i=0;i<MON_HUNTER_MAX;i++)if(monHunters[i].active && monHunters[i].state==1)return 1;
    for(int i=0;i<LIGHTBEAST_MAX;i++)if(lightBeasts[i].active && lightBeasts[i].state==1)return 1;
    return 0;
}

int MonsterEligible(int kind,int level){
    if(kind<0 || kind>=SPAWN_KIND_COUNT || level<MonsterMinimumFloor(kind))return 0;
    if(kind==SPAWN_HUNTER || kind==SPAWN_COLLECTOR || kind==SPAWN_SCAVENGER || kind==SPAWN_MIMIC)return 1;
    if(kind==SPAWN_LIGHT && CanityRules256Active()){
        /* 7.3: zero/low carried gold keeps F3 minimum; gold tier >=1 allows F2 earliest. */
        if (GoldTier() <= 0) return level >= 3;
        return level >= 2;
    }
    if(level==1 && kind!=SPAWN_LIGHT)return 0;
    float strength=GoldTier()+ThreatEffective()*.65f+fmaxf(0,level-1)*.85f;
    static const float threshold[SPAWN_KIND_COUNT]={0,1.4f,3,4,2.5f,6,7};
    return strength>=threshold[kind];
}

float MonsterThreatScale(int kind) {
    static const float gain[SPAWN_KIND_COUNT]={.27f,.20f,.30f,.15f,.12f,.20f,-.30f};
    if(kind<0 || kind>=SPAWN_KIND_COUNT)return 1;
    return 1+gain[kind]*fmaxf(0,fminf(1,ThreatEffective()/THREAT_MAX));
}
