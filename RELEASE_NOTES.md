The first release. Channel F plays Channel F cartridges on the ColecoVision, and the Hockey and Tennis games built into the Channel F when no game is picked.

- It needs the Channel F's BIOS, its two halves, in `/BIOS` as `sl31253.bin` and `sl31254.bin`. MAME's `channelf.zip` or No-Intro's BIOS zips work too. No ROMs or games come with it.
- Put games in `/Channel F` as .bin or .chf files, or No-Intro's zips, and press A on one to play it.
- Controller 1 is player 1's hand controller and controller 2 is player 2's. The stick moves the knob, the fire buttons push it down and pull it up, and keypad 7 and 9 twist it. Keypad 1 to 4 are the console's TIME, HOLD, MODE and START buttons.
- USB pads work too, through a powered USB hub.
- It doesn't play the 256K multi-cartridges, and its BIOS is the American one.

It's made from MAME 0.288's Channel F (GPL-2.0-or-later) and F8 (BSD 3-Clause), with TinyUSB (MIT) and OGX-Mini's Xbox pad drivers (MIT). The plugin is under the GPL-2.0-or-later. The README and THIRD-PARTY.md have the full credits.

Source: https://github.com/plasticbugs/parrot-plugin-channelf/tree/v0.1.0
