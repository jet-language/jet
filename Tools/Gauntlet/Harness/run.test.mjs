import assert from "node:assert/strict";
import { execFile } from "node:child_process";
import { promises as fs, chmodSync } from "node:fs";
import { mkdtemp } from "node:fs/promises";
import net from "node:net";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import test from "node:test";
import { promisify } from "node:util";

import { loadEntries, mergeEarlierResult, probeAxisTools, runToolEntry, stageEntry } from "./run.mjs";

const scratchRoot = path.join(os.homedir(), ".cache", "jet-dev", "scratch");
const execFileAsync = promisify(execFile);
const repoRoot = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "../../..");
const parallelGrepDir = path.join(repoRoot, "Tools", "Gauntlet", "Entries", "ParallelGrep", "Jet");
const envRunner = path.join(repoRoot, "Tools", "Agent", "JetEnv.jet");
const stagedEntryTestOptions = { timeout: 120_000 };

async function withScratch(name, callback) {
  await fs.mkdir(scratchRoot, { recursive: true });
  const root = await mkdtemp(path.join(scratchRoot, `gauntlet-${name}-`));
  try {
    return await callback(root);
  } finally {
    await fs.rm(root, { recursive: true, force: true });
  }
}

async function freePort() {
  const server = net.createServer();
  await new Promise((resolve, reject) => {
    server.once("error", reject);
    server.listen(0, "127.0.0.1", resolve);
  });
  const port = server.address().port;
  await new Promise((resolve, reject) => server.close((error) => error ? reject(error) : resolve()));
  return port;
}

function artifactSource(runBody, peerPort = null) {
  const peerCheck = peerPort === null ? "" : [
    "const { spawnSync } = require('node:child_process');",
    `if (spawnSync('python3', ['-c', "import socket,sys; s=socket.create_connection(('127.0.0.1', int(sys.argv[1])), 1); s.close()", '${peerPort}'], { stdio: 'ignore' }).status !== 0) process.exit(1);`,
  ].join("\n");
  return [
    "#!/usr/bin/env node",
    "const fs = require('node:fs');",
    "const path = require('node:path');",
    peerCheck,
    runBody,
    "",
  ].join("\n");
}

function fakeJetSource({ expected, peerPort = null, stateful = false, failOn = null }) {
  const peerCheck = peerPort === null ? "" : [
    "const { spawnSync } = require('node:child_process');",
    `if (spawnSync('python3', ['-c', "import socket,sys; s=socket.create_connection(('127.0.0.1', int(sys.argv[1])), 1); s.close()", '${peerPort}'], { stdio: 'ignore' }).status !== 0) process.exit(1);`,
  ].join("\n");
  const runBody = stateful ? [
    "const statePath = path.resolve('state.txt');",
    "const value = (fs.existsSync(statePath) ? Number(fs.readFileSync(statePath, 'utf8')) : 0) + 1;",
    "fs.writeFileSync(statePath, String(value));",
    "process.stdout.write(`${value}\\n`);",
  ].join("\n") : `process.stdout.write(${JSON.stringify(expected)});`;
  return [
    "#!/usr/bin/env node",
    "const fs = require('node:fs');",
    "const path = require('node:path');",
    "const args = process.argv.slice(2);",
    `const artifact = ${JSON.stringify(artifactSource(runBody, peerPort))};`,
    "if (args[0] === 'build') {",
    "  fs.mkdirSync('.jet/build', { recursive: true });",
    "  fs.writeFileSync('.jet/build/run', artifact);",
    "  fs.chmodSync('.jet/build/run', 0o755);",
    "  process.exit(0);",
    "}",
    "if (args[0] !== 'run' && args[0] !== 'dev') process.exit(1);",
    `if (args[0] === ${JSON.stringify(failOn)}) process.exit(1);`,
    peerCheck,
    runBody,
    "",
  ].join("\n");
}

