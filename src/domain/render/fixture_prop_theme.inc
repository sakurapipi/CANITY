/* Render-only interior fittings for real recessed objects.
 * Material IDs follow SceneMaterialAt: fortress, warehouse, madness, ward,
 * power, mine, flesh. The niche walls/entry frame are owned by FixtureThemeNiche.
 * Every detail stays inside the existing one-cell mouth. */
typedef struct {
    unsigned base,trim,rail,face,dark;
    float widthScale,depthScale,heightScale;
} FixturePropMaterial;

static inline FixturePropMaterial FixturePropMaterialFor(int theme){
    static const FixturePropMaterial m[7]={
        {0x67625a,0x958575,0x4d4640,0x7d6d57,0x2e2a29,1.03f,1.04f,.94f}, /* fortress */
        {0x444d4b,0x858778,0x51595a,0x9b9277,0x293031,1.03f,.97f,1.00f}, /* warehouse */
        {0x584039,0x977a59,0x493934,0x776454,0x302722,1.00f,.92f,1.00f}, /* madness */
        {0x718782,0xb1c2b7,0x62706e,0xc1cbc0,0x36464a,1.00f,.90f,.95f}, /* ward */
        {0x43575a,0x839da0,0x515c58,0xb1a978,0x29383e,.94f,.94f,1.08f}, /* power */
        {0x5c5145,0x967c55,0x544b41,0x828078,0x302a26,1.02f,.96f,1.03f}, /* mine */
        {0x603c3e,0x8c594f,0x523537,0xa47763,0x392b2f,.92f,1.00f,1.08f}  /* flesh */
    };
    return m[(unsigned)theme<7?theme:5];
}

static inline int FixtureHideMaterial(int arch){
    switch(arch){
    case HIDE_ARCH_MINE_CABINET:return 5;
    case HIDE_ARCH_STORAGE_LOCKER:return 1;
    case HIDE_ARCH_POWER_BAY:return 4;
    case HIDE_ARCH_MED_ISO:case HIDE_ARCH_MED_BED:return 3;
    case HIDE_ARCH_STONE_ALCOVE:return 0;
    case HIDE_ARCH_MURAL_NICHE:return 2;
    case HIDE_ARCH_FLESH_CAVITY:return 6;
    default:return 5;
    }
}

/* Real shelf supports visibly carry the box to the back of its pocket,
 * rather than adding generic legs in front of the corridor. Materials are
 * represented by masonry corbels, steel rails, oak brackets, enameled trays,
 * insulated brackets, timber/iron struts, and tissue-like supporting ribs. */
