# Design review and cutover plan: #6885: exact number formatting, data templates, explicit locales and text diffs

- **Date:** 2026-12-14.
- **Card:** #6885 (`c0r8ohhq`), Epoch G3, phase ready, P2: "Text formatting: exact number formatting, data templates, explicit locales and text diffs".
- **Ratified decisions owned by the card:** D-FMT-METHODS1=A (2026-12-02), D-FMT-DECIMAL-TIES1=A (2026-12-07).
- **Older rulings this cutover replaces:** D-FMT-INTERP1=A (2026-07-28), D-FMT-PRETTY1=A (2026-08-14), D-FMT-INTERP3=B (2026-08-27), D-FMT-PLAIN1=A (2026-08-30). All four are ratified and archived, and Tower records no supersession for any of them (§5.3 N8).
- **Tree:** the `dev` checkout at `743ace5c7a0` (`743ace5c7a08c40b662265d48e33d8ec6d4a6b70`, 2026-12-14, "dev: Batch-21 — …"). `1f7ed2c6f1a`, the commit where c2/c3 were verified, is an ancestor.
- **Tower:** read only. Sources: `node Tools/Tower/tower.mjs card show 6885 --json`, `decision show` for the six rulings above and D-I18N1, and related cards. Nothing was written to Tower.
- **Method:**
  - No compiler was built or run. Every claim about Jet behavior below comes from reading the cited source.
  - Each defect carries a witness. A worker must first reproduce it as a failing row.
  - The numeric witnesses were computed outside the repo with Python `fractions`/`decimal` on the exact binary values.
  - The peer outputs labeled "measured" were produced for this review with CPython 3 and with Node 24.21.0 (ICU 78.3, CLDR 48.0).
  - Every other peer description comes from the projects' public documentation as the reviewer knows it. Those sources were not re-fetched.
  - A second, fresh-context pass re-checked every locator, count and ruling against the same tree. Its corrections are included here: the third kernel in F2, N8, the `fmt.pretty` ruling in §3.2, the generated-file rules, the `Digest256.hex` locator, and the recounted figures with their commands.
- **Sources read:**
  - `Core/Text/{Fmt,String,Text,Wrap,Template,HTML}.jet` and `Core/Text/Runtime/KernelTextWidth.jet`
  - `Core/Prelude/Prelude.jet`, `Core/Crypto/Crypto.jet`, `Compiler/Prelude/Traits.jet`, `Compiler/Prelude/Diagnostics.jet`
  - `Compiler/JetFoundation/Data/Syntax/EffectsSurface.jet`, `Compiler/JetFoundation/Source/AST/Expressions.jet`, `Compiler/JetFoundation/Source/Facts/Body.jet`, `Compiler/JetFoundation/Source/Registry/{BuiltinMethods,RuntimeCExports,RuntimeInterface}.jet`
  - `Compiler/JetParser/Source/Parser/Expressions.jet`, `Compiler/JetParser/Source/Formatter/{Formatter,Expressions}.jet`
  - `Compiler/JetSema/Source/Sema/{Expressions/Selectors,Expressions/MethodRoutes,FailureMarks,BodyFlatten,Calls/Direct}.jet`
  - `Compiler/JetIR/Source/{BuildExpr,BuildUnits,RuntimeRoutes}.jet`
  - `Compiler/JetRuntime/Source/{TextFmt,ProgressState,Display,AssertDiff}.jet` and `Compiler/JetRuntime/Tests/Fragments.fixture/ProgressStateTests.jet`
  - `Compiler/JetCLI/Source/CLI/{Format,ExternalFormat,Codemod,SyntaxDictionary,EditorGrammars,SessionServe}.jet` and `Compiler/JetCLI/hot-text.list`
  - `Compiler/JetLexer/Tests/Entry.jet`
  - `Core/Testing/Testing.jet`, `Core/Args/Args.jet`, `Core/Time/{Time,Calendar}.jet`, `Core/HTTP/Server.jet`, `Core/Git/Git.jet`
  - `Tests/Run/TextUnicode/FmtContract.jet`, `Tests/UI/regex_*`
  - `Tools/Agent/RuntimeGenerators.jet`, `Tools/Perf/HotText.mjs`, `Tools/Perf/HotText/run.jet`, `Tools/Agent/Land.jet`
  - `Docs/Spec/{spec,syntax-decisions}.md`, `Docs/Spec/Reference/{canvas-protocol,formatting-and-tests}.md`

## Verdict (up front)

1. **Most of the card's verified work is sound.** That covers c1–c4, c7, c9–c13, c15 and c16.
   - Fixed precision, sci and grouped all round ties-to-even on the exact binary value, through one routine (`float_fixed`, `Core/Text/Fmt.jet:792-837`).
   - **`fmt.percent` is the exception.** It multiplies by `100.0` before rounding (`Fmt.jet:188`), so it double-rounds and overflows. That breaks the ratified D-FMT-DECIMAL-TIES1, whose text says: "do not multiply by powers of ten … that can introduce double rounding".
   - **Two more fixed-precision kernels survive in the native runtime.** One is apparently dead (`Compiler/JetRuntime/Source/TextFmt.jet`). The other is live: `progress_fixed2` (`Compiler/JetRuntime/Source/ProgressState.jet:105-154`), the progress bar's two-place formatter.
   - All three can be fixed now, inside the ratified scope.
2. **The D-FMT-METHODS1 cutover has not started and is about 4× larger than the ballot estimated.**
   - The ballot estimated ~287–308 files. The tree has **7,854 `{…:Debug}` holes in 1,097 `.jet` files**, **1,153 `.jet` files with any selector**, and 66 non-Jet files outside `Docs/Audits` (commands in F3).
   - The ballot's premise about padding is stale. `fmt.pad` already measures display columns, but it *cycles* every fill grapheme. `String.pad_*` repeats only the *first* one. Migrating a multi-grapheme fill therefore changes output, which the ballot did not foresee.
   - The decision stands. The plan below is a codemod-driven cutover in waves that never leaves dev unbuildable.
3. **Four older selector rulings still stand on Tower.** D-FMT-INTERP1=A, D-FMT-INTERP3=B, D-FMT-PRETTY1=A and D-FMT-PLAIN1=A ratified the selector rail, its rows, `:Pretty` with a public `core.fmt.pretty(value)`, and `Grouped(n)` "as a full selector row". D-FMT-METHODS1 does not name them, and Tower records no supersession. The orchestrator must record it before the grammar is deleted (N8).
4. **c5 (Locale) and c6 (diff) cannot be implemented.** No Tower decision exists for either. The card's only record is a 2026-11-15 log line pointing at a scratch ballot list.
   - c5 also conflicts with the ratified **D-I18N1=A**, which places "number/date formatting" in the opt-in i18n package. The Locale ballot must settle that conflict explicitly.
   - This review drafts both ballots: §5.4 for Locale and §5.5 for diff. They come with options, a recommendation, edge cases and the real consumers.
5. **c14 cannot be met as written.** E0152 was retired into E2712 `DSLRejected` (`Compiler/Prelude/Diagnostics.jet:21333`). Reviving it would reuse a code, which I4 forbids. Only the orchestrator or the owner may dispose of c14.
6. **No `Core/Format` module should be created.** It does not exist today, and all formatting already lives in `core.text.fmt`. A second home would break I8. The diff operations, if ratified, belong in `core.text` as well.

---

## 1. Grounded current state

### 1.1 Card criteria at `743ace5c7a0`

|Criterion|Status on Tower|What this review found|Class|
|---|---|---|---|
|c1 shortest|verified|`fmt.shortest` delegates to the Float Display kernel (D-FLOAT-POSITIONAL1)|done|
|c2 decimal never crashes / bytes|verified|`Fmt.jet` `float_fixed` exact path; `bytes` integer path|done|
|c3 ties-to-even|verified|holds for `decimal/fixed/grouped/sci`; **`percent` violates it** (F1). Its evidence includes the `{tie:Fixed(2)}` row (`FmtContract.jet:85`), which this cutover rewrites (W5)|done; a new criterion is needed; evidence must migrate intact|
|c4 templates|verified|not re-audited beyond HTML-escape duplication (A2)|done|
|c5 explicit Locale|open|no Locale type, no decision, D-I18N1 conflict|**ballot-blocked**|
|c6 text diff operations|open|five diff implementations, eight edit distances, no decision|**ballot-blocked**|
|c7, c9–c13, c15, c16|verified|nothing contradicts them|done|
|c8 regex accessors|met, not verified|needs a fresh reviewer (the orchestrator)|verify|
|c14 E0152 regex brace fix|open|stale: the code is retired, the snapshot is absent, and the only grep hit is an intended lexer test (F7)|**Orchestrator disposition**|
|c17 Data/Syntax registry|open|D-FMT-METHODS1 chore: `EffectsSurface.jet:116-126`|implementable (wave 3)|
|c18 syntax-decisions.md|open|index rows 697–698 only; no `###` section under `## Ratified`|implementable (wave 3)|
|c19 editor grammars|open|`jet self devtools grammars` → `Tools/Editors/…`|implementable (wave 3)|
|c20 snapshots re-blessed|open|follows every wave|implementable|

