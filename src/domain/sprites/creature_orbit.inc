/* C99 closed horizontal sections in actor space. Only the unmodified stock
 * atlas paints the front; every angle looks up the same material around the
 * section. This is not a rotating flat sprite or an offset copy of its face.
 * Each output pixel chooses at most one front-most part before compositing. */
#include "creature_turn_art.inc"

enum { ORBIT_TRACK=32, ORBIT_LOOKUP=512, ORBIT_PARTS=5 };
typedef struct {
    short lo,hi;  /* inclusive stock atlas run, preserved across the turn */
    float radius,bend,xScale; /* model radii and forward centre, stock units */
    int rigid;
    unsigned paint[ORBIT_TRACK];
} OrbitSection;
typedef struct {OrbitSection part[ORBIT_PARTS];} OrbitRow;
static OrbitRow *orbitRows[SPR_COUNT];
static float orbitRound[ORBIT_LOOKUP+1];
static unsigned char orbitAngle[65][65];
static int orbitLutReady;

static void BuildOrbitLut(void) {
    if(orbitLutReady)return;
    for(int i=0;i<=ORBIT_LOOKUP;i++){
        float x=2.f*i/ORBIT_LOOKUP-1;
        orbitRound[i]=sqrtf(fmaxf(0,1-x*x));
    }
    for(int y=0;y<=64;y++)for(int x=0;x<=64;x++)
        orbitAngle[y][x]=(unsigned char)((int)roundf(atan2f(x-32.f,y-32.f)*(128.f/3.14159265f))&255);
    orbitLutReady=1;
}
static float OrbitClamp(float v){return fminf(1.f,fmaxf(0,v));}
static float OrbitSmooth(float v){v=OrbitClamp(v);return v*v*(3.f-2.f*v);}
static float OrbitBump(float v,float centre,float size){
    return OrbitSmooth(1-fabsf(v-centre)/size);
}

/* Side cuts in the canonical 256-row rig coordinate system. Width and
 * depth are FULL model diameters and forward is model-local +Z. These mark
 * independent parts, not texture seams. Main/tall cuts follow the editable
 * reference and coincide with the current atlas's shoulder/rib/hip landmarks. */
typedef struct {short row; float width,depth,forward;} SculptCut;
typedef struct {
    float crown,rise,headDepth;
    short shoulder,hip,hand,knee;
    SculptCut cut[10];
} SculptRig;
static const SculptRig sculptRigs[8]={
  {51,25,.94f,83,177,199,214,
   {{80,45,16,3},{90,52,22,5},{104,54,31,10},{122,50,34,11},{138,42,28,8},
    {154,32,21,3},{164,28,17,1},{171,26,16,-4},{177,30,22,-6},{184,28,18,-5}}},
  {112,30,.94f,136,203,235,224,
   {{132,56,21,8},{141,65,30,11},{150,70,40,14},{161,71,42,13},{171,61,37,11},
    {181,55,33,6},{190,47,27,2},{197,43,24,-3},{204,47,30,-5},{212,44,25,-4}}},
  {24,17,1.05f,95,158,183,205,
   {{92,15,12,2},{103,20,16,5},{112,21,21,7},{118,21,22,8},{130,19,23,7},
    {145,15,17,3},{149,14,15,-1},{151,13,13,-3},{157,16,18,-5},{164,14,15,-4}}},
  {47,22,.96f,91,164,198,207,
   {{87,24,13,2},{100,30,17,3},{111,34,22,6},{126,31,24,6},{138,28,19,4},
    {151,20,16,1},{158,19,14,0},{163,21,15,-2},{169,22,18,-3},{175,20,15,-3}}},
  {83,18,.99f,104,178,202,215,
   {{100,35,18,2},{111,43,24,4},{123,46,28,7},{136,45,31,8},{148,41,28,6},
    {159,36,24,3},{166,33,23,2},{173,32,20,-2},{178,35,24,-4},{186,33,20,-3}}},
  {52,19,.95f,81,149,210,207,
   {{78,23,14,3},{87,26,17,5},{100,29,23,7},{112,27,24,8},{125,24,22,6},
    {137,21,18,2},{143,19,16,0},{149,21,14,-2},{157,23,16,-4},{165,24,16,-3}}},
  {59,32,.92f,89,159,177,205,
   {{86,48,19,4},{97,57,24,7},{108,63,34,9},{120,61,38,9},{132,59,34,7},
    {144,53,29,3},{151,50,25,1},{157,47,24,-1},{165,51,27,-3},{174,53,26,-3}}},
  {59,32,.92f,89,159,177,205,
   {{86,48,19,4},{97,57,24,7},{108,63,34,9},{120,61,38,9},{132,59,34,7},
    {144,53,29,3},{151,50,25,1},{157,47,24,-1},{165,51,27,-3},{174,53,26,-3}}},
};

