/* Seven material families; shared gameplay identity, distinct silhouettes. */
#include "sprite_bake.h"
#include "common.h"
static const unsigned body[7]={0x817365,0x71858B,0x77372D,0xA1B4A0,0x568DA6,0x977344,0x824B42};
static const unsigned lamp[7]={0xC8B58D,0xA6C1CF,0xD26C4F,0xA8DFC0,0x8AE3E8,0xDFB56A,0xD9947D};
static void Rivets(float x,float y,int n) {
    for(int i=0;i<n;i++){cvEllipse(x+i*20,y,2,2,0x101719,1);cvEllipse(x+i*20-1,y-1,1,1,0xB3B8A4,.7f);}
}
/* Relief for existing concealment shells. This is called once per sprite bake,
 * never by drawing or interaction code. Details stay on the opaque face and
 * outside the shared pull/indicator at (168,161), preserving each alpha mask
 * and the concealment silhouette even in the lowest quality tier. */
static void HideFastener(float x,float y,unsigned glint) {
    cvEllipse(x+.55f,y+.6f,2.55f,2.4f,0x11191A,.86f);
    cvEllipse(x-.3f,y-.45f,1.45f,1.45f,glint,.76f);
    cvLine(x-.8f,y+.1f,x+.75f,y+.1f,.75f,0x253131,.85f);
}

