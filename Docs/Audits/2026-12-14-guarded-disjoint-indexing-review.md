# Design review: guarded disjoint indexing (card #6871, criterion c15)

Date: 2026-12-14. Type: pre-build design review (AGENTS.md, "Design review
before build"). Scope: card #6871, "Borrowed views over collections", criterion
c15 only. Status: findings and design. No code has been changed.

## 0. Evidence base and limits

- I reviewed the source at `dev` HEAD `743ace5c7a0` by reading it. Every claim
  about current behavior cites a file and line from that snapshot. Line numbers
  will drift.
- The installed `jet` is a0.0.47 (`b818104241`, 2026-12-06). It is older than
  that HEAD, and this review was read-only (no scratch files, no worktree
  writes), so **no probe program was run**. Every Jet program below is marked
  *authored, NOT RUN*. Section 13 lists the exact commands that turn each one
  into evidence on the batch compiler. Until those runs exist, "suspected"
  means suspected.
- The Tower facts come from `node Tools/Tower/tower.mjs card show 6871 --json`,
  run from the main checkout. c15 is open. It was added 2026-12-14 by an agent
  author, and no decision is attached to it.
- A fresh-context review re-checked every cited path, symbol and line against
  the same tree. Its findings are folded into this text: the equal-start rule
  and CX-17b (section 5), Index positions that continue the walk (7.5), the
  disequality sign rule and the pinned infeasible-facts answer (7.4), the
  slice-bounds argument (7.10) and the `core.predicate` locator (section 10).

## 1. The criterion and its authority

c15, verbatim:

> Guarded disjoint indexing: accept simultaneous mutable indexing
> (`transfer(^xs[i], ^xs[j])`) on the same root and base path when a dominating
> `i != j` or early-exit `if i == j { return }` guard over unmodified index
> bindings proves distinctness (keeping normal bounds checks; explicitly
> rejecting cross-offset `ViewMut` windows as a negative test); add `!=` to
> `core.predicate.prove` and extend to half-open range separation
> (`end1 <= start2`) + CFG fact joins gated on `jet perf`.

Neighboring criteria on the same card that c15 must not break:

- c3: illegal overlap is refused (D-ITER-BORROW1=A).
- c4: overlapping mutable windows never come from ordinary references
  (D-ITER-SLICEPRODUCERS1=A).
- c6: loans (`view_loan_` ui filter).
- c8: no `.view()` special case; `values[range]`, `&values[range]` and
  `~values[range]` keep their contracts.

Ratified decisions in play: D-MEMREF-EXCL1 (exclusive write access),
D-INDEX-COMPOUND1, D-LIST-DRAIN-API1, D-ITER-BORROW1 and
D-ITER-SLICEPRODUCERS1.

The spec already allows this direction:

- `Docs/Spec/spec.md:3000-3001` says ranges and indexes overlap "unless sema
  proves otherwise".
- `Docs/Spec/spec.md:2975-2977` says constant disjoint indexes and ranges split
  structurally and dynamic projections conservatively overlap.
- `Docs/Spec/spec.md:6101` says task groups treat distinct constant indexes as
  disjoint and dynamic places as overlapping.

So c15 adds proof power under a rule the spec already states. It needs no new
syntax. It does need spec text changes (section 10).

## 2. Verdict

**Build it, in the order Phase 0 → Phase 1 → Phase 2, with five changes to the
plan c15 implies:**

1. **Phase 0 comes first: an existing soundness hole (I1).**
   `sema_ownership_places_overlap` compares projections by position. It
   declares two places disjoint at the first position where they differ, even
   when the earlier positions were overlapping but *different* ranges, or
   ranges whose starts are unknown. Those ranges put the later index positions
   in different coordinate frames (section 5). Adding symbolic power on top of
   that comparator would widen the hole. The same-frame rule has to land
   first, with its regression tests.
2. **The check lives in sema ownership (I3), not in JetIR `OptRange`.** Facts
   are versioned bindings held in the ownership state. They are fed by
   then-arm, else-arm and early-exit guards, and queried only when two places
   with the same root and base would otherwise conflict.
3. **`core.predicate.prove` stays the single prover (I8), but it needs more
   than a `!=` case.** Today the prover can only use facts over one variable
   (`predicate_bounds`, `Core/Predicate/Predicate.jet:1627`), so `i < j` can
   never prove `i != j`. The prover needs a bounded closure over difference
   bounds (`x - y <= c`), with disequalities kept aside and used only by
   normalized matching. `linear_facts` and `linear_rule` must keep their
   current convex contract, because `jet prove` reads them
   (`Compiler/JetCLI/Source/CLI/ProveObligations.jet:319,509`).
4. **Phase 1 atoms are immutable bindings only.** With immutable atoms, "over
   unmodified index bindings" holds by construction and no invalidation is
   needed. Mutable atoms (Phase 2) need monotonic binding versions that are
   never rolled back, plus a loop write-set prescan. The existing `writes`
   counter cannot do this job (section 7.7).
5. **Three owner questions come before any Phase 1 or Phase 2 build commit**
   (section 12):
   - B1: guarded indexing is a second spelling of what `edit_disjoint` and
     `get_disjoint_write` already do (I8).
   - B3: what "gated on `jet perf`" means on an architectural card.
   - B4: `prove` and `decide` are public Core functions whose answers change.

   c15 has no attached decision, and it changes the behavior of a public Core
   function, so c15 is **not** a zero-ballot criterion. Any plan that schedules
   it as one is superseded by this review, which is the design of record. No
   c15 build commit lands before this review is in `Docs/Audits/`. Phase 0
   fixes an existing I1 hole, needs no ballot and lands first, against its own
   criterion (G1); Phase 1 and Phase 2 commits also wait for B1, B3 and B4.

## 3. Existing mechanism (what the code does today)

### 3.1 Places and overlap

All of the following is in `Compiler/JetSema/Source/Sema/Ownership/Checks.jet`.

- `SemaOwnershipProjection` (:176) has these variants:
  - `Field(name)`;
  - `Index(value: Int?)`;
  - `Range(start: Int?, end: Int?)`, where end is inclusive after the
    exclusive end is adjusted;
  - `Fresh`;
  - `Deref`.

  `SEMA_OWNERSHIP_PROJECTION_COUNT` (:188) pins the variant vocabulary.
- `SemaOwnershipPlace` (:190) is a root name, a `root_id: SymbolID`, string
  projections and `typed_projections`.
- `sema_ownership_const_index` (:1818) reads only Int literals, negation and
  parentheses. Every other index expression gives `None`.
- `sema_ownership_range_bounds` (:1847) handles two forms:
  - A `Range` node subtracts 1 from an exclusive end.
  - A `Slice` with no range node keeps the raw end. That is conservative,
    because it overstates the window.
- `sema_ownership_place_from_expr_inner` (:2018) turns an index whose operand
  is a range into a `Range` projection (:2076).
- `sema_ownership_places_from_expr_in_state` (:2134) maps the name of a view
  carrier back to its source place plus the suffix written after it.
- `sema_ownership_typed_projection_overlap` (:2178) treats `Index` vs `Index`
  as disjoint only when both values are known constants and they differ.
- `sema_ownership_places_overlap` (:2247) walks positions up to the shorter
  length and returns `false` at the first position that does not overlap.

### 3.2 Who asks the overlap question

- Call-argument aliasing. `SemaOwnershipCallAccess` and
  `sema_ownership_call_access_conflict` (:5155, :5168) implement two-phase
  reserved/retained borrows. `sema_ownership_activate_call_reservations` is at
  :5190. The checks run from :5366, :8742, :10038, :10097 and :10121, and from
  `Calls/Values.jet:527,546` for captures. The resulting diagnostic is E0204,
  `sema_ownership_diag_alias` (:3823).
- Live loans and windows. `sema_ownership_active_loan_conflict` (:4205) and
  the view-fact conflicts (:4309) report E0212. E0212 is also reported for a
  range window passed to a resizing list parameter (:5214).
- Nested argument writes. `sema_ownership_call_access_invalidated` (:10056)
  and `sema_ownership_place_addresses_element` (:10070) handle these. The
  comment at :10050-10055 confirms that call lowering computes element
  addresses up front. That fact matters for I2 (section 7.9).
- Task groups. `Ownership/TaskGroups.jet:932` uses the same
  `sema_ownership_places_overlap` for E1101 (:941).

### 3.3 Existing guard facts (Refinement)

- `SemaRefinementGuard{condition, within: span}` entries are pushed at:
  - `Expressions/Control.jet:4105` (if then-arm);
  - `Statements/Switches.jet:495,766` (switch arms);
  - `Contracts.jet:1299` (`#Pre` clauses).
- `Refinement.jet:283` (`sema_refinement_guards_at`) selects guards by
  **lexical span containment**. `Refinement.jet:539` collects the known guards,
  and `predicate.prove` is called at :363 and :381.
- There is no else-arm negation, no fact after an early exit and no
  invalidation. Only `#Pre` guards check that the parameters are immutable
  (`sema_refinement_pre_guard_valid`, :467).

### 3.4 Prover

All of the following is in `Core/Predicate/Predicate.jet`.

- `PredicateLinear` (:1288).
- `linear_facts` (:1302) skips `!=`. `linear_rule` (:1323) returns `None`
  unless every conjunct is linear.
- `prove` (:1409) works through the conjuncts in order:
  1. A syntactic match against a guard conjunct comes first.
  2. A conjunct over literals only is folded.
  3. A `!=` conjunct is `Unknown` (:1426).
- `decide` (:1587) uses interval arithmetic over `predicate_bounds` (:1627).
  `predicate_bounds` reads only facts with exactly one path. A `!=` goal never
  holds.
- `decide` has no rule for infeasible facts. It tests Holds before Fails
  (:1605-1622), so when the one-path facts give a low bound above the high
  bound, the answer depends on the goal. Under `x <= 0 ∧ x >= 5` it answers
  Holds for `x <= 3` and also Holds for `x > 3`.
- Exports are at `Compiler/Prelude/Core.rows:240-241`. `linear_facts` and
  `linear_rule` also feed the `jet prove` solver
  (`Compiler/JetCLI/Source/CLI/ProveObligations.jet:319,509`).

### 3.5 Optimizer prior art in the repo

`Compiler/JetIR/Source/OptRange.jet` does SSA interval ranges with narrowing at
dominating branches. `ir_range_implied`/`ir_range_implied_by` (:1625, :1649)
relate two roots through a dominator walk (`IR_RANGE_DEPTH: 64`).
`ir_range_implies` (:1771) derives `<=` and `!=` from `<`. It runs at O1/O2
only, so acceptance must **never** depend on it (I3, I9). It is useful as a
design reference for how cheap dominator-scoped facts can be.

### 3.6 Library alternative that already ships

These are in `Compiler/JetFoundation/Source/Collections.jet`:

- `split_write(Int)` (:496);
- `get_disjoint_write([Int])` (:497);
- `edit_disjoint([Int], fn(ViewMut, ViewMut))` (:498).

The law `CollectionLaw.Disjoint` (:356) covers them: an eager runtime proof, and
`Err` for overlapping or out-of-range selections. `List.swap(Int, Int)` (:481)
covers the most common two-element edit.

### 3.7 Index kinds

`Compiler/JetFoundation/Source/Facts/Checked.jet:263` defines `TIndexKind`:
`List`, `Range`, `FixedListProof`, `Map`, `Lane(name)`, `User(name)`,
`LayoutField(name)`, `Pool`, `Get` and `MapOr`.
`Compiler/JetSema/Source/Sema/Expressions/Places.jet:114` resolves the kind.

## 4. Strongest existing solutions

| System | What it does for `a[i]`/`a[j]` | Lesson for Jet |
|---|---|---|
| Rust borrow checker (NLL; Polonius) | Refuses `(&mut v[i], &mut v[j])` whatever the guard. `IndexMut` is an opaque call on the whole `v`. Polonius changes how loans flow, not index reasoning. The library offers `split_at_mut`, `swap` and `get_disjoint_mut` (std, stabilized 2025), which check at runtime. | The industry default is "refuse, offer a checked library split". Jet already has that (3.6). c15 goes beyond Rust, so it carries the burden of proof. |
| Swift exclusivity (SE-0176, "Enforce Exclusive Access to Memory") | An array element access through a subscript is an access to the whole array. Static enforcement covers local variables and stored properties; `swapAt` is the escape. | Same default as Rust. Neither language trusts path facts for aliasing. |
| SPARK / GNATprove (SPARK RM 6.4.2 anti-aliasing) | As I read the legality rule, indexed components with non-static indexes are potentially overlapping. Proof does not lift the legality rule. | A verification-grade language still refuses this statically. That is evidence the conservative rule is not a defect. |
| Viper / VerCors (quantified permissions) and Dafny (`modifies` frames) | `acc(a[i]) && acc(a[j])` needs an SMT proof of `i != j`. Frames are discharged by the solver from path conditions. | This is the closest analog: separating permissions proven from path facts. It works because facts are SSA-versioned and the solver is complete for linear integer arithmetic. Jet gets a cheap, incomplete but sound version of this by bounding the fragment. |
| Liquid Haskell / refinement types | Path-sensitive facts from guards (`if i /= j`) refine types inside the branch. | Guard facts belong to binding versions, not names. Shadowing and mutation are the classic holes. |
| Difference-bound matrices (Miné, PADO 2001) and octagons (Miné, HOSC 2006) | Conjunctions of `x - y <= c` are closed by shortest paths; a negative cycle means infeasible. Octagons add `±x ± y <= c`. | This is exactly the fragment c15 needs: `i < j ⇒ i - j <= -1`, and `end1 <= start2` with unit coefficients. Closure is O(n³) in the atoms of one query, which stay tiny. |
| ABCD (Bodík, Gupta, Sarkar, PLDI 2000) | Demand-driven inequality graph over e-SSA. π-nodes give each branch arm its own version of a variable. | Two lessons: answer on demand, only when a conflict is found; and version-on-branch is the standard way to keep facts sound under mutation. |
| Array dependence tests: GCD and Banerjee (Banerjee 1988; Wolfe), the Omega test (Pugh, 1991) | Decide whether affine accesses `a[f(i)]` and `a[g(j)]` can coincide. | Phase 2 range separation is a one-dimensional affine interval test. No loop-nest machinery is needed, because Jet asks about two places at one program point. |

Conclusion from the prior art: shipped languages refuse the pattern.
Verification systems accept it with versioned path facts and a decision
procedure. Jet can accept it soundly only if facts are versioned (or atoms are
immutable) and the decision fragment is exact for unbounded integers. Jet's
`Int` is arbitrary precision (OptRange discusses inline and big Int
representations), so integer arithmetic in the prover never wraps. For sized
integer atoms, only bare atoms are allowed (7.2).

## 5. Phase 0: the existing cross-offset hole (I1)

`sema_ownership_places_overlap` (:2247) compares position k without checking
that positions 0..k-1 put both places in the same coordinate frame. Two ranges
that overlap but start at different offsets do not share a frame, and neither
do two ranges whose starts are unknown.

```jet
// authored, NOT RUN
transfer: fn(from: ^Int, to: ^Int) {
    to += from
    from = 0
}

main: fn() {
    ^xs: [10, 20, 30, 40, 50, 60]
    transfer(^xs[0..<4][2], ^xs[2..<6][0])   // both are xs[2]
}
```

Here is what the code does with that call:

- The places are `xs.[Range(0,3), Index(2)]` and `xs.[Range(2,5), Index(0)]`.
- Position 0: the two ranges overlap, so the walk continues.
- Position 1: `Index(2)` vs `Index(0)` are both constant and they differ, so the
  function returns "disjoint".

Both arguments name `xs[2]`, so the call writes through two aliases. If the
element type is not Copy, a read-and-write pair such as `f(recs[0..<4][2],
^recs[2..<6][0])` gives a live shared borrow next to a live write borrow of the
same element. That is a safety violation, not just a lost update.

The view-carrier path (:2134) builds the same shape of place from a named
window plus a suffix. The same comparator serves task groups (E1101), so the
hole reaches concurrent children too.

The same hole is open with no constants at all (CX-17b):

```jet
// authored, NOT RUN
pair: fn(xs: ^[Int], i: Int, j: Int, k: Int, m: Int) {
    transfer(^xs[i..<j][0], ^xs[k..<m][1])   // i = 1, k = 0: both are xs[1]
}
```

- The places are `xs.[Range(None,None), Index(0)]` and
  `xs.[Range(None,None), Index(1)]`.
- Position 0: `sema_ownership_typed_projection_overlap` reports overlap for two
  unknown ranges, so the walk continues (Checks.jet:2247-2260).
- Position 1: `Index(0)` vs `Index(1)` differ, so the function returns
  "disjoint".

The existing equality helper `sema_ownership_typed_projection_exact`
(Checks.jet:2222-2245) compares the `Int?` starts and ends with `==`, so it
treats two unknown starts (`None == None`) as equal. A rule worded as "walk
while the projections are exactly equal" and implemented with that helper
keeps CX-17b open. The rule is therefore stated without it.

**Fix (same-frame rule, normative).** The walk visits positions in order, and
each position either continues the walk or decides the pair:

1. **`Range` vs `Range`.** The walk continues only when both range starts are
   known and equal: equal constants, or (from Phase 1 on) the identical
   immutable-atom term handle. An unknown start never equals another unknown
   start. The ends may differ, because the frame offset is the start alone.
   Any other `Range`/`Range` pair decides here: disjoint when the two ranges
   are proven separate, and otherwise:
   - (Phase 0) **overlap**; or
   - (Phase 2) rebased into absolute coordinates: the index inside a range
     window becomes `range.start + index`, and a sub-range shifts by the same
     amount. The comparison then happens in the base frame.
2. **`Range` vs `Index`** decides: disjoint when separated, otherwise overlap.
   A later position is never compared.
3. **`Index` vs `Index`.** A "disjoint" verdict decides the pair. Any other
   verdict **continues** the walk, because an element is its own storage and a
   new frame. If the two indexes differ, the elements differ; if they are
   equal, the next position is compared inside one element. So
   `^grid[r][0]` vs `^grid[s][1]`, with `r` and `s` unknown, stays disjoint as
   it is today (CX-20). The equal-start condition of rule 1 applies to `Range`
   positions only.
4. `Field`, `Deref` and `Fresh` keep today's rules.
5. Exhausting the shorter place means overlap (the prefix rule).

This status is suspected from code reading; its regression tests must be run
first (UI `disjoint_index_frame_constant_cross_offset_e0204` for CX-17,
`disjoint_index_frame_unknown_start_e0204` for CX-17b, and
`disjoint_index_row_then_column_accept` for CX-20). The fix needs a criterion
on the owning card. The orchestrator or owner files it; the implementation does
not write to Tower.

## 6. Attacked claims

Each claim is stated, then attacked, then resolved.

1. **"A dominating `i != j` is enough."**
   - Attack: a name is not a value. `i` could be reassigned, shadowed, written
     by a `^i` argument, changed by a closure with `fn(^i)` capture, or be a
     loop item from an earlier pass.
   - Resolution: facts are keyed by `(SymbolID, version)` and never by name.
     Phase 1 admits only immutable atoms. See CX-3 to CX-8.
2. **"Unmodified index bindings" can be checked with the existing `writes`
   counters** (`SemaOwnershipBindingFact.writes`, `key_facts[slot].writes`,
   Checks.jet:1318, :1633).
   - Attack: these counters are rolled back on forks and recounted at joins.
     They answer "is it written on this path so far", not "is this the same
     value as at the guard". A write in a loop body after the use is invisible
     on the first pass.
   - Resolution: use a separate monotonic version that is never rolled back
     (Phase 2), or immutable atoms (Phase 1).
3. **"Add `!=` to `prove` and we're done."**
   - Attack: `prove` has two gaps.
     - `decide` ignores facts over two variables, so the c15 examples `i < j`
       (and `end1 <= start2`) cannot prove anything.
     - A `!=` fact is not convex. Putting it into `linear_facts` would change
       what `jet prove` receives.
   - Resolution: add difference-bound closure inside `decide`, and handle
     disequalities inside `prove` only, by normalized matching. Leave
     `linear_facts`/`linear_rule` unchanged (7.4).
4. **"Sema can use OptRange's facts."**
   - Attack: OptRange runs only at O1/O2. A program accepted at O2 and refused
     at O0 breaks I9, and codegen deciding acceptance breaks I3.
   - Resolution: sema owns the facts. OptRange stays optimizer-only and may
     later share the solver, never the verdict.
5. **"Same root and base path" is easy to decide.**
   - Attack: the hole in section 5 shows that overlapping range prefixes break
     positional comparison. View carriers hide offsets.
   - Resolution: the same-frame rule (Phase 0), then affine rebasing
     (Phase 2). Cross-offset `ViewMut` windows stay refused in Phase 1
     (CX-10).
6. **"Any `xs[i]` index is position-injective."**
   - Attack: a `User(name)` index may map `i` and `j` to one slot (a ring
     buffer computing `i % n`). A `MapOr` index may insert, and an insert can
     rehash and move a live first borrow. `Lane`, `Pool`, `Get` and
     `LayoutField` have their own storage rules.
   - Resolution: symbolic disjointness only for `List`, `FixedListProof` and
     `Range` kinds over `[T]`, `[T#N]`, `View<T>` and `ViewMut<T>`. Everything
     else keeps today's verdict. Whether today's constant rule is sound for
     `User` writable places is a verification item (G6).
7. **"Facts on immutable atoms never go stale."**
   - Attack: a loan can outlive the pass in which its atom was bound. Example:
     a task-group child holding `^xs[i]` from pass 1, compared in pass 2
     against `xs[j]` under a fact about pass 2's `i`. The value is the same
     `SymbolID`, but it belongs to a different pass.
   - Resolution: when the scope that binds an atom ends, every surviving
     loan, view fact and task borrow has its symbolic terms over that atom
     stripped to "unknown". The stripping happens in or next to
     `sema_ownership_leave_scope` (Checks.jet:1386). Phase 1 also keeps task
     groups on constant-only comparison (CX-12).
8. **"Resizing `xs` between the guard and the use breaks disjointness."**
   - Attack: no, it does not. Index distinctness is a fact about integers, not
     about storage. What a resize breaks is *live loans*, and those are already
     refused: the whole-root write `xs` is a prefix of every `xs[...]` place
     (limit-0 prefix rule in `places_overlap`), giving E0212 or E0204.
   - Resolution: bounds checks stay. Tests must pin that a resize while a
     symbolic-index loan is live still errors (CX-9).
9. **"This is not a new mechanism."**
   - Attack: it is a second spelling of "borrow two elements mutably". The
     first spelling is `edit_disjoint` or `get_disjoint_write`.
   - Resolution: the guarded form needs no runtime check and no callback, and
     spec.md:3000 already foresees "unless sema proves otherwise". Still, I8
     says a new user-facing concept must collapse an existing one or prove that
     library code cannot express it. Library code *can* express it, at runtime
     cost. This is an owner gate (B1), not something to decide during the
     build.
10. **"Early exit is just else-negation."**
    - Attack: it needs proof that the then-arm cannot fall through. That
      takes `return`, `break`, `skip`, `panic` or a `Never`-typed call, and
      not merely `maybe_return()`.
    - Resolution: reuse `sema_stmt_block_has_no_fallthrough`
      (`Statements.jet:181`), which already exists. Never add a second
      divergence analysis.
11. **"Integer tightening `x < c ⇒ x <= c - 1` is always sound."**
    - Attack: only for integers. Prover paths carry no type, and a Float field
      compared with an Int literal (`.ratio < 1`) is accepted today as a linear
      fact. `predicate_bounds` tightens it to `ratio <= 0`, which is false for
      0.5.
    - Resolution: the disjointness caller passes integer atoms only. The
      Refinement path may have a latent soundness gap here (suspected, NOT RUN;
      gap G7).
12. **"The CFG fact join is cheap."**
    - Attack: joins at every `if` merge and loop head touch every function, so
      they cost cold-compile throughput (30M LOC/s target).
    - Resolution: Phase 1 has no joins. Facts are scoped to the arm or to the
      rest of the block after an early exit, and the fork rollback drops them.
      Joins are Phase 2 and must be measured (section 11, B3).

## 7. Design

### 7.1 One mechanism, three parts

1. **Index facts (`SemaIndexFacts`).** This is a stack held in
   `SemaOwnershipState`. It is forked and rolled back with the state, as the
   loans and view facts already are (`sema_ownership_fork`,
   `sema_ownership_fork_rollback`, Checks.jet:10760, :10843). Each entry has:
   - normalized linear facts over atoms;
   - the scope depth that owns the entry;
   - the atoms it reads.

   Three parts of this live in `Checks.jet`, not in the new fact file: the
   `SemaIndexFacts` field of `SemaOwnershipState`, its fork and rollback
   (:10760, :10843), and the pop at scope exit (`sema_ownership_leave_scope`,
   :1386). The fact sources in `Expressions/Control.jet` only push (7.3).
2. **Symbolic projection terms.** `SemaOwnershipProjection.Index` gains a
   `term: Int` handle (-1 means none) into a per-function term table. Range
   gains start and end handles. Using handles, not inline structs, keeps
   `sema_ownership_place_snapshot` cheap, which matters for cold compile. The
   variant count is unchanged, so `SEMA_OWNERSHIP_PROJECTION_COUNT` stays
   valid.
3. **One overlap oracle.** The oracle is
   `sema_ownership_places_overlap(left, right, facts: SemaIndexFactView)`, and
   every caller must pass a view:
   - Callers that have the state (call accesses, loans, view facts) pass the
     live view.
   - `TaskGroups.jet:932` passes an empty view in Phase 1.
   - An empty view gives exactly today's verdicts, after the Phase 0 fix.

   Making the parameter mandatory forces every call site to choose. There is
   no default argument that silently drops facts.

### 7.2 Atoms and terms

**Phase 1 atoms** are always keyed by `SymbolID`:

- immutable locals (declared without `^`);
- read parameters (no `^` convention);
- `loop x in …` items;
- integer literals.

**Excluded from Phase 1:**

- module globals, because a callee can write them (CX-6);
- fields;
- `^` bindings;
- captured names inside lambdas, which Phase 1 sees as opaque.

**Terms:**

- For `Int` atoms, a term is `atom`, `literal` or `atom ± literal`. Phase 2
  widens this to `Σ cᵢ·atomᵢ + k`, with a cap on the number of atoms per term.
- Sized integer atoms (`U8`, `I32` and so on) may appear only as bare atoms or
  literals, never inside arithmetic. That way, wrap-or-stop semantics never
  enter the proof.
- Any call, field read, index read or non-integer expression in an index
  position gives no term. That is today's behavior (`None`).

**Free wins with no guard:**

- Identical terms always overlap.
- Terms whose difference is a nonzero constant are always disjoint:
  `^xs[i], ^xs[i + 1]` for `Int i`.

Both are decided before the prover is called.

**Encoding for the prover.** Atoms become `PredicateNode` paths whose text is a
symbol key such as `$#<symbol>@<version>`. These paths are built directly and
never parsed with `lift`, so they cannot collide with a user name. The goal is
`.l != .r` with `PredicateBinding{field: "l", value: term₁}` and
`PredicateBinding{field: "r", value: term₂}`. That is the binding shape
Refinement already uses (`Refinement.jet:363`), and it needs no change to
`prove`'s signature.

### 7.3 Fact sources (Phase 1)

Conditions are split into facts by these rules:

- An `&&` contributes each conjunct.
- A `!` flips one comparison: `!(a < b)` becomes `a >= b`, and `!(a == b)`
  becomes `a != b`.
- An `||` contributes nothing to the then-arm.
- Else-arm and early-exit negation use De Morgan, so the negation of `a || b`
  is `!a && !b`.
- Each comparison counts only when both sides are terms over atoms with integer
  operands.

| Source | Fact | Scope |
|---|---|---|
| `if c { A }` | facts of `c` | arm A. Pushed in `Expressions/Control.jet` next to the Refinement guard push (:4105), inside the state fork taken at :4095, so the fork rollback drops them. |
| `if c { A } else { B }` | facts of `!c` | arm B |
| `if c { A }` where A cannot fall through (`Statements.jet:181`, tested at `Control.jet:4151`) | facts of `!c` | the rest of the enclosing block. Pushed at the no-fallthrough test; popped by the ownership scope exit (`sema_ownership_leave_scope`, Checks.jet:1386), because the push site has no hook at the end of the block. |
| the same with `skip`/`break` inside a loop body | facts of `!c` | the rest of that pass's body |
| `#Pre(c)` on read parameters (`Contracts.jet:1299`) | facts of `c` | the function body. Optional; params are immutable. |
| switch guards (`Statements/Switches.jet:495,766`) | facts of the guard | that arm. Phase 2, if it is cheap. |

### 7.4 Prover extension (`Core/Predicate/Predicate.jet`)

The public signatures stay as they are. `prove` and `decide` become strictly
more precise, and every new answer must be sound.

1. **Disequality goals.** A goal conjunct `L != R` becomes `t != k`, where `t`
   is the linear part of `L - R` and `k` its constant.
   - It is **Holds** when any of these is true:
     - (a) a guard disequality `t' != k'` has the same normalized form:
       `(t' = t ∧ k' = k) ∨ (t' = −t ∧ k' = −k)`, so `i != j` matches
       `j != i`. Mixed signs never match: `i - j != 1` does not give
       `i - j != -1`;
     - (b) `decide(facts, t <= k - 1)` is Holds;
     - (c) `decide(facts, t >= k + 1)` is Holds.
   - It is **Fails** when `decide(facts, t == k)` is Holds. Holds is tested
     first, so infeasible facts (4) give Holds, never Fails.
   - Otherwise it is **Unknown**.
2. **Disequality guards** are collected inside `prove` into a private list.
   They never go into `linear_facts`. There is one tightening rule: if
   closure gives `t <= k` and a disequality `t != k` exists, `t <= k - 1` is
   added. The mirror case works the same way. Then the closure runs again. The
   rule applies once per disequality.
3. **Negated guard conjuncts** (`.Not` over a Compare) become the flipped
   comparison inside `prove`. Refinement gets this benefit as well.
4. **Difference-bound closure in `decide`.**
   - Facts with two paths and coefficients `+1`/`-1` become edges `x - y <= c`.
   - Facts with one path become edges to a zero node (`x - 0 <= c`).
   - Equalities give two edges.
   - Floyd–Warshall then runs over only the atoms that are connected to the
     goal.
   - A negative cycle means the facts are infeasible, so the code under them
     is unreachable. The answer is pinned, not inherited: on infeasible facts
     `decide` answers **Holds** for every goal, and `prove` answers **Holds**
     for every goal conjunct, `t != k` included, and never Fails. Treating
     unreachable code as disjoint is sound. The one-path interval check (a
     low bound above the high bound) gives the same pinned answer, so the
     result does not depend on which check finds the infeasibility. This
     replaces today's goal-dependent answer (3.4) and is part of B4.
   - Facts with more than two paths are used through *same-form matching*:
     when a fact has the same paths and coefficients as the goal, scaled by a
     positive factor, only the constants are compared.
   - Caps: at most 16 atoms per query (beyond that, fall back to today's
     interval path), and the existing `PREDICATE_FOLD_LIMIT` style for
     constants.
5. **Integer-only tightening.** Strict-to-non-strict conversion assumes
   integers. The doc comment on `prove` must say that paths are integers and
   that callers must not pass Float paths (G7).
6. **`#Test` blocks** must cover:
   - `i < j ⊢ i != j`;
   - `j < i ⊢ i != j`;
   - `i != j ⊢ j != i`;
   - `i <= j ∧ i != j ⊢ i < j`;
   - `i + 4 <= j ⊢ i + 4 <= j` (same form);
   - `i < k ∧ k < j ⊢ i < j` (transitivity);
   - `i == j ⊢ i != j` is Fails;
   - `i <= j ⊬ i != j`;
   - `i != j ∧ j != k ⊬ i != k`;
   - an `||` guard gives nothing;
   - a negative cycle: `i < j ∧ j < i ⊢ i != j` is Holds, and
     `i < j ∧ j < i ⊢ i == j` is Holds, never Fails;
   - a one-path infeasible interval (`i <= 0 ∧ i >= 5`) gives the same
     pinned Holds;
   - the 16-atom cap falling back.

### 7.5 Overlap oracle, step by step

For two places on the same `root_id`, walk the positions in order. Each
position either **continues** the walk or **decides** the pair. This is the
same-frame rule of section 5, extended with terms:

1. `Field`: equal names continue; different names decide disjoint (today's
   rule). `Deref` and `Fresh` follow today's rules.
2. Index vs Index on an eligible base kind (7.6):
   1. If both values are constant, compare them (today's rule).
   2. Otherwise, if the term difference is a nonzero constant, they are
      disjoint.
   3. Otherwise, if the terms are identical, they are the same element.
   4. Otherwise call the prover on `t₁ != t₂` with the live facts. They are
      disjoint only on Holds.

   A disjoint verdict decides the pair. Any other verdict continues the walk,
   because the element is a new frame (section 5, rule 3). On a base kind that
   is not eligible, Index vs Index keeps today's verdict, and a non-disjoint
   verdict also continues.
3. Range vs Range: the walk continues only when both starts are known and
   equal (equal constants, or the identical immutable-atom term handle). An
   unknown start never equals another unknown start, and
   `sema_ownership_typed_projection_exact` is not this test, because it treats
   `None == None` as equal (CX-17b). The ends may differ. Any other pair
   decides: in Phase 1, disjoint only if both are constants that are
   separated (today's rule), otherwise overlap. A later position must not be
   compared.
4. Range vs Index decides: in Phase 1, disjoint only if both are constants
   that are separated, otherwise overlap.
5. Anything else decides overlap.
6. Exhausting the shorter place means overlap (the prefix rule).

The prover runs only when the cheap structural answer would be "overlap" and
both indexes have terms. Every program without such a pair pays nothing.

### 7.6 Base-kind gating

Ownership places are built from AST nodes. The implementation needs the
resolved index kind or the base type at the place:

- Use `Places.jet:114` (`sema_expression_index_kind`) if it is available at
  that point.
- Otherwise, look up the base binding's type through the scope table.

An unresolved kind gives no term, which is conservative.

### 7.7 Invalidation

| Event | Phase 1 | Phase 2 |
|---|---|---|
| Write to an atom (`=`, compound assignment, a `^i` argument, a `fn(^i)` captured write, a `loop ^i` counter) | impossible: atoms are immutable | the binding's monotonic version increases and is never rolled back. Facts and terms name `(SymbolID, version)`, so old facts stop matching. |
| Loop back-edge | facts never cross passes. Each pass of the body pushes its own facts, and the rollback removes them. | at loop entry, a prescan of the body's write set drops every fact whose atoms the body writes (CX-5) |
| An atom's scope ends | loans, view facts and task borrows that survive lose terms over that atom (claim 7) | same |
| A resize, replacement or move of the collection (`xs.push`, `xs = ys`) | unchanged: whole-root prefix conflict with live loans (E0212/E0204) | same |
| Writes to a *different* element (`^xs[j]` while a loan on `xs[i]` is live, under `i != j`) | accepted. This is the feature. | same |
| A nested call that resizes during argument evaluation (`sema_ownership_call_access_invalidated`) | unchanged; it still uses the prefix rule | same |

### 7.8 Diagnostics (I4)

- No new codes. E0204 and E0212 keep their meaning: two places that may be one
  place.
- When both conflicting places share root and base and differ only in
  symbolic indexes, the fix text names both remedies (wording to be settled in
  UI review): write `if i != j { … }` before the call, or use
  `xs.edit_disjoint([i, j], …)`.

  This is a text change under an existing code, so every affected snapshot is
  regenerated and reviewed. The current fix text is "pass `{place}` only once,
  or copy first …" (Checks.jet:3825-3826).
- When the prover returns **Fails** (for example, inside `if i == j { … }`),
  the why text may say the two indexes are equal here. This is the same code
  and the same meaning.
- Any new note text is added to the snapshot of every UI test it changes.
  `Tests/Guards/diagnostics_coverage.jet` must stay green.

### 7.9 Lowering and tiers (I2, I9)

Call lowering already takes element addresses when arguments are evaluated
(comment at Checks.jet:10050-10055). Write arguments for variables go through
frame cells read back after the call (`IRWriteBack`,
`Compiler/JetIR/Source/Build.jet:63-74`, `ir_write_backs` :4607).

Two element addresses into one list, with no resize between them, are valid
storage on every backend. Each address computation keeps its bounds check. If
some tier lowers element write arguments as copy-in/copy-out, proven
distinctness also makes the write-back order unobservable. So accepted
programs have one meaning across O0, O1, O2 and web, and the acceptance
decision is made once, in sema.

The change must still prove I2 with the golden example on every tier. A
backend rejection of one of these programs is an ICE (exit 101), never a user
error.

### 7.10 Phase 2

- **Range separation.** Half-open ranges `[s₁, e₁)` and `[s₂, e₂)` are
  disjoint when any of these holds:
  - prove(`e₁ <= s₂`);
  - prove(`e₂ <= s₁`);
  - prove(`e₁ <= s₁`) (the first range is empty);
  - prove(`e₂ <= s₂`) (the second range is empty).

  An inclusive `a..b` becomes `[a, b + 1)`. An index `t` and a range
  `[s, e)` are disjoint when prove(`t < s`) or prove(`t >= e`) holds.

  A backward range needs no assumption about runtime behavior. `..<` is empty
  when the start is not less than the end
  (`Compiler/JetFoundation/Data/Syntax/MathLayout.jet:367-370`), ranges are
  valid slice bounds (`Docs/Spec/spec.md:646-648`), and a slice past the
  list's end stops (`Docs/Spec/spec.md:4915`, the `slice_range`
  defined-behavior case). Those lines do not pin whether a backward *slice*
  stops at its bounds check or yields an empty window, and the argument holds
  either way: a stop comes before any window exists, and an empty window
  covers no element (an index into it stops at its own bounds check). Neither
  can alias, so the two empty-range disjuncts above are sound under both
  behaviors.
- **Affine rebasing through windows.** Given `w: xs[s..<e].in_place()`, then
  `w[k]` is `xs[s + k]`, and `w[a..<b]` is `xs[s + a ..< s + b]`. This also
  fixes the constant hole of section 5 by computing, not by refusing. A start
  with no term cannot be rebased, so CX-17b stays overlap.
  Cross-offset `ViewMut` windows stay refused unless the rebased terms are
  proven separate (CX-10, CX-11).
- **Affine let facts.** An immutable `next: i + 1` adds the equality
  `next - i == 1`.
- **Mutable atoms** use versions and a loop write-set prescan (7.7).
- **CFG fact joins.** At an `if` merge, keep the facts that hold on every
  predecessor that falls through. This is a meet: syntactic intersection of
  the normalized facts, not a disjunction. At a loop head, keep entry facts
  whose atoms the body never writes. Joins are measured before they land
  (section 11).
- **Task groups** (E1101) pass the live fact view only after B2 and the spec
  6101 cutover.

## 8. Counterexamples (each one is a required test)

All programs below are authored and NOT RUN. The verdict is what the design
requires.

| # | Program shape | Required verdict | Rule |
|---|---|---|---|
| CX-1 | `transfer(^xs[i], ^xs[j])` with no guard | E0204 | no facts |
| CX-2 | `if i == j { transfer(^xs[i], ^xs[j]) }` | E0204. The prover says Fails; the why text may say so. | 7.4(1) |
| CX-3 | `^i: a` / `if i != j { i = j; transfer(^xs[i], ^xs[j]) }` | E0204 | Phase 1: `^i` is not an atom. Phase 2: the version changed. |
| CX-4 | `if i != j { bump(^i); transfer(^xs[i], ^xs[j]) }` | E0204 | same as CX-3 |
| CX-5 | `^i: a` / `if i == j { return }` / `loop { transfer(^xs[i], ^xs[j]); i = j }` | E0204 (aliases on pass 2) | Phase 1: not an atom. Phase 2: loop prescan. |
| CX-6 | global `g`; `if g != j { set_g_to(j); transfer(^xs[g], ^xs[j]) }` | E0204 | globals are not atoms |
| CX-7 | `if i != j { i: j` (in a nested scope, where shadowing is allowed; spec.md:480 forbids only same-scope shadowing) `transfer(^xs[i], ^xs[j]) }` | E0204 | the inner `i` is a different `SymbolID` with no facts |
| CX-8 | `^i` written by a lambda with `fn(^i)` capture between the guard and the use | E0204 | Phase 1: not an atom. Phase 2: the call writes the version. |
| CX-9 | `if i != j { a: xs[i].in_place(); xs.push(0); … a … }` | E0212 | the whole-root prefix conflict stays |
| CX-10 | `w: xs[1..<4].in_place()` / `if i != j { transfer(^w[i], ^xs[j]) }` | E0204 or E0212 (`i = 0, j = 1` aliases) | different frames. Phase 2 rebases to `1 + i` vs `j`, which is unprovable. |
| CX-11 | `if i != j { a: xs[i..<i+4].in_place(); b: xs[j..<j+4].in_place() }` | E0212 | Phase 1 ranges are constant only. Phase 2 cannot prove separation. |
| CX-12 | a task group spawning children over `^xs[i]` in `loop i in …` | E1101 (as today) | Phase 1 passes an empty view to task groups, and scope-exit stripping applies |
| CX-13 | `if i != j || flag { transfer(^xs[i], ^xs[j]) }` | E0204 | `||` contributes nothing |
| CX-14 | `if i != j { } else { transfer(^xs[i], ^xs[j]) }` | E0204 | the else arm gets `i == j` (Fails) |
| CX-15 | `ring: Ring{…}` with a user index; `if i != j { transfer(^ring[i], ^ring[j]) }` | the same verdict as today, never newly accepted | base-kind gating |
| CX-16 | a map `m[i] ?? d`-style `MapOr` write; `if i != j { … ^m[i] … ^m[j] }` | not newly accepted | base-kind gating |
| CX-17 | `transfer(^xs[0..<4][2], ^xs[2..<6][0])` | E0204 (currently accepted, suspected) | Phase 0 same-frame rule |
| CX-17b | `transfer(^xs[i..<j][0], ^xs[k..<m][1])` with all four bounds unknown (`i = 1, k = 0` gives `xs[1]` twice) | E0204, and E1101 in the task-group variant (currently accepted, suspected) | Phase 0: an unknown range start never equals another (section 5, rule 1) |
| CX-18 | `u: U8`, `v: U8`; `if u != v + 1 { transfer(^xs[u], ^xs[v + 1]) }` | E0204 (no arithmetic on sized atoms) | 7.2 |
| CX-19 | `if maybe_return(i, j) { }` (a then-arm that may fall through) followed by the use | E0204 | no-fallthrough analysis |
| CX-20 | `^grid[r][0]` vs `^grid[s][1]`, with `r` and `s` unknown and no guard | accepted, as today | an Index position whose verdict is not disjoint continues the walk (7.5) |
| CX-21 | `if i < j && j < i { transfer(^xs[i], ^xs[j]) }` | accepted (unreachable) | infeasible facts are Holds (7.4(4)) |

## 9. Test plan

### 9.1 Ownership UI tests

Location: `Tests/UI/Ownership/`, with each `.jet` paired with a `.stderr`.
Filters: `disjoint_index_` and `disjoint_index_frame_`.

Accept cases (empty-diagnostic snapshot):

- `disjoint_index_guard_ne_accept`
- `disjoint_index_guard_lt_accept`
- `disjoint_index_guard_gt_accept`
- `disjoint_index_early_return_accept`
- `disjoint_index_early_skip_in_loop_accept`
- `disjoint_index_loop_items_accept` (`loop i in …` / `loop j in …` with
  `if i != j`)
- `disjoint_index_offset_constant_accept` (`^xs[i], ^xs[i + 1]`)
- `disjoint_index_fixed_list_accept` (`[T#N]`)
- `disjoint_index_view_mut_same_carrier_accept` (`^w[i], ^w[j]` through one
  window)
- `disjoint_index_live_loan_accept` (a loan on `xs[i]` while writing `xs[j]`)
- `disjoint_index_pre_accept` (if the `#Pre` source lands)
- `disjoint_index_row_then_column_accept` (CX-20, Phase 0; must stay
  accepted)
- `disjoint_index_infeasible_guard_accept` (CX-21)

Reject cases (each refuse case also follows the code-suffix convention, for
example `_e0204`):

- `disjoint_index_no_guard_e0204` (CX-1)
- `disjoint_index_guard_eq_e0204` (CX-2)
- `disjoint_index_guard_mutable_write_e0204` (CX-3, CX-4)
- `disjoint_index_loop_backedge_write_e0204` (CX-5)
- `disjoint_index_global_e0204` (CX-6)
- `disjoint_index_shadowed_e0204` (CX-7)
- `disjoint_index_closure_write_e0204` (CX-8)
- `disjoint_index_resize_live_loan_e0212` (CX-9)
- `disjoint_index_cross_offset_view_mut_e0204` (CX-10, the negative test c15
  names)
- `disjoint_index_range_windows_e0212` (CX-11)
- `disjoint_index_taskgroup_e1101` (CX-12)
- `disjoint_index_or_guard_e0204` (CX-13)
- `disjoint_index_else_arm_e0204` (CX-14)
- `disjoint_index_user_index_kind` (CX-15; pin today's verdict)
- `disjoint_index_map_or` (CX-16)
- `disjoint_index_frame_constant_cross_offset_e0204` (CX-17, Phase 0)
- `disjoint_index_frame_unknown_start_e0204` (CX-17b, Phase 0)
- `disjoint_index_sized_arith_e0204` (CX-18)
- `disjoint_index_maybe_diverges_e0204` (CX-19)

Phase 2 adds:

- `disjoint_range_separated_accept` (`xs[a..<b]`, `xs[c..<d]` under `b <= c`)
- `disjoint_range_empty_accept`
- `disjoint_range_index_accept`
- `disjoint_range_rebased_window_accept`
- `disjoint_index_join_accept` (the same fact on both arms)
- `disjoint_index_join_one_arm_e0204`

The existing ui filters `view_loan_` and the c3, c4 and c8 tests must stay
green.

### 9.2 Prover tests

`#Test` blocks in `Core/Predicate/Predicate.jet`, listed in 7.4(6). They run
under `jet test Compiler --profile core` (O0, O1 and O2).

### 9.3 Golden example (I5)

`Examples/Collections/GuardedDisjointIndexing.jet` with its `.out`. It shows a
guarded `transfer(^xs[i], ^xs[j])`, the early-exit form and an in-loop pair
swap, and prints the resulting list.

A separate `Tests/Run` case keeps the bounds-check stop for an out-of-range `j`
under `i != j`, with expected stderr on each tier. The two tests prove that
the feature changes acceptance, not bounds checks. Both must have one meaning
on O0, O1, O2 and web.

## 10. Binding cutover list (docs, same change as the behavior)

- `Docs/Spec/spec.md:2975-2977` currently says "dynamic projections
  conservatively overlap". Rewrite it to say they overlap unless a guard over
  immutable integer bindings proves separation. State the eligible base kinds
  and the same-frame rule.
- `Docs/Spec/spec.md:3000-3001`: name the proof sources (then-arm, else-arm,
  early exit, `#Pre`) and say that `||` gives nothing.
- `Docs/Spec/spec.md:6101,6114`, task groups: unchanged in Phase 1. State
  explicitly that the fact-based rule does not apply there yet. Rewrite only
  if B2 passes.
- `Docs/Spec/Reference/core-library.md:683` (the `core.predicate` entry) and
  the `core.predicate` section at :3224-3240 (`prove` at :3237, `decide` at
  :3238): describe `prove`/`decide` disequality and difference-bound
  behavior, the pinned Holds on infeasible facts, and state that paths are
  integers.
- `Docs/Spec/Reference/core-library.md:90`, the task-group sentence
  ("borrow disjoint fields/indices for writing (`E1101` on overlap)"): no
  edit in Phase 1. The new rule must stay true to it, and it is rewritten only
  with the spec 6101 cutover if B2 passes.
- `Docs/Spec/Reference/core-library.md:132,268-270`: one sentence relating
  `edit_disjoint`/`get_disjoint_write` to the guarded form. The text depends
  on B1.
- No retired form exists, so `Tests/Guards/greenfield.jet` gains no row.

## 11. Performance plan

- Phase 1 adds no work unless a same-root pair would conflict and both
  indexes carry terms. The cost of carrying terms is one Int handle per
  `Index` projection and one table push per symbolic index.
- Phase 2 joins and loop prescans touch every `if` and every loop. Measure
  them with `jet perf` on `jet check Compiler --keep-going` and on a second,
  different program (`Examples/` or a Jetpack package), both before and after,
  with cold caches.
- Record the sema ownership share and the total wall time on the card.
- Per AGENTS.md, an architectural card records its measurements. Whether
  c15's "gated on `jet perf`" sets a numeric gate is B3. Until then, joins land
  only if `jet perf` shows no regression beyond run-to-run noise. "Noise" is
  stated as a measured band in the evidence.

## 12. Gaps → criteria and ballots

Owner ballots (the orchestrator raises them; the implementation does not):

- **B1 (I8): two spellings of a disjoint write.** The options are:
  - (A) accept guarded indexing as the static, zero-cost form and keep
    `edit_disjoint`/`get_disjoint_write` for runtime selections;
  - (B) drop c15 and point E0204's fix text at `edit_disjoint`/`swap`;
  - (C) accept guarded indexing and retire `get_disjoint_write` for two
    indexes.

  Trade-offs: A matches spec.md:3000 and adds proof machinery. B is the
  Rust/Swift/SPARK choice and costs a runtime check plus a callback. C is a
  greenfield cutover of a public API.

  Edge cases: runtime-chosen sets of more than two indexes stay library-only
  under every option.
- **B2: task groups.** Should E1101 use the fact view once scope-exit stripping
  is proven? Today's spec (6101) says no.
- **B3: the meaning of "gated on `jet perf`"** for CFG joins on an
  architectural card. The options are a numeric budget, or record-only plus a
  structural check.
- **B4: the public Core behavior change.** `prove`/`decide` become more
  precise with the same signatures. Ask for an explicit nod, or keep the
  difference-bound closure in a private helper that only `prove` reaches.

Criteria to attach to the owning card (the orchestrator or owner writes them):

- **G1 (I1, Phase 0):** the same-frame rule in `sema_ownership_places_overlap`,
  as stated normatively in section 5 (an unknown range start never equals
  another). Regressions `disjoint_index_frame_constant_cross_offset_e0204`
  (CX-17) and `disjoint_index_frame_unknown_start_e0204` (CX-17b); the
  must-stay-accepted `disjoint_index_row_then_column_accept` (CX-20); the
  view-carrier variant; the task-group variant.
- **G2:** scope-exit stripping of symbolic terms on surviving loans, view facts
  and task borrows.
- **G3:** `linear_facts`/`linear_rule` keep their convex contract. A
  `jet prove` regression test shows that a `!=` rule still reports exactly as
  before.
- **G4:** E0204/E0212 fix-text variants with snapshots (I4).
- **G5:** the golden example and the bounds-stop run case on O0, O1, O2 and
  web (I5, I9).
- **G6:** check whether a `User(name)` index ever forms a writable place. If
  it does, today's constant-disjoint rule is suspect for non-injective user
  indexes. Card it if confirmed.
- **G7 (suspected):** integer tightening in `predicate_bounds` on untyped
  paths. A Float field compared with an Int literal may be over-tightened in
  Refinement. Refinement guards also lack invalidation and shadowing checks
  (CX-3 and CX-7 shapes applied to E2434). Write the probe and card it if
  confirmed. The long-term fix is to move Refinement onto `SemaIndexFacts`
  (I8: one fact mechanism) as a follow-up, not within c15.

## 13. Proof commands

These run on the batch compiler after one build with
`jet build --profile dev Compiler -- --rebuild-core`:

1. `jet test Compiler --profile ui disjoint_index_` (covers the
   `disjoint_index_frame_` Phase 0 rows)
2. `jet test Compiler --profile ui view_loan_` plus the c3, c4 and c8 filters
3. `jet test Compiler --profile ui refinement` (Refinement must not regress
   under the shared prover)
4. `jet test Compiler --profile golden Collections/GuardedDisjointIndexing`,
   plus the web tier run
5. `jet test Compiler --profile core Predicate`
6. the `jet prove` cases that read `linear_rule` (G3)
7. `jet check --keep-going` across the repo
8. `jet test Tests/Guards`
9. `jet perf` for Phase 2 joins only

Record each command with the compiler identity and the exact counts.

**Follow-up (not c15):** after G7 is confirmed, move Refinement guards onto
`SemaIndexFacts`. This belongs to a separate card criterion.
