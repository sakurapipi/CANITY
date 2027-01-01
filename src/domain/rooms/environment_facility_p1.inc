/* Private to environment_256.c. Reach is measured in traversable same-deck
 * corridors, not radial distance through masonry. Cache active source fields;
 * invalidate within a frame when a real barrier changes. */
#include "environment_facility_p1.h"
#include "airlock.h"
#include "protocol.h"
#include "skills.h"
#include "lockbox.h"
#include "present_api.h"
/* Inter-module ABI; generation and hearing are provided by their own modules. */
#include "env_shelf260.h"
float EnvP1FixtureSound(int kind,float x,float y,float baseRadius,int emittingHunter);
#define P1_N (MAP_WIDTH*MAP_HEIGHT)
static int p1Cell(int x,int y){return x>0&&y>0&&x<MAP_WIDTH-1&&y<MAP_HEIGHT-1&&!worldMap[y][x];}
static int p1Deck(int x,int y){return (VHOpen()||VerticalActive())?VHDeck(x,y):0;}
static void p1Distances(float sx,float sy,int radius,unsigned char *dist){
    int x=(int)sx,y=(int)sy,queue[P1_N],head=0,tail=0;
    const int dx[]={1,0,-1,0},dy[]={0,1,0,-1};
    RoomBarrierShape shapes[ENV_WORLD_OBJ_MAX+1]; int n=RoomBarriersForNavigation(shapes);
    memset(dist,255,P1_N);if(!p1Cell(x,y))return;
    int deck=p1Deck(x,y);queue[tail++]=y*MAP_WIDTH+x;dist[queue[0]]=0;
    while(head<tail){int a=queue[head++],d=dist[a];if(d>=radius)continue;
        for(int k=0;k<4;k++){int i=a%MAP_WIDTH+dx[k],j=a/MAP_WIDTH+dy[k],b=j*MAP_WIDTH+i;
          if(!p1Cell(i,j)||dist[b]!=255||p1Deck(i,j)!=deck||!RoomNewNavEdgeOpen(shapes,n,a%MAP_WIDTH,a/MAP_WIDTH,i,j))continue;
          queue[tail++]=b;dist[b]=(unsigned char)(d+1);
        }
    }
}
typedef struct {unsigned epoch;int x,y;unsigned char d[P1_N];} P1Field;
static P1Field p1ReachFields[ENV_WORLD_OBJ_MAX];
static unsigned p1Epoch=1;
static void p1Invalidate(void){if(++p1Epoch==0){memset(p1ReachFields,0,sizeof p1ReachFields);p1Epoch=1;}}
static int p1Reach(const EnvWorldObject *o,float x,float y,int budget){
    if(!p1Cell((int)x,(int)y)||Dist2(o->x,o->y,x,y)>(budget+1.f)*(budget+1.f))return 0;
    int idx=(int)(o-s_e.objs);if(idx<0||idx>=s_e.objCount)return 0;
    P1Field *f=p1ReachFields+idx;
    if(f->epoch!=p1Epoch||f->x!=(int)o->x||f->y!=(int)o->y){
        p1Distances(o->x,o->y,10,f->d);f->epoch=p1Epoch;f->x=(int)o->x;f->y=(int)o->y;
    }
    return f->d[(int)y*MAP_WIDTH+(int)x]<=budget;
}
int EnvP1FixtureLocalReach(float ax,float ay,float bx,float by,int budget){
    if(!p1Cell((int)bx,(int)by)||budget<0)return 0;
    if(budget<=10)for(int i=0;i<s_e.objCount;i++)if(s_e.objs[i].active&&s_e.objs[i].x==ax&&s_e.objs[i].y==ay)return p1Reach(&s_e.objs[i],bx,by,budget);
    unsigned char d[P1_N];p1Distances(ax,ay,budget,d);return d[(int)by*MAP_WIDTH+(int)bx]<=budget;
}
/* A dark floor permits manual lighting only. Outages, story locks and
   unpowered feeder zones still win, including on a permanent-night floor. */
