"""Local-only launch integration. Never use the desktop user's HOME."""
import json
import os
import sys
import subprocess
import tempfile
import time
from pathlib import Path
from shutil import copy2

with tempfile.TemporaryDirectory() as temp:
    root = Path(temp)
    home = root / 'home'
    steam = home / '.local/share/Steam/steamapps'
    heroic = home / '.config/heroic'
    tools = root / 'tools'
    for d in (steam, heroic/'gog_store', heroic/'legendaryConfig/legendary', tools, root/'bin'):
        d.mkdir(parents=True)
    app = root/'bin/mirrors'
    copy2(sys.argv[1], app)
    (steam/'appmanifest_42.acf').write_text('"appid" "42"\n"name" "Test A"\n"StateFlags" "4"')
    (steam/'appmanifest_13.acf').write_text('"appid" "13"\n"name" "Not installed"\n"StateFlags" "1"')
    (heroic/'gog_store/installed.json').write_text(json.dumps(
        {'installed': [{'appName': '22', 'title': 'Test B'}]*2}))
    (heroic/'legendaryConfig/legendary/installed.json').write_text(json.dumps(
        {'abc_4': {'title': 'Test C'}, 'x&runner=bad': {'title':'invalid'}}))
    folder = root/'test games'
    folder.mkdir()
    for f in (folder/'A game.gba',folder/'B game.xci',folder/'not-a-game.txt',root/'other.gba',root/'dummy.fixture'):
        f.touch()
    (folder/'link.gba').symlink_to(root/'other.gba')
    for binary in ('steam','heroic','Ryujinx','mgba-qt'):
        exe = tools/binary
        exe.write_text('''#!/usr/bin/python3
from pathlib import Path
import sys, json
with (Path(__file__).parent / 'argv').open('a') as f:
    print(json.dumps(sys.argv[1:]), file=f)
''')
        exe.chmod(0o700)
    def snapshot():
        return {f:(f.stat().st_mtime_ns,f.read_bytes()) for f in home.rglob('*') if f.is_file()}
    original = snapshot()
    env = dict(os.environ, HOME=str(home), MIRRORS_QA='1', MIRRORS_CLIENT_TEST='1',
               MIRRORS_FIXTURE='1', QT_QPA_PLATFORM='offscreen')
    subprocess.run([app], env=env, check=True, timeout=12)
    for _ in range(100):
        if (tools/'argv').exists() and len((tools/'argv').read_text().splitlines())==5:
            break
        time.sleep(.03)
    assert snapshot()==original
    assert sorted(json.loads(line) for line in (tools/'argv').read_text().splitlines())==[
        ['-applaunch','42'], [str(folder/'A game.gba')], [str(folder/'B game.xci')], ['heroic://launch?appName=22&runner=gog'],
        ['heroic://launch?appName=abc_4&runner=legendary']]
    assert 'dummy.fixture' not in (root/'library.json').read_text()
    assert not list((root/'logs').iterdir())
    assert (folder/'A game.gba').stat().st_size == 0
    print('PASS GBA, Switch, no resource persistence, no logging, symlink and folder boundaries')
    print('PASS Steam, GOG, Epic, repeat scan, invalid IDs, 3 delegated argv, read-only fixtures')
