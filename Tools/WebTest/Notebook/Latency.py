"""Compare a one-digit edit to first frame with fresh output in the same Chromium.

Run from an empty scratch directory: python3 -B /.../Latency.py /.../jet
Requires matching chromium/chromedriver and marimo on PATH.
"""
import json
import shutil
import socket
import subprocess
import sys
import time
from contextlib import contextmanager
from pathlib import Path
from statistics import median
from urllib.request import Request, urlopen

from App import serve, ten_cells


def peer():
    cells = [('x = 10', '', 'x,'), ('y = x + 1', 'x', 'y,'),
             ('z = y * 2', 'y', 'z,'), ('z', 'z', '')]
    cells.extend((f'value{i} = {i}', '', f'value{i},') for i in range(6))
    return ('import marimo\n\napp = marimo.App()\n\n' + ''.join(
        f'@app.cell\ndef _({args}):\n    {code}\n    return ({result})\n\n'
        for code, args, result in cells) + 'if __name__ == "__main__":\n    app.run()\n')


@contextmanager
def host(*command):
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', 0))
        port = sock.getsockname()[1]
    with subprocess.Popen([arg.format(port=port) for arg in command],
                          stdout=subprocess.DEVNULL) as child:
        try:
            for _ in range(300):
                if child.poll() is not None:
                    raise RuntimeError(f'{command[0]} failed to start')
                try:
                    with socket.create_connection(('127.0.0.1', port), timeout=1):
                        break
                except OSError:
                    time.sleep(0.05)
            else:
                raise TimeoutError(command[0])
            yield f'http://127.0.0.1:{port}'
        finally:
            child.terminate()


def driver(url, payload=None):
    request = Request(url, method='DELETE' if payload is None else 'POST',
                      data=None if payload is None else json.dumps(payload).encode(),
                      headers={'Content-Type': 'application/json'})
    with urlopen(request, timeout=60) as response:
        return json.load(response)['value']


# Use browser timestamps, not the time the polling driver happens to wake up.
ARM = r'''
const [jet, old, fresh] = arguments;
const field = jet ? document.querySelector('#cell-a textarea') :
  Array.from(document.querySelectorAll('.cm-content')).find(n => n.innerText.trim()==='x = '+old);
const shows = value => jet ? document.querySelector('#cell-display .output pre')?.innerText.trim().split(/\s/)[0]===String(value) :
  document.body.innerText.split('\n').some(line => line.trim()===String(value));
if (!field || !shows((old+1)*2) || shows((fresh+1)*2)) return false;
field.focus();
window.sample = null;
field.addEventListener('beforeinput', () => {
  const start = performance.now();
  function frame() {
    if (shows((fresh+1)*2)) window.sample = performance.now()-start;
    else requestAnimationFrame(frame);
  }
  requestAnimationFrame(frame);
}, {once:true, capture:true});
return true;
'''


def measure(session, address, jet):
    driver(session + '/url', {'url': address})

    def until(script, args):
        for _ in range(600):
            value = driver(session + '/execute/sync', {'script': script, 'args': args})
            if value:
                return value
            time.sleep(0.05)
        raise TimeoutError('missing visible notebook output or editor')

    samples = []
    old = 10
    for fresh in (20, 10, 20, 10, 20, 10, 20):
        until(ARM, [jet, old, fresh])
        actions = []

        def press(key, shift=False):
            if shift:
                actions.append({'type': 'keyDown', 'value': '\ue008'})
            actions.extend({'type': kind, 'value': key} for kind in ('keyDown', 'keyUp'))
            if shift:
                actions.append({'type': 'keyUp', 'value': '\ue008'})

        press('\ue010')  # End, left, select the tens digit, replace in one input event.
        press('\ue012')
        press('\ue012', shift=True)
        press(str(fresh // 10))
        if not jet:
            press('\ue007', shift=True)  # Commit the edited marimo cell.
        driver(session + '/actions', {'actions': [{'type': 'key', 'id': 'keys', 'actions': actions}]})
        samples.append(until('return window.sample', []))
        old = fresh
    return samples


def main(jet):
    if any(Path.cwd().iterdir()):
        raise SystemExit('run in an empty scratch directory')
    Path('ten.jetnb').write_text(ten_cells())
    Path('ten.py').write_text(peer())
    with host('chromedriver', '--port={port}') as root:
        options = {'binary': shutil.which('chromium'), 'args': ['--headless', '--window-size=1280,1800']}
        caps = {'browserName': 'chrome', 'goog:chromeOptions': options}
        info = driver(root + '/session', {'capabilities': {'alwaysMatch': caps}})
        session = root + '/session/' + info['sessionId']
        try:
            with serve(jet, 'notebook', 'ten.jetnb') as receipt:
                local = measure(session, 'http://' + receipt['bind'], True)
            with host('marimo', 'edit', 'ten.py', '--host', '127.0.0.1', '--port', '{port}',
                      '--headless', '--no-token') as address:
                remote = measure(session, address, False)
        finally:
            driver(session)
    ratio = median(local) / median(remote)
    print(json.dumps({'jet_ms': local, 'marimo_ms': remote, 'median_ratio': ratio}))
    return 0 if ratio < 1 else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1]))
