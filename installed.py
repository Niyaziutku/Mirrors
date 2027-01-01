"""Find what a setup program installed: python3 installed.py PREFIX SINCE [EXE started in this session...]

Reads shortcuts, the uninstall list and new files of one prefix. Prints JSON, changes nothing.
SINCE is a Unix time. 0 lists everything that is installed in the prefix.

installed.py live PREFIX SINCE EXE...            the same while the setup still runs
installed.py place PREFIX FOLDER copy|link PATH...  puts files or folders into the prefix and lists their programs
"""
import json
import os
from pathlib import Path
import re
import shutil
import signal
import struct
import subprocess
import sys
import time

SKIP = re.compile(r'(?i)^(?:unins.*|.*uninst.*|setup.*|.*setup|.*install(?:er)?|update(?:r)?|.*crash.*|vc_?redist.*|dxsetup|dxwebsetup'
                  r'|dotnet.*|ndp\d.*|redist.*|oalinst|.*helper|.*service|iexplore|wmplayer|wordpad|notepad|wabmig)\.exe$')
SURE = 80  # a shortcut or the uninstall list names it
FOLDERS = {'windows', 'programdata', 'common files', 'internet explorer', 'windows media player', 'windows nt',
           'temp', '_redist', '_commonredist', 'redist', '__installer', 'dotnet', 'directx', 'package cache'}
SIDE = re.compile(r'(?i)config|setting|server|editor|tool|patch|report|console|benchmark|language|readme|register')
MARKS = (b'Inno Setup', b'Nullsoft', b'InstallShield', b'WinRAR SFX', b'WINRAR.SFX', b'7-Zip SFX', b'7zS.sfx',
         b';!@Install@!UTF-8!', b'.wixburn', b'Setup Factory', b'Smart Install Maker', b'Advanced Installer', b'InstallAware')
ENTRY = re.compile(r'(?i)^\[Software\\\\(?:Wow6432Node\\\\)?Microsoft\\\\Windows\\\\CurrentVersion\\\\Uninstall\\\\(.+)\] (\d+)')


def is_setup(path):
    """By name, or by the signature common installers leave in their first megabytes."""
    if re.search(r'(?i)setup|install|kurulum|_sfx', Path(path).name):
        return True
    try:
        with open(path, 'rb') as f:
            data = f.read(8 << 20)
        return any(mark in data or mark.decode().encode('utf-16le') in data for mark in MARKS)
    except OSError:
        return False


def unix(prefix, path):
    """A Windows path as an existing file or folder here, ignoring case."""
    m = re.match(r'([A-Za-z]):[\\/]*(.*)', path, re.S)
    if not m or '\0' in path:
        return None
    here = prefix/'drive_c' if m[1].lower() == 'c' else prefix/'dosdevices'/(m[1].lower()+':')
    for part in re.split(r'[\\/]+', m[2]):
        if part in ('', '.'):
            continue
        if part == '..':
            return None
        if not (here/part).exists():
            try:
                part = next(n for n in os.listdir(here) if n.casefold() == part.casefold())
            except (OSError, StopIteration):
                return None
        here /= part
    try:
        return here.resolve(strict=True)
    except OSError:
        return None


def shortcut(data):
    """Target of a .lnk file, from its LinkInfo block."""
    try:
        if data[:4] != b'L\0\0\0':
            return ''
        flags, at = struct.unpack_from('<I', data, 20)[0], 76
        if flags & 1:
            at += 2+struct.unpack_from('<H', data, at)[0]
        if not flags & 2:
            return ''
        head, kind, _, base, _, rest = struct.unpack_from('<6I', data, at+4)
        if not kind & 1:
            return ''
        if head >= 0x24:
            wide, tail = struct.unpack_from('<2I', data, at+28)
            text = data[at+wide:].decode('utf-16le', 'replace').split('\0')[0]
            return text+data[at+tail:].decode('utf-16le', 'replace').split('\0')[0]
        text = data[at+base:].split(b'\0')[0]+data[at+rest:].split(b'\0')[0]
        try:
            return text.decode()
        except UnicodeDecodeError:
            return text.decode('cp1254', 'replace')
    except (struct.error, IndexError):
        return ''


