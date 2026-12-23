"""No network traffic or user files. Exercise the installer with an in-memory package."""
from hashlib import sha256
import io
from pathlib import Path
import runpy
from tempfile import TemporaryDirectory
import zipfile
from unittest.mock import patch

install = runpy.run_path('plugin.py')['install']
api = install.__globals__
with TemporaryDirectory() as temp:
    root = Path(temp)
    target = root/'plugins/diyalog-1.0'
    def package(extra='', link=False):
        stream = io.BytesIO()
        with zipfile.ZipFile(stream, 'w') as z:
            z.writestr(zipfile.ZipInfo(api['PYTHON']), b'test interpreter')
            z.writestr(zipfile.ZipInfo('main.pyc'), b'fake engine')
            if extra:
                info = zipfile.ZipInfo(extra)
                if link:
                    info.external_attr = 0o120777 << 16
                z.writestr(info, b'payload')
        data = stream.getvalue()
        api.update(SIZE=len(data), SHA256=sha256(data).hexdigest())
        return data

    def reject(data):
        try:
            install(root, io.BytesIO(data))
        except (ValueError, OSError, zipfile.BadZipFile):
            return
        raise AssertionError("unexpected installation")

    with patch('subprocess.run') as check, patch('shutil.disk_usage') as usage:
        usage.return_value.free = 4 * 1024**3
        valid = package()
        reject(valid[1:])
        reject(valid + b'!')
        reject(b'!' + valid[1:])
        reject(package('../escape'))
        reject(package('/escape'))
        reject(package('link', True))
        api['LIMIT'] = 4
        reject(package())
        api['LIMIT'] = 4096
        check.assert_not_called()
        check.side_effect = OSError('bad runtime')
        reject(package())
        assert not list((root/'plugins').iterdir())
        check.side_effect = None
        install(root, io.BytesIO(valid))
        assert (target/'installed').read_text() == sha256(valid).hexdigest()
        reject(valid)
        assert (target/'main.pyc').read_bytes() == b'fake engine'
print('PASS plugin size, digest, traversal, symlinks, failed self-test rollback and duplicate protection')
