#ifndef CANITY_WEB
#include "coop/coop_session.h"
#endif
#include "environment_256.h"
#include "bench.h"
/* The sector and the pressure cabin are separate coordinate spaces. Link a
   reachable sector cell to a wall plane without carving through adjacent rooms.
   Store the approach point on the walkable side for maps, AI and legacy saves. */
#include "ai_steering.h"
#include "barrier_view.h"
#include "station_geometry_p6.h"
static AirDoor doors[2];
static AirFollowWire followers;
static int distanceToHatch[MAP_HEIGHT][MAP_WIDTH];
static float hatchFieldRefresh;
static const int ax4[4]={-1,0,1,0},ay4[4]={0,-1,0,1};
static void resetPortal(void){
    memset(doors,0,sizeof doors);memset(&followers,0,sizeof followers);
}
static int floorCell(int x,int y){
    return x>0 && y>0 && x<MAP_WIDTH-1 && y<MAP_HEIGHT-1 && !worldMap[y][x] && !PropBlocksAt(x,y);
}
static AirDoor nearestFace(int sx,int sy){
    AirDoor none={0};
    if(!floorCell(sx,sy))return none;
    int queue[MAP_WIDTH*MAP_HEIGHT],head=0,tail=0;
    unsigned char seen[MAP_HEIGHT][MAP_WIDTH]={{0}};
    queue[tail++]=sy*MAP_WIDTH+sx;seen[sy][sx]=1;
    while(head<tail){
        int cell=queue[head++],x=cell%MAP_WIDTH,y=cell/MAP_WIDTH;
        for(int i=0;i<4;i++){
            int nx=x+ax4[i],ny=y+ay4[i];
            if(worldMap[ny][nx] && !VHAperture(nx,ny) && !VerticalStair(x,y)){
                float px=x+.5f+.235f*ax4[i],py=y+.5f+.235f*ay4[i];
                if(!Blocked(px,py))return (AirDoor){x+.5f+.494f*ax4[i],y+.5f+.494f*ay4[i],ax4[i],ay4[i]};
            }
        }
        for(int i=0;i<4;i++){
            int nx=x+ax4[i],ny=y+ay4[i];
            if(floorCell(nx,ny)&&!seen[ny][nx]){
                seen[ny][nx]=1;queue[tail++]=ny*MAP_WIDTH+nx;
            }
        }
    }
    return none;
}
void AirPlanDoors(void){
    memset(doors,0,sizeof doors);if(!air.enabled)return;
    if(extLayout){
        doors[1]=socketsP6[1];
        if(socketsP6[0].nx){doors[0]=socketsP6[0];return;}
    }
    if(AirNative()){
        nativeDoors();
        if(AirHasAnnex())return;
    }
    doors[0]=nearestFace((int)exitX,(int)exitY);
    if(doors[0].nx || doors[0].ny){
        exitX=doors[0].x-.259f*doors[0].nx;exitY=doors[0].y-.259f*doors[0].ny;
    }
    /* First sector has no previous level; on later floors this is the physical
       far side of the shutter the player has just left. */
    if(currentLevel>1 && !AirNative() && !extLayout)doors[1]=nearestFace(1,1);
}
int AirGetDoor(int previous,AirDoor *out){
    if(!air.enabled || previous<0 || previous>1 || !(doors[previous].nx || doors[previous].ny))return 0;
    if(out)*out=doors[previous];
    return 1;
}
/* The door normal points out of the sector. Local +Y is to the
   right of an observer walking into the station. */
