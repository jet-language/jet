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
| **Wave 13** | `e252d259e48` | 4-worker wave + `Shared.jet` read/edit race fix: **13A** killed `O(N^2)` `comptime.load` bomb (`x64_inc_precompute_module` once + 8B `I64` `x64_hmix_bytes` + parallel precompute/encode); **13B** true `.text.cold` splitting (`Emission`/`X64Select`/`Object`/`StaticLink`), shared `cleanup_leave`, straight-line `X64Patch`; **13C** `Body`/`Views`/`BodyFlatten`/`Lambdas`/`Control`/`Statements` zero-copy (~280 `types_view` + 16 `expr_expected`); **13D** pure POD `I64` `VerifyOwn` (`SlotFacts`/`Result3`), packed hash tags (`Scopes`/`Names`), `#run` `RUNTIME_TAKES_INDEX`, parallel `drop_lists` & `BuildMerge`, 174 `types_view` + 17 `expr_expected` in `Calls/*` | **`5,221ms`** vs `5,334ms` paired (`-2.1%`; `O0 -26.4%`, `verify_own -26.3%`, `drop_lists -35.4%`, `merge.group -41.7%`, `sema.bodies -4.4%`, `x64.select -4.3%`) | **`32.01s` (`10.2k`)** | **`35.43s` (`31.3k`, `-33.6%` / `-17.91s` / `1.51x`!!); `comptime.load`: `19.38s -> 0.75s` (`-96.1%` / `25.8x`!); Release `-O2` self-host `63s -> 45s` (`-28.6%`!)** | **`381,150`** (`jet_ir_stop_poll -13.3%`, `mem_move -5.6%`, `string_hash -5.6%`; flagged `names.name_insert` & `body.node_index` micro-regressions for W14 fix) | **`111.91 MB` hot** (`-74.81 MB` = **`-40.1%`**) + **`75.23 MB` `.text.cold`** (`99.5%` `cleanup_enter`, `99.9%` `string_drop`, `100%` `stop_turn` moved cold!) | Complete & Promoted |
| **Wave 14** | `c697a6ed62e` | 4-worker wave: **14A** O(1) precomputed `drop_acts` in `Copy.jet` (killed 11.11% `acts_when_dropped_walk` bomb), live-carrier refcount `ALLOC_USER_ANY` in `Alloc.jet`, reverted W13 `name_insert` & `node_index` regressions, deadlock-free `BodyPasses` hoisting + zero-copy `stream_checkout`; **14B** restored dropped 571 MB `carried_staging` across comptime waves, parallel `pack_reads`/`unpack_reads`, merged `before`/`after` dirty rechecks without `pass_open` thrash, O(1) `role_fillers` index; **14C** fixed `StaticLink` `list_extend` buffer-clobbering + parallel `link_collect`/`link_heat`, rewrote `Opt.facts_refill` & `X64Alloc.x64_reads_into`, `[I64]` `OptLocalBox`, zero-copy `Effects/Checks` + `CoreReach`; **14D** Wave 15 `Sema/Walk -> JetIR/Machine` 4-bypass blueprint | **`4,652ms`** vs `4,986ms` paired (**`-6.69%`**, `70.1k LOC/s`; `sema.finalize -12.3%`, `sema.bodies -7.0%`, `sema.effects -4.6%`, `native.link -3.5%`, `sema.side -40.6%`) | **`30.05s` (`10.9k`, `-6.1%`)** | **`29.69s` (`37.4k`, `-14.6%` / `-5.07s` vs W13 — sub-30s!! `-45.2%` / `1.83x` cumulative!!); `sema.finalize -27.4%` (`-4.18s`), `comptime.body.dirty -46.8%`, `rule_targets -57.4%`, `sema.side -51.1%`; Release `-O2` self-host `45s -> 40s`!** | **`359,744`** (**`-5.62%`** vs W13, **`-24.8%`** cum.; `name_insert -60.9%`, `alloc_grow_carrier -28.8%`, `node_index -22.8%`, `move_enter_at -22.4%`) | `111.9 MB` hot + `75.2 MB` cold | Complete & Promoted |
| **Wave 15A–D + 16A + 17A + 17B** | `a429d046df1` | 4-stage self-hosted `-O2` mega-wave: **15A–D** live end-to-end flat SoA `Sema/Walk -> JetIR/Machine` direct core (`JET_KEEP_DIRECT=1` opt-in while expanding coverage from 2% -> 60%+): fixed `jet_int_owned_to_i64` route, `CoreReach` `core_kept` liveness, T1 `x64_retire_body`, shared zero-copy `CoreKept.trees` (`-4.7 GB` RAM), `kept_index_fill` (`-3.1s`, peak RSS `11.1 -> 3.9 GB`), hoisted `JoinWorkspace` feed; **16A** persistent warm sealed comptime replica pool, parallel `SHM_LOAD` catch-up, clean `STOP` reuse, `PackedConstTemplate`, `Values` row caches; **17A** `RANGE_LENGTH_MAX=2^48`, `from_i64` range tracking, `#drop<...>` `OptStops.plain2`, `single_chunk` strip-mining, anti-bloat `OptInline` caps (`jet_core.o 244 -> 202 MB`, `jet_runtime.wasm 7.8 -> 5.5 MB`), `OptSimplify` buffer reuse & power-of-2 `opt_common`; **17B** `#run` lexer tables, packed `I64` keyword hash, 8B SWAR scanning, native `I64` integer parser | **`5,824.9ms`** vs `5,996.2ms` paired (**`-2.86%`**, faster 3/3 rounds; live `JET_KEEP_DIRECT=1`: `6.354s`, T1==T20 SHA-256 parity `True`) | **`31.04s`** (default) / **`31.26s`** (`JET_KEEP_DIRECT=1`, T1==T20 parity `True`) | **`29.252s`** vs `31.428s` paired (**`-2.18s` / `-6.92%`!!**); Release `-O2` self-host **`40s -> 39s`**, `runtime-pack` **`120s -> 104.6s` (`-13%`)** | — | `jet_core.o` **`202 MB` (`-17.2%`)**, `wasm` **`5.5 MB` (`-29.5%`)**, `jet` `999 MB` | Complete & Promoted |
| **Wave 15E + 16B + 16C + 17C** | *(landing)* | 4-worker wave: **15E** `Walk -> Machine` scalar dispatch hoisting (`FromRows`/`FromCalls`), `[T]{...}` lists, `NODE_PATTERN` fix, `STMT_GUARD`, per-row `KeepValues` gate (`const_ok`/`default_ok`), zero-copy `CoreFacts`; **16B** eliminated 55,157 per-body `#Task(.Group)` spawns under default-on `keep_going` in `BodyPasses.jet` (20 worker-level stop guards); **16C** lifted comptime `6`-worker/`16`-item cap (`12` workers, min `1`), parallel `#Rule` batches + 4096-round lockstep pure host calls, `scopes.base_binding_count` site capture, parallel `rule_targets`/precheck/prefetch; **17C** O(V+E) `EffectStorageReachIndex`, zero-alloc `effect_record_implicit_type_ro`, parallel `effect_run_node_aux_checks`, parallel `registration_foreign_codecs` + canonical nominals | **`5,908.2ms`** vs `6,080.4ms` paired (**`-2.83%`**, faster 3/3 rounds; `4,825ms` internal trace span -> exposed **`1.25s`** untraced exit gap!) | **`31.21s`** (default) / **`31.52s`** (`JET_KEEP_DIRECT=1`, T1==T20 SHA-256 parity `True`) | **`30.205s`** vs `31.647s` paired (**`-1.44s` / `-4.56%`**; `sema.bodies -302ms`, `sema.effects -140ms`, `register -69ms`, `rule_targets -41ms`; Release `-O2` self-host **`39s -> 37s`**!) | — | `jet` **`954 MB` (`-45 MB`)** | Complete & Promoted |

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

