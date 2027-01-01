/* Passive same-version correction. Only environmental tiles/theme travel.
   Containers, their contents, hiding spots, enemies and personal data never do. */
#include "network/net_public_layout.h"
#include "coop/coop_sim.h"
#include "state.h"
#include "room_theme.h"
#include "world_api.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
typedef char LayoutFitsPacket[(NET_LAYOUT_BYTES+NET_HEADER_SIZE+16<=NET_MAX_PACKET_SIZE)?1:-1];
static void w32(uint8_t*b,uint32_t v){for(int i=0;i<4;i++)b[i]=(uint8_t)(v>>(8*i));}
static uint32_t r32(const uint8_t*b){return (uint32_t)b[0]|((uint32_t)b[1]<<8)|((uint32_t)b[2]<<16)|((uint32_t)b[3]<<24);}
void NetCapturePublicLayout(NetPublicLayout *out,const NetFloorSync *fs){
    if(!out)return;
    out->len=0;
    if(!fs||roomTheme.theme<0||roomTheme.theme>=THEME_COUNT)return;
    uint8_t *b=out->bytes;
    w32(b,fs->matchId);w32(b+4,(uint32_t)fs->floor);w32(b+8,fs->seed);w32(b+12,(uint32_t)roomTheme.theme);
    for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++){
        int tile=worldMap[y][x];if(tile<0 || tile>255)return;
        b[16+y*MAP_WIDTH+x]=(uint8_t)tile;
    }
    out->len=NET_LAYOUT_BYTES;
}
int NetApplyPublicLayout(const uint8_t *b,size_t len,const NetFloorSync *expected,NetMapVerify *v){
    if(!b||!expected||!v||len<12||expected->contentVer!=NetContentVersionHash()||
       r32(b)!=expected->matchId||r32(b+4)!=(uint32_t)expected->floor||r32(b+8)!=expected->seed)return 0;
    memset(v,0,sizeof *v);v->matchId=expected->matchId;v->floor=expected->floor;v->contentVer=NetContentVersionHash();
    if(len!=NET_LAYOUT_BYTES ||r32(b+12)>=THEME_COUNT)return -1;
    NetFloorDigest d;NetComputeCurrentFloorDigest(&d);
    if(d.propsDigest!=expected->digest.propsDigest || d.interactDigest!=expected->digest.interactDigest){
        /* Regenerate local private/interactable structures once. Never accept a host's unobserved loot. */
        if(!CoopSimSetupFloor(v->floor,v->floor==1?(expected->seed^0x101u):expected->seed))return -1;
    }
    int old[MAP_HEIGHT][MAP_WIDTH];int oldTheme=roomTheme.theme;memcpy(old,worldMap,sizeof old);
    roomTheme.theme=(int)r32(b+12);
    for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++)worldMap[y][x]=b[16+y*MAP_WIDTH+x];
    NetComputeCurrentFloorDigest(&v->digest);
    v->ok=(uint8_t)NetFloorDigestEqual(&v->digest,&expected->digest);
    if(!v->ok){memcpy(worldMap,old,sizeof old);roomTheme.theme=oldTheme;return -1;}
    return 1;
}
