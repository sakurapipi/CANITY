/* Native integration: identical two architectural fixtures across seven materials;
 * additionally two real player-height views on an unmodified generated floor of
 * each archetype. CPU uses actual software renderer; GPU must receipt VOLUME. */
#ifndef CANITY_ENV_RENDER_SOURCE
#define CANITY_ENV_RENDER_SOURCE "../src/render.c"
#endif
#include CANITY_ENV_RENDER_SOURCE
#define main priorVolumeTest
#include "test_volume_native.c"
#undef main
#include "room_theme.h"
#include "room_archetype.h"
#include "map_topology.h"
static unsigned sum32(const void *p,size_t n){const unsigned char *a=p;unsigned h=2166136261u;while(n--)h=(h^*a++)*16777619u;return h;}
static void focus(float X,float Y,float dx,float dy){
    posX=X;posY=Y;float m=sqrtf(dx*dx+dy*dy);dirX=dx/m;dirY=dy/m;pitchRatio=0;ApplyFov();
}
static int route(int cpu){
    int desired=cpu?PRESENT_CPU_ONLY:PRESENT_GPU_COMBINE;
    if(PlatPresentMode()!=desired)CHECK(PlatPresentSetMode(desired));
    if(!cpu&&PlatGpuWallDisposition()!=PLAT_GPU_WALL_DISP_VOLUME){
        /* Reopening after CPU deliberately creates the hardware device
         * asynchronously. Do not claim a READY receipt until it finishes. */
        double timeout=PlatNow()+30;
        do{Render3D();if(PlatGpuWallDisposition()==PLAT_GPU_WALL_DISP_VOLUME)break;
           if(PlatGpuWallRoute()==PLAT_GPU_WALL_FALLBACK)break;
           Sleep(20);
        }while(PlatNow()<timeout);
        printf("warm mode=%d wanted=%d route=%d pass=%d scene=%d triangles=%d failure=%d\n",
               PlatPresentMode(),PlatGpuWallWanted(),PlatGpuWallRoute(),PlatGpuWallDisposition(),VolumeActive(),vertCount/3,sceneFailed);
        CHECK(PlatGpuWallDisposition()==PLAT_GPU_WALL_DISP_VOLUME);
    }
    return 0;
}
static unsigned gridHash(void){return sum32(worldMap,sizeof worldMap);}
static unsigned cellHash(void){return sum32(cellMeta,sizeof cellMeta);}
static int directFrame(int cpu){
    if(cpu)return software3();
    ensureWear3();return PlatVolumeDraw(verts,vertCount,&camera3,&wearAtlas3[0][0][0][0],s_wallAtlasGeneration,pixels,renderW,renderH)
        &&PlatGpuWallDisposition()==PLAT_GPU_WALL_DISP_VOLUME;
}
#include "environment_finish_probe.inc"
static void stableRoom(void){
    CellMetaReset();for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++)worldMap[y][x]=1;
    for(int y=15;y<=17;y++)for(int x=11;x<=24;x++)worldMap[y][x]=0;
    for(int y=16;y<=22;y++)for(int x=20;x<=23;x++)worldMap[y][x]=0;
    levelEvent=-1;storyMaterialActive=storyFloorTrailActive=0;flashlightOn=1;battery=75;g_timeSec=7;vignetteOn=0;
}
static int paired(int t,int view,int cpu){
    GenerateThemeTextures(t);
    if(view==0)focus(13.90f,16.37f,1,.47f);else focus(21.78f,16.10f,.77f,.76f);
    camera3=(VolView){.eye={posX,posY,.66f,7},.lens={dirX,dirY,1,0},.tone={1.27f,1.27f*renderW/renderH,1,1},.haze={.036f,.045f,.055f,.048f}};
    unsigned g=gridHash(),c=cellHash();static unsigned geom[7][2];
    {
        sceneFailed=0;vertCount=0;sceneActive=1;architecture3();CHECK(!sceneFailed);
        unsigned mesh=sum32(verts,(size_t)vertCount*sizeof *verts);
        if(cpu)CHECK(mesh==geom[t][view]);else geom[t][view]=mesh;
        for(int warm=0;warm<3;warm++)CHECK(directFrame(cpu));
        double delta[7];for(int k=0;k<7;k++){double a=PlatNow();CHECK(directFrame(cpu));delta[k]=1000*(PlatNow()-a);}
        for(int i=0;i<7;i++)for(int j=i+1;j<7;j++)if(delta[j]<delta[i]){double a=delta[i];delta[i]=delta[j];delta[j]=a;}
        char file[72];snprintf(file,sizeof file,"fixed-%d-%s-%s.ppm",t,view?"corner":"corridor",cpu?"cpu":"gpu");
        printf("fixed %d %d %s tris=%d ms=%.4f hash=%08x mesh=%08x\n",t,view,cpu?"cpu":"gpu",vertCount/3,delta[3],capture(file),mesh);
        CHECK(g==gridHash()&&c==cellHash());
    }return 0;
}
static int roomPose(int room){
    float best=-1,X=0,Y=0,U=0,V=0;
    for(int y=1;y<MAP_HEIGHT-1;y++)for(int x=1;x<MAP_WIDTH-1;x++){
        if(worldMap[y][x]||!!cellMeta[y][x].roomId!=room)continue;
        if(room){
            float dx=roomTheme.landmarkX-(x+.5f),dy=roomTheme.landmarkY-(y+.5f);
            float d=sqrtf(dx*dx+dy*dy);
            if(d<1||!HasLOS(x+.5f,y+.5f,roomTheme.landmarkX,roomTheme.landmarkY))continue;
            float score=8-fabsf(4.2f-d)+.20f*(dx*dy<0);
            if(score>best){best=score;X=x+.5f;Y=y+.5f;U=dx;V=dy;}
        }else{
            int ax[4]={1,0,-1,0},ay[4]={0,1,0,-1};
            for(int k=0;k<4;k++){
                int n=0;
                while(n<9){int dx=x+ax[k]*(n+1),dy=y+ay[k]*(n+1);if(dx<1||dy<1||dx>=MAP_WIDTH-1||dy>=MAP_HEIGHT-1||worldMap[dy][dx]||cellMeta[dy][dx].roomId)break;n++;}
                if(n<2)continue;
                float score=n+.25f*(worldMap[y+ax[k]][x+ay[k]]>0)+.03f*((x+y)&3);
                if(score>best){best=score;X=x+.5f;Y=y+.5f;U=ax[k]-.15f*ay[k];V=ay[k]+.15f*ax[k];}
            }
        }
    }
    CHECK(best>=0);focus(X,Y,U,V);return 0;
}
static int maps(int cpu){
    static unsigned mapProof[4][7],cellProof[4][7];
    int seen=0;
    for(int variant=0;variant<4;variant++)for(int lv=1;lv<=7;lv++){
        unsigned seed=2530+variant*77+lv;
        srand(seed);rng_world_seed(seed);RunRngSeed(seed);currentLevel=lv;GenerateLevel();
        int t=RoomThemeMaterialForFloor(lv),ident=RoomThemeForMaterial(t);
        CHECK(ident==lv-1&&themeId==t&&roomTheme.theme==ident&&roomTheme.active);
        CHECK(SceneMaterialAt((int)roomTheme.landmarkX,(int)roomTheme.landmarkY)==t);
        unsigned grid=gridHash(),cells=cellHash();MapTopology topo=MapTopologyMeasure(&worldMap[0][0],MAP_WIDTH,MAP_HEIGHT);
        CHECK(topo.walkable>0&&topo.walkable==topo.reachable);
        if(cpu){CHECK(grid==mapProof[variant][lv-1]);CHECK(cells==cellProof[variant][lv-1]);}
        else {mapProof[variant][lv-1]=grid;cellProof[variant][lv-1]=cells;}
        if(!cpu)printf("grid %d %d %d %08x %08x %d %d\n",variant,lv,t,grid,cells,topo.walkable,topo.deadEnds);
        seen|=1<<t;if(variant)continue;
        g_timeSec=7;flashlightOn=1;battery=75;vignetteOn=0;
        for(int room=0;room<2;room++){
            CHECK(!roomPose(room));CHECK(!worldMap[(int)posY][(int)posX]);
            CHECK(!!cellMeta[(int)posY][(int)posX].roomId==room);
            {
                Render3D();
                CHECK(VolumeActive());CHECK(cpu||PlatGpuWallDisposition()==PLAT_GPU_WALL_DISP_VOLUME);
                char file[72];snprintf(file,sizeof file,"play-%d-%s-%s.ppm",t,room?"room":"hall",cpu?"cpu":"gpu");
                printf("play %d %d %s X%.3f Y%.3f yaw%.4f grid=%08x hash=%08x\n",t,room,cpu?"cpu":"gpu",posX,posY,atan2f(dirY,dirX),grid,capture(file));
            }
            CHECK(grid==gridHash()&&cells==cellHash());
        }
    }CHECK(seen==127);return 0;
}
int main(void){
    CHECK(getenv("CANITY_DATA_DIR")&&strstr(getenv("CANITY_DATA_DIR"),"depth-test"));
    setvbuf(stdout,0,_IONBF,0);isFullscreen=1;resIndex=2;winW=1280;winH=720;renderScaleIndex=0;
    srand(253);rng_world_seed(253);RunRngSeed(253);PlatPresentLoadPreference();
    InitPixels();SpritesInit();BuildShadeTables();InitWorkers();LoopQueueStart(START_NORMAL,0);StartGame();
    renderW=640;renderH=400;g_timeSec=7;flashlightOn=1;battery=75;vignetteOn=0;RenderSetLookMode(1);UpdatePitch();
    printf("start state=%d volume-asset=%d\n",currentState,load3());CHECK(!route(0));
    printf("active=%d mode=%d route=%d disposition=%d\n",VolumeActive(),PlatPresentMode(),PlatGpuWallRoute(),PlatGpuWallDisposition());
    CHECK(VolumeActive()&&PlatGpuWallDisposition()==PLAT_GPU_WALL_DISP_VOLUME);
    for(int cpu=0;cpu<2;cpu++){
        CHECK(!route(cpu));stableRoom();for(int t=0;t<7;t++)for(int v=0;v<2;v++)CHECK(!paired(t,v,cpu));
        CHECK(!inspectScars(cpu));CHECK(!maps(cpu));
    }
    ShutdownWorkers();PlatGpuWallShutdown();puts("PASS seven family surfaces; 28 layouts; 56 native views");return 0;
}
