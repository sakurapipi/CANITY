#include "env_shelf260.h"
#include "environment_effects_p1.h"
/* The exact same fixture descriptions are rasterized by the native shared
   volume scene and the classic Web depth path. */
static void EmitVolumeFixture(void *ctx,float x,float y,float z,float w,float d,float h,unsigned color,int lit){
    (void)ctx;
    if(h<=0||w<=0||d<=0)return;
    slab3(v3(x,y,z),w,d,h,color,lit?VOL_LAMP:VOL_SOLID);
}
static void container3_visual(const Container *c,int idx,unsigned tint){
    const SpatialAnchor *a=SpatialAnchorFind(ANCHOR_CONTAINER,idx);
    int theme=SceneMaterialAt((int)c->x,(int)c->y);
    float range=levelEvent==EV_FOG?1.9f:levelEvent==EV_BLACKOUT?1.7f:3.6f;
    int lit=!c->searched&&Dist2(posX,posY,c->x,c->y)<range*range&&HasLOS(posX,posY,c->x,c->y);
    const EnvWorldObject *cart=Fixture260CartForSlot(idx);
    if(cart){Fixture260FreightBox(EmitVolumeFixture,NULL,cart,c->searched,Dist2(posX,posY,c->x,c->y)<30.25f);return;}
    FixtureContainerGeometry(EmitVolumeFixture,NULL,c,a,trainingMode?(EnvContainerArchetype)(idx%CONT_ARCH_COUNT):Env256ContainerArchetypeFor(theme,c->content,idx),
        g_c256.mapGenVersion==CANITY_MAPGEN_256_DENSE?theme:-1,
        Dist2(posX,posY,c->x,c->y)<30.25f,lit,tint);
}

static void case3(float x,float y,float z,int open,int locked,unsigned accent){
    const int theme=SceneMaterialAt((int)x,(int)y);
    /* Fall off to an unlit metal insert. No emissive pixels beyond reach. */
    float nearLimit=levelEvent==EV_FOG?1.9f:levelEvent==EV_BLACKOUT?1.7f:3.6f;
    float glow=fminf(1,fmaxf(0,(nearLimit-sqrtf(Dist2(x,y,posX,posY)))/(nearLimit-1.f)));
    glow=glow*glow*(3-2*glow);
    if(open||glow<.025f||!HasLOS(posX,posY,x,y))glow=0;
    unsigned lampInk=glow>0?mixPaint3(0x090805,locked?0xf1a73f:accent,(int)(100*glow)):0x353232;
    unsigned body=mixPaint3(shell3[theme],0x303434,16),trim=mixPaint3(0x2d3231,body,34);
    /* An open case has a real well. No solid block occupying the cavity. */
    block3(x,y,z+.034f,.50f,.374f,.06f,trim);
    for(int s=-1;s<=1;s+=2){
        block3(x+s*.239f,y,z+.182f,.027f,.37f,.29f,body);
        block3(x,y+s*.175f,z+.182f,.459f,.024f,.29f,body);
        /* End caps also face a player approaching lengthwise. A blank metal
           slab from that direction erased the distinct signs on the long sides. */
        float X=x+s*.256f;
        block3(X,y,z+.196f,.014f,.221f,.125f,trim);
        if(theme==3){
            block3(X+s*.009f,y,z+.196f,.010f,.112f,.032f,0xb6c7b1);
            block3(X+s*.009f,y,z+.196f,.011f,.031f,.092f,0xb6c7b1);
        }else{
            for(int n=-1;n<=1;n++)block3(X+s*.009f,y+n*.053f,z+.191f,.011f,.014f,.061f,body);
        }
        block3(X,y,z+.08f,.018f,.31f,.018f,trim);
        float Y=y+s*.197f;
        if(theme==3){
            block3(x,Y,z+.172f,.15f,.016f,.042f,0xbcd5b9);
            block3(x,Y,z+.172f,.039f,.018f,.136f,0xbcd5b9);
            limb3(v3(x-.31f,Y,z+.069f),v3(x+.31f,Y,z+.069f),.018f,.018f,trim);
        }else if(theme==2||theme==6){
            for(int k=-1;k<=1;k+=2){
                V3 a=v3(x+k*.16f,Y,z+.091f),b=v3(x-k*(theme==2?.15f:.04f),Y,z+.264f);
                limb3(a,b,theme==6?.021f:.013f,.01f,theme==2?0xb78452:0xb69077);
            }
        }else if(theme==4){
            bar3(v3(x,Y,z+.172f),v3(x,Y+.018f*s,z+.172f),.055f,.046f,0x78a4b1,VOL_WET,10);
        }else{
            for(int k=-1;k<=1;k++)block3(x+.121f*k,Y,z+.164f,.018f,.013f,.176f,theme==0?trim:0x9b997f);
        }
    }
    for(int j=-1;j<=1;j+=2){
        for(int k=-1;k<=1;k+=2)block3(x+j*.23f,y+k*.176f,z+.18f,.041f,.042f,.355f,0x96968a);
        block3(x,y+j*.192f,z+.195f,.26f,.018f,.053f,0x241e1a);
        slab3(v3(x,y+j*.205f,z+.21f),locked?.095f:.154f,.014f,locked?.105f:.017f,
             lampInk,glow>0?VOL_LAMP:VOL_SOLID);
        if(locked)block3(x,y+j*.22f,z+.206f,.019f,.021f,.037f,0x39271e);
    }
    block3(x,y,z+.067f,.44f,.306f,.021f,0x13191b);
    block3(x,y+(open?.176f:0),z+(open?.479f:.356f),.53f,open?.052f:.416f,open?.302f:.065f,body);
    if(!open)for(int s=-1;s<=1;s+=2)block3(x+s*.16f,y,z+.378f,.038f,.42f,.078f,0x4a4642);
    /* Shape cues without text or colour; stay attached to the shell/separate from hinge. */
    if(theme==0)for(int s=-1;s<=1;s+=2)
        block3(x,y+s*.205f,z+.101f,.53f,.041f,.044f,0x6c5845);
    if(theme==1||theme==5)for(int s=-1;s<=1;s+=2){
        if(theme==1){
            /* A folded grab hoop at each end of the metal case. */
            for(int k=-1;k<=1;k+=2)block3(x+s*.273f,y+k*.09f,z+.237f,.056f,.026f,.027f,0x88928e);
            block3(x+s*.298f,y,z+.237f,.021f,.203f,.026f,0x899492);
        }else{
            /* Cast-iron side risers, proud of the lid, and their collars. */
            limb3(v3(x+s*.208f,y-.209f,z+.045f),v3(x+s*.208f,y-.209f,z+.405f),.016f,.018f,0x8e7959);
            block3(x+s*.208f,y-.209f,z+.36f,.055f,.054f,.027f,0xab9a72);
        }
    }
}
static void device3(float x,float y,float h,int kind,unsigned accent){
    int shape=kind%7;
    block3(x,y,.068f,.485f,.414f,.13f,0x343338);
    block3(x,y,.4f*h,.39f,.31f,h*.65f,0x55595a);
    for(int j=-1;j<=1;j+=2){
        block3(x+j*.19f,y,h*.54f,.06f,.37f,h*.9f,0x342a29);
        block3(x,y+j*.169f,h*.57f,.31f,.028f,h*.29f,0x171c1e);
        for(int i=0;i<4;i++)slab3(v3(x-.1f+.063f*i,y+j*.197f,h*.56f),.036f,.021f,.063f,
            i==shape%4?accent:0x696969,i==shape%4?VOL_LAMP:VOL_SOLID);
    }
    if(shape==6){
        bulb3(v3(x,y,h*.91f),.173f,.142f,.184f+.019f*sinf(clock3*3),0x732322,VOL_WET);
        for(int i=0;i<5;i++)limb3(v3(x,y,h),v3(x+.16f*cosf(i*1.26f),y+.15f*sinf(i*1.26f),h*1.16f),.023f,.013f,0x8e423e);
    }else if(shape==4){
        limb3(v3(x,y,h*.74f),v3(x,y,h),.04f,.146f,0x746591);
        bar3(v3(x,y,h),v3(x,y,h*1.26f),.146f,0,accent,VOL_LAMP,6);
    }else if(shape==1||shape==3){
        block3(x,y,h*.86f,.341f,.221f,h*.29f,0x332f2a);
        for(int j=-1;j<=1;j+=2)slab3(v3(x,y+j*.112f,h*.86f),.275f,.012f,h*.19f,accent,VOL_LAMP);
    }else if(shape==0){
        /* Shelf-mounted spindle: offset drive wheel, not another terminal screen. */
        for(int s=-1;s<=1;s+=2){
            V3 p=v3(x,y+s*.195f,h*.78f);
            bar3(p,plus3(p,v3(0,s*.033f,0)),.131f,.121f,0x686d65,VOL_SOLID,10);
            for(int k=0;k<3;k++)limb3(plus3(p,v3(0,s*.039f,0)),plus3(p,v3(.101f*cosf(k*tau3/3),s*.04f,.101f*sinf(k*tau3/3))),.014f,.012f,0xa39575);
        }
    }else if(shape==5){
        for(int i=-1;i<=1;i++){
            float X=x+.096f*i;
            bar3(v3(X,y,h*.7f),v3(X,y,h*1.09f),.041f,.041f,0x88724e,VOL_SOLID,8);
            bar3(v3(X,y,h*1.04f),v3(X,y,h*1.08f),.049f,.049f,accent,VOL_SOLID,8);
        }
    }else{
        limb3(v3(x,y,h*.6f),v3(x,y,h),.143f,.119f,0x3e4d56);
        for(int i=0;i<3+shape;i++){
            float z=h*(.72f+.32f*i/(3+shape));
            bar3(v3(x,y,z),v3(x,y,z+.02f),.15f,.15f,i%2?accent:0x73746d,i%2?VOL_LAMP:VOL_SOLID,10);
        }
    }
}
/* The throat, reveal, ribs and leaf are all in front of the solid wall
   surface; only a player crossing the playable face changes spaces. */
