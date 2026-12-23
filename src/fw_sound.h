/*
 * frank-war1 — the sound's output: core 1 takes the game's sound and the
 * music (src/game/plat_frank.c's mix) and feeds frank-sdk's output.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

void fw_sound_init(void);
/* after the settings: the output, when another was chosen */
void fw_sound_reopen(void);
