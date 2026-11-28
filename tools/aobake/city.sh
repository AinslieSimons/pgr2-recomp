#!/bin/bash
# One city's whole bake: its solid geometry from your own disc image, with what has been collected from drives.
#   tools/aobake/city.sh ID AO-DIR [aobake options ..]
# ID: the game's city index plus one (Chicago is 5; FINDINGS.md has the cities' order).
# AO-DIR: the game's metalcache/ao folder (or XBE_AO_DIR). A city has three sets, day, overcast and night: different
# geometry and lamps, each baked on its own into its own file, which the game loads by the race's time and weather:
#   scene_NNNNNNNN.pre with NNNNNNNN = ID for day, ID + 0x100 for overcast, ID + 0x200 for night.
# AO_SETS="day night" bakes only those (Chicago takes about 12 minutes by day, 25 each for the others on an M4 Pro).
# Takes what is new in AO-DIR (a live cache while its set has no whole bake, and the lists of what a whole bake lacked)
# into .local/lighting/collect/city_ID: placed objects and the few meshes the game makes as it runs come only from
# there, and every set bakes from all of it. The city's own geometry comes from the disc image (assets/pgr2.iso, or
# PGR2_ISO; without one, from drives alone). Run with the game shut. To go back to baking as you drive, delete the
# .pre. Everything holds the game's geometry: it stays in .local and on this computer.
set -e
here=$(cd "$(dirname "$0")/../.." && pwd)
[ $# -ge 2 ] || { sed -n 2,14p "$0"; exit 1; }
names=("Edinburgh" "Moscow" "Barcelona" "Washington DC" "Chicago" "Florence" "Stockholm" "Hong Kong" "Yokohama" "Sydney" "Nurburgring")
city=
[ "$1" -ge 1 ] && [ "$1" -le ${#names[@]} ] && city=${names[$(($1 - 1))]}
id=$1
ao=$(cd "$2" && pwd)
shift 2
# only the game whose folder this is must be shut (another copy's runs, a test's, are no matter)
game=$(dirname "$(dirname "$ao")")
for pid in $(pgrep -x PGR2 || true); do
    at=$(lsof -a -p "$pid" -d cwd -Fn 2>/dev/null | sed -n 's/^n//p')
    [ "$at" = "$game" ] && { echo "quit the game in $game first"; exit 1; }
done
# a set's file number, as the game names its scene (src/game/baked_ao.cpp)
number() {
    case $1 in day) printf %08X "$id" ;; overcast) printf %08X $((id + 0x100)) ;; night) printf %08X $((id + 0x200)) ;;
    *) echo "city.sh: no set $1" >&2; return 1 ;; esac
}
store=$here/.local/lighting/collect/city_$(printf %08X "$id")
mkdir -p "$store"
stamp=$(date +%Y%m%d-%H%M%S)
for set in day overcast night; do
    n=$(number $set)
    [ -f "$ao/scene_$n.bin" ] && [ ! -f "$ao/scene_$n.pre" ] && cp -c "$ao/scene_$n.bin" "$store/$stamp-$set-live.bin"
    [ -f "$ao/scene_$n.missed.bin" ] && mv "$ao/scene_$n.missed.bin" "$store/$stamp-$set-missed.bin"
done
shopt -s nullglob
drives=("$store"/*.bin)
"$here/tools/aobake/build.sh" >/dev/null
iso=${PGR2_ISO:-$here/assets/pgr2.iso}
for set in ${AO_SETS:-day overcast night}; do
    n=$(number $set)
    if [ -n "$city" ] && [ -f "$iso" ]; then
        work=$store/disc # a folder of its own: not among the drives' files
        mkdir -p "$work"
        echo "== $city, $set (scene_$n.pre)"
        python3 "$here/tools/lighting/disc/export.py" "$iso" "$city" "$work/$set.bin" "$set"
        "$here/.local/bin/aobake" --lamps "$work/$set.lamps" "$@" "$ao/scene_$n.pre" "$work/$set.bin" ${drives[@]+"${drives[@]}"}
    else
        echo "no disc image: baking from drives alone (scene_$n.pre)"
        [ ${#drives[@]} -gt 0 ] || { echo "nothing collected of this city yet: drive it first"; exit 1; }
        "$here/.local/bin/aobake" "$@" "$ao/scene_$n.pre" "${drives[@]}"
    fi
done
