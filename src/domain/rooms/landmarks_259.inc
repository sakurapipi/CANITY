/* A wall mark is a memory aid, never a waypoint. No inventory, objective
   coordinates, path to a fuse, or simulation random stream enters the score. */
#include "landmarks_259.h"
#include "common.h"
#include "airlock.h"
#include "environment_256.h"
#include "render.h"
#include "state.h"
#include "calibration.h"
#include "monster_rules.h"
#include "protocol.h"
#include "tactical_tools.h"
typedef struct {int x,y,side,code;} TrailMark;
static struct {
    int ready,level,seed,material,count,lastCell,lastFuse,lastHeld,lastRelay;
    unsigned char nearby[3*THEME_COUNT*2];
    float quiet,cooldown;
    unsigned char faces[MAP_HEIGHT][MAP_WIDTH][4],seen[MAP_HEIGHT][MAP_WIDTH];
    TrailMark marks[3*THEME_COUNT*2];
    TrailStats259 stats;
} trail;
void TrailReset259(void){
    memset(&trail,0,sizeof trail);
    trail.stats=(TrailStats259){-1,-1,-1,-1,0,0};
    trail.lastCell=-1;
}
const TrailStats259 *TrailRead259(void){return trail.ready?&trail.stats:NULL;}
int TrailFace259(int x,int y,int side){
    if(!trail.ready || (unsigned)x>=MAP_WIDTH || (unsigned)y>=MAP_HEIGHT || (unsigned)side>=4)return 0;
    return trail.faces[y][x][side];
}
static int TrailOccupied259(int x,int y){
    if(CircuitReserved(x,y))return 1;
    for(int i=0;i<grid257.count;++i)
        if(abs((int)grid257.panel[i].x-x)+abs((int)grid257.panel[i].y-y)<=1)return 1;
    for(int i=0;i<Env256WorldObjectCount();++i){
        const EnvWorldObject *o=Env256WorldObjectAt(i);
        if(o && o->active && abs((int)o->x-x)+abs((int)o->y-y)<=1)return 1;
    }
    return 0;
}
static int TrailClear259(int x,int y){
    if(worldMap[y][x] || VerticalStair(x,y) || VHCourt(x,y,0) || RoomPropAt(x+.5f,y+.5f)>=0)return 0;
    for(int i=0;i<hideSpotCount;i++)
        if((int)hideSpots[i].x==x && (int)hideSpots[i].y==y)return 0;
    for(int i=0;i<containerCount;i++)
        if((int)containers[i].x==x && (int)containers[i].y==y)return 0;
    if(TrailOccupied259(x,y))return 0;
    if((int)breaker.x==x && (int)breaker.y==y)return 0;
    for(int i=0;i<2;i++){
        AirDoor door;
        if(AirGetDoor(i,&door) && Dist2(x+.5f,y+.5f,door.x,door.y)<2.25f)return 0;
    }
    return 1;
}
static int TrailMode259(void){
#ifndef CANITY_WEB
    static int mode=-1;
    if(mode<0){
        const char *v=getenv("CANITY_LANDMARKS");
        mode=v && !strcmp(v,"off")?0:v && !strcmp(v,"pilot")?1:2;
    }
    return mode;
#else
    return 2;
#endif
}
void TrailPrepare259(void){
    if(!air.enabled || trainingMode || !CanityRules256Active() || ProtocolStoryActive()){
        if(trail.ready)TrailReset259();
        return;
    }
    if(trail.ready && trail.level==currentLevel && trail.seed==g_c256.floorSeed256 &&
       trail.material==themeId)return;
    TrailReset259();
    trail.level=currentLevel;trail.seed=g_c256.floorSeed256;trail.material=themeId;
    trail.ready=1;trail.lastFuse=fusesCollectedRun;trail.lastHeld=fusesHeld;trail.lastRelay=grid257.done;trail.cooldown=8.f;
    int mode=TrailMode259();
    if(!mode)return;
    const int dx[]={1,0,-1,0},dy[]={0,1,0,-1};
    /* Select a spaced pair per material and deck. Prefer junctions and
       turns over straight corridors, with a stable tie break from the seed. */
    enum { slots=THEME_COUNT*3 };
    TrailMark first[slots]={{0}};
    for(int variant=0;variant<2;variant++){
        TrailMark best[slots]={{0}};
        unsigned score[slots]={0};
        for(int y=1;y<MAP_HEIGHT-1;y++)for(int x=1;x<MAP_WIDTH-1;x++){
            if(!TrailClear259(x,y))continue;
            int deck=VHDeck(x,y),open=0;
            unsigned exits=0;
            for(int k=0;k<4;k++)if(!worldMap[y+dy[k]][x+dx[k]]){++open;exits|=1u<<k;}
            if(open<2 || open>3 || (unsigned)deck>=3)continue;
            for(int k=0;k<4;k++){
                int u=x+dx[k],v=y+dy[k];
                if(worldMap[v][u]!=1 || VHAperture(u,v) || TrailOccupied259(u,v))continue;
                const CellMeta *m=&cellMeta[v][u];
                int mat=(m->roomId || (m->flags&CELLFLAG_ROOMWALL)) && m->themeId<THEME_COUNT?m->themeId:themeId;
                if((unsigned)mat>=THEME_COUNT || (mode==1 && mat!=5 && mat!=1))continue;
                int slot=deck*THEME_COUNT+mat;
                if(variant && (!first[slot].code || Dist2(x,y,first[slot].x,first[slot].y)<25.f))continue;
                int clash=0;
                for(int i=0;i<trail.count;i++)if(Dist2(x,y,trail.marks[i].x,trail.marks[i].y)<9.f){clash=1;break;}
                if(clash)continue;
                unsigned h=(unsigned)trail.seed^(x*73856093u)^(y*19349663u)^(k*83492791u);
                h=(h^(h>>16))*0x7feb352du;
                unsigned value=(h&65535u)+1u+(open==3?90000u:exits!=5&&exits!=10?45000u:0u);
                if(value>score[slot]){
                    score[slot]=value;best[slot]=(TrailMark){x,y,k,1+mat*2+variant};
                }
            }
        }
        for(int n=0;n<slots;n++)if(best[n].code){
            TrailMark a=best[n];int clash=0;
            for(int i=0;i<trail.count;i++)if(Dist2(a.x,a.y,trail.marks[i].x,trail.marks[i].y)<9.f){clash=1;break;}
            if(clash)continue;
            if(!variant)first[n]=a;
            trail.marks[trail.count++]=a;
            trail.faces[a.y][a.x][a.side]=(unsigned char)a.code;
        }
    }
}
void TrailExit259(void){
    if(!trail.ready || trainingMode || trail.stats.exitSanity>=0)return;
    trail.stats.exitSanity=sanity;trail.stats.exitBattery=battery;
}
static void TrailTick259(float dt){
    if(air.phase || currentState!=STATE_PLAYING || trainingMode)return;
    TrailPrepare259();
    if(!trail.ready)return;
    int x=(int)posX,y=(int)posY;
    if((unsigned)x>=MAP_WIDTH || (unsigned)y>=MAP_HEIGHT)return;
    if(y*MAP_WIDTH+x!=trail.lastCell){
        if(trail.seen[y][x] && !cellMeta[y][x].roomId)++trail.stats.returns;
        trail.seen[y][x]=1;trail.lastCell=y*MAP_WIDTH+x;
    }
    /* A few legacy search outcomes only increment held fuses. Take the
       larger delta so the common path is not counted twice. */
    int added=fusesCollectedRun-trail.lastFuse;
    if(fusesHeld-trail.lastHeld>added)added=fusesHeld-trail.lastHeld;
    trail.lastHeld=fusesHeld;trail.lastFuse=fusesCollectedRun;
    if(added>0){
        if(trail.stats.firstFuse<0){trail.stats.firstFuse=floorTime;--added;}
        if(added && trail.stats.secondFuse<0)trail.stats.secondFuse=floorTime;
        trail.quiet=0;
    }
    if(grid257.done>trail.lastRelay)trail.quiet=0;
    trail.lastRelay=grid257.done;
    trail.quiet+=dt;trail.cooldown-=dt;
    if(!trail.count || trail.cooldown>0 || breakerOpen || (grid257.count?grid257.done>=grid257.count:fusesHeld>=fusesNeeded) ||
       (trail.quiet<55.f && sanity>.32f*SanityMax()) || isMapOpen || hiddenIn>=0 ||
       lockActive || calibActive || MonsterChaseActive() || TacticalNoiseMul(posX,posY)<1.f)return;
    /* Soft non-spatial playback only when the mark is in the same local
       sightline. Never post an AI noise, alter music, or mask nearby hunters. */
    trail.cooldown=.65f;
    Monster *actors[MON_HUNTER_MAX+LIGHTBEAST_MAX];
    int count=MonsterCollect(actors,MON_HUNTER_MAX+LIGHTBEAST_MAX,1);
    for(int i=0;i<count;i++)if(Dist2(posX,posY,actors[i]->x,actors[i]->y)<64)return;
    static const int sfx[THEME_COUNT]={SFX_HINGE,SFX_METAL_SCRAPE,SFX_GLASS_CRACK,
        SFX_DRIP,SFX_HUM,SFX_STEAM,SFX_WRIGGLE};
    for(int i=0;i<trail.count;i++){
        TrailMark m=trail.marks[i];
        float u=m.x+.5f,v=m.y+.5f;
        float d=Dist2(posX,posY,u,v);
        if(d>25.f)trail.nearby[i]=0;
        if(trail.nearby[i] || d>12.25f || !VerticalContact(posX,posY,u,v) || !HasLOS(posX,posY,u,v))continue;
        trail.nearby[i]=1;
        PlaySfx(sfx[(m.code-1)/2],.105f);
        ++trail.stats.cues;trail.cooldown=23.f;
        break;
    }
}
