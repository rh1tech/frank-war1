/*
 * frank-war1 — the logo (see warlogo.h)
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "warlogo.h"

#include <stdbool.h>
#include <stdint.h>

#include "fonts/logo_shades.h"
#include "gfx.h"
#include "palette.h"
#include "theme.h"

#define TONES 12   /* of each metal */

static void ramp_n(int base, const uint32_t *stops, int nstops) {
    for (int i = 0; i < TONES; i++) {
        const int pos = i * (nstops - 1) * 256 / (TONES - 1), k = pos >> 8;
        pal_set(base + i, pal_mix(stops[k], stops[k + 1 < nstops ? k + 1 : k], pos & 255));
    }
}

void warlogo_palette(void) {
    static const uint32_t gold[] = {0x4A2008, 0x8C4A18, 0xC87820, 0xFFB830, 0xFFD868, 0xFFF4B8};
    static const uint32_t stone[] = {0x2C343C, 0x59646C, 0x8D989A, 0xBDC6BD, 0xE8F0E4};
    ramp_n(LOGO_BASE, gold, 6);
    ramp_n(LOGO_BASE + TONES, stone, 5);
}

static const struct {
    const uint8_t *px;
    int w, h, base;
} logos[] = {
    [LOGO_WAR_BIG] = {war_big_shades, WAR_BIG_W, WAR_BIG_H, LOGO_BASE},
    [LOGO_FRANK_BIG] = {frank_big_shades, FRANK_BIG_W, FRANK_BIG_H, LOGO_BASE + TONES},
    [LOGO_WAR_SMALL] = {war_small_shades, WAR_SMALL_W, WAR_SMALL_H, LOGO_BASE},
    [LOGO_FRANK_SMALL] = {frank_small_shades, FRANK_SMALL_W, FRANK_SMALL_H, LOGO_BASE + TONES},
};

int warlogo_width(warlogo_t l) { return logos[l].w; }
int warlogo_height(warlogo_t l) { return logos[l].h; }

void warlogo_draw(int x0, int y0, warlogo_t l) {
    uint8_t *fb = gfx_target_buf();
    const int w = logos[l].w, stride = (w + 1) / 2;
    for (int y = 0; y < logos[l].h; y++) {
        if ((unsigned)(y0 + y) >= GFX_H) continue;
        for (int x = 0; x < w; x++) {
            const int v = logos[l].px[y * stride + x / 2] >> (x & 1 ? 4 : 0) & 15;
            if (!v || (unsigned)(x0 + x) >= GFX_W) continue;
            fb[(y0 + y) * GFX_W + x0 + x] = v == 1 ? C_BLACK : (uint8_t)(logos[l].base + (v - 2) * (TONES - 1) / 13);
        }
    }
}
