/* Actual generated map258 approach, original world save and production renderer. */
#include "rc4_room_walk_helpers.h"
#include "spatial_anchor.h"
#include "cell_meta.h"
#include "room_archetype.h"
#include <string.h>
static int bad=0,saveFlag;
static unsigned caseMask[3];
static int materialAt(float x,float y){CellMeta *m=&cellMeta[(int)y][(int)x];return (m->roomId||(m->flags&CELLFLAG_ROOMWALL))&&m->themeId<THEME_COUNT?m->themeId:themeId;}
static int wallDevice(int k){switch(k){case ENV_OBJ_LIGHT_SWITCH:case ENV_OBJ_BREAKER_SUB:case ENV_OBJ_STEAM_VALVE:case ENV_OBJ_METAL_PIPE:case ENV_OBJ_FIRE_ALARM:case ENV_OBJ_EMERG_GEN:case ENV_OBJ_SERVICE_CAB:case ENV_OBJ_VENT_FAN:case ENV_OBJ_IRON_CHAIN:case ENV_OBJ_ACCESS_DOOR:case ENV_OBJ_MECH_CLOCK:return 1;default:return 0;}}
static int face(float x,float y,float px,float py){if(Blocked(px,py)||!HasLOS(px,py,x,y))return 0;float dx=x-px,dy=y-py,d=hypotf(dx,dy);if(d<.24f||d>1.8f)return 0;posX=px;posY=py;dirX=dx/d;dirY=dy/d;planeX=-dirY*.66f;planeY=dirX*.66f;Update(.016f);return 1;}
static int nicheFace(float x,float y,int kind,int idx,float *fx,float *fy,float *ax,float *ay){
    if(!SpatialAlcoveGeometryAt(x,y,fx,fy,ax,ay))return 0;
    const int cx=(int)x,cy=(int)y;int dx=(int)*fx,dy=(int)*fy;
    if(worldMap[cy][cx]||worldMap[cy+dy][cx+dx]||!worldMap[cy-dy][cx-dx]||!worldMap[cy+dx][cx-dy]||!worldMap[cy-dx][cx+dy]){printf("BAD blind niche topology\n");bad++;return 0;}
    for(int n=0;n<5;n++){float s=(n==0?0.f:n%2?.12f*((n+1)/2):-.12f*(n/2));if(!face(x,y,*ax-*fy*s,*ay+*fx*s)&&!face(x,y,*ax+*fx*.15f-*fy*s,*ay+*fy*.15f+*fx*s))continue;
        if(kind==0 && !hoverKind&&hideSpotNear<0&&Env256FindNearestObject(posX,posY,1.8f)==idx)return 1;
        if(kind==1 && hoverKind==1&&hoverIndex==idx)return 1;
        if(kind==2 && hideSpotNear==idx&&hoverKind==0)return 1;
    }return 0;
}
static void exportSave(const char *tag){if(!saveFlag)return;SaveGame();char from[1024],to[80];snprintf(from,sizeof from,"%s/canity-p20-0.sav",getenv("CANITY_DATA_DIR"));snprintf(to,sizeof to,"%s.sav",tag);FILE *in=fopen(from,"rb"),*os=fopen(to,"wb");if(!in||!os){if(in)fclose(in);if(os)fclose(os);bad++;return;}unsigned char bytes[4096];size_t n,t=0;while((n=fread(bytes,1,sizeof bytes,in))){if(fwrite(bytes,1,n,os)!=n)bad++;t+=n;}fclose(in);fclose(os);if(t<=1000)bad++;}
static void recordCase(int type,int mat,int seed,int floor,int idx,int subtype,float x,float y,float fx,float fy,float ax,float ay){char tag[64],name[80];snprintf(tag,sizeof tag,"material%d-kind%d",mat,type);snprintf(name,sizeof name,"%s.ppm",tag);capture(name);exportSave(tag);caseMask[type]|=1u<<mat;printf("TYPE=%d MAT=%d seed=%d F=%d idx=%d class=%d center=%.2f/%.2f face=%.0f/%.0f approach=%.2f/%.2f view=%.2f/%.2f route=%d\n",type,mat,seed,floor,idx,subtype,x,y,fx,fy,ax,ay,posX,posY,PlatGpuWallRoute());}
int main(int argc,char **argv){if(argc!=3||!getenv("CANITY_DATA_DIR")||g_hwnd)return 2;int gpu=atoi(argv[1]);saveFlag=atoi(argv[2]);(void)aim;resIndex=2;winW=1280;winH=720;renderScaleIndex=0;g_lang=LANG_ZH;rng_world_seed(31);RunRngSeed(31);PlatPresentLoadPreference();InitPixels();SpritesInit();BuildShadeTables();InitWorkers();CanitySetRuleVersion(CANITY_RULES_256_RC1);LoopQueueStart(START_NORMAL,0);StartGame();if(currentState!=STATE_PLAYING)return 3;for(int i=0;i<80;i++){Render3D();if(!gpu||UiFieldCombine())break;Sleep(8);}if(UiFieldCombine()!=gpu||g_c256.mapGenVersion!=CANITY_MAPGEN_256_DENSE)return 4;
for(int seed=31;seed<43;seed++)for(int f=1;f<=7;f++){
 int mat=RoomThemeMaterialForFloor(f);unsigned bit=1u<<mat;
 if((caseMask[0]&bit)&&(caseMask[1]&bit)&&(caseMask[2]&bit))continue;
 Config256SetSeedOverride(1,seed);currentLevel=f;GenerateLevel();g_lang=LANG_ZH;sanity=90;stamina=100;battery=90;flashlightOn=1;
 if(g_c256.mapGenVersion!=CANITY_MAPGEN_256_DENSE){bad++;continue;}
 for(int h=0;h<MON_HUNTER_MAX;h++){monHunters[h].active=0;}
 for(int h=0;h<LIGHTBEAST_MAX;h++){lightBeasts[h].active=0;}
 if(!(caseMask[0]&bit))for(int i=0;i<Env256WorldObjectCount();i++){
  const EnvWorldObject *o=Env256WorldObjectAt(i);float fx,fy,ax,ay;if(!o||!o->active||!wallDevice(o->kind)||materialAt(o->x,o->y)!=mat)continue;
  if(nicheFace(o->x,o->y,0,i,&fx,&fy,&ax,&ay)){recordCase(0,mat,seed,f,i,o->kind,o->x,o->y,fx,fy,ax,ay);break;}}
 if(!(caseMask[1]&bit))for(int i=0;i<containerCount;i++){
  const Container*c=&containers[i];const SpatialAnchor*a=SpatialAnchorFind(ANCHOR_CONTAINER,i);float fx,fy,ax,ay;if(!c->active||c->searched||!a||!a->recess||materialAt(c->x,c->y)!=mat)continue;
  if(nicheFace(c->x,c->y,1,i,&fx,&fy,&ax,&ay)){recordCase(1,mat,seed,f,i,Env256ContainerArchetypeFor(mat,c->content,i),c->x,c->y,fx,fy,ax,ay);break;}}
 if(!(caseMask[2]&bit))for(int i=0;i<hideSpotCount;i++){
  HideSpot*h=&hideSpots[i];const SpatialAnchor*a=SpatialAnchorFind(ANCHOR_HIDESPOT,i);float fx,fy,ax,ay;if(!h->active||h->broken||!a||!a->recess||materialAt(h->x,h->y)!=mat)continue;
  if(nicheFace(h->x,h->y,2,i,&fx,&fy,&ax,&ay)){recordCase(2,mat,seed,f,i,Env256HideArchetypeFor(mat,i),h->x,h->y,fx,fy,ax,ay);break;}}
 }
 printf("DENSE material mask: environment=%02x box=%02x hide=%02x; bad=%d\n",caseMask[0],caseMask[1],caseMask[2],bad);ShutdownWorkers();return bad||caseMask[0]!=127||caseMask[1]!=127||caseMask[2]!=127;}
