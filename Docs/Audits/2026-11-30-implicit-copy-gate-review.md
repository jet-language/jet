# Design Review: making implicit deep copies impossible to land unseen

Date: 2026-11-30
Scope: card #7041 criterion 2 ("implicit copies count too"). This review is
checked against Sema's copy-site rule (`Ownership/CopySites.jet`,
`Expressions/Copies.jet`, `Calls/Checking.jet`), the checked facts
(`Facts/Checked.jet`, `Facts/CostFacts.jet`), JetIR's ownership lowering
(`Build.jet`, `BuildExpr.jet`, `BuildOwn.jet`), `jet audit copies`
(`JetCLI/Source/CLI/AuditCopies.jet`), the explicit-copy ratchet
(`Tests/Guards/copy_ratchet.jet`), and the spec's ownership section
(spec.md:2690-2711). Probes ran on hot/O2b (`jet@a0.0.46#aaf0ccfc6ae8…`,
dev 4d13d8643b4).

Three points frame it:

- **(a) The rule sees only what sema decides, and the lowering decides
  again.** `#Policy(copies: .Explicit)` and `jet audit copies` share one
  site rule. Every copy that rule names is listed with its span. The
  costliest copies are not in the rule: a last use that the spec calls a
  move but the lowering shares, and the copy-on-write split that follows
  it. Making every copy-glue emission come from a sema site is enforceable
  in one place, the two lowering fallbacks, but only after sema publishes
  last-use moves (§3).
- **(b) Package-level `.Explicit` for the compiler is about 12,500 sites
  away.** The 21 auditable Compiler packages hold 12,547 sites in 832 files.
  Core cannot be audited by the current tool at all (§4).
- **(c) The ratchet reuses #7041 c1's rule over a second ledger.** The
  counter is the audit itself, run on the compiler's entry. A site cannot
  leave both ledgers by changing its spelling (§5).

## 1. What exists today

- **One sema copy-site rule.** Under `check.scopes.copies_explicit`,
  `Ownership/CopySites.jet` decides which unmarked reads in an owning
  position are copies:
  - a name still live after the read, or a borrowed parameter, stored in a
    field, payload, binding, assignment, return or conditional arm
    (`sema_copy_site_find`, `_check_field`, `_check_assignment`,
    `_check_conditional`, `_check_borrowed_binding`/`_return`);
  - a field, index or optional-field path read in place out of lent storage
    (`sema_copy_site_refuse_in_place_copy`).

  Each site is E0120 with a Safe `.copy()` edit. `#Policy(copies:
  .Explicit)` turns the rule on for a package (`policy: { copies: .Explicit
  }`), module, function or block (spec.md:2706-2709).
- **One site list.** `jet audit copies [--json] [<entry.jet>]`
  (`AuditCopies.jet`) works in two compiles:
  1. It checks the entry clean.
  2. It compiles the entry again with the policy laid over every module of
     the entry's source root, and lists each diagnostic whose edit is a
     zero-width `.copy()`, with path, line, column and byte span.

  `jet fmt --explicit-copies` writes the same edits.
  `Tests/Cases/Copies/audit_p31_p33.case` proves the list on two programs.
