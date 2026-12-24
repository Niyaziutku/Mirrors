"""Read other launchers' libraries and change one Steam launch option on request.

scan            print JSON about Steam prefixes, Lutris, Heroic extras and programs in Wine prefixes
steam           read {"app", "options"} or {"app", "prefix"} from stdin and write it while Steam is closed
Never starts a game, never deletes a prefix, never touches a running Steam's files.
"""
import json
import os
from pathlib import Path
import re
import shutil
import sqlite3
import subprocess
import sys
import tempfile
import time

HOME = Path.home()
BASES = [(HOME/'.local/share/Steam', False), (HOME/'.steam/steam', False),
         (HOME/'.var/app/com.valvesoftware.Steam/.local/share/Steam', True)]
LINE = re.compile(r'\s+|//[^\n]*|"((?:[^"\\]|\\.)*)"|([{}])|\[[^\]\n]*\]')
DATA = 'STEAM_COMPAT_DATA_PATH'
# One launch option assignment, with shell quoting as Steam accepts it.
ASSIGN = re.compile(DATA+r'''=((?:"(?:[^"\\]|\\.)*"|'[^']*'|\\.|[^\s"'\\])*)\s*''')
KEYS = ['UserLocalConfigStore', 'Software', 'Valve', 'Steam', 'apps']


class Problem(Exception):
    pass


# Valve text files, edited in place so that everything else keeps its exact bytes.

def unescape(s):
    return re.sub(r'\\(.)', lambda m: {'n': '\n', 't': '\t'}.get(m[1], m[1]), s)


def escape(s):
    return s.replace('\\', '\\\\').replace('"', '\\"')


def parse(text):
    """Nested list of [key, value or children, start, end]. Offsets cover the value or the braces' inside."""
    pos, stack, key = 0, [[]], None
    opened = []
    while pos < len(text):
        m = LINE.match(text, pos)
        if not m:
            raise Problem('format')
        if m[1] is not None:
            if key is None:
                key = unescape(m[1])
            else:
                stack[-1].append([key, unescape(m[1]), m.start(1), m.end(1)])
                key = None
        elif m[2] == '{':
            if key is None:
                raise Problem('format')
            opened.append((key, m.end()))
            stack.append([])
            key = None
        elif m[2] == '}':
            if key is not None or not opened:
                raise Problem('format')
            name, start = opened.pop()
            children = stack.pop()
            stack[-1].append([name, children, start, m.start()])
        pos = m.end()
    if opened or key is not None:
        raise Problem('format')
    return stack[0]


def child(rows, name, kind=list):
    for row in rows:
        if row[0].casefold() == name.casefold() and isinstance(row[1], kind):
            return row
    return None


def descend(rows, names):
    row = None
    for name in names:
        row = child(rows, name)
        if not row:
            return None
        rows = row[1]
    return row


def options_of(tree):
    apps = descend(tree, KEYS)
    found = {}
    for app in apps[1] if apps else []:
        if isinstance(app[1], list) and (value := child(app[1], 'LaunchOptions', str)):
            found[app[0]] = value[1]
    return found


def write_option(text, app, value):
    tree = parse(text)
    apps = descend(tree, KEYS)
    if not apps:
        raise Problem('format')
    tabs = '\t'*len(KEYS)
    entry = child(apps[1], app)
    if entry:
        old = child(entry[1], 'LaunchOptions', str)
        if old:
            return text[:old[2]]+escape(value)+text[old[3]:]
        at, add = entry[3], f'\t"LaunchOptions"\t\t"{escape(value)}"\n{tabs}'
    else:
        at = apps[3]
        add = f'\t"{app}"\n{tabs}{{\n{tabs}\t"LaunchOptions"\t\t"{escape(value)}"\n{tabs}}}\n'+'\t'*(len(KEYS)-1)
    # Insert before the closing brace, after its indentation.
    return text[:at]+add+text[at:]


# Steam

def read(path, limit=64*1024*1024):
    try:
        if path.is_file() and path.stat().st_size <= limit:
            return path.read_text('utf-8', 'surrogateescape')
    except OSError:
        pass
    return ''


def bases():
    seen = set()
    for base, flatpak in BASES:
        real = base.resolve()
        if (real/'steamapps').is_dir() and real not in seen:
            seen.add(real)
            yield real, flatpak


def libraries(base):
    found = [base/'steamapps']
    for path in re.findall(r'"path"\s+"(/[^"\n]+)"', read(base/'steamapps/libraryfolders.vdf')):
        apps = Path(unescape(path))/'steamapps'
        if apps.is_dir() and apps.resolve() not in [f.resolve() for f in found]:
            found.append(apps)
    return found


def account(base):
    """The profile that was used last."""
    files = [f for f in base.glob('userdata/[1-9]*/config/localconfig.vdf') if f.is_file()]
    return max(files, key=lambda f: f.stat().st_mtime, default=None)


