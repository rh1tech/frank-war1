/*
 * frank-war1 — the menus in the firmware's flow: the welcome screen and the
 * loading page before the game, the menu over the paused game (F12, a pad's
 * Start), the settings from either.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

/* the screens' memory, the console's ~C k~ (once, after the video) */
void fw_ui_init(void);
/* The welcome screen (when set, or asked for by a notice) and the settings
 * if they are wanted there; then the loading page: the game starts */
void fw_ui_start(const char *notice, bool welcome);
/* the loading page's bar, from the game's reads (sys_fatfs.c) */
void fw_ui_loading(void);
/* the game's first frame: the page goes, the picture is the game's */
void fw_ui_loaded(void);
/* A page that says what is wrong; a key restarts the board when `again` */
void fw_ui_error(const char *title, const char *line1, const char *line2, const char *hint, bool again)
    __attribute__((noreturn));
/* The menu over the paused game, the settings from it */
void fw_ui_ingame(void);

/* ---- ui_hal_pico.c ---- */
void fw_inject_init(void);
uint32_t fw_inject_pad(void);   /* the pad bits ~C k~ holds now */
