#!/usr/bin/env python3
"""Local HTTP -> OSC physical-input adapter. Application snapshots are never cached."""
import argparse
import json
import pathlib
import socket
import struct
import threading
import time
import uuid
from http.server import ThreadingHTTPServer, SimpleHTTPRequestHandler

ROOT = pathlib.Path(__file__).resolve().parent.parent

def osc_string(value):
    b = value.encode() + b'\0'
    return b + b'\0' * (-len(b) % 4)

def packet(args):
    return osc_string('/panel/request') + osc_string(',' + ''.join('i' if isinstance(a, int) else 's' for a in args)) + b''.join(struct.pack('>i', a) if isinstance(a, int) else osc_string(a) for a in args)

def reply(data):
    def string(offset):
        end = data.index(0, offset)
        return data[offset:end].decode(), (end + 4) // 4 * 4
    address, offset = string(0)
    tags, offset = string(offset)
    if address != '/panel/reply' or tags != ',is':
        raise ValueError('unexpected OSC reply')
    request = struct.unpack_from('>i', data, offset)[0]
    body, _ = string(offset + 4)
    return request, json.loads(body)

class Application:
    def __init__(self, port):
        self.address = ('127.0.0.1', port)
        self.lock = threading.Lock()
        self.serial = 0
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.bind(('127.0.0.1', 0))
        self.sock.settimeout(3)

    def call(self, sid, op='snapshot', event=None):
        event = event or {}
        with self.lock:
            self.serial += 1
            n = self.serial
            self.sock.sendto(packet([n, sid, op, event.get('seq', 0), event.get('type', ''), event.get('id', ''), int(event.get('down', event.get('delta', 0)))]), self.address)
            until = time.monotonic() + 3
            while time.monotonic() < until:
                data, address = self.sock.recvfrom(65535)
                if address != self.address:
                    continue
                request, body = reply(data)
                if request == n:
                    if 'error' in body:
                        raise ValueError(body['error'])
                    return body
            raise TimeoutError('application unavailable')

class Handler(SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=str(ROOT), **kwargs)

    def end_headers(self):
        # Development assets and their WASM ABI must reload as one current set.
        if self.command in ('GET', 'HEAD'):
            self.send_header('Cache-Control', 'no-store')
        super().end_headers()

    def log_message(self, fmt, *args):
        if not args or '200' not in args:
            super().log_message(fmt, *args)

    def send_json(self, code, body):
        data = json.dumps(body).encode()
        self.send_response(code)
        self.send_header('Content-Type', 'application/json')
        self.send_header('Cache-Control', 'no-store')
        self.send_header('Content-Length', str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_POST(self):
        # Reject cross-origin commands and non-JSON requests. No arbitrary SC eval.
        if self.headers.get('Host') not in (f'127.0.0.1:{self.server.server_port}', f'localhost:{self.server.server_port}'):
            return self.send_json(403, {'error': 'localhost host required'})
        if self.headers.get('Origin') not in (None, f'http://{self.headers.get("Host")}') or self.headers.get('Content-Type') != 'application/json':
            return self.send_json(403, {'error': 'same-origin JSON required'})
        try:
            length = int(self.headers.get('Content-Length', '0'))
            if not 0 < length <= 2048:
                raise ValueError('invalid body size')
            body = json.loads(self.rfile.read(length))
            sid = body.get('session', '')
            uuid.UUID(sid)
            op = self.path.removeprefix('/api/')
            if op not in ('snapshot', 'input', 'release', 'test_states', 'test_save', 'test_load'):
                return self.send_json(404, {'error': 'unknown operation'})
            event = body.get('event', {})
            if op in ('test_save','test_load') and (type(event.get('slot')) is not int or not 0 <= event['slot'] < 8):
                raise ValueError('Invalid test slot')
            if op == 'input':
                if event.get('v') != 1 or type(event.get('seq')) is not int or not 0 < event['seq'] < 2**31:
                    raise ValueError('invalid event ordering')
                if event.get('type') not in ('button', 'encoder') or event.get('id') not in self.server.input_ids:
                    raise ValueError('unsupported physical input')
                if event['type'] == 'encoder' and event.get('delta') not in (-1, 1):
                    raise ValueError('invalid detent')
                if event['type'] == 'button' and type(event.get('down')) is not bool:
                    raise ValueError('invalid button state')
            return self.send_json(200, self.server.application.call(sid, op, event))
        except (ValueError, KeyError, TypeError) as exc:
            return self.send_json(400, {'error': str(exc)})
        except (OSError, TimeoutError):
            return self.send_json(503, {'error': 'application disconnected; no edit replayed'})

    def do_GET(self):
        # Serve only the panel and its original artwork, never repository secrets.
        if self.path.split('?')[0] == '/':
            self.send_response(302); self.send_header('Location', '/simulator/'); self.end_headers(); return
        path = self.path.split('?')[0]
        allowed = {'/simulator/', '/simulator/index.html', '/simulator/app.js', '/simulator/connection.js', '/simulator/manifest.js', '/simulator/style.css', '/reference/md-controller-0.39.svg', '/reference/md-controller-0.40.svg'}
        allowed.update({'/simulator/display/browser.js', '/simulator/display/seqmodel.js', '/simulator/display/source.wasm', '/simulator/display/review.html', '/simulator/display/review.js', '/simulator/display/fixtures.json', '/reference/md-display-01.svg', '/reference/md-display-01.png'})
        if path not in allowed:
            self.send_error(404); return
        # Ignore old validators: a rebuild may change related files independently.
        for header in ('If-Modified-Since', 'If-None-Match'):
            if header in self.headers: del self.headers[header]
        super().do_GET()

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--port', type=int, default=8766)
    parser.add_argument('--osc-port', type=int, default=57141)
    args = parser.parse_args()
    server = ThreadingHTTPServer(('127.0.0.1', args.port), Handler)
    server.application = Application(args.osc_port)
    buttons = ['play', 'stop', 'track', 'mode', 'perform', 'source', 'shift', 'record', 'yes', 'no', 'up', 'left', 'down', 'right', 'pattern', 'swing', 'trigger', 'filter', 'fx', 'mod', 'fill', 'setting']
    server.input_ids = set(buttons + [f'step-{i}' for i in range(1, 17)] + [f'encoder-{c}{suffix}' for c in 'abcdefgh' for suffix in ('', '-push')] + ['encoder-level', 'encoder-level-push'])
    print(f'Panel: http://127.0.0.1:{args.port}/simulator/', flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()

if __name__ == '__main__':
    main()
