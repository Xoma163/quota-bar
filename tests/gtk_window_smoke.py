"""Run under dbus-run-session and xvfb-run on a Linux test host with xwininfo."""
import os
import subprocess
import sys
import tempfile
import time

with tempfile.TemporaryDirectory() as state:
    child = subprocess.Popen([sys.argv[1], 'settings'], env=dict(os.environ, XDG_STATE_HOME=state, LANGUAGE='en'))
    try:
        for _ in range(50):
            if 'QuotaBar — Settings' in subprocess.check_output(['xwininfo', '-root', '-tree']).decode():
                print('GTK settings window visible')
                break
            time.sleep(0.1)
        else:
            raise AssertionError('Settings window did not load')
    finally:
        child.terminate()
        child.wait()
