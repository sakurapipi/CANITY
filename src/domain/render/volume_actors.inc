/* C3V1 is an embedded, bounded little-endian Blender export. Coordinates
   are joint-local. Keep source positions immutable, even across multiple actors. */
typedef struct { uint16_t a,b,c,pad; uint32_t color; } VolFace;
typedef struct { unsigned bone,nv,nf,pad;V3 pivot; } VolPart;
typedef struct { const VolPart *part;const V3 *p;const VolFace *faces; } VolPiece;
static VolPiece figures[40][10];
static int loaded3;
static int load3(void){
    if(loaded3)return loaded3>0;
    loaded3=-1;
    HRSRC id=FindResourceA(NULL,MAKEINTRESOURCEA(253),MAKEINTRESOURCEA(10));
    if(!id)return 0;
    DWORD length=SizeofResource(NULL,id);
    const unsigned char *src=LockResource(LoadResource(NULL,id));
    if(!src||length<4||memcmp(src,"C3V1",4))return 0;
    size_t at=4;
    for(int j=0;j<40;j++){
        if(at+8>length)return 0;
        unsigned head[2];memcpy(head,src+at,8);at+=8;
        if(head[0]!=(unsigned)j||head[1]>10||!head[1])return 0;
        for(unsigned i=0;i<head[1];i++){
            if(at+sizeof(VolPart)>length)return 0;
            const VolPart *part=(const VolPart*)(src+at);
            at+=sizeof *part;
            if(part->bone>=10||part->nv>4096||part->nf>8192)return 0;
            VolPiece *piece=&figures[j][part->bone];
            piece->part=part;piece->p=(const V3*)(src+at);at+=part->nv*sizeof(V3);
            if(at>length)return 0;
            piece->faces=(const VolFace*)(src+at);at+=part->nf*sizeof(VolFace);
            if(at>length)return 0;
            for(unsigned k=0;k<part->nf;k++){
                VolFace f=piece->faces[k];
                if(f.a>=part->nv||f.b>=part->nv||f.c>=part->nv)return 0;
            }
        }
    }
    if(at!=length)return 0;
    loaded3=1;return 1;
}
static V3 pitch3(V3 a,float theta){
    float c=cosf(theta),s=sinf(theta);
    return v3(a.x*c+a.z*s,a.y,a.z*c-a.x*s);
}
/* Blender X is forward. Loom's first leg on either flank is joint 2 or 6.
 * Rotate the real geometry above its planted feet; no screen icon or new hitbox. */
static float spiderRoll3(int bone,float lift){
    return bone==2?lift*1.07f:bone==6?-lift*1.07f:0;
}
/* Keep the closed host indistinguishable from the real loot. Attach
   the reveal to the existing lower hull, hinge and stride, never the camera. */
