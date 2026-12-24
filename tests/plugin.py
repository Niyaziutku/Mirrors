"""No network traffic or user files. Install, update and clean with in-memory packages."""
from hashlib import sha256
import io
import json
from pathlib import Path
import runpy
from tempfile import TemporaryDirectory
import zipfile
from unittest.mock import patch

api = runpy.run_path('plugin.py')
world = api['install'].__globals__


def package(version='2.0.0', extra='', link=False, body=b'engine'):
    stream = io.BytesIO()
    with zipfile.ZipFile(stream, 'w') as z:
        z.writestr(zipfile.ZipInfo(api['PYTHON']), b'test interpreter')
        z.writestr(zipfile.ZipInfo('main.pyc'), body)
        if extra:
            info = zipfile.ZipInfo(extra)
            if link:
                info.external_attr = 0o120777 << 16
            z.writestr(info, b'payload')
    data = stream.getvalue()
    return (version, 'v1.6.0', len(data), sha256(data).hexdigest()), data


def old_install(plugins):
    for name in ('diyalog-1.0', 'diyalog-1.1', 'diyalog-1.4.1', '.install-abc'):
        (plugins/name/'models').mkdir(parents=True)
        (plugins/name/'models/model.bin').write_bytes(b'old')
    (plugins/'diyalog-current').write_text('1.4.1')


with TemporaryDirectory() as temp:
    root = Path(temp)
    plugins = root/'plugins'
    old_install(plugins)
    (plugins/'other-plugin').mkdir()
    (plugins/'diyalog-notes').mkdir()
    outside = root/'outside'
    outside.mkdir()
    (plugins/'diyalog-1.2.0').symlink_to(outside)
    state = root/'state/diyalog'
    for name, mode in (('a'*64, 'fast'), ('b'*64, 'scene')):
        (state/'pending'/name).mkdir(parents=True)
        (state/'pending'/name/'job.json').write_text(json.dumps(dict(mode=mode)))
    for name in ('undo/translation-0123456789abcd', 'phrases'):
        (state/name).mkdir(parents=True)

    def install(pair):
        api['install'](root, pair[0], io.BytesIO(pair[1]), notify=lambda _: None)

    def reject(pair):
        try:
            install(pair)
        except (ValueError, OSError, zipfile.BadZipFile):
            assert api['current'](root) is None and (plugins/'diyalog-1.0/models/model.bin').is_file()
            return
        raise AssertionError('unexpected installation')

    with patch('subprocess.run') as check:
        info, data = package()
        for bad in (data[1:], data+b'!', b'!'+data[1:]):
            reject((info, bad))
        for kw in (dict(extra='../escape'), dict(extra='/escape'), dict(extra='link', link=True)):
            reject(package(**kw))
        check.assert_not_called()
        check.side_effect = OSError('bad runtime')
        reject((info, data))
        check.side_effect = None
        (plugins/'diyalog-2.0.0').mkdir()  # power loss before activation
        install((info, data))
        assert api['current'](root) == '2.0.0'
        assert sorted(p.name for p in plugins.iterdir()) == sorted(
            ['diyalog-1.2.0', 'diyalog-2.0.0', 'diyalog-current', 'diyalog-notes', 'other-plugin'])
        assert outside.is_dir() and [p.name for p in (state/'pending').iterdir()] == ['b'*64]
        assert (state/'undo/translation-0123456789abcd').is_dir() and (state/'phrases').is_dir()
        try:
            install((info, data))
        except ValueError:
            pass
        else:
            raise AssertionError('replayed package')
        install(package('2.1.0'))
        assert api['current'](root) == '2.1.0' and not (plugins/'diyalog-2.0.0').exists()
    # Updating Mirrors alone also removes the unusable 1.x files.
    api['clean'](root)
    assert api['current'](root) == '2.1.0'
    (plugins/'diyalog-current').write_text('1.4.1')
    old_install_dirs = plugins/'diyalog-1.0/models'
    old_install_dirs.mkdir(parents=True)
    api['clean'](root)
    assert not (plugins/'diyalog-1.0').exists() and not (plugins/'diyalog-current').exists()
print('PASS plugin digest, traversal, symlinks, failed self-test, activation and removal of 1.x')

version, tag = '2.10.0', 'diyalog-v2.10.0'
url = api['package_url'](version, tag)
item = dict(name=url.split('/')[-1], browser_download_url=url, state='uploaded', size=100, digest='sha256:'+'a'*64)
release = dict(tag_name=tag, assets=[item])
assert api['select']([release]) == (version, tag, 100, 'a'*64)
for bad in [dict(draft=True), dict(prerelease=True), dict(tag_name='../x'),
            dict(assets=[item | dict(browser_download_url='https://example.org/test')]),
            dict(assets=[item | dict(name='Diyalog-3.0.0-linux-x86_64.zip')]),
            dict(assets=[item | dict(name='Diyalog-1.4.1-api1-linux-x86_64.zip')]),
            dict(assets=[item | dict(size=900000000)]), dict(assets=[item | dict(digest=None)])]:
    assert api['select']([release | bad]) == api['MINIMUM']

with TemporaryDirectory() as temp, patch('subprocess.run') as run:
    root = Path(temp)
    crow = root/'crow'
    world['CROW'] = crow
    world['current'] = lambda _: '2.0.0'
    assert api['main'](root, []) == 3
    assert run.call_args[0][0] == ['/usr/bin/pkexec', '/usr/bin/pacman', '-S', '--needed', '--noconfirm', 'crow-translate']
    run.side_effect = lambda *_, **__: crow.touch()
    assert api['main'](root, []) == 0
    run.reset_mock()
    assert api['main'](root, []) == 0
    run.assert_not_called()
print('PASS plugin releases, Crow only when missing, declined approval')
