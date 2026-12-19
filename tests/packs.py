"""No game code required. Test compressed data with fresh fixtures."""
from pathlib import Path
import json
import pickle
import runpy
import struct
import tempfile
import zipfile
import zlib

pack = runpy.run_path('packed_text.py')
unity = runpy.run_path('unity_text.py')
with tempfile.TemporaryDirectory() as td:
    root = Path(td)
    archive = root/'package.nw'
    with zipfile.ZipFile(archive, 'w') as z:
        z.writestr('www/data/System.json', '{}')
        z.writestr('www/js/rpg_core.js', 'original')
        z.writestr('www/audio/Music.ogg', b'other data')
    stage = root/'stage'
    base = pack['unpack_nw'](archive, stage)
    (stage/'System.json').write_text('{"gameTitle":"test"}')
    pack['repack_nw'](archive, stage, base)
    with zipfile.ZipFile(archive) as z:
        assert json.loads(z.read('www/data/System.json'))['gameTitle']=='test'
        assert z.read('www/audio/Music.ogg')==b'other data'
    with zipfile.ZipFile(archive, 'a') as z:
        z.writestr('../unsafe', 'test')
    try:
        pack['unpack_nw'](archive, root/'bad')
    except ValueError:
        assert not (root/'unsafe').exists()
    else:
        raise AssertionError('unsafe member')
    class Trap:
        def __reduce__(self):
            return (int, ('this must never be called',))
    payload = zlib.compress(pickle.dumps([Trap(), {'what':'Hello!', 'with_':None}], protocol=4))
    rpc = b'RENPY RPC2'+struct.pack('<III', 1, 46, len(payload))+bytes(24)+payload
    rpa = root/'story.rpa'
    rpa.write_bytes(b'RPA-3.0 '+bytes(32)+rpc)
    assert list(pack['dialogue'](rpa))==['Hello!']
    rpa.write_bytes(rpa.read_bytes()[:-5])
    assert not list(pack['dialogue'](rpa))
    data = {'Lines':[{'Text':'Good morning!', 'LineID':'keep'}], 'guid':'keep'}
    slots = list(unity['slots']('Dialogue',data))
    assert slots == [(data['Lines'][0],'Text')]
    assert not list(unity['slots']('Unrelated',data))
print('PASS NW.js round trip and traversal, RPC2 data-only scan, Unity field restrictions')
