"""Launcher scans and direct Steam game launches in a temporary home, with a fake Steam and Proton."""
import json
import os
from pathlib import Path
import sqlite3
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).parent))
from steam_files import appinfo_file, appinfo_shard, info, shortcuts

STEAM = """#!/usr/bin/python3
import os, sys, time
from pathlib import Path
home = Path.home()
with (home/'calls').open('a') as f: print('steam', *sys.argv[1:], file=f)
Path('/proc/self/comm').write_text('steam')
time.sleep(.5)
log = home/'.local/share/Steam/logs/connection_log.txt'
with log.open('a') as f: f.write("[2026-01-01 00:00:00] [Logging On, 4, 11] [1] RecvMsgClientLogOnResponse() : [U:1:1] 'OK'\\n")
time.sleep(20)
"""
# Writes down how it was started, in place of a game.
RECORD = """#!/usr/bin/python3
import json, os, sys
from pathlib import Path
keep = ('Steam', 'STEAM_COMPAT', 'SKIPPED')
with (Path.home()/'calls').open('a') as f:
    print(json.dumps(dict(run=sys.argv, cwd=os.getcwd(), env={k: v for k, v in os.environ.items() if k.startswith(keep)})), file=f)
if sys.argv[0].endswith('_v2-entry-point'): os.execv(sys.argv[3], sys.argv[3:])
"""

