# Adversarial Design Review: `jet primer` (`#7012` / Proposal Item P14)

- **Date:** 2026-11-26
- **Card:** `#7012` (Proposal item P14 — `jet primer`, single-source ~12,000-token agent primer)
- **Base Commit Audited:** `1b46b03c2fb` (`seed: batch86-s2`)
- **Verdict:** **PASS WITH BINDING SINGLE-SOURCE CUTOVER & TOKEN-BUDGET GUARD** — All four criteria (`c1`–`c4`) are unblocked on `1b46b03c2fb`. No new language keywords or editor grammar tokens are introduced. Implementation proceeds immediately after this review lands, folding `Compiler/JetCLI/Source/CLI/InspectB.jet`'s existing hand-written agent primer into one registry-backed module (`Compiler/JetCLI/Source/CLI/Primer.jet`), exposing `jet primer` at ~12,000 tokens, and enforcing drift and budget guards.

---

## 1. Executive Summary

Proposal item P14 calls for `jet primer`: a single CLI command that prints Jet's syntax, the semantics an agent needs to write valid current Jet, and a Core library index in roughly **12,000 tokens** (~48,000 bytes), generated directly from the syntax registry (`Compiler/JetFoundation/Data/Syntax/`) and `Core/` sources with no hand-written duplicate copy, failing a check whenever it drifts, and folding the existing CLI agent primer text in `Compiler/JetCLI/Source/CLI/InspectB.jet` into the one source.

Live measurement on `1b46b03c2fb` exposes why the existing `jet inspect digest` command (`InspectB.jet:248-595`) fails P14 today:

1. **9.3× over token budget:** `jet inspect digest` emits **446,717 bytes (~111,502 tokens at ~4 bytes/token)** across 1,370 lines:
   - `## Diagnostics`: **389,574 bytes (~97,393 tokens — 87.2% of output)** dumping all 959 active/reserved diagnostic rows (`what`, `why`, `fix`, `meaning`, `structured-fix`) that `jet explain <NAME|CODE>` already serves on demand.
   - `## Core module index`: **45,684 bytes (~11,421 tokens — 10.2% of output)** listing every exported symbol across all 132 `core.*` modules without compaction (`core.math` alone emits 235 items; `core.files` emits 145; `core.http` emits 140).
   - `## Markers`: **7,620 bytes (~1,905 tokens)** across 88 registered marker rules.
   - `## First program`, `## Core source rules`, `## Canonical idiom suites`, `## Keywords`, `## Built-in type names`, `## Reserved first-party names`: **3,528 bytes (~882 tokens)** combined.
2. **Duplicated hand-written primer prose:** `InspectB.jet:376-410` hard-codes `first_program_lines`, `core_rules_lines`, and `idiom_suites_lines` by hand instead of projecting Jet's syntax and semantic rules from `Compiler/JetFoundation/Data/Syntax/Spellings.jet` (`LEXICAL_LEDGER`) and `Compiler/JetFoundation/Source/Registry/EffectVocabulary.jet` (`EFFECT_VOCABULARY_ROWS`). As syntax evolves, those 11 hand-written lines in `InspectB.jet` silently drift from `Spellings.jet` (for example, `InspectB.jet:400-410` omits `LEXICAL_LEDGER`'s state lists, records vs. blocks, `|>` / `<>`, `.in_place()`, `#run` / `#if` / `#code`, `x.reflect()`, and the effect hierarchy).
3. **No top-level discovery door and no token-budget/drift guard:** Agents have to discover a nested subcommand (`jet inspect digest`), absorb 111K tokens or guess topic names, and no guard fails if primer prose duplicates registry tables or drifts out of its ~12,000-token budget.

---

## 2. Strongest Prior Art & Contrast with Jet

