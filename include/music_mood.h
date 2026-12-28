#ifndef CANITY_MUSIC_MOOD_H
#define CANITY_MUSIC_MOOD_H
#include "common.h"
enum { MUSIC_MOOD_CLEAN, MUSIC_MOOD_UNEASY, MUSIC_MOOD_CRISIS, MUSIC_MOOD_COUNT };
#define MUSIC_MOOD_RATE 22050
#define MUSIC_MOOD_FRAMES (MUSIC_MOOD_RATE * 16)
typedef struct { int active, pending; float dwell; } MoodLatch;
int MusicMoodTier(int previous,float sanity,float maximum);
int MusicMoodLatch(MoodLatch *state,float sanity,float maximum,float dt);
void MusicSetDamped(int inside);
void MusicSetRoomAmbienceMuted(int muted);
float MusicMoodBacking(int tier);
float MusicMoodRing(float sanity,float maximum);
const float* MusicMoodThemeChannel(int tier,int physicalTheme,int channel);
const float* MusicMoodBed(int tier);
const float* MusicMoodRight(int tier);
#ifndef CANITY_WEB
void MusicMoodInit(void);
void MusicMoodSetTheme(int physicalTheme);
void MusicMoodPublish(int tier,float gain,int paused,int dry);
void MusicMoodSetRing(float amount);
void MusicMoodMix(float* left,float* right,int frames);
#endif
#endif
