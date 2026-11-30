#!/usr/bin/env node
// The String pair bench: the same String cells written in Jet (Jet/), Rust
// (Rust/), C++ (Cpp/) and Swift (Swift/), each arm built optimized into a
// scratch directory, run once per cell to check that every arm prints the
// same checksum, then run --samples times per cell with the arms in a
// rotating order. Each run's wall time is measured around the process and
// its peak resident memory is the VmHWM that Tools/Perf/Scriptbench/vmhwm.c
// reads at its exit. The report gives each arm's median wall time and median
// peak per cell, and Jet's ratio to each peer (below 1.00: Jet is ahead).
//
//   node Tools/Perf/StringPair/run.mjs --jet <jet> --out <scratch>
//       [--samples 7] [--cells short,prepend] [--require-win]
//
// The peers' compilers are `rustc`, `g++` and `swiftc` from PATH, or the
// RUSTC, CXX and SWIFTC variables; the C compiler for vmhwm is `cc` or CC.
// Their versions head the report. --require-win exits 1 unless Jet is ahead
// of every peer on both wall time and peak in every cell.
import { execFileSync, spawnSync } from "node:child_process";
import { mkdirSync, readFileSync, cpSync, existsSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));
const CELLS = ["short", "append_snapshots", "prepend", "parse_keep_short", "parse_keep_long", "unicode", "c_call"];

function options(argv) {
    const out = { jet: "", out: "", samples: 7, cells: CELLS, requireWin: false };
    for (let at = 0; at < argv.length; at++) {
        const word = argv[at];
        if (word === "--jet") out.jet = resolve(argv[++at]);
        else if (word === "--out") out.out = resolve(argv[++at]);
        else if (word === "--samples") out.samples = Number(argv[++at]);
        else if (word === "--cells") out.cells = argv[++at].split(",");
        else if (word === "--require-win") out.requireWin = true;
        else throw new Error(`unknown option ${word}`);
    }
    if (!out.jet || !out.out || !(out.samples > 0)) throw new Error("usage: run.mjs --jet <jet> --out <scratch> [--samples N] [--cells a,b] [--require-win]");
    for (const cell of out.cells) if (!CELLS.includes(cell)) throw new Error(`unknown cell ${cell}`);
    return out;
}

function version(tool, args) {
    const run = spawnSync(tool, args, { encoding: "utf8" });
    return `${run.stdout}${run.stderr}`.trim().split("\n")[0];
}

function build(opts) {
    mkdirSync(opts.out, { recursive: true });
    const rustc = process.env.RUSTC || "rustc";
    const cxx = process.env.CXX || "g++";
    const swiftc = process.env.SWIFTC || "swiftc";
    const cc = process.env.CC || "cc";
    const vmhwm = join(opts.out, "vmhwm");
    execFileSync(cc, ["-O2", "-o", vmhwm, join(HERE, "..", "Scriptbench", "vmhwm.c")], { stdio: "inherit" });
    const arms = {};
    arms.rust = join(opts.out, "rust");
    execFileSync(rustc, ["-C", "opt-level=3", "--edition", "2021", "-o", arms.rust, join(HERE, "Rust", "main.rs")], { stdio: "inherit" });
    arms.cpp = join(opts.out, "cpp");
    execFileSync(cxx, ["-O2", "-std=c++17", "-o", arms.cpp, join(HERE, "Cpp", "main.cpp")], { stdio: "inherit" });
    arms.swift = join(opts.out, "swift");
    // The program uses neither Concurrency nor string processing, so it
    // links neither (nor their libdispatch).
    execFileSync(swiftc, ["-O", "-Xfrontend", "-disable-implicit-concurrency-module-import", "-Xfrontend", "-disable-implicit-string-processing-module-import", "-o", arms.swift, join(HERE, "Swift", "main.swift")], { stdio: "inherit" });
    const jetDir = join(opts.out, "jet-arm");
    cpSync(join(HERE, "Jet"), jetDir, { recursive: true });
    execFileSync(opts.jet, ["build", "-O2", "run.jet"], { cwd: jetDir, stdio: "inherit" });
    arms.jet = join(jetDir, ".jet", "build", "run");
    if (!existsSync(arms.jet)) throw new Error(`the Jet build left no ${arms.jet}`);
    const versions = {
        jet: version(opts.jet, ["--version"]),
        rust: version(rustc, ["--version"]),
        cpp: version(cxx, ["--version"]),
        swift: version(swiftc, ["--version"]),
    };
    return { arms, vmhwm, versions };
}

function once(vmhwm, report, binary, cell) {
    const start = process.hrtime.bigint();
    const run = spawnSync(vmhwm, [report, binary, cell], { encoding: "utf8" });
    const wall = Number(process.hrtime.bigint() - start) / 1e6;
    if (run.status !== 0) throw new Error(`${binary} ${cell} exited ${run.status}: ${run.stderr}`);
    const peak = Number(readFileSync(report, "utf8").trim().split(/\s+/)[1]);
    return { out: run.stdout.trim(), wall, peak };
}

function median(values) {
    const sorted = [...values].sort((a, b) => a - b);
    return sorted[Math.floor(sorted.length / 2)];
}

function main() {
    const opts = options(process.argv.slice(2));
    const { arms, vmhwm, versions } = build(opts);
    const names = Object.keys(arms);
    const report = join(opts.out, "vmhwm.report");
    const rows = [];
    let lost = false;
    for (const cell of opts.cells) {
        const expected = once(vmhwm, report, arms.rust, cell).out;
        for (const name of names) {
            const got = once(vmhwm, report, arms[name], cell).out;
            if (got !== expected) throw new Error(`${name} ${cell} printed ${got}, rust ${expected}`);
        }
        const walls = Object.fromEntries(names.map((name) => [name, []]));
        const peaks = Object.fromEntries(names.map((name) => [name, []]));
        for (let sample = 0; sample < opts.samples; sample++) {
            for (let k = 0; k < names.length; k++) {
                const name = names[(sample + k) % names.length];
                const run = once(vmhwm, report, arms[name], cell);
                walls[name].push(run.wall);
                peaks[name].push(run.peak);
            }
        }
        const row = { cell, checksum: expected, wall_ms: {}, peak_kib: {}, jet_ratio: {} };
        for (const name of names) {
            row.wall_ms[name] = Number(median(walls[name]).toFixed(1));
            row.peak_kib[name] = median(peaks[name]);
        }
        for (const name of names) {
            if (name === "jet") continue;
            const wall = row.wall_ms.jet / row.wall_ms[name];
            const peak = row.peak_kib.jet / row.peak_kib[name];
            row.jet_ratio[name] = { wall: Number(wall.toFixed(2)), peak: Number(peak.toFixed(2)) };
            if (wall >= 1 || peak >= 1) lost = true;
        }
        rows.push(row);
    }
    console.log(JSON.stringify({ samples: opts.samples, versions, cells: rows }, null, 2));
    if (opts.requireWin && lost) process.exit(1);
}

main();
