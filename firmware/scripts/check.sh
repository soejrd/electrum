#!/bin/sh
# SPDX-License-Identifier: MIT
# One-stop firmware checks. Run from anywhere.
#   firmware/scripts/check.sh [all|native|sim|display]
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
BUILD="$ROOT/firmware/build/live"
MODE=${1:-all}
JOBS=${JOBS:-4}

native() {
    cmake -S "$ROOT/firmware" -B "$BUILD" -DMD_BUILD_SC_PLUGIN=OFF -DMD_VOICE_SET=MDKIT -DCMAKE_BUILD_TYPE=Release
    cmake --build "$BUILD" -j "$JOBS"
    ctest --test-dir "$BUILD" --output-on-failure
}

sim() {
    if [ -z "${MD_LIVE_LIBRARY:-}" ] && [ "$(uname)" != Darwin ]; then
        MD_LIVE_LIBRARY="$BUILD/libmd_live.so"; export MD_LIVE_LIBRARY
    fi
    for t in trigger picker settings mute reconnect storage filter amp mix_fx fx_setup; do
        echo "== simulator/tests/native_$t.py"
        python3 "$ROOT/simulator/tests/native_$t.py"
    done
}

display() {
    sh "$ROOT/simulator/display/build.sh"
    node "$ROOT/simulator/display/test.mjs"
}

case "$MODE" in
    all) native; sim ;;
    native) native ;;
    sim) sim ;;
    display) display ;;
    *) echo "usage: $0 [all|native|sim|display]" >&2; exit 2 ;;
esac
echo "check.sh $MODE: OK"
