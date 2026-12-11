/* Native D3D11 wall compute preview. Renderer ? platform, same-frame only.
   No save/wire/network ABI; field positions intentionally match HLSL uint[12]. */
#ifndef CANITY_WALL_COMBINE_H
#define CANITY_WALL_COMBINE_H
#include "common.h"

enum { WALL_COMBINE_EDGE=128, WALL_COMBINE_MIPS=5, WALL_COMBINE_ARCH=7 };
enum { WALL_COMBINE_VALID=1, WALL_COMBINE_ARCHITECTURE=2, WALL_COMBINE_BLOOD=4,
       WALL_COMBINE_DEFERRED=8, WALL_COMBINE_MIN_DEFERRED=64 };
enum { PLAT_GPU_WALL_OFF=0, PLAT_GPU_WALL_PENDING=1,
       PLAT_GPU_WALL_ACTIVE=2, PLAT_GPU_WALL_FALLBACK=3 };
enum { PLAT_GPU_WALL_DISP_NONE=0, PLAT_GPU_WALL_DISP_VERIFY=1,
       PLAT_GPU_WALL_DISP_FAST=2, PLAT_GPU_WALL_DISP_REPLAY=3, PLAT_GPU_WALL_DISP_VOLUME=4 };

typedef struct {
    uint16_t top,end;                 /* y in [top,end) */
    int16_t aoTop,aoBot;               /* original unclipped anchors */
    uint16_t texX,mat;                 /* 0 = normal mip atlas; 1..7 = architecture wall */
    uint16_t mip,k8;                   /* already gamma/shade-table adjusted */
    int16_t addR,addG,addB;
    uint16_t eventFog;
    uint32_t texPosBits,stepBits,depthBits;  /* original IEEE binary32 bits */
    uint16_t flags,reserved;
    uint32_t reserved0,reserved1;
} WallCombineColumn;

/* MinGW C99 support: static ABI checks without C11 _Static_assert. */
typedef char WallCombineSize48[(sizeof(WallCombineColumn)==48 && sizeof(float)==4)?1:-1];
typedef char WallCombineLayoutCheck[
    (offsetof(WallCombineColumn,aoTop)==4 && offsetof(WallCombineColumn,texX)==8 &&
     offsetof(WallCombineColumn,mip)==12 && offsetof(WallCombineColumn,addR)==16 &&
     offsetof(WallCombineColumn,addB)==20 && offsetof(WallCombineColumn,eventFog)==22 &&
     offsetof(WallCombineColumn,texPosBits)==24 && offsetof(WallCombineColumn,flags)==36 &&
     offsetof(WallCombineColumn,reserved0)==40)?1:-1];

typedef struct {
    const uint32_t *mip[WALL_COMBINE_MIPS]; /* each dense row-major (128>>level)^2 */
    const uint32_t *arch[WALL_COMBINE_ARCH];/* each dense row-major 128^2 */
    const int8_t *bump;                    /* signed, full 128^2 */
    const int32_t *vertical;                /* exact native 64-element light lookup */
    uint32_t generation;
} WallCombineAtlas;

#ifndef CANITY_WEB
int PlatGpuWallWanted(void);
int PlatGpuWallCanSkip(uint32_t generation,int width,int height);
void PlatGpuWallReportReplay(unsigned columns,double millis);
int PlatGpuWallDisposition(void);
/* Submit borrows pointers for the duration of the call. Finish is called once
   in the same Render3D only after a successful Submit. Failure MUST leave
   all CPU pixels untouched. Success MUST populate EVERY valid wall span
   before returning, including DEFERRED spans with no CPU wall raster.
   On failure the caller renders only the deferred spans from these frozen
   descriptors, before any later CPU stage can read the image. */
int PlatGpuWallSubmit(const WallCombineColumn *columns,const WallCombineAtlas *atlas,
                     int width,int height);
int PlatGpuWallFinish(const WallCombineColumn *columns,unsigned int *cpuPixels,
                     int width,int height);
int PlatGpuWallRoute(void);
int PlatGpuWallPreviewEnabled(void);
void PlatGpuWallShutdown(void);
#endif
#endif
