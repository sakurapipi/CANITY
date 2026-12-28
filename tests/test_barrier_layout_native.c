/* Real runtime regression for layout-257 shutters and curtains. The
   controlled map reuses the existing isolated RC2 arena startup and the
   public environment save-wire / E-interaction entry points. */
#define main base_rc2_main
#include "test_rc2_256_native.c"
#undef main
#include "barrier_geometry.h"
#include "ai_steering.h"
#include "ai_common.h"
#include "player_tick.h"
#include "hatch.h"
#include "core_rng.h"

static int fixture(EnvObjectKind k){
    for(int i=0;i<Env256WorldObjectCount();i++)
        if(Env256WorldObjectAt(i)->kind==k)return i;
    return -1;
}
static unsigned point(float x,float y){return (unsigned)(x*100+.5f)|((unsigned)(y*100+.5f)<<16);}
static float side(const EnvBarrierGeometry *g,float x,float y){
    return (x-g->x)*(-g->axisY)+(y-g->y)*g->axisX;
}
static void at(const EnvBarrierGeometry *g,float n,float w,float *x,float *y){
    *x=g->x-n*g->axisY+w*g->axisX;*y=g->y+n*g->axisX+w*g->axisY;
}
static void playerAt(const EnvBarrierGeometry *g,float n,float w,int direction){
    at(g,n,w,&posX,&posY);dirX=-g->axisY*direction;dirY=g->axisX*direction;
}
static int prepare(int version,int railY,unsigned save[ENV256_SAVE_WORDS]){
    SetupFlatArena(2,0);g_c256.mapGenVersion=version;roomTheme.active=0;
    hideSpotCount=0;roomPropCount=0;hatchCount=0;containerCount=0;
    CollectorReset();ScavengerReset();Env256ResetRun();Pred256ResetRun();
    ProtocolBegin(0,1);ClearFx();playerInSafe=0;holdingNow=0;cranking=0;lockActive=0;
    posX=7.5f;posY=10.5f;exitX=30.5f;exitY=30.5f;
    Env256BuildFloor(2,HATCH_STORAGE);Env256Capture(save);
    if(fixture(ENV_OBJ_ROLL_SHUTTER)<0||fixture(ENV_OBJ_ISO_CURTAIN)<0)return 0;
    /* Put generated, already valid fixture instances at controlled points.
       Keep the normal save/import path, direction encoding, and E checks. */
    for(int i=0;i<Env256WorldObjectCount();i++){
        const EnvWorldObject *o=Env256WorldObjectAt(i);
        unsigned *q=save+16+6*o->kind;
        q[0]=point(3.5f+i*3.f,3.5f);q[1]=q[2]=q[3]=0;
        q[5]=railY?3:1;
        if(o->kind==ENV_OBJ_ROLL_SHUTTER)q[0]=point(16.5f,16.5f);
        if(o->kind==ENV_OBJ_ISO_CURTAIN)q[0]=point(24.5f,24.5f);
    }
    Env256Restore(save);
    return 1;
}
static void testAxis(int railY){
    unsigned save[ENV256_SAVE_WORDS],closed[ENV256_SAVE_WORDS];
    RC2_CHECK(prepare(CANITY_MAPGEN_256_ALCOVE,railY,save),"real fixtures placed/restored in new layout");
    int door=fixture(ENV_OBJ_ROLL_SHUTTER),curtain=fixture(ENV_OBJ_ISO_CURTAIN);
    if(door<0||curtain<0)return;
    const EnvWorldObject *o=Env256WorldObjectAt(door);EnvBarrierGeometry g={0},c={0};
    RC2_CHECK(Env256BarrierGeometry(o,&g)&&g.axisY==railY,"real door orientation");
    RC2_CHECK(Env256BarrierGeometry(Env256WorldObjectAt(curtain),&c)&&c.axisY==railY,"real curtain orientation");
    float a,b,d,e,t,u;char fb[100];
    at(&g,-1.f,0,&a,&b);at(&g,1.f,0,&d,&e);
    RC2_CHECK(!Blocked(g.x,g.y)&&!Env256MovementSegmentBlocked(a,b,d,e)&&HasLOS(a,b,d,e),"open shutter clear");
    playerAt(&g,0,0,1);
    RC2_CHECK(!Env256InteractObject(door,posX,posY,fb,sizeof fb),"reject closing on player");
    playerAt(&g,-1,0,1);monHunters[0]=(Monster){.active=1,.x=g.x,.y=g.y};
    RC2_CHECK(!Env256InteractObject(door,posX,posY,fb,sizeof fb),"reject closing on hunter");
    monHunters[0].active=0;
    RC2_CHECK(Env256InteractObject(door,posX,posY,fb,sizeof fb),"E closes from negative side");
    RC2_CHECK(o->state && fabsf(o->timer-8)<.001f && fabsf(o->cooldown-16)<.001f,"8s close / 16s cooldown");
    RC2_CHECK(Blocked(g.x,g.y)&&!Blocked(a,b)&&!Blocked(d,e),"only the true panel footprint is solid");
    RC2_CHECK(Env256MovementSegmentBlocked(a,b,d,e)&&Env256MovementSegmentBlocked(d,e,a,b),"sweep blocks both directions");
    RC2_CHECK(!HasLOS(a,b,d,e)&&!HasLOS(d,e,a,b),"hard shutter blocks LOS both directions");
    at(&g,-.38f,0,&t,&u);
    RC2_CHECK(!Blocked(t,u),"valid near-panel point not rejected by old disc");
    int ax=(int)t,ay=(int)u;RC2_CHECK(AiAnchorCell(t,u,&ax,&ay)&&!Blocked(ax+.5f,ay+.5f)&&side(&g,ax+.5f,ay+.5f)<0,
             "real grid anchor stays on same side of panel");
    at(&g,-1,1.1f,&t,&u);at(&g,1,1.1f,&a,&b);
    RC2_CHECK(!Env256MovementSegmentBlocked(t,u,a,b)&&HasLOS(t,u,a,b),"walk around panel end");
    for(int sign=-1;sign<=1;sign+=2){
        playerAt(&g,sign*.48f,0,-sign);sprinting=1;
        PlayerFrameInput input={.forward=1,.moving=1};PlayerApplyMovement(.45f,&input);
        RC2_CHECK(sign*side(&g,posX,posY)>0&&!Blocked(posX,posY),"real player sprint cannot tunnel");
        float x,y;at(&g,sign*.48f,0,&x,&y);at(&g,-sign*.9f,0,&t,&u);
        AIMoveToward(&x,&y,t,u,4,.3f);
        RC2_CHECK(sign*side(&g,x,y)>0&&!Blocked(x,y),"real AI steering cannot tunnel");
    }
    Env256Capture(closed);
    /* Real listening hunter routes to a remembered target across the gate;
       it must take a detour while the gate is still down. */
    for(int sign=-1;sign<=1;sign+=2){
        playerAt(&g,sign*1.f,0,-sign);Env256Restore(closed);
        SuspicionReset();EvolutionResetFloor();Pred256ResetRun();
        Monster *m=&monHunters[0];*m=(Monster){.active=1,.state=1,.suspTarget=-1,.hitCooldown=99};
        at(&g,sign*1.5f,0,&m->x,&m->y);at(&g,-sign*1.5f,0,&m->tx,&m->ty);
        float tx=m->tx,ty=m->ty,best=999,lateral=0;int hit=0,tick=0;
        posX=30.5f;posY=29.5f;modSpeedMul=1;
        for(;tick<480&&best>.671f;tick++){
            float ox=m->x,oy=m->y;UpdateMonster(.016f);Env256Tick(.016f);
            best=fminf(best,hypotf(tx-m->x,ty-m->y));
            lateral=fmaxf(lateral,fabsf((m->x-g.x)*g.axisX+(m->y-g.y)*g.axisY));
            hit|=Blocked(m->x,m->y)||Env256MovementSegmentBlocked(ox,oy,m->x,m->y);
        }
        printf("axis=%d direction=%d hunter distance=%.3f lateral=%.3f overlap=%d time=%.3f timer=%.3f state=%d position=(%.2f,%.2f) goal=(%.2f,%.2f)\n",railY,sign,best,lateral,hit,.016f*tick,o->timer,m->state,m->x,m->y,m->tx,m->ty);
        RC2_CHECK(!hit&&lateral>.70f&&best<.672f&&o->state&&o->timer>0,"live hunter bypasses closed panel in either direction before expiry");
        m->active=0;
    }
    /* Collector distance field also has a legal same-side path even if
       player is in the clear sliver of the shutter cell. */
    playerAt(&g,-1,0,1);Env256Restore(closed);
    playerAt(&g,-.38f,0,1);flashlightOn=0;
    at(&g,1.5f,0,&a,&b);CollectorDebugPlace(a,b,0,0);
    float min=999,lat=0;int overlap=0;
    for(int tick=0;tick<370&&CollectorActive();tick++){
        float ox=CollectorX(),oy=CollectorY();UpdateCollector(.016f);
        float x=CollectorX(),y=CollectorY();
        min=fminf(min,hypotf(x-posX,y-posY));
        lat=fmaxf(lat,fabsf((x-g.x)*g.axisX+(y-g.y)*g.axisY));
        overlap|=Blocked(x,y)||Env256MovementSegmentBlocked(ox,oy,x,y);
        if(min<.85f)break;
    }
    printf("axis=%d collector near-panel target closest=%.3f lateral=%.3f overlap=%d\n",railY,min,lat,overlap);
    RC2_CHECK(!overlap&&lat>.70f&&min<1.0f,"collector field reaches same-side near-panel target without passing through shutter");
    CollectorReset();
    /* Rehydrating a closed panel onto the exact player or active hunter
       leaves it open, with no position adjustment or save-wire change. */
    playerAt(&g,0,0,1);Env256Restore(closed);RC2_CHECK(!o->state&&!Blocked(posX,posY),"restore opens occupied shutter without relocation");
    playerAt(&g,-1,0,1);monHunters[0]=(Monster){.active=1,.x=g.x,.y=g.y};
    Env256Restore(closed);RC2_CHECK(!o->state&&!Blocked(monHunters[0].x,monHunters[0].y),"restore opens occupied hunter shutter");
    monHunters[0].active=0;Env256Restore(closed);
    Env256Tick(7.99f);RC2_CHECK(o->state&&Blocked(g.x,g.y),"closed until 8s");
    Env256Tick(.02f);RC2_CHECK(!o->state&&!Blocked(g.x,g.y),"automatically opens after 8s");
    for(int sign=-1;sign<=1;sign+=2){
        playerAt(&g,sign*.48f,0,-sign);sprinting=1;
        PlayerFrameInput input={.forward=1,.moving=1};PlayerApplyMovement(.45f,&input);
        RC2_CHECK(sign*side(&g,posX,posY)<0,"real player moves through reopened shutter");
    }
    /* Curtain: visual plane only, same side and past either edge remain
       visible, physical contact and sound propagation remain intact. */
    at(&c,-1.f,0,&a,&b);at(&c,1.f,0,&d,&e);
    SoundPropReset();SoundPropBuild(a,b);int ac=SoundPropCostAt(d,e);
    playerAt(&c,-1,0,1);RC2_CHECK(Env256InteractObject(curtain,posX,posY,fb,sizeof fb),"real curtain closes");
    RC2_CHECK(Env256SightBlockedBySteamOrCurtain(a,b,d,e)&&Env256SightBlockedBySteamOrCurtain(d,e,a,b),"curtain only blocks crossing ray both directions");
    RC2_CHECK(HasLOS(a,b,d,e)&&!Env256HardSightBlocked(a,b,d,e)&&!Blocked(c.x,c.y)&&!Env256MovementSegmentBlocked(a,b,d,e),"physical contact/movement through curtain unaffected");
    SoundPropReset();SoundPropBuild(a,b);RC2_CHECK(ac!=PROP_UNREACHABLE&&SoundPropCostAt(d,e)==ac,"curtain does not change sound reachability/cost");
    at(&c,.30f,-.4f,&a,&b);at(&c,.30f,.4f,&d,&e);
    RC2_CHECK(!Env256SightBlockedBySteamOrCurtain(a,b,d,e),"same-side ray is not falsely obscured");
    at(&c,-1,.78f,&a,&b);at(&c,1,.78f,&d,&e);
    RC2_CHECK(!Env256SightBlockedBySteamOrCurtain(a,b,d,e),"ray beyond real curtain edge is not falsely obscured");
    for(int sign=-1;sign<=1;sign+=2){
        playerAt(&c,sign*.45f,0,-sign);sprinting=1;
        PlayerFrameInput input={.forward=1,.moving=1};PlayerApplyMovement(.45f,&input);
        RC2_CHECK(sign*side(&c,posX,posY)<0,"real player walks through closed soft curtain");
        float x,y;at(&c,sign*.48f,0,&x,&y);at(&c,-sign*.9f,0,&t,&u);
        AIMoveToward(&x,&y,t,u,4,.3f);
        RC2_CHECK(sign*side(&c,x,y)<0,"real AI steering walks through closed soft curtain");
    }
    Env256OnActorMoveThrough(c.x,c.y,0);
    RC2_CHECK(Env256WorldObjectAt(curtain)->sway>.9f,"passing monster sways the real curtain");
    /* Real light beast no longer sees across closed curtain. */
    playerAt(&c,-1.5f,0,1);flashlightOn=1;battery=100;playerInSafe=0;
    at(&c,1.5f,0,&t,&u);lightBeasts[0]=(Monster){.active=1,.x=t,.y=u,.wanderTimer=99};
    UpdateLightBeast(.016f);
    RC2_CHECK(lightBeasts[0].state!=1,"closed curtain prevents actual light-beast visual acquisition");
    Env256Tick(.5f);RC2_CHECK(Env256InteractObject(curtain,posX,posY,fb,sizeof fb),"open curtain E");
    UpdateLightBeast(.016f);
    RC2_CHECK(lightBeasts[0].state==1,"opening curtain restores light-beast visual acquisition");
    lightBeasts[0].active=0;
}

