"""Upgrade an existing, stopped Linux installation from source or a prebuilt binary."""
import ctypes
import os
from pathlib import Path
import runpy
import shutil
import subprocess
import sys
import tempfile

SOURCE = Path(__file__).resolve().parent


def clear_stale(lock):
    """Drop a lock left by a crash or power loss. Keep it whenever the owner may still run."""
    if lock.is_symlink() or not lock.is_file():
        return
    fields = lock.read_text(errors='replace').splitlines()
    if len(fields) < 3 or not fields[0].isdigit() or fields[2] != os.uname().nodename:
        return
    try:
        running = Path('/proc', fields[0], 'comm').read_text().strip() == fields[1][:15]
    except FileNotFoundError:
        running = False
    if not running:
        lock.unlink()


def remove_old_plugins(root):
    """Diyalog 1.x and its offline models do not work with this version."""
    try:
        runpy.run_path(str(SOURCE/'plugin.py'))['clean'](root)
    except OSError as e:
        print('Old Diyalog files could not be removed:', e.strerror, file=sys.stderr)


def deploy(root, binary):
    current = root/'bin'
    if current.resolve() != current or not (current/'mirrors').is_file():
        raise RuntimeError("Expected an existing Mirrors installation")
    if any(p.is_symlink() or not p.is_file() for p in current.iterdir()):
        raise RuntimeError("Unexpected bin contents. Check your installation.")
    themes = root/'themes'
    if themes.resolve() != themes:
        raise RuntimeError("Invalid theme directory")
    clear_stale(root/'instance.lock')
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
            for name in ('worker.py','clients.py','sandbox.py','installed.py','emu_install.py','friend.py','remote.py','plugin.py','mirrors.svg'):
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
            remove_old_plugins(root)
            return backup
        finally:
            Path(lock.name).unlink()


if __name__ == '__main__':
    if os.geteuid() == 0:
        raise SystemExit("Run as the desktop user")
    os.umask(0o077)
    root = Path.home()/'.Mirrors'
    clear_stale(root/'instance.lock')
    if (root/'instance.lock').exists():
        raise SystemExit("Close Mirrors before updating.")
    if len(sys.argv) > 2:
        raise SystemExit("Usage: python3 -I update.py [./bin/mirrors]")
    if len(sys.argv) == 2:
        binary = Path(sys.argv[1]).resolve()
        if not os.access(binary, os.X_OK) or not binary.is_file():
            raise SystemExit("Not an executable: " + sys.argv[1])
        print('Backup:', deploy(root, binary))
        raise SystemExit
    with tempfile.TemporaryDirectory(dir=SOURCE) as tmp:
        subprocess.run(['cmake','-S',SOURCE,'-B',tmp,'-G','Ninja','-DCMAKE_BUILD_TYPE=Release',
                        '-DMIRRORS_TEST=OFF', '-DMIRRORS_NATIVE_PREVIEW=OFF'],check=True)
        subprocess.run(['cmake','--build',tmp],check=True)
        print('Backup:',deploy(root, Path(tmp)/'mirrors'))
