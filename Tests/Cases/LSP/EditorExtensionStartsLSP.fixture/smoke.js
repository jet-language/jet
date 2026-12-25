// Activates the VS Code extension with no settings, with the language client
// library its lock file pins, and lets both talk to the language server they
// launch: an open file gets its diagnostics, then the client shuts down.
// Only the editor itself (the `vscode` module) is stood in for.
const childProcess = require("child_process");
const fs = require("fs");
const Module = require("module");
const path = require("path");
const { fileURLToPath, pathToFileURL } = require("url");

const work = process.cwd();

class Uri {
  constructor(href) {
    this.href = href;
    this.scheme = new URL(href).protocol.slice(0, -1);
    this.fsPath = this.scheme === "file" ? fileURLToPath(href) : "";
  }
  static parse(text) { return new Uri(text); }
  static file(file) { return new Uri(pathToFileURL(file).href); }
  toString() { return this.href; }
}
class Position {
  constructor(line, character) { Object.assign(this, { line, character }); }
}
class Range {
  constructor(startLine, startCharacter, endLine, endCharacter) {
    this.start = new Position(startLine, startCharacter);
    this.end = new Position(endLine, endCharacter);
  }
}
class Diagnostic {
  constructor(range, message, severity) { Object.assign(this, { range, message, severity }); }
}
class Disposable {
  constructor(dispose) { this.dispose = dispose; }
  static from(...all) { return new Disposable(() => all.forEach((one) => one.dispose())); }
}
class EventEmitter {
  listeners = new Set();
  event = (listener) => {
    this.listeners.add(listener);
    return { dispose: () => this.listeners.delete(listener) };
  };
  fire(value) { for (const listener of [...this.listeners]) listener(value); }
  dispose() { this.listeners.clear(); }
}
class CancellationTokenSource {
  cancelled = new EventEmitter();
  token = { isCancellationRequested: false, onCancellationRequested: this.cancelled.event };
  cancel() {
    this.token.isCancellationRequested = true;
    this.cancelled.fire();
  }
  dispose() { this.cancelled.dispose(); }
}

// Any other part of the editor: a class to extend, an enum, or a function
// that registers or creates something. None of them is a promise.
const editor = (known) => new Proxy(known, {
  apply: () => part(),
  get: (target, key) => (key in target || key === "then" || typeof key === "symbol" ? target[key] : part()),
});
const part = () => editor(function () {});

const main = path.join(work, "main.jet");
const text = fs.readFileSync(main, "utf8");
const openFile = { uri: Uri.file(main), fileName: main, languageId: "jet", version: 1, getText: () => text };
const folder = { uri: Uri.file(work), name: "workspace", index: 0 };
const output = { append: (piece) => process.stdout.write(piece), appendLine: (line) => console.log(line), show() {}, dispose() {} };
const report = (kind) => async (message) => console.log(`${kind}: ${message}`);

const vscode = editor({
  version: "1.82.0",
  Uri, Position, Range, Diagnostic, Disposable, EventEmitter, CancellationTokenSource,
  env: editor({ appName: "smoke", language: "en" }),
  workspace: editor({
    isTrusted: true,
    workspaceFolders: [folder],
    getWorkspaceFolder: () => folder,
    // Every setting reads as unset.
    getConfiguration: () => ({ get: (_key, fallback) => fallback }),
    textDocuments: [openFile],
    notebookDocuments: [],
  }),
  window: editor({
    activeTextEditor: undefined,
    tabGroups: editor({ all: [] }),
    createOutputChannel: () => output,
    showErrorMessage: report("error"),
    showWarningMessage: report("warning"),
    showInformationMessage: report("information"),
  }),
  languages: editor({
    match: (selector, document) => Number([selector].flat().some((filter) => filter.language === document.languageId)),
    createDiagnosticCollection: () => ({ set: received, delete() {}, clear() {}, dispose() {} }),
  }),
});

const load = Module._load;
Module._load = function (request, ...rest) {
  return request === "vscode" ? vscode : load.call(this, request, ...rest);
};

const spawn = childProcess.spawn;
childProcess.spawn = (command, args, options) => {
  console.log(`launch: ${command} ${args.join(" ")}`);
  console.log(`cwd: ${options.cwd === work ? "workspace folder" : options.cwd}`);
  const server = spawn(command, args, options);
  server.on("exit", (code) => {
    console.log(`server exit: ${code}`);
    // The client would start a server that fell over again and again.
    process.exit(code === 0 ? 0 : 1);
  });
  return server;
};

const extension = require(path.join(work, "extension.js"));
let stopping = false;

function received(uri, diagnostics) {
  if (stopping || uri.fsPath !== main || diagnostics.length === 0) return;
  stopping = true;
  for (const { range, code } of diagnostics) {
    console.log(`diagnostic: ${range.start.line + 1}:${range.start.character + 1} ${code?.value ?? code}`);
  }
  extension.deactivate();
}

extension.activate({ subscriptions: [] });
