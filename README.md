# Channel F

Plays Channel F games, and the Hockey and Tennis games built into the Channel F, on the ColecoVision.

## Controls

The console's controller 1 is player 1's hand controller (the right one), and controller 2 is player 2's.

- Stick: moves the knob forward, back, left and right
- Left fire button: pushes the knob down
- Right fire button: pulls the knob up
- Keypad 7 and 9: twist the knob left and right
- Keypad 1, 2, 3 and 4: the console's TIME, HOLD, MODE and START buttons (on either controller)
- A USB pad: the d-pad or left stick moves. The bottom face button (B on a Nintendo pad) pushes down, and the right one (A) pulls up. L and R, ZL and ZR, or the right stick twist. The left face button (Y) is TIME, the top one (X) HOLD, Select MODE and Start START.
- Pad 1 is player 1 and pad 2 player 2. Hold Select and press R to make a pad player 2, or L for player 1 (MODE is pressed too).
- RESET, or both fire buttons and \* held for 2 seconds (Select and Start on a USB pad): back to the cart's menu

## What it needs

- The Channel F's BIOS, its two 1K halves, in `/BIOS` as `sl31253.bin` and `sl31254.bin`. They're found by their contents, so MAME's `channelf.zip` or No-Intro's BIOS zips in `/BIOS` work too. The menu asks for them if they aren't there.
- Games go in `/Channel F`: `.bin`, `.chf`, or No-Intro's `.zip`. Press A on one to play it.
- Started with no game picked (from SYSTEMS on Home), it runs the games built into the Channel F.
- For game pads, you need a powered USB hub between them and the cart, because the cart can't power them.
- It doesn't play the 256K multi-cartridges, and its BIOS is the American one (no Luxor or SABA BIOS).

## Credits

- The Channel F, from MAME 0.288's channelf driver, by Juergen Buchmueller, Frank Palazzolo and Sean Riddle, GPL-2.0-or-later: <https://github.com/mamedev/mame/tree/mame0288/src/mame/fairchild>
- The F8 processor, from MAME 0.288's F8, by Juergen Buchmueller, BSD 3-Clause: <https://github.com/mamedev/mame/tree/mame0288/src/devices/cpu/f8>
- The cartridges' boards, from MAME 0.288's Channel F slot, by Fabio Priuli, BSD 3-Clause: <https://github.com/mamedev/mame/tree/mame0288/src/devices/bus/chanf>
- Parrot Cart plugin template, SDK and lib/arcade, by the Parrot Cart contributors, MIT: <https://github.com/plasticbugs/parrot-plugin-template>
- TinyUSB, by Ha Thach and contributors, MIT: <https://github.com/hathach/tinyusb>
- Raspberry Pi Pico SDK, BSD 3-Clause: <https://github.com/raspberrypi/pico-sdk>

Channel F is a trademark of its owner. This plugin isn't made or approved by them.

## License

GPL-2.0-or-later, because MAME's Channel F driver is (`LICENSE`). The F8 in `src/f8.inc` is BSD 3-Clause, as MAME's is. `THIRD-PARTY.md` lists the parts that came from other projects. The source is at <https://github.com/plasticbugs/parrot-plugin-channelf>

## How it works

- `src/f8.inc`, `src/f8.h`: the Fairchild F8 (3850), MAME 0.288's `f8.cpp` in C. The F8 runs at 1.7898 MHz, half the console's Z80 clock, so a TV frame is 29,868 of its cycles.
- `src/chanf.c`: the machine, from MAME's `channelf.cpp` (memory, ports and their latches, the video RAM's writes) and the cartridge boards of `bus/chanf/rom.cpp`: plain ROM, Maze's and Hangman's 2102 RAM, and Schach's 2K RAM. A game's board comes from its CRC-32, as in MAME's software list.
- `src/cfvideo.c`: the 128x64 picture, of which 102x58 shows, onto the TMS9918's bitmap. Each Channel F pixel is 2 TMS pixels wide and 3 lines high. Only what changed is drawn again, and a row whose palette changed is redrawn whole.
- `src/cfsound.c`: the beeper onto the SN76489, a TV frame at a time. MAME starts each beep at full volume and lets it fall with a 9 ms half-life. The frame's tone gets the beep's average loudness over the frame. The low tone (250 Hz gated at 62.5 Hz) is played as 250 Hz with 187.5 and 312.5 Hz beside it.

### Colors

The Channel F's eight colors become the TMS9918's nearest: black, white, red (8), green (2), blue (4), light grey (14), light green (3). Light blue is the TMS9918's cyan (7). The nearest by color is grey (14), but then a light blue background and a grey one look the same, and some games use both.

### What it doesn't do

- Multi-cartridges (the 256K ones) and the Luxor and SABA BIOSes.
- A run of 8 TMS pixels can only show two colors, so where three Channel F colors meet in a run, one of them is lost. That happens in some games' busy parts.

## Building

```sh
cmake -B build -G Ninja \
  -DPICO_SDK_PATH=$HOME/pico-sdk
ninja -C build
```

That makes `build/CHANF.CVP`. Copy it into the card's `/PLUGINS/SYSTEMS` folder.

## Testing

The BIOS and the games are yours, and never go in this repository. Put the BIOS's halves (`sl31253.bin`, `sl31254.bin`) in a folder, with your games in `games/` beside them, and give it as `CF_USER`:

```sh
CF_USER=/path/to/files test/run.sh --plugin
```

That runs the plugin on the kit's model of the console, then on MAME's ColecoVision with the real kernel. Without `CF_USER`, the runs that need the BIOS are skipped.

`test/cf/compare.sh GAME` runs a game on this plugin's Channel F and on MAME 0.288's `channelf` with the same inputs. It compares the F8's registers and scratchpad and the video RAM every frame, the pictures every 30 frames, and every switch of the beeper to the cycle. `test/cf/all.sh` does every game. `CF_ROMS` is a folder with MAME's `channelf.zip` and the games, named as MAME names them.

MAME 0.288 crashes once a Channel F game beeps, because its sound writes past its buffer. `test/cf/tone.lua` works around it, so the comparison runs, and `test/cf/tonewav.py` makes MAME's sound from the beeper's switches for the loudness check.

`test/bench.c` is the plugin's work for each TV frame, for `tools/armcount` (the cart's processor at 150 MHz).

- docs/getting-started.md: installing the tools, and using the card
- docs/testing.md: the models, MAME, and how loud
- docs/release-checklist.md: what to check before you tag a release
