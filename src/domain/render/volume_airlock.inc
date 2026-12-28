/* Cabin coordinates are translated into the camera frame, not the maze
   grid. Both native backends consume this exact mesh. */
static void chamber3(void){
    const float ox=posX-air.x,oy=posY-air.y;
    const unsigned steel=0x555e5c,edge=0x282e30,brass=0xa7753f;
    const unsigned signal=air.phase>=AIR_READY?0x54e9b4:0xfa6e29;
    const float west=air.phase==AIR_ENTRY?1:air.phase==AIR_SEAL?1-fminf(1,air.time/.85f):0;
    const float east=air.phase==AIR_LEAVE?1:air.phase==AIR_OPEN?fminf(1,air.time/.9f):0;
#define AC(X,Y,Z) v3(ox+(X),oy+(Y),(Z))
#define PL(X,Y,Z,W,D,H,C) slab3(AC(X,Y,Z),W,D,H,C,VOL_SOLID)
#define LT(X,Y,Z,W,D,H,C) slab3(AC(X,Y,Z),W,D,H,C,VOL_LAMP)
    PL(3.5f,2.5f,1.52f,7,3.2f,.12f,edge);
    /* Continuous work deck: long wear strips rather than a high-contrast
       fine grille in every metre (aliased painfully during camera motion). */
    float len=air.phase>=AIR_OPEN?6.f:7.f;
    PL(len*.5f,2.5f,-.05f,len,3,.10f,0x434a47);
    for(int j=-1;j<=1;j+=2){
        PL(len*.5f,2.5f+j*.96f,-.007f,len,.12f,.028f,0x4c514c);
        PL(len*.5f,2.5f+j*1.26f,.006f,len,.035f,.018f,0x706a54);
    }
    for(int i=0;i<7;i++){
        if(i==6 && air.phase>=AIR_OPEN)continue;
        float x=i+.5f;
        if(i==2||i==4)PL(x,2.5f,.002f,.022f,1.72f,.012f,0x394340);
        for(int j=0;j<2;j++){
            float s=j?1:-1,y=2.5f+s*1.5f;
            PL(x,y+s*.06f,.73f,1,.12f,1.46f,0x434f50);
            PL(x-.46f,y-s*.04f,.73f,.068f,.08f,1.46f,edge);
            PL(x,y-s*.06f,.19f,1,.07f,.12f,0x212729);
            if((i&1)&&j){
                /* Service access cover with two inset latch pads. */
                PL(x,y-s*.51f,.009f,.64f,.23f,.014f,0x3a4240);
                for(int k=-1;k<=1;k+=2)PL(x+.23f*k,y-s*.51f,.018f,.055f,.045f,.012f,0x686d61);
            }
            bar3(AC(x-.5f,y-s*.19f,1.29f),AC(x+.5f,y-s*.19f,1.29f),.052f,.052f,j?brass:steel,VOL_SOLID,8);
            bar3(AC(x-.08f,y-s*.19f,1.29f),AC(x+.08f,y-s*.19f,1.29f),.066f,.066f,edge,VOL_SOLID,8);
        }
        PL(x,2.5f,1.415f,.105f,3,.09f,steel);
        if(i%2){
            PL(x,2.5f,1.36f,.32f,1.2f,.055f,edge);
            LT(x,2.5f,1.32f,.16f,1,.026f,0xffdb99);
        }
    }
    for(int side=0;side<2;side++){
        float x=side?6:1,s=side?-1:1,open=side?east:west;
        if(!side || air.phase<AIR_OPEN){
            PL(x-s*.98f,2.5f,.73f,.05f,3,1.46f,0x121719);
        }
        for(int j=0;j<2;j++){
            float d=j?1:-1;
            PL(x,2.5f+d*1.04f,.73f,.16f,.94f,1.46f,steel);
            PL(x+s*.10f,2.5f+d*.59f,.71f,.12f,.10f,1.42f,edge);
            for(int k=0;k<7;k++)PL(x+s*.17f,2.5f+d*.59f,.1f+k*.19f,.026f,.09f,.09f,brass);
            LT(x+s*.095f,2.5f+d*.79f,.94f,.04f,.048f,.39f,side?signal:0xf38c38);
        }
        PL(x,2.5f,1.345f,.3f,1.32f,.23f,edge);
        LT(x+s*.16f,2.5f,1.32f,.015f,.66f,.044f,side?signal:0xffae4c);
        for(int k=0;k<8;k++){
            float z=.08f+k*.155f+open*1.25f;
            if(z<1.32f)PL(x,2.5f,z,.1f,1.12f,.149f,k==4?brass:0x303938);
        }
        PL(x+s*.115f,3.54f,.74f,.11f,.28f,.44f,edge);
        bar3(AC(x+s*.18f,3.54f,.68f),AC(x+s*.31f,3.54f,open>.5f?.87f:.57f),.032f,.032f,brass,VOL_SOLID,8);
        glow3(AC(x+s*.31f,3.54f,open>.5f?.87f:.57f),.052f,side?signal:0xdf5224);
        if(open>.5f)LT(x-s*.68f,2.5f,1.34f,.2f,.76f,.035f,side?0x79f1cc:0xe68c50);
    }
    /* Give the player a stable route marker on the door itself. */
    int relays=air.phase<AIR_DRAFT?CircuitPlan(currentLevel+1):grid257.count;
    PL(5.81f,2.5f,1.38f,.034f,.84f,.125f,edge);
    int slots=relays?relays:2;
    for(int i=0;i<slots;i++)
        LT(5.785f,2.5f+(i-(slots-1)*.5f)*.145f,1.38f,.024f,.087f,.048f,relays?0xf2ac46:0x5dd2c1);
    for(int i=0;i<3;i++){
        float x=2.5f+i;
        PL(x,1.06f,.74f,.74f,.12f,.86f,edge);
        PL(x,1.13f,.78f,.58f,.035f,.58f,steel);
        PL(x,1.16f,.78f,.45f,.04f,.43f,0x12191a);
        for(int k=0;k<=i;k++)LT(x+(k-i*.5f)*.095f,1.19f,.78f,.041f,.024f,.2f,
           AirTarget()==i?0x68ffd5:AirOption(i,NULL,0,NULL,0)?0xe6ae58:0x3d4238);
        PL(x,1.16f,.45f,.71f,.19f,.08f,brass);
        if(!AirOption(i,NULL,0,NULL,0)){
            float shut=air.phase==AIR_OPEN?fminf(1,air.time*4):1;
            for(int s=0;s<5;s++)if(shut*5>s)
                PL(x,1.207f,.977f-.092f*s,.503f,.022f,.087f,steel);
        }
        float latch=AirTarget()==i?1:0;
        for(int j=-1;j<=1;j+=2)
            bar3(AC(x+j*.16f,1.17f,.52f),AC(x+j*.16f,1.23f,.55f+latch*.05f),.018f,.018f,steel,VOL_SOLID,6);
        bar3(AC(x-.18f,1.23f,.55f+latch*.05f),AC(x+.18f,1.23f,.55f+latch*.05f),.026f,.026f,brass,VOL_SOLID,8);
    }
    PL(3.5f,3.78f,.21f,3,.41f,.42f,edge);
    PL(3.5f,3.76f,.425f,3,.48f,.035f,steel);
    float reach=0,slide=0;
    for(int i=0;i<4;i++){
        float x=2.375f+i*.75f,d=CounterDrawer(i),y=3.66f-d*.13f;
        if(d>reach){reach=d;slide=(x-3.5f)*.26f*d;}
        PL(x,y,.446f,.62f,.32f,.04f,brass);
        PL(x,y,.47f,.59f,.29f,.02f,edge);
        LT(x,y-.166f,.443f,.42f,.012f,.015f,CounterRow()==i?0x7afee7:0xbb8650);
        int id=CounterItem(i);
        if(id==14 || id==15){
            PL(x,y,.56f,.175f,.11f,.16f,id==14?0x404746:0x823225);
            if(id==14){
                PL(x,y,.65f,.08f,.05f,.026f,brass);
                for(int k=0;k<3;k++)LT(x,y-.06f,.52f+.04f*k,.105f,.012f,.021f,0x7dd39c);
            }else{
                PL(x,y-.06f,.56f,.103f,.014f,.028f,0xeee8cb);
                PL(x,y-.06f,.56f,.028f,.014f,.103f,0xeee8cb);
            }
        }else if(id>=0)item3(id,AC(x,y,.585f),.097f,0,0);
    }
    bar3(AC(4.35f,3.85f,.45f),AC(4.35f,3.85f,.982f),.023f,.023f,brass,VOL_SOLID,8);
    bar3(AC(4.35f,3.85f,.982f),AC(4.17f,3.72f,1.065f),.02f,.02f,brass,VOL_SOLID,8);
    bar3(AC(4.17f,3.72f,1.065f),AC(4.17f,3.72f,.944f),.052f,.134f,0x735239,VOL_SOLID,12);
    glow3(AC(4.17f,3.72f,.93f),.06f,0xffc16c);
    float breath=.009f*sinf(clock3*2.8f),z=.925f+breath+(CounterMenu()?.043f:0);
    bulb3(AC(3.5f,3.87f,.635f+breath),.242f,.126f,.254f,0x525441,VOL_SOLID);
    bulb3(AC(3.5f,3.85f,z),.142f,.123f,.164f,edge,VOL_SOLID);
    for(int k=-1;k<=1;k+=2){
        float x=3.5f+k*.064f;
        bar3(AC(x,3.765f,z+.032f),AC(x,3.71f,z+.032f),.052f,.044f,brass,VOL_SOLID,10);
        glow3(AC(x,3.704f,z+.032f),.034f,0x91bea8);
        bar3(AC(x,3.744f,z-.065f),AC(3.5f+.164f*k,3.757f,.683f),.021f,.028f,edge,VOL_SOLID,8);
        float hand=3.5f+.29f*k+slide,hy=3.75f-.175f*reach;
        bar3(AC(3.5f+.18f*k,3.85f,.72f+breath),AC(hand,hy,.568f),.082f,.048f,0x55523e,VOL_SOLID,8);
        bulb3(AC(hand,hy,.566f),.065f,.061f,.043f,0x302c25,VOL_SOLID);
        PL(3.5f+k*.453f,3.69f,.863f,.036f,.06f,.78f,steel);
    }
    bar3(AC(3.5f,3.75f,z-.059f),AC(3.5f,3.656f,z-.059f),.062f,.052f,steel,VOL_SOLID,10);
    for(int k=0;k<4;k++)PL(3.5f,3.653f,z-.087f+k*.018f,.066f,.01f,.008f,edge);
    for(int k=0;k<2;k++){
        float x=k?5.43f:1.57f;
        PL(x,3.83f,.6f,.69f,.32f,1.12f,edge);
        PL(x,3.66f,.665f,.56f,.04f,.74f,steel);
        LT(x,3.621f,.948f,.39f,.04f,.026f,CounterRow()==4+k?0xffea96:(airServices&(1u<<k))?0x663122:signal);
        if(k){
            PL(x,3.625f,.83f,.33f,.038f,.06f,0x171718);
            bar3(AC(x,3.63f,.601f),AC(x,3.55f,.601f),.145f,.12f,brass,VOL_SOLID,14);
            PL(x,3.533f,.601f,.028f,.036f,.16f,edge);
        }else{
            for(int j=0;j<5;j++)LT(x,3.622f,.51f+j*.076f,.18f,.04f,.052f,0x6daa91);
            bar3(AC(x+.19f,3.6f,.72f),AC(x+.21f,3.56f,.29f),.023f,.023f,edge,VOL_SOLID,6);
            bar3(AC(x+.21f,3.56f,.29f),AC(x,3.59f,.405f),.023f,.037f,edge,VOL_SOLID,6);
        }
    }
    for(int i=0;i<12;i++)LT(3.5f+(i-5.5f)*.14f,3.68f,1.19f,.10f,.04f,.065f,
        AirPressure()*12>i?0xff9030:signal);
    for(int i=0;i<AIR_THREAT_SLOTS;i++){
        float x,y;
        if(AirFollowerAt(i,&x,&y))actor3(i<3?i:3,-1,ox+x,oy+y,
            atan2f(air.y-y,air.x-x),clock3*2,1,i<3?.94f:1.035f,0);
    }
#undef PL
#undef LT
#undef AC
}
