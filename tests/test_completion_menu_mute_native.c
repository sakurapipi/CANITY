/* Isolated no-device proof of production menu clock and MUTE route.
 * Synthetic test fixture selects a real seeded Endless floor and player position;
 * full real gameplay balance and subjective sound quality are not asserted. */
#include "common.h"
#include "game.h"
#include "save.h"
#include "state.h"
#include "render.h"
#include "loop_api.h"
#include "loop_private.h"
#include "config_256.h"
#include "system_256.h"
#include "room_theme.h"
#include "hatch.h"
#include "music_frame.h"
#include "core_rng.h"
#include "environment_256.h"
#include "event_runtime.h"
#include "audio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
static int checks,failures,cues[5],world_calls,last_sound,ambient_calls,expiry_calls,muted,tier;
static float entryX,entryY;
#define OK(x) do{++checks;if(!(x)){++failures;fprintf(stderr,"FAIL %d %s\n",__LINE__,#x);}}while(0)
void __real_MusicSetRoomAmbienceMuted(int);
void __wrap_MusicSetRoomAmbienceMuted(int z){muted=z;__real_MusicSetRoomAmbienceMuted(z);}
void __real_MusicMoodPublish(int,float,int,int);
void __wrap_MusicMoodPublish(int t,float g,int p,int d){tier=t;__real_MusicMoodPublish(t,g,p,d);}
void __wrap_PlaySfx(int id,float v){(void)v; const int kinds[5]={SFX_HUM,SFX_METAL_SCRAPE,SFX_BREATH,SFX_HUNTER_VOICE,SFX_HINGE};for(int i=0;i<5;i++)if(kinds[i]==id)cues[i]++;}
void __wrap_AudioPlayWorld(int id,float x,float y,float v,float r,int p){(void)v;++world_calls;last_sound=id;if(p==1&&fabsf(r-14.f)<.01f&&Dist2(x,y,roomTheme.landmarkX,roomTheme.landmarkY)<.01f)ambient_calls++;if(p==4&&id==SFX_SCREAM)expiry_calls++;}
static int has(unsigned s,int depth){int a[3];int n=Sys256EndlessRollAnomalies(s,Sys256EndlessStageFor(depth),a);for(int i=0;i<n;i++)if(a[i]==END_ANOM_MUTE_ZONE)return 1;return 0;}
static unsigned seed_for(int d,int on){for(unsigned s=1;s<100000;s++)if(has(s,d)==on)return s;abort();}
static double measure(int frames){double sq=0;const int chunk=441;float l[441],r[441];for(int j=0;j<frames;j++){memset(l,0,sizeof l);memset(r,0,sizeof r);MusicGameFrame(.02f,0,1);MusicMoodMix(l,r,chunk);for(int k=0;k<chunk;k++)sq+=((double)l[k]*l[k]+(double)r[k]*r[k])*.5;}return sqrt(sq/(frames*chunk));}
static void seeded_floor(int depth,unsigned seed){
    currentLevel=depth;int generatedVersion=g_c256.mapGenVersion;Config256ResetRun(seed,1);g_c256.mapGenVersion=generatedVersion;Sys256ResetRun(seed);Env256ResetRun();EventResetRun();
    srand(57);rng_world_seed(57);RunRngSeed(57);GenerateLevel();
    OK(currentState==STATE_PLAYING && g_c256.mapGenVersion==CANITY_MAPGEN_256_DENSE);
    OK(roomTheme.active && isfinite(roomTheme.landmarkX) && isfinite(roomTheme.landmarkY));
    entryX=posX;entryY=posY;posX=roomTheme.landmarkX;posY=roomTheme.landmarkY;hiddenIn=-1;flashlightOn=0;calibActive=0;
}
/* Optional genuine synthetic save fixtures for the browser audio route.
   Export only to the explicit QA output directory from an isolated profile. */
