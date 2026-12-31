#!/usr/bin/env python3
"""Remote Play: shows one game to friends and takes their game controllers. Nothing else of this computer is sent or controlled.

Usage: remote.py host JSON -- COMMAND...   run COMMAND in gamescope and offer it on a local port
       remote.py view PORT                 watch and play a game offered on a local port
       remote.py check                     what is missing on this computer, as JSON

The Mirrors bridge (friend.py) carries the local port to friends, encrypted, and decides who may use it.

Stream to the viewer:   kind (1 byte), length (4 bytes), data.  I: size as JSON  V: time, H.264 picture  A: Opus sound  P: ping back
Stream from the viewer: hello, then packets of a fixed size.    G: a controller's state  R: controller gone  T: picture shown  P: ping
"""
import asyncio
import collections
import contextlib
import ctypes
import fcntl
import glob
import json
import os
import re
import signal
import socket
import struct
import subprocess
import sys
import threading
import time

HELLO = b'MirrorsPlay1\n'
PACKET = struct.Struct('<cBHBBhhhhQ')  # kind, controller, buttons, triggers, sticks, time
VIEWERS = 3
PADS = 4
PAD_NAME = 'Mirrors Remote Play'
LARGEST = 8*1024*1024
SLOWEST = 1500  # kbit/s
KEYS = (0x130, 0x131, 0x133, 0x134, 0x13a, 0x13b, 0x13d, 0x13e, 0x136, 0x137)  # A B X Y Back Start, sticks, shoulders
ENCODERS = (  # the first that works here is used
    ('nvh264enc', 'preset=p3 tune=ultra-low-latency rc-mode=cbr zerolatency=true gop-size=-1 bitrate={}'),
    ('vah264enc', 'rate-control=cbr target-usage=6 b-frames=0 ref-frames=1 key-int-max=1024 bitrate={}'),
    ('vah264lpenc', 'rate-control=cbr target-usage=6 b-frames=0 ref-frames=1 key-int-max=1024 bitrate={}'),
    ('x264enc', 'tune=zerolatency speed-preset=veryfast sliced-threads=true key-int-max=1024 bitrate={}'),
)
DECODERS = ('nvh264dec', 'vah264dec', 'avdec_h264 thread-type=slice')


def gst():
    import gi
    for name in ('Gst', 'GstApp', 'GstVideo'):
        gi.require_version(name, '1.0')
    from gi.repository import Gst, GstApp, GstVideo  # noqa: F401
    Gst.init(None)
    return Gst, GstVideo


def works(Gst, line):
    """Whether a short pipeline really runs. A driver can be listed and still refuse."""
    try:
        pipe = Gst.parse_launch(line)
    except Exception:
        return False
    pipe.set_state(Gst.State.PLAYING)
    message = pipe.get_bus().timed_pop_filtered(5*Gst.SECOND, Gst.MessageType.EOS | Gst.MessageType.ERROR)
    pipe.set_state(Gst.State.NULL)
    return bool(message) and message.type == Gst.MessageType.EOS


def encoder(Gst, bitrate):
    for name, options in ENCODERS:
        line = f'{name} name=encoder {options.format(bitrate)}'
        if Gst.ElementFactory.find(name) and works(Gst, f'videotestsrc num-buffers=3 ! video/x-raw,format=NV12,width=640,height=360 ! {line} ! fakesink'):
            return line
    return None


def decoder(Gst):
    test = 'videotestsrc num-buffers=3 ! video/x-raw,format=I420,width=640,height=360 ! {} ! h264parse ! {} ! videoconvert ! video/x-raw,format=I420 ! fakesink'
    made = next((e for e in ('x264enc tune=zerolatency', 'openh264enc', 'nvh264enc', 'vah264enc') if Gst.ElementFactory.find(e.split()[0])), None)
    for line in DECODERS:
        if Gst.ElementFactory.find(line.split()[0]) and (not made or works(Gst, test.format(made, line))):
            return line
    return None


