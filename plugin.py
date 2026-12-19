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


def unpack(archive, dest):
    dest.mkdir(mode=0o700)
    size = 0
    with zipfile.ZipFile(archive) as z:
        if len(z.filelist) > 12000:
            raise ValueError('too many files')
        for item in z.infolist():
            name = item.filename
            path = PurePosixPath(name)
            size += item.file_size
            if (size > LIMIT or item.is_dir() or name != item.orig_filename or
                    not name or path.is_absolute() or '..' in path.parts or
                    ':' in name or '\\' in name or path.as_posix() != name or
                    stat.S_IFMT(item.external_attr >> 16) not in (0, stat.S_IFREG)):
                raise ValueError('unsafe file')
            target = dest / path
            target.parent.mkdir(parents=True, exist_ok=True)
            with z.open(item) as source, target.open('xb') as out:
                shutil.copyfileobj(source, out, 1024**2)
    (dest / PYTHON).chmod(0o700)
    if not (dest / 'main.pyc').is_file():
        raise ValueError('missing entry point')


def install(root, source=None):
    if platform.system() != 'Linux' or platform.machine() != 'x86_64':
        raise ValueError('unsupported platform')
    folder = root / 'plugins'
    if folder.is_symlink() or folder.resolve() != folder:
        raise ValueError('invalid plugin directory')
    folder.mkdir(exist_ok=True, mode=0o700)
    target = folder / ('diyalog-' + VERSION)
    if target.exists() or target.is_symlink():
        raise FileExistsError('already installed')
    if shutil.disk_usage(folder).free < SIZE + LIMIT:
        raise OSError('insufficient space')
    with tempfile.TemporaryDirectory(dir=folder, prefix='.install-') as tmp:
        path = Path(tmp) / 'plugin.zip'
        digest = hashlib.sha256()
        total = 0
        if source is None:
            source = urllib.request.build_opener(ReleaseRedirect()).open(URL, timeout=30)
        with source, path.open('xb') as out:
            while chunk := source.read(1024**2):
                total += len(chunk)
                if total > SIZE:
                    raise ValueError('package too large')
                out.write(chunk)
                digest.update(chunk)
                progress(total * 85 // SIZE)
        if total != SIZE or digest.hexdigest() != SHA256:
            raise ValueError('invalid package')
        stage = Path(tmp) / 'stage'
        progress(88)
        unpack(path, stage)
        progress(97)
        subprocess.run([stage/PYTHON, '-IBS', stage/'main.pyc', '--check'],
                       cwd=stage, timeout=60, check=True, stdout=subprocess.DEVNULL)
        (stage / 'installed').write_text(SHA256, encoding='ascii')
        stage.rename(target)
        progress(100)


if __name__ == '__main__':
    os.umask(0o077)
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(130))
    try:
        install(Path(__file__).resolve().parents[1])
    except Exception as exc:
        print(type(exc).__name__, file=sys.stderr)
        sys.exit(1)
