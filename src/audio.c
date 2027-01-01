/* Windows endpoint and voice mixing. The bank, music routing and decoder own separate state. */
#include "common.h"
#include "audio.h"
#include "vertical258.h"
#include "state.h"
#include "loop_api.h"
#include "player_api.h"
#include "world_api.h"
#include "present_api.h"
#include "music_proc.h"
#include "music_pcm.h"
#include "music_mood.h"
#include "music.h"


/* ------------------------------------------------------------------ */
/* 音效：程序化合成 + 软件混音（不依赖任何素材文件）                    */
/* ------------------------------------------------------------------ */

#include "audio_bank.h"
#define AUDIO_RATE CANITY_BANK_RATE
#define AUDIO_BUFS 3
#define AUDIO_SAMPLES 1024
#define MAX_VOICES 8
/* 音乐总线输出的是 [-1,1] 浮点，留约 2dB 余量和音效叠加。
   采样率必须和 music_proc.c 一致，否则音高会整体跑调。 */
#define MUSIC_MIX_SCALE 26214.0f
typedef char AudioMusicRateMustMatch[(AUDIO_RATE == MUSIC_PROC_RATE) ? 1 : -1];

/* ==================================================================
 * 2026-11-06（v2.4-beta B02）：**Voice 增加声像**
 * ------------------------------------------------------------------
 * 原来 MixInto 把所有音效累加进一个单声道 mix[]，然后左右各拷一份 ——
 * 于是任何声音都来自"正前方"，玩家听不出怪在左边还是右边。
 *
 * 现在每路 voice 带一对左右增益：
 *   · 居中音（PlaySfx：菜单、成就、提示）= 1.0 / 1.0 → 和以前完全一样
 *   · 世界音（AudioPlayWorld）= 常量功率声像 × 距离衰减
 * 声像每缓冲重算一次，并在缓冲内**逐采样插值**，
 * 所以转身时不会"啪"地跳到另一侧。
 * ================================================================ */
typedef struct {
    const short* data;
    int len, pos;
    float vol;
    int active;
    /* B02：声像 */
    int   useWorld;      /* 1 = 每缓冲按世界坐标重算增益 */
    float srcX, srcY;
    float maxDist;       /* 超过这个距离完全听不见 */
    float gainL, gainR;  /* 当前增益（含距离衰减），逐采样插值 */
    int   archivePreview;
    int   priority;      /* 越大越重要；满员时低优先级被抢 */
    float filterAlpha,filtered;
} Voice;

static Voice g_voices[MAX_VOICES];
static HWAVEOUT g_wave = NULL;
static WAVEHDR g_hdr[AUDIO_BUFS];
static short g_pcm[AUDIO_BUFS][AUDIO_SAMPLES * 2];
static HANDLE g_audioEvent = NULL;
static HANDLE g_audioThread = NULL;
static volatile LONG g_audioQuit = 0;
static volatile LONG g_audioFailure;
static CRITICAL_SECTION g_audioLock;
static int g_audioOn = 0;
static int g_audioLockReady=0;
static DWORD audioRetryAt=0;
/* Device liveness is transport progress, not amplitude (a muted/paused
   game still consumes buffers). This clock also detects drivers that stop
   returning buffers without posting an error. Only main owns the handles. */
static volatile LONG audioProgressAt;
static int audioClosing;
#ifdef CANITY_LOCAL_RENEWAL
static volatile LONG probeFault,probeSilent,probeBlocks,probePeak;
static int probeStarts;
#endif


static void AudioCallback(HWAVEOUT h, UINT msg, DWORD_PTR inst, DWORD_PTR p1, DWORD_PTR p2) {
    (void)h; (void)inst; (void)p1; (void)p2;
    if (msg == WOM_DONE && g_audioEvent) SetEvent(g_audioEvent);
}

/* ---------------- B02：监听者（玩家）快照 ---------------- */
static float s_lisX = 0.0f, s_lisY = 0.0f;
static float s_lisDirX = 1.0f, s_lisDirY = 0.0f;
static int   s_lisValid = 0;

