#!/bin/bash
# Builds aobake (macOS) into .local/bin.
set -e
here=$(cd "$(dirname "$0")/../.." && pwd)
mkdir -p "$here/.local/bin"
clang++ -std=c++20 -O2 -fobjc-arc -framework Metal -framework Foundation -I "$here/sdk/runtime" \
    "$here/tools/aobake/aobake.mm" "$here/sdk/runtime/gpu/ao_bake.mm" -o "$here/.local/bin/aobake"
echo "$here/.local/bin/aobake"
