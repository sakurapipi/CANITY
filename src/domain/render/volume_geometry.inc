/* CANITY 2.53. World-space triangle builder shared by the hardware and CPU paths.
   Player coordinates and deterministic game RNG are never modified here. */
#include "vertical258.h"
#include "volume.h"
typedef VolPoint V3;
static VolVertex *verts;
static int vertCount,vertCapacity,sceneFailed,sceneActive;
static VolView camera3;
static float clock3;
static const float tau3=6.283185307f;
/* Same casing/indicator swatches as the classic seven SupplyCase families.
   The finish lives on the shared triangles, not in a backend-only shader. */
static const unsigned shell3[]={0x817365,0x71858b,0x77372d,0xa1b4a0,0x568da6,0x977344,0x824b42};
static const unsigned lamps3[]={0xc8b58d,0xa6c1cf,0xd26c4f,0xa8dfc0,0x8ae3e8,0xdfb56a,0xd9947d};
static unsigned mixPaint3(unsigned a,unsigned b,int pct){
    unsigned out=0;
    for(int sh=0;sh<=16;sh+=8)out|=((((a>>sh)&255)*(100-pct)+((b>>sh)&255)*pct)/100)<<sh;
    return out;
}
#include "volume_family_atlas.inc"
static unsigned wearAtlas3[THEME_COUNT][3][TEX_HEIGHT][TEX_WIDTH];
static unsigned wearGen3;
static int wearReady3;
static void ensureWear3(void){
    if(wearReady3&&wearGen3==surfaceRevision7)return;
    /* One material bake per original atlas revision, never per pixel per frame.
       Low-frequency wear belongs in albedo so both renderers describe the
       same space. No gameplay random state or classic atlas mutations. */
    for(int t=0;t<THEME_COUNT;t++)for(int x=0;x<TEX_WIDTH;x++){
        float u=(x+.5f)/TEX_WIDTH, lobe=(1+cosf(tau3*(u+.19f*t)))*.5f;
        unsigned grime=mixPaint3(0x191d1a,shell3[t],12);
        for(int y=0;y<TEX_HEIGHT;y++){
            float v=(y+.5f)/TEX_HEIGHT,spread=(1+cosf(tau3*(v*2+.20f*lobe+.11f*t)))*.5f;
            float wall=fmaxf(0,(v-.5f-.19f*lobe)*2.3f),floor=fmaxf(0,(lobe*.59f+spread*.41f-.57f)*2);
            wearAtlas3[t][0][y][x]=mixPaint3(sceneTexture[t][0][y][x],grime,(int)(fminf(1,wall)*21));
            wearAtlas3[t][1][y][x]=mixPaint3(sceneTexture[t][1][y][x],grime,(int)(fminf(1,floor)*18));
            wearAtlas3[t][2][y][x]=sceneTexture[t][2][y][x];
            if(t!=5&&!storyMaterialActive){
                for(int surface=0;surface<3;++surface)
                    wearAtlas3[t][surface][y][x]=familyRelief3(sceneTexture[t][surface][y][x],t,surface,x,y);
            }
        }
    }
    wearReady3=1;wearGen3=surfaceRevision7;
}
static V3 v3(float x,float y,float z){return (V3){x,y,z};}
static V3 plus3(V3 a,V3 b){return v3(a.x+b.x,a.y+b.y,a.z+b.z);}
static V3 minus3(V3 a,V3 b){return v3(a.x-b.x,a.y-b.y,a.z-b.z);}
static V3 times3(V3 a,float b){return v3(a.x*b,a.y*b,a.z*b);}
static float dot3(V3 a,V3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static V3 cross3(V3 a,V3 b){return v3(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x);}
static V3 unit3(V3 a){return times3(a,1/sqrtf(fmaxf(1e-12f,dot3(a,a))));}
static int gallery3;
/* A triangle is assigned to its centroid cell, including trims that cross
   deck borders. The atlas layout depends on the deck count and viewer deck,
   not the contents of the cell or the current camera heading. */
typedef struct {int dx,dy;} GalleryShift3;
static GalleryShift3 galleryShift3[MAP_HEIGHT][MAP_WIDTH];
static void prepareGallery3(void){
    static int lastDeck=-1,lastCount=-1;
    int deck=VHDeck((int)posX,(int)posY),count=VHDeckCount();
    if(lastDeck==deck && lastCount==count)return;
    lastDeck=deck;lastCount=count;
    int a,b;VHOffset(deck,&a,&b);
    memset(galleryShift3,0,sizeof galleryShift3);
    for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++){
        int n=VHDeck(x,y),u,v;
        if(n==deck || !VHCourt(x,y,3))continue;
        VHOffset(n,&u,&v);
        galleryShift3[y][x]=(GalleryShift3){a-u,b-v};
    }
}
static int portalPreview3;
static AirDoor previewDoor3;
/* Intersect a ray through the cell with the door plane in cabin space.
   Expand both sides for the entire cell, projecting trim and torch offset.
   Keep the full aperture during closing; the moving shutter owns the seam. */
