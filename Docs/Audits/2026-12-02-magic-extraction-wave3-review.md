# Design Review: Compiler Magic Extraction Wave 3 (`JetIR/Build*.jet` → Generic `Core/`)

- **Date:** 2026-12-02
- **Scope:** Replace bespoke `Compiler/JetIR/Source/Build*.jet` container and library-pattern lowering passes (12,683 LOC across 13 files + 7,631 LOC `BuildRoutes.jet` = **20,314 LOC**) with generic `Core/` implementations built on `Core/Mem` raw-memory primitives and vetted `#Unsafe` seams, preserving I9 parity (O0/O1/O2/comptime/web) and the `Jet/peer < 1.00` performance floor.
- **Verdict:** **PROCEED IN 4 SUB-WAVES (`3.0` → `3A` → `3B` → `3C`) AFTER PREREQUISITE MEMORY SEAMS & OWNER BALLOT.** Naive deletion of the 14 listed files will break compilation and regress peer-floor benchmarks on 6 concrete blockers uncovered in live code. Two files (`BuildSentry.jet` and the core control-flow unwind half of `BuildTransact.jet`) **must NOT be deleted**.

---

## 1. Strongest Existing Solutions (Primary Sources)

1. **Rust `alloc` + `core::ptr` (`RawVec<T>`, `HashMap`, `BTreeMap`, `BinaryHeap`, `Iterator`)**: Zero container lowering in `rustc`; all stdlib collections are ordinary generic structs over 4 unsafe primitives (`align_of`, `ptr::write`, `ptr::read`, `drop_in_place`) plus `Drop` and `Clone`. Monomorphized iterator adapters (`Map`, `Filter`, `Zip`) inline cleanly to zero-overhead loops (beating boxed runtime iterators by 5–20×).
2. **Swift `ManagedBuffer<Header, Element>` + `isKnownUniquelyReferenced`**: Value-semantic COW containers (`Array`, `Dictionary`, `Set`) live in the Swift stdlib with a **single heap allocation** (header + inline elements + optional hash trailer) and automatic refcounted retain/release/deinit — avoiding the 2-allocation tax of wrapping nested arrays.
3. **Zig `std.ArrayList` / `std.HashMap` / `std.PriorityQueue`**: 100% generic stdlib code over `@sizeOf`/`@alignOf` + explicit allocators, with zero compiler special cases and direct machine-ceiling performance.

---

## 2. Adversarial Attack: 6 Concrete Blockers Caught in Live Code

1. **BLOCKER 1 — `BuildSentry.jet` (574 LOC) and core `BuildTransact.jet` (~660 LOC) are misclassified:**
   - `BuildSentry.jet` is NOT a library container — it IS the `#Unsafe("audit")` gate and `Core/Mem` raw-memory intrinsic lowering engine (`alloc_raw`, `free_raw`, `copy`, `fill`, `volatile_*`, `mapped`) that Wave 3 itself depends on. **Must stay in `Compiler/JetIR/`.**
   - `BuildTransact.jet` (993 LOC) mixes ~330 LOC of `#Transact` handle/hook list lowering with ~660 LOC of core language control-flow & scope unwinding (`#Shield`, `defer`, `#Live`, `#Context`, `#ContextKey`, `ir_tx_unwind`, `ir_tx_leave_scopes`, `ir_return_slot`). Split core unwinding into `BuildScopes.jet` before extracting the `#Transact` hook list!
   - `BuildLazy.jet` (2,795 LOC) mixes 4 subsystems: shared runtime descriptor/thunk factory (`:1-578`), `Iter<T>` lowering (`:579-1442, 2085-2223`), `String.lines`/`split`/file loop fast paths (`:1443-2084`), and `Shared<T>`/`Cell<T>` (`:2224-2795`, 572 LOC). Split `BuildShared.jet` + `BuildRuntimeMeta.jet` before retiring `Iter<T>`!
   - `BuildMemo.jet` (247 LOC) is a compiler function-prologue/epilogue transform keying on args + `TEffectFacts.context`; only its backing LRU store moves to `Core/Collections/Cache.jet`.
