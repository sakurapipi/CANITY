/* Post-only: the immutable, pre-HUD world → half-res perceptual echo. We
   never move the camera or change depth, crossings, real objects or input.
   Two soft, independent creases let a sliver of the corridor bend back on
   itself. No change to illumination, no synthetic outline or timed flash. */
/* Written only during scene construction, then immutable for echo workers.
   Mark individual projected triangles so gaps between both hands stay open. */
static int foldRowsActive;
#ifndef CANITY_WEB
#define FOLD_GRID ((MAX_SCREEN+7)/8)
static unsigned char foldTiles[FOLD_GRID][FOLD_GRID];
#endif
static float FoldStrength(float t) {
    t=t<0?0:(t>1?1:t);
    return t*(.60f+.40f*t);
}
static int FoldClamp(int p,int n) { return p<0?0:(p>=n?n-1:p); }
static void SanityEchoSource(int y0,int y1) {
    const int q=RenderCosmeticQuality();
    /* Keep Minimum / Low exactly as before. Use the smoothed stress instead
       of jumping straight to a new san value after a hit or at a floor. */
    const float s=FoldStrength((perception.stress-.04f)/.96f)*(q==1?.62f:1.f);
    const float crisis=perception.contamination;
    const int enabled=vignetteOn && q<2 && s>.003f && renderW>=64 && renderH>=32;
    const float phase=(float)g_timeSec;
    for(int y=(y0+1)/2;y<(y1+1)/2;y++){
        const int yy=y*2;
        const unsigned *line=pixels+(size_t)yy*renderW;
        unsigned *dst=horrorSource+(size_t)y*horrorW;
        for(int x=0;x<horrorW;x++)dst[x]=line[x*2];
        if(!enabled)continue;
        const float v=yy/(float)renderH;
        /* Creases progress at <0.2 Hz and never reach the middle 40%.
           All sine and division is once per scanline, not per sample. */
        for(int side=0;side<2;side++){
            const int inward=side?-1:1,start=side?2*(horrorW-1):0;
            const float wave=sinf(phase*(side?.74f:.89f)+v*(side?6.2f:5.f)+side*2.3f);
            const float bend=sinf(phase*.57f-v*8.f+side);
            const int reach=(int)(renderW*(.15f+.125f*s+.020f*crisis+.017f*wave));
            const float crease=reach*(.74f+.12f*wave);
            /* Q12 incremental weights keep the source traversal cheap. */
            const int reachHalf=(reach+1)/2, exposure=(int)(s*s*(136.f+78.f*crisis));
            const int shiftDx=(int)(4096.f*(-5.3f*s));
            const int liftDy=(int)(4096.f*(-renderH*.084f*s*bend)/reachHalf);
            const int slipDx=(int)(4096.f*(-renderW*.017f*s*wave)/reachHalf);
            const int splitDx=(int)(4096.f*(-renderW*.0085f*s)/reachHalf);
            int shift=(int)(4096.f*crease*2.65f*s),lift=-liftDy*reachHalf;
            int slip=-slipDx*reachHalf,split=-splitDx*reachHalf;
            for(int ix=0;ix<reachHalf;ix++,shift+=shiftDx,lift+=liftDy,slip+=slipDx,split+=splitDx){
                int d=ix*2;
                int folded=start+inward*(d+(shift>0?shift/4096:0)+slip/4096);
                int splitPx=split/4096;
                int sy=FoldClamp(yy+lift/4096,renderH);
                int sx=FoldClamp(folded,renderW),sr=FoldClamp(folded+inward*splitPx,renderW);
#ifndef CANITY_WEB
                if(foldRowsActive && (foldTiles[yy>>3][(start+inward*d)>>3] ||
                    foldTiles[sy>>3][sx>>3] || foldTiles[sy>>3][sr>>3]))continue;
#endif
                const unsigned *from=pixels+(size_t)sy*renderW;
                unsigned a=from[sx],b=from[sr];
                /* Offset the red plate only; green/blue retain the real
                   light. The original post blends this echo with the scene. */
                unsigned rgb=(a&0x00ffffu)|(b&0xff0000u);
                if(shift>0 && exposure){
                    /* A crease doubles a real reflected face; lift only the
                       returned light (black remains black). No luminous UI rim. */
                    unsigned rr=(rgb>>16)&255,gg=(rgb>>8)&255,bb=rgb&255;
                    rr+=((255-rr)*rr*(unsigned)exposure)>>16;
                    gg+=((255-gg)*gg*(unsigned)exposure)>>16;
                    bb+=((255-bb)*bb*(unsigned)exposure)>>16;
                    rgb=(rr<<16)|(gg<<8)|bb;
                }
                dst[side?horrorW-1-ix:ix]=rgb;
            }
        }
    }
}
