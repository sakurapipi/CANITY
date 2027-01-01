/* CANITY 2.6.0 Connection (C5 Characters, Immersion & Comms)
 * Quick tactical pings, proximity PTT voice (wall-attenuated, silent > 20 tiles,
 * never recorded to disk, room voice-attracts-monsters default OFF), mute/volume
 * controls, and per-player local sanity hallucinations/tinnitus. */

#include "coop/coop_immersion.h"
#include "coop/coop_session.h"
#include "coop/coop_sim.h"
#include "common.h"
#include "sound_propagation.h"
#include "sound_event.h"
#include "world_api.h"
#include "airlock.h"
#include "network/net_online.h"
#include "network/net_lan.h"
#include "present_api.h"
#include "plat.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY

#ifdef _WIN32
#define CANITY_WINDOWS_HEADERS_ONLY
#include "common.h"
#undef CANITY_WINDOWS_HEADERS_ONLY
#endif

static CoopTacticalPing      g_pings[COOP_MAX_PINGS];
static CoopVoiceState        g_voice;
static CoopLocalHallucination g_hall;
static CoopPingTxFn          g_pingTx = NULL;
static CoopVoiceTxFn         g_voiceTx = NULL;
static int                   g_immInit = 0;

/* Edge latch for local quick pings & mute keys */
static int g_prevPingKeys[4];
static int g_prevMuteKey = 0;
static float g_voiceTxAccum = 0.0f;
static int g_prevMixKeys[6], g_pttOpenAttempted, g_prevRuleKey, g_releaseBeforeTalk;
static float g_lootKeyHeldS;

#ifdef _WIN32
/* Optional non-blocking WinMM microphone capture (never saved to disk; degrades cleanly if no mic). */
#define VOICE_IN_BUFS 2
static HWAVEIN  g_waveIn = NULL;
static WAVEHDR  g_waveInHdr[VOICE_IN_BUFS];
static int16_t  g_waveInPcm[VOICE_IN_BUFS][COOP_VOICE_FRAME_SAMPLES];
static HWAVEOUT g_waveOut = NULL;
static WAVEHDR  g_waveOutHdr[4];
static int16_t  g_waveOutPcm[4][COOP_VOICE_FRAME_SAMPLES];
static int      g_waveOutCursor = 0;
static int      g_micReady = 0;
static int      g_spkReady = 0;

static uint8_t Pcm16ToUlaw(int16_t pcm) {
    int sign = (pcm < 0) ? 0x80 : 0x00;
    int mag = (pcm < 0) ? -pcm : pcm;
    if (mag > 32635) mag = 32635;
    mag += 132;
    int exp = 7;
    for (int mask = 0x4000; (mag & mask) == 0 && exp > 0; exp--, mask >>= 1) {}
    int mant = (mag >> (exp + 3)) & 0x0F;
    return (uint8_t)(~(sign | (exp << 4) | mant));
}

static int16_t UlawToPcm16(uint8_t u) {
    u = (uint8_t)(~u);
    int sign = u & 0x80;
    int exp = (u >> 4) & 0x07;
    int mant = u & 0x0F;
    int mag = ((mant << 3) + 132) << exp;
    mag -= 132;
    return (int16_t)(sign ? -mag : mag);
}

static WAVEFORMATEX VoiceFormat(void) {
    WAVEFORMATEX wf;
    memset(&wf, 0, sizeof(wf));
    wf.wFormatTag = WAVE_FORMAT_PCM;
    wf.nChannels = 1;
    wf.nSamplesPerSec = COOP_VOICE_SAMPLE_RATE;
    wf.wBitsPerSample = 16;
    wf.nBlockAlign = 2;
    wf.nAvgBytesPerSec = COOP_VOICE_SAMPLE_RATE * 2;

    return wf;
}

static void VoiceOutputTryOpen(void) {
    if (g_spkReady) return;
    WAVEFORMATEX wf = VoiceFormat();
    if (waveOutOpen(&g_waveOut, WAVE_MAPPER, &wf, 0, 0, CALLBACK_NULL) == MMSYSERR_NOERROR) {
        g_spkReady = 1;
        memset(g_waveOutHdr, 0, sizeof(g_waveOutHdr));
    }
}

