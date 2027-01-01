#ifndef CANITY_ENVIRONMENT_EFFECTS_P1_H
#define CANITY_ENVIRONMENT_EFFECTS_P1_H
void EnvP1EffectsReset(void);
void EnvP1EffectsTick(float dt);
int EnvP1StoneContact(float x,float y,float z);
int EnvP1HitFixture(int id,float x,float y);
float EnvP1MoveScale(int family,float x,float y);
float EnvP1FanNoise(float x,float y,float prior);
float EnvP1FixtureSound(int kind,float x,float y,float radius,int emittingHunter);
int EnvP1WetPrint(int slot,float *x,float *y,float *alpha);
int EnvP1RelayAt(float x,float y);
void EnvP1SmokeStep(int slot,float dt);
void EnvP1SmokeBorn(int slot);
float EnvP1SmokeTravel(int slot);
void EnvP1RestoreSmokeTravel(int slot,float consumed);
#endif
