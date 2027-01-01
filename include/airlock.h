#ifndef CANITY_AIRLOCK_H
#define CANITY_AIRLOCK_H
#include "common.h"
#include "airlock_p6.h"
enum { AIR_OUT, AIR_ENTRY, AIR_SEAL, AIR_PRESSURE, AIR_READY, AIR_DRAFT, AIR_OPEN, AIR_LEAVE, AIR_TRANSFER };
typedef struct {
    int enabled,phase,level,span;
    float x,y,time;
} Airlock257;
extern Airlock257 air;
void AirNewRun(int enabled);
void AirTrainingDock7(void);
int AirSpan(void);
void AirEnter(void);
/* Narrow external-station player throat, never general atlas collision. */
int AirP6MazePlayerMove(float dx,float dy);
int AirP6PlayerPositionClear(float x,float y);
int AirTick(float dt);
void AirAfterSwap(void);
void AirResume(void);
/* Door anchors use playable approach coordinates; facing points into the wall. */
typedef struct { float x,y; int nx,ny; } AirDoor;
int AirGetDoor(int previous,AirDoor *door);
void AirPlanDoors(void);
/* Preview 3. The chamber lives in ordinary sector tiles. Its only local
   frame is the one used to author fittings, levers and the counter. */
enum { AIR_NATIVE_SAVE=4u };
void AirBeginLayout(void);
void AirResumeLayout(int native);
int AirNative(void);
int AirHasAnnex(void);
int AirReserved(int x,int y);
int AirChamberCell(int x,int y);
int AirInside(void);
int AirOpenMarket(void);
int AirArriving(void);
int AirCounterAccess(void);
void AirRequestShop(void);
int AirShopPending(void);
float CounterBankProgress(void);
int CounterBankNet(void);
int CounterRestoreCost(void);
int CounterMedicalOptions(char *line,int size);
int AirBooth(int index);
int AirWitnessed(void);
int AirAnnexBlocked(float x,float y);
void AirDockOrigin(int *x,int *y);
void AirCarveApron(void);
void AirSetObjectives(void);
void AirInstallAnnex(void);
void AirSyncGate(float dt);
int AirFreeInput(float dt);
int AirSealingLive(void);
int AirThreatCount(void);
void AirTickSeal(float dt);
void AirClearDock(void);
void AirLayoutRestore(void);
int AirAtThreshold(void);
float AirEntryOpening(void);
int AirLocker7(void);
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
int CounterStepCharge(int step);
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
/* P2: slots 0..2 are feeders, the existing map breaker is the master. */
enum { CIRCUIT_MASTER=3 };
int CircuitIsolated(void);
int CircuitMasterReady(void);
int CircuitPost(int wire);
int CircuitReserved(int x,int y);
int CircuitDiscovered(int wire);
void CircuitCancelInput(void);
int CircuitDrive(int target,int down,int useFuse,float dt);
int CircuitNeedsRelease(void);
float CircuitGuardTravel(void);
int CircuitArrow(int x,int y);
int WristTracingCircuit(void);
int CircuitSavedPaths(const Circuit257 *saved);
int CircuitStep7(int i);
float CircuitCool7(int i);
float CircuitPressure(int target);
int CircuitBuffered(void);
float CircuitLow(int target);
float CircuitHigh(int target);
float CircuitWarmup(void);
float CircuitSurge(void);
float CircuitGateLift(void);
void CircuitTick(float dt);
void WristSelectMaster(void);
int CircuitNextPanel(void);
int CircuitPanelDone(int index);
int CircuitPanelReady(int index);
int CircuitPanelIsBreaker(int index);
unsigned CircuitWireMask(int x,int y,int side);
unsigned CircuitWireColor(int index);
unsigned CircuitDeckInk(float x,float y);
int CircuitPlan(int level);
void CircuitBuild(void);
Circuit257 CircuitCapture(void);
int CircuitRestore(Circuit257 wire);
int CircuitPull(int index);
float CircuitHold(void);
int CircuitLight(float x,float y);
int CircuitCable(int x,int y,int side);
int CircuitGuide(float *x,float *y);
void AirForecast(char *line,int size);
#endif
