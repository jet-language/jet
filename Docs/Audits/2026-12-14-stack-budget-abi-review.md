# Design Review: a nested-interrupt stack budget row and interrupt-handler ABI checks (#6905 c5)

- **Date:** 2026-12-14
- **Base:** `dev@743ace5c7a0` (detached review worktree, clean)
- **Reviewer role:** principal embedded and ABI architect, pre-build design review
- **Card:** #6905 "jet flash: watch, rebuild and flash a board, show flash and RAM budgets, and fail by name with no probe". Epoch G2, P2, phase `planning`, tags embedded/cli.
- **Scope:** criterion **c5** (open, added 2026-12-14): *"Nested-interrupt stack budget row: report worst-case nested-interrupt stack consumption and interrupt-handler ABI checks as a distinct budget row alongside main-thread stack in board `jet build` / `jet flash` receipts."* c5 names no proof command. c1 and c2 are touched only where c5 depends on them. c3 and c4 are verified and are not reopened.

## Verdict

**NO-GO for c5 as one build unit. CONDITIONAL GO for three staged sub-proofs.** c5 stays open until the last stage proves its full text.

1. **Nothing in the tree produces a board stack number today, and nothing can measure one.**
   - Both stack mechanisms are x86-64 only. The sema frame model hard-codes an x86-64 allowance (`JET_FRAME_ALLOWANCE: 96`, `Compiler/JetFoundation/Source/Target/Frame.jet:14`). The measured walk is `Compiler/JetIR/Source/X64Stack.jet`.
   - No backend writes a board image. `jet build --target <board>` ends in E2104 (`Compiler/JetCLI/Source/CLI/Front.jet:1569-1575`), and `Compiler/JetBackend/Source` has no code generator other than `X64/`.
   - The only AArch64 code generator card, #4136, is **frozen in epoch G8**. There is no card at all for a Thumb (Cortex-M) generator, which `board.sensor_v1` (`thumbv7em-none-eabihf`) needs.
   - So the "board `jet build` receipt" half of c5, and all of c1 and c2, cannot close in G2 unless the owner moves the backend forward (§7, gate G-EPOCH).
2. **What can land now is the part that matters most for safety: sema owns it, and no backend is needed.**
   - A per-architecture frame model.
   - Machine facts for stack reservations, interrupt priority and exception-entry cost.
   - A sema-computed worst-case bound for the main thread and for nested interrupts.
   - The interrupt-handler ABI checks with registered diagnostics.
   - The budget rows in the flash budget, JSON and receipt, carried by a Jet note in the image.
3. **The existing code would mislead a worker in five places.** Each is attacked in §4.
   - The three `TargetMachineError` interrupt variants are dead, and they map to the wrong code (E3314 "invalid target fact").
   - `TargetMachineUse.stack_bytes` is never set in production.
   - The 96-byte allowance is **too small for AArch64**, so the model's bound is unsafe there.
   - `#Interrupt` has no vector check, ABI check, stack check, test or example.
   - No board declares a single interrupt.
4. **Before `#Interrupt` handlers can actually run, one invariant-level gap must be owned.** Nothing today stops safe code from sharing mutable state between a handler and the thread it preempts (I1). It is out of c5's text, but c5's ABI checks must not be presented as "interrupt handlers are safe". It becomes a criterion on #6518, the card that owns interrupt values (§6, gap G6).

## Evidence method

**Static reading only.** I ran no `jet test`, no `jet check`, no build and no timing, so nothing below is a measurement. Every claim rests on source read in this session on `dev@743ace5c7a0`, or on `node Tools/Tower/tower.mjs card show|list` output (read-only). Claims that still need a run are marked **(needs run)**, and each one appears as a step in a worker brief. Upstream systems in §1 are cited from knowledge of their published manuals and trees; no network was used.

Files read:
- `Compiler/JetCLI/Source/CLI/{Flash,Front,InspectMemory,Host}.jet`
- `Compiler/JetFoundation/Source/Target/{Flash,Frame,TargetFacts,TargetMachine,Layout}.jet`
- `Compiler/JetIR/Source/X64Stack.jet`, plus the frame-bound check in `Compiler/JetIR/Source/X64Select.jet`
- `Compiler/JetSema/Source/Sema/{MarkerRules,TargetDenials}.jet` and `Compiler/JetSema/Source/Sema/Effects/Checks.jet` (stack walk, denials, heap-free proof)
- `Compiler/Prelude/{Markers,Diagnostics}.jet`
- `Compiler/JetFoundation/Data/Syntax/CoreSurface.jet`
- `Compiler/JetDriver/Source/Driver/Pipeline.jet`
- `Docs/Spec/spec.md` (memory denials, `#MaxDepth`, `jet inspect memory`) and `Docs/Spec/Guides/embedded.md`
- `Tests/Cases/Flash/*` and its firmware fixtures
- `Jetpack/Provider/Batteries/embedded/embedded.jet`
- `Docs/Research/declarative-jet-2026-10-31.md` §3.1 and `Docs/Research/2026-12-01-ten-x-per-domain-specialization-analysis.md:331`
- Tower cards #6905, #6518 and #4136

## 0. Live-code findings