static int portalCell3(float x,float y){
    const int east=air.phase>=AIR_OPEN;
    const float eye=east?6.f-air.x:air.x-1.f;
    const AirDoor d=previewDoor3;
    const float z=(d.x-x)*d.nx+(d.y-y)*d.ny;
    if(eye<.25f || z<1.f)return 1;
    const float side=(east?-1.f:1.f)*((y-d.y)*d.nx-(x-d.x)*d.ny);
    const float offset=air.y-2.5f,half=.76f;
    return fabsf(side*eye+offset*z)<=half*(eye+z)+1.05f*(eye+half+fabsf(offset));
}
static int near3(float x,float y,float radius){
    if(gallery3 && (unsigned)(int)x<MAP_WIDTH && (unsigned)(int)y<MAP_HEIGHT){
        GalleryShift3 shift=galleryShift3[(int)y][(int)x];
        if(shift.dx || shift.dy)return 1;
    }
    float dx=x-posX,dy=y-posY;
    if(portalPreview3){
        const AirDoor d=previewDoor3;
        float z=(d.x-x)*d.nx+(d.y-y)*d.ny;
        float side=(y-d.y)*d.nx-(x-d.x)*d.ny;
        return z> -1.1f && z<radius && (fabsf(side)<2.2f+(z>0?z*1.75f:0) ||
            (z>0 && (air.phase>=AIR_OPEN?6.f-air.x:air.x-1.f)>=.25f && portalCell3(x,y)));
    }
    return dx*dx+dy*dy<radius*radius && dx*dirX+dy*dirY> -1.6f;
}
static int reserve3(int n){
    if(sceneFailed)return 0;
    if(vertCount+n>vertCapacity){
        int cap=vertCapacity?vertCapacity*2:65536;
        if(cap<vertCount+n)cap=vertCount+n;
        if(cap>2097152){sceneFailed=1;return 0;}
        VolVertex *buf=realloc(verts,sizeof(*buf)*cap);
        if(!buf){sceneFailed=1;return 0;}
        verts=buf;vertCapacity=cap;
    }
    return 1;
}
/* A cap is a single triangle. Preserve the original UVs and winding,
   skipping the second zero-area triangle before CPU and GPU submission. */
