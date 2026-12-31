"""Install the optional Diyalog plugin and Crow Translate, and remove outdated Diyalog files."""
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

REPO = 'Niyaziutku/Mirrors'
# version, release tag, size, SHA-256. Newer packages come from this repository's stable releases.
MINIMUM = ('2.0.0', 'v1.6.0', 27217842, 'e5f0925011bef7c01a5d3ca62cecc4970a08fa816e86cc50e3c025eea9a579ab')
LIMIT = 256 * 1024**2
MAX_PACKAGE = 128 * 1024**2
PYTHON = 'runtime/bin/python3.13'
CROW = Path('/usr/bin/crow')
VERSION_RE = r'[1-9][0-9]{0,3}\.(?:0|[1-9][0-9]{0,3})\.(?:0|[1-9][0-9]{0,3})'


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


def number(version):
    if not re.fullmatch(VERSION_RE, version):
        raise ValueError('invalid version')
    return tuple(map(int, version.split('.')))


def package_url(version, tag):
    number(version)
    if not re.fullmatch(r'(?:diyalog-)?v'+VERSION_RE, tag):
        raise ValueError('invalid release tag')
    return f'https://github.com/{REPO}/releases/download/{tag}/Diyalog-{version}-linux-x86_64.zip'


def select(releases):
    """Newest compatible 2.x package. A later major version needs a newer Mirrors."""
    best = MINIMUM
    for release in releases:
        tag = release.get('tag_name', '')
        if release.get('draft') or release.get('prerelease') or not re.fullmatch(r'(?:diyalog-)?v'+VERSION_RE, tag):
            continue
        for asset in release.get('assets', []):
            match = re.fullmatch(r'Diyalog-('+VERSION_RE+r')-linux-x86_64\.zip', asset.get('name', ''))
            if not match or number(match[1])[0] != number(MINIMUM[0])[0] or number(match[1]) <= number(best[0]):
                continue
            url = package_url(match[1], tag)
            digest = asset.get('digest') or ''
            size = asset.get('size')
            if (asset.get('state') == 'uploaded' and asset.get('browser_download_url') == url and
                    type(size) is int and 0 < size <= MAX_PACKAGE and re.fullmatch('sha256:[a-f0-9]{64}', digest)):
                best = match[1], tag, size, digest[7:]
    return best


def latest():
    url = f'https://api.github.com/repos/{REPO}/releases?per_page=30'
    with urllib.request.build_opener(ReleaseRedirect()).open(url, timeout=10) as response:
        data = response.read(2*1024**2+1)
        if len(data) > 2*1024**2:
            raise ValueError('release index too large')
        return select(json.loads(data))


def current(root):
    """Installed 2.x version, or None."""
    pointer = root/'plugins/diyalog-current'
    if pointer.is_symlink() or not pointer.is_file():
        return None
    version = pointer.read_text().strip()
    if not re.fullmatch(VERSION_RE, version) or number(version)[0] < 2:
        return None
    folder = root/'plugins'/('diyalog-'+version)
    for name in ('installed', 'main.pyc', PYTHON):
        if (folder/name).resolve() != folder/name or not (folder/name).is_file():
            return None
    return version


def clean(root):
    """Remove Diyalog versions that are no longer in use, including the old offline models."""
    folder = root/'plugins'
    if folder.is_symlink() or not folder.is_dir() or folder.resolve() != folder:
        return
    active = current(root)
    for p in folder.iterdir():
        if p.is_symlink():
            continue
        old = re.fullmatch(r'diyalog-(1\.[01]|'+VERSION_RE+')', p.name)
        if p.is_dir() and ((old and old[1] != active) or re.fullmatch(r'\.(?:install|patch)-\w+', p.name)):
            shutil.rmtree(p)
    if not active:
        (folder/'diyalog-current').unlink(missing_ok=True)
    # Jobs started with a removed engine cannot resume. Undo records and phrase lists stay.
    pending = root/'state/diyalog/pending'
    if pending.is_dir() and pending.resolve() == pending:
        for job in pending.iterdir():
            info = job/'job.json'
            if job.is_symlink() or not re.fullmatch('[a-f0-9]{64}', job.name) or info.is_symlink():
                continue
            try:
                outdated = json.loads(info.read_text()).get('mode') != 'scene'
            except (OSError, ValueError, AttributeError):
                outdated = True
            if outdated:
                shutil.rmtree(job)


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
            target = dest/path
            target.parent.mkdir(parents=True, exist_ok=True)
            with z.open(item) as source, target.open('xb') as out:
                shutil.copyfileobj(source, out, 1024**2)
    (dest/PYTHON).chmod(0o700)
    if not (dest/'main.pyc').is_file():
        raise ValueError('missing entry point')


