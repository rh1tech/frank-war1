/*
 * frank-war1 — the sound's output (see fw_sound.h)
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "fw_sound.h"

#include <stdio.h>

#include "frank/audio.h"
#include "frank/platform.h"
#include "frank_game.h"
#include "fw_cfg.h"
#include "fw_video.h"
#include "opl_war.h"
#include "pico/stdlib.h"

#define RATE OPL_WAR_RATE        /* the OPL2's own: nothing to resample for a DAC */
#define HDMI_RATE 44100
#define N 128                    /* frames a turn */
#define AHEAD 1024               /* frames kept queued: 20 ms */
#ifndef FRANK_AUDIO_RING
#define FRANK_AUDIO_RING 2048
#endif

static volatile bool sound_open, sound_hdmi;
static uint32_t buf[N + 1];      /* [0]: the last turn's last frame */

static void __not_in_flash_func(sound_work)(void) {
    if (!sound_open || frank_audio_free() < FRANK_AUDIO_RING - AHEAD) return;
    uint32_t *const out = buf + 1;
    const uint32_t before = out[N - 1];
    plat_mix((int16_t *)out, N);
    if (!sound_hdmi) {
        /* half the scale: the boards' DAC output stage distorts above it
         * (measured on the Core 2, frank-war1 1.0) */
        for (int i = 0; i < N; i++) {
            const int l = (int16_t)out[i] >> 1, r = (int16_t)(out[i] >> 16) >> 1;
            out[i] = (uint16_t)l | (uint32_t)r << 16;
        }
        frank_audio_write(out, N);
        return;
    }
    /* HDMI's 44.1 kHz, a line between each two frames */
    static uint32_t at;          /* 16.16 from buf[0] */
    uint32_t res[N];
    unsigned n = 0;
    buf[0] = before;
    while (at < (uint32_t)N << 16) {
        const uint32_t a = buf[at >> 16], b = buf[(at >> 16) + 1];
        const int f = (int)(at & 0xFFFF) >> 2;
        const int l = (int16_t)a + ((((int16_t)b - (int16_t)a) * f) >> 14);
        const int r = (int16_t)(a >> 16) + ((((int16_t)(b >> 16) - (int16_t)(a >> 16)) * f) >> 14);
        res[n++] = (uint16_t)l | (uint32_t)r << 16;
        at += (uint32_t)(((uint64_t)RATE << 16) / HDMI_RATE);
    }
    at -= (uint32_t)N << 16;
    frank_audio_write(res, n);
}

static int opened_for = -1;

static bool open_output(bool again) {
    int (*const open)(frank_audio_out_t, uint32_t) = again ? frank_audio_switch : frank_audio_init;
    static const frank_audio_out_t pick[FW_AUDIO_COUNT] = {FRANK_AUDIO_AUTO, FRANK_AUDIO_HDMI, FRANK_AUDIO_SPEAKER,
                                                           FRANK_AUDIO_HEADPHONES, FRANK_AUDIO_HAT};
    const frank_audio_out_t want = pick[fw_cfg.audio];
    int out = -1;
    if (want == FRANK_AUDIO_HDMI) {
#if !FRANK_VIDEO_OUT_VGA && !FRANK_VIDEO_OUT_COMPOSITE && !FRANK_VIDEO_OUT_CVBS
        out = open(FRANK_AUDIO_HDMI, HDMI_RATE);
#endif
    } else if (want != FRANK_AUDIO_AUTO && frank_audio_available(want)) {
        out = open(want, RATE);
    }
    if (out < 0) out = open(FRANK_AUDIO_AUTO, RATE);
#if FRANK_VIDEO_OUT_VGA || FRANK_VIDEO_OUT_COMPOSITE || FRANK_VIDEO_OUT_CVBS
    if (out == FRANK_AUDIO_HDMI) out = -1;   /* nothing carries it */
#endif
    sound_hdmi = out == FRANK_AUDIO_HDMI;
    opened_for = fw_cfg.audio;
    printf("sound: %s\n", out >= 0 ? frank_audio_name() : "no output");
    return out >= 0;
}

void fw_sound_init(void) {
    opl_war_init();
    sound_open = open_output(false);
    video_core1_work = sound_work;
}

void fw_sound_reopen(void) {
    if (opened_for < 0 || opened_for == fw_cfg.audio) return;
    sound_open = false;
    sleep_ms(5);                 /* core 1 out of sound_work */
    sound_open = open_output(true);
}
