/* Actual input fixtures, not fourteen copies of a terminal.  The ready flag
   comes from SetControl(), including cancellation and mutually exclusive choices. */
static void themeControl3(RoomProp *p,int k){
    int theme=(k-ROOMPROP_CONTROL_FIRST)/2,side=(k-ROOMPROP_CONTROL_FIRST)%2;
    RoomRig3 r={p->x,p->y,fmaxf(.42f,p->height*1.23f)};
    int used=roomTheme.spent,ready=!used&&p->searched,s=side?1:-1;
    unsigned iron=0x58615e,edge=0x9c9d8b,brass=0x9f8057;
    float lift=ready?.055f:0;
    switch(theme){
    case HATCH_BOILER:
        /* Tuning horn versus the return line's handwheel. */
        rb3(r,0,0,.049f,.32f,.263f,.09f,0x544a3f);
        rod3(r,0,0,.09f,0,0,.78f,.063f,.044f,0x77624b,VOL_SOLID);
        if(!side){
            bell3(r,v3(0,0,.74f),v3(.095f,-.08f,.91f+lift),.035f,.10f,brass);
            for(int j=0;j<3;j++)rb3(r,0,0,.31f+j*.09f,.14f,.112f,.040f,edge);
        }else{
            pipe3(r,0,0,.63f,0,-.074f,.66f,.034f,iron);
            wheel3(r,0,-.097f,.66f,.108f,lift*11.f,brass,4);
            bell3(r,v3(0,0,.75f),v3(-.072f,.06f,.875f),.035f,.057f,iron);
        }break;
    case HATCH_STORAGE:
        /* Weighted ledger punch; cancellation uses the return bin, not a second keypad. */
        rb3(r,0,0,.35f,.302f,.24f,.59f,0x4e6067);
        if(!side){
            rb3(r,0,-.026f,.681f,.315f,.25f,.077f,edge);
            rb3(r,.025f,-.036f,.742f,.147f,.116f,.027f,0xaf9c7c);
            pipe3(r,-.086f,0,.69f,-.086f,0,.89f,.028f,iron);
            pipe3(r,-.086f,0,.89f,.084f,-.06f,.86f-lift,.024f,brass);
            rod3(r,.034f,-.046f,.788f-lift,.034f,-.046f,.871f-lift,.035f,.024f,iron,VOL_SOLID);
        }else{
            rb3(r,0,0,.658f,.276f,.222f,.06f,edge);
            rb3(r,0,0,.694f,.189f,.118f,.017f,0x262d2d);
            rb3(r,0,.097f,.78f,.27f,.031f,.207f,iron);
            rb3(r,0,.075f,.78f,.096f,.013f,.023f,0xaa7668);
        }break;
    case HATCH_POWER:
        /* Twin charge isolators have real porcelain skirts and a two-position contact knife. */
        rb3(r,0,0,.09f,.328f,.188f,.174f,iron);
        for(int n=0;n<2;n++){
            float x=(n-.5f)*.18f,h=n==side?.77f:.54f;
            rod3(r,x,0,.176f,x,0,h,.028f,.027f,brass,VOL_SOLID);
            for(int j=0;j<3;j++)rod3(r,x,0,.221f+j*.091f,x,0,.257f+j*.091f,.062f,.036f,0xadb9aa,VOL_SOLID);
        }
        pipe3(r,s*.09f,0,.779f,-s*.085f,0,ready?.555f:.88f,.016f,brass);
        break;
    case HATCH_WARD:{
        unsigned fluid=side?0x83a688:0x648fa2;
        rb3(r,0,0,.055f,.269f,.214f,.097f,0x6d817b);
        rod3(r,0,0,.102f,0,0,.781f,.082f,.082f,0x344849,VOL_SOLID);
        rod3(r,0,0,.13f,0,0,ready?.668f:.422f,.086f,.086f,fluid,VOL_WET);
        rod3(r,0,0,.75f,0,0,.814f,.101f,.092f,edge,VOL_SOLID);
        pipe3(r,0,0,.82f,s*.109f,0,.85f,.025f,iron);
        pipe3(r,s*.109f,0,.85f,s*.142f,-.056f,.57f,.013f,iron);
        for(int i=0;i<3;i++)rb3(r,.062f,-.061f,.31f+i*.103f,.036f,.012f,.012f,edge);
        break;}
    case HATCH_BRICK:
        FixtureP5Relay(EmitVolumeFixture,NULL,p,side,clock3);
        /* Calibrate these short rail travellers; red or green is not needed to read their stops. */
        for(int i=-1;i<=1;i+=2){rb3(r,i*.103f,0,.108f,.047f,.39f,.087f,0x747065);
            rb3(r,i*.103f,0,.177f,.031f,.38f,.063f,edge);}
        rb3(r,0,s*(ready?.10f:-.05f),.253f,.263f,.132f,.091f,iron);
        for(int j=0;j<2;j++)pipe3(r,(j-.5f)*.104f,s*(ready?.10f:-.05f),.271f,(j-.5f)*.104f,s*(ready?.10f:-.05f),.69f+.11f*j,.014f,iron);
        rb3(r,.027f,s*(ready?.10f:-.05f),.669f,.126f,.044f,.044f,brass);
        break;
    case HATCH_HELL:
        if(!side){ /* consent seal; exposed red wax under a hinged stamping bar */
            rb3(r,0,0,.322f,.26f,.233f,.558f,0x524847);
            rb3(r,0,0,.632f,.33f,.261f,.059f,iron);
            ell3(r,.025f,-.042f,.684f,.063f,.054f,.027f,0x753d37,VOL_FLESH);
            pipe3(r,-.091f,.088f,.64f,-.091f,.088f,.91f,.022f,edge);
            pipe3(r,-.091f,.088f,.89f,.061f,-.055f,ready?.711f:.954f,.024f,brass);
        }else{ /* guarded mechanical release pedal */
            rb3(r,0,0,.073f,.302f,.294f,.118f,0x635149);
            for(int j=-1;j<=1;j+=2)pipe3(r,j*.097f,.09f,.13f,j*.097f,-.095f,.325f,.015f,iron);
            rb3(r,0,-.09f,.317f,.235f,.106f,.046f,0x967360);
            pipe3(r,.104f,.10f,.13f,.104f,.10f,.78f,.016f,edge);
            rb3(r,.101f,.10f,.78f,.11f,.04f,.064f,0x966d61);
        }break;
    case HATCH_FLESH:
        if(!side){
            rod3(r,0,0,.035f,0,0,.73f,.069f,.046f,0x79685b,VOL_SOLID);
            wheel3(r,0,-.032f,.763f,.116f,ready?.74f:0,brass,3);
            ell3(r,.072f,-.033f,.788f,.025f,.034f,.025f,0x835c48,VOL_SOLID);
        }else{
            for(int j=-1;j<=1;j+=2)pipe3(r,j*.094f,.069f,.048f,j*.077f,0,.565f,.027f,0x887764);
            bell3(r,v3(0,0,.49f),v3(0,0,.65f+lift),.060f,.151f,0x82745f);
            for(int j=0;j<3;j++)pipe3(r,(j-1)*.071f,.087f,.60f,(j-1)*.081f,.085f,.78f+lift,.012f,brass);
        }break;
    }
    if(ready){ /* One small physical latch flag on each occupied fixture. */
        rb3(r,0,-.080f,.415f,.057f,.010f,.026f,0xb6c6a3);
    }
}
