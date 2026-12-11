/* Headless real music pipeline; no WinMM device, no foreground, no user saves. */
#include "common.h"
#include "music.h"
#include "music_mood.h"
#include "music_pcm.h"
#include "music_proc.h"
#include "player_api.h"
#include "state.h"

#define CHUNK 441
static int checks,failed,tier,dry;
static float masterSent;
#define CHECK(x) do{++checks;if(!(x)){++failed;fprintf(stderr,"line %d: %s\n",__LINE__,#x);}}while(0)
void __real_MusicMoodPublish(int t,float g,int paused,int d);
void __wrap_MusicMoodPublish(int t,float g,int paused,int d){
    tier=t;dry=d;masterSent=g;__real_MusicMoodPublish(t,g,paused,d);
}
static void set_sanity(float percent){sanity=SanityMax()*percent;}
static void ready_track(const char* folder,int scene,const char* name){
    char path[MAX_PATH*3];snprintf(path,sizeof path,"%s/%s.mp3",folder,name);
    CHECK(MusicSetTrack((MusicScene)scene,path));
}
static double blocks(int n,double *peak){
    double sq=0;float l[CHUNK],r[CHUNK];
    for(int j=0;j<n;j++){
        memset(l,0,sizeof l);memset(r,0,sizeof r);
        MusicTick(.020f);MusicProcMix(l,r,CHUNK);MusicPcmMix(l,r,CHUNK);MusicMoodMix(l,r,CHUNK);
        for(int i=0;i<CHUNK;i++){
            double p=fmax(fabs(l[i]),fabs(r[i]));if(peak && p>*peak)*peak=p;
            sq+=((double)l[i]*l[i]+(double)r[i]*r[i])*.5;
        }
    }
    return sqrt(sq/(n*CHUNK));
}
static int signatures(void){
    const float *a=MusicMoodBed(1),*b=MusicMoodBed(2),*c=MusicMoodBed(3);
    if(!a || !b || !c)return 0;
    double aa=0,bb=0,cc=0,ab=0,bc=0,early=0;
    int hits[4]={0};
    for(int i=0;i<MUSIC_MOOD_FRAMES;i++){
        aa+=a[i]*a[i];bb+=b[i]*b[i];cc+=c[i]*c[i];ab+=a[i]*b[i];bc+=b[i]*c[i];
        if(i<MUSIC_MOOD_RATE/6)early+=c[i]*c[i];
        if(i%110==0){
            hits[1]+=fabsf(a[i])>.03f;hits[2]+=fabsf(b[i])>.03f;hits[3]+=fabsf(c[i])>.03f;
        }
    }
    CHECK(aa>1 && bb>aa && cc>bb && early>10);
    /* Correlation tests after RMS normalization: fail if layers just
       multiply the same soundtrack or make it progressively louder. */
    CHECK(fabs(ab/sqrt(aa*bb))<.7 && fabs(bc/sqrt(bb*cc))<.7);
    CHECK(hits[1]<hits[2] && hits[2]<hits[3]);
    for(int t=1;t<=3;t++){
        const float* p=MusicMoodBed(t);CHECK(fabsf(p[0]-p[MUSIC_MOOD_FRAMES-1])<.001f);
    }
    printf("Original motifs normalized correlations %.3f / %.3f; crisis starts within 167 ms\n",ab/sqrt(aa*bb),bc/sqrt(bb*cc));
    return 1;
}
/* Optional QA export of the actual pipeline, not a recording of user audio. */
static void put_word(FILE* f,unsigned v,int bytes){
    while(bytes--){fputc((int)(v&255u),f);v>>=8;}
}
static int preview(const char* path,const char* tracks){
    static const struct { float ratio;int chunks; } script[]={
        {.90f,125},{.68f,150},{.48f,150},{.28f,200},{.20f,100}
    };
    unsigned frames=0;
    for(unsigned s=0;s<sizeof script/sizeof *script;s++)frames+=CHUNK*script[s].chunks;
    FILE *f=fopen(path,"wb");if(!f)return 0;
    fwrite("RIFF",1,4,f);put_word(f,36+4*frames,4);fwrite("WAVEfmt ",1,8,f);
    put_word(f,16,4);put_word(f,1,2);put_word(f,2,2);put_word(f,MUSIC_MOOD_RATE,4);
    put_word(f,4*MUSIC_MOOD_RATE,4);put_word(f,4,2);put_word(f,16,2);
    fwrite("data",1,4,f);put_word(f,4*frames,4);
    MusicInit();MusicSetMasterVolume(.80f);
    ready_track(tracks,MUSIC_MENU,"menu");ready_track(tracks,MUSIC_EXPLORE,"explore");
    MusicSetScene(MUSIC_EXPLORE);
    (void)blocks(30,NULL);
    for(unsigned s=0;s<sizeof script/sizeof *script;s++) {
        set_sanity(script[s].ratio);
        if(s==4)MusicSetScene(MUSIC_MENU);
        for(int c=0;c<script[s].chunks;c++){
            float l[CHUNK]={0},r[CHUNK]={0};
            MusicTick(.02f);MusicProcMix(l,r,CHUNK);MusicPcmMix(l,r,CHUNK);MusicMoodMix(l,r,CHUNK);
            for(int i=0;i<CHUNK;i++){
                put_word(f,(unsigned)(int)(fmaxf(-1,fminf(1,l[i]))*32767),2);
                put_word(f,(unsigned)(int)(fmaxf(-1,fminf(1,r[i]))*32767),2);
            }
        }
    }
    MusicShutdown();return fclose(f)==0;
}
int main(int argc,char **argv){
    if(argc==3)return preview(argv[2],argv[1])?0:2;
    if(argc!=2)return 2;
    CHECK(MusicMoodTier(0,70,100)==0); CHECK(MusicMoodTier(0,69.99f,100)==1);
    CHECK(MusicMoodTier(1,50,100)==1); CHECK(MusicMoodTier(1,49.99f,100)==2);
    CHECK(MusicMoodTier(2,30,100)==2); CHECK(MusicMoodTier(2,29.99f,100)==3);
    CHECK(MusicMoodTier(0,58,200)==3); CHECK(MusicMoodTier(3,32.99f,100)==3);
    CHECK(MusicMoodTier(3,33,100)==2); CHECK(MusicMoodTier(2,52.99f,100)==2);
    CHECK(MusicMoodTier(2,53,100)==1); CHECK(MusicMoodTier(1,72.99f,100)==1);
    CHECK(MusicMoodTier(1,73,100)==0); CHECK(MusicMoodTier(3,90,100)==0);
    CHECK(MusicMoodTier(0,35,50)==0);CHECK(MusicMoodTier(0,34.9f,50)==1);
    CHECK(MusicMoodTier(3,0,0)==0);
    CHECK(MusicMoodBed(0)==NULL && signatures());
    CHECK(MusicMoodBacking(3)<MusicMoodBacking(2)*.6f);
    double peak=0;
    MusicInit();MusicSetMasterVolume(.8f);
    ready_track(argv[1],MUSIC_MENU,"menu");ready_track(argv[1],MUSIC_EXPLORE,"explore");
    ready_track(argv[1],MUSIC_CHASE,"chase");
    set_sanity(.20f);
    (void)blocks(50,&peak);
    CHECK(MusicCurrentScene()==MUSIC_MENU && tier==0 && !dry);
    CHECK(blocks(50,&peak)>.006); /* Actual released menu MP3, not an empty gain envelope. */
    MusicSetScene(MUSIC_EXPLORE);
    set_sanity(.80f);(void)blocks(40,&peak);CHECK(tier==0 && !dry);
    set_sanity(.69f);CHECK(blocks(30,&peak)>.005 && tier==1);
    set_sanity(.49f);CHECK(blocks(30,&peak)>.005 && tier==2);
    set_sanity(.30f);(void)blocks(5,&peak);CHECK(tier==2);
    set_sanity(.29f);CHECK(blocks(30,&peak)>.02 && tier==3 && MusicCurrentScene()==MUSIC_EXPLORE);
    set_sanity(.31f);(void)blocks(10,&peak);CHECK(tier==3);
    MusicSetPaused(1); (void)blocks(60,&peak);
    CHECK(tier==3 && masterSent==0 && MusicEffectiveGain()==0);
    CHECK(blocks(30,&peak)<.001);
    MusicSetPaused(0);(void)blocks(40,&peak);CHECK(tier==3 && MusicCurrentScene()==MUSIC_EXPLORE);
    MusicSetScene(MUSIC_CHASE);(void)blocks(10,&peak);CHECK(tier==3);
    MusicSetMasterVolume(0);(void)blocks(60,&peak);CHECK(blocks(30,&peak)<.001 && masterSent==0);
    MusicSetMasterVolume(.8f);MusicSetScene(MUSIC_MENU);(void)blocks(55,&peak);
    CHECK(tier==0 && MusicCurrentScene()==MUSIC_MENU && blocks(30,&peak)>.006);
    CHECK(peak<1.0);
    MusicShutdown();
    printf("Native music thresholds/menu/mute/transport: %d/%d (peak %.3f)\n",checks-failed,checks,peak);
    return failed!=0;
}
