"""The sandbox settings and the throwaway window, with a stand-in for sandbox.py that writes down its orders."""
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
    for d in (root/'bin', root/'tools', root/'runners/Mock', home/'Games/Lantern/Binaries/Win64', home/'Downloads', home/'Kept'):
        d.mkdir(parents=True)
    copy2(sys.argv[1], root/'bin/mirrors')
    for f in ('mirrors.svg', 'installed.py', 'worker.py', 'clients.py'):
        copy2(f, root/'bin')
    (root/'bin/sandbox.py').write_text(f'''
import json, sys
from pathlib import Path
with open({str(root/'orders')!r}, 'a') as f: print(json.dumps(sys.argv[1:]), file=f)
if sys.argv[1] == 'run' and 'desktop' in json.loads(sys.argv[2]):
    import signal
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(143))
    signal.pause()
if sys.argv[1] == 'run':
    Path({str(root/'sandbox')!r}).mkdir(exist_ok=True)
    if 'Broken' in sys.argv[-1]: sys.exit('Mirrors: sandbox session')
if sys.argv[1] == 'made': print('[{{"file": "out/result.txt", "size": 2048}}, {{"file": "keygen.log", "size": 90}}]' if 'Lantern' in Path({str(root/'orders')!r}).read_text().split('"run"')[-1] else '[]')
''')
    for f in (home/'Games/Lantern/Binaries/Win64/Lantern.exe', home/'Downloads/Crack.exe', home/'Downloads/Broken.exe'):
        f.touch()
    for tool in ('systemctl', 'umu-run', 'gamemoderun', 'gamescope', '../runners/Mock/proton'):
        (root/'tools'/tool).symlink_to('/usr/bin/true')
    (root/'tools/systemd-run').write_text('#!/usr/bin/python3\nimport os,sys\nc=sys.argv[sys.argv.index("--")+1:]\nos.execv(c[0],c)\n')
    (root/'tools/systemd-run').chmod(0o700)
    (root/'library.json').write_text(json.dumps(dict(format=1, boxes=[], games=[], settings=dict(
        lang=int(os.getenv('SHOT_LANG', '1')), covers=False, plugins=dict(sandbox=True)))))
    env = dict(os.environ, HOME=str(home), QT_QPA_PLATFORM='offscreen', MIRRORS_QA='1', MIRRORS_SANDBOX_UI='1', MIRRORS_FIXTURE='1',
               QT_FORCE_STDERR_LOGGING='1', XDG_CONFIG_HOME=str(home/'.config'))
    subprocess.run([root/'bin/mirrors'], env=env, check=True, timeout=45)
    orders = [json.loads(x) for x in (root/'orders').read_text().splitlines()]
    runs = [(json.loads(o[1]), o[3:]) for o in orders if o[0] == 'run']
    lantern = str(home/'Games/Lantern/Binaries/Win64/Lantern.exe')
    umu = str(root/'tools/umu-run')
    lasting, general, trial, crack, broken, desk = runs
    assert lasting[0]['share'] == str(home/'Games/Lantern') and lasting[0]['prefix'].startswith(str(root/'prefixes/'))
    assert lasting[0]['net'] and not lasting[0]['sound'] and not lasting[0].get('throwaway') and not lasting[0].get('direct')
    assert lasting[0]['gamescope'] == [str(root/'tools/gamescope'), '-f'] and lasting[0]['vars'] == {'DXVK_HUD': 'fps'}
    assert lasting[1] == ['gamemoderun', umu, lantern, '-window'], lasting
    assert not general[0]['net'] and general[0]['sound'] and general[0]['proton'] == str(root/'runners/Mock')
    assert trial[0]['throwaway'] and trial[0]['share'] == str(home/'Games/Lantern') and trial[0]['prefix'] == lasting[0]['prefix']
    assert crack[0]['throwaway'] and crack[0]['share'].endswith('/Downloads/Crack.exe') and not crack[0]['prefix'] and crack[1][0] == umu
    assert not crack[0]['net'] and not crack[0]['sound']
    ids = [r[0]['id'] for r in runs]
    # One desktop for all programs of a sandbox, which sees their folders or the EXE alone.
    size = desk[0]['desktop']
    assert sorted(desk[0]['shares']) == sorted([str(home/'Games/Lantern'), str(home/'Downloads/Crack.exe')]) and 'share' not in desk[0]
    assert desk[1] == [umu, 'explorer.exe', '/desktop=shell,'+size] and not desk[0]['net'] and desk[0]['prefix'] != lasting[0]['prefix']
    joins = [o for o in orders if o[0] == 'join']
    assert [o[1] for o in joins] == [desk[0]['id']]*2
    # Both start at the same moment, so either may write first.
    assert sorted(o[4:] for o in joins) == [[umu, 'explorer.exe', '/desktop=shell,'+size, 'Z:'+f.replace('/', '\\')]
                                      for f in (str(home/'Downloads/Crack.exe'), lantern)], joins
    assert not Path(desk[0]['prefix']).exists() and Path(lasting[0]['prefix']).is_dir() and Path(lantern).is_file()
    assert len(set(ids)) == 6 and [o[1] for o in orders if o[0] == 'clean' and len(o) > 1] == ids, orders
    if shots := os.getenv('MIRRORS_SHOTS'):
        for f in ('sandbox', 'sandbox-files', 'sandbox-prefix', 'sandbox-settings', 'sandbox-library', 'sandbox-page', 'sandbox-empty'):
            copy2(root/f'{f}.png', shots)
