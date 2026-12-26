"""Drive the Steam part of the library with a temporary home. The desktop's Steam is never visible to it."""
import json
import os
from pathlib import Path
from shutil import copy2
import sqlite3
import subprocess
import sys
import struct
import tempfile
import zlib


sys.path.insert(0, str(Path(__file__).parent))
from steam_files import appinfo_shard, info, shortcuts


def picture(w, h, color):
    """A PNG with a disc and a dark foot, so that cropping is visible."""
    rows = []
    for y in range(h):
        row = bytearray(color*w if y < h*.8 else b'\x14\x16\x1f'*w)
        half = (min(w, h)/3)**2-(y-h/2)**2
        if half > 0:
            x = int(half**.5)
            row[(w//2-x)*3:(w//2+x)*3] = b'\xff\xe9\xb8'*(2*x)
        rows.append(b'\0'+row)
    part = lambda kind, data: struct.pack('>I', len(data))+kind+data+struct.pack('>I', zlib.crc32(kind+data))
    return (b'\x89PNG\r\n\x1a\n'+part(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) +
            part(b'IDAT', zlib.compress(b''.join(rows)))+part(b'IEND', b''))


with tempfile.TemporaryDirectory() as temp:
    root = Path(temp)/'app'
    home = Path(temp)/'home'
    steam = home/'.local/share/Steam'
    for d in (root/'bin', root/'tools', root/'samples', root/'runners/GE-Proton10-1', steam/'steamapps',
              steam/'userdata/22/config', home/'.local/share/lutris'):
        d.mkdir(parents=True)
    copy2(sys.argv[1], root/'bin/mirrors')
    for f in ('mirrors.svg', 'clients.py', 'worker.py'):
        copy2(f, root/'bin')
    (root/'runners/GE-Proton10-1/proton').symlink_to('/usr/bin/true')
    for n in ('Neon Drift', 'Signal'):
        (root/f'samples/{n}.exe').touch()
    names = {10: 'Hollow Skies', 20: 'Velocity', 30: 'Native Garden', 40: 'Outpost'}
    for ident, name in names.items():
        (steam/f'steamapps/appmanifest_{ident}.acf').write_text(
            f'"AppState"\n{{\n"appid" "{ident}"\n"name" "{name}"\n"StateFlags" "4"\n"installdir" "{name}"\n}}')
        if ident != 30:
            (steam/f'steamapps/compatdata/{ident}/pfx/drive_c').mkdir(parents=True)
            (steam/f'steamapps/compatdata/{ident}/version').write_text('10.0-1' if ident != 40 else '9.0-4')
        (steam/f'steamapps/common/{name}').mkdir(parents=True)
        (steam/f'steamapps/common/{name}/{"game.x86_64" if ident == 30 else "game.exe"}').touch()
    # Two programs the player added to Steam, and a prefix whose game was removed.
    (steam/'userdata/22/config/shortcuts.vdf').write_bytes(shortcuts([
        dict(appid=3000000001, AppName='Pixel Editor', Exe=f'"{home}/Editor/Editor.exe"', StartDir='', LaunchOptions=''),
        dict(appid=3000000002, AppName='Backup', Exe='"/usr/bin/true"', StartDir='', LaunchOptions='')]))
    (home/'Editor').mkdir()
    (home/'Editor/Editor.exe').touch()
    (steam/'steamapps/compatdata/50/pfx/drive_c/users/steamuser/Saved Games/Old Kingdom').mkdir(parents=True)
    (steam/'appcache/appinfo').mkdir(parents=True)
    (steam/'appcache/appinfo/appinfo_00.vdf').write_bytes(appinfo_shard(
        {i: info(n, ('game.x86_64', 'linux', '') if i == 30 else ('game.exe', 'windows', '')) for i, n in names.items()}))
    for folder in ('Proton - Experimental', 'Proton Hotfix'):
        (steam/'steamapps/common'/folder).mkdir(parents=True)
        (steam/'steamapps/common'/folder/'proton').write_text('#!/usr/bin/python3\nimport json,os,sys\nfrom pathlib import Path\n'
            f'open("{root}/tools/calls","a").write(json.dumps(["proton",Path(__file__).parent.name,sys.argv[1:],os.getenv("STEAM_COMPAT_DATA_PATH"),os.getenv("DXVK_HUD")])+"\\n")\n')
        (steam/'steamapps/common'/folder/'proton').chmod(0o700)
    art = steam/'appcache/librarycache'
    for ident, size, color in ((10, (600, 900), '#7b3fd1'), (20, (460, 215), '#c2452d'), (40, (600, 900), '#1f7a5c')):
        (art/str(ident)).mkdir(parents=True)
        target = art/str(ident)/('library_600x900.jpg' if size[0] == 600 else 'header.jpg')
        if not os.getenv('SHOT_PLAIN'):  # documentation pictures use the drawn covers
            target.write_bytes(picture(*size, bytes.fromhex(color[1:])))
    (steam/'userdata/22/config/localconfig.vdf').write_text(
        '"UserLocalConfigStore"\n{\n"Software"\n{\n"Valve"\n{\n"Steam"\n{\n"apps"\n{\n"10"\n{\n"LaunchOptions" "DXVK_HUD=fps %command% -w"\n}\n}\n}\n}\n}\n}\n')
    db = sqlite3.connect(home/'.local/share/lutris/pga.db')
    db.execute('create table games (id integer, name text, service text, installed integer, runner text)')
    db.execute("insert into games values (1, 'Lantern', null, 1, 'linux')")
    db.commit()
    db.close()
    for f in ('drive_c/Apps/Paint/Paint.exe', 'drive_c/Apps/Tool.exe', 'system.reg'):
        (home/'.wine'/f).parent.mkdir(parents=True, exist_ok=True)
        (home/'.wine'/f).touch()
    (root/'tools/systemctl').symlink_to('/usr/bin/true')
    (root/'tools/systemd-run').write_text('#!/bin/bash\nwhile [[ $1 != -- ]]; do shift; done\nshift\n"$@"\n')
    (root/'tools/systemd-run').chmod(0o700)
    for tool in ('wine', 'steam', 'lutris', 'gamemoderun'):
        (root/'tools'/tool).write_text('#!/usr/bin/python3\nimport json,os,sys\nfrom pathlib import Path\n'
                                       'open(Path(__file__).parent/"calls","a").write(json.dumps([Path(__file__).name,sys.argv[1:],os.getenv("WINEPREFIX"),os.getcwd()])+"\\n")\n')
        (root/'tools'/tool).chmod(0o700)
    (root/'library.json').write_text(json.dumps(dict(format=1, boxes=[], games=[], settings=dict(lang=int(os.getenv('SHOT_LANG', '1')), covers=False))))
    env = dict(os.environ, HOME=str(home), QT_QPA_PLATFORM='offscreen', MIRRORS_QA='1', MIRRORS_STEAM_UI='1', MIRRORS_FIXTURE='1', QT_FORCE_STDERR_LOGGING='1',
               PATH=f'{root}/tools:/usr/bin')
    for name in ('XDG_DATA_HOME', 'XDG_CONFIG_HOME'):
        env.pop(name, None)
    before = {f: f.read_bytes() for f in steam.rglob('*') if f.is_file()}
    # A client that is already open, so that nothing waits for a sign-in.
    fake = 'import subprocess,sys,time\np=subprocess.Popen([sys.executable,"-c","open(\'/proc/self/comm\',\'w\').write(\'steam\');import time;time.sleep(60)","x"])\nsys.exit(subprocess.call(sys.argv[1:]))'
    subprocess.run(['bwrap', '--dev-bind', '/', '/', '--unshare-pid', '--proc', '/proc', '--die-with-parent', sys.executable, '-c', fake, root/'bin/mirrors'],
                   env=env, check=True, timeout=45)
    assert {f: f.read_bytes() for f in steam.rglob('*') if f.is_file()} == before
    calls = [json.loads(x) for x in (root/'tools/calls').read_text().splitlines()]
    tool = home/'.wine/drive_c/Apps/Tool.exe'
    data = steam/'steamapps/compatdata'
    game = str(steam/'steamapps/common/Hollow Skies/game.exe')
    protons = [c for c in calls if c[0] == 'proton']
    assert protons[0] == ['proton', 'Proton - Experimental', ['waitforexitandrun', game, '-w'], str(data/'20'), 'fps'], protons
    assert protons[1][1:] == ['Proton Hotfix', ['waitforexitandrun', game, '-w'], str(data/'20'), 'fps'], protons
    assert protons[2][3].startswith(str(root/'prefixes/')) and len(protons) == 3, protons
    others = [c[:2] for c in calls if c[0] != 'proton']
    assert others == [['steam', ['steam://gameproperties/30']], ['steam', ['-applaunch', '10']],
                      ['steam', [f'steam://rungameid/{3000000001 << 32 | 0x02000000}']], ['wine', [str(tool)]]], others
    if shots := os.getenv('MIRRORS_SHOTS'):
        for f in ('steam', 'steam-shared', 'steam-linux', 'steam-old', 'wine', 'launch', 'launch-bad'):
            copy2(root/f'{f}.png', shots)
    print('PASS launches in the chosen prefix and Proton, Steam files unchanged, Wine program in its own prefix')