/* Monotonic cubic interpolation avoids both staircase blends and oscillation
 * at a narrow waist. The tangent at a local extremum is deliberately zero. */
static float SculptSlope(float a,float b){
    return a*b>0 ? (2*a*b)/(a+b):0;
}
static float SculptCurve(const SculptCut* cut,int n,float row,int field){
    float v[10];
    for(int i=0;i<n;i++)v[i]=field==0?cut[i].width:field==1?cut[i].depth:cut[i].forward;
    if(row<=cut[0].row)return v[0];
    if(row>=cut[n-1].row)return v[n-1];
    int i=0;
    while(i+1<n-1 && row>cut[i+1].row)i++;
    float dx=cut[i+1].row-cut[i].row,x=(row-cut[i].row)/dx;
    float sec=(v[i+1]-v[i])/dx;
    float d0=i?SculptSlope((v[i]-v[i-1])/(cut[i].row-cut[i-1].row),sec):0;
    float d1=i+2<n?SculptSlope(sec,(v[i+2]-v[i+1])/(cut[i+2].row-cut[i+1].row)):0;
    return v[i]+(v[i+1]-v[i])*x*x*(3-2*x)+
                 d0*dx*x*(1-x)*(1-x)-d1*dx*x*x*(1-x);
}

static void SculptStockSection(OrbitSection* q,int family,int j,float v,int w,float r){
    q->xScale=1.f;
    if(family>=8)return; /* non-human shells retain their own anatomy */
    const SculptRig* rig=&sculptRigs[family];
    const float y=v*256.f,k=w*(1.f/256);
    float head=OrbitSmooth((rig->rise+3.f-fabsf(y-rig->crown))/(rig->rise*.34f));
    if(j==RELIEF_CENTRE && head>0){
        /* Round the real cranium at its authored height. The front atlas
         * shape, crossed eye marks and jaw texture are not modified. */
        q->radius=r*(.46f+(rig->headDepth-.46f)*head);
        q->bend=k*(3.1f+1.8f*OrbitBump(y,rig->crown+8.f,12.f))*head;
    }
    const SculptCut* cut=rig->cut;
    float body=OrbitSmooth((y-cut[0].row+3)*.18f)*OrbitSmooth((cut[9].row-y+5)*.17f);
    if(j==RELIEF_CENTRE && body>0){
        float width=SculptCurve(cut,10,y,0)*k*.5f;
        float depth=SculptCurve(cut,10,y,1)*k*.5f;
        float forward=SculptCurve(cut,10,y,2)*k;
        /* Retain shoulder plates and protruding attachments when the stock
         * row has them; use larger shaping changes below the rib anchor. */
        float target=fminf(1.07f,fmaxf(.68f,width/r));
        const float armRoot=OrbitSmooth((y-rig->shoulder-6.f)/16.f);
        q->xScale=1.f+(target-1.f)*body*armRoot;
        q->radius+=(fminf(depth,r*1.19f)-q->radius)*body;
        q->bend+=(forward-q->bend)*body;
    }else if(j!=RELIEF_CENTRE){
        const float lateral=fabsf((q->hi+q->lo)*.5f-w*.5f);
        int arm=y>=rig->shoulder && y<=rig->hand && (j>RELIEF_RIGHT || lateral>w*.072f);
        if(arm){
            float elbow=rig->shoulder+(rig->hand-rig->shoulder)*.53f;
            float turn=OrbitBump(y,elbow,rig->hand-rig->shoulder);
            q->radius=r*.86f;
            q->bend=k*(+2.7f-5.2f*turn);
        }else if(y>=rig->hip && y<=249){
            float knee=OrbitBump(y,rig->knee,43.f);
            q->radius=fmaxf(.9f,r*(.87f+.18f*knee));
            q->bend=k*(-5.1f+8.7f*knee);
        }
    }
}

