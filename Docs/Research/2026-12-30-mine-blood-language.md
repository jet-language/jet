# Blood Language Competitive Analysis (v0.0.28 / `db436f54`)

> **Date:** 2026-12-30 · **Run ID:** `blood-2026-12-30` · **Author:** Gemini Neon  
> **Adversarial & Cooperative Review:** Astra 6.3 (`gpt-6.3-astra`, 8 blind recall rounds — Round 8 **PASS**, exit 0)  
> **Mode:** Report-only publication on `master` (existing Tower cards and ratified decisions cited read-only; zero Tower card or ballot writes created)

---

## 1. Plain-English Takeaways First

Blood is a direct peer to Jet: a no-garbage-collector, memory-safe systems and application language that avoids Rust-style lifetime annotations, uses typed effects, ships built-in verification and property testing, and targets native binaries plus WebAssembly. Because the two languages aim at the same space, beating Blood takes honest measurement, not slogans.

### From `blood-lang.org` (website capture `2026-12-30`, 13 slices, 3,265 words)
- **What hits hardest in daily work: edit-to-verdict latency.** Blood's homepage walks through editing one function body versus editing its signature and immediately knowing which callers recheck and which tests rerun. In our exploratory 7-edit fresh-process CLI timing on a tiny single-file package, `blood check` had a warm median of **18.37 ms** (44,172 KiB peak RSS) versus **141.12 ms** (343,372 KiB peak RSS) for `jet check` — a **7.68×** CLI gap on this tiny job. Keep these CLI numbers strictly separate from persistent editor or incremental-engine claims, and treat cutting Jet's edit-check wait and reporting exact affected tests (`#c0phknv8`, `#c0ozqnbt`, keeping `#c0wf4a3e` caches-off by default) as Priority 1.
- **Where Jet already matches or beats Blood's headline demos.** Live probes on `jet a0.0.47` (`b818104241`) proved three things immediately:
  1. Jet **already ships** exhaustive `Int(1..12)` range dispatch with no `else` arm (`quarter(13)` rejected at compile time; missing `12` rejected at compile time).
  2. Jet **already ships** lifetime-annotation-free returned views (`View<U8> from left | right`) that block mutation while viewed (`Jet.OwnerMovedWhileViewed`) and allow mutation right after the view's last use.
  3. From plain scalar byte-counting code, Jet O2 emitted runtime CPUID/XGETBV dispatch across SSE2, AVX2, and 4×-unrolled AVX-512 — beating Blood's explicit `u8x32` SIMD on the timed 20-pass 50 MB scan (**13.48 ms** vs **24.15 ms**) with lower peak RSS (**48,640 KiB** vs **50,320 KiB**). Yet Jet **lost whole-program wall time** (**74.27 ms** vs **56.34 ms**) because building the reserved 50 MB input buffer took **22.75 ms** longer (**51.11 ms** vs **28.36 ms**). Fast inner loops cannot win if input construction gives the gain back.

### From `anomalyco/blood` (12 core normative files at `db436f54ea41`, exact 8,208-file partition)
- **Strongest new library takeaway: honest, shortest-path model exploration.** Blood's pure-language `pkg/verify` lets one finite-state model produce the **shortest reproducible sequence** that breaks a rule, name the exact failed rule (`FailureId`), verify that every required branch was actually exercised (`ReachTracker`), and report honestly when a search finished versus hit a cap (`Proved`, `Bounded`, `Sampled`, `Violated`, `Unknown`). Jet already has history sampling, shrinking, and `DeterministicWorld` in `Core/Testing/Testing.jet`, so the best move is **one conditional library extension** (`draft:jet-core-testing-model-explorer`, unfiled here) that upgrades `Core/Testing` rather than inventing a parallel framework.
- **Compiler verification discipline.** Blood pairs a zero-SMT deterministic certificate verifier (`compiler/prove`, fail-closed `VerifiedUnit`, no `--no-prove` bypass) with a standalone cross-backend differential fuzzer (`tools/diff-fuzz`) that shrinks mismatches and checks incremental edit chains against fresh oracles. Both map directly onto Jet's existing `#c0dfa43h` (proof discharge) and `#c0lpm2b4` (verified optimizer pipeline + O0 differential).
- **Important reality checks behind Blood's marketing.** Reading the repo revealed four major limits that the homepage softens:
  1. `pkg/crypto/awslc` is **not zero-C** — it compiles two unaudited C shims (`crypto_shim.c`, `crypto_asym_shim.c`) against static AWS-LC and Argon2 archives, and both crypto and pure-Blood TLS 1.3 are explicitly pre-alpha and unaudited.
  2. Blood's `docs/guide/ownership.md` **Rule 13 forbids storing capturing closures** in locals or struct fields (`blood_closure_storage_refused`, exit 1); Jet stores read-only capturing closures today (`closure=15`, exit 0) and automatically restores moved-out borrowed gaps on unwind (`TakeReplaceGapRestore.jet`).
  3. `blood lsp` explicitly lacks **completion, rename, and find-references** (`editors/README.md:12`), giving Jet's `#c0mbiq9g` a clear opening once verified with cross-editor protocol tests.
  4. `std.Map` uses **unseeded, predictable hashes** by default (vulnerable to HashDoS on untrusted keys unless the caller remembers `std.SecureMap`), and `requires`/`ensures` are **runtime-only** checks (not static proofs).

---

## 2. Plain Verdict

- **Strongest useful lesson:** Make both developer loops **short and honest**. On the edit loop, cut single-edit check latency and show the exact rerun command and affected tests. On the verification loop, make a failing stateful test return the shortest reproducible sequence, the exact failed rule ID, and an explicit verdict (`Proved` / `Bounded` / `Sampled` / `Violated` / `Unknown`) so a capped run never looks like a proof.
- **Actual measured Jet deficits (exploratory, `jet a0.0.47` vs `blood 0.0.28`):**
  1. **Fresh-process single-edit check latency and memory:** `jet check` warm median **141.12 ms** (343,372 KiB RSS) vs `blood check` **18.37 ms** (44,172 KiB RSS) — **7.68×** slower and **7.77×** higher peak RSS on the tiny 1-line edit loop.
  2. **Whole-program buffer construction speed:** On 20-pass 50 MB byte scanning, Jet's reserved input build took **51.11 ms** vs Blood's **28.36 ms** (+22.75 ms), turning Jet's 1.79× scan win into a 17.93 ms whole-program loss (**74.27 ms** vs **56.34 ms**). On 10M Sieve, Jet's reserved whole-program wall time was **28.37 ms** vs Blood's **26.17 ms** (tied at 22,556 KiB RSS; ties fail Jet's strict `<1.00` peer floor), with fill +3.92 ms and mark +1.34 ms slower while Jet won the count+FNV-1a phase (**7.21 ms** vs **10.00 ms**).
  3. **Release binary size on `hello`:** Jet release **159,056 B** (no `NEEDED` dynamic libraries; stripped 158,928 B) vs Blood release **82,512 B** (dynamically linked against `libc.so.6`). Build speed on `hello` release favored Jet (**159.91 ms** vs **253.14 ms**), though build RSS was higher (**348,804 KiB** vs **129,480 KiB**).
  4. **Exact finite-state BFS exploration with predecessor shortest paths and 5-way verdicts:** Missing from `Core/Testing` today (conditional draft `draft:jet-core-testing-model-explorer`).
  5. **Narrow diagnostic & nominal-type polish:** `Jet.NonExhaustiveDispatch` on `Int(1..12)` suggests `else` instead of naming the missing interval (`12`), and `distinct Int(1..12)` rejects direct range patterns while `.raw()` widens back to unbounded `Int`.
