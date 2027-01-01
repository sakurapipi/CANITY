/* B17A rigid bone meshes. All animation is presentation-only. */
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
typedef struct { float x,y,z; } CrewV;
typedef struct { CrewV v[3]; unsigned char bone,mat; } CrewFace;
/* Index exact (bone, position) pairs once. Never share vertices across joints. */
typedef struct { CrewV local,world,screen; unsigned char bone; } CrewVertex;
typedef struct { unsigned index[3]; } CrewTri;
typedef struct { int n,points; float ground; CrewFace *faces; CrewVertex *vertices; CrewTri *tris; } CrewGeometry;
static CrewGeometry crew[8];
static float *crewDepth;
static size_t crewCapacity;
static int dirtyLeft,dirtyRight,dirtyTop,dirtyBottom,crewWidth,crewHeight;
static void FreeCrew(void){
    for(int i=0;i<8;i++){free(crew[i].vertices);free(crew[i].tris);free(crew[i].faces);crew[i]=(CrewGeometry){0};}
    free(crewDepth);crewDepth=NULL;crewCapacity=0;
}
static int BeginCrew(void){
    static int registered;
    if(!registered){atexit(FreeCrew);registered=1;}
    size_t count=(size_t)renderW*renderH;
    if(count>crewCapacity){
        float *next=realloc(crewDepth,count*sizeof(float));
        if(!next)return 0;
        crewDepth=next;crewCapacity=count;
    }
    if(renderW!=crewWidth || renderH!=crewHeight){
        memset(crewDepth,0,count*sizeof(float));
        crewWidth=renderW;crewHeight=renderH;
    }else if(dirtyRight>=dirtyLeft){
        for(int y=dirtyTop;y<=dirtyBottom;y++)
            memset(crewDepth+(size_t)y*renderW+dirtyLeft,0,(size_t)(dirtyRight-dirtyLeft+1)*sizeof(float));
    }
    dirtyLeft=renderW;dirtyTop=renderH;dirtyRight=dirtyBottom=-1;
    return 1;
}
static int LoadCrew(int role){
    CrewGeometry *g=crew+role;
    if(g->n)return g->n>0;
    g->n=-1;
    HRSRC res=FindResourceW(NULL,MAKEINTRESOURCEW(600+role),MAKEINTRESOURCEW(10));
    if(!res)return 0;
    const unsigned char *data=LockResource(LoadResource(NULL,res));
    DWORD len=SizeofResource(NULL,res);
    if(!data || len<16 || memcmp(data,"B17A",4))return 0;
    unsigned n; memcpy(&n,data+12,4);
    if(!n || n>25000 || len!=16+38*n)return 0;
    g->faces=calloc(n,sizeof(CrewFace));if(!g->faces)return 0;
    data+=16;
    for(unsigned i=0;i<n;i++,data+=38){
        if(data[0]>=15||data[1]>=11)return 0;
        CrewFace *t=g->faces+i;t->bone=data[0];t->mat=data[1];
        memcpy(t->v,data+2,36);
    }
    /* Back of the pack, not the centre of the spine, rests on the floor. */
    for(unsigned i=0;i<n;i++)for(int j=0;j<3;j++)
        g->ground=fmaxf(g->ground,g->faces[i].v[j].y);
    unsigned size=1;
    while(size<n*6u)size*=2;
    unsigned *table=calloc(size,sizeof *table);
    g->vertices=calloc(n*3,sizeof *g->vertices);
    g->tris=calloc(n,sizeof *g->tris);
    if(!table||!g->vertices||!g->tris){free(table);return 0;}
    for(unsigned i=0;i<n;i++)for(int j=0;j<3;j++){
        CrewFace *face=g->faces+i;
        CrewV v=face->v[j];
        unsigned h=face->bone;
        const unsigned char *bytes=(const unsigned char *)&v;
        for(size_t k=0;k<sizeof v;k++)h=(h^bytes[k])*16777619u;
        h&=size-1;
        while(table[h]){
            CrewVertex *p=g->vertices+table[h]-1;
            if(p->bone==face->bone && !memcmp(&p->local,&v,sizeof v))break;
            h=(h+1)&(size-1);
        }
        if(!table[h]){
            CrewVertex *p=g->vertices+g->points++;
            p->local=v;p->bone=face->bone;table[h]=g->points;
        }
        g->tris[i].index[j]=table[h]-1;
    }
    free(table);g->n=(int)n;return 1;
}
static CrewV ActorPoint(CrewV v,int bone,CoopAvatarPose pose,float step){
    int right=bone>=9;
    float side=right?-1.f:1.f;
    int part=bone<3?-1:(bone-3)%6;
    int down=pose==COOP_ANIM_DOWNED;
    int kneel=pose==COOP_ANIM_REVIVE;
    int walk=pose==COOP_ANIM_WALK || pose==COOP_ANIM_SPRINT || pose==COOP_ANIM_DRAG;
    if(part>=3){
        float x=v.x-side*.199f,z=v.z-1.381f;
        float a=side*(down?.18f:.41f);
        v.x=.199f*side+cosf(a)*x+sinf(a)*z;
        z=-sinf(a)*x+cosf(a)*z;
        float raise=walk?-.45f*step*side:.13f+.022f*step;
        if(pose==COOP_ANIM_SPRINT)raise=.35f-.78f*step*side;
        if(part>=4 && (pose==COOP_ANIM_SPRINT || pose==COOP_ANIM_CHARGE || kneel)){
            float angle=kneel?.63f:pose==COOP_ANIM_SPRINT?1.03f:1.29f;
            float dz=z+.26f,dy=v.y;
            z=dz*cosf(angle)-dy*sinf(angle)-.26f;
            v.y=dy*cosf(angle)+dz*sinf(angle);
        }
        if(pose==COOP_ANIM_INTERACT||kneel||pose==COOP_ANIM_DRAG)raise=kneel?.68f:1.03f;
        if(pose==COOP_ANIM_ABILITY)raise=right?.3f:1.32f;
        if(pose==COOP_ANIM_CHARGE)raise=.54f+.11f*step*side;
        if(pose==COOP_ANIM_THROW&&!right)raise=1.78f+.81f*step;
        if(pose==COOP_ANIM_WRENCH&&right)raise=1.55f+.63f*step;
        float y=v.y;
        v.y=cosf(raise)*y+sinf(raise)*z;
        v.z=1.381f+cosf(raise)*z-sinf(raise)*y;
    }else if(part>=0){
        float z=v.z-.914f, a=walk?.52f*step*side:0.f;
        if(kneel && part>0){v.z=.46f-v.y;v.y=.496f-(z+.914f);}
        else {float y=v.y;v.y=y*cosf(a)+z*sinf(a);v.z=.914f+z*cosf(a)-y*sinf(a);}
    }
    if(kneel)v.z-=.36f;
    if(pose==COOP_ANIM_DRAG || pose==COOP_ANIM_SPRINT){
        float a=pose==COOP_ANIM_DRAG?-.21f:.18f,z=v.z-.91f;
        if(bone<3||part>=3){
            float y=v.y;v.y=y*cosf(a)-z*sinf(a);v.z=.91f+z*cosf(a)+y*sinf(a);
        }
    }
    if(down){float y=v.y;v.y=.89f-v.z;v.z=-y;}
    return v;
}
/* Orthographic previews share the actual rig and surface palette. */
static int portraitSize;
static float portraitZ[384*384];
static unsigned portraitRGB[384*384];
static inline float CrewMin(float a,float b){return a<b?a:b;}
static inline float CrewMax(float a,float b){return a>b?a:b;}
static inline void CrewRaster(CrewV a,CrewV b,CrewV c,unsigned color,float det){
    int width=portraitSize?portraitSize:renderW,height=portraitSize?portraitSize:renderH;
    int lx=(int)CrewMax(0,CrewMin(a.x,CrewMin(b.x,c.x))+.49999f);
    int hx=(int)CrewMin(width-1,CrewMax(a.x,CrewMax(b.x,c.x))-.5f);
    int ly=(int)CrewMax(0,CrewMin(a.y,CrewMin(b.y,c.y))+.49999f);
    int hy=(int)CrewMin(height-1,CrewMax(a.y,CrewMax(b.y,c.y))-.5f);
    if(hx<lx||hy<ly)return;
    if(!portraitSize){
        if(lx<dirtyLeft)dirtyLeft=lx;
        if(hx>dirtyRight)dirtyRight=hx;
        if(ly<dirtyTop)dirtyTop=ly;
        if(hy>dirtyBottom)dirtyBottom=hy;
    }
    float invDet=1.f/det;
    float du=(b.y-c.y)*invDet,dv=(c.y-a.y)*invDet;
    float rowU=(c.x-b.x)*invDet,rowV=(a.x-c.x)*invDet;
    for(int y=ly;y<=hy;y++){
        float u=du*(lx+.5f-c.x)+rowU*(y+.5f-c.y);
        float v=dv*(lx+.5f-c.x)+rowV*(y+.5f-c.y);
        for(int x=lx;x<=hx;x++,u+=du,v+=dv){
            if(u<0||v<0||u+v>1)continue;
            float iz=c.z+u*(a.z-c.z)+v*(b.z-c.z);
            if(portraitSize){
                int index=y*portraitSize+x;
                if(iz>portraitZ[index]){portraitZ[index]=iz;portraitRGB[index]=color;}
                continue;
            }
            size_t k=(size_t)y*renderW+x;
            if(iz<=crewDepth[k] || iz*zBuffer[x]<=1)continue;
            crewDepth[k]=iz;pixels[k]=color;
        }
    }
}
static void DrawCrew(int role,const CoopPlayerState*p,CoopAvatarPose pose,float wx,float wy,float clock,float light){
    int mesh=role;role&=3;
    static const unsigned colors[4][11]={
        {0x595851,0x827e6a,0x4a443b,0x141a1d,0xc08543,0x829091,0xe3c287,0xf09734,0x15454b,0x89dccd,0x963f28},
        {0x303c40,0x45565b,0x212d32,0x141a1d,0xc08543,0x829091,0xe3c287,0xf09734,0x15454b,0x89dccd,0x963f28},
        {0x313442,0x493d53,0x212d32,0x141a1d,0xa77b54,0x829091,0xe3c287,0xf09734,0x15454b,0x89dccd,0x963f28},
        {0x3b4146,0x475453,0x283437,0x141a1d,0xc08543,0x596567,0xe3c287,0xf09734,0x15454b,0x89dccd,0x963f28}};
    float gait=sinf(clock*(pose==COOP_ANIM_SPRINT?12.f:7.f));
    float inv=portraitSize?0:1.f/(planeX*dirY-dirX*planeY);
    float yaw=atan2f(p->dirY,p->dirX),fx=cosf(yaw),fy=sinf(yaw);
    float ray=(wx-posX)*dirX+(wy-posY)*dirY, off=fabsf((wx-posX)*dirY-(wy-posY)*dirX);
    if(!portraitSize && flashlightOn && ray>0 && off<ray*.38f)light=fminf(1.45f,light+.6f/(1+ray*.16f));
    CrewV base[15],axis[15][3];
    for(int b=0;b<15;b++){
        base[b]=ActorPoint((CrewV){0},b,pose,gait);
        for(int j=0;j<3;j++){
            CrewV t=ActorPoint((CrewV){j==0,j==1,j==2},b,pose,gait);
            axis[b][j]=(CrewV){t.x-base[b].x,t.y-base[b].y,t.z-base[b].z};
        }
    }
    if(pose==COOP_ANIM_DOWNED){
        for(int b=0;b<15;b++)base[b].z+=crew[mesh].ground+.004f;
    }
    CrewFace gear[120];int extra=0;
    if(pose==COOP_ANIM_ABILITY || pose==COOP_ANIM_WRENCH || pose==COOP_ANIM_CHARGE){
        int wrench=pose==COOP_ANIM_WRENCH;
        int style=wrench?4:pose==COOP_ANIM_CHARGE?1:role;
        static const unsigned char inds[][3]={{0,2,3},{0,3,1},{4,5,7},{4,7,6},
            {0,1,5},{0,5,4},{2,6,7},{2,7,3},{0,4,6},{0,6,2},{1,3,7},{1,7,5}};
        /* Grip, instrument housing, then dial, induction forks, emitter or shield slats. */
        for(int b=0;b<7;b++){
            float x=.515f,y=-.118f,z=.89f,sx=.018f,sy=.10f,sz=.018f;
            int mat=3;
            if(b==1){y=-.22f;sx=wrench?.078f:.072f;sy=.029f;sz=wrench?.026f:.055f;mat=5;}
            if(b>=2){
                float offset=(b-4)*.029f;y=-.262f;sy=.012f;mat=9;
                if(style==0){x+=offset;sz=.022f+.017f*cosf((b-4)*.8f);sx=.009f;mat=b==5?7:6;}
                if(style==1){x+=offset;sx=.009f;sy=(b%2)?.032f:.078f;mat=b%2?4:9;}
                if(style==2){x+=.074f*cosf(gait+b*1.257f);z+=.074f*sinf(gait+b*1.257f);sy=.036f;}
                if(style==3){x+=offset*3;sz=.21f-fabsf(offset);sx=.043f;mat=b==4?4:2;}
                if(style==4){if(b>3)break;x+=b==2?.062f:-.062f;sy=.042f;mat=5;}
            }
            for(int k=0;k<12;k++){
                CrewFace *f=gear+extra++;f->mat=mat;f->bone=wrench?14:8;
                for(int j=0;j<3;j++){
                    int index=inds[k][j];
                    f->v[j]=(CrewV){(wrench?-x:x)+(index&1?sx:-sx),y+(index&2?sy:-sy),z+(index&4?sz:-sz)};
                }
            }
        }
    }
    /* Subpixel trim is culled by projected area, never by changing body type. */
    CrewGeometry *g=&crew[mesh];
    /* Each unique skinned point is transformed and projected only once per actor. */
    for(int i=0;i<g->points;i++){
        CrewVertex *point=g->vertices+i;
        CrewV v=point->local,*a=axis[point->bone],o=base[point->bone];
        float x=o.x+a[0].x*v.x+a[1].x*v.y+a[2].x*v.z;
        float y=o.y+a[0].y*v.x+a[1].y*v.y+a[2].y*v.z;
        float z=o.z+a[0].z*v.x+a[1].z*v.y+a[2].z*v.z;
        if(portraitSize){
            float u=fx*x-fy*y,d=fy*x+fx*y;
            point->world=(CrewV){u,d,z};
            point->screen=(CrewV){portraitSize*(.5f+.49f*u),portraitSize*(.96f-.51f*z),2.f-d};
        }else{
            float dx=wx-posX+.50f*(-fy*x-fx*y),dy=wy-posY+.50f*(fx*x-fy*y);
            float depth=inv*(-planeY*dx+planeX*dy);
            point->world=(CrewV){dx,dy,z*.5f};
            if(depth<.075f){point->screen=(CrewV){0};continue;}
            float iz=1.f/depth;
            point->screen=(CrewV){renderW*.5f*(1+inv*(dirY*dx-dirX*dy)*iz),RenderProjectHeight(z*.5f,renderH*iz),iz};
        }
    }
    for(int i=-extra;i<g->n;i++){
        CrewFace *f=i<0?gear+extra+i:g->faces+i;
        CrewV w[3],q[3],*a=axis[f->bone],o=base[f->bone];int valid=1;
        if(i>=0){
            for(int j=0;j<3;j++){
                CrewVertex *point=g->vertices+g->tris[i].index[j];
                w[j]=point->world;q[j]=point->screen;
                if(q[j].z<=0)valid=0;
            }
        }else for(int j=0;j<3;j++){
            CrewV v=f->v[j];
            float x=o.x+a[0].x*v.x+a[1].x*v.y+a[2].x*v.z;
            float y=o.y+a[0].y*v.x+a[1].y*v.y+a[2].y*v.z;
            float z=o.z+a[0].z*v.x+a[1].z*v.y+a[2].z*v.z;
            if(portraitSize){
                float u=fx*x-fy*y,d=fy*x+fx*y;
                w[j]=(CrewV){u,d,z};
                q[j]=(CrewV){portraitSize*(.5f+.49f*u),portraitSize*(.96f-.51f*z),2.f-d};
                continue;
            }
            float dx=wx-posX+.50f*(-fy*x-fx*y),dy=wy-posY+.50f*(fx*x-fy*y);
            float depth=inv*(-planeY*dx+planeX*dy);
            if(depth<.075f){valid=0;break;}
            w[j]=(CrewV){dx,dy,z*.5f};
            q[j]=(CrewV){renderW*.5f*(1+inv*(dirY*dx-dirX*dy)/depth),RenderProjectHeight(z*.5f,RenderProjectionScale(depth)),1/depth};
        }
        if(!valid)continue;
        float area=(q[1].x-q[0].x)*(q[2].y-q[0].y)-(q[1].y-q[0].y)*(q[2].x-q[0].x);
        if(fabsf(area)<.02f)continue;
        if(!portraitSize && i>=0){
            /* Mirrored poses reverse winding. Keep the weapon and portrait double sided. */
            int flipped=pose==COOP_ANIM_DOWNED ||
                (pose==COOP_ANIM_REVIVE && (f->bone==4||f->bone==5||f->bone==10||f->bone==11));
            if((area<0)!=flipped)continue;
            if(ray>8.f && fabsf(area)<CrewMin(.12f,.015f*(ray-8.f)))continue;
        }
        CrewV u={w[1].x-w[0].x,w[1].y-w[0].y,w[1].z-w[0].z},v={w[2].x-w[0].x,w[2].y-w[0].y,w[2].z-w[0].z};
        float x=u.y*v.z-u.z*v.y,y=u.z*v.x-u.x*v.z,z=u.x*v.y-u.y*v.x;
        float diffuse=(portraitSize?(.52f*z-.78f*y-.34f*x):(.79f*z-.56f*(dirX*x+dirY*y)))/sqrtf(x*x+y*y+z*z+1e-16f);
        float k=light*(.49f+.65f*CrewMax(0,diffuse));
        unsigned rgb=colors[role][f->mat],tint=0;
        for(int j=0;j<=16;j+=8)tint|=(unsigned)CrewMin(255,k*((rgb>>j)&255))<<j;
        CrewRaster(q[0],q[1],q[2],tint,area);
    }
}

int CrewPortrait(int role,RECT area,float angle,float clock){
    int side=(int)fminf(area.right-area.left,area.bottom-area.top);
    if(side<10||role<0||role>3||!LoadCrew(role))return 0;
    int n=side>384?384:side;
    portraitSize=n;memset(portraitZ,0,n*n*sizeof(float));
    CoopPlayerState preview={0};
    float yaw=angle*.017453293f+.13f*sinf(clock*2.62f);
    preview.dirX=cosf(yaw);preview.dirY=sinf(yaw);
    DrawCrew(role,&preview,COOP_ANIM_IDLE,0,0,clock,1.37f);
    portraitSize=0;
    for(int y=0;y<n;y++)for(int x=0;x<n;){
        int i=y*n+x;
        if(!portraitZ[i]){x++;continue;}
        unsigned col=portraitRGB[i];int start=x++;
        while(x<n && portraitZ[y*n+x] && portraitRGB[y*n+x]==col)x++;
        BlendRectWin(area.left+start*side/n,area.top+y*side/n,
            area.left+x*side/n,area.top+(y+1)*side/n,col,1);
    }
    return 1;
}
