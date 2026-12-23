/*
 * frank-war1 — the picture (see fw_video.h)
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "fw_video.h"

#include <stdio.h>
#include <string.h>

#include "font6x8.h"
#include "frank/platform.h"
#include "frank/video.h"
#include "hardware/sync.h"
#include "pico/stdlib.h"

#define W FRANK_VIDEO_W
#define H FRANK_VIDEO_H
#define UI_W 640
#define UI_H 480

void (*volatile video_core1_work)(void);

fw_block_t fw_block __attribute__((aligned(8)));

static int front_idx;                      /* of fw_block.game.shown */
static uint8_t *volatile front;            /* on the screen; NULL: black */
static uint8_t *volatile next_front;       /* from the next blank */
static volatile uint32_t frames;
static int shift_x;
static int16_t row_of[H];                  /* a screen row's picture row, -1: black */

static uint8_t rgb[256 * 3], rgb_shown[256 * 3];
static bool pal_dirty;
static unsigned ncolours = 1;              /* numbers given; 0 is none (its entry black) */

static volatile bool ui_on;
static bool crt_ok;
static const uint8_t *ui_rgb;              /* the menus' colours (ui_hal_pico.c keeps them) */

/* An output without 640x480 (the one-pin composite: 320x240) shows the menus
 * halved: core 1 makes each row from two of theirs ahead of the interrupt, the
 * brightest of each 2x2, so thin light text stays */
#if FRANK_VIDEO_OUT_CVBS
#define UI_HALF 1
#define RING 16
static volatile bool ui_half;
static uint8_t ui_lum[256];
static uint8_t ring[RING][W] __attribute__((aligned(4)));
static volatile int32_t ring_row[RING];
static volatile int32_t last_row = -1;
#else
#define UI_HALF 0
#endif

static const uint8_t *__not_in_flash_func(row_cb)(uint32_t row) {
    if (ui_on) {
#if UI_HALF
        if (ui_half) {
            last_row = (int32_t)row;
            return ring_row[row % RING] == (int32_t)row ? ring[row % RING] : NULL;
        }
#endif
        return row < UI_H ? fw_block.ui.screen + row * UI_W : NULL;
    }
    const uint8_t *fb = front;
    if (!fb || row >= H || row_of[row] < 0) return NULL;   /* black */
    return fb + row_of[row] * GAME_W;
}

static void __not_in_flash_func(vsync_cb)(void) {
    frames++;
#if UI_HALF
    last_row = -1;
#endif
    uint8_t *n = next_front;
    if (!n) return;
    front = n;
    __dmb();
    next_front = NULL;
}

#if UI_HALF
static void __not_in_flash_func(half_rows)(void) {
    for (int k = 0; k < RING - 1; k++) {
        const int row = (int)((last_row + 1 + k) % H), s = row % RING;
        if (ring_row[s] == row) continue;
        ring_row[s] = -1;
        __dmb();
        const uint8_t *a = fw_block.ui.screen + 2 * row * UI_W, *b = a + UI_W;
        uint8_t *d = ring[s];
        for (int x = 0; x < W; x++, a += 2, b += 2) {
            uint8_t p = a[0], r = b[0];
            if (ui_lum[a[1]] > ui_lum[p]) p = a[1];
            if (ui_lum[b[1]] > ui_lum[r]) r = b[1];
            d[x] = ui_lum[r] > ui_lum[p] ? r : p;
        }
        __dmb();
        ring_row[s] = row;
    }
    /* the menus draw on their screen all the time: a row not on its way out
     * is made again the next time round */
    for (int s = 0; s < RING; s++) {
        const int32_t d = ring_row[s] - last_row;
        if (ring_row[s] >= 0 && (d < 0 || d >= RING)) ring_row[s] = -1;
    }
}
#endif

static void __not_in_flash_func(core1_idle)(void) {
#if UI_HALF
    if (ui_on && ui_half) half_rows();
#endif
    void (*work)(void) = video_core1_work;
    if (work) work();
}

static void core1_main(void) { frank_video_run(core1_idle); }

void video_init(void) {
    video_set_geometry(false, 0, 0);
#if UI_HALF
    for (int s = 0; s < RING; s++) ring_row[s] = -1;
#endif
    frank_video_init();
    frank_video_set_row_callback(row_cb);
    frank_video_set_vsync_callback(vsync_cb);
    crt_ok = frank_video_set_crt(FRANK_CRT_SCANLINES, 5) && frank_video_set_crt(FRANK_CRT_OFF, 5);
    frank_launch_core1(core1_main);
}

