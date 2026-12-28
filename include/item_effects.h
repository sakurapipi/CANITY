/* Narrow contract: owned by the corresponding loop module. */
#ifndef CANITY_ITEM_EFFECTS_H
#define CANITY_ITEM_EFFECTS_H

#include "common.h"
#include "decoy_runtime.h"

extern SmokeCloud smokes[MAX_SMOKE];
extern GlueZone glues[MAX_GLUE];
void SpawnSmoke(float x, float y);
void SpawnGlue(float x, float y);
/* Shared RC smoke timing, physical footprint and optical density. Legacy
   clouds retain their original constants and binary perception. */
#define SMOKE256_RADIUS 3.0f
#define SMOKE256_SPREAD .65f
#define SMOKE256_HOLD 8.0f
#define SMOKE256_FADE 2.0f
#define SMOKE256_LIFE (SMOKE256_SPREAD + SMOKE256_HOLD + SMOKE256_FADE)
#define SMOKE256_VISION_THRESHOLD .5f
float SmokeLifetimeMax(void);
float SmokeCloudDensity(const SmokeCloud *cloud);
float SmokeCloudRadius(const SmokeCloud *cloud);
float SmokeDensityAt(float x,float y);
int MonsterInGlue(float x,float y);
int PointInSmoke(float x, float y);
int SegmentInSmoke(float x0, float y0, float x1, float y1);
int PlayerInSmoke(void);
void UpdateSmokes(float dt);


/* Shared contract, declared by the owning subsystem. */
extern int flares, bottles, phaseBeacons;
extern int bricks, acids, smokeBombs, firePots, gluePots, mirrors;
extern int echoBolts, decoys, throwSelected;

#endif
