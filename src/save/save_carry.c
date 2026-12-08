#include "save_carry.h"
#include "save_format.h"
#include <stdlib.h>
#include <string.h>

void SaveCarryDirectoryClear(SaveCarryDirectory *dir) {
    for (int i = 0; i < dir->count; ++i) {
        free(dir->chunks[i].data);
        dir->chunks[i].data = NULL;
    }
    dir->count = 0;
}

int SaveCarryDirectoryBytes(const SaveCarryDirectory *dir) {
    int total = 0;
    for (int i = 0; i < dir->count; ++i)
        if (dir->chunks[i].data) total += (int)dir->chunks[i].size;
    return total;
}

int SaveCarryCapture(SaveCarryDirectory *dir, const void *payload, int length) {
    SaveChunkDesc desc[SAVE_MAX_CHUNKS];
    const void *body[SAVE_MAX_CHUNKS];
    SaveCarryDirectoryClear(dir);
    const int count = SaveContainerCount(payload, length);
    if (count < 0) return SAVE_ERR_PAYLOAD;
    if (count > SAVE_MAX_CHUNKS) return SAVE_ERR_CAPACITY;

    /* Validate once per entry before any allocations. Keep duplicate-id
       diagnostics deterministic regardless of available heap memory. */
    for (int i = 0; i < count; ++i) {
        if (!SaveContainerAt(payload, length, i, &desc[i], &body[i]))
            return SAVE_ERR_PAYLOAD;
        for (int j = 0; j < i; ++j)
            if (desc[j].id == desc[i].id) return SAVE_ERR_DUP_CHUNK;
    }

    for (int i = 0; i < count; ++i) {
        SaveCarryChunk *chunk = &dir->chunks[i];
        *chunk = (SaveCarryChunk){desc[i].id, desc[i].schema, desc[i].size, NULL};
        if (chunk->id != SC_LEGACY29 && chunk->size) {
            if (!body[i]) {
                SaveCarryDirectoryClear(dir);
                return SAVE_ERR_PAYLOAD;
            }
            chunk->data = malloc(chunk->size);
            if (!chunk->data) {
                SaveCarryDirectoryClear(dir);
                return SAVE_ERR_CAPACITY;
            }
            memcpy(chunk->data, body[i], chunk->size);
        }
        /* Publish ownership per successful entry, not after the whole loop:
           cleanup must be able to release earlier copies if a later one fails. */
        ++dir->count;
    }
    return 1;
}
