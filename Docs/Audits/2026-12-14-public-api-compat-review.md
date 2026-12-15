# Design Review: library promise sheet in `jet check`, computed minimum version at publish

- **Date:** 2026-12-14
- **Base:** `dev@743ace5c7a0` (detached review worktree, clean)
- **Card:** #6860, "Library promise changes show in jet check, and publish computes the minimum version (D-API-SURFACE1)". Tower says **Epoch G5**, phase `ready`, P2, tags `packages`/`registry` (read 2026-12-14). #6860 has no decisions attached in Tower. Its criteria cite D-API-SURFACE1 (ratified, A) and D-FAIL-PUBSIG1 (ratified, A), and both were read in full.
- **Downstream consumer:** #6921 (G2, planning). Its c19 semantic diff (`jet review` v3) has a `public_contracts` band that must read the same rows and the same classifier as this card. The sibling staging review `2026-12-14-semantic-diff-failure-mutation-review.md` plans moves to two of the same files. §7.1 sequences them.
- **Scope:** all seven criteria (c1–c7), the ratified decision text the criteria compress, and the cutover this implies for the existing API snapshot, `--force` and lock-fingerprint paths.

## Verdict

**CONDITIONAL GO.** The producer and the version arithmetic exist. The missing piece is the promise sheet as one mechanism. Six conditions must hold. Each one is a criterion proposal (§9) or a ballot (§8).

