# Design Review: One Rule for Execution Contexts (`#7015` / P17)

- **Date:** 2026-12-05
- **Card:** `#7015`, *One rule for execution contexts* (Proposal
  `2026-11-24-greenfield-language.md` Part 2, item P17, owner-approved
  2026-11-25)
- **Audited baseline:** the a0.0.47 candidate tree at `f73530c55ea`
- **Supersedes:** `2026-11-26-execution-contexts-review.md` (removed as OBE in
  `e72c67bac93`). That review proposed `E0762`, a code that has since been
  registered as `ContextFieldTypeMismatch`. Its Q1–Q5 were never balloted.
  Every claim below was re-checked against the baseline.
- **Verdict:** **PASS. The mechanism stands, but don't build it until
  ballots B1–B5 are ratified.** Every gap below is a card row (R1–R9) or a
  ballot (B1–B5).

---

## 1. Summary

P17 says a context (a target, the browser, a GPU kernel, an interrupt
handler, a realtime callback, compile time) is a set of available handlers.
Code may run there when that set covers its effect row. A violation gets one
diagnostic that names the uncovered effect and the call path.

The baseline already holds most of the pieces:

- **The subset rule.** The solved effect rows and two helpers already state
  it: `sema_effect_uncovered` and `sema_effect_covered`
  (`Compiler/JetSema/Source/Sema/Effects/Checks.jet:1606`, `:1640`).
- **Provider sets.** For machines, these are declared in Jet source.
  `core.target` (`Core/Target/Target.jet`) gives each `Machine` a `facts:
  MachineFacts{…}` with one provider per service, and `row()` derives the
  machine's denial row from the services it lacks.
- **Swappable providers.** Since `D-EFFECT-TRAIT1` these are `#Effect`
  traits with a `default:` host provider. `#Context(Trait: handler)`
  discharges them statically (`Core/Effects/Providers.jet`, spec
  "Effect provider traits").

What P17 lacks is **one consumer**:

- The compiler never reads `MachineFacts` for denials. It keeps its own
  copies (§3.2).
- Each other context has its own checker, walk, effect list and diagnostic
  code (§3.1). There are **sixteen checkers**, **nine graph walks**, and
  **twenty-plus codes**.
- Two contexts declare a ceiling and never enforce it (realtime,
  interrupts).
- One code means two different things (`E3410`).

The design is sound and follows the strongest prior art (§2). The build is
gated on five owner choices (§5). Three of them touch the public surface:

- how a non-machine context is declared;
- how code says which context it runs in;
- which code the one diagnostic takes.

## 2. Strongest existing solutions

| System | Source | Mechanism | Lesson for Jet |
|---|---|---|---|
| WASI / Component Model *worlds* | <https://component-model.bytecodealliance.org/design/worlds.html> | A world is a named set of imports (what the host provides) and exports. A component links only into a world that supplies every import. | A context is a declared provider set, and placement is a subset check. That is exactly `MachineFacts`. Jet's addition is to state it per effect, not per import. |
| Koka effect rows and handlers | <https://koka-lang.github.io/koka/doc/book.html#sec-handlers> | Row-polymorphic effect types. A handler discharges one effect, and a top-level main may keep only the effects the runtime handles. | Covering a row with handlers is the subset rule. `#Context(Trait: h)` already discharges. The runtime's set of effects it handles is the "context". |
| Clang function effect analysis (`nonblocking`, `nonallocating`) | <https://clang.llvm.org/docs/FunctionEffectAnalysis.html> | Realtime-safety attributes are checked over the call graph. Each violation is followed by notes that walk the chain to the offending call. | This is the realtime context Jet lacks (R1). The diagnostic shape (effect plus a note per call edge) is the c3 target. |
| CUDA execution-space specifiers | <https://docs.nvidia.com/cuda/cuda-c-programming-guide/index.html#function-execution-space-specifiers> | `__host__`/`__device__`/`__global__` restrict callees by space, and calling across spaces is an error. | A per-space callee rule is P17 with spaces as provider sets. CUDA's lesson is that hand-written per-space rules drift. Jet's `#Kernel`, autodiff and GPU machine already disagree (R8). |
| Rust `no_std` / `core` / `alloc` layering | <https://doc.rust-lang.org/reference/names/preludes.html#the-no_std-attribute> | Capability is gated by which crate layers link. A missing `alloc` is a link-level absence. | Gating by module name is coarse and leaks through transitive crates. Jet's hardcoded no-OS module list (§3.1 row 4) is the same coarseness and should become provider absence. |
| Swift global actors (`@MainActor`) | <https://github.com/swiftlang/swift-evolution/blob/main/proposals/0316-global-actors.md> | A declared execution context is attached to functions and closure types. Crossing into it is checked. | A context must attach to callback *types* (the realtime and C callback cases) as well as to functions. B2 must cover both. |

