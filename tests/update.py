"""Upgrade an isolated old install, never the user's installation."""
import runpy
from pathlib import Path
from tempfile import TemporaryDirectory
import os
import subprocess
module=runpy.run_path("update.py")
deploy,clear_stale=module["deploy"],module["clear_stale"]
with TemporaryDirectory() as td:
    root=Path(td)
    (root/"bin").mkdir()
    (root/"bin/mirrors").write_bytes(b"original")
    (root/"library.json").write_bytes(b"library")
    (root/"themes/Pop").mkdir(parents=True)
    (root/"themes/Pop/manifest.json").write_bytes(b"custom")
    exe=root/"new"
    exe.write_bytes(b"new")
    lock=root/"instance.lock"
    lock.touch()
    try:deploy(root,exe)
    except FileExistsError: pass
    else:raise AssertionError("Running installation replaced")
    assert lock.exists()
    lock.unlink()
    (root/"plugins").mkdir()
    (root/"plugins/test").write_bytes(b"existing")
    backup=deploy(root,exe)
    assert (root/"plugins/test").read_bytes()==b"existing" and (root/"bin/plugin.py").is_file()
    assert (backup/"bin/mirrors").read_bytes()==b"original"
    assert (root/"bin/mirrors").read_bytes()==b"new" and (root/"bin/worker.py").is_file()
    assert (backup/"library.json").read_bytes()==(root/"library.json").read_bytes()==b"library"
    assert (root/"themes/Pop/manifest.json").read_bytes()==b"custom"
    assert not lock.exists()
    # A crash leaves the lock behind. Only a dead owner on this host makes it stale.
    done=subprocess.Popen(["true"])
    done.wait()
    host=os.uname().nodename
    comm=Path("/proc/self/comm").read_text().strip()
    for text,kept in ((f"{done.pid}\nmirrors\n{host}\n",False),(f"{os.getpid()}\n{comm}\n{host}\n",True),
                      (f"{os.getpid()}\nmirrors\n{host}\n",False),(f"{done.pid}\nmirrors\nother\n",True),("",True)):
        lock.write_text(text)
        clear_stale(lock)
        assert lock.exists()==kept, text
        lock.unlink(missing_ok=True)
print("PASS offline upgrade, lock, crash recovery, bin exchange, backup and custom theme preservation")