static void HideRelief(int theme) {
    switch(theme) {
    case 0: /* Chiselled jambs, layered oak panels and hand-forged strap hinges. */
        cvLine(73,79,73,221,8,0x262524,.8f);
        cvLine(77,87,77,223,2.3f,0xA18C72,.6f);
        cvLine(181,76,181,224,8,0x241F1C,.81f);
        for(int y=79;y<=205;y+=21) {
            cvLine(69,y,80,y,1.8f,0x302923,.92f);
            cvLine(176,y-5,188,y-5,1.7f,0x302923,.87f);
        }
        for(int x=87;x<=157;x+=18) {
            cvLine(x,72,x,219,1.9f,0x74553E,.56f);
            cvLine(x+3,76,x+1,215,1.0f,0x756348,.62f);
            float top=120+(x%3)*10;
            cvLine(x+5,top,x+8,top+31,1.25f,0x242424,.76f);
        }
        cvPoly((float[]){88,99,140,100,153,106,120,109,88,109},5,0x524E3E,1);
        cvPoly((float[]){88,191,139,193,154,198,120,201,88,201},5,0x524E3E,1);
        cvLine(90,100,137,101,1.5f,0xAA946A,.82f);
        cvLine(90,192,137,194,1.6f,0xAA946A,.80f);
        HideFastener(95,104,0xA18760);HideFastener(127,104,0xA18760);
        HideFastener(95,196,0xA18760);HideFastener(127,198,0xA18760);
        break;
    case 1: /* Folded-steel door recessed in a box frame; barred vision slot. */
        cvPolyGrad((float[]){64,49,74,51,74,218,65,225},4,0x8B9998,0x3A484B,.9f);
        cvPoly((float[]){179,56,190,48,195,224,181,218},4,0x20272A,.94f);
        cvPoly((float[]){79,62,177,62,177,109,79,109},4,0x15242A,.92f);
        cvLine(82,65,173,65,2,0x8C9E9F,.7f);
        cvLine(82,106,173,106,1.85f,0x738889,.86f);
        for(int i=0;i<6;i++){
            float x=93+13*i;
            cvLine(x,73,x,101,4.1f,0x4C6268,1);
            cvLine(x-1.1f,75,x-1.1f,99,1.1f,0xABBCB8,.85f);
        }
        cvPolyGrad((float[]){88,128,164,126,164,203,91,200},4,0x263A41,0x52656A,.89f);
        cvLine(91,200,162,203,2.2f,0x788C8B,.85f);
        for(int y=140;y<183;y+=11) {
            cvLine(99,y,136,y,2.9f,0x1A272B,.85f);
            cvLine(100,y+2,136,y+2,1.2f,0x829088,.6f);
        }
        HideFastener(85,115,0x90A5A3);HideFastener(168,115,0x90A5A3);
        HideFastener(90,208,0x90A5A3);HideFastener(163,210,0x90A5A3);
        break;
    case 2: /* Timber canopy has a fitted fascia and woven inspection grille. */
        cvPolyGrad((float[]){63,69,128,25,192,68,184,68,128,32,75,69},6,
                   0x925D49,0x392322,.9f);
        cvLine(83,69,128,38,2.1f,0xB48059,.6f);
        cvLine(173,69,128,38,2.1f,0x6A4936,.85f);
        cvPoly((float[]){87,84,167,84,167,132,87,132},4,0x221619,.84f);
        for(int x=94;x<166;x+=13) {
            cvLine(x,87,x,130,2.4f,0x8D6D4D,.9f);
            cvLine(x+1,88,x+1,128,.75f,0xAC8A66,.86f);
        }
        for(int y=94;y<132;y+=11) {
            cvLine(91,y,164,y,2.25f,0x3A251B,.98f);
            cvLine(91,y-1,163,y-1,1.05f,0xA78253,.71f);
        }
        cvPolyGrad((float[]){93,143,156,143,156,214,93,214},4,0x482D27,0x2C1C21,.97f);
        cvLine(95,145,153,145,1.5f,0x836047,.84f);
        cvLine(95,146,95,213,2.0f,0x70543E,.89f);
        cvLine(95,213,155,213,2.0f,0x19151A,.91f);
        cvLine(100,151,101,199,1.0f,0x705140,.6f);
        cvLine(149,154,145,208,1.0f,0x765340,.66f);
        break;
    case 3: /* Rail, stitched folds and weighted canvas hem. Retain the cross. */
        cvLine(66,42,189,42,5.0f,0x3D5B57,.9f);
        cvLine(68,40,187,40,1.9f,0xBCD0BF,.88f);
        for(int i=0;i<7;i++) {
            float x=76+i*16;
            cvEllipse(x,55,3,3,0x3F5C53,.88f);
            cvEllipse(x,54,1.25f,1.35f,0xCBD3AF,.7f);
            cvPolyGrad((float[]){x,58,x+8,57,x+8,207,x+13,217,x+2,215,x+3,162},6,
                       0xBBC8AE,0x465B52,.48f);
            cvLine(x+2,65,x+5,216,1.35f,0x354D44,.68f);
        }
        cvLine(70,216,184,217,3.2f,0x263B39,.83f);
        cvLine(72,212,183,213,1.45f,0xADBCA4,.63f);
        for(int x=73;x<182;x+=5)cvLine(x,214,x+2.6f,214,.82f,0xCDD1B4,.68f);
        /* Refresh the existing non-emissive identity marking over the fabric. */
        cvLine(130,82,130,112,5,0x799F91,1);
        cvLine(116,97,144,97,5,0x799F91,1);
        break;
    case 4: /* Gasketed pressure glass, angled shoulder returns and a frost ledge. */
        cvLine(68,69,89,42,3.9f,0xA2C7C8,.78f);
        cvLine(169,43,190,66,3.9f,0x284A5C,.92f);
        cvLine(69,70,69,217,3.75f,0x7295A0,.7f);
        cvLine(188,68,188,218,7,0x203B4E,.89f);
        cvEllipse(128,105,38,40,0x3E5961,1);
        cvEllipse(127,100,35,38,0x94B3B7,1);
        cvEllipse(128,102,30,34,0x182D3A,1);
        cvEllipse(128,102,27.25f,30.4f,0x365962,1);
        cvLine(113,80,103,102,3.5f,0x92B8BE,.65f);
        cvLine(121,78,111,103,1.6f,0x82ABB2,.68f);
        cvPoly((float[]){109,120,116,116,125,120,133,115,143,120,146,116,140,126,124,131,115,128},9,
               0x749CA2,.77f);
        cvLine(82,157,174,157,2.35f,0x769CAD,.72f);
        cvLine(84,205,168,205,2.35f,0x172D3C,.94f);
        HideFastener(84,164,0x97B7B7);HideFastener(84,196,0x97B7B7);
        HideFastener(169,196,0x97B7B7);
        break;
    case 5: /* Cast-iron drum, pipe collars, recessed handwheel, cast seam. */
        cvEllipse(128,64,51,22,0x665A41,.84f);
        cvEllipse(128,63,45,16,0x8A7650,.77f);
        cvPolyGrad((float[]){78,74,174,74,178,198,168,215,91,218,78,209},
                   6,0x92784E,0x494235,.91f);
        cvLine(85,78,85,209,3.9f,0xA28E64,.85f);
        cvLine(172,78,172,210,6.2f,0x3F392D,.92f);
        cvLine(88,200,167,201,2.8f,0x3A3529,.9f);
        cvLine(87,198,166,199,1.3f,0xA28B61,.68f);
        for(int j=0;j<2;j++) {
            float x=j?207:51,y=j?126:102;
            cvLine(x-3.7f,y,x-3.7f,211,1.4f,0x9B9571,.95f);
            cvLine(x+3.7f,y,x+3.7f,213,1.4f,0x2B302B,.95f);
            for(int k=0;k<2;k++){
                float yy=y+13+k*57;
                cvLine(x-5.65f,yy,x+5.65f,yy,5,0x383A2D,1);
                cvLine(x-4.65f,yy-2,x+4.65f,yy-2,1.25f,0x968862,.92f);
            }
        }
        cvEllipse(128,134,33,37,0x8D7954,1);
        cvEllipse(128,136,29,34,0x292F2B,1);
        cvEllipse(128,136,20.5f,24,0xA0996D,1);
        cvEllipse(128,137,15.4f,17.8f,0x36483E,1);
        for(int i=0;i<3;i++){
            const float fx[3]={128,112,144},fy[3]={117,149,149};
            cvLine(128,137,fx[i],fy[i],4.7f,0xAAA281,1);
        }
        cvEllipse(128,136,6.6f,6.6f,0x544B34,1);
        HideFastener(98,114,0xAB9B72);HideFastener(155,152,0xAB9B72);
        break;
    default: /* Organic recess. Back wall and chest-like rib returns, no glow. */
        cvEllipse(128,144,25,64,0x15191C,.86f);
        for(int i=0;i<6;i++){
            float y=64+i*28,scale=(i==0 || i==5)?.62f:1.f;
            float x=110-23*scale;
            cvLine(x,y+1,110,y+15,6,0x543333,.89f);
            cvLine(x,y-2,107,y+11,3,0xB0856B,.81f);
            cvLine(256-x,y+1,146,y+15,6,0x513130,.89f);
            cvLine(256-x,y-2,149,y+11,3,0xA37663,.81f);
        }
        cvLine(129,79,127,120,3.8f,0x825D57,.82f);
        cvLine(127,122,123,190,2.4f,0x74504B,.78f);
        cvLine(116,100,111,115,1.2f,0x9E6654,.62f);
        cvLine(141,163,145,176,1.0f,0x97624F,.64f);
        break;
    }
}

