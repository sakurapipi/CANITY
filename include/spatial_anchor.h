/*
 * CANITY 2.56 RC1 -- unified floor spatial anchors.
 *
 * Gives every gameplay object on the floor (containers, hide spots, breaker,
 * exit, theme landmark) a deterministic identity, mount height tier, support
 * classification and reachability flag computed from the live map topology.
 */
#ifndef CANITY_SPATIAL_ANCHOR_H
#define CANITY_SPATIAL_ANCHOR_H

#include "common.h"

enum SpatialAnchorKind {
    ANCHOR_CONTAINER  = 1,
    ANCHOR_HIDESPOT   = 2,
    ANCHOR_BREAKER    = 3,
    ANCHOR_EXIT       = 4,
    ANCHOR_THEME_CORE = 5
};

enum SpatialMountLayer {
    MOUNT_FLOOR      = 0, /* 0.00-0.20 m */
    MOUNT_LOW_SHELF  = 1, /* 0.35-0.65 m */
    MOUNT_BENCH      = 2, /* 0.75-0.95 m */
    MOUNT_MID_SHELF  = 3, /* 0.90-1.30 m */
    MOUNT_WALL_INSET = 4, /* 1.00-1.50 m */
    MOUNT_HIGH_SHELF = 5  /* 1.40-1.65 m */
};

enum SpatialSupportKind {
    SUPPORT_STANDALONE = 0,
    SUPPORT_WALL_INSET = 1,
    SUPPORT_FURNITURE  = 2
};

#define SPATIAL_ANCHOR_MAX (MAX_CONTAINERS + HIDESPOT_MAX + 4)

typedef struct {
    unsigned int uid;
    int kind;
    int slotIndex;
    int cellX;
    int cellY;
    int mountLayer;
    int supportKind;
    int reachable;
    float x;
    float y;
    float heightM;
    float yawDeg;
    int recess;              /* real one-ended wall alcove, not a drawn label */
    int flushVault; /* shallow strongbox mounted to an existing room wall */
    float approachX, approachY; /* front-side accessible floor point */
} SpatialAnchor;

/* These are sentinels in the UNUSED lockCode of an unlocked ordinary box.
   Old codes are <=4095. Do not change Container's frozen save layout. */
enum { CABINET_TOP_UNSEARCHED=0x5210, CABINET_TOP_SEARCHED=0x5211, CABINET_UPPER_ONLY=0x5212 };
static inline int SpatialCabinetTiers(const Container *c){
    return c && !c->locked && !c->mimicShell && !c->mimicHost &&
          (c->lockCode==CABINET_TOP_UNSEARCHED || c->lockCode==CABINET_TOP_SEARCHED || c->lockCode==CABINET_UPPER_ONLY);
}
int SpatialVaultFaceBlocks(float x,float y);
int SpatialSolidRecessCell(int x,int y);
void SpatialAnchorReset(void);
void SpatialAnchorRebuildForFloor(int floorSeed, int level);
void SpatialLayoutPlaceAlcoves(void); /* generation only, never on Continue */
/* Dense layout uses the same 3-wall/one-mouth contract, with no room or
 * mandatory-path wall removals. Candidate does not mutate the map.
 * direction is 0=+X, 1=+Y, 2=-X, 3=-Y, facing the open approach. */
int SpatialLayoutDensePocket(int cx,int cy,int direction,int allowCarve,
                             float* x,float* y,float* approachX,float* approachY);
int SpatialLayoutCommitPocket(float x,float y); /* generation only */
void SpatialLayoutApplyEndlessAnomalies(void); /* before placing resources */
int SpatialAlcoveGeometryAt(float x, float y, float* faceX, float* faceY,
                            float* approachX, float* approachY);
int  SpatialAnchorCount(void);
const SpatialAnchor* SpatialAnchorAt(int index);
const SpatialAnchor* SpatialAnchorFind(int kind, int slotIndex);
int  SpatialAnchorAllRequiredReachable(void);
int  SpatialAnchorCanInteract(float px, float py, const SpatialAnchor* anchor);

#endif /* CANITY_SPATIAL_ANCHOR_H */
