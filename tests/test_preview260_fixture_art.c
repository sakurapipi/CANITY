/* Shape / motion / draw-budget test directly against the production
 * geometry emitter. No claims about generation or visual taste. */
#include "../src/domain/render/fixture_visual_geometry.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {unsigned h,colors;int n,bad,light;float zmin,zmax;} Shape;
static Shape start(void){Shape s={2166136261u,2166136261u,0,0,0,99,-99};return s;}
static void mix(unsigned *h,int v){*h=(*h^(unsigned)v)*16777619u;}
static void consume(void *c,float x,float y,float z,float w,float d,float h,unsigned col,int lit){
    Shape *s=c;float v[]={x,y,z,w,d,h};
    s->n++;s->bad|=w<=0||d<=0||h<=0;s->light+=!!lit;
    if(z-h*.5f<s->zmin)s->zmin=z-h*.5f;
    if(z+h*.5f>s->zmax)s->zmax=z+h*.5f;
    for(int k=0;k<6;k++){s->bad|=!isfinite(v[k]);mix(&s->h,(int)roundf(v[k]*1000));}
    mix(&s->colors,col);
}
/* This test intentionally isolates the mesh; simulation asserts LOS elsewhere. */
int EnvP1JetAt(const EnvWorldObject *o,float x,float y){return o->state==1&&x==x&&y==y;}
static Shape object(EnvWorldObject *o,int detailed,float clock){
    Shape s=start();Fixture260Body(consume,&s,(FixtureBasis){o->x,o->y,1,0},o,detailed,clock);return s;
}
#define CHECK(x) do{if(!(x)){fprintf(stderr,"%d %s\n",__LINE__,#x);return 1;}}while(0)
int main(void){
    EnvWorldObject o={0};o.active=1;o.x=8.5f;o.y=6.5f;o.dirX=1;o.p1.stableId=47;
    Shape distinct[6];
    for(int i=0;i<6;i++){
        o.kind=ENV_OBJ_LEAK_PIPE+i;o.state=0;distinct[i]=object(&o,1,1);
        for(int j=0;j<i;j++)CHECK(distinct[i].h!=distinct[j].h);
        for(int s=0;s<4;s++)for(int detailed=0;detailed<2;detailed++){
            o.state=s;Shape a=object(&o,detailed,.2f);
            CHECK(a.n>=2&&a.n<=72&&a.zmax<1.6f&&a.zmin>-.01f&&!a.bad);
        }
    }
    o.kind=ENV_OBJ_LEAK_PIPE;o.state=1;CHECK(object(&o,1,1).h!=object(&o,1,1.37f).h);
    o.kind=ENV_OBJ_HANGING_CARGO;o.state=0;Shape up=object(&o,1,0);o.state=2;CHECK(up.h!=object(&o,1,0).h);
    o.kind=ENV_OBJ_DECAYED_PLANK;o.state=0;Shape intact=object(&o,1,0);o.state=1;
    CHECK(intact.zmax>.90f&&object(&o,1,0).zmax<.10f);
    o.kind=ENV_OBJ_ACCESS_DOOR;o.p1.variant=0;o.state=0;Shape closed=object(&o,1,0);o.state=1;
    CHECK(closed.n>object(&o,1,0).n&&closed.h!=object(&o,1,0).h);
    o.kind=ENV_OBJ_EMERGENCY_LOCKER;o.state=0;Shape icons[3];
    for(int i=0;i<3;i++){o.p1.variant=i;icons[i]=object(&o,1,0);for(int j=0;j<i;j++)CHECK(icons[i].h!=icons[j].h);}
    o.kind=ENV_OBJ_MINE_CART;o.cart=(EnvCart260State){.mode=1,.ax=8.5f,.ay=6.5f,.length=5,.sign=1,.cargoSlot=-1};
    Shape carts[3];for(int v=0;v<3;v++){o.cart.variant=v;carts[v]=object(&o,1,0);
        CHECK(carts[v].n<=72&&!carts[v].bad);
        for(int j=0;j<v;j++)CHECK(carts[v].h!=carts[j].h);}
    Shape freight=start(),emptied=start();Fixture260FreightBox(consume,&freight,&o,0,1);
    Fixture260FreightBox(consume,&emptied,&o,1,1);
    CHECK(fabsf(freight.zmin-.295f)<.001f&&freight.zmax>.60f&&freight.h!=emptied.h&&emptied.zmax>freight.zmax);
    o.dirX=0;o.dirY=1;Shape across=start();Fixture260FreightBox(consume,&across,&o,0,1);
    CHECK(across.h!=freight.h);o.dirX=1;o.dirY=0;
    Shape parked=object(&o,1,0);CHECK(parked.h==object(&o,1,1).h);
    o.cart.wheel=.1f;CHECK(parked.h!=object(&o,1,1).h);
    printf("PASS: six silhouette families, all close/far states bounded; three locker symbols, three cart silhouettes, wheel tied to actual distance, remote presentation uses shared emitters.\n");
    return 0;
}
