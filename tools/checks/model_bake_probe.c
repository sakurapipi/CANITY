/* Render the release sprite cache with no HWND, game session, or player profile.
 * Snapshot names deliberately use gameplay family names, not legacy slot aliases. */
#include "sprites.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void snapshot(const char *dir, const char *name, int id, int tier) {
    const Sprite *s = SpriteGet(id);
    char path[640];
    if (!s || !s->px || s->bx1 <= s->bx0 || s->by1 <= s->by0) exit(2);
    if (snprintf(path,sizeof path,"%s/%s-%d.bgra", dir,name,tier) >= (int)sizeof path) exit(3);
    FILE *f=fopen(path,"wb");
    if (!f || fwrite(s->px,4,(size_t)s->w*s->h,f)!=(size_t)s->w*s->h || fclose(f)) exit(4);
    printf("%s-%d %d %d %d %d %d %d\n",name,tier,s->w,s->h,s->bx0,s->by0,s->bx1,s->by1);
}
int main(int argc,char **argv) {
    static const char *forms[] = {"listener","light","spider","collector","scavenger","warden","mimic"};
    if (argc != 2) return 1;
    SpritesInit();
    for(int t=0;t<4;t++)
        for(int f=0;f<7;f++)
            snapshot(argv[1],forms[f],SpritesEvolutionPortrait(f,0,t),t);
    snapshot(argv[1],"collector-side",SPR_MON_LEECH_S,0);
    snapshot(argv[1],"warden-chase",SPR_MON_WARDEN_CHASE,0);
    const int ids[] = {SPR_PROP_CRATE,SPR_PROP_CRATE_OPEN,SPR_PROP_CRATE_LOCKED};
    for(int s=0;s<3;s++)snapshot(argv[1],"case",ids[s],s);
    for(int m=0;m<7;m++)for(int s=0;s<3;s++)
        snapshot(argv[1],"themed-case",SPR_THEME_CRATE_BASE+m*3+s,m*3+s);
    return 0;
}