static int p1LightingPower(float x,float y){
    return !campaignMode&&!ProtocolStoryActive()&&!Sys256ExpandedAnomaly(END_ANOM_POWER_FAIL)&&
           !DailyPowerLostAt(x,y)&&levelEvent!=EV_BLACKOUT&&(!grid257.count||CircuitLight(x,y)>=0);
}
static int p1PowerHere(float x,float y){
    return !Sys256ExpandedAnomaly(END_ANOM_PERMA_DARK)&&p1LightingPower(x,y);
}
/* A sub-breaker controls only its local, connected five-cell branch. It
   cannot repair regional cuts or satisfy the level's main progression task. */
static int p1BranchOn(float x,float y){
    for(int i=0;i<s_e.objCount;i++){const EnvWorldObject *b=&s_e.objs[i];
        if(b->active&&b->kind==ENV_OBJ_BREAKER_SUB&&!b->state&&p1Reach(b,x,y,5))return 0;
    }return 1;
}
static int p1FacilityPower(float x,float y){return p1PowerHere(x,y)&&p1BranchOn(x,y);}
float EnvP1ServiceLamp(float x,float y){
    if(!EnvP1FloorActive()||!p1PowerHere(x,y))return 0;
    for(int i=0;i<s_e.objCount;i++){const EnvWorldObject *o=&s_e.objs[i];if(!o->active)continue;
        int r=o->kind==ENV_OBJ_SERVICE_CAB&&o->state==1?10:o->kind==ENV_OBJ_DISTRIBUTION_BOX&&o->state==2?8:0;
        if(r&&p1Reach(o,x,y,r))return 1;
    }return 0;
}
int EnvP1FanArea(float x,float y,float radius){
    if(!EnvP1FloorActive()||radius<=0)return 0;
    for(int i=0;i<s_e.objCount;i++){const EnvWorldObject *o=&s_e.objs[i];if(o->active&&o->kind==ENV_OBJ_VENT_FAN&&o->state==2&&p1Reach(o,x,y,(int)radius))return 1;}return 0;
}
int EnvP1JetAt(const EnvWorldObject *o,float x,float y){
    if(!o||!o->active||o->state!=1||o->timer<=0||p1Deck((int)o->x,(int)o->y)!=p1Deck((int)x,(int)y))return 0;
    float len=hypotf(o->dirX,o->dirY),dx=x-o->x,dy=y-o->y;if(len<.01f)return 0;
    float t=(dx*o->dirX+dy*o->dirY)/len,w=fabsf(dx*o->dirY-dy*o->dirX)/len;
    return t>=-.22f&&t<=3.0f&&w<.38f+.05f*fmaxf(0,t)&&HasLOS(o->x,o->y,x,y);
}
static int p1Supply(EnvWorldObject *o,unsigned seed,int locker){
    /* Conditional fallback remains a REAL reserved item; never invent a tool or
       spend the floor's last guaranteed resource to satisfy a category roll. */
    if(EnvP5Generation()){
        unsigned stock=(seed&1u)?P5_BATTERY:P5_STONE;
        if(!p5Reserve(o,stock))return 0;
        o->p1.reward=stock==P5_BATTERY?2:4;
        if(locker)o->p1.variant=stock==P5_BATTERY?0:1;
        return 1;
    }
    const int all[]={2,3,6,7,8,9,4,5},door[]={2,4,10,5};int n=locker?8:4;
    for(int j=0;j<n;j++){int item=(locker?all:door)[(seed+j)%n];
        int ref=locker?EnvP1ReserveLockerLoot(item):EnvP1ReserveOptionalLoot(item,-1);
        if(!ref||!EnvP1OptionalStockReserved(ref,item))continue;
        o->p1.containerRef=ref;o->p1.reward=item;
        if(locker)o->p1.variant=item==2?0:item==3?2:1;
        return 1;
    }return 0;
}
static int p1Through(float x,float y,float *ax,float *ay){
    int i=(int)x,j=(int)y;
    if(!p1Cell(i,j)||!FixtureAllowsBypass(x,y))return 0;
    if(p1Cell(i-1,j)&&p1Cell(i+1,j)){*ax=0;*ay=1;return 1;}
    if(p1Cell(i,j-1)&&p1Cell(i,j+1)){*ax=1;*ay=0;return 1;}return 0;
}
static int p1HideMouth(EnvWorldObject *o){
    /* The annex installs its service booth after furniture generation. */
    if(hideSpotCount>=HIDESPOT_MAX-(AirHasAnnex()?1:0))return 0;
    float x=o->x,y=o->y;
    if(!p1Cell((int)x,(int)y)||!FixtureAllowsBypass(x,y))return 0;
    for(int i=0;i<hideSpotCount;i++)if(Dist2(x,y,hideSpots[i].x,hideSpots[i].y)<1.5f)return 0;
    /* Allocate an inactive real cover index now, not from a latent random roll on open. */
    int slot=hideSpotCount++;hideSpots[slot]=(HideSpot){.x=x,.y=y,.kind=0};
    o->p1.containerRef=slot+1;return 1;
}
int EnvP1FacilitySpawnPlan(EnvWorldObject *o,unsigned seed){
    if(!o||!p1Cell((int)o->x,(int)o->y))return 0;
    o->p1.originX=o->x;o->p1.originY=o->y;
    switch(o->kind){
    case ENV_OBJ_ACCESS_DOOR:{
        unsigned f=seed%100;o->p1.variant=f<45?0:f<85?1:2;
        if(!o->p1.variant&&p1Through(o->x,o->y,&o->dirX,&o->dirY))return 1;
        if(o->p1.variant==2&&p1HideMouth(o))return 1;
        o->p1.variant=1;if(p1Supply(o,seed/100,0))return 1;
        o->p1.variant=2;return p1HideMouth(o);
    }
    case ENV_OBJ_EMERGENCY_LOCKER:o->usesLeft=1;return p1Supply(o,seed,1);
    case ENV_OBJ_BROADCAST:{
        unsigned char d[P1_N];int best=-1;unsigned seen=0;
        p1Distances(o->x,o->y,24,d);
        for(int k=0;k<P1_N;k++)if(d[k]>=12&&d[k]<=24&&!VerticalStair(k%MAP_WIDTH,k/MAP_WIDTH)&&!PropBlocksAt(k%MAP_WIDTH,k/MAP_WIDTH)){
            seed=seed*1664525u+1013904223u;if(seed%++seen==0)best=k;
        }
        if(best<0)return 0;
        o->p1.pairX=best%MAP_WIDTH+.5f;o->p1.pairY=best/MAP_WIDTH+.5f;o->usesLeft=1;return 1;
    }
    case ENV_OBJ_DECAYED_PLANK:case ENV_OBJ_HANGING_CARGO:
        o->usesLeft=1;return !VerticalStair((int)o->x,(int)o->y)&&p1Through(o->x,o->y,&o->dirX,&o->dirY);
    case ENV_OBJ_LEAK_PIPE:case ENV_OBJ_STEAM_VALVE:{
        int dx[]={1,0,-1,0},dy[]={0,1,0,-1};int best=0;float vx=0,vy=0;
        for(int j=0;j<4;j++){int k=(int)((seed+j)%4),d=0;
            for(int a=1;a<=3;a++){if(!p1Cell((int)o->x+dx[k]*a,(int)o->y+dy[k]*a))break;d++;}
            if(d>best){best=d;vx=(float)dx[k];vy=(float)dy[k];}
        }if(!best)return 0;o->dirX=vx;o->dirY=vy;if(o->kind==ENV_OBJ_LEAK_PIPE)o->usesLeft=1;return 1;
    }
    case ENV_OBJ_DISTRIBUTION_BOX:o->p1.choice=0;o->usesLeft=1;break;
    default:break;
    }return 1;
}
int EnvP1BroadcastStart(int index){
    EnvWorldObject *o=EnvP1WorldObjectMutable(index);if(!EnvP1FloorActive()||!o||!o->active||o->kind!=ENV_OBJ_BROADCAST||o->state||o->usesLeft<=0||!p1Cell((int)o->p1.pairX,(int)o->p1.pairY))return 0;
    o->state=1;o->timer=3;o->usesLeft--;return 1;
}
static void p1Emit(EnvWorldObject *o,int kind,float r,int sfx){
    float actual=EnvP1FixtureSound(kind,o->x,o->y,r,-1);if(actual>0)AudioPlayWorld(sfx,o->x,o->y,.64f*fminf(1.f,actual/r),actual,2);
}
int EnvP5MagneticTrigger(int index,int commit){
    EnvWorldObject *o=EnvP1WorldObjectMutable(index);
    if(!o||!o->active||!EnvP1FloorActive()||o->state||o->cooldown>0||
        (o->kind!=ENV_OBJ_MECH_CLOCK&&o->kind!=ENV_OBJ_IRON_CHAIN))return 0;
    if(!(o->p1.flags&P5_EPOCH)){
        /* A carried tool must not silently convert an old floor's semantics. */
        if(o->kind==ENV_OBJ_IRON_CHAIN){
            if(commit){o->sway=1;o->cooldown=.6f;p1Emit(o,SK_IMPACT,15,SFX_METAL_SCRAPE);p4Commit(index,0);}
            return 1;
        }
        if(commit)p4Commit(index,0); /* old clock credits winding */
    }
    if(commit && o->kind==ENV_OBJ_MECH_CLOCK && (o->p1.flags&P5_EPOCH)){
        /* Pulling the striker remotely rings now; winding by hand still
           uses its own four-second timer and cannot double-credit this ring. */
        o->state=0;o->timer=0;o->cooldown=10;o->sway=1;
        p1Emit(o,SK_PIPE,18,SFX_ECHO);p4Commit(index,0);return 1;
    }
    if(commit){
        o->state=1;o->timer=o->kind==ENV_OBJ_IRON_CHAIN?3.5f:4.f;o->cooldown=o->kind==ENV_OBJ_MECH_CLOCK?10:0;
        if(o->kind==ENV_OBJ_IRON_CHAIN)o->p1.hold=Dist2(posX,posY,o->x,o->y)<=.72f*.72f&&VerticalContact(posX,posY,o->x,o->y)?1.f:0.f;
    }
    return 1;
}
static int p1StockValid(const EnvWorldObject *o){
    if(o->p1.flags&P5_EPOCH)return (o->p1.flags&P5_STOCK)&&o->p1.auxTime>0;
    return EnvP1OptionalStockReserved(o->p1.containerRef,o->p1.reward);
}
static int p1Grant(EnvWorldObject *o){
    int c=o->p1.reward;if(o->state!=1||!p1StockValid(o))return 0;
    if(o->p1.flags&P5_EPOCH){
        if(!p5Collect(o))return 0;
        if(o->p1.auxTime<=0){o->state=2;o->usesLeft=0;}
        AudioPlayWorld(SFX_PICKUP,o->x,o->y,.5f,5,1);return 1;
    }
    if(c==2){if(battery>=BatteryMax())return 0;
        battery=fminf(BatteryMax(),battery+BATTERY_PICKUP);energy=fminf(ENERGY_MAX,energy+ENERGY_FROM_BATTERY);}
    else if(c==3){if(sanity>=SanityMax())return 0;sanity=fminf(SanityMax(),sanity+25.f*RunSanityGainMul());}
    else if(c==10){if(carryGold>=INT_MAX)return 0;
        int before=carryGold;WalletAddRun(80);int gain=carryGold-before;
        totalGoldEarned=totalGoldEarned>INT_MAX-gain?INT_MAX:totalGoldEarned+gain;}
    else{int slot=c==4||c==5?1:c-4;if(slot<1||slot>5||InventoryCount(slot)>=RunItemCap(slot))return 0;
        int *count[]={NULL,&bottles,&smokeBombs,&gluePots,&echoBolts,&decoys};++*count[slot];}
    o->state=2;o->usesLeft=0;AudioPlayWorld(SFX_PICKUP,o->x,o->y,.6f,6,1);return 1;
}
int EnvP1FacilityChoice(int index,int delta){EnvWorldObject *o=EnvP1WorldObjectMutable(index);
    if(!o||!o->active||!EnvP1FloorActive()||o->kind!=ENV_OBJ_DISTRIBUTION_BOX||o->state!=1)return 0;
    o->p1.choice=(o->p1.choice+(delta%3)+3)%3;return 1;
}
void EnvP1CancelFacilityChoices(void){if(!EnvP1FloorActive())return;
    for(int i=0;i<s_e.objCount;i++)if(s_e.objs[i].kind==ENV_OBJ_DISTRIBUTION_BOX&&s_e.objs[i].state==1)s_e.objs[i].state=0;
}
const char *EnvP1FacilityHint(int index){
    const EnvWorldObject *o=Env256WorldObjectAt(index);if(!o||!EnvP1FloorActive())return "";
    if(o->p1.flags&P5_EPOCH){
        static char detail[144];
        if(o->kind==ENV_OBJ_BROKEN_GLASS&&o->state&&(o->p1.flags&P5_STONE)&&o->p1.auxTime>0)
            return Tr("TAKE STONE / INVENTORY SPACE REQUIRED","领取投石 / 需要背包空间");
        if(o->kind==ENV_OBJ_MOVABLE_SHELF && !o->state){
            const char *why=NULL;float x,y;
            if(!EnvP1ShelfPreview(index,posX,posY,&x,&y,&why) && why)return why;
            const char *what=o->p1.reward==SHELF_HIDE?Tr("HIDE","藏身处"):
                o->p1.reward==SHELF_CACHE?Tr("CACHE","隐藏补给箱"):
                o->p1.reward==SHELF_SUPPLY?Tr("DRAWER","物资抽屉"):Tr("SHORTCUT","侧通道");
            snprintf(detail,sizeof detail,Tr("PUSH / %s / 15 STAMINA","推动 / %s / 15体力"),what);
            return detail;
        }
        if((o->p1.flags&P5_STOCK)&&o->kind!=ENV_OBJ_BROKEN_GLASS){
            if(o->p1.auxTime<=0)return Tr("EMPTY","已取完");
            if(o->p1.flags&P5_BATTERY)snprintf(detail,sizeof detail,Tr("%s / BATTERY +%.1f","%s / 电量 +%.1f"),
                o->state?Tr("OPEN","已开"):Tr("SUPPLY","补给"),o->p1.auxTime);
            else snprintf(detail,sizeof detail,"%s / %s x1",o->state?Tr("OPEN","已开"):Tr("SUPPLY","补给"),InventoryName(1));
            return detail;
        }
        if(o->kind==ENV_OBJ_MOVABLE_SHELF)return o->state?Tr("MOVED","已移动"):
            o->p1.reward==SHELF_HIDE?Tr("HIDING RECESS / 15 STAMINA","藏点 / 15体力"):Tr("SIDE PASSAGE / 15 STAMINA","侧路 / 15体力");
        if(o->kind==ENV_OBJ_IRON_CHAIN||o->kind==ENV_OBJ_MECH_CLOCK||
           o->kind==ENV_OBJ_HANGING_CARGO||o->kind==ENV_OBJ_LEAK_PIPE||o->kind==ENV_OBJ_ROLL_SHUTTER){
            if(o->timer>0){snprintf(detail,sizeof detail,Tr("ACTIVE / %.1fs","已启动 / %.1f秒"),o->timer);return detail;}
            if(o->cooldown>0){snprintf(detail,sizeof detail,Tr("COOLDOWN / %.1fs","冷却 / %.1f秒"),o->cooldown);return detail;}
            if(o->kind==ENV_OBJ_IRON_CHAIN)return Tr("SET CHAIN / 3.5s / 15 CELLS","设置铁链 / 3.5秒 / 15格");
            if(o->kind==ENV_OBJ_MECH_CLOCK)return Tr("WIND CLOCK / 4s","设置机械钟 / 4秒");
        }
        if(o->kind==ENV_OBJ_BROADCAST&&!o->state){
            snprintf(detail,sizeof detail,Tr("REMOTE SPEAKER / %.0f CELLS / 3s","远端喇叭 / %.0f格 / 3秒"),
                     sqrtf(Dist2(o->x,o->y,o->p1.pairX,o->p1.pairY)));return detail;
        }
        if(o->kind==ENV_OBJ_EMERG_GEN&&o->usesLeft<=0)return Tr("GENERATOR EMPTY","发电机已用尽");
        if(o->kind==ENV_OBJ_SERVICE_CAB&&o->state)return Tr("ALREADY SERVICED","已检修");
        if(o->kind==ENV_OBJ_ACCESS_DOOR)return o->state?Tr("OPEN","已开"):o->p1.variant==2?Tr("HIDING SPACE","藏点"):Tr("SIDE PASSAGE","侧路");
        if(o->kind==ENV_OBJ_DISTRIBUTION_BOX&&o->state>=2)return Tr("DISTRIBUTION COMMITTED","配电已确认");
    }
    if(o->kind==ENV_OBJ_DISTRIBUTION_BOX&&o->state==1){
        const char *en[]={"LIGHT","BATTERY","NOISE"},*zh[]={"照明","补电","声诱"};
        static char line[128];char left[24],right[24];int k=(unsigned)o->p1.choice%3;
        snprintf(left,sizeof left,"%s",VkName(g_bindings[ACT_MENU_LEFT]));
        snprintf(right,sizeof right,"%s",VkName(g_bindings[ACT_MENU_RIGHT]));
        snprintf(line,sizeof line,"[%s] < %s > [%s] / [%s] %s",left,Tr(en[k],zh[k]),right,VkName(g_bindings[ACT_INTERACT]),Tr("CONFIRM","确认"));return line;}
    if(o->kind==ENV_OBJ_EMERG_GEN&&!o->cooldown&&o->usesLeft>0){
        float gain=fminf(.25f*BatteryMax(),BatteryMax()-battery);
        if(gain<.001f)return Tr("BATTERY FULL","电量已满");
        static char info[96];snprintf(info,sizeof info,"[%s] %s +%.0f",VkName(g_bindings[ACT_INTERACT]),Tr("BATTERY","电量"),gain);return info;}
    if(o->kind==ENV_OBJ_IRON_CHAIN&&!o->cooldown){
        static char info[96];snprintf(info,sizeof info,"[%s] %s",VkName(g_bindings[ACT_INTERACT]),Tr("RATTLE CHAIN","拉动铁链"));return info;}
    if((o->kind==ENV_OBJ_LIGHT_SWITCH||o->kind==ENV_OBJ_VENT_FAN||o->kind==ENV_OBJ_BREAKER_SUB)&& !o->state &&
       !(o->kind==ENV_OBJ_VENT_FAN?p1PowerHere(o->x,o->y):p1LightingPower(o->x,o->y)))return Tr("LOCAL CIRCUIT HAS NO POWER","线路无电，无法开启");
    if((o->kind==ENV_OBJ_LIGHT_SWITCH||o->kind==ENV_OBJ_VENT_FAN)&&!o->state&&!p1BranchOn(o->x,o->y))
        return Tr("RESTORE LOCAL BREAKER FIRST","请先恢复局部断路器");
    if(o->kind==ENV_OBJ_LIGHT_SWITCH){
        static char circuit[108];
        if(o->state)snprintf(circuit,sizeof circuit,Tr("SWITCH OFF   /   %d s left","切断照明   /   剩余 %d 秒"),(int)ceilf(o->timer));
        else snprintf(circuit,sizeof circuit,"%s",Tr("POWER LIGHTS   /   60 s","开启照明   /   60 秒"));
        return circuit;
    }
    if((o->kind==ENV_OBJ_EMERGENCY_LOCKER||(o->kind==ENV_OBJ_ACCESS_DOOR&&o->p1.variant==1))&&o->state==1&&!p1StockValid(o))
        return Tr("NO SUPPLIES AVAILABLE","补给不可用");
    if(o->kind==ENV_OBJ_EMERGENCY_LOCKER&&o->state==1)return Tr("TAKE SUPPLIES","领取补给");
    if(o->kind==ENV_OBJ_VENT_FAN&&o->state)return Tr("STOP VENTILATION","关闭通风");
    if(o->kind==ENV_OBJ_ACCESS_DOOR&&o->p1.variant==1&&o->state==1)return Tr("TAKE SUPPLIES","领取补给");
    return "";
}
