/* Render-only architecture. All coordinates are local to one EXISTING solid border.
 * u follows the border, v goes from floor to soffit, d points INTO solid masonry.
 * The back of every spall is closed: these are not new doors or sight lines. */
typedef struct { V3 base;float tx,ty,height; int mat; unsigned face,seed; } WallFace3;
typedef struct {float u,v,d;} WallPt3;
typedef struct {unsigned core,lip,patch,vein;} WallStone3;
static const WallStone3 wallStone3[THEME_COUNT]={
    {0x89604e,0xb9a491,0xad9c81,0x534039}, /* loose lime render / red brick */
    {0x66666a,0x918e83,0x899090,0x483d3a}, /* prison, cold aggregate and steel */
    {0x59312b,0xaa7056,0x846454,0x32181c}, /* charred, split timber panels */
    {0x8e7c65,0xbbbcaa,0xb2c1af,0x675d53}, /* chipped ward enamel */
    {0x566e7b,0xa5c3c9,0x839ba8,0x475763}, /* frost-split layers */
    {0x7b4b32,0xb08556,0x86857a,0x483b36}, /* rusty sheet steel */
    {0x643d42,0x9f7167,0x927366,0x422735}  /* scar tissue over mineral wall */
};
static unsigned wallHash3(unsigned h){
    h^=h>>16;h*=0x7feb352du;h^=h>>15;h*=0x846ca68bu;return h^(h>>16);
}
static float wallNoise3(unsigned seed,int n){
    return (wallHash3(seed+0x9e3779b9u*(unsigned)(n+1))&1023u)*(1.f/1023.f);
}
static V3 wallWorld3(WallFace3 f,WallPt3 p){
    return v3(f.base.x+f.tx*p.u+f.ty*p.d,f.base.y+f.ty*p.u-f.tx*p.d,p.v*f.height);
}
static void wallQuad3(WallFace3 f,WallPt3 a,WallPt3 b,WallPt3 c,WallPt3 d,unsigned ink,int mat){
    const int start=vertCount;
    quad3(wallWorld3(f,a),wallWorld3(f,b),wallWorld3(f,c),wallWorld3(f,d),ink,mat);
    if(vertCount!=start+6 || mat>=VOL_SOLID)return;
    /* Continuous UVs: inserting a cavity must not shrink the old bricks. */
    WallPt3 p[6]={a,b,c,a,c,d};
    for(int i=0;i<6;++i){verts[start+i].u=p[i].u;verts[start+i].v=1-p[i].v;}
}
static void wallRect3(WallFace3 f,float x,float y,float X,float Y,float d,unsigned ink,int mat){
    wallQuad3(f,(WallPt3){x,y,d},(WallPt3){X,y,d},(WallPt3){X,Y,d},(WallPt3){x,Y,d},ink,mat);
}
static void wallStroke3(WallFace3 f,float x,float y,float X,float Y,float w,float d,unsigned ink){
    float dx=X-x,dy=(Y-y)*f.height;
    float k=w/sqrtf(fmaxf(.00001f,dx*dx+dy*dy)),u=-dy*k,v=dx*k/f.height;
    wallQuad3(f,(WallPt3){x+u,y+v,d},(WallPt3){X+u,Y+v,d},
                (WallPt3){X-u,Y-v,d},(WallPt3){x-u,y-v,d},ink,VOL_SOLID);
}
static void wallCrack3(WallFace3 f,float u,float v,float h){
    unsigned ink=wallStone3[f.mat/3].vein;
    float x=u,y=v;
    for(int i=0;i<5;i++){
        float X=x+(wallNoise3(f.seed,i+37)-.52f)*.115f,Y=y+h*(.13f+.08f*wallNoise3(f.seed,i+55));
        wallStroke3(f,x,y,X,Y,(.006f-i*.0007f),-.003f,ink);
        if(i==2)wallStroke3(f,X,Y,X+.048f,Y+h*.12f,.0028f,-.0035f,ink);
        x=X;y=Y;
    }
}
/* The outline is an irregular octagon, with a slanted bevel, cavity walls and
 * an opaque crumbled back. No overlaid intact front plane, no black decals.
 * Bare walls between injuries give the player visual resting places. */
