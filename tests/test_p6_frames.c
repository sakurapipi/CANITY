/* Focused, repeatable RenderFrame CPU wall times; never a monitor FPS/GPU timer.
 * Uses a real CPU or Combine backend, no foreground window or player profile. */
#include "rc4_room_walk_helpers.h"
#include "event_runtime.h"
#include "tactical_256.h"
#include "volume.h"
#include <stdint.h>
#include <psapi.h>
#include "airlock.h"
#include "vertical258.h"
#include "help_book.h"
#include "warden.h"
#include "spider.h"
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
   for(int y=2;y<MAP_HEIGHT-2;y++)for(int x=2;x<MAP_WIDTH-2;x++){
     if(EventWetCell(x,y)&&lookat(x+.5f,y+.5f))return 1;}
   return 0;}
 if(k==1){smokes[0]=(SmokeCloud){posX+dirX*.42f,posY+dirY*.42f,6.f,1};return 1;}
 if(k==2)return Env256IsFinalContainmentFloor(currentLevel)&&roomTheme.active&&lookat(roomTheme.landmarkX,roomTheme.landmarkY);
 if(k==3){Tact256WheelSetOpen(1);return Tact256WheelOpen();}
 if(k==4){
   AirDoor d;if(!AirGetDoor(0,&d))return 0;breakerOpen=1;air.time=1.f;
   for(int i=0;i<2;i++){
      Monster*m=&monHunters[i];m->active=1;m->state=1;m->stun=0;m->speed=2.f;
      float side=i?.22f:-.22f;
      m->x=d.x-(.66f+i*.18f)*d.nx-side*d.ny;
      m->y=d.y-(.66f+i*.18f)*d.ny+side*d.nx;
      if(Blocked(m->x,m->y))return 0;
   }
   float x=(monHunters[0].x+monHunters[1].x)*.5f,y=(monHunters[0].y+monHunters[1].y)*.5f;
   static const float r[]={1.3f,1.6f,2.f,2.5f,3.f};
   for(unsigned j=0;j<sizeof(r)/sizeof(r[0]);j++)for(int i=0;i<16;i++){
      float dx=cosf(i*.392699f),dy=sinf(i*.392699f),px=x+dx*r[j],py=y+dy*r[j];
      if(Blocked(px,py)||!HasLOS(px,py,monHunters[0].x,monHunters[0].y)||
         !HasLOS(px,py,monHunters[1].x,monHunters[1].y))continue;
      int visible=1;
      for(int k=0;k<2;k++){
         float u=monHunters[k].x-px,v=monHunters[k].y-py;
         if(u*u+v*v<.64f || -(u*dx+v*dy)<.8f*hypotf(u,v))visible=0;
      }
      if(!visible)continue;
      posX=px;posY=py;dirX=-dx;dirY=-dy;ApplyFov();return 1;
   }
   return 0; /* don't substitute an empty/occluded corridor */
 }
 currentState=STATE_HELP;HelpBookOpen();HelpBookKey('3');
 /* Select a real skill field-book row with the longest rendered title. */
 int n=0;size_t len=0;for(int i=0;i<HelpBookEntryCount();i++){
   const char *v=HelpBookEntryLabel(i);if(v&&strlen(v)>len){n=i;len=strlen(v);}
 }
 for(int i=0;i<n;i++)HelpBookKey(VK_DOWN);
 return len>0;
}
int main(int ac,char**av){
 (void)aim;(void)capture;if((ac!=3&&ac!=4)||!getenv("CANITY_DATA_DIR")||g_hwnd)return 2;
 int k=atoi(av[1]),gpu=atoi(av[2]);if(k<0||k>5||gpu<0||gpu>1)return 2;
 winW=1280;winH=720;resIndex=RES_AUTO;
 for(int i=0;i<RES_COUNT;i++)if(resolutions[i][0]==winW&&resolutions[i][1]==winH)resIndex=i;
 renderScaleIndex=0;g_lang=LANG_ZH;CanitySetRuleVersion(CANITY_RULES_256_RC1);
 rng_world_seed(31);RunRngSeed(31);PlatPresentLoadPreference();InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
 Config256SetSeedOverride(1,31);LoopQueueStart(START_NORMAL,0);StartGame();
 if(currentState!=STATE_PLAYING||LoopRunReplacementPending())return 3;
 for(int t=0;t<200;t++){Render3D();if(!gpu||UiFieldCombine())break;Sleep(12);}
 if(UiFieldCombine()!=gpu||!VolumeActive()){fprintf(stderr,"backend=%d requested=%d volume=%d\n",UiFieldCombine(),gpu,VolumeActive());return 4;}
 currentLevel=k==2?8:1;
 if(ac==4&&atoi(av[3]))VerticalRestore((StorySave258){3,1,0,0});
 Config256SetSeedOverride(1,31337);GenerateLevel();
 /* Controlled visual stimuli: unrelated pursuits are not part of the paired
    scene; the portal case explicitly recreates two visible hunting actors. */
 for(int i=0;i<MON_HUNTER_MAX;i++)monHunters[i].active=0;
 for(int i=0;i<LIGHTBEAST_MAX;i++)lightBeasts[i].active=0;
 WardenReset();SpiderReset();ScavengerReset();CollectorReset();
 if(!scene(k))return 5;
 unsigned h=2166136261u;for(unsigned j=0;j<sizeof(worldMap);j++)h=(h^((unsigned char*)worldMap)[j])*16777619u;
 unsigned fx=2166136261u;
 #define HASH(v) do{fx=(fx^(unsigned)(v))*16777619u;}while(0)
 for(int i=0;i<roomPropCount;i++){HASH(roomProps[i].kind);HASH(roomProps[i].active);HASH((int)(roomProps[i].x*1024));HASH((int)(roomProps[i].y*1024));}
 for(int i=0;i<containerCount;i++){HASH(containers[i].content);HASH(containers[i].active);HASH((int)(containers[i].x*1024));HASH((int)(containers[i].y*1024));}
 for(int i=0;i<Env256WorldObjectCount();i++){const EnvWorldObject*o=Env256WorldObjectAt(i);HASH(o->kind);HASH(o->state);HASH((int)(o->x*1024));HASH((int)(o->y*1024));}
 for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++)HASH(EventWetCell(x,y));
 for(int i=0;i<MON_HUNTER_MAX;i++)if(monHunters[i].active){HASH(i+1);HASH(monHunters[i].state);HASH((int)(monHunters[i].x*1024));HASH((int)(monHunters[i].y*1024));}
 #undef HASH
 printf("SCENE %d %d %d %d %d %d %u %.3f %.3f %.3f %.3f props=%d crates=%d fixture_actor=%u marker=%u scale=%d event=%d wheel=%d\n",k,gpu,renderW,renderH,currentLevel,roomSeedUsed,h,posX,posY,dirX,dirY,roomPropCount,containerCount,fx,VerticalCapture(1,posX,posY).generation,renderScaleIndex,levelEvent,Tact256WheelOpen());
 LARGE_INTEGER freq,t0,t1;QueryPerformanceFrequency(&freq);
 for(int frame=-12;frame<60;frame++){
   g_timeSec=9.+(frame+12)*.016;QueryPerformanceCounter(&t0);RenderFrame();QueryPerformanceCounter(&t1);
   if(frame>=0)printf("FRAME %d %.6f\n",frame,1000.0*(t1.QuadPart-t0.QuadPart)/freq.QuadPart);
 }
 PROCESS_MEMORY_COUNTERS pm={0};pm.cb=sizeof(pm);if(!GetProcessMemoryInfo(GetCurrentProcess(),&pm,sizeof(pm)))return 6;
 printf("PEAK_WS %llu\n",(unsigned long long)pm.PeakWorkingSetSize);
 ShutdownWorkers();return 0;
}
