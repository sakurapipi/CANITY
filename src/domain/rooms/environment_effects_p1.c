#include "relics.h"
/* Only the simulation owns contact transitions. Rendering wet tracks or adjusting
   device/master volume cannot create AI clues. No new looped audio resources. */
#include "field_p4.h"
#include "environment_facility_p1.h"
#include "environment_effects_p1.h"
#include "environment_256.h"
#include "world_api.h"
#include "vertical258.h"
#include "state.h"
#include "entity.h"
#include "spider.h"
#include "warden.h"
#include "mimic.h"
#include "audio.h"
#include "sound_event.h"
#include "tactical_tools.h"
#include "item_effects.h"

/* Facilities are independently owned; contacts ask the same active field used
   by the facility state machine instead of approximating it with a circle. */
int EnvP1FanArea(float x,float y,float radius);
int EnvP1JetAt(const EnvWorldObject *o,float x,float y);

typedef struct {unsigned mask; int live;float x,y,wet,stride,linger;} Contact;
typedef struct {float x,y,life;} Track;
enum {PLAYER=0,HUNTERS=1,LIGHTS=HUNTERS+MON_HUNTER_MAX,OTHERS=LIGHTS+LIGHTBEAST_MAX,
      MIMICS=OTHERS+4,ACTORS=MIMICS+MIM_MAX,TRACKS=24};