def install(root, package, source=None, notify=progress):
    version, tag, size, sha = package
    url = package_url(version, tag)
    if platform.system() != 'Linux' or platform.machine() != 'x86_64':
        raise ValueError('unsupported platform')
    folder = root/'plugins'
    if folder.is_symlink() or folder.resolve() != folder:
        raise ValueError('invalid plugin directory')
    folder.mkdir(exist_ok=True, mode=0o700)
    active = current(root)
    if active and number(version) <= number(active):
        raise ValueError('already installed')
    if shutil.disk_usage(folder).free < size+LIMIT:
        raise OSError('insufficient space')
    target = folder/('diyalog-'+version)
    if target.is_symlink():
        raise FileExistsError('invalid plugin path')
    with tempfile.TemporaryDirectory(dir=folder, prefix='.install-') as tmp:
        path = Path(tmp)/'plugin.zip'
        digest = hashlib.sha256()
        total = 0
        if source is None:
            source = urllib.request.build_opener(ReleaseRedirect()).open(url, timeout=30)
        with source, path.open('xb') as out:
            while chunk := source.read(256*1024):
                total += len(chunk)
                if total > size:
                    raise ValueError('package too large')
                out.write(chunk)
                digest.update(chunk)
                notify(total*85//size)
        if total != size or digest.hexdigest() != sha:
            raise ValueError('invalid package')
        notify(88)
        stage = Path(tmp)/'stage'
        unpack(path, stage)
        subprocess.run([stage/PYTHON, '-IBS', stage/'main.pyc', '--check'],
                       cwd=stage, timeout=60, check=True, stdout=subprocess.DEVNULL)
        (stage/'installed').write_text(sha, encoding='ascii')
        pointer = Path(tmp)/'current'
        pointer.write_text(version)
        if target.exists():
            # Left behind before activation. The verified copy replaces it.
            target.rename(Path(tmp)/'leftover')
        stage.rename(target)
        os.replace(pointer, folder/'diyalog-current')
    clean(root)
    notify(100)


def install_crow():
    """Ask the desktop for administrator approval once. Only this package is requested."""
    if CROW.is_file():
        return True
    subprocess.run(['/usr/bin/pkexec', '/usr/bin/pacman', '-S', '--needed', '--noconfirm', 'crow-translate'],
                   stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=1800)
    return CROW.is_file()


PACKAGES = dict(
    sandbox=('bubblewrap', 'gamescope', 'xorg-xwayland'),
    remote=('gamescope', 'pipewire-audio', 'pipewire-pulse', 'python-gobject', 'gst-plugins-base', 'gst-plugins-good', 'gst-plugins-bad',
            'gst-plugins-ugly', 'gst-libav', 'gst-plugin-pipewire', 'gst-plugin-va', 'steam-devices'))


def missing(name):
    """Packages of a Mirrors feature that are not installed. Packages that provide the same count too."""
    run = subprocess.run(['/usr/bin/pacman', '-T', *PACKAGES[name]], stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=15)
    if run.returncode not in (0, 127):
        raise OSError('pacman')
    return run.stdout.split()


def install_packages(name):
    """Ask the desktop for administrator approval once, for exactly these packages."""
    if wanted := missing(name):
        subprocess.run(['/usr/bin/pkexec', '/usr/bin/pacman', '-S', '--needed', '--noconfirm', *wanted],
                       stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=3500)
    return not missing(name)


def main(root, args):
    if len(args) == 2 and args[0] in ('--missing', '--install') and args[1] in PACKAGES:
        if args[0] == '--install':
            return 0 if install_packages(args[1]) else 3
        print(*missing(args[1]), sep='\n')
        return 0
    if args == ['--check-update']:
        print(latest()[0])
        return 0
    if args not in ([], ['--update']):
        raise ValueError('invalid arguments')
    active = current(root)
    if not active or args:
        try:
            package = latest()
        except (OSError, ValueError):
            package = MINIMUM
        if not active or number(package[0]) > number(active):
            install(root, package)
    if not CROW.is_file():
        progress('crow')
        if not install_crow():
            return 3
    return 0


if __name__ == '__main__':
    os.umask(0o077)
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(130))
    try:
        sys.exit(main(Path(__file__).resolve().parents[1], sys.argv[1:]))
    except Exception as exc:
        print(type(exc).__name__, file=sys.stderr)
        sys.exit(1)
