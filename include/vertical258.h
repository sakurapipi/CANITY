#ifndef CANITY_VERTICAL258_H
#define CANITY_VERTICAL258_H

/* Closed stairs: address the two irregular 24x24 footprints in disjoint
   regions of the existing 36x36 navigation/storage atlas. Local coordinates
   may coincide; atlas cells, fog bits and entity IDs never alias. */
#define STORY_H 1.70f
#define VH_RAIL_TOP .42f
#define VH_RAIL_LOW .19f
enum { VH_NONE=0, VH_EAST=1, VH_WEST=2 };
typedef struct { int story,x,y,stair; float height; } StoryCell258;
typedef struct { unsigned generation,stories,stair; float height; } StorySave258;

void VerticalNewRun(int normal);
void VerticalSector(int level,int eligible);
int VerticalPlanned(int level);
int VerticalActive(void);
int VerticalStair(int x,int y);
int VerticalReserved(int x,int y);
int VerticalRoomCell(int x,int y);
int VerticalUpper(int x,int y);
float VerticalHeight(float x,float y);
float VHCeiling(float x,float y);
StoryCell258 VerticalCell(float x,float y);
void VerticalMaze(unsigned seed);
void VerticalObjectives(void);
int VerticalConnected(void);
int VerticalContact(float x,float y,float tx,float ty);
StorySave258 VerticalCapture(int running,float x,float y);
int VerticalSaveValid(StorySave258 s,int level,float x,float y,const int *map);
void VerticalRestoreOnFloor(StorySave258 s,int floor);
void VerticalRestore(StorySave258 s);

/* RC2. A portal projects a local deck into a different atlas region without
   changing its walkable graph. A stair is a walkable edge, never a portal. */
int VHOpen(void);
int VHSeries(void);
int VHCompactLayout(void);
int VHSlot(int level);
int VHStories(int level);
void VHExit(void);
void VHMapSelect(int delta);
int VHMapDeck(void);
int VHMapCell(int x,int y);
int VHWristGoal(void);
int VHLine(void);
int GamepadWristDown(void);
typedef struct {
    unsigned routes,nodes,sound,frames,peakTriangles,lastTriangles,peakActors,deckMask;
} VHMetrics;
extern VHMetrics vhMetrics;
void VHFrame(unsigned triangles,unsigned mask);
void VHRoute(unsigned nodes);
void VHSoundVisit(void);
int VHDeckCount(void);
int VHDeck(int x,int y);
int VHAperture(int x,int y);
int VHCourt(int x,int y,int apron);
int VHTriple(void);
void VHOffset(int deck,int *x,int *y);
void VHCenter(int deck,float *x,float *y);
int VHVisible(float sx,float sy,float tx,float ty,float *distance);
int VHVolume(void);
void VHSetVolume(int on);
int VHAudible(float sx,float sy,float tx,float ty,float *dx,float *dy);
int VHFlightBlocked(float x,float y,float height);
int VHFlight(float *x,float *y,float *z,float nx,float ny,float nz);
int VHWristDelta(void);
int VHWristSteps(void);
int VHWalkDistance(float x,float y);
#endif
