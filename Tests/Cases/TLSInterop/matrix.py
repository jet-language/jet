"""Exercise both Core roles against constrained OpenSSL and Mbed TLS peers."""
import os
from contextlib import contextmanager
from itertools import product
from pathlib import Path
import select
import shutil
import socket
import subprocess as sp
import struct
import sys
import tempfile
import time

HERE = Path(__file__).resolve().parent
CERTS = HERE.parents[1] / 'Fixtures/TLS'
SERVER = HERE.parent / 'CoreNetTLS/TLSInteroperatesWithOpensslServersAndClients.fixture/server.template'
GROUPS = ('x25519', 'secp256r1', 'secp384r1')
CIPHERS = ('AES_128_GCM_SHA256', 'AES_256_GCM_SHA384', 'CHACHA20_POLY1305_SHA256')
ENGINE_GROUPS = dict(zip((*GROUPS, 'x448', 'secp521r1'), (29, 23, 24, 30, 25)))
ENGINE_SUITES = {
    ('12', 'rsa'): dict(zip(CIPHERS, (0xc02f, 0xc030, 0xcca8))),
    ('12', 'ecdsa'): dict(zip((*CIPHERS, 'AES_128_CCM', 'AES_256_CCM'),
                              (0xc02b, 0xc02c, 0xcca9, 0xc0ac, 0xc0ad))),
    **{('13', auth): dict(zip((*CIPHERS, 'AES_128_CCM_SHA256'), range(0x1301, 0x1305)))
       for auth in ('rsa', 'ecdsa')},
}
REQUEST = 'GET / HTTP/1.0\r\nHost: localhost\r\nConnection: close\r\n\r\n'


def port():
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', 0))
        return str(sock.getsockname()[1])


@contextmanager
def listening(cmd):
    with sp.Popen(cmd, stdout=sp.PIPE, stderr=sp.STDOUT, text=True) as proc:
        try:
            yield proc
        finally:
            proc.kill()
            proc.wait()


def peer(name, role, number, version, auth, cipher, group):
    server = role == 'server'
    ca = 'localhost.cert.pem' if server else f'{auth}-ca.pem'
    suite = f'TLS13_{cipher}' if version == '13' else f'TLS_ECDHE_{auth.upper()}_WITH_{cipher}'
    if name == 'openssl':
        addr = f'127.0.0.1:{number}'
        if server:
            cmd = ['openssl', 's_server', '-www', '-accept', addr, '-cert', f'{auth}.cert.pem',
                   '-key', f'{auth}.key.pem', '-Verify', '1']
        else:
            cmd = ['openssl', 's_client', '-brief', '-ign_eof', '-connect', addr,
                   '-servername', 'localhost', '-verify_hostname', 'localhost']
        cmd += ['-CAfile', ca, '-verify_return_error', '-groups', 'P-256' if group == 'secp256r1' else group]
        if version == '13':
            cmd += ['-tls1_3', '-ciphersuites', f'TLS_{cipher}']
        else:
            short = cipher.replace('AES_', 'AES').replace('_', '-').replace('POLY1305-SHA256', 'POLY1305')
            cmd += ['-tls1_2', '-cipher', f'ECDHE-{auth.upper()}-{short}']
    else:
        wire = suite.replace('TLS13', 'TLS1-3').replace('_', '-')
        cmd = [f'ssl_{role}2', 'server_addr=127.0.0.1', f'server_port={number}', f'ca_file={ca}',
               'auth_mode=required', f'force_version=tls{version}', f'force_ciphersuite={wire}', f'groups={group}']
        if server:
            cmd += [f'crt_file={auth}.cert.pem', f'key_file={auth}.key.pem']
        else:
            cmd += ['server_name=localhost', 'request_page=/']
    return cmd, suite


def exchange(name, role, version, auth, cipher, group, ports):
    number = port() if role == 'server' else ports[auth]
    cmd, suite = peer(name, role, number, version, auth, cipher, group)
    # RFC 8422 §5.1.1: the TLS 1.2 client must also allow the certificate
    # curve. Check the actual ephemeral key in this two-group case.
    two_groups = role == 'client' and version == '12' and auth == 'ecdsa' and group == 'x25519'
    if two_groups:
        if name == 'openssl':
            cmd[cmd.index('-groups') + 1] = 'X25519:P-256'
        else:
            cmd[cmd.index('groups=x25519')] = 'groups=x25519,secp256r1'
            cmd.append('debug_level=2')
    if role == 'client':
        result = sp.run(cmd, input=REQUEST, capture_output=True, text=True, timeout=10)
        if name == 'openssl':
            verified = ('Verification: OK' in result.stderr and f'Protocol version: TLSv1.{version[1]}' in result.stderr
                        and f'Ciphersuite: {cmd[-1]}' in result.stderr)
            if two_groups:
                verified &= 'Temp Key: X25519,' in result.stderr
        else:
            wire = suite.replace('TLS13', 'TLS1-3').replace('_', '-')
            verified = ('Verifying peer X.509 certificate... ok' in result.stdout
                        and f'[ Protocol is TLSv1.{version[1]} ]' in result.stdout
                        and f'[ Ciphersuite is {wire} ]' in result.stdout)
            if two_groups:
                verified &= 'ECDH curve: x25519' in result.stdout
        if result.returncode or not verified or 'pong' not in result.stdout:
            raise ValueError(result.stdout + result.stderr)
        return
    shutil.copyfile(f'{auth}-ca.pem', 'server-ca.pem')
    with listening(cmd) as proc:
        # Do not consume a handshake probing readiness. Retry connection refusal only.
        for _ in range(10):
            time.sleep(0.05)
            if proc.poll() is not None:
                raise ValueError(proc.stdout.read())
            result = sp.run(['./client'], env=dict(os.environ, TEST_TLS=version, TEST_PORT=number),
                            capture_output=True, text=True, timeout=10)
            if 'panic: connect' not in result.stderr:
                break
        if result.returncode or result.stdout.strip() != f'localhost {suite}':
            proc.kill()
            raise ValueError(result.stdout + result.stderr + proc.stdout.read())


