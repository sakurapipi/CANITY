/* Focused contract: shared render geometry stays inside the generated alcove,
   uses instance mount/support height and obeys the horizontal gate axis. */
#include "../src/domain/render/fixture_visual_geometry.h"
#include <stdio.h>
#include <stdlib.h>
typedef struct {int n,deck,back,front;float maxZ,minX,maxX,minY,maxY;} Receipt;
static void receive(void *opaque,float x,float y,float z,float w,float d,float h,unsigned c,int lit){
    Receipt *r=opaque;(void)c;(void)lit;
    ++r->n;r->maxZ=fmaxf(r->maxZ,z+h*.5f);
    r->minX=fminf(r->minX,x-w*.5f);r->maxX=fmaxf(r->maxX,x+w*.5f);
    r->minY=fminf(r->minY,y-d*.5f);r->maxY=fmaxf(r->maxY,y+d*.5f);
    if(fabsf(z-.932f)<.002f && h>.045f&&h<.06f)r->deck++;
    if(y<10.1f&&h>1.f)r->back++;
    if(y>10.8f&&h>1.f)r->front++;
}
static Receipt begin(void){return (Receipt){0,0,0,0,0,1e6f,-1e6f,1e6f,-1e6f};}
#define REQUIRE(x) do{if(!(x)){fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);return 1;}}while(0)
int main(void){
    SpatialAnchor a={0};a.x=10.5f;a.y=10.44f;a.yawDeg=90.f;a.recess=1;a.mountLayer=MOUNT_HIGH_SHELF;a.heightM=1.5f;
    Container c={0};c.active=1;c.x=a.x;c.y=a.y;
    int shapeOps=0;
    for(int arch=0;arch<CONT_ARCH_COUNT;arch++){
        Receipt r=begin();FixtureContainerGeometry(receive,&r,&c,&a,arch,1,0xaaccaa);
        REQUIRE(r.n>6 && r.deck && r.back && r.front);
        REQUIRE(r.minX>=9.99f && r.maxX<=11.01f && r.minY>=9.99f&&r.maxY<=11.01f);
        REQUIRE(r.maxZ<=1.46f);shapeOps+=r.n;
        c.searched=1;r=begin();FixtureContainerGeometry(receive,&r,&c,&a,arch,0,0);
        REQUIRE(r.n>6&&r.maxZ<=1.46f);c.searched=0;
    }
    for(int arch=0;arch<HIDE_ARCH_COUNT;arch++){
        Receipt r=begin();FixtureHideGeometry(receive,&r,a.x,a.y,&a,arch,HIDE_VIS_NORMAL);
        REQUIRE(r.n>5&&r.back&&r.front&&r.maxZ<=1.46f);
        REQUIRE(r.minX>=9.99f&&r.maxX<=11.01f&&r.minY>=9.99f&&r.maxY<=11.01f);
        r=begin();FixtureHideGeometry(receive,&r,a.x,a.y,&a,arch,HIDE_VIS_BROKEN);
        REQUIRE(r.n>5&&r.maxZ<=1.46f);shapeOps+=r.n;
    }
    for(int i=0;i<2;i++)for(int axis=0;axis<2;axis++)for(int state=0;state<2;state++){
        EnvWorldObject o={0};o.x=10.5f;o.y=10.5f;o.active=1;o.kind=i?ENV_OBJ_ISO_CURTAIN:ENV_OBJ_ROLL_SHUTTER;
        o.dirX=!axis;o.dirY=axis;o.state=state;o.timer=8;
        Receipt r=begin();FixtureBarrierGeometry(receive,&r,&o);
        float along=axis?r.maxY-r.minY:r.maxX-r.minX;
        float across=axis?r.maxX-r.minX:r.maxY-r.minY;
        REQUIRE(r.n>4&&along>.90f&&across<.18f&&r.maxZ>.90f&&r.maxZ<1.12f);
    }
    printf("Fixture render geometry PASS: 12 container/8 shelter types, closed/open states, 8 directional barrier combinations, %d shared shape ops.\n",shapeOps);
    return 0;
}
