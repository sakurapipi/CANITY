/* The ordinary 80-frame native gallery is lit. This independent view checks all
 * 30 revised models in an unlit corridor on BOTH real paths, farther from the
 * subject and with a turned torso. It does not claim that detail can be read in
 * absolute darkness. The comparison baseline must use exactly the same setup. */
#include "../src/render.c"
#define main originalNativeScene
#include "test_volume_native.c"
#undef main
int main(void){
    CHECK(getenv("CANITY_DATA_DIR") && strstr(getenv("CANITY_DATA_DIR"),"depth-test"));
    isFullscreen=1;resIndex=2;winW=1280;winH=720;renderScaleIndex=0;
    srand(253);rng_world_seed(253);RunRngSeed(253);PlatPresentLoadPreference();
    InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
    LoopQueueStart(START_NORMAL,0);StartGame();CHECK(currentState==STATE_PLAYING);
    flashlightOn=0;battery=75;g_timeSec=7;vignetteOn=0;
    RenderSetLookMode(1);UpdatePitch();
    double deadline=PlatNow()+45;
    while(PlatNow()<deadline && PlatGpuWallDisposition()!=PLAT_GPU_WALL_DISP_VOLUME){Render3D();Sleep(80);}
    printf("presentation=%d route=%d disposition=%d scene=%d lamp=%.2f size=%dx%d vertices=%d failed=%d\n",PlatPresentMode(),PlatGpuWallRoute(),PlatGpuWallDisposition(),VolumeActive(),camera3.tone[2],renderW,renderH,vertCount,sceneFailed);
    CHECK(VolumeActive() && PlatGpuWallDisposition()==PLAT_GPU_WALL_DISP_VOLUME);
    posX=17.5f;posY=17.5f;dirX=1;dirY=0;ApplyFov();
    for(int j=-3;j<=3;j++)for(int i=-2;i<=5;i++)worldMap[17+j][17+i]=abs(j)==3||i==-2||i==5;
    renderW=renderH=400;
    camera3.eye[0]=posX;camera3.eye[1]=posY;camera3.lens[0]=1;camera3.lens[1]=0;
    camera3.tone[0]=camera3.tone[1]=1.60f;
    CHECK(camera3.tone[2]==0);
    for(int cpu=0;cpu<2;cpu++){
        if(cpu)CHECK(PlatPresentSetMode(PRESENT_CPU_ONLY));
        for(int t=0;t<4;t++)for(int m=0;m<10;m++){
            ThreatTierRestore(1,t,0);vertCount=0;camera3.eye[2]=m<7?.62f:.34f;
            architecture3();actor3(m,-1,posX+(m<7?1.75f:1.24f),posY,3.33f,.2f,.21f,1,0);
            CHECK(!sceneFailed);
            if(cpu){CHECK(software3());}else{CHECK(PlatVolumeDraw(verts,vertCount,&camera3,
                &wearAtlas3[0][0][0][0],s_wallAtlasGeneration,pixels,renderW,renderH));}
            char name[48];snprintf(name,sizeof name,"unlit-%d-%d-%d.ppm",cpu,t,m);CHECK(capture(name));
        }
    }
    ShutdownWorkers();PlatGpuWallShutdown();
    puts("PASS 40 unlit corridor specimens x 2 native paths");return 0;
}