### Wave 14 (COMPLETED — Measured vs Expected)
- **Scope delivered across 4 parallel Neon workers:**
  1. **14A (`Copy`, `Names`, `Body`, `Alloc`, `BodyPasses`):** Precomputed O(1) `drop_acts` in 8B `TypeFacts` (killing the `11.11%` `acts_when_dropped_walk` exponential bug), atomic live-carrier refcount `ALLOC_USER_ANY` in `Alloc.jet`, reverted W13 `name_insert`/`node_index` regressions, deadlock-free `BodyPasses` hoisting + zero-copy `stream_checkout`.
  2. **14B (`BodyComptime`, `Pipeline`, `BodyRequests`, `LocalSplice`, `Finalize`):** Restored dropped 571 MB `carried_staging` between comptime waves, parallelized `pack_reads`/`unpack_reads`, merged `before`/`after` dirty owner rechecks without `pass_open` thrash, replaced 1,733-module `core_role_functions` scans with O(1) `role_fillers`.
  3. **14C (`StaticLink`, `Opt`, `X64Alloc`, `OptLocalBox`, `Effects/Checks`, `CoreReach`):** Fixed `list_extend` buffer-clobbering in `link_append_range` + parallel `link_collect`/`link_heat`, rewrote `facts_refill` & `x64_reads_into` + reused 12 scratch buffers, `[I64]` `OptLocalBox`, zero-copy `Effects/Checks` + parallel `effect_solve_touches`, zero-copy `CoreReach`.
  4. **14D (Recon):** Completed exact 4-bypass architectural blueprint for Wave 15 (`Sema/Walk -> JetIR/Machine`).
