# Jet comment system: a greenfield design

Status: proposal, 2026-11-30. It describes a design and changes nothing. It
reopens D-COMMENT-SIGIL1=A ("keep //", ratified 2026-11-05;
`Docs/Spec/syntax-decisions.md:243`). Jet facts come from the dev tree at
`3f97cf9054b`. Background: [Comments across programming
languages](../Research/2026-11-30-comments-across-languages.md), cited as
"Research §n".

Evidence tags: **[E]** measured or published evidence; **[F]** familiarity,
used where evidence is ambiguous or missing; **[J]** design judgment with no
evidence either way.

One limit applies throughout. The research found no study that measured how
comment *syntax* (delimiters, nesting) affects errors or comprehension
(Research §5.4). Every sigil choice below therefore rests on familiarity,
lexer safety and counts from Jet's own code, not on a readability experiment.

## 1. Recommendation

Use `--` as Jet's only comment opener, `---` for doc comments, and `-->` for
a result that `jet test` checks. Drop block comments. `//` becomes floored
integer division in place of `/%`; `%` stays the floored modulo; the
truncated remainder `%%` becomes the method `a.rem(b)`.

Anything a tool must obey is a marker, as Jet already does with `#Allow`,
`#Off` and `#Todo`. TODO tags and license headers stay plain comment text,
because outside tools read them as text. The lexer already rejects
bidirectional control characters (E0088); the spec should say so.

This is the pairing Lua 5.4 ships: `--` comments, `//` floor division, and a
floored `%` (Lua 5.4 manual §3.1, §3.4.1). With `//` taken by division and
`#` by markers, `--` is the most familiar opener left: SQL alone is used by
51% of 2024 Stack Overflow survey respondents [E]. The cost is real:
C-family readers lose the `//` comment they know best (§14).

## 2. The whole proposal on one screen

```jet
-- SPDX-License-Identifier: Apache-2.0

--- Whole-number helpers.

--- Counts the pages that `total` rows need at `size` rows a page.
---
--- Rounds up; see [tail] for a remainder.
---
--- ```jet
--- pages(10, 3)  --> 4
--- pages(9, 3)   --> 3
--- ```
pages: fn(total: Int, size: Int) -> Int {
    -(-total // size)                 -- floored division of the negation rounds up
}

--- The truncated remainder of a fixed-width division; its sign follows `n`.
tail: fn(n: I32, d: I32) -> I32 { n.rem(d) }

run: fn() {
    -- a comment on its own line
    print(pages(10, 3))               -- a trailing comment: two spaces, then `-- `
    print(-7 // 2)                    -- -4: `//` floors
    print(-7 % 2)                     -- 1: `%` is the matching floored modulo
    #Off print(debug_state())         -- switched off, still parsed and type-checked
    -- TODO(owner): cache the count
    ------------------------------    -- four or more dashes: a plain comment
}
```

The first line is a license header (plain comment). The first `---` block of
`module.jet` is the module doc.

| Spelling | Meaning | Replaces |
|---|---|---|
| `-- text` | line comment, to end of line | `// text` |
| `--- text` | doc comment for the next item; Markdown that reads as plain text | `/// text` |
| `---- …` | plain comment (dividers, banners) | `////` |
| `EXPR  --> VALUE` | result claim, checked by `jet test` in doc examples | `EXPR // => VALUE` |
| `--` + any other character | lexer error, reserved for future comment kinds | (new) |
| (none) | no block comment | nesting `/* … */` |
| `a // b`, `a //= b` | floored integer division | `/%`, `/%=` |
| `a % b`, `a %= b` | floored modulo | unchanged |
| `a.rem(b)` | truncated remainder | `%%`, `%%=` |
| `#Allow`, `#Off`, `#Todo`, `#Doc` | tool directives are markers, never comments | unchanged |

## 3. Line comments: `--`

**Proposal.** `--` starts a comment that runs to the end of the line. The
character after `--` must be a space, the line end, `-` or `>`; anything else
is a lexer error reserved for future comment kinds. Away from the start of a
line, `--` must follow whitespace. `jet fmt` writes two spaces before a
trailing comment, as today (probe c01,
`Docs/Research/Assets/20261104CommentSigil/Probes/out.txt:125`).

