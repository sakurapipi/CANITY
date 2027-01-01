/* Portable CPU station view. Geometry uses the same cabin limits, real
 * aperture width and lift state as AirTick; world atlas is consulted only
 * on the attached, legal 1F side of an open door. No out-of-bounds reads. */
typedef struct {
    float wall,rx,ry,wx,wy,worldBeyond,fixture,fixtureX;
    int side,worldOpen,fixtureSide;
    int face,glyphX,tray,stock,selected;
    float localX;
} CabinColumn6;
static float stepTo6(float q,float v,float lo,float hi){
    if(fabsf(v)<.000001f)return 1e5f;
    return fmaxf(.015f,((v>0?hi:lo)-q)/v);
}
static float cabinMazeRay6(int arriving,float lateral,float rx,float ry){
    AirDoor d;if(!AirGetDoor(arriving,&d))return .5f;
    float x=d.x-.025f*d.nx,y=d.y+lateral;
    for(float t=.08f;t<20.f;t+=.08f){
        float a=x+rx*t,b=y+ry*t;
        if(a<0||a>=MAP_WIDTH||b<0||b>=MAP_HEIGHT)return t;
        int ix=(int)a,iy=(int)b;
        if(VHDeck(ix,iy)!=0||worldMap[iy][ix]||PropBlocksAt(ix,iy))return t;
    }
    return 20.f;
}
static unsigned cabinAccent6;
static int cabinFocus6;
static CabinColumn6 cabinColumn6(float x,float y,float rx,float ry){
    float sx=stepTo6(x,rx,1.f,6.f),sy=stepTo6(y,ry,1.f,4.f);
    CabinColumn6 c={.wall=fminf(sx,sy),.rx=rx,.ry=ry,.side=sx<=sy?(rx<0?1:2):ry<0?3:4,.fixture=1e5f};
    c.wx=x+c.wall*rx;c.wy=y+c.wall*ry;
    if((c.side==1||c.side==2)&&fabsf(c.wy-2.5f)<ST_HALF_OPEN){
        c.worldOpen=c.side==1?AirEntryOpening()>0:AirArriving()&&AirExitOpening()>0;
        if(c.worldOpen)c.worldBeyond=cabinMazeRay6(c.side==2,c.wy-2.5f,rx,ry);
    }
    /* Do the ray/console hit and horizontal glyph lookup once per column.
       Reuse the same face planes as the interaction ray and native mesh. */
    c.face=c.tray=c.glyphX=-1;
    if(ry>.001f && y<ST_S_FACE){
        float t=(ST_S_FACE-y)/ry,xx=x+t*rx;
        if(t>0&&t<c.wall&&xx>=ST_S_MIN&&xx<=ST_S_MAX){
            c.fixture=t;c.fixtureX=xx;c.fixtureSide=1;
            c.tray=StationTrayHit(xx);
            if(c.tray>=0){
                c.localX=xx-StationTrayX(c.tray);
                c.stock=CounterItem(c.tray);
                c.selected=CounterRow()==c.tray;
            }
        }
    }else if(ry<-.001f && y>ST_N_FACE){
        float t=(ST_N_FACE-y)/ry,xx=x+t*rx;
        if(t>0&&t<c.wall&&xx>=ST_N_MIN&&xx<=ST_N_MAX){
            c.fixture=t;c.fixtureX=xx;c.fixtureSide=2;c.face=StationFaceHit(xx);
            if(c.face>=0){
                StationFace panel=StationFaceAt(c.face);
                c.localX=xx-panel.x;
                float u=.5f+c.localX/panel.width;
                if(u>=0 && u<1)c.glyphX=(int)(u*SIGN_W);
            }
        }
    }
    return c;
}
static int emergencyLight7,guideLight7;
static unsigned cabinPixel6(CabinColumn6 c,float x,float y,float eye,float rz,int preview,float *depth){
    float z=eye+c.wall*rz,t=c.wall;
    unsigned ink;
    if(c.fixture<c.wall){
        float fz=eye+c.fixture*rz;
        if(c.fixtureSide==2 && fz>.015f && fz<1.15f){
            *depth=c.fixture;
            float dx=fabsf(c.localX);
            ink=0x253232;
            if(c.face>=0 && c.glyphX>=0){
                if(fz>=SIGN_CENTER_Z-SIGN_HEIGHT*.5f && fz<SIGN_CENTER_Z+SIGN_HEIGHT*.5f){
                    int r=(int)((SIGN_CENTER_Z+SIGN_HEIGHT*.5f-fz)*(SIGN_H/SIGN_HEIGHT));
                    if(r>=SIGN_H)r=SIGN_H-1;
                    if(!preview && air.phase==AIR_READY){
                        if(c.face==cabinFocus6 && r<2)return cabinAccent6;
                        if(c.face==ST_VAULT && r>=72 && r<=75 && c.glyphX>=3 && c.glyphX<SIGN_W-3)
                            return c.glyphX-3<stationBankFill?0x64dfba:0x344543;
                        return signColor(c.face,cabinSign[c.face][r][c.glyphX]);
                    }
                    ink=r%9<2?0x252c29:0x3a4441;
                }else if(c.face==ST_VAULT){
                    float dz=fz-.37f,r2=dx*dx+dz*dz;
                    ink=0x4d534d;
                    if((r2>.018f && r2<.028f)||(r2<.022f && (dx<.014f||fabsf(dz)<.014f)))ink=0xba9551;
                    if(dx<.18f && fabsf(fz-.625f)<.027f)ink=0x141918;
                }else if(c.face==ST_REST || c.face==ST_RECOVER){
                    if(emergencyLight7 && c.face==ST_RECOVER && fz>1.07f && dx<.095f)return 0xff7750;
                    ink=0x385854;
                    if(c.face==ST_RECOVER && dx<.14f && fabsf(fz-.4f)<.14f &&
                       (dx<.032f||fabsf(fz-.4f)<.032f))return airServices&AIR_CHARGED?0x62756a:0x82dbc0;
                    if(c.face==ST_REST && dx<.17f && fz>.37f && fz<.67f && ((int)(fz*48)&1))ink=0x090e10;
                }else{
                    ink=0x39433e;
                    if(fabsf(fz-.43f)<.033f)ink=0xb58a45;
                    if(dx<.09f && fabsf(fz-.24f)<.02f)ink=0x151d1c;
                    if(c.face==ST_TUNE && fz>.46f && fz<.58f && dx<.145f)ink=0x765844;
                }
            }
            return ArtScale(ink,fmaxf(.33f,1-c.fixture*.067f));
        }
        if(c.fixtureSide==1 && fz>0.f){
            if(fabsf(c.fixtureX-ST_RETURN_X)<=ST_RETURN_HALF && fz>=.62f && fz<=1.06f){
                *depth=c.fixture;
                if(fz>.75f && fz<.84f)return 0x101518;
                if(fz>.855f && fz<.995f && fabsf(c.fixtureX-ST_RETURN_X)<(fz-.85f)*.54f)
                    return CounterRow()==7?UiThemeColor(0):0xb4cfc0;
                return fz>.73f && fz<=.75f?0xb58a45:0x394345;
            }
            float dx=fabsf(c.fixtureX-3.5f);
            if(fz<.45f){
                *depth=c.fixture;ink=fz>.397f?0x977338:0x35413e;
                if(c.tray<0 || fabsf(c.localX)>.33f)ink=0x222a29;
                else if(fabsf(c.localX)<.11f && fabsf(fz-.26f)<.021f)ink=0xa27a4a;
                if(fz>.425f && !preview && (c.selected || (guideLight7==1 && c.tray>=0)))return cabinAccent6;
                return ArtScale(ink,fmaxf(.27f,1-c.fixture*.067f));
            }
            if(dx<.15f && fz>.79f && fz<1.08f){
                *depth=c.fixture;
                if(fabsf(dx-.063f)<.027f && fabsf(fz-.954f)<.025f)return 0x9cdbc8;
                return 0x252e2d;
            }
            if(dx<.245f && fz<.81f){*depth=c.fixture;return 0x49513f;}
            if(!preview && (c.stock==14 || c.stock==15) && fabsf(c.localX)<.088f && fz<.664f){
                float offset=fabsf(c.localX);
                if(fz<.64f || (c.stock==14 && offset<.04f)){
                    *depth=c.fixture;
                    if(c.stock==15)return (offset<.014f && fabsf(fz-.55f)<.052f) ||
                        (offset<.052f && fabsf(fz-.55f)<.014f)?0xeee8cb:0x823225;
                    if(fz>=.64f)return 0xa7753f;
                    return offset<.052f && (fabsf(fz-.52f)<.01f || fabsf(fz-.56f)<.01f ||
                           fabsf(fz-.60f)<.01f)?0x7dd39c:0x404746;
                }
            }
        }
    }
    if(z<0.f||z>1.46f){
        t=rz<0?(0.f-eye)/rz:(1.46f-eye)/rz;
        float u=x+t*c.rx,v=y+t*c.ry;
        if(rz<0){
            ink=0x424947;
            if(fabsf(fabsf(v-2.5f)-1.26f)<.035f)ink=0x827458;
            else if(fabsf(fabsf(v-2.5f)-.96f)<.055f)ink=0x575953;
            if(fabsf(u-floorf(u))<.018f)ink=0x343b3a;
        }else{
            ink=0x283132;
            if(((int)u&1)&&fabsf(u-floorf(u)-.5f)<.11f&&fabsf(v-2.5f)<.52f)ink=emergencyLight7?0x322e23:0xffdb99;
            else if(fabsf(u-floorf(u)-.5f)<.06f)ink=0x626c67;
        }
    }else if(c.side<=2){
        if(!preview && c.side==2 && c.wy>=1.18f && c.wy<1.92f && z>.75f && z<=1.09f){
            int col=(int)((c.wy-1.18f)*(SIGN_W/.74f)),r=(int)((1.09f-z)*(SIGN_H/.34f));
            *depth=t;
            if(air.phase!=AIR_READY || (unsigned)col>=SIGN_W || (unsigned)r>=SIGN_H)return 0x101b20;
            if(guideLight7==3 && r<2)return cabinAccent6;
            return signColor(ST_FACES,cabinSign[ST_FACES][r][col]);
        }
        float u=fabsf(c.wy-2.5f);
        float open=c.side==1?AirEntryOpening():AirExitOpening();
        if(preview)open=0;
        if(c.worldOpen&&u<ST_HALF_OPEN && z<open*1.24f){
            /* Continue through the exact visible open portion, then stop at
               the first actual wall, floor or ceiling in the attached maze. */
            t=c.wall+c.worldBeyond;float farZ=eye+t*rz;
            if(farZ<0||farZ>1.46f){t=rz<0?-eye/rz:(1.46f-eye)/rz;ink=rz<0?0x343b37:0x3a3733;}
            else ink=((int)(farZ*15)&1)?0x514b42:0x48433b;
        }else{
            if(u>ST_HALF_OPEN)ink=u<.63f?0x30383a:0x535e5c;
            else if(z>1.23f)ink=0x283235;
            else ink=((int)((z-open*1.25f)*43)&1)?0x414b48:0x4b5652;
            if(u<ST_HALF_OPEN && fabsf(z-open*1.25f-.70f)<.069f)ink=0xa7753f;
            if(u>.54f&&u<.68f&&z>.76f&&z<1.10f)ink=0xe4ab5f;
        }
    }else{
        float u=c.wx-floorf(c.wx);ink=0x434f50;
        if(u<.03f||u>.97f)ink=0x282e30;
        if(z>1.24f&&z<1.30f)ink=c.side==3?0x626b68:0xa7753f;
        if(z>.14f&&z<.22f)ink=0x242c2d;
        if(c.side==3&&c.wx>2.1f&&c.wx<4.9f&&z>.42f&&z<1.f)ink=0x1e3032;
    }
    *depth=t;return ArtScale(ink,fmaxf(.22f,fminf(1.f,1.07f-t*.086f)));
}
static SpriteBox cabinProject6(float x,float y,float z,float halfH){
    return ProjectSprite(posX+x-air.x,posY+y-air.y,z,halfH);
}
static void cabinDisc6(float x,float y,float z,float radius,unsigned ink){
    SpriteBox b=cabinProject6(x,y,z,radius);
    if(!b.ok)return;
    int r=(int)fminf(12,fmaxf(1,renderH*radius/b.ty)),cx=b.centerX,cy=b.baseY-r;
    for(int yy=cy-r;yy<=cy+r;yy++)for(int xx=cx-r;xx<=cx+r;xx++){
        if(xx<0||xx>=renderW||yy<0||yy>=renderH||b.ty>=zBuffer[xx]||
           (xx-cx)*(xx-cx)+(yy-cy)*(yy-cy)>r*r)continue;
        pixels[(size_t)yy*renderW+xx]=ink;
    }
}
static void cabinProp6(int sprite,float x,float y,float z,float halfH){
    SpriteBox b=cabinProject6(x,y,z,halfH);
    if(!b.ok||b.ty<.25f)return;
    int size=b.height;
    if(size<2)return;
    DrawSprite(sprite,b.centerX-size/2,b.baseY-size,size,size,.94f,1,1,b.ty);
}
static void cabinRing6(float x,float y,float radius,unsigned ink,int dashed){
    if(!CabinP6DrawPoint(x,y)||!isfinite(radius)||radius<.025f)return;
    for(int i=0;i<64;i++){
        if(dashed&&i%8<2)continue;
        float a=i*6.2831853f/64,wx=x+cosf(a)*radius,wy=y+sinf(a)*radius;
        if(!CabinP6DrawPoint(wx,wy))continue;
        SpriteBox b=cabinProject6(wx,wy,.025f,.018f);
        if(!b.ok||b.ty<.18f||b.centerX<0||b.centerX>=renderW||
           b.ty>=zBuffer[b.centerX])continue;
        int size=(int)RenderProjectionScale(b.ty)/100+1;if(size>3)size=3;
        for(int dy=0;dy<size;dy++)for(int dx=0;dx<size;dx++)
            PutPixelBlend(b.centerX+dx,b.baseY+dy,ink,.82f);
    }
}
static void cabinEffectsPortable6(int smokePass){
    if(!smokePass){
        for(int i=0;i<MAX_SHOTS;i++){
            float x,y,z;int item;
            if(!AirP6ProjectileAt(i,&x,&y,&z,&item,NULL)||!CabinP6FlightValid(item,x,y,z))continue;
            if(item>=TOOL_FIRST_ITEM)cabinProp6(SPR_TOOL_BASE+item-TOOL_FIRST_ITEM,x,y,z,.082f);
            else if(item==5||item==6)cabinProp6(item==5?SPR_DECOY_FOLDED:SPR_PHASE_PROJECTILE,x,y,z,.082f);
            else cabinDisc6(x,y,z,item==1?.035f:.045f,item==1?0xc0b9a8:CabinP6EffectInk(item));
        }
    }
    for(int i=0;i<AIR_P6_EFFECT_LIMIT;i++){
        float x,y,r,ttl;int item;
        if(!AirP6EffectAt(i,&item,&x,&y,&r,&ttl)||(unsigned)item>=16||
           !CabinP6DrawPoint(x,y)||!(ttl>0)||!isfinite(r))continue;
        if(smokePass){
            if(item!=2||r<=.025f)continue;
            /* Existing cached silhouettes, mapped into the same legal local
               frame. Render after actor sprites for smoke's soft obscuration. */
            float scale=fminf(.75f,fmaxf(.16f,.42f*r));
            SmokeCloud c={x,y,ttl,1};float opacity=.58f*SmokeCloudDensity(&c);
            for(int j=0;j<3;j++){
                float a=j*2.0943951f,xx=x+cosf(a)*scale*.56f,yy=y+sinf(a)*scale*.56f;
                if(CabinP6DrawPoint(xx,yy))
                    DrawSmokePuff(posX+xx-air.x,posY+yy-air.y,.15f+j*.17f,scale,opacity,j);
            }
            continue;
        }
        int webRevealed=item==14&&AirP6EffectRevealAt(x,y,14);
        if(item==14&&!webRevealed&&Dist2(air.x,air.y,x,y)>2.2f*2.2f)continue;
        unsigned ink=item==14?(webRevealed?0xe8f4fa:0x9ca9bd):CabinP6EffectInk(item);
        if(r>.025f)cabinRing6(x,y,r,ink,!webRevealed);
        if(r>.35f&&item!=5)cabinRing6(x,y,.14f,ink,0);
        if(item==5)cabinProp6(r>.025f?SPR_DECOY_ARMED:SPR_DECOY_FOLDED,x,y,.025f,.24f);
        else if(item==7)cabinProp6(SPR_TOOL_BASE+TOOL_ACOUSTIC,x,y,.018f,.15f);
        else if(item==14){
            /* Six visible web strands; point sampling never crosses a wall. */
            for(int strand=0;strand<6;strand++)for(int k=1;k<=5;k++){
                float a=strand*1.04719755f,radius=fminf(r,.30f)*k/5;
                float wx=x+cosf(a)*radius,wy=y+sinf(a)*radius;
                if(CabinP6DrawPoint(wx,wy))cabinDisc6(wx,wy,.025f,.009f,ink);
            }
        }else if(item!=2&&item!=6)cabinDisc6(x,y,.06f,item==15?.10f:.045f,ink);
    }
    if(smokePass)return;
    float x,y,dx,dy,ttl;int role;
    if(AirP6RoleAt(&role,&x,&y,&dx,&dy,&ttl)&&ttl>0&&CabinP6DrawPoint(x,y)){
        if(role==1)cabinProp6(SPR_ABILITY_FIELD,x,y,.015f,.39f);
        else if(role==2)cabinProp6(SPR_ABILITY_DOUBLE,x,y,.015f,.48f);
    }
    if(AirP6PhaseAt(&x,&y)&&CabinP6DrawPoint(x,y))cabinProp6(SPR_PROP_PHASE,x,y,.015f,.16f);
}
static void RenderCabinPortable6(void){
    cabinAccent6=UiThemeColor(0);cabinFocus6=AirStationFace();
    emergencyLight7=StationFlicker7()<1.f;
    guideLight7=StationGuide7();
    if(guideLight7==2)cabinFocus6=ST_BENCH;
    if(air.phase==AIR_READY){prepareCabinSigns();prepareForecast7();}
    float ax=air.x,ay=air.y;
    for(int col=0;col<renderW;col++){
        float sx=2.f*(col+.5f)/renderW-1.f;
        CabinColumn6 c=cabinColumn6(ax,ay,dirX+planeX*sx,dirY+planeY*sx);
        zBuffer[col]=c.wall;
        for(int row=0;row<renderH;row++){
            float rz=(renderH*.5f+horizon-row-.5f)/renderH,depth;
            pixels[(size_t)row*renderW+col]=cabinPixel6(c,ax,ay,.704f,rz,0,&depth);
            if(row==renderH/2 && depth<zBuffer[col])zBuffer[col]=depth;
        }
    }
    if(air.phase==AIR_READY){
        for(int i=0;i<4;i++){
            int item=CounterItem(i);
            if(item<0 || item>=14)continue;
            int sprite=item==6?SPR_PHASE_PROJECTILE:item>=TOOL_FIRST_ITEM?
                       SPR_TOOL_BASE+item-TOOL_FIRST_ITEM:SPR_ITEM_FLARE+item;
            cabinProp6(sprite,StationTrayX(i),StationTrayY(CounterDrawer(i))-.11f,.475f,.092f);
        }
    }
    /* Read only the local region's actual flights and active tactical state. */
    cabinEffectsPortable6(0);
    /* Painter sort local followers by projected depth, then reuse the
       native sprite silhouettes and conservative wall-depth occlusion. */
    SpriteBox boxes[10];int ids[10],n=0;
    for(int i=0;i<AirP6ThreatSlots();i++){
        float x,y;if(!AirFollowerAt(i,&x,&y))continue;
        SpriteBox b=ProjectSprite(posX+x-ax,posY+y-ay,0,.94f);
        if(!b.ok)continue;
        int j=n++;while(j>0&&boxes[j-1].ty<b.ty){boxes[j]=boxes[j-1];ids[j]=ids[j-1];--j;}
        boxes[j]=b;ids[j]=i;
    }
    static const int sprites[]={SPR_MON_HUNTER,SPR_MON_HUNTER2,SPR_MON_HUNTER3,SPR_MON_LIGHT,SPR_MON_LIGHT,
        SPR_MON_WARDEN_CHASE,SPR_MON_SPIDER,SPR_MON_SHADE,SPR_MON_LEECH,SPR_MON_PARASITE};
    for(int j=0;j<n;j++){
        SpriteBox b=boxes[j];int i=ids[j],height=b.height,width=b.width;
        SpritePose pose={0};DrawSpriteCreature(sprites[i],b.centerX-width/2,b.baseY-height,width,height,.82f,1,1,b.ty,
            0x9cc5da,AirFollowerStunned(i)?.4f:0,&pose);
        float x,y;
        if(AirP6EchoActor(i)&&AirFollowerAt(i,&x,&y)){
            cabinRing6(x,y,.24f,0x76d4d8,0);
            cabinDisc6(x,y,1.17f,.036f,0x76d4d8);
        }
    }
    cabinEffectsPortable6(1);
}

static unsigned CabinPreviewPixel6(float side,float z,float lateralRate,float verticalRate){
    float y=2.5f+side,depth;
    CabinColumn6 c=cabinColumn6(1.015f,y,1.f,lateralRate);
    return cabinPixel6(c,1.015f,y,z,verticalRate,1,&depth);
}
