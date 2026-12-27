#ifndef CANITY_MUSIC_FRAME_H
#define CANITY_MUSIC_FRAME_H
#include "music.h"
#include "music_mood.h"
#include "monster_rules.h"
#include "loop_api.h"
#include "player_api.h"
#include "world_api.h"
#include "present_api.h"
#include "calibration.h"
#include "cell_meta.h"
#include "protocol.h"
#include "tactical_tools.h"
#include "render.h"
#include "entity.h"
static inline MusicWorldInput MusicWorldAtPlayer(void){
    int material=themeId,x=(int)posX,y=(int)posY;
    if(!ProtocolPeacefulStory() && (unsigned)x<MAP_WIDTH && (unsigned)y<MAP_HEIGHT){
        const CellMeta *m=&cellMeta[y][x];
        if((m->roomId || (m->flags&CELLFLAG_ROOMWALL)) && m->themeId<THEME_COUNT)material=m->themeId;
    }
    return (MusicWorldInput){sanity,SanityMax(),material};
}
/* One gameplay-to-music contract for CPU, Combine, browser and offline QA. */
static inline void MusicGameFrame(float dt,int minimized,int focused){
    MusicScene scene=MUSIC_MENU;
    if(currentState==STATE_GAMEOVER)scene=gameWon?MUSIC_VICTORY:MUSIC_DEFEAT;
    else if(currentState==STATE_SAFEHOUSE)scene=MUSIC_SAFE;
    else if(currentState==STATE_PLAYING || currentState==STATE_PAUSED || currentState==STATE_SKILL_PICK)
        scene=MonsterChaseActive()?MUSIC_CHASE:MUSIC_EXPLORE;
    int pausedAudio=currentState==STATE_PAUSED || ((currentState==STATE_SETTINGS||currentState==STATE_HELP)&&prevState==STATE_PAUSED);
    if(calibActive||pausedAudio)scene=MusicCurrentScene();
    /* Reuse acoustic radius, obstruction and linked capsule rules. */
    MusicSetDamped(currentState==STATE_PLAYING && !calibActive &&
        (tactical.acoustic[0].ttl>0 || tactical.acoustic[1].ttl>0) && TacticalNoiseMul(posX,posY)<1.f);
    MusicSetWorldInput(MusicWorldAtPlayer());MusicSetScene(scene);MusicSetMasterVolume(musicVolumeF);
    MusicSetPaused(pausedAudio||minimized||(calibActive&&!focused));MusicTick(dt);
}
#endif
