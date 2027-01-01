/* Physical rail fixture. Generated once, with immutable rail and handle bays;
   read from individual save records on Continue, never recreated from player position. */
#include "cart260.h"
#include "present_api.h"
#include "lockbox.h"
#include "event_runtime.h"
#include "airlock.h"
#include "monster_evolution.h"


#define C260_N (MAP_WIDTH*MAP_HEIGHT)
static int Cart260Inside(int x,int y){return x>0&&y>0&&x<MAP_WIDTH-1&&y<MAP_HEIGHT-1;}
static float Cart260Along(const EnvWorldObject *o,float x,float y){
    return (x-o->cart.ax)*o->dirX+(y-o->cart.ay)*o->dirY;
}
int EnvCart260RailReserved(float x,float y){
    for(int i=0;i<s_e.objCount;++i){
        const EnvWorldObject *o=&s_e.objs[i];if(!o->active||o->kind!=ENV_OBJ_MINE_CART||!o->cart.mode)continue;
        float u=Cart260Along(o,x,y), v=fabsf((x-o->cart.ax)*o->dirY-(y-o->cart.ay)*o->dirX);
        if(u>=-1.55f&&u<=o->cart.length+1.55f&&v<.72f)return 1;
    }return 0;
}
static int Cart260Flood(unsigned char seen[C260_N],const unsigned char open[C260_N],int start,int skip,int skip2){
    int q[C260_N],h=0,n=0;const int step[]={1,-1,MAP_WIDTH,-MAP_WIDTH};
    memset(seen,0,C260_N);
    if(start<0||start>=C260_N||!open[start]||start==skip||start==skip2)return 0;
    q[n++]=start;seen[start]=1;
    while(h<n){
        int v=q[h++];for(int k=0;k<4;k++){
            int w=v+step[k];if(w<0||w>=C260_N||!open[w]||seen[w]||w==skip||w==skip2)continue;
            seen[w]=1;q[n++]=w;
        }
    }return n;
}
/* Each possible parked cell AND every pair straddled between cell centres
   must preserve the complete reachable component, not just a view ray. */
