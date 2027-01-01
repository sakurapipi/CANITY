#include "daily.h"
#include "campaign.h"
#include "protocol.h"
#include "common.h"
#include "entity.h"
#include "present_api.h"
#include "vertical258.h"
#include "training_drills_256.h"
#include "world_api.h"
#include "state.h"
#include "player_api.h"
#include "loop_api.h"

static int generation,active,volume,restoredFloor=-1;
static int browse=-1;
VHMetrics vhMetrics;
void VHRoute(unsigned nodes){vhMetrics.routes++;vhMetrics.nodes+=nodes;}
void VHSoundVisit(void){vhMetrics.sound++;}
void VHFrame(unsigned triangles,unsigned mask){
    vhMetrics.frames++;
    vhMetrics.deckMask=mask;
    vhMetrics.lastTriangles=triangles;
    if(triangles>vhMetrics.peakTriangles)vhMetrics.peakTriangles=triangles;
    unsigned actors=0;
    for(int i=0;i<MON_HUNTER_MAX;i++)actors+=!!monHunters[i].active;
    for(int i=0;i<LIGHTBEAST_MAX;i++)actors+=!!lightBeasts[i].active;
    if(actors>vhMetrics.peakActors)vhMetrics.peakActors=actors;
}
static int playerDeck(void){
    return (int)floorf(VerticalHeight(posX,posY)/STORY_H+.5f);
}
int VHMapDeck(void){
    return mapFullScreen && browse>=0 && browse<VHDeckCount()?browse:playerDeck();
}
void VHMapSelect(int delta){
    int count=VHDeckCount();
    if(!delta || count<=1){browse=-1;return;}
    int d=VHMapDeck();
    for(int n=1;n<count;n++){
        int target=(d+n*delta+count)%count;
        if(target==playerDeck()){browse=target;return;}
        for(int y=1;y<MAP_HEIGHT-1;y++)for(int x=1;x<MAP_WIDTH-1;x++)
            if(explored[y][x] && !worldMap[y][x] && !VerticalStair(x,y) &&
               VHDeck(x,y)==target){browse=target;return;}
    }
}
int VHMapCell(int x,int y){
    if(!VerticalActive())return 1;
    int flight=VerticalStair(x,y),view=VHMapDeck();
    if(!flight)return VHDeck(x,y)==view;
    int lower=flight>2;
    return view==lower || view==lower+1;
}
void VHSetVolume(int on){volume=on;}
int VHOpen(void){return generation>=2 && active>0;}
int VHVolume(void){return VHOpen() && volume;}
int VHTriple(void){return active==3;}
int VHDeckCount(void){return active?active:1;}
int VHSeries(void){return generation>=3;}
int VHCompactLayout(void){return generation>=4&&!trainingMode&&!campaignMode&&!dailyMode&&!protocolRun.story;}
static int slot(int level){return level>0?1+(level-1)%8:1;}
int VHSlot(int level){return VHSeries()?slot(level):level;}
static int planned(int gen,int level){
    if(gen>=3){
        static const int decks[]={1,1,2,2,1,3,2,3};
        return decks[slot(level)-1];
    }
    if(gen>=2 && level==6)return 3;
    return gen && level==3?2:1;
}
void VHOffset(int deck,int *x,int *y){
    *x=deck?(VHTriple()?19:12):0;
    *y=VHTriple()?(deck==2?19:0):*x;
}
void VHCenter(int deck,float *x,float *y){
    int a,b;VHOffset(deck,&a,&b);
    float m=VHTriple()?8.5f:12.f;
    *x=a+m;*y=b+m;
}
int VHDeck(int x,int y){
    if(!active)return 0;
    if(VHTriple())return x<18?0:y<18?1:2;
    return x+y>=36;
}
int VHCourt(int x,int y,int apron){
    if(!VHOpen())return 0;
    int a,b;VHOffset(VHDeck(x,y),&a,&b);
    int compact=VHCompactLayout();
    int lo=(VHTriple()?(compact?7:6):(compact?11:10))-apron,hi=(VHTriple()?(compact?9:10):(compact?12:13))+apron;
    return x-a>=lo && x-a<=hi && y-b>=lo && y-b<=hi;
}
int VHAperture(int x,int y){return VHCourt(x,y,0) && VHDeck(x,y)>0;}
void VerticalNewRun(int normal){generation=normal?(trainingMode?3:4):0;active=0;restoredFloor=-1;}
int VHStories(int level){return planned(generation,level);}
int VerticalPlanned(int level){return planned(generation,level)>1;}
void VerticalSector(int level,int eligible){if(restoredFloor>=0 && level!=restoredFloor && eligible && generation==3){generation=4;restoredFloor=-1;}
    browse=-1;vhMetrics=(VHMetrics){0};active=eligible && VerticalPlanned(level)?planned(generation,level):0;}