- **Deliberately rejected or unproposed ideas (with reasons):**
  1. **Rejected — Unseeded predictable default hash maps (`BL-R02A`):** Blood's `std.Map` trades HashDoS resistance on untrusted keys for deterministic iteration and compile-time reuse. Jet should reject unseeded predictable defaults. *(Honest caveat: Jet's `Core/Collections/Map.jet:535` delegates to `Core/Mem/Mem.jet:1394`'s inline hash builtin; whether deployed Jet maps use a randomized per-process key is **unknown** here and must be checked directly rather than assumed.)*
  2. **Unproposed — Default persistent on-disk check/verdict caches:** Blood caches aggressively under `.blood/`, which also forces a security warning to delete untrusted `.blood/` directories. Jet's `#c0wf4a3e` keeps caches off by default and keeps opt-in caching clean and explicit.
  3. **Unproposed — External Docker/BINSEC constant-time toolchain dependency:** Blood's `tools/binsec` wraps an external Dockerized BINSEC solver (corroborated outside the 12-file partition). Adopting an external mandatory dependency would conflict with Jet invariant `I6`; constant-time assurance stays inside `#c0sttk1s` criterion 9.
  4. **Unproposed — No ballots filed:** Neither of the Round-1 draft ballots survived adversarial review. Exhaustive `Int(1..12)` range dispatch already ships in Jet, and whether silent normal-exit abandonment of pending handles deserves a static must-consume rule beyond Jet's `Close`, `States`, and unwind gap restoration remains an open design gap (not yet ballot-ready).

---

## 3. The Four Comparative Questions

### A. How Jet beats Blood categorically on a level playing field
1. **Self-hosted native backend with zero Clang/LLVM dependency.** Blood depends on Clang + `lld` (and `wasm-ld` for Wasm links) to emit native code. Jet compiles straight through its own self-hosted backend and already proved on `a0.0.47` that plain scalar byte counting emits CPUID/XGETBV-dispatched SSE2, AVX2, and 4×-unrolled AVX-512 — beating Blood's hand-written `u8x32` SIMD on the timed scan kernel (**13.48 ms** vs **24.15 ms**) while staying portable across CPUs without forcing `x86-64-v3` at build time.
2. **Richer safe ergonomics without lifetime annotations.** Both languages eliminate `<'a>` lifetime parameters on returned views. Jet goes further by allowing **stored read-only capturing closures** (refused by Blood Rule 13) and **automatic panic-safe restoration of moved-out borrowed gaps** (`TakeReplaceGapRestore.jet`).
3. **One pure-Jet stack over C shims.** Where Blood's production crypto path (`pkg/crypto/awslc`) relies on two unaudited C shims and 8 prebuilt C archives (plus `allow_ffi`), Jet's `#c03obxd3` and `#c0nsxbj2` target pure-Jet implementations matching C speed with zero C shims and unified `Secret` protection (`#c0sttk1s`).
4. **Full IDE depth.** Blood explicitly documents that `blood lsp` lacks completion, rename, and find-references (`editors/README.md:12`). Shipping fast, cancellation-safe completion, rename, and find-references across VS Code, Zed, and Neovim under `#c0mbiq9g` + `D-LSP-TEST-HOST1` (backed by real protocol tests) wins day-to-day editing.
5. **Beat Blood on the whole job, not just one loop.** Closing the 22.75 ms reserved-buffer build gap (`#c05y3url`/`#c0pwthed`), cutting single-edit `jet check` latency (`#c0phknv8`/`#c0ozqnbt`), and passing Jet's strict `<1.00` Gauntlet peer floor (`#c0lt36hf`) against Blood and Rust on real workloads turns structural advantages into undeniable wall-time and memory wins.

