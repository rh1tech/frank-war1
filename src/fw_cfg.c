/*
 * frank-war1 — the firmware's own settings (see fw_cfg.h): plain
 * key=value lines in frank-war1.ini at the root of the SD card.
 *
 * The clocks: the image starts at the safe ones, FRANK_CPU_MHZ (378; 504
 * where the picture needs it) / 66 / 66 MHz; the settings' (504 / 126 / 126
 * by default) are put to work here, before the picture and the sound start,
 * and the PSRAM is tested at them. A clock that does not work must not lock
 * the board out: while a start with them is on trial, watchdog scratch 3
 * says so and the watchdog is short; the menus coming up end the trial. A
 * start that hangs or crashes before then comes back with the mark set, and
 * the settings go to the safe clocks, as after a failed PSRAM test. DEL held
 * at power-on (frank-sdk: DVI) puts the sound back on the board's output and
 * the clocks back to 504 / 126 / 126.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "fw_cfg.h"

#include "ff.h"
#include "fw_video.h"
#include "frank/platform.h"
#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "hardware/vreg.h"
#include "hardware/watchdog.h"
#include "hardware/xip_cache.h"
#include "frank/psram.h"
#include "frank/video.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INI_PATH "/frank-war1.ini"

fw_cfg_t fw_cfg;
bool fw_clocks_reverted;

static bool guard_armed;

static const char *const audio_names[FW_AUDIO_COUNT] = {"auto", "hdmi", "speaker", "headphones", "hat"};
static const char *const crt_names[FW_CRT_COUNT] = {"off", "scanlines", "grille"};
static const char *const tv_names[2] = {"ntsc", "pal"};

/* the settings: their names in the ini, their limits, their defaults; those
 * with names for their values */
static const struct { const char *name; int *var; int lo, hi, def; const char *const *names; } items[] = {
    {"cpu_mhz", &fw_cfg.cpu_mhz, 0, 600, FW_CPU_DEFAULT},
    {"psram_mhz", &fw_cfg.psram_mhz, 0, 200, FW_MEM_DEFAULT},
    {"flash_mhz", &fw_cfg.flash_mhz, 0, 200, FW_MEM_DEFAULT},
    {"shift_x", &fw_cfg.shift_x, -32, 32, 0},
    {"shift_y", &fw_cfg.shift_y, -32, 32, 0},
    {"stretch", &fw_cfg.stretch, 0, 1, 0},
    {"show_fps", &fw_cfg.show_fps, 0, 1, 0},
    {"crt", &fw_cfg.crt, 0, FW_CRT_COUNT - 1, 0, crt_names},
    {"crt_strength", &fw_cfg.crt_strength, 0, 10, 5},
    {"tv", &fw_cfg.tv_pal, 0, 1, 0, tv_names},
    {"audio", &fw_cfg.audio, 0, FW_AUDIO_COUNT - 1, 0, audio_names},
    {"fx_volume", &fw_cfg.fx_volume, 0, 10, 10},
    {"music_volume", &fw_cfg.music_volume, 0, 10, 10},
    {"mouse", &fw_cfg.mouse, 1, 10, 5},
    {"left_handed", &fw_cfg.left_handed, 0, 1, 0},
    {"mouse_invert", &fw_cfg.mouse_invert, 0, 1, 1},
    {"keyboard", &fw_cfg.keyboard, 0, 3, 0},
    {"pad_speed", &fw_cfg.pad_speed, 1, 10, 5},
    {"dead_zone", &fw_cfg.dead_zone, 5, 60, 20},
    {"intro", &fw_cfg.intro, 0, 1, 1},
    {"welcome", &fw_cfg.welcome, 0, 1, 1},
};
#define ITEMS (sizeof items / sizeof items[0])

static void load(void) {
    for (unsigned k = 0; k < ITEMS; k++) *items[k].var = items[k].def;
    fw_cfg_default_clocks();
    FIL f;
    if (f_open(&f, INI_PATH, FA_READ) != FR_OK) return;
    char line[96];
    while (f_gets(line, sizeof line, &f)) {
        char *v = strchr(line, '=');
        if (!v) continue;
        *v++ = 0;
        v[strcspn(v, "\r\n")] = 0;
        for (unsigned k = 0; k < ITEMS; k++) {
            if (strcmp(line, items[k].name)) continue;
            int n = atoi(v);
            if (items[k].names) {
                n = items[k].def;
                for (int i = items[k].lo; i <= items[k].hi; i++)
                    if (!strcmp(v, items[k].names[i])) n = i;
            }
            *items[k].var = n < items[k].lo ? items[k].lo : n > items[k].hi ? items[k].hi : n;
        }
    }
    f_close(&f);
}

