/* Separate-process archive read -> Continue -> write. Only a copied v2.4.1 fixture. */
#include "game.h"
#include "state.h"
#include "save.h"
#include "loop_api.h"
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
int __wrap_PlatFocused(void){return 1;}
void __wrap_PlatShowCursor(int v){(void)v;}
void __wrap_PlatSetCapture(int v){(void)v;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}
int main(void){
    const char *dir=getenv("CANITY_DATA_DIR");
    if(!dir||!strstr(dir,"canity-candidate-rules-"))return 2;
    if(!LoadSettings())return 3;
    ContinueRun();
    printf("archived Continue level=%d inRun=%d sanity=%.2f battery=%.2f\n",currentLevel,runInProgress,sanity,battery);
    if(!runInProgress||currentLevel!=3||fabsf(sanity-61.5f)>.05f||fabsf(battery-47.0f)>.05f)return 4;
    SaveGame();
    return g_saveState==1?0:5;
}
