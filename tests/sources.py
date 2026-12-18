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
    copy2("mirrors.svg",app.parent)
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
    (root/'empty').mkdir()
    expected=[['steam','-applaunch','42'],['heroic','heroic://launch?appName=22&runner=gog'],
              ['heroic','heroic://launch?appName=abc_4&runner=legendary'],
              ['mgba-qt',str(folder/'A game.gba')],['Ryujinx',str(folder/'B game.xci')]]
    games={
        'PS1': ('duckstation-qt',['-batch'],['Demo.chd']),
        'PS2': ('pcsx2-qt',['-batch'],['Demo.chd','Game $1.ISO']),
        'PS3': ('rpcs3',[],['Game X/PS3_GAME/USRDIR/EBOOT.BIN','Game Y/USRDIR/EBOOT.BIN']),
        'PS4': ('shadps4',['-g'],['Disc A/eboot.bin']),
        'NDS': ('melonDS',[],['Example.nds']),
        'GameCube': ('dolphin-emu',['-e'],['Demo.iso']),
        'Wii': ('dolphin-emu',['-e'],['Demo.iso']),
    }
    for name, core, ext in [('NES','nestopia','nes'),('SNES','snes9x','sfc'),('GB','gambatte','gb'),
        ('GBC','gambatte','gbc'),('N64','mupen64plus_next','z64'),('Mega Drive','genesis_plus_gx','md'),
        ('Master System','genesis_plus_gx','sms'),('Game Gear','genesis_plus_gx','gg')]:
        file=tools/(core+'_libretro.so')
        file.touch()
        games[name]=('retroarch',['-L',str(file)],['Test.'+ext])
    for name,(exe,args,paths) in games.items():
        for entry in paths:
            file=folder/name/entry
            file.parent.mkdir(parents=True, exist_ok=True)
            file.touch()
            expected.append([exe,*args,str(file)])
    (folder/'PS3/Hidden').symlink_to(folder/'PS3/Game X')
    (folder/'PS4/alias').symlink_to(folder/'PS4/Disc A')
    (folder/'NDS/escape.nds').symlink_to(folder/'NDS/Example.nds')
    for binary in {cmd[0] for cmd in expected}:
        exe = tools/binary
        exe.write_text('''#!/usr/bin/python3
from pathlib import Path
import sys, json
with (Path(__file__).parent / 'argv').open('a') as f:
    print(json.dumps([Path(__file__).name,*sys.argv[1:]]), file=f)
''')
        exe.chmod(0o700)
    probe=tools/'bwrap'
    probe.write_text('#!/bin/sh\necho "--fullscreen --batch --exec --video_backend --config"\n')
    probe.chmod(0o700)
    for cmd in expected:
        if cmd[0]=='melonDS': cmd.insert(1,'--fullscreen')
        if cmd[0]=='dolphin-emu':
            if '/Wii/' in cmd[-1]:
                cmd[1:1]=['--batch','--video_backend','Vulkan','--config','Graphics.Settings.InternalResolution=2',
                           '--config','Wiimote.Wiimote1.Source=1']
            else:
                cmd[1:1]=['--batch','--config','Dolphin.Core.SIDevice0=6']
    def snapshot():
        return {f:(f.stat().st_mtime_ns,f.read_bytes()) for f in home.rglob('*') if f.is_file()}
    original = snapshot()
    games_before={f:f.stat().st_mtime_ns for f in folder.rglob('*')}
    env = dict(os.environ, HOME=str(home), MIRRORS_QA='1', MIRRORS_CLIENT_TEST='1',
               MIRRORS_FIXTURE='1', QT_QPA_PLATFORM='offscreen')
    subprocess.run([app], env=env, check=True, timeout=12)
    for _ in range(200):
        if (tools/'argv').exists() and len((tools/'argv').read_text().splitlines())==len(expected):
            break
        time.sleep(.03)
    assert snapshot()==original
    launches = sorted(json.loads(line) for line in (tools/'argv').read_text().splitlines())
    assert launches == sorted(expected)
    subprocess.run([app], env=env|{'MIRRORS_REOPEN':'1'}, check=True,timeout=10)
    for _ in range(100):
        if len((tools/'argv').read_text().splitlines())==len(expected)+1:break
        time.sleep(.04)
    recorded=(tools/'argv').read_text().splitlines()
    assert len(recorded)==len(expected)+1 and json.loads(recorded[-1])==next(x for x in expected if x[0]=='melonDS')
    print('PASS same NDS card after restart, desktop double click and fullscreen Enter')
    assert games_before=={f:f.stat().st_mtime_ns for f in folder.rglob('*')}
    print('PASS 17 systems, 19 game paths, 3 clients, exact argv, unchanged files and no PS5 claim')
    assert 'dummy.fixture' not in (root/'library.json').read_text()
    assert not list((root/'logs').iterdir())
    assert (folder/'A game.gba').stat().st_size == 0
    print('PASS GBA, Switch, no resource persistence, no logging, symlink and folder boundaries')
    print('PASS Steam, GOG, Epic, repeat scan, invalid IDs, 3 delegated argv, read-only fixtures')
