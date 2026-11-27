import hashlib
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time

source = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    exe = root / 'fixture.exe'
    shutil.copyfile(source, exe)
    old = exe.read_bytes()
    asset = root / ('QuotaBar-windows-' + sys.argv[2] + '.exe')
    sibling = root / 'settings.ini'
    sibling.write_text('keep')
    def offer(data, expected):
        asset.write_bytes(data)
        (root / 'SHA256SUMS.txt').write_bytes(
            f'# build-42\n{hashlib.sha256(expected).hexdigest()}  {asset.name}\n'.encode())
        return subprocess.run([exe, '--privacy'], cwd=root, timeout=15).returncode
    new = old + b'fixture-42'
    assert offer(b'corrupt', new) == 1 and exe.read_bytes() == old
    assert offer(b'not an executable', b'not an executable') == 1 and exe.read_bytes() == old
    assert offer(new, new) == 0
    for _ in range(200):
        if (root / 'restarted').exists(): break
        time.sleep(.05)
    assert (root / 'restarted').read_text() == 'ok'
    assert exe.read_bytes() == new and sibling.read_text() == 'keep'