void AudioUpdateListener(float px, float py, float dx, float dy) {
    /* **必须在 g_audioOn 之前挡住**：没有 InitAudio 时
       g_audioLock 是未初始化的临界区，进它会让进程直接崩 ——
       而 test_runtime 就是在这种环境下跑的（它只做逻辑，不开声音）。 */
    if (!g_audioOn) return;
    /* 只由游戏线程调用；和混音线程抢一次锁，代价可忽略（每帧一次） */
    EnterCriticalSection(&g_audioLock);
    s_lisX = px; s_lisY = py;
    s_lisDirX = dx; s_lisDirY = dy;
    s_lisValid = 1;
    LeaveCriticalSection(&g_audioLock);
}

/* ==================================================================
 * 2026-11-06（B02 修正）：**峰值归一化声像**
 * ------------------------------------------------------------------
 * 第一版用的是常量功率（cos/sin × √2）。它听着"专业"，但有个硬伤：
 *
 *     正前方   → 1.00 / 1.00
 *     正侧方   → 1.41 / 0.00     ← 响的那一侧被放大了 41%
 *
 * 近距离时 att≈1，声音本来就接近满幅；再把一侧放大 41% 就直接撞上
 * 混音末尾的硬限幅，那一侧波形被**压平** ——
 * 左右电平差（ILD）被抹掉，于是"越近越分不清左右"。
 *
 * 这正是实测到的现象。改法：**峰值恒为 1.0**，只砍不增。
 *     正前方   → 1.00 / 1.00     （和以前完全一样）
 *     正侧方   → 1.00 / 0.00
 * 代价是极侧方总能量略低（−3dB），但换来的是：
 *   · 不引入任何新的削波
 *   · 侧方的电平差是**满量程**的，分辨力最大
 * 对"听出怪在哪边"这件事，ILD 比等功率曲线重要得多。
 * ================================================================== */
static void PanGains(float pan, float att, float* gl, float* gr) {
    if (pan < -1.0f) pan = -1.0f;
    if (pan >  1.0f) pan =  1.0f;
    /* **只砍不增**的 balance：max(L,R) 恒为 1.0。
       注意不能写成 (1-pan)/(1+pan) —— 那样极右侧会变成 2.0，
       又回到放大 → 削波 → 分不清左右的老问题。 */
    float l = (pan > 0.0f) ? (1.0f - pan) : 1.0f;
    float r = (pan < 0.0f) ? (1.0f + pan) : 1.0f;
    *gl = l * att;
    *gr = r * att;
}

/* ==================================================================
 * 2026-11-06（B02）：**纯函数**，不读全局、不加锁、不碰 Steam。
 * ------------------------------------------------------------------
 * 存在的理由和 R8 的 SteamZoneCloudDecide 一样：让"数学对不对"
 * 可以被单元测试钉住，这样试听时你只需要判断"手感对不对"，
 * 不用替我排查"是不是根本没实现对"。
 * ================================================================== */
void AudioComputeGains(float lisX, float lisY, float lisDirX, float lisDirY,
                       float srcX, float srcY, float maxDist,
                       float* outL, float* outR) {
    float dx = srcX - lisX;
    float dy = srcY - lisY;
    float dist = sqrtf(dx * dx + dy * dy);

    /* 距离衰减：线性到 maxDist，再平方一下让近处更突出 */
    float maxD = (maxDist > 1.0f) ? maxDist : 1.0f;
    float att = 1.0f - dist / maxD;
    if (att < 0.0f) att = 0.0f;
    att = att * att;

    /* 声像：把"从玩家指向声音"的向量投到玩家右向量上。
       右向量 = (-dirY, dirX)，和 raycaster 的 camera plane 一致。 */
    float pan = 0.0f;
    if (dist > 0.001f) {
        float rx = -lisDirY, ry = lisDirX;
        pan = (dx * rx + dy * ry) / dist;
        if (pan >  1.0f) pan =  1.0f;
        if (pan < -1.0f) pan = -1.0f;
    }
    PanGains(pan, att, outL, outR);
}

