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
static void actor3(int model,int slot,float x,float y,float yaw,float phase,float speed,float scale,int stun){
    if(!near3(x,y,16))return;
    if(slot>=0&&slot<EVO_ACTORS)ArtGaitSample(slot,x,y,&yaw,&phase,&speed);
    if(stun)speed=0;
    float warning=slot>=0&&slot<EVO_ACTORS?fminf(1,evolution.actors[slot].signal):0;
    float breath=sinf(clock3*2.5f+x),walk=sinf(phase)*speed;
    float side=cosf(yaw),front=sinf(yaw);
    V3 base=v3(x,y,.009f+.006f*breath+.018f*fabsf(walk));
    if(model>=7)base.z+=.018f;
    shadow3(x,y,scale*(model<7?.213f:.26f));
    int figure=model+10*CurrentRunThreatTier();
    static V3 transformed[4096];
    for(int i=0;i<10;i++){
        const VolPiece *mesh=&figures[figure][i];
        const VolPart *p=mesh->part;
        if(!p)continue;
        V3 pivot=p->pivot;
        float bend=0;
        float stride=(i%2?walk:-walk);
        if(model>=7){
            if(i>=2)pivot.z+=.046f*fmaxf(0,sinf(clock3*7+i*3.74f));
            if(i==1)bend=-.34f-.21f*sinf(clock3*5)-warning*.36f;
        }else if(i<=1){
            bend=i==1?.10f*breath+.22f*warning+(stun?.41f:0):.034f*breath;
            pivot.z+=.011f*breath;
        }else{
            int parent=i==4||i==5||i==8||i==9;
            float root=i<6?-.55f*stride:.53f*stride-.17f-.89f*warning;
            bend=root;
            if(parent){
                V3 anchor=figures[figure][i-2].part->pivot;
                pivot=plus3(anchor,pitch3(minus3(pivot,anchor),root));
                bend+=(i<6?.72f*fmaxf(0,stride):-.18f-.19f*breath);
            }
        }
        float cb=cosf(bend),sb=sinf(bend);
        for(unsigned n=0;n<p->nv;n++){
            V3 a=mesh->p[n];
            V3 q=plus3(pivot,v3(cb*a.x+sb*a.z,a.y,cb*a.z-sb*a.x));
            transformed[n]=plus3(base,times3(v3(q.x*side-q.y*front,q.x*front+q.y*side,q.z),scale));
        }
        for(unsigned n=0;n<p->nf;n++){
            VolFace f=mesh->faces[n];
            unsigned tag=f.color>>24,rgb=f.color&0xffffff;
            if(tag==2)rgb=ThreatTierColor(CurrentRunThreatTier());
            if(tag==3)rgb=CollectorHasMoney()?0xd8a639:0x9f9284;
            if(tag==1&&((model==6&&WardenChasing())||(model==5&&(ScavengerWarnT()>0||ScavengerRifling()))))rgb=0xff2720;
            if(stun)rgb=((rgb&0xfefefe)>>1)+0x676e76;
            if(vertCount+3>vertCapacity){
                quad3(transformed[f.a],transformed[f.b],transformed[f.c],transformed[f.c],rgb,
                    tag==1||tag==2?VOL_LAMP:VOL_FLESH);
                if(sceneFailed)return;
                vertCount-=3;
            }else{
                int mat=tag==1||tag==2?VOL_LAMP:VOL_FLESH;
                verts[vertCount++]=(VolVertex){transformed[f.a],0,0,rgb,mat};
                verts[vertCount++]=(VolVertex){transformed[f.b],0,0,rgb,mat};
                verts[vertCount++]=(VolVertex){transformed[f.c],0,0,rgb,mat};
            }
        }
    }
}
static float facing3(float x,float y){return atan2f(posY-y,posX-x);}
static void walkers3(void){
    for(int i=0;i<5;i++){
        Monster *m=i<3?&monHunters[i]:&lightBeasts[i-3];
        if(m->active)actor3(i<3?i:3,i,m->x,m->y,m->facing,m->walkPhase,m->stun>0?0:m->state==1?1:.35f,
                           i==0&&bossLevel?1.17f:i<3?.94f:1.035f,m->stun>0);
    }
    if(CollectorActive())actor3(4,EVO_COLLECTOR,CollectorX(),CollectorY(),facing3(CollectorX(),CollectorY()),clock3,.6f,.88f,0);
    if(ScavengerActive())actor3(5,EVO_SCAV,ScavengerX(),ScavengerY(),facing3(ScavengerX(),ScavengerY()),clock3,.75f,1.08f,0);
    if(WardenActive())actor3(6,EVO_WARDEN,WardenX(),WardenY(),WardenRenderHeading(),clock3,.5f,1.09f,0);
    if(SpiderActive())actor3(7,EVO_SPIDER,SpiderX(),SpiderY(),facing3(SpiderX(),SpiderY()),clock3,.5f,.87f,0);
    for(int i=0;i<LEECH_MAX;i++)if(LeechVisible(i))
        actor3(8,-1,leeches[i].x,leeches[i].y,facing3(leeches[i].x,leeches[i].y),clock3,.7f,.57f,0);
    for(int i=0;i<mimicCount;i++)if(mimics[i].state==MIM_ANGRY)
        actor3(9,EVO_MIMIC+i,mimics[i].x,mimics[i].y,facing3(mimics[i].x,mimics[i].y),clock3,.8f,1,mimics[i].stun>0);
    if(levelEvent==EV_MIRROR)for(int i=0;i<2;i++){
        float x,y;if(EventResidue(i,&x,&y))actor3(0,-1,x,y,facing3(x,y),clock3,0,.81f,0);
    }
}
