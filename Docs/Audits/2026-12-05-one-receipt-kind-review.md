# Design note and review: one receipt kind for development acts (#6629)

- **Date:** 2026-12-05
- **Card:** #6629, "One receipt kind: test results, goldens, budgets and API snapshots are receipts with one shape, written by shared Prelude code". The card asks for this note before the build: a design note, plus an adversarial review of how each existing store maps onto the one shape.
- **Base:** commit `f73530c55ea`, the a0.0.47 candidate tree. Every `file:line` below was read from that tree. Line numbers drift: the cutover rows (§6) are keyed to symbols, and their line numbers are only locators.
- **Settled inputs:**
  - **D-ECO-RECEIPT2=A:** one connected receipt per development act.
  - **D-FOUND-RECEIPT1=A:** typed sections on that one receipt, declared by `#Receipt` records.
- **Method:**
  - Read-only.
  - Counts come from `git grep` over the base tree.
  - Nothing was compiled, run or timed, so every cost statement is structural and marked unmeasured.
  - Outside systems are cited from their public documentation and were not re-fetched.

## Verdict

**FAIL for the current build; the design direction passes.**

a1c75056821 ("receipts: one receipt kind with a witness, written by every act", 2026-12-04) built a sound record shape: `JetDriverRunReceipt` v3. It has all five fields the card names, typed sections, record links, and a self-authenticating digest. It also wires `jet test`, `jet budget` and `jet registry publish` to write that shape unasked.

The build does not meet the card, for three reasons:
1. **A second receipt shape is live.** It is `jet-development-receipt-v1` (§3.1), with three writers. The v3 codec's own header says this cannot happen.
2. **The closure leaves out the act's real inputs** (§4, A2). An edited import, golden expectation or budgeted source is "recognised" as the same act, the new outcome is dropped, and `jet status` keeps saying `proven`. That is c5's guarantee, inverted.
3. **Test results still live in a second store**, the profile baseline under `.jet/test/<profile>/` (§3.2). The receipt's `test`, `golden` and `budget` sections carry only the act's exit code. They are labels, not results.

**Process defect, recorded.** a1c75056821 was built while the card was in planning, before any review was in `Docs/Audits`. The repo's own rule is that a design review must pass before any build commit. This note is that review, written after the fact. No further build on this card should land until B1 and B2 (§5) are answered and the §6 rows are accepted.

## 1. The one shape (design note)

### 1.1 The record

`Compiler/JetDriver/Source/Driver/RunReceipt.jet` defines the record:

| Card field | v3 field | Wire |
|---|---|---|
| act | `claim.act` | frame |
| locked closure | `claim.closure` (64-hex SHA-256) | frame |
| content-addressed inputs | `claim.inputs[{path, digest}]`, sorted and unique by path | count frame, then path and digest frames |
| witness | `witness{name, tool}`. It never enters the closure. | two frames |
| outcome | `outcome{status, stdout, stderr, sections}` | status (u32) frame, stdout frame, stderr frame, optional `jet-receipt-sections-v1` extension |
| (lineage) | `consumed` / `produced` `JetDriverRecordLink{kind, artifact_id}` | optional `jet-receipt-links-v1` extension |
| (identity) | `digest` = SHA-256 of the body | final frame |

- The magic is `jet-receipt-v3`. Frames carry an 8-byte length.
- A section is `{name, type_name, schema_digest, payload_digest, bytes}`, where `bytes` is one canonical JSON object. The `#Receipt` record that declares a section supplies its type and schema digest (D-FOUND-RECEIPT1).
- Decoding is strict and fails closed. Trailing bytes, malformed digests and an unauthenticated body are all refused (`jet_driver_run_receipt_decode`).

### 1.2 The writers and readers

- **CLI writer.** `ReceiptStore.jet`, through `jet_cli_receipt_prepare` and `jet_cli_receipt_publish`. Receipts are immutable objects under `.jet/receipts/objects/<closure>`, and the first observation of a closure stands.
- **Unasked acts.** `ActReceipts.jet` (`jet_cli_plan_act`, `jet_cli_act_record`), called from `Host.jet` (`jet_cli_act_receipt`) after the verb returns.
  - Acts that record: `test` (a file or a profile), `budget` (`check`, or an applied `update`), and `publish`.
  - Acts that record nothing: `run`, `build`, `check` and the rest.
