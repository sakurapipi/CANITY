/* Production native render for P6 field upgrade readability and archive entry.
   Every selected node is navigated via public focus and validated via real hitbox. */
#include "rc4_room_walk_helpers.h"
#include "ui_text.h"
#include "ui_archive.h"
#include "ui_menu.h"
#include "bench.h"
#include "shop.h"
#include "world_api.h"
#include "run_rewards.h"
#include "airlock.h"
#include "difficulty.h"
#include "threat_tier.h"
static int width=1280,height=720,checks,failures;
#define C(c) do{checks++;if(!(c)){failures++;fprintf(stderr,"FAIL %d %s (%dx%d lang%d)\n",__LINE__,#c,winW,winH,g_lang);}}while(0)
void __wrap_PlatWindowSize(int *w,int *h){*w=width;*h=height;}
static void captureP6(const char *tag){
    char name[100];snprintf(name,sizeof name,"%s-%dx%d-%s.ppm",tag,winW,winH,g_lang==LANG_ZH?"zh":"en");
    FILE *f=fopen(name,"wb");if(!f)return;
    fprintf(f,"P6\n%d %d\n255\n",renderW,renderH);unsigned char *row=malloc((size_t)renderW*3u);
    if(!row){fclose(f);return;}
    for(int y=0;y<renderH;y++){
        for(int x=0;x<renderW;x++){unsigned c=pixels[y*renderW+x];row[x*3]=c>>16;row[x*3+1]=c>>8;row[x*3+2]=c;}
        fwrite(row,3,renderW,f);
    }
    free(row);fclose(f);
}
int main(int argc,char **argv){
    if(argc!=2 || !getenv("CANITY_DATA_DIR") || g_hwnd)return 2;
    (void)aim;(void)capture;int gpu=atoi(argv[1]);rng_world_seed(41);RunRngSeed(41);
    winW=width;winH=height;resIndex=RES_AUTO;renderScaleIndex=0;
    PlatPresentLoadPreference();InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
    LoopQueueStart(START_NORMAL,0);StartGame();C(currentState==STATE_PLAYING);
    for(int i=0;i<60;i++){Render3D();if(!gpu||UiFieldCombine())break;Sleep(8);}
    C(UiFieldCombine()==gpu);if(UiFieldCombine()!=gpu)return 9;
    const int sizes[][2]={{1280,720},{1920,1080},{2560,1440},{2560,1080}};
    for(int r=0;r<4;r++){
        width=sizes[r][0];height=sizes[r][1];winW=width;winH=height;resIndex=RES_AUTO;InitPixels();
        for(int l=0;l<2;l++){
            g_lang=l?LANG_ZH:LANG_EN;currentState=STATE_SAFEHOUSE;shopPage=SHP_TREE;
            BenchResetView();C(BenchGraphCount()==50);
            for(int i=0;i<BenchGraphCount();i++){
                shopNodeSel=i;BenchFocusNode(i);int w,h;BenchNodeBoxSize(&w,&h);
                int cx=(int)(BenchNodeWorldX(i)*treeVK+treeVX),cy=(int)(BenchNodeWorldY(i)*treeVK+treeVY);
                C(w>=UiRoleWidth(BenchShortName(i),UI_FONT_META)+2);
                C(h>=UiRoleHeight(UI_FONT_META)*2);
                C(BenchNodeAt(cx,cy)==i);
            }
            shopNodeSel=42;BenchFocusNode(shopNodeSel);RenderFrame();captureP6("field-upgrades");
            protocolProfile.briefSeen=1;currentState=STATE_MAIN_MENU;
            MainMenuRefocus(MENU_ROLES);MainMenuResolve();MainMenuRefocus(MENU_ROLE_1);
            RenderFrame();captureP6("role-mason");
            CanityKeyDown(VK_ESCAPE,0);CanityKeyUp(VK_ESCAPE);currentState=STATE_MAIN_MENU;
            MainMenuRefocus(MENU_MORE);MainMenuResolve();MainMenuRefocus(MENU_ACHIEVEMENTS);
            CanityKeyDown(VK_RETURN,0);CanityKeyUp(VK_RETURN);C(currentState==STATE_BESTIARY && UiArchiveTab()==ARCHIVE_ACHIEVEMENTS);
            UiArchiveSelect(0);RenderFrame();captureP6("achievements");
            CanityKeyDown(VK_ESCAPE,0);CanityKeyUp(VK_ESCAPE);C(currentState==STATE_MAIN_MENU);
        }
    }
    printf("P6 field surfaces: %d/%d, actual Combine=%d\n",checks-failures,checks,UiFieldCombine());
    ShutdownWorkers();return failures?1:0;
}
