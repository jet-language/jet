# Unified `DSL` Trait Design Review (`Type{...}` and 3-Stage Smart Lexer) (#7046)

Date: 2026-11-27. Card #7046 (c1 — adversarial design review for unifying `CheckedText`, `Grammar`, and hardcoded literal syntax under one compile-time `DSL` trait).

Subject: evolving `CheckedText` (`Compiler/Prelude/Core/prelude.jet:73-82`) into one unified, compiler-owned `DSL` trait so `SQL`, `HTML`, `Sh`, `Regex`, `Path`, `URL`, `DateTime`, `Grammar`, `Complex`, `Quaternion`, and future FFI bridges (`C{...}`) share a single unquoted literal surface — always outer `Type{...}` — powered by a **3-stage smart lexer** (Stage 1 balanced capture for 99% of literals, Stage 2 grammar-aware `scan_end(source, start) -> Int` for 99.9% including `SQL{ SELECT '}' FROM t }` / `Regex{ [}] }` / `Sh{ echo "}" }` with zero fence, and Stage 3 Jet's existing backtick raw fence *inside* `Type{}` such as `` HTML{ `<p>Use } here</p>` } `` for the 0.1% mathematically ambiguous bare `}` in free text) plus a deterministic 4-step compile-time handshake that also provides exact-span diagnostics and LSP Semantic Tokens.

Sources audited in tree:
- `Compiler/Prelude/Core/prelude.jet:73-82` (`CheckedText` trait declaration)
- `Core/Prelude/Prelude.jet:386-410` (`Checked<Shape, Slot>`, `TextSlot`)
- `Compiler/JetFoundation/Source/AST/Expressions.jet:450-457` (`TypedLitBody`)
- `Compiler/JetFoundation/Source/Registry/OwnedTraits.jet:46, 133, 154` and `OwnedTraitRows.jet:39` (`OwnedContract.CheckedText`)
- `Compiler/JetFoundation/Source/Registry/DiagnosticRows.jet:2746, 4420, 18712, 18730` (`Jet.RuntimeStringAsCheckedText`, `Jet.CheckedTextOutsideUnsafe`, `Jet.CheckedTextRejected`, `Jet.CheckedTextHoleSlot`, `Jet.RetiredInvalidTypedLiteral`)
- `Compiler/JetParser/Source/Parser/Expressions.jet` (`Expr.TypedLit` parsing) and `Compiler/JetParser/Source/Formatter/Expressions.jet` (`.TypedLit` formatting)
- `Compiler/JetSema/Source/Sema/Registration/{Items,OwnedTraitContracts}.jet` (`sema_owned_check_checked_text`)
- `Compiler/JetSema/Source/Sema/Expressions/Constructors.jet:1710-2200` (`sema_expression_checked_text_target`, `sema_expression_checked_text_literal`, `sema_expression_checked_text_raw`)
- `Compiler/JetSema/Source/Sema/Expressions/{Literals,NumberNames}.jet` (hardcoded `i`/`j`/`k` imaginary and quaternion suffixes for `Complex` and `Quaternion`)
- `Compiler/JetLSP/Source/LSP/Tokens.jet` (`LSP_SEMANTIC_TOKEN_TYPES`, `TOOL_STAGE_LSP_SEMANTIC_TOKENS`)
- `Core/{DB/DB,Text/HTML,Process/Process,Files/Files,Net/URL,Time/Time,Grammar/Grammar,Regex/Regex,Math/Math}.jet`

---

## 1. Problem Statement and Motivation

Jet currently splits embedded domain languages across three inconsistent mechanisms:

1. **Quoted `CheckedText` literals (`Type{"..."}`)**: `SQL`, `HTML`, `Sh`, `Path`, `URL`, `DateTime`, and `Grammar` implement `CheckedText` (`Compiler/Prelude/Core/prelude.jet:73-82`), but `Expr.TypedLit` (`TypedLitBody.Value(Expr.Str(...))`) forces outer double quotes and runs Jet's own string lexer/interpolation splitter *before* the target type sees the text. Authors must escape quotes (`\"`) and literal braces (`{{` / `}}`) in SQL strings, HTML attributes, shell commands, and grammars, and `CheckedText` has no way to return highlight tokens or span-accurate diagnostics inside the embedded language.
2. **Compiler-hardcoded literal checks**: `Regex{"..."}` (`Core/Regex/Regex.jet:20`) still relies on special-cased compiler plumbing rather than the trait contract, and `Complex` / `Quaternion` (`Compiler/JetSema/Source/Sema/Expressions/Literals.jet:204-236`) rely on hardcoded numeric unit suffixes `i`, `j`, and `k` that collide with ordinary loop/unit identifiers and cannot generalize to other algebraic literals.
3. **Separate LSP token hooks**: `Compiler/JetLSP/Source/LSP/Tokens.jet` classifies embedded blocks only through bespoke marker tool-stage hooks (`TOOL_STAGE_LSP_SEMANTIC_TOKENS`), leaving `SQL`, `HTML`, `Regex`, `Sh`, and user-defined DSLs with flat string-literal highlighting.

Unifying all of these under one `DSL` trait with always-outer `Type{...}` syntax and the 3-stage smart lexer eliminates quote/brace escaping noise, deletes hardcoded `i`/`j`/`k` and `Regex` compiler special cases, gives every DSL exact-span errors and rich LSP semantic highlighting from a single source of truth, and scales cleanly to user libraries and future FFI (`C{...}`).

---

## 2. Proposed `DSL` Trait, 3-Stage Smart Lexer, and 4-Step Compile-Time Handshake

### 2.1 Surface Syntax: Always Outer `Type{...}` With 3-Stage Smart Lexer

Every DSL literal uses the single uniform outer delimiter `Type{ ... }` (no alternate outer brace count needed):

- `SQL{SELECT id, name FROM users WHERE org = {org_id} AND active = true}`
- `HTML{<button class="primary" disabled={is_busy}>{label}</button>}`
- `Regex{[a-zA-Z_][a-zA-Z0-9_]{1,32}}`
- `Sh{git log --format="%h %s" -n {limit}}`
- `Path{src/{module}/main.jet}`
- `URL{https://api.example.com/v1/users/{id}?active=true}`
- `DateTime{2026-11-27T12:00:00Z}`
- `Complex{3 + 4i}` and `Quaternion{1 + 2i - 3j + 4k}`
- `Grammar{expr = term (('+' | '-') term)* }`

How closing `}` is found across all three stages without introducing new outer delimiters:

1. **Stage 1 (99% of literals — balanced-brace raw capture):**
   - Balanced `{` and `}` inside `Type{...}` nest naturally so regex quantifiers `{1,32}`, CSS blocks, and Jet holes `{org_id}` never close the outer `Type{...}` early.
   - When non-Jet tokens appear inside `Type{...}`, the parser captures the raw byte slice directly without failing on foreign syntax.
2. **Stage 2 (99.9% of literals — grammar-aware `scan_end(source, start) -> Int`):**
   - Once Sema/imports resolve `Type` to a `DSL` implementation providing `scan_end` (either **auto-generated from `Grammar`** or supplied directly by the `DSL` impl), the compiler can re-scan directly from the opening `{` using the DSL's own lexical rules (SQL `'...'` string literals, Regex `[...]` character classes & `\{`/`\}` escapes, Shell `"..."`/`'...'` quotes, C strings/comments).
   - Consequently, even `Regex{ [}] }`, `Sh{ echo "}" }`, and `SQL{ SELECT '}' FROM t }` work natively with **ZERO raw fence**!
3. **Stage 3 (0.1% — mathematically ambiguous bare `}` in free text):**
   - In languages with unquoted free-text prose (such as `HTML{ <p>Use } here</p> }`), a bare `}` in free text is mathematically indistinguishable from the closing delimiter of `HTML{ ... }`.
   - For that rare 0.1% case, authors use Jet's existing **backtick raw fence *inside* `Type{}`**:
     - `` HTML{ `<p>Use } here</p>` } ``
     - Or multi-backtick fences when the body itself contains backticks: `` HTML{ ``<p>Code `}` here</p>`` } ``.
   - Multiline `Type{...}` applies the same deterministic common-leading-indentation strip as triple-quoted strings (relative to the closing `}`'s column) while preserving exact source byte offsets via a line-offset map so diagnostics and LSP tokens still point at exact file columns.

### 2.2 Unified `DSL` Trait Contract

Replaces `CheckedText` in `Compiler/Prelude/Core/prelude.jet` and `Core/Prelude/Prelude.jet`:

```jet
DSLHoleSpec: struct<Slot> {
    // Byte span inside `raw` containing the Jet expression (excluding hole delimiters).
    span: Span,
    // DSL-defined slot tag carried into `accepts` and `encode_hole`.
    slot: Slot,
}

DSLToken: struct {
    // Byte span inside `raw` for LSP semantic highlighting.
    span: Span,
    // Canonical LSP token kind index (keyword, type, string, number, operator, comment, variable, ...).
    kind: Int,
    modifiers: Int{0},
}

DSLError: struct {
    // Byte span inside `raw` (mapped back to exact file line/column by Sema).
    span: Span,
    message: String,
    why: String{""},
    fix: String{""},
}

DSLParseResult: struct<Shape, Slot> {
    shape: Shape?,
    holes: [DSLHoleSpec<Slot>],
    tokens: [DSLToken],
    errors: [DSLError],
}

DSL: trait {
    Error: type,
    Hole: type,
    Slot: type,
    Shape: type,
    // Optional grammar backing (`Grammar` from #7036): when supplied, the compiler
    // derives `scan_end`, `parse`, `HOLE<slot=...>` extraction, exact-span
    // diagnostics, LSP Semantic Tokens (`highlight`), and optional `format`
    // directly from the compiled `GrammarPlan`. Types with hand-written parsers
    // (`Regex`, `Sh`, `Path`, `Complex`, `C`) omit `grammar` and supply
    // `scan_end`/`parse` directly.
    grammar: fn() -[]> Grammar? { None },
    // Stage 2 grammar-aware delimiter scanner: given the source buffer and the
    // byte offset immediately after `{`, returns the byte offset of the matching
    // closing `}` (auto-generated from `grammar()` when present; defaults to
    // Stage 1 balanced-brace scanning when omitted).
    scan_end: fn(source: String, start: Int) -[]> Int? { None },
    parse: fn(raw: String) -[]> DSLParseResult<Shape, Slot>,
    highlight: fn(raw: String) -[]> [DSLToken] { [] },
    format: fn(raw: String) -[]> String? { None },
    accepts: fn(slot: Slot, hole: TypeId) -[]> String?,
    encode_hole: fn<T: Printable>(value: T, slot: Slot) -[]> Hole,
    build: fn(shape: Shape, holes: [Hole]) -[]> Self,
}
```

Contract defaults (preserving ergonomics for simple types):
- Unbound `Slot` defaults to `TextSlot`; unbound `Shape` defaults to `String` (or `[String]` segments); unbound `Hole` defaults to `String`.
- `accepts` is optional; when omitted, every hole type satisfying `encode_hole` is accepted.
- `tokens` in `DSLParseResult` (or `highlight`) may be empty; when populated (explicitly or derived from `grammar()`), JetLSP maps each `DSLToken.span` directly to document semantic tokens with zero duplicate lexers.
- `Type.raw(text)` remains `#Unsafe("reason")`-gated (`Jet.DSLOutsideUnsafe`, replacing `Jet.CheckedTextOutsideUnsafe`), and runtime `String` values still never implicitly coerce to a `DSL` type (`Jet.RuntimeStringAsDSL`).

### 2.3 The 4-Step Compile-Time Handshake

1. **Step 1 — 3-Stage Smart Lexer & Lazy Capture:**
   - **Stage 3 fast recognition**: if `{` is immediately followed (after optional horizontal whitespace) by a backtick fence (`` `...` `` or `` ``...`` ``) before `}`, the parser unconditionally captures the fenced raw verbatim slice as `TypedLitBody.DSL{raw_span, fenced: true}` (handling mathematically ambiguous free text like `` HTML{ `<p>Use } here</p>` } `` cleanly with zero type lookup).
   - **Stage 1 balanced-brace dual capture**: on ordinary `Type{ ... }`, the parser records the opening `{` offset plus a balanced-brace `raw_span`, and speculatively attempts struct/element/value parsing within `raw_span` (retaining any speculative diagnostics without aborting the outer expression).
   - **Stage 2 grammar-aware rescan on demand**: once Sema resolves `head` to a `DSL` type with a `scan_end(source, start) -> Int` scanner (either auto-generated from `Grammar` or hand-written for `Regex`/`Sh`/`SQL`/`C`), if Stage 1 saw an unbalanced brace or early close (e.g., `SQL{ SELECT '}' FROM t }`, `Regex{ [}] }`, `Sh{ echo "}" }`), Sema invokes `scan_end(source, open_brace + 1)` to locate the true closing `}` and re-syncs the parser tail cleanly!
2. **Step 2 — `#run Type.parse(raw)` (pure comptime parse + validation):**
   - During Sema, once `head` resolves to a nominal type implementing `DSL`:
     - Sema slices `raw` from the source buffer using `raw_span` (applying multiline dedent while retaining an offset map from `raw` byte offsets to original source byte offsets).
     - Sema evaluates `#run Type.parse(raw)` via the canonical pure comptime evaluator (or compiled Core / `GrammarPlan` fast path), memoized by `(type_identity, raw_hash)`.
     - If `parse` returns any `DSLError{span, message, why, fix}` entries, Sema remaps each `span` through the offset map into exact file byte coordinates and emits `Jet.DSLRejected` at the exact offending token inside the DSL literal.
     - Sema records returned `tokens` (remapped to file spans — including partial tokens on error!) on the checked `JetDriverDocModule` for LSP Semantic Tokens and validates that every `hole.span` is in bounds, non-overlapping, and ordered.
3. **Step 3 — Sema hole parsing, typechecking, and slot encoding in enclosing Jet scope:**
   - Because the *DSL itself* decides where Jet holes live (e.g., `{expr}` in `SQL`/`HTML`/`Path`/`URL`/`Sh`, `HOLE<slot=...>` productions in a `Grammar`-backed DSL, or **zero holes** in `Regex` / `Complex` / `Quaternion`), Sema extracts each `hole.span` slice, parses it with `jet_parser` as a normal Jet expression with its original source offsets preserved, and typechecks it in the **enclosing Jet lexical scope** (inheriting locals, borrows, moves, effects, and visibility naturally!).
   - For each checked hole expression `expr_i` of type `T_i` at slot `slot_i`:
     - If `Type.accepts` is declared, Sema runs `#run Type.accepts(slot_i, TypeId{T_i})`; a `Val(reason)` emits `Jet.DSLHoleSlot` pointing directly at `hole.span`.
     - Sema lowers the hole expression through `Type.encode_hole(expr_i, slot_i)` (checking `T_i` against `encode_hole`'s bounds/signature).
4. **Step 4 — Lowering to `Type.build(comptime_shape, holes)` or comptime constant folding:**
   - The comptime `shape` returned by Step 2 is serialized/embedded as a compile-time constant (`ComptimeValue` / IR constant data) — `Type.parse` **never runs at runtime**.
   - If `holes.len() == 0` and `Type.build` is pure (e.g., `Complex{3 + 4i}`, `Quaternion{1 + 2i + 3j + 4k}`, `Path{src/main.jet}`, `URL{https://example.com}`, `DateTime{2026-11-27T12:00:00Z}`, `Grammar{...}`), Sema/IR folds `Type.build(shape, [])` at compile time into a direct constant struct/value with **zero runtime work**.
   - When runtime holes exist (e.g., `SQL{SELECT * FROM users WHERE id = {uid}}`), Sema lowers to a single direct call `Type.build(CONST_SHAPE, [encoded_hole_0, ...])` so parameter binding is structurally injection-proof.

### 2.4 Unifying `Grammar` (#7036) With `DSL` (#7046)

`Grammar` (#7036) and `DSL` (#7046) are two halves of one unified architecture rather than parallel mechanisms:

1. **`Grammar` itself implements `DSL`:**
   - Grammar definitions are written unquoted with zero quote/backslash escaping:
     ```jet
     SQLGrammar: Grammar{
         query   = SELECT cols FROM ident where_clause?
         cols    = "*" | ident ("," ident)*
         where_clause = WHERE expr
         expr    = ident "=" HOLE<slot=value>
     }
     ```
     (with Stage 2 `Grammar.scan_end` respecting quoted terminals like `"}"` automatically, and Stage 3 backtick fences inside `Grammar{ ... }` available if ever needed).
   - `Grammar.parse` validates the grammar syntax, left-recursion/reachability/ambiguity checks, and `HOLE<slot=...>` slot declarations at compile time, emits exact-span `DSLError` diagnostics and `DSLToken` semantic tokens for grammar rules/terminals/operators, and constant-folds the compiled `GrammarPlan` in Step 4 with zero runtime compilation cost.
2. **Grammar-backed `DSL` types (declarative default impls from `GrammarPlan`):**
   - Any `DSL` type (such as `SQL`, `HTML`, `JSONQuery`, `GraphQL`, or user-defined domain languages) can supply `grammar: MyGrammar` (e.g., `grammar: fn() -[]> Grammar? { Val(SQLGrammar) }`).
   - When `grammar()` returns `Val(plan)`, the compiler / Prelude default implementations automatically derive ALL syntactic steps from `GrammarPlan`:
     - **`scan_end(source, start)`**: auto-generated Stage 2 delimiter scanner honoring the grammar's own string/comment/escape tokens so `SQL{ SELECT '}' FROM t }` closes at the true outer `}` with zero fence.
     - **`parse(raw)`**: runs the compiled `GrammarPlan` engine over `raw` (using the native Core fast path, never slow AST interpretation), producing the parsed `Shape` (`GrammarTree` / segments).
     - **`HOLE<slot=...>` extraction**: automatically records every matched `HOLE<slot=name>` span and maps its declared slot name to `Slot` for Step 3 hole parsing and `accepts`/`encode_hole` checking.
     - **Diagnostics**: automatically turns grammar parse failures (unexpected token, expected set, unclosed construct) into span-accurate `DSLError` diagnostics pointing at exact columns inside `Type{...}`.
     - **LSP Semantic Tokens (`highlight`)**: automatically maps `GrammarPlan` token classes (keywords, identifiers, strings, numbers, comments, operators, punctuation) to `DSLToken` spans — including error-recovered prefix tokens during mid-keystroke editing!
     - **Optional `format`**: when the grammar carries formatting hints/rules, `format(raw)` can opt in cleanly; otherwise `jet fmt` preserves the interior verbatim (Section 4.5).
   - Because `scan_end`, `parse`, `HOLE<slot=...>` extraction, diagnostics, and `highlight` come automatically from `GrammarPlan`, a grammar-backed DSL author writes **only three domain-semantic hooks**: `accepts`, `encode_hole`, and `build`!
3. **Direct custom-parser `DSL` types remain first-class:**
   - Languages whose parsing is better served by a dedicated parser than a CFG/PEG `Grammar` — such as `Regex` (`regex_syntax`), `Sh` (POSIX word/quoting rules), `Path`, `URL`, `DateTime`, `Complex`/`Quaternion`, or future `C{...}` FFI blocks — simply leave `grammar()` as `None` and implement `parse` (plus optional `scan_end` and `highlight`) directly.
   - Both grammar-backed and custom-parser `DSL` types share the **exact same** outer `Type{...}` 3-stage smart lexer, 4-step compile-time handshake, hole scoping, constant folding, `Type.raw` safety gate, and JetLSP semantic token pipeline.

---

## 3. Comparison With Strongest Existing Solutions

| System | Mechanism & Citation | Strengths | Critical Limitations Avoided by Jet's `DSL` Trait |
|---|---|---|---|
| **Swift Macros & Result Builders** | Freestanding expression macros (`#Predicate`, `#URL("...")`, SE-0382 / SE-0389) + `@resultBuilder` (SE-0289, SwiftUI) | Strong typechecking of expanded AST; IDE diagnostics via `SwiftSyntax` | Freestanding macros still require quoted strings (`#URL("...")`) or valid Swift token trees; macro expansion launches an external compiler plugin binary (IPC + slow cold builds); `@resultBuilder` cannot parse foreign syntax like SQL/Regex/HTML. |
| **Rust Proc-Macros (`sqlx::query!`, `quote!`, `html!`)** | `proc_macro::TokenStream` (Rust Reference §18.4, `dtolnay/syn`, `sqlx`) | Unquoted token-tree syntax (`html! { <div>{x}</div> }`); compile-time validation & zero runtime parse cost | Rust's lexer rejects non-Rust tokens inside `TokenStream` (unbalanced quotes, SQL `'str'` single-quoted strings, regex `\d+`, CSS `#fff` / `10px`, shell flags `--foo`); proc-macros compile to separate host dylibs (huge cold build cost) and break rust-analyzer semantic highlighting / formatting unless hardcoded. |
| **Elixir Sigils (`~r/.../`, `~H"""..."""`)** | `sigil_<letter>/2` macros (Elixir Getting Started / `Phoenix.Component.~H`) | Flexible delimiters (`~r/.../`, `~r{...}`, `~H"""..."""`); zero quote escaping; HEEx parses HTML + `{expr}` holes cleanly | Single-letter sigil namespace collides globally (`~r`, `~s`, `~H`, `~p`); dynamically typed holes; no built-in semantic token contract for editors (requires separate TextMate/Tree-sitter grammars per sigil). |
| **Scala 3 String Interpolators** | `StringContext` extension methods + `inline` / Quotes API (`scala.quoted`, SIP-11 / Scala 3 Reference) | Clean `sql"SELECT * FROM t WHERE id = $id"` hole splitting; static typechecking of holes via `inline` macros | Quotes are mandatory (breaking nested quotes in SQL/HTML/Sh); hole syntax `$expr` is fixed by the host lexer (breaking shell `$HOME`, regex `$`, CSS); no unified raw-text token hook for LSP. |
| **Racket `#lang` & Readtables** | Custom reader + hygienic macro expander (`syntax-parse`, Flatt 2012, *Creating Languages in Racket*) | True arbitrary foreign syntax + DrRacket colorer hook (`syntax-color`) | Operates at whole-file `#lang` granularity or mutates global reader state; dynamic by default unless paired with Typed Racket; hard to compose multiple small DSLs inline inside one expression. |
| **Zig `comptime` Parsers** | `comptime` functions over `[]const u8` (`std.fmt.comptimePrint`, Zig Language Reference) | Pure in-language compile-time execution with zero external plugin binaries; zero runtime overhead via constant folding | Strictly operates on quoted string literals (`"..."` / `\\`); cannot splice arbitrary typed host expressions directly inside foreign syntax; errors are `@compileError` strings without sub-literal span mapping or LSP semantic tokens. |

**Why Jet's `DSL` trait improves on all six:**
1. Like **Zig**, `DSL.parse` is ordinary pure Jet evaluated in-compiler (no Rust proc-macro dylibs or Swift plugin IPC).
2. Like **Racket**, the DSL itself owns both parsing and `DSLToken` coloring — so LSP highlighting is automatic, not a separate TextMate grammar.
3. Unlike **Rust's `TokenStream`**, Jet's lazy raw capture does **not** force foreign syntax (`'sql'`, `\d+`, `10px`, `--flag`) through Jet's lexer first.
4. Unlike **Scala/Elixir**, the DSL type name itself (`SQL`, `HTML`, `Regex`, `Complex`, `C`) is the namespace — no global single-letter sigil collisions, and the DSL chooses its own hole delimiter syntax (so `Regex{[a-z]{2,4}}` and `HTML{<style>a{color:red}</style>}` never fight Jet's `{` interpolation).

---

## 4. Adversarial Attack on Every Claim and Edge Case

### 4.1 Attack 1: Unbalanced Braces & String/Comment Braces Inside `Type{...}`
- **Attack:** Consider `SQL{ SELECT '}' FROM t }`, `Regex{ [}] }`, `Sh{ echo "}" }`, `C{ char c = '{'; }`, or `HTML{ <p>Use } here</p> }`. A naive brace-counting scanner sees the `}` inside `'}'` or `[}]` and closes `Type{...}` prematurely! Conversely, if a language-agnostic parser tries to guess at `'`/`"`/`//` strings, then `SQL{ SELECT 'it''s' }` or `HTML{ <p>don't</p> }` (apostrophe in prose!) or `URL{ https://example.com }` (`//` looking like a comment!) breaks!
- **Resolution (3-stage smart lexer invariant):**
  1. **Stage 1 (99% — pure balanced-brace capture):** The syntax-only parser performs strictly pure `{`/`}` nesting counts with ZERO ad-hoc quote/comment heuristics, so HTML apostrophes (`<p>it's</p>`), URLs (`https://...`), CSS blocks, and regex quantifiers `{1,32}` never corrupt scanning.
  2. **Stage 2 (99.9% — grammar-aware `scan_end(source, start) -> Int`):** Once Sema/imports resolve `Type` to a `DSL` implementation providing `scan_end` (auto-generated from `Grammar` or supplied by the `DSL` impl for `Regex`, `Sh`, `SQL`, `C`), the compiler re-scans from the opening `{` using that language's *actual* lexical rules (SQL `'...'`, Regex `[...]` & `\}`/`\{`, Shell `"..."`/`'...'`, C strings/comments). As a result, `Regex{ [}] }`, `Sh{ echo "}" }`, `SQL{ SELECT '}' FROM t }`, and `C{ char c = '{'; }` all parse cleanly with **ZERO raw fence**!
  3. **Stage 3 (0.1% — backtick raw fence *inside* `Type{}`):** For mathematically ambiguous bare `}` in unquoted free text (such as `HTML{ <p>Use } here</p> }`), Jet reuses its existing backtick raw fence *inside* `Type{}`: `` HTML{ `<p>Use } here</p>` } `` (or multi-backtick `` HTML{ ``<p>Code `}` here</p>`` } ``). Outer syntax ALWAYS stays `Type{ ... }`.
  4. If scanning hits EOF or an unmatched brace inside `Type{...}`, the diagnostic explicitly suggests the Stage 3 backtick raw fence inside `Type{}` (`` Type{ `...` } ``).

### 4.2 Attack 2: Struct Literal vs `DSL` Literal Ambiguity in the Parser (HIGHEST RISK!)
- **Attack:** Jet's parser runs *before* name/trait resolution. In `Point{x: 1, y: 2}`, `Complex{real: 1.0, imaginary: 2.0}`, `Complex{3 + 4i}`, `SQL{SELECT * FROM t}`, `Int{b}`, and `if x == Foo{a: 1} { ... }`:
  - How does the parser know whether `Name{...}` is a struct literal, a numeric constructor, or a `DSL` literal?
  - What about `if value == Complex{3 + 4i} { ... }` — remember Jet's notorious `T{...}`-in-condition brace collision (`if Int{b} < 128 {`)?
  - What about a **typo** inside a real struct literal (`Point{x: 1, y = 2}`) — if the parser silently falls back to `TypedLitBody.DSL`, will a struct syntax error turn into a confusing "Point does not implement DSL" error?!
  - What about a type that is **both** a struct AND implements `DSL` (like `Complex: struct { real: Float, imaginary: Float }` implementing `DSL`)? Both `Complex{real: 1.0, imaginary: 2.0}` (struct literal) and `Complex{3 + 4i}` (DSL literal) could be written!
- **Resolution (strict, unambiguous rules):**
  1. **Parser dual-capture with error preservation:**
     - On Stage 3 fenced `` Type{ `...` } `` (or multi-backtick `` Type{ ``...`` } ``): **unambiguously a `DSL` literal** (`TypedLitBody.DSL{raw_span, fenced: true}`). Never parsed as a struct literal.
     - On Stage 1 `Type{...}`:
       - The parser FIRST captures the opening `{` offset and the balanced-brace slice `raw_span` between `{` and `}` (always O(n), never backtracks past matching `}`).
       - Then the parser attempts ordinary struct/element/value parsing *within* `raw_span`, recording `(parsed_body, parse_diagnostics)` without aborting the outer expression.
       - Every `Expr.TypedLit` carries `raw_span: Span?` (plus `open_brace: Int`) in addition to `body`.
  2. **Sema resolution rule (clean, zero ambiguity, great errors):**
     - If `head` **implements `DSL`**: Sema ALWAYS uses the `DSL` handshake (invoking Stage 2 `scan_end` when needed, then Steps 2–4 on `raw_span`, discarding any inner Jet-parser diagnostics from the speculative struct parse!).
       - *Consequence for `Complex`/`Quaternion`*: Since `Complex` implements `DSL`, `Complex{3 + 4i}` is a DSL literal; named field construction uses `Complex.from_parts(real: 1.0, imaginary: 2.0)` (or `Complex.new(1.0, 2.0)`), OR `Complex.parse` itself accepts `real: 1.0, imaginary: 2.0` if desired — **there is never silent ambiguity between struct syntax and DSL syntax for a `DSL` type**! (Better: keep struct field construction on `Complex.new` / `from_parts` and prohibit struct-literal fallback on `DSL` types so every `Complex{...}` has one unambiguous meaning!)
     - If `head` **does NOT implement `DSL`**: Sema uses the speculative struct/element/value `parsed_body` and surfaces its exact original Jet `parse_diagnostics`! So a typo in `Point{x: 1, y = 2}` STILL produces the exact struct-literal parse error — NEVER "Point does not implement DSL"!
  3. **Condition brace rule (`if` / `loop`):**
     - `Type{...}` in conditions is parsed identically to existing `StructLit`/`TypedLit` rules (note: fixing `T{...}` in `if`/`loop` conditions via parser lookahead when `{` follows a `Type` head with no intervening whitespace — `Complex{3 + 4i}` vs `if cond {` — benefits both `DSL` and `Int{x}`!).

### 4.3 Attack 3: Nested DSLs and Hole-Delimiter Collisions
- **Attack:** What happens with:
  1. `HTML{<style>.btn { color: red; }</style><div>{user.name}</div>}` — CSS uses `{ ... }` natively!
  2. `HTML{<div>{SQL{SELECT name FROM users WHERE id = {id}}}</div>}` — a DSL nested inside a Jet hole of another DSL!
  3. `Regex{[a-z]{2,4}}` — `{2,4}` is a regex quantifier, NOT a Jet hole!
- **Resolution:**
  - Because **Step 2 (`Type.parse(raw)`)** owns hole detection (NOT the host Jet lexer!), each DSL applies its *own* grammar:
    - `Regex.parse` emits **zero holes** for `{2,4}` (regex patterns are pure syntax, or only interpolate explicit typed slots if opted in).
    - `HTML.parse` understands `<style>` / `<script>` raw-text elements (HTML5 spec §13.2.5.14) and treats `{ color: red; }` inside `<style>` as CSS text, while treating `{user.name}` in element/attribute context as a Jet hole!
    - For nested DSLs (`HTML{<div>{SQL{...}}</div>}`), `HTML.parse` balances `{` and `}` inside a hole span, emitting `DSLHoleSpec{span: "SQL{SELECT ... WHERE id = {id}}"}`. Step 3 passes that slice to `jet_parser` + Sema, which recursively runs the exact same 4-step `DSL` handshake on `SQL{...}` with exact composed source byte offsets! No special nesting machinery is needed!

### 4.4 Attack 4: LSP Semantic Tokens Latency & Incomplete Typing
- **Attack:** While typing `SQL{SELECT * FROM us|}` (incomplete query, keystroke every 50ms), if LSP runs full `#run SQL.parse(raw)` on every keystroke, will it lag or lose all highlighting the moment the query has a syntax error?
- **Resolution:**
  1. **Content-addressed parse memoization:** Cache `Type.parse(raw)` in `JetDriver`/`JetLSP` keyed by `(type_identity, blake3/sha256(raw))`. Typing outside a DSL literal has **0 µs** cost (100% cache hit).
  2. **Error-recovering `DSLParseResult` with partial tokens:** Return `DSLParseResult{shape: Shape?, holes: [DSLHoleSpec<Slot>], tokens: [DSLToken], errors: [DSLError]}` instead of a single-error `Result`. A single syntax error on line 40 of a 50-line SQL query no longer wipes out semantic highlighting for lines 1–39, and `SQL.parse` / `HTML.parse` can emit *multiple* diagnostics while preserving full semantic highlighting on valid prefixes mid-keystroke!
  3. **Core DSL fast-path execution:** Built-in Core `DSL` parsers (`SQL`, `HTML`, `Sh`, `Regex`, `Path`, `URL`, `DateTime`, `Grammar`, `Complex`, `Quaternion`) and `GrammarPlan`-backed scanners/parsers run as compiled native code inside `jet` (not interpreted AST), keeping parse latency < 0.05 ms per literal even on large queries.

### 4.5 Attack 5: `jet fmt` Preservation & Hole Formatting
- **Attack:** `jet fmt` runs syntactically (without Sema / `#run Type.parse`), so it does NOT know which `{...}` inside `HTML{...}` or `Regex{...}` are Jet holes vs foreign syntax! If `jet fmt` tries to reformat `{...}` inside `TypedLitBody.DSL`, it will corrupt `Regex{[a-z]{2,4}}` or CSS!
- **Resolution:**
  - `jet fmt` MUST treat the interior of `Type{...}` (when `TypedLitBody.DSL`, whether Stage 1 balanced, Stage 2 grammar-scanned, or Stage 3 backtick-fenced `` Type{ `...` } ``) as **opaque verbatim text** — never rewriting whitespace, quotes, backticks, or braces inside it, and normalizing only the outer delimiter spacing (`Type{...}` with zero space between `Type` and `{`) and multiline closing-delimiter alignment (identical to `"""..."""`).
  - For single-brace `Type{...}` that parsed cleanly as a struct/collection literal (`Point{x: 1, y: 2}`), `jet fmt` formats it normally; for `TypedLitBody.DSL`, `jet fmt` preserves the raw slice byte-for-byte. (Caveat: if a `DSL` literal happens to look like valid Jet expression syntax, e.g. `Path{a/b}`, `a / b` WOULD add spaces around `/` if `jet fmt` treated it as a Jet `Binary(Div)`! **CRITICAL CATCH!**)
  - **Fix for the `Path{a/b}` formatter trap:** `jet fmt` MUST preserve `raw_span` verbatim on ANY `TypedLitBody.Value` / `TypedLitBody.DSL` whose head is a nominal type (e.g., `Path{a/b}`, `URL{https://a/b}`, `Complex{3 + 4i}`), formatting only `TypedLitBody.Fields` (`Point{x: 1, y: 2}`), `TypedLitBody.Elements` (`[Int]{1, 2}`), and `TypedLitBody.Entries` (`[String:Int]{"a": 1}`)! That guarantees `jet fmt` NEVER turns `Path{src/main.jet}` into `Path{src / main.jet}` even without running Sema!

### 4.6 Attack 6: Cold 30M LOC/s Compile Speed Budget
- **Attack:** Invoking the comptime evaluator (`JetEval`) on thousands of `Path{...}`, `SQL{...}`, `HTML{...}`, `Complex{...}` literals during a cold build could blow the compile-time budget.
- **Resolution:**
  1. **Zero-cost fast path for Core DSLs:** The compiler binary already links compiled native implementations of Core's `DSL.scan_end`/`DSL.parse` functions and `GrammarPlan` engine; Sema dispatches Core `DSL` types directly to native compiled code (microseconds per literal, ~100x faster than tree-walking `JetEval`), reserving `JetEval` for user-defined `DSL` types.
  2. **Content-addressed memoization + batching:** Memoize `(type_identity, raw_bytes)` across the compilation unit and store compiled `shape` blobs in `ArtifactStore` so incremental builds never re-run unchanged DSL parses.
  3. **No regex/SQL compilation duplication:** For `Regex{...}` and `SQL{...}`, `shape` carries the pre-parsed/pre-validated structure directly into IR constants so runtime startup skips re-parsing.

### 4.7 Attack 7: Comptime, Native, and Web/WASM Parity
- **Attack:** A `DSL` literal inside `#run`, inside a native x64 binary, and inside a Web/WASM bundle (`HTML{...}` in `#Target(Web)`) must produce identical values and diagnostics.
- **Resolution:**
  - `DSL.scan_end`, `DSL.parse`, and `DSL.accepts` are strictly pure (`-[]>`), host-independent, and deterministic (`Jet.DSLMethodNotPure` if any effect is declared).
  - Step 4 lowers to ordinary `Type.build(CONST_SHAPE, holes)` IR — identical across x64, WASM, and `JetEval`, with zero target-specific codegen branches.
  - Because `Shape` must be serializable across the compile-time -> runtime boundary (constant folding & IR data emission), Sema enforces that `Shape` is a comptime-serializable value type (primitives, `String`, `[T]`, structs/enums thereof — no raw pointers, handles, or closures), checked by `OwnedTraitContracts.jet`.

### 4.8 Attack 8: Deleting `i`/`j`/`k` Unit Suffixes and Quoted `Type{"..."}` Shims
- **Attack:** Removing `i`/`j`/`k` from `Sema/Expressions/Literals.jet` and `Type{"..."}` from `Constructors.jet` will touch existing tests, examples, and Core modules. Should we keep quoted `Type{"..."}` as a deprecation shim?
- **Resolution (binding no-shim rule):**
  - **NO shims, NO dual syntax.** Keeping `SQL{"..."}` alongside `SQL{...}` would permanently confuse authors about whether outer quotes are part of the SQL or delimiters, and keeping `3 + 4i` outside `Complex{3 + 4i}` keeps `i`/`j`/`k` polluted as magic compiler suffixes forever.
  - Execute a clean, atomic cutover: migrate every Core/Compiler/Examples/Tests site from `Type{"..."}` to `Type{...}` (using Stage 3 `` Type{ `...` } `` only for the rare ambiguous free-text `}`) and from bare `3 + 4i` to `Complex{3 + 4i}` / `Quaternion{...}`, and emit dedicated retired-syntax diagnostics pointing straight to the new form (`Jet.RetiredQuotedCheckedText` -> "write `Type{...}` without outer quotes").

---

## 5. Verdict

**APPROVE WITH FOUR MANDATORY DESIGN AMENDMENTS:**

1. **Error-recovering `DSLParseResult` instead of single-error `Result`:** Change `DSL.parse` to return `DSLParseResult<Shape, Slot>` carrying `{shape: Shape?, holes: [DSLHoleSpec<Slot>], tokens: [DSLToken], errors: [DSLError]}` so multi-error diagnostics and partial LSP semantic highlighting survive broken mid-keystroke edits.
2. **Dual-capture parser + `DSL`-owns-all-`Type{...}` Sema rule + verbatim `jet fmt` on `TypedLitBody.Value`/`DSL`:** Eliminates parser-level ambiguity with struct literals (`Point{x: 1}`) without sacrificing struct syntax error quality, and prevents `jet fmt` from mangling `Path{src/main.jet}` into `Path{src / main.jet}` without Sema.
3. **Always-outer `Type{...}` + 3-stage smart lexer + comptime-serializable `Shape` contract + native Core fast path:** Stage 1 balanced capture (99%) + Stage 2 grammar-aware `scan_end(source, start) -> Int` (99.9%, handling `SQL{ SELECT '}' FROM t }`, `Regex{ [}] }`, `Sh{ echo "}" }` with zero fence) + Stage 3 Jet backtick raw fence *inside* `Type{}` (`` HTML{ `<p>Use } here</p>` } `` for the 0.1% ambiguous free-text `}`), plus zero-overhead constant folding for `Complex`/`Quaternion`/`Path`/`URL`/`DateTime`/`Grammar` and preservation of the cold compile-speed budget.
4. **Full `Grammar` (#7036) unification:** `Grammar` itself implements `DSL` (so grammars are written unquoted as `SQLGrammar: Grammar{ ... }`), and any `DSL` type may provide `grammar()` returning a `Grammar` so the compiler/Prelude derives `scan_end`, `parse`, `HOLE<slot=...>` extraction, exact-span diagnostics, LSP Semantic Tokens `highlight`, and optional `format` automatically from `GrammarPlan` — leaving the author to write only `accepts`, `encode_hole`, and `build` — while custom-parser types (`Regex`, `Sh`, `Path`, `Complex`, `C`) omit `grammar()` and supply custom `scan_end`/`parse`/`highlight` directly.

With these four amendments, the unified `DSL` trait is ready for implementation in waves (3-Stage Smart Lexer & Parser/AST -> Sema/Registry/Comptime -> `Grammar` + `GrammarPlan` default backing & Core impls + `i`/`j`/`k` removal -> Formatter & LSP Semantic Tokens -> Docs/Examples/Tests cutover).

---

## 6. Complete Binding Cutover List

Every file, registry, snapshot, Core impl, doc, and shim deletion required to execute the full cutover with zero leftover `CheckedText` or `i`/`j`/`k` shims:

### A. Prelude, Core Trait, and Registries
1. `Compiler/Prelude/Core/prelude.jet` — replace `CheckedText` (lines 73-82) with `DSL` trait (`DSLHoleSpec`, `DSLToken`, `DSLError`, `DSLParseResult`, `DSL` including optional `grammar()`, `scan_end()`, `highlight()`, `format()`).
2. `Compiler/Prelude/Traits.jet` & `Compiler/Prelude/Diagnostics.jet` — replace `CheckedText` trait/diagnostic bindings with `DSL` equivalents.
3. `Core/Prelude/Prelude.jet` — replace `Checked<Shape, Slot>` (lines 386-410) with `DSLHoleSpec`, `DSLToken`, `DSLError`, `DSLParseResult`, keeping `TextSlot`, and provide `GrammarPlan`-backed default `scan_end` / `parse` / `highlight` / `HOLE<slot=...>` helpers when `grammar()` is present.
4. `Compiler/JetFoundation/Source/Registry/OwnedTraits.jet` (lines 46, 133, 154) & `OwnedTraitRows.jet` (line 39) — replace `OwnedContract.CheckedText` with `OwnedContract.DSL` (`grammar`, `scan_end`, `parse`, `highlight`, `format`, `accepts`, `encode_hole`, `build`).
5. `Compiler/JetFoundation/Source/Registry/DiagnosticRows.jet` — evolve/retire `Jet.RuntimeStringAsCheckedText`, `Jet.CheckedTextOutsideUnsafe`, `Jet.CheckedTextRejected`, `Jet.CheckedTextHoleSlot` to `DSL` equivalents + add retired-form diagnostic for quoted `Type{"..."}` and unbalanced free-text `}` hint suggesting Stage 3 backtick fence `` Type{ `...` } ``.
6. `Compiler/JetFoundation/Tests/Registry/OwnedTraits.jet` — update owned-trait contract tests for `DSL`.
7. `Compiler/JetSemIndex/Source/SemIndex/Symbols.jet` — update `CheckedText` symbol docs to `DSL`.

### B. Lexer, AST, Parser, and Formatter
8. `Compiler/JetLexer/Source/Lexer/{Tokens,Scan,Payload}.jet` — support Stage 3 backtick raw fence recognition inside `Type{ `...` }` / `Type{ ``...`` }` and exact raw-span byte tracking.
9. `Compiler/JetFoundation/Source/AST/Expressions.jet` (lines 450-457) — add `TypedLitBody.DSL(raw_span: Span, fenced: Bool)` and attach `raw_span: Span?` (plus opening `{` offset for Stage 2 rescan) to `Expr.TypedLit` for dual-capture.
10. `Compiler/JetParser/Source/Parser/{Expressions,Statements}.jet` — implement Stage 1 lazy balanced capture for `Type{...}` (retaining speculative struct/element parse + diagnostics), Stage 2 `scan_end` rescan re-entry hook, and Stage 3 backtick raw fence capture inside `Type{...}`, plus helpful EOF/unbalanced-brace error suggesting `` Type{ `...` } ``.
11. `Compiler/JetParser/Source/Formatter/Expressions.jet` — format `TypedLitBody.DSL` and nominal `TypedLitBody.Value` verbatim from `raw_span` (never adding spaces inside `Path{a/b}` or touching embedded syntax), preserving outer `Type{...}` and Stage 3 backtick fences and multiline alignment (with optional opt-in `format` hook for grammar-backed DSLs).
12. `Compiler/JetParser/Tests/Parser/TextPrefixes.jet` (and `Statements03.jet`, `State02.jet`) — update parser tests for `DSL` trait wording and all 3 smart-lexer stages.

### C. Sema, Comptime, Driver, and Shim Deletions
13. `Compiler/JetSema/Source/Sema/Registration/{Items,OwnedTraitContracts}.jet` — replace `sema_owned_check_checked_text` with `sema_owned_check_dsl` (validating pure `scan_end`/`parse` or `grammar()` backing, comptime-serializable `Shape`, optional `accepts`/`highlight`/`format`, `encode_hole`, `build`).
14. `Compiler/JetSema/Source/Sema/Expressions/Constructors.jet` (lines 1710-2200) — replace `sema_expression_checked_text_*` with the 3-stage smart lexer rescan + 4-step `DSL` handshake (including Stage 2 `scan_end(source, start) -> Int`, Step 2 `#run Type.parse(raw)` or `GrammarPlan` execution + `HOLE<slot=...>` extraction + offset remapping + `DSLToken` recording, Step 3 hole sub-parsing/typechecking in enclosing scope + `accepts`/`encode_hole`, Step 4 `Type.build(shape, holes)` + zero-hole constant folding); **delete quoted `Type{"..."}` shim** and **delete hardcoded `Regex{"..."}` special case**.
15. `Compiler/JetSema/Source/Sema/Expressions/{Literals,NumberNames}.jet` — **delete hardcoded `i`/`j`/`k` imaginary and quaternion unit-suffix shims** (`Literals.jet:204-236`) and remove `Complex`/`Quaternion` special-case suffix branches.
16. `Compiler/JetSema/Source/Sema/{ComptimeItems,ComptimePrecheck,ComptimeFunctions,BodyPacketCodec,GateLedger,Diagnostics,Scopes,TypeRelations,Effects/Declarations,Effects/Checks}.jet` — update `CheckedText` references to `DSL`, serialize `DSLToken` tables onto checked module outputs for LSP, and wire native Core `DSL.scan_end` / `DSL.parse` / `GrammarPlan` fast paths.
17. `Compiler/JetDriver/Source/Driver/{Loader,CoreReach,Pipeline,TargetProviders}.jet` — update `CheckedText` reachability/target-provider checks to `DSL` and memoize `(type_identity, raw_hash)` parse results.

### D. Core Library `DSL` Implementations
18. `Core/Grammar/Grammar.jet:61` — migrate `impl Grammar.CheckedText` -> `impl Grammar.DSL` (unquoted `SQLGrammar: Grammar{ ... }` + `GrammarPlan` default `scan_end`, `parse`, `HOLE<slot=...>`, diagnostics, `highlight`, and optional `format` engine for grammar-backed `DSL` types).
19. `Core/DB/DB.jet:758` — migrate `impl SQL.CheckedText` -> `impl SQL.DSL` (backed by `SQLGrammar` via `grammar()`, auto-deriving `scan_end` so `SQL{ SELECT '}' FROM t }` works with zero fence, authoring only `accepts`, `encode_hole`, and `build`).
20. `Core/Text/HTML.jet:154` — migrate `impl HTML.CheckedText` -> `impl HTML.DSL` (grammar-backed or HTML5 tag/attribute/rawtext `<style>`/`<script>` parser + HTML semantic tokens; Stage 3 `` HTML{ `<p>Use } here</p>` } `` for bare `}` in free text).
21. `Core/Process/Process.jet:162` — migrate `impl Sh.CheckedText` -> `impl Sh.DSL` (custom `scan_end`/`parse`/`highlight` so `Sh{ echo "}" }` works with zero fence).
22. `Core/Regex/Regex.jet:102` — add `impl Regex.DSL` (custom `scan_end`/`parse`/`highlight` wrapping `regex_syntax.regex_parse_ast` so `Regex{ [}] }` works with zero fence, deleting compiler special case).
23. `Core/Files/Files.jet:79` — migrate `impl Path.CheckedText` -> `impl Path.DSL` (custom `parse`).
24. `Core/Net/URL.jet:185` — migrate `impl URL.CheckedText` -> `impl URL.DSL`.
25. `Core/Time/Time.jet:1174` — migrate `impl DateTime.CheckedText` -> `impl DateTime.DSL`.
26. `Core/Math/Math.jet:41322` — add `impl Complex.DSL`, `impl Complex32.DSL`, and `impl Quaternion.DSL` supporting `Complex{3 + 4i}` and `Quaternion{1 + 2i - 3j + 4k}` with zero-overhead comptime folding.
27. Future FFI anchor (`Core/FFI/` or `Compiler/JetSema/Source/Sema/Foreign*`) — document `C{...}` as the exact same custom-parser `DSL` trait contract (`scan_end` honoring C strings/comments so `C{ char c = '}'; }` needs zero fence).

### E. JetLSP Semantic Tokens
28. `Compiler/JetLSP/Source/LSP/Tokens.jet` — consume checked `DSLToken` spans emitted by Step 2 (both `GrammarPlan`-derived and custom `highlight`/`parse` tokens, including partial tokens on `DSLError`), merging them cleanly with host Jet semantic tokens for embedded hole expressions.

### F. Tests, Examples, Snapshots, and Documentation
29. `Core/DB/Tests/SQLGrammar.jet` and all `Tests/Cases/`, `Tests/UI/`, `Tests/Run/`, `Compiler/JetSema/Tests/NumericTypesAndLiterals.jet`, `Examples/Types/Traits/UserCheckedTextShape.jet` — migrate every `SQL{"..."}`, `HTML{"..."}`, `Sh{"..."}`, `Regex{"..."}`, `Path{"..."}`, `URL{"..."}`, `DateTime{"..."}`, `Grammar{"..."}`, and bare `3 + 4i` literal to always-outer `Type{...}` (plus dedicated tests for Stage 1 balanced braces, Stage 2 `SQL{ SELECT '}' FROM t }` / `Regex{ [}] }` / `Sh{ echo "}" }`, Stage 3 `` HTML{ `<p>Use } here</p>` } ``, and a grammar-backed user `DSL` exercising `Grammar{...}` + `HOLE<slot=...>` + `accepts`/`encode_hole`/`build`), and update UI diagnostic snapshots.
30. `Docs/Spec/{spec,safety,syntax-decisions,core-library-native-contract}.md` — replace `CheckedText` and `i`/`j`/`k` suffix sections with the unified `DSL` trait + `Grammar` unification + 3-stage smart lexer `Type{...}` specification.
31. `Docs/Site/` diagnostic pages — regenerate `Jet.DSLRejected`, `Jet.DSLHoleSlot`, `Jet.DSLOutsideUnsafe`, `Jet.RuntimeStringAsDSL` pages.
