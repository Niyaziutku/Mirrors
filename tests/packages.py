"""No network calls, downloaded files, emulators, or user directories needed."""
from dataclasses import replace
from hashlib import sha256
from io import BytesIO
from pathlib import Path
from tempfile import TemporaryDirectory
import importlib.util
import sys
import zipfile

spec=importlib.util.spec_from_file_location('emu_install',Path(__file__).resolve().parents[1]/'emu_install.py')
pkg=importlib.util.module_from_spec(spec)
sys.modules[spec.name]=pkg
spec.loader.exec_module(pkg)
elf=b'\x7fELF\x02\x01\x01\x00AI\x02'+bytes(7)+b'\x3e\x00'+bytes(100)
def zipdata(name='game',extra=False,body=elf,link=False):
    stream=BytesIO()
    with zipfile.ZipFile(stream,'w') as z:
        item=zipfile.ZipInfo(name)
        if link:item.external_attr=0o120777<<16
        z.writestr(item,body)
        if extra:z.writestr('extra',b'data')
    return stream.getvalue()
def release(raw,body=elf):
    return pkg.Release(len(raw),sha256(raw).hexdigest(),'game',len(body),sha256(body).hexdigest(),'test.AppImage')
with TemporaryDirectory() as temp:
    base=Path(temp)
    raw=zipdata()
    good=release(raw)
    badArch=elf[:18]+b'\x03\x00'+elf[20:]
    badzip=zipdata(body=badArch)
    folder=base/'target'
    cases=[(raw+b'x',good),(raw[:-1],good),(raw,replace(good,digest='0'*64)),
           (raw,replace(good,file_hash='1'*64)),(raw,replace(good,file_size=1000)),
           (badzip,release(badzip,badArch))]
    for blob in (zipdata('../escape'),zipdata('/outside'),zipdata(extra=True),zipdata(link=True),b'not a zip'):
        cases.append((blob,release(blob)))
    for blob,meta in cases:
        try:pkg.publish(BytesIO(blob),meta,folder)
        except (ValueError,zipfile.BadZipFile):pass
        else:raise AssertionError('accepted invalid package')
        assert not list(folder.iterdir()) and not (base/'escape').exists()
    target=pkg.publish(BytesIO(raw),good,folder)
    assert target.read_bytes()==elf and pkg.publish(None,good,folder)==target
    target.write_bytes(b'preserve')
    try:pkg.publish(BytesIO(raw),good,folder)
    except ValueError:pass
    else:raise AssertionError('overwrote existing file')
    assert target.read_bytes()==b'preserve'
    print('PASS installer, 11 archive failures, repeat install, no overwrite')
