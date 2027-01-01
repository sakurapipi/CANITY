/* Identical physical markers on the classic and volumetric paths. */
static unsigned relayBeacon(int wire){
    if(!CircuitPanelDone(wire))return CircuitWireColor(wire);
    if(breakerOpen)return 0x62c9ae;
    return sinf(gameTime*5.f+wire)>0?0xffbb4e:0x9d5322;
}
static void feedPost(FixtureEmitBox emit,void *ctx,int wire){
    int cell=CircuitPost(wire);
    if(cell<0)return;
    float x=cell%MAP_WIDTH+.5f,y=cell/MAP_WIDTH+.5f;
    unsigned ink=CircuitWireColor(wire);
    emit(ctx,x,y,.032f,.33f,.32f,.054f,0x2b3434,0);
    emit(ctx,x,y,.091f,.17f,.17f,.105f,0x806442,0);
    emit(ctx,x,y,.151f,.145f,.145f,.032f,ink,1);
    for(int n=0;n<=wire;n++)
        emit(ctx,x+(n-wire*.5f)*.046f,y,.19f,.026f,.039f,.055f,0xc1a375,0);
    if(!CircuitPanelDone(wire)){
        float phase=fmodf(gameTime*.63f+.31f*wire,1.f);
        if(phase<.09f)for(int k=0;k<3;k++)
            emit(ctx,x+(k-1)*phase,y+(k==1?-phase:phase),.218f+phase*(.7f+.32f*k),
                 .012f,.012f,.033f,k==1?0xf8edc9:ink,1);
    }
}
static void mainPanel(FixtureEmitBox emit,void *ctx,const SpatialAnchor *a){
    FixtureBasis b=FixtureAnchorBasis(breaker.x,breaker.y,a);
    FixtureBreakerGeometry(emit,ctx,b.x,b.y,a,breakerOpen,SceneMaterialAt((int)b.x,(int)b.y));
    if(a && a->recess){
        b=FixtureCellBasis(b);b.x-=b.fx*.235f;b.y-=b.fy*.235f;
    }
    int armed=CircuitMasterReady() || breakerOpen;
    unsigned led=!armed?0xe24d30:breakerOpen?0x56c89a:sinf(gameTime*4.f)>0?0x66ffcb:0x309580;
    for(int k=0;k<3;k++)
        FixtureLocal(emit,ctx,b,(k-1)*.117f,.171f,.94f,.08f,.042f,.044f,
                     CircuitPanelDone(k)?CircuitWireColor(k):0x4c4843,CircuitPanelDone(k));
    /* The split guard retracts to the sides as the last pawl engages. */
    for(int side=-1;side<=1;side+=2){
        float travel=armed?CircuitGuardTravel():0.f;
        float offset=side*(.096f+travel*.142f);
        FixtureLocal(emit,ctx,b,offset,.194f,.596f,.184f-travel*.124f,.043f,.378f,0x414e52,0);
        for(int j=-1;j<=1;j++)
            FixtureLocal(emit,ctx,b,offset,.221f,.596f+j*.09f,.16f-travel*.108f,.013f,.023f,0xb88749,0);
    }
    if(armed){
        float h=.462f+.23f*(breakerOpen?1.f:CircuitPressure(CIRCUIT_MASTER));
        FixtureLocal(emit,ctx,b,0,.2f,h,.314f,.073f,.061f,0xc59756,0);
        if(CircuitBuffered())FixtureLocal(emit,ctx,b,.17f,.175f,.36f,.045f,.044f,.14f,0x9ce6d7,1);
    }
    FixtureLocal(emit,ctx,b,0,.173f,.305f,.17f,.042f,.04f,led,1);
}
