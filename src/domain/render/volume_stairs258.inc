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
    unsigned stripe=id%2?0xffb754:0x65d9d4;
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
    const int triple=VHTriple();
    for(int i=first;i<vertCount;i++){
        V3 *v=&verts[i].p;
        float x=v->x,y=v->y;
        if(!triple && x>20.65f && x<22.35f && y>=12 && y<16)x=21.5f;
        if(!triple && y>19.65f && y<21 && x>=12 && x<14)y=20.5f;
        if(!triple && x>13.65f && x<15.35f && y>=21 && y<23)x=14.5f;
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
    int flight=VerticalStair(x+(int)vx,y+(int)vy);
    unsigned stripe=flight%2?0xffb754:0x65d9d4;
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
    if(VHSeries()){
        /* Punch marks repeat the map flight number at both thresholds. */
        for(int j=0;j<flight;j++){
            V3 hole=plus3(plus3(head,times3(s,-.355f+j*.064f)),times3(f,-.032f));
            slab3(hole,.034f,.034f,.053f,stripe,VOL_LAMP);
        }
        V3 leg=plus3(head,times3(s,.39f));
        slab3(plus3(leg,v3(0,0,-.59f)),.055f,.055f,1.27f,
              flight%2?0xb9c0bf:0x473b33,VOL_SOLID);
    }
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
        limb3(c,plus3(c,v3(0,0,VH_RAIL_TOP-.01f)),.021f,.016f,brass);
    }
    for(int i=0;i<2;i++){
        a.z=b.z=i?VH_RAIL_TOP:VH_RAIL_LOW;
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
    for(int i=0;i+2<vertCount;i+=3){
        const V3 p=verts[i].p,q=verts[i+1].p,r=verts[i+2].p;
        int x=(int)floorf((p.x+q.x+r.x)/3),y=(int)floorf((p.y+q.y+r.y)/3);
        if((unsigned)x>=MAP_WIDTH || (unsigned)y>=MAP_HEIGHT)continue;
        GalleryShift3 shift=galleryShift3[y][x];
        if(!shift.dx && !shift.dy)continue;
        for(int j=i;j<i+3;j++){
            verts[j].p.x+=shift.dx;
            verts[j].p.y+=shift.dy;
        }
    }
}

/* Emblems are built in the observer's space after deck projection. Keep
   struts on the rim and hardware above head height, never in the main path. */
