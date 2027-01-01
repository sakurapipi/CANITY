/* Preview 7 - fittings are inset behind the existing actor clearance.
 * Camera-space support bound: reject only boxes wholly behind the eye or
 * beyond one horizontal frustum plane, including the pitch contribution. */
static int stationVisible3(float x,float y,float hx,float hy){
    float dx=x-posX,dy=y-posY;
    float ahead=dx*dirX+dy*dirY;
    float farPlane7=(ahead+hx*fabsf(dirX)+hy*fabsf(dirY))*camera3.lens[2]
             +.94f*fabsf(camera3.lens[3])+.08f;
    float edge=fabsf(dx*dirY-dy*dirX)-hx*fabsf(dirY)-hy*fabsf(dirX);
    return farPlane7>0 && edge*camera3.tone[0]<farPlane7;
}
static void stationPanel3(int id,float ox,float oy,int active){
    StationFace face=StationFaceAt(id);
    float x=ox+face.x,y=oy+ST_N_FACE,z=SIGN_CENTER_Z,w=face.width,h=SIGN_HEIGHT;
    if(id==ST_REST){z=1.063f;h=.202f;}
    unsigned trim=active?UiThemeColor(0):0x686d62;
    slab3(v3(x,y-.044f,z),w+.036f,.076f,h+.042f,0x272c29,VOL_SOLID);
    slab3(v3(x,y-.003f,z),w,.006f,h,0x0d1719,VOL_SOLID);
    slab3(v3(x,y-.006f,z+h*.5f+.009f),w,.025f,.014f,trim,active?VOL_LAMP:VOL_SOLID);
    if(air.phase!=AIR_READY && id!=ST_REST){
        for(int k=-1;k<=1;k++)slab3(v3(x,y+.004f,z+k*.064f),w-.04f,.012f,.043f,0x313d3b,VOL_SOLID);
        return;
    }
    /* One quad per cached rectangle. The only animated ink is the meter. */
    for(int k=0;k<panelCount[id];k++){
        const StationRun *r=&panelRuns[id][k];
        float a=x+w*((float)r->x/SIGN_W-.5f),b=x+w*((float)r->end/SIGN_W-.5f);
        float t=z+h*(.5f-(float)r->y/SIGN_H),v=z+h*(.5f-(float)r->bottom/SIGN_H);
        float fy=y+.004f;
        quad3(v3(a,fy,t),v3(b,fy,t),v3(b,fy,v),v3(a,fy,v),signColor(id,r->tone),VOL_LAMP);
    }
    if(id==ST_VAULT){
        float left=x-w*.46f,len=w*.92f,fill=len*stationBankFill/(SIGN_W-6);
        float t=z-h*.4125f,b=t-.011f;
        if(fill<len)quad3(v3(left+fill,y+.005f,t),v3(left+len,y+.005f,t),
                          v3(left+len,y+.005f,b),v3(left+fill,y+.005f,b),0x344543,VOL_SOLID);
        if(fill>0)quad3(v3(left,y+.005f,t),v3(left+fill,y+.005f,t),
                        v3(left+fill,y+.005f,b),v3(left,y+.005f,b),0x64dfba,VOL_LAMP);
    }
}
static void stationNorth3(float ox,float oy){
    const unsigned steel=0x65706a,black=0x232a2a,brass=0xaf8045;
    const int active=AirStationFace();
    prepareCabinSigns();
#define PT7(X,Y,Z) v3(ox+(X),oy+(Y),(Z))
#define BOX7(X,Y,Z,W,D,H,C) slab3(PT7(X,Y,Z),W,D,H,C,VOL_SOLID)
    const float bank=StationFaceAt(ST_VAULT).x;
    const float bench=.5f*(StationFaceAt(ST_BENCH).x+StationFaceAt(ST_TUNE).x);
    const float med=.5f*(StationFaceAt(ST_REST).x+StationFaceAt(ST_RECOVER).x);
    if(stationVisible3(ox+bank,oy+1.15f,.45f,.16f)){
        /* Heavy double-lip vault, lock wheel and recessed deposit slot. */
        BOX7(bank,1.08f,.579f,.85f,.162f,1.158f,0x4d534d);
        BOX7(bank,1.16f,.403f,.767f,.053f,.615f,black);
        BOX7(bank,1.193f,.395f,.707f,.026f,.556f,0x575e53);
        BOX7(bank,1.215f,.624f,.375f,.038f,.061f,brass);
        BOX7(bank,1.236f,.624f,.314f,.012f,.024f,0x151511);
        for(int j=-1;j<=1;j+=2){
            BOX7(bank-.344f,1.212f,.37f+j*.18f,.052f,.071f,.089f,brass);
            BOX7(bank+.258f,1.218f,.37f+j*.125f,.054f,.032f,.055f,black);
        }
        float rotation=CounterBankProgress()*1.57f;
        for(int j=0;j<8;j++){
            float a=rotation+j*.78539816f,b=a+.78539816f;
            V3 p=PT7(bank+.152f*cosf(a),1.256f,.37f+.152f*sinf(a));
            V3 t=PT7(bank+.152f*cosf(b),1.256f,.37f+.152f*sinf(b));
            bar3(p,t,.017f,.017f,brass,VOL_SOLID,5);
            if(!(j%2))bar3(PT7(bank,1.256f,.37f),p,.011f,.011f,steel,VOL_SOLID,5);
        }
        bar3(PT7(bank,1.205f,.37f),PT7(bank,1.285f,.37f),.042f,.039f,black,VOL_SOLID,8);
    }
    if(stationVisible3(ox+bench,oy+1.15f,.57f,.16f)){
        /* Bench: perforated backboard, suspended spanners and vise. */
        BOX7(bench,1.066f,.71f,1.106f,.13f,.795f,0x343e3c);
        BOX7(bench,1.143f,.425f,1.11f,.247f,.064f,brass);
        for(int j=-1;j<=1;j+=2){
            BOX7(bench+j*.44f,1.102f,.204f,.097f,.154f,.403f,black);
            BOX7(bench+j*.255f,1.128f,.24f,.342f,.063f,.14f,steel);
            BOX7(bench+j*.255f,1.167f,.24f,.143f,.024f,.022f,black);
        }
        for(int j=0;j<3;j++){
            float x=bench-.414f+j*.111f;
            BOX7(x,1.16f,.6f,.023f,.03f,.147f,j?steel:brass);
            BOX7(x,1.16f,.67f,.062f,.034f,.035f,steel);
        }
        BOX7(bench+.20f,1.17f,.505f,.32f,.132f,.095f,0x5f4430);
        for(int j=-1;j<=1;j+=2)BOX7(bench+.20f+j*.096f,1.17f,.571f,.052f,.122f,.089f,steel);
        bar3(PT7(bench+.03f,1.249f,.503f),PT7(bench+.405f,1.249f,.503f),.014f,.014f,brass,VOL_SOLID,6);
    }
    if(AirLocker7()||stationVisible3(ox+med,oy+1.15f,.52f,.6f)){
        float slot=StationFaceAt(ST_REST).x;
        /* Cut into the wall. Viewing slits really are open, with a recessed
           liner, door returns, locking rods and an interior deck. */
        BOX7(slot,.55f,.59f,.53f,.048f,1.19f,black);
        BOX7(slot,.87f,.012f,.53f,.69f,.042f,steel);
        BOX7(slot,.87f,1.171f,.53f,.69f,.05f,black);
        for(int s=-1;s<=1;s+=2){
            BOX7(slot+s*.25f,.876f,.598f,.031f,.66f,1.18f,steel);
            BOX7(slot+s*.223f,1.16f,.59f,.036f,.045f,1.16f,brass);
            for(int k=0;k<3;k++)BOX7(slot+s*.234f,1.19f,.15f+k*.4f,.032f,.052f,.068f,black);
        }
        BOX7(slot,1.161f,.245f,.438f,.032f,.49f,0x44504c);
        BOX7(slot,1.161f,1.043f,.438f,.032f,.247f,0x44504c);
        for(int k=0;k<8;k++)BOX7(slot,1.161f,.49f+k*.061f,.446f,.018f,.023f,0x43504e);
        BOX7(slot+.145f,1.195f,.304f,.026f,.05f,.169f,brass);
        BOX7(med+.243f,1.07f,.56f,.447f,.155f,1.12f,0x385854);
        BOX7(med+.19f,1.20f,.398f,.367f,.058f,.433f,0x526a5d);
        for(int j=0;j<2;j++)slab3(PT7(med+.19f,1.236f,.398f),j?.071f:.257f,.015f,j?.257f:.071f,
            air.phase==AIR_READY?0x82dbc0:0x63736d,VOL_LAMP);
        BOX7(med,1.186f,.107f,.916f,.111f,.056f,steel);
    }
    for(int i=0;i<ST_FACES;i++){
        StationFace s=StationFaceAt(i);
        if(i==ST_REST && AirLocker7())continue;
        if(stationVisible3(ox+s.x,oy+ST_N_FACE,.5f*s.width+.028f,.095f))
            stationPanel3(i,ox,oy,active==i || (i==ST_BENCH && StationGuide7()==2));
    }
#undef BOX7
#undef PT7
}

