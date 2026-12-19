// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) Juergen Buchmueller (MAME's F8 core); C port for Parrot Cart
//
// f8.inc -- the Fairchild F8 (3850), MAME 0.288's src/devices/cpu/f8/f8.cpp
// in C, line for line: the same ROMC cycles, the same cycle counts (4 for
// a short cycle, 6 for a long one), the same flags and decimal add, and
// the next opcode fetched at the end of each instruction. Its license is
// MAME's for that file, BSD 3-Clause (THIRD-PARTY.md).
//
// A template: the board's .c file defines these and then includes it,
//   F8_RD(a)      a byte of the program space (16-bit address)
//   F8_WR(a, v)   a write to it
//   F8_IN(p)      a byte from I/O port p (8-bit)
//   F8_OUT(p, v)  a write to I/O port p
//   F8_HOT        a function attribute for the core (a section, or nothing)
// and calls f8_reset() once, then f8_execute() with cpu->icount set to
// the cycles to run: it runs whole instructions while icount > 0, as
// MAME's execute_run does, and leaves icount at 0 or below.
//
// Not here, as in MAME's channelf (nothing in it uses them): interrupts
// are taken as MAME does, but nothing raises one, so the vector comes from
// f8_irq_vector (0) if a board ever sets irq_request.
#include "f8.h"

#ifndef F8_HOT
#define F8_HOT
#endif

#define F8_cS 4
#define F8_cL 6

static int f8_irq_request;              // (no board here raises one)

