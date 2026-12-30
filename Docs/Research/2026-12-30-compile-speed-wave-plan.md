# Jet Compile-Speed Wave Plan & Measured Progress Tracker (2026-12-30)

Canonical cross-thread tracking document requested by the owner on 2026-12-30 so no proposed optimization, empirical finding, or wave measurement is lost across agent threads.

- **Workspace & branch:** `/home/nate/Projects/Github/Jet` on `integration` (single worktree only).
- **Target ceiling:** Latest max compile-speed analysis (**~6.5M LOC/s/thread** single-thread ceiling; old `30M LOC/s` number is OBE).
- **Hard gates on every wave (zero corners cut):**
  1. Full self-hosted bootstrap (`stage1` -> `stage2` when `JetRuntime` or `-O2` codegen changes; zero compiler/WASM/CoreLib regressions).
  2. Paired benchmarks on BOTH `b40-clean-O0` (326.3k LOC, 3 alternating T20 rounds + T1) AND `Compiler/JetCLI` O0 T20 (1.11M LOC).
  3. 100% bit-for-bit T1 vs T20 SHA-256 determinism parity + runtime stdout parity.
  4. Fresh 8kHz CPU profile (`JET_OBSERVE=1 JET_PERF_SAMPLES=...`) proving the targeted hotspot dropped.
  5. Absolute incremental compilation ratchet (`Tools/Perf/IncrementalRatchet.jet --check`) — zero soundness regressions across all 4 `#6966` traps and zero absolute ms ceiling breaches.
  6. Targeted unit tests with zero new failures vs baseline.

---

## Completed Waves (Measured vs Baseline)

| Wave | Commit | Scope | `b40` T20 (326.3k LOC) | `b40` T1 (LOC/s/thread) | `Compiler/JetCLI` O0 T20 (1.11M LOC) | 8kHz CPU Samples (`b40`) | Hot `.text` Size | Status |
|---|---|---|---|---|---|---|---|---|
| Baseline (Pre-W11A) | `8d61df92c7d` | Sound sub-5s incremental (`#6966`) | `5,154ms` (`63.3k`) | `34.69s` (`9.4k`) | `54.22s` (`20.5k`) | `478,582` | `193.96 MB` | Complete |
| **Wave 11A** | `d82536f4e1e` | `JetRuntime` sync/futex/alloc/scheduler storm fix (`Sync`, `Shared`, `Alloc`, `Scheduler`) | `5,047ms` / `5,420ms`* (`60.2–64.7k`) | `32.94s` (`9.9k`) | `54.08s` (`20.5k`) | `403,266` (`-15.7%`, syscalls `-89.3%`) | `193.96 MB` | Complete & Promoted |
| **Inc Ratchet** | `f6ed5ad03c5` | Pure-Jet absolute incremental ratchet (`Tools/Perf/IncrementalRatchet.jet` + `incremental-ratchet.tsv`) | `b40` edit1 `1071ms <= 1500ms`, edit2 `1337ms <= 1800ms`, unchanged `479ms <= 750ms`, 4/4 `#6966` traps PASS | — | `cli` edit2 `4739ms <= 5000ms` | — | — | Complete & Enforced |
| **Wave 12** | `c19df597461` | 4-worker wave: `Scheduler` packed turn-state, `OptStops`/`OptSimplify`/`X64Select`, `VerifyOwn` inline `GuardSet`, `BuildExpr` flat dispatch, 209 `types_view` + 30 `expr_expected` eliminations, parallel admission in `Registration`/`Effects`/`Object`/`StaticLink`, `AsyncEvents` condvar fix | **`5,150ms`** vs `5,420ms` paired (`-5.0%`; `sema.bodies -12.9%`, `ir.build.parts -6.9%`, `comptime -8.1%`) | **`32.46s` (`10.1k`)** | **`53.34s` (`20.8k`, `-1.4%`)** | **`380,949`** (`-20.4%` cum., `stop_turn -84.9%`, `stop_poll -42.9%`) | **`186.72 MB`** (`-7.24 MB`, `int_drop -12%`, `cleanup_leave -23%`) | Complete & Promoted |
| **Wave 13** | *(landing)* | 4-worker wave + `Shared.jet` read/edit race fix: **13A** killed `O(N^2)` `comptime.load` bomb (`x64_inc_precompute_module` once + 8B `I64` `x64_hmix_bytes` + parallel precompute/encode); **13B** true `.text.cold` splitting (`Emission`/`X64Select`/`Object`/`StaticLink`), shared `cleanup_leave`, straight-line `X64Patch`; **13C** `Body`/`Views`/`BodyFlatten`/`Lambdas`/`Control`/`Statements` zero-copy (~280 `types_view` + 16 `expr_expected`); **13D** pure POD `I64` `VerifyOwn` (`SlotFacts`/`Result3`), packed hash tags (`Scopes`/`Names`), `#run` `RUNTIME_TAKES_INDEX`, parallel `drop_lists` & `BuildMerge`, 174 `types_view` + 17 `expr_expected` in `Calls/*` | **`5,221ms`** vs `5,334ms` paired (`-2.1%`; `O0 -26.4%`, `verify_own -26.3%`, `drop_lists -35.4%`, `merge.group -41.7%`, `sema.bodies -4.4%`, `x64.select -4.3%`) | **`32.01s` (`10.2k`)** | **`35.43s` (`31.3k`, `-33.6%` / `-17.91s` / `1.51x`!!); `comptime.load`: `19.38s -> 0.75s` (`-96.1%` / `25.8x`!); Release `-O2` self-host `63s -> 45s` (`-28.6%`!)** | **`381,150`** (`jet_ir_stop_poll -13.3%`, `mem_move -5.6%`, `string_hash -5.6%`; flagged `names.name_insert` & `body.node_index` micro-regressions for W14 fix) | **`111.91 MB` hot** (`-74.81 MB` = **`-40.1%`**) + **`75.23 MB` `.text.cold`** (`99.5%` `cleanup_enter`, `99.9%` `string_drop`, `100%` `stop_turn` moved cold!) | Complete & Promoted |

