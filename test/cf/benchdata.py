#!/usr/bin/env python3
# test/cf/benchdata.py OUT SL31253 SL31254 [GAME]: test/bench.c's bench_data
# from the BIOS's two halves and a game (a ROM, or a zip with one in it):
# "CHF1", the ROM's size and its board (src/chanf.c's cf_cart_for, by
# CRC-32: MAME's software list), the BIOS, the ROM.
import struct, sys, zipfile, zlib

MAZE, HANGMAN, CHESS, STD = 2, 3, 4, 1
boards = {0x4d42b296: MAZE, 0x0a948b61: MAZE, 0x9238d6ce: HANGMAN, 0x3a386e79: HANGMAN, 0x87752425: HANGMAN,
          0x04fb6dce: CHESS}
std = {0x42727ad5, 0x44cf1d89, 0xff4768b0, 0x7124dc59, 0x1570934b, 0xe98d4456, 0x5357c5f6, 0x0a728afc, 0x22ef49e8,
       0xbb4c24a2, 0x4aa7ea97, 0x24da0529, 0x6a64dda3, 0xa1731b52, 0x01129bcd, 0x38241e4f, 0x7f62a23c, 0xdbdc56bf,
       0x104b5e18, 0xe3c1811c, 0xc610b330, 0x7cadf0fd, 0xfdae7044, 0x65fdfe49, 0x94322c79, 0xb7eabd08, 0xc8ef3410,
       0xa61258a8, 0xa1ae99be, 0x7e5dafea, 0x5aa30c12, 0x619fcc00, 0x85e00865, 0xda351c39, 0x3fa2d4eb}
out, b1, b2 = sys.argv[1], sys.argv[2], sys.argv[3]
bios = open(b1, 'rb').read() + open(b2, 'rb').read()
assert len(bios) == 0x800, "each BIOS half is 1,024 bytes"
rom, board = b'', 0
if len(sys.argv) > 4:
    g = sys.argv[4]
    if zipfile.is_zipfile(g):
        z = zipfile.ZipFile(g)
        rom = z.read(z.infolist()[0])
    else:
        rom = open(g, 'rb').read()
    crc = zlib.crc32(rom)
    board = boards.get(crc, STD if crc in std else CHESS)
open(out, 'wb').write(b'CHF1' + struct.pack('<III', len(rom), board, 0) + bios + rom)
print(f"{out}: ROM {len(rom)} bytes, board {board}")