static Contact actors[ACTORS];
static Track tracks[TRACKS];
static struct{float dx,dy,life;} ripple[ENV_WORLD_OBJ_MAX];
int EnvP5PuddleRipple(int i,float *dx,float *dy,float *alpha){
    const EnvWorldObject *o=Env256WorldObjectAt(i);
    if(!o||!o->active||o->kind!=ENV_OBJ_PUDDLE||ripple[i].life<=0||
       !VerticalContact(posX,posY,o->x,o->y)||!HasLOS(posX,posY,o->x,o->y))return 0;
    if(dx)*dx=ripple[i].dx;
    if(dy)*dy=ripple[i].dy;
    if(alpha)*alpha=ripple[i].life/1.5f;
    return 1;
}
static unsigned trailCursor;
static float smokeTravel[MAX_SMOKE];
void EnvP1EffectsReset(void){
    memset(ripple,0,sizeof ripple);memset(actors,0,sizeof actors);memset(tracks,0,sizeof tracks);
    memset(smokeTravel,0,sizeof smokeTravel);trailCursor=0;
}
static int clear(float x,float y,float tx,float ty){
    return VerticalContact(x,y,tx,ty)&&HasLOS(x,y,tx,ty);
}
static int contactNear(float x,float y,const EnvWorldObject *o,float r){
    return o&&o->active&&Dist2(x,y,o->x,o->y)<=r*r&&clear(x,y,o->x,o->y);
}
int EnvP1StoneContact(float x,float y,float z){
    if(!EnvP1FloorActive() || z<0.f || z>2.4f)return -1;
    int id=-1;float best=.48f*.48f;
    for(int i=0;i<Env256WorldObjectCount();++i){
        const EnvWorldObject*o=Env256WorldObjectAt(i);
        if(!o||!o->active||(o->kind!=ENV_OBJ_IRON_CHAIN&&o->kind!=ENV_OBJ_METAL_PIPE&&
            o->kind!=ENV_OBJ_MECH_CLOCK&&o->kind!=ENV_OBJ_SERVICE_CAB))continue;
        float d=Dist2(x,y,o->x,o->y);
        if(d<=best&&clear(x,y,o->x,o->y)){id=i;best=d;}
    }
    return id;
}
int EnvP1HitFixture(int id,float x,float y){
    EnvWorldObject *o=EnvP1WorldObjectMutable(id);
    if(!EnvP1FloorActive()||!contactNear(x,y,o,.48f))return 0;
    if(o->kind==ENV_OBJ_MECH_CLOCK){
        if(!o->state && o->cooldown<=0){o->state=1;o->timer=4;o->cooldown=10;FieldP4Stone(id);}
        AudioPlayWorld(SFX_CRANK,x,y,.35f,6,1);return 1;
    }
    if(o->kind!=ENV_OBJ_METAL_PIPE&&o->kind!=ENV_OBJ_IRON_CHAIN&&o->kind!=ENV_OBJ_SERVICE_CAB)return 0;
    if(o->kind==ENV_OBJ_IRON_CHAIN&&(o->p1.flags&P5_EPOCH)&&o->cooldown>0)return 0;
    FieldP4Stone(id);
    if(o->kind==ENV_OBJ_IRON_CHAIN&&(o->p1.flags&P5_EPOCH)){
        o->state=0;o->timer=0;o->p1.hold=0;o->cooldown=12;o->sway=1;
        EnvP1FixtureSound(SK_IMPACT,o->x,o->y,15,-1);
        AudioPlayWorld(SFX_METAL_SCRAPE,o->x,o->y,.65f,15,2);return 1;
    }
    int cab=o->kind==ENV_OBJ_SERVICE_CAB;
    float r=EnvP1FixtureSound(cab?SK_IMPACT:SK_PIPE,x,y,cab?15:18,-1);
    o->sway=1.f;
    AudioPlayWorld(cab?SFX_POWER:SFX_METAL_SCRAPE,x,y,.78f*r/(cab?15.f:18.f),r,3);
    return 1;
}
float EnvP1FanNoise(float x,float y,float prior){
    return EnvP1FloorActive()&&EnvP1FanArea(x,y,5)?fmaxf(.25f,prior*.55f):prior;
}
float EnvP1MoveScale(int family,float x,float y){
    if(!EnvP1FloorActive())return 1;
    float scale=family<0&&actors[PLAYER].linger>0?.75f:1.f;
    for(int i=0;i<Env256WorldObjectCount();++i){
        const EnvWorldObject*o=Env256WorldObjectAt(i);
        if(!o||!o->active)continue;
        if(o->kind==ENV_OBJ_LEAK_PIPE && o->state==1&&EnvP1JetAt(o,x,y))
            scale=fminf(scale,family<0?.75f:.55f);
        if(o->kind==ENV_OBJ_BIO_MEMBRANE && !o->state && o->p1.auxTime<=0 && contactNear(x,y,o,.72f))
            scale=fminf(scale,family<0?.75f:.85f);
    }
    return scale;
}
static void actor(int id,int live,float x,float y,float dt){
    Contact *a=actors+id;
    if(!live){memset(a,0,sizeof *a);return;}
    unsigned next=0;float moved=a->live?sqrtf(Dist2(x,y,a->x,a->y)):0;
    a->linger=fmaxf(0,a->linger-dt);a->wet=fmaxf(0,a->wet-dt);
    int hunter=id>=HUNTERS&&id<LIGHTS?id-HUNTERS:-1;
    for(int i=0;i<Env256WorldObjectCount();i++){
        EnvWorldObject*o=EnvP1WorldObjectMutable(i);
        if(!o||o->kind<ENV_OBJ_IRON_CHAIN||o->kind>ENV_OBJ_BIO_MEMBRANE||!contactNear(x,y,o,.72f))continue;
        unsigned bit=1u<<(unsigned)i;next|=bit;
        if(o->kind==ENV_OBJ_PUDDLE)a->wet=6.f;
        if((a->mask&bit)||!a->live||!moved)continue;
        int sfx;float r;
        switch(o->kind){
        case ENV_OBJ_IRON_CHAIN:
            if(o->p1.flags&P5_EPOCH){
                if(o->cooldown>0 || (id==PLAYER&&o->p1.hold>0))continue;
                if(o->state==1){
                    o->timer=0;o->state=0;o->p1.hold=0;o->cooldown=12;FieldP5ChainContact(i);
                }
            }
            sfx=SFX_METAL_SCRAPE;r=id==PLAYER&&!sprinting?5:10;break;
        case ENV_OBJ_BROKEN_GLASS:if(o->state)continue;sfx=SFX_GLASS_CRACK;
            r=id==PLAYER?(sprinting?12:(moved/dt<1.1f?3:6)):6;break;
        case ENV_OBJ_PUDDLE:
            if((o->p1.flags&P5_EPOCH)&&id!=PLAYER&&moved<2.f){
                ripple[i].life=1.5f;ripple[i].dx=(x-a->x)/moved;ripple[i].dy=(y-a->y)/moved;
            }
            sfx=SFX_DRIP;r=7;break;
        case ENV_OBJ_BIO_MEMBRANE:
            if(o->state||o->p1.auxTime>0)continue;
            if(id==PLAYER)a->linger=1.2f;
            sfx=SFX_WRIGGLE;r=8;break;
        default:continue;
        }
        if(id==PLAYER){FieldP4Contact(i);
            if(o->kind==ENV_OBJ_PUDDLE||o->kind==ENV_OBJ_BROKEN_GLASS)r*=RelicStepScale(1);
        }
        o->sway=1;
        float actual=EnvP1FixtureSound(SK_IMPACT,x,y,r,hunter);
        AudioPlayWorld(sfx,x,y,.68f*actual/r,actual,2);
    }
    if(a->wet>0 && moved>0 && moved<2.f){
        a->stride+=moved;
        if(a->stride>.62f){
            a->stride=0;Track *p=&tracks[trailCursor++%TRACKS];
            *p=(Track){x,y,6.f};
        }
    }
    a->live=1;a->mask=next;a->x=x;a->y=y;
}
void EnvP1EffectsTick(float dt){
    if(!EnvP1FloorActive() || !(dt>0)||!isfinite(dt))return;
    for(int i=0;i<ENV_WORLD_OBJ_MAX;i++)ripple[i].life=fmaxf(0,ripple[i].life-dt);
    for(int i=0;i<TRACKS;i++)tracks[i].life=fmaxf(0,tracks[i].life-dt);
    for(int i=0;i<Env256WorldObjectCount();i++){
        EnvWorldObject*o=EnvP1WorldObjectMutable(i);
        if(!o||!o->active||o->kind!=ENV_OBJ_BIO_MEMBRANE)continue;
        if(o->state){o->p1.auxTime=0;continue;}
        o->p1.auxTime=fmaxf(0,o->p1.auxTime-dt);
        for(int f=0;f<MAX_THROWN;f++)if(thrown[f].active && !thrown[f].type && thrown[f].life>0 &&
            contactNear(thrown[f].x,thrown[f].y,o,4.6f)){
            o->p1.auxTime=3.f;
            if(contactNear(posX,posY,o,.72f))actors[PLAYER].linger=0;
            break;
        }
    }
    actor(PLAYER,hiddenIn<0,posX,posY,dt);
    for(int i=0;i<MON_HUNTER_MAX;i++)actor(HUNTERS+i,monHunters[i].active,monHunters[i].x,monHunters[i].y,dt);
    for(int i=0;i<LIGHTBEAST_MAX;i++)actor(LIGHTS+i,lightBeasts[i].active,lightBeasts[i].x,lightBeasts[i].y,dt);
    actor(OTHERS,SpiderActive(),SpiderX(),SpiderY(),dt);
    actor(OTHERS+1,CollectorActive(),CollectorX(),CollectorY(),dt);
    actor(OTHERS+2,ScavengerActive(),ScavengerX(),ScavengerY(),dt);
    actor(OTHERS+3,WardenActive(),WardenX(),WardenY(),dt);
    for(int i=0;i<MIM_MAX;i++)actor(MIMICS+i,mimics[i].state==MIM_ANGRY,mimics[i].x,mimics[i].y,dt);
}
int EnvP1WetPrint(int i,float*x,float*y,float*alpha){
    if((unsigned)i>=TRACKS||tracks[i].life<=0)return 0;
    if(x)*x=tracks[i].x;
    if(y)*y=tracks[i].y;
    if(alpha)*alpha=tracks[i].life/6.f;
    return 1;
}
int EnvP1RelayAt(float x,float y){
    if(!EnvP1FloorActive())return -1;
    for(int i=0;i<Env256WorldObjectCount();i++){
        const EnvWorldObject *o=Env256WorldObjectAt(i);
        if(o&&o->kind==ENV_OBJ_BROADCAST&&!o->state&&contactNear(x,y,o,.8f))return i;
    }
    return -1;
}
float EnvP1SmokeTravel(int i){return (unsigned)i<MAX_SMOKE?smokeTravel[i]:0;}
void EnvP1RestoreSmokeTravel(int i,float consumed){
    if((unsigned)i<MAX_SMOKE && isfinite(consumed) && consumed>=0 && consumed<=2.f)smokeTravel[i]=consumed;
}
void EnvP1SmokeBorn(int i){if((unsigned)i<MAX_SMOKE)smokeTravel[i]=0;}
void EnvP1SmokeStep(int i,float dt){
    if(!EnvP1FloorActive() || !(dt>0))return;
    SmokeCloud*c=smokes+i;
    if(EnvP1FanArea(c->x,c->y,6)){
        /* Shed the opaque core first, then disperse the same density that
           perception and renderers sample. Stopping the fan stops extra loss. */
        c->life=fmaxf(0,fminf(c->life,SmokeCloudDensity(c)*SMOKE256_FADE)-dt*2.f);
    }
    float room=2.f-smokeTravel[i];
    if(room<=.001f)return;
    for(int j=0;j<Env256WorldObjectCount();j++){
        const EnvWorldObject*o=Env256WorldObjectAt(j);
        if(!o||o->kind!=ENV_OBJ_LEAK_PIPE||o->state!=1||!EnvP1JetAt(o,c->x,c->y))continue;
        float norm=hypotf(o->dirX,o->dirY);
        if(norm<.001f)return;
        float left=fminf(room,1.6f*dt);
        while(left>.0001f){
            float d=fminf(left,.12f),nx=c->x+d*o->dirX/norm,ny=c->y+d*o->dirY/norm;
            if(Blocked(nx,ny)||!clear(c->x,c->y,nx,ny)||!EnvP1JetAt(o,nx,ny))break;
            c->x=nx;c->y=ny;smokeTravel[i]=fminf(2.f,smokeTravel[i]+d);left-=d;
        }
        break;
    }
}

#ifdef _WIN32
#include "network/net_room_image.h"
/* Mutable room-owned simulation state; do not include OS handles or profiles. */
void RoomFields_environment_effects_p1(RoomImageVisitor visit,void *ctx) {
#define FIELD(v) visit(ctx,&(v),sizeof(v))
    FIELD(actors); FIELD(ripple); FIELD(smokeTravel); FIELD(tracks);
    FIELD(trailCursor);
#undef FIELD
}
#endif
