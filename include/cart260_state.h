/* CANITY P1 minecart state. No raw struct serialization; zero = old non-solid cart. */
#ifndef CANITY_CART260_STATE_H
#define CANITY_CART260_STATE_H
#include "common.h"
#define CART260_SAVE_WORDS 16
#define CART260_HALF_WIDTH .31f
#define CART260_HALF_LENGTH .46f
enum { CART260_LEGACY, CART260_PARKED, CART260_PREPARING, CART260_ROLLING };
typedef struct {
    float ax,ay,length,remaining,prep,shove,wheel;
    int sign,mode,cargoSlot,variant;
    unsigned trip,hitMask,glued;
} EnvCart260State;
/* The shipping crate is a rigid child socket whether or not it contains a
   normal loot-container. Prop, lid, straps and the optional loot slot share
   this actual moving attachment; no free quest supplies are generated. */
#define CART260_CARGO_MOUNT_Z .445f
static inline int Cart260CargoSocket(const EnvCart260State *c,float bodyX,float bodyY,float *x,float *y,float *z){
    if(!c||!c->mode||c->variant!=1)return 0;
    if(x)*x=bodyX;
    if(y)*y=bodyY;
    if(z)*z=CART260_CARGO_MOUNT_Z;
    return 1;
}
static inline unsigned Cart260FloatBits(float f){uint32_t u;memcpy(&u,&f,4);return u;}
static inline float Cart260BitsFloat(unsigned n){uint32_t u=n;float f;memcpy(&f,&u,4);return f;}
static inline int Cart260Valid(const EnvCart260State *c){
    if(!c || c->mode<0 || c->mode>3)return 0;
    if(!c->mode)return 1;
    return isfinite(c->ax)&&isfinite(c->ay)&&c->ax>=1&&c->ay>=1&&c->ax<35&&c->ay<35&&
      isfinite(c->length)&&c->length>=3&&c->length<=5&&isfinite(c->remaining)&&
      c->remaining>=0&&c->remaining<=c->length+.001f&&isfinite(c->prep)&&c->prep>=0&&c->prep<=.181f&&
      isfinite(c->shove)&&c->shove>=0&&c->shove<=3.01f&&isfinite(c->wheel)&&fabsf(c->wheel)<=8&&
      (c->sign==-1||c->sign==1)&&c->cargoSlot>=-1&&c->cargoSlot<64&&
      c->variant>=0&&c->variant<=2&&c->hitMask<=511u&&c->glued<=1;
}
/* Validate the shared pose too: the renderer and the solver must agree
   that the chassis really belongs to this cardinal rail. */
static inline int Cart260PoseValid(const EnvCart260State *c,float x,float y,float dx,float dy){
    if(!Cart260Valid(c))return 0;
    if(!c->mode)return 1;
    if(!isfinite(x)||!isfinite(y)||!isfinite(dx)||!isfinite(dy)||
       !((fabsf(dx)==1.f&&dy==0)||(fabsf(dy)==1.f&&dx==0)))return 0;
    float endX=c->ax+dx*c->length,endY=c->ay+dy*c->length;
    float t=(x-c->ax)*dx+(y-c->ay)*dy,n=(x-c->ax)*dy-(y-c->ay)*dx;
    return endX>=1&&endY>=1&&endX<35&&endY<35&&fabsf(n)<=.008f&&
       t>=-.008f&&t<=c->length+.008f&&fabsf(c->wheel-t)<=.012f&&
       (c->mode!=CART260_ROLLING||c->remaining<=(c->sign>0?c->length-t:t)+.012f);
}
static inline int Cart260Encode(const EnvCart260State *c,unsigned w[CART260_SAVE_WORDS]){
    if(!w||!Cart260Valid(c))return 0;
    memset(w,0,CART260_SAVE_WORDS*sizeof *w);if(!c->mode)return 1;
    w[0]=c->mode;w[1]=Cart260FloatBits(c->ax);w[2]=Cart260FloatBits(c->ay);
    w[3]=Cart260FloatBits(c->length);w[4]=Cart260FloatBits(c->remaining);
    w[5]=Cart260FloatBits(c->prep);w[6]=Cart260FloatBits(c->shove);
    w[7]=Cart260FloatBits(c->wheel);w[8]=(c->sign>0);w[9]=(unsigned)(c->cargoSlot+1);
    w[10]=c->variant;w[11]=c->trip;w[12]=c->hitMask;w[13]=c->glued;return 1;
}
static inline int Cart260Decode(EnvCart260State *out,const unsigned w[CART260_SAVE_WORDS]){
    EnvCart260State c={0};
    if(!out||!w||w[0]>3||w[8]>1||w[9]>64||w[10]>2||w[14]||w[15])return 0;
    if(!w[0]){for(int i=1;i<16;i++)if(w[i])return 0;*out=c;return 1;}
    c.mode=(int)w[0];c.ax=Cart260BitsFloat(w[1]);c.ay=Cart260BitsFloat(w[2]);
    c.length=Cart260BitsFloat(w[3]);c.remaining=Cart260BitsFloat(w[4]);
    c.prep=Cart260BitsFloat(w[5]);c.shove=Cart260BitsFloat(w[6]);c.wheel=Cart260BitsFloat(w[7]);
    c.sign=w[8]?1:-1;c.cargoSlot=(int)w[9]-1;c.variant=(int)w[10];
    c.trip=w[11];c.hitMask=w[12];c.glued=w[13];if(!Cart260Valid(&c))return 0;
    *out=c;return 1;
}
#endif
