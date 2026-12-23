/*
 * frank-war1 — the picture block: the one large piece of SRAM. In the game it
 * is the frame the game draws (16-bit), the two pictures shown (8-bit) and
 * the colour table between them (fw_video.c); in the menus it is their
 * 640x480 screen. Over a paused game only the shown pictures and the table
 * matter, and the game redraws every frame, so nothing is put aside.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

#define GAME_W 320
#define GAME_H 200
#define FW_SCREEN_BYTES (640 * 480)
#define FW_HIRES_BYTES (28 * 1024)    /* PIO HDMI's 640x480 tables */
#define FW_LUT_BYTES 32768            /* a number for each 15-bit colour */

typedef union {
    struct {
        uint16_t draw[GAME_W * GAME_H];
        uint8_t shown[2][GAME_W * GAME_H];
        uint8_t lut[FW_LUT_BYTES];
    } game;
    struct {
        uint8_t screen[FW_SCREEN_BYTES];
        uint8_t hires[FW_HIRES_BYTES];
    } ui;
} fw_block_t;

extern fw_block_t fw_block;
