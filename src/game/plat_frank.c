/*
 * frank-war1 — plat.h on the board: the picture (fw_video.c), the
 * keyboards, mice and pads (frank-sdk), the sound and the OPL2 music on
 * core 1, time from the microsecond timer.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Audio runs in two halves. war1 mixes its sounds in an SDL-style callback
 * that walks the game's entity lists; upstream calls it from SDL's audio
 * thread, racing the game. Here it is called on core 0 between frames
 * (plat_present, once per frame) for as many 11025 Hz samples as the time
 * since the last call needs, into a ring. Core 1 (plat_mix, from
 * fw_sound.c) takes them from the ring, upsamples them to the OPL's 49716 Hz
 * and adds the music. war1's MIDI events (tsf calls,
 * port/tsf_frank.h) are queued with their position in the 11025 Hz stream
 * and played when core 1 gets there, so music stays in step with the sound.
 */
#include "plat.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pico/stdlib.h"
#include "hardware/sync.h"

#include "ff.h"
#include "frank/input.h"
#include "frank/platform.h"
#include "frank_game.h"
#include "fw_cfg.h"
#include "fw_ui.h"
#include "fw_video.h"
#include "opl_war.h"

/* ----------------------------------------------------------------- replay */

static int cur_x = PLAT_W / 2, cur_y = PLAT_H / 2;
static void audio_generate(void);

/* A recording from the host (host/plat_host.c, WAR_RECORD): input events
 * at the frames they happened, and the game's state hash every second.
 * With the game on the fixed 1/60 s step and the sound generated per frame,
 * the board plays the same game; the hashes show it does. */
extern bool war_fixedStep;
extern uint32_t war_stateHash(void *context);
extern void *war_context;
static FIL replay_file;
static bool replaying;
static uint32_t replay_frames;          /* frames shown since the replay began */
/* Campaign replays (the console's `campaign`): played from the menus, each
 * level by its recording /war1/L<level>.txt, its frames counted from
 * the level's start, with the random state its own start had. */
static bool campaign_on;
static uint32_t replay_base;            /* replay_frames when the level began */
/* As the host reads its scripts (host/plat_host.c: fgets into 256 bytes, at
 * most 199 characters of a command's arguments): the agent games were
 * recorded so, and a longer line plays the same only if read the same. */
static char replay_line[256];
/* Fast play (the console's `speed`, fast replays): the game on its fixed
 * 1/60 s step draws one frame in `replay_speed`; the display's 60 Hz then
 * paces it at that many times the speed (if the CPU keeps up). Silent (the
 * sound is still made: the game depends on it). */
static uint32_t replay_speed = 1;
static uint32_t frames_counted;   /* frames since the speed was set */
static bool frame_drawn = true;
static uint32_t frames_generated; /* audio_generate(), fixed step */
static uint64_t gen_done;
static int game_rate;
static long replay_line_frame = -1;
static uint32_t replay_hashes, replay_bad, replay_first_bad;
static uint64_t replay_t0;

void plat_campaign(bool on) {
    campaign_on = on;
    printf("campaign replays %s\n", on ? "on: /war1/L<level>.txt" : "off");
}

void plat_level_begin(int levelInfoIndex) {
    extern void fsdl_setRngState(uint64_t s);
    if (!campaign_on) return;
    char path[40];
    snprintf(path, sizeof(path), "/war1/L%d.txt", levelInfoIndex);
    if (replaying) f_close(&replay_file);
    replaying = f_open(&replay_file, path, FA_READ) == FR_OK;
    replay_line_frame = -1;
    replay_base = replay_frames;
    if (!war_fixedStep) plat_set_speed(replay_speed);
    fsdl_setRngState(0x853c49e6748fea9bull);   /* fsdl.c's start: as --mission */
    printf("campaign: level %d, %s%s\n", levelInfoIndex, path, replaying ? "" : " (none)");
}

static void plat_replay_set_speed(uint32_t speed) {
    replay_speed = speed ? speed : 1;
    frames_counted = 0;
}

/* Normal play at `speed` times: the fixed step from now on, its sound clock
 * taking over where the real-time one is. */
void plat_set_speed(uint32_t speed) {
    if (!war_fixedStep && game_rate) frames_generated = (uint32_t)(gen_done * 60u / (uint64_t)game_rate);
    war_fixedStep = true;
    plat_replay_set_speed(speed);
    printf("speed: %lux\n", (unsigned long)replay_speed);
}

