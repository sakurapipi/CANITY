/* 后处理：低理智红边 + 回血白闪，按行并行
   这一段只在理智 < 50 时才跑，但跑起来是全屏逐像素的。
   优化点：把「乘强度」和「除 300」从每像素挪到每帧一次（各 256 项的查表），
   顺便用递增代替乘 3 来定位噪点。 */
static unsigned int* horrorSource=NULL;
static size_t horrorCapacity=0;
static int horrorReady=0,horrorW=0,horrorH=0;
#include "render_sanity_fold.inc"
static void PrepareHorrorSource(void){
    horrorReady=0;if(perception.stress<.02f)return;
    horrorW=(renderW+1)/2;horrorH=(renderH+1)/2;
    size_t count=(size_t)horrorW*horrorH;
    if(count>horrorCapacity){unsigned int* next=(unsigned int*)realloc(horrorSource,count*sizeof(unsigned int));if(!next)return;horrorSource=next;horrorCapacity=count;}
#ifndef CANITY_WEB
    if(vignetteOn && RenderCosmeticQuality()<2 && perception.stress>.05f && renderW>=640)
        RunPhase(SANITY_ECHO);
    else
#endif
        SanityEchoSource(0,renderH);
    horrorReady=1;
}
#include "render_post_tables.inc"
#ifdef CANITY_LEGACY_POST_REFERENCE
/* Kept byte-for-byte for differential render checks, not optimized away
   from history and not used during normal play. */
