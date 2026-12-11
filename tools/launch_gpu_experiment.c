/* Deliberately separate UI tool. The actual experiment payload is not an
   Explorer-runnable .exe, so even a direct double-click uses a private profile. */
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <wchar.h>
int WINAPI WinMain(HINSTANCE h,HINSTANCE prev,LPSTR args,int show){
    wchar_t root[MAX_PATH],exe[MAX_PATH],profile[MAX_PATH],cwd[MAX_PATH];
    (void)h;(void)prev;(void)args;(void)show;
    DWORD n=GetModuleFileNameW(NULL,root,MAX_PATH);
    if(!n||n>=MAX_PATH-80)return 2;
    wchar_t *leaf=wcsrchr(root,L'\\');if(!leaf)return 2;
    int cpu=wcsstr(leaf,L"CPU")!=NULL; *leaf=0;
    swprintf(profile,MAX_PATH,L"%ls\\TestProfile",root);
    swprintf(cwd,MAX_PATH,L"%ls\\Runtime",root);
    swprintf(exe,MAX_PATH,L"%ls\\CANITY-GPU-Experiment.bin",cwd);
    if(!CreateDirectoryW(profile,NULL)&&GetLastError()!=ERROR_ALREADY_EXISTS)return 3;
    if(!SetEnvironmentVariableW(L"CANITY_DATA_DIR",profile)||!SetEnvironmentVariableW(L"LOCALAPPDATA",profile)||
       !SetEnvironmentVariableW(L"APPDATA",profile)||!SetEnvironmentVariableW(L"CANITY_DATA_DIR_AUTO",L"0")||
       !SetEnvironmentVariableW(L"CANITY_PLAN20_PROFILE",L"1")||!SetEnvironmentVariableW(L"CANITY_GPU_ASSIST",cpu?L"0":L"1"))return 4;
    SetEnvironmentVariableW(L"CANITY_PLAN20_TRIAL",NULL);SetEnvironmentVariableW(L"CANITY_UI",NULL);
    SetEnvironmentVariableW(L"CANITY_MUSIC",NULL);SetEnvironmentVariableW(L"CANITY_AUDIO_DIR",NULL);
    STARTUPINFOW si={0};PROCESS_INFORMATION pi={0};si.cb=sizeof si;
    if(!CreateProcessW(exe,NULL,NULL,NULL,FALSE,0,NULL,cwd,&si,&pi)){
        MessageBoxW(NULL,L"Cannot start the local GPU-assist experiment. Keep the Runtime folder next to this launcher.",
            L"CANITY experiment",MB_OK|MB_ICONERROR);return 5;
    }
    CloseHandle(pi.hThread);CloseHandle(pi.hProcess);return 0;
}
