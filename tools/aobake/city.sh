#!/bin/bash
# One city's whole bake from everything collected of it so far.
#   tools/aobake/city.sh ID AO-DIR [aobake options ..]
# ID: the game's city index plus one, as in the file names (Chicago is 5; FINDINGS.md has the cities' order).
# AO-DIR: the game's metalcache/ao folder (or XBE_AO_DIR). Takes what is new there (the live cache while there is no
# whole bake, and the list of what the whole bake lacked) into .local/lighting/collect/city_ID, bakes from all of it and
# writes scene_ID.pre into AO-DIR. Run with the game shut. To go back to baking as you drive, delete the .pre.
# Everything holds the game's geometry: it stays in .local and on this computer.
set -e
here=$(cd "$(dirname "$0")/../.." && pwd)
[ $# -ge 2 ] || { sed -n 2,9p "$0"; exit 1; }
id=$(printf %08X "$1")
ao=$(cd "$2" && pwd)
shift 2
pgrep -x PGR2 >/dev/null && { echo "quit the game first"; exit 1; }
store=$here/.local/lighting/collect/city_$id
mkdir -p "$store"
stamp=$(date +%Y%m%d-%H%M%S)
[ -f "$ao/scene_$id.bin" ] && [ ! -f "$ao/scene_$id.pre" ] && cp -c "$ao/scene_$id.bin" "$store/$stamp-live.bin"
[ -f "$ao/scene_$id.missed.bin" ] && mv "$ao/scene_$id.missed.bin" "$store/$stamp-missed.bin"
ls "$store"/*.bin >/dev/null 2>&1 || { echo "nothing collected of city $id yet: drive it first"; exit 1; }
"$here/tools/aobake/build.sh" >/dev/null
"$here/.local/bin/aobake" "$@" "$ao/scene_$id.pre" "$store"/*.bin
