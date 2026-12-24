"""Run a test-only Mirrors binary via the normal EXE entry point, with scoped process doubles."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from shutil import copy2

with tempfile.TemporaryDirectory() as td:
    root = Path(td)
    for name in ('bin', 'tools', 'samples', 'test dir', 'runners/Mock', 'prefixes/old'):
        (root / name).mkdir(parents=True)
    app = root / 'bin/mirrors'
    copy2(sys.argv[1], app)
    copy2("mirrors.svg",app.parent)
    exe = root / 'samples' / 'İzmir.  Oyun-1, "Test".exe'
    for name in (exe.name, 'Other.exe', 'Third.exe'):
        (root / 'samples' / name).touch()
    library = root / 'library.json'
    original = dict(format=1, settings={'lang': 1},
                    boxes=[dict(id='old', name='Old', runner='Mock', trash=False)],
                    games=[dict(id='legacy', name='Game', file=str(exe), box='old',
                                seconds=123, last=42, hot='')])
    library.write_text(json.dumps(original))
    tools = root / 'tools'
    for name in ('gamescope', 'mangohud', 'systemctl', '../runners/Mock/proton'):
        (tools / name).symlink_to('/usr/bin/true')
    (tools / 'systemd-run').write_text('''#!/usr/bin/python3
import os, sys
assert "--expand-environment=no" in sys.argv
command = sys.argv[sys.argv.index("--")+1:]
os.execv(command[0], command)
''')
    (tools / 'umu-run').write_text('''#!/usr/bin/python3
import json, os, sys, signal, time
if os.environ.get("MIRRORS_HANG"):
    if "Other.exe" not in sys.argv[1]:
        signal.signal(signal.SIGTERM, signal.SIG_IGN)
    time.sleep(16)
print(json.dumps([sys.argv[1:], os.getcwd(), {k:os.getenv(k) for k in (
    "GAME_TEST","DXVK_HUD","WINEPREFIX","PROTONPATH","PROTON_NO_FSYNC","PROTON_USE_WINED3D")}]))
''')
    for name in ('systemd-run', 'umu-run'):
        (tools / name).chmod(0o700)
    env = dict(os.environ, QT_QPA_PLATFORM='offscreen', MIRRORS_FIXTURE='1')
    env.pop('MIRRORS_QA', None)
    def run(*args, **extra):
        subprocess.run([app, *args], env=env | extra, check=True, timeout=12)
    def results():
        return json.loads((root / 'logs/legacy.log').read_text())
    run(exe)
    argv, cwd, data = results()
    assert argv == [str(exe)] and cwd == str(exe.parent) and not data['GAME_TEST']
    for action in ['hide','restore']:
        run(MIRRORS_QA='1', MIRRORS_VISIBILITY=action)
        saved=json.loads(library.read_text())
        assert len(saved['boxes'])==1 and saved['boxes'][0]['hidden']==(action=='hide')
        assert {g['box'] for g in saved['games']}=={'old'} and len(saved['games'])==2
        assert exe.read_bytes()==b'' and not any((root/'prefixes/old').iterdir())
    print('PASS shared prefix hide, restart, search, filters, TV exclusion, restore and untouched files')
    library.write_text(json.dumps(original))
    plugin=root/'plugins/diyalog-2.0.0'
    (plugin/'runtime/bin').mkdir(parents=True)
    (plugin/'installed').touch()
    (root/'plugins/diyalog-current').write_text('2.0.0')
    copy2(sys.executable, plugin/'runtime/bin/python3.13')
    launcher=plugin/'main.py'
    launcher.write_text("""#!/usr/bin/python3