## 3. Live inventory

### 3.1 Every place a context's "what may run here" fact lives

Pins count the files under `Tests/` and `Examples/` that mention the code or
its `Jet.<Name>` at the baseline.

| # | Context | Checker (file:line) | Effect fact it hardcodes | Code(s) | Call path? | Pins |
|---|---|---|---|---|---|---|
| 1 | Pure `-[]>` | `Effects/PureRoot.jet:30-191`, `Checks.jet:2013` | empty ceiling | E3401 ImpureCallInPureContext | yes (`sema_pure_root_find`) | 34 |
| 2a | Compile time, nondeterminism | `Checks.jet:1290-1297`, `1392-1405`, `6408-6415` | Time, Rand | E3403 NondeterminismInPureEval | no | 29 |
| 2b | Compile time, network | `Checks.jet:1412-1430` | `method == "fetch"` (`:1418`) | E3412 ComptimeNetUnavailable | no | 12 |
| 2c | Compile time, foreign | `Checks.jet:3469-3523` | `bound_foreign` | E0956 ComptimeConstructNotSupported | yes | 86 |
| 2d | Compile time, host effects | `JetEval/Source/IR/Native.jet:1575-1600` (**at evaluation, not in sema**) | Tier-2 effect list | E3410, E3411, E3403, plus an **unregistered** message at `:1591` | no | 34 / 31 |
| 2e | Compile time, module values | `JetDriver/Source/Driver/Pipeline.jet:3750` | built-module set | E0643 ModuleValueNotBuilt | no | 20 |
| 3 | Compiler hooks (`meta.events`) | `Checks.jet:3534-3650` | launch = `["Exec"]` | **E3410** (second meaning) | yes (`sema_effect_launch_path`, `:3616`) | (in 34) |
| 4 | No-OS machine, modules | `Calls/Core.jet:672-698`; `TargetDenials.jet:132-235`; `Statements.jet:1863-1869` | 9 module names (`core.files`, `core.net`…) | E3301 OsApiOnNoOsTarget | partial (crossing only) | 13 |
| 5 | No-OS machine, heap | `Checks.jet:7711-7765`; gate `TargetDenials.jet:261-266` | `Mem.Alloc` | E3303 MissingAllocatorFact | yes (`:7670`) | 4 |
| 6 | No-OS machine, services | `TargetDenials.jet:292-370` | `core_usage` strings; `jet_target_hosted_effects` = {Net, FS, Env, Exec} (`TargetMachine.jet:570`) | E3311 MissingTargetCapability, E3310 RuntimeLayerNotOnTarget | no | 5 / 2 |
| 7 | Machine denial row | `TargetDenials.jet:43-130` | `jet_target_machine_denied_effects` (`TargetMachine.jet:562-565`): {Exec, FFI} for `"browser"` only | E1123 TargetDeniedEffect | no | 4 |
| 8 | Web host APIs | `TargetSurfaces.jet:11-52` | 15 `core.auth.*`/`core.sys.*` names, keyed on `"wasm.browser"` | E-WEB-UNSUPPORTED | no | 14 |
| 9 | Socket surfaces | `TargetSurfaces.jet:54-145` | triple substring match; wasip2 operation list | E3304, E3305 | no | 4 / 3 |
| 10 | Web placement | `WebPartition.jet:58-268` | `SEMA_WEB_SERVER_RESOURCES` = {DB, Secret}; `Browser` | E-WEB-TARGET-BROWSER, E-WEB-CROSS-PARTITION, E2823, E2824 | no (own reach graph, `:296`) | 3 / 7 / 1 / 1 |
| 11 | `#Target(OS.…)` impls | `OSTarget.jet:1-175` | signature axis only | E-OSTARGET-MIXED-AXIS, E-OSTARGET-UNMATCHED-CALL | n/a (structural) | 2 |
| 12 | C callbacks | `Calls/Checking.jet:616-724` (AST scan) | `context.` reads, storage touches | E3218 CallbackReadsContext | no | 8 |
| 13 | `#Kernel(.parallel)` | `Kernel.jet:11-41` allowlist, `:290-318` | "no effect at all" | E1102 ValueNotSendable (shared with sendability) | no | 78 |
| 14 | Autodiff targets | `ComputeValidation.jet:194-243` | allows {GPU, Mem, Unsafe} | E0112 | no (own walk) | n/a |
| 15 | Realtime callback | `Core/Rt/Rt.jet:82`, `on_buffer: fn([Float]) -[]>` | `-[]>` admits Ambient (`Mem.Alloc`, `Panic`); deny-only `Time.Wait`, `Mem.Rc` are unchecked | E0747 (row bound only) | no | n/a |
| 16 | Interrupt handlers | `TargetMachine.jet:1314-1318` validates `forbidden_effects` **names only** | `HardwareInterrupt.forbidden_effects` | `InterruptEffectForbidden`, `InterruptHandlerUnbounded`, `UnknownInterrupt` are **never built outside tests** | n/a | 0 |
| 17 | Debugger eval probe | `EvalProbe.jet:460-586` | ceiling {State.Read, Context.Read}, deny Unsafe | E0747 CallbackEffectBoundExceeded (reused) | no | 27 (shared) |
| 18 | Scoped ceilings | `Checks.jet:6991-7029`, `:1904`, `:2086`, `:8938`, `:10593`; `Calls/Live.jet:559-598`; `FunctionCheck.jet:932-937`; `JetCLI/Source/CLI/Authority.jet:440-445` | per-site rows; `#On(.Deep)` ad-hoc filter skipping Panic/Mem/Unsafe | E0712, E0713, E0740, E0749, E0757, E0777, E0921, E0938, E2914, E1803 | E0938 and E0921 yes; others no | 25 / 3 / 61 / 77 / – / – / 26 / 6 / 1 / 40 |