| # | Finding | Where |
|---|---|---|
| F1 | `JetCLIFlashReceipt` has board, triple, image, image_sha256, image_bytes, adapter, programmer, invocations, exit_code, signal, ok and tool_version. It has **no budget and no stack**. The budget reaches only the stderr table and the `--json` `budget` array (region, kind, used_bytes, capacity_bytes). | `Compiler/JetCLI/Source/CLI/Flash.jet:30-43`, `:197-211`, `:261-275`, `:644-660` |
| F2 | The budget model knows only Flash and Ram regions filled by ELF sections. | `Compiler/JetFoundation/Source/Target/Flash.jet:12-60`, `:190-224` |
| F3 | `TargetInterruptFact{name, vector, forbidden_effects, bounded}` has no priority, no preemption group and no entry cost. `TargetMachine` declares no stack reservation. | `Compiler/JetFoundation/Source/Target/TargetFacts.jet:55`, `:83`, `:241` |
| F4 | `TargetMachineUse.stack_bytes` feeds `jet_target_validate_ram_budget` (stack + static + fixed against RAM), but only the unit tests ever set it. | `Compiler/JetFoundation/Source/Target/TargetMachine.jet:1099-1124`; `Compiler/JetFoundation/Tests/Target/TargetMachine.jet:127,164,230,506` |
| F5 | `UnknownInterrupt`, `InterruptEffectForbidden` and `InterruptHandlerUnbounded` are never constructed in production. Their only diagnostic route sends them to **E3314 "Target machine fact is invalid"** under fact name "interrupts", but these are program errors, not fact errors. Hardware validation checks interrupts only for a duplicate name, a duplicate vector and an invalid effect. | `TargetMachine.jet:124-126`, `:1240-1337`, `:1648-1659`, `:1693`, `:1742-1744` |
| F6 | `#Interrupt` is `struct { vector: Ident, effects: [Effect] }` on `.Function` sites. Its only sema use checks the optional effects argument. There is no vector lookup, signature rule, stack root or vector-table emission. No test or example uses `#Interrupt(`, so the feature already falls short of I5. | `Compiler/Prelude/Markers.jet:857-867`; `Compiler/JetSema/Source/Sema/MarkerRules.jet:1198`; `Compiler/JetParser/Source/Parser/Items.jet:2414` |
| F7 | The syntax registry row for the marker carries a card citation in its doc comment (`/// #2793: …`). I7 keeps ratification history out of registries. | `Compiler/JetFoundation/Data/Syntax/CoreSurface.jet:186-187` |
| F8 | Neither board declares an interrupt. `board.sensor_v1` declares **no programmer**, so `jet flash` on it always ends in E3315. Only `board.virt_aarch64` (QEMU `virt`, cortex-a57) can host a flash proof. | `TargetMachine.jet:1496-1533`, `:1535-1569` |
| F9 | Sema already sizes **every** function's frame and walks every call path (Tarjan, `#MaxDepth`, sealed dynamic calls in executable builds) on every check, not only under a denial. It stamps `FnBody.frame_bound` only on nodes a `!Mem.Stack(above: N)` denial reaches. On x86-64 the backend holds each laid-out frame to that bound, and an excess is an internal compiler error. | `Compiler/JetSema/Source/Sema/Effects/Checks.jet:10779-10819`, `:11268-11296`, `:11336-11350`, `:12248-12254`, `:12425-12433`; `Compiler/JetIR/Source/X64Select.jet:6561-6567`; `Docs/Spec/spec.md:3527-3542` |
| F10 | The frame model adds a flat 96 B per frame for "call linkage and saved registers" (x86-64: return address, frame pointer, callee-saved registers). The E0921 why-text prints that constant. | `Frame.jet:14-24`; `Checks.jet:11610` |
| F11 | A machine with no heap already gets an implicit, machine-sourced memory proof (`heap_free`, E3303) that runs through the same effect walk. This is the precedent for a machine-sourced stack proof. | `Checks.jet:10387-10423`, `:12303-12308` |
| F12 | `jet inspect memory --target X` is refused for non-x86-64 ("Only x86-64 has frame sizes"). That is the *measured* surface; it is distinct from the sema bound. | `Compiler/JetCLI/Source/CLI/Inspect.jet:327`; `Docs/Spec/spec.md:3544-3556` |
| F13 | The guide says `jet flash --watch` is not available. `Flash.jet:537-634` implements watch, which shells out to the refused `jet build --target`. The guide is stale on watch, and it is right that no image can be built. | `Docs/Spec/Guides/embedded.md:108-109` |
| F14 | The flash fixtures hand-build an AArch64 ELF (`.text` at 0x40000000, optional `.bss` at 0x40100000) with no `.stack_sizes`, no stack symbol and no note. | `Tests/Cases/Flash/Fixtures/Firmware/mkelf.py` |
| F15 | The embedded battery says it has "no vector-table/ISR registration seam". Its interrupt queue is explicitly not a hardware handler. | `Jetpack/Provider/Batteries/embedded/embedded.jet:235-267`, `:508` |

## 1. Strongest existing solutions