class Pad:
    """A virtual Xbox controller. The guide button is left out: it would open Steam on this computer."""

    def __init__(self, number):
        self.fd = os.open('/dev/uinput', os.O_WRONLY | os.O_NONBLOCK | os.O_CLOEXEC)
        try:
            for kind in (1, 3):
                fcntl.ioctl(self.fd, 0x40045564, kind)
            for key in (*KEYS, 0x13c):
                fcntl.ioctl(self.fd, 0x40045565, key)
            for axis, low, high, fuzz, flat in [(a, -32768, 32767, 16, 128) for a in (0, 1, 3, 4)]+[(2, 0, 255, 0, 0), (5, 0, 255, 0, 0),
                                                                                              (16, -1, 1, 0, 0), (17, -1, 1, 0, 0)]:
                fcntl.ioctl(self.fd, 0x40045567, axis)
                fcntl.ioctl(self.fd, 0x401c5504, struct.pack('<HHiiiiii', axis, 0, 0, low, high, fuzz, flat, 0))
            fcntl.ioctl(self.fd, 0x405c5503, struct.pack('<HHHH80sI', 3, 0x45e, 0x28e, 0x110, f'{PAD_NAME} {number}'.encode(), 0))
            fcntl.ioctl(self.fd, 0x5501)
        except OSError:
            os.close(self.fd)
            raise
        self.last = {}

    def show(self, buttons, left, right, lx, ly, rx, ry):
        state = {(1, key): buttons >> n & 1 for n, key in enumerate(KEYS)}
        state |= {(3, 0): lx, (3, 1): ly, (3, 3): rx, (3, 4): ry, (3, 2): left, (3, 5): right,
                  (3, 16): (buttons >> 13 & 1)-(buttons >> 12 & 1), (3, 17): (buttons >> 11 & 1)-(buttons >> 10 & 1)}
        out = b''.join(struct.pack('<qqHHi', 0, 0, *what, value) for what, value in state.items() if self.last.get(what, 0) != value)
        if out:
            with contextlib.suppress(BlockingIOError):
                os.write(self.fd, out+struct.pack('<qqHHi', 0, 0, 0, 0, 0))
                self.last = state

    def close(self):
        with contextlib.suppress(OSError):
            fcntl.ioctl(self.fd, 0x5502)
        os.close(self.fd)


def stamp():
    return time.monotonic_ns()//1000


class Viewer:
    def __init__(self, writer):
        self.writer = writer
        self.fresh = False   # has had a full picture and may take the changes that follow
        self.shown = 0       # time of the last picture it showed
        self.sent = collections.deque()
        self.pads = {}

    def late(self):
        return stamp()-self.sent[0] if self.sent else 0


