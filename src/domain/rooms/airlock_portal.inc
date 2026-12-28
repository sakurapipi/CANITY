/* The sector and the pressure cabin are separate coordinate spaces. Link a
   reachable sector cell to a wall plane without carving through adjacent rooms.
   Store the approach point on the walkable side for maps, AI and legacy saves. */
#include "ai_steering.h"
#include "barrier_view.h"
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
    doors[0]=nearestFace((int)exitX,(int)exitY);
    if(doors[0].nx || doors[0].ny){
        exitX=doors[0].x-.259f*doors[0].nx;exitY=doors[0].y-.259f*doors[0].ny;
    }
    /* First sector has no previous level; on later floors this is the physical
       far side of the shutter the player has just left. */
    if(currentLevel>1)doors[1]=nearestFace(1,1);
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
    return air.phase==AIR_ENTRY?1.f:air.phase==AIR_SEAL?fmaxf(0,1-air.time/.85f):0.f;
}
static int inMouth(float x,float y){
    if(!AirGetDoor(0,NULL))return Dist2(x,y,exitX,exitY)<EXIT_ENTER_R2*EXIT_ENTER_R2;
    AirDoor d=doors[0];
    float depth=AirPortalDepth(d,x,y);
    return depth>=-.01f && depth<=.32f && fabsf(AirPortalSide(d,x,y))<.35f &&
           (int)x==(int)d.x && (int)y==(int)d.y;
}
int AirAtThreshold(void){return inMouth(posX,posY);}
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
int AirFollowerAt(int i,float *x,float *y){
    if(i<0 || i>=AIR_THREAT_SLOTS || !followers.actors[i].entered || !air.phase)return 0;
    if(x)*x=followers.actors[i].x;
    if(y)*y=followers.actors[i].y;
    return 1;
}
int AirFollowSave(AirFollowWire *out){
    if(!air.enabled || !air.phase)return 0;
    for(int i=0;i<AIR_THREAT_SLOTS;i++)if(followers.actors[i].entered){
        *out=followers;out->floor=currentLevel;out->seed=roomSeedUsed;return 1;
    }
    return 0;
}
void AirFollowLoad(const AirFollowWire *in){
    if(!in || !air.enabled || !air.phase ||
       in->floor!=currentLevel || in->seed!=roomSeedUsed)return;
    for(int i=0;i<AIR_THREAT_SLOTS;i++){
        const AirFollower *v=&in->actors[i];
        if((unsigned)v->entered>1 || !isfinite(v->x) || !isfinite(v->y) || !isfinite(v->hit) ||
           (v->entered && (v->x<.75f || v->x>5.9f || v->y<1.2f || v->y>3.4f || v->hit<0 || v->hit>3)))return;
    }
    followers=*in;
}
void AirTickAdmitted(float dt){
    if(!air.phase)return;
    if((air.phase==AIR_ENTRY || air.phase==AIR_SEAL) && (hatchFieldRefresh-=dt)<=0)calcDoorDistances();
    for(int i=0;i<AIR_THREAT_SLOTS;i++){
        AirFollower *v=&followers.actors[i];Monster *m=i<3?&monHunters[i]:&lightBeasts[i-3];
        if(!v->entered && (!m->active || (air.phase!=AIR_ENTRY && air.phase!=AIR_SEAL)))continue;
        float speed=fminf(3.8f,fmaxf(1.1f,m->speed)),travel=dt*speed;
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
        float dx=air.x-v->x,dy=air.y-v->y,dist=hypotf(dx,dy);
        float f=fminf(travel,fmaxf(0,dist-.24f))/fmaxf(.001f,dist);
        v->x+=dx*f;v->y+=dy*f;v->hit=fmaxf(0,v->hit-dt);
        if(dist<.58f && v->hit<=0){
            float loss=(i<3?12.f:10.f);
            sanity=fmaxf(0,sanity-ProtocolContactLoss(loss*RunDamageTakenMul(),loss));
            floorTookDamage=tookDamage=1;AddHitFlash(.72f);PlaySfx(SFX_IMPACT,.64f);v->hit=2.2f;
        }
    }
}
