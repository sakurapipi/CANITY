/* Production Win32 dispatch on a hidden real HWND. Never moves the system
 * cursor, takes focus, reads or writes a save, or drives a real run. */
#include "common.h"
#include "bestiary.h"
#include "bench.h"
#include "evolution_art.h"
#include "game.h"
#include "help_book.h"
#include "lang.h"
#include "lockbox.h"
#include "render.h"
#include "sprites.h"
#include "state.h"
#include "ui.h"
#include "ui_archive.h"
#include "ui_theme.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int tests,fails,plateCount,portraits,spoiler,identified,unknownLabel,knownLabel;
#define CHECK(x) do{tests++;if(!(x)){fails++;fprintf(stderr,"line %d: %s\n",__LINE__,#x);}}while(0)
typedef struct {RECT bounds;int style;} Row;
static Row rows[120];static size_t nrows;
static char ink[28000];static size_t nink;
static int record;
void __real_UiDrawLiteralAtScale(int,int,const char*,unsigned,int);
void __wrap_UiDrawLiteralAtScale(int x,int y,const char *t,unsigned c,int scale){
    if(record && nink+strlen(t)+2<sizeof ink)nink+=(size_t)snprintf(ink+nink,sizeof ink-nink,"%s\n",t);
    __real_UiDrawLiteralAtScale(x,y,t,c,scale);
}
void __real_UiRow(int,int,int,int,int,float);
void __wrap_UiRow(int x0,int y0,int x1,int y1,int state,float alpha){
    if(record && nrows<sizeof rows/sizeof rows[0])rows[nrows++]=(Row){{x0,y0,x1,y1},state};
    __real_UiRow(x0,y0,x1,y1,state,alpha);
}
void __real_UiDossierPortrait(int,RECT,int);
void __wrap_UiDossierPortrait(int id,RECT box,int isIdentified){
    if(currentState==STATE_HELP){
        plateCount++;
        for(int i=0;i<BESTIARY_COUNT;i++)if(id==bestiary[i].spriteId)spoiler++;
    }
    __real_UiDossierPortrait(id,box,isIdentified);
}
void __real_DrawEvolutionPortrait(int,int,int,RECT,int);
void __wrap_DrawEvolutionPortrait(int id,int v,int t,RECT box,int isIdentified){
    if(currentState==STATE_HELP)spoiler++;
    portraits++;identified+=isIdentified;
    __real_DrawEvolutionPortrait(id,v,t,box,isIdentified);
}
void __real_DrawTextWin(int,int,const char *,unsigned);
void __wrap_DrawTextWin(int x,int y,const char *t,unsigned c){
    if(currentState==STATE_BESTIARY){
        if(strstr(t,"???"))unknownLabel++;
        if(strstr(t,bestiary[0].nameEn))knownLabel++;
    }
    __real_DrawTextWin(x,y,t,c);
}
void __wrap_PlatShowCursor(int visible){(void)visible;}
static void draw(void){record=1;nrows=nink=0;ink[0]=0;UiLayoutBegin();HelpBookDraw();record=0;}
static int has(const char *s){return strstr(ink,s)!=NULL;}
static int contains_fold(const char *hay,const char *needle){
    for(;*hay;hay++){
        const unsigned char *a=(const unsigned char*)hay,*b=(const unsigned char*)needle;
        while(*a && *b && tolower(*a)==tolower(*b)){a++;b++;}
        if(!*b)return 1;
    }
    return 0;
}
static void assert_no_spoiler(void){
    for(int i=0;i<BESTIARY_COUNT;i++){
        /* Ignore line breaks when wrapping names between words. */
        CHECK(!contains_fold(ink,bestiary[i].nameEn));CHECK(!has(bestiary[i].nameZh));
        CHECK(!has(bestiary[i].behaviorEn));CHECK(!has(bestiary[i].behaviorZh));
    }
}
static HWND window;
static int clientWidth,clientHeight,offsetX,offsetY,fitW,fitH;
static void publish_fit(void){
    RECT c;CHECK(GetClientRect(window,&c));clientWidth=c.right;clientHeight=c.bottom;
    fitW=clientWidth;fitH=clientHeight;
    /* Compute expected coordinates independently of MouseToLogical. */
    if(clientWidth*renderH>clientHeight*renderW)fitW=(clientHeight*renderW+renderH/2)/renderH;
    else fitH=(clientWidth*renderH+renderW/2)/renderW;
    offsetX=(clientWidth-fitW)/2;offsetY=(clientHeight-fitH)/2;
}
static void post_at_pixel(UINT msg,int x,int y){
    POINT p={x,y};WPARAM keys=msg==WM_LBUTTONDOWN?MK_LBUTTON:0;
    if(msg==WM_MOUSEWHEEL){CHECK(ClientToScreen(window,&p));keys=MAKEWPARAM(0,-WHEEL_DELTA);}
    SendMessageW(window,msg,keys,MAKELPARAM((short)p.x,(short)p.y));
}
static void pointer(UINT msg,int x,int y){
    post_at_pixel(msg,offsetX+(x*fitW+winW/2)/winW,offsetY+(y*fitH+winH/2)/winH);
}
static void hit(UINT msg,RECT r){pointer(msg,(r.left+r.right)/2,(r.top+r.bottom)/2);}
static void post_chars(const char *s){
    for(;*s;s++)SendMessageW(window,WM_CHAR,(unsigned char)*s,0);
}
static void key(int vk){SendMessageW(window,WM_KEYDOWN,(WPARAM)vk,0);SendMessageW(window,WM_KEYUP,(WPARAM)vk,0);}
static void menus(int mode,int lng){
    static const int size[][4]={{640,360,640,360},{2560,1440,1280,960},{800,600,1600,900}};
    static const int resized[][2]={{715,431},{1152,834},{1440,900}};
    g_lang=lng;renderW=size[mode][0];renderH=size[mode][1];resIndex=0;
    CHECK(SetWindowPos(window,NULL,117,73,size[mode][2],size[mode][3],SWP_NOZORDER|SWP_NOACTIVATE));
    isFullscreen=(mode==2);SyncWindowSize();publish_fit();
    pixels=calloc((size_t)renderW*renderH,sizeof *pixels);CHECK(pixels!=NULL);if(!pixels)return;
    currentState=STATE_PAUSED;HelpBookOpen();draw();
    CHECK(currentState==STATE_HELP && prevState==STATE_PAUSED && rows[2].style==UI_ROW_SEL);
    CHECK(nrows>=8 && (mode==0 || offsetX>0 || offsetY>0));
    const RECT controls=rows[1].bounds,search=rows[3].bounds,back=rows[0].bounds;
    RECT across=rows[2].bounds;
    /* A stale in-game modal must not own unconfined Guide motion or click. */
    lockActive=1;calibActive=1;
    hit(WM_MOUSEMOVE,controls);draw();CHECK(rows[1].style==UI_ROW_HOVER && rows[2].style==UI_ROW_SEL);
    pointer(WM_MOUSEMOVE,controls.right+1,(controls.top+controls.bottom)/2);
    pointer(WM_LBUTTONDOWN,controls.right+1,(controls.top+controls.bottom)/2);draw();
    CHECK(rows[1].style==UI_ROW_NORMAL && rows[2].style==UI_ROW_SEL);
    hit(WM_LBUTTONDOWN,controls);draw();CHECK(rows[1].style==UI_ROW_SEL);
    hit(WM_MOUSEMOVE,search);draw();CHECK(rows[3].style==UI_ROW_HOVER);
    CHECK(SetWindowPos(window,NULL,191,93,resized[mode][0],resized[mode][1],SWP_NOZORDER|SWP_NOACTIVATE));
    publish_fit();draw();CHECK(rows[3].style==UI_ROW_NORMAL);
    hit(WM_MOUSEMOVE,search);draw();CHECK(rows[3].style==UI_ROW_HOVER);
    SendMessageW(window,WM_MOUSELEAVE,0,0);draw();CHECK(rows[3].style==UI_ROW_NORMAL);
    hit(WM_LBUTTONDOWN,search);draw();CHECK(HelpBookSearching());
    post_chars("SILENTQQQ");draw();CHECK(has(lng==LANG_EN?"NO MATCHING SKILL":"未找到匹配技能"));
    key(VK_BACK);key(VK_BACK);key(VK_BACK);draw();
    CHECK(has("SILENT") && !has(lng==LANG_EN?"NO MATCHING SKILL":"未找到匹配技能"));
    hit(WM_LBUTTONDOWN,across);draw();
    CHECK(rows[2].style==UI_ROW_SEL);
    if(mode==0){
        RECT r=rows[6].bounds;
        hit(WM_MOUSEMOVE,r);draw();CHECK(rows[6].style==UI_ROW_SEL);
        hit(WM_MOUSEWHEEL,r);draw();CHECK(rows[7].style==UI_ROW_SEL);
        hit(WM_LBUTTONDOWN,r);draw();CHECK(rows[6].style==UI_ROW_SEL);
        char before[sizeof ink];snprintf(before,sizeof before,"%s",ink);
        hit(WM_MOUSEWHEEL,(RECT){winW*3/5,winH/3,winW*4/5,winH*2/3});draw();
        CHECK(strcmp(before,ink)!=0 && rows[6].style==UI_ROW_SEL);
        key(VK_PRIOR);draw();CHECK(strcmp(before,ink)==0);
    }
    if(offsetX>0 || offsetY>0){
        int x=offsetX>0?offsetX-1:clientWidth/2,y=offsetY>0?offsetY-1:clientHeight/2;
        post_at_pixel(WM_MOUSEMOVE,x,y);draw();CHECK(rows[0].style==UI_ROW_NORMAL);
        post_at_pixel(WM_MOUSEWHEEL,x,y);post_at_pixel(WM_LBUTTONDOWN,x,y);draw();
        CHECK(rows[2].style==UI_ROW_SEL && currentState==STATE_HELP);
    }
    hit(WM_MOUSEMOVE,back);draw();CHECK(rows[0].style==UI_ROW_HOVER);
    hit(WM_LBUTTONDOWN,back);CHECK(currentState==STATE_PAUSED && lockActive==1 && calibActive==1);
    lockActive=calibActive=0;
    free(pixels);pixels=NULL;
}
static void pages(int unlocked){
    if(unlocked)for(int i=0;i<BESTIARY_COUNT;i++)BestiaryMarkSeen(i);
    else CHECK(bestiarySeen==0);
    pixels=calloc((size_t)640*360,sizeof *pixels);if(!pixels)exit(2);
    renderW=winW=640;renderH=winH=360;
    int seen=bestiarySeen;
    for(int lng=0;lng<2;lng++){
        g_lang=lng;currentState=STATE_MAIN_MENU;HelpBookOpen();
        for(int tab=0;tab<5;tab++){
            key('1'+tab);int n=HelpBookEntryCount();CHECK(n>0);
            for(int j=0;j<n;j++){
                draw();assert_no_spoiler();
                for(int k=0;k<18;k++){
                    char prev[sizeof ink];snprintf(prev,sizeof prev,"%s",ink);
                    key(VK_NEXT);draw();if(!strcmp(prev,ink))break;
                    assert_no_spoiler();
                }
                key(VK_DOWN);
            }
        }
        key('3');post_chars("MIMIC");draw();
        CHECK(has(lng==LANG_EN?"NO MATCHING SKILL":"未找到匹配技能"));
        key(VK_ESCAPE);CHECK(currentState==STATE_MAIN_MENU && bestiarySeen==seen);
    }
    CHECK(plateCount>0 && spoiler==0);
    g_lang=LANG_EN;currentState=STATE_BESTIARY;UiArchiveOpen();
    knownLabel=unknownLabel=identified=portraits=0;UiDrawArchivePage(UiArchiveGeometry());
    CHECK(portraits>0 && (unlocked ? identified>0 && knownLabel>0 : identified==0 && knownLabel==0 && unknownLabel>0));
    free(pixels);pixels=NULL;
}
int main(void){
    HINSTANCE instance=GetModuleHandleW(NULL);
    WNDCLASSW klass={0};klass.hInstance=instance;klass.lpfnWndProc=WindowProc;klass.lpszClassName=L"CanityFieldbookTest";
    if(!RegisterClassW(&klass))return 2;
    window=CreateWindowExW(0,klass.lpszClassName,L"Fieldbook test (hidden)",WS_POPUP,100,60,640,360,NULL,NULL,instance,NULL);
    if(!window)return 2;
    g_hwnd=window;CHECK(!IsWindowVisible(window) && GetForegroundWindow()!=window);
    SpritesInit();CHECK(SpritesReady());
    for(int mode=0;mode<3;mode++)for(int lang=0;lang<2;lang++)menus(mode,lang);
    pages(0);pages(1);
    printf("Win32 fieldbook pointer and discovery: %d/%d passed\n",tests-fails,tests);
    g_hwnd=NULL;DestroyWindow(window);
    return fails?1:0;
}