Rows 1, 17 and 18 are ordinary effect rows, not execution contexts. They are
listed because they share the subset helpers and the witness builders, and
the one diagnostic must not swallow them (B5).

### 3.2 Copies of one fact

- **What a machine provides** is stated three times:
  1. `Core/Target/Target.jet` `MachineFacts` plus `effect_slots()`/`row()`,
     the declared source of truth;
  2. `Compiler/JetFoundation/Source/Target/TargetMachine.jet`:
     `jet_target_machine_hosted`, `_bare_metal`, `_wasm_browser`, `_wasm_wasi`
     (`:179`, `:203`, `:668`, `:689`), `jet_target_machine_denied_effects`
     (`:562`) and `jet_target_hosted_effects` (`:570`);
  3. the string lists in `Calls/Core.jet:672-698` and `TargetSurfaces.jet`.

  The copies already disagree. `Web.facts.row()` denies `c.FFI`, because the
  page reaches foreign code through JavaScript. The Foundation row denies
  root `FFI` (R3). `JetDriver/Source/Driver/TargetProviders.jet` parses a
  profile's `MachineFacts{…}` but reads only `scheduler`.
- **Graph walks, nine of them:**
  - `sema_target_denial_check` and `sema_target_no_os_reach_check`
    (`TargetDenials.jet`);
  - `sema_effect_memory_search` (`Checks.jet:7670`);
  - `sema_effect_launch_path` (`:3616`);
  - `sema_effect_comptime_foreign_paths` (`:3469`);
  - `sema_effect_stack_trail` (`:8903`);
  - `sema_pure_root_find` (`PureRoot.jet:175`);
  - `sema_web_reach` (`WebPartition.jet:296`);
  - `sema_compute_autodiff_reach` (`ComputeValidation.jet:208`).

  All nine answer "which effect does this root reach, and by what path" over
  the same solved call and value edges.
