/* Operator mesh source. +X faces forward, +Y across the shoulders.
   A pose has no dependency on the local player or the simulation clock. */
#ifndef FIELD_OPERATOR7_H
#define FIELD_OPERATOR7_H
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
typedef struct {float x,y,z;} OpPoint7;
typedef void (*OpFace7)(void*,OpPoint7,OpPoint7,OpPoint7,unsigned);
typedef struct {OpFace7 emit;void *user;} OpMesh7;
static OpPoint7 opCross7(OpPoint7 a,OpPoint7 b){
    return (OpPoint7){a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
static OpPoint7 opUnit7(OpPoint7 a){
    float l=sqrtf(a.x*a.x+a.y*a.y+a.z*a.z)+1e-9f;
    return (OpPoint7){a.x/l,a.y/l,a.z/l};
}
/* Two elliptical sections plus caps. Flat shading retains the game's
   faceted silhouettes while allowing fittings to follow bent limbs. */
static void opBand7(OpMesh7 m,OpPoint7 a,OpPoint7 b,float r,float t,float wide,int sides,unsigned color){
    OpPoint7 d=opUnit7((OpPoint7){b.x-a.x,b.y-a.y,b.z-a.z});
    OpPoint7 ref=fabsf(d.y)<.91f?(OpPoint7){0,1,0}:(OpPoint7){0,0,1};
    OpPoint7 u=opUnit7(opCross7(ref,d)),v=opCross7(d,u),last=a,top=b;
    for(int k=0;k<=sides;k++){
        float ang=6.28318531f*(k+.5f)/sides,c=cosf(ang),s=sinf(ang)*wide;
        OpPoint7 n={u.x*c+v.x*s,u.y*c+v.y*s,u.z*c+v.z*s};
        OpPoint7 p={a.x+n.x*r,a.y+n.y*r,a.z+n.z*r},q={b.x+n.x*t,b.y+n.y*t,b.z+n.z*t};
        if(k){
            m.emit(m.user,last,p,q,color);m.emit(m.user,last,q,top,color);
            m.emit(m.user,a,p,last,color);m.emit(m.user,b,top,q,color);
        }
        top=q;last=p;
    }
}
static void operatorMesh7(OpMesh7 m,int role,float phase,float stride){
    if((unsigned)role>3)return;
    static const unsigned cloth[]={0x415958,0x344957,0x544964,0x303f49};
    static const unsigned high[]={0x79988a,0xd99247,0xb19ab9,0x6b8188};
    static const unsigned trim[]={0xace1c7,0xffcd7c,0xd4bce9,0xffb44d};
    unsigned coat=cloth[role],hem=high[role],stripe=trim[role];
    unsigned black=0x191f25,boot=0x302a29,iron=0x899292,skin=role==1?0x9b7058:0xc89b80;
    float chest=role==3?.119f:role==2?.089f:.101f,breath=sinf(phase)*.004f;
    float h=.787f+breath,sh=chest*1.29f;
#define P(X,Y,Z) ((OpPoint7){(X),(Y),(Z)})
#define R(X,Y,Z,H,A,B,W,C) opBand7(m,P(X,Y,Z),P(X,Y,(Z)+(H)),A,B,W,12,C)
#define B(A,D,R1,R2,C) opBand7(m,A,D,R1,R2,1,8,C)
    /* Coat, webbing, buckle, back harness and collar. */
    R(0,0,.41f,.11f,.079f,.068f,1.45f,coat);
    R(0,0,.5f,.158f+breath,.066f,chest,1.36f,coat);
    R(0,0,.658f+breath,.054f,chest,.065f,1.37f,coat);
    R(0,0,.466f,.044f,.087f,.086f,1.42f,boot);
    R(.087f,0,.47f,.032f,.012f,.012f,2.1f,iron);
    R(-.095f,0,.52f,.151f,.048f,.057f,1.76f,black);
    R(-.097f,0,.666f,.024f,.06f,.048f,1.72f,hem);
    R(.002f,0,h-.112f,.074f,.057f,.047f,1.12f,black);
    for(int side=-1;side<=1;side+=2){
        float s=(float)side,step=s*stride;
        OpPoint7 knee=P(.016f+step*.087f,s*.076f,.235f+fabsf(step)*.019f);
        OpPoint7 ankle=P(step*.18f-s*.025f,s*.092f,.064f+fmaxf(0,step)*.025f);
        B(P(0,s*.059f,.44f),knee,.064f,.047f,role==2?0x352e40:0x30393c);
        B(knee,ankle,.046f,.031f,coat);
        R(knee.x+.033f,knee.y,knee.z-.035f,.077f,.024f,.027f,1.49f,role==3?iron:black);
        R(ankle.x,ankle.y,ankle.z-.023f,.118f,.042f,.045f,1,boot);
        R(ankle.x,ankle.y,ankle.z+.062f,.014f,.047f,.047f,1,hem);
        R(ankle.x+.023f,ankle.y,ankle.z-.061f,.018f,.074f,.074f,.56f,black);
        R(ankle.x+.023f,ankle.y,ankle.z-.043f,.039f,.073f,.057f,.56f,boot);
        OpPoint7 shoulder=P(0,s*sh,.66f+breath),elbow=P(-.018f-step*.098f,s*(sh+.043f),.519f);
        OpPoint7 fist=P(.063f-step*.156f,s*(sh+.033f),.385f+.017f*s);
        B(shoulder,elbow,.052f,.037f,coat);
        B(elbow,fist,.042f,.028f,role==1?hem:coat);
        R(0,s*sh,.623f+breath,.077f,.055f,.038f,1.06f,role==3?iron:hem);
        R(.002f,s*sh,.636f+breath,.012f,.056f,.055f,1.04f,stripe);
        R(fist.x,fist.y,fist.z-.039f,.074f,.024f,.036f,.93f,black);
        B(P(fist.x+.02f,fist.y-s*.015f,fist.z+.003f),P(fist.x+.033f,fist.y-s*.019f,fist.z-.025f),.011f,.008f,boot);
        if(side>0)R(fist.x-.014f+.009f*step,fist.y,fist.z+.032f,.022f,.038f,.038f,1.05f,iron);
        B(P(.055f,s*.085f,.691f+breath),P(.08f,s*.058f,.506f),.013f,.01f,black);
        R(.064f,s*.069f,.435f,.069f,.028f,.028f,1.22f,role==1?0x895134:0x3d3833);
        R(.065f,s*.07f,.487f,.013f,.03f,.03f,1.24f,hem);
    }
    /* Faceted face, temples and dark eye sockets under the brow. */
    R(.01f,0,h-.056f,.038f,.043f,.064f,.93f,skin);
    R(.01f,0,h-.018f,.074f,.064f,.065f,.95f,skin);
    R(0,0,h+.038f,.045f,.071f,.046f,.96f,black);
    for(int s=-1;s<=1;s+=2){
        R(.07f,s*.024f,h+.008f,.01f,.006f,.007f,2.2f,black);
        R(.069f,s*.025f,h+.025f,.007f,.006f,.007f,2.8f,boot);
        R(.008f,s*.058f,h-.009f,.031f,.014f,.013f,.72f,skin);
    }
    R(.074f,0,h-.009f,.031f,.011f,.003f,.87f,skin);
    R(.07f,0,h-.026f,.004f,.004f,.004f,3.3f,0x633e38);
    if(role==0){
        /* Waxed hood, cloth respirator, trail bedroll. */
        R(-.031f,0,h-.077f,.134f,.079f,.087f,1.06f,coat);
        R(-.012f,0,h+.047f,.055f,.094f,.049f,.96f,coat);
        R(.007f,0,h+.036f,.015f,.084f,.083f,1,hem);
        R(.038f,0,h-.072f,.067f,.055f,.054f,1.11f,0x2c3e3b);
        for(int i=0;i<3;i++)R(.047f,0,h-.051f+i*.012f,.005f,.05f,.05f,.93f,hem);
        B(P(-.121f,-.137f,.695f),P(-.121f,.137f,.695f),.037f,.037f,0x84735a);
        B(P(.062f,-.084f,.674f),P(.091f,.066f,.503f),.016f,.014f,0x896446);
    }else if(role==1){
        /* Industrial helmet with lamp, work apron, cylinders and tool roll. */
        R(.009f,0,h+.033f,.015f,.097f,.095f,.95f,0x9c5c2d);
        R(-.003f,0,h+.047f,.046f,.083f,.055f,.98f,hem);
        R(-.003f,0,h+.09f,.01f,.058f,.048f,1,hem);
        B(P(.059f,0,h+.062f),P(.097f,0,h+.062f),.022f,.023f,black);
        B(P(.097f,0,h+.062f),P(.1f,0,h+.062f),.016f,.016f,stripe);
        R(.061f,0,.537f,.097f,.045f,.048f,1.63f,0x8f5f40);
        for(int s=-1;s<=1;s+=2){
            R(-.14f,s*.046f,.461f,.224f,.038f,.038f,1,iron);
            R(-.14f,s*.046f,.672f,.034f,.038f,.017f,1,hem);
            R(-.14f,s*.046f,.58f,.03f,.041f,.041f,1,boot);
        }
        B(P(.055f,-.124f,.323f),P(.018f,-.118f,.546f),.012f,.01f,iron);
        B(P(-.012f,-.118f,.547f),P(.051f,-.118f,.547f),.02f,.02f,iron);
    }else if(role==2){
        /* Archivist: bob, brass spectacles, wrap, satchel and document tube. */
        R(-.033f,0,h-.115f,.172f,.071f,.081f,1.09f,0x292432);
        for(int s=-1;s<=1;s+=2){
            R(.012f,s*.061f,h-.093f,.139f,.024f,.022f,.89f,0x322b3d);
            B(P(.067f,s*.026f,h+.012f),P(.08f,s*.026f,h+.012f),.024f,.024f,0xbaa485);
            B(P(.08f,s*.026f,h+.012f),P(.082f,s*.026f,h+.012f),.019f,.019f,0x334253);
            R(.082f,s*.028f,h+.018f,.005f,.003f,.004f,2,stripe);
        }
        R(.012f,0,h-.097f,.043f,.088f,.074f,1.16f,hem);
        R(0,0,.315f,.154f,.092f,.074f,1.64f,coat);
        B(P(.055f,.087f,.694f),P(.101f,0,.588f),.013f,.012f,0x957156);
        B(P(.101f,0,.588f),P(.059f,-.118f,.444f),.012f,.014f,0x957156);
        R(.038f,-.117f,.368f,.107f,.062f,.066f,.61f,0x724a39);
        B(P(-.14f,-.089f,.38f),P(-.126f,.121f,.774f),.032f,.032f,0x886d59);
        R(-.127f,.116f,.749f,.032f,.036f,.036f,1,0xceab72);
    }else{
        /* Quarantine guard: ballistic visor, chest plates and filter pair. */
        R(0,0,h-.033f,.097f,.079f,.086f,1.02f,black);
        R(0,0,h+.044f,.054f,.092f,.058f,1.02f,coat);
        R(.02f,0,h-.003f,.045f,.079f,.081f,1.05f,0xad632f);
        R(.023f,0,h+.023f,.011f,.082f,.082f,1.04f,stripe);
        R(.037f,0,h-.067f,.061f,.064f,.058f,.99f,black);
        for(int s=-1;s<=1;s+=2)B(P(.07f,s*.043f,h-.039f),P(.1f,s*.052f,h-.039f),.022f,.021f,iron);
        for(int j=0;j<4;j++)R(.073f+j*.005f,0,.507f+j*.042f,.038f,.045f,.044f,2.38f,hem);
        B(P(.14f,-.043f,.632f),P(.14f,.043f,.632f),.009f,.009f,stripe);
        B(P(-.103f,-.09f,.683f),P(-.107f,-.1f,.84f),.007f,.004f,black);
    }
#undef R
#undef B
#undef P
}
#endif
