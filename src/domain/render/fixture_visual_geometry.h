#ifndef CANITY_FIXTURE_VISUAL_GEOMETRY_H
#define CANITY_FIXTURE_VISUAL_GEOMETRY_H
/* Render-only shared descriptions. Both volumetric and classic paths consume
   the actual generated niche/anchor and fixture axis, never invent topology. */
#include "spatial_anchor.h"
#include "barrier_geometry.h"
#include "environment_256.h"
#include "config_256.h"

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

#include "fixture_niche_theme.inc"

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
    /* Recess details belong to the jamb/solid back, not the walk lane. */
    for(int e=-1;e<=1;e+=2){
        FX(cell,e*.43f,.489f,.18f,.034f,.008f,.034f,0x2f3435);
        FX(cell,e*.43f,.489f,1.10f,.034f,.008f,.034f,0x60594e);
        FX(cell,e*.37f,-.432f,.69f,.038f,.032f,1.20f,casing);
    }
    FX(cell,0,.392f,.079f,.76f,.035f,.028f,0x665f54);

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

#include "fixture_prop_theme.inc"

/* A real open compartment has an empty aperture and a moved lid/leaf,
 * never a closed face with a different colour. Art-only: the shared searched
 * and locked state still belongs to the gameplay container. */
static inline int FixtureRecessDoorType(int arch){
    return arch==CONT_ARCH_WALL_SAFE||arch==CONT_ARCH_MED_KIT||
           arch==CONT_ARCH_PARTS_CABINET||arch==CONT_ARCH_POWER_BOX;
}
static inline void FixtureRecessOpenForm(FixtureEmitBox emit,void* ctx,FixtureBasis b,
        int arch,float z,float w,float d,float h,unsigned shell,unsigned trim){
    if(FixtureRecessDoorType(arch)){
        /* Hinged side leaf, entirely behind the mouth. It keeps both the
           lock frame and visible empty compartment in depth. */
        float leaf=fminf(w*.74f,.34f);
        FX(b,w*.45f,d*.22f,z+h*.48f,.044f,leaf,h*.86f,trim);
        FX(b,w*.45f,d*.22f+leaf*.42f,z+h*.50f,.058f,.035f,h*.17f,shell);
    }else if(arch==CONT_ARCH_DESK_DRAWER){
        /* Extended shallow catch tray with two slide rails and an empty well. */
        FX(b,0,.09f,z+.046f,w*.79f,d*.76f,.032f,trim);
        FX(b,0,d*.48f+.09f,z+h*.31f,w*.83f,.035f,h*.47f,shell);
        for(int j=-1;j<=1;j+=2)FX(b,j*w*.43f,.09f,z+.072f,.020f,d*.82f,.028f,trim);
    }else if(arch==CONT_ARCH_STONE_COFFER){
        /* Stone lid slides towards one inner side rather than floating
           above the frame. Side slab keeps the centre aperture readable. */
        FX(b,w*.235f,0,z+h-.027f,w*.54f,d+.018f,.058f,trim);
        FX(b,w*.36f,0,z+h+.006f,w*.17f,d*.63f,.029f,shell);
    }else if(arch==CONT_ARCH_BIO_POD){
        /* Split membrane retracts in two side folds. */
        for(int j=-1;j<=1;j+=2)FX(b,j*w*.36f,-d*.12f,z+h*.70f,w*.21f,d*.68f,h*.40f,trim);
    }else{
        float lift=fmaxf(.02f,fminf(h*.62f,1.40f-z-h));
        FX(b,0,-d*.47f,z+h+.5f*lift,w,.045f,lift,shell);
    }
}
static inline void FixtureRecessPodShell(FixtureEmitBox emit,void* ctx,FixtureBasis b,
        float z,float w,float d,float h,unsigned c,unsigned trim,int open){
    /* Step the organic profile inwards towards its crown. Keep the hollow
       open from the approach and the centre free once searched. */
    FX(b,0,0,z+.035f,w*.66f,d*.70f,.05f,c);
    FX(b,0,-d*.36f,z+h*.46f,w*.72f,.058f,h*.81f,c);
    for(int side=-1;side<=1;side+=2)for(int j=0;j<3;j++){
        float step=1.f-.15f*j;
        FX(b,side*w*.38f,0,z+h*(.19f+.24f*j),w*.21f,d*step,h*.28f,j&1?trim:c);
    }
    if(!open){
        FX(b,0,d*.40f,z+h*.43f,w*.65f,.06f,h*.63f,c);
        FX(b,0,0,z+h*.86f,w*.77f,d*.77f,h*.16f,trim);
    }
}
static inline void FixtureContainerGeometry(FixtureEmitBox emit,void *ctx,
        const Container *c,const SpatialAnchor *a,int arch,int theme,int close,int lit,unsigned accent){
    FixtureBasis b=FixtureAnchorBasis(c->x,c->y,a);
    FixtureContainerStyle t=FixtureContainerStyleFor(arch);
    int themed=a&&a->recess&&(unsigned)theme<7;
    if(themed){
        FixturePropMaterial m=FixturePropMaterialFor(theme);
        t.w*=m.widthScale;t.d*=m.depthScale;t.h*=m.heightScale;
        /* Keep certain contents and lock families identifiable even when
           the material construction follows the containing floor. */
        t.shell=arch==CONT_ARCH_MED_KIT&&theme!=3?t.shell:m.base;
        t.trim=m.trim;
    }
    float z=FixtureMountBase(a),w=t.w,d=t.d,h=fminf(t.h,1.39f-z);
    /* A deposit box is a shallow flush facade (the true wall remains
       solid), not a tall shelf wedged into empty floor space. */
    if(a&&a->flushVault){
        float zc=.70f;
        FX(b,0,.018f,zc,.45f,.075f,.58f,0x484442);
        FX(b,0,.060f,zc,.39f,.032f,.48f,0x252a29);
        for(int s=-1;s<=1;s+=2)FX(b,s*.213f,.067f,zc,.025f,.031f,.56f,0x9b8662);
        if(!c->searched){
            FX(b,0,.077f,zc,.36f,.032f,.44f,0x756d5d);
            FX(b,.10f,.103f,zc,.095f,.04f,.038f,0xb3a079);
            FX(b,-.085f,.099f,zc+.09f,.11f,.014f,.035f,0xb9af94);
        }else{
            FX(b,-.168f,.098f,zc,.048f,.095f,.43f,0x756d5d);
            FX(b,0,.081f,zc-.19f,.345f,.072f,.033f,0x92836d);
        }
        return;
    }
    if(themed)FixtureThemeNiche(emit,ctx,FixtureCellBasis(b),theme,0);
    else if(a&&a->recess)FixtureNiche(emit,ctx,FixtureCellBasis(b),0x6e665a,0x373b3a,0);
    if(SpatialCabinetTiers(c)){
        FixturePropMaterial m=FixturePropMaterialFor((unsigned)theme<7?theme:1);
        float base=themed?.18f:.045f;
        /* Two framed compartments with independent apertures. Handles stand
           proud only on the CLOSED tray; open state is readable in silhouette. */
        FX(b,0,-.17f,base+.33f,.51f,.036f,.65f,m.dark);
        for(int s=-1;s<=1;s+=2)FX(b,s*.252f,0,base+.33f,.035f,.37f,.69f,m.base);
        for(int j=0;j<3;j++)FX(b,0,0,base+.015f+.32f*j,.54f,.38f,.032f,m.trim);
        for(int j=0;j<2;j++){
            float mid=base+.165f+.32f*j;
            int empty=c->searched||(j&&c->lockCode==CABINET_TOP_SEARCHED);
            if(!empty){
                FX(b,0,.175f,mid,.46f,.034f,.25f,m.face);
                FX(b,0,.205f,mid+.01f,.16f,.05f,.03f,m.trim);
            }else{
                FX(b,0,.092f,mid-.115f,.43f,.31f,.035f,m.rail);
                FX(b,0,.236f,mid-.095f,.43f,.034f,.052f,m.base);
            }
        }
        if(themed)FixtureThemeCaseSupport(emit,ctx,b,theme,.55f,.38f,base,close);
        return;
    }
    /* Raised containers have a real board and structural support rather than
       a crate floating in midair. Supports occupy the same narrow footprint. */
    if(z>.06f&&themed)FixtureThemeCaseSupport(emit,ctx,b,theme,w,d,z,close);
    else if(z>.06f){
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
    int pod=themed&&arch==CONT_ARCH_BIO_POD;
    if(pod)FixtureRecessPodShell(emit,ctx,b,z,w,d,h,t.shell,t.trim,open);
    else{
        FX(b,0,0,z+.018f,w,d,.036f,t.trim);
        FX(b,0,-d*.45f,z+h*.46f,w,d*.10f,h*.85f,t.shell);
        for(int s=-1;s<=1;s+=2)
            FX(b,s*w*.46f,0,z+h*.46f,w*.08f,d,h*.85f,t.shell);
        int frontOpens=themed?(arch==CONT_ARCH_DESK_DRAWER||FixtureRecessDoorType(arch)):
            (arch==CONT_ARCH_DESK_DRAWER||arch==CONT_ARCH_WALL_SAFE||arch==CONT_ARCH_PARTS_CABINET);
        if(!open || !frontOpens)FX(b,0,d*.45f,z+h*.46f,w,d*.10f,h*.85f,t.shell);
        FX(b,0,0,z+.05f,w*.80f,d*.78f,.020f,0x242625);
    }
    if(open&&themed)FixtureRecessOpenForm(emit,ctx,b,arch,z,w,d,h,t.shell,t.trim);
    else if(open){
        if(arch==CONT_ARCH_DESK_DRAWER||arch==CONT_ARCH_WALL_SAFE||arch==CONT_ARCH_PARTS_CABINET){
            /* Open door/drawer reveals a dark, empty front-facing compartment. */
            FX(b,w*.41f,d*.42f,z+h*.52f,w*.10f,d*.58f,h*.90f,t.trim);
        }else{
            float lift=fminf(h*.62f,1.40f-z-h);
            FX(b,0,-d*.47f,z+h+.5f*lift,w,.045f,lift,t.shell);
        }
    }else{
        if(!pod)FX(b,0,0,z+h-.020f,w+.018f,d+.020f,.046f,t.trim);
        FX(b,0,d*.50f,z+h*.62f,w*.32f,.028f,.048f,0x303031);
        if(lit)FXL(b,0,d*.53f,z+h*.61f,.030f,.022f,.028f,locked?0xe5a05d:accent);
        if(locked)FX(b,0,d*.54f,z+h*.36f,.044f,.040f,.055f,0x8e795a);
    }
    /* End faces retain visible fittings when the placement forces the player
       to approach the shelf from its accessible side. */
    if(!open&&!pod)for(int side=-1;side<=1;side+=2){
        FX(b,side*w*.513f,0,z+h*.57f,.016f,d*.46f,.035f,0x333b39);
        FX(b,side*w*.514f,0,z+h*.57f,.018f,d*.32f,.013f,t.trim);
        for(int j=-1;j<=1;j+=2)FX(b,side*w*.513f,j*d*.36f,z+h*.22f,.017f,.024f,.030f,t.trim);
    }
    if(themed)FixtureThemeCaseFace(emit,ctx,b,theme,z,w,d,h,open,close);
    /* Archetype details are silhouette/shape cues, not only palette swaps. */
    switch(arch){
    case CONT_ARCH_WOOD_CRATE:
    case CONT_ARCH_STONE_COFFER:
        for(int j=-1;j<=1;j+=2)FX(b,w*.34f*j,d*.51f,z+h*.48f,.037f,.014f,h*.88f,t.trim);
        break;
    case CONT_ARCH_MED_KIT:
        if(c->content!=1 && (!themed||!open)){
            FX(b,0,d*.51f,z+h*.42f,w*.36f,.018f,.037f,0x8f3635);
            FX(b,0,d*.52f,z+h*.42f,.037f,.018f,h*.48f,0x8f3635);
        }break;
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
        if(!themed||!open)for(int j=0;j<3;j++)FX(b,0,d*.51f,z+h*(.25f+.18f*j),w*.68f,.014f,.025f,t.trim);
        break;
    case CONT_ARCH_WALL_SAFE:
        if(!open){FX(b,w*.25f,d*.54f,z+h*.44f,.022f,.024f,.097f,t.trim);
            FX(b,w*.25f,d*.55f,z+h*.44f,.091f,.024f,.024f,t.trim);}break;
    case CONT_ARCH_BIO_POD:
        for(int j=-1;j<=1;j+=2)FX(b,j*w*.31f,d*.52f,z+h*.45f,.035f,.04f,h*.74f,0x8b5145);
        break;
    default:break;
    }
    /* A required fuse may use any themed shell, including a medical case.
       A small amber cartridge badge differentiates its purpose close up;
       only the normal near/LOS-lit state can advertise unopened contents. */
    if(lit && !open && c->content==1 && !c->mimicHost && !c->mimicShell){
        const float zz=z+h*.49f,front=d*.57f;
        FX(b,0,front,zz,w*.49f,.018f,h*.37f,0x292828);
        FXL(b,0,front+.014f,zz,w*.25f,.016f,h*.105f,0xffde79);
        for(int end=-1;end<=1;end+=2)
            FXL(b,end*w*.155f,front+.014f,zz,w*.061f,.016f,h*.23f,0xffde79);
    }
}

static inline void FixtureHideGeometry(FixtureEmitBox emit,void *ctx,float x,float y,
        const SpatialAnchor *a,int arch,EnvHideVisualState vis,int themeDetail,int close){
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
    int themed=inset&&themeDetail;
    if(themed)FixtureThemeNiche(emit,ctx,FixtureCellBasis(b),FixtureHideMaterial(arch),1);
    else if(inset)FixtureNiche(emit,ctx,FixtureCellBasis(b),trim,0x333333,1);
    float w=inset?.69f:.49f,d=inset?.60f:.41f,h=inset?1.10f:.94f;
    /* Hollow shelter interior: solid rear, edges, visible ceiling and floor. */
    FX(b,0,-d*.48f,h*.52f,w,.043f,h,0x383433);
    for(int s=-1;s<=1;s+=2)FX(b,s*w*.49f,0,h*.52f,.045f,d,h,trim);
    FX(b,0,0,.052f,w,d,.043f,c);
    FX(b,0,0,h-.024f,w,d,.055f,trim);
    float front=d*.42f;
    if(themed){
        FixtureThemeHideDoors(emit,ctx,b,arch,w,d,h,broken,close);
        FixturePropMaterial m=FixturePropMaterialFor(FixtureHideMaterial(arch));
        if(vis==HIDE_VIS_PATCHED){
            FX(b,-w*.30f,front+.048f,h*.40f,w*.28f,.036f,.072f,m.trim);
            FX(b,w*.30f,front+.048f,h*.40f,w*.28f,.036f,.072f,m.trim);
        }
        if(broken&&arch!=HIDE_ARCH_FLESH_CAVITY)
            FXL(b,w*.32f,front+.042f,h*.22f,.030f,.021f,.032f,0xdf684d);
        return;
    }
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
            FX(b,offset,(j&1?1:-1)*d*.14f+(o->p1.stableId?o->sway*.12f*sinf(j*.43f):0),h*.51f,pitch*1.06f,d*.65f,h*.89f,j&1?0x6f8e85:0x526963);
        }
    }
}
/* Devices that may be embedded have a face directed along the spatial
   world contract. Panels which cross the corridor use a separate barrier
   axis; never infer a curtain face from the cabinet contract. */
