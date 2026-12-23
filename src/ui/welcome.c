/*
 * frank-war1 — the welcome screen (see welcome.h): a piece of the game's
 * land from above, a road through a leafy wood: one still picture; WARCRAFT
 * in chiselled letters over it.
 *
 * ui_bg holds the letters and the text over C_HOLE; the map (320x240, each
 * pixel 2x2) is drawn into the holes (spans[]: where they are).
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "welcome.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui_core.h"
#include "warlogo.h"

/* the map's colours, in the art entries */
#define T_GRASS 0
#define N_GRASS 14
#define T_DIRT 14
#define N_DIRT 14
#define T_TREE 28
#define N_TREE 16
#define T_BARK 44
#define N_BARK 4
#define T_ROCK 48
#define N_ROCK 6
#define C_HOLE (ART_BASE + 87)

#define LOGO_FRANK_Y 20
#define LOGO_Y 74
#define SUB_Y 222
#define FOOT1_Y 444
#define FOOT2_Y 464
#define FRAMES 600
#define COLS (GFX_W / 2)
#define ROWS (GFX_H / 2)

static uint32_t hash2(int x, int y) {
    uint32_t h = (uint32_t)x * 0x8DA6B343u ^ (uint32_t)y * 0xD8163841u;
    h ^= h >> 13;
    h *= 0x85EBCA6Bu;
    return h ^ (h >> 16);
}
static int lim(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static const uint8_t bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

static uint8_t mark[ROWS * COLS / 8] UI_PSRAM_BSS;  /* shaded already */
static uint8_t pic[ROWS][COLS] UI_PSRAM_BSS;       /* the map */

/* ---- the map ---- */

static void dot(int x, int y, int base, int n, int t16) {
    if ((unsigned)x < COLS && (unsigned)y < ROWS) pic[y][x] = (uint8_t)(base + lim((t16 + bayer[y & 3][x & 3]) >> 4, 0, n - 1));
}
/* smooth noise, 0..1, its features `s` pixels wide */
static float noise(float x, float y, float s, int seed) {
    x = x / s + 64, y = y / s + 64;
    const int ix = (int)x, iy = (int)y;
    float fx = x - ix, fy = y - iy;
    fx = fx * fx * (3 - 2 * fx), fy = fy * fy * (3 - 2 * fy);
#define N_AT(i, j) ((float)(hash2(ix + (i) + seed * 131, iy + (j)) & 255) / 255)
    return (N_AT(0, 0) * (1 - fx) + N_AT(1, 0) * fx) * (1 - fy) + (N_AT(0, 1) * (1 - fx) + N_AT(1, 1) * fx) * fy;
}
/* a shadow on the ground: each colour some tones down its own ramp */
static void shade(int x, int y, int by) {
    if ((unsigned)x >= COLS || (unsigned)y >= ROWS) return;
    const int c = pic[y][x], base = c < T_DIRT ? T_GRASS : T_DIRT;
    if (c < T_TREE) pic[y][x] = (uint8_t)(c - by < base ? base : c - by);
}

/* how much of the ground at x, y is bare earth: over 0 */
static float bare(int x, int y) {
    /* a road from the left below to the right above, and worn patches */
    const float way = 150 - 0.16f * (x - 160) + 22 * sinf(x * 0.021f + 0.6f), d = fabsf(y - way) / 17;
    const float road = 0.42f - 0.42f * d + (noise(x, y, 9, 23) - 0.5f) * 0.34f;
    const float worn = noise(x, y, 40, 21) * 0.62f + noise(x, y, 12, 22) * 0.26f - 0.60f;
    return road > worn ? road : worn;
}
/* the woods: over 0 */
static float wooded(int x, int y) {
    const float way = 150 - 0.16f * (x - 160) + 22 * sinf(x * 0.021f + 0.6f), d = fabsf(y - 6 - way);
    if (d < 25) return -1;
    const float u = (x - 160) / 160.0f;
    return (d - 25) / 110 + u * u * 0.5f + (noise(x, y, 40, 31) - 0.5f) * 0.9f - 0.40f;
}

/* a clod on the earth, or a hollow: lit, or dark, from the left above */
static void clod(int x, int y, int w, int up) {
    for (int i = 0; i < w; i++) {
        dot(x + i, y, T_DIRT, N_DIRT, up ? 176 - i * 8 : 44);
        dot(x + i + 1, y + 1, T_DIRT, N_DIRT, up ? 50 : 158);
    }
    if (up && w > 2)
        for (int i = 1; i < w; i++) dot(x + i, y - 1, T_DIRT, N_DIRT, 150);
}

/* a tuft of blades */
static void tuft(int x, int y, int h, int seed) {
    for (int k = -2; k <= 2; k++) {
        const int top = h - abs(k) + (int)(hash2(seed, k + 5) % 2);
        for (int j = 0; j < top; j++) dot(x + k + (j > 1 ? (k > 0) - (k < 0) : 0), y - j, T_GRASS, N_GRASS, 70 + j * 130 / h - k * 10);
    }
}

static void ground(void) {
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) {
            /* the two run into each other over a dozen pixels: patches, then single blades */
            const float b = bare(x, y) + (noise(x, y, 4, 7) - 0.5f) * 0.17f + (noise(x, y, 1.7f, 8) - 0.5f) * 0.13f;
            const int fine = (int)((noise(x, y, 2.2f, 5) - 0.5f) * 70) + (int)(hash2(x, y) % 40) - 20;
            if (b > 0) dot(x, y, T_DIRT, N_DIRT, 108 + (int)((noise(x, y, 34, 6) - 0.5f) * 26) + fine);
            else dot(x, y, T_GRASS, N_GRASS, 106 + (int)((noise(x, y, 26, 1) - 0.5f) * 60) + fine);
        }
    for (int i = 0; i < 2600; i++) {
        const int x = (int)(hash2(i, 11) % COLS), y = (int)(hash2(i, 12) % ROWS), k = (int)(hash2(i, 13) % 8);
        const float b = bare(x, y);
        if (b > 0.05f) {
            if (k < 6) clod(x, y, 1 + k / 2, i & 1);
        } else if (b > -0.05f ? k < 4 : k < 1) {
            tuft(x, y, 3 + k % 3, i);                              /* thick along the edge, here and there beyond */
        }
    }
}