void video_set_tv_pal(bool pal) { frank_video_set_composite_pal(pal); }

uint32_t video_frame_count(void) { return frames; }

bool video_wait_vsync(void) {
    const uint32_t f = frames;
    const absolute_time_t until = make_timeout_time_ms(50);
    while (frames == f)
        if (time_reached(until)) return false;
    return true;
}

/* ---- the game's picture ---- */

void video_set_geometry(bool stretch, int sx, int sy) {
    (void)sx;
    for (int y = 0; y < H; y++) {
        const int s = y - sy;
        const int r = s < 0 || s >= H ? -1 : stretch ? s * GAME_H / H : s - (H - GAME_H) / 2;
        row_of[y] = (int16_t)(r < 0 || r >= GAME_H ? -1 : r);
    }
    shift_x = sx;
}

static void colours_fresh(void) {
    memset(fw_block.game.lut, 0, sizeof fw_block.game.lut);
    memset(rgb, 0, sizeof rgb);
    ncolours = 1;
    pal_dirty = true;
}

void video_game_start(void) {
    memset(&fw_block, 0, sizeof fw_block);
    colours_fresh();
    next_front = NULL;
    front_idx = 0;
    front = fw_block.game.shown[0];
}

static void wait_flip(void) {
    const absolute_time_t until = make_timeout_time_ms(50);   /* a frame is 16.7 ms */
    while (next_front)
        if (time_reached(until)) {   /* no scan-out: take the picture anyway */
            front = next_front;
            next_front = NULL;
        }
}

/* ---- the numbers ---- */

video_stat_t video_stat;
static bool too_many;          /* this frame alone has more than 255 colours */

static inline uint8_t up5(uint32_t v) { return (uint8_t)(v << 3 | v >> 2); }

/* a colour (15 bits: R 14:10, G 9:5, B 4:0) that has no number yet: the next
 * one, or 0 when they are all given */
static unsigned number_for(uint32_t k) {
    const int r = up5(k >> 10 & 31), g = up5(k >> 5 & 31), b = up5(k & 31);
    unsigned n = ncolours;
    if (n < 256) {
        ncolours++;
        rgb[n * 3] = (uint8_t)r, rgb[n * 3 + 1] = (uint8_t)g, rgb[n * 3 + 2] = (uint8_t)b;
        pal_dirty = true;
    } else {
        if (!too_many) return 0;
        int best = 1 << 30;
        for (unsigned i = 1; i < 256; i++) {
            const int dr = r - rgb[i * 3], dg = g - rgb[i * 3 + 1], db = b - rgb[i * 3 + 2];
            const int d = 3 * dr * dr + 4 * dg * dg + 2 * db * db;
            if (d < best) best = d, n = i;
        }
    }
    fw_block.game.lut[k] = (uint8_t)n;
    return n;
}

/* the drawn frame as numbers, two pixels at a time; false: out of numbers */
static bool __not_in_flash_func(to_numbers)(uint8_t *out) {
    const uint32_t *s = (const uint32_t *)fw_block.game.draw;
    const uint8_t *const lut = fw_block.game.lut;
    uint32_t *d = (uint32_t *)out;
    for (int i = 0; i < GAME_W * GAME_H / 4; i++, s += 2) {
        const uint32_t w = s[0], v = s[1];
        const uint32_t a = (w >> 1 & 0x7FE07FE0u) | (w & 0x001F001Fu), b = (v >> 1 & 0x7FE07FE0u) | (v & 0x001F001Fu);
        unsigned p = lut[a & 0xFFFF], q = lut[a >> 16], r = lut[b & 0xFFFF], t = lut[b >> 16];
        if (__builtin_expect(!p || !q || !r || !t, 0)) {
            if (!(p = lut[a & 0xFFFF]) && !(p = number_for(a & 0xFFFF))) return false;
            if (!(q = lut[a >> 16]) && !(q = number_for(a >> 16))) return false;
            if (!(r = lut[b & 0xFFFF]) && !(r = number_for(b & 0xFFFF))) return false;
            if (!(t = lut[b >> 16]) && !(t = number_for(b >> 16))) return false;
        }
        *d++ = p | q << 8 | r << 16 | t << 24;
    }
    return true;
}

/* ---- the frame counter: how many pictures went up in the last second ---- */

bool video_show_fps;
static char fps_text[12];

