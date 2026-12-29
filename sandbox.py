#!/usr/bin/env python3
"""Runs one Windows program in a closed box: it sees its prefix, its own folder and Proton, and nothing else.

Usage: sandbox.py run JSON -- COMMAND...      start COMMAND inside
       sandbox.py join ID JSON -- COMMAND...  start another program in an open box
       sandbox.py made ID                     list what a throwaway program wrote in its folder
       sandbox.py keep ID FOLDER              copy those files out
       sandbox.py clean [ID]                  remove finished sessions
"""
import ctypes
import fcntl
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import signal
import socket
import stat
import struct
import subprocess
import sys
import threading
import time

ROOT = Path(__file__).resolve().parent.parent
SESSIONS = ROOT/'sandbox'
HOME = '/home/user'  # inside only, so that nothing reveals the real account
ETC = ('ld.so.cache', 'ld.so.conf', 'ld.so.conf.d', 'fonts', 'ssl', 'ca-certificates', 'pki', 'localtime', 'locale.conf', 'nsswitch.conf',
       'vulkan', 'glvnd', 'OpenCL', 'egl', 'drirc', 'alternatives', 'gai.conf', 'protocols', 'services')
KEEP_ENV = re.compile(r'(?:LANG|LANGUAGE|LC_[A-Z]+|TZ|TERM|MIRRORS_BOX_[A-Z]+)\Z')


class Problem(Exception):
    pass


def session(ident):
    if not re.fullmatch(r'[a-zA-Z0-9]{6,40}', ident):
        raise Problem('session')
    return SESSIONS/ident


def remove(folder):
    """Deletes a session. Links inside are removed, never followed. The kernel leaves one folder without read permission."""
    for path, names, _ in os.walk(folder):
        for name in names:
            sub = os.path.join(path, name)
            if not os.path.islink(sub):
                os.chmod(sub, 0o700, follow_symlinks=False)
    shutil.rmtree(folder, ignore_errors=True)


def locked(folder):
    """A lock that lives as long as the session. None while it is in use."""
    fd = os.open(folder/'lock', os.O_CREAT | os.O_RDWR | os.O_NOFOLLOW | os.O_CLOEXEC, 0o600)
    try:
        fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except OSError:
        os.close(fd)
        return None
    return fd


def clean(only=None):
    if not SESSIONS.is_dir() or SESSIONS.is_symlink():
        return
    for folder in [session(only)] if only is not None else list(SESSIONS.iterdir()):
        if folder.is_symlink() or not folder.is_dir():
            continue
        end = time.monotonic()+(6 if only else 0)
        while (fd := locked(folder)) is None and time.monotonic() < end:
            time.sleep(.1)
        if fd is not None:
            os.close(fd)
            remove(folder)


def made(ident):
    """Files the program created or changed in its own folder."""
    base = session(ident)/'files'
    out = []
    for path, names, files in os.walk(base):
        names[:] = sorted(n for n in names if not os.path.islink(os.path.join(path, n)))
        for name in sorted(files):
            info = os.lstat(os.path.join(path, name))
            if stat.S_ISREG(info.st_mode):
                out.append(dict(file=os.path.relpath(os.path.join(path, name), base), size=info.st_size))
            if len(out) >= 2000:
                return out
    return out


