/* Original four-second musical stems, authored as notes and rhythm rather
   than tied to the score provider. Production Web and Windows use the same
   PCM; no decode, asset fetch or synthesis work in the audio callback. */
#include "music_mood.h"

int MusicMoodTier(int previous,float sanity,float maximum) {
    static const float enter[]={.70f,.50f,.30f};
    static const float recover[]={.73f,.53f,.33f};
    if(previous<0 || previous>=MUSIC_MOOD_COUNT)previous=MUSIC_MOOD_CLEAN;
    if(!isfinite(sanity) || !isfinite(maximum) || maximum<=0)return MUSIC_MOOD_CLEAN;
    float ratio=sanity/maximum;
    while(previous<MUSIC_MOOD_CRISIS && ratio<enter[previous])++previous;
    while(previous>MUSIC_MOOD_CLEAN && ratio>=recover[previous-1])--previous;
    return previous;
}

float MusicMoodBacking(int tier) {
    static const float bed[MUSIC_MOOD_COUNT]={1.0f,.96f,.81f,.38f};
    return tier>=0 && tier<MUSIC_MOOD_COUNT ? bed[tier] : 1.0f;
}

typedef struct { float at,length,hz,gain,over; } MoodNote;
static const MoodNote unease[]={
    {.06f,.76f,110.0f,.080f,.19f},{1.06f,.76f,164.81f,.052f,.20f},
    {2.06f,.76f,110.0f,.080f,.19f},{3.06f,.76f,130.81f,.049f,.19f}
};
static const MoodNote fractured[]={
    {.04f,.58f,110.f,.108f,.25f},{.79f,.40f,116.54f,.087f,.31f},
    {1.54f,.38f,155.56f,.100f,.27f},{2.04f,.58f,110.f,.108f,.25f},
    {2.79f,.40f,116.54f,.087f,.31f},{3.54f,.38f,155.56f,.100f,.27f}
};
static const MoodNote crisis[]={
    {.004f,.23f,220.f,.23f,.30f},{.234f,.15f,207.65f,.19f,.40f},
    {.405f,.33f,155.56f,.22f,.32f},{.825f,.24f,233.08f,.21f,.29f},
    {1.054f,.16f,207.65f,.18f,.40f},{1.280f,.34f,155.56f,.21f,.31f},
    {1.755f,.23f,220.f,.23f,.30f},{1.986f,.15f,207.65f,.19f,.40f},
    {2.160f,.35f,155.56f,.23f,.34f},{2.550f,.24f,233.08f,.21f,.29f},
    {2.785f,.15f,207.65f,.19f,.40f},{3.015f,.29f,155.56f,.22f,.32f},
    {3.465f,.38f,116.54f,.20f,.30f}
};
static float samples[MUSIC_MOOD_COUNT-1][MUSIC_MOOD_FRAMES];
static unsigned prepared;

