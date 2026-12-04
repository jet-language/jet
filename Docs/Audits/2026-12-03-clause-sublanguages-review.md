# Design review: clause sublanguages (P1) — `States{…}` as a Core DSL, `distinct`, `freeze`, `yield`→`Emit`, `it` (#7003)

- **Date:** 2026-12-03
- **Card:** #7003, criterion 1 (proposal item P1, `Docs/Proposals/2026-11-24-greenfield-language.md`)
- **Base:** `dev` at `10ac39395cf` ("Text traits: collapse to Display/Debug/Encode/Decode and fold Describe into error Display/Debug", 2026-12-03). Every `file:line` below was read from that tree. Its uncommitted changes (`Sema/Statements/Bindings.jet`, `Sema/Statements/Views.jet`, `Tests/UI/mapped_file_view_escape.jet`) touch no file cited here. Line numbers drift; the binding cutover list (§9) is keyed to symbols, constants and registry names, and its line numbers are locators only.
- **Settled inputs:**
  - Owner rulings logged on #7003 on 2026-12-03:
    1. Higher-numbered cards supersede older ones: #7063 owns `#Defer`, #7064 owns `#Task`/FFI, #7066 owns the Migration/Protocol DSLs.
    2. "States becomes a Core DSL (`States{...}`, no space) backed by Sema's typestate checker (retiring `state { ... }` parser syntax and `#States({...})`)".
    3. "Keep `distinct T` / `distinct Int(0..100)` and drop `Distinct<T>`".
  - Earlier decisions that still bind:
    - D-STATE-HOME1=A: the state list lives inside the owning type.
    - D-MACHINE1=A: one state list for structs and enums; on an enum, its states are its cases.
    - D-YIELD-EMIT1=A (ratified 2026-11-26): `yield` retires; `Emit<T>` is an ordinary generic `#Effect` trait that `-> Stream<T>` functions handle automatically.
    - D-TABLE-IT1=A (ratified 2026-11-25): `it` leaves the reserved words and becomes an ordinary name.
    - #7066's D-PROTOCOL-HOME1=C (`payment: Protocol{ client -> server: … }`) and D-MIGRATION-SHAPE1=C.
    - #7046 (done): the unified `DSL` trait.
    - #7077 c2 (verified): seam S2, `ExpandItems`.