static bool started;

bool plat_draw_frame(void) {
    extern bool fsdl_input_edge;
    if (!started) {
        /* the first frame: the loading page goes, the block is the game's */
        started = true;
        fw_ui_loaded();
    }
    frame_drawn = replay_speed <= 1 || (frames_counted + 1) % replay_speed == 0 || fsdl_input_edge;
    fsdl_input_edge = false;
    return frame_drawn;
}

bool plat_replay_start(const char *path, uint32_t speed) {
    plat_replay_set_speed(speed);
    if (f_open(&replay_file, path, FA_READ) != FR_OK) {
        printf("replay: cannot open %s\n", path);
        return false;
    }
    replaying = true;
    war_fixedStep = true;
    replay_t0 = time_us_64();
    printf("replay: %s at %lux\n", path, (unsigned long)replay_speed);
    return true;
}

static void replay_end(void) {
    const uint64_t us = time_us_64() - replay_t0;
    f_close(&replay_file);
    replaying = false;
    replay_speed = 1;
    frames_counted = 0;
    printf("replay: done, %lu frames in %lu.%01lu s = %lu.%01lu fps; state hashes %lu/%lu matched",
           (unsigned long)replay_frames, (unsigned long)(us / 1000000u), (unsigned long)(us / 100000u % 10u),
           (unsigned long)(us ? (uint64_t)replay_frames * 1000000u / us : 0),
           (unsigned long)(us ? (uint64_t)replay_frames * 10000000u / us % 10u : 0),
           (unsigned long)(replay_hashes - replay_bad), (unsigned long)replay_hashes);
    if (replay_bad) printf(", first difference at frame %lu", (unsigned long)replay_first_bad);
    printf("\n");
}

static void replay_frame(void) {
    if (!replaying) return;
    replay_frames++;
    for (;;) {
        if (replay_line_frame < 0) {
            if (!f_gets(replay_line, sizeof(replay_line), &replay_file)) {
                if (campaign_on) {
                    /* the level's orders are done: the player clicks on */
                    f_close(&replay_file);
                    replaying = false;
                    printf("campaign: recording done at frame %lu\n", (unsigned long)(replay_frames - replay_base));
                    return;
                }
                replay_end();
                return;
            }
            if (replay_line[0] == '#' || replay_line[0] == '\n') continue;
            replay_line_frame = strtol(replay_line, NULL, 10);
        }
        if ((long)(replay_frames - replay_base) < replay_line_frame) return;
        char cmd[8] = "", b = 'L', st[8] = "";
        int x = 0, y = 0;
        unsigned u1 = 0, u2 = 0;
        sscanf(replay_line, "%*ld %7s", cmd);
        /* (the rest of a line longer than the host reads may hold no space) */
        const char *sp = strchr(replay_line, ' ');
        const char *args = sp ? strchr(sp + 1, ' ') : NULL;
        args = args ? args + 1 : "";
        if (!strcmp(cmd, "move") && sscanf(args, "%d %d", &x, &y) == 2) {
            cur_x = x; cur_y = y;
            fsdl_mouse_move(x, y);
        } else if ((!strcmp(cmd, "down") || !strcmp(cmd, "up")) && sscanf(args, " %c %d %d", &b, &x, &y) == 3) {
            cur_x = x; cur_y = y;
            fsdl_mouse_button(b == 'R' ? 3 : b == 'M' ? 2 : 1, cmd[0] == 'd', x, y);
        } else if (!strcmp(cmd, "keym") && sscanf(args, "%u %u %7s", &u1, &u2, st) == 3) {
            fsdl_key((uint8_t)u1, (uint8_t)u2, !strcmp(st, "down"));
        } else if (!strcmp(cmd, "char")) {
            fsdl_text((char)atoi(args));
        } else if (!strcmp(cmd, "hash")) {
            const uint32_t want = (uint32_t)strtoul(args, NULL, 16), got = war_stateHash(war_context);
            replay_hashes++;
            if (got != want) {
                if (!replay_bad) {
                    replay_first_bad = replay_frames;
                    printf("replay: frame %lu state %08lx, recorded %08lx: diverged\n",
                           (unsigned long)replay_frames, (unsigned long)got, (unsigned long)want);
                }
                replay_bad++;
            }
        } else if (!strcmp(cmd, "ai")) {
            /* an agent game's orders (tools/agent/replays) */
            extern void wai_debug(void *ctx, const char *cmd);
            char a[200];
            snprintf(a, sizeof(a), "%s", args);
            a[strcspn(a, "\n")] = 0;
            wai_debug(war_context, a);
        } else if (!strcmp(cmd, "quit")) {
            replay_end();
            return;
        }
        replay_line_frame = -1;
    }
}

