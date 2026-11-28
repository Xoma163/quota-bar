import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

with tempfile.TemporaryDirectory() as home:
    folder = Path(home) / ('Library/Application Support/CodexQuotaBar' if sys.platform == 'darwin' else 'codex-quota-bar')
    folder.mkdir(parents=True)
    path = folder / 'state.json'
    for mode in ('locked', 'rejected', 'absent'):
        path.write_text(json.dumps(dict(week=17, weekReset=int(time.time())+5000, signedIn=1,
            email='old@example.test', updated=int(time.time()), depleted=1, weekLatched=1, THEME='dark', threshold=60)))
        env = dict(os.environ, HOME=home, XDG_STATE_HOME=home, QB_FIXTURE_VAULT=mode)
        view = json.loads(subprocess.check_output([sys.argv[1], 'refresh', '--form'], env=env))
        saved = json.loads(path.read_text())
        assert saved['THEME']=='dark' and saved['threshold']==60
        if mode=='absent':
            assert not view['signedIn'] and not view['hasWeek']
            assert not set(saved).intersection({'email','week','weekLatched','depleted'})
        else:
            assert view['stale'] and view['hasWeek'] and saved['email']=='old@example.test'
            assert view['needsLogin']==(mode=='rejected')
            login = next(f for f in view['fields'] if f['id']=='LOGIN')
            assert login['enabled']==(mode=='rejected')

    def helper(cmd, vault='absent'):
        return json.loads(subprocess.check_output([sys.argv[1], cmd, '--form', '--privacy'],
                          env=dict(env, QB_FIXTURE_VAULT=vault)))

    legacy = folder / 'connection.json'
    legacy.write_text('{broken')
    assert not {'routeMode', 'routeAddress'}.intersection(helper('peek'))
    legacy_config = json.dumps(dict(mode='api', address='https://legacy.example'))
    legacy.write_text(legacy_config)
    before = path.read_bytes()
    for cmd in ('route-test', 'route-save'):
        result = subprocess.run([sys.argv[1], cmd+'=api|https://gateway.example'], env=env, capture_output=True)
        assert result.returncode != 0 and b'Unknown command' in result.stderr
    result = helper('page-codex=threshold=5;route-save=api|https://gateway.example')
    assert 'notice' in result and not result.get('applied')
    assert legacy.read_text()==legacy_config and path.read_bytes()==before
    result=helper('login','login403')
    assert result['signedIn'] and result['stale'] and not result['hasWeek']
    assert result['notice'].startswith('Signed in, but') and '403' in result['notice']
    assert 'private-fixture-response' not in str(result) and 'fixture-access' not in str(result)
    assert 'notice' not in helper('peek','login403')
    path.write_text('{broken')
    assert 'state.json' in helper('refresh')['notice'] and path.read_text()=='{broken'
