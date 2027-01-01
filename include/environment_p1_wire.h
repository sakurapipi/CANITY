/* C99, little-endian scalar wire format. No pointer, host-struct padding,
   render cache or audio event is persisted. Legacy 140-word block is untouched. */
#ifndef CANITY_ENV_P1_WIRE_H
#define CANITY_ENV_P1_WIRE_H
#include "environment_256.h"
#include "save_format.h"
enum {
    P1_ENV_HEADER_BASE=11*4, P1_ENV_HEAD=P1_ENV_HEADER_BASE+4*MAX_SMOKE, P1_ENV_WORDS = 24 + CART260_SAVE_WORDS,
    P1_ENV_STRIDE=P1_ENV_WORDS*4, P1_ENV_MAX=P1_ENV_HEAD+ENV_WORLD_OBJ_MAX*P1_ENV_STRIDE
};
typedef struct { unsigned runLo,runHi,seed,floor,gen; } P1FloorKey;
static inline unsigned P1Get(const unsigned char *p) {
    return (unsigned)p[0]|((unsigned)p[1]<<8)|((unsigned)p[2]<<16)|((unsigned)p[3]<<24);
}
static inline void P1Put(unsigned char *p,unsigned v) {
    for(int i=0;i<4;i++)p[i]=(unsigned char)(v>>(8*i));
}
static inline int P1KeyEqual(P1FloorKey a,P1FloorKey b) {
    return a.runLo==b.runLo && a.runHi==b.runHi && a.seed==b.seed && a.floor==b.floor && a.gen==b.gen;
}
static inline int P1Finite(float f,float lo,float hi) {return isfinite(f) && f>=lo && f<=hi;}
static inline int P1InMap(float x,float y) {return P1Finite(x,1,MAP_WIDTH-1.0001f) && P1Finite(y,1,MAP_HEIGHT-1.0001f);}
static inline int P1ObjectValid(const EnvWorldObject *o) {
    const EnvP1State *s=&o->p1;
    unsigned stock=s->flags&P5_STOCK;
    if(stock){
        if(!(s->flags&P5_EPOCH)||stock==P5_STOCK||s->containerRef ||
           !P1Finite(s->auxTime,0,stock==P5_BATTERY?8:1) ||
           (stock==P5_STONE && s->auxTime!=0 && s->auxTime!=1))return 0;
        if(o->kind!=ENV_OBJ_MOVABLE_SHELF && o->kind!=ENV_OBJ_EMERGENCY_LOCKER &&
           o->kind!=ENV_OBJ_ACCESS_DOOR && !(o->kind==ENV_OBJ_BROKEN_GLASS&&stock==P5_STONE))return 0;
    }
    return (o->active==0||o->active==1) && (unsigned)o->kind<ENV_OBJ_COUNT &&
        s->stableId>=1 && s->stableId<=ENV_WORLD_OBJ_MAX && P1InMap(o->x,o->y) && P1InMap(s->originX,s->originY) &&
        P1Finite(o->dirX,-1.001f,1.001f) && P1Finite(o->dirY,-1.001f,1.001f) &&
        o->state>=0 && o->state<=31 && o->usesLeft>=0 && o->usesLeft<=255 &&
        P1Finite(o->timer,0,600) && P1Finite(o->cooldown,0,600) && P1Finite(o->sway,-2,2) &&
        s->variant>=0 && s->variant<256 && s->reward>=0 && s->reward<256 && s->choice>=0 && s->choice<256 &&
        s->containerRef>=0 && s->containerRef<=MAX_CONTAINERS &&
        ((s->pairX==0 && s->pairY==0) || P1InMap(s->pairX,s->pairY)) &&
        P1Finite(s->hold,0,600) && P1Finite(s->auxTime,0,600) &&
        (o->kind==ENV_OBJ_MINE_CART || o->cart.mode==0) && Cart260PoseValid(&o->cart,o->x,o->y,o->dirX,o->dirY) &&
        (o->cart.mode==0 || o->cart.cargoSlot<MAX_CONTAINERS);
}
/* Coordinates have already passed bounded finite validation in the decoder.
   Rolled-up maps may contain embedded fixtures, but their interaction points
   are always in a carved, open tile. Only base walls are consulted; do not
   reject a legit closed gate, broken prop or occupied shelf mouth. */
