"""Steam launch option edits and launcher scans in a temporary home, with a fake Steam process."""
import json
import os
from pathlib import Path
import sqlite3
import subprocess
import sys
import tempfile
import time

FAKE = '''#!/usr/bin/python3
"""Holds the settings in memory and writes them back on exit, as the real client does."""
import os, signal, sys, time
from pathlib import Path
home = Path.home()
pid = home/'steam.pid'
with (home/'calls').open('a') as f: print(*sys.argv[1:], file=f)
if '-shutdown' in sys.argv:
    os.kill(int(pid.read_text()), signal.SIGTERM); sys.exit()
Path('/proc/self/comm').write_text('steam')
config = next(home.glob('.local/share/Steam/userdata/22/config/localconfig.vdf'))
text = config.read_bytes()
def leave(*_):
    time.sleep(.3); config.write_bytes(text); pid.unlink(); os._exit(0)
signal.signal(signal.SIGTERM, leave)
pid.write_text(str(os.getpid()))
time.sleep(25)
'''

with tempfile.TemporaryDirectory() as temp:
    home = Path(temp)/'home'
    base = home/'.local/share/Steam'
    other = Path(temp)/'second disk/steamapps'
    tools = Path(temp)/'tools'
    for d in (base/'steamapps/compatdata/10/pfx/drive_c', other/'compatdata/20/pfx/drive_c', other/'common/Beta',
              base/'userdata/11/config', base/'userdata/22/config', tools):
        d.mkdir(parents=True)
    (base/'steamapps/libraryfolders.vdf').write_text(f'"libraryfolders"\n{{\n"1"\n{{\n"path"\t\t"{other.parent}"\n}}\n}}')
    (base/'steamapps/appmanifest_10.acf').write_text('"AppState"\n{\n"installdir"\t"Alpha"\n}')
    (base/'steamapps/appmanifest_30.acf').write_text('"AppState"\n{\n"installdir"\t"Gone"\n}')
    (other/'appmanifest_20.acf').write_text('"AppState"\n{\n"installdir"\t"Beta"\n}')
    (other/'compatdata/20/version').write_text('10.0-1\n')
    art = base/'appcache/librarycache/20/abc/library_600x900.jpg'
    art.parent.mkdir(parents=True)
    art.touch()
    config = base/'userdata/22/config/localconfig.vdf'
    original = ('"UserLocalConfigStore"\n{\n\t"friends"\n\t{\n\t\t"note"\t\t"a \\"quoted\\" } brace \\\\ ş \udcff"\n\t}\n\t"Software"\n\t{\n'
                '\t\t"valve"\n\t\t{\n\t\t\t"Steam"\n\t\t\t{\n\t\t\t\t"apps"\n\t\t\t\t{\n\t\t\t\t\t"10"\n\t\t\t\t\t{\n'
                '\t\t\t\t\t\t"LastPlayed"\t\t"5"\n\t\t\t\t\t\t"LaunchOptions"\t\t"MODE=\\"x y\\" %command% -w"\n\t\t\t\t\t}\n'
                '\t\t\t\t\t"20"\n\t\t\t\t\t{\n\t\t\t\t\t\t"LastPlayed"\t\t"7"\n\t\t\t\t\t}\n\t\t\t\t}\n\t\t\t}\n\t\t}\n\t}\n}\n').encode('utf-8', 'surrogateescape')
    config.write_bytes(original)
    old = base/'userdata/11/config/localconfig.vdf'
    old.write_bytes(original)
    os.utime(old, (1, 1))
    steam = tools/'steam'
    steam.write_text(FAKE)
    steam.chmod(0o700)
    # A separate PID namespace keeps the desktop's own Steam out of sight, and out of reach.
    jail = ['bwrap', '--dev-bind', '/', '/', '--unshare-pid', '--proc', '/proc', '--die-with-parent']
    env = dict(os.environ, HOME=str(home), PATH=f'{tools}:/usr/bin')
    script = str(Path('clients.py').resolve())

    def scan():
        return json.loads(subprocess.run([*jail, sys.executable, '-IB', script, 'scan'], env=env, check=True,
                                         capture_output=True, text=True, timeout=12).stdout)

    def edit(**request):
        return json.loads(subprocess.run([*jail, sys.executable, '-IB', script, 'steam'], env=env, check=True, text=True,
                                         input=json.dumps(request)+'\n', capture_output=True, timeout=12).stdout)

    found = scan()['steam']
    assert set(found) == {'10', '20', '30'} and found['10']['options'] == 'MODE="x y" %command% -w'
    assert found['20'] == dict(options='', prefix='20', folder=str(other/'compatdata/20'), proton='10.0-1',
                               place=str(other/'common/Beta'), art=str(art), editable=True, flatpak=False)
    assert not found['30']['folder'] and not found['30']['place']
    shared = f'STEAM_COMPAT_DATA_PATH="{other}/compatdata/20" MODE="x y" %command% -w'
    assert edit(app='10', prefix='20') == dict(ok=True, options=shared)
    assert scan()['steam']['10']['prefix'] == '20'
    assert config.with_name('localconfig.vdf.mirrors').read_bytes() == original and old.read_bytes() == original
    assert edit(app='10', prefix='10')['options'] == 'MODE="x y" %command% -w' and config.read_bytes() == original
    # An app without options, and one Steam has no entry for yet.
    assert edit(app='20', prefix='10')['ok'] and scan()['steam']['20']['prefix'] == '10'
    assert edit(app='20', prefix='')['options'] == ''
    assert edit(app='30', options='-a "b c" \\ x')['ok'] and scan()['steam']['30']['options'] == '-a "b c" \\ x'
    config.write_bytes(original)
    for request, why in [(dict(app='10', prefix='30'), 'prefix'), (dict(app='99', prefix='10'), 'account'),
                         (dict(app='../1', prefix='10'), 'app'), (dict(app='10', options='a\nb'), 'options'), ({}, 'file')]:
        assert edit(**request) == dict(error=why), request
    assert config.read_bytes() == original
    config.write_bytes(original[:-3])
    assert edit(app='10', prefix='20') == dict(error='format') and config.read_bytes() == original[:-3]
    assert not scan()['steam']['10']['editable']
    config.write_bytes(original)
    print('PASS Steam prefix sharing, own prefix, launch options, second library, backup, untouched bytes and refusals')

    # With Steam open: it must close first, keep the edit and come back.
    script_open = '''
import json, subprocess, sys, time
from pathlib import Path
home = Path.home()
subprocess.Popen(['steam'])
while not (home/'steam.pid').exists(): time.sleep(.05)
if sys.argv[2] == 'game':
    game = subprocess.Popen(['/usr/bin/python3', '-c', "open('/proc/self/comm','w').write('reaper'); import time; time.sleep(20)", 'SteamLaunch'])
    time.sleep(.5)
out = subprocess.run([sys.executable, '-IB', sys.argv[1], 'steam'], input=json.dumps(dict(app='10', prefix='20'))+'\\n', text=True, capture_output=True).stdout
if sys.argv[2] != 'game':
    while not (home/'steam.pid').exists(): time.sleep(.05)
print(out)
'''
    def opened(kind):
        (home/'steam.pid').unlink(missing_ok=True)
        (home/'calls').unlink(missing_ok=True)
        return json.loads(subprocess.run([*jail, sys.executable, '-c', script_open, script, kind], env=env, check=True,
                                         capture_output=True, text=True, timeout=12).stdout)
    assert opened('game') == dict(error='game') and config.read_bytes() == original
    assert (home/'calls').read_text() == '\n'
    assert opened('idle') == dict(ok=True, options=shared) and scan()['steam']['10']['prefix'] == '20'
    assert (home/'calls').read_text() == '\n-shutdown\n\n'
    print('PASS open Steam closes before the edit and restarts, a running game is never interrupted')

    data = home/'.local/share/lutris'
    data.mkdir()
    db = sqlite3.connect(data/'pga.db')
    db.execute('create table games (id integer, name text, service text, installed integer)')
    db.executemany('insert into games values (?,?,?,?)', [(1, 'Lute', None, 1), (2, 'Off', None, 0), (3, 'Dup', 'steam', 1)])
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
    assert result['wine'] == [dict(file=str(prefix/'drive_c/Game/Play.exe'), prefix=str(prefix))]
    (data/'pga.db').write_bytes(b'broken')
    (heroic/'sideload_apps/library.json').write_text('[')
    assert [g['source'] for g in scan()['games']] == ['Amazon']
    print('PASS Lutris, Heroic, Amazon and Wine scans with damaged files')
