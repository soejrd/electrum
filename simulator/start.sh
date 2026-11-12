#!/bin/sh
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
cmake -S "$HERE/../firmware" -B "$HERE/../firmware/build/live" -DMD_BUILD_SC_PLUGIN=OFF -DMD_VOICE_SET=PANEL -DCMAKE_BUILD_TYPE=Release
cmake --build "$HERE/../firmware/build/live" --target md_live -j 4
exec python3 "$HERE/native.py" --port "${MD_PANEL_HTTP:-8766}"