*\*Paired alternating runs on the same thermal/load window give exact apples-to-apples deltas (`5,420ms -> 5,150ms`, `-5.0%`).*

---

## Live Empirical Bottleneck Map (Post-Wave-12 Baseline)

### A. `Compiler/JetCLI` O0 T20 (`53.34s`, `2,365,972` 8kHz CPU samples)
1. **`comptime.load` — `19.38s` wall (`36.3%` of entire build!) / `13.02%` of ALL 20-thread CPU:**
   - **97.58% (`149,157 / 152,859` samples inside `comptime.load`)** is one textbook `O(N^2)` bug: `Compiler/JetEval/Source/IR/Native.jet:706` calls `incremental_x64.x64_inc_function_key(...)` inside a per-function loop, which calls `x64_inc_precompute_module(m, ...)` and `x64_inc_scratch_new(...)` **once per function** instead of once per module!
   - `incremental_x64.x64_hmix_bytes` alone is **#1 hottest function in the entire compiler (`308,063` samples = `13.02%` of all CPU)**.
2. **`sema.finalize` — `15.47s` wall (`29.0%`)** (`sema.bodies` `4.83s`, `sema.effects` `1.72s`, `sema.side` `0.83s`, serial merges/rechecks).
3. **Remaining `comptime` — `5.20s` wall (`9.7%`)** (`comptime.body.run` `3.67s`, `comptime.eval` `2.21s`, `comptime.body.dirty` `2.04s`, `comptime.build` `1.32s`, `comptime.prefetch` `1.19s`, `comptime.rule_targets` `1.05s`).
4. **Backend (`ir.build` `2.89s`, `O0`/`verify_own` `1.74s`, `ir.x64` `0.46s`, `ir.object` `0.50s`, `native.link` `0.62s`) — `6.20s` (`11.6%`)**.
5. **Frontend (`load` `1.25s`, `register` `2.16s`) — `3.42s` (`6.4%`)**.

