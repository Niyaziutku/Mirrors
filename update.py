"""Explicit source upgrade of an existing, stopped Linux installation."""
import ctypes
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

SOURCE = Path(__file__).resolve().parent


def deploy(root, binary):
    current = root/'bin'
    if current.resolve() != current or not (current/'mirrors').is_file():
        raise RuntimeError("Expected an existing Mirrors installation")
    if any(p.is_symlink() or not p.is_file() for p in current.iterdir()):
        raise RuntimeError("Unexpected bin contents. Check your installation.")
    themes = root/'themes'
    if themes.resolve() != themes:
        raise RuntimeError("Invalid theme directory")
    with (root/'instance.lock').open('x') as lock:
        try:
            lock.write(f"{os.getpid()}\npython3\n{os.uname().nodename}\n")
            lock.flush()
            backup = Path(tempfile.mkdtemp(prefix='backup-', dir=root))
            if (root/'library.json').exists():
                shutil.copyfile(root/'library.json', backup/'library.json')
            staged = backup/'bin'
            shutil.copytree(current, staged)
            shutil.copy2(binary, staged/'mirrors')
            for name in ('worker.py','emu_install.py','friend.py','plugin.py','mirrors.svg'):
                shutil.copy2(SOURCE/name, staged/name)
            themes.mkdir(exist_ok=True)
            for name in ('Drift','Pop'):
                target = themes/name
                if not target.exists() and not target.is_symlink():
                    src = backup/name
                    shutil.copytree(SOURCE/'themes'/name, src)
                    src.rename(target)
            # Atomic exchange leaves the previous executables in the backup.
            lib = ctypes.CDLL(None, use_errno=True)
            if lib.renameat2(-100, bytes(staged), -100, bytes(current), 2):
                err = ctypes.get_errno()
                raise OSError(err, os.strerror(err))
            return backup
        finally:
            Path(lock.name).unlink()


if __name__ == '__main__':
    if os.geteuid() == 0:
        raise SystemExit("Run as the desktop user")
    os.umask(0o077)
    root = Path.home()/'.Mirrors'
    if (root/'instance.lock').exists():
        raise SystemExit("Close Mirrors before updating.")
    with tempfile.TemporaryDirectory(dir=SOURCE) as tmp:
        subprocess.run(['cmake','-S',SOURCE,'-B',tmp,'-G','Ninja','-DCMAKE_BUILD_TYPE=Release',
                        '-DMIRRORS_TEST=OFF', '-DMIRRORS_NATIVE_PREVIEW=OFF'],check=True)
        subprocess.run(['cmake','--build',tmp],check=True)
        print('Backup:',deploy(root, Path(tmp)/'mirrors'))
