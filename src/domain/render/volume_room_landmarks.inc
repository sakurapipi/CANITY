/* The encounter has one centre machine and two real operator stations.  Only
   primitives are shared: each housing, mechanism and base has its own profile.
   Reference: original room plates and RoomArchetypeGet's material IDs.
   These bounds are ornamental, inside the existing cell; never write gameplay. */
typedef struct {float x,y,h;} RoomRig3;
static V3 rp3(RoomRig3 r,float x,float y,float z){return v3(r.x+x,r.y+y,z*r.h);}
static void rb3(RoomRig3 r,float x,float y,float z,float w,float d,float h,unsigned col){
    block3(r.x+x,r.y+y,z*r.h,w,d,h*r.h,col);
}
static void rod3(RoomRig3 r,float x,float y,float z,float X,float Y,float Z,
                 float a,float b,unsigned c,int mat){
    bar3(rp3(r,x,y,z),rp3(r,X,Y,Z),a,b,c,mat,8);
}
static void pipe3(RoomRig3 r,float x,float y,float z,float X,float Y,float Z,float a,unsigned c){
    rod3(r,x,y,z,X,Y,Z,a,a,c,VOL_SOLID);
}
static void ell3(RoomRig3 r,float x,float y,float z,float a,float b,float h,unsigned c,int mat){
    bulb3(rp3(r,x,y,z),a,b,h*r.h,c,mat);
}
/* A turned *open* section has an inside, a backwards return lip and a shaded
   throat. Not a capped cone painted black. Used for horns, tubing and ceramic. */
