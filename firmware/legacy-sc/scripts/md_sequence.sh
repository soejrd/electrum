#!/bin/zsh
# SPDX-License-Identifier: MIT
# Launch the two-track sequencer demo (examples/05_two_track.scd).
#
#   firmware/legacy-sc/scripts/md_sequence.sh
#   MD_TEMPO=96 firmware/legacy-sc/scripts/md_sequence.sh
#   MD_RECORD=1 firmware/legacy-sc/scripts/md_sequence.sh    # 8 s to ~/md_two_track.wav
#
# Needs SuperCollider 3.14 in /Applications and the plugin built in
# firmware/build. Uses its own scsynth on MD_PORT (default 57131) at 44100 Hz,
# so an open SuperCollider IDE is untouched. Nothing is installed.
#
# Stop: Ctrl-C here, or from another terminal: firmware/legacy-sc/scripts/md_sequence_stop.sh
set -euo pipefail

HERE="${0:A:h}"
LEGACY="${HERE:h}"
FW="${LEGACY:h}"
SC_APP="${SC_APP:-/Applications/SuperCollider.app}"
SCLANG="${SC_APP}/Contents/MacOS/sclang"
PORT="${MD_PORT:-57131}"
PIDFILE="${TMPDIR:-/tmp}/md_sequence_${PORT}.pid"
PLUGIN="${FW}/build/libMDVoices.scx"

if [[ ! -x "${SCLANG}" ]]; then
    echo "error: ${SCLANG} not found. Install SuperCollider.app or set SC_APP." >&2
    exit 1
fi
if [[ ! -f "${PLUGIN}" ]]; then
    echo "error: ${PLUGIN} not found. Build it first:" >&2
    echo "  cmake -S firmware -B firmware/build -DCMAKE_BUILD_TYPE=Release" >&2
    echo "  cmake --build firmware/build -j" >&2
    exit 1
fi
if [[ -f "${PIDFILE}" ]] && kill -0 "$(<"${PIDFILE}")" 2>/dev/null; then
    echo "error: md_sequence is already running (pid $(<"${PIDFILE}"))." >&2
    echo "  stop it first: ${HERE}/md_sequence_stop.sh" >&2
    exit 1
fi

SCLANG_PID=""
cleanup() {
    rm -f "${PIDFILE}"
    if [[ -n "${SCLANG_PID}" ]] && kill -0 "${SCLANG_PID}" 2>/dev/null; then
        kill -INT "${SCLANG_PID}" 2>/dev/null || true
        for _ in 1 2 3 4 5; do
            kill -0 "${SCLANG_PID}" 2>/dev/null || break
            sleep 0.5
        done
        kill -0 "${SCLANG_PID}" 2>/dev/null && kill -TERM "${SCLANG_PID}" 2>/dev/null || true
        wait "${SCLANG_PID}" 2>/dev/null || true
    fi
    if [[ -x "${SC_APP}/Contents/Resources/scsynth" ]]; then
        /usr/bin/python3 - "${PORT}" <<'PY' >/dev/null 2>&1 || true
import socket, sys
def s(x):
    b = x.encode() + b'\0'
    return b + b'\0' * (-len(b) % 4)
socket.socket(socket.AF_INET, socket.SOCK_DGRAM).sendto(
    s('/quit') + s(','), ('127.0.0.1', int(sys.argv[1])))
PY
    fi
}
trap cleanup EXIT INT TERM HUP

export MD_PORT="${PORT}" MD_TEMPO="${MD_TEMPO:-120}"
"${SCLANG}" --include-path "${LEGACY}/sc" --include-path "${LEGACY}/sc/generated" \
    "${LEGACY}/examples/05_two_track.scd" &
SCLANG_PID=$!
echo "${SCLANG_PID}" > "${PIDFILE}"
trap 'kill -INT "${SCLANG_PID}" 2>/dev/null || true' INT TERM HUP
wait "${SCLANG_PID}" || true
