/* Test the exact staged game on a new NON-INPUT desktop with our own muted
   synthetic settings. Never switch desktops, never activate or inspect another app. */
#include "common.h"
#include "present_api.h"
#include "save.h"
static HWND found;
static DWORD childPid;
static int viaLauncher; static char expected[MAX_PATH];
static BOOL CALLBACK findGame(HWND w,LPARAM unused){
    DWORD pid=0;char klass[60];(void)unused;
    GetWindowThreadProcessId(w,&pid);
    if(GetClassNameA(w,klass,sizeof klass)&&!strcmp(klass,"CanityEngine")){
        if(viaLauncher){
            HANDLE h=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
            char path[MAX_PATH];DWORD cap=MAX_PATH;
            int match=h&&QueryFullProcessImageNameA(h,0,path,&cap)&&!_stricmp(path,expected);
            if(h)CloseHandle(h);
            if(match){childPid=pid;found=w;return FALSE;}
        }else if(pid==childPid){found=w;return FALSE;}
    }
    return TRUE;
}
int main(int argc,char **argv){
    char game[MAX_PATH],dn[80],title[256]={0};
    viaLauncher=argc==4&&!strcmp(argv[3],"launcher");
    if((argc!=3&&!viaLauncher)||!GetFullPathNameA(argv[1],MAX_PATH,game,NULL)||!getenv("CANITY_DATA_DIR")||
       !strstr(getenv("CANITY_DATA_DIR"),"gpu-smoke-")||!SaveUsesPreviewProfile())return 2;
    if(viaLauncher){
        size_t n=strlen(game);if(n>=sizeof expected-55)return 2;
        memcpy(expected,game,n+1);char *slash=strrchr(expected,92);if(!slash)return 2;
        strcpy(slash,"\\Runtime\\CANITY-GPU-Experiment.bin");
    }
    volumeF=0;musicVolumeF=0;resIndex=0;isFullscreen=0;
    if(!SaveHubSkills())return 3;
    snprintf(dn,sizeof dn,"CANITY-GPU-Smoke-%lu",(long)GetCurrentProcessId());
    HDESK desk=CreateDesktopA(dn,NULL,NULL,0,GENERIC_ALL,NULL);
    if(!desk)return 4;
    STARTUPINFOA si={0};PROCESS_INFORMATION pi={0};si.cb=sizeof si;si.lpDesktop=dn;
    si.dwFlags=STARTF_USESHOWWINDOW;si.wShowWindow=SW_SHOWNOACTIVATE;
    SetEnvironmentVariableA("CANITY_GPU_ASSIST",argv[2]);
    if(!CreateProcessA(game,NULL,NULL,NULL,FALSE,0,NULL,NULL,&si,&pi))return 5;
    childPid=pi.dwProcessId;
    int ok=0,gpu=!strcmp(argv[2],"1"),resized=0;
    for(int i=0;i<180&&(viaLauncher||WaitForSingleObject(pi.hProcess,0)==WAIT_TIMEOUT);i++) {
        EnumDesktopWindows(desk,findGame,0);
        if(found && !resized && i>25){
            /* Use a nonmatching aspect ratio to require actual scaling/letterboxing.
               First observe the native bypass when Auto is requested. */
            GetWindowTextA(found,title,sizeof title);
            if(!gpu||strstr(title,"CPU (native 1:1)")){
                if(!SetWindowPos(found,NULL,0,0,1065,765,SWP_NOMOVE|SWP_NOACTIVATE|SWP_NOZORDER))break;
                resized=1;printf("initial: %s\n",title);
            }
        }
        if(found&&resized&&i>40){
            GetWindowTextA(found,title,sizeof title);
            if((gpu&&strstr(title,"D3D11 assist"))||(!gpu&&!strstr(title,"Present:"))){ok=1;break;}
        }
        Sleep(50);
    }
    HANDLE gameProcess=pi.hProcess;
    if(viaLauncher&&found) {
        gameProcess=OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION|PROCESS_TERMINATE,FALSE,childPid);
        if(!gameProcess)return 7;
    }
    if(found)PostMessageA(found,WM_CLOSE,0,0);
    DWORD wait=WaitForSingleObject(gameProcess,5000),code=STILL_ACTIVE;
    GetExitCodeProcess(gameProcess,&code);
    /* Only the exact process we created on our new isolated desktop. */
    if(wait==WAIT_TIMEOUT){TerminateProcess(gameProcess,19);WaitForSingleObject(gameProcess,4000);}
    printf("private game: opt=%d pid=%lu resize=%d title=%s route_ok=%d clean_exit=%lu\n",
        gpu,(long)childPid,resized,title,ok,(long)code);
    if(gameProcess!=pi.hProcess)CloseHandle(gameProcess);
    CloseHandle(pi.hThread);CloseHandle(pi.hProcess);CloseDesktop(desk);
    return ok&&code==0?0:6;
}