static void fps_count(void) {
    static uint32_t t0, n;
    n++;
    const uint32_t now = to_ms_since_boot(get_absolute_time());
    if (now - t0 < 1000) return;
    snprintf(fps_text, sizeof fps_text, "%lu FPS", (unsigned long)((n * 1000 + (now - t0) / 2) / (now - t0)));
    t0 = now;
    n = 0;
}

/* into the drawn frame: it takes the picture's shift and numbers with it */
static void fps_put(int x, int y, uint16_t c) {
    for (const char *s = fps_text; *s; s++, x += 6)
        for (int r = 0; r < 8; r++)
            for (int k = 0; k < 6; k++)
                if (font6x8[*s - 32][r] & (0x80 >> k)) fw_block.game.draw[(y + r) * GAME_W + x + k] = c;
}

/* the settings' shift across, done on the drawn frame: the game draws all of
 * it again */
static void shift_row(uint16_t *p) {
    const int sx = shift_x, n = GAME_W - (sx < 0 ? -sx : sx);
    memmove(p + (sx > 0 ? sx : 0), p - (sx < 0 ? sx : 0), (size_t)n * 2);
    memset(sx > 0 ? p : p + n, 0, (size_t)(GAME_W - n) * 2);
}

void video_present(void) {
    fps_count();
    if (video_show_fps && fps_text[0]) {
        const int x = GAME_W - 3 - 6 * (int)strlen(fps_text);
        fps_put(x + 1, 3, 0);
        fps_put(x, 2, 0xFFFF);
    }
    if (shift_x)
        for (int y = 0; y < GAME_H; y++) shift_row(fw_block.game.draw + y * GAME_W);
    wait_flip();
    const uint32_t t0 = time_us_32();
    uint8_t *d = fw_block.game.shown[front_idx ^ 1];
    if (!to_numbers(d)) {      /* the numbers used up over the frames before: from the start */
        colours_fresh();
        too_many = false;
        if (!to_numbers(d)) {
            too_many = true;
            to_numbers(d);
            video_stat.full++;
        }
    }
    video_stat.us += time_us_32() - t0;
    video_stat.colours = ncolours - 1;
    video_stat.frames++;
    if (pal_dirty) {   /* the output shows it from the blank the picture goes up at */
        pal_dirty = false;
        memcpy(rgb_shown, rgb, sizeof rgb);
        frank_video_set_palette(rgb, 3);
    }
    front_idx ^= 1;
    __dmb();
    next_front = d;
}

const uint8_t *video_shown_rgb(void) { return rgb_shown; }
void video_shown_copy(uint8_t *dst) {
    wait_flip();
    memcpy(dst, front, GAME_W * GAME_H);
}

void video_restore(const uint8_t *src) {
    video_game_start();
    memcpy(fw_block.game.shown[0], src, GAME_W * GAME_H);
    frank_video_set_palette(rgb_shown, 3);
}

/* ---- the menus' 640x480 ---- */

bool video_set_ui(bool on) {
    if (on == ui_on) return true;
    /* black over the change: its frame shows the other mode's rows */
    static const uint8_t black[256 * 3];
    frank_video_set_palette(black, 3);
    video_wait_vsync();
    const bool half = on && !frank_video_set_mode(UI_W, UI_H);
    if ((half || !on) && !frank_video_set_mode(W, H)) return false;
#if UI_HALF
    ui_half = half;
    for (int s = 0; s < RING; s++) ring_row[s] = -1;
#else
    if (half) return false;
#endif
    ui_on = on;
    video_wait_vsync();
    return true;
}

void video_set_ui_palette(const uint8_t *p) {
    ui_rgb = p;
#if UI_HALF
    for (int i = 0; i < 256; i++) ui_lum[i] = (uint8_t)((p[i * 3] * 77 + p[i * 3 + 1] * 150 + p[i * 3 + 2] * 29) >> 8);
#endif
    frank_video_set_palette(p, 3);
}

/* PIO HDMI's 640x480 tables: the block past the menus' screen */
void *frank_video_hires_memory(size_t n) { return n <= FW_HIRES_BYTES ? fw_block.ui.hires : NULL; }

/* ---- the CRT look ---- */

bool video_crt_available(void) { return crt_ok; }

bool video_set_crt(int mode, int strength) {
    if (!frank_video_set_crt(mode, strength)) return false;
    /* its tables from the colours shown now */
    if (mode) frank_video_set_palette(ui_on && ui_rgb ? ui_rgb : rgb_shown, 3);
    return true;
}
