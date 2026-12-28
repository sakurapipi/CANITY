/* The seven existing material families, resolved at the generated alcove
 * cell rather than the global floor. Geometry is exclusively inside that
 * one-ended cell: side +/- .49, forward [-.49,.49], top <= 1.38. Each mount
 * preserves the same depth/opening and interaction; the family never adds
 * a route or changes a collision shape. Both renderers use these boxes. */
typedef struct { unsigned back,base,frame,wear,highlight; } FixtureNichePatina;
static inline FixtureNichePatina FixtureNichePatinaFor(int material){
    static const FixtureNichePatina paints[7]={
        {0x484137,0x716456,0x8a7d69,0x534a42,0xb19b78}, /* ashlar fortress */
        {0x313b42,0x4a5960,0x64767e,0x3b4850,0x84939b}, /* pressed warehouse steel */
        {0x392b29,0x624936,0x78553d,0x4a332e,0xa07b51}, /* ruined gallery */
        {0x434d48,0x78817a,0xaab1a2,0x566961,0xbcc8b7}, /* hospital enamel */
        {0x29424b,0x4b6670,0x819da1,0x4c727e,0xb0c5c4}, /* iced power insulation */
        {0x423833,0x644f3e,0x7b6250,0x59483c,0x9b7958}, /* rust works */
        {0x443034,0x65393c,0x87534b,0x59393a,0xa2685d}, /* organic scar */
    };
    return paints[(unsigned)material<7?material:5];
}
static inline void FixtureThemeNiche(FixtureEmitBox emit,void *ctx,FixtureBasis cell,int theme,int full){
    if((unsigned)theme>=7)theme=5;
    const FixtureNichePatina p=FixtureNichePatinaFor(theme);
    /* Structural back and shelf stay the same for every material. No gaps
       through the three retained solid neighbours, even at oblique views. */
    FX(cell,0,-.464f,.65f,.89f,.037f,1.30f,p.back);
    FX(cell,0,.016f,.035f,.89f,.88f,.045f,p.base);
    for(int side=-1;side<=1;side+=2)FX(cell,side*.403f,.286f,.62f,.035f,.28f,1.20f,p.wear);
    if(full)FX(cell,0,.22f,1.17f,.84f,.40f,.045f,p.back);
    switch(theme){
    case 0: /* Fortress: broken-joint ashlar piers and a stepped stone arch. */
        for(int side=-1;side<=1;side+=2){
            for(int j=0;j<3;j++){float z=.20f+j*.345f;FX(cell,side*(.416f+(j&1?.01f:0)),.426f,z,(j&1)?.125f:.143f,.115f,.32f,j&1?p.frame:p.base);}
            FX(cell,side*.395f,.402f,1.21f,.15f,.18f,.135f,p.frame);
            FX(cell,side*.265f,.411f,1.29f,.18f,.13f,.115f,p.frame);
            FX(cell,side*.433f,.474f,.074f,.108f,.030f,.055f,p.wear);
        }
        FX(cell,0,.422f,1.345f,.35f,.119f,.078f,p.highlight);
        FX(cell,0,.425f,.10f,.73f,.08f,.045f,p.base);
        break;
    case 1: /* Warehouse: pressed steel jambs, boxed gussets and stamp ridges. */
        for(int side=-1;side<=1;side+=2){
            FX(cell,side*.444f,.408f,.65f,.085f,.15f,1.29f,p.frame);
            FX(cell,side*.405f,.444f,.20f,.09f,.068f,.29f,p.wear);
            FX(cell,side*.366f,.44f,.30f,.11f,.07f,.076f,p.frame);
            FX(cell,side*.410f,.442f,1.105f,.12f,.071f,.24f,p.wear);
            FX(cell,side*.349f,.441f,1.209f,.16f,.07f,.065f,p.frame);
            for(int j=0;j<2;j++)FX(cell,side*.443f,.486f,.37f+j*.55f,.025f,.008f,.028f,p.highlight);
        }
        FX(cell,0,.425f,1.285f,.86f,.12f,.118f,p.frame);
        FX(cell,0,.485f,1.285f,.48f,.008f,.029f,p.highlight);
        break;
    case 2: /* Madness gallery: splintered timber frame, deep moulding and
             an off-centre picture-rail fragment instead of metal hardware. */
        for(int side=-1;side<=1;side+=2){
            FX(cell,side*.437f,.418f,.63f,.105f,.13f,1.23f,p.frame);
            FX(cell,side*.383f,.441f,.82f,.035f,.09f,.83f,p.highlight);
            FX(cell,side*.432f,.469f,.24f,.07f,.04f,.045f,p.wear);
            FX(cell,side*.425f,.477f,side>0?.57f:.97f,.071f,.018f,.17f,p.base);
            FX(cell,side*.397f,.402f,1.22f,.17f,.17f,.13f,p.base);
        }
        FX(cell,0,.416f,1.30f,.90f,.14f,.078f,p.frame);
        FX(cell,-.12f,.482f,1.333f,.58f,.012f,.051f,p.highlight);
        FX(cell,-.28f,.339f,1.12f,.20f,.12f,.052f,p.wear);
        FX(cell,.31f,.465f,.89f,.068f,.025f,.12f,p.highlight);
        break;
    case 3: /* Hospital: capped ceramic reveal, chipped enamel courses,
             protective mid-height rails and a polished service sill. */
        for(int side=-1;side<=1;side+=2){
            for(int j=0;j<4;j++)FX(cell,side*(j==1&&side>0?.432f:.438f),.426f,.17f+j*.287f,.098f,.111f,.269f,(j==1&&side>0)?p.base:p.frame);
            FX(cell,side*.420f,.478f,.50f,.13f,.025f,.055f,p.wear);
            FX(cell,side*.398f,.385f,.95f,.105f,.17f,.035f,p.highlight);
        }
        FX(cell,0,.423f,1.286f,.91f,.12f,.11f,p.frame);
        FX(cell,-.12f,.486f,1.285f,.30f,.008f,.040f,p.highlight);
        FX(cell,0,.450f,.096f,.82f,.07f,.045f,p.wear);
        break;
    case 4: /* Power/ice: layered ceramic insulator fins, slim cable return
             and heat-dissipating header set within the cold steel throat. */
        for(int side=-1;side<=1;side+=2){
            FX(cell,side*.442f,.397f,.63f,.09f,.17f,1.24f,p.base);
            for(int j=0;j<4;j++)FX(cell,side*.414f,.430f,.22f+j*.25f,.15f,.105f,.056f,j&1?p.frame:p.highlight);
            FX(cell,side*.445f,.468f,1.12f,.058f,.035f,.14f,p.wear);
        }
        FX(cell,0,.388f,1.291f,.88f,.199f,.102f,p.base);
        FX(cell,0,.481f,1.274f,.67f,.018f,.036f,p.frame);
        FX(cell,-.23f,.453f,1.18f,.12f,.07f,.056f,p.highlight);
        break;
    case 5: /* Mine: deep industrial U channels, uneven oxidation plates,
             heavy rivets and a suspended conduit fixed to both jambs. */
        for(int side=-1;side<=1;side+=2){
            FX(cell,side*.446f,.404f,.65f,.080f,.17f,1.27f,p.base);
            FX(cell,side*.385f,.426f,.67f,.057f,.10f,1.11f,p.frame);
            for(int j=0;j<3;j++)FX(cell,side*.428f,.488f,.20f+j*.44f,.029f,.008f,.029f,j==1?p.wear:p.highlight);
            FX(cell,side*.427f,.460f,side>0?.83f:.31f,.096f,.052f,.14f,p.wear);
        }
        FX(cell,0,.402f,1.285f,.88f,.18f,.12f,p.frame);
        FX(cell,0,.45f,1.18f,.63f,.075f,.055f,p.wear);
        FX(cell,-.28f,.424f,1.17f,.065f,.127f,.12f,p.highlight);
        FX(cell,.28f,.424f,1.17f,.065f,.127f,.12f,p.highlight);
        break;
    default: /* Flesh: ragged overlapping carapace ribs, uneven muscular
              returns and a scarred root arch. Always leave the mouth open. */
        for(int side=-1;side<=1;side+=2){
            for(int j=0;j<4;j++){float z=.23f+j*.26f;float off=.414f+(j&1?.018f:-.018f);float f=.395f+.027f*((j+2*(side>0))%3);
                FX(cell,side*off,f,z,j==2?.143f:.111f,.115f,j&1?.228f:.258f,j&1?p.frame:p.base);}
            FX(cell,side*.392f,.426f,1.18f,.18f,.109f,.15f,p.frame);
            FX(cell,side*.252f,.432f,1.27f,.20f,.104f,.09f,p.highlight);
            FX(cell,side*.417f,.478f,.31f+(side>0?.39f:0),.074f,.019f,.075f,p.wear);
        }
        FX(cell,.01f,.416f,1.333f,.33f,.13f,.10f,p.frame);
        FX(cell,-.25f,.423f,.10f,.24f,.085f,.060f,p.wear);
        break;
    }
}
/* Family-specific support around a working device. A thin backplate is
 * followed by two small visible braces; neither projects past its button
 * or face. Not emissive: ambient/flashlight/eclipses remain real game light. */
