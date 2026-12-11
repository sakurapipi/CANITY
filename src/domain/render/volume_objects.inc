static const unsigned lamps3[]={0xf8ae50,0x72c8c6,0xf85646,0x8bc6df,0xbfa3ef,0xe9be58,0xd35245};
static void case3(float x,float y,float z,int open,int locked,unsigned accent){
    block3(x,y,z+.174f,.50f,.374f,.33f,0x614332);
    for(int j=-1;j<=1;j+=2){
        for(int k=-1;k<=1;k+=2)block3(x+j*.23f,y+k*.176f,z+.18f,.041f,.042f,.355f,0x96968a);
        block3(x,y+j*.192f,z+.195f,.26f,.018f,.053f,0x241e1a);
        slab3(v3(x,y+j*.205f,z+.21f),locked?.095f:.154f,.014f,locked?.105f:.017f,
             locked?0xf1a73f:open?0x353232:accent,open?VOL_SOLID:VOL_LAMP);
        if(locked)block3(x,y+j*.22f,z+.206f,.019f,.021f,.037f,0x39271e);
    }
    block3(x,y,z+.342f,.42f,.33f,.021f,0x171413);
    block3(x,y+(open?.176f:0),z+(open?.467f:.371f),.53f,open?.052f:.416f,open?.264f:.069f,open?0x4a3727:0x926643);
    if(!open)for(int s=-1;s<=1;s+=2)block3(x+s*.16f,y,z+.378f,.038f,.42f,.078f,0x4a4642);
}
static void device3(float x,float y,float h,int kind,unsigned accent){
    int shape=kind%7;
    block3(x,y,.068f,.485f,.414f,.13f,0x343338);
    block3(x,y,.4f*h,.39f,.31f,h*.65f,0x55595a);
    for(int j=-1;j<=1;j+=2){
        block3(x+j*.19f,y,h*.54f,.06f,.37f,h*.9f,0x342a29);
        block3(x,y+j*.169f,h*.57f,.31f,.028f,h*.29f,0x171c1e);
        for(int i=0;i<4;i++)slab3(v3(x-.1f+.063f*i,y+j*.197f,h*.56f),.036f,.021f,.063f,
            i==shape%4?accent:0x696969,i==shape%4?VOL_LAMP:VOL_SOLID);
    }
    if(shape==6){
        bulb3(v3(x,y,h*.91f),.173f,.142f,.184f+.019f*sinf(clock3*3),0x732322,VOL_WET);
        for(int i=0;i<5;i++)limb3(v3(x,y,h),v3(x+.16f*cosf(i*1.26f),y+.15f*sinf(i*1.26f),h*1.16f),.023f,.013f,0x8e423e);
    }else if(shape==4){
        limb3(v3(x,y,h*.74f),v3(x,y,h),.04f,.146f,0x746591);
        bar3(v3(x,y,h),v3(x,y,h*1.26f),.146f,0,accent,VOL_LAMP,6);
    }else if(shape==1||shape==3){
        block3(x,y,h*.86f,.341f,.221f,h*.29f,0x332f2a);
        for(int j=-1;j<=1;j+=2)slab3(v3(x,y+j*.112f,h*.86f),.275f,.012f,h*.19f,accent,VOL_LAMP);
    }else{
        limb3(v3(x,y,h*.6f),v3(x,y,h),.143f,.119f,0x3e4d56);
        for(int i=0;i<3+shape;i++){
            float z=h*(.72f+.32f*i/(3+shape));
            bar3(v3(x,y,z),v3(x,y,z+.02f),.15f,.15f,i%2?accent:0x73746d,i%2?VOL_LAMP:VOL_SOLID,10);
        }
    }
}
static void gate3(float x,float y,float gap,int exitGate,unsigned tint){
    float h=exitGate?1.32f:1.06f;
    int horizontal=Blocked(x,y+.65f)||Blocked(x,y-.65f);
    for(int k=-1;k<=1;k+=2){
        float t=k*(.173f+gap*.199f);
        block3(x+(horizontal?t:0),y+(horizontal?0:t),h*.46f,horizontal?.339f:.102f,horizontal?.102f:.339f,h*.92f,0x37393a);
        for(int j=0;j<5;j++)
            block3(x+(horizontal?t:0),y+(horizontal?0:t),h*(.18f+j*.143f),horizontal?.312f:.128f,horizontal?.128f:.312f,.04f,0x5b5244);
        block3(x+(horizontal?.384f*k:0),y+(horizontal?0:.384f*k),h*.5f,.082f,.084f,h,0x70533f);
    }
    block3(x,y,h-.046f,horizontal?.87f:.193f,horizontal?.193f:.87f,.104f,0x191e22);
    slab3(v3(x,y,h-.045f),horizontal?.49f:.21f,horizontal?.21f:.49f,.046f,tint,VOL_LAMP);
    if(exitGate&&gap>0&&!storyMaterialActive){
        for(int j=-1;j<=1;j++)bar3(v3(x+j*.036f,y,h),v3(x+j*.036f,y,1.46f),.013f,.006f,tint,VOL_LAMP,6);
    }
    VolumeGround(x,y,.56f,tint,1);
}
static void room3(RoomProp *p){
    int k=p->kind;
    float x=p->x,y=p->y,h=fmaxf(.36f,fminf(1.15f,p->height*1.22f));
    unsigned accent=lamps3[SceneMaterialAt((int)x,(int)y)];
    if(RoomPropIsControl(k)&&((k-ROOMPROP_CONTROL_FIRST)/2==HATCH_BRICK))return;
    if(k==ROOMPROP_SHELF){
        for(int s=-1;s<=1;s+=2)for(int t=-1;t<=1;t+=2)
            block3(x+s*.29f,y+t*.128f,h*.5f,.032f,.032f,h,0x695548);
        for(int j=0;j<4;j++){
            block3(x,y,h*(.04f+.31f*j),.62f,.306f,.038f,0x574639);
            if(j<3&&p->searchLeft>j)for(int s=0;s<3;s++)
                block3(x-.17f+s*.16f,y,h*(.18f+.31f*j),.12f,.18f,.19f*h,s==1?0x6e614b:0x846348);
        }
    }else if(k==ROOMPROP_CRATES){
        case3(x,y,0,!p->searchLeft,0,accent);
        if(p->searchLeft>1)case3(x+.042f,y,.42f,0,0,accent);
    }else{
        int type=RoomPropIsLandmark(k)?k-ROOMPROP_LANDMARK_FIRST:k>=3&&k<=9?k-3:k;
        if(RoomPropIsControl(k))accent=p->searched?0x93e396:0xedb657;
        if(RoomPropIsLandmark(k)&&RoomThemeVisualStage()==1)VolumeGround(x,y,.39f,accent,1);
        device3(x,y,h,type,accent);
    }
}
/* Each chapter has four distinct, non-interactive mounts. Keep their
   existing positions so guide paths and interaction ranges stay untouched. */
