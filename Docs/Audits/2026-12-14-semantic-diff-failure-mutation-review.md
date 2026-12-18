# Semantic diff (`jet review` v3), failure-mutation analysis and shared causal explanations: design review

Date: 2026-12-14
Card: #6921 (G2, "Impact and hierarchy views agree with the checked graph"). This review covers criteria **c19** (semantic diff), **c20** (FailureMutation) and **c21** (shared causal explanations). It also covers the open criteria they depend on: c1, c2, c4, c5 and c6. Related cards, read as JSON this session: #6911 c15 (preview a semantic edit before applying it), #6629 c8 and c9 (one receipt kind, and the canonical five-class evidence schema), and #6860 (package.api promise diff, minimum semver).
Checkout read: `dev` at `743ace5c7a0` (Batch-21).
Basis: static reading for the design itself; every claim about Jet cites a file and line read in this session. The pre-commit review then ran the two `#Transact` probes of §6 D1 on the Batch-21 build (IDENTITY `jet@a0.0.47#c2e7ddafac0121ca37ca7bd8c0a41a742606749462ee45ac361969e6c796c209`), each as `jet run --no-prepare -O0|-O2 -` from a scratch file outside the repo, with the same output on both tiers. Their results are recorded in F7 and D1.
Rulings read on Tower:
- D-API-SURFACE1 = A: an early promise file (`package.api`) is checked during development, and publish computes the version.
- D-FAIL-PUBSIG1 = A: a written failure contract is an optional ceiling. The API snapshot records each public failure set, and going from infallible to fallible is a major change.
- D-FOUND-RECEIPT1 = A: a program can declare typed receipt sections, and status, compare and diff read them like built-in fields.
- D-ECO-RECEIPT2 = A: one receipt covers everything from dependency to rollback.

A search of the card list and the decision list for "review", "semantic diff", "failure mutation", "causal", "explain", "api diff" and "caller impact" found no competing card or decision. The only matches were #6447, #6914 and #7007, which are unrelated.

**Verdict: CONDITIONAL PASS.** The direction is right, and most of the substrate already exists. As worded, however, all three criteria would push a worker to build a *second* analyzer or a *second* record type, and that conflicts with I8. They also contain four terms that do not exist in Jet (§1.4). The design below passes if these five conditions hold:

1. **One engine, not four.** Exactly one semantic-diff engine is built, in `Compiler/JetImpact`. CLI review, CLI structural diff/merge, LSP and DevServer all call it. The three caller finders and three declaration matchers that exist today are deleted or folded into it (§1.2 F1–F3).
2. **Public contracts come from the promise rows.** The public-contract band reads the same `PublicAPIItem` rows that feed `package.api` (D-API-SURFACE1), never semindex `signature_id`. Today `signature_id` cannot see field or variant names (§1.2 F4).
3. **FailureMutation follows Footprint.** It is written as the Footprint pattern: one canonical sema analyzer with thin projections. It consumes sema's existing rollback proofs. It does not assume `#Transact` buffers every `Shared` write, because the code and a probe show it does not (§1.2 F7, §6 D1).
4. **One causal chain on `Diagnostic`.** c21 is one structured chain on the existing `Diagnostic` and `DerivationRecord`. The ad-hoc rights chain fields collapse into it.
5. **Owner ballots first.** The owner answers ballots B1–B5 (§6) before W2 and W4 freeze any public surface.

---

## 0. Scope and why the three criteria are open

c19, c20 and c21 were added on 2026-12-14, with no proof filters. None of them is satisfiable by the code at `743ace5c7a0`:

- `jet review` is file-based. Its schema is `jet.review/v2`, and it pairs declarations itself (`Compiler/JetCLI/Source/CLI/Review.jet:1-7, 529, 704`).
- No FailureMutation analysis exists (grep: no `FailureMutation` symbol under `Compiler/`).
- Causal information is spread over six partial mechanisms on `Diagnostic` (§1.1, row "Diagnostics").

c1, c2, c4, c5 and c6 are still open. c19 cannot honestly close before c2 ("views agree on identity"), because review v3 *is* one more view.

## 1. Current state, grounded

### 1.1 Where the facts live today

| Fact | Where | State |
|---|---|---|
| Review command | `Compiler/JetCLI/Source/CLI/Review.jet` (2675 lines) | `jet review base.jet head.jet [--base-receipt] [--receipt] [--annotations auto\|none\|github] [--advice] [--diagnostics]`. Each side is built by `jet_cli_review_side` (:365). A side with errors is refused (`Tests/Cases/Review/review_default_rejects_error_bearing_side.case`). Docs: `Docs/Spec/Reference/cli.md:36`. |
| Review pairing | `jet_cli_review_fact_key` (:430), `jet_cli_review_checked_ops` (:529), `jet_cli_review_effect_ops` (:574), `jet_cli_review_meaning` (:704) | Three-stage pairing: stable_id, then human_identity, then signature_id plus module. Emits `moved`, `signature_changed`, `body_changed`, `added`, `removed` and `effect_changed`. Recorded codemod receipts (`JetCLISemOp`, `SemanticOps.jet`) are folded in with these alignments: `matched`, `recorded`, `ambiguous`, `unmatched_before`, `unmatched_after`. |
| Review failures | `jet_cli_failure_functions` (:1532), `jet_cli_failure_points` (:1567), `jet_cli_failure_changes` (:1647) | The CLI walks `FnBody` trees itself to find failure points. **This is a body analyzer living in the CLI.** |
| Review receipts and verdict | `jet_cli_review_receipt_diff` (:1391), `jet_cli_review_verdict` (:1475), `jet_cli_review_authority_diff` (:907) | Reports gained, lost, changed and retained claims, plus sampled agreements, unknowns and unproved claims. The verdict is one of: "authority widened and proof lost", "authority widened", "proof lost", "reviewable". |
| Semantic index | `Compiler/JetSemIndex/Source/SemIndex/Types.jet`, `Build.jet` (3834 lines); `SEMINDEX_SCHEMA_VERSION: 21`; change log in `Docs/Spec/Reference/semantic-index.md` | Holds `definition_facts`, `derivations`, `instances: [SemInstance]`, `calls: [SemCall{caller, callee, module_path, span, declaration: String?}]`, `effects: [SemEffect{…, provenance}]` and `references`. |
| Definition identity | `Build.jet:3280` `semindex_definition_facts` | `stable_id = "def:"+sha256(kind\|identity)[0:16]`, `signature_id = "sig:"+sha256(kind\|semindex_definition_signature)[0:16]`, `content_id = "sha256:"+sha256(semindex_normalize_definition(text))`. |
| Definition derivation | `Build.jet:3748` | `derivation_identity(content_id, signature_id, "", module_path)`: the build field holds a signature and the run field is empty. |
| Structural audit | `Compiler/JetSemIndex/Source/SemIndex/Audit.jet` `semindex_structural_audit` | Matches by human_identity and compares signature_id. **This is a second matcher.** |
| Structural diff and merge | `Compiler/JetCLI/Source/CLI/StructuralMerge.jet` (549 lines), behind `jet diff` and `jet merge` (`Front.jet:476-477, 3746`): `jet_cli_struct_rename` (:139), `jet_cli_struct_match` (:158), `jet_cli_struct_diff` (:210), `jet_cli_struct_ambiguous` (:268) | Pairs declaration units itself, with its own rename and ambiguity rules. **This is a third matcher.** Its 17 `Tests/Cases/StructuralMerge/` cases include rows #6921 c18 verified. |
| Impact | `Compiler/JetImpact/Source/Impact/Report.jet` (`ImpactReport.analyze`, `impact_transitive_edges`) | BFS over `call.callee == name`. Used by `JetLSP/Source/LSP/Commands.jet:114` and `JetDevServer/Source/Canvas/QueryActions.jet:210,227`. |
| Impact in the CLI | `Compiler/JetCLI/Source/CLI/Inspect.jet:1791` `jet_cli_inspect_impact_report`, with its own `jet_cli_impact_walk` and `JetCLIImpactEdge` | **This is a copy** that also matches by leaf name. `Compiler/JetCLI/package.jet` has no `jet_impact` dependency. |
| Signature-change callers | `Compiler/JetLSP/Source/LSP/SignatureChange.jet:242-357` | A third caller finder. It is the only one that is identity-based (`lsp_sig_collect_occurrences`). It re-checks staged edits in memory overlays. |
| Public API rows | `Compiler/JetFoundation/Source/Facts/PublicAPI.jet` (`PublicAPIItem{kind, name, signature}`); producer `Compiler/JetSema/Source/Sema/PublicAPI.jet`; projection `Compiler/JetCLI/Source/CLI/Publish.jet:701-716` `jet_cli_public_api_rows` | This is the one promise source. `jet registry publish` gates on it (:435-512) and `jet inspect exports` prints it. |
| API classifier | `Jetpack/Publication/Source/Diff.jet` (`publication_api_changes`, `publication_classify_api_change`, `publication_api_addition_breaks`, `publication_api_effects_narrowed`, …) | Matches on the exact triple, then on kind plus name. **It does not detect renames.** It lives in a Jetpack package that JetLSP, JetDevServer, JetImpact and JetSemIndex cannot depend on. |
| Evidence methods | `Compiler/JetFoundation/Source/DerivationTypes.jet` (`DerivationMethod{StaticDerivation, FormalProof, RecordedExecution, SampledAgreement, ExternalAssumption}`, `DerivationDisposition{Current, Stale, Expired, Redacted, Unavailable, Unsupported, BudgetExhausted, Unknown}`); `Derivations.jet` (`DerivationIdentity{source, build, run, target}`, `DerivationRecord{…, premises, identity, disposition, …}`) | These are already the five-class substrate that #6629 c9 names. |
| Receipts | `Compiler/JetCLI/Source/CLI/ReceiptSections.jet`, `Compiler/JetRuntime/Source/ReceiptSections.jet`, `ReceiptStore.jet`, `ActReceipts.jet`, `Compiler/JetDriver/Source/Driver/RunReceipt.jet` | One append-only section codec and one writer. |
| Footprint pattern | Canonical analyzer: `Compiler/JetSema/Source/Sema/Footprint.jet:1824` `sema_block_footprint`. Thin projection: `Compiler/JetSemIndex/Source/SemIndex/Footprint.jet`. Used by `jet inspect footprint` (`Inspect.jet:422, 1661`) and by JetLSP. | This is the template c20 should copy. Types: `SemaFootprintEntry{root, root_key, path, access: PlaceAccess, ty, root_ty, first_at, origin}` and `PlaceAccess{Read, Write, Take}` (`JetFoundation/Source/AST/Expressions.jet:202`). |
| Rollback proofs | `Compiler/JetSema/Source/Sema/Effects/Checks.jet:14807` `SemaEffectCleanRollbacks{db_spans, transact_spans}`, computed by `sema_effect_clean_rollbacks` (:14923-15043) | Sema already proves which `db.transaction` and `#Transact` scopes are "clean". |
| `#Transact` snapshots | `Compiler/JetSema/Source/Sema/Statements/Assignments.jet:325-347` `sema_stmt_transaction_snapshots`; STM decision at :830-834 | See F7. |
| Diagnostics | `Compiler/JetFoundation/Source/Diagnostics/Diagnostic.jet:149-182` | Six partial causal mechanisms: `cause: [DiagnosticCause]`, `labels: [DiagnosticLabel]`, `denial_kind` / `call_chain` / `scope_chain` / `nearest_granting_scope` (set by `diagnostic_with_rights`, :360), `DiagnosticBuildError{causes, source_journey, …}` (:131-140), `no_fix_reason`, and `safety`. |
| Fix safety | `Core/Prelude/Prelude.jet:1516` (`DiagnosticFixSafety{Formatting, BehaviorPreserving, APIChanging, NeedsReview, TargetChanging}`); `Registry/DiagnosticRows.jet:380` `diagnostic_source_fix_safety`; `Registry/Diagnostics.jet:593` `diagnostic_registry_safety_auto_apply` | Already exists. |
| Explanations | `JetFoundation/Source/Registry/Explain.jet` (`diagnostic_explanation`, `diagnostic_explanation_render`); `JetFoundation/Source/DerivationStore.jet:118` `derivation_store_chain`, rendered by `JetCLI/Source/CLI/DerivationExplain.jet` | Two explain paths: one for diagnostics, one for derivations. |
| LSP causes | `Compiler/JetLSP/Source/LSP/Diagnostics.jet:212-234` | Renders `cause` as `relatedInformation`, but **drops `labels`**. |

