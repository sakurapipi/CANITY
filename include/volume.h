#ifndef CANITY_VOLUME_H
#define CANITY_VOLUME_H
#include "common.h"
/* World: XY map coordinates, Z vertical. Mesh color is 0x00RRGGBB.
   Surface 0..20 is a 128px theme tile. 21 solid, 22 emissive, 23 wet.
   Hand vertices are camera-relative, drawn in a separate depth range. */
typedef struct { float x,y,z; } VolPoint;
typedef struct { VolPoint p; float u,v; uint32_t rgb,mat; } VolVertex;
typedef struct {
    float eye[4], lens[4], tone[4], haze[4], light[4][4], smoke[4][4];
} VolView;
typedef char VolLayout[(sizeof(VolVertex)==28 && sizeof(VolView)==192)?1:-1];
enum { VOL_SOLID=21,VOL_LAMP=22,VOL_WET=23,VOL_HAND=24,VOL_HAND_LIT=25,VOL_DARK=26,VOL_FLESH=27 };
int PlatVolumeDraw(const VolVertex *vertices,int n,const VolView *camera,const unsigned *atlas,
                   uint32_t gen,unsigned *dst,int w,int h);
#endif
