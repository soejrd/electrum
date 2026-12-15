#!/bin/sh
# Builds exact.wasm (the voices as on the desktop) and trim.wasm (MD_VOICE_TRIM=1, the
# Seed's cheaper voices) for the voice lab. Both contain the private tables from
# reference/out: they are ignored by git; never commit or publish them.
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$HERE/../.." && pwd)
M="$ROOT/reference/machines"
# Homebrew LLVM + lld on macOS (as simulator/display/build.sh); clang/wasm-ld elsewhere.
if [ -z "${WASM_CC:-}" ]; then
    if [ -x /opt/homebrew/opt/llvm/bin/clang ]; then WASM_CC=/opt/homebrew/opt/llvm/bin/clang; else WASM_CC=clang; fi
fi
if [ -z "${WASM_LD:-}" ]; then
    if [ -x /opt/homebrew/opt/lld/bin/wasm-ld ]; then WASM_LD=/opt/homebrew/opt/lld/bin/wasm-ld; else WASM_LD=wasm-ld; fi
fi
SOURCES="$HERE/lab.c"
for m in bd sd xt cp rs cb ch cy ma cl xc b2; do SOURCES="$SOURCES $M/trx/$m/md_trx_$m.c"; done
for m in bd sd xt cp rs cb hh cy; do SOURCES="$SOURCES $M/efm/$m/md_efm_$m.c"; done
for m in bd sd mt ml ma rs rc cc hh; do SOURCES="$SOURCES $M/pi/$m/md_pi_$m.c"; done
EXPORTS=""
for e in lab_count lab_name lab_controls lab_control_name lab_select lab_set lab_trigger lab_out lab_render; do EXPORTS="$EXPORTS --export=$e"; done
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
for variant in exact trim; do
    TRIM=0; [ "$variant" = trim ] && TRIM=1
    objects=""
    for s in $SOURCES; do
        o="$TMP/$variant-$(basename "$s" .c).o"
        "$WASM_CC" --target=wasm32-unknown-unknown -std=c99 -O2 -ffreestanding -fno-builtin \
            -DMD_VOICE_TRIM=$TRIM -I"$M/common" -I"$M" -I"$M/efm/bd" -c "$s" -o "$o"
        objects="$objects $o"
    done
    "$WASM_LD" --no-entry $EXPORTS --export-memory --initial-memory=16777216 --max-memory=16777216 $objects -o "$HERE/$variant.wasm"
done
echo "Built exact.wasm and trim.wasm"
