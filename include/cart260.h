#ifndef CANITY_CART260_H
#define CANITY_CART260_H
int EnvCart260RailReserved(float x,float y);
int EnvCart260CargoHandle(int slot,float px,float py);
void EnvCart260Interrupt(void);
int EnvCart260Prompt(int index,float px,float py,char *text,int cap);
int EnvCart260Place(unsigned seed,int index,float cx,float cy);
int EnvCart260Frozen(int actor);
void SpiderCart260(float x,float y,float duration);
void ScavengerCart260(float x,float y,float duration);
void CollectorCart260(float x,float y,float duration);
void WardenCart260(float x,float y,float duration);
#endif
