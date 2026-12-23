/*
 * frank-war1
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Copies the hot functions (.ram_hot, CMakeLists.txt) from flash to SRAM
 * before anything can call them: from .preinit_array, before the
 * constructors.
 */

#include <stdint.h>
#include <string.h>

#include "pico.h"

extern uint8_t __ram_hot_start__[], __ram_hot_end__[], __ram_hot_source__[];

/* .preinit_array runs again on core 1 when it is launched: once is enough, and
 * by then the menus may have the memory */
static void ram_hot_copy(void) {
    if (get_core_num()) return;
    memcpy(__ram_hot_start__, __ram_hot_source__, (size_t)(__ram_hot_end__ - __ram_hot_start__));
}

__attribute__((used, section(".preinit_array"))) static void (*const ram_hot_init)(void) = ram_hot_copy;