int VerticalActive(void){return active!=0;}

/* East runs south for four cells. West turns south on a level landing.
   The two flights occupy opposite corners; neither shares an approach. */
static int stairFor(int count,int x,int y){
    if(count==3){
        if(x>=16 && x<=19 && (y==4 || y==13))return y==4?1:2;
        if(y>=16 && y<=19 && (x==22 || x==32))return x==22?3:4;
        return 0;
    }
    if(x==21 && y>=12 && y<=15)return VH_EAST;
    if((y==20 && x>=12 && x<=14) || (x==14 && y>=21 && y<=22))return VH_WEST;
    return VH_NONE;
}
static int stairAt(int x,int y){return PracticeAtrium259()?0:stairFor(active,x,y);}
int VerticalStair(int x,int y){return active?stairAt(x,y):0;}
static float heightFor(int count,float x,float y){
    if(count==3){
        int id=stairFor(count,(int)x,(int)y);
        if(id==1 || id==2)return (x-16)*(.25f*STORY_H);
        if(id)return STORY_H+(y-16)*(.25f*STORY_H);
        return (x<18?0:y<18?1:2)*STORY_H;
    }
    int sx=(int)x,sy=(int)y;
    switch(stairFor(count,sx,sy)){
    case VH_EAST:return (y-12)*(.25f*STORY_H);
    case VH_WEST:
        if(sx<14)return (x-12)*(.25f*STORY_H);
        return sy==20?.5f*STORY_H:(.5f+(y-21)*.25f)*STORY_H;
    default:return sx+sy>=36?STORY_H:0;
    }
}
static float elevation(float x,float y){return heightFor(active,x,y);}
float VerticalHeight(float x,float y){return active?elevation(x,y):0;}
float VHCeiling(float x,float y){
    int id=VerticalStair((int)x,(int)y);
    if(VHOpen() && id)return (VHTriple() && id>=3?2.f:1.f)*STORY_H+1.46f;
    return VerticalHeight(x,y)+1.46f;
}
int VerticalUpper(int x,int y){return active && !stairAt(x,y) && VHDeck(x,y)>0;}
StoryCell258 VerticalCell(float x,float y){
    int a=(int)x,b=(int)y,stair=VerticalStair(a,b);
    int story=stair?-1:VHDeck(a,b);
    int ox,oy;VHOffset(story<0?0:story,&ox,&oy);
    return (StoryCell258){story,a-ox,b-oy,stair,VerticalHeight(x,y)};
}
int VerticalContact(float x,float y,float tx,float ty){
    return !active || fabsf(elevation(x,y)-elevation(tx,ty))<.69f;
}
static int footprint(int x,int y){
    return (x>=1 && y>=1 && x<=22 && y<=22 && x+y<=32) ||
           (x>=13 && y>=13 && x<=34 && y<=34 && x+y>=38);
}
int VerticalReserved(int x,int y){
    if(!active)return 0;
    if(VHCourt(x,y,1))return 1;
    if(VHTriple()){
        if(x<1||y<1||x>34||y>34)return 1;
        if(VHSlot(currentLevel)==8 && ((x>=26 && x<=28 && y<=3) ||
           (x>=30 && x<=34 && y>=25 && y<=29)))return 1;
        if(x>=15 && x<=20)return 1;
        if(x>=20 && y>=15 && y<=20)return 1;
        /* The annex can host single-entry alcoves facing its south walk.
           Keep solid separators, with no opening onto a different deck. */
        if(x<15 && y>=26)return !(y==26 && x>=2 && !(x&1));
        if((x<=3 && y>=12 && y<=15)||(x>=11 && x<=14 && y<=3))return 1;
        if((abs(x-3)<=1 && abs(y-4)<=1)||(abs(x-32)<=1 && abs(y-3)<=1)||
           (abs(x-32)<=1 && abs(y-32)<=1))return 1;
        return 0;
    }
    if(!footprint(x,y) || x+y==32 || x+y==38)return 1;
    if(x>=19 && x<=23 && y>=9 && y<=18)return 1;
    if(x>=9 && x<=16 && y>=18 && y<=25)return 1;
    if(x<=3 && y>=17 && y<=21)return 1;
    return x>=17 && y<=3 && x<=21;
}
int VerticalRoomCell(int x,int y){
    if(VHTriple())return x>=1 && x<=14 && y>=15 && y<=25 && !VerticalReserved(x,y);
    if(VHOpen())return x>=16 && x<=34 && y>=16 && y<=34 && x+y>=40 &&
                         !VerticalReserved(x,y);
    return !active || (x>=17 && y>=17 && x+y>=40 && x<=33 && y<=33 &&
                      !VerticalReserved(x,y));
}
static unsigned advance(unsigned *state){
    *state=*state*1664525u+1013904223u;
    return *state>>8;
}
/* Grow from opposite outside corners. Each odd node has at least one
   parent toward its origin, then braid local loops without crossing decks. */