static int flood(void){
    int sx=(int)posX,sy=(int)posY,q[MAP_WIDTH*MAP_HEIGHT],seen[MAP_HEIGHT][MAP_WIDTH]={0},head=0,tail=0;
    if(Blocked(sx+.5f,sy+.5f))return 0;
    seen[sy][sx]=1;q[tail++]=sy*MAP_WIDTH+sx;
    const int d[4][2]={{1,0},{-1,0},{0,1},{0,-1}};
    while(head<tail){
        int n=q[head++],x=n%MAP_WIDTH,y=n/MAP_WIDTH;
        for(int i=0;i<4;i++){
            int a=x+d[i][0],b=y+d[i][1];
            if(a<=0||b<=0||a>=MAP_WIDTH-1||b>=MAP_HEIGHT-1||seen[b][a]||Blocked(a+.5f,b+.5f)||
               Env256MovementSegmentBlocked(x+.5f,y+.5f,a+.5f,b+.5f))continue;
            seen[b][a]=1;q[tail++]=b*MAP_WIDTH+a;
        }
    }
    return seen[(int)exitY][(int)exitX];
}

static void generated(void){
    int doors=0,axes=0,softAxes=0,success=0;
    for(unsigned seed=11;seed<36;seed++){
        SetupFlatArena(2,0);g_c256.mapGenVersion=CANITY_MAPGEN_256_ALCOVE;
        Config256SetSeedOverride(1,seed);GenerateLevel();
        float spawnX=posX,spawnY=posY;int before=flood();
        RC2_CHECK(before,"257 generated start-to-exit reachable");
        int curtain=fixture(ENV_OBJ_ISO_CURTAIN);
        if(curtain>=0){EnvBarrierGeometry c={0};Env256BarrierGeometry(Env256WorldObjectAt(curtain),&c);softAxes|=c.axisY!=0?2:1;}
        int id=fixture(ENV_OBJ_ROLL_SHUTTER);if(id<0)continue;
        const EnvWorldObject *o=Env256WorldObjectAt(id);EnvBarrierGeometry g={0};Env256BarrierGeometry(o,&g);
        doors++;axes|=g.axisY!=0?2:1;
        memset(monHunters,0,sizeof monHunters);memset(lightBeasts,0,sizeof lightBeasts);
        CollectorReset();ScavengerReset();WardenReset();SpiderReset();MimicReset();
        char fb[80];int operated=0;
        for(int n=-1;n<=1&&!operated;n+=2){
            playerAt(&g,(float)n,0,-n);
            if(!Blocked(posX,posY)&&Env256InteractObject(id,posX,posY,fb,sizeof fb))operated=1;
        }
        RC2_CHECK(operated,"actual generated shutter can be reached and operated from open side");
        if(!operated)continue;
        success++;posX=spawnX;posY=spawnY;
        RC2_CHECK(flood(),"closing real generated shutter still leaves start-to-exit route");
        Env256Tick(8.1f);RC2_CHECK(!o->state,"real generated shutter autoopens");
    }
    Config256SetSeedOverride(0,0);
    printf("actual generation: storage floors=25 shutters=%d operated=%d axis-mask=%d curtain-axis-mask=%d\n",doors,success,axes,softAxes);
    RC2_CHECK(doors>4&&axes==3&&softAxes==3,"generated real fixtures cover both orientations");
}

