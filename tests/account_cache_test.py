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

    def route(cmd, vault='absent'):
        return json.loads(subprocess.check_output([sys.argv[1], cmd, '--form', '--privacy'],
                          env=dict(env, QB_FIXTURE_VAULT=vault)))

    draft = 'api|https://gateway.example'
    assert route('route-test='+draft)['notice']=='Connection succeeded.'
    assert route('peek')['routeMode']=='official'
    assert route('route-save='+draft, 'rejected')['routeMode']=='official'
    assert route('route-save=api|http://insecure.example')['routeMode']=='official'
    assert route('route-save='+draft)['routeAddress']=='https://gateway.example'
    assert route('refresh')['routeMode']=='api'
    assert route('route-save=api-openai|https://gateway.example')['routeMode']=='api-openai'
    assert route('peek')['routeMode']=='api-openai'
    assert route('route-save='+draft)['routeMode']=='api'
    assert route('route-save=proxy|http://localhost:3128')['routeMode']=='api'
    (folder/'connection.json').write_text(json.dumps(dict(mode='proxy',address='http://localhost:3128')))
    assert route('peek')['routeAddress']==''
    assert route('route-save=official|')['routeAddress']==''
    result=route('login','login403')
    assert result['signedIn'] and result['stale'] and not result['hasWeek']
    assert result['notice'].startswith('Signed in, but') and '403' in result['notice']
    assert 'private-fixture-response' not in str(result) and 'fixture-access' not in str(result)
    assert 'notice' not in route('peek','login403')
    path.write_text('{broken')
    assert 'state.json' in route('refresh')['notice'] and path.read_text()=='{broken'
