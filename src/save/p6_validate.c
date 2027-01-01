/* Pure, bounded P6 wire admission shared by local and cloud storage.
 * Do not depend on live actors, renderer state, key dispatch or current run. */
#include "common.h"
#include "save.h"
#include "airlock_p6.h"
#include "station_combat_p6.h"
#include "airlock_effects_p6.h"
#include "station_geometry_p6.h"
#include "combat_p6_wire.h"
#include "visual_p6_wire.h"
#include "achievement_p6_wire.h"
static float BitsFloat(uint32_t u){float f;memcpy(&f,&u,sizeof f);return f;}
static int DustPointValid(float x,float y){return isfinite(x)&&isfinite(y)&&x>=0&&x<MAP_WIDTH&&y>=0&&y<MAP_HEIGHT;}
static int wireDoor6(int x,int y){return (x==-1&&y==-1)||(x>0&&x<MAP_WIDTH-1&&y>0&&y<MAP_HEIGHT-1);}

int AirP6Validate(const AirStationWireP6 *i){
    if(!i||i->version!=1||i->layout!=1||!i->floor||i->floor>(uint32_t)INT_MAX||i->region>AIR_P6_EAST||
       i->restUsed>1||i->skipPending>1||!wireDoor6(i->westX,i->westY)||!wireDoor6(i->eastX,i->eastY)||
       !isfinite(i->u)||!isfinite(i->v))return 0;
    for(int k=0;k<AIR_P6_SPECIAL_COUNT;k++){
        const AirP6ActorWire *a=&i->special[k];
        if(a->entered>1||!isfinite(a->x)||!isfinite(a->y)||!isfinite(a->hit)||!isfinite(a->stun)||!isfinite(a->speed))return 0;
        if(!a->entered){if(a->x||a->y||a->hit||a->stun||a->speed)return 0;continue;}
        if(i->region!=AIR_P6_EAST||a->x<1.19f||a->x>5.76f||a->y<1.2f||a->y>3.4f||
           a->hit<0||a->hit>3||a->stun<0||a->stun>6||a->speed<1||a->speed>3.8f)return 0;
    }
    if(i->region==AIR_P6_MAZE)return i->u==0&&i->v==0;
    return (i->region==AIR_P6_EAST?i->eastX:i->westX)>0 && i->u>=.72f&&i->u<7.f&&i->v>=1.2f&&i->v<=3.4f;
}

/* Match the immutable vertical atlas partition and stair topology using
 * decoded story count, never the current live world's generation. */
static int wireStair(unsigned count,int x,int y){
    if(count==3)return (x>=16&&x<=19&&(y==4||y==13)) || (y>=16&&y<=19&&(x==22||x==32));
    if(count==2)return (x==21&&y>=12&&y<=15) ||
        (y==20&&x>=12&&x<=14) || (x==14&&y>=21&&y<=22);
    return 0;
}
static int wireGround(unsigned count,int x,int y){
    if(count<1||count>3||x<1||y<1||x>=MAP_WIDTH-1||y>=MAP_HEIGHT-1)return 0;
    if((count==2&&x+y>=36)||(count==3&&x>=18))return 0;
    return !wireStair(count,x,y);
}
int P6StationRequired(const SaveBlob *s){
    return s&&s->hasRun&&s->v50.spatial.generation>=4&&!s->dailyMode&&
        !s->campaignMode&&!s->protocolRunSave.story;
}
int AirP6CompatibleSave(const AirStationWireP6 *i,const SaveBlob *s){
    if(!P6StationRequired(s)||!AirP6Validate(i)||!s->v49.enabled||i->floor!=(unsigned)s->level)return 0;
    const unsigned stories=s->v50.spatial.stories;
    /* Every nonfinal sector owns exactly the expected pair of sockets.
       A well-formed absent door is still corrupt when it strands the run. */
    if((i->westX>=0)!=(s->level>1) ||
       (i->eastX>=0)!=(s->isEndlessRunSaved||s->level<WIN_LEVEL))return 0;
    int phase=s->v49.phase;
    if(phase<AIR_OUT || phase>AIR_TRANSFER ||
       i->region!=(unsigned)(phase==AIR_OUT?AIR_P6_MAZE:(phase>=AIR_DRAFT&&phase<=AIR_LEAVE)?AIR_P6_WEST:AIR_P6_EAST))return 0;
    if(i->skipPending && phase!=AIR_TRANSFER)return 0;
    if(phase==AIR_READY||phase==AIR_TRANSFER)
        for(int k=0;k<AIR_P6_SPECIAL_COUNT;k++)if(i->special[k].entered)return 0;
    for(int k=0;k<2;k++){
        int x=k?i->westX:i->eastX,y=k?i->westY:i->eastY,nx=k?-1:1;
        if(x<0)continue;
        if(!wireGround(stories,x,y)||!wireGround(stories,x-nx,y)||wireStair(stories,x+nx,y)||
           s->worldMap[y][x]||s->worldMap[y][x-nx]||!s->worldMap[y][x+nx]||
           (k&&(!wireGround(stories,x-2*nx,y)||s->worldMap[y][x-2*nx])))return 0;
    }
    if(!isfinite(s->posX)||!isfinite(s->posY)||s->posX<1||s->posX>=MAP_WIDTH-1||s->posY<1||s->posY>=MAP_HEIGHT-1||
       s->worldMap[(int)s->posY][(int)s->posX])return 0;
    if(phase){
        int east=i->region==AIR_P6_EAST,ax=east?i->eastX:i->westX,ay=east?i->eastY:i->westY;
        if(!wireGround(stories,(int)s->posX,(int)s->posY)||(int)s->posX!=ax||(int)s->posY!=ay||
           fabsf(i->u-s->v49.x)>.002f||fabsf(i->v-s->v49.y)>.002f)return 0;
    }
    return 1;
}