### B. `b40-clean-O0` (`5.15s` T20 / `32.46s` T1, `380,949` 8kHz CPU samples)
- **Single-thread bottleneck map (T1 = `32.46s`):** `sema.bodies` `14.26s` (`43.9%`), `ir.build` `4.28s` (`13.2%`), `register` `2.83s` (`8.7%`), `ir.opt.verify_own` `1.83s` (`5.6%`), `sema.effects` `1.31s` (`4.0%`), `load` `1.30s` (`4.0%`), `ir.x64` `1.29s` (`4.0%`), `native.link` `0.59s` (`1.8%`).
- **Global self-CPU tax across BOTH workloads:**
  - Monolithic `186.72 MB` `.text` (`0.00 MB` `.text.cold`) -> L1i/iTLB cache thrash across all 54k functions.
  - Allocator + drop glue + box copies + `mem_move` (`~20%` of all CPU), led by `TExpr` box copies (`body.body_pack_kind`, `body.kind_at`, `BodyFlatten`, `Statements`, `AST/Views`) and `VerifyOwn` BigInt `Int` fields.
  - String eq/hash/copy/drop (`~6.4%` of all CPU), led by `scopes.scope_name_slot_in`, `names.name_find_hashed`, `build.ir_runtime_call`, and `lambdas.expression_lambda_bound_escapes`.
  - Serial tails at T20: `ir.opt.drop_lists` (`83ms` T20 vs `100ms` T1), `ir.merge` (`~210ms` T20), `native.link` (`404ms` T20 vs `591ms` T1).

---

## Remaining Waves Plan (Biggest Multi-X Gains First — Expected vs Measured)

### Wave 13 (COMPLETED — Measured vs Expected)
| Track | Owned Areas | Exact Work | Empirical Proof | Expected Gain | Measured Gain |
|---|---|---|---|---|---|
| **13A** | `JetIR/IncrementalX64.jet`, `JetEval/IR/Native.jet` | Fix `O(N^2)` `native_probe -> x64_inc_precompute_module` bomb, 8B `I64` `x64_hmix_bytes`, parallel precompute & miss encode | `19.38s` (`36.3%` of `JetCLI` wall, `13.02%` of all CPU) | `Compiler/JetCLI`: `53.3s -> ~34-35s` (`-18.5s`, ~1.55x) | **`comptime.load` `19.38s -> 0.75s` (`-96.1%` / `25.8x`!); `JetCLI` `53.34s -> 35.43s` (`-17.91s` / `-33.6%` / `1.51x`!); Release self-host `63s -> 45s` (`-18s`)** |
| **13B** | `JetIR/{X64Select,X64Module,X64Patch}.jet`, `JetBackend/Image/{Emission,Object,StaticLink}.jet` | True `.text.cold` splitting (`LinkLayout.cold_start`), per-fn shared `cleanup_leave`, straight-line `X64Patch` | `186.72 MB` `.text` / `0.00 MB` `.text.cold`; `jet_ir_stop_poll` `1.91%` | Hot `.text`: `186.7 MB -> ~65-95 MB`; `+10-25%` across phases | **Hot `.text` `186.72 -> 111.91 MB` (`-40.1%`, `-74.81 MB`) + `75.23 MB` `.text.cold` (`44,468` cold fns); `jet_ir_stop_poll` `-13.3%`, `x64.select` `-4.3%`** |
| **13C** | `JetFoundation/{Facts/Body,AST/Views}.jet`, `JetSema/{BodyFlatten,Statements/*,Expressions/{Control,Conversions,Operators,Constructors,Lambdas,FactReads,CallFacts}}.jet` | O(1) dense `body.node_index`, consuming `body_pack_kind`/`stmt`, zero-copy `BodyFlatten`/`Views`/`Control`/`Lambdas`, ~280 `types_view` + 16 `expr_expected` | Top `alloc`/`free`/`drop`/`mem_move`/`rt_text_bytes_copy` callers | `-15-25%` on `sema.bodies` & `BodyFlatten` | **`sema.bodies` `-4.4%` (`b40`), `mem_move` `-5.6%`, `jet_ir_drop_67dc` `-5.5%`; `body.node_index` regressed `+19.2%` -> fix in W14** |
| **13D** | `JetSema/{Scopes,Calls/*}.jet`, `JetIR/{VerifyOwn,Build,Opt,BuildMerge}.jet`, `JetFoundation/AST/Names.jet` | Pure POD `I64` `VerifyOwn` (`SlotFacts`/`Result3`), packed hash tags (`Scopes`/`Names`), `#run` `RUNTIME_TAKES_INDEX`, parallel `drop_lists` & `BuildMerge`, 174 `types_view` + 17 `expr_expected` | `jet_rt_string_eq` `2.30%`, `VerifyOwn` `2.5%`, `drop_lists` `1.2x` scaling, `ir.merge` `210ms` | `-20-35%` on `VerifyOwn`, `ir.merge`, `drop_lists`, `Calls` | **`verify_own` `-26.3%` (`b40`) / `-13.9%` (`JetCLI`); `drop_lists` `-35.4%` (`b40`) / `-33.4%` (`JetCLI`); `merge.group` `-41.7%`; `string_eq` `-4.1%`; `names.name_insert` byte-push loop regressed -> revert to `extend` in W14** |