def text_of(value):
    value = re.sub(r'\\x([0-9a-f]{1,4})', lambda m: chr(int(m[1], 16)), value.replace('\\\\', '\1'))
    return value.replace('\\"', '"').replace('\1', '\\')


def registry(prefix):
    """(name, folder, icon, time) of every program in the uninstall list."""
    for name in ('system.reg', 'user.reg'):
        try:
            lines = (prefix/name).read_text('utf-8', 'replace').splitlines()
        except OSError:
            continue
        entry = None
        for row in lines+['[']:
            if row.startswith('['):
                if entry:
                    yield entry
                m = ENTRY.match(row)
                entry = dict(time=int(m[2])) if m else None
            elif entry is not None and (m := re.match(r'"(DisplayName|InstallLocation|DisplayIcon)"="(.*)"$', row)):
                entry[m[1]] = text_of(m[2])


def programs(folder, depth, budget):
    """EXE files below a folder, without system parts, links and endless trees."""
    base = len(folder.parts)
    for here, names, files in os.walk(folder):
        level = len(Path(here).parts)-base
        names[:] = sorted(n for n in names if level < depth and n.casefold() not in FOLDERS and
                          not n.startswith('.') and not os.path.islink(os.path.join(here, n)))
        for f in files:
            path = Path(here)/f
            if f.casefold().endswith('.exe') and not SKIP.match(f) and path.is_file() and not path.is_symlink():
                yield path
        budget[0] -= len(files)+len(names)
        if budget[0] < 0:
            return


def plain(text):
    return re.sub(r'[\W_]+', '', text).casefold()


def find(prefix, since, started, again=True):
    drive = prefix/'drive_c'
    if not drive.is_dir() or drive.is_symlink():
        return []
    setups = [Path(p) for p in started if is_setup(p)]
    skip = {Path(p).resolve() for p in started}
    found = {}

    def add(path, score, fresh, name=''):
        if not path or path.suffix.lower() != '.exe' or SKIP.match(path.name) or path in skip or not path.is_file():
            return
        if (drive/'windows').resolve() in path.parents:
            return
        old = found.get(path, dict(score=0, fresh=False, name=''))
        found[path] = dict(score=max(score, old['score']), fresh=fresh or old['fresh'], name=old['name'] or name)

    def new(path):
        # An installer may keep a file's old date, but not the time it was created here.
        try:
            return path.stat().st_ctime >= since
        except OSError:
            return False

    budget = [200000]
    for path in programs(drive, 9, budget):
        # Proton puts a stand-in for Steam into every prefix.
        if path.relative_to(drive).as_posix().casefold() != 'program files (x86)/steam/steam.exe':
            add(path, 20, new(path))
    links = [(d, 110) for d in drive.glob('users/*/Desktop')]
    links += [(d, 100) for d in (*drive.glob('users/*/AppData/Roaming/Microsoft/Windows/Start Menu'),
                                 *drive.glob('users/*/Start Menu'), drive/'ProgramData/Microsoft/Windows/Start Menu')]
    for folder, score in links:
        for here, _, files in os.walk(folder):
            for f in files:
                link = Path(here)/f
                if f.casefold().endswith('.lnk') and link.stat().st_size < 1 << 20 and not SKIP.match(link.stem+'.exe'):
                    add(unix(prefix, shortcut(link.read_bytes())), score, new(link), link.stem)
    for entry in registry(prefix):
        fresh, name = entry['time'] >= int(since), entry.get('DisplayName', '')
        icon = re.sub(r',-?\d+$', '', entry.get('DisplayIcon', '')).strip('" ')
        add(unix(prefix, icon), 80, fresh, re.sub(r'(?i)[\s,-]*\b(?:version|sürüm|v)?\s*\d+(?:\.\d+)+.*$', '', name) or name)
        place = unix(prefix, entry.get('InstallLocation', '').strip('" '))
        # Never walk a whole drive or home because of a careless entry.
        if place and place.is_dir() and len(place.parts) > 3 and place != Path.home():
            for path in programs(place, 5, budget):
                add(path, 40, fresh, '')
    # Self-extracting files often unpack beside themselves, and people like ~/Games.
    if since and setups:
        for folder in {p.resolve().parent for p in setups} | {Path.home()/'Games'}:
            for path in programs(folder, 5, budget):
                if new(path):
                    add(path, 30, True)

    rows = [(p, i) for p, i in found.items() if i['fresh']]
    if since and not rows and setups and again:
        rows = [(p, i) for p, i in found.items() if drive in p.parents]  # installed again over itself, or missed before
    return rank((p, i['score'], i['name']) for p, i in rows)