// ---- the ROMC cycles: what the CPU and its support chips do on each -----------------------
static inline void f8_romc_00(f8_t *c, int insttim) {          // instruction fetch
    c->dbus = F8_RD(c->pc0);
    c->pc0 += 1;
    c->icount -= insttim;
}
static inline void f8_romc_01(f8_t *c) {                       // relative branch by the byte at PC0
    c->dbus = F8_RD(c->pc0);
    c->pc0 += (int8_t)c->dbus;
    c->icount -= F8_cL;
}
static inline void f8_romc_02(f8_t *c) {                       // read (DC0), DC0++
    c->dbus = F8_RD(c->dc0);
    c->dc0 += 1;
    c->icount -= F8_cL;
}
static inline void f8_romc_03(f8_t *c, int insttim) {          // immediate operand fetch
    c->dbus = F8_RD(c->pc0);
    c->io = c->dbus;
    c->pc0 += 1;
    c->icount -= insttim;
}
static inline void f8_romc_04(f8_t *c) {                       // PC1 into PC0
    c->pc0 = c->pc1;
    c->icount -= F8_cS;
}
static inline void f8_romc_05(f8_t *c) {                       // write (DC0), DC0++
    F8_WR(c->dc0, c->dbus);
    c->dc0 += 1;
    c->icount -= F8_cL;
}
static inline void f8_romc_06(f8_t *c) {
    c->dbus = (uint8_t)(c->dc0 >> 8);
    c->icount -= F8_cL;
}
static inline void f8_romc_07(f8_t *c) {
    c->dbus = (uint8_t)(c->pc1 >> 8);
    c->icount -= F8_cL;
}
static inline void f8_romc_08(f8_t *c) {                       // PC0 into PC1, PC0 cleared
    c->pc1 = c->pc0;
    c->dbus = 0;
    c->pc0 = 0;                                                 // (MAME's romc08 callback: 0 on the Channel F)
    c->icount -= F8_cL;
}
static inline void f8_romc_09(f8_t *c) {
    c->dbus = (uint8_t)c->dc0;
    c->icount -= F8_cL;
}
static inline void f8_romc_0a(f8_t *c) {                       // DC0 += signed data bus
    c->dc0 += (int8_t)c->dbus;
    c->icount -= F8_cL;
}
static inline void f8_romc_0b(f8_t *c) {
    c->dbus = (uint8_t)c->pc1;
    c->icount -= F8_cL;
}
static inline void f8_romc_0c(f8_t *c) {                       // the byte at PC0 into PC0's low byte
    c->dbus = F8_RD(c->pc0);
    c->pc0 = (uint16_t)((c->pc0 & 0xff00) | c->dbus);
    c->icount -= F8_cL;
}
static inline void f8_romc_0d(f8_t *c) {
    c->pc1 = (uint16_t)(c->pc0 + 1);
    c->icount -= F8_cS;
}
static inline void f8_romc_0e(f8_t *c) {                       // the byte at PC0 into DC0's low byte
    c->dbus = F8_RD(c->pc0);
    c->dc0 = (uint16_t)((c->dc0 & 0xff00) | c->dbus);
    c->icount -= F8_cL;
}
static inline void f8_romc_0f(f8_t *c, uint16_t *vector) {     // interrupt vector, low byte
    *vector = 0;                                                // (standard_irq_callback: nothing here gives one)
    c->dbus = (uint8_t)*vector;
    c->pc1 = c->pc0;
    c->pc0 = (uint16_t)((c->pc0 & 0xff00) | c->dbus);
    c->icount -= F8_cL;
}
static inline void f8_romc_10(f8_t *c) { c->icount -= F8_cL; }
static inline void f8_romc_11(f8_t *c) {                       // the byte at PC0 into DC0's high byte
    c->dbus = F8_RD(c->pc0);
    c->dc0 = (uint16_t)((c->dc0 & 0x00ff) | (c->dbus << 8));
    c->icount -= F8_cL;
}
static inline void f8_romc_12(f8_t *c) {
    c->pc1 = c->pc0;
    c->pc0 = (uint16_t)((c->pc0 & 0xff00) | c->dbus);
    c->icount -= F8_cL;
}
static inline void f8_romc_13(f8_t *c, uint16_t vector) {
    c->dbus = (uint8_t)(vector >> 8);
    c->pc0 = (uint16_t)((c->pc0 & 0x00ff) | (c->dbus << 8));
    c->w &= (uint8_t)~F8_I;
    c->icount -= F8_cL;
}
static inline void f8_romc_14(f8_t *c) {
    c->pc0 = (uint16_t)((c->pc0 & 0x00ff) | (c->dbus << 8));
    c->icount -= F8_cL;
}
static inline void f8_romc_15(f8_t *c) {
    c->pc1 = (uint16_t)((c->pc1 & 0x00ff) | (c->dbus << 8));
    c->icount -= F8_cL;
}
static inline void f8_romc_16(f8_t *c) {
    c->dc0 = (uint16_t)((c->dc0 & 0x00ff) | (c->dbus << 8));
    c->icount -= F8_cL;
}
static inline void f8_romc_17(f8_t *c) {
    c->pc0 = (uint16_t)((c->pc0 & 0xff00) | c->dbus);
    c->icount -= F8_cL;
}
static inline void f8_romc_18(f8_t *c) {
    c->pc1 = (uint16_t)((c->pc1 & 0xff00) | c->dbus);
    c->icount -= F8_cL;
}
static inline void f8_romc_19(f8_t *c) {
    c->dc0 = (uint16_t)((c->dc0 & 0xff00) | c->dbus);
    c->icount -= F8_cL;
}
static inline void f8_romc_1a(f8_t *c) {                       // the data bus to I/O port io
    F8_OUT((uint8_t)c->io, c->dbus);
    c->icount -= F8_cL;
}
static inline void f8_romc_1b(f8_t *c) {                       // I/O port io to the data bus
    c->dbus = F8_IN((uint8_t)c->io);
    c->icount -= F8_cL;
}
static inline void f8_romc_1c(f8_t *c, int insttim) { c->icount -= insttim; }
static inline void f8_romc_1d(f8_t *c) {                       // swap DC0 and DC1
    const uint16_t t = c->dc0;
    c->dc0 = c->dc1;
    c->dc1 = t;
    c->icount -= F8_cS;
}

