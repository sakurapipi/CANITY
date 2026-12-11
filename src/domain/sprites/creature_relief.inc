/* Single silhouette, camera-relative relief. This is a 2.5-D projection of
 * an illustrated surface, not a 3-D model. Four contiguous spans represent
 * the flanks and the rounded rib cage; their common boundaries cannot leave
 * a double edge. The feet have independent depth on approach rather than
 * sliding as one card. All geometry is row/actor work, not per output texel. */
/* One compact cross section per baked row (not a second colour image).
 * Side walls belong to the connected head/torso interval at the spine. No
 * offset duplicate of the eyes, arms, holes or outline is composited. */
typedef struct { short lo,hi; unsigned colour; } ReliefRim;
typedef struct { short outerL,outerR; unsigned colour; } ReliefHull;
static ReliefHull *reliefHulls[SPR_COUNT];
static ReliefRim *reliefRims[SPR_COUNT];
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
        if(CreatureReliefMode()!=2)continue;
        if(!reliefHulls[id])reliefHulls[id]=calloc((size_t)(SPR_H*SPR_CREATURE_SCALE),sizeof(ReliefHull));
        if(!reliefHulls[id])continue;
        /* Low-pass the sideways hull vertically, keeping the actual contact
         * at the baked edge. Tiny anatomy and one-pixel marks do not acquire
         * an entire chest's depth. Material colour averages on the shell;
         * the sharp face and weathered front still come from the actual art. */
        const int r=sp->h/24+1;
        for(int y=0;y<sp->h;y++){
            ReliefRim* original=reliefRims[id]+y;
            ReliefHull* h=reliefHulls[id]+y;
            *h=(ReliefHull){0};
            if(original->hi<=original->lo)continue;
            int lo=0,hi=0,rc=0,gc=0,bc=0,covered=0,total=0;
            for(int k=-r;k<=r;k++){
                int yy=y+k;if(yy<0||yy>=sp->h)continue;
                int weight=r+1-abs(k);total+=weight;
                ReliefRim* q=reliefRims[id]+yy;
                if(q->hi<=q->lo)continue;
                covered+=weight;lo+=q->lo*weight;hi+=q->hi*weight;
                rc+=((q->colour>>16)&255)*weight;gc+=((q->colour>>8)&255)*weight;
                bc+=(q->colour&255)*weight;
            }
            lo/=covered;hi/=covered;
            float mass=fminf(hi-lo,(original->hi-original->lo)*1.4f);
            float filled=(float)covered/total;
            float width=fminf(sp->w*.186f,mass*(i==9?.80f:.91f))*filled*filled;
            h->outerL=(short)fmaxf(1,lo-width);h->outerR=(short)fminf(sp->w-2,hi+width);
            h->colour=(unsigned)(((rc/covered)<<16)|((gc/covered)<<8)|(bc/covered));
        }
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
void DrawSpriteRelief(int id,int x,int y,int w,int h,float light,int zTest,float depth,
                      unsigned tint,float mix,const SpritePose* pose,float yaw,float front) {
    if(!g_ready || !pose || id<0 || id>=SPR_COUNT || w<1 || h<1)return;
    if(!isfinite(yaw)||!isfinite(front)||!isfinite(pose->stride)||!isfinite(pose->time))return;
    const Sprite* s=&g_sprites[id];
    if(!s->px || s->bx1<s->bx0 || s->by1<s->by0)return;
    int li=(int)(light*(SPR_SHADES-1)+.5f);if(li<0)li=0;if(li>=SPR_SHADES)li=SPR_SHADES-1;
    const int volume=CreatureReliefMode()==2;
    const int baseLight=(s->shade[li]>>16)&255, tw=s->w, th=s->h;
    const float energy=fminf(1.f,fmaxf(0,pose->activity));
    const float signal=fminf(1.f,fmaxf(0,pose->signal));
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
            turn=(spider?.32f:.58f)*sideAngle;
            bend=yaw*(.095f*head+.067f*chest);
        }
        float width=1-turn + breath*chest*.012f + signal*chest*(id==SPR_MON_MIMIC?.07f:.022f);
        float ridge=.5f+bend+((volume?.009f:.017f)*step*chest);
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
            float vv=(v+lift+breath*.0027f*chest-signal*.006f*chest)*th-.5f;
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
            float extrude=(rim && rim->hi>rim->lo)?(rim->hi-rim->lo)*oblique*(.39f+.16f*head):0;
            unsigned hullColor=rim?rim->colour:0;
            if(hull && hull->outerR>hull->outerL){
                extrude=fmaxf(0,sourceYaw>0 ? rim->lo-hull->outerL:hull->outerR-rim->hi)*sideAngle;
                hullColor=hull->colour;
            }
            if(extrude>0){
                if(!volume || yaw>0)srcL-=extrude/tw;
                if(!volume || yaw<0)srcR+=extrude/tw;
            }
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
                if(alpha<.995f && extrude>.4f){
                    float dstEdge=sourceYaw>0 ? rim->lo-(tx+fx) : (tx+fx)-rim->hi;
                    if(dstEdge>0 && dstEdge<extrude){
                        float cover=fminf(1.f,extrude-dstEdge);
                        float rel=dstEdge/extrude;
                        float gainSide=volume ? (.66f+.37f*(1-rel*rel)) : (.64f+.50f*(1-rel*rel));
                        /* Surface paint on top of continuous side wall; only
                         * the final blended pixel is committed to the screen. */
                        float sideAlpha=(1-alpha)*cover;
                        float both=alpha+sideAlpha;
                        rr=(int)((rr*alpha+((hullColor>>16)&255)*gainSide*sideAlpha)/both);
                        gg=(int)((gg*alpha+((hullColor>>8)&255)*gainSide*sideAlpha)/both);
                        bb=(int)((bb*alpha+(hullColor&255)*gainSide*sideAlpha)/both);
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