### 1.2 Where text formatting lives today

- **`Core/Text/Fmt.jet` (`core.text.fmt`)** is the only formatting module. It holds:
  - `decimal`, `fixed`, `grouped`, `sci`, `percent`, `hex`/`bin`/`oct`, `bytes`, `quantity`, `shortest`, `pad` + `Align`, `pretty` (`:564`, `pretty: fn(value: String)`, a Debug-string re-indenter), `number`, `ordinal`, `plural` and `duration`;
  - the seven style traits (`HexFormat` … `PercentFormat`) with their `Int`/`IEEE` impls (≈190–371);
  - the `#Builtin.Role(.FormatPad)`/`.FormatPadLeft` hooks `__format_pad`/`__format_pad_left` (134–143).
- **`Core/Text/String.jet:215-233`** holds `pad_start`/`pad_end`/`center` (fill required) and the aliases `rjust`/`ljust`.
- **`Core/Text/Text.jet:467-481`** holds the free functions `pad_start`/`pad_end`/`center`.
- **The Debug trait** is in `Compiler/Prelude/Traits.jet:242-251`; its comment says "for `{value:Debug}`". `fmt.pretty` is the Pretty formatter. Its callers are 18 calls in 5 `.jet` files (`git grep -c -E 'fmt\.pretty\(' -- '*.jet'`): `Tests/Run/TextUnicode/FmtContract.jet` (9), `Tests/Conformance/Corpus/Core/Text/Runtime/kernel_fmt.jet` (6), `Tests/Conformance/Corpus/Core/Text/Fmt/pretty.jet`, `Examples/Text/FormatSelectors.jet` and `Examples/Text/PrettyInterpolation.jet` (1 each).
- **Interpolation selectors.** The rail `:` is registered in `Compiler/JetFoundation/Data/Syntax/EffectsSurface.jet:116-126`, with `INTERPOLATION_UNIT_STYLES`, `INTERPOLATION_SELECTOR_RAIL` and `INTERPOLATION_SELECTOR_EXAMPLE`. The pipeline is:
  - parsed in `Compiler/JetParser/Source/Parser/Expressions.jet:1687-1770` (`parser_parse_interpolation` at 1690, `parser_parse_string_format` at 1820), using helpers at 1855, 1889 and 1920;
  - stored as `StrSelector` in `Compiler/JetFoundation/Source/AST/Expressions.jet:217-300`;
  - checked in `Compiler/JetSema/Source/Sema/Expressions/Selectors.jet` (399 lines) plus `Compiler/JetSema/Source/Sema/FailureMarks.jet:271`;
  - diagnosed by `E0914 UnknownInterpolationSelector` (`Diagnostics.jet:12842`);
  - mentioned in the E0434 fix text (`Diagnostics.jet:5614`), the L0537 meaning (`:6901`) and the parser's extra-token message (`Parser/Expressions.jet:1760`).
- **The `debug` flag stays.** `BodyStrPart.Interpolation(value, debug)` (`Compiler/JetFoundation/Source/Facts/Body.jet:165`) is also produced by the `debug()` trace and the receiver-display lowering (`Compiler/JetSema/Source/Sema/Calls/Direct.jet:309,402`). Deleting the selectors must keep that flag and the `IRRender.Debug` path (`Compiler/JetIR/Source/BuildExpr.jet:4857-4873`).
- **Scalar holes skip the intermediate String.** `{n}` and `{n:Debug}` on Int/Float/Bool/Char are written straight into the builder through `ir_render_scalar_route` (`BuildExpr.jet:4862-4867`). `{n.debug()}` makes a String first. This is a perf obligation; see A9.
- **Generated files in scope.** Three files this cutover affects carry a do-not-edit header, and none may be hand-edited:
  - `Compiler/JetFoundation/Source/Registry/RuntimeCExports.jet:1`: "Generated by Tools/Agent/RuntimeGenerators.jet; do not edit." The tool's default mode rewrites every stale output; `--check` writes nothing.
  - `Compiler/JetFoundation/Source/Registry/RuntimeInterface.jet:2`: generated by the runtime pack build (`Compiler/Toolchain/RuntimePack.jet`).
  - `Compiler/JetCLI/hot-text.list:1`: "Generated by `node Tools/Perf/HotText.mjs`; do not edit." The tool traces a built compiler (`--jet <jet>`, needs `$CC` and ptrace; `Tools/Perf/HotText.mjs:29,41-42`). `jet Tools/Perf/HotText/run.jet --check` needs no build and fails when a row names no declared function. It is a precommit ratchet (`Tools/Agent/Land.jet:310`). The list names selector code today, for example `Expressions.parser_parse_string_format` at line 6223.

### 1.3 Defects and gaps found

**F1 — `fmt.percent` double-rounds and overflows (breaks D-FMT-DECIMAL-TIES1).**
`Fmt.jet:188` reads `percent: fn(n, frac) { "{grouped(n * 100.0, frac)}%" }`, and `IEEE.PercentFormat` (369–371, F32 widened through `Float{self}`) uses it. The product `n * 100.0` is a second IEEE rounding, made before the ties-even kernel ever sees the value.

|Call|Today (from source)|Exact binary, ties-even|Why|
|---|---|---|---|
|`percent(0.015, 0)`|`2%`|`1%`|0.015 = 0.01499999999999999944…; `0.015*100.0 == 1.5` exactly|
|`percent(0.005, 0)`|`0%`|`1%`|0.005 = 0.005000000000000000104…; the product is 0.5|
|`percent(0.025, 0)`|`2%`|`3%`|the product is 2.5, a false tie|
|`percent(0.0015, 1)`|`0.1%`|`0.2%`|the product is 0.1499…|
|`percent(0.065, 0)`|`6%`|`7%`||
|`percent(0.075, 0)`|`8%`|`7%`||
|`percent(1e307, 0)`|`inf%`|the exact 310-digit grouped integer|the product overflows; `float_fixed` returns `"{n}"`|

Peers do not settle the question; the ratified rule does.
- CPython has the same bug (measured): `format(0.015,'.0%')` gives `'2%'` and `format(1e307,'.0%')` gives `'inf%'`.
- `Intl.NumberFormat` (measured) gives `2%` for 0.015 and `1%` for 0.005. It rounds half-expand on the *shortest* decimal, not on the binary value.

The test law the fix must satisfy is exact: `percent(x, f)` equals `grouped` applied to `decimal(x, f + 2)` with the decimal point moved two places right.

**F2 — Three fixed-precision kernels.** Core uses `float_fixed`/`round_ratio_half_even` (`Fmt.jet:792-837`, 497) and `sci` (436). The native runtime carries two more:
- **`Compiler/JetRuntime/Source/TextFmt.jet` (apparently dead).** It has `rt_fmt_decimal:154`, `rt_fmt_grouped:222`, and `#Export(c) jet_fmt_decimal_into:250` / `jet_fmt_grouped_into:252`. They are routed in `Compiler/JetIR/Source/RuntimeRoutes.jet:223-224` and listed in the generated `RuntimeCExports.jet:307-308`.
  - No builder in the tree calls either one. The only `jet_fmt_*` call is `jet_fmt_quantity_into`, at `Compiler/JetIR/Source/BuildUnits.jet:116`.
  - `Tools/Perf/AsmParity/Binparse/ref.S:21` still says that `:Fixed(6)` is `jet_fmt_decimal_into`. That comment reflects the selector lowering before the trait cutover.
- **`Compiler/JetRuntime/Source/ProgressState.jet:105-154` `progress_fixed2` (live).** This is its own exact, ties-to-even, two-place formatter. Its comment at 105-107 says it rounds "the exact binary value ties-to-even, not value*100 in floating point". It renders the progress template's elapsed, ETA and rate fields (`:197`, `:200`, `:204`). It has its own witnesses in `Compiler/JetRuntime/Tests/Fragments.fixture/ProgressStateTests.jet:39-45` (0.125 → `0.12s`, 0.375 → `0.38s`). The runtime leaf sits below Core, so it cannot simply call `float_fixed`.

D-FMT-DECIMAL-TIES1 requires "one shared conversion kernel", and I9 requires one implementation.

Quantity display is implemented twice as well: `fmt.quantity`, and `Compiler/JetRuntime/Source/Display.jet:445` `jet_fmt_quantity_into`. Both follow the same "drop a trailing `.0`" rule, but no parity witness ties them together.

**F3 — The D-FMT-METHODS1 cutover is unstarted, and the ballot undercounted it.** Holes per selector, counted with `git grep -o -E '\{[^{}"]*:<Selector>\b' -- '*.jet' | wc -l` (files with `-l`):

|Selector|Holes|`.jet` files|
|---|---|---|
|`:Debug`|7854|1097|
|`:Fixed`|102|37|
|`:Hex`|49|23|
|`:Pretty`|27|8|
|`:PadLeft`|24|10|
|`:Grouped`|22|16|
|`:Unit`|16|11|
|`:Pad`|13|8|
|`:Sci`|8|6|
|`:Percent`|8|6|
|`:Bin`|7|4|
|`:Oct`|7|4|

