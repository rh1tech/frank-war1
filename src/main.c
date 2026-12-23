/*
 * frank-war1 — the start: the card and its settings, the clocks, the
 * picture, the menus; then the game, until it is quit (which restarts the
 * board: the engine never runs twice).
 *
 * The clocks at power-on, the flash's Quad Enable, the PSRAM and the heap
 * are frank-sdk's (its constructor, before main).
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ff.h"
#include "frank/input.h"
#include "frank/platform.h"
#include "frank/storage.h"
#include "frank/video.h"
#include "frank_game.h"
#include "fw_bench.h"
#include "fw_cfg.h"
#include "fw_sound.h"
#include "fw_ui.h"
#include "fw_video.h"
#include "pico/stdlib.h"

#define DATA_DIR "/war1"

/* over the restart: an error for the menus to show, arguments for the game */
static struct {
    uint32_t mark;
    char text[252];
} note __attribute__((section(".uninitialized_data.war_note")));
#define NOTE_ERROR 0x50455252u
#define NOTE_ARGS 0x50415247u

static void __attribute__((noreturn)) restart(uint32_t mark, const char *text) {
    if (text) {
        snprintf(note.text, sizeof note.text, "%s", text);
        note.mark = mark;
    }
    stdio_flush();
    frank_reboot_clean(false);
    for (;;) tight_loop_contents();
}

void fw_quit(const char *error) {
    if (error) printf("quit: %s\n", error);
    restart(NOTE_ERROR, error);
}

void fw_launch(const char *args) {
    printf("start: %s\n", args);
    restart(NOTE_ARGS, args);
}

/* the words of s, cut up in place */
static int words(char *s, char **argv, int max) {
    int n = 0;
    for (char *p = strtok(s, " \t\r\n"); p && n < max; p = strtok(NULL, " \t\r\n")) argv[n++] = p;
    return n;
}

int main(void) {
    frank_init("frank-war1", FRANK_VERSION);
    const uint32_t mark = note.mark;
    note.mark = 0;
    note.text[sizeof note.text - 1] = 0;

    /* the card first: the settings may change the clocks, which has to
     * happen before the picture and the sound start */
    FRESULT fr = frank_sd_mount();
    if (fr == FR_OK && fw_cfg_boot()) {
        f_unmount("");
        fr = frank_sd_mount();
    }
    if (!frank_psram_size()) {
        printf("frank-war1: no PSRAM answered: the game needs it\n");
        for (;;) {
            frank_watchdog_feed();
            frank_console_poll(NULL, NULL);
            sleep_ms(10);
        }
    }

    video_set_tv_pal(fw_cfg.tv_pal);
    video_init();
    /* HDMI only when the sound goes to it: the menus are plain DVI too, or a
     * DVI monitor that refuses the data islands shows nothing before a game */
    frank_video_set_dvi(fw_cfg.audio != FW_AUDIO_HDMI);
    printf("video: %s\n", frank_video_backend());
    fw_cfg_apply_picture();
    fw_ui_init();
    fw_bench_init();
    if (fr != FR_OK)
        fw_ui_error("No SD card", "The SD card did not mount.", "Put in a FAT32 or exFAT card with the game's DATA.WAR.",
                    "Restart once the card is in", false);
    frank_input_init();

    if (mark == NOTE_ERROR) fw_ui_error("The game stopped", note.text, NULL, "Any key restarts the board", true);
    FILINFO fi;
    if (f_stat(DATA_DIR "/DATA.WAR", &fi) != FR_OK || f_chdir(DATA_DIR) != FR_OK)
        fw_ui_error("DATA.WAR not found", "Copy DATA.WAR of Warcraft: Orcs & Humans (DOS)", "to the folder war1 of the SD card.",
                    "Any key tries again", true);

    static char *argv[16];
    static char line[256];
    int argc = 0;
    argv[argc++] = "war1";
    bool replay = false;
    if (mark == NOTE_ARGS && note.text[0] == '@') {
        /* a recording, from the logo as on the host, or as its "#!" says */
        char *speed = strchr(note.text, ' ');
        if (speed) *speed++ = 0;
        replay = plat_replay_start(note.text + 1, speed ? (uint32_t)atoi(speed) : 1);
        FIL f;
        if (replay && f_open(&f, note.text + 1, FA_READ) == FR_OK) {
            if (f_gets(line, sizeof line, &f) && !strncmp(line, "#!", 2)) argc += words(line + 2, argv + argc, 14);
            f_close(&f);
        }
    } else if (mark == NOTE_ARGS) {
        argc += words(note.text, argv + argc, 14);
    } else if (!fw_cfg.intro) {
        argv[argc++] = "--skip-intro";
    }
    fw_ui_start(fw_clocks_reverted ? "Clocks reset: the last start failed" : NULL, mark != NOTE_ARGS);

    fw_sound_init();
    const int r = war_main(argc, argv);
    printf("the game ended (%d)\n", r);
    fw_quit(r ? "The game could not start (is DATA.WAR the full game's?)" : NULL);
}
