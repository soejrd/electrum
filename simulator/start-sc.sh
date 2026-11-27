#!/bin/zsh
# Own a private application/server; leave any sequencer demo or SC IDE alone.
set -euo pipefail
HERE="${0:A:h}"
SC_APP="${SC_APP:-/Applications/SuperCollider.app}"
export MD_PANEL_AUDIO="${MD_PANEL_AUDIO:-57140}" MD_PANEL_OSC="${MD_PANEL_OSC:-57141}"
HTTP_PORT="${MD_PANEL_HTTP:-8766}"
SCLANG="${SC_APP}/Contents/MacOS/sclang"
[[ -x "$SCLANG" ]] || { echo "SuperCollider.app required" >&2; exit 1; }
[[ -f "$HERE/../firmware/build/libMDVoices.scx" || "${MD_PANEL_SILENT:-0}" == 1 ]] || { echo "Build firmware plugin first; see firmware/README.md" >&2; exit 1; }
# Refuse occupied private ports, rather than taking over another process.
python3 - "$HTTP_PORT" "$MD_PANEL_AUDIO" "$MD_PANEL_OSC" <<'PY'
import socket, sys
sockets=[]
for port, kind in zip(sys.argv[1:], [socket.SOCK_STREAM, socket.SOCK_DGRAM, socket.SOCK_DGRAM]):
    s=socket.socket(socket.AF_INET,kind)
    if kind == socket.SOCK_STREAM: s.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)
    s.bind(('127.0.0.1',int(port))); sockets.append(s)
PY
[[ -f "$HERE/display/source.wasm" ]] || { echo "Missing shared renderer; run simulator/display/build.sh" >&2; exit 1; }
LANG_PID=""; HTTP_PID=""
cleanup() {
    trap - EXIT INT TERM HUP
    [[ -z "$HTTP_PID" ]] || kill "$HTTP_PID" 2>/dev/null || true
    # Only our dedicated scsynth port; graceful quit precedes sclang termination.
    python3 - "$MD_PANEL_AUDIO" <<'PY'
import socket,sys
def s(v):
    b=v.encode()+b'\0'; return b+b'\0'*(-len(b)%4)
socket.socket(socket.AF_INET,socket.SOCK_DGRAM).sendto(s('/quit')+s(','),('127.0.0.1',int(sys.argv[1])))
PY
    [[ -z "$LANG_PID" ]] || kill "$LANG_PID" 2>/dev/null || true
}
trap cleanup EXIT
trap 'exit 0' INT TERM HUP
"$SCLANG" --include-path "$HERE" -D -u "$MD_PANEL_OSC" --include-path "$HERE/../firmware/legacy-sc/sc" --include-path "$HERE/../firmware/legacy-sc/sc/generated" "$HERE/panel.scd" &
LANG_PID=$!
python3 "$HERE/bridge.py" --port "$HTTP_PORT" --osc-port "$MD_PANEL_OSC" &
HTTP_PID=$!
echo "Stop this simulator session with Ctrl-C. Browser closure leaves audio running."
while kill -0 "$LANG_PID" 2>/dev/null && kill -0 "$HTTP_PID" 2>/dev/null; do sleep 1; done
