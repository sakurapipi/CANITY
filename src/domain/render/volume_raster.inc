/* CPU recovery uses the same articulated vertices and lens, with a smaller
   framebuffer, nearest sampling and vertex lighting. Clip before dividing. */
typedef struct {V3 c;float u,v,g;} SoftVert;
static float *depth3;
static unsigned *image3;
enum { SOFT_W=960, SOFT_H=720, TORCH_SIZE=384 };
static float torchDepth[TORCH_SIZE*TORCH_SIZE];
static int sw3,sh3,torchPass;
static unsigned char gamma3[256];
static float gammaUsed3;
static float sat3(float x){return fmaxf(0,fminf(1,x));}
static SoftVert clip3(SoftVert a,SoftVert b){
    float t=(.018f-a.c.z)/(b.c.z-a.c.z);
    return (SoftVert){plus3(a.c,times3(minus3(b.c,a.c),t)),a.u+(b.u-a.u)*t,a.v+(b.v-a.v)*t,a.g+(b.g-a.g)*t};
}
static unsigned softColor3(unsigned color,float light,unsigned fog){
    unsigned k=(unsigned)fminf(650,light*256);
    unsigned r=(color>>16)*k>>8,g=((color>>8)&255)*k>>8,b=(color&255)*k>>8;
    r+=fog>>16;g+=(fog>>8)&255;b+=fog&255;
    return (unsigned)gamma3[r>255?255:r]<<16|(unsigned)gamma3[g>255?255:g]<<8|gamma3[b>255?255:b];
}
/* Every producer owns its own strips. Process the producer lists in
   original triangle order so equal depths give deterministic results. */