static inline int P1WorldValid(const EnvWorldObject *a,int n,const int map[MAP_HEIGHT][MAP_WIDTH],
                               int nc,int nh){
    int stocks=0,glass=0;
    if(nc<0 || nc>MAX_CONTAINERS || nh<0 || nh>6)return 0;
    for(int i=0;i<n;i++){
        const EnvWorldObject *o=a+i;const EnvP1State *s=&o->p1;
        if((s->flags&P5_STOCK)&&(++stocks>2 || (o->kind==ENV_OBJ_BROKEN_GLASS&&++glass>1)))return 0;
        if(n && ((s->flags^a[0].p1.flags)&P5_EPOCH))return 0;
        if(map[(int)o->y][(int)o->x] || map[(int)s->originY][(int)s->originX] ||
           ((s->pairX||s->pairY) && map[(int)s->pairY][(int)s->pairX]))return 0;
        int hideRef=(o->kind==ENV_OBJ_ACCESS_DOOR && s->variant==2);
        if(s->containerRef>(hideRef?nh:nc))return 0;
        if(o->kind==ENV_OBJ_MOVABLE_SHELF && s->choice &&
           ((s->reward==1 && s->choice>nc) || (s->reward==3 && s->choice>nh)))return 0;
        if(o->cart.mode){
            const EnvCart260State *c=&o->cart;if(c->cargoSlot>=nc)return 0;
            int n=(int)ceilf(c->length*2);
            for(int j=0;j<=n;j++){
                float t=c->length*j/n;
                if(map[(int)(c->ay+t*o->dirY)][(int)(c->ax+t*o->dirX)])return 0;
            }
        }
    }
    return 1;
}
static inline void P1Gather(unsigned *w,const EnvWorldObject *o) {
    const EnvP1State *s=&o->p1;
    w[0]=s->stableId;w[1]=o->active;w[2]=o->kind;w[3]=Cart260FloatBits(o->x);w[4]=Cart260FloatBits(o->y);
    w[5]=Cart260FloatBits(o->dirX);w[6]=Cart260FloatBits(o->dirY);w[7]=o->state;
    w[8]=Cart260FloatBits(o->timer);w[9]=Cart260FloatBits(o->cooldown);w[10]=o->usesLeft;w[11]=Cart260FloatBits(o->sway);
    w[12]=s->variant;w[13]=s->reward;w[14]=s->choice;w[15]=s->containerRef;
    w[16]=Cart260FloatBits(s->originX);w[17]=Cart260FloatBits(s->originY);
    w[18]=Cart260FloatBits(s->pairX);w[19]=Cart260FloatBits(s->pairY);
    w[20]=Cart260FloatBits(s->hold);w[21]=Cart260FloatBits(s->auxTime);w[22]=s->flags;w[23]=0;
}
static inline int P1Scatter(EnvWorldObject *o,const unsigned *w) {
    *o=(EnvWorldObject){0};EnvP1State *s=&o->p1;
    s->stableId=w[0];o->active=(int)w[1];o->kind=(EnvObjectKind)w[2];o->x=Cart260BitsFloat(w[3]);o->y=Cart260BitsFloat(w[4]);
    o->dirX=Cart260BitsFloat(w[5]);o->dirY=Cart260BitsFloat(w[6]);o->state=(int)w[7];
    o->timer=Cart260BitsFloat(w[8]);o->cooldown=Cart260BitsFloat(w[9]);o->usesLeft=(int)w[10];o->sway=Cart260BitsFloat(w[11]);
    s->variant=(int)w[12];s->reward=(int)w[13];s->choice=(int)w[14];s->containerRef=(int)w[15];
    s->originX=Cart260BitsFloat(w[16]);s->originY=Cart260BitsFloat(w[17]);s->pairX=Cart260BitsFloat(w[18]);s->pairY=Cart260BitsFloat(w[19]);
    s->hold=Cart260BitsFloat(w[20]);s->auxTime=Cart260BitsFloat(w[21]);s->flags=w[22];
    return w[23]==0 && Cart260Decode(&o->cart,w+24) && P1ObjectValid(o);
}
static inline int P1Encode(unsigned char *out,int cap,P1FloorKey key,const EnvWorldObject *obj,int n) {
    if(!out || n<0 || n>ENV_WORLD_OBJ_MAX || (n&&!obj))return 0;
    int len=P1_ENV_HEAD+n*P1_ENV_STRIDE;if(len>cap || !key.floor || key.floor>100000)return 0;
    memset(out+P1_ENV_HEADER_BASE,0,MAX_SMOKE*4);
    unsigned h[11]={0x31455043u,2,(unsigned)len,(unsigned)n,P1_ENV_STRIDE,key.runLo,key.runHi,key.seed,key.floor,key.gen,0};
    unsigned seen=0;
    for(int i=0;i<n;i++){
        unsigned w[P1_ENV_WORDS];const EnvWorldObject *o=&obj[i];
        if(!P1ObjectValid(o))return 0;
        unsigned bit=1u<<(o->p1.stableId-1);if(seen&bit)return 0;seen|=bit;
        P1Gather(w,o);if(!Cart260Encode(&o->cart,w+24))return 0;
        for(int j=0;j<P1_ENV_WORDS;j++)P1Put(out+P1_ENV_HEAD+i*P1_ENV_STRIDE+j*4,w[j]);
    }
    h[10]=SaveFnv1a(out+P1_ENV_HEADER_BASE,len-P1_ENV_HEADER_BASE);
    for(int j=0;j<11;j++)P1Put(out+j*4,h[j]);
    return len;
}
/* Decode to a temporary caller-owned array; validation-only callers pass NULL.
   No side effects on simulation/awards until caller commits the entire result. */