```jet
limit: 40          -- rows per page
x: a - -b          -- minus negative b needs the space
```

**Why.**

- [E] Line comments carry the corpus: 208,842 line comments against 24 block
  comments, and 99.4% of line comments sit on their own line (Appendix B).
- [F] 2024 Stack Overflow survey, all respondents (shares overlap; do not
  add): `//` languages include JavaScript 62.3%, TypeScript 38.5%, Java 30.3%;
  `#` Python 51%, Bash 33.9%; `--` SQL 51%, Lua 6.2%, Haskell 2%, Ada 0.9%;
  `%` MATLAB 4%, Erlang 0.9%; `;` Assembly 5.4%, Lisp 1.5%. With `//` and `#`
  taken, `--` is next.
- [E] No `--` token exists, and tracked `.jet` code contains `--` zero times
  outside strings and comments (Appendix B). In Haskell `-->` is an operator,
  not a comment (Research §2.3); requiring a space after `--` avoids that, and
  makes `a--b` an error instead of a silent comment.
- [J] Two hyphens are a light, horizontal prefix on about 219,000 comment
  lines, lighter than `//` or `%`. Judgment, not measurement.

**Rejected.**

- `//`: wanted for division. Both meanings at once is today's trap: `7 // 2`
  compiles and silently keeps 7 (probe c11).
- `#`: reserved for markers; see the addendum.
- `%`: low familiarity, dense glyph, displaces modulo (§11).
- `;`: the statement separator (`CoreSurface.jet:227`).
- `!` or `'`: `!` is logical not and fallible (`MathLayout.jet:470`,
  `CoreSurface.jet:434`); `'` reads as a quote.

## 4. No block comments

**Proposal.** Remove `/* … */`. Comment out code line by line with the
editor toggle, or with `#Off <stmt>`, which parses and type-checks the
statement and emits no code (`CoreSurface.jet:163-166`), so it cannot rot.
Line comments nest trivially: `-- -- old note`.

```jet
-- print(old_path(rows))       invisible to the compiler
#Off print(old_path(rows))     still has to compile
```

**Why.**

- [E] Block comments are 24 of about 209,000 comments; 20 are in Tests and 5
  are nested (Appendix B).
- [E] Zig drops multiline comments so "each line can be tokenized
  independently" (Research §2.2). That suits the chunked lexer and editor
  highlighting, and retires E0002, the unbalanced block comment
  (spec.md:70-72).
- [E] Wrapping a region breaks at the first `*/` inside it unless comments
  nest, and nesting brings back string-content hazards (Research §2.9).
- [E] The published Trojan Source examples hide code inside `/* … */`
  (Research §2.6).
- [E] Ada, Python and Zig ship line comments only (Research §2.1).

**Cost.** No comment inside an expression such as `f(a, /* why */ b)`; use a
trailing comment or a named argument.

**Rejected.**

- Keep nesting `/* */`: 24 uses, and it keeps E0002 and multi-line lexer
  state.
- Lua `--[[ ]]`: same state. `--[` stays reserved, so it can come later.
- Haskell `{- -}`: crowds the `{{`/`}}` block delimiters
  (`CoreSurface.jet:200-202`).
- Ruby `=begin`/`=end`: column rules (Research §2.9).

## 5. Doc comments: `---`

**Proposal.**

- Exactly three dashes followed by a space or the line end make a doc
  comment.
- Attachment is unchanged: the `---` lines directly above an item, read up
  past its markers, its `priv` and other comments, until a blank line or code
  (spec.md:314-318).
- The first `---` block at the top of `module.jet` is the module doc
  (spec.md:4675-4676); a `--` license header above it never is.
- A `---` block that documents nothing is an error, as a misplaced doc
  comment is in Zig (Research §3.3); the fix is `--`.
- `core.meta` CommentKind becomes `Line`, `Documentation`, `Result` (today
  `Line`, `Block`, `Documentation`; spec.md:322).

```jet
--- A page of rows, with its position in the full result.
Page: struct {
    --- Zero-based page number.
    index: Int
    rows: [Row]
}
```

**Why.**

- [F] Same pattern as today, where `///` is `//` plus one character. It is
  also Lua's convention: LDoc doc comments "can be started with at least 3
  hyphens" (LDoc manual).