### 1.2 Findings

**F1. There are three caller finders, and two of them are name-based.**
- `impact_transitive_edges` (JetImpact) and `jet_cli_impact_walk` (`Inspect.jet:1791`) both walk `SemCall.callee` names and ignore `SemCall.declaration`.
- Two functions named `parse` in different modules therefore merge into one impact set.
- `SignatureChange.jet` is identity-based, but it lives in LSP.
- This is an I8 defect, and it falsifies c2 ("views agree on identity") today: the CLI and the LSP/Canvas can disagree because they run different code.

**F2. There are three declaration matchers.**
- Review pairs declarations in three stages (`Review.jet:430, 529`).
- `semindex_structural_audit` (`Audit.jet`) pairs by human_identity only.
- `jet diff` and `jet merge` pair declaration units in `StructuralMerge.jet` (`jet_cli_struct_match` :158, `jet_cli_struct_diff` :210), with their own rename (:139) and ambiguity (:268) rules.
- A declaration renamed through a recorded codemod is therefore a `renamed` op in review but a `removed` plus `added` pair in the audit, and the structural merge decides renames by a third rule.

**F3. There are two failure-point walkers.**
- `jet_cli_failure_points` (`Review.jet:1567`) walks bodies in the CLI.
- c20 needs the same failure points, plus a write-before-failure analysis.
- Writing c20 beside the CLI walker would create a third body walker.

**F4. `signature_id` is blind to the public contract.** `semindex_definition_signature` (`Build.jet:3102`) hashes:
- for a struct, the field **types only**, with no names;
- for an enum, `"variants:N"`, which is just the count;
- for a trait, tag, type, const or module, the kind only.

So renaming a public field, renaming a variant, or changing a trait's required method all leave `signature_id` unchanged. The change is classified as `body_changed` at most. This makes c1 ("body versus signature impact") wrong for types today, and it means `signature_id` must not feed c19's `public_contracts` band.

**F5. The formatting normalizer is byte-level, not token-aware.**
- `semindex_normalize_definition` (`Build.jet:3130`) drops all whitespace and every `//` comment outside strings, *including `///` docs*.
- Two different token streams can collapse to the same bytes. For example, a space between two identifier-like tokens disappears, so `a b` and `ab` hash the same.
- Docs and doctests change without any signal. `///` examples are doctests: `jet_cli_doctest_file` and `Publish.jet:734-747`.
- c19's "formatting-only noise" needs a token-stream hash, with docs kept as their own digest.

**F6. Generated (`ExpandItems`) declarations have no definition facts.**
- Registration expands `ExpandItems` bindings (`Compiler/JetSema/Source/Sema/Registration/ExpandItems.jet:1-122`; `Compiler/JetDriver/Source/Driver/Pipeline.jet:7503-7651`).
- SemIndex tracks generated code only partly (`is_generated_serde`, `Build.jet:3214`; case `Semindex/semindex_indexes_generated_fenced_range_names`).
- A DSL edit that changes the generated members is either invisible to review or shows up as noise on the binding text.

**F7. `#Transact` does not buffer every `Shared` write.**
- **Snapshots cover locals and parameters only.** `sema_stmt_transaction_snapshots` (`Assignments.jet:331`) snapshots only `SymbolKind.Local` and `SymbolKind.Parameter` roots. Module-level state written inside the block is nevertheless restored on failure: probe D1b (§6) printed `counter=100` after a direct and a helper write followed by `Err`. The restoring code path is not `sema_stmt_transaction_snapshots` and was not located in this review; W3 locates it before classifying module roots (§3).
- **The STM begins only on a lexical touch.** The STM local is created only when the checked body *lexically* touches `Shared` (:831-834). `sema_stmt_tree_expr_touches_shared` (:390-428) returns false for `.Lambda` and for named fn values. `.Call`, `.MethodCall` and `.IndirectCall` fall through to their children, which are the arguments, not the callee's body.
- **Consequence for calls, confirmed.** Suppose a `#Transact` body does not lexically touch `Shared` but calls a helper that edits a `Shared` cell. No STM begins, so the helper's edit is not buffered. Probe D1a (§6) shows it: a helper `debit(acct: Shared<Account>, 40)` followed by `Err` prints `helper path: r=-1 balance=60`, while the same debit written directly in the block prints `direct path: s=-1 balance=100`.
- **The rollback proof disagrees.** Pass 2 of `sema_effect_clean_rollbacks` (`Checks.jet:15005-15040`) counts any call that does only `State` work, and any direct `State` site, as rolled back (`if root == "State" { skip }`, :15035). Writing a cell reached through a read parameter is `State.Replace` (`spec.md:3999-4006`), so by this reading the D1a helper counts as rolled back although its write survives. For module state, pass 2 agrees with probe D1b; its unsoundness is the `Shared`-through-a-call case only.
- **The IR and runtime side agree.** `ir_transact` (`Compiler/JetIR/Source/BuildTransact.jet:26-63`) calls `jet_rt_native_stm_begin` only when `stm != None`, and `jet_rt_native_shared_edit` (`Compiler/JetRuntime/Source/Shared.jet:335-342`) buffers an edit only when `reactive_stm_current()` (`Reactive.jet:895-898`) reports an active transaction.
- **Effect on c20.** c20's premise "treating `#Transact` buffered `Shared` writes as untouched" is true **only** when the checked `TStmt.Transact` has `stm != None`. Outside that, it is a soundness defect in `#Transact` and `#Retry` in their own right (§6, D1).

**F8. `jet review` refuses a head that has errors.** A semantic diff whose job includes *checked breaks* needs a way to show breaks without accepting an error-bearing head as a comparable snapshot. Today's refusal is correct and must stay (§2.4).

### 1.3 Dependency graph (constrains placement)

The package dependencies, from the `package.jet` files read this session:

- JetImpact depends on `env_model`, `foundation` and `semindex`.
- JetSemIndex depends on `foundation`, `parser`, `sema`, `driver`, `pkg_model`, `env_model` and `jetpack_foundation`.
- JetLSP depends on `foundation`, `lexer`, `parser`, `driver`, `sema`, `semindex`, `impact`, `pkg_model` and `jetpack_foundation`.
- JetDevServer depends on `…`, `impact`, `semindex` and `lsp`.
- JetCLI depends on `jet_lsp`, `jet_devserver` and `jetpack_publication`, but **not** on `jet_impact`.

