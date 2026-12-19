#!/bin/sh
# test/cf/all.sh [FRAMES] [SCRIPT]: test/cf/compare.sh for the console's own
# games and every game in $CF_ROMS (each GAME.zip with its GAME.bin), four
# at a time, then a line each: what matched.
here=$(cd "$(dirname "$0")" && pwd)
top=$(cd "$here/../.." && pwd)
frames=${1:-3600}; script=${2:-$here/play.txt}
roms=${CF_ROMS:?CF_ROMS: the folder with channelf.zip and the games}
out=${CF_OUT:-$top/test/out/cf}
mkdir -p "$out"
games="none $(cd "$roms" && ls *.bin | sed 's/\.bin$//')"
# (the model is built once, before the runs share it)
cc -std=c11 -O2 -Wall -Wextra -I"$top/lib" -o "$out/model" "$here/model.c" "$top/src/chanf.c" "$top/src/cfvideo.c" "$top/lib/arcade/arcscreen.c" "$top/lib/arcade/arclist.c" || exit 1
export CF_NO_BUILD=1
printf '%s\n' $games | xargs -P 4 -I{} sh -c '"$1/compare.sh" "$2" "$3" "$4" >"$5/$2.txt" 2>&1' sh "$here" {} "$frames" "$script" "$out"
status=0
for g in $games; do
    t=$out/$g.txt
    f8=$(grep -E '^  f8 ' "$t" | awk '{print $2}')
    sp=$(grep -E '^  scratchpad ' "$t" | awk '{print $2}')
    px=$(grep -E '^  picture ' "$t" | awk '{print $2}')
    vr=$(grep -E '^vram:' "$t" | sed 's/^vram: //; s/ frames match.*//; s/ of /\//')
    tn=$(grep -E '^tone:' "$t" | sed 's/^tone: //; s/,.*//; s/ (.*//')
    p5=$(grep -E '^model: [0-9]* frames' "$t" | sed 's/.* \([0-9]*\) reads of port 5.*/\1/')
    pic=$(grep -E "^model: the plugin's picture" "$t" | sed 's/.*picture: \([0-9]*\) frames with a pixel wrong.*; \([0-9]*\) frames lose pixels.*(\([0-9]*\) of.*/wrong \1, clash frames \2 (\3 px)/')
    printf '%-9s f8 %-10s scratch %-10s vram %-10s pictures %-8s tone %-20s plugin picture %s\n' "$g" "$f8" "$sp" "$vr" "$px" "$tn" "$pic"
    grep -q 'differ\|FAIL\|stopped' "$t" && status=1
done
exit $status