static void cap3(V3 a,V3 b,V3 c,unsigned rgb,int mat){
    if(!reserve3(3))return;
    VolVertex *p=verts+vertCount;
    p[0]=(VolVertex){a,0,1,rgb,mat};p[1]=(VolVertex){b,1,1,rgb,mat};
    p[2]=(VolVertex){c,1,0,rgb,mat};vertCount+=3;
}
static void quad3(V3 a,V3 b,V3 c,V3 d,unsigned rgb,int mat){
    if(!reserve3(6))return;
    VolVertex *p=verts+vertCount;
    p[0]=(VolVertex){a,0,1,rgb,mat};p[1]=(VolVertex){b,1,1,rgb,mat};
    p[2]=(VolVertex){c,1,0,rgb,mat};p[3]=p[0];p[4]=p[2];p[5]=(VolVertex){d,0,0,rgb,mat};
    vertCount+=6;
}
static void panel3(V3 a,V3 b,float bottom,float top,unsigned rgb,int mat){
    a.z=bottom;b.z=bottom;
    quad3(a,b,v3(b.x,b.y,top),v3(a.x,a.y,top),rgb,mat);
}
static void slab3(V3 p,float dx,float dy,float dz,unsigned col,int mat){
    float x=p.x-dx*.5f,X=x+dx,y=p.y-dy*.5f,Y=y+dy,z=p.z-dz*.5f,Z=z+dz;
    V3 a=v3(x,y,z),b=v3(X,y,z),c=v3(X,Y,z),d=v3(x,Y,z);
    panel3(a,b,z,Z,col,mat);panel3(b,c,z,Z,col,mat);panel3(c,d,z,Z,col,mat);panel3(d,a,z,Z,col,mat);
    quad3(a,b,c,d,col,mat);
    a.z=b.z=c.z=d.z=Z;quad3(d,c,b,a,col,mat);
}
static void block3(float x,float y,float z,float w,float d,float h,unsigned col){
    slab3(v3(x,y,z),w,d,h,col,VOL_SOLID);
}
/* Scene building is serial. Reuse the exact angular samples each frame. */
static inline void ringSample3(int sides,int i,float *x,float *y){
    static float table[33][33][2];
    static unsigned char filled[33];
    if(sides>0 && sides<=32 && (unsigned)i<=(unsigned)sides){
        if(!filled[sides]){
            for(int k=0;k<=sides;k++){
                float t=k*tau3/sides;
                table[sides][k][0]=cosf(t);table[sides][k][1]=sinf(t);
            }
            filled[sides]=1;
        }
        *x=table[sides][i][0];*y=table[sides][i][1];
    }else{float a=i*tau3/sides;*x=cosf(a);*y=sinf(a);}
}
static void bar3(V3 a,V3 b,float r,float end,unsigned col,int mat,int sides){
    V3 axis=unit3(minus3(b,a));
    V3 u=unit3(cross3(axis,fabsf(axis.z)>.91f?v3(0,1,0):v3(0,0,1)));
    V3 v=cross3(axis,u),last=u;
    for(int k=1;k<=sides;k++){
        float cx,cy;ringSample3(sides,k,&cx,&cy);
        V3 next=k==sides?u:plus3(times3(u,cx),times3(v,cy));
        V3 A=plus3(a,times3(last,r)),B=plus3(a,times3(next,r));
        V3 C=plus3(b,times3(next,end)),D=plus3(b,times3(last,end));
        quad3(A,B,C,D,col,mat);
        if(r>0)cap3(a,A,B,col,mat);
        if(end>0)cap3(b,D,C,col,mat);
        last=next;
    }
}
static void limb3(V3 a,V3 b,float r,float end,unsigned col){
    bar3(a,b,r,end,col,VOL_SOLID,6);
}
static void bulb3(V3 p,float rx,float ry,float rz,unsigned col,int mat){
    V3 a=v3(0,0,0),b=a,c=a;
    for(int i=0;i<=8;i++){
        float x,y;ringSample3(8,i,&x,&y);x*=rx;y*=ry;
        V3 d=plus3(p,v3(x*.68f,y*.68f,-rz*.72f)),e=plus3(p,v3(x,y,0)),f=plus3(p,v3(x*.73f,y*.73f,rz*.61f));
        if(i){
            V3 lo=plus3(p,v3(0,0,-rz)),hi=plus3(p,v3(0,0,rz));
            cap3(lo,a,d,col,mat);quad3(a,b,e,d,col,mat);quad3(b,c,f,e,col,mat);cap3(hi,c,f,col,mat);
        }
        a=d;b=e;c=f;
    }
}
static void glow3(V3 p,float r,unsigned color){bulb3(p,r,r,r,color,VOL_LAMP);}
static void shadow3(float x,float y,float r){
    V3 center=v3(x,y,.003f);
    bar3(center,plus3(center,v3(0,0,.001f)),r,r,0x111116,VOL_DARK,12);
}
int VolumeActive(void){return sceneActive;}
void VolumeGround(float x,float y,float radius,unsigned color,int dashed){
    if(!near3(x,y,15))return;
    int count=radius>.8f?48:20;
    for(int i=0;i<count;i++){
        if(dashed&&i%4==0)continue;
        float a=tau3*i/count,b=tau3*(i+1)/count;
        V3 c=v3(x,y,.017f),u=v3(cosf(a),sinf(a),0),v=v3(cosf(b),sinf(b),0);
        quad3(plus3(c,times3(u,radius)),plus3(c,times3(v,radius)),plus3(c,times3(v,radius+.014f)),plus3(c,times3(u,radius+.014f)),color,VOL_LAMP);
    }
}
void VolumeBeacon(float x,float y){
    limb3(v3(x,y,.015f),v3(x,y,.26f),.092f,.043f,0x537378);
    glow3(v3(x,y,.265f),.039f,0x56dacf);
}
#ifndef CANITY_WALL_BASELINE
#include "volume_wall_finish.inc"
#include "volume_wall_cache.inc"
#endif
#include "volume_families.inc"
#include "volume_stairs258.inc"
/* No emissive paint. Flanges are deep enough to sit over trim without
   occupying a walkable tile. The organic pair has a slight breathing seam. */
