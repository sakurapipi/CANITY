#ifndef CANITY_FIXTURE_VISUAL_GEOMETRY_H
#define CANITY_FIXTURE_VISUAL_GEOMETRY_H
/* Render-only shared descriptions. Both volumetric and classic paths consume
   the actual generated niche/anchor and fixture axis, never invent topology. */
#include "spatial_anchor.h"
#include "barrier_geometry.h"
#include "environment_256.h"

typedef void (*FixtureEmitBox)(void *ctx,float x,float y,float z,
                               float w,float d,float h,unsigned color,int lit);
typedef struct { float x,y,fx,fy; } FixtureBasis;
static inline FixtureBasis FixtureAnchorBasis(float x,float y,const SpatialAnchor *a){
    int q=a?(int)roundf(a->yawDeg/90.f):1;q=(q%4+4)%4;
    static const float dx[4]={1,0,-1,0},dy[4]={0,1,0,-1};
    return (FixtureBasis){x,y,dx[q],dy[q]};
}
static inline FixtureBasis FixtureCellBasis(FixtureBasis b){
    b.x=floorf(b.x)+.5f;b.y=floorf(b.y)+.5f;return b;
}
static inline void FixtureLocal(FixtureEmitBox emit,void *ctx,FixtureBasis b,
                                float side,float fwd,float z,float w,float depth,float h,unsigned c,int lit){
    emit(ctx,b.x-b.fy*side+b.fx*fwd,b.y+b.fx*side+b.fy*fwd,z,
         b.fx?depth:w,b.fx?w:depth,h,c,lit);
}
#define FX(b,s,f,z,w,d,h,c) FixtureLocal(emit,ctx,(b),(s),(f),(z),(w),(d),(h),(c),0)
#define FXL(b,s,f,z,w,d,h,c) FixtureLocal(emit,ctx,(b),(s),(f),(z),(w),(d),(h),(c),1)

/* The world has a 1.46-unit ceiling; physical anchor heights are metres. The
   same conversion is used for elevated crates and their actual support deck. */
static inline float FixtureMountBase(const SpatialAnchor *a){
    if(!a || a->mountLayer==MOUNT_FLOOR)return 0;
    return fminf(1.04f,fmaxf(.05f,.64f*a->heightM));
}

static inline void FixtureNiche(FixtureEmitBox emit,void *ctx,FixtureBasis cell,
                                unsigned casing,unsigned inside,int full){
    /* Blind cell already exists in worldMap. Its walls still supply actual
       depth. Doorface is behind the corridor edge, including at oblique angles. */
    for(int s=-1;s<=1;s+=2){
        FX(cell,s*.452f,.435f,.64f,.088f,.10f,1.28f,casing);
        FX(cell,s*.402f,.29f,.61f,.036f,.26f,1.18f,inside);
    }
    FX(cell,0,.435f,1.29f,.98f,.10f,.112f,casing);
    FX(cell,0,-.464f,.65f,.89f,.037f,1.30f,inside);
    FX(cell,0,.03f,.035f,.89f,.88f,.042f,casing);
    if(full)FX(cell,0,.27f,1.17f,.84f,.35f,.045f,inside);
}

typedef struct {float w,d,h;unsigned shell,trim;} FixtureContainerStyle;
static inline FixtureContainerStyle FixtureContainerStyleFor(int a){
    static const FixtureContainerStyle styles[CONT_ARCH_COUNT]={
        {.48f,.36f,.28f,0x705842,0xb19971}, /* wood crate */
        {.40f,.26f,.23f,0x485158,0x717c7e}, /* toolbox */
        {.56f,.38f,.31f,0x414849,0x6e705b}, /* industrial */
        {.42f,.25f,.28f,0x64736a,0x8e9a89}, /* med kit */
        {.49f,.34f,.20f,0x62564e,0xa99980}, /* drawer */
        {.50f,.30f,.32f,0x3e484c,0x71817e}, /* wall safe */
        {.41f,.29f,.38f,0x465451,0x857d56}, /* power */
        {.30f,.24f,.39f,0x655841,0x969175}, /* backpack */
        {.51f,.34f,.30f,0x5a5c54,0x939d93}, /* parts */
        {.54f,.40f,.30f,0x77716a,0xa79b86}, /* stone */
        {.54f,.26f,.27f,0x654943,0xa48367}, /* suitcase */
        {.35f,.31f,.41f,0x71393d,0x8b655c}, /* pod */
    };
    return styles[(unsigned)a<CONT_ARCH_COUNT?a:0];
}

