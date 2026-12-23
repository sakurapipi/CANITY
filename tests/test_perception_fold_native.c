/* Noninteractive native render acceptor. Visual-only fixtures keep camera,
   map, light and game state fixed. Also runs against the transcribed parent
   renderer; frame images are genuine CPU/D3D DIB reads, not image filters. */
#include "common.h"
#include "game.h"
#include "state.h"
#include "loop_api.h"
#include "loop_private.h"
#include "world_api.h"
#include "player_api.h"
#include "present_api.h"
#include "plat.h"
#include "render.h"
#include "sprites.h"
#include "core_rng.h"
#include "ui.h"
#include "perception.h"
#include "ui_field_style.h"
#include "room_theme.h"
#include "map_rooms.h"
#define CHK(p) do{if(!(p)){fprintf(stderr,"FAIL %d: %s\n",__LINE__,#p);return 2;}}while(0)
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}
void __wrap_PlatSetCapture(int x){(void)x;}
void __wrap_PlatShowCursor(int x){(void)x;}
static void image(const char* tag,int ratio,int key,int scale) {
    char buf[96];snprintf(buf,sizeof buf,"%s-%03d-%02d.ppm",tag,ratio,key);
    FILE *f=fopen(buf,"wb");if(!f)exit(4);
    fprintf(f,"P6\n%d %d\n255\n",renderW/scale,renderH/scale);
    unsigned char rgb[1280*3];
    for(int y=0;y<renderH;y+=scale){int k=0;
        for(int x=0;x<renderW;x+=scale){unsigned c=pixels[(size_t)y*renderW+x];
            rgb[k++]=(unsigned char)(c>>16);rgb[k++]=(unsigned char)(c>>8);rgb[k++]=(unsigned char)c;}
        fwrite(rgb,1,(size_t)k,f);}
    fclose(f);
}
static unsigned checksum(const void *p0,size_t n){
    const unsigned char *p=p0;unsigned h=2166136261u;
    for(size_t i=0;i<n;i++)h=(h^p[i])*16777619u;
    return h;
}
int main(int ac,char **av){
    CHK(ac==3 && !g_hwnd && getenv("CANITY_DATA_DIR") && strstr(getenv("CANITY_DATA_DIR"),"fold-profile-"));
    int combine=atoi(av[1]),round=atoi(av[2]);const int ratios[]={100,60,45,30,15,5};
    setvbuf(stdout,NULL,_IONBF,0);resIndex=2;renderScaleIndex=0;winW=1280;winH=720;
    srand(253);rng_world_seed(253);RunRngSeed(253);PlatPresentLoadPreference();
    InitPixels();SpritesInit();GenerateThemeTextures(0);BuildShadeTables();InitWorkers();
    LoopQueueStart(START_NORMAL,0);StartGame();CHK(currentState==STATE_PLAYING);
    /* Fixed start room in a genuine generated floor, no AI ticks. Choose an
       oblique view so both vanishing lines and the central landmark are visible. */
    dirX=.9659258f;dirY=.2588190f;ApplyFov();RenderSetLookMode(1);UpdatePitch();
    flashlightOn=1;battery=90;smokeDim=1;showFps=0;g_timeSec=10;
    ULONGLONG deadline=GetTickCount64()+75000u;
    do{ Render3D(); if(!combine||UiFieldCombine())break; Sleep(40); }
    while(GetTickCount64()<deadline);
    fprintf(stderr,"native startup pref=%d route=%d disp=%d volume=%d size=%d/%d hwnd=%p\n",PlatPresentMode(),PlatGpuWallRoute(),PlatGpuWallDisposition(),VolumeActive(),renderW,renderH,(void*)g_hwnd);
    CHK(UiFieldCombine()==combine && renderW==1280 && renderH==720 && !g_hwnd);
    unsigned mh=checksum(worldMap,sizeof worldMap);
    float px=posX,py=posY,dx=dirX,dy=dirY,pr=pitchRatio;
    printf("ROUTE %d/%d %dx%d camera %.3f %.3f map %08x\n",PlatGpuWallRoute(),PlatGpuWallDisposition(),renderW,renderH,px,py,mh);
    LARGE_INTEGER freq,a,b;QueryPerformanceFrequency(&freq);
    for(int i=0;i<6;i++){
        int rr=ratios[i];float r=rr*.01f;vignetteOn=1;sanity=SanityMax()*r;
        CHK(fabsf(RoomThemeSanityRatio(sanity/SanityMax())-r)<.0002f);
        for(int j=0;j<5;j++){
            g_timeSec=40+j*.20;
            /* Settled effect at this true gameplay ratio, static scene and
               same target/clock on each side of the A/B. */
            perception=PerceptionEvaluate(r,g_timeSec);
            Render3D();if(!round)image("world",rr,j,j==0?1:4);
            if(!j && !round){UiShowActionError("Move closer to the calibration station.");RenderFrame();GdiFlush();image("hud",rr,j,2);}
        }
        for(int j=0;j<20;j++){
            g_timeSec=40+.85+j/60.;
            QueryPerformanceCounter(&a);Render3D();QueryPerformanceCounter(&b);
            printf("MS %d %d %.5f\n",rr,j,1000.*(b.QuadPart-a.QuadPart)/freq.QuadPart);
        }
    }
    sanity=SanityMax()*.05f;vignetteOn=0;g_timeSec=100;Render3D();
    CHK(perception.stress==0 && perception.grain==0 && perception.distortion==0);
    unsigned off=checksum(pixels,(size_t)renderW*renderH*4);
    sanity=SanityMax();Render3D();CHK(off==checksum(pixels,(size_t)renderW*renderH*4));
    printf("OFF %08x\n",off);
    /* Low and Minimal keep the old sample pass; literal off immediately
       after an active low sanity frame restores calm without mean-luma tricks. */
    for(int q=1;q<4;q++){
        renderScaleIndex=q;vignetteOn=1;sanity=SanityMax()*.05f;
        g_timeSec=100+q;perception=PerceptionEvaluate(.05f,g_timeSec);Render3D();
        printf("QUALITY %d %08x\n",q,checksum(pixels,(size_t)renderW*renderH*4));
    }
    CHK(posX==px && posY==py && dirX==dx && dirY==dy && pitchRatio==pr && mh==checksum(worldMap,sizeof worldMap) && !g_hwnd);
    ShutdownWorkers();return 0;
}
