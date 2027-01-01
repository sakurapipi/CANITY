/* Rendering contract, not a synthetic claim of tool gameplay: establish
 * actual EAST ENTRY, use production impact/role views, and validated flight
 * wire fixtures for pixels. Resource-less link is the portable renderer. */
#include "rc4_room_walk_helpers.h"
#include "airlock_p6.h"
#include "station_combat_p6.h"
#include "airlock_effects_p6.h"
#include "phase.h"
#include "warden.h"
#include "wallet.h"
#include <stdint.h>
static int checks,fails,physical[256];
#define C(x) do{checks++;if(!(x)){fails++;fprintf(stderr,"FAIL %d %s\n",__LINE__,#x);}}while(0)
int __wrap_PlatKeyDown(int k){return k>0&&k<256?physical[k]:0;}
int __wrap_PlatMinimized(void){return 0;}
void __wrap_PlatWindowSize(int*w,int*h){*w=winW;*h=winH;}
static unsigned *base;
static int drift;
static void step(void){PollInput();Update(.02f);}
static void button(int action,int down){
 int k=g_bindings[action];if(physical[k]==down)return;
 physical[k]=down;if(down)CanityKeyDown(k,0);else CanityKeyUp(k);
}
static void cleared(void){C(AirP6FlightRestore(NULL));AirP6EffectsReset();}
static void frame(void){Render3D();}
static int changedFrom(const unsigned *reference,int rows){
 int n=0;
 for(size_t i=0;i<(size_t)renderW*rows;i++){
    unsigned a=reference[i],b=pixels[i];int delta=0;
    for(int sh=0;sh<=16;sh+=8)delta+=abs((int)((a>>sh)&255)-(int)((b>>sh)&255));
    n+=delta>28;
 }
 return n;
}
static int changed(void){return changedFrom(base,renderH);}
static void saveFrame(const char *path){
 FILE*f=fopen(path,"wb");if(!f){C(0);return;}
 fprintf(f,"P6\n%d %d\n255\n",renderW,renderH);
 for(size_t i=0;i<(size_t)renderW*renderH;i++){unsigned c=pixels[i];fputc(c>>16&255,f);fputc(c>>8&255,f);fputc(c&255,f);}fclose(f);
}
static void shotReceipt(const char *kind,int item,int persist){
 frame();int n=changed();
 printf("VISIBLE %s %d pixels=%d baseline-drift=%d\n",kind,item,n,drift);
 C(n>drift+8);
 /* A visible smoke cloud must change the scene, not merely its tiny
    radius indicator. At 800x600 the ring-alone baseline was 353/664. */
 if(!strcmp(kind,"zone")&&item==2)C(n>drift+1500);
 if(persist){char path[80];snprintf(path,sizeof path,"%s-%02d.ppm",kind,item);
    /* Save the already-tested frame, no second simulation. */
    saveFrame(path);
 }
 cleared();frame();int after=changed();
 C(after<=drift+8);
}
static void flight(int item){
 AirP6FlightWire w={.version=AIR_P6_FLIGHT_WIRE_VERSION,.floor=(uint32_t)currentLevel,
                    .roomSeed=roomSeedUsed,.region=AIR_P6_EAST};
 w.flight[0]=(AirP6FlightRecord){.active=1,.item=(uint32_t)item,.x=3.7f,.y=2.5f,.z=.67f,
                                .vx=1.f,.life=1.f,.age=.25f,.charge=1.f};
 C(AirP6FlightValidate(&w));C(AirP6FlightRestore(&w));
 int actual=-1;float x,y,z;C(AirP6ProjectileAt(0,&x,&y,&z,&actual,NULL)&&actual==item&&fabsf(x-3.7f)<.001f&&fabsf(z-.67f)<.001f);
 shotReceipt("flight",item,item==1||item==5||item==7);
}
static int findZone(int item){
 for(int i=0;i<AIR_P6_EFFECT_LIMIT;i++){int actual=-1;if(AirP6EffectAt(i,&actual,NULL,NULL,NULL,NULL)&&actual==item)return i;}
 return -1;
}
static void zone(int item){
 AirP6EffectImpact(item,3.7f,2.5f,1.f,0);
 if(item==2)AirP6EffectTick(1.5f);
 int i=findZone(item);C(i>=0);
 if(i<0){cleared();return;}
 float radius,ttl;C(AirP6EffectAt(i,NULL,NULL,NULL,&radius,&ttl)&&ttl>0);
 if(item==5)C(radius==0);
 shotReceipt("zone",item,item==0||item==2||item==5||item==7||item==13);
}
int main(int argc,char**argv){
 if(argc!=2||!getenv("CANITY_DATA_DIR"))return 2;
 (void)aim;(void)capture;
 int want=atoi(argv[1]);winW=800;winH=600;resIndex=RES_AUTO;renderScaleIndex=0;
 PlatPresentLoadPreference();InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
 rng_world_seed(310068);RunRngSeed(310068);LoopQueueStart(START_NORMAL,0);StartGame();C(AirP6External());
 for(int i=0;i<MON_HUNTER_MAX;i++)monHunters[i].active=0;
 for(int i=0;i<LIGHTBEAST_MAX;i++)lightBeasts[i].active=0;
 WardenReset();AirDoor door;C(AirGetDoor(0,&door));breakerOpen=1;
 for(int i=0;i<70;i++)AirSyncGate(.02f);
 posX=door.x-.35f*door.nx;posY=door.y-.35f*door.ny;
 dirX=door.nx;dirY=door.ny;ApplyFov();step();
 button(ACT_MOVE_FWD,1);for(int i=0;i<80&&air.phase!=AIR_ENTRY;i++)step();
 button(ACT_MOVE_FWD,0);step();C(air.phase==AIR_ENTRY);
 if(air.phase!=AIR_ENTRY)return 3;
 /* Legal rendering pose fixture; simulation/region logic remains unchanged. */
 air.x=2.0f;air.y=2.5f;dirX=1;dirY=0;ApplyFov();step();step();
 C(AirP6LocalPosition(3.7f,2.5f));C(AirP6LocalClear(air.x,air.y,3.7f,2.5f));
 vignetteOn=0;flashlightOn=1;sanity=SanityMax();battery=BatteryMax();cleared();
 for(int i=0;i<100;i++){frame();if(want!=1||UiFieldCombine())break;Sleep(8);}
 C(UiFieldCombine()==(want==1));C(VolumeActive()==(want!=2));
 if(UiFieldCombine()!=(want==1)||VolumeActive()!=(want!=2))return 7;
 base=malloc((size_t)renderW*renderH*sizeof(*base));if(!base)return 6;
 frame();memcpy(base,pixels,(size_t)renderW*renderH*sizeof(*base));frame();drift=changed();
 printf("BACKEND %d actual Combine=%d Volume=%d %dx%d baseline drift=%d\n",want,UiFieldCombine(),VolumeActive(),renderW,renderH,drift);
 const int ballistic[]={0,1,2,3,4,5,6,7,8,9,11,13};
 for(unsigned i=0;i<sizeof ballistic/sizeof ballistic[0];i++)flight(ballistic[i]);
 const int zones[]={0,2,3,4,5,7,8,9,11,13};
 for(unsigned i=0;i<sizeof zones/sizeof zones[0];i++)zone(zones[i]);
 AirP6EffectImpact(5,3.7f,2.5f,1,0);C(AirP6EffectAbilityEdge());float radius=0;
 int j=findZone(5);C(j>=0&&AirP6EffectAt(j,NULL,NULL,NULL,&radius,NULL)&&radius>0);
 shotReceipt("armed",5,1);
 phaseOwned=1;phaseCharges=1;phaseBeacons=1;AirP6EffectImpact(6,3.7f,2.5f,1,0);C(AirP6PhaseAt(NULL,NULL));
 shotReceipt("anchor",6,1);
 for(int role=1;role<=2;role++){float x,y;int actual=-1;
   C(AirP6RoleActivate(role,6,&x,&y));C(AirP6RoleAt(&actual,NULL,NULL,NULL,NULL,NULL)&&actual==role);
   shotReceipt("role",role,1);
 }
 AirP6EffectSpawnWeb(3.7f,2.5f,4);C(findZone(14)>=0);shotReceipt("web",14,1);
 AirP6EffectWire w={.version=AIR_P6_EFFECT_WIRE_VERSION,.floor=(uint32_t)currentLevel,.seed=(uint32_t)roomSeedUsed,.region=AIR_P6_EAST};
 w.zones[0]=(AirP6EffectRecord){16,9,3.7f,2.5f,1,.5f,0};C(AirP6EffectValidate(&w));C(AirP6EffectRestore(&w));C(findZone(15)>=0);shotReceipt("bag",15,1);
 /* A distant real web has no normal cue; the same dust impact reveals
    it. Compare against dust-alone to prove the web, not just dust ring. */
 size_t bytes=(size_t)renderW*renderH*sizeof(*base);
 unsigned *ref=malloc(bytes);if(!ref)return 6;
 AirP6EffectSpawnWeb(5.1f,2.5f,4);C(findZone(14)>=0);C(!AirP6EffectRevealAt(5.1f,2.5f,14));
 frame();C(changed()<=drift+8);
 AirP6EffectImpact(11,5.1f,2.5f,1,0);C(AirP6EffectRevealAt(5.1f,2.5f,14));
 frame();memcpy(ref,pixels,bytes);saveFrame("dust-revealed-web.ppm");
 cleared();AirP6EffectImpact(11,5.1f,2.5f,1,0);frame();int webInk=changedFrom(ref,renderH);
 printf("REVEALED web additional pixels=%d\n",webInk);C(webInk>drift+8);
 cleared();frame();C(changed()<=drift+8);
 /* Validated legacy follower wire is the actual admitted actor, not a fake
    sprite. Actor frozen for this render audit; echo itself is actual impact. */
 AirFollowWire actor={.floor=currentLevel,.seed=roomSeedUsed};
 actor.actors[0]=(AirFollower){1,4.2f,2.5f,.5f};actor.speed[0]=1.5f;actor.stun[0]=1.f;
 AirFollowLoad(&actor);C(AirP6LocalActor(0,NULL,NULL));C(!AirP6EchoActor(0));
 frame();memcpy(ref,pixels,bytes);
 AirP6EffectImpact(4,3.7f,2.5f,1,0);C(AirP6EchoActor(0));C(!AirP6EchoActor(1));
 frame();int upper=changedFrom(ref,renderH/2);
 printf("REVEALED echo actor upper pixels=%d\n",upper);C(upper>drift+8);
 saveFrame("echo-admitted-actor.ppm");
 cleared();frame();C(changedFrom(ref,renderH)<=drift+8);
 actor.actors[0]=(AirFollower){0};actor.speed[0]=actor.stun[0]=0;AirFollowLoad(&actor);
 frame();C(changed()<=drift+8);free(ref);
 free(base);ShutdownWorkers();printf("P6 actual local visual %d/%d backend %d\n",checks-fails,checks,want);
 return fails?1:0;
}