static void HideShell(int theme) {
    unsigned c=body[theme],a=lamp[theme];
    cvEllipse(128,238,68,9,0x05090B,.7f);
    switch(theme) {
    case 0: /* Masonry alcove and a heavy timber shutter. */
        cvEllipse(128,54,60,35,c,1);
        cvPolyGrad((float[]){66,58,190,58,190,233,66,233},4,c,0x302A26,1);
        cvEllipse(128,62,43,24,0x202526,1);
        cvPoly((float[]){83,62,173,62,173,224,83,224},4,0x3C3B32,1);
        for(int x=94;x<170;x+=18)cvLine(x,70,x,223,2,0x171E20,.8f);
        cvLine(85,103,171,103,5,0x72674B,1);cvLine(85,195,171,195,5,0x72674B,1);break;
    case 1: /* Steel shelter with a barred inspection slit. */
        cvPolyGrad((float[]){61,232,61,40,190,40,199,232},4,c,0x28353A,1);
        cvPoly((float[]){75,53,180,53,180,219,75,219},4,0x35444B,1);
        cvPoly((float[]){87,72,166,72,166,107,87,107},4,0x071219,1);
        for(int x=95;x<165;x+=14)cvLine(x,72,x,107,3,0x8C9896,1);
        Rivets(76,44,6);break;
    case 2: /* Red confessional, pitched canopy and carved lattice. */
        cvPoly((float[]){55,71,128,20,202,71},3,0x4D2420,1);
        cvPolyGrad((float[]){66,71,190,71,190,233,66,233},4,c,0x28191B,1);
        cvPoly((float[]){86,83,168,83,168,226,86,226},4,0x281A20,1);
        for(int i=0;i<5;i++){cvLine(90+i*15,88,90+i*15,129,2,0xA47C5A,.8f);}
        cvLine(79,76,79,228,6,0xA78463,1);cvLine(177,76,177,228,6,0xA78463,1);break;
    case 3: /* Hospital privacy capsule, curtain instead of a cupboard door. */
        cvLine(60,235,60,42,8,0x718F8B,1);cvLine(197,235,197,42,8,0x718F8B,1);
        cvLine(60,42,197,42,9,0xBED0BB,1);
        cvPolyGrad((float[]){67,50,190,50,190,225,67,225},4,c,0x435D59,1);
        for(int i=0;i<7;i++)cvLine(74+i*17,52,74+i*17,221,5,i%2?0x566E61:0xBCCBBB,.65f);
        cvLine(130,82,130,112,5,0x799F91,1);cvLine(116,97,144,97,5,0x799F91,1);break;
    case 4: /* Frosted chamber: angled shoulders, round pressure window. */
        cvPolyGrad((float[]){62,227,62,64,86,35,170,35,196,64,196,227},6,c,0x1F4052,1);
        cvEllipse(128,102,39,43,0xBEDADB,1);cvEllipse(128,102,30,34,0x244451,1);
        for(int i=0;i<4;i++)cvLine(100+i*15,76,94+i*14,123,2,0x7CBBCE,.6f);
        cvPoly((float[]){80,156,177,156,177,212,80,212},4,0x2A4D5E,1);break;
    case 5: /* Industrial boiler refuge with side pipes and inspection wheel. */
        cvEllipse(128,62,58,29,c,1);
        cvPolyGrad((float[]){70,61,186,61,186,221,70,221},4,c,0x403728,1);
        cvEllipse(128,219,58,13,0x574B36,1);
        cvLine(51,218,51,74,12,0x5C5946,1);cvLine(207,218,207,98,12,0x5C5946,1);
        cvEllipse(128,135,32,40,0x26312F,1);cvEllipse(128,135,19,23,0x5A6B5C,1);
        cvLine(110,135,146,135,5,0x9D9C75,1);cvLine(128,114,128,156,5,0x9D9C75,1);break;
    case 6: /* Ribbed organic shelter, visibly open seam. */
        cvEllipse(128,135,64,99,c,1);cvEllipse(128,143,36,76,0x201E22,1);
        for(int i=0;i<6;i++) {
            float y=64+i*28;
            cvLine(77,y,111,y+19,8,0xB39375,1);cvLine(179,y,145,y+19,8,0xB39375,1);
        }
        cvLine(128,68,123,208,4,0x572A28,.85f);break;
    }
    HideRelief(theme);
    cvEllipse(170,164,5,8,0x090F14,1);cvEllipse(168,161,2,3,a,.85f);
}
static void SupplyCase(int theme,int state) {
    unsigned c=body[theme],a=lamp[theme];
    float top=state==1?119:146;
    if(theme==3) { /* Medical transport case on short legs. */
        cvLine(73,213,67,238,6,0x82958B,1);cvLine(183,213,191,238,6,0x82958B,1);
    }
    cvPolyGrad((float[]){53,153,196,153,205,226,49,226},4,c,0x202A2C,1);
    cvPoly((float[]){61,157,190,157,190,214,61,214},4,0x131D23,1);
    cvPolyGrad((float[]){53,top,184,top-20,201,top+13,67,top+32},4,c,0x314349,1);
    if(state!=1)cvPolyGrad((float[]){62,168,190,154,190,218,62,226},4,c,0x2A302F,1);
    /* A real return on the folded lid and inset corner hardware give this
     * low-res world prop depth even when its theme marking occupies the front. */
    cvPolyGrad((float[]){67,top+25,196,top+6,200,top+12,67,top+31},4,0x738282,0x262F32,.84f);
    cvLine(69,top+25,195,top+7,1.6f,a,.78f);
    for(int end=0;end<2;end++){
        float x=end?196:54, d=end?-1.f:1.f;
        cvPolyGrad((float[]){x,207,x+d*5,209,x+d*15,218,x+d*15,223,x,223},
                   5,0x8B9690,0x465350,.92f);
        cvLine(x+d,208,x+d*13,218,1.4f,a,.82f);
        cvEllipse(x+d*5,217,2,2,0x1B292E,1);
    }
    switch(theme) {
    case 0:for(int x=77;x<187;x+=23)cvLine(x,174,x,219,3,0x4A4034,1);break;
    case 1:for(int x=80;x<185;x+=23)cvLine(x,175,x,215,5,0xACB8AC,.8f);Rivets(72,164,6);break;
    case 2:cvLine(89,187,159,201,5,0xB78452,1);cvLine(158,181,89,208,5,0xB78452,1);break;
    case 3:cvLine(126,177,126,209,6,0xBCD5B9,1);cvLine(111,193,141,193,6,0xBCD5B9,1);break;
    case 4:cvLine(76,208,180,195,4,a,.85f);cvEllipse(128,187,15,9,0x80B8C8,.6f);break;
    case 5:cvLine(81,166,81,220,7,0xC2A36A,1);cvLine(171,159,171,215,7,0xC2A36A,1);break;
    case 6:for(int i=0;i<5;i++)cvLine(75+i*24,178,87+i*22,216,6,0xB69077,1);break;
    }
    if(state==2){cvEllipse(128,177,8,10,0xBCAC79,1);cvPoly((float[]){117,177,139,177,139,195,117,195},4,0x8F7651,1);}
    if(state==1)cvEllipse(129,152,42,12,0x060C13,1);
}
/* Surface/side relief on the existing breaker, shared by both power states.
 * Leave the switch wells, LED, medical/frost stripe, and bolt row untouched. */
