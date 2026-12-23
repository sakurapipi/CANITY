#define CANITY_NARRATIVE_WALLS4 1
/* A mark describes what this wall used to do, not just what colour it was.
 * The field is local to a single sealed wall. Objects are not placed in the
 * world or registered as clues/cover, and don't borrow gameplay randomness.
 * Shallow relief is lit by the same beam as the wall; nothing is emissive. */
typedef struct { WallFace3 wall; float x,y,w,h; } Scar3;
static WallPt3 onScar3(Scar3 s,float x,float y,float d){
    return (WallPt3){s.x+x*s.w,s.y+y*s.h,d};
}
static void scarQuad3(Scar3 s,float x,float y,float X,float Y,float a,float b,float A,float B,
                      float dl,float dr,unsigned ink){
    wallQuad3(s.wall,onScar3(s,x,y,dl),onScar3(s,X,Y,dr),onScar3(s,a,b,dr),onScar3(s,A,B,dl),ink,VOL_SOLID);
}
static void scarRect3(Scar3 s,float x,float y,float X,float Y,float d,unsigned ink){
    scarQuad3(s,x,y,X,y,X,Y,x,Y,d,d,ink);
}
static void scarLine3(Scar3 s,float x,float y,float X,float Y,float wide,float d,unsigned ink){
    wallStroke3(s.wall,s.x+x*s.w,s.y+y*s.h,s.x+X*s.w,s.y+Y*s.h,wide*s.w,d,ink);
}
/* A sprung steel door skin: sheared strip curls away from its dark shadow,
 * reveals layered oxide at the cut, with two rivets left holding the sheet. */
static void sprungSteel3(Scar3 s,int severe){
    float x=severe?.52f:.67f,tilt=severe?.18f:.08f;
    scarQuad3(s,.09f,.17f,.91f,.21f,.94f,.83f,.07f,.83f,-.002f,-.002f,0x403c38);
    scarQuad3(s,.10f,.21f,x,.22f,x+.05f,.80f,.10f,.81f,-.004f,-.004f,0x6d7373);
    scarQuad3(s,x,.22f,.86f,.26f,.88f,.77f,x+.05f,.80f,-.006f,-.014f,0x7d807a);
    scarQuad3(s,.86f,.26f,.86f+tilt*.35f,.32f,.90f,.78f,.88f,.77f,-.014f,-.003f,0x6b4e3d);
    scarLine3(s,.14f,.76f,x+.015f,.76f,.008f,-.007f,0xb2aea1);
    for(int k=0;k<2;k++){float y=.30f+k*.38f;scarRect3(s,.14f,y,.177f,y+.029f,-.008f,0x45494a);}
    for(int j=0;j<3;j++){float q=.36f+.13f*j;
        scarLine3(s,x+.09f,q,x+.19f,q+.012f,.004f,-.015f,0x6a6d66);}
    if(severe){scarLine3(s,.78f,.24f,.75f,.06f,.023f,-.003f,0x80563f);
        scarLine3(s,.78f,.13f,.77f,.045f,.007f,-.004f,0x9b6f46);}
}
/* A ruined painting, not a collectible: an old bust survives on just one
 * half of the canvas. A second pose leaves only the laths and scraps. */
