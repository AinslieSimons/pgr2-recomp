#!/bin/sh
# builds the Core Audio probe (macOS only) into build/audio_probe
set -e
cd "$(dirname "$0")/../.."
mkdir -p build
clang++ -std=c++17 -O2 -Wall -Isdk/runtime -o build/audio_probe tools/audio_probe/probe.cpp sdk/runtime/audio/ac3.cpp \
    -framework CoreAudio -framework AudioToolbox -framework CoreFoundation
echo "built build/audio_probe"
clang++ -std=c++17 -O2 -Wall -Isdk/runtime -o build/ac3test tools/audio_probe/ac3test.cpp sdk/runtime/audio/ac3.cpp
echo "built build/ac3test (tools/audio_probe/ac3test.sh checks the encoder against macOS's AC-3 decoder)"
