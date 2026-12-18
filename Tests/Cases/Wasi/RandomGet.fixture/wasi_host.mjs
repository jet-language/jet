// A WASI preview1 host (node:wasi) that scripts only `random_get`, so a case
// can drive the guest's entropy fill through Interrupted, a final errno and a
// host trap. Every other import is node's own preview1 implementation.
//
//   node wasi_host.mjs <script> <module.wasm>
//
// <script> is `-` (every call is the real provider) or comma-separated
// `LEN=ACTION` rules, one per requested length:
//   ok      the real provider fills the buffer (also every unnamed length);
//   intrN   the first N calls answer ERRNO_INTR (27), later calls are real;
//   errnoE  every call answers errno E;
//   trap    the call traps the guest (host exit 134).
// Before any answer other than success the host writes a canary over the
// whole buffer, so a guest that keeps or returns those bytes is caught.
//
// On exit, stderr gets one line per requested length, in length order:
//   random_get len=L calls=C zeroed=Z last=OK|INTR|E<errno>|TRAP
// where `zeroed` counts the calls whose buffer arrived all zero, then
//   canary=absent | canary=present at <address>
// from a scan of the guest's memory. A trap adds `trap: random_get len=L`.
import { readFileSync } from "node:fs";
import { WASI } from "node:wasi";

const ERRNO_INTR = 27;
const CANARY = [0xa5, 0x4a, 0xe7, 0x43, 0xa5, 0x4e, 0xa5, 0x59];

const [script, path] = process.argv.slice(2);
if (script === undefined || path === undefined) {
  process.stderr.write("usage: node wasi_host.mjs <script> <module.wasm>\n");
  process.exit(2);
}

const rules = new Map();
if (script !== "-") {
  for (const rule of script.split(",")) {
    const match = /^(\d+)=(ok|intr\d+|errno\d+|trap)$/.exec(rule);
    if (match === null) {
      process.stderr.write(`wasi_host: bad rule \`${rule}\`\n`);
      process.exit(2);
    }
    rules.set(Number(match[1]), match[2]);
  }
}

const bytes = readFileSync(path);
// A component (layer 1) is preview2 only; this host runs core modules.
if (bytes.length < 8 || bytes.readUInt32LE(0) !== 0x6d736100 || bytes.readUInt32LE(4) !== 1) {
  process.stderr.write(`wasi_host: ${path} is not a core WebAssembly module\n`);
  process.exit(2);
}
const module = new WebAssembly.Module(bytes);
for (const entry of WebAssembly.Module.imports(module)) {
  if (entry.module !== "wasi_snapshot_preview1") {
    process.stderr.write(`wasi_host: import ${entry.module}.${entry.name} is outside wasi_snapshot_preview1\n`);
    process.exit(2);
  }
}

const wasi = new WASI({ version: "preview1", args: [path], env: {}, returnOnExit: true });
const imports = wasi.getImportObject();
const real = imports.wasi_snapshot_preview1.random_get;
const seen = new Map();
let memory = null;

class HostTrap extends Error {}

imports.wasi_snapshot_preview1.random_get = (buffer, length) => {
  const view = new Uint8Array(memory.buffer, buffer, length);
  const row = seen.get(length) ?? { calls: 0, zeroed: 0, last: "" };
  seen.set(length, row);
  row.calls += 1;
  if (view.every((byte) => byte === 0)) row.zeroed += 1;
  const action = rules.get(length) ?? "ok";
  if (action === "trap") {
    row.last = "TRAP";
    throw new HostTrap(`random_get len=${length}`);
  }
  let errno = 0;
  if (action.startsWith("intr") && row.calls <= Number(action.slice(4))) errno = ERRNO_INTR;
  if (action.startsWith("errno")) errno = Number(action.slice(5));
  if (errno === 0) {
    row.last = "OK";
    return real(buffer, length);
  }
  for (let at = 0; at < length; at += 1) view[at] = CANARY[at % CANARY.length];
  row.last = errno === ERRNO_INTR ? "INTR" : `E${errno}`;
  return errno;
};

const instance = new WebAssembly.Instance(module, imports);
memory = instance.exports.memory;

const report = () => {
  for (const length of [...seen.keys()].sort((a, b) => a - b)) {
    const row = seen.get(length);
    process.stderr.write(`random_get len=${length} calls=${row.calls} zeroed=${row.zeroed} last=${row.last}\n`);
  }
  const heap = new Uint8Array(memory.buffer);
  let found = -1;
  for (let at = 0; found < 0 && at + CANARY.length <= heap.length; at += 1) {
    if (CANARY.every((byte, index) => heap[at + index] === byte)) found = at;
  }
  process.stderr.write(found < 0 ? "canary=absent\n" : `canary=present at ${found}\n`);
};

let code;
try {
  code = wasi.start(instance);
} catch (error) {
  if (!(error instanceof HostTrap)) throw error;
  process.stderr.write(`trap: ${error.message}\n`);
  report();
  process.exit(134);
}
report();
process.exit(code);