static void VoiceInputClose(void);
static void VoiceInputTryOpen(void) {
    if (g_micReady || g_pttOpenAttempted) return;
    g_pttOpenAttempted = 1;
    WAVEFORMATEX wf = VoiceFormat();
    if (waveInOpen(&g_waveIn, WAVE_MAPPER, &wf, 0, 0, CALLBACK_NULL) == MMSYSERR_NOERROR) {
        for (int i = 0; i < VOICE_IN_BUFS; i++) {
            memset(&g_waveInHdr[i], 0, sizeof(g_waveInHdr[i]));
            g_waveInHdr[i].lpData = (LPSTR)g_waveInPcm[i];
            g_waveInHdr[i].dwBufferLength = sizeof(g_waveInPcm[i]);
            if (waveInPrepareHeader(g_waveIn, &g_waveInHdr[i], sizeof(WAVEHDR)) ||
                waveInAddBuffer(g_waveIn, &g_waveInHdr[i], sizeof(WAVEHDR))) {
                VoiceInputClose(); return;
            }
        }
        if (waveInStart(g_waveIn)) { VoiceInputClose(); return; }
        g_micReady = 1;
    }
}

static void VoiceInputClose(void) {
    if (g_waveIn) {
        waveInReset(g_waveIn);
        for (int i = 0; i < VOICE_IN_BUFS; i++) {
            if (g_waveInHdr[i].dwFlags & WHDR_PREPARED)
                waveInUnprepareHeader(g_waveIn, &g_waveInHdr[i], sizeof(WAVEHDR));
        }
        waveInClose(g_waveIn);
        g_waveIn = NULL;
        g_micReady = 0;
        memset(g_waveInHdr, 0, sizeof(g_waveInHdr));
        memset(g_waveInPcm, 0, sizeof(g_waveInPcm));
    }
}

static void VoiceHardwareClose(void) {
    VoiceInputClose();
    if (g_spkReady && g_waveOut) {
        waveOutReset(g_waveOut);
        for (int i = 0; i < 4; i++) {
            if (g_waveOutHdr[i].dwFlags & WHDR_PREPARED) {
                waveOutUnprepareHeader(g_waveOut, &g_waveOutHdr[i], sizeof(WAVEHDR));
            }
        }
        waveOutClose(g_waveOut);
        g_waveOut = NULL;
        g_spkReady = 0;
    }
}
#endif

static void StopCapture(void) {
#ifdef _WIN32
    VoiceInputClose();
#endif
    g_pttOpenAttempted = 0;
    g_voice.pttActive = 0;
    g_voice.localMicLevel = 0.0f;
    g_voiceTxAccum = 0.0f;
}

void CoopImmersionInit(void) {
    if (g_immInit) return;
    memset(g_pings, 0, sizeof(g_pings));
    memset(&g_voice, 0, sizeof(g_voice));
    memset(&g_hall, 0, sizeof(g_hall));
    g_lootKeyHeldS=0.f; g_releaseBeforeTalk=0;
    g_prevRuleKey = g_pttOpenAttempted = g_prevMuteKey = 0;
    memset(g_prevMixKeys, 0, sizeof(g_prevMixKeys));
    memset(g_prevPingKeys, 0, sizeof(g_prevPingKeys));
    g_voice.enabled = 1;
    g_voice.outputVolume = 0.85f;
    g_voice.voiceAttractsMonsters = 0; /* Section 09.2: default OFF */
    g_immInit = 1;
}

void CoopImmersionShutdown(void) {
    if (!g_immInit) return;
#ifdef _WIN32
    VoiceHardwareClose();
#endif
    g_immInit = 0;
}

