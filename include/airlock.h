#ifndef CANITY_AIRLOCK_H
#define CANITY_AIRLOCK_H
#include "common.h"
enum { AIR_OUT, AIR_ENTRY, AIR_SEAL, AIR_PRESSURE, AIR_READY, AIR_DRAFT, AIR_OPEN, AIR_LEAVE };
typedef struct {
    int enabled,phase,level,span;
    float x,y,time;
} Airlock257;
extern Airlock257 air;
void AirNewRun(int enabled);
int AirSpan(void);
void AirEnter(void);
int AirTick(float dt);
void AirAfterSwap(void);
void AirResume(void);
/* Door anchors use playable approach coordinates; facing points into the wall. */
typedef struct { float x,y; int nx,ny; } AirDoor;
int AirGetDoor(int previous,AirDoor *door);
void AirPlanDoors(void);
int AirAtThreshold(void);
float AirEntryOpening(void);
float AirPortalSide(AirDoor d,float x,float y);
float AirPortalDepth(AirDoor d,float x,float y);
#define AIR_THREAT_SLOTS 5
typedef struct {int entered; float x,y,hit;} AirFollower;
/* Preserve the complete 2.5.8 schema-1 prefix. */
typedef struct {
    int floor,seed;
    AirFollower actors[AIR_THREAT_SLOTS];
    float stun[AIR_THREAT_SLOTS],speed[AIR_THREAT_SLOTS];
} AirFollowWire;
#define AIR_WIRE_V1_BYTES offsetof(AirFollowWire,stun)
int AirCombatActive(void);
int AirFollowerStunned(int i);
float AirStunRemaining(int i);
int AirWrenchContact(float reach,float arc,float push,float stun);
int AirCanInteract(void);
float AirExitOpening(void);
float CounterSlotX(int row);
int CounterSlotAt(float x);
void AirTickAdmitted(float dt);
int AirFollowerAt(int i,float *x,float *y);
int AirFollowSave(AirFollowWire *out);
void AirFollowLoad(const AirFollowWire *data);
int AirDraft(void);
float AirPressure(void);
void AirLabel(char *line,int size);
void AirExtract(void);
enum { AIR_CHARGED=1, AIR_BANKED=2 };
extern unsigned airServices;
void CounterReset(void);
void CounterReady(void);
int CounterTick(float dt,int press,int use);
int CounterLabel(char *line,int size);
int CounterRow(void);
int CounterItem(int row);
float CounterDrawer(int row);
int CounterMenu(void);
void CounterText(int row,char *line,int size);
void WristTick257(float dt);
void WristWorldSound(float x,float y,float vol,float radius);
float WristLift257(void);
int WristRead257(float *angle,unsigned *pilot,int *number);
const char *WristMode257(void);
int AirTarget(void);
int AirOption(int i,char *title,int n,char *detail,int cap);
typedef struct { float x,y; int face,recess; } Relay257;
typedef struct {
    int floor,count,done,start;
    Relay257 panel[4];
} Circuit257;
extern Circuit257 grid257;
typedef enum { FLOOR_OBJ_FUSES, FLOOR_OBJ_CIRCUIT, FLOOR_OBJ_EXIT } FloorObjectiveKind;
typedef struct { FloorObjectiveKind kind; int done,total,independent; } FloorObjective;
FloorObjective CircuitObjective(void);
int CircuitIndependent(void);
int CircuitNextPanel(void);
int CircuitPanelDone(int index);
int CircuitPanelReady(int index);
int CircuitPanelIsBreaker(int index);
unsigned CircuitWireMask(int x,int y,int side);
unsigned CircuitWireColor(int index);
unsigned CircuitDeckInk(float x,float y);
int CircuitPlan(int level);
void CircuitBuild(void);
void CircuitRestore(Circuit257 wire);
int CircuitPull(int index);
float CircuitHold(void);
int CircuitLight(float x,float y);
int CircuitCable(int x,int y,int side);
int CircuitGuide(float *x,float *y);
void AirForecast(char *line,int size);
#endif