/* 算一路世界音的当前目标增益。调用时已持有 g_audioLock。 */
static void WorldGains(const Voice* vo, float* gl, float* gr) {
    if (!s_lisValid) { PanGains(0.0f, 1.0f, gl, gr); return; }
    AudioComputeGains(s_lisX, s_lisY, s_lisDirX, s_lisDirY,
                      vo->srcX, vo->srcY, vo->maxDist, gl, gr);
}

/* ==================================================================
 * 软限幅（B02 修正）
 * ------------------------------------------------------------------
 * 硬钳位会把波形**压平**，而压平之后就再也分不出两边电平差 ——
 * 这正是"越近越分不清左右"的第二个来源（8 路叠加时更容易撞上）。
 *
 * 这里在 26000 以上做渐近压缩：超过得越多，压得越狠，
 * 但**不会**变成一条水平线，ILD 得以保留。
 * 纯整数运算，每采样 2 次分支，代价可以忽略。
 * ================================================================ */
static int SoftClip(int v) {
    const int knee = 26000;
    const int span = 6767;                 /* knee + span = 32767 */
    if (v > knee) {
        int over = v - knee;
        v = knee + (over * span) / (over + span);
        if (v > 32767) v = 32767;
    } else if (v < -knee) {
        int over = -v - knee;
        v = -(knee + (over * span) / (over + span));
        if (v < -32768) v = -32768;
    }
    return v;
}

static void MixInto(short* out) {
    /* 音效按每路的左右增益分开累加（B02）；音乐自带声像，直接进立体声总线。 */
    static int mixL[AUDIO_SAMPLES];
    static int mixR[AUDIO_SAMPLES];
    static float musicL[AUDIO_SAMPLES];
    static float musicR[AUDIO_SAMPLES];
    int i;

    for (i = 0; i < AUDIO_SAMPLES; i++) {
        mixL[i] = mixR[i] = 0;
        musicL[i] = musicR[i] = 0.0f;
    }
    MusicProcMix(musicL, musicR, AUDIO_SAMPLES);
    MusicPcmMix(musicL, musicR, AUDIO_SAMPLES);
    MusicMoodMix(musicL,musicR,AUDIO_SAMPLES);

    /* Never wait for a producer in the render callback. Keep the music bus
       running and retry voices next block if the producer briefly owns it. */
    float sfxVolume=volumeF;
    int voicesLocked=TryEnterCriticalSection(&g_audioLock);
    if(voicesLocked) {
    for (int v = 0; v < MAX_VOICES; v++) {
        Voice* vo = &g_voices[v];
        if (!vo->active) continue;

        /* 世界音：每缓冲重算目标增益，再在缓冲内逐采样插值过去。
           这就是"转身时声像平滑变化" —— 不做插值会听到台阶。 */
        float tgtL = vo->gainL, tgtR = vo->gainR;
        if (vo->useWorld) WorldGains(vo, &tgtL, &tgtR);

        float dl = (tgtL - vo->gainL) / (float)AUDIO_SAMPLES;
        float dr = (tgtR - vo->gainR) / (float)AUDIO_SAMPLES;

        for (i = 0; i < AUDIO_SAMPLES; i++) {
            if (vo->pos >= vo->len) { vo->active = 0; break; }
            float sample=vo->data[vo->pos++];
            if(vo->filterAlpha>0){
                vo->filtered+=vo->filterAlpha*(sample-vo->filtered);
                sample=vo->filtered;
            }
            int smp = (int)(sample * vo->vol * sfxVolume);
            mixL[i] += (int)(smp * vo->gainL);
            mixR[i] += (int)(smp * vo->gainR);
            vo->gainL += dl;
            vo->gainR += dr;
        }
        vo->gainL = tgtL;
        vo->gainR = tgtR;
    }
    LeaveCriticalSection(&g_audioLock);
    }

    for (i = 0; i < AUDIO_SAMPLES; i++) {
        int l = mixL[i] + (int)(musicL[i] * MUSIC_MIX_SCALE);
        int r = mixR[i] + (int)(musicR[i] * MUSIC_MIX_SCALE);
        out[i * 2] = (short)SoftClip(l);
        out[i * 2 + 1] = (short)SoftClip(r);
    }
}

