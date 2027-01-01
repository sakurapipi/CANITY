/* Fixed world origin for native docks. Legacy rooms keep their local frame. */
static int externalView3;
static float externalOx3,externalOy3;
/* Region-local ground cues: each finite segment must remain in the chamber.
   Native CPU and Combine consume the same clipped geometry. */
static void cabinRing3(float ox,float oy,float x,float y,float radius,unsigned ink,int dashed){
    if(!isfinite(radius)||radius<.025f||!CabinP6DrawPoint(x,y))return;
    const int count=radius>.8f?48:20;
    const float thick=.014f;
    for(int i=0;i<count;i++){
        if(dashed&&i%4==0)continue;
        float a=tau3*i/count,b=tau3*(i+1)/count;
        float ax=x+cosf(a)*radius,ay=y+sinf(a)*radius,bx=x+cosf(b)*radius,by=y+sinf(b)*radius;
        float cx=x+cosf(b)*(radius+thick),cy=y+sinf(b)*(radius+thick);
        float dx=x+cosf(a)*(radius+thick),dy=y+sinf(a)*(radius+thick);
        if(!CabinP6DrawPoint(ax,ay)||!CabinP6DrawPoint(bx,by)||
           !CabinP6DrawPoint(cx,cy)||!CabinP6DrawPoint(dx,dy))continue;
        quad3(v3(ox+ax,oy+ay,.021f),v3(ox+bx,oy+by,.021f),
              v3(ox+cx,oy+cy,.021f),v3(ox+dx,oy+dy,.021f),ink,VOL_LAMP);
    }
}
static void cabinEffects3(float ox,float oy){
    for(int i=0;i<MAX_SHOTS;i++){
        float x,y,z;int item;
        if(AirP6ProjectileAt(i,&x,&y,&z,&item,NULL)&&CabinP6FlightValid(item,x,y,z)){
            V3 p=v3(ox+x,oy+y,z);
            if(item==1)glow3(p,.045f,0xb9b2a2); /* preserve the proven local stone cue */
            else item3(item,p,.092f,0,0);
        }
    }
    for(int i=0;i<AIR_P6_EFFECT_LIMIT;i++){
        float x,y,r,ttl;int item;
        if(!AirP6EffectAt(i,&item,&x,&y,&r,&ttl)||(unsigned)item>=16||
           !CabinP6DrawPoint(x,y)||!(ttl>0)||!isfinite(r))continue;
        int webRevealed=item==14&&AirP6EffectRevealAt(x,y,14);
        if(item==14&&!webRevealed&&Dist2(posX,posY,ox+x,oy+y)>2.2f*2.2f)continue;
        unsigned ink=item==14?(webRevealed?0xe8f4fa:0x9ca9bd):CabinP6EffectInk(item);
        V3 p=v3(ox+x,oy+y,.12f);
        if(r>.025f)cabinRing3(ox,oy,x,y,r,ink,!webRevealed);
        if(r>.35f&&item!=5)cabinRing3(ox,oy,x,y,.14f,ink,0);
        if(item==0){
            item3(0,p,.16f,0,0);
            if(!externalView3&&air.phase)for(int j=0;j<4;j++)if(camera3.light[j][3]<=0){
                float *q=camera3.light[j];q[0]=p.x;q[1]=p.y;q[2]=.29f;q[3]=fminf(1.35f,ttl*.18f);break;
            }
        }else if(item==2&&r>.025f){
            /* A maze-side preview cannot publish cabin fog into atlas
               lighting. Only the actual room view owns these smoke slots. */
            /* AirInside() tests the historical atlas annex, not an
               external chamber. air.phase is the actual local-eye gate. */
            if(!externalView3&&air.phase)for(int j=0;j<4;j++)if(camera3.smoke[j][3]<=0){
                SmokeCloud c={x,y,ttl,1};
                float *s=camera3.smoke[j];s[0]=p.x;s[1]=p.y;s[2]=-r;s[3]=.95f*SmokeCloudDensity(&c);break;
            }
        }else if(item==5)decoy3(v3(p.x,p.y,.171f),.24f,0,r>.025f);
        else if(item==7)acoustic3(p,.15f,0,1);
        else if(item==15){
            bulb3(p,.15f,.126f,.127f,0x976933,VOL_SOLID);
            glow3(plus3(p,v3(0,0,.132f)),.036f,ink);
        }else if(item==14){
            /* Real short spider web: a woven centre, not a new actor. */
            float web=fminf(r,.30f);
            for(int j=0;j<6;j++){
                float a=tau3*j/6,bx=x+web*cosf(a),by=y+web*sinf(a);
                if(CabinP6DrawPoint(bx,by))
                    bar3(v3(p.x,p.y,.026f),v3(ox+bx,oy+by,.026f),.009f,.006f,ink,VOL_LAMP,4);
            }
        }else if(item!=6)glow3(p,.035f,ink);
    }
    float x,y,dx,dy,ttl;int role;
    if(AirP6RoleAt(&role,&x,&y,&dx,&dy,&ttl)&&ttl>0&&CabinP6DrawPoint(x,y)){
        RoleMarker3 t=roleMarkerFacing3(ox+x,oy+y,dx,dy);
        if(role==1)abilityFieldPose3(t);
        else if(role==2)abilityDoublePose3(t);
    }
    if(AirP6PhaseAt(&x,&y)&&CabinP6DrawPoint(x,y))VolumeBeacon(ox+x,oy+y);
}
#include "station_fixtures_p7.inc"
static void chamber3(void){
    const int splitRoom=AirP6External();
    const int chamberStart=vertCount;
    double stationStart=PlatNow();
    int dockX=0,dockY=0;
    if(AirNative())AirDockOrigin(&dockX,&dockY);
    float ox=externalView3?externalOx3:AirNative()?dockX:posX-air.x,oy=externalView3?externalOy3:AirNative()?dockY:posY-air.y;
    if(AirLocker7()){ox=posX-StationFaceAt(ST_REST).x;oy=posY-.793f;}
    const unsigned steel=0x555e5c,edge=0x282e30,brass=0xa7753f;
    const unsigned signal=air.phase==AIR_TRANSFER?0xffba66:air.phase>=AIR_READY?0x54e9b4:0xfa6e29;
    const float west=AirEntryOpening();
    const float east=AirExitOpening();
#define AC(X,Y,Z) v3(ox+(X),oy+(Y),(Z))
#define PL(X,Y,Z,W,D,H,C) slab3(AC(X,Y,Z),W,D,H,C,VOL_SOLID)
#define LT(X,Y,Z,W,D,H,C) slab3(AC(X,Y,Z),W,D,H,C,VOL_LAMP)
    int westCut=externalView3 || (splitRoom && air.phase<AIR_OPEN);
    PL(westCut?4.f:3.5f,2.5f,1.52f,westCut?6.f:7.f,3.2f,.12f,edge);
    /* Continuous work deck: long wear strips rather than a high-contrast
       fine grille in every metre (aliased painfully during camera motion). */
    float len=AirNative()?7.f:air.phase>=AIR_OPEN?6.f:7.f;
    float start=westCut?1.f:0.f;
    PL((start+len)*.5f,2.5f,-.05f,len-start,3,.10f,0x434a47);
    for(int j=-1;j<=1;j+=2){
        PL((start+len)*.5f,2.5f+j*.96f,-.007f,len-start,.12f,.028f,0x4c514c);
        PL((start+len)*.5f,2.5f+j*1.26f,.006f,len-start,.035f,.018f,0x706a54);
    }
    for(int i=westCut?1:0;i<7;i++){
        if(!AirNative() && i==6 && air.phase>=AIR_OPEN)continue;
        float x=i+.5f;
        if(i==2||i==4)PL(x,2.5f,.002f,.022f,1.72f,.012f,0x394340);
        for(int j=0;j<2;j++){
            float s=j?1:-1,y=2.5f+s*1.5f;
            if(splitRoom && !j && i==4){
                PL(4.765f,.94f,.73f,.47f,.12f,1.46f,0x434f50);
                PL(4.265f,.94f,1.323f,.53f,.12f,.274f,edge);
            }else PL(x,y+s*.06f,.73f,1,.12f,1.46f,0x434f50);
            if(splitRoom && !j && i==4)continue;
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
            LT(x,2.5f,1.32f,.16f,1,.026f,splitRoom && StationFlicker7()<1.f?0x322e23:0xffdb99);
        }
    }
    for(int side=0;side<2;side++){
        float x=side?6:1,s=side?-1:1,open=side?east:west;
        if((!side && !externalView3 && (AirNative()?AirArriving():(west<=0 || !AirGetDoor(0,NULL)))) || (side && !AirArriving())){
            PL(x-s*.98f,2.5f,.73f,.05f,3,1.46f,0x121719);
        }
        for(int j=0;j<2;j++){
            float d=j?1:-1;
            PL(x,2.5f+d*1.04f,.73f,.16f,.94f,1.46f,steel);
            float jamb=2.5f+d*(splitRoom?ST_HALF_OPEN+.065f:.59f);
            PL(x+s*.10f,jamb,.71f,.12f,splitRoom?.13f:.10f,1.42f,edge);
            for(int k=0;k<7;k++)PL(x+s*.17f,jamb,.1f+k*.19f,.026f,.09f,.09f,brass);
            LT(x+s*.095f,2.5f+d*.79f,.94f,.04f,.048f,.39f,side?signal:0xf38c38);
        }
        PL(x,2.5f,1.345f,.3f,1.32f,.23f,edge);
        LT(x+s*.16f,2.5f,1.32f,.015f,.66f,.044f,side?signal:0xffae4c);
        if(splitRoom)cabinShutter3(ox+x,oy+2.5f,open);
        else for(int k=0;k<8;k++){
            float z=.08f+k*.155f+open*1.25f;
            if(z<1.32f)PL(x,2.5f,z,.1f,1.12f,.149f,k==4?brass:0x303938);
        }
        PL(x+s*.115f,3.54f,.74f,.11f,.28f,.44f,edge);
        bar3(AC(x+s*.18f,3.54f,.68f),AC(x+s*.31f,3.54f,open>.5f?.87f:.57f),.032f,.032f,brass,VOL_SOLID,8);
        glow3(AC(x+s*.31f,3.54f,open>.5f?.87f:.57f),.052f,side?signal:0xdf5224);
        if(open>.5f)LT(x-s*.68f,2.5f,1.34f,.2f,.76f,.035f,side?0x79f1cc:0xe68c50);
    }
    /* Give the player a stable route marker on the door itself. */
    int relays=!AirArriving()?CircuitPlan(currentLevel+1):grid257.count;
    PL(5.81f,2.5f,1.38f,.034f,.84f,.125f,edge);
    int slots=relays?relays:2;
    for(int i=0;i<slots;i++)
        LT(5.785f,2.5f+(i-(slots-1)*.5f)*.145f,1.38f,.024f,.087f,.048f,relays?0xf2ac46:0x5dd2c1);
    if(splitRoom){
        stationEast7(ox,oy);
        if(StationFlicker7()<1.f)LT(StationFaceAt(ST_RECOVER).x,1.18f,1.185f,.18f,.091f,.038f,0xff7750);
        if(AirLocker7()||stationVisible3(ox+3.5f,oy+1.15f,1.57f,.175f))stationNorth3(ox,oy);
    }else for(int i=0;i<3;i++){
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
    if(!splitRoom || stationVisible3(ox+3.5f,oy+3.68f,2.05f,.38f)){
    float counterWidth=splitRoom?ST_S_MAX-ST_S_MIN:3.f;
    PL(3.5f,3.78f,.21f,counterWidth,.41f,.42f,edge);
    PL(3.5f,3.76f,.425f,counterWidth,.48f,.035f,steel);
    if(splitRoom){
        PL(3.5f,3.498f,.394f,counterWidth,.041f,.036f,brass);
        for(int i=0;i<4;i++){
            float cx=StationTrayX(i);
            PL(cx,3.546f,.223f,.666f,.071f,.247f,0x38403c);
            PL(cx,3.501f,.256f,.212f,.035f,.04f,brass);
            for(int k=0;k<4;k++)PL(cx-.122f+.08f*k,3.506f,.167f,.041f,.023f,.058f,edge);
        }
        /* Return slot at the left end as seen from the aisle. */
        PL(ST_RETURN_X,3.81f,.84f,.21f,.268f,.44f,0x394345);
        PL(ST_RETURN_X,3.669f,.795f,.184f,.018f,.094f,0x101518);
        PL(ST_RETURN_X,3.65f,.74f,.196f,.072f,.018f,brass);
        for(int k=0;k<3;k++)LT(ST_RETURN_X,3.67f,.88f+.036f*k,.035f+.045f*k,.017f,.026f,
            CounterRow()==7?UiThemeColor(0):0xb4cfc0);
        PL(1.986f,3.89f,.91f,.24f,.15f,.416f,0x394345);
        for(int k=0;k<3;k++)PL(1.986f,3.805f,.99f-.073f*k,.145f,.027f,.03f,edge);
    }
    float reach=0,slide=0;
    for(int i=0;i<4;i++){
        float x=CounterSlotX(i),d=CounterDrawer(i),y=splitRoom?StationTrayY(d):3.66f-d*.13f;
        if(d>reach){reach=d;slide=(x-3.5f)*.26f*d;}
        PL(x,y,.446f,.62f,.32f,.04f,brass);
        PL(x,y,.47f,.59f,.29f,.02f,edge);
        LT(x,y-.166f,.443f,.42f,.012f,.015f,(CounterRow()==i || (splitRoom && StationGuide7()==1))?(splitRoom?UiThemeColor(0):0x7afee7):0xbb8650);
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
        }else if(id>=0){
            /* Sit the actual lowest solid point on the drawer. Flare, stone
               and tool meshes have different origins. Ignore glow geometry. */
            int start=vertCount;
            item3(id,AC(x,y,.585f),.097f,0,0);
            if(splitRoom){
                float bottom=100.f;
                for(int k=start;k<vertCount;k++)if(verts[k].mat==VOL_SOLID)bottom=fminf(bottom,verts[k].p.z);
                if(bottom<100.f)for(int k=start;k<vertCount;k++)verts[k].p.z+=.482f-bottom;
            }
        }
    }
    float lampBack=splitRoom?3.947f:3.85f;
    bar3(AC(4.35f,lampBack,.45f),AC(4.35f,lampBack,.982f),.023f,.023f,brass,VOL_SOLID,8);
    bar3(AC(4.35f,lampBack,.982f),AC(4.17f,3.72f,1.065f),.02f,.02f,brass,VOL_SOLID,8);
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
        float handZ=splitRoom?.70f+.052f*reach:.566f;
        bar3(AC(3.5f+.18f*k,3.85f,.72f+breath),AC(hand,hy,handZ+.002f),.082f,.048f,0x55523e,VOL_SOLID,8);
        bulb3(AC(hand,hy,handZ),.065f,.061f,.043f,0x302c25,VOL_SOLID);
        if(splitRoom){
            /* Posts clear the full sweep of both the arms and stock. */
            PL(3.5f+k*.76f,3.925f,.863f,.036f,.06f,.86f,steel);
        }else PL(3.5f+k*.453f,3.69f,.863f,.036f,.06f,.78f,steel);
    }
    bar3(AC(3.5f,3.75f,z-.059f),AC(3.5f,3.656f,z-.059f),.062f,.052f,steel,VOL_SOLID,10);
    for(int k=0;k<4;k++)PL(3.5f,3.653f,z-.087f+k*.018f,.066f,.01f,.008f,edge);
    if(!splitRoom)for(int k=0;k<2;k++){
        float x=CounterSlotX(4+k);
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
    for(int i=0;i<12;i++){
        unsigned color=AirPressure()*12>i?0xff9030:signal;
        if(air.phase==AIR_TRANSFER)color=air.time*38>i?0xffca7c:0x3b4446;
        LT(3.5f+(i-5.5f)*.14f,3.68f,1.19f,.10f,.04f,.065f,color);
    }
    } /* south counter */
    if(AirNative() || splitRoom){
        if(AirNative())serviceBooth(EmitVolumeFixture,NULL,ox,oy);
        /* Preserve thrown lights. The remaining slots are steady warm
           ceiling lamps, with the same inverse-square falloff on CPU/GPU. */
        int lamp=0;
        float outside=fmaxf(0,fmaxf(ox+1-posX,posX-(ox+6)));
        float through=posX<ox+1?west:east;
        float power=1.f-(1.f-through)*fminf(1,outside*2.f);
        if(splitRoom)power*=StationFlicker7();
        if(!externalView3 && !air.phase && !AirInside()){
            /* Avoid illuminating the back of the solid enclosure. */
            float side=fabsf(posY-oy-2.5f);
            power*=posX>ox+1?0.f:fminf(1.f,fmaxf(0.f,(.68f+outside*.45f-side)*3.f));
        }
        for(int i=3;i>=0 && lamp<3;i--){
            float *q=camera3.light[i];
            if(q[3]>0)continue;
            q[0]=ox+(lamp==0?3.5f:lamp==1?1.5f:5.5f);
            /* In the portal pass, reserve z below -100 for station-only
               lights. The same decoder is used by both rasterizers. */
            q[1]=oy+2.5f;q[2]=externalView3?-101.22f:1.22f;
            q[3]=power*(lamp?.65f:.85f);
            ++lamp;
        }
    }
    /* Stable room-local steel finish, independent of view position. */
    cabinSteel3(chamberStart,ox,oy);
    if(AirP6External())cabinEffects3(ox,oy);
    else for(int k=0;k<MAX_SHOTS;k++){float x,y,z;if(AirP6StoneAt(k,&x,&y,&z))glow3(AC(x,y,z),.045f,0xb9b2a2);}
    for(int i=0;i<AirP6ThreatSlots();i++){
        float x,y;
        int models[]={6,7,5,4,8};
        if(AirFollowerAt(i,&x,&y)){
            actor3(i<3?i:i<5?3:models[i-5],-1,ox+x,oy+y,
                atan2f(air.y-y,air.x-x),clock3*2,AirFollowerStunned(i)?0:1,i<3?.94f:1.035f,AirFollowerStunned(i));
            if(AirP6External()&&AirP6EchoActor(i)){
                cabinRing3(ox,oy,x,y,.24f,0x76d4d8,0);
                glow3(AC(x,y,1.17f),.036f,0x76d4d8);
            }
        }
    }
    volumeCost.stationMs+=(PlatNow()-stationStart)*1000.;
    volumeCost.stationTriangles+=(unsigned)(vertCount-chamberStart)/3u;
#undef PL
#undef LT
#undef AC
}
