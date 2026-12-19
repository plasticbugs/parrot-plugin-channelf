// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (c) 2026 Parrot Cart contributors
//
// test/bench.c -- the plugin's work for each list, for tools/armcount (the
// cart's M33 at 150 MHz): the Channel F run for a TV frame (29,868 F8
// cycles), its beeper turned into the SN76489's bytes, the picture's
// changes drawn, and the plain list made, as src/main.c does each list.
// The console's buttons and the hand controller are pressed in turn on a
// fixed schedule (the same as test/cf/play.txt's, in lists), so a game gets
// past its menu and plays.
//
// bench_data is the user's: test/cf/benchdata.py makes it from the BIOS's
// two halves and a game (none: the console's own games).
//
//   tools/armcount/build.sh /tmp/chanf-bench.elf test/bench.c src/chanf.c src/cfsound.c src/cfvideo.c \
//       lib/arcade/arc*.c -- -Isrc -Ilib
//   python3 test/cf/benchdata.py /tmp/game.dat BIOS1 BIOS2 [GAME]
//   ~/armcount-venv/bin/python3 tools/armcount/armcount.py /tmp/chanf-bench.elf \
//       --load bench_data=/tmp/game.dat --lists 3600 --from 2
#include <stdint.h>
#include <string.h>

#include "arcade/arcscreen.h"
#include "benchclock.h"
#include "cfsound.h"
#include "cfvideo.h"
#include "chanf.h"

// "CHF1", the ROM's size (u32, little-endian), its board (u32), the BIOS (2K), then the ROM
uint8_t bench_data[16 + 0x800 + 0xF800];

static cf_t cf;
static cfs_t snd;
static arc_screen_t screen;
static arc_heal_t heal;
static uint8_t list[2048];
uint32_t pictures, lists_made;          // (--print)

// test/cf/play.txt's presses, by list: console buttons (P), controller 1 (R) and 2 (L)
static const struct { uint16_t at; char what; uint8_t v; } script[] = {
    {120, 'P', 1}, {130, 'P', 0}, {240, 'P', 8}, {250, 'P', 0}, {360, 'P', 8}, {370, 'P', 0}, {480, 'P', 8}, {490, 'P', 0},
    {600, 'P', 8}, {610, 'P', 0}, {720, 'R', 0x08}, {780, 'R', 0x01}, {840, 'R', 0x80}, {850, 'R', 0}, {900, 'L', 0x04},
    {960, 'L', 0x02}, {1020, 'L', 0x10}, {1080, 'L', 0x40}, {1090, 'L', 0}, {1140, 'R', 0x20}, {1200, 'R', 0x09},
    {1260, 'R', 0x06}, {1320, 'R', 0x80}, {1330, 'R', 0}, {1380, 'P', 2}, {1390, 'P', 0}, {1440, 'P', 2}, {1450, 'P', 0},
    {1500, 'R', 0x40}, {1510, 'R', 0}, {1560, 'R', 0x05}, {1680, 'R', 0x0a}, {1800, 'R', 0}, {1860, 'P', 4}, {1870, 'P', 0},
    {1920, 'P', 8}, {1930, 'P', 0}, {2000, 'L', 0x09}, {2100, 'L', 0x80}, {2110, 'L', 0}, {2200, 'R', 0x80}, {2210, 'R', 0},
    {2300, 'R', 0x10}, {2400, 'R', 0x01}, {2500, 'R', 0x02}, {2600, 'R', 0x80}, {2610, 'R', 0}, {2700, 'P', 1},
    {2710, 'P', 0}, {2800, 'P', 8}, {2810, 'P', 0}, {2900, 'R', 0x08}, {3000, 'R', 0x04}, {3100, 'R', 0x80}, {3110, 'R', 0},
    {3200, 'L', 0x01}, {3300, 'L', 0x80}, {3310, 'L', 0}, {3400, 'R', 0x20}, {3500, 'R', 0x80}, {3510, 'R', 0},
};

static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

#ifdef BENCH_HOST
#include <stdio.h>
#include <stdlib.h>
void bench_mark(void) {
    static uint32_t n, limit, t0;
    if (!limit) {
        const char *s = getenv("BENCH_LISTS");
        limit = s && atoi(s) > 0 ? (uint32_t)atoi(s) : 3600;
        t0 = bench_us();
    }
    if (++n >= limit) {
        printf("%u lists in %u ms on this computer\n", (unsigned)n, (unsigned)((bench_us() - t0) / 1000));
        exit(0);
    }
}
#else
void __attribute__((noinline)) bench_mark(void) { __asm volatile("" ::: "memory"); }
#endif

int main(void) {
    bench_load(bench_data, sizeof bench_data);
    if (memcmp(bench_data, "CHF1", 4)) for (;;) {}                // (no data: --load bench_data=FILE)
    const uint32_t size = le32(bench_data + 4);
    const int board = (int)le32(bench_data + 8);
    cf_init(&cf, bench_data + 16, size ? bench_data + 16 + 0x800 : NULL, size, board);
    cfs_init(&snd);
    arc_screen_init(&screen);
    arc_heal_init(&heal);
    uint64_t target = 0;
    unsigned next = 0;
    for (uint32_t n = 1;; n++) {
        while (next < sizeof script / sizeof script[0] && script[next].at <= n) {
            const uint8_t v = script[next].v;
            if (script[next].what == 'P') cf.in_panel = v;
            else if (script[next].what == 'R') cf.in_right = v;
            else cf.in_left = v;
            next++;
        }
        const uint32_t t0 = (uint32_t)cf.cycles;
        target += 29868;
        cf_run_to(&cf, target);
        uint8_t psg[10];
        cfs_frame(&snd, cf.snd, cf.nsnd, t0, (uint32_t)cf.cycles, psg);
        cf.nsnd = 0;
        cfv_draw(&cf, &screen);
        arc_screen_plain_list_heal(&screen, &heal, list, psg, sizeof psg, 32, 32);
        pictures = screen.stats.pictures;
        lists_made = n;
        bench_mark();
    }
}

#ifndef BENCH_HOST
extern uint32_t __stack_top;
void __attribute__((naked, noreturn)) _start(void) {
    __asm volatile("ldr sp, =__stack_top\n bl main\n b .");
}
void *_sbrk(int n) { (void)n; return (void *)-1; }
#endif
