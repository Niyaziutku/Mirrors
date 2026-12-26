"""A fake installer writes a game into its prefix. Mirrors must suggest that game."""
import json
import os
from pathlib import Path
from shutil import copy2
import subprocess
import sys
import tempfile

with tempfile.TemporaryDirectory() as temp:
    root = Path(temp)/'app'
    for d in ('bin', 'tools', 'samples', 'runners/Mock'):
        (root/d).mkdir(parents=True)
    copy2(sys.argv[1], root/'bin/mirrors')
    for f in ('mirrors.svg', 'installed.py', 'worker.py', 'clients.py'):
        copy2(f, root/'bin')
    for f in ('LanternSetup.exe', 'EmptySetup.exe'):
        (root/'samples'/f).touch()
    for tool in ('systemctl', '../runners/Mock/proton'):
        (root/'tools'/tool).symlink_to('/usr/bin/true')
    (root/'tools/systemd-run').write_text('#!/usr/bin/python3\nimport os,sys\nc=sys.argv[sys.argv.index("--")+1:]\nos.execv(c[0],c)\n')
    (root/'tools/umu-run').write_text('''#!/usr/bin/python3
import os, sys
from pathlib import Path
drive = Path(os.environ['WINEPREFIX'])/'drive_c'
drive.mkdir(exist_ok=True)
with open(Path(__file__).parent/'calls', 'a') as f: print(Path(sys.argv[1]).name, file=f)
if sys.argv[1].endswith('LanternSetup.exe'):
    folder = drive/'Games/Lantern'
    folder.mkdir(parents=True, exist_ok=True)
    for name in ('Lantern.exe', 'Config.exe', 'unins000.exe'):
        if not (folder/name).exists(): (folder/name).touch()
''')
    for tool in ('systemd-run', 'umu-run'):
        (root/'tools'/tool).chmod(0o700)
    (root/'library.json').write_text(json.dumps(dict(format=1, boxes=[], games=[], settings=dict(
        lang=int(os.getenv('SHOT_LANG', '1')), covers=False))))
    env = dict(os.environ, HOME=temp, QT_QPA_PLATFORM='offscreen', MIRRORS_QA='1', MIRRORS_INSTALL_UI='1', MIRRORS_FIXTURE='1',
               QT_FORCE_STDERR_LOGGING='1')
    subprocess.run([root/'bin/mirrors'], env=env, check=True, timeout=45)
    assert (root/'tools/calls').read_text().split() == ['LanternSetup.exe']*2+['Lantern.exe', 'EmptySetup.exe']
    if shots := os.getenv('MIRRORS_SHOTS'):
        copy2(root/'installed.png', shots)
