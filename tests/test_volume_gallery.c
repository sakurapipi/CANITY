/* Compile in place of render.c to photograph the same runtime paths. */
#include "../src/render.c"
#define main testSceneMain
#include "test_volume_native.c"
#undef main
int main(void){
    CHECK(getenv("CANITY_DATA_DIR")&&strstr(getenv("CANITY_DATA_DIR"),"depth-test"));
    isFullscreen=1;resIndex=2;winW=1280;winH=720;renderScaleIndex=0;
    srand(253);rng_world_seed(253);RunRngSeed(253);
    PlatPresentLoadPreference();
    InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
    LoopQueueStart(START_NORMAL,0);StartGame();
    CHECK(currentState==STATE_PLAYING);
    g_timeSec=7;flashlightOn=1;battery=75;vignetteOn=0;
    RenderSetLookMode(1);UpdatePitch();
    double readyBy=PlatNow()+45.0;
    while(PlatNow()<readyBy && PlatGpuWallDisposition()!=PLAT_GPU_WALL_DISP_VOLUME){
        Render3D();Sleep(80);
    }
    CHECK(VolumeActive()&&PlatGpuWallDisposition()==PLAT_GPU_WALL_DISP_VOLUME);
    posX=17.5f;posY=17.5f;dirX=1;dirY=0;ApplyFov();
    for(int j=-3;j<=3;j++)for(int i=-2;i<=5;i++)worldMap[17+j][17+i]=abs(j)==3||i==-2||i==5;
    renderW=400;renderH=400;
    camera3.eye[0]=posX;camera3.eye[1]=posY;
    camera3.lens[0]=1;camera3.lens[1]=0;
    camera3.tone[0]=camera3.tone[1]=1.60f;
    for(int cpu=0;cpu<=1;cpu++){
        if(cpu)CHECK(PlatPresentSetMode(PRESENT_CPU_ONLY));
        for(int t=0;t<4;t++)for(int model=0;model<10;model++){
            ThreatTierRestore(1,t,0);vertCount=0;
            camera3.eye[2]=model<7?.61f:.32f;
            architecture3();
            actor3(model,-1,posX+(model<7?1.17f:.91f),posY,3.50f,.2f,.21f,1,0);
            CHECK(!sceneFailed);
            if(cpu){CHECK(software3());}
            else {CHECK(PlatVolumeDraw(verts,vertCount,&camera3,&sceneTexture[0][0][0][0],s_wallAtlasGeneration,pixels,renderW,renderH));}
            char file[64];snprintf(file,sizeof file,"actor-%d-%d-%d.ppm",cpu,t,model);
            capture(file);
        }
    }
    ShutdownWorkers();PlatGpuWallShutdown();
    puts("PASS native gallery 40 models x 2 paths");return 0;
}
