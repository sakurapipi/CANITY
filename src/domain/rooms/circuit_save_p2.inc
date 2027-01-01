/* Only the serialized COPY uses packed fields. The live panel always has
   a plain face, plain recess and real x/y. Keep SaveBlob offsets unchanged.
   A wire stores 10..17 hops from relay to post. Each hop is a cardinal
   direction. Bits are bounded so conversion to signed int is lossless.

   relay.face    0..1 wall normal, 2..29 first 14 hops
   relay.recess  0..5 last 3 hops, 6..8 extra hop count, 9..22 pressure
   master.face   SAVED_PATHS identifies this wire format
   master.recess 0..6 latch/fuse/plan, 7..20 pressure or door travel
   A held key, a release edge and an audio event are never serialized. */
static unsigned packFraction(float value){
    return (unsigned)(10000.f*fminf(1.f,fmaxf(0.f,value))+.5f);
}
Circuit257 CircuitCapture(void){
    Circuit257 saved=grid257;
    if(!CircuitIsolated())return saved;
    for(int i=0;i<3;i++){
        const FeederPath *path=&paths[i];
        unsigned normal=(unsigned)saved.panel[i].face;
        unsigned detail=packFraction(drive.pressure[i])<<9;
        detail|=(unsigned)(path->len-LINE_MIN)<<6;
        for(int j=0;j<path->len;j++){
            unsigned side=path->dir[j];
            if(j<14)normal|=side<<(2+2*j);
            else detail|=side<<(2*(j-14));
        }
        if(currentLevel==2 && !breakerOpen)detail|=(drive.stage[i]|((unsigned)ceilf(drive.cooling[i]*2.f)<<2))<<23;
        saved.panel[i].face=(int)normal;
        saved.panel[i].recess=(int)detail;
    }
    if(currentLevel==2 && !breakerOpen)saved.panel[3].recess|=(int)((drive.stage[3]|((unsigned)ceilf(drive.cooling[3]*2.f)<<2))<<21);
    saved.panel[3].face=SAVED_PATHS;
    saved.panel[3].recess|=(int)(packFraction(breakerOpen?drive.gate:drive.pressure[3])<<7);
    return saved;
}
static int decodeFeeders(Circuit257 *s,FeederPath stored[3],float pressure[4],float *lift){
    if(s->count!=3)return 0;
    unsigned meta=(unsigned)s->panel[3].recess;
    if(currentLevel==2 && !breakerOpen){
        for(int i=0;i<4;i++){
            unsigned packed=i<3?(unsigned)s->panel[i].recess>>23:meta>>21;
            unsigned part=packed&3u,ticks=packed>>2;
            if(ticks>30 || (ticks && part!=2) || (packed && (i<3?(meta&(1u<<i))!=0:s->done!=3)))return 0;
            drive.stage[i]=part;drive.cooling[i]=ticks*.5f;
            if(i<3)s->panel[i].recess&=0x7fffff;
        }
        meta&=0x1fffff;
    }
    unsigned progress=meta>>7;
    if(progress>10000 || (!breakerOpen && progress && s->done!=3))return 0;
    if(!breakerOpen && progress>(currentLevel==2?9300u:(meta&FUSE_LINK)?9300u:9000u))return 0;
    if(breakerOpen)*lift=progress*.0001f;
    else pressure[3]=progress*.0001f;
    s->panel[3].face=ISOLATED;
    s->panel[3].recess=(int)(meta&127);
    for(int i=0;i<3;i++){
        unsigned normal=(unsigned)s->panel[i].face,detail=(unsigned)s->panel[i].recess;
        unsigned value=detail>>9;
        if(value>9200 || ((meta&(1u<<i)) && value))return 0;
        pressure[i]=value*.0001f;
        s->panel[i].face=(int)(normal&3);
        s->panel[i].recess=0;
        int len=LINE_MIN+(int)((detail>>6)&7);
        stored[i].len=(unsigned char)len;
        normal>>=2;detail&=63;
        for(int j=0;j<len;j++){
            unsigned *bits=j<14?&normal:&detail;
            stored[i].dir[j]=(unsigned char)(*bits&3);
            *bits>>=2;
        }
        if(normal || detail)return 0;
    }
    return 1;
}