static void FlushVoicePlayback(void){
#ifdef _WIN32
    if(g_spkReady&&g_waveOut)waveOutReset(g_waveOut);
#endif
    memset(g_voice.peerSpeakTimer,0,sizeof g_voice.peerSpeakTimer);
    g_voiceTxAccum=0;g_releaseBeforeTalk=1;
}
void CoopImmersionResetFloor(void) {
    FlushVoicePlayback();
    StopCapture();
    memset(g_pings, 0, sizeof(g_pings));
    memset(&g_hall, 0, sizeof(g_hall));
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) g_voice.peerSpeakTimer[i] = 0.0f;
}

void CoopImmersionSetTxHooks(CoopPingTxFn pingFn, CoopVoiceTxFn voiceFn) {
    g_pingTx = pingFn;
    if (!voiceFn || voiceFn != g_voiceTx) {
        FlushVoicePlayback();
        StopCapture(); g_voice.mutedPeerMask=0; g_voice.voiceAttractsMonsters=0;
    }
    g_voiceTx = voiceFn;
}

/* ==================== Quick Tactical Pings (No Mic Needed) ==================== */
void CoopPingReceive(int senderPid, CoopPingKind kind, CoopRegion region, float x, float y) {
    if (senderPid < 0 || senderPid >= COOP_MAX_PLAYERS) return;
    if (kind < COOP_PING_RALLY || kind > COOP_PING_HELP ||
        region < COOP_REGION_MAZE || region > COOP_REGION_AIRLOCK_EAST ||
        !isfinite(x) || !isfinite(y)) return;
    int slot = -1;
    /* Replace existing ping from same sender if active, else use oldest slot. */
    for (int i = 0; i < COOP_MAX_PINGS; i++) {
        if (g_pings[i].active && g_pings[i].senderPid == senderPid) { slot = i; break; }
    }
    if (slot < 0) {
        float minTtl = 1e9f;
        for (int i = 0; i < COOP_MAX_PINGS; i++) {
            if (!g_pings[i].active) { slot = i; break; }
            if (g_pings[i].ttl < minTtl) { minTtl = g_pings[i].ttl; slot = i; }
        }
    }
    if (slot < 0) return;
    g_pings[slot].active = 1;
    g_pings[slot].senderPid = senderPid;
    g_pings[slot].kind = kind;
    g_pings[slot].region = region;
    g_pings[slot].x = x;
    g_pings[slot].y = y;
    g_pings[slot].ttl = COOP_PING_TTL_S;
}

void CoopPingEmitLocal(CoopPingKind kind) {
    if (!CoopIsActive()) return;
    const CoopWorldState *w = CoopWorld();
    int lpid = w->localView.localPlayerId;
    if (lpid < 0 || lpid >= COOP_MAX_PLAYERS || !w->players[lpid].active) return;
    const CoopPlayerState *p = &w->players[lpid];
    float px = (p->region == COOP_REGION_MAZE) ? p->posX : p->airX;
    float py = (p->region == COOP_REGION_MAZE) ? p->posY : p->airY;
    /* Project ping 2.5 tiles forward along look direction (clamped before walls). */
    float tx = px, ty = py;
    for (int step = 1; step <= 10; ++step) {
        float d = (float)step * 0.25f;
        float cx = px + p->dirX * d;
        float cy = py + p->dirY * d;
        if (p->region == COOP_REGION_MAZE && Blocked(cx, cy)) break;
        tx = cx; ty = cy;
    }
    CoopPingReceive(lpid, kind, p->region, tx, ty);
    if (g_pingTx) g_pingTx(kind, p->region, tx, ty);
}

int CoopPingCount(void) {
    int n = 0;
    for (int i = 0; i < COOP_MAX_PINGS; i++) if (g_pings[i].active) n++;
    return n;
}

const CoopTacticalPing *CoopPingAt(int idx) {
    int cur = 0;
    for (int i = 0; i < COOP_MAX_PINGS; i++) {
        if (!g_pings[i].active) continue;
        if (cur == idx) return &g_pings[i];
        cur++;
    }
    return NULL;
}

