/* 2.6: fixture placement and interaction share a four-direction legality check.
 * Immutable reward/anchor choices are made once per birth, never in the HUD. */
#include "env_shelf260.h"
#include "airlock.h"
#include "event_runtime.h"
#include "loop_private.h"
#include "skills.h"
#include "relics.h"
#include "run_economy.h"
#include "cart260.h"
#include "control_effect.h"
static int ShapeOccupied(const RoomBarrierShape *b,float px,float py);
static const int shD[4][2]={{1,0},{0,1},{-1,0},{0,-1}};
static int shDonor[MAX_CONTAINERS];
static unsigned ShHash(unsigned a){a^=a>>16;a*=0x7feb352du;a^=a>>15;a*=0x846ca68bu;return a^(a>>16);}
/* A slot only belongs to one carrier, even after crossing combat/save boundaries. */
int EnvP1CargoSlot(int slot){
    if(!EnvP1FloorActive()||slot<0)return 0;
    for(int i=0;i<s_e.objCount;i++){
        const EnvWorldObject *o=s_e.objs+i;if(!o->active)continue;
        if(o->kind==ENV_OBJ_MINE_CART&&o->cart.mode&&o->cart.variant==1&&o->cart.cargoSlot==slot)return 1;
        if(o->kind==ENV_OBJ_MOVABLE_SHELF&&(o->p1.containerRef==slot+1||
           ((o->p1.reward==SHELF_CACHE||o->p1.reward==SHELF_SUPPLY)&&o->p1.choice==slot+1)))return 1;
    }return 0;
}
static int ShOptionalEx(int wanted,int skip,int tier){
    int nDirect=0;
    for(int i=0;i<containerCount;i++){
        const Container*c=containers+i;
        nDirect+=c->active&&!c->searched&&!c->locked&&!c->mimicHost&&!c->mimicShell&&
                 !shDonor[i]&&!EnvP1CargoSlot(i)&&!RoomThemeVaultChest(i)&&(c->content==2||c->content==3);
    }
    for(int i=containerCount-1;i>=0;i--){
        const Container*c=containers+i; int t=c->content;
        int goldOK=wanted==10 && t==10 && !SkillRaiderGambleOwned() &&
            GoldSearchAt(currentLevel)*SkillScavengerShardMul()*SkillCrateGoldMul()*BenchCrateGoldMul()*RelicShardMul()*
            modShardMul*RoomThemeLootMul()*GrowthFuseCrateScale()*
            (g_c256.mapGenVersion==CANITY_MAPGEN_256_DENSE?Sys256EndlessCrateGoldMul():1.f)>=80.f;
        if(EventCacheOwns(c)||EnvP1CargoSlot(i)||i==skip||shDonor[i]||!c->active||c->searched||c->locked||c->mimicHost||c->mimicShell||
           t<2||(t>9&&!goldOK)||(wanted>=0&&wanted!=t)||RoomThemeVaultChest(i)||
           (SpatialCabinetTiers(c)&&(!tier||c->lockCode!=CABINET_TOP_UNSEARCHED)))continue;
        if((t==2||t==3)&&nDirect<=1)continue;
        /* Anchored wall caches can donate their payload but not their geometry. */
        return i+1;
    }
    return 0;
}
static int ShOptional(int wanted,int skip){return ShOptionalEx(wanted,skip,0);}
int EnvP1OptionalStockReserved(int ref,int expected){
    if(ref<1||ref>containerCount)return 0;
    const Container*c=containers+ref-1;
    return c->active&&!c->mimicHost&&!c->mimicShell&&c->content==expected&&
        (c->searched||c->lockCode==CABINET_UPPER_ONLY);
}
int EnvP1ReserveLockerLoot(int content){
    int ref=ShOptionalEx(content,-1,1);
    if(ref){Container *c=containers+ref-1;shDonor[ref-1]=c->content;
        if(SpatialCabinetTiers(c))c->lockCode=CABINET_UPPER_ONLY;
        else c->searched=1;
    }return ref;
}
int EnvP1ReserveOptionalLoot(int content,int excludeIndex){
    int ref=ShOptional(content,excludeIndex);
    if(ref){Container*c=containers+ref-1;shDonor[ref-1]=c->content;c->searched=1;}
    return ref;
}
int EnvP1OptionalLootContent(int ref){return ref>0&&ref<=MAX_CONTAINERS?shDonor[ref-1]:0;}