static void wing(int upper,unsigned seed){
    for(int y=1;y<=21;y+=2)for(int x=1;x<=21;x+=2){
        if(x+y>32)continue;
        int a=upper?35-x:x,b=upper?35-y:y,d=upper?1:-1;
        worldMap[b][a]=0;
        unsigned pick=advance(&seed);
        int both=pick%100<31;
        if(x>1 && (y==1 || both || (pick&1)))worldMap[b][a+d]=0;
        if(y>1 && (x==1 || both || !(pick&1)))worldMap[b+d][a]=0;
    }
    for(int y=3;y<=21;y+=2)for(int x=3;x<=21;x+=2){
        if(x+y>32)continue;
        int a=upper?35-x:x,b=upper?35-y:y,d=upper?1:-1;
        int n=!worldMap[b][a-1]+!worldMap[b][a+1]+!worldMap[b-1][a]+!worldMap[b+1][a];
        if(n<2){
            if(worldMap[b][a+d])worldMap[b][a+d]=0;
            else worldMap[b+d][a]=0;
        }
    }
}
static void hall(int ax,int ay,int bx,int by){
    for(int y=ay;y<=by;y++)for(int x=ax;x<=bx;x++)worldMap[y][x]=0;
}
static void atrium(int n){
    int a,b;VHOffset(n,&a,&b);
    int compact=VHCompactLayout();
    int lo=VHTriple()?(compact?7:6):(compact?11:10),hi=VHTriple()?(compact?9:10):(compact?12:13);
    int walk=compact?1:2;
    hall(a+lo-walk,b+lo-walk,a+hi+walk,b+hi+walk);
    if(n)for(int y=lo;y<=hi;y++)for(int x=lo;x<=hi;x++)
        worldMap[b+y][a+x]=1; /* void: no walker support */
}
/* Compact tower: connect odd nodes with one deterministic parent, then
   exchange a subset of walls for alternate paths. No full x/y bands. */
