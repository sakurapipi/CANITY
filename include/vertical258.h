#ifndef CANITY_VERTICAL258_H
#define CANITY_VERTICAL258_H

/* Closed stairs: address the two irregular 24x24 footprints in disjoint
   regions of the existing 36x36 navigation/storage atlas. Local coordinates
   may coincide; atlas cells, fog bits and entity IDs never alias. */
#define STORY_H 1.70f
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
StoryCell258 VerticalCell(float x,float y);
void VerticalMaze(unsigned seed);
void VerticalObjectives(void);
int VerticalConnected(void);
int VerticalContact(float x,float y,float tx,float ty);
StorySave258 VerticalCapture(int running,float x,float y);
int VerticalSaveValid(StorySave258 s,int level,float x,float y,const int *map);
void VerticalRestore(StorySave258 s);
#endif