static inline void FixtureContainerGeometry(FixtureEmitBox emit,void *ctx,
        const Container *c,const SpatialAnchor *a,int arch,int lit,unsigned accent){
    FixtureBasis b=FixtureAnchorBasis(c->x,c->y,a);
    FixtureContainerStyle t=FixtureContainerStyleFor(arch);
    float z=FixtureMountBase(a),w=t.w,d=t.d,h=fminf(t.h,1.39f-z);
    if(a&&a->recess)FixtureNiche(emit,ctx,FixtureCellBasis(b),0x6e665a,0x373b3a,0);
    /* Raised containers have a real board and structural support rather than
       a crate floating in midair. Supports occupy the same narrow footprint. */
    if(z>.06f){
        unsigned rack=0x47504d;
        FX(b,0,0,z-.028f,w+.13f,d+.13f,.055f,rack);
        if(a&&a->recess){
            for(int s=-1;s<=1;s+=2){
                FX(b,s*(w*.38f),-.19f,z-.11f,.043f,.41f,.12f,rack);
                FX(b,s*(w*.38f),-.387f,z*.5f,.053f,.045f,z,rack);
            }
        }else{
            int furniture=a&&(a->mountLayer==MOUNT_BENCH||a->supportKind==SUPPORT_FURNITURE);
            for(int s=-1;s<=1;s+=2)for(int f=-1;f<=1;f+=2)
                FX(b,s*(w*.46f),f*d*.42f,z*.5f,.046f,.044f,z,rack);
            if(z>.55f){
                FX(b,0,0,z*.36f,w+.08f,d+.08f,.038f,rack);
                if(!furniture||a->mountLayer>=MOUNT_MID_SHELF)
                    FX(b,0,0,z*.69f,w+.08f,d+.08f,.038f,rack);
            }
            if(furniture&&a->mountLayer==MOUNT_BENCH)FX(b,0,-d*.37f,z-.11f,w*.91f,.042f,.12f,rack);
        }
    }
    /* Same case type, dimensions and mounting for an untransformed mimic. */
    int open=c->searched,locked=c->locked&&!open;
    FX(b,0,0,z+.018f,w,d,.036f,t.trim);
    FX(b,0,-d*.45f,z+h*.46f,w,d*.10f,h*.85f,t.shell);
    for(int s=-1;s<=1;s+=2)
        FX(b,s*w*.46f,0,z+h*.46f,w*.08f,d,h*.85f,t.shell);
    if(!open || !(arch==CONT_ARCH_DESK_DRAWER||arch==CONT_ARCH_WALL_SAFE||arch==CONT_ARCH_PARTS_CABINET))
        FX(b,0,d*.45f,z+h*.46f,w,d*.10f,h*.85f,t.shell);
    FX(b,0,0,z+.05f,w*.80f,d*.78f,.020f,0x242625);
    if(open){
        if(arch==CONT_ARCH_DESK_DRAWER||arch==CONT_ARCH_WALL_SAFE||arch==CONT_ARCH_PARTS_CABINET){
            /* Open door/drawer reveals a dark, empty front-facing compartment. */
            FX(b,w*.41f,d*.42f,z+h*.52f,w*.10f,d*.58f,h*.90f,t.trim);
        }else{
            float lift=fminf(h*.62f,1.40f-z-h);
            FX(b,0,-d*.47f,z+h+.5f*lift,w,.045f,lift,t.shell);
        }
    }else{
        FX(b,0,0,z+h-.020f,w+.018f,d+.020f,.046f,t.trim);
        FX(b,0,d*.50f,z+h*.62f,w*.32f,.028f,.048f,0x303031);
        if(lit)FXL(b,0,d*.53f,z+h*.61f,.030f,.022f,.028f,locked?0xe5a05d:accent);
        if(locked)FX(b,0,d*.54f,z+h*.36f,.044f,.040f,.055f,0x8e795a);
    }
    /* End faces retain visible fittings when the placement forces the player
       to approach the shelf from its accessible side. */
    if(!open)for(int side=-1;side<=1;side+=2){
        FX(b,side*w*.513f,0,z+h*.57f,.016f,d*.46f,.035f,0x333b39);
        FX(b,side*w*.514f,0,z+h*.57f,.018f,d*.32f,.013f,t.trim);
        for(int j=-1;j<=1;j+=2)FX(b,side*w*.513f,j*d*.36f,z+h*.22f,.017f,.024f,.030f,t.trim);
    }
    /* Archetype details are silhouette/shape cues, not only palette swaps. */
    switch(arch){
    case CONT_ARCH_WOOD_CRATE:
    case CONT_ARCH_STONE_COFFER:
        for(int j=-1;j<=1;j+=2)FX(b,w*.34f*j,d*.51f,z+h*.48f,.037f,.014f,h*.88f,t.trim);
        break;
    case CONT_ARCH_MED_KIT:
        FX(b,0,d*.51f,z+h*.42f,w*.36f,.018f,.037f,0x8f3635);
        FX(b,0,d*.52f,z+h*.42f,.037f,.018f,h*.48f,0x8f3635);break;
    case CONT_ARCH_BACKPACK:
    case CONT_ARCH_SUITCASE:
    case CONT_ARCH_METAL_TOOLBOX:
        if(!open){FX(b,0,0,z+h+.039f,w*.35f,.035f,.028f,t.trim);
            for(int j=-1;j<=1;j+=2)FX(b,j*w*.16f,0,z+h+.019f,.028f,.035f,.055f,t.trim);}
        if(arch==CONT_ARCH_BACKPACK)for(int j=-1;j<=1;j+=2)
            FX(b,j*w*.32f,d*.52f,z+h*.45f,.035f,.022f,h*.84f,t.trim);
        break;
    case CONT_ARCH_POWER_BOX:
    case CONT_ARCH_PARTS_CABINET:
        for(int j=0;j<3;j++)FX(b,0,d*.51f,z+h*(.25f+.18f*j),w*.68f,.014f,.025f,t.trim);
        break;
    case CONT_ARCH_WALL_SAFE:
        if(!open){FX(b,w*.25f,d*.54f,z+h*.44f,.022f,.024f,.097f,t.trim);
            FX(b,w*.25f,d*.55f,z+h*.44f,.091f,.024f,.024f,t.trim);}break;
    case CONT_ARCH_BIO_POD:
        for(int j=-1;j<=1;j+=2)FX(b,j*w*.31f,d*.52f,z+h*.45f,.035f,.04f,h*.74f,0x8b5145);
        break;
    default:break;
    }
}