static void wallPortal3(AirDoor d,int open,int arrival){
    float nx=(float)d.nx,ny=(float)d.ny;
#define WP(U,V,Z,W,D,H,C,M) slab3(v3(d.x-ny*(U)-nx*(V),d.y+nx*(U)-ny*(V),(Z)),d.nx?(D):(W),d.nx?(W):(D),(H),(C),(M))
    unsigned edge=arrival?0x5f6969:0x83796a,light=arrival?0xc28752:open?0x61c6a4:0xbb5c49;
    WP(0,.011f,.68f,.88f,.014f,1.36f,0x131a1b,VOL_SOLID);
    if(open){
        WP(0,.022f,.65f,.69f,.01f,1.23f,0x121e20,VOL_SOLID);
        /* A receding view into the cabin, behind the jamb. Nested iron ribs,
           amber work lights and floor guides match the real chamber beyond. */
        for(int k=0;k<3;k++){
            float r=.12f+.074f*k,ceil=.81f+.115f*k,floor=.37f-.102f*k;
            WP(0,.030f,ceil,2*r,.008f,.018f,0x67706b,VOL_SOLID);
            WP(0,.031f,ceil-.033f,r*.80f,.009f,.018f,0xc9a477,VOL_LAMP);
            WP(0,.030f,floor,2*r,.009f,.014f,0x50524a,VOL_SOLID);
            for(int j=-1;j<=1;j+=2){
                WP(j*r,.029f,(ceil+floor)*.5f,.013f,.008f,ceil-floor,0x54564d,VOL_SOLID);
                WP(j*(r-.017f),.031f,.63f,.012f,.010f,.065f,0xb7894a,VOL_LAMP);
            }
        }
        float lift=CircuitGateLift();
        for(int i=0;i<7 && lift<1.f;i++){
            float base=1.23f*lift+.015f+i*.174f;
            float h=fminf(.166f,1.25f-base);
            if(h>0)WP(0,.043f,base+h*.5f,.72f,.052f,h,i==3?0x806446:0x424647,VOL_SOLID);
        }
    }else{
        for(int i=0;i<7;i++)WP(0,.037f,.097f+i*.174f,.72f,.052f,.16f,i==3?0x625747:0x424647,VOL_SOLID);
    }
    for(int k=-1;k<=1;k+=2){
        WP(.419f*k,.052f,.67f,.073f,.093f,1.32f,edge,VOL_SOLID);
        WP(.362f*k,.070f,.78f,.023f,.054f,.44f,light,VOL_LAMP);
    }
    WP(0,.061f,1.34f,.917f,.11f,.105f,edge,VOL_SOLID);
    WP(0,.132f,.015f,.861f,.245f,.029f,edge,VOL_SOLID);
#undef WP
}
static void gate3(float x,float y,float gap,int exitGate,unsigned tint){
    float h=exitGate?1.32f:1.06f;
    int horizontal=Blocked(x,y+.65f)||Blocked(x,y-.65f);
    unsigned casing=shell3[SceneMaterialAt((int)x,(int)y)];
    for(int k=-1;k<=1;k+=2){
        float t=k*(.173f+gap*.199f);
        block3(x+(horizontal?t:0),y+(horizontal?0:t),h*.46f,horizontal?.339f:.102f,horizontal?.102f:.339f,h*.92f,0x37393a);
        for(int j=0;j<5;j++)
            block3(x+(horizontal?t:0),y+(horizontal?0:t),h*(.18f+j*.143f),horizontal?.312f:.128f,horizontal?.128f:.312f,.04f,0x5b5244);
        block3(x+(horizontal?.384f*k:0),y+(horizontal?0:.384f*k),h*.5f,.082f,.084f,h,casing);
        /* Reinforced post, mechanical bolt and handle: state remains readable without neon. */
        for(int side=-1;side<=1;side+=2){
            float X=x+(horizontal?t:side*.071f),Y=y+(horizontal?side*.071f:t);
            block3(X,Y,h*.49f,horizontal?.091f:.023f,horizontal?.023f:.091f,.038f,0xa2987f);
        }
    }
    block3(x,y,h-.046f,horizontal?.87f:.193f,horizontal?.193f:.87f,.104f,0x191e22);
    slab3(v3(x,y,h-.045f),horizontal?.49f:.21f,horizontal?.21f:.49f,.046f,tint,VOL_LAMP);
    if(exitGate&&gap>0&&!storyMaterialActive){
        for(int j=-1;j<=1;j++)bar3(v3(x+j*.036f,y,h),v3(x+j*.036f,y,1.46f),.013f,.006f,tint,VOL_LAMP,6);
    }
    VolumeGround(x,y,.56f,tint,1);
}
static void switchboard3(float x,float y,int on){
    int theme=SceneMaterialAt((int)x,(int)y);
    unsigned c=shell3[theme],sw=on?0x75b29c:0xc98b56;
    block3(x,y,.425f,.48f,.17f,.81f,c);
    for(int side=-1;side<=1;side+=2){
        for(int slot=0;slot<4;slot++)
            block3(x+side*.242f,y,.40f+slot*.038f,.012f,.113f,.015f,0x364043);
    }
    for(int s=-1;s<=1;s+=2){
        float Y=y+s*.095f;
        block3(x,Y,.445f,.4f,.023f,.65f,0x283235);
        for(int k=-1;k<=1;k++)block3(x+.079f*k,Y+s*.019f,.62f,.038f,.037f,.121f,0x8d958e);
        for(int k=-1;k<=1;k+=2)
            limb3(v3(x+.076f*k,Y+s*.027f,.42f),v3(x+.076f*k,Y+s*.076f,on?.505f:.335f),.012f,.012f,0x9c937d);
        block3(x,Y+s*.075f,on?.505f:.335f,.18f,.035f,.032f,0x765b4a);
        slab3(v3(x,Y+s*.017f,.23f),.113f,.023f,.036f,sw,VOL_LAMP);
    }
}
#include "volume_room_landmarks.inc"
static void room3(RoomProp *p){
    int k=p->kind;
    float x=p->x,y=p->y,h=fmaxf(.36f,fminf(1.15f,p->height*1.22f));
    unsigned accent=lamps3[SceneMaterialAt((int)x,(int)y)];
    if(k==ROOMPROP_SHELF){
        FixtureStockRack(EmitVolumeFixture,NULL,(FixtureBasis){x,y,0,1},
                        SceneMaterialAt((int)x,(int)y),h,p->searchLeft);
    }else if(k==ROOMPROP_CRATES){
        case3(x,y,0,!p->searchLeft,0,accent);
        if(p->searchLeft>1)case3(x+.042f,y,.42f,0,0,accent);
    }else{
        if(RoomPropIsLandmark(k))themeLandmark3(p,k-ROOMPROP_LANDMARK_FIRST);
        else if(RoomPropIsControl(k))themeControl3(p,k);
        else device3(x,y,h,k>=3&&k<=9?k-3:k,accent);
    }
}
/* Each chapter has four distinct, non-interactive mounts. Keep their
   existing positions so guide paths and interaction ranges stay untouched. */