async function writeEntry(root, name, { expected, spec = {}, fakeJet }) {
  const entryDir = path.join(root, "entry");
  await fs.mkdir(path.join(entryDir, "Jet"), { recursive: true });
  await fs.writeFile(path.join(entryDir, "entry.json"), JSON.stringify({ name, mode: spec.mode ?? "batch", languages: ["jet"], spec }));
  await fs.writeFile(path.join(entryDir, "expected.out"), expected);
  await fs.writeFile(path.join(entryDir, "Jet", "run.jet"), "// behavior fixture\n");
  const jetBin = path.join(root, "fake-jet");
  await fs.writeFile(jetBin, fakeJet);
  chmodSync(jetBin, 0o755);
  return { entryDir, jetBin };
}

function peerSource(logPath) {
  return [
    "import signal",
    "import socket",
    `LOG = ${JSON.stringify(logPath)}`,
    "server = socket.socket()",
    "server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)",
    "server.bind(('127.0.0.1', int(__import__('sys').argv[1])))",
    "server.listen()",
    "running = True",
    "def stop(*_args):",
    "    global running",
    "    running = False",
    "    server.close()",
    "    with open(LOG, 'a', encoding='utf8') as log: log.write('stop\\n')",
    "signal.signal(signal.SIGTERM, stop)",
    "with open(LOG, 'a', encoding='utf8') as log: log.write('start\\n')",
    "server.settimeout(0.2)",
    "while running:",
    "    try:",
    "        client, _ = server.accept()",
    "        client.close()",
    "    except socket.timeout:",
    "        pass",
    "    except OSError:",
    "        break",
  ].join("\n");
}

test("peer fixture spans all Jet tiers with one tier lifetime", stagedEntryTestOptions, async () => {
  await withScratch("peer-lifetime", async (root) => {
    const port = await freePort();
    const logPath = path.join(root, "peer-events.log");
    const expected = "ok\n";
    const files = await writeEntry(root, "peer-lifetime-fixture", {
      expected,
      fakeJet: fakeJetSource({ expected, peerPort: port }),
      spec: { args: [], peer: { script: "peer.py", port } },
    });
    await fs.writeFile(path.join(files.entryDir, "peer.py"), peerSource(logPath));
    const result = await stageEntry(files.entryDir, {
      name: "peer-lifetime-fixture",
      mode: "batch",
      languages: ["jet"],
      spec: { args: [], peer: { script: "peer.py", port } },
    }, path.join(root, "run"), files.jetBin, 1, true);

    assert.equal(result.status, "ok");
    assert.equal(result.jet_tiers.aot.status, "ok");
    assert.equal(result.jet_tiers.run.status, "ok");
    assert.equal(result.jet_tiers.dev.status, "ok");
    assert.deepEqual((await fs.readFile(logPath, "utf8")).trim().split("\n"), ["start", "stop", "start", "stop"]);
  });
});

test("batch-step reset is reused by measured runs", stagedEntryTestOptions, async () => {
  await withScratch("batch-reset", async (root) => {
    const expected = "1\n2\n";
    const files = await writeEntry(root, "batch-reset-fixture", {
      expected,
      fakeJet: fakeJetSource({ expected, stateful: true }),
      spec: { mode: "batch-steps", args: [], steps: [[], []] },
    });
    const result = await stageEntry(files.entryDir, {
      name: "batch-reset-fixture",
      mode: "batch-steps",
      languages: ["jet"],
      spec: { args: [], steps: [[], []] },
    }, path.join(root, "run"), files.jetBin, 1, true);

    assert.equal(result.status, "ok");
    assert.equal(result.jet_tiers.run.status, "ok");
    assert.equal(result.jet_tiers.dev.status, "ok");
  });
});

test("peer fixture stops when a Jet tier fails", stagedEntryTestOptions, async () => {
  await withScratch("peer-failure", async (root) => {
    const port = await freePort();
    const logPath = path.join(root, "peer-events.log");
    const expected = "ok\n";
    const files = await writeEntry(root, "peer-failure-fixture", {
      expected,
      fakeJet: fakeJetSource({ expected, peerPort: port, failOn: "run" }),
      spec: { args: [], peer: { script: "peer.py", port } },
    });
    await fs.writeFile(path.join(files.entryDir, "peer.py"), peerSource(logPath));
    const result = await stageEntry(files.entryDir, {
      name: "peer-failure-fixture",
      mode: "batch",
      languages: ["jet"],
      spec: { args: [], peer: { script: "peer.py", port } },
    }, path.join(root, "run"), files.jetBin, 1, true);

    assert.equal(result.status, "broken");
    assert.equal(result.jet_tiers.run.status, "broken");
    assert.deepEqual((await fs.readFile(logPath, "utf8")).trim().split("\n"), ["start", "stop", "start", "stop"]);
  });
});

