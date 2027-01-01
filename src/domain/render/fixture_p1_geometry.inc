#include "environment_facility_p1.h"
/* Geometry is intentionally backend-independent. Renderer consumes actual
 * state and distance; it never rolls loot or advances a timer. */
static inline void Fixture260Speaker(FixtureEmitBox emit,void *ctx,FixtureBasis b,int ringing){
    FX(b,0,0,.99f,.36f,.20f,.30f,0x424947);
    for(int i=0;i<3;i++)FX(b,0,.08f+i*.04f,.99f,.25f+i*.055f,.045f,.14f+i*.035f,i&1?0x958e78:0x555951);
    FX(b,0,.185f,.99f,.25f,.018f,.16f,0x262c2a);
    FXL(b,-.094f,.202f,1.075f,.036f,.018f,.027f,ringing?0xffb455:0x8f8067);
}
/* A mounted freight slot is still the same searchable gameplay container, but
 * its frame is the wagon deck, not the floor or a stale furniture anchor.
 * No mounting lookup is necessary on a legacy floor. */
static inline const EnvWorldObject *Fixture260CartForSlot(int slot){
    if(slot<0 || !EnvP1FloorActive())return NULL;
    for(int i=0,n=Env256WorldObjectCount();i<n;i++){
        const EnvWorldObject *o=Env256WorldObjectAt(i);
        if(o&&o->active&&o->kind==ENV_OBJ_MINE_CART&&o->cart.mode&&o->cart.variant==1&&o->cart.cargoSlot==slot)return o;
    }
    return NULL;
}
static inline void Fixture260FreightBox(FixtureEmitBox emit,void*ctx,const EnvWorldObject*o,int opened,int detailed){
    FixtureBasis b={o->x,o->y,o->dirX,o->dirY};
    /* .445 m socket at centre; floor of well touches the bed at .295 m. */
    const unsigned wood=0x977c58,edge=0x66695b,ink=0x433c32;
    FX(b,0,0,.309f,.437f,.49f,.028f,ink);
    for(int i=-1;i<=1;i+=2){
        FX(b,i*.207f,0,.445f,.029f,.49f,.282f,wood);
        FX(b,0,i*.232f,.445f,.412f,.031f,.282f,wood);
        if(detailed)FX(b,i*.209f,.232f,.445f,.035f,.042f,.292f,edge);
    }
    if(opened){
        FX(b,0,-.229f,.688f,.445f,.043f,.211f,wood);
    }else{
        FX(b,0,0,.588f,.445f,.49f,.036f,wood);
        for(int i=-1;i<=1;i+=2)FX(b,i*.132f,0,.610f,.033f,.49f,.013f,edge);
    }
    if(detailed)FX(b,0,.257f,.501f,.099f,.018f,.039f,ink);
}
static inline int Fixture260Body(FixtureEmitBox emit,void *ctx,FixtureBasis b,const EnvWorldObject *o,int detailed,float t){
    const unsigned steel=0x626f6b,rim=0x868b7e,dark=0x303936,brass=0xb29662;
    if(o->kind==ENV_OBJ_MINE_CART&&o->cart.mode){
        FixtureBasis tr=b;tr.x=o->cart.ax;tr.y=o->cart.ay;
        float length=o->cart.length;
        for(int s=-1;s<=1;s+=2){
            FX(tr,s*.23f,length*.5f,.033f,.035f,length+.8f,.047f,rim);
            FX(tr,0,(s<0?-.64f:length+.64f),.095f,.60f,.10f,.18f,dark);
        }
        for(int i=0;i<=(int)(length*2)+1;i++)FX(tr,0,-.25f+i*.5f,.012f,.62f,.08f,.024f,0x645343);
        FX(b,0,0,.142f,.60f,.79f,.065f,dark);
        FX(b,0,0,.24f,.58f,.72f,.095f,0x675848);
        for(int s=-1;s<=1;s+=2){
            FX(b,s*.272f,0,.363f,.044f,.73f,.20f,steel);
            FX(b,s*.289f,0,.484f,.050f,.77f,.037f,rim);
            FX(b,0,s*.337f,.37f,.54f,.045f,.23f,0x574e45);
            FX(b,0,s*.455f,.365f,.43f,.050f,.049f,brass);
            for(int f=-1;f<=1;f+=2){
                FX(b,s*.193f,f*.40f,.354f,.032f,.105f,.061f,dark);
                FX(b,s*.244f,f*.25f,.102f,.061f,.173f,.163f,0x333a37);
                FX(b,s*.215f,f*.25f,.032f,.10f,.18f,.016f,0x2e302c);
                if(detailed){
                    float ang=o->cart.wheel/.09f;
                    FX(b,s*.284f,f*.25f,.106f,.026f,.062f,.062f,rim);
                    FX(b,s*.303f,f*.25f+.052f*cosf(ang),.106f+.052f*sinf(ang),.012f,.024f,.024f,brass);
                    FX(b,s*.303f,f*.291f,.445f,.010f,.021f,.021f,brass);
                }
            }
        }
        if(o->cart.variant==1){
            /* An actual manifest slot draws its own container. Only render
               the bolt-down cradle; a spent slot must not invent a new crate. */
            for(int s=-1;s<=1;s+=2){FX(b,0,s*.18f,.298f,.46f,.052f,.025f,brass);
                FX(b,s*.231f,.02f,.356f,.037f,.46f,.128f,steel);
                FX(b,s*.231f,-.21f,.433f,.058f,.068f,.033f,brass);}
            FixtureBasis mount=b;float mz;
            if(o->cart.cargoSlot<0 && Cart260CargoSocket(&o->cart,o->x,o->y,&mount.x,&mount.y,&mz)){
            FX(mount,0,0,mz,.42f,.52f,.29f,0x826849);
            for(int s=-1;s<=1;s+=2){FX(mount,0,s*.159f,mz+.151f,.44f,.048f,.023f,brass);FX(mount,s*.236f,0,mz+.012f,.026f,.13f,.142f,steel);}
            }
        }else if(o->cart.variant==2){
            for(int i=0;i<3;i++)FX(b,-.20f+i*.13f,.12f-i*.026f,.46f+i*.044f,.135f,.42f,.047f,0x806655);
        }
        if(detailed){
            FX(b,.305f,-.06f,.375f,.015f,.15f,.082f,0x40423b);
            for(unsigned i=0;i<3;i++)if(((o->p1.stableId%7u+1u)>>i)&1u)FX(b,.316f,-.103f+i*.041f,.374f,.008f,.014f,.045f,0xa7ab90);
        }
        return 1;
    }
    /* The navigation slab uses dir as its width axis, not its face normal.
       A real open shortcut must not keep an opaque back wall behind the frame. */
    if(o->p1.stableId&&o->kind==ENV_OBJ_ACCESS_DOOR&&o->p1.variant==0){
        b=(FixtureBasis){o->x,o->y,o->dirY,-o->dirX};
        for(int s=-1;s<=1;s+=2)FX(b,s*.45f,0,.50f,.075f,.12f,1.f,rim);
        FX(b,0,0,1.01f,.96f,.13f,.075f,dark);
        if(!o->state){
            FX(b,0,0,.49f,.83f,.096f,.95f,steel);FX(b,.27f,.070f,.48f,.048f,.053f,.16f,brass);
            for(int j=0;j<4;j++)FX(b,0,.052f,.78f-j*.05f,.49f,.018f,.024f,dark);
        }else FX(b,-.414f,0,.48f,.050f,.10f,.93f,brass);
        return 1;
    }
    if(o->kind<ENV_OBJ_LEAK_PIPE)return 0;
    switch(o->kind){
    case ENV_OBJ_LEAK_PIPE:
        FX(b,0,0,.74f,.73f,.11f,.11f,steel);
        for(int e=-1;e<=1;e+=2){FX(b,e*.25f,0,.74f,.065f,.17f,.17f,rim);FX(b,e*.25f,-.044f,.75f,.13f,.04f,.24f,dark);}
        FX(b,-.045f,.073f,.69f,.069f,.10f,.078f,o->state?0x595454:0xa24736);
        FX(b,.12f,.015f,.85f,.035f,.045f,.17f,brass);
        FX(b,.12f,.03f,.964f,.119f,.071f,.111f,0x9ca292);
        FX(b,.137f,.069f,.976f,.039f,.012f,.017f,0x513731);
        if(o->state==1)for(int j=0;j<(detailed?7:3);j++){float f=fmodf(t*1.8f+j/(detailed?7.f:3.f),1.f);
            float dist=.16f+2.72f*f;
            if(EnvP1JetAt(o,o->x+b.fx*dist,o->y+b.fy*dist))
                FX(b,.08f*sinf(j+t*3)*f,dist,.69f-.23f*f*f,.06f+.19f*f,.12f+.15f*f,.045f+.055f*f,0xabc5c4);}
        else if(!o->state)FX(b,-.04f,.102f,.63f,.026f,.024f,.055f,0x7ea7a8);
        break;
    case ENV_OBJ_HANGING_CARGO:{
        FX(b,0,0,1.32f,.36f,.20f,.06f,dark);
        FX(b,0,0,.008f,.52f,.43f,.012f,0x363731);
        FX(b,0,-.01f,1.262f,.080f,.053f,.086f,brass);
        int up=o->state<2;
        float z=up?.90f:.39f;
        float sway=o->state==1?.055f*sinf(t*15):0;
        if(o->state==3){
            for(int k=-1;k<=1;k++)FX(b,.14f*k,.07f*k,.027f,.18f,.08f,.034f,0x665648);
            break;
        }
        for(int e=-1;e<=1;e+=2){
            if(up)FX(b,e*.20f+sway,0,1.19f,.031f,.034f,.24f,steel);
            FX(b,e*.20f+sway,0,z,.052f,.46f,.40f,brass);
        }
        if(up)FX(b,sway,0,z,.53f,.43f,.37f,0x70604b);
        else{
            b=(FixtureBasis){o->x,o->y,o->dirY,-o->dirX};
            FX(b,0,0,.38f,.86f,.52f,.70f,0x70604b);
            for(int e=-1;e<=1;e+=2)FX(b,e*.39f,0,.39f,.063f,.54f,.77f,brass);
        }
        for(int k=-1;k<=1;k++)FX(b,sway,.219f,z+k*.105f,.49f,.013f,.013f,0x433e35);
        if(o->state==1)FXL(b,0,.23f,z,.16f,.02f,.045f,0xff9448);
        break;}
    case ENV_OBJ_BROADCAST:
        FX(b,0,0,.78f,.37f,.12f,.40f,dark);
        FX(b,-.048f,.076f,.82f,.19f,.034f,.15f,0x9aab93);
        for(int i=0;i<4;i++)FX(b,-.115f+i*.044f,.10f,.81f,.016f,.013f,.096f,steel);
        FX(b,.116f,.09f,.79f,.079f,.05f,.16f,0x594c43);
        FX(b,.116f,.089f,.682f,.024f,.026f,.074f,brass);
        FXL(b,-.064f,.078f,.645f,.14f,.027f,.033f,o->state==1||o->state==2?0xe4af64:0x7c908c);break;
    case ENV_OBJ_DISTRIBUTION_BOX:
        FX(b,0,0,.70f,.55f,.15f,.57f,steel);
        FX(b,0,.088f,.70f,.46f,.037f,.47f,dark);
        for(int j=0;j<3;j++){float s=(j-1)*.14f;
            FX(b,s,.13f,.69f,.095f,.05f,.13f,brass);
            FXL(b,s,.136f,.854f,.065f,.035f,.048f,o->state==1&&o->p1.choice==j?0xffe3a3:o->state>=2?0x557b6b:0x88958c);}
        for(int i=-1;i<=1;i++)FX(b,i*.11f,0,.271f,.036f,.045f,.28f,steel);
        break;
    case ENV_OBJ_EMERGENCY_LOCKER:{
        FX(b,0,-.035f,.51f,.56f,.135f,.99f,dark);
        for(int e=-1;e<=1;e+=2)FX(b,e*.255f,.082f,.505f,.053f,.20f,.97f,rim);
        FX(b,0,.070f,.33f,.47f,.22f,.039f,steel);FX(b,0,.070f,.73f,.47f,.22f,.039f,steel);
        if(!o->state){
            FX(b,0,.18f,.51f,.48f,.034f,.91f,steel);
            FX(b,.171f,.21f,.49f,.035f,.057f,.16f,brass);
            unsigned col=o->p1.variant==0?0xbfa96d:o->p1.variant==1?0x9ab0ae:0xb18486;
            FX(b,-.044f,.203f,.76f,.19f,.015f,.12f,dark);
            /* Icons differ physically even with monochrome/color-blind output. */
            if(o->p1.variant==0){for(int j=0;j<4;j++)FXL(b,-.055f+.014f*(j&1),.216f,.804f-j*.024f,.030f,.012f,.025f,0xe5bc66);}
            else if(o->p1.variant==1){FXL(b,-.04f,.216f,.75f,.073f,.012f,.054f,0x90bfcc);FXL(b,-.026f,.216f,.79f,.025f,.012f,.03f,0x90bfcc);}
            else{for(int j=-1;j<=1;j+=2)FXL(b,-.044f+j*.028f,.216f,.78f,.047f,.012f,.045f,0xd8dcce);
                FXL(b,-.044f,.216f,.747f,.055f,.012f,.036f,0xd8dcce);}
            FXL(b,.106f,.203f,.760f,.035f,.014f,.03f,col);
        }else{
            FX(b,-.247f,.303f,.5f,.035f,.31f,.89f,steel);
            if(o->state==1){FX(b,.058f,.103f,.43f,.17f,.132f,.17f,brass);FX(b,-.102f,.077f,.804f,.101f,.10f,.10f,rim);}
        }
        break;}
    case ENV_OBJ_DECAYED_PLANK:
        b=(FixtureBasis){o->x,o->y,o->dirY,-o->dirX};
        for(int j=0;j<5;j++){
            float s=(j-2)*.187f;
            if(!o->state){
                FX(b,s,(j&1?.008f:-.008f),.49f,.177f,.085f,.93f-.023f*(j%3),j&1?0x79654e:0x685540);
                if(detailed)for(int k=0;k<2;k++)FX(b,s,.056f,.27f+k*.44f,.023f,.018f,.020f,dark);
            }else{int sign=j&1?-1:1;FX(b,s,.18f*sign,.031f,.127f,.22f+.033f*(j%3),.049f,0x655543);}
        }
        if(!o->state){FX(b,0,-.052f,.25f,.95f,.031f,.072f,dark);FX(b,0,-.052f,.71f,.95f,.031f,.063f,dark);}
        break;
    default:return 0;
    }
    return 1;
}

