/* Real settings, window/input and profile round-trip. No running player window,
   Steam, game-owned save, cursor movement or user data. */
#include "common.h"
#include "lang.h"
#include "loop_api.h"
#include "plat.h"
#include "present_api.h"
#include "render.h"
#include "state.h"
#include "ui.h"
#include "ui_menu.h"
#include "ui_text.h"
#include "ui_frame_stats.h"
#include "wall_combine.h"

static int passed,failed,activeLine,cpuChoice,gpuChoice;
static int previewOn,testWallRoute,testDisposition,wallLine,outputLine;
static const char *expectedWall,*expectedOutput;
/* Mock only the completed wall receipt here. Hardware execution has a separate gate. */
int __wrap_PlatGpuWallPreviewEnabled(void){return previewOn;}
int __wrap_PlatGpuWallRoute(void){return testWallRoute;}
int __wrap_PlatGpuWallDisposition(void){return testDisposition;}
#define CHECK(x) do{if(x)++passed;else{++failed;fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);}}while(0)
static RECT popupBox;
static int examining, popupPaintLines;
static void verifyPaint(RECT r,const char *s,unsigned ink,int align){
    const int w=TextSmallLiteralWidth(s)-2;
    int q=TextScale(),rw=(int)(r.right-r.left),rh=(int)(r.bottom-r.top);
    while(q>1&&(w*q>rw||FONT_H*q>rh))--q;
    if(w<=0||w*q>rw||FONT_H*q>rh){fprintf(stderr,"clipped popup text: %s\n",s);CHECK(0);return;}
    int x=align<0?r.left:align>0?r.right-w*q:r.left+(rw-w*q)/2;
    const int y=r.top+(rh-FONT_H*q)/2;
    int lineInk=0;
    while(*s){
        unsigned cp=CjkDecodeOne(&s);int n=(cp<128?FONT_W:12)*q;
        const unsigned long long *rows=cp<128?NULL:CjkRows(cp,q);
        if(cp>=128&&!rows){fprintf(stderr,"missing U+%04X at %dx%d popup\n",cp,winW,winH);CHECK(0);}
        int glyphInk=0,maskOK=1;
        for(int j=0;j<FONT_H*q;j++)for(int i=0;i<n;i++){
            int colored=pixels[(size_t)(y+j)*renderW+x+i]==ink;
            if(rows&&(rows[j]&(1ull<<(n-1-i)))&&!colored)maskOK=0;
            glyphInk+=colored;
        }
        if(cp!=' '){CHECK(glyphInk>0);CHECK(maskOK);}
        lineInk+=glyphInk;x+=n;
    }
    CHECK(lineInk>0);++popupPaintLines;
}
static HWND window;
static const char *cpu_zh="\xe4\xbb\x85\xe7\x94\xa8 CPU",*gpu_zh="CPU + GPU \xe5\x8d\x8f\xe5\x90\x8c";
void __real_UiFitSettingLine(RECT rect,const char *s,unsigned ink,int align);
void __wrap_UiFitSettingLine(RECT rect,const char *s,unsigned ink,int align){
    if(!strcmp(s,SettingsPresentationStatus()))++activeLine;
    else if(!strcmp(s,g_lang==LANG_ZH?cpu_zh:"CPU Only"))++cpuChoice;
    else if(!strcmp(s,g_lang==LANG_ZH?gpu_zh:"GPU Combine"))++gpuChoice;
    __real_UiFitSettingLine(rect,s,ink,align);
    if(!examining)return;
    if(expectedWall && !strcmp(s,expectedWall))++wallLine;
    if(expectedOutput && !strcmp(s,expectedOutput))++outputLine;
    CHECK(rect.left>=popupBox.left && rect.right<=popupBox.right &&
        rect.top>=popupBox.top && rect.bottom<=popupBox.bottom && rect.bottom>rect.top);
    verifyPaint(rect,s,ink,align);
}
void __wrap_PlatShowCursor(int on){(void)on;}
static void key(int vk){
    SendMessageW(window,WM_KEYDOWN,(WPARAM)vk,0);
    SendMessageW(window,WM_KEYUP,(WPARAM)vk,0);
}
static void click(RECT logical){
    RECT client;GetClientRect(window,&client);
    PlatPresentRect r=PresentRectForClient(client.right,client.bottom);
    /* Exercise true client->render hit testing through Native WindowProc. */
    int x=r.dx+(int)(((long long)(logical.left+logical.right)*r.dw)/(2*winW));
    int y=r.dy+(int)(((long long)(logical.top+logical.bottom)*r.dh)/(2*winH));
    LPARAM xy=MAKELPARAM(x,y);
    SendMessageW(window,WM_MOUSEMOVE,0,xy);
    SendMessageW(window,WM_LBUTTONDOWN,MK_LBUTTON,xy);
    SendMessageW(window,WM_LBUTTONUP,0,xy);
}
static int currentRow(void){
    int items[SETTING_COUNT],n=PageItems(items);
    for(int i=0;i<n;i++)if(settings[items[i]].value==&presentModeSetting)return i;
    return -1;
}
void DrawPopupText(void);
void DrawPopupPanel(void);
/* Optional, caller-owned evidence of the actual production popup. */
static void capturePopup(void){
    if(!getenv("CANITY_CAPTURE_POPUP"))return;
    char name[96];snprintf(name,sizeof name,"%s-%s-%dx%d-%d-%d-%d.bmp",previewOn?"wall":"popup",
        g_lang==LANG_ZH?"zh":"en",winW,winH,PlatPresentRoute(),testWallRoute,testDisposition);
    FILE *f=fopen(name,"wb");if(!f){CHECK(0);return;}
    BITMAPINFOHEADER h={0};BITMAPFILEHEADER head={0};
    h.biSize=sizeof h;h.biWidth=renderW;h.biHeight=-renderH;h.biPlanes=1;h.biBitCount=32;h.biCompression=BI_RGB;
    DWORD n=(DWORD)(renderW*renderH*4);head.bfType=0x4D42;head.bfOffBits=sizeof head+sizeof h;head.bfSize=head.bfOffBits+n;
    CHECK(fwrite(&head,1,sizeof head,f)==sizeof head&&fwrite(&h,1,sizeof h,f)==sizeof h&&fwrite(pixels,1,n,f)==n);
    CHECK(fclose(f)==0);
}
static void showPopup(void){
    popupBox=GetPopupGeo().panel;
    memset(pixels,0,(size_t)renderW*renderH*sizeof *pixels);
    UiDrawMenuPages();DrawPopupPanel();
    activeLine=cpuChoice=gpuChoice=popupPaintLines=0;examining=1;DrawPopupText();examining=0;
    CHECK(popupPaintLines==5);
    capturePopup();
    CHECK(activeLine==1&&cpuChoice==1&&gpuChoice==1);
}
/* Explicit expectations rather than deriving text from the route API:
   tests combine a stale success disposition with pending and CPU routes. */
