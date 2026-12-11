/* Verify the production bakes without a display, fixture unlock, or save.
 * Damage changes material, not the rig. Gray contrast tests do not count
 * simple hue swaps, and protection checks both cues and the complete alpha. */
#include "sprites.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define REQ(expr) do { if(!(expr)){fprintf(stderr,"tier wear check %s:%d: %s\n",__FILE__,__LINE__,#expr);return 1;} } while(0)

static int Luma(unsigned p) {
    return (77*(int)((p>>16)&255)+150*(int)((p>>8)&255)+29*(int)(p&255)+128)>>8;
}

int main(void) {
    static const int fam[]={0,0,0,1,2,3,4,5,6};
    static const int variant[]={0,1,2,0,0,0,0,0,0};
    static const int slot[]={SPR_MON_HUNTER,SPR_MON_HUNTER2,SPR_MON_HUNTER3,
        SPR_MON_LIGHT,SPR_PROP_SPIDER,SPR_MON_LEECH,SPR_MON_SHADE,SPR_MON_SPIDER,SPR_MON_MIMIC};
    static const char *name[]={"Listener","Stoop","Spire","Light","Spider","Collector","Scavenger","Warden","Mimic"};
    /* Original tells in nominal canvas coordinates (mouth/head/lamp/eyes). */
    static const int roi[][4]={{110,31,146,74},{109,101,145,132},{118,13,138,35},
        {116,29,140,62},{114,177,143,189},{132,72,160,97},{116,33,139,67},
        {177,46,207,86},{86,101,172,163}};
    enum { N=sizeof(slot)/sizeof(*slot), W=SPR_W*SPR_CREATURE_SCALE, H=SPR_H*SPR_CREATURE_SCALE, WORDS=W*H };
    unsigned *base=malloc((size_t)N*WORDS*sizeof(*base));
    uint8_t *prior=malloc((size_t)N*WORDS);
    double last[N]={0};
    REQ(base && prior);
    SpritesInit();
    for(int t=0;t<4;t++){
        SpritesSetEvolutionTier(t);
        for(int j=0;j<N;j++){
            const Sprite *live=SpriteGet(slot[j]);
            const Sprite *s=SpriteGet(SpritesEvolutionPortrait(fam[j],variant[j],t));
            REQ(live && s && live->w==W && live->h==H && s->w==W && s->h==H);
            REQ(memcmp(live->px,s->px,WORDS*sizeof(s->px[0]))==0);
            unsigned *reference=base+(size_t)j*WORDS;
            uint8_t *previous=prior+(size_t)j*WORDS;
            int total=0,firstDiff=0,adjDiff=0;
            for(int i=0;i<WORDS;i++){
                unsigned p=s->px[i];
                int luma=Luma(p);
                if(!t){
                    reference[i]=p;
                    previous[i]=(uint8_t)luma;
                }
                REQ((p>>24)==(reference[i]>>24));
                int x=i%W,y=i/W;
                if(x>=roi[j][0]*W/256 && x<roi[j][2]*W/256 &&
                   y>=roi[j][1]*H/256 && y<roi[j][3]*H/256) REQ(p==reference[i]);
                if((p>>24)>=64){
                    total++;
                    firstDiff+=abs(luma-Luma(reference[i]))>=7;
                    adjDiff+=abs(luma-previous[i])>=7;
                }
                previous[i]=(uint8_t)luma;
            }
            REQ(total>4000);
            if(t){
                double dist=(double)firstDiff/total,adj=(double)adjDiff/total;
                REQ(dist>last[j]+.018 && adj>.028);
                last[j]=dist;
                printf("%s tier %d: gray difference %.3f; previous %.3f\n",name[j],t+1,dist,adj);
            }
        }
    }
    free(base);
    free(prior);
    puts("36 live/portrait pairs match; nine four-stage wear sets, identical alpha and threat cues.");
    return 0;
}