static void mimicForm7(V3 origin,float c,float s,float size,int type,float cycle,float jaw,float strike){
    const unsigned bone=0xd5be91,iron=0x8b745c,flesh=0x793337;
#define MP7(X,Y,Z) plus3(origin,times3(v3((X)*c-(Y)*s,(X)*s+(Y)*c,(Z)),size))
    float snap=.5f+.5f*sinf(cycle),lift=fmaxf(0,-sinf(jaw));
    if(type==1){
        /* Hinged trap: two extra crescent jaws scissor towards the tongue. */
        for(int side=-1;side<=1;side+=2){
            float a=side*.21f;
            V3 last=MP7(-.08f,a,.28f);
            for(int k=0;k<=6;k++){
                float p=k*.166667f,x=.12f+.22f*p,y=a*(1-p*p*.72f);
                float z=.30f+.22f*p*(.48f+lift);
                V3 next=MP7(x,y,z);
                bar3(last,next,.021f,.016f,iron,VOL_SOLID,7);
                bar3(next,MP7(x+.009f,y*.95f,z-.048f-.018f*(k&1)),.014f,.001f,bone,VOL_FLESH,6);
                last=next;
            }
        }
        bar3(MP7(.12f,0,.31f),MP7(.34f+strike*.09f,.024f*sinf(cycle),.248f+.046f*snap),.048f,.008f,flesh,VOL_FLESH,8);
    }else if(type==2){
        /* Signal brood: three tendon-mounted pupils open above the lid. */
        for(int j=-1;j<=1;j++){
            V3 p=MP7(-.135f,.145f*j,.38f);
            for(int k=1;k<=5;k++){
                float t=.2f*k;
                V3 end=MP7(-.135f+.165f*t*t,.145f*j+t*(.072f*j+.021f*sinf(cycle+t+j)),
                    .38f+t*(.38f-.078f*abs(j)+.032f*sinf(cycle+j)));
                bar3(p,end,.028f-.012f*t,.026f-.012f*t,flesh,VOL_FLESH,7);
                p=end;
            }
            bulb3(p,.049f,.045f,.047f,0xb4a787,VOL_FLESH);
            V3 eye=plus3(p,v3(.039f*c,.039f*s,.004f));
            bulb3(eye,.019f,.019f,.021f,0xed7935,VOL_LAMP);
            bulb3(plus3(eye,v3(.015f*c,.015f*s,0)),.007f,.007f,.016f,0x171310,VOL_SOLID);
        }
    }else if(type==3){
        /* Grave crab: plated knuckles, jointed forelimbs and hooked toes. */
        for(int j=-1;j<=1;j+=2)for(int k=-1;k<=1;k+=2){
            float swing=sinf(cycle+j*k*1.55f),step=fmaxf(0,swing);
            V3 elbow=MP7(.22f*k,.307f*j,.32f+.047f*swing);
            V3 wrist=MP7(.265f*k+.046f*swing,.356f*j,.091f+.059f*step);
            bar3(MP7(.092f*k,.169f*j,.25f),elbow,.057f,.035f,0x60463d,VOL_FLESH,8);
            bulb3(elbow,.043f,.043f,.045f,iron,VOL_SOLID);
            bar3(elbow,wrist,.032f,.018f,0x402d2a,VOL_FLESH,7);
            bar3(wrist,MP7(.30f*k+.04f*swing,.307f*j,.011f+.059f*step),.024f,.002f,bone,VOL_FLESH,6);
        }
    }
#undef MP7
}
static void actor3(int model,int slot,float x,float y,float yaw,float phase,float speed,float scale,int stun){
    if(!near3(x,y,16))return;
    if(slot>=0&&slot<EVO_ACTORS)ArtGaitSample(slot,x,y,&yaw,&phase,&speed);
    if(stun)speed=0;
    float warning=slot>=0&&slot<EVO_ACTORS?fminf(1,evolution.actors[slot].signal):0;
    float webLift=(model==7 && slot==EVO_SPIDER)?SpiderForelegLift():0;
    /* The gait tracker wraps at 2*pi/3. Complete a full alternating step
     * before it wraps rather than snapping both knees from one side. */
    float cycle=slot>=0?phase*3:phase;
    float breath=sinf(clock3*2.5f+x),walk=sinf(cycle)*speed;
    float side=cosf(yaw),front=sinf(yaw);
    V3 base=v3(x,y,.009f+.006f*breath+.018f*fabsf(walk));
    if(model>=7)base.z+=.018f;
    shadow3(x,y,scale*(model<7?.213f:.26f));
    int tier=CurrentRunThreatTier(),figure=model+10*tier;
    int morph=model==9 && slot>=EVO_MIMIC?
        (int)(((unsigned)roomSeedUsed*2654435761u>>15)+(unsigned)currentLevel+(unsigned)(slot-EVO_MIMIC))%4:0;
    float hinge7=0;
    /* Let listeners cock an ear and light hunters search with the head,
       never rotating the torso off its locomotion axis. Drop the secondary
       motion as the actual attack tell takes over. */
    float attention=stun?0:(1.f-fminf(1.f,fabsf(speed)))*(1.f-warning);
    float listen=0;
    if(model<3)listen=attention*(.065f+.009f*tier)*sinf(clock3*1.83f+model*2.2f);
    if(model==3)listen=attention*.052f*sinf(clock3*1.23f+1.7f);
    unsigned alertColor=ThreatTierColor(tier);
    unsigned packColor=CollectorHasMoney()?0xd8a639:0x9f9284;
    int warningLight=(model==6&&WardenChasing())||(model==5&&(ScavengerWarnT()>0||ScavengerRifling()));
    static V3 transformed[4096];
    for(int i=0;i<10;i++){
        const VolPiece *mesh=&figures[figure][i];
        const VolPart *p=mesh->part;
        if(!p)continue;
        V3 pivot=p->pivot;
        float bend=0;
        float stride=(i%2?walk:-walk);
        if(model>=7){
            if(i>=2)pivot.z+=.046f*(1-webLift)*speed*fmaxf(0,sinf(cycle+i*3.74f));
            if(i==1)bend=-.34f-.21f*sinf(clock3*5)-warning*.36f;
        }else if(i<=1){
            bend=i==1?.10f*breath+.22f*warning+(stun?.41f:0):.034f*breath;
            pivot.z+=.011f*breath;
        }else{
            int parent=i==4||i==5||i==8||i==9;
            float root=i<6?-.55f*stride:.53f*stride-.17f-.89f*warning;
            /* Keep the affected upper arm and its elbow on one root. */
            if(model<=3 && i>=6 && (i&1))root-=attention*(.051f+.013f*tier);
            bend=root;
            if(parent){
                V3 anchor=figures[figure][i-2].part->pivot;
                pivot=plus3(anchor,pitch3(minus3(pivot,anchor),root));
                bend+=(i<6?.72f*fmaxf(0,stride):-.18f-.19f*breath);
            }
        }
        if(morph && i==1){
            if(morph==1)bend-=.19f*fmaxf(0,sinf(cycle));
            if(morph==2)bend*=.72f;
            hinge7=bend;
        }
        float cb=cosf(bend),sb=sinf(bend);
        float roll=spiderRoll3(i,webLift),cr=1,sr=0;
        if(i==1 && model<=3)roll=listen;
        if(roll!=0){cr=cosf(roll);sr=sinf(roll);}
        for(unsigned n=0;n<p->nv;n++){
            V3 a=mesh->p[n];
            if(roll!=0)a=v3(a.x,a.y*cr-a.z*sr,a.y*sr+a.z*cr);
            V3 q=plus3(pivot,v3(cb*a.x+sb*a.z,a.y,cb*a.z-sb*a.x));
            transformed[n]=plus3(base,times3(v3(q.x*side-q.y*front,q.x*front+q.y*side,q.z),scale));
        }
        /* load3 bounds each part at 8192 faces, below the initial buffer
           and each growth increment. Reserve once per part, not per face. */
        /* Localized patina on the hanging forearm and jaw. Retain original
           face segmentation, warning lenses and threat-tier swatches. */
        int patina=model<=3 && (i==9 || i==1) ? (i==9?8:4)+tier*2 : 0;
        unsigned stain=model==3?0x626853u:0x733e36u;
        if(!reserve3(3*(int)p->nf))return;
        for(unsigned n=0;n<p->nf;n++){
            VolFace f=mesh->faces[n];
            unsigned tag=f.color>>24,rgb=f.color&0xffffff;
            if(!tag && patina && (rgb&0xe0e0e0u))rgb=mixPaint3(rgb,stain,patina);
            if(morph && !tag && i<2)rgb=mixPaint3(rgb,morph==1?0x79462c:morph==2?0x3f5744:0x443a53,24);
            if(tag==2)rgb=alertColor;
            if(tag==3)rgb=packColor;
            if(tag==1&&warningLight)rgb=0xff2720;
            if(stun)rgb=((rgb&0xfefefe)>>1)+0x676e76;
            {
                int mat=tag==1||tag==2?VOL_LAMP:VOL_FLESH;
                verts[vertCount++]=(VolVertex){transformed[f.a],0,0,rgb,mat};
                verts[vertCount++]=(VolVertex){transformed[f.b],0,0,rgb,mat};
                verts[vertCount++]=(VolVertex){transformed[f.c],0,0,rgb,mat};
            }
        }
    }
    if(morph)mimicForm7(base,side,front,scale,morph,stun?0:cycle,hinge7,warning);
}
/* Actors without an AI yaw get a world-stable initial orientation. Their
 * per-actor gait subsequently follows displacement/telegraphs, never the eye. */
