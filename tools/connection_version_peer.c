/* Calls normal public local-client controllers; no handcrafted network traffic. */
#include "network/net_lan.h"
#include "network/net_online.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
int  __wrap_PlatFocused(void){return 1;}
void __wrap_PlatShowCursor(int v){(void)v;}
void __wrap_PlatSetCapture(int v){(void)v;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}
void __wrap_PlaySfx(int k,float v){(void)k;(void)v;}
void __wrap_AudioPlayWorld(int k,float x,float y,float v,float r,int p){(void)k;(void)x;(void)y;(void)v;(void)r;(void)p;}

int main(int argc,char **argv){
    int online,expectOk,ok=0;
    if(argc!=4 || !getenv("CANITY_DATA_DIR"))return 2;
    online=!strcmp(argv[1],"online");expectOk=!strcmp(argv[3],"join");
    if(online){NetOnlineInit();if(!NetOnlineConnectDirectory(argv[2]))return 3;}
    else {NetLanInit();if(!NetLanJoin(argv[2],""))return 3;}
    printf("content=0x%08X route=%s\n",(unsigned)NetContentVersionHash(),argv[1]);
    ULONGLONG start=GetTickCount64();
    while(GetTickCount64()-start<5500){
        if(online)NetOnlineTick(.01f);else NetLanTick(.01f);
        int admitted=online?NetOnlineIsAuthenticated():NetLanGetPhase()==NET_PHASE_LOBBY;
        int error=online?NetOnlineStatusIsError():NetLanStatusIsError();
        const char *en=online?NetOnlineStatusText(0):NetLanStatusText(0);
        const char *zh=online?NetOnlineStatusText(1):NetLanStatusText(1);
        if(admitted||error){
            int versionError=error&&!admitted&&strstr(en,"ersion")&&zh[0]&&strcmp(en,zh);
            ok=expectOk?admitted:versionError;
            printf("admitted=%d explicit_version_rejection=%d status=%s\n",admitted,versionError,en);break;
        }
        Sleep(10);
    }
    if(online)NetOnlineShutdown();else NetLanShutdown();
    return ok?0:1;
}
