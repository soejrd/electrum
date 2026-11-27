#!/bin/zsh
# SPDX-License-Identifier: MIT
# Stop the two-track sequencer started by md_sequence.sh.
#
#   firmware/legacy-sc/scripts/md_sequence_stop.sh
#
# Asks the demo's private scsynth on MD_PORT (default 57131) to quit, then, if it
# is still there, terminates the sclang process that launched it. It never
# touches a SuperCollider IDE or its default server.
set -euo pipefail

HERE="${0:A:h}"
PORT="${MD_PORT:-57131}"
PIDFILE="${TMPDIR:-/tmp}/md_sequence_${PORT}.pid"
SCSYNTH="${SC_APP:-/Applications/SuperCollider.app}/Contents/Resources/scsynth"

quit_server() {
    [[ -x "${SCSYNTH}" ]] || return 0
    /usr/bin/python3 - "${PORT}" <<'PY'
import socket, sys
port = int(sys.argv[1])
def s(x):
    b = x.encode() + b'\0'
    return b + b'\0' * (-len(b) % 4)
socket.socket(socket.AF_INET, socket.SOCK_DGRAM).sendto(
    s('/quit') + s(','), ('127.0.0.1', port))
PY
}

if [[ -f "${PIDFILE}" ]]; then
    PID="$(<"${PIDFILE}")"
    if kill -0 "${PID}" 2>/dev/null; then
        quit_server || true
        sleep 1
        kill -0 "${PID}" 2>/dev/null && kill -TERM "${PID}" 2>/dev/null || true
        echo "md_sequence: stopped (sclang pid ${PID})"
    else
        echo "md_sequence: no running sclang for pid ${PID}"
    fi
    rm -f "${PIDFILE}"
else
    quit_server || true
    echo "md_sequence: no pidfile for port ${PORT}; asked that port's server to quit"
fi
