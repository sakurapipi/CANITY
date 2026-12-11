/* Offscreen actor route, not gameplay simulation. No HWND, profile or saves.
   Compile with production objects instead of src/main.c. Optional arg = output
   directory for native snippets of the real 2560x1440 projection. */
#include "common.h"
#include "game.h"
#include "state.h"
#include "player_api.h"
#include "render.h"
#include "sprites.h"
#include "monster_evolution.h"
#include "core_rng.h"
#include <stdint.h>

static const unsigned bg=0x161C25;
static int nearInk(unsigned p) { return p!=bg && ((p>>16)&255)+((p>>8)&255)+(p&255)>79; }
static void fill(void){ for(int p=0;p<renderW*renderH;p++)pixels[p]=bg; }
static uint32_t measure(const char* label,int cx,int base,int* width,int* height) {
    int left=renderW,top=renderH,right=-1,bottom=-1,count=0;uint32_t hash=2166136261u;
    for(int y=0;y<renderH;y++)for(int x=0;x<renderW;x++){
        unsigned p=pixels[(size_t)y*renderW+x];
        if(!nearInk(p))continue;
        if(x<left)left=x;
        if(x>right)right=x;
        if(y<top)top=y;
        if(y>bottom)bottom=y;
        hash=(hash^(p+(unsigned)x*13u+(unsigned)y*769u))*16777619u;count++;
    }
    *width=right-left+1;*height=bottom-top+1;
    printf("POSE %s root %d %d bbox %d %d %d %d count %d hash %08x\n",label,cx,base,left,top,right,bottom,count,hash);
    if(count<40 || bottom>base+1 || abs((left+right)/2-cx)>55)exit(8);
    return hash;
}
static int saveFrame(const char* dir,int i,SpriteBox b) {
    if(!dir)return 1;
    int size=b.height>b.width?b.height:b.width;
    int x0=b.centerX-size/2-4,y0=b.baseY-size-4,dim=size+8;
    if(x0<0 || y0<0 || x0+dim>=renderW || y0+dim>=renderH)return 0;
    char path[1024];snprintf(path,sizeof path,"%s/pose-%02d.ppm",dir,i);
    FILE* f=fopen(path,"wb");if(!f)return 0;fprintf(f,"P6\n%d %d\n255\n",dim,dim);
    for(int y=0;y<dim;y++)for(int x=0;x<dim;x++){
        unsigned p=pixels[(size_t)(y0+y)*renderW+x0+x];
        unsigned char rgb[3]={(unsigned char)(p>>16),(unsigned char)(p>>8),(unsigned char)p};fwrite(rgb,1,3,f);
    }
    return fclose(f)==0;
}
int main(int argc,char**argv){
    winW=2560;winH=1440;resIndex=6;renderScaleIndex=0;
    InitPixels();SpritesInit();
    if(!SpritesReady() || renderW!=2560 || renderH!=1440 || !pixels)return 2;
    posX=8;posY=8;dirX=1;dirY=0;ApplyFov();
    flashlightOn=1;battery=75;smokeDim=1;levelEvent=0;
    memset(worldMap,0,sizeof(worldMap));for(int x=0;x<renderW;x++)zBuffer[x]=100;
    LARGE_INTEGER fq,start,end;QueryPerformanceFrequency(&fq);
    static const struct {const char* label;float d,y,angle,stride,signal,clock;} route[]={
      {"far",4,0,180,0,0,10},{"front-rest",2.3f,0,180,0,0,10},
      {"front-step-L",2.3f,0,180,.52f,0,10},{"front-step-R",2.3f,0,180,1.57f,0,10},
      {"quarter-L",2.3f,0,135,.52f,0,10},{"quarter-R",2.3f,0,225,.52f,0,10},
      {"profile",2.3f,0,90,.52f,0,10},{"windup",2.3f,0,137,.52f,.92f,10},
      {"recovery",2.3f,0,137,.52f,0,10},{"near",1.25f,0,180,2.07f,0,10}
    };
    uint32_t hashes[10];int widths[10],heights[10];int saved=0;
    for(int i=0;i<10;i++){
        fill();
        float x=posX+route[i].d,y=posY+route[i].y;
        evolution.actors[EVO_HUNTER].signal=route[i].signal;
        g_timeSec=route[i].clock;
        SpriteBox b=ProjectSprite(x,y,0,.86f);
        DrawCreatureActor(SPR_MON_HUNTER,x,y,.86f,1,1,route[i].angle*.01745329252f,
             route[i].stride,0,0,1);
        hashes[i]=measure(route[i].label,b.centerX,b.baseY,&widths[i],&heights[i]);
        if(!saveFrame(argc>1?argv[1]:NULL,i,b))return 6;
        saved++;
    }
    if(heights[0]>=heights[1] || heights[1]>=heights[9])return 3;
    if(CreatureReliefEnabled() && (hashes[4]==hashes[5] || hashes[7]==hashes[8] ||
        widths[6]>=widths[1] || hashes[2]==hashes[3]))return 4;
    /* Exact wall-depth gate even for off-centre projection. */
    for(int x=0;x<renderW;x++)zBuffer[x]=1;
    fill();DrawCreatureActor(SPR_MON_HUNTER,posX+2.3f,posY,.86f,1,1,1.7f,.5f,0,0,1);
    for(int p=0;p<renderW*renderH;p++)if(pixels[p]!=bg)return 10;
    for(int x=0;x<renderW;x++)zBuffer[x]=100;
    for(int f=0;f<102;f++){
        QueryPerformanceCounter(&start);
        for(int j=0;j<3;j++){
            float ph=f*.105f+j*.8f,angle=3.14159265f+.78f*sinf(ph);
            DrawCreatureActor(j==0?SPR_MON_HUNTER:j==1?SPR_MON_HUNTER2:SPR_MON_HUNTER3,
                    posX+1.85f+j*.36f,posY+(j-1)*.38f,.86f,1,1,angle,ph,0,0,1);
        }
        QueryPerformanceCounter(&end);
        if(f>=6)printf("SAMPLE %.6f\n",1e3*(end.QuadPart-start.QuadPart)/fq.QuadPart);
    }
    printf("PASS native-art-route %d views %d relief %d raster %dx%d\n",10,saved,CreatureReliefEnabled(),renderW,renderH);
    return 0;
}