static void trailRelief3(int code,V3 a,V3 b){
    int id=code-1,mat=id/2;
    FamilyWall3 face={a,b.x-a.x,b.y-a.y};
    const unsigned *ink=trailInk[mat];
    float pulse=mat==6 && vignetteOn?.003f*sinf(clock3*1.6f+a.x+a.y):0;
    for(int i=0;trailLines[id][i].width;i++){
        const TrailStroke *s=&trailLines[id][i];
        float x=s->x/24.f,z=(6+s->y)/24.f,u=s->u/24.f,v=(6+s->v)/24.f;
        float w=s->width/24.f;
        float raised=.064f+.004f*s->ink+pulse+.0002f*i;
        unsigned paint=mixPaint3(ink[s->ink],ink[0],(i*7+id*3)%23);
        mould3(face,x,z,u,v,w,raised,paint);
        if(s->width>1){
            float ox=(v-z)*.012f,oz=(x-u)*.012f;
            mould3(face,x+ox,z+oz,u+ox,v+oz,.009f,raised+.003f,
                   mixPaint3(paint,ink[2],48));
        }
    }
    if(mat!=6){
        /* Riveted side brackets. Do not repurpose the fixture lighting or
           introduce flicker that could be confused with a powered relay. */
        for(int n=0;n<2;n++){
            float x=n?.91f:.09f,z=(id&1)?.98f:.48f;
            mould3(face,x,z-.055f,x,z+.055f,.042f,.051f,ink[0]);
            mould3(face,x-.012f,z,x+.012f,z,.024f,.056f,ink[2]);
        }
    }
}
/* Keep the steel finish aligned to the room on both sides of a portal. */
static void cabinSteel3(int chamberStart,float ox,float oy){
    for(int j=chamberStart;j+2<vertCount;j+=3){
        if(verts[j].mat!=VOL_SOLID)continue;
        V3 n=cross3(minus3(verts[j+1].p,verts[j].p),minus3(verts[j+2].p,verts[j].p));
        int floorFace=fabsf(n.z)>fabsf(n.x)&&fabsf(n.z)>fabsf(n.y);
        int side=fabsf(n.x)>fabsf(n.y);
        for(int k=j;k<j+3;k++){
            VolVertex *v=verts+k;
            v->mat=VOL_CABIN_STEEL;
            v->u=!floorFace&&side?v->p.y-oy:v->p.x-ox;
            v->v=floorFace?v->p.y-oy:v->p.z;
        }
    }
}
/* Clip rising slats at the lintel. */
static void cabinShutter3(float x,float y,float lift){
    if(lift>=1.f)return;
    int start=vertCount;
    for(int k=0;k<8;k++){
        float bottom=k*.155f+lift*1.25f,top=fminf(1.24f,bottom+.155f);
        if(bottom>=top)break;
        slab3(v3(x,y,(bottom+top)*.5f),.10f,ST_HALF_OPEN*2.f,top-bottom,
              k==4?0xa7753f:(k&1)?0x303938:0x343f3f,VOL_SOLID);
    }
    /* Closed exterior bypasses chamber3's material pass. Retain the steel
       grain and local UV origin as the first slat begins moving. */
    if(!air.phase && lift<=0.f)cabinSteel3(start,x-1.f,y-2.5f);
}
static void architecture3(void){
    /* Resolve sockets once per geometry pass, not once per wall face. */
    const int external=AirP6External();
    AirDoor externalDoor={0};
    const int dockVisible=external && (air.phase || isEndlessRun || currentLevel<Sys256RunLastFloor()) &&
                          AirGetDoor(air.phase>=AIR_OPEN,&externalDoor);
    const float roof=1.46f;
    const int dx[]={1,0,-1,0},dy[]={0,1,0,-1};
    int x0=0,x1=MAP_WIDTH,y0=0,y1=MAP_HEIGHT;
    /* Ordinary cells have a 21 m range. Galleries and portal previews
       use displaced origins and must retain their own visibility tests. */
    if(!gallery3 && !portalPreview3){
        int cx=(int)posX,cy=(int)posY;
        if(cx>22)x0=cx-22;
        if(cy>22)y0=cy-22;
        if(cx+23<x1)x1=cx+23;
        if(cy+23<y1)y1=cy+23;
    }
    for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++){
        if(worldMap[y][x]>0 || !near3(x+.5f,y+.5f,21) || AirChamberCell(x,y))continue;
        if(portalPreview3 && !portalCell3(x+.5f,y+.5f)){
            ++volumeCost.rejected;
            continue;
        }
        int stair=VerticalStair(x,y);
        if(stair){stairCell3(x,y,stair);continue;}
        int firstVertex=vertCount;
        int mat=SceneMaterialAt(x,y)*3;
        V3 pts[]={v3(x+1,y,0),v3(x+1,y+1,0),v3(x,y+1,0),v3(x,y,0)};
        int wet=levelEvent==EV_FLOOD&&EventWetCell(x,y);
        int family=mat/3;
        /* Stable mineral staining gathers at the foot of walls, in both renderers. */
        unsigned stain=(x*73856093u ^ y*19349663u ^ (unsigned)family*83492791u);
        int wear=6+(int)((stain>>4)&7u);
        for(int side=0;side<4;side++){
            int nx=x+dx[side],ny=y+dy[side];
            if((unsigned)nx<MAP_WIDTH && (unsigned)ny<MAP_HEIGHT && worldMap[ny][nx]>0)wear+=6;
        }
        unsigned floorPaint=mixPaint3(0xffffff,shell3[family],wear);
        quad3(pts[3],pts[0],pts[1],pts[2],wet?0x71a9ae:floorPaint,mat+1);
        if(grid257.count && near3(x+.5f,y+.5f,9)){
            if(CircuitIndependent() && !CircuitIsolated() && y*MAP_WIDTH+x==grid257.start){
                /* Flush three-way feed plate, purely visual: never a corridor obstacle. */
                slab3(v3(x+.5f,y+.5f,.008f),.28f,.21f,.009f,0x263036,VOL_SOLID);
                for(int w=0;w<3;w++){
                    float d=CircuitIsolated()?0.f:(w-1)*.065f;
                    slab3(v3(x+.5f+d,y+.5f+d,.025f),.037f,.037f,.009f,
                          CircuitPanelDone(w)?0x549b82:CircuitWireColor(w),VOL_LAMP);
                }
            }
            if(CircuitLight(x+.5f,y+.5f)>0 && ((x+y)&1)){
                slab3(v3(x+.5f,y+.5f,1.401f),.30f,.08f,.035f,0x344840,VOL_SOLID);
                slab3(v3(x+.5f,y+.5f,1.376f),.24f,.052f,.018f,0x69d4aa,VOL_LAMP);
            }
            int toward=CircuitArrow(x,y);
            for(int side=0;side<4;side++){
                int link=CircuitCable(x,y,side);
                if(!link)continue;
                if(CircuitIndependent()){
                    unsigned mask=CircuitWireMask(x,y,side);
                    /* Three offset lanes join at distinct, consistent elbow
                       centers. Shared corridor trunks never hide another wire. */
                    for(int w=0;w<3;w++)if(mask&(1u<<w)){
                        float off=CircuitIsolated()?0.f:(w-1)*.065f;
                        V3 a=v3(x+.5f+off,y+.5f+off,.021f);
                        V3 b=v3(a.x+dx[side]*.5f,a.y+dy[side]*.5f,.021f);
                        unsigned tint=CircuitPanelDone(w)?0x549b82:CircuitWireColor(w);
                        bar3(a,b,.018f,.016f,tint,VOL_LAMP,5);
                        if(toward==side && !CircuitPanelDone(w) && near3(a.x,a.y,6)){
                            float u=(float)dx[side],v=(float)dy[side];
                            V3 tip=v3(a.x+.31f*u,a.y+.31f*v,.044f);
                            for(int sign=-1;sign<=1;sign+=2){
                                V3 tail=v3(a.x+.11f*u-.137f*sign*v,a.y+.11f*v+.137f*sign*u,.044f);
                                bar3(tail,tip,.018f,.014f,0xffe6ae,VOL_LAMP,4);
                            }
                        }
                    }
                    continue;
                }
                V3 a=v3(x+.5f,y+.5f,.019f);
                V3 b=v3(a.x+dx[side]*.5f,a.y+dy[side]*.5f,.019f);
                bar3(a,b,.018f,.018f,0x232828,VOL_SOLID,5);
                V3 tick=v3(a.x+dx[side]*.31f,a.y+dy[side]*.31f,.019f);
                bar3(tick,b,.021f,.021f,link==2?0xf5ad49:0x40c6aa,VOL_LAMP,5);
            }
        }
        for(int k=0;k<4;k++)pts[k].z=roof;
        int shaft=VHCourt(x,y,0);
        if(!shaft)quad3(pts[0],pts[1],pts[2],pts[3],mixPaint3(0xd5ddf4,shell3[family],wear/2),mat+2);
        else {
            float ceiling=roof+STORY_H*(VHDeckCount()-1);
            for(int i=0;i<4;i++)pts[i].z=ceiling;
            quad3(pts[0],pts[1],pts[2],pts[3],0x655849,mat+2);
            if(!(x%2) && !(y%2)){
                block3(x+.5f,y+.5f,ceiling-.05f,.69f,.23f,.084f,0x323333);
                slab3(v3(x+.5f,y+.5f,ceiling-.1f),.57f,.12f,.018f,
                      (VHTriple()?0xe6a35a:0x97d9ed),EnvLampFeed7(x+.5f,y+.5f)>.1f?VOL_LAMP:VOL_SOLID);
            }
            continue;
        }
        float d2=Dist2(x+.5f,y+.5f,posX,posY);
        unsigned seed=(x*1567u+y*7919u+themeId*47u)*2654435761u;
        int wallCount=0;
        for(int k=0;k<4;k++){
            int xx=x+dx[k],yy=y+dy[k];
            if((unsigned)xx<MAP_WIDTH&&(unsigned)yy<MAP_HEIGHT&&!worldMap[yy][xx])continue;
            /* Aperture uses the exact P6 1F wall face, not a fake inset.
               In the maze renderer the chamber leaf & jambs now own its
               opening. All unrelated walls remain opaque. */
            if(dockVisible && externalDoor.nx==dx[k] && externalDoor.ny==dy[k] &&
               x==(int)externalDoor.x && y==(int)externalDoor.y){
                if(air.phase)continue;
                /* Solid recessed reveal. The frame straddles the shared cut
                   so grazing rays see the return, including at the threshold. */
                float face=externalDoor.x-.045f,mid=externalDoor.y;
                if(AirEntryOpening()<=0.f)cabinShutter3(externalDoor.x,mid,0.f);
                for(int j=-1;j<=1;j+=2){
                    slab3(v3(face,mid+j*(ST_HALF_OPEN+.040f),roof*.5f),.134f,.092f,roof,0x59605a,VOL_SOLID);
                    slab3(v3(face-.069f,mid+j*(ST_HALF_OPEN+.028f),.64f),.009f,.021f,1.21f,0x987347,VOL_SOLID);
                }
                slab3(v3(face,mid,(1.229f+roof)*.5f),.136f,1.06f,roof-1.229f,0x454d4a,VOL_SOLID);
                slab3(v3(face,mid,-.009f),.152f,.91f,.028f,0x646662,VOL_SOLID);
                continue;
            }
            /* Remove just the incoming west wall while the real doorway is connected. */
            if(AirNative()){
                int ox,oy;AirDockOrigin(&ox,&oy);
                if(AirChamberCell(xx,yy) && yy==oy+2 &&
                  ((xx==ox && k==0) || (xx==ox+6 && k==2 && AirArriving())))continue;
            }else if(!external && air.phase>=AIR_OPEN && k==2 && x==(int)posX && y==(int)posY)continue;
            int wm=3*SceneMaterialAt(xx,yy);
            V3 a=pts[k],b=pts[(k+1)%4];
            if(VHAperture(xx,yy)){balcony3(a,b,VHDeck(x,y));continue;}
#ifdef CANITY_WALL_BASELINE
            panel3(a,b,0,roof,mixPaint3(0xffffff,shell3[wm/3],12),wm);
#else
            cachedFinish3(x,y,k,a,b,roof,wm,wallSeed3(xx,yy,k,wm/3));
#endif
            wallCount++;
            int mark=TrailFace259(x,y,k);
            if(mark)trailRelief3(mark,a,b);
            if(d2>72)continue;
            V3 p=v3(x+.5f+dx[k]*.488f,y+.5f+dy[k]*.488f,.053f);
#ifdef CANITY_WALL_BASELINE
            float sx=dx[k]?.028f:1,sy=dy[k]?.028f:1;
            slab3(p,sx,sy,.104f,mixPaint3(0x252728,shell3[wm/3],27),VOL_SOLID);
            p.z=roof-.09f;slab3(p,sx,sy,.058f,mixPaint3(0x414345,shell3[wm/3],40),VOL_SOLID);
#else
            int tx=(int)(b.x-a.x),ty=(int)(b.y-a.y);
            int capA=!wallRunContinues3(x-tx,y-ty,dx[k],dy[k]),capB=!wallRunContinues3(x+tx,y+ty,dx[k],dy[k]);
            wallTrim3(a,b,.001f,.105f,mixPaint3(0x252728,shell3[wm/3],27),capA,capB);
            wallTrim3(a,b,roof-.119f,roof-.061f,mixPaint3(0x414345,shell3[wm/3],40),capA,capB);
#endif
            if(!storyMaterialActive && wm/3!=5)familyWall3(wm/3,a,b,roof,xx,yy,k);
            else if((seed+k)%3==0){
                float px=p.x-dx[k]*.026f,py=p.y-dy[k]*.026f;
                limb3(v3(px,py,.08f),v3(px,py,roof-.07f),.027f,.027f,0x624635);
                for(int j=0;j<3;j++)block3(px,py,.26f+j*.5f,.071f,.071f,.042f,0x918173);
            }
        }
        if(d2<80&&!storyMaterialActive&&family!=5){
            familySpan3(family,x,y,roof,seed,wallCount,wet);
        }else if(d2<80){
            if(seed%5==2)archBand3(v3(x,y+.16f,roof-.048f),v3(x+1,y+.16f,roof-.048f),.06f,v3(0,1,0),0x5a4e44);
            if(seed%7==1){
                block3(x+.5f,y+.5f,roof-.033f,.63f,.174f,.061f,0x352f2c);
                ceilingLight3(x+.5f,y+.5f,roof-.078f,.27f,.047f,mixPaint3(0x303739,lamps3[family],50));
                for(int j=0;j<4;j++)block3(x+.28f+.145f*j,y+.5f,roof-.083f,.012f,.14f,.014f,0x272729);
            }
            if(wallCount&&seed%3==0){
                V3 a=v3(x+.1f,y+.04f,roof-.02f);
                for(int j=1;j<=5;j++){
                    V3 b=v3(x+.1f+.14f*j,y+.04f+.16f*j,roof-.03f-.19f*sinf(j*.62832f));
                    limb3(a,b,.009f,.009f,0x201919);a=b;
                }
            }
            if(seed%4==0){
                for(int j=0;j<3;j++)block3(x+.21f+j*.138f,y+.35f+.081f*(j*j),.008f,.108f,.068f,.012f,j?0x776452:0x41342b);
            }
        }
        if(storyFloorTrailActive){
            int route=storyFloorTrail[y*MAP_WIDTH+x];
            for(int k=0;k<4;k++)if(route&(1<<k))
                slab3(v3(x+.5f+dx[k]*.25f,y+.5f+dy[k]*.25f,.009f),dx[k]?.51f:.052f,dy[k]?.51f:.052f,.006f,0x43869a,VOL_LAMP);
        }
        if(VerticalActive()){
            landingMark3(x,y);
            if(VerticalUpper(x,y))liftDeck3(firstVertex,STORY_H*VHDeck(x,y));
        }
    }
}
