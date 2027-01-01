/* Focused, repeatable RenderFrame CPU wall times; never a monitor FPS/GPU timer.
 * Uses a real CPU or Combine backend, no foreground window or player profile. */
#include "rc4_room_walk_helpers.h"
#include "event_runtime.h"
#include "tactical_256.h"
#include "volume.h"
#include <stdint.h>
static int lookat(float x,float y){
 static const float rr[]={1.5f,1.0f,.6f,2.5f,3.0f};
 for(unsigned j=0;j<sizeof(rr)/sizeof(rr[0]);j++)for(int i=0;i<16;i++){
    float dx=cosf(i*.392699f),dy=sinf(i*.392699f),ax=x+dx*rr[j],ay=y+dy*rr[j];
    if(Blocked(ax,ay)||!HasLOS(ax,ay,x,y))continue;
    posX=ax;posY=ay;dirX=-dx;dirY=-dy;ApplyFov();return 1;}
 return 0;
}
static int scene(int k){
 if(k==0){levelEvent=EV_FLOOD;EventPlaceFloor();
   for(int y=2;y<MAP_HEIGHT-2;y++)for(int x=2;x<MAP_WIDTH-2;x++)
     if(EventWetCell(x,y)&&lookat(x+.5f,y+.5f))return 1;return 0;}
 if(k==1){smokes[0]=(SmokeCloud){posX+dirX*.42f,posY+dirY*.42f,6.f,1};return 1;}
 if(k==2)return Env256IsFinalContainmentFloor(currentLevel)&&roomTheme.active&&lookat(roomTheme.landmarkX,roomTheme.landmarkY);
 Tact256WheelSetOpen(1);return Tact256WheelOpen();
}
int main(int ac,char**av){
 (void)aim;(void)capture;if(ac!=3||!getenv("CANITY_DATA_DIR")||g_hwnd)return 2;
 int k=atoi(av[1]),gpu=atoi(av[2]);if(k<0||k>3||gpu<0||gpu>1)return 2;
 winW=1280;winH=720;resIndex=RES_AUTO;
 for(int i=0;i<RES_COUNT;i++)if(resolutions[i][0]==winW&&resolutions[i][1]==winH)resIndex=i;
 renderScaleIndex=0;g_lang=LANG_ZH;CanitySetRuleVersion(CANITY_RULES_256_RC1);
 rng_world_seed(31);RunRngSeed(31);PlatPresentLoadPreference();InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
 Config256SetSeedOverride(1,31);LoopQueueStart(START_NORMAL,0);StartGame();
 if(currentState!=STATE_PLAYING||LoopRunReplacementPending())return 3;
 for(int t=0;t<200;t++){Render3D();if(!gpu||UiFieldCombine())break;Sleep(12);}
 if(UiFieldCombine()!=gpu||!VolumeActive()){fprintf(stderr,"backend=%d requested=%d volume=%d\n",UiFieldCombine(),gpu,VolumeActive());return 4;}
 currentLevel=k==2?8:1;Config256SetSeedOverride(1,31337);GenerateLevel();
 if(!scene(k))return 5;unsigned h=2166136261u;for(unsigned j=0;j<sizeof(worldMap);j++)h=(h^((unsigned char*)worldMap)[j])*16777619u;
 printf("SCENE %d %d %d %d %d %d %u %.3f %.3f %.3f %.3f\n",k,gpu,renderW,renderH,currentLevel,roomSeedUsed,h,posX,posY,dirX,dirY);
 LARGE_INTEGER freq,t0,t1;QueryPerformanceFrequency(&freq);
 for(int frame=-12;frame<60;frame++){
   g_timeSec=9.+(frame+12)*.016;QueryPerformanceCounter(&t0);RenderFrame();QueryPerformanceCounter(&t1);
   if(frame>=0)printf("FRAME %d %.6f\n",frame,1000.0*(t1.QuadPart-t0.QuadPart)/freq.QuadPart);
 }
 ShutdownWorkers();return 0;
}