- [E] C#, F#, Rust, Zig and Swift use line-prefix doc comments, which have
  no closing delimiter to mismatch (Research §3.3).
- [J] Jet's attachment rule is already written down, avoiding the guesswork
  in Research §4.6; only the prefix changes.

**Rejected.**

- Haddock `-- |`: two tokens, and `|` is union (`CoreSurface.jet:439`).
- Lua `--[[-- ]]`: needs block comments.
- Docstrings: docs become runtime values; `core.meta` already exposes them
  (Research §3.5).
- `--!` for module docs: `//!` was already migrated to `///` under
  D-COMMENT-SIGIL1; one stray use remains.

## 6. Runnable examples and result claims: `-->`

**Proposal.** A fenced ```` ```jet ```` block in a doc comment stays a
doctest (spec.md:6868-6878; D-TEST4). `EXPR // => VALUE` becomes
`EXPR  --> VALUE`, with the same meaning: exact comparison of the Display
rendering, E2901 on mismatch, `--update-snapshots` to rewrite. Outside a doc
example, `-->` is a comment of kind `Result` (open question §14).

```jet
--- ```jet
--- clamp(12, 0, 10)  --> 10
--- [1, 2, 3].len()    --> 3
--- ```
```

**Why.**

- [E] Python doctest, rustdoc and Elixir doctests make the example the test,
  so it cannot drift (Research §3.7). Drift is real: iComment found 60
  comment-code inconsistencies, 33 of them new bugs (Research §5.3).
- [J] `-->` is one token where today's claim is three (`//`, `=`, `>`), and
  it reads as "gives".

**Rejected.** Keep `// =>`: `//` is division. `--=>`: breaks the next-character
rule. An `#Example` marker: examples are prose for readers first.

## 7. Doc markup

**Proposal.** Doc text is CommonMark that reads well as plain text:
paragraphs, lists, inline code, emphasis, fenced code, and headings such as
`# Errors` (a `#` inside comment text is text). `[name]` links to a Jet name
in scope; `jet doc` resolves and checks it. This keeps S49's "plain prose"
(`CoreSurface.jet:212-213`).

**Why.**

- [E] Java moved Javadoc to Markdown (JEP 467, JDK 23); Swift uses
  Markdown-based markup (Research §3.2, §3.3). Go relies on plain-text
  conventions alone (Research §3.4).
- [J] Doc comments are read in source more than rendered, so the raw form
  must read well. Checked `[name]` links cannot dangle after a rename.

**Rejected.** Javadoc `@tags`: a second syntax inside comments.
reStructuredText: less familiar [F]. Raw HTML: unreadable in source.

## 8. Tool-read text: marker or comment?

The rule: **a comment never changes what a program means.** Docs and `-->`
claims are read by `jet doc` and `jet test`, never by the compiler. Anything
a tool must obey is a marker.

| Need | Decision | Form | Why |
|---|---|---|---|
| Lint suppression | marker (as today) | `#Allow(Jet.Name, "why")`; a missing reason is L3103 (spec.md:4244-4252) | [E] HLint warns its comment controls "are likely to be treated as comments in syntax highlighting, which can lead to them being overlooked" (Research §4.4); Crockford removed JSON comments because people used them "to hold parsing directives" (Research §1.10). |
| Build/compiler directives | marker or fact (as today) | `#if`, `#run`, `#build` (`MathLayout.jet:720-726`, `CoreSurface.jet:140-161`) | [E] Go's `//go:build` is comment text with semantics (Research §4.2). |
| Switch code off | marker | `#Off` (`CoreSurface.jet:163-166`) | Type-checked, so it cannot rot. |
| Unfinished code | marker | `#Todo`, E3011 at run time (spec.md:2379, 2388) | Behavior belongs in code. |
| TODO/FIXME notes | comment tag | `-- TODO(owner): text` | [E] Tags that tools list (Storey et al. 2008); self-admitted debt in 2.4–31% of files (Potdar and Shihab 2014; Research §5.1). No behavior. Jet has 4. |
| License header | comment | `-- SPDX-License-Identifier: …` | [E] SPDX puts the identifier in a comment on the first line that can hold one, and tools check it as text (Linux kernel rules; Research §4.5). The manifest `license` field covers the package (spec.md:9115). 46 files. |
| CLI help text | marker (as today) | `#Doc(text)` (`Compiler/Prelude/Markers.jet:546-553`) | Data, not prose about code. |
| Shebang | launch line (as today) | `#!/usr/bin/env jet` at byte 0 (spec.md:3892-3893) | Fixed by the OS. |

