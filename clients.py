"""Read other launchers' libraries, and start one Steam game with another prefix or Proton.

scan                             print JSON about Steam games, prefixes and Protons, Lutris, Heroic and Wine programs
run APP PREFIX PROTON [ARGS...]  start a Steam or shortcut game directly. Empty PREFIX or PROTON means Steam's own choice
Steam's settings are only ever read. The choice made in Mirrors lives in Mirrors and lasts for one launch.
"""
import json
import os
from pathlib import Path
import re
import sqlite3
import subprocess
import struct
import sys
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


def nodes(data, at, keys=None):
    """Valve's binary key/value tree. keys is a string table, or None when names are stored in place."""
    def text():
        nonlocal at
        end = data.index(b'\0', at)
        out = data[at:end].decode('utf-8', 'replace')
        at = end+1
        return out

    def level(depth):
        nonlocal at
        if depth > 40:
            raise ValueError
        out = {}
        while at < len(data):
            kind = data[at]
            at += 1
            if kind == 8:
                break
            if keys is None:
                name = text()
            else:
                name = keys[struct.unpack_from('<I', data, at)[0]]
                at += 4
            if kind == 0:
                value = level(depth+1)
            elif kind == 1:
                value = text()
            elif kind in (2, 3, 4, 6):
                value = struct.unpack_from('<I', data, at)[0]
                at += 4
            elif kind in (7, 10):
                value = struct.unpack_from('<Q', data, at)[0]
                at += 8
            else:
                raise ValueError
            out[name.casefold()] = value
        return out
    return level(0)


def table(data, at, count):
    out = []
    for _ in range(count):
        end = data.index(b'\0', at)
        out.append(data[at:end].decode('utf-8', 'replace'))
        at = end+1
    return out


def appinfo(base, wanted):
    """Names and start commands Steam keeps for its games: 256 small files, or one file in older clients."""
    found, wanted = {}, {int(w) for w in wanted}

    def keep(app, data, at, keys):
        try:
            tree = nodes(data, at, keys)
            found[str(app)] = tree.get('appinfo', tree)
        except (ValueError, IndexError, struct.error):
            pass
    for path in sorted((base/'appcache/appinfo').glob('appinfo_*.vdf')):
        try:
            data = path.read_bytes()
            magic, _, _, _, count, index, strings, size, _ = struct.unpack_from('<9I', data)
            if magic & 0xffffff != 0x56442a or index != count*80:
                continue
            rows = [struct.unpack_from('<3I', data, 44+i*80) for i in range(count)]
            keys = None
            for app, at, length in rows:
                if app in wanted:
                    keys = keys or table(data, 44+index, strings)
                    at += 44+index+size
                    keep(app, data[:at+length], at+20, keys)
        except (OSError, ValueError, struct.error):
            continue
    try:
        data = (base/'appcache/appinfo.vdf').read_bytes() if not found else b''
        magic = struct.unpack_from('<I', data)[0] if data else 0
        if magic in (0x07564427, 0x07564428, 0x07564429):
            at, keys = 8, None
            if magic == 0x07564429:
                where = struct.unpack_from('<Q', data, 8)[0]
                keys, at = table(data, where+4, struct.unpack_from('<I', data, where)[0]), 16
            skip = 40 if magic == 0x07564427 else 60
            while (app := struct.unpack_from('<I', data, at)[0]):
                size = struct.unpack_from('<I', data, at+4)[0]
                if app in wanted:
                    keep(app, data[:at+8+size], at+8+skip, keys)
                at += 8+size
    except (OSError, ValueError, struct.error):
        pass
    return found


def locate(folder, name):
    """A file below folder from a Windows or Linux style name, ignoring case."""
    here = folder
    for part in re.split(r'[\\/]+', name.strip()):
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
    return here if here.is_file() else None


def starts(info, place):
    """Installed start commands: (runs on Linux, file, arguments, folder), Steam's default first."""
    launch = info.get('config', {}).get('launch', {}) if isinstance(info.get('config'), dict) else {}
    rows = []
    for key, item in launch.items() if isinstance(launch, dict) else []:
        if not isinstance(item, dict) or not isinstance(item.get('executable'), str):
            continue
        config = item.get('config') if isinstance(item.get('config'), dict) else {}
        system = str(config.get('oslist') or 'windows')
        if config.get('betakey') or config.get('ownsdlc') or ('linux' not in system and 'windows' not in system):
            continue
        file = locate(place, item['executable'])
        if file:
            rank = (str(item.get('type', 'default')) not in ('default', 'none', ''), int(key) if key.isdigit() else 999)
            # Some games list their .exe under Linux as well, that still means Proton.
            rows.append((rank, 'linux' in system and file.suffix.casefold() not in ('.exe', '.bat'), file, str(item.get('arguments', '')), str(item.get('workingdir', ''))))
    return [r[1:] for r in sorted(rows, key=lambda r: r[0])]