static inline int P1Decode(const void *b,size_t n,P1FloorKey *key,EnvWorldObject *staged,int *count) {
    const unsigned char *p=(const unsigned char *)b;
    if(!p || n<P1_ENV_HEAD || n>P1_ENV_MAX || P1Get(p)!=0x31455043u || P1Get(p+4)!=2 ||
       P1Get(p+8)!=n || P1Get(p+16)!=P1_ENV_STRIDE)return 0;
    for(int i=0;i<MAX_SMOKE;i++)if(!P1Finite(Cart260BitsFloat(P1Get(p+P1_ENV_HEADER_BASE+4*i)),0,2))return 0;
    unsigned rows=P1Get(p+12);
    if(rows>ENV_WORLD_OBJ_MAX || n!=P1_ENV_HEAD+rows*P1_ENV_STRIDE ||
       P1Get(p+40)!=SaveFnv1a(p+P1_ENV_HEADER_BASE,(int)(n-P1_ENV_HEADER_BASE)))return 0;
    P1FloorKey k={P1Get(p+20),P1Get(p+24),P1Get(p+28),P1Get(p+32),P1Get(p+36)};
    if(!k.floor||k.floor>100000)return 0;
    unsigned seen=0;
    for(unsigned i=0;i<rows;i++){
        unsigned w[P1_ENV_WORDS];EnvWorldObject obj;
        for(int j=0;j<P1_ENV_WORDS;j++)w[j]=P1Get(p+P1_ENV_HEAD+i*P1_ENV_STRIDE+j*4);
        if(!P1Scatter(&obj,w))return 0;
        unsigned bit=1u<<(obj.p1.stableId-1);if(seen&bit)return 0;seen|=bit;
        if(staged)staged[i]=obj;
    }
    if(key)*key=k;
    if(count)*count=(int)rows;
    return 1;
}
#endif