static void bell3(RoomRig3 r,V3 root,V3 end,float small,float big,unsigned c){
    root=rp3(r,root.x,root.y,root.z);end=rp3(r,end.x,end.y,end.z);
    V3 n=unit3(minus3(end,root)),u=unit3(cross3(n,fabsf(n.z)>.91f?v3(0,1,0):v3(0,0,1))),v=cross3(n,u);
    for(int i=0;i<12;i++){
        float a=i*tau3/12,b=(i+1)*tau3/12;
        V3 p=plus3(times3(u,cosf(a)),times3(v,sinf(a))),q=plus3(times3(u,cosf(b)),times3(v,sinf(b)));
        V3 A=plus3(root,times3(p,small)),B=plus3(root,times3(q,small));
        V3 C=plus3(end,times3(q,big)),D=plus3(end,times3(p,big));
        V3 E=plus3(end,times3(p,big*.88f)),F=plus3(end,times3(q,big*.88f));
        V3 I=plus3(root,times3(p,small*.84f)),J=plus3(root,times3(q,small*.84f));
        quad3(A,B,C,D,i%4?c:mixPaint3(c,0x564535,24),VOL_SOLID);
        quad3(D,C,F,E,mixPaint3(c,0xd1b582,34),VOL_SOLID);
        quad3(I,E,F,J,mixPaint3(c,0x191b1a,56+i%3*8),VOL_SOLID);
        quad3(root,I,J,root,0x202221,VOL_SOLID);
    }
}
/* Punched metal flywheel, in XZ; real negative space between the spokes. */
static void wheel3(RoomRig3 r,float x,float y,float z,float rad,float turn,unsigned col,int spokes){
    float R=rad*.80f;
    for(int i=0;i<12;i++){
        float a=i*tau3/12,b=(i+1)*tau3/12;
        V3 A=rp3(r,x+rad*cosf(a),y,z+rad*sinf(a)),B=rp3(r,x+rad*cosf(b),y,z+rad*sinf(b));
        V3 C=rp3(r,x+R*cosf(b),y,z+R*sinf(b)),D=rp3(r,x+R*cosf(a),y,z+R*sinf(a));
        V3 d=v3(0,.015f,0);
        quad3(A,B,C,D,col,VOL_SOLID);quad3(plus3(D,d),plus3(C,d),plus3(B,d),plus3(A,d),col,VOL_SOLID);
        quad3(A,plus3(A,d),plus3(B,d),B,col,VOL_SOLID);
        quad3(D,C,plus3(C,d),plus3(D,d),mixPaint3(col,0x201e1e,22),VOL_SOLID);
    }
    for(int i=0;i<spokes;i++){
        float a=turn+i*tau3/spokes;pipe3(r,x,y+.008f,z,x+R*cosf(a),y+.008f,z+R*sinf(a),.009f,col);
    }
    rod3(r,x,y-.008f,z,x,y+.027f,z,.022f,.018f,col,VOL_SOLID);
}
typedef struct {int state;float motion;unsigned accent;} RoomPose3;
enum {RM_IDLE,RM_READY,RM_WORKING,RM_USED};
static RoomPose3 actualRoomPose3(int theme){
    const unsigned ink[]={0xc69d63,0x91aeb3,0x8ab6bb,0x91afa0,0xb6bab3,0x98514a,0xa15550};
    int stage=RoomThemeVisualStage(),fired=roomTheme.spent;
    int work=(hatchCount&&hatches[0].state==HATCH_OPENING)||
             (fired&&RoomThemeEventKind()==theme&&RoomThemeEventRemaining()>0);
    int state=work?RM_WORKING:fired?RM_USED:stage==1?RM_READY:RM_IDLE;
    return (RoomPose3){state,work?sinf(clock3*3):0,ink[theme]};
}
static void wellRig3(RoomRig3 r,RoomPose3 t){
    const unsigned iron=0x585851,oxide=0x8b6a4c,patina=0x658077;
    bell3(r,v3(0,0,.025f),v3(0,0,.22f),.12f,.28f,iron);
    for(int s=-1;s<=1;s+=2){
        float x=.224f*s,h=s<0?.86f:.61f,y=s*.107f;
        pipe3(r,x*.3f,0,.09f,x,y,.13f,.040f,iron);
        pipe3(r,x,y,.12f,x,y,h,.042f,oxide);
        for(int j=0;j<3;j++)rod3(r,x,y,.18f+j*.146f,x,y,.204f+j*.146f,.064f,.062f,patina,VOL_SOLID);
        /* Bell and return face opposite diagonal approaches. */
        V3 a=v3(x,y,h-.025f),b=v3(x+s*.027f,y+s*.119f,h+.105f);
        bell3(r,a,b,.043f,s<0?.129f:.087f,oxide);
    }
    float flap=t.state==RM_USED?.10f:t.state==RM_READY?.184f:.153f+.018f*t.motion;
    for(int n=-2;n<=2;n++)pipe3(r,n*.046f,-.084f,flap,n*.046f,.087f,flap,.007f,patina);
    wheel3(r,.1f,-.175f,.212f,.079f,flap*6,oxide,3);
}
static void vaultRig3(RoomRig3 r,RoomPose3 t){
    const unsigned blu=0x52656c,dark=0x273034,edge=0x9ba39a;
    for(int x=-1;x<=1;x+=2)rb3(r,.227f*x,0,.499f,.042f,.386f,.967f,blu);
    rb3(r,0,0,.072f,.535f,.39f,.089f,dark);
    rb3(r,0,0,.50f,.43f,.257f,.804f,dark);
    for(int face=-1;face<=1;face+=2){
        for(int row=0;row<6;row++)for(int col=0;col<2;col++){
            float x=col?.112f:-.106f,z=.19f+row*.122f;
            int bottom=(row==2&&col==1);
            float y=face*(.134f+(bottom?(t.state==RM_WORKING?.07f+.012f*t.motion:t.state==RM_USED?.050f:0):0));
            rb3(r,x,y,z,.198f,.056f,.111f,blu);
            rb3(r,x,y+.027f*face,z+.013f,.078f,.026f,.027f,edge);
            rb3(r,x+.063f,y+.031f*face,z-.023f,.026f,.009f,.029f,0xb4a582);
        }
        rb3(r,0,0,.945f,.38f,.231f,.13f,blu);
        const int digits[4]={1,2,5,0};
        for(int n=0;n<4;n++){
            float x=-.12f+n*.080f,y=face*.124f,z=.947f;
            rb3(r,x,y,z,.067f,.022f,.078f,dark);
            /* Numeral-wheel segments wrap naturally instead of four decorative dots. */
            int dig=digits[n]+(n==3?t.state:0);
            if(dig!=1)rb3(r,x,y+face*.014f,z+.022f,.035f,.008f,.007f,edge);
            if(dig==2||dig==5||dig==3)rb3(r,x,y+face*.014f,z,.035f,.008f,.007f,edge);
            if(dig!=1)rb3(r,x,y+face*.014f,z-.023f,.033f,.008f,.007f,edge);
            rb3(r,x+(dig==5?-.017f:.017f),y+face*.014f,z+.012f,.008f,.009f,.016f,edge);
            rb3(r,x+(dig==2?-.017f:.017f),y+face*.014f,z-.012f,.008f,.009f,.016f,edge);
        }
    }
    wheel3(r,-.226f,.005f,.745f,.10f,.3f+.36f*t.state,0x8b785a,4);
}
static void beaconRig3(RoomRig3 r,RoomPose3 t){
    const unsigned cu=0xaa7550,porc=0xc0c8ba,soot=0x34454a;
    rb3(r,0,0,.073f,.66f,.33f,.12f,soot);
    for(int j=0;j<3;j++){
        float x=(j-1)*.219f,y=(j==1?.005f:j==0?-.064f:.091f),h=j==1?1.04f:j==0?.71f:.585f;
        rod3(r,x,y,.13f,x,y,h,.032f,.033f,cu,VOL_SOLID);
        for(int n=0;n<4;n++){
            float z=.201f+n*(h-.245f)/4;
            rod3(r,x,y,z,x,y,z+.044f,.086f-j*.005f,.040f,porc,VOL_SOLID);
        }
        ell3(r,x,y,h,.051f,.051f,.049f,cu,VOL_SOLID);
        if(j!=1){float s=j==0?-1.f:1.f;
            pipe3(r,x,y,h,x+s*.032f,y,h+.053f,.013f,cu);
            /* The breaker has a physical air gap, not a bright halo. */
            float gap=t.state==RM_IDLE?.055f:t.state==RM_USED?.085f:.012f;
            pipe3(r,x+s*.032f,y,h+.053f,s*gap,0,.88f,.015f,cu);
        }
    }
    float tilt=t.state==RM_USED?-.052f:t.state==RM_IDLE?.052f:0;
    rb3(r,.091f,-.157f,.191f,.16f,.083f,.069f,soot);
    pipe3(r,.07f,-.17f,.196f,.147f,-.17f,.267f+tilt,.009f,porc);
    if(t.state==RM_WORKING){
        /* Energised copper collar and the two blade tips are visible from either approach. */
        for(int j=-1;j<=1;j+=2){
            V3 a=v3(j*.155f,j*.047f,.807f),b=v3(j*.092f,j*.024f,.849f+.015f*t.motion);
            rod3(r,a.x,a.y,a.z,b.x,b.y,b.z,.019f,.013f,0xa3c2bf,VOL_LAMP);
        }
        rod3(r,0,.005f,.978f,0,.005f,1.007f,.05f,.052f,0x9ac8c1,VOL_LAMP);
    }
}
static void podsRig3(RoomRig3 r,RoomPose3 t){
    const unsigned frame=0x92a7a0,green=0x78977c,blue=0x638896,rubber=0x424e48;
    int reverse=(roomTheme.prepared&2)!=0;
    for(int s=-1;s<=1;s+=2){
        /* Stagger depth across (not along) the approach and fit the return
           tank below the feed column: two vessel silhouettes remain legible. */
        float x=s*.185f,y=-s*.107f, top=s<0?.91f:.74f;
        float fill=t.state==RM_WORKING?.51f+s*(reverse?-.16f:.16f)+.012f*t.motion:t.state==RM_USED?.34f:.59f;
        rod3(r,x,y,.07f,x,y,top-.026f,.106f,.109f,0x314346,VOL_SOLID);
        rod3(r,x,y,.15f,x,y,fill,.113f,.112f,s<0?blue:green,VOL_WET);
        rod3(r,x,y,fill-.014f,x,y,fill,.115f,.116f,s<0?0x95b6b6:0xa4b590,VOL_SOLID);
        for(int sg=-1;sg<=1;sg+=2){
            pipe3(r,x+.114f*sg,y,.145f,x+.114f*sg,y,top-.050f,.010f,frame);
            for(int n=0;n<5;n++)rb3(r,x+.068f,y+.096f*sg,.31f+n*.09f,n%2?.015f:.028f,.010f,.009f,frame);
        }
        rod3(r,x,y,.086f,x,y,.151f,.132f,.124f,frame,VOL_SOLID);
        rod3(r,x,y,top-.067f,x,y,top,.132f,.124f,frame,VOL_SOLID);
        rod3(r,x,y,top,x,y,top+.053f,.050f,.033f,rubber,VOL_SOLID);
        /* Top return and floor supply are separately plumbed. */
        pipe3(r,x,y,top+.049f,x*.54f,y,top+.092f,.021f,rubber);
        pipe3(r,x*.54f,y,top+.092f,0,0,.966f,.019f,rubber);
        pipe3(r,x,y,.065f,x*.42f,.014f,.073f,.024f,frame);
        rb3(r,x,y,.041f,.264f,.245f,.076f,frame);
    }
    pipe3(r,0,0,.965f,0,0,.609f,.022f,frame);
    wheel3(r,0,-.017f,.58f,.064f,t.state==RM_READY?.85f:0,0xa88f66,3);
}
static void railsRig3(RoomRig3 r,RoomPose3 t){
    const unsigned iron=0x596672,rail=0x929992,stone=0x746f61;
    for(int n=0;n<2;n++){
        float s=n?1:-1,x=s*.136f,y=s*.126f,h=n?.72f:1.00f;
        for(int j=-1;j<=1;j+=2){
            float u=x+j*.132f;
            rb3(r,u,y,.063f,.115f,.426f,.090f,stone);
            rb3(r,u,y,.118f,.038f,.421f,.052f,rail);
            float track=t.state==RM_USED?.054f*s:t.state==RM_READY?.020f*s:.018f*s*t.motion;
            rb3(r,u,y+track,.17f,.084f,.159f,.093f,iron);
            pipe3(r,u,y+track,.181f,u,y+track,h-.079f,.032f,iron);
            pipe3(r,u,y+track,h-.079f,u-j*.059f,y+track,h,.032f,rail);
            for(int k=0;k<3;k++)rb3(r,u,y+track,.396f+k*.102f,.071f,.063f,.018f,0x9f9c88);
        }
        rb3(r,x,y,.999f*h,.165f,.067f,.051f,rail);
    }
    /* Roller rail and crossover switch are low, not a decorative wall. */
    pipe3(r,-.275f,-.24f,.132f,.268f,.225f,.132f,.014f,0xaf9470);
}
static void pressRig3(RoomRig3 r,RoomPose3 t){
    const unsigned cast=0x524a48,rust=0x88644e,flesh=0x733d3d;
    rb3(r,0,0,.116f,.534f,.442f,.192f,cast);
    rb3(r,0,-.017f,.229f,.378f,.296f,.053f,0x938779);
    /* Offset C-back, cantilever throat and a counterbalanced sliding ram. */
    rb3(r,-.186f,.107f,.575f,.131f,.179f,.803f,cast);
    pipe3(r,-.17f,.104f,.54f,-.081f,.08f,.77f,.083f,cast);
    rb3(r,-.034f,.069f,.849f,.439f,.224f,.158f,cast);
    wheel3(r,-.179f,-.065f,.736f,.141f,.22f+.3f*t.motion,rust,5);
    float z=t.state==RM_USED?.264f:t.state==RM_WORKING?.413f+.075f*t.motion:t.state==RM_READY?.405f:.535f;
    rod3(r,.076f,.035f,z,.076f,.035f,.873f,.046f,.050f,0x989181,VOL_SOLID);
    rb3(r,.071f,.017f,z,.229f,.217f,.062f,rust);
    /* The growth follows cast seams; no unrelated floating flesh. */
    for(int j=0;j<3;j++){
        float x=-.146f-.024f*j,y=.024f-j*.017f;
        ell3(r,x,y,.42f+.055f*j,.067f,.043f,.105f,flesh,VOL_FLESH);
        rod3(r,x,y,.463f+.051f*j,x+.052f,.065f,.673f+.024f*j,.022f,.009f,0x805351,VOL_FLESH);
    }
    rb3(r,.055f,-.053f,.262f,.137f,.101f,.011f,t.state==RM_USED?0x5a252b:0x927f69);
}
static void heartRig3(RoomRig3 r,RoomPose3 t){
    const unsigned bone=0xae947b,marrow=0x70645a,dark=0x454842;
    float beat=t.state>=RM_WORKING?0:sinf(clock3*(t.state==RM_READY?3.0f:2.1f));
    float bob=t.state==RM_READY?.205f:t.state==RM_WORKING?.176f:t.state==RM_USED?.075f:.124f;
    /* Asymmetric vertebral post with narrowing ribs; no square cabinet. */
    for(int n=0;n<6;n++){
        float z=.25f+.127f*n,k=1.f-fabsf(n-2.8f)*.13f;
        ell3(r,0,.111f,z,.086f*k,.065f,.098f,marrow,VOL_SOLID);
        for(int s=-1;s<=1;s+=2){
            V3 a=rp3(r,.008f*s,.105f,z+.032f),b=rp3(r,.217f*s*k,.043f,z+.08f*k);
            V3 c=rp3(r,.262f*s*k,-.061f,z+.009f),d=rp3(r,.154f*s*k,-.13f,z-.063f);
            limb3(a,b,.038f,.023f,bone);limb3(b,c,.023f,.018f,bone);limb3(c,d,.018f,.007f,marrow);
        }
    }
    for(int s=-1;s<=1;s+=2){
        rod3(r,s*.075f,0,.75f,s*.121f,.075f,.96f,.033f,.021f,0x824b49,VOL_FLESH);
        ell3(r,s*.059f,-.014f,.624f+.024f*s,.105f+.006f*beat,.104f,.134f+.007f*beat,
              t.state==RM_USED?0x573b37:s<0?0x793b38:0x984e49,VOL_FLESH);
        pipe3(r,0,.10f,.26f,s*.139f,.034f,.053f,.028f,marrow);
    }
    rod3(r,0,0,.609f,.026f,-.020f,.365f,.118f,.019f,0x6a363a,VOL_FLESH);
    rod3(r,0,-.10f,.584f,0,-.143f,.584f,.072f,.073f,0x927d61,VOL_SOLID);
    rod3(r,0,-.146f,.584f,0,-.149f,.584f,.061f,.061f,dark,VOL_SOLID);
    pipe3(r,0,-.154f,.584f,.012f*beat,-.154f,.63f,.005f,0xd3bd95);
    pipe3(r,0,-.154f,.584f,.037f,-.154f,.57f,.005f,0xd3bd95);
    pipe3(r,.026f,-.02f,.37f,.026f+.067f*beat,-.025f,bob+.012f,.011f,bone);
    ell3(r,.026f+.067f*beat,-.025f,bob,.046f,.021f,.037f,0xae8f62,VOL_SOLID);
}
static void themeLandmark3(RoomProp *p,int k){
    RoomRig3 r={p->x,p->y,fminf(1.14f,fmaxf(.78f,p->height*1.2f))};RoomPose3 t=actualRoomPose3(k);
    if(FixtureP5Console(EmitVolumeFixture,NULL))return;
    switch(k){
    case HATCH_BOILER:wellRig3(r,t);break;case HATCH_STORAGE:vaultRig3(r,t);break;
    case HATCH_POWER:beaconRig3(r,t);break;case HATCH_WARD:podsRig3(r,t);break;
    case HATCH_BRICK:railsRig3(r,t);break;case HATCH_HELL:pressRig3(r,t);break;
    case HATCH_FLESH:heartRig3(r,t);break;
    }
}
#include "volume_room_controls.inc"
