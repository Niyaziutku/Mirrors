"""Pinned user-space packages. No shell, generic URLs, archive paths or arbitrary install roots."""
from dataclasses import dataclass
import hashlib
import os
from pathlib import Path
import platform
import signal
import stat
import sys
import tempfile
import urllib.request
import zipfile


@dataclass(frozen=True)
class Release:
    archive_size: int
    digest: str
    member: str
    file_size: int
    file_hash: str
    target: str


RELEASES = {
    'appimage': Release(
        34289284, 'bf377420a2e95f2cd2cdda17d5372b51c2534f858b038db9ec6d129554875124',
        'melonDS-x86_64.AppImage', 34871800,
        '4a4537da65d4251309b4a2b92bff05994b2d54bbdf6104841875a518beb3449b', 'melonDS.AppImage'),
}
BASE = 'https://github.com/melonDS-emu/melonDS/releases/download/1.1/'


def check(condition):
    if not condition:
        raise ValueError('Package validation failed')


def verify_binary(data, spec):
    check(len(data) == spec.file_size and hashlib.sha256(data).hexdigest() == spec.file_hash)
    if spec.target.endswith('.AppImage'):
        check(data[:6] == b'\x7fELF\x02\x01' and data[8:11] == b'AI\x02' and data[18:20] == b'\x3e\0')
    else:
        check(data[:2] == b'MZ')
        offset = int.from_bytes(data[60:64], 'little')
        check(data[offset:offset+6] == b'PE\0\0\x64\x86' and data[offset+24:offset+26] == b'\x0b\x02')


def publish(stream, spec, folder):
    check(not folder.is_symlink() and folder.resolve() == folder)
    folder.mkdir(mode=0o700, exist_ok=True)
    target = folder/spec.target
    check(not target.is_symlink())
    if target.exists():
        check(target.is_file() and target.stat().st_size == spec.file_size)
        verify_binary(target.read_bytes(), spec)
        return target
    with tempfile.TemporaryDirectory(dir=folder) as stage:
        path = Path(stage)/'download.zip'
        digest = hashlib.sha256()
        total = 0
        with path.open('xb') as f:
            while chunk := stream.read(256*1024):
                total += len(chunk)
                check(total <= spec.archive_size)
                digest.update(chunk)
                f.write(chunk)
                print(90*total//spec.archive_size, flush=True)
        check(total == spec.archive_size and digest.hexdigest() == spec.digest)
        with zipfile.ZipFile(path) as archive:
            members = archive.infolist()
            check(len(members) == 1)
            item = members[0]
            check(item.orig_filename == spec.member and item.file_size == spec.file_size)
            check(stat.S_IFMT(item.external_attr >> 16) in (0, stat.S_IFREG))
            check(not item.flag_bits & 1 and item.compress_type in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED))
            with archive.open(item) as source:
                data = source.read(spec.file_size+1)
        verify_binary(data, spec)
        exe = Path(stage)/'verified'
        exe.write_bytes(data)
        exe.chmod(0o700)
        os.link(exe, target)  # Atomic, never replace an existing installation.
    print(100, flush=True)
    return target


class OfficialRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        from urllib.parse import urlsplit
        u = urlsplit(newurl)
        check(u.scheme == 'https' and u.hostname in ('github.com', 'release-assets.githubusercontent.com',
                                                    'objects.githubusercontent.com'))
        return super().redirect_request(req, fp, code, msg, headers, newurl)


def install(kind):
    check(sys.platform == 'linux' and platform.machine() == 'x86_64' and os.geteuid() != 0)
    spec = RELEASES[kind]
    root = Path(__file__).resolve().parent.parent
    folder = root / 'emulators' / ('melonDS-1.1-' + kind)
    check(folder.resolve() == folder)
    folder.parent.mkdir(mode=0o700, exist_ok=True)
    if (folder/spec.target).exists():
        return publish(None, spec, folder)
    opener = urllib.request.build_opener(OfficialRedirect)
    with opener.open(BASE+'melonDS-1.1-'+kind+'-x86_64.zip', timeout=40) as response:
        check(response.status == 200 and int(response.headers.get('Content-Length',spec.archive_size))==spec.archive_size)
        return publish(response, spec, folder)


if __name__ == '__main__':
    try:
        def cancel(*_):
            raise InterruptedError()
        signal.signal(signal.SIGTERM, cancel)
        os.umask(0o077)
        install(sys.argv[1])
    except Exception:
        sys.exit('Install failed. Check connectivity, package version, filesystem and integrity.')
