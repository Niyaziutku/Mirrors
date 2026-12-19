from pathlib import Path
from tempfile import TemporaryDirectory
import json
import runpy

api = runpy.run_path('game_text.py')
with TemporaryDirectory() as tmp:
    root = Path(tmp)
    loc = root/'Novel_dATA/StreamingAssets/Localization'
    loc.mkdir(parents=True)
    assert api['identify'](root)[0] == 'Unity'
    (loc/'en.json').write_text('{"intro":"Good morning!"}')
    (loc/'menu.csv').write_text('Key,English (en),Turkish (tr)\nintro,Hello,\n')
    (loc/'settings.json').write_text('{"path":"test"}')
    (loc/'tr.json').write_text('{"key":"test"}')
    assert [p.name for p in api['unity_files'](root,'en','tr',lambda f: json.loads(f.read_text()))] == ['en.json','menu.csv']
with TemporaryDirectory() as tmp:
    root = Path(tmp)
    game = root/'Game'
    game.mkdir()
    (game/'archive.rpa').touch()
    assert api['identify'](root) == ('Ren’Py', game)
    assert not list(api['renpy_files'](game))
    script = game/'story.rpy'
    lines = ['label start:', '    e "Hello [hero]!"', '    menu:', '        "Exit":',
             '            return "end"', '    python:', '        "literal"', '    play music "song.mp3"',
             'screen names:', '    text "Hello"']
    script.write_bytes(('\r\n'.join(lines)).encode())
    def emit(_, obj, k, speaker, row):
        assert int(row) in (1,3)
        obj[k] = obj[k].replace('Hello','Merhaba').replace('Exit','Çıkış')
    api['renpy_translate'](script, emit, lambda:None)
    lines[1] = '    e "Merhaba [hero]!"'
    lines[3] = '        "Çıkış":'
    assert script.read_bytes() == ('\r\n'.join(lines)).encode()
print("PASS Unity language discovery, Ren’Py detection and dialogue, code, menu, variable and line endings")
