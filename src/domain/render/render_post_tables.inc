/* Static for a single frame; prepared on the render thread before workers
   start and read-only until their barrier. Preserve the order of channel
   multiplies and truncation (combining shade*blood changes dark pixels). */
typedef struct {
    float shade,keepR,keepG,keepB,addR,veinR,veinG,veinB;
} PostMask;
static PostMask postMask[256];
static int postSpeck[256];
#ifdef CANITY_POST_SSE2
static __m128 postKeepV[256], postVeinV[256];
#endif
static void PrepareActivePost(void) {
    float stress=perception.stress,crisis=perception.contamination;
    float beat=.5f+.5f*sinf((float)g_timeSec*6.0f);
    int dark=(int)(256*perception.vignette),q=RenderCosmeticQuality();
    float grain=q<2 && (pitchLookEnabled || vignetteOn)?perception.grain/(1+q):0;
    for(int i=0;i<256;i++) {
        float edge=i/255.0f;
        float blood=vignetteOn?(stress*edge*.52f+crisis*(.10f+beat*.12f)):0;
        float vein=crisis*edge*.6f;
        PostMask *m=&postMask[i];
        m->shade=1-edge*dark/256.0f;
        m->keepR=1-blood;m->keepG=1-blood*.9f;m->keepB=1-blood*.85f;
        m->addR=145*blood;m->veinR=45*vein;m->veinG=32*vein;m->veinB=28*vein;
#ifdef CANITY_POST_SSE2
        postKeepV[i]=_mm_setr_ps(m->keepB,m->keepG,m->keepR,0);
        postVeinV[i]=_mm_setr_ps(m->veinB,m->veinG,m->veinR,0);
#endif
        postSpeck[i]=(int)(((i-128)/128.0f)*grain);
    }
}
/* Calm frames retain the vignette, fabric and stitched border, but their
   stress-only colour/blur/noise terms are all exactly zero. Cache the
   original float -> truncation separately for each 8-bit mask/channel;
   unlike a fixed-point approximation this table also matches boundaries. */
static unsigned char calmShade[256][256];
static int calmShadeDark=-1,calmPostReady;
static void PreparePostFrame(void) {
    calmPostReady=perception.stress==0 && perception.contamination==0 &&
                  perception.grain==0 && !horrorReady &&
                  (!pitchLookEnabled || FxStrength(FX_BLIND)<=0);
    if (!calmPostReady) { PrepareActivePost();return; }
    int dark=(int)(256*perception.vignette);
    if (dark==calmShadeDark) return;
    for (int mask=0; mask<256; ++mask) {
        float shade=1-(mask/255.0f)*dark/256.0f;
        for (int c=0;c<256;++c) calmShade[mask][c]=(unsigned char)(int)(c*shade);
    }
    calmShadeDark=dark;
}
static void RenderCalmPost(int y0,int y1) {
    const int frame=ArtStyleDoll();
    const int fabric=frame && craftTex!=NULL;
    for(int y=y0;y<y1;y++) {
        size_t offset=(size_t)y*renderW;
        unsigned int *row=pixels+offset;
        for(int x=0;x<renderW;x++) {
            unsigned c=row[x],m=vignetteMask?vignetteMask[offset+x]:0;
            const unsigned char *shade=calmShade[m];
            int r=shade[(c>>16)&255],g=shade[(c>>8)&255],b=shade[c&255];
            if(fabric) {
                int k=craftTex[offset+x];
                r=(r*k)>>7;g=(g*k)>>7;b=(b*k)>>7;
                if(r>255)r=255;
                if(g>255)g=255;
                if(b>255)b=255;
            }
            row[x]=(unsigned)(r<<16|g<<8|b);
        }
#ifdef CANITY_WEB
        if(fabric)CraftFrameRow(y,row);
#else
        if(frame)CraftFrameRow(y,row);
#endif
    }
}
