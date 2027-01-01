#include "core_rng.h"
/* Directed actual P6 save writer/cold reader; no player profiles. Build
   against the frozen integrated candidate's production objects. */
#include "common.h"
#include "game.h"
#include "save.h"
#include "airlock.h"
#include "airlock_p6.h"
#include "vertical258.h"
#include "state.h"
#include "loop_api.h"
#include "loop_private.h"
#include "config_256.h"
#include "map_rooms.h"
#include "world_api.h"
#include "player_api.h"
#include "wallet.h"
#include <stdio.h>
#include <string.h>
#define C(e) do{if(!(e)){fprintf(stderr,"FAIL %d %s state%d err%d\n",__LINE__,#e,g_saveState,g_saveError);return 1;}}while(0)
int __wrap_PlatFocused(void){return 1;}
void __wrap_PlatShowCursor(int v){(void)v;}
void __wrap_PlatSetCapture(int v){(void)v;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}
static int bytes(unsigned char *out,int cap){
 char path[MAX_PATH];SavePathForSlot(0,g_saveSlot,path,sizeof path);
 FILE *f=fopen(path,"rb");if(!f)return -1;int n=(int)fread(out,1,(size_t)cap,f);fclose(f);return n;
}
int main(int argc,char **argv){
 C(argc==2&&getenv("CANITY_DATA_DIR"));
 if(!strcmp(argv[1],"offsets")){printf("%zu %zu %zu %zu %zu %zu\n",offsetof(SaveBlob,posX),offsetof(SaveBlob,posY),offsetof(SaveBlob,worldMap),offsetof(SaveBlob,v49),offsetof(Airlock257,y),sizeof(SaveBlob));return 0;}
 if(!strcmp(argv[1],"write")){
  rng_world_seed(99237);RunRngSeed(99237);LoopQueueStart(START_NORMAL,0);StartGame();
  C(runInProgress&&!LoopRunReplacementPending());currentLevel=3;Config256SetSeedOverride(3,61991);GenerateLevel();
  C(VerticalActive()&&AirP6External()&&VHDeckCount()==2);
  AirStationWireP6 w;C(AirP6Capture(&w)&&w.region==AIR_P6_MAZE);
  SaveGame();C(g_saveState==1);C(AirP6CompatibleSave(&w,SaveTestBlob()));
  int upperX=-1,upperY=-1;
  for(int y=1;y<MAP_HEIGHT-1&&upperX<0;y++)for(int x=2;x<MAP_WIDTH-1;x++){
     if(!VHDeck(x,y)||!VHDeck(x-1,y)||VerticalStair(x,y)||VerticalStair(x-1,y)||worldMap[y][x]||worldMap[y][x-1]||!worldMap[y][x+1])continue;
     upperX=x;upperY=y;break;
  } C(upperX>0);
  AirStationWireP6 bad=w;bad.eastX=upperX;bad.eastY=upperY;
  printf("wrong-door %d %d admitted=%d floor%d seed%d\n",upperX,upperY,AirP6CompatibleSave(&bad,SaveTestBlob()),currentLevel,roomSeedUsed);
  return 0;
 }
 if(!strcmp(argv[1],"invalid")){
  int loaded=LoadSettings();
  printf("load=%d status=%d err=%d\n",loaded,g_saveState,g_saveError);
  if(loaded){ContinueRun();AirStationWireP6 w={0};AirP6Capture(&w);printf("unexpected loaded floor%d region%u door%d %d\n",currentLevel,w.region,w.eastX,w.eastY);return 2;}
  C(g_saveState==2&&g_saveError==SAVE_ERR_CANDIDATE);SaveGame();C(g_saveState==2);
  return 0;
 }
 C(LoadSettings());ContinueRun();C(runInProgress&&air.phase==AIR_READY);
 if(!strcmp(argv[1],"transfer")){
  unsigned char *old=malloc(SAVE_MAX_FILE_BYTES),*after=malloc(SAVE_MAX_FILE_BYTES);C(old&&after);int n=bytes(old,SAVE_MAX_FILE_BYTES);C(n>0);
  air.phase=AIR_TRANSFER;air.time=.1f;SaveGame();C(g_saveState==2);
  C(bytes(after,SAVE_MAX_FILE_BYTES)==n&&!memcmp(old,after,n));
  free(old);free(after);air.phase=AIR_READY;air.time=0;int before=WalletRun();WalletAddRun(1);
  C(WalletRun()==before+1);SaveGame();C(g_saveState==1);
  C(LoadSettings());ContinueRun();C(air.phase==AIR_READY&&WalletRun()==before+1);
  FILE *proof=fopen("checkpoint-gold.txt","w");C(proof);fprintf(proof,"%d\n",WalletRun());fclose(proof);
  puts("transfer refused, previous checkpoint identical; new READY checkpoint disk restores updated wallet");return 0;
 }
 if(!strcmp(argv[1],"check-ready")){
     FILE *proof=fopen("checkpoint-gold.txt","r");C(proof);int expected=0;C(fscanf(proof,"%d",&expected)==1);fclose(proof);
     C(air.phase==AIR_READY&&WalletRun()==expected);puts("fresh process restores latest legal READY checkpoint");return 0;
 }
 return 1;
}
