"""Opt-in release check with the real package and real online engines. Sends only the generated lines below.

python3 -I tests/diyalog_live.py Diyalog-2.0.0-linux-x86_64.zip
"""
from hashlib import sha256
import json
from pathlib import Path
import runpy
import subprocess
import sys
from tempfile import TemporaryDirectory


def message(*lines):
    return [dict(code=101, indent=0, parameters=['', 0, 0, 2, 'Harold'])] + [
        dict(code=401, indent=0, parameters=[s]) for s in lines]


with TemporaryDirectory(dir=Path.home()/'.cache') as tmp:
    root = Path(tmp)
    api = runpy.run_path('plugin.py')
    data = Path(sys.argv[1]).read_bytes()
    api['install'](root, ('2.0.0', 'v1.6.0', len(data), sha256(data).hexdigest()), Path(sys.argv[1]).open('rb'), notify=lambda _: None)
    plugin = root/'plugins/diyalog-2.0.0'
    (root/'games').mkdir()

    def run(game, name, engine, pair=('en', 'tr'), stop=False):
        dest = root/'games'/name
        command = [plugin/'runtime/bin/python3.13', '-IBS', plugin/'main.pyc', '--translate', '--input', game,
                   '--source', pair[0], '--target', pair[1], '--output', dest]
        with subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True) as p:
            p.stdin.write(json.dumps(dict(engine=engine, consent=True))+'\n')
            p.stdin.close()
            events = []
            for row in p.stdout:
                events.append(json.loads(row))
                if stop and events[-1].get('message', '').startswith('Godot • 2/'):
                    p.terminate()
                    break
        return dest, events[-1]

    rpg = root/'rpg'
    (rpg/'www/js').mkdir(parents=True)
    (rpg/'www/js/rpg_core.js').touch()
    (rpg/'www/data').mkdir()
    (rpg/'Game.exe').write_bytes(b'MZ')
    script = (message('I have been waiting for you since the', 'beginning of the last winter, \\N[1].') +
              message('Take this \\C[2]old key\\C[0]. You will need it.') +
              [dict(code=102, indent=0, parameters=[['Thank you', 'Leave me alone'], 1])] +
              [dict(code=402, indent=0, parameters=[0, 'Thank you'])] + [dict(code=0, indent=0, parameters=[])])
    (rpg/'www/data/System.json').write_text(json.dumps(dict(gameTitle='The Last Winter', terms=dict(commands=['Fight', 'Escape', 'Attack', 'Guard', None]))))
    (rpg/'www/data/Map001.json').write_text(json.dumps(dict(displayName='Frozen Harbor', events=[None, dict(pages=[dict(list=script)])])))
    for engine in ('bing', 'google', 'yandex', 'reverso'):
        name = 'translation-'+sha256(engine.encode()).hexdigest()[:14]
        dest, last = run(rpg/'Game.exe', name, engine)
        assert last['event'] == 'done', (engine, last)
        commands = json.loads((dest/'www/data/Map001.json').read_text())['events'][1]['pages'][0]['list']
        text = [c['parameters'][0] for c in commands if c['code'] == 401]
        assert len(text) == 3 and '\\N[1]' in text[0]+text[1] and text[2].count('\\C[') == 2 and all(text)
        assert commands[-2]['parameters'][1] == commands[-3]['parameters'][0][0] != 'Thank you'
        print('PASS', engine, last['report']['changed'], text, commands[-3]['parameters'][0],
              json.loads((dest/'www/data/System.json').read_text())['terms']['commands'])
    godot = root/'godot'
    godot.mkdir()
    (godot/'project.godot').touch()
    (godot/'Test.exe').touch()
    for part in 'abc':
        lines = [f'The {w} guard of tower {part} is asleep.' for w in ('first', 'second', 'third')]
        (godot/(part+'.tscn')).write_text('[gd_scene format=3]\n'+''.join(
            f'[node name="N{i}" type="Label"]\ntext = {json.dumps(s)}\n' for i, s in enumerate(lines)))
    name = 'translation-0123456789abcd'
    dest, _ = run(godot/'Test.exe', name, 'bing', stop=True)
    assert not dest.exists() and list((root/'state/diyalog/pending').glob('*/lines.sqlite'))
    dest, last = run(godot/'Test.exe', name, 'bing')
    assert last['event'] == 'done' and last['report']['reused'] >= 1 and last['report']['changed'] == 9
    assert not list((root/'state/diyalog/pending').iterdir())
    original = (godot/'a.tscn').read_bytes()
    assert (dest/'a.tscn').read_bytes() != original
    subprocess.run([plugin/'runtime/bin/python3.13', '-IBS', plugin/'main.pyc', '--undo', name], check=True, stdout=subprocess.DEVNULL)
    assert (dest/'a.tscn').read_bytes() == original
    print('PASS pause, resume from saved scenes, undo')
    for target in ('de', 'ja', 'zh', 'ru'):
        dest, last = run(godot/'Test.exe', 'translation-'+sha256(target.encode()).hexdigest()[:14], 'bing', ('en', target))
        assert last['event'] == 'done', last
        print('PASS', target, (dest/'a.tscn').read_text().splitlines()[2])
