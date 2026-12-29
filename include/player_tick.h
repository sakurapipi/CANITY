/* Narrow contract: owned by the corresponding loop module. */
#ifndef CANITY_PLAYER_TICK_H
#define CANITY_PLAYER_TICK_H

#include "common.h"

typedef struct PlayerFrameInput {
    int forward;
    int strafe;
    int moving;
} PlayerFrameInput;

/* 0 means the existing LAST RESORT path consumed this tick; caller returns. */
int PlayerTickVitals(float dt, int inSafe);
void PlayerTickBattery(float dt);
/* Reset runtime sprint state on new run, leave and before loading a run. */
void PlayerResetSprintGrace(void);
void PlayerSpendStamina(float amount);
int PlayerSprintExhausted(void);
void PlayerRestoreSprintExhaustion(int locked);
PlayerFrameInput PlayerCabinMovement(float dt);
float PlayerMoveDistance(float dt,int cabin);
PlayerFrameInput PlayerPrepareMovement(float dt);
PlayerFrameInput PlayerModalIdle(float dt);
void PlayerApplyMovement(float dt, const PlayerFrameInput* input);

extern int counterKillUsed;
void PlayerTickBatteryWarning(float dt);
float PlayerQuietStepTime(void);
#endif
