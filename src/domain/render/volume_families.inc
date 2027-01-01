/* Six spatial languages plus the surviving copper boiler hall (family 5).
 * The shape catalogue is visual: local wall depth stays within the original
 * solid border lip, trusses and pendants stay above headroom, inlays are flush.
 * No object registrations, doors, emissive interactables or new collision. */
typedef struct{V3 origin;float dx,dy;} FamilyWall3;
static V3 fw3(FamilyWall3 f,float u,float z,float intoRoom){
    return v3(f.origin.x+f.dx*u-f.dy*intoRoom,f.origin.y+f.dy*u+f.dx*intoRoom,z);
}
/* Wall ribbon with a projecting top lip. Both ends are moored in solid wall. */
static void mould3(FamilyWall3 f,float u,float z,float U,float Z,float width,float raised,unsigned ink){
    float dx=U-u,dz=Z-z,k=width*.5f/sqrtf(fmaxf(.000001f,dx*dx+dz*dz));
    float ox=-dz*k,oz=dx*k;
    V3 a=fw3(f,u+ox,z+oz,raised),b=fw3(f,U+ox,Z+oz,raised);
    V3 c=fw3(f,U-ox,Z-oz,raised),d=fw3(f,u-ox,z-oz,raised);
    quad3(a,b,c,d,ink,VOL_SOLID);
    quad3(fw3(f,u+ox,z+oz,0),fw3(f,U+ox,Z+oz,0),b,a,mixPaint3(ink,0xdcd5bd,16),VOL_SOLID);
    quad3(d,c,fw3(f,U-ox,Z-oz,0),fw3(f,u-ox,z-oz,0),mixPaint3(ink,0x141317,35),VOL_SOLID);
}
/* Fixed to the fixture, not to draw order. Never touch simulation RNG.
   A damaged fitting can spit a short shower but cannot flash the screen. */
#include "environment_facility_p1.h"
static unsigned fittingSeed3(V3 p){
    unsigned n=(unsigned)(p.x*19)*73856093u^(unsigned)(p.y*19)*19349663u^
               (unsigned)(p.z*23)*83492791u^((unsigned)themeId+17u)*2654435761u;
    n^=n>>16;n*=0x7feb352du;return n^(n>>15);
}
/* Pick distinct pools, nearest first. Thrown lights have priority and
   can replace these during effects3. Avoid leaking across closed walls. */