def keep(ident, target):
    """Copies regular files only, never links, and never over an existing file."""
    base, target = session(ident)/'files', Path(target)
    if not target.is_absolute() or not target.is_dir():
        raise Problem('target')
    folder, n = target/'Sandbox', 2
    while folder.exists() or folder.is_symlink():
        folder, n = target/f'Sandbox {n}', n+1
    folder.mkdir()
    for row in made(ident):
        to = folder/row['file']
        to.parent.mkdir(parents=True, exist_ok=True)
        source = os.open(base/row['file'], os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
        with open(source, 'rb') as f, open(os.open(to, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, 0o600), 'wb') as out:
            shutil.copyfileobj(f, out)
    return str(folder)


def shareable(path):
    """Only a folder made for the program. Anything that contains personal data is refused."""
    real = Path(path).resolve(strict=True)
    home = Path.home().resolve()
    blocked = [home, *home.parents, ROOT, *ROOT.parents, Path('/usr'), Path('/etc'), Path('/proc'), Path('/sys'), Path('/dev'), Path('/run'), Path('/tmp')]
    if real in blocked or str(real) != str(path) or any(p in real.parents for p in map(Path, ('/usr', '/etc', '/proc', '/sys', '/dev'))):
        raise Problem('folder '+str(path))
    for hidden in (home/'.ssh', home/'.gnupg', home/'.config', ROOT/'bin', ROOT/'runners', ROOT/'data', SESSIONS):
        if real == hidden or hidden in real.parents:
            raise Problem('folder '+str(path))
    return real


def solid(folder, *parts):
    """A real folder below a trusted one. The last program may have left a link here that leads out of the box."""
    for part in parts:
        folder = folder/part
        if folder.is_symlink() or folder.exists() and not folder.is_dir():
            folder.unlink()
        folder.mkdir(mode=0o700, exist_ok=True)
    return folder


def scope():
    """No connection to abstract sockets outside, such as the desktop's X server, and no signals to other programs."""
    libc = ctypes.CDLL(None, use_errno=True)
    libc.prctl(38, 1, 0, 0, 0)  # no new privileges
    rules = ctypes.create_string_buffer(struct.pack('<QQQ', 0, 0, 3))
    fd = libc.syscall(444, rules, 24, 0)
    if fd < 0 or libc.syscall(446, fd, 0):
        return False
    os.close(fd)
    return True


def joysticks():
    """Game controllers only. Keyboards and mice are never passed."""
    found = []
    for js in Path('/sys/class/input').glob('js[0-9]*'):
        found.append('/dev/input/'+js.name)
        found += ['/dev/input/'+e.name for e in (js/'device').glob('event[0-9]*')]
    return [f for f in found if os.access(f, os.R_OK)]


def box(spec, command, door):
    """The bwrap command line. Everything not named here does not exist inside."""
    here = session(spec['id'])
    throwaway = spec.get('throwaway', False)
    env = {k: v for k, v in os.environ.items() if KEEP_ENV.match(k)}
    env.update(PATH='/usr/bin', HOME=HOME, USER='user', LOGNAME='user', XDG_RUNTIME_DIR=f'/run/user/{os.getuid()}', XDG_SESSION_TYPE='x11',
               WINEPREFIX=spec['prefix'], PROTONPATH=spec['proton'], GAMEID='umu-default', UMU_FOLDERS_PATH=str(ROOT/'data'),
               UMU_RUNTIME_UPDATE='0', PROTON_VERB='run', PYTHONDONTWRITEBYTECODE='1', **spec.get('vars', {}))
    (here/'passwd').write_text(f'root:x:0:0::/root:/usr/bin/nologin\nuser:x:{os.getuid()}:{os.getgid()}::{HOME}:/bin/sh\n')
    (here/'group').write_text(f'root:x:0:\nuser:x:{os.getgid()}:\n')
    (here/'hosts').write_text('127.0.0.1 localhost sandbox\n')
    (here/'machine-id').write_text(os.urandom(16).hex()+'\n')

    args = ['--unshare-user', '--unshare-pid', '--unshare-uts', '--unshare-cgroup-try', '--hostname', 'sandbox',
            '--die-with-parent', '--new-session', '--clearenv']
    if not spec.get('net'):
        args += ['--unshare-net']
    args += ['--ro-bind', '/usr', '/usr', '--proc', '/proc', '--dev', '/dev', '--tmpfs', '/tmp', '--tmpfs', '/run', '--dir', '/var/tmp',
             '--ro-bind-try', '/var/cache/fontconfig', '/var/cache/fontconfig']
    for name in ('bin', 'sbin', 'lib', 'lib64', 'lib32'):
        if os.path.islink('/'+name):
            args += ['--symlink', os.readlink('/'+name), '/'+name]
        elif os.path.isdir('/'+name):
            args += ['--ro-bind', '/'+name, '/'+name]
    for name in ETC:
        args += ['--ro-bind-try', '/etc/'+name, '/etc/'+name]
    for name in ('passwd', 'group', 'hosts', 'machine-id'):
        args += ['--ro-bind', str(here/name), '/etc/'+name]
    if spec.get('net') and os.path.exists('/etc/resolv.conf'):
        args += ['--ro-bind', os.path.realpath('/etc/resolv.conf'), '/etc/resolv.conf']
    for name in ('block', 'bus', 'class', 'dev', 'devices'):
        args += ['--ro-bind-try', '/sys/'+name, '/sys/'+name]
    args += ['--ro-bind-try', '/sys/module/nvidia', '/sys/module/nvidia']
    devices = ['/dev/dri', '/dev/ntsync', '/dev/nvidiactl', '/dev/nvidia-modeset', '/dev/nvidia-uvm', '/dev/nvidia-uvm-tools']
    devices += [str(d) for d in Path('/dev').glob('nvidia[0-9]*')]+joysticks()
    for device in devices:
        args += ['--dev-bind-try', device, device]
    if 'DISPLAY' in os.environ and (number := re.match(r':(\d+)', os.environ['DISPLAY'])):
        args += ['--ro-bind', f'/tmp/.X11-unix/X{number[1]}', f'/tmp/.X11-unix/X{number[1]}']
        env['DISPLAY'] = ':'+number[1]
        if spec.get('direct') and os.path.isfile(os.environ.get('XAUTHORITY', '')):
            args += ['--ro-bind', os.environ['XAUTHORITY'], '/run/xauth']
            env['XAUTHORITY'] = '/run/xauth'
    args += ['--dir', env['XDG_RUNTIME_DIR'], '--chmod', '0700', env['XDG_RUNTIME_DIR']]
    if (here/'pulse').is_socket():
        args += ['--ro-bind', str(here/'pulse'), '/run/pulse']
        env['PULSE_SERVER'] = 'unix:/run/pulse'

    def writable(source, name):
        """The real folder, or a layer over it that is thrown away."""
        if not throwaway:
            return ['--bind', str(source), str(source)]
        (here/name).mkdir()
        (here/(name+'-work')).mkdir()
        return ['--overlay-src', str(source), '--overlay', str(here/name), str(here/(name+'-work')), str(source)]
    prefix = Path(spec['prefix'])
    if spec.get('share'):
        path = shareable(spec['share'])
        if path.is_dir():
            args += writable(path, 'files') if prefix not in path.parents else []
        elif throwaway:  # only the program itself, in an otherwise empty folder
            (here/'files').mkdir(exist_ok=True)
            args += ['--bind', str(here/'files'), str(path.parent), '--ro-bind', str(path), str(path)]
        else:
            args += ['--ro-bind', str(path), str(path)]
    # The programs of a sandbox the user made: what they change next to themselves stays in the sandbox, not in the real folder.
    shares = {shareable(p) for p in spec.get('shares', [])}
    for path in sorted(p for p in shares if not any(q in p.parents for q in (prefix, *shares))):
        if path.is_dir():
            name = f'{path.name} {hashlib.sha256(str(path).encode()).hexdigest()[:6]}'
            layer, work = solid(prefix, 'mirrors-files', name), solid(here, 'shares-work', name)
            args += ['--overlay-src', str(path), '--overlay', str(layer), str(work), str(path)]
        else:
            args += ['--ro-bind', str(path), str(path)]
    # Proton and its runtime write locks and temporary files next to themselves. They land in the session, never in the real copy.
    for name, source in (('umu', str(ROOT/'data/umu')), ('proton', spec['proton'])):
        (here/name).mkdir()
        (here/(name+'-work')).mkdir()
        args += ['--overlay-src', source, '--overlay', str(here/name), str(here/(name+'-work')), source]
    args += ['--bind', str(prefix), str(prefix)] if here in prefix.parents else writable(prefix, 'prefix-files')
    if throwaway:
        (here/'home').mkdir()
        home = here/'home'
    else:
        home = solid(prefix, 'mirrors-home')
        # Covered inside, so that no program can swap these folders for links that the next start would follow.
        for name in ('mirrors-home', 'mirrors-files'):
            solid(prefix, name)
            args += ['--tmpfs', str(prefix/name)]
    solid(home, '.steam')
    (here/'steam').mkdir()
    args += ['--bind', str(home), HOME, '--bind', str(here/'steam'), HOME+'/.steam']
    # Valve's Proton stops at an assertion without this library. It holds no account data, and Steam itself is out of reach.
    for sdk in ('sdk64', 'sdk32'):
        library = Path.home()/'.steam'/sdk/'steamclient.so'
        if library.is_file():
            args += ['--ro-bind', str(library.resolve()), f'{HOME}/.steam/{sdk}/steamclient.so']
    if 'PROTON_LOG_DIR' in env:
        env['PROTON_LOG_DIR'] = HOME
    args += ['--chdir', spec['cwd']]
    for key, value in env.items():
        args += ['--setenv', key, value]
    return ['/usr/bin/bwrap', *args, '--', '/usr/bin/python3', '-I', '-c', ROOM, str(door), *command]


# Runs inside. It starts the first program and then every other one it is told to, and ends with the last.
ROOM = '''
import json, os, socket, subprocess, sys, threading
door = socket.socket(fileno=int(sys.argv[1]))
door.set_inheritable(False)
lock, left, first = threading.Lock(), 1, 0
def finished(number, code):
    global left, first
    with lock:
        left -= 1
        if number == 0: first = code
        try: door.sendall(f"{number} {code}\\n".encode())
        except OSError: pass
        if not left: os._exit(first if 0 <= first < 256 else 128-first)
def wait(number, child):
    finished(number, child.wait())
def launch(number, command, **more):
    try: child = subprocess.Popen(command, stdin=subprocess.DEVNULL, **more)
    except OSError as e:
        print(e, file=sys.stderr, flush=True)
        return finished(number, 127)
    threading.Thread(target=wait, args=(number, child)).start()
def orders():
    for line in door.makefile():
        order = json.loads(line)
        with lock:
            global left
            left += 1
        launch(order["number"], order["command"], cwd=order["cwd"], env=dict(os.environ, **order["vars"]))
threading.Thread(target=orders, daemon=True).start()
launch(0, sys.argv[2:])
threading.Event().wait()
'''


PULSE = '''context.properties = { log.level = 0 }
context.spa-libs = { audio.convert.* = audioconvert/libspa-audioconvert support.* = support/libspa-support }
context.modules = [
  { name = libpipewire-module-protocol-native }
  { name = libpipewire-module-client-node }
  { name = libpipewire-module-adapter }
  { name = libpipewire-module-metadata }
  { name = libpipewire-module-protocol-pulse }
]
pulse.properties = { server.address = [ "unix:%s" ] pulse.allow-module-loading = false }
'''


def sound(here):
    """A sound server of its own. The desktop's one would let a program load modules outside the box."""
    (here/'pulse.conf').write_text(PULSE % (here/'pulse'))
    try:
        server = subprocess.Popen(['/usr/bin/pipewire-pulse', '-c', str(here/'pulse.conf')], stdin=subprocess.DEVNULL)
    except OSError:
        return None
    for _ in range(40):
        if (here/'pulse').is_socket() or server.poll() is not None:
            break
        time.sleep(.05)
    return server


def prepare(proton, here):
    """A fresh installation has no runtime yet. Proton fetches it by itself, before the program is involved."""
    need = re.search(r'"require_tool_appid"\s+"(\d+)"', (Path(proton)/'toolmanifest.vdf').read_text())
    name = {'4183110': 'steamrt4', '1628350': 'steamrt3', '1391110': 'steamrt2'}.get(need[1] if need else '')
    if not name or (ROOT/'data/umu'/name/'_v2-entry-point').is_file():
        return
    print('Downloading the runtime', flush=True)
    env = dict(os.environ, WINEPREFIX=str(here/'first'), PROTONPATH=proton, GAMEID='umu-default', UMU_FOLDERS_PATH=str(ROOT/'data'), PROTON_VERB='run')
    subprocess.run(['/usr/bin/umu-run', 'wineboot', '-u'], env=env, stdin=subprocess.DEVNULL, check=False)
    if not (ROOT/'data/umu'/name/'_v2-entry-point').is_file():
        raise Problem('runtime')


def run(spec, command):
    here = session(spec['id'])
    if SESSIONS.is_symlink():
        raise Problem('session')
    SESSIONS.mkdir(mode=0o700, exist_ok=True)
    here.mkdir(mode=0o700)
    lock = locked(here)
    server = None
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(143))
    if spec.get('throwaway'):  # must not go on unseen if Mirrors crashes
        ctypes.CDLL(None).prctl(1, signal.SIGTERM, 0, 0, 0)
    try:
        if not spec['prefix']:  # nothing to start from: a new prefix that only exists in the session
            (here/'prefix').mkdir()
            spec['prefix'] = str(here/'prefix')
            spec['cwd'] = spec['cwd'] or spec['prefix']
        prepare(spec['proton'], here)
        if spec.get('sound'):
            server = sound(here)
        (here/'spec.json').write_text(json.dumps(dict(spec=spec, command=command)))
        inner = ['/usr/bin/python3', '-IB', str(Path(__file__).resolve()), 'inside', spec['id']]
        number = re.match(r':(\d+)', os.environ.get('DISPLAY', ''))
        desktop = ['--ro-bind-try', f'/tmp/.X11-unix/X{number[1]}', f'/tmp/.X11-unix/X{number[1]}'] if number else []
        # The program gets a screen of its own inside gamescope: no other window can be seen, typed into or listened to.
        # Shared memory is needed to draw, so gamescope and the box have their own, apart from the desktop's.
        outer = [] if spec.get('direct') else ['/usr/bin/bwrap', '--dev-bind', '/', '/', '--unshare-ipc', '--die-with-parent',
                                               '--perms', '1777', '--tmpfs', '/tmp/.X11-unix', *desktop, '--',
                                               *(spec.get('gamescope') or ['/usr/bin/gamescope']), '--']
        if spec.get('desktop') and not spec.get('direct') and os.environ.get('WAYLAND_DISPLAY'):
            outer = outer[:outer.index('--')+1]
            inner[3:] = ['desktop', spec['id'], spec['desktop']]
        code = subprocess.run([*outer, *inner], stdin=subprocess.DEVNULL, pass_fds=()).returncode
        # gamescope reports its own end, not that of the program.
        result = here/'code'
        return int(result.read_text()) if result.is_file() else code or 1
    finally:
        if server:
            server.terminate()
            server.wait(3)
        os.close(lock)


