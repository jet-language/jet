# Structural review: Jet compiler and repo (2026-11-30)

Tree: dev worktree at 7603a53005e. Timings: `$R/tp/receipt3.json` plus traces `$R/tp/work3/{check.3,O0.2}/trace.jsonl` (dev 4d13d8643b4, 1,176,373 lines, 32 threads). Tower cards come from `card list` and `card show`.

## 1. Top 5 by impact
1. `jet check Compiler` runs two full serial pipelines, one for the JetDevServer entry and one for JetCLI. Shared packages and Core are checked twice: the first pipeline is 18.8 s of 45.8 s (41%).
2. Every `jet build Compiler` re-checks and recompiles all of Core in the serial `runtime` step. `runtime.core` takes 38.3 s of a 111.6 s O0 build, and 8.5 s of that is idle waiting.
3. Retired machinery ships in the compiler: 188 dead Retired diagnostic rows (6,511 lines), 7 active codes that teach removed syntax, the `Compiler/Migrations` package (5,897 lines), and a registry policy that keeps all of this. Card #6068 mandates it, which contradicts AGENTS.md:82-91.
4. Diagnostics have three committed sources: `Diagnostics.jet` (26,032 lines), the generated `DiagnosticRows.jet` (20,943 lines) and the census TSV. 70 of the 76 commits to the rows file in the last 7 days also edited `Diagnostics.jet`.
5. Data is hand-copied or regenerated across packages: 44 registered mirror lists, 3 generated EnvironmentNames copies, Prelude text in 3 forms, 4 Jet SHA-256 implementations, and 2 codec generators that depend on the package they write into.

## 2. Greenfield / retired machinery (AGENTS.md:82-91 forbids all of it)
**Counts.** 1,163 codes: Active 968, Retired 188, Reserved 7 (`DiagnosticRows.jet`); 171 rows named `Jet.*Retired|Legacy|Removed*` (117 names; 167 Retired, 4 Active); 202 rows (959 lines) say retired / no longer / was removed. Tests: 122 UI files (55 tests), 195 Cases files, 60 `#Test` names, 112 Tests/Cases/Migrations files. Docs/Spec: 76 "retired" in 15 files (spec.md 27).

1. **Registry policy keeps dead rows.**
   - What: retired rows are kept on purpose and are never emitted.
   - Evidence: `Prelude/Diagnostics.jet:4-5` says "Retired and reserved codes stay so old logs remain explainable". `Registry/Diagnostics.jet:3,7,547` holds the same policy. A scan finds no Compiler, Core or Jetpack source that emits any of the 188 Retired codes; the only hit is the test literal E1801 at `JetDevServer/Tests/Session/Eligibility.jet:220`.
   - Impact: 3,127 lines in `Diagnostics.jet`, 3,384 in `DiagnosticRows.jet`, 188 census rows, plus `.Retired` branches at `InspectB.jet:306`, `LintPolicy.jet:39` and `RegistryCoverage.jet:69,112`.
   - Fix: delete the Retired and Reserved states and their rows, so the registry status has one value. Card: none.
2. **Active diagnostics and parser/sema paths that recognize removed forms.**
   - What: these were added after the rule existed or kept alongside it.
   - Evidence:
     - E0175: `JetParser/.../Declarations/StateMarkers.jet`, 370 lines.
     - E0183: `Parser/Types.jet:302` and `Expressions.jet:2690`.
     - E2308: `Types.jet:1060-1067`.
     - E2726: `JetLexer/.../Scan.jet:615`.
     - E0392: `JetSema/.../Patterns.jet:1817-1829`.
     - E1226: `Jetpack/CLI/Source/Commands/TransitionCommand.jet`.
     - L0520 DisplayMigration: fires 61 times on the compiler's own check.
     - The parser detects retired `yield` (`Statements.jet:605`).
     - The lexer reserves retired words mut, take, copy and const (`Keywords.jet:24-26,31`; `KeywordSpans.jet:110`), and LSP colors them (`Tokens.jet:172`).
     - `jet fix` rewrites `comptime` to `#run` (`FixCommands.jet:183-215`), and `jet fmt` has a print migration (`Formatter/PrintMigration.jet`, 354 lines).
     - Retired flag hints live at `JetCLI/.../Registry.jet:192`; the legacy Hangar path probe at `Doctor.jet:245`.
     - E0183 and E2308 both landed today (6f040551a22, 1a13f2a37a6).
   - Impact: every removed form has a lexer, parser or sema branch plus tests and registry rows. The surface keeps growing with each language change.
   - Fix: delete them. A removed form gets the ordinary unknown-token, name or type error. Card: none.
3. **`Compiler/Migrations` is a compiler workspace package.**
   - What: in-repo conversion code that ships as part of the compiler workspace.
   - Evidence:
     - 14 files, 5,897 lines; layer `jet_migrations` (`Compiler/package.jet:69`); 12 plans.
     - `LANGUAGE_REWRITES` (`Spellings.jet:117-130`) is duplicated by `Migrate.jet:29-44` and held equal by `Tests/Guards/syntax_reconciliation.jet`.
     - Version-1 readers are kept only for the converter: `Evidence/TestingComparison.jet:3-5` and `Trace/JetTrace.jet:3-5`.
   - Impact: conversion code is built, tested (112 case files) and versioned with the compiler.
   - Fix: delete the package, the `LANGUAGE_REWRITES` table and the v1 readers; future conversions are scratch tooling. Card: #6068 requires "every breaking change ships a `jet fix` rewrite", so close or re-scope it.
