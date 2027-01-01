/* Directed native user flow. World targets are read for guidance; movement, aim,
   interact, timing, collisions, monsters, damages and scores run via the input loop.
   Floors 5 and 8 are staged at a real generated spawn, not counted as natural climbs. */
#include "game.h"
#include "state.h"
#include "world_api.h"
#include "map_rooms.h"
#include "entity.h"
#include "airlock.h"
#include "room_theme.h"
#include "room_archetype.h"
#include "hatch.h"
#include "field_p4.h"
#include "config_256.h"
#include "environment_facility_p1.h"
#include "vertical258.h"
#include "present_api.h"
#include "loop_api.h"
#include "loop_private.h"
#include "system_256.h"
#include "tactical_256.h"
#include "sound_event.h"
#include <stdio.h>
static int held[256],frames,fail;
static float travel;
int __wrap_PlatFocused(void){return 1;}
int __wrap_PlatMinimized(void){return 0;}
int __wrap_PlatKeyDown(int k){return k>0&&k<256?held[k]:0;}
void __wrap_PlatShowCursor(int v){(void)v;}
static void button(int act,int down){int k=g_bindings[act];if(down!=held[k]){held[k]=down;if(down)CanityKeyDown(k,0);else CanityKeyUp(k);}}
static void frame(void){float x=posX,y=posY;PollInput();Update(1.f/60.f);float d=hypotf(posX-x,posY-y);if(d<1.f)travel+=d;frames++;}
static void waitn(int frames_){for(int i=0;i<frames_;i++)frame();}
static void look(float x,float y){float dx=x-posX,dy=y-posY;float a=atan2f(dirX*dy-dirY*dx,dirX*dx+dirY*dy);CanityMouseLook((int)lroundf(a/(MOUSE_BASE_SENS*mouseSens)),0);}
#define CELLS (MAP_HEIGHT*MAP_WIDTH)
static int prev[CELLS];
static int span(void){
    const int delta[]={1,-1,MAP_WIDTH,-MAP_WIDTH};
    int q[CELLS],n=0,h=0,start=(int)posY*MAP_WIDTH+(int)posX;
    memset(prev,-1,sizeof prev);q[n++]=start;prev[start]=start;
    while(h<n){int v=q[h++];float x=v%MAP_WIDTH+.5f,y=v/MAP_WIDTH+.5f;
        for(int d=0;d<4;d++){int w=v+delta[d];if(w<0||w>=CELLS||prev[w]>=0)continue;
            float nx=w%MAP_WIDTH+.5f,ny=w/MAP_WIDTH+.5f;
            if(Blocked(nx,ny)||Env256MovementSegmentBlocked(x,y,nx,ny))continue;
            prev[w]=v;q[n++]=w;
        }
    }return start;
}
static int approachMove(float x,float y){
    int start=span(),end=(int)y*MAP_WIDTH+(int)x,stack[CELLS],n=0;
    if(end<0||end>=CELLS||prev[end]<0||Blocked(x,y))return 0;
    for(int u=end;u!=start;u=prev[u])stack[n++]=u;
    button(ACT_MOVE_FWD,1);
    for(int j=n-1;j>=-1;j--){
        float tx=j<0?x:stack[j]%MAP_WIDTH+.5f,ty=j<0?y:stack[j]/MAP_WIDTH+.5f;int i;
        for(i=0;i<130&&hypotf(posX-tx,posY-ty)>.095f;i++){
            if(currentState!=STATE_PLAYING)break;
            look(tx,ty);frame();
        }
        if(i==130||currentState!=STATE_PLAYING){button(ACT_MOVE_FWD,0);frame();return 0;}
    }button(ACT_MOVE_FWD,0);frame();return 1;
}
enum {FIX,CONTROL,SWITCH,ENDCONTROL};
static int align(float x,float y,int type,int id){
    const float rr[]={1.05f,.8f,1.38f,.52f,1.65f};float best=1e10f,ax=0,ay=0;
    int s=span();
    for(int q=0;q<5;q++)for(int j=0;j<32;j++){float ang=j*.19634954f,dx=cosf(ang),dy=sinf(ang),px=x-dx*rr[q],py=y-dy*rr[q];
        if(px<1||py<1||px>MAP_WIDTH-1||py>MAP_HEIGHT-1)continue;
        int b=(int)py*MAP_WIDTH+(int)px;if(prev[b]<0||Blocked(px,py)||VHDeck((int)px,(int)py)!=VHDeck((int)x,(int)y)||!HasLOS(px,py,x,y))continue;
        if(type!=FIX && rr[q]>INTERACT_RANGE-.1f)continue;
        int cost=0;for(int u=b;u!=s;u=prev[u])cost++;
        float score=cost+fabsf(rr[q]-1.f)*.6f+.15f*hypotf(px-posX,py-posY);
        if(type==ENDCONTROL){const float cx=hatches[0].x,cy=hatches[0].y;
            if(hypotf(px-cx,py-cy)>1.5f||!HasLOS(px,py,cx,cy))continue;}
        if(score>=best)continue;
        best=score;ax=px;ay=py;
    }if(best>=1e9f||!approachMove(ax,ay))return 0;
    look(x,y);frame();look(x,y);frame();
    if(type==FIX)return Env256FindNearestObject(posX,posY,1.8f)==id;
    if(type==ENDCONTROL)return EnvP5F8Focused()==id;
    return 1;
}
static int usekey(int ticks){button(ACT_INTERACT,1);waitn(ticks);button(ACT_INTERACT,0);waitn(6);return currentState==STATE_PLAYING;}
static int fixture(EnvObjectKind kind){
    int id=-1;for(int i=0;i<Env256WorldObjectCount();i++)if(Env256WorldObjectAt(i)->kind==kind){id=i;break;}
    if(id<0)return 0;
    const EnvWorldObject *o=Env256WorldObjectAt(id);float ox=o->x,oy=o->y;
    if(!align(ox,oy,FIX,id))return 0;
    int before=SoundEventTotalEmitted(),target=0,changed=0;
    if(kind==ENV_OBJ_IRON_CHAIN){usekey(1);int armed=o->state==1;
        /* Current P6 starts all fresh P5-epoch chain schedules at 3.5s,
           including a retained marker-3 map. Already running saved timers
           are separate compatibility witnesses; P5 release remains 2s. */
        if(armed&&fabsf(o->timer-3.5f)>.12f){printf("wrong chain countdown %.3f\n",o->timer);return 0;}
        float startX=posX,startY=posY;button(ACT_MOVE_BACK,1);waitn(24);button(ACT_MOVE_BACK,0);
        for(int i=0;i<218;i++){frame();for(int m=0;m<MON_HUNTER_MAX;m++){
            Monster *h=monHunters+m;if(h->active&&hypotf(h->tx-ox,h->ty-oy)<1.5f)target=1;}}
        changed=armed&&!o->state&&o->cooldown>0;
        printf("chain armed=%d fired=%d source_events_delta=%d player_retreat=%.2f natural_hunter_target_near_chain=%d\n",armed,changed,SoundEventTotalEmitted()-before,hypotf(posX-startX,posY-startY),target);
    }else if(kind==ENV_OBJ_MOVABLE_SHELF){usekey(160);changed=o->state&&hypotf(o->x-ox,o->y-oy)>.6f;
        printf("shelf shift=%d delta=%.2f old_mouth_walkable=%d state=%d\n",changed,hypotf(o->x-ox,o->y-oy),!Blocked(ox,oy),o->state);}
    if(!changed)printf("action rejected: hover=%d/%d hide=%d prompt=%s\n",hoverKind,hoverIndex,hideSpotNear,pickupMsg?pickupMsg:"");
    return changed;
}
static int gate(void){
    const EnvSpatialGate*g=Env256SpatialGateState();if(!g->active)return 0;
    for(int side=0;side<2;side++){int i=0;for(;i<roomPropCount;i++)if(roomProps[i].active&&roomProps[i].kind==ROOMPROP_CONTROL_FIRST+HATCH_BRICK*2+side)break;
        if(i>=roomPropCount||!align(roomProps[i].x,roomProps[i].y,CONTROL,i))return 0;
        printf("relay before E: distance=%.2f hover=%d/%d expected=%d\\n",hypotf(posX-roomProps[i].x,posY-roomProps[i].y),hoverKind,hoverIndex,i);
        usekey(140);printf("F5 side%d prepared=%u hover=%d/%d reason=%s\n",side,roomTheme.prepared,hoverKind,hoverIndex,EnvP5GateStatus());if(!(roomTheme.prepared&(1u<<side)))return 0;
    }
    if(!align(hatches[0].x,hatches[0].y,SWITCH,0))return 0;
    usekey(155);waitn(110);
    printf("gate at %.2f/%.2f, uses=%d state=%d cooldown=%.2f\n",posX,posY,g->usesLeft,g->unlocked,g->cooldown);return g->unlocked&&g->usesLeft<2;
}
static int endctl(int which){
    float x,y;if(!EnvP5F8ControlPoint(which,&x,&y)||!align(x,y,ENDCONTROL,which))return 0;
    usekey(150);waitn(60);printf("F8 pointed=%d fired=%d remaining=%.2f hover=%d/%d\n",which,Env256F8UsedController(),Env256F8Remaining(),hoverKind,hoverIndex);
    return (int)Env256F8UsedController()==which;
}
int main(int argc,char **argv){
    (void)argc;(void)argv;const char *base=getenv("CANITY_DATA_DIR");if(!base||!strstr(base,"isolated-"))return 2;
    setvbuf(stdout,NULL,_IONBF,0);ResetRunModeFlags();currentState=STATE_MAIN_MENU;
    const int layers[]={1,5,8},fixed[]={6000,6010,6036};
    const int modern=getenv("CANITY_P6_RECHECK")!=NULL;
    for(int j=0;j<3;j++){
        LoopQueueStart(START_NORMAL,0);StartGame();if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
        currentLevel=layers[j];if(!modern)VerticalRestoreOnFloor((StorySave258){3,1,0,0},currentLevel);Config256SetSeedOverride(1,fixed[j]);GenerateLevel();
        if(!runInProgress||(modern?!AirP6External():!AirNative())||!EnvP5Generation()||currentState!=STATE_PLAYING){fprintf(stderr,"invalid entry floor=%d playing=%d native=%d\n",layers[j],currentState,AirNative());return 2;}
        travel=0;frames=0;waitn(12);float from=stamina;int ok=0;
        if(layers[j]==1){int a=fixture(ENV_OBJ_IRON_CHAIN),b=fixture(ENV_OBJ_MOVABLE_SHELF);ok=a&&b;}
        else if(layers[j]==5)ok=gate();
        else ok=endctl(F8_CTRL_POWER);
        printf("WALK floor=%d seed=%d success=%d state=%d walked=%.2f physical_frames=%d stamina=%.1f->%.1f sanity=%.1f gold=%d\n",layers[j],roomSeedUsed,ok,currentState,travel,frames,from,stamina,sanity,carryGold);
        fail+=!ok;
    }
    return fail!=0;
}