static void BakeCreatureOrbit(int id,int family,const Sprite* s) {
    if(!orbitRows[id])orbitRows[id]=calloc((size_t)(SPR_H*SPR_CREATURE_SCALE),sizeof(OrbitRow));
    OrbitRow* rows=orbitRows[id];if(!rows)return;
    BuildOrbitLut();
    const int h=s->h,w=s->w,mid=w/2;
    /* Anatomical depth uses skull/rib envelopes, not one body-mass extrusion.
     * Interpolation acts on the geometry only, so it cannot repaint or
     * connect independent limbs. Values are stock atlas Y coordinates. */
    static const float marks[10][4]={
        {.341f,.096f,.567f,.147f},{.492f,.092f,.648f,.108f},
        {.144f,.104f,.475f,.171f},{.235f,.124f,.514f,.171f},
        {.477f,.114f,.655f,.135f},{.217f,.117f,.491f,.174f},
        {.313f,.116f,.574f,.178f},{.313f,.116f,.574f,.178f},
        {.545f,.153f,.708f,.171f},{.575f,.182f,.722f,.137f}
    };
    for(int y=0;y<h;y++){
        OrbitRow* pack=rows+y;memset(pack,0,sizeof *pack);
        if(y<s->by0 || y>s->by1)continue;
        const unsigned* tex=s->px+(size_t)y*w;
        int x=s->bx0;
        struct {int lo,hi;} runs[2][4]={0};
        int count[2]={0,0};
        while(x<=s->bx1){
            if((tex[x]>>24)<50){x++;continue;}
            int lo=x;
            while(x<=s->bx1 && (tex[x]>>24)>=50)x++;
            int hi=x-1;
            if(lo<=mid && hi>=mid){
                pack->part[RELIEF_CENTRE].lo=(short)lo;
                pack->part[RELIEF_CENTRE].hi=(short)hi;
                continue;
            }
            int side=lo>mid,n=count[side];
            /* Nearby finger/prong pixels remain one material component but
             * preserve their original holes via the sampled front alpha.
             * An arm beside a thigh has a much larger gap and gets its own
             * piece, so a hand does not disappear when it overlaps in Y. */
            if(n && (lo-runs[side][n-1].hi<=w/70 || n==4)){
                runs[side][n-1].hi=hi;
            }else{
                runs[side][n].lo=lo;runs[side][n].hi=hi;count[side]++;
            }
        }
        for(int side=0;side<2;side++){
            int n=count[side];if(!n)continue;
            int inner=side==0?n-1:0, outer=side==0?0:n-1;
            int j=side==0?RELIEF_LEFT:RELIEF_RIGHT;
            pack->part[j].lo=(short)runs[side][inner].lo;
            pack->part[j].hi=(short)runs[side][inner].hi;
            if(n>=2){
                /* Preserve intermediate linework in the outer arm span.
                 * Original alpha, not synthetic side pigment, gates holes
                 * on the painted front half of the section. */
                pack->part[j+2].lo=(short)runs[side][outer==0?0:1].lo;
                pack->part[j+2].hi=(short)runs[side][outer==0?n-2:outer].hi;
            }
        }
        for(int j=0;j<ORBIT_PARTS;j++){
            OrbitSection* q=&pack->part[j];
            if(!q->hi || q->hi<q->lo)continue;
            const int pigmentPart=j>2?j-2:j;
            float v=(y+.5f)/h,r=(q->hi-q->lo+1)*.5f;
            float head=OrbitBump(v,marks[family][0],marks[family][1]);
            float rib=OrbitBump(v,marks[family][2],marks[family][3]);
            float k=j==RELIEF_CENTRE ? .38f+.47f*head+.30f*rib : .72f-.13f*rib;
            if(family>=8)k=j==RELIEF_CENTRE?.66f:.53f;
            /* The shoulder line belongs to the transverse rig, not to an
             * equally deep drum. Let ribs swell below it; taper at the neck
             * and hips. Subtle forward head / hips offsets keep the pure
             * side silhouette from tracing a single straight centre line. */
            float maxDepth=s->w*(j==RELIEF_CENTRE?.029f+.063f*head+.065f*rib:.031f);
            if(family>=8)maxDepth=s->w*(j==RELIEF_CENTRE?.11f:.030f);
            q->radius=fmaxf(.9f,fminf(r*k,maxDepth));
            q->xScale=1.f;
            float hip=OrbitBump(v,marks[family][2]+marks[family][3]*1.13f,.13f);
            if(family<8)q->bend=s->w*(.036f*head+.018f*rib-.021f*hip);
            if(CreatureReliefMode()>=4)SculptStockSection(q,family,j,v,w,r);
            /* Stock Warden right lamp pole: body curvature must not bend
             * the held rigid object or separate its handle from the grip. */
            if((family==6 || family==7) && pigmentPart==RELIEF_RIGHT && v>.35f && v<.84f){
                q->bend=s->w*.015f;q->rigid=1;
            }
            unsigned base=NaturalSidePigment(s,y,q->lo,q->hi);
            for(int u=0;u<ORBIT_TRACK;u++)
                q->paint[u]=CreatureOrbitPigment(base,family,pigmentPart,y*512/h,u*256/ORBIT_TRACK);
        }
    }
}