def reception(here, door):
    """Takes orders from Mirrors, outside the box, and hands them in. Only numbers come back."""
    waiting, lock = {}, threading.Lock()

    def answers():
        with door.makefile('rb') as lines:
            while line := lines.readline(64):
                if match := re.fullmatch(rb'(\d{1,9}) (-?\d{1,3})\n', line):
                    with lock:
                        caller = waiting.pop(int(match[1]), None)
                    if caller:
                        caller.sendall(match[2])
                        caller.close()

    def orders():
        for number in range(1, 1 << 30):
            caller = desk.accept()[0]
            order = json.loads(caller.makefile().readline())
            with lock:
                waiting[number] = caller
            door.sendall((json.dumps(dict(order, number=number))+'\n').encode())
    os.chdir(here)  # the path of a socket is limited to about a hundred characters
    desk = socket.socket(socket.AF_UNIX)
    desk.bind('door')
    desk.listen()
    threading.Thread(target=orders, daemon=True).start()
    last = threading.Thread(target=answers, daemon=True)
    last.start()
    return last


def join(ident, spec, command):
    here = session(ident)
    with socket.socket(socket.AF_UNIX) as desk:
        start = time.monotonic()
        while True:  # the box may still be starting, or fetching the runtime
            try:
                os.chdir(here)
                desk.connect('door')
                break
            except OSError:
                time.sleep(.1)
            if time.monotonic()-start > 5 and (not here.is_dir() or (fd := locked(here)) is not None and os.close(fd) is None):
                raise Problem('session')
        desk.sendall((json.dumps(dict(command=command, cwd=spec['cwd'], vars=spec.get('vars', {})))+'\n').encode())
        answer = desk.makefile().read()
    code = int(answer) if answer else 0  # the user closed the whole box
    return code if 0 <= code < 256 else 128-code


