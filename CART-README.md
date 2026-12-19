# Channel F

Plays Channel F games, and the console's own Hockey and Tennis, on the ColecoVision.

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
- Started on its own (from SYSTEMS on Home), it runs the console's own games.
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

GPL-2.0-or-later. The source is at <https://github.com/plasticbugs/parrot-plugin-channelf>
