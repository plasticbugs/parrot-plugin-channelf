// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (c) 2026 Parrot Cart contributors
//
// Channel F: the Fairchild Channel F on the ColecoVision.
//
// The console runs the SDK's frame kernel (one list of video and sound
// writes a TV frame); this core runs the Channel F (chanf.c: MAME 0.288's
// channelf driver, and its F8 in f8.inc) and turns what it does into
// those lists:
//
//   - each list is a TV frame of the console's, 59,736 Z80 cycles: the F8,
//     at exactly half the Z80's clock, runs 29,868 cycles of it, so a game
//     runs at its own speed;
//   - the picture: the 128 x 64 video RAM's visible 102 x 58 pixels, each
//     2 of the console's pixels wide and 3 lines tall (204 x 174, in the
//     middle of the screen), in each row's palette, as a Graphics II
//     bitmap (lib/arcade's arcscreen: only what changed is sent);
//   - the sound: the beeper's tones as the SN76489's (cfsound.c);
//   - the hand controllers from the console's controllers 1 and 2 and USB
//     pads, the console's four buttons from the keypad (README.md).
//
// The BIOS (SL31253 and SL31254) comes from the card's /BIOS, found by its
// CRC-32 (cvplugin's NEEDS, lib/arcade's arcroms); the cartridge is the
// file the menu opened the plugin with, plain or in a zip. Without one, the
// console's own games (Hockey and Tennis) run.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pico/stdlib.h"

#include "arcade/arcroms.h"
#include "arcade/arcrun.h"
#include "arcade/arcscreen.h"
#include "cfsound.h"
#include "cfvideo.h"
#include "chanf.h"
#include "cvdiag.h"             // a crash becomes a note on the menu's bottom line
#include "cvframes.h"
#include "cvinput.h"            // cvin_decode_key
#include "cvplayers.h"          // which USB pad is which player
#include "cvsd.h"
#include "cvusb.h"
#include "font8.h"              // the menu's 8x8 font, ASCII 32-95
#include "gbkernel.h"
#include "handoff.h"
#include "swzip.h"

#define F8_PER_LIST 29868       // a TV frame's 59,736 Z80 cycles, at half the clock

static cf_t cf;
static cfs_t snd;
static arc_screen_t screen;
static arc_heal_t heal;
static arc_late_t late;
static uint8_t list[CVF_LIST_MAX];

// ---- the console's screen ---------------------------------------------------------------
static void send(size_t n) {
    while (!cvf_publish(list, n)) {
        cvf_task(time_us_32());
        cvusb_task();
    }
    arc_late_published(&late);
    cvf_task(time_us_32());
    cvusb_task();
}

// text in the font: column col (of 32) and row row (of 24)
static void text(int col, int row, const char *s, uint8_t colour) {
    for (; *s && col < 32; s++, col++)
        for (int r = 0; r < 8; r++) {
            const int ch = *s >= 'a' && *s <= 'z' ? *s - 32 : *s;
            const uint8_t bits = font8[(ch >= 32 && ch < 96 ? ch : '?') - 32][r];
            uint8_t c[8];
            for (int i = 0; i < 8; i++) c[i] = bits >> (7 - i) & 1 ? colour : ARC_BLACK;
            arc_screen_span(&screen, (unsigned)(row * 256 + col * 8 + r), c);
        }
    arc_screen_band(&screen, (unsigned)row);
}

// a message, sent until RESET (or the controllers' way back) takes the
// console to the menu
static void __attribute__((noreturn)) stop(const char *l1, const char *l2, const char *l3, const char *note) {
    arc_screen_init(&screen);
    text(2, 2, "CHANNEL F", 11);
    text(2, 5, l1, 15);
    text(2, 6, l2, 15);
    text(2, 7, l3, 15);
    text(2, 21, "RESET: BACK TO THE MENU", 14);
    arc_screen_done(&screen);
    cvf_note(note);
    static const uint8_t quiet[10] = {0x80, 0x00, 0x9F, 0xA0, 0x00, 0xBF, 0xC0, 0x00, 0xDF, 0xFF};
    for (;;) send(arc_screen_plain_list(&screen, list, quiet, sizeof quiet));
}

