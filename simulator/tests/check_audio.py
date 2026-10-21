"""Check the S2 browser lifecycle recording; deliberately no latency claim."""
import array
import json
import math
import sys
import wave

path = sys.argv[1] if len(sys.argv) > 1 else '/tmp/md-panel-s2-probe/audio.wav'
with wave.open(path) as wav:
    rate, channels = wav.getframerate(), wav.getnchannels()
    assert channels == 2 and rate == 44100 and wav.getsampwidth() == 2
    data = array.array('h', wav.readframes(wav.getnframes()))
samples = [max(abs(data[i]), abs(data[i+1])) / 32768 for i in range(0, len(data), 2)]
window = rate // 2
rms = [math.sqrt(sum(v*v for v in samples[i:i+window]) / window)
       for i in range(0, len(samples)-window+1, window)]
assert len(samples)/rate > 6
assert all(value > .0001 for value in rms)
print(json.dumps({'seconds': len(samples)/rate, 'halfSecondRMS': rms}))
print('PASS: non-silent audio in every complete 500 ms window across browser freeze/closure.')
