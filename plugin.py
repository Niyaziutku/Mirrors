"""Install the pinned, optional Diyalog runtime in the Mirrors user directory."""
import hashlib
import json
import re
import os
from pathlib import Path, PurePosixPath
import platform
import shutil
import signal
import stat
import subprocess
import sys
import tempfile
import urllib.parse
import urllib.request
import zipfile

VERSION = '1.0'
URL = 'https://github.com/Niyaziutku/Mirrors/releases/download/v1.1.0/Diyalog-1.0-linux-x86_64.zip'
SHA256 = '75f818d36661ce63f8b0a18b03eac3e1936fa7c06d5d038fd7bc03e7e732795f'
SIZE = 902683189
FORMATS_URL = 'https://github.com/Niyaziutku/Mirrors/releases/download/v1.2.0/Diyalog-1.1-formats-linux-x86_64.zip'
FORMATS_SIZE = 29713961
FORMATS_SHA256 = 'ca06449561916a7a0b89d25991c4109a1142635be6653f1052259a767bd813d1'
LIMIT = 1400 * 1024**2
PYTHON = 'runtime/bin/python3.13'


class ReleaseRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        link = urllib.parse.urlsplit(newurl)
        if link.scheme != 'https' or link.netloc not in (
            'github.com', 'release-assets.githubusercontent.com', 'objects.githubusercontent.com'
        ):
            raise ValueError('unexpected redirect')
        return super().redirect_request(req, fp, code, msg, headers, newurl)


def progress(value):
    print(value, flush=True)


def unpack(archive, dest, formats=False):
    dest.mkdir(mode=0o700)
    size = 0
    with zipfile.ZipFile(archive) as z:
        if len(z.filelist) > 12000:
            raise ValueError('too many files')
        for item in z.infolist():
            name = item.filename
            path = PurePosixPath(name)
            size += item.file_size
            if (size > (128*1024**2 if formats else LIMIT) or item.is_dir() or name != item.orig_filename or
                    not name or path.is_absolute() or '..' in path.parts or
                    ':' in name or '\\' in name or path.as_posix() != name or
                    stat.S_IFMT(item.external_attr >> 16) not in (0, stat.S_IFREG)):
                raise ValueError('unsafe file')
            target = dest / path
            target.parent.mkdir(parents=True, exist_ok=True)
            with z.open(item) as source, target.open('xb') as out:
                shutil.copyfileobj(source, out, 1024**2)
    if not formats:
        (dest / PYTHON).chmod(0o700)
    if not (dest / 'main.pyc').is_file():
        raise ValueError('missing entry point')