with tempfile.TemporaryDirectory() as temp:
    home = Path(temp)/'home'
    base = home/'.local/share/Steam'
    other = Path(temp)/'second disk/steamapps'
    tools = Path(temp)/'tools'
    common = base/'steamapps/common'
    for d in (base/'steamapps/compatdata/10/pfx/drive_c', other/'compatdata/20/pfx/drive_c', other/'common/Beta/bin', common/'Alpha',
              common/'Delta', common/'Epsilon', base/'steamapps/compatdata/70/pfx/drive_c/users/steamuser/AppData/LocalLow/Studio/Lost Game',
              base/'steamapps/compatdata/80/pfx/drive_c', base/'steamapps/compatdata/90', base/'logs', base/'config',
              base/'userdata/11/config', base/'userdata/22/config/grid', tools):
        d.mkdir(parents=True)
    (base/'steamapps/libraryfolders.vdf').write_text(f'"libraryfolders"\n{{\n"1"\n{{\n"path"\t\t"{other.parent}"\n}}\n}}')
    for apps, app, folder in ((base/'steamapps', 10, 'Alpha'), (base/'steamapps', 30, 'Gone'), (base/'steamapps', 40, 'Delta'),
                              (base/'steamapps', 50, 'Epsilon'), (other, 20, 'Beta')):
        (apps/f'appmanifest_{app}.acf').write_text(f'"AppState"\n{{\n"installdir"\t"{folder}"\n}}')
    (other/'compatdata/20/version').write_text('10.0-1\n')
    for f in (common/'Alpha/Alpha.exe', other/'common/Beta/bin/Beta.exe', common/'Delta/delta.x86_64', common/'Epsilon/Epsilon.exe',
              home/'Tool/Tool.exe', home/'Tool/native'):
        f.parent.mkdir(parents=True, exist_ok=True)
        f.touch()
    for folder in (common/'Proton - Experimental', common/'Proton 9.0 (Beta)', base/'compatibilitytools.d/GE'):
        folder.mkdir(parents=True)
        (folder/'proton').write_text(RECORD)
        (folder/'proton').chmod(0o700)
        (folder/'toolmanifest.vdf').write_text('"manifest"\n{\n"require_tool_appid" "4183110"\n}')
    (base/'compatibilitytools.d/GE/compatibilitytool.vdf').write_text(
        '"compatibilitytools"\n{\n"compat_tools"\n{\n"GE-1"\n{\n"install_path" "."\n"display_name" "GE One"\n}\n}\n}')
    box = common/'SteamLinuxRuntime_4'
    box.mkdir()
    (box/'_v2-entry-point').write_text(RECORD)
    (box/'_v2-entry-point').chmod(0o700)
    (base/'config/config.vdf').write_text('"InstallConfigStore"\n{\n"Software"\n{\n"Valve"\n{\n"Steam"\n{\n"CompatToolMapping"\n{\n'
                                          '"10"\n{\n"name" "GE-1"\n}\n}\n}\n}\n}\n}')
    games = {10: info('Alpha', ('Alpha.exe', 'windows', '-one "two three"')),
             20: info('Beta', ('beta.app', 'macos', ''), ('BIN\\beta.exe', 'windows', '')),
             40: info('Delta', ('Delta.exe', 'windows', ''), ('delta.x86_64', 'linux', '')),
             50: info('Epsilon', ('Epsilon.exe', 'windows', ''), ('Epsilon.exe', 'linux', '-vulkan')),
             80: info('Removed Game', ('x.exe', 'windows', ''))}
    (base/'appcache/appinfo').mkdir(parents=True)
    shard = base/'appcache/appinfo/appinfo_00.vdf'
    shard.write_bytes(appinfo_shard(games))
    art = base/'appcache/librarycache/20/abc/library_600x900.jpg'
    art.parent.mkdir(parents=True)
    art.touch()
    TOOL, NATIVE = 3000000001, 3000000002
    (base/'userdata/22/config/shortcuts.vdf').write_bytes(shortcuts([
        dict(appid=TOOL, AppName='My Tool', Exe=f'"{home}/Tool/Tool.exe"', StartDir=f'"{home}/Tool"', LaunchOptions=''),
        dict(appid=NATIVE, AppName='Script', Exe=f'"{home}/Tool/native"', StartDir='', LaunchOptions='')]))
    config = base/'userdata/22/config/localconfig.vdf'
    original = ('"UserLocalConfigStore"\n{\n\t"friends"\n\t{\n\t\t"note"\t\t"a \\"quoted\\" } brace \\\\ ş \udcff"\n\t}\n\t"Software"\n\t{\n'
                '\t\t"valve"\n\t\t{\n\t\t\t"Steam"\n\t\t\t{\n\t\t\t\t"apps"\n\t\t\t\t{\n\t\t\t\t\t"10"\n\t\t\t\t\t{\n'
                '\t\t\t\t\t\t"LastPlayed"\t\t"5"\n\t\t\t\t\t\t"LaunchOptions"\t\t"MODE=\\"x y\\" %command% -w"\n\t\t\t\t\t}\n'
                '\t\t\t\t\t"50"\n\t\t\t\t\t{\n\t\t\t\t\t\t"LaunchOptions"\t\t"STEAM_COMPAT_DATA_PATH=\\"' + str(other) + '/compatdata/20\\" %command%"\n'
                '\t\t\t\t\t}\n\t\t\t\t}\n\t\t\t}\n\t\t}\n\t}\n}\n').encode('utf-8', 'surrogateescape')
    config.write_bytes(original)
    old = base/'userdata/11/config/localconfig.vdf'
    old.write_text('"UserLocalConfigStore"\n{\n}\n')
    os.utime(old, (1, 1))
    steam = tools/'steam'
    steam.write_text(STEAM)
    steam.chmod(0o700)
    (tools/'systemd-run').write_text('#!/bin/bash\nwhile [[ $1 == --* ]]; do shift; done\n"$@" &\n')
    (tools/'systemd-run').chmod(0o700)
    # A separate PID namespace keeps the desktop's own Steam out of sight, and out of reach.
    jail = ['bwrap', '--dev-bind', '/', '/', '--unshare-pid', '--proc', '/proc', '--die-with-parent']
    env = dict(os.environ, HOME=str(home), PATH=f'{tools}:/usr/bin')
    script = str(Path('clients.py').resolve())

    def files():
        """Everything Steam owns, apart from its log and the prefixes."""
        return {f: f.read_bytes() for f in base.rglob('*') if f.is_file() and 'logs' not in f.parts and 'compatdata' not in f.parts}

    def scan():
        return json.loads(subprocess.run([*jail, sys.executable, '-IB', script, 'scan'], env=env, check=True,
                                         capture_output=True, text=True, timeout=12).stdout)

    def run(*args):
        (home/'calls').write_text('')
        p = subprocess.run([*jail, sys.executable, '-IB', script, 'run', *map(str, args)], env=env, capture_output=True, text=True, timeout=20)
        return p.returncode, p.stderr.strip(), (home/'calls').read_text().splitlines()

    before = files()
    result = scan()
    found = result['steam']
    assert set(found) == {'10', '20', '30', '40', '50', str(TOOL), str(NATIVE)}
    assert found['10']['options'] == 'MODE="x y" %command% -w' and found['10']['proton'] == 'GE One' and found['10']['prefix'] == '10'
    assert found['20'] == dict(options='', prefix='20', folder=str(other/'compatdata/20'), version='10.0-1', proton='Proton Experimental',
                               tool=str(common/'Proton - Experimental'), native=False, place=str(other/'common/Beta'), flatpak=False,
                               base=str(base), name='', art=str(art), library=str(other.parent),
                               exe=str(other/'common/Beta/bin/Beta.exe'), args='', cwd=''), found['20']
    assert not found['30']['folder'] and not found['30']['place'] and not found['30']['native']
    assert found['40']['native'] and not found['40']['exe']
    assert not found['50']['native'] and found['50']['exe'].endswith('Epsilon.exe') and found['50']['prefix'] == '20'
    tool = found[str(TOOL)]
    assert tool['name'] == 'My Tool' and tool['exe'] == str(home/'Tool/Tool.exe') and tool['cwd'] == str(home/'Tool') and not tool['native']
    assert found[str(NATIVE)]['native'] and not found[str(NATIVE)]['exe']
    assert [(o['id'], o['name']) for o in result['left']] == [('70', 'Lost Game'), ('80', 'Removed Game')]
    shard.unlink()
    for version in (40, 41):
        (base/'appcache/appinfo.vdf').write_bytes(appinfo_file(games, version))
        assert scan() == result, version
    for broken in (b'', b'\x29DV\x07', appinfo_file(games, 41)[:-90]):
        (base/'appcache/appinfo.vdf').write_bytes(broken)
        assert set(scan()['steam']) == set(found)
    (base/'appcache/appinfo.vdf').unlink()
    shard.write_bytes(before[shard])
    print('PASS Steam games, added programs, Linux versions, own Protons and prefixes of removed games, three appinfo formats')

    code, problem, calls = run(10, other/'compatdata/20', '', '-extra', 'a b')
    assert not code, problem
    assert calls[0] == 'steam -silent'
    outer, inner = map(json.loads, calls[1:])
    ge = str(base/'compatibilitytools.d/GE')
    launched = [ge+'/proton', 'waitforexitandrun', str(common/'Alpha/Alpha.exe'), '-one', 'two three', '-extra', 'a b']
    assert outer['run'] == [str(box/'_v2-entry-point'), '--verb=waitforexitandrun', '--', *launched] and inner['run'] == launched
    assert inner['cwd'] == str(common/'Alpha')
    assert inner['env']['STEAM_COMPAT_DATA_PATH'] == str(other/'compatdata/20') and inner['env']['SteamAppId'] == '10'
    assert inner['env']['STEAM_COMPAT_CLIENT_INSTALL_PATH'] == str(base)
    # An added program needs no Steam. Its own prefix is created where Steam would create it.
    made = base/f'steamapps/compatdata/{TOOL}'
    code, problem, calls = run(TOOL, '', common/'Proton 9.0 (Beta)')
    inner = json.loads(calls[1])
    assert not code and len(calls) == 2 and made.is_dir() and inner['cwd'] == str(home/'Tool')
    assert inner['run'][0] == str(common/'Proton 9.0 (Beta)/proton') and inner['env']['STEAM_COMPAT_DATA_PATH'] == str(made)
    assert inner['env']['SteamGameId'] == str(TOOL << 32 | 0x02000000)
    for args, why in (((40, '', ''), 'exe'), ((99, '', ''), 'exe'), ((10, other/'compatdata/77', ''), 'prefix'), ((10, 'relative', ''), 'prefix'),
                      ((10, '', '/nowhere'), 'proton')):
        assert run(*args) == (1, 'Mirrors: '+why, []), args
    (box/'_v2-entry-point').chmod(0o600)
    assert run(10, '', '')[1] == 'Mirrors: runtime SteamLinuxRuntime_4'
    (box/'_v2-entry-point').chmod(0o700)
    assert files() == before
    print('PASS launch in a chosen prefix and Proton, own prefix, refusals, and not one Steam file changed')

    data = home/'.local/share/lutris'
    data.mkdir()
    db = sqlite3.connect(data/'pga.db')
    db.execute('create table games (id integer, name text, service text, installed integer, runner text)')
    db.executemany('insert into games values (?,?,?,?,?)', [(1, 'Lute', None, 1, 'linux'), (2, 'Off', None, 0, 'wine'), (3, 'Dup', 'steam', 1, 'steam')])
    db.commit()
    db.close()
    heroic = home/'.config/heroic'
    for d in ('sideload_apps', 'store_cache', 'nile_config/nile'):
        (heroic/d).mkdir(parents=True)
    (heroic/'sideload_apps/library.json').write_text(json.dumps(dict(games=[dict(app_name='s1', title='Side', is_installed=True)])))
    (heroic/'store_cache/nile_library.json').write_text(json.dumps(dict(library=[dict(app_name='amzn1.x', title='Prime')])))
    (heroic/'nile_config/nile/installed.json').write_text(json.dumps([dict(id='amzn1.x', path='/x')]))
    prefix = home/'.wine'
    for f in ('drive_c/Game/Play.exe', 'drive_c/Game/unins000.exe', 'drive_c/windows/notepad.exe', 'system.reg'):
        (prefix/f).parent.mkdir(parents=True, exist_ok=True)
        (prefix/f).touch()
    result = scan()
    assert [(g['source'], g['target'], g['name']) for g in result['games']] == [
        ('Lutris', '1', 'Lute'), ('Heroic', 's1', 'Side'), ('Amazon', 'amzn1.x', 'Prime')]
    assert [g.get('native', False) for g in result['games']] == [True, False, False]
    assert result['wine'] == [dict(file=str(prefix/'drive_c/Game/Play.exe'), prefix=str(prefix))]
    (data/'pga.db').write_bytes(b'broken')
    (heroic/'sideload_apps/library.json').write_text('[')
    assert [g['source'] for g in scan()['games']] == ['Amazon']
    print('PASS Lutris, Heroic, Amazon and Wine scans with damaged files')