static inline void FixtureThemeCaseSupport(FixtureEmitBox emit,void* ctx,FixtureBasis b,
        int theme,float w,float d,float z,int close){
    FixturePropMaterial m=FixturePropMaterialFor(theme);
    float deck=fminf(.78f,w+.14f);
    switch(theme){
    case 0: /* masonry corbel */
        FX(b,0,-.04f,z-.045f,deck,d+.13f,.085f,m.base);
        for(int s=-1;s<=1;s+=2){
            FX(b,s*w*.35f,-.25f,z-.14f,.12f,.27f,.13f,m.rail);
            if(close)FX(b,s*w*.35f,-.30f,z-.23f,.082f,.17f,.085f,m.trim);
        }break;
    case 1: /* bent sheet shelf, perforated vertical rails */
        FX(b,0,-.03f,z-.025f,deck,d+.13f,.048f,m.rail);
        FX(b,0,d*.50f+.025f,z-.046f,deck,.04f,.065f,m.trim);
        for(int s=-1;s<=1;s+=2){
            FX(b,s*w*.40f,-.22f,z-.105f,.05f,.32f,.12f,m.base);
            FX(b,s*w*.40f,-.40f,z*.5f,.055f,.043f,z,m.rail);
            if(close)for(int t=0;t<2;t++)FX(b,s*w*.40f,-.377f,z*.45f+t*.14f,.022f,.012f,.030f,m.dark);
        }break;
    case 2: /* dark wood cabinet shelf with turned brass lip */
        FX(b,0,-.04f,z-.036f,deck,d+.12f,.07f,m.base);
        FX(b,0,d*.5f+.022f,z-.045f,deck,.028f,.029f,m.trim);
        for(int s=-1;s<=1;s+=2)FX(b,s*w*.36f,-.20f,z-.14f,.09f,.25f,.14f,m.rail);
        break;
    case 3: /* sterilizable enameled tray, brackets underneath */
        FX(b,0,-.02f,z-.024f,deck,d+.10f,.045f,m.face);
        for(int s=-1;s<=1;s+=2){
            FX(b,s*(deck*.5f-.025f),-.02f,z+.009f,.031f,d+.10f,.044f,m.trim);
            FX(b,s*w*.36f,-.25f,z-.10f,.05f,.25f,.11f,m.rail);
        }break;
    case 4: /* insulating pads + cable tray */
        FX(b,0,-.035f,z-.037f,deck,d+.12f,.070f,m.rail);
        for(int s=-1;s<=1;s+=2){
            FX(b,s*w*.36f,-.21f,z-.125f,.063f,.29f,.088f,m.base);
            FX(b,s*w*.36f,-.23f,z-.073f,.09f,.10f,.065f,m.face);
            if(close)FX(b,s*w*.36f,-.35f,z*.43f,.032f,.040f,z*.75f,m.dark);
        }break;
    case 5: /* bolted split planks atop iron angle */
        for(int t=0;t<2;t++)FX(b,0,-.11f+t*.20f,z-.036f,deck,.20f,.064f,t?m.base:m.trim);
        for(int s=-1;s<=1;s+=2){
            FX(b,s*w*.39f,-.20f,z-.13f,.055f,.34f,.13f,m.rail);
            FX(b,s*w*.39f,-.39f,z*.49f,.075f,.044f,z,m.rail);
        }break;
    default: /* anchored organic layered ligaments */
        FX(b,0,-.035f,z-.048f,deck*.91f,d+.10f,.08f,m.base);
        for(int s=-1;s<=1;s+=2){
            FX(b,s*w*.32f,-.24f,z-.12f,.105f,.23f,.13f,m.rail);
            FX(b,s*w*.23f,-.32f,z-.18f,.092f,.15f,.11f,m.trim);
        }break;
    }
}

/* Theme-dependent external construction without obscuring the open volume or
 * reusing the lock lamp as ornament. Large forms survive the distant view;
 * only fasteners/labels and fine texture relief are close-range. */