- **The facts the lowering reads.** Sema publishes each copy it inserts:
  - `TExprKind.Clone{value, fact}`, with `CopyFact.Share` for a share site
    and `CopyFact.Materialize` for a variadic element it copies;
  - `.MaterializeView`.

  A written `.copy()` is `.ExplicitCopy` or `.Clone{_, Explicit}`
  (`Facts/Checked.jet:174`, "#4318: every copy carries the sema decision
  that made it"). `body_cost_fact` turns these into cost sites
  (ImplicitCopy, ViewMaterialization, CollectionCopyOnWrite), and `jet
  explain --cost`, L2510 and L2511 (JetDriver `CostQueries.jet`) report
  them inside loops.
- **The explicit-copy ratchet.** `Tests/Guards/copy_ratchet.jet` (#7041 c1)
  counts written `.copy()` calls per Compiler file against
  `Tests/Guards/copy_ratchet/ceilings.tsv`. Each of these fails: a count
  over its ceiling, a ceiling over its count, and a stale, duplicate or zero
  row.
- **Regression locks on emitted glue.** NearA's pending
  `read_table_field_bindings_borrow.case` (#5479 c44, not yet in dev)
  asserts on `jet emit --ir` text that read-parameter table reads emit no
  `copy_bytes`, no `#copy<` helper and no string clone.
- **Prior commitments.** Docs/Proposals/memory-model-2026-10-05.md:475 and
  K14 (:801-807): "Make `jet audit copies` report every implicit copy".
  Docs/Research/memory-safety-evidence-2026-10-05.md:152-195 found that the
  audit misses emitted copies.

## 2. Strongest existing designs

- **Rust: copies are written, moves are checked.** A type that is not
  `Copy` moves on every by-value use, and a later use is a compile error.
  - A deep copy is the written `.clone()` call.
  - `Copy` is limited to types whose copy is a bit copy with no drop glue
    (std `Clone` and `Copy` docs: doc.rust-lang.org/std/clone/trait.Clone.html,
    doc.rust-lang.org/std/marker/trait.Copy.html).
  - Clippy's `redundant_clone` lint finds written clones whose source is
    dead after the clone.

  Rust has no implicit deep copy to audit, at the price of writing
  `.clone()` wherever a value is reused. Jet's `#Policy(copies: .Explicit)`
  is this model as an opt-in.
- **Swift: implicit copies, made cheap by copy-on-write.** A copy of an
  `Array`, `Dictionary` or `String` retains the buffer, and the first write
  through a holder that is not unique copies the buffer
  (`isKnownUniquelyReferenced`). The cost moves from the copy to a later
  write, where no source text shows it. Swift 5.9 added control rather than
  an audit:
  - `consume` (SE-0366);
  - `borrowing`/`consuming` parameters (SE-0377);
  - noncopyable types (SE-0390).

  Its after-the-fact visibility is optimization remarks on retains and
  releases (`-Rpass` / `@_assemblyVision`). [INFERENCE: the remark flag and
  attribute names come from the Swift forums "Assembly Vision" thread and
  were not rechecked for this review.] Jet's default ("an unmarked use that
  is not the last one shares the value", spec.md:2700-2702) is this model,
  including the buffer copy on the first write after a share (JetIR
  `ir_unique_helper`).
- **Lobster: one analysis decides owner or borrow, and codegen obeys.**
  Lobster's type checker gives every AST node an ownership kind. When a
  parent wants to own and a child lends, it inserts a reference-count
  increase "(by default), or it is an error (optionally)". This removed
  "around 95% of runtime reference count operations" ("Memory Management
  in Lobster", aardappel.github.io/lobster/memory_management.html, §
  Ownership Analysis and § AST ownership matching). The lesson for Jet is
  where the decision lives. One analysis decides, and the code generator
  emits only what it decided. Jet's sema makes that decision (spec.md:2690,
  "The compiler chooses when a name is unmarked"), but §3 shows the
  lowering decides again on its own.

## 3. (a) The copies the rule does not see

The probe is a nine-shape program checked on hot/O2b, compared across three
outputs:

- `jet audit copies plain.jet`;
- `jet check` of the same program under `#Policy(copies: .Explicit)`;
- `jet emit --ir plain.jet`, reading the slot IR for `copy_bytes` +
  `jet_rt_block_retain` (a share), `#copy<…>` copy glue, and `#unique<…>`
  buffer splits.

| # | Shape | Audit row | Under the policy | Slot IR |
|---|---|---|---|---|
| R1 | `bag.names` of a borrowed loop item kept by a collect loop | yes | E0120 | retain |
| R2 | `inner.names` of a view binding stored in a struct field | yes | E0120 | copy + retain |
| R3 | a read parameter's field returned | yes | E0120 | copy + retain |
| R4 | a borrowed option's payload returned | yes | E0120 | copy + retain |
| G1 | a closure capturing a live list (`fn() -> Int { names.len() }`) | no | nothing | `copy_bytes` + `jet_rt_block_retain` into the closure box (BuildExpr.jet:9258) |
| G2 | `^second: first` with `first` read after | no | E0121 on the later read, with no `.copy()` edit | copy + retain, then `#unique<[String]>` on `second.push` |
| G3 | an owned local's field in a list literal while the local is read after (`[holder.bag]`) | no | nothing | `copy_bytes` + `#copy<…>` glue |
| G4 | a last use stored into a field (`Bag{names: names}`, `names` dead after) | no (the spec calls it a move) | nothing | copy + retain. `names` is dropped only at the function's end (`drop 7` before `return`), so `bag.names.push` runs `#unique` against two owners and copies the whole buffer |
| G5 | the same last-use store of a struct (`Holder{bag: bag}`) | no | nothing | `copy_bytes` + `#copy<…>` glue over every field, plus `jet_rt_int_clone` |

- **G2 is a reporting gap only.** The policy already refuses the program
  (E0121), but the audit keeps only diagnostics whose edit is a zero-width
  `.copy()`, so the share is in no list.
- **G1 and G3 are gaps in the rule.** The copy is a real second owner, and
  nothing reports it.
- **G4 and G5 are the large class, and they are outside the rule
  entirely.** Sema decides correctly that they are moves (spec.md:2690-2703).
  The lowering does not know that. `ir_movable_binding` (JetIR
  Build.jet:3665-3673) says so: "only an explicit `x.move()` does. Sema does
  not mark a plain read as a last use … so a plain read shares".
  - So every owning read of a local's aggregate goes through a fallback:
    `ir_own` (Build.jet:3464 `ir_copy_value`, :3480 `ir_clone`) or
    `ir_aggregate_take` (Build.jet:3895 `ir_copy_fixup`).
  - Both make a byte copy whose buffers gain an owner and leave the source
    to be dropped at scope end. That costs copy glue plus drop glue on every
    such read.
  - When the new holder writes before the source's scope ends (G4), it also
    costs a whole-buffer copy in `ir_unique_helper` (BuildOwn.jet:929),
    which no source text shows. This is the copy-on-write split after a
    share, and its share has no sema site.
- **The live-link read was this class too.** NearA's #5479 c44 found that
  `ir_link_deref_read` bound the linked aggregate to a local through
  `ir_own`, so each read made a copy plus glue of the whole
  SemaRegistrationGraph (copy and drop glue were 59.7% of that profile).
  6f040551a22 (#7059 c3) retired the construct. It did not remove the
  mechanism.
- **Builder-internal copies are a fourth source.** There are 69
  `ir_copy_value` calls in 17 JetIR files, plus `ir_clone` (11),
  `ir_copy_fixup` (4) and `ir_list_clone` (9). Most implement a written
  operation's own copy: a map or set key, a spread element
  (BuildExpr.jet:8221), an optional-chain wrap (:8099), a returned window
  (:7305), a downcast cause (:10027). Those are the operation's documented
  cost, the way `text.lines()` is a written ViewMaterialization in
  `body_cost_fact`. They belong in a census, not in the rule.

### Can "every copy-glue emission comes from a sema copy site" be enforced in one place?

Yes, but only after a sema change. This change has **not** built that
invariant check. Building it today would fail on every program, for the
reason below.

- **The one place.** The lowering decides a copy on its own in exactly two
  functions: `ir_own` (an owning use of a non-fresh slot) and
  `ir_aggregate_take` (storing a non-fresh aggregate). Every other copy-glue
  emission goes through `ir_copy_value`/`ir_clone`/`ir_copy_fixup` from a
  lowering that already holds a sema node:
  - `.ExplicitCopy`/`.Clone` (BuildExpr.jet:2592-2598);
  - `.MaterializeView`;
  - a written operation.

  The invariant is: the two fallbacks copy only a slot that sema published
  as `.Clone{_, fact}`. Any other non-fresh owning read is either a move
  (sema publishes `.Move`) or an internal error.
- **What blocks it today.** Sema publishes `.Move` for an unmarked last use
  only in the variadic rest slot (`sema_call_prepare_variadic_elements`,
  Calls/Checking.jet:1861-1871: Clone{Materialize} when the place is reused,
  otherwise `sema_ownership_mark_unmarked_move` and `.Move`). Everywhere
  else it tracks the move for E0121 but publishes a plain `.Local` read, so
  the fallback cannot tell G4 from a share. Enforcing the invariant now would
  make every last-use store an internal error.
- **The cutover that makes it enforceable** is criteria C-move, C-share and
  C-one-place in §8. C-move changes the generated code of every program
  (fewer copies, earlier drops), so it needs the full suite and the owner's
  decision.

## 4. (b) What package-level `copies: .Explicit` takes for Compiler/ and Core/

The counts below are `jet audit copies <one file of the package>` on
hot/O2b, one package at a time, from the dev 4d13d8643b4 tree. That binary
predates this change's workspace extension, so each count is the sites of
that package's own root. Each count is the number of E0120 errors the
package would get from `policy: { copies: .Explicit }` in its
`package.jet`.

| Package | Entry audited | Sites | Files with sites |
|---|---|---:|---:|
| Compiler/JetSema | Source/Sema/BodyFlatten.jet | 5,525 | 240 |
| Compiler/JetCLI | run.jet | 1,858 | 171 |
| Compiler/JetDriver | Source/BuildSession/Declarations.jet | 984 | 59 |
| Compiler/JetDevServer | Source/BrowserHost.jet | 910 | 40 |
| Compiler/JetFoundation | Source/AST/Comptime.jet | 708 | 84 |
| Compiler/JetIR | Source/Build.jet | 549 | 59 |
| Compiler/JetTestKit | Source/Cases.jet | 510 | 45 |
| Compiler/JetParser | Source/Formatter/Expressions.jet | 461 | 34 |
| Compiler/JetSemIndex | Source/SemIndex/Audit.jet | 239 | 6 |
| Compiler/JetDebug | Source/Debug/EventObservation.jet | 219 | 12 |
| Compiler/JetBackend | Source/CoreEnumABI.jet | 126 | 15 |
| Compiler/JetCanvas | Source/CanvasAssets/Bootstrap.jet | 121 | 10 |
| Compiler/JetEval | Source/CompilerServices.jet | 92 | 7 |
| Compiler/Migrations | (first Source file) | 88 | 12 |
| Compiler/JetLSP | Source/LSP/Check.jet | 60 | 20 |
| Compiler/JetWasm | Source/Wasm/Bytes.jet | 40 | 7 |
| Compiler/JetPlugin | Source/Plugin/Component.jet | 35 | 4 |
| Compiler/JetRepl | Source/Input.jet | 9 | 1 |
| Compiler/JetWeb | Source/Web/Build.jet | 8 | 4 |
| Compiler/JetLexer | Source/Lexer/Chunks.jet | 5 | 2 |
| Compiler/JetImpact | (first Source file) | 0 | 0 |
| **Compiler, 21 packages** | | **12,547** | **832** |
| Compiler/JetQueries, JetRuntime, Prelude | | **not auditable as an entry**: the first compile fails (`Jet.CallMarkRequired` at JetQueries Engine.jet:160; `os_store_i64` unknown in JetRuntime Alloc.jet:206; `Jet.ReservedDunderName` in Prelude Errors.jet:51). Runtime and Prelude are compiled only as toolchain parts | |
| Core | `Core/Collections/Collections.jet` | **not auditable today** | |
| Jetpack/PackageModel (spot check) | Source/Authority/CheckedEntries.jet | 1,194 | 88 |

For comparison, #7041 c1's baseline of written `.copy()` calls was 6,686
in 637 files (2026-11-14).

What the declaration takes:

- **Every site written or removed.** `jet fmt --explicit-copies <entry>`
  writes the Safe `.copy()` edit at each site mechanically. That turns the
  implicit count into the explicit one, one for one, and c1's ceilings rise
  by the same number. A mechanical rewrite trades invisible copies for
  visible ones and removes none. Removing copies is per-site work: move the
  last use, borrow, or restructure (#5479 c44).
- **The declaration point.** The workspace manifest `Compiler/package.jet`
  passes only `layers:` to its members (JetDriver
  `Loader/SourceCatalog.jet:157-161`). A `policy:` there is not inherited,
  so either each member's `package.jet` declares the policy or workspace
  inheritance is built (ballot, §8).
- **Order.** A package declares the policy once its implicit count reaches
  zero, and the ratchet (§5) makes that count only fall. JetLexer (5 sites)
  and JetWeb (8) can go first.
- **Core/.** Core is one package with its own `policy:` block (the memory
  kernel), so `copies: .Explicit` would sit beside `memory:`. **The audit
  cannot count Core today.** As a user entry, a Core file fails the
  audit's clean first compile (`Jet.ReservedDunderName` at
  Collections.jet:48), because Core is admitted only as the toolchain's own
  root. Counting Core needs the audit to lay its policy over the toolchain
  Core root (criterion C-audit-core, §8). Jetpack has the same problem in a
  different form: `Jetpack/run.jet` and its Store/CLI parts compile only
  inside the jetpack build, so only its packages can be spot-checked.
- **The gate's limit.** Package-level `.Explicit` makes every site the rule
  sees an error. It does not make §3's G1, G3, G4 or G5 errors, because the
  rule does not see them. Only the §8 cutover closes that.

## 5. (c) The ratchet

The ratchet reuses #7041 c1's rule unchanged: per-file ceilings; a count
over its ceiling fails; a count under it fails until the ceiling is
lowered; stale, duplicate and zero rows fail. Only the counter is new.

- **The counter is the audit.** `Tests/Guards/copy_ratchet.jet` runs
  `jet audit copies Compiler/JetCLI/run.jet` with the jet under test (`JET`,
  found the way `machine_doors_unchanged_by_case_law.jet`'s `md_jet` finds
  it). It counts rows per checkout path and holds them to
  `Tests/Guards/copy_ratchet/implicit.tsv` through `copy_ratchet_problems`.
  A Tests/Guards package cannot run sema itself, and a compile of the
  compiler needs the compiler, so the guard runs the compiler under test,
  as the machine-doors guard already does.
- **One audit covers the compiler.** `jet audit copies` used to lay its
  policy over the entry's source root only. An entry in a workspace member
  now covers every root its compile loads from that workspace's directory
  (`jet_cli_audit_workspace_prefix`, AuditCopies.jet). One audit of JetCLI
  is then the site list for every Compiler package JetCLI links. A package
  that JetCLI does not load has no row and cannot gain one unseen, because
  no `jet` binary contains it.
- **Explicit and implicit cannot trade.** Writing `.copy()` at an implicit
  site moves one copy from implicit.tsv to ceilings.tsv:
  - the implicit file's count drops, so its ceiling must drop;
  - the explicit count rises over its ceiling, so that ceiling must be
    raised in review.

  A copy cannot leave both ledgers by changing its spelling.
- **What "justified" means.** A row is a ceiling, not an approval. c1's
  zero-unjustified rule (a `.copy()` carries its reason) applies once a site
  is written out. An implicit site has no text to justify, so its
  justification is to make it explicit, which the ratchet already rewards.
- **Cost.** The guard is two checks of the compiler: 89 s wall at O2b for
  the JetCLI audit (6m37s user). It is the slowest guard.
- **What it does not count.** §3's G1, G3, G4 and G5, and the G2 reporting
  gap. The ratchet locks the rule's count. It cannot see the lowering's own
  copies until §8's cutover lands. After that, the same guard counts them
  with no change to the guard.

## 6. Attacks

1. **"The audit is the policy's list, so it misses the copies that cost the
   most."** True, and §3 says so. The G4/G5 last-use shares and their
   copy-on-write splits are the copies #5479 c44 profiled, and no sema site
   names them. The ratchet locks the class sema can name, and §8 turns the
   rest into sema nodes that the same audit and guard then count.

   The alternative, a guard on the slot IR's copy glue, would be a second
   mechanism (I8) that cannot point at a line:
   - it would count builder call sites per emitted function;
   - it would have no source span (the IR text carries none, IR.jet:1354);
   - it would cost a full `emit --ir` of the compiler (1:46 and 6.1 GB for
     one module set, per NearA's note).
2. **"Counting by running the compiler makes the guard depend on the
   compiler it guards."** The machine-doors guard does the same for the
   same reason: the property is the compiler's output. A broken jet fails
   the guard, which asserts exit 0 and prints the output. A jet that prints
   nothing cannot pass either: zero rows against a non-empty ledger reports
   every row as "no copies left".
3. **"A workspace-wide audit changes what `jet audit copies` prints."** It
   changes the output only for an entry inside a workspace member, and then
   only by adding rows for files the same compile already loaded. A single
   file or a lone package prints what it printed before.
   `audit_p31_p33.case` and the machine-doors `audit_copies` recording use
   lone files. [INFERENCE until the orchestrator's run: they stay
   byte-identical.]
4. **"Per-file ceilings let a hot function trade sites with a cold one in
   the same file."** Yes, as c1's ledger does. A file is the granularity a
   reviewer reads, and a per-site ledger would churn on every line shift.
   Hot sites are measured by profile, not by count (#7041 c4, #5479 c44).
5. **"Package-level `.Explicit` is the real fix, so why ratchet?"** The
   compiler holds over 11,000 sites today. The ratchet is how that count
   reaches zero without a flag-day commit, and it ends when §4's
   declaration lands.
6. **"Rust gets this for free."** Rust gets it by making every non-`Copy`
   use a move and every duplication a written `.clone()`. Jet's spec chose
   shares at non-last uses (spec.md:2690), and `.Explicit` is the opt-in to
   Rust's discipline. Swift's copy-on-write is what Jet has now: cheap when
   the sharer never writes, and silent when it does (G4).

## 7. Verdict

Keep one mechanism. Sema's copy-site rule is the definition, `jet audit
copies` is its site list, and `#Policy(copies: .Explicit)` is its gate. Of
the designs in §2, Lobster's is the one to copy: one analysis decides owner
or borrow, and the code generator emits only what it published. Rust's
written-clone discipline is where the compiler ends up once package-level
`.Explicit` lands. Swift's copy-on-write is what the compiler pays today
without seeing it.

c2 is built at the reach of today's rule:

- the audit covers a whole workspace from one entry;
- a case proves that a known implicit copy is listed with path, line,
  column and span;
- the ratchet holds the compiler's sites per file.

This does **not** yet make every implicit deep copy impossible to land
unseen. G1, G3, G4, G5 and the copy-on-write split after them are outside
the rule until the cutover below, which changes generated code for every
program and needs the owner's decision.

## 8. Cutover and criteria

Landed with this review (#7041 c2):

1. `jet audit copies` lays its policy over every root that the entry's
   compile loads from the entry's workspace directory. A lone file or
   package is unchanged.
2. `Tests/Cases/Copies/implicit_copy_site_list.case` with
   `ImplicitCopySiteList.fixture`.
3. `Tests/Guards/copy_ratchet.jet` counts the implicit sites of `jet audit
   copies Compiler/JetCLI/run.jet` per file against
   `Tests/Guards/copy_ratchet/implicit.tsv`. The first baseline is 11,549
   sites in 780 files: the 12,547 above minus JetDevServer and Migrations,
   which JetCLI does not load. It was built from the per-package audits,
   because hot/O2b predates the workspace extension, so the first guard
   run on the new compiler is the check that the two agree.

Proposed criteria (a ballot for the owner; none is built here):

- **C-move (sema publishes the last use).** At every owning position, sema
  publishes an unmarked last use of a local as `.Move`, generalizing
  `sema_call_prepare_variadic_elements`. Proof: a `jet emit --ir` case in
  which G4/G5 emit no `jet_rt_block_retain` and no `#copy<`, and drop the
  source before the write.
- **C-share (every share is a sema site).** Each of these is published as
  `.Clone{_, Share}` and listed by `jet audit copies`:
  - a closure capture of a live aggregate (G1);
  - an owned local's field read in an owning position while the local is
    live (G3);
  - a shared mutable binding (G2).

  Proof: a case that lists all three with spans.
- **C-one-place (the lowering never decides a copy).** Once C-move and
  C-share land, the non-fresh fallbacks in `ir_own` and
  `ir_aggregate_take` copy only under a `.Clone` node. Any other non-fresh
  owning read is an internal error. Proof: the I-code fires on a typed body
  with a plain `.Local` read in an owning position, and the full suite
  passes.
- **C-audit-from-facts.** `jet audit copies` lists `.Clone{_, Share |
  Materialize}` and `.MaterializeView` nodes from the checked bodies in one
  compile. It then no longer depends on E0120's edit shape (which loses G2
  today), and the guard's cost halves.
- **C-audit-core.** `jet audit copies` can audit Core, by laying its policy
  over the toolchain Core root, so Core gets a row set and a ledger.
- **C-explicit-compiler.** When `implicit.tsv` is empty for a package, that
  package declares `policy: { copies: .Explicit }`, and its rows can never
  come back. Workspace-level `policy:` inheritance is a ballot. Without it,
  each member declares the policy in its own `package.jet`.
- **C-cow-visible.** `#unique<…>` buffer splits are reported as
  `CollectionCopyOnWrite` cost sites wherever the split's source has a sema
  share site, so the remaining copy-on-write cost points at a line.