enum { STRIP_H=16, STRIPS=(SOFT_H+STRIP_H-1)/STRIP_H };
typedef struct {
    SoftVert a,b,c;
    unsigned rgb,mat;
    int top,bottom,left,right;
    float z0,z1,z2,x0,y0,ux,uy,vx,vy;
} SoftTriangle;
typedef struct {int *indices,count,capacity;} SoftStrip;
typedef struct {
    SoftTriangle *triangles;
    int count,capacity,failed;
    SoftStrip strips[STRIPS];
} SoftBatch;
static SoftBatch batches3[MAX_PARTS];
static int activeParts3,sourceColumn3[MAX_SCREEN];
static volatile LONG nextStrip3;
static void queue3(SoftBatch *batch,SoftVert a,SoftVert b,SoftVert c,unsigned rgb,unsigned mat){
    if(batch->failed)return;
    float z0=1/a.c.z,z1=1/b.c.z,z2=1/c.c.z;
    float hx=sw3*.5f,hy=sh3*.5f,fx=hx*camera3.tone[0],fy=hy*camera3.tone[1];
    if(torchPass){fx=hx*.8f;fy=hy*.8f;}
    float x0=hx+fx*a.c.x*z0,x1=hx+fx*b.c.x*z1,x2=hx+fx*c.c.x*z2;
    float y0=hy-fy*a.c.y*z0,y1=hy-fy*b.c.y*z1,y2=hy-fy*c.c.y*z2;
    float det=(x1-x0)*(y2-y0)-(x2-x0)*(y1-y0);
    if(fabsf(det)<.01f)return;
    int left=(int)fmaxf(0,fminf(x0,fminf(x1,x2))),right=(int)fminf(sw3-1,fmaxf(x0,fmaxf(x1,x2)));
    int top=(int)fmaxf(0,fminf(y0,fminf(y1,y2))),bottom=(int)fminf(sh3-1,fmaxf(y0,fmaxf(y1,y2)));
    if(top>bottom||left>right)return;
    float ux=(y2-y0)/det,uy=(x0-x2)/det,vx=(y0-y1)/det,vy=(x1-x0)/det;
    if(batch->count==batch->capacity){
        int cap=batch->capacity?batch->capacity*2:1024;
        SoftTriangle *buf=realloc(batch->triangles,sizeof(*buf)*cap);
        if(!buf){batch->failed=1;return;}
        batch->triangles=buf;batch->capacity=cap;
    }
    int index=batch->count++;
    batch->triangles[index]=(SoftTriangle){a,b,c,rgb,mat,top,bottom,left,right,z0,z1,z2,x0,y0,ux,uy,vx,vy};
    for(int row=top/STRIP_H;row<=bottom/STRIP_H;row++){
        SoftStrip *strip=batch->strips+row;
        if(strip->count==strip->capacity){
            int cap=strip->capacity?strip->capacity*2:128;
            int *buf=realloc(strip->indices,sizeof(*buf)*cap);
            if(!buf){batch->failed=1;return;}
            strip->indices=buf;strip->capacity=cap;
        }
        strip->indices[strip->count++]=index;
    }
}
static void drawTri3(const SoftTriangle *t,int start,int end){
    int left=t->left,right=t->right;
    int top=start>t->top?start:t->top,bottom=end-1<t->bottom?end-1:t->bottom;
    float z0=t->z0,z1=t->z1,z2=t->z2,x0=t->x0,y0=t->y0;
    float ux=t->ux,uy=t->uy,vx=t->vx,vy=t->vy;
    SoftVert a=t->a,b=t->b,c=t->c;
    unsigned rgb=t->rgb,mat=t->mat;
    int hand=mat==VOL_HAND||mat==VOL_HAND_LIT;
    float hx=sw3*.5f,hy=sh3*.5f,fx=hx*camera3.tone[0],fy=hy*camera3.tone[1];
    float *target= torchPass?torchDepth:depth3;
    float invX=1/fx,invY=1/fy;
    for(int y=top;y<=bottom;y++){
        float u=(left+.5f-x0)*ux+(y+.5f-y0)*uy,v=(left+.5f-x0)*vx+(y+.5f-y0)*vy;
        for(int x=left;x<=right;x++,u+=ux,v+=vx){
            float w=1-u-v;
            if(u<-.00001f||v<-.00001f||w<-.00001f)continue;
            int i=y*sw3+x;
            float A=w*z0,B=u*z1,C=v*z2,z=A+B+C,test=z+(hand?100:0);
            if(test<=target[i])continue;
            target[i]=test;
            if(torchPass)continue;
            float gain=(A*a.g+B*b.g+C*c.g)/z;
            unsigned color=rgb,fog=0;
            if(!hand){
                float dx=(x+.5f-hx)*invX,dy=(y+.5f-hy)*invY;
                if(camera3.tone[2]>0&&mat!=VOL_LAMP&&z<8){
                    int sx=(int)(TORCH_SIZE*(.5f+.4f*(dx-.105f*z)));
                    int sy=(int)(TORCH_SIZE*(.5f+.4f*(dy-.098f*z)));
                    if(air.phase && (unsigned)sx<TORCH_SIZE-1 && (unsigned)sy<TORCH_SIZE-1){
                        /* A tiny contact-shadow footprint on the stationary
                           cabin deck softens shadow-map stair steps without
                           smearing text or filtering the entire framebuffer. */
                        const float *p=torchDepth+sy*TORCH_SIZE+sx;
                        float cmp=z*1.026f+.003f;
                        int taps=(p[0]>cmp)+(p[1]>cmp)+(p[TORCH_SIZE]>cmp)+(p[TORCH_SIZE+1]>cmp);
                        gain*=1.f-.1775f*taps;
                    }else if((unsigned)sx<TORCH_SIZE&&(unsigned)sy<TORCH_SIZE&&torchDepth[sy*TORCH_SIZE+sx]>z*1.026f+.003f)
                        gain*=.29f;
                }
                float mist=camera3.haze[3]/(camera3.haze[3]+z);
                gain*=1-mist;
                fog=((unsigned)(camera3.haze[0]*255*mist)<<16)|((unsigned)(camera3.haze[1]*255*mist)<<8)|(unsigned)(camera3.haze[2]*255*mist);
            }
            if(mat<21){
                int tx=(int)((A*a.u+B*b.u+C*c.u)*127/z)&127;
                int ty=(int)((A*a.v+B*b.v+C*c.v)*127/z)&127;
                color=wearAtlas3[mat/3][mat%3][ty][tx];
                unsigned noise=(tx*143719u+ty*65413u)^(tx*ty*21613u);
                gain*=.76f+(noise&31)*.005f;
                if(mat%3==0&&(ty<12||ty>115))gain*=.67f;
                if(rgb!=0xffffff)color=((((color>>16)*(rgb>>16))>>8)<<16)|
                    (((((color>>8)&255)*((rgb>>8)&255))>>8)<<8)|(((color&255)*(rgb&255))>>8);
            }
            if(mat==VOL_FLESH)gain*=.68f;
            image3[i]=softColor3(color,gain,fog);
        }
    }
}
static void prepare3(int part){
    SoftBatch *batch=batches3+part;
    batch->count=batch->failed=0;
    for(int i=0;i<STRIPS;i++)batch->strips[i].count=0;
    int first,last;
    SplitRange(0,vertCount/3,part,activeParts3,&first,&last);
    V3 eye=v3(posX,posY,camera3.eye[2]);
    float *lights[4],*smokesActive[4];
    V3 smokeOffset[4];
    int lightCount=0,smokeCount=0;
    for(int l=0;l<4;l++){
        if(camera3.light[l][3]>0)lights[lightCount++]=camera3.light[l];
        float *sm=camera3.smoke[l];
        if(sm[3]>0){
            smokeOffset[smokeCount]=minus3(v3(sm[0],sm[1],sm[2]<0?0:sm[2]),eye);
            smokesActive[smokeCount++]=sm;
        }
    }
    float scaleX=torchPass?.8f:camera3.tone[0],scaleY=torchPass?.8f:camera3.tone[1];
    for(int j=first*3;j<last*3;j+=3){
        VolVertex *p=verts+j;
        int hand=p->mat==VOL_HAND||p->mat==VOL_HAND_LIT;
        if((torchPass&&hand)||p->mat==VOL_DARK)continue;
        SoftVert in[3],out[4];
        V3 delta[3];
        int n=0,common=31;
        /* Only reject a triangle when all corners are outside the SAME
           plane. Keep a margin at screen edges and clip straddlers below. */
        for(int k=0;k<3;k++){
            V3 d=hand?p[k].p:minus3(p[k].p,eye);
            delta[k]=d;
            float f=d.x*dirX+d.y*dirY,cs=camera3.lens[2],sn=camera3.lens[3];
            V3 q=hand?d:v3(d.y*dirX-d.x*dirY,d.z*cs-f*sn,f*cs+d.z*sn);
            if(torchPass){q.x-=.105f;q.y+=.098f;}
            in[k]=(SoftVert){q,p[k].u,p[k].v,1.3f};
            if(common){
                float x=q.x*scaleX,y=q.y*scaleY,z=q.z+.0001f;
                common&=(q.z<.018f)|((x>z)<<1)|((x< -z)<<2)|((y>z)<<3)|((y< -z)<<4);
            }
        }
        if(common)continue;
        int emissive=p->mat==VOL_LAMP||p->mat==VOL_HAND_LIT;
        if(!torchPass && (!emissive||(!hand&&smokeCount))){
            V3 normal=v3(0,0,0);
            if(!emissive)normal=unit3(cross3(minus3(p[1].p,p[0].p),minus3(p[2].p,p[0].p)));
            for(int k=0;k<3;k++){
                V3 d=delta[k];
                float r=sqrtf(dot3(d,d))+.0001f,gain=1.3f;
                if(!emissive){
                    gain=.83f;
                    if(!hand){
                        float cone=sat3((in[k].c.z/r-.58f)*2.45f);
                        gain=.146f+camera3.tone[2]*(.12f+1.62f*cone*cone)/(1+.135f*r+.06f*r*r);
                        for(int l=0;l<lightCount;l++){
                            float *light=lights[l];
                            V3 offset=minus3(p[k].p,v3(light[0],light[1],light[2]));
                            gain+=light[3]/(.24f+dot3(offset,offset));
                        }
                    }
                    gain*=.38f+.80f*fabsf(dot3(normal,d))/r;
                    if(hand)gain*=camera3.tone[2]>0?.95f:.42f;
                }
                if(!hand)for(int l=0;l<smokeCount;l++){
                    V3 s=smokeOffset[l];
                    float *cloud=smokesActive[l],opacity;
                    if(cloud[2]<0){
                        float sr=-cloud[2],dd=fmaxf(.0001f,d.x*d.x+d.y*d.y);
                        float t=sat3((s.x*d.x+s.y*d.y)/dd);
                        float ox=s.x-d.x*t,oy=s.y-d.y*t;
                        float feather=fminf(.35f,sr), core=sr-feather, d2=ox*ox+oy*oy;
                        float edge=d2<=core*core?1.f:d2>=sr*sr?0.f:(sr-sqrtf(d2))/feather;
                        float height=fmaxf(0,eye.z+d.z*t);
                        opacity=cloud[3]*edge*(1.f-.55f*sat3(height/1.6f));
                    }else{
                        V3 off=minus3(s,times3(d,sat3(dot3(s,d)/(r*r))));
                        opacity=sat3(cloud[3]*(1-.24f*dot3(off,off)));
                    }
                    gain+=(.11f-gain)*opacity;
                }
                in[k].g=gain;
            }
        }
        for(int k=0;k<3;k++){
            SoftVert a=in[k],b=in[(k+1)%3];
            if(a.c.z>=.018f)out[n++]=a;
            if((a.c.z>=.018f)!=(b.c.z>=.018f))out[n++]=clip3(a,b);
        }
        for(int k=2;k<n;k++)queue3(batch,out[0],out[k-1],out[k],p->rgb,p->mat);
    }
}