A directive-looking comment such as `-- jet:allow …` has no effect.

**Rejected.** Comment pragmas (above). A `#License` marker: external
scanners would miss it. A `#Task` marker: heavy for a note with no behavior.

## 9. Literate and notebook prose

**Proposal.** Prose-heavy work lives in notebooks: `.jetnb` already has
`"markdown"` cells beside `"jet"` cells
(`Tests/Cases/Notebook/jetnb_cache_merge_ipynb_and_jet_export_never_hide_loss.case:8`).
On export to `.jet`, a markdown cell becomes a block of `--` lines (never
`---`, so prose cannot attach as a doc), and the lost cell boundaries go into
the export's existing loss record (same case, line 15). The spec does not yet
describe markdown-cell export, so this part is new.

**Why.** [E] Jupyter separates Markdown cells from code cells at the
file-format level, so prose is a sibling of code, not a comment inside it
(Research §1.13). [J] One lexer mode for all `.jet` files.

**Rejected.** A literate `.jet` mode (bird tracks, `\begin{code}`): a second
lexer mode. Export as `---`: accidental doc attachment.

## 10. Integer division: `//`, `%` and `%%`

| Today | Proposed | Meaning (unchanged) | Uses today |
|---|---|---|---|
| `a /% b`, `a /%= b` | `a // b`, `a //= b` | floored division: `-7 // 2` is −4 | 2,441 + 34 |
| `a % b`, `a %= b` | same | floored modulo: `-7 % 2` is 1 | 1,680 + 11 |
| `a %% b`, `a %%= b` | `a.rem(b)`, `x = x.rem(b)` | truncated remainder: `(-7).rem(2)` is −1 | 628 + 7 |
| `a / b` | same | exact Fraction on `Int`; truncating on fixed widths | 3,505 |

`//` keeps every rule `/%` has, precedence included (`MathLayout.jet:413`;
spec.md:533-540, 690-691), and `a == (a // b) * b + a % b` holds for nonzero
`b`. On fixed widths, `/` and `.rem` stay the truncating pair
(`MathLayout.jet:421`). The lexer takes the longest match: `//=`, `//`, `/=`,
`/`; no comment opener contains `/` (§12).

**Why.**

- [E][F] Python's `//` floors, and so does Lua's: "the floor of the division
  of its operands" (Lua 5.4 §3.4.1). Python has 51% of survey respondents.
  `/%` already floors, so this is a respelling, not a change of meaning.
- [E] Python, Lua and R pair floored division with floored modulo; R
  guarantees `x == (x %% y) + y * (x %/% y)` with `sign(r) == sign(y)` (R
  `Arithmetic` help page).
- [E] `%%` misleads: R's `%%` is the *floored* modulo, the opposite of
  Jet's. None of the languages checked here (Python, Lua, R, Ada, Haskell)
  spells a truncated remainder `%%`; Ada and Haskell call it `rem`. Ada's
  `A rem B` "has the sign of A" (Ada 2022 RM 4.5.5); Haskell's `quot`/`rem`
  truncate toward zero while `div`/`mod` floor (Haskell 2010 Report, ch. 6).
- [E] Of the 628 `%%` uses, 303 are in Core, mostly crypto byte arithmetic
  on non-negative values (`x %% 256`), where `%` gives the same answer.
- [E] Jet uses integer division about as often as other code does: `/%` 1.4
  per 1,000 code lines, Python's `//` 1.0 (§11).

**Rejected.** Keep `/%`: not the owner's want, and no other language uses it
[F]. `div`/`mod` keywords: words where a glyph suffices. Floor `/` on `Int`:
undoes exact Fractions (spec.md:1858-1864). Keep `%%`: the R trap, and a
fourth division operator.

## 11. Sigil reallocation: %

