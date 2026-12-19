"""Upgrade an isolated old install, never the user's installation."""
import runpy
from pathlib import Path
from tempfile import TemporaryDirectory
deploy=runpy.run_path("update.py")["deploy"]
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
print("PASS offline upgrade, lock, bin exchange, backup and custom theme preservation")