// ---- flags ---------------------------------------------------------------------------
static inline void f8_clr_ozcs(f8_t *c) { c->w &= (uint8_t)~(F8_O | F8_Z | F8_C | F8_S); }
static inline void f8_set_sz(f8_t *c, uint8_t n) {
    if (n == 0) c->w |= F8_Z;
    if (~n & 0x80) c->w |= F8_S;
}
static inline uint8_t f8_add(f8_t *c, uint8_t n, uint8_t m, uint8_t cy) {
    const uint16_t r = (uint16_t)(n + m + cy);
    if (r & 0x100) c->w |= F8_C;
    if ((n ^ r) & (m ^ r) & 0x80) c->w |= F8_O;
    return (uint8_t)r;
}
static inline uint8_t f8_add_decimal(f8_t *c, uint8_t augend, uint8_t addend) {
    uint8_t tmp = (uint8_t)(augend + addend);
    uint8_t cy = 0, ic = 0;
    if (((augend + addend) & 0xff0) > 0xf0) cy = 1;
    if ((augend & 0x0f) + (addend & 0x0f) > 0x0f) ic = 1;
    f8_clr_ozcs(c);
    f8_add(c, augend, addend, 0);
    f8_set_sz(c, tmp);
    if (cy == 0 && ic == 0) tmp = (uint8_t)(((tmp + 0xa0) & 0xf0) + ((tmp + 0x0a) & 0x0f));
    if (cy == 0 && ic == 1) tmp = (uint8_t)(((tmp + 0xa0) & 0xf0) + (tmp & 0x0f));
    if (cy == 1 && ic == 0) tmp = (uint8_t)((tmp & 0xf0) + ((tmp + 0x0a) & 0x0f));
    return tmp;
}

// ISAR's post-increment and -decrement change its low 3 bits only
#define F8_IS_INC(c) ((c)->is = (uint8_t)(((c)->is & 0x38) | (((c)->is + 1) & 0x07)))
#define F8_IS_DEC(c) ((c)->is = (uint8_t)(((c)->is & 0x38) | (((c)->is - 1) & 0x07)))

// ---- the start ------------------------------------------------------------------------
// MAME's device_start (all zero) and device_reset: PC0 into PC1, PC0 cleared,
// the interrupt bit cleared, and the first opcode fetched. The scratchpad
// is the caller's to clear (MAME's starts at 0).
static void f8_reset(f8_t *c) {
    f8_romc_08(c);
    c->w &= (uint8_t)~F8_I;
    f8_romc_00(c, F8_cS);
}