This section answers the owner's addition and agrees with §10: `%` stays the
floored modulo; only `%%` moves.

**How often `%` is used.**

| Corpus | `%` per 1,000 code lines | `%` share of tokens | `/` per 1,000 lines | Source |
|---|---|---|---|---|
| C: gcc, linux 2.4, mozilla, postgresql + 3 | n/a | 0.02% (`/` 0.06%) | n/a | Jones, *The New C Standard*, Table 912.2 |
| Go 1.26.7 standard library | 0.90 | 0.013% | 2.00 | own count, `go/scanner` |
| Rust, 749 crates | 0.36 | 0.004% | 0.62 | own count |
| Python 3.13 stdlib, arithmetic `%` | ≤ 1.3 | ≤ 0.023% | 2.30 | own count, `tokenize` |
| Jet, all tracked `.jet` | 0.97 | not measured | 2.02 | Appendix B |

In Python, 1,932 of 2,172 `%` tokens follow a string literal (formatting,
not arithmetic). In C, 44.8% of `%` uses take an integer constant on the
right (Jones, Table 1143.2). Everywhere, `%` occurs about once per 1,000
lines: rare, not dead.

| Jet area | Code lines | `%` (+`%=`) | `%%` (+`%%=`) | `/%` (+`/%=`) |
|---|---|---|---|---|
| Core | 274,166 | 202 (+0) | 303 (+3) | 790 (+2) |
| Compiler | 847,294 | 416 (+4) | 67 (+0) | 762 (+10) |
| Examples | 39,189 | 71 (+2) | 4 (+1) | 38 (+2) |
| Tests | 258,930 | 627 (+5) | 144 (+3) | 405 (+9) |
| All tracked (adds Jetpack, Tools, Docs) | 1,737,171 | 1,680 (+11) | 628 (+7) | 2,441 (+34) |

**Candidates.** Every candidate but A collides with `OP_PERCENT`/`%=`
(`MathLayout.jet:417, 500`), `OP_PERCENT_PERCENT`/`%%=`
(`MathLayout.jet:421, 503`) and the rows that list `%` as an element-wise
and hole-table operator (`Spellings.jet:21, 94`).

| Candidate | Value | Lexer fit | Visual fit | Migration |
|---|---|---|---|---|
| A. Keep floored modulo | pairs with `//`, as in Python and Lua | unchanged | unchanged | 0 |
| B. Comment opener (TeX, MATLAB, Erlang) | none beyond `--` | modulo must move first | heaviest glyph on ~219,000 comment lines | ~219,000 lines + 1,691 uses |
| C. Percent literal `50%` | small; `50 / 100` is already an exact Fraction | postfix `%` fights infix `%` unless modulo moves | familiar | 1,691 + a new literal kind |
| D. Format operator `"%d" % x` | none; `{expr}` interpolation exists (spec.md:74-76) | fine | familiar to Python users | 1,691 |
| E. A new meaning for freed `%%` | nothing needs it now | fine | n/a | covered by §10 |

**Verdict: leave `%` alone.** It stays the floored modulo; `%%` moves to
`.rem()` and is left without a new meaning.

## 12. Lexer ambiguity check

Rules used: registry rows `MathLayout.jet:403-447, 489-519`; S6-R
(spec.md:446-453), where a line starting with a binary operator continues
the expression; string and DSL rules (spec.md:73-117). Jet has no regex
literal; `Regex{…}` is a raw DSL body (spec.md:110-117, 194-196).

