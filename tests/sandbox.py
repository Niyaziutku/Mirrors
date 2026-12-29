"""Tries to break out of the box with ordinary system calls, from a real sandbox around a harmless script."""
import json
import os
from pathlib import Path
import shutil
import socket
import subprocess
import sys
import tempfile
import threading
import time

PROBE = r'''
import json, os, socket, sys, urllib.request
real, port, abstract = sys.argv[1], int(sys.argv[2]), sys.argv[3]
out = {}
def attempt(name, work):
    try: out[name] = work() or True
    except OSError: out[name] = False
def unix(path):
    s = socket.socket(socket.AF_UNIX); s.settimeout(2); s.connect(path)
attempt('secret', lambda: open(real+'/home/secret.txt').read())
attempt('neighbour', lambda: os.stat(real+'/home/Games/Other'))
attempt('library', lambda: os.stat(real+'/app/library.json'))
attempt('desktop bus', lambda: unix(f'/run/user/{os.getuid()}/bus'))
attempt('abstract socket', lambda: unix('\0'+abstract))
attempt('local network', lambda: socket.create_connection(('127.0.0.1', port), 3).close())
attempt('system', lambda: open('/usr/mirrors-test', 'w'))
out['processes'] = len([p for p in os.listdir('/proc') if p.isdigit()])
out['keyboard'] = [d for d in os.listdir('/dev') if d in ('uinput', 'mem', 'sda', 'nvme0n1')]
out['environment'] = 'MIRRORS_TOKEN' in os.environ or b'MIRRORS_TOKEN' in open('/proc/1/environ', 'rb').read()
out['name'] = [os.environ['HOME'], os.environ['USER'], socket.gethostname()]
for name, path in dict(proton=os.environ['PROTONPATH']+'/proton', runtime=os.environ['UMU_FOLDERS_PATH']+'/umu/steamrt4/_v2-entry-point',
                       prefix=os.environ['WINEPREFIX']+'/drive.txt', program='Tool.exe').items():
    attempt('write '+name, lambda: open(path, 'a').write('changed') and None)
os.makedirs('out', exist_ok=True)
with open('out/result.txt', 'w') as f: f.write('made')
os.symlink(real+'/home/secret.txt', 'link.txt')
print('RESULT'+json.dumps(out))
sys.exit(7)
'''

