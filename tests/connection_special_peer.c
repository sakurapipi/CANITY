/* Actual normal dedicated client receives public and owner-only packets. A hidden
   Win32 DIB drives the CPU rendering code; no foreground or physical device used. */
#include "coop/coop_sim.h"
#include "coop/coop_special.h"
#include "coop/coop_immersion.h"
#include "ui.h"
#include "lang.h"
#include "coop/coop_session.h"
#include "network/net_online.h"
#include "network/net_visible_actors.h"
#include "network/net_protocol.h"
#include "game.h"
#include "loop_private.h"
#include "render.h"
#include "sprites.h"
#include "art.h"
#include "present_api.h"
#include "world_api.h"
#include "spider.h"
#include "warden.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
int __wrap_PlatFocused(void){return 1;}void __wrap_PlatShowCursor(int a){(void)a;}
void __wrap_PlatSetCapture(int a){(void)a;}void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}
void __wrap_PlaySfx(int a,float b){(void)a;(void)b;}
void __wrap_AudioPlayWorld(int i,float x,float y,float v,float r,int p){(void)i;(void)x;(void)y;(void)v;(void)r;(void)p;}
static int pull,actor,frame,rr[3],lastmask=-1,publicSamples,privateSamples,webFrames,otherText,webText,drawn,pulses;
static char expectedHud[120];
void __real_DrawTextSmallLiteralWin(int,int,const char*,unsigned);
void __wrap_DrawTextSmallLiteralWin(int x,int y,const char*t,unsigned c){
 if(frame&&t&&expectedHud[0]&&!strcmp(t,expectedHud))webText++;
 __real_DrawTextSmallLiteralWin(x,y,t,c);
}
float __real_WardenX(void);float __real_SpiderX(void);float __real_ScavengerX(void);
float __wrap_WardenX(void){if(frame)rr[0]++;return __real_WardenX();}
float __wrap_SpiderX(void){if(frame)rr[1]++;return __real_SpiderX();}
float __wrap_ScavengerX(void){if(frame)rr[2]++;return __real_ScavengerX();}
int __real_NetReadVisibleActors(const uint8_t*,size_t,CoopWorldState*,uint32_t*);
int __wrap_NetReadVisibleActors(const uint8_t*b,size_t n,CoopWorldState*w,uint32_t*t){
 int r=__real_NetReadVisibleActors(b,n,w,t);
 if(r){lastmask=0;for(int k=0;k<3;k++)if(w->special.actor[k].active)lastmask|=1<<k;publicSamples++;}
 return r;}
int __real_NetReceiveFieldState(const uint8_t*,size_t,int,NetFieldCursor*);
int __wrap_NetReceiveFieldState(const uint8_t*b,size_t n,int owner,NetFieldCursor*c){
 int r=__real_NetReceiveFieldState(b,n,owner,c);
 if(r){privateSamples++;CoopWorldState*w=CoopWorld();
   if(w->special.webRemain[owner]>0){webFrames++;if(owner!=0)otherText++;}
   for(int i=0;i<4;i++)if(i!=owner&&w->special.webRemain[i]>0)otherText++;}
 return r;}
void __wrap_CoopInputSampleDesktop(CoopInputFrame*f,unsigned seq,float dt){(void)dt;CoopInputClear(f);f->seq=seq;
 if(actor==0&&pull){pull++;if(pull==2||pull==3||pull==4||pull==11||pull==12||pull==13){f->buttons=COOP_BTN_INTERACT;if(pull==2||pull==11)pulses++;}if(pull>24)pull=0;}}
