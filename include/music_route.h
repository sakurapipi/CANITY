#ifndef CANITY_MUSIC_ROUTE_H
#define CANITY_MUSIC_ROUTE_H
#include "music.h"
#include "music_mood.h"
/* Audio policy shared by both hosts. A pinned exploration chart avoids resetting
   the opening bars whenever chase toggles. Active minigames retain their own
   chart/scene and own seeking exclusively. */
static inline int MusicRoutePlaying(MusicScene s){return s==MUSIC_EXPLORE || s==MUSIC_CHASE;}
static inline MusicScene MusicRouteBacking(MusicScene s,int calibration){
    /* The title and the high-sanity corridor share the exploration
       minigame recording. Keep the logical menu dry of room/crisis effects. */
    if(calibration)return s;
    return (s==MUSIC_MENU || MusicRoutePlaying(s))?MUSIC_EXPLORE:s;
}
typedef struct { int tier,room,dry;float backing,ring; } MusicMixPlan;
static inline MusicMixPlan MusicRouteMix(MusicWorldInput input,MoodLatch *latch,MusicScene scene,
                                         int playable,int calibration,int paused,float dt){
    int tier=MUSIC_MOOD_CLEAN;
    if(!playable||calibration||!MusicRoutePlaying(scene))*latch=(MoodLatch){-1,-1,0};
    else if(!paused)tier=MusicMoodLatch(latch,input.sanity,input.maximum,dt);
    else if(latch->active>=0)tier=latch->active;
    MusicMixPlan p={tier,input.room>=0&&input.room<7?input.room:0,!playable||calibration,
                    MusicMoodBacking(tier),tier==MUSIC_MOOD_CRISIS?MusicMoodRing(input.sanity,input.maximum):0};
    return p;
}
#endif
