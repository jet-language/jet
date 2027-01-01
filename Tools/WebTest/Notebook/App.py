"""Drive the production notebook HTTP transport using independent tab capabilities."""
import json
import secrets
import subprocess
import sys
from contextlib import contextmanager
from http.client import HTTPConnection
from pathlib import Path


@contextmanager
def serve(jet, *args):
    with subprocess.Popen([jet, *args], stdin=subprocess.DEVNULL,
                          stdout=subprocess.PIPE, text=True) as child:
        try:
            receipt = json.loads(child.stdout.readline())
            yield receipt
        finally:
            child.terminate()


def request(receipt, command=None, identity=None, token=None, expected=200, path='/kernel'):
    address = receipt['bind'].replace('0.0.0.0:', '127.0.0.1:')
    connection = HTTPConnection(address, timeout=45)
    headers = {'Origin': 'http://' + address, 'X-Jet-Notebook': '1'}
    if token:
        headers['Authorization'] = 'Bearer ' + token
    for key, value in (identity or {}).items():
        headers['X-' + key] = value
    try:
        connection.request('GET' if command is None else 'POST', path, command, headers)
        response = connection.getresponse()
        text = response.read().decode()
        assert response.status == expected, (command, response.status)
        if path == '/':
            assert '<title>Jet notebook</title>' in text
            return
        data = json.loads(text)
        if expected != 200:
            assert 'E2104' in data['body'] and 'state' not in data
            return
        assert data['reply']['status'] == 'ok', data['reply']['body']
        return data['state']
    finally:
        connection.close()


def output(state, cell):
    value = next(row['output'] for row in state['cells'] if row['id'] == cell)
    assert value['live'] and not value['quarantined']
    return value['text']


def ten_cells():
    return ('//% jetnb 1\n//% jet a\nx: 10\n//% jet b\ny: x + 1\n'
            '//% jet c\nz: y * 2\n//% jet display\nz\n' +
            ''.join(f'//% jet other{i}\nvalue{i}: {i}\n' for i in range(6)))


def check(jet, mode):
    source = Path('dashboard.jetnb')
    initial = ('//% jetnb 1\n//% jet score\n'
               'score: fn(n: Int) -> Int { n * 2 }\n'
               '//% jet next after score\nnext_value: 12\n'
               '//% jet last after next\nlast_value: next_value + 1\n')
    source.write_text(initial)
    args = ['notebook', str(source)]
    if mode == 'dev':
        args = ['dev', str(source), '--app', 'score']
    if mode == 'serve':
        source.write_text(initial + '//% jet result\nprint(last_value)\n')
    if mode == 'reactive':
        source.write_text(ten_cells())
    with serve(jet, *args) as receipt:
        assert receipt['bind'].startswith('127.0.0.1:') and not receipt['sharing']
        assert receipt['data_reads'] == [str(source)] and not receipt['trust_grants']
        request(receipt, path='/')
        a = request(receipt, 'connect')
        if mode == 'reactive':
            assert a['execution_count'] == 10 and output(a, 'display').startswith('22')
            updated = request(receipt, 'edit a x: 20', a['identity'])
            assert updated['reran'] == ['a', 'b', 'c', 'display']
            assert updated['execution_count'] == 14 and output(updated, 'display').startswith('42')
            assert updated['cells'][4:] == a['cells'][4:]
            return
        assert a['controls'][0]['type'] == 'Int'
        if mode == 'serve':
            assert output(a, 'result').strip() == '13'
            return
        a = request(receipt, 'control score n 7', a['identity'])
        assert '14' in output(a, 'score') and a['reran'] == ['score', 'next', 'last']
        if mode == 'tabs':
            b = request(receipt, 'connect')
            assert b['controls'][0]['value'] is None
            b = request(receipt, 'control score n 3', b['identity'])
            assert '6' in output(b, 'score')
            for key in ('session', 'source', 'build', 'authority'):
                bad = a['identity'].copy()
                bad[key] = b['identity'][key] if key in ('session', 'authority') else 'invalid'
                request(receipt, 'reconnect', bad, expected=403)
                request(receipt, 'control score n 99', bad, expected=403)
            assert request(receipt, 'reset', b['identity'])['controls'][0]['value'] is None
            assert request(receipt, 'reconnect', a['identity'])['controls'][0]['value'] == '7'
            return
        if mode == 'dev':
            source.write_text(initial.replace('n * 2', 'n * 3'))
            request(receipt, 'reconnect', a['identity'], expected=409)
            a = request(receipt, 'state', a['identity'])
            assert '21' in output(a, 'score') and a['controls'][0]['value'] == '7'
            source.write_text(initial.replace('n: Int) -> Int { n * 2', 'n: String) -> String { n'))
            a = request(receipt, 'state', a['identity'])
            assert 'type changed' in a['notice'] and a['controls'][0]['value'] is None
            source.write_text('//% jetnb 1\n//% jet ui\nuse ui: core.ui\n//% jet score\n'
                              'score: fn() -> UINode { ui.box([ui.text("dashboard")]) }\n')
            a = request(receipt, 'state', a['identity'])
            assert 'dashboard' in output(a, 'score') and '<div>' in output(a, 'score')
            return
    assert mode == 'receipt'
    shared = [*args, '--bind', '0.0.0.0:0']
    refused = subprocess.run([jet, *shared], capture_output=True, timeout=10)
    assert refused.returncode and b'E2104' in refused.stderr
    key = Path('private.key')
    key.touch(mode=0o600)
    token = secrets.token_hex(32)
    key.write_text(token + '\n')
    with serve(jet, *shared, '--auth-file', str(key)) as receipt:
        assert receipt['sharing'] and receipt['authenticated']
        assert token not in json.dumps(receipt) and str(key) in receipt['data_reads']
        request(receipt, 'connect', expected=403)
        request(receipt, 'connect', token='wrong', expected=403)
        a = request(receipt, 'connect', token=token)
        request(receipt, 'add-jet print(1)', a['identity'], token, expected=403)
        assert not a['turns'] and all(not cell['source'] for cell in a['cells'])


if __name__ == '__main__':
    check(sys.argv[1], sys.argv[2])
    print('PASS ' + sys.argv[2])
