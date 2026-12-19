"""Read standard Ren'Py RPC2 data without unpickling; stage RPG Maker NW.js data."""
from collections import deque
import json
import mmap
from pathlib import Path
import pickletools
import re
import stat
import struct
import zipfile
import zlib

MAX_SCRIPT = 32 * 1024**2
MAGIC = b'RENPY RPC2'


def records(payload):
    # Inspect primitive string opcodes only. No imports, construction or reduce calls from the pickle.
    memo = {}
    history = deque(maxlen=3)
    last = None
    for i, (op, arg, _) in enumerate(pickletools.genops(payload)):
        if i > 2000000:
            raise ValueError('Ren’Py • script too large')
        if op.name in ('BINPUT', 'LONG_BINPUT', 'PUT', 'MEMOIZE'):
            if len(memo) > 500000:
                raise ValueError('Ren’Py • too many strings')
            memo[len(memo) if arg is None else arg] = last
            continue
        if op.name in ('BINGET', 'LONG_BINGET', 'GET'):
            last = memo.get(arg)
        elif op.name in ('SHORT_BINUNICODE', 'BINUNICODE', 'BINUNICODE8', 'UNICODE'):
            last = arg
        else:
            last = None
        history.append(last)
        if len(history) == 3:
            a, b, c = history
            if a == 'what' and c in ('with_', 'interact', 'attributes'):
                yield b
            elif b == 'True' and op.name == 'EMPTY_LIST':
                yield a


def dialogue(archive):
    if archive.stat().st_size < 48:
        return
    with archive.open('rb') as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as data:
        if data[:10] != MAGIC and data[:8] not in (b'RPA-3.0 ', b'RPA-2.0 '):
            return
        cursor = 0
        budget = 256 * 1024**2
        for _ in range(4096):
            pos = data.find(MAGIC, cursor)
            if pos < 0 or pos+22 > len(data):
                return
            cursor = pos+len(MAGIC)
            slot, off, length = struct.unpack_from('<III', data, cursor)
            if slot != 1 or not 22 <= off <= 4096 or not 0 < length <= MAX_SCRIPT or pos+off+length > len(data):
                continue
            decompressor = zlib.decompressobj()
            try:
                payload = decompressor.decompress(data[pos+off:pos+off+length], MAX_SCRIPT)
                budget -= len(payload)
                if budget < 0:
                    raise ValueError('Ren’Py • archive limit')
                if not decompressor.eof:
                    continue
                for line in records(payload):
                    if isinstance(line, str) and 1 < len(line) <= 1800 and any(c.isalpha() for c in line):
                        yield line
            except (zlib.error, UnicodeError, struct.error):
                continue


HOOK = '''init 999 python:
    import json as _mirrors_json
    with renpy.file("mirrors_dialogue.json") as _mirrors_file:
        _mirrors_lines = _mirrors_json.loads(_mirrors_file.read().decode("utf-8"))
    del _mirrors_file
    try:
        _mirrors_filters = config.say_menu_text_filters
    except Exception:
        _mirrors_filters = None
    _mirrors_prior = config.say_menu_text_filter if _mirrors_filters is None else None
    def _mirrors_filter(line):
        translated = _mirrors_lines.get(line, line)
        return _mirrors_prior(translated) if _mirrors_prior else translated
    if _mirrors_filters is not None:
        _mirrors_filters.append(_mirrors_filter)
    else:
        config.say_menu_text_filter = _mirrors_filter
'''


def renpy_overlay(game, paths, emit, flush):
    mapping = {}
    for p in paths:
        for line in dialogue(p):
            if line in mapping or len(mapping) >= 200000:
                continue
            mapping[line] = line
            emit('Ren’Py', mapping, line)
    flush()
    changed = {k: v for k, v in mapping.items() if k != v}
    if not changed:
        return
    for name in ('mirrors_dialogue.json', 'zz_mirrors_dialogue.rpy', 'zz_mirrors_dialogue.rpyc'):
        if (game / name).exists():
            raise ValueError('Ren’Py • overlay already exists')
    (game/'mirrors_dialogue.json').write_text(json.dumps(changed, ensure_ascii=False), 'utf-8')
    (game/'zz_mirrors_dialogue.rpy').write_text(HOOK, 'utf-8')


def nw_layout(archive):
    if not archive.is_file() or not zipfile.is_zipfile(archive):
        return None
    with zipfile.ZipFile(archive) as z:
        names = set(z.namelist())
        if len(names) != len(z.filelist) or len(names) > 100000:
            raise ValueError('NW.js • invalid index')
        for base in ('', 'www/'):
            for engine, core in [('MV', 'rpg_core'), ('MZ', 'rmmz_core')]:
                if base+'js/'+core+'.js' in names and base+'data/System.json' in names:
                    return engine, base
    return None


def unpack_nw(archive, stage):
    # Only known JSON paths are ever materialized on disk.
    engine, base = nw_layout(archive)
    total = 0
    stage.mkdir()
    with zipfile.ZipFile(archive) as z:
        for info in z.infolist():
            path = Path(info.filename)
            if ('..' in path.parts or path.is_absolute() or '\\' in info.filename or ':' in info.filename
                    or info.flag_bits & 1 or stat.S_ISLNK(info.external_attr >> 16)):
                raise ValueError('NW.js • unsafe member')
            total += info.file_size
            if total > 4*1024**3 or info.file_size > 512*1024**2:
                raise ValueError('NW.js • archive limit')
            if re.fullmatch(base+r'data/[A-Za-z0-9]+\.json',info.filename):
                if info.file_size > MAX_SCRIPT:
                    raise ValueError('NW.js • data limit')
                (stage/path.name).write_bytes(z.read(info))
    return base


def repack_nw(archive, stage, base):
    import shutil
    new = stage/'rebuilt.nw'
    with zipfile.ZipFile(archive) as src, zipfile.ZipFile(new, 'w') as dst:
        for info in src.infolist():
            edited = stage/Path(info.filename).name
            if info.filename == base+'data/'+edited.name and edited.suffix=='.json' and edited.is_file():
                dst.writestr(info, edited.read_bytes())
            else:
                with src.open(info) as a, dst.open(info, 'w') as b:
                    shutil.copyfileobj(a,b,1024**2)
    with zipfile.ZipFile(new) as check:
        if check.testzip():
            raise ValueError('NW.js • verification failed')
    new.replace(archive)
