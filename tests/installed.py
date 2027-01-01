"""Installer results: shortcuts, uninstall list, new files, other drives, repeats and damaged data."""
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import time


def lnk(target, wide=False):
    """A minimal shell link, with an item list in front of the path block as Windows writes it."""
    head = 0x24 if wide else 0x1c
    base = target.encode('cp1254', 'replace')+b'\0'
    extra = (target+'\0').encode('utf-16le') if wide else b''
    info = struct.pack('<7I', 0, head, 1, 0, head, 0, head+len(base)-1)
    if wide:
        info += struct.pack('<2I', head+len(base), head+len(base)+len(extra)-2)
    block = info+base+extra
    block = struct.pack('<I', len(block))+block[4:]
    return b'L\0\0\0'+bytes(16)+struct.pack('<I', 3)+bytes(52)+struct.pack('<H', 6)+b'\4\0ab\0\0'+block


with tempfile.TemporaryDirectory() as temp:
    home = Path(temp)/'home'
    prefix = home/'prefixes/p'
    drive = prefix/'drive_c'
    downloads = home/'Downloads'
    for d in (drive, prefix/'dosdevices', downloads):
        d.mkdir(parents=True)
    (prefix/'dosdevices/c:').symlink_to('../drive_c')
    (prefix/'dosdevices/z:').symlink_to('/')

    def put(path, data=b''):
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
        os.utime(path, (1, 1))  # installers keep old dates
        return path

    def run(since, *started):
        out = subprocess.run([sys.executable, '-IB', 'installed.py', prefix, str(since), *map(str, started)],
                             env=dict(os.environ, HOME=str(home)), check=True, capture_output=True, text=True, timeout=20)
        o = json.loads(out.stdout)
        return o['setup'], [Path(p['file']) for p in o['programs']]

    setup = put(downloads/'game_1.2.exe', b'MZ'+bytes(9000)+b'Inno Setup')
    sfx = put(downloads/'pack/thing.exe', b'MZ'+bytes(90)+'WinRAR SFX'.encode('utf-16le'))
    portable = put(downloads/'play.exe', b'MZ')
    put(drive/'Program Files (x86)/Steam/steam.exe')
    put(drive/'windows/notepad2.exe')
    old = put(drive/'Old/Old.exe')
    time.sleep(1.1)
    start = time.time()-.02
    assert run(start, portable) == (False, [])
    time.sleep(.05)

    # The usual case: tools beside the game, and a Start menu shortcut that points at the game.
    game = put(drive/'Program Files/Çok Güzel Oyun/bin/cgo.exe')
    others = [put(drive/'Program Files/Çok Güzel Oyun'/n, bytes(500)) for n in ('Config.exe', 'Level Editor.exe', 'extra.exe')]
    put(drive/'Program Files/Çok Güzel Oyun/unins000.exe')
    put(drive/'users/steamuser/Temp/is-1.tmp/x.exe')
    menu = drive/'users/steamuser/AppData/Roaming/Microsoft/Windows/Start Menu/Programs/Oyun'
    put(menu/'Oyun.lnk', lnk(r'C:\program files\Çok Güzel Oyun\BIN\cgo.exe', True))
    put(menu/'Uninstall Oyun.lnk', lnk(r'C:\Program Files\Çok Güzel Oyun\unins000.exe'))
    put(menu/'broken.lnk', b'L\0\0\0'+bytes(30))
    ok, found = run(start, setup)
    assert ok and found[0] == game and set(found) == {game, *others}, found
    assert run(start, portable) == (False, found)
    # Nothing new: a repeated setup still shows what is there, a game does not ask again.
    assert set(run(time.time()+5, setup)[1]) == {game, *others, old}
    assert run(time.time()+5, portable)[1] == []
    assert set(run(0)[1]) == {game, *others, old} and run(0)[1][0] == game
    print('PASS installer signature, shortcut first, helpers filtered, repeated setup and manual search')

    # Outside C:, known only from the uninstall list.
    (menu/'Oyun.lnk').unlink()
    time.sleep(.05)
    start = time.time()-.02
    time.sleep(.05)
    far = put(home/'disk/games/Far Away/run.exe')
    reg = r'[Software\\Wow6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Far_is1] '
    win = 'Z:'+str(far.parent).replace('/', '\\\\')
    (prefix/'system.reg').write_text(f'WINE REGISTRY Version 2\n\n{reg}{int(time.time())+1}\n#time=1\n"DisplayName"="Far Away"\n"InstallLocation"="{win}\\\\"\n\n[Other] 5\n')
    assert run(start, setup)[1] == [far]
    (prefix/'system.reg').write_text(f'{reg}{int(time.time())+1}\n"DisplayIcon"="\\"{win}\\\\run.exe\\",0"\n"InstallLocation"="Z:\\\\"\n')
    assert run(start, setup)[1] == [far]
    (prefix/'system.reg').write_text(f'{reg}5\n"InstallLocation"="{win}"\n')
    # A self-extracting file unpacks beside itself. An ordinary game's folder is never searched.
    time.sleep(.05)
    start = time.time()-.02
    time.sleep(.05)
    beside = put(downloads/'pack/Thing/Thing.exe')
    assert run(start, sfx)[1] == [beside] and run(start, portable)[1] == []
    print('PASS other drives, uninstall list, self-extracting archives and old entries')

    (prefix/'system.reg').write_bytes(b'\xff\xfe[Software')
    (drive/'loop').symlink_to(drive)
    assert run(0)[0] is False
    prefix = home/'missing'
    assert run(start, setup) == (True, [])
    print('PASS damaged registry, link loops and a missing prefix')

    # While the setup runs only shortcuts count, and the end result is the same program.
    def call(*args):
        out = subprocess.run([sys.executable, '-IB', 'installed.py', *map(str, args)], capture_output=True, text=True, timeout=20)
        return json.loads(out.stdout.splitlines()[-1]) if not out.returncode else None
    prefix = home/'prefixes/live'
    drive = prefix/'drive_c'
    lamp = put(drive/'Games/Lamp/Lamp.exe', b'MZ')
    start = time.time()-5
    assert call('live', prefix, start, portable) == dict(setup=False, programs=[])
    assert call('live', prefix, start, setup) == dict(setup=True, programs=[])
    put(drive/'users/steamuser/Desktop/Lamp.lnk', lnk('C:\\Games\\Lamp\\Lamp.exe'))
    assert [r['file'] for r in call('live', prefix, start, setup)['programs']] == [str(lamp)]
    print('PASS setup that is still open')

    # Folders and files move in whole, keep their dates and never leave the prefix.
    pack = home/'My Game'
    put(pack/'Tools/Config.exe', b'MZ')
    put(pack/'Engine/Binaries/Win64/CrashReportClient.exe', b'MZ')
    main = put(pack/'MyGame.exe', b'MZ')
    save = put(home/'save.dat', b'new')
    games = drive/'Games'
    got = [Path(r['file']) for r in call('place', prefix, games, 'copy', pack, save)['programs']]
    assert got == [games/'My Game/MyGame.exe', games/'My Game/Tools/Config.exe'] and (games/'save.dat').stat().st_mtime == 1
    assert main.is_file() and not list(games.glob('.mirrors-*'))
    save.write_bytes(b'newer')
    (games/'My Game/extra.txt').write_text('mine')
    assert call('place', prefix, games, 'copy', save, pack) and (games/'save.dat').read_bytes() == b'newer' and (games/'My Game/extra.txt').exists()
    linked = call('place', prefix, drive, 'link', pack)['programs']
    assert (drive/'My Game').is_symlink() and linked[0]['file'] == str(main)
    outside = home/'outside'
    outside.mkdir()
    (drive/'trap').symlink_to(outside)
    (games/'link.dat').symlink_to(home/'precious')
    put(home/'precious', b'keep')
    put(home/'x/link.dat', b'evil')
    for bad in ((drive/'trap', save), (outside, save), (prefix, save), (games, home), (games, home/'x/link.dat'), (games, home/'nothing')):
        assert call('place', prefix, bad[0], 'copy', bad[1]) is None, bad
    assert not list(outside.iterdir()) and (home/'precious').read_bytes() == b'keep' and not list(games.glob('.mirrors-*'))
    print('PASS folders and files into a prefix, merging, links and no way out')
