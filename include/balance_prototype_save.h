#ifndef CANITY_BALANCE_PROTOTYPE_SAVE_H
#define CANITY_BALANCE_PROTOTYPE_SAVE_H
#include "common.h"
typedef struct { int32_t mode, rescueUsedFloor; float rescueCooldown; } PrototypeWire;
void PrototypeCapture(PrototypeWire *out);
int PrototypeValidate(const PrototypeWire *in);
void PrototypeRestore(const PrototypeWire *in);
#endif