def shortcuts(config):
    """Programs the player added to Steam by hand."""
    path = config.parent/'shortcuts.vdf' if config else None
    try:
        rows = nodes(path.read_bytes(), 0).get('shortcuts', {}) if path and path.stat().st_size < 1 << 25 else {}
    except (OSError, ValueError, IndexError, struct.error):
        return {}
    found = {}
    for row in rows.values():
        if isinstance(row, dict) and isinstance(row.get('appid'), int) and row['appid'] >= 1 << 31:
            exe = str(row.get('exe', ''))
            found[str(row['appid'])] = dict(name=re.sub(r'(?i)\.exe$', '', str(row.get('appname', '')).strip())[:200] or 'EXE', exe=exe.strip().strip('"'),
                                            cwd=str(row.get('startdir', '')).strip().strip('"'),
                                            options=str(row.get('launchoptions', '')))
    return found


def protons(base, libs):
    """Every Proton Steam can use: {name Steam uses: (title, folder)}."""
    found = {}
    for apps in libs:
        for folder in sorted((apps/'common').glob('Proton*')):
            if os.access(folder/'proton', os.X_OK):
                name = folder.name
                if m := re.match(r'Proton (\d+)\.(\d+)', name):
                    key = 'proton_'+m[1]+('' if m[2] == '0' else m[2])
                else:
                    key = 'proton_'+re.sub(r'[^a-z0-9]+', '_', name[6:].casefold()).strip('_')
                found.setdefault(key, (name.replace(' - ', ' '), folder))
    for tools in (base/'compatibilitytools.d', Path('/usr/share/steam/compatibilitytools.d')):
        for spec in sorted(tools.glob('*/compatibilitytool.vdf')):
            try:
                rows = descend(parse(read(spec)), ['compatibilitytools', 'compat_tools'])
            except Problem:
                continue
            for name, item, *_ in rows[1] if rows else []:
                place = child(item, 'install_path', str) if isinstance(item, list) else None
                folder = (spec.parent/place[1]).resolve() if place else spec.parent
                if os.access(folder/'proton', os.X_OK):
                    title = child(item, 'display_name', str)
                    found.setdefault(name, (title[1] if title else name, folder))
    return found


def mapping(base):
    """Which compatibility tool the player chose in Steam, per game. '0' is the default for all."""
    try:
        rows = descend(parse(read(base/'config/config.vdf')), ['InstallConfigStore', 'Software', 'Valve', 'Steam', 'CompatToolMapping'])
    except Problem:
        return {}
    chosen = {}
    for app, item, *_ in rows[1] if rows else []:
        name = child(item, 'name', str) if isinstance(item, list) else None
        if name and name[1]:
            chosen[app] = name[1]
    return chosen


COMMON = {'microsoft', 'temp', 'wine', 'openvr', 'd3dscache', 'programs', 'crashdumps', 'unrealengine', 'nvidia', 'nvidia corporation',
          'cache', 'unity', 'packages', 'my games', 'mozilla', 'steam', 'crashreportclient', 'my music', 'my pictures', 'my videos',
          'internet explorer', 'windows media player', 'windows nt', 'common files', 'amd', 'intel', 'gog.com', 'epic games', 'goldberg steamemu saves',
          'gse saves', 'games', 'cef', 'sentry', 'dotnet', 'windowspowershell', 'fontconfig', 'electron', 'videos', 'music', 'pictures', 'downloads', 'dxvk', 'cryptneturlcache', 'templates'}


def guess(folder):
    """A readable name for a prefix whose game is gone, from the folders the game left behind."""
    drive = folder/'pfx/drive_c'
    best = (0, '')
    for pattern in ('AppData/LocalLow/*/*', 'AppData/Roaming/*', 'AppData/Local/*', 'Documents/My Games/*', 'Saved Games/*', 'Documents/*'):
        for path in drive.glob('users/steamuser/'+pattern):
            try:
                if path.name.casefold() not in COMMON and not path.name.startswith('.') and path.is_dir() and not path.is_symlink():
                    best = max(best, (path.stat().st_mtime, path.name[:80]))
            except OSError:
                continue
    if not best[1]:
        for path in (*drive.glob('Program Files/*'), *drive.glob('Program Files (x86)/*'), *drive.glob('Games/*')):
            if path.name.casefold() not in COMMON and path.is_dir():
                return path.name[:80]
    return best[1]