- **Style holes in total.** The eleven style selectors give 283 holes in 75 `.jet` files: `git grep -o -E '\{[^{}"]*:(Fixed|Hex|Bin|Oct|Grouped|Sci|Percent|Pad|PadLeft|Unit|Pretty)\b' -- '*.jet' | wc -l`. The regex misses holes whose value contains `"` and any form it does not anticipate, so W5 works from its own census, not from these figures.
- **Spread.** Adding `Debug` to the alternation, `git grep -l -E` gives 1,153 distinct `.jet` files. The largest trees are Jetpack (177), Core (157), Tests/Cases (136), Tools/Perf (103), Compiler/JetCLI (81), Examples (63), Tools/Gauntlet (63), Tools/Agent (59) and Compiler/JetSema (52).
- **Non-Jet files.** The same regex over non-Jet files outside `Docs/Audits` finds 66: Tests/UI 24, Tests/Cases 23, Docs/Spec 5, Tools/AgentEval 3, Tests/UILint 2, Tools/Tower 2 (`.tower` data, which is never edited by hand), and one each in Compiler/JetIR, Compiler/JetRuntime, Compiler/JetSema, Docs/Research, Examples/Text, Tests and Tools/Editors.
- **Unrelated "selector" features must not be touched:** key paths (`key_path_*`), `layout_unknown_selector`, `task_unknown_selector`, `TASK_TIMEOUT_SELECTOR`, inline-dependency version selectors (`Diagnostics.jet:3211,17091`) and `LintSelectorIsCode`.
- **Selector code in the compiler.** IR `BuildRoutes` (49 hits), `BuildExpr` (40), `SyntaxCodec` (39), `BuildOwn` (35), `BuildTypes` (32), `Formatter/Expressions` (30), `FieldRefs` (27) and `AST/Expressions` (27). Also the generated `Compiler/JetCLI/hot-text.list`, the LSP `CallableSummary`, and `Core/Builtins/Builtins.jet:87,366-367` (`FormatPad`/`FormatPadLeft`).
- **Stale line numbers in the ballot.** E0914 has moved to 12842, the E0434 text to 5614, L0537 to 6901, and the `String.jet` pads to 215–233. The ballot's `Digest256.hex()` locator (`Crypto.jet:103,115`) points at a doc line and a blank line. `Digest256.hex` is at `Core/Crypto/Crypto.jet:201`, and `Digest512.hex` is at `:231`.

**F4 — Two padding rules (I8), so the migration changes output.**
- `String.pad_*` uses `Core/Text/Runtime/KernelTextWidth.jet:234-261` `fill_columns`, which repeats only the first grapheme of `fill`.
- `fmt.pad` (`Fmt.jet:120-132`, `pad_fill:863`) cycles every grapheme: `pad("ab", 5, fill: "-.")` gives `ab-.-`.

D-FMT-METHODS1 makes the String methods canonical, so every multi-grapheme fill changes output:
- `Examples/Text/ComputedSelectors.jet:16,28` and `Examples/Text/FormatSelectors.jet:26-27`;
- `Compiler/JetParser/Tests/Parser/Entry02.jet:608,644`;
- `Tests/Run/TextUnicode/FmtContract.jet:57-61`, where center with fill `"ab"` gives `axab` today and will give `axaa`.

Call sites: 8 `.jet` files call `fmt.pad(` (`git grep -l -E '\bfmt\.pad\(' -- '*.jet'`); 14 `.jet` files match `\.pad\(`, which also catches other receivers such as `text_width.pad`. There are 35 call sites with an explicit `" "` fill. Today `Compiler/JetFoundation/Source/Registry/BuiltinMethods.jet:167-173` declares `center`/`pad_start`/`pad_end` (plus `ljust`/`rjust` at 168–169) as positional `[Type]{Type.Int, Type.String}` with no default.

**F5 — Stale Fmt.jet documentation.** The header (7–16) still cites "interpolation selectors" and card numbers. The trait docs (≈197–289) teach `{value:Hex(n)}`. The `hex` trait method has no `digits: Int{0}` default, although the ballot requires one.

**F6 — Edge cases in the cutover that the ballot missed.**
- `{org=:Pretty}` (`Examples/Text/PrettyInterpolation.jet:25`) has no method spelling that keeps the label. `{org.pretty()=}` would print `org.pretty() = …`. This site needs a manual rewrite to `"org = {org.pretty()}"`.
- In computed selectors, evaluation order is value first, then arguments (`Parser/Expressions.jet:1768`). Method calls keep that order: receiver, then arguments.
- Generic failure marks: `{x:Hex(2)!}` becomes `{x.hex(2)!}`, and `{x:Hex(4) !! "----"}` becomes `{x.hex(4) !! "----"}`.
- Holes inside raw/backtick sources (parser tests and DSL bodies) are not interpolation. The codemod must not touch them.

**F7 — c14 is stale.**
- E0152 is not in `Diagnostics.jet`. It was retired into **E2712 `DSLRejected`** (`:21333`, per `Docs/Proposals/2026-11-25-grammar-literals.md`).
- A typed-head body is raw DSL text: `Regex{\d{4}}` works (`Examples/Text/RegexSyntax.jet:45`), and a quoted body `Regex{"\d+"}` is read raw (`Compiler/JetLexer/Tests/Entry.jet:153-216`).
- `git grep -E 'Regex\{[^}]*\{\{'` hits only `Compiler/JetLexer/Tests/Entry.jet:200`, which is intended.
- The snapshot `regex_quoted_brace_fix` does not exist, and `Tests/UI/regex_bare_string.*` and `regex_interpolation.*` already cover the DSL head.

**F8 — No Locale exists.**
- **Missing pieces.** No `Locale` type, no setlocale, and no process default. `Compiler/JetCLI/Source/CLI/SessionServe.jet:41-42` only lists the env names `LANG`/`LC_ALL`.
- **English-only formatters.** `fmt.number`, `ordinal`, `plural` and `duration`.
- **Duplicated month and day names.** `Core/Time/Time.jet:68-69`, `Core/Time/Calendar.jet:168-234`, and `Core/HTTP/Server.jet:3385-3386`. The HTTP copy is the IMF-fixdate protocol spelling and must stay locale-independent.
- **Time formatting.** `Core/Time` has `strftime` (`Time.jet:594`, via `civil_format_canonical`) and `format`/`parse_format` (1413, 1435, 1698, 1719, 1971, 1992, 2879, 2903).
- **Collation.** `Text.collate`/`collation_key` (`Core/Text/Text.jet:1199,1211`) use root collation.
- **Already root-compatible.** `fmt.grouped` matches the CLDR root pattern `#,##0.###` (`.` decimal, `,` group), so existing output is the root spelling.

**F9 — Diffs exist five times, and edit distance eight times, with different rules.**

|Site|Algorithm|Hunks / context|Tie rule|Line endings|Empty side|No-newline marker|
|---|---|---|---|---|---|---|
|`Core/Testing/Testing.jet:2090` `unified_diff`|quadratic LCS, cap `TESTING_DIFF_LCS_CELLS 4194304`|one full-context hunk `@@ -1,N +1,M @@`|delete before insert|CR kept|`-1,0` (GNU: `-0,0`)|no|
|`Compiler/JetParser/Source/Formatter/Formatter.jet:3316` `jet_format_unified_diff`|linear-space Myers (`jfmt_diff_middle:3386`)|`-U0`|unstated|**CR stripped** (`jfmt_lines:3298-3309`)|`-1,0 +2,1`|no|
|`Compiler/JetCLI/Source/CLI/Codemod.jet:1715` `jet_cli_codemod_print_diff`|none: deletes everything, adds everything|—|—|—|—|yes|
|`Compiler/JetRuntime/Source/AssertDiff.jet:214`|quadratic DP with "more differences omitted"|—|—|—|—|—|
|`Compiler/JetDevServer/Source/Canvas/DebugSourceGit.jet:183` `untracked_diff`|whole-file add|—|—|—|—|—|

- **Consumers of the formatter diff.** `Compiler/JetCLI/Source/CLI/{Format,ExternalFormat}.jet` and `Compiler/JetDevServer/Source/Canvas/QueryActions.jet:25`.
- **Defect witness, from source.** `jfmt_lines` drops a trailing CR and splits `"x"` and `"x\n"` into the same line list. As a result, `jet fmt --check --diff` prints only the `---`/`+++` headers, with no hunk, for a file whose only change is CRLF→LF or an added final newline. Compare `Compiler/JetParser/Tests/Formatter/Edits.jet:10`, which expects headers only for an unchanged file.
- **Edit-distance units disagree.** `Core/Args/Args.jet:1080` counts **bytes**, so `café`→`cafe` scores 2. `Compiler/JetCLI/Source/CLI/SyntaxDictionary.jet:19` counts **chars**, scoring 1.
- **The other edit-distance copies:** `Compiler/JetCLI/Source/CLI/InspectB.jet:421`, `Compiler/JetSema/Source/Sema/MarkerRules.jet:2054`, `Compiler/JetSema/Source/Sema/Taint.jet:621`, `Core/Process/Process.jet:952` (private), `Jetpack/PackageModel/Source/Refs/RefSpec.jet:716`, and `Jetpack/Publication/Source/NamePolicy.jet:136,143` (`_at_most`).
- **Patch application.** In-tree patching only shells out to `git apply` (`Core/Git/Git.jet:83,113`, `Tools/Agent/Chain.jet:993`). `Compiler/JetDevServer/Source/Canvas/ProjectTransactions.jet:143` carries a "patch" key.
- **Specs.** The Review lens is "text diff first" (`Docs/Spec/Reference/canvas-protocol.md:139,739`). `Docs/Spec/Reference/formatting-and-tests.md:12,271` covers `fmt --diff` and snapshot diffs.
- **No consumer of the context (`diff -c`) format exists.**

