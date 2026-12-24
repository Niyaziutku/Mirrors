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
    art = steam/'appcache/librarycache'
    for ident, size, color in ((10, (600, 900), '#7b3fd1'), (20, (460, 215), '#c2452d'), (40, (600, 900), '#1f7a5c')):
        (art/str(ident)).mkdir(parents=True)
        target = art/str(ident)/('library_600x900.jpg' if size[0] == 600 else 'header.jpg')
        if not os.getenv('SHOT_PLAIN'):  # documentation pictures use the drawn covers
            target.write_bytes(picture(*size, bytes.fromhex(color[1:])))
    (steam/'userdata/22/config/localconfig.vdf').write_text(
        '"UserLocalConfigStore"\n{\n"Software"\n{\n"Valve"\n{\n"Steam"\n{\n"apps"\n{\n"10"\n{\n}\n}\n}\n}\n}\n}\n')
    db = sqlite3.connect(home/'.local/share/lutris/pga.db')
    db.execute('create table games (id integer, name text, service text, installed integer)')
    db.execute("insert into games values (1, 'Lantern', null, 1)")
    db.commit()
    db.close()
    for f in ('drive_c/Apps/Paint/Paint.exe', 'drive_c/Apps/Tool.exe', 'system.reg'):
        (home/'.wine'/f).parent.mkdir(parents=True, exist_ok=True)
        (home/'.wine'/f).touch()
    for tool in ('wine', 'steam', 'lutris', 'gamemoderun'):
        (root/'tools'/tool).write_text('#!/usr/bin/python3\nimport json,os,sys\nfrom pathlib import Path\n'
                                       'open(Path(__file__).parent/"calls","a").write(json.dumps([Path(__file__).name,sys.argv[1:],os.getenv("WINEPREFIX"),os.getcwd()])+"\\n")\n')
        (root/'tools'/tool).chmod(0o700)
    (root/'library.json').write_text(json.dumps(dict(format=1, boxes=[], games=[], settings=dict(lang=int(os.getenv('SHOT_LANG', '1')), covers=False))))
    env = dict(os.environ, HOME=str(home), QT_QPA_PLATFORM='offscreen', MIRRORS_QA='1', MIRRORS_STEAM_UI='1', MIRRORS_FIXTURE='1', QT_FORCE_STDERR_LOGGING='1',
               PATH=f'{root}/tools:/usr/bin')
    for name in ('XDG_DATA_HOME', 'XDG_CONFIG_HOME'):
        env.pop(name, None)
    subprocess.run(['bwrap', '--dev-bind', '/', '/', '--unshare-pid', '--proc', '/proc', '--die-with-parent', root/'bin/mirrors'],
                   env=env, check=True, timeout=45)
    calls = [json.loads(x) for x in (root/'tools/calls').read_text().splitlines()]
    tool = home/'.wine/drive_c/Apps/Tool.exe'
    assert calls == [['wine', [str(tool)], str(home/'.wine'), str(tool.parent)]], calls
    if shots := os.getenv('MIRRORS_SHOTS'):
        for f in ('steam', 'steam-shared', 'steam-options', 'wine', 'launch', 'launch-bad'):
            copy2(root/f'{f}.png', shots)
    print('PASS Wine program opens in its own prefix, desktop Steam untouched')
