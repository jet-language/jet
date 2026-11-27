# Block Footprint Design Review (#7033)

Date: 2026-11-26 (updated 2026-11-27 for single-engine unification and effect
facts). Card #7033 ("Show what a block reads and writes").

Subject: zero-new-syntax tooling design that infers what any checked block or
line range reads, writes, takes, and performs as capability effects directly
from compiler-checked facts, exposes it through
`jet inspect footprint FILE:LINE[-LINE]` (human and `--json`) and through
JetLSP (hover / code lens for the inferred footprint, plus an `Extract function`
code action whose generated parameters carry that exact inferred `x: T`,
`x: ^T`, `x: ^^T` footprint).

Sources audited in tree:
- `Compiler/JetFoundation/Source/Facts/Body.jet` (`FnBody`, `BodyTree`, `NodeKind`, `BodyCallArg`, `BodyLambda`, `BodyParameter`, `BodyPlace`)
- `Compiler/JetFoundation/Source/Facts/BodyStmt.jet` (`StmtKind`)
- `Compiler/JetFoundation/Source/Facts/Declarations.jet` (`TEffectFacts`, `TEffectSpan`)
- `Compiler/JetFoundation/Source/Facts/Checked.jet` (`TLocal`, `TFieldRef`, `TMethodRef`, `TBuiltinOp`, `TCapture`)
- `Compiler/JetFoundation/Source/Registry/BuiltinMethods.jet` (`BUILTIN_METHOD_ROWS`)
- `Compiler/JetFoundation/Source/Collections.jet` (`COLLECTION_OPERATIONS`)
- `Compiler/JetSema/Source/Sema/Footprint.jet` (`sema_footprint_solve_module`, `FnBody.receiver_footprint`, canonical `sema_block_footprint`)
- `Compiler/JetSema/Source/Sema/Calls/Checking.jet` (`sema_call_lower_bound_arguments`, `sema_call_marked_move_place`, `sema_call_marked_move_value`)
- `Compiler/JetSema/Source/Sema/Calls/Methods.jet` (`sema_ownership_check_method_call_with_footprint`, receiver pinning and lowering)
- `Compiler/JetSema/Source/Sema/Ownership/CopySites.jet` (`NodeKind.Clone` vs actual transfer)
- `Compiler/JetDriver/Source/Driver/Identity.jet` (`JetDriverDocModule`)
- `Compiler/JetSemIndex/Source/SemIndex/Types.jet` (`SemIndex`, `SemCallable`, `SemDef`, `SemRef`, `SemMember`, `SemEffect`)
- `Compiler/JetSemIndex/Source/SemIndex/Footprint.jet` (thin projection over `JetSema`)
- `Compiler/JetCLI/Source/CLI/InspectFootprint.jet`
- `Compiler/JetLSP/Source/LSP/{Footprint,Navigation,Commands,CodeActions}.jet`

## 1. Prior art and design positioning

Block-level read/write/take/effect inference overlaps three established compiler
and IDE traditions, each of which highlights specific pitfalls to avoid:

1. **rust-analyzer (`extract_function` and `CaptureKind`)**:
   rust-analyzer analyzes selected HIR/MIR statements to classify every
   captured outer binding into shared borrow (`&T`), mutable borrow (`&mut T`),
   or consuming move (`T`), folding field projections back to root bindings
   when synthesizing helper signatures. Rust's surface language, however, has no
   declared/inferred method receiver field footprints (`^self.[a, b]`) and no
   compiler-solved capability effect rows (`-[IO, FS]>`), so any `&mut self`
   method call forces whole-receiver mutation in the summary and side effects
   remain invisible. Jet's checker already solves both `FnBody.receiver_footprint`
   and `FnBody.effects`, allowing a strictly more informative block summary.
2. **Swift and Clang (ownership modifiers, capture lists, and effect inference)**:
   Swift distinguishes `mutating` vs non-mutating methods, `borrowing` vs
   `consuming` parameters, and explicit `throws`/`async` effects; Clang's
   consumed-state analysis and Blocks capture rules separate read-only captures
   from mutable `__block` captures and track escaping closures. Neither
   ecosystem exposes a unified block-footprint query that combines field-level
   ownership access with transitive capability effects directly from one
   semantic pass.