| Input | Lexes as | Note |
|---|---|---|
| `a // b` | `a`, `//`, `b` | longest match; no comment opener starts with `/` |
| `a //= b` | `a`, `//=`, `b` | `//=` before `/=` |
| `a /// b` | `//`, `/`: parse error | fmt never writes it |
| line starting `// b` | continuation: division | S6-R; today 0 lines start with `/`, `/%` or `%` |
| line starting `- b` | continuation: subtraction | one dash, then a space |
| line starting `-- note` | comment | `--` is never an operator |
| `a--b`, `5--3`, `x-->0` | lexer error | no whitespace before `--` |
| `a -- b` | `a`, then a comment | fmt can offer `a - -b` |
| `a - -b` | minus, unary minus | |
| `--x`, `--[`, `--5` | lexer error (reserved) | next character is not space, `-` or `>` |
| `f(x)  --> 4` | result claim | |
| `->`, `-[IO]>` | arrow, effect arrow | no double dash (`MathLayout.jet:395`; `EffectsSurface.jet:24-26`) |
| `"a -- b // c"` | text | strings hold no comments (spec.md:323-324); same for raw and triple-quoted |
| `"{a // b}"` | division in the hole | a hole is code |
| `"{a -- b}"` | lexer error | a comment would swallow `}"` |
| `URL{https://x/a--b}`, `Regex{a//b}`, `SQL{select 1 -- n}`, `Sh{ls --all}` | raw DSL body text | in SQL, `--` is SQL's own comment |
| `#Allow(Jet.X, "a -- b")` | marker with a string argument | |
| `fn(a, /, b)` (zone `/`, `CoreSurface.jet:384`) | lone `/` | `//` never occurs there |
| `"--watch"` (CLI rows, e.g. `PackageFiles.jet:273`) | text | flags are string data, not tokens |

Registry rows: `COMMENT_PREFIX "--"`, `DOC_COMMENT_PREFIX "---"`, new
`RESULT_COMMENT_PREFIX "-->"`; `OP_SLASH_SLASH "//"` and `OP_SLASH_SLASH_EQ
"//="` replace `OP_SLASH_PERCENT` and `OP_SLASH_PERCENT_EQ`.

## 13. Bidirectional text (Trojan Source)

**Today.** The lexer already rejects literal bidirectional controls
U+202A–U+202E and U+2066–U+2069 anywhere in source with E0088
`Jet.BidiControlInSource` (`Compiler/JetLexer/Source/Lexer/Payload.jet:622-629`;
`Compiler/JetFoundation/Source/Registry/DiagnosticRows.jet:1464-1481`;
`Tests/UI/bidi_control_in_source.jet`). The spec has no rule. The corpus has
0 such characters in comments and 2 in strings (that test and its generated
page).

**Proposal.**

1. Write E0088 into the spec's lexical section, covering comments, all
   string forms and DSL bodies. Trojan Source's authors ask that "language
   specifications should formally disallow" these characters (Research §2.6);
   Rust 1.56.1 added deny-by-default lints, and GCC added `-Wbidi-chars`.
2. Settle how text carries the character on purpose. E0088's fix suggests a
   `[U8]` literal with `\x` escapes, but the spec lists four string escapes
   (spec.md:73-74) while the registry's `ESCAPES` row also has `\r`
   (`MathLayout.jet:453`).
3. Dropping block comments (§4) removes the most-cited carrier.

## 14. Trade-offs and open questions

1. **Reopening D-COMMENT-SIGIL1=A.** The owner ratified "keep //" on
   2026-11-05 and declined a Python-`//` warning. This design reverses that
   and needs a new ballot.
