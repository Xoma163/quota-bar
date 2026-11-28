import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time


with tempfile.TemporaryDirectory() as tmp:
    home = Path(tmp).resolve()
    env = dict(os.environ, HOME=str(home), QB_FIXTURE_VAULT='uninstall')
    for key in ('STATE_HOME', 'DATA_HOME', 'CONFIG_HOME', 'CACHE_HOME', 'RUNTIME_DIR'):
        directory = home / key.lower()
        directory.mkdir(mode=0o700)
        env['XDG_' + key] = str(directory)
    state = (home / 'Library/Application Support/CodexQuotaBar' if sys.platform == 'darwin'
             else Path(env['XDG_STATE_HOME']) / 'codex-quota-bar')
    state.mkdir(parents=True)
    saved = {state / 'state.json': '{"threshold":60,"commandMode":1}', state / 'state.json.new': 'pending',
             state / 'usage-command.json': '{"enabled":true,"text":"exit 99"}'}
    for path, content in saved.items():
        path.write_text(content)
    keep = [state / 'neighbor']
    marker = home / 'vault-cleared'
    fixture = Path(sys.argv[1]).resolve()
    command = fixture
    if sys.platform.startswith('linux'):
        data = Path(env['XDG_DATA_HOME'])
        root = data / 'quotabar'
        initial = root / 'initial'
        binary = initial / 'bin/codex-quota-bar'
        binary.parent.mkdir(parents=True)
        shutil.copy2(fixture, binary)
        current = root / 'current'
        current.symlink_to(initial)
        command = home / '.local/bin/codex-quota-bar'
        command.parent.mkdir(parents=True)
        command.symlink_to(current / 'bin/codex-quota-bar')
        external = home / 'another-extension'
        external.mkdir()
        extension = data / 'gnome-shell/extensions/quota-bar@codexquotabar.local'
        extension.parent.mkdir(parents=True)
        extension.symlink_to(external)
        keep.extend((external / 'metadata.json', binary.parent / 'neighbor', root / 'neighbor'))
    for path in keep:
        path.write_text('keep')

    view = json.loads(subprocess.check_output([command, 'peek', '--form'], env=env, timeout=7))
    assert any(field['id'] == 'UNINSTALL' for field in view['fields'])
    assert 'uninstalled' not in view and not marker.exists()
    assert (state / 'lock').is_file()
    for path, content in saved.items():
        assert path.read_text() == content, path

    start = time.monotonic()
    with subprocess.Popen([command, 'uninstall-confirmed', '--privacy', '--form'],
                          env=env, stdout=subprocess.PIPE) as proc:
        try:
            output, _ = proc.communicate(timeout=7)
        except subprocess.TimeoutExpired:
            proc.kill()
            raise
    elapsed = time.monotonic() - start
    assert 4.8 <= elapsed <= 7, elapsed
    result = json.loads(output)
    assert proc.returncode == 0 and result['uninstalled'] is True, output
    assert result['revocationConfirmed'] is False and 'notice' in result
    assert int(marker.read_text()) == proc.pid
    for path in (*saved, state / 'lock'):
        assert not os.path.lexists(path), path
    if sys.platform.startswith('linux'):
        assert not os.path.lexists(binary) and not os.path.lexists(command)
        assert extension.is_symlink() and extension.resolve() == external
    for path in keep:
        assert path.read_text() == 'keep', path
