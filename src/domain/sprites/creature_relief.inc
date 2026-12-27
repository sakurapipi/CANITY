/* Single silhouette, camera-relative relief. This is a 2.5-D projection of
 * an illustrated surface, not a 3-D model. Four contiguous spans represent
 * the flanks and the rounded rib cage; their common boundaries cannot leave
 * a double edge. The feet have independent depth on approach rather than
 * sliding as one card. All geometry is row/actor work, not per output texel. */
/* One compact cross section per baked row (not a second colour image).
 * Side walls belong to the connected head/torso interval at the spine. No
 * offset duplicate of the eyes, arms, holes or outline is composited. */
typedef struct { short lo,hi; unsigned colour; } ReliefRim;
/* One bounded side section per anatomical run. Stock art is never changed.
 * There can be a central section and detached left/right limbs in a row.
 * The eight colours approximate a rounded wrap rather than a dark copy. */
typedef struct { short lo,hi,outerL,outerR; unsigned colour[8]; } ReliefSection;
typedef struct { ReliefSection part[3]; } ReliefHull;
static ReliefHull *reliefHulls[SPR_COUNT];

enum {RELIEF_CENTRE,RELIEF_LEFT,RELIEF_RIGHT};
static const int sideShade[8]={100,109,116,113,103,90,74,55};
static unsigned ReliefColour(unsigned col,int g,int grain){
    int r=(int)((col>>16)&255)*g,gg=(int)((col>>8)&255)*g,b=(int)(col&255)*g;
    r=(r+50)/100+grain;gg=(gg+50)/100+grain;b=(b+50)/100+grain;
    if(r<0)r=0;
    if(gg<0)gg=0;
    if(b<0)b=0;
    if(r>255)r=255;
    if(gg>255)gg=255;
    if(b>255)b=255;
    return (unsigned)((r<<16)|(gg<<8)|b);
}
static unsigned NaturalSidePigment(const Sprite* sp,int y,int lo,int hi) {
    const unsigned* row=sp->px+(size_t)y*sp->w;
    unsigned r=0,g=0,b=0,n=0;
    /* Take distributed pigment samples, not the silhouette's ink outline,
     * magenta palette keys, teeth, or bright eye/lamp highlights. */
    for(int k=0;k<7;k++){
        unsigned c=row[lo+(hi-lo)*(k+2)/10];
        unsigned rr=(c>>16)&255,gg=(c>>8)&255,bb=c&255;
        if(rr+gg+bb<38 || rr+gg+bb>465 || (rr>140&&bb>140&&gg<110))continue;
        r+=rr;g+=gg;b+=bb;n++;
    }
    if(!n)return row[(lo+hi)/2]&0xffffffu;
    return ((r/n)<<16)|((g/n)<<8)|(b/n);
}
static void FitCreatureSide(Sprite* sp,ReliefHull* rows,int family){
    const int w=sp->w,h=sp->h,c=w/2;
    const int radius=h/55+1;
    typedef struct { short lo,hi; unsigned material; } Raw;
    Raw raw[SPR_H*SPR_CREATURE_SCALE][3]={0};
    /* Nominal stock atlas anatomy (canvas-relative). The only exceptions
     * are non-humanoids, whose shell is inferred from their contour. */
    static const float fit[10][4]={
        {.405f,.465f,.695f,.766f},{.565f,.560f,.732f,.793f},
        {.239f,.272f,.671f,.704f},{.290f,.325f,.690f,.721f},
        {.505f,.548f,.741f,.800f},{.241f,.278f,.658f,.690f},
        {.416f,.455f,.724f,.771f},{.416f,.455f,.724f,.771f},
        {.44f,.48f,.78f,.84f},{.50f,.54f,.78f,.82f}
    }; /* head end, shoulder, last rib, hip end */
    for(int y=0;y<h;y++){
        const unsigned* art=sp->px+(size_t)y*w;
        int x=sp->bx0;
        if(y<sp->by0||y>sp->by1)continue;
        while(x<=sp->bx1){
            if((art[x]>>24)<185){x++;continue;}
            int lo=x++;while(x<=sp->bx1 && (art[x]>>24)>=185)x++;
            int hi=x-1,len=hi-lo+1;
            if(len<w/140)continue;
            int j=lo<=c && hi>=c?RELIEF_CENTRE:hi<c?RELIEF_LEFT:RELIEF_RIGHT;
            if(len<=raw[y][j].hi-raw[y][j].lo+1)continue;
            raw[y][j]=(Raw){(short)lo,(short)hi,NaturalSidePigment(sp,y,lo,hi)};
        }
    }
    for(int y=0;y<h;y++)for(int j=0;j<3;j++){
        Raw a=raw[y][j];
        ReliefSection* out=&rows[y].part[j];*out=(ReliefSection){0};
        if(a.hi<=a.lo)continue;
        float t=(y+.5f)/h;
        /* Independent clean volumes: round skull, narrow throat, arched
         * ribs, shallow hips, then small paired tubes. Do not fill openings
         * between the arms and torso or between the planted legs. */
        float ratio,cap;
        if(j!=RELIEF_CENTRE){
            ratio=t>fit[family][2]?.29f:.23f;
            cap=.020f;
        }else if(t<fit[family][0]){
            ratio=.48f;cap=.073f;
        }else if(t<fit[family][1]){
            ratio=.20f;cap=.023f;
        }else if(t<fit[family][2]){
            float q=(t-fit[family][1])/(fit[family][2]-fit[family][1]);
            ratio=.34f+.27f*(4*q*(1-q));cap=.084f;
        }else if(t<fit[family][3]){
            ratio=.35f;cap=.045f;
        }else{
            ratio=.21f;cap=.021f;
        }
        if(family==8||family==9){ratio=j==RELIEF_CENTRE?.48f:.19f;cap=j==RELIEF_CENTRE?.079f:.022f;}
        int lo=0,hi=0,total=0;
        unsigned r=0,g=0,b=0;
        const int localWidth=a.hi-a.lo;
        for(int k=-radius;k<=radius;k++){
            int yy=y+k;
            if(yy<0||yy>=h)continue;
            Raw q=raw[yy][j];
            if(q.hi<=q.lo || abs((q.lo+q.hi)-(a.lo+a.hi))>w/14)continue;
            int weight=radius+1-abs(k);
            total+=weight;lo+=q.lo*weight;hi+=q.hi*weight;
            r+=((q.material>>16)&255)*weight;g+=((q.material>>8)&255)*weight;
            b+=(q.material&255)*weight;
        }
        float smoothed=(float)(hi-lo)/total;
        float mass=fminf(localWidth*1.18f,smoothed);
        int amount=(int)fminf(cap*w,mass*ratio);
        if(amount<1)continue;
        /* Limited sloped joins: no impossible shoulder-sized head seam
         * when two projected features join at just one alpha row. */
        int left=a.lo+(lo/total-a.lo)/4,right=a.hi+(hi/total-a.hi)/4;
        out->lo=a.lo;out->hi=a.hi;
        out->outerL=(short)fmaxf(1,left-amount);
        out->outerR=(short)fminf(w-2,right+amount);
        unsigned pigment=(r/total<<16)|(g/total<<8)|(b/total);
        int grain=((y*19+family*11+j*27)&7)-3;
        /* Restrained stock paper/fabric fold, flowing diagonally along the
         * side. A tooth or eye detail is never stamped onto a flank. */
        int weave=(y+(j*13))%(h/23+1);
        for(int u=0;u<8;u++){
            int sheen=sideShade[u];
            if(j==RELIEF_CENTRE && t>=fit[family][1] && t<fit[family][2] && weave<=2+u/3)sheen-=13;
            out->colour[u]=ReliefColour(pigment,sheen,grain);
        }
    }
}
static ReliefRim *reliefRims[SPR_COUNT];
static void BakeCreatureOrbit(int id,int family,const Sprite* s);
static void PrepareCreatureRims(void) {
    if(!creatureRelief)return;
    const int families[]={SPR_MON_HUNTER,SPR_MON_HUNTER2,SPR_MON_HUNTER3,SPR_MON_LIGHT,SPR_MON_LEECH,
                          SPR_MON_SHADE,SPR_MON_SPIDER,SPR_MON_WARDEN_CHASE,SPR_MON_MIMIC,SPR_PROP_SPIDER};
    for(int i=0;i<10;i++)for(int j=0;j<(i<5?4:1);j++){
        int id=families[i]+j;Sprite* sp=&g_sprites[id];
        if(!sp->px || sp->h>SPR_H*SPR_CREATURE_SCALE)continue;
        if(!reliefRims[id])reliefRims[id]=calloc((size_t)(SPR_H*SPR_CREATURE_SCALE),sizeof(ReliefRim));
        if(!reliefRims[id])continue; /* Gracefully keep the basic parallax. */
        for(int y=0;y<sp->h;y++){
            ReliefRim* r=reliefRims[id]+y; r->lo=r->hi=0;
            if(y<sp->by0 || y>sp->by1 || y>sp->h*.79f)continue;
            unsigned* row=sp->px+(size_t)y*sp->w;
            int mid=sp->w/2,lo=mid,hi=mid;
            if((row[mid]>>24)<176)continue;
            while(lo>sp->bx0 && (row[lo-1]>>24)>175)lo--;
            while(hi<sp->bx1 && (row[hi+1]>>24)>175)hi++;
            int wide=hi-lo;
            if(wide<sp->w/35)continue;
            int rr=0,gg=0,bb=0;
            for(int n=0;n<4;n++){
                unsigned tex=row[lo+wide*(1+2*n)/8];rr+=(tex>>16)&255;gg+=(tex>>8)&255;bb+=tex&255;
            }
            /* A dark reflected flank, not a second copy of the frontal art. */
            r->lo=(short)lo;r->hi=(short)hi;
            r->colour=(unsigned)((((rr/4*3/5+14)<<16)|((gg/4*3/5+16)<<8)|(bb/4*3/5+18)));
        }
        if(CreatureReliefMode()>=3)BakeCreatureOrbit(id,i,sp);
        if(CreatureReliefMode()<2)continue;
        if(!reliefHulls[id])reliefHulls[id]=calloc((size_t)(SPR_H*SPR_CREATURE_SCALE),sizeof(ReliefHull));
        if(!reliefHulls[id])continue;
        FitCreatureSide(sp,reliefHulls[id],i);
    }
}
static inline void ReliefOpaqueSample(unsigned a,unsigned b,unsigned c,unsigned d,float x,float y,
                                      int* r,int* g,int* bl){
    const float u=(1-x)*(1-y),v=x*(1-y),w=(1-x)*y,z=x*y;
    *r=(int)(((a>>16)&255)*u+((b>>16)&255)*v+((c>>16)&255)*w+((d>>16)&255)*z);
    *g=(int)(((a>>8)&255)*u+((b>>8)&255)*v+((c>>8)&255)*w+((d>>8)&255)*z);
    *bl=(int)((a&255)*u+(b&255)*v+(c&255)*w+(d&255)*z);
}
static float GaitStride(float q){
    /* During stance the foot sweeps backward at a steady rate while its
     * sole never lifts; the recovery arc returns that foot smoothly. */
    if(q<.5f)return 1-4*q;
    float t=2*q-1;
    return 2*t*t*(3-2*t)-1;
}
static float ReliefRidge(float v,float center,float radius) {
    return fmaxf(0.f,1.f-fabsf(v-center)/radius);
}
#include "creature_orbit.inc"

