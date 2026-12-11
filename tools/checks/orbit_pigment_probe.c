/* Standalone production pigment test. No HWND; no native or actual frame
 * rendering is implied by the optional UV swatch export. */
#include "../../src/domain/sprites/creature_turn_art.inc"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(expr) do {if(!(expr)){fflush(stdout);fprintf(stderr,"%d: %s\n",__LINE__,#expr);return 1;}}while(0)
static int ChMax(unsigned p) {
    unsigned r=(p>>16)&255u,g=(p>>8)&255u,b=p&255u;
    return (int)(r>g?(r>b?r:b):(g>b?g:b));
}
int main(int argc,char **argv){
    const unsigned base=0x657670;
    const unsigned frontLamp=0xfffcdb;
    static const int chest[]={113,163,125,123,136,155,183,183,191,151};
    for(int family=0;family<10;family++){
        int angleChanges=0,materialChanges=0,partChanges=0;
        for(int row=0;row<512;row++){
            for(int part=0;part<3;part++){
                CHECK(CreatureOrbitPigment(base,family,part,row,0)==base);
                CHECK(CreatureOrbitPigment(base,family,part,row,255)==base);
                for(int u=0;u<256;u++){
                    unsigned q=CreatureOrbitPigment(base,family,part,row,u);
                    CHECK(q==CreatureOrbitPigment(base,family,part,row,u+256));
                    CHECK((q&0xff000000u)==0);
                    if(u>62 && u<193){
                        /* Even a bright lamp or scrap used by the source
                         * atlas cannot recur as a second rear-facing eye. */
                        CHECK(CreatureOrbitPigment(frontLamp,family,part,row,u)==q);
                        CHECK(ChMax(q)<184);
                    }
                }
            }
            if((row>=432 && row<=486) || (family!=8 && row>=2*chest[family]-18 && row<=2*chest[family]+18))
                partChanges+=CreatureOrbitPigment(base,family,0,row,128)!=CreatureOrbitPigment(base,family,1,row,128);
            if(row>=2*(chest[family]-9) && row<=2*(chest[family]+9)){
                unsigned rear=CreatureOrbitPigment(base,family,0,row,128);
                unsigned side=CreatureOrbitPigment(base,family,0,row,64);
                angleChanges+=rear!=side;
                for(int u=96;u<=160;u+=8) materialChanges+=CreatureOrbitPigment(base,family,0,row,u)!=CreatureOrbitPigment(base,family,0,2*chest[family],u);

            }
        }
        printf("family %d: %d angle / %d vertical / %d anatomical distinctions\n",
               family,angleChanges,materialChanges,partChanges);
        CHECK(angleChanges>=10 && materialChanges>=4 && partChanges>=10);
    }
    if(argc==2){
        FILE *f=fopen(argv[1],"wb");
        if(!f)return 2;
        fprintf(f,"P6\n%d 256\n255\n",256*10);
        for(int row=0;row<256;row++)
            for(int family=0;family<10;family++)
                for(int u=0;u<256;u++){
                    unsigned c=CreatureOrbitPigment(base,family,0,row*2,u);
                    unsigned char rgb[3]={(unsigned char)(c>>16),(unsigned char)(c>>8),(unsigned char)c};
                    if(fwrite(rgb,1,3,f)!=3){fclose(f);return 3;}
                }
        if(fclose(f)!=0)return 4;
    }
    puts("PASS orbit pigments: ten family entries, seamless joins, independent low-gloss material.");
    return 0;
}