static void story3(StoryDecoration d){
    float x=d.x,y=d.y,h=d.height;
    unsigned frame=0x454448,edge=0x99846e;
    unsigned accent=d.model<4?0xfaac55:d.model<8?0xbb93eb:0xf38149;
    block3(x,y,.047f,.44f,.34f,.088f,frame);
    switch(d.model){
    case 0:case 2:case 4:case 5:
        for(int s=-1;s<=1;s+=2)block3(x+s*.192f,y,h*.50f,.038f,.13f,h,edge);
        block3(x,y,h*.72f,.39f,.087f,.5f*h,frame);
        for(int s=-1;s<=1;s+=2){
            float v=y+s*.05f;
            if(d.model==0){
                for(int j=-1;j<=1;j++){
                    float u=x+j*.119f;
                    limb3(v3(u,v,h*.78f),v3(u,v+s*.044f,h*.78f),.036f,.028f,0xccc8b5);
                    limb3(v3(u,v+s*.044f,h*.78f),v3(u,v+s*.123f,h*.57f),.017f,.013f,0x9d3e27);
                }
            }else if(d.model==5){
                for(int j=0;j<6;j++)for(int k=0;k<4;k++)
                    block3(x-.127f+.084f*k,v,h*(.525f+.073f*j),.077f,.054f,.053f,(j+k)%4?0x685273:edge);
            }else{
                slab3(v3(x,v,h*.74f),.336f,.018f,.365f*h,d.model==2?0x677e80:0x8953af,VOL_LAMP);
                for(int j=0;j<5;j++)block3(x-.014f*j,v+s*.013f,h*(.63f+.052f*j),.263f-.023f*j,.011f,.01f,0xc0c2bb);
            }
        }
        break;
    case 1:case 3:case 7:case 10:case 11:{
        int count=d.model==1?2:1;
        for(int j=0;j<count;j++){
            float u=x+(count==2?(j?-.115f:.115f):0),r=count==2?.098f:d.model==10?.074f:.147f;
            bar3(v3(u,y,.07f),v3(u,y,h),r,r,d.model==7?0x573165:frame,VOL_SOLID,12);
            int rings=d.model==1?10:d.model==3?6:3;
            for(int q=0;q<rings;q++){
                float z=h*(.23f+q*.65f/rings);
                bar3(v3(u,y,z),v3(u,y,z+.029f),r+.015f,r+.015f,d.model==1?0xab5a2c:edge,VOL_SOLID,12);
            }
            bar3(v3(u,y,.86f*h),v3(u,y,.951f*h),r+.015f,r+.015f,accent,VOL_LAMP,12);
            if(d.model==7||d.model==10)for(int q=0;q<6;q++){
                float a=q*tau3/6;
                block3(u+cosf(a)*(r+.022f),y+sinf(a)*(r+.022f),h*.51f,.021f,.021f,h,edge);
            }
            if(d.model==10)glow3(v3(x,y,h),.081f,accent);
        }
        break;}
    case 6:case 9:
        block3(x,y,.36f*h,.36f,.14f,.64f*h,frame);
        for(int s=-1;s<=1;s+=2){
            int n=d.model==6?2:1;
            for(int j=0;j<n;j++){
                float u=x+(n==2?(j?.114f:-.114f):0),r=n==2?.102f:.176f;
                V3 p=v3(u,y+s*.103f,h*.72f);
                bar3(p,plus3(p,v3(0,s*.034f,0)),r,r,n==1?0x822b20:edge,VOL_SOLID,12);
                for(int a=0;a<5;a++){
                    V3 start=plus3(p,v3(0,s*.041f,0));
                    limb3(start,plus3(start,v3(r*cosf(a*tau3/5),0,r*sinf(a*tau3/5))),.014f,.009f,frame);
                }
            }
        }
        break;
    case 8:
        for(int s=-1;s<=1;s+=2)for(int j=-1;j<=1;j+=2)
            limb3(v3(x+.208f*s,y+.176f*j,0),v3(x+.208f*s,y,h*.78f),.026f,.033f,edge);
        block3(x,y,h*.73f,.63f,.069f,.159f,frame);
        for(int j=-3;j<=3;j++)limb3(v3(x+j*.082f-.037f,y,h*.65f),v3(x+j*.082f+.037f,y,h*.81f),.046f,.046f,accent);
        break;
    }
}
static void shelter3(float x,float y,int theme){
    static const unsigned material[]={0x624738,0x444e52,0x56292a,0x607672,0x567181,0x524339,0x5b2124};
    unsigned c=material[theme];
    if(theme==5||theme==6){
        bar3(v3(x,y,.016f),v3(x,y,.87f),.231f,.248f,c,VOL_SOLID,12);
        for(int j=0;j<5;j++){
            V3 a=v3(x,y,.121f+j*.17f);
            bar3(a,plus3(a,v3(0,0,.03f)),.254f,.254f,theme==6?0x965851:0x878374,VOL_SOLID,12);
        }
        if(theme==5)for(int s=-1;s<=1;s+=2)limb3(v3(x+s*.267f,y,.04f),v3(x+s*.267f,y,.79f),.035f,.031f,0x9c6a48);
    }else{
        block3(x,y,.465f,.487f,.395f,.93f,c);
        for(int s=-1;s<=1;s+=2){
            block3(x+s*.245f,y,.474f,.043f,.427f,.95f,0x423935);
            for(int k=-3;k<=3;k++)
                block3(x+k*.059f,y+s*.203f,.44f,.027f,.027f,.79f,theme==3?0x839788:0x342e2d);
            if(theme==3){
                block3(x,y+s*.225f,.61f,.173f,.021f,.052f,0x9b3337);
                block3(x,y+s*.225f,.61f,.052f,.021f,.173f,0x9b3337);
            }
            if(theme==2)limb3(v3(x+.24f*s,y,.94f),v3(x,y,1.088f),.081f,.069f,c);
            if(theme==4)bar3(v3(x,y,.64f),v3(x,y+s*.23f,.64f),.131f,.107f,0x76a6bc,VOL_WET,12);
        }
    }
    for(int s=-1;s<=1;s+=2)slab3(v3(x,y+s*.257f,.813f),.159f,.022f,.025f,0x52a190,VOL_LAMP);
}
static void scenery3(void){
    SpriteDrawEntry list[MAX_SPRITES];
    StoryDecoration story[STORY_DRAW_COUNT];
    int n=CollectStoryVisuals(list,0,story);
    n=CollectSpriteScenery(list,n);
    for(int i=0;i<n;i++){
        if(list[i].d2>196)continue;
        int k=list[i].idx;
        switch(list[i].kind){
        case 0:{
            Container *c=&containers[k];
            if(c->mimicHost)break;
            unsigned tint=levelEvent==EV_SUPPLY&&c->content==EVENT_CACHE_CONTENT?0x68efaf:lamps3[SceneMaterialAt((int)c->x,(int)c->y)];
            case3(c->x,c->y,0,c->searched,c->locked&&!c->searched,tint);
            break;}
        case 12:{
            if(hiddenIn==k)break;
            float x=hideSpots[k].x,y=hideSpots[k].y;
            shelter3(x,y,SceneMaterialAt((int)x,(int)y));
            break;}
        case 15:{
            Mimic *m=&mimics[k];
            if(m->state!=MIM_ANGRY)case3(m->x,m->y,.006f*(1+sinf(m->breathPh)),0,m->containerIdx>=0&&m->containerIdx<containerCount&&containers[m->containerIdx].locked,lamps3[SceneMaterialAt((int)m->x,(int)m->y)]);
            break;}
        case 16:room3(&roomProps[k]);break;
        case 17:gate3(hatches[k].x,hatches[k].y,HatchOpen01(k),0,HatchLampRGB(hatches[k].themeId));break;
        case STORY_DRAW_ENTRY:story3(story[k]);break;
        }
    }
    if(breaker.active&&near3(breaker.x,breaker.y,16))
        device3(breaker.x,breaker.y,.94f,1,breakerOpen?0x53dcad:0xff6a32);
    if(near3(exitX,exitY,16)&&Dist2(posX,posY,exitX,exitY)>.20f){
        int open=breakerOpen&&ProtocolExitReady();
        gate3(exitX,exitY,open,1,open?0x65ffac:0xdf5040);
    }
    if(safeRoom.active){
        VolumeGround(safeRoom.x,safeRoom.y,.77f,0x72dbc4,1);
        if(Dist2(posX,posY,safeRoom.x,safeRoom.y)>=1.69f){
            VolumeBeacon(safeRoom.x,safeRoom.y);
            glow3(v3(safeRoom.x,safeRoom.y,.31f),.08f,0x60f2ba);
        }
    }
    for(int k=0;k<PROTOCOL_DEVICE_COUNT;k++){
        float x,y;
        int state=k==3?ProtocolAbilityMarker(&x,&y):ProtocolProp(k,&x,&y);
        if(!state||!near3(x,y,15))continue;
        if(k==PROTOCOL_TRACE)VolumeGround(x,y,.54f,0x65cdee,0);
        else device3(x,y,.89f,protocolRun.story+k,state==2?0x75deb2:0xf3a24f);
    }
    float x,y,value;
    int trial=ProtocolTrialVisual(&x,&y,&value);
    if(trial)device3(x,y,.92f,trial,0x75bbed);
    if(TacticalJammerEffect(&x,&y)>0)VolumeGround(x,y,.64f,0x98beef,1);
    if(phasePlaced)VolumeBeacon(phaseX,phaseY);
    EvolutionDrawWorld();TacticalDrawWorld();
}
