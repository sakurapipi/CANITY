/* Exercise the shipped, lazy Bestiary -> Sprite path, not a gallery reimplementation.
   Includes only offscreen/shared test setup, never the production user profile. */
#define main volume_test_not_run
#include "test_volume_native.c"
#undef main
int main(void){
    CHECK(getenv("CANITY_DATA_DIR")&&strstr(getenv("CANITY_DATA_DIR"),"depth-test"));
    HRSRC rr=FindResourceA(NULL,MAKEINTRESOURCEA(254),MAKEINTRESOURCEA(10));
    CHECK(rr && SizeofResource(NULL,rr)==4+40*(768+128*128));
    const unsigned char *data=LockResource(LoadResource(NULL,rr));
    CHECK(data && !memcmp(data,"CP01",4));
    SpritesInit();
    static const int ids[]={0,3,7,4,5,6,9};
    int total=0;
    for(int tier=0;tier<4;tier++)for(int family=0;family<7;family++){
        for(int v=0;v<(family?1:3);v++){
            int id=SpritesEvolutionPortrait(family,v,tier);
            Sprite *spr=SpriteGet(id);int model=family?ids[family]:v;
            const unsigned char *pal=data+4+(tier*10+model)*(768+128*128);
            const unsigned char *idx=pal+768;
            CHECK(spr && spr->px && spr->w==128 && spr->h==128);
            int count=0,mismatches=0;
            for(int k=0;k<128*128;k++){
                unsigned n=idx[k],src=spr->px[k];if(n)count++;
                unsigned want=n?0xff000000u|((unsigned)pal[n*3]<<16)|((unsigned)pal[n*3+1]<<8)|pal[n*3+2]:0;
                if(src!=want)mismatches++;
            }
            CHECK(!mismatches && count>150 && spr->bx1>spr->bx0 && spr->by1>spr->by0);
            total++;
        }
    }
    CHECK(total==36);
    puts("PASS all 36 existing native codex portraits match shipped 3D plates pixel for pixel; siphon has no existing codex entry.");
    return 0;
}