/* QA can zero the hardware copy after observing the real mixed PCM.
   Normal opens never enter this path. No system volume/device changes. */
static void OutputBlock(int i){
    MixInto(g_pcm[i]);
#ifdef CANITY_LOCAL_RENEWAL
    if(probeSilent){
        LONG peak=0;
        for(int j=0;j<2*AUDIO_SAMPLES;j++){int v=abs((int)g_pcm[i][j]);if(v>peak)peak=v;}
        if(peak>probePeak)InterlockedExchange(&probePeak,peak);
        InterlockedIncrement(&probeBlocks);
        memset(g_pcm[i],0,sizeof(g_pcm[i]));
    }
#endif
}

static DWORD WINAPI AudioThreadMain(LPVOID param) {
    (void)param;
    while (!g_audioQuit) {
        WaitForSingleObject(g_audioEvent, 100);
        if(g_audioQuit)break;
#ifdef CANITY_LOCAL_RENEWAL
        if(probeFault==1)continue; /* endpoint stops returning buffers, no write error */
#endif
        for (int i = 0; i < AUDIO_BUFS; i++) {
            if (g_hdr[i].dwFlags & WHDR_DONE) {
                OutputBlock(i);
#ifdef CANITY_LOCAL_RENEWAL
                if(probeFault==2){InterlockedExchange(&g_audioFailure,1);return 0;}
#endif
                g_hdr[i].dwFlags &= ~WHDR_DONE;
                if(waveOutWrite(g_wave,&g_hdr[i],sizeof(WAVEHDR))!=MMSYSERR_NOERROR){
                    InterlockedExchange(&g_audioFailure,1);
                    return 0;
                }
                InterlockedExchange(&audioProgressAt,(LONG)GetTickCount());
            }
        }
    }
    return 0;
}

/* ==================================================================
 * 2026-11-06（v2.4-beta B02）：**统一的 voice 分配器**
 * ------------------------------------------------------------------
 * 两条来路：
 *   PlaySfx        → useWorld=0，增益 1.0/1.0（和以前完全一样）
 *   AudioPlayWorld → useWorld=1，增益每缓冲按世界坐标重算
 *
 * 抢占规则：
 *   priority < 0（PlaySfx 旧行为）→ 全忙时抢第 0 路（保持原样）
 *   priority >= 0               → 只抢**优先级更低**的那一路；
 *                                 抢不到就丢弃本次音效
 * 为什么：破门石的冲击声被一只路过的脚步挤掉，玩家会觉得"这游戏在骗我"。
 * ================================================================ */