class Stream:
    def __init__(self, spec):
        self.width, self.height, self.top = spec['width'], spec['height'], spec['bitrate']
        self.rate = self.top
        self.viewers = set()
        self.loop = asyncio.get_running_loop()
        self.pipes = []
        self.encoder = None
        self.changed = time.monotonic()
        self.numbers = set()
        self.refused = False

    def begin(self, source, sound):
        self.Gst, self.GstVideo = Gst, _ = gst()
        line = encoder(Gst, self.top)
        if not line:
            raise RuntimeError('encoder')
        # A still picture is repeated, so that someone who joins during a pause sees it.
        source = source if '!' in source else f'pipewiresrc target-object={source} do-timestamp=true keepalive-time=100 ! video/x-raw,format=NV12'
        self.open(f'{source} ! queue leaky=downstream max-size-buffers=1 max-size-bytes=0 max-size-time=0 ! videoconvertscale n-threads=4 '
                  f'! video/x-raw,format=NV12,width={self.width},height={self.height},pixel-aspect-ratio=1/1 ! capssetter caps=video/x-raw,framerate=60/1 '
                  f'! {line} ! h264parse config-interval=-1 ! video/x-h264,stream-format=byte-stream,alignment=au '
                  '! appsink name=out emit-signals=true sync=false max-buffers=4 drop=false', self.picture)
        self.encoder = self.pipes[0].get_by_name('encoder')
        if sound:
            self.open(f'{sound} ! audio/x-raw,rate=48000,channels=2 ! queue leaky=downstream max-size-time=60000000 ! audioconvert '
                      '! opusenc audio-type=restricted-lowdelay frame-size=10 bitrate=128000 ! appsink name=out emit-signals=true sync=false', self.sound)

    def open(self, line, ready):
        pipe = self.Gst.parse_launch(line)

        def sample(sink):
            buffer = sink.emit('pull-sample').get_buffer()
            data = buffer.extract_dup(0, buffer.get_size())
            full = not buffer.has_flags(self.Gst.BufferFlags.DELTA_UNIT)
            with contextlib.suppress(RuntimeError):
                self.loop.call_soon_threadsafe(ready, data, full)
            return self.Gst.FlowReturn.OK
        pipe.get_by_name('out').connect('new-sample', sample)
        pipe.set_state(self.Gst.State.PLAYING)
        self.pipes.append(pipe)

    def problem(self):
        for pipe in self.pipes:
            if message := pipe.get_bus().pop_filtered(self.Gst.MessageType.ERROR | self.Gst.MessageType.EOS):
                return str(message.parse_error()) if message.type == self.Gst.MessageType.ERROR else 'end'
        return None

    def full(self):
        self.encoder.send_event(self.GstVideo.video_event_new_upstream_force_key_unit(self.Gst.CLOCK_TIME_NONE, True, 0))

    def pace(self, rate):
        rate = max(SLOWEST, min(self.top, int(rate)))
        self.changed = time.monotonic()
        if rate != self.rate:
            self.rate = rate
            self.encoder.set_property('bitrate', rate)

    @staticmethod
    def put(viewer, kind, data):
        viewer.writer.write(kind+len(data).to_bytes(4, 'big')+data)

    def picture(self, data, full):
        now, wanted = stamp(), False
        for v in self.viewers:
            # Old pictures are worthless. When the line cannot keep up, skip ahead with a new full picture and send less.
            if v.fresh and v.late() > 300_000:
                v.fresh = False
                self.pace(self.rate*.7)
            if not v.fresh:
                if v.late() > 100_000 and v.late() < 4_000_000:
                    continue
                if not full:
                    wanted = True
                    continue
                v.fresh = True
                v.sent.clear()
            self.put(v, b'V', now.to_bytes(8, 'big')+data)
            v.sent.append(now)
        if wanted:
            self.full()
        if self.rate < self.top and time.monotonic()-self.changed > 5:
            self.pace(self.rate*1.15)

    def sound(self, data, full):
        for v in self.viewers:
            if v.late() < 300_000:
                self.put(v, b'A', data)

    async def serve(self, reader, writer):
        viewer = Viewer(writer)
        try:
            async with asyncio.timeout(8):
                if await reader.readexactly(len(HELLO)) != HELLO or len(self.viewers) >= VIEWERS:
                    return
            self.put(viewer, b'I', json.dumps(dict(width=self.width, height=self.height)).encode())
            self.viewers.add(viewer)
            print('Remote Play: viewer joined', flush=True)
            while True:
                async with asyncio.timeout(20):
                    kind, slot, buttons, left, right, lx, ly, rx, ry, when = PACKET.unpack(await reader.readexactly(PACKET.size))
                if kind == b'P':
                    self.put(viewer, b'P', when.to_bytes(8, 'big'))
                elif kind == b'T':
                    while viewer.sent and viewer.sent[0] <= when:
                        viewer.sent.popleft()
                    viewer.shown = when
                elif kind == b'G' and slot < 2:
                    if slot not in viewer.pads:
                        free = next((n for n in range(1, PADS+1) if n not in self.numbers), None)
                        if not free:
                            continue
                        try:
                            viewer.pads[slot] = free, Pad(free)
                        except OSError:
                            # Watching still works. Tell it once.
                            if not self.refused:
                                self.refused = True
                                print('Mirrors: remote pads', file=sys.stderr, flush=True)
                            continue
                        self.numbers.add(free)
                    viewer.pads[slot][1].show(buttons, left, right, lx, ly, rx, ry)
                elif kind == b'R':
                    self.leave(viewer, slot)
        except (OSError, TimeoutError, asyncio.IncompleteReadError):
            pass
        finally:
            self.viewers.discard(viewer)
            for slot in list(viewer.pads):
                self.leave(viewer, slot)
            writer.close()

    def leave(self, viewer, slot):
        if pad := viewer.pads.pop(slot, None):
            pad[1].close()
            self.numbers.discard(pad[0])

    def end(self):
        for pipe in self.pipes:
            pipe.set_state(self.Gst.State.NULL)
        for viewer in list(self.viewers):
            for slot in list(viewer.pads):
                self.leave(viewer, slot)
            viewer.writer.close()


