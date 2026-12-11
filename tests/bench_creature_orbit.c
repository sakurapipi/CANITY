/* Native offscreen 2K camera orbit. No WinMain, profile or save reads. */
#include "common.h"
#include "game.h"
#include "state.h"
#include "player_api.h"
#include "render.h"
#include "sprites.h"
#include "monster_evolution.h"
#include <stdint.h>

static const unsigned bg=0x131924u;
static void Clear(void){for(int i=0;i<renderW*renderH;i++)pixels[i]=bg;}
static int Capture(const char* dir,int variant,int a,int half){
    char name[1024];snprintf(name,sizeof name,"%s/orbit-%02d-%03d.ppm",dir,variant,a);
    FILE* out=fopen(name,"wb");if(!out)return 0;
    const int w=half?360:440,h=half?650:610;
    unsigned char row[440*3];
    fprintf(out,"P6\n%d %d\n255\n",w,h);
    for(int y=0;y<h;y++){
        for(int x=0;x<w;x++){
            unsigned p=pixels[(size_t)(y+(half?470:475))*renderW+x+renderW/2-w/2];
            row[x*3]=(unsigned char)(p>>16);row[x*3+1]=(unsigned char)(p>>8);row[x*3+2]=(unsigned char)p;
        }
        if(fwrite(row,3,(size_t)w,out)!=(size_t)w){fclose(out);return 0;}
    }
    return fclose(out)==0;
}
typedef struct{int left,right,top,bottom,area,teeth;uint32_t hash;} OrbitShot;
static OrbitShot Pose(int angle,int sprite,float distance,float gait,int phase){
    const float r=angle*.0174532925199433f;
    const float x=cosf(r),y=sinf(r);
    posX=10+x*distance;posY=10+y*distance;
    dirX=-x;dirY=-y;ApplyFov();
    g_timeSec=20;Clear();
    evolution.actors[EVO_HUNTER].signal=phase?.90f:0;
    DrawCreatureActor(sprite,10,10,.86f,1.f,1,0,gait,0,0,.72f);
    OrbitShot s={renderW,0,renderH,0,0,0,2166136261u};
    SpriteBox box=ProjectSprite(10,10,0,.86f);
    const int z=box.baseY-box.height+box.height/3;
    for(int row=box.baseY-box.height;row<=box.baseY;row++)for(int col=box.centerX-310;col<=box.centerX+310;col++){
        unsigned p=pixels[(size_t)row*renderW+col];
        int R=(p>>16)&255,G=(p>>8)&255,B=p&255;
        if(p==bg || R+G+B<77)continue; /* exclude ground shadow */
        if(col<s.left)s.left=col;
        if(col>s.right)s.right=col;
        if(row<s.top)s.top=row;
        if(row>s.bottom)s.bottom=row;
        if(row<z && R>112 && G>106 && R>B+24)s.teeth++;
        s.hash=(s.hash^(p+(unsigned)row*4099u+(unsigned)col))*16777619u;
        s.area++;
    }
    if(s.area<1000 || s.bottom>box.baseY || !box.ok || abs(box.centerX-renderW/2)>1)exit(7);
    return s;
}
int main(int argc,char**argv){
    winW=2560;winH=1440;resIndex=6;renderScaleIndex=0;
    InitPixels();SpritesInit();
    if(!SpritesReady()||renderW!=2560||renderH!=1440||!pixels)return 2;
    flashlightOn=1;battery=75;smokeDim=1;levelEvent=0;
    memset(worldMap,0,sizeof worldMap);for(int x=0;x<renderW;x++)zBuffer[x]=100;
    const int tests[]={SPR_MON_HUNTER,SPR_MON_HUNTER3,SPR_MON_LIGHT};
    for(int j=0;j<3;j++){
        OrbitShot last={0},front={0},rear={0};
        int edge=0;
        for(int a=0;a<360;a+=5){
            OrbitShot s=Pose(a,tests[j],2.4f,.4f,0);
            if(a==0){
                front=s;
                /* Fixed stock Hunter fixture: at this height the hand and
                 * thigh are both on each side of the chest. Do not allow a
                 * single winning run to erase the original separate tips. */
                if(j==0 && CreatureReliefMode()>=3){
                    int tips[2]={0,0};
                    for(int y=885;y<=895;y+=2)for(int x=1185;x<1380;x++){
                        if(x>=1235 && x<1335)continue;
                        unsigned rgb=pixels[(size_t)y*renderW+x];
                        int ink=((rgb>>16)&255)+((rgb>>8)&255)+(rgb&255);
                        if(ink>140)tips[x>=1335]++;
                    }
                    if(tips[0]<42 || tips[1]<42)return 12;
                    printf("STOCK HANDS 2K %d/%d retained front marks\n",tips[0],tips[1]);
                }
            }
            if(a==180)rear=s;
            if(last.area){
                int d=abs(last.area-s.area);
                if(d>edge)edge=d;
            }
            last=s;
            if(!(a%45)){
                printf("ORBIT family %d angle %03d bbox %d %d %d %d area %d warm %d hash %08x\n",
                       j,a,s.left,s.top,s.right,s.bottom,s.area,s.teeth,s.hash);
                if(argc>1 && !Capture(argv[1],j,a,0))return 6;
            }
        }
        if(CreatureReliefMode()>=3 && (edge>front.area*.24f || front.hash==rear.hash))return 8;
        if(CreatureReliefMode()>=3 && j<2 && rear.teeth>front.teeth/7+15)return 9;
        printf("TURN family %d max 5deg pixel delta %d (%d front), front/rear warm %d/%d\n",j,edge,front.area,front.teeth,rear.teeth);
    }
    /* Close turn and signal carry, still wall-hidden with the same z gate. */
    OrbitShot warned=Pose(38,SPR_MON_HUNTER,1.35f,.30f,1);
    if(argc>1 && !Capture(argv[1],0,361,1))return 6;
    OrbitShot rest=Pose(38,SPR_MON_HUNTER,1.35f,.30f,0);
    if(warned.hash==rest.hash)return 10;
    for(int x=0;x<renderW;x++)zBuffer[x]=.8f;
    Clear();DrawCreatureActor(SPR_MON_HUNTER,10,10,.86f,1,1,0,.46f,0,0,.72f);
    for(int i=0;i<renderW*renderH;i++)if(pixels[i]!=bg)return 11;
    printf("PASS native 2K 360 creature camera orbit mode %d\n",CreatureReliefMode());
    return 0;
}
