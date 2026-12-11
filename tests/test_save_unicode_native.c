/* Exercise native saves in an isolated directory with the product manifest. */
#include "common.h"
#include "game.h"
#include "state.h"
#include "save.h"
#include "achievements.h"
#include "loop_api.h"
#include "render.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv) {
    const char *dir=getenv("CANITY_DATA_DIR");
    const char *autoDir=getenv("CANITY_DATA_DIR_AUTO");
    const char *qa=getenv("CANITY_QA_SAVE_UNICODE");
    if(argc!=2 || !dir || !*dir || !autoDir || strcmp(autoDir,"0") ||
       !qa || strcmp(qa,"1"))return 2;
    if(GetACP()!=CP_UTF8){
        fprintf(stderr,"Expected the shipped process manifest to select UTF-8 ACP\n");
        return 3;
    }
    srand(1234);
    InitAchievements();
    InitPixels();
    if(!strcmp(argv[1],"write")){
        StartGame();
        if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
        carryGold=123;
        SaveGame();
        if(g_saveState!=1){
            fprintf(stderr,"Initial synthetic profile save failed: %d\n",g_saveError);
            return 4;
        }
        carryGold=230;
        SaveGame();
        if(g_saveState!=1){
            fprintf(stderr,"Synthetic profile backup/overwrite failed: %d\n",g_saveError);
            return 5;
        }
        puts("Unicode save and backup: PASS");
        return 0;
    }
    if(strcmp(argv[1],"cold-load"))return 2;
    if(!LoadSettings())return 6;
    ContinueRun();
    if(carryGold!=230 || currentLevel!=1)return 7;
    puts("Unicode cold Continue: PASS");
    return 0;
}