def steam_state(only=None):
    """(games, prefixes without a game, client folder). only limits the work to one game."""
    found, left = {}, []
    for base, flatpak in bases():
        libs = libraries(base)
        config = account(base)
        try:
            options = options_of(parse(read(config))) if config else {}
        except Problem:
            options = {}
        tools, chosen = protons(base, libs), mapping(base)

        def entry(app, text, native, place, **more):
            folder = data_folder(libs, app)
            tool = tools.get(chosen.get(app) or chosen.get('0') or 'proton_experimental') or tools.get('proton_experimental')
            return dict(options=text, prefix=shared(text, app, libs), folder=str(folder or ''),
                        version=(read(folder/'version').strip()[:60] if folder else ''),
                        proton=re.sub(r' \(steam linux runtime\)$', '', tool[0], flags=re.I) if tool else '', tool=str(tool[1]) if tool else '', native=native,
                        place=str(place or ''), flatpak=flatpak, base=str(base), **more)
        manifests = {}
        for apps in libs:
            for manifest in apps.glob('appmanifest_*.acf'):
                app = manifest.stem.split('_')[1]
                if app.isdigit() and app not in found and (only is None or app == only):
                    manifests.setdefault(app, (apps, manifest))
        orphans = {}
        if only is None:
            for apps in libs:
                for folder in (apps/'compatdata').glob('[0-9]*'):
                    if folder.name.isdigit() and (folder/'pfx/drive_c').is_dir():
                        orphans.setdefault(folder.name, folder)
        info = appinfo(base, [*manifests, *(o for o in orphans if int(o) < 1 << 31)])
        for app, (apps, manifest) in manifests.items():
            install = re.search(r'"installdir"\s+"([^"/\n]+)"', read(manifest), re.I)
            place = apps/'common'/install[1] if install else None
            place = place if place and place.is_dir() else None
            rows = starts(info.get(app, {}), place) if place else []
            native = app not in chosen and any(r[0] for r in rows)
            windows = next((r for r in rows if not r[0]), None)
            found[app] = entry(app, options.get(app, ''), native, place, name='', art=artwork(base, app), library=str(apps.parent),
                               exe=str(windows[1]) if windows else '', args=windows[2] if windows else '',
                               cwd=windows[3] if windows else '')
        for app, item in shortcuts(config).items():
            if app in found or (only is not None and app != only):
                continue
            exe = Path(item['exe'])
            windows = exe.suffix.casefold() in ('.exe', '.bat', '.msi', '.com')
            grid = config.parent/'grid'
            art = next((str(f) for s in ('p.png', 'p.jpg', '.png', '.jpg') if (f := grid/(app+s)).is_file()), '')
            found[app] = entry(app, item['options'], not windows, exe.parent if exe.is_absolute() and exe.parent.is_dir() else None,
                               name=item['name'], art=art, library=str(base), exe=str(exe) if windows and exe.is_file() else '',
                               args='', cwd=item['cwd'])
        for app, folder in sorted(orphans.items(), key=lambda o: int(o[0])):
            if app not in found:
                common = info.get(app, {}).get('common')
                name = str(common.get('name', '')) if isinstance(common, dict) else ''
                left.append(dict(id=app, name=(name or guess(folder))[:90], folder=str(folder),
                                 version=read(folder/'version').strip()[:60]))
    return found, left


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


def wait_for_steam(game):
    """The game talks to the Steam client, so it has to be open and signed in."""
    if steam_running():
        return
    print('Starting Steam', flush=True)
    log = Path(game['base'])/'logs/connection_log.txt'
    size = log.stat().st_size if log.is_file() else 0
    command = ['flatpak', 'run', 'com.valvesoftware.Steam', '-silent'] if game['flatpak'] else ['steam', '-silent']
    # Its own unit, otherwise stopping the game would stop Steam too.
    screen = ['--setenv='+k for k in ('DISPLAY', 'WAYLAND_DISPLAY', 'XAUTHORITY', 'XDG_SESSION_TYPE', 'XDG_CURRENT_DESKTOP') if k in os.environ]
    subprocess.run(['systemd-run', '--user', '--collect', '--quiet', *screen, *command], stdin=subprocess.DEVNULL, check=False)
    end = time.monotonic()+90
    while time.monotonic() < end:
        time.sleep(1)
        try:
            with log.open('rb') as f:
                f.seek(size if log.stat().st_size >= size else 0)
                if re.search(rb"LogOnResponse\(\)[^\n]*(?:'OK'|processing complete)", f.read()):
                    time.sleep(2)
                    return
        except OSError:
            pass
    print('Steam did not report a sign-in, starting anyway', flush=True)


