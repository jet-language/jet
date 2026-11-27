# Adversarial Soundness Review: Two-Phase Borrows for Sequential Nested Calls

Date: 2026-11-27  
Scope: Reserving `^arg` exclusive write borrows during call argument evaluation and activating exclusivity at callee entry (`jfmt_write(^f, read(f))`), verified against Jet Sema (`Compiler/JetSema/Source/Sema/Ownership/Checks.jet`), IR lowering (`Compiler/JetIR/Source/BuildExpr.jet`, `BuildLinks.jet`), and native backend codegen (`Compiler/JetBackend/`).

## 1. Problem Statement and Existing Asymmetry

Jet already models two-phase reservations for method receivers and direct-slot accesses via `SemaOwnershipCallAccess{reserved, retained}` in `Compiler/JetSema/Source/Sema/Ownership/Checks.jet` (`sema_ownership_call_access_conflict`, lines 4130–4179):

- `xs.push(xs.len())` succeeds because `xs` is reserved on the receiver and `xs.len()` is checked through `sema_ownership_nested_receiver_checks` (lines 6515, 6520) with `holds: false` for a `Read` receiver.
- `jfmt_write(^f, read(f))` is currently rejected with `E0204` (`Jet.UseWhileWriteActive`) solely because `sema_ownership_nested_argument_checks` (line 6477) hardcodes `holds: true` for every nested call argument, even when the nested call takes the place by `AccessConvention.Read` and completes before the outer call enters.

Before lifting that restriction, we attack every possible soundness failure mode.

---

## 2. Adversarial Attack Matrix

### Attack 1: Direct Aliasing at Callee Entry
- **Cases**:
  - `f(^x, x)` (outer call holds both `^x` write and retained `x` read simultaneously)
  - `f(^x, ^x)` (two write arguments to the same place)
  - `f(x, ^x)` (earlier retained read followed by write)
  - `f(^x, view_of(x))` (nested call returns `View<T>` or `ViewMut<T>` pointing into `x`)
  - `f(^x, fn() { x })` (argument constructs a closure capturing `x`)
- **Analysis**:
  - `f(^x, x)` and `f(x, ^x)`: Direct argument places are checked at `Checks.jet:4332` with `holds = read_held || arg.convention == Move || ...`. For non-scalar `x`, `read_held` is `true`, so `active.reserved && !(active.retained && holds)` is `false` -> `E0204` still fires! For scalar `x` (e.g. `Int`), `x` is passed by value (copied before call entry), so no alias exists inside `f`.
  - `f(^x, ^x)`: `access == AccessConvention.Write`, so line 4152 never skips -> `E0204` fires!
  - `f(^x, view_of(x))`: `sema_ownership_record_call_result_views` (`Checks.jet:5623–5650`, invoked at line 6624) extracts every returned view loan from `arg.expr` and checks it against `accesses` with `holds: true` -> `E0204` fires!
  - `f(^x, fn() { x })`: `sema_ownership_check_argument_captures` (`Checks.jet:6604–6623`) checks every lambda capture against `accesses` with `holds: true` -> `E0204` fires!
- **Verdict**: **SAFE** — callee entry never receives overlapping live aliases.

### Attack 2: Write-During-Reservation / Move-During-Reservation
- **Cases**:
  - `f(^x, mutate(^x))` (nested call mutates `x` through a `^` param while `^x` is reserved)
  - `f(^x, x.push(1))` (nested method mutates `x` via `^self` while `^x` is reserved)
  - `f(^x, consume(x))` (nested call moves `x` out via `^^` while `^x` is reserved)
  - `f(^xs[i], mutate_list(^xs))` (nested call resizes `xs`, invalidating element pointer `&xs[i]`!)