def install(root, source=None, *, formats=False, notify=progress):
    size, url, sha = (FORMATS_SIZE, FORMATS_URL, FORMATS_SHA256) if formats else (SIZE, URL, SHA256)
    if platform.system() != 'Linux' or platform.machine() != 'x86_64':
        raise ValueError('unsupported platform')
    folder = root / 'plugins'
    if folder.is_symlink() or folder.resolve() != folder:
        raise ValueError('invalid plugin directory')
    folder.mkdir(exist_ok=True, mode=0o700)
    base = folder / ('diyalog-' + VERSION)
    target = folder / 'diyalog-1.1' if formats else base
    if formats:
        for p in (base / 'installed', base / PYTHON):
            if not p.is_file() or p.resolve() != p:
                raise ValueError('missing runtime')
        if (base / 'installed').read_text() != SHA256:
            raise ValueError('runtime version')
    if target.exists() or target.is_symlink():
        raise FileExistsError('already installed')
    if shutil.disk_usage(folder).free < size + (128*1024**2 if formats else LIMIT):
        raise OSError('insufficient space')
    with tempfile.TemporaryDirectory(dir=folder, prefix='.install-') as tmp:
        path = Path(tmp) / 'plugin.zip'
        digest = hashlib.sha256()
        total = 0
        if source is None:
            source = urllib.request.build_opener(ReleaseRedirect()).open(url, timeout=30)
        with source, path.open('xb') as out:
            while chunk := source.read(1024**2):
                total += len(chunk)
                if total > size:
                    raise ValueError('package too large')
                out.write(chunk)
                digest.update(chunk)
                notify(total * 85 // size)
        if total != size or digest.hexdigest() != sha:
            raise ValueError('invalid package')
        stage = Path(tmp) / 'stage'
        notify(88)
        unpack(path, stage, formats)
        notify(97)
        subprocess.run([(base if formats else stage)/PYTHON, '-IBS', stage/'main.pyc', '--check'],
                       cwd=stage, timeout=60, check=True, stdout=subprocess.DEVNULL)
        (stage / 'installed').write_text(sha, encoding='ascii')
        stage.rename(target)
        notify(100)


# API 1 uses the immutable 1.0 interpreter/models and the 1.1 format dependencies.
# Only stable release assets in this repository may supply patch code.
REPO = 'Niyaziutku/Mirrors'
MINIMUM = ('1.4.0', 'v1.5.0', 57127, '9052fe9207e8c6a255e316c8160cd646d5f167335356396b12eaf3d2358888cc')
VERSION_RE = r'[1-9][0-9]{0,3}\.(?:0|[1-9][0-9]{0,3})\.(?:0|[1-9][0-9]{0,3})'


def number(version):
    if not re.fullmatch(VERSION_RE,version):
        raise ValueError('invalid version')
    return tuple(map(int,version.split('.')))


def patch_url(version, tag):
    number(version)
    if not re.fullmatch(r'(?:diyalog-)?v'+VERSION_RE,tag):
        raise ValueError('invalid release tag')
    return f'https://github.com/{REPO}/releases/download/{tag}/Diyalog-{version}-api1-linux-x86_64.zip'


def select_patch(releases):
    best=MINIMUM
    for release in releases:
        tag=release.get('tag_name','')
        if release.get('draft') or release.get('prerelease') or not re.fullmatch(r'(?:diyalog-)?v'+VERSION_RE,tag):
            continue
        for asset in release.get('assets',[]):
            match=re.fullmatch(r'Diyalog-('+VERSION_RE+r')-api1-linux-x86_64\.zip',asset.get('name',''))
            if not match or number(match[1])<=number(best[0]):
                continue
            url=patch_url(match[1],tag)
            digest=asset.get('digest') or ''
            size=asset.get('size')
            if (asset.get('state')=='uploaded' and asset.get('browser_download_url')==url and
                    type(size) is int and 0<size<=8*1024**2 and re.fullmatch('sha256:[a-f0-9]{64}',digest)):
                best=match[1],tag,size,digest[7:]
    return best


def latest():
    url=f'https://api.github.com/repos/{REPO}/releases?per_page=30'
    with urllib.request.build_opener(ReleaseRedirect()).open(url,timeout=10) as response:
        data=response.read(2*1024**2+1)
        if len(data)>2*1024**2:
            raise ValueError('release index too large')
        return select_patch(json.loads(data))


def current(folder):
    pointer=folder/'diyalog-current'
    if pointer.is_symlink():
        raise ValueError('unsafe pointer')
    if not pointer.exists():
        return '1.1.0'
    version=pointer.read_text().strip()
    number(version)
    return version


def install_patch(root, package, source=None, notify=progress):
    version,tag,size,sha=package
    url=patch_url(version,tag)
    folder=root/'plugins'
    if folder.resolve()!=folder or number(version)<=number(current(folder)):
        raise ValueError('invalid upgrade')
    for v,h in [('1.0',SHA256),('1.1',FORMATS_SHA256)]:
        marker=folder/('diyalog-'+v)/'installed'
        if marker.resolve()!=marker or marker.read_text()!=h:
            raise ValueError('missing prerequisite')
    exe=folder/'diyalog-1.0'/PYTHON
    if exe.resolve()!=exe:
        raise ValueError('invalid runtime')
    target=folder/('diyalog-'+version)
    if target.is_symlink():
        raise FileExistsError('invalid patch path')
    with tempfile.TemporaryDirectory(dir=folder,prefix='.patch-') as temp:
        tmp=Path(temp)
        if source is None:
            source=urllib.request.build_opener(ReleaseRedirect()).open(url,timeout=30)
        with source:
            data=source.read(size+1)
        if not 0<size<=8*1024**2 or len(data)!=size or hashlib.sha256(data).hexdigest()!=sha:
            raise ValueError('invalid patch')
        notify(88)
        archive=tmp/'update.zip'
        archive.write_bytes(data)
        stage=tmp/'stage'
        with zipfile.ZipFile(archive) as z:
            if not all(re.fullmatch('[a-z][a-z_0-9]{0,47}[.]pyc',n) for n in z.namelist()):
                raise ValueError('unexpected patch file')
        unpack(archive,stage,True)
        subprocess.run([exe,'-IBS',stage/'main.pyc','--check'],check=True,cwd=stage,
                       timeout=60,stdout=subprocess.DEVNULL)
        (stage/'installed').write_text(sha)
        pointer=tmp/'current'
        pointer.write_text(version)
        # A power loss may leave a verified directory before the pointer is activated.
        # Reuse it only when every byte still matches the freshly checked release.
        resume=target.exists()
        if resume:
            if target.is_symlink() or not target.is_dir() or {p.name for p in target.iterdir()}!={p.name for p in stage.iterdir()}:
                raise FileExistsError('patch directory conflict')
            for src in stage.iterdir():
                dst=target/src.name
                if (dst.resolve()!=dst or not dst.is_file() or dst.stat().st_nlink!=1 or
                        dst.stat().st_size!=src.stat().st_size or dst.read_bytes()!=src.read_bytes()):
                    raise FileExistsError('patch contents differ')
        else:
            stage.rename(target)
        try:
            os.replace(pointer,folder/'diyalog-current')
        except BaseException:
            if not resume:
                target.rename(stage)
            raise
        notify(100)


if __name__ == '__main__':
    os.umask(0o077)
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(130))
    try:
        root = Path(__file__).resolve().parents[1]
        if sys.argv[1:]==['--check-update']:
            print(latest()[0])
        elif len(sys.argv)==1:
            fresh=not (root/'plugins'/('diyalog-'+VERSION)).exists()
            if fresh:
                install(root,notify=lambda n:progress(n*70//100))
            if not (root/'plugins/diyalog-1.1').exists():
                install(root,formats=True,notify=lambda n:progress((70+n*14//100) if fresh else n*84//100))
            try:
                package=latest()
            except (OSError,ValueError):
                package=MINIMUM
            install_patch(root,package)
        else:
            raise ValueError('invalid arguments')
    except Exception as exc:
        print(type(exc).__name__,file=sys.stderr)
        sys.exit(1)
