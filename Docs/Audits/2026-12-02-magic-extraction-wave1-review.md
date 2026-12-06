# Design Review: Compiler Magic Extraction Wave 1 (`Markers.jet` Split & `#CLI` → `Core/CLI`)

- **Date:** 2026-12-02
- **Scope:** Split `Compiler/Prelude/Markers.jet` (89 declarations) into irreducible core language/compiler-protocol markers vs domain markers, and extract `#CLI` / `#Arg` completely out of `Compiler/` into a single-file `Core/CLI/CLI.jet` library over general compiler seams.
- **Verdict:** **PROCEED WITH GENERAL SEAMS (no user syntax breakage).** Naive extraction into the current `UserTemplates.jet` / `Derives.jet` seam fails on 6 concrete gaps; fixing those 6 gaps as general, reusable mechanisms unblocks `#CLI` in Wave 1 and establishes the foundation for Waves 2 and 3.

---

## 1. Strongest Existing Solutions (Primary Sources)

1. **Rust `clap` (`#[derive(Parser)]`) + `proc_macro_derive`** (clap-rs/clap, `rustc` proc-macro contract): Zero CLI knowledge inside `rustc`; `clap` is an ordinary library crate emitting `Parser::parse()` + subcommand dispatch + shell completions (`clap_complete`) from struct/field attributes (`#[arg(short, long, env)]`). *Transferable strength:* clean separation of parser runtime + derive expansion + zero compiler special cases. *Weakness Jet avoids:* Rust's token-stream proc macros lack type/default/method reflection and require an external compiled proc-macro dylib; Jet's checked `TypeInfo`/`FieldInfo`/`MethodInfo` reflection + `JetEval` avoids untyped token scraping and dylibs.
2. **Swift ArgumentParser + Attached Macros (`SE-0389`, `SE-0400`)**: Typed macro roles (`member`, `extension`, `peer`) with compiler-checked diagnostics and protocol conformance synthesis (`ParsableCommand`). *Transferable strength:* protocol-driven entry dispatch (`@main` recognizes any type conforming to a standard protocol, never a hardcoded CLI type name).
3. **Zig `comptime` Reflection (`@typeInfo`) + Generic Entry Wrappers**: Normal library functions inspect struct fields, defaults, and types at compile time to generate parsers and help strings with zero special syntax. *Transferable strength:* ordinary helper functions (string transforms, multi-error checks) run directly in the comptime evaluator instead of a crippled template sub-language.
4. **Jet's Own Production Proof (`Core/Web/Web.jet:311` `#Web.Form`, `Core/Jobs/Jobs.jet:208` `#QueueJob`, `Examples/Metaprogramming/Reflection/ConsoleRegistry/CLI/cli.jet`)**: Proves `impl Marker { sites, expand, check }` + `reject(ErrStruct, at:)` with registry codes + `definition_module` hygiene already work end to end.

---

## 2. Live Inventory & Attack on Initial Assumptions

Auditing `Compiler/` exposed four major discrepancies versus the initial 5-file card summary:

1. **`#CLI` spans ~22 compiler files (~3,850 LOC), not 5.** Beyond `Prelude/Markers.jet`, `JetFoundation/CLISchema/`, `JetSema/Registration/{CLIEntry,CLISchema}.jet`, and `JetDriver/Loader/AppEntry.jet`, hardcoded `#CLI` / `Name{id: U32{246}}` / `__jet_cli_*` / `CLICommandBinding` logic lives in:
   - `Compiler/JetSema/Source/Sema/Registration/Items.jet:5053-5444` (~395 LOC validation, plus `sema_registration_cli_without_parens` at `:5320` unexpectedly called by 14 non-CLI sites in `Calls/Static.jet`, `Calls/Direct.jet`, and `Statements/Lints.jet`),
   - `Checked.jet`, `Outputs.jet:409-446` (E1308), `PublicAPI.jet:585-603`, `Jobs.jet:174-214` (E0928), `CoreUsage.jet:469-485`, `ComptimeItems.jet:1221-1226`,
   - `Calls/Core.jet:1768-1821` (**54 LOC already dead** — 0 callers; `core.args.decode<T>()` already dispatches via `CLIDecode`),
   - `JetParser/{Items.jet:2534-2543, Declarations/Markers.jet:497, Formatter/Items.jet}`,
   - `JetDriver/{SourceParsing.jet, Loader.jet, Pipeline.jet:9311-9354,9909-9924, Identity.jet, CoreReach.jet}`,
   - `JetIR/{Opt.jet:675-695, BuildExpr.jet:7691-7704, CoreReach.jet, BuildTypes.jet, BuildRows.jet}`,
   - `JetCLI/{ProgramCompletions.jet, Host.jet, LinkStep.jet, BuildWeb.jet}`.
