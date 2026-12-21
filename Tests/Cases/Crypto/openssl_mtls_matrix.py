"""Exercise the Core TLS engine with OpenSSL, including client authentication."""
from itertools import product
import os
from pathlib import Path
import shutil
import socket
import subprocess as sp
import sys
import tempfile
import time

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'TLSInterop'))
import matrix as tls


def cells():
    # Role is the OpenSSL role. A rejected handshake must report the specific
    # certificate error in Core, not a timeout or an unrelated peer failure.
    for client in ('rsa', 'ecdsa', 'missing', 'untrusted'):
        roles = ('server', 'client') if client in ('rsa', 'ecdsa') else ('client',)
        identity = {'missing': '', 'untrusted': 'untrusted'}.get(client, 'localhost')
        for (version, auth), suites in tls.ENGINE_SUITES.items():
            for role, suite, group in product(roles, suites, tls.ENGINE_GROUPS):
                yield client, (role, version, auth, suite, group, identity)


def certificates():
    for auth, prefix in [('rsa', 'custom-root'), ('ecdsa', 'ec-root')]:
        shutil.copyfile(tls.CERTS / f'{prefix}.ca.cert.pem', f'{auth}-ca.pem')
        for kind in ('cert', 'key'):
            shutil.copyfile(tls.CERTS / f'{prefix}.server.{kind}.pem', f'{auth}.{kind}.pem')
    # Use a valid clientAuth certificate from a different trust anchor for
    # the rejection probe, not a server certificate with the wrong EKU.
    for stem, key in [('localhost', ['rsa:2048']), ('untrusted', ['rsa:2048']),
                      ('ec-client', ['ec', '-pkeyopt', 'ec_paramgen_curve:prime256v1'])]:
        sp.run(['openssl', 'req', '-x509', '-newkey', *key, '-nodes', '-days', '1',
                '-subj', f'/CN={stem}', '-addext', 'basicConstraints=critical,CA:TRUE',
                '-addext', 'extendedKeyUsage=clientAuth', '-keyout', f'{stem}.key.pem',
                '-out', f'{stem}.cert.pem'], check=True, stderr=sp.PIPE)


def exercise(control):
    passed = rejected = failed = 0
    previous = None
    for client, params in cells():
        if client == 'ecdsa' and previous != client:
            # The engine reloads its client identity and trust root per frame.
            for kind in ('cert', 'key'):
                shutil.copyfile(f'ec-client.{kind}.pem', f'localhost.{kind}.pem')
        previous = client
        try:
            tls.engine_cell(control, 'openssl', *params, ecdsa_client=client == 'ecdsa')
        except (ValueError, sp.TimeoutExpired) as error:
            failed += 1
            print('FAIL', client, *params, error, flush=True)
        else:
            if client in ('missing', 'untrusted'):
                rejected += 1
            else:
                passed += 1
    control.write(bytes(7))
    return passed, rejected, failed


def run(jet):
    certificates()
    # Use the same test-only connection driver and wire negotiation checks as
    # the dual-peer gate, without importing private modules into an application.
    root = tls.HERE.parents[2]
    shutil.copytree(root / 'Core', 'Core')
    registry = Path('Compiler/Prelude/CoreSourceParts.tsv')
    registry.parent.mkdir(parents=True)
    shutil.copyfile(root / registry, registry)
    engine = Path('Core/Net/TLS/Engine.jet')
    imports = ('    net: core.net\n    random: core.crypto.random\n'
               '    drbg: __core_crypto_drbg\n    hashes: __core_crypto_md\n')
    with socket.socket() as listener:
        listener.bind(('127.0.0.1', 0))
        listener.listen()
        listener.settimeout(1)
        template = (tls.HERE / 'engine.template').read_text()
        template = template.replace('CONTROL_PORT', str(listener.getsockname()[1]))
        engine.write_text(engine.read_text().replace('use {\n', 'use {\n' + imports, 1) + '\n' + template)
        cmd = [jet, 'test', str(engine), '--filter', 'Constrained TLS engine peer matrix',
               '-O1', '--time-limit', '1500s']
        with tls.listening(cmd) as proc:
            deadline = time.monotonic() + 300
            while True:
                try:
                    channel, _ = listener.accept()
                    break
                except socket.timeout:
                    if proc.poll() is not None:
                        raise RuntimeError(proc.stdout.read())
                    if time.monotonic() >= deadline:
                        raise TimeoutError('Core TLS driver did not start')
            channel.settimeout(15)
            with channel, channel.makefile('rwb', buffering=0) as control:
                passed, rejected, failed = exercise(control)
            out, _ = proc.communicate(timeout=30)
            if proc.returncode:
                raise RuntimeError(out)
            print(f'OpenSSL: {passed} authenticated, {rejected} rejected, {failed} failed')
            if failed:
                sys.exit(1)


if __name__ == '__main__':
    compiler = shutil.which(sys.argv[1])
    if not compiler:
        sys.exit('expected a Jet executable')
    compiler = str(Path(compiler).absolute())
    os.environ.pop('JET_CORE', None)
    os.environ.pop('JET_TOOLCHAIN_ROOT', None)
    with tempfile.TemporaryDirectory() as work:
        os.chdir(work)
        run(compiler)