- **Deny-only filtering** is written three times:
  - `sema_effect_without_deny_only` (`Checks.jet:1598`);
  - the deep-check filter (`Checks.jet:7012-7029`);
  - `sema_compute_forbidden_effects` (`ComputeValidation.jet:194`).
- **Target identity** is matched on strings: `"browser"` (`TargetMachine.jet:562`),
  `"wasm.browser"` (`TargetSurfaces.jet`), and triple `contains`
  (`TargetSurfaces.jet:54-145`).

### 3.3 Where the checks run

- `Finalize.jet:1002-1009` runs, in order: web partition, machine denial, no-OS reach, OS-gated impls.
- `Finalize.jet:1089-1095` runs: web host APIs, socket surfaces, machine services.
- `Checks.jet:9513-9514` runs the eval probe and the compiler hooks.
- `Checks.jet:9675` runs heap-free.
- `Checks.jet:9809` runs the pure roots.
- `Checks.jet:10593` runs the deep regions.
- `ComptimeItems.jet:1881-1882` and `Bindings.jet:1494-1495` run the compile-time checks.
- `JetEval/Source/IR/Native.jet:1134`, `:1553` and `Host.jet:75-83` refuse effects during evaluation.

## 4. Attacks

1. **"A context is just a provider set."** Mostly true. The attack is on
   deny-only effects:
   - `Panic`, `Mem.*`, `Time.Wait` and `Unsafe` are never *required*,
     because no row has to list them. So a pure provider set cannot refuse
     them.
   - Realtime must refuse `Mem.Alloc` and `Time.Wait`. A GPU must refuse
     `Panic` and `Mem.Alloc`.
   - `MachineFacts` already answers this: `Panic` and `Mem.Alloc` are
     service slots, and an absent slot *denies* the effect.

   A context is therefore `(provides, denies)`. Every deny-only effect
   passes unless the context denies it (B3). The claim survives in that
   corrected form.
2. **"One rule replaces the per-context checks."** True for rows 2a–2d, 3,
   4–7, 10 (placement), 12, 13 (effect half), 14, 15, 16 and 17. False for
   the following, which stay structural, outside the rule (B5):
   - row 11, which checks signature axes;
   - row 13's sendability and aliasing proofs;
   - E-WEB-ABI-TYPE and E-WEB-CROSS-PARTITION (type shapes across a
     boundary);
   - rows 8 and 9, where a provider exists but lacks one *operation*.

   Rows 8 and 9 can join the rule only if providers carry per-operation
   facts (B5 option C).

   Row 12 joins cleanly: since `D-CONTEXT-READ2`, a context read is the
   effect `Context.Read`, and a C callback context simply does not provide
   it.
3. **"One diagnostic."** Several codes carry distinct fixes the user needs:
   - E3303 says "declare an allocator fact";
   - E3410 says "add `#Impure`";
   - E3412 says "prepare the response at build time".

   One code still works if its `fix:` is chosen from the context's declared
   remedy. This is a per-context field, so it stays data and is not
   hardcoded (B4).
4. **"No compiler change for a new context" (c4).** This holds for machines
   once sema reads `MachineFacts`. It cannot hold for contexts the compiler
   itself *enters*, such as compile time, hooks and the eval probe. Those
   stay compiler-known entry points, but their provider sets become
   declared data in Core. c4's proof is a *user-declared* context applied
   to a callback parameter, and that needs B1 and B2.
