#ifndef CANITY_NET_VISIBLE_ACTORS_H
#define CANITY_NET_VISIBLE_ACTORS_H
#include "coop/coop_types.h"
#include "network/net_visible_specials.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
/* Separate non-authoritative presentation channel: older clients ignore it;
 * it does not reinterpret snapshot/voice/pose format or disclose occluded coordinates. */
enum { NET_MSG_VISIBLE_ACTORS = 54, NET_OMSG_VISIBLE_ACTORS = 157,
       NET_AUX_ACTOR_COUNT = 3, NET_AUX_MAX_BYTES = 13 + NET_AUX_ACTOR_COUNT * 4 + 1 + MON_HUNTER_MAX + 3 + COOP_FIELD_SLOTS*7 + 2 + NET_VISIBLE_SPECIALS_MAX };
size_t NetWriteVisibleActors(uint8_t *bytes, size_t cap, const CoopWorldState *room, int observer);
int NetReadVisibleActors(const uint8_t *bytes,size_t len,CoopWorldState *room,uint32_t *lastTick);
#endif
