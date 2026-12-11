/* Material for the closed orbit hull. The source atlas and its front-facing
 * tell are still authoritative. This is a circular UV track (0/255 front
 * joint, 64/192 flanks, 128 the rear), with y in stock 512px canvas units.
 * Evaluate only while baking row profiles. All features are broad enough
 * to survive downsampling and use the restrained stock metal/cloth palette.
 * No paint can change geometry, UVs, pose, coverage, threat cues or lighting. */

static int TurnDist(int a,int b) {return a>b?a-b:b-a;}
static int TurnIn(int v,int lo,int hi) {return v>=lo && v<=hi;}

static unsigned TurnMix(unsigned a,unsigned b,unsigned weight) {
    unsigned inv=256u-weight;
    unsigned rb=(((a&0xff00ffu)*inv+(b&0xff00ffu)*weight)>>8)&0xff00ffu;
    unsigned g=(((a&0x00ff00u)*inv+(b&0x00ff00u)*weight)>>8)&0x00ff00u;
    return rb|g;
}

/* Recessed pocket, raised lip, and broad lower return. The anti-aliasing for
 * these edges comes from the baked angular interpolation, not speckling. */
static unsigned TurnPanel(unsigned base,int u,int y,int centre,int span,int top,int bottom,
                          unsigned face,unsigned light,unsigned dark) {
    int d=TurnDist(u,centre);
    if(!TurnIn(y,top,bottom)||d>span)return base;
    if((y==top||y==bottom) && d>span-4)return base;
    if(y<=top+1 || (d>=span-4 && u<centre))return light;
    if(y>=bottom-2 || d>=span-4)return dark;
    return face;
}

static unsigned TurnHunter(int family,int part,int y,int u) {
    /* Shape matches the ordinary, low and long-neck stock rigs. */
    static const unsigned char head[3]={51,112,24}, radius[3]={15,19,10};
    static const unsigned char shoulder[3]={83,136,95}, hip[3]={177,203,158};
    static const unsigned char knee[3]={214,224,205};
    int r=radius[family],h=head[family],s=shoulder[family],p=hip[family];
    int side=TurnDist(TurnDist(u,128),64),back=TurnDist(u,128);
    unsigned c=0x69736d;
    if(part){
        c=side<=20?0x677572:0x4b5c59;
        if(TurnDist(y,knee[family])<=4 || TurnDist(y,s+39)<=3){
            /* Pin sockets are flush to joint axis; no phantom eyes on limbs. */
            if(side<=11)c=TurnDist(y,knee[family])<=2?0x333f43:0x9b9d85;
        }else if(y>knee[family]+3){
            if(side<=9)c=0x7e897f;
            if(y==239)c=0x303e44;
        }else if(back<=6)c=0x7d8981;
        return c;
    }
    if(y<h+1.48f*r){
        int ridge=back-(h-y)/3;
        c=back<=41?0x6d7771:0x7c8881;
        if(ridge>=-6 && ridge<=6 && y>=h-r)c=0x4b5959;
        if(TurnDist(ridge,-9)<=2 && y>=h-r)c=0x929884;
        if(side<=9 && TurnDist(y,h-4)<=3)c=0x4f5e5c;
        if(y>=h+r)c=0x3a484a;
        return c;
    }
    if(y<s){
        /* Stack of neck bearings. The long neck reads from behind without
         * copying the face onto the articulated spine. */
        return (y+3)%9<5?0x667572:0x33454b;
    }
    if(y<p-10){
        c=TurnPanel(0x596865,u,y,128,50,s+6,p-14,0x788177,0xa2a28b,0x404e50);
        if(TurnIn(y,s+12,p-17) && (TurnDist(u,92)<=4 || TurnDist(u,166)<=4))c=0x37484a;
        if(TurnIn(y,s+9,p-18) && (TurnDist(u,89)<=2 || TurnDist(u,162)<=2))c=0x8f9481;
        if(back<=19 && TurnIn(y,s+15,p-22)){
            c=TurnPanel(c,u,y,128,19,s+15,p-22,0x526260,0x909581,0x344349);
            if(back<=13 && (y-s-21)%12>=0 && (y-s-21)%12<=2)c=0x35454a;
        }
        if(side<=11 && TurnIn(y,s+14,p-16))c=0x7b897e;
        if(TurnIn(y,s+27,s+33) && TurnDist(u,173)<=11)c=0x7b6557;
        return c;
    }
    if(back<=31 && y<=p+5)c=0x59696a;
    if(y>p+5 && side<10)c=0x8a9988;
    return c;
}