static void compactTowerDeck(int a,int b,unsigned seed){
    for(int y=1;y<=15;y++)for(int x=1;x<=15;x++)
        if(x==1||x==15||y==1||y==15)worldMap[b+y][a+x]=0;
    for(int y=3;y<=13;y+=2)for(int x=3;x<=13;x+=2){
        unsigned r=advance(&seed);worldMap[b+y][a+x]=0;
        int h=(r&1)!=0;
        if(h||(r>>1)%100<38u)worldMap[b+y][a+x-1]=0;
        if(!h||(r>>8)%100<38u)worldMap[b+y-1][a+x]=0;
    }
    /* End nodes on the perimeter remain on both stair approaches.
       Give each deck small alternating service recesses (not empty floors). */
    for(int y=2;y<=14;y+=2)for(int x=2;x<=14;x+=2){
        int touches=!worldMap[b+y][a+x-1]+!worldMap[b+y][a+x+1]+
                    !worldMap[b+y-1][a+x]+!worldMap[b+y+1][a+x];
        if(touches>=2 && advance(&seed)%100<30u)worldMap[b+y][a+x]=0;
    }
}
static void compactWingHubs(int deck,unsigned seed){
    /* Widen selected junctions away from both the shaft and flights. Every
       candidate touches the existing connected walk and remains same-deck. */
    int used[MAP_HEIGHT][MAP_WIDTH]={{0}},placed=0;
    int a,b;VHOffset(deck,&a,&b);
    int samples=VHTriple()?220:120;
    for(int k=0;k<samples && placed<(VHTriple()?1:2);k++){
        int x=VHTriple()?a+2+(int)(advance(&seed)%10):3+(int)(advance(&seed)%27);
        int y=VHTriple()?b+2+(int)(advance(&seed)%10):3+(int)(advance(&seed)%27),ok=1,touches=0;
        for(int j=y;j<y+4 && ok;j++)for(int i=x;i<x+4;i++){
            if(VHDeck(i,j)!=deck||VerticalReserved(i,j)||used[j][i]){ok=0;break;}
            touches+=!worldMap[j][i];
        }
        if(!ok||touches<5)continue;
        for(int j=y-1;j<=y+4;j++)for(int i=x-1;i<=x+4;i++)used[j][i]=1;
        hall(x,y,x+3,y+3);placed++;
    }
}
static void tower(unsigned seed){
    /* Three decks, each with an outer evacuation ring and a gallery.
       Service rooms extend south of the first deck only. */
    for(int n=0;n<3;n++){
        int a,b;VHOffset(n,&a,&b);
        if(VHCompactLayout())compactTowerDeck(a,b,seed^((unsigned)n*0x12fc473u));
        else {
        for(int y=1;y<=15;y++)for(int x=1;x<=15;x++){
            if(x==1||x==15||y==1||y==15||x==4||y==4||x==12||y==12||
               ((x&1)&&(y&1)) || advance(&seed)%100<23)worldMap[b+y][a+x]=0;
        }
        for(int y=3;y<=13;y+=2)for(int x=3;x<=13;x+=2){
            worldMap[b+y][a+x-1]=worldMap[b+y-1][a+x]=0;
        }
        /* No isolated random even/even pockets. */
        for(int y=2;y<=14;y+=2)for(int x=2;x<=14;x+=2)
            if(!worldMap[b+y][a+x])worldMap[b+y][a+x-1]=0;
        }
        atrium(n);
        if(VHCompactLayout())compactWingHubs(n,seed^((unsigned)n*0xc554b1u+0x1892u));
    }
    for(int y=16;y<=25;y++)for(int x=1;x<=14;x++)
        if(y%2 || x==1 || x==14 || x==7 || advance(&seed)%5==0)worldMap[y][x]=0;
    hall(14,4,21,4);hall(14,13,21,13);
    hall(22,14,22,21);hall(32,14,32,21);
    hall(2,4,4,4);hall(31,3,33,3);hall(31,32,33,32);
    worldMap[3][3]=worldMap[2][32]=worldMap[33][32]=1;
    /* Service corridor behind each panel stays traversable. */
    hall(1,13,4,13);hall(12,1,12,4);
    if(VHSlot(currentLevel)==8){
        hall(26,1,28,4);
        hall(30,25,34,29);
        worldMap[27][32]=1; /* 3F door rear, walkable approach from the atrium. */
    }
}
void VerticalMaze(unsigned seed){
    for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++)worldMap[y][x]=1;
    if(VHTriple()){tower(seed);return;}
    wing(0,seed^0x4515ab11u);wing(1,seed^0xb25ab04fu);
    hall(1,19,5,19);hall(19,1,19,5);
    hall(19,9,21,11);hall(21,12,21,16);hall(20,17,22,18);
    hall(9,19,11,21);hall(12,20,14,20);hall(14,21,14,24);hall(14,24,16,25);
    /* Wall returns on both sides, including the inside corner of the L. */
    for(int y=12;y<=15;y++)worldMap[y][20]=worldMap[y][22]=1;
    /* Keep the parent of the removed corner reachable from both sides. */
    hall(11,17,13,17);
    for(int x=12;x<=14;x++)worldMap[19][x]=1;
    worldMap[21][12]=worldMap[21][13]=1;
    for(int y=20;y<=22;y++)worldMap[y][15]=1;
    worldMap[22][13]=1;
    if(VHOpen()){atrium(0);atrium(1);}
    if(VHCompactLayout()){compactWingHubs(0,seed^0x16de1u);compactWingHubs(1,seed^0xb4a7u);}
}
void VHExit(void){
    if(VHTriple() && VHSlot(currentLevel)==8){exitX=31.5f;exitY=27.5f;}
    else{exitX=1.5f;exitY=VHTriple()?13.5f:19.5f;}
}
/* Keep the loot, lock and identity of each fuse. Only its physical site
   may be exchanged with an ordinary cache before anchors are built. */
