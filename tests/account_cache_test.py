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