- **Program writer.** `Compiler/JetRuntime/Source/ReceiptSections.jet` appends typed section records (`receipt.attach`) next to a receipt the parent names through `JET_RECEIPT_DIR`, `JET_RECEIPT_CLAIM` and `JET_RECEIPT_DIGEST`. `ReceiptSections.jet` in JetCLI decodes them, and `jet_cli_receipt_merge_sections` folds them in.
- **Readers.** `jet status` (`ProjectStatus.jet`) and `core.compiler.receipt(path)` (`Core/Compiler/Compiler.jet`, the `RunReceipt` read view).

### 1.3 What the card's c6 ("shared code on every tier") means here

Two surfaces exist:
- **Acts the CLI records.** These are written by one compiled `jet` binary. The program-under-test's optimize tier never touches the encoder, so "identical across tiers" holds by construction for them. Testing it proves nothing (A4).
- **What a compiled program writes.** This is the only part that runs at the program's tier:
  - typed sections (`receipt.attach`);
  - the production failure receipt that a root stop writes.

  Both live in JetRuntime, so they are shared code on every tier. The production failure receipt is the v1 shape (§3.1).

## 2. Strongest existing solutions

| System | Record | What Jet should take | What Jet already does differently |
|---|---|---|---|
| Nix | `.drv` derivation, plus a realisation keyed by the derivation's output hash | The action identity is the hash of *every* input: sources, builder, environment. Nothing the build can read is outside the hash, because the sandbox enforces it. | Jet's closure is a hand-picked list of manifests (A2), with no sandbox or read-set to keep it honest. |
| Bazel | Action key = digest of command line, environment and input-file digests. ActionResult in the action cache. Build Event Protocol for results. | The input set is the action's *declared* inputs, and paths are *exec-root-relative*. Test results (`test.xml`, `test.log`) are action outputs in the same cache, not a side store. | Jet frames absolute realpaths and the cwd into the closure (A3), and keeps per-test rows in `.jet/test/<profile>/` (§3.2). |
| in-toto / SLSA provenance | One statement: `subject` digests, `predicateType`, a typed `predicate` (buildDefinition{externalParameters, resolvedDependencies}, runDetails{builder, metadata}) | One envelope with typed predicates, which is what D-FOUND-RECEIPT1 adopted. The builder identity sits outside the parameters, as Jet's witness does. | Same split. Jet's `witness` corresponds to `runDetails.builder.id`. |
| Git objects | Content-addressed, immutable, typed by a header | First write wins, and identity is the content. | Same rule: `jet_cli_receipt_publish` never replaces an object. |
| Buck2 | Action digest over declared inputs, with dep files narrowing the inputs to what was actually read | A tool may report its **read set**, and the key is then refined to it. That is the cheap, correct fix for A2. | Absent. |

## 3. Inventory: every receipt-like shape and store

### 3.1 Records with the card's five fields: must be one

| Shape | Home | Writers | Readers | Verdict |
|---|---|---|---|---|
| `JetDriverRunReceipt` v3, `jet-receipt-v3` | `Compiler/JetDriver/Source/Driver/RunReceipt.jet` | CLI acts (`ActReceipts.jet`), comparison history (`ComparisonHistory.jet`), import update (`ImportUpdate.jet`), and through record codecs (`RecordCodec.jet`, `RecordSnapshot.jet`) | `jet status`, `core.compiler.receipt`, record index | **The one shape.** |
| `JetDevelopmentReceipt`, `jet-development-receipt-v1` (tab/hex text; identity frame `jet-development-act-v1`) | `Jetpack/Foundation/Source/DevelopmentReceipt.jet`. Header: "the connected development receipt record ported once from jet_codegen" | (a) Hangar package realization: `Jetpack/Store/Source/Hangar/EntryReceipt.jet` `store_render_receipt`, act `package-realization`. (b) A production root-stop failure: `Compiler/JetRuntime/Source/ProductionReceipt.jet`, which renders the same text, allocation-free, from the `JET_DEVELOPMENT_RECEIPT_*` environment that `Compiler/JetCLI/Source/CLI/ProductionReceipt.jet` sets for `jet run`/`jet dev`, into `.jet/reports/production-<id>/receipt`. A third identity frame, `jet-production-failure-v1`, names that directory. | **None in the tree.** It is write-only: only tests assert its header (`Jetpack/Provider/Tests/NixBuilder.jet`, `Jetpack/Store/Tests/ClosureGraph.jet`, `Tests/Cases/JetpackEngine/connected_receipt_reaches_lock_and_fails_closed_on_corruption.case`, `Tests/Cases/ProductionReceipt/production_failure_receipt_is_canonical_redacted_and_tier_stable.case`). | **Second shape. Cut over (R6–R8).** It breaks c3. `RunReceipt.jet`'s header claims there are "never separate record shapes". |

### 3.2 Stores of development-act results outside the receipt