| System & Primary Source | What It Does Best | Where It Falls Short for P14 | Concrete Lesson for Jet `#7012` |
| :--- | :--- | :--- | :--- |
| **`llms.txt` / `llms-full.txt`** (Jeremy Howard, Answer.AI, [`llmstxt.org`](https://llmstxt.org/), Sept 2024) | Establishes the compact (~10–20K token), clean Markdown index format specifically sized for one LLM context window, separating a concise always-load primer from deep per-topic links. | Typically hand-authored or scraped from prose docs; nothing fails a build when syntax or stdlib APIs drift from the checked-in file. | Adopt the compact, flat Markdown primer layout (~12K tokens) with explicit pointers to on-demand deep tools (`jet explain`, `jet inspect digest --topic <name>`), but generate it live from compiler registries with zero checked-in copy. |
| **Rust `rustc --explain` + `rustdoc --output-format json`** (*The rustc Book*, "Error codes"; Rust RFC 2963) | Authoritative, zero-drift compiler tables for every diagnostic and machine-readable stdlib API JSON directly from crate sources. | No single budgeted primer combining language grammar, ownership/error semantics, and stdlib map in one ~12K-token output; `rustdoc` JSON for `std` is tens of megabytes. | Keep diagnostic explanations on demand (`jet explain <NAME>`) and keep `jet primer` tightly budgeted by summarizing each Core module's types and entry points while pointing to `jet inspect digest --topic core.<mod>` for full member lists. |
| **Go `go doc` + Go Language Specification** ([`pkg.go.dev/cmd/go#hdr-Show_documentation_for_package_or_symbol`](https://pkg.go.dev/cmd/go)) | Extracts live signatures directly from stdlib source with zero duplicate tables; fast, deterministic CLI output. | Covers one package at a time; does not emit a single-command language + stdlib primer for cold-start agents. | Reuse Jet's existing compile-time `CORE_DECLARATIONS` / `CORE_MODULE_EXPORTS` pipeline (already verified against `Core/` sources by `Tests/Guards/core_declarations.jet`) so the Core index is always 100% live. |
| **Elixir IEx `h` / EEP-48 Doc Chunks & Zig `zig std`** (Erlang Enhancement Proposal 48; Zig stdlib autodoc) | Embeds canonical docs directly alongside compiled artifacts so documentation ships in lockstep with the exact compiler binary version. | Built for interactive symbol lookup or HTML browsing rather than a single deterministic plain-text/JSON agent primer with a tested token budget. | Compile `jet primer` directly into the `jet` binary from `jet_foundation` registries so every `jet` binary always describes its own exact language, effects, markers, and Core surface offline. |

---

## 3. Complete Live-Code Inventory on `1b46b03c2fb`

Every place where syntax rules, agent primer prose, keyword/type/effect/marker catalogs, or Core module indexes currently live:

| Fact / Operation | Current Home(s) on `1b46b03c2fb` | Current Size / Count | Single-Source Disposition in `#7012` |
| :--- | :--- | :--- | :--- |
| **Existing CLI agent primer & digest** | `Compiler/JetCLI/Source/CLI/InspectB.jet:248-595` (`jet_cli_llm_digest`, `jet_cli_digest`, `jet_cli_digest_slices`, hand-written `first_program_lines`, `core_rules_lines`, `idiom_suites_lines`) | 446,717 bytes (~111,502 tok) full; 34 lines of hand-written prose | **Fold into `Compiler/JetCLI/Source/CLI/Primer.jet`.** Delete duplicated primer prose and helper copies from `InspectB.jet`; `jet_cli_llm_digest()` delegates to `Primer.jet` for its shared sections while keeping `jet inspect digest` (`--topic`, `--list-topics`, `--json`, `diagnostics`, full `core.<mod>` rows) intact. |
| **Canonical lexical & semantic ledger** | `Compiler/JetFoundation/Data/Syntax/Spellings.jet:11-102` (`LEXICAL_LEDGER`) | 90 rows, 20,229 raw bytes (~5,057 tok) | **Canonical source for `jet primer` syntax & semantics.** Projected live (filtered to active spellings, skipping retired-only notes or labeling them concisely); rendered into `Docs/Spec/syntax-decisions.md` by `Tools/Agent/LexicalLedger.jet`. |
| **Syntax constants & surface files** | `Compiler/JetFoundation/Data/Syntax/{CoreSurface,EffectsSurface,Markers,PackageFiles,Highlights,MathLayout,CoreCalls,Dictionary,Acronyms,Predicates}.jet` | 12 files, 204 KB | **Canonical I7 syntax registry.** Feeds `LEXICAL_LEDGER`, `KEYWORD_NAMES`, `TYPE_NAMES`, `Highlights.jet`, and `EditorGrammars.jet`; no hand-written copy in `Primer.jet`. |
| **Keywords & built-in types** | `Compiler/JetLexer/Data/Lexer/Keywords.jet` (`LEXER_KEYWORD_SPELLINGS`, `LEXER_RETIRED_SPELLINGS`); `Compiler/JetFoundation/Source/Registry/SyntaxRegistry.jet` (`KEYWORD_NAMES`, `TYPE_NAMES`); `Compiler/JetDriver/` (`JET_DRIVER_RESERVED_ROOTS`) | 50 keywords, 48 built-in types, 33 reserved roots (~1,100 bytes / ~275 tok) | **Canonical source.** Projected live into `jet primer` (distinguishing reserved lexer keywords from contextual keywords). |
| **Effect vocabulary (roots & leaves)** | `Compiler/JetFoundation/Source/Registry/EffectVocabulary.jet:76-86` (`EFFECT_VOCABULARY_ROWS`, `#run`-parsed from `Compiler/Prelude/Effects.jet`, `Core/Effects/Effects.jet`, `Core/Compiler/Meta.jet`) | Root + leaf effect table (~1,500 bytes / ~375 tok) | **Canonical source.** Projected live into `jet primer` grouped by effect root so agents see every legal `-[Effects]>` name without guessing. |
| **Registered markers** | `Compiler/Prelude/Markers.jet` -> `registration_marker_rules()` | 88 active rules (7,620 bytes / ~1,905 tok full; ~5,200 bytes compact) | **Canonical source.** Shared helper in `Primer.jet` feeds both `jet primer` (compact one-line marker table) and `jet inspect digest`. |
| **Core library index** | `Compiler/JetFoundation/Source/CoreDeclarations/Declarations.jet` (`CORE_DECLARATIONS`) -> `CoreModules.jet:788` (`CORE_MODULE_EXPORTS`), verified against `Core/` sources by `Tests/Guards/core_declarations.jet` | 132 `core.*` modules; 44,359 bytes full (~11,089 tok); **15,600 bytes (~3,900 tok)** as types + fn count / **~18,000 bytes (~4,500 tok)** as types + top functions | **Canonical source.** `jet primer` projects a budgeted compact Core index (every `core.*` module, its exported types, and leading functions with `(+N more)` pointers to `jet inspect digest --topic core.<mod>`). `jet inspect digest` retains the full expanded member list per module. |
| **Offline token dictionary (`jet explain <token>`)** | `Compiler/JetCLI/Source/CLI/SyntaxDictionaryData.jet` (generated via `Tools/Agent/SyntaxDictionaryRows.jet` + `OwnedTraitRows.jet`) | 79 KB | **Separate on-demand lookup role** (`jet explain <token>`). `jet primer` points to `jet explain <token>` rather than duplicating 79 KB of per-token dictionary entries. |
| **Diagnostic catalog** | `Compiler/JetFoundation/Source/Registry/DiagnosticRows.jet` (`diagnostic_registry_rows()`) | 959 active/reserved rows (389,574 bytes in digest) | **Omitted from `jet primer`** (on-demand via `jet explain <NAME|CODE>`); stays in `jet inspect digest --topic diagnostics`. |
| **Aspirational syntax survey** | `Docs/Spec/Reference/syntax-surface.jet` | 27 KB (explicitly non-executable owner survey) | **Unchanged** (not part of the CLI primer; explicitly marked non-executable survey). |
| **CLI command registry, help & snapshots** | `Compiler/JetFoundation/Source/Registry/CLICommands.jet`, `Compiler/JetCLI/Source/CLI/Front.jet`, `Tools/CLICensus/Census.jet`, `Docs/Spec/Reference/cli.md`, `Tools/Agent/surface_budget.tsv`, `Tests/Cases/CLIPartsRuntime/{help_frequency,help_az,help_all}.txt` | 62 top-level commands before `#7012` | **Update together** to register top-level `jet primer`, keep `Census.jet --check` and `SurfaceBudget.jet` green, and document `jet primer` in `Docs/Spec/Reference/cli.md` and `Docs/Spec/spec.md`. |
| **Editor grammars** | `Compiler/JetCLI/Source/CLI/EditorGrammars.jet`, `Tools/Editors/{Vscode,TreeSitter,Zed}` | Jet language syntax tokens only | **No new language syntax tokens.** Verify `EditorGrammars` stays clean and document in the CLI/spec reference that `jet primer` is a CLI verb requiring no grammar token changes. |

---

## 4. Adversarial Attacks & Technical Resolutions

### Attack 1: Token Budget Blowup (111,502 tokens vs. ~12,000 tokens)
- **Claim attacked:** Reusing `jet_cli_llm_digest()` directly as `jet primer` would satisfy P14.
- **Evidence:** Measured live on `1b46b03c2fb`, `jet inspect digest` outputs **446,717 bytes (~111,502 tokens)** — 9.3× above P14's ~12,000-token target. Even stripping `## Diagnostics` (389,574 bytes) leaves **57,143 bytes (~14,285 tokens)** without `LEXICAL_LEDGER` or effects, because `## Core module index` alone consumes 45,684 bytes (~11,421 tokens).
- **Resolution:** Design `jet primer` around an explicit, measured ~12,000-token (~48,000-byte) budget generated purely from canonical registries:
  1. **Orientation, First Program & Idiom Pointers** (shared single source folded from `InspectB.jet`): ~1,400 bytes (~350 tok)
  2. **Syntax & Semantics (`LEXICAL_LEDGER` from `Spellings.jet`)**: ~20,500 bytes (~5,125 tok) — every active ratified form, binding, ownership, error, control, and metaprogramming rule
  3. **Keywords, Built-in Types & Reserved Names** (`LEXER_KEYWORD_SPELLINGS`, `KEYWORD_NAMES`, `TYPE_NAMES`, `JET_DRIVER_RESERVED_ROOTS`): ~1,100 bytes (~275 tok)
  4. **Effect Vocabulary** (`EFFECT_VOCABULARY_ROWS` grouped by root): ~1,400 bytes (~350 tok)
  5. **Registered Markers** (`registration_marker_rules()`, compact signature + sites): ~6,500 bytes (~1,625 tok)
  6. **Core Library Index** (`CORE_MODULE_EXPORTS`, all 132 `core.*` modules: every exported PascalCase type + up to 4 leading functions + `(+N more)` count): ~17,500 bytes (~4,375 tok)
  - **Projected total:** **~48,400 bytes (~12,100 tokens)** — within ±1% of 12,000 tokens, containing 100% of Jet's syntax/semantics ledger, every keyword/type/effect/marker, and every `core.*` module!

### Attack 2: Two Sources of Agent Primer Text (`Primer.jet` vs. `InspectB.jet`)
- **Claim attacked:** Adding `jet primer` beside `jet inspect digest` while leaving `first_program_lines`, `core_rules_lines`, and `idiom_suites_lines` inside `InspectB.jet` would satisfy `c3`.
- **Evidence:** Criterion `c3` explicitly requires: *"The existing agent primer text in the CLI (`Compiler/JetCLI/Source/CLI/InspectB.jet`) is folded into it, leaving one source."* Leaving two copies violates both `c3` and I8.
- **Resolution:**
  - Move the single-source primer builder and all shared helpers (`jet_cli_primer_document`, `jet_cli_primer_first_program`, `jet_cli_primer_idiom_suites`, `jet_cli_primer_core_rules`, `jet_cli_primer_marker_text`, `jet_cli_primer_core_index`, `jet_cli_primer_effects_text`, `jet_cli_primer_syntax_ledger_text`) into `Compiler/JetCLI/Source/CLI/Primer.jet`.
  - Delete `first_program_lines`, `core_rules_lines`, `idiom_suites_lines`, and the duplicated formatting helpers from `InspectB.jet`.
  - Have `jet_cli_llm_digest()` in `InspectB.jet` call `Primer.jet`'s shared section builders directly (so `jet inspect digest` retains its exact topic names and full-catalog compatibility for `llm_digest_regenerates_byte_identically.case` and `llm_digest_first_program.case` while sharing **one** canonical source of primer text).
  - Add a structural assertion in `Tests/Guards/primer_drift.jet` that fails if `InspectB.jet` re-introduces hand-written primer prose (`first_program_lines`, `core_rules_lines`, `idiom_suites_lines`).

### Attack 3: What Does "a check fails when it drifts" Actually Guard Against?
- **Claim attacked:** "Because `jet primer` reads compiler constants at runtime, it cannot drift, so no drift check is needed."
- **Evidence:** Live registry reads prevent compile-time skew against compiled tables, **but** four real drift modes remain:
  1. A contributor edits `Compiler/JetFoundation/Data/Syntax/Spellings.jet` or `Core/` sources without keeping `CORE_DECLARATIONS` / `Primer.jet` aligned.
  2. A contributor adds hand-written syntax or Core tables into `Primer.jet` or `InspectB.jet` instead of projecting registries.
  3. Registry growth silently pushes `jet primer` far past 12,000 tokens (e.g. 25,000 tokens), defeating its purpose as a compact agent context primer.
  4. A section heading or registry projection drops a category (e.g. omits `LEXICAL_LEDGER`, `EFFECT_VOCABULARY_ROWS`, `registration_marker_rules()`, or `CORE_MODULE_EXPORTS`).
- **Resolution:** Ship **three** interlocking drift checks:
  1. `jet primer --check` (built into the CLI verb itself): regenerates the primer, verifies every required registry-backed section is non-empty, verifies every `LEXICAL_LEDGER` active spelling, `KEYWORD_NAMES`, `TYPE_NAMES`, `EFFECT_VOCABULARY_ROOTS`, marker rule, and `CORE_MODULE_EXPORTS` module is present, verifies byte-identical determinism across two builds, and enforces the token budget band (`8,000 <= estimated_tokens <= 16,000`, targeting ~12,000 tokens); exits `0` when clean and `1` with a clear diagnostic when drifted.
  2. `Tests/Guards/primer_drift.jet` (repo guard test): parses `Compiler/JetFoundation/Data/Syntax/Spellings.jet`, `Compiler/JetCLI/Source/CLI/Primer.jet`, and `Compiler/JetCLI/Source/CLI/InspectB.jet` directly from source to enforce: (a) `Primer.jet` imports and projects `LEXICAL_LEDGER`, `KEYWORD_NAMES`, `TYPE_NAMES`, `EFFECT_VOCABULARY_ROWS`, `registration_marker_rules`, and `CORE_MODULE_EXPORTS`, (b) `InspectB.jet` contains zero duplicated primer prose and delegates to `Primer.jet`, and (c) `Core/` module inventory stays paired with `Tests/Guards/core_declarations.jet`.
  3. `Compiler/JetCLI/Tests/Primer.jet` (in-package compiler unit test): executes `jet_cli_primer_document()` directly in `JetCLI` tests, checking every section, determinism, token budget window, JSON envelope (`jet.status/v1`, `action: "primer"`), `--list-sections` / `--section <name>`, and `--check`.

### Attack 4: CLI Registry, Help Snapshots, and Surface Budget Coupling
- **Claim attacked:** Adding `"primer"` to `Front.jet` is enough to ship `jet primer`.
- **Evidence:** Jet enforces strict single-source CLI inventory across five places:
  1. `Compiler/JetFoundation/Source/Registry/CLICommands.jet` (`JET_CLI_COMMANDS`, numbered `1..N` with unique `frequency_rank`).
  2. `Tools/CLICensus/Census.jet --check` verifies contiguous `1..N` ranks and exact sync with `Docs/Spec/Reference/cli.md`.
  3. `Tools/Agent/SurfaceBudget.jet` checks `Tools/Agent/surface_budget.tsv` `cli-commands` ceiling against top-level entries in `JET_CLI_COMMANDS`.
  4. `Tests/Cases/CLIPartsRuntime/{help_frequency,help_az,help_all}.txt` snapshot `jet help`, `jet help --sort az`, and `jet help --all` verbatim; `Tests/Cases/CLIPartsSurface/top_level_help_is_registry_inventory_and_env_help_lists_live_actions.case` checks top-level help inventory.
  5. `Compiler/JetFoundation/Source/Registry/CLICommands.jet` `JET_CLI_FLAGS` registers command-scoped flags (`--check`, `--list-sections`, `--section`) so `jet primer --check` / `jet primer --section <name>` are accepted by `Registry.jet` flag validation!
- **Resolution:** Register `primer` in `CLICommands.jet` (rank `63`, usage `primer [--json] [--check] [--list-sections] [--section <name>]`), register its flags (`--list-sections`, `--section`; `--check` is already registered and gets `/primer` added to its scope), regenerate `Docs/Spec/Reference/cli.md` via `Tools/CLICensus/Census.jet --write`, update `Tools/Agent/surface_budget.tsv` cleanly (no decision IDs in why), and update `Tests/Cases/CLIPartsRuntime/{help_frequency,help_az,help_all}.txt` in the same cutover patch.

### Attack 5: `copy_ratchet` and `panic_ratchet` Compliance in `Compiler/JetCLI/`
- **Claim attacked:** Moving helpers out of `InspectB.jet` into `Primer.jet` could trip `Tests/Guards/copy_ratchet.jet` (new `.jet` files under `Compiler/` have default ceiling `0`!).
- **Evidence:** `Tests/Guards/copy_ratchet/ceilings.tsv` caps `InspectB.jet` at `11` and any unlisted `Compiler/` file at `0`. `InspectB.jet:265` currently has `.copy()` inside `jet_cli_digest_list`.
- **Resolution:** Write `Compiler/JetCLI/Source/CLI/Primer.jet` with **zero `.copy()` calls** and **zero `panic(...)` calls** (and zero `#Unsafe`), keeping both `copy_ratchet` and `panic_ratchet` 100% green without touching `ceilings.tsv`.

### Attack 6: Executable Golden Example & Cross-Tier Proof (`c4` & I5/I9)
- **Claim attacked:** A `.case` CLI test alone proves `c4`.
- **Evidence:** Criterion `c4` and I5/I9 require an executable example under `Examples/` with non-trivial golden `.out` output proving the feature's meaning on every applicable tier (O0, O1, O2), plus spec and reference page updates.
- **Resolution:**
  - Add `Examples/Tooling/Primer/Primer.jet` and `Examples/Tooling/Primer/Primer.out` — a self-contained, executable Jet program demonstrating the primer's canonical budget/section model and Jet surface constructs (immutable/mutable bindings, records, enums, dispatch tables, `??` fallbacks, collecting loops, `core.text` / `core.files` indexing) and printing a structured report of primer sections, token budget calculation, and verified Core/syntax invariants (never only `"ok"`), proven identical across O0, O1, and O2.
  - Add `Tests/Cases/Truthfulness/primer_matches_registries_and_budget.case` testing `jet primer`, `jet primer --json`, `jet primer --list-sections`, `jet primer --section <name>`, and `jet primer --check`.
  - Update `Docs/Spec/Reference/cli.md` (root command index + durable `jet primer` contract), `Docs/Spec/spec.md` (CLI & agent orientation reference), `Examples/Tooling/README.md` (if indexed), and verify `EditorGrammars` requires no language-token changes.

---

## 5. Binding Cutover List

Every item below must land in `#7012` Wave 1 before the card can close:

1. **New single-source primer module (`Compiler/JetCLI/Source/CLI/Primer.jet`):**
   - `jet_cli_primer_document()` projecting `LEXICAL_LEDGER`, `KEYWORD_NAMES` / `LEXER_KEYWORD_SPELLINGS`, `TYPE_NAMES`, `JET_DRIVER_RESERVED_ROOTS`, `EFFECT_VOCABULARY_ROWS`, `registration_marker_rules()`, and budgeted `CORE_MODULE_EXPORTS` (~12,000 tokens).
   - `jet_cli_primer(options, color, json)` handling default output, `--json` (`jet.status/v1`, `action: "primer"`), `--list-sections`, `--section <name>`, and `--check` (budget + completeness + determinism drift gate).
   - Zero `.copy()`, zero `panic()`, zero `#Unsafe`.
2. **Delete duplicate primer text in `Compiler/JetCLI/Source/CLI/InspectB.jet`:**
   - Delete hand-written `first_program_lines`, `core_rules_lines`, `idiom_suites_lines`, and duplicated marker/section helpers from `InspectB.jet`.
   - Route `jet_cli_llm_digest()` through `Primer.jet`'s shared section builders so one source owns all agent primer text.
3. **Wire CLI command & registry (`CLICommands.jet`, `Front.jet`, `Tools/Agent/surface_budget.tsv`):**
   - Register `primer` in `Compiler/JetFoundation/Source/Registry/CLICommands.jet` (`JET_CLI_COMMANDS` + `JET_CLI_FLAGS`).
   - Dispatch `"primer"` in `Compiler/JetCLI/Source/CLI/Front.jet`.
   - Update `Tools/Agent/surface_budget.tsv` `cli-commands` row (no decision IDs).
   - Update `Tests/Cases/CLIPartsRuntime/{help_frequency,help_az,help_all}.txt` snapshots to match `jet help` with `primer`.
4. **Drift checks & tests:**
   - `Compiler/JetCLI/Tests/Primer.jet` (unit tests for sections, token budget window, `--check`, `--json`, determinism, and `InspectB` parity).
   - `Tests/Guards/primer_drift.jet` (repo guard verifying `Primer.jet` projects all registries, `InspectB.jet` holds zero duplicate primer prose, and `Spellings.jet` entries stay in sync).
   - `Tests/Cases/Truthfulness/primer_matches_registries_and_budget.case` (CLI integration case test).
5. **Executable golden example & documentation:**
   - `Examples/Tooling/Primer/Primer.jet` + `Examples/Tooling/Primer/Primer.out` (verified on O0, O1, O2).
   - `Docs/Spec/Reference/cli.md` (regenerated index via `Tools/CLICensus/Census.jet --write` + durable `jet primer` contract).
   - `Docs/Spec/spec.md` (document `jet primer` alongside CLI orientation tools and note editor grammars need no token changes).
   - `Examples/Tooling/README.md` (add `Primer` row so doc example references stay complete).

---

## 6. Disjoint Path Verification

This review and its wave cutover touch zero files owned by concurrent waves:
- Untouched: `Compiler/JetCLI/Source/CLI/InspectFootprint.jet`, `Compiler/JetLSP/Source/LSP/Footprint.jet`, `Compiler/JetSemIndex/Source/SemIndex/Footprint.jet`, `Compiler/Prelude/Diagnostics.jet`, `Compiler/JetSema/Source/Sema/{NameWins,UnicodeConfusables}.jet`.

**Verdict:** **PASS.** Ready to implement Wave 1 on top of this review.
