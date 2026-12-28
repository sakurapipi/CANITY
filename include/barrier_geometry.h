/* Single world-space contract for the vertical environmental panels. */
#ifndef CANITY_BARRIER_GEOMETRY_H
#define CANITY_BARRIER_GEOMETRY_H
#include "environment_256.h"
typedef struct {
    float x,y,axisX,axisY,halfWidth,halfDepth,height;
} EnvBarrierGeometry;
static inline int Env256BarrierGeometry(const EnvWorldObject* o, EnvBarrierGeometry* out) {
    if (!o || !out || !o->active ||
        (o->kind != ENV_OBJ_ISO_CURTAIN && o->kind != ENV_OBJ_ROLL_SHUTTER))
        return 0;
    /* Direction is the horizontal rail/panel axis, perpendicular to
       travel in the chosen corridor. Both panel types are vertical. */
    float ax = fabsf(o->dirX) >= fabsf(o->dirY) ? (o->dirX < 0 ? -1.f : 1.f) : 0.f;
    float ay = ax != 0.f ? 0.f : (o->dirY < 0 ? -1.f : 1.f);
    const int hard = o->kind == ENV_OBJ_ROLL_SHUTTER;
    *out = (EnvBarrierGeometry){o->x,o->y,ax,ay,.50f,hard?.045f:.035f,hard?.94f:.95f};
    return 1;
}
#endif