float AirPortalSide(AirDoor d,float x,float y){
    return (y-d.y)*d.nx-(x-d.x)*d.ny;
}
float AirPortalDepth(AirDoor d,float x,float y){
    return (d.x-x)*d.nx+(d.y-y)*d.ny;
}
float AirEntryOpening(void){
#ifndef CANITY_WEB
    if(CoopIsActive()){
        const CoopWorldState *w=CoopWorld();
        if(!w->sharedBreakerOpen || w->doorSealed || w->doorTempLockT>0 ||
           (w->roster.mode==COOP_MODE_NORMAL && w->floor==8 && w->finalControl==0))return 0;
        return fminf(1.f,fmaxf(0.f,w->doorOpen));
    }
#endif
    if(extLayout&&air.phase==AIR_ENTRY && westLeaf7>0)return 1.f-westLeaf7;
    if(extLayout&&!air.phase&&AirP6HasOutgoing())return breakerOpen?(CircuitIsolated()?CircuitGateLift():fminf(1.f,air.time/.92f)):0;
    if(AirHasAnnex() && !air.phase)return breakerOpen?(CircuitIsolated()?CircuitGateLift():fminf(1.f,air.time/.92f)):0;
    return air.phase==AIR_ENTRY?1.f:air.phase==AIR_SEAL?fmaxf(0,1-air.time/.85f):0.f;
}
static int inMouth(float x,float y){
    if(!AirGetDoor(0,NULL))return Dist2(x,y,exitX,exitY)<EXIT_ENTER_R2*EXIT_ENTER_R2;
    AirDoor d=doors[0];
    float depth=AirPortalDepth(d,x,y);
    return depth>=-.01f && depth<=.32f && fabsf(AirPortalSide(d,x,y))<.35f &&
           (int)x==(int)d.x && (int)y==(int)d.y;
}
int AirAtThreshold(void){if(extLayout&&AirP6HasOutgoing())return AirEntryOpening()>=1.f && inMouth(posX,posY);return !AirHasAnnex() && CircuitGateLift()>=1.f && inMouth(posX,posY);}
static float transferY(float x,float y){
    if(!AirGetDoor(0,NULL))return 2.5f;
    return 2.5f+fmaxf(-.31f,fminf(.31f,AirPortalSide(doors[0],x,y)));
}
static void calcDoorDistances(void){
    /* Only actors that can really walk here may enter; a neighbouring wall is
       never a shortcut. Existing stun/activation and true sector positions apply. */
    int queue[MAP_WIDTH*MAP_HEIGHT],head=0,tail=0,x=(int)exitX,y=(int)exitY;
    memset(distanceToHatch,-1,sizeof distanceToHatch);
    hatchFieldRefresh=.35f;
    if(!floorCell(x,y)||!AiAnchorCell(exitX,exitY,&x,&y))return;
    RoomBarrierShape barriers[ENV_WORLD_OBJ_MAX+1];
    int barrierCount=RoomBarriersForNavigation(barriers);
    queue[tail++]=y*MAP_WIDTH+x;distanceToHatch[y][x]=0;
    while(head<tail){
        int cell=queue[head++];x=cell%MAP_WIDTH;y=cell/MAP_WIDTH;

        for(int i=0;i<4;i++){int nx=x+ax4[i],ny=y+ay4[i];
            if(floorCell(nx,ny)&&distanceToHatch[ny][nx]<0&&!Blocked(nx+.5f,ny+.5f) &&
               RoomNewNavEdgeOpen(barriers,barrierCount,x,y,nx,ny)){
                distanceToHatch[ny][nx]=distanceToHatch[y][x]+1;queue[tail++]=ny*MAP_WIDTH+nx;
            }
        }
    }
}
/* All followers live on the west side of the sector swap. Never consult
   a new sector's actors for old cabin damage, drawing or serialization. */