/* ------------------------------------------------------------------ video */

static uint64_t t_start;

bool plat_init(void) {
    t_start = time_us_64();
    /* The game's cursor sits at 0,0 until the mouse first moves: on the
     * screen's corner, where it edge-scrolls the map to its corner (all fog)
     * when no mouse is plugged in or it has not moved yet. Start it where
     * the board's cursor is, mid-screen. */
    fsdl_mouse_move(cur_x, cur_y);
    return true;
}

uint16_t *plat_backbuffer(void) {
    return video_draw();
}

uint32_t plat_frames(void) { return frames_counted; }

uint16_t *plat_present(void) {
    if (frame_drawn) video_present();
    frames_counted++;
    /* the game's sound for this frame: here, at the same point in the frame
     * as on the host (the callback ends sounds, which the game sees) */
    audio_generate();
    replay_frame();
    return video_draw();
}

/* ------------------------------------------------------------------- time */

/* The F12 menu stops the game: its clock and its sound's clock skip the time
 * the menu was open, and core 1 plays silence meanwhile (the music resumes
 * where it was). */
static volatile bool paused;
static uint64_t paused_at;
static uint64_t gen_t0;

void plat_pause(bool on) {
    if (on == paused) return;
    if (on) {
        paused_at = time_us_64();
        paused = true;
    } else {
        const uint64_t d = time_us_64() - paused_at;
        t_start += d;
        gen_t0 += d;
        paused = false;
    }
}

uint64_t plat_time_ns(void) {
    return (time_us_64() - t_start) * 1000ull;
}

void plat_sleep_ms(uint32_t ms) {
    if (ms) {   /* the mouse read meanwhile: its reports come one for each request */
        const absolute_time_t until = make_timeout_time_ms(ms);
        do frank_input_poll();
        while (!time_reached(until));
    } else tight_loop_contents();
}

/* ------------------------------------------------------------------ input */

#define HID_F12 0x45

