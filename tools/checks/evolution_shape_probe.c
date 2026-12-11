/* Lock the official v2.5.0 monster assets, including the actual side and
 * walking bakes. The later runtime relief uses these inputs independently. */
#include "sprites.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static uint64_t Word(uint64_t h,unsigned p) {
    /* Explicit byte order, independent of host scalar layout. */
    for(int i=0;i<4;i++){
        h=(h^(p&255u))*UINT64_C(1099511628211);
        p>>=8;
    }
    return h;
}

static int Snapshot(const Sprite *s,uint64_t *hash) {
    if(!s || !s->px || s->w<=0 || s->h<=0 || s->bx1<=s->bx0 || s->by1<=s->by0)return 0;
    uint64_t h=*hash;
    h=Word(h,s->w); h=Word(h,s->h);
    h=Word(h,s->bx0); h=Word(h,s->by0); h=Word(h,s->bx1); h=Word(h,s->by1);
    for(int i=0;i<s->w*s->h;i++)h=Word(h,s->px[i]);
    *hash=h;
    return 1;
}

#ifdef CANITY_EXPORT_STOCK_ART
static int ExportHunter(const char *dir,int t,int variant,int pose,const Sprite *s) {
    if(!dir)return 1;
    char path[640];
    if(snprintf(path,sizeof(path),"%s/hunter-%d-%d-%d.bgra",dir,t,variant,pose)>=(int)sizeof(path))return 0;
    FILE *f=fopen(path,"wb");
    if(!f)return 0;
    size_t pixels=(size_t)s->w*s->h;
    int ok=fwrite(s->px,sizeof(s->px[0]),pixels,f)==pixels;
    return fclose(f)==0 && ok;
}
#endif

int main(int argc,char **argv) {
    static const int movers[]={SPR_MON_HUNTER,SPR_MON_HUNTER2,SPR_MON_HUNTER3,SPR_MON_LIGHT,SPR_MON_LEECH};
    static const int others[]={SPR_MON_SHADE,SPR_MON_SPIDER,SPR_MON_WARDEN_CHASE,SPR_MON_MIMIC,SPR_PROP_SPIDER,
                               SPR_MON_JUMPER,SPR_MON_ECHO,SPR_MON_PARASITE};
    static const int fam[]={0,0,0,1,2,3,4,5,6};
    static const int variant[]={0,1,2,0,0,0,0,0,0};
    static const int portrait[]={SPR_MON_HUNTER,SPR_MON_HUNTER2,SPR_MON_HUNTER3,SPR_MON_LIGHT,
                                  SPR_PROP_SPIDER,SPR_MON_LEECH,SPR_MON_SHADE,SPR_MON_SPIDER,SPR_MON_MIMIC};
#ifndef CANITY_EXPORT_STOCK_ART
    /* Generated independently against the native v2.5.0 tagged checkout
     * cb462bbd, one FNV-1a over bounds, dimensions and full RGBA per tier. */
    static const uint64_t expected[4]={
        UINT64_C(0xa2c7fb18ecb55b33),
        UINT64_C(0x19bdddd420d4f065),
        UINT64_C(0x22c628fdc30406dc),
        UINT64_C(0x3ea58dc0fd89fc93)
    };
    (void)argc; (void)argv;
#endif
    SpritesInit();
    for(int t=0;t<4;t++){
        uint64_t h=UINT64_C(14695981039346656037);
        SpritesSetEvolutionTier(t);
        for(int type=0;type<(int)(sizeof(movers)/sizeof(*movers));type++)
            for(int pose=0;pose<4;pose++){
                const Sprite *s=SpriteGet(movers[type]+pose);
                if(!Snapshot(s,&h))return 1;
#ifdef CANITY_EXPORT_STOCK_ART
                if(type<3 && !ExportHunter(argc>1?argv[1]:NULL,t,type,pose,s))return 2;
#endif
            }
        for(int id=0;id<(int)(sizeof(others)/sizeof(*others));id++)
            if(!Snapshot(SpriteGet(others[id]),&h))return 3;
        for(int n=0;n<9;n++){
            const Sprite *s=SpriteGet(SpritesEvolutionPortrait(fam[n],variant[n],t));
            const Sprite *live=SpriteGet(portrait[n]);
            if(!Snapshot(s,&h) || !live || live->w!=s->w || live->h!=s->h ||
               memcmp(live->px,s->px,(size_t)s->w*s->h*sizeof(s->px[0])))return 4;
        }
        printf("stock creature tier %d = %016llx\n",t+1,(unsigned long long)h);
#ifndef CANITY_EXPORT_STOCK_ART
        if(h!=expected[t]){
            fprintf(stderr,"official v2.5.0 art mismatch for tier %d (expected %016llx)\n",
                    t+1,(unsigned long long)expected[t]);
            return 5;
        }
#endif
    }
    puts("148 v2.5.0 creature bakes and portraits match;");
    return 0;
}