- **Analysis**:
  - `mutate(^x)` and `mutate_list(^xs)`: `arg.convention == AccessConvention.Write` (or `arg.expr` is `.Place(_, PlaceAccess.Write, _, _)`). Because `access == AccessConvention.Write`, `sema_ownership_call_access_conflict` unconditionally rejects it against the overlapping reserved `^x` / `^xs[i]` (`sema_ownership_places_overlap(xs[i], xs) == true`)!
  - `x.push(1)`: `sema_ownership_nested_receiver_checks` resolves `^self` to `access = AccessConvention.Write`, which unconditionally conflicts with the reserved `^x`!
  - `consume(x)` / `consume(x.move())`: In `sema_ownership_nested_argument_checks`, a nested argument passed to a `Move` (`^^`) parameter MUST set `holds: true` (or `access = Write`)! **CRITICAL INVARIANT #1**: `sema_ownership_nested_argument_checks` MUST NOT relax `holds` when `arg.convention == AccessConvention.Move` or when the nested argument is `.Place(_, PlaceAccess.Take, _, _)` or triggers an implicit move of a non-Copy place.
  - **CRITICAL INVARIANT #2**: What if a nested call has an unmarked `^` parameter (auto-write) or implicit `^^` move? `arg.convention` on the AST `CallArg` is only populated during Sema call checking; `sema_ownership_nested_argument_checks` runs AFTER nested calls are checked (post-order), so `arg.convention` reflects `AccessConvention.Write` and `AccessConvention.Move` when mutated on the checked call — HOWEVER, `sema_ownership_check_call_arguments_with_accesses` checks `args` on a local copy in some paths (`^args: call.args`), so we MUST also record nested call write/move accesses or verify `state.nested_call_writes` / `arg.convention` / `expr == .Place(_, Write|Take)` AND check `state.moved`!
  - Specifically, if `consume(x)` ran during arg 2 evaluation (which is checked BEFORE the outer call's `sema_ownership_check_call_arguments_with_accesses` runs!), `x` is ALREADY in `state.moved`! Checking `sema_ownership_place_moved(state, place) != None` guarantees a moved place can NEVER slip through as a benign `holds: false` read!
- **Verdict**: **SAFE** provided `holds` is relaxed ONLY when `access == AccessConvention.Read`, the nested argument is NOT a move (neither `arg.convention == AccessConvention.Move`, nor `.Place(_, Take)`, nor moved in `state.moved`), and returned views/captures remain checked with `holds: true`.

### Attack 3: Interior Mutability (`Cell<T>`, `Shared<T>`, `Atomic<T>`)
- **Cases**:
  - `f(^s, bump_cell(s))` where `s` contains a `Cell<Int>` or `Shared<Counter>` and `bump_cell(s: S)` mutates the cell through a `Read` parameter before returning an `Int`.
- **Analysis**:
  - In `JetIR` (`BuildExpr.jet:4626–4627`), `ir_place_address(^s)` computes the address of `s` (a stack/aggregate pointer) without modifying memory. Jet's native backend has no alias attributes to violate: a search for `noalias` under `Compiler/` returns zero matches, so no optimizer pass assumes `^` parameters are unaliased at argument-evaluation time.
  - `bump_cell(s)` runs strictly before `f` is entered, updates the interior cell completely, and returns its scalar/owned result.
  - `f` then enters with exclusive write access to `s` and observes the updated value consistently.
  - No data race (single-threaded sequential argument evaluation), no violated aliasing assumption, no torn state.
- **Verdict**: **SAFE**.

### Attack 4: `Link<T>` Runtime Exclusivity Token (`IR_LINK_BACK_WRITE`) — REAL HAZARD FOUND!
- **Case**: `f(^link.*, read(link.*))` where `link: Link<T>`.
- **Hazard Discovered in `BuildExpr.jet:4626` + `BuildLinks.jet:367`**:
  - In `ir_call_row`, arguments are lowered in source order in a single loop.
  - For a `Write` parameter on `^link.*`, `ir_place_address` immediately calls `ir_link_write_deref_address`, which **acquires the runtime write-exclusivity flag on `link` BEFORE evaluating argument 1 (`read(link.*)`)**!
  - Then argument 1 calls `ir_link_read_deref_scoped`, which checks the runtime exclusivity flag, sees the active write token from argument 0, and **traps at runtime** — even though `f` hasn't even started yet!
  - Worse, if argument 1 exits early via `?`, `ir_write_backs` in `ir_call_row_emit` would never run to release the prematurely acquired `IR_LINK_BACK_WRITE` token!
- **Mitigation (Mandatory)**:
  - Keep `Deref` of a `Link<T>` (`^link.*`) **excluded** from two-phase relaxation (a `Link<T>` deref acquires a runtime write token immediately upon address evaluation, so it is NOT merely reserved — its `reserved` flag MUST be `false` at `Checks.jet:4368` when the write place contains a `Deref` step!).
  - With `reserved = false` for `Link` derefs, `f(^link.*, read(link.*))` is cleanly rejected at compile time with `E0204` instead of trapping or leaking a lock token at runtime.
- **Verdict**: **SAFE** with `Deref`-containing places excluded from two-phase reservation.

### Attack 5: Panic / Unwind / `?` Early-Exit Drop Safety
- **Cases**:
  - `jfmt_write(^f, try_read(f)?)` where `try_read(f)` returns `Err(...)`
  - `jfmt_write(^f, may_panic(f))` where `may_panic(f)` panics
- **Analysis**:
  - At the moment `try_read(f)?` returns `Err` or panics, `jfmt_write` has NOT been called; `^f` was only a reserved pointer (not moved, not disarmed, not partially overwritten).
  - For normal locals/fields/indices, `ir_place_address` does not disarm `f`'s drop or allocate any unfreed bridge.
  - What about `[T#N]` fixed-array bridge (`ir_fixed_bridge`, `BuildExpr.jet:4636`) or `ir_map_place_address`?
    - `ir_fixed_bridge` allocates a temporary `List` copy of `[T#N]`; on `?` before `ir_call_row_emit`, normal scope drops clean up `f`, and `[T#N]` itself is completely untouched.
    - No double-free, no drop of uninitialized memory, no dangling pointer.
- **Verdict**: **SAFE**.

### Attack 6: Re-entrant Callbacks
- **Cases**:
  - `jfmt_write(^f, apply_cb(fn() { read(f) }))` (closure consumed by a nested call)
  - `with_cb(^f, fn() { f.width })` (closure handed to the reserving call itself)
  - `jfmt_write(^f, held())` where `held: keep(fn() { f.width })` stored an owned closure
- **Analysis**:
  - A closure passed to a nested call's call-scoped `fn` parameter is lent only through that nested call (`sema_ownership_collect_lambda_requirement_events`: `through_call` for a retaining lambda). The nested call returns before the outer call activates `^f`, so the read capture ends before exclusivity starts. This is the same shape as the accepted `read(f)` argument and is **accepted** on the built Stage 1 compiler. It cannot escape: returning a call-scoped `fn` parameter is refused (`Jet.ReadOnlyValueNotOwned`).
  - A closure handed to the reserving call itself stays lent across the callee's execution, so `with_cb(^f, fn() { f.width })` is **rejected** with `E0204` (`Jet.UseWhileWriteActive` on `f.width`).
  - An owned (`^^`) escaping closure copies or moves its captures at construction (`facts.escapes` makes a non-Copy capture `moves_owner`, a Write access). A stored closure therefore holds no alias of `f`. The probe printed the pre-write value `3` twice.
- **Verdict**: **SAFE**. Callbacks that finish before activation are accepted; callbacks that the activated callee can run are rejected.

### Attack 7: Indirect / Function-Value Calls and Method Calls
- **Cases**:
  - `f_val(^s, read(s))` (calling a closure/fn value)
  - `obj.append(read(obj))` (method call with `^self` receiver + nested call reading `obj`)
  - `jfmt_write(^f, fmt_pair(read_a(f), read_b(f)))` (deeply nested read calls)
- **Analysis**:
  - All three flow through `sema_ownership_check_call_arguments_with_accesses` -> `sema_ownership_check_argument_evaluation` -> `sema_ownership_nested_argument_checks`.
  - In `fmt_pair(read_a(f), read_b(f))`, `sema_ownership_nested_argument_checks` recurses through `EvaluateNow`, so both `read_a(f)` and `read_b(f)` emit non-holding `Read` checks and pass, while `fmt_pair(read_a(f), mutate(^f))` emits a `Write` check on `mutate(^f)` and is rejected with `E0204`.
- **Verdict**: **SAFE**.

---

## 3. Soundness Conclusion & Required Implementation Invariants

Two-phase borrows for sequential nested calls (`jfmt_write(^f, read(f))`) are **SOUND** under Jet's ownership model and IR/codegen semantics **if and only if** all five invariants below hold:

1. **Nested read relaxation only**: In `sema_ownership_nested_argument_checks` (`Checks.jet:6475–6478`), set `holds` to `false` ONLY when `access == AccessConvention.Read`, `arg.convention != AccessConvention.Move`, `arg.expr` is not a `.Place(_, PlaceAccess.Take, _, _)` or `.Place(_, PlaceAccess.Write, _, _)`, and no place in `places` is marked moved in `state.moved` (nor written in nested call state).
2. **All nested writes & moves remain forbidden**: `f(^x, mutate(^x))`, `f(^x, x.push(1))`, `f(^x, consume(x))`, and `f(^xs[i], xs.push(1))` MUST remain rejected with `E0204`.
3. **Retained aliases & returned views remain forbidden**: `f(^x, x)`, `f(^x, ^x)`, `f(x, ^x)`, `f(^x, view_of(x))`, and `f(^x, fn() { x })` MUST remain rejected with `E0204`.
4. **`Link<T>` derefs excluded from reservation**: A `Write` argument whose place traverses a `Deref` (`^link.*`) MUST set `reserved: false` so runtime `IR_LINK_BACK_WRITE` acquisition cannot race or trap during later argument evaluation.
5. **Activation at callee entry**: `sema_ownership_activate_call_reservations` and per-argument `holds: true` checks guarantee exclusive access upon entering the callee across `-O0`, `-O1`, and `-O2`.

## 4. Verification on the built Stage 1 compiler

Every invariant was exercised with a Stage 1 compiler built from this change (`jet build --profile dev Compiler`, identity `jet a0.0.46-dev`):

- `Tests/Run/Ownership/TwoPhaseCallBorrows.jet`: `write_line(^f, describe(f))`, `write_line(^f, joined(describe(f), count(f)))`, `grow(^xs, xs.len())`, `grow(^xs, xs[0] + xs.len())`. Output is identical at `-O0` (`jet run`), `-O1` and `-O2` (`jet build`).
- `Tests/UI/Ownership/two_phase_call_rejects_aliasing_during_reservation.jet`: `E0204` for a nested write (`widen(^f)`), a nested move (`consume(f)`), a direct alias (`alias(^f, f)`) and a closure given to the reserving call (`with_callback(^f, fn() { … })`). The closure consumed by a nested call (`apply(fn() { … })`) is accepted in the same file.

## 5. Interaction with structural Copy (D27 Part A)

Structural Copy does not widen the relaxation. A reserved write is relaxed only for nested reads that finish before activation. A direct argument that reads the same place still holds it, Copy or not: `shift(^p, p)` with `p: Point` (16 bytes, structurally Copy) and a read parameter `from: Point` is still rejected with `E0204` on the built compiler, because a read parameter is a borrow, not a copy. The ownership walk now uses one Copy judgment for moves, call marks, captures and argument holds (`sema_ownership_state_type_is_copy`), so the reservation check and the move check cannot disagree on whether an argument is an alias.

`Link<T>` deref exclusion (invariant 4) is established by code review of `sema_ownership_place_has_deref` and `can_reserve` in `Checks.jet`. No `Link<T>` program in `Tests/` exercises it at runtime.

## 6. Nested writes against a reserved receiver or a held read

The first Stage 1 build classified every nested `^x` argument as a write against the whole enclosing call. It rejected 65 sites of the compiler's own sources under `jet check --keep-going Compiler` that the base compiler accepts. There were two shapes:

- **Receiver shape (45 sites):** a reserved receiver beside a nested write of the same root, `p.cold_sites.push(patch_jcc(^p, 3))`.
- **Held-read shape (19 sites):** a held read argument beside a nested write, `parser_value(state, parser_lookahead(^state, 1))`.

Base checks these as a held read: the nested write conflicts with a reserved `^` argument, not with a reserved receiver or a read argument.

Probing base lowering at `-O0` and `-O2` separates sound from unsound:

- **Sound:** a whole binding or field-path place sees the nested write's result, because the write runs to its end before the call takes its places. Examples: `xs.push(grow(^xs))`, `b.log.push(grow_box(^b))`, `first_of(ys, grow(^ys))`.
- **Unsound:** a place reached through an element of what the nested write grows is addressed first and goes stale. `b.items[0].names.push(grow_box(^b))` runs and silently loses the push (it prints `first`, not `first,boxed`).

The base rule therefore has a memory-safety hole, and a blanket rejection would refuse sound code.

The shipped rule is the precise one (`sema_ownership_call_access_invalidated` in `Checks.jet`):

- A nested argument's write still checks as a held read, so `write_line(^f, widen(^f))` stays `E0204`.
- It also conflicts with any reserved or held place of the call that steps through an index, range, fresh view or deref at or below the written place.
- `Tests/UI/Ownership/nested_write_rejects_stale_element_address.jet` pins it:
  - **Accepted:** `b.log.push(grow_box(^b))` and `items.push(Item{… grow_items(^items) …})`.
  - **Rejected (`E0204`):** `items[0].names.push(grow_items(^items))`, `names_of(items[0], grow_items(^items))`, `items[0].names.push(wrap(grow_items(^items)))` (a doubly nested write) and `b.items[0].names.push(grow_box(^b))`.

With this rule `jet check --keep-going Compiler` on Stage 1 exits 0 with no diagnostics.
