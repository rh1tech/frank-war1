/*
 * frank-war1 — the menus in the firmware's flow (see fw_ui.h), and the
 * settings they show.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "fw_ui.h"

#include <stdio.h>
#include <string.h>

#include "frank/audio.h"
#include "frank/platform.h"
#include "frank/video.h"
#include "frank_game.h"
#include "fw_cfg.h"
#include "fw_sound.h"
#include "fw_video.h"
#include "hardware/clocks.h"
#include "hardware/structs/qmi.h"
#include "pico/stdlib.h"
#include "ui/ingame.h"
#include "ui/page.h"
#include "ui/settings_ui.h"
#include "ui/ui_core.h"
#include "ui/welcome.h"

#ifndef FRANK_VERSION
#define FRANK_VERSION "?"
#endif
#define BOARD FRANK_BOARD_ID
#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

static bool restart_asked;  /* new clocks: from a fresh start */

/* ---- the firmware's own settings ---- */

#define PICTURE(name) \
    static int get_##name(void) { return fw_cfg.name; } \
    static void set_##name(int v) { fw_cfg.name = v; fw_cfg_apply_picture(); }
PICTURE(shift_x)
PICTURE(shift_y)
PICTURE(stretch)
PICTURE(show_fps)

static bool crt_offered(void) { return video_crt_available(); }
static void crt_apply(void) { video_set_crt(fw_cfg.crt, fw_cfg.crt_strength); }
static int get_crt(void) { return fw_cfg.crt; }
static void set_crt(int v) { fw_cfg.crt = v; crt_apply(); }
static bool crt_on(void) { return crt_offered() && fw_cfg.crt != FW_CRT_OFF; }
static int get_crt_strength(void) { return fw_cfg.crt_strength; }
static void set_crt_strength(int v) { fw_cfg.crt_strength = v; crt_apply(); }

/* the clocks: the safe ones first (the image's, 66, 66); the PSRAM's and
 * flash's tops the board's; a CPU clock its picture cannot take is not
 * offered (PIO HDMI: 504 only) */
static const int cpu_mhz[] = {378, 504};
static const int mem_mhz[] = {66, 84, 100, 126, 168};
static int index_of(const int *a, int n, int v) {
    for (int i = 0; i < n; i++)
        if (a[i] == v) return i;
    return n - 1;
}
static int get_cpu(void) { return index_of(cpu_mhz, 2, fw_cfg.cpu_mhz); }
static void set_cpu(int v) { fw_cfg.cpu_mhz = cpu_mhz[v]; }
static bool cpu_ok(int v) { return fw_cfg_fit_cpu(cpu_mhz[v]) == cpu_mhz[v]; }
static int get_psram(void) { return index_of(mem_mhz, 5, fw_cfg.psram_mhz); }
static void set_psram(int v) { fw_cfg.psram_mhz = mem_mhz[v]; }
static bool psram_ok(int v) { return mem_mhz[v] <= fw_cfg_psram_top(); }
static int get_flash(void) { return index_of(mem_mhz, 5, fw_cfg.flash_mhz); }
static void set_flash(int v) { fw_cfg.flash_mhz = mem_mhz[v]; }
static bool flash_ok(int v) { return mem_mhz[v] <= fw_cfg_flash_top(); }
static bool cpu_changeable(void) { return !FW_CPU_FIXED && cpu_ok(0); }
static void reset_clocks(void) { fw_cfg_default_clocks(); }
static void set_audio(int v) { fw_cfg.audio = v; }
/* the outputs this board has. The HAT by its board file, not by asking the
 * bus: its I2C pins may be the PS/2 port (Z0), probed while it runs. */
static bool audio_ok(int v) {
    switch (v) {
    case FW_AUDIO_AUTO: return true;
    case FW_AUDIO_HDMI: return frank_audio_available(FRANK_AUDIO_HDMI);
    case FW_AUDIO_SPEAKER: return frank_audio_available(FRANK_AUDIO_SPEAKER);
    case FW_AUDIO_HEADPHONES: return frank_audio_available(FRANK_AUDIO_HEADPHONES);
#ifdef FRANK_HAS_AUDIO_HAT
    case FW_AUDIO_HAT: return true;
#endif
    default: return false;
    }
}
/* an output this image has not (HDMI on a VGA or composite image, the card's
 * ini written by the HDMI one) shows as AUTO, which is what plays; the ini
 * keeps it until another is chosen */