2. **`Markers.jet` split is 54 core vs 35 domain across 11 homes (89 total).**
   - **Stay in `Compiler/Prelude/Markers.jet` (54):** `Policy`, `Overflow`, `Runtime`, `Unsafe`, `Scrub`, `Memo`, `Pre`, `Post`, `EveryField`, `Recorded`, `Kernel`, `Inline`, `MaxDepth`, `Scalar`, `Commutative`, `FFI`, `Undo`, `Close`, `ABI`, `MustUse`, `Error`, `Deprecated`, `SingleUse`, `Once`, `MoveOnly`, `Layout`, `Specified`, `Open`, `Through`, `CatchAll`, `As`, `Local`, `Shared`, `Todo`, `Shield`, `Impure`, `FX`, `Region`, `Nondeterministic`, `Context`, `ContextKey`, `Effect`, `Off`, `On`, `Target`, `Interrupt`, `Root`, `NoPrelude`, `Allow`, `Static`, `StepLimit`, `Defer`, `States`, `Protocol`.
   - **Domain markers leaving `Markers.jet` (35; Wave 1 moves `CLI` and `Arg`, while `Doc` stays shared until `#Job` moves in Wave 2 because `Doc` declares `companion: [Job, .Function]`):** `CLI`, `Arg`, `Doc`, `Codable`, `Rename`, `Redact`, `Patchable`, `Comparable`, `Equatable`, `Debug`, `Numeric`, `Printable`, `Job`, `Test`, `Waive`, `HTML`, `SQL`, `Reactive`, `Track`, `Persist`, `Live`, `DevPanel`, `Meta`, `UnitFamily`, `Deadline`, `Transact`, `Replayable`, `Repeatable`, `Receipt`, `Frame`, `Input`, `PII`, `Secret`, `Credential`, `Bindgen`.
   - **Hard coupling on `Doc`:** Moving `Doc` into `Core/CLI` before `#Job` leaves `Markers.jet` would invert the dependency graph (`#Job` uses `#Doc`). Keep `Doc` in `Markers.jet` (or neutral `Core/Prelude`) during Wave 1 and move `CLI` + `Arg` cleanly into `Core/CLI/CLI.jet`.
3. **Bare vs Qualified Marker Law (`Jet.UnqualifiedLibraryMarker`):** `JetSema/Source/Sema/MarkerModules.jet` rejects bare markers declared outside `Compiler/Prelude/Markers.jet`. Moving `CLI`/`Arg` into `Core/CLI/CLI.jet` without a **general Prelude re-export / bare-visibility seam** would break 118 test files, 19 examples, and 104 tools/gauntlet entries. Adding a general Prelude re-export table for Core-owned markers preserves bare `#CLI`/`#Arg` with zero syntax churn and zero `#CLI` special cases.
4. **Checking-settings gate (`E0936`):** `UserTemplates.jet:1558-1578` forbids non-Prelude markers from setting `$companion`/`$jumps`/etc. Wave 1 needs to confirm `CLI`/`Arg` do not require `E0936`-gated settings (they do not; only `Doc` has `companion:`), while recording the `E0936` constraint for Wave 2 (`HTML`, `SQL`, `Reactive`, `Live`, `Transact`, `Frame`).

