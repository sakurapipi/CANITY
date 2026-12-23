/* Isolated, offscreen BOTH-renderer art fixture. Includes real geometry and raster;
   no game window, input, production profile or game-rule change. This is NOT
   a human campaign playthrough. See ArtSource/README.md native gallery link flags. */
#include "../src/render.c"
#define main existingNativeProbeMain
#include "test_volume_native.c"
#undef main
static unsigned backendGeometry[13];
static int geometryFrames[2];
static unsigned handMesh[2];
static int sample3(const char *label,int scene,int family,int light,int cpu,unsigned *result){
    themeId=family;sceneFailed=0;vertCount=0;sceneActive=1;
    flashlightOn=light;battery=75;clock3=7;
    camera3=(VolView){.eye={posX,posY,.61f,7},.lens={dirX,dirY,1,0},.tone={1.34f,1.34f*renderW/renderH,light,1},.haze={.036f,.057f,.072f,.068f}};
    architecture3();
    float X=posX+1.64f*dirX,Y=posY+1.64f*dirY;
    if(scene==0||scene==1){
        case3(X+.54f*dirY,Y-.54f*dirX,0,scene==1,0,0xb4ad90);
        shelter3(X-.54f*dirY,Y+.54f*dirX,family);
    }else if(scene==2){
#ifdef CANITY_WORLD_BASELINE
        device3(X,Y,.94f,1,0xff6a32);
#else
        switchboard3(X,Y,0);
#endif
        gate3(X-.75f*dirY,Y+.75f*dirX,0,1,0xdf5040);
    }else if(scene==3){
        hands3();
    }else{
        for(int i=0;i<5;i++)
            item3(i,v3(X-dirY*(-.72f+.36f*i),Y+dirX*(-.72f+.36f*i),.52f),.154f,0);
    }
    CHECK(!sceneFailed&&vertCount>0);
    int slot=geometryFrames[cpu]++;
    CHECK(slot>=0&&slot<13);
    unsigned fingerprint=2166136261u;const unsigned char *bytes=(const unsigned char *)verts;
    for(size_t j=0;j<(size_t)vertCount*sizeof *verts;j++)fingerprint=(fingerprint^bytes[j])*16777619u;
    if(!cpu)backendGeometry[slot]=fingerprint;
    else if(!getenv("CANITY_WORLD_CPU_ONLY"))CHECK(fingerprint==backendGeometry[slot]);
#ifndef CANITY_WORLD_BASELINE
    if(scene==3){
        for(int j=0;j<vertCount;j++)CHECK(verts[j].mat!=VOL_HAND_LIT);
        if(light)handMesh[cpu]=fingerprint;else CHECK(handMesh[cpu]==fingerprint);
    }
#else
    (void)handMesh;
#endif
    if(cpu){CHECK(software3());}else{
#ifdef CANITY_WORLD_BASELINE
        unsigned *tex=&sceneTexture[0][0][0][0];
#else
        ensureWear3();unsigned *tex=&wearAtlas3[0][0][0][0];
#endif
        CHECK(PlatVolumeDraw(verts,vertCount,&camera3,tex,s_wallAtlasGeneration,pixels,renderW,renderH));
        CHECK(PlatGpuWallDisposition()==PLAT_GPU_WALL_DISP_VOLUME);
    }

    char file[80];snprintf(file,sizeof file,"%s-%s.ppm",cpu?"CPU":"Combine",label);
    *result=capture(file);printf("%s vertices=%d frame=%08x\n",file,vertCount,*result);
    return 0;
}
int main(void){
    CHECK(getenv("CANITY_DATA_DIR")&&strstr(getenv("CANITY_DATA_DIR"),"depth-test"));
    setvbuf(stdout,NULL,_IONBF,0);
    isFullscreen=1;resIndex=2;winW=1280;winH=720;renderScaleIndex=0;
    srand(253);rng_world_seed(253);RunRngSeed(253);
    PlatPresentLoadPreference();InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
    LoopQueueStart(START_NORMAL,0);StartGame();CHECK(currentState==STATE_PLAYING);
    flashlightOn=1;battery=75;vignetteOn=0;g_timeSec=7;
    int cpuOnly=getenv("CANITY_WORLD_CPU_ONLY")!=NULL;
    if(!cpuOnly){
        for(int i=0;i<60&&PlatGpuWallDisposition()!=PLAT_GPU_WALL_DISP_VOLUME;i++){Render3D();Sleep(8);}
        CHECK(PlatGpuWallDisposition()==PLAT_GPU_WALL_DISP_VOLUME);
    }
    /* Controlled narrow bay. No switches on game state outside this synthetic process. */
    for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++)worldMap[y][x]=1;
    for(int y=15;y<20;y++)for(int x=16;x<22;x++)worldMap[y][x]=0;
    CellMetaReset();posX=16.5f;posY=16.5f;dirX=.70710678f;dirY=.70710678f;ApplyFov();hiddenIn=-1;throwSelected=0;
    renderW=720;renderH=450;storyFloorTrailActive=storyMaterialActive=0;
    for(int cpu=cpuOnly?1:0;cpu<2;cpu++){
        if(cpu)CHECK(PlatPresentSetMode(PRESENT_CPU_ONLY));
        unsigned a,b,c,d;
        for(int t=0;t<7;t++){
            char label[24];snprintf(label,sizeof label,"family-%d",t);
            CHECK(!sample3(label,0,t,1,cpu,&a));
        }
        CHECK(!sample3("closed",0,3,1,cpu,&a));CHECK(!sample3("open",1,3,1,cpu,&b));CHECK(a!=b);
        CHECK(!sample3("switchboard",2,1,1,cpu,&c));
        CHECK(!sample3("tools",4,2,1,cpu,&c));
        CHECK(!sample3("hands-light",3,1,1,cpu,&c));CHECK(!sample3("hands-off",3,1,0,cpu,&d));CHECK(c!=d);
    }
    CHECK(geometryFrames[1]==13 && (cpuOnly||geometryFrames[0]==13));
    ShutdownWorkers();PlatGpuWallShutdown();
    puts("PASS: 7 case/shelter themes, hinge, switchboard, five tool outlines, lit/dark hand");return 0;
}
