#include <io.h>
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
#include "network/peer_bridge.h"
/* Local-listen-host resume only. Save an immutable floor boundary, never combine
 * a mid-floor wallet with newly regenerated full loot. No single-player/online files. */
#include "network/coop_lan_floor_save.h"
#define CANITY_WINDOWS_HEADERS_ONLY
#include "common.h"
#undef CANITY_WINDOWS_HEADERS_ONLY
#define FLOOR_MAGIC 0x3246534cu
static int path(char*out,size_t n,const char*name){
    const char*dir=getenv("CANITY_DATA_DIR");int len=snprintf(out,n,"%s\\%s",dir&&dir[0]?dir:".",name);return len>0&&(size_t)len<n;
}
static unsigned check(const CoopLanFloorSave*r) {
    const unsigned char *b=(const unsigned char*)r;uint32_t h=2166136261u;
    for(size_t i=offsetof(CoopLanFloorSave,port);i<sizeof(*r);i++)h=(h^b[i])*16777619u;
    return h; /* Accidental corruption guard, not authentication. */
}
static int readFrom(const char *full,CoopLanFloorSave*out){
    FILE*f=fopen(full,"rb");if(!f)return 0;
    int ok=fread(out,1,sizeof(*out),f)==sizeof(*out)&&fgetc(f)==EOF;fclose(f);
    if(!ok||out->magic!=FLOOR_MAGIC||out->version!=2||out->size!=sizeof(*out)||
       out->content!=NetContentVersionHash()||out->checksum!=check(out))return 0;
    const CoopWorldState*w=&out->world;
    if(!w->active||out->localPid!=0||(!FriendMode()&&!out->port)||w->roster.maxPlayers<2||w->roster.maxPlayers>4||
       w->playerCount<2||w->playerCount>4||!w->matchId||w->floor<1||w->floor!=out->descriptor.floor||
       w->matchId!=out->descriptor.matchId||out->descriptor.contentVer!=out->content||
       w->txCount<0||w->txCount>COOP_MAX_TX_LOG||w->soundCount<0||w->soundCount>COOP_MAX_SOUNDS||
       !w->players[0].active||w->players[0].seat!=COOP_SEAT_CONNECTED)return 0;
    for(int i=0;i<COOP_MAX_PLAYERS;i++)if(w->players[i].active && i!=0&&
        w->players[i].seat==COOP_SEAT_CONNECTED&&!out->tokenLo[i]&&!out->tokenHi[i])return 0;
    out->roomName[sizeof(out->roomName)-1]=0;return 1;
}
static int nameOf(char *out,const char *suffix){
    char leaf[120];
    snprintf(leaf,sizeof leaf,"coop_%s_floor_start_v2.%s",FriendMode()?"friends":"lan",suffix);
    return path(out,600,leaf);
}
static int atomicData(const char *file,const void *data,size_t size){
    char tmp[624];snprintf(tmp,sizeof tmp,"%s.tmp",file);
    FILE *f=fopen(tmp,"wb");if(!f)return 0;
    int ok=fwrite(data,1,size,f)==size && fflush(f)==0 && _commit(_fileno(f))==0;
    if(fclose(f)||!ok||!MoveFileExA(tmp,file,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
        DeleteFileA(tmp);return 0;
    }
    return 1;
}
int CoopLanFloorRead(CoopLanFloorSave*out){
    char main[600],backup[600];
    if(!out||!nameOf(main,"dat")||!nameOf(backup,"prev"))return 0;
    if(readFrom(main,out))return 1;
    if(readFrom(backup,out))return 2;
    return 0;
}
int CoopLanFloorWrite(const CoopLanFloorSave*src){
    char main[600],backup[600];
    if(!src||!nameOf(main,"dat")||!nameOf(backup,"prev"))return 0;
    CoopLanFloorSave *r=malloc(sizeof *r);if(!r)return 0;
    int prior=readFrom(main,r);
    if(prior && !atomicData(backup,r,sizeof *r)){free(r);return 0;}
    *r=*src;r->magic=FLOOR_MAGIC;r->version=2;r->size=sizeof *r;
    r->content=NetContentVersionHash();r->checksum=check(r);
    int ok=atomicData(main,r,sizeof *r);
    if(ok&&!prior)atomicData(backup,r,sizeof *r);
    free(r);return ok;
}
static int retire(const char *suffix){
    char file[600];if(!nameOf(file,suffix))return 0;
    return DeleteFileA(file)||GetLastError()==ERROR_FILE_NOT_FOUND;
}
int CoopLanFloorConsume(void){return retire("prev")&&retire("dat");}

/* An absolute balance, not a credit delta. Retry after interruption is idempotent. */
typedef struct{unsigned marker,match,before,after,guard;} Receipt;
static unsigned guard(Receipt r){return r.match^(r.before*16777619u)^r.after^r.marker;}
int CoopSaveBalanceIntent(unsigned match,int before,int after,int refund){
    char file[600];if(before<0||after<0||!nameOf(file,"receipt"))return 0;
    Receipt r={refund?0x52454644u:0x50414944u,match,(unsigned)before,(unsigned)after,0};
    r.guard=guard(r);return atomicData(file,&r,sizeof r);
}
int CoopClearIntent(void){return retire("receipt");}
int CoopRecoverIntent(int hasFloor,int balance,int *target){
    char file[600];if(!nameOf(file,"receipt"))return -1;
    FILE *f=fopen(file,"rb");if(!f)return errno==ENOENT?0:-1;
    Receipt r;int ok=fread(&r,1,sizeof r,f)==sizeof r;fclose(f);
    if(!ok||r.guard!=guard(r)||r.after>INT_MAX||
       (r.marker!=0x52454644u&&r.marker!=0x50414944u))return -1;
    if(r.marker==0x52454644u&&hasFloor)return 0;
    if((unsigned)balance!=r.before && (unsigned)balance!=r.after)return -1;
    *target=(int)r.after;return r.marker==0x52454644u?1:2;
}
