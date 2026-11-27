"""Exercise the native helper without user credentials, an active desktop, or network access."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

helper, schema_path = sys.argv[1:]
schema = json.loads(Path(schema_path).read_text(encoding='utf-8'))
sections = {s['id']: s for s in schema['sections']}
expected = [field['id'] for tab in schema['tabs'] for section in (sections[g] for g in tab['groups']) for field in
            [section, *(f for row in section['rows'] for f in row)] if field.get('platform') != 'windows']
with tempfile.TemporaryDirectory() as home:
    env = dict(os.environ, HOME=home, XDG_STATE_HOME=home)
    folder = Path(home) / ('Library/Application Support/CodexQuotaBar' if sys.platform == 'darwin' else 'codex-quota-bar')
    folder.mkdir(parents=True)
    now = int(time.time())
    (folder / 'state.json').write_text(json.dumps(dict(week=68, five=30, weekReset=now+86400,
        fiveReset=now+7200, next=now+500, updated=now)))

    def run(command):
        return json.loads(subprocess.check_output([helper, command, '--form'], env=env))

    assert [f['id'] for f in run('peek')['fields']] == expected
    # Exercise the real HTTP transport without opening a remote connection or vault.
    import socketserver
    import threading
    received = []
    class RefuseTunnel(socketserver.StreamRequestHandler):
        def handle(self):
            received.append(self.rfile.readline().strip())
            self.wfile.write(b'HTTP/1.1 403 Forbidden\r\nContent-Length: 0\r\nConnection: close\r\n\r\n')
    with socketserver.TCPServer(('127.0.0.1', 0), RefuseTunnel) as proxy:
        thread = threading.Thread(target=proxy.serve_forever, daemon=True)
        thread.start()
        try:
            view = run(f'route-test=proxy|http://127.0.0.1:{proxy.server_address[1]}')
            assert view['routeMode']=='official' and received and received[0].startswith(b'CONNECT chatgpt.com:443 ')
        finally:
            proxy.shutdown()
            thread.join()
    form = run('peek')
    assert form['THEME']=='system'
    for theme in ('dark','light','system'):
        assert run('THEME='+theme)['THEME']==theme and run('peek')['THEME']==theme
    assert [t['id'] for t in form['tabs']] == [t['id'] for t in schema['tabs']]
    pages = {f['id']: f['tab'] for f in form['fields']}
    assert pages['FORMAT'] == pages['LANGUAGE'] == 'general'
    assert pages['EMAIL'] == pages['LIMIT'] == pages['THRESHOLD'] == 'openai-codex'
    assert run('LANGUAGE=ru')['russian']
    run('LIMIT=both')
    assert run('FORMAT=percent')['label'] == '5ч: 30% · Нед: 68%'
    assert run('INTERVAL=120')['interval'] == 120
    assert run('threshold=60')['threshold'] == 60
    assert not run('SHOW_QUOTA_ICON=0')['icon']
    assert not run('peek')['icon']
    assert run('RECOVER_WEEK=1')['RECOVER_WEEK'] and not run('peek')['RECOVER_FIVE']
    assert run('RECOVER_FIVE=1')['RECOVER_FIVE']
    state_file = folder / 'state.json'
    state = json.loads(state_file.read_text()); state.update(email='fixture@example.test', signedIn=1)
    state_file.write_text(json.dumps(state))
    hidden = subprocess.check_output([helper, 'peek', '--privacy', '--form'], env=env)
    assert b'fixture@example.test' not in hidden and json.loads(hidden)['signedIn']
    assert json.loads(hidden)['accountLabel'].endswith('OpenAI Codex · example') and b'user@example.com' in hidden