static float initialFacing3(int identity,float x,float y){
    unsigned h=(unsigned)roomSeedUsed ^ ((unsigned)identity*2654435761u)
        ^ ((unsigned)(int)floorf(x)*2246822519u) ^ ((unsigned)(int)floorf(y)*3266489917u);
    return (float)((h^(h>>16))&15u)*.39269908f;
}
/* Legacy leeches have no evolution slot. Preserve their last real travel
 * direction even when approached from behind; this creates no spawn path. */
static struct {int valid,seed,level;float x,y,yaw;} leechTrack3[LEECH_MAX];
static float leechFacing3(int i){
    float x=leeches[i].x,y=leeches[i].y;
    float dx=x-leechTrack3[i].x,dy=y-leechTrack3[i].y,d2=dx*dx+dy*dy;
    if(!leechTrack3[i].valid || leechTrack3[i].seed!=roomSeedUsed ||
       leechTrack3[i].level!=currentLevel || d2>1.f){
        leechTrack3[i].yaw=initialFacing3(i+30,x,y);
    }else if(d2>.00000004f)leechTrack3[i].yaw=atan2f(dy,dx);
    leechTrack3[i].valid=1;leechTrack3[i].seed=roomSeedUsed;leechTrack3[i].level=currentLevel;
    leechTrack3[i].x=x;leechTrack3[i].y=y;
    return leechTrack3[i].yaw;
}
static void walkers3(void){
    for(int i=0;i<5;i++){
        Monster *m=i<3?&monHunters[i]:&lightBeasts[i-3];
        if(m->active && !(air.phase<=AIR_SEAL && AirFollowerAt(i,NULL,NULL)))actor3(i<3?i:3,i,m->x,m->y,m->facing,m->walkPhase,m->stun>0?0:m->state==1?1:.35f,
                           i==0&&bossLevel?1.17f:i<3?.94f:1.035f,m->stun>0);
    }
    if(CollectorActive() && !AirFollowerAt(8,NULL,NULL))actor3(4,EVO_COLLECTOR,CollectorX(),CollectorY(),initialFacing3(4,CollectorX(),CollectorY()),clock3,.6f,.88f,0);
    if(ScavengerActive() && !AirFollowerAt(7,NULL,NULL))actor3(5,EVO_SCAV,ScavengerX(),ScavengerY(),initialFacing3(5,ScavengerX(),ScavengerY()),clock3,.75f,1.08f,0);
    if(WardenActive() && !AirFollowerAt(5,NULL,NULL))actor3(6,EVO_WARDEN,WardenX(),WardenY(),WardenRenderHeading(),clock3,.5f,1.09f,0);
    if(SpiderActive() && !AirFollowerAt(6,NULL,NULL))actor3(7,EVO_SPIDER,SpiderX(),SpiderY(),initialFacing3(7,SpiderX(),SpiderY()),clock3,.5f,.87f,0);
    for(int i=0;i<LEECH_MAX;i++){
        if(!leeches[i].active){leechTrack3[i].valid=0;continue;}
        float yaw=leechFacing3(i);
        if(LeechVisible(i))actor3(8,-1,leeches[i].x,leeches[i].y,yaw,clock3,.7f,.57f,0);
    }
    for(int i=0;i<mimicCount;i++)if(mimics[i].state==MIM_ANGRY)
        actor3(9,EVO_MIMIC+i,mimics[i].x,mimics[i].y,initialFacing3(9+i,mimics[i].x,mimics[i].y),clock3,.8f,1,mimics[i].stun>0);
    if(levelEvent==EV_MIRROR)for(int i=0;i<2;i++){
        float x,y;if(EventResidue(i,&x,&y))actor3(0,-1,x,y,initialFacing3(50+i,x,y),clock3,0,.81f,0);
    }
}
