// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) Juergen Buchmueller (MAME's F8 core); C port for Parrot Cart
//
// f8.h -- the Fairchild F8 (3850) as MAME 0.288 runs it (src/devices/cpu/f8/f8.cpp).
// f8.inc is the core itself: a template that a board's .c file includes
// after defining its memory and ports (F8_RD, F8_WR, F8_IN, F8_OUT), so
// they are inlined (as the kit's lib/z80 does).
#pragma once
#include <stdint.h>

typedef struct {
    uint16_t pc0, pc1;                  // program counters (PC1 is the "stack")
    uint16_t dc0, dc1;                  // data counters
    uint8_t a, w, is;                   // accumulator, status (I O Z C S), scratchpad pointer
    uint8_t dbus;                       // the data bus: the next opcode, fetched at the end of the last instruction
    uint16_t io;                        // the last I/O address
    int32_t icount;                     // cycles left in this slice (MAME's m_icount)
    uint8_t r[64];                      // the 64-byte scratchpad (R0-R8, J, H, K, Q, then ISAR's)
} f8_t;

// status flags
#define F8_S 0x01                       // sign (set when the result is positive: MAME's "complementary")
#define F8_C 0x02                       // carry
#define F8_Z 0x04                       // zero
#define F8_O 0x08                       // overflow
#define F8_I 0x10                       // interrupt control bit
