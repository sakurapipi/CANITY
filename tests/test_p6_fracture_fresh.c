/* Fresh additional eight fracture fixtures. The plan's original external
   eight seed IDs are unavailable: these are not a reconstruction. Depth
   and map seed sequences are registered before executing (no retry on an
   unsuccessful map). Run seed is the first seed whose generated anomaly
   selection includes Fractured Space but excludes Living Walls. */
#define __wrap_SpatialLayoutApplyEndlessAnomalies captureDenseEndlessWitness
#define main previousDenseEndlessWitness
#include "test_dense_endless_native.c"
#undef main
#undef __wrap_SpatialLayoutApplyEndlessAnomalies
#include "airlock.h"
#include "vertical258.h"
#include "map_validator.h"
#include "cell_meta.h"
#include "neutral.h"
static unsigned char anomalyOpened[MAP_HEIGHT][MAP_WIDTH];
void __wrap_SpatialLayoutApplyEndlessAnomalies(void){
    captureDenseEndlessWitness();
    for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++)
        anomalyOpened[y][x]=(unsigned char)(oldTerrain[y][x]&&!worldMap[y][x]);
}
/* Verify each real cut joins two previously connected distant lanes
   on the pre-anomaly grid, not merely one widened empty room. */
static int old_distance(int ax,int ay,int bx,int by){
    int q[MAP_WIDTH*MAP_HEIGHT],h=0,n=1,d[MAP_HEIGHT][MAP_WIDTH];
    memset(d,-1,sizeof d);d[ay][ax]=0;q[0]=ay*MAP_WIDTH+ax;
    const int dx[]={1,-1,0,0},dy[]={0,0,1,-1};
    while(h<n){
        int p=q[h++],x=p%MAP_WIDTH,y=p/MAP_WIDTH;
        if(x==bx&&y==by)return d[y][x];
        for(int k=0;k<4;k++){
            int a=x+dx[k],b=y+dy[k];
            if(a<1||a>=MAP_WIDTH-1||b<1||b>=MAP_HEIGHT-1||oldTerrain[b][a]||d[b][a]>=0)continue;
            d[b][a]=d[y][x]+1;q[n++]=b*MAP_WIDTH+a;
        }
    }return -1;
}
static int certified_cut(int x,int y){
    if(!oldTerrain[y][x-1]&&!oldTerrain[y][x+1]&&oldTerrain[y-1][x]&&oldTerrain[y+1][x])
        return old_distance(x-1,y,x+1,y)>=8;
    if(!oldTerrain[y-1][x]&&!oldTerrain[y+1][x]&&oldTerrain[y][x-1]&&oldTerrain[y][x+1])
        return old_distance(x,y-1,x,y+1)>=8;
    return 0;
}
static int safe_end(float x,float y){
    int a=(int)x,b=(int)y;
    return a>0&&b>0&&a<MAP_WIDTH-1&&b<MAP_HEIGHT-1&&!Blocked(x,y)&&
        !AirReserved(a,b)&&!VerticalReserved(a,b)&&!VerticalStair(a,b)&&!VHAperture(a,b);
}
static int same_deck_reachable(float tx,float ty){
    int sx=(int)posX,sy=(int)posY,ex=(int)tx,ey=(int)ty,deck=VHDeck(sx,sy);
    if(sx<1||sy<1||ex<1||ey<1||sx>=MAP_WIDTH-1||sy>=MAP_HEIGHT-1||ex>=MAP_WIDTH-1||ey>=MAP_HEIGHT-1||VHDeck(ex,ey)!=deck)return 0;
    unsigned char seen[MAP_HEIGHT][MAP_WIDTH]={{0}};
    const int dx[]={1,-1,0,0},dy[]={0,0,1,-1};
    int q[MAP_WIDTH*MAP_HEIGHT],h=0,n=1;q[0]=sy*MAP_WIDTH+sx;seen[sy][sx]=1;
    while(h<n){
        int p=q[h++],x=p%MAP_WIDTH,y=p/MAP_WIDTH;
        if(x==ex&&y==ey)return 1;
        for(int k=0;k<4;k++){
            int a=x+dx[k],b=y+dy[k];
            if(a<1||a>=MAP_WIDTH-1||b<1||b>=MAP_HEIGHT-1||seen[b][a]||
               VHDeck(a,b)!=deck||VerticalStair(a,b)||VHAperture(a,b)||
               Blocked(a+.5f,b+.5f)||Env256MovementSegmentBlocked(x+.5f,y+.5f,a+.5f,b+.5f))continue;
            seen[b][a]=1;q[n++]=b*MAP_WIDTH+a;
        }
    }return 0;
}
int main(void){
    static const int depths[]={11,14,16,19,21,24,26,31};
    const char *profile=getenv("CANITY_DATA_DIR");
    if(!profile||!strstr(profile,"isolated-")||g_hwnd)return 2;
    LoadSettings();resIndex=2;winW=1280;winH=720;renderScaleIndex=0;
    PlatPresentLoadPreference();
    if(!PlatPresentSetMode(PRESENT_CPU_ONLY)||PlatPresentMode()!=PRESENT_CPU_ONLY)return 3;
    InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
    puts("depth,run_seed,requested_map_seed,adopted_floor_seed,room_seed,marker,anomaly,open,closed,safe_cut,route,terminal_a_safe,terminal_b_safe,same_deck,both_reach_same_deck,uses_before,uses_after,reverse,pass");
    int count=0;
    for(int i=0;i<8;i++){
        int d=depths[i];
        unsigned map=390811u+97u*(unsigned)i,run=seed_with(d,END_ANOM_FRACTURE_SPACE,BIT(END_ANOM_LIVING_WALLS),0);
        int generated=run&&floor_start(d,run,map,CANITY_MAPGEN_256_DENSE);
        int anomaly=generated&&Sys256EndlessHasAnomaly(END_ANOM_FRACTURE_SPACE)&&!Sys256EndlessHasAnomaly(END_ANOM_LIVING_WALLS);
        int safeCut=generated;
        for(int y=1;y<MAP_HEIGHT-1;y++)for(int x=1;x<MAP_WIDTH-1;x++)
            if(anomalyOpened[y][x]&&
               (!certified_cut(x,y)||AirReserved(x,y)||VerticalReserved(x,y)||VerticalStair(x,y)||VHAperture(x,y)||
                cellMeta[y][x].roomId||(cellMeta[y][x].flags&CELLFLAG_ROOMWALL)))safeCut=0;
        MapCheck m={0};
        int route=generated&&MapValidateRequiredRoute256(&m)&&SpatialAnchorAllRequiredReachable();
        const EnvSpatialGate*g=Env256SpatialGateState();
        int a=generated&&g->active&&safe_end(g->ax,g->ay),b=generated&&g->active&&safe_end(g->bx,g->by);
        int sameDeck=generated&&g->active&&VHDeck((int)g->ax,(int)g->ay)==VHDeck((int)g->bx,(int)g->by);
        int bothReach=generated&&g->active&&same_deck_reachable(g->ax,g->ay)&&same_deck_reachable(g->bx,g->by);
        NeutralReset();parasite.active=0;
        float before=-1,after=-1;
        int cast=generated&&gate_probe(&before,&after);
        int reverse=0;
        if(cast){
            for(int t=0;t<125;t++)Env256Tick(.1f);
            char why[96];posX=g->bx;posY=g->by;
            if(Env256SpatialGateTrigger(posX,posY,why,sizeof why)){
                for(int t=0;t<13;t++)Env256Tick(.1f);
                reverse=Dist2(posX,posY,g->ax,g->ay)<.001f&&g->usesLeft==(int)after-1;
            }
        }
        int marker=VerticalCapture(1,posX,posY).generation;
        int ok=generated&&marker==4&&anomaly&&topOpen>0&&!topClosed&&safeCut&&route&&a&&b&&sameDeck&&bothReach&&cast&&reverse;
        printf("%d,%u,%u,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%.0f,%.0f,%d,%d\n",
            d,run,map,g_c256.floorSeed256,roomSeedUsed,marker,anomaly,topOpen,topClosed,safeCut,route,a,b,sameDeck,bothReach,before,after,reverse,ok);
        fflush(stdout);count+=ok;
    }
    ShutdownWorkers();
    fprintf(stderr,"Fresh fracture seeds: %d/8 actual map + double-cast, no original seed provenance\n",count);
    return count!=8;
}