static int Cart260Critical(float x,float y){
    if(CircuitReserved((int)x,(int)y))return 1;
    if(Dist2(x,y,exitX,exitY)<2.25f)return 1;
    for(int k=0;k<2;k++){AirDoor d;if(AirGetDoor(k,&d)&&Dist2(d.x,d.y,x,y)<2.25f)return 1;}
    for(int k=0;k<grid257.count;k++)if(Dist2(x,y,grid257.panel[k].x,grid257.panel[k].y)<2.25f)return 1;
    return 0;
}
static int Cart260CanPark(const unsigned char open[C260_N],int start,int step,int length,int reachable){
    unsigned char seen[C260_N];
    int handle=start-step;
    for(int j=0;j<=length;j++){
        if(Cart260Flood(seen,open,handle,start+j*step,-1)!=reachable-1)return 0;
        if(j<length&&Cart260Flood(seen,open,handle,start+j*step,start+(j+1)*step)!=reachable-2)return 0;
    }return 1;
}
static void Cart260Mount(EnvWorldObject *o){
    if(o->cart.variant!=1)return;
    int slot=-1,direct=0; float best=1e9f;
    for(int i=0;i<containerCount;i++){
        const Container *c=&containers[i];
        if(c->active&&!c->searched&&!c->locked&&!c->mimicHost&&!c->mimicShell&&
           !RoomThemeVaultChest(i)&&!EventCacheOwns(c)&&(c->content==2||c->content==3))direct++;
    }
    for(int i=0;i<containerCount;i++){
        Container *c=&containers[i];
        if(!c->active||c->searched||c->content==1||c->content<0||c->content>9||c->locked||c->mimicHost||c->mimicShell||
           EventCacheOwns(c)||RoomThemeVaultChest(i)||SpatialCabinetTiers(c)||
           ((c->content==2||c->content==3)&&direct<=1)||
           VHDeck((int)c->x,(int)c->y)!=VHDeck((int)o->x,(int)o->y)||
           SpatialAlcoveGeometryAt(c->x,c->y,NULL,NULL,NULL,NULL))continue;
        const SpatialAnchor *a=SpatialAnchorFind(ANCHOR_CONTAINER,i);
        if(a&&(a->flushVault||a->recess||a->supportKind==SUPPORT_WALL_INSET))continue;
        float d=Dist2(c->x,c->y,o->x,o->y);if(d<best){slot=i;best=d;}
    }
    /* No optional stock means a bolted shipping crate, not an empty hopper
       or a newly minted supply. Never unpack a guaranteed wall/quest box. */
    if(slot<0)return;
    o->cart.cargoSlot=slot;
    Cart260CargoSocket(&o->cart,o->x,o->y,&containers[slot].x,&containers[slot].y,NULL);
}
int EnvCart260Place(unsigned seed,int index,float cx,float cy){
    (void)cx;(void)cy;
    if(s_e.objCount>=ENV_WORLD_OBJ_MAX)return 0;
    unsigned char open[C260_N]={0},clear[C260_N]={0},seen[C260_N];
    for(int y=1;y<MAP_HEIGHT-1;y++)for(int x=1;x<MAP_WIDTH-1;x++){
        int j=y*MAP_WIDTH+x;float wx=x+.5f,wy=y+.5f;
        open[j]=!Blocked(wx,wy);
        clear[j]=open[j]&&(!VerticalActive()||!VerticalReserved(x,y))&&
           !FixtureNearGate(wx,wy)&&!Cart260Critical(wx,wy)&&!P1ProtectedMouth(wx,wy)&&SpotClear(wx,wy,.74f,0,-1)&&FixtureSpace(wx,wy)>.84f;
    }
    int pc=(int)posY*MAP_WIDTH+(int)posX;
    int reachable=Cart260Flood(seen,open,pc,-1,-1);
    if(!reachable)return 0;
    unsigned off=(seed^(unsigned)index*2654435761u)%C260_N;
    int maxLen=3+(int)((seed>>12)%3u);
    for(int length=maxLen;length>=3;--length)for(int j=0;j<C260_N;j++){
        int v=(j+off)%C260_N;if(!clear[v]||!seen[v])continue;
        int x=v%MAP_WIDTH,y=v/MAP_WIDTH;
        for(int axis=0;axis<2;axis++){
            int dx=(axis==(int)(seed&1)),dy=1-dx,step=dx+MAP_WIDTH*dy,ok=1;
            if(!Cart260Inside(x-dx,y-dy)||!Cart260Inside(x+dx*(length+1),y+dy*(length+1)))continue;
            int deck=VHDeck(x,y);
            for(int t=-1;t<=length+1;t++){
                int p=v+t*step;if(!clear[p]||!seen[p]||VHDeck(x+t*dx,y+t*dy)!=deck){ok=0;break;}
            }
            if(!ok||Dist2(x+.5f,y+.5f,posX,posY)<2.f||!Cart260CanPark(open,v,step,length,reachable))continue;
            PushObj(ENV_OBJ_MINE_CART,x+.5f,y+.5f,(float)dx,(float)dy,99);
            EnvWorldObject *o=&s_e.objs[s_e.objCount-1];
            o->cart=(EnvCart260State){.ax=o->x,.ay=o->y,.length=(float)length,.sign=1,.mode=CART260_PARKED,.cargoSlot=-1,.variant=(int)((seed>>6)%3)};
            Cart260Mount(o);return 1;
        }
    }
    fprintf(stderr,"P1 cart generation rejected: seed=%u reachable=%d reason=no safe reversible rail\n",seed,reachable);
    return 0;
}
#define Cart260Place EnvCart260Place

/* Collision excludes exactly the moving chassis and its bound cargo, not
   neighbouring containers. Axis-aligned bounds are the measured half extents. */
