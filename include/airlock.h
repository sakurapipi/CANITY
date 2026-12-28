#ifndef CANITY_AIRLOCK_H
#define CANITY_AIRLOCK_H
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
int AirDraft(void);
float AirPressure(void);
void AirLabel(char *line,int size);
void AirExtract(void);
#endif
