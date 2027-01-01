#include "network/net_action_stream.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
static void W(uint8_t*b,uint32_t v){for(int i=0;i<4;i++)b[i]=(uint8_t)(v>>(8*i));}
static uint32_t R(const uint8_t*b){return b[0]|((uint32_t)b[1]<<8)|((uint32_t)b[2]<<16)|((uint32_t)b[3]<<24);}
static void Scope(uint8_t*b,uint32_t m,uint32_t f,uint32_t e){W(b,m);W(b+4,f);W(b+8,e);}
void NetActionResetRx(NetActionRx*r,uint32_t m,uint32_t f){
    uint32_t next=r->epoch+1;memset(r,0,sizeof(*r));r->epoch=next?next:1;r->match=m;r->floor=f;
}
size_t NetActionOffer(NetActionRx*r,uint32_t m,uint32_t f,uint32_t now,uint8_t*b,size_t cap){
    if(!m||!f||cap<16)return 0;
    if(r->match!=m||r->floor!=f)NetActionResetRx(r,m,f);
    if(r->offeredMs&&r->offeredAck==r->consumed&&now-r->offeredMs<250u)return 0;
    Scope(b,m,f,r->epoch);W(b+12,r->consumed);
    r->offeredMs=now;r->offeredAck=r->consumed;return 16;
}
int NetActionAck(NetActionTx*t,uint32_t m,uint32_t f,const uint8_t*b,size_t n){
    if(n!=16||R(b)!=m||R(b+4)!=f||!R(b+8))return 0;
    uint32_t epoch=R(b+8),ack=R(b+12);
    if(t->match!=m||t->floor!=f||t->epoch!=epoch){
        if(t->match==m&&t->floor==f&&t->epoch&&(int32_t)(epoch-t->epoch)<0)return 0;
        memset(t,0,sizeof(*t));t->epoch=epoch;t->match=m;t->floor=f;t->acked=t->next=ack;
        t->held=~0u; /* nominate the initial state even if all buttons are up */
    }else if((int32_t)(ack-t->acked)>0 && (int32_t)(t->next-ack)>=0){
        t->acked=ack;t->lastSendMs=0;
    }
    return 1;
}
size_t NetActionSample(NetActionTx*t,CoopInputFrame*f,uint32_t m,uint32_t floor,uint32_t now,uint8_t*b,size_t cap){
    if(!t->epoch||t->match!=m||t->floor!=floor||cap<NET_ACTION_MAX_BYTES)return 0;
    uint32_t state=f->focusLost?0:(f->buttons&NET_ACTION_MASK);
    f->buttons&=~NET_ACTION_MASK;
    int changed=state!=t->held;
    if(changed && t->next-t->acked<NET_ACTION_CAP){
        t->held=state;t->next++;t->buttons[t->next%NET_ACTION_CAP]=state;
    }
    if(t->acked==t->next||(!changed&&t->lastSendMs&&now-t->lastSendMs<55u))return 0;
    uint32_t count=t->next-t->acked;if(count>NET_ACTION_SEND)count=NET_ACTION_SEND;
    Scope(b,m,floor,t->epoch);W(b+12,t->acked+1u);b[16]=(uint8_t)count;
    for(uint32_t i=0;i<count;i++)W(b+17+4*i,t->buttons[(t->acked+1+i)%NET_ACTION_CAP]);
    t->lastSendMs=now;return 17+count*4;
}
int NetActionReceive(NetActionRx*r,const uint8_t*b,size_t n){
    if(n<21||!r->epoch||R(b)!=r->match||R(b+4)!=r->floor||R(b+8)!=r->epoch)return 0;
    uint32_t first=R(b+12),count=b[16];if(!count||count>NET_ACTION_SEND||n!=17+count*4)return 0;
    for(uint32_t i=0;i<count;i++){
        uint32_t id=first+i,delta=id-r->consumed;
        if(delta<1||delta>NET_ACTION_CAP)continue;
        r->tags[id%NET_ACTION_CAP]=id;r->buttons[id%NET_ACTION_CAP]=R(b+17+4*i)&NET_ACTION_MASK;
    }
    r->enabled=1;return 1;
}
void NetActionStep(NetActionRx*r,CoopInputFrame*f){
    if(!r->enabled)return;
    if(f->focusLost){
        /* Retire old input generations; queued presses from before a focus loss or
         * interrupted stream must not trigger an action upon resume. */
        NetActionResetRx(r,r->match,r->floor);
        return;
    }
    uint32_t id=r->consumed+1u,slot=id%NET_ACTION_CAP;
    if(r->tags[slot]==id){r->tags[slot]=0;r->held=r->buttons[slot];r->consumed=id;}
    f->buttons=(f->buttons&~NET_ACTION_MASK)|r->held;
}