3. **Java / Kotlin and IntelliJ IDEA (`Extract Method` dataflow)**:
   IntelliJ's `Extract Method` computes live-in, live-out, and mutated-variable
   sets over the AST/CFG (and enforces Java's effectively-final capture rule or
   Kotlin's mutable `Ref` boxing). Because JVM references alias freely and side
   effects are untracked, IDE dataflow can report local reassignments but cannot
   distinguish read-only borrows from consuming transfers or surface transitive
   I/O and filesystem capabilities reliably.

Jet's design takes the exact ownership lattice from the Rust/Swift lineage
(`read < write < take`), keeps zero new syntax, and adds two Jet-native
compiler facts that IDE-only walkers cannot reconstruct: solved method receiver
field footprints (`^self.[a, b]`) and block-scoped capability effects
(`FnBody.effects`).

## 2. Compiler truth sources: ownership, receiver footprints, and effects

All facts needed for block footprint inference are already produced during
semantic checking and carried on the checked `JetDriverDocModule` bundle
(`JetDriverCompileMode.Doc`):

1. **Method receiver footprints (`Compiler/JetSema/Source/Sema/Footprint.jet`, `FunctionCheck.jet`)**:
   `sema_footprint_solve_module` solves every struct/impl method's stored-field
   footprint (`^self.[a, b]` when stated and checked by `E0231`, or inferred to
   a fixpoint over sibling `self` calls when unstated), and `FunctionCheck`
   attaches that solved footprint to `FnBody.receiver_footprint: [String]?`.
   Because `self` is omitted from `FnBody.params`, receiver convention and owner
   type live on `FnBody.kind` (`TFuncKind.Method` / `TFuncKind.TraitMethod`).
   `None` means whole `self` (or consuming `^^self`); `Val(fields)` means the
   call touches only those stored fields of its receiver.
2. **Ownership and place access on checked `BodyTree` (`FnBody.tree`)**:
   - Every local reference (`NodeKind.Local(local: TLocal)`) carries checked
     `name`, `symbol_id`, declaration `span`, `ty: Type`, `mutable`, and
     `generated`. Every field projection (`NodeKind.Field`) carries `name` and
     checked `ty: Type`.
   - Assignments lower to `StmtKind.Assign(place, op, value, ...)`.
   - Call arguments lower via `sema_call_lower_bound_arguments` into
     `BodyCallArg`: `mut_borrow == true` marks `AccessConvention.Write` (`^`),
     `borrow == true` marks non-scalar `AccessConvention.Read`, and scalar
     `Read` arguments have both flags false (so `!borrow && !mut_borrow` must
     never be misclassified as `Take`).
   - Actual consuming transfers lower explicitly to `NodeKind.Move(value)`,
     `NodeKind.Drop(value)`, `NodeKind.Close(value)`, and `FnValue.Send(value)`.
   - Copies at owning destinations lower to `NodeKind.Clone(value, fact)` or
     `NodeKind.ExplicitCopy(value)`, which **read** their inner place rather
     than taking it.
   - Explicit place borrows lower to `NodeKind.Borrow(place, access)`, checked
     indexing carries `NodeKind.Index(..., access, ...)`, and receiver pinning
     emits `generated` `binder_ref_*` `StmtKind.Let` temps whose initializer
     holds the real user place.
   - Built-in and handle operations lower to `NodeKind.BuiltinMethod`
     (`TBuiltinOp`) and `NodeKind.HandleMethod` (`BodyHandleOp`), classified
     exhaustively into `Read`, `Write`, or `Take`.
3. **Block-scoped capability effect facts (`FnBody.effects: TEffectFacts`)**:
   Every checked `FnBody` carries `effects: TEffectFacts` with:
   - `direct_spans: [TEffectSpan]` — every direct capability effect site and
     its exact source `Span` inside that function body;
   - `solved: [String]` — the transitive fixpoint set of capability effects
     (`IO`, `FS`, `Net`, `Clock`, `Env`, `Unsafe`, `Panic`, user effects, etc.)
     solved for that callable by `JetSema`'s effect checker.
   Crucially, block footprint inference must **not** copy the enclosing
   function's `effects.solved` wholesale — doing so would wrongly blame a pure
   block inside an impure function for effects happening on other lines.
   Instead, the engine computes block-scoped effects by unioning:
   - every `TEffectSpan` in the enclosing `FnBody.effects.direct_spans` whose
     span overlaps the selected statements' `actual_span`;
   - `"IO"` whenever a selected statement contains `NodeKind.Print(_)`; and
   - the solved `effects` of every function, method, or static callable
     directly invoked inside the selected statements (resolved from checked
     `FnBody.effects.solved` across all loaded modules and from `SemIndex`
     cross-module summaries/callables for Core or external methods).
4. **Cross-module semantic index (`Compiler/JetSemIndex/Source/SemIndex/Types.jet`)**:
   `SemIndex` supplies cross-module receiver conventions (`SemCallable.receiver`)
   and effect summaries (`SemEffect.inferred` / `SemCallable.effects`) for
   Core and external methods whose `FnBody` is not in the user module slice.

## 3. Unified single-engine architecture (eliminating the duplicate walker)

An earlier implementation split footprint analysis across two layers:
- `Compiler/JetSema/Source/Sema/Footprint.jet` solved method receiver
  footprints (`^self.[a, b]`), while
- `Compiler/JetSemIndex/Source/SemIndex/Footprint.jet` contained a 1,200-line
  standalone `BodyTree` walker that duplicated ownership/method/field
  resolution outside `JetSema` and omitted effect facts.

The remediated architecture places **one canonical engine** in
`Compiler/JetSema/Source/Sema/Footprint.jet` (layer `sema`, depending only on
`jet_foundation` and `jet_parser`):

- **Layer-neutral inputs in `JetSema`**:
  - `SemaBlockFootprintModule` (`path`, `physical_path`, `items`, `functions`,
    `symbols: SymbolTable?`)
  - `SemaBlockFootprintMethodRow` (`key`, `owner_name`, `receiver_access`,
    `receiver_footprint: [String]?`, `receiver_field_types: [String:Type]`,
    `effects: [String]`)
- **Canonical entry point and result in `JetSema`**:
  - `sema_block_footprint(modules: [SemaBlockFootprintModule], extra_methods: [SemaBlockFootprintMethodRow], target_path: String, range: Span) -> SemaBlockFootprint?`
  - `SemaBlockFootprint` carries `module_path`, `function_name`, `span`,
    `entries`, `reads`, `writes`, `takes`, and `effects: [String]`.
  - Canonical helpers `sema_block_footprint_params`,
    `sema_block_footprint_summary`, `sema_footprint_display_type`,
    `sema_footprint_stmt_span`, `sema_footprint_function_span`,
    `sema_footprint_find_function`, and `sema_footprint_select_stmts` live
    alongside `sema_footprint_solve_module` in `JetSema`.
- **Thin projection in `Compiler/JetSemIndex/Source/SemIndex/Footprint.jet`**:
  - Shrinks from 1,200 lines to a thin projection (~120 lines) that adapts
    `[JetDriverDocModule]` and `SemIndex?` into `[SemaBlockFootprintModule]`
    and `[SemaBlockFootprintMethodRow]`, delegates directly to
    `sema_block_footprint`, and projects the result into `SemBlockFootprint`
    for both `Compiler/JetCLI/Source/CLI/InspectFootprint.jet` and
    `Compiler/JetLSP/Source/LSP/Footprint.jet`.
  - Neither `JetCLI` nor `JetLSP` contains a walker of its own; both render the
    exact same `SemaBlockFootprint` facts (including `effects`).

## 4. Semantics and edge-case invariants

1. **Access lattice (`Take > Write > Read`)**:
   Repeated uses of `(root, field_path)` merge upward under `Read < Write < Take`.
   Compound assignment (`n += 1`) records `Write`; read + write merges to
   `Write`; write + move/drop merges to `Take`.
2. **Field precision and receiver footprint expansion**:
   - Direct field accesses record dotted paths (`c.limit`, `c.hits`).
   - Calling a method whose solved `FnBody.receiver_footprint` is `Val(fields)`
     on place `p` expands to `p.<field>` at the method's receiver convention
     (`Read` or `Write`) instead of claiming whole `p`.
   - When whole `p` is written or taken, weaker-or-equal sub-field entries of
     `p` are subsumed; a strictly stronger field access (e.g. reading whole `p`
     while writing `p.hits`) remains visible.
3. **Root parameter projection for `Extract function`**:
   Because Jet functions accept whole-value parameters (`x: T`, `x: ^T`,
   `x: ^^T`), `sema_block_footprint_params` folds each distinct outer root
   binding to its strongest access across the root and all its accessed fields
   in deterministic first-use order.
4. **Block-local scoping and nested selections**:
   Bindings declared inside the selected statements (`Let`, `RefutableBind`,
   tuple/struct/list destructuring, loop induction variables, `TaskGroup`,
   `Layout`, `Transact`, pattern bindings, and lambda parameters) are excluded
   from the external footprint. When a compound statement strictly encloses
   `range`, selection descends into its child blocks so inner ranges treat
   enclosing loop/branch variables as external inputs.
5. **Block-scoped effects**:
   `effects` contains the sorted, deduplicated capability names triggered by
   statements inside `actual_span` (direct overlapping `direct_spans`,
   `NodeKind.Print` -> `"IO"`, and transitive `solved` effects of callees
   invoked within the selection). Pure blocks report an empty `effects` list
   even when enclosed in an impure function.
6. **Fail-closed checking**:
   Non-checking files exit non-zero with compiler diagnostics rather than
   fabricating a syntactic guess; malformed or out-of-range `FILE:LINE[-LINE]`
   specifiers report usage diagnostic `E2104` (exit code `2`).

## 5. Adversarial review of claims and failure modes

Every claim in sections 2-4 was stress-tested against adversarial code patterns:

1. **Indirect calls, closures, and trait objects (opaque callees)**:
   - *Attack*: Calling a function value (`cb()`) or trait object method inside a
     selected block cannot resolve to a single static `FnBody.key` at the call
     site, so callee-table lookup misses transitive effects or receiver
     footprints.
   - *Mitigation & bound*: Direct effect spans recorded by the effect checker
     in `FnBody.effects.direct_spans` overlapping `actual_span` still surface
     effects attributed to the call site, and `NodeKind.Lambda` literals are
     walked inline. For genuinely polymorphic/indirect call targets whose
     effects are not directly spanned at the call site, effect reporting is
     conservative-under on that edge (logged in Residual Gaps).
2. **`Shared<T>` and interior mutability / module globals**:
   - *Attack*: Mutating through a `Shared<T>` guard or calling a helper that
     writes a module-level `^global` changes observable state without writing a
     local variable passed as `^x`.
   - *Mitigation & bound*: `SharedGuardMap` / `SharedGuardSplit` with
     `editable == true` and `SharedGuardWait` explicitly mark the guard place
     as `Write`. Module-global writes inside callees do not fabricate fake
     local parameters (they are not local places), and capability effects on
     those callees surface via `effects`.
3. **Field subsumption vs. whole-parameter widening in `Extract function`**:
   - *Attack*: A block that writes `c.hits` while reading `c.limit` reports
     field-granular entries (`read c.limit`, `write c.hits`), yet
     `sema_block_footprint_params` must widen `c` to `c: ^Counter`. If the
     surrounding function simultaneously holds a borrow on another field of `c`
     across the extracted region, passing `^c` to a top-level helper is
     stricter than inline disjoint field borrows.
   - *Mitigation & bound*: This is a real Jet type-system invariant, not a
     footprint bug: top-level helper parameters cannot express `^c.[hits]`
     (only methods carry receiver footprints `^self.[hits]`). Keeping
     field-granular `entries` distinct from widened `params` preserves exact
     reporting for inspection while generating valid Jet parameter syntax for
     extraction.
4. **Generated `binder_ref_*` pin temps double-counting whole receivers**:
   - *Attack*: Receiver lowering in `Calls/Methods.jet` emits a synthetic
     `let binder_ref_N = ^c` before calling `c.bump(step)`. Walking that `Let`
     eagerly would record whole `c` as `Write`, subsuming `c.hits` and
     destroying receiver-footprint precision.
   - *Mitigation*: `binder_ref_*` initializers are recorded in `pin_inits` and
     marked `pin_consumed` when a method call expands `receiver_footprint` onto
     `c.<field>`. Any pin not consumed by a method call is flushed after the
     statement walk so standalone borrows are never lost.
5. **Enclosing-function effect bleed**:
   - *Attack*: A naive implementation reading `fn_body.effects.solved` directly
     would report `IO` on a pure `x + 1` line inside `run` just because a later
     line calls `print(...)`.
   - *Mitigation*: The engine never copies the enclosing function's `solved`
     list; it filters `fn_body.effects.direct_spans` strictly by span overlap
     with `actual_span` and unions only `solved` sets of callees actually
     called inside the selected statements.
6. **Multi-exit / live-out local extraction boundaries**:
   - *Attack*: A selected range containing `return`, `break`, or declaring a
     local used on a later line cannot be extracted into a void helper without
     altering control flow or returning the newly bound value.
   - *Mitigation*: `sema_block_footprint` accurately summarizes reads, writes,
     takes, and effects of any checked range regardless of control flow;
     JetLSP's `Extract function` gates refactoring applicability separately on
     statement structure and selection bounds.

## 6. Verdict and residual gaps

**Verdict: Approved with unification into `JetSema`.** Moving the canonical
block-footprint analyzer into `Compiler/JetSema/Source/Sema/Footprint.jet`,
reducing `Compiler/JetSemIndex/Source/SemIndex/Footprint.jet` to a thin
projection, and surfacing block-scoped `effects` in `SemaBlockFootprint`,
`jet inspect footprint`, and JetLSP eliminates the duplicate walker, preserves
zero new syntax and zero added `.copy()` allocations, and delivers one
compiler-backed truth source for reads, writes, takes, receiver footprints, and
capability effects.

**Residual gaps (explicitly tracked, not hidden)**:
- Indirect calls through opaque function values (`NodeKind.IndirectCall`) or
  trait-object dispatch do not yet intersect the callee's function-type effect
  row (`Type.Fn` effect annotation) when no `direct_spans` entry covers the
  call site.
- Module-level mutable global reads and writes (`FnBody.effects.module_reads` /
  `module_writes`) are not yet projected as a separate `"global"` origin in
  `SemaFootprintEntry` (only local/parameter places and capability effects are
  emitted).
- Nested lambda captures with `lambda.is_move == true` walk the lambda body
  uniformly; non-`Copy` outer places read inside a `move` closure could be
  further upgraded to `Take` using `TCapture` facts in a follow-up pass.
