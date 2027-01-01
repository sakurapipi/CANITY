#ifndef CANITY_COOP_IMMERSION_H
#define CANITY_COOP_IMMERSION_H

#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
#include "coop/coop_types.h"

/* CANITY 2.6.0 Connection (C5 Characters, Immersion & Comms)
 * - 4-role 3D articulated world avatars with shared first/world action clock
 * - Duplicate-role distinction via slot badge (#1-#4), outline shape & shoulder beacon
 * - Multi-player dynamic flashlight cones + low-spec adaptive quality scaling
 * - 4 quick tactical pings (works fully without a microphone)
 * - Proximity push-to-talk voice (wall attenuation, 0 beyond 20 tiles, never saved to disk,
 *   optional room voice-attracts-monsters default OFF, mute/volume controls)
 * - 5-tier priority coop wrist watch (Downed > Seal Rally > Ping > Objective > 11x11 Crate)
 * - Per-player local sanity hallucinations & tinnitus (pure visual/audio, zero server damage) */

#define COOP_MAX_PINGS            8
#define COOP_PING_TTL_S           10.0f
#define COOP_VOICE_MAX_DIST       20.0f  /* Beyond 20 tiles normal voice is inaudible */
#define COOP_VOICE_FRAME_SAMPLES  160    /* 20ms @ 8kHz u-law (160 bytes/frame) */
#define COOP_VOICE_SAMPLE_RATE    8000

typedef enum {
    COOP_PING_RALLY  = 0, /* [Z] Rally / Regroup */
    COOP_PING_DANGER = 1, /* [X] Threat / Monster */
    COOP_PING_LOOT   = 2, /* [C] Fuse / Supply */
    COOP_PING_HELP   = 3  /* [T] Need Aid / Power */
} CoopPingKind;

typedef struct {
    int        active;
    int        senderPid;
    CoopPingKind kind;
    CoopRegion region;
    float      x, y;
    float      ttl;
} CoopTacticalPing;

typedef enum {
    COOP_ANIM_IDLE    = 0,
    COOP_ANIM_WALK    = 1,
    COOP_ANIM_SPRINT  = 2,
    COOP_ANIM_CHARGE  = 3,
    COOP_ANIM_WRENCH  = 4,
    COOP_ANIM_INTERACT = 5,
    COOP_ANIM_DOWNED  = 6,
    COOP_ANIM_DRAG    = 7,
    COOP_ANIM_REVIVE  = 8,
    COOP_ANIM_ABILITY = 9,
    COOP_ANIM_THROW = 10
} CoopAvatarPose;

typedef enum {
    COOP_VIS_HIGH   = 0,
    COOP_VIS_MEDIUM = 1,
    COOP_VIS_LOW    = 2
} CoopVisualQualityTier;

typedef enum {
    WRIST_PRIO_NONE      = 0,
    WRIST_PRIO_DOWNED    = 1, /* P1: Downed teammate SOS */
    WRIST_PRIO_SEAL      = 2, /* P2: Station seal / rally */
    WRIST_PRIO_PING      = 3, /* P3: Active teammate ping */
    WRIST_PRIO_OBJECTIVE = 4, /* P4: Fuse / breaker / exit */
    WRIST_PRIO_CRATE11   = 5  /* P5: Unsearched crate within 11x11 */
} CoopWristPriority;

typedef struct {
    CoopWristPriority prio;
    float             targetX, targetY;
    float             dist;
    float             relAngleRad;
    int               subjectPid;
    char              labelEn[48];
    char              labelZh[48];
} CoopWristGuidance;

typedef struct {
    int   enabled;
    int   pttActive;
    int   selfMuted;
    unsigned int mutedPeerMask;
    float outputVolume;          /* 0.0 .. 1.0 */
    int   voiceAttractsMonsters; /* Room rule: default 0 (OFF) */
    float localMicLevel;         /* 0.0 .. 1.0 instantaneous meter */
    float peerSpeakTimer[COOP_MAX_PLAYERS];
} CoopVoiceState;

typedef struct {
    float hallucinationIntensity; /* 0..1 driven purely by local player sanity */
    float tinnitusGain;           /* 0..1 local ear-ringing level */
    float phantomTimer;
    int   phantomActive;
    float phantomX, phantomY;
    int   phantomRole;
} CoopLocalHallucination;

/* Outbound callbacks hooked by LAN/Online transport layers (zero circular deps). */
typedef void (*CoopPingTxFn)(CoopPingKind kind, CoopRegion region, float x, float y);
typedef void (*CoopVoiceTxFn)(uint8_t rmsLevel, const uint8_t *ulaw160, size_t len);

/* Lifecycle & network transport hooks */
void CoopImmersionInit(void);
void CoopImmersionShutdown(void);
void CoopImmersionResetFloor(void);
void CoopImmersionSetTxHooks(CoopPingTxFn pingFn, CoopVoiceTxFn voiceFn);
void CoopImmersionTick(float dt);

/* Quick tactical pings (no mic required) */
void CoopPingEmitLocal(CoopPingKind kind);
void CoopPingReceive(int senderPid, CoopPingKind kind, CoopRegion region, float x, float y);
int  CoopPingCount(void);
const CoopTacticalPing *CoopPingAt(int idx);

/* Proximity voice & room voice-attracts-monsters rule (default OFF, zero disk recording) */
const CoopVoiceState *CoopVoiceGetState(void);
void CoopVoiceSetRuleAttractsMonsters(int enabled);
void CoopVoiceToggleSelfMute(void);
void CoopVoiceAuthoritativeEvent(int pid, uint8_t level, int ruleEnabled);
void CoopVoiceTogglePeerMute(int pid);
void CoopVoiceAdjustVolume(float delta);
unsigned CoopVoiceAudience(const CoopWorldState *w,int source);
float CoopVoiceProximityAttenuation(int senderPid, int listenerPid);
void CoopVoiceReceiveFrame(int senderPid, uint8_t rmsLevel, const uint8_t *ulawData, size_t len);

/* Local per-player sanity hallucination & tinnitus (never affects other players or server) */
const CoopLocalHallucination *CoopHallucinationState(void);

/* 3D world avatar, flashlight cone, ping marker & local phantom rendering */
CoopVisualQualityTier CoopRenderQualityTier(void);
CoopAvatarPose CoopEvalAvatarPose(const CoopPlayerState *p, float speed);
/* Optional wire cue is cosmetic only. 0 denotes a legacy packet. */
void CoopRememberPose(int pid, uint8_t cue, unsigned int match, int floor, unsigned int tick);
CoopAvatarPose CoopDisplayPose(const CoopWorldState *w, int pid);
float CoopAvatarClock(const CoopWorldState *w);
typedef struct {
    int pid,role;
    CoopAvatarPose pose;
    float side,lift,reach,swing,abilityAge,abilityLeft;
} CoopViewHands;
int CoopViewHandMotion(CoopViewHands *out);

void CoopRenderWorldAvatarsAndLights(void);

/* 5-tier priority cooperative wrist watch */
int  CoopWristEvaluate(CoopWristGuidance *out);
int  CoopLocalMotionHint(int english,char *out,int cap);
void CoopWristDrawHud(void);

#endif /* CANITY_COOP_IMMERSION_H */
