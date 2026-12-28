/* Steel stairwells. Geometry is authored in absolute height here;
   ordinary architecture is translated once per cell, never per camera ray. */
static void liftDeck3(int first,float z){
    if(z>0)for(int i=first;i<vertCount;i++)verts[i].p.z+=z;
}
static V3 stairPoint3(int x,int y,int east,float u,float t,float z){
    return v3(x+(east?t:u),y+(east?u:t),z);
}
static void stairCell3(int x,int y,int id){
    int landing=!VHTriple() && id==VH_WEST && x==14 && y==20;
    int east=VHTriple()?id<3:id==VH_WEST && x<14;
    float rise=landing?0:STORY_H*.25f;
    float base=VerticalHeight(x+.5f,y+.5f)-rise*.5f;
    unsigned stripe=id==VH_EAST?0xffb754:0x65d9d4;
    const int count=landing?1:5;
    /* The camera rides the continuous support plane through the centre
       of each tread. Edge caps seal each step against the following one. */
    for(int k=0;k<count;k++){
        float a=k/(float)count,b=(k+1)/(float)count,h=base+rise*(a+b)*.5f;
        V3 p=stairPoint3(x,y,east,.5f,(a+b)*.5f,h-.068f);
        slab3(p,east?b-a:1.f,east?1.f:b-a,.136f,k%2?0x495052:0x41484b,VOL_SOLID);
        if(!landing){
            p=stairPoint3(x,y,east,.5f,a+.016f,h+.002f);
            slab3(p,east?.026f:.92f,east?.92f:.026f,.004f,0x928468,VOL_SOLID);
            for(int s=0;s<2;s++){
                p=stairPoint3(x,y,east,.105f+.79f*s,a+.017f,h+.005f);
                slab3(p,east?.022f:.09f,east?.09f:.022f,.006f,stripe,VOL_LAMP);
            }
        }
    }
    V3 p[4];
    for(int k=0;k<4;k++){
        float u=k==1||k==2,t=k>=2;
        p[k]=stairPoint3(x,y,east,u,t,base+t*rise+1.46f);
    }
    /* The open flight shares one overhead plane with its upper landing.
       Keep RC1 saves on the original inclined roof. */
    V3 roof[4];
    float ceiling=VHCeiling(x+.5f,y+.5f);
    for(int k=0;k<4;k++){
        roof[k]=p[k];
        if(VHOpen())roof[k].z=ceiling;
    }
    quad3(roof[0],roof[1],roof[2],roof[3],0x384145,VOL_SOLID);
    for(int side=0;side<4;side++){
        V3 a=p[side],b=p[(side+1)%4];
        float dx=b.x-a.x,dy=b.y-a.y;
        float nx=x+.5f-(a.x+b.x)*.5f,ny=y+.5f-(a.y+b.y)*.5f;
        int ax=x-(int)(nx*2),ay=y-(int)(ny*2);
        if(VHOpen() && !VerticalStair(ax,ay) && fminf(a.z,b.z)<ceiling-.001f){
            V3 c=roof[(side+1)%4],d=roof[side];
            quad3(a,b,c,d,0x4b5457,VOL_SOLID);
            V3 trim=v3(.035f*nx,.035f*ny,-.035f);
            bar3(plus3(c,trim),plus3(d,trim),.034f,.034f,0x262e31,VOL_SOLID,5);
        }
        if(!worldMap[ay][ax])continue;
        V3 low=a,high=b;low.z-=1.61f;high.z-=1.61f;
        quad3(low,high,b,a,0x687175,VOL_SOLID);
        for(int j=0;j<3;j++){
            float z=j==0?1.30f:j==1?.87f:.14f;
            V3 u=plus3(a,v3(nx*.12f,ny*.12f,-z));
            V3 v=plus3(b,v3(nx*.12f,ny*.12f,-z));
            bar3(u,v,j==1?.024f:.014f,j==1?.024f:.014f,j==1?0x96734a:0x242e32,VOL_SOLID,6);
        }
        for(int k=0;k<2;k++){
            V3 mount=plus3(a,v3(nx*.12f+dx*(.18f+.64f*k),ny*.12f+dy*(.18f+.64f*k),
                         -.87f+(b.z-a.z)*(.18f+.64f*k)));
            limb3(mount,plus3(mount,v3(-nx*.12f,-ny*.12f,-.12f)),.015f,.015f,0x282d30);
        }
        /* Broken-line inset keeps each flight identifiable in blackout. */
        V3 mid=plus3(times3(plus3(a,b),.5f),v3(.02f*nx,.02f*ny,-.39f));
        V3 w=v3(dx*.19f,dy*.19f,(b.z-a.z)*.19f);
        bar3(minus3(mid,w),plus3(mid,w),.013f,.013f,stripe,VOL_LAMP,5);
    }
}
/* Equipment stays in camera space. A continuous extension along the shaft
   prevents a shoulder over the handrail snapping to another level. */
