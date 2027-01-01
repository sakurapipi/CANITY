#ifndef CANITY_NET_PUBLIC_LAYOUT_H
#define CANITY_NET_PUBLIC_LAYOUT_H
#include "network/net_protocol.h"
enum { NET_MSG_PUBLIC_LAYOUT=59, NET_OMSG_PUBLIC_LAYOUT=162, NET_LAYOUT_BYTES=16+MAP_WIDTH*MAP_HEIGHT };
typedef struct {uint8_t bytes[NET_LAYOUT_BYTES];size_t len;} NetPublicLayout;
void NetCapturePublicLayout(NetPublicLayout *out,const NetFloorSync *fs);
/* 0 = unrelated/invalid envelope, -1 = verified failure / do not enter, 1 = recovered. */
int NetApplyPublicLayout(const uint8_t *b,size_t len,const NetFloorSync *expected,NetMapVerify *verify);
#endif
