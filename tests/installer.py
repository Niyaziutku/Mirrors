"""The installer names missing packages and asks before it installs them. Nothing is installed here."""
import os
from pathlib import Path
import pty
import subprocess
import tempfile

with tempfile.TemporaryDirectory() as temp:
    temp = Path(temp).resolve()
    tools, home, log = temp/'tools', temp/'home', temp/'log'
    tools.mkdir()
    home.mkdir()
    for name, text in dict(pacman=f'echo "pacman $@" >> {log}\nprintf "sdl3\\nrsync\\n"\nexit 127', sudo=f'echo "sudo $@" >> {log}\nexit 1').items():
        (tools/name).write_text('#!/bin/sh\n'+text+'\n')
        (tools/name).chmod(0o700)
    env = dict(HOME=str(home), PATH=f'{tools}:/usr/bin', LANG='C.UTF-8')
    # Only the package question is under test: without its programs the installer stops right after it.
    script = Path('install.sh').read_text()
    asks = temp/'install.sh'
    asks.write_text(script[:script.index('if [[ -x "$dest/bin/mirrors" && ! -L "$dest" ]]')]+'echo continued\n')

    def run(answer):
        log.unlink(missing_ok=True)
        parent, child = pty.openpty()
        with subprocess.Popen(['bash', asks], stdin=child, stdout=child, stderr=child, env=env) as p:
            os.close(child)
            os.write(parent, answer)
            out = b''
            try:
                while data := os.read(parent, 4096):
                    out += data
            except OSError:
                pass
        os.close(parent)
        return p.returncode, out.decode(), log.read_text()
    for yes in (b'\n', b'e\n', b'Y\n'):
        code, out, orders = run(yes)
        assert code == 1 and 'sdl3' in out and 'continued' not in out and orders.endswith('sudo pacman -Syu --needed sdl3 rsync\n'), (out, orders)
        assert 'gamescope' not in orders and 'gst-' not in orders
    code, out, orders = run(b'h\n')
    assert code == 0 and 'continued' in out and 'sudo' not in orders
    # Without a terminal it never asks and never installs.
    log.unlink()
    quiet = subprocess.run(['bash', asks], stdin=subprocess.DEVNULL, capture_output=True, text=True, env=env, timeout=10)
    assert quiet.returncode == 0 and 'rsync' in quiet.stdout and 'sudo' not in log.read_text()
print('PASS installer asks before installing packages and leaves plugin packages out')