static void storyGlyph3(float x,float y,float z,int digit,float r,unsigned ink){
    static const unsigned bits[]={63,6,91,79,102,109,125,7,127,111};
    static const int seg[][4]={{-1,2,1,2},{1,2,1,0},{1,0,1,-2},{1,-2,-1,-2},{-1,-2,-1,0},{-1,0,-1,2},{-1,0,1,0}};
    for(int k=0;k<7;k++)if(bits[digit]&(1u<<k)){
        const int *s=seg[k];
        bar3(v3(x,y-r*s[0],z+r*s[1]),v3(x,y-r*s[2],z+r*s[3]),r*.15f,r*.15f,ink,VOL_LAMP,5);
    }
}
static void sectorMark3(void){
    if(!gallery3 || !VHSeries() || air.phase)return;
    float x,y;
    VHCenter(VHDeck((int)posX,(int)posY),&x,&y);
    float edge=VHCompactLayout()?(VHTriple()?1.5f:1.f):(VHTriple()?2.5f:2.f);
    float top=VHDeckCount()*STORY_H-.24f;
    int slot=VHSlot(currentLevel);
    /* No bright decoy silhouettes. Depth is resolved by the ordinary solid mesh. */
    if(slot==3){
        float cx=x-edge+.16f,cy=y+edge-.16f;
        bar3(v3(cx,cy,STORY_H-.16f),v3(cx,cy,top),.095f,.065f,0x425359,VOL_SOLID,8);
        for(int i=0;i<7;i++){
            float t=i*tau3/7.f;
            unsigned lit=cosf(t-clock3*1.3f)>.62f;
            float a=cx+.135f*cosf(t),b=cy+.135f*sinf(t);
            bar3(v3(a,b,1.64f),v3(a,b,2.32f),.055f,.041f,
                 lit?0xbbf6ff:0x597582,lit?VOL_LAMP:VOL_SOLID,6);
            bar3(v3(a,b,1.61f),v3(a,b,1.35f-.08f*(i%3)),.041f,.003f,0xbad0d6,VOL_SOLID,5);
        }
        for(int i=0;i<2;i++)slab3(v3(cx,cy,1.60f+.76f*i),.48f,.48f,.085f,0x59747d,VOL_SOLID);
    }else if(slot==4){
        for(int i=0;i<3;i++){
            float cy=y-edge+.22f+i*.23f,cx=x-edge+.14f;
            bar3(v3(cx,cy,1.45f),v3(cx,cy,top),.073f,.073f,i?0x879592:0x954e35,VOL_SOLID,8);
            bar3(v3(cx,cy,1.45f),v3(cx-.78f,cy,1.36f),.074f,.074f,0x849391,VOL_SOLID,8);
            for(int k=0;k<4;k++)slab3(v3(cx,cy,1.52f+k*.35f),.17f,.18f,.047f,k==2?0x8fd9d1:0xd8d6c5,k==2?VOL_LAMP:VOL_SOLID);
        }
        for(int i=0;i<10;i++){
            V3 a=v3(x-edge+.06f+.045f*(i%2),y+.52f+i*.117f,1.43f);
            V3 b=plus3(a,v3(.045f*(i%2?1:-1),.118f,0));
            panel3(a,b,.89f+.025f*(i%3),1.43f,i%2?0x617879:0x99a9a3,VOL_SOLID);
        }
    }else if(slot==6){
        for(int i=0;i<3;i++){
            float cy=y-edge+.24f+.19f*i,cx=x+edge-.11f;
            int done=CircuitPanelDone(i);
            unsigned ink=CircuitWireColor(i);
            bar3(v3(cx,cy,1.41f),v3(cx,cy,top),.058f,.058f,done?ink:0x43392d,done?VOL_LAMP:VOL_SOLID,7);
            for(int j=0;j<2;j++){
                float h=STORY_H*(j+1);
                for(int n=0;n<=i;n++)slab3(v3(cx,cy,h+.079f*n),.16f,.16f,.036f,ink,VOL_LAMP);
            }
        }
        for(int n=0;n<3;n++){
            float z=top-n*STORY_H-.08f;
            slab3(v3(x,y-edge+.09f,z),edge*2,.16f,.15f,0x674630,VOL_SOLID);
            for(int i=-1;i<=1;i+=2)bar3(v3(x+i*edge,y-edge+.09f,z-.48f),
                 v3(x+i*(edge-.67f),y-edge+.09f,z),.083f,.083f,0x795037,VOL_SOLID,4);
        }
    }else if(slot==7){
        float pulse=powf(.5f+.5f*sinf(clock3*tau3*Env256F7HeartBpm()/60.f),5.f);
        for(int i=0;i<7;i++){
            float dy=y-1.53f+.47f*i,wide=.23f+.18f*sinf(i*.54f)+.05f*pulse;
            V3 a=v3(x+edge,dy,top),b=v3(x+edge-wide,dy+.07f,top-.42f),c=v3(x+edge-.06f,dy+.19f,1.85f+.047f*i);
            bar3(a,b,.107f,.081f,0xa58c6d,VOL_SOLID,7);
            bar3(b,c,.081f,.022f,0x815045,VOL_SOLID,7);
        }
        float size=.15f+.046f*pulse;
        bar3(v3(x+edge-.23f,y,2.02f),v3(x+edge-.23f,y,2.68f),size*.6f,size,
             mixPaint3(0x6c1e21,0xf6573c,(int)(pulse*100)),VOL_LAMP,9);
    }else if(slot==8){
        float cx=x+edge-.085f,h=2*STORY_H+.25f;
        int effect=Env256F8Remaining()>0?Env256F8UsedController():0;
        unsigned ink=effect==F8_CTRL_LURE?0xffbf58:effect==F8_CTRL_LOCKDOWN?0xff7457:
            effect==F8_CTRL_POWER?0x98dfff:breakerOpen?0x6ddab3:0xc7c0ac;
        slab3(v3(cx,y,h),.10f,1.02f,.51f,0x272d32,VOL_SOLID);
        storyGlyph3(cx-.066f,y+.26f,h,0,.09f,ink);
        storyGlyph3(cx-.066f,y,h,8,.09f,ink);
        for(int k=-1;k<=1;k+=2){
            bar3(v3(cx-.07f,y-.30f,h+.12f),v3(cx-.07f,y-.30f+k*.094f,h),.018f,.018f,ink,VOL_LAMP,5);
            slab3(v3(cx,y+k*.54f,h+.37f),.08f,.057f,.84f,ink,VOL_LAMP);
        }
    }
}