static int get_audio(void) { return audio_ok(fw_cfg.audio) ? fw_cfg.audio : FW_AUDIO_AUTO; }
static bool is_composite(void) { return !strcmp(frank_video_backend(), "composite"); }
static int get_tv(void) { return fw_cfg.tv_pal; }
static void set_tv(int v) { fw_cfg.tv_pal = v; }

static const char *version_text(void) {
    static char buf[48];
    snprintf(buf, sizeof buf, "v%s  \xC2\xB7  %s", FRANK_VERSION, BOARD);
    return buf;
}
static const char *clocks_text(void) {
    static char buf[48];
    const unsigned sys = (unsigned)(clock_get_hz(clk_sys) / 1000000);
    const unsigned m1 = (qmi_hw->m[1].timing & QMI_M1_TIMING_CLKDIV_BITS) >> QMI_M1_TIMING_CLKDIV_LSB;
    const unsigned m0 = (qmi_hw->m[0].timing & QMI_M0_TIMING_CLKDIV_BITS) >> QMI_M0_TIMING_CLKDIV_LSB;
    snprintf(buf, sizeof buf, "%u / %u / %u MHz", sys, m1 ? sys / m1 : 0, m0 ? sys / m0 : 0);
    return buf;
}

/* ---- the items ---- */

static const char *const layout_opts[] = {"US", "UK", "German", "French"};
static const char *const cpu_opts[] = {"378 MHz", "504 MHz"};
static const char *const audio_opts[] = {"Board", "HDMI", "Speaker", "Headphones", "HAT"};
static const char *const tv_opts[] = {"NTSC", "PAL"};
static const char *const mem_opts[] = {"66 MHz", "84 MHz", "100 MHz", "126 MHz", "168 MHz"};
static const char *const crt_opts[] = {"Off", "Scanlines", "Aperture grille"};
static const char *const side_opts[] = {"Humans", "Orcs"};

#define CLOCK_HELP " From the next start (the board restarts on leaving Settings). A start that hangs comes back at the safe clocks."

static const si_item_t picture[] = {
    {"CRT effect", SI_RADIO, 0, 2, crt_opts, crt_offered, .get = get_crt, .set = set_crt,
     .help = "A tube monitor's look on the game: dark lines between the picture's lines, and with the grille its red, "
             "green and blue stripes. HDMI on the HSTX boards."},
    {"Scanlines", SI_INT, 0, 10, .visible = crt_on, .get = get_crt_strength, .set = set_crt_strength,
     .help = "How dark the lines between the picture's lines are."},
    {"Full height", SI_BOOL, .get = get_stretch, .set = set_stretch,
     .help = "The game's 200 lines over the whole screen, as a VGA monitor showed them. Off: 1:1, black above and "
             "below."},
    {"FPS counter", SI_BOOL, .get = get_show_fps, .set = set_show_fps, .help = "Pictures a second, top right."},
    {"Shift across", SI_INT, -32, 32, .get = get_shift_x, .set = set_shift_x,
     .help = "Moves the game's picture, for a TV that cuts its edges off."},
    {"Shift down", SI_INT, -32, 32, .get = get_shift_y, .set = set_shift_y, .help = "Moves the game's picture up or down."},
    {"TV system", SI_RADIO, 0, 1, tv_opts, is_composite, .get = get_tv, .set = set_tv,
     .help = "Composite: the TV's colour system. From the next start."},
};

static const si_item_t sound[] = {
    {"Output", SI_RADIO, 0, 4, audio_opts, NULL, audio_ok, .get = get_audio, .set = set_audio,
     .help = "Board: its DAC, a HAT or PWM (the picture plain DVI). HDMI: in the cable. Speaker, Headphones: the "
             "board's codec. From leaving the menu. DEL held at power-on: Board."},
    {"Effects volume", SI_INT, 0, 10, .var = &fw_cfg.fx_volume, .help = "Voices, swords, spells and buildings."},
    {"Music volume", SI_INT, 0, 10, .var = &fw_cfg.music_volume, .help = "The AdLib's music."},
};

static const si_item_t controls[] = {
    {"Mouse speed", SI_INT, 0, 10, .var = &fw_cfg.mouse, .help = "How far the game's pointer goes. 5 is the usual."},
    {"Invert up/down", SI_BOOL, .var = &fw_cfg.mouse_invert, .help = "On: the pointer follows the hand. Off: for a mouse that goes the wrong way."},
    {"Left-handed", SI_BOOL, .var = &fw_cfg.left_handed, .help = "The mouse's left and right buttons swapped, in the game."},
    {"Keyboard layout", SI_RADIO, 0, 3, layout_opts, .var = &fw_cfg.keyboard,
     .help = "Where the letters are: the game's orders have a letter each."},
    {"Gamepad pointer", SI_INT, 0, 10, .var = &fw_cfg.pad_speed,
     .help = "Its speed. Left stick or D-pad: the pointer; A, B: the mouse's buttons; right stick: the map; X Esc, "
             "Y Enter, L1 Shift, R1 Ctrl; Start: this menu."},
    {"Dead zone", SI_INT, 5, 60, .var = &fw_cfg.dead_zone, .help = "Percent of the sticks' travel that does nothing."},
};