static inline void FixtureHideGeometry(FixtureEmitBox emit,void *ctx,float x,float y,
        const SpatialAnchor *a,int arch,EnvHideVisualState vis){
    static const unsigned shell[HIDE_ARCH_COUNT]={0x5c554b,0x555759,0x455858,0x71887c,0x788981,0x7d7262,0x685247,0x68373b};
    static const unsigned edge[HIDE_ARCH_COUNT]={0x9b8865,0x999b8d,0x9ca38d,0xb5c0b5,0xa2aaa0,0x9f927f,0x998066,0x995e52};
    if((unsigned)arch>=HIDE_ARCH_COUNT)arch=0;
    unsigned c=shell[arch],trim=edge[arch];
    FixtureBasis b=FixtureAnchorBasis(x,y,a);
    int inset=a&&a->recess,broken=vis==HIDE_VIS_BROKEN||vis==HIDE_VIS_BREACHING;
    if(arch==HIDE_ARCH_MED_BED&&!inset){
        for(int s=-1;s<=1;s+=2)for(int f=-1;f<=1;f+=2)
            FX(b,s*.27f,f*.18f,.18f,.040f,.04f,.36f,trim);
        FX(b,0,0,.38f,.62f,.43f,.075f,c);
        FX(b,0,0,.45f,.58f,.38f,.06f,0xb8c2ba);
        if(vis==HIDE_VIS_PATCHED)FX(b,0,.20f,.25f,.26f,.035f,.045f,0x988868);
        return;
    }
    if(inset)FixtureNiche(emit,ctx,FixtureCellBasis(b),trim,0x333333,1);
    float w=inset?.69f:.49f,d=inset?.60f:.41f,h=inset?1.10f:.94f;
    /* Hollow shelter interior: solid rear, edges, visible ceiling and floor. */
    FX(b,0,-d*.48f,h*.52f,w,.043f,h,0x383433);
    for(int s=-1;s<=1;s+=2)FX(b,s*w*.49f,0,h*.52f,.045f,d,h,trim);
    FX(b,0,0,.052f,w,d,.043f,c);
    FX(b,0,0,h-.024f,w,d,.055f,trim);
    float front=d*.42f;
    if(arch==HIDE_ARCH_STONE_ALCOVE){
        /* Layered masonry jambs, uneven top, and visible opening. */
        for(int s=-1;s<=1;s+=2)for(int j=0;j<4;j++)
            FX(b,s*w*.405f,front,.17f+j*.22f,.115f,.075f,.185f,j&1?trim:c);
        FX(b,0,front,h-.085f,w*.78f,.10f,.14f,c);
        FX(b,0,-.11f,.50f,.28f,.075f,.89f,0x3c3731);
    }else{
        /* Parallel front leaves do not sit across the adjacent corridor.
           Broken/inspected states reveal a permanent opening into the rear. */
        for(int s=-1;s<=1;s+=2){
            float width=w*(broken&&s==1?.19f:.42f),offset=s*w*(broken&&s==1?.40f:.245f);
            FX(b,offset,front,h*.52f,width,.048f,h*.87f,c);
            if(arch==HIDE_ARCH_STORAGE_LOCKER||arch==HIDE_ARCH_MINE_CABINET||arch==HIDE_ARCH_POWER_BAY)
                for(int j=0;j<3;j++)FX(b,offset,front+.029f,h*(.69f+.052f*j),width*.74f,.012f,.021f,0x303336);
            if(arch==HIDE_ARCH_FLESH_CAVITY)
                for(int j=0;j<4;j++)FX(b,offset+s*.018f*(j%2),front+.024f,h*(.22f+.18f*j),width,.031f,.075f,trim);
            FX(b,s*w*.065f,front+.040f,h*.50f,.039f,.036f,.103f,0x262929);
        }
        if(arch==HIDE_ARCH_MED_ISO){
            FX(b,0,front+.029f,h*.68f,.20f,.017f,.042f,0xa44744);
            FX(b,0,front+.030f,h*.68f,.042f,.017f,.20f,0xa44744);
        }else if(arch==HIDE_ARCH_MURAL_NICHE){
            FX(b,0,front+.029f,h*.64f,.31f,.018f,.26f,0x443633);
            FX(b,0,front+.042f,h*.63f,.27f,.010f,.18f,0x785944);
        }
    }
    if(vis==HIDE_VIS_PATCHED)FX(b,0,front+.047f,h*.40f,w*.72f,.033f,.075f,0x99825f);
    if(broken)FXL(b,w*.33f,front+.039f,h*.22f,.031f,.022f,.033f,0xdf684d);
}