static int Cart260Static(const EnvWorldObject *o,float x,float y){
    float hx=o->dirX!=0?CART260_HALF_LENGTH:CART260_HALF_WIDTH;
    float hy=o->dirY!=0?CART260_HALF_LENGTH:CART260_HALF_WIDTH;
    for(int b=(int)floorf(y-hy);b<=(int)floorf(y+hy);b++)
      for(int a=(int)floorf(x-hx);a<=(int)floorf(x+hx);a++)
        if(!Cart260Inside(a,b)||worldMap[b][a]||PropBlocksAt(a,b)||SpatialSolidRecessCell(a,b)||
           VHDeck(a,b)!=VHDeck((int)o->cart.ax,(int)o->cart.ay))return 0;
    if(SpatialVaultFaceBlocks(x,y)||Env256F8SideLaneBlockedAt(x,y)||
       !SpotClear(x,y,.66f,1,o->cart.cargoSlot))return 0;
    for(int i=0;i<s_e.objCount;i++){
        const EnvWorldObject *a=&s_e.objs[i]; if(!a->active||a==o)continue;
        if(a->kind==ENV_OBJ_ROLL_SHUTTER&&!a->state)continue;
        if(a->kind==ENV_OBJ_BROKEN_GLASS||a->kind==ENV_OBJ_PUDDLE||a->kind==ENV_OBJ_ISO_CURTAIN)continue;
        if(fabsf(a->x-x)<=hx+.22f&&fabsf(a->y-y)<=hy+.22f)return 0;
    }return 1;
}
static float Cart260Runway(const EnvWorldObject *o,int sign){
    float t=Cart260Along(o,o->x,o->y),dist=fmaxf(0,sign>0?o->cart.length-t:t),clear=0;
    for(float d=.0625f;clear<dist-.0001f;d+=.0625f){
        float s=fminf(d,dist);
        if(!Cart260Static(o,o->x+sign*s*o->dirX,o->y+sign*s*o->dirY))break;
        clear=s;
    }return clear;
}
static int Cart260Facing(const EnvWorldObject *o,float px,float py){
    float rx=px-o->x,ry=py-o->y,along=rx*o->dirX+ry*o->dirY,side=rx*o->dirY-ry*o->dirX;
    int sign=along<0?1:-1;
    if(fabsf(along)<.55f||fabsf(side)>.58f||rx*rx+ry*ry>3.24f||
      (dirX*o->dirX+dirY*o->dirY)*sign<.63f||!HasLOS(px,py,o->x,o->y))return 0;
    return sign;
}
static const char *Cart260Check(const EnvWorldObject *o,float px,float py,int *sign){
    *sign=0;
    if(o->cart.mode!=CART260_PARKED||o->cooldown>.001f)return Tr("WAIT FOR THE CART","请等待矿车停稳");
    int s=Cart260Facing(o,px,py);
    if(!s)return Tr("STAND BEHIND THE HANDLE","请站到把手后方");
    if(stamina<8)return Tr("NOT ENOUGH STAMINA","体力不足");
    if(Cart260Runway(o,s)<.9999f)return Tr("TRACK BLOCKED / TRY OTHER SIDE","前方受阻，请换侧推动");
    *sign=s;return Tr("PUSH CART / 8 STAMINA","推矿车 / 8体力");
}
int EnvCart260Prompt(int index,float px,float py,char *text,int cap){
    if(index<0||index>=s_e.objCount)return 0;
    const EnvWorldObject *o=&s_e.objs[index];if(!o->active||!o->cart.mode)return 0;
    int sign;const char *msg=Cart260Check(o,px,py,&sign);
    if(text&&cap>0)snprintf(text,(size_t)cap,"%s",msg);
    return sign!=0;
}
static int Cart260TryStart(EnvWorldObject *o,float px,float py,char *text,int cap){
    int sign;const char *msg=Cart260Check(o,px,py,&sign);
    if(sign){o->cart.sign=sign;o->cart.mode=CART260_PREPARING;o->cart.prep=.18f;msg=Tr("BRACING CART","准备推车");}
    if(text&&cap>0)snprintf(text,(size_t)cap,"%s",msg);
    return sign!=0;
}

int EnvCart260CargoHandle(int slot,float px,float py){
    if(!EnvP1FloorActive())return -1;
    for(int i=0;i<s_e.objCount;i++){
        EnvWorldObject *o=&s_e.objs[i];
        if(o->active&&o->cart.mode&&o->cart.cargoSlot==slot&&Cart260Facing(o,px,py))return i;
    }return -1;
}
void EnvCart260Interrupt(void){
    for(int i=0;i<s_e.objCount;i++){
        EnvCart260State *c=&s_e.objs[i].cart;
        if(c->mode==CART260_PREPARING){c->mode=CART260_PARKED;c->prep=0;}
    }
}
