#include "loop_api.h"
#include "shop.h"
#include "calibration.h"
#include "control_effect.h"
#include "airlock.h"
#include "environment_effects_p1.h"
static int Cart260Actor(int id,float *x,float *y){
    if(id<5){
        Monster *m=id<3?&monHunters[id]:&lightBeasts[id-3];
        *x=m->x;*y=m->y;return m->active;
    }
    switch(id){
    case 5:*x=SpiderX();*y=SpiderY();return SpiderActive();
    case 6:*x=ScavengerX();*y=ScavengerY();return ScavengerActive();
    case 7:*x=CollectorX();*y=CollectorY();return CollectorActive();
    default:*x=WardenX();*y=WardenY();return WardenActive();
    }
}
int EnvCart260Frozen(int id){return id>=0&&id<9&&s_e.cartStun[id]>0;}
static int Cart260Overlap(const EnvWorldObject *o,float x,float y,float bx,float by,float r){
    float a=(bx-x)*o->dirX+(by-y)*o->dirY,b=(bx-x)*o->dirY-(by-y)*o->dirX;
    return fabsf(a)<CART260_HALF_LENGTH+r&&fabsf(b)<CART260_HALF_WIDTH+r;
}
static const float cart260Stun[9]={3,3,3,2.5f,2.5f,3.5f,2.5f,1.8f,.8f};
static const float cart260Push[9]={2.5f,2.5f,2.5f,2,2,2,2,1.2f,.5f};
static int Cart260Hit(EnvWorldObject *o,int id,float ax,float ay,float nx,float ny){
    float tx=ax,ty=ay;
    if(o->cart.hitMask&(1u<<id))return 0;
    if(!HasLOS(o->x,o->y,ax,ay)||!VerticalContact(o->x,o->y,ax,ay)||
        VHDeck((int)o->x,(int)o->y)!=VHDeck((int)ax,(int)ay))return 0;
    const int sign=o->cart.sign;
    for(float step=.05f,prev=0;prev<cart260Push[id]-.0001f;step+=.05f){
        float d=fminf(step,cart260Push[id]),x=ax+sign*d*o->dirX,y=ay+sign*d*o->dirY;
        if(Blocked(x,y)||!HasLOS(tx,ty,x,y)||VHDeck((int)x,(int)y)!=VHDeck((int)ax,(int)ay)||
           Dist2(x,y,posX,posY)<.23f)break;
        int occupied=0;for(int other=0;other<9;other++)if(other!=id){
            float ox,oy;if(Cart260Actor(other,&ox,&oy)&&Dist2(ox,oy,x,y)<.17f){occupied=1;break;}
        }
        if(occupied)break;
        tx=x;ty=y;prev=d;
    }
    o->cart.hitMask|=1u<<id;
    const int evoSlot[9]={0,1,2,3,4,EVO_SPIDER,EVO_SCAV,EVO_COLLECTOR,EVO_WARDEN};
    float duration=cart260Stun[id];
    if(Pred256GetAction(evoSlot[id])==PRED_ACT_STAGGER)
        duration=fmaxf(duration,Pred256ActionRemaining(evoSlot[id]));
    if(id<5){
        Monster *m=id<3?&monHunters[id]:&lightBeasts[id-3];m->x=tx;m->y=ty;
        m->pathLen=0;m->repath=0;m->stun=fmaxf(m->stun,duration);
        if(id>=3){
            evolution.actors[id].phase=0;evolution.actors[id].timer=0;evolution.actors[id].aux=0;
            EvolutionRelease(id);Pred256CancelLightDim();Pred256ReleaseSpecial(id);
        }
        Pred256SetAction(id,PRED_ACT_STAGGER,m->stun);
    }else{
        s_e.cartStun[id]=fmaxf(s_e.cartStun[id],duration);
        if(id==5)SpiderCart260(tx,ty,duration);
        else if(id==6)ScavengerCart260(tx,ty,duration);
        else if(id==7)CollectorCart260(tx,ty,duration);
        else WardenCart260(tx,ty,duration);
    }
    pickupMsg=Tr("CART STAGGERED ITS TARGET","矿车撞晕目标");pickupMsgTimer=1.35f;
    AudioPlayWorld(SFX_METAL_SCRAPE,ax,ay,.42f,8,2);
    return !Cart260Overlap(o,nx,ny,tx,ty,.23f);
}
static void Cart260Stop(EnvWorldObject *o){
    if(o->cart.mode!=CART260_ROLLING)return;
    p4CartStop();
    o->cart.mode=CART260_PARKED;o->cart.remaining=0;o->cart.prep=0;o->cart.shove=0;
    o->cooldown=1.5f;o->state=0;
    /* One acoustic event at the actual stop. Wheels/start are audible foley only. */
    EnvP1FixtureSound(SK_PIPE,o->x,o->y,16.f,-1);
    AudioPlayWorld(SFX_METAL_SCRAPE,o->x,o->y,.72f,16.f,3);
    if(o->cart.cargoSlot>=0)SpatialAnchorRebuildForFloor(roomSeedUsed,currentLevel);
}
static void Cart260Glue(EnvWorldObject *o){
    if(o->cart.glued)return;
    for(int i=0;i<MAX_GLUE;++i){
        const GlueZone *g=&glues[i];if(!g->active||g->life<=0)continue;
        for(int a=-1;a<=1;a+=2)for(int b=-1;b<=1;b+=2){
            float x=o->x+a*.32f*o->dirX+b*.27f*o->dirY,y=o->y+a*.32f*o->dirY-b*.27f*o->dirX;
            if(VHDeck((int)x,(int)y)==VHDeck((int)g->x,(int)g->y)&&
               Dist2(x,y,g->x,g->y)<=GLUE_RADIUS*GLUE_RADIUS&&HasLOS(x,y,g->x,g->y)){
                o->cart.glued=1;o->cart.remaining*=.5f;return;
            }
        }
    }
}
static void Cart260CargoMove(EnvWorldObject *o){
    int i=o->cart.cargoSlot;if(i<0||i>=containerCount||!containers[i].active)return;
    float x=containers[i].x,y=containers[i].y;
    if(!Cart260CargoSocket(&o->cart,o->x,o->y,&containers[i].x,&containers[i].y,NULL))return;
    CombatDustRelocate(x,y,containers[i].x,containers[i].y);
    for(int e=0;e<ECHO_MARK_MAX;e++)if(echoMarkActive[e]&&echoMarkKind[e]!=0&&Dist2(x,y,echoMarkX[e],echoMarkY[e])<.01f){
        echoMarkX[e]=o->x;echoMarkY[e]=o->y;
    }
}
static int Cart260PlayerBusy(void){
    return currentState!=STATE_PLAYING||air.phase!=AIR_OUT||ControlActive()||isCharging||
           Tact256EnvActive()||hiddenIn>=0||lockActive||calibActive||shopOverlayOpen;
}
static void Cart260Begin(EnvWorldObject *o,int sign,float runway){
    EnvCart260State *c=&o->cart;c->mode=CART260_ROLLING;c->sign=sign;c->remaining=runway;
    c->prep=0;c->shove=0;c->hitMask=0;c->glued=0;if(++c->trip==0)c->trip=1;
    o->state=1;AudioPlayWorld(SFX_CRANK,o->x,o->y,.36f,5.f,1);
}
static void Cart260Tick(EnvWorldObject *o,float dt){
    EnvCart260State *c=&o->cart;
    if(c->mode==CART260_PARKED){
        /* Normally routes bypass the rail. An actor physically pressing into a
           parked end for three seconds can set it rolling away, never teleport. */
        if(o->cooldown>0)return;
        int sign=0;
        for(int id=0;id<9;id++){
            float x,y;if(!Cart260Actor(id,&x,&y)||EnvCart260Frozen(id)|| !Cart260Overlap(o,o->x,o->y,x,y,.37f))continue;
            float u=(o->x-x)*o->dirX+(o->y-y)*o->dirY;
            if(fabsf(u)>.33f&&HasLOS(x,y,o->x,o->y)){sign=u>0?1:-1;break;}
        }
        if(!sign){c->shove=0;return;}
        c->shove=fminf(3.f,c->shove+dt);if(c->shove<3)return;
        float runway=Cart260Runway(o,sign);
        if(runway<.9999f){sign=-sign;runway=Cart260Runway(o,sign);}
        c->shove=0;
        if(runway>=.9999f)Cart260Begin(o,sign,runway);
        return;
    }
    if(c->mode==CART260_PREPARING){
        if(Cart260PlayerBusy()||Cart260Facing(o,posX,posY)!=c->sign||stamina<8){
            c->mode=CART260_PARKED;c->prep=0;return;
        }
        float used=fminf(c->prep,dt);c->prep-=used;dt-=used;
        if(c->prep>.00001f)return;
        float runway=Cart260Runway(o,c->sign);if(runway<.9999f){c->mode=CART260_PARKED;c->prep=0;return;}
        PlayerSpendStamina(8);Cart260Begin(o,c->sign,runway);p4CartStart(o);
    }
    if(c->mode!=CART260_ROLLING)return;
    float budget=fminf(dt*4.5f,5.f);
    while(budget>.00001f && c->remaining>.00001f){
        Cart260Glue(o);
        float step=fminf(.045f,fminf(budget,c->remaining));
        float x=o->x+c->sign*step*o->dirX,y=o->y+c->sign*step*o->dirY;
        if(!Cart260Static(o,x,y)||Cart260Overlap(o,x,y,posX,posY,PLAYER_RADIUS)){Cart260Stop(o);return;}
        for(int id=0;id<9;id++){
            float ax,ay;if(!Cart260Actor(id,&ax,&ay)||!Cart260Overlap(o,x,y,ax,ay,.23f))continue;
            if(!Cart260Hit(o,id,ax,ay,x,y)){Cart260Stop(o);return;}
        }
        o->x=x;o->y=y;p4CartMove(o);
        int old=(int)floorf(c->wheel*2.5f);c->wheel=Cart260Along(o,x,y);
        if(old!=(int)floorf(c->wheel*2.5f))AudioPlayWorld(SFX_CRANK,x,y,.15f,4,0);
        Cart260CargoMove(o);c->remaining=fmaxf(0,c->remaining-step);budget-=step;
    }
    if(c->remaining<=.0001f)Cart260Stop(o);
}
