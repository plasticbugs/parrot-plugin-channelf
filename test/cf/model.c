// test/cf/model.c -- the plugin's Channel F (src/chanf.c, src/f8.inc) on the
// Mac, a frame at a time as MAME runs it, writing what tools/mame-compare
// compares: the F8's registers and scratchpad (chanf.desc), the pictures
// (a frame late, as MAME's screen gives them) and the video and cartridge
// RAM a frame (vram.lua's file). test/cf/compare.sh runs it beside MAME.
// It also draws each frame as the plugin does (src/cfvideo.c, into lib/
// arcade's Graphics II picture) and checks every pixel the console would
// show against the frame's own colours: the only ones that may differ are
// where an 8-pixel run of the console's has more than two colours.
//
//   model -bios SL31253 SL31254 [-cart FILE] [-type std|maze|hangman|chess]
//         [-frames N] [-script FILE] [-pixevery N] -out DIR
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/cfvideo.h"
#include "../../src/chanf.h"
#include "../../tools/mame-compare/mame_compare.h"

typedef unsigned __int128 u128;

static uint8_t *load(const char *path, uint32_t *size) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *p = malloc((size_t)n + 1);
    if (!p || fread(p, 1, (size_t)n, f) != (size_t)n) { fprintf(stderr, "%s: can't read it\n", path); exit(1); }
    fclose(f);
    *size = (uint32_t)n;
    return p;
}

static FILE *create(const char *dir, const char *name) {
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); exit(1); }
    return f;
}

// MAME's picture: the visible area, x 8-211 and y 16-247 of a bitmap where
// each pixel is 2 wide and 4 tall
#define PW 204
#define PH 232
static void draw(const cf_t *cf, uint32_t *rgb) {
    for (int py = 0; py < PH; py++) {
        const int y = (py + 16) / 4;
        const int pal = cf_palette(cf, y);
        for (int px = 0; px < PW; px++) {
            const int x = (px + 8) / 2;
            rgb[py * PW + px] = cf_pens[cf_colormap[pal + (cf->vram[y][x] & 3)]];
        }
    }
}

static uint32_t crc32_of(const uint8_t *p, uint32_t n) {
    uint32_t c = 0xffffffffu;
    for (uint32_t i = 0; i < n; i++) {
        c ^= p[i];
        for (int k = 0; k < 8; k++) c = c >> 1 ^ (0xedb88320u & -(c & 1));
    }
    return ~c;
}