| Store | Where | What it holds | Maps onto the one shape as |
|---|---|---|---|
| Profile baseline (the card's "#6035 test store") [INFERENCE: the card's number is not traceable in-tree; this is the only per-test result store] | `.jet/test/<profile>/<rows_file>`, written by `TestProfile.jet` (`jet_cli_test_profile…`, lines ~535–620) | Each child run's per-test rows. A test the baseline has passing that now fails, or is gone, fails the profile. It is written on first run or on `-u`. | The `test` section carries the rows. "The baseline" is the receipt that the profile's accepted run produced, named by a `consumed` link from each later run. The directory is deleted (R3). |
| `results` document | the path a profile's `results` setting names (`jet_cli_test_results_write`) | Every run's `KitCaseResult` rows as one document | A **projection** of the receipt's `test`/`golden` sections, written for CI. It may stay as an export, but it is not a store. |
| Child evidence reports | scratch `<index>.bin` (`EVIDENCE_REPORT_ENV`) | A child `jet test`'s evidence, read once by the parent | Transport, not a store. In scope only if a child is ever recorded as its own act. It is not: `jet_cli_plan_act` returns None under `JET_TEST_PROFILE`. |
| Golden expectations | `*.out` / `*.stderr.out` next to the corpus | Expected output | **Inputs**, not results. They must be in the act's closure (A2). The golden *result* is the receipt's `golden` section. |
| API snapshot | `.jet/cache/api/<pkg>.api` (`Publish.jet` ~637) | The published public API. It is committed with the package as the lock fingerprint's input. | The file is an input to later locks. The publish act's `api` section records what was written. One fact, two copies, and the receipt is the record. Acceptable, provided the section copies only the published package's snapshot (A6). |
| Budget history | none | `Budget.jet:7`: a named baseline's history "this `jet` can't read", so it is refused | Unbuilt. When it is built, its history is the chain of `budget` receipts (`consumed` links). No history file. |

### 3.3 Other `*Receipt` records: different facts, out of scope

None of these records a development act's claim (act, closure and inputs together with a witness and an outcome). Each records an artifact's or a protocol's own facts.

- **Compiler:**
  - `JetCLIBuildReceipt` (`BuildVerify.jet`): build-verify artifact facts. It reuses `JetDriverRunReceiptInput`. `build` records no act receipt today. If `build` ever becomes an act, these facts become its `build` section.
  - `JetCLINewAppReceipt`: scaffold file list.
  - `JetCLIReviewReceipt`: review claims.
  - JetDevServer `Receipt` / `LiveReceipt`: swap protocol replies.
  - `TraceReceiptSection` (JetFoundation): a trace carrier, already a section.
  - Prelude `Receipt{name}` (`Compiler/Prelude/Markers.jet`): the `#Receipt` section marker itself.
- **Core:** `BrowserReceipt`, `DBPoolReceipt`, `JobQueueReceipt`, `RealtimeReceipt`, `DeliveryReceipt`, `ServiceUpgradeReceipt`. These are runtime protocol acknowledgements.
- **Jetpack:**
  - `BundleReceipt`: artifact facts beside a bundle.
  - `CacheReceipt`: signed cache admission.
  - `AdmissionReceipt`: publication bytes wrapper.
  - `LeaseReceipt`, `EnvEntryReceipt`, `NixClosureReceipt`: store and Nix protocol records.

  These are different facts. The guard (R9) must not flag them: it keys on the five-field shape and the wire magic, not on the word "Receipt".

## 4. Attacks

- **A1 — two shapes.** Shown in §3.1. Because v1 has no reader, nothing in the tree can tell whether a v1 receipt is valid. The JetpackEngine case's "fails closed on corruption" step checks the lock, not the receipt.
- **A2 — the closure is not the act's inputs (c5 inverted).**
  - The closure is computed by `jet_cli_comparison_input_paths(target)` (`ReceiptIdentity.jet`). Its input list is:
    - the target file;
    - every authority root's `package.jet`, `pkg.jet`, `workspace.jet`, `build.jet` and `.jet/lock`;
    - `.jet/generated`.
  - It does not include:
    - for `jet test f.jet`: the modules `f.jet` imports;
    - for `jet test --profile p`: every test file, every golden expectation, every source;
    - for `jet budget`: the budgeted sources;
    - for `publish`: the package sources.
  - `jet_cli_act_record` then returns the existing receipt when `jet_cli_receipt_lookup` finds the same closure, and records nothing.
  - Reproduction, by reading. Use `Tests/Cases/Receipts/OneKindForResultsGoldensBudgetsAPI.fixture/app`:
    1. `jet test --profile full` passes and records receipt R.
    2. Edit `tests/golden/greet.out` to a wrong expectation.
    3. `jet test --profile full` now exits 1, but the closure is unchanged, so R is returned and no failing receipt is written.
    4. `jet status package.jet` still reports `proven / current receipt records success`.
  - `Receipts/same_act_same_inputs` passes only because it edits the target file itself.
