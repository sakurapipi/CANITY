#include "rc4_room_walk_helpers.h"
#include "spatial_anchor.h"
#ifdef WITH_NICHE_GEOMETRY
#include "barrier_geometry.h"
#endif
static int face(float x,float y,float px,float py){
    if(Blocked(px,py)||!HasLOS(px,py,x,y))return 0;
    float dx=x-px,dy=y-py,d=hypotf(dx,dy);if(d<.24f)return 0;
    posX=px;posY=py;dirX=dx/d;dirY=dy/d;planeX=-dirY*.66f;planeY=dirX*.66f;
    return 1;
}
static int face_near(float x,float y,float yaw){
    float a=yaw*3.14159265f/180.f;
    if(face(x,y,x+1.2f*cosf(a),y+1.2f*sinf(a)))return 1;
    for(float d=1.45f;d>.59f;d-=.25f)for(int i=0;i<16;i++)
        if(face(x,y,x+d*cosf(i*.3926991f),y+d*sinf(i*.3926991f)))return 1;
    return 0;
}
static int anchor_face(const SpatialAnchor *a){
#ifdef WITH_NICHE_GEOMETRY
    if(a->recess){
        float rad=a->yawDeg*3.14159265f/180.f;
        if(face(a->x,a->y,a->approachX+.30f*cosf(rad),a->approachY+.30f*sinf(rad)))return 1;
        return face(a->x,a->y,a->approachX,a->approachY);
    }
#endif
    return face_near(a->x,a->y,a->yawDeg);
}
static int exportSaves,saveErrors;
static void save_fixture(const char *label){
    if(!exportSaves)return;
    SaveGame();
    char from[1024],to[64];const char *base=getenv("CANITY_DATA_DIR");
    snprintf(from,sizeof from,"%s/canity-p20-0.sav",base);
    snprintf(to,sizeof to,"%s.sav",label);
    FILE *in=fopen(from,"rb");if(!in){printf("save fixture unavailable: %s\n",label);saveErrors++;return;}
    FILE *out=fopen(to,"wb");if(!out){fclose(in);saveErrors++;return;}
    unsigned char bytes[4096];size_t n,total=0;
    while((n=fread(bytes,1,sizeof bytes,in))){
        if(fwrite(bytes,1,n,out)!=n){saveErrors++;break;}
        total+=n;
    }
    if(!total||ferror(in))saveErrors++;
    fclose(in);if(fclose(out))saveErrors++;
}
int main(int argc,char **argv){
    if((argc!=3&&argc!=4)||!getenv("CANITY_DATA_DIR")||g_hwnd)return 2;
    exportSaves=argc==4;
    (void)aim;
    int gpu=atoi(argv[1]),maxSeeds=atoi(argv[2]);
    resIndex=2;winW=1280;winH=720;renderScaleIndex=0;g_lang=LANG_EN;
    rng_world_seed(31);RunRngSeed(31);PlatPresentLoadPreference();InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
    CanitySetRuleVersion(CANITY_RULES_256_RC1);LoopQueueStart(START_NORMAL,0);StartGame();
    if(currentState!=STATE_PLAYING||LoopRunReplacementPending())return 3;
    for(int t=0;t<80;t++){Render3D();if(!gpu||UiFieldCombine())break;Sleep(8);}
    if(UiFieldCombine()!=gpu)return 4;
    printf("hardware=%d route=%d mapgen=%d\n",gpu,PlatGpuWallRoute(),g_c256.mapGenVersion);
    unsigned seen=0;
    for(int s=31;s<31+maxSeeds && seen!=63;s++)for(int f=1;f<=8&&seen!=63;f++){
        Config256SetSeedOverride(1,s);currentLevel=f;GenerateLevel();
        for(int i=0;i<SpatialAnchorCount();i++){
            const SpatialAnchor *a=SpatialAnchorAt(i);float x=a->x,y=a->y;int target=0;
            if(a->kind==ANCHOR_CONTAINER){
#ifdef WITH_NICHE_GEOMETRY
                if(a->recess)target=1;
                else
#else
                if(a->supportKind==SUPPORT_WALL_INSET)target=1;
                else
#endif
                if(a->mountLayer==MOUNT_HIGH_SHELF)target=2;
            }else if(a->kind==ANCHOR_HIDESPOT){
#ifdef WITH_NICHE_GEOMETRY
                target=a->recess?4:8;
#else
                target=a->supportKind==SUPPORT_WALL_INSET?4:8;
#endif
            }
            if(!target||(seen&(unsigned)target)||!anchor_face(a))continue;
            printf("anchor seed%d F%d id%d x%.2f y%.2f yaw%.0f mount%d %.2fm near(%.2f,%.2f) support%d target%d\n",
                s,f,a->slotIndex,x,y,a->yawDeg,a->mountLayer,a->heightM,posX,posY,a->supportKind,target);
            char fn[32];snprintf(fn,sizeof fn,"anchor-%d.ppm",target);
            if(target==2){pitchLookEnabled=1;pitchRatio=.15f;UpdatePitch();}
            capture(fn);
            char tag[32];snprintf(tag,sizeof tag,"anchor-%d",target);save_fixture(tag);
            pitchRatio=0;UpdatePitch();seen|=target;
#ifdef WITH_NICHE_GEOMETRY
            if(a->recess){
                float ang=a->yawDeg*3.14159265f/180.f,px=a->approachX,py=a->approachY;
                if(face(x,y,px-.24f*sinf(ang),py+.24f*cosf(ang))||
                   face(x,y,px+.24f*sinf(ang),py-.24f*cosf(ang))){
                    snprintf(fn,sizeof fn,"anchor-%d-oblique.ppm",target);capture(fn);
                }
            }
#endif
        }
        for(int i=0;i<Env256WorldObjectCount();i++){
            const EnvWorldObject *o=Env256WorldObjectAt(i);
            if(!o->active||(o->kind!=ENV_OBJ_ISO_CURTAIN&&o->kind!=ENV_OBJ_ROLL_SHUTTER))continue;
            int target=o->kind==ENV_OBJ_ISO_CURTAIN?16:32;
            if(seen&(unsigned)target)continue;
            float ax,ay;
#ifdef WITH_NICHE_GEOMETRY
            EnvBarrierGeometry g;if(!Env256BarrierGeometry(o,&g))continue;ax=g.axisX;ay=g.axisY;
#else
            ax=o->dirX;ay=o->dirY;
#endif
            if(!face(o->x,o->y,o->x-ay*1.25f,o->y+ax*1.25f)&&
               !face(o->x,o->y,o->x+ay*1.25f,o->y-ax*1.25f)&&!face_near(o->x,o->y,90))continue;
            char fn[32],tag[32],why[128]={0};snprintf(fn,sizeof fn,"panel-%d-open.ppm",target);capture(fn);
            snprintf(tag,sizeof tag,"panel-%d-open",target);save_fixture(tag);
            if(!Env256InteractObject(i,posX,posY,why,sizeof why)){printf("panel close rejected %s\n",why);continue;}
            snprintf(fn,sizeof fn,"panel-%d-closed.ppm",target);capture(fn);seen|=target;
            snprintf(tag,sizeof tag,"panel-%d-closed",target);save_fixture(tag);
            printf("panel seed%d F%d id%d target%d x%.2f y%.2f axis%.0f/%.0f state%d\n",s,f,i,target,o->x,o->y,ax,ay,o->state);
        }
    }
    printf("visible cases mask=%u expected=63\n",seen);ShutdownWorkers();return seen!=63||saveErrors;
}