int AirCombatActive(void){
    return !AirNative() && air.enabled && air.level==currentLevel && air.phase>=AIR_ENTRY && air.phase<=(extLayout?AIR_PRESSURE:AIR_READY);
}
static void clearPursuit(void){
    memset(&followers,0,sizeof followers);memset(specials6,0,sizeof specials6);
    hatchFieldRefresh=0;
}
int AirP6ThreatSlots(void){return extLayout?AIR_THREAT_SLOTS+AIR_P6_SPECIAL_COUNT:AIR_THREAT_SLOTS;}
int AirFollowerAt(int i,float *x,float *y){
#ifndef CANITY_WEB
    if(CoopIsActive() && (unsigned)i<MON_HUNTER_MAX){
        if(!(CoopWorld()->hunterCabinMask & (1u<<i)) || !monHunters[i].active)return 0;
        if(x)*x=monHunters[i].x;
        if(y)*y=monHunters[i].y;
        return 1;
    }
#endif
    if(extLayout && i>=AIR_THREAT_SLOTS && i<AirP6ThreatSlots()){
        AirP6ActorWire *a=&specials6[i-AIR_THREAT_SLOTS];if(!AirCombatActive()||!a->entered)return 0;
        if(x)*x=a->x;
        if(y)*y=a->y;
        return 1;
    }
    if(!AirCombatActive() || (unsigned)i>=AIR_THREAT_SLOTS || !followers.actors[i].entered)return 0;
    if(x)*x=followers.actors[i].x;
    if(y)*y=followers.actors[i].y;
    return 1;
}
float AirStunRemaining(int i){
    return AirFollowerAt(i,NULL,NULL)?i<AIR_THREAT_SLOTS?followers.stun[i]:specials6[i-AIR_THREAT_SLOTS].stun:0.f;
}
int AirFollowerStunned(int i){
    return AirStunRemaining(i)>0;
}
static float followerSpeed(int i){
    Monster *m=i<3?&monHunters[i]:&lightBeasts[i-3];
    return fminf(3.8f,fmaxf(1.1f,m->speed));
}
int AirFollowSave(AirFollowWire *out){
    if(!out || !AirCombatActive())return 0;
    for(int i=0;i<AIR_THREAT_SLOTS;i++)if(followers.actors[i].entered){
        *out=followers;out->floor=currentLevel;out->seed=roomSeedUsed;return 1;
    }
    return 0;
}

/* Continuous usable band between the north terminals and the south
   counter. Include the front lip of each unit, plus a body radius. */