// ---- the controls (README.md) -----------------------------------------------------------
// The console's controller (low = pressed): the stick moves, the left fire
// button pushes the knob down and the right one pulls it up, 7 and 9 twist
// it; keypad 1-4 are the console's TIME, HOLD, MODE and START.
static uint8_t from_console(uint8_t joy, uint8_t fire, uint8_t keylines, uint8_t *panel) {
    uint8_t v = 0;
    if (!(joy & 1)) v |= CF_FWD;
    if (!(joy & 2)) v |= CF_RIGHT;
    if (!(joy & 4)) v |= CF_BACK;
    if (!(joy & 8)) v |= CF_LEFT;
    if (!(fire & 1)) v |= CF_PUSH;
    if (!(fire & 2)) v |= CF_PULL;
    switch (cvin_decode_key(keylines)) {
    case 1: *panel |= CF_TIME; break;
    case 2: *panel |= CF_HOLD; break;
    case 3: *panel |= CF_MODE; break;
    case 4: *panel |= CF_START; break;
    case 7: v |= CF_CCW; break;
    case 9: v |= CF_CW; break;
    default: break;
    }
    return v;
}

// A USB pad: the d-pad or left stick moves, the bottom face button pushes,
// the right one pulls, L and R (or ZL, ZR, or the right stick) twist; the
// left face button is TIME, the top one HOLD, Select MODE and Start START.
#define STICK 1024
static uint8_t from_pad(const gamepad_t *g, uint8_t *panel) {
    const uint32_t b = g->buttons;
    uint8_t v = 0;
    if (b & GP_UP || g->ly > STICK) v |= CF_FWD;
    if (b & GP_DOWN || g->ly < -STICK) v |= CF_BACK;
    if (b & GP_LEFT || g->lx < -STICK) v |= CF_LEFT;
    if (b & GP_RIGHT || g->lx > STICK) v |= CF_RIGHT;
    if (b & GP_SOUTH) v |= CF_PUSH;
    if (b & GP_EAST) v |= CF_PULL;
    if (b & (GP_L | GP_ZL) || g->rx < -STICK) v |= CF_CCW;
    if (b & (GP_R | GP_ZR) || g->rx > STICK) v |= CF_CW;
    if (b & GP_WEST) *panel |= CF_TIME;
    if (b & GP_NORTH) *panel |= CF_HOLD;
    if (b & GP_MINUS) *panel |= CF_MODE;
    if (b & GP_PLUS) *panel |= CF_START;
    return v;
}

static cvplayers_t players;

static void controls(void) {
    uint8_t joy, fire, key, panel = 0, hand[2];
    cvf_input(&joy, &fire, &key);
    hand[0] = from_console(joy, fire, key, &panel);         // player 1: the right-hand controller
    cvf_input2(&joy, &fire, &key);
    hand[1] = from_console(joy, fire, key, &panel);         // player 2: the left-hand one
    for (int n = 0; n < CVUSB_PAD_MAX; n++) {
        gamepad_t g;
        if (!cvusb_pad(n, &g)) continue;
        const int who = cvplayers_pad(&players, n, &g);
        hand[who] |= from_pad(&g, &panel);
    }
    cf.in_right = hand[0];
    cf.in_left = hand[1];
    cf.in_panel = panel;
}

// ---- the card ---------------------------------------------------------------------------
static fs_t fs;
static uint8_t bios[0x800];
#define ROM_MAX 0xF800          // $0800-$FFFF
static uint8_t rom[ROM_MAX];
static uint8_t file[0x10000];   // the cartridge's file as read; then the BIOS's scratch
static uint32_t rom_size;

static void tick(void) {
    cvf_task(time_us_32());
    cvusb_task();
}

