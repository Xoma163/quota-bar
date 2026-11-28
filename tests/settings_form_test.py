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
    assert not set(expected).intersection({'CONNECTION','SERVER','ROUTE_ADDRESS','ROUTE_TEST'})
    assert 'COMMAND_TEXT' in expected
    form = run('peek')
    assert form['THEME']=='system'
    for theme in ('dark','light','system'):
        assert run('THEME='+theme)['THEME']==theme and run('peek')['THEME']==theme
    assert [t['id'] for t in form['tabs']] == [t['id'] for t in schema['tabs']]
    pages = {f['id']: f['tab'] for f in form['fields']}
    assert pages['FORMAT'] == pages['LANGUAGE'] == pages['STARTUP'] == 'general'
    assert pages['EMAIL'] == pages['LIMIT'] == pages['THRESHOLD'] == 'openai-codex'
    assert pages['VERSION'] == pages['UNINSTALL'] == 'about'
    assert not any(f['kind']=='footer' for f in form['fields'])
    assert pages['COMMAND_SAVE']==pages['COMMAND_MODE']==pages['COMMAND_TEXT']=='openai-codex'
    assert 'ABOUT_APPLY' not in pages
    before=(folder/'state.json').read_bytes()
    assert 'notice' in run('page-general=THEME=light;threshold=60')
    assert (folder/'state.json').read_bytes()==before
    assert run('page-general=THEME=light;LANGUAGE=en')['applied']
    assert run('peek')['THEME']=='light'
    assert run('page-codex=threshold=55;RECOVER_WEEK=1')['applied']
    assert run('peek')['threshold']==55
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
    assert json.loads(hidden)['accountLabel'].endswith('OpenAI Codex · user@example.com') and b'user@example.com' in hidden
    env['TZ']='UTC'
    run('LANGUAGE=en')
    payload = json.dumps(dict(resets=dict(availableCount=3, expiresAt=[1893456000, None])))
    (folder/'usage-command.json').write_text(json.dumps(dict(enabled=True, text=f"printf '%s\\n' '{payload}'")))
    legacy = json.loads(state_file.read_text())
    legacy.update(commandMode=1, credits=3, next=int(time.time())+600)
    legacy.pop('resetExpiries', None)
    state_file.write_text(json.dumps(legacy))
    assert run('peek')['creditDetails']==['Expiry details unavailable for some resets']
    for action in ('status','peek','refresh'):
        details = run(action)
        assert details['commandMode'] and not details['signedIn'] and details['credits']==3
        assert details['creditDetails']==['Expires 2030-01-01 00:00', 'No expiry specified', 'Expiry details unavailable for some resets']
    (folder/'usage-command.json').write_text(json.dumps(dict(enabled=True, text="printf '%s\\n' '{\"resets\":{\"availableCount\":0}}'")))
    details=run('refresh')
    assert details['credits']==0 and details['creditDetails']==[]
    (folder/'usage-command.json').unlink()
    if sys.platform.startswith('linux'):
        def startup(model):
            return next(f for f in model['fields'] if f['id']=='STARTUP')
        assert startup(run('peek'))['command']=='STARTUP=0'
        assert startup(run('STARTUP=0'))['value']=='0'
        (folder/'usage-command.json').write_text(json.dumps(dict(enabled=True, text="printf '%s\\n' '{\"windows\":[{\"windowDurationMins\":10080,\"usedPercent\":11}]}'")))
        assert not run('panel-status')['hasWeek']
        assert run('refresh')['hasWeek']
        assert startup(run('STARTUP=1'))['value']=='1'
        (folder/'state.json').unlink()
        assert run('panel-status')['hasWeek']