static void story3(StoryDecoration d){
    float x=d.x,y=d.y,h=d.height;
    unsigned frame=0x454448,edge=0x99846e;
    unsigned accent=d.model<4?0xfaac55:d.model<8?0xbb93eb:0xf38149;
    block3(x,y,.047f,.44f,.34f,.088f,frame);
    switch(d.model){
    case 0:case 2:case 4:case 5:
        for(int s=-1;s<=1;s+=2)block3(x+s*.192f,y,h*.50f,.038f,.13f,h,edge);
        block3(x,y,h*.72f,.39f,.087f,.5f*h,frame);
        for(int s=-1;s<=1;s+=2){
            float v=y+s*.05f;
            if(d.model==0){
                for(int j=-1;j<=1;j++){
                    float u=x+j*.119f;
                    limb3(v3(u,v,h*.78f),v3(u,v+s*.044f,h*.78f),.036f,.028f,0xccc8b5);
                    limb3(v3(u,v+s*.044f,h*.78f),v3(u,v+s*.123f,h*.57f),.017f,.013f,0x9d3e27);
                }
            }else if(d.model==5){
                for(int j=0;j<6;j++)for(int k=0;k<4;k++)
                    block3(x-.127f+.084f*k,v,h*(.525f+.073f*j),.077f,.054f,.053f,(j+k)%4?0x685273:edge);
            }else{
                slab3(v3(x,v,h*.74f),.336f,.018f,.365f*h,d.model==2?0x677e80:0x8953af,VOL_LAMP);
                for(int j=0;j<5;j++)block3(x-.014f*j,v+s*.013f,h*(.63f+.052f*j),.263f-.023f*j,.011f,.01f,0xc0c2bb);
            }
        }
        break;
    case 1:case 3:case 7:case 10:case 11:{
        int count=d.model==1?2:1;
        for(int j=0;j<count;j++){
            float u=x+(count==2?(j?-.115f:.115f):0),r=count==2?.098f:d.model==10?.074f:.147f;
            bar3(v3(u,y,.07f),v3(u,y,h),r,r,d.model==7?0x573165:frame,VOL_SOLID,12);
            int rings=d.model==1?10:d.model==3?6:3;
            for(int q=0;q<rings;q++){
                float z=h*(.23f+q*.65f/rings);
                bar3(v3(u,y,z),v3(u,y,z+.029f),r+.015f,r+.015f,d.model==1?0xab5a2c:edge,VOL_SOLID,12);
            }
            bar3(v3(u,y,.86f*h),v3(u,y,.951f*h),r+.015f,r+.015f,accent,VOL_LAMP,12);
            if(d.model==7||d.model==10)for(int q=0;q<6;q++){
                float a=q*tau3/6;
                block3(u+cosf(a)*(r+.022f),y+sinf(a)*(r+.022f),h*.51f,.021f,.021f,h,edge);
            }
            if(d.model==10)glow3(v3(x,y,h),.081f,accent);
        }
        break;}
    case 6:case 9:
        block3(x,y,.36f*h,.36f,.14f,.64f*h,frame);
        for(int s=-1;s<=1;s+=2){
            int n=d.model==6?2:1;
            for(int j=0;j<n;j++){
                float u=x+(n==2?(j?.114f:-.114f):0),r=n==2?.102f:.176f;
                V3 p=v3(u,y+s*.103f,h*.72f);
                bar3(p,plus3(p,v3(0,s*.034f,0)),r,r,n==1?0x822b20:edge,VOL_SOLID,12);
                for(int a=0;a<5;a++){
                    V3 start=plus3(p,v3(0,s*.041f,0));
                    limb3(start,plus3(start,v3(r*cosf(a*tau3/5),0,r*sinf(a*tau3/5))),.014f,.009f,frame);
                }
            }
        }
        break;
    case 8:
        for(int s=-1;s<=1;s+=2)for(int j=-1;j<=1;j+=2)
            limb3(v3(x+.208f*s,y+.176f*j,0),v3(x+.208f*s,y,h*.78f),.026f,.033f,edge);
        block3(x,y,h*.73f,.63f,.069f,.159f,frame);
        for(int j=-3;j<=3;j++)limb3(v3(x+j*.082f-.037f,y,h*.65f),v3(x+j*.082f+.037f,y,h*.81f),.046f,.046f,accent);
        break;
    }
}
static void shelter3(float x,float y,int theme){
    static const unsigned material[]={0x624738,0x444e52,0x56292a,0x607672,0x567181,0x524339,0x5b2124};
    unsigned c=material[theme];
    if(theme==6){
        bulb3(v3(x,y,.48f),.29f,.235f,.50f,c,VOL_FLESH);
        for(int face=-1;face<=1;face+=2){
            float Y=y+.204f*face;
            bulb3(v3(x,Y,.46f),.108f,.038f,.345f,0x312327,VOL_SOLID);
            for(int j=0;j<4;j++)for(int side=-1;side<=1;side+=2)
                bar3(v3(x+side*.239f,y+face*.113f,.27f+j*.159f),v3(x+side*.071f,Y,.215f+j*.159f),
                     .024f,.014f,0x9c826e,VOL_SOLID,6);
        }
    }else if(theme==5){
        bar3(v3(x,y,.016f),v3(x,y,.87f),.231f,.248f,c,VOL_SOLID,12);
        for(int j=0;j<5;j++){
            V3 a=v3(x,y,.121f+j*.17f);
            bar3(a,plus3(a,v3(0,0,.03f)),.254f,.254f,theme==6?0x965851:0x878374,VOL_SOLID,12);
        }
        if(theme==5)for(int s=-1;s<=1;s+=2)limb3(v3(x+s*.267f,y,.04f),v3(x+s*.267f,y,.79f),.035f,.031f,0x9c6a48);
        for(int s=-1;s<=1;s+=2){
            V3 p=v3(x,y+s*.247f,.49f);
            bar3(p,plus3(p,v3(0,s*.021f,0)),.116f,.112f,0x4b514a,VOL_SOLID,10);
            for(int k=0;k<4;k++)limb3(plus3(p,v3(0,s*.024f,0)),plus3(p,v3(.099f*cosf(k*tau3/4),s*.025f,.099f*sinf(k*tau3/4))),.012f,.009f,0x9d9c75);
        }
    }else{
        block3(x,y,.465f,.487f,.395f,.93f,c);
        for(int s=-1;s<=1;s+=2){
            block3(x+s*.245f,y,.474f,.043f,.427f,.95f,0x423935);
            for(int k=-3;k<=3;k++)
                block3(x+k*.059f,y+s*.203f,.44f,.027f,.027f,.79f,theme==3?0x839788:0x342e2d);
            if(theme==3){
                block3(x,y+s*.225f,.61f,.173f,.021f,.052f,0x9b3337);
                block3(x,y+s*.225f,.61f,.052f,.021f,.173f,0x9b3337);
            }
            if(theme==2)limb3(v3(x+.24f*s,y,.94f),v3(x,y,1.088f),.081f,.069f,c);
            if(theme==4)bar3(v3(x,y,.64f),v3(x,y+s*.23f,.64f),.131f,.107f,0x76a6bc,VOL_WET,12);
        }
    }
    for(int s=-1;s<=1;s+=2){
        block3(x+.15f,y+s*.218f,.51f,.035f,.053f,.106f,0x25292a);
        slab3(v3(x+.151f,y+s*.247f,.549f),.025f,.018f,.028f,lamps3[theme],VOL_LAMP);
    }
}
static void shelter3_visual(float x,float y,int theme,int spotIdx){
    if(CanityRules256Active()){
        const SpatialAnchor *anchor=SpatialAnchorFind(ANCHOR_HIDESPOT,spotIdx);
        if(anchor&&anchor->recess){
            FixtureHideGeometry(EmitVolumeFixture,NULL,x,y,anchor,Env256HideArchetypeFor(theme,spotIdx),
                Env256HideVisualStateAt(spotIdx),g_c256.mapGenVersion==CANITY_MAPGEN_256_DENSE,
                Dist2(posX,posY,x,y)<30.25f);
            return;
        }
        /* Standalone and shallow fallback covers retain their established
           family silhouettes; no artificial wall cavity or displaced object. */
        EnvHideArchetype arch=Env256HideArchetypeFor(theme,spotIdx);
        EnvHideVisualState vis=Env256HideVisualStateAt(spotIdx);
        if(arch==HIDE_ARCH_MED_BED){
            /* 10.1 Under-hospital-bed low horizontal frame + curtain skirt. */
            for(int s=-1;s<=1;s+=2)for(int t=-1;t<=1;t+=2)
                block3(x+s*.27f,y+t*.18f,.18f,.032f,.032f,.36f,0x8c9aa0);
            block3(x,y,.38f,.62f,.42f,.075f,vis==HIDE_VIS_BROKEN?0x584042:0x667d78);
            block3(x,y,.45f,.58f,.38f,.06f,0xb8c2ba);
            if(vis==HIDE_VIS_PATCHED)block3(x,y+.20f,.26f,.24f,.022f,.045f,0x988868);
            return;
        }
        shelter3(x,y,theme);
        if(vis==HIDE_VIS_BROKEN){
            block3(x+.18f,y+.22f,.38f,.14f,.035f,.42f,0x362422);
            slab3(v3(x+.15f,y+.255f,.55f),.032f,.02f,.032f,0xd84c3e,VOL_LAMP);
        }else if(vis==HIDE_VIS_PATCHED){
            block3(x,y+.225f,.48f,.32f,.026f,.06f,0x948a72);
        }else if(vis==HIDE_VIS_INSPECTED){
            block3(x-.16f,y+.225f,.46f,.08f,.04f,.62f,0x1d2022);
        }
        return;
    }
    shelter3(x,y,theme);
}
static void envObject3(const EnvWorldObject *o){
    float x=o->x,y=o->y;
    int close=near3(x,y,5.5f);
    if(o->p1.stableId||o->kind>=ENV_OBJ_LEAK_PIPE||(g_c256.mapGenVersion==CANITY_MAPGEN_256_DENSE&&(FixtureWallDevice(o->kind)||o->kind==ENV_OBJ_MOVABLE_SHELF||o->kind==ENV_OBJ_MINE_CART))){FixtureEnvGeometry(EmitVolumeFixture,NULL,o,close,clock3,SceneMaterialAt((int)x,(int)y));return;}
    switch(o->kind){
    case ENV_OBJ_LIGHT_SWITCH:
    case ENV_OBJ_BREAKER_SUB:
        block3(x,y,.62f,.14f,.08f,.24f,0x484d52);
        slab3(v3(x,y+.05f,.68f),.04f,.02f,.04f,o->state?0x7ee69a:0xc85242,VOL_LAMP);
        break;
    case ENV_OBJ_STEAM_VALVE:{
        bar3(v3(x,y,.02f),v3(x,y,.76f),.055f,.055f,0x786452,VOL_SOLID,8);
        for(int i=0;i<2;i++) block3(x,y,.20f+.47f*i,.16f,.16f,.04f,0x534838);
        bar3(v3(x,y,.54f),v3(x,y+.13f,.54f),.042f,.035f,0xb49a68,VOL_SOLID,8);
        for(int i=0;i<8;i++){
            float a=i*.78539816f+(o->state?.43f:0),b=a+.78539816f;
            V3 pt=v3(x+.133f*cosf(a),y+.13f,.54f+.133f*sinf(a));
            V3 next=v3(x+.133f*cosf(b),y+.13f,.54f+.133f*sinf(b));
            if(close)bar3(pt,next,.016f,.016f,0xa64b39,VOL_SOLID,4);
            if(!(i%2))bar3(v3(x,y+.13f,.54f),pt,.012f,.012f,0x923f32,VOL_SOLID,4);
        }
        if(o->state&&o->timer>0)for(int i=0;i<3;i++){
            float u=fmodf(clock3*.8f+i/3.f,1.f),r=.035f+.083f*u;
            bulb3(v3(x+.13f*u*sinf(i+clock3*3),y,.76f+.39f*u),r,r,r*1.24f,0xa0b1b4,VOL_WET);
        }
        break;}
    case ENV_OBJ_METAL_PIPE:
        bar3(v3(x-.24f,y,.72f),v3(x+.24f,y,.72f),.048f,.048f,0x8f8270,VOL_SOLID,8);
        bar3(v3(x,y,.10f),v3(x,y,.72f),.042f,.042f,0x766c5e,VOL_SOLID,8);
        break;
    case ENV_OBJ_MOVABLE_SHELF:
        for(int s=-1;s<=1;s+=2)block3(x+s*.24f,y,.46f,.04f,.24f,.92f,0x645448);
        for(int j=0;j<3;j++)block3(x,y,.16f+j*.32f,.52f,.26f,.04f,0x7a6856);
        break;
    case ENV_OBJ_ROLL_SHUTTER:
    case ENV_OBJ_ISO_CURTAIN:
        FixtureBarrierGeometry(EmitVolumeFixture,NULL,o);
        break;
    case ENV_OBJ_MINE_CART:
        block3(x,y,.26f,.52f,.36f,.30f,0x5c534c);
        block3(x,y,.413f,.56f,.39f,.035f,0x8d7660);
        block3(x,y,.434f,.50f,.33f,.018f,0x292420);
        for(int i=-1;i<=1;i+=2)for(int j=-1;j<=1;j+=2)
            bar3(v3(x+i*.17f,y+j*.11f,.086f),v3(x+i*.17f,y+j*.19f,.086f),.085f,.085f,0x343638,VOL_SOLID,8);
        break;
    case ENV_OBJ_FIRE_ALARM:
        block3(x,y,.74f,.14f,.08f,.18f,0x942e28);
        slab3(v3(x,y+.05f,.76f),.045f,.02f,.045f,o->state?0xff6a4a:0xd89460,VOL_LAMP);
        break;
    case ENV_OBJ_EMERG_GEN:
        block3(x,y,.28f,.46f,.32f,.42f,0x566454);
        slab3(v3(x,y+.17f,.36f),.10f,.02f,.04f,o->usesLeft>0?0x80dc9c:0x525858,VOL_LAMP);
        break;
    case ENV_OBJ_MECH_CLOCK:
        block3(x,y,.48f,.24f,.18f,.84f,0x5a4636);
        slab3(v3(x,y+.10f,.72f),.14f,.02f,.14f,o->state?0xf2c868:0xb4aa96,VOL_LAMP);
        break;
    case ENV_OBJ_SERVICE_CAB:
    case ENV_OBJ_ACCESS_DOOR:{
        float w=o->kind==ENV_OBJ_ACCESS_DOOR?.63f:.39f;
        block3(x,y,.48f,w,.17f,.94f,0x383e3c);
        for(int side=-1;side<=1;side+=2){
            float face=y+side*.10f;
            block3(x,face,.47f,w-.06f,.025f,.81f,0x62685e);
            if(close)for(int j=0;j<4;j++)block3(x,face+side*.016f,.68f+j*.042f,w*.54f,.012f,.016f,0x252b2b);
            block3(x+w*.29f,face+side*.025f,.44f,o->state?.13f:.034f,.045f,o->state?.034f:.13f,0xb69460);
            block3(x-w*.27f,face+side*.021f,.55f,.054f,.02f,.035f,o->state?0x81a993:0xad5536);
        }
        break;}
    case ENV_OBJ_VENT_FAN:
        block3(x,y,.33f,.54f,.14f,.54f,0x4c524e);
        for(int side=-1;side<=1;side+=2){
            float face=y+side*.09f;
            bar3(v3(x,y,.33f),v3(x,face,.33f),.238f,.238f,0x22292b,VOL_SOLID,12);
            for(int j=0;j<5;j++){
                float a=j*1.256637f+(o->state?clock3*3.f:0);
                bar3(v3(x,face,.33f),v3(x+.18f*cosf(a),face,.33f+.18f*sinf(a)),.019f,.049f,0x778079,VOL_SOLID,4);
            }
            if(close)for(int j=-2;j<=2;j++)block3(x+j*.083f,face+side*.052f,.33f,.012f,.012f,.48f,0x4c4740);
        }
        break;
    case ENV_OBJ_IRON_CHAIN:{
        float swing=.14f*o->sway*sinf(clock3*6);
        block3(x,y,1.12f,.17f,.16f,.07f,0x534739);
        for(int j=0;j<10;j++){
            float z=1.045f-.083f*j,ox=x+swing*j*.1f;
            if(!close){block3(ox,y,z,j%2?.024f:.064f,.04f,.095f,0x77685a);continue;}
            for(int k=-1;k<=1;k+=2){
                block3(ox+(j%2?0:k*.03f),y+(j%2?k*.03f:0),z,.016f,.016f,.089f,0x76685a);
                block3(ox,y,z+k*.045f,j%2?.017f:.075f,j%2?.075f:.017f,.017f,0x99866e);
            }
        }
        break;}
    case ENV_OBJ_BROKEN_GLASS:
        for(int j=0;j<(close?13:5);j++){
            float a=2.4f*j,r=.08f+.023f*j,ox=x+cosf(a)*r,oy=y+sinf(a)*r;
            cap3(v3(ox,oy,.009f),v3(ox+.064f,oy+.033f,.012f),
                 v3(ox+.098f*sinf(a),oy+.086f*cosf(a),.021f),j%3?0x79928f:0xc3d2c7,VOL_WET);
        }
        break;
    case ENV_OBJ_PUDDLE:
        for(int j=0;j<4;j++)
            bulb3(v3(x+.13f*cosf(j*2.f),y+.11f*sinf(j*2.f),.004f),.22f,.16f,.008f+j*.002f,0x364445,VOL_WET);
        break;
    case ENV_OBJ_BIO_MEMBRANE:{
        float pulse=.012f*sinf(clock3*3.8f)+o->sway*.034f;
        bulb3(v3(x,y,.036f),.29f,.23f,.085f+pulse,0x723a40,VOL_WET);
        for(int j=0;j<7;j++){
            float a=j*.8976f;
            bar3(v3(x,y,.119f+pulse),v3(x+.34f*cosf(a),y+.29f*sinf(a),.012f),
                 .024f,.005f,j%2?0x9f6054:0x522e34,VOL_WET,4);
        }
        break;}
    default:break;
    }
}
static void spatialGatePad3(float x,float y,int usesLeft,float cooldown,int blocked){
    unsigned col=usesLeft<=0?0x4c545a:(cooldown>0.0f?0xc89a52:0x60d8f2);
    if(blocked)col=sinf(clock3*10.f)>0?0xffc982:0xb85b43;
    for(int s=-1;s<=1;s+=2)block3(x+s*.32f,y,.56f,.07f,.10f,1.12f,0x3c444c);
    block3(x,y,1.12f,.72f,.12f,.09f,0x2c343c);
    slab3(v3(x,y,1.10f),.48f,.05f,.04f,col,VOL_LAMP);
    if(usesLeft>0&&cooldown<=0.0f)glow3(v3(x,y,.58f),.09f,col);
}
/* Restore the existing BakeBarrier / BakeDouble world silhouettes in the
   shared volumetric scene. No collision, light-source or gameplay state:
   these are render-only counterparts of SPR_ABILITY_FIELD / DOUBLE. */