static arc_rom_t bios_roms[2] = {
    {"sl31253", 0x400, 0x04694ed9, bios},
    {"sl31254", 0x400, 0x9c047ba3, bios + 0x400},
};

// the halves not found yet from need k's file and the rest of its folder
// (arc_roms_need: from an older menu, k's default path and its folder, then
// /Channel F), or from every file in /BIOS (k -1)
static uint32_t take_bios(int k, uint32_t found, bool *menu) {
    arc_rom_t want[2];
    int at[2], n = 0;
    for (int i = 0; i < 2; i++)
        if (!(found >> i & 1)) {
            want[n] = bios_roms[i];
            at[n++] = i;
        }
    if (!n) return found;
    const uint32_t got = k < 0 ? arc_roms_load(&fs, "/BIOS", NULL, want, n, file, sizeof file, tick)
                               : arc_roms_need(&fs, k, k ? CVPLUGIN_NEED1 : CVPLUGIN_NEED0, "/Channel F", NULL, want, n, file,
                                               sizeof file, tick, menu);
    for (int j = 0; j < n; j++)
        if (got >> j & 1) found |= 1u << at[j];
    return found;
}

// The BIOS's two halves from NEEDS' /BIOS/sl31253.bin and /BIOS/sl31254.bin
// as the menu found them, and the other files in their folders: MAME's
// channelf.zip, No-Intro's zips, any names (each half is known by its CRC-32).
static void load_bios(void) {
    bool menu0 = false, menu1 = false;
    uint32_t found = take_bios(0, 0, &menu0);
    found = take_bios(1, found, &menu1);
    found = take_bios(-1, found, NULL);                     // and all of /BIOS (an older menu, or the simulator)
    if (found == 3) return;
    if (!(found & 1) && menu0) cvsd_need_bad(0);           // the menu asks for another file next time
    if (!(found & 2) && menu1) cvsd_need_bad(1);
    const char *first = found & 1 ? "SL31254" : "SL31253";
    static char line[33], note[33];
    snprintf(line, sizeof line, found ? "%s ISN'T THERE" : "NEITHER IS THERE", first);
    snprintf(note, sizeof note, "Channel F: no BIOS %s", first);
    stop("PUT ITS BIOS IN /BIOS:", "SL31253.BIN AND SL31254.BIN", line, note);
}

// The cartridge: the launch block's file, a ROM as it is (.bin, .chf) or a
// zip with one in it (No-Intro's). Its board is MAME's for its CRC-32.
static int load_cart(const cvl_t *b) {
    fs_file_t f;
    const char *slash = strrchr(b->path, '/');
    static char name[33];
    snprintf(name, sizeof name, "%.28s", slash ? slash + 1 : b->path);
    const int r = cvsd_open_launched(&fs, b, false, &f);
    if (r != FS_OK) stop(r == FS_EIO ? "THE CARD DIDN'T START" : "THE FILE WON'T OPEN", name, "", "Channel F: can't open the file");
    if (f.size == 0 || f.size > sizeof file) stop("THE FILE IS TOO BIG", name, "(NOT A MULTI-CART)", "Channel F: the file is too big");
    for (uint32_t k = 0; k * 512 < f.size; k++) {
        const uint32_t lba = fs_lba(&fs, k);
        if (!lba || !cvsd_read(lba, file + k * 512)) stop("THE CARD WOULDN'T READ", name, "", "Channel F: a read failed");
        tick();
    }
    uint32_t size = (uint32_t)f.size;
    if (size >= 4 && file[0] == 'P' && file[1] == 'K' && file[2] == 3 && file[3] == 4) {
        swzip_entry_t e;
        bool got = false;
        for (int i = 0; !got && swzip_entry(file, size, i, &e); i++)
            if (e.usize > 0 && e.usize <= ROM_MAX && e.data) got = swzip_read(&e, rom);
        if (!got) stop("NO GAME IN THE ZIP", name, "", "Channel F: no game in the zip");
        size = e.usize;
    } else {
        if (size > ROM_MAX) stop("THE FILE IS TOO BIG", name, "(NOT A MULTI-CART)", "Channel F: the file is too big");
        memcpy(rom, file, size);
    }
    rom_size = size;
    return cf_cart_for(arc_crc32(0, rom, size), size);
}

