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

static int passed,failed,activeLine,cpuChoice,gpuChoice;
static RECT popupBox;
static HWND window;
#define CHECK(x) do{if(x)++passed;else{++failed;fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);}}while(0)
static const char *cpu_zh="\xe4\xbb\x85\xe7\x94\xa8 CPU",*gpu_zh="CPU + GPU \xe5\x8d\x8f\xe5\x90\x8c";
void __real_UiFitSettingLine(RECT rect,const char *s,unsigned ink,int align);
void __wrap_UiFitSettingLine(RECT rect,const char *s,unsigned ink,int align){
    if(!strcmp(s,SettingsPresentationStatus()))++activeLine;
    else if(!strcmp(s,g_lang==LANG_ZH?cpu_zh:"CPU Only"))++cpuChoice;
    else if(!strcmp(s,g_lang==LANG_ZH?gpu_zh:"GPU Combine"))++gpuChoice;
    else {__real_UiFitSettingLine(rect,s,ink,align);return;}
    CHECK(rect.left>=popupBox.left && rect.right<=popupBox.right &&
        rect.top>=popupBox.top && rect.bottom<=popupBox.bottom && rect.bottom>rect.top);
    __real_UiFitSettingLine(rect,s,ink,align);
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
static void showPopup(void){
    popupBox=GetPopupGeo().panel;
    activeLine=cpuChoice=gpuChoice=0;DrawPopupText();
    CHECK(activeLine==1&&cpuChoice==1&&gpuChoice==1);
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
    swprintf(bad,MAX_PATH,L"%ls\\not-created",profile);
    if(GetFileAttributesW(prefs)!=INVALID_FILE_ATTRIBUTES||GetFileAttributesW(legacy)!=INVALID_FILE_ATTRIBUTES)return 3;
    CHECK(writeFixture(legacy,"untouched legacy save\n"));
    PlatPresentLoadPreference();
    CHECK(PlatPresentMode()==PRESENT_CPU_ONLY&&GetFileAttributesW(prefs)==INVALID_FILE_ATTRIBUTES);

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
    for(int lang=LANG_EN;lang<=LANG_ZH;lang++){
        int w=lang==LANG_EN?800:640,h=lang==LANG_EN?600:360;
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
        showPopup();key(VK_DOWN);key(VK_RETURN);
        CHECK(!settingsPopupOpen&&PlatPresentMode()==PRESENT_GPU_COMBINE&&fileIs(prefs,"gpu-combine\n"));
        CHECK(resIndex==res&&renderScaleIndex==quality&&fpsCapIndex==cap&&fpsCaps[cap]==0);
        present(w,h);CHECK(PlatPresentRoute()==PRESENT_ROUTE_NATIVE);
        key(VK_RETURN);CHECK(settingsPopupOpen);showPopup();key(VK_ESCAPE);
        CHECK(SetWindowPos(window,NULL,0,0,1024,768,SWP_NOZORDER|SWP_NOACTIVATE));
        present(w,h);
        int route=PlatPresentRoute();
        CHECK(route==PRESENT_ROUTE_D3D11||route==PRESENT_ROUTE_FALLBACK);
        if(argc>1&&!strcmp(argv[1],"hardware"))CHECK(route==PRESENT_ROUTE_D3D11);
        printf("language %d %dx%d: selected GPU Combine, effective route %d\n",lang,w,h,route);
        CHECK(strstr(UiMenuAccessibleLabel(row),lang==LANG_ZH?gpu_zh:"GPU Combine")!=NULL);
        click(RowRect(GetMenuGeo(),row));CHECK(settingsPopupOpen);showPopup();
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
