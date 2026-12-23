/* Layout preservation oracle: actual generated occupancy and actor collision, not a screenshot. */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "common.h"
#include "entity.h"
#include "state.h"
#include "loop_api.h"
#include "loop_private.h"
#include "world_api.h"
#include "core_rng.h"
#include "map_rooms.h"
#include "cell_meta.h"
#include "sprites.h"
#include "render.h"
void __wrap_PlatShowCursor(int visible){(void)visible;}
void __wrap_PlatSetCapture(int on){(void)on;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}
static uint64_t add(uint64_t h,unsigned b){return (h^(b&255u))*UINT64_C(1099511628211);}
int main(int argc,char **argv){
    const char* p=getenv("CANITY_DATA_DIR");
    if(argc!=3||!p||!strstr(p,"horror2-layout-fixture"))return 2;
    unsigned seed=(unsigned)strtoul(argv[1],NULL,10);
    int floor=atoi(argv[2]);
    if(floor<1||floor>30)return 2;
    srand(seed);rng_world_seed(seed);RunRngSeed(seed);
    InitPixels();SpritesInit();BuildShadeTables();
    currentLevel=floor;GenerateLevel();
    uint64_t walls=UINT64_C(14695981039346656037),blocked=walls,monBfs=walls;
    int wallCount=0;
    for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++){
        int cell=worldMap[y][x];walls=add(walls,(unsigned)cell);wallCount+=cell!=0;
        for(int sy=0;sy<3;sy++)for(int sx=0;sx<3;sx++)
            blocked=add(blocked,Blocked(x+.16f+.34f*sx,y+.16f+.34f*sy)!=0);
        monBfs=add(monBfs,cell!=0||PropBlocksAt(x,y));
    }
    if(!wallCount||wallCount>=MAP_HEIGHT*MAP_WIDTH||roomCount<1)return 3;
    printf("LAYOUT seed=%u floor=%d theme=%d rooms=%d walls=%d spawn=%.2f,%.2f exit=%.2f,%.2f map=%016llx player=%016llx nav=%016llx\n",
           seed,floor,themeId,roomCount,wallCount,posX,posY,exitX,exitY,
           (unsigned long long)walls,(unsigned long long)blocked,(unsigned long long)monBfs);
    return 0;
}