static void tornPortrait3(Scar3 s,int severe){
    unsigned wood=0x5d432e,edge=0x947855;
    scarRect3(s,.07f,.08f,.94f,.95f,-.003f,0x3e342a);
    scarRect3(s,.15f,.16f,.86f,.87f,-.004f,0x5a4c39);
    for(int k=0;k<3;k++)scarLine3(s,.16f,.25f+.24f*k,.86f,.27f+.24f*k,.010f,-.005f,0x897356);
    float a=severe?.54f:.68f;
    scarQuad3(s,.17f,.18f,.39f,.21f,a,.85f,.17f,.86f,-.007f,-.007f,0x6c705e);
    scarQuad3(s,.38f,.21f,.47f,.33f,a+.08f,.83f,a,.85f,-.009f,-.006f,0x978c70);
    scarQuad3(s,.24f,.19f,.43f,.24f,.46f,.44f,.32f,.47f,-.010f,-.010f,0x474238);
    scarQuad3(s,.31f,.46f,.43f,.46f,.45f,.62f,.32f,.63f,-.010f,-.010f,0x534b3f);
    scarQuad3(s,.32f,.62f,.45f,.60f,.40f,.67f,.35f,.68f,-.010f,-.010f,0x534b3f);
    /* Empty collar, rubbed cheek and lapel beneath the torn varnish. */
    scarQuad3(s,.322f,.575f,.393f,.558f,.417f,.602f,.35f,.615f,-.011f,-.011f,0x8a795e);
    scarQuad3(s,.33f,.552f,.39f,.534f,.376f,.50f,.338f,.508f,-.011f,-.011f,0x78674f);
    scarQuad3(s,.30f,.464f,.39f,.43f,.353f,.397f,.315f,.418f,-.0115f,-.0115f,0xa39875);
    scarLine3(s,.28f,.40f,.346f,.29f,.012f,-.012f,0x73705a);
    /* Hanging threads follow the ragged diagonal; not a painted outline. */
    for(int j=0;j<3;j++){float u=.47f+j*.025f,v=.36f+j*.065f;
        scarLine3(s,u,v,u-.011f,v-.050f,.0035f,-.012f,0x9c8d6d);}
    scarLine3(s,.09f,.11f,.91f,.11f,.032f,-.012f,wood);scarLine3(s,.11f,.11f,.11f,.92f,.025f,-.012f,edge);
    scarLine3(s,.09f,.92f,.91f,.92f,.025f,-.012f,edge);
    scarLine3(s,.90f,.92f,.90f,severe?.62f:.13f,.024f,-.012f,wood);
}
/* Old tile and lifted paint: remaining tile has a glazed edge; drips follow
 * gravity from the leaking joint, not random freckles over the whole wall. */
static void flakedEnamel3(Scar3 s,int severe){
    scarQuad3(s,.08f,.54f,.31f,.50f,.48f,.77f,.11f,.84f,-.002f,-.002f,0x798273);
    scarQuad3(s,.31f,.50f,.62f,.41f,.90f,.74f,.48f,.77f,-.002f,-.002f,0x888372);
    scarQuad3(s,.40f,.61f,.69f,.58f,.90f,.74f,.48f,.77f,-.011f,-.003f,0xa1a48e);
    scarQuad3(s,.40f,.61f,.69f,.58f,.64f,.54f,.46f,.565f,-.011f,-.005f,0x706554);
    for(int i=0;i<(severe?4:2);i++){
        float x=.22f+i*.13f,y=.53f-.05f*i,stop=.06f+.21f*wallNoise3(s.wall.seed,i+144);
        scarQuad3(s,x,stop,x+.010f,stop+.017f,x+.033f,y,x-.005f,y,-.003f,-.003f,i&1?0x7e7662:0x928871);
    }
    scarLine3(s,.12f,.72f,.31f,.68f,.009f,-.005f,0x5c655c);
    for(int k=0;k<3;k++){float u=.19f+.09f*k,y=.79f-.025f*k;
        scarQuad3(s,u,y,u+.035f,y-.006f,u+.05f,y+.012f,u+.009f,y+.024f,-.006f,-.004f,0xa4a187);}
}
/* Forked fracture through dull ice. Only the lit flank catches the torch;
 * the thin recessed shadow makes the crack readable in monochrome. */
static void crazedIce3(Scar3 s,int severe){
    static const float x[]={.06f,.26f,.40f,.54f,.73f,.93f},y[]={.18f,.38f,.37f,.63f,.71f,.89f};
    for(int i=0;i<5;i++){
        scarLine3(s,x[i],y[i],x[i+1],y[i+1],.017f-i*.0015f,-.003f,0x3d555f);
        scarLine3(s,x[i],y[i]+.014f,x[i+1],y[i+1]+.014f,.006f,-.005f,0xa0b3af);
    }
    scarLine3(s,.40f,.37f,.56f,.29f,.009f,-.004f,0xa0b3ba);
    if(severe){scarLine3(s,.56f,.29f,.71f,.31f,.007f,-.004f,0xa0b3ba);
        scarQuad3(s,.54f,.63f,.65f,.68f,.68f,.84f,.64f,.80f,-.006f,-.003f,0xa5b8ba);}
}
/* Narrow section of rusty steam line. Cylindrical highlight, crimped collar
 * and stain at the split read as one repair history, not a hole decal. */