Consequences for placement:

- An engine placed in JetCLI cannot serve the LSP or DevServer, and #6911 c15 needs exactly that.
- An engine placed in Jetpack/Publication cannot be reached by JetLSP.
- **JetImpact** is already below LSP and DevServer and above SemIndex. It is the one placement that every consumer can reach with a path dependency, which I6 allows.

### 1.4 Vocabulary check (I7: never borrow syntax)

| Criterion term | Exists? | Evidence | Jet's word |
|---|---|---|---|
| `#Raw` (c21) | **No** | Absent from `Compiler/JetFoundation/Data/Syntax/`, `Compiler/Prelude/Markers.jet` and `Docs/Spec/`. | Trust-widening markers are `#Unsafe("reason")` (`Markers.jet:65-69`), `#Unchecked(bounds)`, which is only legal inside `#Unsafe` (:82), and `#Allow(Lint, "why")` (:916). |
| `State(global)` (c20) | **No** | `Compiler/Prelude/Effects.jet:46-61` | The `State.Read` and `State.Replace` effects. Writing a module `^` binding, or a cell reached through a read param, self, alias or capture, is `State.Replace`. Writing through a lent `^` param is free. |
| `on_typed_failure` / `on_unwind` (c20) | **No** | `Docs/Spec/spec.md:2539-2566` | A *propagated failure* versus a *stop* (panic, trap, cancellation, deadline, `process.exit`, `os.stop`). `#Defer` takes `.Always`, `.Ok` or `.Err` (`Markers.jet:955`). |
| "overloads" (c19) | **No such feature** | `spec.md:1030`: "Overloading is rejected; a duplicate name is E0105." | The real collision cases are: the same name in different modules; a field and a method sharing a name (`spec.md:1033-1044`); trait impl members versus inherent methods. |
| `ExpandItems`/DSL (c19) | Yes | `ExpandItems.jet:1-122` | — |
| `#Transact`, `Shared` (c20) | Yes | `Markers.jet:673`; `EffectsSurface.jet:105-112`; `spec.md:3315-3344` | — |

AGENTS.md forbids workers from rewording criteria. These terms are corrected by owner ballot B1 (§6). Until then, the briefs implement the Jet meaning given in the right-hand column and record that mapping in their evidence.

### 1.5 Prior art and what Jet takes from it

Sources were fetched this session unless marked otherwise.

