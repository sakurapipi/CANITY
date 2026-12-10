#ifndef CANITY_SAVE_CARRY_H
#define CANITY_SAVE_CARRY_H
#include "save_status.h"

/* Loaded chunks retained for the next save. A directory owns every non-NULL
   data pointer in [0,count). Zero-initialise before first use. */
typedef struct {
    unsigned short id, schema;
    unsigned int size;
    unsigned char *data;
} SaveCarryChunk;
typedef struct {
    SaveCarryChunk chunks[SAVE_MAX_CHUNKS];
    int count;
} SaveCarryDirectory;

void SaveCarryDirectoryClear(SaveCarryDirectory *dir);
int SaveCarryDirectoryBytes(const SaveCarryDirectory *dir);
/* Replaces prior contents. Failure always leaves an empty, reusable directory.
   The legacy body is reconstructed by the caller and is not copied here. */
int SaveCarryCapture(SaveCarryDirectory *dir, const void *payload, int length);
#endif
