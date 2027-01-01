#include "vertical258.h"
#include "environment_256.h"
#include "common.h"
#include "airlock.h"
#include "state.h"
#include "world_api.h"
#include "player_api.h"
#include "present_api.h"
#include "loop_api.h"
#include "loop_private.h"
#include "wallet.h"
#include "lang.h"
#include "plat.h"
#include "lockbox.h"
#include "room_theme.h"
#include "config_256.h"
#include "map_rooms.h"
#include "system_256.h"
#include "wrist_target.h"
#include "tactical_tools.h"
#include "tactical_256.h"

enum { CHEST, SWITCH, ESCAPE, NOISE, PRESSURE, PAY, CHEST_ROUTE };
static int walkSteps,goalDeck=-1,line=-1,chest=-1;
int VHWristGoal(void){return goalDeck;}
int VHLine(void){return line;}
static int field[MAP_HEIGHT*MAP_WIDTH],fieldOrigin=-1;
int VHWristDelta(void){
    if(goalDeck<0 || !VerticalActive())return 0;
    return goalDeck-(int)floorf(VerticalHeight(posX,posY)/STORY_H+.5f);
}
int VHWristSteps(void){return walkSteps;}
/* A single bounded flood from the player ranks all live feeders. */
int VHWalkDistance(float x,float y){
    int origin=(int)posY*MAP_WIDTH+(int)posX;
    if((unsigned)origin>=MAP_WIDTH*MAP_HEIGHT||x<0||x>=MAP_WIDTH||y<0||y>=MAP_HEIGHT)return -1;
    if(fieldOrigin!=origin){
        int q[MAP_WIDTH*MAP_HEIGHT],h=0,t=1;
        q[0]=origin;memset(field,-1,sizeof field);field[origin]=0;
        fieldOrigin=origin;
        while(h<t){
            int i=q[h++],a=i%MAP_WIDTH,b=i/MAP_WIDTH;
            const int dx[]={1,-1,0,0},dy[]={0,0,1,-1};
            for(int k=0;k<4;k++){
                int u=a+dx[k],v=b+dy[k],j=v*MAP_WIDTH+u;
                if(u<1||v<1||u>=MAP_WIDTH-1||v>=MAP_HEIGHT-1||field[j]>=0||
                   Blocked(u+.5f,v+.5f)||Env256MovementSegmentBlocked(a+.5f,b+.5f,u+.5f,v+.5f))continue;
                field[j]=field[i]+1;q[t++]=j;
            }
        }
        VHRoute((unsigned)t);
    }
    return field[(int)y*MAP_WIDTH+(int)x];
}
static int manual=-1,wasDown,route=-1,lastLevel;
static float lift,held,tap,noise,refresh;
static int stairHint;
static const char *stairTip;
void WristWorldSound(float x,float y,float vol,float radius){
    if(!air.enabled || air.phase || radius<=0)return;
    float strength=vol*(1-hypotf(x-posX,y-posY)/radius);
    noise=fminf(1,fmaxf(noise,strength));
}
/* Point down the next open corridor. Do not light up unexplored map cells. */
static int nextCell(float goalX,float goalY){
    enum { N=MAP_WIDTH*MAP_HEIGHT };
    int q[N],prev[N],head=0,tail=0;
    if(posX<0 || posY<0 || goalX<0 || goalY<0 || posX>=MAP_WIDTH || posY>=MAP_HEIGHT || goalX>=MAP_WIDTH || goalY>=MAP_HEIGHT)return -1;
    walkSteps=0;
    int start=(int)posY*MAP_WIDTH+(int)posX,end=(int)goalY*MAP_WIDTH+(int)goalX;
    memset(prev,-1,sizeof prev);prev[start]=start;q[tail++]=start;
    while(head<tail){
        int i=q[head++],x=i%MAP_WIDTH,y=i/MAP_WIDTH;
        if(i==end){
            VHRoute((unsigned)head);
            goalDeck=VHDeck(end%MAP_WIDTH,end/MAP_WIDTH);
            if(start==end)return start;
            walkSteps=1;
            while(prev[i]!=start){walkSteps++;i=prev[i];}
            return i;
        }
        const int dx[]={1,-1,0,0},dy[]={0,0,1,-1};
        for(int k=0;k<4;k++){
            int a=x+dx[k],b=y+dy[k],j=b*MAP_WIDTH+a;
            if((unsigned)a>=MAP_WIDTH || (unsigned)b>=MAP_HEIGHT || prev[j]!=-1 || worldMap[b][a] || (j!=end && Blocked(a+.5f,b+.5f)))continue;
            if((VHOpen() || CircuitIsolated()) && Env256MovementSegmentBlocked(x+.5f,y+.5f,a+.5f,b+.5f))continue;
            prev[j]=i;q[tail++]=j;
        }
    }
    return -1;
}
void WristSelectMaster(void){
    manual=-1;line=route=goalDeck=fieldOrigin=-1;refresh=0;
    wasDown=0;held=tap=0;
}
static int switchKnown(void){
    if(CircuitIsolated()){
        if(breakerOpen || CircuitMasterReady())return !breakerOpen;
        for(int i=0;i<3;i++)if(CircuitPanelReady(i) && CircuitDiscovered(i))return 1;
        return 0;
    }
    if(grid257.count)return !breakerOpen;
    int x=(int)breaker.x,y=(int)breaker.y;
    return breaker.active && !breakerOpen && (unsigned)x<MAP_WIDTH && (unsigned)y<MAP_HEIGHT &&
        ((VHOpen() && fusesHeld>=fusesNeeded) || explored[y][x] || (abs(x-(int)posX)<=6 && abs(y-(int)posY)<=6));
}
static int modeNow(void){
    if(!air.enabled)return CHEST;
    if(air.phase)return CounterRow()>=0?PAY:PRESSURE;
    if(hiddenIn>=0)return NOISE;
    if(manual>=0)return manual;
    if(breakerOpen)return ESCAPE;
    if(CircuitIsolated() && !breakerOpen)return SWITCH;
    if((grid257.count || fusesHeld>=fusesNeeded) && switchKnown())return SWITCH;
    return CHEST;
}
int WristTracingCircuit(void){return CircuitIsolated() && !breakerOpen && modeNow()==SWITCH;}
/* Project only for the 11x11 acquisition window. Route finding always uses
   original atlas positions. A remote deck must have been explored first. */