/* Resolve after the strip barrier: neighbouring rows can belong to other
   workers. Pixel-centred sampling, no history or filtering of HUD text. */
static int columnWeight3[MAX_SCREEN],columnNext3[MAX_SCREEN];
static inline unsigned blendRgb3(unsigned a,unsigned b,unsigned f){
    unsigned rb=((a&0xff00ff)*(256-f)+(b&0xff00ff)*f)>>8;
    unsigned g=((a&0xff00)*(256-f)+(b&0xff00)*f)>>8;
    return (rb&0xff00ff)|(g&0xff00);
}
static void scaleRows3(int part){
    int first,last;
    SplitRange(0,renderH,part,activeParts3,&first,&last);
    for(int y=first;y<last;y++){
        unsigned *dst=pixels+(size_t)y*renderW;
        if(sw3==renderW && sh3==renderH){
            memcpy(dst,image3+(size_t)y*sw3,sw3*sizeof(*dst));continue;
        }
        int v=(int)(((2*y+1)*128LL*sh3)/renderH)-128;
        if(v<0)v=0;
        int row=v>>8;
        const unsigned *a=image3+(size_t)row*sw3,*b=row+1<sh3?a+sw3:a;
        for(int x=0;x<renderW;x++){
            int i=sourceColumn3[x],j=columnNext3[x],f=columnWeight3[x];
            dst[x]=blendRgb3(blendRgb3(a[i],a[j],f),blendRgb3(b[i],b[j],f),v&255);
        }
    }
}
static void volumeWork(int phase,int part){
    if(phase==VOLUME_PREPARE){prepare3(part);return;}
    if(phase==VOLUME_SCALE){scaleRows3(part);return;}
    for(;;){
        int row=InterlockedIncrement(&nextStrip3)-1;
        int start=row*STRIP_H;
        if(start>=sh3)return;
        int end=start+STRIP_H;
        if(end>sh3)end=sh3;
        for(int i=0;i<activeParts3;i++){
            SoftBatch *batch=batches3+i;
            SoftStrip *strip=batch->strips+row;
            for(int k=0;k<strip->count;k++)
                drawTri3(batch->triangles+strip->indices[k],start,end);
        }
    }
}
static int software3(void){
    if(renderW>MAX_SCREEN)return 0;
    ensureWear3();
    if(!depth3)depth3=malloc(sizeof(float)*SOFT_W*SOFT_H);
    if(!image3)image3=malloc(sizeof(unsigned)*SOFT_W*SOFT_H);
    if(!depth3||!image3)return 0;
    float scale=fminf(1,fminf((float)SOFT_W/renderW,(float)SOFT_H/renderH));
    sw3=(int)fmaxf(1,renderW*scale);sh3=(int)fmaxf(1,renderH*scale);
    memset(depth3,0,sw3*sh3*sizeof *depth3);
    /* No fragment beyond the far limit should read as a black cut-out. */
    const unsigned horizon=((unsigned)(camera3.haze[0]*255+.5f)<<16) |
                           ((unsigned)(camera3.haze[1]*255+.5f)<<8) |
                            (unsigned)(camera3.haze[2]*255+.5f);
    for(int i=0;i<sw3*sh3;i++)image3[i]=horizon;
    activeParts3=g_workersBroken?1:g_parts;
    for(int x=0;x<renderW;x++){
        int u=(int)(((2*x+1)*128LL*sw3)/renderW)-128;
        if(u<0)u=0;
        sourceColumn3[x]=u>>8;columnWeight3[x]=u&255;
        columnNext3[x]=(u>>8)+1<sw3?(u>>8)+1:u>>8;
    }
    if(gammaUsed3!=camera3.tone[3]){
        gammaUsed3=camera3.tone[3];
        for(int i=0;i<256;i++)gamma3[i]=(unsigned char)(255*powf(i/255.f,gammaUsed3)+.5f);
    }
    int width=sw3,height=sh3;
    for(torchPass=camera3.tone[2]>0;torchPass>=0;torchPass--){
        sw3=torchPass?TORCH_SIZE:width;sh3=torchPass?TORCH_SIZE:height;
        if(torchPass)memset(torchDepth,0,sizeof torchDepth);
        RunPhase(VOLUME_PREPARE);
        for(int i=0;i<activeParts3;i++)if(batches3[i].failed)return 0;
        InterlockedExchange(&nextStrip3,0);
        RunPhase(VOLUME_DRAW);
    }
    RunPhase(VOLUME_SCALE);
    return 1;
}
#include "volume_airlock.inc"
static void protectHands3(int first){
    if(first>=vertCount || !vignetteOn || perception.stress<=.04f ||
       RenderCosmeticQuality()>=2 || renderW>MAX_SCREEN || renderH>MAX_SCREEN)return;
    memset(foldTiles,0,((renderH+7)/8)*sizeof foldTiles[0]);
    foldRowsActive=1;
    const float hx=renderW*.5f,hy=renderH*.5f;
    for(int i=first;i+2<vertCount;i+=3){
        if(verts[i].mat!=VOL_HAND && verts[i].mat!=VOL_HAND_LIT)continue;
        int l=renderW,r=-1,t=renderH,b=-1;
        for(int j=0;j<3;j++){
            V3 p=verts[i+j].p;
            float z=p.z<.018f?.018f:p.z;
            int x=(int)(hx*(1+p.x*camera3.tone[0]/z));
            int y=(int)(hy*(1-p.y*camera3.tone[1]/z));
            if(x-4<l)l=x-4;
            if(x+4>r)r=x+4;
            if(y-4<t)t=y-4;
            if(y+4>b)b=y+4;
        }
        if(r<0||b<0||l>=renderW||t>=renderH)continue;
        l=FoldClamp(l,renderW)>>3;r=FoldClamp(r,renderW)>>3;
        t=FoldClamp(t,renderH)>>3;b=FoldClamp(b,renderH)>>3;
        for(int y=t;y<=b;y++)memset(&foldTiles[y][l],1,r-l+1);
    }
}
/* Cull the preview only when even the most forward corner of the
   padded opening is behind the eye. Include pitch, torch and frame depth. */