/* ==================== Proximity Voice (Wall Attenuation + 20-Tile Cutoff) ==================== */
const CoopVoiceState *CoopVoiceGetState(void) { return &g_voice; }
void CoopVoiceSetRuleAttractsMonsters(int enabled) { g_voice.voiceAttractsMonsters = enabled ? 1 : 0; }
void CoopVoiceToggleSelfMute(void) { g_voice.selfMuted = !g_voice.selfMuted; if (g_voice.selfMuted) StopCapture(); }
void CoopVoiceTogglePeerMute(int pid) {
    if (pid >= 0 && pid < COOP_MAX_PLAYERS) g_voice.mutedPeerMask ^= (1u << pid);
}
void CoopVoiceAdjustVolume(float delta) {
    g_voice.outputVolume += delta;
    if (g_voice.outputVolume < 0.0f) g_voice.outputVolume = 0.0f;
    if (g_voice.outputVolume > 1.0f) g_voice.outputVolume = 1.0f;
}

/* Section 09.2: Proximity voice attenuates through walls and drops to 0 beyond 20 tiles. */
static float voiceGain(const CoopWorldState *w,int senderPid,int listenerPid) {
    if (senderPid < 0 || senderPid >= COOP_MAX_PLAYERS ||
        listenerPid < 0 || listenerPid >= COOP_MAX_PLAYERS) return 0.0f;
    const CoopPlayerState *s = &w->players[senderPid];
    const CoopPlayerState *l = &w->players[listenerPid];
    if (!s->active || !l->active || s->seat!=COOP_SEAT_CONNECTED || l->seat!=COOP_SEAT_CONNECTED) return 0.0f;

    /* Across sealed cabin door: heavily muffled unless both inside cabin */
    if (s->region != l->region) {
        if (w->doorSealed || w->doorOpen <= 0.05f) return 0.0f;
    }

    float sx = (s->region == COOP_REGION_MAZE) ? s->posX : s->airX;
    float sy = (s->region == COOP_REGION_MAZE) ? s->posY : s->airY;
    float lx = (l->region == COOP_REGION_MAZE) ? l->posX : l->airX;
    float ly = (l->region == COOP_REGION_MAZE) ? l->posY : l->airY;

    float dist = hypotf(sx - lx, sy - ly);
    if (s->region != l->region) {
        /* Route through the portal, never subtract two separate coordinate spaces. */
        if (s->region != COOP_REGION_MAZE && l->region != COOP_REGION_MAZE) return 0.f;
        const CoopPlayerState *cabin = s->region == COOP_REGION_MAZE ? l:s;
        const CoopPlayerState *maze = s->region == COOP_REGION_MAZE ? s:l;
        AirDoor d;
        if (!AirGetDoor(cabin->region == COOP_REGION_AIRLOCK_WEST,&d)) return 0.f;
        dist = hypotf(maze->posX-d.x,maze->posY-d.y) + hypotf(cabin->airX-1.08f,cabin->airY-2.5f);
    }
    if (dist >= COOP_VOICE_MAX_DIST) return 0.0f; /* Strict 20-tile silence cutoff */

    float distGain = 1.0f - (dist / COOP_VOICE_MAX_DIST);
    distGain *= distGain;

    float wallGain = 1.0f;
    if (s->region == COOP_REGION_MAZE && l->region == COOP_REGION_MAZE) {
        float reach = SoundReach(sx, sy, lx, ly, COOP_VOICE_MAX_DIST);
        wallGain = (reach > 0.0f) ? fminf(1.0f, reach * 1.25f) : 0.0f;
    } else if (s->region != l->region) {
        wallGain = 0.45f * w->doorOpen;
    }
    return distGain * wallGain;
}

float CoopVoiceProximityAttenuation(int source,int listener){
    return voiceGain(CoopWorld(),source,listener);
}
/* A muted playback client must not be the only privacy boundary. Never forward
 * actual voice payloads to an out-of-earshot seat, even when AI hearing is off. */
unsigned CoopVoiceAudience(const CoopWorldState *w,int source){
    if(!w||!w->active||(unsigned)source>=COOP_MAX_PLAYERS||
       !w->players[source].active||w->players[source].seat!=COOP_SEAT_CONNECTED)return 0;
    unsigned mask=0;for(int i=0;i<COOP_MAX_PLAYERS;i++)
        if(i!=source&&w->players[i].active&&w->players[i].seat==COOP_SEAT_CONNECTED&&
           voiceGain(w,source,i)>.01f)mask|=1u<<i;
    return mask;
}