- **A3 — the closure is not location-independent.**
  - Input paths are framed as absolute realpaths (`jet_cli_receipt_claim`).
  - `jet_cli_receipt_context_identity` also frames the absolute cwd.
  - So the same act over the same bytes in a second clone, a CI worker, or a moved checkout is a different closure, and receipts can never be compared or shared across machines.
  - Bazel and Nix both key on root-relative (or store) paths.
- **A4 — c6's proof is vacuous.**
  - The `cases` profile runs CLI scenarios once, whatever the tier selection (`Compiler/JetTestKit/Source/Cases.jet:44`).
  - Receipts for CLI acts come from the one `jet` binary.
  - So "`--filter Receipts/` on O0, O1 and O2 gives identical receipts" cannot fail.
  - The real tier surface is the program-side writers (§1.3). `ProductionReceipt/production_failure_receipt_is_canonical_redacted_and_tier_stable` already runs tiers 0–4, but over the v1 shape.
- **A5 — sections are labels, not results.**
  - `jet_cli_act_section` writes `{exit_code, outcome, profile}` for `test`, `golden` and `budget`.
  - The `golden` section's outcome is the whole profile's exit code. A failing unit suite marks `golden` failed even when every golden passed.
  - `budget` records no measured value.
  - "Test results stored as receipts" (c1) needs at least the rows the baseline store holds today (§3.2).
- **A6 — the `api` section copies the whole `.jet/cache/api` directory** (`jet_cli_act_api_snapshots`), not only the snapshot this publish wrote. Stale snapshots from another package in a workspace ride along.
- **A7 — status matching is "any input equals the target"** (`jet_cli_project_status_matches`).
  - Today a file test act includes the package manifest, so `jet status package.jet` already shows file-level test acts as the package's claim.
  - Fixing A2 with a full read set widens this further.
  - Status must match on the act's *target* (the first input, or a recorded target field), not on any input.
- **A8 — budget history is unbuilt.** It is not a defect of this card. It is recorded so that, when it is built, it becomes a receipt chain and not a new store.

## 5. Ballots

Each ballot is a choice D-ECO-RECEIPT2=A / D-FOUND-RECEIPT1=A does not settle.

- **B1 — where the one codec lives, and what "shared Prelude code" means.**
  - The layers are `jet_foundation` → `jetpack_foundation` → `jet_driver` (`Compiler/JetDriver/package.jet` depends on `Jetpack/Foundation`). `Jetpack/Store` cannot import `jet_driver` without inverting the layering. JetRuntime imports nothing.
  - **A (recommended).** Move the v3 codec from `jet_driver` to `jet_foundation`. Rename `JetDriverRunReceipt*`/`jet_driver_run_receipt_*` to `Receipt*`/`receipt_*`; that is 441 references, a mechanical cutover. CLI, Store and Core all reach it. JetRuntime keeps its allocation-free section-record writer, whose bytes the shared codec decodes. "Shared Prelude code" is then read as "one shared codec plus the runtime writer linked into every tier". No public API changes.
  - **B.** A public `core.receipt` module in Core. This matches the card's word "Prelude" literally, but it is new public API: its surface needs its own ballot.
  - **C.** Keep the codec in `jet_driver`, and have the CLI/jetpack layer above Store write Hangar's receipt. Store then cannot record its own act.
- **B2 — the production failure receipt.** `jet run`/`jet dev` record no act receipt today, but a root stop writes a v1 receipt into `.jet/reports/production-<id>/`.
  - **A (recommended).** A root stop is a `run` act's failure. The runtime appends a `failure` section record (entry, source, function, line, the redacted values) through the existing `receipt.attach` record format, made allocation-free as `receipt_section_directory_at` already is. The `jet run`/`jet dev` parent writes the v3 receipt into `.jet/receipts/objects` and merges the section. `.jet/reports/production-*` and the `JET_DEVELOPMENT_RECEIPT_*` environment are deleted. The ReceiptStore case's participating-verb list gains `run` (failure only).
  - **B.** Keep `run` outside the store. The root stop writes a v3 receipt itself into the reports directory, which needs an allocation-free v3 encoder and SHA-256 in JetRuntime. That is a second encoder, against c6's "no per-engine re-encoding".
