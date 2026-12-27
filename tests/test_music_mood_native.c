/* Headless real music pipeline; no WinMM device, no foreground, no user saves. */
#include "common.h"
#include "music.h"
#include "audio.h"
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
static void set_sanity(float percent){sanity=SanityMax()*percent;MusicSetWorldInput((MusicWorldInput){sanity,SanityMax(),0});}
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
    const float *a=MusicMoodBed(1),*b=MusicMoodBed(2),*ar=MusicMoodRight(1);
    if(!a || !b || !ar)return 0;
    double aa=0,bb=0,ab=0,stereo=0;int transients[2]={0};
    for(int i=0;i<MUSIC_MOOD_FRAMES;i++){
        aa+=a[i]*a[i];bb+=b[i]*b[i];ab+=a[i]*b[i];double d=a[i]-ar[i];stereo+=d*d;
        if(i>0){if(a[i-1]<=0 && a[i]>0)transients[0]++;if(b[i-1]<=0&&b[i]>0)transients[1]++;}
    }
    CHECK(aa>10 && bb>10 && stereo>1);
    CHECK(fabs(ab/sqrt(aa*bb))<.55 && transients[0]!=transients[1]);
    for(int t=1;t<MUSIC_MOOD_COUNT;t++){
        const float* q=MusicMoodBed(t);CHECK(fabsf(q[0]-q[MUSIC_MOOD_FRAMES-1])<.001f);
    }
    printf("Original frantic/crisis motifs normalized correlation %.3f; stereo residual %.2f\n",ab/sqrt(aa*bb),stereo);
    return 1;
}
/* Optional QA export of the actual pipeline, not a recording of user audio. */
static void put_word(FILE* f,unsigned v,int bytes){
    while(bytes--){fputc((int)(v&255u),f);v>>=8;}
}
static int preview(const char* path,const char* tracks){
    static const struct { float ratio;int chunks; } script[]={
        {1.f,125},{.59f,150},{.30f,150},{.05f,200},{.20f,100}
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
    CHECK(MusicMoodTier(0,100,100)==0);CHECK(MusicMoodTier(2,80,100)==0);
    CHECK(MusicMoodTier(0,79,100)==1);CHECK(MusicMoodTier(2,30,100)==1);
    CHECK(MusicMoodTier(1,29,100)==2);CHECK(MusicMoodTier(0,5,100)==2);
    CHECK(MusicMoodTier(0,60,200)==1);CHECK(MusicMoodTier(1,29.9f,50)==1);
    CHECK(MusicMoodTier(2,0,0)==0);CHECK(!MusicMoodRing(30,100));
    CHECK(MusicMoodRing(5,100)>MusicMoodRing(29,100));CHECK(MusicMoodRing(58,200)==MusicMoodRing(29,100));
    MoodLatch latch={-1,-1,0};
    CHECK(MusicMoodLatch(&latch,65,100,.01f)==MUSIC_MOOD_UNEASY);
    CHECK(MusicMoodLatch(&latch,85,100,.25f)==MUSIC_MOOD_CLEAN);
    for(int i=0;i<30;i++){CHECK(MusicMoodLatch(&latch,i%2?79:80,100,.016f)==0);}
    CHECK(MusicMoodLatch(&latch,79,100,.25f)==1);
    CHECK(MusicMoodLatch(&latch,30,100,.25f)==1);CHECK(MusicMoodLatch(&latch,29,100,.25f)==2);
    CHECK(MusicMoodLatch(&latch,30,100,.25f)==1);CHECK(MusicMoodLatch(&latch,80,100,.25f)==0);
    CHECK(MusicMoodBed(0)==NULL && signatures());
    CHECK(MusicMoodBacking(2)==0 && MusicMoodBacking(1)==0 && MusicMoodBacking(0)==1);
    double peak=0;
    MusicInit();MusicSetMasterVolume(.8f);
    ready_track(argv[1],MUSIC_MENU,"menu");ready_track(argv[1],MUSIC_EXPLORE,"explore");
    ready_track(argv[1],MUSIC_CHASE,"chase");
    set_sanity(.20f);
    (void)blocks(50,&peak);
    CHECK(MusicCurrentScene()==MUSIC_MENU && tier==0 && !dry);
    CHECK(MusicPcmRequestedSlot()==MUSIC_EXPLORE);
    CHECK(fabsf(NEARBY_LAUGH_GAIN-.752f)<.00001f);
    CHECK(blocks(50,&peak)>.006);
    MusicSetPaused(1);(void)blocks(55,&peak);CHECK(blocks(20,&peak)<.001);
    MusicSetPaused(0);(void)blocks(35,&peak);
    CHECK(MusicPcmRequestedSlot()==MUSIC_EXPLORE && blocks(25,&peak)>.006);
    MusicSetScene(MUSIC_EXPLORE);
    set_sanity(1.0f);(void)blocks(40,&peak);CHECK(tier==0 && !dry);
    set_sanity(.80f);CHECK(blocks(30,&peak)>.005 && tier==0);
    set_sanity(.79f);CHECK(blocks(30,&peak)>.005 && tier==1);
    set_sanity(.30f);(void)blocks(30,&peak);CHECK(tier==1);
    set_sanity(.29f);CHECK(blocks(30,&peak)>.005 && tier==2 && MusicCurrentScene()==MUSIC_EXPLORE);
    set_sanity(.05f);CHECK(blocks(30,&peak)>.005 && tier==2);
    MusicSetPaused(1); (void)blocks(60,&peak);
    CHECK(tier==2 && masterSent==0 && MusicEffectiveGain()==0);
    CHECK(blocks(30,&peak)<.001);
    MusicSetPaused(0);(void)blocks(40,&peak);CHECK(tier==2 && MusicCurrentScene()==MUSIC_EXPLORE);
    MusicSetScene(MUSIC_CHASE);(void)blocks(10,&peak);CHECK(tier==2);
    MusicSetMasterVolume(0);(void)blocks(60,&peak);CHECK(blocks(30,&peak)<.001 && masterSent==0);
    MusicSetMasterVolume(.8f);MusicSetScene(MUSIC_MENU);(void)blocks(55,&peak);
    CHECK(tier==0 && MusicCurrentScene()==MUSIC_MENU && blocks(30,&peak)>.006);
    CHECK(MusicPcmRequestedSlot()==MUSIC_EXPLORE);
    MusicSetScene(MUSIC_DEFEAT);(void)blocks(35,&peak);
    MusicSetScene(MUSIC_MENU);(void)blocks(40,&peak);
    CHECK(MusicPcmRequestedSlot()==MUSIC_EXPLORE && blocks(30,&peak)>.006);
    CHECK(peak<1.0);
    MusicShutdown();
    printf("Native music thresholds/menu/mute/transport: %d/%d (peak %.3f)\n",checks-failed,checks,peak);
    return failed!=0;
}