### Updated Live Empirical Bottleneck Map (Post-Wave-13: `Compiler/JetCLI` `35.43s`, `b40` `5.22s` T20 / `32.01s` T1)
1. **`sema.finalize` is now #1 on BOTH workloads:** **`15.37s` (`43.4%` of `JetCLI`)** and **`17.17s` (`53.7%` of `b40` T1)**!
   - Inside `JetCLI`'s `15.37s` `sema.finalize`: `sema.bodies` (`5.07s`), `comptime.body.dirty` + `comptime.body.run` (`~5.1s`!), `sema.effects` (`1.76s`), `comptime.rule_targets.materialize` (`1.05s`), `sema.side` (`0.86s`), `sema.bodies.owners.before` + `owners` + `dirty` + `recheck` + `pass_open` (`~2.5s`).
2. **Remaining `comptime` on `JetCLI`: `6.49s` (`18.3%`)** (`comptime.body.run` `3.08s`, `comptime.eval` `2.24s`, `comptime.body.dirty` `2.13s`, `comptime.build` `1.33s`).
3. **Backend on `JetCLI`: `6.00s` (`16.9%`)** (`ir.build` `2.85s`, `O0`/`verify_own` `1.48s`, `native.link` `0.64s`, `ir.x64` `0.53s`, `ir.object` `0.50s`).
4. **Why `b40` T1 is still `32.0s` (`10.2k LOC/s/thread`):** Micro-optimizing the legacy `AST/Views -> TExpr -> BodyFlatten -> BodyTree -> IRBuilder -> VerifyOwn` pipeline hits diminishing returns (~2-5% per wave). The real **2x-5x single-thread leap** requires activating the **1.3 MB flat SoA `Sema/Walk -> JetIR/Machine` direct core (`#6793`)** + **bulk per-phase arenas** + **attacking the `~8.5s` `comptime.body.run/dirty` & `rule_targets` overhead inside `JetCLI`**!

### Wave 14 — Per-Phase Bulk Arenas + Complete `TExpr` Retirement + `comptime` Body/Dirty Pipeline
- **Scope:**
  1. **Per-phase bulk arena (`#Context(allocator: ...)` / bump `Region`)** across `Sema/BodyPasses`, `IR/Build`, and `Register` (currently used at literally 1 call site in the entire compiler!) -> wipe out the remaining `alloc_slab_take` / `jet_rt_alloc_value_8` / `jet_rt_free_8` / `drop_glue` overhead (`~15%` of CPU).
  2. **Finish retiring legacy `TExpr` + delete `BodyFlatten`** (emit `.Flat` `NodeKind` directly everywhere in Sema, removing an entire tree copy + flatten pass).
  3. **Attack remaining `comptime` on `Compiler/JetCLI`** (`comptime.body.run` `3.67s`, `comptime.body.dirty` `2.04s`, `comptime.prefetch`/`rule_targets` `2.24s` — guided by post-Wave-13 profile).
  4. **Eliminate `native.link` serial bottleneck** (`404ms` T20 vs `591ms` T1 = only `1.5x` scaling on 20 threads!).