static void wallSpall3(WallFace3 f,int deep){
    static const float x[8]={-.72f,0,.68f,1,.61f,-.06f,-.79f,-1};
    static const float y[8]={-.68f,-1,-.71f,-.08f,.76f,1,.64f,.08f};
    static const WallPt3 edge[8]={{0,0,0},{.5f,0,0},{1,0,0},{1,.5f,0},{1,1,0},{.5f,1,0},{0,1,0},{0,.5f,0}};
    const int t=f.mat/3;
    float U=.34f+.32f*wallNoise3(f.seed,1), V=.30f+.40f*wallNoise3(f.seed,2);
    float w=(deep?.175f:.155f)+.115f*wallNoise3(f.seed,3);
    float h=(t==5?.075f:.110f)+.12f*wallNoise3(f.seed,4);
    /* Not every injury is the same badge at eye level: coarse impact,
       narrow running split, or scraped-away horizontal skirting. */
    unsigned shape=wallHash3(f.seed^0x2513u)%3;
    if(shape==1){w*=.53f;h*=1.17f;}
    else if(shape==2){w*=1.12f;h*=.58f;}
    w=fminf(w,(fminf(U,1-U)-.014f)/1.35f);
    h=fminf(h,(fminf(V,1-V)-.014f)/1.12f);
    float slant=(wallNoise3(f.seed,75)-.5f)*.45f;
    float depth=deep?.074f+.058f*wallNoise3(f.seed,5):.017f+.018f*wallNoise3(f.seed,5);
    WallPt3 rim[8],inside[8];
    for(int i=0;i<8;i++){
        float n=.70f+.39f*wallNoise3(f.seed,i+8),shrink=(deep?.74f:.83f)+.09f*wallNoise3(f.seed,i+16);
        float xp=x[i]+y[i]*slant;
        rim[i]=(WallPt3){U+xp*w*n,V+y[i]*h*n,0};
        inside[i]=(WallPt3){U+xp*w*n*shrink+.009f,V+y[i]*h*n*shrink-.009f,depth};
    }
    WallStone3 s=wallStone3[t];
    for(int i=0;i<8;i++){
        int j=(i+1)&7;
        wallQuad3(f,edge[i],edge[j],rim[j],rim[i],f.face,f.mat);
        unsigned lip=mixPaint3(s.lip,s.vein,46+(int)(wallNoise3(f.seed,i+24)*38));
        wallQuad3(f,rim[i],rim[j],inside[j],inside[i],lip,VOL_SOLID);
    }
    /* Use six fan triangles represented as three quads; all vertices on
     * the back are coplanar. The substrate marks therefore can't leak rays. */
    for(int i=1;i<=5;i+=2)
        wallQuad3(f,inside[0],inside[i],inside[i+1],inside[i+2],mixPaint3(s.core,s.vein,deep?44:31),VOL_SOLID);
    /* Within the central half of the octagon: family-specific exposed layer.
     * Clay courses/ward grout, bent ties, burnt strata, frost facets, ribbing. */
    float d=depth-.0025f;
    if(t==0){ /* Individual broken headers are different depths, laid on an opaque mortar bed.
                * The exposed courses stay inside the central half of the ragged cavity. */
        static const float xl[3]={-.46f,-.01f,-.28f},xr[3]={-.05f,.41f,.26f};
        for(int k=0;k<3;k++){
            float b=k==2?.035f:-.27f,top=k==2?.30f:-.01f;
            float d0=d-.001f-.004f*wallNoise3(f.seed,126+k);
            unsigned brick=mixPaint3(s.core,0xbe8c64,12+(int)(wallNoise3(f.seed,133+k)*35.f));
            wallRect3(f,U+w*xl[k],V+h*b,U+w*xr[k],V+h*top,d0,brick,VOL_SOLID);
            wallRect3(f,U+w*xl[k],V+h*(top-.035f),U+w*xr[k],V+h*top,d0-.0008f,mixPaint3(brick,s.lip,32),VOL_SOLID);
        }
    }else if(t==3){
        wallStroke3(f,U-w*.51f,V,U+w*.52f,V+.004f,.006f,d,s.vein);
        wallStroke3(f,U-w*.18f,V,U-w*.18f,V+h*.43f,.005f,d,s.vein);
        wallStroke3(f,U+w*.26f,V-h*.41f,U+w*.26f,V,.005f,d,s.vein);
    }else if(t==1||t==5){
        for(int i=0;i<2;i++){
            float u=U+(i?.22f:-.28f)*w;
            wallStroke3(f,u,V-h*.48f,u+.017f,V+h*.51f,t==1?.009f:.014f,d,s.vein);
            wallStroke3(f,u+.004f,V-h*.38f,u+.017f,V+h*.36f,.0035f,d-.0025f,s.lip);
        }
    }else{
        for(int i=0;i<3;i++){
            float v=V+(i-1)*h*.25f;
            wallStroke3(f,U-w*.42f,v,U+w*.35f,v+(t==4?.037f:t==6?-.021f:.014f),.0045f,d,s.vein);
        }
    }
}
static void wallMend3(WallFace3 f){
    const int t=f.mat/3;
    float u=.16f+.14f*wallNoise3(f.seed,2),v=.24f+.19f*wallNoise3(f.seed,5);
    float w=.28f+.26f*wallNoise3(f.seed,6),h=.17f+.19f*wallNoise3(f.seed,7);
    WallStone3 s=wallStone3[t];
    if(t==1||t==4||t==5){
        wallRect3(f,u-.008f,v-.006f,u+w+.008f,v+h+.009f,-.003f,s.vein,VOL_SOLID);
        wallRect3(f,u,v,u+w,v+h,-.006f,mixPaint3(s.patch,s.vein,52),VOL_SOLID);
        for(int i=0;i<3;i++){ /* old brush lines on the newly cut sheet */
            float Y=v+h*(.26f+.17f*i),X=u+w*(.13f+.14f*wallNoise3(f.seed,i+86));
            wallStroke3(f,X,Y,X+w*(.32f+.16f*wallNoise3(f.seed,i+89)),Y+.006f,.0025f,-.008f,mixPaint3(s.patch,s.vein,62));
        }
        for(int i=0;i<4;i++){
            float X=u+((i&1)?w-.026f:.022f),Y=v+((i&2)?h-.021f:.018f);
            wallRect3(f,X,Y,X+.010f,Y+.007f,-.008f,s.lip,VOL_SOLID);
        }
    }else{
        WallPt3 a={u-.018f,v+.008f,-.002f},b={u+w,v+.023f,-.002f},
                c={u+w-.035f,v+h,-.002f},d={u+.012f,v+h-.006f,-.002f};
        wallQuad3(f,a,b,c,d,mixPaint3(s.patch,s.vein,47),VOL_SOLID);
        for(int i=0;i<3;i++){
            float Y=v+.04f+i*h*.2f,U=u+.058f+.07f*wallNoise3(f.seed,i+91);
            wallStroke3(f,U,Y,U+w*.39f,Y+.006f,.0024f,-.005f,mixPaint3(s.patch,s.vein,58));
        }
    }
}
#include "volume_wall_narratives.inc"
static unsigned wallSeed3(int x,int y,int side,int family){
    return wallHash3((unsigned)x*0x9e3779b9u^(unsigned)y*0x85ebca6bu^(unsigned)side*0xc2b2ae35u^(unsigned)family*0x27d4eb2fu);
}
static void wallFinish3(V3 a,V3 b,float roof,int mat,unsigned seed){
    unsigned variation=seed%100u;
    WallFace3 f={a,b.x-a.x,b.y-a.y,roof,mat,mixPaint3(0xffffff,shell3[mat/3],8+(int)((seed>>9)%18)),seed};
    /* Preserve story-specific set dressing. In the themed runs, the material
     * determines what actually ages: a picture doesn't grow out of a freezer
     * and an organic membrane cannot appear in a ward. A large proportion
     * of quiet walls is deliberate, particularly in the portrait gallery. */
    int family=mat/3;
    if(family==0||storyMaterialActive){
        if(variation>=71){wallSpall3(f,variation>=88);return;}
        wallRect3(f,0,0,1,1,0,f.face,mat);
        if(variation>=53)wallCrack3(f,.30f+.40f*wallNoise3(seed,3),.18f+.18f*wallNoise3(seed,2),.42f+.21f*wallNoise3(seed,1));
        else if(variation>=34)wallMend3(f);
        return;
    }
    wallRect3(f,0,0,1,1,0,f.face,mat);
    static const unsigned threshold[THEME_COUNT]={0,60,72,54,58,68,53};
    if(variation>=threshold[family])wallNarrative3(f,variation);
    else if(variation>=44 && family!=6)wallCrack3(f,.32f+.34f*wallNoise3(seed,3),.22f+.15f*wallNoise3(seed,2),.27f);

}