typedef struct { V3 p,forward,side; } RoleMarker3;
static V3 rolePoint3(RoleMarker3 t,float s,float f,float z){
    return plus3(t.p,plus3(times3(t.side,s),plus3(times3(t.forward,f),v3(0,0,z))));
}
static RoleMarker3 roleMarkerFacing3(float x,float y,float dx,float dy){
    V3 f=unit3(v3(dx,dy,0));
    if(dot3(f,f)<.5f)f=v3(1,0,0);
    return (RoleMarker3){v3(x,y,0),f,v3(-f.y,f.x,0)};
}
static RoleMarker3 roleMarker3(float x,float y){
    float dx,dy;ProtocolAbilityFacing(&dx,&dy);
    return roleMarkerFacing3(x,y,dx,dy);
}
static void abilityFieldPose3(RoleMarker3 t){
    /* Twin steel posts and an open luminous grille, matching the old baked
       barrier: the ring remains a floor cue rather than the entire model. */
    for(int s=-1;s<=1;s+=2){
        V3 foot=rolePoint3(t,s*.39f,0,.055f);
        bar3(rolePoint3(t,s*.39f,0,.025f),foot,.078f,.067f,0x354652,VOL_SOLID,8);
        bar3(foot,rolePoint3(t,s*.39f,0,.55f),.055f,.048f,0x62717d,VOL_SOLID,8);
        bar3(rolePoint3(t,s*.39f,0,.55f),rolePoint3(t,s*.39f,0,.576f),.053f,.044f,0x82d0dc,VOL_LAMP,8);
        for(int k=-1;k<=1;k+=2)
            bar3(rolePoint3(t,s*.39f,k*.048f,.12f),rolePoint3(t,s*.39f,k*.048f,.49f),
                 .008f,.008f,0x78bfc9,VOL_LAMP,5);
    }
    for(int i=0;i<6;i++){
        float v=-.32f+.128f*i;
        bar3(rolePoint3(t,v,0,.105f),rolePoint3(t,v,0,.53f),.0055f,.0055f,0x427b90,VOL_LAMP,4);
    }
    for(int i=0;i<5;i++){
        float z=.12f+i*.095f;
        bar3(rolePoint3(t,-.36f,0,z),rolePoint3(t,.36f,0,z),.006f,.006f,
             i==0?0x81d3e5:0x407891,VOL_LAMP,4);
    }
}
static void abilityField3(float x,float y){abilityFieldPose3(roleMarker3(x,y));}
#include "field_operator7.h"
typedef struct {RoleMarker3 marker;int echo;} OpWorld7;
static void worldFace7(void *ctx,OpPoint7 p,OpPoint7 q,OpPoint7 r,unsigned color){
    OpWorld7 *w=ctx;RoleMarker3 m=w->marker;
    if(w->echo)color=mixPaint3(color,0x6689b2,56);
    cap3(rolePoint3(m,p.y,p.x,p.z),rolePoint3(m,q.y,q.x,q.z),rolePoint3(m,r.y,r.x,r.z),
         color,w->echo?VOL_LAMP:VOL_SOLID);
}
static void abilityDoublePose3(RoleMarker3 t){
    OpWorld7 echo={t,1};
    operatorMesh7((OpMesh7){worldFace7,&echo},2,clock3*2.2f,0);
    float scan=.09f*sinf(clock3*4.f);
    float pulse=.5f+.5f*sinf(clock3*4.f);
    unsigned band=mixPaint3(0x718aa9,0xa2b9db,(int)(28.f*pulse));
    /* Horizontal scan bands around the body echo the baked sprite's
       interference marks. They remain attached to the model as it moves. */
    for(int i=0;i<5;i++){
        float z=.465f+.041f*i+scan*.13f;
        float radius=.104f+.021f*i*.25f;
        bar3(rolePoint3(t,0,0,z),rolePoint3(t,0,0,z+.005f),radius,radius,band,VOL_LAMP,8);
    }
}
static void abilityDouble3(float x,float y){abilityDoublePose3(roleMarker3(x,y));}
#include "tutorial.h"
static void scenery3(void){
    if(trainingMode && guideMode){
        float x=posX,y=posY;
        TutorialTarget(&x,&y);
        if(x>0 && y>0 && (x-posX)*(x-posX)+(y-posY)*(y-posY)>.36f){
            VolumeGround(x,y,.42f,0x80e4c6,1);VolumeBeacon(x,y);
        }
        for(int x=4;x<32;x+=2)if(!worldMap[18][x])
            VolumeGround(x+.5f,18.5f,.12f,0x538e88,0);
    }
    SpriteDrawEntry list[MAX_SPRITES];
    StoryDecoration story[STORY_DRAW_COUNT];
    int n=CollectStoryVisuals(list,0,story);
    n=CollectSpriteScenery(list,n);
    for(int i=0;i<n;i++){
        if(list[i].d2>196)continue;
        int k=list[i].idx;
        switch(list[i].kind){
        case 0:{
            Container *c=&containers[k];
            if(c->mimicHost)break;
            unsigned tint=levelEvent==EV_SUPPLY&&c->content==EVENT_CACHE_CONTENT?0x68efaf:lamps3[SceneMaterialAt((int)c->x,(int)c->y)];
            if(CanityRules256Active())container3_visual(c,k,tint);
            else case3(c->x,c->y,0,c->searched,c->locked&&!c->searched,tint);
            break;}
        case 12:{
            if(hiddenIn==k || AirBooth(k))break;
            float x=hideSpots[k].x,y=hideSpots[k].y;
            shelter3_visual(x,y,SceneMaterialAt((int)x,(int)y),k);
            break;}
        case 15:{
            Mimic *m=&mimics[k];
            if(m->state!=MIM_ANGRY){
                int host=m->containerIdx;
                unsigned tint=lamps3[SceneMaterialAt((int)m->x,(int)m->y)];
                if(CanityRules256Active()&&host>=0&&host<containerCount){
                    Container disguise=containers[host];disguise.x=m->x;disguise.y=m->y;disguise.searched=0;
                    container3_visual(&disguise,host,tint);
                }else case3(m->x,m->y,.006f*(1+sinf(m->breathPh)),0,
                           host>=0&&host<containerCount&&containers[host].locked,tint);
            }
            break;}
        case 16:room3(&roomProps[k]);break;
        case 17:gate3(hatches[k].x,hatches[k].y,HatchOpen01(k),0,HatchLampRGB(hatches[k].themeId));break;
        case STORY_DRAW_ENTRY:story3(story[k]);break;
        }
    }
    for(int i=0;i<grid257.count;i++){
        int start=CircuitPost(i);
        if(start>=0 && near3(start%MAP_WIDTH+.5f,start/MAP_WIDTH+.5f,10))
            feedPost(EmitVolumeFixture,NULL,i);
        Relay257 r=grid257.panel[i];
        if(!near3(r.x,r.y,13))continue;
        SpatialAnchor mount={.x=r.x,.y=r.y,.recess=r.recess,.yawDeg=90.f*r.face,
                             .mountLayer=MOUNT_WALL_INSET,.supportKind=SUPPORT_WALL_INSET};
        if(!CircuitPanelIsBreaker(i))
            FixtureBreakerGeometry(EmitVolumeFixture,NULL,r.x,r.y,&mount,CircuitPanelDone(i),SceneMaterialAt((int)r.x,(int)r.y));
        float fx=cosf(r.face*1.5707963f),fy=sinf(r.face*1.5707963f);
        float x=r.x+fx*(r.recess?.03f:.18f),y=r.y+fy*(r.recess?.03f:.18f);
        unsigned lamp=CircuitPanelDone(i)?0x62e5c0:CircuitPanelReady(i)?CircuitWireColor(CircuitIndependent()?i:0):0x5b5044;
        if(CircuitIsolated())lamp=relayBeacon(i);
        if(CircuitIndependent()){
            float lane=CircuitIsolated()?0.f:(i-1)*.065f;
            V3 inlet=v3((int)r.x+.5f+(r.recess?fx:0)+lane,(int)r.y+.5f+(r.recess?fy:0)+lane,.021f);
            V3 shoe=v3(x+fx*.08f,y+fy*.08f,.035f);
            unsigned wire=CircuitPanelDone(i)?0x549b82:CircuitWireColor(i);
            bar3(inlet,shoe,.019f,.018f,wire,VOL_LAMP,5);
            bar3(shoe,v3(shoe.x,shoe.y,.38f),.018f,.018f,wire,VOL_LAMP,5);
        }
        for(int j=0;j<=i;j++){
            float off=(j-i*.5f)*.083f;
            slab3(v3(x+fy*off,y-fx*off,1.06f),.046f,.046f,.083f,lamp,(!CircuitPanelReady(i)&&!CircuitPanelDone(i))?VOL_SOLID:VOL_LAMP);
        }
        if(CircuitPanelReady(i) || CircuitIsolated()){
            float travel=CircuitIsolated()?(CircuitPanelDone(i)?1:CircuitPressure(i)):
                (hoverKind==2 && hoverIndex==i?fminf(1,holdTimer/CircuitHold()):0);
            float z=.41f+.25f*travel;
            bar3(v3(x,y,.51f),v3(x+fx*.095f,y+fy*.095f,z),.021f,.021f,0x958463,VOL_SOLID,7);
            bar3(v3(x+fx*.095f+fy*.10f,y+fy*.095f-fx*.10f,z),v3(x+fx*.095f-fy*.10f,y+fy*.095f+fx*.10f,z),.025f,.025f,lamp,VOL_LAMP,8);
        }
    }
    if(breaker.active&&near3(breaker.x,breaker.y,16)){
        const SpatialAnchor *a=SpatialAnchorFind(ANCHOR_BREAKER,0);
        if(CircuitIsolated())mainPanel(EmitVolumeFixture,NULL,a);
        else if(a&&a->recess)FixtureBreakerGeometry(EmitVolumeFixture,NULL,breaker.x,breaker.y,a,breakerOpen,SceneMaterialAt((int)breaker.x,(int)breaker.y));
        else switchboard3(breaker.x,breaker.y,breakerOpen);
    }
    AirDoor door;
    if(!AirNative() && AirGetDoor(1,&door) && near3(door.x,door.y,16) && air.phase<AIR_OPEN)wallPortal3(door,0,1);
    if(AirHasAnnex() || (AirNative() && AirArriving())){
        /* The world mesh already owns both sides of the door. */
    }else if(AirGetDoor(0,&door)){
        if(!(AirP6External()&&(isEndlessRun || currentLevel<Sys256RunLastFloor())) && AirEntryOpening()<=0 && near3(door.x,door.y,16))wallPortal3(door,breakerOpen && ProtocolExitReady(),0);
    }else if(near3(exitX,exitY,16)&&Dist2(posX,posY,exitX,exitY)>.20f){
        int open=breakerOpen&&ProtocolExitReady();
        gate3(exitX,exitY,open?CircuitGateLift():0.f,1,open?0x65ffac:0xdf5040);
    }
    if(safeRoom.active){
        VolumeGround(safeRoom.x,safeRoom.y,.77f,0x72dbc4,1);
        if(Dist2(posX,posY,safeRoom.x,safeRoom.y)>=1.69f){
            VolumeBeacon(safeRoom.x,safeRoom.y);
            glow3(v3(safeRoom.x,safeRoom.y,.31f),.08f,0x60f2ba);
        }
    }
    for(int k=0;k<PROTOCOL_DEVICE_COUNT;k++){
        float x,y;
        int state=k==3?ProtocolAbilityMarker(&x,&y):ProtocolProp(k,&x,&y);
        if(!state||!near3(x,y,15))continue;
        if(k==PROTOCOL_TRACE){
            VolumeGround(x,y,.54f,0x65cdee,0);
            if(state==1)abilityField3(x,y);
            else if(state==2)abilityDouble3(x,y);
        }
        else device3(x,y,.89f,protocolRun.story+k,state==2?0x75deb2:0xf3a24f);
    }
    float x,y,value;
    int trial=ProtocolTrialVisual(&x,&y,&value);
    if(trial)device3(x,y,.92f,trial,0x75bbed);
    if(TacticalJammerEffect(&x,&y)>0)VolumeGround(x,y,.64f,0x98beef,1);
    if(phasePlaced)VolumeBeacon(phaseX,phaseY);
    if(CanityRules256Active()){
        const EnvSpatialGate *sg=Env256SpatialGateState();
        if(sg&&sg->active){
            if(near3(sg->ax,sg->ay,15))spatialGatePad3(sg->ax,sg->ay,sg->usesLeft,sg->cooldown,EnvP5BlockedGateEnd()==1);
            if(near3(sg->bx,sg->by,15))spatialGatePad3(sg->bx,sg->by,sg->usesLeft,sg->cooldown,EnvP5BlockedGateEnd()==2);
        }
        float sealX,sealY;
        if(Env256SealPosition(&sealX,&sealY)&&near3(sealX,sealY,14)){
            for(int i=-1;i<=1;i+=2)for(int j=-1;j<=1;j+=2){
                float a=sealX+i*.42f,b=sealY+j*.42f;
                block3(a,b,.42f,.082f,.082f,.84f,0x42484a);
                slab3(v3(a,b,.8f),.09f,.09f,.065f,0xd6974b,VOL_LAMP);
                for(int k=0;i==j && k<2;k++){
                    block3(sealX,b,.32f+k*.32f,.85f,.045f,.084f,0x977348);
                    block3(a,sealY,.32f+k*.32f,.045f,.85f,.084f,0x977348);
                }
            }
        }
        if(EnvP1FloorActive())for(int k=0;k<24;k++){
            float x,y,a;if(EnvP1WetPrint(k,&x,&y,&a)&&near3(x,y,6))
                Fixture260Print(EmitVolumeFixture,NULL,k,x,y,a);
        }
        int envN=Env256WorldObjectCount();
        for(int i=0;i<envN;i++){
            const EnvWorldObject *eo=Env256WorldObjectAt(i);
            if(!eo||!eo->active)continue;
            if(eo->kind==ENV_OBJ_BROADCAST&&eo->p1.pairX>0&&near3(eo->p1.pairX,eo->p1.pairY,14))
                Fixture260Speaker(EmitVolumeFixture,NULL,(FixtureBasis){eo->p1.pairX,eo->p1.pairY,0,1},eo->state==2);
            if(near3(eo->x,eo->y,14)){
                envObject3(eo);
                if(eo->kind==ENV_OBJ_MOVABLE_SHELF&&eo->p1.stableId){
                    float x,y;
                    if(Dist2(posX,posY,eo->x,eo->y)<3.24f&&EnvP1ShelfPreview(i,posX,posY,&x,&y,NULL))
                        Fixture260ShelfArrow(EmitVolumeFixture,NULL,eo,x,y);
                    if(eo->state)Fixture260Scuff(EmitVolumeFixture,NULL,eo);
                }
            }
        }
    }
    EvolutionDrawWorld();TacticalDrawWorld();
}