import json, shutil, sys, time
from pathlib import Path
args=sys.argv[1:]
assert args[0]=='--translate' and 'fixture-only' not in str(args)
opts=dict(zip(args[1::2],args[2::2]))
assert opts['--source']=='ja' and opts['--target']=='tr'
assert json.loads(sys.stdin.readline())==dict(engine='deepl',consent=True,key='fixture-only:fx')
src=Path(opts['--input'])
dest=Path(opts['--output'])
print(json.dumps(dict(version=2,event='progress',message='Fixture 2/3')),flush=True)
time.sleep(.25)
dest.mkdir()
shutil.copy2(src,dest/src.name)
print(json.dumps(dict(version=2,event='done',report=dict(output=str(dest),source=str(src.parent),exe=src.name,pair='ja_tr',changed=2,skipped=1))))
""")
    import py_compile
    py_compile.compile(str(launcher),str(plugin/'main.pyc'),doraise=True)
    run(MIRRORS_QA='1', MIRRORS_TRANSLATE='1', MIRRORS_DECLINE='1')
    assert len(json.loads(library.read_text())['games'])==2
    library.write_text(json.dumps(original))
    print('PASS card settings, language selection, live progress, no launch on dismiss')
    run(MIRRORS_QA='1', MIRRORS_TRANSLATE='1')
    translated=next(g for g in json.loads(library.read_text())['games'] if g['id']!='legacy')
    test_args,_,test_env=json.loads((root/('logs/'+translated['id']+'.log')).read_text())
    assert test_args==[translated['file']] and test_env['WINEPREFIX']==str(root/'prefixes/old')
    assert exe.read_bytes()==b'' and not any((root/'prefixes/old').iterdir())
    print('PASS Diyalog argv, key over stdin, launch consent, separate copy in original prefix, changed EXE rejected')
    # Restore the pre-profile fixture for UI migration and save/apply checks.
    library.write_text(json.dumps(original))
    run(MIRRORS_QA='1')
    saved = json.loads(library.read_text())
    assert saved['format'] == 1 and len(saved['profiles']) == 1
    third = next(g for g in saved['games'] if g['name']=='Third')
    assert all(g['launch'] == saved['profiles']['My profile'] for g in saved['games'] if g!=third)
    assert third['box']=='old' and not third['launch']
    run(third['file'])
    argv, cwd, data = json.loads((root / ('logs/'+third['id']+'.log')).read_text())
    assert argv == [third['file'], '-prefix test'] and data['GAME_TEST']=='prefix'
    print("PASS prefix editor, saved inheritance, external move and EXE precedence")
    (app.parent/"worker.py").write_text("""
import signal, time, sys, json
if sys.argv[1] == 'catalog':
    print(json.dumps([dict(key='GE-Proton10-1-rev-abc', state='update')]))
else:
    signal.signal(signal.SIGTERM,signal.SIG_IGN)
    time.sleep(15)
""")
    run(MIRRORS_QA='1', MIRRORS_HANG='1')
    run(exe)
    argv, cwd, data = results()
    assert argv == [str(exe), '-a', 'Player One', '$HOME', '$(touch BAD)', '; touch BAD', '%command%']
    assert cwd == str(root / 'test dir') and not (Path(cwd) / 'BAD').exists()
    assert data == dict(GAME_TEST='one=two three', DXVK_HUD='fps', WINEPREFIX=str(root / 'prefixes/old'),
                        PROTONPATH=str(root / 'runners/Mock'), PROTON_NO_FSYNC='1', PROTON_USE_WINED3D='1')
    print('PASS legacy, 4 templates, UI save/apply, prefix seeding, move, 8 invalid env, 2 invalid cwd, missing tool, wrapper order, malformed settings, 2 EXE launches')

    for update in ({'format':2}, {'profiles':[]}, {'settings':True}, {'sources':{'bad':{}}},
                   {'games':[original['games'][0]|{'launch':{'args':123}}]},
                   {'games':original['games']*2}, {'boxes':original['boxes']*2}):
        broken=json.dumps(original|update)
        library.write_text(broken)
        rc=subprocess.run([app,exe],env=env,timeout=5).returncode
        assert rc==1 and library.read_text()==broken
    print('PASS 7 malformed-library cases rejected without rewrite')
