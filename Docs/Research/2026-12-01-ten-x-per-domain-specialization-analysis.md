# Exhaustive 10x Per-Domain Specialization Analysis for Jet

**Date:** 2026-12-01  
**Vocabulary:** [Jet vocabulary](../Spec/vocabulary.md).  
**Authorities checked on `dev` (2026-12-01 snapshot):** `Docs/Spec/philosophy.md`, `Docs/Spec/spec.md`, `Docs/Spec/observability.md`, `Docs/Spec/Reference/compiler-speed.md`, `Docs/Spec/Reference/web-backend-wasm.md`, `Docs/Spec/Reference/musl-math-differences.md`, `Compiler/JetFoundation/Data/Syntax/Spellings.jet`, `Compiler/JetFoundation/Data/Syntax/EffectsSurface.jet`, `Compiler/JetParser/Source/Parser/DeclarationMarkers.jet`, `Compiler/JetParser/Source/Parser/Declarations/ItemHeads.jet`, `Compiler/JetParser/Source/Parser/Declarations/Protocols.jet`, `Compiler/Prelude/Markers.jet`, `Compiler/Prelude/Diagnostics.jet`, `Compiler/JetSema/Source/Sema/Calls/Game.jet`, `Compiler/JetSema/Source/Sema/Expressions/FactReads.jet`, `Compiler/JetBackend/Source/X64/InlineAsm.jet`, `Compiler/JetBackend/Source/Image/Loader.jet`, `Compiler/JetRuntime/Source/Authority.jet`, `Compiler/JetCLI/Source/CLI/ProveSolver.jet`, `Compiler/JetWeb/Source/Web/Emit.jet`, `Compiler/JetWasm/Source/Wasm/`, `Core/Effects/Effects.jet`, `Core/Effects/Providers.jet`, `Core/Target/Target.jet`, `Core/Tasks/Tasks.jet`, `Core/Game/Game.jet`, `Core/Data/Arrow.jet`, `Core/DB/Query.jet`, `Core/DB/Engine/Codegen.jet`, `Core/Mem/Mem.jet`, `Core/Compute/Compute.jet`, `Core/Web/Web.jet`, `Core/Compiler/Compiler.jet`, `Core/Math/TrigKernels.jet`, `Core/Crypto/ConstTime.jet`, `Core/Crypto/ExpertCt.jet`, `Examples/LowLevel/LayoutColumnar.jet`, `Examples/LowLevel/InlineAsm.jet`, and `Tests/Cases/S5ColumnarWitness/`.

---

## Executive Premise & Platform Baseline (2026-12-01)

A programming language does not beat entrenched incumbents by being 15% nicer. Teams tolerate decades of C++ build times, Rust borrow-checker ceremonies, Python GIL walls, and Terraform drift because switching costs are enormous. A **10x advantage** is an order-of-magnitude reduction in **defect classes, build/debug cycles, execution latency, memory footprint, or cognitive surface area**—achieved by deleting whole categories of glue code, external toolchains, and runtime hazards.

Jet's architectural bet is that **one unified core**—lexical borrowing (`&`/`^`/`^^`) with zero lifetime annotations, row-polymorphic algebraic effects (`-[...]>`) with sealed whole-program dispatch, `Int` exact arithmetic and `U8`/`I32`/`F64` hardware numerics, `Machine` profiles, compile-time `#run`, data tags (`#Secret`, `#PII`, `#Input`), and first-party tooling (`jet perf`, `jet prove`, `jet debug --replay`)—can specialize deeply into ten distinct domains without shattering into ten incompatible sub-languages.

### Platform Reality & Owner Constraints (Prerequisite Gate)

Before ranking domain levers, four hard facts of the 2026-12-01 `dev` baseline govern what is reachable now versus what is gated on upstream foundations:

1. **Native codegen is x86-64 / Linux / ELF only today.** `Compiler/JetBackend/Source/` contains `X64/`, `OS/Linux.jet`, and `Image/ELF.jet`. Native AArch64 (`#4136`), macOS/Windows native targets (`#525`), and MCU architectures (ARM Thumb / RISC-V) are not yet emitted (`#4136` and `#525` are currently frozen on Tower). Every domain lever below that targets non-Linux or non-x86-64 hardware (Domain 1 multi-arch kernels, Domain 5 cross-OS scripting, Domain 7 MCUs, Domain 9 macOS/Windows desktop GUIs, Domain 10 ARM constant-time crypto) is explicitly gated on unfreezing and landing multi-target native codegen.
2. **Compile speed (30M LOC/s) is a budget target, not a shipped measurement.** `Docs/Spec/Reference/compiler-speed.md` defines the cold compile-speed target and per-phase ns/line budgets; copy-and-patch O0 (`#6795`) is the active architectural lever toward that target. Moreover, by owner order (2026-11-11, `#6966`), **compile caches are off by default** across `jet file.jet`, `jet run`, and `jet build`; any opt-in cache spelling requires an owner ballot.
3. **Several Core modules are thin shells or carry Pillar 5 private-hook debt.** As of 2026-12-01, `Core/Game/Game.jet` is a 25-line shell backed by compiler-owned opaque handles (`Compiler/JetSema/Source/Sema/Calls/Game.jet`), `Core/Data/Arrow.jet` is a 23-line shell, `Core/Mem/Mem.jet` and `Core/DB/Query.jet` rely on private `#Builtin.Role(...)` hooks, `Core/Effects/Providers.jet` exposes only `resolve` on `Network` and three methods on `FileSystem` while `core.files`, `core.net`, and `core.http` bypass `#Effect` providers, and `Core/Compiler/Compiler.jet` (lines 399–446) exposes lex/parse/check/facts/query only—**no public JetIR or codegen API**.
4. **Invariants (`I1`–`I9`) and ratified decisions bind every proposal.** Every new user-typable keyword, marker, or public API requires an owner ballot (`I7`) and must pass the `I8` 1-in/1-out and pairwise orthogonality gates. `D-UI-HOME1=A` (`#6447`) ratified moving UI node trees, windows, and previews out of `Core/` into the first-party `ui` package (`Jetpack/Provider/Batteries/ui/`), keeping only `core.ui.host` in Core. Graphics shaders (`#3027`, `D-GPU-SHADER-SURFACE1`) and related GPU cards (`#4731`, `#5964`) are currently frozen pending owner prioritization.

Throughout this analysis, **hard numbers for future Jet performance are labeled explicitly as targets or aspirations**, never as measured results, and every diagnostic code, marker, and Core path is checked against live `dev`.

---

## Domain 1: Systems Programming, OS Kernels & Drivers

### 1.1 Incumbent Bottlenecks & Strongest Existing Peers

- **C / C++:** Zero type-level distinction between DMA memory, MMIO registers, interrupt contexts, and pageable user memory. Sleeping while holding a spinlock, dereferencing a user pointer without `copy_from_user`, or violating lock-ordering hierarchies are detected only at runtime via `lockdep` or sparse annotations—or in production crashes.
- **Rust (strongest peer):** Rust-for-Linux, `svd2rust`, `tock`, and Fuchsia's `lock_ordering` solve memory safety and register typing, yet still suffer from three friction walls: (a) `Pin<T>` + `unsafe` intrusive-list ergonomics force viral lifetime annotations across kernel subsystems; (b) `async`/alloc/blocking constraints are only partly encoded in the type system (no row-polymorphic effect system to statically forbid `Time.Wait` or `Mem.Alloc` in an IRQ handler); (c) `unsafe` blocks are opaque binary switches—there is no static checking of which specific obligations (`valid_ptr`, `aligned`, `no_alias`) an unsafe block claims or discharges.
- **Zig:** Offers clean comptime and explicit allocators (`std.mem.Allocator`), but provides no static borrow checking, no effect ceilings, and no compile-time lock-rank or IRQ-safety proofs.

### 1.2 What Jet Already Has (2026-12-01 Snapshot)

- **Explicit `#Unsafe("reason")` with structured obligations and runtime sentries:** `#Unsafe` is scoped to blocks/functions (`Spellings.jet:38`, `Markers.jet:383`) with `R0801`–`R0803` runtime sentries and `jet prove` obligation tracking (`Compiler/JetCLI/Source/CLI/ProveSolver.jet`).
- **Explicit cache-line & C-ABI layout control:** `#Layout(c, align(#build.cpu.cache_line))` already parses and resolves `#build.cpu.cache_line` (`Compiler/JetParser/Source/Parser/DeclarationMarkers.jet`, `Compiler/JetSema/Source/Sema/Expressions/FactReads.jet:886`, `Core/Target/Target.jet:20`). Non-`c` first-argument alignment (`#6520`, `D-JAI-LAYOUT1`) is an open extension, not a missing foundation.
- **Typed inline assembly:** `#FFI(asm)` already ships with `{operand}` holes (`Examples/LowLevel/InlineAsm.jet`, `Compiler/JetBackend/Source/X64/InlineAsm.jet`).
- **Effect ceilings and `Machine` profiles:** `-[!Mem.Alloc, !Time.Wait]>` statically denies allocation and blocking across transitive call graphs; `Core/Target/Target.jet` models target machines with `allocator`, `panic`, and `layout` fields.
- **Compile-time layout assertions via `#run`:** `#Pre(#run { T.reflect().layout.size == 64 }, "...")` checks layout invariants at compile time (`Spellings.jet:38`; without `#run`, `#Pre` is a runtime check, and default-layout structs carry no size guarantee until layout rules settle under `#6203`).

### 1.3 Five Concrete 10x Specialization Levers

