/*
 * frank-war1 — glue between the game (war1 on port/fsdl.c) and the board.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef FRANK_GAME_H
#define FRANK_GAME_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* war1's main() (war1.c, renamed); returns when the game quits. */
int war_main(int argc, char **argv);

/* ---- plat_frank.c ---- */

/* Core 1: `frames` frames of the game's sound and music at the OPL's rate,
 * 16-bit stereo; silence while the game is paused. */
void plat_mix(int16_t *out, uint32_t frames);
/* The game's clocks stopped (the F12 menu). */
void plat_pause(bool on);
/* A recording of the host's instead of the player (tools/replay.sh). */
bool plat_replay_start(const char *path, uint32_t speed);
void plat_set_speed(uint32_t speed);
void plat_campaign(bool on);
uint32_t plat_frames(void);             /* shown since the start */
/* The bench's hands: as from the USB mouse and keyboard. */
void plat_bench_mouse(int x, int y, int button, int how);   /* how: 0 move, 1 click, 2 down, 3 up */
void plat_bench_key(uint8_t hid, uint8_t mods, uint32_t ms);
void plat_bench_type(const char *s);

/* ---- sys_fatfs.c ---- */

/* Bytes read from the card since the start (the loading bar). */
extern volatile uint32_t frank_io_bytes;

/* ---- main.c ---- */

/* The board restarted: with an error the menus then show, or with
 * arguments for the game ("--race orc --mission 3"; "@/war1/replay7.txt 8":
 * that recording at 8 times the speed). */
void fw_quit(const char *error) __attribute__((noreturn));
void fw_launch(const char *args) __attribute__((noreturn));

#ifdef __cplusplus
}
#endif

#endif
