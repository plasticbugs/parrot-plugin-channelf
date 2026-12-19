#!/usr/bin/env python3
# test/cf/tonewav.py TONES OUT.wav [SECONDS]: MAME 0.288's Channel F sound
# (src/mame/fairchild/channelf_a.cpp, its sound_stream_update and sound_w)
# for the beeper's switches in TONES ("MODE SECONDS" a line, as the
# plugin's Mac build writes them with CF_TONES=FILE), at 48 kHz: each
# switch to a tone sets the envelope to full and forces it on for 2 ms; the
# envelope falls with a 9 ms half-life; off silences it. MAME itself can't
# record it: its stream writes past its buffer and crashes (test/cf/tone.lua).
# The level is MAME's: full scale at the envelope's top, the speaker's gain 1.
#
# It is the reference for tools/wavlevel.py --check --emulator --span: the
# game's own loudness, on the machine it was made for.
import math, struct, sys, wave

RATE = 48000
src, out = sys.argv[1], sys.argv[2]
ev = []
for line in open(src):
    p = line.split()
    if len(p) == 2:
        ev.append((float(p[1]), int(p[0])))
end = float(sys.argv[3]) if len(sys.argv) > 3 else (ev[-1][0] + 1.0 if ev else 1.0)

incr = int(65536.0 / (RATE / 1000.0 / 2.0))          # m_incr (an int)
min_ontime = RATE // 1000 * 2                        # m_min_ontime
decay = math.exp((-0.693 / 9e-3) / RATE)             # m_decay_mult
masks = {1: 0x00010000, 2: 0x00020000, 3: 0x00140000}

mode, env, counter, forced = 0, 0, 0, 0
samples = []
i = 0
n = int(end * RATE)
for s in range(n):
    t = s / RATE
    while i < len(ev) and ev[i][0] <= t:
        m = ev[i][1]
        i += 1
        if m == mode:
            continue
        mode = m
        if m == 0:
            env, forced = 0, 0
        else:
            env, forced = 0x7fff, min_ontime
    if mode == 0:
        samples.append(0.0)                          # (sound off: MAME returns at once, nothing counts)
        continue
    mask = masks[mode]
    if forced > 0 or (counter & mask) == mask:
        samples.append(env / 32768.0)
    else:
        samples.append(0.0)
    counter = (counter + incr) & 0xffffffff
    env = int(env * decay)
    if forced > 0:
        forced -= 1

w = wave.open(out, 'wb')
w.setnchannels(1); w.setsampwidth(2); w.setframerate(RATE)
w.writeframes(b''.join(struct.pack('<h', max(-32768, min(32767, int(round(v * 32767))))) for v in samples))
w.close()
print(f"{out}: {len(ev)} switches, {n / RATE:.1f} s")
