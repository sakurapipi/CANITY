/* Native privacy and signaling regression with fake WinMM handles. No microphone,
   speakers, desktop input, network, or profile files are touched. */
#include <windows.h>
#include <mmsystem.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int openIn,closeIn,openOut,writes,failIn,startIn,focus=1,keys[256],sends;
static MMRESULT WINAPI inopen(LPHWAVEIN h,UINT d,LPCWAVEFORMATEX f,DWORD_PTR c,DWORD_PTR u,DWORD a){
    (void)d;(void)f;(void)c;(void)u;(void)a;openIn++;if(failIn)return MMSYSERR_NODRIVER;*h=(HWAVEIN)(uintptr_t)1;return 0;
}
static MMRESULT WINAPI outopen(LPHWAVEOUT h,UINT d,LPCWAVEFORMATEX f,DWORD_PTR c,DWORD_PTR u,DWORD a){
    (void)d;(void)f;(void)c;(void)u;(void)a;openOut++;*h=(HWAVEOUT)(uintptr_t)2;return 0;
}
static MMRESULT WINAPI inprep(HWAVEIN h,LPWAVEHDR b,UINT n){(void)h;(void)n;b->dwFlags|=WHDR_PREPARED;return 0;}
static MMRESULT WINAPI inunprep(HWAVEIN h,LPWAVEHDR b,UINT n){(void)h;(void)n;b->dwFlags=0;return 0;}
static MMRESULT WINAPI inadd(HWAVEIN h,LPWAVEHDR b,UINT n){(void)h;(void)n;b->dwFlags&=~WHDR_DONE;return 0;}
static MMRESULT WINAPI instart(HWAVEIN h){(void)h;startIn++;return 0;}
static MMRESULT WINAPI inclose(HWAVEIN h){(void)h;closeIn++;return 0;}
static MMRESULT WINAPI inreset(HWAVEIN h){(void)h;return 0;}
static MMRESULT WINAPI outprep(HWAVEOUT h,LPWAVEHDR b,UINT n){(void)h;(void)n;b->dwFlags|=WHDR_PREPARED;return 0;}
static MMRESULT WINAPI outunprep(HWAVEOUT h,LPWAVEHDR b,UINT n){(void)h;(void)n;b->dwFlags=0;return 0;}
static MMRESULT WINAPI outwrite(HWAVEOUT h,LPWAVEHDR b,UINT n){(void)h;(void)n;b->dwFlags|=WHDR_DONE;writes++;return 0;}
static MMRESULT WINAPI outdone(HWAVEOUT h){(void)h;return 0;}
#define waveInOpen inopen
#define waveOutOpen outopen
#define waveInPrepareHeader inprep
#define waveInUnprepareHeader inunprep
#define waveInAddBuffer inadd
#define waveInStart instart
#define waveInReset inreset
#define waveInClose inclose
#define waveOutPrepareHeader outprep
#define waveOutUnprepareHeader outunprep
#define waveOutWrite outwrite
#define waveOutClose outdone
#define waveOutReset outdone
#define PlatKeyDown TestKey
#define PlatFocused TestFocus
#include "../src/domain/coop/coop_comms_voice.c"
int TestKey(int k){return k>=0&&k<256?keys[k]:0;}
int TestFocus(void){return focus;}
static void tx(uint8_t rms,const uint8_t *pcm,size_t n){(void)rms;(void)pcm;assert(n==160);sends++;}
int main(void){
    CoopSessionReset();CoopWorldState *w=CoopWorld();w->active=1;w->localView.localPlayerId=0;
    for(int i=0;i<2;i++){w->players[i].active=1;w->players[i].seat=COOP_SEAT_CONNECTED;w->players[i].life=COOP_LIFE_ALIVE;
      w->players[i].region=COOP_REGION_AIRLOCK_EAST;w->players[i].airX=2+i;w->players[i].airY=2;w->players[i].sanityMax=100;w->players[i].sanity=100;}
    CoopImmersionInit();CoopImmersionSetTxHooks(NULL,tx);uint8_t frame[160]={0};
    CoopVoiceReceiveFrame(1,70,frame,sizeof frame);assert(writes==1&&openOut==1&&!openIn);
    /* A held key must not carry a live mic into a new room. */
    keys['U']=1;CoopImmersionTick(.04f);assert(!openIn&&!g_voice.pttActive);
    keys['U']=0;CoopImmersionTick(.04f);
    keys['U']=1;CoopImmersionTick(.04f);assert(openIn==1&&startIn==1&&g_voice.pttActive);
    g_waveInPcm[0][0]=12500;g_waveInHdr[0].dwBytesRecorded=sizeof g_waveInPcm[0];g_waveInHdr[0].dwFlags|=WHDR_DONE;
    CoopImmersionTick(.04f);assert(sends==1);
    keys['U']=0;CoopImmersionTick(.04f);assert(closeIn==1&&!g_micReady&&!g_waveInPcm[0][0]&&!g_voice.pttActive);
    keys['U']=1;CoopImmersionTick(.04f);assert(openIn==2&&sends==1);focus=0;CoopImmersionTick(.04f);assert(closeIn==2);
    focus=1;keys['U']=0;CoopImmersionTick(.04f);keys['U']=1;CoopImmersionTick(.04f);keys['N']=1;CoopImmersionTick(.04f);
    assert(closeIn==3&&g_voice.selfMuted);keys['N']=keys['U']=0;CoopImmersionTick(.04f);keys['N']=1;CoopImmersionTick(.04f);keys['N']=0;
    failIn=1;keys['U']=1;for(int i=0;i<15;i++)CoopImmersionTick(.04f);assert(openIn==4&&!g_voice.pttActive&&sends==1);
    keys['X']=1;CoopImmersionTick(.04f);assert(CoopPingCount()==1);keys['X']=keys['U']=0;CoopImmersionTick(.04f);failIn=0;
    keys[0x71]=1;CoopImmersionTick(.04f);CoopVoiceReceiveFrame(1,96,frame,160);assert(writes==1&&g_voice.mutedPeerMask==2);
    keys[0x71]=0;keys[0xDB]=1;CoopImmersionTick(.04f);assert(fabsf(g_voice.outputVolume-.75f)<.001f);keys[0xDB]=0;
    keys[0x71]=1;CoopImmersionTick(.04f);assert(!g_voice.mutedPeerMask);CoopVoiceReceiveFrame(1,96,frame,160);assert(writes==2);
    w->players[1].airX=22;assert(CoopVoiceProximityAttenuation(1,0)==0.f);w->players[1].airX=4;
    keys['U']=1;CoopImmersionTick(.04f);assert(g_micReady);CoopImmersionSetTxHooks(NULL,NULL);assert(!g_micReady&&closeIn==4);
    CoopVoiceReceiveFrame(1,128,frame,160);assert(writes==3&&openIn==5);
    int sounds=w->soundCount;CoopVoiceAuthoritativeEvent(1,100,0);assert(w->soundCount==sounds);
    CoopVoiceAuthoritativeEvent(1,2,1);assert(w->soundCount==sounds);CoopVoiceAuthoritativeEvent(1,100,1);assert(w->soundCount==sounds+1);
    CoopVoiceSetRuleAttractsMonsters(1);CoopVoiceReceiveFrame(1,100,frame,160);assert(w->soundCount==sounds+1);
    /* No-capture situation still exposes all four tactical signals and the five
       localized priorities. Real flood-fill on actual cells, not hand-set gains. */
    memset(worldMap,1,sizeof worldMap);for(int x=2;x<=18;x++)worldMap[6][x]=0;SoundPropReset();
    CoopPlayerState *me=&w->players[0],*other=&w->players[1];me->region=other->region=COOP_REGION_MAZE;
    me->posX=4.5f;other->posX=7.5f;me->posY=other->posY=6.5f;me->dirX=1;me->dirY=0;
    float clear=CoopVoiceProximityAttenuation(1,0);worldMap[6][6]=1;SoundPropReset();
    float wall=CoopVoiceProximityAttenuation(1,0);assert(clear>0&&wall>=0&&wall<clear);
    worldMap[6][6]=0;SoundPropReset();exitX=18.5f;exitY=6.5f;currentLevel=1;air.enabled=1;AirPlanDoors();
    AirDoor hatch;assert(AirGetDoor(0,&hatch));me->posX=hatch.x;me->posY=hatch.y;
    other->region=COOP_REGION_AIRLOCK_EAST;other->airX=1.08f;other->airY=2.5f;
    w->doorSealed=0;w->doorOpen=1;float openDoor=CoopVoiceProximityAttenuation(1,0);
    w->doorOpen=.5f;float ajar=CoopVoiceProximityAttenuation(1,0);w->doorSealed=1;
    assert(openDoor>ajar&&ajar>0&&CoopVoiceProximityAttenuation(1,0)==0);
    assert(!CoopVoiceAudience(w,1));w->doorSealed=0;w->doorOpen=1;assert(CoopVoiceAudience(w,1)==1);
    me->seat=COOP_SEAT_DISCONNECTED;assert(!CoopVoiceAudience(w,1));me->seat=COOP_SEAT_CONNECTED;
    other->region=me->region=COOP_REGION_AIRLOCK_EAST;me->airX=0;me->airY=other->airY=2;
    other->airX=19.9f;assert(CoopVoiceProximityAttenuation(1,0)>0);other->airX=20;assert(!CoopVoiceProximityAttenuation(1,0));
    other->airX=20.1f;assert(!CoopVoiceProximityAttenuation(1,0));CoopImmersionResetFloor();
    other->region=me->region=COOP_REGION_MAZE;me->posX=4.5f;me->posY=6.5f;
    w->sharedFusesNeeded=1;w->sharedFusesHeld=0;w->sharedBreakerOpen=0;w->emergency.alarmActive=0;
    containerCount=1;containers[0]=(Container){.active=1,.x=6.5f,.y=6.5f,.content=1};explored[6][6]=0;
    CoopWristGuidance g;assert(CoopWristEvaluate(&g)&&g.prio==WRIST_PRIO_CRATE11&&strcmp(g.labelZh,g.labelEn));
    explored[6][6]=1;assert(CoopWristEvaluate(&g)&&g.prio==WRIST_PRIO_OBJECTIVE&&strcmp(g.labelZh,g.labelEn));
    for(int k=0;k<4;k++){CoopImmersionResetFloor();CoopPingReceive(1,(CoopPingKind)k,COOP_REGION_MAZE,6.5f,6.5f);
        assert(CoopWristEvaluate(&g)&&g.prio==WRIST_PRIO_PING&&strcmp(g.labelZh,g.labelEn));}
    w->emergency.alarmActive=1;assert(CoopWristEvaluate(&g)&&g.prio==WRIST_PRIO_SEAL&&strcmp(g.labelZh,g.labelEn));
    other->life=COOP_LIFE_DOWNED;other->region=COOP_REGION_AIRLOCK_EAST;other->bleedoutTimer=5;
    assert(CoopWristEvaluate(&g)&&g.prio==WRIST_PRIO_DOWNED&&g.subjectPid==1&&strcmp(g.labelZh,g.labelEn));
    assert(fabsf(g.targetX-hatch.x)<.001f&&fabsf(g.targetY-hatch.y)<.001f);
    printf("PASS voice gain same distance straight=%.3f obstructed=%.3f; open portal=%.3f half=%.3f sealed=0; 19.9/20/20.1 +/0/0. No-mic four ping kinds and P1>P2>P3>P4>P5 with bilingual labels; across-region SOS routes to door.\n",clear,wall,openDoor,ajar);
    CoopImmersionShutdown();printf("PASS fake WinMM: passive RX, PTT, release/repress flush, focus, mute, no-device retry, silent ping, peer mute, volume, range, leave, authority-only sound.\n");
    return 0;
}