/* ---- a mission from its start ---- */

static int side, mission = 1;
static void start_mission(void) {
    char args[48];
    snprintf(args, sizeof args, "--race %s --mission %d", side ? "orc" : "human", mission);
    fw_cfg_save();
    fw_launch(args);
}
static const si_item_t missions[] = {
    {"Side", SI_RADIO, 0, 1, side_opts, .var = &side, .help = "The Humans of Azeroth, or the Orcish Horde."},
    {"Mission", SI_INT, 1, 12, .var = &mission, .help = "Of the campaign's twelve. The ones after it follow as you win."},
    {"Start it", SI_ACTION, .run = start_mission,
     .help = "Now, from its briefing. The mission being played is lost: this version of the game saves nothing."},
};

static si_item_t system_items[] = {
    {"CPU clock", SI_RADIO, 0, 1, cpu_opts, cpu_changeable, cpu_ok, .get = get_cpu, .set = set_cpu,
     .help = "The processor's speed (504 by default)." CLOCK_HELP},
    {"PSRAM clock", SI_RADIO, 0, 4, mem_opts, NULL, psram_ok, .get = get_psram, .set = set_psram,
     .help = "At most: the game's memory (126 by default)." CLOCK_HELP},
    {"Flash clock", SI_RADIO, 0, 4, mem_opts, NULL, flash_ok, .get = get_flash, .set = set_flash,
     .help = "At most: the firmware's memory (126 by default)." CLOCK_HELP},
    {"Default clocks", SI_ACTION, .run = reset_clocks, .help = "504 / 126 / 126 MHz from the next start."},
    {"Welcome screen", SI_BOOL, .var = &fw_cfg.welcome, .help = "The battlefield at dusk when the board starts."},
    {"Introduction", SI_BOOL, .var = &fw_cfg.intro, .help = "The game's own logo and story before its title."},
    {"Clocks now", SI_INFO, .text = clocks_text, .help = "CPU, PSRAM and flash, as they run."},
    {"Version", SI_INFO, .text = version_text,
     .help = "frank-war1: Warcraft: Orcs & Humans (war1) for the FRANK boards. rh1.tech"},
};

static const si_cat_t cats[] = {
    {"Picture", picture, COUNT(picture), NULL},
    {"Sound", sound, COUNT(sound), NULL},
    {"Controls", controls, COUNT(controls), NULL},
    {"Missions", missions, COUNT(missions), NULL},
    {"System", system_items, COUNT(system_items), NULL},
};
static const char *key_name(int u) { (void)u; return ""; }
static int key_from_hid(int hid) { return hid; }

/* ---- the settings screen ---- */

static void run_settings(int first) {
    const int cpu = fw_cfg.cpu_mhz, psram = fw_cfg.psram_mhz, flash = fw_cfg.flash_mhz, tv = fw_cfg.tv_pal;
    static const settings_ui_ctx_t ctx = {
        .board = BOARD, .version = FRANK_VERSION, .cats = cats, .ncats = COUNT(cats),
        .key_name = key_name, .key_from_hid = key_from_hid,
    };
    settings_ui_run(&ctx, first);
    if (!fw_cfg.mouse) fw_cfg.mouse = 1;
    if (!fw_cfg.pad_speed) fw_cfg.pad_speed = 1;
    fw_cfg_save();
    if (fw_cfg.cpu_mhz != cpu || fw_cfg.psram_mhz != psram || fw_cfg.flash_mhz != flash || fw_cfg.tv_pal != tv)
        restart_asked = true;
    if (restart_asked) {
        printf("settings: new clocks, restarting\n");
        fw_quit(NULL);
    }
}

/* ---- before the game ---- */

void fw_ui_init(void) {
    ui_init();
    fw_inject_init();
}

static void screen_on(void) {
    if (!video_set_ui(true)) printf("menus: no 640x480 on this output\n");
}

/* what the game reads of DATA.WAR before its first picture: the bar's length */
#define LOAD_BYTES 1530000u
#define BAR_X 170
#define BAR_Y 262
#define BAR_W 300
#define BAR_H 18
static bool loading;
static uint32_t loading_since;
static int bar_done;

