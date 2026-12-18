"""Short-lived I/O jobs. Never installs system packages or runs a shell."""
from pathlib import Path
from urllib.request import Request, urlopen
from urllib.parse import urlencode, urlsplit
import unicodedata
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


def candidates(name):
    key = normalize(name)
    if len(key) < 2 or key in ('setup','launcher','installer','game','start','uninstall'):
        return {}
    found = {}
    for term in dict.fromkeys((words(name), key)):
        query = urlencode(dict(term=term[:90], l='english', cc='US'))
        results = json.loads(fetch('https://store.steampowered.com/api/storesearch/?'+query))
        for item in results.get('items', []):
            ident = str(item.get('id', ''))
            if (item.get('type','app') == 'app' and re.fullmatch('[1-9][0-9]{0,11}', ident)
                    and normalize(item.get('name','')) == key):
                found[ident] = item
        if found:
            break
    return found


def cover(name, selected=''):
    found = candidates(name)
    if not selected and len(found) > 1:
        tell(json.dumps({key: item['name'][:120] for key,item in found.items()}))
        return
    ident = selected or next(iter(found))
    item = found[ident]
    for url in [f'https://shared.akamai.steamstatic.com/store_item_assets/steam/apps/{ident}/library_600x900.jpg',
                f'https://cdn.akamai.steamstatic.com/steam/apps/{ident}/library_600x900.jpg',
                item.get('tiny_image','')]:
        try:
            if not (urlsplit(url).hostname or '').endswith(('.steamstatic.com','.akamaihd.net')):continue
            data=fetch(url,8000000)
            if data.startswith((b'\xff\xd8',b'\x89PNG',b'RIFF')):
                sys.stdout.buffer.write(data)
                return
        except OSError: pass
    raise ValueError('No cover')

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

def publish(folder,key):
    validate(folder)
    target=runners/key
    if target.exists() or target.is_symlink():raise FileExistsError(key)
    folder.rename(target)
    tell(100)

def import_valve(key):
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
        publish(copy,key)

def community(repo):
    api='https://api.github.com/repos/'+repo+'/releases?per_page=10'
    seen=set()
    for release in json.loads(fetch(api)):
        if release['draft'] or release['prerelease']:continue
        for asset in release['assets']:
            name=asset['name']
            if not re.fullmatch(r'(?:GE-Proton|UMU-Proton-)[0-9.-]+[a-z]?(?:-x86_64)?\.tar\.gz',name):continue
            key=name[:-7].removesuffix('-x86_64')
            if key.startswith('UMU-'):
                major=key.split('-')[2].split('.')[0]
                if major in seen:continue
                seen.add(major)
            digest=asset.get('digest') or ''
            if digest.startswith('sha256:'):
                check=dict(digest=digest[7:])
            else:
                checksum=next((v for v in release['assets'] if v['name']==name[:-7]+'.sha512sum'),None)
                if not checksum:continue
                check=dict(checksum=checksum['browser_download_url'])
            yield dict(key=key,url=asset['browser_download_url'],size=asset['size'],**check)

def catalog():
    items=[dict(key=k,source='local') for k in sorted(local_valve(),reverse=True)]
    if shutil.which('bwrap'):
        items.append(dict(key='Valve-Experimental',source='anonymous'))
    warn=False
    try:
        cmd=['/usr/bin/pacman','-Sddp','--cachedir',str(cache),'--print-format','%v|%l|%h|%s','proton-cachyos-slr']
        p=subprocess.run(cmd,capture_output=True,text=True,timeout=10,check=True)
        version,url,digest,size=p.stdout.strip().splitlines()[-1].split('|')
        items.append(dict(key='CachyOS-'+version.split(':')[-1].split('-')[0],url=url,digest=digest,size=int(size)))
    except Exception as e:
        warn=True
        print(e,file=sys.stderr)
    tell(json.dumps(items))
    for repo in ['Open-Wine-Components/umu-proton','GloriousEggroll/proton-ge-custom']:
        try:
            items.extend(community(repo))
            tell(json.dumps(items))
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
            out.write(chunk)
            percent=min(limit,out.tell()*limit//total)
            if percent!=last:tell(percent);last=percent

def install(item):
    key=item['key']
    if item.get('source')=='anonymous' and key=='Valve-Experimental':return anonymous()
    if item.get('source')=='local':return import_valve(key)
    if not re.fullmatch(r'(GE-Proton|CachyOS-|UMU-Proton-)[0-9.-]+[a-z]?',key):raise ValueError(key)
    if (runners/key).exists():raise FileExistsError(key)
    url=item['url']
    filename=Path(urlsplit(url).path).name
    algo='sha256'
    digest=item.get('digest','')
    if item.get('checksum'):
        algo='sha512'
        expected=url.removesuffix('.tar.gz')+'.sha512sum'
        if expected!=item['checksum'] or not expected.startswith('https://github.com/'):raise ValueError('Unexpected checksum URL')
        fields=fetch(expected,4096).decode().strip().split()
        if len(fields)!=2 or fields[1].lstrip('*')!=filename:raise ValueError('Invalid checksum file')
        digest=fields[0]
    if not re.fullmatch(r'[a-f0-9]{'+str(hashlib.new(algo).digest_size*2)+'}',digest):raise ValueError('Missing checksum')
    with tempfile.TemporaryDirectory(dir=cache) as d:
        tmp=Path(d)
        local=Path('/var/cache/pacman/pkg')/filename
        archive=tmp/'archive'
        if key.startswith('CachyOS-') and local.is_file():
            archive=local
        elif (cache/filename).is_file():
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
        publish(directory,key)

def finish_experimental(tool):
    key=valve_key(tool)
    if not key.startswith('Valve-Experimental-'):raise ValueError('Unexpected Valve build')
    if (runners/key).exists():
        validate(runners/key)
        tell(100)
    else:publish(tool,key)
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
    os.umask(0o077)
    if sys.argv[1]=='catalog':catalog()
    elif sys.argv[1]=='install':install(json.loads(sys.argv[2]))
    elif sys.argv[1]=='cover':cover(*sys.argv[2:])