/* Short chevron entirely inside the chosen landing cell, never an x-ray icon. */
static inline void Fixture260ShelfArrow(FixtureEmitBox emit,void *ctx,const EnvWorldObject *o,float px,float py){
    float dx=px-o->x,dy=py-o->y;
    FixtureBasis b={o->x,o->y,fabsf(dx)>.6f?(dx>0?1.f:-1.f):0,fabsf(dy)>.6f?(dy>0?1.f:-1.f):0};
    if(!(b.fx||b.fy))return;
    FX(b,0,.65f,.019f,.035f,.28f,.012f,0x9f855e);
    for(int i=-1;i<=1;i+=2)for(int j=0;j<3;j++)
        FX(b,i*(.025f+.031f*j),.82f-.036f*j,.020f,.041f,.050f,.013f,0xaf9b71);
}
static inline void Fixture260Scuff(FixtureEmitBox emit,void *ctx,const EnvWorldObject *o){
    if(o->p1.originX<1||o->p1.originY<1)return;
    FixtureBasis b={o->p1.originX,o->p1.originY,o->dirX,o->dirY};
    for(int s=-1;s<=1;s+=2)FX(b,s*.22f,0,.012f,.032f,.57f,.009f,0x685e50);
    if(o->p1.reward==5){
        FX(b,0,0,.019f,.27f,.17f,.016f,0x968367);
        for(int i=-1;i<=1;i++)FX(b,-.017f,i*.035f,.029f,.16f-.026f*(i+1),.011f,.007f,0x534d42);
    }
}
static inline void Fixture260Print(FixtureEmitBox emit,void *ctx,int i,float x,float y,float alpha){
    if(alpha<=0)return;
    unsigned v=(unsigned)(38+fminf(1,alpha)*21),c=(v<<16)|((v+7)<<8)|(v+7);
    FixtureBasis b={x,y,0,1};
    FX(b,(i&1?.035f:-.035f),0,.009f,.066f,.14f,.008f,c);
}
