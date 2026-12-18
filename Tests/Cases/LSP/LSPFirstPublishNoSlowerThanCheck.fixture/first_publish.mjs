// A client that starts `jet self lsp` from PATH, opens one file and stops at
// the server's first publishDiagnostics for it. It prints the number of
// errors published and exits 0 once the server has shut down, so the step's
// wall time is the server's start, check and first publish.
import { spawn } from "node:child_process";
import fs from "node:fs";
import path from "node:path";

const file = path.resolve(process.argv[2]);
const root = path.resolve(process.argv[3]);
const uri = `file://${file}`;
const text = fs.readFileSync(file, "utf8");
const server = spawn("jet", ["self", "lsp"], { stdio: ["pipe", "pipe", "inherit"] });
const send = (message) => {
  const body = Buffer.from(JSON.stringify(message));
  server.stdin.write(`Content-Length: ${body.length}\r\n\r\n`);
  server.stdin.write(body);
};
let pending = Buffer.alloc(0);
let published = false;
server.stdout.on("data", (chunk) => {
  pending = Buffer.concat([pending, chunk]);
  for (;;) {
    const end = pending.indexOf("\r\n\r\n");
    if (end < 0) return;
    const length = Number(/Content-Length: (\d+)/i.exec(pending.subarray(0, end).toString())[1]);
    if (pending.length < end + 4 + length) return;
    const message = JSON.parse(pending.subarray(end + 4, end + 4 + length).toString());
    pending = pending.subarray(end + 4 + length);
    if (message.id === 1) {
      send({ jsonrpc: "2.0", method: "initialized", params: {} });
      send({ jsonrpc: "2.0", method: "textDocument/didOpen", params: { textDocument: { uri, languageId: "jet", version: 1, text } } });
    }
    if (!published && message.method === "textDocument/publishDiagnostics" && message.params.uri === uri) {
      published = true;
      const errors = message.params.diagnostics.filter((diagnostic) => diagnostic.severity === 1).length;
      console.log(`first publishDiagnostics: ${errors} errors`);
      send({ jsonrpc: "2.0", id: 2, method: "shutdown", params: null });
    }
    if (message.id === 2) send({ jsonrpc: "2.0", method: "exit" });
  }
});
server.on("exit", (code) => process.exit(published && code === 0 ? 0 : 1));
send({ jsonrpc: "2.0", id: 1, method: "initialize", params: { processId: null, rootUri: `file://${root}`, capabilities: {} } });
