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
static void tri3(SoftVert a,SoftVert b,SoftVert c,unsigned rgb,unsigned mat){
    int hand=mat==VOL_HAND||mat==VOL_HAND_LIT;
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
                    if((unsigned)sx<TORCH_SIZE&&(unsigned)sy<TORCH_SIZE&&torchDepth[sy*TORCH_SIZE+sx]>z*1.026f+.003f)
                        gain*=.29f;
                }
                float mist=camera3.haze[3]/(camera3.haze[3]+z);
                gain*=1-mist;
                fog=((unsigned)(camera3.haze[0]*255*mist)<<16)|((unsigned)(camera3.haze[1]*255*mist)<<8)|(unsigned)(camera3.haze[2]*255*mist);
            }
            if(mat<21){
                int tx=(int)((A*a.u+B*b.u+C*c.u)*127/z)&127;
                int ty=(int)((A*a.v+B*b.v+C*c.v)*127/z)&127;
                color=sceneTexture[mat/3][mat%3][ty][tx];
                unsigned noise=(tx*143719u+ty*65413u)^(tx*ty*21613u);
                gain*=.76f+(noise&31)*.005f;
                if(mat%3==0&&(ty<12||ty>115))gain*=.67f;
                if(rgb!=0xffffff)color=((((color>>16)*(rgb>>16))>>8)<<16)|
                    (((((color>>8)&255)*((rgb>>8)&255))>>8)<<8)|(((color&255)*(rgb&255))>>8);
            }
            if(mat==VOL_FLESH)gain*=.56f;
            image3[i]=softColor3(color,gain,fog);
        }
    }
}
static int software3(void){
    if(!depth3)depth3=malloc(sizeof(float)*SOFT_W*SOFT_H);
    if(!image3)image3=malloc(sizeof(unsigned)*SOFT_W*SOFT_H);
    if(!depth3||!image3)return 0;
    float scale=fminf(1,fminf((float)SOFT_W/renderW,(float)SOFT_H/renderH));
    sw3=(int)fmaxf(1,renderW*scale);sh3=(int)fmaxf(1,renderH*scale);
    memset(depth3,0,sw3*sh3*sizeof *depth3);memset(image3,0,sw3*sh3*sizeof *image3);
    V3 eye=v3(posX,posY,camera3.eye[2]);
    if(gammaUsed3!=camera3.tone[3]){
        gammaUsed3=camera3.tone[3];
        for(int i=0;i<256;i++)gamma3[i]=(unsigned char)(255*powf(i/255.f,gammaUsed3)+.5f);
    }
    int width=sw3,height=sh3;
    for(torchPass=camera3.tone[2]>0;torchPass>=0;torchPass--){
    sw3=torchPass?TORCH_SIZE:width;sh3=torchPass?TORCH_SIZE:height;
    if(torchPass)memset(torchDepth,0,sizeof torchDepth);
    for(int j=0;j<vertCount;j+=3){
        VolVertex *p=verts+j;
        int hand=p->mat==VOL_HAND||p->mat==VOL_HAND_LIT;
        if((torchPass&&hand)||p->mat==VOL_DARK)continue;
        SoftVert in[3],out[4];
        V3 normal=unit3(cross3(minus3(p[1].p,p[0].p),minus3(p[2].p,p[0].p)));
        int n=0;
        for(int k=0;k<3;k++){
            V3 d=hand?p[k].p:minus3(p[k].p,eye);
            float f=d.x*dirX+d.y*dirY,cs=camera3.lens[2],sn=camera3.lens[3];
            V3 q=hand?d:v3(d.y*dirX-d.x*dirY,d.z*cs-f*sn,f*cs+d.z*sn);
            if(torchPass){q.x-=.105f;q.y+=.098f;in[k]=(SoftVert){q,0,0,0};continue;}
            float r=sqrtf(dot3(d,d))+.0001f;
            float cone=sat3((q.z/r-.58f)*2.45f);
            float gain=hand?.83f:.146f+camera3.tone[2]*(.12f+1.62f*cone*cone)/(1+.135f*r+.06f*r*r);
            if(!hand)for(int l=0;l<4;l++){
                float *light=camera3.light[l];
                if(light[3]>0){
                    V3 delta=minus3(p[k].p,v3(light[0],light[1],light[2]));
                    gain+=light[3]/(.24f+dot3(delta,delta));
                }
            }
            gain*=.38f+.80f*fabsf(dot3(normal,d))/r;
            if(p->mat==VOL_LAMP||p->mat==VOL_HAND_LIT)gain=1.3f;
            if(!hand)for(int l=0;l<4;l++){
                float *sm=camera3.smoke[l];
                if(sm[3]>0){
                    V3 s=minus3(v3(sm[0],sm[1],sm[2]),eye);
                    V3 off=minus3(s,times3(d,sat3(dot3(s,d)/(r*r))));
                    float opacity=sat3(sm[3]*(1-.24f*dot3(off,off)));
                    gain+=(.11f-gain)*opacity;
                }
            }
            in[k]=(SoftVert){q,p[k].u,p[k].v,gain};
        }
        for(int k=0;k<3;k++){
            SoftVert a=in[k],b=in[(k+1)%3];
            if(a.c.z>=.018f)out[n++]=a;
            if((a.c.z>=.018f)!=(b.c.z>=.018f))out[n++]=clip3(a,b);
        }
        for(int k=2;k<n;k++)tri3(out[0],out[k-1],out[k],p->rgb,p->mat);
    }
    }
    for(int y=0;y<renderH;y++){
        int source=(y*sh3/renderH)*sw3;
        for(int x=0;x<renderW;x++)pixels[y*renderW+x]=image3[source+x*sw3/renderW];
    }
    return 1;
}
static int scene3(int lightOn){
    sceneActive=0;
    if(!load3()||renderW<1||renderH<1)return 0;
    sceneActive=1;vertCount=sceneFailed=0;
    clock3=(float)g_timeSec;
    float theta=pitchLookEnabled?pitchRatio*VOLUME_LOOK_RADIANS:0;
    float plane=fmaxf(.12f,sqrtf(planeX*planeX+planeY*planeY));
    int blood=levelEvent==EV_BLOOD_MOON;
    camera3=(VolView){
        .eye={posX,posY,.704f,clock3},
        .lens={dirX,dirY,cosf(theta),sinf(theta)},
        .tone={1/plane,renderW/(plane*renderH),lightOn?perception.flicker*(levelEvent==EV_BLACKOUT?.55f:1):0,
               1/fmaxf(.65f,fminf(1.6f,gammaValue))},
        .haze={blood?.24f:.036f,blood?.035f:.057f,blood?.044f:.072f,levelEvent==EV_FOG?.24f:.068f}
    };
    for(int x=0;x<renderW;x++)CastWallRay(x);
    architecture3();scenery3();walkers3();effects3();hands3();
    if(!sceneFailed&&vertCount>0){
        if(PlatVolumeDraw(verts,vertCount,&camera3,&sceneTexture[0][0][0][0],s_wallAtlasGeneration,pixels,renderW,renderH))return 1;
        if(software3())return 1;
    }
    sceneActive=0;
    return 0;
}