- **Measured gain:** **`Compiler/JetCLI` O0 `34.76s -> 29.69s` (`-5.07s` / `-14.6%`, sub-30s!!)**; **Release `-O2` self-host `45s -> 40s` (`-11.1%`)**; **`b40` T20 `4,986ms -> 4,652ms` (`-6.69%`, `70.1k LOC/s`)**; **`b40` T1 `32.01s -> 30.05s` (`-6.1%`, `10.9k LOC/s/thread`)**; `b40` 8kHz CPU samples `-5.62%` (`-24.8%` cum.). T1==T20 SHA-256 parity + incremental ratchet (`edit1=1066ms`) + all unit tests PASS.

### Wave 15A–D + 16A + 17A + 17B (COMPLETED & PROMOTED)
- **Measured gain:**
  - **`Compiler/JetCLI` O0 T20:** `31.428s -> 29.252s` (**`-2.18s` / `-6.92%`** paired; **`-46.0%`** cumulative vs `54.22s`).
  - **Release `-O2` self-host:** `40s -> 39s`; `runtime-pack` **`120s -> 104.6s` (`-13%`)**; `jet` binary **`1,095.7 MB -> 998.7 MB` (`-97 MB`)**; `jet_core.o` **`244 -> 202 MB`**; `jet_runtime.wasm` **`7.8 -> 5.5 MB`**.
  - **`b40` O0 T20 (3 alternating rounds):** `5,996.2ms -> 5,824.9ms` (**`-2.86%`**, faster 3/3 rounds); live `JET_KEEP_DIRECT=1` **`6.354s`** (down from `9.81s`, peak RSS `11.1 -> 3.9 GB`, T1==T20 SHA-256 parity `True`, exact stdout parity).
  - **Gates:** 4-stage self-hosted `-O2` bootstrap, T1==T20 SHA-256 parity (default + `JET_KEEP_DIRECT=1`), `IncrementalRatchet.jet --check --b40` PASS (`edit1=1050ms`, `edit2=1328ms`, `unchanged=488ms`, 4/4 `#6966` traps), `JetIR/Source` zero new failures vs W14, `OwnedTraits` 7/7, `JetLexer` 53/53, `JetEval` 8/8, `jet check Compiler/JetCLI` 0 errors.

### Active Next Mega-Wave (4 Parallel Disjoint Workers — Targeting `29.25s -> ~13–15s` `Compiler/JetCLI` & `b40` 2x–3x Leap)
Exact measured `Compiler/JetCLI` O0 T20 (`29.25s`) breakdown driving this wave:
- `comptime` total: **`~10.9s` (`37.3%`)** (`eval 6.58s` + `body.dirty 1.82s` + `precheck 0.91s` + `prefetch 0.81s` + `rule_targets 0.75s`)
- `ir.build` (`2.75s`) + `ir.opt O0` (`1.46s`, `verify_own 1.24s`) + `ir.x64` (`0.52s`) = **`4.73s` (`16.2%`)**
- `sema.bodies`: **`4.29s` (`14.7%`)** (55,157 per-body `#Task(.Group)` + `#Task` spawns under default-on `keep_going`!)
- `sema.effects`: **`3.46s` (`11.8%`)** (`storage_touches 0.89s`, `nodes.parallel 0.59s`, `collect 0.55s`, `implicit 0.53s`)
- `register`: **`2.11s` (`7.2%`)** (`pre_ast.providers 0.48s`)

