/* Original material soundscapes and the crisis score. Authored in
   code: no sample library or stream IO, no allocation/trig in the callback. */
#include "music_mood.h"
#define TAU 6.283185307179586f
int MusicMoodTier(int previous,float sanity,float maximum){
    (void)previous;
    if(!isfinite(sanity)||!isfinite(maximum)||maximum<=0)return MUSIC_MOOD_CLEAN;
    /* Multiplication keeps exact 80/30 percent inclusive for non-100 maxima. */
    float percent=sanity*100.f;
    return percent>=maximum*80.f?MUSIC_MOOD_CLEAN:percent>=maximum*30.f?MUSIC_MOOD_UNEASY:MUSIC_MOOD_CRISIS;
}
int MusicMoodLatch(MoodLatch *s,float v,float max,float dt){
    int next=MusicMoodTier(s->active,v,max);
    if(s->active<0 || s->active>=MUSIC_MOOD_COUNT){s->dwell=0;s->pending=s->active=next;return next;}
    if(next==s->active){s->pending=next;s->dwell=0;return next;}
    if(next!=s->pending){s->pending=next;s->dwell=0;}
    if(isfinite(dt)&&dt>0)s->dwell+=dt;
    if(s->dwell>=.24f){s->active=next;s->dwell=0;}
    return s->active;
}
float MusicMoodBacking(int tier){return tier==MUSIC_MOOD_CLEAN?1.f:0.f;}
float MusicMoodRing(float v,float max){
    if(!isfinite(v)||!isfinite(max)||max<=0)return 0;
    return fminf(1,fmaxf(0,(.30f-v/max)/.30f));
}
#include "music_material_beds.inc"
static float crisis[2][MUSIC_MOOD_FRAMES],ring[MUSIC_MOOD_RATE];
static unsigned prepared;
static void note(float *l,float *r,float at,float duration,float hz,float amp,float pan,int kind){
    int n=(int)(duration*MUSIC_MOOD_RATE),start=(int)(at*MUSIC_MOOD_RATE);
    for(int j=0;j<n && start+j<MUSIC_MOOD_FRAMES;j++){
        float t=(float)j/MUSIC_MOOD_RATE,ph=TAU*hz*t;
        float env=fminf(1,t/(kind==2?.15f:.024f))*fminf(1,(duration-t)/(kind==2?.32f:.13f));
        float tone;
        if(kind==2){ /* Distant rising bowed scrape; slow ramp, short damped tail. */
            ph+=TAU*(36.f*t*t+3.f*t*t*t);
            tone=.60f*sinf(ph)+.24f*sinf(ph*1.11f)+.12f*sinf(ph*2.01f);
        }else if(kind==1){
            env*=expf(-4.0f*t/duration);
            tone=.71f*sinf(ph)+.23f*sinf(2.005f*ph)+.12f*sinf(ph*.5f);
        }else{
            env*=.78f+.22f*sinf(1.9f*t);
            tone=.69f*sinf(ph)+.21f*sinf(1.006f*ph)+.10f*sinf(ph*2.01f);
        }
        float v=amp*tone*env;
        l[start+j]+=v*(1-pan*.38f);r[start+j]+=v*(1+pan*.38f);
    }
}
static void makeCrisis(void){
    if(prepared)return;
    float *l=crisis[0],*r=crisis[1];
    static const int intervals[8]={0,7,1,5,0,6,1,3};
    static const float ost[]={174.61f,185.f,196.f,207.65f,220.f,233.08f,246.94f,261.63f};
    static const float deep[]={69.296f,73.416f,65.406f,58.270f};
    for(int bar=0;bar<4;bar++){
        float at=bar*4.f,root=deep[bar];
        note(l,r,at+.04f,3.76f,root,.14f,bar%2?.28f:-.28f,0);
        note(l,r,at+.15f,3.23f,root*1.05946f,.080f,-.42f,0);
        for(int j=0;j<13;j++){
            float off=j*.30f+(j%3==1?.035f:0);
            note(l,r,at+off+.015f,j%3==0?.37f:.20f,ost[intervals[(j*3+bar)%8]]*(j%4?.5f:1.f),j%3==0?.20f:.115f,j%2?.53f:-.48f,1);
        }
    }
    note(l,r,7.20f,.87f,525.f,.071f,-.91f,2);note(l,r,7.38f,.91f,523.95f,.025f,.83f,2);
    note(l,r,7.62f,.83f,526.05f,.012f,.17f,2);
    note(l,r,13.32f,1.24f,307,.062f,.77f,2);
    /* Three new irregular phrases: a faltering latch, a suspended scrape,
       then two displaced knocks. Leave genuine rests between them. */
    note(l,r,2.32f,.26f,661,.095f,.71f,1);
    note(l,r,2.51f,.41f,554,.066f,-.42f,1);
    note(l,r,5.08f,.69f,419,.091f,-.62f,2);
    note(l,r,10.48f,.28f,304,.11f,.69f,1);
    note(l,r,10.85f,.41f,207,.078f,-.78f,1);
    /* Limit only the authored bed; never compress the enemy/UI channels. */
    for(int i=0;i<MUSIC_MOOD_FRAMES;i++){
        float fade=fminf(1,fminf((float)i,(float)(MUSIC_MOOD_FRAMES-1-i))/(.04f*MUSIC_MOOD_RATE));
        l[i]=1.45f*fade*l[i]/(1+fabsf(l[i])*.5f); r[i]=1.45f*fade*r[i]/(1+fabsf(r[i])*.5f);
    }
    prepared=1;
}
static int safeMaterial(int m){return m>=0 && m<MATERIAL_BEDS?m:5;}
const float* MusicMoodThemeChannel(int tier,int theme,int channel){
    if(channel<0||channel>1)return NULL;
    if(tier==MUSIC_MOOD_CRISIS){makeCrisis();return crisis[channel];}
    if(tier!=MUSIC_MOOD_UNEASY)return NULL;
    theme=safeMaterial(theme);makeMaterial(theme);return materialPCM[theme][channel];
}
const float* MusicMoodBed(int tier){return MusicMoodThemeChannel(tier,5,0);}
const float* MusicMoodRight(int tier){return MusicMoodThemeChannel(tier,5,1);}
#ifdef CANITY_WEB
EMSCRIPTEN_KEEPALIVE const float* CanityMoodThemeChannel(int tier,int theme,int channel){return MusicMoodThemeChannel(tier,theme,channel);}
EMSCRIPTEN_KEEPALIVE const float* CanityMoodBed(int tier){return MusicMoodBed(tier);}
EMSCRIPTEN_KEEPALIVE const float* CanityMoodRight(int tier){return MusicMoodRight(tier);}
#else
static volatile LONG damped;
static float muffled,lowL,lowR;
void MusicSetDamped(int inside){InterlockedExchange(&damped,!!inside);}
static volatile LONG roomAmbienceMuted;
void MusicSetRoomAmbienceMuted(int muted){InterlockedExchange(&roomAmbienceMuted,!!muted);}
static volatile LONG requested,ringRequest,themeRequest=5;
enum { CRISIS_SLOT=MATERIAL_BEDS, VOICE_COUNT=MATERIAL_BEDS+1 };
static float voice[VOICE_COUNT],base=1,ringVoice;
static unsigned pos[VOICE_COUNT],ringPos;
static int lastSlot=-1;
void MusicMoodInit(void){
    MusicSetDamped(0);MusicSetRoomAmbienceMuted(0);muffled=lowL=lowR=0;
    for(int m=0;m<MATERIAL_BEDS;m++)makeMaterial(m);
    makeCrisis();
    for(int i=0;i<MUSIC_MOOD_RATE;i++)ring[i]=.009f*sinf(TAU*1088.f*i/MUSIC_MOOD_RATE)+.003f*sinf(TAU*1092.f*i/MUSIC_MOOD_RATE);
}
void MusicMoodSetTheme(int theme){InterlockedExchange(&themeRequest,(LONG)safeMaterial(theme));}
void MusicMoodPublish(int tier,float gain,int paused,int dry){
    if(tier<0||tier>=MUSIC_MOOD_COUNT)tier=0;
    if(!(gain>=0))gain=0;
    InterlockedExchange(&requested,(LONG)((unsigned)tier|((unsigned)(fminf(gain,1)*1000+.5f)<<2)|(paused?1u<<12:0)|(dry?1u<<13:0)));
}
void MusicMoodSetRing(float amount){InterlockedExchange(&ringRequest,(LONG)(fminf(1,fmaxf(0,amount))*1000+.5f));}
void MusicMoodMix(float *l,float *r,int n){
    unsigned pack=(unsigned)InterlockedCompareExchange(&requested,0,0);
    int tier=pack&3u;
    float gain=((pack>>2)&1023u)*.001f;
    if((pack&(1u<<13)) || ((pack&(1u<<12))&&gain==0)){
        muffled=lowL=lowR=0;
        base=(pack&(1u<<13))?1.f:MusicMoodBacking(tier);
        memset(voice,0,sizeof voice);ringVoice=0;
        if(pack&(1u<<13))lastSlot=-1;
        return;
    }
    int slot=tier==MUSIC_MOOD_CLEAN || InterlockedCompareExchange(&roomAmbienceMuted,0,0)
        ?-1:safeMaterial(InterlockedCompareExchange(&themeRequest,0,0));
    if(slot!=lastSlot && slot>=0 && voice[slot]==0)pos[slot]=0;
    lastSlot=slot;
    int quiet=InterlockedCompareExchange(&damped,0,0)!=0;
    float targetBase=MusicMoodBacking(tier),targetRing=tier==MUSIC_MOOD_CRISIS?gain*.001f*InterlockedCompareExchange(&ringRequest,0,0):0;
    if(!quiet && !muffled && slot<0 && base==1 && !ringVoice){
        int fading=0;for(int q=0;q<VOICE_COUNT;q++)fading|=voice[q]>0;if(!fading)return;
    }
    for(int i=0;i<n;i++){
        base+=(targetBase-base)*.00053f;if(fabsf(base-targetBase)<.0001f)base=targetBase;
        l[i]*=base;r[i]*=base;
    }
    /* At steady state the six inaudible rooms cost no per-sample work.
       Theme changes overlap outgoing/incoming PCM instead of hard cuts. */
    for(int q=0;q<VOICE_COUNT;q++){
        float goal=q==CRISIS_SLOT?(tier==MUSIC_MOOD_CRISIS?.84f*gain:0):
                   q==slot?(tier==MUSIC_MOOD_CRISIS?.68f:1.f)*gain:0;if(!voice[q]&&!goal)continue;
        const float *ql=q==CRISIS_SLOT?crisis[0]:materialPCM[q][0];
        const float *qr=q==CRISIS_SLOT?crisis[1]:materialPCM[q][1];
        for(int i=0;i<n;i++){
            voice[q]+=(goal-voice[q])*.00053f;
            if(voice[q]<.00002f&&!goal){voice[q]=0;break;}
            l[i]+=ql[pos[q]]*voice[q];r[i]+=qr[pos[q]]*voice[q];
            if(++pos[q]==MUSIC_MOOD_FRAMES)pos[q]=0;
        }
    }
    /* Ease only the score bus into a low-pass pocket. Threats, UI and
       contact sounds retain their position and full bandwidth. */
    if(quiet || muffled>0)for(int i=0;i<n;i++){
        muffled+=((float)quiet-muffled)*(quiet?.0013f:.0005f);
        if(!quiet && muffled<.0001f)muffled=0;
        lowL+=.135f*(l[i]-lowL);lowR+=.135f*(r[i]-lowR);
        l[i]+=muffled*(.29f*lowL-l[i]);r[i]+=muffled*(.29f*lowR-r[i]);
    }
    for(int i=0;i<n;i++){
        ringVoice+=(targetRing-ringVoice)*.00015f;
        if(!targetRing && ringVoice<.00002f)ringVoice=0;
        if(ringVoice){float v=ring[ringPos++]*ringVoice*(1-.69f*muffled);l[i]+=v;r[i]+=v;if(ringPos==MUSIC_MOOD_RATE)ringPos=0;}
    }
}
#endif