static inline void FixtureThemeCaseFace(FixtureEmitBox emit,void* ctx,FixtureBasis b,
        int theme,float z,float w,float d,float h,int open,int close){
    FixturePropMaterial m=FixturePropMaterialFor(theme);
    float f=d*.50f+.015f,mid=z+h*.48f;
    switch(theme){
    case 0:
        /* Raised stone lid lip plus iron straps; irregular masonry seam. */
        for(int s=-1;s<=1;s+=2)FX(b,s*w*.36f,f,mid,.045f,.025f,h*.82f,m.rail);
        if(!open){FX(b,0,f,z+h*.82f,w*.86f,.038f,.053f,m.trim);
            if(close)FX(b,-w*.24f,f+.022f,z+h*.29f,w*.24f,.012f,.018f,m.dark);}
        break;
    case 1:
        /* Pressed steel corner reinforcement; stamped identification plate. */
        for(int s=-1;s<=1;s+=2)FX(b,s*w*.43f,f,mid,.050f,.027f,h*.88f,m.trim);
        if(!open){for(int j=0;j<(close?3:2);j++)FX(b,0,f,z+h*(.20f+.22f*j),w*.66f,.018f,.024f,m.rail);
            if(close)FX(b,-w*.24f,f+.018f,z+h*.73f,w*.24f,.014f,.040f,m.face);}
        break;
    case 2:
        /* Cabinet moulding and worn brass corners, chipped asymmetrically. */
        for(int s=-1;s<=1;s+=2)FX(b,s*w*.44f,f,mid,.037f,.031f,h*.89f,m.trim);
        if(!open){FX(b,0,f,z+h*.22f,w*.76f,.022f,.032f,m.trim);
            FX(b,-w*.10f,f+.016f,z+h*.60f,w*.30f,.016f,.068f,m.dark);}
        if(close)FX(b,w*.42f,f+.019f,z+h*.20f,.025f,.017f,.045f,m.face);
        break;
    case 3:
        /* Seamless tray/cabinet and dark rubber gasket at front edge. */
        for(int s=-1;s<=1;s+=2)FX(b,s*w*.43f,f,mid,.028f,.024f,h*.80f,m.dark);
        if(!open){FX(b,0,f,z+h*.18f,w*.80f,.020f,.035f,m.trim);
            FX(b,-w*.18f,f+.012f,z+h*.72f,w*.32f,.014f,.040f,m.face);}
        break;
    case 4:
        /* Insulator caps, bus bars and an inset serial plate. */
        for(int s=-1;s<=1;s+=2){
            FX(b,s*w*.42f,f,mid,.04f,.025f,h*.72f,m.rail);
            FX(b,s*w*.42f,f+.010f,z+h*.77f,.061f,.028f,.040f,m.face);
        }
        if(!open&&close)for(int j=0;j<3;j++)FX(b,0,f,z+h*(.20f+.13f*j),w*.42f,.014f,.015f,m.dark);
        break;
    case 5:
        /* Tough mine case: iron straps, hinge studs and weathered ribs. */
        for(int s=-1;s<=1;s+=2){
            FX(b,s*w*.39f,f,mid,.048f,.033f,h*.89f,m.rail);
            if(close)for(int t=0;t<2;t++)FX(b,s*w*.39f,f+.026f,z+h*(.24f+.52f*t),.024f,.014f,.023f,m.trim);
        }
        if(!open)FX(b,0,f,z+h*.21f,w*.64f,.025f,.036f,m.face);
        break;
    default:
        /* Petal-shaped organic seams: stepped cells, not an ordinary locker
           with a red paint job. Leave the central opening clear when split. */
        for(int s=-1;s<=1;s+=2)for(int j=0;j<(close?4:2);j++){
            float q=close?j/3.f:j,bulge=.065f*sinf(q*3.14159265f);
            FX(b,s*(w*.40f-bulge*.35f),f+bulge*.18f,z+h*(.18f+.64f*q),.056f+bulge,.034f,.075f,m.trim);
        }
        if(!open)FX(b,0,f+.012f,z+h*.45f,w*.37f,.031f,h*.22f,m.dark);
        break;
    }
}

/* Eight concealment families already map to seven real themes. Preserve the
   hide point's centre and show the actual opening on the approach side. */
