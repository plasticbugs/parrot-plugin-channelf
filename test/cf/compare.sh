#!/bin/sh
# test/cf/compare.sh GAME [FRAMES] [SCRIPT]: the plugin's Channel F
# (src/chanf.c) beside MAME 0.288's channelf, frame by frame: the F8's
# registers and scratchpad, the video and cartridge RAM, and the pictures.
# GAME is a name in MAME's software list (hash/channelf.xml), or "none" for
# the console's own games. Its zip is $CF_ROMS/GAME.zip (the ROM as MAME
# names it), with $CF_ROMS/GAME.bin beside it for the model, and the BIOS
# is $CF_ROMS/channelf.zip (sl31253.rom and sl31254.rom). CF_HASH is
# MAME's hash folder (Homebrew's by default). MAME runs headless
# (tools/mame-compare/mame-dump.sh). Out: $CF_OUT/GAME (default test/out/cf).
set -e
here=$(cd "$(dirname "$0")" && pwd)
top=$(cd "$here/../.." && pwd)
game=$1; frames=${2:-1800}; script=$3
[ -n "$game" ] || { echo "usage: test/cf/compare.sh GAME|none [FRAMES] [SCRIPT]" >&2; exit 2; }
roms=${CF_ROMS:?CF_ROMS: the folder with channelf.zip and the game zips}
hash=${CF_HASH:-$(brew --prefix 2>/dev/null)/share/mame/hash}
out=${CF_OUT:-$top/test/out/cf}/$game
mkdir -p "$out" "$top/test/out/cf"
model=$top/test/out/cf/model
[ -n "$CF_NO_BUILD" ] || cc -std=c11 -O2 -Wall -Wextra -I"$top/lib" -o "$model" "$here/model.c" "$top/src/chanf.c" "$top/src/cfvideo.c" "$top/lib/arcade/arcscreen.c" "$top/lib/arcade/arclist.c"
bios=$out/bios; mkdir -p "$bios"
unzip -o -q -j "$roms/channelf.zip" sl31253.rom sl31254.rom -d "$bios"

set -- -roms "$roms/channelf.zip" -media bios sl31253 -frames "$frames" -lua "$here/vram.lua" -lua "$here/tone.lua"
mset="-bios $bios/sl31253.rom $bios/sl31254.rom -frames $frames -out $out"
cram=0
if [ "$game" != none ]; then
    set -- "$@" -roms "$roms/$game.zip" -media cart "$game" -hash "$hash"
    mset="$mset -cart $roms/$game.bin"
    case $game in
        maze|mazea|hangman|ordtvlng|ratmal) cram=1024 ;;
        schach) cram=2048 ;;
    esac
fi
[ -n "$script" ] && { set -- "$@" -script "$script"; mset="$mset -script $script"; }
VRAM_OUT=$out/mame.vram TONE_OUT=$out/mame.tone "$top/tools/mame-compare/mame-dump.sh" "$here/chanf.desc" "$out" "$@" >"$out/dump.txt" 2>&1 ||
    { tail -5 "$out/dump.txt"; exit 1; }
# shellcheck disable=SC2086
"$model" $mset
status=0
"$top/tools/mame-compare/compare.py" "$here/chanf.desc" "$out/mame.dump" "$out/model.dump" "$out/mame.pix" "$out/model.pix" || status=1
"$here/vramcmp.py" "$out/mame.vram" "$out/model.vram" $cram || status=1
if cmp -s "$out/mame.tone" "$out/model.tone"; then
    echo "tone: $(wc -l <"$out/mame.tone" | tr -d ' ') changes, all at the same cycle"
else
    echo "tone: the changes differ ($(wc -l <"$out/mame.tone" | tr -d ' ') in MAME, $(wc -l <"$out/model.tone" | tr -d ' ') in the model): diff $out/mame.tone $out/model.tone"
    status=1
fi
exit $status