| System | Mechanism worth taking | Jet takes / rejects |
|---|---|---|
| **GCC** `-fstack-usage` (`.su`: per-function `static`/`dynamic`/`bounded`), `-Wstack-usage=N`, `-fcallgraph-info=su` | The compiler records each function's frame as laid out, with a qualifier that says whether it is bounded. Graph tools (avstack, puncover) sum the call paths. ISRs are just more roots, and nesting is left to the user. | **Take** the bounded/unbounded qualifier per frame; Jet's walk already has it (`why`). **Reject** leaving nesting to a script. |
| **LLVM** `-stack-size-section` (`.stack_sizes`: function address plus ULEB frame size; `llvm-readobj --stack-sizes`) | Frame sizes travel *inside the object*, bound to the code they describe. | **Take** the carrier idea: the facts ride in the image the receipt already digests. Jet emits a whole-program budget note, not a per-function section that a reader would have to re-walk (§3 D4). |
| **cargo-call-stack** (japaric) | Whole-program call graph from LLVM IR plus `.stack_sizes`. Function pointers and trait objects are resolved by signature. It reports per-root maxima, including Cortex-M exception handlers. It does not sum nesting; RTIC adds that. | This confirms Jet's sealed-set design for dynamic calls (spec.md:3530-3532). **Take** "every handler is a root". |
| **RTIC / Stack Resource Policy** (Baker, "Stack-based scheduling of real-time processes", Real-Time Systems 1991; RTIC book, "Resources" and "Priorities") | Tasks at the same priority never preempt each other, and a task preempts only at strictly higher priority. Worst-case shared stack = Σ over priority levels of the maximum task stack at that level (plus entry frames). Priority ceilings only lower this. | **Take this formula exactly** (§3 D3). It is a safe upper bound that needs only static priorities. |
| **AbsInt StackAnalyzer**; **IAR** linker stack-usage analysis (`call_graph_root` per ISR category, `#pragma calls`); **Arm `armlink --callgraph`** | Analysis on the binary. ISRs are declared roots. Indirect calls and recursion bounds come from annotations, and a missing annotation makes the result "unbounded", never zero. IAR reports per root category. | **Take** "unknown is a row, never 0". Jet's annotations are `#MaxDepth(n)` and sealed sets, so it needs no new pragma. Binary analysis is reserved for the gated measured stage (§3 D6). |
| **ARMv7-M Architecture Reference Manual** (DDI 0403E, B1.5.6-B1.5.7: exception entry, stack alignment) and **Arm AN298** (Cortex-M4F lazy stacking) | On entry, hardware pushes a **basic frame of 8 words (32 B)**. With an active FP context it pushes an **extended frame of 26 words (104 B)**. Under lazy stacking the space is *reserved* even if the FP registers are never written. With `CCR.STKALIGN`, entry may add **4 B of padding** to reach 8-byte alignment. All handlers run on MSP, and thread mode may use MSP or PSP. Preemption follows the **group** priority (`AIRCR.PRIGROUP`). NMI (−2) and HardFault (−1) are fixed above every configurable priority. Tail-chaining and late arrival add no frames. | Entry cost on `thumbv7em-none-eabihf` is **108 B** (extended frame plus padding) whenever the program can have an FP context. NMI and HardFault are always levels. Priority facts are group priorities. |
| **ARMv8-A Architecture Reference Manual** (DDI 0487: `VBAR_ELx`, a 2 KB-aligned table of 16 × 128 B entries; `SPSel` chooses SP_EL0 or SP_ELx; ELR/SPSR are banked per EL) and **GICv3** (ICC_PMR_EL1, running priority, preemption by `ICC_BPR1_EL1`) | Hardware pushes **nothing**. Software's entry stub saves the registers, and nesting happens only if the stub saves ELR/SPSR and unmasks `DAIF.I`. The preemption grouping comes from the GIC binary point. | The entry cost on AArch64 is a property of **Jet's startup ABI** (`ProviderABI "AArch64" v1`), not of the CPU: x0-x30, ELR and SPSR = 264 B, rounded to 272 B; plus 528 B if FP/SIMD is saved. Whether nesting happens at all is a startup fact. |
| **Rust** `extern "x86-interrupt"`; **cortex-m-rt** `#[interrupt]` / `#[exception]` | The ABI is checked at definition: a handler takes no arguments and returns `()` or `!`. The name must be a variant of the device crate's `Interrupt` enum (so an unknown vector is a compile error). The macro hides the symbol so software cannot call the handler. `HardFault` takes `&ExceptionFrame` and returns `!`. | **Take** all four as sema rules (§3 D2). They are checks on an existing marker, not new syntax. |
| **Zephyr** (`CONFIG_ISR_STACK_SIZE`, `CONFIG_MAIN_STACK_SIZE`, `IRQ_CONNECT(irq, prio, isr, arg, flags)` with compile-time priority, thread analyzer watermarks); **FreeRTOS** (MSP for ISRs on Cortex-M, `configISR_STACK_SIZE_WORDS` on RISC-V, `configMAX_SYSCALL_INTERRUPT_PRIORITY`, `uxTaskGetStackHighWaterMark`) | Separate, named stack reservations for "main" and "ISR", declared in the board/kernel config, with priority fixed at registration. The measurement is a runtime watermark. | **Take** named reservations as machine facts. **Reject** watermarks as evidence: a watermark is a sample, not a worst case. |

## 2. What c5 actually requires

Decomposed from its words:

1. **"worst-case nested-interrupt stack consumption"**: a sound upper bound over every legal nesting of the handlers the program binds. A sample or an average does not qualify.
2. **"interrupt-handler ABI checks"**: per-handler rules, enforced. A check that only reports is not enough, because the row must say whether they passed.
3. **"a distinct budget row alongside main-thread stack"**: at least two stack rows, main thread and nested interrupts. That requires a main-thread bound, which does not exist for boards either.
4. **"in board `jet build` / `jet flash` receipts"**:
   - `jet flash` has a receipt (F1) but no budget in it.
   - `jet build` has **no receipt concept** for any target. The honest reading is "the board build's budget report (c2's table) and the flash receipt". Inventing a build receipt would be a new artifact surface, which is an owner gate (G-BUILDRCPT, §7).

## 3. Design

### D1 — Machine facts (JetFoundation, no syntax)

- **Stack reservations.** Add `TargetMachine.stacks: [TargetStackFact]`, where `TargetStackFact{name, region, bytes, serves: TargetStackRole}` and `TargetStackRole` is `.Thread | .Handler | .Shared`.
  - Cortex-M with thread mode on MSP has one `.Shared` stack. A PSP configuration has a `.Thread` and a `.Handler` stack.
  - AArch64 at EL1 with `SPSel=1` has one `.Shared` stack.
  - Validation, with E3314 because these *are* fact errors: the region exists and is RAM; the reservations fit next to the static RAM.
  - `jet_target_validate_ram_budget` reads the reservations instead of the dead `TargetMachineUse.stack_bytes` (cutover K1).
  - The generated linker script reserves each stack as a NOLOAD RAM section. The flash/RAM rows then count its capacity once, and the stack rows compare the bound against it, so nothing is double-counted.
