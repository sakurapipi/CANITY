#ifndef CANITY_NET_ACTION_STREAM_H
#define CANITY_NET_ACTION_STREAM_H
#include "coop/coop_types.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY

/* Server-owned epoch, per-seat/floor, reliable button TRANSITIONS layered over
 * lossy motion. The application ACK is for consumption, not datagram arrival. */
enum { NET_MSG_ACTION_BATCH=55, NET_MSG_ACTION_ACK=56, NET_OMSG_ACTION_BATCH=158,
       NET_OMSG_ACTION_ACK=159, NET_ACTION_CAP=64, NET_ACTION_SEND=12,
       NET_ACTION_MAX_BYTES=17+4*NET_ACTION_SEND };
#define NET_ACTION_MASK (COOP_BTN_FLASH|COOP_BTN_INTERACT|COOP_BTN_HIDE|COOP_BTN_WRENCH|COOP_BTN_REVIVE|COOP_BTN_DRAG|COOP_BTN_SEAL_SHORT|COOP_BTN_SEAL_LONG|COOP_BTN_EXTRACT|COOP_BTN_CONFIRM_ADVANCE|COOP_BTN_RECALL_ACTION|COOP_BTN_EMERG_AGREE|COOP_BTN_ECHO_OPT_IN)
typedef struct { uint32_t match,floor,epoch,acked,next,held,lastSendMs; uint32_t buttons[NET_ACTION_CAP]; } NetActionTx;
typedef struct { uint32_t match,floor,epoch,consumed,held,offeredMs,offeredAck; int enabled;
                 uint32_t buttons[NET_ACTION_CAP],tags[NET_ACTION_CAP]; } NetActionRx;
void NetActionResetRx(NetActionRx *r,uint32_t match,uint32_t floor);
size_t NetActionOffer(NetActionRx *r,uint32_t match,uint32_t floor,uint32_t now,uint8_t *ack,size_t cap);
int NetActionAck(NetActionTx *t,uint32_t match,uint32_t floor,const uint8_t *ack,size_t n);
size_t NetActionSample(NetActionTx *t,CoopInputFrame *wire,uint32_t match,uint32_t floor,uint32_t now,uint8_t*out,size_t cap);
int NetActionReceive(NetActionRx*r,const uint8_t*body,size_t len);
void NetActionStep(NetActionRx*r,CoopInputFrame*authoritative);
#endif