static void oldLayout(int version){
    unsigned save[ENV256_SAVE_WORDS];RC2_CHECK(prepare(version,0,save),"old layout fixture setup");
    int id=fixture(ENV_OBJ_ROLL_SHUTTER),curtain=fixture(ENV_OBJ_ISO_CURTAIN);
    if(id<0||curtain<0)return;
    EnvBarrierGeometry g={0},c={0};Env256BarrierGeometry(Env256WorldObjectAt(id),&g);
    playerAt(&g,-1,0,1);RC2_CHECK(Env256InteractObject(id,posX,posY,NULL,0),"old layout shutter close");
    float a,b;at(&g,.38f,0,&a,&b);
    RC2_CHECK(Blocked(a,b)&&!Env256MovementSegmentBlocked(g.x-1,g.y,g.x+1,g.y),"old disk footprint and endpoint-only contract retained");
    Env256BarrierGeometry(Env256WorldObjectAt(curtain),&c);
    playerAt(&c,-1,0,1);RC2_CHECK(Env256InteractObject(curtain,posX,posY,NULL,0),"old curtain close");
    float d,e;at(&c,.30f,-.4f,&a,&b);at(&c,.30f,.4f,&d,&e);
    RC2_CHECK(Env256SightBlockedBySteamOrCurtain(a,b,d,e),"old radius-based optical semantics retained");
}

int main(void){
    RC2_CHECK(getenv("CANITY_DATA_DIR")&&strstr(getenv("CANITY_DATA_DIR"),"barrier-verify"),"isolated root");
    setvbuf(stdout,NULL,_IONBF,0);setvbuf(stderr,NULL,_IONBF,0);
    monsterMuted=1;
    testAxis(0);testAxis(1);oldLayout(0);oldLayout(256);generated();
    printf("CANITY layout barrier regression: %d pass / %d fail\n",g_checks-g_fails,g_fails);
    return g_fails?1:0;
}