static float cabinNorth(float x){return AirP6CabinNorth(x);}
static float cabinSouth(float x){return AirP6CabinSouth(x);}
static float cabinY(float x,float y){
    return fmaxf(cabinNorth(x),fminf(y,cabinSouth(x)));
}
static int cabinClear(float x,float y,float tx,float ty){
    /* Intersect the segment with the front edge of each solid footprint.
       The open central lane is convex and bypasses the edge cases. */
    if(fminf(y,ty)>=ST_N_STOP && fmaxf(y,ty)<=ST_S_STOP)return 1;
    for(int k=0;k<2;k++){
        float lo=k?ST_S_MIN:ST_N_MIN,hi=k?ST_S_MAX:ST_N_MAX;
        if(fmaxf(x,tx)<lo || fminf(x,tx)>hi)continue;
        float a=y,b=ty;
        if(fabsf(tx-x)>.00001f){
            float left=fmaxf(lo,fminf(x,tx)),right=fminf(hi,fmaxf(x,tx));
            a=y+(left-x)/(tx-x)*(ty-y);b=y+(right-x)/(tx-x)*(ty-y);
        }
        if(k?fmaxf(a,b)>ST_S_STOP+.0001f:fminf(a,b)<ST_N_STOP-.0001f)return 0;
    }
    return 1;
}
static void moveFollower(AirFollower *v,float dx,float dy){
    float x=fminf(5.76f,fmaxf(1.19f,v->x+dx)),y=cabinY(x,v->y+dy);
    if(cabinClear(v->x,v->y,x,y)){v->x=x;v->y=y;}
    else v->y=cabinY(v->x,v->y+dy);
}
void AirFollowLoad(const AirFollowWire *in){
    if(!AirCombatActive()){clearPursuit();return;}
    if(!in || in->floor!=currentLevel || in->seed!=roomSeedUsed)return;
    AirFollowWire loaded=*in;
    for(int i=0;i<AIR_THREAT_SLOTS;i++){
        AirFollower *v=&loaded.actors[i];
        if((unsigned)v->entered>1 || !isfinite(v->x) || !isfinite(v->y) || !isfinite(v->hit) ||
           (v->entered && (v->x<.75f || v->x>5.9f || v->y<1.2f || v->y>3.4f || v->hit<0 || v->hit>3)))return;
        if(!isfinite(loaded.stun[i]) || loaded.stun[i]<0 || loaded.stun[i]>6 ||
           !isfinite(loaded.speed[i]) || loaded.speed[i]<0 || loaded.speed[i]>3.8f)return;
        if(!v->entered)continue;
        v->x=fminf(5.76f,fmaxf(1.19f,v->x));v->y=cabinY(v->x,v->y);
        if(loaded.speed[i]<1.1f)loaded.speed[i]=followerSpeed(i);
    }
    followers=loaded;
}
static void interruptFollower(int i,float seconds){
    followers.stun[i]=fmaxf(followers.stun[i],seconds);
    followers.actors[i].hit=fmaxf(followers.actors[i].hit,.35f);
}
static void pressurePulse(void){
    for(int i=0;i<AIR_THREAT_SLOTS;i++)if(AirFollowerAt(i,NULL,NULL)){
        interruptFollower(i,6.f);
        wrenchCd=fminf(wrenchCd,3.f);
    }
    if(extLayout)for(int i=0;i<AIR_P6_SPECIAL_COUNT;i++)if(specials6[i].entered)specials6[i].stun=6.f;
}
int AirWrenchContact(float reach,float arc,float push,float stun){
    int hits=0;
    for(int i=0;i<AIR_THREAT_SLOTS;i++){
        if(!AirFollowerAt(i,NULL,NULL))continue;
        AirFollower *v=&followers.actors[i];
        float dx=v->x-air.x,dy=v->y-air.y,d=hypotf(dx,dy);
        if(d>reach || !cabinClear(air.x,air.y,v->x,v->y))continue;
        if(d>.01f){dx/=d;dy/=d;}else{dx=dirX;dy=dirY;}
        if(dx*dirX+dy*dirY<arc)continue;
        moveFollower(v,dx*push,dy*push);
        interruptFollower(i,stun);
        hits++;
    }
    if(extLayout)for(int i=0;i<AIR_P6_SPECIAL_COUNT;i++){
        AirP6ActorWire *a=&specials6[i];if(!a->entered)continue;
        float dx=a->x-air.x,dy=a->y-air.y,d=hypotf(dx,dy);
        if(d>reach||!cabinClear(air.x,air.y,a->x,a->y))continue;
        if(d>.01f){dx/=d;dy/=d;}else{dx=dirX;dy=dirY;}
        if(dx*dirX+dy*dirY<arc)continue;
        AirFollower v={1,a->x,a->y,a->hit};moveFollower(&v,dx*push,dy*push);
        a->x=v.x;a->y=v.y;a->stun=fmaxf(stun,a->stun);a->hit=fmaxf(.35f,a->hit);hits++;
    }
    return hits;
}
void AirTickAdmitted(float dt){
    if(!AirCombatActive())return;
    if((air.phase==AIR_ENTRY || air.phase==AIR_SEAL) && (hatchFieldRefresh-=dt)<=0)calcDoorDistances();
    for(int i=0;i<AIR_THREAT_SLOTS;i++){
        AirFollower *v=&followers.actors[i];Monster *m=i<3?&monHunters[i]:&lightBeasts[i-3];
        if(!v->entered && (hiding7 || doorGrace7>0))continue;
        if(!v->entered && (!m->active || (air.phase!=AIR_ENTRY && air.phase!=AIR_SEAL)))continue;
        if(v->entered && followers.stun[i]>0){
            followers.stun[i]=fmaxf(0,followers.stun[i]-dt);
            continue;
        }
        float speed=v->entered?followers.speed[i]:followerSpeed(i),travel=dt*speed;
        if(!v->entered && m->stun>0){m->stun=fmaxf(0,m->stun-dt);continue;}
        if(!v->entered){
            int x=(int)m->x,y=(int)m->y;
            if(x<1 || y<1 || x>=MAP_WIDTH-1 || y>=MAP_HEIGHT-1)continue;
            /* The actor may occupy the legal sliver on its side of a thin
               closed shutter. Its cell's centre is not the actor's position. */
            if(!AiAnchorCell(m->x,m->y,&x,&y))continue;
            int d=distanceToHatch[y][x];
            if(d<0 || (d>3 && m->state!=1))continue;
            /* A closing leaf and its collision share the same travel. */
            if(AirEntryOpening()*1.25f < (i<3?.92f:1.02f))continue;
            float tx=exitX,ty=exitY;
            if(d>0){
                int k=0;
                while(k<4){
                    float nx=x+ax4[k]+.5f,ny=y+ay4[k]+.5f;
                    if(distanceToHatch[y+ay4[k]][x+ax4[k]]==d-1 && AiLaneClear(m->x,m->y,nx,ny))break;
                    k++;
                }
                /* First seek the legal centre on this side if not yet
                   aligned to the next free edge. Never steer through leaf. */
                tx=x+.5f+(k<4?ax4[k]:0);ty=y+.5f+(k<4?ay4[k]:0);
            }
            if(d==0 && inMouth(m->x,m->y) && AiLaneClear(m->x,m->y,tx,ty)){
                /* Commit to the inner side immediately. The old sector copy is
                   retained as a save anchor only, never drawn or simulated twice. */
                *v=(AirFollower){1,1.19f,transferY(m->x,m->y),.45f};
                followers.speed[i]=speed;
                PlaySfx(SFX_STEP,.43f);
            }else{
                if(d==0 && !AiLaneClear(m->x,m->y,tx,ty)){
                    tx=x+.5f;ty=y+.5f;
                }
                m->facing=atan2f(ty-m->y,tx-m->x);
                m->walkPhase+=travel*3.1f;
                AIMoveToward(&m->x,&m->y,tx,ty,speed,fminf(dt,hypotf(tx-m->x,ty-m->y)/speed));
                continue;
            }
        }
        float tx=air.x,ty=air.y;
        if(AirLocker7()){tx=2.6f+1.12f*sinf(air.time*.84f+i);ty=2.65f+.31f*cosf(air.time+i);}
        if(extLayout){travel*=AirP6EffectSpeed(i,v->x,v->y);AirP6EffectTarget(i,v->x,v->y,&tx,&ty);}
        if(retiring7()){
            if(backOutside7(i,v->x,v->y,dt))continue;
            tx=AirEntryOpening()>.92f?1.19f:1.65f;ty=2.5f;
        }
        if(!cabinClear(v->x,v->y,tx,ty)){
            /* Move out of the furniture recess, then follow the clear aisle
               until directly opposite the player's recess. */
            ty=fminf(3.20f,fmaxf(1.51f,ty));
            if(v->y<ST_N_STOP || v->y>ST_S_STOP)tx=v->x;
        }
        float dx=tx-v->x,dy=ty-v->y,dist=hypotf(dx,dy);
        float stop=(tx==air.x && ty==air.y)?.55f:0;
        float f=fminf(travel,dist-stop)/fmaxf(.001f,dist);
        if(stop>0 && dist<.001f){dx=dirX;dy=dirY;f=stop;}
        moveFollower(v,dx*f,dy*f);
        v->hit=fmaxf(0,v->hit-dt);
        if(contact7(i,v->x,v->y,dt,&v->hit)){
            float loss=(i<3?12.f:10.f);
            sanity=fmaxf(0,sanity-Plan20PawnInterruptHit(RelicContactLoss(ProtocolContactLoss(loss*RunDamageTakenMul()*BenchFearDamageMul(),loss),currentLevel)));
            floorTookDamage=tookDamage=1;AddHitFlash(.72f);PlaySfx(SFX_IMPACT,.64f);v->hit=2.2f;
        }
    }
}
