"""Remote Play with a test picture: who may watch, slow lines, controllers, the bridge and the window. Skips what this computer lacks."""
import contextlib
import glob
import json
import os
from pathlib import Path
import runpy
import select
import signal
import socket
import subprocess
import sys
import time

api = runpy.run_path('remote.py')
lacks = api['check']()
if any(m in lacks['missing'] for m in ('gstreamer', 'encoder', 'h264parse', 'videoconvertscale')):
    print('PASS remote skipped, missing', lacks['missing'])
    sys.exit()
PACKET, HELLO = api['PACKET'], api['HELLO']
SOURCE = 'videotestsrc is-live=true pattern=ball ! video/x-raw,format=NV12,width=640,height=360,framerate=60/1'


def free():
    with socket.socket() as s:
        s.bind(('127.0.0.1', 0))
        return s.getsockname()[1]


@contextlib.contextmanager
def host(**extra):
    port = free()
    spec = dict(width=640, height=360, bitrate=4000, port=port, sound=False, source=SOURCE) | extra
    p = subprocess.Popen([sys.executable, '-IB', 'remote.py', 'host', json.dumps(spec), '--', 'sleep', '60'], stdout=subprocess.PIPE, text=True)
    try:
        assert p.stdout.readline() == 'Remote Play: ready\n'
        yield port, p
    finally:
        if p.poll() is None:
            p.send_signal(signal.SIGTERM)
        assert p.wait(8) is not None


class Client:
    def __init__(self, port, hello=HELLO):
        self.s = socket.create_connection(('127.0.0.1', port), 5)
        self.s.settimeout(5)
        self.s.sendall(hello)

    def read(self, size):
        data = b''
        while len(data) < size and (part := self.s.recv(size-len(data))):
            data += part
        return data

    def get(self):
        head = self.read(5)
        return (head[:1], self.read(int.from_bytes(head[1:], 'big'))) if len(head) == 5 else None

    def send(self, kind, slot=0, values=(0,)*7, when=0):
        self.s.sendall(PACKET.pack(kind, slot, *values, when))

    def watch(self, seconds, answer=True):
        got, end = [], time.monotonic()+seconds
        while time.monotonic() < end:
            if not select.select([self.s], [], [], .05)[0]:
                continue
            kind, data = self.get()
            if kind == b'V':
                got.append(data)
                if answer:
                    self.send(b'T', when=int.from_bytes(data[:8], 'big'))
        return got

    def close(self):
        self.s.close()


def full(picture):
    """A picture that needs no earlier one carries its settings (SPS)."""
    return any(picture[i+4] & 31 == 7 for i in range(8, 200) if picture[i:i+4] == b'\0\0\0\1' or picture[i:i+4] == b'\0\0\1'+picture[i+3:i+4])


def pads():
    found = []
    for path in glob.glob('/sys/class/input/event*/device/name'):
        with contextlib.suppress(OSError):
            found.append(Path(path).read_text().strip())
    return sorted(n for n in found if n.startswith('Mirrors Remote Play'))


def until(test, what, seconds=6):
    end = time.monotonic()+seconds
    while not test():
        assert time.monotonic() < end, what
        time.sleep(.03)


with host() as (port, p):
    for bad in (b'GET / HTTP/1.1\r\n\r\n', b'MirrorsPlay9\n'):
        c = Client(port, bad)
        assert c.get() is None, 'accepted a stranger'
        c.close()
    crowd = [Client(port) for _ in range(3)]
    for c in crowd:
        kind, data = c.get()
        assert kind == b'I' and json.loads(data) == dict(width=640, height=360)
        assert full(c.watch(1)[0]), 'no complete picture first'
    extra = Client(port)
    assert extra.get() is None, 'a fourth viewer'
    pictures = crowd[0].watch(1)
    assert len(pictures) > 45, len(pictures)
    print('PASS remote viewers, wrong greetings, three at most and', len(pictures), 'pictures in a second')
    for c in crowd[1:]:
        c.close()
    # Someone who stops answering gets no more pictures, then a complete one as soon as the line is back.
    c = crowd[0]
    quiet = c.watch(1.6, answer=False)
    assert 10 < len(quiet) < 40, len(quiet)
    c.send(b'T', when=int.from_bytes(quiet[-1][:8], 'big'))
    assert full(c.watch(.6)[0]), 'went on without a complete picture'
    print('PASS remote slow line skips old pictures')
    if lacks['pads']:
        before = pads()
        c.send(b'G', 7, (0, 0, 0, 0, 0, 9000, 0))
        c.send(b'G', 0, (0, 0, 0, 0, 0, 9000, 0))
        c.send(b'G', 1, (0, 0, 0, 0, 0, 9000, 0))
        until(lambda: len(pads()) == len(before)+2, 'controllers')
        c.send(b'R', 0)
        until(lambda: len(pads()) == len(before)+1, 'one controller less')
        c.close()
        until(lambda: pads() == before, 'controllers stayed')
        print('PASS remote controllers appear, end with their owner, two each')
    c.close()

if 'decoder' not in lacks['missing'] and 'opusdec' not in lacks['missing']:
    friend = runpy.run_path('friend.py')
    with host() as (port, p):
        def bridge(**config):
            child = subprocess.Popen([sys.executable, '-IB', 'friend.py'], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, bufsize=1)
            child.stdin.write(json.dumps(config)+'\n')
            child.stdin.flush()
            return child, json.loads(child.stdout.readline())
        owner, told = bridge(role='host', port=port, play=True, local=True, name='H')
        code = told['invite']
        assert code.startswith('mirrorsplay3.') and friend['decode'](code)[0] == port and len(friend['decode'](code)) == 4
        guest, told = bridge(role='guest', code=code, id='a', name='G')
        window = f'''
import os, runpy
os.environ.update(SDL_VIDEODRIVER='offscreen', SDL_RENDER_DRIVER='software', SDL_JOYSTICK_DISABLE_UDEV='1')
print(*runpy.run_path('remote.py')['view']({told['connect'].rsplit(':', 1)[1]}, 4))'''
        shown = subprocess.run([sys.executable, '-B', '-c', window], capture_output=True, text=True, timeout=25)
        assert not shown.returncode, shown.stderr
        pictures, ping = shown.stdout.split()[-2:]
        assert int(pictures) > 120 and 0 < float(ping) < 100, shown.stdout
        for child in (guest, owner):
            child.terminate()
            assert child.wait(8) == 0
        print('PASS remote window through the bridge,', pictures, 'pictures in 4 seconds,', round(float(ping), 1), 'ms')