static void ascentLoot(void){
    for(int i=0;i<containerCount;i++){
        Container *c=&containers[i];
        if(!c->active || c->content!=1 || VHDeck((int)c->x,(int)c->y)!=2)continue;
        int placed=0;
        for(int k=0;k<containerCount;k++){
            Container *d=&containers[k];
            if(!d->active || d->content!=0 || d->mimicHost || VHDeck((int)d->x,(int)d->y)==2)continue;
            float x=c->x,y=c->y;c->x=d->x;c->y=d->y;d->x=x;d->y=y;placed=1;break;
        }
        for(int y=5;y<=23 && !placed;y++)for(int x=1;x<=14;x++){
            if(worldMap[y][x] || VerticalReserved(x,y) || !SpotClear(x+.5f,y+.5f,1.2f,1,i))continue;
            c->x=x+.5f;c->y=y+.5f;placed=1;break;
        }
    }
}
void VerticalObjectives(void){
    if(!active)return;
    if(VHTriple()){
        int top=VHSlot(currentLevel)==8;
        breaker.x=top?27.5f:12.5f;breaker.y=1.5f;breaker.active=1;
        VHExit();
        if(top)ascentLoot();
        return;
    }
    breaker.x=19.5f;breaker.y=1.5f;breaker.active=1;
    exitX=1.5f;exitY=19.5f;
    /* Move one real fuse chest into the upper gallery if the roll put all
       fuses downstairs. Keep its lock, loot and ledger identity together. */
    int k=-1;
    for(int i=0;i<containerCount;i++){
        if(!containers[i].active || containers[i].content!=1)continue;
        if(VerticalUpper((int)containers[i].x,(int)containers[i].y))return;
        k=i;
    }
    if(k<0)return;
    for(int y=28;y<=33;y++)for(int x=14;x<=16;x++){
        if(worldMap[y][x] || !SpotClear(x+.5f,y+.5f,1.25f,1,k))continue;
        containers[k].x=x+.5f;containers[k].y=y+.5f;return;
    }
    containers[k].x=14.5f;containers[k].y=25.5f;
}
/* Structural generation guard. A single remaining flight must reach every
   walkable cell, even after placing the landmark and its wall openings. */
