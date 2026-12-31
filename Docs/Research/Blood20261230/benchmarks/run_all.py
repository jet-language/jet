#!/usr/bin/env python3
"""Immutable paired benchmark & capability probe runner: Blood 0.0.28 vs Jet a0.0.47."""
import hashlib
import json
import os
import platform
import resource
import shutil
import statistics
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path("/home/nate/.local/state/jet/scratch/mine/blood-2026-12-30/benchmarks-v2")
SRC = ROOT / "src"
BIN = ROOT / "bin"
PROBES = ROOT / "probes"
STRIP = "/nix/store/26kvamnlllxl1005qcwpjjgvx7fg45bz-llvm-binutils-21.1.8/bin/strip"
OBJDUMP = "/nix/store/26kvamnlllxl1005qcwpjjgvx7fg45bz-llvm-binutils-21.1.8/bin/llvm-objdump"

def sha256_file(p: Path) -> str:
    h = hashlib.sha256()
    with p.open("rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()

def write_text(p: Path, content: str):
    p.parent.mkdir(parents=True, exist_ok=True)
    p.write_text(content, encoding="utf-8")

def run_measured(cmd, cwd=None, env=None, nice=True):
    """Run command, return dict with exit_code, stdout, stderr, wall_ns, max_rss_kib."""
    full_cmd = (["nice", "-n", "15", "ionice", "-c", "3"] + cmd) if nice else cmd
    t0 = time.perf_counter_ns()
    proc = subprocess.Popen(
        full_cmd,
        cwd=str(cwd) if cwd else None,
        env=env,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )
    out_chunks = []
    err_chunks = []
    # Read pipes while process runs, then wait4 for exact child rusage
    # Simpler and deadlock-free: redirect to temp files? Even cleaner: use communicate?
    # Wait: Popen.communicate() calls wait() internally, which loses wait4() rusage!
    # So write stdout/stderr to temporary files and call os.wait4(proc.pid, 0)!
    proc.kill()
    proc.wait()
    raise RuntimeError("unused")

def exec_wait4(cmd, cwd=None, env=None, nice=True):
    """Run subprocess capturing stdout/stderr and exact per-child kernel ru_maxrss via os.wait4."""
    full_cmd = (["nice", "-n", "15", "ionice", "-c", "3"] + cmd) if nice else cmd
    import tempfile
    with tempfile.TemporaryFile() as fout, tempfile.TemporaryFile() as ferr:
        t0 = time.perf_counter_ns()
        proc = subprocess.Popen(
            full_cmd,
            cwd=str(cwd) if cwd else None,
            env=env,
            stdout=fout,
            stderr=ferr,
        )
        _, status, rusage = os.wait4(proc.pid, 0)
        t1 = time.perf_counter_ns()
        if os.WIFEXITED(status):
            rc = os.WEXITSTATUS(status)
        elif os.WIFSIGNALED(status):
            rc = -os.WTERMSIG(status)
        else:
            rc = -1
        fout.seek(0)
        ferr.seek(0)
        stdout = fout.read().decode("utf-8", errors="replace")
        stderr = ferr.read().decode("utf-8", errors="replace")
    return {
        "cmd": cmd,
        "exit_code": rc,
        "wall_ns": t1 - t0,
        "max_rss_kib": int(rusage.ru_maxrss),
        "stdout": stdout.strip(),
        "stderr": stderr.strip(),
    }

def parse_kv(line: str) -> dict:
    res = {}
    for tok in line.strip().split():
        if "=" in tok:
            k, v = tok.split("=", 1)
            try:
                res[k] = int(v)
            except ValueError:
                res[k] = v
    return res

def stats_summary(vals):
    s = sorted(vals)
    return {
        "n": len(s),
        "median": statistics.median(s),
        "min": s[0],
        "max": s[-1],
        "raw": vals,
    }

def make_blood_pkg(name: str, main_src: str, extra_caps="") -> Path:
    d = SRC / name
    caps = f"    caps: [{extra_caps}]\n" if extra_caps else "    caps: [.Stdio, .Clock]\n"
    write_text(d / "package.blood", f'Package {{\n    name: "{name}"\n    entry: "main.blood"\n{caps}}}\n')
    write_text(d / "main.blood", main_src)
    return d

def make_jet_pkg(name: str, main_src: str) -> Path:
    d = SRC / name
    write_text(d / "main.jet", main_src)
    return d

def main():
    if ROOT.exists():
        for sub in (SRC, BIN, PROBES):
            if sub.exists():
                shutil.rmtree(sub)
    SRC.mkdir(parents=True, exist_ok=True)
    BIN.mkdir(parents=True, exist_ok=True)
    PROBES.mkdir(parents=True, exist_ok=True)

    meta = {
        "timestamp_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        "hostname": platform.node(),
        "kernel": platform.release(),
        "machine": platform.machine(),
        "cpu_count": os.cpu_count(),
        "loadavg_start": os.getloadavg(),
        "blood_version": exec_wait4(["blood", "--version"], nice=False)["stdout"],
        "jet_version": exec_wait4(["jet", "--version"], nice=False)["stdout"],
        "blood_bin": shutil.which("blood"),
        "jet_bin": shutil.which("jet"),
    }
    lscpu = exec_wait4(["lscpu"], nice=False)["stdout"]
    for line in lscpu.splitlines():
        if line.startswith("Model name:"):
            meta["cpu_model"] = line.split(":", 1)[1].strip()
        if line.startswith("Flags:"):
            flags = set(line.split(":", 1)[1].split())
            meta["isa_flags"] = sorted(flags & {"sse4_2", "avx", "avx2", "avx512f", "avx512bw", "sha_ni", "aes", "bmi2", "popcnt"})

    # ------------------------------------------------------------------
    # 1. Immutable source definitions
    # ------------------------------------------------------------------
    BLOOD_SIEVE = """namespace blood_sieve

pub fn main() needs { std.sys.Stdio, std.sys.Clock } {
    let n: u64 = 10_000_000
    let t0 = std.sys.Clock.now()
    let is_prime: Vec<u8> = Vec.with_capacity<u8>(n + 1)
    let i: u64 = 0
    while i <= n {
        is_prime.push(1u8)
        i += 1
    }
    let t1 = std.sys.Clock.now()
    is_prime[0] = 0u8
    is_prime[1] = 0u8
    let p: u64 = 2
    while p * p <= n {
        if is_prime[p] == 1u8 {
            let m = p * p
            while m <= n {
                is_prime[m] = 0u8
                m += p
            }
        }
        p += 1
    }
    let t2 = std.sys.Clock.now()
    let count: u64 = 0
    let h: u64 = 14695981039346656037u64
    let k: u64 = 2
    while k <= n {
        if is_prime[k] == 1u8 {
            count += 1
            h = (h ^ k).wrapping_mul(1099511628211u64)
        }
        k += 1
    }
    let t3 = std.sys.Clock.now()
    let _ = try std.sys.Stdio.write_out("primes=${count} digest=${h} alloc_ns=${t1 - t0} mark_ns=${t2 - t1} count_ns=${t3 - t2} inner_ns=${t3 - t0}\n")
}
"""

    JET_SIEVE_TMPL = """use core.time

run: fn() {{
    n: 10000000
    w0: time.start()
    ^is_prime: [U8]{{}}
    {reserve_line}
    ^i: 0
    loop i <= n {{
        is_prime.push(U8{{1}})
        i += 1
    }}
    t_alloc: time.elapsed(w0).ns
    w1: time.start()
    is_prime[0] = U8{{0}}
    is_prime[1] = U8{{0}}
    ^p: 2
    loop p * p <= n {{
        if is_prime[p] == U8{{1}} {{
            ^m: p * p
            loop m <= n {{
                is_prime[m] = U8{{0}}
                m += p
            }}
        }}
        p += 1
    }}
    t_mark: time.elapsed(w1).ns
    w2: time.start()
    ^count: 0
    ^h: U64{{14695981039346656037}}
    ^k: 2
    loop k <= n {{
        if is_prime[k] == U8{{1}} {{
            count += 1
            h = wrapping((h ~ U64{{k}}) * U64{{1099511628211}})
        }}
        k += 1
    }}
    t_count: time.elapsed(w2).ns
    t_inner: time.elapsed(w0).ns
    print("primes={{count}} digest={{h}} alloc_ns={{t_alloc}} mark_ns={{t_mark}} count_ns={{t_count}} inner_ns={{t_inner}}")
}}
"""

    def blood_scan_src(pkg_name: str, mode: str, repeats: int) -> str:
        if mode == "scalar":
            fn_body = """fn count_byte(data: [u8], b: u8) -> u64 {
    let n = data.len()
    let i: u64 = 0
    let c: u64 = 0
    while i < n {
        if data[i] == b { c += 1 }
        i += 1
    }
    c
}"""
        else:
            fn_body = """fn count_byte(data: [u8], b: u8) -> u64 {
    let needle = std.simd.u8x32.splat(b)
    let n = data.len()
    let pos: u64 = 0
    let c: u64 = 0
    while pos + 32 <= n {
        let blk = std.simd.u8x32.load(data, pos)
        let mask = (blk == needle).bitmask()
        c += std.u32.popcount(mask).to_u64()
        pos += 32
    }
    while pos < n {
        if data[pos] == b { c += 1 }
        pos += 1
    }
    c
}"""
        return f"""namespace {pkg_name}

{fn_body}

pub fn main() needs {{ std.sys.Stdio, std.sys.Clock }} {{
    let n: u64 = 50_000_000
    let t0 = std.sys.Clock.now()
    let buf: Vec<u8> = Vec.with_capacity<u8>(n)
    let i: u64 = 0
    while i < n {{
        buf.push(((i.wrapping_mul(131u64).wrapping_add(17u64)) & 255u64).to_u8())
        i += 1
    }}
    let t1 = std.sys.Clock.now()
    let total: u64 = 0
    let r: u64 = 0
    let reps: u64 = {repeats}u64
    while r < reps {{
        let needle: u8 = (122u64 + (r & 3u64)).to_u8()
        total += count_byte(buf.view_of(), needle)
        r += 1
    }}
    let t2 = std.sys.Clock.now()
    let _ = try std.sys.Stdio.write_out("count=${{total}} repeats=${{reps}} make_ns=${{t1 - t0}} scan_ns=${{t2 - t1}} inner_ns=${{t2 - t0}}\n")
}}
"""

    def jet_scan_src(reserve: bool, repeats: int) -> str:
        res_line = "buf.try_reserve(n) !! ()" if reserve else ""
        return f"""use core.time

count_byte: fn(data: [U8], b: U8) -> Int {{
    n: data.len()
    ^i: 0
    ^c: 0
    loop i < n {{
        if data[i] == b {{ c += 1 }}
        i += 1
    }}
    c
}}

run: fn() {{
    n: 50000000
    w0: time.start()
    ^buf: [U8]{{}}
    {res_line}
    ^i: 0
    loop i < n {{
        buf.push(U8{{(i * 131 + 17) & 255}})
        i += 1
    }}
    t_make: time.elapsed(w0).ns
    w1: time.start()
    ^total: 0
    ^r: 0
    reps: {repeats}
    loop r < reps {{
        needle: U8{{122 + (r & 3)}}
        total += count_byte(buf, needle)
        r += 1
    }}
    t_scan: time.elapsed(w1).ns
    t_inner: time.elapsed(w0).ns
    print("count={{total}} repeats={{reps}} make_ns={{t_make}} scan_ns={{t_scan}} inner_ns={{t_inner}}")
}}
"""

    BLOOD_HELLO = """namespace blood_hello

pub fn main() needs { std.sys.Stdio } {
    let _ = try std.sys.Stdio.write_out("hello\n")
}
"""
    JET_HELLO = """run: fn() {
    print("hello")
}
"""

    make_blood_pkg("blood_sieve", BLOOD_SIEVE)
    make_jet_pkg("jet_sieve_reserve", JET_SIEVE_TMPL.format(reserve_line="is_prime.try_reserve(n + 1) !! ()"))
    make_jet_pkg("jet_sieve_grow", JET_SIEVE_TMPL.format(reserve_line=""))

    make_blood_pkg("blood_scan_scalar_1x", blood_scan_src("blood_scan_scalar_1x", "scalar", 1))
    make_blood_pkg("blood_scan_scalar_20x", blood_scan_src("blood_scan_scalar_20x", "scalar", 20))
    make_blood_pkg("blood_scan_simd_1x", blood_scan_src("blood_scan_simd_1x", "simd", 1))
    make_blood_pkg("blood_scan_simd_20x", blood_scan_src("blood_scan_simd_20x", "simd", 20))
    make_jet_pkg("jet_scan_reserve_1x", jet_scan_src(True, 1))
    make_jet_pkg("jet_scan_reserve_20x", jet_scan_src(True, 20))
    make_jet_pkg("jet_scan_grow_1x", jet_scan_src(False, 1))
    make_jet_pkg("jet_scan_grow_20x", jet_scan_src(False, 20))

    make_blood_pkg("blood_hello", BLOOD_HELLO, extra_caps=".Stdio")
    make_jet_pkg("jet_hello", JET_HELLO)

    # ------------------------------------------------------------------
    # 2. Build all binaries and record exact build wall time, size & hashes
    # ------------------------------------------------------------------
    builds = {}

    def build_blood(name: str, profile: str = "release"):
        d = SRC / name
        flags = ["--release"] if profile == "release" else ["--dev"]
        key = f"{name}_{profile}"
        res = exec_wait4(["blood", "build"] + flags, cwd=d)
        if res["exit_code"] != 0:
            raise RuntimeError(f"Blood build failed for {key}: {res['stderr']}\n{res['stdout']}")
        # Find built binary
        bpath = None
        for cand in [d / "target" / profile / name, d / "build" / name, d / name]:
            if cand.exists() and cand.is_file():
                bpath = cand
                break
        if bpath is None:
            # Parse from stdout or search
            for p in d.rglob(name):
                if p.is_file() and os.access(p, os.X_OK):
                    bpath = p
                    break
        if bpath is None:
            # Check stdout for path
            for tok in (res["stdout"] + "\n" + res["stderr"]).split():
                p = (d / tok) if not tok.startswith("/") else Path(tok)
                if p.exists() and p.is_file() and os.access(p, os.X_OK):
                    bpath = p
                    break
        if bpath is None:
            raise RuntimeError(f"Could not locate Blood binary for {key}; stdout={res['stdout']} stderr={res['stderr']}")
        dst = BIN / key
        shutil.copy2(bpath, dst)
        # Check companion .so in same dir if --dev
        companions = {}
        for sib in bpath.parent.glob("*.so*"):
            companions[sib.name] = sib.stat().st_size
        builds[key] = {
            "source_file": str(d / "main.blood"),
            "source_sha256": sha256_file(d / "main.blood"),
            "binary": str(dst),
            "binary_sha256": sha256_file(dst),
            "binary_bytes": dst.stat().st_size,
            "companions": companions,
            "build_wall_ns": res["wall_ns"],
            "build_max_rss_kib": res["max_rss_kib"],
            "cmd": res["cmd"],
        }
        return dst

    def build_jet(name: str, profile: str = "release"):
        d = SRC / name
        key = f"{name}_{profile}"
        flags = ["--release"] if profile == "release" else ["--profile", profile]
        res = exec_wait4(["jet", "build"] + flags + ["main.jet"], cwd=d)
        if res["exit_code"] != 0:
            raise RuntimeError(f"Jet build failed for {key}: {res['stderr']}\n{res['stdout']}")
        bpath = d / ".jet" / "build" / "main"
        if not bpath.exists():
            raise RuntimeError(f"Missing Jet binary {bpath}")
        dst = BIN / key
        shutil.copy2(bpath, dst)
        stripped = BIN / f"{key}.stripped"
        sres = exec_wait4([STRIP, "-o", str(stripped), str(dst)], nice=False)
        stripped_bytes = stripped.stat().st_size if sres["exit_code"] == 0 and stripped.exists() else None
        builds[key] = {
            "source_file": str(d / "main.jet"),
            "source_sha256": sha256_file(d / "main.jet"),
            "binary": str(dst),
            "binary_sha256": sha256_file(dst),
            "binary_bytes": dst.stat().st_size,
            "stripped_bytes": stripped_bytes,
            "build_wall_ns": res["wall_ns"],
            "build_max_rss_kib": res["max_rss_kib"],
            "cmd": res["cmd"],
        }
        return dst

    print("Building binaries...", flush=True)
    b_sieve = build_blood("blood_sieve", "release")
    j_sieve_res = build_jet("jet_sieve_reserve", "release")
    j_sieve_grow = build_jet("jet_sieve_grow", "release")

    b_sc1 = build_blood("blood_scan_scalar_1x", "release")
    b_sc20 = build_blood("blood_scan_scalar_20x", "release")
    b_sm1 = build_blood("blood_scan_simd_1x", "release")
    b_sm20 = build_blood("blood_scan_simd_20x", "release")
    j_sr1 = build_jet("jet_scan_reserve_1x", "release")
    j_sr20 = build_jet("jet_scan_reserve_20x", "release")
    j_sg1 = build_jet("jet_scan_grow_1x", "release")
    j_sg20 = build_jet("jet_scan_grow_20x", "release")

    build_blood("blood_hello", "release")
    build_blood("blood_hello", "dev")
    build_jet("jet_hello", "release")
    build_jet("jet_hello", "debug")

    # ------------------------------------------------------------------
    # 3. Run ABBA interleaved paired benchmarks (7 trials each)
    # ------------------------------------------------------------------
    def run_group(entries, trials=7):
        """entries: list of (name, binary_path). Interleaves forward & reverse (ABBA) across trials."""
        records = {name: [] for name, _ in entries}
        # 1 warm-up per binary
        for name, bp in entries:
            r = exec_wait4([str(bp)])
            if r["exit_code"] != 0:
                raise RuntimeError(f"Warmup failed {name}: {r}")
        for t in range(trials):
            order = entries if (t % 2 == 0) else list(reversed(entries))
            for name, bp in order:
                r = exec_wait4([str(bp)])
                if r["exit_code"] != 0:
                    raise RuntimeError(f"Run failed {name}: {r}")
                kv = parse_kv(r["stdout"])
                records[name].append({
                    "trial": t,
                    "wall_ns": r["wall_ns"],
                    "max_rss_kib": r["max_rss_kib"],
                    "stdout": r["stdout"],
                    "kv": kv,
                })
        summary = {}
        for name, rows in records.items():
            summary[name] = {
                "sample_stdout": rows[0]["stdout"],
                "wall_ns": stats_summary([x["wall_ns"] for x in rows]),
                "max_rss_kib": stats_summary([x["max_rss_kib"] for x in rows]),
                "kv_medians": {
                    k: statistics.median([x["kv"][k] for x in rows])
                    for k in rows[0]["kv"]
                    if isinstance(rows[0]["kv"][k], int)
                },
                "raw_trials": rows,
            }
        return summary

    print("Running Sieve 10M ABBA (7 trials)...", flush=True)
    sieve_res = run_group([
        ("blood_sieve_release", b_sieve),
        ("jet_sieve_reserve_release", j_sieve_res),
        ("jet_sieve_grow_release", j_sieve_grow),
    ], trials=7)

    # Verify exact Sieve oracle parity
    sieve_oracles = {k: (v["raw_trials"][0]["kv"]["primes"], v["raw_trials"][0]["kv"]["digest"]) for k, v in sieve_res.items()}
    assert len(set(sieve_oracles.values())) == 1, f"Sieve oracle mismatch: {sieve_oracles}"
    assert list(sieve_oracles.values())[0][0] == 664579

    print("Running Scan 1x (50 MB) ABBA (7 trials)...", flush=True)
    scan_1x_res = run_group([
        ("blood_scan_scalar_1x", b_sc1),
        ("blood_scan_simd_1x", b_sm1),
        ("jet_scan_reserve_1x", j_sr1),
        ("jet_scan_grow_1x", j_sg1),
    ], trials=7)
    s1_counts = {k: v["raw_trials"][0]["kv"]["count"] for k, v in scan_1x_res.items()}
    assert len(set(s1_counts.values())) == 1, f"Scan 1x count mismatch: {s1_counts}"

    print("Running Scan 20x (1,000 MB) ABBA (7 trials)...", flush=True)
    scan_20x_res = run_group([
        ("blood_scan_scalar_20x", b_sc20),
        ("blood_scan_simd_20x", b_sm20),
        ("jet_scan_reserve_20x", j_sr20),
        ("jet_scan_grow_20x", j_sg20),
    ], trials=7)
    s20_counts = {k: v["raw_trials"][0]["kv"]["count"] for k, v in scan_20x_res.items()}
    assert len(set(s20_counts.values())) == 1, f"Scan 20x count mismatch: {s20_counts}"

    # ------------------------------------------------------------------
    # 4. Disassembly check of count_byte in blood_scan_simd_20x & jet_scan_reserve_20x
    # ------------------------------------------------------------------
    def disasm_fn(bin_path: Path, pattern: str):
        r = exec_wait4([OBJDUMP, "-d", "--no-show-raw-insn", str(bin_path)], nice=False)
        lines = r["stdout"].splitlines()
        out = []
        capturing = False
        for ln in lines:
            if "<" in ln and ln.endswith(">:"):
                capturing = pattern in ln
                if capturing:
                    out.append(ln)
            elif capturing:
                if ln.strip() == "":
                    capturing = False
                elif len(out) < 80:
                    out.append(ln)
        return out

    disasm = {
        "blood_scan_simd_count_byte": disasm_fn(b_sm20, "count_byte"),
        "jet_scan_reserve_count_byte": disasm_fn(j_sr20, "count_byte"),
    }

    # ------------------------------------------------------------------
    # 5. Warm 1-line body edit check (7 alternating edits)
    # ------------------------------------------------------------------
    print("Running 1-line edit check (7 edits)...", flush=True)
    eb = SRC / "edit_blood"
    ej = SRC / "edit_jet"
    write_text(eb / "package.blood", 'Package {\n    name: "edit_blood"\n    entry: "main.blood"\n    caps: [.Stdio]\n}\n')
    def eb_src(v):
        return f"""namespace edit_blood
fn price(q: u64) -> u64 {{ if q >= 10 {{ {v}u64 }} else {{ 25u64 }} }}
fn subtotal(q: u64) -> u64 {{ price(q) * q }}
fn with_tax(q: u64) -> u64 {{ subtotal(q) * 108 / 100 }}
fn shipping(q: u64) -> u64 {{ if subtotal(q) >= 50 {{ 0 }} else {{ 8 }} }}
pub fn main() needs {{ std.sys.Stdio }} {{
    let _ = try std.sys.Stdio.write_out("${{with_tax(12) + shipping(12)}}\n")
}}
"""
    def ej_src(v):
        return f"""price: fn(q: Int) -> Int {{ if q >= 10 {{ {v} }} else {{ 25 }} }}
subtotal: fn(q: Int) -> Int {{ price(q) * q }}
with_tax: fn(q: Int) -> Int {{ subtotal(q) * 108 /% 100 }}
shipping: fn(q: Int) -> Int {{ if subtotal(q) >= 50 {{ 0 }} else {{ 8 }} }}
run: fn() {{
    print(with_tax(12) + shipping(12))
}}
"""
    edit_blood_runs = []
    edit_jet_runs = []
    for i in range(8):  # 0 = cold initial, 1..7 = warm 1-line body edits
        val = 18 + (i % 5)
        write_text(eb / "main.blood", eb_src(val))
        write_text(ej / "main.jet", ej_src(val))
        rb = exec_wait4(["blood", "check"], cwd=eb)
        rj = exec_wait4(["jet", "check", "main.jet"], cwd=ej)
        assert rb["exit_code"] == 0, f"blood edit check failed: {rb}"
        assert rj["exit_code"] == 0, f"jet edit check failed: {rj}"
        edit_blood_runs.append({"step": i, "wall_ns": rb["wall_ns"], "max_rss_kib": rb["max_rss_kib"]})
        edit_jet_runs.append({"step": i, "wall_ns": rj["wall_ns"], "max_rss_kib": rj["max_rss_kib"]})

    edit_check = {
        "blood_cold_ns": edit_blood_runs[0]["wall_ns"],
        "blood_warm_ns": stats_summary([x["wall_ns"] for x in edit_blood_runs[1:]]),
        "jet_cold_ns": edit_jet_runs[0]["wall_ns"],
        "jet_warm_ns": stats_summary([x["wall_ns"] for x in edit_jet_runs[1:]]),
        "blood_runs": edit_blood_runs,
        "jet_runs": edit_jet_runs,
    }

    # ------------------------------------------------------------------
    # 6. Live Capability & Refusal Controls
    # ------------------------------------------------------------------
    print("Running capability & refusal probes...", flush=True)
    probes = {}

    # Jet returned view from two inputs (positive)
    p_view_ok = PROBES / "jet_view_from_two_ok.jet"
    write_text(p_view_ok, """longer: fn(left: [U8], right: [U8], width: Int) -> View<U8> from left | right {
    if left.len() >= right.len() { return left[0..<width] }
    right[0..<width]
}
run: fn() {
    a: [U8{1}, U8{2}, U8{3}, U8{4}, U8{5}]
    b: [U8{9}, U8{8}]
    v: longer(a, b, 2)
    print("len={v.len()} v0={v[0]} v1={v[1]}")
}
""")
    probes["jet_view_from_two_ok"] = exec_wait4(["jet", "run", str(p_view_ok)])

    # Jet returned view refusal control: mutating lender while returned view is still live
    p_view_mut = PROBES / "jet_view_mutate_refused.jet"
    write_text(p_view_mut, """longer: fn(left: [U8], right: [U8], width: Int) -> View<U8> from left | right {
    if left.len() >= right.len() { return left[0..<width] }
    right[0..<width]
}
run: fn() {
    ^a: [U8{1}, U8{2}, U8{3}, U8{4}, U8{5}]
    b: [U8{9}, U8{8}]
    v: longer(a, b, 2)
    a.push(U8{99})
    print("len={v.len()}")
}
""")
    probes["jet_view_mutate_refused"] = exec_wait4(["jet", "run", str(p_view_mut)])

    # Jet returned view refusal control: mutating lender AFTER last use (should succeed!)
    p_view_after = PROBES / "jet_view_mutate_after_last_use_ok.jet"
    write_text(p_view_after, """longer: fn(left: [U8], right: [U8], width: Int) -> View<U8> from left | right {
    if left.len() >= right.len() { return left[0..<width] }
    right[0..<width]
}
run: fn() {
    ^a: [U8{1}, U8{2}, U8{3}, U8{4}, U8{5}]
    b: [U8{9}, U8{8}]
    v: longer(a, b, 2)
    n: v.len()
    a.push(U8{99})
    print("n={n} new_len={a.len()}")
}
""")
    probes["jet_view_mutate_after_last_use_ok"] = exec_wait4(["jet", "run", str(p_view_after)])

    # Jet TakeReplaceGapRestore live check on a0.0.47
    gap_src = Path("/home/nate/Projects/Github/Jet/Examples/Memory/TakeReplaceGapRestore.jet")
    p_gap = PROBES / "jet_gap_restore.jet"
    shutil.copy2(gap_src, p_gap)
    probes["jet_gap_restore"] = exec_wait4(["jet", "run", str(p_gap)])

    # Blood pkg/verify live run: run model_tests.blood directly in Blood repo workspace
    blood_repo = Path("/home/nate/.local/state/jet/scratch/mine/blood-2026-12-30/source")
    probes["blood_verify_model_tests"] = exec_wait4(
        ["blood", "test", "pkg/verify/model_tests.blood"],
        cwd=blood_repo,
    )

    # Blood live Airlock model check (standalone package referencing blood_repo/pkg/verify via path? Or in-repo? No, don't touch source/!)
    # Instead, let's check if Blood supports path dep to pkg/verify or run a standalone test with local airlock BFS
    # Actually let's test Blood's own site/app/ex_verify or pkg/verify/conc_models_tests.blood!
    probes["blood_verify_conc_models"] = exec_wait4(
        ["blood", "test", "pkg/verify/conc_models_tests.blood"],
        cwd=blood_repo,
    )

    # Blood closure storage refusal control (Rule 15)
    b_clos = make_blood_pkg("blood_closure_refused", """namespace blood_closure_refused
pub fn main() needs { std.sys.Stdio } {
    let base: u64 = 10
    let f: fn(u64) -> u64 = { x => x + base }
    let _ = try std.sys.Stdio.write_out("${f(5)}\n")
}
""", extra_caps=".Stdio")
    probes["blood_closure_storage_refused"] = exec_wait4(["blood", "check"], cwd=b_clos)

    # Blood save_note live test with MemFs + SimDisk EIO fault injection
    b_eff = make_blood_pkg("blood_effects_simdisk", """namespace blood_effects_simdisk

fn save_note(path: str, body: [u8]) -> u64 needs { std.sys.Fs, std.sys.Clock } fails { std.sys.IoError } {
    let ts = std.sys.Clock.now()
    std.sys.Fs.write_atomic(path, body)?
    ts
}

test "save a note in memory" {
    provide { std.sys.MemFs, std.sys.Clock.Fixed } {
        assert save_note("/a.txt", b"hi")? == 0
    }
}

test "failed second write keeps original note" {
    provide { std.sim.SimDisk, std.sys.SimFs, std.sys.Clock.Fixed } {
        std.sys.Fs.write("/note", b"first")?
        std.sim.Disk.faults(.{ eio_at: 2, space: 0 })
        let saved = try save_note("/note", b"second")
        assert saved is .Err
        assert std.sys.Fs.read_text("/note")? == "first"
    }
}

pub fn main() {}
""", extra_caps=".Stdio")
    probes["blood_effects_simdisk"] = exec_wait4(["blood", "test"], cwd=b_eff)

    meta["loadavg_end"] = os.getloadavg()
    result = {
        "meta": meta,
        "builds": builds,
        "sieve_10m": sieve_res,
        "scan_50mb_1x": scan_1x_res,
        "scan_50mb_20x": scan_20x_res,
        "disasm": disasm,
        "edit_check": edit_check,
        "probes": probes,
    }
    out_path = ROOT / "results.json"
    out_path.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(f"DONE! Wrote {out_path}", flush=True)

    # Print crisp human summary
    print("\n=== SUMMARY ===")
    for k, b in builds.items():
        print(f"BUILD {k:26s}: {b['build_wall_ns']/1e6:7.1f} ms | size={b['binary_bytes']:,} B | stripped={b.get('stripped_bytes')} | companions={b.get('companions')}")
    print("\n--- SIEVE 10M (median of 7 ABBA runs) ---")
    for k, v in sieve_res.items():
        kv = v["kv_medians"]
        print(f"  {k:24s}: wall={v['wall_ns']['median']/1e6:6.2f} ms | inner={kv['inner_ns']/1e6:6.2f} ms (alloc={kv['alloc_ns']/1e6:5.2f} mark={kv['mark_ns']/1e6:5.2f} count={kv['count_ns']/1e6:5.2f}) | rss={v['max_rss_kib']['median']:.0f} KiB")
    print("\n--- SCAN 50MB 1x (median of 7 ABBA runs) ---")
    for k, v in scan_1x_res.items():
        kv = v["kv_medians"]
        print(f"  {k:24s}: wall={v['wall_ns']['median']/1e6:6.2f} ms | make={kv['make_ns']/1e6:6.2f} ms | scan={kv['scan_ns']/1e6:6.2f} ms | rss={v['max_rss_kib']['median']:.0f} KiB")
    print("\n--- SCAN 50MB 20x = 1 GB (median of 7 ABBA runs) ---")
    for k, v in scan_20x_res.items():
        kv = v["kv_medians"]
        print(f"  {k:24s}: wall={v['wall_ns']['median']/1e6:6.2f} ms | make={kv['make_ns']/1e6:6.2f} ms | scan={kv['scan_ns']/1e6:6.2f} ms | rss={v['max_rss_kib']['median']:.0f} KiB")
    print("\n--- 1-LINE EDIT CHECK ---")
    print(f"  blood check: cold={edit_check['blood_cold_ns']/1e6:.1f} ms | warm median={edit_check['blood_warm_ns']['median']/1e6:.1f} ms")
    print(f"  jet check  : cold={edit_check['jet_cold_ns']/1e6:.1f} ms | warm median={edit_check['jet_warm_ns']['median']/1e6:.1f} ms")
    print("\n--- PROBES ---")
    for k, p in probes.items():
        first_line = (p["stdout"] or p["stderr"]).splitlines()[0] if (p["stdout"] or p["stderr"]) else ""
        print(f"  {k:34s}: exit={p['exit_code']} | {first_line[:110]}")

if __name__ == "__main__":
    main()
