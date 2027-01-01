/* Both classic rays and volumetric CPU/GPU consume these material-space
 * silhouettes. Never generate controls at camera-relative guessed positions. */
#include "room_theme.h"
#include "world_api.h"
#include "map_rooms.h"
static inline int FixtureP5Console(FixtureEmitBox emit,void *ctx){
    float lx,ly,rx,ry;
    if(!EnvP5F8ControlPoint(F8_CTRL_POWER,&lx,&ly) ||
       !EnvP5F8ControlPoint(F8_CTRL_LOCKDOWN,&rx,&ry))return 0;
    const int selected=Env256F8UsedController(),focus=EnvP5F8Focused();
    float dx=rx-lx,dy=ry-ly;
    /* Each plinth stays within its input target. Stepped overlapping plinths
       read as one low heavy instrument even when a room is rotated. */
    for(int k=1;k<=3;k++){
        float t=(k-1)*.5f;
        FixtureBasis b={lx+dx*t,ly+dy*t,0,1};
        if(fabsf(dy)>fabsf(dx)){b.fx=1;b.fy=0;}
        FX(b,0,0,.21f,.43f,.47f,.38f,0x38413e);
        FX(b,0,0,.42f,.46f,.49f,.055f,0x807863);
        if(k==1){ /* Twin glazed ceramic insulators and a bridging blade. */
            for(int i=-1;i<=1;i+=2){
                FX(b,i*.087f,0,.545f,.067f,.067f,.20f,0xc2c2a9);
                for(int j=0;j<3;j++)FX(b,i*.087f,0,.485f+j*.05f,.106f,.103f,.025f,0xa7ada1);
            }
            FX(b,0,0,.654f,.245f,.044f,.040f,0xad8250);
        }else if(k==2){ /* Amber pilot under an open cage, not a keypad. */
            FXL(b,0,0,.53f,.118f,.12f,.14f,selected==2?0xffb15b:0xb67844);
            for(int a=-1;a<=1;a+=2)for(int j=-1;j<=1;j+=2)
                FX(b,a*.092f,j*.077f,.55f,.019f,.019f,.20f,0x787b70);
            FX(b,0,0,.652f,.21f,.19f,.025f,0x626b64);
        }else{ /* Forked stem and a broad high shutdown grip. */
            for(int i=-1;i<=1;i+=2)FX(b,i*.082f,0,.58f,.03f,.042f,.27f,0xa79975);
            FX(b,0,0,.717f,.27f,.088f,.065f,0x9a5142);
        }
        if(selected && selected!=k){
            FX(b,0,.005f,.73f,.35f,.235f,.052f,0x525854);
            FX(b,0,.006f,.759f,.072f,.14f,.022f,0xa98e63);
        }
        FXL(b,0,.215f,.455f,.115f,.033f,.019f,
            selected==k?0x87dba9:(!selected && focus==k)?0xf4d698:0x58635b);
    }
    return 1;
}
static inline void FixtureP5EnvironmentCue(FixtureEmitBox emit,void *ctx,const EnvWorldObject*o,float t){
    if(!EnvP5Generation())return;
    if(o->kind==ENV_OBJ_IRON_CHAIN && (o->state==1 || o->cooldown>0)){
        int inset;FixtureBasis b=FixtureDeviceBasis(o,&inset);
        int armed=o->state==1;float fill=armed?fminf(1.f,o->timer/2.f):fminf(1.f,o->cooldown/12.f);
        FX(b,0,.05f,1.125f,.31f,.03f,.078f,0x292f2c);
        for(int i=0;i<4;i++)if(fill>(float)i*.25f)FXL(b,(i-1.5f)*.065f,.071f,1.126f,.053f,.014f,.043f,
            armed?(sinf(t*10.f)>0?0xffc778:0xc98146):0x71888e);
    }else if(o->kind==ENV_OBJ_PUDDLE){
        float dx,dy,a;const EnvWorldObject *first=Env256WorldObjectAt(0);
        /* Geometry tests may pass synthetic objects; do not subtract pointers
           from unrelated arrays. A real wave can only belong to a live slot. */
        int idx=-1;if(first)for(int i=0,n=Env256WorldObjectCount();i<n;i++)if(Env256WorldObjectAt(i)==o){idx=i;break;}
        if(idx<0 || !EnvP5PuddleRipple(idx,&dx,&dy,&a))return;
        float len=hypotf(dx,dy);if(len>.01f){dx/=len;dy/=len;}else{dx=1;dy=0;}
        float r=.08f+.31f*(1-a),advance=.08f*(1-a);
        unsigned color=(unsigned)(0x364649+(int)(a*80)*0x010101);
        for(int i=-3;i<=3;i++){float angle=i*.39f,u=cosf(angle),v=sinf(angle);
            emit(ctx,o->x+dx*advance+r*(dx*u-dy*v),o->y+dy*advance+r*(dy*u+dx*v),
                 .024f,.053f,.044f,.009f,color,0);
        }
    }
}

