"""Short-lived I/O jobs. Never installs system packages or runs a shell."""
from pathlib import Path
from urllib.error import HTTPError
from urllib.request import Request, urlopen
from urllib.parse import urlencode, urlsplit
import difflib
import unicodedata
import signal
import hashlib, json, os, re, shutil, subprocess, sys, tempfile

root = Path(__file__).resolve().parent.parent
cache = root / 'cache'
runners = root / 'runners'
def tell(value):
    print(value, flush=True)
def fetch(url, limit=2500000):
    if not url.startswith('https://'):
        raise ValueError('HTTPS required')
    with urlopen(Request(url,headers={'User-Agent':'Mirrors-Linux/1.0'}),timeout=14) as f:
        data=f.read(limit+1)
        if len(data)>limit:
            raise ValueError('Response too large')
        return data
def words(text):
    text = unicodedata.normalize('NFKD', text.replace('™', '')).casefold().replace('ı', 'i')
    return ' '.join(''.join(c if c.isalnum() else ' ' for c in text
                            if not unicodedata.category(c).startswith('M')).split())


def normalize(text):
    return words(text).replace(' ', '')


GENERIC = {'setup', 'launcher', 'installer', 'game', 'start', 'uninstall', 'play', 'main', 'app', 'bin', 'win64',
           'win32', 'x64', 'x86', 'build', 'windows', 'binaries', 'nw', 'release', 'shipping', 'client'}
NOISE = re.compile(r'(?i)\b(?:v(?:er(?:sion)?)?\s?\d[\w.]*|\d+(?:\.\d+)+\w*|\d+-\d+|build\s?\d+|early access|demo|pc game|pc|gog|steam'
                   r'|repack|ankergames|win(?:dows)?\s?(?:32|64)?|x64|x86|64|32|bit|shipping|setup|launcher|launch|final|en'
                   r'|definitive edition|deluxe edition|complete edition|goty|game of the year edition)\b')


def tidy(name):
    """Turn a file or folder name into something a store search understands."""
    text = re.sub(r'\[[^\]]*\]|\([^)]*\)', ' ', name)
    text = re.sub(r'(?i)\.exe$', '', text)
    text = NOISE.sub(' ', text) if usable(NOISE.sub(' ', text)) else text
    if ' ' not in text.strip():
        text = re.sub(r'(?<=[a-z])(?=[A-Z])|(?<=[A-Z])(?=[A-Z][a-z])|(?<=[a-z])(?=\d)', ' ', text)
    text = re.sub(r'[_+]|(?<!\d)\.|\.(?!\d)|\s-|-(?=[A-Za-z])', ' ', text)
    clean = ' '.join(NOISE.sub(' ', text).split()).strip(' -.')
    return clean if len(normalize(clean)) >= 2 else ' '.join(text.split())


def store(term):
    query = urlencode(dict(term=term[:90], l='english', cc='US'))
    results = json.loads(fetch('https://store.steampowered.com/api/storesearch/?'+query))
    found = {}
    for item in results.get('items', []):
        ident = str(item.get('id', ''))
        if item.get('type', 'app') == 'app' and re.fullmatch('[1-9][0-9]{0,11}', ident):
            found[ident] = item
    return found


def usable(name):
    key = normalize(name)
    return len(key) >= 2 and key not in GENERIC


def candidates(name):
    key = normalize(name)
    if not usable(name):
        return {}
    found = {}
    for term in dict.fromkeys((words(name), key)):
        found = {i: item for i, item in store(term).items() if normalize(item.get('name', '')) == key}
        if found:
            break
    return found


def similar(name, item):
    a, b = normalize(name), normalize(item.get('name', ''))
    if len(a) >= 6 and b.startswith(a):  # "Hollow Knight" and "Hollow Knight: Voidheart Edition"
        return 0.9
    return difflib.SequenceMatcher(None, a, b).ratio()


