/*
 * frank-war1 — the engine's heap (its malloc is this one: CMakeLists.txt):
 * all of it in PSRAM, where its zones are; the SRAM is the picture's, the hot
 * code's and data's.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "frank/platform.h"
#include "frank/psram.h"

/* frank-sdk's malloc is two spaces, SRAM and PSRAM: free() and realloc()
 * find a block's own */
static void *none(void *p, size_t n) {
    static bool said;
    if (p || !n || said) return p;
    said = true;
    printf("heap: %u bytes refused\n", (unsigned)n);
    frank_heap_report();
    return p;
}
void *fw_malloc(size_t n) { return none(frank_psram_malloc(n), n); }
void *fw_calloc(size_t n, size_t size) {
    void *p = frank_psram_malloc(n * size);
    if (p) memset(p, 0, n * size);
    return none(p, n * size);
}
/* frank-sdk's realloc() keeps the block when it shrinks; the engine takes the
 * most a sprite can need, then trims: a smaller block, the large one free for
 * the next */
extern size_t mspace_usable_size(const void *p);
void *fw_realloc(void *p, size_t n) {
    if (!p) return fw_malloc(n);
    const size_t have = mspace_usable_size(p);
    if (n <= have && have - n < 64) return p;
    void *q = frank_psram_malloc(n);
    if (!q) return n <= have ? p : none(NULL, n);
    memcpy(q, p, n < have ? n : have);
    free(p);
    return q;
}
void fw_free(void *p) { free(p); }

/* SRAM for the renderer's tiles (port/fsdl.c): up to *n of size bytes, as
 * many as fit with a few KB left for the rest; NULL: too few to be of use */
void *frank_tile_room(int *n, int size) {
    for (int k = *n; k >= 8; k -= 4) {
        void *all = frank_sram_malloc((size_t)(k * size + 4096));
        if (!all) continue;
        free(all);
        *n = k;
        printf("tiles: %d kept in SRAM\n", k);
        return frank_sram_malloc((size_t)(k * size));
    }
    return NULL;
}
