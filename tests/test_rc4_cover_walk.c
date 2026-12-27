#include "rc4_room_walk_helpers.h"
#include "spatial_anchor.h"
#include "room_archetype.h"
static void pulse(void){
    keys[g_bindings[ACT_INTERACT]]=keyPressed[g_bindings[ACT_INTERACT]]=1;
    Update(.03f);
    keys[g_bindings[ACT_INTERACT]]=keyPressed[g_bindings[ACT_INTERACT]]=0;Update(.03f);
}
int main(void){
    if(!getenv("CANITY_DATA_DIR")||g_hwnd)return 2;
    rng_world_seed(31);RunRngSeed(31);resIndex=2;winW=1280;winH=720;
    PlatPresentLoadPreference();InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
    LoopQueueStart(START_NORMAL,0);StartGame();
    if(currentState!=STATE_PLAYING||LoopRunReplacementPending())return 7;
    unsigned hides=0,boxes=0,heights=0;
    for(int seed=31;seed<36;seed++)for(int f=1;f<=8;f++){
        if(hides==255&&boxes==4095&&heights==63)break;
        if(LoopRunReplacementPending())return 7;
        CanitySetRuleVersion(CANITY_RULES_256_RC1);
        Config256SetSeedOverride(1,seed);currentLevel=f;GenerateLevel();int theme=RoomThemeMaterialForFloor(f);
        for(int i=0;i<hideSpotCount;i++){
            HideSpot h=hideSpots[i];if(!h.active||h.broken)continue;int a=Env256HideArchetypeFor(theme,i);if(hides&(1u<<a))continue;
            int approach=0;
            for(int j=0;j<16&&!approach;j++){float rad=j*3.14159265f/8,x=h.x-.76f*cosf(rad),y=h.y-.76f*sinf(rad);if(Blocked(x,y)||!HasLOS(x,y,h.x,h.y))continue;
                posX=x;posY=y;dirX=cosf(rad);dirY=sinf(rad);planeX=-dirY*.66f;planeY=dirX*.66f;
                Update(.016f);if(hideSpotNear==i&&hoverKind==0)approach=1;
            }
            if(!approach)continue;
            pulse();if(hiddenIn!=i)continue;
            for(int j=0;j<50;j++)Update(.016f);
            char fn[36];snprintf(fn,sizeof fn,"hide%d-inside.ppm",a);capture(fn);pulse();if(hiddenIn!=-1||Blocked(posX,posY))return 3;
            hides|=1u<<a;printf("hide=%d tested ENTER/EXIT/clear f=%d seed=%d i=%d\n",a,f,seed,i);
        }
        for(int i=0;i<containerCount;i++){Container *c=&containers[i];if(!c->active||c->searched)continue;
            const SpatialAnchor *an=SpatialAnchorFind(ANCHOR_CONTAINER,i);if(!an)continue;int a=Env256ContainerArchetypeFor(theme,c->content,i),m=an->mountLayer;
            if((boxes&(1u<<a))&&(heights&(1u<<m)))continue;
            if(!aim(c->x,c->y,1,i))continue;
            char fn[36];snprintf(fn,sizeof fn,"box%d-layer%d.ppm",a,m);capture(fn);
            if(!SpatialAnchorCanInteract(posX,posY,an))continue;
            boxes|=1u<<a;heights|=1u<<m;printf("box=%d height=%d focused near anchor f=%d seed=%d i=%d\n",a,m,f,seed,i);
        }
     }
    printf("hide=%x box=%x layers=%x\n",hides,boxes,heights);ShutdownWorkers();return hides!=255||boxes!=4095||heights!=63;
}
