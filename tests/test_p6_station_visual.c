/* Actual CPU and D3D11 raster from known door plane, no game-window or user
 * save mutation. Pose staging documents distance/angle/state; gameplay path
 * remains covered independently by test_p6_station.c. */
#include "rc4_room_walk_helpers.h"
#include "airlock.h"
#include "volume.h"
#include "warden.h"
static void smallCapture(const char *name){
    RenderFrame();FILE *p=fopen(name,"wb");if(!p)exit(8);
    int w=480,h=270;fprintf(p,"P6\n%d %d\n255\n",w,h);
    for(int y=0;y<h;y++)for(int x=0;x<w;x++){
        unsigned c=pixels[(size_t)(y*renderH/h)*renderW+x*renderW/w];
        fputc(c>>16&255,p);fputc(c>>8&255,p);fputc(c&255,p);
    }fclose(p);
}
static unsigned long long imageHash(void){
    unsigned long long h=1469598103934665603ULL;
    for(int i=0;i<renderW*renderH;i++){h^=pixels[i];h*=1099511628211ULL;}return h;
}
int main(int argc,char **argv){
    if(argc!=2||!getenv("CANITY_DATA_DIR")||g_hwnd)return 2;
    (void)aim;(void)capture;int gpu=atoi(argv[1]);
    winW=1280;winH=720;resIndex=RES_AUTO;renderScaleIndex=0;g_lang=LANG_EN;
    rng_world_seed(31);RunRngSeed(31);PlatPresentLoadPreference();InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
    Config256SetSeedOverride(1,290019);LoopQueueStart(START_NORMAL,0);StartGame();
    if(!runInProgress||!AirP6External())return 3;
    for(int t=0;t<60;t++){Render3D();if(gpu!=1||UiFieldCombine())break;Sleep(8);}
    if(UiFieldCombine()!=(gpu==1)||(gpu==2?VolumeActive():!VolumeActive()))return 4;
    AirDoor door;if(!AirGetDoor(0,&door)||door.nx!=1)return 5;
    for(int i=0;i<MON_HUNTER_MAX;i++)monHunters[i].active=0;
    for(int i=0;i<LIGHTBEAST_MAX;i++)lightBeasts[i].active=0;
    WardenReset();flashlightOn=1;
    FILE *log=fopen("pose.csv","w");if(!log)return 6;
    fputs("phase,distance,angle,opening,occupied,hash,width,height,combine\n",log);
    float ds[]={.30f,1.f,1.97f};int angs[]={0,30,-30,60,-60};
    int checked=0,blocked=0;unsigned long long centre[5]={0};
    for(int phase=0;phase<5;phase++)for(int d=0;d<3;d++)for(int a=0;a<5;a++){
        float rad=angs[a]*.01745329252f;
        if(phase<3){
            air.phase=AIR_OUT;breakerOpen=phase>0;air.time=phase==0?0:phase==1?.46f:.92f;
            posX=door.x-ds[d];posY=door.y;dirX=cosf(rad);dirY=sinf(rad);
            if(Blocked(posX,posY)){blocked++;continue;}
        }else{
            air.phase=phase==3?AIR_SEAL:AIR_PRESSURE;air.level=currentLevel;air.time=phase==3?.4f:.2f;
            posX=exitX;posY=exitY;air.x=1.f+ds[d];air.y=2.5f;dirX=-cosf(rad);dirY=sinf(rad);
        }
        ApplyFov();Render3D();unsigned long long hash=imageHash();
        fprintf(log,"%d,%.2f,%d,%.3f,%d,%llx,%d,%d,%d\n",phase,ds[d],angs[a],AirEntryOpening(),AirThreatCount(),hash,renderW,renderH,UiFieldCombine());fflush(log);
        if(d==1&&a==0)centre[phase]=hash;
        if(a==0||((a==1||a==3)&&d==0)){
            char name[64];snprintf(name,sizeof name,"door%d_d%d_a%d.ppm",phase,d,angs[a]);smallCapture(name);
        }
        checked++;
    }
    fclose(log);ShutdownWorkers();
    printf("P6 exterior door poses CPU/GPU=%d samples=%d blocked=%d; hashes %llx %llx %llx %llx %llx\n",gpu,checked,blocked,centre[0],centre[1],centre[2],centre[3],centre[4]);
    return checked<60||!centre[0]||centre[0]==centre[1]||centre[1]==centre[2]||centre[3]==centre[4];
}