2. **BLOCKER 2 — `Close` structs cannot be copied (`Sema/Ownership/Copy.jet:982, 1233`):**
   - Any struct implementing `Close` is rejected on `.copy()` / implicit clone (`E0211`), while a non-`Close` struct holding `mem.Ptr<U8>` leaks or double-frees on memberwise copy (`BuildTypes.jet:720-724`).
   - Generic value-semantic COW containers (`Map`, `Set`, `Rank`, `Slots`, `PriorityQueue`) CANNOT own raw pointers directly without either: (a) a vetted internal `Core/Mem` single-allocation COW buffer primitive (`RawCowBuf<H, E>` hooked into refcount retain/release — zero new language syntax, I8-compliant, mirrors Swift's `ManagedBuffer`), OR (b) an owner-ratified `Clone` trait.
   - Note: `PriorityQueue<T>`, `Queue<T>`, and `Cache<K,V>` can already wrap `[T]` + `[T].swap` cleanly with zero raw-pointer overhead!
3. **BLOCKER 3 — 4 missing `Core/Mem` uninitialized-memory intrinsics (`BuildExpr.jet:1870-1886, 3262-3273, 8391-8405`):**
   - `ptr.* = val` calls `ir_assign_at(..., initializing: false)`, which runs `Close` + `Drop` on garbage bytes in freshly allocated memory!
   - Missing primitives: `__type_align<T>()`, `__ptr_write_uninit<T>(ptr, val)`, `__ptr_read_move<T>(ptr) -> T`, and `__ptr_drop_in_place<T>(ptr)`. All 4 must live inside `Core/Mem/Mem.jet` to preserve `policy.memory: .Kernel(["Mem"])` (`Core/package.jet:18`, `E3113`, `memory_kernel_single_home.jet`).
   - Also check `Core/package.jet` layer ordering: `Core/Sync/Sync.jet` is in `prelude` and uses `[K:V]` maps, so `Map` must live in `prelude` (or `core.sync` moves to `data`).
4. **BLOCKER 4 — Zero-overhead hashing & 1-word enum bitsets (Peer-Floor Gate `Jet/peer < 1.00`):**
   - `Compiler/Prelude/Traits.jet` has NO `Hashable` trait; `BuildMaps.jet:82-91` switches at IR time on `Int`/word/`String` keys for O(1) hash trailer vs binary search. Losing O(1) hashing will fail `Wordfreq`, `Datasummary`, `Logreport`, and `jetc` self-host speed.
   - `BuildSets.jet:834-912` uses a 1-word bitset for small fieldless enums (`EnumsetBench`). Replacing it with a 24B heap-allocated `Set<E>` will regress `EnumsetBench` by 10–50×.
   - Requires either an owner-ratified `Hashable` trait vs internal `__hash_key<K>` intrinsic, plus preserving the 1-word enum bitset specialization.
5. **BLOCKER 5 — Deep compiler/runtime couplings:**
   - **`Map<K,V>`:** `[K:V]` literal, `m.get(k)?.field = v` (`BuildExpr.jet:1968`), `ir_map_take_fuses` in-place mutation fusion (`BuildMaps.jet:1761-2020`), `BuildStatic.jet:259,781` frozen comptime maps, and `JetEval/Source/IR/Values.jet:301-325` comptime `Map` transport.
   - **`Slots<T>` / `ID<T>`:** `BuildPools.jet` + `Build.jet:2322-2404` perform 2-pass whole-program ID bit-width narrowing (8/16/32/64-bit) & generation/lineage elision asserted directly by `Tests/Cases/PoolLayout` and `jet inspect decisions` (`InspectDecisions.jet:39`).
   - **`Channel<T>`:** `BuildChannels.jet:32-109` (`ir_carries_sender`) recursively inspects arbitrary closure/struct types at compile time for the scheduler deadlock ledger, and `select` lowers wait tables (`ir_select_wait`).
   - **Variadic `zip(a:, b:, c:)`:** 2-arg `a.zip(b)` / `zip_pad` / `zip_short` / `unzip` move to generic `Core/` iterators; N-arg labeled `zip(a:, b:, c:)` desugars thinly into nested 2-arg zips.
   - **Cold compile throughput:** `BuildCore.jet:11` skips generic functions in precompiled Core; monomorphizing large generic containers must be benchmarked on `CompileThroughput`, `HelloCompile`, and `SelfhostRun`.

---

## 3. Owner Ballot Required Before Building (`D-MAGIC-W3-SEAMS1`)

1. **Re-scope non-container files:** Keep `BuildSentry.jet` (`#Unsafe`/memory kernel) and `BuildScopes.jet` (split out of `BuildTransact.jet` for `#Shield`/`defer`/`#Live`/`#Context`/unwind) in `Compiler/JetIR/`, extracting only `#Transact` hook-list & `#Memo` LRU store.
2. **COW container memory seam:** Approve internal `Core/Mem` counted COW buffer primitive (`RawCowBuf<H, E>`, zero new language syntax, satisfies I8) vs adding a public `Clone` trait / copyable-`Close` rule.
3. **Key hashing for `Map<K,V>` / `Set<T>`:** Approve compiler-internal key-hash intrinsic (preserving `Comparable`-only bounds) vs adding a public `Hashable` trait to `Compiler/Prelude/Traits.jet`.
4. **Layout specializations (`PoolLayout` & `EnumsetBench`):** Decide whether to preserve whole-program `ID<T>` narrowing (`PoolLayout` / `jet inspect decisions`) and small-enum 1-word `Set<E>` bitsets via thin comptime/layout rules vs standardizing to uniform generic structs.

---

## 4. Sub-Wave Plan (`3.0` → `3C`) & Binding Cutover List

| Sub-Wave | Scope | Disjoint Paths | Key Gate / Perf Focus |
|---|---|---|---|
| **3.0 — Memory Kernel & Monolith Split** | Add `__type_align<T>`, `__ptr_write_uninit<T>`, `__ptr_read_move<T>`, `__ptr_drop_in_place<T>` + `RawCowBuf` (per ballot) inside `Core/Mem/Mem.jet`; split `BuildLazy.jet` → `BuildShared.jet` + `BuildRuntimeMeta.jet`; split `BuildTransact.jet` → `BuildScopes.jet`. | `Core/Mem/Mem.jet`, `Core/Builtins/Builtins.jet`, `Compiler/JetIR/Source/{Build,BuildRoutes,BuildSentry,BuildLazy,BuildShared,BuildRuntimeMeta,BuildTransact,BuildScopes}.jet` | `CoreMemoryFoundations`, `MemoryKernel`, `MemorySafetyFuzz`, `raw_memory_lowering_rows`, `memory_kernel_single_home` |
| **3A — Containers** | (1) `PriorityQueue<T>`, `Queue<T>`, `Cache<K,V>` (move `ir_list_sort_body` cleanly); (2) `Slots<T>`/`ID<T>` (per ballot); (3) `Map<K,V>`, `Set<T>`, `Rank<T>`, `Tally<T>` (incl. `JetEval/Values.jet` + `BuildStatic.jet` + `Core/package.jet` layering). Delete `Build{PriorityQueues,Pools,Maps,Sets}.jet` + `BuildRoutes` container sections + `JetRuntime/Source/Collections.jet`. | `Core/{Prelude,Collections}/`, `Compiler/JetIR/Source/Build{PriorityQueues,Pools,Maps,Sets,Routes,Types,Static}.jet`, `Compiler/JetEval/Source/IR/Values.jet`, `Compiler/JetRuntime/Source/Collections.jet` | `CoreSetFoundations`, `PoolLayout`, `Examples/Collections/*`, O0/O1/O2/comptime/web; **Peer Floor:** `Wordfreq`, `Datasummary`, `Logreport`, `Csvtransform`, `EnumsetBench`, `CompileThroughput`, `SelfhostRun` |
| **3B — Iterators & Channels** | Zero-overhead generic `MapIter`/`FilterIter`/`TakeIter`/`ZipIter` over `Iterator` trait (eliminating boxed `JetIter` heap nodes -> major `StreamBench` win!); move `Channel<T>` typed wrappers into `Core/Tasks/Channel.jet` over untyped scheduler park/wake + minimal `select`/sender-ledger hook. Delete `BuildZip.jet`, `Iter` portion of `BuildLazy.jet`, method/ctor portion of `BuildChannels.jet`, `JetRuntime/Source/Iter*.jet`. | `Core/Collections/{Iter,Zip}.jet`, `Core/Tasks/Channel.jet`, `Compiler/JetIR/Source/Build{Lazy,Zip,Channels,Routes}.jet`, `Compiler/JetRuntime/Source/Iter*.jet` | `ZipFamily`, `ConcurrencyChannelsTiers`, `Examples/Collections/Iterators/*`, `Examples/Concurrency/*`; **Peer Floor:** `StreamBench`, `ConcurrencyService`, `ParallelGrep` |
| **3C — Reactive, Events, Game, Memo & Transact** | Move `Signal`/`Derived`/`Computed`/`Effect` to `Core/Reactive/Reactive.jet`; move `Event`/`Hook`/`DecisionHook`/`AsyncEvent` to `Core/Event/Event.jet`; delete `Build{Reactive,Events,Game}.jet` (coordinate `BuildGame.jet` with Wave 2C); move `#Transact` hook list to `Core/` and `#Memo` LRU store to `Core/Collections/Cache.jet`. Delete `JetRuntime/Source/{Reactive,Events,EventHooks,Memo,MemoStats}.jet`. | `Core/{Reactive,Event,Game}/`, `Compiler/JetIR/Source/Build{Reactive,Events,Game,Memo,Transact,Routes}.jet`, `Compiler/JetRuntime/Source/{Reactive,Events,EventHooks,Memo*}.jet` | `DataMathReactive`, `EventHooks`, `EventObservations`, `SharedTransaction`, `Examples/Concurrency/{EventLifecycle,ShieldCommit}`, `Examples/Memory/Memoize`, `GameFrame`, `WebApp`, `WebWidget` |

### Binding Cutover Checklist
- Every retired `Build*.jet` file deleted completely and its rows removed from `Tests/Guards/raw_memory_lowering_rows.jet`, `Compiler/JetCLI/hot-text.list`, and `Compiler/JetIR/Source/Build{Routes,Types,Expr}.jet`.
- Every retired `JetRuntime/Source/*.jet` file/export deleted and `Tests/Guards/runtime_leaf_exports.jet` + `core_builtins_door.jet` + `memory_kernel_single_home.jet` updated in the same batch.
- Regenerate `Compiler/Prelude/{Intrinsics,Core,CoreTraits}.rows`.
- Strict I9 parity (O0, O1, O2, comptime, web) + targeted close gate + Gauntlet peer-floor check (`Jet/peer < 1.00`, zero regressions) before closing.

---

## Addendum (2026-12-03): Complete 14-file LOC table, 6th blocker, primary sources & `D-MAGIC-W3-SEAMS1` alignment

### A.1 Complete 14-file live `wc -l` LOC inventory (`Compiler/JetIR/Source/Build*.jet` on `dev`, 2026-12-03)

Exact live `wc -l` counts across all 14 `Build*.jet` files targeted by `#7078` (total **20,344 LOC**, +30 LOC vs the 2026-12-02 snapshot):

| # | File | Live LOC | Sub-Wave | Disposition under ratified `D-MAGIC-W3-SEAMS1=A` |
|---:|---|---:|---|---|
| 1 | `Compiler/JetIR/Source/BuildMaps.jet` | 2,985 | 3A | Delete; move `Map<K,V>` to generic `Core/` over `RawTableBuf` + `__hash_key<K>` |
| 2 | `Compiler/JetIR/Source/BuildSets.jet` | 1,172 | 3A | Delete; move `Set<T>`/`Rank`/`Tally` to generic `Core/`, keeping 1-word enum-set bitset layout rule |
| 3 | `Compiler/JetIR/Source/BuildPools.jet` | 1,449 | 3A | Delete; move `Slots<T>`/`ID<T>` to generic `Core/`, preserving `ir_pool_facts` ID width narrowing |
| 4 | `Compiler/JetIR/Source/BuildPriorityQueues.jet` | 728 | 3A | Delete; move `PriorityQueue<T>`/`Queue<T>` to generic `Core/` over `[T]` + `[T].swap` |
| 5 | `Compiler/JetIR/Source/BuildLazy.jet` | 2,795 | 3.0 → 3B | Split `BuildShared.jet` + `BuildRuntimeMeta.jet` in 3.0; retire `Iter<T>` lowering in 3B |
| 6 | `Compiler/JetIR/Source/BuildChannels.jet` | 484 | 3B | Delete typed method/ctor lowering; move `Channel<T>` to `Core/Tasks/Channel.jet`, keep minimal `select`/sender-ledger hook |
| 7 | `Compiler/JetIR/Source/BuildZip.jet` | 322 | 3B | Delete; move 2-arg `ZipIter`/`zip_pad`/`zip_short`/`unzip` to generic `Core/`, thin N-arg desugar |
| 8 | `Compiler/JetIR/Source/BuildMemo.jet` | 247 | 3C | Keep thin function prologue/epilogue transform; extract backing LRU store to `Core/Collections/Cache.jet` |
| 9 | `Compiler/JetIR/Source/BuildReactive.jet` | 322 | 3C | Delete; move `Signal`/`Derived`/`Computed`/`Effect` to generic `Core/Reactive/Reactive.jet` |
| 10 | `Compiler/JetIR/Source/BuildEvents.jet` | 600 | 3C | Delete; move `Event`/`Hook`/`DecisionHook`/`AsyncEvent` to generic `Core/Event/Event.jet` |
| 11 | `Compiler/JetIR/Source/BuildTransact.jet` | 993 | 3.0 → 3C | Split ~660 LOC core control-flow/unwind into retained `BuildScopes.jet` (3.0); move `#Transact` hook list to `Core/` (3C) |
| 12 | `Compiler/JetIR/Source/BuildSentry.jet` | 574 | 3.0 (Retain) | **RETAIN in `Compiler/JetIR/`** — `#Unsafe` gate and `Core/Mem` raw-memory intrinsic lowering engine |
| 13 | `Compiler/JetIR/Source/BuildGame.jet` | 39 | Handed off | **Hand off to `#7077` Wave 2C** per `D-MAGIC-W3-SEAMS1=A` |
| 14 | `Compiler/JetIR/Source/BuildRoutes.jet` | 7,634 | 3A–3C | Retire container, iterator, channel, reactive, event, memo, and transact routing sections incrementally as each subsystem moves |
| — | **Total (14 files)** | **20,344** | — | **12,710 LOC across the 13 non-`BuildRoutes` files + 7,634 LOC in `BuildRoutes.jet`** |

### A.2 BLOCKER 6 — Cross-tier representation & closure-dispatch parity (`JetEval` + `JetWeb`)

The 2026-12-02 review announced 6 concrete blockers in the header and §2 title, while §2 enumerated items 1–5 only. Live `dev` confirms the 6th architectural blocker:

- **BLOCKER 6 — Cross-tier `JetEval` comptime transport and `JetWeb` wasm32 lowering parity for generic containers and closure-bearing hooks:**
  1. **`JetEval` comptime container transport (`Compiler/JetEval/Source/IR/Values.jet:9,164,212-248,279-325`):** `jet_eval_ir_data` decodes host-memory containers directly from compiler-internal `jet_ir` layout helpers (`ir_map_shape` at `:303`, `ir_map_row_hashed` at `:319`, `ir_static_map_order` at `:320`, `ir_list_stride` at `:279,293`, and `ir_handle_row_is` at `:212,223,237`). Moving `Map<K,V>` and `Set<T>` into generic `Core/` structs backed by `RawTableBuf<Header, Elem>` changes their runtime memory representation; `JetEval/Source/IR/Values.jet` and `Compiler/JetIR/Source/BuildStatic.jet:259,781` must decode the new `RawTableBuf` layout in the same Sub-Wave 3A commit, or `#run` comptime maps/sets silently diverge from native tiers (violating I9).
  2. **Closure-bearing hooks & `JetWeb` indirect-call parity (`Compiler/JetIR/Source/BuildRoutes.jet:2229-3126` `ir_call_callback`, `Compiler/JetWeb/Source/Web/Select.jet:70,99,453,1624`, `Compiler/JetWeb/Source/Web/Host.jet:2260-2269`):** Today, collection adapters (`map`/`filter`/`fold`), `#Memo` caches, `#Transact` commit/rollback hooks, `Reactive` (`Computed`/`Effect`), and `Event` listeners dispatch through compiler-generated `ir_call_callback` trampolines (`BuildRoutes.jet:2637`). Moving those containers and hook registries to generic `Core/` code converts callback dispatch into ordinary generic closure / `IROp.CallIndirect` calls across both x86-64 and wasm32 (`JetWeb/Source/Web/Select.jet:99` aggregate return handling, `:453` `.CallIndirect` lowering), and wasm32's single-threaded host (`Host.jet:2266` JSPI suspension, `:2269` `jet_rt_host_parallel: () => 0n`) must preserve identical `Channel`/`Transact`/`Reactive`/`Event` semantics without relying on native-only C runtime leaves. Sub-Waves 3A–3C therefore require explicit comptime + wasm32 (`JetWeb`) parity goldens on every moved type.

### A.3 Primary peer documentation URLs (verified)

- **Rust `alloc` / `core::ptr` / `hashbrown`:**
  - [`core::ptr` — Rust Standard Library](https://doc.rust-lang.org/core/ptr/index.html) (`ptr::write`, `ptr::read`, `ptr::drop_in_place`, alignment and provenance primitives).
  - [`alloc::vec::Vec`](https://doc.rust-lang.org/alloc/vec/struct.Vec.html) and [The Rustonomicon — `RawVec`](https://doc.rust-lang.org/nomicon/vec/vec-raw.html) (single raw buffer abstraction isolating unsafe allocation/deallocation from container logic).
  - [`hashbrown` crate](https://docs.rs/hashbrown/latest/hashbrown/) (SwissTable open-addressing hash map/set implemented in pure generic library code over a single combined control-byte + slot allocation).
- **Zig `std.ArrayList` / `std.HashMap` / `@alignOf`:**
  - [Zig Language Reference — `@alignOf`](https://ziglang.org/documentation/master/#alignOf) and [Zig Standard Library — `std.array_list`](https://ziglang.org/documentation/master/std/#std.array_list) / [`std.hash_map`](https://ziglang.org/documentation/master/std/#std.hash_map) (100% generic stdlib containers over comptime layout intrinsics and explicit allocators with zero compiler lowering).
- **Swift `ManagedBuffer` & stdlib containers:**
  - [Apple Developer Documentation — `ManagedBuffer`](https://developer.apple.com/documentation/swift/managedbuffer) and [`isKnownUniquelyReferenced(_:)`](https://developer.apple.com/documentation/swift/isknownuniquelyreferenced(_:)) (single heap allocation packing a typed `Header` followed by inline `Element` storage).

### A.4 Alignment with ratified `D-MAGIC-W3-SEAMS1=A` (supersedes draft `RawCowBuf` wording)

`D-MAGIC-W3-SEAMS1` has been ratified with **Option A ("Internal buffer and hash helpers, keep fast layouts")**, locking all four seams and superseding the draft `RawCowBuf<H, E>` wording in §2 Blocker 2, §3 item 2, and §4 Sub-Wave 3.0:

1. **Buffer primitive — `RawTableBuf<Header, Elem>` (replaces draft `RawCowBuf<H, E>`):**
   - Because `#7061 c11` (`D-NO-HIDDEN-COPY1=A` / `D-VERDICT-7061-2`) deletes reference counting and copy-on-write on ordinary values in favor of explicit `.copy()`, the single-allocation `Core/Mem/Mem.jet` primitive is **`RawTableBuf<Header, Elem>`** (NOT a refcounted `RawCowBuf<H, E>`).
   - `RawTableBuf<Header, Elem>` packs header, inline entries, and optional hash trailer into one heap block, bridging current `dev` cleanly to **unique-owner eager `.copy()`** inside one memory-kernel home when `#7061 c11` lands, while `Slots.copy()` mints a fresh lineage token.
2. **Compiler boundaries:** Retain `BuildSentry.jet` and split `BuildScopes.jet` (out of `BuildTransact.jet`) in `Compiler/JetIR/`; hand `BuildGame.jet` to `#7077` Wave 2C; extract `#Transact` hook lists and `#Memo` LRU storage to `Core/`.
3. **Key hashing & raw intrinsics:** Add the four private uninitialized-memory intrinsics (`__type_align<T>`, `__ptr_write_uninit<T>`, `__ptr_read_move<T>`, `__ptr_drop_in_place<T>`) plus internal `__hash_key<K>` inside `Core/Mem/Mem.jet` (keeping `Comparable`-only map/set bounds with no new public `Clone` or `Hashable` traits).
4. **Fast layouts preserved:** Keep whole-program `ID<T>` width narrowing and lineage elision (`ir_pool_facts`, `D-POOL-CROSS-ID1=A`, `#7067`, `jet inspect decisions`) and 1-word `Set<E>` enum bitsets via thin layout rules while container logic lives in generic `Core/`.