static int detectedChest(void){
    int here=(int)floorf(VerticalHeight(posX,posY)/STORY_H+.5f),ox,oy,best=-1;
    VHOffset(here,&ox,&oy);
    Container candidates[MAX_CONTAINERS];
    unsigned vault=0;
    float nearest=1.e20f;
    int live=CanityRules256Active();
    for(int i=0;i<containerCount && i<MAX_CONTAINERS;i++){
        Container *c=&candidates[i];*c=containers[i];
        int x=(int)c->x,y=(int)c->y;
        if(!c->active || c->searched || c->mimicHost || (unsigned)x>=MAP_WIDTH ||
           (unsigned)y>=MAP_HEIGHT || !explored[y][x] || VerticalStair(x,y)){
            c->active=0;continue;
        }
        int deck=VHDeck(x,y),a,b;
        VHOffset(deck,&a,&b);
        c->x+=ox-a;c->y+=oy-b;
        /* Keep distant locks in the selector's history when leaving the window. */
        if(abs((int)floorf(c->x)-(int)posX)>5 || abs((int)floorf(c->y)-(int)posY)>5)continue;
        if(live && roomTheme.active && RoomThemeVaultChest(i))vault|=1u<<i;
        if(c->content==1 && fusesHeld<fusesNeeded){
            float d=Dist2(posX,posY,c->x,c->y);
            if(d<nearest){nearest=d;best=i;}
        }
    }
    if(best>=0)return best;
    unsigned seed=(unsigned)roomSeedUsed^g_c256.runUidLo^(unsigned)here;
    return WristSelectResponsive(candidates,containerCount,currentLevel,posX,posY,live,vault,
              roomTheme.spent,floorTime,seed,.6f/Sys256BoonScale(END_BOON_MECH_INSTINCT,.15f));
}
void WristTick257(float dt){
    if(dt<0 || !air.enabled || lastLevel!=currentLevel){
        fieldOrigin=goalDeck=line=chest=-1;walkSteps=0;
        lastLevel=currentLevel;manual=route=-1;refresh=held=lift=noise=tap=0;wasDown=0;
        stairHint=0;stairTip=NULL;
        if(dt<0 || !air.enabled)return;
    }
    noise=fmaxf(0,noise-dt*.85f);tap=fmaxf(0,tap-dt);
    if((isMapOpen && mapFullScreen) || lockActive || TacticalPanelOpen() || Tact256WheelOpen()){wasDown=0;held=tap=lift=0;return;}
    int down=PlatFocused() && (GamepadWristDown() || ActionIsDown(ACT_WRIST));
    if(VHSeries() && currentLevel==3 && !air.phase && hiddenIn<0 && !lockActive){
        if(!stairHint && !down && pickupMsgTimer<=0 &&
           (Dist2(posX,posY,21.5f,11.5f)<4.f || Dist2(posX,posY,11.5f,20.5f)<4.f)){
            static char hint[128];
            snprintf(hint,sizeof hint,Tr("WALK UP / HOLD %s FOR ROUTE","向前上楼 / 长按 %s 查看路线"),VkName(g_bindings[ACT_WRIST]));
            stairTip=hint;
            pickupMsg=stairTip;pickupMsgTimer=3.f;stairHint=1;
        }
        if(stairTip && pickupMsg==stairTip && (down || VerticalStair((int)posX,(int)posY))){
            pickupMsg=NULL;pickupMsgTimer=0;stairTip=NULL;
        }
    }
    if(down)held+=dt;
    else{
        if(wasDown && held<.35f && !air.phase && hiddenIn<0 && PlatFocused()){
            if(tap>0){manual=-1;tap=0;}
            else{manual=(modeNow()+1)%4;tap=.32f;}
        }
        held=0;
    }
    wasDown=down;
    lift=fminf(1,fmaxf(0,lift+(held>=.35f?6:-7)*dt));
    refresh-=dt;
    int m=modeNow();
    static int lastStep=-1,lastMode=-1,origin=-1;
    int here=(int)posY*MAP_WIDTH+(int)posX;
    if(m==CHEST && VerticalActive()){
        int id=detectedChest();
        if(refresh<=0 || id!=chest || lastMode!=m || origin!=here){
            chest=id;lastMode=m;origin=here;refresh=.18f;
            line=goalDeck=route=-1;walkSteps=0;
            if(id>=0)route=nextCell(containers[id].x,containers[id].y);
        }
        return;
    }
    chest=-1;
    if((m==ESCAPE && breakerOpen) || (m==SWITCH && (grid257.count || (VHOpen() && switchKnown())) && !breakerOpen)){
        if(refresh<=0 || lastStep!=grid257.done || lastMode!=m || origin!=here){
            fieldOrigin=-1;
            float x=exitX,y=exitY;
            goalDeck=-1;
            if(m==SWITCH && grid257.count && (VHTriple() || CircuitIsolated())){
                if(!VHTriple() || !CircuitPanelReady(line) || !CircuitDiscovered(line) || VHWalkDistance(grid257.panel[line].x,grid257.panel[line].y)<0)
                    line=CircuitNextPanel();
                if(line>=0){x=grid257.panel[line].x;y=grid257.panel[line].y;}
            }else{
                line=-1;
                if(m==SWITCH && !CircuitGuide(&x,&y)){x=breaker.x;y=breaker.y;}
            }
            route=m==SWITCH && ((grid257.count && (VHTriple() || CircuitIsolated()) && line<0) ||
                  (CircuitIsolated() && !switchKnown()))?-1:nextCell(x,y);
            refresh=.18f;
            lastStep=grid257.done;lastMode=m;origin=here;
        }
    }else{route=goalDeck=line=-1;refresh=0;walkSteps=0;}
}
float WristLift257(void){return lift*lift*(3-2*lift);}
const char *WristMode257(void){
    switch(modeNow()){
    case SWITCH:
        if(CircuitMasterReady())return Tr("MAIN","总闸");
        if(CircuitIsolated() && !switchKnown())return Tr("TRACE CABLE","寻找电缆");
        if(grid257.count)return Tr("GRID","回路");
        return Tr("BREAKER","电闸");
    case ESCAPE:return Tr("EXIT","出口");
    case NOISE:return Tr("SOUND","声音");
    case PRESSURE:return Tr("PRESSURE","气压");
    case PAY:return Tr("GOLD","金币");
    default:return Tr("CHEST","宝箱");
    }
}
int WristRead257(float *angle,unsigned *pilot,int *number){
    int m=modeNow();
    if(m==CHEST && VerticalActive()){
        *number=-1;*angle=0;*pilot=0x634c37;
        if(chest<0 || chest>=containerCount || route<0 || !containers[chest].active ||
           containers[chest].searched || containers[chest].mimicHost)return CHEST_ROUTE;
        int bend=route!=(int)posY*MAP_WIDTH+(int)posX;
        float dx=(bend?route%MAP_WIDTH+.5f:containers[chest].x)-posX;
        float dy=(bend?route/MAP_WIDTH+.5f:containers[chest].y)-posY;
        float front=dx*dirX+dy*dirY;
        *angle=.66f*fmaxf(-1,fminf(1,atan2f(dy*dirX-dx*dirY,front)/1.5707963f));
        *pilot=front<0?0xee7646:0x68dbbb;*number=walkSteps;
        return CHEST_ROUTE;
    }
    if(!m)return 0;
    float value=0;
    *pilot=0x61ece1;
    if(m==SWITCH || m==ESCAPE){
        if(((VHOpen() || CircuitIsolated()) && route<0) || (m==SWITCH && !switchKnown()) || (m==ESCAPE && route<0)){
            *pilot=0x634c37;*number=-1;return m;
        }
        float tx=m==SWITCH?breaker.x:exitX,ty=m==SWITCH?breaker.y:exitY;
        if(m==SWITCH && CircuitPanelReady(line)){tx=grid257.panel[line].x;ty=grid257.panel[line].y;}
        else if(m==SWITCH)CircuitGuide(&tx,&ty);
        int bend=route>=0 && route!=(int)posY*MAP_WIDTH+(int)posX;
        float dx=(bend?route%MAP_WIDTH+.5f:tx)-posX;
        float dy=(bend?route/MAP_WIDTH+.5f:ty)-posY;
        float front=dx*dirX+dy*dirY;
        *angle=.66f*fmaxf(-1,fminf(1,atan2f(dy*dirX-dx*dirY,front)/1.5707963f));
        *pilot=front<0?0xee7646:m==SWITCH?0xffcd4b:0x5eeeb5;
        *number=(VHOpen() || CircuitIsolated())?walkSteps:(int)ceilf(hypotf(tx-posX,ty-posY));
        return m;
    }
    if(m==NOISE){value=noise;if(value>.56f)*pilot=0xfd7e42;}
    if(m==PRESSURE){value=AirPressure();if(air.phase<AIR_READY)*pilot=0xff9731;}
    if(m==PAY){
        *number=WalletRun();*pilot=0xffc767;
        value=CounterRow()==4?battery/BatteryMax():fminf(1,WalletRun()/500.f);
    }else *number=(int)(value*100+.5f);
    *angle=1.32f*value-.66f;
    return m;
}