- **Expected gain:** `Compiler/JetCLI` **`~28s -> ~16-20s`**; `b40` T20 **`~4.0s -> ~2.5-3.0s` (~110-130k LOC/s)**; `b40` T1 **`~24s -> ~14-18s` (~18-23k LOC/s/thread)**.

### Wave 15 — Activate & Complete the Flat SoA Direct Core (`Sema/Walk` -> `JetIR/Machine`, `#6793` / `#5479 c8`)
- **Why this is the true 3x-10x architectural leap:**
  - The repo ALREADY contains **944 KB of flat SoA `Compiler/JetSema/Source/Sema/Walk/*`** + **364 KB of flat `Compiler/JetIR/Source/Machine/*`** + `Compiler/JetIR/Source/Join.jet`, currently gated off (`walk_lending == ""`, `retained_selection_enabled = false`) and only tested via `WalkComparison.fixture`.
  - Enabling `Walk` for ordinary function bodies bypasses `AST/Views -> TExpr -> BodyFlatten -> BodyTree -> IRBuilder -> VerifyOwn -> X64Select` in one linear pass over flat SoA columns!
- **Scope:** Close parity gaps exposed by `WalkComparison.fixture`, enable `Walk` + `Join` on eligible functions at O0 (keeping exact diagnostics/I9 parity with fallback for unsupported constructs), and iterate coverage toward 90%+ of real code.
- **Expected gain:** **2x-5x** jump on `sema.bodies` + `ir.build` + `verify_own` (`b40` T1 **`~16s -> ~4-7s` = `45k-80k LOC/s/thread`**, `b40` T20 **`~2.7s -> ~0.8-1.3s` = `250k-400k LOC/s`**, `Compiler/JetCLI` **`~18s -> ~7-10s`**).

### Wave 16 — SIMD Lexer (`#5910 c6`) + Parallel Intra-File Parse (`#6796`) + Shared O0 Generics (`#6797`) + PGO/Hot-Text Layout (`#5479`)
- **Scope:**
  1. SIMD vectorized lexer + parallel intra-file chunked lex/parse (lifts `load` from `240k LOC/s/thread` toward `2M+ LOC/s/thread`).
  2. Shared generic codegen at O0 (`#6797`, eliminating duplicate monomorphization compile work).
  3. Refresh `Compiler/JetCLI/hot-text.list` & PGO hot/cold function ordering on the self-hosted `jet` binary.
- **Expected gain:** Pushes T20 toward **`500k-1M+ LOC/s`** and single-thread toward **`100k-300k+ LOC/s/thread`**, setting up the final architectural leaps (Ballot items from `2026-11-13-compile-speed-beyond-the-plan.md`: AST-less ordinary parsing, linear-time checking, OS mmap/no-free arenas) needed to approach the **6.5M LOC/s/thread** ceiling.

---

## Ideas / Backlog Park (Never Lose)
- Fix latent `BodyPasses.jet` guard-hoisting safely (re-introduce ONLY `#Context` hoisting and `stream_checkout` lazy `light.copy()` without holding `Shared.guard_read()` across `Condition.wait`/`#Task(.Group)`).
- Fix 3 pre-existing `JetIR/Tests` `trait_ref: Val(String)` -> `SymbolID` compile errors and 2 pre-existing `JetIR` unit test failures (`compact probes` `binary_chain_level` checking `op != .And` before `ty2`, and `IncrementalX64.jet:1340` `reading a function`).
- Inline 2-instruction `String` clone fast path in `X64Select.jet` for inline (<=23B) and static literals (`0xC0..0xD7` / `0x90` owner 0).
- Allow non-`Close` aggregate drops past post-call polls in `OptStops.jet`.
- Priority #3 verified Tower card closures (`#6966` + speed cards) once close gates pass.