def serial(node):
    """gamescope tells its node ID. PipeWire connects by serial number."""
    out = subprocess.run(['pw-dump', str(node)], capture_output=True, timeout=5).stdout
    return next(o['info']['props']['object.serial'] for o in json.loads(out) if o['id'] == node)


async def host(spec, command):
    """Runs the game and streams its gamescope window and its sound, not the desktop."""
    stream = Stream(spec)
    stop = asyncio.Event()
    for sign in (signal.SIGTERM, signal.SIGINT):
        stream.loop.add_signal_handler(sign, stop.set)
    env, speaker, sound = dict(os.environ), None, None
    if spec.get('sound', True):
        # An output of its own for the game. You still hear it, and other programs are not sent.
        name = f'mirrors-remote-{os.getpid()}'
        with contextlib.suppress(OSError):
            speaker = subprocess.Popen(['pw-loopback', '-n', name, '--capture-props', f'media.class=Audio/Sink node.name={name} node.description="Remote Play" '
                                        'priority.session=1 priority.driver=1 audio.position=[FL FR]', '--playback-props',
                                        f'node.name={name}-out audio.position=[FL FR]'], stdin=subprocess.DEVNULL)
            env['PULSE_SINK'] = name
            sound = f'pulsesrc device={name}.monitor buffer-time=40000 latency-time=10000 do-timestamp=true'
            await asyncio.sleep(.3)
    game = await asyncio.create_subprocess_exec(*command, stdin=subprocess.DEVNULL, stderr=subprocess.PIPE, env=env, limit=1 << 20)
    server = None
    node = stream.loop.create_future()

    async def words():
        while True:
            try:
                line = await game.stderr.readline()
            except ValueError:
                continue
            if not line:
                return
            sys.stderr.buffer.write(line)
            sys.stderr.flush()
            if (match := re.search(rb'stream available on node ID: (\d+)', line)) and not node.done():
                node.set_result(int(match[1]))
    listen = asyncio.create_task(words())
    ended = asyncio.create_task(game.wait())
    stopped = asyncio.create_task(stop.wait())
    try:
        source = spec.get('source')
        if not source:
            await asyncio.wait({node, ended, stopped}, timeout=30, return_when=asyncio.FIRST_COMPLETED)
            if not node.done():
                raise RuntimeError('screen')
            source = str(await asyncio.to_thread(serial, node.result()))
        await asyncio.to_thread(stream.begin, source, sound)
        server = await asyncio.start_server(stream.serve, '127.0.0.1', spec['port'])
        print('Remote Play: ready', flush=True)
        while not ended.done() and not stopped.done():
            await asyncio.wait({ended, stopped}, timeout=1, return_when=asyncio.FIRST_COMPLETED)
            if trouble := stream.problem():
                if not ended.done():
                    raise RuntimeError('stream '+trouble)
    except (RuntimeError, OSError, StopIteration) as e:
        # The game goes on for the one who started it.
        print('Mirrors: remote', e, file=sys.stderr, flush=True)
        if server:
            server.close()
            server = None
        stream.end()
        await asyncio.wait({ended, stopped}, return_when=asyncio.FIRST_COMPLETED)
    finally:
        if server:
            server.close()
        stream.end()
        if game.returncode is None:
            game.terminate()
            with contextlib.suppress(TimeoutError):
                await asyncio.wait_for(ended, 4)
        if speaker:
            speaker.terminate()
        for task in (listen, stopped):
            task.cancel()
    return game.returncode or 0


