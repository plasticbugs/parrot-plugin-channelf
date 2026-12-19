// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (c) Juergen Buchmueller, Frank Palazzolo, Sean Riddle (MAME's
// channelf driver); Fabio Priuli (MAME's Channel F carts); C port for Parrot Cart
//
// chanf.c -- the Channel F: MAME 0.288's channelf.cpp (the memory map, the
// ports and their latches, the video RAM writes), channelf_v.cpp's
// palette, and the cartridge boards of src/devices/bus/chanf/rom.cpp, in
// C (chanf.h). The F8 is f8.inc, included here with this board's memory
// and ports so they are inlined.
#include "chanf.h"

#include <string.h>

#if defined(PICO_ON_DEVICE) && PICO_ON_DEVICE
#define CF_HOT __attribute__((section(".time_critical.chanf")))
#else
#define CF_HOT
#endif

const uint32_t cf_pens[8] = {
    0x101010,                           // black
    0xfdfdfd,                           // white
    0xff3153,                           // red
    0x02cc5d,                           // green
    0x4b3ff3,                           // blue
    0xe0e0e0,                           // light grey
    0x91ffa6,                           // light green
    0xced0ff,                           // light blue
};
enum { BLACK, WHITE, RED, GREEN, BLUE, LTGRAY, LTGREEN, LTBLUE };
const uint8_t cf_colormap[16] = {
    BLACK,   WHITE, WHITE, WHITE,
    LTBLUE,  BLUE,  RED,   GREEN,
    LTGRAY,  BLUE,  RED,   GREEN,
    LTGREEN, BLUE,  RED,   GREEN,
};

static cf_t *cf_board;                  // the board f8.inc's macros reach (one machine)

// ---- the cartridge's 2102 (Maze, Hangman): rom.cpp's common_read_2102 / common_write_2102 ----
static uint8_t r2102_read(cf_t *cf, int offset) {
    if (offset == 0) {
        if (cf->read_write == 0) {
            cf->addr = cf->addr_latch;
            cf->data0 = cf->ram[cf->addr] & 1;
            return (uint8_t)((cf->r2102_latch[0] & 0x7f) | (cf->data0 << 7));
        }
        return cf->r2102_latch[0];
    }
    return cf->r2102_latch[1];
}
static void r2102_write(cf_t *cf, int offset, uint8_t data) {
    if (offset == 0) {
        cf->r2102_latch[0] = data;
        cf->read_write = data & 1;
        cf->addr_latch = (uint16_t)((cf->addr_latch & 0x3f3) | (((data >> 2) & 1) << 2) | (((data >> 1) & 1) << 3));
        cf->addr = cf->addr_latch;
        cf->data0 = (data >> 3) & 1;
        if (cf->read_write == 1) cf->ram[cf->addr] = cf->data0;
    } else {
        cf->r2102_latch[1] = data;
        // bitswap<16>(data, 15,14,13,12,11,10,7,6,5,3,2,1,9,8,4,0): bits 2 and 3 come from the other write
        const uint16_t d = data;
        const uint16_t s = (uint16_t)(((d >> 7 & 1) << 9) | ((d >> 6 & 1) << 8) | ((d >> 5 & 1) << 7) | ((d >> 3 & 1) << 6) |
                                      ((d >> 2 & 1) << 5) | ((d >> 1 & 1) << 4) | ((d >> 9 & 1) << 3) | ((d >> 8 & 1) << 2) |
                                      ((d >> 4 & 1) << 1) | (d & 1));
        cf->addr_latch = (uint16_t)((cf->addr_latch & 0x0c) | s);
    }
}

// ---- memory: the BIOS at $0000-$07FF, the cartridge from $0800 --------------------------
static inline uint8_t cf_read(cf_t *cf, uint16_t a) {
    if (a < 0x0800) return cf->bios[a];
    if (cf->cart == CF_CHESS && a >= 0x2800 && a < 0x3000) return cf->ram[a - 0x2800];
    const uint32_t o = (uint32_t)a - 0x0800;
    return o < cf->rom_size ? cf->rom[o] : 0xff;
}
static inline void cf_write(cf_t *cf, uint16_t a, uint8_t v) {
    if (cf->cart == CF_CHESS && a >= 0x2800 && a < 0x3000) cf->ram[a - 0x2800] = v;
}

// ---- the ports: channelf.cpp's port_N_r / port_N_w ------------------------------------
static inline uint8_t cf_in(cf_t *cf, uint8_t port) {
    switch (port) {
    case 0x00: return (uint8_t)(~(cf->in_panel | 0xf0) | cf->latch[0]);    // PANEL: its high nibble reads 1 (IP_ACTIVE_LOW unused)
    case 0x01: {
        const uint8_t ext = (cf->latch[0] & 0x40) == 0 ? cf->in_right : (uint8_t)(0xc0 | cf->in_right);
        return (uint8_t)(~ext | cf->latch[1]);
    }
    case 0x04: {
        const uint8_t ext = (cf->latch[0] & 0x40) == 0 ? cf->in_left : 0xff;
        return (uint8_t)(~ext | cf->latch[2]);
    }
    case 0x05: cf->port5_reads++; return cf->latch[3];                      // ~0xff | latch
    case 0x20: case 0x21:
        if (cf->cart == CF_HANGMAN) return r2102_read(cf, port & 1);
        return 0;
    case 0x24: case 0x25:
        if (cf->cart == CF_MAZE) return r2102_read(cf, port & 1);
        return 0;
    default: return 0;                                                      // (unmapped: MAME reads 0)
    }
}