const float* MusicMoodBed(int tier) {
    if(tier<=MUSIC_MOOD_CLEAN || tier>=MUSIC_MOOD_COUNT)return NULL;
    const unsigned bit=1u<<tier;
    float *out=samples[tier-1];
    if(prepared&bit)return out;
    const MoodNote *notes=tier==MUSIC_MOOD_UNEASY?unease:tier==MUSIC_MOOD_FRACTURED?fractured:crisis;
    const int n=tier==MUSIC_MOOD_UNEASY?(int)(sizeof unease/sizeof *unease):
                tier==MUSIC_MOOD_FRACTURED?(int)(sizeof fractured/sizeof *fractured):
                (int)(sizeof crisis/sizeof *crisis);
    for(int i=0;i<n;++i){
        const MoodNote *a=&notes[i];
        int start=(int)(a->at*MUSIC_MOOD_RATE),length=(int)(a->length*MUSIC_MOOD_RATE);
        for(int j=0;j<length && start+j<MUSIC_MOOD_FRAMES;++j){
            float t=(float)j/MUSIC_MOOD_RATE;
            float env=fminf(1,t/(tier==MUSIC_MOOD_CRISIS?.012f:.035f));
            env*=fminf(1,(a->length-t)/.13f)*(1-t*.80f/a->length);
            float phase=6.28318530718f*a->hz*t;
            float tone=sinf(phase)+a->over*sinf(phase*(tier==MUSIC_MOOD_UNEASY?2.0f:2.016f));
            if(tier==MUSIC_MOOD_CRISIS)tone+=.33f*sinf(.5f*phase)+.18f*sinf(3.03f*phase);
            out[start+j]+=tone*a->gain*env;
        }
    }
    if(tier>=MUSIC_MOOD_FRACTURED)for(int i=0;i<MUSIC_MOOD_FRAMES;++i){
        float t=(float)i/MUSIC_MOOD_RATE;
        /* Exactly periodic fundamental and envelope; seamless at wrap. */
        float env=.5f-.5f*cosf(t*1.57079632679f);
        out[i]+=env*(.028f*sinf(t*345.5751919f)+.026f*sinf(t*367.5663405f));
    }
    prepared|=bit;
    return out;
}

#ifdef CANITY_WEB
/* Return one native-rate four-second loop for Web Audio. JS copies it into
   its own AudioBuffer (and lets the browser resample, if necessary). */
EMSCRIPTEN_KEEPALIVE const float* CanityMoodBed(int tier) { return MusicMoodBed(tier); }
#else
static volatile LONG request=0;
static float voice[MUSIC_MOOD_COUNT],base=1;
static unsigned pos[MUSIC_MOOD_COUNT];
static int lastTier=-1;
void MusicMoodInit(void) {for(int i=1;i<MUSIC_MOOD_COUNT;++i)MusicMoodBed(i);}
void MusicMoodPublish(int tier,float gain,int paused,int dry) {
    if(tier<0 || tier>=MUSIC_MOOD_COUNT)tier=0;
    if(!(gain>=0))gain=0;
    if(gain>1)gain=1;
    InterlockedExchange(&request,(LONG)((unsigned)tier|((unsigned)(gain*1000+.5f)<<2)|
                        (paused?1u<<12:0)|(dry?1u<<13:0)));
}
void MusicMoodMix(float* left,float* right,int frames) {
    unsigned packed=(unsigned)InterlockedCompareExchange(&request,0,0);
    int tier=packed&3u,dry=(packed>>13)&1u;
    float gain=((packed>>2)&1023u)*.001f;
    if(dry) {
        base=1;lastTier=-1;
        memset(voice,0,sizeof voice);
        return;
    }
    if((packed&(1u<<12)) && gain==0)return; /* paused transport resumes at the same phrase */
    if(tier==0 && lastTier<=0 && base==1 && voice[1]+voice[2]+voice[3]==0)return;
    if(tier!=lastTier && tier)pos[tier]=0;
    lastTier=tier;
    float target=MusicMoodBacking(tier);
    /* About 85 ms to 95% of the new mix; no waveform/rate discontinuity.
       Existing base is already mastered. Only these new stems need gain. */
    const float speed=.0016f;
    float goals[MUSIC_MOOD_COUNT]={0,0,0,0};goals[tier]=gain;
    for(int i=0;i<frames;++i) {
        base+=(target-base)*speed;
        if(fabsf(base-target)<.0001f)base=target;
        float layer=0;
        for(int q=1;q<MUSIC_MOOD_COUNT;++q) {
            voice[q]+=(goals[q]-voice[q])*speed;
            if(voice[q]<.0001f && goals[q]==0){voice[q]=0;continue;}
            layer+=samples[q-1][pos[q]++]*voice[q];
            if(pos[q]==MUSIC_MOOD_FRAMES)pos[q]=0;
        }
        /* Keep the motif legible without boosting the shared sound-effects bus. */
        left[i]=left[i]*base+layer;right[i]=right[i]*base+layer;
    }
}
#endif
