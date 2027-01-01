#ifndef CANITY_MAP_MARKERS_H
#define CANITY_MAP_MARKERS_H
#include "common.h"
enum {
    MAP_ICON_CRATE, MAP_ICON_FUSE, MAP_ICON_BREAKER, MAP_ICON_SAFE,
    MAP_ICON_HIDE, MAP_ICON_BROKEN, MAP_ICON_DEVICE, MAP_ICON_SPENT,
    MAP_ICON_EXIT, MAP_ICON_THREAT, MAP_ICON_MIMIC, MAP_ICON_COIL, MAP_ICON_RECEIVER, MAP_ICON_SHUTTER, MAP_ICON_TERMINAL, MAP_ICON_RECORD, MAP_ICON_CACHE, MAP_ICON_UP, MAP_ICON_DOWN, MAP_ICON_WIRE, MAP_ICON_PATROL, MAP_ICON_COUNT
};
typedef struct {
    int left,top,right,bottom;
    unsigned char cell[MAP_HEIGHT][MAP_WIDTH]; /* 0 outside, 1 active, 2 boundary */
} MapFootprint;
void MapActiveBounds(int deck,MapFootprint *footprint);
int MapGridPitch(int full,int availableWidth,int availableHeight);
int MapGlyphEdge(int pitch);
/* 0 not active, -1 obstructed, +1 reachable; drawing never mutates fog. */
int MapBeaconRoute(unsigned char route[MAP_HEIGHT][MAP_WIDTH]);
int MapIconPixel9(int kind,int x,int y);
/* Visible non-player legend icons for the current run, sampled by value. */
unsigned MapLegendIconMask(void);
void MapStatusText(char* out,unsigned capacity,int fullScreen);
void MapStatusTextMode(char* out,unsigned capacity,int fullScreen,int compact);
unsigned MapIconColor(int kind);
int MapIconPixel(int kind,int x,int y);
void DrawMapMarkers(int originX,int originY,int cellSize);
#endif