static inline int FixtureWallDevice(int kind){
    switch(kind){case ENV_OBJ_LIGHT_SWITCH:case ENV_OBJ_BREAKER_SUB:case ENV_OBJ_STEAM_VALVE:case ENV_OBJ_METAL_PIPE:case ENV_OBJ_FIRE_ALARM:case ENV_OBJ_EMERG_GEN:case ENV_OBJ_SERVICE_CAB:case ENV_OBJ_VENT_FAN:case ENV_OBJ_IRON_CHAIN:case ENV_OBJ_ACCESS_DOOR:case ENV_OBJ_MECH_CLOCK:case ENV_OBJ_LEAK_PIPE:case ENV_OBJ_BROADCAST:case ENV_OBJ_DISTRIBUTION_BOX:case ENV_OBJ_EMERGENCY_LOCKER:return 1;default:return 0;}
}
static inline FixtureBasis FixtureDeviceBasis(const EnvWorldObject *o,int *inset){
    FixtureBasis b={o->x,o->y,0,1};float ax,ay,fx,fy;*inset=0;
    if(FixtureWallDevice(o->kind)&&CanityMapGenUsesAlcoves(g_c256.mapGenVersion)&&SpatialAlcoveGeometryAt(o->x,o->y,&fx,&fy,&ax,&ay)){
        *inset=1;b=(FixtureBasis){o->x,o->y,fx,fy};
    }else if(FixtureWallDevice(o->kind)&&(o->p1.stableId||g_c256.mapGenVersion==CANITY_MAPGEN_256_DENSE)){
        if(fabsf(o->dirX)>fabsf(o->dirY)){b.fx=o->dirX>0?1:-1;b.fy=0;}
        else if(fabsf(o->dirY)>.5f)b.fy=o->dirY>0?1:-1;
    }else if(o->kind==ENV_OBJ_MINE_CART || o->kind==ENV_OBJ_MOVABLE_SHELF){
        if(fabsf(o->dirX)>fabsf(o->dirY)){b.fx=o->dirX>0?1:-1;b.fy=0;}else if(fabsf(o->dirY)>.5f)b.fy=o->dirY>0?1:-1;
    }
    return b;
}
static inline void FixturePanelFasteners(FixtureEmitBox emit,void *ctx,FixtureBasis b,float w,float front,float z,float h){
    for(int s=-1;s<=1;s+=2)for(int t=-1;t<=1;t+=2)FX(b,s*(w*.5f-.024f),front,z+t*(h*.5f-.027f),.023f,.015f,.023f,0x969384);
}
static inline void FixtureElectricalFace(FixtureEmitBox emit,void *ctx,FixtureBasis b,int on,float z,float w,float h,float depth){
    unsigned iron=0x414b4d,edge=0x747b73;
    FX(b,0,0,z,w,depth,h,iron);FX(b,0,.50f*depth,z,w-.035f,.035f,h-.045f,edge);
    FX(b,0,.50f*depth+.025f,z,w*.80f,.026f,h*.83f,0x273139);
    for(int s=-1;s<=1;s+=2){FX(b,s*w*.22f,.50f*depth+.045f,z+h*.26f,w*.15f,.033f,h*.20f,0xaaa593);FX(b,s*w*.19f,.50f*depth+.055f,z+(on?.065f:-.065f),.021f,.06f,.07f,0x857361);}
    FXL(b,0,.50f*depth+.045f,z-h*.22f,w*.22f,.023f,.025f,on?0x75d8a2:0x9e4832);
    FixturePanelFasteners(emit,ctx,b,w,.50f*depth+.032f,z,h);
}
static inline void FixtureBreakerGeometry(FixtureEmitBox emit,void *ctx,float x,float y,const SpatialAnchor *a,int on,int theme){
    FixtureBasis b=FixtureAnchorBasis(x,y,a);
    if(a&&a->recess){FixtureBasis cell=FixtureCellBasis(b);if(g_c256.mapGenVersion==CANITY_MAPGEN_256_DENSE)FixtureThemeNiche(emit,ctx,cell,theme,0);else FixtureNiche(emit,ctx,cell,0x686b62,0x333d3c,0);b=cell;b.x-=b.fx*.235f;b.y-=b.fy*.235f;}
    if(g_c256.mapGenVersion==CANITY_MAPGEN_256_DENSE)FixtureThemeBackplate(emit,ctx,b,theme,.63f,1.08f,.61f);
    FixtureElectricalFace(emit,ctx,b,on,.52f,.54f,.94f,.19f);
    for(int s=-1;s<=1;s+=2){FX(b,s*.20f,-.04f,1.12f,.045f,.045f,.36f,0x5b5950);FX(b,s*.20f,.005f,.985f,.095f,.07f,.038f,0x8a8270);}
}
/* Seven distinct storage silhouettes, all inside the original shelf's
   footprint. Native CPU, D3D and the web depth path emit the same pieces. */
