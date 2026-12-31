"""The plugin window and Remote Play, with stand-ins for pacman, the game and the video window. The bridge is real."""
import json
import os
from pathlib import Path
from shutil import copy2
import subprocess
import sys
import tempfile

with tempfile.TemporaryDirectory() as temp:
    temp = Path(temp).resolve()
    root, home = temp/'app', temp/'home'
    for d in (root/'bin', root/'tools', root/'runners/Mock', root/'prefixes/lantern', home/'Games/Lantern'):
        d.mkdir(parents=True)
    copy2(sys.argv[1], root/'bin/mirrors')
    for f in ('mirrors.svg', 'installed.py', 'worker.py', 'clients.py', 'friend.py', 'sandbox.py'):
        copy2(f, root/'bin')
    head = f'import json, sys, time, signal, socket\nfrom pathlib import Path\nroot = Path({str(root)!r})\n'
    log = "with open(root/'orders', 'a') as f: print(json.dumps(sys.argv[1:]), file=f)\n"
    (root/'bin/plugin.py').write_text(head+log+'''
wanted = dict(sandbox=['gamescope'], remote=['gst-libav', 'steam-devices'])
match sys.argv[1:]:
    case ['--missing', name]: print(*wanted[name], sep='\\n')
    case ['--install', 'remote'] if not (root/'allow').exists(): sys.exit(3)
''')
    (root/'bin/remote.py').write_text(head+log+'''
if sys.argv[1] == 'host':
    s = socket.create_server(('127.0.0.1', json.loads(sys.argv[2])['port']))
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(0))
    s.accept()
    print('Mirrors: remote pads', file=sys.stderr, flush=True)
    signal.pause()
s = socket.create_connection(('127.0.0.1', int(sys.argv[2])))
first = not (root/'before').exists()
(root/'before').touch()
(root/'viewed').touch()
time.sleep(.6 if first else 60)
''')
    lantern = home/'Games/Lantern/Lantern.exe'
    lantern.touch()
    for tool in ('systemctl', 'umu-run', 'gamemoderun', 'gamescope', '../runners/Mock/proton'):
        (root/'tools'/tool).symlink_to('/usr/bin/true')
    (root/'tools/systemd-run').write_text('#!/usr/bin/python3\nimport os,sys\nc=sys.argv[sys.argv.index("--")+1:]\nos.execv(c[0],c)\n')
    (root/'tools/systemd-run').chmod(0o700)
    (root/'library.json').write_text(json.dumps(dict(
        format=1, boxes=[dict(id='lantern', name='Lantern', runner='Mock', trash=False)],
        games=[dict(id='lamp', name='Lantern', file=str(lantern), box='lantern', hot='', seconds=0, last=0)],
        settings=dict(lang=int(os.getenv('SHOT_LANG', '1')), covers=False))))
    env = dict(os.environ, HOME=str(home), QT_QPA_PLATFORM='offscreen', MIRRORS_QA='1', MIRRORS_REMOTE_UI='1', MIRRORS_FIXTURE='1',
               QT_FORCE_STDERR_LOGGING='1', XDG_CONFIG_HOME=str(home/'.config'))
    subprocess.run([root/'bin/mirrors'], env=env, check=True, timeout=60)
    orders = [json.loads(x) for x in (root/'orders').read_text().splitlines()]
    assert [o for o in orders if o[0] == '--install'] == [['--install', 'sandbox'], ['--install', 'remote'], ['--install', 'remote']]
    host = [o for o in orders if o[0] == 'host']
    assert len(host) == 1 and len([o for o in orders if o[0] == 'view']) == 2
    spec, tools = json.loads(host[0][1]), root/'tools'
    assert spec['height'] == 720 and spec['bitrate'] == 6000 and spec['width'] % 2 == 0 and 1024 <= spec['port'] <= 65535 and len(spec) == 4
    assert host[0][2:] == ['--', str(tools/'gamescope'), '-W', '1280', '--', 'gamemoderun', str(tools/'umu-run'), str(lantern), '-window'], host
    if shots := os.getenv('MIRRORS_SHOTS'):
        for f in ('plugins', 'plugins-on', 'remote', 'remote-code', 'remote-guest'):
            copy2(root/f'{f}.png', shots)
