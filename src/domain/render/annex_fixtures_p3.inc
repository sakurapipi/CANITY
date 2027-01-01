/* Shared industrial fittings. Louver gaps are real spaces between bars.
   The player's eye sits behind the grille at local y=1.37. */
static void serviceBooth(FixtureEmitBox emit,void *ctx,float ox,float oy){
    unsigned steel=0x434f50,edge=0x282e30,brass=0xa7753f;
    int damaged=0;
    for(int i=0;i<hideSpotCount;i++)if(AirBooth(i))damaged=hideSpots[i].broken;
#define BOOTH(X,Y,Z,W,D,H,C,L) emit(ctx,ox+5.55f+(X),oy+1.18f+(Y),Z,W,D,H,C,L)
    BOOTH(0,-.105f,.70f,.78f,.10f,1.39f,edge,0);
    BOOTH(0,.13f,1.36f,.84f,.54f,.10f,steel,0);
    BOOTH(0,.13f,.037f,.83f,.53f,.072f,edge,0);
    for(int s=-1;s<=1;s+=2){
        BOOTH(.38f*s,.12f,.70f,.058f,.5f,1.38f,steel,0);
        BOOTH(.346f*s,.39f,.70f,.074f,.075f,1.34f,edge,0);
        for(int k=0;k<6;k++)BOOTH(.346f*s,.434f,.13f+.214f*k,.026f,.014f,.03f,brass,0);
    }
    BOOTH(0,.38f,.247f,.655f,.052f,.461f,steel,0);
    BOOTH(0,.38f,1.163f,.655f,.052f,.35f,steel,0);
    for(int k=0;k<6;k++)BOOTH(0,.38f,.49f+k*.098f,.652f,.054f,.031f,edge,0);
    BOOTH(-.271f,.445f,.702f,.045f,.065f,1.06f,brass,0);
    for(int k=0;k<3;k++)BOOTH(-.271f,.44f,.26f+.44f*k,.098f,.061f,.056f,edge,0);
    BOOTH(0,.42f,1.19f,.294f,.065f,.098f,edge,0);
    BOOTH(0,.46f,1.19f,.203f,.026f,.043f,damaged?0xff5630:0xffb056,1);
    BOOTH(.21f,.424f,.337f,.11f,.056f,.124f,brass,0);
#undef BOOTH
}
/* Classic and Web use the same world grid and wall depths as walkers. */
static void portableAnnex(FixtureEmitBox emit,void *ctx,int part){
    int x,y;AirDockOrigin(&x,&y);
    if(part==0){serviceBooth(emit,ctx,x,y);return;}
#define DOCK(X,Y,Z,W,D,H,C,L) emit(ctx,x+(X),y+(Y),Z,W,D,H,C,L)
    if(part==1){
        for(int i=0;i<3;i++){
            float v=2.5f+i;
            DOCK(v,1.10f,.72f,.76f,.2f,.9f,0x282e30,0);
            DOCK(v,1.217f,.8f,.55f,.04f,.4f,0x131f21,0);
            DOCK(v,1.25f,.85f,.28f,.04f,.064f,AirTarget()==i?0x83ffb7:0xa7753f,1);
            DOCK(1.5f+2*i,2.5f,.96f,.25f,.88f,.063f,0xffdc98,1);
        }
    }else if(part==2){
        DOCK(3.5f,3.78f,.22f,3,.43f,.44f,0x434f50,0);
        DOCK(3.5f,3.78f,.43f,3,.5f,.054f,0xa7753f,0);
        DOCK(3.5f,3.79f,.65f,.46f,.25f,.36f,0x515242,0);
        DOCK(3.5f,3.75f,.89f,.30f,.22f,.21f,0x282e30,0);
        DOCK(3.5f,3.62f,.91f,.21f,.035f,.035f,0x91bea8,1);
        for(int i=0;i<6;i++){
            float at=CounterSlotX(i);
            if(i>=4)DOCK(at,3.8f,.49f,.62f,.31f,.96f,0x282e30,0);
            DOCK(at,3.55f,i<4?.46f:.72f,.43f,.047f,.051f,CounterRow()==i?0x82ffcb:0xffb657,1);
        }
    }else{
        int east=part==4;
        float v=east?5.93f:1.07f;
        for(int i=-1;i<=1;i+=2)DOCK(v,2.5f+i*1.01f,.52f,.14f,.98f,1.04f,0x434f50,0);
        DOCK(v,2.5f,.94f,.18f,1.12f,.10f,east?0x79f1cc:0xf38c38,1);
        DOCK(east?5.77f:1.23f,3.54f,.6f,.26f,.11f,.41f,0xa7753f,0);
        float gap=east?AirExitOpening():AirEntryOpening();
        for(int k=0;k<8;k++){
            float z=.06f+k*.121f+gap;
            if(z<1)DOCK(v,2.5f,z,.09f,1.06f,.12f,k==4?0xa7753f:0x282e30,0);
        }
    }
#undef DOCK
}