static void rock(int cx, int cy, int r) {
    for (int y = -r; y <= r * 2 / 3; y++)
        for (int x = -r - 1; x <= r + 1; x++) {
            const float d = (float)(x * x) / ((r + 1.0f) * (r + 1)) + (float)(y * y) / (float)(r * r) + (noise(cx + x, cy + y, 3, 9) - 0.5f) * 0.4f;
            if (d < 1) dot(cx + x, cy + y, T_ROCK, N_ROCK, 50 - (x + y * 2) * 34 / r + (int)(hash2(cx + x, cy + y) % 16));
            else if (x > 0 && d < 1.7f) shade(cx + x, cy + y, 4);
        }
}

/* a broad leafy tree, its foot at x, y: a crown of round boughs, lit from the left above */
static void tree(int cx, int foot, int seed) {
    static const int8_t bough[7][3] = {{0, -9, 7}, {-6, -11, 5}, {6, -10, 5}, {-4, -17, 5}, {4, -17, 5}, {0, -21, 5}, {0, -14, 6}};
    for (int k = 0; k < 5; k++)
        for (int i = -1; i <= 1; i++) dot(cx + i, foot - k, T_BARK, N_BARK, 34 - (i + 1) * 14);
    for (int b = 0; b < 7; b++) {
        const int bx = cx + bough[b][0] + (int)(hash2(seed, b) % 3) - 1, by = foot + bough[b][1] + (int)(hash2(seed, b + 9) % 3) - 1, r = bough[b][2];
        for (int y = -r; y <= r; y++)
            for (int x = -r; x <= r; x++) {
                const float d = (float)(x * x + y * y) / (float)(r * r);
                if (d > 1.05f - 0.3f * (float)(hash2(bx + x, by + y) % 4) / 3) continue;
                float t = 0.50f - 0.34f * (float)(x + y * 1.5f) / r * 0.62f - 0.16f * d - (d > 0.72f && x + y > 0 ? 0.14f : 0);
                t += 0.12f * (float)(-bough[b][1] - 14) / 8;
                dot(bx + x, by + y, T_TREE, N_TREE, (int)(t * N_TREE * 16) + (int)(hash2(bx + x, by + y) % 56) - 28);
            }
    }
}
#define TREE_DX 15
#define TREE_DY 11
#define TREE_R 9