static int paint(int pid){CoopWorldState*w=CoopWorld(); if(!pixels){resIndex=0;renderScaleIndex=0;
 winW=resolutions[0][0];winH=resolutions[0][1];InitPixels();SpritesInit();GenerateThemeTextures(0);BuildShadeTables();InitWorkers();}
 /* Orient the observer toward the staged group; turn direction is owned by local view. */
 w->players[pid].dirX=1;w->players[pid].dirY=0;w->players[pid].planeX=0;w->players[pid].planeY=.66f;
 CoopSyncLocalViewToEngine();
 CoopLocalMotionHint(g_lang!=LANG_ZH,expectedHud,sizeof expectedHud);frame=1;RenderFrame();frame=0;GdiFlush();
 if(!pixels||g_hwnd||renderH<32||renderW<32)return 0;
 FILE*f=fopen("observed.ppm","wb");if(!f)return 0;fprintf(f,"P6\n%d %d\n255\n",renderW,renderH);int changed=0;
 for(int i=0;i<renderW*renderH;i++){unsigned c=pixels[i];if(c!=pixels[0])changed++;
 fputc((c>>16)&255,f);fputc((c>>8)&255,f);fputc(c&255,f);}fclose(f);drawn=changed>200;
 printf("DIB %dx%d populated=%d model-render-read=%d/%d/%d\n",renderW,renderH,changed,rr[0],rr[1],rr[2]);fflush(stdout);
 return drawn;}
int main(int argc,char**argv){
 if(argc!=5||!getenv("CANITY_NET_LOOPBACK_ONLY")||!getenv("CANITY_DATA_DIR"))return 2;
 actor=atoi(argv[1]);int called=0,sent=0,config=0,ready=0,start=0,checked=0,entered=0,seen=0;unsigned long long then=GetTickCount64(),paintAt=0;
 NetOnlineInit();if(!NetOnlineConnectDirectory(argv[2]))return 3;
 while(GetTickCount64()-then<40000){
  NetOnlineTick(.01f);int s=NetOnlineGetState(),pid=NetOnlineGetLocalPid();
  if(s==ONLINE_STATE_READY&&!called){if(!actor)called=NetOnlineCreateRoom("four-special-audit","",NET_REGION_CN_EAST,COOP_MODE_NORMAL,COOP_TIER_3,4,0);
   else{FILE*f=fopen(argv[3],"r");if(f){char code[12];if(fscanf(f,"%11s",code)==1&&strlen(code)==6)called=NetOnlineJoinByCode(code,"");fclose(f);}}}
  const NetOnlineRoster*r=NetOnlineGetRoster();
  if(s==ONLINE_STATE_LOBBY&&r&&pid>=0&&r->base.configVersion){
   if(!actor&&!sent){FILE*f=fopen(argv[3],"w");if(f){fputs(r->roomCode,f);fclose(f);sent=1;}}
   if(!config)config=NetOnlineSetLocalPrincipal(1);
   if(!ready&&r->base.seats[pid].principalIndex==1)ready=NetOnlineToggleReady();
   if(!actor&&!start&&r->base.seats[0].ready&&r->base.seats[1].ready&&r->base.seats[2].ready&&r->base.seats[3].ready)start=NetOnlineStartCountdown(1);
  }
  if(s==ONLINE_STATE_IN_MATCH&&pid>=0){entered=1;CoopWorldState*w=CoopWorld();
   /* Process launch order is irrelevant: the dedicated seat is authoritative. */
   if(pid==0&&actor!=0)return 5;
   if(pid==0&&w->special.webRemain[0]>0&&!seen){seen=1;pull=1;}
   if(!paintAt&&publicSamples>=5&&privateSamples>=2&&lastmask==(pid<2?7:0)&&(pid!=0||webFrames>0)){
     if(!paint(pid))return 6;
     paintAt=GetTickCount64();
   }
   if(paintAt&&GetTickCount64()-paintAt>1800&&publicSamples>=12&&privateSamples>=5&&lastmask==(pid<2?7:0)&&
      !otherText&&(pid==0?webFrames>1&&pulses==2&&webText>0:webFrames==0&&webText==0)&&
      (pid<2?(rr[0]&&rr[1]&&rr[2]):(!rr[0]&&!rr[1]&&!rr[2]))){checked=1;break;}
  }
  Sleep(10);
 }
 printf("OBSERVER client=%d seat=%d entered=%d publicFrames=%d mask=%d ownerFrames=%d webFrames=%d stray=%d inputEdges=%d renderRefs=%d,%d,%d webHud=%d ok=%d\n",
  actor,NetOnlineGetLocalPid(),entered,publicSamples,lastmask,privateSamples,webFrames,otherText,pulses,rr[0],rr[1],rr[2],webText,checked);
 fflush(stdout);return checked?0:7;
}