def runtime(manifest, libs):
    """The container a Proton asks for, as Steam would wrap it."""
    names = {'4183110': 'SteamLinuxRuntime_4', '1628350': 'SteamLinuxRuntime_sniper', '1391110': 'SteamLinuxRuntime_soldier'}
    need = re.search(r'"require_tool_appid"\s+"(\d+)"', manifest)
    if not need:
        return None
    for apps in libs:
        folder = apps/'common'/names.get(need[1], 'none')
        if os.access(folder/'_v2-entry-point', os.X_OK):
            return folder
    raise Problem('runtime '+names.get(need[1], need[1]))


def split(text):
    import shlex
    try:
        return shlex.split(text)
    except ValueError:
        return text.split()


def plan(app, prefix, proton, extra):
    """(command, environment, folder) for one direct launch."""
    game = steam_state(app)[0].get(app)
    if not game or not game['exe']:
        raise Problem('exe')
    base, exe = Path(game['base']), Path(game['exe'])
    libs = libraries(base)
    tool = Path(proton or game['tool'])
    if not (proton or game['tool']) or not os.access(tool/'proton', os.X_OK):
        raise Problem('proton')
    if prefix:
        data = Path(prefix)
        if not data.is_absolute() or not data.is_dir():
            raise Problem('prefix')
    else:
        # Exactly the folder Steam itself would create for this game.
        data = data_folder(libs, app) or Path(game['library'])/'steamapps/compatdata'/app
        data.mkdir(parents=True, exist_ok=True)
    box = runtime(read(tool/'toolmanifest.vdf'), libs)
    added = int(app) >= 1 << 31
    ident = str(int(app) << 32 | 0x02000000) if added else app
    install = game['place'] or str(exe.parent)
    env = dict(SteamAppId='0' if added else app, SteamGameId=ident, SteamOverlayGameId=ident, SteamClientLaunch='1', SteamEnv='1',
               STEAM_COMPAT_APP_ID='0' if added else app, STEAM_COMPAT_DATA_PATH=str(data),
               STEAM_COMPAT_CLIENT_INSTALL_PATH=str(base), STEAM_COMPAT_INSTALL_PATH=install,
               STEAM_COMPAT_LIBRARY_PATHS=':'.join(str(a.parent) for a in libs),
               STEAM_COMPAT_TOOL_PATHS=':'.join(str(p) for p in (tool, box) if p),
               STEAM_COMPAT_SHADER_PATH=str(Path(game['library'])/'steamapps/shadercache'/app),
               STEAM_COMPAT_MOUNTS=':'.join(str(p) for p in (tool, box, data) if p))
    command = [str(box/'_v2-entry-point'), '--verb=waitforexitandrun', '--'] if box else []
    command += [str(tool/'proton'), 'waitforexitandrun', str(exe), *split(game['args']), *extra]
    if added:
        folder = Path(game['cwd']) if game['cwd'] and Path(game['cwd']).is_dir() else exe.parent
    else:
        folder = Path(install, *re.split(r'[\\/]+', game['cwd'])) if game['cwd'] else exe.parent if not game['place'] else Path(install)
    return command, env, folder if folder.is_dir() else exe.parent, game, added


def run(app, prefix, proton, *extra):
    try:
        command, env, folder, game, added = plan(app, prefix, proton, extra)
    except Problem as e:
        sys.exit('Mirrors: '+str(e))
    if not added:
        wait_for_steam(game)
    print('Mirrors: prefix', env['STEAM_COMPAT_DATA_PATH'], '· Proton', command[command.index('waitforexitandrun')-1], flush=True)
    os.chdir(folder)
    os.execvpe(command[0], command, {**os.environ, **env})


# Other launchers

def lutris():
    games = []
    for path in (HOME/'.local/share/lutris/pga.db', HOME/'.var/app/net.lutris.Lutris/data/lutris/pga.db'):
        if not path.is_file():
            continue
        try:
            db = sqlite3.connect(f'{path.as_uri()}?mode=ro', uri=True, timeout=2)
            try:
                rows = db.execute("select id, name, service, runner from games where installed=1 and name is not null").fetchall()
            finally:
                db.close()
        except sqlite3.Error:
            continue
        for ident, name, service, runner in rows:
            if service != 'steam':  # already listed by Steam itself
                games.append(dict(source='Lutris', target=str(ident), name=str(name), flatpak='.var' in path.parts,
                                  native=runner == 'linux'))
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
                                  flatpak=flatpak, native=(g.get('install') or {}).get('platform') == 'linux'))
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
        steam, left = steam_state()
        print(json.dumps(dict(steam=steam, left=left, games=lutris()+heroic(), wine=wine())))
    elif sys.argv[1:2] == ['run'] and len(sys.argv) >= 5 and re.fullmatch('[1-9][0-9]{0,9}', sys.argv[2]):
        run(*sys.argv[2:])
    else:
        sys.exit('Usage: clients.py scan | run APP PREFIX PROTON [ARGS...]')


if __name__ == '__main__':
    main()
