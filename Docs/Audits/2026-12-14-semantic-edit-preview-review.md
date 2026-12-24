# Pre-apply semantic edit preview with digest-bound apply: design review

- **Date:** 2026-12-14
- **Card:** #6911 (G2, phase planning, P3, tags canvas/edit), criterion **c15**: "Pre-apply semantic edit preview: `ProjectTransactions` / overlay edits produce a `jet review` v3 semantic diff and caller-impact preview before writing disk, and transaction apply binds to a cryptographic digest of `(base_revision, edit_set, compiler_identity)` so stale or mutated edits fail closed."
- **Base:** the review worktree at `743ace5c7a0` ("dev: Batch-21 …"), clean. Every path and line below was read in this session at that commit.
- **Related, read as JSON this session:**
  - #6911 c3 (atomic refusals), c6 (one revision everywhere), c8 (one source-transaction history; verified), c10 and c11 (the transaction modules own decoding and stale checks; verified), c12 (Canvas protocol names, fields and errors unchanged; verified).
  - #6921 c19 (`jet review` v3: five bands and the `checked_breaks` / `potentially_affected` split; open), c4 (an unsupported mode returns an explicit status, never an empty result), c6 (reports record command, binary and input hashes).
  - #7007 (run modes `--preview` / `--apply PLAN`; planning). It is a sibling mechanism, covered in §4 attack A12.
