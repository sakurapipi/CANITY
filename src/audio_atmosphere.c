#include "common.h"
#include "audio.h"
/* Two original, non-verbal laughs. Formants excited by a glottal pulse make
   audible HA syllables (not a pitched beep); no voice/sample recording. */
static void makeLaugh(short* out,int frames,int light,int rate){
    static const float when[2][5]={{.048f,.245f,.455f,.687f,2},{.027f,.171f,.316f,.531f,.720f}};
    static const float length[2][5]={{.158f,.155f,.181f,.241f,0},{.115f,.107f,.143f,.122f,.192f}};
    static const float pitches[2][5]={{153,143,132,110,100},{236,269,238,292,213}};
    static const float form[2][3]={{615,1005,1900},{790,1510,2390}};
    float z1[3]={0},z2[3]={0},a[3],b[3],send[3],phase=.22f;
    for(int k=0;k<3;k++){
        float radius=expf(-3.14159265f*(k==0?80:k==1?115:170)/rate);
        a[k]=2*radius*cosf(6.28318531f*form[light][k]/rate);b[k]=radius*radius;
        send[k]=(1-radius)*(k==0?1.0f:k==1?.86f:.47f);
    }
    unsigned rng=71039u+light;
    float breath=0,prev=0;
    for(int i=0;i<frames;i++){
        float t=(float)i/rate,env=0,f0=125,asp=0;
        for(int k=0;k<(light?5:4);k++){
            float u=(t-when[light][k])/length[light][k];
            if(u>=0 && u<1){
                env=sinf(3.14159265f*u)*(.96f-.22f*u);
                f0=pitches[light][k]*(1.22f-.38f*u+.021f*sinf(33*t));
                asp=.25f*expf(-u*13.f)+.035f;
                break;
            }
        }
        rng=rng*1664525u+1013904223u;
        float white=(float)(rng>>8)/8388608.f-1;breath+=.14f*(white-breath);
        phase+=f0/rate;if(phase>=1)phase-=1;
        /* Asymmetrical opening/closure, softened cusp and aspiration. */
        float wave=phase<.34f?.5f-.5f*cosf(3.14159265f*phase/.34f):expf(-10.8f*(phase-.34f));
        float source=(wave-prev)*23.f+asp*(white-breath);prev=wave;
        float voiced=0;for(int k=0;k<3;k++){
            float y=source*send[k]+a[k]*z1[k]-b[k]*z2[k];z2[k]=z1[k];z1[k]=y;voiced+=y;
        }
        float v=env*(.43f*(wave-.27f)+voiced*1.8f+asp*.95f*breath);
        /* Slight, separately bounded room reflection; preserve localization. */
        int echo=(int)((light?.062f:.078f)*rate);
        float ret=i>=echo?.14f*out[i-echo]/32768.f:0;
        float fade=fminf(1,(frames-1-i)/(.025f*rate));
        out[i]=(short)(32767.f*fade*(.76f*tanhf(v*2.9f)+ret));
    }
}
#ifdef CANITY_WEB
EMSCRIPTEN_KEEPALIVE const short* CanityLaughPCM(int light) {
    static short pcm[2][22050];static unsigned ready;
    light=!!light;
    if(!(ready&(1u<<light))){makeLaugh(pcm[light],22050,light,22050);ready|=1u<<light;}
    return pcm[light];
}
#endif
/* Startup/offline synthesis only. The render callback consumes immutable PCM. */
void AudioBuildAtmosphere(short* output,int frames,int kind,int rate) {
    if(!output || frames<1 || rate<1)return;
    if(kind==SFX_HUNTER_VOICE-SFX_IMPACT || kind==SFX_LIGHT_LAUGH-SFX_IMPACT){makeLaugh(output,frames,kind==SFX_LIGHT_LAUGH-SFX_IMPACT,rate);return;}
    unsigned seed=19273u+(unsigned)kind*7919u;
    float low=0,previous=0;
    for(int i=0;i<frames;i++) {
        float t=(float)i/rate,pi=3.14159265f,v=0;
        seed=seed*1664525u+1013904223u;
        float noise=(float)(seed>>8)/8388608.0f-1;
        low+=(noise-low)*.08f;
        float high=noise-previous;previous=noise;
        switch(kind) {
        case SFX_RELAY_LOW-SFX_IMPACT:
        case SFX_RELAY_RISE-SFX_IMPACT:
        case SFX_RELAY_LOAD-SFX_IMPACT:
        case SFX_RELAY_LIMIT-SFX_IMPACT:{
            float hz=83.f+31.f*(kind+SFX_IMPACT-SFX_RELAY_LOW);
            float phase=2*pi*t*(hz+27*t);
            float gain=fminf(1,t*94.f)*fmaxf(0,1-t/.156f);
            v=(.45f*sinf(phase)+.19f*sinf(phase*2.02f)+.12f*low)*gain;
            break;
        }
        case SFX_HUNTER_STEP_2 - SFX_IMPACT:
            v = (sinf(2*pi*94*t)*.52f + low*.48f) * expf(-t*24);
            break;
        case SFX_HUNTER_STEP_3 - SFX_IMPACT:
            v = (sinf(2*pi*280*t)*.28f + high*.36f) * expf(-t*32);
            break;
        case SFX_COLLECTOR_STEP - SFX_IMPACT:
            v = (sinf(2*pi*1180*t)*.15f + high*.12f) * expf(-t*44);
            break;
        case 0:v=sinf(2*pi*(33*t+3*(1-expf(-t*18))))*expf(-t*6);break;
        case 1:v=(sinf(2*pi*62*t)*expf(-t*24)+sinf(2*pi*56*(t-.22f))*expf(-fabsf(t-.22f)*28)*.7f)*.7f;break;
        case 2:v=(high*.24f+sinf(2*pi*(1700*t+500*t*t))*.13f)*expf(-t*3);break;
        case 3:v=sinf(2*pi*(1600*t+80*(1-expf(-t*12))))*expf(-t*20);break;
        case 4:v=low*.9f*sinf(pi*fminf(1,t/.7f))*expf(-t*1.4f);break;
        case 5:v=(sinf(2*pi*50*t)*.55f+sinf(2*pi*100*t)*.2f+low*.1f)*(.8f+.2f*sinf(2*pi*7*t));break;
        case 6:v=low*sinf(2*pi*13*t)*expf(-t*2)*1.2f;break;
        case 7:v=(high*.18f+sinf(2*pi*320*t)*.1f)*expf(-t*7)*(.5f+.5f*sinf(2*pi*29*t));break;
        case 8:v=(sinf(2*pi*2131*t)+sinf(2*pi*2877*t)+high*.6f)*expf(-t*10)*.2f;break;
        case 9:v=(sinf(2*pi*(410*t+90*t*t))*.4f+high*.1f)*expf(-t*2);break;
        case 10:v=low*(.2f+.8f*sinf(pi*fminf(1,t)))*.9f;break;
        case 12: {
            /* Exactly two short pulses inside one voice, with soft envelopes. */
            float age=t<.22f?t:t-.22f;
            if(t<.085f || (t>=.22f && t<.305f))
                v=sinf(2*pi*1320*age)*.35f*sinf(pi*age/.085f);
            break;
        }
        }
        float end=(float)(frames-i)/rate;
        float envelope=fminf(1,t/.004f)*fminf(1,end/.04f);
        v=tanhf(v*envelope)*.75f;
        output[i]=(short)(v*32767);
    }
}