static void AudioStartVoice(const short* data, int len, float vol,
                            int useWorld, float sx, float sy, float maxDist,
                            int priority, int preview,float cutoff) {
    if (!g_audioOn || !data || len <= 0 || vol <= 0.001f) return;

    EnterCriticalSection(&g_audioLock);
    if(useWorld && s_lisValid){
        float range=maxDist>1?maxDist:16;
        if(Dist2(sx,sy,s_lisX,s_lisY)>=range*range){LeaveCriticalSection(&g_audioLock);return;}
    }
    int slot = -1;
    for (int i = 0; i < MAX_VOICES; i++) if (!g_voices[i].active) { slot = i; break; }

    if (slot < 0) {
        if (priority < 0) {
            slot = 0;                       /* 旧行为：全忙就抢第一路 */
        } else {
            int worst = -1, worstPri = 0x7FFFFFFF;
            for (int i = 0; i < MAX_VOICES; i++) {
                if (g_voices[i].priority < worstPri) { worstPri = g_voices[i].priority; worst = i; }
            }
            if (worst >= 0 && priority > worstPri) slot = worst;
            else { LeaveCriticalSection(&g_audioLock); return; }   /* 丢弃，别挤掉更重要的 */
        }
    }

    g_voices[slot].data = data;
    g_voices[slot].len = len;
    g_voices[slot].pos = 0;
    g_voices[slot].filtered=0;
    g_voices[slot].filterAlpha=cutoff>0?1-expf(-6.2831853f*cutoff/AUDIO_RATE):0;
    g_voices[slot].vol = vol;
    g_voices[slot].active = 1;
    g_voices[slot].useWorld = (useWorld && s_lisValid) ? 1 : 0;
    g_voices[slot].srcX = sx;
    g_voices[slot].srcY = sy;
    g_voices[slot].maxDist = (maxDist > 1.0f) ? maxDist : 16.0f;
    g_voices[slot].priority = (priority < 0) ? 0 : priority;
    g_voices[slot].archivePreview=preview;

    if (g_voices[slot].useWorld) {
        /* 出生时直接给到目标增益，避免第一缓冲从 0 淡入 */
        WorldGains(&g_voices[slot], &g_voices[slot].gainL, &g_voices[slot].gainR);
    } else {
        g_voices[slot].gainL = 1.0f;
        g_voices[slot].gainR = 1.0f;
    }
    LeaveCriticalSection(&g_audioLock);
}

/* 世界音效：带位置、带距离衰减、带优先级。
   maxDist 之外完全听不见（内部按平方衰减）。 */
#include "airlock.h"
#include "sound_propagation.h"
void AudioPlayWorld(int id, float x, float y, float vol, float maxDist, int priority) {
    float dx,dy,cutoff=0;
    int portal=AirP6Acoustic(&x,&y,&vol);if(!portal)return;
    int path=portal<0?VHAudible(posX,posY,x,y,&dx,&dy):0;
    if(!path&&!air.phase&&!SoundPropRouteWorld(posX,posY,&x,&y,maxDist))return;
    if(path){
        float dz=VerticalHeight(x,y)-VerticalHeight(posX,posY);
        x=posX+dx;y=posY+dy;
        vol*=fmaxf(0,1-fabsf(dz)/fmaxf(maxDist,1.f));
        if(path==2){vol*=.1585f;cutoff=dz>0?750.f:540.f;}
    }
    WristWorldSound(x,y,vol,maxDist);
    const short* data = NULL;
    int len = 0;
    if (volumeF<=0 || !AudioBankLookup(id, &data, &len)) return;
    if(priority>=2 && Dist2(x,y,s_lisX,s_lisY)<36){
        if(id==SFX_HUNTER_VOICE || id==SFX_LIGHT_LAUGH)MusicDuck(1.18f,.24f);
        else MusicDuck(.9f,.35f);
    }
    AudioStartVoice(data, len, vol, 1, x, y, maxDist, priority,0,cutoff);
}

void PlaySfx(int id,float volume) {
    if(volumeF<=0)return;
    if(id==SFX_SCREAM || id==SFX_WARDEN || id==SFX_GLASS || id==SFX_IMPACT)MusicDuck(.8f,.3f);
    const short* data=NULL;int length=0;
    if(!AudioBankLookup(id,&data,&length))return;
    AudioStartVoice(data,length,volume,0,0,0,1,id==SFX_LOW_BATTERY?6:id==SFX_STEP?0:2,0,0);
}


void AudioArchiveStop(void){
    if(!g_audioLockReady)return;
    EnterCriticalSection(&g_audioLock);
    for(int i=0;i<MAX_VOICES;i++)if(g_voices[i].archivePreview)g_voices[i].active=0;
    LeaveCriticalSection(&g_audioLock);
}
void AudioArchivePlay(int id){
    AudioArchiveStop();if(volumeF<=0)return;
    const short *pcm=NULL;int length=0;
    if(AudioBankLookup(id,&pcm,&length))AudioStartVoice(pcm,length,.66f,0,0,0,1,2,1,0);
}
#if defined(CANITY_LOCAL_RENEWAL) || defined(CANITY_TEST_MIXER)
/* Local-only cold-start diagnostic sink. It uses the same mixer and SFX
   buffers as waveOutWrite, without opening a device or affecting a live mix. */