2. **C-family habit.** People from C, Java or JavaScript will type `//` for
   comments. Usually that is a parse error. But a trailing one-word comment
   naming a value in scope, such as `print(n)  // total`, would compile as
   division. A lint for `//` after two spaces (fmt's comment spacing) would
   catch it; the migration converts every existing comment mechanically.
3. **No inline comments** inside expressions.
4. **The space rule** makes `--TODO` an error. That is stricter than Lua;
   fmt can fix it.
5. **`-->` outside doc examples.** Should `jet test` also check it in
   `Examples/` or `#Test` bodies?
6. **`.rem()` naming and reach.** `Core/Math/Math.jet:3462` already has
   `remainder` for `Float` (the IEEE remainder): close name, different
   meaning. `[T#N]` element-wise `%%` (spec.md:1858-1864) needs an
   element-wise `.rem`.
7. **Bidi scope.** Should U+200E, U+200F and U+061C also be errors? E0088
   covers the nine embedding, override and isolate controls.
8. **Directive-looking comments.** Should a lint flag `-- jet:` text?
9. **Migration order.** One rewrite must lex the old syntax and print the
   new: comments first, then `/%`. A plain text rewrite would turn `/%` into
   `//` while `//` still meant a comment.

## 15. Migration list (counts only)

| Place | What changes | Count |
|---|---|---|
| Registry `CoreSurface.jet:209-220` | `COMMENT_PREFIX`, `DOC_COMMENT_PREFIX` respelled; `BLOCK_COMMENT_OPEN`/`CLOSE` removed | 4 rows |
| Registry `MathLayout.jet:413, 421, 498, 503` | `/%`, `/%=` respelled `//`, `//=`; `%%`, `%%=` removed | 4 rows |
| Registry, new | `-->` (the reserved-`--` rule may need one more) | 1–2 rows |
| Generated `SyntaxRegistry.jet:8-18` | follows the registry | 4 constants |
| `.jet` code using the constants (Compiler, Jetpack, Tools, Tests) | `COMMENT_PREFIX` 21 files, `DOC_COMMENT_PREFIX` 8, `BLOCK_COMMENT_OPEN` 8, `BLOCK_COMMENT_CLOSE` 5 | 34 files |
| Quoted literals (Compiler, Tools, Jetpack) | `"//"` 65 in 42 files (some are URLs), `"///"` 4, `"/*"` 9, `"*/"` 9, `"/%"` 9, `"/%="` 6, `"%%"` 8, `"%%="` 4 | review each |
| Lexer | `Scan.jet:22-32`; E0002 at `Payload.jet:1513` retired | 2 files |
| fmt | `Formatter.jet:908, 966`; `Items.jet:1881`; `Statements.jet:1752` | 3 files |
| LSP | `Folding.jet:37` | 1 file |
| `jet doc`, `jet test` | `Docs.jet:238, 264, 641`; `Doctests.jet:64`; the `// =>` parser | 2+ files |
| CLI syntax dictionary | `SyntaxDictionaryData.jet:196-200` | 4 rows |
| Diagnostics | E0002 retired; new errors for the `--` rules, a stray doc comment, a comment in a hole; `DiagnosticRows.jet` text naming `/%` once and `` `///` `` twice | 1 retired, ~3 new |
| Editor grammars | Tree-sitter `grammar.js`, `src/grammar.json`, `src/node-types.json`, `src/scanner.c` (+ generated `parser.c`, `test/corpus`); `jet.tmGrammar`; VS Code `jet.tmLanguage.json`, `language-configuration.json`; Zed `config.toml`, `highlights.scm`, `overrides.scm` | 10 files + generated |
| Spec | 70-72, 314-325, 457-494 (assign production), 533-540, 690-691, 1858-1864, 4675-4676, 6868-6878; prose lines naming `//`/`///` 11, `jet`-fence comment lines 7, `/%` 4, `%%` 4, `/*` 3 | ~29 lines |
| `syntax-decisions.md` | D-COMMENT-SIGIL1 (row 243), D-FLOORDIV1, S5, S49, D-TEST4 | 5 rows |
| Other Markdown docs | comment lines in `jet` fences, 32 of 197 files | 968 lines |
| `.jet` corpus | line comments 208,842; doc lines 10,115; `//!` 1; block comments 24; `// =>` 156 (+2 in Markdown); `/%` 2,441 + `/%=` 34; `%%` 628 + `%%=` 7 | 11,920 files with comments; 771 with `/%`; 212 with `%%` |
| License headers | 46 `// SPDX-…` lines + the quote in `Core/Crypto/NOTICE-mbedtls:4` | 47 |
| Test snapshots quoting source | comment lines 1 file; `/%` 4 files | 5 files |
| `Docs/Site/Dist` | regenerate | n/a |
| Unchanged | `//` inside strings and DSL text (URLs and the like) | 2,942 |

## Addendum: `#` as the comment sigil

Would `#` comments be better by orders of magnitude? **No.**

- [F] `#` is familiar from Python (51%), Bash (33.9%), Ruby, R, YAML and TOML,
  but `--` (SQL 51%) sits in the same band.
- `#` would collide with markers at line start (`#Off stmt`, `#Allow(…)`;
  `Markers.jet:19`, `EffectsSurface.jet:263`), `[T#N]` (`PackageFiles.jet:71`),
  version pins `pkg#1.2.0`, `#run`/`#if`/`#loop` (`MathLayout.jet:720-726`),
  facts `#build` … `#code` (`CoreSurface.jet:140-161`), `#!` derive opt-outs
  (spec.md:1283) and shebangs.
- `# text` and `## text` are parse errors today (probes c02, c03); a comment
  one typo from a marker (`##Pre(…)`, probe c12) is the hazard
  D-COMMENT-SIGIL1 already weighed.

## Appendix A. Sources

- [Comments across programming languages](../Research/2026-11-30-comments-across-languages.md):
  §1.8, §1.10, §1.13; §2.1–2.3, §2.6, §2.9; §3.2–3.7; §4.2–4.6; §5.1–5.4.
  Claims marked † there are unverified.
- Stack Overflow Developer Survey 2024, most popular languages, all
  respondents: https://survey.stackoverflow.co/2024/technology
- Lua 5.4 Reference Manual §3.1, §3.4.1: https://www.lua.org/manual/5.4/manual.html
- LDoc manual: https://stevedonovan.github.io/ldoc/manual/doc.md.html
- R `Arithmetic`: https://stat.ethz.ch/R-manual/R-devel/library/base/html/Arithmetic.html
- Ada 2022 RM 4.5.5: http://www.ada-auth.org/standards/22rm/html/RM-4-5-5.html
- Haskell 2010 Report, ch. 6: https://www.haskell.org/onlinereport/haskell2010/haskellch6.html
- Derek M. Jones, *The New C Standard* v1.2 (2009), Tables 0.23, 912.2,
  1143.2: http://www.knosof.co.uk/cbook/cbook1_2.pdf
- D-COMMENT-SIGIL1 probes c01–c14:
  `Docs/Research/Assets/20261104CommentSigil/Probes/out.txt`

## Appendix B. Census method and numbers

**Jet.** A throwaway lexer read all 23,629 git-tracked `.jet` files, skipping
strings (plain, raw, triple-quoted) and known DSL bodies. A code line has at
least one code token; a comment line holds any comment. The counts are
heuristic: it is not Jet's own lexer.

| Area | Files | Code lines | Comment lines | Line comments (own line / trailing) | Doc | Block (nested) | `//` in text |
|---|---|---|---|---|---|---|---|
| Compiler | 2,161 | 847,294 | 119,745 | 118,003 (117,552 / 451) | 1,742 | 0 | 817 |
| Core | 357 | 274,166 | 32,190 | 24,655 (24,382 / 273) | 7,535 | 0 | 243 |
| Examples | 1,307 | 39,189 | 6,842 | 6,809 (6,713 / 96) | 33 | 1 | 77 |
| Tests | 17,862 | 258,930 | 25,421 | 25,195 (24,990 / 205) | 226 | 20 (3) | 460 |
| Jetpack | 789 | 197,644 | 19,011 | 18,447 (18,367 / 80) | 564 | 0 | 734 |
| Tools | 1,096 | 117,649 | 15,078 | 15,078 (14,936 / 142) | 0 | 0 | 602 |
| Docs (`.jet`) | 56 | 2,255 | 654 | 638 (567 / 71) | 15 | 3 (2) | 9 |
| **All** | 23,629 | 1,737,171 | 218,958 | 208,842 (207,524 / 1,318) | 10,115 | 24 (5) | 2,942 |

Also: `--` outside strings and comments 0; lines starting with `/`, `/%` or
`%` 0; bidi controls 0 in comments, 2 in strings; TODO/FIXME tags 4; SPDX
headers 46.

**Operator frequency.**

- Go 1.26.7 standard library, `go/scanner`: 6,494 files, 2,151,562 code
  lines, 14.88M tokens; `%` 1,934, `%=` 25, `/` 4,311.
- Python 3.13.12 standard library, `tokenize`, without test directories,
  `idlelib`, `lib2to3` and `site-packages`: 573 files, 181,484 code lines,
  1.04M tokens; `%` 2,172 (1,932 after a string literal), `//` 183, `//=` 27,
  `/` 417.
- Rust, latest version of 749 crates, hand-written lexer, without `tests`,
  `benches` and files over 2 MB: 17,819 files, 6.84M code lines, 58.6M
  tokens; `%` 2,473, `%=` 121, `/` 4,204.
- Single snapshots with slightly different tokenizers: compare orders of
  magnitude only.