test("a service row's startup is the median of one fresh-process sample per run", stagedEntryTestOptions, async () => {
  await withScratch("service-startup", async (root) => {
    const launcher = path.join(root, "launch");
    await execFileAsync("cc", ["-O2", "-o", launcher, path.join(repoRoot, "Tools", "Gauntlet", "Harness", "launch.c")]);
    const fixtures = path.join(repoRoot, "Tools", "Gauntlet", "Entries", "RunStageEntry", "Fixtures");
    const jetBin = path.join(root, "jet");
    await fs.copyFile(path.join(fixtures, "fake-jet.txt"), jetBin);
    chmodSync(jetBin, 0o755);
    const entryDir = path.join(fixtures, "service");
    const entry = JSON.parse(await fs.readFile(path.join(entryDir, "entry.json"), "utf8"));
    const previousLauncher = process.env.JET_GAUNTLET_LAUNCHER;
    process.env.JET_GAUNTLET_LAUNCHER = launcher;
    try {
      const result = await stageEntry(entryDir, entry, path.join(root, "run"), jetBin, 3, false);
      for (const language of ["jet", "python"]) {
        const row = result.rows[language];
        assert.equal(row.status, "ok", `${language}: ${row.reason}`);
        const samples = row.metrics.service_startup_samples_seconds;
        assert.equal(samples.length, 3);
        assert.ok(samples.every((sample) => sample > 0));
        assert.equal(row.metrics.service_startup_seconds, [...samples].sort((left, right) => left - right)[1]);
        assert.equal(row.metrics.service_startup_noise.count, 3);
      }
    } finally {
      if (previousLauncher === undefined) delete process.env.JET_GAUNTLET_LAUNCHER;
      else process.env.JET_GAUNTLET_LAUNCHER = previousLauncher;
    }
  });
});

test("Zig axis probe uses the rail's version subcommand", async () => {
  await withScratch("zig-probe", async (root) => {
    const bin = path.join(root, "bin");
    await fs.mkdir(bin, { recursive: true });
    const zig = path.join(bin, "zig");
    await fs.writeFile(zig, "#!/bin/sh\nif [ \"${1:-}\" = version ]; then printf '0.16.0\\n'; exit 0; fi\nprintf 'use zig version subcommand\\n' >&2\nexit 1\n");
    chmodSync(zig, 0o755);
    const previousPath = process.env.PATH;
    process.env.PATH = `${bin}${path.delimiter}${previousPath ?? ""}`;
    try {
      const [probe] = await probeAxisTools(root, ["zig"], path.join(root, "missing-jet"));
      assert.equal(probe.status, "available");
    } finally {
      if (previousPath === undefined) delete process.env.PATH;
      else process.env.PATH = previousPath;
    }
  });
});