static void BreakerRelief(int theme) {
    static const unsigned rim[7]={0xAB9374,0x839D9C,0x9C6D50,0xAABEA6,0x78AABD,0xAA8F58,0xA7876E};
    static const unsigned side[7]={0x4F4438,0x374C56,0x50332E,0x4B645C,0x264A5B,0x584631,0x5C433A};
    unsigned g=rim[theme],s=side[theme];
    /* Left-lit flange + shadow return deliberately occupy only the old face. */
    cvPolyGrad((float[]){69,63,77,65,77,207,69,219},4,g,s,.86f);
    cvPoly((float[]){179,66,187,60,196,218,179,209},4,s,.92f);
    cvLine(178,69,178,203,1.5f,g,.63f);
    cvPolyGrad((float[]){74,212,177,212,193,223,70,223},4,s,0x1C2426,.9f);
    cvLine(77,213,175,213,1.5f,g,.77f);
    HideFastener(75,218,g);HideFastener(180,218,g);

    switch(theme) {
    case 0: /* Mortared inset and oak shoe. */
        for(int y=81;y<213;y+=20){cvLine(69,y,77,y,1.3f,0x201E20,.9f);cvLine(181,y+4,188,y+4,1.3f,0x201E20,.9f);}
        cvLine(84,204,171,204,2.2f,0xA58463,.75f);
        break;
    case 1: /* Lapped valve panels: pressed ventilation in the plinth. */
        for(int x=93;x<=151;x+=14){
            cvLine(x,198,x+9,198,2.4f,0x151E25,.9f);
            cvLine(x,200,x+9,200,1.1f,0x637C82,.76f);
        }
        cvLine(84,116,171,116,1.9f,g,.58f);
        break;
    case 2: /* Carved walnut corners, no lettering or sacrificial icon. */
        for(int y=138;y<204;y+=20){cvLine(70,y,76,y+5,1.5f,g,.73f);cvLine(181,y+5,191,y,1.5f,g,.73f);}
        cvLine(84,116,172,116,2.2f,g,.60f);
        break;
    case 3: /* Rounded join reads as enamel; grease seal above controls. */
        cvLine(83,121,171,121,2.3f,0x426155,.9f);
        cvLine(83,123,171,123,1.1f,0x95AD94,.78f);
        cvLine(177,177,177,199,2.4f,0x334D43,.81f);
        break;
    case 4: /* Layered frost along the foot, not an emissive state cue. */
        cvPoly((float[]){83,204,88,198,98,203,110,198,121,203,136,199,147,205,164,203,172,207,83,207},
               10,0x477184,.67f);
        cvLine(93,206,158,206,1.3f,0x79A5AF,.7f);
        break;
    case 5: /* Thermal fins along the left riser and heavy cast bottom cap. */
        for(int y=159;y<=197;y+=8){
            cvLine(50,y,57,y,2.5f,0x3D392C,.95f);
            cvLine(50,y+2,57,y+2,1.25f,g,.85f);
        }
        cvLine(88,203,169,203,1.7f,0x968463,.62f);
        break;
    default: /* Ribs converge on the housing instead of floating over it. */
        for(int i=0;i<5;i++){
            float y=79+i*27;
            cvLine(71,y-2,96,y+7-i*2,1.55f,g,.91f);
            cvLine(72,y+3,95,y+13-i*2,2.3f,0x4C3030,.9f);
        }
        break;
    }
}