/* Read the actor footprint against static walls and every OTHER live fixture.
 * Excluding this rack is essential: removing it temporarily from the registry
 * even for a preview used to invalidate both navigation and other readers. */
static int ShBlocked(float x,float y,const EnvWorldObject *self){
    int x0=(int)floorf(x-PLAYER_RADIUS),x1=(int)floorf(x+PLAYER_RADIUS);
    int y0=(int)floorf(y-PLAYER_RADIUS),y1=(int)floorf(y+PLAYER_RADIUS);
    if(x0<1||y0<1||x1>=MAP_WIDTH-1||y1>=MAP_HEIGHT-1)return 1;
    for(int b=y0;b<=y1;b++)for(int a=x0;a<=x1;a++)
        if(worldMap[b][a]||PropBlocksAt(a,b)||SpatialSolidRecessCell(a,b))return 1;
    if(SpatialVaultFaceBlocks(x,y)||Env256F8SideLaneBlockedAt(x,y))return 1;
    for(int i=0;i<s_e.objCount;i++){
        const EnvWorldObject *o=s_e.objs+i;RoomBarrierShape b;
        if(o==self||!o->active)continue;
        if(RoomBarrierFromObject(o,&b)&&RoomBarrierContains(&b,x,y))return 1;
        if(g_c256.mapGenVersion==CANITY_MAPGEN_256_DENSE && FixtureCanInlay(o->kind) &&
           fabsf(x-((int)o->x+.5f))<.5f+PLAYER_RADIUS && fabsf(y-((int)o->y+.5f))<.5f+PLAYER_RADIUS &&
           SpatialAlcoveGeometryAt(o->x,o->y,NULL,NULL,NULL,NULL))return 1;
    }
    return 0;
}
static int ShBypass(float x,float y,const EnvWorldObject *self){
    /* Local graph certificate: after removing the centre all its open
       neighbours must remain connected. Never tunnel through a wall/lock. */
    enum{W=7}; unsigned char seen[W*W]={0},q[W*W];int head=0,tail=0,m=W/2;
    int cx=(int)x,cy=(int)y;
    seen[m*W+m]=1;
    for(int i=0;i<4;i++){
        int a=shD[i][0],b=shD[i][1];
        if(!ShBlocked(cx+.5f+a,cy+.5f+b,self)){int j=(m+b)*W+m+a;seen[j]=1;q[tail++]=(unsigned char)j;break;}
    }
    if(!tail)return 0;
    while(head<tail){int j=q[head++];for(int i=0;i<4;i++){
        int a=j%W+shD[i][0],b=j/W+shD[i][1];
        if(a<0||a>=W||b<0||b>=W||seen[b*W+a]||ShBlocked(cx+.5f+a-m,cy+.5f+b-m,self))continue;
        seen[b*W+a]=1;q[tail++]=(unsigned char)(b*W+a);
    }}
    for(int i=0;i<4;i++){int a=shD[i][0],b=shD[i][1];
        if(!seen[(m+b)*W+m+a]&&!ShBlocked(cx+.5f+a,cy+.5f+b,self))return 0;}
    return 1;
}
static int ShProtected(float x,float y,int carry,const EnvWorldObject*self){
    if(P1ProtectedMouth(x,y)||(VerticalActive()&&VerticalReserved((int)x,(int)y))||EnvCart260RailReserved(x,y)||
        FixtureNearGate(x,y)||Dist2(x,y,exitX,exitY)<2.25f||
        (breaker.active&&Dist2(x,y,breaker.x,breaker.y)<2.25f)||!SpotClear(x,y,.75f,1,carry))return 1;
    if(CircuitReserved((int)x,(int)y))return 1;
    for(int j=0;j<grid257.count;j++)if(grid257.floor==currentLevel&&Dist2(x,y,grid257.panel[j].x,grid257.panel[j].y)<1.55f)return 1;
    for(int j=0;j<containerCount;j++)if(containers[j].active&&containers[j].content==1&&Dist2(x,y,containers[j].x,containers[j].y)<1.5f)return 1;
    for(int j=0;j<s_e.objCount;j++){
        const EnvWorldObject *b=s_e.objs+j;
        if(b!=self&&b->active&&Dist2(x,y,b->x,b->y)<1.1f)return 1;
    }
    return 0;
}
static unsigned ShMask(float x,float y,const EnvWorldObject*self){
    unsigned m=0;for(int i=0;i<4;i++){
        float a=x+shD[i][0],b=y+shD[i][1];
        if(ShBlocked(a,b,self)||ShProtected(a,b,self?self->p1.containerRef-1:-1,self)||!ShBypass(a,b,self))continue;
        m|=1u<<i;
    }return m;
}
static int ShFail(const char **reason,const char *s){if(reason)*reason=s;return 0;}
static int ShCheck(const EnvWorldObject *o,float px,float py,int d,const char **why){
    float x=o->x+shD[d][0],y=o->y+shD[d][1]; int carry=o->p1.containerRef-1;
    if(!(o->p1.flags&(1u<<d))||ShBlocked(x,y,o)||ShProtected(x,y,carry,o))
        return ShFail(why,Tr("PATH BLOCKED","通道受阻"));
    RoomBarrierShape shape={.x=x,.y=y,.r2=.72f};
    if(ShapeOccupied(&shape,px,py))return ShFail(why,Tr("LANDING OCCUPIED","落点被占用"));
    if(why)*why=NULL;
    return 1;
}
static int ShReady(const EnvWorldObject *o,const char **why){
    if(!o||!o->active||o->kind!=ENV_OBJ_MOVABLE_SHELF||!EnvP1FloorActive())return ShFail(why,Tr("NO TARGET","没有目标"));
    if((o->p1.flags&P5_EPOCH)&&o->p1.reward==SHELF_PLATE)return ShFail(why,Tr("NO USEFUL ROUTE","无可用通路"));
    if(o->state)return ShFail(why,Tr("ALREADY MOVED","已经移动"));
    if(ControlActive())return ShFail(why,Tr("BREAK FREE BEFORE PRYING","先挣脱控制再操作"));
    if(stamina<15.f)return ShFail(why,Tr("NEED 15 STAMINA","需要15体力"));
    return 1;
}
int EnvP1ShelfPreview(int i,float px,float py,float *x,float *y,const char **why){
    const EnvWorldObject *o=Env256WorldObjectAt(i);if(!ShReady(o,why))return 0;
    float tx,ty;
    if(EnvP1ShelfLatched(i,&tx,&ty)){
        if(x)*x=tx;
        if(y)*y=ty;
        return EnvP1ShelfLandingValid(i,px,py,tx,ty,why);
    }
    float dx=o->x-px,dy=o->y-py;int f=fabsf(dx)>=fabsf(dy)?(dx>=0?0:2):(dy>=0?1:3);
    int order[4]={f,(f+1)%4,(f+3)%4,(f+2)%4}; const char *failure=NULL,*occupied=NULL;
    for(int k=0;k<4;k++){int d=order[k];if(ShCheck(o,px,py,d,&failure)){
        if(x)*x=o->x+shD[d][0];
        if(y)*y=o->y+shD[d][1];
        if(why)*why=NULL;
        return 1;
    }if(o->p1.flags&(1u<<d))occupied=failure;}
    return ShFail(why,occupied?occupied:failure);
}
int EnvP1ShelfLandingValid(int i,float px,float py,float x,float y,const char **why){
    const EnvWorldObject *o=Env256WorldObjectAt(i);if(!ShReady(o,why))return 0;
    for(int d=0;d<4;d++)if(Dist2(x,y,o->x+shD[d][0],o->y+shD[d][1])<.001f)return ShCheck(o,px,py,d,why);
    return ShFail(why,Tr("PATH BLOCKED","通道受阻"));
}
const char *EnvP1ShelfRevealName(int i){
    const EnvWorldObject *o=Env256WorldObjectAt(i);if(!o||o->kind!=ENV_OBJ_MOVABLE_SHELF||!o->state)return "";
    switch(o->p1.reward){
    case SHELF_CACHE:return Tr("HIDDEN CACHE","隐藏补给箱");
    case SHELF_SHORTCUT:return Tr("SIDE PASSAGE","侧通道");
    case SHELF_HIDE:return Tr("HIDING RECESS","藏身处");
    case SHELF_SUPPLY:return Tr("SUPPLY DRAWER","物资抽屉");
    default:return Tr("MAINTENANCE PLATE","维修铭牌");
    }
}
static int ShHidePocket(float x,float y,float *hx,float *hy){
    /* The annex installs its service booth after furniture generation. */
    if(hideSpotCount>=HIDESPOT_MAX-(AirHasAnnex()?1:0))return 0;
    for(int i=0;i<4;i++){
        float a,b,ax,ay;int cx=(int)x-shD[i][0],cy=(int)y-shD[i][1];
        if(!SpatialLayoutDensePocket(cx,cy,i,1,&a,&b,&ax,&ay)||Dist2(x,y,ax,ay)>.7f||
           !SpotClear(a,b,.85f,0,-1)||FixtureSpace(a,b)<1.f||FixtureNearGate(a,b))continue;
        *hx=a;*hy=b;return 1;
    }return 0;
}
static void ShConfigure(EnvWorldObject*o,unsigned seed){
    unsigned mask=ShMask(o->x,o->y,o);o->p1.flags=mask;
    if(EnvP5Generation()){
        float hx,hy;
        /* A rack occupies a traversable route, moves exactly one cell, and
           opens its former footprint. No ordinary box is consumed or moved. */
        int along=(!ShBlocked(o->x+1,o->y,o)&&!ShBlocked(o->x-1,o->y,o))||
                  (!ShBlocked(o->x,o->y+1,o)&&!ShBlocked(o->x,o->y-1,o));
        o->p1.reward=along?SHELF_SHORTCUT:SHELF_PLATE;
        if(!along&&ShHidePocket(o->x,o->y,&hx,&hy)&&
             (!worldMap[(int)hy][(int)hx]||SpatialLayoutCommitPocket(hx,hy))){
            int j=hideSpotCount++;
            hideSpots[j]=(HideSpot){.x=hx,.y=hy,.kind=0,.active=0};
            o->p1.choice=j+1;o->p1.reward=SHELF_HIDE;o->p1.pairX=hx;o->p1.pairY=hy;
        }else if(!along&&p5Reserve(o,P5_BATTERY))o->p1.reward=SHELF_SUPPLY;
        return;
    }
    int donor=ShOptional(-1,-1);
    int shortcut=(!ShBlocked(o->x+1,o->y,o)&&!ShBlocked(o->x-1,o->y,o))||
                 (!ShBlocked(o->x,o->y+1,o)&&!ShBlocked(o->x,o->y-1,o));
    float hx=0,hy=0;int hide=ShHidePocket(o->x,o->y,&hx,&hy);
    int w[5]={donor?30:0,shortcut?25:0,hide?15:0,donor?20:0,10},total=0;
    for(int k=0;k<5;k++)total+=w[k];
    unsigned v=ShHash(seed^o->p1.stableId*22727u)%(unsigned)total;
    int id=0;for(;id<4&&v>=(unsigned)w[id];id++)v-=(unsigned)w[id];
    o->p1.reward=id+1;if(total==10)o->p1.flags|=0x100u;
    if(id==0||id==3){
        int ref=EnvP1ReserveOptionalLoot(-1,-1);
        if(ref){ /* Preserve the stable slot; the ordinary chest is inaccessible until reveal. */
            Container*c=containers+ref-1;c->searched=0;c->active=0;c->x=o->x;c->y=o->y;
            o->p1.choice=ref;
        }
    }else if(id==2){
        if(worldMap[(int)hy][(int)hx]&&!SpatialLayoutCommitPocket(hx,hy))o->p1.reward=SHELF_PLATE;
        else {int j=hideSpotCount++;hideSpots[j]=(HideSpot){.x=hx,.y=hy,.kind=0,.active=0};o->p1.choice=j+1;o->p1.pairX=hx;o->p1.pairY=hy;}
    }
    /* A loose, unlocked ordinary box may ride the shelf, never a mounted
       vault, mimic, objective box, direct guaranteed supply or tiered drawer. */
    for(int j=0;j<containerCount;j++){
        Container*c=containers+j;const SpatialAnchor *a=SpatialAnchorFind(ANCHOR_CONTAINER,j);
        if(!c->active||EnvP1CargoSlot(j)||EventCacheOwns(c)||shDonor[j]||c->locked||c->mimicHost||c->mimicShell||RoomThemeVaultChest(j)||
           SpatialCabinetTiers(c)||c->content>=11||c->content==1||c->content==2||c->content==3||!a||a->recess||a->flushVault)continue;
        o->p1.containerRef=j+1;c->x=o->x+.3f;c->y=o->y;shDonor[j]=-1;break;
    }
}
int EnvP1ShelfHandlePreferred(int slot,float px,float py,float fx,float fy){
    if(!EnvP1FloorActive())return 0;
    for(int j=0;j<s_e.objCount;j++){
        const EnvWorldObject*o=s_e.objs+j;
        if(!o->active||o->kind!=ENV_OBJ_MOVABLE_SHELF||o->state||o->p1.containerRef!=slot+1)continue;
        float ax=o->x-px,ay=o->y-py,bx=containers[slot].x-px,by=containers[slot].y-py;
        float al=hypotf(ax,ay),bl=hypotf(bx,by);
        if(al<.01f||bl<.01f||al>1.8f||ax*fx+ay*fy<.8f*al)return 0;
        float crossRack=fabsf(ax*fy-ay*fx)/al,crossBox=fabsf(bx*fy-by*fx)/bl;
        return crossRack+.025f<crossBox||(crossRack<.02f&&fabsf(crossRack-crossBox)<=.025f);
    }return 0;
}
int EnvP1ShelfPracticePrepare(int i){
    EnvWorldObject*o=EnvP1WorldObjectMutable(i);if(!o||o->kind!=ENV_OBJ_MOVABLE_SHELF)return 0;
    o->p1.flags=ShMask(o->x,o->y,o);o->p1.reward=SHELF_PLATE;return o->p1.flags!=0;
}
int EnvP1ShelfCommit(int i,float px,float py,float x,float y,char *msg,int cap){
    EnvWorldObject *o=EnvP1WorldObjectMutable(i);const char *why=NULL;
    if(!EnvP1ShelfLandingValid(i,px,py,x,y,&why)||!ShBypass(x,y,o)||
       Dist2(px,py,o->x,o->y)>3.24f || !HasLOS(px,py,o->x,o->y)){
       if(msg&&cap>0)snprintf(msg,(size_t)cap,"%s",why?why:Tr("PATH BLOCKED","通道受阻"));
       return 0;
    }
    int j=o->p1.containerRef-1,ref=o->p1.choice-1;
    if(j>=0&&j<containerCount){Container*c=containers+j;float ox=c->x,oy=c->y;
        c->x+=x-o->x;c->y+=y-o->y;
        for(int e=0;e<ECHO_MARK_MAX;e++)if(echoMarkActive[e]&&echoMarkKind[e]!=0&&Dist2(echoMarkX[e],echoMarkY[e],ox,oy)<.1f){
            echoMarkX[e]=c->x;echoMarkY[e]=c->y;
        }
    }
    if((o->p1.reward==SHELF_CACHE||o->p1.reward==SHELF_SUPPLY)&&ref>=0&&ref<containerCount)containers[ref].active=1;
    if(o->p1.reward==SHELF_HIDE&&ref>=0&&ref<hideSpotCount)hideSpots[ref].active=1;
    o->x=x;o->y=y;o->state=1;o->usesLeft=0;p1Invalidate();PlayerSpendStamina(15.f);p4Commit(i,15);
    SpatialAnchorRebuildForFloor(g_c256.floorSeed256?g_c256.floorSeed256:roomSeedUsed,currentLevel);
    MakeNoise(x,y,14.f);AudioPlayWorld(SFX_CRANK,x,y,.65f,14.f,2);
    if(msg&&cap>0)snprintf(msg,(size_t)cap,"%s",EnvP1ShelfRevealName(i));
    return 1;
}
