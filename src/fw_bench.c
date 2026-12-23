/*
 * frank-war1 — the bench's console commands (see fw_bench.h)
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "fw_bench.h"

#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "frank/platform.h"
#include "frank_game.h"
#include "fw_cfg.h"
#include "fw_video.h"
#include "pico/stdlib.h"

/* since the last time it was asked */
static void cmd_fps(const char *a) {
    (void)a;
    static uint32_t t0, frames0, shown0, vs0, us0, full0;
    const uint32_t t = time_us_32(), f = plat_frames(), s = video_stat.frames, v = video_frame_count();
    const float dt = (float)(t - t0) * 1e-6f;
    const uint32_t shown = s - shown0;
    printf("fps: %.1f game, %.1f shown, %.1f output; %lu colours, %lu frames had too many; colours take %lu us\n",
           (double)((float)(f - frames0) / dt), (double)((float)shown / dt), (double)((float)(v - vs0) / dt),
           (unsigned long)video_stat.colours, (unsigned long)(video_stat.full - full0),
           (unsigned long)(shown ? (video_stat.us - us0) / shown : 0));
    t0 = t, frames0 = f, shown0 = s, vs0 = v, us0 = video_stat.us, full0 = video_stat.full;
}

static void cmd_replay(const char *a) {
    char *end;
    const long n = strtol(a, &end, 10);
    const long speed = strtol(end, NULL, 10);
    char line[48];
    if (n > 0) snprintf(line, sizeof line, "@/war1/replay%ld.txt %ld", n, speed < 1 ? 1 : speed);
    else snprintf(line, sizeof line, "@/war1/replay.txt %ld", speed < 1 ? 1 : speed);
    fw_launch(line);
}
static void cmd_start(const char *a) { fw_launch(*a ? a : "--skip-intro"); }
static void cmd_speed(const char *a) { plat_set_speed((uint32_t)atoi(a)); }
static void cmd_campaign(const char *a) { plat_campaign(strcmp(a, "off") != 0); }

static void cmd_mouse(const char *a) {
    int x = 0, y = 0;
    char b = 'L', how[8] = "";
    const int n = sscanf(a, "%d %d %c %7s", &x, &y, &b, how);
    if (n < 2) return;
    plat_bench_mouse(x, y, b == 'R' ? 3 : b == 'M' ? 2 : 1, n < 3 ? 0 : !strcmp(how, "down") ? 2 : !strcmp(how, "up") ? 3 : 1);
}
static void cmd_key(const char *a) {
    char *end;
    const unsigned long k = strtoul(a, &end, 16);
    const unsigned long mods = strtoul(end, NULL, 16);
    plat_bench_key((uint8_t)k, (uint8_t)mods, 80);
}
static void cmd_type(const char *a) { plat_bench_type(a); }
static void cmd_heap(const char *a) {
    (void)a;
    extern size_t war_heap_report(char *buf, size_t n);
    static char zones[512];
    war_heap_report(zones, sizeof zones);
    printf("%s\n", zones);
}
static void cmd_stack(const char *a) {
    (void)a;
    extern uint32_t __StackBottom, __StackTop;
    const uint32_t *p = &__StackBottom;
    while (p < &__StackTop && !*p) p++;
    printf("core 0 stack: %u of %u bytes\n", (unsigned)((&__StackTop - p) * 4), (unsigned)((&__StackTop - &__StackBottom) * 4));
}
/* "set NAME VALUE": a setting of the picture or the sound, now, not saved */
static void cmd_cfg(const char *a) {
    char name[16];
    int v;
    if (sscanf(a, "%15s %d", name, &v) != 2) return;
    if (!strcmp(name, "stretch")) fw_cfg.stretch = v;
    else if (!strcmp(name, "fps")) fw_cfg.show_fps = v;
    else if (!strcmp(name, "shift_x")) fw_cfg.shift_x = v;
    else if (!strcmp(name, "shift_y")) fw_cfg.shift_y = v;
    else if (!strcmp(name, "fx")) fw_cfg.fx_volume = v;
    else if (!strcmp(name, "music")) fw_cfg.music_volume = v;
    else if (!strcmp(name, "crt")) video_set_crt(fw_cfg.crt = v, fw_cfg.crt_strength);
    else if (!strcmp(name, "cpu") || !strcmp(name, "audio")) {   /* saved, a restart */
        if (name[0] == 'c') fw_cfg.cpu_mhz = v;
        else fw_cfg.audio = v;
        fw_cfg_save();
        fw_quit(NULL);
    }
    fw_cfg_apply_picture();
}

void fw_bench_init(void) {
    frank_console_add("fps", cmd_fps, "frames a second since the last fps, and the picture's colours");
    frank_console_add("replay", cmd_replay, "[N [SPEED]]: restart and replay /war1/replay.txt (or replayN.txt)");
    frank_console_add("start", cmd_start, "ARGS: restart the game with them (--race orc --mission 3)");
    frank_console_add("speed", cmd_speed, "N: the game N times faster, one frame in N drawn, silent");
    frank_console_add("campaign", cmd_campaign, "[off]: each level entered plays by /war1/L<level>.txt");
    frank_console_add("mouse", cmd_mouse, "X Y [L|R|M [down|up]]: the pointer, a click there");
    frank_console_add("key", cmd_key, "HEX [MODS]: a key's HID usage, tapped (45: the F12 menu)");
    frank_console_add("type", cmd_type, "TEXT: as typed (the cheats)");
    frank_console_add("heap", cmd_heap, "the game's memory zones");
    frank_console_add("stack", cmd_stack, "core 0's stack use");
    frank_console_add("cfg", cmd_cfg, "stretch|fps|shift_x|shift_y|fx|music|crt VALUE: now, not saved; cpu|audio VALUE: saved, a restart");
}
