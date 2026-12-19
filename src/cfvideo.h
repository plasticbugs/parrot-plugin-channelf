// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (c) 2026 Parrot Cart contributors
//
// cfvideo.h -- the Channel F's picture on the console's Graphics II bitmap
// (lib/arcade's arcscreen). Each of its pixels is 2 of the console's wide
// and 3 lines tall: the visible 102 x 58 (MAME's columns 4-105 and rows
// 4-61) as 204 x 174, in the middle of the screen, and black around it.
// Each row's palette (its columns 125 and 126) picks its 4 colours.
//
// Plain C: the plugin and the Mac model (test/cf) share it.
#pragma once
#include <stdint.h>

#include "arcade/arcscreen.h"
#include "chanf.h"

// MAME's 8 pens (cf_pens) as the TMS9918's colours
extern const uint8_t cfv_tms[8];

// The video RAM's changes since the last call (cf's dirty marks, which it
// clears) into the screen's picture, a band marked for each that changed.
void cfv_draw(cf_t *cf, arc_screen_t *s);

// where the Channel F's pixel (x, y) is on the console: x 2x + 18 and the
// next, lines 3y - 3 to 3y - 1
#define CFV_X(x) (2 * (x) + 18)
#define CFV_Y(y) (3 * (y) - 3)
