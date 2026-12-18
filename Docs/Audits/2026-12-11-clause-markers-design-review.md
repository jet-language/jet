# Design review: clause sublanguages to Core DSLs, markers, methods, and `distinct` (Proposal P1)

- **Date:** 2026-12-11
- **Card:** #7003, criterion 1 (pre-build design review of Proposal P1: `Clause sublanguages become marker vocabularies: #States, #Protocol, #Migration, #Defer, x.freeze() and Distinct<T>`)
- **Base tree:** `dev` at `7b38e65d166` ("Batch-5: runtime futex deadlock fix, G1-G4 features, and 40 known-failing closures"). Every file path, symbol, constant, registry row, and line number below was read directly from that tree.
- **Prior reviews in scope:**
  - `Docs/Audits/2026-11-27-unified-defer-marker-review.md` (#7063 `#Defer` review)
  - `Docs/Audits/2026-11-27-dsl-library-ffi-extraction-review.md` (#7066 DSL extraction review)
  - `Docs/Audits/2026-12-03-clause-sublanguages-review.md` (earlier #7003 review at `10ac39395cf`, prior to the Dec 4–11 cutover commits across #7003, #7063, #7064, #7065, and #7066)
- **Scope:** Whole-mechanism review of all six elements named in Proposal P1 — typestate (`state`/`#States`/`States{…}`), session protocols (`protocol`/`#Protocol`/`Protocol{…}`), schema migrations (`migration`/`#Migration`/`Migration{…}`), scope cleanup (`defer`/`#Defer`), immutable snapshots (`freeze`/`x.freeze()`), and nominal wrappers (`distinct`/`Distinct<T>`) — plus the `yield`→`Emit` and `it` siblings that share #7003's keyword-surface cleanup.
- **Method:** Read-only static inspection of `Compiler/`, `Core/`, `Jetpack/`, `Tools/Editors/`, `Docs/Spec/`, `Examples/`, and `Tests/` at `7b38e65d166`. No compiler was built, no test suite was executed, and no timings were measured; every performance observation is structural and marked unmeasured.

---

## Verdict

**PASS with conditions for the settled four-shape P1 architecture; FAIL on full single-source closure until the 11 live defects and 5 ballots below are resolved.**

Between `10ac39395cf` (2026-12-03) and `7b38e65d166` (2026-12-11), the bulk of P1's surface cutover landed on `dev` across #7003, #7063, #7064, #7065, and #7066 — **and abandoned P1's original uniform `#Marker(...)` headline for four of the six items**, settling on a four-shape partition:

1. **Core DSLs (`Name{…}`) for structured sublanguages:** `States{…}` (`Core/States/States.jet`), `Protocol{…}` (`Core/Tasks/Protocol.jet`), and `Migration{…}` (`Core/Encoding/Migration.jet`).
2. **One cleanup marker (`#Defer`):** `#Defer(when?, scope:?) { … }` (`Compiler/Prelude/Markers.jet:940`).
3. **One compiler-owned snapshot method (`x.freeze()`):** `METHOD_FREEZE` (`Compiler/JetFoundation/Data/Syntax/CoreSurface.jet:408`).
4. **One nominal-declaration keyword (`distinct`):** `KW_DISTINCT` (`Compiler/JetFoundation/Data/Syntax/PackageFiles.jet:78`), keeping `Name: distinct Base` and `Name: distinct Int(lo..hi)` and deleting `Distinct<T>`.

That architectural pivot is **sound** and satisfies I8 ("one mechanism; a new user-facing concept collapses an existing one or proves library code cannot express it") far better than shoehorning three structured mini-languages and one nominal declaration into `#Marker(...)` payloads. The retired keyword forms (`state { … }`, `protocol Name { … }`, `migration Name { … }`, `defer { … }`, `freeze(x)`, `yield`, `it`), the interim marker duplicates (`#States`, `#Protocol`, `#Migration`), and the pseudo-generic `Distinct<T>` are all gone from `JET_KEYWORD_LIST`, `Compiler/Prelude/Markers.jet`, and the parser.

However, attacking the live tree at `7b38e65d166` exposes **11 concrete single-source violations, dead seams, semantic divergences, and leftovers** that remain live after the Dec 4–11 commits:

- **Driver expansion is a hardcoded two-pass pipeline, not a fixpoint loop** (`Compiler/JetDriver/Source/Driver/Pipeline.jet:7499-7528`, `StatesRound.jet`, `StatesMembers.jet:60-74`).
- **`States` still has two declarations and an un-unified reflection shape** (`Compiler/Prelude/Facts.jet:262` `TypeStates` vs. `Core/States/States.jet:61` `States`; `T.$states` projects `StateInfo` without `groups`).
- **Generic typestate owners are half-built** (`Docs/Spec/spec.md:2112-2117` admits `Shelf<Int>.Empty` does not parse), and **JetDoc drops `States{…}` on enums** (`Compiler/JetCLI/Source/CLI/Docs.jet:401-420`).
- **`DSL.format` is dead in `jet fmt`:** `Core/States/States.jet:96` implements `format`, `Formatter/Items.jet:2167-2173` ignores it and prints raw text, and `Protocol`/`Migration` omit `format` entirely.
- **`#Defer` still splits into a live I8 dual (`StmtKind.DeferClose` vs. `StmtKind.Defer`)** across AST, TAST, Sema, `LocalObligations`, Formatter, and IR — producing divergent behavior between `#Defer { close(f) }` and the spec-equivalent `#Defer(.Always) { close(f) }`.
- **`#Defer` enforces outer-scope capture safety with a hardcoded 14-name string allowlist** (`Compiler/JetSema/Source/Sema/Statements/Defer.jet:87-95`), violating I8 ("never by spelling").
- **`Protocol{…}` uses a non-blocking append-only `Shared<[Wire]>` log, forces `.copy()` on every message field** (`Core/Tasks/Protocol.jet:181-208`), and has **zero coverage in `Docs/Spec/spec.md` and `Docs/Spec/Reference/syntax-surface.jet`**.
- **`Migration{…}` leaks stringly-typed compiler coupling** (`Sema/Migrations.jet:55-98`) and **reports all E0910 step errors on the struct's `#Codable(published)` span** (`Sema/SchemaMigration.jet:82`) because `SemaMigrationStep` carries no step span.
- **`x.freeze<T>()` produces a nonsensical E0104 count ("got 0")** (`Sema/Expressions.jet:877-879`), and `freeze` is missing from `Compiler/JetCLI/Source/CLI/SyntaxDictionaryData.jet`.
- **`distinct` retains a duplicate range-bound parser branch emitting E0003** (`Parser/Declarations/Types.jet:211-255` vs. `Parser/Types.jet:383`) and a stale `Distinct<Int>` comment (`Sema/Registration/Checked.jet:3358`).
- **TreeSitter still lists `"via"` as a keyword** (`Tools/Editors/TreeSitter/grammar.js:418`, `src/grammar.json:2107`), and **#7003's criteria text still names the superseded `#States`/`#Protocol`/`#Migration`/`Distinct<T>`/"13 words" headline**.

Every one of these gaps is mapped to a binding cutover item (§5) and an explicit ballot or implementation criterion (§6).

---

## 1. Proposal P1 vs. the Settled Mechanism

Proposal P1 originally grouped six distinct language mechanisms under one banner: "Clause sublanguages become marker vocabularies: `#States`, `#Protocol`, `#Migration`, `#Defer`, `x.freeze()` and `Distinct<T>`." Treating all six as `#Marker(...)` invocations failed adversarial scrutiny because the six mechanisms do not share one semantic role:

| P1 item | Original P1 spelling | Settled mechanism on `dev` | Owning card | Why `#Marker(...)` failed or succeeded |
|---|---|---|---|---|
| Typestate | `#States({…}, groups: {…})` | Core DSL member `States{…}` inside a struct or enum body (`Core/States/States.jet`) | #7003 | `#States` used a nested record literal with a weaker semantic rule (auto-adding target-only names, hiding E0151 typos) and reused E0003 for parse errors. `States{…}` puts the body grammar in Core via `impl DSL` while keeping sema's `StateDecl` typestate checker intact. |
| Session protocol | `#Protocol([…]) Name: module {}` | Core DSL binding `Name: Protocol{…}` via `impl DSL` + `impl ExpandItems` (`Core/Tasks/Protocol.jet`) | #7066 | A module-marker list forced awkward array-of-tuples syntax and collided with the `Protocol` type name. `Protocol{…}` parses line-oriented `client:`/`server:` steps in Core and expands `Client`, `Server`, `Link`, `Wire`, and message structs through the general `ExpandItems` seam. |
| Schema migration | `#Migration(from:, steps:)` | Core DSL binding `Name: Migration{…}` via `impl DSL` + `impl ExpandItems` (`Core/Encoding/Migration.jet`) | #7066 | Migration steps embed typed expressions (`add f: T = default`, `change f: Old -> New via { … }`). `Migration{…}` parses steps in Core, expands typed helper functions with `copied`/`copied_from` span mapping, and binds structured `SchemaMigrationPlan` via `expand_data()`. |
| Scope cleanup | `#Defer(when?, scope:?) { … }` | Marker statement `#Defer(when?, scope:?) { … }` (`Compiler/Prelude/Markers.jet:940`) | #7063 | Cleanup is lexical control flow inside statement blocks, not a declaration sublanguage. One marker unifies `defer`, `scope.guard`, `on_commit`, `on_rollback`, `Rollback`, and `#Close` (`impl Close`). |
| Immutable snapshot | `x.freeze()` | Compiler-owned value method `x.freeze()` (`METHOD_FREEZE`, `CoreSurface.jet:408`) | #7003 | Aligns with `x.copy()` and `x.move()` as unshadowable value operations; retires `KW_FREEZE` and free call `freeze(x)`. |
| Nominal wrapper | `Name: Distinct<T>` | Kept keyword `Name: distinct Base` / `Name: distinct Int(lo..hi)` (`KW_DISTINCT`) | #7003 | `Distinct<T>` looked generic but was not a type, needed special-cased E0119 refusals, and added zero capability over `distinct Base` because `parser_parse_inline_range` already handles `Int(lo..hi)` in every type position. |

Related #7003 keyword-retirement siblings:

- **`yield` → `Emit<T>`:** Retired from syntax and keywords; `Emit<T>` is a Core `#Effect` trait (`Core/Prelude/Prelude.jet`), and E0805 is now `EmitOutsideStream` (`Compiler/Prelude/Diagnostics.jet:2278`). Formatter `.Yield` emission and TreeSitter `"yield"` are gone.
- **`it`:** Retired from keywords, parser, sema, and TreeSitter; #7065 closed in `e71cdd10239`, and both `Tests/UI/E0107_bindingless_loop_it.{jet,stderr}` and `Tests/UI/bindingless_loop_arrow_it.{jet,stderr}` exist on `dev`.
- **`#Task` / `#Foreign`:** Owned and landed on #7064 (`f26cf3708e1`, `d7cd1704190`).

---

## 2. Strongest Existing Solutions (Primary Sources)

| Domain | Peer & primary source | Mechanism | Concrete lesson for Jet's P1 mechanism |
|---|---|---|---|
| **Typestate** | **Obsidian** — Coblenz et al., "Obsidian: Typestate and Assets for Safer Blockchain Programming", *ACM TOPLAS* 42(3), 2020 (`doi:10.1145/3417516`) | States declared inside the owning contract body; state-qualified types (`Order@Draft`) checked by the compiler. | Confirms owning-type placement and checker-owned transitions while separating body parsing from semantic verification. |
| **Typestate** | **Plaid** — Aldrich, Sunshine, Saini, Sparks, "Typestate-Oriented Programming", *Onward!* 2009 (`doi:10.1145/1639950.1640073`) | Separate first-class state declarations outside the class. | Demonstrates the companion-declaration split Jet deliberately rejected (deleting top-level `state Owner { … }` and E0157). |
| **Typestate DSL** | **Rust `typestate` crate** — Duarte & Ravara, "Retrofitting Typestates into Rust", *SBLP* 2021 (`doi:10.1145/3475061.3475082`; `github.com/rustype/typestate`) | Procedural-macro DSL checking automaton properties with token-mapped spans. | Proves library-parsed typestate with exact source spans works; Jet improves on it by keeping transition checking in sema rather than encoding arrows solely in trait bounds. |
| **Fixpoint expansion** | **Rust `rustc`** — *rustc-dev-guide*, "Macro expansion" (`rustc-dev-guide.rust-lang.org/macro-expansion.html`) | `fully_expand_fragment` loops over a queue of unexpanded invocations until empty or no progress (an explicit cycle/stall error), enqueuing any invocations emitted by earlier expansions. | Directly exposes Attack 1: Jet's current hardcoded 2-pass `ExpandItems` → `StatesRound` → `LoopProbe` pipeline lacks a fixpoint queue and fails on nested or `#loop`-generated heads. |
| **Member expansion** | **Swift Attached Macros** — SE-0389 (`github.com/swiftlang/swift-evolution/blob/main/proposals/0389-attached-macros.md`) | `@attached(member)` contributes declarations to an owning type without creating a second namespace. | Precedent for `States{…}` contributing a type-body fact (`StateDecl`) to its enclosing struct or enum. |
| **Session protocols** | **Scribble / Multiparty Session Types** — Honda, Yoshida, Carbone, *POPL* 2008 (`doi:10.1145/1328438.1328472`); **Rust Session Types** — Jespersen, Munksgaard, Larsen, *WGP* 2015 (`doi:10.1145/2808098.2808100`) | Protocols generate dual linear endpoint types communicating over a typed synchronized channel where receive awaits the peer's send. | Exposes Attack 7: real session protocols synchronize send/receive over channels (blocking/awaiting) and move payloads by ownership rather than polling an append-only `Shared<[Wire]>` log with forced `.copy()`. |
| **Schema migrations** | **Cambria** — Litt, van Hardenberg, Henry, "Cambria: Schema Evolution in Distributed Systems with Edit Lenses", *Ink & Switch*, 2020 (`inkandswitch.com/cambria/`) | Declarative lens steps (`rename`, `add` with default, `remove`, `convert`) validated against historical schemas with per-step attribution. | Validates Jet's step vocabulary (`rename`, `add`, `remove`, `change`) and highlights Attack 8: step errors must point at the offending step, not only the record header. |
| **Scope cleanup** | **Zig** (`defer` / `errdefer`, `ziglang.org/documentation/master/#defer`), **D** (`scope(exit|success|failure)`, `dlang.org/spec/statement.html#scope-guard-statement`), **Swift** (`defer`), **Go** (`defer`, function-scoped dynamic stack) | Block-scoped inline LIFO (`Zig`/`D`/`Swift`) achieves zero heap allocation; function-scoped (`Go`) allocates dynamically when loop-nested. | Validates `#Defer`'s default `.Block` scope with static multiplicity (`Once`/`Bounded(n)`/`Unbounded`) and highlights Attack 5: none of these peers split `close(x)` into a second AST/IR statement kind with divergent semantics. |
| **Immutable snapshots** | **Pony** — Clebsch et al., "Deny Capabilities for Safe, Fast Actors", *AGERE!* 2015 (`doi:10.1145/2824815.2824816`); **Midori** — Duffy, "Safe Native Code" (2016) | Deeply immutable values (`val` / `immutable`) cross task boundaries without data races and erase cleanly at runtime. | Validates `x.freeze()` as an ownership-checked deep snapshot that erases to an owned value in codegen without runtime lock overhead. |
| **Nominal & range types** | **Nim `distinct`** (`nim-lang.org/docs/manual.html#types-distinct-type`), **Ada 2012** RM 3.4 & 3.5.4 (`ada-auth.org/standards/12rm/html/RM-3-4.html`), **Haskell 2010** §4.2.3 `newtype` | Declaration-level nominal wrapper with explicit trait/operation borrowing and optional range bounds, zero runtime representation cost. | Validates keeping `Name: distinct Base` and `Name: distinct Int(lo..hi)` over `Distinct<T>`, matching Jet's `#[Comparable, Display]` forwarding and transparent `BuildDistinct.jet` lowering. |

---

## 3. Live Codebase Inventory (Single-Source Census at `7b38e65d166`)

Every place each P1 fact or operation currently lives in the repository, separating what has been cleanly unified from what still carries duplicate copies, hidden couplings, or leftovers.

### 3.1 Typestate (`States{…}`)

| Layer | Live location(s) at `7b38e65d166` | State / findings |
|---|---|---|
| **Syntax & marker registry** | `Compiler/JetFoundation/Data/Syntax/Spellings.jet:84` (DSL head row mentions `States{…}`); `KW_STATE_DECL`, `MARKER_STATES`, `NAME_MARKER_STATES`, and E0157 are **deleted** (0 hits in `Compiler/`). | Clean cutover of keyword & marker rows. |
| **Core DSL** | `Core/States/States.jet:30-114` (`StatesName`, `StatesArrow`, `StatesGroup`, `StatesShape`, `States` implementing `DSL` with `parse`, `highlight`, `format`, `build`; body syntax errors emit E3632). | `format` (`:96`) is implemented and doctested, but has **0 callers** in `Compiler/`. |
| **Fact plane** | `Compiler/Prelude/Facts.jet:260-269` declares `TypeStates: struct { impl Fact { name: "States", holds: .Value, safe: .Gain, gates: [] } }`. | **Second declaration** for the `States` concept alongside `Core/States/States.jet:61`. |
| **Parser** | `Compiler/JetParser/Source/Parser/Declarations/States.jet:23-116` (`parser_states_member_ahead`, `parser_parse_states_member`, `parser_refuse_states_member`, `parser_report_repeated_states_member`, `parser_take_states_member`). | Recognizes `States` + `{` in struct/enum bodies; spaced `States {` emits E3631 with Safe edit; wrong sites emit E0158; duplicate emits E0168. Unclosed `States{` (`:106`) still calls `parser_add_error` (E0003). |
| **Driver expansion** | `Compiler/JetDriver/Source/Driver/Pipeline.jet:7499-7528`; `Compiler/JetDriver/Source/Driver/StatesRound.jet:59-188` (`jet_driver_states_round`, `jet_driver_states_round_over`, `jet_driver_states_load`); `Compiler/JetDriver/Source/Driver/CompilerQueries.jet:347`. | **Hardcoded 1-shot round after `ExpandItems`**, before `LoopProbe` (`#loop`). Not a fixpoint loop. |
| **Sema lowering & checking** | `Compiler/JetSema/Source/Sema/Registration/StatesMembers.jet:29-316` (`sema_states_round_members`, `sema_states_generated_round_members`, `sema_states_lower_inputs`, `sema_states_lower_generated`, E3633, E3634); `Registration/Items.jet:6326`; `Registration/StateTypes.jet`; `Registration/StateFacts.jet` (E0151, E0166, E0167, E0169, E0174); `Sema/Typestate.jet` (E0150, L0152/L0153). | `StatesMembers.jet:60-74` hardcodes `SEMA_EXPAND_ITEMS_PACK_TYPE`, prefilters with `!source.contains("States")`, and re-lexes/re-parses `ExpandItems` output a second time. Generic owners (`Shelf<Int>.Empty`) have no parseable state-type syntax. |
| **Reflection** | `Compiler/JetSema/Source/Sema/Expressions/FactReads.jet:753,838,1671,1804` (`sema_fact_state_infos`). | `T.$states` / `T.reflect().states` projects `[StateInfo]`, separate from `StatesShape` and omitting `groups`. |
| **Diagnostics** | `Compiler/Prelude/Diagnostics.jet`: E0151 (`:1843`), E0158 (`:1963`), E0166 (`:1986`), E0168 (`:2039`), E0169 (`:2060`), E0174 (`:2162`), E3631 (`:22638`), E3632 (`:22660`), E3633 (`:22680`), E3634 (`:22700`). | E0157 deleted. |
| **Formatter, LSP, SemIndex, JetDoc** | `JetParser/Source/Formatter/Items.jet:2167-2173` (`jfmt_fmt_state_section`); `JetLSP/Source/LSP/Navigation.jet:222,271`; `JetSemIndex/Source/SemIndex/Build.jet:3592`; `JetCLI/Source/CLI/Docs.jet:401-403`. | Formatter prints `state.raw` verbatim instead of calling `States.format`. JetDoc emits `States{ … }` on structs (`:401-403`) but **omits it on enums (`:415-420`)**. |
| **Editors & Spec** | `Tools/Editors/TreeSitter/grammar.js:341-346` (`$.states_head`); `JetCLI/Source/CLI/EditorGrammars.jet:625`; `Tools/Editors/jet.tmGrammar:339`; `Tools/Editors/Vscode/Syntaxes/jet.tmLanguage.json:339`; `Tools/Editors/Zed/languages/jet/highlights.scm:165`; `Docs/Spec/spec.md:2026-2130`; `Docs/Spec/Reference/syntax-surface.jet:728-731`; `Docs/Research/2026-12-01-puzzle-design-evaluation-of-jet.md:178` (dated correction added). | Spec section and editor scopes landed. |

### 3.2 Session Protocols (`Protocol{…}`)

| Layer | Live location(s) at `7b38e65d166` | State / findings |
|---|---|---|
| **Syntax & marker registry** | `KW_PROTOCOL`, `PROTO_CLIENT`, `PROTO_SERVER`, `MARKER_PROTOCOL`, `NAME_MARKER_PROTOCOL`, `Parser/Declarations/Protocols.jet`, and `Sema/Registration/Protocols.jet` are **deleted** (0 hits). | Clean deletion of compiler-native protocol grammar and `#Protocol` marker. |
| **Core DSL & `ExpandItems`** | `Core/Tasks/Protocol.jet:1-525` (`Protocol`, `ProtocolStep`, `ProtocolField`, `impl DSL` with `parse`/`highlight`/`build`, `impl ExpandItems` generating message structs, `Wire`, `Link`, `#Linear Client` & `#Linear Server` with `States{…}`, and send/`recv_*` methods). | Imports `core.states.[States]` (`:32`) solely so the driver loads `core.states` for the generated `States{…}` members. No `DSL.format` implementation. `Link` uses an unbounded `Shared<[Wire]>` list; `recv_*` is non-blocking (`Err` if not yet sent); send methods emit `{field.name}.copy()` (`:199`). |
| **Sema / IR** | Zero protocol-specific code in `JetParser/`, `JetSema/`, or `JetIR/`. Uses `Sema/Registration/ExpandItems.jet` + `StatesRound.jet`. | Fully extracted to Core, coupled only via `ExpandItems` → `StatesRound`. |
| **Examples & Docs** | `Examples/Concurrency/Protocol.jet`, `Examples/Types/ClauseSublanguageMarkers.jet:106-125`; `Docs/Spec/architecture.md:205`; `Docs/Spec/Reference/core-library.md:733`. | **0 mentions of `Protocol{` in `Docs/Spec/spec.md` and `Docs/Spec/Reference/syntax-surface.jet`.** |

### 3.3 Schema Migrations (`Migration{…}`)

| Layer | Live location(s) at `7b38e65d166` | State / findings |
|---|---|---|
| **Syntax & marker registry** | `KW_MIGRATION`, migration verbs, `MARKER_MIGRATION`, `Parser/Declarations/Migrations.jet`, and E0748 are **deleted** from compiler registries and parser. | **Leftover:** `Tools/Editors/TreeSitter/grammar.js:418` and `Tools/Editors/TreeSitter/src/grammar.json:2107` STILL include `"via"` in the keyword list. |
| **Core DSL & `ExpandItems`** | `Core/Encoding/Migration.jet:1-539` (`SchemaMigrationStep`, `SchemaMigrationPlan`, `Migration`, `impl DSL` with `parse`/`highlight`/`build`, `impl ExpandItems` with `Data: SchemaMigrationPlan`, emitting `priv migrate_*` helper functions with `copied`/`copied_from` spans and binding `expand_data()`). | No `DSL.format` implementation. `SchemaMigrationStep` carries `from_type_at`/`to_type_at`/`expr_at`, but **no step span** for sema diagnostics. |
| **Sema coupling** | `Compiler/JetSema/Source/Sema/Migrations.jet:55-207` (`SEMA_MIGRATION_PLAN_TYPE: "SchemaMigrationPlan"`, `SEMA_MIGRATION_DATA_PREFIX: "__jet_expand_data_"`, `sema_migration_plans`, `sema_migration_canonical_shape`); `Compiler/JetSema/Source/Sema/SchemaMigration.jet:41-292` (E0910 diffing); `Sema/Registration/LazyDerives.jet:715,781`; `Sema/Calls/DataFilterSQL.jet:186`. | Sema inspects a stringly-typed `CtValue` struct named `"SchemaMigrationPlan"`, re-parses `from_type`/`to_type` with `parse_type_text`, and reports **all E0910 step errors on the struct's `#Codable(published)` span** (`SchemaMigration.jet:82`). |
| **Examples & Docs** | `Examples/Data/DecodeMigration.jet`, `Examples/Data/Migrations/run.jet`, `Examples/Data/TableMigration.jet`, `Examples/Data/TableSecretMigration.jet`; `Docs/Spec/spec.md:1773-1779`; `Docs/Spec/Reference/syntax-surface.jet:815-833`; `Docs/Spec/architecture.md:165`. | Documented and golden-tested. |

### 3.4 Scope Cleanup (`#Defer`)

| Layer | Live location(s) at `7b38e65d166` | State / findings |
|---|---|---|
| **Syntax & marker registry** | `Compiler/Prelude/Markers.jet:935-942` (`Defer: struct { when: DeferWhen{.Always}, scope: DeferScope{.Block} }`); `Compiler/JetFoundation/Source/Policy/MarkerNames.jet:26` (`MARKER_DEFER`); `Core/Compiler/Lang.jet:54-62` (`DeferScope`, `DeferWhen`); `JetCLI/Source/CLI/SyntaxDictionaryData.jet:227`. | `defer` keyword, `scope.guard`, `on_commit`, `on_rollback`, `Rollback`, and `#Close` are **deleted** (0 live occurrences). |
| **AST & Parser** | `Compiler/JetFoundation/Source/AST/Views.jet:1217-1244` (**two** statement kinds: `StmtDeferCloseView` / `.DeferClose` and `StmtDeferView` / `.Defer`); `AST/Overlay.jet:549-556`; `Compiler/JetParser/Source/Parser/Statements.jet:2642-2657` (`parser_defer_close_body`), `:3374-3413` (`"Defer"` dispatch). | **Dual representation:** 0-arg `#Defer { close(name) }` parses as `StmtKind.DeferClose`; every other `#Defer` — including `#Defer(.Always) { close(name) }` and `#Defer(scope: .Block) { close(name) }` — parses as `StmtKind.Defer`. |
| **Sema** | `Compiler/JetSema/Source/Sema/Statements/Defer.jet:1-524` (`sema_stmt_check_defer`, E0523, E0524, E0525, E0526, L2512, L2513, Law C capture rules); `Compiler/JetSema/Source/Sema/Statements/Assignments.jet:919-956` (`sema_stmt_check_defer_close`, E0104, E0201, E0905); `Assignments.jet:1018-1085` (E0509, E0512); `Sema/Tree.jet:262` (`TStmt.DeferClose` beside `TStmt.Defer`); `Sema/Ownership/LocalObligations.jet:521-529`; `Sema/Ownership/LastUse.jet:335`; `Sema/Effects/Checks.jet:11363`. | **Two live defects:** (1) `LocalObligations.jet:521-529` tracks `"take"` for `.DeferClose` but treats `.Defer` as a no-op; (2) `Defer.jet:81-100` (`sema_defer_type_unmovable_reason`) uses a **hardcoded 14-name string allowlist** (`"CellGuard"`, ..., `"Guard"`, `"View"`, `"Slice"`, `"StrView"`, `"BytesView"`, `"ListView"`). |
| **Formatter** | `Compiler/JetParser/Source/Formatter/Statements.jet:989-992` (`.DeferClose`), `:1239-1246` (`.Defer`), `:2639` (`Layout{…}` accepts `.DeferClose` but rejects `.Defer`); `Formatter/Formatter.jet:593,788,2602`. | Two separate formatting paths and asymmetric `Layout{…}` membership. |
| **IR** | `Compiler/JetIR/Source/` (`ir_defer_stmt`, `ir_defer_run_body`, `ir_defer_run_entry_as`, `ir_defer_close`, `CoreReach.jet:240,285`). | Separate lowering paths for `TStmt.Defer` and `TStmt.DeferClose`. |
| **Examples, UI, Spec** | `Examples/Memory/{DeferConsume,DeferNoAlloc,DeferOutcomes,ResourceClose,ScopeCloseSafetyNet}.jet`; `Tests/UI/defer_*.{jet,stderr}`; `Docs/Spec/spec.md:2760-2845,3560-3575`. | Thorough spec and UI coverage of the `#Defer` surface. |

### 3.5 Immutable Snapshots (`x.freeze()`)

| Layer | Live location(s) at `7b38e65d166` | State / findings |
|---|---|---|
| **Syntax registry** | `Compiler/JetFoundation/Data/Syntax/CoreSurface.jet:402-408` (`METHOD_FREEZE: "freeze"`); `Compiler/JetFoundation/Source/Registry/SyntaxRegistry.jet:38`. | `KW_FREEZE` and free call `freeze(x)` are **deleted** (0 hits; `Tests/UI/freeze_free_call_is_unknown.{jet,stderr}` confirms ordinary E0107). **Gap:** `Compiler/JetCLI/Source/CLI/SyntaxDictionaryData.jet` has **no entry for `freeze`**. |
| **Sema** | `Compiler/JetSema/Source/Sema/Expressions.jet:873-883` (intercepts `method == METHOD_FREEZE` on value receivers before method lookup); `Sema/Calls/Direct.jet:2529-2572` (`sema_call_check_freeze_expr`, E1114); `Sema/Calls/Checking.jet:2549`; `Sema/Ownership/Checks.jet:9952`. | **Bug:** `Expressions.jet:877-879` checks `args.len() != 0 \|\| type_args.len() != 0` and formats `"got {args.len()}"` — so `x.freeze<Int>()` reports `"takes no arguments, got 0"`. |
| **IR** | Lowers via `TExprKind.Clone{fact: CopyFact.Explicit}` or `TExprKind.MaterializeView` (`Direct.jet:2567`), or elides when already frozen (`:2561-2563`). | Zero dedicated IR opcode; erases cleanly across tiers. |
| **Examples, UI, Spec** | `Examples/Concurrency/FreezeCapture.jet`, `Examples/Types/ClauseSublanguageMarkers.jet:177-186`; `Tests/UI/task_freeze_*.{jet,stderr}`, `Tests/UI/freeze_free_call_is_unknown.{jet,stderr}`; `Tests/Cases/ConcurrencyFreezeTiers/*`; `Docs/Spec/spec.md:5913-5946`. | All migrated from `freeze(x)` to `x.freeze()`. |

### 3.6 Nominal Wrappers (`distinct`, deleting `Distinct<T>`)

| Layer | Live location(s) at `7b38e65d166` | State / findings |
|---|---|---|
| **Syntax registry** | `Compiler/JetFoundation/Data/Syntax/PackageFiles.jet:78,370` (`KW_DISTINCT: "distinct"`, in `JET_KEYWORD_LIST`); `Highlights.jet:111`; `Spellings.jet:241`; `SyntaxRegistry.jet:99`; `Jetpack/Foundation/Source/SyntaxRegistry.jet:7,1170`; `SyntaxDictionaryData.jet:59`. | `distinct` cleanly registered; `Distinct<T>` deleted from parser, formatter, and `FailureLaw.jet` (`Tests/UI/alias_target_names_nothing.{jet,stderr}` confirms ordinary E0119). |
| **Parser** | `Compiler/JetParser/Source/Parser/Declarations/Types.jet:57-62,92,192-255` (`parser_distinct_ahead`, `parser_parse_distinct`, `parser_distinct_range_bound`); `Declarations/ItemHeads.jet:57`; `Parser/Types.jet:363,383-402` (`parser_parse_inline_range`). | Both `Types.jet:61,92` and `ItemHeads.jet:57` now read `KW_DISTINCT`. **Duplicate copy remains:** `Declarations/Types.jet:211-221` still keeps a fallback `TOKEN_LPAREN` range branch duplicating `parser_parse_inline_range`, and `parser_distinct_range_bound` (`:236-255`) still calls `parser_add_error` (reusing E0003). |
| **Sema** | `Sema/Registration/Checked.jet:3350-3355` (`TTypeDefKind.Distinct`); `Sema/Registration/Derives.jet:4434-5939` (`sema_derive_check_distinct_forwards`, `sema_derive_distinct_forward_source`). | **Stale comment:** `Checked.jet:3358` still reads `// A target that names nothing (Meters: Distinct<Int>)`. |
| **IR** | `Compiler/JetIR/Source/BuildDistinct.jet:9-46` (`ir_distinct_convert`, `ir_distinct_in_range`); `BuildRuntimeMeta.jet:31,61,103,161`; `BuildPools.jet:396`. | Transparent layout; range checks route through `jet_inline_range_from_int`. |
| **Formatter, Examples, Spec** | `Formatter/Items.jet:1464-1468` (writes `: distinct `); `Examples/Types/{DistinctTypes,DistinctForwarding,RangeTypes,ClauseSublanguageMarkers}.jet`; `Docs/Spec/spec.md:142,151,528,942,1446-1453,1831,2011`. | Clean single spelling. |

---

## 4. Adversarial Critique (Every Claim Attacked)

### Attack 1 — "Declaration-position DSL heads compose uniformly with no pair-specific special case" (FAILS on live `dev`)

- **Live reality:** `Compiler/JetDriver/Source/Driver/Pipeline.jet:7499-7528` runs three separate, fixed-order pre-compilation passes:
  1. `jet_driver_comptime_expansions` (`ExpandItems` bindings, once);
  2. `jet_driver_states_round` (`States{…}` members, once, inspecting written items plus `ExpandItems` results);
  3. `jet_driver_root_loop_waits` + `LoopProbe` (root `#loop` items, followed by a fresh `jet_driver_load_reach` at `:7521` that does **not** re-run `ExpandItems` or `StatesRound`).
- **Pair-specific special case:** `Compiler/JetSema/Source/Sema/Registration/StatesMembers.jet:60-74` (`sema_states_generated_round_members`) explicitly checks `type_name == SEMA_EXPAND_ITEMS_PACK_TYPE`, filters by the raw substring `!source.contains("States")`, and re-lexes and re-parses the generated source a **second** time (it is parsed again during `sema_expand_items_apply` in `Registration/ExpandItems.jet`).
- **Broken compositions:**
  - An `ExpandItems` provider that emits another `ExpandItems` binding never expands the inner binding.
  - A root `#loop` that generates a struct with a `States{…}` member or an `ExpandItems` binding never expands it.
  - A `States{…}` member inside a `#NoPrelude` module is still evaluated against Prelude's `States` in `StatesRound.jet:152` (`no_prelude: false`), decoupling evaluation from the declaring module's scope.
- **Unmeasured cost:** Every program using `States{…}` runs an extra `ComptimeBatch` pass (`StatesRound.jet:91`). No cold `jet check` `jet perf` measurement has been recorded yet.
- **Resolution:** Criteria **G1** (true bounded fixpoint loop over declaration-position heads with single parse and a registered no-progress diagnostic, matching `rustc`'s `fully_expand_fragment`) and **G11** (record cold `jet check` `jet perf` before/after on two programs).

### Attack 2 — "`States` is one declaration across writing (`States{…}`) and reading (`T.$states`)" (FAILS on live `dev`)

- **Live reality:** There are still **two** separate declarations in the Prelude/Core surface:
  1. `Compiler/Prelude/Facts.jet:262`: `TypeStates: struct { impl Fact { name: "States", ... } }`;
  2. `Core/States/States.jet:61`: `States: struct { shape: StatesShape, impl DSL { ... } }`.
- Furthermore, `T.$states` / `T.reflect().states` (`FactReads.jet:753,1671`) returns `[StateInfo]` (from `Comptime/Reflection.jet`), while `States{…}` in value position yields `States{shape: StatesShape}` — and `StateInfo`/`TransitionInfo` omit `groups` (`Docs/Spec/spec.md:2126`).
- **Resolution:** Ballot **B3** (unify `TypeStates` into Core's `States` and decide whether `T.$states` projects `StateInfo` intentionally or exposes `StatesShape` including `groups`).

### Attack 3 — "`States{…}` works uniformly for every named struct and enum" (FAILS on generics and JetDoc enums)

- **Generic owners:** `Docs/Spec/spec.md:2112-2117` explicitly documents a broken half-feature: a generic `Shelf: struct<T> { States{ Empty -> Stocked } }` parses and reflects, yet `Shelf.Empty` fails E0104 and `Shelf<Int>.Empty` **does not parse**. A user can declare states on a generic type and never write a single transition method signature!
- **JetDoc asymmetry:** `Compiler/JetCLI/Source/CLI/Docs.jet:401-403` appends `{ States{ … } }` to struct signatures, while the `.Enum` arm right below (`:415-420`) ignores `definition.state` completely.
- **Unclosed body diagnostic:** `Parser/Declarations/States.jet:106` reports unclosed `States{` through `parser_add_error` (E0003, statement parse error) instead of E3632 or a dedicated delimiter code (I4 violation).
- **Resolution:** Ballot **B2** (support `Owner<Args>.State` type syntax vs. refuse `States{…}` on generic owners with a registered diagnostic) and Criterion **G6** (emit enum `States{…}` in JetDoc and fix unclosed `States{` diagnostic code).

### Attack 4 — "`jet fmt` formats DSL bodies through the `DSL.format` hook" (FALSE on live `dev`)

- **Live reality:** `Core/States/States.jet:96` implements `States.format` with doctests, yet `rg` across `Compiler/JetParser/`, `Compiler/JetCLI/`, and `Compiler/JetDriver/` finds **zero** calls to `DSL.format` or `States.format`. `Compiler/JetParser/Source/Formatter/Items.jet:2167-2173` (`jfmt_fmt_state_section`) prints `state.raw` verbatim. Meanwhile `Core/Tasks/Protocol.jet` and `Core/Encoding/Migration.jet` implement no `format` method at all.
- **Why it matters:** Dead trait methods in Core lie to users and authors about what `jet fmt` guarantees.
- **Resolution:** Ballot **B5** (either wire `DSL.format` into `jet fmt` for `States`, `Protocol`, and `Migration`, or declare raw-body preservation canonical for DSLs and remove unused `format` promises).

### Attack 5 — "`#Defer` is one cleanup mechanism" (FAILS internally: `DeferClose` is a live I8 dual)

- **Live reality:** `Compiler/JetParser/Source/Parser/Statements.jet:3408-3412` branches syntactically on `args.len() == 0 && parser_defer_close_body(...)`:
  - `#Defer { close(f) }` → `StmtKind.DeferClose` → `Sema/Statements/Assignments.jet:919` (`sema_stmt_check_defer_close`) → `TStmt.DeferClose` → `ir_defer_close`.
  - `#Defer(.Always) { close(f) }` or `#Defer(scope: .Block) { close(f) }` → `StmtKind.Defer` → `Sema/Statements/Defer.jet:148` (`sema_stmt_check_defer`) → `TStmt.Defer` → `ir_defer_stmt`.
- **Observable semantic divergences:**
  1. `Compiler/JetSema/Source/Sema/Ownership/LocalObligations.jet:521-529` records a `"take"` obligation for `.DeferClose` (`:526`) and **does nothing** for `.Defer` (`:529`).
  2. `Compiler/JetParser/Source/Formatter/Statements.jet:2639` permits `.DeferClose` inside `Layout{…}` blocks and rejects `.Defer`.
  3. `Assignments.jet:924-952` applies custom `Close` trait checks and `sema_ownership_defer_moves`, whereas `Defer.jet` applies Law C hand-over rules and general body checking.
- Two spellings that `Docs/Spec/spec.md:2766` declares equivalent (`#Defer { close(f) }` ≡ `#Defer(.Always, scope: .Block) { close(f) }`) travel through completely separate AST, TAST, Sema, Formatter, and IR code paths.
- **Resolution:** Criterion **G2** (#7063): collapse `StmtKind.DeferClose` and `TStmt.DeferClose` into `Defer` (keeping any `close(x)` single-use obligation recognition in sema over canonical `Defer` bodies regardless of whether default `.Always` / `.Block` arguments were spelled explicitly).

### Attack 6 — "`#Defer` Law C capture safety uses semantic facts, never type names" (FAILS on live `dev`)

- **Live reality:** `Compiler/JetSema/Source/Sema/Statements/Defer.jet:81-100` (`sema_defer_type_unmovable_reason`) matches bare or suffix type names against two hardcoded string lists:
  - `{"CellGuard", "SharedGuard", "ReadGuard", "EditGuard", "WriteGuard", "MutexGuard", "RwLockReadGuard", "RwLockWriteGuard", "Guard"}`
  - `{"View", "Slice", "StrView", "BytesView", "ListView"}`
- **Failure modes:**
  - **False positive:** Any ordinary owned user struct named `Guard` (e.g., a game entity), `View`, or `Slice` is falsely rejected with E0524 when captured by an outer-scope `#Defer`.
  - **False negative:** Any non-escaping lock guard or borrowed view wrapper under another name (e.g., `TransactionHandle`, `RowCursor`) bypasses the name check unless tracked separately in `state.views`.
- **Resolution:** Criterion **G3** (#7063): delete the 14-name string allowlist in `Defer.jet:87-92` and drive E0524 solely from ownership/view provenance (`state.views`, view-bearing type facts) and a semantic non-escaping/guard type fact or marker.

### Attack 7 — "`Protocol{…}` provides real session-typed concurrency" (PARTIALLY FALSE on live `dev`)

- **Live reality in `Core/Tasks/Protocol.jet:181-208`:**
  1. `Link` holds `sent: Shared<[Wire]>`, an **append-only list** that grows monotonically for the life of the link and never dequeues delivered messages.
  2. `recv_<Msg>` (`:207`) takes a `guard_read()` snapshot and immediately returns `Err("no `<Msg>` message has been sent yet")` if `_protocol_sent.value.len() <= index`. Across two concurrent tasks (client task and server task), `recv_<Msg>` races with the peer's send instead of waiting on a channel! Every example (`Examples/Concurrency/Protocol.jet:17-27`, `Examples/Types/ClauseSublanguageMarkers.jet:114-124`) avoids the race only by running both client and server sequentially on one thread.
  3. Send methods (`:199`) emit `{field.name}: {field.name}.copy()` unconditionally, which fails to compile for any `#!Copy` or `#Linear` message payload — violating ownership transfer across session steps.
  4. **Spec omission:** `Protocol{…}` has **zero** entries in `Docs/Spec/spec.md` and `Docs/Spec/Reference/syntax-surface.jet`.
- **Resolution:** Ballot **B4** (decide whether `Protocol{…}` `Link` should back `send`/`recv_*` with real channels and move-on-send semantics for concurrent tasks, or be scoped explicitly as an in-memory synchronous transcript) and Criterion **G8** (#7066: document `Protocol{…}` in `Docs/Spec/spec.md` and `Docs/Spec/Reference/syntax-surface.jet`).

### Attack 8 — "`Migration{…}` moved schema migrations cleanly into Core with span-exact diagnostics" (PARTIALLY FALSE on live `dev`)

- **Live reality:**
  1. `Compiler/JetSema/Source/Sema/Migrations.jet:55-98` still couples sema to Core by matching the string type name `"SchemaMigrationPlan"`, the synthetic prefix `"__jet_expand_data_"`, and string verb literals (`"rename"`, `"add"`, `"remove"`, `"change"`), and re-parses `from_type`/`to_type` text via `parse_type_text`. That coupling is functional, but fragile: renaming a field of `SchemaMigrationPlan` in Core silently breaks E0910 checking (`sema_migration_ct_text` returns `""` on missing fields!).
  2. `Compiler/JetSema/Source/Sema/SchemaMigration.jet:82` sets `span: definition.published_schema_span.copy() ?? definition.name_span` and passes that struct-level span to **every** E0910 step diagnostic (`:100, 103, 111, 116, 122, 128, 136, 139`). Even when a user writes a wrong `remove`, `add`, or `change` step inside `Migration{…}`, the error underlines the struct's `#Codable(published)` marker instead of the bad migration step, because `SchemaMigrationStep` (`Core/Encoding/Migration.jet:31-42`) and `SemaMigrationStep` (`Sema/Migrations.jet:26-33`) carry no step span.
- **Resolution:** Criterion **G7** (#7066): carry step spans in `SchemaMigrationStep` → `SemaMigrationStep` (mapped via the binding's raw span) so E0910 step mismatches underline the exact step in `Migration{…}` with a secondary label on the published record, and add a compiler guard asserting the `SchemaMigrationPlan` field contract between `Core/Encoding/Migration.jet` and `Sema/Migrations.jet`.

### Attack 9 — "`x.freeze()` is complete and consistent with `.copy()` and `.move()`" (TWO MINOR DEFECTS)

- **Wrong E0104 count on type arguments:** `Compiler/JetSema/Source/Sema/Expressions.jet:877-879` checks `args.len() != 0 || type_args.len() != 0` and reports ``"`.freeze()` takes no arguments, got {args.len()}"``. Calling `x.freeze<Int>()` reports `"takes no arguments, got 0"`.
- **Missing syntax-dictionary row:** `Compiler/JetCLI/Source/CLI/SyntaxDictionaryData.jet` has no entry for `freeze` (`METHOD_FREEZE`), so `jet syntax explain freeze` fails to document the canonical snapshot spelling.
- **Resolution:** Criterion **G5** (#7003): distinguish type arguments from value arguments in `Expressions.jet:877-881` (with a UI snapshot) and register `METHOD_FREEZE` in `SyntaxDictionaryData.jet`.

### Attack 10 — "`distinct` has one range parser and zero `Distinct<T>` remnants" (TWO LEFTOVERS)

- **Duplicate range-bound parser:** `Compiler/JetParser/Source/Parser/Declarations/Types.jet:211-255` still contains a fallback `if range_value == None && parser_current_kind(^state) == TOKEN_LPAREN` branch and `parser_distinct_range_bound` alongside `Compiler/JetParser/Source/Parser/Types.jet:383-402` (`parser_parse_inline_range`). For valid `distinct Int(0..100)` inputs, `parser_parse_inline_range` already handles the range; the duplicate branch runs only on malformed bounds and reports through `parser_add_error` (reusing E0003, an I4 defect).
- **Stale comment:** `Compiler/JetSema/Source/Sema/Registration/Checked.jet:3358` still cites `Meters: Distinct<Int>`.
- **Resolution:** Criterion **G4** (#7003): unify `distinct` range parsing into one path with a registered diagnostic (no E0003 reuse) and update the stale comment at `Checked.jet:3358`.

### Attack 11 — "All retired P1 words left the editors and #7003 criteria match the live design" (TWO LEFTOVERS)

- **Editor leftover:** `Tools/Editors/TreeSitter/grammar.js:418` and regenerated `Tools/Editors/TreeSitter/src/grammar.json:2107` STILL include `"via"` in the keyword list even though `migration` and its 5 verbs were unreserved on #7066.
- **Card criterion drift:** #7003's criteria still quote P1's original `#States`, `#Protocol`, `#Migration`, `#Defer`, `Distinct<T>`, and "13 words" text, which conflicts with the settled four-shape design and cross-card ownership (#7063, #7064, #7065, #7066).
- **Resolution:** Criterion **G9** (#7066: drop `"via"` from TreeSitter `grammar.js` and regenerate `src/grammar.json`) and Ballot **B1** (amend #7003 criteria to match the settled design and ownership).

---

## 5. Binding Cutover and Copy-Deletion List

Keyed to symbols, files, and registry rows at `7b38e65d166`. Every item below is binding for closure of its owning card.

### 5.1 Delete (copies and leftovers still live on `dev`)

1. **Driver two-pass `ExpandItems` → `StatesRound` special case (#7003):**
   - `sema_states_generated_round_members` string prefilter (`!source.contains("States")`) and duplicate re-lex/re-parse in `Compiler/JetSema/Source/Sema/Registration/StatesMembers.jet:60-74` (subsumed by the unified fixpoint loop).
   - Hardcoded post-expansion `StatesRound` call order in `Compiler/JetDriver/Source/Driver/Pipeline.jet:7499-7528` (replaced by one fixpoint expansion loop covering `ExpandItems`, `States{…}`, and `#loop`).
2. **`TypeStates` duplicate declaration (#7003, pending B3):**
   - `TypeStates` in `Compiler/Prelude/Facts.jet:262-269` (folded into Core's `States` declaration once B3 ratifies unification).
3. **`DeferClose` second statement representation (#7063):**
   - `StmtDeferCloseView` / `StmtKind.DeferClose` (`Compiler/JetFoundation/Source/AST/Views.jet:1217-1227`, `AST/Overlay.jet:549-552`, `Facts/Body.jet:1039`, `SyntaxCodec.jet`);
   - `parser_defer_close_body` / `parser_defer_close_call` AST-splitting branch (`Compiler/JetParser/Source/Parser/Statements.jet:2642-2657,3408-3410`);
   - `TStmt.DeferClose` (`Compiler/JetSema/Source/Sema/Tree.jet:262,797`), `sema_stmt_check_defer_close` (`Sema/Statements/Assignments.jet:919-956`), and separate `.DeferClose` arms in `LocalObligations.jet:521`, `LastUse.jet:335`, `SemanticIndex.jet`, `UnsafeObligations.jet`, `UnicodeConfusables.jet`, `CoreDemand.jet`, `Formatter/Statements.jet:989,2639`, `Formatter/Formatter.jet:593,788,2602`, `JetIR/Source/CoreReach.jet:285`, and `ir_defer_close`.
4. **`#Defer` hardcoded type-name string allowlist (#7063):**
   - Both string-name lists (`"CellGuard"... "Guard"`, `"View"... "ListView"`) and `sema_defer_type_named` in `Compiler/JetSema/Source/Sema/Statements/Defer.jet:87-92,110-115`.
5. **`distinct` duplicate range parser branch and stale comment (#7003):**
   - Duplicate `TOKEN_LPAREN` fallback branch (`Compiler/JetParser/Source/Parser/Declarations/Types.jet:211-221`) and E0003-emitting `parser_distinct_range_bound` (`:236-255`), unified with `Parser/Types.jet:383-402`;
   - Stale `Meters: Distinct<Int>` comment in `Compiler/JetSema/Source/Sema/Registration/Checked.jet:3358`.
6. **TreeSitter `"via"` keyword leftover (#7066):**
   - `"via"` in `Tools/Editors/TreeSitter/grammar.js:418` and regenerated `Tools/Editors/TreeSitter/src/grammar.json:2107`.
7. **Dead `States.format` or verbatim bypass (#7003, pending B5):**
   - Either delete the verbatim `jfmt_write(^f, state.raw)` bypass in `Compiler/JetParser/Source/Formatter/Items.jet:2167-2173` in favor of invoking `DSL.format`, or delete the unused `format` method promise per B5.

### 5.2 Add / Fix (in the same cutover batches)

1. **Unified declaration-position fixpoint expansion loop (#7003):** single loop in `Compiler/JetDriver/Source/Driver/Pipeline.jet` expanding `ExpandItems`, `States{…}`, and root `#loop` heads until quiescence, parsing each generated unit once, respecting declaring-module `#NoPrelude` / `States` resolution, and reporting a registered no-progress diagnostic on cycle/stall.
2. **Unclosed `States{` diagnostic code & JetDoc enum parity (#7003):** report unclosed `States{` in `Parser/Declarations/States.jet:106` under a registered code (not E0003); emit `States{ … }` for enums in `Compiler/JetCLI/Source/CLI/Docs.jet:415-420`.
3. **Canonical `#Defer` close-obligation & `Layout` handling (#7063):** detect single-statement `close(resource)` inside canonical `StmtKind.Defer` (for both `#Defer { close(f) }` and explicit `#Defer(.Always, scope: .Block) { close(f) }`) so `LocalObligations`, `Close` checking, and IR lowering share one path; replace `Defer.jet`'s 14-name string allowlist with semantic view/guard fact checks.
4. **`x.freeze()` type-arg E0104 fix & syntax dictionary entry (#7003):** fix `Compiler/JetSema/Source/Sema/Expressions.jet:877-881` so `x.freeze<T>()` reports unexpected type arguments rather than `"got 0"`, and add `METHOD_FREEZE` to `Compiler/JetCLI/Source/CLI/SyntaxDictionaryData.jet`.
5. **Migration step spans & contract guard (#7066):** carry `step_span` in `Core/Encoding/Migration.jet` (`SchemaMigrationStep`) and `Compiler/JetSema/Source/Sema/Migrations.jet` (`SemaMigrationStep`); emit E0910 step diagnostics on the offending step span in `SchemaMigration.jet` with a secondary label on `#Codable(published)`; add a guard verifying the `SchemaMigrationPlan` field contract.
6. **`Protocol{…}` spec & surface documentation (#7066):** add a `Protocol{…}` section to `Docs/Spec/spec.md` and an example block to `Docs/Spec/Reference/syntax-surface.jet`, plus any transport/ownership changes ratified under B4.
7. **Generic typestate owners (#7003, pending B2):** either parse and typecheck `Owner<Args>.State` across `Parser/Types.jet`, `StateTypes.jet`, `StateFacts.jet`, and `Typestate.jet`, or refuse `States{…}` on generic owners with a registered diagnostic and update `Docs/Spec/spec.md:2112-2117`.

### 5.3 Already Deleted and Verified Absent at `7b38e65d166` (No Further Action)

- Keywords removed from `JET_KEYWORD_LIST` (`PackageFiles.jet:348-395`) and `Compiler/JetFoundation/Data/Syntax/`: `state`, `protocol`, `client`, `server`, `migration`, `rename`, `add`, `remove`, `change`, `via`, `defer`, `freeze`, `yield`, `it`.
- Retired markers deleted from `Compiler/Prelude/Markers.jet` and `MarkerNames.jet`: `#States`, `#Protocol`, `#Migration`, `#Close`.
- Retired syntax/diagnostics deleted: top-level `state Owner { … }` and E0157; `-[via f]>` and E0748; `Distinct<T>` parser/formatter/`FailureLaw.jet` branches; free-call `freeze(x)`; `scope.guard`, `on_commit`, `on_rollback`, `Rollback`; `YieldOutsideStream` (now `EmitOutsideStream`, E0805); formatter `.Yield` branch.

### 5.4 Verification Proofs (Targeted Close Gate on Batch Compiler)

- `jet test Tests --filter Typestate` + new UI snapshots for fixpoint stall, unclosed `States{`, generic owner outcome (B2), and JetDoc enum `States{…}`.
- `jet test Tests --filter Defer` + new UI snapshots proving `#Defer { close(f) }` and `#Defer(.Always, scope: .Block) { close(f) }` have identical obligation/close semantics, and proving a user struct named `Guard` is accepted in outer-scope `#Defer`.
- `jet test Tests --filter Freeze` + new UI snapshot for `x.freeze<Int>()` and `jet syntax explain freeze`.
- `jet test Tests --filter Distinct` + UI snapshot for malformed `distinct` range bounds under a non-E0003 code.
- `jet test Tests --filter Migration` and `jet test Tests --filter Protocol` + UI snapshot proving E0910 underlines the offending `Migration{…}` step.
- Repo-wide `jet check --keep-going` and `jet test Compiler --profile guards` (including `Tests/Guards/grammar.jet` over all examples after TreeSitter regeneration).
- Cold `jet check` `jet perf` measurement on `Examples/Types/TypeState.jet` and `Examples/Apps/Programs/FiniteState.jet` (recorded, not gated).

---

## 6. Open Gaps Mapped to Ballots and Criteria

### 6.1 Owner Ballots (Require Ratification)

| Ballot | Question & options | Recommendation |
|---|---|---|
| **B1** | **Amend #7003 criteria to the settled four-shape P1 design and live cross-card ownership.** Update c2–c5, c7–c8, c10–c12 to reflect `States{…}` (#7003), `Protocol{…}`/`Migration{…}` (#7066), `#Defer` (#7063), `#Task`/`#Foreign` (#7064), `it` (#7065, closed), `x.freeze()` (#7003), and kept `distinct` (#7003). | Ratify the amended criteria so card closure matches live architecture honestly. |
| **B2** | **Generic typestate owners (`Shelf<T>` with `States{…}`).** Option A: support `Shelf<Int>.Empty` in type syntax and typestate checking. Option B: refuse `States{…}` on generic structs/enums with a registered diagnostic until generic state types exist. | Option A if parser/sema cost is bounded; otherwise Option B so `spec.md` does not ship a half-built declaration that can never be typed. |
| **B3** | **Single declaration for `States` and `T.$states` reflection shape.** Option A: fold `Compiler/Prelude/Facts.jet:262` (`TypeStates`) into `Core/States/States.jet` (`States`) and decide whether `T.$states` exposes `StatesShape` (including `groups`) or keeps `StateInfo` as a documented projection. Option B: keep `TypeStates` separate and document the split. | Option A (one declaration named `States`; keep `StateInfo` projection only if `terminal`/`reachable` computed facts justify it, and add `groups`). |
| **B4** | **`Protocol{…}` transport and payload ownership (`Core/Tasks/Protocol.jet`).** Option A: back `Link` with real channels (blocking `recv_*`) and move-on-send (`^^`) so multi-task protocols and `#!Copy`/`#Linear` payloads work safely. Option B: keep `Shared<[Wire]>` synchronous log and explicitly scope `Protocol` in the spec as single-threaded/in-order testing transport. | Option A — session types exist for concurrent two-party communication without races or hidden copies. |
| **B5** | **`DSL.format` contract in `jet fmt`.** Option A: wire `DSL.format` into `jet fmt` for `States{…}`, `Protocol{…}`, and `Migration{…}` (implementing `format` on `Protocol` and `Migration`). Option B: keep raw-body preservation canonical in `jet fmt` and remove dead `format` promises. | Option A for `States`, `Protocol`, and `Migration`, fulfilling the `DSL` trait's `format` hook across Core DSLs. |

### 6.2 Implementation Criteria (Within Approved Scope)

| ID | Owning card | Gap & deterministic proof |
|---|---|---|
| **G1** | #7003 | Replace the hardcoded `ExpandItems` → `StatesRound` → `LoopProbe` pass order (`Pipeline.jet:7499-7528`, `StatesMembers.jet:60-74`) with one bounded fixpoint loop parsing each generated unit once and reporting a registered no-progress diagnostic on cycle/stall. Proof: test where `ExpandItems` emits `States{…}`, `#loop` emits `States{…}`, nested `ExpandItems` expands, and a cyclic expansion hits the no-progress UI snapshot. |
| **G2** | #7063 | Delete `StmtKind.DeferClose` and `TStmt.DeferClose` (`Statements.jet:3408`, `Assignments.jet:919`, `LocalObligations.jet:521`, `Formatter/Statements.jet:989,2639`, `ir_defer_close`) and handle single-statement `close(resource)` uniformly through `Defer`. Proof: UI and run tests proving `#Defer { close(f) }` and `#Defer(.Always, scope: .Block) { close(f) }` produce identical obligations, diagnostics, and runtime behavior. |
| **G3** | #7063 | Replace the 14-name string allowlist in `Sema/Statements/Defer.jet:87-95` with semantic view/guard provenance facts. Proof: UI/run test accepting an ordinary user struct named `Guard` in `#Defer(scope: .Fn)` and rejecting a genuine non-escaping guard/view regardless of its name. |
| **G4** | #7003 | Unify `distinct` range parsing (`Parser/Declarations/Types.jet:211-255` with `Parser/Types.jet:383-402`) under a registered diagnostic (no E0003 reuse) and remove the stale `Distinct<Int>` comment at `Checked.jet:3358`. Proof: UI snapshot for malformed `distinct` range bounds + code review. |
| **G5** | #7003 | Fix `Sema/Expressions.jet:877-881` so `x.freeze<T>()` reports unexpected type arguments instead of `"got 0"`, and add `METHOD_FREEZE` to `Compiler/JetCLI/Source/CLI/SyntaxDictionaryData.jet`. Proof: UI snapshot for `x.freeze<Int>()` and `jet syntax explain freeze` case. |
| **G6** | #7003 | Emit `States{ … }` for enum owners in `Compiler/JetCLI/Source/CLI/Docs.jet:415-420`, and report unclosed `States{` (`Parser/Declarations/States.jet:106`) with a registered code instead of E0003. Proof: JetDoc enum typestate case + UI snapshot for unclosed `States{`. |
| **G7** | #7066 | Carry step spans from `Core/Encoding/Migration.jet` (`SchemaMigrationStep`) into `Sema/Migrations.jet` (`SemaMigrationStep`) and emit E0910 step diagnostics on the offending step span in `SchemaMigration.jet` (with secondary label on `#Codable(published)`), plus a guard locking the `SchemaMigrationPlan` field contract. Proof: E0910 UI snapshots + guard test. |
| **G8** | #7066 | Document `Protocol{…}` (`core.tasks.protocol`) in `Docs/Spec/spec.md` and `Docs/Spec/Reference/syntax-surface.jet`. Proof: spec/reference review + `syntax-surface.jet` check. |
| **G9** | #7066 | Remove `"via"` from `Tools/Editors/TreeSitter/grammar.js:418` and regenerate `Tools/Editors/TreeSitter/src/grammar.json`. Proof: `git grep '"via"' Tools/Editors/TreeSitter/` = 0 hits + `Tests/Guards/grammar.jet` green. |
| **G10** | #7003 | Resolve `States{…}` evaluation against `#NoPrelude` modules cleanly (`StatesRound.jet:152` must not silently inject Prelude `States` when the declaring module opted out). Proof: UI snapshot of `States{…}` in a `#NoPrelude` module without `use core.states.[States]`. |
| **G11** | #7003 | Record cold `jet check` `jet perf` timings before and after the fixpoint expansion change on `Examples/Types/TypeState.jet` and `Examples/Apps/Programs/FiniteState.jet` (recorded, not gated). |

---

## 7. Audit Boundaries

- **Read-only inspection:** No compiler binary was rebuilt, no feature/UI test suite was executed, and no compile-time or runtime measurements were taken.
- **Guard verification:**
  - documentation policy checked via `Tools/Agent/AgentDocFlags.jet --policy-only`;
  - personal-info hygiene checked via `Tools/Agent/LaneCheck.jet --personal-info`.
- **Tower untouched:** All ballots (B1–B5) and criteria (G1–G11) above are recorded as audit proposals for the orchestrator and owner to file in Tower.