def lookup(name, hint=''):
    """Exact titles first, then the closest title. Returns matches, best first, and everything the store offered."""
    names = [n for n in dict.fromkeys((name, tidy(name), tidy(hint))) if usable(n)]
    for n in names:
        if found := candidates(n):
            return found, found
    offered = {}
    for n in names:
        results = store(words(n))
        offered |= results
        best = max(results, key=lambda i: similar(n, results[i]), default=None)
        if best and similar(n, results[best]) >= 0.86:
            return {best: results[best]}, offered
    return {}, offered


class Missing(ValueError):
    """The store answered, but has nothing suitable."""


def picture(ident, item):
    urls = [f'https://shared.akamai.steamstatic.com/store_item_assets/steam/apps/{ident}/library_600x900.jpg',
            f'https://cdn.akamai.steamstatic.com/steam/apps/{ident}/library_600x900.jpg']
    def header():
        # Newer games keep their pictures under unpredictable names.
        details = json.loads(fetch(f'https://store.steampowered.com/api/appdetails?appids={ident}&filters=basic&l=english'))
        return (details.get(ident) or {}).get('data', {}).get('header_image', '')
    for source in [*urls, header, item.get('tiny_image', '')]:
        try:
            url = source() if callable(source) else source
            if not (urlsplit(url).hostname or '').endswith(('.steamstatic.com', '.akamaihd.net')):
                continue
            data = fetch(url, 8000000)
            if data.startswith((b'\xff\xd8', b'\x89PNG', b'RIFF')):
                return data
        except (OSError, ValueError, AttributeError) as e:
            if isinstance(e, OSError) and not isinstance(e, HTTPError):
                raise  # offline
    raise Missing('No cover')


def cover(mode, name, selected='', hint=''):
    """auto: the best match or nothing. pick: a list when the title is not certain."""
    if selected:
        if not re.fullmatch('[1-9][0-9]{0,11}', selected):
            raise ValueError('ID')
        found = {selected: {}}
    else:
        found, offered = lookup(name, hint)
        if mode == 'pick' and (len(found) != 1 or normalize(next(iter(found.values())).get('name', '')) != normalize(name)):
            choices = found | offered
            if not choices:
                raise Missing('No match')
            tell(json.dumps({key: str(item.get('name', ''))[:120] for key, item in list(choices.items())[:12]}))
            return
        if not found:
            raise Missing('No match')
    ident = next(iter(found))
    sys.stdout.buffer.write(picture(ident, found[ident]))


# A local Valve tool is snapshotted, never run or edited in its source tree.
def valve_key(folder):
    stamp=(folder/'version').read_text().strip().split()[-1]
    name=stamp.removesuffix('-x86_64')
    for tag,channel in [('experimental-', 'Experimental'), ('hotfix-', 'Hotfix'), ('proton-', 'Stable')]:
        if name.startswith(tag):
            release=name[len(tag):]
            if re.fullmatch(r'[0-9][A-Za-z0-9_.-]{0,55}', release):
                return 'Valve-'+channel+'-'+release
    raise ValueError('Unsupported version: '+stamp)

def local_valve():
    bases=[Path.home()/s for s in ['.local/share/Steam', '.steam/steam',
            '.var/app/com.valvesoftware.Steam/.local/share/Steam']]
    libraries=set()
    for base in bases:
        apps=base/'steamapps'
        if not apps.is_dir():continue
        libraries.add(apps.resolve())
        vdf=apps/'libraryfolders.vdf'
        if vdf.is_file():
            for loc in re.findall(r'"path"\s+"([^"]+)"',vdf.read_text(errors='replace')):
                if loc.startswith('/'):libraries.add(Path(loc)/'steamapps')
    found={}
    for apps in sorted(libraries):
        for path in sorted((apps/'common').glob('Proton*')):
            if not re.fullmatch(r'Proton (?:[0-9]+\.[0-9]+|(?:- )?Experimental|Hotfix)',path.name):continue
            if not (path/'proton').is_file() or not (path/'toolmanifest.vdf').is_file():continue
            try:found[valve_key(path)]=path
            except (OSError,ValueError,IndexError):continue
    return found

