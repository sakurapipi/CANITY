/* Native headless QA: link against the same objects as model_bake_probe.c.
 * Counts only opaque coverage, never RGB, to reject recolored lookalikes.
 * No HWND, save, fixture unlock, or gameplay starts. */
#include "sprites.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define REQ(expr) do { if(!(expr)){fprintf(stderr,"tier shape check %s:%d: %s\n",__FILE__,__LINE__,#expr);return 1;} } while(0)

int main(void) {
    static const int fam[]={0,0,0,1,2,3,4,5,6};
    static const int variant[]={0,1,2,0,0,0,0,0,0};
    static const int slot[]={SPR_MON_HUNTER,SPR_MON_HUNTER2,SPR_MON_HUNTER3,
        SPR_MON_LIGHT,SPR_PROP_SPIDER,SPR_MON_LEECH,SPR_MON_SHADE,SPR_MON_SPIDER,SPR_MON_MIMIC};
    static const char *name[]={"Listener","Stoop","Spire","Light","Spider","Collector","Scavenger","Warden","Mimic"};
    enum { WORDS=SPR_W*SPR_H*SPR_CREATURE_SCALE*SPR_CREATURE_SCALE };
    unsigned char *base=malloc(WORDS),*prev=malloc(WORDS);
    REQ(base && prev);
    SpritesInit();
    for(int j=0;j<9;j++){
        double previous=0;
        int foot0=0;
        for(int t=0;t<4;t++){
            SpritesSetEvolutionTier(t);
            const Sprite *live=SpriteGet(slot[j]);
            const Sprite *s=SpriteGet(SpritesEvolutionPortrait(fam[j],variant[j],t));
            REQ(live && s && live->w==s->w && live->h==s->h);
            REQ(s->w==SPR_W*SPR_CREATURE_SCALE && s->h==SPR_H*SPR_CREATURE_SCALE);
            /* Help must not call these portraits. The Codex and actors should
             * still describe the same creature when that entry is unlocked. */
            REQ(memcmp(live->px,s->px,WORDS*sizeof(s->px[0]))==0);
            int firstDiff=0,firstUnion=0,adjDiff=0,adjUnion=0,foot=0;
            for(int i=0;i<WORDS;i++){
                unsigned char on=(s->px[i]>>24)>=64;
                if(on){int x=i%s->w; REQ(x>1 && x<s->w-2);foot=i/s->w;}
                if(!t)base[i]=prev[i]=on;
                firstDiff+=base[i]!=on; firstUnion+=base[i]||on;
                adjDiff+=prev[i]!=on; adjUnion+=prev[i]||on;
                prev[i]=on;
            }
            if(!t)foot0=foot;
            REQ(firstUnion>4000 && abs(foot-foot0)<=6);
            if(t){
                double dist=(double)firstDiff/firstUnion, adjacent=(double)adjDiff/adjUnion;
                REQ(dist>previous+.015 && adjacent>.055);
                previous=dist;
                printf("%s tier %d: neutral-mask distance %.3f; previous %.3f\n",name[j],t+1,dist,adjacent);
            }
        }
    }
    free(base);free(prev);
    puts("36 live/portrait pairs match; nine monotone four-stage sets, stable anchors, silhouette only.");
    return 0;
}
