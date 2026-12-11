#ifndef CANITY_MUSIC_MOOD_H
#define CANITY_MUSIC_MOOD_H
#include "common.h"

/* Shared musical direction: true gameplay sanity; no room/visual offset.
   A falling boundary is strict; recovery uses 3 percentage points of hysteresis. */
enum { MUSIC_MOOD_CLEAN, MUSIC_MOOD_UNEASY, MUSIC_MOOD_FRACTURED, MUSIC_MOOD_CRISIS, MUSIC_MOOD_COUNT };
#define MUSIC_MOOD_RATE 22050
#define MUSIC_MOOD_FRAMES (MUSIC_MOOD_RATE * 4)
int MusicMoodTier(int previous,float sanity,float maximum);
float MusicMoodBacking(int tier);
const float* MusicMoodBed(int tier);

#ifndef CANITY_WEB
void MusicMoodInit(void);
void MusicMoodPublish(int tier,float gain,int paused,int dry);
void MusicMoodMix(float* left,float* right,int frames);
#endif
#endif