static void cf_sound_w(cf_t *cf, int mode) {
    if (mode == cf->snd_mode) return;
    cf->snd_mode = (uint8_t)mode;
    if (cf->nsnd < CF_SND_MAX) {
        cf->snd[cf->nsnd].t = (uint32_t)cf_now(cf);
        cf->snd[cf->nsnd].mode = (uint8_t)mode;
        cf->nsnd++;
    } else {
        cf->snd_lost++;
    }
}

static inline void cf_out(cf_t *cf, uint8_t port, uint8_t data) {
    switch (port) {
    case 0x00:
        cf->latch[0] = data;
        if (data & 0x20) {                                                  // the video RAM's write strobe
            uint8_t *p = &cf->vram[cf->row_reg][cf->col_reg];
            cf->vram_writes++;
            if (*p != cf->val_reg) {
                *p = cf->val_reg;
                const int x = cf->col_reg, y = cf->row_reg;
                cf->dirty[y][x >> 5] |= 1u << (x & 31);
                cf->dirty_rows |= 1ull << y;
                if (x == 125 || x == 126) cf->pal_rows |= 1ull << y;
            }
        }
        break;
    case 0x01:
        cf->latch[1] = data;
        cf->val_reg = (uint8_t)(((data ^ 0xff) >> 6) & 0x03);
        break;
    case 0x04:
        cf->latch[2] = data;
        cf->col_reg = (uint8_t)((data | 0x80) ^ 0xff);
        break;
    case 0x05:
        cf->latch[3] = data;
        cf_sound_w(cf, (data >> 6) & 3);
        cf->row_reg = (uint8_t)((data | 0xc0) ^ 0xff);
        break;
    case 0x20: case 0x21:
        if (cf->cart == CF_HANGMAN) r2102_write(cf, port & 1, data);
        break;
    case 0x24: case 0x25:
        if (cf->cart == CF_MAZE) r2102_write(cf, port & 1, data);
        break;
    default: break;
    }
}

// ---- the F8, with this board's memory and ports --------------------------------------
#define F8_RD(a)     cf_read(cf_board, (uint16_t)(a))
#define F8_WR(a, v)  cf_write(cf_board, (uint16_t)(a), (v))
#define F8_IN(p)     cf_in(cf_board, (uint8_t)(p))
#define F8_OUT(p, v) cf_out(cf_board, (uint8_t)(p), (v))
#define F8_HOT       CF_HOT
#include "f8.inc"

void cf_init(cf_t *cf, const uint8_t *bios, const uint8_t *rom, uint32_t rom_size, int cart) {
    memset(cf, 0, sizeof *cf);
    cf->bios = bios;
    cf->rom = rom;
    cf->rom_size = rom ? rom_size : 0;
    cf->cart = (uint8_t)(rom ? cart : CF_NONE);
    cf_board = cf;
    f8_reset(&cf->cpu);
    cf->cpu.icount = 0;
}

CF_HOT void cf_run_to(cf_t *cf, uint64_t target) {
    if (target <= cf->cycles) return;
    cf_board = cf;
    const uint64_t n = target - cf->cycles;
    cf->ran = n > 0x3fffffff ? 0x3fffffff : (int32_t)n;
    cf->cpu.icount = cf->ran;
    f8_execute(&cf->cpu);
    cf->cycles += (uint64_t)(int64_t)(cf->ran - cf->cpu.icount);
    cf->ran = 0;
    cf->cpu.icount = 0;
}

// MAME's software list (hash/channelf.xml at 0.288): the boards other than ROM only
int cf_cart_for(uint32_t crc, uint32_t size) {
    static const struct { uint32_t crc; uint8_t cart; } list[] = {
        {0x4d42b296, CF_MAZE},    {0x0a948b61, CF_MAZE},                    // Maze / Jailbreak / ..., and its alt
        {0x9238d6ce, CF_HANGMAN}, {0x3a386e79, CF_HANGMAN}, {0x87752425, CF_HANGMAN},   // Hangman, Ordtavling, Rat' Mal
        {0x04fb6dce, CF_CHESS},                                             // Schach
        // ROM only
        {0x42727ad5, CF_STD}, {0x44cf1d89, CF_STD}, {0xff4768b0, CF_STD}, {0x7124dc59, CF_STD},
        {0x1570934b, CF_STD}, {0xe98d4456, CF_STD}, {0x5357c5f6, CF_STD}, {0x0a728afc, CF_STD},
        {0x22ef49e8, CF_STD}, {0xbb4c24a2, CF_STD}, {0x4aa7ea97, CF_STD}, {0x24da0529, CF_STD},
        {0x6a64dda3, CF_STD}, {0xa1731b52, CF_STD}, {0x01129bcd, CF_STD}, {0x38241e4f, CF_STD},
        {0x7f62a23c, CF_STD}, {0xdbdc56bf, CF_STD}, {0x104b5e18, CF_STD}, {0xe3c1811c, CF_STD},
        {0xc610b330, CF_STD}, {0x7cadf0fd, CF_STD}, {0xfdae7044, CF_STD}, {0x65fdfe49, CF_STD},
        {0x94322c79, CF_STD}, {0xb7eabd08, CF_STD}, {0xc8ef3410, CF_STD}, {0xa61258a8, CF_STD},
        {0xa1ae99be, CF_STD}, {0x7e5dafea, CF_STD}, {0x5aa30c12, CF_STD}, {0x619fcc00, CF_STD},
        {0x85e00865, CF_STD}, {0xda351c39, CF_STD}, {0x3fa2d4eb, CF_STD},
    };
    (void)size;
    for (unsigned i = 0; i < sizeof list / sizeof list[0]; i++)
        if (list[i].crc == crc) return list[i].cart;
    return CF_CHESS;
}
