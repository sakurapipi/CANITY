/* Run against separately compiled P5 and P6 trees; require release menu entry
   just once, then use the same floor-generation seed override as the audit. */
#include "common.h"
#include "save.h"
#include "loop_api.h"
#include "loop_private.h"
#include "protocol.h"
#include "daily.h"
#include "campaign.h"
#include "state.h"
#include "world_api.h"
#include "player_api.h"
#include "present_api.h"
#include "config_256.h"
#include "core_rng.h"
#include "environment_256.h"
#include "airlock.h"
#include "map_validator.h"
#include "cell_meta.h"
#include "room_theme.h"
#include "vertical258.h"
#include "spatial_anchor.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
int __wrap_PlatFocused(void){return 1;}
static uint64_t fnvBytes(const void *ptr,size_t n){
    const unsigned char *p=ptr;uint64_t h=UINT64_C(14695981039346656037);
    for(size_t i=0;i<n;i++){h^=p[i];h*=UINT64_C(1099511628211);}return h;
}
static void inspect(FILE *csv,int seed,int strict,int *fails){
    int x0=36,y0=36,x1=-1,y1=-1,walk=0,clear=0,voidN=0,solid=0,open=0,wall=0,reserve=0;
    for(int y=1;y<35;y++)for(int x=1;x<35;x++){
        voidN+=VHAperture(x,y);
        reserve+=!!(VerticalReserved(x,y)||AirReserved(x,y));
        if(cellMeta[y][x].roomId){if(x<x0)x0=x;if(x>x1)x1=x;if(y<y0)y0=y;if(y>y1)y1=y;}
        if(worldMap[y][x])continue;
        ++walk;
        int full=1,d=VHDeck(x,y);
        for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++)
            if(worldMap[y+j][x+i]||VHDeck(x+i,y+j)!=d)full=0;
        clear+=full;
    }
    if(x0<=x1&&y0<=y1)for(int dir=0;dir<4;dir++){
        int isSolid=1;
        for(int k=0;k<((dir&1)?y1-y0+1:x1-x0+1);k++){
            int x=dir==1?x1+1:dir==3?x0-1:x0+k;
            int y=dir==0?y0-1:dir==2?y1+1:y0+k;
            if(worldMap[y][x]&&(cellMeta[y][x].flags&CELLFLAG_ROOMWALL))wall++;
            else {isSolid=0;if(!worldMap[y][x])open++;}
        }
        solid+=isSolid;
    }
    MapCheck chk={0};int route=MapValidateRequiredRoute256(&chk);
    int physical=SpatialAnchorAllRequiredReachable();
    StorySave258 saved=VerticalCapture(1,posX,posY);
    int saveValid=VerticalSaveValid(saved,currentLevel,posX,posY,&worldMap[0][0]);
    fprintf(csv,"%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%u,%d,%016llx,%016llx\n",currentLevel,seed,g_c256.floorSeed256,walk,clear,voidN,solid,wall,open,reserve,chk.floors-chk.isolatedFloors,chk.minRouteSteps,!!roomTheme.active,route,physical,x0,y0,roomCount,saved.generation,saveValid,(unsigned long long)fnvBytes(worldMap,sizeof worldMap),(unsigned long long)fnvBytes(cellMeta,sizeof cellMeta));
    if(strict==1 && (!roomTheme.active||solid<3||open!=2||!physical||!route||saved.generation!=4||!saveValid))++*fails;
    if(strict==2 && (saved.generation!=3||!physical||!route||!saveValid))++*fails;
}
int main(int argc,char **argv){
    if(argc!=4 || !getenv("CANITY_DATA_DIR"))return 2;
    int samples=atoi(argv[1]),strict=atoi(argv[2]),bad=0;
    FILE *csv=fopen(argv[3],"w");if(!csv)return 2;
    fputs("floor,requested,actual,walk,clear3,void,continuousWalls,wallCells,doorWidth,reserved,accessible,minRoute,roomActive,route,physical,x0,y0,roomCount,marker,validSave,mapHash,metaHash\n",csv);
    LoadSettings();CanitySetRuleVersion(CANITY_RULES_256_RC1);
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;runInProgress=0;
    Config256SetSeedOverride(1,310000);LoopQueueStart(START_NORMAL,0);StartGame();
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    if(!runInProgress||currentState!=STATE_PLAYING){fclose(csv);return 3;}
    const int independent=getenv("CANITY_P6_INDEPENDENT_START")!=NULL;
    for(int k=0;k<samples;k++)for(int f=1;f<=8;f++){
        int facilities=getenv("CANITY_P6_FACILITY_GEOM")!=NULL;
        int seed=facilities?6000+31*k+f-1:310000+1000*f+17*k;
        if(facilities&&f==1){Env256ResetRun();Config256ResetRun((unsigned)k+1,55);AirNewRun(1);VerticalNewRun(1);g_c256.mapGenVersion=CANITY_MAPGEN_256_DENSE;}
        if(independent){
            /* Use the actual new-run menu path in this disposable profile,
               not just a loop over GeneratorLevel on the previous run. */
            currentState=STATE_MAIN_MENU;rng_world_seed((unsigned)seed);RunRngSeed((unsigned)seed);
            Config256SetSeedOverride(1,(unsigned)seed);
            LoopQueueStart(START_NORMAL,0);StartGame();
            if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
            if(!runInProgress||currentState!=STATE_PLAYING){fclose(csv);return 4;}
        }
        currentLevel=f;
#ifdef CANITY_P6_GEOMETRY
        if(strict==2)VerticalRestoreOnFloor((StorySave258){3,1,0,0},f);
#endif
        Config256SetSeedOverride(1,seed);
        breakerOpen=0;air.span=(f==1||f==2||f==5)?28:36;
        GenerateLevel();inspect(csv,seed,strict,&bad);fflush(csv);
    }
    fclose(csv);printf("geometry (%s): %d x 8; failures %d\n",independent?"independent new runs":"staged re-generation",samples,bad);return !!bad;
}