int AudioOfflineStart(void){
    if(g_wave||g_audioOn||g_audioThread)return 0;
    AudioBankPrepare();
    if(!g_audioLockReady){InitializeCriticalSection(&g_audioLock);g_audioLockReady=1;}
    g_audioOn=1;
    return AUDIO_SAMPLES;
}
int AudioOfflineBlock(short *dst,int sampleCapacity){
    if(g_wave||g_audioThread||!g_audioOn||sampleCapacity<2*AUDIO_SAMPLES)return 0;
    MixInto(dst);return AUDIO_SAMPLES;
}
void AudioOfflineEnd(void){if(!g_wave&&!g_audioThread)g_audioOn=0;}
#endif

void InitAudio(void) {
    if(g_audioOn || g_wave || audioClosing)return;
    /* Drop a stale completion or one-shot after endpoint loss. The music
       playhead is owned by the decoder and must survive the reset. */
    memset(g_voices,0,sizeof g_voices);
    s_lisValid=0;
    InterlockedExchange(&g_audioFailure,0);
    InterlockedExchange(&g_audioQuit,0);
    AudioBankPrepare();
    if(!g_audioLockReady){InitializeCriticalSection(&g_audioLock);g_audioLockReady=1;}
    if(!g_audioEvent)g_audioEvent=CreateEvent(NULL,FALSE,FALSE,NULL);
    if(!g_audioEvent){ShutdownAudio();return;}
    WAVEFORMATEX fmt;memset(&fmt,0,sizeof(fmt));
    fmt.wFormatTag=WAVE_FORMAT_PCM;fmt.nChannels=2;fmt.nSamplesPerSec=AUDIO_RATE;
    fmt.wBitsPerSample=16;fmt.nBlockAlign=4;fmt.nAvgBytesPerSec=AUDIO_RATE*4;
    MMRESULT result=waveOutOpen(&g_wave,WAVE_MAPPER,&fmt,(DWORD_PTR)AudioCallback,0,CALLBACK_FUNCTION);
    if(result!=MMSYSERR_NOERROR) {
        g_wave=NULL;
        for(UINT device=0;device<waveOutGetNumDevs();device++) {
            result=waveOutOpen(&g_wave,device,&fmt,(DWORD_PTR)AudioCallback,0,CALLBACK_FUNCTION);
            if(result==MMSYSERR_NOERROR)break;
            g_wave=NULL;
        }
    }
    if(!g_wave){ShutdownAudio();return;}
    for(int i=0;i<AUDIO_BUFS;i++) {
        memset(&g_hdr[i],0,sizeof(g_hdr[i]));g_hdr[i].lpData=(LPSTR)g_pcm[i];
        g_hdr[i].dwBufferLength=sizeof(g_pcm[i]);
        if(waveOutPrepareHeader(g_wave,&g_hdr[i],sizeof(WAVEHDR))!=MMSYSERR_NOERROR){ShutdownAudio();return;}
        OutputBlock(i);
        if(waveOutWrite(g_wave,&g_hdr[i],sizeof(WAVEHDR))!=MMSYSERR_NOERROR){ShutdownAudio();return;}
    }
    InterlockedExchange(&audioProgressAt,(LONG)GetTickCount());
    g_audioThread=CreateThread(NULL,0,AudioThreadMain,NULL,0,NULL);
    if(!g_audioThread){ShutdownAudio();return;}
    g_audioOn=1;
#ifdef CANITY_LOCAL_RENEWAL
    if(probeSilent)probeStarts++;
#endif
}

