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
    for(int i=0;i<7;i++){
        if(i==6 && air.phase>=AIR_OPEN)continue;
        float x=i+.5f;
        PL(x,2.5f,-.05f,.996f,3,.10f,i%2?0x434b48:0x3b4241);
        for(int j=0;j<2;j++){
            float s=j?1:-1,y=2.5f+s*1.5f;
            PL(x,y+s*.06f,.73f,1,.12f,1.46f,0x434f50);
            PL(x-.46f,y-s*.04f,.73f,.068f,.08f,1.46f,edge);
            PL(x,y-s*.06f,.19f,1,.07f,.12f,0x212729);
            PL(x,y-s*.26f,.002f,.9f,.055f,.004f,brass);
            for(int k=0;k<6;k++)PL(x-.4f+k*.15f,y-s*.51f,.002f,.082f,.22f,.004f,edge);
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
    for(int i=0;i<3;i++){
        float x=2.5f+i;
        PL(x,1.06f,.74f,.74f,.12f,.86f,edge);
        PL(x,1.13f,.78f,.58f,.035f,.58f,steel);
        PL(x,1.16f,.78f,.45f,.04f,.43f,0x12191a);
        for(int k=0;k<=i;k++)LT(x+(k-i*.5f)*.095f,1.19f,.78f,.041f,.024f,.2f,
           AirDraft() || air.phase==AIR_READY?0xe6ae58:0x3d4238);
        PL(x,1.16f,.45f,.71f,.19f,.08f,brass);
    }
    for(int i=0;i<12;i++)LT(3.5f+(i-5.5f)*.14f,3.96f,.84f,.10f,.04f,.23f,
        AirPressure()*12>i?0xff9030:signal);
#undef PL
#undef LT
#undef AC
}
