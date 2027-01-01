// Sequential LSP client for the semantic matrix and cold-start measurement.
import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { once } from 'node:events';
import { pathToFileURL } from 'node:url';

async function* frames(stream) {
  let pending = Buffer.alloc(0);
  for await (const chunk of stream) {
    pending = Buffer.concat([pending, chunk]);
    for (;;) {
      const end = pending.indexOf('\r\n\r\n');
      if (end < 0) break;
      const length = /Content-Length:\s*(\d+)/i.exec(pending.subarray(0, end).toString());
      assert(length, 'missing Content-Length');
      const stop = end + 4 + Number(length[1]);
      if (pending.length < stop) break;
      yield JSON.parse(pending.subarray(end + 4, stop));
      pending = pending.subarray(stop);
    }
  }
  assert.equal(pending.length, 0, 'truncated frame');
}

export async function session(root, run) {
  const server = spawn('jet', ['self', 'lsp'], { stdio: ['pipe', 'pipe', 'inherit'] });
  const closed = once(server, 'close');
  const messages = frames(server.stdout);
  const publications = new Map();
  let id = 0;
  function send(method, params, id) {
    const body = JSON.stringify({ jsonrpc: '2.0', method, params, id });
    server.stdin.write(`Content-Length: ${Buffer.byteLength(body)}\r\n\r\n${body}`);
  }
  async function receive() {
    const { value, done } = await messages.next();
    assert(!done, 'unexpected EOF from jet self lsp');
    if (value.method === 'textDocument/publishDiagnostics') publications.set(value.params.uri, value.params);
    return value;
  }
  async function request(method, params, expectedError) {
    send(method, params, ++id);
    for (;;) {
      const message = await receive();
      if (message.id === undefined) continue;
      assert.equal(message.id, id);
      assert.equal(message.error?.code, expectedError, `${method}: ${message.error?.message}`);
      return message.result;
    }
  }
  async function open(uri, text) {
    send('textDocument/didOpen', { textDocument: { uri, languageId: 'jet', version: 1, text } });
    for (;;) {
      const m = await receive();
      if (m.method === 'textDocument/publishDiagnostics' && m.params.uri === uri) return m.params;
    }
  }
  try {
    const init = await request('initialize', { processId: null, rootUri: pathToFileURL(root).href,
      capabilities: { workspace: { workspaceEdit: { documentChanges: true } } } });
    assert(init.capabilities.renameProvider);
    send('initialized', {});
    await run({ send, request, open, publications });
    await request('shutdown', null);
    send('exit');
    server.stdin.end();
    for await (const message of messages) assert.fail(`message after shutdown: ${JSON.stringify(message)}`);
    assert.deepEqual(await closed, [0, null]);
  } finally {
    if (server.exitCode === null) server.kill();
  }
}