| Track | Disjoint Owned Files | Structural Root Fix | Empirical Proof / Expected Gain |
|---|---|---|---|
| **Wave 15E** (`Walk -> Machine` 60–85%+ Coverage) | `Sema/Walk/{Keep,KeepValues,Facts}.jet`, `Sema/Finalize.jet`, `JetIR/Machine/{FromRows,FromCalls}.jet`, `JetIR/Join.jet` | Support `Int`/sized-word/`Char`/`Bool` literal `STMT_MATCH` arms (unlocks `settle_numbers` + `match_shapes` = 3,696 huge functions / ~45% of `b40` + thousands of `JetCLI` fns); fix `KeepValues` so an unsupported `#run` constant skips only that body instead of aborting `core_kept` (`walk_dirty` `+15s` fallback on `JetCLI`); eliminate `ASTTables` copy in `core_kept` + fast `core_facts` | Lifts `JET_KEEP_DIRECT=1` coverage `2% -> 55–70%+` on `b40` and enables live `JET_KEEP_DIRECT=1` on `JetCLI`; targets `-2–4s` on `JetCLI` and `2x–3x` on `b40` |
| **Wave 16B** (Kill 55,157-Fiber `keep_going` Storm) | `Sema/BodyPasses.jet` | Replace per-body `#Task(.Group)` + `#Task` + dummy `ScopeTable` in `stream_check` & `check_body_part_claims` under default-on `keep_going` with worker-level stop capture + single-ticket fallback ONLY if a worker actually stops (`55,157 -> 20` fibers on `JetCLI`, `14,477 -> 20` on `b40`!) | Directly targets `sema.bodies` (`4.29s` on `JetCLI`, `~2s` on `b40`) with 100% identical stop-packet semantics (`-1.5–2.5s` `JetCLI`, `-15–25%` `b40`) |
| **Wave 16C** (`comptime` `10.9s` Demolition) | `JetDriver/Driver/Pipeline.jet`, `JetEval/IR/Native.jet`, `JetSema/Comptime/BodyRequests.jet` | Lift `ways` cap (`6 -> 16`, min `16 -> 2` per worker) in `comptime_flush_items`, parallelize `comptime_rule_argument` (`RouteTable`/`StaticRoutes`) items in `comptime_wave` + `Native.batch_wave`, parallelize `rule_targets` + reduce `comptime.body.dirty`/`precheck`/`prefetch` overhead | Directly targets the **`10.9s` #1 bottleneck** on `JetCLI` (`-4–6s` wall!) |
| **Wave 17C** (`sema.effects` `3.46s` + `register` `2.11s`) | `Sema/Effects/Checks.jet`, `Sema/Registration/Items.jet` | Parallelize `effect_run_node_aux_checks` + eliminate redundant walks/allocations in `storage_touches` (`0.89s`), `implicit` (`0.53s`), `collect` (`0.55s`), `nodes.parallel` (`0.59s`), and `register.pre_ast.providers` (`0.48s`) | Directly targets `5.57s` combined (`-1.5–2.5s` `JetCLI`) |

### Wave 18 — Flip `JET_KEEP_DIRECT` Default ON + Bulk Scratch Arenas + Copy-and-Patch O0 (`#6795`) -> Sub-10s `Compiler/JetCLI`
- Expand `Walk -> Machine` to `Map` + local lambdas + `impl Trait` (85%+ coverage) and flip `JET_KEEP_DIRECT` default ON once strictly faster than legacy on BOTH `b40` and `Compiler/JetCLI`.
- Wire `#Context(allocator: context.scratch)` bulk bump arenas in pure-scratch compiler passes + Copy-and-Patch O0 (`#6795`) + shared O0 generics (`#6797`) + intra-file parallel lex/parse (`#6796`).
- **Expected gain:** Sub-10s `Compiler/JetCLI` O0 (`>110k LOC/s`) and `b40` `<2s` T20 (`>160k–400k LOC/s`), setting up the final architectural leaps toward the **6.5M LOC/s/thread** ceiling.

---

## Ideas / Backlog Park (Never Lose)
- Fix latent `BodyPasses.jet` guard-hoisting safely (re-introduce ONLY `#Context` hoisting and `stream_checkout` lazy `light.copy()` without holding `Shared.guard_read()` across `Condition.wait`/`#Task(.Group)`).
- Fix 3 pre-existing `JetIR/Tests` `trait_ref: Val(String)` -> `SymbolID` compile errors and 2 pre-existing `JetIR` unit test failures (`compact probes` `binary_chain_level` checking `op != .And` before `ty2`, and `IncrementalX64.jet:1340` `reading a function`).
- Inline 2-instruction `String` clone fast path in `X64Select.jet` for inline (<=23B) and static literals (`0xC0..0xD7` / `0x90` owner 0).
- Allow non-`Close` aggregate drops past post-call polls in `OptStops.jet`.
- Priority #3 verified Tower card closures (`#6966` + speed cards) once close gates pass.
