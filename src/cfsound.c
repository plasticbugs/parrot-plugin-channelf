// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (c) 2026 Parrot Cart contributors
//
// cfsound.c -- the Channel F's beeper on the SN76489 (cfsound.h).
#include "cfsound.h"

#include <math.h>

// The SN76489's periods (3,579,545 Hz / 32 / N): 1 kHz, 500 Hz, 250 Hz,
// and the low tone's two side tones, 187.5 and 312.5 Hz
#define N_1000 112
#define N_500  224
#define N_250  447
#define N_188  597
#define N_313  358

// A tone's share of the beeper's swing that's heard (the square's AC part):
// half of it for the 50% squares, and for the low tone (on a quarter of
// the time) sqrt(1/4 x 3/4)
static const float swing[4] = {0.0f, 0.5f, 0.5f, 0.4330127f};

// The loudness a list's tone gets: volume 0 (the loudest) for a frame
// that starts with a beep at its full swing, then 2 dB a step. A beep is a
// ping of 9 ms half-life, so over a frame (16.7 ms) its RMS is 0.3 of its
// swing at the start; the next frame, with the ping 6 dB down, comes out
// at volume 6 or 7. The console's one tone at its loudest is still about
// 9 dB under MAME's Channel F at a beep's top (test/run.sh's chanf
// measures both: tools/wavlevel.py --emulator), so nothing is held back.
#define FULL (0.5f * 0.6f)

void cfs_init(cfs_t *s) {
    s->mode = 0;
    s->env = 0.0f;
    s->att[0] = s->att[1] = s->att[2] = 15;
}

// the energy of a ping from loudness e over len cycles, and e after them
static float ping(float *e, uint32_t len) {
    const float h = (float)CFS_HALF_LIFE, x = (float)len / h;
    const float e0 = *e;
    *e = e0 * exp2f(-x);
    return e0 * e0 * h / (2.0f * 0.6931472f) * (1.0f - exp2f(-2.0f * x));
}

static uint8_t to_att(float rms) {
    if (rms <= 0.0f) return 15;
    const float db = 20.0f * log10f(FULL / rms);
    const int a = (int)(db / 2.0f + 0.5f);
    return (uint8_t)(a < 0 ? 0 : a > 14 ? 15 : a);
}

static void tone(uint8_t *p, int ch, int n, uint8_t att) {
    p[0] = (uint8_t)(0x80 | ch << 5 | (n & 15));
    p[1] = (uint8_t)(n >> 4 & 63);
    p[2] = (uint8_t)(0x90 | ch << 5 | att);
}

void cfs_frame(cfs_t *s, const cf_snd_t *ev, int n, uint32_t t0, uint32_t t1, uint8_t psg[10]) {
    float energy[4] = {0, 0, 0, 0};
    uint32_t at = t0;
    for (int i = 0; i <= n; i++) {
        const uint32_t end = i < n ? ev[i].t : t1;
        if (s->mode && end - at < 0x80000000u) energy[s->mode] += ping(&s->env, end - at) * swing[s->mode] * swing[s->mode];
        if (i == n) break;
        at = end;
        // MAME's sound_w: off silences it at once; a tone starts at full loudness
        s->mode = ev[i].mode;
        s->env = s->mode ? 1.0f : 0.0f;
    }
    int m = 1;
    for (int k = 2; k < 4; k++)
        if (energy[k] > energy[m]) m = k;
    const uint32_t len = t1 - t0;
    const float rms = len ? sqrtf(energy[m] / (float)len) : 0.0f;
    uint8_t a0 = to_att(rms), a1 = 15, a2 = 15;
    int n0 = m == 1 ? N_1000 : m == 2 ? N_500 : N_250;
    if (m == 3 && a0 < 15) {
        // the low tone: its carrier is half the gated square's, each side
        // tone a third (1/pi): 250 Hz at the frame's level less 6 dB, the
        // sides 4 dB under it
        a0 = (uint8_t)(a0 + 3 > 14 ? 15 : a0 + 3);
        a1 = a2 = (uint8_t)(a0 + 2 > 14 ? 15 : a0 + 2);
    }
    tone(psg + 0, 0, n0, a0);
    tone(psg + 3, 1, N_188, a1);
    tone(psg + 6, 2, N_313, a2);
    psg[9] = 0xFF;                      // the noise off
    s->att[0] = a0;
    s->att[1] = a1;
    s->att[2] = a2;
}
