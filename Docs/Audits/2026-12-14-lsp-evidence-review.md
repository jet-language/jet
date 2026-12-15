# Design Review: The LSP stays current — open criteria of the G2 LSP card (#6903)

- **Date:** 2026-12-14
- **Base:** `dev@743ace5c7a0` (detached review worktree, clean)
- **Host compiler seen:** `jet a0.0.47 (b818104241, 2026-12-06)`. Nothing was run with it (see Evidence method).
- **Card:** #6903, Epoch G2, phase `ready`, lane implement, 2 of 2 decisions ratified.
- **Scope:** the open criteria **c5, c7, c14, c27**, the reviewer proof still owed for **c10** (met, not verified), and the adversarial findings about verified criteria that the orchestrator has to route. c3 closed as a duplicate and moved to #6960 c10, so it is out of scope.

## Verdict

**GO for c14 and c27 as written. CONDITIONAL GO for c5 and c7.** The conditions are below.

1. **c5: the current matrix is not evidence of c5.** Of the 65 applicable cells, 34 cite one file, `lsp_feature_construct_matrix.case`. Reading it line by line, that file exercises only 9 of them. The validator checks only that each witness file exists and contains `jet self lsp`. That is the "one happy-path witness" pattern the original semantic-coverage card ruled out (#3411 c5). Three N/A rows contradict the code. c5 needs three things:
   - a matrix contract that binds every witness to its cell;
   - a construct axis that comes from a registry, so it cannot drift;
   - server work for the cells that become honest gaps.

   This review gives the design. The worker must not narrow the construct list to fit what works today.
2. **c7: nothing exists yet for any editor.** There is no Neovim asset and no scripted client run. `editor_extension_starts_lsp.case` is a mock of the `vscode` module, not an editor. The design below needs no new syntax. It does need **three owner gates** before W4 can finish:
   - whether VSCodium counts as "VS Code";
   - whether a new npm devDependency (`@vscode/test-electron`) is allowed, or whether to drive the installed binary instead (recommended);
   - whether `neovim` gets added to the flake dev shell.
3. **c27 cannot be judged today.** The proof case measures the wrong package: `Compiler/JetLexer`, 16 files, while its comment claims a JetFoundation copy. It takes one cold sample per side. The 125 s figure in the criterion predates the diagnostics-first fast path (it landed in 8c35071b898, 2026-12-12, after the 2026-11-27 measurement). The case must be rewritten to measure the criterion's own file before anyone writes a performance fix. If a fix is still needed, the structural one (publish the open file before the rest of the package) is a scheduling policy. The card forbids choosing that silently, so it needs a ballot.
4. **c14 is mostly evidence work.** Both LSP rows already left `Tests/known-failing.tsv`. The remaining row (line 189) gives a stale reason. The pinned interpreter versions are GNU bash 5.3.15, Python 3.14.7 and node v24.19.0 (each on all 29 rows of `Tests/AgentWorkloads/baselines/receipt.tsv`), and the flake's locked inputs provide exactly those versions, so the failure is very likely the case running outside the flake shell. This is inferred, not run.
5. **Owner-level findings outside the open criteria** (§6), none of which this review may reopen:
   - the embedded-region implementation is compiler-code HTML/Markdown parsing, which the ratified host-document decision (option E) rules out;
   - the per-request re-check and the two compile modes (`Requests.jet:11-58`, `Server.jet:97-140`) diverge from D-LSP-SESSION1=A and D-LSP1=C, both current. This is a defect to card, not an architecture to re-ballot (§6.2);
   - pull diagnostics can come from the Doc-mode check rather than the Check-mode verdict.

## Evidence method

**Static reading only.** A heavy ship build held the machine's one-heavy-job lock for this whole review. Under the one-heavy-job rule I therefore ran:

- no `jet test`;
- no `jet check`;
- no timed measurement;
- no editor.

Every behavioral claim below comes from reading source, cases, git history and Tower records on `dev@743ace5c7a0`. Claims that need a run are marked **(needs run)**, and each one appears as a verification step in a worker brief. Reads were: the card JSON and its decisions, D-LSP1, D-LSP-SESSION1, D-EMBED-REGION1, the origin cards #3411 and #3413, `Compiler/JetLSP`, `Compiler/JetCLI/Source/CLI/LSP.jet`, `Compiler/JetTestKit`, `Tests/Cases/LSP` (about 130 cases, 31 JetLSP test files), `Tools/Editors` and `flake.nix`/`flake.lock`.

## 1. Strongest existing solutions

| System | Mechanism worth taking | What Jet should take / reject |
|---|---|---|
| **rust-analyzer** (`crates/ide/src/*` tests, `test_utils::extract_annotations`, `$0` cursor fixtures; salsa query engine) | Every IDE feature test is a fixture. The cursor (`$0`) and the expected ranges (`//^^^ def`) sit inline next to the code they test. One feature × one construct makes one test function. Salsa makes a re-check demand-driven per query. | Take the **cell-bound witness**: each assertion carries the cell it proves. Take salsa as the reference for the shape D-LSP1=C and D-LSP-SESSION1=A already bind (one incremental compiler-service query cache on the one compiler session); only the open-file-first scheduling choice is an owner gate (G-C27). Reject inline cursor syntax: Jet's kit already has `# comment` lines, and adding a marker grammar would be a new test-kit surface. |
| **gopls** (`gopls/internal/test/marker`, `.txtar` marker tests; `integration/` regtests with a fake client and real editors in `gopls/integration`) | Marker tests: `//@ def(src, dst)`, `//@ rename(...)`. One file can hold many cells, but each marker is one named assertion. A separate regtest layer drives a real-ish client, with versions pinned in the test env. | This confirms both layers that c5 and c7 ask for: a semantic cell matrix, plus an editor matrix pinned to versions. Take "each marker is an assertion". |
| **TypeScript tsserver** (`tests/cases/fourslash/*.ts`, `verify.*` per marker `/*1*/`) | Fourslash: named markers and one `verify.goToDefinition`/`verify.rename` per marker, across thousands of construct-specific files. | It shows that construct coverage is many small files, not one omnibus file. That supports giving each witness its own `# cell:` block. |
| **clangd** (`clang-tools-extra/clangd/test/*.test`, lit + `FileCheck`; `unittests/` with `Annotations` `[[range]]`/`^`) | Lit tests replay raw JSON-RPC transcripts (the same shape as Jet's `.case` sessions). Unit tests use `Annotations`. | Jet's `.case` session form already matches lit. It needs no new runner. |
| **Neovim** (`test/functional/plugin/lsp_spec.lua`, `nvim --headless`, `vim.lsp.start` / 0.11 `vim.lsp.config`+`vim.lsp.enable`) | Headless Neovim runs the real built-in client against a real server and asserts buffer state from Lua (`vim.lsp.buf_request_sync`, `vim.diagnostic.get`). | This is the c7 Neovim driver. Lua is Neovim's host language, which AGENTS.md allows for editor extensions. |
| **VS Code** (`@vscode/test-electron` / `@vscode/test-cli`; the product's own `--extensionDevelopmentPath` + `--extensionTestsPath` CLI flags) | The extension host runs a test module inside a real VS Code window. The test-electron package mostly just downloads a build. The CLI flags are built into the product, VSCodium included. | Drive the **installed** binary with the built-in flags under Xvfb, so no new npm dependency is needed (owner gate G-C7b). Whether VSCodium may stand in for Microsoft VS Code is owner gate G-C7a. |
| **Zed** (extension API `language_server_command`, `lsp.<server>.binary.path` setting; no headless test host) | Zed has no extension test runner. The visible-result proof can only come from driving the real UI (Xvfb + input + screenshots) and a protocol transcript. | Use the `binary.path` setting to point Zed at a recording proxy. Bind every limitation to the Zed version. |

Sources: rust-analyzer `crates/test-utils/src/fixture.rs` and `crates/ide/src/goto_definition.rs` tests; gopls `gopls/internal/test/marker/doc.go`; TypeScript `tests/cases/fourslash/fourslash.ts`; LLVM `clang-tools-extra/clangd/test/`; Neovim `test/functional/plugin/lsp_spec.lua` and `:help lsp-config`; VS Code docs "Testing Extensions" (`--extensionTestsPath`); Zed docs "Language Server Extensions", `lsp.*.binary`. These are cited from knowledge of the upstream trees. No network was used in this review.

## 2. Per-criterion analysis

### c5 — semantic feature × construct matrix

**Criterion (verbatim essentials):** "Every applicable semantic feature and Jet construct cell has a witness test or a reasoned N/A: navigation, references, rename, completion and hierarchy follow checked identity across files, generics, shadowing and generated origins and stay version-correct during broken edits." Proof: cases filter `LSP/lsp_feature_construct_matrix`.

**State on `dev@743ace5c7a0`:**

- `Tests/Cases/LSP/lsp-feature-construct-matrix.tsv:1-73` crosses 8 features with 9 "constructs": 65 applicable cells and 7 N/A.
  - Features: hover, definition, references, rename, completion, hierarchy, implementation, signature_and_diagnostics.
  - "Constructs": functions_and_calls, structs_fields_and_methods, enums_and_variants, traits_and_impls, generics_and_aliases, cross_file_imports, shadowing_and_locals, generated_and_foreign_origins, broken_incremental_edits.
  - That axis mixes declaration kinds with contexts. It was hand-picked, so a new construct never fails it.
- 34 applicable cells cite `Tests/Cases/LSP/lsp_feature_construct_matrix.case` (124 lines). By line-by-line reading it exercises **9**:
  - hover × enums (id 2, "Mode: enum");
  - hover × cross_file;
  - definition × shadowing (id 4);
  - references × cross_file (id 5, 3 results);
  - references × shadowing;
  - rename × shadowing (id 6);
  - rename × broken edits (id 15 −32803 / id 16);
  - completion × traits (id 12, "describe");
  - hierarchy × cross_file (id 8, "wrapper").
- **The other 25 citations have no assertion behind them.** TSV lines 5, 10, 13, 14, 19, 21, 23, 24, 28, 30, 32, 33, 40, 42, 44, 46, 51, 55, 60, 61, 64, 66, 67, 68, 71. For example, implementation × cross_file is cited, but the impl sits in the same file (`lib.jet`) as the trait.
- `Compiler/JetLSP/Tests/LSP/FeatureMatrix.jet:104-164` (`lsp_matrix_validate`) checks only three things:
  - the witness file exists;
  - it is not known-failing;
  - it contains `jet self lsp`.

  N/A honesty is a four-word blacklist at `:151-153` ("unimplemented", "not implemented", "todo", "not yet").
- **N/A rows that contradict code or the spec:**
  - `implementation × enums_and_variants` (TSV line 58) is N/A. But `Compiler/JetLSP/Source/LSP/Implementation.jet:45-46` resolves trait impls on `.Enum(enumeration)`.
  - `hierarchy × generated_and_foreign_origins` (line 54) is N/A with the reason "no handwritten call/type hierarchy graph". But generated modules are "checked with the program like hand-written code" (`Compiler/JetFoundation/Data/Syntax/Spellings.jet:55`), and `Hierarchy.jet` has no origin handling at all. The gap is real, not inapplicable.
  - `rename × generated_and_foreign_origins` (line 36) describes a refusal. A refusal is behavior, so it needs a witness (the `-32803`-style error), not an N/A.
- `signature_and_diagnostics` is two features in one cell. One witness cannot prove both.
- The "generated origin" in the matrix case is a hand-written file placed under `.jet/generated/`. The path heuristic `Navigation.jet:367-369` recognizes it. It proves the path rule, not identity through a build-graph-generated module. A real build-graph witness exists (`lsp_definition_uses_build_graph_generated_source.case`) but covers definition only.
- The origin plan (#3411 plan, "Changes 1") named the construct registries as the axis: "declarations, scopes, imports, generics, traits, effects, patterns, enums, raw and interpolated strings, entry forms, generated origins and incomplete edits". The present TSV drops effects, patterns, strings and entry forms.
  - Its feature axis also drops applicable methods from `lsp-3.18-inventory.tsv`: `typeDefinition`, `declaration`, `documentHighlight`, `semanticTokens/*`, `inlayHint`, `documentSymbol`, `codeAction`.
  - The first three already have cases. They are absent from the matrix, not missing from the server.

**Design (binding for W1/W2):**

1. **Construct axis from the registry.** The construct axis is `NAME_CASE_CATEGORIES` (`Compiler/JetFoundation/Data/Syntax/Spellings.jet:239-276`, 36 declaration categories). The validator imports it and fails on any category with no family mapping.
   - A committed table `Tests/Cases/LSP/lsp-construct-families.tsv` (`category family reason`) maps each category to one identity family.
   - The families follow `SemKind` (`Compiler/JetSemIndex/Source/SemIndex/Types.jet:85-98`): Module, Function, Struct, Enum, Trait, Tag, Type, Const, EnumVariant, Field, Local, Param.
   - Some categories have no `SemKind`. Provisional, from static reading, to be confirmed against `Build.jet` by W2: type parameter, marker, state/state type, unit family/unit member, grammar, loop label, trait constant, config name, context key. Each of these becomes **its own family**, so the gap is visible rather than folded in.
   - Non-name constructs from the origin plan form a third axis group, `syntax:`: effect rows, patterns, interpolated/raw strings, entry forms. Those rows are written out by hand, and the validator checks their names against a closed list in the validator.
2. **Feature axis tied to the inventory.** Each matrix feature names the 3.18 methods it covers, for example `rename = textDocument/prepareRename,textDocument/rename`. The validator requires every listed method to be `applicable` in `lsp-3.18-inventory.tsv`. It also requires every applicable method in categories `navigation`, `intelligence`, `refactoring`, `hierarchy`, `tokens`, `structure` to be listed under some feature.
   - Splitting `signature_and_diagnostics` into `signature_help` and `diagnostics` follows from this.
3. **Context axis, which the criterion text itself requires.** The contexts are `cross_file`, `generics`, `shadowing`, `generated_origin` and `broken_edit`. They are crossed with navigation (definition, typeDefinition, implementation), references, rename, completion and hierarchy. That makes 5 × 5 explicit rows.
   - `generated_origin` must be witnessed through a **build-graph** generated module, not a hand-placed path.
4. **Cell-bound witnesses.** A witness is `file.case#feature/subject`.
   - The case must contain the line `# cell: feature/subject`, followed by at least one `json:` or `stdout:` assertion before the next `# cell:` line or `send`.
   - The validator checks this statically. `jet test --profile cases` proves the behavior.
   - This reuses the kit's existing `#` comment form. **No new test-kit syntax.**
5. **Closed N/A classes in place of the word blacklist.** An N/A reason must start with one of two classes:
   - `protocol-domain:` (the LSP spec defines the method only over other kinds; for example, call hierarchy is over callables). The validator checks the family against a per-feature domain list in `FeatureMatrix.jet`.
   - `no-source-name:` (the construct has no name a client can point at).

   A refusal is never N/A. "Not built yet" is never N/A: it stays an `applicable` row that fails.
6. **Negative tests in `FeatureMatrix.jet`:**
   - an untagged witness;
   - a tag with no following assertion;
   - an unknown name category;
   - an inventory method with no feature;
   - an N/A with the wrong class;
   - an N/A reason on a refusal.

**Expected honest outcome:** several new families will have no identity in `SemIndex` (type parameters, loop labels, trait constants, markers outside `MarkerHover.jet`). Their rename and references cells then fail until W2 adds identities. **That is the real cost of c5, and the batch must carry it rather than relabel it N/A.**

### c7 — VS Code, Zed and Neovim client matrix

**Criterion (verbatim essentials):** "VS Code, Zed and Neovim each run the real server against the client matrix with correct visible results, with limitations evidenced and bound to versions. Proof: a scripted client-matrix run per editor under Tools/Editors, its report committed under Docs/audits." The repo directory is `Docs/Audits/`. The orchestrator should record that casing in the evidence and must not reword the criterion.

**State:**

- `Tools/Editors/` holds `Vscode/`, `Zed/`, `TreeSitter/` and `jet.tmGrammar`. **No Neovim asset** and no client-matrix script exist.
- `Tests/Cases/LSP/editor_extension_starts_lsp.case` runs `smoke.js`, a mock of the `vscode` module.
- Host tools: VSCodium 1.116.02821 (`codium`, no `code`), Zed 1.3.6 (`zeditor`) and `Xvfb`. Missing: `nvim` and `xvfb-run`.
- `Tools/Editors/Vscode/extension.js` `findServer` (`:40-67`) tries `jet.executablePath`, then the **legacy** `jet.languageServerPath`, then `jet` on PATH. Under the greenfield rule the legacy setting should be gone.
  - `:1` says "(M6 phase 4)". `package.json`'s description carries "(M13)". Both are milestone tags in shipped text.
- `Tools/Editors/Zed/WasmSrc/src/lib.rs` (51 lines) tries `lsp.jet-lsp.binary.path`, then `worktree.which("jet")`, with args `self lsp`. `Tools/Editors/Zed/extension.wasm` (291,856 bytes) is a committed build artifact.

**Design:**

1. **`Tools/Editors/ClientMatrix/Proxy.jet`** is a Jet recording proxy. It spawns the real `jet self lsp`, forwards both directions, and writes a JSONL transcript (direction, time, message). `core.process` already provides piped `spawn`, `read_bytes` and `write_bytes` (`Core/Process/Process.jet:1296-1548`), and two `#Task` branches pump the two directions.
   - This keeps the server unchanged. It deliberately avoids a server `--transcript` flag, which would be a new CLI flag and so an owner gate.
2. **`Tools/Editors/ClientMatrix/matrix.tsv`** has columns `row editor action expected status limitation`.
   - Rows are the applicable `lsp-3.18-inventory.tsv` methods that have a visible editor surface, plus the #3413 rows: inline-package single file, multi-file project, invalid-code recovery, quiet lint presentation, executable selection.
   - `status` ∈ {`pass`, `limited`}. A `limited` row needs a limitation text, the editor version and a transcript or screenshot pointer. **"untested" is not a status**; such a row fails.
3. **Neovim.** `Tools/Editors/Neovim/` holds:
   - `ftdetect/jet.lua`;
   - `lua/jet/init.lua`, which calls `vim.lsp.config('jet', {cmd = {'jet','self','lsp'}, filetypes = {'jet'}, root_markers = {'package.jet','.git'}})` and `vim.lsp.enable('jet')`;
   - a README.

   `Tools/Editors/ClientMatrix/Neovim.lua` runs under `nvim --headless --clean -u NONE` and asserts through `vim.lsp.buf_request_sync` and `vim.diagnostic.get`. Neovim is not on the host, so it needs gate G-C7c.
4. **VS Code.** `Tools/Editors/Vscode/Test/ClientMatrix.js` is run by `$JET_VSCODE_BIN --extensionDevelopmentPath=Tools/Editors/Vscode --extensionTestsPath=Tools/Editors/Vscode/Test/ClientMatrix.js --user-data-dir <scratch>` under `Xvfb`. It asserts through `vscode.commands.executeCommand('vscode.executeDefinitionProvider', …)` and related commands, and through `vscode.languages.getDiagnostics`.
   - These flags are built into the product, so no new npm devDependency is needed (G-C7b).
   - The report must name the product (VSCodium vs VS Code) and its version (G-C7a).
5. **Zed.** `Tools/Editors/ClientMatrix/Zed.jet` does the following:
   - writes an isolated Zed settings file that sets `lsp.jet-lsp.binary.path` to the proxy;
   - launches `zeditor` on a fixture workspace under `Xvfb`;
   - drives the default-keymap actions with input injection;
   - takes one screenshot per row.

   Before relying on them, the worker must confirm Zed 1.3.6's isolated-config and dev-extension install flags; this review could not run Zed. Rows that cannot be driven are `limited`, with the Zed version and the transcript as evidence.
6. **Report:** `Docs/Audits/<date>-lsp-client-matrix.md`, where `<date>` is the real date the orchestrator writes into the criterion text when it files the row. It is written from the three runs' outputs and records:
   - the jet identity;
   - each editor's product and version;
   - its settings;
   - the executable path;
   - the transcript digests.

   The raw transcripts go to scratch, not the repo (no build output in commits).

**A matrix row that must be added for c26 (see §6.4):** "executable selection: workspace toolchain preferred over PATH or a hand-set binary". Both extensions prefer the hand-set binary client-side today. The c7 run will expose this, and the report must record it as a failure, not a limitation.

### c14 — the three known-failing rows leave and pass

**State:**

- `LSP/lsp_wave2_navigation_features` was removed from `Tests/known-failing.tsv` in 258c35fea5d.
- `LSP/lsp_mcp_environment_resources_are_read_only` was removed in 1acad2553e2.
- Neither has a recorded passing run on a batch compiler. That run is the remaining proof for both **(needs run)**.
- `Tests/known-failing.tsv:189` still lists `AgentWorkloads/equivalent_adapters_complete_declared_tasks`. Its reason ("pins bash 5.3.15 / python 3.14.7 / node v22.23.2") is stale.
  - `Tests/AgentWorkloads/baselines/receipt.tsv` was re-pinned to node v24.19.0 in 7b38e65d166 (2026-12-11, 29 rows per adapter).
  - The case (227 lines) asserts that each pin equals the live `--version` (lines 33-58). Its header forbids relaxing the pinned versions.
- The interpreters outside the flake shell differ from the pins.
- The flake's locked inputs provide exactly the pinned versions (`flake.lock`, unchanged since 2026-10-24).
- **Inference (needs run):** the case passes inside `nix develop`, and the failure is the environment the case runs in, not the receipt.
- The documented capture command (`Docs/Audits/agent-workload-corpus.md:52-57`) is the retired `cargo test` recorder, and the baselines README names `tests/agent_workloads.rs`. So re-capturing from a different machine is forbidden, and the documented way to re-capture no longer exists.

**Design:**

1. Run the case under `nix develop -c` on the batch compiler. If it passes, remove row 189 with that run as evidence.
2. If it fails inside the flake shell, the fix belongs to the receipt's owner (the corpus card), not to relaxing the pins.
3. Also confirm the service-lifecycle task on a rebuilt jetpack (its fix landed in db186e0a5bf).
4. Fix the stale `tests/agent_workloads.rs` and `cargo test` capture text in `Docs/Audits/agent-workload-corpus.md` and `Tests/AgentWorkloads/baselines/README.md`. Name `Tests/Cases/AgentWorkloads/equivalent_adapters_complete_declared_tasks.case` as the validator. `Tools/Agent/CoreSurfaceLedger.jet:80,128` names the same retired path.
5. The criterion's "no known-failing row names the card for them" also covers rows that cite #6903 for other reasons. W3 lists every `#6903` row in `Tests/known-failing.tsv` and reports them to the orchestrator. It does not touch rows owned by other cards.

### c27 — first publish no slower than `jet check`

**State:**

- `Tests/Cases/LSP/lsp_first_publish_is_no_slower_than_check.case` (17 lines):
  - is opt-in and `requires: tool:node`;
  - drives `LSPFirstPublishNoSlowerThanCheck.fixture/first_publish.mjs`, so its wall time includes node start-up and `initialize`;
  - checks `Compiler/JetLexer/Source/Lexer/Scan.jet` (JetLexer is 16 files, 6,075 lines);
  - asserts `elapsed: lsp <= 1.0 * check` on one cold run each.
- Its header comment ("copies Compiler/JetFoundation and adds a probe module") was copied from `lsp_answers_on_a_large_multi_module_package_within_a_bound.case:1-9`, but the copy and probe steps were not.
- The criterion's file, `Compiler/JetSema/Source/Sema/Comptime/Fold.jet`, sits in JetSema (496 files, 309,062 lines).
- **Path of the first publish:**
  1. `didOpen` (`Compiler/JetLSP/Source/LSP/Requests.jet:136-145`)
  2. `lsp_read_more` (`Loop.jet:59-70`)
  3. `lsp_publish_document_diagnostics` (`Diagnostics.jet:281-328`)
  4. `server.check_diagnostics_with_overlays` (`Server.jet:90-93`)
  5. `JetCLILSPChecker.check_diagnostics` (`Compiler/JetCLI/Source/CLI/LSP.jet:99-172`)

  Step 5 runs a Check-mode compile with Core bodies lent. A `#Task(.Group)` runs alongside it:
  - the toolchain mismatch check (`:305-349`, which hashes every `CORE_DECLARATIONS_BUILT_DIGESTS` file of a toolchain tree);
  - a byte-for-byte Core tree match (`:364-433`);
  - snapshot preparation.

  Then `jet_cli_lsp_checked_paths` (`:203-289`) re-parses root files, selected by the substring heuristic at `:258` (`contains("use") || "routes" || "module" || "build" || "#App"`), and `lsp_finalize_checked` runs `path_case_disk_findings`.
- The mismatch check and the Core-tree match re-read the tree on **every** check. They are not cached for the session, so their cost repeats on every `didChange`. That is outside c27's first-publish scope but on the same path.

**Adversarial point:** the LSP's first publish is `jet check` plus extra work: initialize, JSON, the toolchain checks, checked-path parsing. A `<= 1.0x` gate on equal work fails about half the time from noise alone. The case can pass robustly in one of two ways:

- **(a)** the LSP path does measurably less non-shared work than the CLI (for example, it already skips state release: `release_state_aside`), with a margin a 3-sample median holds;
- **(b)** the first publish arrives before the whole-package check ends.

(b) is "publish the open file's diagnostics first, the rest of the package after". That is a **scheduling policy**, and the card says none is "chosen silently", so (b) needs a ballot (gate G-C27).

Per-module streaming would also change what c2 and c8 observe in between: sibling diagnostics arrive later. Jet infers failure sets from callee bodies, so "the open file's dependency closure" is the set of transitive callee bodies, not just declarations.

**Design:**

1. Rewrite the case to measure the criterion's file:
   - `copy: {root}/Compiler/JetSema sema`, plus the path dependencies that `jet check` needs, or a pinned copy of JetSema's `package.jet` closure;
   - three interleaved pairs of steps;
   - `elapsed: median [lsp1,lsp2,lsp3] <= 1 * median [check1,check2,check3]`. This is the existing kit form (`Compiler/JetTestKit/Source/Steps.jet:797-803`, `StepsNumericForms.jet:51-103`, used in `RunEntry/loose_entry_snapshot_holds_only_reached_sources.case:63-64`).

   The client must time from `didOpen` written to the first `publishDiagnostics` for that URI, and must exclude node start-up and `initialize`. W2 decides whether a Jet client fixture can replace node. If node stays, `tool:node` stays required, and a run where node is missing is not evidence.
2. Then `jet perf` both sides on the same file. If the median ratio is over 1.0, take the general fixes first:
   - cache the toolchain-mismatch and Core-tree verdicts per session, keyed on the trees' stat identity;
   - replace the `:258` substring heuristic with the parsed module graph the check already has;
   - drop work the CLI does not do.

   Prove the gain on a second, different package (JetFoundation) per the performance rule.
3. Only if (2) cannot reach 1.0x does the orchestrator open the ballot for (b). Workers do not build (b).

### c10 — met, needs reviewer proof

Its evidence (dev 4c2306fa995, `jet check Compiler/JetSemIndex` and `jet check Compiler/JetImpact` exit 0) is a compile check only. What remains: on the batch compiler, `jet test Compiler --profile cases --filter LSP/` reports no `REFUSED` row **(needs run)**. It is folded into the batch close gate below.

## 3. Adversarial findings on the plan itself

1. **"Tagging is cosmetic."** This is false, for two reasons:
   - the validator requires an assertion after each tag;
   - the cases run fails on a wrong assertion.

   The remaining hole: a tag followed by a weak assertion (`stdout: ~ "Mode"`). The W1 reviewer checks each tag's assertion names the identity it claims: a range, a URI, a symbol name. There is no mechanical rule for that; review covers it.
2. **"36 categories × 14 features is too many rows."** The families are ~21. Protocol-domain N/A rows are cheap, and the validator checks them. The alternative, grouping categories by hand, is the drift that created today's matrix. The cost is a few hundred TSV rows. That is acceptable, and the TSV is hand-authored (not a generated catalog).
3. **"Neovim and Zed need flake changes, so that is dependency creep."** `flake.nix` already supplies the peers (python3, nodejs_24, bashInteractive). Adding `neovim` is dev-shell tooling, not a compiler dependency (I6 concerns compiler packages). It is still owner-visible, so it is listed as G-C7c.
4. **"The VS Code run under VSCodium proves VS Code."** It does not, without an owner ruling. The two builds share the extension host but differ in marketplace and telemetry. The report must name the product it ran. G-C7a decides whether that closes "VS Code".
5. **"c27 fixes can just optimize the shared check."** A general speed-up of the shared Check path improves both sides and leaves the ratio unchanged. It is still welcome under the performance rule, but it does not close c27. Only LSP-only overhead, or (b), moves the ratio.
6. **"c14 is done because the rows are gone."** The criterion needs passing runs on a batch compiler. Removal without a run violates the "honest evidence" rule.

## 4. Cutover list (binding)

| # | Old form | New form | Files |
|---|---|---|---|
| C1 | Hand-picked 9-construct axis; file-level witnesses; word-blacklist N/A | Registry-derived families + contexts + syntax rows; `# cell:`-bound witnesses; closed N/A classes | `Compiler/JetLSP/Tests/LSP/FeatureMatrix.jet:1-189`, `Tests/Cases/LSP/lsp-feature-construct-matrix.tsv:1-73`, new `Tests/Cases/LSP/lsp-construct-families.tsv` |
| C2 | `signature_and_diagnostics` cell | `signature_help` and `diagnostics` features | same TSV |
| C3 | Card citations in test sources | Removed (no card numbers in tests) | `FeatureMatrix.jet:1`, `Compiler/JetLSP/Tests/LSP/Conformance.jet:1`, `Compiler/JetLSP/Tests/LSP/HostRegions.jet:2`. Also `Compiler/JetLSP/Source/LSP/Footprint.jet:2` ("#7033 n3"), assigned to W2 because it is a Source file |
| C4 | c27 case measuring JetLexer, single sample, misleading header | Criterion file's package, 3 interleaved pairs, median relation | `Tests/Cases/LSP/lsp_first_publish_is_no_slower_than_check.case:1-17`, `…/LSPFirstPublishNoSlowerThanCheck.fixture/first_publish.mjs` |
| C5 | Legacy `jet.languageServerPath` setting; milestone tags | Deleted (greenfield) | `Tools/Editors/Vscode/extension.js:1,40-67`, `Tools/Editors/Vscode/package.json` (setting + description) |
| C6 | Retired `cargo test` capture and `tests/agent_workloads.rs` paths | The Jet case as validator; flake-shell run | `Docs/Audits/agent-workload-corpus.md:46-57`, `Tests/AgentWorkloads/baselines/README.md`, `Tools/Agent/CoreSurfaceLedger.jet:80,128` |
| C7 | `Tests/known-failing.tsv:189` | Removed only after a passing flake-shell run | `Tests/known-failing.tsv` (orchestrator applies) |

## 5. Worker briefs (strictly disjoint paths)

All workers share one worktree with **zero per-worker compiler builds**. The orchestrator builds once:

```sh
jet build --profile dev Compiler -- --rebuild-core
```

Each worker runs only its filtered commands, and only after holding the heavy-job `mkdir` lock when a command is heavy. No worker writes to Tower.

### W1 — c5 matrix contract (validator, TSV, tags on existing cases)

- **Owns:**
  - `Compiler/JetLSP/Tests/LSP/FeatureMatrix.jet` (whole file)
  - `Compiler/JetLSP/Tests/LSP/Conformance.jet:1`
  - `Compiler/JetLSP/Tests/LSP/HostRegions.jet:2`
  - `Tests/Cases/LSP/lsp-feature-construct-matrix.tsv` (whole file)
  - new `Tests/Cases/LSP/lsp-construct-families.tsv`
  - `Tests/Cases/LSP/lsp_feature_construct_matrix.case` (tags only; drop nothing that asserts)
  - comment-only `# cell:` additions in the existing witness cases the TSV cites: the 25 distinct files listed by `awk -F'\t' 'NR>1 && $3=="applicable"{print $4}' Tests/Cases/LSP/lsp-feature-construct-matrix.tsv | sort -u`, **except** `lsp_first_publish_is_no_slower_than_check.case`
- **Does:** §2 c5 design points 1-6.
  - Rows with no witness yet stay `applicable` and point at W2's agreed names: `lsp_matrix_<family>.case` and `lsp_matrix_context_<context>.case`.
  - Mark the three contradicted N/A rows `applicable`.
- **Must not:** edit Source files, invent kit syntax, or label a gap N/A.
- **Verify:**
  - `jet test --threads 2 Compiler/JetLSP/Tests/LSP/FeatureMatrix.jet`. The negative tests pass, and the real-matrix test fails only on W2-owned missing witnesses; list them.
  - `jet check Compiler/JetLSP --keep-going`

### W2 — c5 server gaps and new witness cases

- **Owns:**
  - new `Tests/Cases/LSP/lsp_matrix_*.case`
  - `Compiler/JetSemIndex/Source/SemIndex/Types.jet:85-98` (`SemKind`) and `Build.jet` (the def-recording sites)
  - `Compiler/JetLSP/Source/LSP/{Navigation,Hierarchy,Implementation,Completion,Footprint}.jet`
  - consumers that break on an exhaustive `SemKind` match. Today these include `Compiler/JetCLI/Source/CLI/SemIndexJSON.jet` and `Compiler/JetCanvas/Source/Projection/*`. Find every one with `jet check --keep-going`; collect them all, do not fix them one at a time.
- **Does:**
  - adds identity kinds for the families §2 c5 finds without `SemKind`, confirmed against `Build.jet` first;
  - adds generated-origin call and type hierarchy;
  - writes build-graph `generated_origin` witnesses;
  - writes one witness case per family and per context, with `# cell:` blocks.

  Every new kind needs its hover, definition, references and rename cells. Adding a `SemKind` variant is internal, not user syntax, so no gate applies.
- **Verify:**
  - `jet test Compiler --profile cases --filter LSP/lsp_matrix_`
  - `jet test Compiler --profile cases --filter LSP/lsp_feature_construct_matrix`
  - `jet check --keep-going` (repo-wide, after the orchestrator's build)

### W3 — c27 measurement and LSP-only overhead; c14 evidence and docs

- **Owns:**
  - `Tests/Cases/LSP/lsp_first_publish_is_no_slower_than_check.case`
  - its fixture directory
  - `Compiler/JetCLI/Source/CLI/LSP.jet:99-433`
  - `Compiler/JetLSP/Source/LSP/Diagnostics.jet:267-328`
  - `Docs/Audits/agent-workload-corpus.md:46-57`
  - `Tests/AgentWorkloads/baselines/README.md`
  - `Tools/Agent/CoreSurfaceLedger.jet:80,128`

  These paths do not overlap with W2, which owns the other JetLSP Source files.
- **Does:**
  - c27 design steps 1-2. Step 3 is reported, not built.
  - c14 design steps 1, 3, 4 and 5.

  W3 hands the row-189 removal and the list of #6903 rows to the orchestrator. It does not edit `Tests/known-failing.tsv`.
- **Verify** (heavy, so under the lock):
  - `jet test Compiler --profile cases --filter LSP/lsp_first_publish_is_no_slower_than_check --opt-in` on the batch compiler, plus a `jet perf` capture of each side (attach the profiles);
  - `nix develop -c jet test Compiler --profile cases --filter AgentWorkloads/equivalent_adapters_complete_declared_tasks`
  - `jet test Compiler --profile cases --filter LSP/lsp_wave2_navigation_features`
  - `jet test Compiler --profile cases --filter LSP/lsp_mcp_environment_resources_are_read_only`

  Confirm the opt-in flag spelling against `jet test --help` before you rely on it.

### W4 — c7 client matrix (starts after gates G-C7a/b/c)

- **Owns:**
  - new `Tools/Editors/ClientMatrix/` (`Proxy.jet`, `matrix.tsv`, `Neovim.lua`, `Zed.jet`, `README.md`)
  - new `Tools/Editors/Neovim/`
  - new `Tools/Editors/Vscode/Test/`
  - `Tools/Editors/Vscode/{extension.js,package.json}` (C5 only)
  - new `Docs/Audits/<date>-lsp-client-matrix.md` (date fixed in the filed criterion text)

  `flake.nix` is orchestrator-owned: W4 proposes the `neovim` addition but does not edit the file.
- **Does:** §2 c7 design points 1-6, including the executable-selection row.
- **Verify:**
  - `jet check Tools/Editors/ClientMatrix`
  - one scripted run per editor, recording each editor's version string, the jet identity and the transcript digests in the report
  - `jet test Compiler --profile cases --filter LSP/editor_extension_starts_lsp` (no regression)

### Batch close gate (orchestrator)

On the batch compiler:

- every brief's commands;
- `jet test Compiler --profile cases --filter LSP/`, with no `REFUSED` row (c10);
- `jet check --keep-going`;
- `jet test Tests/Guards` (AGENTS.md names a `guards` profile of `jet test Compiler`, but `Compiler/package.jet` has no `guards` profile; A19 of `Docs/Audits/2026-12-14-corelib-peer-gaps-review.md` records the mismatch).

All of them must show zero new failures against the last full-suite baseline. Record the compiler identity with each result.

## 6. Findings for the orchestrator (not reopened here)

1. **The embedded-region implementation contradicts the ratified decision (verified c4).**
   - D-LSP-HOSTDOC1 is ratified **E**: the server runs the workspace's own finder; "Jet ships finders … as an ordinary package, not as compiler code"; and the finder surface "needs its own ballot before it is built".
   - D-EMBED-REGION1=A says "hosts must identify their embedded regions".
   - `Compiler/JetLSP/Source/LSP/HostDocument.jet:129-138` parses `<script>` regions and Markdown fences in compiler code and ignores `languageId`. `Server.jet:249` passes a hardcoded `"html"` on `didChange`.

   A ratified decision outranks the code, so this is a defect to card, plus the finder-surface ballot that E itself requires.
2. **The LSP architecture is already ruled, and the code diverges from it (defect to card).** D-LSP1 is archived (`retiredAt` 2026-07-20), but archiving is not withdrawal: `why.sqlite` keeps it `effective_status=current` with no successor, and an archived ruling binds until a successor or an explicit owner retirement replaces it. A later ruling covers the same ground: **D-LSP-SESSION1=A** (2026-11-06, current), "The language server is ported to Jet and runs on the one compiler session with jet check and jet build." The distilled spec also recorded "D-LSP1 / D-LSP2: LSP v2 uses one incremental compiler-service query cache shared by editor requests" (pre-distillation `syntax-decisions.md:7825`). The per-request re-check and the two compile modes (`Requests.jet:11-58`, `Server.jet:97-140`) diverge from D-LSP-SESSION1=A and D-LSP1=C: a Check-mode diagnostics fast path and a Doc-mode `hydrate_uri`/`hydrate_all`, where the Doc-mode check re-checks every open document on references, rename, implementation, codeAction, workspace/symbol, hierarchy and executeCommand. Under AGENTS.md ("code that conflicts with a ratified requirement is a defect to card"), this goes to the orchestrator as a defect criterion, not a ballot. Proposed criterion text: "LSP requests run on the one compiler session shared with `jet check` and `jet build` (D-LSP-SESSION1=A), through one incremental query cache shared by editor requests (D-LSP1=C); no request re-checks every open document, and there is one compile mode." c27 step 3 and any further LSP performance work follow this defect, not a new architecture ballot.
3. **Pull and push diagnostics can diverge.** `hydrate_uri` stores the Doc-mode result in `published[uri]`, and pull diagnostics read `published`. After any semantic request, a pull can therefore return Doc-mode diagnostics rather than the Check-mode verdict that c8 compares with `jet check`. **(needs run)** Proposed criterion: "after hover and references, `textDocument/diagnostic` equals the last pushed set and `jet check` on the same file."
4. **Executable selection, c26 (verified):** both extensions prefer a hand-set binary client-side. VS Code also keeps the legacy setting. The server-side handoff helps only when the started jet is new enough. The W4 matrix row will evidence this.
5. **Guard scope:** `Tests/Guards/card_citations.jet:7` scans only `Tests`, so card numbers in `Compiler/*/Tests` pass unseen. Extending the guard needs a collect-all sweep and is its own batch.
6. **Inventory witnesses (verified c13):** `lsp-3.18-inventory.tsv` has the same file-level-witness weakness. Its `$/progress` N/A reason ("single-threaded synchronous request handling") reads as unbuilt work, not inapplicability. Apply the W1 contract to it in a later card.
7. **Committed binary:** `Tools/Editors/Zed/extension.wasm` is build output in the repo.

## 7. Owner gates

| Gate | Question | Recommendation |
|---|---|---|
| G-C7a | Does a VSCodium run satisfy "VS Code"? | Run Microsoft VS Code in the flake (unfree) for the report, with VSCodium as a second column |
| G-C7b | New npm devDependency `@vscode/test-electron`, or the product's built-in test flags? | Built-in flags; no new dependency |
| G-C7c | Add `neovim` (and `xvfb-run`) to the flake dev shell? | Yes; dev tooling only |
| G-C27 | Two-phase publish (open file first) if the LSP-only fixes cannot reach 1.0x? | Ballot only after the W3 measurement |
| G-HOST | Finder surface required by the ratified host-document option E | Ballot, per E's own text |

There is no architecture gate. The LSP architecture is ruled by D-LSP-SESSION1=A and D-LSP1=C, and the code's divergence from them is the §6.2 defect criterion for the orchestrator to card.
