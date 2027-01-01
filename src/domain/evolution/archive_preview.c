/* The archive owns an isolated, low-resolution raster of the same C3V1 model
 * used by the live scene. It never changes the run's threat, renderer,
 * camera, AI slots or live mesh buffers. */
#include "common.h"
#include "archive_preview.h"
#include "render.h"
#include "ui.h"
#include "threat_tier.h"
#include "present_api.h"
#include "ui_field_style.h"

typedef struct {float x,y,z;} Av3;
typedef struct {uint16_t a,b,c,pad;uint32_t color;} AvFace;
typedef struct {unsigned nv,nf;Av3 pivot;const unsigned char *v,*faces;} AvPart;
static AvPart atlas[40][10];
static int initialized;
#ifdef CANITY_WEB
static unsigned char *archiveMeshBytes;
#endif
static unsigned get32(const unsigned char *p){unsigned v;memcpy(&v,p,4);return v;}
static int readMeshes(void){
    if(initialized)return initialized>0;
    initialized=-1;
    const unsigned char *data=NULL;size_t len=0;
#ifdef CANITY_WEB
    FILE *f=fopen("/canity-depth.c3v","rb");if(!f)return 0;
    if(fseek(f,0,SEEK_END)!=0){fclose(f);return 0;}
    long size=ftell(f);if(size<4||size>16*1024*1024||fseek(f,0,SEEK_SET)!=0){fclose(f);return 0;}
    archiveMeshBytes=malloc((size_t)size);if(!archiveMeshBytes){fclose(f);return 0;}
    len=fread(archiveMeshBytes,1,(size_t)size,f);fclose(f);if(len!=(size_t)size)return 0;data=archiveMeshBytes;
#else
    HRSRC res=FindResourceA(NULL,MAKEINTRESOURCEA(253),MAKEINTRESOURCEA(10));if(!res)return 0;
    len=SizeofResource(NULL,res);data=LockResource(LoadResource(NULL,res));
#endif
    if(!data||len<4||memcmp(data,"C3V1",4))return 0;
    size_t at=4;
    for(unsigned m=0;m<40;m++){
        if(len-at<8)return 0;
        unsigned id=get32(data+at),n=get32(data+at+4);at+=8;
        if(id!=m||!n||n>10)return 0;
        for(unsigned k=0;k<n;k++){
            if(len-at<28)return 0;
            unsigned bone=get32(data+at),nv=get32(data+at+4),nf=get32(data+at+8);
            if(bone>=10||nv>4096||nf>8192||atlas[m][bone].v)return 0;
            AvPart *p=&atlas[m][bone];p->nv=nv;p->nf=nf;memcpy(&p->pivot,data+at+16,sizeof(Av3));at+=28;
            size_t vs=(size_t)nv*sizeof(Av3),fs=(size_t)nf*sizeof(AvFace);
            if(vs>len-at)return 0;
            p->v=data+at;at+=vs;
            if(fs>len-at)return 0;
            p->faces=data+at;at+=fs;
            for(unsigned i=0;i<nf;i++){AvFace f;memcpy(&f,p->faces+i*sizeof f,sizeof f);if(f.a>=nv||f.b>=nv||f.c>=nv)return 0;}
        }
    }
    if(at!=len)return 0;
    initialized=1;return 1;
}
#define AV_MAX 384
static unsigned avPixels[AV_MAX*AV_MAX];
static float avDepth[AV_MAX*AV_MAX];
static Av3 avPoints[4096];
static int cachedModel=-1,cachedTier=-1,cachedMode=-1,cachedFrame=-1,cachedSize=0;
static float cachedYaw,cachedZoom;
static Av3 add(Av3 a,Av3 b){return (Av3){a.x+b.x,a.y+b.y,a.z+b.z};}
static Av3 sub(Av3 a,Av3 b){return (Av3){a.x-b.x,a.y-b.y,a.z-b.z};}
static Av3 pitch(Av3 a,float t){float c=cosf(t),s=sinf(t);return (Av3){a.x*c+a.z*s,a.y,a.z*c-a.x*s};}
static Av3 cross(Av3 a,Av3 b){return (Av3){a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
static unsigned lit(unsigned rgb,float k){unsigned r=(unsigned)fminf(255,((rgb>>16)&255)*k),g=(unsigned)fminf(255,((rgb>>8)&255)*k),b=(unsigned)fminf(255,(rgb&255)*k);return 0xff000000u|(r<<16)|(g<<8)|b;}
static float orient(Av3 a,Av3 b,float x,float y){return (b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x);}
static void tri(Av3 a,Av3 b,Av3 c,unsigned rgb,int size){
    float ar=orient(a,b,c.x,c.y);if(fabsf(ar)<.00005f)return;
    int x0=(int)fmaxf(0,floorf(fminf(a.x,fminf(b.x,c.x)))),x1=(int)fminf(size-1,ceilf(fmaxf(a.x,fmaxf(b.x,c.x))));
    int y0=(int)fmaxf(0,floorf(fminf(a.y,fminf(b.y,c.y)))),y1=(int)fminf(size-1,ceilf(fmaxf(a.y,fmaxf(b.y,c.y))));
    const float inv=1/ar;
    for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){
        float w0=orient(b,c,x+.5f,y+.5f)*inv,w1=orient(c,a,x+.5f,y+.5f)*inv,w2=1-w0-w1;
        if(w0<0||w1<0||w2<0)continue;
        float z=w0*a.z+w1*b.z+w2*c.z;int i=y*size+x;if(z<=avDepth[i])continue;
        avDepth[i]=z;avPixels[i]=rgb;
    }
}
static void rasterArchive(int model,int tier,int mode,int frame,float yaw,float zoom,int size){
    int figure=model+10*tier;
    memset(avPixels,0,(size_t)size*size*sizeof *avPixels);
    for(int i=0;i<size*size;i++)avDepth[i]=-1e10f;
    float radius=.12f,zlo=1e9f,zhi=-1e9f;
    for(int b=0;b<10;b++){
        const AvPart *p=&atlas[figure][b];
        for(unsigned n=0;n<p->nv;n++){
            Av3 q;memcpy(&q,p->v+n*sizeof q,sizeof q);q=add(q,p->pivot);radius=fmaxf(radius,hypotf(q.x,q.y));zlo=fminf(zlo,q.z);zhi=fmaxf(zhi,q.z);
        }
    }
    if(zhi<zlo)return;
    const float phase=(float)frame*.45f,breath=sinf(phase*.6f),walk=mode==1?sinf(phase):0;
    const float warning=mode==2?(1+cosf(phase*.5f))*.5f:mode==3?(.40f+.60f*fmaxf(0,sinf(phase))):0;
    float cs=cosf(yaw*.0174532925f),sn=sinf(yaw*.0174532925f);
    float scale=zoom*size*.76f/fmaxf(2.1f*radius,zhi-zlo+.20f),cz=(zhi+zlo)*.5f;
    for(int i=0;i<10;i++){
        const AvPart *p=&atlas[figure][i];if(!p->v)continue;
        Av3 pivot=p->pivot;float bend=0,stride=(i%2?walk:-walk);
        if(model>=7){if(i>=2)pivot.z+=.045f*fmaxf(0,sinf(phase+i*3.73f))*(mode==1);if(i==1)bend=-.15f-.15f*breath-warning*.38f;}
        else if(i<=1){bend=i==1?.10f*breath+.30f*warning:.034f*breath;pivot.z+=.009f*breath;}
        else{
            int parent=i==4||i==5||i==8||i==9;float root=i<6?-.48f*stride:.52f*stride-.07f-.72f*warning;bend=root;
            if(parent&&atlas[figure][i-2].v){Av3 anchor=atlas[figure][i-2].pivot;pivot=add(anchor,pitch(sub(pivot,anchor),root));bend+=i<6?.72f*fmaxf(0,stride):-.17f-.12f*breath;}
        }
        for(unsigned n=0;n<p->nv;n++){
            Av3 q;memcpy(&q,p->v+n*sizeof q,sizeof q);q=add(pivot,pitch(q,bend));
            float cx=-sn*q.x+cs*q.y,depth=cs*q.x+sn*q.y,vertical=q.z-cz;
            avPoints[n]=(Av3){size*.5f+cx*scale,size*.5f-(vertical*.97f-depth*.13f)*scale,depth*.97f+vertical*.13f};
        }
        for(unsigned n=0;n<p->nf;n++){
            AvFace f;memcpy(&f,p->faces+n*sizeof f,sizeof f);Av3 a=avPoints[f.a],b=avPoints[f.b],c=avPoints[f.c];
            unsigned tag=f.color>>24,rgb=f.color&0xffffffu;
            if(tag==2)rgb=ThreatTierColor(tier);
            if(tag==3)rgb=0x9f9284u;
            if(tag==1&&mode>=2)rgb=0xff3728u;
            /* Normal in preview coordinates; emissive eye/indicator pieces remain bright. */
            Av3 bb=sub(b,a),cc=sub(c,a);bb.z*=scale;cc.z*=scale;Av3 normal=cross(bb,cc);
            float ll=sqrtf(normal.x*normal.x+normal.y*normal.y+normal.z*normal.z);float diffuse=ll>1e-6f?fabsf((-.31f*normal.x-.57f*normal.y+.75f*normal.z)/ll):.4f;
            tri(a,b,c,lit(rgb,tag==1||tag==2?1.f:.48f+.55f*diffuse),size);
        }
    }
}
int ArchivePreviewDraw(int family,int variant,int tier,RECT box,float yaw,float zoom,int mode,float seconds){
    static const int ids[7]={0,3,7,4,5,6,9};
    if(!pixels||winW<=0||winH<=0||family<0||family>=7||tier<0||tier>3||!readMeshes())return 0;
    int model=family==0?(variant>=0&&variant<3?variant:0):ids[family];
    if(!isfinite(yaw)||!isfinite(zoom))return 0;
    int x0=box.left*renderW/winW,y0=box.top*renderH/winH,w=(box.right-box.left)*renderW/winW,h=(box.bottom-box.top)*renderH/winH;
    if(w<=1||h<=1)return 0;
    const int side=w<h?w:h,cpuCap=UiFieldCombine()?220:144;
    int size=side<cpuCap?side:cpuCap;
    if(size<2||size>AV_MAX)return 0;
    int frame=(int)fmodf(fmaxf(0,seconds)*10.f,10000.f);
    zoom=fmaxf(.7f,fminf(1.65f,zoom));yaw=fmodf(yaw,360.f);mode=mode<0||mode>3?0:mode;
    if(cachedModel!=model||cachedTier!=tier||cachedMode!=mode||cachedFrame!=frame||cachedSize!=size||cachedYaw!=yaw||cachedZoom!=zoom){
        rasterArchive(model,tier,mode,frame,yaw,zoom,size);cachedModel=model;cachedTier=tier;cachedMode=mode;cachedFrame=frame;cachedSize=size;cachedYaw=yaw;cachedZoom=zoom;
    }
    x0+=(w-side)/2;y0+=(h-side)/2;
    for(int y=0;y<side;y++)for(int x=0;x<side;x++){
        unsigned p=avPixels[(y*size/side)*size+x*size/side];if(p>>24)PutPixelBlend(x0+x,y0+y,p&0xffffffu,1.f);
    }
    return 1;
}

#include "field_operator7.h"
typedef struct {float cs,sn,scale,center;int side;} OpView7;
static Av3 operatorPoint7(OpView7 *v,OpPoint7 p){
    float z=p.z-v->center,d=p.x*v->cs+p.y*v->sn;
    return (Av3){v->side*.5f+v->scale*(v->cs*p.y-v->sn*p.x),
        v->side*.5f-v->scale*(z*.993f-d*.11f),d*.993f+z*.11f};
}
static void operatorFace7(void *user,OpPoint7 p,OpPoint7 q,OpPoint7 t,unsigned color){
    OpView7 *v=user;
    Av3 a=operatorPoint7(v,p),b=operatorPoint7(v,q),c=operatorPoint7(v,t);
    Av3 u=sub(b,a),w=sub(c,a);u.z*=v->scale;w.z*=v->scale;
    Av3 n=cross(u,w);float length=sqrtf(n.x*n.x+n.y*n.y+n.z*n.z);
    if(length<.0001f)return;
    if(n.z<0)length=-length;
    float key=fmaxf(0,(-.51f*n.x-.63f*n.y+.58f*n.z)/length);
    float rim=1.f-n.z/length;
    tri(a,b,c,lit(color,.48f+.78f*key+.31f*rim*rim),v->side);
}
int OperatorPreview7(int role,RECT box,float yaw,float zoom,int portrait,float seconds){
    if(!pixels||winW<1||winH<1||(unsigned)role>=4||!isfinite(yaw)||!isfinite(zoom))return 0;
    int l=box.left*renderW/winW,t=box.top*renderH/winH;
    int w=box.right*renderW/winW-l,h=box.bottom*renderH/winH-t;
    if(w<4||h<4)return 0;
    int edge=w>h?w:h,size=edge<AV_MAX/2?edge*2:AV_MAX;
    int frame=(int)fmodf(fmaxf(0,seconds)*10.f,4096.f);
    int key=64+role+4*portrait;
    if(cachedModel!=key||cachedSize!=size||cachedYaw!=yaw||cachedZoom!=zoom||cachedFrame!=frame||cachedMode!=w||cachedTier!=h){
        OpView7 v={cosf(yaw*.01745329f),sinf(yaw*.01745329f),size*zoom*(portrait?2.46f:fminf(.99f,1.78f*w/h)),portrait?.716f:.45f,size};
        memset(avPixels,0,(size_t)size*size*sizeof *avPixels);
        for(int i=0;i<size*size;i++)avDepth[i]=-1e10f;
        operatorMesh7((OpMesh7){operatorFace7,&v},role,frame*.22f,0);
        cachedModel=key;cachedSize=size;cachedYaw=yaw;cachedZoom=zoom;cachedFrame=frame;cachedMode=w;cachedTier=h;
    }
    for(int y=0;y<h;y++)for(int x=0;x<w;x++){
        int j=((edge-h+2*y+1)*size)/(2*edge),i=((edge-w+2*x+1)*size)/(2*edge);
        unsigned p=avPixels[j*size+i];
        if(p>>24)PutPixelBlend(l+x,t+y,p&0xffffff,1);
    }
    return 1;
}
