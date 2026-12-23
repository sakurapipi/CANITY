/* Architecture-only offscreen acceptance: same synthetic legal corridor, same
 * projection on the native CPU and D3D11. No game-window focus, user preferences
 * or saves. CANITY_WALL_BASELINE compiles the exact same fixture against old art. */
#ifndef CANITY_WALL_SOURCE
#define CANITY_WALL_SOURCE "../src/render.c"
#endif
#include CANITY_WALL_SOURCE
#include "map_topology.h"
#define main existingVolumeProbeMain
#include "test_volume_native.c"
#undef main
static uint32_t digest(const void *data,size_t byteCount){
    const unsigned char *p=data;uint32_t h=2166136261u;
    for(size_t i=0;i<byteCount;++i)h=(h^p[i])*16777619u;
    return h;
}
#ifndef CANITY_WALL_BASELINE
static unsigned frameHash(void){return digest(pixels,sizeof(*pixels)*(size_t)renderW*renderH);}
#endif
static void pose(float x,float y,float dx,float dy){
    posX=x;posY=y;float length=sqrtf(dx*dx+dy*dy);dirX=dx/length;dirY=dy/length;ApplyFov();
    camera3=(VolView){.eye={x,y,.66f,7},.lens={dirX,dirY,1,0},.tone={1.27f,1.27f*renderW/renderH,1,1},.haze={.036f,.045f,.055f,.048f}};
}
static void begin(void){vertCount=0;sceneFailed=0;sceneActive=1;}
static int draw(int cpu){
    if(cpu)return software3();
    ensureWear3();
    return PlatVolumeDraw(verts,vertCount,&camera3,&wearAtlas3[0][0][0][0],s_wallAtlasGeneration,pixels,renderW,renderH)
        && PlatGpuWallDisposition()==PLAT_GPU_WALL_DISP_VOLUME;
}
#ifndef CANITY_WALL_BASELINE
static int surfaceExtents(void){
    for(unsigned seed=0;seed<256;++seed)for(int family=0;family<7;++family){
        begin();wallFinish3(v3(17,16,0),v3(17,17,0),1.46f,family*3,seed);
        CHECK(!sceneFailed && vertCount>=6 && vertCount<=180);
        for(int j=0;j<vertCount;j++){
            V3 p=verts[j].p;
            CHECK(p.x>16.982f&&p.x<17.14f&&p.y>=15.9999f&&p.y<=17.0001f&&p.z>=-.0001f&&p.z<=1.4601f);
        }
    }
    return 0;
}
static int sealed(int cpu){
    /* Place the actual camera squarely in front of the deepest ledge. A lamp
       in the adjacent SOLID cell must not leak through a decorative hole;
       removing the face (a legal opening) must make the lamp visible. */
    unsigned seed=1;
    while(seed%100u<88)++seed;
    float U=.34f+.32f*wallNoise3(seed,1),V=.30f+.40f*wallNoise3(seed,2);
    pose(16.3f,16+U,1,0);camera3.eye[2]=V*1.46f;
    begin();wallFinish3(v3(17,16,0),v3(17,17,0),1.46f,0,seed);
    int faces=vertCount;float depth=0;
    for(int j=0;j<faces;j++){
        V3 p=verts[j].p;
        CHECK(p.x>=16.9999f && p.x<17.14f && p.y>=16.f && p.y<=17.0f && p.z>=0 && p.z<=1.46f);
        depth=fmaxf(depth,p.x-17);
    }
    CHECK(depth>.07f && faces<=180);
    CHECK(draw(cpu));unsigned bare=frameHash();
    slab3(v3(17.30f,16+U,V*1.46f),.045f,.25f,.25f,0xffee29,VOL_LAMP);
    CHECK(draw(cpu));CHECK(frameHash()==bare);
    memmove(verts,verts+faces,(size_t)(vertCount-faces)*sizeof *verts);vertCount-=faces;
    CHECK(draw(cpu));CHECK(frameHash()!=bare);
    return 0;
}
#endif
static int matrix(const char* name,int cpu,int fam,int view){
    themeId=fam;
    if(!view)pose(13.90f,16.37f,1,.47f);
    else pose(21.78f,16.10f,.77f,.76f);
    begin();architecture3();CHECK(!sceneFailed&&vertCount>0);
    unsigned geometry=digest(verts,sizeof *verts*(size_t)vertCount);
    static unsigned comparison[7][2];if(!cpu)comparison[fam][view]=geometry;else CHECK(geometry==comparison[fam][view]);
    CHECK(draw(cpu));
    char file[100];snprintf(file,sizeof file,"%s-%s-%d.ppm",name,view?"corner":"corridor",fam);
    unsigned hash=capture(file);printf("%s tris=%d mesh=%08x image=%08x\n",file,vertCount/3,geometry,hash);
    if(fam==0&&!view){
        double start=PlatNow();
        for(int i=0;i<100;++i){begin();architecture3();}
        double build=(PlatNow()-start)*10;
        /* Warm scratch/shadow and drivers before measuring. Timing is advisory. */
        for(int i=0;i<4;++i)CHECK(draw(cpu));
        double timings[15];
        for(int i=0;i<15;i++){start=PlatNow();CHECK(draw(cpu));timings[i]=(PlatNow()-start)*1000;}
        for(int i=0;i<15;i++)for(int j=i+1;j<15;j++)if(timings[j]<timings[i]){double tmp=timings[j];timings[j]=timings[i];timings[i]=tmp;}
        printf("%s fixture median=%.3fms p90=%.3fms mesh_build_mean=%.3fms\n",name,timings[7],timings[13],build);
    }
    return 0;
}
int main(void){
    CHECK(getenv("CANITY_DATA_DIR")&&strstr(getenv("CANITY_DATA_DIR"),"depth-test"));
    setvbuf(stdout,NULL,_IONBF,0);isFullscreen=1;resIndex=2;winW=1280;winH=720;
    srand(253);RunRngSeed(253);PlatPresentLoadPreference();InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
    LoopQueueStart(START_NORMAL,0);StartGame();
    renderW=640;renderH=400;storyMaterialActive=storyFloorTrailActive=0;levelEvent=-1;CellMetaReset();
    for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++)worldMap[y][x]=1;
    for(int y=15;y<=17;y++)for(int x=11;x<=24;x++)worldMap[y][x]=0;
    for(int y=16;y<=22;y++)for(int x=20;x<=23;x++)worldMap[y][x]=0;
    const unsigned grid=digest(worldMap,sizeof worldMap),cells=digest(cellMeta,sizeof cellMeta);
    const MapTopology before=MapTopologyMeasure(&worldMap[0][0],MAP_WIDTH,MAP_HEIGHT);
    CHECK(before.walkable>0&&before.walkable==before.reachable);
    GenerateThemeTextures(0);flashlightOn=1;battery=75;g_timeSec=7;vignetteOn=0;
    CHECK(PlatPresentSetMode(PRESENT_GPU_COMBINE));
    pose(13.9f,16.37f,1,.47f);
    for(int n=0;n<100&&PlatGpuWallDisposition()!=PLAT_GPU_WALL_DISP_VOLUME;n++){Render3D();Sleep(12);}
    printf("Native start route=%d disposition=%d\n",PlatGpuWallRoute(),PlatGpuWallDisposition());
    CHECK(PlatGpuWallDisposition()==PLAT_GPU_WALL_DISP_VOLUME);
    for(int i=0;i<2;++i){
        if(i)CHECK(PlatPresentSetMode(PRESENT_CPU_ONLY));
        for(int fam=0;fam<7;fam++)for(int v=0;v<2;v++)CHECK(!matrix(i?"cpu":"d3d11",i,fam,v));
#ifndef CANITY_WALL_BASELINE
        CHECK(!surfaceExtents());CHECK(!sealed(i));
#endif
        MapTopology after=MapTopologyMeasure(&worldMap[0][0],MAP_WIDTH,MAP_HEIGHT);
        CHECK(after.walkable==before.walkable&&after.reachable==before.reachable&&after.deadEnds==before.deadEnds);
        CHECK(grid==digest(worldMap,sizeof worldMap));CHECK(cells==digest(cellMeta,sizeof cellMeta));
    }
    printf("Topology accessible=%d/%d deadEnds=%d\n",before.reachable,before.walkable,before.deadEnds);
    printf("PASS worldMap=%08x cellMeta=%08x; 7 families x 2 views x 2 backends\n",grid,cells);
    ShutdownWorkers();PlatGpuWallShutdown();return 0;
}