static void export_case(int depth,const char *tag){
    const char *dir=getenv("CANITY_QA_MUTE_SAVE_DIR");if(!dir || !*dir)return;
    char src[MAX_PATH],dst[MAX_PATH*3];
    float x=posX,y=posY;posX=entryX;posY=entryY;
    SaveGame();OK(g_saveState==1 && !g_saveError);
    if(g_saveState==1 && !g_saveError){
        SavePathForSlot(0,g_saveSlot,src,sizeof src);
        snprintf(dst,sizeof dst,"%s/%d-%s.sav",dir,depth,tag);
        OK(CopyFileA(src,dst,FALSE));
    }
    posX=x;posY=y;
}
static void music_and_room(int depth){
    unsigned off=seed_for(depth,0),on=seed_for(depth,1);
    seeded_floor(depth,off);OK(!Sys256ExpandedAnomaly(END_ANOM_MUTE_ZONE));
    sanity=SanityMax()*.50f;musicVolumeF=.8f;export_case(depth,"open"); (void)measure(100);double roomOn=measure(30);
    OK(tier==MUSIC_MOOD_UNEASY && !muted && roomOn>.001);
    RoomThemeLoadEvent(-1,0);roomTheme.ambientClock=0;ambient_calls=0;RoomThemeTick(.2f);int incidentalOn=ambient_calls;OK(incidentalOn>0);
    seeded_floor(depth,on);OK(Sys256ExpandedAnomaly(END_ANOM_MUTE_ZONE));
    sanity=SanityMax()*.50f;export_case(depth,"mute");(void)measure(100);double roomOff=measure(30);
    OK(tier==MUSIC_MOOD_UNEASY && muted && roomOff<.0001 && roomOff<roomOn*.05);
    RoomThemeLoadEvent(-1,0);roomTheme.ambientClock=0;ambient_calls=0;RoomThemeTick(.2f);int incidentalOff=ambient_calls;OK(incidentalOff==0);
    RoomThemeStartEvent(HATCH_BOILER,5.f);roomTheme.ambientClock=0;ambient_calls=0;RoomThemeTick(.2f);int eventCue=ambient_calls;OK(eventCue>0 && last_sound==SFX_STEP);
    RoomThemeStartEvent(HATCH_FLESH,.1f);expiry_calls=0;RoomThemeTick(.2f);int expiryCue=expiry_calls;OK(expiryCue>0);
    sanity=SanityMax()*.05f;export_case(depth,"crisis");(void)measure(100);double crisis=measure(30);OK(tier==MUSIC_MOOD_CRISIS && muted && crisis>.001);
    int version=g_c256.mapGenVersion;g_c256.mapGenVersion=CANITY_MAPGEN_256_ALCOVE;sanity=SanityMax()*.5f;(void)measure(100);double oldRoom=measure(30);OK(!muted && oldRoom>.001);g_c256.mapGenVersion=version;
    printf("F%d seeded off=%u on=%u room_rms=%.7f mute_rms=%.7f crisis_rms=%.7f prior_marker_rms=%.7f ambient_calls=%d/%d event=%d expiry=%d\n",depth,off,on,roomOn,roomOff,crisis,oldRoom,incidentalOn,incidentalOff,eventCue,expiryCue);
}
static void menu(void){
    currentState=STATE_MAIN_MENU;MainMenuBack();vignetteOn=1;MusicGameFrame(.02f,0,1);OK(UiMainMenuAmbientEnabled());
    memset(cues,0,sizeof cues);for(int i=0;i<1200;i++)MusicGameFrame(.25f,0,1);
    for(int k=0;k<5;k++){OK(cues[k]>0);}
    printf("menu actual cues five types=%d/%d/%d/%d/%d\n",cues[0],cues[1],cues[2],cues[3],cues[4]);
    vignetteOn=0;memset(cues,0,sizeof cues);for(int i=0;i<1200;i++)MusicGameFrame(.25f,0,1);OK(Sys256MenuAmbientCurrent()==MENU_BEAT_NONE);for(int k=0;k<5;k++)OK(!cues[k]);
    vignetteOn=1;for(int i=0;i<1200;i++)MusicGameFrame(.25f,0,0);OK(Sys256MenuAmbientCurrent()==MENU_BEAT_NONE);for(int k=0;k<5;k++)OK(!cues[k]);
}
int main(void){if(!getenv("CANITY_DATA_DIR"))return 2;LoadSettings();InitPixels();MusicInit();LoopQueueStart(START_ENDLESS,0);StartGame();if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    OK(CanityRules256Active() && isEndlessRun && g_c256.mapGenVersion==CANITY_MAPGEN_256_DENSE);
    music_and_room(11);music_and_room(36);menu();MusicShutdown();printf("Completion menu/MUTE %d/%d passed\n",checks-failures,checks);return failures!=0;
}