5. **"Sema can check compile time statically."** Today host effects at
   compile time are refused only while JetEval evaluates (row 2d). A
   `#run` that is never evaluated on a path, or that is cached, is never
   refused. The unregistered message at `Native.jet:1591` breaks the
   registry rule. Moving the refusal into sema under the one rule closes
   both (R5).
6. **Pins.** Collapsing the codes rewrites about 300 fixture files (§3.1
   pins, rows 2–10, 12–17). The rewrite is mechanical, but it is a
   coordinated sweep, so it belongs in one cutover commit per §6.

## 5. Ballots

- **B1: How a context is declared (c2, c4).**
  - **A (recommended):** a Core trait shaped like `Machine`, whose one
    constant lists the providers the context offers and the deny-only
    effects it denies. `Machine` becomes one implementor, and its
    `MachineFacts` derive the pair. Built-in contexts are structs in Core,
    one each for compile time, compiler hooks, kernel, realtime, interrupt,
    C callback and eval probe.
  - **B:** an effect bundle (`impl Effect { members: […] }`, as `Ambient`
    is declared in `Compiler/Prelude/Effects.jet`) extended with denials.
    This needs no new trait, but machines do not fit a row.
  - **C:** no declaration surface, only one shared checker. This fails c4.

  The trait name must not collide with `#Context`, `Context.Read` or
  `context.`; that rules out `Context`.
- **B2: How code says which context it runs in (c4).**
  - **A:** a context struct may appear in a function-type row:
    `on_buffer: fn([Float]) -[Realtime]>`. The struct's provider set
    becomes the ceiling, and its denials apply. This reuses row syntax but
    gives row elements a new meaning.
  - **B:** a marker on functions and on parameters, with a spelling to be
    ratified.
  - **C:** only compiler-known entry points (target selection, `#run`,
    `#Kernel`, hooks, interrupts) enter contexts, and users declare only
    machines. This narrows c4 to machines.
- **B3: Deny-only effects (Q2 of the superseded review).**
  - **A (recommended):** contexts list denials explicitly. An absent
    machine slot denies, as `MachineFacts.row()` does today.
  - **B:** deny-only effects must be provided like any other. This breaks
    every ordinary function, so it is not viable; listed for completeness.
- **B4: The one diagnostic (c3).**
  - **A (recommended):** a new code. The first code in the effect band that
    has never been used is `E0787`; `git log -S'"E0787"'` is empty at the
    baseline. Name `EffectNotProvided`, with the text "`f` runs in
    *context* and reaches `E` by `a → b → c`, which *context* does not
    provide". The `fix:` is taken from the context's declared remedy.

    It retires E1123, E3301, E3303, E3310, E3311, E3412, E2823, E2824,
    E-WEB-TARGET-BROWSER and E3218, and also these partial uses: the hook
    use of E3410, the probe use of E0747, and the effect half of the kernel
    use of E1102. E3403/E3410/E3411 remain for the `#Impure` tier rules if
    B5 keeps tiers outside the rule.
  - **B:** keep the codes and share only the witness and the message shape.
    This fails c3's "one diagnostic".
- **B5: What stays outside the rule.**
  - **A (recommended):** structural checks stay outside (§4 attack 2) and
    API-level surfaces (rows 8 and 9) stay outside.
  - **B:** the same, but the `#Impure` tiers also fold into the compile-time
    context's provider set, retiring E3410/E3411.
  - **C:** providers carry per-operation facts, so rows 8 and 9 fold in too.

## 6. Gaps → card rows

