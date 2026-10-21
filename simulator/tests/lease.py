"""Verify holds expire in the application when a client disappears."""
import json
import time
import urllib.request
import uuid

session = str(uuid.uuid4())
def call(op, event=None):
    request = urllib.request.Request('http://127.0.0.1:8766/api/'+op,
        json.dumps({'session': session, 'event': event}).encode(),
        {'Content-Type': 'application/json'})
    with urllib.request.urlopen(request) as response:
        return json.load(response)

before = call('snapshot')['snapshot']
track = before['selectedTrack']
trig = before['tracks'][track]['steps'][15]['trig']
event = {'v': 1, 'seq': 1, 'type': 'button', 'id': 'step-16', 'down': True}
assert 'step-16' in call('input', event)['snapshot']['held']
assert call('input', event)['ack'] == 1
time.sleep(2.3)
after = call('snapshot')['snapshot']
assert after['held'] == []
assert after['tracks'][track]['steps'][15]['trig'] == trig
print('PASS: application expires disconnected holds without toggling a trig.')
