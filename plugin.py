"""Install the pinned, optional Diyalog runtime in the Mirrors user directory."""
import hashlib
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


if __name__ == '__main__':
    os.umask(0o077)
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(130))
    try:
        root = Path(__file__).resolve().parents[1]
        fresh = not (root/'plugins'/('diyalog-'+VERSION)).exists()
        if fresh:
            install(root, notify=lambda v: progress(v * 85 // 100))
        install(root, formats=True, notify=lambda v: progress(85 + v * 15 // 100) if fresh else progress(v))
    except Exception as exc:
        print(type(exc).__name__, file=sys.stderr)
        sys.exit(1)