static bool write(void) {
    FIL f;
    if (f_open(&f, INI_PATH, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) return false;
    for (unsigned k = 0; k < ITEMS; k++) {
        const int v = *items[k].var;
        if (items[k].names) f_printf(&f, "%s=%s\n", items[k].name, items[k].names[v]);
        else f_printf(&f, "%s=%d\n", items[k].name, v);
    }
    return f_close(&f) == FR_OK;
}

bool fw_cfg_save(void) { return write(); }

// The clocks the picture can take: 640x480 wants a multiple of 126 MHz,
// PIO HDMI one of 252: 504 only
int fw_cfg_fit_cpu(int mhz) {
    if (FW_CPU_FIXED) return FRANK_CPU_MHZ;
    return mhz == 378 ? 378 : FW_CPU_DEFAULT;
}

// the memories' tops: the board file's (its tuned speeds), 133 / 66 without
int fw_cfg_psram_top(void) {
#ifdef FRANK_BOARD_PSRAM_MHZ
    return FRANK_BOARD_PSRAM_MHZ;
#else
    return 133;
#endif
}
int fw_cfg_flash_top(void) {
#ifdef FRANK_BOARD_FLASH_MHZ
    return FRANK_BOARD_FLASH_MHZ;
#else
    return 66;
#endif
}

void fw_cfg_default_clocks(void) {
    fw_cfg.cpu_mhz = FW_CPU_FIXED ? FRANK_CPU_MHZ : FW_CPU_DEFAULT;
    fw_cfg.psram_mhz = FW_MEM_DEFAULT;
    fw_cfg.flash_mhz = FW_MEM_DEFAULT;
}

static void safe_clocks(void) {
    fw_cfg.cpu_mhz = FRANK_CPU_MHZ;
    fw_cfg.psram_mhz = fw_cfg.flash_mhz = FW_MEM_SAFE;
}

static bool is_safe(void) {
    return fw_cfg.cpu_mhz == FRANK_CPU_MHZ && fw_cfg.psram_mhz == FW_MEM_SAFE && fw_cfg.flash_mhz == FW_MEM_SAFE;
}

// frank-sdk sets voltage, flash timing and the clock in a safe order; the
// board file's flash read delay at its own clock and flash speed, the rule's
// at any other
static void set_clocks(int cpu, int psram, int flash) {
    const unsigned v = cpu >= 444 ? VREG_VOLTAGE_1_65 : VREG_VOLTAGE_1_50;
    int rx = -1;
#if defined(FRANK_BOARD_FLASH_RXDELAY) && defined(FRANK_BOARD_FLASH_MHZ)
    if (cpu == FRANK_BOARD_CPU_MHZ && flash >= FRANK_BOARD_FLASH_MHZ) rx = FRANK_BOARD_FLASH_RXDELAY;
#endif
    xip_cache_clean_all();   // nothing written back to the PSRAM at the new timing but new data
    if (!frank_clocks_apply((unsigned)cpu, v, (unsigned)flash, rx)) printf("clocks: %d MHz cannot be made\n", cpu);
    frank_psram_retime((unsigned)psram);
    frank_console_reclock();
}

// a pattern and its inverse over a block of the PSRAM, past the cache
#define TEST_BYTES (256u * 1024u)
static bool psram_test(void) {
    uint32_t *buf = frank_psram_malloc(TEST_BYTES);
    if (!buf) return true;   // nothing to test with
    volatile uint32_t *u = (volatile uint32_t *)((uintptr_t)buf - FRANK_PSRAM_BASE + FRANK_PSRAM_NOCACHE);
    bool ok = true;
    for (uint32_t inv = 0; inv < 2 && ok; inv++) {
        for (unsigned i = 0; i < TEST_BYTES / 4; i++) u[i] = (i * 0x9E3779B9u + 0x5A5A0F0Fu) ^ -inv;
        for (unsigned i = 0; i < TEST_BYTES / 4 && ok; i++) ok = u[i] == ((i * 0x9E3779B9u + 0x5A5A0F0Fu) ^ -inv);
    }
    xip_cache_invalidate_range((uintptr_t)buf - XIP_BASE, TEST_BYTES);
    free(buf);
    return ok;
}

// watchdog scratch 3 (frank-sdk keeps 0, 5 and 6): a start on trial
#define SCRATCH 3
#define TRYING 0x57310001u   // "W1"


// "~C audio auto|hdmi|speaker|headphones|hat~": the sound output from the
// next start, saved (the bench)
static void cmd_audio(const char *args) {
    int k = 0;
    while (k < FW_AUDIO_COUNT && strcmp(args, audio_names[k])) k++;
    if (!strcmp(args, "analog")) k = FW_AUDIO_AUTO;
    if (k == FW_AUDIO_COUNT) {
        printf("audio: %s (audio auto|hdmi|speaker|headphones|hat)\n", audio_names[fw_cfg.audio]);
        return;
    }
    fw_cfg.audio = k;
    printf("audio: %s from the next start, %s\n", audio_names[k], write() ? "saved" : "NOT saved");
}

// the bench, without a keyboard or a board that hangs: "~C dvi~" is DEL at
// power-on (frank-sdk's forced DVI); "~C hang~" restarts as a start that
// hung at the chosen clocks would
static void cmd_dvi(const char *a) {
    (void)a;
    frank_video_force_dvi();
}
static void cmd_hang(const char *a) {
    (void)a;
    printf("hang: restarting with the trial mark set\n");
    watchdog_hw->scratch[SCRATCH] = TRYING;
    frank_reboot_clean(false);
}

#if WAR_BENCH
static void cmd_rm(const char *a) { printf("RM %s: %d\n", a, (int)f_unlink(a)); }
/* core 0's stack: how far down it has been written since boot, roughly: the
 * lowest word that is not zero */
static void cmd_stack(const char *a) {
    (void)a;
    extern uint32_t __StackBottom, __StackTop;
    const uint32_t *p = &__StackBottom;
    while (p < &__StackTop && !*p) p++;
    printf("core 0 stack: %u of %u bytes\n", (unsigned)((&__StackTop - p) * 4), (unsigned)((&__StackTop - &__StackBottom) * 4));
}
#endif

bool fw_cfg_boot(void) {
#if WAR_BENCH
    frank_console_add("rm", cmd_rm, "PATH: a file or an empty folder of the card (the bench)");
    frank_console_add("stack", cmd_stack, "core 0's stack use (the bench)");
#endif
    const uint32_t mark = watchdog_hw->scratch[SCRATCH];
    watchdog_hw->scratch[SCRATCH] = 0;
    load();
    frank_console_add("audio", cmd_audio, "auto|hdmi|speaker|headphones|hat: the sound output from the next start (saved)");
    frank_console_add("dvi", cmd_dvi, "as DEL held at power-on: DVI, the sound and clocks to their defaults (saved)");
    frank_console_add("hang", cmd_hang, "restart as a start that hung at the chosen clocks (the bench)");
    fw_cfg.cpu_mhz = fw_cfg_fit_cpu(fw_cfg.cpu_mhz);
    if (fw_cfg.psram_mhz > fw_cfg_psram_top()) fw_cfg.psram_mhz = fw_cfg_psram_top();
    if (fw_cfg.flash_mhz > fw_cfg_flash_top()) fw_cfg.flash_mhz = fw_cfg_flash_top();
    if (is_safe()) return false;
    if (mark == TRYING) {
        printf("clocks: the last start at %d / %d / %d MHz did not finish: back to %d / %d / %d\n", fw_cfg.cpu_mhz,
               fw_cfg.psram_mhz, fw_cfg.flash_mhz, FRANK_CPU_MHZ, FW_MEM_SAFE, FW_MEM_SAFE);
        safe_clocks();
        fw_clocks_reverted = true;
        write();
        return false;
    }
    watchdog_hw->scratch[SCRATCH] = TRYING;   // a hang from here: the safe clocks next time
    frank_watchdog_start(8000);
    guard_armed = true;
    set_clocks(fw_cfg.cpu_mhz, fw_cfg.psram_mhz, fw_cfg.flash_mhz);
    if (!psram_test()) {
        printf("clocks: the PSRAM failed its test at %d MHz: back to %d / %d / %d\n", fw_cfg.psram_mhz,
               FRANK_CPU_MHZ, FW_MEM_SAFE, FW_MEM_SAFE);
        set_clocks(FRANK_CPU_MHZ, FW_MEM_SAFE, FW_MEM_SAFE);
        safe_clocks();
        fw_clocks_reverted = true;
        write();
    }
    printf("clocks: %lu / %d / %d MHz (CPU / PSRAM / flash at most)\n", (unsigned long)(clock_get_hz(clk_sys) / 1000000),
           fw_cfg.psram_mhz, fw_cfg.flash_mhz);
    return true;   // the SD card's SPI clock moved: mount it again
}

// DEL held at power-on (frank-sdk forced DVI): the sound on the board's
// output and the clocks 504 / 126 / 126 from the next start, saved, so the
// next boots start in DVI too
void fw_cfg_dvi_check(void) {
    static bool done;
    if (done || !frank_video_dvi_forced()) return;
    done = true;
    fw_cfg.audio = FW_AUDIO_AUTO;
    fw_cfg_default_clocks();
    printf("DEL at power-on: DVI, the sound on the board's output, the clocks %d / %d / %d MHz: %s\n", fw_cfg.cpu_mhz,
           fw_cfg.psram_mhz, fw_cfg.flash_mhz, write() ? "saved" : "NOT saved");
}

void fw_cfg_boot_ok(void) {
    frank_boot_ok();  // frank-sdk's boot guard: this boot counts as good
    if (!guard_armed) return;
    guard_armed = false;
    watchdog_hw->scratch[SCRATCH] = 0;   // the clocks work
    frank_watchdog_start(16000);  // the platform's period again
}

void fw_cfg_apply_picture(void) {
    int x = fw_cfg.shift_x, y = fw_cfg.shift_y;
    x = x < -32 ? -32 : x > 32 ? 32 : x;
    y = y < -32 ? -32 : y > 32 ? 32 : y;
    video_set_geometry(fw_cfg.stretch, x, y);
    video_show_fps = fw_cfg.show_fps;
}
