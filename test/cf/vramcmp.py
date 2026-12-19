#!/usr/bin/env python3
# test/cf/vramcmp.py MAME.vram MODEL.vram [CART_RAM_BYTES]: vram.lua's file
# beside the model's, a frame at a time (8,192 bytes of video RAM, then the
# cartridge's RAM). Says how many frames match and the first that doesn't.
import sys

a, b = open(sys.argv[1], 'rb').read(), open(sys.argv[2], 'rb').read()
n = 8192 + (int(sys.argv[3]) if len(sys.argv) > 3 else 0)
fa, fb = len(a) // n, len(b) // n
if len(a) % n or len(b) % n:
    sys.exit(f"vramcmp: the files aren't whole frames of {n} bytes ({len(a)}, {len(b)}): is the cartridge RAM's size right?")
frames = min(fa, fb)
same, first = 0, None
for f in range(frames):
    x, y = a[f * n:(f + 1) * n], b[f * n:(f + 1) * n]
    if x == y:
        same += 1
    elif first is None:
        d = [i for i in range(n) if x[i] != y[i]]
        where = ', '.join(f"{'vram' if i < 8192 else 'cart'} {i if i < 8192 else i - 8192:#06x} {x[i]:02x}/{y[i]:02x}" for i in d[:6])
        first = f"frame {f + 1}: {len(d)} bytes differ ({where})"
print(f"vram: {same} of {frames} frames match" + (f"; first difference {first}" if first else ""))
sys.exit(0 if same == frames and fa == fb else 1)