enum { WALL_OFF,WALL_WAIT,WALL_CHECK,WALL_GPU,WALL_REPLAY,WALL_FALLBACK,WALL_VOLUME,WALL_UNKNOWN };
static void showWallPopup(int wall,int disposition,int presenter,int expected){
    static const struct { const char *en,*zh; } labels[]={
        [WALL_OFF]={"Scene: CPU only","画面：仅用 CPU"},
        [WALL_WAIT]={"Scene: waiting","画面：等待游戏画面"},
        [WALL_CHECK]={"Walls: CPU+GPU check","上帧墙面：CPU+GPU 核对"},
        [WALL_GPU]={"GPU-only wall spans","部分墙面：仅用 GPU"},
        [WALL_REPLAY]={"Walls: CPU redraw used","墙面：已用 CPU 补绘"},
        [WALL_FALLBACK]={"3D scene: CPU fallback","三维画面：CPU 回退"},
        [WALL_VOLUME]={"3D scene: Direct3D 11","三维画面：Direct3D 11"},
        [WALL_UNKNOWN]={"Walls: result unknown","墙面：结果未确认"},
    };
    previewOn=1;testWallRoute=wall;testDisposition=disposition;
    expectedWall=g_lang==LANG_ZH?labels[expected].zh:labels[expected].en;
    switch(presenter){
        case PRESENT_ROUTE_PENDING:expectedOutput=Tr("Output: checking GPU","输出：正在检测 GPU");break;
        case PRESENT_ROUTE_NATIVE:expectedOutput=Tr("Output: CPU 1:1","输出：CPU（1:1）");break;
        case PRESENT_ROUTE_D3D11:expectedOutput=Tr("Output: GPU","输出：GPU 合成");break;
        case PRESENT_ROUTE_FALLBACK:expectedOutput=Tr("Output: CPU fallback","输出：CPU 回退");break;
        default:expectedOutput=Tr("Output: CPU only","输出：仅用 CPU");break;
    }
    const MenuGeo geo=GetPopupGeo();
    popupBox=geo.panel;
    CHECK(geo.maxVisibleRows==2 && geo.scrollOffset==0);
    CHECK(popupBox.top>=0 && popupBox.bottom<=winH);
    memset(pixels,0,(size_t)renderW*renderH*sizeof *pixels);
    UiLayoutBegin();UiDrawMenuPages();DrawPopupPanel();
    cpuChoice=gpuChoice=wallLine=outputLine=popupPaintLines=0;examining=1;
    DrawPopupText();examining=0;
    CHECK(popupPaintLines==6&&wallLine==1&&outputLine==1&&cpuChoice==1&&gpuChoice==1);
    capturePopup();
    if(wall==PLAT_GPU_WALL_ACTIVE || wall==PLAT_GPU_WALL_FALLBACK){
        /* The opt-in frame stats route is readable during a run as well. */
        memset(pixels,0,(size_t)renderW*renderH*sizeof *pixels);
        popupBox=(RECT){0,0,winW,winH};
        UiLayoutBegin();
        wallLine=popupPaintLines=0;examining=1;UiDrawFrameStats();examining=0;
        CHECK(popupPaintLines==1&&wallLine==1);
    }
    expectedWall=expectedOutput=NULL;previewOn=0;testWallRoute=PLAT_GPU_WALL_OFF;testDisposition=PLAT_GPU_WALL_DISP_NONE;
}
static void present(int w,int h){
    RECT c={0};CHECK(GetClientRect(window,&c));
    PlatPresentRect r=PresentRectForClient(c.right,c.bottom);
    PlatPresentFrame(&r,pixels,w,h);
}
static int writeFixture(const wchar_t *path,const char *value){
    HANDLE f=CreateFileW(path,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if(f==INVALID_HANDLE_VALUE)return 0;
    const DWORD len=(DWORD)strlen(value);DWORD n=0;
    BOOL ok=WriteFile(f,value,len,&n,NULL);
    return CloseHandle(f)&&ok&&n==len;
}
static int fileIs(const wchar_t *path,const char *value){
    HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(f==INVALID_HANDLE_VALUE)return 0;
    char buf[50];DWORD n=0;BOOL ok=ReadFile(f,buf,sizeof buf,&n,NULL);
    return CloseHandle(f)&&ok&&n==strlen(value)&&!memcmp(value,buf,n);
}
int main(int argc,char **argv){
    wchar_t profile[MAX_PATH],prefs[MAX_PATH],legacy[MAX_PATH],bad[MAX_PATH];
    DWORD len=GetEnvironmentVariableW(L"CANITY_DATA_DIR",profile,MAX_PATH);
    if(!len||len>=MAX_PATH-40||(!wcsstr(profile,L"gpu-settings-")&&!wcsstr(profile,L"native-gpu-")))return 2;
    swprintf(prefs,MAX_PATH,L"%ls\\present-mode.cfg",profile);
    swprintf(legacy,MAX_PATH,L"%ls\\canity-p20-0.sav",profile);
    swprintf(bad,MAX_PATH,L"%ls\not-created",profile);
    if(GetFileAttributesW(prefs)!=INVALID_FILE_ATTRIBUTES||GetFileAttributesW(legacy)!=INVALID_FILE_ATTRIBUTES)return 3;
    CHECK(writeFixture(legacy,"untouched legacy save\n"));
    PlatPresentLoadPreference();
    CHECK(PlatPresentMode()==PRESENT_GPU_COMBINE&&GetFileAttributesW(prefs)==INVALID_FILE_ATTRIBUTES);
    CHECK(PlatPresentSetMode(PRESENT_CPU_ONLY));
    PlatPresentLoadPreference();
    CHECK(PlatPresentMode()==PRESENT_CPU_ONLY&&fileIs(prefs,"cpu-only\n"));

    HDESK original=GetThreadDesktop(GetCurrentThreadId());char name[96];
    snprintf(name,sizeof name,"CanityGpuUi-%lu",GetCurrentProcessId());
    HDESK desk=CreateDesktopA(name,NULL,NULL,0,DESKTOP_CREATEWINDOW|DESKTOP_READOBJECTS|DESKTOP_WRITEOBJECTS,NULL);
    if(!desk||!SetThreadDesktop(desk))return 4;
    SetProcessDPIAware();
    WNDCLASSW klass={0};klass.lpfnWndProc=WindowProc;klass.hInstance=GetModuleHandleW(NULL);
    klass.lpszClassName=L"CanityGpuSettingsQA";if(!RegisterClassW(&klass))return 5;
    window=CreateWindowExW(WS_EX_NOACTIVATE,klass.lpszClassName,L"Private diagnostic",
        WS_POPUP|WS_VISIBLE,0,0,800,600,NULL,NULL,klass.hInstance,NULL);
    if(!window||GetForegroundWindow()==window)return 6;
    g_hwnd=window;
    for(int pass=0;pass<4;pass++){
        int lang=pass%2?LANG_ZH:LANG_EN;
        int w=pass>=2?2560:640,h=pass>=2?1440:360;
        CHECK(SetWindowPos(window,NULL,0,0,w,h,SWP_NOZORDER|SWP_NOACTIVATE));
        renderW=winW=w;renderH=winH=h;pixels=PlatAcquireTarget(w,h);CHECK(pixels!=NULL);
        g_lang=lang;currentState=STATE_SETTINGS;settingsPage=SETPAGE_DISPLAY;
        settingsSelection=0;settingsPopupOpen=0;menuScrollOffsets[STATE_SETTINGS]=0;
        int row=currentRow();CHECK(row>=0&&row<GetMenuGeo().maxVisibleRows);
        if(row<0)return 7;
        const int res=resIndex,quality=renderScaleIndex,cap=fpsCapIndex;
        CHECK(strstr(UiMenuAccessibleLabel(row),lang==LANG_ZH?cpu_zh:"CPU Only")!=NULL);
        for(int i=0;i<row;i++)key(VK_DOWN);
        key(VK_RETURN);CHECK(settingsPopupOpen&&popupSelection==PRESENT_CPU_ONLY);
        showPopup();
        showWallPopup(PLAT_GPU_WALL_OFF,PLAT_GPU_WALL_DISP_FAST,PRESENT_ROUTE_CPU,WALL_OFF);
        key(VK_DOWN);key(VK_RETURN);
        CHECK(!settingsPopupOpen&&PlatPresentMode()==PRESENT_GPU_COMBINE&&fileIs(prefs,"gpu-combine\n"));
        CHECK(resIndex==res&&renderScaleIndex==quality&&fpsCapIndex==cap&&fpsCaps[cap]==0);
        key(VK_RETURN);CHECK(settingsPopupOpen);showPopup();
        showWallPopup(PLAT_GPU_WALL_PENDING,PLAT_GPU_WALL_DISP_FAST,PRESENT_ROUTE_PENDING,WALL_WAIT);
        key(VK_ESCAPE);
        present(w,h);CHECK(PlatPresentRoute()==PRESENT_ROUTE_NATIVE);
        key(VK_RETURN);CHECK(settingsPopupOpen);showPopup();
        showWallPopup(PLAT_GPU_WALL_ACTIVE,PLAT_GPU_WALL_DISP_VOLUME,PRESENT_ROUTE_NATIVE,WALL_VOLUME);
        showWallPopup(PLAT_GPU_WALL_ACTIVE,PLAT_GPU_WALL_DISP_VERIFY,PRESENT_ROUTE_NATIVE,WALL_CHECK);
        showWallPopup(PLAT_GPU_WALL_ACTIVE,PLAT_GPU_WALL_DISP_FAST,PRESENT_ROUTE_NATIVE,WALL_GPU);
        showWallPopup(PLAT_GPU_WALL_ACTIVE,PLAT_GPU_WALL_DISP_NONE,PRESENT_ROUTE_NATIVE,WALL_UNKNOWN);
        key(VK_ESCAPE);
        CHECK(SetWindowPos(window,NULL,0,0,1024,768,SWP_NOZORDER|SWP_NOACTIVATE));
        /* WM_SIZE can replace the backing DIB. Render at the requested
           independent resolution, then scale that actual buffer to the client. */
        renderW=winW=w;renderH=winH=h;pixels=PlatAcquireTarget(w,h);CHECK(pixels!=NULL);
        present(w,h);
        DWORD deadline=GetTickCount()+10000;
        while(PlatPresentRoute()==PRESENT_ROUTE_PENDING && (LONG)(deadline-GetTickCount())>0){
            Sleep(2);if(PlatPresentNeedsFrame())present(w,h);
        }
        int route=PlatPresentRoute();
        CHECK(route==PRESENT_ROUTE_D3D11||route==PRESENT_ROUTE_FALLBACK);
        if(argc>1&&!strcmp(argv[1],"hardware"))CHECK(route==PRESENT_ROUTE_D3D11);
        if(argc>1&&!strcmp(argv[1],"fallback"))CHECK(route==PRESENT_ROUTE_FALLBACK);
        printf("language %d %dx%d: selected GPU Combine, effective route %d\n",lang,w,h,route);
        CHECK(strstr(UiMenuAccessibleLabel(row),lang==LANG_ZH?gpu_zh:"GPU Combine")!=NULL);
        click(RowRect(GetMenuGeo(),row));CHECK(settingsPopupOpen);showPopup();
        showWallPopup(PLAT_GPU_WALL_FALLBACK,PLAT_GPU_WALL_DISP_FAST,route,WALL_FALLBACK);
        showWallPopup(PLAT_GPU_WALL_FALLBACK,PLAT_GPU_WALL_DISP_REPLAY,route,WALL_REPLAY);
        click(RowRect(GetPopupGeo(),PRESENT_CPU_ONLY));
        CHECK(!settingsPopupOpen&&PlatPresentMode()==PRESENT_CPU_ONLY&&fileIs(prefs,"cpu-only\n"));
        present(w,h);CHECK(PlatPresentRoute()==PRESENT_ROUTE_CPU);
    }
    CHECK(fileIs(legacy,"untouched legacy save\n"));
    CHECK(PlatPresentSetMode(PRESENT_GPU_COMBINE));
    PlatShutdown();PlatPresentLoadPreference();
    CHECK(PlatPresentMode()==PRESENT_GPU_COMBINE&&PlatPresentRoute()==PRESENT_ROUTE_PENDING);
    CHECK(SetEnvironmentVariableW(L"CANITY_DATA_DIR",bad));CHECK(!PlatPresentSetMode(PRESENT_CPU_ONLY));
    CHECK(PlatPresentMode()==PRESENT_GPU_COMBINE);
    CHECK(SetEnvironmentVariableW(L"CANITY_DATA_DIR",profile));
    CHECK(writeFixture(prefs,"invalid\n"));PlatPresentLoadPreference();
    CHECK(PlatPresentMode()==PRESENT_CPU_ONLY&&fileIs(prefs,"invalid\n")&&fileIs(legacy,"untouched legacy save\n"));
    DestroyWindow(window);g_hwnd=NULL;UnregisterClassW(klass.lpszClassName,klass.hInstance);
    CHECK(SetThreadDesktop(original)&&CloseDesktop(desk));
    printf("Native presentation settings: %d/%d passed\n",passed,passed+failed);
    return failed?1:0;
}