static unsigned TurnLight(int part,int y,int u) {
    int rear=TurnDist(u,128),side=TurnDist(rear,64);
    if(part)return (side<=10 || TurnDist(y,207)<=3)?0x858e7f:0x556866;
    if(y<66){
        /* Rear of optical housing: a muted service cap, never mirrored
         * illuminated eyes. Circular range compresses naturally at angles. */
        int port=TurnDist(y,48)*4+rear;
        if(port<=19)return 0x40545a;
        if(port<=27)return 0x889694;
        return side<10?0x87938d:0x697b78;
    }
    if(y<90)return y%8<4?0x728582:0x4a5a5d;
    if(y<=159){
        unsigned c=TurnPanel(0x667a77,u,y,128,44,97,151,0x779088,0x9eaaa0,0x415458);
        if(TurnIn(y,106,144) && (TurnDist(u,113)<10 || TurnDist(u,145)<10))
            c=(y-104)%8<=2?0x2d434b:0x527070;
        if(side<=13 && TurnIn(y,99,143))c=0x80978e;
        return c;
    }
    return 0x556866;
}

static unsigned TurnCollector(int part,int y,int u) {
    int rear=TurnDist(u,128);
    /* Convex salvage dish retains the front lip. Rear reads as a pressed
     * dish with darker rolled seam and central mounting bracket. */
    if(part==1 && TurnIn(y,90,139)){
        int ring=rear+TurnDist(y,116)*2;
        if(ring<18)return 0x4e6160;
        if(ring<24)return 0x9c9c86;
        if(TurnDist(ring,42)<=3 || TurnDist(ring,65)<=3)return 0x4e6463;
        return ring<68?0x778680:0x858d82;
    }
    if(part)return TurnDist(u,64)<=8?0x869082:0x51615d;
    if(y<100)return rear<13?0x586963:0x7d8b83;
    if(y>167)return (rear<8 && TurnDist(y,215)<=4)?0x9f9e83:0x566863;
    unsigned c=TurnPanel(0x697772,u,y,128,38,108,163,0x7d8879,0x9e9e82,0x48595a);
    int sling=119+(y-113)*3/4;
    if(TurnDist(u,sling)<12 && TurnIn(y,106,165))c=0x685e50;
    if(TurnDist(u,sling-10)<3 && TurnIn(y,106,165))c=0x9a9279;
    if(TurnIn(y,125,134) && TurnDist(u,sling)<=9)c=0x999a89;
    return c;
}