- **B3 — c6's proof line.** It should name the program-side writer:
  - `jet test Compiler --profile cases --filter ProductionReceipt/` (its tiers 0–4 assert byte-identical receipts);
  - `--filter ReceiptSections/` on each tier.

  It should not name the CLI scenarios, which run once (A4). This is a card wording change for the owner.

## 6. Cutover rows

Rows are ordered by dependency. None is built by this review.

- **R1 — closure = the act's read set (fixes A2).**
  - The driver returns the source files it loaded (its source snapshot already lists them, `jet_driver_collect_source_files`) through `JetDriverVerbOutput`.
  - A profile act unions its children's read sets, plus the corpus files and their expectations.
  - `budget` uses its measured package's read set; `publish` uses the package sources and the snapshot it wrote.
  - Case: `Receipts/edited_input_outside_target_is_a_new_act`, the A2 reproduction, asserting a second receipt and status `stale` then `failing`.
- **R2 — location-independent closure (fixes A3).** Frame input paths relative to the project root, and drop the absolute cwd from `jet_cli_receipt_context_identity` (frame the cwd relative to the root). Comparison and import receipts share the identity code and move with it.
  - Case: the same act in two copies of a fixture has the same closure.
- **R3 — test rows live in the receipt (fixes §3.2 and A5).**
  - The `test` section carries the per-test rows.
  - The profile's baseline is the receipt its last accepted run produced, named by a `consumed` link. `-u` advances it.
  - `.jet/test/<profile>/` is deleted. `results` stays as a projection.
- **R4 — the golden section is the golden suite's verdict** (its own `KitCaseResult` rows), not the act's exit code.
- **R5 — the budget section carries each budget's measured value and bound.** It also fixes A6: the `api` section copies only the published package's snapshot.
- **R6 — codec home per B1.** Under B1=A: move and rename into `jet_foundation`, and migrate every caller with no alias.
- **R7 — the Hangar realization receipt becomes v3.**
  - It records act `package-realization` and claim inputs as today's named inputs.
  - Outputs become `produced` links of kind `store-output`, and `planned_action` is the closure.
  - The remaining fields (`activation_proof`, `parent_generation`, producer facts) go in a typed `realization` section.
  - Delete `Jetpack/Foundation/Source/DevelopmentReceipt.jet`. Update `NixBuilder.jet`, `ClosureGraph.jet` and the JetpackEngine case to assert `jet-receipt-v3`, and give the Store a strict reader so "fails closed on corruption" covers the receipt.
- **R8 — the production failure receipt per B2.**
  - Under B2=A, delete the v1 text writer in `Compiler/JetRuntime/Source/ProductionReceipt.jet`, the `jet-production-failure-v1` directory identity, and the nine `JET_DEVELOPMENT_RECEIPT_*` rows in the three environment registries (`JetFoundation/Source/Registry/EnvironmentVariables.jet`, `JetEnvironmentNames/Source/EnvironmentNames.jet`, `JetRuntime/Source/EnvironmentNames.jet`).
  - The ProductionReceipt case asserts a v3 receipt with a `failure` section, keeping its redaction and tier-identity checks.
- **R9 — guard `Tests/Guards/one_receipt_shape.jet` (c3's proof).** It follows `fact_registry_one_table.jet`: it walks Compiler, Core, Tools and Jetpack and reports each offender's path and line. It flags:
  - (a) any string literal of the form `jet-…receipt…-v<N>` or `jet-…-act-v<N>` other than the one magic and its two extension markers, in the codec's home;
  - (b) outside the codec's home, any `struct` that declares `act` together with `witness` or `outcome`, or `closure`/`locked_closure` together with `inputs`.

  It lands with R7 and R8, because before them it fails on the v1 sites.
- **R10 — status matches on the act's target (fixes A7).** Land it with R1.

## 7. Criteria map

| Criterion | State on the base tree | Rows that close it |
|---|---|---|
| c1: results, goldens, budgets and API snapshots stored as receipts of one kind | The writers exist and the case exists. The results themselves still sit in `.jet/test/<profile>/`, and the sections are labels. | R3, R4, R5 |
| c3: one shape, and the only one in the tree | v1 is live, and there is no guard | R6 (per B1), R7, R8 (per B2), R9 |
| c4: an act writes its receipt unasked | Built (`jet_cli_act_receipt`). The case exists. | none |
| c5: content-addressed inputs; the same act is recognisable | Recognises *different* acts as the same, and is location-bound | R1, R2, R10 |
| c6: shared code writes the receipt on every tier | CLI acts: trivially true. Program-side: shared runtime code, but the failure receipt is v1. | R8, plus B3 for the proof line |