static void loading_page(void) {
    theme_load_palette();
    gfx_target(ui_back);
    page_draw(BOARD, FRANK_VERSION);
    text_draw_center(&font_title, GFX_W / 2, 220, "Loading", RAMP_ACCENT);
    page_frame(BAR_X - 6, BAR_Y - 6, BAR_W + 12, BAR_H + 12);
    gfx_fill(BAR_X, BAR_Y, BAR_W, BAR_H, C_BAR);
    text_level_max(9);
    text_draw_center(&font_small, GFX_W / 2, UI_FOOTER_Y + 30, "F12 in the game: menu and settings", RAMP_CHROME);
    text_level_max(15);
    gfx_target(NULL);
    ui_mouse_show(false);
    ui_show(0);
    ui_present();
    ui_fade_in(8);
    bar_done = 0;
    loading = true;
    loading_since = ui_hal_ms();
}

void fw_ui_loading(void) {
    if (!loading) return;
    frank_watchdog_feed();
    const uint32_t n = frank_io_bytes < LOAD_BYTES ? frank_io_bytes : LOAD_BYTES;
    const int w = (int)((uint64_t)n * BAR_W / LOAD_BYTES);
    if (w <= bar_done) return;
    uint8_t *fb = ui_hal_fb();
    for (int y = 0; y < BAR_H; y++)
        memset(fb + (BAR_Y + y) * GFX_W + BAR_X + bar_done, y < 3 ? C_GOLD : y > BAR_H - 4 ? C_ACCENT_DARK : C_ACCENT, (size_t)(w - bar_done));
    bar_done = w;
}

void fw_ui_loaded(void) {
    if (!loading) return;
    loading = false;
    printf("loaded: %lu KB read in %lu ms\n", (unsigned long)(frank_io_bytes >> 10), (unsigned long)(ui_hal_ms() - loading_since));
    ui_fade_out(8);
    video_set_ui(false);
    video_game_start();
    video_set_crt(fw_cfg.crt, fw_cfg.crt_strength);
}

void fw_ui_start(const char *notice, bool welcome) {
    screen_on();
    fw_cfg_boot_ok();   /* the menus are up: the clocks work */
    if (welcome && (fw_cfg.welcome || notice)) {
        if (welcome_run(BOARD, FRANK_VERSION, clocks_text(), notice)) run_settings(0);
    }
    loading_page();
}

void fw_ui_error(const char *title, const char *line1, const char *line2, const char *hint, bool again) {
    printf("%s: %s %s\n", title, line1, line2 ? line2 : "");
    screen_on();
    fw_cfg_boot_ok();
    theme_load_palette();
    gfx_target(ui_back);
    page_draw(BOARD, FRANK_VERSION);
    text_draw_center(&font_title, GFX_W / 2, 180, title, RAMP_ACCENT);
    text_draw_center(&font_body, GFX_W / 2, 230, line1, RAMP_TEXT);
    if (line2) text_draw_center(&font_body, GFX_W / 2, 256, line2, RAMP_TEXT);
    if (hint) text_draw_center(&font_small, GFX_W / 2, UI_FOOTER_Y + 30, hint, RAMP_CHROME);
    gfx_target(NULL);
    ui_mouse_show(false);
    ui_show(0);
    ui_present();
    ui_fade_in(12);
    ui_input_flush();
    for (;;) {
        ui_hal_wait_vblank();
        const uint32_t in = ui_input(NULL);
        if (again && (in & ~UI_BTN_MOUSE || ui_clicked)) fw_quit(NULL);
    }
}

/* ---- over the game ---- */

void fw_ui_ingame(void) {
    static uint8_t *shot;   /* PSRAM, kept */
    static uint8_t rgb[256][3];
    if (!shot) shot = ui_hal_alloc(GAME_W * GAME_H);
    if (!shot) return;
    video_shown_copy(shot);
    memcpy(rgb, video_shown_rgb(), sizeof rgb);
    if (video_set_ui(true)) {
        const ingame_ctx_t ic = {.shot = shot, .rgb = (const uint8_t (*)[3])rgb};
        for (;;) {
            const ig_result_t r = ingame_menu(&ic);
            if (r == IG_QUIT) fw_quit(NULL);
            if (r == IG_RESUME) break;
            run_settings(r == IG_MISSION ? 3 : 0);
        }
    }
    video_set_ui(false);
    video_restore(shot);
    fw_sound_reopen();
    crt_apply();
}
