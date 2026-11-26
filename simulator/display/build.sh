#!/bin/sh
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
python3 "$HERE/generate_metadata.py"
CC=${CC:-cc}
"$CC" -std=c99 -O2 -Wall -Wextra -Werror -c "$HERE/source.c" -o "$HERE/source.o"
# Browser build: existing Homebrew LLVM + lld, no runtime library or Emscripten.
WASM_CC=${WASM_CC:-/opt/homebrew/opt/llvm/bin/clang}
WASM_LD=${WASM_LD:-/opt/homebrew/opt/lld/bin/wasm-ld}
"$WASM_CC" --target=wasm32-unknown-unknown -std=c99 -Oz -ffreestanding -fno-builtin -c "$HERE/source.c" -o "$HERE/source.wasm.o"
"$WASM_LD" --no-entry --export=md_state_ptr --export=md_framebuffer_ptr --export=md_render --export-memory --initial-memory=131072 --max-memory=131072 "$HERE/source.wasm.o" -o "$HERE/source.wasm"
# RP2350 ARM Cortex-M33 object only; no Pico SDK, drivers or flashing.
if [ "${MD_DISPLAY_ARM:-1}" = 1 ]; then
    "$WASM_CC" --target=arm-none-eabi -mcpu=cortex-m33 -mthumb -std=c99 -Oz -ffreestanding -fno-builtin -Wall -Wextra -Werror -c "$HERE/source.c" -o "$HERE/source.pico.o"
    echo 'Built native, browser WASM and Cortex-M33 renderer objects.'
else
    echo 'Built native and browser WASM renderer; ARM compile check explicitly skipped.'
fi
