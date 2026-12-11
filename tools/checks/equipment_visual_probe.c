/* Windows CPU/DIB or heap framebuffer; opens no native window and no profile. */
#include "common.h"
#include "lang.h"
#include "render.h"
#include "room_archetype.h"
#include "sprites.h"
#include "ui_archive.h"
#include "present_api.h"
#include "plat.h"
#include "player_api.h"
#include "wrench.h"
#include <stdint.h>

static void dump(const char *dir,const char *name,const unsigned *pixels,int w,int h) {
    char path[640];
    if(snprintf(path,sizeof path,"%s/%s.bgra",dir,name)>=(int)sizeof path)exit(3);
    FILE *f=fopen(path,"wb");
    if(!f || fwrite(pixels,sizeof(unsigned),(size_t)w*h,f)!=(size_t)w*h || fclose(f))exit(4);
    printf("IMAGE %s %d %d\n",name,w,h);
}
static double swingTime(int frame) {
    return frame==0?0.0:(double)WRENCH_SWING_TIME*1.9*(1.0-(frame+.1)/12);
}
static void medianBench(int phase) {
    enum { SAMPLES=41 };
    double ms[SAMPLES];
    wrenchSwingFxT=(float)swingTime(phase);
    for(int i=0;i<8;i++)DrawViewModel();
    for(int i=0;i<SAMPLES;i++){
        double then=PlatNow();DrawViewModel();double span=1000*(PlatNow()-then);
        int j=i;
        while(j>0 && ms[j-1]>span){ms[j]=ms[j-1];--j;}
        ms[j]=span;
    }
    printf("TIMING %d %.6f\n",phase,ms[SAMPLES/2]);
}
static void verifyPoseMatrix(void) {
    static const int resolutionsToCheck[]={6,0};
    for(size_t i=0;i<sizeof resolutionsToCheck/sizeof *resolutionsToCheck;i++){
        resIndex=resolutionsToCheck[i];InitPixels();
        for(int frame=0;frame<12;frame++){
            /* Exercise all real poses, including varied bob and repaints.
             * Gray gradient avoids the same background everywhere. */
            bobPhase=(float)frame*.31f;
            for(int k=0;k<renderW*renderH;k++)pixels[k]=0x182838u+((unsigned)k/17u&63u);
            wrenchSwingFxT=(float)((double)WRENCH_SWING_TIME*1.9*(1.0-(frame+.1)/12));
            DrawViewModel();
            uint64_t hash=14695981039346656037ULL;
            for(int k=0;k<renderW*renderH;k++)hash=(hash^pixels[k])*1099511628211ULL;
            printf("POSE %dx%d %d %016llx\n",renderW,renderH,frame,(unsigned long long)hash);
        }
    }
}
int main(int argc,char **argv) {
    if(argc!=2)return 1;
    SpritesInit();
    resIndex=6;winW=2560;winH=1440;InitPixels();
    if(!pixels || renderW!=2560 || renderH!=1440 || !SpritesReady())return 2;
    const Sprite *held=SpriteGet(SPR_WRENCH),*strike=SpriteGet(SPR_WRENCH_STRIKE);
    dump(argv[1],"wrench-rest",held->px,held->w,held->h);
    dump(argv[1],"wrench-strike",strike->px,strike->w,strike->h);
    const int propIDs[]={SPR_ITEM_ECHO,SPR_PROP_PHASE,SPR_PHASE_PROJECTILE};
    const char *propNames[]={"prop-echo","prop-phase","prop-phase-folded"};
    for(int i=0;i<3;i++){
        const Sprite *sp=SpriteGet(propIDs[i]);
        dump(argv[1],propNames[i],sp->px,sp->w,sp->h);
    }
    hiddenIn=-1;bobPhase=0.f;throwSelected=-1;
    for(int phase=0;phase<=3;phase+=3) {
        const char *name=phase?"strike-screen":"rest-screen";
        for(int i=0;i<renderW*renderH;i++)pixels[i]=0x17242d;
        wrenchSwingFxT=(float)swingTime(phase);DrawViewModel();
        dump(argv[1],name,pixels,renderW,renderH);
        medianBench(phase);
    }
    verifyPoseMatrix();
    for(int ri=0;ri<2;ri++){
        resIndex=ri?0:6;
        winW=ri?800:2560;winH=ri?600:1440;InitPixels();
        if(renderW!=winW || renderH!=winH || !pixels)return 5;
        for(int lang=0;lang<=1;lang++){
            g_lang=lang;UiArchiveOpen();UiArchiveSetTab(ARCHIVE_ROOMS);
            for(int room=0;room<ROOM_ARCHETYPE_COUNT;room++) {
                if((ri || lang) && room!=1)continue;
                char name[128];snprintf(name,sizeof name,"blueprint-%d-%d-%d",ri,lang,room);
                memset(pixels,0,(size_t)renderW*renderH*sizeof *pixels);
                UiArchiveSelect(room);UiDrawArchivePage(UiArchiveGeometry());
                dump(argv[1],name,pixels,renderW,renderH);
            }
        }
    }
    return 0;
}