**F10 — Four selector rulings are current and unsuperseded.** `decision show` returns each as `status: ratified` with no `supersededBy`:
- D-FMT-INTERP1=A: selectors map to `core.fmt` functions.
- D-FMT-INTERP3=B: the selector family grows to nine rows, and E0914 keeps the valid set.
- D-FMT-PRETTY1=A: the `:Pretty` selector plus a public `core.fmt.pretty(value)`.
- D-FMT-PLAIN1=A: `Fixed` prints plain, and `Grouped(n)` is ratified "as a full selector row".

D-FMT-METHODS1 names D-FORMAT-TRAIT1, D-LOOP-SELECTOR-MARK1, D-SCRIPT-LOCAL-CLOCK1, D-DEBUG-ESCAPES1, D-STRING-ONE1 and D-EFF-FORMAT-WRITER1, but none of these four. Their `retiredAt` stamps (2026-10-29) are the bulk archive date. An archived ratified decision still binds. Deleting the grammar without a recorded supersession would leave four binding rulings contradicting the tree. What carries over is semantics: `.fixed(n)` stays plain and `.grouped(n)` keeps grouping. What is replaced is the spelling: the selector rail, its rows, the E0914 valid set, `:Pretty` and the public `fmt.pretty` (§3.2).

**G-adjacent (outside #6885's criteria; the orchestrator attaches each to the card that owns it):**
- **A1:** `Core/Text/Wrap.jet:157-165` `html_unescape` decodes `&amp;` first, so `html_unescape("&amp;lt;")` returns `<` instead of `&lt;`.
- **A2:** HTML escaping is implemented three times, in `Core/Text/HTML.jet:27,36`, `Core/Text/Wrap.jet:140` and `Core/Text/Template.jet:628-656`, plus `Core/Text/Syntax/HTML.jet:196`.
- **A3:** `Core/Text/String.jet` alias pairs conflict with D-CORE-ONE-NAME1=A: `title`/`to_title`, `strip`/`lstrip`/`rstrip`, `isalpha`/`isnumeric`/`isspace`/`islower`/`isupper`/`isascii`/`isdecimal`/`isdigit`, `removeprefix`/`removesuffix`, `rjust`/`ljust`. The `BuiltinMethods.jet` rows mirror them (`isalpha:131`, `to_title:153`). The free functions `text.pad_*` duplicate the String methods, and `fmt.hex`/`bin`/`oct` duplicate the trait methods.
- **A4:** `Fmt.jet` builds strings quadratically in `spaces`, `slice` and `pad_fill`, as does `Wrap.html_escape`.
- **A5:** `Tools/Perf/AsmParity/AsmParity/run.jet:851` and `Tools/Perf/Scaling/Reports/Source/Report.jet:34` multiply by 100 before calling `fmt.decimal`: the same double-rounding as F1, in tooling.

---

## 2. Strongest existing solutions

|Domain|Solution|What Jet takes|What Jet rejects|
|---|---|---|---|
|Exact fixed precision|Rust `{:.N}` (Grisu with a Dragon fallback; ties-even on the exact binary); Python `'.Nf'` (dtoa mode 3); Ryu-printf (Adams 2019) for fast exact `%f`|exact binary value, ties-even, one kernel; a Ryu-style fast path is the later perf lever|—|
|Percent|Python `'%'` multiplies by 100 first (measured `2%`, `inf%`); ICU/Intl half-expand on the shortest decimal (measured 0.015 → `2%`)|scale inside the exact rational (10² folded into the kernel)|both double-rounding designs|
|Locale model|CLDR (UTS #35) symbols, patterns and parent chains; ICU4X baked data with per-locale/per-key datagen slicing; Swift `FormatStyle.locale(_:)`; Go `x/text` explicit language tags|explicit value, pinned CLDR version, per-locale linkage so unused data is absent|Java `Locale.getDefault()` and C `setlocale` process globals (the Turkish-I and thread-safety failures), and ICU rounding modes overriding Jet's rule|
|Locale data facts (measured, CLDR 48)|fr-FR: `1 234,5` with U+202F grouping, `13 %` with U+00A0 before `%`; de-DE `1.234.567,891`; de-CH `1'234'567.5`; en-IN `1,23,45,678`; fi-FI `−5` with U+2212; ja-JP `2026年12月14日`; de-DE long date `14. Dezember 2026`; fr-FR `14 décembre 2026`|witness rows for c5|—|
|Line diff|Myers 1986 O(ND) with a linear-space middle snake (git's default and GNU's core); git `--minimal`, patience and histogram; Rust `similar` (Myers/Patience with a deadline bound)|Myers minimal with a stated tie rule and an explicit cost bound reported to the caller|heuristic junk filtering|
|Diff output|GNU diffutils unified format (`@@ -l,s +l,s @@`, `\ No newline at end of file`, an empty side written as `l,0` where `l` is the preceding line)|GNU-compatible unified output, `git apply`-clean|—|
|Similarity|Python `difflib.SequenceMatcher` (Ratcliff/Obershelp, `autojunk` above 1% in ≥200 items, an asymmetric `ratio()`); Rust `strsim` (Levenshtein, OSA, Damerau, Jaro-Winkler); rustc's `find_best_match_for_name`|Levenshtein over scalars with a bounded variant|`autojunk`, asymmetric ratios|
|Patch apply|GNU patch (offset and fuzz); jsdiff `applyPatch(fuzzFactor)`; diff-match-patch Bitap fuzzy apply|strict apply, if ratified|fuzzy apply by default (a silent misapply hazard)|

---

## 3. Unified architecture

### 3.1 One decimal kernel

`float_fixed(n, precision)` becomes `float_fixed_scaled(n, precision, scale10)`, and `percent` passes `scale10: 2`:
- **Fast path.** It runs only when `precision + scale10 ≤ 22`. The product `n * 10^(precision+scale10)` has a single rounding, and the existing margin test still rejects near-ties.
- **Exact path.** It multiplies the numerator by `10^(precision+scale10)` and rounds once with `round_ratio_half_even`. Infinity cannot arise from finite input.
- **Callers.** `decimal`, `fixed`, `grouped`, `sci`, `percent` and both trait impl families (`Int`, `IEEE` including F32) call the one kernel.
- **Dead runtime copy.** `TextFmt.jet`'s `rt_fmt_decimal`/`rt_fmt_grouped` and their exports are deleted once a build proves they are unreachable. If a reachable caller turns up, it is rerouted to the Core kernel rather than kept. `RuntimeCExports.jet` is then regenerated, never edited (§1.2).
- **Live runtime copy (`progress_fixed2`).** Fold it in if the progress renderer can take its two-place text from the one kernel. For example, the iterator could pass already-formatted text down to the runtime leaf. If the runtime leaf must format below Core, keep `progress_fixed2` as a recorded twin. The reason is that the runtime leaf cannot call the Core kernel. A shared witness table then binds the twin to the kernel: the same input/output rows in `ProgressStateTests.jet` and `FmtContract.jet` (0.125 → `0.12`, 0.375 → `0.38`, the F1 inputs at two places, a subnormal, and a value at the `shift > -61` boundary). The orchestrator records the outcome on N2. A worker does not choose silently.
- **Quantity.** `fmt.quantity` and `jet_fmt_quantity_into` get one parity witness row, so their shared rule cannot drift.

### 3.2 One formatting surface (D-FMT-METHODS1)

- **Method form only.** A hole holds one value; formatting is a method call: `{x.fixed(2)}`, `{x.hex()}`, `{err.debug()}`, `{v.pretty()}`, `{name.pad_end(10)}`. Debug labels `{x=}` are unchanged.
- **Availability.** The seven style traits reach every program through `core.prelude` (`Core/Prelude/Prelude.jet`), and `Debug.pretty()` gets a default in `Compiler/Prelude/Traits.jet` through a Prelude helper.
  - **Second-order cost.** `Fmt.jet` imports `core.text` (Unicode tables) and `core.math`. Re-exporting it from the always-imported prelude would load those into every program.
  - **Design rule.** Move the trait declarations and their `Int`/`IEEE` impls, plus the kernel they call (radix, `float_fixed_scaled`, `sci`, grouping — all pure arithmetic with no Unicode), into a dependency-light unit. `core.text.fmt` keeps the human formatters and imports the light unit.
  - **Acceptance.** An artifact check shows a hello-world binary does not gain Unicode table symbols.
- **One pretty name.** `value.pretty()` (the `Debug.pretty()` default) is the one public spelling. Keeping `fmt.pretty(value: String)` (`Fmt.jet:564`) public beside it would be two names for one job, which D-CORE-ONE-NAME1=A and I8 forbid.
  - `fmt.pretty` leaves the public surface. Its body (`pretty_fragment`, `:566`) becomes the internal kernel behind the default, in the light unit or wherever the Prelude default can reach it without exporting it.
  - Its 18 calls migrate. Value-level rows become `.pretty()` rows. The string-level kernel rows (`FmtContract.jet:31-36`, `kernel_fmt.jet:13-18`, `Tests/Conformance/Corpus/Core/Text/Fmt/pretty.jet`) become `#Test` rows beside the private kernel.
  - D-FMT-PRETTY1 ratified the public `core.fmt.pretty(value)`, so this removal is part of the N8 supersession record. If the orchestrator judges that D-FMT-METHODS1 does not cover it, the removal goes to the owner as a one-question amendment, and W4 keeps `fmt.pretty` public until the owner answers.
- **One padding rule.** `String.pad_start`/`pad_end`/`center(width, fill: String{" "})` keep the kernel rule: display columns, repeating the first grapheme.
  - Delete `fmt.pad`, `Align`, `pad_fill`, `__format_pad*`, the `FormatPad*` builtin roles, and `rjust`/`ljust`.
  - Every multi-grapheme fill whose output changes is listed in the commit body, with the reason "D-FMT-METHODS1 makes `String.pad_*` canonical".
  - The registry needs default-parameter support for builtin method rows (`BuiltinMethods.jet:167-173`), or the String methods must become ordinary Core methods with Jet defaults. The worker picks whichever keeps one source of truth.

### 3.3 Locale (pending ballot B1; recommended shape)

- **Type.** `core.text.Locale` is an immutable value holding a canonical BCP 47 tag. It is obtained only from:
  - `Locale.parse(tag) -> Locale LocaleError!`;
  - the constant `Locale.root`;
  - optionally, `Locale.from_env() -> Locale LocaleError!`, which requires the `Env.Read` effect and is never implicit.
- **Methods.** Formatting and parsing are methods on the value: `de.decimal(x, 2)`, `de.grouped(x, 2)`, `de.percent(x, 0)`, `de.parse_decimal(text)`, `de.format_date(d, .Long)` and `de.parse_date(text, .Long)`.
  - Digits always come from the §3.1 kernel. A symbol layer then maps decimal/group/minus/percent symbols, grouping sizes (3;2 for hi-IN), the digit set and bidi marks.
  - Today's `fmt` functions remain the root spelling. No function takes a defaulted locale parameter, and nothing reads `LANG`.
- **Data.** A pinned CLDR-subset generator outputs one asset per locale, in the manner of `Core/Text/Runtime/Assets`. Data is reachable only through `Locale.parse`'s table, so an artifact check can prove that unused locales are absent. The CLDR version is recorded in the asset header.
- **Out of Locale.** Turkish casing and collation stay explicit options on the casing and collation APIs, as c7 already documents. HTTP dates stay fixed (F8).

### 3.4 Text diff (pending ballot B2; recommended shape)

- **One module.** `core.text.diff` on one kernel:
  - `distance(a, b) -> Int` and `distance_at_most(a, b, limit) -> Int?`, Levenshtein over scalars;
  - `lines(old, new, *, max_cost: Int?) -> [LineEdit]`, Myers minimal in linear space. Ties delete before insert. Lines compare byte-exact including their ending, and exceeding the cost reports an explicit result rather than truncating silently;
  - `unified(old, new, *, old_name, new_name, context: Int{3}) -> String`: GNU-compatible, with `-0,0` for an empty side and `\ No newline at end of file`;
  - optionally `apply(text, patch) -> String PatchError!`, strict with no fuzz.
- **Consumers collapse onto it:** `Testing.unified_diff`, `jet_format_unified_diff`, the `Codemod` dry-run diff, DevServer queries, the eight edit distances, and (as a runtime twin under I9) `AssertDiff`.

---

## 4. Adversarial attack matrix

|#|Claim under attack|Attack|Result|
|---|---|---|---|
|A1|"c3 verified: ties-to-even everywhere"|`percent(0.015,0)` and `percent(1e307,0)`|**Broken** for percent (F1). A new criterion is needed; c3 cannot be reopened.|
|A2|"One kernel" (D-FMT-DECIMAL-TIES1)|`TextFmt.jet` exports a second decimal formatter; `ProgressState.jet` carries a third|**Broken in structure.** `TextFmt` appears dead, and a build must prove it before deletion. `progress_fixed2` is live: fold it in, or keep it as a recorded twin with a shared witness table (§3.1).|
|A3|Ballot sizing "~287–308 files"|counted with `git grep` (F3)|**Wrong**: 1,153 `.jet` files. The decision still holds. The cost is codemod and review time, not design.|
|A4|"Reuse `String.pad_*` and delete Fmt's pad" leaves output unchanged|multi-grapheme fills|**Output changes** (F4). Within ratified scope; disclose in the commit and in the goldens' reasons.|
|A5|Selector deletion can land in one commit|7.9k sites must compile against a compiler without selectors|**Infeasible in one step.** Three waves: (1) `:Debug` via the existing `.debug()`; (2) prelude availability, then the style selectors; (3) delete the grammar.|
|A6|Prelude re-export is free|`Fmt.jet` imports `core.text`|**Cost:** every program loads Unicode tables. Mitigated by the light trait unit plus an artifact check (§3.2).|
|A7|`{x=:Pretty}` migrates mechanically|the label reprints the receiver expression|**Fails.** One manual site (F6).|
|A8|Deleting selectors deletes the Debug render path|`debug()` trace and receiver display use `debug: true` (`Direct.jet:309,402`)|**Must keep** the `BodyStrPart` debug flag and `IRRender.Debug`.|
|A9|`{n.debug()}` costs the same as `{n:Debug}`|the scalar route writes straight into the builder (`BuildExpr.jet:4862`)|**Possible allocation regression for scalars.** The worker measures with `jet perf`. If it regresses, the codemod rewrites scalar `{n:Debug}` to `{n}` only where Debug and Display are proven identical for that type. No compiler routing by method name.|
|A10|The codemod is a regex|backtick raw tests, DSL bodies, doc-test examples, `.tower` data|**Regex alone is unsafe.** It must be token-aware, skip raw strings, migrate `///` doc examples, and never touch `Tools/Tower/.tower`.|
|A11|c14 is fixable|E0152 retired; I4 forbids reuse|**Not as written.** The orchestrator or the owner decides.|
|A12|A Core Locale is consistent with ratified law|D-I18N1=A gives number/date formatting to the i18n package|**Conflict.** B1 must amend or confirm D-I18N1 by name.|
|A13|Locale formatting can delegate to ICU-style rounding|Intl prints fr-FR `percent(0.125)` = `13 %`; Jet's ties-even gives `12 %`|**Must not delegate.** The digits come from Jet's kernel. The owner must know that output will differ from browsers on ties.|
|A14|Strict locale parsing is simple|fr-FR grouping is U+202F, the percent space is U+00A0, users type U+0020; CLDR 42 moved en-US AM/PM spacing to U+202F, a widely reported parser break|**Ballot edge:** define an equivalence set of spaces and minus signs, and reject misplaced grouping.|
|A15|One diff rule can serve every consumer|the formatter strips CR, Testing keeps it|**The formatter's rule is a defect** (an empty diff on a CRLF-only change). Byte-exact comparison is the single rule.|
|A16|Edit distance is one meaning|bytes vs scalars give `café`/`cafe` = 2 vs 1|**Diverges.** B2 fixes the unit to scalars.|
|A17|A context-diff/HTML output is needed|no consumer in the tree; canvas renders from edits|**Fails I8 without a consumer.** Recommend omitting both.|
|A18|`Core/Format` is needed|everything lives in `core.text.fmt`|**No.** One home.|
|A19|D-FMT-METHODS1 alone authorizes deleting the selectors|four older selector rulings are ratified with no supersession (F10)|**Gap.** The grammar deletion waits for the orchestrator's supersession record (N8).|
|A20|`fmt.pretty` and `Debug.pretty()` can both stay public|D-CORE-ONE-NAME1=A, I8|**Two names for one job.** `.pretty()` survives; `fmt.pretty` becomes the internal kernel (§3.2).|
|A21|Owning "rows 307-308" of `RuntimeCExports.jet` is a safe edit|line 1: "Generated by Tools/Agent/RuntimeGenerators.jet; do not edit"|**Hand-editing a generated file.** Regenerate it with the tool; the same rule applies to `hot-text.list` (§1.2).|

---

## 5. Verdict, binding cutover, proofs, gaps

### 5.1 Binding cutover list (implementable now, under the ratified decisions)

|Item|Delete|Migrate / update|Keep|
|---|---|---|---|
|Percent and kernel|`percent`'s `n * 100.0`; `TextFmt.jet` `rt_fmt_decimal`/`rt_fmt_grouped`, `jet_fmt_decimal_into`/`jet_fmt_grouped_into`, `RuntimeRoutes.jet:223-224` (once proven dead)|`Fmt.jet` `float_fixed_scaled`; F32 and Float percent; `progress_fixed2` folded in, or kept with the shared witness table (§3.1); `RuntimeCExports.jet` regenerated by `jet Tools/Agent/RuntimeGenerators.jet`, never hand-edited; the `ref.S:21` comment; A5 tooling sites|`jet_fmt_quantity_into` (plus a parity row)|
|Selector grammar|`EffectsSurface.jet:116-126`; `StrSelector*` in `AST/Expressions.jet:217-300`; `parser_parse_string_format` (`Parser/Expressions.jet:1820`) and the helpers at 1855, 1889 and 1920; formatter selector code in `Formatter/Expressions.jet`; `Sema/Expressions/Selectors.jet`; `FailureMarks.jet:271` `sema_failure_marks_require_selector`; IR selector lowering (BuildRoutes, BuildExpr, BuildTypes, BuildOwn, FieldRefs); codec rows (SyntaxCodec, ASTCodec, EmitAST); the LSP `CallableSummary` selector path; `E0914` (`Diagnostics.jet:12842`)|E0434 text (5614), L0537 meaning (6901), the parser extra-token message (1760), `Compiler/JetSema/Source/Sema/CoreUsage.jet`; `Compiler/JetCLI/hot-text.list` regenerated after the batch build (§6 rules), never hand-pruned|the `debug` flag in `BodyStrPart`, `IRRender.Debug`, `{x=}`|
|Pad|`fmt.pad`, `Align`, `pad_fill`, `__format_pad*` (`Fmt.jet:120-143`), `FormatPad*` roles (`Core/Builtins/Builtins.jet:87,366-367`), `rjust`/`ljust` (`String.jet:219,227`, `BuiltinMethods.jet:168-169`, conformance corpora `Parse/rjust.jet` and `Parse/ljust.jet`)|`fill: String{" "}` defaults on `pad_start`/`pad_end`/`center`; every `fmt.pad` caller (8 `.jet` files by the F4 command; W5 re-runs the census)|`KernelTextWidth.fill_columns`|
|Prelude surface|public `fmt.pretty` (§3.2; after N8)|7 style traits plus a light kernel unit exported from `core.prelude`; `hex(digits: Int{0})`, `grouped(digits: Int{0})`; `Debug.pretty()` default over the internal pretty kernel; `pretty` added to the E0311 secret-bearing list (`Compiler/JetSema/Source/Sema/Expressions/MethodRoutes.jet:170-173`)|`Digest256.hex()` (`Core/Crypto/Crypto.jet:201`) and `Digest512.hex()` (`:231`)|
|UI snapshots|`debug_unknown_selector`, `E0112_selector_number_not_int`, `E0112_style_selector_needs_trait_impl`, `failure_mark_selector_recovery_takes_a_value`, `failure_mark_selector_required` (+ `.fixed.jet`), `failure_mark_unused_on_core_selector`|re-bless every snapshot whose echoed source changed; add one case proving `{x:Debug}` gives the ordinary parse error|`crypto_secret_debug` (migrated)|
|Examples|—|`Examples/Text/{FormatSelectors,ComputedSelectors,PrettyInterpolation,HumanFormat}.jet`, `Examples/Types/Traits/LanguageFormTraits.jet`, and every `:Debug` example. Selector-named examples are renamed to the method concept, per the example-name guard|I5: each method keeps a golden|
|Docs and registry (c17–c19)|selector prose|`Docs/Spec/spec.md:70-89,2320-2360`; `Docs/Spec/Reference/core-library.md`; the other `Docs/Spec` selector mentions; `Fmt.jet:7-16,197-289`; `Traits.jet:242-251`; a `Docs/Spec/syntax-decisions.md` `###` section under `## Ratified` (c18); `jet self devtools grammars` output in `Tools/Editors/Vscode/Syntaxes/jet.tmLanguage.json`, `Tools/Editors/jet.tmGrammar`, `Tools/Editors/Vscode/extension.js` (c19)|`Docs/Audits/**` (history)|

### 5.2 Acceptance proofs (run on the batch compiler and record its identity)

1. **Percent and kernel.**
   - `Fmt.jet` `#Test` rows and `Tests/Run/TextUnicode/FmtContract.jet` rows for every F1 witness, `-0.015` → `-1%`, F32 `0.015` → `1%`, and the law `percent(x,f)` ≡ shifted `decimal(x,f+2)` over the witness set.
   - Command: `jet test Compiler --profile golden --filter TextUnicode/FmtContract` on O0, O1 and O2, plus a comptime row (`#Comptime` call equals runtime) and a web run.
   - A build proving `jet_fmt_decimal_into` has no reference before deletion: a symbol check on an O2 artifact plus `git grep`.
   - `jet Tools/Agent/RuntimeGenerators.jet --check` passes after the regeneration.
   - `progress_fixed2`: either `git grep -n progress_fixed2` is empty (folded), or the shared witness table passes in both `ProgressStateTests.jet` and `FmtContract.jet` (kept twin, recorded on N2).
2. **Method surface.**
   - All nine methods and the three pad defaults with no `use` line, on O0/O1/O2/comptime/web.
   - `secret.pretty()` gives E0311 (UI snapshot).
   - `Digest256.hex()` and `Digest512.hex()` (`Core/Crypto/Crypto.jet:201,231`) still pass their existing tests.
   - `{x=}` output is unchanged.
   - `loop!` and the generic `{x.hex(2)!}` failure mark are covered by cases.
   - `fmt.pretty` is absent from the public surface (`jet Tools/Agent/CoreSurfaceLedger.jet --check`), and its kernel rows pass as `#Test` rows.
   - `jet test Compiler --profile ui Tests/UI/<each new or renamed snapshot>`.
3. **Deletion.**
   - `git grep -nE '\{[^}{]*:(Debug|Pretty|Fixed|Hex|Bin|Oct|Grouped|Sci|Percent|Pad|PadLeft|Unit)\b'` over everything except `Docs/Audits/**` and `Tools/Tower/.tower/**` returns only raw/DSL test text that the worker lists.
   - `Tests/Guards/greenfield.jet` and `Tests/Guards/retirement_ratchet.jet` gain the retired forms.
   - `jet test Tests/Guards`, including `Tests/Guards/diagnostics_coverage.jet` after E0914 is removed.
   - `jet Tools/Perf/HotText/run.jet --check` passes on the regenerated list.
4. **Equivalence of `:Debug` → `.debug()`.** A witness file covering Int, Float (−0.0, NaN, 1e16), Bool, Char, escaped String, Option, enum, struct, List, Map, a secret type and an error value, with identical output on O0/O1/O2. A `jet perf` allocation comparison on a scalar `{n:Debug}` loop, recorded on the card.
5. **c3 evidence preserved.** The `tie` witness (0.125 at two places → `"0.12"`, `FmtContract.jet:85-86`) still passes in method spelling (`{tie.fixed(2)}`) on O0/O1/O2 after W5.
6. **Close gate.** Repo-wide `jet check --keep-going` and `jet test Tests/Guards`, with zero new failures against the last full-suite baseline.

### 5.3 Gaps → criteria and ballots for the orchestrator (workers never write these)

|ID|Kind|Proposed text or disposition|
|---|---|---|
|N1|new criterion|"`fmt.percent` and `PercentFormat` (Float, F32) round the exact binary value ×100 once, ties-to-even: `percent(0.015,0)=="1%"`, `percent(0.005,0)=="1%"`, `percent(0.0015,1)=="0.2%"`, `percent(1e307,0)` prints the exact grouped integer (never `inf%`); FmtContract rows on O0/O1/O2/comptime/web."|
|N2|new criterion|"One fixed-precision kernel: no second decimal/grouped formatter exists in `Compiler/JetRuntime` or `Core`, except a twin recorded here with its reason and a shared witness table; `progress_fixed2` (`Compiler/JetRuntime/Source/ProgressState.jet`) is folded into the kernel or recorded as such a twin; `fmt.quantity` and the runtime quantity display share a parity witness."|
|N3|new criteria|Transcribe D-FMT-METHODS1's own proof list onto the card. Today only the generic c17–c20 carry it. Scope: tiers, E0311 `pretty`, `Digest256.hex`, `{x=}`, parse errors for removed syntax, the deleted snapshots, and the light prelude unit with its artifact check (§3.2, A6).|
|N4|disposition|c14 is stale (F7). The orchestrator or the owner decides; a worker must not reword it.|
|N5|verification|c8 is met but not verified; it needs a fresh reviewer.|
|N6|ballot correction note|Record on the D-FMT-METHODS1 ballot record, via the orchestrator, the actual site count (F3) and the pad-output change (F4). The decision is unchanged.|
|N7|scope question for the orchestrator|Whether D-FMT-METHODS1's "pad on `String` only" also deletes the free functions `text.pad_*` (`Text.jet:467-481`). Recommend yes, under D-CORE-ONE-NAME1.|
|N8|new criterion, gating W6|"Before the selector grammar is deleted, the orchestrator records that D-FMT-METHODS1 supersedes D-FMT-INTERP1=A, D-FMT-INTERP3=B, D-FMT-PRETTY1=A (including the public `core.fmt.pretty(value)`) and D-FMT-PLAIN1=A, stating what carries over (plain `fixed`, grouped `grouped`) and what is replaced (the selector rail and rows, the E0914 valid set, `:Pretty`)." If the orchestrator judges any part outside D-FMT-METHODS1's scope, that part goes to the owner as a ballot. W6 does not start until N8 is recorded.|
|N9|evidence note, c3|c3 is verified, and its evidence includes `{tie:Fixed(2)}` (`FmtContract.jet:85`), a form this cutover removes. After W5, the orchestrator notes on c3 that its evidence moved to `{tie.fixed(2)}` with the same expected `"0.12"`. Nobody rewords or reopens c3.|
|B1|**owner ballot** (c5)|Locale, §5.4|
|B2|**owner ballot** (c6)|Diff operations, §5.5|
|—|adjacent cards|A1 to the Core/Text HTML owner; A2 to the same; A3 to D-CORE-ONE-NAME1's successor card; A4 to the G7 perf card; A5 is covered by W1; the F9 formatter CR/no-newline defect goes to the `jet fmt` owner, or to B2 if ratified first.|

### 5.4 Draft ballot B1 — explicit Locale (c5)

**Question.** Where does locale-aware number and date formatting and parsing live, and what is its surface? This ballot also settles the overlap with D-I18N1=A.

|Option|Shape|Pros|Cons|
|---|---|---|---|
|**A (recommended)**|`core.text.Locale` value plus methods (`de.grouped(x,2)`, `de.parse_decimal`, `de.format_date(d,.Long)`, `de.parse_date`); pinned CLDR-subset per-locale assets; no default and no env read except an explicit `Locale.from_env()` behind `Env.Read`. D-I18N1's package keeps message catalogs and plural selection and *consumes* Core Locale (D-I18N1 amended for number/date)|one kernel, explicit, every tier (I9), data sliced per locale|amends a ratified decision; Core grows a data asset|
|B|Locale and its data live only in the i18n package (D-I18N1 as written); Core exposes a `NumberSymbols` record hook on the kernel; c5's witnesses move to the package|Core stays locale-free|two places shape number text; c5 is rewritten by the orchestrator or the owner|
|C|Core mechanism (`Locale`, symbol layer, parser) with no data; users or packages supply tables|smallest Core|every user reinvents CLDR; no witness without data|

**Sub-questions for the owner:**
1. The locale set to ship. Options: only root plus the witness locales (en-US, de-DE, fr-FR, ja-JP, hi-IN, ar-EG), the CLDR "modern" set, or full CLDR.
2. Whether `Locale.from_env()` exists.
3. The date styles in scope (Short, Medium, Long, Full; Gregorian only, with `-u-ca-*` rejected).
4. Lenient-parse equivalences (U+0020, U+00A0 and U+202F all match a space-class separator; `-` matches U+2212).
5. Two-digit years in short patterns: parse rejects them, or uses a stated pivot.

**Edge cases the criteria must name:**
- fr-FR U+202F grouping and U+00A0 before `%`; de-CH `'`; hi-IN 3;2 grouping; U+2212 minus (fi-FI).
- Arabic-Indic digits and RTL bidi marks.
- ja-JP `2026年12月14日`; genitive month names (ru).
- `01/02/2026` meaning 2 Jan in en-US and 1 Feb in fr-FR (the case for explicitness).
- The display width of NNBSP inside `pad_*`.
- Ties: output differs from browsers' Intl (A13).
- No setlocale, no `LANG` read at startup (#6533).
- Turkish casing and collation stay outside Locale.
- Pinned CLDR version.
- An artifact check that unused locale data is absent.
- HTTP dates stay fixed.

### 5.5 Draft ballot B2 — text diff operations (c6), one sub-question per public operation

|Sub|Operation|Recommended|Alternatives|
|---|---|---|---|
|B2a|`distance`, `distance_at_most`|Levenshtein over scalars; the caller normalizes (NFC)|OSA (transpositions); graphemes; plus a normalized `similarity -> Float`|
|B2b|`lines(old,new,*,max_cost)`|Myers minimal, linear space; ties delete before insert; byte-exact lines with their endings; over `max_cost`, an explicit whole-replace result|patience or histogram; the Testing cell cap|
|B2c|`unified(…, context: Int{3})`|GNU-compatible: `-0,0` for an empty side, the no-newline marker, `git apply` round-trip|keep the formatter's `-U0` as `context: 0` (subsumed)|
|B2d|context format, HTML output|**omit** (no consumer, A17)|provide `context(…)`; `html(edits)` via the one HTML escape|
|B2e|`apply(text, patch) -> String PatchError!`|strict, no fuzz; gives the round-trip property `apply(old, unified(old,new)) == new`|omit (git remains the applier); GNU-style offset/fuzz|

**Consumers that migrate on ratification:**
- `Core/Testing/Testing.jet:2090` (keeping its full-context mode as `context:` large, or adopting 3: owner sub-question);
- `Compiler/JetParser/Source/Formatter/Formatter.jet:3316`, together with `Compiler/JetCLI/Source/CLI/Format.jet`, `Compiler/JetCLI/Source/CLI/ExternalFormat.jet` and `Compiler/JetDevServer/Source/Canvas/QueryActions.jet`;
- `Compiler/JetCLI/Source/CLI/Codemod.jet:1715`;
- `Compiler/JetRuntime/Source/AssertDiff.jet:214` (as the runtime twin, with a parity witness);
- the eight edit distances (F9).

**Witnesses:**
- `a\nb\n`→`b\na\n` (tie rule);
- CRLF-only change;
- a missing final newline on each side;
- an empty old file and an empty new file;
- `café`/`cafe`;
- a cost bound exceeded.

---

## 6. Worker briefs

**Rules for every worker:**
- Never write to Tower, and never reword criteria. Results go to the orchestrator.
- No broad git commands; commit only your own paths.
- Scratch and codemod tools live outside the repo (`Tools/Agent/roots.env`) and are deleted when the batch lands.
- Zero per-worker compiler builds. Workers verify with the current batch compiler; the orchestrator runs one build per batch under the `mkdir` lock. At most 3 workers run at once.
- **Generated files are never hand-edited.**
  - `RuntimeCExports.jet` is regenerated with `jet Tools/Agent/RuntimeGenerators.jet` and checked with `--check`. The tool needs no build.
  - `RuntimeInterface.jet` comes from the runtime pack build.
  - `Compiler/JetCLI/hot-text.list` is regenerated by the orchestrator after the batch's one build, while the heavy-job lock is still held: `node Tools/Perf/HotText.mjs --jet <the built jet>` (needs `$CC` and ptrace), then `jet Tools/Perf/HotText/run.jet --check`. The regenerated list lands in the same commit. Every batch that deletes or renames a function named in the list needs this step, because the precommit ratchet rejects rows that name no declared function.

### Cross-plan overlaps

Concurrent writers need disjoint paths. These files are also owned by other plans prepared on the same tree: the #7077 c3–c7 plan, the #7066 c3 Part C plan and the #6880 Core OS/net/process review. A lane listed here never shares a batch with the other owner. The later batch re-anchors every locator by symbol.

|File|This review|Other owners|Rule|
|---|---|---|---|
|`Compiler/JetIR/Source/RuntimeRoutes.jet`|W1 (rows 223-224)|#7077 W1 (`Compiler/JetIR/**`)|W1 owns the whole file for its batch; a line range is not a disjoint path|
|`Compiler/JetFoundation/Source/Registry/RuntimeCExports.jet`, `RuntimeInterface.jet` (generated)|W1 (regenerate)|#6880 W1 (regenerate)|never in the same batch as #6880 W1|
|`Compiler/JetSema/Source/Sema/Expressions/MethodRoutes.jet` (E0311 list, :170-173)|W4|#7077 W2; #6880 W3|W4 waits until both have landed|
|`Core/Prelude/Prelude.jet`|W4|#7066 Part C (deletes its 24 language structs; uncommitted edits pending in that lane)|W4 starts from the tree after #7066 Part C lands|
|`Compiler/JetCLI/hot-text.list` (generated)|regenerated after W1/W6 builds|#7077 and #7066 (regenerated after their builds)|regenerated once per batch by the orchestrator, after that batch's build|
|repo-wide `:Debug` codemod (~1,100 files)|W2a/W2b|touches files owned by every other lane|runs alone, in a quiet window with no other lane writing|

### Wave 1 — needs no compiler change

**W1 — Exact percent and the single kernel (N1, N2).**
- **Owns:**
  - `Core/Text/Fmt.jet` and `Tests/Run/TextUnicode/FmtContract.{jet,out}`;
  - `Compiler/JetRuntime/Source/TextFmt.jet`, `Compiler/JetRuntime/Source/ProgressState.jet` and `Compiler/JetRuntime/Tests/Fragments.fixture/ProgressStateTests.jet`;
  - `Compiler/JetIR/Source/RuntimeRoutes.jet` (whole file for this batch);
  - the outputs `jet Tools/Agent/RuntimeGenerators.jet` rewrites (it touches `RuntimeCExports.jet`; any other rewritten output is listed in the commit body);
  - the comment at `Tools/Perf/AsmParity/Binparse/ref.S:21`, `Tools/Perf/AsmParity/AsmParity/run.jet:851` and `Tools/Perf/Scaling/Reports/Source/Report.jet:34`.
- **Steps:**
  1. Add the failing F1 rows first.
  2. Implement `float_fixed_scaled` (§3.1).
  3. Route percent through it.
  4. Add the percent law rows and the quantity parity row.
  5. Prove the `TextFmt` exports are unreferenced (grep, then a symbol check on the batch artifact), then delete them and the two `RuntimeRoutes.jet` rows. If they are referenced, report to the orchestrator and do not delete.
  6. Run `jet Tools/Agent/RuntimeGenerators.jet`, then `jet Tools/Agent/RuntimeGenerators.jet --check`.
  7. `progress_fixed2`: fold it into the kernel if the progress renderer can take kernel output. Otherwise add the shared witness table to both test files and report the kept-twin reason to the orchestrator for N2.
- **Leave alone:** every selector site, including FmtContract's selector rows 85–94 (W5 owns those later), `String.jet`, and `Prelude`.
- **Proof:** the §5.2 item 1 commands; `jet test Compiler --profile cases --filter fmt_decimal_`.
- **Lands:** batch 1. The runtime deletion needs the orchestrator's build. Not in the same batch as #6880 W1 or #7077 W1.

**W3 — Docs and registry drafts (c17, c18, prose for c19).**
Drafts during batch 1, and lands only with W6.
- **Owns:** `Docs/Spec/spec.md`, `Docs/Spec/syntax-decisions.md`, `Docs/Spec/Reference/core-library.md` and the other `Docs/Spec` selector mentions, plus `Docs/Research` only if it is live documentation and not dated findings.
- **Do not touch:** `Docs/Audits/**` and all code.
- **Proof:** `jet test Tests/Guards --filter decisions`; `jet Tools/Agent/AgentDocFlags.jet --policy-only`.

**W2a / W2b — the `:Debug` → `.debug()` codemod.** Runs in its own quiet window after batch 1 lands. No other lane from any plan writes during it.
- **Split:** W2a owns `Compiler/**` and `Core/**`, except the wave-3 deletion set. W2b owns `Tests/**`, `Examples/**`, `Tools/**` (except `Tools/Tower/.tower/**`) and `Jetpack/**`.
- **Tool:** one throwaway token-aware script in scratch, shared read-only by both workers. Its rules:
  - rewrite only holes in non-raw string literals and `///` doc examples;
  - a postfix-chain receiver stays bare, and anything else gets parenthesized (`{(a + b).debug()}`, `{(-x).debug()}`);
  - `{x:Debug!}` / `!!` keep their marks;
  - skip backtick raw text and DSL bodies;
  - output a skip list.
- **Do not touch:**
  - `Compiler/JetParser/Source/Parser/Expressions.jet`, `Compiler/JetParser/Tests/Parser/**` selector cases, `Compiler/JetSema/Source/Sema/Expressions/Selectors.jet`;
  - the UI snapshots slated for deletion (§5.1);
  - `Docs/**`, `Tools/Tower/.tower/**`;
  - unrelated "selector" features (F3).
- **Proof:**
  - `jet check --keep-going` repo-wide;
  - the §5.2 item 4 equivalence witness on O0/O1/O2 and the `jet perf` scalar comparison (W2a);
  - UI re-bless only where an echoed source line changed (W2b), with a per-file reason;
  - filtered golden/cases runs for touched directories. No unfiltered suites.
- **Lands:** batch 1b, alone. Size: 1,097 files and 7,854 holes by the F3 command; the tool's own census is authoritative.

### Wave 2 — after batch 1b's build

**W4 — Prelude availability, pad defaults, `rjust`/`ljust` removal, one pretty name.**
- **Owns:**
  - `Core/Prelude/Prelude.jet`;
  - a new light Core unit for the traits and kernel (W1's kernel is moved, not copied);
  - the trait region and `pretty` of `Core/Text/Fmt.jet` (W1 has landed by now);
  - `Compiler/Prelude/Traits.jet`;
  - the E0311 secret-bearing list in `Compiler/JetSema/Source/Sema/Expressions/MethodRoutes.jet:170-173`;
  - `Core/Text/String.jet:215-233` and `Compiler/JetFoundation/Source/Registry/BuiltinMethods.jet:167-173`;
  - `Core/Text/Text.jet:467-481`, only if the orchestrator answers N7 yes;
  - the `rjust`/`ljust` callers and corpora;
  - the 18 `fmt.pretty` calls outside the W5 rows: FmtContract rows 31–36, `kernel_fmt.jet:13-18` and `Tests/Conformance/Corpus/Core/Text/Fmt/pretty.jet`, which become `#Test` rows beside the internal kernel.
- **Preconditions:** #7066 Part C and the `MethodRoutes.jet` lanes of #7077 W2 and #6880 W3 have landed. The removal of public `fmt.pretty` waits for N8 (§3.2).
- **Proof:** §5.2 item 2; the hello-world artifact contains no Unicode table symbols (A6); `jet Tools/Agent/CoreSurfaceLedger.jet --check`.
- **Lands:** batch 2, with one build.

**W5 — Style-selector codemod.** Prepare during W4; apply after W4 lands.
- **Owns:** every remaining `:Fixed|:Hex|:Bin|:Oct|:Grouped|:Sci|:Percent|:Pad|:PadLeft|:Unit|:Pretty` site from its own census (the F3 command gives 283 holes in 75 `.jet` files as a floor). This includes:
  - `Examples/Text/*Selectors*`, `Examples/Text/PrettyInterpolation.jet` (the manual F6 site) and `Examples/Types/Traits/LanguageFormTraits.jet`;
  - FmtContract rows 85–94;
  - every `fmt.pad` caller (8 `.jet` files by the F4 command; the census is authoritative).
- **Rewrites:**
  - `:Unit(bare)` becomes `fmt.quantity(d.raw())`, and `:Unit(name)` becomes `{d}`;
  - numeric pads become `"{n}".pad_end(w, …)`;
  - each multi-grapheme fill whose output changes is listed in the commit body.
- **c3 evidence:** rows 85–86 keep the 0.125 → `"0.12"` ties-even witness, spelled `{tie.fixed(2)}` with the same expected text. The rows are migrated, never dropped. The orchestrator records the migration on c3 (N9).
- **Proof:** filtered goldens for every touched example on O0/O1/O2 (plus web where the example runs on web); §5.2 item 5; `jet check --keep-going`.
- **Lands:** batch 2b.

### Wave 3 — after every site is gone and N8 is recorded

**W6 — Delete the selector grammar** (the §5.1 "Selector grammar", "Pad" deletions and "UI snapshots" rows).
- **Precondition:** The orchestrator has recorded N8. Without it, W6 does not start.
- **Also lands:** W3's docs, the `EffectsSurface.jet:116-126` deletion (c17), and the grammar regeneration with `jet self devtools grammars` (c19).
- **Re-bless:** snapshots affected by the E0434 and L0537 text changes (c20), plus the new parse-error case for `{x:Debug}`.
- **Keep:** the `debug` flag and `IRRender.Debug` (A8).
- **Do not touch:** unrelated "selector" features (F3), or `Compiler/JetCLI/hot-text.list`. The orchestrator regenerates the list after the build (§6 rules).
- **Proof:** §5.2 items 3 and 6.
- **Lands:** batch 3, with one build. The orchestrator then runs the targeted close gate.

### Blocked until a ballot is ratified (no worker starts)

- **W7 — Locale (B1).** A scratch CLDR generator that produces per-locale assets, plus the `Locale` value and symbol layer on the W1 kernel. It needs the `Text/LocaleFormat` golden (c5's proof name) with the §5.4 witnesses on every tier, and an artifact slicing check.
- **W8 — Diff (B2).** `core.text.diff` on the linear-space Myers kernel (lifted from `Formatter.jet:3386`), then the consumer migration listed in §5.5. It needs the `Text/DiffContracts` golden (c6's proof name) with the §5.5 witnesses, and a round-trip property if B2e is accepted.

### Scheduling summary

|Batch|Workers (≤3 concurrent)|Heavy job|
|---|---|---|
|1|W1 (W3 drafting)|one build, hot-text regeneration, filtered tests|
|1b|W2a, W2b, alone in a quiet window|one build plus filtered tests|
|2|W4 (W5 prepares) → W5 applies|one build per sub-batch, hot-text regeneration where functions moved|
|3|W6 (+W3 docs), after N8|one build, hot-text regeneration, the close gate|
|after B1/B2|W7, W8|one build each|