def validate(folder):
    for rel in ['proton','version','toolmanifest.vdf','files/bin/wineserver']:
        file=folder/rel
        if not file.is_file() or not file.resolve().is_relative_to(folder.resolve()):raise ValueError(rel)
    if not os.access(folder/'proton', os.X_OK):raise ValueError('Not executable')
    for path in folder.rglob('*'):
        if path.is_symlink() and (os.path.isabs(os.readlink(path)) or
                not path.resolve().is_relative_to(folder.resolve())):
            raise ValueError('External link: '+path.name)

def valve_revision(folder):
    h = hashlib.sha256()
    for name in ("version", "proton", "toolmanifest.vdf", "files/bin/wineserver"):
        with (folder/name).open("rb") as f:
            h.update(hashlib.file_digest(f, "sha256").digest())
    return h.hexdigest()


CACHY = Path('/usr/share/steam/compatibilitytools.d/proton-cachyos-slr')


def identical(target, item, digest):
    # Copies made by install.sh or old releases have no build record. Compare their files instead.
    try:
        if item.get('source') == 'local':
            return valve_revision(target) == digest
        return bool(item.get('system')) and valve_revision(target) == valve_revision(CACHY)
    except OSError:
        return False


def revision(item):
    key = item['key']
    digest = item.get('digest') or item.get('sha512')
    if not digest:
        return item
    target = runners/key
    if target.exists():
        record = target/'.mirrors-build'
        prior = ''
        if not target.is_symlink() and not record.is_symlink() and record.is_file():
            with record.open('rb') as f:
                prior = f.read(129).decode('ascii', 'ignore')
        if prior != digest and (prior or target.is_symlink() or not identical(target, item, digest)):
            item = dict(item, base=key, key=key+'-rev-'+digest[:16],
                        state='update' if prior else 'unknown')
    return item


def publish(folder,key,digest):
    if folder.resolve()!=folder or runners.resolve()!=runners or not folder.is_relative_to(cache):
        raise ValueError("Invalid runner location")
    with (folder/'.mirrors-build').open('x') as record:
        record.write(digest)
    validate(folder)
    target=runners/key
    if target.exists() or target.is_symlink():raise FileExistsError(key)
    folder.rename(target)
    tell(100)

