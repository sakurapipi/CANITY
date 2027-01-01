/* Image strips from real generated facilities. The camera is deliberately
 * positioned on a legal line of sight; this is visual QA, not a human run. */
#include "rc4_room_walk_helpers.h"
#include "volume.h"
#include "vertical258.h"
static const int types[]={ENV_OBJ_MINE_CART,ENV_OBJ_MOVABLE_SHELF,ENV_OBJ_LEAK_PIPE,ENV_OBJ_HANGING_CARGO,ENV_OBJ_BROADCAST,ENV_OBJ_DISTRIBUTION_BOX,ENV_OBJ_EMERGENCY_LOCKER,ENV_OBJ_DECAYED_PLANK};
static const char *names[]={"cart","shelf","leak","cargo","broadcast","distribution","locker","plank"};
static int findView(const EnvWorldObject*o){
    const float ranges[]={1.5f,1.15f,2.05f,.85f,.68f,2.5f,.56f};
    const int faced=o->kind==ENV_OBJ_EMERGENCY_LOCKER||o->kind==ENV_OBJ_DISTRIBUTION_BOX||o->kind==ENV_OBJ_BROADCAST;
    for(int ri=0;ri<7;ri++)for(int k=0;k<16;k++){
        float a=(float)(k*3.14159265/8),dx=cosf(a),dy=sinf(a);
        if((faced||(ri<2&&o->kind==ENV_OBJ_LEAK_PIPE))&&o->dirX*dx+o->dirY*dy<.75f)continue;
        float x=o->x+dx*ranges[ri],y=o->y+dy*ranges[ri];
        if(Blocked(x,y)||VHDeck((int)x,(int)y)!=VHDeck((int)o->x,(int)o->y))continue;
        if(!HasLOS(x,y,o->x,o->y)){
            /* The intact plank intentionally blocks rays to its OWN centre.
               Test visibility up to the nearest physical face, not through it. */
            if(o->kind!=ENV_OBJ_DECAYED_PLANK)continue;
            float side=fabsf(dx*o->dirX+dy*o->dirY),face=fabsf(dx*o->dirY-dy*o->dirX);
            float reach=fminf(.49f/fmaxf(.001f,side),.060f/fmaxf(.001f,face))+.021f;
            if(!HasLOS(x,y,o->x+dx*reach,o->y+dy*reach))continue;
        }
        posX=x;posY=y;dirX=-dx;dirY=-dy;ApplyFov();InteractionRefreshTargets();return 1;
    }
    return 0;
}
int main(int argc,char **argv){
    (void)aim;if(argc!=2||!getenv("CANITY_DATA_DIR")||g_hwnd)return 2;
    int gpu=atoi(argv[1]),found[8]={0},n=0,details[4]={0},detailCount=0;
    winW=1280;winH=720;resIndex=RES_AUTO;for(int i=0;i<RES_COUNT;i++)if(resolutions[i][0]==winW&&resolutions[i][1]==winH)resIndex=i;
    renderScaleIndex=0;g_lang=LANG_ZH;rng_world_seed(31);RunRngSeed(31);PlatPresentLoadPreference();
    InitPixels();SpritesInit();BuildShadeTables();InitWorkers();LoopQueueStart(START_NORMAL,0);StartGame();
    if(currentState!=STATE_PLAYING||LoopRunReplacementPending())return 3;
    for(int t=0;t<80;t++){Render3D();if(!gpu||UiFieldCombine())break;Sleep(8);}
    if(UiFieldCombine()!=gpu||!VolumeActive())return 4;
    CanitySetRuleVersion(CANITY_RULES_256_RC1);g_c256.mapGenVersion=CANITY_MAPGEN_256_DENSE;
    for(int s=1;s<=350&&(n<8||detailCount<4);s++){
        currentLevel=1+(s-1)%7;Config256SetSeedOverride(1,s);GenerateLevel();
        int count=Env256WorldObjectCount();
        for(int j=0;j<count;j++){
            const EnvWorldObject*o=Env256WorldObjectAt(j);if(!o||!o->active||!o->p1.stableId)continue;
            int extra=o->kind==ENV_OBJ_MINE_CART&&o->cart.mode&&o->cart.variant==1&&o->cart.cargoSlot>=0?3:
                      o->kind==ENV_OBJ_EMERGENCY_LOCKER&&(unsigned)o->p1.variant<3u?o->p1.variant:-1;
            if(extra>=0&&!details[extra]&&findView(o)){
                char fn[80];if(extra==3)snprintf(fn,sizeof fn,"extra-freight-with-real-slot.ppm");
                else snprintf(fn,sizeof fn,"extra-locker-symbol-%d.ppm",extra);
                capture(fn);details[extra]=1;detailCount++;
                printf("DETAIL %s seed=%d floor=%d id=%u slot=%d\n",fn,s,currentLevel,o->p1.stableId,o->cart.cargoSlot);
            }
            for(int k=0;k<8;k++)if(!found[k]&&(int)o->kind==types[k]&&findView(o)){
                char fn[96];snprintf(fn,sizeof fn,"%02d-%s.ppm",k,names[k]);capture(fn);
                printf("%s,seed=%d,floor=%d,id=%u,state=%d,at=%.2f:%.2f,view=%.2f:%.2f\n",
                    names[k],s,currentLevel,o->p1.stableId,o->state,o->x,o->y,posX,posY);found[k]=1;n++;
                break;
            }
        }
    }
    printf("FRESH fixtures photographed %d/8, actual renderer %s\n",n,gpu?"D3D11":"CPU");
    printf("NATURAL optional detail sightings: %d/4 within declared seed window 1..350\n",detailCount);
    ShutdownWorkers();return n!=8;
}
