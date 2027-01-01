/* A camera-route fixture, never a gameplay or FPS benchmark. Deliberately fix
 * the simulation clock across the round trip, to separate view-dependent
 * geometry/texture motion from animated NPCs, torch oscillation and fog. */
#include "rc4_room_walk_helpers.h"
#include "airlock.h"
#include "volume.h"
static unsigned *fb0;
static void ppm(int i){
    char name[48];snprintf(name,sizeof name,"station-%02d.ppm",i);
    FILE *fp=fopen(name,"wb");if(!fp)exit(8);fprintf(fp,"P6\n%d %d\n255\n",renderW,renderH);
    unsigned char *row=malloc(3*(size_t)renderW);if(!row)exit(8);
    for(int y=0;y<renderH;y++){for(int x=0;x<renderW;x++){
        unsigned c=pixels[y*renderW+x];row[x*3]=c>>16;row[x*3+1]=c>>8;row[x*3+2]=c;}
        fwrite(row,3,renderW,fp);}free(row);fclose(fp);
}
/* Continuous recording: real W/S/A/D input goes through cabin movement and
 * collision. Turns use a deterministic mouse-look trace; no game pose is
 * assigned between frames. 30Hz sampling is intentional, NOT measured FPS. */
static int motionClip(void){
    const int w=480,h=270;unsigned char *out=malloc((size_t)w*h*3);if(!out)return 0;
    FILE *f=fopen("station-controls.rgb","wb");if(!f){free(out);return 0;}
    const float home=air.x,homeY=air.y;
    float maxWalk=0,maxSide=0;
    for(int i=0;i<108;i++){
        keys[g_bindings[ACT_MOVE_FWD]]=i>=6&&i<22;keys[g_bindings[ACT_MOVE_BACK]]=i>=22&&i<38;
        keys[g_bindings[ACT_MOVE_RIGHT]]=i>=38&&i<50;keys[g_bindings[ACT_MOVE_LEFT]]=i>=50&&i<62;
        float ang=.215f+(i<64?0:i<77?(i-64)*3.0f/13.f:i<84?3.f:i<97?(97-i)*3.f/13.f:0);
        dirX=cosf(ang);dirY=sinf(ang);ApplyFov();AirTick(1.f/30.f);Render3D();
        maxWalk=fmaxf(maxWalk,fabsf(air.x-home));maxSide=fmaxf(maxSide,fabsf(air.y-homeY));
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            unsigned c=pixels[(y*renderH/h)*renderW+(x*renderW/w)];int k=(y*w+x)*3;
            out[k]=c>>16;out[k+1]=c>>8;out[k+2]=c;
        }
        if(fwrite(out,3,(size_t)w*h,f)!=(size_t)w*h){fclose(f);free(out);return 0;}
    }
    fclose(f);free(out);
    printf("T09 CONTINUOUS real-cabin-input samples=108x30Hz spanX=%.3f spanY=%.3f capture=%dx%d final offset=(%.4f,%.4f)\n",
        maxWalk,maxSide,w,h,air.x-home,air.y-homeY);
    return maxWalk>.35f&&maxSide>.22f;
}
int main(int argc,char **argv){
    (void)capture;(void)aim;
    if(argc!=2||!getenv("CANITY_DATA_DIR")||g_hwnd)return 2;
    int gpu=atoi(argv[1]);
    winW=1280;winH=720;resIndex=RES_AUTO;for(int i=0;i<RES_COUNT;i++)if(resolutions[i][0]==winW&&resolutions[i][1]==winH)resIndex=i;
    renderScaleIndex=0;g_lang=LANG_EN;rng_world_seed(31);RunRngSeed(31);PlatPresentLoadPreference();
    InitPixels();SpritesInit();BuildShadeTables();InitWorkers();LoopQueueStart(START_NORMAL,0);StartGame();
    if(currentState!=STATE_PLAYING||LoopRunReplacementPending())return 3;
    for(int t=0;t<80;t++){Render3D();if(!gpu||UiFieldCombine())break;Sleep(8);}
    if(UiFieldCombine()!=gpu || !VolumeActive())return 4;
    posX=exitX;posY=exitY;AirEnter();air.x=3.32f;air.y=2.36f;dirX=.98f;dirY=.20f;ApplyFov();
    if(!air.phase)return 5;
    Render3D();Sleep(450);size_t n=(size_t)renderW*renderH;fb0=malloc(sizeof *fb0*n);if(!fb0)return 7;
    const float pts[][3]={{3.32f,2.36f,.215f},{3.6f,2.36f,.215f},{3.90f,2.36f,.215f},{3.90f,2.60f,.215f},{3.90f,2.85f,.215f},{3.72f,2.85f,1.3f},{3.48f,2.65f,2.7f},{3.32f,2.36f,3.35f},{3.32f,2.36f,1.4f},{3.32f,2.36f,.215f}};
    for(int i=0;i<10;i++){
        air.x=pts[i][0];air.y=pts[i][1];dirX=cosf(pts[i][2]);dirY=sinf(pts[i][2]);ApplyFov();Render3D();ppm(i);
        if(!i)memcpy(fb0,pixels,n*sizeof *fb0);
    }
    unsigned diff=0;for(int y=renderH/5;y<renderH*4/5;y++)for(int x=renderW/6;x<renderW*5/6;x++){
        int k=y*renderW+x;unsigned a=fb0[k],b=pixels[k];
        if(abs((int)(a&255)-(int)(b&255))>3||abs((int)(a>>8&255)-(int)(b>>8&255))>3||abs((int)(a>>16&255)-(int)(b>>16&255))>3)++diff;
    }
    free(fb0);
    printf("T09 CAMERA ROUTE backend=%s CPU=%d trueCombine=%d raster=%dx%d poses=10 return_center_RGBdelta_gt3=%u\n",gpu?"D3D11":"CPU",!gpu,UiFieldCombine(),renderW,renderH,diff);
    int ok=motionClip();ShutdownWorkers();return diff>n/400?9:ok?0:10;
}
