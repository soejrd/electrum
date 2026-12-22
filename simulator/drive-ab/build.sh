#!/bin/sh
# Builds drive.wasm and the dry loops for the drive section of the Filter A/B listening page (drive.js).
# The loops are recordings of the MD voices, so git ignores them.
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
F="$HERE/../../firmware"
CXX=${WASM_CXX:-/opt/homebrew/opt/llvm/bin/clang++}
LD=${WASM_LD:-/opt/homebrew/opt/lld/bin/wasm-ld}
sed -n '/^class TrackInsert {/,/^};/p' "$F/src/core/mix_fx.h" > "$HERE/insert.inc"
"$CXX" --target=wasm32-unknown-unknown -std=c++17 -O2 -ffreestanding -fno-builtin -fno-exceptions -fno-rtti -nostdinc++ \
    -I"$HERE/std" -I"$HERE" -I"$F/src" -c "$HERE/lab.cpp" -o "$HERE/lab.o"
"$LD" --no-entry --export=lab_dry --export=lab_fade --export=lab_out --export=lab_render --export-memory "$HERE/lab.o" -o "$HERE/drive.wasm"
rm "$HERE/lab.o"
mkdir -p "$HERE/voices"
"${DRIVE_MEASURE:-$F/build/live/drive_measure}" clips "$HERE/voices"
