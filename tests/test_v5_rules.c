/* Author-supplied regression cases. Run separately; not an acceptance report.
   gcc tests/test_v5_rules.c src/perception.c src/map_topology.c
       src/room_material.c src/monster_rules.c src/room_template.c
       -Iinclude -std=c99 -lm -o work/test_v5_rules.exe */
#include "common.h"
#include "perception.h"
#include "map_topology.h"
#include "room_material.h"
#include "room_template.h"
#include "monster_rules.h"
#include "entity.h"
/* Only the read-only chase query needs these engine-owned actor arrays. */
Monster monHunters[MON_HUNTER_MAX];
Monster lightBeasts[LIGHTBEAST_MAX];
int isEndlessRun=0,trainingMode=0;
static int tier;
int CurrentRunThreatTier(void){return tier;}
int GoldTier(void){return 0;}
float ThreatEffective(void){return 0;}

#define EXPECT(condition) do { if(!(condition)){fprintf(stderr,"FAIL %s:%d: %s\n",__FILE__,__LINE__,#condition);return 1;} } while(0)
int main(void) {
    const float expected[]={1.248f,1.3195f,1.3715f,1.4235f};
    for(tier=0;tier<4;tier++){
        EXPECT(fabsf(HunterMoveSpeed(0,1,1,0)-expected[tier])<.0001f);
        EXPECT(HunterMoveSpeed(2,100,2,18)<MOVE_SPEED);
        trainingMode=1;
        EXPECT(fabsf(HunterMoveSpeed(0,1,1,0)-1.30f)<.0001f);
        trainingMode=0;
    }
    tier=0;
    for(int level=1;level<=100;level++){
        float slow=HunterMoveSpeed(0,level,1,18),fast=HunterMoveSpeed(2,level,1,18);
        EXPECT(fast>slow*1.15f);
        EXPECT(HunterMoveSpeed(2,level,2,18)<MOVE_SPEED);
        EXPECT(HunterSpawnDelay(level)>=22);
        if(level>1)EXPECT(HunterSpawnDelay(level)<=HunterSpawnDelay(level-1));
    }
    EXPECT(MonsterFloorChance(SPAWN_LIGHT,1)==0);
    EXPECT(MonsterFloorChance(SPAWN_MIMIC,1)==0);
    int mimicEarly=MonsterFloorChance(SPAWN_MIMIC,2);
    EXPECT(mimicEarly>=45 && mimicEarly<100);
    EXPECT(MonsterFloorChance(SPAWN_MIMIC,8)>mimicEarly);
    EXPECT(MonsterFloorChance(SPAWN_MIMIC,99)<100);
    EXPECT(MonsterFloorChance(SPAWN_COLLECTOR,2)==28);
    EXPECT(MonsterFloorChance(SPAWN_COLLECTOR,12)==90);
    EXPECT(HunterMoveSpeed(0,1,1,0)<1.4f);
    EXPECT(MonsterMinimumFloor(SPAWN_SPIDER)==2);
    EXPECT(MonsterMinimumFloor(SPAWN_WARDEN)==2);
    PerceptionState clear=PerceptionEvaluate(.81f,123),low=PerceptionEvaluate(.19f,123);
    EXPECT(clear.grain==0 && clear.flicker==1 && clear.distortion==0);
    EXPECT(low.grain>clear.grain && low.grain<=PERCEPTION_GRAIN_MAX);
    EXPECT(low.distortion>0 && low.contamination>0);
    for(int i=0;i<1000;i++){
        PerceptionState p=PerceptionEvaluate(i/999.0f,i*.137);
        EXPECT(p.flicker>=.95f && p.flicker<=1);
        EXPECT(p.grain>=0 && p.grain<=PERCEPTION_GRAIN_MAX);
    }
    int grid[MAP_HEIGHT][MAP_WIDTH];
    for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++)grid[y][x]=(x<1 || y<1 || x>=MAP_WIDTH-1 || y>=MAP_HEIGHT-1)?1:0;
    MapTopology topology=MapTopologyMeasure(&grid[0][0],MAP_WIDTH,MAP_HEIGHT);
    EXPECT(MapTopologyAccepts(topology));
    EXPECT(topology.walkable==(MAP_WIDTH-2)*(MAP_HEIGHT-2) && topology.reachable==topology.walkable);
    grid[30][30]=0;grid[29][30]=grid[31][30]=grid[30][29]=grid[30][31]=1;
    EXPECT(!MapTopologyAccepts(MapTopologyMeasure(&grid[0][0],MAP_WIDTH,MAP_HEIGHT)));
    unsigned signatures[7]={0};
    for(int theme=0;theme<7;theme++){
        for(int y=0;y<64;y++)for(int x=0;x<64;x++){
            unsigned sample=RoomMaterialSample(theme,x,y,0);
            EXPECT(sample==RoomMaterialSample(theme,x,y,0));
            signatures[theme]=signatures[theme]*33u+sample;
        }
        for(int other=0;other<theme;other++)EXPECT(signatures[theme]!=signatures[other]);
    }
    /* Contracts on the actual 2x2 bake path, not on sub-samples the renderer
       never uses. All 7x3 materials tile; one wall detail per family remains
       visible in that real atlas rather than being lost in the downsample. */
    for(int theme=0;theme<7;theme++){
        int widthDistinct=0,span=0,first=(int)RoomMaterialSample(theme,0,0,0);
        for(int surface=0;surface<3;surface++)for(int y=0;y<128;y+=2)for(int x=0;x<128;x+=2){
            unsigned c=RoomMaterialSample(theme,x,y,surface);
            EXPECT(c==RoomMaterialSample(theme,x-128,y+128,surface));
            EXPECT(c==RoomMaterialSample(theme,x+1,y+1,surface));
            EXPECT(c<0x1000000u);
            if(!surface && c!=RoomMaterialSample(theme,x^64,y^64,0))widthDistinct++;
            if(!surface && (int)c!=first)span++;
        }
        EXPECT(widthDistinct>0 && span>1000);
    }
    EXPECT(RoomMaterialSample(-7,10,-6,99)==RoomMaterialSample(0,10,-6,0));
    /* Chapter cues retain their original authored colours, even where
       neutral backing relief crosses the lines, paint, or hazard stripes. */
    for(int x=0;x<128;x+=2)for(int y=0;y<128;y+=2){
        int u=x&63,v=y&63;
        if((v==24 || v==26) && u%16<10)EXPECT(StoryMaterialSample(1,x,y,1)==0xa77c4eu);
        if(u>=8 && u<=56 && ((v>=16 && v<=18) || (v>=36 && v<=38 && u<42)))
            EXPECT(StoryMaterialSample(2,x,y,0)==0x916bcbu);
        if(v>=39 && v<49)
            EXPECT(StoryMaterialSample(3,x,y,0)==((u+v)%16<8?0xcaa034u:0x292622u));
        if(u>=4 && u<12)
            EXPECT(StoryMaterialSample(3,x,y,1)==((u+v)%16<8?0xcaa034u:0x292622u));
    }
    /* Every floor cell in every rotated room must connect to its first cell. */
    for(int id=0;id<ROOM_TEMPLATE_COUNT;id++)for(int rotation=0;rotation<4;rotation++){
        RoomTemplate room;EXPECT(RoomTemplateRotate(id,rotation,&room));
        int marked[ROOM_MAX_H][ROOM_MAX_W]={{0}},count=0,first=0;
        for(int y=0;y<room.h;y++)for(int x=0;x<room.w;x++)if(!room.tiles[y][x]){count++;if(!first){marked[y][x]=1;first=1;}}
        for(int pass=0;pass<36;pass++)for(int y=0;y<room.h;y++)for(int x=0;x<room.w;x++)if(marked[y][x]){
            if(x>0 && !room.tiles[y][x-1])marked[y][x-1]=1;
            if(y>0 && !room.tiles[y-1][x])marked[y-1][x]=1;
            if(x+1<room.w && !room.tiles[y][x+1])marked[y][x+1]=1;
            if(y+1<room.h && !room.tiles[y+1][x])marked[y+1][x]=1;
        }
        int reached=0;for(int y=0;y<room.h;y++)for(int x=0;x<room.w;x++)reached+=marked[y][x];
        EXPECT(count>0 && reached==count);
    }
    puts("V5 pure-rule cases passed");return 0;
}