static void weepingMain3(Scar3 s,int severe){
    scarLine3(s,.05f,.64f,.91f,.64f,.07f,-.002f,0x433c32);
    scarLine3(s,.06f,.66f,.90f,.66f,.052f,-.007f,0x936746);
    scarLine3(s,.055f,.69f,.91f,.69f,.013f,-.010f,0xb18a61);
    for(int i=0;i<2;i++){float x=.27f+.44f*i;
        scarRect3(s,x-.035f,.54f,x+.036f,.77f,-.013f,0x575852);
        scarLine3(s,x-.011f,.55f,x-.011f,.755f,.009f,-.015f,0x99947a);}
    scarLine3(s,.57f,.61f,.63f,.72f,.018f,-.012f,0x514034);
    scarQuad3(s,.60f,.22f,.64f,.25f,.62f,.57f,.55f,.59f,-.003f,-.003f,0x886042);
    if(severe)scarLine3(s,.605f,.28f,.59f,.06f,.013f,-.004f,0x966a46);
}
/* Sutured membrane. Seeded slow pressure wave moves only the fold's ridge;
 * both edges stay anchored. No lights, RNG, simulation or collision writes. */
static void livingSeam3(Scar3 s,int severe){
    enum{N=7};WallPt3 left[N],crest[N],right[N];
    float phase=(float)g_timeSec*1.60f+6.0f*wallNoise3(s.wall.seed,180);
    for(int i=0;i<N;i++){
        float t=i/(N-1.f),e=4.f*t*(1.f-t),bend=(t-.48f)*(t-.48f)*.70f;
        float pulse=.5f+.5f*sinf(phase-2.1f*t),u=.36f+.20f*t+bend+.018f*e*pulse;
        float w=.012f+(.125f+(.045f*pulse))*e*(severe?1.f:.73f);
        left[i]=onScar3(s,u-w,.06f+.89f*t,-.002f);
        crest[i]=onScar3(s,u+.024f*e,.06f+.89f*t,-.004f-e*(.005f+.006f*pulse));
        right[i]=onScar3(s,u+w*.66f,.06f+.89f*t,-.002f);
    }
    for(int i=0;i<N-1;i++){
        wallQuad3(s.wall,left[i],crest[i],crest[i+1],left[i+1],i&1?0x86564e:0x82554c,VOL_SOLID);
        wallQuad3(s.wall,crest[i],right[i],right[i+1],crest[i+1],i&1?0x56353a:0x5c3c40,VOL_SOLID);
    }
    /* Small tributaries curve into the swelling rim; dark clefts and a
     * restrained wet edge keep the raised tissue from reading as a flat leaf. */
    for(int i=1;i<6;i+=2){
        float y=.06f+.89f*i/6.f,u=(left[i].u-s.x)/s.w;
        scarLine3(s,u+.004f,y,u-.06f,y+.046f,.013f,-.003f,0x634246);
        scarLine3(s,u-.06f,y+.046f,u-.135f,y+.04f,.006f,-.003f,0x73504f);
        WallPt3 p=crest[i],q=crest[i+1];p.d-=.0006f;q.d-=.0006f;
        WallPt3 r=q,l=p;r.u-=.007f*s.w;l.u-=.010f*s.w;
        wallQuad3(s.wall,l,r,q,p,0x976a60,VOL_SOLID);
    }
    scarLine3(s,.30f,.51f,.18f,.42f,.013f,-.003f,0x754b46);
    scarLine3(s,.18f,.42f,.095f,.27f,.007f,-.003f,0x754b46);
}
static void wallNarrative3(WallFace3 f,unsigned v){
    int t=f.mat/3,hot=v>=72;float w=.54f+.36f*wallNoise3(f.seed,172),h=.37f+.37f*wallNoise3(f.seed,173);
    Scar3 s={f,.035f+(1.f-w-.07f)*wallNoise3(f.seed,174),
                 .07f+(1.f-h-.14f)*wallNoise3(f.seed,175),w,h};
    if(t==1)sprungSteel3(s,hot);
    else if(t==2)tornPortrait3(s,hot);
    else if(t==3)flakedEnamel3(s,hot);
    else if(t==4)crazedIce3(s,hot);
    else if(t==5)weepingMain3(s,hot);
    else if(t==6)livingSeam3(s,hot);
}

