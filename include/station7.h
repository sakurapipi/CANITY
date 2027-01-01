#ifndef CANITY_STATION7_H
#define CANITY_STATION7_H
/* No pointers, timers or presentation state in the save extension. */
enum { P7_BELT,P7_MASK,P7_BOOTS,P7_LAMP,P7_WRENCH,P7_WATCH,P7_BADGE,P7_GROUPS };
enum { P7_RECEIPTS=64 };
typedef struct {
    unsigned version,legacy,owned,installed;
    int floor,hold,returned,count;
    struct {int item,paid;} receipts[P7_RECEIPTS];
} StationWire7;
void StationNewRun7(void);
void StationRead7(const StationWire7 *wire);
void StationWrite7(StationWire7 *wire);
int StationOld7(int group);
int StationPart7(int group);
int StationPartOwned7(int group,int part);
int StationFit7(int group,int part);
int StationModern7(void);
int StationRhythm7(void);
int StationKeep7(void);
void StationToggle7(int row);
void StationSpent7(int item);
int StationRefund7(int *item,int *paid);
int StationReturn7(void);
int StationRefundStep7(int delta);
int StationService7(int option);
void StationClear7(void);
int StationOption7(void);
void StationFocus7(int option);
int StationWorkshop7(void);
int StationGroup7(void);
int StationRows7(void);
int StationNode7(int group,int index);
int StationLegacyNode7(int id);
void StationInspect7(int group);
void StationWorkshopBuy7(int row);
int StationNotice7(int row);
int StationIntel7(int floor);
void StationForecast7(char *fact,int size,char *tip,int cap);
enum { P7_QUIET,P7_GRID,P7_RAIL,P7_VERTICAL,P7_END };
int StationEvent7(void);
float StationFlicker7(void);
float StationBeam7(void);
float StationCatch7(float loss);
float StationStride7(int sprint,float dt);
float StationSwitch7(float time);
void StationTrack7(void);
void StationPouchReset7(void);
void StationPouchSpent7(int item,int returned);
int StationPouchHint7(int *returned);
int StationGuide7(void);
#endif
