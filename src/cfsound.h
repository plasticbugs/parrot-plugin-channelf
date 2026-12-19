// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (c) 2026 Parrot Cart contributors
//
// cfsound.h -- the Channel F's beeper as the console's SN76489 plays it, a
// list (a TV frame) at a time.
//
// The game switches the beeper between off and three tones (port 5's top
// two bits): 1 kHz, 500 Hz, and a low tone that MAME makes from two of
// the video counters' bits (a 250 Hz square, on for 8 ms of every 16).
// MAME's channelf_a.cpp starts each tone at full volume and lets it fall
// with a half-life of 9 ms, so a beep is a ping; switching it off silences
// it at once. That's what this follows. A frame's beeps (chanf.c logs each
// switch with its F8 cycle) become one tone for the frame: the tone that
// sounded most, at the frame's average loudness (its RMS), as tone 0's
// pitch and volume. The low tone is played as its 250 Hz with the two
// tones its 62.5 Hz gate makes beside it (187.5 and 312.5 Hz) on tones 1
// and 2, so the three beat as the original does.
//
// Plain C: the plugin and the Mac tests share it.
#pragma once
#include <stdint.h>

#include "chanf.h"

typedef struct {
    uint8_t mode;                       // the tone sounding (0: none)
    float env;                          // its loudness now, 1 at a switch-on
    uint8_t att[3];                     // the last list's volumes (for the tests)
} cfs_t;

// MAME's numbers: a 9 ms half-life, in F8 cycles
#define CFS_HALF_LIFE (CF_CLOCK * 9 / 1000)

void cfs_init(cfs_t *s);
// The frame from F8 cycle t0 to t1 (the low 32 bits of cf_now), with the
// switches chanf.c logged in it (n of them, in order): the SN76489's ten
// bytes for the list (tones 0-2 and their volumes, the noise off).
void cfs_frame(cfs_t *s, const cf_snd_t *ev, int n, uint32_t t0, uint32_t t1, uint8_t psg[10]);