void DrawSpriteRelief(int id,int x,int y,int w,int h,float light,int zTest,float depth,
                      unsigned tint,float mix,const SpritePose* pose,float yaw,float front) {
    if(!g_ready || !pose || id<0 || id>=SPR_COUNT || w<1 || h<1)return;
    if(!isfinite(yaw)||!isfinite(front)||!isfinite(pose->stride)||!isfinite(pose->time))return;
    const Sprite* s=&g_sprites[id];
    if(!s->px || s->bx1<s->bx0 || s->by1<s->by0)return;
    int li=(int)(light*(SPR_SHADES-1)+.5f);if(li<0)li=0;if(li>=SPR_SHADES)li=SPR_SHADES-1;
    const int volume=CreatureReliefMode()>=2;
    const int baseLight=(s->shade[li]>>16)&255, tw=s->w, th=s->h;
    if(CreatureReliefMode()>=3 && DrawCreatureOrbit(id,x,y,w,h,baseLight,zTest,depth,tint,mix,pose,yaw,front))return;
    const float energy=fminf(1.f,fmaxf(0,pose->activity));
    const float signal=fminf(1.f,fmaxf(0,pose->signal));
    /* 2.56 RC2 7.9 unified 13-stage skeletal phase modifiers (row-level, zero inner-loop cost). */
    float actSpread = 0.0f, actDip = 0.0f, actLean = 0.0f;
    {
        float p = fminf(1.0f, fmaxf(0.0f, pose->actionProgress));
        float wave = sinf(p * 3.14159265f);
        switch (pose->actionPhase) {
        case 6:  /* PRED_ACT_WINDUP: crouch & coil back before strike */
            actSpread = 0.045f * p;
            actDip    = 0.032f * p;
            actLean   = -0.025f * p;
            break;
        case 7:  /* PRED_ACT_ATTACK: lunge surge */
            actSpread = 0.065f * wave;
            actDip    = -0.028f * wave;
            actLean   = 0.045f * wave;
            break;
        case 8:  /* PRED_ACT_WHIFF: off-balance sway */
            actSpread = -0.025f * wave;
            actDip    = 0.022f * wave;
            actLean   = 0.050f * wave;
            break;
        case 9:  /* PRED_ACT_STAGGER: recoil & compress */
            actSpread = -0.040f * wave;
            actDip    = 0.035f * wave;
            actLean   = -0.055f * wave;
            break;
        case 12: /* PRED_ACT_TIER4_SPECIAL: predatory expansion */
            actSpread = 0.060f * (0.4f + 0.6f * wave);
            actDip    = -0.020f * wave;
            break;
        case 3:  /* PRED_ACT_SENSE */
        case 4:  /* PRED_ACT_ALERT */
            actDip    = -0.014f * wave;
            break;
        default:
            break;
        }
    }
    const int spider=id==SPR_PROP_SPIDER, rigid=id==SPR_MON_SPIDER || id==SPR_MON_WARDEN_CHASE;
    const float breath=sinf(pose->time*1.65f)*(rigid?.35f:1.f);
    const float step=sinf(pose->stride*3.f)*(rigid?.72f:1.f)*energy;
    const float oblique=fabsf(yaw), towards=fmaxf(.13f,fabsf(front));
    const float sideAngle=oblique*(2.f-oblique);
    float phase=pose->stride*(3.f/6.2831853f);
    phase-=floorf(phase);
    float opposite=phase<.5f?phase+.5f:phase-.5f;
    const float reach[2]={GaitStride(phase)*energy,GaitStride(opposite)*energy};
    const float arc[2]={phase>.5f?sinf((2*phase-1)*3.14159265f)*energy:0,
                        opposite>.5f?sinf((2*opposite-1)*3.14159265f)*energy:0};
    const int tr=(tint>>16)&255,tg=(tint>>8)&255,tb=tint&255;
    int y0=y<0?-y:0,y1=h;if(y1>renderH-y)y1=renderH-y;
    const float source[5]={0,.375f,.50f,.625f,1};
    const ReliefRim* rimrows=reliefRims[id];
    const ReliefHull* hullRows=volume ? reliefHulls[id]:NULL;
    const float angleLight=oblique*.10f;
    const float back=fmaxf(0,-front);
    const float gain[5]={1.f-angleLight*yaw,1.f+angleLight*yaw*.32f,1.f+.025f*oblique,
                         1.f-angleLight*yaw*.32f,1.f+angleLight*yaw};
    for(int dy=y0;dy<y1;dy++){
        float v=(dy+.5f)/h;
        float chest=ReliefRidge(v,spider?.69f:.46f,spider?.23f:.31f);
        float head=ReliefRidge(v,spider?.54f:.23f,spider?.22f:.28f);
        float feet=fminf(1.f,fmaxf(0,(v-(spider?.74f:.68f))/(spider?.26f:.32f)));
        if(volume){head=head*head*(3-2*head);chest=chest*chest*(3-2*chest);}
        float bend=yaw*(.078f*head+.057f*chest);
        float turn=(spider?.26f:.48f)*oblique;
        if(volume){
            turn=(spider?.29f:.42f)*sideAngle;
            bend=yaw*(.052f*head+.047f*chest);
        }
        float width=1-turn + breath*chest*.012f + signal*chest*(id==SPR_MON_MIMIC?.07f:.022f) + actSpread*chest;
        float ridge=.5f+bend+((volume?.009f:.017f)*step*chest) + actLean*(.6f*head+.4f*chest);
        /* Center skin projects further out than the flanks on a turn. Distal
         * joints counter-swing across the torso while the root stays planted. */
        float dst[5];
        for(int j=0;j<5;j++){
            const float sx=source[j]-.5f;
            const float shell=1-fminf(1.f,fabsf(sx)*3.7f);
            const float gaitSide=sx<0?-1.f:sx>0?1.f:0;
            float swing=gaitSide*step*(.094f*feet-.018f*chest)*yaw;
            if(volume && gaitSide!=0){
                int leg=gaitSide>0;
                swing=yaw*(reach[leg]*.087f*feet-reach[leg]*.014f*chest)*width;
                /* The forward foot gets slightly larger even at zero yaw,
                 * anchored where it touches the ground rather than on its toe. */
                swing+=sx*reach[leg]*front*.14f*feet*width;
            }
            dst[j]=ridge+sx*width+(shell-1)*yaw*(.061f*chest+.033f*head)+swing;
        }
        /* Feet move in separate depth planes. No bob added to the world
         * point, to the camera, or to the planted sole. */
        for(int j=0;j<4;j++){
            const int half=j<2?-1:1;
            const float leg=half*step;
            float lift=fmaxf(0,leg)*feet*.050f*(.45f+.55f*towards);
            if(volume){
                const int legIndex=j>=2;
                lift=arc[legIndex]*feet*(spider?.036f:.061f)*(.70f+.30f*towards);
                lift+=(1-v)*feet*(-reach[legIndex]*front*.10f);
            }
            float vv=(v+lift+(breath*.0027f-signal*.006f+actDip)*chest)*th-.5f;
            int ty=(int)floorf(vv),ty1=ty+1;
            if(ty1<s->by0||ty>s->by1)continue;
            float fy=vv-ty;
            if(ty<0)ty=0;
            if(ty1<0)ty1=0;
            if(ty>=th)ty=th-1;
            if(ty1>=th)ty1=th-1;
            const unsigned *r0=s->px+(size_t)ty*tw,*r1=s->px+(size_t)ty1*tw;
            float lo=source[j],hi=source[j+1];
            int mirror=pose->mirror;
            /* Skip transparent side margins BEFORE bilinear sampling; an
             * extra tap guards the antialiased border. */
            float srcL=mirror?1-(s->bx1+1.5f)/tw:(s->bx0-.5f)/tw;
            float srcR=mirror?1-(s->bx0-.5f)/tw:(s->bx1+1.5f)/tw;
            int rowIndex=fy<.5f?ty:ty1;
            const ReliefRim* rim=rimrows ? rimrows+rowIndex : NULL;
            const ReliefHull* hull=hullRows ? hullRows+rowIndex : NULL;
            float sourceYaw=mirror?-yaw:yaw;
            float extrude=!volume && rim && rim->hi>rim->lo ?
                          (rim->hi-rim->lo)*oblique*(.39f+.16f*head):0;
            struct {const unsigned* colour; float edge,span,inv;} strips[3];
            int stripCount=0;
            if(hull && oblique>.012f)for(int i=0;i<3;i++){
                const ReliefSection* sec=&hull->part[i];
                if(sec->outerR<=sec->outerL)continue;
                /* At large angles the shoulder and head show their broadest
                 * side. Thin limbs only wrap a few texels; their center never
                 * wanders toward the rib or connects across open air. */
                float edge=sourceYaw>0?sec->lo:sec->hi;
                float edge2=sourceYaw>0?(sec->lo-sec->outerL):(sec->outerR-sec->hi);
                float amount=edge2*sideAngle;
                if(amount<=.45f)continue;
                float min=sourceYaw>0?edge-amount:edge,max=sourceYaw>0?edge:edge+amount;
                float p0=(min+.5f)/tw,p1=(max+.5f)/tw;
                if(mirror){float q=p0;p0=1-p1;p1=1-q;}
                if(p0>=hi || p1<=lo)continue;
                strips[stripCount].colour=sec->colour;strips[stripCount].edge=edge;
                strips[stripCount].span=amount;strips[stripCount].inv=7.f/amount;stripCount++;
                srcL=fminf(srcL,p0);srcR=fmaxf(srcR,p1);
            }
            if(extrude>0){srcL-=extrude/tw;srcR+=extrude/tw;}
            float l=fmaxf(lo,srcL),r=fminf(hi,srcR);if(r<=l)continue;
            float span=(dst[j+1]-dst[j])*w;
            if(span<=0)continue;
            float orig=x+dst[j]*w,scale=span/(hi-lo);
            int x0=(int)ceilf(orig+(l-lo)*scale-.5f),x1=(int)ceilf(orig+(r-lo)*scale-.5f);
            if(x0<0)x0=0;
            if(x1>renderW)x1=renderW;
            if(x1<=x0)continue;
            float a=(x0+.5f-orig)/span;
            float pos=(lo+a*(hi-lo))*tw-.5f,du=tw/scale;
            if(mirror){pos=tw-1-pos;du=-du;}
            int64_t uq=(int64_t)llroundf(pos*65536),dq=(int64_t)llroundf(du*65536);
            float lowGain=gain[j],highGain=gain[j+1];
            float flank=1-back*(volume?.34f:.10f);
            int lum=(int)((lowGain+(highGain-lowGain)*a)*flank*baseLight*65536);
            int dl=(int)((highGain-lowGain)/span*flank*baseLight*65536);
            for(int px=x0;px<x1;px++,uq+=dq,lum+=dl){
                if(zTest && depth>=zBuffer[px])continue;
                int tx=(int)(uq>>16),tx1=tx+1;
                float fx=(float)(uq&65535)*(1.0f/65536.f);
                if(tx<0)tx=0;
                if(tx1<0)tx1=0;
                if(tx>=tw)tx=tw-1;
                if(tx1>=tw)tx1=tw-1;
                unsigned p00=r0[tx],p10=r0[tx1],p01=r1[tx],p11=r1[tx1];
                int rr=0,gg=0,bb=0;
                float alpha=0;
                if(volume && ((p00&p10&p01&p11)>>24)==255){
                    ReliefOpaqueSample(p00,p10,p01,p11,fx,fy,&rr,&gg,&bb);
                    alpha=1;
                }else if((p00|p10|p01|p11)>>24)
                    alpha=SpriteSample(p00,p10,p01,p11,fx,fy,&rr,&gg,&bb);
                if(volume && alpha<.995f && stripCount){
                    const float u=tx+fx;
                    for(int i=0;i<stripCount;i++){
                        float z=sourceYaw>0?strips[i].edge-u:u-strips[i].edge;
                        float remaining=strips[i].span-z;
                        if(z<=0 || remaining<=0)continue;
                        const unsigned q=strips[i].colour[(int)(z*strips[i].inv)];
                        float cover=fminf(1.f,remaining); /* AA outer rim */
                        int sr=(q>>16)&255,sg=(q>>8)&255,sb=q&255;
                        if(alpha==0){rr=sr;gg=sg;bb=sb;alpha=cover;}
                        else{
                            float side=(1-alpha)*cover,both=alpha+side,ratio=side/both;
                            rr+=(int)((sr-rr)*ratio);gg+=(int)((sg-gg)*ratio);bb+=(int)((sb-bb)*ratio);
                            alpha=both;
                        }
                        break; /* never composite multiple copies of one creature */
                    }
                }else if(alpha<.995f && extrude>.4f){
                    float dstEdge=sourceYaw>0 ? rim->lo-(tx+fx) : (tx+fx)-rim->hi;
                    if(dstEdge>0 && dstEdge<extrude){
                        float cover=fminf(1.f,extrude-dstEdge);
                        float rel=dstEdge/extrude;
                        float gainSide=.64f+.50f*(1-rel*rel);
                        float sideAlpha=(1-alpha)*cover;
                        float both=alpha+sideAlpha;
                        rr=(int)((rr*alpha+((rim->colour>>16)&255)*gainSide*sideAlpha)/both);
                        gg=(int)((gg*alpha+((rim->colour>>8)&255)*gainSide*sideAlpha)/both);
                        bb=(int)((bb*alpha+(rim->colour&255)*gainSide*sideAlpha)/both);
                        alpha=both;
                    }
                }
                if(alpha==0)continue;
                if(g_accentOn && rr>150 && bb>150 && gg<110){
                    rr=(g_accentCol>>16)&255;gg=(g_accentCol>>8)&255;bb=g_accentCol&255;
                }
                int lr=lum>>16;
                rr=rr*lr>>8;gg=gg*lr>>8;bb=bb*lr>>8;
                if(mix>.001f){rr+=(int)((tr-rr)*mix);gg+=(int)((tg-gg)*mix);bb+=(int)((tb-bb)*mix);}
                if(rr>255)rr=255;
                if(gg>255)gg=255;
                if(bb>255)bb=255;
                unsigned col=(unsigned)((rr<<16)|(gg<<8)|bb);
                if(alpha>=.99999f)pixels[(size_t)(y+dy)*renderW+px]=col;
                else PutPixelBlend(px,y+dy,col,alpha);
            }
        }
    }
}