static void woods(void) {
    for (int pass = 0; pass < 2; pass++)                          /* their shadows first */
        for (int row = 0; row * TREE_DY < ROWS + 40; row++)
            for (int col = -1; col * TREE_DX < COLS + 20; col++) {
                const int seed = row * 64 + col + 1;
                const int x = col * TREE_DX + (row & 1) * TREE_DX / 2 + (int)(hash2(seed, 3) % 5) - 2, y = row * TREE_DY + (int)(hash2(seed, 4) % 5) - 2;
                if (wooded(x, y) <= 0) continue;
                if (pass) {
                    tree(x, y, seed);
                } else {
                    for (int j = -4; j <= 4; j++)
                        for (int i = -TREE_R; i <= TREE_R + 7; i++) {
                            const float u = (i - 3.5f) / (TREE_R + 3.5f), v = j / 4.5f;
                            if (u * u + v * v < 1 && (unsigned)(x + i) < COLS && (unsigned)(y + j) < ROWS && !(mark[(y + j) * COLS / 8 + (x + i) / 8] >> ((x + i) & 7) & 1))
                                mark[(y + j) * COLS / 8 + (x + i) / 8] |= (uint8_t)(1u << ((x + i) & 7)), shade(x + i, y + j, 5);
                        }
                }
            }
}

static void build(void) {
    memset(mark, 0, sizeof mark);
    ground();
    rock(92, 186, 5), rock(236, 164, 6), rock(246, 169, 4);
    woods();
}

/* ---- onto the screen ---- */

/* the holes of each line, from x0 to x1 (pixels): the letters' lines have
 * many; what does not fit stays as it was drawn last */
#define SPANS 64
typedef struct { uint8_t n; int16_t x[SPANS][2]; } spans_t;
static spans_t spans[GFX_H] UI_PSRAM_BSS;

static void find_spans(void) {
    for (int y = 0; y < GFX_H; y++) {
        const uint8_t *p = ui_bg + y * GFX_W;
        spans_t *s = &spans[y];
        s->n = 0;
        for (int x = 0; x < GFX_W && s->n < SPANS;) {
            while (x < GFX_W && p[x] != C_HOLE) x++;
            const int x0 = x;
            while (x < GFX_W && p[x] == C_HOLE) x++;
            if (x > x0) s->x[s->n][0] = (int16_t)x0, s->x[s->n++][1] = (int16_t)x;
        }
    }
}

static void show(uint8_t *fb) {
    uint8_t line[GFX_W];
    for (int r = 0; r < ROWS; r++) {
        for (int x = 0; x < COLS; x++) line[2 * x] = line[2 * x + 1] = (uint8_t)(ART_BASE + pic[r][x]);
        for (int k = 0; k < 2; k++) {
            const spans_t *s = &spans[2 * r + k];
            uint8_t *d = fb + (2 * r + k) * GFX_W;
            for (int i = 0; i < s->n; i++) memcpy(d + s->x[i][0], line + s->x[i][0], (size_t)(s->x[i][1] - s->x[i][0]));
        }
    }
}

