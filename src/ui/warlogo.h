/*
 * frank-war1 — the logo: FRANK in stone and WARCRAFT in gold, in chiselled
 * letters after the game's title (tools/mklogo.py makes the shades).
 *
 * Its colours are the palette's last LOGO_COLORS entries (theme.h's
 * LOGO_BASE): warlogo_palette() sets them in pal_master.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once

typedef enum { LOGO_WAR_BIG, LOGO_FRANK_BIG, LOGO_WAR_SMALL, LOGO_FRANK_SMALL } warlogo_t;

void warlogo_palette(void);
int warlogo_width(warlogo_t which);
int warlogo_height(warlogo_t which);
/* with its top left at x, y, into the current target (gfx.h) */
void warlogo_draw(int x, int y, warlogo_t which);
