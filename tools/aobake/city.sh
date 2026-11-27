#!/bin/bash
# One city's whole bake: its solid geometry from your own disc image, with what has been collected from drives.
#   tools/aobake/city.sh ID AO-DIR [aobake options ..]
# ID: the game's city index plus one, as in the file names (Chicago is 5; FINDINGS.md has the cities' order).
# AO-DIR: the game's metalcache/ao folder (or XBE_AO_DIR). Takes what is new there (the live cache while there is no
# whole bake, and the list of what the whole bake lacked) into .local/lighting/collect/city_ID: placed objects and the
# few meshes the game makes as it runs come only from there. The city's own geometry comes from the disc image
# (assets/pgr2.iso, or PGR2_ISO; without one, from drives alone). The day, overcast and night sets are different
# geometry: each is baked on its own and the three put in one scene_ID.pre in AO-DIR. AO_SETS="day" bakes fewer, in
# less time (about 11 minutes a set for Chicago on an M4 Pro). Run with the game shut. To go back to baking as you
# drive, delete the .pre. Everything holds the game's geometry: it stays in .local and on this computer.
set -e
here=$(cd "$(dirname "$0")/../.." && pwd)
[ $# -ge 2 ] || { sed -n 2,12p "$0"; exit 1; }
names=("Edinburgh" "Moscow" "Barcelona" "Washington DC" "Chicago" "Florence" "Stockholm" "Hong Kong" "Yokohama" "Sydney" "Nurburgring")
city=
[ "$1" -ge 1 ] && [ "$1" -le ${#names[@]} ] && city=${names[$(($1 - 1))]}
id=$(printf %08X "$1")
ao=$(cd "$2" && pwd)
shift 2
pgrep -x PGR2 >/dev/null && { echo "quit the game first"; exit 1; }
store=$here/.local/lighting/collect/city_$id
mkdir -p "$store"
stamp=$(date +%Y%m%d-%H%M%S)
[ -f "$ao/scene_$id.bin" ] && [ ! -f "$ao/scene_$id.pre" ] && cp -c "$ao/scene_$id.bin" "$store/$stamp-live.bin"
[ -f "$ao/scene_$id.missed.bin" ] && mv "$ao/scene_$id.missed.bin" "$store/$stamp-missed.bin"
shopt -s nullglob
drives=("$store"/*.bin)
"$here/tools/aobake/build.sh" >/dev/null
iso=${PGR2_ISO:-$here/assets/pgr2.iso}
if [ -n "$city" ] && [ -f "$iso" ]; then
    work=$store/disc  # a folder of its own: not among the drives' files
    mkdir -p "$work"
    parts=()
    for set in ${AO_SETS:-day overcast night}; do
        echo "== $city, $set"
        python3 "$here/tools/lighting/disc/export.py" "$iso" "$city" "$work/$set.bin" "$set"
        "$here/.local/bin/aobake" --lamps "$work/$set.lamps" "$@" "$work/$set.pre" "$work/$set.bin" ${drives[@]+"${drives[@]}"}
        parts+=("$work/$set.pre")
    done
    python3 "$here/tools/lighting/disc/export.py" --merge "$ao/scene_$id.pre" "${parts[@]}"
    rm -f "${parts[@]}"
else
    echo "no disc image: baking from drives alone"
    [ ${#drives[@]} -gt 0 ] || { echo "nothing collected of city $id yet: drive it first"; exit 1; }
    "$here/.local/bin/aobake" "$@" "$ao/scene_$id.pre" "${drives[@]}"
fi