def rank(rows):
    """The likely game first, its tools last."""
    out = []
    for path, score, name in rows:
        stem = plain(path.stem)
        if SIDE.search(path.stem):
            score -= 25
        if len(stem) > 2 and any(stem in plain(t) or plain(t) in stem for t in (path.parent.name, name) if plain(t)):
            score += 12
        out.append(dict(file=str(path), score=score, size=path.stat().st_size, name=name))
    out.sort(key=lambda r: (-r['score'], -r['size'], r['file']))
    return out[:200]


def size(path):
    total = 0
    for here, names, files in os.walk(path) if path.is_dir() else [(path.parent, [], [path.name])]:
        for f in files:
            try:
                total += os.lstat(os.path.join(here, f)).st_blocks*512
            except OSError:
                pass
    return total


def place(prefix, folder, link, sources):
    """A new item appears complete or not at all. An existing one is merged, as the user confirmed."""
    drive = (prefix/'drive_c').resolve()
    folder = folder.resolve(strict=True)
    if drive.parent != prefix.resolve() or not (folder == drive or drive in folder.parents):
        raise ValueError('outside')  # a program may have put a link there
    found, total, shown = [], 0 if link else sum(size(s) for s in sources), 0
    free = shutil.disk_usage(folder).free
    for source in sources:
        target = folder/source.name
        if source.resolve() in (folder, *folder.parents) or target.is_symlink():
            raise ValueError('itself')
        if link:
            target.symlink_to(source.resolve())
        elif drive not in source.resolve().parents:
            part = target if target.exists() else folder/f'.mirrors-{os.getpid()}'
            copy = subprocess.Popen(['/usr/bin/cp', '-a', '--reflink=auto', '--remove-destination', '-T', '--', source, part], stdin=subprocess.DEVNULL)
            try:
                while True:
                    try:
                        code = copy.wait(.4)
                        break
                    except subprocess.TimeoutExpired:
                        percent = min(99, max(0, free-shutil.disk_usage(folder).free)*100//max(total, 1))
                        if percent > shown:
                            shown = percent
                            print(percent, flush=True)
                if code:
                    raise OSError('copy')
                if part != target:
                    os.rename(part, target)
            finally:
                if copy.poll() is None:
                    copy.kill()
                    copy.wait()
                if part != target:
                    if part.is_dir() and not part.is_symlink():
                        shutil.rmtree(part, ignore_errors=True)
                    else:
                        part.unlink(missing_ok=True)
        else:
            target = source
        if target.is_dir():
            base = target.resolve()
            # The game usually lies on top, its parts below.
            found += [(p.resolve(), 30-2*(len(p.parts)-len(base.parts)), source.name) for p in programs(base, 7, [200000])]
    return rank(found)


def main():
    if sys.argv[1] == 'place':
        signal.signal(signal.SIGTERM, lambda *_: sys.exit(130))
        prefix, folder, how, *sources = sys.argv[2:]
        print(json.dumps(dict(programs=place(Path(prefix), Path(folder), how == 'link', [Path(s) for s in sources]))))
        return
    live = sys.argv[1] == 'live'
    if live:
        del sys.argv[1]
    prefix, since, started = Path(sys.argv[1]), float(sys.argv[2]), sys.argv[3:]
    if live:
        setups = [p for p in started if is_setup(p)]
        # Nothing but shortcuts counts yet: they appear at the end, when the files are in place.
        rows = [r for r in find(prefix, since, setups, False) if r['score'] >= SURE] if setups else []
        print(json.dumps(dict(setup=bool(setups), programs=rows)))
        return
    setup = any(is_setup(p) for p in started)
    rows = find(prefix, since, started)
    if setup and (not rows or rows[0]['score'] < 80):
        time.sleep(2)  # Wine writes its registry to disk a moment after the last program ends
        rows = find(prefix, since, started)
    print(json.dumps(dict(setup=setup, programs=rows)))


if __name__ == '__main__':
    main()