static void supportObjects3(int first){
    if(!VerticalActive())return;
    for(int i=first;i<vertCount;i++){
        V3 *v=&verts[i].p;
        float x=v->x,y=v->y;
        if(!VHTriple() && x>20.65f && x<22.35f && y>=12 && y<16)x=21.5f;
        if(!VHTriple() && y>19.65f && y<21 && x>=12 && x<14)y=20.5f;
        if(!VHTriple() && x>13.65f && x<15.35f && y>=21 && y<23)x=14.5f;
        v->z+=VerticalHeight(x,y);
    }
}

/* Threshold chevrons point into the shaft. One or two overhead strips
   mark the destination even for players who cannot distinguish colours. */
static void landingMark3(int x,int y){
    int east=x==21 && (y==11 || y==16);
    int west=(x==11 && y==20) || (x==14 && y==23);
    int up=y==11 || y==20;
    float vx=x==11,vy=vx?0:(up?1:-1);
    if(VHTriple()){
        east=(y==4||y==13) && (x==15||x==20);
        west=(x==22||x==32) && (y==15||y==20);
        up=east?x==15:y==15;
        vx=east?(up?1:-1):0;vy=west?(up?1:-1):0;
    }
    if(!east && !west)return;
    unsigned stripe=east?0xffb754:0x65d9d4;
    V3 p=v3(x+.5f,y+.5f,.014f),f=v3(vx,vy,0),s=v3(-vy,vx,0);
    for(int n=0;n<2;n++){
        V3 tip=plus3(p,times3(f,.08f+n*.24f));
        for(int side=-1;side<=1;side+=2){
            V3 root=plus3(plus3(tip,times3(f,-.15f)),times3(s,.21f*side));
            bar3(tip,root,.014f,.014f,stripe,VOL_LAMP,5);
        }
    }
    V3 head=plus3(plus3(p,times3(f,.45f)),v3(0,0,1.27f));
    slab3(head,vx?.045f:.86f,vx?.86f:.045f,.138f,0x252b30,VOL_SOLID);
    for(int i=0;i<1+up;i++){
        V3 c=plus3(plus3(head,times3(s,up?.093f*(2*i-1):0)),times3(f,-.028f));
        slab3(c,.042f,.042f,.09f,stripe,VOL_LAMP);
    }
}

/* Render the exposed slab edge, not an opaque maze wall. */
static void balcony3(V3 a,V3 b,int deck){
    V3 d=minus3(b,a);
    a.z=b.z=0;
    panel3(a,b,-.24f,0,0x443d36,VOL_SOLID);
    unsigned brass=deck==2?0xb08b64:0x7e8889;
    for(int i=0;i<=2;i++){
        V3 c=plus3(a,times3(d,i*.5f)); c.z=.01f;
        limb3(c,plus3(c,v3(0,0,.47f)),.021f,.016f,brass);
    }
    for(int i=0;i<2;i++){
        a.z=b.z=i?.48f:.19f;
        limb3(a,b,.02f,.02f,i?brass:0x403e38);
    }
    a.z=b.z=-.057f;
    bar3(plus3(a,times3(d,.24f)),plus3(a,times3(d,.76f)),.012f,.012f,
         deck==1?0x73babe:0xd7934f,VOL_LAMP,5);
}
/* The clipped atlas is solely the motion graph. Adjacent galleries are
   drawn through their common aperture in the observer's coordinates.
   Solid floors, reveals and ceilings remain in the same depth buffer. */
static void projectGallery3(void){
    if(!gallery3)return;
    int deck=VHDeck((int)posX,(int)posY),a,b;
    VHOffset(deck,&a,&b);
    for(int i=0;i+2<vertCount;i+=3){
        const V3 p=verts[i].p,q=verts[i+1].p,r=verts[i+2].p;
        int x=(int)floorf((p.x+q.x+r.x)/3),y=(int)floorf((p.y+q.y+r.y)/3);
        int n=VHDeck(x,y);
        if(n==deck || !VHCourt(x,y,3))continue;
        int u,v;VHOffset(n,&u,&v);
        for(int j=i;j<i+3;j++){
            verts[j].p.x+=a-u;
            verts[j].p.y+=b-v;
        }
    }
}
