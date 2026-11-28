#!/bin/bash
# Every city's bake, every set, into one AO folder, one after another; safe to stop and start again.
#   tools/aobake/all.sh AO-DIR [ID ..]
# AO-DIR: the game's metalcache/ao folder (or XBE_AO_DIR). IDs: only these cities (city.sh's numbers; all 11 without).
# A set already baked by these same tools is skipped (a note of it in .local/lighting/baked), so a run that was stopped,
# or failed somewhere, goes on from there; AO_FORCE=1 bakes all again. A set that fails or comes out larger than the
# game holds is reported at the end, and the rest go on. Needs your disc image (assets/pgr2.iso or PGR2_ISO), some
# hours and about 20 GB; stops with under AO_MIN_FREE_GB (15) free. Keeps the Mac awake. AO_DRY=1 only lists the work.
set -u
here=$(cd "$(dirname "$0")/../.." && pwd)
[ $# -ge 1 ] || { sed -n 2,9p "$0"; exit 1; }
if [ -z "${AO_AWAKE:-}" ] && command -v caffeinate >/dev/null; then AO_AWAKE=1 exec caffeinate -i "$0" "$@"; fi
mkdir -p "$1" || exit 1
ao=$(cd "$1" && pwd)
shift
ids=${*:-1 2 3 4 5 6 7 8 9 10 11}
iso=${PGR2_ISO:-$here/assets/pgr2.iso}
[ -f "$iso" ] || { echo "no disc image at $iso"; exit 1; }
# what a bake is made with: a change to any of these and every set is baked again
tools=$(cat "$here/sdk/runtime/gpu/ao_bake.h" "$here/sdk/runtime/gpu/ao_bake.mm" "$here/tools/aobake/aobake.mm" \
    "$here/tools/lighting/disc/export.py" | shasum | cut -c1-16)
notes=$here/.local/lighting/baked/$(printf %s "$ao" | shasum | cut -c1-12)
mkdir -p "$notes"
log=$notes/all-$(date +%Y%m%d-%H%M%S).log
failed=() done_now=0 skipped=0 todo=()
for id in $ids; do
    for set in day overcast night; do
        case $set in day) add=0 ;; overcast) add=256 ;; night) add=512 ;; esac
        n=$(printf %08X $((id + add)))
        if [ -z "${AO_FORCE:-}" ] && [ -f "$ao/scene_$n.pre" ] && [ "$(cat "$notes/$n" 2>/dev/null)" = "$tools" ]; then
            skipped=$((skipped + 1))
        else
            todo+=("$id $set $n")
        fi
    done
done
echo "all.sh: ${#todo[@]} sets to bake, $skipped already done with these tools; log $log"
if [ -n "${AO_DRY:-}" ]; then printf '  %s\n' ${todo[@]+"${todo[@]}"}; exit 0; fi
started=$(date +%s) i=0
for item in ${todo[@]+"${todo[@]}"}; do
    read -r id set n <<<"$item"
    i=$((i + 1))
    free=$(df -g "$ao" | awk 'NR==2 {print $4}')
    if [ "$free" -lt "${AO_MIN_FREE_GB:-15}" ]; then
        echo "all.sh: only ${free} GB free: stopped before city $id $set" | tee -a "$log"
        break
    fi
    t=$(date +%s)
    echo "all.sh: $i of ${#todo[@]}: city $id, $set (${free} GB free)" | tee -a "$log"
    rm -f "$notes/$n"
    AO_SETS=$set "$here/tools/aobake/city.sh" "$id" "$ao" >>"$log" 2>&1
    code=$?
    took=$((($(date +%s) - t) / 60))
    if [ $code = 0 ]; then
        echo "$tools" >"$notes/$n"
        done_now=$((done_now + 1))
        echo "   done in $took min: $(tail -1 "$log")" | tee -a "$log"
    elif [ $code = 3 ]; then
        failed+=("city $id $set: more than the game holds")
        echo "   TOO MUCH for the game's buffers ($took min)" | tee -a "$log"
    else
        failed+=("city $id $set: stopped with $code")
        echo "   FAILED with $code ($took min); see the log" | tee -a "$log"
        # a quit game or a stop from the keyboard ends the whole run; a bake's own failure does not
        [ $code -ge 128 ] && break
        grep -q "quit the game in" <(tail -3 "$log") && break
    fi
done
echo "all.sh: $done_now baked, $skipped already done, ${#failed[@]} failed, $((($(date +%s) - started) / 60)) min" | tee -a "$log"
[ ${#failed[@]} -gt 0 ] && printf '  %s\n' "${failed[@]}" | tee -a "$log"
[ ${#failed[@]} -eq 0 ]
