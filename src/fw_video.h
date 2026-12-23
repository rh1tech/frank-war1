/*
 * frank-war1 — the picture, on frank-sdk's video. The game draws 320x200 in
 * 16 bits; every output shows 8-bit pictures through a palette. A frame's
 * colours (the game's palettes, their halves under the fog, the text's: some
 * 200) get a number each as they turn up, so each is shown exactly; a frame
 * with more than 255 takes the nearest for the rest.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "fw_mem.h"

void video_set_tv_pal(bool pal);     /* composite: PAL, else NTSC; before init */
void video_init(void);               /* the output starts, black, on core 1 */
bool video_wait_vsync(void);         /* false: no frame in 50 ms */
uint32_t video_frame_count(void);

/* ---- the game's picture ---- */

static inline uint16_t *video_draw(void) { return fw_block.game.draw; }
void video_game_start(void);         /* the block is the game's from here */
/* the drawn frame shown from the next vertical blank; waits first until the
 * last one is up */
void video_present(void);
void video_set_geometry(bool stretch, int shift_x, int shift_y);
extern bool video_show_fps;
/* the picture on the screen, for the paused menu, and its colours */
void video_shown_copy(uint8_t *dst);
const uint8_t *video_shown_rgb(void);
/* the last picture again, from a copy of it (after the menus) */
void video_restore(const uint8_t *src);
/* bench: pictures, the numbers in use, frames that had too many colours,
 * the numbering's time in us */
typedef struct { uint32_t frames, colours, full, us; } video_stat_t;
extern video_stat_t video_stat;

/* ---- the menus' 640x480 ---- */

/* shown from the next blank through a black palette (they fade in
 * themselves); off: the game's again. false: not on this output */
bool video_set_ui(bool on);
void video_set_ui_palette(const uint8_t *rgb);

/* ---- the CRT look (frank-sdk's FRANK_CRT_*, strength 0..10) ---- */
bool video_set_crt(int mode, int strength);
bool video_crt_available(void);

/* core 1's work between the picture's interrupts (the sound: fw_sound.c) */
extern void (*volatile video_core1_work)(void);