static void poolLamp7(V3 p,float gain){
    if(air.phase || portalPreview3 || gain<=.05f)return;
    if(gallery3 && VHDeck((int)p.x,(int)p.y)!=VHDeck((int)posX,(int)posY))return;
    float d=Dist2(posX,posY,p.x,p.y);
    if(d>=49.f || fabsf(VerticalHeight(p.x,p.y)-VerticalHeight(posX,posY))>.45f)return;
    float score=d+fmaxf(0.f,-((p.x-posX)*dirX+(p.y-posY)*dirY))*2.f;
    int pick=-1;
    for(int i=0;i<2;i++){
        float *a=camera3.light[i];
        if(a[3]<=0){pick=i;break;}
        if(Dist2(a[0],a[1],p.x,p.y)<.64f)return;
        float other=Dist2(a[0],a[1],posX,posY)+2.f*fmaxf(0.f,-((a[0]-posX)*dirX+(a[1]-posY)*dirY));
        if(other>score){pick=i;score=other;}
    }
    if(pick<0||!HasLOS(posX,posY,p.x,p.y))return;
    float *a=camera3.light[pick];a[0]=p.x;a[1]=p.y;
    a[2]=VerticalHeight(p.x,p.y)+fminf(1.f,p.z*.72f);
    a[3]=gain*fminf(1.f,(49.f-d)/16.f);
}
static unsigned fixture3(V3 p,unsigned ink,int *mat){
    unsigned id=fittingSeed3(p);
    int kind=(int)(id%8u);
    float d2=Dist2(posX,posY,p.x,p.y);
    float tick=clock3+(float)((id>>8)&1023)*.137f;
    float eclipse=Pred256EclipseLampMul(p.x,p.y,id);
    if(EnvP1FloorActive())eclipse*=EnvLampFeed7(p.x,p.y);
    else eclipse*=Env256PermanentNightLampMul(p.x,p.y,id);
    if(grid257.count && CircuitLight(p.x,p.y)<0)eclipse*=.12f;
    if(EnvP1FloorActive() && eclipse<.07f){*mat=VOL_SOLID;return 0x292725;}
    if(kind<6 && eclipse>.07f){
        float dip=kind>=4 && vignetteOn?fmaxf(0,1-fabsf(fmodf(tick,3.6f+.23f*((id>>18)&15))-.44f)*2.4f):0;
        poolLamp7(p,.63f*eclipse*(1.f-.81f*dip*dip));
    }
    /* Scope is only ambient lenses: no interaction/status/material ID change
       outside the rendered fitting and no underlying power-switch mutation. */
    if(kind<6 && eclipse<.07f){*mat=VOL_SOLID;return 0x292725;}
    if(kind<6 && eclipse<1.0f)ink=mixPaint3(ink,0x292725,(int)(100*(1-eclipse)));
    if(kind<4)return ink;
    if(kind<6){
        if(!vignetteOn)return mixPaint3(ink,0x262320,25);
        float cycle=3.6f+.23f*((id>>18)&15);
        float phase=fmodf(tick,cycle);
        float dip=fmaxf(0,1-fabsf(phase-.44f)*2.4f);
        return mixPaint3(ink,0x211f1b,(int)(81*dip*dip));
    }
    *mat=VOL_SOLID;
    if(vignetteOn && kind==7 && d2<22.f && eclipse>.8f){
        float t=fmodf(tick,4.8f+.47f*((id>>14)&7));
        if(t<.41f){
            for(int j=0;j<5;j++){
                float a=t-.022f*j;
                if(a<0||a>.29f)continue;
                float theta=j*2.4f+(id&31);
                V3 dir=v3(.48f*cosf(theta),.48f*sinf(theta),-.24f-.06f*j);
                V3 q=plus3(p,times3(dir,a));q.z-=2.3f*a*a;
                V3 tail=minus3(q,times3(dir,.022f));tail.z+=.099f*a;
                bar3(q,tail,.004f,.001f,a<.095f?0xffdc99:0xb55924,VOL_LAMP,3);
            }
        }
    }
    return 0x373332;
}
static void wallLens3(FamilyWall3 f,float u,float z,float w,float h,float d,unsigned c,int mat){
    if(mat==VOL_LAMP)c=fixture3(fw3(f,u,z,d+.012f),c,&mat);
    quad3(fw3(f,u-w,z-h,d),fw3(f,u+w,z-h,d),fw3(f,u+w,z+h,d),fw3(f,u-w,z+h,d),c,mat);
}
static void beamPiece3(V3 a,V3 b,float radius,V3 side,unsigned col){
    V3 w=times3(side,radius),drop=v3(0,0,-radius*.66f);
    V3 p=plus3(a,w),P=plus3(b,w),q=minus3(a,w),Q=minus3(b,w);
    quad3(plus3(p,drop),plus3(P,drop),plus3(Q,drop),plus3(q,drop),col,VOL_SOLID);
    quad3(p,P,plus3(P,drop),plus3(p,drop),mixPaint3(col,0xc6c4b8,12),VOL_SOLID);
    quad3(plus3(q,drop),plus3(Q,drop),Q,q,mixPaint3(col,0x1c1821,24),VOL_SOLID);
}
static void archBand3(V3 a,V3 b,float radius,V3 side,unsigned col){
    V3 span=minus3(b,a);
    unsigned id=fittingSeed3(plus3(a,times3(span,.5f)));
    unsigned state=id%10u;
    if(state<5){beamPiece3(a,b,radius,side,col);return;}
    if(state==5){
        /* Empty beam sockets and their rusted fastening plates. */
        beamPiece3(a,plus3(a,times3(span,.08f)),radius,side,0x3f3931);
        beamPiece3(minus3(b,times3(span,.08f)),b,radius,side,0x3f3931);
        return;
    }
    V3 l=plus3(a,times3(span,.43f)),r=plus3(a,times3(span,.65f));
    if(state<=7){
        l.z-=.058f;r.z-=.012f;
        for(int k=-1;k<=1;k+=2){
            V3 p=plus3(l,times3(side,k*radius*.46f));
            bar3(p,plus3(plus3(p,times3(span,k>0?.09f:.15f)),v3(0,0,-.035f)),
                 .014f,.002f,0x927554,VOL_SOLID,4);
        }
    }else{
        /* Anchors stay attached while the loose splice sags and settles. */
        float shift=vignetteOn?.026f*sinf(clock3*1.65f+(id&127)):0;
        l.z-=.136f+shift;r.z-=.082f+shift*.35f;
        beamPiece3(l,r,radius*.56f,side,0x453934);
        limb3(plus3(a,times3(span,.43f)),l,.006f,.006f,0x716658);
    }
    beamPiece3(a,l,radius,side,col);beamPiece3(r,b,radius,side,col);
}
static void familyWall3(int t,V3 a,V3 b,float roof,int xx,int yy,int side){
    FamilyWall3 f={a,b.x-a.x,b.y-a.y};
    const int bay=((side&1)?xx:yy);
    if(t==0){ /* ashlar vault: stepped imposts and ashlar arch springers */
        if((bay&1)==0){
            mould3(f,.48f,.08f,.48f,1.04f,.135f,.058f,0x786e5e);
            mould3(f,.32f,1.03f,.65f,1.03f,.078f,.095f,0x897d68);
            mould3(f,.48f,1.08f,.14f,roof-.013f,.088f,.062f,0x857865);
            mould3(f,.48f,1.08f,.87f,roof-.013f,.088f,.062f,0x857865);
            if((bay&3)==0){wallLens3(f,.48f,.84f,.050f,.116f,.065f,0x413b31,VOL_SOLID);wallLens3(f,.48f,.84f,.021f,.073f,.069f,0x9c8051,VOL_LAMP);}
        }
    }else if(t==1){ /* pressed diagonal bulkhead and triangular angle plates */
        mould3(f,.12f,.18f,.12f,roof-.10f,.055f,.036f,0x78838a);
        mould3(f,.16f,(bay&1)?.25f:1.26f,.83f,(bay&1)?1.26f:.25f,.060f,.032f,0x586b72);
        wallLens3(f,.13f,.19f,.089f,.048f,.042f,0x596570,VOL_SOLID);
    }else if(t==2){ /* timber-lined gallery with a continuous chair rail and pegged muntins */
        mould3(f,0,.54f,1,.54f,.074f,.045f,0x76523a);
        if(!(bay&1)){mould3(f,.18f,.12f,.18f,roof-.06f,.081f,.052f,0x5d3e2d);
            mould3(f,.18f,1.10f,.53f,roof-.098f,.063f,.049f,0x856243);
            if((bay&3)==0){wallLens3(f,.62f,.91f,.044f,.113f,.021f,0x514130,VOL_SOLID);wallLens3(f,.62f,.94f,.021f,.068f,.029f,0xba915a,VOL_LAMP);}
        }
    }else if(t==3){ /* ward: continuous matte buffer rail and capped ceramic cove */
        mould3(f,0,.51f,1,.51f,.083f,.043f,0x58665a);
        mould3(f,.07f,.51f,.07f,.54f,.030f,.047f,0x9caa98);
        if((bay&3)==1)wallLens3(f,.5f,1.18f,.20f,.019f,.004f,0xa6b6a2,VOL_LAMP);
    }else if(t==4){ /* reefer: finned vertical heat exchanger, iced-over mounting plate */
        if((bay&1)==0){
            wallLens3(f,.50f,.72f,.342f,.33f,.008f,0x294859,VOL_SOLID);
            for(int j=0;j<6;j++){float u=.20f+.119f*j;
                mould3(f,u,.42f,u,1.035f,.041f,.068f,((j&1)?0x9aadae:0x809aa1));
            }
            wallLens3(f,.50f,1.058f,.33f,.017f,.04f,0x718b9a,VOL_SOLID);
        }
    }else if(t==6){ /* asymmetric carapace folds continue up from the membrane */
        float u=(bay&1)?.30f:.65f,d=(bay&1)?.23f:-.20f;
        mould3(f,u-d*.42f,.10f,u,.47f,.135f,.055f,0x694138);
        mould3(f,u,.47f,u+d,1.04f,.088f,.075f,0x925845);
        mould3(f,u+d,1.04f,u+d*.48f,roof-.01f,.058f,.056f,0x75443e);
        mould3(f,u,.47f,u-d*.73f,.78f,.042f,.031f,0x7e4940);
    }
}
static void ceilingLight3(float x,float y,float z,float w,float h,unsigned ink){
    int mat=VOL_LAMP;ink=fixture3(v3(x,y,z-.008f),ink,&mat);
    quad3(v3(x-w,y-h,z),v3(x-w,y+h,z),v3(x+w,y+h,z),v3(x+w,y-h,z),ink,mat);
}
static void iceTooth3(float x,float y,float z,float h,float w){
    V3 a=v3(x-w,y-w*.38f,z),b=v3(x+w,y-w*.50f,z),c=v3(x-w*.26f,y+w,z),tip=v3(x+w*.23f,y+w*.12f,z-h);
    quad3(a,b,tip,a,0x789aa6,VOL_SOLID);quad3(b,c,tip,b,0x536f82,VOL_SOLID);
    quad3(c,a,tip,c,0x99b2ba,VOL_SOLID);
}
static void familySpan3(int t,int x,int y,float r,unsigned seed,int walls,int wet){
    float X=x+.5f,Y=y+.5f;V3 sx=v3(1,0,0),sy=v3(0,1,0);
    if((t==1||t==3||t==4)&&seed%5u==2)
        archBand3(v3(x,y+.13f,r-.06f),v3(x+1,y+.13f,r-.06f),.044f,sy,0x545354);
    if(!air.phase && EnvP1FloorActive() && seed%13u==1 && !wet){
        /* Suspended diffuser. The fitting and its pool sample the same feed. */
        float gain=EnvLampFeed7(X,Y)*Pred256EclipseLampMul(X,Y,seed);
        block3(X,Y,r-.123f,.52f,.144f,.053f,0x302e2c);
        quad3(v3(X-.218f,Y-.05f,r-.151f),v3(X-.218f,Y+.05f,r-.151f),
            v3(X+.218f,Y+.05f,r-.151f),v3(X+.218f,Y-.05f,r-.151f),
            gain>.12f?0xffdda3:0x322f2b,gain>.12f?VOL_LAMP:VOL_SOLID);
        poolLamp7(v3(X,Y,r-.15f),.81f*gain);
    }
    if(t==0){ /* paired vault ribs spring into the transverse course */
        if(!(x&1)){V3 l=v3(X,y,r-.105f),m=v3(X,Y,r-.025f),h=v3(X,y+1,r-.105f);
            archBand3(l,m,.067f,sx,0x8a806c);archBand3(m,h,.067f,sx,0x837a69);}
    }else if(t==1){ /* alternating steel ventilation trays on a gridded soffit */
        if((x+y)%3==0){
            block3(X,Y,r-.035f,.66f,.43f,.046f,0x364750);
            for(int j=0;j<4;j++)block3(X,Y-.15f+j*.10f,r-.067f,.58f,.030f,.041f,0x748087);
            if(seed%3==0)ceilingLight3(X+.30f,Y,r-.062f,.013f,.15f,0x9ab1b6);
        }
    }else if(t==2){ /* squared beam ends with a long cross member and lighter laths */
        if(!(x&1))archBand3(v3(X,y,r-.075f),v3(X,y+1,r-.075f),.080f,sx,0x6b4931);
        if(!(y&1))archBand3(v3(x,Y,r-.016f),v3(x+1,Y,r-.016f),.034f,sy,0x85633f);
    }else if(t==3){ /* ceiling rafts alternate unlit acoustic tiles and square diffuse lamps */
        if((x+2*y)%4==0){block3(X,Y,r-.025f,.56f,.56f,.038f,0x7f897e);
            ceilingLight3(X,Y,r-.048f,.22f,.22f,0xb5c1ac);}
    }else if(t==4){
        if(walls && ((x+y)&1)==0){float u=.27f+(seed%13)*.032f;
            for(int j=0;j<3;j++)iceTooth3(x+u+j*.1f,y+.39f+j*.08f,r,.105f+.055f*((j+x)%3),.063f-.009f*j);
        }
        if((x+2*y)%5==0)ceilingLight3(X,Y,r-.008f,.036f,.28f,0x92b8c3);
    }else if(t==6){ /* crisscrossing ribs fan to a recessed, lobed boss. */
        if(((x+y)&1)==0){
            V3 a=v3(x,y+.04f,r-.052f),b=v3(x+.36f,y+.44f,r-.119f),c=v3(x+1,y+.91f,r-.040f);
            archBand3(a,b,.055f,sx,0x63443d);archBand3(b,c,.061f,sx,0x825243);
            if(seed%3==0){archBand3(b,v3(x+.12f,y+.89f,r-.028f),.036f,sy,0x925e4c);
                ceilingLight3(x+.36f,y+.44f,r-.153f,.016f,.027f,0x9b6754);}
        }
    }
    /* The event's own flood marking is untouched. Family textures remain
       readable without replacing the flood by permanent puddles. */
    (void)wet;
}

/* Family airborne dust/steam adds modest depth separation, not a gameplay
 * light. Never substitute this for LOS/torch masking, story, weather or mind FX. */
static void familyAir3(VolView *view,int family){
    static const unsigned fog[7]={0x110f0d,0x0d1115,0x180f0e,0x101811,0x101b25,0x1d120d,0x1c0d0e};
    static const float density[7]={.051f,.058f,.054f,.046f,.081f,.061f,.073f};
    if((unsigned)family>=7)return;
    unsigned rgb=fog[family];view->haze[0]=(float)((rgb>>16)&255)/255;
    view->haze[1]=(float)((rgb>>8)&255)/255;view->haze[2]=(float)(rgb&255)/255;
    view->haze[3]=density[family];
}