| Row | Gap | Evidence |
|---|---|---|
| R1 | Realtime callbacks allocate and block unchecked. | `Core/Rt/Rt.jet:82` `-[]>`; `sema_effect_uncovered` strips deny-only |
| R2 | Interrupt `forbidden_effects` are never enforced. | `InterruptEffectForbidden`/`InterruptHandlerUnbounded`/`UnknownInterrupt` are built only in `JetFoundation/Tests` |
| R3 | The two machine rows disagree (`c.FFI` vs `FFI`), and sema ignores `MachineFacts`. | `Core/Target/Target.jet:78-81` vs `TargetMachine.jet:562-565` |
| R4 | E3410 has two meanings. | registry row (`Diagnostics.jet:11376`) vs `Checks.jet:3534-3650` |
| R5 | Compile-time host effects are refused only in the evaluator, and one message is unregistered. | `Native.jet:1575-1600`, `:1591` |
| R6 | E1123, E3301, E3310, E3311, E3412, E0713, E2823, E2824, E-WEB-TARGET-BROWSER, E3218 and the probe E0747 name no call path. | §3.1 |
| R7 | Nine walks and three deny-only filters for one question. | §3.2 |
| R8 | GPU machine row, `#Kernel` "no effects" and autodiff {GPU, Mem, Unsafe} disagree. | `Target.jet:235-245`, `Kernel.jet:290-318`, `ComputeValidation.jet:194` |
| R9 | Target identity is matched by name or triple strings. | `TargetMachine.jet:562`, `TargetSurfaces.jet:11-145` |

## 7. Binding cutover list

One commit per step. Each step deletes the copy it replaces; no copies
survive into the next step.

1. **Read the declared facts.**
   - Sema derives each machine's `(provides, denies)` from the selected
     `Machine`'s `MachineFacts` (built-ins in `core.target`, or the
     package's `targets: { machine: … }` profile).
   - Delete `jet_target_machine_denied_effects`,
     `jet_target_hosted_effects`, and the string module list in
     `Calls/Core.jet:672-698`.
   - Fold `TargetProviders.jet`'s field reader into the same reader.
2. **One witness.** One shortest-path search over solved call and value
   edges returns the first uncovered or denied effect with its path. Delete
   the nine walks in §3.2, keeping only their callers' root sets, and the
   three deny-only filters.
3. **One rule and one diagnostic (per B4).**
   - Register the new row with what/why/fix and one UI fixture per context.
   - Retire the codes B4 lists: delete their registry rows, reword
     `Docs/Spec/diagnostics.md`, and re-bless every pinned fixture (§3.1
     pins).
4. **Declare the built-in contexts in Core (per B1).**
   - Contexts: compile time, hooks, kernel, autodiff, realtime, interrupt,
     C callback, eval probe.
   - Delete `SEMA_KERNEL_SAFE_COMPUTE_CALLS` (keeping its structural half),
     `SEMA_EVAL_PROBE_CEILING`, `SEMA_WEB_SERVER_RESOURCES` and the
     `method == "fetch"` test.
   - Move the evaluator's refusals into sema and delete the unregistered
     message.
5. **Enforce R1 and R2.** Realtime denies `Mem.Alloc`, `Time.Wait`,
   `Mem.Rc` and `Exec`. Interrupt handlers are checked against
   `forbidden_effects`.
6. **Docs (c5).**
   - The spec gets one section "Execution contexts", which replaces the
     per-context paragraphs.
   - Reword `Docs/Spec/Guides/embedded.md`,
     `Docs/Spec/Reference/web-backend-wasm.md`,
     `Docs/Spec/Reference/metaprogramming.md`,
     `Docs/Spec/Reference/build-and-language-tools.md` and
     `Docs/Spec/safety.md`.
   - Update the grammars only if B2 picks a new spelling.
   - Add an executable example with golden output on every tier, and a
     UI fixture per context.
7. **Sweep.** A guard fails on any effect-name string literal in a sema
   checker outside the one rule, and on any target-name or triple
   comparison outside the `Machine` reader.

## 8. Verdict

**PASS. Don't build until B1–B5 are ratified.**

- The subset rule, the provider model and the machine declarations already
  exist. P17 is a consolidation onto them, and it fixes two unenforced
  contexts (R1, R2) and one code with two meanings (R4) along the way.
- Rows R1–R9 go on `#7015`, or on the card that owns each file if Main
  prefers.
- No new syntax is used until B2 is ratified.