- **Interrupt facts.** `TargetInterruptFact` gains `priority: Int?`, the **group** (preemption) priority. Lower values preempt higher ones; `None` means unknown. Fixed exceptions (Cortex-M NMI and HardFault; on AArch64, SError or FIQ if the startup routes them) become facts with their fixed priority, so they cannot be forgotten.
- **Exception entry cost.** `TargetExceptionEntry{bytes, fp_bytes, align, nesting: .None | .ByPriority | .Any}` is attached to the startup ABI fact.
  - `thumbv7em-none-eabihf`: 32 / 104 / 8, `.ByPriority`.
  - `thumbv7m-none-eabi`: 32 / 0 / 8, `.ByPriority`.
  - AArch64 startup v1: the stub's save area, which is 272 B (+528 FP) if the stub saves the integer context, and `.None` unless the stub re-enables IRQs. The stub is Jet's own code, so this fact is checked against it (D6).
- **Per-architecture frame model.** Replace the `JET_FRAME_ALLOWANCE` constant with `jet_frame_allowance(triple) -> Int?`:
  - x86-64: 96 (unchanged).
  - AArch64 AAPCS64: FP/LR 16 + x19-x28 80 + d8-d15 64 = **160**.
  - Thumb AAPCS: r4-r11 and LR = 36, padded to 40, plus s16-s31 64 with the FPU = **104**; 40 without the FPU.
  - Value slots use the target layout's pointer size (`Layout.jet:240-258`).
  - `None` means "no frame model for this triple": every bound is unknown, and the program is never guessed to fit.

### D2 — Interrupt-handler ABI checks (sema only; I2/I3)

These run in a new `Compiler/JetSema/Source/Sema/InterruptRules.jet`, called beside `TargetDenials.jet` when a machine is selected. Each rule has exactly one registered code with one meaning (I4). The numbers are proposals; none of E3306, E3307 or E3318-E3322 is used at `dev@743ace5c7a0`:

| Rule | Code |
|---|---|
| `#Interrupt` on a machine with no vector table (hosted targets, or no machine selected) | **E3318** |
| The vector names no interrupt fact of the selected machine. This replaces the dead `UnknownInterrupt`. | **E3319** |
| Handler signature: no parameters; returns unit (or never returns, for fault handlers); no `Err!` return; not generic; not a method; not a lambda; captures nothing; is not `async` or a task | **E3320** "invalid interrupt handler signature" |
| Two handlers bind one vector | **E3306** "interrupt vector bound twice" |
| The handler is called directly or taken as a function value. A handler is entered only by hardware: this keeps the vector table the only caller and keeps it from being counted twice. | **E3307** "interrupt handler reached by software" |
| The handler's solved effect row reaches an effect the interrupt context forbids. This replaces the dead `InterruptEffectForbidden`. See the note below the table. | Owner gate **G-ICTX** (§7): a new **E3321**, or the widened **E0749** |
| The stack bound is over its reservation, or unbounded. This replaces the dead `InterruptHandlerUnbounded`. | **E3322** (D3) |

Where the forbidden set comes from. The marker's `effects` argument cannot supply it. It is an allow-list, "the bounded effect row an interrupt handler may use" (`Compiler/Prelude/Markers.jet:857-859`), and sema strips deny-only effects before checking a bound (`sema_effect_uncovered`, `Checks.jet:1737-1739`). So even `#Interrupt(V, [])` would still admit `Mem.Alloc`, `Time.Wait` and `Panic`. The forbidden set is therefore:

- the selected board's `forbidden_effects` deny list (`TargetInterruptFact`); plus
- the interrupt execution context defined by #7015. Its design review (§2.5) finds the same polarity defect, and its ballots B4 (one refusal code: widen E0749) and B8 (drop `#Interrupt`'s `effects:` argument in favor of the handler's context row) decide the surface.

The default must contain allocation, unless the allocator fact declares itself interrupt-safe, and every blocking wait. The refusal names the reaching call path the way E1123 does. Which code reports it is not decided here: if #7015's B4 widens E0749, this rule uses E0749 with an interrupt context line and E3321 is never minted; otherwise E3321 is registered with its own what/why/fix. Workers must not implement this row before that ballot is decided.

Host testing. E3318 fires on every tier whenever no machine is selected, so a file that contains a handler cannot be compiled by a host `jet test` or `jet run`, and E3307 forbids a test from calling a handler directly. The intended pattern is a **thin handler over a plain function**: the handler body is one call to an ordinary function in a module with no `#Interrupt`, and the tests import and drive that function on the host. The handler lives in a board-only module that host tests do not import. The trade-off is that the one-line binding itself is checked only by E3320 and the board build, never by a host test. E3318 must not become a build-only check to make host testing easier: that would give `#Interrupt` different meanings on different tiers (I9). The pattern is documented in K5 and attacked in A14.

Entry alignment (8 B Cortex-M, 16 B AArch64) is a property of hardware or the startup stub, not of user code. It is validated as a startup fact (E3314), and the measured stage checks the stub (D6).

### D3 — The worst-case bound (sema, reusing the existing walk)

After `sema_effect_stack_walk` (`Checks.jet:12248-12254`), for a selected no-OS machine:

1. **Roots:** the startup entry (main) and every `#Interrupt` handler. Each root is `sema_effect_stack_guard`-ed, so `FnBody.frame_bound` is stamped for everything it reaches. This is the **same mechanism** a `!Mem.Stack(above: N)` denial uses (I8): whichever backend lays these frames out holds them to sema's bound and fails with an internal compiler error (exit 101) on an excess (spec.md:3538-3542).
2. **Main-thread row:** `M = walk.bytes[entry] + startup frame`.
3. **Handler cost:** `H(h) = walk.bytes[h] + entry.bytes + (entry.fp_bytes if the program has an FP context on this target) + (entry.align − 4 if STKALIGN pads)`. On eabihf, assume the extended frame whenever FP instructions are allowed, as lazy stacking does.
4. **Nested row, `N`:**
   - `.None` nesting: `N = max_h H(h)`.
   - `.ByPriority` with every handler's priority known: `N = Σ over distinct priority levels L of max_{h at L} H(h)`. This is the SRP bound, and the fixed NMI and HardFault levels are always included.
   - **Default handlers are roots too.** When the program binds no handler for NMI or HardFault, the startup provider's default handler still runs at that level. It is costed like any other root: the provider's frame bound for that handler plus the entry frame. If the provider does not state that bound, the level is unknown, which makes the nested row unknown. It is never counted as 0.
   - `.Any`, or any bound handler whose priority is unknown: `N = Σ_h H(h)`. This is conservative and still finite, because a handler cannot preempt itself.
