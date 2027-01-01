/* QA-only: start normally, select actual generated fixtures and store temporary
 * approach points through the production save path for real Web Continue. */
#include "rc4_room_walk_helpers.h"
#include "cart260.h"
#include "env_shelf260.h"
static int writePose(const char *tag){
    char src[1024],dst[80];sprintf(dst,"%s.sav",tag);
    snprintf(src,sizeof src,"%s/canity-p20-0.sav",getenv("CANITY_DATA_DIR"));SaveGame();
    return CopyFileA(src,dst,FALSE)!=0;
}
static int pose(const EnvWorldObject *o,int i,const char *tag){
    float dx,dy,xx,yy;const char *why=0;char msg[200];
    for(int d=0;d<6;d++)for(int a=0;a<16;a++){
        float dist=1.35f-.13f*d;dx=cosf(a*.3926991f);dy=sinf(a*.3926991f);
        float x=o->x+dx*dist,y=o->y+dy*dist;
        if(Blocked(x,y)||!HasLOS(x,y,o->x,o->y)||g_c256.mapGenVersion!=CANITY_MAPGEN_256_DENSE)continue;
        posX=x;posY=y;dirX=-dx;dirY=-dy;ApplyFov();InteractionRefreshTargets();
        if(Env256FindNearestObject(posX,posY,1.8f)!=i||hoverKind||hideSpotNear>=0)continue;
        if(o->kind==ENV_OBJ_MINE_CART&&!EnvCart260Prompt(i,x,y,msg,sizeof msg))continue;
        if(o->kind==ENV_OBJ_MOVABLE_SHELF&&!EnvP1ShelfPreview(i,x,y,&xx,&yy,&why))continue;
        if(writePose(tag))return 1;
    }return 0;
}
int main(void){
    if(!getenv("CANITY_DATA_DIR")||g_hwnd)return 3;
    (void)capture;(void)aim;rng_world_seed(31);RunRngSeed(31);LoopQueueStart(START_NORMAL,0);StartGame();
    if(currentState!=STATE_PLAYING)return 4;
    CanitySetRuleVersion(CANITY_RULES_256_RC1);g_c256.mapGenVersion=CANITY_MAPGEN_256_DENSE;
    const int ids[]={ENV_OBJ_MINE_CART,ENV_OBJ_MOVABLE_SHELF,ENV_OBJ_VENT_FAN};const char* tags[]={"cart","shelf","fan"};int found[3]={0};
    for(int s=1;s<=200;s++){currentLevel=1+(s-1)%7;Config256SetSeedOverride(1,s);GenerateLevel();
        for(int i=0;i<Env256WorldObjectCount();i++){const EnvWorldObject *o=Env256WorldObjectAt(i);if(!o||!o->active)continue;
            for(int k=0;k<3;k++)if(!found[k]&&(int)o->kind==ids[k]&&pose(o,i,tags[k])){found[k]=1;printf("%s seed %d F%d id %u\n",tags[k],s,currentLevel,o->p1.stableId);}
        }if(found[0]&&found[1]&&found[2])return 0;
    }return 1;
}