class SDL:
    """The few functions of SDL 3 that the player needs. Mirrors itself uses the same library."""

    def __init__(self):
        lib = self.lib = ctypes.CDLL('libSDL3.so.0')
        p, i, f, s = ctypes.c_void_p, ctypes.c_int, ctypes.c_bool, ctypes.c_char_p
        for name, result, *args in (
                ('Init', f, ctypes.c_uint32), ('SetHint', f, s, s), ('CreateWindow', p, s, i, i, ctypes.c_uint64), ('CreateRenderer', p, p, s),
                ('CreateProperties', ctypes.c_uint32), ('SetNumberProperty', f, ctypes.c_uint32, s, ctypes.c_int64),
                ('CreateTextureWithProperties', p, p, ctypes.c_uint32), ('SetRenderLogicalPresentation', f, p, i, i, i), ('SetWindowTitle', f, p, s),
                ('UpdateYUVTexture', f, p, p, p, i, p, i, p, i), ('RenderClear', f, p), ('RenderTexture', f, p, p, p, p), ('RenderPresent', f, p),
                ('SetWindowFullscreen', f, p, f), ('PollEvent', f, p), ('OpenGamepad', p, ctypes.c_uint32), ('CloseGamepad', None, p),
                ('GetGamepadButton', f, p, i), ('GetGamepadAxis', ctypes.c_int16, p, i), ('DisableScreenSaver', f), ('HideCursor', f), ('ShowCursor', f),
                ('GetGamepadPathForID', s, ctypes.c_uint32), ('Quit', None), ('GetError', s), ('DestroyTexture', None, p)):
            function = getattr(lib, 'SDL_'+name)
            function.restype, function.argtypes = result, args
            setattr(self, name, function)


def virtual(path):
    """Whether this is a friend's controller on this computer and not a real one."""
    try:
        with open(f'/sys/class/input/{os.path.basename(path)}/device/name') as f:
            return f.read().startswith(PAD_NAME)
    except OSError:
        return False


def state(sdl, pad):
    order = (0, 1, 2, 3, 4, 6, 7, 8, 9, 10, 11, 12, 13, 14)  # as KEYS, then the directional pad
    buttons = sum(sdl.GetGamepadButton(pad, b) << n for n, b in enumerate(order))
    axes = [sdl.GetGamepadAxis(pad, a) for a in range(6)]
    return buttons, max(0, axes[4]) >> 7, max(0, axes[5]) >> 7, *axes[:4]


