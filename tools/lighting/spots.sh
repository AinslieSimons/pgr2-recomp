#!/bin/bash
# Fixed test spots: the same frames of the built-in demos under one lighting setup, kept by a name, then all the setups
# side by side. Needs the demos recording (.local/replay/demos.pad and its start snapshot; MACOS.md, "Repeatable test
# runs"). The game opens a window and plays muted up to the last spot.
#   tools/lighting/spots.sh NAME [tune-file or -] [ENV=value ..]    run a setup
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
name=${1:?a name for this setup}
tune=${2:--}
shift
[ $# -gt 0 ] && shift
pgrep -x PGR2 >/dev/null && { echo "a game is already running"; exit 1; }
last=${spots##* }
# the demos recording cut a second past the last spot, so the run ends there
awk -v end=$((last + 60)) '/^#/ || $1 <= end' "$here/.local/replay/demos.pad" > "$here/.local/replay/spots.pad"
echo "$((last + 60)) $(grep -v '^#' "$here/.local/replay/spots.pad" | tail -1 | cut -d' ' -f2-)" >> "$here/.local/replay/spots.pad"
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