4. **Retired syntax constants and tombstones.**
   - What: retired spellings and decision tombstones kept in data and docs.
   - Evidence:
     - 9 `*_RETIRED`/`*_LEGACY` constants in Data/Syntax have zero readers, e.g. `CoreSurface.jet:398,473` and `Spellings.jet:145`.
     - 5 LEXICAL_LEDGER meanings describe retired spellings (`Spellings.jet:20,30,32,33,104`). 73 lines in the 12 Syntax files mention retired/legacy.
     - The `syntax-decisions.md:279-313` tombstones are required by `Tests/Guards/decisions.jet`.
     - `Tests/Guards/diagnostic_text_retired_spellings.jet` exists.
   - Fix: delete the constants, the tombstones and the guard rules that require them. Card: none.
5. **Rust-era residue under a ratchet instead of deleted.**
   - What: leftovers from the Rust implementation, held in place by a ratchet.
   - Evidence:
     - `Tests/Guards/rust_era_names.tsv` holds 72 names in 46 files, which "may only fall".
     - `JetFoundation/Source/Text/RustDebug.jet` (1,820 lines, "generated from rustc 1.97.1") is read by 14 files.
     - 24 known-failing rows say "check not ported".
   - Fix: finish the rewrite, delete the ratchet and define Jet's own debug-escape table. Card: #6920 (lint port) covers part of it.

**Deletion scope:** 188 Retired rows and 7 Reserved rows, about 6.5k lines; 7 active codes and their branches; Compiler/Migrations (5,897 lines) and Tests/Cases/Migrations (112 files); the 354-line PrintMigration and the 370-line StateMarkers; 9 constants; 122 UI and 195 Cases files; tombstones and 2 guards; the lines at Diagnostics.jet:4-5 and Registry/Diagnostics.jet:3.

## 3. Performance (ranked)
1. **Workspace check runs one full pipeline per entry.**
   - Evidence: `check.3/err` ends with two OK lines, `JetDevServer/Source/BrowserHost.jet` (229 warnings) and `JetCLI/run.jet` (1,186). In the trace, pipeline 1 runs 0.07–18.84 s and pipeline 2 runs 19.29–45.23 s, each with all phases. Both load Core.
   - Impact: 41% of check wall time.
   - Fix: check the workspace as one module graph with each package once. Card: #6635.
2. **Core is rebuilt on every compiler build.**
   - Evidence:
     - `build.jet:120-134`: the `runtime` step takes jet-bare itself as input.
     - O0.2 trace: the step runs 65.0–108.3 s (43.3 s, 39% of 111.6 s); `runtime.core` takes 38.31 s wall and 17.9 s CPU.
     - Within it: `Limits.timeout` comptime.load takes 8.49 s wall at 0.01 s CPU, waiting for the runtime image; comptime.bodies takes 10.39 s with two re-checks (4.01 s, 3.98 s). The jet-bare compile's comptime.bodies takes another 16.92 s.
   - Fix: key Core on its sources and the checker's identity; evaluate Core comptime without waiting for the image; splice comptime results instead of re-finalizing. Card: #6759.
3. **Phase barriers and serial phases in check.**
   - Evidence:
     - Phase walls sum to 44.0 s of 45.82 s.
     - driver.check.facts: 5.96 s wall, 5.94 s CPU (1.0×). comptime: 8.83 s / 18.29 s (2.1×). comptime.bodies: 2.54 s / 5.24 s.
     - Together that is 17.3 s (38% of wall) at 2.1× or less. Average parallelism is 250.5/45.8 = 5.5 of 32.
     - sema.finalize uses 160.25 of 250.54 CPU-s (64%).
   - Fix: a streaming per-module pipeline with no phase-wide barriers. Card: #6794.
4. **Data layout and hidden copies.** `Tests/compiler_data.tsv`: 260 text-keyed lookups, 311 Shared cells, 205 payload enums in 160 files (JetSema 276). 12,547 implicit-copy sites in 832 files (`$R/close/Card7041-c2.md`); `copy_ratchet/implicit.tsv` not landed. Fix: interned ids and flat columns. Cards: #6793, #7041.

## 4. Multiple sources of truth / duplication (ranked)
1. **Diagnostics.**
   - Evidence: `Prelude/Diagnostics.jet` (26,032 lines, 1,163 impls), the committed `DiagnosticRows.jet` (20,943 lines, refreshed by a manual ratchet), `Tests/diagnostics_census.tsv` (1,163 rows) and `diagnostics_coverage_allowlist.tsv`. In 7 days, 76 commits touched the rows file, 74 touched Diagnostics.jet, 70 touched both, and 25 touched all three.
   - Fix: the compiler reads the impls through `#run`, or a build step generates the rows uncommitted. Card: none.
