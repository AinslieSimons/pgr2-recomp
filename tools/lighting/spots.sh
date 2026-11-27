#!/bin/bash
# Fixed test spots: the same frames of the built-in demos under one lighting setup, kept by a name, then all the setups
# side by side. Needs the demos recording (.local/replay/demos.pad and its start snapshot; MACOS.md, "Repeatable test
# runs"). The game opens a window and plays muted up to the last spot.
#   tools/lighting/spots.sh NAME [tune-file or -] [ENV=value ..]    run a setup
#   tools/lighting/spots.sh --sweep NAME=tune-file .. [-- ENV=value ..]
#                                                                   several setups in one run: at each spot the tune file
#                                                                   changes by itself ("@read" lines), a shot for each,
#                                                                   8 reads apart (about a quarter of a second, so what
#                                                                   moves has moved a little). Between spots the first
#                                                                   setup runs: give it what has to gather as the race
#                                                                   goes by (AO's bake, the sun casters)
#   tools/lighting/spots.sh --page                                  make the comparison page again
# SPOTS="read read .." picks other frames (rising). Everything it writes stays in .local/lighting/spots (game pictures).
set -e
here=$(cd "$(dirname "$0")/../.." && pwd)
out=$here/.local/lighting/spots
spots=${SPOTS:-"3322 6942 9798"}  # signs and lamp posts; bollards and trees; city streets
page() {
    python3 -I - "$out" <<'PY'
import html, os, sys
out = sys.argv[1]
names = sorted((n for n in os.listdir(out) if os.path.isdir(os.path.join(out, n))), key=lambda n: os.path.getmtime(os.path.join(out, n)))
reads = sorted({int(f[5:-4]) for n in names for f in os.listdir(os.path.join(out, n)) if f.startswith("spot_")})
rows = ["<tr><th>read</th>" + "".join(f"<th>{html.escape(n)}</th>" for n in names) + "</tr>"]
for r in reads:
    cells = []
    for n in names:
        p = f"{n}/spot_{r}.png"
        cells.append(f'<td><a href="{p}"><img src="{p}" loading="lazy"></a></td>' if os.path.exists(os.path.join(out, p)) else "<td></td>")
    rows.append(f"<tr><th>{r}</th>{''.join(cells)}</tr>")
open(os.path.join(out, "index.html"), "w").write(
    "<!doctype html><title>Lighting test spots</title><style>body{background:#111;color:#ddd;font:13px sans-serif}"
    "img{width:100%;display:block}table{width:100%;table-layout:fixed;border-spacing:4px}th:first-child{width:4em}</style>"
    "<table>" + "".join(rows) + "</table>")
print(os.path.join(out, "index.html"))
PY
}
if [ "${1:-}" = --page ]; then page; exit; fi
# the demos recording cut a second past read $1, so the run ends there
cut_pad() {
    awk -v end=$(($1 + 60)) '/^#/ || $1 <= end' "$here/.local/replay/demos.pad" > "$here/.local/replay/spots.pad"
    echo "$(($1 + 60)) $(grep -v '^#' "$here/.local/replay/spots.pad" | tail -1 | cut -d' ' -f2-)" >> "$here/.local/replay/spots.pad"
}
if [ "${1:-}" = --sweep ]; then
    shift
    names=() files=()
    while [ $# -gt 0 ] && [ "$1" != -- ]; do
        names+=("${1%%=*}") files+=("${1#*=}")
        [ -f "${1#*=}" ] || { echo "no tune file ${1#*=}"; exit 1; }
        shift
    done
    [ "${1:-}" = -- ] && shift
    [ ${#names[@]} -gt 0 ] || { echo "--sweep wants NAME=tune-file .."; exit 1; }
    pgrep -x PGR2 >/dev/null && { echo "a game is already running"; exit 1; }
    mkdir -p "$out"
    tune=$out/sweep.tune
    sed 's/#.*//' "${files[0]}" | grep '=' > "$tune"
    shots="" last=0
    for spot in $spots; do
        for i in "${!names[@]}"; do
            at=$((spot + 8 * i))
            # every setting a setup leaves out is the same for all of them
            printf '@%s %s\n' $at reset $at "view = 0" $at "baked_ao = 60" $at "ao_rays = 0" $at "sun = 0" >> "$tune"
            sed 's/#.*//' "${files[$i]}" | grep '=' | sed "s/^/@$at /" >> "$tune"
            shots="$shots $((at + 6))"
            last=$((at + 6))
        done
        echo "@$((spot + 8 * ${#names[@]})) reset" >> "$tune"
    done
    cut_pad $last
    SHOTS="$shots" "$here/scripts/replay-test.sh" play spots XBE_MUTE=1 "PGR2_LIGHT_TUNE=$tune" "$@"
    for i in "${!names[@]}"; do
        mkdir -p "$out/${names[$i]}"
        rm -f "$out/${names[$i]}"/spot_*.png
        cp "$here/.local/replay/out/pgr2.log" "${files[$i]}" "$out/${names[$i]}/"
    done
    n=0
    for spot in $spots; do
        for i in "${!names[@]}"; do
            n=$((n + 1))
            shot=$here/.local/replay/out/shot_$(printf %02d $n).png
            [ -f "$shot" ] && cp "$shot" "$out/${names[$i]}/spot_$spot.png" || echo "no screenshot $n (${names[$i]} at $spot)"
        done
    done
    page
    exit
fi
name=${1:?a name for this setup}
tune=${2:--}
shift
[ $# -gt 0 ] && shift
pgrep -x PGR2 >/dev/null && { echo "a game is already running"; exit 1; }
cut_pad ${spots##* }
env_tune=()
if [ "$tune" != - ]; then
    env_tune=("PGR2_LIGHT_TUNE=$(cd "$(dirname "$tune")" && pwd)/$(basename "$tune")")
fi
SHOTS="$spots" "$here/scripts/replay-test.sh" play spots XBE_MUTE=1 ${env_tune[@]+"${env_tune[@]}"} "$@"
mkdir -p "$out/$name"
rm -f "$out/$name"/spot_*.png
n=0
for read in $spots; do
    n=$((n + 1))
    shot=$here/.local/replay/out/shot_$(printf %02d $n).png
    [ -f "$shot" ] && cp "$shot" "$out/$name/spot_$read.png" || echo "no screenshot for read $read"
done
cp "$here/.local/replay/out/pgr2.log" "$out/$name/"
[ "$tune" != - ] && cp "$tune" "$out/$name/lighting_tune.txt"
page
