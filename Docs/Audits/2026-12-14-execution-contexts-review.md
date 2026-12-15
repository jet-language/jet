# Execution contexts: one row rule, and non-suspending sections (design review)

- **Date:** 2026-12-14
- **Card:** G3 "One rule for execution contexts" (criteria c1–c6, c6 added 2026-12-14)
- **Baseline:** `dev` at `743ace5c7a0` (Batch-21). Every line reference below was read at this
  baseline. No compiler was run against it: the installed `jet` (`a0.0.47`, `b818104241`) is not
  this baseline. Every behavioral claim here therefore rests on reading code, a registry row or a
  committed fixture, and says which.
- **Relation to prior work:** this builds on and corrects
  `Docs/Audits/2026-12-05-execution-contexts-review.md` (baseline `f73530c55ea`, verdict "PASS,
  build after B1–B5"). None of that review's ballots B1–B5 reached Tower, and none of its gap rows
  R1–R9 became criteria. This review re-verifies its inventory, carries forward what still holds,
  and replaces its central recommendation (a new Core context trait) with a smaller one that needs
  no new concept.

## 1. Summary

Jet already has the rule P17 asks for. The spec's "One rule on every rung" (`Docs/Spec/spec.md:3720-3731`)
says every place that holds code has a row: a ceiling plus denials. A denial above always wins,
and a nested row may only narrow. An execution context is a rung whose row is declared once,
somewhere other than the code it governs: a target machine, a Core callback parameter, an
interrupt vector, a compile-time evaluation. The defect is not a missing rule. It is that at least
fourteen checks re-derive context rows by hand, each with its own walk and its own code, and most
of them give no call path.

The unified design has three parts:

1. A context row is an effect bundle that may hold denials, declared by Core or a package.
2. Every root that enters a context is checked under that row by the existing rung checker.
3. E0749 reports every refusal, with the call chain it already promises but does not print.

On c6 the verdict is **sound in part and unsound as written**:

- Interrupt handlers and interrupt-masked sections are truly non-suspending, and refusing
  `Time.Wait` there is right.
- A DMA completion handler is an interrupt, so the same refusal covers it. But *awaiting* a DMA
  transfer is a wait by the ratified board design. A rule forbidding `Time.Wait` "in DMA sections"
  would forbid DMA's own completion wait.
- An "MMIO section" names no context. An MMIO access is a single volatile operation and never
  suspends.
- No masked-section, DMA or MMIO-section construct exists in Core, Prelude, sema or the spec.
  Adding one is a public-API decision.

c6 needs an owner ballot to fix its scope before anyone builds it. Workers may not reword it.

There is also a soundness hole that c6 depends on. The callback-bound checker treats an opaque
callee as reaching "all grantable roots plus Panic and Unsafe" (`Checks.jet:7726-7730`, `:7740-7744`),
and it skips a call edge that has no node (`:7737`). Neither path adds `Time.Wait` or `Mem.Alloc`.
So today a denial of waiting or allocating fails *open* through any opaque call.

## 2. Grounded current state (`743ace5c7a0`)

### 2.1 The rule that exists

| Fact | Where | Note |
|---|---|---|
| A rung is a ceiling plus denials; a denial above wins; a nested row only narrows | `Docs/Spec/spec.md:3720-3744` | This is c2's subset rule, already the spec |
| Subset helpers | `Compiler/JetSema/Source/Sema/Effects/Checks.jet:1726` `sema_effect_without_deny_only`, `:1738` `sema_effect_uncovered`, `:1761` `sema_effect_core_kernel`, `:1768` `sema_effect_covered`, `:1781` `sema_effect_covered_one` | `uncovered` strips deny-only effects before testing the ceiling, so `-[]>` admits `Time.Wait`, `Mem.Alloc` and `Panic` |
| Deny-only definition | `Compiler/JetFoundation/Source/Policy/Authority.jet:37` (`Time.Wait` leaf), `:54` (roots Mem, Panic, Unsafe), `:70-93` `authority_is_deny_only` | The one intended source |
| The `Time.Wait` registry row | `Compiler/JetFoundation/Data/Syntax/EffectsSurface.jet:34-38` | Defines `Time.Wait` as waiting **and** monotonic clock reads (`clock_mono_ns`): "deny-only… inferred and forbiddable, never a requested grant" |
| A denial-only row sets no ceiling | `Tests/UI/prohibited_effect_denial_only_row.jet:1-4` | Settled semantics that the design below relies on |
| Callback denial (E0747) | `Checks.jet:7718-7772` `sema_effect_check_callback_bounds`; `:9577-9585` diagnostic | Works for `fn(…) -[!Panic]>` (about 20 UI fixtures, e.g. `Tests/UI/Effects/panic_deny_container_fn_unification.jet`) |
| Block denial `#FX(!E) { }` | `Checks.jet:9537-9546` `sema_effect_region_denied_diagnostic`; fixtures `Tests/Cases/Effects/FxBlockFormAcceptsDenials.fixture/` | No fixture uses `!Time.Wait` in a block |
| Bundles | `Compiler/Prelude/Effects.jet:140-147` (`Ambient`, `members: [Mem.Alloc, Panic]`); `Compiler/JetFoundation/Source/Registry/EffectVocabulary.jet:149-157`, `:700-882` | Scanned only from the toolchain Prelude; at least 2 members; members must be declared effects, never `!E` |
| Library deny-only effects | `spec.md:5868-5875` (`#Effect(deny_only: Bool)`) | A package can already declare a deny-only effect |

### 2.2 Where `Time.Wait` is inferred

| Site | Where |
|---|---|
| `Shared` protocol access, except scalar `read/get/set/replace` and `try_guard_*` | `Compiler/JetSema/Source/Sema/SharedAccess.jet:180-197` |
| Channel `send` (not `try_send`); receive | `Calls/Concurrency.jet:322-323`; `:667` |
| `SharedGuard.wait` | `Calls/Memory.jet:681` |
| Task join | `Ownership/TaskGroups.jet:1485`, `:1516` |
| Ambient `input` | `Calls/Direct.jet:972` |
| `core.time.sleep`; `sleep_until` declared `-[Time]>` while calling `sleep` | `Core/Time/Time.jet:93`, `:4960` |
| Runtime rows `clock_mono_ns`, `sleep_ns`, terminal reads and writes | `Compiler/JetFoundation/Source/Registry/RuntimeInterface.jet:16`, `:17`, `:38-53` |
| Service traits | `Core/Effects/Providers.jet:67` (Net), `:712` (Exec), `:359-361` (`TimeWait`, with no default provider) |
| Spec: the monotonic clock is ruled under `Time.Wait` | `Docs/Spec/Reference/host-reads.md:74` |

Two inconsistencies follow.

- **Line writes.** `print` is recorded by an intrinsic as `IO` (`Calls/Direct.jet:836`, `:922`), and
  the UI fixture comment at `prohibited_effect_denial_only_row.jet:2,10` says a `!Time.Wait` function
  "may print". Yet `core.term`'s writer calls `terminal8_write_stdout`, whose runtime row carries
  `Time.Wait` (`RuntimeInterface.jet:38-53`, `Core/Term/Term.jet:1898`, `:1928`). Whether writing a
  line waits has two answers.
- **Clock reads.** Reading the monotonic clock is non-suspending on every board (SysTick, DWT,
  `CNTVCT`), but it is classified as a wait. An ISR that timestamps an event would be refused.

### 2.3 Context checks that re-derive a row by hand

All but one of these are carried from the prior review and re-located. All are live at this baseline.

| # | Context | Mechanism today | Code | Call path in report? |
|---|---|---|---|---|
| 1 | Function or `#FX` block denial | `Checks.jet:2079-2080` passes `[node.name]`; `:9537-9546` passes `["#FX"]` | E0749 | **No.** Only Panic (`sema_effect_panic_chain`) and Unsafe build a chain. The registry `why` (`Compiler/Prelude/Diagnostics.jet:8832-8834`) claims "the call chain that reaches it" for every case, so it overclaims |
| 2 | Target denial (no OS, browser) | `Compiler/JetSema/Source/Sema/TargetDenials.jet:63-150`, its own BFS over call and value edges | E1123 (`:440`), E3310, E3311 (`:488`) | No |
| 3 | No-OS module reach | `Calls/Core.jet:705-715` `sema_call_core_no_os_hint` (hard-coded module list) and E3301 at `:724`; `Statements/MarkedBlocks.jet:318` (`#Live`); `TargetDenials.jet:160`, `:382` | E3301 | No |
| 4 | MMIO literal address | `TargetDenials.jet` header `:1-11`, `jet_target_validate_mmio` | E3313 | n/a: structural, stays outside |
| 5 | Browser vs server partition | `WebPartition.jet:296` `sema_web_reach`; `:171`; `SEMA_WEB_SERVER_RESOURCES` `:194` = {DB, Secret}; `:250`, `:259` | E-WEB-TARGET-BROWSER, E2824, E2823 | Partial |
| 6 | C callback (no task context) | `Calls/Checking.jet:616-741` | E3218 | No |
| 7 | Comptime: evaluator side | `Compiler/JetEval/Source/IR/Native.jet:1577-1602` | `:1582`, `:1593` go through `jet_eval_diagnostic` (`EvalValues.jet:153-159`), which maps `Effect` to **E3401**: a third meaning for that code. E3411 `:1597`, E3410 `:1601` | No |
| 8 | Comptime: sema side | `Checks.jet:1414`, `:1515`, `:1533` (`method == "fetch"`), `:1543`; `:3570` `sema_effect_comptime_foreign_paths` | E3403, E3412 | Partial |
| 9 | Launch and hook path | `Checks.jet:3717` `sema_effect_launch_path`, E3410 second meaning at `:3749` | E3410 | Partial |
| 10 | Debugger eval probe | `EvalProbe.jet:464-497`, ceiling `:579` = {State.Read, Context.Read} | E0747 reused | No |
| 11 | Pure root | `PureRoot.jet:30-191`, `:188` | own | No |
| 12 | Memory search under a denial | `Checks.jet:10338`, E3303 `:10425`, `:10431` | E3303 | Witness, not a path |
| 13 | GPU kernel | `Kernel.jet:11-41` (29-name allowlist); `ComputeValidation.jet:194` `sema_compute_forbidden_effects`, `:208` | E1102 (effect half) | No |
| 14 | Realtime callback | `Core/Rt/Rt.jet:104` `on_buffer: fn([Float]) -[]>` | none fires for `Time.Wait` or `Mem.Alloc` | — |
| 15 | Interrupt handler | see 2.5 | none | — |

### 2.4 Copies of the deny-only set, which must collapse to `authority_is_deny_only`

- `Checks.jet:1726` (strip before ceiling); `:9552-9560` `sema_effect_deep_check_over` (skips Panic, Mem, Unsafe).
- `ComputeValidation.jet:194-201`.
- **New:** `Compiler/JetLSP/Source/LSP/Footprint.jet:475`: `is_deny_only: eff == "Panic" || eff == "Mem" || …`.
  It omits `Time.Wait` and `Unsafe`, so Extract Function can write `-[Time.Wait]>` into a generated
  allow row. This is a live drift bug.

### 2.5 Interrupts, DMA and MMIO

- **The marker exists but is never enforced.** `#Interrupt(vector, [Effect, …])` is registered
  (`Compiler/JetFoundation/Data/Syntax/CoreSurface.jet:186-187`, `Policy/MarkerNames.jet:50`, hook
  `Policy/MarkerHooks.jet:91`) and declared in `Compiler/Prelude/Markers.jet:857-867` with
  `effects: [Effect]`, "the bounded effect row an interrupt handler may use". Sema checks only that
  each element is a known effect name (`MarkerRules.jet:1174-1184`; the hook defers argument 1 at
  `:1198-1201`). No test, example or Core file applies it (repo grep for `#Interrupt(` finds only the
  Prelude doc and a research note). Nothing checks the handler body against its list.
- **Polarity defect.** Even if the marker's list were enforced as a ceiling, `sema_effect_uncovered`
  strips deny-only effects first (`Checks.jet:1738`). So `#Interrupt(V, [])` would still admit
  `Time.Wait`, `Mem.Alloc` and `Panic`. A positive list cannot express "must not suspend".
- **Second, opposite-polarity copy.** `TargetInterruptFact{name, vector, forbidden_effects, bounded}`
  (`Compiler/JetFoundation/Source/Target/TargetFacts.jet:55-60`) is a denial list on the profile side,
  validated only for spelling (`TargetMachine.jet:1299-1319`, `InvalidInterruptEffect`).
  `UnknownInterrupt`, `InterruptEffectForbidden` and `InterruptHandlerUnbounded` (`TargetMachine.jet:124-126`)
  are built only in `Compiler/JetFoundation/Tests/Target/TargetMachine.jet:350-352`. Production
  machines always carry `jet_target_hardware_empty()` (`TargetMachine.jet:140-147`), and the facts
  are only projected to JSON (`:462-466`).
- **DMA.** `TargetDMAChannelFact` (`TargetFacts.jet:62-78`) has no Core surface; `core.dma` does not
  exist. The ratified board design takes the buffer by `^` and **returns it from a completion wait**.
- **MMIO.** Access goes through `core.mem.volatile_read` and `volatile_write` (`Core/Mem/Mem.jet:288`,
  `:301`) and the literal-address check E3313. `MMIOPolicy` (`TargetFacts.jet:216-221`) describes
  regions, not a context.
- **Masked sections.** No interrupt-masked or critical-section API or marker exists in Core, Prelude,
  sema, the spec or `Jetpack/Provider/Batteries/embedded/` (grep). `Docs/Spec/Guides/embedded.md`
  does not mention interrupts.
- **Closed cards.** The realtime-boundary and board-interrupt feature cards are closed as "done".
  Their plans promised "a handler that may not allocate or wait" and a realtime row that forbids
  allocation and blocking. Neither holds in code (2.3 rows 14 and 15). Closed cards are never
  reopened, so these regressions belong on this card (see 6).

### 2.6 Machines and provider binding

There are three consumers of one fact.

1. **Core** `Core/Target/Target.jet:29-135` `MachineFacts`, with `effect_slots()` `:65-88`,
   `provider()` `:98-118` and `row()` `:128-134`. The Time slot is irregular: with no clock it is
   `Time`; otherwise it is `Time.Wait`, provided only if both a clock and sleep exist.
2. **Foundation** `TargetFacts.jet:241-266` `TargetMachine`, with `jet_target_machine_hosted` `:179`,
   `_bare_metal` `:203`, `_wasm_browser` `:668`, `_wasm_wasi` `:689`. Its denials are
   `jet_target_machine_denied_effects` (`TargetMachine.jet:562-565`: {Exec, FFI} for browser only)
   and `jet_target_hosted_effects` (`:570-572`: {Net, FS, Env, Exec}). These disagree with Core's
   Web machine.
3. **Driver (new since the prior review)** `Compiler/JetDriver/Source/Driver/TargetProviders.jet`.
   Its `JET_DRIVER_TARGET_PROVIDER_BINDINGS` (`:35-102`) maps machine fields to `core.effects`
   traits. `jet_driver_bind_effect_context_providers` (`:233-278`) wraps the entry `run` or `main`
   body in a generated `#Context(…)` parsed from generated source. Only Uppercase provider struct
   names bind. There is no `sleep` → `Time.Wait` row. Sema still never reads `MachineFacts.row()`
   for denials.

The third consumer creates a gap the prior review could not see. Providers bind only around the
**entry body**, but `#Effect` dispatch reads the current task's context chain (`spec.md:5876-5880`).
An interrupt handler, a realtime callback and a C callback run on no task, so a `Time.now_ms()`
inside one falls back to the trait's `default:` host provider. On a bare-metal board that provider
does not exist. E3218 (row 6) already refuses exactly this for C callbacks. Interrupt and realtime
contexts need the same refusal (`!Context.Read` and every task-chain `#Effect` dispatch), or the
driver must bind providers statically per root.

### 2.7 The fail-open hole

`sema_effect_check_callback_bounds` (`Checks.jet:7718-7772`) has three paths that let a deny-only
effect through:

- An opaque or maximal lambda obligation unions `authority_grantable_roots()`, `Panic` and, outside
  Core, `Unsafe` (`:7726-7730`).
- A pass-through callee does the same (`:7740-7744`).
- An edge with no node is skipped (`:7737`, `?? skip`; the eval probe documents the same policy at
  `EvalProbe.jet:470-471`).

`Time.Wait`, `Mem.Alloc` and `Mem.Rc` are never added. A callback parameter typed `-[!Time.Wait]>`
therefore accepts a lambda that calls through an opaque trait object or a pass-through helper that
blocks. Any c6 enforcement built on this path inherits the hole. The function-row denial path
(`:2079`) needs the same audit before it is trusted.

## 3. Strongest existing solutions

| System | Mechanism | Lesson for Jet |
|---|---|---|
| **Ada / Ravenscar** (Ada RM 9.5.1 "potentially blocking operations"; Annex D.13; `pragma Detect_Blocking`, RM H.5; SPARK/GNATprove static check) | Protected actions (ceiling-priority, interrupt-level) may not call a potentially blocking operation; Ravenscar makes it a checked error | The closest precedent for c6. The forbidden set is "potentially blocking" (Jet's `Time.Wait`). An entry call or delay inside a protected action is the error. Waiting for I/O completion happens *outside*, on a task released by the interrupt. DMA is not a context |
| **Clang function effect analysis** (`nonblocking`/`nonallocating`, clang.llvm.org/docs/FunctionEffectAnalysis.html) and **RealtimeSanitizer** | Effect attributes on functions and function types; the callee must be verified or declared. A call to an unannotated external function is diagnosed; notes give the chain | Fail **closed** on opaque callees; report the chain. Jet's `:7726` path does the opposite |
| **Swift performance annotations** (`@_noLocks`, `@_noAllocation`, `docs/PerformanceAnnotations.md` in swiftlang/swift) | SIL-level check; unknown calls are errors | Fail closed again; the check runs after specialization, matching Jet's solved graph |
| **Linux kernel** (`might_sleep()`, "BUG: sleeping function called from invalid context", lockdep, `GFP_ATOMIC`) | Runtime debug assertions per context | Shows the cost of *not* checking statically: the bug class is found only on the path that executes. Allocation context is a parameter (`GFP_*`), which matches Jet's `Mem.Alloc` denial |
| **Rust embedded**: `critical-section` crate (`with(|cs| …)` token), `cortex_m::interrupt::free`, **RTIC** (priority-ceiling resources, run-to-completion tasks), **Embassy** (interrupt executors) | A masked section is a *closure API*; a token type proves masking. No static no-block check: a `Mutex::lock` inside `free` compiles | Jet can do strictly better: the closure-API shape is right (no new syntax), and its parameter row adds the no-wait proof Rust lacks |
| **seL4 / CAmkES** | Interrupts become notifications to a thread; user code never runs in interrupt context | A design alternative: handlers only signal. Jet's `Shared` scalar rail (wait-free, `SharedAccess.jet:180-197`) is exactly the signal primitive |
| **WASI worlds / Component Model**, **Roc platforms** | The host world or platform is the provider set; the app can call only what it imports | The machine context is a provider set; matches `MachineFacts.provider()` |
| **Koka** row-polymorphic effects | One row discipline for every boundary | Jet already has this (rungs); contexts should not add a second discipline |
| **CUDA** `__host__`/`__device__` execution spaces | Per-space annotations, hard-coded call-compatibility rules | The anti-pattern: a fixed space list in the compiler (Jet's `Kernel.jet:11-41` allowlist) |
| **Go** `//go:nosplit`, `//go:nowritebarrier` | Ad-hoc directive per runtime context | The anti-pattern of 2.3: one directive and one check per context |
| **Zig** | No effect system; `callconv(.Interrupt)` changes ABI only | Confirms that the ABI shape of a handler is structural and separate from the effect rule |

## 4. Unified architecture

### 4.1 One concept: a context is a named rung row

A context row is an ordinary effect row: a ceiling (what the context provides) plus denials (what it
refuses). Two settled facts make that enough:

- Deny-only effects are never granted, so "a context provides set P" cannot refuse them. A context
  must state denials explicitly. The prior review's attack 1 still stands, and the `#Interrupt`
  polarity defect (2.5) is a live instance of it.
- A denial-only row sets no ceiling (`Tests/UI/prohibited_effect_denial_only_row.jet`), so a
  "no-suspend" context does not accidentally make code pure. The same fact means a denial-only
  bundle can never be a whole context row on its own (see "The ceiling is not optional" below).

**Declaration (c2, c4).** The declaration is an `Effect` bundle, extended in two ways:

- members may be denials, and
- packages, not only the toolchain Prelude, may declare bundles.

The proposed declaration below is illustrative; its name is an owner choice.

```jet
/// Code that must finish without suspending or touching the heap.
NoSuspend: struct {
    impl Effect {
        members: [!Time.Wait, !Mem.Alloc, !Mem.Rc],
    }
}
```

A row entry expands textually: `-[NoSuspend]>` means `-[!Time.Wait, !Mem.Alloc, !Mem.Rc]>`, and
`-[NoSuspend, IO]>` adds the ceiling `IO`. Writing `!NoSuspend` for a bundle that holds denials
must be refused. Denial bundles do not exist yet, so that validation is new work, not existing
row-entry validation; it needs its own gap row (R11) and UI snapshot. The ≥2-member rule is kept:
one denial is written directly.

**The ceiling is not optional.** Because a denial-only row sets no ceiling
(`prohibited_effect_denial_only_row.jet`; `Checks.jet:1726`), writing the realtime callback as
`fn([Float]) -[NoSuspend]>` would *widen* it. Today `on_buffer` is `-[]>`, a pure ceiling. Under
`-[NoSuspend]>` it would admit everything except waiting and allocating, including FS, DB, Log
and Env calls, because none of those providers carries `Time.Wait` (`Core/Effects/Providers.jet`:
`Time.Wait` appears only on Net `:67`, `:95`, `TimeWait` `:359` and Exec `:712`, `:734`). Those
calls would then be admitted inside an audio callback, an ISR or a masked section, and A3 covers
only FFI. So every context row is a ceiling **plus** denials, and the context states the ceiling.
No single-row spelling for "empty ceiling plus denials" exists today:

- `-[]>` strips deny-only effects before testing the ceiling (`Checks.jet:1738`), so it admits
  `Time.Wait` and `Mem.Alloc`.
- Writing a deny-only root as a ceiling entry, for example `-[Panic, !Time.Wait]>`, is refused as
  `Jet.PanicGranted` (`Tests/UI/panic_effect_grant.stderr`).

B8 must choose the mechanism. Option (a): a context bundle states its ceiling as well as its
denials, so `-[NoSuspend]>` expands to the empty ceiling plus the three denials and
`-[NoSuspend, IO]>` to the ceiling `IO` plus them; the spelling of that ceiling is a new name and
part of B8. Option (b): classify blocking FS, DB, Log and Env I/O as `Time.Wait` (B9), so the
denial alone refuses it; this still admits non-blocking effects that the pure row refuses today.
This review recommends (a).

This collapses an existing concept instead of adding one (I8): bundles already expand in rows
(`-[!Ambient]>`). It retires the prior review's proposal of a new Core context trait.

A **machine** stays a `MachineFacts` value. Its context row is `row()` (`Core/Target/Target.jet:128-134`),
the same derivation the driver already uses for provider binding. One reader produces both the
`#Context` bindings and the row; `jet_target_machine_denied_effects` and
`jet_target_hosted_effects` are deleted.

**Entry (no new syntax).** Each root that enters a context gets that context's row as its
outermost rung:

| Context | Root | Row source |
|---|---|---|
| Target machine | entry `run`/`main`, exported symbols, test roots, `#Interrupt` handlers | `MachineFacts.row()` of the selected profile |
| Interrupt handler | the function under `#Interrupt(vector)` | machine row ∪ a Core interrupt bundle ∪ the vector's `forbidden_effects` from the board |
| Realtime callback | `rt.callback`'s `on_buffer` | its parameter row, written in Core: `fn([Float]) -[NoSuspend]>`, where `NoSuspend` carries the empty ceiling (B8 option a), so the row stays at least as narrow as today's `-[]>` |
| Masked section | the closure of a Core API (shape in B8) | its parameter row, `-[NoSuspend]>` with the same empty ceiling |
| C callback | exported C entry | a Core bundle that denies task-chain dispatch (replaces E3218) |
| Compile time | `@`/`#run` roots, hooks | a Prelude comptime bundle (replaces E3403, E3410's hook meaning, E3412, the E3401 eval meaning) |
| Debugger probe | probe expression | the existing `-[State.Read, Context.Read, !Unsafe]>` written as a bundle |
| GPU kernel | `#Kernel` functions | a Prelude kernel bundle (the effect half of E1102); the 29-name allowlist becomes `-[]>` rows on those Core functions |
| Browser partition | browser roots | the Web machine row; `DB`/`Secret` denials move into it |

A context added by a package is a bundle plus an API that types a callback parameter with it. That
needs no compiler change, so c4 is provable by one test context declared in a fixture package.

### 4.2 One checker, one diagnostic (c3)

The rung checker is the only walk. Rows 2, 3, 5, 6, 8, 9, 10, 11 and 13 of 2.3 delete their own
BFS. The witness search runs once over the solved graph, the shortest path from the root to the
first node whose direct facts hold the uncovered or denied effect. It is the path
`sema_effect_panic_chain` already builds for Panic, generalized.

Every refusal is **E0749 ProhibitedEffectReached**. Its registered meaning, "An effect reached past
the ceiling or prohibition that governs it" (`Diagnostics.jet:8826`), already describes a context
refusal, so absorbing contexts widens *where* it fires, not *what* it means. Each report gains two
lines:

- `Context:` names the bundle or machine and where it was declared;
- `Call chain:` is printed for every effect, as `why` already claims.

The alternative, a fresh code, is ballot B4. It conflicts with the ratified "dedicated rows by fact
family" diagnostic decision (B6), and the owner must supersede that decision for c3 to land.

Structural checks stay outside (B5): E3313 MMIO addresses, E3302 widths, OS dispatch, sendability,
C ABI shapes, and the kernel's non-effect shape rules.

### 4.3 c6 under the architecture

- **Interrupt handler.** The board's vector row is checked against the body. The interrupt bundle
  refuses `Time.Wait`, `Mem.Alloc`, `Mem.Rc` and task-chain dispatch (2.6). The marker's positive
  `effects:` list is deleted, because the handler's own arrow row is the one spelling (B8). The
  vector's `bounded` flag stays a structural check; termination is not an effect.
- **Masked section.** A Core closure API whose parameter is `fn() -[NoSuspend]> T`, with
  `NoSuspend`'s empty ceiling (4.1), as in Rust's
  `critical-section` shape. The proof Rust lacks comes from the existing row.
- **DMA.** `start(channel, ^buffer)` is ordinary code. Waiting on the transfer carries `Time.Wait`,
  because it *is* a wait, so it is refused inside a handler and allowed in a task. The completion
  handler is an interrupt context.
- **MMIO.** Not a context. Volatile reads and writes carry no `Time.Wait`. A status-register spin
  loop is not `Time.Wait` either, and refusing it would need a termination rule, not an effect.
- **`#Deadline`** inside a no-suspend context is refused, because its body's wait is still a wait.
  The deadline carrier changes the failure type, not the suspension.
- **Clock reads.** `clock_mono_ns` tagged `Time.Wait` makes an ISR timestamp a false positive. The
  fix is to split "read the monotonic clock" from "wait" (B9). Until then an interrupt can read time
  only through an explicitly bound non-waiting provider.

### 4.4 Invariants

| Inv. | How it holds |
|---|---|
| I1 | Fail-closed opaque callees (2.7) are a precondition, not an optimization; without them `!Time.Wait` and `!Mem.Alloc` are unsound |
| I2/I3 | All checks stay in sema; codegen receives only the handler's ABI shape; no backend probing |
| I4 | One code (E0749) with chain and context lines; every retired code is deleted with its snapshots re-blessed; E3401 loses its third meaning |
| I5 | One example per context family with goldens (6) |
| I6 | No dependency |
| I7 | No new keyword. `!` inside a bundle's `members:` list (`members: [!Time.Wait, !Mem.Alloc, !Mem.Rc]`) is an existing sigil in a **new grammar position**, gated on B1. The bundle ceiling (B8 option a) is a new name. New Core names (`NoSuspend`, the masked API) go to ballot |
| I8 | Bundles absorb contexts; fourteen checks collapse to one |
| I9 | The rule is sema-only and erased, so O0, O1, O2, web and comptime report the same code; the comptime context is a row, not an evaluator branch |

## 5. Attack matrix

| # | Attack | Verdict | Mitigation |
|---|---|---|---|
| A1 | A provider set cannot refuse deny-only effects | **Holds** | Contexts carry denials; an `#Interrupt` list as a ceiling is rejected (2.5) |
| A2 | An opaque callee, pass-through helper or missing node launders `Time.Wait` | **Holds today** (`Checks.jet:7726-7744`, `:7737`) | Maximal sets add every deny-only effect; a nodeless edge under a denial is refused, never skipped |
| A3 | FFI blocks invisibly | Holds | Inside a `Time.Wait`-denied rung, a foreign call counts as waiting unless its binding row states `!Time.Wait` (the Clang rule) |
| A4 | Inline `wfi` or other `#Unsafe` waits are invisible | Accepted | `#Unsafe` is the audited escape; `!Unsafe` in the interrupt bundle is optional (B7) |
| A5 | An ISR on a task-less stack reads the host default provider | **New, holds** (2.6) | The interrupt and C-callback bundles deny task-chain dispatch; static per-root binding is a later option |
| A6 | Textual bundle expansion makes `-[NoSuspend]>` mean pure where a context wanted only denials | Refuted | The ceiling is the one the context's bundle states (4.1); `-[NoSuspend, IO]>` widens it to `IO`. A denial-only row written without such a bundle still sets no ceiling (UI fixture) |
| A7 | Widening E0749 is "reusing a code for a new meaning" (I4) | Partly holds | Its registered meaning already covers it; still a ballot (B4/B6) because a ratified diagnostic decision says otherwise |
| A8 | Priority inversion, nested masking | Out of scope | Structural, so not effects; ceiling-priority analysis (RTIC) is separate work |
| A9 | The scalar `Shared` rail is not wait-free on targets without CAS | Holds on some cores | The board's `Shared` lowering must prove wait-free or record `Time.Wait`; a target fact |
| A10 | Clock reads false-positive in an ISR | Holds | B9 |
| A11 | `print` waits or does not (2.2) | Holds | One answer before c6 lands: the intrinsic records what the runtime row records |
| A12 | The machine row requires sema to evaluate profile Jet | Holds | The driver's literal reader is the single reader; sema receives a resolved row, never re-parses |
| A13 | The driver's generated `#Context` AST rewrite is a second mechanism | Holds | It stays for provider binding only; denials come from the row; both come from one `MachineFacts` read |
| A14 | Bootstrap: Prelude and `EffectVocabulary` are baked at compiler build | Holds | Staging in 6 |
| A15 | About 300 fixture pins change wording | Holds | One re-bless batch; every changed `.stderr` is reviewed against the spec |
| A16 | A denial-only context admits blocking FS/DB/Log I/O: `on_buffer: fn([Float]) -[NoSuspend]>` with denials only widens today's pure row to "anything except wait and alloc" | **Holds** for a denial-only bundle (4.1) | Every context row carries a ceiling (B8 option a); or blocking FS/DB/Log/Env I/O is classified as `Time.Wait` (B9 option b) |

## 6. Verdict, ballots, gaps and binding cutover

**Verdict:** **PASS for c2–c5, provided ballots B1–B9 are ratified and the owner rewords c2 and c4
(below). c6 must not be built until B7
and B8 are ratified.** The fail-open hole (A2) is a soundness defect independent of this card.
Fixing it is the first build step, and it goes in a different card's lane only if the owner says
so.

### Ballots (owner-gated)

As of 2026-12-14 no ballot from this review is on Tower.

| ID | Question | Recommendation |
|---|---|---|
| B1 | How is a context declared? | Bundle with `!` members, package-declarable (replaces the prior review's trait) |
| B2 | How does code name a context? | The existing row: arrow, function type, `#FX`; no marker |
| B3 | Explicit denials in contexts | Yes; required by A1 |
| B4 | The one code | Widen E0749 rather than mint a new code |
| B5 | What stays structural | As 4.2 |
| B6 | Supersede "dedicated rows by fact family" for effect-row refusals | Required for c3 |
| B7 | c6 scope: interrupt handlers and masked sections are in; DMA *completion handlers* are interrupts; DMA *await* is out; MMIO is not a context; `!Unsafe` in the bundle or not; every context row carries a ceiling as well as denials (A16) | As stated |
| B8 | Surfaces: the masked-section Core API and its name; dropping `#Interrupt`'s `effects:` argument in favor of the handler row; the `NoSuspend` name; how a context bundle states its ceiling (4.1 option a) | Closure API; drop the argument; the bundle states its ceiling |
| B9 | Split monotonic clock reads from `Time.Wait`. Alternative option for A16: classify blocking FS/DB/Log/Env I/O as `Time.Wait` (4.1 option b) | Split the clock; keep blocking I/O out of `Time.Wait` and solve A16 with the bundle ceiling; the registry text at `EffectsSurface.jet:34-38` changes with the split |

**Card text.** c2 reads "Each execution context is declared as the set of providers it offers…"
and c4 reads "added by declaring its provider set…". B1 and B3, forced by A1, replace provider sets
with bundles that carry denials, which contradicts the literal criterion text. Adopting B1 needs
the owner to reword c2 and c4. Workers may not reword or narrow criteria.

### Gap rows to attach as criteria on this card

- **R1:** realtime row `Core/Rt/Rt.jet:104`: it must refuse `Time.Wait` and `Mem.Alloc` without
  widening past today's pure ceiling (A16).
- **R2:** `#Interrupt` is not enforced (2.5).
- **R3:** machine denial copies disagree (2.6).
- **R4:** E0749 has no chain (2.3 row 1).
- **R5:** the E3401 third meaning.
- **R6:** the LSP deny-only drift (`Footprint.jet:475`).
- **R7:** fail-open callees (2.7).
- **R8:** task-less provider fallback (A5).
- **R9:** the `print` / `Time.Wait` disagreement (A11).
- **R10:** interrupt facts are never populated from a board (`TargetMachine.jet:140-147`).
- **R11:** validation of `!` bundle members and refusal of `!Bundle` for a bundle that holds
  denials; new work with its own UI snapshot.

### Binding cutover

| Step | Files | Change |
|---|---|---|
| 1 | `Checks.jet:7718-7772`, `:2079` | Fail closed on maximal and nodeless edges; `Time.Wait` and `Mem.*` join maximal sets; UI snapshots for both |
| 2 | `Authority.jet`; `Footprint.jet:475`; `Checks.jet:9552-9560`; `ComputeValidation.jet:194-201` | Every deny-only copy calls `authority_is_deny_only` |
| 3 | `Checks.jet` witness search; `Diagnostics.jet:8820-8840` | Chain and `Context:` lines for every E0749 |
| 4 | `EffectVocabulary.jet:700-882`; `Effects.jet`; sema library effects | `!` members; package bundles; Prelude context bundles |
| 5 | `TargetProviders.jet`; `TargetMachine.jet:562-572`; `Core/Target/Target.jet` | One `MachineFacts` reader produces the bindings and the row; delete the Foundation denial functions |
| 6 | `TargetDenials.jet`, `WebPartition.jet`, `Calls/Core.jet:705-724`, `MarkedBlocks.jet:318`, `Calls/Checking.jet:616-741`, `Checks.jet:1414-1543`, `:3570`, `:3717-3749`, `:10338-10431`, `EvalProbe.jet`, `PureRoot.jet`, `Kernel.jet`, `Native.jet:1577-1602` | Delete the bespoke walks; roots get context rungs; retire E1123, E3301, E3303, E3310, E3311, E3412, E2823, E2824, E-WEB-TARGET-BROWSER, E3218, the hook meaning of E3410, the eval meaning of E3401, the effect half of E1102 |
| 7 | `Core/Rt/Rt.jet:104`; callers `Tests/Cases/CoreLib/Fixtures/RtNextDeadlineWithoutTimeImport/main.jet`, `Tests/Conformance/Corpus/Core/Rt/callback.jet`, `Tests/Run/Foundations/Realtime/run.jet`, `Tests/Run/Game/Battery/run.jet` | Realtime row (empty ceiling plus the `NoSuspend` denials, A16); sweep the callers |
| 8 (after B7/B8) | `Markers.jet:857-867`, `MarkerRules.jet:1198`, `TargetFacts.jet:55-60`, Core masked-section API | Interrupt and masked-section contexts |
| 9 | `spec.md` (new "Execution contexts" under the effect system), `Docs/Spec/Guides/embedded.md`, reference pages, editor grammars | c5 |

**Bootstrap staging.**

The Prelude effect-vocabulary reader in the building compiler expects `members: [Effect, Effect]`
and refuses anything else at build time (`EffectVocabulary.jet:811-826`, `build_time_refused`). If
the Prelude gains `!` members before the building compiler's reader accepts them, the seed build
fails. So the reader and the Prelude bundles land in separate stages:

1. The seed builds stage 1 with steps 1–3 and the reader half of step 4 (`EffectVocabulary.jet`
   accepts `!` members, bundle ceilings and package bundles). The Prelude still holds only
   `members: [Effect, Effect]` bundles.
2. Stage 1 builds stage 2 with the Prelude half of step 4 (the context bundles).
3. `jet build --profile dev Compiler -- --rebuild-core` rebuilds Core under stage 2 (step 7's row
   needs the context bundle).
4. Steps 5–6 and 8 land on a stage-3 rebuild.
5. Fixtures are re-blessed on the final stage only.

One heavy job at a time, under the `mkdir` lock.

**Acceptance.**

- UI snapshots: one E0749 refusal with chain per context family (machine, interrupt, masked,
  realtime, C callback, comptime, probe, kernel, browser), plus fail-closed opaque and nodeless
  cases.
- `Tests/Cases/Effects/`: `Time.Wait` denied in an interrupt handler and in a masked section,
  reached directly, through a call, through a callback and through an opaque trait object; a DMA
  await refused in a handler and accepted in a task; `#Deadline` refused inside a masked section; a
  volatile MMIO access accepted.
- c4: a fixture package declares a new context bundle and an API that uses it, with no compiler
  file in the diff.
- `Examples/LowLevel/Embedded/` gets an interrupt-and-realtime example with goldens on O0, O1, O2
  and web (web shows the machine refusal with the same code).
- Close gate: repo-wide `jet check --keep-going` and `jet test Tests/Guards` on the
  batch compiler.