def import_valve(key, target, digest):
    source=local_valve()[key]
    version=(source/'version').read_bytes()
    with tempfile.TemporaryDirectory(dir=cache) as td:
        copy=Path(td)/'tool'
        files=[f for f in source.rglob('*') if not f.is_symlink() and f.is_file()]
        size=sum(f.stat().st_size for f in files)
        total=0
        last=-1
        def transfer(src,dst):
            nonlocal total,last
            shutil.copy2(src,dst)
            total+=os.stat(dst).st_size
            percent=min(94,94*total//max(size,1))
            if percent!=last:tell(percent);last=percent
            return dst
        shutil.copytree(source,copy,symlinks=True,copy_function=transfer,
                        ignore=shutil.ignore_patterns('__pycache__','dist.lock','user_settings.py'))
        if (source/'version').read_bytes()!=version or valve_key(copy)!=key:
            raise ValueError('Steam updated this build during import. Retry.')
        tell(96)
        if valve_revision(copy)!=digest or valve_revision(source)!=digest:
            raise ValueError('Local build changed. Refresh the catalog.')
        publish(copy,target,digest)

def community(repo):
    api='https://api.github.com/repos/'+repo+'/releases?per_page=30'
    for release in json.loads(fetch(api)):
        if release['draft'] or release['prerelease']:continue
        for asset in release['assets']:
            name=asset['name']
            if not re.fullmatch(r'(?:GE-Proton|UMU-Proton-)[0-9.-]+[a-z]?(?:-x86_64)?\.tar\.gz',name):continue
            key=name[:-7].removesuffix('-x86_64')
            digest=asset.get('digest') or ''
            if digest.startswith('sha256:'):
                check=dict(digest=digest[7:])
            else:
                checksum=next((v for v in release['assets'] if v['name']==name[:-7]+'.sha512sum'),None)
                if not checksum:continue
                expected = asset['browser_download_url'].removesuffix('.tar.gz')+'.sha512sum'
                if checksum['browser_download_url'] != expected or not expected.startswith('https://github.com/'+repo+'/'):
                    continue
                fields=fetch(expected,4096).decode().strip().split()
                if len(fields)!=2 or fields[1].lstrip('*')!=name or not re.fullmatch('[a-f0-9]{128}',fields[0]):
                    continue
                check=dict(sha512=fields[0])
            yield dict(key=key,url=asset['browser_download_url'],size=asset['size'],**check)

def catalog():
    items=[]
    for k, folder in sorted(local_valve().items(),reverse=True):
        try:
            items.append(dict(key=k,source='local',digest=valve_revision(folder)))
        except OSError:
            continue
    if shutil.which('bwrap'):
        items.append(dict(key='Valve-Experimental',source='anonymous'))
    warn=False
    try:
        cmd=['/usr/bin/pacman','-Sddp','--cachedir',str(cache),'--print-format','%v|%l|%h|%s','proton-cachyos-slr']
        p=subprocess.run(cmd,capture_output=True,text=True,timeout=10,check=True)
        version,url,digest,size=p.stdout.strip().splitlines()[-1].split('|')
        local=subprocess.run(['/usr/bin/pacman','-Q','proton-cachyos-slr'],capture_output=True,text=True,timeout=10)
        items.append(dict(key='CachyOS-'+version.split(':')[-1].split('-')[0],url=url,digest=digest,size=int(size),
                          system=local.stdout.split()[1:]==[version]))
    except Exception as e:
        warn=True
        print(e,file=sys.stderr)
    tell(json.dumps([revision(item) for item in items]))
    for repo in ['Open-Wine-Components/umu-proton','GloriousEggroll/proton-ge-custom']:
        try:
            items.extend(community(repo))
            tell(json.dumps([revision(item) for item in items]))
        except Exception as e:
            warn=True
            print(e,file=sys.stderr)
    if warn:sys.exit(2)

def download(url,archive,size,limit=90):
    if not url.startswith('https://'):raise ValueError('HTTPS required')
    with urlopen(Request(url,headers={'User-Agent':'Mirrors-Linux/1.0'}),timeout=55) as f,archive.open('wb') as out:
        total=int(f.headers.get('Content-Length',0)) or size or 1
        last=-1
        while chunk:=f.read(1024*512):
            if size and out.tell()+len(chunk)>size:raise ValueError("Unexpected archive size")
            out.write(chunk)
            percent=min(limit,out.tell()*limit//total)
            if percent!=last:tell(percent);last=percent

def install(item):
    key=item.get('base',item['key'])
    if item.get('source')=='anonymous' and key=='Valve-Experimental':return anonymous()
    digest=item.get('digest') or item.get('sha512','')
    algo='sha512' if 'sha512' in item else 'sha256'
    if not re.fullmatch(r'[a-f0-9]{'+str(hashlib.new(algo).digest_size*2)+'}',digest):
        raise ValueError('Missing checksum')
    target=item['key']
    if target not in (key, key+'-rev-'+digest[:16]):raise ValueError('Invalid target')
    if (runners/target).exists():raise FileExistsError(target)
    if item.get('source')=='local':return import_valve(key,target,digest)
    if not re.fullmatch(r'(GE-Proton|CachyOS-|UMU-Proton-)[0-9.-]+[a-z]?',key):raise ValueError(key)
    url=item['url']
    filename=Path(urlsplit(url).path).name
    with tempfile.TemporaryDirectory(dir=cache) as d:
        tmp=Path(d)
        local=Path('/var/cache/pacman/pkg')/filename
        archive=tmp/'archive'
        def matches(path):
            if not path.is_file() or path.is_symlink():
                return False
            with path.open('rb') as f:
                return hashlib.file_digest(f,algo).hexdigest()==digest
        if key.startswith('CachyOS-') and matches(local):
            archive=local
        elif matches(cache/filename):
            archive=cache/filename
        else:download(url,archive,item['size'])
        tell(92)
        with archive.open('rb') as f:
            if hashlib.file_digest(f,algo).hexdigest()!=digest:raise ValueError(algo+' mismatch')
        tell(95)
        subprocess.run(['/usr/bin/bsdtar','-xf',str(archive),'-C',d,'--no-same-owner'],check=True)
        if key.startswith('CachyOS-'):directory=tmp/'usr/share/steam/compatibilitytools.d/proton-cachyos-slr'
        else:
            matches=[p for p in tmp.iterdir() if p.is_dir() and not p.is_symlink() and (p/'proton').is_file()]
            if len(matches)!=1:raise ValueError('Invalid runner layout')
            directory=matches[0]
        publish(directory,target,digest)

def finish_experimental(tool):
    key=valve_key(tool)
    if not key.startswith('Valve-Experimental-'):raise ValueError('Unexpected Valve build')
    digest=valve_revision(tool)
    key=revision(dict(key=key,digest=digest))['key']
    if (runners/key).exists():
        validate(runners/key)
        tell(100)
    else:
        record = tool/'.mirrors-build'
        if record.exists():record.unlink()
        publish(tool,key,digest)
    tell('installed:'+key)

def anonymous():
    # SteamCMD is confined to a temporary HOME, with no user Steam data or login.
    with tempfile.TemporaryDirectory(dir=cache) as td:
        work=Path(td)
        archive=work/'bootstrap.tar.gz'
        download('https://steamcdn-a.akamaihd.net/client/installer/steamcmd_linux.tar.gz', archive,2428561,5)
        if hashlib.sha256(archive.read_bytes()).hexdigest()!='cebf0046bfd08cf45da6bc094ae47aa39ebf4155e5ede41373b579b8f1071e7c':
            raise ValueError('SteamCMD bootstrap SHA-256 changed')
        subprocess.run(['/usr/bin/bsdtar','-xf',str(archive),'-C',td,'--no-same-owner'],check=True)
        # Seed a private copy for incremental updates. Refuse writes to existing runners.
        old=[]
        for directory in runners.glob('Valve-Experimental-*'):
            if directory.is_symlink() or not (directory/'steamapps/appmanifest_1493710.acf').is_file():continue
            old.append(directory)
        if old:
            validate(max(old))
            subprocess.run(['/usr/bin/cp','-a','--reflink=auto',str(max(old)),str(work/'proton-exp')],check=True)
        command=['/usr/bin/timeout','1800','/usr/bin/bwrap','--unshare-pid','--die-with-parent','--unshare-ipc',
                 '--ro-bind','/usr','/usr','--symlink','usr/lib','/lib','--symlink','usr/lib','/lib64',
                 '--symlink','usr/bin','/bin','--ro-bind','/etc','/etc',
                 '--ro-bind-try','/run/systemd/resolve','/run/systemd/resolve',
                 '--ro-bind-try','/run/NetworkManager','/run/NetworkManager','--dev','/dev','--proc','/proc',
                 '--tmpfs','/tmp','--bind',td,'/mirrors','--clearenv','--setenv','PATH','/usr/bin:/bin',
                 '--setenv','HOME','/mirrors','--setenv','USER',Path.home().name,'--setenv','LANG','C.UTF-8',
                 '--chdir','/mirrors','/bin/bash','./steamcmd.sh','+@ShutdownOnFailedCommand','1',
                 '+@NoPromptForPassword','1','+force_install_dir','/mirrors/proton-exp',
                 '+login','anonymous','+app_update','1493710','validate','+quit']
        success=False
        with subprocess.Popen(command,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,errors='replace') as proc:
            for line in proc.stdout:
                if "Success! App '1493710'" in line:success=True
                elif 'verifying update' in line:tell(94)
                elif 'downloading, progress:' in line:
                    percent=re.search(r'progress: ([0-9.]+)',line)
                    if percent:tell(8+int(float(percent[1])*.83))
            if proc.wait() or not success:raise ValueError('Anonymous SteamCMD failed')
        finish_experimental(work/'proton-exp')

if __name__=='__main__':
    def cancelled(*_):
        raise SystemExit(130)
    signal.signal(signal.SIGTERM, cancelled)
    os.umask(0o077)
    if sys.argv[1]=='catalog':catalog()
    elif sys.argv[1]=='install':install(json.loads(sys.argv[2]))
    elif sys.argv[1]=='cover':
        try:cover(*sys.argv[2:])
        except Missing:sys.exit(3)
