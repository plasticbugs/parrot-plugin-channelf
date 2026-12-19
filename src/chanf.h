// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (c) Juergen Buchmueller, Frank Palazzolo, Sean Riddle (MAME's
// channelf driver); Fabio Priuli (MAME's Channel F carts); C port for Parrot Cart
//
// chanf.h -- the Fairchild Channel F as MAME 0.288's channelf driver has it
// (src/mame/fairchild/channelf*.cpp, src/devices/bus/chanf/): the F8 at
// 3.579545 MHz / 2, 2K of BIOS at $0000, the cartridge from $0800, the
// four ports and their latches, the 128 x 64 video RAM of 2-bit pixels
// with each row's palette in columns 125 and 126, the hand controllers
// and the console's buttons, and the beeper's tone as it's switched.
//
// The same code runs on the cart (src/main.c) and in the Mac model that's
// checked against MAME (test/cf/).
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "f8.h"

#define CF_CLOCK      1789772u          // MAME's F8 clock: 3.579545 MHz / 2, as a whole number
#define CF_W          128
#define CF_H          64
#define CF_SND_MAX    512               // tone changes kept between two cf_sound_take() calls

enum {                                  // the cartridge's board (MAME's slot options)
    CF_NONE = 0,                        // no cartridge: the BIOS's own games
    CF_STD,                             // ROM only
    CF_MAZE,                            // ROM and a 2102 (1K x 1 bit) on ports $24-$25
    CF_HANGMAN,                         // the same on ports $20-$21
    CF_CHESS,                           // ROM and 2K of RAM at $2800 (a 3853); MAME's choice for a plain file
};

// the inputs, as MAME's ports read them: a 1 is pressed
#define CF_TIME   0x01                  // the console's buttons (PANEL)
#define CF_HOLD   0x02
#define CF_MODE   0x04
#define CF_START  0x08
#define CF_RIGHT  0x01                  // a hand controller (RIGHT_C is player 1, LEFT_C player 2)
#define CF_LEFT   0x02
#define CF_BACK   0x04                  // MAME's "down": toward you
#define CF_FWD    0x08                  // "up": away from you
#define CF_CCW    0x10                  // twist counterclockwise
#define CF_CW     0x20                  // twist clockwise
#define CF_PULL   0x40                  // pull up
#define CF_PUSH   0x80                  // push down

typedef struct {
    uint32_t t;                         // the cycle (cf_now) it changed at
    uint8_t mode;                       // 0 off, 1 1 kHz, 2 500 Hz, 3 the low tone
} cf_snd_t;

typedef struct {
    f8_t cpu;
    uint64_t cycles;                    // cycles run since power on, at the end of the last slice
    int32_t ran;                        // this slice's cycles, as given (icount at its start)
    const uint8_t *bios;                // 2K: SL31253 at $0000, SL31254 at $0400
    const uint8_t *rom;                 // the cartridge, from $0800
    uint32_t rom_size;
    uint8_t cart;                       // CF_*
    uint8_t latch[4];                   // ports 0, 1, 4, 5 as last written
    uint8_t val_reg, row_reg, col_reg;  // the video RAM's next pixel, and where
    uint8_t in_panel, in_right, in_left;    // the inputs (CF_*, 1 = pressed)
    // the cartridge's RAM: Schach's 2K, or the 2102's 1,024 bits a byte each
    uint8_t ram[0x800];
    uint8_t r2102_latch[2], read_write, data0;
    uint16_t addr_latch, addr;
    // the video RAM: a byte a pixel (0-3); a row's palette is in columns 125 and 126
    uint8_t vram[CF_H][CF_W];
    uint32_t dirty[CF_H][CF_W / 32];    // pixels changed since cf_dirty_clear, a bit each
    uint64_t dirty_rows;                // rows with any, a bit each
    uint64_t pal_rows;                  // rows whose palette changed
    uint32_t vram_writes;
    uint32_t port5_reads;               // reads of port 5 (the tests check there are none: test/cf/tone.lua)
    // the beeper
    uint8_t snd_mode;
    uint16_t nsnd;
    uint32_t snd_lost;                  // changes past CF_SND_MAX (dropped)
    cf_snd_t snd[CF_SND_MAX];
} cf_t;

// The machine at power on: bios (2K) and a cartridge (rom may be NULL: no
// cartridge, the BIOS's games) of `cart`'s board. The F8 is reset and has
// fetched its first opcode.
void cf_init(cf_t *cf, const uint8_t *bios, const uint8_t *rom, uint32_t rom_size, int cart);
// Run to cycle `target` since power on (the last instruction can run past it, as in MAME)
void cf_run_to(cf_t *cf, uint64_t target);
// The cycle now, inside a slice too (the F8's own count)
static inline uint64_t cf_now(const cf_t *cf) { return cf->cycles + (uint64_t)(int64_t)(cf->ran - cf->cpu.icount); }
// The cartridge's board for a ROM image, by its CRC-32 as MAME's software list has it
// (Maze and Hangman have their 2102, Schach its RAM, the others ROM only); a ROM
// MAME doesn't list gets CF_CHESS, as MAME gives a file opened by its path.
int cf_cart_for(uint32_t crc, uint32_t size);
static inline void cf_dirty_clear(cf_t *cf) {
    for (int y = 0; y < CF_H; y++)
        if (cf->dirty_rows >> y & 1)
            for (int i = 0; i < CF_W / 32; i++) cf->dirty[y][i] = 0;
    cf->dirty_rows = cf->pal_rows = 0;
}
// A row's palette, as MAME's screen_update picks it: 0, 4, 8 or 12 into cf_colormap
static inline int cf_palette(const cf_t *cf, int y) {
    const int reg1 = cf->vram[y][125] & 3, reg2 = cf->vram[y][126] & 3;
    return ((reg2 & 2) | (reg1 >> 1)) << 2;
}
// MAME's colormap: a palette's 4 colours, each one of cf_pens
extern const uint8_t cf_colormap[16];
// MAME's pens: black, white, red, green, blue, light grey, light green, light blue (0xRRGGBB)
extern const uint32_t cf_pens[8];