/* Called by authority only, once per authenticated frame; personal speaker mute
   and the listener's attenuation never change AI. */
void CoopVoiceAuthoritativeEvent(int pid, uint8_t level, int ruleEnabled) {
    if (!ruleEnabled || level < 18u || !CoopIsActive() || pid < 0 || pid >= COOP_MAX_PLAYERS) return;
    const CoopPlayerState *p=&CoopWorld()->players[pid];
    if (!p->active || p->life != COOP_LIFE_ALIVE || p->seat != COOP_SEAT_CONNECTED) return;
    int maze=p->region==COOP_REGION_MAZE;
    CoopSimEmitSound(pid,p->region,maze?p->posX:p->airX,maze?p->posY:p->airY,
                     35.f+55.f*(level/255.f),COOP_VOICE_MAX_DIST,3.f,SK_VOICE);
}

void CoopVoiceReceiveFrame(int senderPid, uint8_t rmsLevel, const uint8_t *ulawData, size_t len) {
    (void)rmsLevel; /* Simulation is handled only at the authenticated host, never on playback. */
    if (!CoopIsActive() || senderPid < 0 || senderPid >= COOP_MAX_PLAYERS) return;
    if (!ulawData || !len || len > COOP_VOICE_FRAME_SAMPLES || (g_voice.mutedPeerMask & (1u << senderPid))) return;

    const CoopWorldState *w = CoopWorld();
    int lpid = w->localView.localPlayerId;
    float atten = CoopVoiceProximityAttenuation(senderPid, lpid);

    if (atten <= 0.01f || g_voice.outputVolume <= 0.01f || !ulawData || len == 0) return;
    g_voice.peerSpeakTimer[senderPid] = 0.35f;

#ifdef _WIN32
    VoiceOutputTryOpen();
    if (!g_spkReady || !g_waveOut) return;
    size_t count = len > COOP_VOICE_FRAME_SAMPLES ? COOP_VOICE_FRAME_SAMPLES : len;
    int slot = g_waveOutCursor;
    g_waveOutCursor = (g_waveOutCursor + 1) & 3;
    WAVEHDR *hdr = &g_waveOutHdr[slot];
    if (hdr->dwFlags & WHDR_PREPARED) {
        if (!(hdr->dwFlags & WHDR_DONE)) return; /* Drop gracefully instead of blocking */
        waveOutUnprepareHeader(g_waveOut, hdr, sizeof(WAVEHDR));
    }
    float gain = atten * g_voice.outputVolume * volumeF;
    for (size_t i = 0; i < count; i++) {
        int32_t s = (int32_t)((float)UlawToPcm16(ulawData[i]) * gain);
        if (s > 32767) s = 32767;
        if (s < -32768) s = -32768;
        g_waveOutPcm[slot][i] = (int16_t)s;
    }
    memset(hdr, 0, sizeof(*hdr));
    hdr->lpData = (LPSTR)g_waveOutPcm[slot];
    hdr->dwBufferLength = (DWORD)(count * sizeof(int16_t));
    if (waveOutPrepareHeader(g_waveOut, hdr, sizeof(WAVEHDR)) == MMSYSERR_NOERROR) {
        waveOutWrite(g_waveOut, hdr, sizeof(WAVEHDR));
    }
#else
    (void)ulawData; (void)len;
#endif
}

