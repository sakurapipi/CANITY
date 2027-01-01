#include "lang.h"
#include "shop.h"
#include "tactical_tools.h"
#include "hatch.h"
/* Native P6 atlas regression. Isolated profile; real menu start and input dispatch.
   Explicit deterministic corridor fixtures only for fog, path and saved wire boundaries. */
#include "game.h"
#include "world_api.h"
#include "present_api.h"
#include "loop_api.h"
#include "loop_private.h"
#include "vertical258.h"
#include "ui_text.h"
#include "ui_theme.h"
#include "visual_p6_wire.h"
#include "upgrade_run.h"
#include "player_api.h"
#include "room_theme.h"
#include "airlock.h"
#include "map_rooms.h"
#include "lockbox.h"
#include "state.h"
#include "../src/domain/render/map_markers.h"
#include <stdio.h>
static int physical[256],checks,failures;
int __wrap_PlatFocused(void){return 1;}
int __wrap_PlatMinimized(void){return 0;}
int __wrap_PlatKeyDown(int k){return k>0 && k<256?physical[k]:0;}
void __wrap_PlatShowCursor(int v){(void)v;}
#define C(x) do{checks++;if(!(x)){failures++;fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);}}while(0)
static void tap(int k){physical[k]=1;CanityKeyDown(k,0);physical[k]=0;CanityKeyUp(k);}
int main(void){
    LoopQueueStart(START_NORMAL,0);StartGame();
    C(currentState==STATE_PLAYING);C(!isMapOpen&&!mapFullScreen);
    flashlightOn=0;battery=0.f;
    tap(g_bindings[ACT_MINIMAP]);C(isMapOpen&&!mapFullScreen);
    for(int i=0;i<120;i++){PollInput();Update(.01f);}
    C(isMapOpen && !mapFullScreen && battery==0.f);
    tap(g_bindings[ACT_MAP]);C(isMapOpen && mapFullScreen);
    float x=posX,y=posY;
    tap(g_bindings[ACT_UPGRADE]);C(currentState==STATE_PLAYING && mapFullScreen);
    tap(VK_LEFT);PollInput();Update(.01f);C(posX==x && posY==y);
    tap(VK_ESCAPE);C(currentState==STATE_PLAYING && isMapOpen && !mapFullScreen);
    tap(g_bindings[ACT_MINIMAP]);C(!isMapOpen&&!mapFullScreen);
    tap(g_bindings[ACT_MAP]);tap(g_bindings[ACT_MAP]);C(!isMapOpen&&!mapFullScreen);
    MapFootprint f;MapActiveBounds(0,&f);C(f.right-f.left==AirSpan() && f.bottom-f.top==AirSpan());
    C(MapGridPitch(1,1000,1000)==21);C(MapGridPitch(1,480,1000)==13);
    C(MapGlyphEdge(3)==7 && MapGlyphEdge(27)==18 && MapGlyphEdge(90)==22);
    C(UiFontTargetPx(UI_FONT_DISPLAY,720)==26 && UiFontTargetPx(UI_FONT_HEADING,1080)==24);
    C(UiFontTargetPx(UI_FONT_BODY,1440)==24 && UiFontTargetPx(UI_FONT_META,2160)==30);
    for(int kind=0;kind<MAP_ICON_COUNT;kind++){int on=0;for(int r=0;r<9;r++)for(int c=0;c<9;c++)on+=MapIconPixel9(kind,c,r);C(on>=6 && on<81);}
    /* Scan and walk a compact synthetic passage without exposing any fog. */
    VerticalNewRun(0);air.phase=AIR_OUT;currentLevel=3;
    memset(worldMap,1,sizeof worldMap);memset(explored,0,sizeof explored);
    for(int i=1;i<24;i++){worldMap[2][i]=0;explored[2][i]=1;}
    VisualP6Restore(NULL);
    for(int rank=0;rank<=3;rank++){
        RunUpgSetLevel(RUN_UPG_MINIMAP,rank);VisualP6Restore(NULL);
        for(int i=1;i<24;i++){posX=i+.5f;posY=2.5f;VisualP6TrackPosition();}
        VisualP6Wire wire;VisualP6Capture(&wire);C(VisualP6Validate(&wire));C(wire.count[0]==rank*6);
        for(int i=0;i<30;i++)VisualP6TrackPosition();
        VisualP6Wire after;VisualP6Capture(&after);C(!memcmp(&wire,&after,sizeof wire));
        if(rank){
            C(VisualP6TrailCell(0,23,2)==1);C(!VisualP6TrailCell(1,23,2));
            C(!VisualP6TrailCell(0,23-rank*6,2));
            VisualP6Restore(NULL);C(!VisualP6TrailCell(0,23,2));
            VisualP6Restore(&wire);C(VisualP6TrailCell(0,23,2)==1);
            worldMap[2][23]=1;VisualP6Capture(&after);C(!VisualP6TrailCell(0,23,2)&&after.count[0]==rank*6-1);worldMap[2][23]=0;
        }
    }
    /* Reveal should illuminate a reachable path only while its 15s window
       remains. No fog byte is written by the route builder. */
    currentLevel=1;posX=1.5f;posY=2.5f;breakerOpen=0;fusesHeld=0;fusesNeeded=1;
    roomPropCount=hideSpotCount=hatchCount=0;
    memset(containers,0,sizeof containers);containerCount=1;
    containers[0].active=1;containers[0].content=1;containers[0].x=10.5f;containers[0].y=2.5f;
    unsigned char fog[sizeof explored];memcpy(fog,explored,sizeof explored);
    unsigned char route[MAP_HEIGHT][MAP_WIDTH];
    RoomThemeLoadEvent(HATCH_POWER,40.f);
    int result=MapBeaconRoute(route);C(result==1);C(route[2][1]&&route[2][9]);
    C(!memcmp(fog,explored,sizeof explored));
    worldMap[2][5]=1;C(MapBeaconRoute(route)==-1);
    worldMap[2][5]=0;RoomThemeLoadEvent(HATCH_POWER,25.f);
    C(MapBeaconRoute(route)==0 && RoomThemeMapRevealed());
    static const int kinds[]={0,1,2,3,4,5,8};
    static const int items[]={1,0,2,3,4,5,6};
    int old=shopOffer[0];
    for(int lang=LANG_EN;lang<LANG_COUNT;lang++){
        g_lang=lang;
        for(int i=0;i<7;i++){
            shopOffer[0]=kinds[i];
            C(!strcmp(ShopProductName(0),InventoryName(items[i])));
            C(!strcmp(InventoryGainName(items[i])+3,InventoryName(items[i])));
        }
        C(!strcmp(InventoryName(3),lang==LANG_ZH?"黏胶罐":"Glue Pot"));
        C(!strcmp(InventoryName(4),lang==LANG_ZH?"回声叉":"Echo Fork"));
        C(!strcmp(InventoryName(TOOL_FIRST_ITEM+TOOL_ACOUSTIC),lang==LANG_ZH?"吸声胶囊":"Dampener"));
    }
    shopOffer[0]=old;
    printf("P6 native atlas %d/%d\n",checks-failures,checks);
    return failures?1:0;
}
