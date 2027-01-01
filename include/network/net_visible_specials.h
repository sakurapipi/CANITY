#ifndef CANITY_NET_VISIBLE_SPECIALS_H
#define CANITY_NET_VISIBLE_SPECIALS_H
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
#include "coop/coop_types.h"
#define NET_VISIBLE_SPECIALS_MAX 27 /* tag,ver,mask; eight bytes per visible singleton */
size_t NetWriteVisibleSpecials(uint8_t*b,size_t cap,const CoopWorldState*w,int pid);
int NetReadVisibleSpecials(const uint8_t*b,size_t len,CoopWorldState*w);
#endif
