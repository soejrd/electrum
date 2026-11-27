#!/bin/zsh
# SPDX-License-Identifier: MIT
# Launch the live stress demo (examples/04_stress.scd) on macOS.
#
#   firmware/legacy-sc/scripts/md_stress.sh                 # 16 tracks, live audio
#   MD_TRACKS=20 firmware/legacy-sc/scripts/md_stress.sh    # 20-voice stress case
#   MD_RECORD=1 firmware/legacy-sc/scripts/md_stress.sh     # 20 s to ~/md_stress_live.wav
#
# Requires SuperCollider 3.14 in /Applications and the plugin built in
# firmware/build. Runs sclang with firmware/legacy-sc/sc on its include path; it does not
# install anything into ~/Library. The demo uses its own scsynth on MD_PORT
# (default 57130), so an open SuperCollider IDE is not affected.
#
# Stop: Ctrl-C here, or from another terminal: firmware/legacy-sc/scripts/md_stop.sh
set -euo pipefail

HERE="${0:A:h}"
LEGACY="${HERE:h}"
FW="${LEGACY:h}"
SC_APP="${SC_APP:-/Applications/SuperCollider.app}"
SCLANG="${SC_APP}/Contents/MacOS/sclang"
PORT="${MD_PORT:-57130}"
PIDFILE="${TMPDIR:-/tmp}/md_stress_${PORT}.pid"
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
    echo "error: md_stress is already running (pid $(<"${PIDFILE}"))." >&2
    echo "  stop it first: ${HERE}/md_stop.sh" >&2
    exit 1
fi

SCLANG_PID=""
cleanup() {
    rm -f "${PIDFILE}"
    # Stop the language process first (it owns the server), then ask the
    # private server to quit in case sclang was killed outright.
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
sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
sock.sendto(s('/quit') + s(','), ('127.0.0.1', int(sys.argv[1])))
PY
    fi
}
trap cleanup EXIT INT TERM HUP

# SuperCollider's Qt runtime probes CPU features through sysctl; the macOS
# sandbox can block that, so run this as a normal user process.
export MD_PORT="${PORT}" MD_TRACKS="${MD_TRACKS:-16}"
"${SCLANG}" --include-path "${LEGACY}/sc" --include-path "${LEGACY}/sc/generated" \
    "${LEGACY}/examples/04_stress.scd" &
SCLANG_PID=$!
echo "${SCLANG_PID}" > "${PIDFILE}"
# Forward interactive stop signals to sclang, then let cleanup run.
trap 'kill -INT "${SCLANG_PID}" 2>/dev/null || true' INT TERM HUP
wait "${SCLANG_PID}" || true