def view(port, limit=None):
    Gst, _ = gst()
    line = decoder(Gst)
    if not line:
        raise RuntimeError('decoder')
    link = socket.create_connection(('127.0.0.1', port), 10)
    link.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
    link.settimeout(20)
    stream = link.makefile('rb', 1 << 20)
    link.sendall(HELLO)
    if stream.read(1) != b'I':
        raise RuntimeError('host')
    info = json.loads(stream.read(min(4096, int.from_bytes(stream.read(4), 'big'))))
    width, height = int(info['width']), int(info['height'])
    if not (64 <= width <= 7680 and 64 <= height <= 4320 and width % 2 == height % 2 == 0):
        raise RuntimeError('host')
    video = Gst.parse_launch('appsrc name=in is-live=true format=time do-timestamp=true max-buffers=30 leaky-type=downstream caps=video/x-h264,stream-format=byte-stream,'
                             f'alignment=au ! h264parse ! {line} ! videoconvert n-threads=4 ! video/x-raw,format=I420,width={width},height={height} '
                             '! appsink name=out sync=false max-buffers=1 drop=true emit-signals=true')
    audio = Gst.parse_launch('appsrc name=in is-live=true format=time do-timestamp=true max-buffers=8 leaky-type=downstream caps=audio/x-opus,rate=48000,channels=2,'
                             'channel-mapping-family=0,stream-count=1,coupled-count=1 ! opusdec plc=false ! audioconvert ! audioresample '
                             '! pulsesink sync=false buffer-time=60000 latency-time=10000 client-name="Mirrors Remote Play"')
    fresh, times, done, ping, lock = collections.deque(maxlen=1), collections.deque(maxlen=200), threading.Event(), [0], threading.Lock()

    def sample(sink):
        fresh.append(sink.emit('pull-sample'))
        return Gst.FlowReturn.OK
    video.get_by_name('out').connect('new-sample', sample)
    feed, hear = video.get_by_name('in'), audio.get_by_name('in')
    for pipe in (video, audio):
        pipe.set_state(Gst.State.PLAYING)

    def send(kind, slot=0, values=(0,)*7, when=0):
        with lock:
            link.sendall(PACKET.pack(kind, slot, *values, when))

    def receive():
        with contextlib.suppress(OSError, ValueError):
            while head := stream.read(5):
                size = int.from_bytes(head[1:], 'big')
                if len(head) < 5 or size > LARGEST:
                    break
                data = stream.read(size)
                if len(data) < size:
                    break
                if head[:1] == b'V':
                    # The answer tells the host how far behind this end is.
                    when = int.from_bytes(data[:8], 'big')
                    feed.emit('push-buffer', Gst.Buffer.new_wrapped(data[8:]))
                    send(b'T', when=when)
                elif head[:1] == b'A':
                    hear.emit('push-buffer', Gst.Buffer.new_wrapped(data))
                elif head[:1] == b'P':
                    ping[0] = (stamp()-int.from_bytes(data, 'big'))/1000
        done.set()

    sdl = SDL()
    sdl.SetHint(b'SDL_APP_ID', b'mirrors')
    if not sdl.Init(0x20 | 0x2000):
        raise RuntimeError('window '+sdl.GetError().decode())
    window = sdl.CreateWindow(b'Remote Play', min(width, 1280), min(width, 1280)*height//width, 0x20)
    renderer = window and sdl.CreateRenderer(window, None)
    if not renderer:
        raise RuntimeError('window '+sdl.GetError().decode())
    make = sdl.CreateProperties()
    for name, value in (('colorspace', 0x21100421), ('format', 0x56555949), ('access', 1), ('width', width), ('height', height)):
        sdl.SetNumberProperty(make, b'SDL.texture.create.'+name.encode(), value)
    texture = sdl.CreateTextureWithProperties(renderer, make)
    sdl.SetRenderLogicalPresentation(renderer, width, height, 2)
    sdl.DisableScreenSaver()
    threading.Thread(target=receive, daemon=True).start()
    event = ctypes.create_string_buffer(256)
    pads, last, wide = {}, {}, False
    second, pictures, begun = 0, 0, time.monotonic()
    try:
        while not done.is_set() and (limit is None or time.monotonic()-begun < limit):
            while sdl.PollEvent(event):
                kind, which = struct.unpack_from('<I', event)[0], struct.unpack_from('<I', event, 16)[0]
                if kind in (0x100, 0x210):
                    return pictures, ping[0]
                if kind == 0x300 and struct.unpack_from('<I', event, 24)[0] in (68, 41):  # F11 changes, Escape leaves
                    wide = not wide and struct.unpack_from('<I', event, 24)[0] == 68
                    sdl.SetWindowFullscreen(window, wide)
                    (sdl.HideCursor if wide else sdl.ShowCursor)()
                elif kind == 0x653 and which not in pads and not virtual((sdl.GetGamepadPathForID(which) or b'').decode()):
                    slot = next((n for n in range(2) if n not in {s for s, _ in pads.values()}), None)
                    if slot is not None and (pad := sdl.OpenGamepad(which)):
                        pads[which] = slot, pad
                elif kind == 0x654 and which in pads:
                    slot, pad = pads.pop(which)
                    last.pop(slot, None)
                    sdl.CloseGamepad(pad)
                    send(b'R', slot)
            for slot, pad in pads.values():
                now = state(sdl, pad)
                if last.get(slot) != now:
                    last[slot] = now
                    send(b'G', slot, now)
            if fresh:
                buffer = fresh.pop().get_buffer()
                ok, area = buffer.map(Gst.MapFlags.READ)
                if ok:
                    from gi.repository import GstVideo
                    meta = GstVideo.buffer_get_video_meta(buffer)
                    tall = (height+1)//2
                    rows = list(meta.stride[:3]) if meta else [(width+3)//4*4]+[((width+1)//2+3)//4*4]*2
                    starts = list(meta.offset[:3]) if meta else [0, rows[0]*height, rows[0]*height+rows[1]*tall]
                    data = ctypes.create_string_buffer(area.data, area.size) if isinstance(area.data, bytes) else (ctypes.c_char*area.size).from_buffer(area.data)
                    base = ctypes.addressof(data)
                    sdl.UpdateYUVTexture(texture, None, base+starts[0], rows[0], base+starts[1], rows[1], base+starts[2], rows[2])
                    del data
                    buffer.unmap(area)
                    pictures += 1
                sdl.RenderClear(renderer)
                sdl.RenderTexture(renderer, texture, None, None)
                sdl.RenderPresent(renderer)
            else:
                time.sleep(.002)
            if time.monotonic()-second > 1:
                second = time.monotonic()
                send(b'P', when=stamp())
                sdl.SetWindowTitle(window, f'Remote Play  ·  {ping[0]:.0f} ms  ·  F11'.encode())
    except (BrokenPipeError, ConnectionError, TimeoutError):
        pass
    finally:
        link.close()
        for pipe in (video, audio):
            pipe.set_state(Gst.State.NULL)
        sdl.Quit()
    return pictures, ping[0]


def check():
    """Names what is missing: programs, picture and sound parts, or permission for virtual controllers."""
    missing = [p for p in ('gamescope', 'pw-loopback', 'pw-dump') if not any(os.access(os.path.join(d, p), os.X_OK) for d in ('/usr/bin', '/usr/local/bin'))]
    try:
        Gst, _ = gst()
        missing += [e for e in ('pipewiresrc', 'h264parse', 'opusenc', 'opusdec', 'pulsesink', 'videoconvertscale') if not Gst.ElementFactory.find(e)]
        if not any(Gst.ElementFactory.find(e) for e, _ in ENCODERS):
            missing.append('encoder')
        if not any(Gst.ElementFactory.find(e.split()[0]) for e in DECODERS):
            missing.append('decoder')
    except (ImportError, ValueError):
        missing.append('gstreamer')
    return dict(missing=missing, pads=os.access('/dev/uinput', os.W_OK))


def main():
    match sys.argv[1:]:
        case ['host', spec, '--', *command] if command:
            sys.exit(asyncio.run(host(json.loads(spec), command)))
        case ['view', port]:
            view(int(port))
        case ['check']:
            print(json.dumps(check()))
        case _:
            sys.exit(__doc__)


if __name__ == '__main__':
    try:
        main()
    except (RuntimeError, OSError) as e:
        sys.exit('Mirrors: remote '+str(e))
