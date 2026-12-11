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
    unsigned char row[MAX_SCREEN*3];
    if(dim>MAX_SCREEN){fclose(f);return 0;}
    for(int y=0;y<dim;y++){
        for(int x=0;x<dim;x++){
            unsigned p=pixels[(size_t)(y0+y)*renderW+x0+x];
            row[x*3]=(unsigned char)(p>>16);row[x*3+1]=(unsigned char)(p>>8);row[x*3+2]=(unsigned char)p;
        }
        if(fwrite(row,3,(size_t)dim,f)!=(size_t)dim){fclose(f);return 0;}
    }
    return fclose(f)==0;
}
static int soleDistance(SpriteBox b) {
    int left=b.baseY-b.height/5,right=left;
    for(int y=left;y<=b.baseY;y++)for(int x=b.centerX-60;x<=b.centerX+60;x++)
        if(nearInk(pixels[(size_t)y*renderW+x])){
            if(x<b.centerX && y>left)left=y;
            if(x>b.centerX && y>right)right=y;
        }
    return abs(left-right);
}
static uint32_t gaitFrame(float x,float yy,float heading,int step,int* sole,const char* dir) {
    fill();g_timeSec=40+step/60.0;
    SpriteBox b=ProjectSprite(x,yy,0,.86f);
    DrawTrackedCreature(EVO_HUNTER,SPR_MON_HUNTER,x,yy,.86f,heading,0,0,0,1);
    *sole=soleDistance(b);
    /* The central chest image times the reversal. Comparing complete frame
     * hashes would mistake tiny breath fluctuations for instantaneous turns. */
    uint32_t sum=0,count=0;
    for(int y=b.baseY-b.height*3/5;y<b.baseY-b.height/3;y++)
       for(int px=0;px<128;px++){
           unsigned rgb=pixels[(size_t)y*renderW+b.centerX+px-64];
           if(nearInk(rgb)){sum+=px;count++;}
       }
    if(dir && (step%2==0) && !saveFrame(dir,step+20,b))exit(14);
    return count?sum*100/count:0;
}
static int gaitChecks(const char* dir) {
    int sole,maxSole=0,settled=0,jump=0;
    uint32_t last=0;float x=posX+2.44f;
    evolution.actors[EVO_HUNTER].signal=0;
    for(int i=0;i<154;i++){
        /* Straight approach, realistic simulation cadence; rendered at 60 Hz.
         * Hold in contact, then reverse away; include a two-frame frame skip. */
        if(i<=46 && !(i&1))x-=.019f;
        if(i>94 && i<130 && !(i&1))x+=.021f;
        uint32_t centroid=gaitFrame(x,posY, i<95?3.14159265f:0,i,&sole,dir);
        if(i>12&&i<50&&sole>maxSole)maxSole=sole;
        if(i>=74&&i<=94&&sole>settled)settled=sole;
        if(i>=95 && i<107){int change=abs((int)centroid-(int)last);if(change>jump)jump=change;}
        last=centroid;
    }
    /* The visible alternation of planted/lifted candidates must settle
     * after stopping; no continually running feet at player contact. */
    printf("GAIT max-step %d px settled %d px max-turn-step %.2f px\n",maxSole,settled,jump/100.f);
    return maxSole>=7 && settled<=2 && jump<1200;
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
    if(CreatureReliefMode()>=2 && !gaitChecks(argc>1?argv[1]:NULL))return 12;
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
    printf("CREATURE MODE %d\n",CreatureReliefMode());
    return 0;
}
