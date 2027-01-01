/* Enumerate process-local blocks once; copy only the active room per tick batch.
 * The authoritative CoopWorldState has its own strongly typed swap. No packet
 * data is ever used as an image or address. Profiles, handles and global
 * account/directory state do not participate. */
#ifdef _WIN32
#include "network/net_room_image.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
/* Add a module here whenever authoritative gameplay gains file-local room state. */
#define ROOM_STATE_MODULES(X) \
    X(loop_world) X(cell_meta) X(map_rooms) X(hatch) \
    X(spatial_anchor) X(environment_256) X(airlock) X(circuit257) \
    X(entity) X(collector) X(scavenger) X(warden) \
    X(spider) X(vertical258) X(sound_event) X(sound_propagation) \
    X(rng) X(loop_rng) X(config_256) \
    X(coop_state) X(coop_sim) X(character_runtime) X(environment_effects_p1) \
    X(event_runtime) X(monster_evolution) X(predatory_256) X(threat_tier) \
    X(tool_catalog) X(money) X(room_theme) X(coop_comms_voice) \
    X(loop_items) X(suspicion) X(airlock_services) X(tactical_256) \
    X(game)
#define DECLARE(n) extern void RoomFields_##n(RoomImageVisitor,void *);
ROOM_STATE_MODULES(DECLARE)
#undef DECLARE
typedef struct {void *address;size_t bytes,offset;} RoomField;
static RoomField fields[512];
static size_t used,bytes;static int invalid;
static void Register(void *ctx,void *address,size_t length) {
    (void)ctx;
    if(!address||!length||used>=sizeof(fields)/sizeof(fields[0]) || length>(size_t)-1-bytes){invalid=1;return;}
    fields[used++]=(RoomField){address,length,bytes};bytes+=length;
}
static void Layout(void) {
    if(used||invalid)return;
#define COLLECT(n) RoomFields_##n(Register,NULL);
    ROOM_STATE_MODULES(COLLECT)
#undef COLLECT
}
size_t RoomImageSize(void){Layout();return invalid?0:bytes;}
int RoomImageCapture(RoomImage *im){
    if(!im || !RoomImageSize()) return 0;
    if(!im->bytes && !(im->bytes=(unsigned char *)malloc(bytes)))return 0;
    for(size_t i=0;i<used;i++)memcpy(im->bytes+fields[i].offset,fields[i].address,fields[i].bytes);
    return 1;
}
int RoomImageRestore(const RoomImage *im){
    if(!im||!im->bytes||!RoomImageSize())return 0;
    for(size_t i=0;i<used;i++)memcpy(fields[i].address,im->bytes+fields[i].offset,fields[i].bytes);
    return 1;
}
void RoomImageRelease(RoomImage *im){if(im){free(im->bytes);im->bytes=NULL;}}
#endif
