/* Link against ordinary native production objects, not a mocked blend. Check
 * cached samples against the generic, no-tint sprite path on live backgrounds. */
#include "sprites.h"
#include "render.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void backdrop(unsigned *p, size_t n, unsigned seed) {
    for(size_t i=0;i<n;i++){
        seed=seed*1664525u+1013904223u;
        p[i]=(seed>>8)&0xffffffu;
    }
}
int main(void) {
    static const int dimensions[][2]={{426,240},{960,540},{1280,720},{2560,1440},{960,540}};
    int cases=0;
    SpritesInit();
    if(!SpritesReady())return 2;
    for(size_t res=0;res<sizeof dimensions/sizeof *dimensions;res++){
        renderW=dimensions[res][0];renderH=dimensions[res][1];
        size_t count=(size_t)renderW*renderH,bytes=count*sizeof(unsigned);
        unsigned *frame=malloc(bytes),*gold=malloc(bytes);
        if(!frame || !gold)return 3;
        int size=(int)(renderH*.54f);
        for(int scene=0;scene<7;scene++){
            int x=scene==1?-size/3:scene==2?renderW-size/6:
                  scene==3?-size-10:renderW/2+scene*3;
            int y=scene==2?-size/3:scene==3?renderH+5:renderH-size+27-scene*5;
            float li=scene==4?.82f:.85f;
            float alpha=scene==5?.51f:1.0f;
            if(scene==6)SpriteAccentSet(0x43a4cf);
            backdrop(frame,count,127u+(unsigned)scene+(unsigned)res);
            memcpy(gold,frame,bytes);
            pixels=frame;DrawSprite(SPR_WRENCH,x,y,size,size,li,alpha,0,0);
            pixels=gold;DrawSpriteTint(SPR_WRENCH,x,y,size,size,li,alpha,0,0,0,0);
            SpriteAccentClear();
            if(memcmp(gold,frame,bytes)){fprintf(stderr,"mismatch %dx%d scene %d\n",renderW,renderH,scene);return 1;}
            cases++;
        }
        pixels=NULL;
        free(frame);free(gold);
    }
    printf("%d cached/reference full-frame pairs exactly equal\n",cases);
    return 0;
}
