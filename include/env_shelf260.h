#ifndef CANITY_SHELF260_H
#define CANITY_SHELF260_H
enum { SHELF_CACHE=1,SHELF_SHORTCUT,SHELF_HIDE,SHELF_SUPPLY,SHELF_PLATE };
int EnvP1ShelfHandlePreferred(int slot,float px,float py,float fx,float fy);
int EnvP1FixtureStillFocused(int index,float x,float y);
int EnvP1ShelfLatched(int index,float *x,float *y);
int EnvP1ReserveLockerLoot(int content);
int EnvP1OptionalStockReserved(int ref,int expected);
int EnvP1CargoSlot(int slot);
int EnvP1ShelfPracticePrepare(int index);
int EnvP1ShelfPreview(int index,float px,float py,float *x,float *y,const char **reason);
int EnvP1ShelfLandingValid(int index,float px,float py,float x,float y,const char **reason);
int EnvP1ShelfCommit(int index,float px,float py,float x,float y,char *msg,int cap);
const char *EnvP1ShelfRevealName(int index);
int EnvP1ReserveOptionalLoot(int content,int excludeIndex);
int EnvP1OptionalLootContent(int slot1);
#endif