static void ramp(int base, int n, const uint32_t *stops, int nstops) {
    for (int i = 0; i < n; i++) {
        const int pos = i * (nstops - 1) * 256 / (n - 1), k = pos >> 8, f = pos & 255;
        pal_set(ART_BASE + base + i, pal_mix(stops[k], stops[k + 1 < nstops ? k + 1 : k], f));
    }
}
#define RAMP(base, n, ...) do { static const uint32_t s_[] = {__VA_ARGS__}; ramp(base, n, s_, (int)(sizeof s_ / 4)); } while (0)

static void palette(void) {
    theme_load_palette();
    RAMP(T_GRASS, N_GRASS, 0x101C04, 0x243C0C, 0x3C5C10, 0x587C18, 0x88A430);
    RAMP(T_DIRT, N_DIRT, 0x20140A, 0x442C14, 0x6C4820, 0x906838, 0xB89058);
    RAMP(T_TREE, N_TREE, 0x040A02, 0x0C2006, 0x183C0A, 0x2C5C10, 0x50841C, 0x90B43C);
    RAMP(T_BARK, N_BARK, 0x140A04, 0x402814, 0x704C28);
    RAMP(T_ROCK, N_ROCK, 0x1C1A18, 0x484440, 0x7C766C, 0xB8B0A0);
    pal_set(C_HOLE, 0);
}

/* ---- text over it: outlined ---- */

static void outlined_center(const font_t *f, int y, const char *s, uint8_t r) {
    const int w = text_width(f, s, -1), x = GFX_W / 2 - w / 2;
    for (int dy = -2; dy <= 2; dy++)
        for (int dx = -2; dx <= 2; dx++)
            if (dx * dx + dy * dy <= 5 && (dx || dy)) text_draw(f, x + dx, y + dy, s, RAMP_SHADOW);
    text_draw(f, x, y, s, r);
}

bool welcome_run(const char *board, const char *version, const char *clocks, const char *notice) {
    palette();
    build();
    memset(ui_bg, C_HOLE, GFX_W * GFX_H);
    gfx_target(ui_bg);
    warlogo_draw(GFX_W / 2 - warlogo_width(LOGO_WAR_BIG) / 2, LOGO_Y, LOGO_WAR_BIG);
    warlogo_draw(GFX_W / 2 - warlogo_width(LOGO_FRANK_BIG) / 2, LOGO_FRANK_Y, LOGO_FRANK_BIG);
    if (notice) outlined_center(&font_bold, SUB_Y, notice, RAMP_ACCENT);
    outlined_center(&font_bold, FOOT1_Y - 24, "F12, or Start on a gamepad: settings", RAMP_ACCENT);
    /* the version, the board and its clocks, and the author, at the foot */
    char foot[96];
    snprintf(foot, sizeof foot, "v%s  \xC2\xB7  %s  \xC2\xB7  %s", version, board, clocks);
    outlined_center(&font_small, FOOT1_Y, foot, RAMP_TEXT);
    outlined_center(&font_small, FOOT2_Y, "\xC2\xA9 2026 Mikhail Matveev, https://rh1.tech", RAMP_TEXT);
    gfx_target(NULL);
    /* one still picture: nothing is drawn while it shows */
    find_spans();
    memcpy(ui_back, ui_bg, GFX_W * GFX_H);
    show(ui_back);
    ui_mouse_show(false);
    ui_show(0);
    ui_present();
    ui_input_flush();
    ui_fade_in(16);

    const uint32_t t0 = ui_hal_ms();
    uint32_t in = 0;
    while (ui_hal_ms() - t0 < FRAMES * 1000u / 60) {
        in = ui_input(NULL);
        if (in & UI_BTN_MOUSE && !ui_clicked) in &= ~UI_BTN_MOUSE;
        if (in) break;
        ui_hal_wait_vblank();
    }
    ui_fade_out(16);
    ui_mouse_show(true);
    return in & (UI_BTN_MENU | UI_BTN_START | UI_BTN_SELECT);
}
