#!/bin/zsh
# SPDX-License-Identifier: MIT
# Stop the live stress demo started by md_stress.sh.
#
#   firmware/legacy-sc/scripts/md_stop.sh
#
# First asks the demo's private scsynth instance on MD_PORT (default 57130) to
# quit, then, if it is still there, terminates the sclang process that launched
# it. It never touches a SuperCollider IDE or its default server.
set -euo pipefail

HERE="${0:A:h}"
LEGACY="${HERE:h}"
FW="${LEGACY:h}"
PORT="${MD_PORT:-57130}"
PIDFILE="${TMPDIR:-/tmp}/md_stress_${PORT}.pid"
SCSYNTH="/Applications/SuperCollider.app/Contents/Resources/scsynth"

quit_server() {
    [[ -x "${SCSYNTH}" ]] || return 0
    # The demo server listens on loopback only and can be asked to quit; use a
    # tiny OSC UDP packet from Python, which is present on macOS.
    /usr/bin/python3 - "${PORT}" <<'PY'
import socket, struct, sys
port = int(sys.argv[1])
def s(x):
    b = x.encode() + b'\0'
    return b + b'\0' * (-len(b) % 4)
msg = s('/quit') + s(',')
socket.socket(socket.AF_INET, socket.SOCK_DGRAM).sendto(msg, ('127.0.0.1', port))
PY
}

if [[ -f "${PIDFILE}" ]]; then
    PID="$(<"${PIDFILE}")"
    if kill -0 "${PID}" 2>/dev/null; then
        quit_server || true
        sleep 1
        kill -0 "${PID}" 2>/dev/null && kill -TERM "${PID}" 2>/dev/null || true
        echo "md_stress: stopped (sclang pid ${PID})"
    else
        echo "md_stress: no running sclang for pid ${PID}"
    fi
    rm -f "${PIDFILE}"
else
    # No pidfile: still ask the demo port's server to quit, so a Ctrl-C'd launch
    # does not leave scsynth running.
    quit_server || true
    echo "md_stress: no pidfile for port ${PORT}; asked that port's server to quit"
fi