// ---- the loop ---------------------------------------------------------------------------
int main(void) {
    static const cvf_config_t cfg = {gbkernel_bin, GBKERNEL_BIN_LEN, handoff_bin, HANDOFF_BIN_LEN};
    cvf_start(&cfg);
    cvd_start();
    arc_screen_init(&screen);
    arc_heal_init(&heal);
    cvf_note("Channel F");
    cvusb_start();

    const cvl_t *b = cvf_launch();
    int cart = CF_NONE;
    if (b && b->path[0]) {
        cart = load_cart(b);
    } else if (!cvsd_card_in() || !(cvsd_resume() || cvsd_init()) || fs_mount(&fs, cvsd_read) != FS_OK) {
        stop("THE CARD DIDN'T START", "", "", "Channel F: no card");
    }
    load_bios();

    cf_init(&cf, bios, rom_size ? rom : NULL, rom_size, cart);
    cfs_init(&snd);
#if !(defined(PICO_ON_DEVICE) && PICO_ON_DEVICE)
    // On the Mac: where the machine starts, and with CF_TONES=FILE the
    // beeper's switches (test/cf/tonewav.py makes MAME's sound of them, the
    // loudness test's reference): its mode and the time, in seconds from
    // the console's start (a TV frame 59,736 Z80 cycles, the F8 at half
    // the Z80's clock)
    fprintf(stderr, "chanf: the machine starts at TV frame %u, board %d\n", (unsigned)cvf_frames(), cart);
    FILE *tones = getenv("CF_TONES") ? fopen(getenv("CF_TONES"), "w") : NULL;
    const double t_start = cvf_frames() * 59736.0 / 3579545.0;
#endif
    arc_late_start(&late, cvf_frames(), cvf_waiting());
    uint64_t target = 0;
    uint32_t t_note = time_us_32(), us_max = 0, us_sum = 0, lists = 0;
    for (;;) {
        controls();
        const uint64_t c0 = cf.cycles;
        const uint32_t us0 = time_us_32(), t0 = (uint32_t)c0;
        target += F8_PER_LIST;
        cf_run_to(&cf, target);
        uint8_t psg[10];
        cfs_frame(&snd, cf.snd, cf.nsnd, t0, (uint32_t)cf.cycles, psg);
#if !(defined(PICO_ON_DEVICE) && PICO_ON_DEVICE)
        if (tones) {
            for (int i = 0; i < cf.nsnd; i++)
                fprintf(tones, "%u %.9f\n", cf.snd[i].mode, t_start + (double)(c0 + (uint32_t)(cf.snd[i].t - t0)) * 2.0 / 3579545.0);
            fflush(tones);
        }
#endif
        cf.nsnd = 0;
        cfv_draw(&cf, &screen);
        const uint32_t us = time_us_32() - us0;
        us_sum += us;
        if (us > us_max) us_max = us;
        lists++;
        send(arc_screen_plain_list_heal(&screen, &heal, list, psg, sizeof psg, 32, 32));

        // once a second, the note: the lists the console ran again (late),
        // and the longest and the average time a list's work took
        if (time_us_32() - t_note >= 1000000u) {
            t_note = time_us_32();
            static char note[48];
            const uint32_t avg = us_sum / lists;
            snprintf(note, sizeof note, "CHANF %uL max %u.%ums avg %u.%ums", (unsigned)arc_late(&late, cvf_frames(), cvf_waiting()),
                     (unsigned)(us_max / 1000), (unsigned)(us_max / 100 % 10), (unsigned)(avg / 1000), (unsigned)(avg / 100 % 10));
            note[32] = 0;                                   // (the menu's line: 32 at most)
            cvf_note(note);
            us_sum = 0;
            lists = 0;
        }
    }
}