static unsigned OrbitColour(unsigned a,unsigned b,int q) {
    unsigned rb=(((a&0xff00ffu)*(unsigned)(8-q)+(b&0xff00ffu)*(unsigned)q)>>3)&0xff00ffu;
    unsigned g=(((a&0x00ff00u)*(unsigned)(8-q)+(b&0x00ff00u)*(unsigned)q)>>3)&0x00ff00u;
    return rb|g;
}
typedef struct {
    const OrbitSection* art;
    const unsigned *row0,*row1;
    float centre,extent,inv,A,B,rootNear,rz,rx,paintRx,fy;
    int start,end;
} OrbitProjected;
static int DrawCreatureOrbit(int id,int x,int y,int w,int h,int light,int zTest,float depth,
                             unsigned tint,float mix,const SpritePose* pose,float yaw,float front) {
    const OrbitRow* baked=orbitRows[id];
    if(!baked)return 0; /* allocation failure retains the old relief */
    const Sprite* s=&g_sprites[id];
    const float energy=OrbitClamp(pose->activity),signal=OrbitClamp(pose->signal);
    const float breath=sinf(pose->time*1.65f)*.003f;
    /* 2.56 RC2 7.9 row-level skeletal action deformation synced with Pred256GetAction. */
    float actDip = 0.0f, actScale = 1.0f, actLean = 0.0f;
    {
        float ap = OrbitClamp(pose->actionProgress);
        float aw = sinf(ap * 3.14159265f);
        switch (pose->actionPhase) {
        case 6:  actDip =  0.026f * ap; actScale = 1.0f + 0.045f * ap; actLean = -0.020f * ap; break;
        case 7:  actDip = -0.024f * aw; actScale = 1.0f + 0.065f * aw; actLean =  0.040f * aw; break;
        case 8:  actDip =  0.018f * aw; actScale = 1.0f - 0.025f * aw; actLean =  0.045f * aw; break;
        case 9:  actDip =  0.030f * aw; actScale = 1.0f - 0.040f * aw; actLean = -0.048f * aw; break;
        case 12: actDip = -0.018f * aw; actScale = 1.0f + 0.055f * (0.4f + 0.6f * aw); break;
        case 3:
        case 4:  actDip = -0.012f * aw; break;
        default: break;
        }
    }
    float q=pose->stride*(3.f/6.2831853f);q-=floorf(q);
    float q2=q<.5f?q+.5f:q-.5f;
    const float reach[2]={GaitStride(q)*energy,GaitStride(q2)*energy};
    const float lift[2]={q>.5f?sinf((2*q-1)*3.14159265f)*energy:0,
                         q2>.5f?sinf((2*q2-1)*3.14159265f)*energy:0};
    const int tr=(tint>>16)&255,tg=(tint>>8)&255,tb=tint&255;
    const int spider=id==SPR_PROP_SPIDER;
    const float sx=(float)w/s->w, centre=x+.5f*w;
    int dy0=y<0?-y:0,dy1=h;
    if(dy1>renderH-y)dy1=renderH-y;
    for(int dy=dy0;dy<dy1;dy++){
        float v=((float)dy+.5f)/h;
        float chest=OrbitBump(v,spider?.72f:.47f,spider?.24f:.31f);
        float foot=OrbitClamp((v-(spider?.74f:.70f))/(spider?.26f:.30f));
        float poseY=(v+(breath-signal*.0075f+actDip)*chest)*s->h-.5f;
        OrbitProjected part[ORBIT_PARTS];
        int used=0,start=renderW,end=0;
        for(int j=0;j<ORBIT_PARTS;j++){
            int leg=j==RELIEF_RIGHT, outer=j>RELIEF_RIGHT;
            float stride=j==RELIEF_CENTRE||outer?0:reach[leg]*foot;
            float heel=j==RELIEF_CENTRE||outer?0:lift[leg]*foot*.062f;
            float sample=poseY+(heel-(1-v)*stride*front*.13f)*s->h;
            int row=(int)floorf(sample),next=row+1;
            if(row<s->by0-1||row>s->by1+1)continue;
            float fy=sample-row;
            if(row<0)row=0;
            if(next<0)next=0;
            if(row>=s->h)row=s->h-1;
            if(next>=s->h)next=s->h-1;
            const OrbitSection* a=&baked[fy>.50f?next:row].part[j];
            if(!a->hi || a->hi<a->lo)continue;
            const OrbitSection* b=&baked[fy>.50f?row:next].part[j];
            float lo=a->lo,hi=a->hi,rz=a->radius,bend=a->bend,xScale=a->xScale;
            if(b->hi && b->hi>=b->lo && abs(a->lo-b->lo)+abs(a->hi-b->hi)<s->w/10){
                float t=fy>.5f?1-fy:fy;
                lo+=(b->lo-lo)*t;hi+=(b->hi-hi)*t;rz+=(b->radius-rz)*t;bend+=(b->bend-bend)*t;xScale+=(b->xScale-xScale)*t;
            }
            float mid=(hi+lo)*.5f+.5f-.5f*s->w;
            float r=(hi-lo+1)*.5f;
            /* A leading foot comes toward the camera; the sole's raster Y is
             * still measured from the same world floor, not the camera. */
            float foreRest=j==RELIEF_CENTRE || a->rigid?0:
                           ((j==RELIEF_LEFT||j==RELIEF_LEFT+2)?-.014f:.014f)*
                           (outer?.3f*chest:foot+.3f*chest);
            if(a->rigid)stride=0;
            float advance=(stride*.078f+foreRest)*s->w+bend;
            float midX=centre+sx*(mid*front+advance*yaw+actLean*chest*s->w);
            float U=front*r*xScale*(1.0f+(actScale-1.0f)*chest),V=yaw*rz,ext=sqrtf(U*U+V*V), sw=sx*ext;
            if(sw<.26f)continue;
            int l=(int)floorf(midX-sw),u=(int)ceilf(midX+sw);
            if(l<0)l=0;
            if(u>renderW)u=renderW;
            if(u<=l)continue;
            part[used++]=(OrbitProjected){a,s->px+(size_t)row*s->w,s->px+(size_t)next*s->w,
                      midX,sw,1.f/sw,U/ext,V/ext,advance*front-mid*yaw,rz,r*xScale,r,fy,l,u};
            if(l<start)start=l;
            if(u>end)end=u;
        }
        for(int px=start;px<end;px++){
            if(zTest && depth>=zBuffer[px])continue;
            const OrbitProjected* chosen=NULL;
            float best=-1e9f,lat=0,look=0,cover=0;
            for(int j=0;j<used;j++){
                const OrbitProjected* a=&part[j];
                if(px<a->start || px>=a->end)continue;
                float tx=(px+.5f-a->centre)*a->inv;
                float aa=fminf(1.f,(1.f-fabsf(tx))*a->extent+.38f);
                if(aa<=0)continue;
                int i=(int)((tx+1)*(.5f*ORBIT_LOOKUP)+.5f);
                if(i<0)i=0;
                if(i>ORBIT_LOOKUP)i=ORBIT_LOOKUP;
                float d=orbitRound[i];
                float side=a->A*tx-a->B*d,fore=a->B*tx+a->A*d;
                float z=a->rootNear+fore*a->rz*front-side*a->rx*yaw;
                if(z<=best)continue;
                best=z;chosen=a;lat=side;look=fore;cover=aa;
            }
            if(!chosen)continue;
            int r=0,g=0,b=0;
            /* Physical angle around this surface. Alpha at the outer rim
             * hides any insignificant subpixel section changes. */
            float f=OrbitSmooth((look+.10f+fmaxf(0,front)*.18f)/.28f);
            if(f<.998f){
                int tx=(int)(lat*32+32.5f),ty=(int)(look*32+32.5f);
                if(tx<0)tx=0;
                if(tx>64)tx=64;
                if(ty<0)ty=0;
                if(ty>64)ty=64;
                int u=orbitAngle[ty][tx];
                unsigned coal=OrbitColour(chosen->art->paint[u>>3],chosen->art->paint[((u>>3)+1)&31],u&7);
                r=(coal>>16)&255;g=(coal>>8)&255;b=coal&255;
            }
            if(f>.002f){
                const OrbitSection* a=chosen->art;
                float sampleX=(a->lo+a->hi)*.5f+chosen->paintRx*lat;
                int u=(int)floorf(sampleX),v=u+1;float fx=sampleX-u;
                if(u<0)u=0;
                if(v<0)v=0;
                if(u>=s->w)u=s->w-1;
                if(v>=s->w)v=s->w-1;
                unsigned p=chosen->row0[u],q0=chosen->row0[v],u0=chosen->row1[u],v0=chosen->row1[v];
                int fr=0,fg=0,fb=0;
                float alpha;
                if(((p&q0&u0&v0)>>24)==255){
                    ReliefOpaqueSample(p,q0,u0,v0,fx,chosen->fy,&fr,&fg,&fb);
                    alpha=1;
                }else alpha=SpriteSample(p,q0,u0,v0,fx,chosen->fy,&fr,&fg,&fb);
                r+=(int)((fr-r)*f);g+=(int)((fg-g)*f);b+=(int)((fb-b)*f);
                cover*=1-(1-alpha)*f;
            }
            if(cover<.004f)continue;
            if(g_accentOn && r>150 && b>150 && g<110){r=(g_accentCol>>16)&255;g=(g_accentCol>>8)&255;b=g_accentCol&255;}
            /* View-dependent geometry shading; exact palette/front paint
             * remains dominant, while the back and flank share a soft key. */
            float azimuth=1.f-(1-fmaxf(0,front))*.145f*(.5f+.5f*fabsf(lat));
            float roundKey=.94f+.10f*fmaxf(0,look)-.06f*lat;
            int l=(int)fminf(255.f,light*azimuth*roundKey);
            r=r*l>>8;g=g*l>>8;b=b*l>>8;
            if(mix>.001f){r+=(int)((tr-r)*mix);g+=(int)((tg-g)*mix);b+=(int)((tb-b)*mix);}
            unsigned col=(unsigned)((r<<16)|(g<<8)|b);
            if(cover>=.9999f)pixels[(size_t)(y+dy)*renderW+px]=col;
            else PutPixelBlend(px,y+dy,col,cover);
        }
    }
    return 1;
}
