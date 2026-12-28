#!/bin/bash
# Random buttons and encoders on the instrument, with checks for memory errors: six runs side by side, about a minute.
#   firmware/scripts/fuzz-panel.sh [first seed] [seconds]
# Desktop only. A finding prints its seed; runs with "0" at the end repeat almost exactly.
cd "$(dirname "$0")/../.." || exit 1
seed=${1:-1}; seconds=${2:-45}
build=${TMPDIR:-/tmp}/electrum-fuzz; flags="-fsanitize=address,undefined -fno-sanitize=shift-base -fno-omit-frame-pointer"
cmake -S firmware -B "$build" -DCMAKE_BUILD_TYPE=RelWithDebInfo -DMD_VOICE_SET=MDKIT -DMD_BUILD_SC_PLUGIN=OFF \
  -DCMAKE_C_FLAGS="$flags" -DCMAKE_CXX_FLAGS="$flags" > /dev/null || exit 1
cmake --build "$build" -j8 --target panel_fuzz_test > "$build/build.log" 2>&1 || { tail -30 "$build/build.log"; exit 1; }
export UBSAN_OPTIONS=print_stacktrace=1 ASAN_OPTIONS=detect_leaks=0
pids=(); for i in 0 1 2 3 4 5; do "$build/panel_fuzz_test" $((seed+i)) "$seconds" $((i%2)) > "$build/run$i.log" 2>&1 & pids+=($!); done
failed=0
for i in 0 1 2 3 4 5; do
  wait "${pids[$i]}" && ! grep -q "runtime error" "$build/run$i.log" || { failed=1; echo "== seed $((seed+i))"; grep -E "runtime error|ERROR:|SUMMARY|problem|Assert" "$build/run$i.log" | sort | uniq -c | head -20; echo "   $build/run$i.log"; }
  grep "fine" "$build/run$i.log"
done
exit $failed
