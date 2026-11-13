"""Desktop durable storage adapter. Restore-point policy stays in the C++ core."""
import fcntl
import hashlib
import json
import os
import pathlib
import tempfile

MAX_BYTES = 256 * 1024

class PatternFiles:
    """Two committed generations per object; incomplete writes never replace either.

    Each envelope is checksummed. Recovery validates both the envelope and native
    pattern schema, and chooses the newest valid generation. A failed commit leaves
    at least the previous valid slot intact. Callers serialize access.
    """
    def __init__(self, directory):
        self.directory = pathlib.Path(directory)
        self.directory.mkdir(parents=True, exist_ok=True)
        self.lock_file=(self.directory/'.lock').open('a+b')
        try:
            fcntl.flock(self.lock_file.fileno(),fcntl.LOCK_EX|fcntl.LOCK_NB)
        except OSError:
            self.lock_file.close()
            raise ValueError('Storage directory is already in use')

    def close(self):
        self.lock_file.close()

    def _read(self, kind, validate):
        valid = []
        exists = False
        for slot in (0, 1):
            path = self.directory / f'{kind}.{slot}.json'
            if not path.exists():
                continue
            exists = True
            try:
                if path.stat().st_size > MAX_BYTES:
                    continue
                envelope = json.loads(path.read_bytes())
                payload = envelope['pattern'].encode('utf-8')
                generation = envelope['generation']
                if type(generation) is not int or not 0 <= generation < 2**63:
                    continue
                # Authenticate generation as well as payload so corruption cannot
                # promote an older pattern by modifying only its sequence number.
                digest = hashlib.sha256(str(generation).encode()+b'\n'+payload).hexdigest()
                if envelope['sha256'] == digest and validate(payload):
                    valid.append((generation, slot, payload))
            except (OSError, ValueError, KeyError, TypeError, AttributeError, RecursionError):
                continue
        return sorted(valid), exists

    def load(self, kind, validate):
        valid, exists = self._read(kind, validate)
        if valid:
            return valid[-1][2]
        if exists:
            raise ValueError(f'No valid {kind} pattern remains')
        return None

    def save(self, kind, payload, validate):
        if not validate(payload):
            raise ValueError('Invalid pattern')
        valid, exists = self._read(kind, validate)
        if exists and not valid:
            raise ValueError(f'Refusing to overwrite corrupt {kind} storage')
        generation = valid[-1][0]+1 if valid else 0
        if generation>=2**63:
            raise ValueError("Storage generation exhausted")
        slot = 1-valid[-1][1] if valid else 0
        digest = hashlib.sha256(str(generation).encode()+b'\n'+payload).hexdigest()
        data = json.dumps(dict(generation=generation,sha256=digest,pattern=payload.decode('utf-8')),separators=(',',':')).encode()
        if len(data) > MAX_BYTES:
            raise ValueError('Pattern file too large')
        target = self.directory / f'{kind}.{slot}.json'
        fd, name = tempfile.mkstemp(prefix=f'.{kind}-',dir=self.directory)
        try:
            with os.fdopen(fd, 'wb') as stream:
                stream.write(data)
                stream.flush()
                os.fsync(stream.fileno())
            os.replace(name, target)
            directory_fd = os.open(self.directory, os.O_RDONLY)
            try:
                os.fsync(directory_fd)
            finally:
                os.close(directory_fd)
        finally:
            if os.path.exists(name):
                os.unlink(name)
