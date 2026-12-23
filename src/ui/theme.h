/*
 * frank-war1 — the menus' colours and palette layout: the game's own
 * menus': dark blue marble, frames of grey stone, cream text, gold for what
 * is chosen.
 *
 *   0..15    flat colours
 *   16..127  seven 16-step ramps for anti-aliased text and shapes, each from
 *            the colour it is drawn on to its own
 *   128..143 the header and footer ramp (bar -> white): never faded
 *   144..231 a picture (a game's title screen, the paused game): 88 colours
 *   232..255 the bevelled logo (warlogo.h): on every page
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once
#include <stdint.h>

#define C_BG        0
#define C_BAR       1
#define C_CARD      2
#define C_DIVIDER   3
#define C_ACCENT    4
#define C_ACCENT_DARK 5
#define C_WHITE     6
#define C_BLACK     7
#define C_GREY      8   /* gunmetal, light */
#define C_GREY_MID  9
#define C_GREY_DARK 10  /* gunmetal, dark */
#define C_SEL       11  /* a chosen row */
#define C_GOLD      12
#define C_SEL_DIM   13  /* a chosen row when its list is not the one in use */
#define C_GOLD_DARK 14  /* the folder icon's outline */
#define C_SPARE1    15

#define RAMP_TEXT   16  /* page -> text */
#define RAMP_MUTED  32  /* page -> secondary text */
#define RAMP_ACCENT 48  /* page -> the title's gold */
#define RAMP_SHADOW 64  /* page -> black */
#define RAMP_CARD   80  /* page -> card */
#define RAMP_ONCARD 96  /* card -> text */
#define RAMP_ONSEL  112 /* chosen row -> its dark text */
#define RAMP_CHROME 128 /* bar -> white */

#define ART_BASE    144
#define ART_COLORS  88
#define LOGO_BASE   232
#define LOGO_COLORS 24

#define RGB_PAGE      0x0B1726U
#define RGB_BAR       0x060D17U
#define RGB_CARD      0x12283CU
#define RGB_DIVIDER   0x2E4658U
#define RGB_TEXT      0xEFF7DBU
#define RGB_MUTED     0x93A7A6U
#define RGB_ACCENT    0xF2AC2CU
#define RGB_ACCENT_DARK 0x8C4E14U
#define RGB_ONSEL     0x1E1002U
#define RGB_GREY      0xB4BEB6U
#define RGB_GREY_MID  0x6E7C78U
#define RGB_GREY_DARK 0x22303AU
#define RGB_SEL       RGB_ACCENT    /* the accent ramp draws the chosen row */
#define RGB_SEL_DIM   0x2C3034U
#define RGB_GOLD      0xFFD858U
#define RGB_GOLD_DARK 0x8C4A18U
#define RGB_SHADOW    0x000000U

/* The menus' palette into pal_master (the art entries left alone) */
void theme_load_palette(void);