1. **Interrupt-Safe & Lock-Ordered Effects Without `lockdep` Runtime Overhead**
   - **Mechanism:** An interrupt handler or spinlock critical section carries an effect ceiling `-[!Mem.Alloc, !Time.Wait, !FS, !Net]>`, using Jet's existing negative effect rows. Calling any transitive callee that allocates or sleeps is a compile-time `E0749` error.
   - **Lock-rank ordering via sealed-dispatch facts (library + compiler fact, no new kernel syntax):** Express lock ranks as a library wrapper `Lock<T, Rank: Int>` (inspired by Fuchsia's `lock_ordering`) where `acquire` records a compile-time rank obligation, and extend Jet's sealed whole-program call-graph fact pass (the same pass that verifies effect propagation and closure captures) to reject any static path acquiring rank `M <= N` while holding rank `N`, flagging recursive or dynamic lock graphs with a clear diagnostic.
   - **10x payoff:** Eliminates sleeping-in-atomic bugs and static lock-order inversions at `jet check` time with zero runtime `lockdep` tracking tables.

2. **Hardware-Accurate MMIO Bitfields (`#Layout(bits)` with Access Width & W1C Semantics)**
   - **Mechanism:** Real hardware registers break naive C bitfields because hardware requires fixed bus access widths (e.g., 32-bit aligned `volatile` loads/stores), preserves `reserved` bits as read-as-zero/write-as-zero (or read-modify-write), and includes **write-1-to-clear (`w1c`)** interrupt status bits where naive read-modify-write clears unrelated pending interrupts. Extend `#Layout(bits, access: U32)` (balloted) with field access modes (`ro`, `wo`, `rw`, `w1c`, `reserved`) lowered directly to single-width volatile loads/stores in `JetIR`, matching `svd2rust` and Linux `regmap` safety without code generation.
   - **10x payoff:** Replaces fragile hand-written bitmask macros and generated SVD crates with compiler-verified single-instruction MMIO operations.

3. **Handle-First Kernel Data Structures + Scoped `Pin<T>` Only for Hardware/FFI Boundaries**
   - **Mechanism:** Do **not** conflate handles and pinning. For intrusive kernel collections (process tables, timer wheels, epoll interest lists), generational `Slots<T>` handles eliminate self-referential pointers and `Pin<T>` entirely—a handle stays valid across relocation. Reserve a minimal, explicit `Pin<T>` / non-movable boundary solely for **DMA rings, hardware descriptor tables, and C FFI structs** whose physical address is handed to hardware or external code.
   - **10x payoff:** Removes the viral `Pin<&mut Self>` boilerplate that slows Rust driver development while keeping physical-address stability strict at DMA/FFI boundaries.

4. **Typed Register Classes & Clobber Contracts on `#FFI(asm)`**
   - **Mechanism:** Build on shipped `#FFI(asm)` `{operand}` holes (`Compiler/JetBackend/Source/X64/InlineAsm.jet`) by adding typed operand register classes (`in`, `out`, `inout`, `lateout`, `clobber`, `mem_clobber`, `preserves_flags`) checked against the active `Machine` ISA.
   - **10x payoff:** Eliminates silent ABI/clobber miscompilations across register-allocator changes and makes x86-64/AArch64/RISC-V arch code self-documenting.

5. **`Kernel` `Machine` Profile + Collapsed `#Link(...)` Placement Marker**
   - **Mechanism:** Instead of inventing freestanding compiler flags and three separate ABI markers (`#Section`, `#LinkName`, `#Naked`), express bare-metal/kernel builds as a `Machine` profile (`allocator: None`, `panic: Trap`, `red_zone: false`, `soft_float: true`) and collapse linker-section, symbol-name, and naked-prologue controls into one `#Link(section: ".text.boot", name: "_start", naked: true)` marker (ballot, `I8` collapse).
   - **10x payoff:** Unifies kernel, bootloader, and MCU targets under one `Machine` abstraction instead of ad-hoc linker scripts and flag matrices.

### 1.4 Direct Conflicts, Prerequisites & Surface Flags

- **Multi-arch gate:** Non-x86-64 kernels (AArch64, RISC-V) are gated on unfreezing `#4136` and adding a RISC-V backend.
- **Dynamic lock graphs:** Static lock-rank proofs cannot cover dynamic per-node lock chains (e.g., hand-over-hand B-tree locking or VFS rename locks); those remain runtime-ordered with an explicit `#Unsafe` / dynamic-rank escape.
- **Surface ballots needed:** `#Layout(bits, access: ...)` access-mode semantics, `#Link(...)` collapse, `#Layout(align: ...)` non-`c` support (`#6520`), and explicit `Pin`/non-movable DMA boundary semantics.

---

## Domain 2: Game Engines, Simulation & Real-Time Graphics

### 2.1 Incumbent Bottlenecks & Strongest Existing Peers

- **C++ (Unreal / custom engines):** Slow template-heavy iteration cycles, undefined-behavior memory corruption in gameplay scripts, manual Structure-of-Arrays (SoA) refactors duplicated across dozens of systems, and split shader languages (HLSL/GLSL) with manual CPU/GPU struct-layout synchronization.
- **Rust (Bevy / `rust-gpu`):** ECS ergonomics depend on heavy proc-macro traits; `rust-gpu` faces ecosystem friction around `no_std`, panics, and SPIR-V structured control flow; hot-reloading native Rust gameplay DLLs risks ABI skew and dangling state.
- **Jai / Slang:** Jai pioneers SoA data-oriented ergonomics and fast compile-time iteration without borrow-checked memory safety; Slang pioneers typed modular shaders with autodiff but is not a host systems language.

### 2.2 What Jet Already Has (2026-12-01 Snapshot)

- **`#Layout(columnar)` v1 is already shipped:** `Examples/LowLevel/LayoutColumnar.jet`, `Tests/Cases/S5ColumnarWitness/`, and `Compiler/Prelude/Diagnostics.jet:14688` (`E1105`) ship columnar SoA storage today (`Docs/Spec/spec.md:1742` is stale in listing it as future work).
- **Target `GPU` `Machine` and `GPU` effect:** `Core/Target/Target.jet:239` already models a `GPU` `Machine` (`spirv64`, `allocator: None`, `panic: None`, `cache_line: 128`), and `Core/Effects/Effects.jet:93–99` defines the `GPU` effect.
- **Deterministic math and replay primitives:** `#Scalar` enforces deterministic scalar evaluation; `Core/Math/TrigKernels.jet` documents cross-platform transcendental behavior (`Docs/Spec/Reference/musl-math-differences.md`); `--record` / `jet debug --replay` with RunSync divergence detection is already shipped (`Docs/Spec/observability.md:2008–2050`).
- **Debt to retire:** `Core/Game/Game.jet` is currently a 25-line shell backed by compiler-owned opaque handles (`Compiler/JetSema/Source/Sema/Calls/Game.jet`). Real library ECS and scene systems require retiring those compiler-owned hooks (`#7075` / Pillar 5). Also note that `context.scratch` currently falls back to the heap on overflow and for maps/sets/closures/channels (`Docs/Spec/spec.md:5394–5446`), and `#Persist` only accepts tier-stable scalar literals today (`E0622`, `Docs/Spec/spec.md:577`).

### 2.3 Five Concrete 10x Specialization Levers

1. **Columnar v2: Write Windows, `^self` Methods, Slicing, and Generic Orthogonality**
   - **Mechanism:** Because `#Layout(columnar)` v1 already ships, the actual 10x gap is **Columnar v2**: resolving the four hard semantic interactions so SoA collections compose orthogonally (`I8`): (a) mutable write windows (`in_place` field-column borrows allowing disjoint parallel mutation of `pos` and `vel` columns on the same `Rows`); (b) invoking `^self` methods on a columnar element (choose one canonical law: compiler-synthesized proxy view vs. gather/scatter vs. explicit refusal on non-contiguous borrows); (c) columnar sub-slices; and (d) passing a columnar slice to a generic `fn<T>(xs: ^[T])` (monomorphize over layout or require an explicit view trait).
   - **10x payoff:** Makes AoS-to-SoA transitions a one-line type annotation that composes across generic math and physics code without rewriting loops or breaking borrow checking.

2. **Footprint-Checked Parallel ECS Scheduler (Zero Runtime Archetype-Lock Overhead)**
   - **Mechanism:** Retire `Core/Game/Game.jet`'s opaque compiler handles and build an ECS library over `Rows<T>` / `Slots<T>` where systems declare mutable and read-only field footprints using Jet's existing lexical footprint syntax (`^world.positions`, `&world.velocities`, `Spellings.jet:80`—never inventing `^` inside type arguments). A parallel schedule builder verifies at compile time via footprint disjointness that two systems scheduled in the same wave cannot alias a mutable column, emitting a **new dedicated diagnostic code** (`I4`; never reusing `E1101`, which belongs to concurrent closure capture ownership at `Diagnostics.jet:14596`).
   - **10x payoff:** Turns runtime ECS borrow panics into compile-time schedule verification while generating tight SIMD loops over contiguous columns.

3. **Single-Source Compute & Graphics Shaders (SPIR-V + MSL Only, Explicit `I9` Panic Contract)**
   - **Mechanism:** `#Kernel` currently has a closed mode enum (`KernelMode { Parallel }`). Supporting `#Kernel(.gpu)` and graphics stages (`#Shader(.vertex | .fragment)`, matching `D-GPU-SHADER-SURFACE1` on frozen `#3027`) requires an owner ballot. Crucially, Jet must solve three real shader engineering cliffs:
     - **The `I9` no-panic cliff:** The `GPU` `Machine` has `panic: None`, yet ordinary Jet code uses checked `Int` arithmetic and bounds checks. Every GPU kernel must either discharge all panic obligations statically via `jet prove` (`-[!Panic]>`) or opt into a balloted device-fault ring buffer that reports traps back to the host.
     - **Structured control flow & float semantics:** Reuse the CFG structurizer built for WASM (`Compiler/JetWeb/Source/Web/Emit.jet`) to emit valid structured SPIR-V, and define an explicit `numeric_profile` (ULP bounds, denormal flush-to-zero, NaN propagation) rather than pretending GPU IEEE-754 matches x86-64 bit-for-bit.
     - **Drop DXIL from scope:** Target **SPIR-V** (Vulkan / WebGPU via WGSL translation / DirectX 12 via Shader Model 7 SPIR-V) and **MSL** (Apple Metal) only; DXIL's LLVM 3.7 bitcode ABI is legacy debt.
   - **10x payoff:** Shared structs, exact buffer offsets, and unified debugging across CPU physics and GPU shaders—eliminating the C++/HLSL synchronization tax.

4. **Deterministic Rollback Netcode & Bounded Frame-Arena Enforcement**
   - **Mechanism:** Combine `#Scalar` + `Core/Math/TrigKernels.jet` (cross-platform deterministic math—no new `#Policy(math:)` marker needed for determinism) with `Rows`/`Slots` contiguous state + `#Patchable` diffs to snapshot and restore world state for rollback netcode and deterministic physics replays. For hard frame-time budgets, pair `context.scratch` with a bounded allocation ceiling `-[!Mem.Alloc(above: N)]>` plus an explicit **deny-heap-spill** mode on scratch arenas (closing the silent heap-fallback trap in `spec.md:5394–5446`).
   - **10x payoff:** Eliminates desync heisenbugs in multiplayer/lockstep simulations and makes accidental per-frame heap allocations a compile-time error.

5. **Safe Hot-Reload with Sealed-Fact Re-Verification**
   - **Mechanism:** Extend `#Persist` beyond scalar literals (`#6625`) to versioned `#Codable` / struct layouts with explicit migration hooks, and restrict hot-swappable gameplay modules to **dynamic-boundary interfaces** where sealed whole-program facts (effect ceilings, exhaustive trait sets, layout hashes) are re-verified on reload before swapping code pointers.
   - **10x payoff:** Sub-second gameplay iteration without C++ DLL ABI crashes or silent stale-fact unsoundness.

### 2.4 Direct Conflicts, Prerequisites & Surface Flags

- **Frozen GPU cards:** `#3027`, `#4731`, and `#5964` are frozen; shader surface work awaits owner unfreeze and `D-GPU-SHADER-SURFACE1` ballot.
- **Fast-math vs. `I9`:** Any relaxed-float mode (`#Policy(math: .Fast)`) changes observable numerical results across tiers and therefore requires an explicit `I9` exception ballot.
- **Sealed facts vs. hot-reload:** Whole-program sealed dispatch assumes a closed module graph; hot-reloaded modules must either run behind an explicit dynamic dispatch seam or trigger an incremental sealed-fact re-check on reload.

---

## Domain 3: Distributed Systems, Cloud Backends & High-Concurrency Services

### 3.1 Incumbent Bottlenecks & Strongest Existing Peers

- **Go / Java / Node:** Garbage-collection tail-latency spikes (`p99.9`), hidden network/timer nondeterminism making distributed race bugs unreproducible, and lack of compile-time enforcement that request handlers cannot leak secrets or ignore cancellation.
- **Rust (`tokio` / `tokio-uring` / `monoio` / `madsim` / `Shuttle`):** Pinning and `Send + 'static` viral bounds complicate structured concurrency; `io_uring` cancellation causes use-after-free unless buffers are ring-owned (`tokio-uring` / `monoio` pattern); deterministic simulation testing (`madsim`, FoundationDB's Flow/VOPR, TigerBeetle's VOPR, Antithesis) requires either rewriting every I/O call against a bespoke simulator or running an entire deterministic hypervisor.
- **Temporal / Restate:** Durable execution workflows require heavy external SDK idioms and fragile determinism linters because host languages cannot statically distinguish deterministic workflow logic from arbitrary syscalls.

### 3.2 What Jet Already Has (2026-12-01 Snapshot)

- **Effect-based scheduler seam:** `Core/Tasks/Tasks.jet:98–118` already defines `#Effect Scheduler: trait { push: fn(^self, task: QueuedTask), pop: fn(^self) -> QueuedTask? }` as a lockless global seam bound at link time via `MachineFacts.scheduler`.
- **Replay, nondeterminism, and transaction markers:** `#Nondeterministic`, `#Replayable`, `#Transact`, `#Repeatable(key:)`, and `irreversible:` are already registered in `Compiler/Prelude/Markers.jet`, and `--record` / `jet debug --replay` ships in `Docs/Spec/observability.md:2008–2050`.
- **Protocol surface (dual forms live):** Both `#Protocol([...])` (`Markers.jet`) and contextual `protocol Name { ... }` (`Compiler/JetFoundation/Data/Syntax/EffectsSurface.jet:58`, `Compiler/JetParser/Source/Parser/Declarations/ItemHeads.jet:60`, `Protocols.jet:35`) exist in the parser today, though neither yet models distributed wire framing, timeouts, or crash transitions.
- **Honest gap on I/O providers:** Jet is **not** "one step away" from Deterministic Simulation Testing (DST) today. `Core/Effects/Providers.jet:380–382` currently exposes only `resolve` on `Network`, `FileSystem` has only three methods, and **`core.files`, `core.net`, and `core.http` bypass `#Effect` providers entirely**. Closing that gap is the prerequisite for every DST and durability lever below.

### 3.3 Five Concrete 10x Specialization Levers

1. **Statically Proven Deterministic Simulation Testing (DST) + Choice-Sequence Shrinking**
   - **Mechanism:** What makes Jet 10x over FoundationDB/TigerBeetle/Antithesis is not merely having a simulator—it is **compile-time proof of DST eligibility**. First, unify all Core I/O (`core.files`, `core.net`, `core.http`, `core.time`, `core.random`) onto `#Effect` providers so no stdlib path bypasses effect dispatch. Second, require any simulation-tested entry point to typecheck under `-[!FFI, !Unsafe]>` with zero statically reachable `#Nondeterministic` calls (or explicit `#Replayable` capture). Third, plug a seeded fault-injecting `Scheduler` + virtual `Clock`/`Network`/`FileSystem` provider into `jet test --simulate --seed N` with Hypothesis-style **choice-sequence shrinking** (minimizing the PRNG decision tape rather than mutating arbitrary ASTs).
   - **10x payoff:** Turns a whole-team hypervisor or custom-compiler investment (FoundationDB Flow) into a standard library + effect check that mathematically guarantees no unsimulated syscall can sneak into a consensus engine.

2. **Memory-Safe `io_uring` With Ring-Owned Buffers & Identical-Semantics `epoll` Fallback**
   - **Mechanism:** Naive `io_uring` over lexical `&[U8]`/`^[U8]` borrows is **unsound on task cancellation**: if a task is canceled while the kernel still holds a pointer to a stack or heap slice, freeing that buffer triggers kernel DMA use-after-free. Adopt the `tokio-uring` / `monoio` ownership protocol directly in Jet's completion I/O API:
     - Submissions consume a ring-owned `IoBuf` by value and return `(Result<Int, IoError>, IoBuf)` upon CQE completion.
     - If the awaiting task is canceled before CQE arrival, the runtime **detaches** the in-flight request (issuing `IORING_OP_ASYNC_CANCEL` and retaining `IoBuf` ownership inside the ring slab until the kernel posts the final CQE, returning the buffer to the ring pool—preserving `I1` leak accounting).
     - Provide an identical-semantics `epoll` fallback backend automatically when containers (Docker/seccomp defaults) block `io_uring` syscalls (`EPERM`/`ENOSYS`).
   - **10x payoff:** Zero-copy completion I/O throughput without kernel UAF hazards and without breaking in hardened Linux container defaults.

3. **Thread-Per-Core Shared-Nothing Execution via Carrier-Aware `Scheduler` + `#Local`**
   - **Mechanism:** Rather than introducing a new `#Shard` marker (`I8` discipline), extend `Core/Tasks/Tasks.jet`'s `Scheduler` trait with carrier identity (`pop: fn(^self, carrier: Carrier) -> QueuedTask?`) and pair it with `#Local` (non-cross-carrier data) so a Seastar/Glommio-style thread-per-core scheduler is pure library code on top of one existing mechanism. Cross-carrier communication goes explicitly through bounded channels.
   - **10x payoff:** Eliminates cross-core cache-line bouncing and lock contention in storage engines and proxies while keeping one concurrency model.

4. **Language-Native Durable Execution (Temporal/Restate Class Without External Linter Fragility)**
   - **Mechanism:** Combine Jet's existing `#Transact`, `#Repeatable(key:)`, `#Replayable`, and `irreversible:` markers with unified `#Effect` providers. A durable workflow function declares `-[!FFI, !Unsafe]>` plus a durable `Journal` effect handler; every external side effect must either be marked `#Repeatable(key:)` (idempotency key persisted in the journal before dispatch) or explicitly guarded by `irreversible:` (saga compensation required). On process crash and restart, Jet's replay substrate replays pure logic deterministically from recorded journal entries.
   - **10x payoff:** Compresses an entire distributed workflow orchestrator (Temporal workers, determinism validators, replay SDKs) into checked Jet functions with zero silent nondeterminism drift.

5. **Fault-Aware Distributed `#Protocol` State Machines**
   - **Mechanism:** Unify Jet's dual protocol spellings (resolving `protocol Name` vs. `#Protocol([...])`) and extend distributed session protocols with mandatory **`TaskFailure` / timeout / partition** branches on every remote receive state. Wire schemas reuse `#Codable(published)` for forward/backward compatibility checks across rolling deploys.
   - **10x payoff:** Makes unhandled network partitions and half-open RPC states compile-time exhaustiveness errors instead of production deadlocks.

### 3.4 Direct Conflicts, Prerequisites & Surface Flags

- **Prerequisite blocker:** Unifying `core.files`, `core.net`, and `core.http` onto `#Effect` providers is mandatory before DST or durable execution can work on real services.
- **Cancellation vs. `I1` leak accounting:** Detached `io_uring` buffers remain live in the ring slab until CQE completion; `I1` leak checks must account for ring-owned in-flight buffers as owned by the runtime reactor, not leaked by the canceled task.
- **Dynamic vs. static `Scheduler`:** `Core/Tasks/Tasks.jet` currently binds `Scheduler` at link time via `MachineFacts.scheduler`; running both production and DST schedulers in the same test binary requires either per-target test linking or a controlled handler-swap seam.

---

## Domain 4: Full-Stack Web Applications & WASM Frontend

### 4.1 Incumbent Bottlenecks & Strongest Existing Peers

- **TypeScript / React / Next.js:** Split validation/serialization schemas across client and server, silent secret/PII leaks into client props or API responses, hydration waterfalls, massive JS bundles, and weak numeric/null safety.
- **Rust (Leptos / Dioxus / Yew):** WASM binary bloat from `serde`/formatting machinery, slow compile-edit-refresh loops, and manual boundary wiring between server functions and client calls.
- **Qwik / Solid / Phoenix LiveView:** Solve resumability and server-first reactivity well, but remain tied to JS/BEAM ecosystems without native systems speed or compile-time data-flow taint enforcement.

### 4.2 What Jet Already Has (2026-12-01 Snapshot)

- **WASM backend & `Web` `Machine` denial rules:** `Core/Target/Target.jet:205–227` defines the `Web` `Machine` with explicit effect denials (`!FS`, `!Env`, `!Process`, etc.), and `Compiler/JetWeb/Source/Web/` + `Compiler/JetWasm/Source/Wasm/` implement the WASM emission pipeline (`Docs/Spec/Reference/web-backend-wasm.md` documents `Int`/BigInt `I9` parity on Web).
- **Shipped server actions & resumability design:** `Core/Web/Web.jet:68–78` already ships typed server functions (`POST /actions/<name>`), and `#6556` (`D-RESUME1`) tracks resumable pages.
- **Tag-sink enforcement (`E0721`):** `Compiler/Prelude/Diagnostics.jet:8118` (`E0721`) already enforces tag-sink denials for `#Secret`, `#PII`, and `#Input`.

### 4.3 Five Concrete 10x Specialization Levers

1. **Effect-Verified Full-Stack RPC Boundary (Explicit Placement + Automatic Taint & Auth)**
   - **Mechanism:** Effects alone do **not** determine client vs. server placement (a pure function can run on either side). Make server placement explicit on `#Web.Action` / server functions while enforcing five compiler-checked boundary laws:
     1. Every parameter and return type must satisfy `Codable` by value (no references/borrows across the wire).
     2. Server-side stub parameters are automatically tagged `#Input` (forcing validation before reaching SQL/HTML/shell sinks via `E0721`).
     3. Server responses are treated as a `Net` sink, so returning a `#Secret` or `#PII`-tagged field to the browser fails at compile time with **`E0721`** (note: `#PII` currently denies `!DB, !Exec, !Net` in `Markers.jet:917`; adding `FS.Write` is a separate ballot).
     4. Explicit per-action auth capability requirement (`auth: Session` or explicit `#Public`) so unauthenticated endpoints cannot exist by omission.
     5. Wire payloads carry `#Codable(published)` schema evolution checks so a cached browser tab running version `N` cannot silently mis-decode a server running version `N+1`.
   - **10x payoff:** Eliminates an entire class of IDOR, XSS/SQLi, secret-leak, and client/server schema-skew bugs at compile time.

2. **Zero-Leak Server Code Stripping Proven by the `Web` `Machine` Effect Row**
   - **Mechanism:** Because `Core/Target/Target.jet:205–227` statically denies `DB`, `FS`, `Env`, and `Process` on the `Web` `Machine`, building the client bundle automatically rejects any accidental import of server-only code into browser modules and tree-shakes server implementations down to tiny typed RPC stubs.
   - **10x payoff:** Guarantees server credentials, ORM code, and internal business logic can never leak into client bundles.

3. **Resumable Zero-Hydration State Serialization (`#6556`, `D-RESUME1`)**
   - **Mechanism:** Pair Jet's `#Codable` compiler-generated compact binary serializers with resumable DOM event closures (`#6556`) so server-rendered HTML embeds only the minimal typed state needed by interactive handlers, lazy-loading WASM chunks on interaction without full-tree hydration.
   - **10x payoff:** Sub-100ms Time-to-Interactive on low-end mobile devices with single-language type safety from DB row to DOM handler.

4. **Shared `Int` Semantics Across Server and Browser Without Silent 53-Bit Float Truncation**
   - **Mechanism:** Preserve `I9` exact `Int` semantics across native and WASM (`Docs/Spec/Reference/web-backend-wasm.md`—using unboxed `i32`/`i64` fast paths when proven in range by `jet prove` and exact BigInt/multi-word fallback otherwise), eliminating JavaScript's `Number.MAX_SAFE_INTEGER` (2^53 - 1) ID corruption bugs in financial and snowflake-ID APIs.
   - **10x payoff:** Deletes a chronic source of silent ID/currency corruption across JSON/JS boundaries.

5. **Typed Design-Token Contracts (Honest Replacement for Static CSS Contrast Claims)**
   - **Mechanism:** Arbitrary CSS cascade rules cannot be checked for WCAG contrast at compile time because computed styles depend on runtime DOM hierarchy, user themes, and inheritance. Instead, provide a **typed design-token palette** library where foreground/background token pairs (`TokenPair<Fg, Bg>`) are verified at `#run` time for WCAG AA/AAA contrast ratios and emitted as CSS custom properties.
   - **10x payoff:** Delivers honest, zero-false-positive accessibility checks for design systems without pretending to statically solve the full CSS cascade.

### 4.4 Direct Conflicts, Prerequisites & Surface Flags

- **Exact `Int` vs. WASM bundle size & speed (`I9`):** Guaranteeing exact `Int` parity in WASM adds BigInt/runtime overhead whenever value ranges are not statically bounded; range-refinement (`distinct Int(lo..hi)`) and `jet prove` bounds elimination are essential to keep WASM hot paths unboxed.
- **No magic placement:** Client vs. server boundaries must remain explicit so developers know every network hop, latency cliff, and auth check.

---

## Domain 5: CLI Tools, DevOps & Systems Scripting

### 5.1 Incumbent Bottlenecks & Strongest Existing Peers

- **Bash / Python:** Shell-injection vulnerabilities from unescaped string interpolation, silent failures on missing environment variables or unchecked exit codes, broken dependency environments ("works on my machine"), and `curl | bash` supply-chain risks where an installer script has unrestricted access to `~/.ssh` and the network.
- **Go / Rust CLIs (Clap / Cobra):** Fast single binaries, but compiling and maintaining dozens of small operational scripts carries boilerplate overhead; neither language enforces OS-level capability confinement or compile-time shell-injection prevention.
- **Nushell / Deno:** Nushell brings structured pipelines; Deno brings runtime permission flags (`--allow-read`, `--allow-net`), but Deno's checks are runtime flags rather than static effect signatures audited before execution.

### 5.2 What Jet Already Has (2026-12-01 Snapshot)

- **Scoped capability effects & runtime mediation:** `FS.Read("...")` and `Net("...")` already support scoped authority mediation (`Docs/Spec/spec.md:3855–3893`, `Compiler/JetRuntime/Source/Authority.jet:358–372`).
- **Landlock read confinement:** `Compiler/JetBackend/Source/Image/Loader.jet:1854` (`x64_confine_reads`) already ships Landlock-based read confinement, with `#6697` (Jet Linux sandbox) and `#6930` (sandbox-guest packages) building out OS isolation.
- **Dry-run preview mode:** `jet run --preview` already exists as a dry-run baseline.
- **Hard owner constraint (`#6966`):** Compile caches are **off by default** across `jet file.jet`, `jet run`, and `jet build` (owner order 2026-11-11). Any script-caching opt-in requires a formal owner ballot; default script startup speed must come from cold compile speed (`#6795` copy-and-patch O0).

### 5.3 Five Concrete 10x Specialization Levers

1. **Kernel-Confined `#!` Scripts (Ending `curl | bash` Blind Trust)**
   - **Mechanism:** A Jet script declares its exact effect row on `main` (e.g., `main: fn() -[FS.Read("./config"), FS.Write("./out"), Net("api.example.com")]>`). Before executing user code, the runner inspects the declared effect row, prints a one-line capability summary when run interactively on an untrusted script, and applies Linux Landlock/seccomp confinement at process startup (see Domain 10 for exact kernel-level vs. user-space boundaries).
   - **10x payoff:** Turns operational scripts from ambient-authority root hazards into auditable, least-privilege executables.

2. **Compile-Time Injection-Free Command & Pipeline Execution**
   - **Mechanism:** Disallow unescaped `#Input`-tagged strings from entering `Exec` arguments or shell strings (`E0721`), and build structured command invocation (`exec("git", ["commit", "-m", msg])`) + typed pipe combinators directly in `Core/Process` so `argv` elements are never re-parsed by `/bin/sh`.
   - **10x payoff:** Deletes command-injection and whitespace-splitting bugs across all DevOps scripts.

3. **Honest `--plan` Dry-Run Mode With Explicit Read vs. Mutate Command Annotations**
   - **Mechanism:** Naive `--plan` interception breaks whenever a script runs `git rev-parse HEAD` (which is an `Exec` call whose output drives later control flow) because `Exec` is `.Replaces` at the root effect level. Fix this honestly by separating read-only probes (`exec_read` / `.Reads`) from mutating operations (`.Adds` / `.Replaces`): under `jet run --plan` (evolving `--preview`), `.Reads` commands execute normally so control flow stays faithful, while `.Adds` / `.Replaces` file, network, and process mutations are intercepted, logged as a structured diff plan, and skipped—explicitly flagging any branch that depends on an unexecuted mutation's output as "plan-uncertain."
   - **10x payoff:** Brings Terraform-style dry-run planning to arbitrary imperative DevOps scripts without lying when later logic depends on prior writes.

4. **Zero-Overhead Cold Script Startup via Copy-and-Patch O0 (`#6795`)**
   - **Mechanism:** Rather than violating `#6966` with a hidden default script cache, lean on `#6795` (copy-and-patch O0 native codegen) and minimal Prelude loading so `jet script.jet` compiles and executes from cold at interactive latency (target: single-digit milliseconds for typical 100–500 LOC ops scripts). If an explicit opt-in persistent build cache for scripts is desired later, put the spelling on an owner ballot per `#6966`.
   - **10x payoff:** Python-like edit-and-run immediacy with compiled native execution speed and zero stale-cache bugs.

5. **Self-Contained Static Cross-Platform Tooling Binaries (Gated on `#4136`/`#525`)**
   - **Mechanism:** Once AArch64 (`#4136`) and macOS/Windows (`#525`) native codegen unfreeze and land, `jet build --target <machine>` emits single-file static CLI binaries (including embedded assets via `#run` file reads) with zero runtime dependencies and zero `libc` version mismatches across Linux containers.
   - **10x payoff:** Replaces brittle Python virtualenvs and multi-stage Docker build images with one statically linked binary per target.

### 5.4 Direct Conflicts, Prerequisites & Surface Flags

- **Cache policy (`#6966`):** Default caches remain off; script startup latency is therefore a pure cold-compiler-speed problem (`#6795`).
- **Cross-OS gate:** macOS/Windows/AArch64 CLI distribution is blocked until `#4136` and `#525` are unfrozen and implemented.
- **Hostname filtering in scripts:** Linux Landlock/seccomp cannot filter DNS hostnames in-kernel; `Net("api.example.com")` enforces IP/port boundaries in the kernel (or via a confined resolver proxy) and hostname checks in Jet's runtime authority layer.

---

## Domain 6: Scientific Computing, AI/ML & Numerical Kernels

### 6.1 Incumbent Bottlenecks & Strongest Existing Peers

- **Python + PyTorch / JAX / Triton (strongest peers):** Two-language cliff—Python orchestrates while C++/CUDA/Triton executes. Debugging a shape mismatch or NaN happens minutes into a training run; writing a custom fused kernel forces leaving Python for CUDA or Triton; Python overhead dominates small-batch RL, graph neural networks, and scientific simulations.
- **Julia / Mojo / Enzyme:** Julia suffers from time-to-first-X (TTFX) JIT warmup and GC pauses; Enzyme proves LLVM-level reverse-mode autodiff over imperative code works but requires complex shadow-memory rules and has no source-level borrow/effect guarantees; Mojo bridges Python and MLIR but lacks an open, unified systems-language effect and ownership model.

### 6.2 What Jet Already Has (2026-12-01 Snapshot)

- **Native Presburger / Fourier-Motzkin solver (`jet prove --lens solver`):** `Compiler/JetCLI/Source/CLI/ProveSolver.jet` already discharges linear arithmetic bounds and `#Pre`/`#Post` obligations with an independent certificate checker (`MAX_OBLIGATIONS: 10000`, `MAX_STEPS: 1000000`).
- **Compute module & reproducible numerics:** `Core/Compute/Compute.jet` sketches tensor/compute surfaces (note: `Tensor.transfer` receipts at line 16 are currently a comment, and `#6408` records non-CPU placement, transfers, command queues, and CSR as unported gaps); `#Scalar` and `Core/Math/TrigKernels.jet` establish deterministic numerical foundations.
- **Hard prerequisite gap:** `Core/Compiler/Compiler.jet:399–446` exposes lex/parse/check/facts/query only—**no public JetIR or codegen API**. Compiler-level autodiff, kernel fusion, and accelerator lowering all require exposing a versioned `JetIR` transformation seam first.

### 6.3 Five Concrete 10x Specialization Levers

1. **Tiered Static Shape Verification (Linear Solver + Boundary Checks for Nonlinear Constraints)**
   - **Mechanism:** Linear tensor shape relations (`M == K`, `N + 1`, broadcast alignment, concatenation sizes) are discharged statically at `jet check` time by Jet's native Presburger solver (`ProveSolver.jet`). Be honest about the solver boundary: **nonlinear shape constraints** (such as `reshape` `B * T == N` or strided convolution output sizes with dynamic stride/padding) exceed Presburger arithmetic and follow `#7024`'s **check-at-boundary rule**—checked once at the reshape/entry boundary and propagated as linear facts inside the inner kernel.
   - **10x payoff:** Catches the vast majority of shape bugs before GPU allocation while eliminating inner-loop bounds checks without SMT solver timeouts.

2. **JetIR-Level Reverse-Mode Autodiff (Enzyme Model With Explicit Ownership & Checkpoint Semantics)**
   - **Mechanism:** Reverse-mode automatic differentiation is **not** a trivial source macro—handling data-dependent loops, aliasing `^` mutable parameters, and memory-bounded backpropagation requires an IR pass over SSA `JetIR` (the Enzyme architecture):
     - Require a public, versioned `JetIR` transformation seam (`Core/Compiler`).
     - Leverage Jet's lexical exclusivity (`^` parameters cannot alias `&` parameters) to simplify shadow-memory adjoint accumulation without C++'s conservative alias pessimism.
     - For data-dependent loops and large activations, store loop intermediates on a typed adjoint tape or allow explicit checkpointing (`#Recompute`) so reverse passes remain memory-bounded.
   - **10x payoff:** Differentiates arbitrary imperative physics simulators, ODE solvers, and custom ML layers at native compiled speed with zero Python tracing graph breaks.

3. **Phased Accelerator Path (`Accelerator` -> SPIR-V Compute -> `#6408` Placement/Transfers)**
   - **Mechanism:** Sequence GPU/accelerator support honestly in three stages:
     - *Stage 1 (CPU SIMD):* Guaranteed portable SIMD lowering (`Core/Compute`) + columnar SoA vectorization on x86-64 (AVX2/AVX-512) and AArch64 (NEON/SVE once `#4136` lands).
     - *Stage 2 (SPIR-V Compute):* Lower `#Kernel(.gpu)` (balloted) over `JetIR` to SPIR-V compute shaders running on Vulkan/WebGPU devices.
     - *Stage 3 (`#6408` Placement & Async Queues):* Implement typed device placement (`Tensor<T, Device>`), explicit transfer receipts (replacing the comment in `Compute.jet:16`), non-blocking command queues, and sparse CSR layouts, plus **DLPack** zero-copy interchange so Jet kernels plug directly into existing PyTorch/JAX pipelines without data copies.
   - **10x payoff:** Eliminates the Python/CUDA two-language wall while allowing incremental adoption inside existing PyTorch stacks via DLPack.

4. **Bit-Reproducible Training & Scientific Simulation**
   - **Mechanism:** Combine `#Scalar` / fixed-order tree reductions, `Core/Math/TrigKernels.jet`, and seeded `Random` effect providers so a simulation or ML training step produces bit-identical trajectories across CPU runs and replay sessions (`--record` / `--replay`). When users explicitly opt into non-associative hardware fast-math or atomic GPU reductions for throughput, mark the nondeterminism explicitly in the effect/numeric profile.
   - **10x payoff:** Solves scientific reproducibility and silent NaN divergence debugging that plagues stochastic GPU training runs.

5. **Zero-Copy External Data & Sparse Linear Algebra (`DLPack` + `Arrow C Data Interface`)**
   - **Mechanism:** Implement `DLPack` and `Arrow C Data Interface` directly over Jet's explicit ownership handles so multi-gigabyte datasets loaded in Python/C++ pass into Jet kernels with zero serialization and full lifetime-checked release callbacks.
   - **10x payoff:** Lets scientific teams adopt Jet for bottleneck kernels on day one without rewriting their data ingestion stack.

### 6.4 Direct Conflicts, Prerequisites & Surface Flags

- **Nonlinear shapes:** Presburger arithmetic cannot decide arbitrary multiplication `B * T == N`; `#7024` boundary checks are mandatory rather than claiming complete static verification.
- **Public `JetIR` prerequisite:** Reverse-mode AD and fusion cannot be built cleanly as libraries until `Core/Compiler` exposes a stable, versioned `JetIR` pass interface.
- **Determinism vs. maximum SIMD/GPU reduction speed:** Fixed-order reductions cost throughput relative to non-associative parallel reductions; keep reproducible mode the safe default and require an explicit numeric-profile opt-in for non-associative reductions.

---

## Domain 7: Embedded, Hard Real-Time & DSP

### 7.1 Incumbent Bottlenecks & Strongest Existing Peers

- **C / C++ (FreeRTOS / Zephyr):** Stack overflows silently corrupt globals; heap fragmentation kills devices after weeks of uptime; DMA buffer aliasing and missing cache invalidation cause intermittent hardware corruption; formatting error logs on-device bloats flash by tens of kilobytes.
- **Rust (`RTIC`, `Embassy`, `defmt`, `embedded-dma`, `svd2rust` — strongest peers):** Proves zero-cost interrupt concurrency (`RTIC`) and deferred host formatting (`defmt`) work brilliantly, yet still lacks compile-time stack-depth proofs in the compiler itself (relying on external `cargo-call-stack`), requires `unsafe` for DMA lifecycle edge cases, and cannot enforce effect ceilings like `-[!Mem.Alloc, !Time.Wait]>` across generic callbacks.
- **WCET tools (`aiT`, `OTAWA`):** Show that static Worst-Case Execution Time is sound **only** on deterministic, in-order, cacheless/predictable MCUs (e.g., Cortex-M0/M4 with flat SRAM), never via naive instruction-timing tables on out-of-order, cached, branch-predicted cores.

### 7.2 What Jet Already Has (2026-12-01 Snapshot)

- **`Machine` abstraction:** `Core/Target/Target.jet` already models `allocator: None`, `panic: None | Trap`, pointer/word width, and cache-line size.
- **Segmented-stack probe precision:** Jet emits stack-overflow probes only in recursive or indirect-call functions (`Docs/Spec/spec.md:3324–3330`), already separating statically bounded leaf/DAG call graphs from unbounded recursion.
- **Effect ceilings & refined ranges:** `-[!Mem.Alloc, !Panic, !Time.Wait]>` and `distinct Int(lo..hi)` (`Docs/Spec/spec.md:1892`) already express allocation-free, panic-free, bounded-range arithmetic.
- **Hard prerequisite gate:** Embedded MCU codegen (ARM Thumb / Cortex-M, RISC-V RV32IMAC) does **not** exist yet (`Compiler/JetBackend/Source/` is x86-64/Linux/ELF only; `#4136` AArch64 is frozen).

### 7.3 Five Concrete 10x Specialization Levers

1. **Compiler-Proven Static Stack Bounds (Zero-Probe Hard Real-Time Builds)**
   - **Mechanism:** Extend Jet's existing call-graph analysis (which already distinguishes recursive/indirect functions for stack probes at `spec.md:3324–3330`) into an MCU `Machine` profile check: compute exact per-function stack frames after register allocation, sum worst-case call-chain depth across every task and interrupt entry point (plus interrupt nesting depth), and fail the build if total stack usage exceeds the `Machine`'s SRAM stack budget or if an unbounded recursive/indirect call enters a hard-real-time root.
   - **10x payoff:** Eliminates silent stack-overflow corruption in firmware with zero runtime stack-canary overhead.

2. **`defmt`-Style Deferred Fault Formatting (Honoring Priority 3 Safety & Diagnostics)**
   - **Mechanism:** **Never strip fault reports** to save flash—doing so directly violates Jet's Priority 3 diagnostic invariant (`Docs/Spec/philosophy.md:40–46`). Instead, adopt the `defmt` architecture directly in the MCU `Machine` profile: compile-time intern every panic/diagnostic format string into a non-loaded `.jet.defmt` ELF section with a compact 16-bit ID, transmit only `(id, raw_args...)` over SWO/RTT/UART on the device, and reconstruct the full human-readable Jet diagnostic on the host via `jet debug`.
   - **10x payoff:** Preserves rich Jet fault diagnostics on flash-constrained MCUs while shrinking on-device diagnostic payload to a few bytes per fault site.

3. **Ownership-Safe DMA With Cache Coherency & Drop/Cancel Abort Protocol**
   - **Mechanism:** Passing `^^buf` (exclusive ownership transfer) into a peripheral DMA transfer prevents CPU reads/writes while DMA owns the buffer, but three hardware realities must be encoded in the DMA handle contract (following `embedded-dma`):
     1. Emit explicit **D-cache clean** (before TX) and **D-cache invalidate** (after RX) plus a compiler memory fence on cached MCUs (Cortex-M7, AArch64).
     2. Enforce DMA alignment and non-cacheable/SRAM-bank placement via `#Layout(align: ...)` + `#Link(section: ".dma_bss")`.
     3. Define a mandatory **abort-and-wait-for-idle** destructor when a DMA future/handle is dropped or canceled early so the peripheral never writes into a recycled stack frame.
   - **10x payoff:** Eliminates the hardest class of intermittent hardware corruption in embedded firmware.

4. **Honest Timing Guarantees: Loop-Bound Proofs + Measurement-Based WCET (Static WCET Only on In-Order MCUs)**
   - **Mechanism:** Do **not** claim static cycle-table WCET on cached, out-of-order CPUs. Split real-time timing honestly into two tiers:
     - *All targets (including DSP on x86-64/AArch64):* Prove loop termination / iteration upper bounds (either statically via `ProveSolver.jet` or via an explicit loop-bound contract—note `#StepLimit` in `Markers.jet:862–873` is a compile-time evaluation step budget on `.Constant`/`.Declaration`, so runtime loop bounds need a distinct semantic contract rather than overloading `#StepLimit`) and pair with `jet perf` measurement-based worst-case timing histograms.
     - *In-order, deterministic MCUs (Cortex-M0/M3/M4, RV32I):* Emit exact static cycle upper bounds from proven loop bounds + target pipeline model (comparable to `aiT`/`OTAWA`).
   - **10x payoff:** Prevents audio-callback xruns and missed control-loop deadlines without making physically unsound static cycle claims on OoO hardware.

5. **Library Fixed-Point DSP (`Q15`/`Q31` as `distinct` Types) + `MCU` `Machine` Profiles**
   - **Mechanism:** Do **not** add `Q15`/`Q31` as built-in compiler primitives or add `--freestanding` / `#Policy(realtime)` flags (`I8`). Model fixed-point DSP numbers as pure library `distinct` types over `I16`/`I32` with checked/saturating arithmetic operators and SIMD widening intrinsics, and express real-time/freestanding/size-optimized firmware as `Machine` profiles (`allocator: None`, `panic: DefmtTrap`, `optimize: Size`).
   - **10x payoff:** Zero-cost DSP arithmetic and bare-metal profiles with zero surface-language bloat.

### 7.4 Direct Conflicts, Prerequisites & Surface Flags

- **Backend gate:** Cortex-M (Thumb-2) and RISC-V backends are prerequisites before any MCU deployment can run.
- **No dynamic dispatch in hard-real-time roots:** Indirect calls break static stack-depth and loop-bound proofs unless restricted to sealed trait dispatch with a known finite callee set.

---

## Domain 8: Data Engineering, Analytics & Embedded Databases

### 8.1 Incumbent Bottlenecks & Strongest Existing Peers

- **Python + Pandas / Polars / DuckDB / SQLite / `sqlx` (strongest peers):** Data teams stitch together Python orchestration, Rust/C++ columnar engines (Polars/DuckDB), and SQL strings whose column types and nullability drift silently until runtime. `sqlx` checks SQL against a live or offline-cached schema via proc macros, and DBSP (Feldera) brings incremental view maintenance, but none unify the query engine, user-defined functions (UDFs), and host application in one memory-safe, zero-serialization native language with taint tracking (`#PII`).

### 8.2 What Jet Already Has (2026-12-01 Snapshot)

- **Pure-Jet embedded SQL engine (`Core/DB/Engine/`):** Jet already ships a pure-Jet SQLite-class row-at-a-time VDBE engine (`AST.jet`, `Btree.jet`, `Codegen.jet`, `Opcodes.jet`, etc.) alongside `Core/DB/Query.jet` (which currently carries Pillar 5 `#Builtin.Role(...)` hooks).
- **Columnar layout v1 & `#PII` taint tags:** `#Layout(columnar)` is live, and `#PII` enforces `E0721` against `DB`, `Exec`, and `Net` sinks (`Markers.jet:917`, `Diagnostics.jet:8118`).
- **Honest gap on Arrow:** `Core/Data/Arrow.jet` is currently a **23-line ownership shell** over a provider—not a full columnar analytics engine. Also note that `Core/DB/Query.jet` uses `Dyn` value encoding in places, which erases static `#PII` tag lineage unless execution operates on typed columns.

### 8.3 Five Concrete 10x Specialization Levers

1. **Compile-Time Schema-Verified SQL With Hermetic Locked Snapshots (`sqlx` Discipline)**
   - **Mechanism:** Checking SQL against a live database at compile time breaks hermetic builds and CI reproducibility. Instead, follow `sqlx`'s offline-snapshot discipline: `jet db snapshot` captures table schemas and column tags (`#PII`, `#Secret`, nullability) into a committed schema snapshot hashed in `.jet/lock`, and compile-time SQL verification checks every query against that locked snapshot.
   - **Honest implementation requirement:** Synthesizing strongly typed result structs from a SQL string is **not** pure library work today because `meta.add_struct` is root-build-only (`E0776`). Supporting inline typed SQL result records requires either a balloted DSL/compiler hook or a build-step codegen declaration in `build.jet`.
   - **10x payoff:** Catches column renames, type mismatches, and nullability bugs at `jet check` time while preserving 100%-reproducible offline builds.

2. **Vectorized Columnar Execution Backend Alongside `Core/DB/Engine` VDBE**
   - **Mechanism:** Keep `Core/DB/Engine`'s pure-Jet B-tree/VDBE engine for OLTP point lookups, and add a DuckDB-style **vectorized columnar execution engine** built on Jet's `#Layout(columnar)` v2 chunks (e.g., 2048-row batches) with SIMD predicate pushdown and compiled expression pipelines.
   - **10x payoff:** Compresses OLAP scan/aggregation latency by an order of magnitude over row-at-a-time VDBE while reusing the exact same pure-Jet SQL parser and storage format.

3. **Zero-Copy Jet UDFs Compiled Directly Into the Query Pipeline**
   - **Mechanism:** Because both the host application and the query engine are Jet compiled to `JetIR`, user-defined functions (`fn(row: &Row) -> F64 -[!IO]>`) inline directly into vectorized query loops with zero FFI marshaling, zero Python GIL serialization, and compile-time purity enforcement (`-[!FS, !Net, !Exec]>`).
   - **10x payoff:** Ends the DuckDB/Spark UDF performance cliff where custom business logic drops throughput by 10x–100x.

4. **End-to-End `#PII` Lineage Across Typed Columns**
   - **Mechanism:** Replace `Dyn` value erasure on typed query results with statically typed columns carrying `#PII` / `#Secret` tags directly from the locked table schema. Any pipeline that selects a `#PII` column and attempts to export it to logs, HTTP (`Net`), or external files (if `FS.Write` is added to `#PII` via ballot) without passing through an explicit anonymization/redaction sanitizer fails at compile time with `E0721`.
   - **10x payoff:** Turns GDPR/HIPAA compliance audits from brittle manual grep reviews into compiler-enforced data-lineage proofs.

5. **Arrow C Data Interface Zero-Copy Interchange & Incremental Views (DBSP Pattern)**
   - **Mechanism:** Build `Core/Data/Arrow.jet` beyond its 23-line shell into a full **Arrow C Data Interface** importer/exporter (zero-copy buffer sharing with Polars, DuckDB, PyArrow, and Parquet readers) and offer a library-level **Z-set / DBSP incremental view** combinator (`Delta<T>`) for real-time materialized aggregations.
   - **10x payoff:** Instant ecosystem interoperability with zero copy tax plus millisecond incremental dashboard updates.

### 8.4 Direct Conflicts, Prerequisites & Surface Flags

- **Hermetic builds vs. live DB introspection:** Always verify against a locked schema snapshot in `.jet/lock` during `jet check`/`jet build`; live DB contact belongs exclusively in an explicit `jet db snapshot` command.
- **Compiler hook ballot:** Inline typed SQL result synthesis needs a clean, balloted mechanism (working within or extending `E0776`).
- **Tag erasure in `Dyn`:** Dynamic row APIs cannot statically preserve `#PII` tags; typed query projections must be the canonical path for compliance-critical pipelines.

---

## Domain 9: Desktop, Creative Tools & Cross-Platform GUI

### 9.1 Incumbent Bottlenecks & Strongest Existing Peers

- **Electron / Tauri:** Electron ships a full Chromium runtime per app (hundreds of MB RAM, sluggish cold starts); Tauri cuts binary size but still splits state across a Rust backend and a WebView JS/DOM frontend with IPC serialization lag.
- **Rust GUI (GPUI / Vello / Iced / Slint / AccessKit / `cosmic-text` — strongest peers):** Prove GPU-accelerated native desktop UIs are viable, yet expose three real engineering walls: (a) UI widget trees want parent/child back-pointers, fighting Rust's borrow checker (`Rc<RefCell<...>>` ceremony); (b) **international text shaping** (BiDi, Arabic/Indic ligatures, fallback fonts, emoji, IME, subpixel glyph atlasing) is a multi-year engineering domain (`HarfBuzz` / `cosmic-text` / Skia)—trivializing it guarantees broken non-Latin apps; (c) **OS accessibility** (UI Automation on Windows, NSAccessibility on macOS, AT-SPI on Linux—solved by `AccessKit`, tracked on frozen `#6990`) is mandatory for real desktop software.

### 9.2 What Jet Already Has (2026-12-01 Snapshot)

- **Ratified UI architecture (`#6447`, `D-UI-HOME1=A`):** UI node trees, windows, and previews live in the first-party `ui` battery (`Jetpack/Provider/Batteries/ui/`), while only `core.ui.host` stays in Core.
- **Shipped undo & cycle-management foundations:** `#Undo(inverse:)` (`Markers.jet`) and `#UndoGroup` (`#7026`) already provide first-class undo primitives; `E0221` statically refuses accidental reference cycles, while `#Policy(gc)` (`#6295`) provides an explicit opt-in cycle-collecting escape hatch where graph-heavy UI models truly need it. *Erratum (2026-12-24): `#UndoGroup` had not shipped when this was written. It ships with `core.undo`; the foreign-call marker `#Undo` is `#Compensate` since then and is no undo primitive for documents.*
- **Patchable state:** `#Patchable` supports structural diffing and 3-way merging (note: `#Patchable.merge` is a **3-way state merge**, *not* a sequence CRDT like RGA, Fugue, or Eg-walker—collaborative rich-text editing requires a dedicated CRDT library).
- **Hard prerequisite gates:** macOS and Windows native GUI apps are gated on unfreezing `#525` (and AArch64 `#4136` for Apple Silicon); GPU rendering is gated on `#3027`/`#4731` or a clean host GPU-API seam.

### 9.3 Five Concrete 10x Specialization Levers

1. **Handle-Tree UI Architecture (`Slots<Node>`) With Optional `#Policy(gc)` Escape**
   - **Mechanism:** Build the first-party `ui` battery (`Jetpack/Provider/Batteries/ui/`, per `D-UI-HOME1=A`) on generational `Slots<Node>` arenas so parent/child/focus references are integer handles with zero `Rc<RefCell<...>>` ceremony and cache-friendly layout traversal. For arbitrary user-authored document graphs (node editors, CAD constraints) where cyclic object graphs are natural, `#Policy(gc)` (`#6295`) provides an explicit scoped opt-in rather than forcing handle indirection everywhere.
   - **10x payoff:** Eliminates the borrow-checker vs. UI-tree friction that stalls Rust GUI adoption while avoiding Electron's memory footprint.

2. **Built-In Transactional Undo/Redo (`#Undo` + `#UndoGroup`) in the `ui` Battery**
   - **Mechanism:** Compose Jet's `#Undo(inverse:)` and `#UndoGroup` (`#7026`) into a `Document<T>` module inside the **`ui` battery** (never in `Core/UI`, honoring `D-UI-HOME1=A`). Every document command either specifies its inverse or records a `#Patchable` structural delta, automatically coalescing rapid drag/typing bursts into single undo transactions with zero manual Command-pattern boilerplate.
   - **10x payoff:** Turns the most error-prone architectural subsystem in creative apps (CAD, audio DAWs, editors) into a declarative invariant.

3. **Honest Text Shaping & Accessibility Integration (Wrap or Port Proven Engines, Don't Trivialize)**
   - **Mechanism:** Treat international text shaping and OS accessibility as first-class external-grade subsystems rather than weekend tasks:
     - *Text shaping:* Bridge via vetted FFI to HarfBuzz/Skia (or port a `cosmic-text`-class pure-Jet shaper incrementally behind a clean `TextShaper` trait) with full BiDi, IME, and glyph-atlas caching.
     - *Accessibility:* Retain the platform accessibility tree contract (`#6990` / AccessKit-class tree diffing) as a mandatory `core.ui.host` seam so every `ui` battery widget exposes screen-reader roles, focus bounds, and actions automatically.
   - **10x payoff:** Ships real, accessible, multilingual desktop applications instead of Latin-only tech demos.

4. **GPU-Accelerated Vector/Scene Rendering + Single-Process Inspector**
   - **Mechanism:** Render UI primitives through a retained display-list backend (Vello/GPUI-class compute/path renderer once GPU shaders unfreeze, or platform GPU host APIs via `core.ui.host` in the interim) with integrated `jet perf` frame-time flamegraphs and live widget-tree inspection built into `jet dev`.
   - **10x payoff:** Native frame pacing (target: consistent 120 Hz on modern displays with low resident memory) paired with browser-DevTools-class live inspection.

5. **Clean Separation Between 3-Way Document Merge (`#Patchable`) and Sequence CRDTs**
   - **Mechanism:** Use `#Patchable.merge` for offline structured document syncing and conflict UIs (JSON/scene/project files), and provide an explicit library CRDT package (Fugue/Eg-walker algorithm) for real-time multi-cursor collaborative text editing—keeping the two semantics honest and composable rather than conflating 3-way merge with convergence-guaranteed CRDTs.
   - **10x payoff:** Predictable conflict resolution for both offline project files and real-time multiplayer creative tools.

### 9.4 Direct Conflicts, Prerequisites & Surface Flags

- **Platform gate:** Cross-platform desktop shipping requires unfreezing `#525` (macOS/Windows) and `#4136` (Apple Silicon AArch64).
- **UI home (`D-UI-HOME1=A`):** `Document<T>`, widget trees, and layout engines belong in `Jetpack/Provider/Batteries/ui/`, not `Core/`.
- **External dependency gate (`I6`):** Bridging HarfBuzz or AccessKit as a Core/stdlib dependency requires an owner decision; placing them behind `ui` battery provider packages preserves `I6`.

---

## Domain 10: Security-Critical Software, Cryptography & Sandboxed Computing

### 10.1 Incumbent Bottlenecks & Strongest Existing Peers

- **C / C++ (OpenSSL / libsodium):** Memory corruption CVEs, compiler dead-store elimination silently deleting `memset` secret zeroization, optimizer passes converting constant-time bit-twiddling into secret-dependent branches (timing side channels), and zero supply-chain containment—any transitive dependency can read `~/.ssh` or exfiltrate environment variables.
- **Formal verification peers (SPARK / Verus / Prusti / Creusot):** Prove functional correctness and overflow freedom via SMT solvers (Z3/CVC5), but suffer from **SMT proof instability** ("butterfly effects" where minor code edits break proofs unpredictably) and external solver toolchain dependencies.
- **Sandboxing peers (Landlock / Wasmtime Components / ERIM MPK):** Show real kernel and hardware boundaries—and also expose real hardware limits (Intel MPK has only 16 protection keys and requires binary-scanned PKRU-gadget enforcement like ERIM; ARM MTE is probabilistic 4-bit tag detection, not cryptographic isolation; CHERI hardware is not commercially deployed at scale).

### 10.2 What Jet Already Has (2026-12-01 Snapshot)

- **Native Presburger solver with independent certificate checker:** `Compiler/JetCLI/Source/CLI/ProveSolver.jet` (`jet prove --lens solver`) already discharges fixed-list bounds and `#Pre`/`#Post` assertions with zero external SMT dependencies (`I6`) and deterministic bounds (`MAX_OBLIGATIONS: 10000`, `MAX_STEPS: 1000000`).
- **Constant-time crypto modules & `#Secret` tag-sink denial:** `Core/Crypto/ConstTime.jet` and `Core/Crypto/ExpertCt.jet` implement constant-time primitives; `#Secret` enforces `E0721` (`Diagnostics.jet:8118`) preventing secret values from reaching logs, `Net`, `FS`, or `DB` sinks.
- **Landlock & WASM sandbox foundations:** `Compiler/JetBackend/Source/Image/Loader.jet:1854` (`x64_confine_reads`) ships Landlock read confinement; `#6697` (Jet Linux sandbox) and `#3102`/`#6893`/`#6930` (WASM Components & sandbox-guest packages) are active security foundations; `#6703` tracks runtime-edge model checking.

### 10.3 Five Concrete 10x Specialization Levers

1. **Sandbox-Guest Untrusted Dependencies (`#6930` / `#3102` / `#6893`) Closing the `FFI`/`Unsafe` Escape**
   - **Mechanism:** Static effect ceilings (`-[!Net, !FS]>`) are only as strong as the trust boundary around third-party packages: an untrusted transitive dependency that invokes `#FFI` or `#Unsafe` could bypass pure-Jet checks. Compiling untrusted third-party packages as **WASM Component sandbox guests (`#6930`)** with explicit host-mediated capability imports means a rogue image parser or YAML library *cannot* escape its declared effect row even via memory corruption or FFI tricks—without needing exotic hardware (drop CHERI, MPK, and MTE as isolation claims; WASM Component linear-memory isolation works on every CPU today).
   - **10x payoff:** Solves the modern supply-chain attack class (compromised transitive packages stealing secrets) at the package-manager and compiler level.

2. **Extending the Native Certificate-Checked Solver (No External Z3/CVC5 Dependency)**
   - **Mechanism:** Do **not** bolt on Z3 or CVC5 (violates `I6` dependency seams and introduces SMT proof instability). Extend `Compiler/JetCLI/Source/CLI/ProveSolver.jet` natively with:
     - **Fixed-width bit-vector reasoning** (overflow, shifts, masking for crypto and binary parsers),
     - **Bounded array/slice quantifier elimination** (loop invariants over fixed/bounded buffers), and
     - **Bounded nonlinear case-splitting** (e.g., power-of-two alignments and small-constant products),
     keeping every discharged obligation backed by a checkable proof certificate verified by the independent checker.
   - **Honest limit for `#Unsafe`:** Presburger and bit-vector solvers cannot express heap separation logic (`valid_ptr`, `no_alias` across arbitrary raw pointer graphs). Pair static solver discharge for arithmetic/bounds with runtime sentries (`R0801`–`R0803`) and runtime-edge model checking (`#6703`) for pointer-aliasing obligations.
   - **10x payoff:** SPARK-grade arithmetic and bounds verification with zero external solver dependencies and predictable, reproducible proof times.

3. **Compiler-Enforced Constant-Time Execution + Full Secret Lifecycle (Registers, Stack, AND Heap)**
   - **Mechanism:** Extend `#Secret` / `Core/Crypto/ConstTime.jet` all the way through `JetIR` and `JetBackend`:
     - *No secret-dependent control flow or memory indexing:* Lower secret-tainted conditionals strictly to branchless `cmov`/masking instructions (no optimizer pass may re-introduce branches or table lookups indexed by `#Secret`).
     - *Register & stack zeroization:* Automatically scrub dead registers and stack spill slots holding `#Secret` values in function epilogues (immune to dead-store elimination).
     - *Heap secret residues:* Any heap allocation holding `.Fixed`/`#Secret`-tagged data (e.g., dynamic key buffers, TLS session states) must be allocated from a zero-on-free secret slab backed by `MADV_DONTDUMP` (excluded from core dumps) and optional `mlock` (preventing swap leakage).
   - **10x payoff:** Eliminates timing side channels, dead-store-eliminated zeroization bugs, and heap/core-dump key leakage by construction.

4. **Honest OS-Level Effect Enforcement (Respecting Linux & Windows Kernel Boundaries)**
   - **Mechanism:** Map Jet's declared `main` / package effect ceiling onto OS sandboxing (`#6697`) while strictly respecting three real OS kernel constraints:
     1. **Process/package-startup granularity only:** Linux Landlock and seccomp filters are per-thread and **irrevocable**; they cannot be toggled per function call under M:N task migration. Apply Landlock/seccomp once at process startup (or in dedicated sandboxed worker processes) from the binary's static effect ceiling.
     2. **Hostnames stay user-space:** Neither Landlock nor seccomp filters DNS hostnames; the kernel enforces filesystem paths (`FS.Read`/`FS.Write`) and socket/port classes, while `Authority.jet` mediates hostname policies (or routes through a confined resolver).
     3. **Platform honesty:** On Linux use Landlock + seccomp; on Windows (once `#525` lands) AppContainer requires a **re-exec launcher** boundary rather than in-place self-confinement. Drop OpenBSD `pledge` from core scope.
   - **10x payoff:** Zero-config defense-in-depth where the kernel enforces the exact filesystem and syscall subset proven by Jet's effect checker.

5. **Zero-Copy Bounds-Proven Binary & Protocol Parsers**
   - **Mechanism:** Combine `distinct Int(lo..hi)`, native solver bounds discharge (`ProveSolver.jet`), and lexical borrows (`&[U8]`) to write TLS, X.509, DNS, and ASN.1 parsers (`Core/Crypto/ASN1.jet`, `X509.jet`) that perform zero heap allocations, statically discharge slice-bounds checks, and propagate `#Input` taint until structural validation succeeds.
   - **10x payoff:** Replaces C's most CVE-dense attack surface (network/certificate parsers) with allocation-free, bounds-proven native code.

### 10.4 Direct Conflicts, Prerequisites & Surface Flags

- **ARM constant-time gate:** Constant-time backend lowering on AArch64 (`csel`/DIT bit) is gated on unfreezing `#4136`.
- **Per-function sandboxing is impossible in-thread on Linux:** Never promise per-function Landlock transitions; isolate untrusted sub-components via WASM Components (`#6930`) or separate sandboxed processes (`#6697`).

---

## Cross-Domain Synthesis

### Part 1: Prerequisite DAG & Universal 10x Multipliers

Many domain wins share the exact same underlying architectural bottlenecks. Ranking these multipliers by **prerequisite dependency order and unblock count** (rather than ad-hoc domain enthusiasm) exposes the true highest-leverage investments:

| Priority | Universal Multiplier | Domains Unblocked | Why It Sits Here in the Prerequisite DAG |
|---|---|---|---|
| **1** | **Multi-Target Native Codegen (`#4136` AArch64, `#525` macOS/Windows, then Thumb/RISC-V)** | D1, D5, D7, D9, D10 (and D2/D6 ARM SIMD) | Hard platform gate: `Compiler/JetBackend/Source/` emits x86-64/Linux/ELF only today. Nothing on Apple Silicon, Windows desktops, or MCUs ships without unfreezing this tier. |
| **2** | **Public, Versioned `JetIR` + Codegen Transform Seam** | D2, D6, D8, D10 | `Core/Compiler/Compiler.jet:399–446` stops at `facts`/`query`. Exposing versioned `JetIR` unblocks reverse-mode AD (Enzyme), SPIR-V/MSL shaders, vectorized SQL expression compilation, and constant-time lowering verification. |
| **3** | **Unified Core I/O onto `#Effect` Providers + Seeded/Carrier-Aware `Scheduler`** | D3, D5, D8, D10 | `core.files`, `core.net`, and `core.http` currently bypass `#Effect` providers. Unifying them unblocks statically proven DST, durable execution, thread-per-core scheduling, `--plan` dry-run interception, and capability confinement. |
| **4** | **`Machine` Profiles as the Single Target/Profile Mechanism** | D1, D2, D4, D7, D10 | Replaces scattered flags (`--freestanding`, `--profile size`, `#Policy(realtime)`) with one composable target profile (`allocator`, `panic`, `layout`, `numeric_profile`, `effect_denials`). |
| **5** | **Generalized Sealed Whole-Program Fact Pass** | D1, D2, D3, D7 | Extends Jet's existing sealed-dispatch/effect analysis to lock-rank ordering, ECS footprint disjointness, static stack-depth proofs, and DST-eligibility (`-[!FFI, !Unsafe]>` + no `#Nondeterministic`). |
| **6** | **Columnar v2 + Handle-First Data (`Slots`) + Zero-Copy Interchange (`Arrow C` / `DLPack`)** | D1, D2, D6, D8, D9 | Finishes `#Layout(columnar)` write windows/`^self`/generics, retires `Core/Game` opaque handles, and gives D6/D8/D9 zero-copy ecosystem bridges. |
| **7** | **Record/Replay & Certificate-Checked Solver (`ProveSolver.jet`)** | D2, D3, D6, D7, D10 | Expands shipped `--record`/`--replay` and native Presburger certificates (bit-vectors, bounded arrays) into rollback netcode, durable workflows, bit-reproducible ML, and zero-Z3 safety proofs. |
| **8** | **Field-Level PEBS/IBS Data-Address PMU Attribution in `jet perf`** | D1, D2, D3, D6, D8 | Builds on shipped `jet perf --lens memory|topdown` (`observability.md:328–345`) to pinpoint exact struct fields causing cache misses and HITM false sharing. |

*(Note on hash tables / SwissTable: SIMD-probed open-addressing maps remain a valuable Core data-structure optimization, but they belong to **G7 hill-climbing**, not to the architectural 10x multiplier DAG above.)*

---

### Part 2: Library vs. Comptime vs. Kernel Separation, Pillar 5 Debt, and `I8` Surface Ledger

A core invariant of Jet (`I8`) is keeping the language kernel small while letting libraries and `#run` build domain power. The table below separates where each capability belongs **and** catalogs the existing Pillar 5 private-hook debt that must be retired so library abstractions are genuinely first-class:

| Capability Area | Pure Library (Core / Batteries) | Comptime (`#run` / Facts / `JetIR`) | Language Kernel / Backend | Pillar 5 Private Hooks to Retire |
|---|---|---|---|---|
| **Systems & Embedded (D1, D7)** | `Lock<T, N>`, `Slots<T>`, `Q15`/`Q31` `distinct` types, DMA handles | Layout assertions (`#Pre(#run {...})`), static stack-depth & lock-rank fact passes | `#Layout(bits, access: ...)`, `#Link(...)`, `Machine` profiles, typed `#FFI(asm)` register classes, `defmt` ELF section | `Core/Mem/Mem.jet` `#Builtin.Role(...)` hooks |
| **Games & Graphics (D2)** | ECS scheduler over `Rows`/`Slots`, rollback snapshots, math kernels | Footprint disjointness check, shader reflection | Columnar v2 semantics, `#Kernel(.gpu)` / `#Shader(...)` (balloted), SPIR-V/MSL lowering | `Core/Game/Game.jet` 25-line shell + `Compiler/JetSema/Source/Sema/Calls/Game.jet` opaque handles |
| **Distributed & CLI (D3, D5)** | Seeded DST simulator, durable `Journal` handler, `IoBuf` completion API, structured `Exec` pipelines | Static DST-eligibility check, `--plan` read/mutate check | Unified Core I/O `#Effect` providers, carrier-aware `Scheduler`, `io_uring`/`epoll` reactor, startup Landlock/seccomp | Direct bypasses in `core.files`, `core.net`, `core.http` |
| **Web & GUI (D4, D9)** | `ui` battery (`Jetpack/Provider/Batteries/ui/`), `Document<T>`, typed design tokens, sequence CRDTs | Contrast checks on token pairs, resumable state serialization (`#6556`) | `Web` `Machine` denials, `#Web.Action` auto-`#Input`/response `E0721`, `core.ui.host` seam | — (`D-UI-HOME1=A` keeps UI out of Core) |
| **ML & Data (D6, D8)** | `Arrow C Data` / `DLPack` bindings, vectorized query operators, DBSP `Delta<T>` | Linear shape proofs (`ProveSolver.jet`), locked schema snapshot checks, `JetIR` reverse-mode AD & fusion | Public versioned `JetIR` API, balloted typed-SQL synthesis hook | `Core/DB/Query.jet` `#Builtin.Role(...)` hooks; `Core/Data/Arrow.jet` 23-line shell |
| **Security & Verification (D10)** | `ConstTime.jet`, zero-on-free secret slab, zero-copy protocol parsers | Extended native solver (bit-vectors, bounded arrays) + independent certificate checker | Constant-time `JetIR`/backend lowering, register/stack scrubbing, WASM Component sandbox guests (`#6930`) | Unconfined transitive `#FFI`/`#Unsafe` package bypass |

#### `I8` Surface Ledger & Proposed Collapses

To enforce **1-in, 1-out (or collapse)** across all ten domains, this blueprint proposes **collapsing** overlapping ideas rather than accumulating markers:

1. **Collapse `#Section`, `#LinkName`, `#Naked` -> one `#Link(section:, name:, naked:)` marker** (ballot).
2. **Eliminate `#Shard` -> reuse `#Local` + carrier-aware `Scheduler`** (zero new syntax).
3. **Eliminate `#Policy(realtime)`, `--freestanding`, `--profile size` -> `Machine` profiles** (zero new flags/markers).
4. **Eliminate `Q15`/`Q31` built-ins -> library `distinct` types** over `I16`/`I32` (zero new types).
5. **Unify dual protocol forms (`protocol Name` vs. `#Protocol([...])`)** before adding distributed timeout/crash semantics (one canonical spelling, `I8`).
6. **Keep runtime loop bounds distinct from `#StepLimit`:** `#StepLimit` (`Markers.jet:862–873`) bounds compile-time evaluation steps on `.Constant`/`.Declaration` (`E0952`); avoid split-brain overloading—if a runtime loop-iteration bound is balloted for D7/DSP, give it one clean, unambiguous contract or discharge it via `ProveSolver.jet` without syntax.
7. **Net new balloted syntax/markers strictly bounded to irreducible kernel semantics:** `#Layout(bits, access: ...)`, `#Link(...)` (replaces 3), `#Kernel(.gpu)` / `#Shader(...)` (`D-GPU-SHADER-SURFACE1`), `#Layout(align: ...)` non-`c` (`#6520`), typed SQL result synthesis hook, and optional `#PII` -> `FS.Write` denial expansion.

---

### Part 3: Irreconcilable Trade-Offs Matrix

No language can simultaneously maximize opposing physical and semantic invariants without choosing a canonical default and an explicit, auditable escape path. The ten genuine tensions below must be managed honestly:

| Tension | Side A (Default / Law) | Side B (Competing Goal) | Honest Resolution in Jet |
|---|---|---|---|
| **1. Exact `Int` vs. GPU / JS / WASM Speed (`I9`)** | Exact arbitrary-precision/checked `Int` prevents silent overflow and 53-bit JS truncation. | GPUs (`panic: None`) and WASM hot loops pay heavy costs for BigInt or panic branches. | Use `ProveSolver.jet` + `distinct Int(lo..hi)` to unbox proven-bounded `Int` to native `i32`/`i64`; require explicit `U32`/`F32` or balloted fault channels on GPU. |
| **2. Determinism vs. Max Auto-Vectorization / GPU Reduction Width** | Fixed-order `#Scalar` / tree reductions guarantee bit-reproducible physics, replay, and ML. | Non-associative SIMD/atomic GPU reductions maximize raw FLOPS. | Default to deterministic semantics; any relaxed/fast-math mode (`#Policy(math: .Fast)`) changes observable results across tiers and requires an explicit **`I9` exception ballot**. |
| **3. Task Cancellation vs. Hardware-Owned In-Flight Buffers (`I1`)** | Lexical borrows (`&`/`^`) and prompt task cancellation guarantee zero leaks (`I1`). | `io_uring` and MCU DMA keep hardware pointers active after a task cancels. | Pass owned `IoBuf` / `^^buf` by value; detach-on-cancel returns `IoBuf` to the ring pool on CQE (ring-accounted under `I1`), and MCU DMA destructors abort-and-wait. |
| **4. Sealed Whole-Program Facts vs. Hot-Reload & Plugins** | Sealed call graphs power zero-overhead effect dispatch, lock-rank proofs, and stack bounds. | Game hot-reload (`D2`) and dynamic plugins add unseen code at runtime. | Require explicit dynamic-boundary interfaces for hot-reloaded modules and re-verify sealed facts on reload before swapping code pointers. |
| **5. Cold Compile-Speed Budgets vs. Transitive Fact Invalidation** | `compiler-speed.md` targets 30M LOC/s (2.8/7.0 ns/line phase budgets) with caches off (`#6966`). | Whole-program sealed facts (effects, lock ranks, stack bounds) propagate transitively across packages. | Compute per-function summary facts locally during `jet check` and combine summaries in a single linear DAG pass; keep caches off by default unless an opt-in spelling is balloted. |
| **6. Hermetic Builds vs. Live Schema Introspection (D8)** | Reproducible offline builds must never touch external databases during `jet build`. | Developers want compile-time verification of SQL queries against real schemas. | Verify SQL exclusively against a committed schema snapshot hashed in `.jet/lock` (`sqlx` pattern); refresh snapshots via explicit `jet db snapshot`. |
| **7. Priority 3 Rich Diagnostics vs. MCU Flash Budgets (D7)** | `philosophy.md:40–46` forbids stripping diagnostic clarity for speed or size. | Small MCUs cannot hold kilobytes of UTF-8 format strings in flash. | Use `defmt`-style deferred host formatting (intern strings into non-loaded `.jet.defmt` ELF section; send compact IDs + raw args over SWO/RTT). |
| **8. Static Effect Safety vs. Third-Party `FFI` / `Unsafe` (D10)** | Effect ceilings (`-[!Net, !FS]>`) promise least-privilege behavior. | A transitive dependency using `#FFI` or `#Unsafe` can invoke raw syscalls directly. | Compile untrusted dependencies as WASM Component sandbox guests (`#6930`) with host-enforced capability imports; enforce binary-level Landlock/seccomp at process startup (`#6697`). |
| **9. Zero-Cost Value Handles (`Slots`) vs. Cyclic Object Graphs (D9)** | `E0221` statically prevents reference-cycle leaks with zero GC pauses. | Creative apps and widget trees naturally model arbitrary user graphs. | Default to generational `Slots<T>` handle trees in the `ui` battery; allow scoped `#Policy(gc)` (`#6295`) only where cyclic object graphs are genuinely required. |
| **10. Presburger Certificate Determinism vs. Full SMT Expressiveness (D6, D10)** | Native Presburger + bit-vector certificates (`ProveSolver.jet`) are fast, dependency-free (`I6`), and never flake. | Nonlinear tensor shapes (`B*T == N`) and raw-pointer separation logic exceed decidable arithmetic. | Discharge linear/bit-vector obligations statically with certificates; enforce nonlinear shapes at boundaries (`#7024`) and raw-pointer `#Unsafe` invariants via sentries (`R0801`–`R0803`) + model checking (`#6703`). |

---

## Peer-Review Adjudication Log (2026-12-01)

Following an independent cooperative + adversarial review against live `dev`, every finding was re-verified directly against source files and Tower records before finalizing this report:

### (a) Accepted & Applied
- **Platform reality preamble & gating:** Explicitly documented that `Compiler/JetBackend/Source/` emits x86-64/Linux/ELF only today (`#4136` AArch64 and `#525` macOS/Windows frozen), that 30M LOC/s is a budget target (`compiler-speed.md`), and gated non-x64/non-Linux levers accordingly.
- **Credited shipped baseline accurately:** Corrected `#Layout(columnar)` v1 (shipped in `LayoutColumnar.jet`, `S5ColumnarWitness/`, `E1105`) and reframed D2 around **Columnar v2**; credited `#Layout(c, align(#build.cpu.cache_line))` (`DeclarationMarkers.jet`, `FactReads.jet:886`), `#FFI(asm)` (`X64/InlineAsm.jet`), native certificate-checked `jet prove --lens solver` (`ProveSolver.jet`), `jet perf --lens memory|topdown`, `--record`/`--replay`, Landlock `x64_confine_reads` (`Loader.jet:1854`), `GPU` `Machine` & `GPU` effect, `Scheduler` trait (`Tasks.jet:98–118`), `Core/DB/Engine` VDBE, `Core/Web` server actions, `#Undo`/`#UndoGroup`, `#Scalar`, `#Policy(gc)`, and `jet run --preview`.
- **Corrected overstated foundations & Pillar 5 debt:** Flagged `Core/Game/Game.jet` (25-line shell over `Sema/Calls/Game.jet`), `Core/Data/Arrow.jet` (23-line shell), `Network` provider (`resolve` only) + `core.files`/`core.net`/`core.http` bypassing providers, `#Persist` scalar-only (`E0622`), `context.scratch` heap fallback (`spec.md:5394–5446`), `Core/Compiler/Compiler.jet` lacking public `JetIR`/codegen APIs, `Compute.jet:16` comment-only transfer receipts, and `#Builtin.Role(...)` hooks in `Core/Mem` and `Core/DB`.
- **Corrected diagnostics, syntax, and owner rulings:** Replaced `E1101` for ECS conflicts with a new code (`I4`), replaced `E0749` with `E0721` (`Diagnostics.jet:8118`) for `#Secret`/`#PII` leakage (noting `#PII` does not currently deny `FS.Write`), removed invented `query<^T>` syntax, fixed `#Pre(#run { ... })` and `distinct Int(lo..hi)`, respected `#6966` (caches off by default) and `D-UI-HOME1=A` (`#6447`, moving `Document<T>` to `Jetpack/Provider/Batteries/ui/`), and removed unsourced performance percentages and "100%" absolutes.
- **Upgraded core engineering mechanisms:** Added `io_uring` ring-owned buffer detach-on-cancel + `epoll` fallback; DST static eligibility proof (`-[!FFI, !Unsafe]>`) + choice-sequence shrinking; durable execution; MMIO `access`/`reserved`/`w1c` semantics; GPU `I9` no-panic contract + SPIR-V/MSL only (dropped DXIL); `defmt`-style deferred fault formatting (instead of stripping); DMA D-cache + abort-and-wait drop protocol; honest OoO vs. in-order MCU WCET split; `sqlx`-style locked schema snapshot + `E0776` compiler-hook note; honest HarfBuzz/AccessKit/3-way-merge vs. CRDT boundaries; native solver extension (no Z3/CVC5); Landlock/seccomp process-level + hostname + Windows AppContainer boundaries; heap secret `MADV_DONTDUMP`/zero-on-free; WASM Component sandbox-guest dependencies (`#6930`, dropping MPK/MTE/CHERI isolation claims); peer benchmarks; prerequisite-DAG multipliers; `I8` surface ledger; and expanded trade-offs matrix.

### (b) Modified / Partially Accepted
- **Dated findings vs. live status columns:** Rather than adding a live `Shipped / Partial / Stub / Card # (phase) / Frozen` tracking column (which conflicts with `AGENTS.md`'s rule that `Docs/Research/` keeps dated findings and never duplicates live Tower work state), the report captures the exact **2026-12-01 baseline snapshot** and cites relevant Tower card numbers and frozen owner constraints strictly as dated architectural context.
- **Runtime loop bounds vs. `#StepLimit`:** Verified in `Compiler/Prelude/Markers.jet:862–873` that `#StepLimit(steps:)` is a compile-time evaluation step budget on `.Constant`/`.Declaration` (`E0952`), not a runtime WCET loop bound. Therefore, the report keeps `#StepLimit` distinct rather than overloading it for runtime loop bounds.

### (c) Rejected With Evidence
- **Claim that `protocol` is not a keyword in Jet (`F8`):** Rejected after direct verification on `dev`. `Compiler/JetFoundation/Data/Syntax/EffectsSurface.jet:58` defines `KW_PROTOCOL: "protocol"`, and `Compiler/JetParser/Source/Parser/Declarations/ItemHeads.jet:60` + `Protocols.jet:35` actively parse contextual `protocol Name { ... }` declarations alongside `#Protocol([...])`. The report retains the substantive engineering correction (neither form yet implements distributed wire framing or crash/timeout branches) and flags unifying the two live forms under `I8`, while accurately recording that both exist in `dev`.