static unsigned TurnCloth(int warden,int part,int y,int u) {
    int rear=TurnDist(u,128);
    if(part){
        /* Warden's staff and its lantern have their own form. The dull
         * reflector and spines wrap around the glass, not a new light tell. */
        if(warden && part==2 && TurnIn(y,47,85)){
            if(rear<=7 || TurnDist(u,67)<=5 || TurnDist(u,190)<=5)return 0x4d6564;
            if(TurnDist(y,66)>=13)return 0x71827a;
            return 0x9b987a;
        }
        if(warden && part==2 && y>187)return 0x5f716b;
        return TurnDist(u,64)<12?0x839085:0x546863;
    }
    if(y<(warden?90:71)){
        int serge=TurnDist(u,128+(y-46)/4);
        if(warden)return serge<6?0x556967:serge<12?0x9ba592:0x6a7a73;
        return serge<6?0x3c4a46:serge<11?0x798478:0x59685e;
    }
    if(y<(warden?143:119)){
        int yoke=(warden?112:99)-rear/6;
        if(TurnDist(y,yoke)<3)return 0x505f57;
        if(y==yoke-3)return 0x9a9c86;
        return rear<=34?0x788579:0x68796f;
    }
    if(warden){
        int fan=TurnDist(u,128)*124/(115+y-143);
        /* Bound waist gathers continue all the way around the cloak. */
        if(rear<47 && TurnDist(y,176+rear/9)<=2)return y<=176+rear/9?0x879085:0x465855;
        if(fan<=4)return 0x3b4f51;
        if(fan%22<=5)return 0x495d5a;
        if(fan%22<=9)return 0x849588;
        if(y>=238)return y<=241?0x7c8a7d:0x435554;
        return rear<36?0x748478:0x65776e;
    }
    int fold=(u+(y-116)/7)%24;
    int lo=y>207?1:0;
    if(fold<=5)return lo?0x344741:0x46574b;
    if(fold<=8)return 0x748371;
    return lo?(rear<39?0x526657:0x485d50):(rear<39?0x5d7062:0x50665b);
}

static unsigned TurnMimic(int part,int y,int u) {
    int rear=TurnDist(u,128),side=TurnDist(rear,64);
    if(y>215 && part)return side<14?0x828a77:0x485953;
    /* Inner hinge shoulders connect to broad rear timber. The lid and body
     * stay separate pieces; we do not stretch the frontal teeth around. */
    if(y>101 && y<164 && rear>53)return 0x302b29;
    int seam=y+rear/12;
    unsigned c=seam%16<=2?0x504d46:seam%16<=4?0x8e8875:0x736a58;
    if(side<=7)c=0x45504e;
    if(y>=92 && y<=113 && rear<52){
        int strap=TurnDist(u,103),other=TurnDist(u,155);
        if(strap<=10 || other<=10){
            if(TurnDist(y,100)<=2)return 0x303c40;
            return strap==9||other==9?0xa19b80:0x77827a;
        }
    }
    if(TurnIn(y,172,211) && (TurnDist(u,100)<7 || TurnDist(u,157)<7))
        c=y<178?0x9a9a81:0x545e58;
    return c;
}

static unsigned TurnSpider(int part,int y,int u) {
    int rear=TurnDist(u,128),side=TurnDist(rear,64);
    if(part){
        if(side<14 && (y+7)%17<4)return 0x819588;
        return side<=20?0x62796f:0x4f6360;
    }
    if(y>=126 && y<=179){
        /* Adjacent scutes have the same lap direction around the shell,
         * with a dorsal longitudinal seam. This never adds new eye spots. */
        int lap=(y+rear/8)%12;
        if(lap<2)return 0x40504f;
        if(lap<4)return 0xa0987c;
        if(rear<=5)return 0x575b50;
        if(rear<25)return 0x898e78;
        return 0x758479;
    }
    if(TurnIn(y,180,194) && rear<=20)return ((y-180)%5)<2?0x394a48:0x607872;
    return 0x6d8178;
}

static unsigned CreatureOrbitPigment(unsigned base,int family,int part,int rowIn512,int u) {
    u&=255;
    int arc=u<=128?u:256-u;
    int y=rowIn512/2; /* original bake artwork uses nominal 256px */
    unsigned art;
    switch(family){
    case 0: case 1: case 2: art=TurnHunter(family,part,y,u);break;
    case 3: art=TurnLight(part,y,u);break;
    case 4: art=TurnCollector(part,y,u);break;
    case 5: art=TurnCloth(0,part,y,u);break;
    case 6: case 7: art=TurnCloth(1,part,y,u);break;
    case 8: art=TurnMimic(part,y,u);break;
    case 9: art=TurnSpider(part,y,u);break;
    default: return base&0xffffffu;
    }
    /* Blend the side leading edge into the sampled stock pigment. The back
     * is independent, not an average with bright front facial features. */
    if(arc>=61)return art;
    unsigned blend=arc<=25?0u:(unsigned)(arc-25)*256u/36u;
    return TurnMix(base,art,blend);
}