// ---- running ----------------------------------------------------------------------------
static F8_HOT void f8_execute(f8_t *c) {
    do {
        const uint8_t op = c->dbus;
        uint8_t t;
        switch (op) {
        case 0x00: c->a = c->r[12]; break;                                  // LR A,KU
        case 0x01: c->a = c->r[13]; break;                                  // LR A,KL
        case 0x02: c->a = c->r[14]; break;                                  // LR A,QU
        case 0x03: c->a = c->r[15]; break;                                  // LR A,QL
        case 0x04: c->r[12] = c->a; break;                                  // LR KU,A
        case 0x05: c->r[13] = c->a; break;                                  // LR KL,A
        case 0x06: c->r[14] = c->a; break;                                  // LR QU,A
        case 0x07: c->r[15] = c->a; break;                                  // LR QL,A
        case 0x08:                                                          // LR K,P
            f8_romc_07(c); c->r[12] = c->dbus;
            f8_romc_0b(c); c->r[13] = c->dbus;
            break;
        case 0x09:                                                          // LR P,K
            c->dbus = c->r[12]; f8_romc_15(c);
            c->dbus = c->r[13]; f8_romc_18(c);
            break;
        case 0x0a: c->a = c->is; break;                                     // LR A,IS
        case 0x0b: c->is = c->a & 0x3f; break;                              // LR IS,A
        case 0x0c:                                                          // PK
            c->dbus = c->r[13]; f8_romc_12(c);
            c->dbus = c->r[12]; f8_romc_14(c);
            break;
        case 0x0d:                                                          // LR P0,Q
            c->dbus = c->r[15]; f8_romc_17(c);
            c->dbus = c->r[14]; f8_romc_14(c);
            break;
        case 0x0e:                                                          // LR Q,DC
            f8_romc_06(c); c->r[14] = c->dbus;
            f8_romc_09(c); c->r[15] = c->dbus;
            break;
        case 0x0f:                                                          // LR DC,Q
            c->dbus = c->r[14]; f8_romc_16(c);
            c->dbus = c->r[15]; f8_romc_19(c);
            break;

        case 0x10:                                                          // LR DC,H
            c->dbus = c->r[10]; f8_romc_16(c);
            c->dbus = c->r[11]; f8_romc_19(c);
            break;
        case 0x11:                                                          // LR H,DC
            f8_romc_06(c); c->r[10] = c->dbus;
            f8_romc_09(c); c->r[11] = c->dbus;
            break;
        case 0x12: c->a >>= 1; f8_clr_ozcs(c); f8_set_sz(c, c->a); break;   // SR 1
        case 0x13: c->a <<= 1; f8_clr_ozcs(c); f8_set_sz(c, c->a); break;   // SL 1
        case 0x14: c->a >>= 4; f8_clr_ozcs(c); f8_set_sz(c, c->a); break;   // SR 4
        case 0x15: c->a <<= 4; f8_clr_ozcs(c); f8_set_sz(c, c->a); break;   // SL 4
        case 0x16: f8_romc_02(c); c->a = c->dbus; break;                    // LM
        case 0x17: c->dbus = c->a; f8_romc_05(c); break;                    // ST
        case 0x18: c->a = (uint8_t)~c->a; f8_clr_ozcs(c); f8_set_sz(c, c->a); break;  // COM
        case 0x19: {                                                        // LNK
            const int cy = (c->w & F8_C) != 0;
            f8_clr_ozcs(c);
            if (cy) c->a = f8_add(c, c->a, 1, 0);
            f8_set_sz(c, c->a);
            break;
        }
        case 0x1a: f8_romc_1c(c, F8_cS); c->w &= (uint8_t)~F8_I; break;    // DI
        case 0x1b: f8_romc_1c(c, F8_cS); c->w |= F8_I; break;               // EI
        case 0x1c: f8_romc_04(c); break;                                    // POP
        case 0x1d: f8_romc_1c(c, F8_cS); c->w = c->r[9] & 0x1f; break;      // LR W,J
        case 0x1e: c->r[9] = c->w; break;                                   // LR J,W
        case 0x1f: f8_clr_ozcs(c); c->a = f8_add(c, c->a, 1, 0); f8_set_sz(c, c->a); break;  // INC

        case 0x20: f8_romc_03(c, F8_cL); c->a = c->dbus; break;             // LI
        case 0x21: f8_romc_03(c, F8_cL); f8_clr_ozcs(c); c->a &= c->dbus; f8_set_sz(c, c->a); break;  // NI
        case 0x22: f8_romc_03(c, F8_cL); f8_clr_ozcs(c); c->a |= c->dbus; f8_set_sz(c, c->a); break;  // OI
        case 0x23: f8_romc_03(c, F8_cL); f8_clr_ozcs(c); c->a ^= c->dbus; f8_set_sz(c, c->a); break;  // XI
        case 0x24: f8_romc_03(c, F8_cL); f8_clr_ozcs(c); c->a = f8_add(c, c->a, c->dbus, 0); f8_set_sz(c, c->a); break;  // AI
        case 0x25: f8_romc_03(c, F8_cL); f8_clr_ozcs(c); f8_set_sz(c, f8_add(c, (uint8_t)~c->a, c->dbus, 1)); break;  // CI
        case 0x26:                                                          // IN
            f8_romc_03(c, F8_cL);
            f8_clr_ozcs(c);
            f8_romc_1b(c);
            c->a = c->dbus;
            f8_set_sz(c, c->a);
            break;
        case 0x27:                                                          // OUT
            f8_romc_03(c, F8_cL);
            c->dbus = c->a;
            f8_romc_1a(c);
            break;
        case 0x28:                                                          // PI
            f8_romc_03(c, F8_cL);
            c->a = c->dbus;
            f8_romc_0d(c);
            f8_romc_0c(c);
            c->dbus = c->a;
            f8_romc_14(c);
            break;
        case 0x29:                                                          // JMP
            f8_romc_03(c, F8_cL);
            c->a = c->dbus;
            f8_romc_0c(c);
            c->dbus = c->a;
            f8_romc_14(c);
            break;
        case 0x2a:                                                          // DCI
            f8_romc_11(c);
            f8_romc_03(c, F8_cS);
            f8_romc_0e(c);
            f8_romc_03(c, F8_cS);
            break;
        case 0x2b: break;                                                   // NOP
        case 0x2c: f8_romc_1d(c); break;                                    // XDC
        case 0x2d: case 0x2e: case 0x2f: break;                             // (illegal)

        case 0x30: case 0x31: case 0x32: case 0x33: case 0x34: case 0x35:   // DS r
        case 0x36: case 0x37: case 0x38: case 0x39: case 0x3a: case 0x3b: {
            const int r = op & 0x0f;
            f8_clr_ozcs(c);
            t = f8_add(c, c->r[r], 0xff, 0);
            c->r[r] = t;
            f8_set_sz(c, t);
            break;
        }
        case 0x3c: case 0x3d: case 0x3e:                                    // DS ISAR, ISAR+, ISAR-
            f8_clr_ozcs(c);
            t = f8_add(c, c->r[c->is], 0xff, 0);
            c->r[c->is] = t;
            f8_set_sz(c, t);
            if (op == 0x3d) F8_IS_INC(c); else if (op == 0x3e) F8_IS_DEC(c);
            break;
        case 0x3f: break;

        case 0x40: case 0x41: case 0x42: case 0x43: case 0x44: case 0x45:   // LR A,r
        case 0x46: case 0x47: case 0x48: case 0x49: case 0x4a: case 0x4b:
            c->a = c->r[op & 0x0f];
            break;
        case 0x4c: c->a = c->r[c->is]; break;                               // LR A,ISAR
        case 0x4d: c->a = c->r[c->is]; F8_IS_INC(c); break;
        case 0x4e: c->a = c->r[c->is]; F8_IS_DEC(c); break;
        case 0x4f: break;

        case 0x50: case 0x51: case 0x52: case 0x53: case 0x54: case 0x55:   // LR r,A
        case 0x56: case 0x57: case 0x58: case 0x59: case 0x5a: case 0x5b:
            c->r[op & 0x0f] = c->a;
            break;
        case 0x5c: c->r[c->is] = c->a; break;                               // LR ISAR,A
        case 0x5d: c->r[c->is] = c->a; F8_IS_INC(c); break;
        case 0x5e: c->r[c->is] = c->a; F8_IS_DEC(c); break;
        case 0x5f: break;

        case 0x60: case 0x61: case 0x62: case 0x63:                         // LISU e
        case 0x64: case 0x65: case 0x66: case 0x67:
            c->is = (uint8_t)((c->is & 0x07) | ((op & 7) << 3));
            break;
        case 0x68: case 0x69: case 0x6a: case 0x6b:                         // LISL e
        case 0x6c: case 0x6d: case 0x6e: case 0x6f:
            c->is = (uint8_t)((c->is & 0x38) | (op & 7));
            break;

        case 0x70: case 0x71: case 0x72: case 0x73: case 0x74: case 0x75: case 0x76: case 0x77:  // LIS i
        case 0x78: case 0x79: case 0x7a: case 0x7b: case 0x7c: case 0x7d: case 0x7e: case 0x7f:
            c->a = op & 0x0f;
            break;

        case 0x80: case 0x81: case 0x82: case 0x83:                         // BT e,aa
        case 0x84: case 0x85: case 0x86: case 0x87:
            f8_romc_1c(c, F8_cS);
            if (c->w & (op & 7)) f8_romc_01(c);
            else f8_romc_03(c, F8_cS);
            break;
        case 0x88: f8_romc_02(c); f8_clr_ozcs(c); c->a = f8_add(c, c->a, c->dbus, 0); f8_set_sz(c, c->a); break;  // AM
        case 0x89: f8_romc_02(c); c->a = f8_add_decimal(c, c->a, c->dbus); break;  // AMD
        case 0x8a: f8_romc_02(c); f8_clr_ozcs(c); c->a &= c->dbus; f8_set_sz(c, c->a); break;  // NM
        case 0x8b: f8_romc_02(c); f8_clr_ozcs(c); c->a |= c->dbus; f8_set_sz(c, c->a); break;  // OM
        case 0x8c: f8_romc_02(c); f8_clr_ozcs(c); c->a ^= c->dbus; f8_set_sz(c, c->a); break;  // XM
        case 0x8d: f8_romc_02(c); f8_clr_ozcs(c); f8_set_sz(c, f8_add(c, (uint8_t)~c->a, c->dbus, 1)); break;  // CM
        case 0x8e: c->dbus = c->a; f8_romc_0a(c); break;                   // ADC
        case 0x8f:                                                          // BR7
            if ((c->is & 7) == 7) f8_romc_03(c, F8_cS);
            else f8_romc_01(c);
            break;

        case 0x90: case 0x91: case 0x92: case 0x93: case 0x94: case 0x95: case 0x96: case 0x97:  // BF t,aa
        case 0x98: case 0x99: case 0x9a: case 0x9b: case 0x9c: case 0x9d: case 0x9e: case 0x9f:
            f8_romc_1c(c, F8_cS);
            if (c->w & (op & 0x0f)) f8_romc_03(c, F8_cS);
            else f8_romc_01(c);
            break;

        case 0xa0: case 0xa1:                                               // INS 0-1
            f8_romc_1c(c, F8_cS);
            f8_clr_ozcs(c);
            c->a = F8_IN(op & 0x0f);
            f8_set_sz(c, c->a);
            break;
        case 0xa2: case 0xa3: break;
        case 0xa4: case 0xa5: case 0xa6: case 0xa7: case 0xa8: case 0xa9:   // INS 4-F
        case 0xaa: case 0xab: case 0xac: case 0xad: case 0xae: case 0xaf:
            f8_romc_1c(c, F8_cL);
            c->io = op & 0x0f;
            f8_romc_1b(c);
            f8_clr_ozcs(c);
            c->a = c->dbus;
            f8_set_sz(c, c->a);
            break;

        case 0xb0: case 0xb1:                                               // OUTS 0-1
            f8_romc_1c(c, F8_cS);
            F8_OUT(op & 0x0f, c->a);
            break;
        case 0xb2: case 0xb3: break;
        case 0xb4: case 0xb5: case 0xb6: case 0xb7: case 0xb8: case 0xb9:   // OUTS 4-F
        case 0xba: case 0xbb: case 0xbc: case 0xbd: case 0xbe: case 0xbf:
            f8_romc_1c(c, F8_cL);
            c->io = op & 0x0f;
            c->dbus = c->a;
            f8_romc_1a(c);
            break;

        case 0xc0: case 0xc1: case 0xc2: case 0xc3: case 0xc4: case 0xc5:   // AS r
        case 0xc6: case 0xc7: case 0xc8: case 0xc9: case 0xca: case 0xcb:
            f8_clr_ozcs(c); c->a = f8_add(c, c->a, c->r[op & 0x0f], 0); f8_set_sz(c, c->a);
            break;
        case 0xcc: case 0xcd: case 0xce:                                    // AS ISAR, ISAR+, ISAR-
            f8_clr_ozcs(c); c->a = f8_add(c, c->a, c->r[c->is], 0); f8_set_sz(c, c->a);
            if (op == 0xcd) F8_IS_INC(c); else if (op == 0xce) F8_IS_DEC(c);
            break;
        case 0xcf: break;

        case 0xd0: case 0xd1: case 0xd2: case 0xd3: case 0xd4: case 0xd5:   // ASD r
        case 0xd6: case 0xd7: case 0xd8: case 0xd9: case 0xda: case 0xdb:
            f8_romc_1c(c, F8_cS);
            c->a = f8_add_decimal(c, c->a, c->r[op & 0x0f]);
            break;
        case 0xdc: case 0xdd: case 0xde:                                    // ASD ISAR, ISAR+, ISAR-
            f8_romc_1c(c, F8_cS);
            c->a = f8_add_decimal(c, c->a, c->r[c->is]);
            if (op == 0xdd) F8_IS_INC(c); else if (op == 0xde) F8_IS_DEC(c);
            break;
        case 0xdf: break;

        case 0xe0: case 0xe1: case 0xe2: case 0xe3: case 0xe4: case 0xe5:   // XS r
        case 0xe6: case 0xe7: case 0xe8: case 0xe9: case 0xea: case 0xeb:
            f8_clr_ozcs(c); c->a ^= c->r[op & 0x0f]; f8_set_sz(c, c->a);
            break;
        case 0xec: case 0xed: case 0xee:                                    // XS ISAR, ISAR+, ISAR-
            f8_clr_ozcs(c); c->a ^= c->r[c->is]; f8_set_sz(c, c->a);
            if (op == 0xed) F8_IS_INC(c); else if (op == 0xee) F8_IS_DEC(c);
            break;
        case 0xef: break;

        case 0xf0: case 0xf1: case 0xf2: case 0xf3: case 0xf4: case 0xf5:   // NS r
        case 0xf6: case 0xf7: case 0xf8: case 0xf9: case 0xfa: case 0xfb:
            f8_clr_ozcs(c); c->a &= c->r[op & 0x0f]; f8_set_sz(c, c->a);
            break;
        case 0xfc: case 0xfd: case 0xfe:                                    // NS ISAR, ISAR+, ISAR-
            f8_clr_ozcs(c); c->a &= c->r[c->is]; f8_set_sz(c, c->a);
            if (op == 0xfd) F8_IS_INC(c); else if (op == 0xfe) F8_IS_DEC(c);
            break;
        case 0xff: break;
        }

        switch (op) {
        case 0x0c: case 0x1b: case 0x1c: case 0x1d:
        case 0x27: case 0x28: case 0x29:
        case 0xb4: case 0xb5: case 0xb6: case 0xb7:
        case 0xb8: case 0xb9: case 0xba: case 0xbb:
        case 0xbc: case 0xbd: case 0xbe: case 0xbf:
            // no interrupt after a privileged instruction
            f8_romc_00(c, F8_cS);
            break;
        default:
            if ((c->w & F8_I) && f8_irq_request) {                         // the freeze cycle
                uint16_t vector;
                f8_romc_10(c);
                f8_romc_1c(c, F8_cL);
                f8_romc_0f(c, &vector);
                f8_romc_13(c, vector);
            }
            f8_romc_00(c, op >= 0x30 && op <= 0x3f ? F8_cL : F8_cS);        // (DS: a long fetch)
            break;
        }
    } while (c->icount > 0);
}
