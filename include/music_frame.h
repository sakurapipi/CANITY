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
#include "ui_menu.h"
#include "system_256.h"
#include "audio.h"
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
    MusicSetRoomAmbienceMuted(!calibActive && (scene==MUSIC_EXPLORE || scene==MUSIC_CHASE) &&
        Sys256ExpandedAnomaly(END_ANOM_MUTE_ZONE));
    SysMenuAmbientBeat before=Sys256MenuAmbientCurrent();
    SysMenuAmbientBeat onset=Sys256MenuAmbientAdvance(dt,!minimized && focused && UiMainMenuAmbientEnabled());
    if(before!=Sys256MenuAmbientCurrent() || Sys256MenuAmbientCurrent()!=MENU_BEAT_NONE)uiDirty=1;
    /* All existing licensed/in-project sounds; one quiet cue per onset. */
    switch(onset){
    case MENU_BEAT_FLICKER_LAMP: PlaySfx(SFX_HUM,.14f);break;
    case MENU_BEAT_METAL_CLANG: PlaySfx(SFX_METAL_SCRAPE,.28f);break;
    case MENU_BEAT_WINDOW_SHADOW: PlaySfx(SFX_BREATH,.15f);break;
    case MENU_BEAT_HALL_HUNTER: PlaySfx(SFX_HUNTER_VOICE,.18f);break;
    case MENU_BEAT_PORTRAIT_SHIFT: PlaySfx(SFX_HINGE,.15f);break;
    default:break;
    }
    MusicSetWorldInput(MusicWorldAtPlayer());MusicSetScene(scene);MusicSetMasterVolume(musicVolumeF);
    MusicSetPaused(pausedAudio||minimized||(calibActive&&!focused));MusicTick(dt);
}
#endif
