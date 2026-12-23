"""Offline API catalog and transactional bytecode update checks."""
import hashlib
import io
from pathlib import Path
import runpy
from tempfile import TemporaryDirectory
from unittest.mock import patch
import zipfile

api=runpy.run_path('plugin.py')
version='1.10.0'
tag='diyalog-v1.10.0'
url=api['patch_url'](version,tag)
stream=io.BytesIO()
with zipfile.ZipFile(stream,'w') as z:
    z.writestr('main.pyc',b'fixture')
payload=stream.getvalue()
sha=hashlib.sha256(payload).hexdigest()
item=dict(name=url.split('/')[-1],browser_download_url=url,state='uploaded',
          size=len(payload),digest='sha256:'+sha)
release=dict(tag_name=tag,assets=[item])
best=api['select_patch']([release])
assert best==(version,tag,len(payload),sha)
for bad in [dict(draft=True),dict(prerelease=True),dict(tag_name='../x'),
            dict(assets=[item|dict(browser_download_url='https://example.org/test')]),
            dict(assets=[item|dict(size=9000000)]),dict(assets=[item|dict(digest=None)])]:
    assert api['select_patch']([release|bad])==api['MINIMUM']

with TemporaryDirectory() as tmp:
    root=Path(tmp)
    plugins=root/'plugins'
    for v,key in (('1.0','SHA256'),('1.1','FORMATS_SHA256')):
        p=plugins/('diyalog-'+v)
        p.mkdir(parents=True)
        (p/'installed').write_text(api[key])
    exe=plugins/'diyalog-1.0'/api['PYTHON']
    exe.parent.mkdir(parents=True)
    exe.write_bytes(b'preserve')
    pointer=plugins/'diyalog-current'
    pointer.write_text('1.2.0')
    def install(data):
        api['install_patch'](root,best,io.BytesIO(data),notify=lambda _:None)
    with patch('subprocess.run',side_effect=OSError('bad runtime')) as check:
        for data in [payload[:-1],payload+b'!',payload[::-1],payload]:
            try:
                install(data)
            except (ValueError,OSError):
                assert pointer.read_text()=='1.2.0'
            else:
                raise AssertionError('accepted bad update')
        check.assert_called_once()
        check.side_effect=None
        install(payload)
        assert api['current'](plugins)==version
        assert exe.read_bytes()==b'preserve'
        try:
            install(payload)
        except ValueError:
            pass
        else:
            raise AssertionError('replayed patch')
        pointer.write_text('1.2.0')
        main=plugins/('diyalog-'+version)/'main.pyc'
        main.write_bytes(b'changed')
        try:
            install(payload)
        except FileExistsError:
            assert main.read_bytes()==b'changed' and pointer.read_text()=='1.2.0'
        else:
            raise AssertionError('activated changed leftover patch')
        main.write_bytes(b'fixture')
        install(payload)
        assert pointer.read_text()==version
print('PASS interrupted plugin activation recovery, conflicting files preserved')
print('PASS plugin releases, source checks, size, SHA-256, rollback, activation and replay')