/* Flush east-wall split flap. The right edge clears the sliding door guide. */
static void stationEast7(float ox,float oy){
    float x=ox+5.86f,y=oy+1.55f;
    if(!stationVisible3(x,y,.08f,.414f))return;
    slab3(v3(x,y,.92f),.07f,.81f,.417f,0x494841,VOL_SOLID);
    for(int s=-1;s<=1;s+=2){
        slab3(v3(x-.04f,y,.92f+s*.085f),.015f,.74f,.164f,0x101b20,VOL_SOLID);
        slab3(v3(x-.04f,y+s*.386f,.92f),.03f,.02f,.074f,0xbaa060,VOL_SOLID);
    }
    if(air.phase!=AIR_READY)return;
    if(StationGuide7()==3)slab3(v3(x-.044f,y,1.11f),.012f,.73f,.02f,UiThemeColor(0),VOL_LAMP);
    prepareForecast7();
    x-=.05f;
    for(int k=0;k<panelCount[ST_FACES];k++){
        const StationRun *r=&panelRuns[ST_FACES][k];
        float a=y-.37f+r->x*(.74f/SIGN_W),b=y-.37f+r->end*(.74f/SIGN_W);
        float t=1.09f-r->y*(.34f/SIGN_H),v=1.09f-r->bottom*(.34f/SIGN_H);
        quad3(v3(x,a,t),v3(x,b,t),v3(x,b,v),v3(x,a,v),signColor(ST_FACES,r->tone),VOL_LAMP);
    }
}
