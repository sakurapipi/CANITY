/* Equivalent classic/Web fixture volumes. Each axis-aligned emitted box has
   true ray depth and is clipped against the production wall z-buffer. The
   enclosing fixture is ordered with actors in the existing sprite queue. */
typedef struct {float x,y,z,w,d,h,d2;unsigned color;int lit;} FixtureClassicBox;
typedef struct {FixtureClassicBox b[72];int n;} FixtureClassicGroup;
static void EmitClassicFixture(void *ctx,float x,float y,float z,float w,float d,float h,unsigned color,int lit){
    FixtureClassicGroup *g=ctx;if(g->n>=72||w<=0||d<=0||h<=0)return;
    g->b[g->n++]=(FixtureClassicBox){x,y,z,w,d,h,Dist2(posX,posY,x,y),color,lit};
}
static void ClassicFixtureBox(const FixtureClassicBox *b){
    float xmin=b->x-b->w*.5f,xmax=b->x+b->w*.5f;
    float ymin=b->y-b->d*.5f,ymax=b->y+b->d*.5f;
    float inv=1.f/(planeX*dirY-dirX*planeY);
    if(!isfinite(inv))return;
    int left=renderW,right=-1,partial=0;
    for(int k=0;k<4;k++){
        float dx=(k&1?xmax:xmin)-posX,dy=(k&2?ymax:ymin)-posY;
        float ty=inv*(-planeY*dx+planeX*dy);
        if(ty<.06f){partial++;continue;}
        float tx=inv*(dirY*dx-dirX*dy);
        int x=(int)fmaxf(-renderW,fminf(renderW*2,(renderW*.5f)*(1+tx/ty)));
        if(x<left)left=x;
        if(x>right)right=x;
    }
    if(partial==4)return;
    if(partial){left=0;right=renderW-1;}
    if(left<0)left=0;
    if(right>=renderW)right=renderW-1;
    float light=fminf(1.f,fmaxf(.001f,SpriteShade(sqrtf(b->d2),.18f)*ArtPropLight(b->x,b->y)));
    if(b->lit)light=fmaxf(light,.64f);
    for(int col=left;col<=right;col++){
        float camera=2*(col+.5f)/renderW-1;
        float rx=dirX+planeX*camera,ry=dirY+planeY*camera;
        float entryDepth=.08f,exitDepth=zBuffer[col];
        int side=0;
        if(fabsf(rx)<.000001f){if(posX<xmin||posX>xmax)continue;}
        else {
            float a=(xmin-posX)/rx,c=(xmax-posX)/rx,t=fminf(a,c);
            if(t>entryDepth){entryDepth=t;side=1;}exitDepth=fminf(exitDepth,fmaxf(a,c));
        }
        if(fabsf(ry)<.000001f){if(posY<ymin||posY>ymax)continue;}
        else {
            float a=(ymin-posY)/ry,c=(ymax-posY)/ry,t=fminf(a,c);
            if(t>entryDepth){entryDepth=t;side=0;}exitDepth=fminf(exitDepth,fmaxf(a,c));
        }
        if(entryDepth>=exitDepth||entryDepth>.9999f*zBuffer[col])continue;
        float ztop=b->z+b->h*.5f,zbottom=b->z-b->h*.5f;
        int center=renderH/2+(pitchLookEnabled?horizon:0);
        float topNear=(.5f-ztop)*renderH/entryDepth,topFar=(.5f-ztop)*renderH/exitDepth;
        float botNear=(.5f-zbottom)*renderH/entryDepth,botFar=(.5f-zbottom)*renderH/exitDepth;
        int ya=center+(int)fminf(topNear,topFar),yb=center+(int)fmaxf(botNear,botFar);
        if(ya<0)ya=0;
        if(yb>=renderH)yb=renderH-1;
        float shade=light*(side?.86f:1.f);
        unsigned tone=((unsigned)((b->color>>16&255)*shade)<<16)|
                      ((unsigned)((b->color>>8&255)*shade)<<8)|(unsigned)((b->color&255)*shade);
        for(int y=ya;y<=yb;y++)PutPixel(col,y,tone);
    }
}
static void DrawClassicFixtures(FixtureClassicGroup *g){
    for(int i=1;i<g->n;i++){
        FixtureClassicBox v=g->b[i];int j=i-1;
        while(j>=0&&g->b[j].d2<v.d2){g->b[j+1]=g->b[j];--j;}
        g->b[j+1]=v;
    }
    for(int i=0;i<g->n;i++)ClassicFixtureBox(&g->b[i]);
}
static void DrawClassicContainer(const Container *c,int idx){
    FixtureClassicGroup g={0};int theme=SceneMaterialAt((int)c->x,(int)c->y);
    const SpatialAnchor *a=SpatialAnchorFind(ANCHOR_CONTAINER,idx);
    float range=levelEvent==EV_FOG?1.9f:levelEvent==EV_BLACKOUT?1.7f:3.6f;
    int lit=!c->searched&&Dist2(posX,posY,c->x,c->y)<range*range&&HasLOS(posX,posY,c->x,c->y);
    FixtureContainerGeometry(EmitClassicFixture,&g,c,a,Env256ContainerArchetypeFor(theme,c->content,idx),
        g_c256.mapGenVersion==CANITY_MAPGEN_256_DENSE?theme:-1,
        Dist2(posX,posY,c->x,c->y)<30.25f,lit,0xb3d0b6);
    DrawClassicFixtures(&g);
}
static void DrawClassicHide(const HideSpot *h,int idx){
    FixtureClassicGroup g={0};int theme=SceneMaterialAt((int)h->x,(int)h->y);
    FixtureHideGeometry(EmitClassicFixture,&g,h->x,h->y,SpatialAnchorFind(ANCHOR_HIDESPOT,idx),
                        Env256HideArchetypeFor(theme,idx),Env256HideVisualStateAt(idx),
                        g_c256.mapGenVersion==CANITY_MAPGEN_256_DENSE,
                        Dist2(posX,posY,h->x,h->y)<30.25f);
    DrawClassicFixtures(&g);
}
#define FIXTURE_DRAW_ENTRY 25
static void DrawClassicEnvironment(int idx){
    const EnvWorldObject *o=Env256WorldObjectAt(idx);
    FixtureClassicGroup g={0};if(!o||!o->active)return;
    FixtureEnvGeometry(EmitClassicFixture,&g,o,Dist2(posX,posY,o->x,o->y)<30.25f,(float)g_timeSec,SceneMaterialAt((int)o->x,(int)o->y));
    DrawClassicFixtures(&g);
}

static void DrawClassicFeeder(int i){
    Relay257 r=grid257.panel[i];
    SpatialAnchor mount={.x=r.x,.y=r.y,.recess=r.recess,.yawDeg=90.f*r.face,
                         .mountLayer=MOUNT_WALL_INSET,.supportKind=SUPPORT_WALL_INSET};
    FixtureClassicGroup g={0};
    FixtureBreakerGeometry(EmitClassicFixture,&g,r.x,r.y,&mount,CircuitPanelDone(i),SceneMaterialAt((int)r.x,(int)r.y));
    DrawClassicFixtures(&g);
}
static int DrawClassicRecessBreaker(void){
    const SpatialAnchor *a=SpatialAnchorFind(ANCHOR_BREAKER,0);
    if(!a||!a->recess)return 0;
    FixtureClassicGroup g={0};FixtureBreakerGeometry(EmitClassicFixture,&g,breaker.x,breaker.y,a,breakerOpen,SceneMaterialAt((int)breaker.x,(int)breaker.y));DrawClassicFixtures(&g);return 1;
}
