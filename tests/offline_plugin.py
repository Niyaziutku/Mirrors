"""Opt-in release check. Use only the digest-pinned archive, with generated game fixtures."""
import json
from pathlib import Path
import runpy
import subprocess
import sys
from tempfile import TemporaryDirectory


def exercise(folder, path):
    def run(kind, mode, extras, error=''):
        source = path / kind
        source.mkdir()
        exe = source/'Demo 2.1.exe'
        originals = {'Demo 2.1.exe':'dummy', **extras}
        for name, text in originals.items():
            p = source/name
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_text(text)
        output = path / (kind+'-out')
        proc = subprocess.run([folder/'runtime/bin/python3.13', '-IBS', folder.parent/'diyalog-1.1/main.pyc',
                               '--cli-v1', '--input', exe, '--source','en','--target','tr',
                               '--mode',mode,'--output',output,'--offline'],
                              capture_output=True, text=True, timeout=120)
        for name, text in originals.items():
            assert (source/name).read_text() == text
        events = [json.loads(line) for line in proc.stdout.splitlines()]
        if error:
            assert proc.returncode and not output.exists() and error in events[-1]['message'], events
            return
        assert not proc.returncode and events[-1]['event']=='done', (events,proc.stderr)
        assert any(ev['event']=='progress' for ev in events)
        report = events[-1]['report']
        assert report['changed'] and report['mode']==mode and report['exe']==exe.name
        assert (output/exe.name).read_text()=='dummy'
        print('PASS',report['type'], mode, report['changed'], 'changed')
        return output

    out = run('Unity','quality',{'Novel_Data/StreamingAssets/Languages/English.json':
                                 '{"intro":"Good morning, my friend!"}', 'UnityPlayer.dll':'dummy'})
    assert 'Good morning' not in (out/'Novel_Data/StreamingAssets/Languages/English.json').read_text()
    out = run('VN','fast',{'game/script.rpy':'label start:\n    e "Welcome [name]!"\n    menu:\n        "Go home":\n            return\n',
                           'game/script.rpyc':'stale'})
    assert '[name]' in (out/'game/script.rpy').read_text() and not (out/'game/script.rpyc').exists()
    run('UnityPkg','fast',{'unityPLAYER.dll':'dummy'},'Unity')
    run('RenPkg','fast',{'game/story.rpa':'dummy'},'Ren’Py')
    print('PASS packed game detection without output')


if __name__ == '__main__':
    with TemporaryDirectory() as temp:
        root = Path(temp)
        plugin = runpy.run_path('plugin.py')
        plugin['install'](root, Path(sys.argv[1]).open('rb'))
        plugin['install'](root, Path(sys.argv[2]).open('rb'), formats=True)
        exercise(root/'plugins'/('diyalog-'+plugin["VERSION"]), root)