/* HID usages 0x04..0x38, unshifted and shifted (US) */
static const char keys_us[] = "abcdefghijklmnopqrstuvwxyz1234567890\r\x1b\b\t -=[]\\\\;'`,./";
static const char keys_us_shift[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ!@#$%^&*()\r\x1b\b\t _+{}||:\"~<>?";

/* the letters that sit elsewhere: German, French */
static uint8_t layout_usage(uint8_t u) {
    if (fw_cfg.keyboard == 2) return u == 0x1C ? 0x1D : u == 0x1D ? 0x1C : u;
    if (fw_cfg.keyboard == 3) switch (u) {
        case 0x04: return 0x14;
        case 0x14: return 0x04;
        case 0x1A: return 0x1D;
        case 0x1D: return 0x1A;
        case 0x33: return 0x10;   /* m */
        case 0x10: return 0x36;   /* , */
        case 0x36: return 0x33;   /* ; */
    }
    return u;
}

static bool menu_asked;
static uint8_t kbd_mods;

static void key_event(uint8_t u, uint8_t mods, bool down) {
    fsdl_key(u, mods, down);
    if (down && !(mods & 0x55) && u >= 4 && u <= 0x38) {
        const char c = (mods & 0x22 ? keys_us_shift : keys_us)[u - 4];
        if (c >= ' ') fsdl_text(c);
    }
}

static void move_to(int x, int y) {
    cur_x = x < 0 ? 0 : x >= PLAT_W ? PLAT_W - 1 : x;
    cur_y = y < 0 ? 0 : y >= PLAT_H ? PLAT_H - 1 : y;
    fsdl_mouse_move(cur_x, cur_y);
}

/* one button's state from the mouse and the pads together */
static void buttons_to(uint32_t now) {
    static uint32_t was;
    static const uint8_t id[3] = {1, 3, 2};   /* fsdl's: left, right, middle */
    for (int i = 0; i < 3; i++)
        if ((now ^ was) >> i & 1) fsdl_mouse_button(id[i], now >> i & 1, cur_x, cur_y);
    was = now;
}

/* HID counts per screen pixel, in 1/16, by the setting */
static const uint8_t mouse_div16[11] = { 0, 64, 48, 40, 32, 24, 20, 16, 13, 11, 9 };

static uint32_t mouse_poll(void) {
    static int32_t acc_x, acc_y;
    static uint8_t mb;
    int dx = 0, dy = 0, wheel = 0;
    frank_input_mouse(&dx, &dy, &wheel, &mb);
    if (dx || dy) {
        const int div = mouse_div16[fw_cfg.mouse < 1 ? 5 : fw_cfg.mouse];
        acc_x += dx * 16;
        acc_y += (fw_cfg.mouse_invert ? -dy : dy) * 16;
        move_to(cur_x + acc_x / div, cur_y + acc_y / div);
        acc_x %= div;
        acc_y %= div;
    }
    const uint32_t b = mb & 7;
    return fw_cfg.left_handed ? (b & 4) | (b & 1) << 1 | (b >> 1 & 1) : b;
}

/* The pads: the left stick and the D-pad move the pointer, A and B are the
 * mouse's buttons, the right stick scrolls (the arrow keys), L1 and R1 are
 * Shift and Ctrl, X is Esc, Y Enter; Back, Start and Home the F12 menu. */
static uint32_t pad_keys_poll(void) {
    static uint32_t was, key_was;
    static uint32_t t_last;
    static float fx, fy;
    const uint32_t now_us = time_us_32();
    float dt = (float)(now_us - t_last) * 1e-6f;
    t_last = now_us;
    if (dt > 0.1f) dt = 0.1f;
    int8_t ax[4];
    frank_input_pad_axes(0, ax);
    uint32_t p = frank_input_pad(0) | frank_input_pad(1) | fw_inject_pad();
    const int dead = fw_cfg.dead_zone * 127 / 100;
    float v[2] = {0, 0};
    for (int i = 0; i < 2; i++) {
        const int a = ax[i] < 0 ? -ax[i] : ax[i];
        if (a > dead) {
            const float k = (float)(a - dead) / (float)(127 - dead);
            v[i] = (ax[i] < 0 ? -1.0f : 1.0f) * k * k;
        }
    }
    static float held;                /* the D-pad speeds up while it is held */
    if (p & (FRANK_PAD_UP | FRANK_PAD_DOWN | FRANK_PAD_LEFT | FRANK_PAD_RIGHT)) {
        held += dt;
        const float k = held < 0.15f ? 0.2f : held < 0.8f ? 0.2f + (held - 0.15f) : 0.85f;
        if (p & FRANK_PAD_LEFT) v[0] = -k;
        if (p & FRANK_PAD_RIGHT) v[0] = k;
        if (p & FRANK_PAD_UP) v[1] = -k;
        if (p & FRANK_PAD_DOWN) v[1] = k;
    } else {
        held = 0;
    }
    if (v[0] != 0 || v[1] != 0) {
        const float speed = 50.0f * (float)fw_cfg.pad_speed * dt;
        fx += v[0] * speed;
        fy += v[1] * speed;
        const int ix = (int)fx, iy = (int)fy;
        fx -= (float)ix;
        fy -= (float)iy;
        if (ix || iy) move_to(cur_x + ix, cur_y + iy);
    }
    /* the keys the pads hold */
    static const struct { uint32_t bit; uint8_t hid; } map[] = {
        {FRANK_PAD_L1, 0xE1}, {FRANK_PAD_R1, 0xE0}, {FRANK_PAD_WEST, 0x29}, {FRANK_PAD_NORTH, 0x28},
    };
    uint32_t k = 0;
    for (unsigned i = 0; i < 4; i++)
        if (p & map[i].bit) k |= 1u << i;
    if (ax[2] > 60) k |= 1u << 4;
    if (ax[2] < -60) k |= 1u << 5;
    if (ax[3] > 60) k |= 1u << 6;
    if (ax[3] < -60) k |= 1u << 7;
    static const uint8_t arrows[4] = {0x4F, 0x50, 0x51, 0x52};
    const uint8_t mods = (uint8_t)(kbd_mods | (k & 1 ? 0x02 : 0) | (k & 2 ? 0x01 : 0));
    for (int i = 0; i < 8; i++)
        if ((k ^ key_was) >> i & 1) fsdl_key(i < 4 ? map[i].hid : arrows[i - 4], mods, k >> i & 1);
    key_was = k;
    if (p & ~was & (FRANK_PAD_START | FRANK_PAD_SELECT | FRANK_PAD_HOME)) menu_asked = true;
    was = p;
    return (p & (FRANK_PAD_SOUTH | FRANK_PAD_R2) ? 1u : 0) | (p & (FRANK_PAD_EAST | FRANK_PAD_L2) ? 2u : 0);
}

/* ---- the bench's hands (fw_bench.c) ---- */

static uint32_t bench_buttons, bench_click;
static struct { uint8_t hid, mods; bool on; uint32_t up_ms; } bench_key;

void plat_bench_mouse(int x, int y, int button, int how) {
    const uint32_t bit = button == 3 ? 2u : button == 2 ? 4u : 1u;
    move_to(x, y);
    if (how == 1) bench_click |= bit;
    if (how == 2) bench_buttons |= bit;
    if (how == 3) bench_buttons &= ~bit;
}
void plat_bench_key(uint8_t hid, uint8_t mods, uint32_t ms) {
    if (hid == HID_F12) {
        menu_asked = true;
        return;
    }
    bench_key.hid = hid, bench_key.mods = mods, bench_key.on = true;
    bench_key.up_ms = to_ms_since_boot(get_absolute_time()) + ms;
    key_event(hid, mods, true);
}
void plat_bench_type(const char *s) {
    for (; *s; s++) fsdl_text(*s);
}
static uint32_t bench_poll(void) {
    if (bench_key.on && (int32_t)(to_ms_since_boot(get_absolute_time()) - bench_key.up_ms) >= 0) {
        bench_key.on = false;
        key_event(bench_key.hid, bench_key.mods, false);
    }
    const uint32_t b = bench_buttons | bench_click;
    bench_click = 0;
    return b;
}

static void menu_if_asked(void) {
    if (!menu_asked) return;
    menu_asked = false;
    buttons_to(0);
    plat_pause(true);
    fw_ui_ingame();
    fsdl_frame_lost();           /* the menu's picture was in the frame's memory */
    plat_pause(false);
    frank_key_t ev;
    while (frank_input_key(&ev)) {}
}

void plat_poll(void) {
    frank_watchdog_feed();
    frank_crumb_tick();
    frank_console_poll(NULL, NULL);
    frank_prof_dump_if_done();
    frank_input_poll();
    fw_cfg_dvi_check();
    frank_key_t ev;
    if (replaying) {
        /* the recording is the input; of the player's only F12 is taken */
        while (frank_input_key(&ev))
            if (ev.key == HID_F12 && ev.down) menu_asked = true;
        int d;
        uint8_t b;
        frank_input_mouse(&d, &d, &d, &b);
        menu_if_asked();
        return;
    }
    while (frank_input_key(&ev)) {
        kbd_mods = ev.modifiers;
        if (ev.key == HID_F12) {
            /* F12: the menu, never the game's */
            if (ev.down) menu_asked = true;
            continue;
        }
        key_event(layout_usage(ev.key), ev.modifiers, ev.down);
    }
    buttons_to(mouse_poll() | pad_keys_poll() | bench_poll());
    menu_if_asked();
}

/* ------------------------------------------------------------------ audio */

/* Ring of the game's 11025 Hz mono samples, core 0 -> core 1. */
#define RING 4096u   /* ~370 ms */
static int16_t ring[RING];
static volatile uint32_t ring_w, ring_r;   /* sample counts, wrap freely */
static bool audio_on;

/* MIDI events, core 0 -> core 1, stamped with their ring position. */
#define MIDIQ 512u
static struct { uint32_t pos; uint8_t st, a, b; } midiq[MIDIQ];
static volatile uint32_t midi_w, midi_r;
static uint32_t midi_pos;     /* core 0: position of the events being queued */

void plat_midi_event(uint8_t status, uint8_t a, uint8_t b) {
    if (midi_w - midi_r >= MIDIQ) return;
    const uint32_t i = midi_w % MIDIQ;
    midiq[i].pos = midi_pos;
    midiq[i].st = status;
    midiq[i].a = a;
    midiq[i].b = b;
    __dmb();
    midi_w++;
}

void plat_midi_advance(int samples) {
    midi_pos += (uint32_t)samples;
}

void plat_midi_reset(void) {
    plat_midi_event(0xFF, 0, 0);   /* all notes off, on core 1 */
}

bool plat_audio_open(int freq) {
    game_rate = freq;
    gen_t0 = time_us_64();
    gen_done = 0;
    audio_on = true;
    return true;
}

void plat_audio_lock(void) {}
void plat_audio_unlock(void) {}

/* Core 0, once a frame: the game's sound up to now (plus a little lead),
 * as much as the ring holds. On the fixed step (replays) the amount is the
 * frame count's, exactly as on the host, and the callback runs for all of
 * it even when the ring is full (it ends sounds: the game depends on it). */

static void audio_generate(void) {
    if (!audio_on) return;
    uint64_t due;
    if (war_fixedStep) {
        frames_generated++;
        due = (uint64_t)frames_generated * (uint64_t)game_rate / 60u;
    } else {
        due = (time_us_64() - gen_t0) * (uint64_t)game_rate / 1000000u + (uint64_t)game_rate / 15u;
    }
    static int16_t scratch[512];
    while (gen_done < due) {
        const uint32_t free = RING - (ring_w - ring_r);
        uint32_t n = (uint32_t)(due - gen_done);
        if (n > free) n = free;
        const uint32_t w = ring_w % RING;
        if (n > RING - w) n = RING - w;
        if (!n) {
            if (!war_fixedStep) {
                /* Ring full (core 1 behind): drop the debt rather than burst later. */
                gen_done = due;
                break;
            }
            n = (uint32_t)(due - gen_done);
            if (n > 512) n = 512;
            fsdl_audio_render(scratch, (int)n);   /* heard by nobody */
            gen_done += n;
            continue;
        }
        midi_pos = ring_w;
        fsdl_audio_render(&ring[w], (int)n);
        __dmb();
        ring_w += n;
        gen_done += n;
    }
}

/* Core 1. */
static uint32_t phase_q16;        /* position between two game samples */
static uint32_t step_q16;         /* game samples per output sample */
static int16_t last_sample;

static void midi_apply(uint32_t upto) {
    while (midi_r != midi_w) {
        const uint32_t i = midi_r % MIDIQ;
        if ((int32_t)(midiq[i].pos - upto) > 0) break;
        if (midiq[i].st == 0xFF) opl_war_reset();
        else opl_war_midi(midiq[i].st, midiq[i].a, midiq[i].b);
        __dmb();
        midi_r++;
    }
}

void plat_mix(int16_t *out, uint32_t frames) {
    if (paused || replay_speed > 1 || !game_rate) {
        memset(out, 0, frames * 4);
        return;
    }
    if (!step_q16) step_q16 = (uint32_t)(((uint64_t)game_rate << 16) / OPL_WAR_RATE);
    const int gain = fw_cfg.fx_volume * 256 / 10;
    for (uint32_t i = 0; i < frames; i++) {
        /* linear interpolation between the last and the next game sample */
        int32_t s = 0;
        if (ring_r != ring_w) {
            const int32_t a = last_sample, b = ring[ring_r % RING];
            s = a + (((b - a) * (int32_t)(phase_q16 >> 1)) >> 15);
            phase_q16 += step_q16;
            while (phase_q16 >= 65536u && ring_r != ring_w) {
                phase_q16 -= 65536u;
                last_sample = ring[ring_r % RING];
                ring_r++;
            }
        }
        out[2 * i] = out[2 * i + 1] = (int16_t)((s * gain) >> 8);
    }
    midi_apply(ring_r);
    opl_war_mix(out, frames, fw_cfg.music_volume);
}

/* ------------------------------------------------------------------ locks */

/* The game runs on core 0 only (audio included, see above): no contention. */
static int dummy_mutex;
void *plat_mutex_create(void) { return &dummy_mutex; }
void plat_mutex_lock(void *m) { (void)m; }
void plat_mutex_unlock(void *m) { (void)m; }
void plat_mutex_destroy(void *m) { (void)m; }

/* -------------------------------------------------------------------- log */

void plat_log(int priority, const char *line) {
    static const char tag[] = "?TVDIWEC";
    printf("[%c] %s\n", priority >= 0 && priority < 8 ? tag[priority] : '?', line);
}

void plat_quit(void) {
    fw_quit(NULL);
}