def inside(ident, screen=None):
    here = session(ident)
    order = json.loads((here/'spec.json').read_text())
    door, far = socket.socketpair()
    command = box(order['spec'], order['command'], far.fileno())
    if not scope() and order['spec'].get('net'):  # without internet the box has a network, and so such sockets, of its own
        raise Problem('kernel')
    # The first process inside would still show the desktop's environment in /proc, so it starts with none.
    child = subprocess.Popen(command, stdin=subprocess.DEVNULL, env={}, pass_fds=[far.fileno()])
    far.close()
    signal.signal(signal.SIGTERM, lambda *_: child.terminate())
    last = reception(here, door)
    if screen:  # its window was closed
        threading.Thread(target=lambda: (screen.wait(), child.terminate()), daemon=True).start()
    code = child.wait()
    if screen and screen.poll() is not None:
        code = 0
    last.join(2)
    (here/'code').write_text(str(code if code >= 0 else 128-code))


def desktop(ident, size):
    """A window with a screen of its own for several programs. Proton shows no title bars inside gamescope, so this is a plain X server."""
    ready, tell = os.pipe()
    screen = subprocess.Popen(['/usr/bin/Xwayland', '-displayfd', str(tell), '-geometry', size, '-decorate', '-nolisten', 'local', '-nolisten', 'tcp',
                               '-noreset'], stdin=subprocess.DEVNULL, pass_fds=[tell])
    os.close(tell)
    with os.fdopen(ready) as answer:
        number = answer.readline().strip()
    if not number.isdigit():
        raise Problem('session')
    os.environ['DISPLAY'] = ':'+number
    try:
        inside(ident, screen)
    finally:
        screen.terminate()
        screen.wait(3)


def main():
    match sys.argv[1:]:
        case ['run', spec, '--', *command] if command:
            sys.exit(run(json.loads(spec), command))
        case ['join', ident, spec, '--', *command] if command:
            sys.exit(join(ident, json.loads(spec), command))
        case ['inside', ident]:
            inside(ident)
        case ['desktop', ident, size]:
            desktop(ident, size)
        case ['made', ident]:
            print(json.dumps(made(ident)))
        case ['keep', ident, target]:
            print(keep(ident, target))
        case ['clean', *ident] if len(ident) < 2:
            clean(*ident)
        case _:
            sys.exit(__doc__)


if __name__ == '__main__':
    try:
        main()
    except Problem as e:
        sys.exit('Mirrors: sandbox '+str(e))
