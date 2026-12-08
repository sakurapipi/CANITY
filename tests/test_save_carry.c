/* Native save-only test. Build with save_carry.c and save_container.c:
   gcc -Iinclude -std=c99 tests/test_save_carry.c src/save/save_carry.c
     src/save/save_container.c -Wl,--wrap=malloc,--wrap=free -o test_save_carry
   Uses only synthetic in-memory chunks; never opens a save file. */
#include "save_carry.h"
#include "save_format.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void *__real_malloc(size_t n);
void __real_free(void *p);
static int tracking, alloc_calls, live, fail_at;
void *__wrap_malloc(size_t n) {
    if (!tracking) return __real_malloc(n);
    if (++alloc_calls == fail_at) return NULL;
    void *p = __real_malloc(n);
    if (p) ++live;
    return p;
}
void __wrap_free(void *p) {
    if (tracking && p) --live;
    __real_free(p);
}
#define EXPECT(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main(void) {
    SaveCarryDirectory dir = {0};
    SaveChunkDesc ds[] = {{55000, 7, 2}, {SC_LEGACY29, 1, 1},
                          {55001, 3, 0}, {55002, 5, 1}, {55003, 4, 2}};
    const void *blocks[] = {"xy", "L", NULL, "z", "12"};
    unsigned int buf[32] = {0}, copy[32] = {0};
    int len = SaveContainerPack(ds, blocks, 5, buf, sizeof buf, NULL);
    EXPECT(len > 0);
    tracking = 1;

    for (int fault = 1; fault <= 3; ++fault) {
        alloc_calls = 0;
        fail_at = fault;
        EXPECT(SaveCarryCapture(&dir, buf, len) == SAVE_ERR_CAPACITY);
        EXPECT(alloc_calls == fault && dir.count == 0 && live == 0);
        SaveCarryDirectoryClear(&dir);
        EXPECT(live == 0);
    }
    fail_at = 0;
    memcpy(copy, buf, len);
    EXPECT(SaveCarryCapture(&dir, copy, len) == 1);
    memset(copy, 0, sizeof copy);
    EXPECT(live == 3 && dir.count == 5 && SaveCarryDirectoryBytes(&dir) == 5);
    for (int i = 0; i < 5; ++i) {
        EXPECT(dir.chunks[i].id == ds[i].id && dir.chunks[i].schema == ds[i].schema &&
               dir.chunks[i].size == ds[i].size);
        if (i == 1 || i == 2) EXPECT(!dir.chunks[i].data);
        else EXPECT(!memcmp(dir.chunks[i].data, blocks[i], ds[i].size));
    }
    /* Duplicate ids must win over allocator failure, even after a successful capture. */
    ds[4].id = ds[0].id;
    EXPECT(SaveContainerPack(ds, blocks, 5, copy, sizeof copy, NULL) == len);
    alloc_calls = 0;
    fail_at = 1;
    EXPECT(SaveCarryCapture(&dir, copy, len) == SAVE_ERR_DUP_CHUNK);
    EXPECT(dir.count == 0 && live == 0 && alloc_calls == 0);
    EXPECT(SaveCarryCapture(&dir, buf, len - 1) == SAVE_ERR_PAYLOAD);
    EXPECT(dir.count == 0 && live == 0 && alloc_calls == 0);
    fail_at = 0;
    EXPECT(SaveCarryCapture(&dir, buf, len) == 1);
    SaveCarryDirectoryClear(&dir);
    SaveCarryDirectoryClear(&dir);
    EXPECT(live == 0 && dir.count == 0 && SaveCarryDirectoryBytes(&dir) == 0);
    tracking = 0;
    puts("save carry: 3 allocation-failure points, opaque bytes/order, duplicate priority, truncation, retry and idempotent clear passed");
    return 0;
}