/* ==================== Independent Local Hallucinations & Tinnitus (Section 06) ==================== */
static void TickLocalHallucination(float dt) {
    const CoopWorldState *w = CoopWorld();
    int lpid = w->localView.localPlayerId;
    if (lpid < 0 || lpid >= COOP_MAX_PLAYERS || !w->players[lpid].active) {
        memset(&g_hall, 0, sizeof(g_hall));
        return;
    }
    const CoopPlayerState *me = &w->players[lpid];
    float ratio = (me->sanityMax > 1.0f) ? (me->sanity / me->sanityMax) : 1.0f;
    if (ratio < 0.0f) ratio = 0.0f;
    if (ratio > 1.0f) ratio = 1.0f;

    /* Tinnitus & mild visual stress begin strictly below 45% sanity (local player ONLY). */
    float targetIntensity = (ratio < 0.45f) ? ((0.45f - ratio) / 0.45f) : 0.0f;
    g_hall.hallucinationIntensity += (targetIntensity - g_hall.hallucinationIntensity) * fminf(1.0f, dt * 3.0f);
    g_hall.tinnitusGain = g_hall.hallucinationIntensity * 0.85f;

    /* Low-sanity peripheral phantom silhouette: pure client visual, NEVER causes server damage. */
    if (g_hall.phantomActive) {
        g_hall.phantomTimer -= dt;
        if (g_hall.phantomTimer <= 0.0f || ratio > 0.35f) {
            g_hall.phantomActive = 0;
        }
    } else if (ratio < 0.28f && me->region == COOP_REGION_MAZE && me->life == COOP_LIFE_ALIVE) {
        g_hall.phantomTimer += dt;
        if (g_hall.phantomTimer >= 7.5f) {
            g_hall.phantomTimer = 1.6f;
            /* Place fleeting phantom slightly off-axis 4.5 tiles away */
            float side = ((w->tickCount & 1u) ? 1.0f : -1.0f) * 1.4f;
            float px = me->posX + me->dirX * 4.5f - me->dirY * side;
            float py = me->posY + me->dirY * 4.5f + me->dirX * side;
            if (!Blocked(px, py)) {
                g_hall.phantomActive = 1;
                g_hall.phantomX = px;
                g_hall.phantomY = py;
                g_hall.phantomRole = (int)(w->tickCount & 3u);
            } else {
                g_hall.phantomTimer = 0.0f;
            }
        }
    }
}

const CoopLocalHallucination *CoopHallucinationState(void) { return &g_hall; }

