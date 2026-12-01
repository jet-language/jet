# Design review: one hand-written diagnostic source (structural review §4.1)

Card: structural review 2026-11-30, §4.1 (and §5.4 for the generators this
touches). Author: OneSource. Base: dev `2b9f9b0c66a`.

## The finding

`Compiler/Prelude/Diagnostics.jet` (22,535 lines, 966 rows) is the hand-written
source of every Jet diagnostic. Five committed copies are derived from it, and
one manual ratchet keeps them in step:

| Copy | Size | Written by | Read by |
|---|---|---|---|
| `Compiler/JetFoundation/Source/Registry/DiagnosticRows.jet` | 16,431 lines | `Tools/Agent/DiagnosticRows.jet --write` | the compiler (`DIAGNOSTIC_ROWS`), 6 guards by text, `RuntimeGenerators.jet` by text |
| `Tests/diagnostics_census.tsv` | 966 rows | `Tools/Agent/DiagnosticCensus.jet --write` | 2 guards, the LaneCheck `diagnostic-census` pass |
| `Tests/diagnostics_coverage_baseline.txt` | 18 planes | `DiagnosticRows.jet --write` | `jet inspect build`, JetCLI `DiagnosticCoverage.jet` test |
| `Tests/diagnostics_coverage_allowlist.tsv` | 86 lines | `DiagnosticRows.jet --write` (and the UI suite's bless) | JetTestKit `kit_ui_coverage` |
| `Docs/Site/Dist/e/*` | 1,934 pages + `GENERATED` | `DiagnosticRows.jet --write` | the published site |

Land.jet re-runs `DiagnosticRows.jet --write` after every composition and lets
a patch apply with its generated-file hunks dropped (`DIAGNOSTIC_GENERATED`,
Land.jet:2824). That workaround exists only because the copies are committed.

## Strongest existing solutions

1. **Read the source at compile time; commit nothing.**
   - rustc embeds each error-code explanation with `include_str!`
     (`compiler/rustc_error_codes/src/lib.rs`, the `error_codes!` list).
   - rustc's Fluent messages are read by a proc macro at compile time
     (`compiler/rustc_fluent_macro`, `fluent_messages! { "../messages.ftl" }`).
     It also validates the messages at compile time: a malformed message or a
     duplicate slug is a compile error, not a tidy ratchet.
   - Swift includes `include/swift/AST/DiagnosticsSema.def` as X-macros, so one
     hand-written file is the whole registry with no generated copy.
2. **A build-time generator whose output stays out of the repo.** Clang's
   `DiagnosticSemaKinds.td` goes through `clang-tblgen -gen-clang-diags-defs`
   into the build directory. Its reference page comes from the same tablegen
   run (`-gen-diag-docs`). TypeScript's `diagnosticMessages.json` is turned into
   `diagnosticInformationMap.generated.ts` by the build
   (`scripts/processDiagnosticMessages.mjs`). [INFERENCE: I read it as
   uncommitted under the current hereby build; not re-verified here.]
3. **Repository laws as a lint pass over the live registry.** rustc's
   `src/tools/tidy/src/error_codes.rs` checks the codes against the tree each
   run: every code documented, every code tested, no unused code. It stores no
   census and checks it against no stored copy.
4. **In this repo already** (the same mechanism, so I8 says reuse it):
   - `EFFECT_VOCABULARY_MACHINE_ROOTS: #run …embed_file("toolchain:Compiler/Prelude/Effects.jet")`
     (Registry/EffectVocabulary.jet:99). It is in `Jetpack/Bootstrap/sources.list:21`,
     so the seed already runs it.
   - `BUILTIN_CARRIERS: #run builtin_carrier_rows(embed_file("toolchain:Core/Builtins/Builtins.jet"))`
     (Registry/BuiltinCarriers.jet:23).
   - `build_time_refused(message) -> Never` (JetFoundation/Source/BuildTime.jet:7)
     is how a comptime reader refuses bad source.
   - LaneCheck already maps a Prelude file to `jet check <the #run file>`
     instead of a ratchet (`"Core.rows" -> jet check CORE_DECLARATION_TABLES`,
     LaneCheck.jet:414).
   - Guard sub-packages may depend on compiler packages
     (`Tests/Guards/CoreDeclarations/package.jet` depends on `jet_foundation`).
   - Tools/Agent scripts may as well (`RuntimeGenerators.jet` declares
     `jet_foundation`).

Solution 1 is the one that fits: no new mechanism, no build dir to bootstrap,
and the reader's checks become the compiler's own build failures.

## Design

1. **Rows: `#run`, no generated file.**
   - `Registry/DiagnosticRows.jet` becomes hand-written and keeps its path, so
     `sources.list:32` is unchanged.
   - It holds `DIAGNOSTIC_ROWS: #run diagnostic_source_rows(embed_file("toolchain:Compiler/Prelude/Diagnostics.jet"))`
     and the reader: byte and line parsing only, no Regex at comptime.
   - The reader refuses with `build_time_refused` everything the ratchet checks
     on the rows alone:
     - grammar and the last-member rule;
     - unknown constants, and holes that read no `self` field;
     - escapes;
     - the plain-words rubric (placeholder Why/Fix, decision IDs, missing or
       repeated meaning);
     - severity, tier and lint rules;
     - stage list, detail, `structured_fix` forms, `no_fix`/`fix_next`,
       `fix_safety` and `fmt_applies_fix`;
     - safety class, reason and expert path, with `SAFETY_RANGES`;
     - duplicate codes;
     - the letter law with its shrink-only exceptions;
     - never both an edit and a no-fix reason.
   - The same reader also exposes the safety facts (`safety_class`,
     `safety_reason`, `expert_path`) that `DiagnosticRegistryRow` does not hold,
     for the safety table.
   - The readers of `DIAGNOSTIC_ROWS` (Registry/Diagnostics.jet:411–487,
     Policy/LintPolicy.jet:38) do not change.
2. **Coverage floor becomes a law.**
   - In `Tests/diagnostics_coverage_baseline.txt`, every plane's
     `edit + reason = total` except five planes with exactly one row that has
     neither.
   - The floor's other rule ("coverage may not decrease") is vacuous once every
     row must have an edit or a reason. Its only remaining effect is to make
     deleting a row fail until someone hand-lowers the floor.
   - So the reader refuses a row with neither, except a shrink-only list of the
     five codes. The list goes stale when one gains a fix (the same shape as
     `LETTER_LAW_EXCEPTIONS`).
   - Delete the file, its parser and validator in JetCLI `Inspect.jet`, and the
     floor test in `JetCLI/Tests/DiagnosticCoverage.jet`.
   - `jet inspect build` keeps the same table. It stops reading a checkout file
     (see Gate G1).
3. **Census: computed live, never committed.**
   - The census computation in `Tools/Agent/DiagnosticCensus.jet` moves into a
     guard sub-package, `Tests/Guards/DiagnosticRegistry/`, which depends on
     `guards` and `jet_foundation`.
   - It reads `diagnostic_registry_rows()`, with no second parser.
   - It gates the gaps against `Tests/diagnostics_census_baseline.tsv`, which
     stays. That file is a hand-shrunk exception ledger (34 rows, each with an
     owner card), not a copy. It keeps the HEAD comparison through `git show`
     (guards already run git through core.process).
   - The guards that read the committed census (`diagnostics_coverage.jet`
     `dc_emitted_codes`, `diagnostic_registry_ratchet.jet` `rr_no_ui_codes`)
     move into the same sub-package and call the live census.
   - Delete `Tests/diagnostics_census.tsv` and `Tools/Agent/DiagnosticCensus.jet`.
4. **Repository scans that need the rows:**
   - no hand-built report text;
   - runtime report copies match their rows;
   - spec pages cite only real codes;
   - the safety table.

   These move from the ratchet into the same guard sub-package, reading the
   rows from `jet_foundation`. The safety table is printed by a guard test.
   `UNREPORTED_CODES` (empty, ceiling 0) is deleted, because the census `dead`
   gap is the same rule.
5. **Guards that read the rows file's text** move to `diagnostic_registry_rows()`
   or to `Compiler/Prelude/Diagnostics.jet`:
   - `diagnostic_text_ids`
   - `diagnostic_text_retired_spellings`
   - `user_text_capitalized`
   - `closed_lists`
   - `syntax_reconciliation`
   - `diagnostics_coverage`
   - `diagnostic_registry_ratchet`
   - `comment_spellings`

   A guard in the root package (which has no deps) reads the Prelude source,
   where the text is the same literal. A guard that needs the parsed fields
   lives in the sub-package.
6. **`RuntimeGenerators.jet`** stops parsing the rows file's text
   (`registry_row`, `registry_field_raw`, `registry_label`, `registry_field`,
   `test_scope_name_appender`'s split). It reads
   `jet_foundation.diagnostic_registry_rows()`, which it can already import.
   It must produce byte-identical outputs: `--check` stays clean.
7. **Coverage allowlist.**
   - JetTestKit's `kit_ui_coverage` already validates
     `Tests/diagnostics_coverage_allowlist.tsv` and drops stale rows on bless.
     The generator's derivation is a second copy of that rule, so it is
     deleted.
   - The file becomes that suite's exception ledger: its header drops
     "Generated by", and the rows are unchanged.
   - `KIT_UI_REGISTRY_FILES` drops the rows file, which no longer lists every
     code.
8. **Explain pages.**
   - `Docs/Spec/diagnostics.md:416` already says the site generator renders
     each code page from registry rows. Page rendering (`render_page`,
     `render_redirect`, the snapshot pick) moves into `Docs/Site/generate.jet`.
   - `jet_site` gains the `jet_foundation` dependency.
   - The pages stay in `Docs/Site/Dist`, under the site's publish-from-checkout
     rule like every other Dist page (see Gate G2).
9. **Delete `Tools/Agent/DiagnosticRows.jet`** (2,090 lines) and its entries:
   - Land.jet `RATCHETS`;
   - Land.jet `DIAGNOSTIC_GENERATED` and the `--write` step in `compose`;
   - LaneCheck `prelude_generator("Diagnostics.jet")`, which becomes
     `jet check Compiler/JetFoundation/Source/Registry/DiagnosticRows.jet`;
   - LaneCheck `diagnostic-census` (in `TREE_CHECKS`; Land `LANE_CHECKS`,
     `RECEIPT_PASSES`, `PASS_ORDER`);
   - Orchestrator `IntegApply6.jet:258`, `integ-apply6.sh:127`.

## Attacks

- **"#run keeps a fresh checkout working."** True only if the seed and
  `jet check` can run a 22.5k-line parse at comptime.
  - Seed: EffectVocabulary is already in sources.list and does the same
    `embed_file("toolchain:…")`, so the mechanism is proven.
  - Cost is the real risk. Base `jet check --keep-going Compiler/JetFoundation`
    takes 10.06 s. I measure the delta on the prototype before any migration.
    If comptime parsing costs more than a few seconds, fall back to a
    `Compiler/build.jet` step. That fallback still keeps a committed output
    (`writes(…, kept: true)`), which is worse.
- **"Build failures replace the ratchet."**
  - A row that breaks a law now stops `jet check` and every build of
    JetFoundation, with a message naming the code. That is earlier than the
    ratchet's cheap gate, and it is what rustc's Fluent macro does.
  - Risk: comptime panics may print less context than the ratchet. Each
    refusal message starts with `Compiler/Prelude/Diagnostics.jet:<line>: <code>`.
  - Tests of the refusals: the ratchet tested `render_rows` on mutated rows.
    The reader's functions are ordinary functions, so the same mutations run
    as JetFoundation `#Test`s that call it at run time.
- **"Explain/LSP output is unchanged."**
  - `jet explain` and LSP hover render `DiagnosticRegistryRow` values. If the
    966 `#run` rows equal the 966 generated rows field by field, every
    rendering is identical.
  - Proof: one prototype test compares both tables while the old one still
    exists. Then a JetCLI test renders the explain text for 3 codes and diffs
    it against the hot compiler's `jet explain` output captured on base (no
    self-build is allowed, so this is the closest end-to-end evidence).
- **"The census needs no committed copy."**
  - It was committed so the LaneCheck pass could compare. Its only human use
    was diff review of carriage changes, and the ledger diff
    (`diagnostics_census_baseline.tsv`) still shows every gap change.
  - Cost moves from a lane check to the guard pass. It is the same scan.
- **"Deleting the coverage floor loses a guarantee."** The floor's only
  non-vacuous rule is "no new row with neither". The reader enforces that for
  every row (stronger: per row, not per plane count), with a shrink-only list
  of 5.
- **"The explain pages are still a committed copy."**
  - Yes. After the cut they are output of the one site generator, like every
    other `Docs/Site/Dist` page. Generated site output in git is a site-wide
    publishing decision, not a diagnostics one.
  - I do not fix it here; Gate G2 asks the owner. What this cut removes is the
    second generator and the ratchet that held the pages to it.
- **"Two gap ledgers remain."**
  - `diagnostics_census_baseline.tsv` (census gaps) and
    `diagnostics_coverage_allowlist.tsv` (UI-suite coverage gaps) both record
    diagnostic carriage gaps under card #6752. They are not copies: they use
    different scans and different sides (left-only/right-only against
    dead/uncarried/no-ui). One ledger would change the UI suite's semantics.
  - Residual finding for the owner of #6752 (c3); not merged here.

## Gates (owner)

- **G1. `jet inspect build` stops reading `Tests/diagnostics_coverage_baseline.txt`.**
  - The output table is unchanged.
  - Removed: the E2105 failure outside a checkout, and the JSON
    `validation_error` field, which appears only when the floor fails (it
    cannot fail once the reader enforces the law).
  - Option A (recommended): remove both. Option B: keep the command reading a
    floor and keep the file. B leaves a generated copy, which §4.1 forbids.
  - Built as A. The hunk is separable.
- **G2. Publishing `Docs/Site/Dist` from a site build instead of the checkout.**
  Out of §4.1. Not built.

## Verdict

**Build it.** `#run` over the Prelude source, with the row laws as build
failures and the repository laws as one guard sub-package reading the live
rows. This is the rustc Fluent/tidy split and the repo's own EffectVocabulary
pattern.

It deletes:
- 3 committed derived files (rows 16,431 lines, census 966 rows, coverage
  floor);
- 2 tools (2,802 lines);
- one Land composition workaround;
- one lane-check pass.

The one gate (G1) has a recommended option and does not block the rest.
Stop condition: if comptime parsing adds more than ~3 s to
`jet check Compiler/JetFoundation`, report it before migrating readers.

## Complete cutover

**Delete:**
- `Compiler/JetFoundation/Source/Registry/DiagnosticRows.jet` (generated
  body; replaced in place by the reader)
- `Tests/diagnostics_census.tsv`
- `Tests/diagnostics_coverage_baseline.txt`
- `Tools/Agent/DiagnosticRows.jet`
- `Tools/Agent/DiagnosticCensus.jet`
- `Docs/Site/Dist/e/GENERATED` (attribution moves to the site generator's page
  marker)

**Edit (code):**
- JetFoundation `Registry/DiagnosticRows.jet` (new reader).
- JetCLI `Inspect.jet` coverage-floor code and `Tests/DiagnosticCoverage.jet`
  floor test.
- JetTestKit `UI.jet`: `KIT_UI_REGISTRY_FILES` and the comments at
  688/750/794/822/845.
- `TestSettings.jet:115`: help text, only if it names the generator.
- Tools/Agent:
  - `Land.jet`: 198, 202, 270, 282, 2824–2883;
  - `LaneCheck.jet`: 22, 54–57, 148, 160, 288–296, 416, 1379;
  - `RuntimeGenerators.jet`: 90, 313–405 and its callers;
  - `FmtCorpus.jet:1959`;
  - `Orchestrator/IntegApply6.jet:258`, `integ-apply6.sh:127`.
- `Docs/Site/generate.jet` and `Docs/Site/package.jet`.

**Edit (guards):**
- `diagnostic_registry_ratchet.jet`, `diagnostic_text_ids.jet`,
  `diagnostic_text_retired_spellings.jet`, `diagnostics_coverage.jet`,
  `user_text_capitalized.jet`, `closed_lists.jet:1417`,
  `syntax_reconciliation.jet:72`, `comment_spellings.jet:63`.
- New sub-package `Tests/Guards/DiagnosticRegistry/`.

**Registry and spec text:**
- `Docs/Spec/diagnostics.md`: 27–28, 47, 89, 190, 438–446, 468–472, the
  "Adding a diagnostic" steps.
- `Compiler/Prelude/Diagnostics.jet:4–5` header.
- `Tests/diagnostics_census_baseline.tsv` header.
- `Tests/diagnostics_coverage_allowlist.tsv` header.

**Comments:**
- Identity.jet:1311, SourceParsing.jet:407, LintPolicy.jet:2,
  Registry/Diagnostics.jet:40–41, 433.
- Cases: `BuildEntry/build_options_layer_profile_code_and_flag.case:32`,
  `Pkg/cli_build_rejects_lint_code_policy_value_with_complete_diagnostic.case:9–11`.
- `Tests/known-failing.tsv:336`.
- `.agents/skills/orchestration/references/intake.md:95, 222`.
- `Tests/Cases/ReleaseGates/land_batch_s2_probe_catches_self_compile_split.case:25`
  (fixture names the tool).

**Snapshots:** none expected. The explain text is identical by construction.
The CLI help snapshots change only if `TestSettings.jet:115` changes.

**Sweeps (after):** zero hits for `Tools/Agent/DiagnosticRows.jet`,
`DiagnosticCensus`, `diagnostics_census.tsv` and
`diagnostics_coverage_baseline` outside `Docs/Audits/` and Tower; the counts go
in the delivery md.

**Untouched:** `Docs/Audits/*` (dated history) and Tower.
