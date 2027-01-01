/* Four complete pixels per vector. Preserve the two legacy truncations
   (blur and tint), including negative pre-clamp speck/ink contributions. */
static inline __m128i PostPairs(const unsigned *p){
    return _mm_unpacklo_epi8(_mm_loadl_epi64((const __m128i *)p),_mm_setzero_si128());
}
static inline __m128 PostBlur4(__m128i channel,__m128i sum,__m128 keep,__m128 weight){
    __m128 a=_mm_mul_ps(_mm_cvtepi32_ps(channel),keep);
    __m128 b=_mm_mul_ps(_mm_cvtepi32_ps(sum),weight);
    return _mm_cvtepi32_ps(_mm_cvttps_epi32(_mm_add_ps(a,b)));
}
static inline __m128i PostClamp4(__m128 tint,__m128i speck,float visibility){
    __m128i v=_mm_add_epi32(_mm_cvttps_epi32(tint),speck);
    if(visibility!=1.f)
        v=_mm_cvttps_epi32(_mm_mul_ps(_mm_cvtepi32_ps(v),_mm_set1_ps(visibility)));
    /* Components are signed values well inside 16 bits. Negative high
       words become zero as well, leaving four 0..255 dwords. */
    return _mm_max_epi16(_mm_setzero_si128(),_mm_min_epi16(v,_mm_set1_epi16(255)));
}
static inline __m128i PostFabric4(__m128i c,__m128i k){
    return _mm_min_epi16(_mm_srli_epi16(_mm_mullo_epi16(c,k),7),_mm_set1_epi16(255));
}
static int PostFourRow(unsigned *row,const unsigned *mid,const unsigned *up,const unsigned *down,
                       const unsigned char *masks,const unsigned char *fabric,int radius,
                       int quality,float stress,float visibility,uint32_t *seed,int *vein,int *ink){
    const float blur=stress*sanityBlurWeight;
    const __m128 keep=_mm_set1_ps(1-blur),weight=_mm_set1_ps(blur*.25f);
    const __m128i byte=_mm_set1_epi32(255),word=_mm_set1_epi32(1023);
    const int stain=quality<2 && vignetteOn && stress>.12f?(int)(stress*14):0;
    int x=0,vp=*vein,ip=*ink;
    uint32_t n=*seed;
    for(;x+3<renderW;x+=4){
        int sx=x/2;
        /* At the two clamped ends duplicate one kernel; never load a
           pair across the right edge, even for odd source widths. */
        int edge=sx<radius || sx+1>=horrorW-radius;
        __m128i sums;
        if(!edge){
            sums=_mm_add_epi16(_mm_add_epi16(PostPairs(mid+sx-radius),PostPairs(mid+sx+radius)),
                               _mm_add_epi16(PostPairs(up+sx),PostPairs(down+sx)));
        }else{
            sx=sx<radius?radius:horrorW-radius-1;
            __m128i a=_mm_set1_epi32((int)mid[sx-radius]),b=_mm_set1_epi32((int)mid[sx+radius]);
            __m128i u=_mm_set1_epi32((int)up[sx]),d=_mm_set1_epi32((int)down[sx]);
            __m128i z=_mm_setzero_si128();
            sums=_mm_add_epi16(_mm_add_epi16(_mm_unpacklo_epi8(a,z),_mm_unpacklo_epi8(b,z)),
                                _mm_add_epi16(_mm_unpacklo_epi8(u,z),_mm_unpacklo_epi8(d,z)));
        }
        __m128i c=_mm_loadu_si128((const __m128i *)(row+x));
        __m128i rb=_mm_and_si128(sums,word);
        __m128 r=PostBlur4(_mm_and_si128(_mm_srli_epi32(c,16),byte),
                           _mm_shuffle_epi32(rb,_MM_SHUFFLE(3,3,1,1)),keep,weight);
        __m128 g=PostBlur4(_mm_and_si128(_mm_srli_epi32(c,8),byte),
                           _mm_shuffle_epi32(_mm_srli_epi32(sums,16),_MM_SHUFFLE(2,2,0,0)),keep,weight);
        __m128 b=PostBlur4(_mm_and_si128(c,byte),_mm_shuffle_epi32(rb,_MM_SHUFFLE(2,2,0,0)),keep,weight);
        const unsigned char *m=masks+x;
        uint32_t n0=n*1664525u+1013904223u,n1=n0*1664525u+1013904223u;
        uint32_t n2=n1*1664525u+1013904223u,n3=n2*1664525u+1013904223u;
        n=n3;
        __m128i speck=_mm_setr_epi32(postSpeck[n0>>24],postSpeck[n1>>24],postSpeck[n2>>24],postSpeck[n3>>24]);
        if(stain && (ip<11 || ip>=74)){
            int lane[4];
            for(int j=0;j<4;j++)lane[j]=(m[j]>=123 && (ip+j<11 || ip+j>=77))?-1:0;
            __m128 active=_mm_castsi128_ps(_mm_loadu_si128((const __m128i *)lane));
            r=_mm_add_ps(r,_mm_and_ps(active,_mm_set1_ps((float)stain)));
            g=_mm_sub_ps(g,_mm_and_ps(active,_mm_set1_ps((float)(stain/2))));
            b=_mm_add_ps(b,_mm_and_ps(active,_mm_set1_ps((float)(stain/3))));
        }
        const PostMask *p0=&postMask[m[0]],*p1=&postMask[m[1]],*p2=&postMask[m[2]],*p3=&postMask[m[3]];
        __m128 shade=_mm_loadu_ps(&p0->shade),kr=_mm_loadu_ps(&p1->shade);
        __m128 kg=_mm_loadu_ps(&p2->shade),kb=_mm_loadu_ps(&p3->shade);
        _MM_TRANSPOSE4_PS(shade,kr,kg,kb);
        r=_mm_add_ps(_mm_mul_ps(_mm_mul_ps(r,shade),kr),_mm_setr_ps(p0->addR,p1->addR,p2->addR,p3->addR));
        g=_mm_mul_ps(_mm_mul_ps(g,shade),kg);
        b=_mm_mul_ps(_mm_mul_ps(b,shade),kb);
        if(quality<2 && (vp<2 || vp>=54)){
            uint32_t bits[4]={n0,n1,n2,n3};
            float vr[4]={0},vg[4]={0},vb[4]={0};
            for(int j=0;j<4;j++)if((vp+j<2 || (vp+j>=57 && vp+j<59)) && (bits[j]&128)){
                vr[j]=postMask[m[j]].veinR;vg[j]=postMask[m[j]].veinG;vb[j]=postMask[m[j]].veinB;
            }
            r=_mm_sub_ps(r,_mm_loadu_ps(vr));g=_mm_sub_ps(g,_mm_loadu_ps(vg));b=_mm_sub_ps(b,_mm_loadu_ps(vb));
        }
        vp+=4;if(vp>=57)vp-=57;
        ip+=4;if(ip>=77)ip-=77;
        __m128i ro=PostClamp4(r,speck,visibility),go=PostClamp4(g,speck,visibility),bo=PostClamp4(b,speck,visibility);
        if(fabric){
            __m128i k=_mm_setr_epi32(fabric[x],fabric[x+1],fabric[x+2],fabric[x+3]);
            ro=PostFabric4(ro,k);go=PostFabric4(go,k);bo=PostFabric4(bo,k);
        }
        __m128i out=_mm_or_si128(bo,_mm_or_si128(_mm_slli_epi32(ro,16),_mm_slli_epi32(go,8)));
        _mm_storeu_si128((__m128i *)(row+x),out);
    }
    *vein=vp;*ink=ip;*seed=n;
    return x;
}
