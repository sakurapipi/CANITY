/* CANITY 2.53. World-space triangle builder shared by the hardware and CPU paths.
   Player coordinates and deterministic game RNG are never modified here. */
#include "volume.h"
typedef VolPoint V3;
static VolVertex *verts;
static int vertCount,vertCapacity,sceneFailed,sceneActive;
static VolView camera3;
static float clock3;
static const float tau3=6.283185307f;
static V3 v3(float x,float y,float z){return (V3){x,y,z};}
static V3 plus3(V3 a,V3 b){return v3(a.x+b.x,a.y+b.y,a.z+b.z);}
static V3 minus3(V3 a,V3 b){return v3(a.x-b.x,a.y-b.y,a.z-b.z);}
static V3 times3(V3 a,float b){return v3(a.x*b,a.y*b,a.z*b);}
static float dot3(V3 a,V3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static V3 cross3(V3 a,V3 b){return v3(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x);}
static V3 unit3(V3 a){return times3(a,1/sqrtf(fmaxf(1e-12f,dot3(a,a))));}
static int near3(float x,float y,float radius){
    float dx=x-posX,dy=y-posY;
    return dx*dx+dy*dy<radius*radius && dx*dirX+dy*dirY> -1.6f;
}
static void quad3(V3 a,V3 b,V3 c,V3 d,unsigned rgb,int mat){
    if(sceneFailed)return;
    if(vertCount+6>vertCapacity){
        int cap=vertCapacity?vertCapacity*2:65536;
        if(cap>2097152){sceneFailed=1;return;}
        VolVertex *buf=realloc(verts,sizeof(*buf)*cap);
        if(!buf){sceneFailed=1;return;}
        verts=buf;vertCapacity=cap;
    }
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
static void bar3(V3 a,V3 b,float r,float end,unsigned col,int mat,int sides){
    V3 axis=unit3(minus3(b,a));
    V3 u=unit3(cross3(axis,fabsf(axis.z)>.91f?v3(0,1,0):v3(0,0,1)));
    V3 v=cross3(axis,u),last=u;
    for(int k=1;k<=sides;k++){
        float angle=k*tau3/sides;
        V3 next=k==sides?u:plus3(times3(u,cosf(angle)),times3(v,sinf(angle)));
        V3 A=plus3(a,times3(last,r)),B=plus3(a,times3(next,r));
        V3 C=plus3(b,times3(next,end)),D=plus3(b,times3(last,end));
        quad3(A,B,C,D,col,mat);
        if(r>0)quad3(a,A,B,a,col,mat);
        if(end>0)quad3(b,D,C,b,col,mat);
        last=next;
    }
}
static void limb3(V3 a,V3 b,float r,float end,unsigned col){
    bar3(a,b,r,end,col,VOL_SOLID,6);
}
static void bulb3(V3 p,float rx,float ry,float rz,unsigned col,int mat){
    V3 a=v3(0,0,0),b=a,c=a;
    for(int i=0;i<=8;i++){
        float x=rx*cosf(i*tau3/8),y=ry*sinf(i*tau3/8);
        V3 d=plus3(p,v3(x*.68f,y*.68f,-rz*.72f)),e=plus3(p,v3(x,y,0)),f=plus3(p,v3(x*.73f,y*.73f,rz*.61f));
        if(i){
            V3 lo=plus3(p,v3(0,0,-rz)),hi=plus3(p,v3(0,0,rz));
            quad3(lo,a,d,lo,col,mat);quad3(a,b,e,d,col,mat);quad3(b,c,f,e,col,mat);quad3(hi,c,f,hi,col,mat);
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
static void architecture3(void){
    const float roof=1.46f;
    const int dx[]={1,0,-1,0},dy[]={0,1,0,-1};
    for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++){
        if(worldMap[y][x]>0||!near3(x+.5f,y+.5f,21))continue;
        int mat=SceneMaterialAt(x,y)*3;
        V3 pts[]={v3(x+1,y,0),v3(x+1,y+1,0),v3(x,y+1,0),v3(x,y,0)};
        int wet=levelEvent==EV_FLOOD&&EventWetCell(x,y);
        quad3(pts[3],pts[0],pts[1],pts[2],wet?0x669fba:0xffffff,mat+1);
        for(int k=0;k<4;k++)pts[k].z=roof;
        quad3(pts[0],pts[1],pts[2],pts[3],0xd5ddf4,mat+2);
        float d2=Dist2(x+.5f,y+.5f,posX,posY);
        unsigned seed=(x*1567u+y*7919u+themeId*47u)*2654435761u;
        int wallCount=0;
        for(int k=0;k<4;k++){
            int xx=x+dx[k],yy=y+dy[k];
            if((unsigned)xx<MAP_WIDTH&&(unsigned)yy<MAP_HEIGHT&&!worldMap[yy][xx])continue;
            int wm=3*SceneMaterialAt(xx,yy);
            V3 a=pts[k],b=pts[(k+1)%4];
            panel3(a,b,0,roof,0xffffff,wm);
            wallCount++;
            if(d2>72)continue;
            V3 p=v3(x+.5f+dx[k]*.488f,y+.5f+dy[k]*.488f,.053f);
            float sx=dx[k]?.028f:1,sy=dy[k]?.028f:1;
            slab3(p,sx,sy,.104f,0x302e2e,VOL_SOLID);
            p.z=roof-.09f;slab3(p,sx,sy,.058f,0x4c4540,VOL_SOLID);
            if((seed+k)%3==0){
                float px=p.x-dx[k]*.026f,py=p.y-dy[k]*.026f;
                limb3(v3(px,py,.08f),v3(px,py,roof-.07f),.027f,.027f,0x624635);
                for(int j=0;j<3;j++)block3(px,py,.26f+j*.5f,.071f,.071f,.042f,0x918173);
            }
        }
        if(d2<80){
            if(seed%7==1){
                block3(x+.5f,y+.5f,roof-.033f,.63f,.174f,.061f,0x352f2c);
                slab3(v3(x+.5f,y+.5f,roof-.069f),.54f,.094f,.018f,seed%4?0x608687:0xb65732,VOL_LAMP);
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
    }
}
