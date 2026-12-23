/* frank-war1 — the engine's malloc (fw_heap.c), put before each of its files.
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once
#include <stdlib.h>
#include <string.h>

void *fw_malloc(size_t n);
void *fw_calloc(size_t n, size_t size);
void *fw_realloc(void *p, size_t n);
void fw_free(void *p);
#define malloc fw_malloc
#define calloc fw_calloc
#define realloc fw_realloc
#define free fw_free