static void BreakerCabinet(int theme,int on) {
    unsigned c=body[theme],a=lamp[theme];
    if(theme==6)cvEllipse(129,138,74,98,0x624138,1);
    cvPolyGrad((float[]){66,227,66,48,189,48,201,227},4,c,0x283236,1);
    cvPoly((float[]){79,65,177,65,177,207,79,207},4,0x101E27,1);
    if(theme==0 || theme==2) {
        for(int x=87;x<175;x+=22)cvLine(x,68,x,201,4,theme==2?0x8A5844:0x6F6553,.8f);
    } else if(theme==3 || theme==4) {
        cvPoly((float[]){89,77,169,77,169,118,89,118},4,theme==3?0x334E45:0x274E66,1);
        cvLine(97,100,157,100,3,a,.8f);
    } else if(theme==5) {
        cvLine(53,214,53,96,10,0x8D7A4E,1);cvLine(209,212,209,72,10,0x8D7A4E,1);
    } else if(theme==6) {
        for(int i=0;i<5;i++)cvLine(70,79+i*27,97,90+i*25,7,0xB39F7E,1);
    }
    BreakerRelief(theme);
    for(int i=0;i<3;i++) {
        cvPoly((float[]){102+i*21,129,115+i*21,129,115+i*21,186,102+i*21,186},4,0x718E89,1);
        cvLine(108+i*21,on?145:174,115+i*21,on?134:183,5,on?a:0x8B6860,1);
    }
    cvEllipse(128,90,8,5,on?0x90D8A8:0xA04A37,1);Rivets(76,55,6);
}
void BakeThemeProp(int id,int material,int kind,int state) {
    /* Nearby cases fill a substantial part of a 2K viewport. Bake their
     * physical panels at 256, without enlarging 2D UI, effects or draw area. */
    SpriteBakeCanvasState *canvas=SpriteBakeCanvas();
    int previousScale=canvas->scale;
    if(kind==1) canvas->scale=2;
    cvClear();
    if(kind==0)HideShell(material);
    else if(kind==1)SupplyCase(material,state);
    else BreakerCabinet(material,state);
    cvFinish(SpriteBakeTarget(id));
    canvas->scale=previousScale;
}