void CoopImmersionTick(float dt) {
    if (!g_immInit) CoopImmersionInit();
    if (!CoopIsActive()) { StopCapture(); return; }
    if (dt <= 0.0f) { StopCapture(); return; }

    /* Age tactical pings & speaker indicators */
    for (int i = 0; i < COOP_MAX_PINGS; i++) {
        if (g_pings[i].active) {
            g_pings[i].ttl -= dt;
            if (g_pings[i].ttl <= 0.0f) g_pings[i].active = 0;
        }
    }
    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        if (g_voice.peerSpeakTimer[i] > 0.0f) {
            g_voice.peerSpeakTimer[i] = fmaxf(0.0f, g_voice.peerSpeakTimer[i] - dt);
        }
    }

    /* Quick tactical ping keys (Z/X/C/T) & mute toggle (N) when focused */
    if (PlatFocused()) {
        static const int kPingVks[4] = { 'Z', 'X', 'C', 'T' };
        for (int k = 0; k < 4; k++) {
            int down = PlatKeyDown(kPingVks[k]);
            if(k==COOP_PING_LOOT) {
                /* C is also the default wrist hold: do not emit a loot ping for inspecting the watch. */
                if(down) g_lootKeyHeldS+=dt;
                else { if(g_prevPingKeys[k] && g_lootKeyHeldS<=.22f) CoopPingEmitLocal(COOP_PING_LOOT); g_lootKeyHeldS=0; }
            } else if (down && !g_prevPingKeys[k]) CoopPingEmitLocal((CoopPingKind)k);
            g_prevPingKeys[k] = down;
        }
        int muteDown = PlatKeyDown(CoopKey(CK_MUTE));
        if (muteDown && !g_prevMuteKey) CoopVoiceToggleSelfMute();
        g_prevMuteKey = muteDown;

        /* F1..F4 mute one seat; [ / ] change playback only, never system volume. */
        const int mixKeys[] = {0x70,0x71,0x72,0x73,0xDB,0xDD};
        for (int k = 0; k < 6; k++) {
            int down = PlatKeyDown(mixKeys[k]);
            if (down && !g_prevMixKeys[k]) {
                if (k < COOP_MAX_PLAYERS) {
                    if (k != CoopWorld()->localView.localPlayerId) CoopVoiceTogglePeerMute(k);
                } else CoopVoiceAdjustVolume(k == 4 ? -0.1f : 0.1f);
            }
            g_prevMixKeys[k] = down;
        }

        int ruleKey = PlatKeyDown(0x77); /* F8, hosts/managers only */
        if (ruleKey && !g_prevRuleKey) {
            if (NetLanGetRole()==NET_ROLE_HOST) CoopVoiceSetRuleAttractsMonsters(!g_voice.voiceAttractsMonsters);
            else if (NetOnlineIsManager()) NetOnlineSetVoiceRule(!g_voice.voiceAttractsMonsters);
        }
        g_prevRuleKey=ruleKey;
        /* Push-to-talk key (U or CapsLock) */
        int held=PlatKeyDown(CoopKey(CK_VOICE)) || PlatKeyDown(VK_CAPITAL);
        if (!held) g_releaseBeforeTalk=0;
        g_voice.pttActive = held && !g_releaseBeforeTalk && g_voiceTx && g_voice.enabled && !g_voice.selfMuted;
    } else {
        g_releaseBeforeTalk=1; g_prevPingKeys[COOP_PING_LOOT]=0; g_lootKeyHeldS=0;
        g_voice.pttActive = 0;
    }

    /* Real-time PTT mic capture (raw audio stays strictly in RAM buffers, never written to disk) */
    if (!g_voice.pttActive) StopCapture();
    g_voice.localMicLevel *= fmaxf(0.0f, 1.0f - dt * 8.0f);
    g_voiceTxAccum += dt;
    if (g_voice.pttActive && g_voiceTxAccum >= 0.020f) {
        g_voiceTxAccum = 0.0f;
#ifdef _WIN32
        VoiceInputTryOpen();
        if (!g_micReady) g_voice.pttActive = 0;
        if (g_micReady && g_waveIn) {
            for (int i = 0; i < VOICE_IN_BUFS; i++) {
                if (g_waveInHdr[i].dwFlags & WHDR_DONE) {
                    uint8_t ulaw[COOP_VOICE_FRAME_SAMPLES];
                    uint64_t sumSq = 0;
                    size_t count = g_waveInHdr[i].dwBytesRecorded / sizeof(int16_t);
                    if (count > COOP_VOICE_FRAME_SAMPLES) count = COOP_VOICE_FRAME_SAMPLES;
                    for (size_t s = 0; s < count; s++) {
                        int16_t v = g_waveInPcm[i][s];
                        ulaw[s] = Pcm16ToUlaw(v);
                        sumSq += (uint64_t)((int64_t)v * (int64_t)v);
                    }
                    float rms = sqrtf((float)sumSq / (float)(count ? count : 1u)) / 32768.0f;
                    g_voice.localMicLevel = fminf(1.0f, rms * 4.5f);
                    uint8_t rmsByte = (uint8_t)(g_voice.localMicLevel * 255.0f);

                    if (g_voiceTx && count) g_voiceTx(rmsByte, ulaw, count);

                    g_waveInHdr[i].dwBytesRecorded = 0;
                    g_waveInHdr[i].dwFlags &= ~WHDR_DONE;
                    waveInAddBuffer(g_waveIn, &g_waveInHdr[i], sizeof(WAVEHDR));
                }
            }
        }
#endif
    }

#ifdef _WIN32
    g_voice.pttActive = g_micReady; /* a request or missing device never advertises LIVE */
#endif
    TickLocalHallucination(dt);
}

#ifdef _WIN32
#include "network/net_room_image.h"
/* Mutable room-owned simulation state; do not include OS handles or profiles. */
void RoomFields_coop_comms_voice(RoomImageVisitor visit,void *ctx) {
#define FIELD(v) visit(ctx,&(v),sizeof(v))
    FIELD(g_pings); FIELD(g_hall);
#undef FIELD
}
#endif