int VerticalConnected(void){
    if(!active)return 1;
    for(int skip=1;skip<=(VHTriple()?4:2);skip++){
        unsigned char seen[MAP_HEIGHT][MAP_WIDTH]={{0}};
        int q[MAP_WIDTH*MAP_HEIGHT],head=0,tail=1;
        q[0]=MAP_WIDTH+1;seen[1][1]=1;
        const int dx[]={1,-1,0,0},dy[]={0,0,1,-1};
        while(head<tail){
            int c=q[head++];
            for(int i=0;i<4;i++){
                int x=c%MAP_WIDTH+dx[i],y=c/MAP_WIDTH+dy[i];
                if(x<1||x>=MAP_WIDTH-1||y<1||y>=MAP_HEIGHT-1||
                   worldMap[y][x]||seen[y][x]||stairAt(x,y)==skip)continue;
                seen[y][x]=1;q[tail++]=y*MAP_WIDTH+x;
            }
        }
        for(int y=1;y<MAP_HEIGHT-1;y++)for(int x=1;x<MAP_WIDTH-1;x++)
            if(!worldMap[y][x] && stairAt(x,y)!=skip && !seen[y][x])return 0;
    }
    return 1;
}
StorySave258 VerticalCapture(int running,float x,float y){
    if(!running || !generation || !isfinite(x) || !isfinite(y))return (StorySave258){0};
    return (StorySave258){(unsigned)generation,(unsigned)VHDeckCount(),(unsigned)VerticalStair((int)x,(int)y),VerticalHeight(x,y)};
}
int VerticalSaveValid(StorySave258 s,int level,float x,float y,const int *map){
    if(!s.generation)return !s.stories && !s.stair && s.height==0;
    if(level<1 || s.generation>4 || s.stories!=(unsigned)planned(s.generation,level))return 0;
    if(s.stories==1)return !s.stair && s.height==0;
    if(!isfinite(x)||!isfinite(y)||x<1||y<1||x>=35||y>=35||
       !isfinite(s.height)||fabsf(s.height-heightFor(s.stories,x,y))>.001f||
       s.stair!=(unsigned)stairFor(s.stories,(int)x,(int)y))return 0;
    if(s.generation>=3){
        int lo=s.stories==3?(s.generation==4?7:6):(s.generation==4?11:10),hi=s.stories==3?(s.generation==4?9:10):(s.generation==4?12:13);
        int ox=s.stories==3?19:12;
        for(int n=1;n<(int)s.stories;n++){
            int oy=s.stories==3?(n==1?0:19):12;
            for(int j=lo;j<=hi;j++)for(int i=lo;i<=hi;i++)
                if(!map[(j+oy)*MAP_WIDTH+i+ox])return 0;
        }
        if(map[(int)y*MAP_WIDTH+(int)x])return 0;
        for(int k=0;k<MAP_WIDTH;k++)
            if(!map[k]||!map[(MAP_HEIGHT-1)*MAP_WIDTH+k]||!map[k*MAP_WIDTH]||!map[k*MAP_WIDTH+MAP_WIDTH-1])return 0;
    }
    for(int j=1;j<35;j++)for(int i=1;i<35;i++)
        if(stairFor(s.stories,i,j) && map[j*MAP_WIDTH+i])return 0;
    return 1;
}
void VerticalRestoreOnFloor(StorySave258 s,int floor){browse=-1;vhMetrics=(VHMetrics){0};generation=s.generation;restoredFloor=floor;active=s.stories>1?(int)s.stories:0;}

void VerticalRestore(StorySave258 s){VerticalRestoreOnFloor(s,currentLevel);}

#ifdef _WIN32
#include "network/net_room_image.h"
/* Mutable room-owned simulation state; do not include OS handles or profiles. */
void RoomFields_vertical258(RoomImageVisitor visit,void *ctx) {
#define FIELD(v) visit(ctx,&(v),sizeof(v))
    FIELD(active); FIELD(browse); FIELD(generation); FIELD(restoredFloor);
    FIELD(volume);
#undef FIELD
}
#endif
