"""Install the final EdDSA-signed ZIP via Sparkle on an isolated macOS runner."""
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import plistlib
import shutil
import subprocess
import sys
import tempfile
import threading
import xml.etree.ElementTree as ET

cli, build = sys.argv[1:]
with tempfile.TemporaryDirectory() as temp:
    root = Path(temp)
    feed = root / 'feed'
    feed.mkdir()
    archive = 'QuotaBar-macos-universal.zip'
    shutil.copy2(archive, feed / archive)
    app = root / 'QuotaBar.app'
    subprocess.run(['ditto', 'package/QuotaBar.app', app], check=True)
    plist = app / 'Contents/Info.plist'
    subprocess.run(['plutil', '-replace', 'CFBundleShortVersionString', '-string', f'{int(build)-1}.0.0', plist], check=True)
    subprocess.run(['plutil', '-replace', 'CFBundleVersion', '-string', str(int(build)-1), plist], check=True)
    subprocess.run(['codesign', '--force', '--sign', '-', app], check=True)
    with ThreadingHTTPServer(('127.0.0.1', 0), partial(SimpleHTTPRequestHandler, directory=feed)) as server:
        url = f'http://127.0.0.1:{server.server_port}/'
        xml = ET.parse('appcast.xml')
        xml.find('.//enclosure').set('url', url + archive)
        xml.write(feed / 'appcast.xml', encoding='utf-8')
        threading.Thread(target=server.serve_forever, daemon=True).start()
        subprocess.run([cli, '--check-immediately', '--verbose', '--user-agent-name', 'QuotaBar-CI',
                        '--feed-url', url + 'appcast.xml', str(app)], check=True, timeout=180)
        assert plistlib.loads(plist.read_bytes())['CFBundleVersion'] == build
        subprocess.run(['codesign', '--verify', '--deep', '--strict', app], check=True)