- **Companion review:** `Docs/Audits/2026-12-14-semantic-diff-failure-mutation-review.md` (#6921 c19–c21). This review depends on its engine placement (§2.1 of that review) and asks for three amendments to it (§6).
- **Scope:** No Jet language syntax is involved, so the syntax registry (`Compiler/JetFoundation/Data/Syntax/`) gains no row. Every new surface is a protocol field, a CLI option or an LSP command. Those are owner ballots (§5, labeled O1–O4 so they never collide with the worker briefs A1–C2 of §7.2), not syntax items.
- **Rulings that already bind this design** (cited, not re-balloted):
  - D-DEVR-SEMID1=A: "Every toolchain-executed refactor (jet fix, codemod plan, LSP rename) records its semantic op". It is the authority for the one op builder (F3, §2.2, P3).
  - D-DEVR-REVIEW1=A and D-BIG-REVIEWORIGIN1=A define `jet review` (one verdict over a base ref) and its `jet.review/v2` paired-provenance projection. The preview embeds that payload, so v3 changes a ratified projection and goes through the companion review's ballot B3.
  - D-CANVAS-SCM1=A ratified the Canvas source-control model, including its stale transaction guard. That guard is today's `project_revision` compare, and it is the precedent for keeping it as the unbound fallback (ballot O3).

## Verdict

**CONDITIONAL GO.** The mechanism is sound and reuses one engine, one digest function and one commit point. It is sequenced as follows:

1. **Wave A** can start now. It has no v3 dependency: the digest primitive, the compiler-identity seam, the preview-receipt defect fix and the single-file commit-point refactor.
2. **Wave B** starts after the #6921 c19 engine lands, with its renderer, in `Compiler/JetImpact`.
3. **Wave C** starts after ballots O1, O2 and O4.

c15 **cannot close** until three things are true:
- #6921 c19 ships `jet.review/v3`. Today the only schema is `"jet.review/v2"` (`Compiler/JetCLI/Source/CLI/Review.jet:2063`; `Tests/Cases/Review/review_receipts_bind_to_sides_and_do_not_infer_proof.case:10`), the paired-provenance projection that D-DEVR-REVIEW1=A and D-BIG-REVIEWORIGIN1=A ratified. v3 changes that ratified projection, so the companion ballot B3 must cite both rulings.
- Ballot O1 settles how the CLI and agents reach the bound apply.
- Every negative test in §7 passes on the batch compiler.

The design has four load-bearing choices:
1. **The engine is reused, not copied.** The preview calls the same `semantic_diff(base, head, ops)` and the same renderer that `jet review` calls. Both live in JetImpact, which every consumer can reach. The preview feeds the engine *in-memory* snapshots that the existing `LSPChecker.check(entry, overlays)` seam compiles, so nothing touches disk.
2. **Pending semantic intent is an input.** A previewed rename has no `.jet/codemods` receipt yet, so the preview passes the would-be op to the engine in memory. The same op bytes are digested and later written as the receipt.
3. **One digest function, in `Compiler/JetDriver/Source/EditPlan.jet`.** It takes length-prefixed canonical input and is computed identically by preview and apply. `base_revision` is defined as *project revision plus head-closure inputs*, not the edited file alone (attack A4).
4. **The bound apply recomputes, compares, then commits.** It re-runs the deterministic plan, compares digests *before any write* and refuses with no bytes changed. It then still commits through the existing per-file compare-and-swap writes. An absent digest keeps today's behavior byte for byte, which keeps c12 true.

## 0. Why c15 is open: what exists today

| Need | State at `743ace5c7a0` | Evidence |
|---|---|---|
| Semantic diff over two snapshots | File-based CLI only, schema v2. The loader reads disk through `jet_cli_prepare_overlays(path, path, [JetDriverSourceDocument]{}, …, Doc)` with an **empty** overlay list. | `Review.jet:228-269` (`jet_cli_review`), `:271-297` (`_compare`), `:350-363` (`_load`), `:365-424` (`_side`), `:2022-2085` (`_json`) |
| Engine reachable from DevServer/LSP | No. `jet_cli → jet_devserver → jet_lsp → jet_impact`; the engine sits at the top of that chain. | `Compiler/JetCLI/package.jet`, `Compiler/JetDevServer/package.jet` |
| Recorded rename alignment | Read **from disk** (`.jet/codemods`) by `jet_cli_sem_ops_for_file`. | `Compiler/JetCLI/Source/CLI/SemanticOps.jet:82-120`, called from `Review.jet:365-424` |
| Project transaction preview | Text diff only. `preview = json_bool_field(request,"preview") \|\| op.starts_with("preview_")`. | `ProjectTransactions.jet:1213-1243` (line 1223) |
| Single-file preview | Only three ops: `preview_reorder_statements`, `preview_extract_inline_expr`, `preview_canvas_action`. Every other op writes through `write_candidate`. | `EditActions.jet:33-243`, `:296-326`; `EditActions02.jet:335`; `TaskActions.jet:38` |
| Caller impact in previews | `"impact":null` in both rename previews. | `QueryActions.jet:262` (project), `:431` (file) |
| Stale guard | Exact string compare of `project_revision` (project) or `revision` (file). Per-file compare-and-swap at write. | `ProjectTransactions.jet:43-46`, `:1341-1369`; `Compiler/JetCanvas/Source/Host/SourceModel.jet:102-118` |
| Digest binding of an apply to its preview | None anywhere. | grep for `preview_digest` / `apply_digest`: no hits |
| Compiler identity reachable from DevServer | No. `jet_cli_compiler_identity()` is in JetCLI and returns `String?`. | `Compiler/JetCLI/Source/CLI/Request.jet:842-846` |

### 0.1 Findings (defects and duplications found while reading)

- **F1 (defect): a project preview is logged as an accepted edit.**
  - `jet_cli_dev_canvas_project_transact` calls `canvas_host_project_answer(state, taken, true, …)` for every `Ok` answer, including `preview:true` (`Compiler/JetCLI/Source/CLI/CanvasDev.jet:337-341`).
  - `canvas_host_project_answer` then records `status:"accepted"` (`Compiler/JetCanvas/Source/Host/CanvasEdit.jet:189-194`).
  - The single-file path skips the receipt only for the `preview_` op prefix (`CanvasEdit.jet:171-175`), and its doc comment says "a preview writes nothing and keeps no receipt" (`:167-170`).
  - Result: shared history (#6911 c8) shows a preview as an accepted transaction.
- **F2 (defect): a single-file rename receipt over-claims.**
  - `apply_rename` edits only definitions and references whose `module_path == module_path` (`EditActions.jet:340-349`).
  - `record_canvas_rename` records as renamed **every** `definition_facts` row whose `fact.name == from`, in any module (`EditActions.jet:373-376`).
  - `jet review` reads that receipt and aligns same-named declarations in other modules as renames they never underwent.
  - `record_project_rename` filters by `rename_sources_own` (`ProjectTransactions.jet:1396-1400`), so the two DevServer writers disagree.
- **F3 (I8): four builders of one rename op.**
  - The builders are `record_canvas_rename` (`EditActions.jet:363-391`), `record_project_rename` (`ProjectTransactions.jet:1386-1421`), `lsp_rename_semantic_op` (`Compiler/JetLSP/Source/LSP/Navigation.jet:699-706`) and the codemod log writer (`Codemod.jet:1769`).
  - The `after` identity is built two ways. The Canvas writers concatenate the string `"{fact.module_path}.{to}"`. LSP calls `semindex_renamed_identity(fact, to)`. For nested members these may differ; this was not probed in this review.
  - D-DEVR-SEMID1=A requires every toolchain-executed refactor to record its semantic op, so four builders are four chances to record the same refactor differently.
- **F4 (I8): five preview shapes.** `jet.canvas.preview` (`ActionResponses.jet:111-113`), `jet.canvas.action` preview (`:115-118`), `jet.canvas.project.edit` with `writes:"preview_only"` (`:221-225`), `preview_rename` query diffs (`QueryActions.jet:262, 431`), and LSP `jet.signature-change-preview/v1` / `jet.refactor-receipt/v1` (`SignatureChange.jet:357-560`, `ExtractInline.jet:671-746`). c15 must not add a sixth shape (§2.5).
- **F5 (I8, existing, maps to #6911 c3): two multi-file commit mechanisms.** One is DevServer's in-memory rollback (`ProjectTransactions.jet:1329-1369`), which is not crash-safe. The other is the CLI's journaled commit with recovery and undo (`Compiler/JetCLI/Source/CLI/SourceTransaction.jet:149, 235, 299, 485`).
  - `Docs/Spec/Reference/canvas-protocol.md:156-158` claims a publish seam that "writes synced temporary files, atomically replaces changed files". `source_replace_if_unchanged` (`SourceModel.jet:118`) does read-compare-replace with no OS lock. Whether it fsyncs a temporary file was **not verified** here.
- **F6 (I8): two ways to spell "preview".** One is the `preview_*` op-name prefix; the other is the `preview` boolean (`ProjectTransactions.jet:1223`). The single-file host checks only the prefix (`CanvasEdit.jet:172`).
- **F7 (weak fallback).** `BuildExecute.jet:1179` falls back to `sha256(read_bytes(executable) !! [U8]{})`, so an unreadable executable hashes as the empty string. c15 must not copy the `!! [U8]{}` part (§2.3).

## 1. Prior art and what Jet takes from it

These sources are from memory, not fetched this session. Their API names are well known, and the design leans only on the cited behavior.

| System | Mechanism | Jet takes | Jet rejects |
|---|---|---|---|
| **Roslyn** `Workspace` / `Solution` (docs.microsoft.com, `Microsoft.CodeAnalysis.Workspace.TryApplyChanges`, `CodeAction.GetPreviewOperationsAsync`, `PreviewOperation`, `ApplyChangesOperation`) | Every analysis runs on an immutable `Solution` snapshot. A refactoring returns a new `Solution`. `TryApplyChanges(newSolution)` returns false when the workspace's current solution is no longer the one `newSolution` forked from. Preview and apply are separate operations computed from the same code action. | Snapshot-in, snapshot-out with no disk access during analysis. An apply that **fails closed on a moved base**. One action computes both its preview and its apply. | The version check is a reference identity inside one process. An agent across HTTP needs a content digest instead. |
| **rust-analyzer** (`ide::Analysis` over salsa, `AnalysisHost::apply_change`, `ide_db::source_change::SourceChange`, `ide-ssr`) | An in-memory VFS overlay holds unsaved text. Every IDE query runs on an `Analysis` snapshot that is canceled when the host changes. SSR returns a `SourceChange` and the client applies it. | Overlay-first analysis. A canceled or stale snapshot never produces a result. Edits are values, not side effects. | The edit goes to the client with no server re-check at apply. That is acceptable for editors but not for unattended agents. |
| **clang** `tooling::AtomicChange`, `applyAtomicChanges`, `Replacements`, `clang-apply-replacements` | Each change carries key, file path and replacements. The merge detects overlapping replacements and refuses conflicts. YAML replacement files are applied as a batch. | A multi-file edit is one atomic value with conflict refusal. | Offsets are bound to no base hash, so a moved file silently mis-applies. That is the exact failure c15 forbids. |
| **Sorbet LSP** (`LSPTypechecker`, slow path / fast path, epoch-based cancellation, documented in sorbet.org "LSP" and the "Sorbet LSP architecture" blog posts) | Every typecheck result is tagged with the epoch of the edits it saw. A newer edit cancels the slow path, and stale results are discarded rather than shown. | A result is bound to the input generation that produced it. A preview's digest is that tag made portable. | — |
| **LSP 3.17** `VersionedTextDocumentIdentifier`, `WorkspaceEdit.documentChanges`, `changeAnnotations` with `needsConfirmation`, `workspace/applyEdit` | The client applies a versioned edit and refuses it when the document version moved. Annotations let the client show a confirmation preview. Unopened files carry `version: null`. | Versioned `documentChanges`, already used by `SignatureChange.jet:538-553` and `Navigation.jet:691`. Use `changeAnnotations` with `needsConfirmation` to carry the preview summary where the client advertises `changeAnnotationSupport`. | `version: null` binds nothing. The residual race is disclosed in §4 A9. |
| **Terraform** `plan -out` / `apply PLAN` | A saved plan records the state lineage and serial. `apply` refuses a "stale plan" when state moved. | The closest operational precedent: an artifact binds to the world it was computed against, and apply refuses with a named reason. | Terraform's plan is the full artifact. Jet binds a digest and recomputes the plan, which keeps the protocol small (§4 A3). |
| **HTTP preconditions** (RFC 9110 §13.1.1 `If-Match`, status 412), **Kubernetes** `resourceVersion`, **git** `--force-with-lease` | Optimistic concurrency: write only if the base you saw is still current. | Jet already uses it (`project_revision`, compare-and-swap writes). c15 widens what "base" covers. | — |
| **Unison** content-addressed definitions | A rename is metadata, so a diff never sees remove plus add. | The same goal via recorded ops (stage 1 of the companion review's correspondence). | Content addressing as storage. Jet source is text-first (the ratified Canvas source-control model, option A). |

## 2. Design

### 2.1 One engine, reached through a seam that already exists

The companion review places the engine at `Compiler/JetImpact/Source/Impact/SemanticDiff.jet`, as a pure `semantic_diff(base: SemanticSnapshot, head: SemanticSnapshot, options)`. JetImpact is below both JetLSP and JetDevServer. c15 adds **no** second engine and **no** trait method that calls back into the CLI.

The pipeline for one preview:

```text
ProjectChange[] (before, after)   ← the op's deterministic plan (existing code)
     │
     ├─ base snapshot = checker.check(entry, overlays = every change's `before`)   (pins the exact bytes validated, never re-reads disk)
     ├─ head snapshot = checker.check(entry, overlays = every change's `after`)    (the validation check, reused, so no extra compile)
     ├─ pending ops   = [rename op from the one builder (F3)]                       (in memory; never read from .jet/codemods)
     ▼
semantic_diff(base, head, {recorded_ops: pending ++ on-disk ops})                    (JetImpact, the same call `jet review` makes)
     ▼
semantic_diff_json / semantic_diff_text                                              (JetImpact renderer, the same one `jet review` uses)
     ▼
EditPlan{base, closure, changes, ops, compiler} → jet_driver_edit_plan_digest        (JetDriver, one function)
```

- **Snapshot builder.** There is one builder, `lsp_semantic_snapshot(checked: LSPChecked, compiler_identity: String?) -> SemanticSnapshot`, in a new file `Compiler/JetLSP/Source/LSP/Snapshot.jet`. JetLSP already depends on `jet_impact`.
  - It reads `LSPChecked.index` and `LSPChecked.modules`, one `(physical path, sha256 of source)` input per module. It sets `closure` to `complete` only when the check loaded every imported module. Otherwise it is `entry_only`, or `unknown` when there is no index.
  - The CLI's `jet review` builds its snapshot from its own loader (`Review.jet:350-424`). The two loaders differ: review uses `JetDriverCompileMode.Doc` with gate-ledger capture, while `JetCLILSPChecker.check` uses keep-going and `doc_core_on_demand` (`Compiler/JetCLI/Source/CLI/LSP.jet:27-197`).
  - An **agreement test** (§7, B1-N7) therefore proves that a preview's v3 payload equals `jet review base.jet head.jet` run on the same bytes, with path fields normalized. Should it ever fail, the fix is one loader, not tolerance.
- **No disk access.** Both snapshots come from overlays.
  - `jet_cli_prepare_overlays` replaces walked files and adds absent `.jet` files under the root (`Request.jet:3219`).
  - It **refuses** a non-source overlay outside the root unless `ignore_outside_overlays` is set.
  - So a transaction that edits a `workspace.jet` or `env.jet` above the package root cannot be snapshotted. That case yields the explicit status `unavailable` with reason `overlay_outside_root` (§2.4). It never yields an empty diff, and it never silently reads the disk copy.
- **Authority band.** `LSPChecked` carries **no GateLedger** (`Compiler/JetLSP/Source/LSP/Check.jet:33`). If v3's `checked_behavior` includes an authority facet (today's `jet_cli_review_authority_diff`), the snapshot must carry it. This is amendment M3 to the companion review (§6): `SemanticSnapshot` gains the ledger facts, and `LSPChecked` exposes them, or the facet is marked `unknown_and_incomparable` in previews. It must never be silently absent.

### 2.2 Pending semantic intent

- Today `jet review` reads recorded ops only from disk (`SemanticOps.jet:82-120`). A rename's receipt is written only **after** apply: `ProjectTransactions.jet:1231-1235` and `EditActions.jet:357`.
- So a previewed rename would align as `removed` plus `added`, a false `public_contracts` break.
- The preview therefore passes the would-be op as an engine input. This is amendment M2 (§6): `semantic_diff` takes `recorded_ops` as data, and the op type moves down from JetCLI's `JetCLISemOp` into JetImpact or JetSemIndex.
- **One builder (closes F2 and F3).** A single function produces the op from `(index_before, def set, to)`.
  - It is `lsp_rename_semantic_op`'s logic: `semindex_renamed_identity`, filtered to the modules actually edited.
  - Its canonical bytes are (a) digested, (b) passed to the engine in preview and (c) written verbatim into the receipt at commit.
  - The DevServer copies in `EditActions.jet:363-391` and `ProjectTransactions.jet:1386-1421` become thin writers of that op.
  - `Codemod.jet:1769` migrating to it is a follow-up criterion (P3), which D-DEVR-SEMID1=A already requires. It is not required for c15.

### 2.3 The digest

One function in a new file, `Compiler/JetDriver/Source/EditPlan.jet`, beside `jet_driver_apply_edits` (`Compiler/JetDriver/Source/FixEngine.jet:13`). JetDriver is reachable from JetCLI, JetLSP and JetDevServer, and from the runner #7007 needs.

```text
JetDriverEditChange: { path: String  /* project-relative */, before: String? /* source_revision or None = absent */, after: String? /* None = deleted */ }
JetDriverEditPlan: {
  base_kind: String           // "project" | "file"
  base_revision: String       // ProjectContext.project_revision, or source_revision(entry)
  closure_revision: String?   // sha256 over the sorted (path, digest) head-snapshot inputs; None when no snapshot
  op: String                  // the transaction op name
  changes: [JetDriverEditChange]
  semantic_ops: [String]      // canonical op JSON from the one builder, in order
  compiler_identity: String
}
jet_driver_edit_plan_digest: fn(plan: JetDriverEditPlan) -> String JetDriverEditPlanError!   // "sha256-<64 hex>"
```

**Encoding.** The input is the domain tag `jet.edit-plan/v1\n`, then every field in the fixed order above as `<decimal byte length>:<bytes>\n`. An optional field becomes `-\n` when absent, which is distinct from `0:\n` (empty). A list is written as its count, then its items.
- `changes` is sorted by `path` bytes. A duplicate `path` is refused with `Err`. Sorting makes the digest independent of the order in which an op emitted its changes.
- Length prefixes kill the boundary collision that `project_revision_from_files` has today: it concatenates `"path\nrevision\nkind\n"` with no length prefix (`Compiler/JetDevServer/Source/Canvas/ProjectScan.jet:416`).

**Field rationale.**
- **`base_revision`** is the existing stale-guard value, so c6's "one revision everywhere" holds.
- **`closure_revision`** is the head closure: every module the head check loaded, edited or not.
  - It catches a change to an imported file, or a path dependency outside the project, that alters the reviewed meaning without touching `project_revision`.
  - It is taken from the head check that validation **already runs** (`validate_project_rename_overlay`, `ProjectTransactions.jet:1309`; `normalize_and_validate_project_changes`, `:1286`), so the apply adds no compile. Attack A4 explains why the head is used, not the base.
- **`op` and `semantic_ops`** make the edit set include intent, not just bytes. A hand edit and a rename that produce equal bytes differ in the receipts they write and in how review aligns them.
- **`compiler_identity`** comes from a new **defaulted** trait method `compiler_identity: fn(self) -[FS, Env]> String? { None }` on `LSPChecker` (`Check.jet:101-108`).
  - The default returns `None`, so the 15 test fakes under `Compiler/JetLSP/Tests/LSP/` compile unchanged.
  - `JetCLILSPChecker` implements it as `jet_cli_compiler_identity()`, falling back to the sha256 of the executable's bytes (the `BuildExecute.jet:1179` precedent), and returns **None** when the executable cannot be read (F7).
  - With `None`, the preview answers `"apply_digest": null, "unbound_reason": "compiler_identity_unknown"`, and a bound apply is impossible. It never digests an empty string.
- **Explicitly excluded:** `client_id`, timestamps and the `preview` flag itself. They do not change the effect, and including them would make retries spuriously stale.

**What the digest is not.** It is a freshness and integrity binding between a preview and its apply. It is **not** authentication, a MAC or an authorization token. Anyone who can call the API can preview and then apply. The trust boundary stays the Canvas session secret and the `canvas.source_edit:project` authority. This text goes into `canvas-protocol.md`.

### 2.4 Preview and bound-apply flows

**Preview** (project transaction or single-file edit with preview requested):
1. The existing decode and stale checks run: `ProjectTransactions.jet:35-49` and `EditActions.jet:33-…`. The transaction modules keep owning them (c10, c11).
2. The op computes `changes`, using the existing per-op code.
3. Validation runs (format and check). An ill-typed head is refused **before** any review is attempted, exactly as today.
4. The base snapshot is taken from the `before` overlays. If the base does not check clean, v3 cannot compare it, and the result is `review: {"status":"unavailable","reason":"base_does_not_check"}`.
5. `semantic_diff` and the renderer run, and the plan digest is computed.
6. The answer is the existing response shape plus one `semantic_preview` object (§2.5). Nothing is written: no source file, no `.jet/codemods` receipt, no accepted history receipt (fixes F1).

**Bound apply** (the same request plus a `preview_digest` field, whose name is subject to O1):
1. Steps 1–3 above. The validation's head check is kept.
2. Build the plan and recompute the digest.
   - The head-closure input comes from step 1's head check.
   - The base snapshot is **not** recompiled. `base_revision` plus `closure_revision` bind it: a base can change only through project files or closure inputs, and both are digested.
3. If the digest differs, refuse with `kind:"stale_preview"` and **zero writes**. The refusal reports the server's *current* plan components (`base_revision`, `closure_revision`, per-file `before`/`after`, `compiler_identity`), so the client can name the difference against its saved preview. Like #7007 c3, it "refuses, naming the difference".
   - The host records a `refused` receipt. `jet_cli_dev_canvas_project_transact` already does this for every `Err` (`CanvasDev.jet:333-336`).
4. Otherwise commit through the existing `write_project_changes_with_rollback` (`ProjectTransactions.jet:1329-1369`), which re-reads the context, re-checks the revision and compare-and-swaps every file. Then write the rename receipt from the same op bytes that were digested.
5. **Replay** of the same digest after a successful apply fails at step 3, because `base_revision` moved. This is tested.

**Unbound apply** (no digest): byte-identical to today. This keeps c12 true and keeps the Canvas UI's drag-to-edit path cheap.

**Unavailable review is explicit, never empty** (#6921 c4). The `review` member is either the v3 payload or `{"status":"unavailable","reason":R}`. `R` is one of `base_does_not_check`, `overlay_outside_root`, `no_semantic_index`, `host_has_no_review` and `compiler_identity_unknown`. An unavailable review still returns the text diff, and still issues a digest when identity is known, with `closure_revision: null`, because the digest binds exactly what was previewed. The digest is then weaker, and the answer says so: `"binding":"project_revision_only"`.

### 2.5 One output for CLI, LSP and agents

There is no sixth preview shape (F4). Every existing preview answer gains **one** member, `semantic_preview`, produced by one function in `Compiler/JetDevServer/Source/Canvas/EditPreview.jet`. LSP calls the same JetImpact renderer through the same plan type.

```json
"semantic_preview": {
  "schema": "jet.edit-preview/v1",
  "binding": "closure" | "project_revision_only",
  "plan": {"base_kind":"project","base_revision":"sha256-…","closure_revision":"sha256-…"|null,
           "op":"rename_function","changes":[{"path":"Source/a.jet","before":"sha256-…","after":"sha256-…"}],
           "semantic_ops":[{…the receipt op…}],"compiler_identity":"jet@…"},
  "review": { …the jet.review/v3 payload, byte-identical to `jet review --json`'s `review` member… }
          | {"status":"unavailable","reason":"base_does_not_check"},
  "apply_digest": "sha256-…" | null,
  "unbound_reason": null | "compiler_identity_unknown"
}
```

- **Text form.** `semantic_diff_text` (JetImpact) renders the review for the CLI. The Canvas UI renders from the JSON. Agents read the JSON. There is one renderer for each form, owned by JetImpact (amendment M1).
- **CLI.** The surface is ballot O1. The recommendation reuses `jet inspect codemod`'s existing `plan` / `apply` pair (`Codemod.jet:194-203`): `plan` emits `semantic_preview`, and `apply` takes one option requiring a digest. A refused CLI apply needs a **new registered diagnostic code** with what/why/fix text and a UI snapshot (I4). It must not reuse a generic IO code for a new meaning.
- **LSP preview** has two parts.
  - (a) `jet.signatureChangePreview` and `jet.refactorReceipt` gain `semantic_preview`, computed through the same `lsp_semantic_snapshot`, engine and digest.
  - (b) `textDocument/rename` attaches one `changeAnnotations` entry with `needsConfirmation: true` and a one-line summary taken from the v3 caller partition. It does so **only** when the client advertises `workspace.workspaceEdit.changeAnnotationSupport`. This is standard LSP and adds no new command.
- **LSP bound apply** is ballot O4, because it needs a new `executeCommand` name that re-verifies the digest and then issues `workspace/applyEdit`.

### 2.6 Single-file edits: one commit point

c15 covers "overlay edits", which are the single-file Canvas ops. Today ~30 op handlers each end in `write_checked_source` / `write_candidate` (`EditActions.jet:296-326`, `EditActions02.jet:335`, `TaskActions.jet:38`), so no op can be previewed without being written.

The refactor:
- Every handler returns a value instead of writing: `CanvasCandidate{path, before, after, semantic_ops: [String]}`, or an answer for no-op paths.
- `apply_edit_transaction` (`EditActions.jet:33-243`) is the **only** caller of `write_candidate`. It either previews (§2.4) or commits and then writes the receipt.
- This is pure refactoring until O2 decides how a single-file request asks for a preview. The existing three `preview_*` ops route through the same point and keep their answer bytes, so c12's proof stays green.

## 3. Cost

A preview runs the validation check (as today), plus one base check, plus the engine, plus any witness re-checks (companion review §2.4). That is roughly 2× today's preview compile. A bound apply adds **no** compile over today's unbound apply.

- Workers record wall time and peak memory with `jet perf`, once for a 1-file and once for a 20-file project rename. These are records, not gates; this is an architectural criterion.
- A follow-up may cache the base snapshot by `(project_revision, compiler_identity)` in the dev-server state. It is not part of c15.

## 4. Adversarial critique

| # | Attack | Answer |
|---|---|---|
| A1 | "v3 doesn't exist, so c15 is unbuildable." | The plumbing (waves A and B) lands against the engine function. c15's *closure* waits for #6921 c19, and the card stays open until then. Nothing about the v2 renderer is copied into DevServer in the meantime. |
| A2 | "Put a `review` method on `LSPChecker` and let the CLI host run its own loader. That reuses `jet review` exactly." | It does reuse the loader exactly, but it inverts the dependency through a trait whose only real implementer is the CLI. LSP-only hosts and test fakes would get a permanently-unsupported preview. And it relies on the engine staying in JetCLI, which the companion review rejects. With the engine in JetImpact, the existing `check` seam is enough. The agreement test (B1-N7) is the price, and it is cheaper than a second host contract. |
| A3 | "Bind the client-supplied plan instead of recomputing it (Terraform style)." | That would trust the client's bytes, and the server would have to re-validate them anyway. Recomputing is deterministic (§7 A1-T2 proves the same request on the same base gives the same digest twice) and keeps the request small. If an op is ever non-deterministic, the digest mismatch fails closed. That is the right failure. |
| A4 | "`base_revision` in the criterion means the edited file's revision. Binding the closure goes beyond the text." | Not beyond it: it is what "stale … fail closed" requires. A preview's caller-impact claims depend on imported modules. If those change, a digest over the edited file alone would still accept the stale apply. The head closure is used because the apply already compiles the head. Base-closure binding would cost an extra compile and adds nothing: any base change shows up either in `project_revision` or in a head input, since unchanged base modules *are* head modules. |
| A5 | "Previews double compile cost; Canvas live preview will lag." | The cost is recorded, not gated (§3). An unbound apply is unchanged. Caching is a follow-up. A rename preview with "impact": null is today's state and exactly what c15 exists to replace. |
| A6 | "The overlay path refuses outside-root manifests, so workspace edits can't be previewed." | True. Those cases return the explicit `unavailable` status with `overlay_outside_root` and keep their text diff. Setting `ignore_outside_overlays` would silently review the *disk* copy, which is a lie, so it is not used. |
| A7 | "The rename op in the preview could differ from the one written at commit." | One builder, and the same bytes in both. A2-T and B2-N tests compare the receipt file's op bytes with `semantic_preview.plan.semantic_ops`. |
| A8 | "Between the digest check and the write, a file can change." | For project files, `write_project_changes` re-reads the context and compare-and-swaps each file (`ProjectTransactions.jet:1341-1369`), giving a conflict plus in-memory rollback. Two gaps remain. (1) A closure input outside the project can change in that window. It is accepted, the window is milliseconds and the gap is disclosed. (2) The in-memory rollback is not crash-safe (F5, owned by c3). |
| A9 | "LSP can't fail closed: the client applies the edit." | Correct, and disclosed. Today's protection is versioned `documentChanges` plus the `-32801` refusal for stale `documentVersions` (`SignatureChange.jet`). Unopened files carry `version: null` and are unbound. A real bound apply over LSP needs O4's server-side command. |
| A10 | "Fallback identity by executable hash makes every dev rebuild 'stale'." | Intended. A different compiler may review differently. A mismatched identity sends the companion engine's `checked_behavior` band to C6 anyway (companion §2.5). |
| A11 | "Is the digest a security feature?" | No (§2.3). Saying so prevents a later reviewer from treating it as authorization. |
| A12 | "#7007 builds preview/apply-PLAN/refuse-if-changed for program effects. Is this a second mechanism?" | Same concept, different subject. Under I8 the **binding primitive** must be one, so #7007 should reuse `JetDriverEditPlan`'s encoding discipline (domain tag, length prefix, identity), or the two should share a generic plan-digest helper in JetDriver. Proposed criterion P5. |
| A13 | "Adding `semantic_preview` and `preview_digest` changes the Canvas protocol, against the verified c12." | c12 states that existing names, fields and errors are *unchanged*. Additive members change none of them, and absent fields keep exact old bytes; B2-N1 proves it. Deleting the `preview_*` op names *would* contradict c12's verified text, so that is ballot O2, not a worker choice. |
| A14 | "An error-bearing base (an already-broken project) blocks every preview." | Only the semantic part is blocked. The text diff and transaction still work, with an explicit `base_does_not_check`. The companion review's witness design (§2.4) requires a clean head, not a clean base. Whether v3 can compare against a broken base is the companion's call. Until it decides, the preview reports `unavailable`. |
| A15 | "Previewing every single-file op requires a request flag, which is new protocol." | Yes, hence O2. Wave A's commit-point refactor is behavior-preserving and lands regardless. |

## 5. Owner ballots

None of these is a language-syntax ballot.

- **O1. CLI and agent surface for preview and bound apply.**
  - A: `jet inspect codemod plan` emits `semantic_preview`, and `jet inspect codemod apply` takes one option that requires a digest. A refusal is a new registered diagnostic code. No new command. **Recommended.**
  - B: a `jet review` edit-preview mode that takes a transaction request file. This puts a transaction concern into a comparison command. It also cuts against D-DEVR-REVIEW1=A, which ratified `jet review` as one verdict over a base ref: a pending transaction is not a ref, so B would need that ruling amended.
  - C: no CLI. Agents use the `jet dev` machine API only. This fails c15's "serves CLI" reading.
  - Also on this ballot: the field names `semantic_preview`, `apply_digest`, `preview_digest`, the refusal kind `stale_preview`, and the schema name `jet.edit-preview/v1`.
- **O2. One spelling of "preview" for Canvas requests.**
  - A: the `preview` boolean for every op. The `preview_*` op names are deleted with all callers (web client, `Tools/CanvasTest/`, `canvas-protocol.md`). This needs the owner because it contradicts the verified text of #6911 c12. **Recommended** (I8).
  - B: a `preview_` op-name variant for every op.
  - C: keep both. This violates I8.
- **O3. Must agents bind?**
  - A: binding is optional for every client. Agent skills instruct bound apply. **Recommended.** The unbound path keeps its `project_revision` guard, the stale transaction guard D-CANVAS-SCM1=A ratified, so the fallback is already-ratified behavior.
  - B: the machine API refuses unbound applies from non-UI clients. That needs a client-kind field, which is more protocol.
- **O4. LSP bound apply.**
  - A: preview only (`semantic_preview` in existing commands, `changeAnnotations` on rename). **Recommended now.**
  - B: a new `executeCommand` that re-verifies the digest and then sends `workspace/applyEdit` from the server.
- **Dependency on the companion review's ballot B3** (`jet review` v3 command shape). The embedded `review` payload is exactly what that ballot ratifies. Because v3 changes the projection D-DEVR-REVIEW1=A and D-BIG-REVIEWORIGIN1=A ratified, that ballot must cite both. No separate decision is needed here.

## 6. Required amendments to the companion review (#6921)

The orchestrator applies these when it lands that review; workers do not edit it.

- **M1. The renderer lives in JetImpact.** `semantic_diff_json` and `semantic_diff_text` go in `Compiler/JetImpact/Source/Impact/SemanticDiffRender.jet`. `Review.jet` wraps the JSON in its `jet.status/v1` envelope and prints the text. Otherwise DevServer and LSP must grow a second v3 renderer (I8).
- **M2. Recorded ops are an engine input.** The op type moves down from `JetCLISemOp` (`SemanticOps.jet`) to JetImpact or JetSemIndex. `semantic_diff` takes `recorded_ops`. Reading `.jet/codemods` stays a CLI and DevServer caller concern.
- **M3. Authority facts travel in the snapshot.** Either `SemanticSnapshot` carries the gate-ledger facts and `LSPChecked` exposes them, or the authority facet is `unknown_and_incomparable` for snapshots built from `LSPChecked`. It is never silently absent.
- **M4. Hand over the "DevServer hook" file row.** Its §7.1 rows assign `ProjectTransactions.jet` and `QueryActions.jet` to its W2 for a "c15 hook only". Those files move to this review's B2 brief, so two writers never share them.

## 7. Cutover and implementation plan (binding)

### 7.1 Files

| File | Change | Worker |
|---|---|---|
| `Compiler/JetDriver/Source/EditPlan.jet` (new) | `JetDriverEditChange`, `JetDriverEditPlan`, `JetDriverEditPlanError`, `jet_driver_edit_plan_digest`, canonical encoder | A1 |
| `Compiler/JetDriver/Tests/EditPlan.jet` (new) | Unit tests | A1 |
| `Compiler/JetLSP/Source/LSP/Check.jet:101-108` | Defaulted `compiler_identity` on `LSPChecker` | A2 |
| `Compiler/JetCLI/Source/CLI/LSP.jet:27-197` | `JetCLILSPChecker.compiler_identity`: identity, else executable sha256, else None | A2 |
| `Compiler/JetCanvas/Source/Host/CanvasEdit.jet:167-195` | No receipt for a preview answer (fixes F1). The preview test reads the engine answer's `preview`/`writes`, not the op prefix. | A2 |
| `Compiler/JetCLI/Source/CLI/CanvasDev.jet:299-344` | Doc comments match the fixed receipt rule. No logic change beyond what the host fix needs. | A2 |
| `Tools/CanvasTest/run.jet:158-166`, `Tools/CanvasTest/EditScenarios.jet` | New mode `native-preview-history` (wave A). Later waves add modes in sequence, never concurrently. | A2 |
| `Tests/Cases/CanvasCLILifecycle/jet_dev_canvas_project_preview_keeps_no_receipt.case` (new) | Negative case for F1 | A2 |
| `Compiler/JetDevServer/Source/Canvas/EditActions.jet:33-243, 293-391` | One commit point. Handlers return `CanvasCandidate`. `record_canvas_rename` filtered to the edited module (fixes F2). | A3 |
| `Compiler/JetDevServer/Source/Canvas/EditActions02.jet` (the `write_candidate` call at `:335` and its handler) | Return a candidate | A3 |
| `Compiler/JetDevServer/Source/Canvas/TaskActions.jet` (the write at `:38` and its handler) | Return a candidate | A3 |
| `Compiler/JetDevServer/Tests/Canvas/EditActions.jet` | Behavior-preservation and F2 tests | A3 |
| `Compiler/JetLSP/Source/LSP/Snapshot.jet` (new), `Compiler/JetLSP/Tests/LSP/Snapshot.jet` (new) | `lsp_semantic_snapshot` | B1 |
| `Compiler/JetDevServer/Source/Canvas/EditPreview.jet` (new), `Compiler/JetDevServer/Tests/Canvas/EditPreview.jet` (new) | `canvas_semantic_preview`, `canvas_verify_preview_digest`, the one rename-op builder (`canvas_rename_op`, which delegates the identity to `semindex_renamed_identity`) | B1 |
| `Compiler/JetDevServer/Source/Canvas/ProjectTransactions.jet:35-63, 1207-1243, 1286-1327, 1386-1421` | Preview through `EditPreview`; bound apply; validators hand back the head check; receipt from the one op | B2 |
| `Compiler/JetDevServer/Source/Canvas/ActionResponses.jet:111-118, 221-233` | `preview_ok`, `canvas_action_preview_ok` and `project_edit_ok_with_audit` take a `semantic_preview: String` fragment (empty = omit, so the bytes are unchanged). New `project_edit_stale_preview(current_plan_json)` and `edit_stale_preview(current_plan_json)`. | B2 |
| `Compiler/JetDevServer/Source/Canvas/QueryActions.jet:234-262, 412-431` | `preview_rename` answers replace `"impact":null` with `semantic_preview` | B2 |
| `Compiler/JetDevServer/Tests/Canvas/ProjectTransactions.jet`, `Compiler/JetDevServer/Tests/Canvas/QueryActions.jet` | Negative tests | B2 |
| `Tools/CanvasTest/run.jet`, `Tools/CanvasTest/EditScenarios.jet`, `Tests/Cases/CanvasCLILifecycle/*.case` (new cases) | End-to-end bound-apply cases | B2 |
| `Docs/Spec/Reference/canvas-protocol.md:108-160` | `semantic_preview`, the digest's meaning and non-meaning, `stale_preview`. Correct the publish-seam claim at `:156-158` to what the code does. | B2 |
| `Compiler/JetDevServer/Source/Canvas/EditActions.jet` (commit point only), `EditActions02.jet`, `TaskActions.jet` | Single-file preview and bound apply through `EditPreview` (after ballot O2 is ratified for the request flag) | B3 |
| `Compiler/JetLSP/Source/LSP/SignatureChange.jet:357-560`, `ExtractInline.jet:671-746`, `Navigation.jet:614-706`, `Commands.jet:80-91` | `semantic_preview` in the two commands. Rename `changeAnnotations`. `lsp_rename_semantic_op` calls the one op builder's identity logic. No new command unless O4 = B. | C1 |
| `Compiler/JetCLI/Source/CLI/Codemod.jet:194-203, 1769` | O1 = A: `plan` emits `semantic_preview`, and `apply` requires a digest when the option is given; new diagnostic code plus UI snapshot in `Compiler/Prelude/Diagnostics.jet` and `Tests/UI/` | C2 |
| `Docs/Spec/Reference/cli.md` | The O1 surface | C2 |
| `Examples/…` (path chosen per `Docs/Spec/Contributing/examples.md`) | I5: an executable example with a golden showing a preview, then a stale-refused bound apply. Only possible once O1 gives a CLI surface. | C2 |

**Deleted copies:**
- The DevServer rename-op target loops (`EditActions.jet:372-376`, `ProjectTransactions.jet:1395-1400`) are replaced by the one builder.
- Both `"impact":null` placeholders in `preview_rename` go.
- If O2 = A, the `preview_*` op names and the prefix test at `ProjectTransactions.jet:1223` and `CanvasEdit.jet:172` are deleted with every caller.

### 7.2 Worker briefs (strictly disjoint)

Common rules for every brief:
- Workers never write to Tower and make no per-worker compiler builds.
- They run only filtered tests: `jet test Compiler --profile cases --filter <name>`, or the package unit test file.
- The orchestrator owns the batch build (`jet build --profile dev Compiler -- --rebuild-core`) and the close gate (`jet check --keep-going`, `jet test Tests/Guards`). AGENTS.md names a `guards` profile of `jet test Compiler`, but `Compiler/package.jet` has no `guards` profile; A19 of `Docs/Audits/2026-12-14-corelib-peer-gaps-review.md` records the mismatch.
- No decision IDs or card numbers in source or tests.

Scheduling: at most 3 workers at once.
- Wave A (A1, A2, A3) runs on disjoint files now.
- Wave B (B1, B2) runs after the companion engine and M1–M3 land. Brief B3 follows brief B2, once ballot O2 is ratified.
- Wave C runs after the companion W1's edits to `SignatureChange.jet` land and after ballots O1 and O4.
- Tools/CanvasTest files pass from A2 to B2 to B3 strictly in sequence.

**A1 — Digest primitive.** Files: `Compiler/JetDriver/Source/EditPlan.jet` (new), `Compiler/JetDriver/Tests/EditPlan.jet` (new). Touches nothing else.
- Acceptance:
  - A1-T1: a known plan gives a fixed golden digest (`sha256-` plus 64 lowercase hex).
  - A1-T2: the same plan built twice gives an equal digest.
  - A1-T3: shuffling the change order gives an equal digest.
- Negative:
  - A1-N1: a boundary collision: base `"ab"` plus op `"c"` versus `"a"` plus `"bc"` must differ.
  - A1-N2: `before: None` (absent file) versus `before: Val("")`-derived revision must differ.
  - A1-N3: a duplicate change path gives `Err`.
  - A1-N4: an empty `compiler_identity` gives `Err`, never a digest.
  - A1-N5: changing one `semantic_ops` byte, or `op`, changes the digest.
  - A1-N6: `closure_revision: None` versus `Val(x)` must differ.

**A2 — Identity seam and preview-history defect.** Files: `Compiler/JetLSP/Source/LSP/Check.jet:101-108`, `Compiler/JetCLI/Source/CLI/LSP.jet:27-197`, `Compiler/JetCanvas/Source/Host/CanvasEdit.jet:167-195`, `Compiler/JetCLI/Source/CLI/CanvasDev.jet:299-344`, `Tools/CanvasTest/run.jet`, `Tools/CanvasTest/EditScenarios.jet`, `Tests/Cases/CanvasCLILifecycle/jet_dev_canvas_project_preview_keeps_no_receipt.case` (new).
- Acceptance:
  - A2-T1: every existing `Compiler/JetLSP/Tests/LSP/*` fake compiles unchanged, which proves the default method works.
  - A2-T2: with `JET_COMPILER_IDENTITY=x`, `JetCLILSPChecker{}.compiler_identity()` gives `Val("x")`.
  - A2-T3: `CanvasCLILifecycle/jet_dev_canvas_applies_and_refuses_source_transactions` still passes (c8).
- Negative:
  - A2-N1: a project transaction with `preview:true` adds **no** history receipt, and the next real apply adds exactly one `accepted`.
  - A2-N2: a refused project transaction still adds one `refused`.
  - A2-N3: an unreadable executable path makes the identity fallback give `None`, not the sha256 of empty bytes (test the helper, which takes the path as a parameter).

**A3 — Single-file commit point and F2.** Files: `Compiler/JetDevServer/Source/Canvas/EditActions.jet`, `EditActions02.jet`, `TaskActions.jet`, `Compiler/JetDevServer/Tests/Canvas/EditActions.jet`.
- Acceptance:
  - A3-T1: for every op in `apply_edit_transaction`'s dispatch, the answer bytes on a fixture are identical before and after the refactor (golden capture first).
  - A3-T2: the three `preview_*` ops give unchanged answers.
  - A3-T3: a structural grep test asserts that `write_candidate` and `write_source_if_unchanged` have exactly one caller in `Compiler/JetDevServer/Source/Canvas/`, the commit point.
- Negative:
  - A3-N1 (F2): renaming `parse` in module `a`, while module `b` also defines `parse`, writes a receipt whose targets name only `a.parse`.
  - A3-N2: a stale `revision` is refused before any handler runs, with the file bytes unchanged.

**B1 — Snapshot and preview assembly.** Files: `Compiler/JetLSP/Source/LSP/Snapshot.jet` (new), `Compiler/JetLSP/Tests/LSP/Snapshot.jet` (new), `Compiler/JetDevServer/Source/Canvas/EditPreview.jet` (new), `Compiler/JetDevServer/Tests/Canvas/EditPreview.jet` (new).

The API is fixed here so that B2 and B3 can code against it concurrently:

```text
CanvasSemanticPreview: struct { json: String /* the `semantic_preview` member, without key */, plan: JetDriverEditPlan, digest: String? }
canvas_semantic_preview: fn(checker: LSPChecker, entry: String, base_kind: String, base_revision: String, op: String,
                            changes: [ProjectChange], head: LSPChecked?, semantic_ops: [String]) -> CanvasSemanticPreview
canvas_verify_preview_digest: fn(preview: CanvasSemanticPreview, expected: String) -> Bool
canvas_rename_op: fn(index_before: SemIndex, edited_modules: [String], from: String, to: String, files: [ProjectChange]) -> String
```

- Acceptance:
  - B1-T1: base and head overlays produce snapshots whose inputs are the overlay digests, not the disk bytes (write different bytes to disk first).
  - B1-T2: a previewed rename aligns as `renamed`, not `removed`+`added`, through the pending op.
  - B1-T3: `canvas_rename_op`'s identity equals `lsp_rename_semantic_op`'s for top-level functions and for a nested member.
- Negative:
  - B1-N1: a base with a type error gives `review.status:"unavailable"` with `reason:"base_does_not_check"`, and the text diff is still present.
  - B1-N2: a `workspace.jet` change above the root gives `overlay_outside_root`.
  - B1-N3: a checker whose `compiler_identity` is `None` gives `apply_digest:null` and `unbound_reason:"compiler_identity_unknown"`.
  - B1-N4: `semantic_preview` is never `{}` and never has an empty `review`.
  - B1-N5: no file under the project root (including `.jet/codemods`) changes during any B1 test, compared by a directory listing plus bytes before and after.
  - B1-N6: an unchanged imported module edited between two previews changes `closure_revision`.
  - B1-N7 (agreement): for the fixtures in `Tests/Cases/Review/`, the preview's `review` member equals `jet review --json base head`'s `review` member, with path fields normalized.

**B2 — Project transactions, responses, queries, protocol doc, end-to-end.** Files: `ProjectTransactions.jet`, `ActionResponses.jet`, `QueryActions.jet`, their two test files, `Tools/CanvasTest/run.jet`, `Tools/CanvasTest/EditScenarios.jet`, new `Tests/Cases/CanvasCLILifecycle/*` cases, `Docs/Spec/Reference/canvas-protocol.md:108-160`. Field names follow ballot O1; until it is ratified, they are behind no flag and do not ship.
- Acceptance:
  - B2-T1: preview, then bound apply with the returned digest, writes exactly the previewed bytes and the receipt op equals `plan.semantic_ops`.
  - B2-T2: `preview_rename` answers carry `semantic_preview` and no `"impact":null`.
- Negative:
  - B2-N1: an unbound apply's answer is byte-identical to the pre-change golden (c12).
  - B2-N2: a stale base (touched file edited after preview) refuses with `conflict`/`stale_preview`, no bytes change and a `refused` receipt is added.
  - B2-N3: a mutated edit set (same digest, `to` changed) refuses with `stale_preview` and zero writes.
  - B2-N4: a changed compiler identity (preview under `JET_COMPILER_IDENTITY=a`, apply under `=b`) refuses.
  - B2-N5: an edit to a file in the project but outside the edit set refuses.
  - B2-N6: a closure change in an out-of-project path dependency refuses.
  - B2-N7: replaying the digest after a successful apply refuses.
  - B2-N8: an external write between the digest check and the compare-and-swap gives `conflict` and in-memory rollback, with every file back to its pre-apply bytes. Drive it through a test seam in `write_project_changes`, not a sleep.
  - B2-N9: a preview writes no source, no `.jet/codemods` file and no history receipt.
  - B2-N10: an ill-typed head is refused before review, and the answer has no `semantic_preview`.
  - B2-N11: the refusal JSON names the current plan components, not just "stale".

**B3 — Single-file preview and bound apply.** Files: the commit point in `EditActions.jet`, plus `EditActions02.jet` and `TaskActions.jet` only if a handler must hand back its head check. Runs after A3 and B2 land, and after ballot O2 is ratified. Calls `EditPreview` and the `ActionResponses` signatures fixed in §7.1. It does not edit `ActionResponses.jet`.
- Negative:
  - B3-N1: every op with a preview request leaves file bytes and `.jet/codemods` unchanged (a loop over the dispatch table).
  - B3-N2 through B3-N5: the B2-N2 to B2-N7 analogs for `revision`-based edits.
  - B3-N6: if O2 = A, an old `preview_*` op gives the ordinary unknown-op refusal (greenfield), and the guard `Tests/Guards/greenfield.jet` stays green.

**C1 — LSP surfaces.** Files: `SignatureChange.jet:357-560`, `ExtractInline.jet:671-746`, `Navigation.jet:614-706`, `Commands.jet:80-91`, their tests under `Compiler/JetLSP/Tests/LSP/`.
- Negative:
  - C1-N1: stale `documentVersions` still gives `-32801`, with no `semantic_preview`.
  - C1-N2: a client without `changeAnnotationSupport` gets a rename answer byte-identical to today's.
  - C1-N3: a blocked signature change gives `semantic_preview.review.status:"unavailable"` with a reason, never an empty object.
  - C1-N4: a fake checker without identity gives `apply_digest:null`.

**C2 — CLI surface (only after ballot O1).** Files: `Codemod.jet:194-203, 1769`, `Compiler/Prelude/Diagnostics.jet` (one new code), `Tests/UI/` (its snapshot), `Docs/Spec/Reference/cli.md`, the I5 example and its golden.
- Negative:
  - C2-N1: `apply` with a stale digest exits non-zero with the new code and writes nothing (the journal is untouched).
  - C2-N2: `plan` writes nothing.
  - C2-N3: the diagnostics-coverage guard (`Tests/Guards/diagnostics_coverage.jet`) passes.

## 8. Proposed criteria and follow-ups

The orchestrator files these; workers never do.

| # | Gap | Proposed home |
|---|---|---|
| P1 | F1: a project preview is recorded as an accepted history receipt | New criterion on #6911 (closed by A2) |
| P2 | F2: single-file rename receipt over-claims same-named declarations in other modules | New criterion on #6911 (closed by A3) |
| P3 | F3: four rename-op builders; `Codemod.jet:1769` migrates to the one builder (authority: D-DEVR-SEMID1=A) | New criterion on #6911 (the DevServer part is closed by B1/B2; the Codemod part by C2 or a follow-up) |
| P4 | F5: two multi-file commit mechanisms. DevServer rollback is not crash-safe, and `canvas-protocol.md:156-158` overstates it. | Existing #6911 **c3** (atomic refusals). Attach as evidence, not a new card. |
| P5 | A12: #7007 preview/apply-PLAN binding must reuse the JetDriver plan-digest discipline | New criterion on #7007 |
| P6 | M1–M4 amendments to the #6921 review | The orchestrator applies them to that review before landing it |
| P7 | Base-snapshot cache to cut preview cost | Follow-up after c15's measurements; not a gate |

## 9. Closure evidence c15 will need

- B1-N7 (agreement with `jet review` v3), proving one engine.
- B2-N2 to N9 and B3-N1 to N5, proving fail-closed behavior and no disk writes.
- C1 and C2 negatives, proving one output across CLI, LSP and agents.
- A repo-wide `jet check --keep-going` and `jet test Tests/Guards` on the batch compiler, with zero new failures against the last full-suite baseline. Record the command, compiler identity and result for each.