- **Supersedes:** the 2026-11-26 #7003 review (`Docs/Audits/2026-11-26-clause-sublanguages-and-emit-review.md`), added in `b2e05c95e47` and deleted as overtaken by events in `e72c67bac93`. Its peer table is reused where still accurate. Its `#States`/`#Protocol`/`Distinct<T>` targets are void under the rulings above.
- **Scope.** The whole of P1 as #7003 still owns it after ruling 1:
  - typestate (`state {…}` and `#States(…)` → `States{…}`);
  - `distinct` / `Distinct<T>`;
  - `freeze` (c4's second clause);
  - `yield` → `Emit` (c9), `it` (c10, c11) and the E0805/`task` text fixes (c12).
  - Owned and reviewed elsewhere by ruling 1, and touched here only where they couple: `#Defer` (#7063), `#Task`/`#Foreign` (#7064, c7/c8), `Protocol{}`/`Migration{}` and the `#Protocol` marker (#7066, c3 and c2's protocol half), `#Check` (#7006).
- **Method:**
  - Read-only. No compiler was built, no suite was run and nothing was timed, so every cost statement below is structural and marked unmeasured.
  - Repository counts come from `git grep` over the base tree, with each pattern stated.

## Verdict

**PASS with conditions, for all of P1 that #7003 owns.** The build may start once two things hold:

1. Ballot **B2** (§10) re-words criteria c2–c5 and c10–c12 to match the 2026-12-03 rulings and the live tree, and names one owner for `it`. Workers may not re-word criteria themselves.
2. The criterion rows in §11.1 are on #7003.

**Design.** The owner's ruling 2 is the design and is not re-balloted:

- `States{…}` is a real Core DSL. A Core `States` type implements `DSL`. Its parse reads the body, and its shape lowers to the existing `StateDecl`. Sema's typestate checker stays unchanged.
- The compiler's native state-list grammar is deleted.
- Declaration-position DSL heads expand before registration under one fixpoint law, which composes with `ExpandItems` and #7066's `Protocol{…}` with no pair-specific special case (§4, §5 attack 3).

**Findings that change the card's claims.**

- `yield`→`Emit` (c9) was built in `1810cee716f` (2026-11-26), before c1 was met.
- `it` (c10, c11) is already gone from the parser, sema and the registry.
- c12's E0805 text is already corrected.
- §8 lists what remains of each.

**Process defect.**

- Commit `644231e9202` ("additive #Defer, x.freeze(), Distinct<T>, #States, #Protocol, and #Foreign (#7003 Wave B1a)", 2026-11-26) and commit `1810cee716f` both built before criterion 1 was met. That violates the "design review before build" rule.
- `644231e9202`'s `#States` and `Distinct<T>` code is still live on `dev`; §9 deletes it. Its `#Protocol` code is handed to #7066 (§6).

---

## 1. Ownership after the 2026-12-03 rulings

Each row names exactly one owner.

| #7003 row | Current text (abridged) | Owner after the rulings | Consequence |
|---|---|---|---|
| c2 | `state {A -> B}` → `#States({…})`; `protocol {…}` → `#Protocol([…])` | States half: **#7003**, retargeted to `States{…}`. Protocol half, including deleting the `#Protocol` marker copy: **#7066**. | The text contradicts ruling 2 and D-PROTOCOL-HOME1=C. Needs B2. |
| c3 | `migration {…}` → `#Migration(from:, steps:)` | **#7066** (`Migration<T>{…}`, D-MIGRATION-SHAPE1=C) | Move the row via B2. |
| c4 | `#Defer`; `x.freeze()`; `distinct T` → `Distinct<T>` + `#Check` | `#Defer` → **#7063**. `freeze` → **#7003** (§8.1). `distinct` is **kept** (ruling 3). `#Check` → **#7006**. | The text contradicts ruling 3. Needs B2. |
| c5 | "the 13 words leave `JET_KEYWORD_LIST`" | `state` and `freeze` leave on **#7003**. `distinct` stays. `protocol client server migration rename add remove change via` leave with **#7066** c2. `defer` leaves with **#7063**. | "13" is false under ruling 3. Needs B2. |
| c6 | example, spec, reference, editor grammars | **#7003**, for its own parts | §9.5–§9.7 |
| c7, c8 | D-FOREIGN-MARKER1=A, D-TASKS-SPAWN1=A | **#7064** (ruling 1) | Move the rows via B2. |
| c9 | D-YIELD-EMIT1=A | **#7003** | Built. The leftovers are in §8.2. |
| c10, c11 | `it` | One owner needed: #7003 c10/c11 or #7065 c3 ("drop it (keep <> in if tables & pipes)"). By ruling 1 the higher-numbered card, **#7065**, supersedes. | B2 confirms. The leftovers are in §8.3. |
| c12 | E0805 text; `task` comments | **#7003** | Mostly done. Card cites are stale (§8.2). |

What the higher-numbered cards change for this review:

1. **#7066's review §1.1 is partly superseded.** It says `state` (`KW_STATE_DECL`) "is the surviving mechanism and must stay" (`Docs/Audits/2026-11-27-dsl-library-ffi-extraction-review.md:69-70`).
   - Ruling 2 replaces the **spelling and the parser**.
   - The **fact and checker** that review relied on (`StateDecl` → state types → typestate checks) survive.
   - The same review counts `State`, the "+State" in #7066 c2, as "1 retired-marker teaching name" (`:67-68`). That word is not `state`. So #7066 c2 does not overlap with #7003's removal of `state`.
2. **`ExpandItems` now exists.**
   - #7066's review predates any item-generating seam. `Registration/ExpandItems.jet` was added in `51a1d70db52` (2026-12-03; #7077 c2, seam S2).
   - Its pieces: the trait at `Core/Prelude/Prelude.jet:775-783` with `ExpandItemsResult` at `:767-773`, and `Compiler/JetSema/Source/Sema/Registration/ExpandItems.jet`.
   - It is the obvious vehicle for `Protocol{…}`, which is why the fixpoint law (§4.2 law 8) matters.

---

## 2. Where each fact lives today (single-source inventory)

### 2.1 Typestate: three live spellings of one fact (I8 violation)

| # | Surface | Parser entry (`Parser/Declarations/States.jet`) | Sites | Diagnostics |
|---|---|---|---|---|
| a | Top-level companion `state Owner { … }`. Already refused; it exists only to teach (E0157). | `parser_state_ahead` (`:40`), `parser_parse_state_decl` (`:48`) | `Parser/Items.jet:284-287` calls `parser_report_top_level_state_decl` (`:388`) | E0157 emitted at `Parser/Items.jet:399`, row at `Prelude/Diagnostics.jet:1990`. UI: `Tests/UI/typestate_top_level_state.{jet,stderr}`. Unit tests: the E0157 tests in `JetParser/Tests/Parser/Declarations.jet` (`:493-512`). |
| b | In-body section `state { … }` | `parser_state_section_ahead` (`:44`), `parser_parse_state_section` (`:57`), `ParsedStateList` (`:65`), `parser_state_list` (`:76`), `parser_state_name` (`:117`), `parser_state_dotted_name` (`:122`) | Struct body: `Parser/Items.jet:2555-2557`. Enum body: `:2745-2746`. | E0158 ineligible site, emitted at `Parser/Items.jet:403`. It is raised from module level (`Items.jet:278-280`, `Declarations/Modules.jet:160-162`), impl (`Items.jet:3067-3068`, `3894-3895`), alias (`Items.jet:3338-3340`, plus the alias fast path in `parser_type_alias_ahead_at`, `Declarations/Types.jet:101-103`), trait (`Items.jet:3478-3480`) and anonymous shape (`Parser/Expressions.jet:3206-3208`). E0168 duplicate: `Items.jet:407`. |
| c | Marker `#States({…}, groups: {…})`, above the item or in the body | `parser_states_record_fields` (`:135`), `parser_states_member_name` (`:154`), `parser_states_has_name` (`:179`), `parser_states_list_members` (`:186`), `parser_apply_states_marker` (`:207`) | Struct: `Parser/Items.jet:2622`. Enum: `:2829`. | Its errors (`:195, 200, 213, 240`) go through `parser_add_error`, which reports **E0003** (`Parser/State.jet:771-773`). E0003's registered meaning is "Statement parse error; expected a current statement form" (`Prelude/Diagnostics.jet:52-75`). They are not code-less, but they reuse a code registered for a different meaning (an I4 defect). |

**Semantic divergence between (b) and (c).**

- `parser_apply_states_marker` adds every target-only name as a state automatically.
- `state {…}` does not. A target that is not listed is E0151 (`Registration/StateFacts.jet:202-205`).
- E0151's own rationale names the risk of adding them automatically: "a name not in that set is likely a typo — a phantom state no transition can reach" (`Prelude/Diagnostics.jet:1857`).

So (c) is not just a second spelling. It is a **second meaning**, and it is less safe.

**The native list grammar also reports through E0003.** `parser_state_list` reads names with `parser_expect_name` and closes with `parser_expect` (`Parser/State.jet:860-901`). Both report through `parser_add_error`, so a malformed state list is E0003 too. Recovery skips exactly one unparseable token per entry (`States.jet:111-112`).

**The one fact every surface feeds** is `StateDecl` (`JetFoundation/Source/AST/Items.jet:695`), held on structs and enums as `state: StateDecl?`. Its consumers:

| Area | Consumer |
|---|---|
| Registration | `Sema/Registration/StateTypes.jet` (header `:1-8`: state types are rewritten "before any module registers", called from `Registration/Items.jet:6147`). `StateFacts.jet` (E0151, E0166, E0169). |
| Checking | `Sema/Typestate.jet` (E0150, L0152), plus the state uses in `ModuleChecks.jet`, `NameFacts.jet`, `Casing.jet`, `GateLedger.jet` and `Calls/Build.jet`. |
| Reflection | `Comptime/Reflection.jet`: `sema_comptime_reflection_state_transitions` (`:585`) and `sema_comptime_reflection_state_view` (`:610`) build `StateInfo`/`TransitionInfo`, and `TypeInfo` carries `states`/`transitions` (`:3256-3257`). Fact-read row `JetFoundation/Source/Registry/FactReads.jet:59` (`$states`). Fact plane `Compiler/Prelude/Facts.jet:260`. |
| Tools | SemIndex (`JetSemIndex/Source/SemIndex/Build.jet`), `Sema/SemanticIndex.jet`, JetDoc `JetCLI/Source/CLI/Docs.jet:409`, which hard-codes the text `{ state { … } }`. |
| Codec and driver | `JetCodec/Source/SyntaxCodec.jet` (`StateDecl` codec), `JetDriver/Source/Driver/CoreReach.jet`, `Parser/Entry.jet`, `Parser/Declarations/Markers.jet`. |
| Formatter | `JetParser/Source/Formatter/Items.jet`: `jfmt_fmt_state_section` (`:2283`, emits `state {{`) and its call (`:2349`). `jfmt_has_states_marker` (`:2809`) and its three callers (`:2612, 2713, 2795`). |
| Generated source | `Sema/Registration/Protocols.jet:135-136` emits `state {{…}}` into the generated `Client`/`Server` structs. `sema_protocols_expand` (`:38`) lexes and reparses that text (`:59`) during module preparation (`Registration/Items.jet:4421`). |

**Registry and editor rows for the typestate spelling:**

| Kind | Rows |
|---|---|
| Keyword | `KW_STATE_DECL: "state"` (`Data/Syntax/EffectsSurface.jet:51`, doc comment from `:44`). The parser never reads the constant: `States.jet:41, 45` compare against the literal `"state"` (an I7 hygiene gap). `JET_KEYWORD_LIST` row (`PackageFiles.jet:460`). `Highlights.jet:209`. `Spellings.jet:22` (the state-list ledger row). `JetCLI/Source/CLI/SyntaxDictionaryData.jet:75`. |
| Marker | `MARKER_STATES` (`JetFoundation/Source/Policy/MarkerNames.jet:108`). `NAME_MARKER_STATES` (`AST/Names.jet:820`, interned at `:526`, asserted at `:1238`). `States` marker declaration (`Prelude/Markers.jet:821`, comment `:819`). `Parser/DeclarationMarkers.jet:71, 101`. `SyntaxDictionaryData.jet:305`. `JetParser/Tests/Parser/MarkerRegistryCoverage.jet:57`. |
| Generated copies | `Jetpack/Foundation/Source/SyntaxRegistry.jet` (generated by `Tools/Agent/JetpackSyntax.jet`). |
| Editors | `Tools/Editors/TreeSitter/grammar.js` (keyword `state`; `"States"` in the marker list at `:24`). `Tools/Editors/TreeSitter/src/grammar.json`. `Tools/Editors/jet.tmGrammar`. `Tools/Editors/Vscode/Syntaxes/jet.tmLanguage.json`. `Tools/Editors/Zed/languages/jet/highlights.scm`. |
| Prose and comments | `Core/Compiler/Lang.jet`. `Sema/Scopes.jet`. `Registration/StateTypes.jet:1-8`. `AST/Items.jet` (`StateDecl` comments). The comment on `parser_type_alias_ahead_at` (`Declarations/Types.jet:71-72`). `JetCLI/hot-text.list`. |
| Spec and reference | `Docs/Spec/spec.md` has **no typestate section**. Its only mention is "unless the struct has states" in the L0309 rule (`:1126`). `Docs/Spec/Reference/syntax-surface.jet:704-713` shows `state {` with a comment carrying decision IDs ("(D-STATE-HOME1=A, D-MACHINE1=A)", `:705`). `semantic-index.md:38, 71` and `canvas-protocol.md:210` describe `state_graphs` without spelling. |
| Research | `Docs/Research/2026-12-01-puzzle-design-evaluation-of-jet.md:170` records "**Ratified (`#7003`):** complete cutover to `#States`". `:25` and `:194` repeat the `#States` target. Ruling 2 voids that target. |

**Three Prelude declarations are called `States`:**

1. the fact plane, `Compiler/Prelude/Facts.jet:260` (a field-less `impl Fact`, read by `T.$states`);
2. the marker, `Compiler/Prelude/Markers.jet:821`;
3. under ruling 2, the DSL type.

There is also a test fixture copy at `Tests/Cases/FactDeclarationTiers/ParserReadsTheFactSourceAndFixture.fixture/Facts.jet`.

**Use counts.** Pattern: `(^\s*state \{)|((struct|enum) \{ ?state \{)`.

| Root | Count |
|---|---|
| `Examples/` | **7 files, 14 lines**: `Apps/Programs/FiniteState.jet` 1; `Metaprogramming/Reflection/{FactReads,FactSigil,Reflect}.jet` 1 each; `Types/StateLists.jet` 4; `Types/StateMachine.jet` 2; `Types/TypeState.jet` 4. |
| `Tests/` | **76 files, 82 lines** |
| `Docs/` | 1 (`Docs/Spec/Reference/syntax-surface.jet:707`) |
| `Compiler/` | 2 files: the `EffectsSurface.jet` doc comment and `JetParser/Tests/Parser/Declarations.jet`. No real section exists in compiler sources; the emitter at `Registration/Protocols.jet:135-136` writes `state {{` inside a string. |
| `Core/` | 0 |
| `Jetpack/` | 1, the generated doc comment copy in `SyntaxRegistry.jet:126` |

`#States(` (literal search) appears in `Examples/Types/ClauseSublanguageMarkers.jet:20, 54`, `MarkerRegistryCoverage.jet:57`, comments in `States.jet` and `Markers.jet`, and the research doc above.

### 2.2 Protocol: two live spellings (owned by #7066; recorded for coupling)

| Surface | Where |
|---|---|
| Keyword declaration `protocol Name { client: Msg(…) }` | `Parser/Declarations/Protocols.jet`. Registry: `KW_PROTOCOL` (`EffectsSurface.jet:58`), `PROTO_CLIENT`, `PROTO_SERVER`; `PackageFiles.jet:462-464`; `Highlights.jet:213`. Errors go through `parser_protocol_error`, which reports E0154 (`Protocols.jet:113-114`). |
| Marker `#Protocol([…]) Name: module {}` | `Protocols.jet` (`parser_protocol_from_module` and its helpers; the marker check is at `:182`). Registry: `MARKER_PROTOCOL` (`MarkerNames.jet:80`), `NAME_MARKER_PROTOCOL` (`AST/Names.jet:854`, interned at `:544`, asserted at `:1255`), `Protocol` marker (`Prelude/Markers.jet:833`), `SyntaxDictionaryData.jet:286`, `MarkerRegistryCoverage.jet:58`, `grammar.js:24`. |
| Shared lowering | Both produce `Item.ProtocolDecl`, which feeds `sema_protocols_expand` (`Sema/Registration/Protocols.jet:38`). The generated typestate is text (`:135-136`). |

Uses (pattern `^\s*(pub )?protocol [A-Z]\w* \{`): 1 example (`Examples/Concurrency/Protocol.jet`) and 5 test files.

### 2.3 Distinct: two live spellings

| Surface | Where |
|---|---|
| `Name: distinct Base` / `Name: distinct Int(lo..hi)` (kept) | `Parser/Declarations/Types.jet`: `parser_distinct_ahead` (`:56-62`) and `parser_parse_distinct` (`:199-253`). The parser compares against the literal `"distinct"` (`:61, 96, 206`; `Declarations/ItemHeads.jet:54`), not `KW_DISTINCT` (`PackageFiles.jet:76`), which is an I7 hygiene gap. `JET_KEYWORD_LIST` (`PackageFiles.jet:430`). `Highlights.jet:149`. `Spellings.jet:262` (name-case category). AST `DistinctDef`; IR `JetIR/Source/BuildDistinct.jet`. |
| `Name: Distinct<Base>` (to delete) | Second disjuncts in `parser_distinct_ahead` (`:61`), `parser_type_alias_ahead_at` (`:96`) and the head classifier at `ItemHeads.jet:54`. `is_wrapper` and `wrapper_close` in `parser_parse_distinct` (`:205, 209, 234-241`). The keyword-check error teaches the wrapper ("expected `Distinct<Base>` or `distinct`… write `Name: Distinct<Int>`", `:207`). The comment at `:70`. `Formatter/Items.jet:1581-1583` (keeps `Distinct<` from source). `Sema/FailureLaw.jet:1959, 2012`: two copies of a special E0119 text, "`Distinct<T>` declares a named nominal type…". `Examples/Types/ClauseSublanguageMarkers.jet:2, 8-14` and its `.out`. |

`Distinct<` (literal) matches `Formatter/Items.jet` (2 lines), `Declarations/Types.jet` (3), `FailureLaw.jet` (2) and `ClauseSublanguageMarkers.jet` (6). `ItemHeads.jet` matches the literal `"Distinct"`. `Tests/` has 0.

---

## 3. Peer solutions (primary sources)

| Peer | Mechanism | What it shows for this card |
|---|---|---|
| Obsidian. Coblenz et al., "Obsidian: Typestate and Assets for Safer Blockchain Programming", TOPLAS 42(3), 2020. https://doi.org/10.1145/3417516 | States are declared **inside** the contract body. Types name a state (`Order@Draft`). Transitions are checked by the compiler. | Closest peer to D-STATE-HOME1=A plus D-MACHINE1=A. The fact is owned by the checker; who parses the declaration is independent of that. |
| Plaid. Aldrich, Sunshine, Saini, Sparks, "Typestate-Oriented Programming", Onward! 2009. https://doi.org/10.1145/1639950.1640073 | States are first-class declarations, separate from a class. | The companion-declaration model that D-STATE-HOME1 rejected. E0157 still teaches against it. |
| Rust typestate pattern. https://cliffle.com/blog/rust-typestate/ | Library only: zero-sized marker types and generic parameters. No transition list exists. | A pure value-level library loses the arrow check (E0174). The DSL must feed the checker, not replace it. |
| Rust `typestate` crate (attribute macro). https://github.com/rustype/typestate. Paper: Duarte & Ravara, "Retrofitting Typestates into Rust", SBLP 2021, https://doi.org/10.1145/3475061.3475082 | A procedural-macro DSL that checks automaton properties at expansion time. | A library-parsed typestate DSL with exact spans is practical. The crate gets spans from tokens; Jet's DSL gets them from `DSLSpan` offsets mapped by `raw_span.start + rel` (§4.2 law 6). |
| Rust macro expansion. rustc-dev-guide, "Macro expansion", https://rustc-dev-guide.rust-lang.org/macro-expansion.html | `fully_expand_fragment` "works in iterations… Repeat until `queue` is empty (or we make no progress, which is an error)". New invocations found in expanded output are "add[ed]… to the queue". | The fixpoint law in §4.2 law 8: expanded output that contains more heads expands in the next round, with no per-pair rule. |
| Swift attached macros, SE-0389. https://github.com/swiftlang/swift-evolution/blob/main/proposals/0389-attached-macros.md | `@attached(member)` adds members to the type it is attached to. | Precedent for a member-position expansion that contributes to its owner, as the type-body `States{…}` member does. |
| Kotlin type-safe builders. https://kotlinlang.org/docs/type-safe-builders.html | Library DSLs as ordinary lambdas with receivers. | They build values only. A value-only DSL cannot declare a type fact, so `States{…}` needs the declaration-position lowering in §4. |
| Session types: Jespersen, Munksgaard, Larsen, "Session Types for Rust", WGP 2015, https://doi.org/10.1145/2808098.2808100. Scribble, https://www.scribble.org/ | A protocol is a library type or DSL that generates endpoint types. | Matches #7066's `Protocol{…}`. Generated endpoints need typestate on generated types; the fixpoint law makes that compose. |
| Nim `distinct`. https://nim-lang.org/docs/manual.html#types-distinct-type | Keyword. Operations are forwarded on request with `{.borrow.}`. | Same shape as Jet's `distinct` with marker forwarding (`#[Comparable, Display] Score: distinct Int`, `Docs/Spec/spec.md:1306-1307`). |
| Ada 2012 RM 3.4, http://www.ada-auth.org/standards/12rm/html/RM-3-4.html, and RM 3.5.4, http://www.ada-auth.org/standards/12rm/html/RM-3-5-4.html | `type Meters is new Float;` and `type Percent is range 0 .. 100;` | A nominal type that carries a range in its declaration: the `distinct Int(0..100)` meaning (`spec.md:836-838`). |
| Haskell 2010 §4.2.3 `newtype`, https://www.haskell.org/onlinereport/haskell2010/haskellch4.html#x10-740004.2.3. Go type definitions, https://go.dev/ref/spec#Type_definitions | Declaration-form nominal types. | Mainstream practice puts nominal wrappers in declaration syntax, not a pseudo-generic. |

---

## 4. The `States{…}` design (ruling 2, as built)

### 4.1 The surface

```jet
Order: struct {
    States{
        Draft -> Confirmed, Canceled
        Confirmed -> Shipped, Canceled
        Shipped
        Canceled
        Open: Draft | Confirmed
    }
    id: Int

    confirm: fn(self: ^^Order.Draft) -> Order.Confirmed { self }
}

Door: enum {
    States{
        Shut -> Open, Locked
        Open -> Shut
        Locked -> Shut
    }
    Shut,
    Open,
    Locked(code: Int),
}
```

The body grammar matches the current state list: a state, a state with moves (`A -> B, C`), or a group (`G: A | B`), separated by line ends, commas or `;`. Core now defines it, not the compiler.

### 4.2 Laws

1. **Site.** A `States{…}` member sits in a named struct or enum body, at most once. This keeps D-STATE-HOME1=A and D-MACHINE1=A.
2. **Head and spacing (no meaning depends on whitespace).**
   - In a struct or enum body, the token `States` followed by a **touching** `{` opens the member.
   - This is the adjacency test `parser_header_typed_literal_ahead` already applies to typed-literal heads: `Parser/Expressions.jet:751-781`, with the touch check `tokens[open-1].span.end == tokens[open].span.start` at `:780`. The same rule is in `spec.md:993-997`.
   - The parser captures the balanced raw body with the existing DSL helpers (`parser_dsl_source_slice`, `parser_dsl_balanced_rbrace`; `Parser/Expressions.jet:807-849`). It records the head span, the raw text and the raw span.
   - **`States {` with a space, in a struct or enum body, is refused** with one new registered diagnostic, whose Safe fix deletes the space ("write `States{`").
   - It is never read as a variant group (`parser_parse_variant_entry`, `Parser/Items.jet:2903-2985`; group branch from `:2956`), a payload case (`parser_variant_brace_payload_ahead`, `:2893-2901`) or a field.
   - So each spelling has exactly one outcome, the member or the error, and the parser checks the head **before** `parser_parse_variant_entry` (call at `:2813`).
   - `jet fmt` prints `States{`.
3. **Parse.** A Core `States` type implements `DSL` (the trait: `Compiler/Prelude/Core/prelude.jet:59-85`).
   - Its `parse` reads the body into a `Shape` holding the states, arrows and groups, each carrying its `DSLSpan` (`Core/Prelude/Prelude.jet:570-707`).
   - It may use a `grammar:` declaration instead (`spec.md:147`) if that grammar language can express the list's recovery (law 7); the build decides and records which.
   - This is exactly the meaning of the DSL-head registry row: "the body between the braces is raw text that the type's `DSL` impl parses before the program runs" (`Spellings.jet:82`). `States{…}` is a true DSL head, not a look-alike.
4. **One declaration named `States`.**
   - Core's `States` is the DSL type, and it is the fact-plane declaration (`Compiler/Prelude/Facts.jet:260`) that `T.$states` reads (`FactReads.jet:59`).
   - Writing `States{…}` and reading `T.$states` then name one declaration, and hover, docs and go-to-definition land on it.
   - The marker declaration (`Prelude/Markers.jet:821`) is deleted.
   - Whether the current `$states` value shape (`StateInfo`/`TransitionInfo`, `Reflection.jet:585-618`) can be the DSL `Shape` unchanged was **not verified**. The build either unifies them or records why the read shape stays a projection of the DSL shape (R20).
5. **Resolution.**
   - The parser recognises the spelling `States` in type-body position only to know where the raw body ends. This is forced, because enum case and group names are declarations and the variant parser would otherwise claim the token (law 2).
   - The head's meaning comes from ordinary name resolution, as for every DSL head (`Spellings.jet:83`, "never by its spelling").
   - A head that does not resolve to Core's `States` is refused with a registered diagnostic.
   - The type-body site contributes exactly one fact, the owner's `StateDecl`. That contribution is the one compiler-known link to a Core declaration, of the same kind as the fact-read row that maps `$states` to `States`.
6. **Fact and spans.**
   - Expansion lowers the shape to the existing `StateDecl`, mapping each relative span as `raw_span.start + rel`. That is the mapping `sema_dsl_error_diagnostic` already uses (`Sema/Expressions/Constructors.jet:3096-3101`).
   - Every consumer in §2.1 stays unchanged, and so does the `StateDecl` codec.
   - Errors are `DSLError`s (`Core/Prelude/Prelude.jet:740-750`). Each reports at its mapped byte, under its `code` when that names a registered row (`spec.md:141-146`; `Constructors.jet:3087-3118`).
   - Body-syntax errors get **one new registered row**, not E0003, whose registered meaning is statement parsing (§2.1). I4 forbids reusing a code for a different meaning.
   - The semantic checks stay in sema and keep their codes: E0151 (unknown target), E0166 (duplicate state), E0169 (empty list) and E0174 (illegal move) in `StateFacts.jet`/`Typestate.jet`.
   - E0168 (two `States{` members) is decided where the owner's members are collected.
7. **Recovery and partial results (mandatory).**
   - `States.parse` recovers per entry as `parser_state_list` does today: one bad token is reported and skipped (`States.jet:111-112`).
   - A body with errors **still declares every entry it read**, so `Order.Draft` resolves when `Draft` was read and nothing cascades into E0151.
   - When no shape comes back at all, the owner is marked as having a failed state list, and uses of its state types report nothing further.
   - This deliberately differs from the expression-literal unpack, which drops the shape on any error (`sema_dsl_unpack_landed`, `Constructors.jet:3048-3051`). A value literal with errors has no later readers, but a declaration does.
   - The law is stated once for every declaration-position head (R12).
8. **Expansion timing: one fixpoint law for declaration-position heads.**
   - State types must exist before `sema_state_types_rewrite_inputs` (`Registration/Items.jet:6147`).
   - Today the driver runs `ExpandItems` providers in one pre-registration batch (`jet_driver_comptime_expansions`, `JetDriver/Source/Driver/Pipeline.jet:7413-7485`, batch call at `:7445`). Module preparation then applies the results and parses the generated text (`sema_expand_items_apply`, `Registration/ExpandItems.jet:386`, lex/parse at `:419-423`, called at `Registration/Items.jet:4415`).
   - **The law:** before registration, each round
     1. collects every unexpanded declaration-position head (`ExpandItems` bindings and type-body `States{…}` members);
     2. expands those whose provider is ready;
     3. parses the generated text;
     4. repeats until none remain.
   - A round that makes no progress is an error with a registered code. This is rustc's `fully_expand_fragment` algorithm (§3).
   - Generated text that contains `States{…}` (for example, endpoints from #7066's `Protocol{…}`) therefore expands in the next round, with no rule for that pair.
   - **Structural cost:** parsing generated `ExpandItems` text moves out of `sema_expand_items_apply` and into the driver's loop, so the heads it reveals join the next round.
   - **Core-provider rounds need no module cut.** A `States` head's helper is `States.parse("<raw>")`, with the body as a string literal, so evaluating it needs Core and the helper only.
   - The existing cut (`jet_driver_comptime_expand_cut`, `Pipeline.jet:7670-7698`) drops declaring modules and their importers because a user provider's types do not exist yet. That reason does not apply to a Core provider.
9. **Wrong sites.**
   - A bare `States{…}` member in an impl, trait, module body or anonymous shape, or at file top level, reports **E0158**, re-worded.
   - A `States{…}` literal in value position (`g: States{ … }`, an argument) is an ordinary DSL literal. It yields a `States` value and declares no typestate. That is the uniform DSL meaning, not a special case.
   - E0157, the companion-form teaching code, is deleted together with its row, parser path, unit tests and UI snapshot. A leftover `state Order { … }` gets only the ordinary diagnostic for an unknown top-level form.
10. **Duplicates and empties.** E0168 and E0169 are kept and re-worded to `States{ … }`.
11. **Compiler-generated typestate (the protocol emitter).**
    - `sema_protocols_expand` runs during module preparation (`Registration/Items.jet:4421`), after any batch, and reparses its own `state {{…}}` text (`Registration/Protocols.jet:59, 135-136`).
    - With the native list parser deleted, that text cannot be read. The caller migration that the greenfield rule forces in the same commit is for the emitter to **build the `StateDecl` for the generated `Client`/`Server` directly**, as compiler code constructing its own fact, with no text.
    - #7066 owns what replaces the emitter. This review sets no design for it.

### 4.3 Alternatives considered

| Option | Shape | Why not |
|---|---|---|
| **A: compiler-parsed reserved head** | `States` is a registered keyword-like head; the existing `parser_state_list` fills `StateDecl`. | It contradicts ruling 2 ("Core DSL"), so it is not re-balloted. It also makes `States{…}` look like a DSL head without being one, which breaks the meaning of `Spellings.jet:82`. That is the defect §7.1 condemns in `Distinct<T>`, which looks generic but is not a type. |
| **C: module binding through `ExpandItems`** | `OrderStates: States<Order>{ … }` | It contradicts D-STATE-HOME1=A by repeating the owner's name, the repetition E0157 calls "a false namespace boundary" (`Prelude/Diagnostics.jet:2002`). `ExpandItems` errors land on the binding name (`ExpandItems.jet:397-403`), and generated items are stamped with the whole-literal span (`:436`). |
| **D: keep `state { … }`** | Status quo | Overruled by ruling 2. |

---

## 5. Attacks

Each attack ends with the criterion or ballot it produces (§10, §11).

**Attack 1. Does `States{…}` reduce the surface?** *Yes, beyond a rename.*

- **Out:**
  - the compiler's state-list grammar (`parser_state_list` and five related functions);
  - the keyword `state`;
  - the `#States` marker and its second meaning (automatic inclusion);
  - the E0157 teaching path;
  - the special formatter path (`jfmt_fmt_state_section`).
- **In:**
  - one site for a DSL member in a type body;
  - the fixpoint law, which also generalises the existing one-round `ExpandItems` pass.
- I8's "1-in, 1-out" is met with room to spare.
- → Rows R1, R2, R7.

**Attack 2. Spelling-keyed recognition versus the "never by its spelling" law.**

- The parser keys on the spelling `States` in type-body position only to delimit the body. The meaning still comes from resolution (law 5).
- Keying on spelling is forced in enum bodies, where `States{ Open: Draft | Confirmed }` would otherwise parse as a case with a named payload, and `States { … }` as a variant group (`Parser/Items.jet:2893-2985`).
- → Row R3: the registry states this site law next to `Spellings.jet:82-83`, so the reservation is explicit.

**Attack 3. I8 pairwise gate: `States` × `ExpandItems` / `Protocol{}`.**

- Generated text containing `States{…}` would need a second expansion round, because the batch has already run before `sema_expand_items_apply`.
- A nested batch or a private carrier for that one pair would fail the gate.
- The fixpoint law (law 8) is the uniform rule, used by rustc. It makes generated heads ordinary heads.
- The cost is structural: generated-text parsing moves into the driver loop, and every round is a batch.
- → Row R15 (a case where `ExpandItems` output contains `States{…}` whose state types are used in a signature, plus the no-progress diagnostic).

**Attack 4. Span-exact diagnostics and error recovery.**

- The span mapping exists (law 6). Exactness now rests on `States.parse` emitting byte-exact `DSLSpan`s, which is a Core-side duty.
- Recovery must match today's one-token skip.
- The existing typestate UI snapshots are the proof: only spelling text and the E0003-to-new-row code change may differ.
- → Rows R5 and R6.

**Attack 5. Phase ordering and cascades.**

- The fixpoint completes before `sema_state_types_rewrite_inputs` (law 8), and partial shapes still declare (law 7).
- Without law 7, any body error would leave the owner stateless, and every `Order.Draft` would cascade into E0151.
- → Row R12 (mandatory).

**Attack 6. Cold compile speed (30M LOC/s target).** *Unmeasured risk, not a deciding factor.*

- Every program that declares a typestate owner gains at least one batch round. Today a program with no `ExpandItems` needs none.
- Core-provider rounds need no module cut (law 8), but they still pay one `jet_driver_compile_loaded_stages(..., ComptimeBatch)` pass (`Pipeline.jet:7445`).
- Nothing was timed.
- → Row R11: record cold `jet check` before and after with `jet perf` on two different programs. Architectural card rule: record, do not gate.
- If a G7 card later finds the round dominant, the remedy must be general (for example, evaluating Core-provider heads without a full batch load), never a `States` carve-out.

**Attack 7. Enum owners.**

- D-MACHINE1=A says enum states are its cases (`Tests/UI/Typestate/enum_state_list_names_only_cases.*`).
- Law 2 covers the head collision.
- → Row R4: a golden shows a payload-carrying state (`Locked(code: Int)`) moving under the arrows.

**Attack 8. Generic owners.**

- `StateTypes.jet`, `StateFacts.jet` and `Typestate.jet` have no rule for type parameters. So `Box<T>: struct { States{ … } }` with `Box<Int>.Open` in a signature has no stated meaning.
- → Row R13.

**Attack 9. Formatter, LSP, docs and reflection.**

- **Formatter:**
  - `jfmt_fmt_state_section` is deleted, and the body formats through the `DSL` `format` hook (`Compiler/Prelude/Core/prelude.jet:59-85`).
  - The three `jfmt_has_states_marker` branches go away.
  - `Tests/Cases/Fmt/{TypestateSectionStaysInsideItsStruct,FmtKeepsTypestateMarkers}` migrate (the second loses its marker half) and round-trip with no change.
- **Semantic tokens:** through the DSL `highlight` hook. That is one highlighter, the DSL's.
- **LSP:**
  - Rename and go-to-definition of a state use `StateDecl` spans, which are now mapped, so they hold only if law 6 holds.
  - Hover on the head lands on Core's `States` (law 4).
  - The reasoning lens needs no change: `lsp_reasoning_lens` lowercases derivation-record text and never reads source spelling (`JetLSP/Source/LSP/Commands.jet:175, 194-202`).
  - `Tests/Cases/LSP/Messages/LSPHoverProjectsTypestateGraphFacts/source.txt` migrates.
- **JetDoc:** the hard-coded string at `JetCLI/Source/CLI/Docs.jet:409` and `Tests/Cases/JetDoc/nested_state_docs_stay_on_the_struct_item.case` change together.
- → Rows R8 and R10.

**Attack 10. Process: building before the review.**

- `644231e9202` added the `#States`, `#Protocol` and `Distinct<T>` surfaces before c1 was met. `1810cee716f` built `yield`→`Emit` before c1 was met.
- None of the superseded surfaces may stay as a "compatible second spelling".
- → Row R7.

---

## 6. `#Protocol` marker copy (owned by #7066)

- The marker form duplicates `protocol Name {…}` and lowers to the same `ProtocolDecl` (§2.2).
- Its name collides with #7066's ratified `Protocol{…}` head.
- Ruling 1 gives the protocol surface to #7066, so deleting the marker is #7066's work even though #7003's Wave B1a added it. The deletion list is §2.2's marker row.
- #7003 touches protocol code only through the forced emitter migration in law 11.
- Recorded for #7066 and not fixed here:
  - the generated send/recv are stubs (`Registration/Protocols.jet`), so a protocol golden proves no transport;
  - `Parser/Declarations/Protocols.jet` carries removed-spelling teaching texts (greenfield debt).

---

## 7. `distinct` — keep the keyword, delete `Distinct<T>`

### 7.1 Attack on ruling 3

**Why keep `distinct` rather than make it a library type?**

- A `distinct` declaration carries sema-owned facts that no library spelling expresses without a compiler special case:
  - a fresh nominal identity;
  - an optional range band (`spec.md:836-838`; empty-band E0137 at `Declarations/Types.jet:230`);
  - forwarding of named traits (`spec.md:1306-1307`; `Tests/UI/distinct_forward_missing_trait.*`);
  - a transparent layout (`JetIR/Source/BuildDistinct.jet`).
- Ada and Nim (§3) put exactly this in declaration syntax.

**Why `Distinct<T>` goes:**

1. **It looks generic but is not a type.** Its only inline-use diagnostic is a special-cased E0119 text, written twice (`FailureLaw.jet:1959, 2012`).
2. **It added no capability.** Both spellings accept the same range input:
   - `parser_parse_type_atom` applies `parser_parse_inline_range` (`:367-386`) to every type atom (`Parser/Types.jet:344-347`).
   - So `distinct Int(0..100)` and `Distinct<Int(0..100)>` both arrive as `.InlineRange` and take the range at `Declarations/Types.jet:215-220`.
   - The keyword-only branch at `:223-233` runs only when the inline-range parser declines, which happens when the token after `(` is neither an integer nor `-`, or when a `>` is pending. So for valid input it never decides anything.
3. Deleting it is a net I8 win.

**Remaining gaps:**

1. The parser reads literals instead of `KW_DISTINCT` (`Declarations/Types.jet:61, 96, 206`; `ItemHeads.jet:54`). → Row R14.
2. The keyword-check error at `:207` teaches `Distinct<Base>`. After the deletion it must name only `distinct`. → Row R14.
3. After the cutover, the `:223-233` branch duplicates `parser_parse_inline_range` for error paths only. Its errors go through `parser_add_error`, which reports E0003 (`:263, 273`). Either it becomes the one range path for `distinct`, or it is deleted and `parser_parse_inline_range` reports. → Row R14.
4. #7006's `#Check` invariant attaches to `distinct` declarations. → B2 re-words c4.
5. After the deletion, `Distinct<Int>` gets only the **ordinary** E0119. Both special branches are deleted, not re-worded.

### 7.2 Correction to #7066's review about `via` (owned by #7066)

- #7066's review says "`via` cannot be unreserved" (`Docs/Audits/2026-11-27-dsl-library-ffi-extraction-review.md:25`). That is stale at `10ac39395cf`.
- `-[via f]>` survives only as a removed-form teaching diagnostic:
  - `parser_parse_opt_func_effects` reports E0748 (`Parser/Items.jet:1758-1790`);
  - the row is at `Prelude/Diagnostics.jet:8522`;
  - `spec.md:3966-3967` teaches it.
- The only live meaning is `change … via { … }` inside `migration`, read with the literal `"via"` (`Declarations/Migrations.jet:86`).
- #7066 c2 unreserves `via` ("migration (+5 verbs)"). So E0748, its parser branch and the spec text are #7066's to delete under the greenfield rule.

---

## 8. The rest of P1 that #7003 owns

### 8.1 `freeze` (c4 second clause, c5)

**Live state: one checker, two surfaces.**

| Surface | Where |
|---|---|
| `x.freeze()` (target) | `Sema/Expressions.jet:853-863`. It is "the compiler-owned immutable snapshot, resolved before ordinary method lookup so no type can shadow it". Arity error E0104 at `:859`. Calls `sema_call_check_freeze_expr`. |
| `freeze(x)` (to delete) | `Sema/Calls/Direct.jet:442` dispatches to `sema_call_check_freeze` (`:2594-2601`), which calls the same `sema_call_check_freeze_expr` (`:2603`). The ownership recognizer has a free-call branch (`Sema/Ownership/Checks.jet:9635`) beside its method branch (`:9649`). |
| Registry | `KW_FREEZE` (`Data/Syntax/Spellings.jet:134-136`). Its doc comment carries ratification history, "(ratified 2026-08-12, card #1889)", which I7 forbids in registries. Also: `JET_KEYWORD_LIST` (`PackageFiles.jet:446-447`), `Highlights.jet:70-73` (class `Builtin`), `JetFoundation/Source/Syntax/Spellings.jet:88`, `JetCLI/Source/CLI/SyntaxDictionaryData.jet:49` plus its test `JetCLI/Tests/SyntaxExplain.jet:85-86`, generated `Jetpack/Foundation/Source/SyntaxRegistry.jet`, and TreeSitter `grammar.js:23` (builtin list) and `:401` (word list). |
| Text | `Prelude/Diagnostics.jet:21529` ("`freeze(...)` creates…"). `spec.md:3112` and `:4984`. |

**Uses.**

- Pattern `(?<![.\w])freeze\(` matches 52 non-comment lines in 38 `.jet`/`.md` files. These include `Examples/Concurrency/FreezeCapture.jet`, `Examples/Collections/Rows.jet`, the `Tests/Cases/ConcurrencyFreezeTiers/*` fixtures and `Tests/UI/freeze_resource_source.jet`.
- `.freeze()` appears only in `Examples/Types/ClauseSublanguageMarkers.jet:171-172` and in sema's own text.

**Design.**

- `x.freeze()` is the one form, registered as a method row beside `METHOD_COPY`. That row's law is the same: value receiver, no arguments, resolved before method lookup, while a type receiver keeps member lookup (`Data/Syntax/CoreSurface.jet:385-394`).
- `freeze(x)` is deleted. After the cutover a free call `freeze(x)` resolves like any name: a user function if one exists, otherwise the ordinary E0107. There is no teaching path.

**Attack.**

- Removing the free form changes no meaning, because both forms already share `sema_call_check_freeze_expr`. It is pure surface removal.
- The method form cannot be shadowed by a type, which matches `.copy()`/`.move()` (`Sema/Expressions.jet:833, 841, 853-856`). So no type can redefine the snapshot.
- → Row R17.

### 8.2 `yield` → `Emit` (c9) and the c12 text fixes

**Built.** `1810cee716f` ("retire `yield` keyword and migrate Core, examples, tests, and spec to `emit(...)`", 2026-11-26) is on `dev`.

- `Emit` is a Core `#Effect` trait (`Core/Prelude/Prelude.jet:59-65`).
- No `yield` row remains in `Compiler/JetFoundation/Data/Syntax`, and the parser has no `yield` keyword path.
- E0805 now reads "`emit` used outside a `-> Stream<T>` generator or `Emit<T>` context". The emitted copy is at `Sema/Statements/Loops.jet:209`; the row is at `Prelude/Diagnostics.jet:2330-2346`.
- `Tests/UI/yield_outside_generator.stderr:6-7` shows "Declare `-> Stream<T>` or `-[Emit<T>]>`…".

**c12 status.**

- The E0805 half is corrected. The card's cites (`Loops.jet:196`, `Spellings.jet:153`, `PackageFiles.jet:461`) have moved.
- The `task` comments at `Spellings.jet:131` and `PackageFiles.jet:444` now say "contextual".
- **One comment still says reserved:** `Highlights.jet:64`, "Only `task` is reserved".
- c12's proof command, `jet test Compiler --profile ui --filter yield_outside_generator`, was **not run** by this review.

**Leftovers (each is a cutover item):**

1. **Formatter.** `Formatter/Statements.jet:1080-1085` prints the internal `Stmt.Yield` as `yield `. That node is the collecting-loop item that `ExpressionForms/Loops.jet:772` synthesises.
   - If the formatter can reach a mid-body `.Yield`, it writes a removed spelling.
   - `Formatter/Expressions.jet:2853` takes a trailing `.Yield` as the loop's tail value instead.
   - Reachability was **not verified**. The build proves it unreachable with a fmt case on a multi-line collecting loop and deletes the branch, or fixes the output.
2. **Editors.** TreeSitter `grammar.js:393` still lists `"yield"` as a keyword token.
3. **Comments.** `Data/Syntax/Spellings.jet:127-130` hold stray rule-history fragments ("This rule keeps yield/Stream.").
4. **Diagnostic name.** The diagnostic struct is still `YieldOutsideStream`, so the public name `Jet.YieldOutsideStream` and its URL `jet-lang.dev/e/Jet.YieldOutsideStream` name a removed word (`Tests/UI/yield_outside_generator.stderr:1, 8`). The `yield_*` UI file names do too. A stable diagnostic name is public, so renaming it is on B2.

→ Row R18.

### 8.3 `it` (c10, c11)

**Built.**

- No `it` row exists in `Compiler/JetFoundation/Data`. No `"it"` keyword path exists in `JetParser/Source` or `JetSema/Source`; the only hit is an unrelated string at `Sema/ComptimeItems.jet:825`.
- `fcd781b3f19` and `e70b944cd73` (2026-12-01) removed the remaining recognition and tests.
- The c11 teaching text is gone: `Sema/Diagnostics.jet:381-382` now holds an unrelated inline-module helper.

**c11 evidence and gap.**

- `Tests/UI/E0107_bindingless_loop_it.{jet,stderr}` refuses `print([loop nums { it * 2 }])` with the ordinary E0107, "Nothing named `it` exists here", which is the greenfield outcome.
- c11's text names the form `loop nums -> it * 2`, while the snapshot uses the braced form. Evidence must match the criterion's full text. So either a snapshot for the exact arrow form is added, or the owner re-words c11 (B2).

**Leftover.** TreeSitter `grammar.js:400` still lists `"it"`.

**Owner.** #7065 c3 also says "drop it (keep <> in if tables & pipes)". Under ruling 1, #7065 supersedes. B2 confirms, and the leftovers above move with the owner. → Row R19, if #7003 keeps it.

---

## 9. Binding cutover list

Keyed to symbols and registry names; line numbers are locators at `10ac39395cf` only. Every item is binding, and the card cannot close while any item remains.

### 9.1 Delete

1. **Native state-list grammar and companion path** (`Parser/Declarations/States.jet`; delete the file if it ends up empty):
   - `parser_state_ahead`, `parser_parse_state_decl`, `parser_state_section_ahead`, `parser_parse_state_section`, `ParsedStateList`, `parser_state_list`, `parser_state_name`, `parser_state_dotted_name`;
   - `parser_report_top_level_state_decl` and its module-level branch (`Parser/Items.jet`);
   - every `parser_state_section_ahead` caller branch, replaced by the type-body member path (struct and enum bodies) or by E0158 (module level, impl ×2, alias, trait in `Parser/Items.jet`; `Declarations/Modules.jet`; the anonymous shape in `Parser/Expressions.jet`);
   - the `state {` alias fast path in `parser_type_alias_ahead_at` and its comment (`Declarations/Types.jet`).
2. **Typestate marker:**
   - `parser_states_record_fields`, `parser_states_member_name`, `parser_states_has_name`, `parser_states_list_members`, `parser_apply_states_marker` and their calls in the struct and enum paths;
   - `MARKER_STATES`; `NAME_MARKER_STATES` with its intern and assert (`AST/Names.jet`; the id-116 slot is freed or compacted per that file's law);
   - the `States` marker declaration (`Prelude/Markers.jet`);
   - the `NAME_MARKER_STATES` uses in `Parser/DeclarationMarkers.jet`;
   - the `States` marker row in `SyntaxDictionaryData.jet`; the `States` case in `MarkerRegistryCoverage.jet`; `"States"` in the TreeSitter marker list.
3. **Formatter:** `jfmt_fmt_state_section`, `jfmt_has_states_marker` and its three callers, and the `MARKER_STATES`/`NAME_MARKER_STATES` imports (`Formatter/Items.jet`).
4. **E0157:**
   - the E0157 row (`Prelude/Diagnostics.jet`) with its doc and coverage entries;
   - `Tests/UI/typestate_top_level_state.{jet,stderr}`;
   - the E0157 tests in `JetParser/Tests/Parser/Declarations.jet`.
5. **Keyword `state`:**
   - `KW_STATE_DECL` (`EffectsSurface.jet`) and its `JET_KEYWORD_LIST`, `Highlights` and `SyntaxDictionaryData` (`"state"`) rows;
   - the generated `Jetpack/Foundation/Source/SyntaxRegistry.jet` rows, by re-running `Tools/Agent/JetpackSyntax.jet`, never by hand;
   - the `hot-text.list` entries for every deleted function, by regeneration.
6. **`Distinct<T>`:**
   - the `"Distinct"` disjuncts in `parser_distinct_ahead`, `parser_type_alias_ahead_at` and the `ItemHeads.jet` head classifier;
   - `is_wrapper`/`wrapper_close` in `parser_parse_distinct`;
   - the `Distinct<` preservation in `Formatter/Items.jet`;
   - both `Distinct<T>` E0119 branches in `Sema/FailureLaw.jet`.
7. **`freeze(x)`:**
   - the `"freeze"` dispatch and `sema_call_check_freeze` (`Calls/Direct.jet`);
   - the free-call branch of the freeze recognizer (`Ownership/Checks.jet`);
   - `KW_FREEZE` and its decision-history comment (`Data/Syntax/Spellings.jet`) and its `JET_KEYWORD_LIST`, `Highlights`, `JetFoundation/Source/Syntax/Spellings.jet` and TreeSitter rows;
   - the generated Jetpack rows, by regeneration.
8. **`yield` leftovers:** the formatter `.Yield` `"yield "` output (§8.2 item 1), `"yield"` in TreeSitter, and the stray comments at `Data/Syntax/Spellings.jet:127-130`.
9. **Example:** the `Distinct<…>` and `#States` sections of `Examples/Types/ClauseSublanguageMarkers.{jet,out}`. Its `#Protocol` section is #7066's and its `#Defer` section is #7063's; coordinate the file with those cards.

### 9.2 Add

1. **Core `States`:**
   - one declaration carrying `impl DSL` (`parse` or `grammar:`, with recovery per law 7) and the fact-plane `impl Fact`, which replaces `Compiler/Prelude/Facts.jet:260`;
   - doc text for hover;
   - the fixture copy in `Tests/Cases/FactDeclarationTiers/…/Facts.jet` follows.
2. **Type-body DSL member:**
   - an AST field on struct and enum definitions holding the head span, raw text and raw span (replacing the parser-filled `state`);
   - the parser path in both body loops, run before `parser_parse_variant_entry` (law 2).
3. **Driver fixpoint expansion loop** (law 8):
   - generated-text parsing moves from `sema_expand_items_apply` into the loop;
   - Core-provider heads evaluate without cutting user modules.
4. **Lowering:** shape → `StateDecl` with mapped spans and the partial-shape law (law 7).
5. **New registered diagnostics**, each with what/why/fix and a UI snapshot (I4):
   - the spaced head (`States {`, Safe fix);
   - `States` body syntax error;
   - a type-body head that does not resolve to Core's `States`;
   - an expansion round with no progress.
   - Codes are allocated at build time.
6. **Protocol emitter:** `Registration/Protocols.jet` builds `StateDecl` directly (law 11).
7. **Registry:**
   - `Spellings.jet:22` re-spelled (`States{{ A -> B; Group: A | B }} / Type.A`);
   - a site-law sentence for type-body DSL members next to `:82-83`;
   - a `METHOD_FREEZE` row beside `METHOD_COPY` (`CoreSurface.jet`).
   - No decision IDs in any row (I7).

### 9.3 Re-word

1. **Diagnostics:** `state {{ … }}` becomes `States{{ … }}` in the E0151, E0158 (site list per law 9), E0166, E0168 and E0169 rows. Also in the emitting copies: `StateFacts.jet` (E0151, E0166, E0169) and the E0158/E0168 emitters.
   - Each gets a regenerated UI snapshot.
   - The stated reason is "spelling change per the 2026-12-03 States ruling".
2. **Freeze texts:** `Prelude/Diagnostics.jet:21529` (`freeze(...)` becomes `x.freeze()`) and the `SyntaxDictionaryData` freeze row, which becomes a method row.
3. **Distinct:** the keyword-check error text in `parser_parse_distinct` (§7.1 gap 2).
4. **Comments and prose:**
   - the `KW_STATE_DECL` doc comment (moves to the new row) and its generated Jetpack copy;
   - the `StateDecl` comments in `AST/Items.jet`;
   - the `StateTypes.jet` header;
   - the comments in `Sema/Scopes.jet` and `Core/Compiler/Lang.jet`;
   - `Highlights.jet:64`.
5. **JetDoc:** `JetCLI/Source/CLI/Docs.jet:409` and its `.case` expectation.

### 9.4 Migrate (sweep, with throwaway tooling kept in scratch)

1. Every `state {` section (§2.1 counts):
   - `Examples/`: 7 files, 14 lines;
   - `Tests/`: 76 files, 82 lines;
   - `Docs/Spec/Reference/syntax-surface.jet:704-713`, also dropping the decision IDs from its comment at `:705` (I7);
   - the state-section tests in `JetParser/Tests/Parser/Declarations.jet`;
   - every `.case`/`.stdout`/`.stderr` expectation that quotes the spelling.
2. Every `freeze(` call: 38 files (§8.1).
3. `Distinct<` and `#States(`: `ClauseSublanguageMarkers.jet` and `MarkerRegistryCoverage.jet` only.

### 9.5 Spec, reference and research (c6)

1. **New typestate subsection** in `Docs/Spec/spec.md` under "## Data types and methods" (`:1068`). It covers:
   - the site and spacing laws;
   - the body grammar;
   - state types and groups;
   - enum owners;
   - wrong sites, including value-position `States{…}`;
   - partial results;
   - the generic-owner answer (R13);
   - `T.$states`.
   - No section exists today (§2.1).
2. **`spec.md` freeze text** at `:3112` and `:4984` becomes `x.freeze()`.
3. **Reference pages:** `syntax-surface.jet` (§9.4). Check that `semantic-index.md:38, 71` and `canvas-protocol.md:210` stay spelling-neutral.
4. **Research:** `Docs/Research/2026-12-01-puzzle-design-evaluation-of-jet.md:25, 170, 194` record `#States` as #7003's target. Research keeps dated findings, so the cutover appends a dated correction stating that ruling 2 superseded that target. The original rows are not rewritten.

### 9.6 Editors (c6)

All are generated from, or checked against, the registry:

- `Tools/Editors/TreeSitter/grammar.js` and the regenerated `src/grammar.json`;
- `Tools/Editors/jet.tmGrammar`;
- `Tools/Editors/Vscode/Syntaxes/jet.tmLanguage.json`;
- `Tools/Editors/Zed/languages/jet/highlights.scm`.

In each:

- drop `state`, the `States` marker, `freeze` (keyword and builtin) and `yield`;
- drop `it` if #7003 owns it;
- add `States` to the DSL-head scope.

`Tests/Guards/grammar.jet` must pass over every example.

### 9.7 Examples and goldens (I5, I9)

1. `Examples/Types/TypeState.jet`, `StateLists.jet` and `StateMachine.jet` migrate. Their goldens print `T.$states` (states, arrows, groups, terminal and reachability facts) for one struct owner and for one enum owner with payload states. "ok" is not enough.
2. A `freeze` golden shows `x.freeze()` snapshot behaviour (`Examples/Concurrency/FreezeCapture.jet` migrates).
3. **Tiers:** `jet run` (O0), `-O1`, `jet build` (O2), and comptime (`#run` reading `$states`).
   - `Examples/Apps/Programs/FiniteState.jet` runs in `Tests/Cases/SuiteGoldens/user_story_suite_matches_expected_output.case:22-27`.
   - Whether it is in the web corpus was not checked, so the build must state whether web applies.

### 9.8 Proofs (targeted close gate, on the batch compiler)

1. **Feature cases:**
   - `jet test Tests --filter Typestate`, plus the UI rows in R5;
   - `jet test Tests --filter Fmt`;
   - the JetDoc and LSP cases in attack 9;
   - the protocol UI rows `Tests/UI/protocol_out_of_order` and `protocol_bad_endpoint` (law 11);
   - `jet test Compiler --profile ui --filter yield_outside_generator` (c12);
   - `jet test Tests --diagnostic-coverage`.
2. **Repo-wide sweep:** `jet check --keep-going` over every Jet package.
3. **Guards:** `jet test Compiler --profile guards`.
4. All runs: zero new failures against the last full-suite baseline (#7071 owns full-suite health). Record exact commands, compiler identity and results.

---

## 10. Ballot: B2 — amend #7003 criteria to the 2026-12-03 rulings and the live tree

There is no B1. Ruling 2 settles what "Core DSL" means, and §4 builds it.

Proposed text, for the owner to ratify or edit:

- **c2:** "`state { A -> B }` becomes the Core DSL member `States{ A -> B }` inside the owning struct or enum body. Core's `States` parses it, and sema's typestate checker, state types and diagnostics are kept. `#States({…})`, the `state` keyword and the top-level companion form are deleted." The protocol half moves to #7066.
- **c3:** move to #7066.
- **c4:** "`freeze` is the method `x.freeze()` beside `x.copy()`, and `freeze(x)` is deleted. `distinct T` and `distinct Int(lo..hi)` stay, and `Distinct<T>` is deleted." The `#Defer` half moves to #7063 and `#Check` to #7006.
- **c5:** "`state` and `freeze` leave `JET_KEYWORD_LIST` and the syntax registry, and `distinct` stays. Every in-repository use migrates, and no old spelling or teaching path remains (including E0157)." The other words leave with #7066 (including `via` and E0748) and #7063 (`defer`).
- **c7, c8:** move to #7064.
- **c10, c11:** name one owner. The recommendation is #7065 c3, by ruling 1. Whoever owns c11 must prove the exact text `loop nums -> it * 2`, or the owner re-words it to the braced form already snapshotted (§8.3).
- **c12:** update the cites to `Statements/Loops.jet:209`, `Highlights.jet:64` and `Tests/UI/yield_outside_generator.stderr:6-7`.
- **Diagnostic name:** should `Jet.YieldOutsideStream` (public name and URL) be renamed to an `emit`-based name with its `yield_*` UI files (§8.2 item 4)? It is a public-surface change, so the owner decides.

---

## 11. Criteria

### 11.1 Rows to add to #7003 (implementation laws within the approved scope)

- **R1.** `States{…}` follows laws 1–11 of §4.2. Proof: parser and sema tests for struct, enum, duplicate, empty, spaced head, unresolved head and each wrong site, each with a UI snapshot.
- **R2.** The native state-list grammar and `KW_STATE_DECL` (with its keyword-list, highlight, dictionary and generated rows) are gone. Proof: code review plus the registry guard.
- **R3.** `Spellings.jet` states the type-body DSL member site law next to the DSL and `Grammar` rows. Proof: code review.
- **R4.** The §9.7 goldens print `T.$states` for a struct owner and for an enum owner with payload states, on O0, O1, O2 and comptime. The build states whether web applies.
- **R5.** Every typestate diagnostic (E0150, E0151, E0158, E0166, E0168, E0169, E0174, L0152, and the new body-syntax row) points at the same byte span as before the cutover. Proof: the existing UI snapshots, re-blessed with only spelling text and the E0003-to-new-row code changed, with the diff attached as evidence.
- **R6.** No automatic inclusion of target-only names; a target that is not listed is E0151. Proof: `Tests/UI/Typestate/unknown_transition_to_state_is_e0151` passes, unchanged apart from the spelling.
- **R7.** Everything in §9.1 is deleted. Proof: a search on the batch commit finds 0 hits for `KW_STATE_DECL`, `parser_state_list`, `parser_parse_state_section`, `NAME_MARKER_STATES`, `MARKER_STATES`, `parser_apply_states_marker`, `jfmt_fmt_state_section`, `"Distinct"` in `JetParser/`/`JetSema/`, `E0157`, `KW_FREEZE`, `sema_call_check_freeze:`, and `state {` in `.jet` sources outside non-Jet string data.
- **R8.** `jet fmt` prints `States{` through the `DSL` `format` hook and round-trips the typestate fmt cases with no change.
- **R9.** The protocol emitter builds `StateDecl` directly (law 11). Proof: `Tests/UI/protocol_out_of_order` and `protocol_bad_endpoint` pass.
- **R10.** LSP hover on the head shows Core's `States` docs, and state rename and go-to-definition work through `States{…}`. JetDoc prints `States{ … }`. Proof: LSP and JetDoc cases.
- **R11.** Cold `jet check` before and after, with `jet perf`, on `Examples/Types/TypeState.jet` and on `Examples/Apps/Programs/FiniteState.jet`. Recorded, not gated.
- **R12.** Partial-shape law (law 7), stated once for declaration-position heads: a body with errors still declares what it read, and a failed owner's state types report nothing further. Proof: UI snapshots for both cases. The build also records whether `ExpandItems` already satisfies the law.
- **R13.** Typestate on a generic owner is pinned by one case (it works, or it is refused with a registered diagnostic) and stated in the spec.
- **R14.** The `distinct` parser reads `KW_DISTINCT`, and its error texts name only `distinct`. The `:223-233` range branch is unified with `parser_parse_inline_range` or deleted. `Distinct<Int>` gets only the ordinary E0119. Proof: UI snapshots.
- **R15.** Fixpoint law (law 8). Proof:
  - a case where an `ExpandItems` provider's generated text contains `States{…}` and a signature uses its state type;
  - a UI snapshot for the no-progress diagnostic.
- **R16.** The spaced head `States {` in a struct or enum body is refused with its registered diagnostic and Safe fix, never parsed as a group, payload case or field. Proof: UI snapshots for a struct and an enum.
- **R17.** `freeze` cutover (§8.1, §9.1 item 7). Proof: the freeze cases on every tier the `ConcurrencyFreezeTiers` cases name, plus a UI snapshot showing `freeze(x)` with no user function giving the ordinary E0107.
- **R18.** `yield` leftovers (§8.2): the formatter branch is proven unreachable or fixed, and the editor and comment leftovers are deleted. Proof: a fmt case and code review.
- **R19.** (Only if B2 keeps c10/c11 on #7003.) The exact c11 text is snapshotted, and the `it` editor leftover is deleted.
- **R20.** Exactly one non-fixture Prelude/Core declaration is named `States`, and the `$states` read is that declaration or a projection of it with a stated reason. Proof: a guard plus code review.

### 11.2 Rows for other cards (the orchestrator files them; this review does not)

- **#7066:**
  - delete the `#Protocol` marker copy (§6);
  - delete E0748, its parser branch and `spec.md:3966-3967` with the `via` unreservation (§7.2);
  - correct its review's `via` claim;
  - remove the removed-spelling texts in `Parser/Declarations/Protocols.jet`.
- **#7006:** `#Check` attaches to `distinct` declarations.
- **#7065 (if B2 assigns `it` there):** the `grammar.js` `"it"` leftover and the c11 exact-text snapshot.

---

## 12. Verdict

**PASS with conditions, for all of P1 that #7003 owns.**

**Mechanism.**

- The typestate fact and checker (`StateDecl` → state types → typestate checks) survive.
- The body grammar moves into Core as a true DSL (ruling 2).
- Type-body `States{…}` members expand before registration under one fixpoint law for every declaration-position head. That law also lets #7066's generated endpoints carry `States{…}` with no special case.
- Write (`States{…}`) and read (`T.$states`) name one Core declaration.
- The cost is one or more pre-registration batch rounds per program that uses typestate. It is unmeasured and recorded by R11.

**The rest of P1.**

- `Distinct<T>` deletion is sound. The two spellings parse the same inputs (§7.1).
- `freeze` is a surface-only cutover over one shared checker.
- `yield`→`Emit` and `it` are built. Only the leftovers in §8.2 and §8.3 remain, plus the c11 exact-text gap.

**Build gate.** Building starts after B2 is answered and R1–R20 are on the card. Until then, no build commit may touch the §9 paths.

---

## 13. What this review did not do

- **No runs.** No compiler build, test run, `jet perf` run or timing. Every cost statement (attack 6, law 8) is structural, read from `Pipeline.jet:7413-7698` and `ExpandItems.jet`.
- **No Tower writes.** The criteria and ballot above are proposals for the orchestrator and owner.
- **Counts** are `git grep` counts over the `10ac39395cf` tree with the patterns stated. Sections per file were not tallied beyond line counts.
- **Not checked:**
  - whether `Examples/Apps/Programs/FiniteState.jet` is in the web corpus (§9.7);
  - whether the current `$states` value shape can serve unchanged as the DSL `Shape` (law 4, R20);
  - whether the formatter's `.Yield` branch is reachable (§8.2);
  - whether `States.parse` can be written with `grammar:` while keeping per-entry recovery (law 3).
