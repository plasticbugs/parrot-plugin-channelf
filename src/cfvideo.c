// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (c) 2026 Parrot Cart contributors
//
// cfvideo.c -- the Channel F's picture on the console (cfvideo.h).
#include "cfvideo.h"

// black, white, red, green, blue, light grey, light green, light blue (README.md has the picks)
const uint8_t cfv_tms[8] = {1, 15, 8, 2, 4, 14, 3, 7};

// The console's 8-pixel run k (3-28) shows the Channel F's pixels 4k - 9
// to 4k - 6 of row y, on its lines 3y - 3 to 3y - 1
static void draw_run(const cf_t *cf, arc_screen_t *s, int y, int k, uint32_t *bands) {
    const int pal = cf_palette(cf, y);
    uint8_t c[8];
    for (int i = 0; i < 4; i++) {
        const int x = 4 * k - 9 + i;
        const uint8_t t = x >= 4 && x <= 105 ? cfv_tms[cf_colormap[pal + (cf->vram[y][x] & 3)]] : ARC_BLACK;
        c[2 * i] = c[2 * i + 1] = t;
    }
    const unsigned top = (unsigned)CFV_Y(y);
    for (unsigned j = 0; j < 3; j++) {
        const unsigned line = top + j;
        arc_screen_span(s, (line / 8) * 256 + (unsigned)k * 8 + line % 8, c);
    }
    *bands |= 1u << (top / 8) | 1u << ((top + 2) / 8);
}

void cfv_draw(cf_t *cf, arc_screen_t *s) {
    uint32_t bands = 0;
    for (int y = 4; y <= 61; y++) {
        if (!(cf->dirty_rows >> y & 1)) continue;
        uint32_t runs = 0;
        if (cf->pal_rows >> y & 1) {
            runs = 0x1FFFFFF8u;                                     // runs 3-28: the row's palette changed
        } else {
            for (int w = 0; w < 4; w++)
                for (uint32_t d = cf->dirty[y][w]; d; d &= d - 1) {
                    const int x = w * 32 + __builtin_ctz(d);
                    if (x >= 4 && x <= 105) runs |= 1u << ((x + 9) >> 2);
                }
        }
        for (; runs; runs &= runs - 1) draw_run(cf, s, y, __builtin_ctz(runs), &bands);
    }
    for (; bands; bands &= bands - 1) arc_screen_band(s, (unsigned)__builtin_ctz(bands));
    cf_dirty_clear(cf);
    arc_screen_done(s);
}
