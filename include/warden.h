#ifndef CANITY_WARDEN_H
#define CANITY_WARDEN_H
/* Canity — THE WARDEN 守门人（v7 B1） */
typedef struct {
    int active, state, headingToExit, blockCount, passCuePlayed;
    float x,y,tx,ty,facing,blockT,coolT,stateT,spotT;
} WardenSnapshot;
void WardenCapture(WardenSnapshot *out);
int WardenRestore(const WardenSnapshot *saved);
int WardenWatching(void);
int WardenCaughtOnFloor(void);
void WardenRestoreCatch(int caught);
void WardenHearFootstep(float x,float y,float radius,int sprint);
/* 2026-11-03：锁定倒计时（看见玩家后 1.5 秒才开追），HUD 用 */
int   WardenSpotting(void);
float WardenSpotLeft(void);
float WardenSpotFrac(void);
int   WardenActive(void);
float WardenX(void);
float WardenY(void);
int   WardenBlocking(void);
void  WardenReset(void);
void  WardenSpawnIfPowered(void);
void  UpdateWarden(float dt);

/* Warden movement observations. */
float WardenSpeedNow(void);
float WardenChaseSpeedNow(void);

int WardenChasing(void);
float WardenRenderHeading(void);
void WardenWrenchImpact(float fromX, float fromY, float push, float stun, int isPerfect);

#endif