def data_folder(libs, app):
    for apps in libs:
        folder = apps/'compatdata'/app
        if (folder/'pfx/drive_c').is_dir():
            return folder
    return None


def value_of(quoted):
    out = re.sub(r'''"((?:[^"\\]|\\.)*)"|'([^']*)'|\\(.)''',
                 lambda m: m[2] if m[2] is not None else m[3] or re.sub(r'\\(.)', r'\1', m[1] or ''), quoted)
    out = re.sub(r'^~(?=/)|\$HOME\b|\$\{HOME\}', lambda _: str(HOME), out)
    return Path(out)


def shared(options, app, libs):
    """Which prefix this app really uses: its own id, another app's id, or a folder path."""
    m = ASSIGN.search(options)
    if not m:
        return app
    folder = value_of(m[1]).resolve()
    for apps in libs:
        if folder.parent == (apps/'compatdata').resolve():
            return folder.name
    return str(folder)


def artwork(base, app):
    cache = base/'appcache/librarycache'
    for name in ('library_600x900.jpg', 'library_600x900.png', 'library_capsule.jpg'):
        for path in (cache/app/name, *sorted((cache/app).glob('*/'+name)), cache/f'{app}_{name}'):
            if path.is_file():
                return str(path)
    for name in ('library_header.jpg', 'header.jpg'):
        for path in (cache/app/name, *sorted((cache/app).glob('*/'+name)), cache/f'{app}_{name}'):
            if path.is_file():
                return str(path)
    return ''


def steam_state():
    found = {}
    for base, flatpak in bases():
        libs = libraries(base)
        config = account(base)
        options = {}
        if config:
            try:
                options = options_of(parse(read(config)))
            except Problem:
                config = None
        for apps in libs:
            for manifest in apps.glob('appmanifest_*.acf'):
                app = manifest.stem.split('_')[1]
                if not app.isdigit() or app in found:
                    continue
                folder = data_folder(libs, app)
                install = re.search(r'"installdir"\s+"([^"/\n]+)"', read(manifest), re.I)
                place = apps/'common'/install[1] if install else None
                text = options.get(app, '')
                found[app] = dict(options=text, prefix=shared(text, app, libs), folder=str(folder or ''),
                                  proton=(read(folder/'version').strip()[:60] if folder else ''),
                                  place=str(place) if place and place.is_dir() else '',
                                  art=artwork(base, app), editable=bool(config), flatpak=flatpak)
    return found


def processes():
    for proc in Path('/proc').glob('[0-9]*'):
        try:
            if proc.stat().st_uid == os.getuid():
                args = (proc/'cmdline').read_bytes()
                if args:  # empty for a process that already ended but was not collected
                    yield (proc/'comm').read_text().strip(), args.split(b'\0')
        except OSError:
            continue


def steam_running():
    return any(name == 'steam' for name, _ in processes())


def game_running():
    return any(name == 'reaper' and b'SteamLaunch' in args for name, args in processes())


def with_prefix(options, folder):
    """Launch options with the prefix assignment replaced or removed. Everything else stays."""
    rest = ASSIGN.sub('', options).strip()
    if not folder:
        return '' if rest == '%command%' else rest
    if re.search(r'["\\$`\n]', str(folder)):
        raise Problem('path')
    if '%command%' not in rest:
        rest = ('%command% '+rest).strip()
    return f'{DATA}="{folder}" {rest}'


def steam_command(flatpak, *args):
    command = ['flatpak', 'run', 'com.valvesoftware.Steam'] if flatpak else ['steam']
    return subprocess.Popen([*command, *args], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                            stderr=subprocess.DEVNULL, start_new_session=True)


def change(request):
    app = request['app']
    if not re.fullmatch('[1-9][0-9]{0,11}', app):
        raise Problem('app')
    for base, flatpak in bases():
        libs = libraries(base)
        config = account(base)
        if config and any((apps/f'appmanifest_{app}.acf').is_file() for apps in libs):
            break
    else:
        raise Problem('account')
    folder = None
    if request.get('prefix'):
        folder = data_folder(libs, request['prefix'])
        if not folder:
            raise Problem('prefix')
    if len(request.get('options', '')) > 4000 or re.search(r'[\0\r\n]', request.get('options', '')):
        raise Problem('options')
    was_running = steam_running()
    if was_running:
        if game_running():
            raise Problem('game')
        # Steam keeps this file in memory and overwrites it when it exits, so it has to close first.
        steam_command(flatpak, '-shutdown')
        end = time.monotonic()+45
        while steam_running():
            if time.monotonic() > end:
                raise Problem('running')
            time.sleep(0.5)
        time.sleep(1)
    try:
        text = config.read_text('utf-8', 'surrogateescape')
        before = options_of(parse(text))
        if 'options' in request:
            value = request['options'].strip()
        else:
            own = not folder or request['prefix'] == app
            value = with_prefix(before.get(app, ''), None if own else folder)
        result = write_option(text, app, value)
        after = options_of(parse(result))
        # Exactly this one value may differ.
        if after.get(app) != value or {k: v for k, v in after.items() if k != app} != {
                k: v for k, v in before.items() if k != app}:
            raise Problem('format')
        shutil.copy2(config, config.with_name('localconfig.vdf.mirrors'))
        handle, temp = tempfile.mkstemp(dir=config.parent, prefix='.mirrors-')
        try:
            with os.fdopen(handle, 'w', encoding='utf-8', errors='surrogateescape', newline='') as f:
                f.write(result)
                f.flush()
                os.fsync(f.fileno())
            shutil.copymode(config, temp)
            os.replace(temp, config)
        except BaseException:
            Path(temp).unlink(missing_ok=True)
            raise
    finally:
        if was_running and not steam_running():
            steam_command(flatpak)
    return value


