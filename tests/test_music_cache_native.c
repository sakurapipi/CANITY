#include "common.h"
#include "music.h"
#include "music_pcm.h"
#include <stdio.h>
/* This harness mixes to memory; it never calls InitAudio or touches saves. */
static int checks, failed;
#define CHECK(e) do { ++checks; if(!(e)) { ++failed; fprintf(stderr,"%d: %s\n",__LINE__,#e); } } while(0)
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    const int builtin=strcmp(argv[1],"builtin")==0;
    MusicInit();
    MusicLoadGameTracks();
    CHECK(MusicCurrentProvider()==(builtin?MUSIC_BUILTIN:MUSIC_LOCAL));
    for(int scene=0;scene<MUSIC_SCENE_COUNT;++scene)
        CHECK(MusicPcmAvailable(scene)==!builtin);
    if(!builtin){
        static const MusicScene cycle[]={MUSIC_EXPLORE,MUSIC_CHASE,MUSIC_EXPLORE,MUSIC_SAFE,
                                         MUSIC_CHASE,MUSIC_DEFEAT,MUSIC_VICTORY,MUSIC_MENU};
        for(unsigned i=0;i<sizeof cycle/sizeof *cycle;++i){
            MusicSetScene(cycle[i]);
            CHECK(MusicCurrentScene()==cycle[i] && !MusicLastError()[0]);
            /* Give the mixer enough iterations to commit the track switch. */
            float l[256]={0},r[256]={0};MusicPcmGain(.42f);
            for(int n=0;n<60;++n)MusicPcmMix(l,r,256);
            double energy=0;
            for(int n=0;n<256;++n)energy+=l[n]*l[n]+r[n]*r[n];
            CHECK(energy>0.001);
            for(int scene=0;scene<MUSIC_SCENE_COUNT;++scene)CHECK(MusicPcmAvailable(scene));
        }
        /* An available scene must not falsely count a different path as cached.
           A failed change leaves its previous decoded buffer usable. */
        CHECK(!MusicPcmLoad(MUSIC_CHASE,"invalid-<pcm>-path.wav"));
        CHECK(MusicPcmAvailable(MUSIC_CHASE));
        CHECK(MusicPcmSelect(MUSIC_CHASE));
    }
    MusicShutdown();
    printf("native music cache: %s (%d/%d)\n",failed?"FAIL":"PASS",checks-failed,checks);
    return failed?1:0;
}