1. **One API file, not four (I8).** Jet already keeps a second per-package API copy at `.jet/cache/api/<package>.api`, and that copy is **uncommitted by default**:
   - Publish writes it (`Compiler/JetCLI/Source/CLI/Publish.jet:635-642`).
   - The lock fingerprint reads it (`Jetpack/PackageModel/Source/Store/CapabilityDigest.jet:85-98`), via `Jetpack/Provider/Source/PackageFetch/Graph.jet:233` and `Registry.jet:226`.
   - `act` receipts read it (`Compiler/JetCLI/Source/CLI/ActReceipts.jet:87-99`).
   - `PackageFiles.jet:278-284` documents it as "committed with the package". That doc is stale. `jet new` writes a `.gitignore` containing `.jet/cache/` (`Compiler/JetCLI/Source/CLI/Host.jet:4514-4515`), so the file is ignored in every new project, and the repo tracks no `.jet/cache/api/` file (`git ls-files`).

   `package.api` must **replace** that file. Adding a third copy beside it and the registry receipt would be a second mechanism. A fourth claim (the sandbox "frozen `.jet/cache/api` snapshot" in E1257's why-text, `Compiler/Prelude/Diagnostics.jet:17203`) has no producer anywhere in `Compiler/` or `Jetpack/`. It belongs to #6930 c6 and is flagged in §6.

   Two consequences follow:
   - Today the lock fingerprint folds a file that is normally absent from a checkout, so a fresh clone fingerprints a library differently from the machine that published it.
   - Moving that input to a committed `package.api` changes every library's lock fingerprint once. The cutover commit takes that churn deliberately and regenerates the tracked `.jet/lock` files it reaches (§6 A17, §10).
2. **`jet check` cannot produce the rows today.**
   - The rows come from `JetDriverDocModule`. Those modules are built only in Doc mode (`Compiler/JetDriver/Source/Driver/Pipeline.jet:8896-8908`) or by the Program-mode checked projection (`jet_driver_project_completed_check`, `:7248-7277`).
   - Both of those paths already apply `sema_comptime_graph_with_values`, and the `#CLI` `[positional N]` row needs those values (`Compiler/JetSema/Source/Sema/PublicAPI.jet:648-660`):
     - Doc mode applies it at `:8897`.
     - The checked projection applies it at `:8886-8890`. It binds `resolved_registration: sema_comptime_graph_with_values(registration_graph, comptime_values)`, passes that to `jet_driver_project_completed_check`, and leaves `registration_graph` untouched.
     - Other appliers are at `Pipeline.jet:8916` and `Compiler/JetDriver/Source/Driver/CompilerQueries.jet:598`.
   - Check mode builds no doc modules, and the checked projection refuses any mode other than Program (`Pipeline.jet:7261-7262`).

   If `jet check` naively computed rows in Check mode, its rows would differ from publish's (no positional) and every `#CLI` library would look permanently "changed". The existing checked projection already does the right thing, so lane A extends it to Check mode instead of adding a comptime read (§5.1). A single driver-level producer and an equality test are required.
3. **The failure set is not faithfully recorded, so c4 cannot be met on today's rows.**
   - `sema_public_api_type_formatted` renders `Result(T, Err)` with a non-Unit `T` as bare `T` (`PublicAPI.jet:439-440`). An open-set fallible `fn load() -> Int Err!` therefore freezes the same as an infallible `fn load() -> Int` whose return was never projected.
   - The existing publish case freezes `fn greet(name: String) -[]> String` with no failure marker (`Tests/Cases/Pkg/cli_publish_semver_gate_e1218.case:65`). The producer unit test freezes `fn keep<…>(value: ^^Q) -[]> Q Never!` (`Compiler/JetCLI/Tests/PublicAPIPorts.jet:120`).

   So there are two spellings for "infallible", and "fallible with `Err`" has a spelling that collides with one of them. **(needs run)** to confirm which projection path drops `Never!` for `greet`.
4. **The classifier treats every text change as breaking.** `publication_api_changes` (`Jetpack/Publication/Source/Diff.jet`) has rules for effects, caps, enum variants, trait requires and struct fields, but none for failure sets. That causes two problems:
   - Adding a member to an **open** set (one containing `Err`) is classified major. D-FAIL-PUBSIG1 keeps that set open, so it should not be major.
   - Reordering a written union `(A | B)!` is classified major. The renderer keeps source member order (`PublicAPI.jet:447-450`); only *inferred* unions are canonical (`FailureUnion.jet:442-451`, `type_union_sort`).
5. **`--force` publishes below the computed minimum.** See `Publish.jet:495-499`, `Docs/Spec/registry-tiers.md:75-86`, the E1218/E2612/E2601 fix texts, and the two fixture stderr files. D-API-SURFACE1 says the author "may raise it, never lower". The decision outranks the spec, so the bypass is removed (binding cutover §10). Whether `--force` survives for the build/test gate (`Publish.jet:429-433`) is a separate owner question (Q7).
6. **c5–c7 are already-met evidence that fails its own proof filter.** #6632 (done) records c70, c72, c77, c81 and c82 as met, using the tests in `Compiler/JetCLI/Tests/PublicAPIPorts.jet`. Those tests are named `cli_typed_default_is_not_frozen_as_positional`, `physical_unit_…`, and so on, without the `Publication/` prefix. `public_api_producer_` appears nowhere in the repo. Filter semantics are a substring match on `"<run>: <test>"` (`Compiler/JetTestKit/Source/Exec.jet:78-86`), and run IDs are package directories (`Compiler/test.jet:204-237`). So:
   - c5 (`Publication/public_api_producer_`) and c7 (`Publication/physical_unit_`) select **zero tests** today.
   - c6 (`Publication/`) is worse: it already selects **12 unrelated tests**, the six `Publication/publish_name_distance_*` tests (`Jetpack/Publication/Tests/NameDistance.jet:19-70`) and the six `Publication/publish_fails_atomically_*` tests (`Jetpack/Publication/Tests/PublishAtomicity.jet:9-121`). c6 therefore passes **vacuously, on the wrong tests**, and renaming the ported tests alone would not make its proof select only them. Q6 asks the owner for an exact filter.

   For c5 and c7 the fix is a rename, not new behavior. For c6 a rename is necessary but not sufficient: the proof must also select only the ported tests (Q6, P10). c5's literal grouped form `struct Config { port: Int; required: Int [positional 0] }` does not match the per-row form the producer emits (`struct Config`, `field Config.port: Int = _`, `field Config.required: Int [positional 0]`). This review does not reword it; Q2 asks the owner.

## Evidence method

Static reading only, under the one-heavy-job rule. No `jet test`, `jet check` or timed run was performed, and claims that need a run are marked **(needs run)**. Reads:
- #6860, #6921, #6632, #6752, #6930 and #4913 as Tower JSON.
- D-API-SURFACE1 and D-FAIL-PUBSIG1 in full.
- `Compiler/JetSema/Source/Sema/PublicAPI.jet`, `FailureUnion.jet`, `Schema.jet` and `SchemaMigration.jet`.
- `Compiler/JetDriver/Source/Driver/Pipeline.jet` and `Schema.jet`.
- `Compiler/JetCLI/Source/CLI/Publish.jet`, `Front.jet`, `InspectBuild.jet`, `InspectExports.jet`, `ActReceipts.jet` and `SchemaCommands.jet`.
- `Compiler/JetFoundation/Source/Facts/PublicAPI.jet`, `Compiler/JetFoundation/Source/Registry/CLICommands.jet` and `Compiler/JetFoundation/Data/Syntax/PackageFiles.jet`.
- `Compiler/JetSemIndex/Source/SemIndex/Audit.jet`.
- `Jetpack/Publication/Source/Diff.jet`, `Jetpack/Publication/Source/Registry/Artifact.jet` and `Jetpack/Publication/Tests/Diff.jet`.
- `Jetpack/PackageModel/Source/Store/CapabilityDigest.jet`.
- `Compiler/JetTestKit/Source/UI.jet` and `Exec.jet`.
- `Tests/Cases/Pkg/cli_publish_*`, `Tests/UI/published_schema_*`, `Docs/Spec/registry-tiers.md`, `Docs/Spec/diagnostics.md`, and `Docs/Spec/Reference/build-and-language-tools.md:538`.

## 1. Strongest existing solutions

| System | Mechanism | What Jet should take / reject |
|---|---|---|
| **Kotlin binary-compatibility-validator** (`apiDump` / `apiCheck`; committed `<module>.api` text files; `apiCheck` wired into `check`) | A committed, human-diffable `.api` file per module. The ordinary `check` task fails when the computed API differs from it, and a separate explicit task (`apiDump`) rewrites it. No compiler version is recorded in the file. | This is the closest analog, down to the file extension. **Take** the committed sheet, check-time failure and explicit accept verb, and keep build identity out of the committed file (otherwise every toolchain upgrade rewrites it). **Reject** that BCV fails on *additions* too: D-API-SURFACE1 auto-writes compatible additions with a note. |
| **Microsoft API Extractor** (`api-extractor run` vs `--local`; `<pkg>.api.md` report; "API report changed" warning in CI) | The report is committed, and a CI run without `--local` fails on any change. A local run rewrites the report. Reviewers see API changes as a diff in the pull request. | D-API-SURFACE1 itself cites this. **Take** the CI/local split: `jet check --locked` is CI mode and plain `jet check` is local mode. **Take** "the reviewer sees the promise diff in the PR", which is why the sheet lives at the package root, not under `.jet/cache/`. |
| **cargo-semver-checks** (lints over rustdoc JSON of the baseline crate from the registry; `--baseline-version`; reports "requires new major/minor version") | Classification is a **set of named rules**, each with its own test crate pair, and each rule says which bump it needs. The baseline is the *published* crate, never a local file. It refuses to compare across incompatible rustdoc format versions. | **Take** one named rule per change class, with a fixture per rule, instead of "text differs ⇒ breaking". **Take** baseline = registry receipt (already true, `Publish.jet:435-438`). **Take** "incomparable format ⇒ refuse, never guess", as D-API-SURFACE1 requires. |
| **cargo-public-api** | A plain-text public API listing diffed between versions, with one item per line in a stable sort. | This is the shape of Jet's v4 rows. **Take** one total order defined in one place (today there are two, §3 F7). |
| **Elm** (`elm diff`, `elm bump`; package site refuses a wrong version) | The tool *computes* the next version from the API diff. `elm publish` refuses a version that does not match, with no bypass. | This is the precedent for "computed version, never lower, no `--force`". **Reject** Elm's exact-match rule: D-API-SURFACE1 lets the author raise the version. |
| **Go `gorelease` / `x/exp/apidiff`** | Suggests the next version and reports compatible and incompatible changes separately. It is advisory only. | **Take** its compatible/incompatible split as structured records (already mirrored by `breaking`/`compatible`). **Reject** the advisory mode: the ratified gate is enforcing. |
| **Swift typed throws (SE-0413) and `swift-api-digester`** | `throws(E)` is part of the function type, so changing `E` is source-breaking, and widening to untyped `throws` is breaking for callers who switch exhaustively. The digester dumps an ABI/API baseline JSON and diffs it per rule. | **Take** "the failure type is part of the signature", which D-FAIL-PUBSIG1 also cites. **Take** per-rule failure classification: closed-set growth breaks exhaustive handling, and a set already open to `any Error` does not. |
| **Zig inferred error sets** (`!T` infers; `switch` over an error set must be exhaustive) | An inferred set silently grows when a callee adds an error, which breaks callers' exhaustive switches. | This is the hazard D-FAIL-PUBSIG1 answers: an unwritten contract *publishes* its inferred set, so growth becomes visible as a promise change. Jet must render that set canonically (sorted), or inference order becomes a spurious diff. |
| **japicmp / revapi** (Java) | Binary and source compatibility as separate verdicts. revapi lets an author accept a known break with a *recorded justification* in config. | revapi's justification is the strongest precedent for D-FAIL-PUBSIG1's "refused below major **without acknowledgment**". Owner question Q1 asks whether Jet has such an acknowledgment and what form it takes. |
| **Jet's own `#Codable(published)` schema snapshots** (`Compiler/JetSema/Source/Sema/Schema.jet`, `SchemaMigration.jet`, `Compiler/JetDriver/Source/Driver/Schema.jet`, `jet schema status/squash`) | A committed baseline (`.jet/cache/schema/<Type>.snapshot`) checked during ordinary compilation (Jet.BreakingSchemaChange). UI fixtures carry a `.published.snapshot` sidecar (`Compiler/JetTestKit/Source/UI.jet:636-648`). | This is the in-repo precedent for a committed baseline compared at check time, with its read/parse outcome kept as a compile input (`JetDriverSchemaReadOutcome`). **Take** its read discipline (missing, I/O error and malformed are distinct inputs, never "empty"). Its meaning is different (wire shape, not API promise), so it stays separate. Do not fold it into `package.api`. |

Sources: Kotlin `kotlinx.binary-compatibility-validator` README (tasks `apiDump`/`apiCheck`); API Extractor docs, "API Report" and `--local`; `obi1kenobi/cargo-semver-checks` README and `src/lints/*.ron`; `cargo-public-api` README; Elm `elm/compiler` `bump`/`diff` and package-site publish rules; Go `golang.org/x/exp/cmd/gorelease`; Swift Evolution SE-0413 and `swift-api-digester`; Zig language reference, "Error Set Type"/"Inferred Error Sets"; japicmp and revapi docs ("justification"). These are cited from knowledge of the upstream projects; no network was used.

## 2. Current state inventory (what exists, with evidence)

| Piece | Where | State |
|---|---|---|
| Row type | `Compiler/JetFoundation/Source/Facts/PublicAPI.jet` `PublicAPIItem{kind, name, signature}` | Exists. The doc comment lists fewer kinds than the producer emits (stale doc). |
| Producer | `Compiler/JetSema/Source/Sema/PublicAPI.jet` (`sema_public_api_items`, `_reexport_rows`, `_cap`, `_canonical` sorting by kind, name, signature and dedup) | Exists. It emits the kinds fn, struct, field, enum, variant, trait, require, impl, type, distinct, unit, const, cap and reexport. fn rows carry **solved** effects, `!Mem.*` denials, footprint and `; views = …` provenance. Trait methods carry **declared** effects only (`:723`). Soft-public `_` names are excluded. |
| Projection | `Compiler/JetCLI/Source/CLI/Publish.jet:701-730` (doc comment and three functions) `jet_cli_public_api_rows`, `_prefix`, `_module` | Exists, but in the CLI and fed by a **dedicated Doc-mode compile** (`:681-699`). `jet inspect exports` (`InspectExports.jet`) prints the same rows. |
| `#CLI` positional | `PublicAPI.jet:648-660` reads the evaluated `__jet_section_command_<Struct>` const | Present in Doc mode (`Pipeline.jet:8896-8908`) and in the Program-mode checked projection (`:8886-8890`); absent in Check mode. |
| Failure projection | `FailureUnion.jet:487-508` `sema_failure_project_returns`; `:818-827` `sema_failure_infallible_method_row` (`T Never!`) | Inferred unions are canonical (`:442-451`). Rendering defects are listed in Verdict 3. |
| Classifier | `Jetpack/Publication/Source/Diff.jet` `publication_api_changes` (exact triple, then kind/name matching), `_effects_narrowed`, `_cap_narrowed`, `_addition_breaks`, `publication_classify_api_change` | Records are `PublicationBreakingChange{description, item_name}`, i.e. strings. There is no failure-set rule. |
| Version math | `Diff.jet` `publication_required_release` (caret: below 1.0 each class shifts right, and 0.0.x always takes the next patch), `publication_release_covers`, `publication_api_baseline` (highest published version below the release) | Correct and unit-tested (`Jetpack/Publication/Tests/Diff.jet:457-522`). |
| Publish gate | `Publish.jet:435-516` | Below the required release it renders E1218 or E2612 and exits 1, **unless `--force`** (`:495-499`). With no baseline it prints "Semver: first release". The receipt is rendered at `:517`. |
| Receipt I/O | `Jetpack/Publication/Source/Registry/Artifact.jet:206-240` (`apis/<name>/<version>.api`, refuses non-v4) | Exists. |
| Snapshot text | `CapabilityDigest.jet` v4: `api_version`, `package`, `published_version`, then rows | The parser re-sorts with **plain string** order (`:68`), unlike sema's tuple order. It keeps a legacy `": fn"` branch (`:56-61`). It rejects any unknown header line (`:62`). The header has no coverage or identity. |
| Local API copy (uncommitted by default) | `.jet/cache/api/<package>.api` (publish writes it; lock fingerprint and `act` read it; `.jet/cache/` is in every `jet new` `.gitignore`, `Host.jet:4514-4515`) | This is the I8 collision (Verdict 1). |
| Dead second gate | `PublicationPrePublishGate` + `publication_e2601` (E2601 BreakingRelease) | Used only by tests (`Jetpack/Publication/Tests/Diff.jet`, `PkgIntegrationPolicy.jet`). Allowlisted as left-only under #6752. |
| Structural audit | `Compiler/JetSemIndex/Source/SemIndex/Audit.jet:16` `semindex_structural_audit` | Diffs **all** declarations by `human_identity` and `signature_id`, with no SemVer class. It is not a public-promise comparator and does not collide with this card. The sibling #6921 review already rules that `signature_id` must not feed `public_contracts`. |
| Library detection | `outputs: { name: .Library{…} }` (OutputKind.Library, `Jetpack/PackageModel/Source/Manifest/PackageFacts.jet`); also the `packages:` target `package_kind` (`:543-553`) | Two notions of "library". The gate must pick one (§5.4). |
| Atomic write | `Core/Files/Files.jet:2457` `write_atomic(path, bytes) -[FS.Replace]> IOError!` | Exists. |
| CLI rows | `Compiler/JetFoundation/Source/Registry/CLICommands.jet`: `check [<file.jet|dir>]` (:311), `publish [--force] [--no-sign]` (:156), `--force` (:1110), `--locked` (:1099, "build/fetch/jobs/run/inspect", not check), `--accept` (:1122) | `--accept-api` is missing. `check` is not in `--locked` scope. |
| Diagnostic codes | E1218 (`Diagnostics.jet:16367`), E2601 (:20892), E2612 (:21196). E2616 and E2617 are unused in `Compiler/` and `Tests/UI/`. | No promise-changed or sheet-stale code exists yet. |

## 3. Findings

- **F1 (I8): three API files today.** They are the registry receipt, the local, uncommitted-by-default `.jet/cache/api/<pkg>.api`, and E1257's stale sandbox wording. The card adds `package.api`, so it must retire the second (§10).
- **F2 (one producer): Check-mode rows differ from publish rows.** See Verdict 2.
- **F3 (c4): two spellings of "infallible", and an open-fallible row that collides with one of them.** See Verdict 3.
- **F4 (classifier): no failure-set rule, and written-union order is significant.** See Verdict 4.
- **F5 ("never lower"): the `--force` semver bypass.** See Verdict 5.
- **F6 (proof filters): c5 and c7 select zero tests, and c6 co-selects 12 unrelated tests.** See Verdict 6.
- **F7 (deterministic order): two row orders.** Sema orders by the tuple `(kind, name, signature)`. The parser re-sorts by whole-line string, and for `fn a.b` vs `fn a<T>` the two orders disagree. D-API-SURFACE1 requires "one deterministic row order". The parser must preserve and verify order, not re-sort.
- **F8 (greenfield): the legacy `": fn"` parse branch** (`CapabilityDigest.jet:56-61`) accepts a retired row form. Delete it.
- **F9 (I8): `PublicationPrePublishGate`/E2601 is a second breaking-release mechanism.** #6752 owns the allowlist. This card must not grow it. The E2601 fix text still advertises `--force`, so its text is cut over here even if #6752 deletes the row later.
- **F10 (0.x arithmetic).** Below 1.0, "added fn → minor" computes a *patch* bump under the caret rule (`Jetpack/Publication/Tests/Diff.jet:491-495`). c3's four cases are only literally true at ≥1.0.0, so the case baselines at 1.0.0. The case log must still name the *class* ("minor change") separately from the computed version, so a 0.x author reads the right meaning.
- **F11 (budget facts): a second "public API item count".** `jet_driver_budget_facts` counts `public_api_items` by top-level items (`Pipeline.jet:9909-9940`), not canonical rows. That is a second notion of "public API item count". Once the driver owns the row function it should count rows. This is a follow-up criterion, not a blocker.
- **F12 (scope question): the entry `run` is a public promise.** The publish case freezes `fn run() -[IO]> Err!` (`cli_publish_semver_gate_e1218.case:65`), so a library package's `run` entry is a public promise. That is out of this card's criteria. It is noted so the c3 fixture doesn't silently depend on it.
- **F13 (I4 drift).** E1257's registered meaning ("sandbox interface changed since the last frozen build") no longer matches its emitters (plugin interface resolution, `Compiler/JetSema/Source/Sema/Calls/Plugin.jet:247-581`). #6930 c6 owns E1257's text. This card's new codes must not reuse E1257.
- **F14 (doc defects).** `Docs/Spec/Reference/build-and-language-tools.md:538` omits `reexport` from the kind list, and the `PublicAPIItem` doc is stale. Both are cut over with the format change.
- **F15 (lock churn).** The lock fingerprint (`CapabilityDigest.jet:85-98`) reads `.jet/cache/api`, which `.gitignore` excludes by default (Verdict 1). Moving the input to a committed `package.api` changes every library's fingerprint once. The cutover commit regenerates every tracked `.jet/lock` it reaches (23 lock files are tracked at this commit) and says so in its body (§6 A17, §10).
- **F16 (collect-all sweep).** Plain `jet check` auto-writes `package.api` and prints a note for every package with a `.Library` output (§5.4). The repo tracks 29 such `package.jet` files: 10 under `Tests/Cases`, 9 under `Examples/Interop`, 5 under `Tests/Fixtures`, 2 under `Tests/UI`, 1 under `Tools/AgentEval`, 1 under `Examples/Modules`, and `Compiler/JetRuntime`. Without a sweep, three things break:
  - the close gate's repo-wide `jet check --keep-going` writes up to 29 files into the tree;
  - the UI kit, which runs `jet check`, gains a note line in two snapshots;
  - cases that run `jet check` on library fixtures change output.

  §5.4 and §10 resolve it, and §6 A18 records the counterexample.

## 4. Per-criterion analysis

### c1: `jet check` reports a changed promise (proof: `ui`, filter `api_promise_changed`)

- **State:** none. `jet check` on a library (`jet_cli_check_library`, `InspectBuild.jet:790`, and the `JetCLIPlan.Check` path executed at `Host.jet:6050`) compiles in Check mode and prints nothing on success.
- **Design:**
  - After a clean check of a package that declares a `.Library` output, call the one driver row function (§5.1).
  - Read `package.api` at the package root and classify with the one classifier (§5.3).
  - A **breaking** change renders a new registered diagnostic (proposed `E2616 APIPromiseChanged`, stage `[.Jet]`, emitted only by `jet check`), one per breaking row, with the row pair in `detail`:
    - what: "The public promise `<name>` changed incompatibly since package.api"
    - why: "package.api is what importers rely on; this change breaks them"
    - fix: "Restore `<name>`, or accept it with `jet check --accept-api` and plan a major release"
  - Exit 1, and leave the file untouched.
- **UI proof:** a project fixture directory `Tests/UI/api_promise_changed/`. The kit discovers project directories by `run.jet`/`main.jet`/`workspace.jet` and expects `stderr` inside the directory (`UI.jet:301-329`). The fixture holds `package.jet` with a `.Library` output, an entry, a committed `package.api` and `stderr`.
- **(needs run):** whether a library entry can be named `main.jet`, or `kit_ui_project_entry` must learn the library entry name.

### c2: `jet check --accept-api` rewrites package.api (proof: `cases`, `accept_api_rewrites_sheet`)

- **State:** no flag.
- **Design:**
  - `--accept-api` registers in `CLICommands.jet` as a `check` option.
  - It writes the canonical sheet with `write_atomic` only after a clean check.
  - It prints one note line per accepted change.
- **Case `Tests/Cases/Pkg/accept_api_rewrites_sheet.case`:**
  1. A break makes `jet check` exit 1 with the file byte-identical.
  2. `jet check --accept-api` exits 0 and writes the expected file.
  3. A second `jet check` exits 0 with no output.
  4. `jet check --locked` exits 0.
  5. A source with a type error under `--accept-api` exits 1 and leaves the file byte-identical. This covers D-API-SURFACE1's "failed or partial checks never replace the file".

### c3: `jet registry publish` computes the minimum version (proof: `cases`, `publish_minimum_semver`)

- **State:** the arithmetic exists and is unit-tested. The gate refuses with E1218/E2612 but **`--force` lowers** the version, and the log never states the computed minimum.
- **Design:**
  - Keep the manifest `version` as the author's request. The gate computes `required = publication_required_release(baseline, class)` and prints `Semver: minimum v<required> (<class> change since v<baseline>)`.
  - If `release` covers `required`, publish `release`, and when `release > required` print `(raised above the minimum)`.
  - Otherwise refuse with E1218/E2612. There is no bypass.
  - Delete the `force ->` arm (`Publish.jet:495-499`).
- **Case `Tests/Cases/Pkg/publish_minimum_semver.case`,** modeled on `cli_publish_semver_gate_e1218.case` (bare git registry, `JET_REGISTRY_URL` and the other env vars). Baseline 1.0.0 (F10). Steps:
  1. Unchanged API at 1.0.1 → "minimum v1.0.1 (patch change)".
  2. Added fn at 1.1.0 → minor.
  3. A released fn whose solved row widens `-[]>` → `-[Time]>`, at 2.0.0 → major.
  4. Raise: unchanged API published at 2.1.0 is kept and printed as a raise.
  5. Lower: an added fn at 2.1.1 → E2612 naming 2.2.0, with the registry untouched (`cat-file -e … exit: nonzero`).
  6. Lower with `--force` → refused the same way, with the registry untouched.

### c4: failure sets recorded, infallible→fallible or closed-set growth is major (proof: `cases`, `publish_failure_set_major`)

- **State:** the rows carry *some* failure text, but lossily (F3). There is no classification rule (F4).
- **Design:** see §5.2–§5.3. Each fn row gets one canonical failure facet. A rule table classifies each facet pair.
- **Case `Tests/Cases/Pkg/publish_failure_set_major.case`.** Each step runs at a minor bump and expects E1218 with the registry untouched; the last step runs at 2.0.0:
  1. infallible → `IOError!` at a minor bump: E1218.
  2. closed `IOError!` → `(IOError | ParseError)!` at a minor bump: E1218.
  3. open `(IOError | Err)!` → `(IOError | ParseError | Err)!` at a minor bump: passes as minor. This is the D-FAIL-PUBSIG1 open-set case, which keeps the rule from over-firing.
  4. A written-union reorder `(B | A)!` → `(A | B)!` at a patch bump: passes as patch.
  5. The same case at 2.0.0: passes.
- "Without acknowledgment" is Q1. The case is written for the recommended reading (no acknowledgment mechanism; refusal below major is unconditional). A ballot outcome that adds one appends a step and does not change the others.

### c5: the Jet public-API producer freezes `#CLI struct Config` (proof: `packages`, `Publication/public_api_producer_`)

- **State:** the behavior exists. `cli_typed_default_is_not_frozen_as_positional` (`PublicAPIPorts.jet:84-94`) asserts `struct Config`, `field Config.port: Int = _` and `field Config.required: Int [positional 0]`. No test name matches the filter.
- **Design:**
  - Rename it to `#Test("Publication/public_api_producer_cli_typed_default_is_not_frozen_as_positional")`.
  - Add an equality assertion that the Check-mode capture (§5.1) yields identical rows. That also proves `jet check` and publish agree on the positional.
- The literal grouped spelling in c5 differs from the per-row output. #6632 c81 accepted the per-row form as meeting the same pkg.rs:5948 text. Q2 asks the owner whether c5 means byte form or meaning; the review does not reword it.

### c6: the deleted pkg.rs tests are Publication #Tests (proof: `packages`, `Publication/`)

- **State:** all five tests exist in `PublicAPIPorts.jet` (lines 205, 216, 225, 127, 139), unprefixed. The filter `Publication/` already selects 12 unrelated tests in `Jetpack/Publication/Tests/NameDistance.jet` and `PublishAtomicity.jet` (Verdict 6), so c6's proof passes today without running any ported test.
- **Design:**
  - Rename each to a dedicated prefix, `#Test("Publication/pkg_port_<same name>")`. The names appear nowhere else in the repo (verified by grep), so no ledger row or allowlist needs migration.
  - The criterion's filter is not changed by any worker. Q6 asks the owner either to change c6's filter to `Publication/pkg_port_`, or to keep `Publication/` with every co-selected test listed as known and the five ported names listed in the evidence (P10).

### c7: the two physical-unit tests (proof: `packages`, `Publication/physical_unit_`)

- **State:** both tests exist (lines 99 and 242).
- **Design:** rename both to `Publication/physical_unit_…`. Lane B's failure facet changes the expected string at `:120` (`… -[]> Q Never!`), so lane B owns this file (§11).

## 5. Design

### 5.1 One producer (lane A)

Move `jet_cli_public_api_rows`, `jet_cli_public_api_prefix` and `jet_cli_public_api_module` (`Publish.jet:701-730`) into a new `Compiler/JetDriver/Source/Driver/PublicAPI.jet` as `jet_driver_public_api_rows(result, root, entry, package)`. Delete them from the CLI. Every reader calls this one function:

- `jet check` (gate)
- `jet registry publish` (gate and receipt)
- `jet inspect exports`
- #6921's SemIndex build (`SemIndex.public_api`, per the sibling review)

A compile request gains one field, `public_api: Bool`. When it is set in Check mode, the driver reuses the Program-mode checked projection unchanged:
- Lane A lifts the `request.mode != Program` refusal at `Pipeline.jet:7261-7262`, so `jet_driver_project_completed_check` (`:7248-7277`) also serves Check mode when `public_api` is set.
- That projection already applies comptime values through `sema_comptime_graph_with_values` without replacing `registration_graph` (`:8886-8890`). There is **no new comptime read**: a second, narrower applier beside this one would be a duplicate mechanism (I8).

Doc mode stays as is for `jet doc`. This follows D-API-SURFACE1's "reuse the check's own rows", so there is no extra compilation.

**Measurement (recorded, not gated).** Lane A records `jet perf` on `jet check` for two different library packages, with and without `public_api: true`. The orchestrator picks the two, for example `Jetpack/Publication` and a `Core/` library. The ratified text says "measure the cost". A G7 card gates speed, not this one.

**Equality test:** `Compiler/JetCLI/Tests/PublicAPIProducer.jet` (new, lane A) asserts that Check-capture rows equal Doc-mode rows for:
- the `#CLI` fixture;
- a unit-family fixture;
- a reexport fixture;
- a cap fixture.

### 5.2 One text form, v5 (lane B)

- **Header of `package.api`:**
  ```
  api_version = 5
  package = <name>
  coverage = <target/config set>
  ```
  It has no `published_version`. A version bump must not dirty the promise sheet.
- **Header of a registry receipt:** the same three lines plus `published_version = <v>` and `compiler = <identity>`.
  - Compiler identity lives **only** in the receipt. Recording it in the committed file would make every toolchain upgrade a stale-sheet failure under `--locked` (the BCV lesson, §1).
  - D-API-SURFACE1's "record compiler/schema identity and target/config coverage" is satisfied by schema + coverage in both files and compiler identity in the receipt.
  - Q4 confirms this split.
- **Rows:** one per line, in sema's canonical `(kind, name, signature)` order, the only order.
  - The parser **verifies** order and rejects an out-of-order or duplicate row; it does not re-sort.
  - It rejects unknown header lines (as today). The `": fn"` branch is deleted.
  - Line endings are LF with a trailing newline.
  - The lock digest keeps folding only `package` plus rows (`CapabilityDigest.jet:77-83`), so header growth does not churn locks. Moving the digest's input from `.jet/cache/api` to `package.api` does change each library's fingerprint once (F15).
- **Failure facet.** Every `fn` row ends in exactly one facet. The return type shows the success type only. The facet takes one of these forms:
  - `; fails = Never` for infallible. This is the only spelling of infallible.
  - `; fails = A | B` for a closed set, members in `type_union_sort` order, written or inferred alike.
  - `; fails = A | Err` (and `; fails = Err`) for an open set; `Err` sorts last.
  - `; fails = ?` when sema has no solved set. The classifier treats this as **incomparable** (refuse) and never as infallible.

  This follows the existing `; views = …` provenance precedent. It makes the failure set a field the classifier reads, so it never has to parse the trailing `!` of a nested type string. The alternative is an always-explicit inline form, `T Never!` / `T (A | B)!` / `T Err!`. That stays closer to source spelling but forces the classifier to parse type text. This review chose the facet, which is an implementation detail within D-FAIL-PUBSIG1 ("package.api records each public fn's failure set").

  For a written contract, the facet is the **written ceiling** (D-FAIL-PUBSIG1: callers see the ceiling). For an unwritten one it is the inferred set. `require` rows of traits get the same facet from the declared contract.
- **Schema bump.** Going from v4 to v5 makes every existing receipt "incomparable" under D-API-SURFACE1. That refuses the next publish of every package already in a registry. Q3 asks the owner how to cross that boundary. The recommended path compares in the older schema's projection for the one transition release, so nothing is reset. A one-time "first release on schema 5" would reset release history, which D-API-SURFACE1 forbids ("Accepting the local baseline never resets release history"), so that option needs an amendment ballot.

### 5.3 One classifier with structured records (lane B)

Move `publication_api_changes` and its pure helpers to `Compiler/JetFoundation/Source/Facts/PublicAPIDiff.jet`. The sibling #6921 review targets the same path; §7.1 sequences them. Replace `PublicationBreakingChange{description, item_name}` with this record (field names are the worker's choice):

| Type | Field | Type of field | Meaning |
|---|---|---|---|
| `PublicAPIChangeOp` (enum) | — | variants `Added`, `Removed`, `Changed` | what happened to the row |
| `PublicAPIChangeClass` (enum) | — | variants `Breaking`, `Compatible`, `Incomparable` | what the change requires |
| `PublicAPIChange` (struct) | `op` | `PublicAPIChangeOp` | |
| | `class` | `PublicAPIChangeClass` | |
| | `kind`, `name` | `String` | the row's identity |
| | `old`, `new` | `String?` | the row text on each side, absent for an addition or removal |
| | `rule` | `PublicAPIChangeRule` | the named rule that classified it (one per rule, cargo-semver-checks style, §1) |

The `description` text is rendered from the record, so the E1218/E2612 detail stays byte-identical except for the `--force` sentence. Publication keeps the version math and codes and calls the moved function. Callers migrate in the same change:
- `Jetpack/Publication/Tests/Diff.jet`
- `Jetpack/Publication/Tests/PkgIntegrationPolicy.jet`
- `Compiler/JetCLI/Tests/PublicAPIPorts.jet`

The failure-facet rules are below. Every other facet is compared as today.

| old → new | class | basis |
|---|---|---|
| equal sets (any member order) | no change | canonical order makes the text equal anyway; the rule is defensive |
| `Never` → any fallible | Breaking | D-FAIL-PUBSIG1 |
| closed S → closed S′ ⊋ S | Breaking | D-FAIL-PUBSIG1 |
| closed S → open (adds `Err`) | Breaking | exhaustive callers lose coverage |
| open → open with more named members | Compatible | `Err` keeps the set open (D-FAIL-PUBSIG1) |
| S → S′ ⊊ S, fallible → `Never`, open → closed | **Compatible only if a two-package probe proves an exhaustive caller of the old set still checks; otherwise Breaking** | D-API-SURFACE1: "a narrower effect is compatible only where actual type and reflection rules prove it". The worker runs the probe and pins the result in a case. No ballot is needed. |
| either side `?` | Incomparable → publish refuses (E2607 family) | "refuses … incomparable" |

An `Incomparable` class makes `publication_classify_api_change` refuse rather than pick a bump.

### 5.4 The `jet check` gate (lane C1)

- **Which packages:** the package manifest declares at least one `.Library` output. The `packages:` target kind is not used, because one notion of "library" is enough and D-API-SURFACE1 says "declared library output". Executable-only packages are never touched.
- **Multiple libraries:** a manifest with several `.Library` outputs whose entries differ is Q5. Until the owner rules, the gate covers the entry publish uses (`Publish.jet` reads one entry) and **refuses** a second distinct entry with an explicit message rather than silently skipping it.
- **Flow, after a clean check only:**

  | sheet / change | plain `jet check` | `--accept-api` | `--locked` |
  |---|---|---|---|
  | missing | write + note "package.api created (N promises)" | write | refuse (stale code) |
  | equal | nothing | nothing | nothing |
  | compatible only | write + note per row | write | refuse (stale code) |
  | any breaking | E2616 per row, exit 1, untouched | write + note per row | refuse (E2616) |
  | incomparable (schema/coverage) | refuse, untouched | write | refuse |

  A check with errors, or an ICE, never reads or writes the sheet.
- **Writers:** only the `jet check` CLI writes. LSP, `jet dev`, `jet run`, `jet build` and `jet test` never write the file. That keeps D-API-SURFACE1's "jet check" scope and avoids concurrent writers. Writes use `write_atomic` with one canonical render.
- **Workspaces:** `jet check` at a workspace root gates each library member against that member's own `package.api`. The workspace plan therefore needs the same mode field as the single-package plan (plan payload below).
- **Repository sweep (collect-all, F16).** The cutover commit runs `jet check --accept-api` once over each of the 29 tracked packages with a `.Library` output and commits each resulting `package.api`. Plain `jet check` then finds every sheet equal, writes nothing and prints no note, so the close gate's `jet check --keep-going` leaves the tree clean and no UI snapshot or case changes merely because a sheet was missing. A fixture that tests the missing-sheet path deliberately has no sheet and runs in a scratch copy, as the `accept_api_rewrites_sheet` case does. The alternative, a test-only mode that neither writes nor notes, is rejected: it would give tests a different `jet check` from users'. Any snapshot or case whose output still changes is updated in the same commit, with the reason in the commit body.
- **New codes (I4):**
  - `E2616 APIPromiseChanged` (breaking change vs sheet).
  - `E2617 APIPromiseSheetStale` (`--locked` with a missing, stale or incomparable sheet: "jet check --locked never writes package.api"; fix "run `jet check` and commit package.api").

  These are two meanings, so two codes. Each gets what/why/fix, a UI project snapshot (`Tests/UI/api_promise_changed/`, `Tests/UI/api_promise_sheet_stale/`) and a `Tests/Guards/diagnostics_coverage.jet` credit. Confirm both numbers are still free at build time.
- **Plan payload:** `JetCLIPlan.Check` has 14 positional fields (`Front.jet:99`) and `JetCLIPlan.CheckWorkspace` has 11 (`Front.jet:100`). Both gain one field, `api: JetCLIAPIMode`, an enum with variants `Write`, `Accept` and `Locked`, rather than two Bools. That avoids four meaningless combinations. Every positional match site and named constructor must change in one commit:
  - `.Check(…)` match sites in `Compiler/JetCLI/Source/CLI/`:
    - binding patterns: `Front.jet:1288, 1349, 1434, 1504, 2090, 2109, 2315`, `Host.jet:6050`, `CanvasDev.jet:86`, `Previews.jet:40`;
    - 14-wildcard patterns: `Front.jet:1876, 2001, 3253`, `Host.jet:5515, 6007, 6033`, `ActReceipts.jet:53`, `Entry.jet:1678`, `Publish.jet:819`, `RemoteRun.jet:195`, `TestSettingLayers.jet:447`.
  - `.CheckWorkspace(…)` match sites:
    - binding patterns: `Front.jet:1438`, `Host.jet:6056`;
    - 11-wildcard patterns: `Front.jet:1505, 1876, 2001, 2120, 2353, 3253`, `Host.jet:5515, 6007, 6033`, `ActReceipts.jet:53`, `Entry.jet:1678`, `Publish.jet:819`, `RemoteRun.jet:195`, `TestSettingLayers.jet:447`.
  - Named constructors: `JetCLIPlan.Check{…}` at `Front.jet:1357, 1374, 1436`, and `JetCLIPlan.CheckWorkspace{…}` at `Front.jet:1359, 1440`.
  - Test sites in `Compiler/JetCLI/Tests/` (both variants on each line): `CommandModel.jet:79`, `FrontDoor.jet:25, 38, 74, 93`, `InspectionRoots.jet:44, 49`, `PolicyExplain.jet:42`, `RegistrationExplain.jet:20`.

  `Publish.jet` and `ActReceipts.jet` are also lane C2 files (§5.5). §11 gives their match-site lines to C1 and holds C2 off those two files until C1's edit is in, so no two workers hold one file at once.
- **CLI registry:**
  - `check [<file.jet|dir>] [--accept-api] [--locked]` (`CLICommands.jet:311`).
  - A new `--accept-api` option row.
  - The `--locked` row (:1099) names check.

  #4913 (planning) wants every option to have a config twin. `--accept-api` is a one-shot action like `--accept`, so it is flagged to #4913, not blocked.

### 5.5 Publish (lane C2)

- Publish spawns `jet check --locked` instead of `jet check`. A stale or uncommitted promise sheet refuses publish with E2617, so the published artifact never contains a sheet that lies about its own release. The clean-tree gate already requires the sheet to be committed.

  This is stricter than the decision's "publish compares against the receipt, never package.api". It is not a contradiction: the comparison stays receipt-based, and the sheet is only required to be current. It is listed as attack A9 for the owner to see.
- Delete the `.jet/cache/api` write (`Publish.jet:635-642`).
- The lock fingerprint (`pkg_project_capability_digest`) and `act` receipts (`jet_cli_act_api_snapshots`) read `<root>/package.api`.
- `PackageFiles.jet` replaces `API_CACHE_SUBDIR` with `PACKAGE_API_FILE: "package.api"`. `ENV_JET_API_CACHE_DIR` is deleted once its only reader moves (verify no other reader at build time).
- Delete the semver `--force` arm. Change the E1218/E2612/E2601 fix texts and `Docs/Spec/registry-tiers.md:75-86` to say a lower version is refused with no bypass.
- Print the computed minimum (§4 c3).
- The receipt gains `compiler` and `coverage` headers.
- Publish refuses when the baseline receipt's schema or coverage differs from the candidate's (existing `publication_read_api_snapshot` refusal, extended).

## 6. Adversarial review: every claim attacked

| # | Claim | Attack | Resolution |
|---|---|---|---|
| A1 | "`package.api` is new." | `.jet/cache/api/<pkg>.api` is already a second per-package API copy read by locks and receipts, though uncommitted by default (`.jet/cache/` is in every `jet new` `.gitignore`). Adding `package.api` creates a third copy whose relation to the first is undefined. | Replace it (Verdict 1, §10). One committed sheet, one immutable receipt per release. The doc claiming the old copy is "committed with the package" (`PackageFiles.jet:278-284`) is corrected or deleted with the subdir. |
| A2 | "Rows are free at check time." | Check mode has no doc modules and no comptime values, so the rows would differ from publish (missing `[positional N]`). Making Check mode equal to Doc mode would double check cost. | Reuse the Program-mode checked projection, which already applies comptime values without replacing `registration_graph` (`Pipeline.jet:8886-8890`): lift its Program-only refusal (`:7261-7262`) when `public_api` is set (§5.1). No new comptime read. Proven by an equality test and measured with `jet perf`. If the measurement shows a large cost, that is a G7 card, not a reason to fork producers. |
| A3 | "A text diff classifies changes." | A written-union reorder is a spurious major, open-set growth is a wrong major, and `T` (fallible with Err) equals `T` (unprojected). | Failure facet + rule table (§5.2–5.3). Case c4 step 4 pins the reorder, and step 3 pins the open set. |
| A4 | "The author may raise, never lower." | `--force` lowers today. Prerelease and backports could also look like "lower". | `--force` is removed for semver. "Lower" means "does not cover `required` computed from the highest published version *below* the release" (`publication_api_baseline`), so a 1.4.3 backport after 2.0.0 is held to 1.4.2, not 2.0.0. A prerelease `2.0.0-rc.1` covers 2.0.0 (`Jetpack/Publication/Tests/Diff.jet:502`). Both keep their existing semantics, as the decision requires. |
| A5 | "Compatible additions auto-write the file." | `jet check` becomes a writer: concurrent checks, read-only CI checkouts, and LSP races. | Only the `jet check` CLI writes, atomically, after a clean check. CI uses `--locked`. LSP/dev/run/build never write. |
| A6 | "Recording compiler identity makes comparisons safe." | In the committed file it churns on every compiler upgrade, so `--locked` fails fleet-wide after an upgrade. | Identity goes in the receipt only; the committed file gets schema + coverage (§5.2, Q4). |
| A7 | "The v5 schema is a harmless greenfield bump." | Every existing receipt becomes incomparable, so every package's next publish refuses. | Owner ballot Q3. The recommended option compares v4 to v4 for the one transition release, so no history is reset. A one-time reset needs an amendment to D-API-SURFACE1. It is not decided here. |
| A8 | "Failure narrowing is compatible." | If Jet rejects a handler arm for a member the callee no longer produces, narrowing breaks exhaustive callers. | Decided by the type rules, not by opinion: a two-package probe pins the rule (§5.3), with Breaking as the default until it is proven. |
| A9 | "Publish ignores package.api." | If publish ignores it entirely, a stale sheet ships inside the artifact and misleads reviewers. | Publish runs `jet check --locked` (requires current), and the comparison stays receipt-based. The owner sees this as an explicit consequence. |
| A10 | "c5–c7 are done because #6632 met them." | The c5 and c7 proof commands select zero tests, and a proof that selects nothing proves nothing (AGENTS.md "Honest evidence"). The c6 filter `Publication/` is worse: it selects 12 unrelated tests (`NameDistance.jet`, `PublishAtomicity.jet`) and passes without running any ported test. | Rename the tests (lane B) and rerun the filters. c6 also needs an exact filter by owner ballot (Q6, P10), because no worker rewords a criterion. The c5 literal form goes to Q2. |
| A11 | "Executable-only packages need none." | Publish still gates executables and services against receipts (`Compose.jet:86-94`), so an executable has release promises with no local sheet. | This is consistent with the decision: the receipt is the release gate and the sheet is a library dev aid. Noted, no change. |
| A12 | "One library per package." | Manifests can declare several `.Library` outputs. | Q5. The interim behavior is an explicit refusal, never a silent partial sheet. |
| A13 | "Trait rows are complete." | Trait `require` rows carry declared effects only (`PublicAPI.jet:723`), while fn rows carry solved effects. | This is correct for a trait: the declared row *is* the contract that impls must meet. Keep it. Trait requires get the declared failure facet for symmetry. |
| A14 | "The new diagnostic can live in sema." | The comparison needs a file read and the manifest, and runs only for `jet check`, so placing it in sema would make sema read package files. | It is emitted by the CLI gate through the registry, like E1218/E2612, so I3 is untouched: sema owns *language* checks, and this is a package-promise check. Note that `#Codable(published)` takes the other route (sema reads snapshots through the driver). The difference is intended: schema drift is a property of the program, while promise drift is a property of the release. |
| A15 | "Coverage is one value." | Target-conditional public items mean rows differ per target and config. | `coverage` records the set the rows were computed for. A receipt with a different set refuses. A multi-target sheet is Q4 and a proposed criterion, not silently claimed. |
| A16 | "The diagnostic tier is obvious." | `.Tidy` "fails check and build but never run, dev or test" (`Docs/Spec/diagnostics.md:22-26`), but this code is emitted only by `jet check`, so the tier has no other effect. | Register it with the tier that matches "fails `jet check`" (`.Tidy` or the CLI-only equivalent the registry requires) and say in the why-text that only `jet check` computes it. |
| A17 | "Moving the lock input to `package.api` is invisible." | The lock fingerprint folds the API copy (`CapabilityDigest.jet:85-98`). Today that copy is normally absent from a checkout, so fingerprints already differ between a fresh clone and the publishing machine; after the move, every library's fingerprint changes once. | Take the churn once, in the cutover commit: regenerate every tracked `.jet/lock` it reaches and name the fingerprint change in the commit body (F15, §10). After the move, a fresh clone and the publisher fingerprint the same committed file. |
| A18 | "Auto-writing on plain `jet check` is harmless." | The close gate dirties the tree: a repo-wide `jet check --keep-going` would write `package.api` into each of the 29 tracked library packages and print a note for each, and the UI kit and cases that run `jet check` on library fixtures change output (F16). | Commit `package.api` for all 29 in the cutover commit, so plain `jet check` finds them equal and writes nothing (§5.4 sweep). The close gate asserts a clean `git status --short` after `jet check --keep-going` (P11). |

## 7. Coordination

### 7.1 With #6921 (sibling staging review)

The sibling review's W1 plans to:
- (a) move the classifier to `Compiler/JetFoundation/Source/Facts/PublicAPIDiff.jet`;
- (b) make `jet_cli_public_api_rows` a read of `SemIndex.public_api`.

Both touch files this card owns. **#6860 (ready) does both moves first:** the classifier move in lane B, and the driver row function in lane A. #6921 W1 then consumes `jet_driver_public_api_rows` from SemIndex build and the structured `PublicAPIChange` records for C1/C2, and drops its own move steps. If #6921 W1 lands first instead, lanes A and B rebase onto its files and keep this review's record shape. The orchestrator must not run both cards' lanes on these files at once.

### 7.2 With #6752 and #6930

- #6752 owns deleting `PublicationPrePublishGate`/E2601. This card only changes E2601's fix text (`--force`).
- #6930 c6 owns E1257's text, including its stale `.jet/cache/api` sentence. After this card deletes `.jet/cache/api`, that sentence is false, so the orchestrator should attach that fact to #6930 c6's evidence. Workers never write Tower.

## 8. Owner questions and ballots

| ID | Question | Alternatives (trade-off) | Recommendation |
|---|---|---|---|
| Q1 | c4/D-FAIL-PUBSIG1 "refused below major **without acknowledgment**": what is the acknowledgment? | (a) None: the accepted `package.api` is local, publish compares receipts, and below major is always refused. This matches "never lower" and Elm. (b) A written per-change acknowledgment in source or manifest (revapi justification) allows a minor release despite a closed-set growth. That adds a surface and conflicts with "never lower". (c) `jet fix --pin-failures` writing the ceiling counts as acknowledgment of the *new* set. That changes the promise, not the bump. | (a). Under (a), (c) is just the normal way to make the set explicit. |
| Q2 | c5 quotes the grouped form `struct Config { port: Int; required: Int [positional 0] }`, while the producer emits per-row `struct Config` / `field Config.port: Int = _` / `field Config.required: Int [positional 0]`. | (a) c5 means the meaning, and the per-row form meets it (#6632 c81 precedent). (b) The byte form: the producer gains a grouped struct row, which also changes classifier matching. | (a). Owner decides, and no worker rewords the criterion. |
| Q3 | v4 → v5 receipts are "incomparable". D-API-SURFACE1 says "Publication refuses missing coverage or incomparable old receipts, rather than guessing" and "Accepting the local baseline never resets release history". | (a) Refuse until a manual registry migration. Strict, and blocks every existing package. (b) One "first release on schema 5" per package with a visible banner. Pragmatic, but it resets the comparison once, so it **needs an amendment to D-API-SURFACE1**; it is not available within the ratified scope. (c) Keep inline failure text (no facet), which stays v4-compatible but leaves the F3 collision partly unfixed. (d) Compare in the older schema's projection: for the one transition release, render the candidate's rows as v4 and compare v4 to v4, so nothing is reset; the next release compares v5 to v5. The transition release is classified with today's v4 precision, no worse. The cost is that publication keeps a v4 reader and a v4 projection of the candidate while v4 receipts remain the latest baseline; those receipts are immutable registry data, not a retired source form. The in-repo precedent is the v2-upgrade comparison test `v2_snapshot_upgrade_matches_duplicate_inline_leaves` (`Compiler/JetCLI/Tests/PublicAPIPorts.jet:205`). | (d), or (a) if the owner prefers strictness. (b) only through an amendment ballot. |
| Q4 | Where do compiler identity and target/config coverage live, and what is a coverage value? | (a) Identity in receipt only, and `coverage` as the target+profile set in both files. (b) Both in both files, which churns on upgrade. | (a). Coverage starts as the single default target/profile. Multi-target sheets are a follow-up criterion. |
| Q5 | Several `.Library` outputs with different entries. | (a) One sheet with sections per output. (b) One sheet per output (`<output>.api`). (c) Refuse until decided. | (c) now. (a) later keeps one file per package, matching one version per package. |
| Q6 | c6's proof filter `Publication/` already selects 12 unrelated tests (`Jetpack/Publication/Tests/NameDistance.jet:19-70`, `PublishAtomicity.jet:9-121`), so it passes vacuously. Workers may not reword a criterion. | (a) Change c6's filter to a dedicated prefix, `Publication/pkg_port_`, and name the five ported tests with it. Exact, and a later unrelated `Publication/` test cannot satisfy c6. (b) Keep `Publication/`, list the co-selected tests as known, and require the five ported names to be listed in the evidence. No criterion change, but the proof stays a superset, and the superset grows with this card: after the renames it also holds the c5 and c7 tests and lane A's equality test, beside the 12 existing ones. | (a). |
| Q7 | Does `jet registry publish --force` survive at all once the semver bypass is gone? It still skips failed build/tests (`Publish.jet:429-433`). | (a) Delete the flag; publishing a failing build is not a beginner path. (b) Keep it for build/test only. | (a), as a separate ballot. This card deletes only the semver arm. |

## 9. Proposed criteria (for the owner and orchestrator to attach; workers do not write Tower)

- **P1 One producer.** `jet check`, `jet registry publish`, `jet inspect exports` and SemIndex build call one driver row function. A test proves Check-capture rows equal Doc-mode rows for `#CLI`, unit, reexport and cap fixtures. Proof: `jet test Compiler --profile packages --filter Publication/public_api_producer_`.
- **P2 One committed sheet.** `.jet/cache/api/` is no longer written or read. The lock fingerprint and `act` receipts read `package.api`. Proof: cases `Pkg/cli_publish_semver_gate_e1218` and `Receipts/one_kind_for_results_goldens_budgets_api` assert `package.api`, and a repo grep finds no `.jet/cache/api` outside history and audits.
- **P3 No lowering bypass.** E1218/E2612/E2601 fix texts and `Docs/Spec/registry-tiers.md` contain no `--force` semver bypass, and `publish --force` below the minimum is refused (step 6 of `publish_minimum_semver`).
- **P4 Canonical failure facet.** Each fn row has exactly one failure facet. A written-union reorder is no change, open-set growth is minor, and `?` is incomparable. Proof: steps 3–4 of `publish_failure_set_major` plus unit tests in `Jetpack/Publication/Tests/Diff.jet`.
- **P5 `--locked` read-only.** `jet check --locked` refuses a missing, stale or incomparable sheet with E2617 and writes nothing. Proof: `ui` filter `api_promise_sheet_stale` plus a `cases` step.
- **P6 Failed checks never write.** Proof: step 5 of `accept_api_rewrites_sheet`.
- **P7 Measured cost.** A `jet perf` record of `jet check` with and without the API capture on two different libraries is attached as evidence (record, not gate).
- **P8 One order, fail-closed parse.** The parser rejects an out-of-order, duplicate or unknown-header line, and the `": fn"` branch is gone. Proof: `jet test Jetpack/PackageModel/Tests --filter api_snapshot_`. Today that filter selects zero tests: the two existing tests in `Jetpack/PackageModel/Tests/CapabilityDigest.jet` are named with spaces ("api snapshot render round trips through parse" at `:5`, and "api snapshot line names end at the first signature delimiter" at `:22`). The new P8 tests carry the literal `api_snapshot_` prefix, and the two existing tests are renamed to it (for example `api_snapshot_render_round_trips_through_parse`), so the filter selects every one of them.
- **P9 (F11) One count.** `jet_driver_budget_facts.public_api_items` counts canonical rows.
- **P10 (c6) Exact proof filter.** c6's proof selects exactly the five ported pkg.rs tests, per the Q6 outcome: under (a), `jet test Compiler --profile packages --filter Publication/pkg_port_` selects five tests and no other; under (b), the evidence lists every co-selected `Publication/` test (the 12 existing ones plus the renamed c5 and c7 tests and lane A's equality test) and the five ported names.
- **P11 (F15, F16) Clean cutover.** `PackageFiles.jet:278-284` no longer claims `.jet/cache/api` is committed (the doc is corrected or deleted with the subdir). Every tracked `.jet/lock` the fingerprint move reaches is regenerated in the cutover commit. All 29 tracked `.Library` packages carry a committed `package.api`. A repo-wide `jet check --keep-going` on the batch compiler leaves `git status --short` empty.

## 10. Binding cutover list

| Path | Change | Lane |
|---|---|---|
| `Compiler/JetDriver/Source/Driver/PublicAPI.jet` (new) | Receives the row projection; `public_api` request capture | A |
| `Compiler/JetDriver/Source/Driver/Pipeline.jet` | Request field; Check mode served by the existing checked projection (lift the Program-only refusal at `:7261-7262` when `public_api` is set; no new comptime read); (P9) budget count | A |
| `Compiler/JetCLI/Source/CLI/Publish.jet` | Wave 1 (A): delete `jet_cli_public_api_rows`, `_prefix`, `_module` and call the driver, keeping the `jet_cli_publish_public_api` signature. Wave 2 (C2): delete the semver `force ->` arm, print the minimum, spawn `check --locked`, delete the `.jet/cache/api` write, write receipt headers. | A then C2 |
| `Compiler/JetCLI/Source/CLI/InspectExports.jet` | Calls the driver function | A |
| `Compiler/JetCLI/Tests/PublicAPIProducer.jet` (new) | Equality test `Publication/public_api_producer_check_rows_equal_publish_rows` | A |
| `Compiler/JetFoundation/Source/Facts/PublicAPIDiff.jet` (new) | Moved classifier, `PublicAPIChange`, failure rule table | B |
| `Compiler/JetFoundation/Source/Facts/PublicAPI.jet` | Doc lists every emitted kind and the facet | B |
| `Compiler/JetSema/Source/Sema/PublicAPI.jet` | Failure facet rendering; union canonical order; no bare-`T` for `Result(T, Err)` | B |
| `Jetpack/Publication/Source/Diff.jet` | Delete the moved functions and `PublicationBreakingChange`; call the foundation; inline E1218/E2612/E2601 text without `--force`; `Incomparable` refuses | B |
| `Jetpack/Publication/Source/Registry/Artifact.jet` | Read and write v5; refuse a schema or coverage mismatch. Under Q3(d) only, also read a v4 baseline receipt and compare it against a v4 projection of the candidate for the transition release | B |
| `Jetpack/PackageModel/Source/Store/CapabilityDigest.jet` | Wave 1 (B): v5 header, order verification, delete `": fn"`. Wave 2 (C2): digest reads `package.api`. | B then C2 |
| `Jetpack/Publication/Tests/Diff.jet`, `Jetpack/Publication/Tests/PkgIntegrationPolicy.jet`, `Jetpack/Provider/Tests/PackageFetch.jet` | Migrate to records and v5 | B |
| `Jetpack/PackageModel/Tests/CapabilityDigest.jet` | Migrate to v5; rename the two existing tests (`:5`, `:22`) to the `api_snapshot_` prefix; add the P8 tests with that prefix | B |
| `Compiler/JetCLI/Tests/PublicAPIPorts.jet` | Rename the c5 and c7 tests to `Publication/…` (c5 as `Publication/public_api_producer_cli_typed_default_is_not_frozen_as_positional`) and the five c6 tests to `Publication/pkg_port_<same name>` (Q6, P10); migrate to `PublicAPIChange`; update the facet strings (`:120`) | B |
| `Docs/Spec/Reference/build-and-language-tools.md:538` | v5 format, `reexport` kind, facet, header split | B |
| `Compiler/JetCLI/Source/CLI/APIPromise.jet` (new) | The `jet check` gate (§5.4) | C1 |
| `Compiler/JetCLI/Source/CLI/Front.jet`, `Host.jet`, `CanvasDev.jet`, `Previews.jet`, `Entry.jet`, `RemoteRun.jet`, `TestSettingLayers.jet` | `api` field on `JetCLIPlan.Check` and `JetCLIPlan.CheckWorkspace` at every match site and named constructor (§5.4 list); parse `--accept-api`/`--locked` | C1 |
| `Compiler/JetCLI/Source/CLI/Publish.jet:819`, `Compiler/JetCLI/Source/CLI/ActReceipts.jet:53` | The two wildcard match lines only, before C2 opens either file (§11) | C1 |
| `Compiler/JetCLI/Tests/CommandModel.jet`, `FrontDoor.jet`, `InspectionRoots.jet`, `PolicyExplain.jet`, `RegistrationExplain.jet` | Test match sites (§5.4 list) | C1 |
| `Compiler/JetFoundation/Source/Registry/CLICommands.jet` | `check` usage, `--accept-api` row, `--locked` names check | C1 |
| `Compiler/Prelude/Diagnostics.jet` | E2616, E2617 (what/why/fix); E1218/E2612/E2601 fix text without `--force` | C1 |
| `Tests/UI/api_promise_changed/`, `Tests/UI/api_promise_sheet_stale/` (new) | UI project snapshots | C1 |
| `Tests/Cases/Pkg/accept_api_rewrites_sheet.case` (+ fixture) | c2 proof | C1 |
| `Compiler/JetTestKit/Source/UI.jet` (only if needed) | Library entry discovery for project fixtures | C1 |
| `Compiler/JetCLI/Source/CLI/ActReceipts.jet` | Reads `package.api` | C2 |
| `Compiler/JetFoundation/Data/Syntax/PackageFiles.jet` | `API_CACHE_SUBDIR` → `PACKAGE_API_FILE`; the stale "committed with the package" doc at `:278-284` is corrected or deleted with the subdir | C2 |
| `Compiler/JetEnvironmentNames/Source/EnvironmentNames.jet` | Delete `ENV_JET_API_CACHE_DIR` if no reader remains | C2 |
| `Tests/Cases/Pkg/publish_minimum_semver.case`, `Tests/Cases/Pkg/publish_failure_set_major.case` (+ fixtures) | c3 and c4 proofs | C2 |
| `Tests/Cases/Pkg/cli_publish_semver_gate_e1218.case`, `cli_publish_auto_keygen_entropy_failure_mutates_nothing.case`, `Tests/Cases/Receipts/one_kind_for_results_goldens_budgets_api.case`, MemFacts API-row cases | `package.api` paths, v5 rows | C2 |
| `Tests/Fixtures/JetpackDiagnostics/publish_semver_e1218.stderr`, `publish_version_too_small_e2612.stderr`, `publish_cap_widened_e1218.stderr` | Fix text without `--force` | C2 |
| `Docs/Spec/registry-tiers.md:75-86`, `Docs/Spec/spec.md` (E1218/E2612 passages near 3522 and 4422), `Docs/Spec/Reference/packages-and-builds.md` | Never lower, `package.api`, `jet check` gate | C2 |
| Every tracked `.jet/lock` the fingerprint move reaches (23 lock files are tracked at this commit) | Regenerated in the cutover commit; the commit body names the one-time fingerprint change (F15, A17) | C2, after the wave-2 build |
| `package.api` (new) beside each of the 29 tracked `package.jet` files with a `.Library` output; any UI snapshot or case whose output still changes | Written once by `jet check --accept-api` on the wave-2 batch compiler and committed; snapshot and case updates carry their reason in the commit body (F16, A18) | C1, after the wave-2 build |

Deleted outright, with no shim (greenfield): `PublicationBreakingChange`, the CLI row functions, the `": fn"` parse branch, `.jet/cache/api` (writer and readers), and the semver `--force` arm. A v4 receipt reader survives only if Q3 resolves to (d), and only for reading immutable v4 receipts.

## 11. Worker briefs

Common rules for every worker:
- Zero per-worker compiler builds. The orchestrator runs one build per wave under the heavy-job lock.
- No unfiltered suites.
- No Tower writes.
- Do not touch files outside your list.
- Never reword a criterion. A finding that does not fit goes back to the orchestrator.
- Wave 1 runs lanes A and B in parallel. Wave 2 runs lanes C1 and C2 in parallel after the wave-1 build is green, with one ordering rule inside the wave: C1 edits the match lines `Publish.jet:819` and `ActReceipts.jet:53` first, and C2 opens those two files only after that edit is in, so no two workers hold one file at once. C2 starts with its other files. After the wave-2 build, C1 runs the `package.api` sweep and C2 regenerates the tracked locks (§10). The cap is 3 concurrent; the third slot stays free for other cards.

### Lane A: one producer (wave 1)

- **Files:** `Compiler/JetDriver/Source/Driver/PublicAPI.jet` (new), `Compiler/JetDriver/Source/Driver/Pipeline.jet`, the JetDriver package export list, `Compiler/JetCLI/Source/CLI/Publish.jet` (row functions only), `Compiler/JetCLI/Source/CLI/InspectExports.jet`, `Compiler/JetCLI/Tests/PublicAPIProducer.jet` (new).
- **Do:**
  1. Move the projection into the driver.
  2. Add the `public_api` request field. In Check mode with `public_api` set, serve the request through the existing checked projection: lift the `request.mode != Program` refusal at `Pipeline.jet:7261-7262`. Add no comptime read; the projection already applies the values at `:8886-8890` without replacing `registration_graph`.
  3. Keep the `jet_cli_publish_public_api` signature unchanged (lane B's tests call it).
  4. Write the equality test over the `#CLI`, unit-family, reexport and cap fixtures.
  5. Record `jet perf` for `jet check` on two different libraries, with and without capture (P7).
- **Must not touch:** sema `PublicAPI.jet`, `Diff.jet`, `PublicAPIPorts.jet`.
- **Proof:** `jet test Compiler --profile packages --filter Publication/public_api_producer_` (orchestrator build), and `jet inspect exports` output unchanged on `Tests/Cases/Pkg` fixtures.

### Lane B: classifier, format, failure facet, test renames (wave 1)

- **Files:**
  - `Compiler/JetFoundation/Source/Facts/PublicAPIDiff.jet` (new) and `PublicAPI.jet`
  - `Compiler/JetSema/Source/Sema/PublicAPI.jet`
  - `Jetpack/Publication/Source/Diff.jet` and `Source/Registry/Artifact.jet`
  - `Jetpack/PackageModel/Source/Store/CapabilityDigest.jet` (format only)
  - `Jetpack/Publication/Tests/Diff.jet` and `PkgIntegrationPolicy.jet`
  - `Jetpack/PackageModel/Tests/CapabilityDigest.jet`
  - `Jetpack/Provider/Tests/PackageFetch.jet`
  - `Compiler/JetCLI/Tests/PublicAPIPorts.jet`
  - `Docs/Spec/Reference/build-and-language-tools.md`
- **Do:**
  1. Implement §5.2–5.3. Run the narrowing probe (two packages, exhaustive caller) and pin the rule. Breaking is the default until proven.
  2. Rename the c5 and c7 tests to `Publication/…`, the five c6 tests to `Publication/pkg_port_<same name>`, and the two existing `CapabilityDigest.jet` tests to the `api_snapshot_` prefix.
  3. Delete `PublicationBreakingChange` and `": fn"`.
  4. Make the parser verify order.
  5. Give the inline `publication_e1218`/`e2612`/`e2601` text no `--force` sentence.
- **Must not touch:** CLI sources, `Diagnostics.jet`, cases.
- **Proof:**
  - c6: under Q6(a), `jet test Compiler --profile packages --filter Publication/pkg_port_` selects exactly five tests; under Q6(b), `--filter Publication/` with every co-selected test and the five ported names listed in the evidence (P10)
  - `--filter Publication/physical_unit_` (c7)
  - `jet test Jetpack/Publication/Tests --filter Publish/`
  - `jet test Jetpack/PackageModel/Tests --filter api_snapshot_`

### Lane C1: the `jet check` gate and diagnostics (wave 2)

- **Files:**
  - `Compiler/JetCLI/Source/CLI/APIPromise.jet` (new);
  - in `Compiler/JetCLI/Source/CLI/`: `Front.jet`, `Host.jet`, `CanvasDev.jet`, `Previews.jet`, `Entry.jet`, `RemoteRun.jet`, `TestSettingLayers.jet`, plus the single match lines `Publish.jet:819` and `ActReceipts.jet:53` (edited first, then handed to C2);
  - in `Compiler/JetCLI/Tests/`: `CommandModel.jet`, `FrontDoor.jet`, `InspectionRoots.jet`, `PolicyExplain.jet`, `RegistrationExplain.jet` (match sites only);
  - `Compiler/JetFoundation/Source/Registry/CLICommands.jet`, `Compiler/Prelude/Diagnostics.jet`;
  - `Tests/UI/api_promise_changed/`, `Tests/UI/api_promise_sheet_stale/`, `Tests/Cases/Pkg/accept_api_rewrites_sheet.case` (+ fixture);
  - `Compiler/JetTestKit/Source/UI.jet`, only if library entries need discovery;
  - after the wave-2 build: the 29 new `package.api` files and any snapshot or case the sweep changes (§10).
- **Do:** implement §5.4 exactly (the table, writers, workspaces, the `.CheckWorkspace` field and the multi-library refusal). Register E2616/E2617 after confirming both are free. Cut over the E1218/E2612/E2601 registry fix text. After the wave-2 build, run the `package.api` sweep.
- **Proof:**
  - `jet test Compiler --profile ui --filter api_promise_changed` (c1)
  - `--filter api_promise_sheet_stale` (P5)
  - `jet test Compiler --profile cases --filter accept_api_rewrites_sheet` (c2, P6)
  - `jet test Tests/Guards --filter diagnostics_coverage`
  - after the sweep, a repo-wide `jet check --keep-going` leaves `git status --short` empty (P11)

### Lane C2: publish, receipts, lock input, cases and docs (wave 2)

- **Files:** `Compiler/JetCLI/Source/CLI/Publish.jet` and `ActReceipts.jet` (opened only after C1's match-line edit is in), `Jetpack/PackageModel/Source/Store/CapabilityDigest.jet` (digest source only), `Compiler/JetFoundation/Data/Syntax/PackageFiles.jet`, `Compiler/JetEnvironmentNames/Source/EnvironmentNames.jet`, the cases and fixtures listed in §10, `Docs/Spec/registry-tiers.md`, `Docs/Spec/spec.md` (E1218/E2612 passages), `Docs/Spec/Reference/packages-and-builds.md`, and, after the wave-2 build, the tracked `.jet/lock` files the fingerprint move reaches.
- **Do:** implement §5.5 and write `publish_minimum_semver` (six steps, baseline 1.0.0) and `publish_failure_set_major` (five steps) as specified in §4. Correct or delete the stale `PackageFiles.jet:278-284` doc. After the wave-2 build, regenerate the reached locks and name the fingerprint change in the commit body.
- **Must not touch:** `Diagnostics.jet` (C1), `Front.jet` (C1), and the C1 match lines in `Publish.jet`/`ActReceipts.jet`.
- **Proof:**
  - `jet test Compiler --profile cases --filter publish_minimum_semver` (c3)
  - `--filter publish_failure_set_major` (c4)
  - `--filter cli_publish_` and `--filter one_kind_for_results_goldens_budgets_api` (P2 regressions)

## 12. Verification plan (batch close gate)

On the wave-2 batch compiler:

1. Each criterion's own proof command (c1–c7) plus P1–P11, with each test's count recorded. Zero selected tests is a failure. So is a proof that selects tests other than the ones it names, unless the Q6 outcome is (b) and the co-selected tests are listed (c6, P10).
2. `jet check --keep-going` across the repo, followed by an empty `git status --short` (P11).
3. `jet test Tests/Guards`.
4. LaneCheck's checks: greenfield, `decisions.jet`, `card_citations.jet`, `diagnostics_coverage`.
5. A repo-wide search for `.jet/cache/api`, `PublicationBreakingChange`, `--force` in semver texts and `api_version = 4` must return only audits and history, plus the v4 receipt reader if Q3 resolves to (d).
6. The `jet perf` records from lane A attached as evidence.
7. Record the compiler identity with every result.

Q1–Q7 stay open until the owner rules, and no worker implements an option for them beyond the interim behavior stated in §5.