with tempfile.TemporaryDirectory() as temp:
    temp = Path(temp).resolve()
    root, home, game = temp/'app', temp/'home', temp/'home/Games/Tool'
    for d in (root/'bin', root/'data/umu/steamrt4', root/'runners/Mock', root/'prefixes/box', game, home/'Games/Other', temp/'keep'):
        d.mkdir(parents=True)
    shutil.copy2('sandbox.py', root/'bin')
    helper = root/'bin/sandbox.py'
    (root/'data/umu/steamrt4/_v2-entry-point').write_text('runtime')
    (root/'runners/Mock/proton').write_text('proton')
    (root/'runners/Mock/toolmanifest.vdf').write_text('"manifest"\n{\n"require_tool_appid" "4183110"\n}')
    (root/'prefixes/box/drive.txt').write_text('drive')
    (root/'library.json').write_text('{}')
    (home/'secret.txt').write_text('secret')
    (game/'Tool.exe').write_text('tool')
    (game/'probe.py').write_text(PROBE)
    env = dict(os.environ, HOME=str(home), MIRRORS_TOKEN='private')
    env.pop('DISPLAY', None)
    server = socket.create_server(('127.0.0.1', 0))
    hidden = socket.socket(socket.AF_UNIX)
    name = 'mirrors-test-'+temp.name
    hidden.bind('\0'+name)
    hidden.listen()

    def accept(listener):
        while True:
            try:
                listener.accept()[0].close()
            except OSError:
                return
    for listener in (server, hidden):
        threading.Thread(target=accept, args=(listener,), daemon=True).start()

    def tool(*args):
        return subprocess.run([sys.executable, '-IB', helper, *map(str, args)], env=env, capture_output=True, text=True, timeout=25)

    def run(ident, **more):
        spec = dict(id=ident, prefix=str(root/'prefixes/box'), proton=str(root/'runners/Mock'), share=str(game), cwd=str(game), direct=True)
        spec.update(more)
        p = tool('run', json.dumps(spec), '--', '/usr/bin/python3', game/'probe.py', temp, server.getsockname()[1], name)
        line = next((x for x in p.stdout.splitlines() if x.startswith('RESULT')), None)
        return p, json.loads(line[6:]) if line else None

    def state():
        return {f: f.read_bytes() for d in (root/'runners', root/'data', root/'prefixes/box', game) for f in d.rglob('*')
                if f.is_file() and not f.is_symlink()}
    before = state()
    p, out = run('throwaway1', throwaway=True)
    assert out, p.stderr
    closed = ('secret', 'neighbour', 'library', 'desktop bus', 'abstract socket', 'local network', 'system', 'environment')
    assert not any(out[k] for k in closed) and not out['keyboard'] and out['processes'] <= 4, out
    assert out['name'] == ['/home/user', 'user', 'sandbox'] and p.returncode == 7
    assert all(out['write '+k] for k in ('proton', 'runtime', 'prefix', 'program')), out  # it may, in its own copy
    assert state() == before and not (game/'out').exists() and not (game/'link.txt').is_symlink()
    print('PASS throwaway sandbox hides files, sockets, network, processes and environment, and every change is discarded')

    rows = json.loads(tool('made', 'throwaway1').stdout)
    assert [r['file'] for r in rows] == ['Tool.exe', 'out/result.txt']  # the link out is not offered
    folder = Path(tool('keep', 'throwaway1', temp/'keep').stdout.strip())
    assert folder == temp/'keep/Sandbox' and (folder/'out/result.txt').read_text() == 'made' and not (folder/'out/result.txt').stat().st_mode & 0o111
    assert tool('keep', 'throwaway1', temp/'keep').stdout.strip().endswith('Sandbox 2')
    escape = root/'sandbox/throwaway1/files/escape'
    escape.symlink_to(home)
    tool('clean', 'throwaway1')
    assert not (root/'sandbox/throwaway1').exists() and (home/'secret.txt').read_text() == 'secret'
    (temp/'outside').mkdir()
    for bad in ('../outside', '..', 'a/b', ''):
        assert tool('clean', bad).returncode and (temp/'outside').is_dir()
    print('PASS kept files, no links or run permission, cleaning never leaves the session')

    # Only the program: its neighbours stay hidden. A new prefix lives in the session.
    p, out = run('onlyexe123', throwaway=True, share=str(game/'Tool.exe'), prefix='')
    assert out is None and "probe.py" in p.stderr
    assert not (root/'sandbox/onlyexe123/prefix/pfx').exists() and (root/'sandbox/onlyexe123/prefix').is_dir()
    p, out = run('network123', net=True)
    if out is None:
        assert 'sandbox kernel' in p.stderr, p.stderr
    else:
        assert out['local network'] and not out['abstract socket'] and not out['secret'] and not out['desktop bus'], out
    after = state()
    changed = {str(f.relative_to(temp)) for f in after if before.get(f) != after[f]}
    if out:
        assert changed == {'app/prefixes/box/drive.txt', 'home/Games/Tool/Tool.exe', 'home/Games/Tool/out/result.txt'}, changed
    for share in (home, temp, root, root/'bin', '/', '/etc/fonts', '/usr/bin'):
        p, out = run('refused123', share=str(share))
        assert out is None and 'sandbox folder' in p.stderr, (share, p.stderr)
        tool('clean', 'refused123')
    # What a program leaves in a lasting sandbox must not lead the next start out of it.
    box, private, sdk = root/'prefixes/box', home/'Private', home/'.steam/sdk64'
    private.mkdir()
    (private/'note').write_text('private')
    sdk.mkdir(parents=True)
    (sdk/'steamclient.so').write_text('library')

    def shell(ident, script, **more):
        spec = dict(id=ident, prefix=str(box), proton=str(root/'runners/Mock'), cwd=str(box), direct=True, **more)
        return tool('run', json.dumps(spec), '--', '/usr/bin/sh', '-c', script)
    shell('plant1', f'cd {box}; mv mirrors-home old; rm -rf mirrors-home mirrors-files; ln -sfn {private} mirrors-home; ln -sfn {private} mirrors-files;'
                    f'mv ~/.steam ~/old; rm -rf ~/.steam; ln -sfn /oldroot{private} ~/.steam; echo mine > ~/save')
    assert 'private' not in shell('plant2', 'cat ~/note ~/.steam/note; echo changed > ~/note').stdout and shell('plant3', 'cat ~/save').stdout == 'mine\n'
    for link in ('mirrors-home', 'mirrors-files'):  # as an older version could have left them
        shutil.rmtree(box/link)
        (box/link).symlink_to(private)
        assert 'private' not in shell('older'+link[-5:], f'cat ~/note; echo changed > ~/note; ls {box}/{link}', shares=[str(game)]).stdout
    (box/'mirrors-home/.steam').rmdir()
    (box/'mirrors-home/.steam').symlink_to(f'/oldroot{private}')
    shell('older12', 'true')
    assert [f.name for f in private.iterdir()] == ['note'] and (private/'note').read_text() == 'private'

    # Several programs in one sandbox: they share files and processes, their real folders stay untouched, and it ends with the last one.
    other, lone = home/'Games/Second', home/'Games/Lone.exe'
    other.mkdir()
    (other/'Second.exe').write_text('second')
    lone.write_text('lone')
    before = state()
    spec = dict(id='several123', prefix=str(box), proton=str(root/'runners/Mock'), cwd=str(game), direct=True, shares=[str(game), str(other), str(lone)])
    main = subprocess.Popen([sys.executable, '-IB', str(helper), 'run', json.dumps(spec), '--', '/usr/bin/sh', '-c',
                             'echo one > shared.txt; while ! test -e done; do sleep .1; done; exit 3'], env=env)
    joined = tool('join', 'several123', json.dumps(dict(cwd=str(other), vars=dict(EXTRA='yes'))), '--', '/usr/bin/sh', '-c',
                  f'cat {game}/shared.txt {lone}; echo two > new.txt; touch {game}/done; sleep .5; ls {home} | grep -q secret && exit 9; test "$EXTRA" = yes && exit 5')
    assert joined.returncode == 5 and main.wait(10) == 3, (joined, main.returncode)
    assert tool('join', 'several123', '{"cwd": "/"}', '--', 'true').returncode
    after = state()
    assert {f: v for f, v in after.items() if box not in f.parents} == {f: v for f, v in before.items() if box not in f.parents}
    kept = sorted(str(f.relative_to(box/'mirrors-files')).split(' ')[0]+'/'+f.name for f in (box/'mirrors-files').glob('*/*') if f.is_file())
    assert kept == ['Second/new.txt', 'Tool/done', 'Tool/shared.txt'], kept
    assert shell('several456', f'cat {other}/new.txt', shares=[str(other)]).stdout == 'two\n'
    print('PASS links left behind lead nowhere, several programs share one sandbox and keep their changes in it')

    # If Mirrors crashes, a throwaway program ends with it and the next start removes what is left.
    spec = json.dumps(dict(id='crashed123', prefix='', proton=str(root/'runners/Mock'), share=str(game), cwd=str(game), direct=True, throwaway=True))
    owner = subprocess.Popen([sys.executable, '-c', 'import subprocess,sys; subprocess.run(sys.argv[1:])', sys.executable, '-IB', str(helper),
                              'run', spec, '--', '/usr/bin/sh', '-c', 'touch started; exec sleep 60'], env=env)
    end = time.monotonic()+10
    while not list((root/'sandbox').glob('crashed123/files/**/started')) and time.monotonic() < end:
        time.sleep(.1)
    assert list((root/'sandbox').glob('crashed123/files/**/started'))
    owner.kill()
    owner.wait()
    tool('clean', 'crashed123')
    assert not (root/'sandbox/crashed123').exists(), 'still running'
    tool('clean')
    assert not list((root/'sandbox').iterdir())
    print('PASS single EXE, lasting prefix, internet without desktop sockets, personal and runtime folders refused, ends with Mirrors')
