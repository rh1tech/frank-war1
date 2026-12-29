/*
 * frank-war1 — the settings (F12): key=value lines in frank-war1.ini at the
 * root of the SD card, and the clocks among them.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    int cpu_mhz;            /* 378, 504 */
    int psram_mhz;          /* the PSRAM's top speed: 66 (safe) .. the board's */
    int flash_mhz;          /* the flash's, the same */
    int shift_x, shift_y;   /* the picture's shift, pixels */
    int stretch;            /* 200 lines over all 240: the 4:3 a VGA showed */
    int show_fps;
    int crt, crt_strength;  /* the CRT look: FW_CRT_*, 0..10 */
    int tv_pal;             /* composite: PAL (1) or NTSC (0), from the next start */
    int audio;              /* the sound output, FW_AUDIO_* */
    int fx_volume, music_volume;   /* 0..10 */
    int mouse;              /* the mouse's speed, 1..10 */
    int left_handed;        /* the mouse's buttons swapped */
    int mouse_invert;       /* up and down turned over from what frank-sdk gives (up +): 1, the pointer follows the hand */
    int keyboard;           /* layout: 0 US, 1 UK, 2 German, 3 French */
    int pad_speed;          /* the pads' pointer, 1..10 */
    int dead_zone;          /* the sticks', percent */
    int intro;              /* the game's logo and introduction at the start */
    int welcome;            /* the welcome screen at boot */
} fw_cfg_t;

enum { FW_CRT_OFF, FW_CRT_SCANLINES, FW_CRT_GRILLE, FW_CRT_COUNT };
/* the sound output (frank-sdk): auto (a HAT, the DAC or PWM, as it finds
 * them; plain DVI in the HDMI cable), HDMI, or a codec's */
enum { FW_AUDIO_AUTO, FW_AUDIO_HDMI, FW_AUDIO_SPEAKER, FW_AUDIO_HEADPHONES, FW_AUDIO_HAT, FW_AUDIO_COUNT };

extern fw_cfg_t fw_cfg;
extern bool fw_clocks_reverted;       /* the last start with the chosen clocks failed */

#define FW_CPU_DEFAULT 504
#define FW_MEM_DEFAULT 126
#define FW_MEM_SAFE 66

/* read; the clocks put to work (true: mount the SD card again) */
bool fw_cfg_boot(void);
void fw_cfg_default_clocks(void);
int fw_cfg_fit_cpu(int mhz);          /* a clock this picture takes */
int fw_cfg_psram_top(void), fw_cfg_flash_top(void);
void fw_cfg_dvi_check(void);          /* DEL at power-on: the defaults back, saved */
void fw_cfg_boot_ok(void);            /* the menus are up: the clocks are proven */
bool fw_cfg_save(void);
void fw_cfg_apply_picture(void);      /* the shift, the height, the frame counter */