def matrix(jet):
    for exe in ('ssl_client2', 'ssl_server2'):
        identity = sp.check_output([exe, 'build_version=1'], text=True)
        if 'Mbed TLS 3.6.7 ' not in identity:
            raise ValueError(identity)
    print(identity.strip().splitlines()[0], sp.check_output(['openssl', 'version'], text=True).strip())
    server = SERVER.read_text()
    ports = {}
    for auth, prefix in [('rsa', 'custom-root'), ('ecdsa', 'ec-root')]:
        number = port()
        while number in ports.values():
            number = port()
        ports[auth] = number
        stem = 'ec' if auth == 'ecdsa' else auth
        server = server.replace('{free-port:srv_' + stem + '}', number).replace(f'"{stem}.', f'"{auth}.')
        shutil.copyfile(CERTS / f'{prefix}.ca.cert.pem', f'{auth}-ca.pem')
        for kind in ('cert', 'key'):
            shutil.copyfile(CERTS / f'{prefix}.server.{kind}.pem', f'{auth}.{kind}.pem')
    for kind in ('cert', 'key'):
        shutil.copyfile(CERTS / f'localhost.{kind}.pem', f'localhost.{kind}.pem')
    for stem, text in [('client', (HERE / 'client.template').read_text()), ('server', server)]:
        Path(stem + '.jet').write_text(text)
        sp.run([jet, 'build', stem + '.jet', '-O1', '--output-dir', '.', '--output-name', stem], check=True)
    engine_matrix(jet)
    exercise(ports)


def use_p384_chain():
    # A TLS 1.2 P-384-only client cannot use the checked-in P-256 leaf.
    # Issue a one-day test chain inside the private temporary directory.
    req = ['openssl', 'req', '-newkey', 'ec', '-pkeyopt', 'ec_paramgen_curve:secp384r1', '-nodes']
    sp.run(req + ['-x509', '-keyout', 'ca.key', '-out', 'ecdsa-ca.pem', '-subj', '/CN=test',
                  '-days', '1', '-addext', 'basicConstraints=critical,CA:TRUE'], check=True)
    sp.run(req + ['-new', '-keyout', 'ecdsa.key.pem', '-out', 'leaf.csr', '-subj', '/CN=localhost',
                  '-addext', 'subjectAltName=DNS:localhost'], check=True)
    sp.run(['openssl', 'x509', '-req', '-in', 'leaf.csr', '-CA', 'ecdsa-ca.pem', '-CAkey', 'ca.key',
            '-days', '1', '-copy_extensions', 'copy', '-out', 'ecdsa.cert.pem'], check=True)


def engine_cell(control, name, role, version, auth, cipher, group, identity='localhost', ecdsa_client=False):
    number = port()
    cmd, suite = peer(name, role, number, version, auth, cipher, group)
    frame = struct.pack('!BBBHH', 1 if role == 'server' else 2, (auth == 'rsa') | ecdsa_client << 1,
                        ENGINE_GROUPS[group], ENGINE_SUITES[version, auth][cipher], int(number))
    if role == 'server':
        if name == 'openssl' and version == '12' and ecdsa_client and group != 'secp256r1':
            # OpenSSL requires the client certificate's curve in its own
            # groups. The engine checks the actual ephemeral group.
            cmd[cmd.index('-groups') + 1] = f'{group}:P-256'
        with listening(cmd) as proc:
            for _ in range(20):
                time.sleep(0.05)
                if proc.poll() is not None:
                    raise ValueError(proc.stdout.read())
                control.write(frame)
                status = control.readline().strip()
                if status != b'connect':
                    break
            if status != b'ok':
                proc.kill()
                raise ValueError(f'{status}: {proc.stdout.read()[-500:]}')
        return
    if version == '12' and (auth == 'ecdsa' or ecdsa_client) and group != 'secp256r1':
        # The engine server accepts only the requested ephemeral group.
        if name == 'openssl':
            cmd[cmd.index('-groups') + 1] = f'{group}:P-256'
        else:
            cmd[cmd.index(f'groups={group}')] += ',secp256r1'
    if identity:
        if name == 'openssl':
            cmd += ['-cert', f'{identity}.cert.pem', '-key', f'{identity}.key.pem']
        else:
            cmd += [f'crt_file={identity}.cert.pem', f'key_file={identity}.key.pem']
    elif name == 'mbed':
        cmd += ['crt_file=none', 'key_file=none']
    control.write(frame)
    if control.readline() != b'ready\n':
        raise ValueError('engine listener unavailable')
    result = sp.run(cmd, input=REQUEST, capture_output=True, text=True, timeout=10)
    status = control.readline().decode().strip()
    if identity != 'localhost':
        reason = 'chain did not verify' if identity else 'sent no certificate'
        if reason not in status or 'pong' in result.stdout:
            raise ValueError(f'expected rejection: {status}')
        return
    verified = ('Verification: OK' in result.stderr if name == 'openssl'
                else 'Verifying peer X.509 certificate... ok' in result.stdout)
    if status != 'ok' or result.returncode or not verified or 'pong' not in result.stdout:
        raise ValueError(f'{status}: {result.stdout[-400:]} {result.stderr[-400:]}')