- **Rust `cargo-semver-checks`** (https://github.com/obi1kenobi/cargo-semver-checks, README fetched).
  - It reads rustdoc JSON for two versions, and each lint is a Trustfall query.
  - Design goal, quoted: "to not have false positives … failure to specify a file and line number is also considered a bug."
  - **Witness checks**: "a minimal downstream code example that should compile against the baseline crate and fail against the current crate if the reported breaking change is real". Results that a witness does not confirm are discarded.
  - It is run once per target triple, because the API is target-specific.
  - It admits gaps such as type changes in fields and parameters.
  - *Jet takes:* a reported break is never inferred from a classification alone (§2.4 `checked_breaks` is a witness re-check); every finding carries a span; targets must match (§2.5 `unknown_and_incomparable`).
- **Go `apidiff`** (https://raw.githubusercontent.com/golang/exp/master/apidiff/README.md, fetched).
  - It reports only incompatible (major) and compatible (minor) changes; a code change with neither is a patch.
  - Quoted: "No tool can detect behavioral changes".
  - It defines type **correspondence**: an old and a new defined type correspond "if they have the same name, or one can be renamed to the other without otherwise changing the API". Unexported renames are compatible.
  - It deliberately ignores esoteric breaks (unkeyed literals, embedding shadowing, `unsafe.Sizeof`, type switches) and documents each one.
  - *Jet takes:* public contracts are compared by correspondence, not by name (§2.3); behavior gets its own band and is never folded into the semver class; every deliberately ignored break is listed (§2.3 A-table).
- **Swift library evolution and `swift-api-digester`** (https://www.swift.org/blog/library-evolution/, fetched).
  - The ABI-public versus ABI-private split is explicit. `@frozen` turns adding or reordering stored members into a break.
  - Quoted: "Changing a default argument expression does not technically break binary compatibility … default argument expressions are inlined at the call site, existing clients will continue to use the old default value until recompiled."
  - Swift's API digester dumps `.swiftinterface`/ABI JSON baselines and diffs them. That part is from memory; the digester docs were not fetched.
  - *Jet takes:* a changed default value or a changed comptime-evaluated body that callers *inline* is a `checked_behavior` change at the **caller**, not only at the callee (§2.4 rule P3). Jet's `#Open` enum and ` = _` defaulted fields play the role of `@frozen`'s inverse (`publication_api_addition_breaks`).
- **Rust `cargo public-api`** (from memory). A committed public-API text baseline, diffed in CI. Jet's equivalent is `package.api` (D-API-SURFACE1); review v3 must read that same file, not re-derive a second one.
- **Causal diagnostics.**
  - rustc sub-diagnostics (`note:`, `help:`, `span_suggestion`) carry an `Applicability`, ordered "from high (Applicability::MachineApplicable) to low (Applicability::MaybeIncorrect)". Quoted: "Not all suggestions should be applied mechanically" (https://rustc-dev-guide.rust-lang.org/diagnostics.html, fetched).
  - The borrow checker's three-point explanation ("borrow occurs here / mutable borrow occurs here / borrow later used here") is the clearest prior art for *known fact → invalidating edge → use*. From memory.
  - Clang `note:` chains plus fix-it hints, which `-fixit` applies only when safe. From memory.
  - Sorbet: its troubleshooting docs point users to `T.reveal_type` "to track down where the type originated", and its errors attach origin locations for a type (the second point is from memory). Sorbet also names `T.unsafe` as an escape hatch the user chooses and never suggests it automatically (https://sorbet.org/docs/troubleshooting, fetched).
  - SARIF 2.1.0 `codeFlows`/`threadFlows` is the standard serialized form of a causal path (from memory).
  - *Jet takes:* one chain with ordered steps and an applicability bound; escape hatches live only in the expert path; the editor shows the chain as `relatedInformation` (§4).
- **Failure atomicity.**
  - C++ exception-safety levels (Abrahams): nothrow, strong (the commit-or-rollback guarantee) and basic (the invariants hold, but the state may change).
  - Java "failure atomicity" (Effective Java, Item 76: validate before mutating, operate on a copy, or roll back).
  - Rust `std::panic::UnwindSafe`, which is only a marker trait and draws no line between `Result` failures and unwinding.
  - Haskell STM and SQL savepoints for rollback.
  - All from memory.
  - *Jet takes:* the three classical repairs (validate before write, a copy-then-swap, a rollback scope) become the three proven `Untouched` / `WrittenAndRestored` routes (§3). Failure and stop are separate exits, which `UnwindSafe` cannot express.

## 2. Design for c19: semantic diff

### 2.1 (c19) One engine

The engine is a new file, `Compiler/JetImpact/Source/Impact/SemanticDiff.jet`. It is a pure function from two **revision-bound snapshots** to a `SemanticDiff` value:

```text
SemanticSnapshot {
  revision:           source digest set (each module's content hash) and an optional VCS revision label
  compiler_identity:  the build's compiler identity (as recorded in receipts)
  target:             target triple and tier
  closure:            "entry_only" | "complete" | "unknown"   (today's review closure field)
  index:              SemIndex                                (identity, calls, instances, effects)
  public_api:         [PublicAPIItem]                         (the rows `package.api` is made of)
  failure_mutation:   on-demand cache keyed by SemInstance     (section 3)
  receipt:            the one receipt (derivations, typed sections)
}
semantic_diff(base, head, options) -> SemanticDiff
```

The snapshot needs `public_api`, and three call sites can supply it:
- `jet_cli_public_api_rows` (`Publish.jet:704`) is the CLI's projection today.
- JetSemIndex already depends on `jet_sema` and `jet_driver`, so SemIndex **build** computes the same rows with the same `sema_public_api_items` / `sema_public_api_reexport_rows` / `sema_public_api_cap` / `sema_public_api_canonical` calls.
- SemIndex stores them as `SemIndex.public_api`. This bumps the schema from 21 to 22, with an entry in `semantic-index.md`.

`jet_cli_public_api_rows` then becomes a read of `index.public_api`, and its body is deleted. That leaves one producer and many readers.

The pure classifier functions in `Jetpack/Publication/Source/Diff.jet` move down to `Compiler/JetFoundation/Source/Facts/PublicAPIDiff.jet` and are deleted from Publication. They are `publication_api_changes` and its helpers: `publication_api_addition_breaks`, `_effects_narrowed`, `_denials_kept` and `_cap_narrowed`. Publication keeps the version math (`publication_required_release`, `publication_bump_label`) and its diagnostics (E1218, E2612, E2601), and it calls the moved classifier. All callers migrate in the same change (greenfield cutover).

### 2.2 Declaration correspondence (renames, same-named items, instances, generated items)

There is **one** correspondence function, `semantic_correspondence(base.index, head.index, receipts)`, with these stages:

1. **Recorded operations.** A recorded rename or move receipt (`JetCLISemOp`) aligns two declarations. Today `jet_cli_review_meaning` folds these in. The logic moves into the engine.
2. **stable_id.** Same kind plus identity.
3. **Corresponding contract.** Same kind, same module, and an equal *name-free* contract digest. This is the apidiff correspondence. It is accepted only when exactly one base candidate and one head candidate exist; otherwise the alignment is `ambiguous`. Ambiguous never becomes a guessed rename.
4. **Unmatched.** Anything left is `added` or `removed`.

Today's stage 1 (human_identity) is subsumed: human_identity is the identity that stable_id hashes, so a separate stage adds nothing. It is deleted rather than kept as a second key.

`jet diff` and `jet merge` call the same function. `jet_cli_struct_match` (`StructuralMerge.jet:158`), `jet_cli_struct_rename` (:139) and `jet_cli_struct_ambiguous` (:268) are deleted, and `jet_cli_struct_diff` (:210) becomes a projection of `semantic_correspondence` plus the merge's own conflict logic. The 17 `StructuralMerge` cases, which include the rows #6921 c18 verified, must stay green through the fold.

Rules for the cases c19 names:

- **Same-named items.** The key is always the definition identity. Two `parse` functions in different modules are different keys. A field and a method with one name are different member kinds (`spec.md:1033`), so their keys include the member kind.
- **Specializations (`SemInstance`).** An instance corresponds to its template identity plus its canonical argument key (`SemInstance.full_key_hex`).
  - If the template body changes, every live instance gets `checked_behavior` with origin `specialization`.
  - If only the set of instances changes, because a caller now instantiates with a new type, that is reported as an *instance added/removed* fact under `checked_behavior`, never under `public_contracts`.
- **Generated items (`ExpandItems`/DSL).** A generated declaration corresponds through its **generating binding** plus its generated name.
  - This needs SemIndex to emit definition facts for generated items, carrying origin `generated` and the binding's identity (F6). The same origin vocabulary serves c5 (`origins_and_exclusions`).
  - A change in only the binding's source text, with an equal generated contract, is a no-op.
  - A change in generated public members is a contract change attributed to the binding's span.
- **Formatting-only noise.** `content_id` is redefined as the hash of the **lexer token stream** (`jet_lexer`, which is a path dependency), with trivia and `//` comments removed. `///` doc text gets its own `doc_id` (F5).
  - Whitespace, comments and **declaration order** (moving whole declarations within a module) therefore produce no op. The existing case `comment_only_change_has_no_semantic_operation` still holds.
  - Order that is part of a contract is not noise. Field order is ABI for a `#Layout(c)` struct ("Field order is preserved as written", `Compiler/JetFoundation/Data/Syntax/PackageFiles.jet:297`), and variant order fixes the discriminants of an enum with an integer layout such as `#Layout(U8)` (used at `Compiler/JetFoundation/Source/DerivationTypes.jet:5`). Reordering members of such a declaration is a C1 contract change.
  - Reordering the members of any other declaration changes its token stream, but the engine counts it under `noise.reorder` when the declaration's member set and contract are otherwise equal. W1 confirms that no derived trait reads member order; any that does joins the contract rule above.
  - Reordering statements inside a body changes the token stream, so it is a `body_changed` op (C3), never noise.
  - A doc change is a `public_contracts` **documentation** fact, which is non-breaking.
  - A doctest change is an `evidence_and_proofs` fact.

### 2.3 Six change classes and five bands

Each correspondence yields an **identity op**: `added`, `removed`, `renamed`, `moved`, `contract_changed` or `body_changed`. Today's `signature_changed` and `effect_changed` become facets of `contract_changed` or `body_changed`.

The engine also gives every op exactly one **change class**:

| # | Class | Rule | Band |
|---|---|---|---|
| C1 | Breaking contract change | The moved classifier puts the row pair in `breaking`. Failure sets follow D-FAIL-PUBSIG1: infallible to fallible, or a new member in a closed set, is breaking. | `public_contracts` |
| C2 | Compatible contract change | The classifier puts it in `compatible` (an addition, a narrowed effect, a doc change). | `public_contracts` |
| C3 | Checked behavior change with the contract unchanged | Equal API rows, but a different checked fact: token-level body change, solved effect set, failure points, FailureMutation projection, authority (gate ledger), or instance set. | `checked_behavior` |
| C4 | Evidence change | A receipt claim gained, lost, changed or gone stale, whose method is `StaticDerivation`, `FormalProof` or `ExternalAssumption`, or whose claim was declared. | `evidence_and_proofs` |
| C5 | No semantic change | Equal token stream and equal contract, or a recorded rename of a non-public declaration whose callers were all updated. | No band. It is counted in `noise` (`{formatting, comments, reorder}`) so the reader can see that noise was handled, not hidden. |
| C6 | Unknown or incomparable | The sides disagree on compiler identity, target, or a closure that is not `complete`; a stale receipt (`DerivationDisposition` other than `Current`); an `ambiguous` alignment; an opaque or generated region whose facts are missing. | `unknown_and_incomparable` |

The fifth band, **`measured_observations`**, holds receipt claims with method `RecordedExecution` or `SampledAgreement`, plus typed receipt sections (D-FOUND-RECEIPT1). Two rules apply:
- A measured observation is never promoted into `evidence_and_proofs`. The existing case `review_equal_sampled_observations_are_not_universal` holds this today and must keep holding.
- The method-to-band mapping is **one** function in JetFoundation, `derivation_evidence_class(method, disposition) -> EvidenceClass{Declared, Proved, Measured, Trusted, Unknown}`. That mapping *is* #6629 c9's five classes. The review bands are a projection of it, never a second taxonomy.

Deliberately ignored breaks (following apidiff's practice):

| A | Case | Why it is ignored or deferred |
|---|---|---|
| A1 | A caller that names a struct's fields positionally | Jet struct literals are keyed, so this case does not exist. Nothing is ignored. |
| A2 | A size or layout change seen through `#Unsafe` layout code | Reported only as a `checked_behavior` layout fact. `#Unsafe` callers are expert code and are outside the semver promise. |
| A3 | A behavior change inside an unchanged contract | Never classified as breaking. It is reported as C3, with the callers it affects (apidiff: "no tool can detect behavioral changes"). |

### 2.4 Caller impact: `checked_breaks` versus `potentially_affected`

Edges come from `SemCall.declaration` and `SemRef` **identities**, never from callee names (F1). Name matching is deleted from JetImpact and from the CLI.

- **`checked_breaks`** contains only callers for which a **witness re-check** was actually run and failed with a diagnostic whose cause chain (§4) names a changed declaration. This follows the cargo-semver-checks witness model.
  - **Building the witness.** For each module that holds a caller of a C1 declaration, the engine builds an overlay composite: the **base** text of the caller module, plus the **head** text of every module that defines a changed declaration. Where one module holds both the changed declaration and its callers, the head text is used, because those callers were updated together.
  - **Running it.** The composite is checked through the same in-memory overlay path that `SignatureChange.jet` uses today. That path is lifted into the shared check-overlay helper used by the engine. It is not copied.
  - **Refusal stays.** The head itself must still check clean, as review requires today (F8). A break is evidence about *unchanged callers*, not permission to compare a broken head.
- **`potentially_affected`** holds transitive identity-edge dependents of any C1, C2 or C3 declaration that were not witness-checked, or whose witness passed while a `checked_behavior` fact changed. Every row carries `reason ∈ {calls_changed_contract, calls_changed_behavior, instantiates_changed_template, inlines_changed_default_or_comptime, outside_snapshot}`.
  - **Rule P3** (from Swift's default arguments): a caller that inlines a changed default value or a comptime-evaluated body is always `potentially_affected`, even when its own text did not change.
  - The report never calls this set "complete runtime reachability" (6921 c1). Dynamic dispatch and callbacks are listed in a separate `unresolved_uses` list, the same blocking categories `SignatureChange.jet` already refuses: higher-order, generated sites and spread.
- **External dependents** (another package's callers) are outside the snapshot. They are reported as one `outside_snapshot` scope row (6921 c4: "observation scope explicit"), never as an empty list.

### 2.5 Snapshot comparability

A snapshot pair is comparable band by band:

| Disagreement | Effect |
|---|---|
| `compiler_identity` differs | `checked_behavior` and `evidence_and_proofs` go to C6. `public_contracts` is still compared, because the rows are canonical text, with a banner saying the compilers differ. |
| `target` differs | Every band goes to C6 except documentation. |
| Closure is not `complete` on either side | The dependent bands are marked partial. This is today's `closure` field, kept as is. |
| A receipt is bound to a different source hash | That receipt's claims go to C6. This is today's behavior (`review_receipts_bind_to_sides_and_do_not_infer_proof`). |

The derivation record at `Build.jet:3748` currently passes `(content_id, signature_id, "")` as the `(source, build, run)` identity. It must instead carry the real compiler identity and target, as 6921 c6 requires. Comparability depends on that field.

### 2.6 Surfaces

- **CLI `jet review` v3** renders `SemanticDiff`. It deletes `jet_cli_review_checked_ops`, `_effect_ops`, `_meaning`, `_fact_key`, `jet_cli_failure_points` and `jet_cli_failure_changes` (§7.1). The operands, the flags and the move from `jet.review/v2` to `jet.review/v3` are owner ballot B3, because a command shape is an owner gate.
- **LSP and DevServer:** `ProjectTransactions.jet` (`apply_project_rename`, `prepare_project_rename`) and `SignatureChange.jet` call `semantic_diff(base, overlay_head)` to build #6911 c15's pre-apply preview. Apply then binds to the digest of `(base_revision, edit_set, compiler_identity)`.
- **`jet inspect impact`** becomes a projection of the same identity edges (`ImpactReport`). The CLI copy is deleted.

Output shape (field names are illustrative; they stay fixed only once ballot B3 settles the schema):

```json
{"schema":"jet.review/v3",
 "comparability":{"compiler":"same","target":"same","closure":"complete"},
 "noise":{"formatting":3,"comments":1,"reorder":0},
 "public_contracts":[{"op":"contract_changed","class":"breaking","identity":"…","span":"…","rows":{"before":"…","after":"…"}}],
 "checked_behavior":[{"op":"body_changed","facet":"failure_mutation","identity":"…","before":"Untouched","after":"PossiblyPartiallyModified","explanation":{"…":"section 4"}}],
 "evidence_and_proofs":[],"measured_observations":[],"unknown_and_incomparable":[],
 "callers":{"checked_breaks":[],"potentially_affected":[],"unresolved_uses":[],"outside_snapshot":{"scope":"dependents of this package"}}}
```

### 2.7 Attacks on c19

| # | Attack | Answer |
|---|---|---|
| X1 | "Moving the classifier out of Jetpack splits publishing." | Publishing keeps its version math and its codes (E1218, E2612, E2601). Only the pure row comparison moves. After the move there is one classifier where today there is one classifier that the LSP cannot reach. |
| X2 | "Correspondence by name-free contract digest invents renames." | It applies only to a unique pair within one module. Otherwise the result is `ambiguous`, which lands in C6. A recorded rename always wins. |
| X3 | "The witness re-check costs a second check." | It is on demand, scoped to modules that hold callers of C1 declarations, and reuses the overlay checker. A review with no C1 change runs zero witnesses. The cost is recorded, not gated: this is an architectural card. |
| X4 | "Token hashing changes `content_id` and churns every receipt." | Yes, once. The schema bump to 22 is the honest signal, and greenfield rules allow it. Receipts bound to the old `content_id` become `Stale`, which is C6, and are not treated as lost proofs. |
| X5 | "Doc changes as contract facts add noise." | They are C2 (non-breaking), and the renderer can fold them. Leaving them silent is worse: a `///` example is a doctest. |
| X6 | "Same-name collisions are rare." | `impact_transitive_edges` already merges them (F1). Each collision means c2 is false. |
| X7 | "An error-bearing head should show its breaks directly." | It would make "comparable" depend on which errors exist. Witness re-checks give the same information on unchanged callers, while the head stays a valid snapshot. |
| X8 | "Instances explode the report." | Instances are grouped under their template, with a count. Only instances whose facts differ are listed. |

## 3. Design for c20: FailureMutation

**Placement.** The canonical analyzer is `Compiler/JetSema/Source/Sema/FailureMutation.jet`, beside `Footprint.jet`. A thin projection lives in `Compiler/JetSemIndex/Source/SemIndex/FailureMutation.jet`. The failure-point extraction now in `Review.jet:1532-1700` moves into the sema file, so there is one body walker (F3).

The analyzer runs only **on demand**:
- it is never part of `jet check`, `jet build` or `jet run`;
- results are cached per `SemInstance.full_key_hex` plus the function's `content_id` plus the compiler identity, in the scratch cache root and never in the repo;
- zero cold-compile cost is proven by a structural guard, not a timing: no `Compiler/JetDriver/Source/Driver/Pipeline.jet` path reaches the analyzer.

**Roots.** The analyzer tracks these roots:
1. Each `^` parameter, including `^self`.
2. Each module binding written under `State.Replace`. This replaces the criterion's `State(global)`.
3. Each `Shared` cell reached from a read param, self or capture.
4. One **external** root per irreversible effect family (`FS`, `Net`, `Exec`, `DB` outside a clean `db.transaction`).

Aliasing reuses `ViewProvenance` / `ViewSource{Receiver, Parameter(index), Static(module_path, name)}` (`JetFoundation/Source/Types/Types.jet:589-619`). Two `Shared` roots of one type may alias. A transfer to the same account is the canonical case: `from == to`. A write to one therefore counts as `may_write` for both, with cause `shared_may_alias`.

**Exits.** There are two exits, kept apart:
- **failure**: a propagated typed failure, either through `!`/`?` propagation or an `Err` return;
- **stop**: panic, trap, cancellation or deadline (`spec.md:2539-2566`).

These replace the criterion's `on_typed_failure` / `on_unwind`. If the solved effect row lacks `Panic`, the stop exit is reachable only at cancellation and deadline points. Otherwise it is reachable at any trap-capable site.

**Domain.** For each root and exit, the fact is the product `{may_write: Bool, restored_only: Bool, unknown_cause: Set<Cause>}`:
- the join is pointwise: OR for `may_write`, AND for `restored_only`, set union for `unknown_cause`;
- ⊥ is `{false, true, ∅}`;
- the lattice is finite, so the fixpoint over a call-graph SCC terminates.

The fact is projected to the state callers see:

| Projected state | Condition |
|---|---|
| `Untouched` | `¬may_write ∧ unknown_cause = ∅` |
| `WrittenAndRestored` | `may_write ∧ restored_only ∧ unknown_cause = ∅` |
| `PossiblyPartiallyModified` | `may_write ∧ ¬restored_only`. Unknown causes ride along; the result is already the worst known state. |
| `Unknown` | `unknown_cause ≠ ∅` while the known part would be `Untouched` or `WrittenAndRestored`. The causes are listed. |

**Transfer rules.**
- *Validate before write.* A failure point that dominates every write to the root on all paths leaves the root `Untouched` on that exit.
- *Call sites.* The callee's summary maps onto the argument roots: a `^` argument, or a `Shared` handle passed in. A callee that is failure-atomic but writes on its Ok path still sets `may_write` for the caller's *later* failure points.
- *Handled failure.* A callee failure handled by `!!` or `??` is not a failure exit of the caller, but the callee's writes persist.
- *`#Transact` buffering.* `Shared` writes inside a checked `TStmt.Transact` with `stm != None` count as `Untouched` on both exits, because they are buffered. With `stm == None`, a `Shared` write reached through a call is **not** buffered (F7, probe D1a) and is `PossiblyPartiallyModified`.
- *`#Transact` snapshots.* Snapshotted `Local` and `Parameter` roots (`Assignments.jet:325-347`) are `WrittenAndRestored`, with proof route `snapshot_restored`.
- *`#Transact` module state.* Module roots written inside `#Transact`, directly or through a helper, are `WrittenAndRestored` on the failure exit, with proof route `transact_module_restored`: probe D1b shows the value restored on O0 and O2. The restoring code path is not `sema_stmt_transaction_snapshots` and is not yet located. W3 locates it first and cites it in its evidence, so the rule rests on the code path, not on the probe alone; if W3 cannot locate it, W3 stops and reports rather than guessing. Whether the stop exit restores module state is part of the same check.
- *Clean scopes.* Spans that `sema_effect_clean_rollbacks` proves clean (`SemaEffectCleanRollbacks.db_spans`, `transact_spans`) are **consumed**, never re-derived. They are trusted for `DB` and `#Transact` exactly as far as the rows above allow: a clean `transact_spans` entry never upgrades a `Shared` write reached through a call under `stm == None`, because pass 2 counts that write as rolled back while D1a shows it is not.
- *`#Defer(.Err)` or `.Always` restores.* A deferred write restores a root only in one recognized form: it assigns the root from a local copy whose initialization dominates every write to that root. Any other deferred write to the root gives `Unknown(compensating_write_unverified)`. Inverse arithmetic is not proved.
- *`#Undo(inverse)` compensation.* A call to a foreign binding marked `#Undo(inverse)` (`Compiler/Prelude/Markers.jet:304-312`) inside `#Transact` registers `inverse(saved args…)` on the transaction's rollback path, and rollback runs the registered inverses in reverse registration order (`ir_undo_register`, `Compiler/JetIR/Source/BuildDefer.jet:1271-1307`). The external root that call writes is `WrittenAndRestored` on the failure exit, with proof route `undo_registered`. The restore is the binding author's declared inverse, not a proof, so the fact carries evidence class `Trusted` (`ExternalAssumption`) and `failure_atomic: false` with cause `observable_window`, since the foreign side is visible before the inverse runs. The same call outside a `#Transact` registers nothing and is an ordinary external write. Whether rollback also runs the inverses on the stop exit is read from `ir_transact`'s scope-close outcome by W3; until it is cited, the stop exit gives `Unknown(undo_on_stop_unverified)`.
- *Opaque and generic code.* Trait-object dispatch, FFI without `#Undo`, maximal effect rows, and callbacks whose effect row is open give `Unknown(opaque_call)`. A request for the template of an uninstantiated generic gives `Unknown(uninstantiated_generic)`.
- *External roots.* An irreversible effect site that precedes a failure point makes the external root `PossiblyPartiallyModified`. Inside `#Transact`, E0746 refuses these sites, and its expert path names the two admitted routes (`Compiler/Prelude/Diagnostics.jet:8748-8766`): `#Undo(inverse)` on the foreign binding, which the `#Undo` rule above classifies, and `#Defer(.Ok, scope: .Transact)` (`Markers.jet:955-957`), which runs the effect only after commit and so leaves the external root `Untouched` on the failure exit.

**Observable equivalence.** c20 asks that validate-before-write and `#Transact` rollback be treated as observably equivalent. The caller-facing projection `failure_atomic` is true for both `Untouched` and `WrittenAndRestored`, **only** for roots the function holds exclusively: `^` params, locals, and `Shared` writes buffered by the STM. A `Shared` root restored by `#Defer` is **not** equivalent, because another task can read the intermediate value. It projects as `WrittenAndRestored` with `failure_atomic: false` and cause `observable_window`. The same holds for a foreign root restored by `#Undo`, and for module state until W3's located restore path shows whether another task can read the intermediate value.

**The three proof programs** c20 names, each a case under `Tests/Cases/Semindex/`:

1. **Transfer, debit before credit.**
   - The base validates the balance, then debits and credits with an infallible credit. It reports `from: Untouched` on failure.
   - The head debits first, then calls a fallible `credit`. It reports `from: PossiblyPartiallyModified`, with an explanation (§4) naming the debit line as the invalidating edge and the `credit` call as the failure point.
   - Review v3 shows this as C3, a `checked_behavior` change with facet `failure_mutation`.
   - A `from == to` variant yields `shared_may_alias`.
2. **In-place index update.** An in-place loop over `^index`, with a fallible step mid-loop, reports `PossiblyPartiallyModified`. Two repairs are checked separately:
   - a build-then-swap repair reports `Untouched`;
   - a `#Transact` repair on a cloneable index reports `WrittenAndRestored`.
   - A non-cloneable index under `#Transact` is E0784 (`Assignments.jet:337-340`). That is a negative test: the repair is refused, not misreported.
3. **`write_some` streaming writer.** A fallible partial write reports the buffer param as `Untouched`, while the external `FS` root is `PossiblyPartiallyModified` with the write span named. Partial progress is the writer's contract, so the external root carries it, not the memory roots.

**Surfaces.** `jet inspect footprint` already answers "what does this block read, write and take" (`Inspect.jet:422, 1661`). FailureMutation answers "what is left changed on each exit" about the same roots. The recommendation is to extend the footprint output with per-root failure-exit and stop-exit states, without adding a new inspect action. The output key names are settled with B4. A separate action is ballot B4's alternative. Review v3 consumes the projection in `checked_behavior`. The analysis is advisory only and has no diagnostic code; whether it ever becomes a lint is ballot B5a.

### 3.1 Attacks on c20

| # | Attack | Answer |
|---|---|---|
| Y1 | "Cache per `SemInstance` is not enough; the body can change without an instance-key change." | The key is `(full_key_hex, content_id, compiler_identity)`. |
| Y2 | "`#Transact` makes everything Untouched." | It does not (F7; probe D1a shows a helper's `Shared` write surviving `Err`). The analyzer reads `stm` from the checked tree, and its test includes a helper-only `Shared` write under `#Transact`. |
| Y3 | "`#Defer` restores are common and get reported as Unknown." | Unknown is the honest answer for a compensating write. The recognized copy-restore form covers the idiom. Each `Unknown` lists its cause, so users can see why. |
| Y4 | "Stop exits are everywhere, so every write is PossiblyPartiallyModified on stop." | Only where trapping is possible. `!Panic` rows narrow this to cancellation points. Keeping failure and stop apart is the point: a stop must not hide a clean failure. |
| Y5 | "A second dataflow engine duplicates ownership state." | It reads `mutated_starts`-style write marks and the footprint's place paths. The new code is only the exit-indexed join. |
| Y6 | "Advisory facts in review will be read as guarantees." | Review labels the band `checked_behavior`, and each fact carries its proof route (`validate_dominates`, `transact_buffered`, `snapshot_restored`, `transact_module_restored`, `copy_restore`, `undo_registered`). An `Unknown` is never shown as `Untouched`, and an `undo_registered` fact is never shown as proved. |
| Y7 | "Cross-tier meaning (I9)." | The analysis runs over the checked tree, which is identical for O0, O1, O2 and web. The only tier-sensitive input is which sites can trap. `#Unchecked(bounds)`, which is legal only inside `#Unsafe`, drops bounds checks on O1 and O2 (`Compiler/Prelude/Diagnostics.jet:2636`). The stop exit therefore counts every checked trap site on every tier, ignoring `#Unchecked`, which keeps one meaning. |

## 4. Design for c21: one causal chain

The design extends `Diagnostic` (`Diagnostic.jet:149`) with **one** optional field, `explanation: DiagnosticExplanationChain?`. Neither a parallel record type nor a third explain path is added:

```text
DiagnosticExplanationChain {
  known:        [DiagnosticFactStep{ span, origin, statement, derivation: String? }]   // facts the check relied on; derivation id when one exists
  missing:      String                                                                  // the condition that did not hold
  invalidating: DiagnosticEdgeStep?{ span, origin(revision), kind }                     // the exact line that broke it
  safe_fix:     Int?                                                                    // index into fix_edits, only if safety ∈ {Formatting, BehaviorPreserving}
}
```

- **Rejected checks.** Producers fill `explanation` where they already know the chain. The rights path is the model: `diagnostic_with_rights(…, call_chain, scope_chain, nearest_granting_scope)` is exactly `known = call_chain`, `missing = the denied effect`, `invalidating = the first step that introduced it`, and `safe_fix = a grant at the nearest granting scope`.
  - The recommendation is to **collapse** `denial_kind`, `call_chain`, `scope_chain` and `nearest_granting_scope` into the chain.
  - That means deleting the four fields and migrating every producer. Counted as lines that name `diagnostic_with_rights`, including `use` lines:
    - `Compiler/JetSema/Source/Sema/Effects/Checks.jet`: 41;
    - `Compiler/JetSema/Source/Sema/Effects/Library.jet`: 8;
    - `Compiler/JetSema/Source/Sema/Effects/Declarations.jet`: 2;
    - `Compiler/JetSema/Source/Sema/Effects/PureRoot.jet`: 2;
    - `Compiler/JetEval/Source/IR/Native.jet`: 2 (its `use` at :28 and the call at :1588);
    - `Jetpack/PackageModel/Source/Policy/EffectBudget.jet`: 7.
  - Readers migrate too:
    - `Render.jet:373-380`, `Compiler/JetSema/Source/Sema/BodyPacketCodec.jet:1184-1217`, `Compiler/JetSema/Source/Sema/NameDisplay.jet:382`, `JetCLI/Source/CLI/Report.jet:397`, `InspectRights.jet:421-439`, `Authority.jet:448`, `Jetpack/CLI/Source/Output/DiagnosticReport.jet:39-41` and `Jetpack/Foundation/Source/Report.jet:438-544`;
    - the tests at `JetDriver/Tests/CLISeams.jet:222`, `JetSema/Tests/PureRoot.jet`, `Compiler/JetSema/Tests/CompilerHookLaunch.jet` and `Jetpack/PackageModel/Tests/EffectBudget.jet`;
    - the JSON expectations that carry the rights keys: `Tests/Cases/CLIPartsSurface/{build,check,invalid_nested_e2101,moved_bare_e2101,name_suggestion,test}_json.txt`, `Tests/Cases/Effects/rights_denials_keep_the_semantic_frame.case` and `Tests/Fixtures/MachineDoors/{build_error,check_error,run_error,unknown_command}.out`.
  - Diagnostic JSON keys are a public format, so this collapse is ballot B5b.
- **Lost proofs.** For a receipt claim that review classes as lost, a new `derivation_store_invalidation` sits beside `derivation_store_chain` (`JetFoundation/Source/DerivationStore.jet:118`). It walks the claim's premises to the first premise whose identity changed between base and head. That premise's head `SemDefinitionFact.span` is the invalidating edge. The same `DiagnosticExplanationChain` shape is rendered under `evidence_and_proofs`, and `jet inspect explain-derivation` (`DerivationExplain.jet`) renders it too, so one renderer serves every use.
- **FailureMutation** emits the same chain: `known` holds the proof route that held in the base, `invalidating` is the write that moved above the failure point, and `safe_fix` is None unless a mechanical repair is provably behavior-preserving. Reordering a write is not behavior-preserving in general, so FailureMutation's `safe_fix` is almost always None, with `no_fix_reason = Behavior`.
- **Never an escape hatch.** A `safe_fix` edit must never insert a trust-widening marker: `#Unsafe`, `#Unchecked` or `#Allow`, which replace the criterion's `#Raw`. It also must never remove an effect denial (`-[!E]>`), and its `safety` must be `Formatting` or `BehaviorPreserving`, which `diagnostic_registry_safety_auto_apply` already distinguishes.
  - The escape hatch is named only in the registry row's `expert_path`, which Prelude rows already carry (e.g. `Compiler/Prelude/Diagnostics.jet:1248, 2628, 10227, 10269`).
  - Several rows' prose `fix` text also names `#Unsafe`: `Prelude/Diagnostics.jet:1670, 2640, 2686, 3865, 5879, 8219, 10237, 10279`. Those rows are *about* an unsafe operation the user wrote. Whether prose may keep that wording is part of ballot B1. The guard below checks structured edits regardless.
- **Surfaces.**
  - `Compiler/JetLSP/Source/LSP/Diagnostics.jet:212-234` renders the chain's steps and today's dropped `labels` as `relatedInformation`, in chain order.
  - The `Registry/Explain.jet` explain renderer shows the chain after what, why and fix.
  - Review v3 embeds the chain object.
  - The terminal renderer prints at most one `known` line, the `invalidating` line and the fix. This keeps beginner output short (I8), and `--explain` shows the rest.

### 4.1 Attacks on c21

| # | Attack | Answer |
|---|---|---|
| Z1 | "Another field on Diagnostic is bloat." | It removes four fields (rights). The net change to `Diagnostic` is −3 fields. |
| Z2 | "Most producers cannot name an invalidating line." | `invalidating` is optional. The guard counts the codes that fill it, and the case set covers the three c21 families: rights, lost proof and failure mutation. |
| Z3 | "The `safe_fix` index can drift from `fix_edits`." | It is validated at construction: the index must be in range and the edit's safety must pass. A test feeds it an out-of-range index and expects a construction refusal. |
| Z4 | "`#Unsafe` is sometimes the only fix." | Then `safe_fix` is None, `no_fix_reason = Design`, and `expert_path` names the marker. The user chooses it, as with Sorbet's `T.unsafe`. |
| Z5 | "I4: does the chain need new codes?" | No new meaning, so no new code. Existing codes' UI snapshots change where producers fill the chain, and each snapshot diff carries its reason. |

## 5. Gap → criterion or ballot map

| Gap | Maps to |
|---|---|
| F1: three caller finders, name-based edges | 6921 **c2** (views agree on identity) and **c1** |
| F2: three declaration matchers (review, structural audit, `StructuralMerge.jet`) | 6921 **c19** (renames) and **c2**; the c18 `StructuralMerge` cases stay green |
| F3: failure walker in the CLI | 6921 **c20** |
| F4: `signature_id` blind to field and variant names and trait methods | 6921 **c1** (body versus signature) and **c19** |
| F5: byte-level normalizer, docs dropped | 6921 **c19** (formatting noise) |
| F6: generated items have no facts | 6921 **c19** (ExpandItems/DSL) and **c5** (origins) |
| F7: `#Transact` buffers only lexically touched `Shared` writes, while the rollback proof assumes more (D1a, proven); module state is restored (D1b, refuted as a defect) | 6921 **c20** (the premise), and defect **D1**: a criterion on the card that owns `#Transact` and `Shared` buffering. The orchestrator attaches it; workers do not file it. |
| F8: an error-bearing head | 6921 **c19** (resolved by witness checks, §2.4) |
| Derivation identity build/run fields not real (`Build.jet:3748`) | 6921 **c6** |
| External dependents are not observed | 6921 **c4** |
| `package.api` rows as the one promise source | #6860 (D-API-SURFACE1) |
| Five evidence classes | #6629 **c9** |
| Pre-apply preview with a digest-bound apply | #6911 **c15** |
| Criterion vocabulary (`#Raw`, `State(global)`, `on_*`, overloads) | Ballot **B1** |
| Review v3 command shape and schema | Ballot **B3** |
| Inspect surface for FailureMutation | Ballot **B4** |
| FailureMutation as a lint; diagnostic JSON rights-field collapse | Ballots **B5a** and **B5b** |

## 6. Owner ballots and the defect

- **B1. Criterion text amendments**, one ballot covering three parts:
  - c21 changes `#Raw` to "a trust-widening marker (`#Unsafe`, `#Unchecked`, `#Allow`)", and says whether *prose* `fix` text may name `#Unsafe` for rows about unsafe operations. Recommendation: structured fixes never insert one; prose moves to `expert_path`.
  - c20 changes `State(global)` to "module state under `State.Replace`", and `on_typed_failure`/`on_unwind` to "failure exit" and "stop exit".
  - c19 changes "overloads" to "same-named declarations across modules, field/method name pairs and trait impl members".
- **B2.** None. B2 is withdrawn: the classifier move is an implementation detail inside the approved scope (no public API).
- **B3. `jet review` v3 shape.** Options:
  - A: the same two positionals, each a file *or* a package/workspace directory, with `jet.review/v3` replacing v2 (greenfield: v2 and its cases are deleted).
  - B: A plus a `--base-rev <rev>` revision operand, like cargo-semver-checks `--baseline-rev`.
  - C: a new snapshot artifact type.
  - Recommendation: A now, with B ballotable later. C adds a second artifact beside the receipt, which conflicts with D-ECO-RECEIPT2.
- **B4. FailureMutation inspect surface.** Option A: extend `jet inspect footprint` output (recommended; no new action). Option B: a new inspect action.
- **B5a.** Does FailureMutation ever become a lint with a registered code? Recommendation: not now; revisit after the dogfooding data.
- **B5b.** Collapse the `call_chain`, `scope_chain`, `nearest_granting_scope` and `denial_kind` JSON keys into an `explanation` object. Recommendation: yes.
- **D1 (defect, proven; a soundness gap next to I1).** The pre-commit review probed both halves on the Batch-21 build, with the same output on O0 and O2:
  - **(a) Confirmed defect.** A `#Transact` body that lexically touches no `Shared` value calls a helper `debit(acct: Shared<Account>, 40)` and then returns `Err`. The run prints `helper path: r=-1 balance=60`: the write is not rolled back. With the debit written directly in the block (`acct.balance -= 40`), it prints `direct path: s=-1 balance=100`. That violates `spec.md:3315` ("writes to `Shared` values are buffered"). The cause is F7: no STM begins without a lexical touch, and pass 2 of `sema_effect_clean_rollbacks` (`Checks.jet:15005-15040`) still counts the helper's `State` write as rolled back, so `#Retry` inherits the gap.
  - **(b) Refuted.** A module `^counter: 100` written inside `#Transact`, directly and through a helper, and then `Err`, prints `counter=100` both ways: module state is restored. No defect; §3 classifies module roots as `WrittenAndRestored` once W3 cites the restoring path.
  - **Routing.** The orchestrator attaches (a) as a criterion to the card that owns `#Transact` and `Shared` buffering, after searching Tower for it (and files that card if none exists): "a `Shared` write reached through a call inside `#Transact` is buffered and rolled back on failure, on every tier, and the clean-rollback proof agrees". Its acceptance case is the D1a program under `Tests/Cases/Semindex/` (`failure_mutation_transact_helper_shared_write_not_buffered`), which doubles as the fix's proof. Until the fix lands, FailureMutation reports `PossiblyPartiallyModified` for such roots (§3).

## 7. Cutover and implementation plan (binding)

### 7.1 Files

| File | Change | Worker |
|---|---|---|
| `Compiler/JetFoundation/Source/Facts/PublicAPIDiff.jet` (new) | Receives `publication_api_changes` and its pure helpers | W1 |
| `Jetpack/Publication/Source/Diff.jet` | Delete the moved functions; call the foundation ones; keep version math and codes | W1 |
| `Compiler/JetFoundation/Source/DerivationTypes.jet` | Add `EvidenceClass` and `derivation_evidence_class` | W1 |
| `Compiler/JetSemIndex/Source/SemIndex/Types.jet`, `Build.jet` | `public_api` rows; generated-item facts with origin; name-aware `semindex_definition_signature` (field names, variant names and payloads, trait requirements); token-stream `content_id` plus `doc_id`; real compiler identity and target in the derivation identity; schema 22 | W1 |
| `Compiler/JetSemIndex/package.jet` | Add `jet_lexer` path dependency if it is not already transitive | W1 |
| `Compiler/JetSemIndex/Source/SemIndex/Audit.jet` | Delete the matcher; `semindex_structural_audit` becomes a projection of the engine's correspondence, or is deleted with its callers migrated. Either way #6921 c9's proof, `jet test Compiler --profile cases --filter Semindex/structural_audit`, keeps passing | W1 |
| `Docs/Spec/Reference/semantic-index.md` | Schema 22 entry | W1 |
| `Compiler/JetImpact/Source/Impact/SemanticDiff.jet` (new) | Snapshot, correspondence, classes, bands, caller partition, witness composite | W1 |
| `Compiler/JetImpact/Source/Impact/Report.jet` | Identity edges via `SemCall.declaration`; delete name matching | W1 |
| `Compiler/JetImpact/package.jet` | Path dependencies as needed (driver, for overlay checks) | W1 |
| `Compiler/JetLSP/Source/LSP/SignatureChange.jet` | Overlay re-check lifted into the shared helper the engine calls; its caller finder replaced by engine identity edges | W1 |
| `Compiler/JetSema/Source/Sema/FailureMutation.jet` (new) | Analyzer plus the moved failure-point extraction | W3 |
| `Compiler/JetSemIndex/Source/SemIndex/FailureMutation.jet` (new) | Thin projection and on-demand cache | W3 |
| `Compiler/JetSema/Source/Sema/Footprint.jet` | Expose the per-root path data FailureMutation reads (read-only API) | W3 |
| `Compiler/JetFoundation/Source/Diagnostics/Diagnostic.jet` | `DiagnosticExplanationChain`; delete the four rights fields; replace `diagnostic_with_rights` with a chain builder | W4 |
| Rights producers and readers listed in §4 | Migrate | W4 |
| `Compiler/JetFoundation/Source/Registry/Explain.jet`, `Render.jet` | Render the chain | W4 |
| `Compiler/JetLSP/Source/LSP/Diagnostics.jet` | Chain and `labels` as `relatedInformation` | W4 |
| `Compiler/JetFoundation/Source/DerivationStore.jet` | `derivation_store_invalidation`, the lost-proof chain builder: pure and reachable from JetImpact | W4 |
| `Compiler/JetCLI/Source/CLI/DerivationExplain.jet` | Render the chain | W4 |
| `Compiler/JetCLI/Source/CLI/Review.jet` | Render `SemanticDiff`; delete the pairing, effect ops, meaning, fact key, failure points and failure changes; v3 schema | W2 |
| `Compiler/JetCLI/Source/CLI/Inspect.jet` | Delete `jet_cli_inspect_impact_report`, `jet_cli_impact_walk` and `JetCLIImpactEdge`; call `ImpactReport`; footprint output gains failure-exit and stop-exit states (key names per B4) | W2 |
| `Compiler/JetCLI/Source/CLI/StructuralMerge.jet` | Delete `jet_cli_struct_match`, `jet_cli_struct_rename` and `jet_cli_struct_ambiguous`; `jet_cli_struct_diff` and the merge read `semantic_correspondence` | W2 |
| `Compiler/JetCLI/Source/CLI/Publish.jet` | `jet_cli_public_api_rows` reads `index.public_api` | W2 |
| `Compiler/JetCLI/package.jet` | Add `jet_impact: ../JetImpact` | W2 |
| `Compiler/JetDevServer/Source/Canvas/ProjectTransactions.jet`, `QueryActions.jet` | Preview through the engine (#6911 c15 hook only; the digest-bound apply stays on that card) | W2 |
| `Docs/Spec/Reference/cli.md:36` | v3 command text (after B3) | W2 |
| `Tests/Cases/Review/*` (58 files) | Migrate every v2 case to v3 expectations; delete v2-only assertions | W2 |

### 7.2 Worker briefs (strictly disjoint)

At most 3 workers run at once (AGENTS.md). **Wave 1** is W1, W3 and W4, on disjoint files. **Wave 2** is W2, which needs W1's engine and W3's projection. Workers never write to Tower, make no per-worker compiler builds, and run only filtered suites. The orchestrator owns the one batch build: `jet build --profile dev Compiler -- --rebuild-core`.

There are two interface seams inside wave 1, and the orchestrator fixes both before the wave starts:
- **`DiagnosticExplanationChain`.** W4 owns this type in `Diagnostic.jet`, and W3 and W1 only construct it. The orchestrator commits the bare struct (no producers migrated) as the first commit of the batch.
- **FailureMutation projection.** W1's engine reads W3's projection signature (`semindex_failure_mutation(index, instance_key) -> …`). The orchestrator pins that signature in the brief, and W1 stubs it until W3 lands.

No worker edits another worker's file to get around a seam.

Every case and guard named in these briefs is **new** unless it is marked *(existing)*; a new case is added by the worker that owns its brief.

**W1: engine, classifier move, identity (JetFoundation `Facts/` and `DerivationTypes.jet`, JetSemIndex, JetImpact, Publication, LSP `SignatureChange.jet`).**
Acceptance (`jet test Compiler --profile cases --filter <name>`):
- `Semindex/signature_id_sees_field_and_variant_names`: renaming a field or variant changes `signature_id`. Reordering the fields of a plain struct does not; reordering the fields of a `#Layout(c)` struct or the variants of a `#Layout(U8)` enum does, and review reports it as C1 (§2.2).
- `Semindex/content_id_is_token_aware`: `a b` versus `ab` in a body gives different content; whitespace and `//` give equal content; a `///` change changes only `doc_id`.
- `Semindex/generated_items_carry_binding_origin`
- `Semindex/semindex_schema_version` *(existing)*: its expectation moves from 21 to 22.
- `Semindex/structural_audit` *(existing; #6921 c9's verified proof)* keeps passing, whether `Audit.jet` becomes a projection or is deleted.
- `Impact/same_named_functions_in_two_modules_stay_separate`
- `Semindex/views_agree_on_identity`: c2's filter. The engine, ImpactReport and LSP give one edge set.
- `Review/semantic_diff_bands_are_separated`: the engine unit test in `Compiler/JetImpact/Tests/Impact/SemanticDiff.jet` gives one fixture per class C1–C6.
- `Review/rename_is_aligned_not_add_remove`; `Review/ambiguous_correspondence_is_incomparable`
- `Review/formatting_only_change_is_no_op`
- `Review/caller_partition_checked_breaks_vs_potentially_affected`: a witness confirms the break of an unchanged caller, and an updated caller is not a break.
- `Review/inlined_default_change_affects_callers`
- Publication's unit tests are unchanged in outcome after the move.

Negative:
- `Review/stale_snapshot_is_incomparable`
- `Review/mismatched_target_is_incomparable`
- `Review/mismatched_compiler_keeps_contracts_only`
- `Review/measured_never_promoted_to_proof`
- A guard asserts that no `call.callee ==` name comparison remains in JetImpact or JetCLI impact code.

**W3: FailureMutation (JetSema `FailureMutation.jet`, the Footprint read API, the SemIndex projection).**
Acceptance:
- `Semindex/failure_mutation_transfer_debit_before_credit`: base `Untouched`, head `PossiblyPartiallyModified`, with the edge on the debit line.
- `Semindex/failure_mutation_transfer_same_account_may_alias`
- `Semindex/failure_mutation_index_update_in_place`, with its build-then-swap and `#Transact` repairs.
- `Semindex/failure_mutation_write_some_streaming`
- `Semindex/failure_mutation_transact_untouched`: only with a lexical `Shared` touch.
- `Semindex/failure_mutation_failure_and_stop_differ`
- `Semindex/failure_mutation_generic_per_instance`

Negative:
- `Semindex/failure_mutation_opaque_call_unknown`
- `Semindex/failure_mutation_transact_helper_shared_write_not_buffered` (probe D1a)
- `Semindex/failure_mutation_module_state_in_transact_restored` (probe D1b): module roots are `WrittenAndRestored`, citing the restoring code path.
- `Semindex/failure_mutation_undo_inverse_is_trusted_restore`: a `#Undo(inverse)` foreign call inside `#Transact` reports its external root `WrittenAndRestored` with route `undo_registered`, evidence class `Trusted` and `failure_atomic: false`.
- `Semindex/failure_mutation_defer_compensation_unknown`
- `Semindex/failure_mutation_noncloneable_transact_is_e0784`
- The guard `Tests/Guards/failure_mutation_off_compile_path.jet` asserts that no Pipeline or check path reaches the analyzer.

**W4: causal chain (JetFoundation `Diagnostics/`, `Registry/Explain.jet`, `Render.jet`; rights producers in JetSema `Effects/`, JetEval, `Jetpack/PackageModel`; Jetpack CLI/Foundation reports; LSP `Diagnostics.jet`; CLI `DerivationExplain.jet`, `Report.jet`, `InspectRights.jet`, `Authority.jet`; the rights readers' tests and JSON expectations listed in §4; `Tests/Guards/safe_fix_never_inserts_unsafe.jet`).**
Acceptance:
- `Diagnostics/causal_chain_names_invalidating_line`, for the rights family.
- `Diagnostics/lost_proof_chain_names_changed_premise`
- `Diagnostics/lsp_renders_chain_and_labels_as_related_information`
- The UI snapshots of every migrated rights code are updated, with the reason "chain replaces call_chain/scope_chain".

Negative:
- The new guard file `Tests/Guards/safe_fix_never_inserts_unsafe.jet`, run by `jet test Tests/Guards`: every registry row's structured edits, and every produced `safe_fix`, contain no `#Unsafe`, `#Unchecked` or `#Allow`, remove no `-[!E]>` denial, and have safety ∈ {Formatting, BehaviorPreserving}.
- `Diagnostics/safe_fix_index_out_of_range_refused`
- `Diagnostics/unsafe_only_route_has_no_safe_fix`

**W2 (wave 2): CLI review v3, CLI impact deletion, structural diff/merge fold, publish read, DevServer hook (JetCLI `Review.jet`, `Inspect.jet`, `StructuralMerge.jet`, `Publish.jet`, `package.jet`; DevServer `ProjectTransactions.jet`, `QueryActions.jet`; `cli.md`; `Tests/Cases/Review/`).** It starts only after B3 and B4 are answered.
Acceptance:
- All 58 `Tests/Cases/Review/` files are migrated and pass.
- `Review/review_v3_shows_failure_mutation_change`, the transfer pair end to end.
- `Impact/impact_report_upstream_run` *(existing)* still passes through `ImpactReport`.
- `StructuralMerge` *(existing; 17 cases, including the rows #6921 c18 verified)* stays green after the fold.
- `Review/workspace_operands_compare_packages` (per B3).
- `Semindex/impact_report_provenance`: #6921 c6's registered proof filter, which matches no case today. W2 adds it.

Negative:
- `Review/review_default_rejects_error_bearing_side` *(existing)* still holds.
- `Review/v2_schema_is_gone`: the old schema string appears nowhere (greenfield guard).
- `Impact/impact_unknown_symbol_exits_error` *(existing)* still holds.

### 7.3 Close gate and measurements

On the batch compiler, record the compiler identity and each command's result:
- `jet check --keep-going`
- `jet test Tests/Guards`
- every filter above, through `jet test Compiler --profile cases --filter <Dir>/<name>`

Record, without gating (this is an architectural card):
- `jet perf` of `jet check` on two different programs before and after W1, since token hashing and `public_api` rows run on the index path;
- cold and warm `jet review` times on the transfer fixture and on a workspace-sized pair.

c19, c20 and c21 close only when every boundary their text names is proven by these cases: renames, instances, DSL items, formatting, the five bands, the partition, both exits and the three programs. B1 must also be ratified, so that the evidence matches the criterion text word for word.