/* Continuous skirting/soffit: the backing sits inside the solid map cell.
 * At internal joints between collinear rails the two end faces coincide and
 * cannot be seen; retain true end caps at turns, doors and gaps. */
static int wallRunContinues3(int x,int y,int dx,int dy){
    if(x<=0||y<=0||x>=MAP_WIDTH-1||y>=MAP_HEIGHT-1)return 0;
    return !worldMap[y][x]&&worldMap[y+dy][x+dx]>0
        &&Dist2(x+.5f,y+.5f,posX,posY)<=72&&near3(x+.5f,y+.5f,21);
}
static void wallTrim3(V3 a,V3 b,float lo,float hi,unsigned ink,int capA,int capB){
    float nx=b.y-a.y,ny=a.x-b.x;
    V3 o=v3(a.x-.026f*nx,a.y-.026f*ny,lo),O=v3(b.x-.026f*nx,b.y-.026f*ny,lo);
    V3 i=v3(a.x+.002f*nx,a.y+.002f*ny,lo),I=v3(b.x+.002f*nx,b.y+.002f*ny,lo);
    V3 up=v3(0,0,hi-lo),p=plus3(o,up),P=plus3(O,up),q=plus3(i,up),Q=plus3(I,up);
    quad3(o,O,P,p,ink,VOL_SOLID);quad3(p,P,Q,q,ink,VOL_SOLID);quad3(i,I,O,o,ink,VOL_SOLID);
    if(capA)quad3(i,o,p,q,ink,VOL_SOLID);
    if(capB)quad3(O,I,Q,P,ink,VOL_SOLID);
}