5. **Against reservations:**
   - `.Shared`: one row `M + N ≤ bytes`.
   - Split stacks: `M ≤ thread.bytes` and `N ≤ handler.bytes`.
   - Jet's panic path runs in handler context too, so a handler that can panic adds the panic provider's frame bound to its `H`.
6. **Failures:** over budget or unbounded is **E3322**. It prints the deepest chain (as E0921 does) and the level breakdown, for example `level 0 (HardFault) 140 B + level 2 (uart0_rx) 412 B + …`.
7. **Result:** the typed `StackBudget{rows: [StackBudgetRow{name, role, bound: Int?, capacity, levels: [StackLevel], basis: .FrameModel | .Measured, why}]}` is a JetFoundation type. Sema hands it to the build, where it is the single source of truth for every report.

### D4 — The carrier: a Jet budget note in the image

- The board backend writes the `StackBudget` as an ELF note, `.note.jet.budget`. The note carries a name, a type, a versioned payload and the frame-model identity (triple, allowance version).
- `jet_flash_image_read` parses the note into `FlashImage.stack`, and `jet_flash_budget` adds the rows next to the region rows.
- The image digest in the receipt therefore covers the numbers. Flashing to a board whose reservation differs from the one the image was built for re-checks the bound against *this* board. An overrun extends E3316's `overruns` text (`stack \`main+interrupts\` needs N B of M B`), with E3316's meaning text widened in the same change from "sections" to "sections and stacks".
- A **foreign image** (no note, which includes today's fixtures) gets the row `stack  not known: the image carries no Jet budget note`. JSON then carries `"bound_bytes": null` and a `why`, and the receipt records the same. It never shows 0 and never fails silently.

### D5 — Rows in the render, the JSON and the receipt (CLI)

- `jet_flash_budget_render` gains `stack main` and `stack interrupts (nested, k levels)` rows. They are merged into one `stack main+interrupts` row when the stack is `.Shared`, with the split shown on the next line.
- The JSON `budget` array gets `kind: "stack"` entries carrying `role`, `bound_bytes`, `capacity_bytes`, `basis`, `levels[]` and `abi_checks: "passed"`. Only a checked build writes a note, so the presence of the note *is* the ABI-check evidence, and a foreign image reports `"abi_checks": "not known"`.
- `JetCLIFlashReceipt` gains `budget: [FlashReceiptBudgetRow]` covering the flash, RAM and stack rows. That also gives c2's rows a home in the receipt.
- `Tests/Cases/Flash/Fixtures/Firmware/check_receipt.py` validates the new fields.

### D6 — The measured cross-check (gated on the board backend)

- Once an AArch64 or Thumb backend lays out frames, the frame-bound check that today sits in `X64Select.jet:6561-6567` moves to a shared post-frame-layout point. Each backend then reports `frame ≤ frame_bound` the same way.
- The startup stub's save area is checked against `TargetExceptionEntry.bytes`.
- A `basis: .Measured` row comes from the laid-out frames summed along sema's paths.
- c5's full text ("board `jet build` … receipts") closes only here.

## 4. Claims attacked

| # | Claim | Attack | Holds? / fix |
|---|---|---|---|
| A1 | "Reuse the frame model; it is already a bound." | The 96 B allowance is x86-64 linkage. AAPCS64 saves up to 160 B per frame. The model therefore **under-estimates** on AArch64, and a "worst case" would be unsafe. Nothing verifies it on a board, because no backend exists to hold frames to `frame_bound`. | Holds only with D1's per-triple allowance, and only if every row says `basis: frame model (not checked by a backend)` until D6. A triple with no model yields unknown, never a guess. |
| A2 | "Σ over priority levels of the maximum handler is the worst case." | Seven ways it can miss: (a) NMI and HardFault preempt everything; (b) the FP extended frame is reserved under lazy stacking even when the handler uses no FP; (c) the STKALIGN padding; (d) the panic path inside a handler; (e) raw NVIC priority bits versus group priority under PRIGROUP; (f) software that changes a priority at run time; (g) tail-chaining and late arrival. | (a)-(d) are added explicitly in D3. (e): facts are group priorities. (f): runtime priority writes are MMIO under `#Unsafe`, so the bound is stated for the *declared* priorities and the E3313 path does not change; record this as G7. (g) adds no frames (ARMv7-M B1.5), so the claim holds. |
| A3 | "With no priorities, summing every handler is safe." | It is safe (a handler cannot preempt itself) but can over-reserve badly. | Accepted as the conservative default. Boards should declare priorities. |
| A4 | "There is one main-thread row." | A board with Jet tasks under a `.Cooperative` scheduler may run tasks on separate stacks; handlers then nest on whichever stack is live, or on MSP. I did not establish whether `sensor_v1`'s scheduler gives tasks their own stacks **(needs read of the board scheduler provider)**. | Gap G5: one row per task stack (or per task pool) when the scheduler declares them, and the handler row adds to each `.Shared` one. |
| A5 | "`TargetMachineUse.stack_bytes` is the hook." | It is dead in production (F4). Wiring sema's bound into it *and* adding reservations would create two sources for the RAM check. | Cutover K1: the RAM check reads reservations, and the bound is compared against the reservations. `stack_bytes` is deleted, not kept as a second input. |
| A6 | "Wire the three dead `TargetMachineError` variants." | Their only route is E3314 "Target machine fact is invalid". A handler using a forbidden effect is a program error. Reusing E3314 gives a code a new meaning, which breaks I4. | Delete the three variants and their arms (cutover K2). Sema emits E3319, E3322 and the forbidden-effect code chosen at G-ICTX directly, as `heap_free` emits E3303 (F11). |
| A7 | "The ABI checks belong in the backend, which knows the calling convention." | Breaks I3: the user-facing failure would come from codegen. Every rule in D2 is decidable from the checked program and the machine facts. | All in sema. The backend asserts only what sema proved (D6). |
| A8 | "Read `.stack_sizes` / `.su` from the image, so foreign images get rows too." | Per-function sizes without Jet's call graph, sealed sets and `#MaxDepth` are not a worst case. Re-walking machine code needs a per-architecture decoder; that is D6's measured stage, not the reporting path. | Rejected for the reporting path. A foreign image reports "not known". |
| A9 | "A note in the image is tamper-prone." | The receipt binds `image_sha256`, which covers the note. A hand-edited note is a different image with a different digest. The note proves what the build *claimed*, not that it is true. | Holds. The claim is made true by sema plus D6. The receipt reports `basis`. |
| A10 | "c5 can be proven with today's fixtures." | `mkelf.py` would have to *write* the note. A case that reads a fixture-authored note proves the reader and renderer, never the bound. | Stage C5-B's proof is labeled "carrier only". Only C5-C closes c5. |
| A11 | "One meaning across tiers (I9)." | On hosted targets a handler is never entered. | E3318 makes `#Interrupt` without a vector table an error on every tier. The checks are sema checks, so `jet run`, O1, O2 and web give the same verdict. Holds. |
| A12 | "Compile-time cost is free." | The walk already runs over every node on every check (F9). D3 adds O(roots + handlers) work and one priority sort. | Expected to be negligible. Confirm with `jet perf` on `jet check` of `Compiler/` before and after **(needs run)**. |
| A13 | "The ABI checks make handlers safe." | Shared mutable state between a handler and the code it preempts is a data race, unless it is atomic, inside a critical section, or behind an SRP ceiling. Nothing in D2 checks that. | It is **not** claimed. Gap G6 goes to #6518's interrupt criteria. No example may show a handler mutating shared state until that rule exists. |
| A14 | "Firmware logic can still be tested on the host." | E3318 rejects any file with a handler when no machine is selected, and E3307 forbids calling a handler. A firmware author who writes logic inside the handler body cannot test it with `jet test` on the host. | Holds only with the thin-handler pattern (D2, "Host testing"): logic in a plain function in a handler-free module, the handler a single call in a board-only module. The binding itself is not host-tested. Making E3318 build-only is rejected (I9). The pattern goes into `embedded.md` (K5), and W2 adds a case in which a host `jet test` of the logic module passes while the board-only handler module is not imported. |

## 5. Verdict table

| Part | Verdict |
|---|---|
| Per-architecture frame model (D1) | GO, and needed independently of c5: an AArch64 `!Mem.Stack` bound is unsafe today |
| Stack, interrupt-priority and entry facts (D1) | GO. Board facts are compiler-internal today; see G-API |
| Sema ABI checks with new codes (D2) | GO |
| Sema nested bound and E3322 (D3) | GO, with every row labeled `frame model` |
| Image note, render, JSON and receipt rows (D4, D5) | GO for the carrier. The proof is "carrier only" |
| `jet build` board report and measured cross-check (D6) | BLOCKED on a board backend (#4136 is frozen in G8; no Thumb card exists) |
| Closing c5 in G2 | NO-GO without gate G-EPOCH |

## 6. Gaps, each as a criterion or a ballot

These are proposed for the orchestrator to attach. Workers do not write to Tower. c5's own text stays unchanged and open until C5-C.

| Gap | Proposed criterion text | Owner card | Proof |
|---|---|---|---|
| G1 | "Sema bounds stack frames on every target the board list names with that target's calling-convention allowance (x86-64, AArch64 AAPCS64, Thumb AAPCS with and without FPU). A triple with no frame model leaves every bound unknown and is never guessed." | #6905 (c5 stage A) | `jet test Compiler --profile ui --filter board_stack_` plus a unit test of `jet_frame_allowance` |
| G2 | "`#Interrupt` handlers pass the interrupt ABI checks in sema with registered codes, one meaning per code: no vector table, unknown vector, handler signature, a vector bound twice, a handler reached by software, over-budget or unbounded stack. Each has a UI snapshot. The forbidden-effect refusal uses the code the owner chooses at G-ICTX." | #6905 (c5 stage A) | `jet test Compiler --profile ui --filter interrupt_` |
| G3 | "For a board build, sema reports the main-thread and nested-interrupt worst-case stack (SRP sum over priority levels with fixed fault levels and the entry frames), and an overrun or unbounded handler fails with E3322 naming the chain and levels." | #6905 (c5 stage A) | UI snapshots `board_stack_over_budget_e3322`, `interrupt_nesting_levels_e3322` |
| G4 | "`jet flash` budget output, JSON and receipt carry the stack rows from the image's Jet budget note, and say 'not known' for an image without one." | #6905 (c5 stage B) | `jet test Compiler --profile cases --filter Flash/stack_row_` |
| G5 | "A board whose scheduler gives tasks their own stacks reports one stack row per task stack, with handler nesting added to each stack it can land on." | #6905 | case on a board with declared task stacks |
| G6 | "Safe Jet cannot share mutable state between an interrupt handler and the code it preempts except through atomics, a critical section or a priority ceiling; violations are sema errors with snapshots." | #6518 (owner of interrupt values) | UI snapshots |
| G7 | "Interrupt priorities are fixed by board facts; a program changes one only in `#Unsafe`, and the stack report states the declared priorities it assumed." | #6518 | UI snapshot plus case |
| G8 | "Both boards declare stack reservations and at least one interrupt (virt_aarch64: a GIC timer or UART IRQ; sensor_v1: SysTick and UART0), so c5 has a non-trivial proof." | #6905 | unit tests in `Compiler/JetFoundation/Tests/Target/TargetMachine.jet` |
| G9 | "`#Interrupt` has a golden example showing a bound handler and its budget row on the board's tier." This is I5, and it is blocked like C5-C. | #6905 | `jet test Compiler --profile golden --filter Embedded/interrupt` |

Owner ballots are listed in §7.

## 7. Owner gates

| Gate | Question | Options and trade-offs | Recommendation |
|---|---|---|---|
| **G-EPOCH** | c1, c2 and c5's full text need a board image. #4136 (AArch64 codegen) is frozen in G8, and no Thumb card exists. | (a) Move #4136 into G2 and file a Thumb card. This costs about 5 worker sessions (per #4136's split note) plus Thumb. (b) Keep #6905 in G2 with c1, c2 and c5 blocked by #4136, accepting that the card cannot close in G2. (c) Move #6905 to G8. | (b) now, with c5 stages A and B landing. Revisit (a) when #6518 (G3) is ready. |
| **G-PRIO** | Where does an interrupt's priority come from? | (a) Board facts only: no syntax; the board author owns preemption. (b) A `priority:` field on `#Interrupt`: a user-typed field, so new syntax that needs ratification, and it splits one fact across two places. (c) Runtime `NVIC` writes: cannot be statically bounded. | (a). If (b) is wanted, it needs its own ballot and a paired proof that it beats (a). |
| **G-API** | Stack and priority facts become public once D-HW-DECLARE1's board values ship in `core.hw` (#6518). | (a) Add them now as compiler-internal fields and let #6518 publish them. (b) Wait for #6518's typed board values. | (a). Cutover then follows #6518's API ballot. |
| **G-BUILDRCPT** | c5 says "board `jet build` … receipts", but `jet build` has no receipt. | (a) Read it as c2's budget report plus the flash receipt. (b) Add a build receipt artifact, which is a new surface. | (a). The owner confirms the reading; the criterion text is not reworded by a worker. |
| **G-ICTX** | Which code refuses a forbidden effect in an interrupt handler, and where the forbidden set lives. Decided together with #7015's ballots B4 and B8 (see that card's design review, §2.5). | (a) Widen E0749 and state the interrupt context as a context row; drop `#Interrupt`'s `effects:` allow-list. One refusal code for every context (I8), but it depends on #7015's B4 outcome. (b) Mint E3321 "interrupt handler reaches a forbidden effect", keyed to the board's `forbidden_effects`. Independent of #7015, but a second code for the same kind of refusal, which #7015's B4 is trying to remove. In both options the allow-list cannot refuse deny-only effects (D2 note), so it cannot be the source. | (a), following #7015. Until it is decided, the forbidden-effect row of D2 is not built. |

## 8. Cutover list (binding)

- **K1:** `TargetMachineUse.stack_bytes` is deleted. `jet_target_validate_ram_budget` reads `TargetMachine.stacks`. The tests at `Compiler/JetFoundation/Tests/Target/TargetMachine.jet:127,164,230,506` migrate to reservations.
- **K2:** `TargetMachineError.UnknownInterrupt`, `.InterruptEffectForbidden` and `.InterruptHandlerUnbounded` are deleted, together with every arm that names them in `Compiler/JetFoundation/Source/Target/TargetMachine.jet`: the debug arms at `:1439-1441`, the exhaustive E3314 arm list at `:1658` (in `jet_target_machine_error_diagnostic`), the fact-name arm at `:1693` and the detail arms at `:1742-1744`. Their three asserts at `Compiler/JetFoundation/Tests/Target/TargetMachine.jet:350-352` are deleted too. Sema's E3319, E3322 and the G-ICTX forbidden-effect code replace them.
- **K3:** `JET_FRAME_ALLOWANCE` (`Frame.jet:14`) becomes `jet_frame_allowance(triple)`. Every caller migrates, including E0921's why-text at `Checks.jet:11610`. The x86-64 value is unchanged, so E0921 snapshots are unchanged **(needs run)**.
- **K4:** `Docs/Spec/spec.md:3527-3542` states the per-target frame allowance and that board roots are guarded like a denial. `:3555-3556` stays about the measured `jet inspect memory`.
- **K5:** `Docs/Spec/Guides/embedded.md:108-109` is corrected on watch. The guide gains a "stack budget" section and an "interrupt handlers and host tests" section stating the thin-handler-over-plain-function pattern (D2, A14).
- **K6:** The citation comment at `Compiler/JetFoundation/Data/Syntax/CoreSurface.jet:186` is replaced by a statement of the rule.
- **K7:** `Compiler/Prelude/Diagnostics.jet` gains E3306, E3307 and E3318-E3320 and E3322 with what/why/fix text, plus E3321 only if G-ICTX chooses (b). E3316's meaning is widened to "sections and stacks". `Docs/Spec/diagnostics.md` and the UI snapshots are updated in the same change.
- **K8:** In `Compiler/JetFoundation/Source/Target/Flash.jet`, `FlashImage` gains `stack`, `FlashBudget` gains stack rows, and the render and overruns include them. `Tests/CLI/flash_over_budget_e3316.txt` and every other rendered-budget golden are re-blessed with the new "not known" row. The reason is "budget gains stack rows; image has no Jet note".
- **K9:** `JetCLIFlashReceipt` gains `budget`. `check_receipt.py` and `receipt_binds_image_and_programmer.case` are updated.
- **K10:** `Tests/Cases/Flash/Fixtures/Firmware/mkelf.py` gains an optional `--budget-note` argument.
- **K11:** Both boards in `TargetMachine.jet:1496-1569` gain stacks, interrupts and entry facts.

## 9. Worker briefs (strictly disjoint paths, at most 3 running at once)

Order: **W1 first**, because W2 and W3 use its types. **W2 and W3 then run in parallel. W4 runs last.** W5 is gated. No worker builds the compiler. The orchestrator makes one batch build under the `mkdir` lock.

### W1 — machine facts and frame model (D1; K1, K3, K11)
- **Paths:**
  - `Compiler/JetFoundation/Source/Target/{TargetFacts,TargetMachine,Frame}.jet`
  - `Compiler/JetFoundation/Tests/Target/TargetMachine.jet`
  - a new `Compiler/JetFoundation/Source/Target/StackBudget.jet` holding the `StackBudget` type and the D3 nesting arithmetic as pure functions, with its unit test `Compiler/JetFoundation/Tests/Target/StackBudget.jet`
- **Tasks:**
  - `TargetStackFact` and the role enum.
  - `TargetInterruptFact.priority`, and `TargetExceptionEntry` on the startup ABI.
  - `jet_frame_allowance(triple)`.
  - Reservation validation (E3314).
  - Delete `stack_bytes`.
  - Board facts for both boards (G8).
- **Proof:** unit tests for the nesting arithmetic (per-level sum, unknown-priority fallback, `.None` nesting, FP and alignment padding, fixed fault levels, default fault handlers, a default handler with no stated bound yielding unknown). Run with `jet test Compiler/JetFoundation --filter StackBudget`; the native test filter matches a test file's stem (`Compiler/JetCLI/Source/CLI/NativeTests.jet:333`), so it selects `Compiler/JetFoundation/Tests/Target/StackBudget.jet`.

### W2 — sema checks and diagnostics (D2, D3; K2, K6, K7 for the D2 codes)
- **Paths:**
  - a new `Compiler/JetSema/Source/Sema/InterruptRules.jet`
  - the root and guard hook in `Compiler/JetSema/Source/Sema/Effects/Checks.jet` (after line 12254 only)
  - `Compiler/JetSema/Source/Sema/MarkerRules.jet:1198` region
  - `Compiler/Prelude/Diagnostics.jet` (the E3306, E3307, E3318-E3320 and E3322 rows only; E3321 only if G-ICTX chooses (b))
  - `Compiler/JetFoundation/Data/Syntax/CoreSurface.jet:186`
  - the deletions in `TargetMachine.jet:124-126`, `:1439-1441`, `:1658`, `:1693`, `:1742-1744` and the test asserts at `Compiler/JetFoundation/Tests/Target/TargetMachine.jet:350-352`, done after W1 lands so neither file is edited concurrently
  - the forbidden-effect row is left out until G-ICTX is decided
  - new snapshots under `Tests/UI/` (`interrupt_*`, `board_stack_*`)
  - one new case, `interrupt_thin_handler_logic_tests_on_host.case`, for the A14 pattern, placed in the cases group the orchestrator names for board-only code
- **Proof:** `jet test Compiler --profile ui --filter interrupt_` and `--filter board_stack_`, each snapshot exercising one rule, plus `Tests/Guards/diagnostics_coverage.jet`.

### W3 — carrier, render, JSON and receipt (D4, D5; K8-K10, and E3316's meaning text)
- **Paths:**
  - `Compiler/JetFoundation/Source/Target/Flash.jet`
  - `Compiler/JetCLI/Source/CLI/Flash.jet`
  - `Tests/Cases/Flash/**`
  - `Tests/CLI/flash_over_budget_e3316.txt`
  - the E3316 row of `Compiler/Prelude/Diagnostics.jet`, a different row from W2's, merged by the orchestrator
- **Tasks:**
  - Parse the note.
  - Add the stack rows (and the "not known" row).
  - Add the JSON fields and the receipt `budget`.
  - Extend E3316's overruns to stacks.
- **Proof:** new cases `Flash/stack_row_from_budget_note` (fixture note, labeled carrier-only), `Flash/stack_row_not_known_without_note`, and `Flash/stack_over_board_reservation_e3316`. The three existing Flash cases are re-blessed with the K8 reason.

### W4 — docs (K4, K5, diagnostics.md)
- **Paths:** `Docs/Spec/spec.md` (3527-3556 region), `Docs/Spec/Guides/embedded.md`, `Docs/Spec/diagnostics.md`.
- **Proof:** `jet Tools/Agent/AgentDocFlags.jet --policy-only` and `Tests/Guards/agents_contract.jet`.

### W5 — gated: board backend cross-check and example (D6, G9)
- **Starts:** only after a board code generator lands (#4136 and a Thumb card).
- **Tasks:**
  - Move the frame-bound assertion out of `X64Select.jet:6561-6567` to the shared layout point.
  - Emit `.note.jet.budget` and the vector table.
  - Check the startup stub against `TargetExceptionEntry`.
  - Add the measured basis.
  - Add the golden example.
- **Proof:** `jet test Compiler --profile cases --filter Flash/watch_edit_cycle_qemu` (c1), `--filter Flash/over_budget` (c2), a new `Flash/interrupt_nesting_receipt_qemu` on qemu-system-aarch64 (c5), and `jet test Compiler --profile golden --filter Embedded/interrupt`.

### Batch close gate (orchestrator, one heavy job at a time)

```
jet build --profile dev Compiler -- --rebuild-core
jet test Compiler --profile ui --filter interrupt_
jet test Compiler --profile ui --filter board_stack_
jet test Compiler --profile cases --filter Flash/
jet test Tests/Guards
jet check --keep-going
```

Record the batch compiler's identity and the zero-new-failure comparison against the last full-suite baseline. W1's unit tests run with `jet test Compiler/JetFoundation --filter StackBudget`. These stages prove G1-G4 and G8. **They do not close c5**, which needs W5's `Flash/interrupt_nesting_receipt_qemu` on a batch compiler.
