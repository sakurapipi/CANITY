/* Isolated multiplayer menu traversal: actual rendered hitboxes + input handlers.
 * Local state adapters supply directory replies; no external service or real saves. */
#include "../src/domain/ui/ui_multiplayer.c"
#include "render.h"
#include "coop/coop_session.h"
#include <stdint.h>
#include <time.h>
static uint32_t demo_ms;
uint32_t __wrap_NetNowMs(void){return demo_ms;}
static NetOnlineState online_state;
static NetOnlineRoster snapshot;
static int manager=1, filters, committed=-1, confirmed=-1, failures, checks;
NetOnlineState __wrap_NetOnlineGetState(void){return online_state;}
int __wrap_NetOnlineIsManager(void){return manager;}
int __wrap_NetOnlineIsAuthenticated(void){return online_state!=ONLINE_STATE_OFFLINE;}
int __wrap_NetOnlineInRoom(void){return online_state>=ONLINE_STATE_LOBBY;}
const NetOnlineRoster *__wrap_NetOnlineGetRoster(void){return &snapshot;}
int __wrap_NetOnlineGetLocalPid(void){return 0;}
int __wrap_NetOnlineRefreshPublicList(NetOnlineRegion r,int m,int t,int p,int s){
    (void)r;(void)m;(void)t;(void)p;(void)s;filters++;return 1;
}
int __wrap_NetOnlineCreateRoom(const char *n,const char *pw,NetOnlineRegion r,CoopMode m,CoopTier t,int max,int pub){
    (void)n;(void)pw;
    memset(&snapshot,0,sizeof(snapshot));snapshot.base.mode=m;snapshot.base.tier=t;
    snapshot.base.maxPlayers=max;snapshot.region=r;snapshot.isPublic=pub;
    snapshot.base.seats[0].seat=COOP_SEAT_CONNECTED;snapshot.base.seats[0].active=1;
    snapshot.base.seats[3].active=1;snapshot.base.seats[3].seat=COOP_SEAT_DISCONNECTED;
    online_state=ONLINE_STATE_LOBBY;return 1;
}
int __wrap_NetOnlineUpdateRules(CoopMode m,CoopTier t,int max,const char*n,const char*pw){
    (void)m;(void)max;(void)n;(void)pw;committed=t;return 1;
}
int __wrap_NetOnlineSetLocalRole(int r){confirmed=r;return 1;}
void __wrap_ForceCursor(int show){(void)show;}
void __wrap_NetLanDiscoverStart(void){}
static void check(const char*s,int ok){checks++;printf("%s %s\n",ok?"PASS":"FAIL",s);failures+=!ok;}
static int hit(MpActionId a,int p){
    for(int i=0;i<g_mp.hitCount;i++)if(g_mp.hits[i].act==a && g_mp.hits[i].param==p)return i;
    return -1;
}
static int click(MpActionId a,int v){
    int i=hit(a,v); if(i<0||g_mp.hits[i].disabled)return 0;
    RECT r=g_mp.hits[i].r;UiMultiplayerMouseClick((r.left+r.right)/2,(r.top+r.bottom)/2);
    UiMultiplayerDraw();return 1;
}
static uint32_t image(void){
    uint32_t sig=2166136261u;
    for(int y=0;y<renderH;y+=2)for(int x=0;x<renderW;x+=2)sig=(sig^pixels[y*renderW+x])*16777619u;
    return sig;
}
static uint32_t seatColumnSignature(int slot){
    /* Physical role stands only; header, manager controls and clock are excluded. */
    int m=UIS(20),gap=UIS(12),col=(winW-2*m-3*gap)/4;
    int x0=(m+slot*(col+gap))*renderW/winW,x1=x0+col*renderW/winW;
    int y0=(UIS(66)+UIS(36)+UIS(12))*renderH/winH,y1=y0+(winH*41/100)*renderH/winH;
    uint32_t h=2166136261u;for(int y=y0;y<y1;y+=2)for(int x=x0;x<x1;x+=2)h=(h^pixels[y*renderW+x])*16777619u;
    return h;
}
static int fourSeatsVisible(void){
    NetOnlineRoster saved=snapshot;snapshot.base.maxPlayers=4;demo_ms=500;
    for(int i=0;i<4;i++){NetRosterSeat*s=&snapshot.base.seats[i];s->active=1;s->seat=COOP_SEAT_CONNECTED;s->role=(uint8_t)i;
        snprintf(s->name,sizeof s->name,"Seat-%d",i+1);}
    UiMultiplayerDraw();uint32_t before[4];for(int i=0;i<4;i++)before[i]=seatColumnSignature(i);
    int ok=1;for(int i=0;i<4;i++){
        snapshot.base.seats[i].active=0;UiMultiplayerDraw();
        for(int j=0;j<4;j++)if((seatColumnSignature(j)!=before[j])!=(i==j))ok=0;
        snapshot.base.seats[i].active=1;
    }
    snapshot=saved;UiMultiplayerDraw();return ok;
}
int main(void){
    if(!getenv("CANITY_DATA_DIR"))return 2;
    winW=1280;winH=720;resIndex=RES_AUTO;InitPixels();BuildShadeTables();
    for(int lang=0;lang<2;lang++){
        g_lang=lang?LANG_ZH:LANG_EN; online_state=ONLINE_STATE_READY; manager=1;confirmed=committed=-1;
        currentState=STATE_MAIN_MENU;MainMenuRefocus(MENU_MULTIPLAYER);ActivateMenuItem();UiMultiplayerDraw();
        check("native main menu -> multiplayer hub",currentState==STATE_MULTIPLAYER&&g_mp.page==MP_PAGE_HUB);
        check("LAN browser discovery and direct-IP action",click(MP_ACT_OPEN_LAN,0)&&g_mp.page==MP_PAGE_LAN&&hit(MP_ACT_DIRECT_JOIN,0)>=0&&hit(MP_ACT_REFRESH_LAN,0)>=0);
        UiMultiplayerKeyDown(VK_ESCAPE,0);UiMultiplayerDraw();
        check("online browser from hub",click(MP_ACT_OPEN_ONLINE,0)&&g_mp.page==MP_PAGE_ONLINE);
        int before=filters;
        check("five public list filters route to refresh",click(MP_ACT_FILTER_REGION,0)&&click(MP_ACT_FILTER_MODE,0)&&click(MP_ACT_FILTER_TIER,0)&&click(MP_ACT_FILTER_PING,0)&&click(MP_ACT_FILTER_SLOT,0)&&filters==before+5);
        check("private code and password entry visible",hit(MP_ACT_EDIT_ROOM_CODE,0)>=0&&hit(MP_ACT_EDIT_ONLINE_PW,0)>=0);
        check("default Normal / II / four / private",click(MP_ACT_ONLINE_CREATE,0)&&g_mp.page==MP_PAGE_CREATE&&g_mp.draftMode==COOP_MODE_NORMAL&&g_mp.draftTier==COOP_TIER_2&&g_mp.draftMaxPlayers==4&&!g_mp.draftPublic);
        NetLanGetProfileMut()->endlessWarned=0;
        check("first Endless opens warning",click(MP_ACT_MODE_ENDLESS,0)&&g_mp.endlessBannerOpen);
        check("later Endless does not repeat warning",click(MP_ACT_MODE_NORMAL,0)&&click(MP_ACT_MODE_ENDLESS,0)&&!g_mp.endlessBannerOpen);
        check("create navigates to lobby",click(MP_ACT_CONFIRM_CREATE,0)&&g_mp.page==MP_PAGE_LOBBY);
        check("all four role stands independently visible in bounded columns",fourSeatsVisible());
        check("manager edit survives redraw",click(MP_ACT_LOBBY_RULES,0)&&g_mp.page==MP_PAGE_CREATE);
        if(g_mp.page==MP_PAGE_CREATE){
            int cap=hit(MP_ACT_SET_MAXP,2);
            check("reserved seat cannot be hidden by shrink",cap>=0&&g_mp.hits[cap].disabled);
            check("change tier and save from UI",click(MP_ACT_SET_TIER,COOP_TIER_3)&&click(MP_ACT_CONFIRM_CREATE,0)&&committed==COOP_TIER_3&&g_mp.page==MP_PAGE_LOBBY);
        }
        check("edit closes on manager migration",click(MP_ACT_LOBBY_RULES,0)&&(manager=0,UiMultiplayerDraw(),g_mp.page==MP_PAGE_LOBBY));
        manager=1;UiMultiplayerDraw();
        check("independent role picker",click(MP_ACT_LOBBY_ROLE,0)&&g_mp.page==MP_PAGE_ROLE);
        int effects=1;
        for(int r=0;r<4;r++){
            if(!click(MP_ACT_PICK_ROLE,r)||g_mp.roleDraft!=r)effects=0;
            demo_ms=200u;memset(pixels,0,(size_t)renderW*renderH*sizeof(*pixels));UiMultiplayerDraw();uint32_t f1=image();
            demo_ms=1400u;memset(pixels,0,(size_t)renderW*renderH*sizeof(*pixels));UiMultiplayerDraw();if(f1==image())effects=0;
        }
        check("four distinct-role animated demos change pixels",effects);
        UiMultiplayerKeyDown(VK_ESCAPE,0);UiMultiplayerDraw();
        check("cancel role left choice uncommitted",g_mp.page==MP_PAGE_LOBBY&&confirmed==-1);
        check("confirm free role returns to lobby",click(MP_ACT_LOBBY_ROLE,0)&&click(MP_ACT_PICK_ROLE,2)&&click(MP_ACT_ROLE_CONFIRM,0)&&confirmed==2&&g_mp.page==MP_PAGE_LOBBY);
        confirmed=-1;click(MP_ACT_LOBBY_ROLE,0);int nav=0;
        for(int step=0;step<g_mp.hitCount*2 && !nav;step++){
            UiMultiplayerKeyDown(VK_DOWN,0);UiMultiplayerDraw();
            int k=g_mp.focusIndex;nav=(k>=0&&k<g_mp.hitCount&&g_mp.hits[k].act==MP_ACT_PICK_ROLE&&g_mp.hits[k].param==3);
        }
        UiMultiplayerKeyDown(VK_RETURN,0);UiMultiplayerDraw();
        check("arrows preview role then Enter commits",nav&&confirmed==3&&g_mp.page==MP_PAGE_LOBBY);
        if(g_mp.page==MP_PAGE_ROLE){UiMultiplayerKeyDown(VK_ESCAPE,0);UiMultiplayerDraw();}
        check("verifying cannot stay in rule editor",click(MP_ACT_LOBBY_RULES,0)&&(online_state=ONLINE_STATE_VERIFYING,UiMultiplayerDraw(),g_mp.page==MP_PAGE_LOBBY));
        online_state=ONLINE_STATE_LOBBY;UiMultiplayerDraw();click(MP_ACT_LOBBY_RULES,0);
        online_state=ONLINE_STATE_READY;UiMultiplayerDraw();check("room closed while editing -> online browser",g_mp.page==MP_PAGE_ONLINE);
    }
    CoopSessionCreate(COOP_MODE_NORMAL,COOP_TIER_2,4,42);
    CoopSessionJoinSeat(0,"Manager",0,0);CoopSessionJoinSeat(3,"Partner",0,0);
    CoopWorld()->roster.hostPlayerId=0;
    unsigned ver=CoopWorld()->roster.configVersion;
    CoopSessionSetReady(0,1,ver);CoopSessionSetReady(3,1,ver);
    check("authoritative reject shrink before any mutation",!CoopSessionSetPublicRules(0,COOP_MODE_ENDLESS,COOP_TIER_4,2)&&CoopWorld()->roster.maxPlayers==4&&CoopWorld()->roster.tier==COOP_TIER_2&&CoopWorld()->players[3].ready&&CoopWorld()->roster.configVersion==ver);
    check("role change invalidates only own ready flag",CoopSessionSetPlayerConfig(3,2,0)&&CoopWorld()->players[0].ready&&!CoopWorld()->players[3].ready);
    CoopSessionSetReady(3,1,ver);
    check("public rules invalidate all ready flags",CoopSessionSetPublicRules(0,COOP_MODE_NORMAL,COOP_TIER_3,4)&&!CoopWorld()->players[0].ready&&!CoopWorld()->players[3].ready);
    CoopLanProfile *lp=NetLanGetProfileMut();lp->resume.hasResume=1;lp->resume.savedUnixSec=(uint32_t)time(NULL)-1800u;strcpy(lp->resume.hostAddr,"127.0.0.1");
    OnlineClientIdentity *op=NetOnlineGetIdentityMut();op->resume.hasResume=1;op->resume.savedUnixSec=(uint32_t)time(NULL)-1800u;op->accountId=77;strcpy(op->resume.gameAddr,"127.0.0.1");
    check("expired LAN ticket hidden",!NetLanCanReconnect());
    lp->resume.savedUnixSec=(uint32_t)time(NULL)-90u;check("recent LAN disconnect can ask authority",NetLanCanReconnect());
    check("expired Online ticket hidden",!NetOnlineCanReconnect());
    op->resume.savedUnixSec=(uint32_t)time(NULL)-90u;check("recent Online disconnect can ask authority",NetOnlineCanReconnect());
    printf("RESULT %d/%d\n",checks-failures,checks); return failures?1:0;
}
