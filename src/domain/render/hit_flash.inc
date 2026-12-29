/* Hit flash belongs after the map but before the HUD. Keep the original
   radius and per-channel truncation rather than sharing the sanity mask. */
static void TintHitSpan(unsigned *row,int first,int last,int cx,float dy2,float maxd,float a){
    int x=first;
#ifdef CANITY_POST_SSE2
    const __m128i byte=_mm_set1_epi32(255);
    const __m128 one=_mm_set1_ps(1.f),edge=_mm_set1_ps(.35f);
    for(;x+3<last;x+=4){
        __m128 dx=_mm_add_ps(_mm_set1_ps((float)(x-cx)),_mm_setr_ps(0.f,1.f,2.f,3.f));
        __m128 t=_mm_div_ps(_mm_add_ps(_mm_mul_ps(dx,dx),_mm_set1_ps(dy2)),_mm_set1_ps(maxd));
        __m128 k=_mm_div_ps(_mm_max_ps(_mm_sub_ps(t,edge),_mm_setzero_ps()),_mm_set1_ps(.65f));
        __m128 al=_mm_mul_ps(_mm_set1_ps(a),k),keep=_mm_sub_ps(one,al);
        __m128 red=_mm_mul_ps(_mm_set1_ps(220.f),al),other=_mm_mul_ps(_mm_set1_ps(20.f),al);
        __m128i c=_mm_loadu_si128((const __m128i *)(row+x));
        __m128 r=_mm_cvtepi32_ps(_mm_and_si128(_mm_srli_epi32(c,16),byte));
        __m128 g=_mm_cvtepi32_ps(_mm_and_si128(_mm_srli_epi32(c,8),byte));
        __m128 b=_mm_cvtepi32_ps(_mm_and_si128(c,byte));
        __m128i nr=_mm_cvttps_epi32(_mm_add_ps(_mm_mul_ps(r,keep),red));
        __m128i ng=_mm_cvttps_epi32(_mm_add_ps(_mm_mul_ps(g,keep),other));
        __m128i nb=_mm_cvttps_epi32(_mm_add_ps(_mm_mul_ps(b,keep),other));
        __m128i out=_mm_or_si128(_mm_slli_epi32(nr,16),_mm_or_si128(_mm_slli_epi32(ng,8),nb));
        __m128i skip=_mm_castps_si128(_mm_cmplt_ps(t,edge));
        _mm_storeu_si128((__m128i *)(row+x),_mm_or_si128(_mm_and_si128(skip,c),_mm_andnot_si128(skip,out)));
    }
#endif
    for(;x<last;x++){
        float dx=(float)(x-cx),t=(dx*dx+dy2)/maxd;
        if(t<.35f)continue;
        float al=a*((t-.35f)/.65f);
        unsigned d=row[x];
        unsigned nr=(unsigned)(((d>>16)&255)*(1.f-al)+220*al);
        unsigned ng=(unsigned)(((d>>8)&255)*(1.f-al)+20*al);
        unsigned nb=(unsigned)((d&255)*(1.f-al)+20*al);
        row[x]=(nr<<16)|(ng<<8)|nb;
    }
}
static void RenderHitBand(int y0,int y1,int stride){
    const int cx=renderW/2,cy=renderH/2;
    const float maxd=(float)(cx*cx+cy*cy),a=hitFlash*.42f;
    if(maxd<=0)return;
    for(int y=y0;y<y1;y+=stride){
        unsigned *row=pixels+(size_t)y*renderW;
        float dy=(float)(y-cy),dy2=dy*dy;
        float radius2=.35f*maxd-dy2;
        /* Leave a one-pixel guard; the exact test handles the boundary. */
        int gap=radius2>4.f?(int)sqrtf(radius2)-1:0;
        if(!gap)TintHitSpan(row,0,renderW,cx,dy2,maxd,a);
        else{
            if(cx>gap)TintHitSpan(row,0,cx-gap,cx,dy2,maxd,a);
            if(cx+gap<renderW)TintHitSpan(row,cx+gap,renderW,cx,dy2,maxd,a);
        }
    }
}
void RenderHitFlash(void){
    double start=PlatNow();
#ifndef CANITY_WEB
    if(!g_workersBroken && g_workerCount && renderW>=640 && renderH>=g_parts)
        RunExclusiveBands(HIT_OVERLAY,renderH);
    else
#endif
        RenderHitBand(0,renderH,1);
    volumeCost.hitMs=(PlatNow()-start)*1000.;
}
