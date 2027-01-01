#ifndef CANITY_LAN_FLOOR_SAVE_H
#define CANITY_LAN_FLOOR_SAVE_H
#include "network/net_protocol.h"
/* New LAN-only floor entry snapshot. A legacy four-wallet summary is not a restore point. */
typedef struct {
    uint32_t magic,version,size,content,checksum;
    uint16_t port;
    int16_t localPid;
    char roomName[NET_NAME_MAX];
    uint32_t tokenLo[COOP_MAX_PLAYERS],tokenHi[COOP_MAX_PLAYERS];
    NetFloorSync descriptor;
    CoopWorldState world;
} CoopLanFloorSave;
int CoopLanFloorRead(CoopLanFloorSave *out);
int CoopLanFloorWrite(const CoopLanFloorSave *src);
int CoopLanFloorConsume(void);
int CoopSaveBalanceIntent(unsigned match,int before,int after,int refund);
int CoopClearIntent(void);
int CoopRecoverIntent(int hasFloor,int balance,int *target);
#endif