static int doorAhead3(int east){
    float dx=(east?6.f:1.f)-air.x;
    if((east?dx:-dx)<.25f)return 1;
    float ahead=dx*dirX+(2.5f-air.y)*dirY;
    float bound=ahead+.22f*fabsf(dirX)+.78f*fabsf(dirY);
    return bound*camera3.lens[2]+.88f*fabsf(camera3.lens[3])>=-.12f;
}
static int scene3(int lightOn){
    sceneActive=0;gallery3=0;VHSetVolume(0);
    if(!load3()||renderW<1||renderH<1)return 0;
    sceneActive=1;vertCount=sceneFailed=0;
    double geometryStart=PlatNow();
    VHSetVolume(1);
    if(VHOpen() && !air.phase && !VerticalStair((int)posX,(int)posY)){
        float x,y;VHCenter(VHDeck((int)posX,(int)posY),&x,&y);
        x-=posX;y-=posY;
        float ahead=x*dirX+y*dirY,side=fabsf(x*dirY-y*dirX);
        /* Conservative perspective window including the corners of a 5m shaft. */
        gallery3=ahead>=-3.6f && side<=5.8f+fmaxf(0,ahead)*hypotf(planeX,planeY);
    }
    if(gallery3)prepareGallery3();
    clock3=(float)g_timeSec;
    float theta=pitchLookEnabled?pitchRatio*VOLUME_LOOK_RADIANS:0;
    float plane=fmaxf(.12f,sqrtf(planeX*planeX+planeY*planeY));
    int blood=levelEvent==EV_BLOOD_MOON;
    camera3=(VolView){
        .eye={posX,posY,.704f,clock3},
        .lens={dirX,dirY,cosf(theta),sinf(theta)},
        .tone={1/plane,renderW/(plane*renderH),lightOn?perception.flicker*(levelEvent==EV_BLACKOUT?.55f:1)*SmokeTorchMul():0,
               1/fmaxf(.65f,fminf(1.6f,gammaValue))},
        .haze={blood?.24f:.036f,blood?.035f:.057f,blood?.044f:.072f,levelEvent==EV_FOG?.24f:.068f}
    };
    if(!air.phase)camera3.eye[2]+=VerticalHeight(posX,posY);
    if(!storyMaterialActive&&!blood&&levelEvent!=EV_FOG&&levelEvent!=EV_BLACKOUT)
        familyAir3(&camera3,SceneMaterialAt((int)posX,(int)posY));
    if(air.phase){
        camera3.tone[2]=1.05f;
        int east=air.phase>=AIR_OPEN;
        AirDoor d;
        /* Look back through the same open doorway used by the pursuit AI.
           Render in door-local coordinates on either side of the cabin. */
        if((east || AirEntryOpening()>0) && doorAhead3(east) && AirGetDoor(east,&d)){
            /* Only the old sector uses the portal frustum. Cabin actors are
               already in local space and must not be culled against the exit. */
            double portalStart=PlatNow();
            previewDoor3=d;
            portalPreview3=1;
            architecture3();int sceneryStart=vertCount;scenery3();walkers3();supportObjects3(sceneryStart);
            portalPreview3=0;
            float floorZ=VerticalHeight(d.x,d.y);
            float sign=east?1.f:-1.f;
            int out=0;
            for(int i=0;i+2<vertCount;i+=3){
                float depth[3],high=-1,low=1;
                for(int j=0;j<3;j++){
                    V3 p=verts[i+j].p;
                    depth[j]=(d.x-p.x)*d.nx+(d.y-p.y)*d.ny;
                    if(depth[j]>high)high=depth[j];
                    if(depth[j]<low)low=depth[j];
                }
                if(high<=.018f || low<-.08f)continue;
                for(int j=0;j<3;j++){
                    VolVertex v=verts[i+j];
                    float side=(v.p.y-d.y)*d.nx-(v.p.x-d.x)*d.ny;
                    v.p.x=posX+(east?6:1)-air.x+sign*fmaxf(0,depth[j]);
                    v.p.y=posY+2.5f-air.y-sign*side;
                    v.p.z-=floorZ;
                    verts[out++]=v;
                }
            }
            vertCount=out;
            volumeCost.portalMs=(PlatNow()-portalStart)*1000.;
        }
        chamber3();
    }else{
    for(int x=0;x<renderW;x++)CastWallRay(x);
    architecture3();int sceneryStart=vertCount;scenery3();
    /* Keep facility outage/active steam apparent on both CPU and GPU meshes
       without changing the shader ABI, actor colors, or the portable light. */
    const float district=CampaignAmbientMulAt(posX,posY)*(DailyPowerLostAt(posX,posY)?.60f:1.f);
    if(district<1.f)for(int i=0;i<vertCount;i++)if(verts[i].mat!=VOL_LAMP){
        unsigned rgb=verts[i].rgb;
        verts[i].rgb=((unsigned)((rgb>>16&255u)*district)<<16) |
                     ((unsigned)((rgb>>8&255u)*district)<<8) |
                     (unsigned)((rgb&255u)*district);
    }
    walkers3();effects3();supportObjects3(sceneryStart);projectGallery3();sectorMark3();
    }
    VHFrame((unsigned)vertCount/3,air.phase?0u:gallery3?(1u<<VHDeckCount())-1u:1u<<VHDeck((int)posX,(int)posY));
    int handStart=vertCount;
    hands3();
    protectHands3(handStart);
    volumeCost.geometryMs=(PlatNow()-geometryStart)*1000.;
    if(!sceneFailed&&vertCount>0){
        ensureWear3();
        if(PlatVolumeDraw(verts,vertCount,&camera3,&wearAtlas3[0][0][0][0],s_wallAtlasGeneration,pixels,renderW,renderH))return 1;
        if(software3())return 1;
    }
    foldRowsActive=0;
    VHSetVolume(0);sceneActive=0;
    return 0;
}