#include "legacy/render_246_post.inc"
#endif
static void RenderPostBand(int y0,int y1) {
#ifdef CANITY_LEGACY_POST_REFERENCE
    if(!pitchLookEnabled) { RenderPostBandLegacy246(y0,y1); return; }
#endif
    if(calmPostReady) { RenderCalmPost(y0,y1);return; }
    float stress=perception.stress;
    float blind=pitchLookEnabled?fmaxf(0,fminf(1,FxStrength(FX_BLIND))):0;
    int radius=1+(int)(stress*3);
    const int quality=RenderCosmeticQuality();
    const int dollFrame=ArtStyleDoll();
    const int doll=dollFrame && craftTex!=NULL;
    const float visibility=1-blind*.8f;
#ifdef CANITY_POST_SSE2
    const __m128i zero=_mm_setzero_si128();
    const __m128 visibilityV=_mm_set1_ps(visibility);
#endif
    for(int y=y0;y<y1;y++){
        unsigned int* row=pixels+(size_t)y*renderW;
        uint32_t noise=perception.seed^(uint32_t)(y*7919+107);
        /* Keep the legacy, stress-driven horizontal smear only in level-look mode. */
        int wobble=!pitchLookEnabled && vignetteOn?
            (int)(sinf(y*.075f+(float)g_timeSec*1.9f)*perception.distortion*renderW):0;
        int veinOffset=(int)(sinf(y*.037f)*36)+(int)(perception.seed%9)*3;
        int sy=y/2;
        if(sy<radius)sy=radius;
        if(sy>=horrorH-radius)sy=horrorH-radius-1;
        const unsigned *mid=horrorReady?horrorSource+(size_t)sy*horrorW:NULL;
        const unsigned *up=mid?mid-(size_t)radius*horrorW:NULL;
        const unsigned *down=mid?mid+(size_t)radius*horrorW:NULL;
        const float blur=stress*.68f;
        /* Adjacent screen pixels usually share one half-resolution sample.
           Reuse its four-neighbour sum, not the pixel's own colour. */
        int prev=-1;
        float blurR=0,blurG=0,blurB=0;
#ifdef CANITY_POST_SSE2
        __m128 blurV=_mm_setzero_ps(),blurKeepV=_mm_set1_ps(1-blur);
#endif
        for(int x=0;x<renderW;x++){
            unsigned int c=row[x];unsigned mask=vignetteMask?vignetteMask[(size_t)y*renderW+x]:0;
            const PostMask *m=&postMask[mask];
#ifdef CANITY_POST_SSE2
            __m128i rgb=_mm_unpacklo_epi16(_mm_unpacklo_epi8(_mm_cvtsi32_si128((int)(c&0xffffffu)),zero),zero);
#else
            int r=(c>>16)&255,g=(c>>8)&255,b=c&255;
#endif
            if(horrorReady){
                int sx=(x+wobble)/2;if(sx<radius)sx=radius;if(sx>=horrorW-radius)sx=horrorW-radius-1;
                if(sx!=prev) {
                    unsigned a=mid[sx-radius],d=mid[sx+radius],u=up[sx],v=down[sx];
                    unsigned rb=(a&0xff00ffu)+(d&0xff00ffu)+(u&0xff00ffu)+(v&0xff00ffu);
                    unsigned gg=((a>>8)&255)+((d>>8)&255)+((u>>8)&255)+((v>>8)&255);
                    blurR=blur*(rb>>16)*.25f;blurG=blur*gg*.25f;blurB=blur*(rb&1023)*.25f;
#ifdef CANITY_POST_SSE2
                    blurV=_mm_setr_ps(blurB,blurG,blurR,0);
#endif
                    prev=sx;
                }
#ifdef CANITY_POST_SSE2
                rgb=_mm_cvttps_epi32(_mm_add_ps(_mm_mul_ps(_mm_cvtepi32_ps(rgb),blurKeepV),blurV));
#else
                r=(int)(r*(1-blur)+blurR);
                g=(int)(g*(1-blur)+blurG);
                b=(int)(b*(1-blur)+blurB);
#endif
            }
            noise=noise*1664525u+1013904223u;
            int speck=postSpeck[noise>>24];
            int vein=quality<2 && (x+veinOffset+128)%57<2 && (noise&128);
            if(quality<2 && vignetteOn && stress>.12f && mask>=123){
                /* Red/cyan ink separation on the border; preserve central navigation. */
                int ink=((x/11+y/23)%7==0)?(int)(stress*14):0;
#ifdef CANITY_POST_SSE2
                rgb=_mm_add_epi32(rgb,_mm_setr_epi32(ink/3,-ink/2,ink,0));
#else
                r+=ink;b+=ink/3;g-=ink/2;
#endif
            }
#ifdef CANITY_POST_SSE2
            /* Parallel channels with the original per-channel truncations,
               not a lower quality or premultiplied light approximation. */
            __m128 edit=_mm_mul_ps(_mm_mul_ps(_mm_cvtepi32_ps(rgb),_mm_set1_ps(m->shade)),postKeepV[mask]);
            edit=_mm_add_ps(edit,_mm_setr_ps(0,0,m->addR,0));
            if(vein)edit=_mm_sub_ps(edit,postVeinV[mask]);
            rgb=_mm_add_epi32(_mm_cvttps_epi32(edit),_mm_setr_epi32(speck,speck,speck,0));
            if(visibility!=1.0f)rgb=_mm_cvttps_epi32(_mm_mul_ps(_mm_cvtepi32_ps(rgb),visibilityV));
            rgb=_mm_packs_epi32(rgb,zero);
            rgb=_mm_packus_epi16(rgb,zero);
            if(doll){
                rgb=_mm_unpacklo_epi8(rgb,zero);
                rgb=_mm_srli_epi16(_mm_mullo_epi16(rgb,_mm_set1_epi16(craftTex[(size_t)y*renderW+x])),7);
                rgb=_mm_packus_epi16(rgb,zero);
            }
            row[x]=(unsigned)_mm_cvtsi128_si32(rgb);
#else
            r=(int)(r*m->shade*m->keepR+m->addR-(vein?m->veinR:0))+speck;
            g=(int)(g*m->shade*m->keepG-(vein?m->veinG:0))+speck;
            b=(int)(b*m->shade*m->keepB-(vein?m->veinB:0))+speck;
            /* Blindness reduces visibility without changing any ray/FOV. */
            r=(int)(r*visibility);g=(int)(g*visibility);b=(int)(b*visibility);
            if(r<0)r=0;
            if(r>255)r=255;
            if(g<0)g=0;
            if(g>255)g=255;
            if(b<0)b=0;
            if(b>255)b=255;
            if(doll){
                /* 2026-11-11：布偶整屏层。只乘织纹/渐晕，不做颜色分级
                   （分级已在贴图与精灵烘焙期完成）。 */
                int k=craftTex[(size_t)y*renderW+x];
                r=(r*k)>>7;if(r>255)r=255;
                g=(g*k)>>7;if(g>255)g=255;
                b=(b*k)>>7;if(b>255)b=255;
            }
            row[x]=(unsigned)(r<<16|g<<8|b);
#endif
        }
#ifdef CANITY_WEB
        if(doll)CraftFrameRow(y,row);
#else
        if(dollFrame)CraftFrameRow(y,row);
#endif
    }
}