static inline void FixtureStockRack(FixtureEmitBox emit,void *ctx,FixtureBasis b,
                                    int theme,float h,int stock){
    if((unsigned)theme>=7)theme=1;
    FixturePropMaterial m=FixturePropMaterialFor(theme);
    int bays=theme==0||theme==5?2:3;
    float w=theme==5?.58f:.61f,d=.31f;
    if(theme==0){ /* Stone strongroom: flanking piers and low lintel. */
        for(int s=-1;s<=1;s+=2){
            FX(b,s*.251f,0,.5f*h,.095f,d,h,m.base);
            FX(b,s*.25f,0,.07f*h,.122f,d+.02f,.14f*h,m.trim);
        }
        FX(b,0,0,.94f*h,w,d,.12f*h,m.rail);
    }else if(theme==2){ /* Archive: solid writing cabinet, divided pigeonholes. */
        FX(b,0,-.13f,h*.48f,w,.035f,h*.94f,m.base);
        for(int s=-1;s<=1;s+=2)FX(b,s*.27f,0,h*.45f,.049f,d,h*.89f,m.trim);
        FX(b,-.046f,0,h*.66f,.036f,.24f,h*.52f,m.rail);
    }else if(theme==3){ /* Clinical trolley: rubber wheels, tray lips, grab handle. */
        for(int s=-1;s<=1;s+=2)for(int f=-1;f<=1;f+=2){
            FX(b,s*.24f,f*.115f,.049f,.078f,.044f,.075f,m.dark);
            FX(b,s*.24f,f*.115f,h*.46f,.03f,.03f,h*.78f,m.rail);
        }
        FX(b,-.244f,0,h*.87f,.038f,.28f,.034f,m.trim);
    }else if(theme==4){ /* Switchgear rack: offset spine and two conduit risers. */
        FX(b,-.22f,-.06f,h*.49f,.13f,.19f,h*.96f,m.base);
        for(int j=0;j<2;j++)FX(b,.15f+j*.059f,-.11f,h*.48f,.028f,.04f,h*.94f,m.trim);
    }else if(theme==6){ /* Organ shelves: paired stepped vertebrae, sagging centre. */
        for(int j=0;j<4;j++)for(int s=-1;s<=1;s+=2)
            FX(b,s*(.225f-.026f*(j&1)),-.05f,h*(.13f+.24f*j),.088f,.19f,h*.25f,m.base);
    }else{
        for(int s=-1;s<=1;s+=2)for(int f=-1;f<=1;f+=2)
            FX(b,s*.26f,f*.116f,h*.49f,theme==5?.068f:.031f,theme==5?.06f:.034f,h*.98f,m.rail);
        if(theme==5)FX(b,0,-.13f,h*.60f,w,.045f,.09f,m.trim);
    }
    for(int j=0;j<bays;j++){
        float z=h*(.14f+.65f*j/(bays-1));
        FX(b,0,0,z,w,d,theme==0?.055f:.031f,m.trim);
        if(theme==3||theme==4)FX(b,0,.143f,z+.02f,w,.027f,.048f,m.rail);
        if(j>=stock)continue;
        if(theme==3){for(int n=0;n<3;n++){
            FX(b,-.15f+n*.126f,.01f,z+.068f,.073f,.078f,.099f,m.face);
            FX(b,-.15f+n*.126f,.01f,z+.123f,.047f,.055f,.020f,m.dark);
        }}else if(theme==4){FX(b,.006f,0,z+.082f,.25f,.18f,.128f,m.base);
            FX(b,.037f,.098f,z+.082f,.117f,.016f,.044f,m.trim);
        }else if(theme==6){FX(b,.016f,0,z+.075f,.30f,.195f,.102f,m.rail);
            FX(b,-.027f,-.013f,z+.132f,.157f,.126f,.058f,m.base);
        }else for(int n=0;n<(theme==0?1:2);n++)
            FX(b,-.113f+n*.24f,.012f,z+.079f,theme==0?.26f:.144f,.195f,.14f, n?m.base:m.face);
    }
}
#include "fixture_p1_geometry.inc"
#include "fixture_p5_cues.inc"
static inline void FixtureEnvGeometry(FixtureEmitBox emit,void *ctx,const EnvWorldObject *o,int close,float clock,int theme){
    if(!o||!o->active)return;
    FixtureP5EnvironmentCue(emit,ctx,o,clock);
    if(o->kind==ENV_OBJ_ROLL_SHUTTER||o->kind==ENV_OBJ_ISO_CURTAIN){FixtureBarrierGeometry(emit,ctx,o);return;}
    int inset=0;FixtureBasis b=FixtureDeviceBasis(o,&inset);
    if(Fixture260Body(emit,ctx,b,o,close,clock))return;
    if(inset){FixtureBasis cell=FixtureCellBasis(b);if(g_c256.mapGenVersion==CANITY_MAPGEN_256_DENSE)FixtureThemeNiche(emit,ctx,cell,theme,0);else FixtureNiche(emit,ctx,cell,0x716c5e,0x363d3a,0);b=cell;b.x-=b.fx*.235f;b.y-=b.fy*.235f;}
    if(o->kind==ENV_OBJ_EMERG_GEN){
        int live=o->cooldown>.01f,units=o->usesLeft;
        unsigned lamp=live?0xffc366:units>0?0x7ce4ad:0xe66243;
        FX(b,0,.224f,.566f,.432f,.066f,.119f,0x181f22);
        for(int i=0;i<2;i++)FXL(b,-.145f+i*.085f,.263f,.565f,.059f,.012f,.036f,i<units?lamp:0x4a2925);
        float spin=live?clock*10.f:0.f;
        for(int j=0;j<4;j++){
            float a=spin+j*1.570796f;
            FX(b,.119f+.039f*cosf(a),.267f,.566f+.039f*sinf(a),.022f,.022f,.022f,live?lamp:0x828787);
        }
        if(live)FXL(b,0,.249f,.30f,.295f*fminf(1.f,o->cooldown*.1f),.012f,.025f,0xffbd62);
    }
    if(close&&FixtureWallDevice(o->kind)&&g_c256.mapGenVersion==CANITY_MAPGEN_256_DENSE){
        float w=.33f,h=.40f,z=.71f;
        switch(o->kind){case ENV_OBJ_BREAKER_SUB:w=.43f;h=.49f;break;case ENV_OBJ_STEAM_VALVE:w=.36f;h=1.16f;z=.57f;break;case ENV_OBJ_METAL_PIPE:w=.65f;h=.90f;z=.55f;break;case ENV_OBJ_FIRE_ALARM:z=.82f;break;case ENV_OBJ_EMERG_GEN:w=.59f;h=.58f;z=.36f;break;case ENV_OBJ_SERVICE_CAB:w=.58f;h=.94f;z=.49f;break;case ENV_OBJ_ACCESS_DOOR:w=.73f;h=1.16f;z=.58f;break;case ENV_OBJ_VENT_FAN:w=.61f;h=.62f;z=.55f;break;case ENV_OBJ_IRON_CHAIN:w=.25f;h=.15f;z=1.23f;break;case ENV_OBJ_MECH_CLOCK:w=.38f;h=.58f;z=.70f;break;default:break;}
        FixtureThemeBackplate(emit,ctx,b,theme,w,h,z);
    }
    /* At corridor range preserve the same footprint and state indicator;
       small fasteners and detailed inner parts need not fill the distant ray queue. */
    if(!close&&FixtureWallDevice(o->kind)){
        static const float shape[ENV_OBJ_COUNT][3]={{.21f,.26f,.72f},{.31f,.38f,.72f},{.10f,1.1f,.56f},{.58f,.10f,.74f},{0},{0},{0},{0},{.23f,.24f,.82f},{.49f,.53f,.30f},{.47f,.88f,.44f},{.53f,.53f,.55f},{.08f,.9f,.73f},{0},{0},{0},{.65f,1.12f,.56f},{.27f,.48f,.70f}};
        unsigned body=o->kind==ENV_OBJ_FIRE_ALARM?0x8e2925:o->kind==ENV_OBJ_STEAM_VALVE||o->kind==ENV_OBJ_METAL_PIPE?0x776452:0x4c5652;
        float w=shape[o->kind][0],h=shape[o->kind][1],z=shape[o->kind][2];
        FX(b,0,0,z,w,o->kind==ENV_OBJ_EMERG_GEN?.35f:.115f,h,body);
        if(o->kind==ENV_OBJ_STEAM_VALVE)FX(b,0,.14f,.54f,.24f,.063f,.24f,0x9b4334);
        if(o->kind==ENV_OBJ_LIGHT_SWITCH||o->kind==ENV_OBJ_BREAKER_SUB||o->kind==ENV_OBJ_FIRE_ALARM)FXL(b,0,.073f,z,.063f,.022f,.04f,o->state?0x75d8a2:0x9e4832);
        return;
    }
    switch(o->kind){
    case ENV_OBJ_LIGHT_SWITCH:case ENV_OBJ_BREAKER_SUB:{int sub=o->kind==ENV_OBJ_BREAKER_SUB;FixtureElectricalFace(emit,ctx,b,o->state,.72f,sub?.31f:.21f,sub?.38f:.26f,.11f);
        FX(b,0,-.025f,1.12f,.035f,.036f,.54f,0x4a4e49);FX(b,0,-.015f,.50f,.026f,.03f,.19f,0x756d60);break;}
    case ENV_OBJ_STEAM_VALVE:
        FX(b,0,-.025f,.56f,.10f,.10f,1.10f,0x746452);for(int j=0;j<3;j++)FX(b,0,-.025f,.22f+j*.35f,.155f,.14f,.055f,0x4d473d);
        FX(b,0,.11f,.54f,.075f,.25f,.075f,0x9a7954);
        for(int i=0;i<8;i++){float a=i*.78539816f+(o->state?.39f:0);FX(b,.13f*cosf(a),.20f,.54f+.13f*sinf(a),.04f,.065f,.04f,0x9b4334);if(close&&!(i&1))FX(b,.065f*cosf(a),.20f,.54f+.065f*sinf(a),.042f,.038f,.042f,0x9f5540);}
        FX(b,0,.20f,.54f,.053f,.065f,.053f,0xada084);if(o->state&&o->timer>0)for(int j=0;j<3;j++){float f=fmodf(clock*.75f+j/3.f,1.f);FX(b,.08f*sinf(j+clock)*f,.11f,.9f+f*.29f,.07f+f*.10f,.08f+f*.12f,.09f+f*.12f,0x899d9e);}break;
    case ENV_OBJ_METAL_PIPE:
        if(o->p1.stableId)b.x+=.017f*o->sway*sinf(clock*35);
        FX(b,0,-.01f,.74f,.58f,.10f,.095f,0x8b7e68);FX(b,.16f,-.01f,.37f,.08f,.08f,.72f,0x6c6558);
        for(int s=-1;s<=1;s+=2){FX(b,s*.23f,-.03f,.74f,.04f,.16f,.13f,0x4b4d44);FX(b,s*.16f,-.08f,.74f,.09f,.038f,.18f,0x525853);}break;
    case ENV_OBJ_FIRE_ALARM:
        FX(b,0,0,.82f,.23f,.105f,.24f,0x8e2925);FX(b,0,.067f,.82f,.175f,.04f,.185f,0x532b2a);
        FXL(b,0,.097f,.86f,.11f,.025f,.065f,o->state?0xff7853:0x906143);FX(b,0,.098f,.76f,.095f,.035f,.04f,0xcbb4a2);FixturePanelFasteners(emit,ctx,b,.23f,.066f,.82f,.24f);break;
    case ENV_OBJ_EMERG_GEN:
        FX(b,0,0,.30f,.49f,.35f,.53f,0x53624f);FX(b,0,.185f,.30f,.43f,.036f,.47f,0x35433a);
        for(int j=0;j<5;j++)FX(b,0,.210f,.17f+j*.043f,.27f,.016f,.019f,0x252b2a);
        FX(b,.12f,.223f,.42f,.14f,.055f,.06f,0x8c7658);FX(b,.17f,.24f,o->cooldown>0?.40f:.48f,.045f,.04f,.095f,0x9c8c70);FXL(b,-.12f,.218f,.43f,.09f,.02f,.05f,o->usesLeft>0?0x7bcfa0:0x5d5f5f);
        for(int e=-1;e<=1;e+=2){FX(b,e*.19f,0,.035f,.08f,.41f,.06f,0x494a43);FX(b,e*.20f,-.1f,.38f,.05f,.12f,.10f,0x807463);}break;
    case ENV_OBJ_SERVICE_CAB:case ENV_OBJ_ACCESS_DOOR:{int door=o->kind==ENV_OBJ_ACCESS_DOOR;float w=door?.65f:.47f,h=door?1.12f:.88f;
        FX(b,0,-.055f,h*.5f,w,.11f,h,0x363d3d);
        for(int e=-1;e<=1;e+=2)FX(b,e*(w*.5f-.03f),.04f,h*.5f,.07f,.14f,h,0x747b71);
        if(o->state){FX(b,-w*.44f,.015f,h*.5f,.09f,.12f,h*.86f,0x59665a);FX(b,0,-.001f,h*.52f,w*.69f,.027f,h*.84f,0x293536);FX(b,.12f,-.019f,h*.43f,.071f,.024f,.48f,0x696052);
            if(o->p1.stableId){if(!door){for(int j=-1;j<=1;j++)FXL(b,j*.095f,.02f,h*.61f,.046f,.033f,.094f,0xa0c599);}
                else if(o->p1.variant==1){FX(b,-.025f,.054f,.18f,.27f,.18f,.20f,0x928162);}
                else if(o->p1.variant==2)FX(b,-.10f,.025f,.54f,.13f,.042f,.55f,0x45493e);}}
        else {FX(b,0,.045f,h*.51f,w*.79f,.035f,h*.88f,0x626d62);for(int j=0;j<4;j++)FX(b,0,.071f,h*(.64f+j*.034f),w*.55f,.012f,.016f,0x313c3b);FX(b,w*.31f,.095f,h*.43f,.045f,.063f,.14f,0xab956f);}
        FX(b,0,.02f,h-.02f,w,.12f,.06f,0x4e5650);FXL(b,w*.23f,.096f,h*.78f,.037f,.018f,.035f,o->state?0x78ba97:0xa75a3b);FixturePanelFasteners(emit,ctx,b,w,.07f,h*.5f,h);break;}
    case ENV_OBJ_VENT_FAN:
        FX(b,0,0,.55f,.53f,.12f,.53f,0x475453);FX(b,0,.066f,.55f,.43f,.036f,.43f,0x222d2f);
        for(int j=0;j<5;j++){float a=j*1.256637f+(o->state?clock*2.4f:0);FX(b,.13f*cosf(a),.087f,.55f+.13f*sinf(a),.07f,.034f,.10f,0x75837a);}
        FX(b,0,.112f,.55f,.10f,.07f,.10f,0x909180);for(int j=-2;j<=2;j++)FX(b,j*.078f,.147f,.55f,.013f,.025f,.42f,0x5b584f);
        FixturePanelFasteners(emit,ctx,b,.53f,.071f,.55f,.53f);break;
    case ENV_OBJ_IRON_CHAIN:{float swing=.11f*o->sway*sinf(clock*6.f);
        FX(b,0,-.02f,1.23f,.15f,.14f,.08f,0x554c42);
        for(int j=0;j<9;j++){float z=1.15f-j*.10f,off=swing*(j+1)/9.f;if(close){for(int e=-1;e<=1;e+=2){FX(b,off+e*(j&1?.015f:.034f),.015f,z,.017f,j&1?.06f:.025f,.087f,0x807362);FX(b,off,.015f,z+e*.042f,j&1?.035f:.08f,j&1?.063f:.025f,.017f,0x978675);}}else FX(b,off,.015f,z,j&1?.04f:.074f,.045f,.088f,0x83735f);}break;}
    case ENV_OBJ_MECH_CLOCK:
        FX(b,0,0,.70f,.27f,.16f,.48f,0x584538);FX(b,0,.088f,.76f,.23f,.035f,.23f,0x39342e);FX(b,0,.116f,.76f,.18f,.02f,.17f,0xb0a18b);
        if(o->p1.stableId&&o->timer>0){float a=o->timer*1.5708f;for(int k=1;k<=3;k++)FX(b,.022f*k*sinf(a),.13f,.76f+.022f*k*cosf(a),.018f,.012f,.021f,0x423a34);}
        else{FX(b,0,.130f,.79f,.018f,.012f,.072f,0x423a34);}FX(b,.034f,.13f,.756f,.067f,.012f,.018f,0x423a34);FX(b,0,.07f,.49f,.032f,.04f,.13f,0xa18a60);
        if(o->state){FXL(b,0,.122f,.90f,.055f,.022f,.018f,0xdcb575);}
        break;
    case ENV_OBJ_MOVABLE_SHELF: FixtureStockRack(emit,ctx,b,theme,.94f,2);
        if(o->p1.stableId){for(int s=-1;s<=1;s+=2)for(int j=-1;j<=1;j+=2)FX(b,s*.24f,j*.13f,.045f,.065f,.06f,.079f,0x424641);
            FX(b,0,.21f,.67f,.24f,.038f,.033f,0xab9165);
            for(int side=-1;side<=1;side+=2){
                FX(b,0,side*.234f,.43f,.38f,.035f,.12f,0x252723);
                for(int k=-1;k<=1;k++)FXL(b,k*.096f,side*.258f,.43f,.057f,.013f,.064f,o->state?0x517168:0xffbc58);
                FX(b,0,side*.263f,.35f,.40f,.04f,.026f,0xa49370);
            }
            if(o->state && (o->p1.flags&P5_STOCK) && o->p1.auxTime>0){
                FX(b,0,.263f,.58f,.325f,.174f,.124f,0x53615e);
                FXL(b,0,.354f,.58f,.104f,.014f,.028f,0x95efc7);
            }}break;
    case ENV_OBJ_MINE_CART:
        FX(b,0,0,.23f,.52f,.36f,.09f,0x655648);for(int e=-1;e<=1;e+=2){FX(b,e*.26f,0,.35f,.045f,.36f,.26f,0x5c4b42);FX(b,0,e*.18f,.35f,.52f,.04f,.26f,0x6e5c4e);for(int t=-1;t<=1;t+=2)FX(b,e*.20f,t*.16f,.07f,.13f,.075f,.13f,0x333c3b);}break;
    case ENV_OBJ_BROKEN_GLASS:if(o->p1.stableId&&o->state){for(int j=0;j<4;j++)FX(b,.22f+j*.031f,.19f+.02f*(j&1),.016f,.034f,.021f,.014f,0x758783);break;}for(int j=0;j<(close?11:5);j++){float a=j*2.4f,r=.07f+.023f*j;FX(b,r*cosf(a),r*sinf(a),.014f,.037f+(j%3)*.018f,.027f,.013f,j%3?0x789793:0xa9b7bb);}break;
    case ENV_OBJ_PUDDLE:if(o->p1.stableId&&o->sway>.02f){float r=.10f+(1.f-fminf(o->sway,1.f))*.22f;
        for(int j=0;j<8;j++){float a=j*.7854f;FX(b,r*cosf(a),r*sinf(a),.015f,.044f,.033f,.008f,0x748989);}}
        for(int j=0;j<5;j++){float a=j*1.3f;FX(b,.14f*cosf(a),.12f*sinf(a),.007f,.21f,.17f,.010f,j%2?0x3a484c:0x334144);}break;
    case ENV_OBJ_BIO_MEMBRANE:if(o->p1.stableId&&o->state){for(int j=0;j<5;j++){float a=j*1.257f;
        FX(b,.20f*cosf(a),.15f*sinf(a),.019f,.09f,.051f,.026f,0x593b39);}break;}for(int j=0;j<9;j++){float a=j*.69813f,stretch=o->p1.auxTime>0?.52f:1.f;FX(b,.15f*stretch*cosf(a),.12f*stretch*sinf(a),.04f+.018f*sinf(clock*3.f+j),.16f,.14f,.06f+.02f*o->sway,j%2?0x763d3f:0x513034);}break;
    default:break;
    }
}

#undef FX
#undef FXL
#endif
