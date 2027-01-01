#ifndef CANITY_STATION_GEOMETRY_P6_H
#define CANITY_STATION_GEOMETRY_P6_H
#include "common.h"
/* Authored cabin footprint shared by runtime collision and pure wire checks.
 * Flight centers may occupy throat/sill where actor and effect centers cannot. */
/* Preview 7 keeps the serialized footprint. North wall, west to east:
 * vault | workbench + tuning | rest + recovery. The controls share a
 * front plane. Service IDs remain 4 and 5 on the original counter wire. */
#define ST_N_MIN 1.97f
#define ST_N_MAX 5.03f
#define ST_S_MIN 1.82f
#define ST_S_MAX 5.18f
#define ST_N_STOP 1.43f
#define ST_S_STOP 3.28f
#define ST_N_FACE 1.215f
#define ST_S_FACE 3.66f
#define ST_RETURN_X 5.065f
#define ST_RETURN_HALF .105f
#define ST_HALF_OPEN .44f
enum { ST_BENCH, ST_REST, ST_TUNE, ST_RECOVER, ST_VAULT, ST_FACES };
typedef struct { float x, width; } StationFace;
static inline StationFace StationFaceAt(int id){
    static const StationFace panel[ST_FACES]={
        {3.155f,.50f}, {4.265f,.44f}, {3.715f,.50f}, {4.765f,.44f}, {2.405f,.75f}
    };
    return panel[id];
}
static inline int StationFaceHit(float x){
    if(!(x>=ST_N_MIN && x<=ST_N_MAX))return -1;
    for(int i=0;i<ST_FACES;i++){
        StationFace f=StationFaceAt(i);
        if(fabsf(x-f.x)<=.5f*f.width+.024f)return i;
    }
    return -1;
}
static inline float StationTrayX(int row){return 3.50f+(1.5f-row)*.76f;}
/* 16 cm tray half-depth plus the 17 mm handle strip. Keep at least
   14 cm from the closest legal eye position at maximum extension. */
static inline float StationTrayY(float travel){return ST_S_FACE-.064f*travel;}
static inline int StationTrayHit(float x){
    if(!(x>=ST_S_MIN && x<=ST_S_MAX))return -1;
    for(int i=0;i<4;i++)if(fabsf(x-StationTrayX(i))<=.367f)return i;
    return -1;
}
static inline float AirP6CabinNorth(float x){
    return x>=ST_N_MIN&&x<=ST_N_MAX?ST_N_STOP:1.32f;
}
static inline float AirP6CabinSouth(float x){return x>=ST_S_MIN&&x<=ST_S_MAX?ST_S_STOP:3.33f;}
static inline int AirP6EffectPointValid(float x,float y){
    return isfinite(x)&&isfinite(y)&&x>=1.19f&&x<=5.76f&&y>=AirP6CabinNorth(x)&&y<=AirP6CabinSouth(x);
}
/* The singleton segment collision footprint (same epsilons as cabinClear).
 * A flight on the door plane is valid; a flight inside a console is not. */
static inline int AirP6FlightPointValid(float x,float y){
    if(!isfinite(x)||!isfinite(y)||x<1.f||x>6.f||y<1.f||y>4.f)return 0;
    if(x>=ST_N_MIN&&x<=ST_N_MAX&&y<ST_N_STOP-.0001f)return 0;
    if(x>=ST_S_MIN&&x<=ST_S_MAX&&y>ST_S_STOP+.0001f)return 0;
    return 1;
}
#endif