/* Cabin state belongs to the east exterior region, not the avatar's
 * current region. A shot can cross the entrance before the player does.
 * Sealing retains local combat until pressure starts, after which the
 * canonical station runtime retires it; west is arrival-only. */
int P6StationLocalCompatible(const AirStationWireP6 *in,const SaveBlob *saved,
                             uint32_t floor,uint32_t seed,uint32_t region){
    if(!AirP6CompatibleSave(in,saved)||region!=AIR_P6_EAST||in->eastX<0||
       floor!=(uint32_t)saved->level||seed!=(uint32_t)saved->roomSeed)return 0;
    return saved->v49.phase==AIR_OUT||saved->v49.phase==AIR_ENTRY||saved->v49.phase==AIR_SEAL;
}
static int bounded6(float f,float lo,float hi){return isfinite(f)&&f>=lo&&f<=hi;}
/* New station records are only marker4 sectors: match VHSlot modulo8. */
static int stationHeart6(uint32_t floor){return floor&&((floor-1u)%8u)==6u;}
static int flightItem6(uint32_t item){
    switch(item){case 0:case 1:case 2:case 3:case 4:case 5:case 6:case 7:case 8:case 9:case 11:case 13:return 1;default:return 0;}
}
int AirP6FlightValidate(const AirP6FlightWire *wire){
    if(!wire||wire->version!=AIR_P6_FLIGHT_WIRE_VERSION||!wire->floor||wire->floor>(uint32_t)INT_MAX||wire->region!=AIR_P6_EAST)return 0;
    int used=0;
    for(int k=0;k<AIR_P6_FLIGHT_COUNT;k++){
        const AirP6FlightRecord *r=&wire->flight[k];
        if(r->active>1)return 0;
        if(!r->active){
            if(r->item||r->hitMask||r->x||r->y||r->z||r->vx||r->vy||r->vz||r->life||r->age||r->charge)return 0;
            continue;
        }
        used++;
        if(!flightItem6(r->item)||(r->item==6u&&stationHeart6(wire->floor))||r->hitMask>=(1u<<10)||!AirP6FlightPointValid(r->x,r->y)||
           !bounded6(r->z,0.f,1.45f)||!bounded6(r->vx,-30.f,30.f)||!bounded6(r->vy,-30.f,30.f)||
           !bounded6(r->vz,-30.f,30.f)||!bounded6(r->life,0.f,2.f)||!bounded6(r->age,0.f,2.f)||
           r->life<=0.f||!bounded6(r->charge,.1f,1.f))return 0;
    }
    return used>0;
}