static inline void FixtureThemeBackplate(FixtureEmitBox emit,void *ctx,FixtureBasis b,int theme,float w,float h,float z){
    if((unsigned)theme>=7)theme=5;
    const FixtureNichePatina p=FixtureNichePatinaFor(theme);
    FX(b,0,-.085f,z,w,.04f,h,p.back);
    for(int s=-1;s<=1;s+=2){
        if(theme==0){FX(b,s*(w*.5f-.025f),-.059f,z,.050f,.038f,h*.84f,p.base);FX(b,s*w*.35f,-.052f,z-h*.39f,.102f,.045f,.066f,p.highlight);}
        else if(theme==1||theme==5){FX(b,s*(w*.5f-.032f),-.055f,z,.061f,.045f,h*.92f,p.frame);FX(b,s*(w*.5f-.035f),-.024f,z+h*.33f,.028f,.014f,.028f,p.highlight);}
        else if(theme==2){FX(b,s*(w*.5f-.035f),-.052f,z,.067f,.048f,h*.9f,p.frame);FX(b,s*w*.40f,-.015f,z-h*.31f,.064f,.022f,.055f,p.highlight);}
        else if(theme==3){FX(b,s*(w*.5f-.029f),-.050f,z,.052f,.039f,h*.89f,p.frame);FX(b,s*w*.4f,-.024f,z-h*.32f,.052f,.016f,.032f,p.wear);}
        else if(theme==4){for(int j=0;j<3;j++)FX(b,s*(w*.5f-.039f),-.050f,z+(j-1)*h*.28f,.069f,.04f,.042f,j&1?p.highlight:p.frame);}
        else {FX(b,s*(w*.5f-.039f),-.055f,z+s*.05f,.065f,.041f,h*.85f,p.frame);FX(b,s*w*.36f,-.024f,z-h*.28f,.084f,.022f,.065f,p.wear);}
    }
}
