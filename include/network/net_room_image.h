/* Local, process-only world isolation; NOT a wire, disk or user-save format. */
#ifndef CANITY_NET_ROOM_IMAGE_H
#define CANITY_NET_ROOM_IMAGE_H
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
typedef void (*RoomImageVisitor)(void *context,void *address,size_t length);
typedef struct { unsigned char *bytes; } RoomImage;
int RoomImageCapture(RoomImage *image);
int RoomImageRestore(const RoomImage *image);
void RoomImageRelease(RoomImage *image);
size_t RoomImageSize(void);
#endif