static inline void FixtureBarrierGeometry(FixtureEmitBox emit,void *ctx,const EnvWorldObject *o){
    EnvBarrierGeometry g;if(!Env256BarrierGeometry(o,&g))return;
    /* Basis tangent matches the shared physical barrier, including +/-Y.
       The sign of the normal merely chooses the curtain's gathering side. */
    FixtureBasis b={g.x,g.y,g.axisY,-g.axisX};
    float w=g.halfWidth*2,d=g.halfDepth*2,h=g.height;
    for(int s=-1;s<=1;s+=2)FX(b,s*(w*.5f-.028f),0,(h+.07f)*.5f,.055f,d+.040f,h+.07f,0x51514d);
    FX(b,0,0,h+.045f,w,d+.046f,.085f,0x73726b);
    if(o->kind==ENV_OBJ_ROLL_SHUTTER){
        int closed=o->state&&o->timer>0;
        float span=closed?h:.15f,bottom=h-span;
        FX(b,0,0,bottom+.5f*span,w-.075f,d,span,0x62676b);
        int rows=closed?9:2;
        for(int j=0;j<rows;j++)FX(b,0,0,bottom+span*(j+.5f)/rows,w-.068f,d+.014f,.016f,0x414649);
        FXL(b,0,0,h+.047f,.14f,d+.056f,.025f,closed?0xe07e3c:0x6ea88c);
    }else{
        float width=o->state?w-.08f:w*.29f,base=-w*.5f+.04f;
        float pitch=width/11.f;
        /* Gather at one jamb while open; closed fabric stands through the full
           doorway. Always vertical folds, never a horizontal floor sheet. */
        for(int j=0;j<11;j++){
            float offset=base+(j+.5f)*pitch;
            FX(b,offset,(j&1?1:-1)*d*.14f,h*.51f,pitch*1.06f,d*.65f,h*.89f,j&1?0x6f8e85:0x526963);
        }
    }
}
#undef FX
#undef FXL
#endif
