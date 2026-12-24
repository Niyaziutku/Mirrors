"""Opt-in test: run against the three pinned archives, never a user's installation."""
from pathlib import Path
import json
import subprocess
import runpy
import sys
from tempfile import TemporaryDirectory


def exercise(root):
    runtime=root/'plugins/diyalog-1.0/runtime/bin/python3.13'
    entry=root/'plugins/diyalog-1.4.1/main.pyc'
    game=root/'example'
    game.mkdir()
    exe=game/'Test.exe'
    exe.touch()
    (game/'project.godot').touch()
    script=game/'Sample.tscn'
    lines=['Yessss!', 'Good morning, [name]!', 'Which way should I turn?', 'Right.',
           'Are you coming?', 'I am.', 'Are you okay?', 'Fine.', 'We should leave now.', 'Fine.',
           'I lost my sister.', "I'm sorry.", "Can you hear me?", 'I can.', 'Noooo!', 'Really?']
    lines.extend(["Fuck you!", "I’m on it.", "Did you see him?", "I didn't.", "Are you hurt?", "I'm not."])
    lines.extend(["Press [E] to interact.", "Hello, [name]! Are you okay?", "Can you walk?", "I can't.",
                  "Inventory", "New Game", "I'm not sure.\\nLet's go.", "Thank you. I owe you one.",
                  "Goood morning!", "I'm not sure.\\nlet's go."])
    import hashlib
    folder=root/'state/diyalog/phrases'
    folder.mkdir(parents=True)
    identity=hashlib.sha256(str(exe).encode()).hexdigest()
    (folder/(identity+'-en_tr.txt')).write_text('New Game = Yeni macera\n')
    lines.extend('Welcome to the village number '+str(i)+'!' for i in range(24))
    original='[gd_scene format=3]\n' + ''.join(
        f'[node name="N{i}" type="Label"]\ntext = {json.dumps(s)}\n' for i,s in enumerate(lines))
    script.write_text(original)
    (root/'games').mkdir(exist_ok=True)
    dest=root/'games/translation-123456789abcde'
    command=[runtime,'-IBS',entry,'--cli-v1','--input',exe,'--source','en','--target','tr',
             '--mode','fast','--output',dest,'--offline']
    # No request can be sent with this budget. Ensure the real CLI keeps keys off disk.
    opts=dict(provider="google",consent=True,limit=1,key="fixture-only")
    exhausted=subprocess.run(command[:-1]+["--online"],input=json.dumps(opts)+"\n",text=True,
                             capture_output=True,timeout=15)
    assert exhausted.returncode==1 and 'provider:limit' in exhausted.stdout, exhausted.stdout
    assert not dest.exists() and opts['key'] not in exhausted.stdout+exhausted.stderr
    for path in (root/'state').rglob('*'):
        if path.is_file():
            assert opts['key'].encode() not in path.read_bytes()
    print('PASS online CLI consent and budget boundary, no key in files or messages')
    with subprocess.Popen(command,stdout=subprocess.PIPE,text=True) as proc:
        for line in proc.stdout:
            if json.loads(line).get('message','').endswith(' • 8'):
                proc.terminate()
                break
        assert proc.wait(timeout=25)!=0
    assert not dest.exists() and not list(dest.parent.glob('.translation-*'))
    pending=root/'state/diyalog/pending'
    assert list(pending.glob('*/lines.sqlite'))
    run=subprocess.run(command,capture_output=True,check=True,text=True,timeout=90)
    report=json.loads(run.stdout.splitlines()[-1])['report']
    assert report['reused']>=8 and not list(pending.iterdir())
    print('PASS pause, process restart, reused',report['reused'],'lines, completion cleanup')
    changed=dest/script.name
    tr=changed.read_text()
    for tag in ['Siktir git!', 'Hallediyorum.', 'Görmedim.', 'Yaralanmadım.', 'Evet!', 'Günaydın, [name]!', 'Sağ.', 'Geliyorum.', 'İyiyim.', 'Peki.', 'Çok üzüldüm.', 'Duyabiliyorum.', 'Hayır!']:
        assert tag in tr,tag
    print('PASS Fast context, stretched replies and interpolation in Godot')
    values=[json.loads(row[7:]) for row in tr.splitlines() if row.startswith("text = ")]
    for translated in ['Yeni macera','Etkileşime geçmek için [E] tuşuna bas.', 'Merhaba, [name]! İyi misin?',
                       'Yürüyemiyorum.', 'Envanter', 'Emin değilim.\\nHadi gidelim.', 'Teşekkür ederim. Sana bir borcum olsun.']:
        assert translated in values, translated
    assert 'Günaydın!' in values and values.count('Emin değilim.\\nHadi gidelim.')==2
    print('PASS game-specific overrides, prompts, multiline tags, sentence boundaries and replies')
    save=dest/'save.dat'
    save.write_bytes(b'progress')
    undo=[runtime,'-IBS',entry,'--undo',dest.name]
    changed.write_text('user modified')
    assert subprocess.run(undo,capture_output=True,timeout=15).returncode!=0
    assert changed.read_text()=='user modified' and (dest/'.ceviri-raporu.json').exists()
    changed.write_text(tr)
    subprocess.run(undo,capture_output=True,timeout=15,check=True)
    assert changed.read_text()==script.read_text()==original and save.read_bytes()==b'progress'
    assert not (dest/'.ceviri-raporu.json').exists()
    print('PASS restore with conflict protection and unrelated save preserved')


if __name__=='__main__':
    with TemporaryDirectory() as td:
        home=Path(td)
        api=runpy.run_path('plugin.py')
        for index in (1,2):
            api['install'](home,Path(sys.argv[index]).open('rb'),formats=index==2,notify=lambda *_:None)
        api['install_patch'](home,api['MINIMUM'],Path(sys.argv[3]).open('rb'),notify=lambda *_:None)
        exercise(home)