def engine_matrix(jet):
    # Private parts are not importable by a user program. Test the exact
    # source in a temporary tree, without changing public policy or Core.
    shutil.copytree(HERE.parents[2] / 'Core', 'Core')
    registry = Path('Compiler/Prelude/CoreSourceParts.tsv')
    registry.parent.mkdir(parents=True)
    shutil.copyfile(HERE.parents[2] / registry, registry)
    engine = Path('Core/Net/TLS/Engine.jet')
    imports = """    net: core.net
    random: core.crypto.random
    drbg: __core_crypto_drbg
    hashes: __core_crypto_md
"""
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', 0))
        sock.listen()
        sock.settimeout(1)
        template = (HERE / 'engine.template').read_text().replace('CONTROL_PORT', str(sock.getsockname()[1]))
        engine.write_text(engine.read_text().replace('use {\n', 'use {\n' + imports, 1) + '\n' + template)
        cmd = [jet, 'test', str(engine), '--filter', 'Constrained TLS engine peer matrix', '-O1', '--time-limit', '900s']
        with listening(cmd) as proc:
            while True:
                try:
                    channel, _ = sock.accept()
                    break
                except TimeoutError:
                    if proc.poll() is not None:
                        raise ValueError(proc.stdout.read())
            channel.settimeout(15)
            with channel, channel.makefile('rwb', buffering=0) as control:
                cells = [(name, role, version, auth, cipher, group)
                         for name, role in product(('openssl', 'mbed'), ('client', 'server'))
                         for (version, auth), suites in ENGINE_SUITES.items()
                         for cipher, group in product(suites, ENGINE_GROUPS)]
                cells += [(name, 'client', version, 'rsa', CIPHERS[0], 'x25519', identity)
                          for name, version, identity in product(('openssl', 'mbed'), ('12', '13'), ('', 'ecdsa'))]
                failures = 0
                for cell in cells:
                    try:
                        engine_cell(control, *cell)
                    except ValueError as error:
                        failures += 1
                        print('FAIL engine', *cell, str(error), flush=True)
                    else:
                        print('PASS engine', *cell, flush=True)
                control.write(bytes(7))
            out, _ = proc.communicate(timeout=30)
            if proc.returncode:
                raise ValueError(out)
            print(f'engine: {len(cells) - failures} passed, {failures} failed')
            if failures:
                sys.exit(1)


def exercise(ports):
    passed = failed = 0
    cells = list(product(('openssl', 'mbed'), ('server', 'client'), ('12', '13'),
                         ('rsa', 'ecdsa'), CIPHERS, GROUPS))
    for p384 in (False, True):
        if p384:
            use_p384_chain()
        with listening(['./server']) as proc:
            if not select.select([proc.stdout], [], [], 10)[0] or proc.stdout.readline().strip() != 'ready':
                raise ValueError('Core server failed to start')
            for cell in cells:
                needs_p384 = cell[1:4] == ('client', '12', 'ecdsa') and cell[-1] == 'secp384r1'
                if needs_p384 != p384:
                    continue
                try:
                    exchange(*cell, ports)
                except (ValueError, sp.TimeoutExpired) as error:
                    failed += 1
                    print('FAIL', *cell, str(error)[-1200:], flush=True)
                else:
                    passed += 1
                    print('PASS', *cell, flush=True)
    print(f'{passed} passed, {failed} failed')
    if failed:
        sys.exit(1)


if __name__ == '__main__':
    # Public applications use the compiler's own Core. The isolated engine
    # test below must discover the private sources in its working directory.
    os.environ.pop('JET_CORE', None)
    os.environ.pop('JET_TOOLCHAIN_ROOT', None)
    compiler = shutil.which(sys.argv[1])
    if not compiler:
        sys.exit('expected a Jet executable')
    compiler = str(Path(compiler).absolute())
    with tempfile.TemporaryDirectory() as work:
        os.chdir(work)
        matrix(compiler)
