/* Input-driven calibration timing with a synthetic host/audio clock. Audio assets
   and the original score are never altered; the real runtime plays the same chart. */
#include "game.h"
#include "save.h"
#include "state.h"
#include "loop_api.h"
#include "present_api.h"
#include "loop_private.h"
#include "calibration.h"
#include "music.h"
#include "score_charts.h"
#include "shop.h"
#include "plat.h"
#include "config_256.h"
#include <stdio.h>
#include <math.h>
static int checks,fail,seeks;
static float sought;
#define CK(c,msg) do{checks++;if(!(c)){fail++;printf("FAIL %d %s\n",__LINE__,msg);}}while(0)
#define DT (1.f/240.f)
#define LATENCY .06f
int __wrap_PlatFocused(void){return 1;}
int __wrap_PlatKeyDown(int vk){(void)vk;return 0;}
void __wrap_PlatShowCursor(int enabled){(void)enabled;}
int __wrap_MusicPrepareForCalibration(void){return 1;}
void __wrap_MusicSeekSeconds(float t){seeks++;sought=t;}
MusicScene __wrap_MusicCurrentScene(void){return MUSIC_EXPLORE;}
float __wrap_AudioOutputLatencySeconds(void){return LATENCY;}
static void tap(int vk){CanityKeyDown(vk,0);CanityKeyUp(vk);}
static float baselineSpeed(float elapsed){
 float f=fmaxf(0.f,fminf(1.f,(elapsed-4.f)/32.f));
 return 2.30f+(2.2f/.75f-2.30f)*f*f*(3.f-2.f*f);
}
static void checkRoute(int station){
 ResetRunModeFlags();currentState=STATE_MAIN_MENU;runInProgress=0;
 LoopQueueStart(START_NORMAL,0);StartGame();
 if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
 hiddenIn=0;calibCooldown=0;seeks=0;sought=-1;
 CK(hideSpotCount>0,"generated level has ordinary concealment");
 posX=hideSpots[0].x;posY=hideSpots[0].y;
 if(station){currentState=STATE_SAFEHOUSE;shopPage=SHP_REST;shopRow=4;ShopActivate();}
 else {CanityKeyDown(VK_SPACE,0);CalibHandleInput(0);CanityKeyUp(VK_SPACE);}
 CK(calibActive && CalibReadyState()==1,"actual station / hidden entry routes reach start prompt");
 for(int i=0;i<120;i++)CalibTick(DT);
 CK(CalibReadyState()==1 && seeks==0 && CalibProgress()==0,"wait for player start; no automatic play");
 tap('Q');CK(CalibReadyState()==2 && fabsf(CalibLeadIn()-.625f)<.0001f,"READY duration is half of previous 1.25 seconds");
 const ScoreChart *c=&scoreCharts[MUSIC_EXPLORE];
 int extra=0;
 for(int i=1;i<c->count;i++)if(c->notes[i].ms-c->notes[i-1].ms>=550)extra++;
 CK(extra>0 && CalibNoteCount()==c->count+extra,"original plus one note per qualifying gap");
 int ticks=0,readyEnd=0;
 while(!seeks && ticks<1200 && calibActive){
   CalibTick(DT);ticks++;
   if(!readyEnd && CalibReadyState()==0)readyEnd=ticks;
   CK(CalibCombo()==0 && CalibErrors()==0 && CalibProgress()==0,"no pre-play note judgement");
 }
 const float t=ticks*DT;
 CK(readyEnd>0 && fabsf(readyEnd*DT-.625f)<DT*2,"visible countdown half");
 CK(seeks==1 && fabsf(t-1.825f)<DT*3,"READY + silent chart entry = half of old 3.65 seconds, within 3 logic ticks");
 CK(fabsf((ticks-readyEnd)*DT-1.20f)<DT*2,"remaining silent entry half");
 CK(fabsf(sought-(float)c->startSample/44100.f)<.00001f,"unchanged chart audio seek");
 /* The clock is still latency compensated and every judgement advances in original song time. */
 float expectedFirst=c->notes[0].ms*.001f+LATENCY+.006f;
 CK(fabsf(CalibNoteOffset(0)-expectedFirst)<DT*2,"same latency and first-note offset at playback");
 CK(fabsf(CalibSpeedScale()-baselineSpeed(0))<.001f,"initial approach speed unchanged");
 int sampled=0,beats=0,songTicks=0;
 const float samples[]={4.f,20.f,36.f};
 while(calibActive && songTicks<11000){
   CalibTick(DT);songTicks++;
   for(int i=0;i<CalibNoteCount() && calibActive;i++){
     float off=CalibNoteOffset(i);
     if(fabsf(off)<DT*.70f){
       int prev=CalibCombo();tap("QWER"[CalibNoteLane(i)]);
       if(CalibCombo()>prev)beats++;
     }
   }
   const float elapsed=CalibProgress()*40.f;
   if(sampled<3 && elapsed>=samples[sampled]){
     CK(fabsf(CalibSpeedScale()-baselineSpeed(elapsed))<.001f,"original approach acceleration at song-time checkpoint");sampled++;
   }
 }
 CK(sampled==3 && beats>10 && CalibErrors()<=5,"real score progressed through all acceleration checkpoints");
 CK(!calibActive && fabsf(songTicks*DT-(40.f+LATENCY+.006f))<DT*4,"forty-second actual song time unchanged");
 CK(seeks==1,"no playback restart or extra seek");
 printf("%s READY=%.4f song-entry=%.4f click-to-play=%.4f song-runtime=%.4f; judged=%d\n",
       station?"station":"hiding",readyEnd*DT,(ticks-readyEnd)*DT,t,songTicks*DT,beats);
}
int main(void){
 LoadSettings();CanitySetRuleVersion(CANITY_RULES_256_RC1);
 checkRoute(0);checkRoute(1);printf("rhythm startup-only timing: %d checks, %d failures\n",checks,fail);return !!fail;
}