static int effectItem6(uint32_t item){
    switch(item){case 1:case 3:case 4:case 5:case 6:case 8:case 9:case 10:case 12:case 14:case 15:case 16:return 1;default:return 0;}
}
int AirP6EffectValidate(const AirP6EffectWire *wire){
    if(!wire||wire->version!=AIR_P6_EFFECT_WIRE_VERSION||!wire->floor||wire->floor>(uint32_t)INT_MAX||wire->region!=AIR_P6_EAST)return 0;
    int used=0;
    for(int k=0;k<AIR_P6_EFFECT_LIMIT;k++){
        const AirP6EffectRecord *r=&wire->zones[k];
        if(!r->itemCode){if(r->flags||r->x||r->y||r->ttl||r->radius||r->aux)return 0;continue;}
        if(!effectItem6(r->itemCode)||!AirP6EffectPointValid(r->x,r->y)||
           !bounded6(r->ttl,0.f,60.f)||r->ttl<=0.f||!bounded6(r->radius,0.f,16.f)||!bounded6(r->aux,0.f,60.f))return 0;
        if(r->itemCode==16){
            if(!r->flags||r->flags>(uint32_t)INT_MAX||r->ttl!=1.f||r->radius!=.5f||r->aux)return 0;
        }else if(r->itemCode==6){if((r->flags>>1)>2u)return 0;} /* folded/armed decoy and remaining HP */
        else if(r->flags)return 0;
        used++;
    }
    const AirP6RoleRecord *role=&wire->role;
    int roleSlow=0;
    if(role->role>2u)return 0;
    for(int k=0;k<AIR_P6_EFFECT_ACTORS;k++){
        if(!bounded6(role->slow[k],0.f,10.f)||!bounded6(role->lost[k],0.f,10.f)||!bounded6(wire->contact[k],0.f,4.f))return 0;
        roleSlow|=role->slow[k]>0.f;
        if(!role->role&&(role->slow[k]||role->lost[k]))return 0;
    }
    if(!role->role){
        if(role->seen||role->redirected||role->flags||role->x||role->y||role->dx||role->dy||role->ttl||role->tail||role->travel||role->beat)return 0;
    }else{
        if(role->seen>=(1u<<AIR_P6_EFFECT_ACTORS)||role->redirected>=(1u<<AIR_P6_EFFECT_ACTORS)||role->flags>=32u||
           !AirP6EffectPointValid(role->x,role->y)||!bounded6(role->dx,-1.001f,1.001f)||!bounded6(role->dy,-1.001f,1.001f)||
           !bounded6(role->dx*role->dx+role->dy*role->dy,.98f,1.02f)||!bounded6(role->ttl,0.f,30.f)||
           !bounded6(role->tail,0.f,2.f)||!bounded6(role->travel,0.f,8.f)||!bounded6(role->beat,0.f,2.f))return 0;
        if((role->role==1u&&role->ttl<=0.f&&!roleSlow)||(role->role==2u&&role->ttl<=0.f&&role->tail<=0.f))return 0;
        used++;
    }
    if(wire->phasePlaced>1u)return 0;
    if(wire->phasePlaced){
        if(stationHeart6(wire->floor)||!AirP6EffectPointValid(wire->phaseX,wire->phaseY)||!bounded6(wire->phaseCast,0.f,.8f))return 0;
        used++;
    }else if(wire->phaseX||wire->phaseY||wire->phaseCast)return 0;
    return used>0;
}

int CombatP6Validate(const CombatP6Wire *w){
    if(!w||w->version!=1||w->floor<1||w->floor>1000000)return 0;
    float seconds=BitsFloat(w->scavSeconds);
    if(!isfinite(seconds)||seconds<0||seconds>40)return 0;
    for(int i=0;i<COMBAT_DUST_LIMIT;i++){
        CombatDustWire d=w->dust[i];float ttl=BitsFloat(d.ttl);
        if(!d.ttl){if(d.x||d.y)return 0;continue;}
        if(!isfinite(ttl)||ttl<=0||ttl>60||!DustPointValid(BitsFloat(d.x),BitsFloat(d.y)))return 0;
        for(int j=0;j<i;j++)if(w->dust[j].ttl && d.x==w->dust[j].x && d.y==w->dust[j].y)return 0;
    }
    return 1;
}

int VisualP6Validate(const VisualP6Wire *in){
    if(!in || in->level<0 || in->reserved)return 0;
    for(int d=0;d<3;d++){
        if(in->count[d]>18)return 0;
        for(int i=0;i<in->count[d];i++){
            const uint8_t *c=in->xy[d][i];
            if(c[0]>=MAP_WIDTH || c[1]>=MAP_HEIGHT)return 0;
            for(int j=0;j<i;j++)
                if(!memcmp(c,in->xy[d][j],2))return 0;
        }
    }
    return 1;
}

int AchievementP6Validate(const AchievementP6Wire *in){
    if(!in||in->schema!=1||in->cleanCandidate>1||in->witnessArmed>1||in->finished>1)return 0;
    if(in->witnessArmed)return in->witnessFloor>=1;
    return in->witnessFloor==0&&in->witnessSeed==0;
}
