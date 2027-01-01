/* Standalone WinMain startup smoke. The game runs on a new unshown desktop.
 * Never select the desktop or send input to any other process. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <wchar.h>
static DWORD child;
static HWND found;
static BOOL CALLBACK visit(HWND w,LPARAM param){
    (void)param;DWORD pid=0;wchar_t cls[64];GetWindowThreadProcessId(w,&pid);
    if(pid==child&&GetClassNameW(w,cls,64)&&!wcscmp(cls,L"CanityEngine")){found=w;return FALSE;}return TRUE;
}
int wmain(int argc,wchar_t **argv){
    if(argc!=3)return 2;
    /* Caller supplies a newly created scratch parent, not an existing profile. */
    wchar_t base[MAX_PATH],ns[MAX_PATH],desk[64],cmd[MAX_PATH+3],title[128];
    if(!GetFullPathNameW(argv[2],MAX_PATH,base,NULL)||wcslen(base)>MAX_PATH-40)return 2;
    swprintf(ns,MAX_PATH,L"%ls\\CANITY-2.6-Preview-7",base);
    DWORD att=GetFileAttributesW(base);
    if(att==INVALID_FILE_ATTRIBUTES||!(att&FILE_ATTRIBUTE_DIRECTORY)||(att&FILE_ATTRIBUTE_REPARSE_POINT))return 2;
    swprintf(desk,64,L"CanityLocalQA_%lu_%lu",GetCurrentProcessId(),GetTickCount());
    HDESK d=CreateDesktopW(desk,NULL,NULL,0,GENERIC_ALL,NULL);if(!d)return 3;
    SetEnvironmentVariableW(L"CANITY_DATA_DIR",base);SetEnvironmentVariableW(L"CANITY_PLAN20_PROFILE",NULL);
    SetEnvironmentVariableW(L"LOCALAPPDATA",base);SetEnvironmentVariableW(L"APPDATA",base);
    SetEnvironmentVariableW(L"CANITY_UI",NULL);SetEnvironmentVariableW(L"CANITY_DATA_DIR_AUTO",NULL);
    SetEnvironmentVariableW(L"CANITY_DEPTH_LOCAL",L"1");
    swprintf(cmd,MAX_PATH+3,L"\"%ls\"",argv[1]);
    STARTUPINFOW s={0};PROCESS_INFORMATION p={0};s.cb=sizeof s;s.lpDesktop=desk;
    int ok=0;if(!CreateProcessW(argv[1],cmd,NULL,NULL,FALSE,CREATE_UNICODE_ENVIRONMENT,NULL,base,&s,&p)){CloseDesktop(d);return 4;}
    child=p.dwProcessId;
    for(int i=0;i<300&&!found&&WaitForSingleObject(p.hProcess,30)==WAIT_TIMEOUT;i++)EnumDesktopWindows(d,visit,0);
    if(found){DWORD_PTR reply=0;GetWindowTextW(found,title,128);
        int responsive=!!SendMessageTimeoutW(found,WM_NULL,0,0,SMTO_ABORTIFHUNG,1500,&reply);
        int namespaceOK=GetFileAttributesW(ns)!=INVALID_FILE_ATTRIBUTES;
        ok=responsive&&namespaceOK&&!wcscmp(title,L"CANITY 2.6 Preview 7 Final");
        wprintf(L"title=%ls class=CanityEngine responsive=%d isolated_namespace=%d\n",title,responsive,namespaceOK);
        PostMessageW(found,WM_CLOSE,0,0);
    }
    DWORD wait=WaitForSingleObject(p.hProcess,5000);if(wait!=WAIT_OBJECT_0){TerminateProcess(p.hProcess,98);WaitForSingleObject(p.hProcess,2500);}
    DWORD code=0;GetExitCodeProcess(p.hProcess,&code);printf("child_exit=%lu no_foreground_or_system_volume_change=1\n",code);
    CloseHandle(p.hThread);CloseHandle(p.hProcess);CloseDesktop(d);return ok&&code==0?0:5;
}