2. **Generators depend on the package they write.**
   - Evidence: `Toolchain/BodyCodec/package.jet` depends on jet_foundation and writes `Facts/BodyCodec.jet` and `SyntaxCodec.jet` (16,324 lines) into it. `Toolchain/PreludeRows` depends on jet_sema and writes `PreludeRows.jet` into it.
   - Impact: a type edit that breaks the stale codec also breaks its generator.
   - Fix: move the AST declarations into a package that holds no generated output. Card: none.
3. **Hand-copied closed lists.**
   - Evidence: `Tests/Guards/closed_lists/mirrors.tsv` registers 44 copies, and `duplicates.tsv` lists 8 overlapping pairs. `Diagnostics/Diagnostic.jet:38,48` copies core.prelude enums.
   - Fix: fix the layering so each home is importable. Card: none.
4. **Prelude text in 3 forms.**
   - Evidence: 6 Prelude files (2,889 lines) are copied byte for byte into 5 compiler files (2,934 lines) (`build.jet:71-79`), then parsed into `PreludeRows.jet` (565 lines) by a tool that is not a build step.
   - Fix: one `#run` file read. Card: none.
5. **Syntax meanings in two hand-written homes plus generated copies.**
   - Evidence: `Spellings.jet` has 93 meanings. `JetCLI/.../SyntaxDictionaryData.jet` has 193 hand-written texts, and 11 tokens have meanings in both (e.g. `?`, `??`, `@`, `<:`). `Jetpack/Foundation/.../SyntaxRegistry.jet` is a 1,581-line generated copy. `syntax-decisions.md` repeats 86 of the 93 meanings; 9 generated blocks across 6 docs break AGENTS.md:79.
   - Fix: one meaning table, and no generated catalogs in docs. Card: none.
6. **Environment names generated 3×.** `EnvironmentNames.jet` in JetRuntime (615 lines), JetTestKit (562) and JetFoundation/Registry (541) share 224 names. Fix: one dependency-free package exports them. Card: none.
7. **SHA-256 implemented four times in Jet, plus once in JS.**
   - Evidence: `Core/Crypto/MD.jet`, `JetFoundation/Source/Hash/SHA256.jet` (208 lines), `JetRuntime/Source/SHA256.jet` (289 lines, "adapted from Core"), the SHA-NI asm at `JetBackend/OS/Linux.jet:797`, and JS at `JetWeb/Source/Web/Host.jet:901`.
   - Fix: one kernel, shared by Core and the runtime. Card: #6681 (speed only).
8. **C witnesses hard-code the String layout.** 12 `.c` witnesses use `JET_TEXT_SLOT` (`JetRuntime/Tests/JetStringValue.h:100`), restating the 24-byte String in generated `JetBackend/Source/CoreLayoutABI.jet`. Fix: generate the C header from CoreLayoutABI. Card: none.

## 5. Maintainability (ranked)
1. **Self-check is noisy.** `check.3/err` holds 1,415 warnings (1,131 PositionalBoolParameter, 153 BranchArmTable, 61 DisplayMigration), so a new warning is invisible. Card: #6858.
2. **Oversized units.**
   - Evidence: 15 compiler files exceed 6,000 lines (Effects/Checks.jet 11,117; BuildExpr.jet 10,575; Pipeline.jet 10,116; …).
   - JetSema is one 246,213-line package. JetFoundation (111,441 lines, the root of every package) holds 10 generated files totaling 45,541 lines (41%).
   - Fix: split the generated registries and codecs out of JetFoundation, and split JetSema by phase. Card: none.
3. **Known-failing baseline is flat.** `Tests/known-failing.tsv`: 582 rows over 80 cards (493 Cases, 115 "unbuilt", 64 "REFUSED"); 575 rows 200 commits ago. Card: #7071.
4. **Ratchet sprawl.** `Tools/Agent/Land.jet:278-304` runs 25 `--check` ratchets plus 19 census passes (`Land.jet:270`); 19 ledger files; 68 tools in Tools/Agent; only 4 generators are build steps (`build.jet:86-118`). Fix: generators become build steps and their ratchets go. Card: none.
5. **Unsafe surface.** 921 `#Unsafe(` in Compiler, 155 in Core, 12 in Jetpack. Cards: #6976, #4524.

## Seed corrections
- Counts: 1133 codes → 1163; 408 rows → 202 rows (959 lines); UI 104 → 122 files (55 tests); Cases 71 → 195 files; compiler_data 268/333 → 260/311; Tests .jet 17,871 → 17,904; syntax-decisions.md matches 86 of 93 meanings (not 78), and it is a generated projection.
- Other facts: RuntimeCExports.jet is generated, not hand-maintained. load and register run in parallel (16.52 and 15.67 CPU-s); driver.check.facts is the serial phase. The seed left out sema.finalize (14.15 s).
- Dropped as unverifiable: per-package function counts, "facts dominated by CostQueries" (no child spans), the E2307 hand edit, and "codec hand-written today".
