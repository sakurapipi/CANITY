/* Focused contract: shared render geometry stays inside the generated alcove,
   uses instance mount/support height and obeys the horizontal gate axis. */
#include "../src/domain/render/fixture_visual_geometry.h"
#include <stdio.h>
#include <stdlib.h>
typedef struct {int n,deck,back,front;float maxZ,minX,maxX,minY,maxY;unsigned innerShape;} Receipt;
static void receive(void *opaque,float x,float y,float z,float w,float d,float h,unsigned c,int lit){
    Receipt *r=opaque;(void)c;(void)lit;
    ++r->n;r->maxZ=fmaxf(r->maxZ,z+h*.5f);
    r->minX=fminf(r->minX,x-w*.5f);r->maxX=fmaxf(r->maxX,x+w*.5f);
    r->minY=fminf(r->minY,y-d*.5f);r->maxY=fmaxf(r->maxY,y+d*.5f);
    if(fabsf(z-.932f)<.002f && h>.045f&&h<.06f)r->deck++;
    if(y<10.1f&&h>1.f)r->back++;
    if(y>10.8f&&h>1.f)r->front++;
    if(y>10.125f&&y<10.76f&&z>.10f){
        /* Deliberately ignore paint: a themed interior needs different
           physical primitives rather than a seven-colour copy. */
        float v[6]={x,y,z,w,d,h};
        for(int j=0;j<6;j++){r->innerShape^=(unsigned)(int)lroundf(v[j]*1000.f);r->innerShape*=16777619u;}
    }
}
static Receipt begin(void){return (Receipt){0,0,0,0,0,1e6f,-1e6f,1e6f,-1e6f,2166136261u};}
#define REQUIRE(x) do{if(!(x)){fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);return 1;}}while(0)
int main(void){
    unsigned shelf[7];
    for(int th=0;th<7;th++){
        Receipt r=begin();FixtureStockRack(receive,&r,(FixtureBasis){10.5f,10.5f,0,1},th,1.05f,2);
        REQUIRE(r.n>=8 && r.n<50 && r.maxZ<1.15f);
        REQUIRE(r.minX>=10.17f && r.maxX<=10.83f && r.minY>=10.31f && r.maxY<=10.69f);
        shelf[th]=r.innerShape;
        for(int old=0;old<th;old++)REQUIRE(shelf[old]!=shelf[th]);
    }

    SpatialAnchor a={0};a.x=10.5f;a.y=10.44f;a.yawDeg=90.f;a.recess=1;a.mountLayer=MOUNT_HIGH_SHELF;a.heightM=1.5f;
    Container c={0};c.active=1;c.x=a.x;c.y=a.y;
    int shapeOps=0;
    for(int arch=0;arch<CONT_ARCH_COUNT;arch++){
        Receipt r=begin();FixtureContainerGeometry(receive,&r,&c,&a,arch,-1,1,1,0xaaccaa);
        REQUIRE(r.n>6 && r.deck && r.back && r.front);
        REQUIRE(r.minX>=9.99f && r.maxX<=11.01f && r.minY>=9.99f&&r.maxY<=11.01f);
        REQUIRE(r.maxZ<=1.46f);shapeOps+=r.n;
        c.searched=1;r=begin();FixtureContainerGeometry(receive,&r,&c,&a,arch,-1,1,0,0);
        REQUIRE(r.n>6&&r.maxZ<=1.46f);c.searched=0;
    }
    for(int arch=0;arch<HIDE_ARCH_COUNT;arch++){
        Receipt r=begin();FixtureHideGeometry(receive,&r,a.x,a.y,&a,arch,HIDE_VIS_NORMAL,0,1);
        REQUIRE(r.n>5&&r.back&&r.front&&r.maxZ<=1.46f);
        REQUIRE(r.minX>=9.99f&&r.maxX<=11.01f&&r.minY>=9.99f&&r.maxY<=11.01f);
        r=begin();FixtureHideGeometry(receive,&r,a.x,a.y,&a,arch,HIDE_VIS_BROKEN,0,1);
        REQUIRE(r.n>5&&r.maxZ<=1.46f);shapeOps+=r.n;
    }
    /* Future dense-theme acceptance: do not weaken the original 257
       geometry contracts above. Every 258 family must fit the same cell
       and the 72-primitives Classic/Web group at both detail levels. */
    unsigned safeShape[7]={0};
    for(int theme=0;theme<7;theme++)for(int arch=0;arch<CONT_ARCH_COUNT;arch++)
        for(int open=0;open<2;open++)for(int close=0;close<2;close++){
            Receipt r=begin();c.searched=open;c.locked=!open;
            FixtureContainerGeometry(receive,&r,&c,&a,arch,theme,close,!open,0xaaccaa);
            REQUIRE(r.n>6&&r.n<=72&&r.maxZ<=1.46f);
            REQUIRE(r.minX>=9.99f&&r.maxX<=11.01f&&r.minY>=9.99f&&r.maxY<=11.01f);
            if(arch==CONT_ARCH_WALL_SAFE&&!open&&close)safeShape[theme]=r.innerShape;
        }
    for(int i=0;i<7;i++)for(int j=i+1;j<7;j++)REQUIRE(safeShape[i]!=safeShape[j]);
    const int cabinets[7]={HIDE_ARCH_STONE_ALCOVE,HIDE_ARCH_STORAGE_LOCKER,HIDE_ARCH_MURAL_NICHE,
        HIDE_ARCH_MED_ISO,HIDE_ARCH_POWER_BAY,HIDE_ARCH_MINE_CABINET,HIDE_ARCH_FLESH_CAVITY};
    for(int i=0;i<7;i++)for(int state=0;state<2;state++)for(int close=0;close<2;close++){
        Receipt r=begin();
        FixtureHideGeometry(receive,&r,a.x,a.y,&a,cabinets[i],
            state?HIDE_VIS_BROKEN:HIDE_VIS_NORMAL,1,close);
        REQUIRE(r.n>8&&r.n<=72&&r.maxZ<=1.46f);
        REQUIRE(r.minX>=9.99f&&r.maxX<=11.01f&&r.minY>=9.99f&&r.maxY<=11.01f);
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