int main(int argc, char **argv) {
    const char *bios_a = NULL, *bios_b = NULL, *cart = NULL, *type = NULL, *script = NULL, *out = NULL;
    uint32_t frames = 1800, pixevery = 30;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-bios") && i + 2 < argc) { bios_a = argv[++i]; bios_b = argv[++i]; }
        else if (!strcmp(argv[i], "-cart") && i + 1 < argc) cart = argv[++i];
        else if (!strcmp(argv[i], "-type") && i + 1 < argc) type = argv[++i];
        else if (!strcmp(argv[i], "-frames") && i + 1 < argc) frames = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "-pixevery") && i + 1 < argc) pixevery = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "-script") && i + 1 < argc) script = argv[++i];
        else if (!strcmp(argv[i], "-out") && i + 1 < argc) out = argv[++i];
        else { fprintf(stderr, "model: what's %s?\n", argv[i]); return 2; }
    }
    if (!bios_a || !out) { fprintf(stderr, "usage: model -bios SL31253 SL31254 [-cart FILE] [-type T] [-frames N] [-script F] [-pixevery N] -out DIR\n"); return 2; }

    static uint8_t bios[0x800];
    uint32_t na, nb;
    uint8_t *a = load(bios_a, &na), *b = load(bios_b, &nb);
    if (na != 0x400 || nb != 0x400) { fprintf(stderr, "model: each BIOS half is 1,024 bytes\n"); return 1; }
    memcpy(bios, a, 0x400);
    memcpy(bios + 0x400, b, 0x400);

    uint8_t *rom = NULL;
    uint32_t rom_size = 0;
    int kind = CF_NONE;
    if (cart) {
        rom = load(cart, &rom_size);
        kind = cf_cart_for(crc32_of(rom, rom_size), rom_size);
        if (type) {
            kind = !strcmp(type, "std") ? CF_STD : !strcmp(type, "maze") ? CF_MAZE : !strcmp(type, "hangman") ? CF_HANGMAN
                 : !strcmp(type, "chess") ? CF_CHESS : -1;
            if (kind < 0) { fprintf(stderr, "model: no board %s\n", type); return 2; }
        }
    }
    const uint32_t cram = kind == CF_MAZE || kind == CF_HANGMAN ? 0x400 : kind == CF_CHESS ? 0x800 : 0;

    mc_script_t s;
    if (mc_script_load(script, &s) != 0) { perror(script); return 1; }

    static cf_t cf;
    cf_init(&cf, bios, rom, rom_size, kind);
    static arc_screen_t screen;
    arc_screen_init(&screen);
    static uint8_t tms[ARC_W * ARC_H];
    static uint32_t tms_rgb[2][ARC_W * ARC_H];         // the plugin's picture in the TMS9918's colours, this frame's and the last
    FILE *ppix = pixevery ? create(out, "plugin.pix") : NULL;
    uint32_t pic_frames_off = 0, pic_off_max = 0, pic_clash_frames = 0;
    uint64_t pic_off = 0, pic_clash = 0;

    // MAME's moments: the screen's pixel at 3.579545 MHz x 8 / 7 (4,090,908 Hz
    // as MAME's XTAL rounds it), 256 x 264 a frame; the F8 at 1,789,772 Hz
    const u128 ATTO = 1000000000000000000ull;
    const u128 PIX = ATTO / 4090908u, FRAME = PIX * 256 * 264, CYCLE = ATTO / CF_CLOCK;

    FILE *dump = create(out, "model.dump"), *pix = pixevery ? create(out, "model.pix") : NULL, *vr = create(out, "model.vram");
    FILE *tone = create(out, "model.tone");             // tone.lua's log: the mode and MAME's time of each change
    static uint32_t pic[2][PW * PH];
    int cur = 0;
    for (int i = 0; i < PW * PH; i++) pic[1][i] = cf_pens[0];
    unsigned panel = 0, right = 0, left = 0;
    uint32_t snd_changes = 0;
    for (uint32_t n = 1; n <= frames; n++) {
        const uint64_t start = cf.cycles;
        cf_run_to(&cf, (uint64_t)(((u128)n * FRAME) / CYCLE));
        for (int i = 0; i < cf.nsnd; i++) {
            const u128 at = (u128)(start + (uint32_t)(cf.snd[i].t - (uint32_t)start)) * CYCLE;
            fprintf(tone, "%u %llu %llu\n", cf.snd[i].mode, (unsigned long long)(at / ATTO), (unsigned long long)(at % ATTO));
        }
        snd_changes += cf.nsnd;
        cf.nsnd = 0;
        draw(&cf, pic[cur]);
        if (pix && n % pixevery == 0) mc_pix(pix, n, PW, PH, pic[cur ^ 1]);    // (a frame late, as MAME's)

        // the plugin's picture: every pixel of a run with at most two colours as the frame has it
        cfv_draw(&cf, &screen);
        arc_screen_wanted(&screen, tms);
        uint32_t off = 0, clash = 0;
        for (int ty = 0; ty < ARC_H; ty++)
            for (int k = 0; k < 32; k++) {
                uint8_t want[8];
                uint16_t cols = 0;
                for (int i = 0; i < 8; i++) {
                    const int tx = k * 8 + i, x = (tx - 18) >> 1, y = (ty + 3) / 3;
                    want[i] = tx >= CFV_X(4) && tx <= CFV_X(105) + 1 && ty >= CFV_Y(4) && ty <= CFV_Y(61) + 2
                                  ? cfv_tms[cf_colormap[cf_palette(&cf, y) + (cf.vram[y][x] & 3)]] : ARC_BLACK;
                    cols |= (uint16_t)(1u << want[i]);
                }
                const int ncol = __builtin_popcount(cols);
                for (int i = 0; i < 8; i++)
                    if (tms[ty * ARC_W + k * 8 + i] != want[i]) {
                        if (ncol > 2) clash++;
                        else off++;
                    }
            }
        for (int i = 0; i < ARC_W * ARC_H; i++) tms_rgb[cur][i] = arc_tms_rgb[tms[i] & 15];
        if (ppix && n % pixevery == 0) mc_pix(ppix, n, ARC_W, ARC_H, tms_rgb[cur ^ 1]);    // (a frame late, as MAME's)
        if (off) { pic_frames_off++; if (off > pic_off_max) pic_off_max = off; pic_off += off; }
        if (clash) pic_clash_frames++;
        pic_clash += clash;
        cur ^= 1;
        for (int i = 0; i < s.n; i++) {
            if (s.ev[i].frame != n) continue;
            const char *nm = s.ev[i].name;
            const unsigned v = s.ev[i].value;
            if (!strcmp(nm, "time")) panel = mc_apply(panel, CF_TIME, v);
            else if (!strcmp(nm, "hold")) panel = mc_apply(panel, CF_HOLD, v);
            else if (!strcmp(nm, "mode")) panel = mc_apply(panel, CF_MODE, v);
            else if (!strcmp(nm, "start")) panel = mc_apply(panel, CF_START, v);
            else if (!strcmp(nm, ":PANEL")) panel = v & 0x0f;
            else if (!strcmp(nm, ":RIGHT_C")) right = v & 0xff;
            else if (!strcmp(nm, ":LEFT_C")) left = v & 0xff;
            else { fprintf(stderr, "model: the script's %s isn't an input\n", nm); return 2; }
        }
        cf.in_panel = (uint8_t)panel;
        cf.in_right = (uint8_t)right;
        cf.in_left = (uint8_t)left;

        mc_begin(dump, "CHNF", n);
        mc_u16(dump, cf.cpu.pc0); mc_u16(dump, cf.cpu.pc1);
        mc_u16(dump, cf.cpu.dc0); mc_u16(dump, cf.cpu.dc1);
        mc_u8(dump, cf.cpu.w); mc_u8(dump, cf.cpu.a); mc_u8(dump, cf.cpu.is);
        mc_bytes(dump, cf.cpu.r, 64);
        mc_bytes(vr, cf.vram, sizeof cf.vram);
        if (cram) mc_bytes(vr, cf.ram, cram);
    }
    fclose(dump);
    fclose(vr);
    fclose(tone);
    if (ppix) fclose(ppix);
    if (pix) { fclose(pix); char p[1024]; snprintf(p, sizeof p, "%s/model.pix", out); mc_pix_rot(p, 0, 0, 0); }
    fprintf(stderr, "model: the plugin's picture: %u frames with a pixel wrong that two colours a run allow (%u at most); %u frames "
            "lose pixels to a run of three colours or more (%llu of the console's pixels in all; %llu wrong otherwise)\n",
            pic_frames_off, pic_off_max, pic_clash_frames, (unsigned long long)pic_clash, (unsigned long long)pic_off);
    fprintf(stderr, "model: %u frames, %u cycles, %u VRAM writes, %u tone changes (%u lost), %u reads of port 5, board %d\n",
            frames, (unsigned)cf.cycles, cf.vram_writes, snd_changes, cf.snd_lost, cf.port5_reads, kind);
    mc_script_free(&s);
    return 0;
}