# Other launchers

def lutris():
    games = []
    for path in (HOME/'.local/share/lutris/pga.db', HOME/'.var/app/net.lutris.Lutris/data/lutris/pga.db'):
        if not path.is_file():
            continue
        try:
            db = sqlite3.connect(f'{path.as_uri()}?mode=ro', uri=True, timeout=2)
            try:
                rows = db.execute("select id, name, service from games where installed=1 and name is not null").fetchall()
            finally:
                db.close()
        except sqlite3.Error:
            continue
        for ident, name, service in rows:
            if service != 'steam':  # already listed by Steam itself
                games.append(dict(source='Lutris', target=str(ident), name=str(name), flatpak='.var' in path.parts))
    return games


def load(path):
    try:
        return json.loads(read(path) or 'null')
    except ValueError:
        return None


def heroic():
    games = []
    for flatpak in (False, True):
        base = HOME/('.var/app/com.heroicgameslauncher.hgl/config/heroic' if flatpak else '.config/heroic')
        own = load(base/'sideload_apps/library.json')
        for g in (own.get('games') or []) if isinstance(own, dict) else []:
            if isinstance(g, dict) and g.get('is_installed', True) and g.get('app_name'):
                games.append(dict(source='Heroic', target=str(g['app_name']), name=str(g.get('title') or g['app_name']),
                                  flatpak=flatpak))
        library = load(base/'store_cache/nile_library.json')
        titles = {str(g.get('app_name')): g.get('title') for g in (library.get('library') or [])
                  if isinstance(g, dict)} if isinstance(library, dict) else {}
        installed = load(base/'nile_config/nile/installed.json')
        for g in installed if isinstance(installed, list) else []:
            if isinstance(g, dict) and g.get('id'):
                name = titles.get(str(g['id'])) or Path(str(g.get('path') or g['id'])).name
                games.append(dict(source='Amazon', target=str(g['id']), name=str(name), flatpak=flatpak))
    return games


SKIP = re.compile(r'(?i)^(?:unins.*|.*uninst.*|setup.*|.*installer|update(?:r)?|.*crash.*|vc_?redist.*|vcredist.*|dxsetup'
                  r'|dxwebsetup|dotnet.*|redist.*|.*helper|.*service|iexplore|wmplayer|wordpad|notepad|wabmig)\.exe$')
FOLDERS = {'windows', 'programdata', 'common files', 'internet explorer', 'windows media player', 'windows nt',
           'temp', '_redist', '_commonredist', 'redist', '__installer', 'dotnet', 'directx'}


def wine():
    """Programs installed inside ordinary Wine prefixes. Launchers with their own Wine builds are left alone."""
    roots = [HOME/'.wine', *sorted((HOME/'.local/share/wineprefixes').glob('*')), *sorted((HOME/'Games').glob('*'))]
    found = []
    for prefix in roots:
        drive = prefix/'drive_c'
        if not drive.is_dir() or not (prefix/'system.reg').is_file():
            continue
        for folder, names, files in os.walk(drive):
            depth = len(Path(folder).relative_to(drive).parts)
            names[:] = sorted(n for n in names if n.casefold() not in FOLDERS and depth < 8 and
                              not os.path.islink(os.path.join(folder, n)))
            for f in sorted(files):
                path = os.path.join(folder, f)
                if f.casefold().endswith('.exe') and not SKIP.match(f) and os.path.isfile(path) and not os.path.islink(path):
                    found.append(dict(file=path, prefix=str(prefix)))
            if len(found) >= 300:
                return found
    return found


def main():
    if sys.argv[1:] == ['scan']:
        print(json.dumps(dict(steam=steam_state(), running=steam_running(), games=lutris()+heroic(), wine=wine())))
        return
    if sys.argv[1:] == ['steam']:
        try:
            print(json.dumps(dict(ok=True, options=change(json.loads(sys.stdin.readline(16384))))))
        except Problem as e:
            print(json.dumps(dict(error=str(e))))
        except (OSError, ValueError, KeyError, TypeError):
            print(json.dumps(dict(error='file')))
        return
    sys.exit('Usage: clients.py scan | steam')


if __name__ == '__main__':
    main()