static inline void FixtureThemeHideDoors(FixtureEmitBox emit,void* ctx,FixtureBasis b,
        int arch,float w,float d,float h,int broken,int close){
    float f=d*.42f;
    FixturePropMaterial m=FixturePropMaterialFor(FixtureHideMaterial(arch));
    if(arch==HIDE_ARCH_STONE_ALCOVE){
        for(int s=-1;s<=1;s+=2)for(int j=0;j<(close?4:2);j++){
            int n=close?4:2;float z=.06f+(h-.14f)*(j+.5f)/n;
            FX(b,s*w*.40f,f,z,.11f,.09f,(h-.20f)/n,j&1?m.base:m.trim);
        }
        for(int j=-1;j<=1;j+=2)FX(b,j*w*.28f,f,h*.84f,.14f,.10f,.16f,m.trim);
        FX(b,0,f,h*.94f,.27f,.11f,.10f,m.base);
        if(!broken){FX(b,0,f-.04f,h*.48f,w*.49f,.045f,h*.70f,m.dark);
            FX(b,0,f+.01f,h*.48f,.13f,.023f,.032f,m.rail);}
        else FX(b,-w*.21f,f-.035f,h*.37f,.14f,.035f,h*.47f,m.rail);
        return;
    }
    if(arch==HIDE_ARCH_FLESH_CAVITY){
        /* Thick curved folds built as a restrained stepped profile, leaving
           a deep slit along a stable upright axis. A torn right fold exposes
           the dark hollow rather than spewing more geometry. */
        for(int s=-1;s<=1;s+=2)for(int j=0;j<(close?6:3);j++){
            int n=close?6:3;float q=(j+.5f)/n,t=.11f*sinf(q*3.14159265f);
            float width=(broken&&s==1?.115f:.20f)+t;
            FX(b,s*(w*.43f-width*.43f),f-.028f+.035f*sinf(q*6.2831853f),
               h*q,width,.093f,h/n+.018f,j&1?m.base:m.trim);
            if(close&&!(j&1))FX(b,s*w*.37f,f+.041f,h*q,.052f,.023f,.045f,m.face);
        }
        FX(b,0,f-.04f,h*.95f,w*.44f,.092f,.09f,m.rail);
        return;
    }
    for(int side=-1;side<=1;side+=2){
        float width=w*(broken&&side==1?.17f:.42f);
        float off=side*w*(broken&&side==1?.405f:.245f);
        FX(b,off,f,h*.52f,width,.05f,h*.87f,m.base);
        switch(arch){
        case HIDE_ARCH_MINE_CABINET:
            FX(b,off,f+.030f,h*.31f,width*.78f,.021f,.042f,m.rail);
            FX(b,off,f+.030f,h*.80f,width*.82f,.025f,.045f,m.trim);
            if(close)for(int j=0;j<3;j++)
                FX(b,off,f+.032f,h*(.61f+.041f*j),width*.65f,.013f,.016f,m.dark);
            FX(b,off-side*width*.25f,f+.048f,h*.46f,.038f,.044f,.12f,m.rail);
            break;
        case HIDE_ARCH_STORAGE_LOCKER:
            /* Individual tall double locker doors, badge plate and vents. */
            for(int j=0;j<(close?3:1);j++)
                FX(b,off,f+.031f,h*(.70f+.044f*j),width*.71f,.014f,.020f,m.dark);
            FX(b,off,f+.032f,h*.61f,width*.44f,.015f,.041f,m.face);
            FX(b,off-side*width*.28f,f+.037f,h*.46f,.034f,.024f,.12f,m.dark);
            break;
        case HIDE_ARCH_POWER_BAY:
            /* Narrow insulated vertical channels and inset dark instrument. */
            FX(b,off+side*width*.28f,f+.04f,h*.47f,.038f,.037f,h*.56f,m.rail);
            FX(b,off,f+.036f,h*.70f,width*.58f,.022f,.15f,m.dark);
            if(close)FX(b,off,f+.049f,h*.72f,width*.37f,.013f,.039f,m.face);
            FX(b,off-side*width*.22f,f+.056f,h*.43f,.034f,.048f,.12f,m.trim);
            break;
        case HIDE_ARCH_MED_ISO:
            /* Frosted, framed observation windows. The dark transom is
               genuinely recessed; no faux lamp inside the material. */
            FX(b,off,f+.029f,h*.66f,width*.79f,.012f,.28f,m.dark);
            FX(b,off,f+.038f,h*.66f,width*.65f,.019f,.22f,0x819894);
            FX(b,off,f+.049f,h*.66f,width*.69f,.012f,.026f,m.trim);
            FX(b,off-side*width*.18f,f+.049f,h*.42f,.036f,.05f,.12f,m.rail);
            break;
        case HIDE_ARCH_MURAL_NICHE:
            /* Ornate split painting façade. Irregular framed pigment panels
               and discoloured moulding, not a generic upright locker. */
            FX(b,off,f+.029f,h*.54f,width*.91f,.024f,h*.68f,m.trim);
            FX(b,off,f+.045f,h*.54f,width*.70f,.015f,h*.58f,m.dark);
            FX(b,off+side*.014f,f+.056f,h*.63f,width*.47f,.012f,h*.27f,m.face);
            if(close)FX(b,off-side*.017f,f+.064f,h*.34f,width*.40f,.010f,h*.16f,m.base);
            break;
        default:break;
        }
    }
    if(arch==HIDE_ARCH_MED_ISO&&!broken){
        FX(b,0,f+.057f,h*.33f,.16f,.014f,.035f,0x8f4844);
        FX(b,0,f+.058f,h*.33f,.035f,.014f,.16f,0x8f4844);
    }
}