---

## 3. Six General Compiler Seams Required (Zero `#CLI` Special Cases)

1. **S1.1 — General Prelude Marker Re-Exports:** Allow `Compiler/Prelude/Markers.jet` (and `PreludeRows.jet`) to re-export markers defined in `Core/*` modules under their bare names so `MarkerModules.jet` resolves `#CLI` and `#Arg` to `Core/CLI/CLI.jet` identically to Prelude markers without special-casing their names.
2. **S1.2 — Generic Entry-Point Protocol (`EntryArgs` / `CLIDecode`):** Replace hardcoded `Name{id: U32{246}}` and `__jet_cli_run` checks in `JetSema/Outputs.jet` (E1308) and `JetDriver/Pipeline.jet` + `AppEntry.jet` with a general entry-args trait protocol: any 1-arg `run: fn(args: T)` or `Output.Executable` whose parameter implements `core.cli.CLIEntry` / `CLIDecode` is valid, and `JetDriver` synthesizes the thin entry thunk generically (covering imported `#CLI` types with zero `AppEntry.jet` CLI special code).
3. **S1.3 — `Derives.jet` / `Reflection.jet` Completeness:**
   - Expose string transforms (`.replace`, `.to_lower`, `.to_upper`) or general comptime helper calls in `expand`.
   - Expose default literal text on `DefaultInfo` (`Reflection.jet:1642-1654`) for `--help` defaults and fallbacks.
   - Expose `cli_bindings` (bound command members) on `TypeInfo` (`Reflection.jet:3814-3884`) and `#package.version` in `.Type` templates.
   - Allow multi-error `reject(...)` collection in `expand` (currently `Derives.jet:3272,3372` aborts on the first `reject`, which breaks `cli_authority_flags_reserved.stderr` and `cli_field_marker_misuse.stderr`).
4. **S1.4 — Generic Comptime Metadata Section Emission (`jet.command`):** Allow a marker/trait impl to emit a named comptime `[U8]` section (e.g. `const __jet_section_command: [U8]`) evaluated via `JetEval` and collected generically by `JetDriver` into `result.command_record` (composing cleanly with `JobRegistry` facts until Wave 2), replacing `JetSema/Registration/CLISchema.jet` (214 LOC).
5. **S1.5 — General Generated-Wrapper Provenance, Cold Hint, & Toolchain-Parser Effect Exemption:**
   - Replace `__jet_cli_parse*` string checks in `JetIR/Opt.jet:675-695` (needed for `asm-parity collatz` O2 register pressure) with a general cold-function hint.
   - Replace `__jet_cli_*` string checks in `JetIR/BuildExpr.jet:7691-7704` and `AST/Items.jet:1703` with general `compiler_generated` / template-expanded provenance.
   - Replace hardcoded `__jet_cli_run`/`__jet_cli_parse` effect exemptions in `Pipeline.jet:9311-9354,9909-9924` (`typed_cli_entry_parser_effects_are_never_noticed.case`) with a general entry-thunk role exemption.
6. **S1.6 — Neutralize Cross-Feature Callers:**
   - Move `sema_registration_cli_without_parens` (`Items.jet:5320`) to a neutral AST helper for its 14 non-CLI callers.
   - Update `PublicAPI.jet:585-603` and `Jobs.jet:174-214` (E0928) to query generic CLI metadata/schema instead of hardcoded `Name{id: U32{246}}`.

---

## 4. Binding Cutover List (Card Cannot Close While Any Item Remains)