test("parallel-grep .para().map probe preserves byte-exact output", stagedEntryTestOptions, async () => {
  await withScratch("parallel-grep-contract", async (root) => {
    const fixture = path.join(root, "files");
    await fs.mkdir(fixture, { recursive: true });
    await fs.writeFile(path.join(fixture, "a.txt"), "needle-7f needle-7f\n");
    await fs.writeFile(path.join(fixture, "b.txt"), "none\n");
    await fs.writeFile(path.join(fixture, "ignored.md"), "needle-7f\n");
    const expected = `${path.join(fixture, "a.txt")}:2\nfiles 1/2 total 2\n`;
    const source = await fs.readFile(path.join(parallelGrepDir, "run.jet"), "utf8");
    assert.doesNotMatch(source, /pair\.b/);
    assert.match(source, /\.para\(\)\.map\(/);
    const result = await execFileAsync(
      envRunner,
      ["jet", "run", "run.jet", "--", fixture, "needle-7f"],
      { cwd: parallelGrepDir, timeout: 120_000 },
    );
    assert.equal(result.stdout, expected);
    assert.doesNotMatch(result.stderr, /E0405|pair\.b/);
  });
});

// A tool entry: the original count.mjs and its twin Count.jet (here a fake
// jet that prints what the twin would) both read the fixture input.txt.
async function writeToolEntry(root, { twinOutput }) {
  const entryDir = path.join(root, "entries", "count");
  await fs.mkdir(path.join(entryDir, "fixtures"), { recursive: true });
  await fs.mkdir(path.join(entryDir, "expected"), { recursive: true });
  await fs.mkdir(path.join(root, "Tools", "count"), { recursive: true });
  await fs.writeFile(path.join(root, "Tools", "count", "count.mjs"), "import fs from 'node:fs';\nfs.writeFileSync('seen.txt', '1');\nprocess.stdout.write(`${fs.readFileSync(process.argv[2], 'utf8').split('\\n').filter(Boolean).length}\\n`);\n");
  await fs.writeFile(path.join(root, "Tools", "count", "Count.jet"), "// the twin's source; the fake jet below stands in for running it\n");
  await fs.writeFile(path.join(entryDir, "fixtures", "input.txt"), "a\nb\nc\n");
  await fs.writeFile(path.join(entryDir, "expected", "lines.out"), "3\n");
  const entry = { name: "count", mode: "tool", tool: { original: "Tools/count/count.mjs", jet: "Tools/count/Count.jet", fixtures: "fixtures", cases: [{ args: ["input.txt"], expected: "expected/lines.out" }] } };
  await fs.writeFile(path.join(entryDir, "entry.json"), JSON.stringify(entry));
  await fs.mkdir(path.join(root, "entries", "sum", "Jet"), { recursive: true });
  await fs.writeFile(path.join(root, "entries", "sum", "entry.json"), JSON.stringify({ name: "sum", mode: "batch", languages: ["jet"] }));
  const jetBin = path.join(root, "fake-jet");
  await fs.writeFile(jetBin, `#!/bin/sh\nprintf ${JSON.stringify(twinOutput)}\n`);
  chmodSync(jetBin, 0o755);
  return { entryDir, entry, jetBin };
}

test("tool entries load apart from comparison entries and pass parity", stagedEntryTestOptions, async () => {
  await withScratch("tool-entry", async (root) => {
    const { entryDir, entry, jetBin } = await writeToolEntry(root, { twinOutput: "3\\n" });
    const { loaded, tools, skipped } = await loadEntries(path.join(root, "entries"), null);
    assert.deepEqual(loaded.map((item) => item.entry.name), ["sum"]);
    assert.deepEqual(tools.map((item) => item.entry.name), ["count"]);
    assert.deepEqual(skipped, []);
    const result = await runToolEntry(entryDir, entry, jetBin, path.join(root, "work"), root);
    assert.equal(result.status, "pass");
    assert.deepEqual(result.cases.map((row) => [row.case, row.original.status, row.jet.status]), [[1, "pass", "pass"]]);
    // The original wrote seen.txt into its own copy of the fixtures only.
    assert.equal(await fs.readFile(path.join(root, "work", "case-1-original", "seen.txt"), "utf8"), "1");
    await assert.rejects(fs.access(path.join(entryDir, "fixtures", "seen.txt")));
  });
});

test("a tool twin whose output differs fails its case by byte", stagedEntryTestOptions, async () => {
  await withScratch("tool-mismatch", async (root) => {
    const { entryDir, entry, jetBin } = await writeToolEntry(root, { twinOutput: "4\\n" });
    const result = await runToolEntry(entryDir, entry, jetBin, path.join(root, "work"), root);
    assert.equal(result.status, "fail");
    assert.equal(result.cases[0].original.status, "pass");
    assert.equal(result.cases[0].jet.reason, "byte 0: expected \"3\\n\", got \"4\\n\" (length 2/2)");
  });
});

test("a tool entry whose twin is missing is broken and runs nothing", stagedEntryTestOptions, async () => {
  await withScratch("tool-broken", async (root) => {
    const { entryDir, entry, jetBin } = await writeToolEntry(root, { twinOutput: "3\\n" });
    await fs.rm(path.join(root, "Tools", "count", "Count.jet"));
    const result = await runToolEntry(entryDir, entry, jetBin, path.join(root, "work"), root);
    assert.equal(result.status, "broken");
    assert.equal(result.reason, "tool.jet `Tools/count/Count.jet` does not exist");
    assert.deepEqual(result.cases, []);
  });
});

test("a tool case's env reaches both runs and its exit is the code both must give", stagedEntryTestOptions, async () => {
  await withScratch("tool-env-exit", async (root) => {
    const { entryDir, entry, jetBin } = await writeToolEntry(root, { twinOutput: "refused\\n" });
    await fs.writeFile(path.join(root, "Tools", "count", "count.mjs"), "process.stdout.write(`${process.env.COUNT_MODE}\\n`);\nprocess.exit(3);\n");
    await fs.writeFile(jetBin, "#!/bin/sh\nprintf '%s\\n' \"$COUNT_MODE\"\nexit 3\n");
    await fs.writeFile(path.join(entryDir, "expected", "lines.out"), "refused\n");
    entry.tool.cases = [{ args: [], env: { COUNT_MODE: "refused" }, exit: 3, expected: "expected/lines.out" }];
    const result = await runToolEntry(entryDir, entry, jetBin, path.join(root, "work"), root);
    assert.equal(result.status, "pass");
    entry.tool.cases = [{ args: [], env: { COUNT_MODE: "refused" }, expected: "expected/lines.out" }];
    const strict = await runToolEntry(entryDir, entry, jetBin, path.join(root, "work"), root);
    assert.equal(strict.status, "fail");
    assert.match(strict.cases[0].original.reason, /^exit 3, not 0/);
  });
});

test("a tool case's env wins over the dev shell's variables in both runs", stagedEntryTestOptions, async () => {
  await withScratch("tool-env-shell", async (root) => {
    const { entryDir, entry, jetBin } = await writeToolEntry(root, { twinOutput: "" });
    // The dev shell exports CC, its own compiler; JetEnv applies it over the
    // caller's, so only a CC set again inside JetEnv reaches the programs.
    await fs.writeFile(path.join(root, "Tools", "count", "count.mjs"), "process.stdout.write(`${process.env.CC}\\n`);\n");
    await fs.writeFile(jetBin, "#!/bin/sh\nprintf '%s\\n' \"$CC\"\n");
    await fs.writeFile(path.join(entryDir, "expected", "lines.out"), "./fake-cc\n");
    entry.tool.cases = [{ args: [], env: { CC: "./fake-cc" }, expected: "expected/lines.out" }];
    const result = await runToolEntry(entryDir, entry, jetBin, path.join(root, "work"), root);
    assert.deepEqual(result.cases.map((row) => [row.original, row.jet]), [[{ status: "pass" }, { status: "pass" }]]);
  });
});

test("a tool case's env reaches its programs and its check but never JetEnv, which refuses a scratch variable on /tmp", stagedEntryTestOptions, async () => {
  await withScratch("tool-check-env", async (root) => {
    const { entryDir, entry, jetBin } = await writeToolEntry(root, { twinOutput: "" });
    // Each program refuses the /tmp CARGO_TARGET_DIR itself, with 65; JetEnv
    // would refuse it before either ran, with 64. The check (the fake jet
    // again) prints the variable it sees.
    const refused = "/tmp/gauntlet-check-env-refused";
    await fs.writeFile(path.join(root, "Tools", "count", "count.mjs"), "process.exit(process.env.CARGO_TARGET_DIR.startsWith('/tmp/') ? 65 : 0);\n");
    await fs.writeFile(jetBin, "#!/bin/sh\ncase \"$1\" in\n*check.jet) printf '%s\\n' \"$CARGO_TARGET_DIR\" ;;\n*) case \"$CARGO_TARGET_DIR\" in /tmp/*) exit 65 ;; esac ;;\nesac\n");
    await fs.writeFile(path.join(entryDir, "check.jet"), "// the check's source; the fake jet stands in for running it\n");
    await fs.writeFile(path.join(entryDir, "expected", "lines.out"), `${refused}\n`);
    entry.tool.cases = [{ args: [], env: { CARGO_TARGET_DIR: refused }, exit: 65, check: "check.jet", expected: "expected/lines.out" }];
    const result = await runToolEntry(entryDir, entry, jetBin, path.join(root, "work"), root);
    assert.deepEqual(result.cases.map((row) => [row.original, row.jet]), [[{ status: "pass" }, { status: "pass" }]]);
  });
});

test("a tool case's args reach the twin verbatim, a leading -- included", stagedEntryTestOptions, async () => {
  await withScratch("tool-separator", async (root) => {
    const { entryDir, entry, jetBin } = await writeToolEntry(root, { twinOutput: "" });
    await fs.writeFile(path.join(root, "Tools", "count", "count.mjs"), "process.stdout.write(`${process.argv.slice(2).join(' ')}\\n`);\n");
    // As jet does, the fake drops one `--` that ends its own options.
    await fs.writeFile(jetBin, "#!/bin/sh\nshift\n[ \"$1\" = -- ] && shift\nprintf '%s\\n' \"$*\"\n");
    await fs.writeFile(path.join(entryDir, "expected", "lines.out"), "-- true\n");
    entry.tool.cases = [{ args: ["--", "true"], expected: "expected/lines.out" }];
    const result = await runToolEntry(entryDir, entry, jetBin, path.join(root, "work"), root);
    assert.deepEqual(result.cases.map((row) => [row.original, row.jet]), [[{ status: "pass" }, { status: "pass" }]]);
  });
});

test("the jet a tool case's scripts run is the --jet-bin compiler", stagedEntryTestOptions, async () => {
  await withScratch("tool-inner-jet", async (root) => {
    const { entryDir, entry } = await writeToolEntry(root, { twinOutput: "" });
    await fs.writeFile(path.join(root, "Tools", "count", "count.mjs"), "import { execFileSync } from 'node:child_process';\nprocess.stdout.write(execFileSync('jet', ['probe']));\n");
    // The compiler the harness runs under, which runs the dev shell.
    let shellJet = null;
    for (const directory of (process.env.PATH ?? "").split(path.delimiter).filter(Boolean)) {
      if (shellJet === null && await fs.access(path.join(directory, "jet"), fs.constants.X_OK).then(() => true, () => false)) shellJet = path.join(directory, "jet");
    }
    assert.notEqual(shellJet, null, "no jet on PATH");
    // The named compiler: it runs the dev shell with the harness's own jet,
    // answers `jet probe` with its $JET, and run as the twin asks the `jet`
    // on PATH, as the original does.
    const jetBin = path.join(root, "bin", "jet");
    await fs.mkdir(path.dirname(jetBin), { recursive: true });
    await fs.writeFile(jetBin, `#!/bin/sh\ncase "$1" in\n  */JetEnv.jet) exec ${JSON.stringify(shellJet)} "$@" ;;\n  probe) printf 'inner %s\\n' "$JET"; exit 0 ;;\nesac\nexec jet probe\n`);
    chmodSync(jetBin, 0o755);
    await fs.writeFile(path.join(entryDir, "expected", "lines.out"), `inner ${jetBin}\n`);
    const result = await runToolEntry(entryDir, entry, jetBin, path.join(root, "work"), root);
    assert.deepEqual(result.cases.map((row) => [row.original, row.jet]), [[{ status: "pass" }, { status: "pass" }]]);
  });
});

// An entry with a Jet row and a Node twin, both printing `expected`.
async function writeNodePeerEntry(root, name, expected) {
  const files = await writeEntry(root, name, { expected, fakeJet: fakeJetSource({ expected }) });
  await fs.mkdir(path.join(files.entryDir, "Node"), { recursive: true });
  await fs.writeFile(path.join(files.entryDir, "Node", "main.mjs"), `process.stdout.write(${JSON.stringify(expected)});\n`);
  return { ...files, entry: { name, mode: "batch", languages: ["jet", "node"], spec: { args: [] } } };
}

test("a Jet-only run leaves the peer rows unmeasured and a merge takes them from the earlier run", stagedEntryTestOptions, async () => {
  await withScratch("languages-merge", async (root) => {
    const { entryDir, jetBin, entry } = await writeNodePeerEntry(root, "languages-merge-fixture", "ok\n");
    const earlier = await stageEntry(entryDir, entry, path.join(root, "full"), jetBin, 1, true);
    assert.equal(earlier.status, "ok");
    assert.equal(earlier.rows.node.status, "ok");

    const jetOnly = await stageEntry(entryDir, entry, path.join(root, "jet-only"), jetBin, 1, true, null, new Set(["jet"]));
    assert.equal(jetOnly.rows.jet.status, "ok");
    assert.equal(jetOnly.rows.node.status, "unavailable");
    assert.equal(jetOnly.rows.node.not_measured, true);
    assert.equal(jetOnly.rows.node.runtime, undefined);
    assert.equal(jetOnly.status, "broken");

    const merged = mergeEarlierResult(jetOnly, earlier, { run_id: "earlier-run" });
    assert.equal(merged.status, "ok");
    assert.equal(merged.rows.jet, jetOnly.rows.jet);
    assert.equal(merged.rows.node.carried_from, "earlier-run");
    assert.deepEqual(merged.rows.node.metrics, earlier.rows.node.metrics);
    assert.equal(merged.comparisons.node.status, "ok");
    assert.equal(merged.jet_tiers, jetOnly.jet_tiers);
  });
});

test("a merge carries no row whose program changed since the earlier run, and a peer-only run carries Jet's tiers", stagedEntryTestOptions, async () => {
  await withScratch("languages-stale", async (root) => {
    const { entryDir, jetBin, entry } = await writeNodePeerEntry(root, "languages-stale-fixture", "ok\n");
    const earlier = await stageEntry(entryDir, entry, path.join(root, "full"), jetBin, 1, true);
    assert.equal(earlier.status, "ok");

    const nodeOnly = await stageEntry(entryDir, entry, path.join(root, "node-only"), jetBin, 1, true, null, new Set(["node"]));
    assert.equal(nodeOnly.rows.jet.not_measured, true);
    assert.ok(Object.values(nodeOnly.jet_tiers).every((tier) => tier.not_measured === true && tier.status === "unavailable"));
    const carried = mergeEarlierResult(nodeOnly, earlier, { run_id: "earlier-run" });
    assert.equal(carried.status, "ok");
    assert.equal(carried.rows.jet.carried_from, "earlier-run");
    assert.deepEqual(Object.keys(carried.jet_tiers), Object.keys(earlier.jet_tiers));
    assert.ok(Object.values(carried.jet_tiers).every((tier) => tier.carried_from === "earlier-run" && tier.status === "ok"));

    await fs.appendFile(path.join(entryDir, "Node", "main.mjs"), "// edited after the earlier run\n");
    const jetOnly = await stageEntry(entryDir, entry, path.join(root, "jet-only"), jetBin, 1, true, null, new Set(["jet"]));
    const stale = mergeEarlierResult(jetOnly, earlier, { run_id: "earlier-run" });
    assert.equal(stale.rows.node.status, "unavailable");
    assert.equal(stale.rows.node.carried_from, undefined);
    assert.match(stale.rows.node.reason, /not carried: the node program changed since the merged run earlier-run/);
    assert.equal(stale.status, "broken");

    const missing = mergeEarlierResult(jetOnly, null, { run_id: "earlier-run" });
    assert.match(missing.rows.node.reason, /the merged run earlier-run has no languages-stale-fixture entry/);
  });
});

test("the bun standings row runs the entry's node program under bun", stagedEntryTestOptions, async () => {
  await withScratch("bun-row", async (root) => {
    const { entryDir, jetBin, entry } = await writeNodePeerEntry(root, "bun-row-fixture", "ok\n");
    // The program answers only under bun, so a pass proves bun ran it.
    await fs.writeFile(path.join(entryDir, "Node", "main.mjs"), "process.stdout.write(typeof Bun === 'undefined' ? 'node\\n' : 'ok\\n');\n");
    const result = await stageEntry(entryDir, { ...entry, languages: ["jet"] }, path.join(root, "run"), jetBin, 1, true, { peers: ["bun"], ceiling: null });
    const bun = result.standings_rows.bun;
    assert.equal(bun.status, "ok", bun.reason);
    assert.deepEqual(bun.command, ["bun", "main.mjs"]);
    assert.equal(bun.provenance.source, "Node/main.mjs");
    assert.equal(bun.provenance.base_language, "bun");
  });
});