### B. What Jet deliberately avoids from Blood
- **Unseeded predictable default maps** (`std.Map` HashDoS footgun).
- **Hidden default disk caches** that create untrusted-cache security hazards (`SECURITY.md` warns users to delete untrusted `.blood/` folders).
- **Runtime-only contracts marketed close to verification** (`requires`/`ensures` in Blood are runtime assertions only; Jet's `#c0dfa43h` separates runtime checks from static proof discharge).
- **Closure storage restrictions** (Blood Rule 13 forces awkward call-site-only capturing closures).
- **Unaudited C shims under a "safe" banner** (`pkg/crypto/awslc` is zero-`std.Unsafe`, not zero-C, and bypasses mocked `std.sys.Random` via OS DRBG).

### C. AI-driven development comparison
- Blood puts an **agent quickstart tab** right in its homepage hero and serves a footer **`llms.txt`** — a smart first-contact habit, though our captured `llms.txt` (`8baabf02b74e`) already drifted to **`0.0.19`** while the live compiler is **`0.0.28`**.
- **How Jet does it better:** Publish a **build-checked, version-synced `llms.txt`** alongside runnable documentation (`#c0aha21c`) so agent docs can never drift behind the compiler, keep machine-readable diagnostics + exact rerun commands consistent for both humans and agents, and verify real agent task performance neutrally under `#c0wa0sjv` (no agent preference is claimed without neutral task evidence).

### D. Concrete surface coverage: Covered / Worth checking / Missing
- **Covered & verified on `jet a0.0.47`:** Exhaustive `Int(1..12)` range dispatch without `else`; compile-time literal out-of-range refusal; runtime range validation; `View<U8> from left | right` returned view without lifetime annotations; live mutation refusal (`OwnerMovedWhileViewed`) and mutation-after-last-use success; stored read-only capturing closures; panic-safe unwind gap restoration; `DeterministicWorld` clock (`Core/Testing/Testing.jet:1695`); `U8x32` and `splat` in `Core/Math/Math.jet:10813`; O2 scalar-to-AVX-512 auto-vectorized byte counting.
- **Worth checking (partial, planned, or untested controls):** `distinct Int(1..12)` direct range matching and interval-naming diagnostics; `@derive`-style JSON `rename`/`omit_empty`, CLI short flags/defaults, percent-encoded URL routes, and `Rows` layout (`#c0xdphrk`, `#c0sf9ixl`); safe SIMD load/mask/reduction (`#c0x2k4me`, `D-LANES1`); right-wins/tie/both-lender/move view controls (`#c0fyhb2p`); first-error, peak-admission, and cleanup-order concurrency tests (`Docs/Spec/spec.md:6457-6460`); stateful vault history shrinking & combined replay (`#c0fvnyiq`); scoped `FS.Replace` + atomic crash persistence (`#c05efrmn`, `#c0fvnyiq`); deployed `Core/Collections/Map.jet` hash seeding; body-vs-signature incremental check + affected-test selection (`#c0ozqnbt`, `#c0phknv8`); cross-editor LSP completion/rename/references/cancellation (`#c0mbiq9g`); SQLite parity & WAL crash recovery (`#c0gxq09x`); pure-Jet crypto/TLS speed (`#c03obxd3`, `#c0nsxbj2`).
- **Missing or unverified (honest gaps):** Exact finite-state BFS model explorer with predecessor shortest paths, `FailureId`-locked shrinking, `ReachTracker`, and 5-way `Proved/Bounded/Sampled/Violated/Unknown` verdicts (`draft:jet-core-testing-model-explorer`); cross-OS/browser reactive UI parity with generation-gated stale ticks and idle frame cessation (`BL-W05`); browser WebGL2 fluid execution (`BL-W10`, distinct from `#c08qqzef` `rt.wasm` size); structured telemetry spans across tasks + Prometheus/OpenMetrics + OTLP HTTP/gRPC export (`BL-R07B`); TLS certificate revocation policy (`BL-R02E`); canonical 20-target matrix separating CI-tested/cross-only/experimental receipts (`BL-R04`); static must-consume check for normal-exit handle abandonment (`BL-R05`).

---

## 4. Capability Table & Live Demo Probes

Every row below uses `D-EVIDENCE-LAW1` status labels (`proved`, `measured`, `declared`, `trusted`, `unknown`). Exercised Jet probes ran on **`jet a0.0.47 (b818104241, 2026-12-06)`**; Blood live probes ran on **`blood 0.0.28 (#de7e0ab5, store vintage #b6a0044a)`**.

| Blood capability (source locator) | Default-tier Jet probe & compiler | Expected vs actual outcome | Jet status & direct owner |
|---|---|---|---|
| Exhaustive bounded `Month` (`1..12`), compile-time `13` rejection, runtime check (`web/site-text.txt:290-313`) | `astra-probes/month.jet`, `missing.jet`, `invalid.jet`, `runtime.jet` (`jet a0.0.47`) | **Measured:** `month.jet` prints `Q1 Q2 Q3 Q4` (exit 0); `invalid.jet` fails `Jet.LiteralOutsideRange` (exit 1); `missing.jet` fails `Jet.NonExhaustiveDispatch` (exit 1, though suggests `else` instead of naming `12`); `runtime.jet` prints `invalid Q1 Q4 invalid` (exit 0). **Narrower gap:** `distinct Int(1..12)` rejects direct range arms (`direct.jet`, `Jet.InvalidRangePattern`) and `.raw()` widens to `Int` (`distinct.jet`). | **Measured** (shipped for `Int(1..12)`); narrower diagnostic / nominal gap (`Docs/Spec/spec.md:691-696`, `D-GATE-RANGE1`) |
| Returned view without `<'a>` lifetimes & premature-move refusal (`web/site-text.txt:333-350`) | `benchmarks-v2/probes/jet_view_from_two_ok.jet`, `jet_view_mutate_refused.jet`, `jet_view_mutate_after_last_use_ok.jet` (`jet a0.0.47`) | **Measured:** `View<U8> from left \| right` prints `len=2 v0=1 v1=2` (exit 0); live `a.push(U8{99})` refused with `Jet.OwnerMovedWhileViewed` (+ secondary `Jet.MutableNeverReassigned`, exit 1); push after last use prints `n=2 new_len=6` (exit 0). Right-wins, tie, both-lenders, and actual move controls remain untested. | **Measured** (narrow controls); collections of views under `#c0fyhb2p` |
| Storing capturing closures (`docs/guide/ownership.md` Rule 13) & panic-safe gap restore | `astra-probes/p4` & `benchmarks-v2/probes/jet_gap_restore.jet` (`jet a0.0.47`) vs `blood_closure_storage_refused` (`blood 0.0.28`) | **Measured (Jet wins):** Blood refuses storing capturing closures (`[check] unsupported closure`, exit 1). Jet runs stored read-only capture (`closure=15`, exit 0) and restores moved-out borrowed gaps on unwind (intentional exit 70 printing `caller_sees original`, `close original`). | **Measured** (Jet advantage); must-consume normal-exit abandonment held as design gap |
| Zero-unsafe 32-byte SIMD byte search (`web/site-text.txt:368-411`) | `benchmarks-v2/src/jet_scan_reserve_20x/main.jet`, `astra-probes/p6_simd_probe.jet` (`jet a0.0.47`) | **Measured:** `Core/Math/Math.jet:10813` exposes `U8x32` + `splat`. O2 auto-vectorizes plain scalar byte counting to CPUID/XGETBV-dispatched SSE2/AVX2/4×-AVX-512 (scan **13.48 ms** vs Blood SIMD **24.15 ms**). Safe explicit load, comparison mask, and reduction equivalence remain untested. | **Measured** (scalar auto-vec + `U8x32`/`splat`); explicit SIMD parity under `#c0x2k4me` / `D-LANES1` |
| Scoped `needs`/`provide` effects + `SimDisk` `eio_at: 2` atomic write preservation (`web/site-text.txt:156-188`) | `astra-world-r3.jet` (`jet a0.0.47`), `astra-probes/p1_effects.jet`; Blood `blood_effects_simdisk` (`blood 0.0.28`) | **Measured (split):** Blood passes both `MemFs` and `SimDisk` `eio_at: 2` tests (2/2, exit 0). On `jet a0.0.47`, `DeterministicWorld` (`Core/Testing/Testing.jet:1695`) runs and prints `0` (exit 0); `p1_effects.jet` failed with 6 resolution diagnostics (`FaultingFS`/`FS`/`Time` absent on `a0.0.47`; host-backed `FaultingFS`/`FS.Replace` live in `integration` `Core/Effects/Providers.jet:862-915`). Atomic crash persistence on Jet is **unknown**. | **Partial / Unknown** (atomic crash); `#c05efrmn` (c12), `#c0fvnyiq` (c14) |
| Finite-state BFS model explorer (`web/site-text.txt:125-136`, `pkg/verify/README.md`) | Blood `blood_verify_model_tests` (19/19) & `blood_verify_conc_models` (11/11); Jet `Core/Testing/Testing.jet:1180-1258` | **Measured (Blood) / Declared (Jet):** Blood passes 19 model tests (incl. commit shortest path) and 11 concurrency model tests (site airlock and `budget_tests` not run). Jet has history sampling and shrinking in source, but no exact BFS state deduplication, predecessor shortest-path replay, or 5-way verdicts. | **Gap / Proposed:** `draft:jet-core-testing-model-explorer` (unfiled conditional library draft) |
| Stateful property testing & shrinking (`web/site-text.txt:147-155`) | `astra-probes/p2_shrink.jet` (`jet a0.0.47`) | **Measured (scalar only):** `p2_shrink.jet` shrunk one scalar page count to `1` (`FAIL`, 0 passed, 1 failed); stateful multi-step vault history shrinking and replay were not exercised. | **Partial:** `#c0fvnyiq` (`#6060`, planning) |
| `@derive` for JSON (`rename`, `omit_empty`), CLI flags/defaults, SoA columns, percent-encoded URL routes (`web/site-text.txt:77-124`) | `astra-probes/p6` (`jet a0.0.47`) | **Measured (narrow):** `p6` emitted default JSON fields (crater present) and two `x` values; `rename`, `omit_empty`, CLI short flags/defaults, full `Rows` layout, and `%20` route escaping are **unknown**. | **Partial / Unknown:** `#c0xdphrk` (`#7005`), `#c0sf9ixl` (`#6865`), `Examples/Types/Rows.jet` |
| Structured concurrency `all`, `race`, `race_ok`, `scope(max_concurrency = 2)` (`web/site-text.txt:351-367`) | `astra-probes/p3` (`jet a0.0.47`) + `Docs/Spec/spec.md:6457-6460` | **Measured (happy path):** Exact mapping is Jet `.Any` = Blood `race` (first completion incl. errors), Jet `.Race` = Blood `race_ok` (first success), concurrency cap = `Group` limit. `p3` ran 2 successful racers and 4 ordinary results; first-error cancellation, peak admission, and cleanup order are **unknown**. | **Declared / Partial:** `Docs/Spec/spec.md:6457-6460`, `Examples/Concurrency/TaskGroup.jet` |
| Incremental edit-check & selective test rerun (`web/site-text.txt:189-289`) | `benchmarks-v2` `edit_check` (`jet a0.0.47` vs `blood 0.0.28`) | **Measured (CLI only):** Warm 1-line body edit median **141.12 ms** Jet vs **18.37 ms** Blood (**7.68×** slower, 343,372 vs 44,172 KiB RSS). Signature edits, invalid-edit recovery, and affected-test receipts remain **unknown**. | **Measured deficit:** `#c0phknv8`, `#c0ozqnbt` (c1), `#c0wf4a3e` |
| Cross-platform UI drum machine (OS view dispatch, generation-gated stale ticks, idle frame stop) (`web/site-text.txt:137-146`) | None executed (`Examples/Apps/UI/UIViewTree.jet`, `PreviewViewport.jet` inspected only) | **Unknown:** Static example files do not prove cross-OS/browser parity, stale-tick rejection, tempo clamping, or idle frame cessation. | **Unknown (gap):** `BL-W05` |
| Browser WebGL2 2,048-particle Wasm fluid (`web/site-text.txt:314-332`) | None executed | **Unknown:** Blood passes sequential mutable slices (not simultaneous disjoint loans). Jet WebGL2 fluid execution is untested and separate from `#c08qqzef` `rt.wasm` size. | **Unknown (evidence):** `#c08qqzef` (size only) |
| Fail-closed IR proof verifier (`compiler/prove/README.md`) & cross-backend differential fuzzer (`tools/diff-fuzz/README.md`) | `astra-probes/p5` (`#Requires` rejected on `a0.0.47`, registered on `integration`) | **Declared / Partial:** Blood's docs specify normative invariants (not live solver runs here). Maps cleanly to Jet `#c0dfa43h` (c7/c9, `D-PROVE-MARK1`/`D-PROVE-BUILD1`) and `#c0lpm2b4` (c1 O0 differential; `#c011piog` stays frozen). | **Planned:** `#c0dfa43h`, `#c0lpm2b4` |
| HTTP client/server layers, `@derive(http.Api)`, SSE/WS/H2/H3, socket-free tests (`docs/guide/http.md`) | None executed | **Unknown:** `#c0sf9ixl` and `#c0xdphrk` cover contract/endpoint parity; H2, H3, SSE, WS, and socket-free client/server testing remain untested here. | **Unknown / Planned:** `#c0sf9ixl`, `#c0xdphrk` |
| `std.Redacted<T>` + structured logging, linear spans, metrics, OTLP (`docs/guide/telemetry.md`) | None executed | **Partial / Unknown:** Secret redaction fits `#c0sttk1s`; span propagation across tasks, `LogSink` recursion avoidance, Prometheus/OpenMetrics, and OTLP HTTP/gRPC export are unverified gaps (`BL-R07B`). | `#c0sttk1s` (redaction only); `BL-R07B` gap |
| Multi-editor grammars & LSP (`editors/README.md`) | None executed | **Partial / Unknown:** Blood documents no LSP completion, rename, or find-references. Jet `#c0mbiq9g` + `D-LSP-TEST-HOST1` own full LSP; live cross-editor protocol runs are required before claiming a win. | **Ready:** `#c0mbiq9g`, `D-LSP-TEST-HOST1` |

**Verified probe snippets (exact default-tier Jet on `a0.0.47`):**

```jet
// astra-probes/month.jet — exhaustive Int(1..12) dispatch without `else` (exit 0: Q1 Q2 Q3 Q4)
quarter: fn(m: Int(1..12)) -> String {
    if m == {
        1..3 -> "Q1"
        4..6 -> "Q2"
        7..9 -> "Q3"
        10..12 -> "Q4"
    }
}
```

```jet
// benchmarks-v2/probes/jet_view_from_two_ok.jet — returned view without lifetime parameters (exit 0: len=2 v0=1 v1=2)
longer: fn(left: [U8], right: [U8], width: Int) -> View<U8> from left | right {
    if left.len() >= right.len() { return left[0..<width] }
    right[0..<width]
}
```

```jet
// astra-world-r3.jet — DeterministicWorld already exists on jet a0.0.47 (exit 0: 0)
use core.testing.[DeterministicWorld, world]
run: fn() { world(fn(w: DeterministicWorld) { print(w.now()) }) }
```

---

## 5. Exploratory Paired Benchmarks & Disassembly

> **Exploratory tier only — NOT a Gauntlet peer-floor gate pass.**  
> **Machine & conditions:** AMD Ryzen 9 7950X3D (16-core/32-thread, SSE4.2/AVX2/AVX-512/BMI2/POPCNT/AES/SHA-NI), Linux `7.2.8-cachyos` (NixOS), 7 alternating trials after 1 warmup (`nice -n 15 ionice -c 3`, `os.wait4` peak RSS), host load average **8.96 → 9.40** (no machine lock, CPU affinity, matched-ISA control, or confidence intervals). Independent phase medians are **not additive**. Every binary SHA-256 (15/15), file size, oracle value, and 77 trial outputs were independently re-verified by Astra 6.3 (`astra-bench-r3.txt`).

### Paired Workload Medians (`jet a0.0.47` vs `blood 0.0.28`)

| Workload (exact oracle verified every trial) | Variant | Median wall ms [min..max] | Median peak RSS | Median internal phases (not additive) |
|---|---|---:|---:|---|
| **Sieve 10M + FNV-1a**<br>(`primes=664579`, `digest="11466894515299064635"`) | Blood release | **26.17** [25.24..27.38] | 22,556 KiB | alloc/fill 5.14, mark 8.29, count 10.00 ms |
| | Jet release (`try_reserve`) | 28.37 [27.50..28.86] | 22,556 KiB | alloc/fill 9.06, mark 9.63, **count 7.21 ms** |
| | Jet release (grow control) | 38.88 [38.26..40.80] | 24,832 KiB | alloc/fill 15.39, mark 9.57, count 11.27 ms |
| **50 MB Byte Scan, 1 pass**<br>(`count=195312`) | Blood scalar source | 37.83 [36.43..39.07] | 50,320 KiB | build 28.21, scan 6.87 ms |
| | Blood explicit `u8x32` SIMD | **34.14** [33.17..39.02] | 50,320 KiB | build 27.79, scan 4.00 ms |
| | Jet release (`try_reserve`) | 57.50 [54.10..60.77] | **48,896 KiB** | build 50.94, **scan 1.51 ms** |
| | Jet release (grow control) | 95.33 [89.39..99.00] | 73,748 KiB | build 86.33, scan 1.70 ms |
| **50 MB Byte Scan, 20 passes**<br>(reuses one 50 MB buffer, 4 cycling needles; `count=3906245`) | Blood scalar source | 97.52 [89.93..119.34] | 50,320 KiB | build 28.07, scan 64.87 ms |
| | Blood explicit `u8x32` SIMD | **56.34** [43.45..71.32] | 50,320 KiB | build 28.36, scan 24.15 ms |
| | Jet release (`try_reserve`) | 74.27 [67.79..116.04] | **48,640 KiB** | build 51.11, **scan 13.48 ms** |
| | Jet release (grow control) | 118.81 [102.19..135.06] | 73,920 KiB | build 90.34, scan 17.03 ms |
| **Fresh-process 1-line body edit check**<br>(7 edits, fixed Blood-first order, repeated literals) | `blood check` | **18.37** [17.02..24.81]<br>(cold 31.94 ms) | **44,172 KiB** | Fresh CLI process, default store |
| | `jet check` | 141.12 [135.37..146.80]<br>(cold 143.57 ms) | 343,372 KiB | **7.68×** slower, **7.77×** peak RSS |

### Single-Shot `hello` Binary Size & Build Footprints (not timed/output-checked)
- **Blood release:** **82,512 B** (dynamically links `libc.so.6`), build 253.14 ms, build RSS 129,480 KiB.
- **Blood `--dev`:** **255,720 B**, build 156.60 ms, build RSS 81,352 KiB.
- **Jet release:** **159,056 B** (no `NEEDED` entry; stripped 158,928 B; split debug outside figure), build 159.91 ms, build RSS 348,804 KiB.
- **Jet debug:** **243,880 B** (stripped 181,520 B), build 152.51 ms, build RSS 339,308 KiB.

### Independently Corroborated Disassembly (`astra-disasm-r3.txt`, GNU objdump 2.46)
- **Jet O2 (`jet_scan_reserve_20x_release`, raw binary file offsets):** The 20-pass loop calls `0x5f80` (`0x4722`). Runtime CPUID/XGETBV dispatch at `0x5fd5`/`0x6270` caches a selector and branches to SSE2 `pcmpeqb` (`0x604a`), AVX2 `vpcmpeqb` (`0x60c7`), or 4×-unrolled AVX-512 `vpcmpeqb k1, zmm7, [rdi+0..0xc0]` (`0x6194..0x61cf`, 256 B/iteration) + `kmovq` + `popcnt` — generated automatically from plain scalar Jet code. *(Caveat: no dynamic ISA trace proved which branch executed at runtime, and 20 passes revisit one 50 MB buffer rather than streaming 1 GB of unique data.)*
- **Blood explicit SIMD (`blood_scan_simd_20x_release`, `0x7f90..0x7ff3`):** Four YMM `vpcmpeqb` + `vpmovmskb` + `popcnt` operations per loop iteration.
- **Blood scalar source (`blood_scan_scalar_20x_release`, `0x7f4c` onward):** Also auto-vectorizes, using narrower `xmm` compares, `vpmovzxbq`, and `vpaddq` sums.
- **Root-cause discipline for Jet's 22.75 ms build loss:** Both `try_reserve` controls were Jet-only (Blood always reserved; Jet ignored reservation failure). The 51.11 ms vs 28.36 ms reserved build phase combines allocation, first page touch, integer arithmetic, conversion, and appends. Before attributing the whole gap to `push`, isolate each piece against pre-sized indexed fill and verified reserve on both languages and prove the fix on a second independent program (`#c05y3url`, `#c0pwthed`, `#c0lt36hf`).

---

## 6. New Ideas & Refinements

Across all 32 final claims, **30 attach to existing Jet owners, evidence records, rejections, or honest gaps**, and **2 (`BL-W04` + `BL-R09`) combine into one conditional new library draft** (zero ballots proposed).

### Conditional New Library Proposal: `draft:jet-core-testing-model-explorer` *(unfiled, `work: none`)*
- **Extends:** `Core/Testing/Testing.jet` (`histories` lines 1180–1258, shrinking lines 1347–1380, `DeterministicWorld` line 1695). No parallel testing framework; reuses Jet's typed commands, deterministic world, reports, and replay tokens.
- **Why extending `histories` is needed:** Today `Core/Testing` samples finite histories and preserves a mismatch while shrinking, but it cannot exhaustively explore a finite state space, deduplicate visited states, guarantee a shortest counterexample path, lock shrinking onto one named failure ID, fail when a required branch was never reached, or report honestly whether a search proved the model or hit a budget limit.
- **Proposed capabilities (conditional on reference comparison):**
  1. **Exact bounded BFS explorer** with complete state equality, stable action ordering, all initial roots, state checking at the depth limit, and predecessor links yielding true shortest counterexamples (keeping heuristic shrinking strictly separate from BFS shortest traces).
  2. **Explicit `FailureId` locking** during shrinking and replay so a shrink step cannot quietly switch to a different failure.
  3. **Zero-ambient-state `ReachTracker`** (`expect` / `always` / `sometimes` / `reachable`) so vacuous runs where a critical branch was never visited fail loudly.
  4. **Honest 5-way verdicts (`Proved` / `Bounded` / `Sampled` / `Violated` / `Unknown`):** Only exhaustive closure yields `Proved`; hitting `max_states`/`max_depth` yields `Bounded`; randomized exploration yields `Sampled`; invalid setup, nondeterministic drift, or an internal symmetry expansion cap (like Blood's `SYM_CONCRETE_LIMIT = 32,768`) yields `Unknown`. Symmetry-folded safety can prove, whereas folded liveness can never return `Proved`.
- **Gate before filing as a real Tower card:** Compare the deduplicating BFS engine against a plain reference enumeration on (a) the 4-step Airlock (`both checks ran before either door opened`), (b) a fixed Airlock (`Proved`), (c) a capped run (`Bounded`), (d) an unvisited required site, and (e) a second independent protocol model — recording peak memory, states, edges, replay stability, and wall time.

### Key Refinements Attached to Existing Jet Owners (17 `criterion`, 7 `evidence`, 1 `rejected`, 5 `gap`)
- **Compiler speed & incremental checks (`#c0phknv8`, `#c0ozqnbt`, `#c0wf4a3e`):** Track body-only vs signature caller rechecks and affected-test edges (6-function pricing graph), measure cold Core activation beside Blood's prebuilt `std-store`, and keep caches off by default with opt-in reuse.
- **Performance & SIMD (`#c0lt36hf`, `#c0x2k4me`, `#c05y3url`, `#c0pwthed`):** Add Blood's 8 upstream workload families (regex/grep, JSON, deflate, float parse, JPEG, Wasm size) to Gauntlet against Blood and Rust; verify safe explicit `U8x32` load/mask/reduction under `#c0x2k4me` / `D-LANES1`; isolate the 22.75 ms reserved input-build loss; evaluate idle-worker slab trimming and allocator debug modes (`SCRUB`/`NOCACHE`/`GUARD`) alongside `#c0pwthed`.
- **Verification & optimizer soundness (`#c0dfa43h`, `#c0lpm2b4`, `#c0fvnyiq`):** Attach deterministic fail-closed proof verification (`CAP_LIMIT = 2^48`, zero bypass, infeasible-branch checking) to `#c0dfa43h`; attach cross-tier differential fuzzing with batch-only repros and incremental edit-chain bisection to `#c0lpm2b4` (c1); attach stateful vault shrinking and combined replay (`FS.Replace` + `DeterministicWorld` + atomic crash control) to `#c0fvnyiq` and `#c05efrmn` (c12).
- **Security, supply chain, & crypto (`#c0nr5mre`, `#c0sttk1s`, `#c03obxd3`, `D-EVIDENCE-LAW1`):** Test grant narrowing/renewal, exact callback allowlists, direct-only C-service rules, and lock mismatch refusals under `#c0nr5mre` (c3); verify secret redaction across formatting/debug/JSON under `#c0sttk1s`; keep pure-Jet speed parity under `#c03obxd3` (noting Blood's AWS-LC uses 2 C shims); preserve honest `D-EVIDENCE-LAW1` labeling.
- **Web, HTTP, views, editors, & docs (`#c0xdphrk`, `#c0sf9ixl`, `#c0fyhb2p`, `#c0mbiq9g`, `#c0aha21c`, `#c08qqzef`):** Verify JSON `rename`/`omit_empty`, CLI short flags/defaults, and percent-encoded routes (`#c0xdphrk`, `#c0sf9ixl`); test 3-level socket-free HTTP testing (`#c0sf9ixl`); add right-wins/tie/move view controls (`#c0fyhb2p`); verify cross-editor LSP completion/rename/references/cancellation (`#c0mbiq9g` + `D-LSP-TEST-HOST1`); ship version-synced `llms.txt` (`#c0aha21c`).

---

## 7. Alignment Table (All 32 Claims)

| Source mechanism (Claim ID) | Current / planned / in-flight / proposed | Incremental contribution | Existing / new / no-action disposition | Evidence and acceptance |
|---|---|---|---|---|
| Hero positioning, unaudited crypto note, agent+CLI quickstart (`BL-W01`) | In-flight (`#c0aha21c` building) / Ready (`#c0wa0sjv`) | Dual human/agent onboarding witness | Existing evidence (`#c0aha21c`) | Checked quickstart + neutral task eval under `#c0wa0sjv` |
| 8 comparative speed ratios & 1.36× Wasm size claim (`BL-W02`) | Planned (`#c0lt36hf`) | Adds concrete workload families for Blood + Rust peer floor | Existing criterion (`#c0lt36hf`) | Paired Gauntlet runs `<1.00` wall & RSS vs Blood & Rust |
| `@derive` for JSON/CLI/SoA/HTTP routes (`BL-W03`) | Planned (`#c0xdphrk`, `#c0sf9ixl`) / Partial (`Rows`) | Separates verified defaults from untested `rename`/`omit_empty`/CLI/escaped routes | Existing criterion (`#c0xdphrk`) | Live default-tier probes for each derivation case |
| Airlock 4-step BFS explorer (`BL-W04`) + `pkg/verify` unified engine (`BL-R09`) | Partial (`Core/Testing` histories) -> **Proposed** | Exact bounded BFS, predecessor shortest path, `FailureId`, `ReachTracker`, 5-way verdicts | Conditional new draft (`draft:jet-core-testing-model-explorer`, unfiled `work: none`) | Reference comparison on Airlock, fixed, capped, unvisited site, & 2nd model |
| Cross-platform UI drum machine (`BL-W05`) | Unknown (static UI examples only) | Names cross-OS/browser, stale-tick, and idle-frame evidence gap | Gap / no-action (report-only) | Executable cross-OS/browser test for generation ticks & idle stop |
| Seeded `Tape` Vault shrinking (`BL-W06`) | Partial (`Core/Testing`) / Planned (`#c0fvnyiq`) | Stateful multi-step shrink + replay witness (beyond scalar `p2`) | Existing criterion (`#c0fvnyiq`) | Stateful sequence shrink + exact failure replay test |
| `needs`/`provide` + `MemFs`/`SimDisk` `eio_at: 2` (`BL-W07`) | Partial (`a0.0.47` `DeterministicWorld`; `integration` `FaultingFS`) / Ready (`#c05efrmn`) / Planned (`#c0fvnyiq`) | Separates clock proof from open atomic write-crash persistence proof | Existing criterion (`#c0fvnyiq`; scoped swap `#c05efrmn` c12) | Live atomic-write `eio_at` preservation + replay test |
| Incremental pricing graph & 7.68× CLI edit-check gap (`BL-W08`) | Exercised deficit / Planned (`#c0ozqnbt`, `#c0phknv8`) / Ready (`#c0wf4a3e`) | Exact caller/test edges + measured 141.12 vs 18.37 ms CLI gap | Existing criterion (`#c0ozqnbt`) | Body-vs-signature recheck + affected-test receipt + fresh equivalence |
| `Month` `1..12` refinement vs Jet `Int(1..12)` (`BL-W09`) | Exercised (shipped for `Int(1..12)`) | Withdraws false gap; splits missing-interval diagnostic & `distinct` range gap | Gap / no-action (`Docs/Spec/spec.md:691-696`, `D-GATE-RANGE1`) | `astra-probes/{month,missing,invalid,runtime,direct,distinct}.jet` |
| Browser WebGL2 2,048-particle fluid (`BL-W10`) | Unknown / Planned (`#c08qqzef` size only) | Keeps browser WebGL execution separate from `rt.wasm` size regression | Existing evidence (`#c08qqzef`) | Separate WebGL execution check + `rt.wasm` size gate |
| Returned view without `<'a>` lifetimes (`BL-W11`) | Exercised (left-wins, refusal, after-last-use) / Planned (`#c0fyhb2p`) | Confirms ergonomics; lists right-wins/tie/move controls & view collections | Existing criterion (`#c0fyhb2p`) | Add right-wins, tie, both-lender, and move controls |
| Structured concurrency `all`/`race`/`race_ok`/bounded `scope` (`BL-W12`) | Ratified (`Docs/Spec/spec.md:6457-6460`) / Partial | Corrects `.Any`=`race`, `.Race`=`race_ok`, `Group` limit; notes untested error/cleanup controls | Existing evidence (`Docs/Spec/spec.md:6457-6460`) | Live first-error, peak-admission, and cleanup-order probes |
| Zero-unsafe 32B SIMD `has_byte` (`BL-W13A`) | Exercised (O2 AVX-512 auto-vec + `U8x32`/`splat`) / Planned (`#c0x2k4me`, `#c05y3url`) | Replaces blanket missing-SIMD claim; pinpoints 22.75 ms build loss & safe explicit load/mask/reduce | Existing criterion (`#c0x2k4me`) | Explicit safe SIMD parity + isolated buffer-build Pareto fix |
| Machine-readable `llms.txt` footer (`BL-W13B`) | In-flight (`#c0aha21c`) | Checked, version-synced `llms.txt` preventing `0.0.19`-style drift | Existing criterion (`#c0aha21c`) | Generated/CI-checked `llms.txt` matching compiler release |
| Pre-alpha `SECURITY.md`, FFI trust, runtime contracts, CT caveats (`BL-R01`) | Ratified (`D-EVIDENCE-LAW1`) / Planned (`#c0dfa43h`) | Confirms release-scoped limitation labels; keeps Jet map seeding `unknown` | Existing evidence (`D-EVIDENCE-LAW1`) | Honest limitation table per release |
| Unseeded `std.Map` vs `SecureMap` & default/cost/override table (`BL-R02A`) | Unknown (`Core/Collections/Map.jet:535`) | Rejects unseeded HashDoS-prone defaults; keeps default/cost/override table idea | **Rejected** (anti-lesson) | Verify `Core/Collections/Map.jet` hash seeding directly |
| No-GC slab retention & `BLOOD_RT_*` debug switches (`BL-R02B`) | Unknown / Planned (`#c0pwthed`) | Upstream idle-worker slab cap & scrub/nocache/guard targets | Existing criterion (`#c0pwthed`) | Measured post-burst RSS retention & allocator debug controls |
| Target ISA/macOS floors, `BLOOD_CPU`, `@budget` traps (`BL-R02C`) | Ready (`D-FX-BLOCK-MEM1` static mem only) | Benchmark ISA context (`generic` lowers SIMD without `simd128` vs `no-simd128`); separates runtime step/copy traps | Existing evidence (`D-FX-BLOCK-MEM1`) | Keep ISA flags matched in Gauntlet comparisons |
| Supply-chain `caps`, `Grant`, `allow_callbacks`, `package.lock`, root C-service rule (`BL-R02D`) | Planned (`#c0nr5mre` c3) / Ready (`#c05efrmn`) | Concrete authority-widening, callback allowlist, and lock-mismatch test cases | Existing criterion (`#c0nr5mre`) | Capability-diff & refusal suite on dependency updates |
| Pure-Blood TLS 1.3 no-revocation/no-TLS-1.2 (`BL-R02E`) | Unknown (outside `#c03obxd3` speed scope) | Names certificate revocation policy as explicit TLS check | Gap / no-action (report-only) | Decide & test revocation policy for pure-Jet TLS |
| Bundled prebuilt `std-store` & `BLOOD_STD_STORE` (`BL-R02F`) | Planned (`#c0phknv8` c2) | Upstream evidence for cold Core activation latency | Existing evidence (`#c0phknv8`) | Cold Core activation benchmark under `#c0phknv8` c2 |
| Pure `Stage<R>` queries, absence tracking, 256-bit framed keys, env drift (`BL-R03`) | Planned (`#c0lpm2b4`) / Ready (`#c0wf4a3e`) | Attaches absence tracking, stale-fact fail-closed, env-drift tests | Existing criterion (`#c0lpm2b4`) | Stale-fact & env-drift invalidation suite |
| Canonical 20-target `TARGET_PROFILES` matrix (`BL-R04`) | Unknown (`Docs/Spec/Reference/cli.md`) | Single table separating CI-tested, cross-only, and experimental targets | Existing evidence (`Docs/Spec/Reference/cli.md`) | Artifact receipts per claimed target |
| 14-rule ownership, Rule 13 closure limit, linear types (`BL-R05`) | Exercised (Jet closure storage + unwind gap restore) | Documents verified Jet wins; holds normal-exit handle abandonment as unballoted design gap | Gap / no-action (report-only) | Separate `Close`/`States` vs silent abandonment design review |
| HTTP middleware layers, `@derive(http.Api)`, SSE/WS/H2/H3, 3-level socket-free tests (`BL-R06`) | Unknown / Planned (`#c0sf9ixl`, `#c0xdphrk`) | Contract-first client/route/schema parity + socket-free HTTP test cases | Existing criterion (`#c0sf9ixl`) | Socket-free route/client tests (H2/H3/SSE/WS tracked separately) |
| `std.Redacted<T>` across `Show`/`dbg`/`Json` (`BL-R07A`) | Partial / Planned (`#c0sttk1s`) | Redaction check across formatting, debugging, and JSON | Existing criterion (`#c0sttk1s`) | Golden tests confirming `Secret` never leaks in logs/JSON |
| Write-only `std.Log`, linear spans, `pkg/log`, pure metrics, OTLP (`BL-R07B`) | Unknown (outside `#c0sttk1s`) | Names telemetry/span/OTLP/LogSink-cycle gap cleanly | Gap / no-action (report-only) | Separate telemetry & OTLP evaluation |
| Zero-SMT BIR certificate verifier, `VerifiedUnit`, `CAP_LIMIT = 2^48` (`BL-R08`) | Partial / Planned (`#c0dfa43h`, `#c0lpm2b4`) | Deterministic fail-closed proof discharge & infeasible-subtree rejection | Existing criterion (`#c0dfa43h`) | Forged-proof rejection & sound guard elimination tests |
| `pkg/crypto/awslc` manifest: 2 C shims, 14 symbols, 8 SHA-256 archives (`BL-R10`) | Unknown / Planned (`#c03obxd3`) | Corrects zero-C myth; documents Blood's FFI/DRBG trade-off beside Jet's pure-Jet target | Existing criterion (`#c03obxd3`) | Pure-Jet crypto speed parity with zero C shims |
| Cross-backend differential fuzzer + POSIX `--incremental` bisection (`BL-R11`) | Partial / Planned (`#c0lpm2b4` c1) | Batch-only repros, ddmin shrinking, edit-chain fresh-oracle checks for `I9` | Existing criterion (`#c0lpm2b4`) | O0/O2 differential & opt-in incremental equivalence suite |
| Multi-editor grammars & `blood lsp` missing completion/rename/refs (`BL-R12`) | Partial / Ready (`#c0mbiq9g`, `D-LSP-TEST-HOST1`) | Pinpoints clear LSP opening across VS Code/Zed/Neovim | Existing criterion (`#c0mbiq9g`) | Cross-editor completion, rename, refs, and cancellation tests |

---

## 8. Order of Work (Pareto-First Priority)

1. **Developer-loop latency & incremental impact (`#c0phknv8` → `#c0ozqnbt`, respecting `#c0wf4a3e`):** Largest measured practical deficit (**7.68×** slower CLI edit-check, **7.77×** higher RSS). Profile cold Core activation (`#c0phknv8` c2), split body-only vs signature caller rechecks with exact affected-test receipts (`#c0ozqnbt` c1), and keep caches off by default with verified opt-in reuse (`#c0wf4a3e`).
2. **Whole-program buffer construction & Gauntlet peer floor (`#c05y3url` + `#c0pwthed` → `#c0lt36hf`):** Isolate Jet's **22.75 ms** reserved input-build loss (allocation vs first touch vs arithmetic vs conversion vs append), verify the fix on a second independent program, and run full Gauntlet benchmarks (`<1.00` wall & RSS) against Blood and Rust across Blood's 8 headline workload families plus safe explicit `U8x32` load/mask/reduction (`#c0x2k4me`).
3. **Verification & compiler soundness (`#c0dfa43h` + `#c0lpm2b4` → `#c0fvnyiq` + conditional `draft:jet-core-testing-model-explorer`):** Land deterministic proof discharge (`#c0dfa43h`) and cross-tier differential fuzzing (`#c0lpm2b4` c1); validate `Core/Testing` exact bounded BFS + `FailureId` + `ReachTracker` + 5-way verdicts against a plain reference enumerator on the 4-step Airlock and a second model before filing a card; prove atomic write-crash persistence under `#c05efrmn` c12 + `#c0fvnyiq` c14.
4. **IDE depth & checked agent docs (`#c0mbiq9g` + `#c0aha21c` → `#c0wa0sjv`):** Ship protocol-tested LSP completion, rename, find-references, and cancellation across VS Code/Zed/Neovim (where `blood lsp` explicitly stops short), and publish a version-synced `llms.txt` alongside runnable docs.
5. **Security, pure-Jet crypto/TLS, & open probes (`#c0sttk1s`, `#c0nr5mre`, `#c03obxd3`, `#c0gxq09x`, `#c0xdphrk`, `#c0sf9ixl`, `#c0fyhb2p`):** Directly verify `Core/Collections/Map.jet` hash seeding; verify `Secret` redaction across formatting/JSON; cover dependency capability widening; close the remaining narrow probes (`rename`/`omit_empty`, CLI flags, `%20` routes, right-wins/tie/move views, failure-first concurrency, and missing-interval diagnostics).

---

## 9. Coverage, Full 8-Round Recall Audit History, & Confidence

### Provenance (Strict Version Separation)
- **Website (`blood-lang.org`):** Captured `2026-12-30`; HTML SHA-256 `b4e6cf8fbf31`, `site-text.txt` SHA-256 `45bdf78ba9c7`, `llms.txt` SHA-256 `8baabf02b74e` (labels examples `0.0.19`). 13 single-heading slices, 414 lines, **3,265 words**, 55 ledger rows (`16.8/1k words`), 14 claims.
- **Repository (`anomalyco/blood`):** Checkout HEAD **`db436f54ea4107b4c45441aced2f2c35706c5a08`**. Separate release provenance: `releases/v0.0.28.md:71` identifies **`c3b7430d145ebedb7248e0b92a86780d14c8c211`** as the `v0.0.28` release archive build source, while the live NixOS-installed compiler reports **`blood 0.0.28 (#de7e0ab5, store vintage #b6a0044a)`** (local tests against checkout packages combine these inputs).
- **Exact repository scope & 19 → 12 reduction disclosure:** Rounds 1–4 attempted broader directory/19-file coverage and repeatedly failed blind recall due to lossy compression. In Round 5 we narrowed the mined repository corpus to **12 core normative files** read 100% line-for-line (**298 atomic ledger items, `24.8/file`, 18 claims**) paired with **482 disjoint exclusions covering 8,196 files** = **8,208 / 8,208 files exact partition** (verified byte-for-byte by `astra-partition-r8.mjs`: zero overlaps, zero omissions). Fifteen files inspected in earlier rounds are retained explicitly as **separate corroboration outside the 12-file mined corpus**: `docs/releasing.md`, `docs/windows-bootstrap.md`, `docs/guide/{resilience,bytes,naming,style}.md`, `pkg/crypto/{service,unaudited,argon2/lib,awslc/live}.blood`, `pkg/bsqlite/README.md`, `bench/wasm/README.md`, `apps/bbench/README.md`, `tools/binsec/README.md`, and `releases/v0.0.28.md`.
- **Jet identity:** Exercised compiler **`jet a0.0.47 (b818104241, 2026-12-06)`**; Tower read-only state rev `120092` (checked against `integration 8bdea3e3eab`, `dev 42f6f2b35138`, `master cb7c3aadab83`).

### Complete 8-Round Blind Recall Audit History (`gpt-6.3-astra`)
All seven prior failed audits are preserved byte-identical alongside the passing Round-8 audit (`Blood20261230/recall-audit-1.json` through `recall-audit-7.json` and `recall-audit.json`):

| Round | Seed | Retained file (SHA-256 prefix) | Sampled segments | Cold concepts | Misses | Disputes | Outcome |
|---:|---|---|---|---:|---:|---:|---|
| 1 | `astra-6.3-blood-r1` | `recall-audit-1.json` (`a952f3f2a02c`) | `web/03, 02`; `pkg-crypto`, `compiler-own`, `docs` | 118 | 85 | 9 | **FAIL** (exit 1) |
| 2 | `astra-6.3-blood-r2` | `recall-audit-2.json` (`3931bb9a2e35`) | `web/04, 03`; `blood-defaults`, `tools-diff-fuzz`, `compiler-prove` | 126 | 26 | 19 | **FAIL** (exit 1) |
| 3 | `astra-6.3-blood-r3` | `recall-audit-3.json` (`493e6d960f27`) | `web/08, 10`; `guide-telemetry`, `guide-http` | 91 | 11 | 8 | **FAIL** (exit 1) |
| 4 | `astra-6.3-blood-r4` | `recall-audit-4.json` (`b7ff60278d9b`) | `web/05, 07`; `targets`, `editors` | 101 | 12 | 10 | **FAIL** (exit 1) |
| 5 | `astra-6.3-blood-r5` | `recall-audit-5.json` (`f847ec58e690`) | `web/08, 03`; `editors`, `security` | 98 | 1 | 6 | **FAIL** (exit 1) |
| 6 | `astra-6.3-blood-r6` | `recall-audit-6.json` (`a848abe71d39`) | `web/05, 13`; `blood-defaults`, `tools-diff-fuzz` | 109 | 0 | 3 | **FAIL** (exit 1) |
| 7 | `astra-6.3-blood-r7` | `recall-audit-7.json` (`80a9f3ac3805`) | `web/12, 01`; `guide-ownership`, `compiler-prove` | 94 | 0 | 6 | **FAIL** (exit 1) |
| **8** | **`astra-6.3-blood-r8`** | **`recall-audit.json` (`77ac4a5d8c3b`)** | **`web/05, 09`; `compiler-prove`, `blood-defaults`** | **101** | **0** | **0** | **PASS (exit 0)** |

### Publication Gate Summary (`check_coverage.mjs --audit` on `master` handoff tree)
- `blood-lang.org`: 3,265 words, 13 segments, **55 ledger entries** (`16.8/1k words`), **14 claims** (`4.3/1k words`, micro 6 / macro 8) — all segments ok.
- `anomalyco/blood`: 12 normative files, 12 segments, **298 ledger entries** (`24.8/module`), **18 claims** (`1.5/module`, micro 4 / macro 14) — all segments ok.
- **Total:** 353 ledger entries, 32 claims; outcomes: **17 criterion, 2 card (1 shared unfiled draft), 0 ballot, 7 evidence, 1 rejected, 5 gap** — **PASS (exit 0)**.

### Owner-Question Matrix
| Owner requirement | Direct answer |
|---|---|
| Install Blood on NixOS for testing & comparisons | **Done:** Packaged `blood 0.0.28` (`modules/apps/dev/blood.nix`, wired into `.module-dev.nix`, installed in user profile) and verified live (`blood 0.0.28 #de7e0ab5`). |
| Cooperative + adversarial review by Astra 6.3 | **Done:** 8 independent rounds by `gpt-6.3-astra` catching overclaims, disproving false gaps (`Int(1..12)`, `DeterministicWorld`, `U8x32`), verifying all 15 binary hashes / 77 benchmark trials / disassembly, and passing Round 8 with 0 misses and 0 disputes. |
| Match and beat Blood across coverage, support, performance, features | **Answered honestly above:** Jet already beats Blood on self-hosted zero-LLVM codegen (scalar-to-AVX-512 byte count scan), stored capturing closures, unwind gap restoration, and planned pure-Jet crypto/full LSP; Jet must close the 7.68× CLI edit-check gap, the 22.75 ms reserved input-build loss, and the finite-state BFS explorer gap. |
| Plain-English report by Gemini Neon posted on `master` for Tower | **Done:** Published at `Docs/Research/2026-12-30-mine-blood-language.md` on `master` with retained evidence under `Docs/Research/Blood20261230/` and registry rows in `Docs/Spec/Reference/prior-art.md`. |

### Strongest Remaining Unverified Assumptions
1. **Benchmarks are exploratory under loadavg ~9** and lack matched-ISA controls, an executed ISA trace for Jet's dispatch table, and a Blood grow-vs-reserve control — clean Gauntlet runs under `#c0lt36hf` are required before claiming any performance gate pass.
2. **Deployed `Core/Collections/Map.jet` hash seeding** (`Mem.jet:1394` inline hash builtin) was not experimentally tested for HashDoS resistance and remains explicitly **`unknown`**.
3. **Repository claims beyond the 12 mined files** (and untested Jet surfaces: UI drum machine, WebGL2 fluid, HTTP H2/H3/SSE/WS, OTLP telemetry, atomic write-crash persistence, LSP protocol runs) remain explicitly bounded to what was read or exercised.

---

## 10. Retained Evidence Index

All durable artifacts for run `blood-2026-12-30` are archived beside this report in [`Blood20261230/`](Blood20261230/):
- **Coverage, ledger, claims, & partition manifest:** [`coverage.json`](Blood20261230/coverage.json), [`ledger.json`](Blood20261230/ledger.json), [`claims.json`](Blood20261230/claims.json), [`manifest-r5.json`](Blood20261230/manifest-r5.json), [`astra-partition-r8.txt`](Blood20261230/astra-partition-r8.txt), [`astra-gate-r8.txt`](Blood20261230/astra-gate-r8.txt).
- **All 8 Astra 6.3 blind recall audits & reviews:** [`recall-audit-1.json`](Blood20261230/recall-audit-1.json) through [`recall-audit-7.json`](Blood20261230/recall-audit-7.json), passing Round 8 [`recall-audit.json`](Blood20261230/recall-audit.json), and [`astra-review-r1.md`](Blood20261230/astra-review-r1.md) through [`astra-review-r8.md`](Blood20261230/astra-review-r8.md).
- **Exploratory benchmarks, disassembly, & probes:** [`results.json`](Blood20261230/benchmarks/results.json), [`run_all.py`](Blood20261230/benchmarks/run_all.py), [`disasm-verified.txt`](Blood20261230/benchmarks/disasm-verified.txt), [`astra-bench-r3.txt`](Blood20261230/astra-bench-r3.txt), [`astra-disasm-r3.txt`](Blood20261230/astra-disasm-r3.txt), [`astra-world-r3.jet`](Blood20261230/astra-world-r3.jet), [`astra-world-r3.txt`](Blood20261230/astra-world-r3.txt), and [`probes/`](Blood20261230/probes/) (`results.txt`, `reruns.txt`, `nominal.txt`, `month.jet`, `missing.jet`, `invalid.jet`, `runtime.jet`, `direct.jet`, `distinct.jet`).

---

## 11. Finding Dispositions

<!-- audit-dispositions:v1 -->
| finding | disposition | target or reason |
| --- | --- | --- |
| BL-W01 | card | #6899 |
| BL-W02 | card | #6953 |
| BL-W03 | card | #7005 |
| BL-W04 | no-action | report-only run: conditional library draft `draft:jet-core-testing-model-explorer` recorded (shared with BL-R09); not filed as a Tower card pending reference BFS comparison |
| BL-W05 | no-action | evidence-gap: Jet cross-OS/browser UI parity, generation-gated stale ticks, and idle frame cessation are unverified |
| BL-W06 | card | #6060 |
| BL-W07 | card | #6060 |
| BL-W08 | card | #6921 |
| BL-W09 | no-action | evidence-gap: Jet `Int(1..12)` already ships exhaustive range dispatch; narrower diagnostic missing-interval naming and `distinct Int(1..12)` range pattern question recorded without ballot |
| BL-W10 | card | #6678 |
| BL-W11 | card | #6871 |
| BL-W12 | no-action | archived: Jet `.Any`=`race`, `.Race`=`race_ok`, and `Group` limit already ratified in `Docs/Spec/spec.md:6457-6460`; first-error/peak-admission/cleanup-order controls recorded as open probes |
| BL-W13A | card | #4167 |
| BL-W13B | card | #6899 |
| BL-R01 | decision | D-EVIDENCE-LAW1 |
| BL-R02A | no-action | rejected: unseeded predictable `std.Map` default trades HashDoS resistance for determinism; Jet `Core/Collections/Map.jet` hash seeding flagged for direct verification |
| BL-R02B | card | #6969 |
| BL-R02C | decision | D-FX-BLOCK-MEM1 |
| BL-R02D | card | #5457 |
| BL-R02E | no-action | evidence-gap: certificate revocation checking policy for pure-Jet TLS has no direct owner criterion identified here |
| BL-R02F | card | #6960 |
| BL-R03 | card | #6971 |
| BL-R04 | no-action | evidence-gap: canonical 20-target CI-tested vs cross-only vs experimental artifact matrix has no direct owner criterion in `Docs/Spec/Reference/cli.md` |
| BL-R05 | no-action | evidence-gap: Jet already provides stored read-only closures, `Views`, `Close`, `States`, and unwind gap restore; static must-consume normal-exit abandonment held without ballot |
| BL-R06 | card | #6865 |
| BL-R07A | card | #6925 |
| BL-R07B | no-action | evidence-gap: structured logging, linear span propagation across tasks, Prometheus/OpenMetrics metrics, and OTLP HTTP/gRPC export parity are unverified and outside #6925 |
| BL-R08 | card | #7097 |
| BL-R09 | no-action | report-only run: conditional library draft `draft:jet-core-testing-model-explorer` recorded (shared with BL-W04); not filed as a Tower card pending reference BFS comparison |
| BL-R10 | card | #6736 |
| BL-R11 | card | #6971 |
| BL-R12 | card | #6903 |
<!-- /audit-dispositions -->