void ShutdownAudio(void) {
    if (!g_audioOn && !g_wave && !g_audioThread && !g_audioEvent && !g_audioLockReady) return;
    g_audioOn = 0;
    InterlockedExchange(&g_audioQuit, 1);
    if (g_audioEvent) SetEvent(g_audioEvent);
    /* v2.7：等不到线程退出就别销毁锁/事件 —— 它可能还卡在
       EnterCriticalSection / WaitForSingleObject 上，
       DeleteCriticalSection / CloseHandle 都是 UB。进程马上退出，这点泄漏无所谓。 */
    /* Do not close or reassign any resource a delayed worker still owns.
       Unlike a permanent failed latch, later main-thread ticks reap it. */
    if(g_audioThread){
        DWORD joined=WaitForSingleObject(g_audioThread,audioClosing?0:150);
        if(joined!=WAIT_OBJECT_0){audioClosing=1;return;}
        CloseHandle(g_audioThread);g_audioThread=NULL;
    }
    audioClosing=0;
    if (g_wave) {
        waveOutReset(g_wave);
        for (int i = 0; i < AUDIO_BUFS; i++) waveOutUnprepareHeader(g_wave, &g_hdr[i], sizeof(WAVEHDR));
        waveOutClose(g_wave);
        g_wave = NULL;
    }
    {
        if (g_audioEvent) { CloseHandle(g_audioEvent); g_audioEvent = NULL; }
        if(g_audioLockReady){DeleteCriticalSection(&g_audioLock);g_audioLockReady=0;}
    }
}

float AudioOutputLatencySeconds(void){return g_audioOn?(float)(AUDIO_BUFS*AUDIO_SAMPLES)/(float)AUDIO_RATE:0;}

void AudioMaintain(void) {
    DWORD now=GetTickCount();
    if(audioClosing){ShutdownAudio();return;}
    int failed=InterlockedExchange(&g_audioFailure,0)!=0;
    DWORD progress=(DWORD)InterlockedCompareExchange(&audioProgressAt,0,0);
    if(g_wave && g_audioOn && (failed || (DWORD)(now-progress)>2000u)){
        ShutdownAudio();audioRetryAt=now;
    }
    if(!g_audioOn && !audioClosing && (DWORD)(now-audioRetryAt)>=3000u){
        audioRetryAt=now;InitAudio();
    }
}

#ifdef CANITY_LOCAL_RENEWAL
/* Real HWND-less WinMM endpoint, no files/saves written. Each stage sends
   silence to the OS after measuring pre-submit samples; deterministic faults
   do not remove/disable the user's physical endpoint. Exit 77 = no device. */
int AudioEndpointProbe(void){
    probeSilent=1;probeStarts=0;probeBlocks=0;probePeak=0;
    MusicInit();MusicLoadGameTracks();
    MusicSetWorldInput((MusicWorldInput){100,100,0});MusicSetScene(MUSIC_EXPLORE);
    MusicSetMasterVolume(.70f);volumeF=0;InitAudio();
    int result=0;
    if(!g_wave){result=77;goto done;}
    for(int fault=0;fault<=2;fault++){
        int at=probeStarts;
        InterlockedExchange(&probePeak,0);InterlockedExchange(&probeBlocks,0);
        InterlockedExchange(&probeFault,fault);
        DWORD start=GetTickCount();int recovered=fault==0,acks=0;
        while((DWORD)(GetTickCount()-start)<9500u){
            MusicTick(.02f);AudioMaintain();
            if(fault && !g_audioOn)InterlockedExchange(&probeFault,0);
            if(!recovered && probeStarts>at){
                recovered=1;InterlockedExchange(&probePeak,0);InterlockedExchange(&probeBlocks,0);
            }
            if(recovered && probeBlocks>=12 && probePeak>5){acks=1;break;}
            Sleep(20);
        }
        if(!acks || (fault && probeStarts!=at+1)){result=85+fault;break;}
    }
done:
    InterlockedExchange(&probeFault,0);ShutdownAudio();MusicShutdown();
    return result;
}
#endif