/* One short trace of existing walkable floor tiles, cached per generated
   endpoint and seed. Do not cut through a wall or bridge different decks. */
#include "vertical258.h"
#include "hatch.h"
static inline void FixtureP5Relay(FixtureEmitBox emit,void *ctx,const RoomProp *p,int side,float clock){
    const EnvSpatialGate *gate=Env256SpatialGateState();
    if(!EnvP5Generation()||!gate||!gate->active||!hatchCount||Env256IsFinalContainmentFloor(currentLevel))return;
    int sx=(int)hatches[0].x,sy=(int)hatches[0].y,tx=(int)p->x,ty=(int)p->y;
    if((unsigned)sx>=MAP_WIDTH||(unsigned)tx>=MAP_WIDTH||(unsigned)sy>=MAP_HEIGHT||(unsigned)ty>=MAP_HEIGHT)return;
    int src=sy*MAP_WIDTH+sx,dst=ty*MAP_WIDTH+tx;
    typedef struct{int init,seed,start,end,n,path[20],edge,mask;float until;} Wire;
    static Wire cache[2];Wire *c=&cache[side!=0];
    int mask=roomTheme.prepared&3,missing=!(mask&1)?0:!(mask&2)?1:-1;
    if(!c->init||c->start!=src||c->end!=dst||c->seed!=g_c256.floorSeed256){
        *c=(Wire){.init=1,.seed=g_c256.floorSeed256,.start=src,.end=dst,.mask=-1};
        enum{N=MAP_WIDTH*MAP_HEIGHT};short prev[N],queue[N];
        if(dst!=src && !worldMap[sy][sx] && !worldMap[ty][tx] && VHDeck(tx,ty)==VHDeck(sx,sy)){
            memset(prev,-1,sizeof prev);int n=1;queue[0]=(short)src;prev[src]=(short)src;
            for(int i=0;i<n && prev[dst]<0;i++){
                int at=queue[i],x=at%MAP_WIDTH,y=at/MAP_WIDTH;
                const int ox[]={1,0,-1,0},oy[]={0,1,0,-1};
                for(int d=0;d<4;d++){int X=x+ox[d],Y=y+oy[d];if((unsigned)X>=MAP_WIDTH||(unsigned)Y>=MAP_HEIGHT)continue;
                    int next=Y*MAP_WIDTH+X;if(prev[next]>=0||worldMap[Y][X]||VHDeck(X,Y)!=VHDeck(tx,ty)||VerticalStair(X,Y))continue;
                    prev[next]=(short)at;queue[n++]=(short)next;
                }
            }
            if(prev[dst]>=0){int at=dst;while(at!=src && c->n<19){c->path[c->n++]=at;at=prev[at];}
                if(at==src)c->path[c->n++]=src;else c->n=0;}
        }
    }
    int nearby=Dist2(posX,posY,hatches[0].x,hatches[0].y)<10.f;
    if(nearby&&(!c->edge||c->mask!=mask)&&missing==side)c->until=clock+3.f;
    c->edge=nearby;c->mask=mask;
    int active=missing==side && clock<c->until && !gate->unlocked;
    float phase=fmodf(clock,1.f);int blink=active&&(phase<.15f||(phase>.29f&&phase<.44f));
    unsigned lamp=EnvP5GateBlockedPulse()>0?0xf07451:blink?0xffde8a:(mask&(1<<side))?0x74c6a9:0x696b59;
    emit(ctx,p->x,p->y,.825f,.103f,.085f,.088f,lamp,1);
    for(int i=1;i<c->n;i++){
        int a=c->path[i-1],b=c->path[i],x0=a%MAP_WIDTH,y0=a/MAP_WIDTH,x1=b%MAP_WIDTH,y1=b/MAP_WIDTH;
        float x=(x0+x1)*.5f+.5f,y=(y0+y1)*.5f+.5f;
        if(Dist2(posX,posY,x,y)>42.f)continue;
        int lit=active && (int)(clock*5+i)%4==0;
        emit(ctx,x,y,.024f,x1==x0?.042f:1.01f,y1==y0?.042f:1.01f,.021f,lit?0xe8b867:0x626457,lit);
    }
}
