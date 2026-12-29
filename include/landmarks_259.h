#ifndef CANITY_LANDMARKS_259_H
#define CANITY_LANDMARKS_259_H
/* Session diagnostics only. Negative values mean unobserved. */
typedef struct {
    float firstFuse,secondFuse,exitSanity,exitBattery;
    int returns,cues;
} TrailStats259;
void TrailReset259(void);
void TrailPrepare259(void);
void TrailExit259(void);
const TrailStats259 *TrailRead259(void);
int TrailFace259(int x,int y,int side);
#endif
