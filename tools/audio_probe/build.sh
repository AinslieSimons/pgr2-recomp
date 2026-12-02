#!/bin/sh
# builds the Core Audio probe (macOS only) into build/audio_probe
set -e
cd "$(dirname "$0")/../.."
mkdir -p build
clang++ -std=c++17 -O1 -Wall -o build/audio_probe tools/audio_probe/probe.cpp \
    -framework CoreAudio -framework AudioToolbox -framework CoreFoundation
echo "built build/audio_probe"