### Delete Completely (Zero Retired Shims/Aliases)
1. `Compiler/JetSema/Source/Sema/Calls/Core.jet:1768-1821` (`sema_data_args_decode`, `sema_call_try_args_decode` — dead code).
2. `Compiler/JetSema/Source/Sema/Registration/CLIEntry.jet` (1,281 LOC) + remove its entries in `Tests/Guards/panic_ratchet_proven.tsv` and `Tests/Guards/copy_ratchet/{ceilings,implicit}.tsv`.
3. `Compiler/JetSema/Source/Sema/Registration/CLISchema.jet` (214 LOC) + remove from `Compiler/JetCLI/hot-text.list`.
4. `Compiler/JetSema/Source/Sema/Registration/Items.jet:5053-5444` CLI validation block (after relocating `sema_registration_cli_without_parens`).
5. `Compiler/JetDriver/Source/Driver/Loader/AppEntry.jet:33-63` (`jet_driver_expand_imported_cli_entry`), `SourceParsing.jet:266`, `Loader.jet:612`.
6. Hardcoded `Name{id: U32{246}}` / `MARKER_CLI` / `MARKER_ARG` / `__jet_cli_*` dispatches in `Checked.jet`, `Outputs.jet`, `CoreUsage.jet`, `ComptimeItems.jet`, `PublicAPI.jet`, `Jobs.jet`, `Pipeline.jet`, `JetIR/Opt.jet`, `JetIR/BuildExpr.jet`, `AST/Items.jet`.
7. Remove the 28 `#Builtin.Role(.CLI*)` private compiler-bridge roles from `Core/Args/Args.jet` once `Core/CLI/CLI.jet` owns the runtime & expansion directly (preserve `core.args` `ArgsSpec`/`decode` public API or re-export cleanly with zero duplicate implementations).

### Regenerate & Keep In Sync
- `Compiler/Prelude/Markers.jet` + `Compiler/JetFoundation/Source/Policy/MarkerNames.jet` + `Tests/Policy/MarkerNames.jet`
- `Compiler/JetSema/Source/Sema/PreludeRows.jet` (`Compiler/Toolchain/PreludeRows --write`)
- `Compiler/JetCLI/Source/CLI/SyntaxDictionaryData.jet` (`Tools/Agent/SyntaxDictionaryRows.jet --write`)
- `Compiler/Prelude/CoreUnits.rows` & `Compiler/Prelude/Core.rows` (`Tools/Agent/CoreRows.jet --write`), `Core/package.jet` (`system` layer), `Compiler/JetFoundation/Source/Rings/RingLayer.jet`
- `Tools/Agent/SurfaceBudget.jet` + guards (`closed_lists`, `diagnostics_coverage`, `grammar_highlight`, `MarkerRegistryCoverage`).

### Required Verification Matrix (All Must Pass Before Closing)
- All 23 CLI UI snapshots (`Tests/UI/cli_*`, `run_parameter_needs_a_cli_struct`, `E0928_job_cli_command_clash`, `ConsoleRegistryUnparsableArgument`, `args_spec_bad_*`)
- All CLI goldens & examples (`Examples/Systems/CLI/*`, `Examples/Apps/Web/AppTypedArgs`, `Examples/Basics/FirstHour*`, `Examples/Metaprogramming/Reflection/ConsoleRegistry`) on O0, O1, O2 (and web where applicable)
- All CLI cases (`CLI/`, `CLIPartsBudget/`, `CLIPartsSurface/`, `CLIPositionals/`, `ComptimeCLIParity/`, `Authority/typed_cli_entry_parser_effects_are_never_noticed`, `BuildEntry/`, `MarkerCutover/arg_marker_*`, `OutputCallable/`, `SameSubjectDispatch/`, `Fmt/fmt_keeps_cli_*`, `CoreLib/CoreArgs*`) + 9 `Tests/CLI/shape_cli_*.txt` completion snapshots + 25 `Tests/Conformance/Corpus/Core/Args/` tests
- Compiler unit tests (`JetSema/Tests/CLIRoles.jet`, `JetDriver/Tests/CLIArgsDecode.jet`, `JetFoundation/Tests/CLIMetadata.jet`, `JetCLI/Tests/ProgramCompletions.jet`, `JetParser/Tests/Parser/MarkerRegistryCoverage.jet`)
- Repo-wide `jet check --keep-going` sweep + `jet test Compiler --profile guards` + `asm-parity collatz` O2 sanity check (proving cold hint preserves register pressure).
