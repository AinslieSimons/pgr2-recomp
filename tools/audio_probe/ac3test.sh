#!/bin/sh
# checks the AC-3 encoder (sdk/runtime/audio/ac3.cpp) against macOS's own AC-3 decoder: each test signal encoded,
# decoded by afconvert, compared with the input (gain and SNR per channel; lnoise also frame by frame)
set -e
cd "$(dirname "$0")/../.."
tools/audio_probe/build.sh >/dev/null
d=$(mktemp -d)
for k in tones solo noise lnoise; do
    echo "== $k"
    build/ac3test $k "$d"
    afconvert -f WAVE -d LEF32 "$d/test.ac3" "$d/dec.wav" || { echo "macOS's decoder refused the stream"; exit 1; }
    python3 tools/audio_probe/ac3compare.py "$d" $([ $k = lnoise ] && echo frames) | awk 'NR <= 6 || NR % 25 == 0'
    rm -f "$d/dec.wav"
done
rm -rf "$d"
