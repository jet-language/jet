# Grammar literals design review: behavior → source → proof (2026-11-25)

This is an adversarial review of the grammar-literal design and build plan for
card #7036. It checks each claim against the source at dev `e1d1b579653`,
and the plan is repaired in place. Each row gives a behavior the plan relies
on, the source that shows today's state, and the proof that will hold the
behavior once built. A proof marked *planned* names an item of the plan; that
proof does not exist yet.

Decisions involved:

- D-TEXTHEAD-TYPE1=A: one pure `check` for literals and `Type.from`.
- D-TEXTHEAD-HOLES1=A: `check` sees `{}`-joined text; no literal fails at run
  time.
- D-META-LADDER1: types from text need Generate, Types and Raw.
- D-META-CODE1: items are built as trees, never as text.
- D-GENERIC-TYPEFN1: archived on 2026-10-29.
- The owner's P31 approval (2026-11-25) of the declaring form, the standard
  notation, the CheckedText change, the Core names, and the Sh and HTML
  refusals.

## 1. Mechanism

| # | Behavior | Source | Proof |
|---|---|---|---|
| 1.1 | A checked head's `check` runs as Core code in the compile-time child; only pass or fail returns | `Compiler/JetSema/Source/Sema/Expressions/Constructors.jet:2023-2177`; `ComptimeFunctions.jet:32` | `Tests/Cases/CheckedText/checked_text_hooks_check_encode_and_build.case` (exists) |
| 1.2 | No existing mechanism makes nominal types with computed fields and recursive code from a literal in library code. Marker expand allows a fixed set of methods; declared blocks are statements; `meta.add`/`b.generate` are root-only; root `#loop` cannot loop fields | `Sema/Registration/Derives.jet:421`; `UserTemplates.jet:901-914`; `Docs/Spec/spec.md:7563-7597` | planned: `Tests/Cases/GrammarLiterals/types_are_generated.case` (G-B9) |
| 1.3 | A root `#loop` waiting on a `#run` value costs a whole probe compile | `Compiler/JetDriver/Source/Driver/Pipeline.jet:~5959-5971`; `Sema/Registration/Items.jet:733-741` | `Tests/Cases/ComptimeInputs/comptime_root_loop_waits_on_run_value.case` (exists); planned: Throughput gate G-P1 |
| 1.4 | The declaring head is found by `use`-table identity, not by spelling. Today's boundary heads are a spelling list | `Compiler/JetFoundation/Source/Facts/Checked.jet:134`; `Loader.jet:4589` | planned: `Tests/Cases/GrammarLiterals/declaring_head_is_found_by_identity.case` (G-B7) |
| 1.5 | Core derive expansions are recorded in the Core bodies file; Core grammar plans follow that pattern | `Sema/CoreBodies.jet:960-1052` | planned: `Tests/Cases/GrammarLiterals/core_grammar_plan_comes_from_the_core_record.case` (G-B8c) |
| 1.6 | `Type.from` and the run-time check use the same `check(text)` (E0907). The amended trait must keep one pure check | `Constructors.jet:1862-2021` | `Tests/Cases/CheckedText/dynamic_checked_text_from_keeps_the_shared_error_report.case` (exists) |
| 1.7 | A rejected literal stops the build; the reason is sniffed from fields | `Pipeline.jet:3338-3349, ~3378` | planned: `Tests/UI/checked_text_reports_every_literal.jet` (G-B6) |

## 2. Heads (I1)

| # | Behavior | Source | Proof |
|---|---|---|---|
| 2.1 | Today SQL accepts any text, and a list hole binds its display text | `Core/DB/DB.jet:325-346` | planned: `Tests/Cases/GrammarLiterals/sql_head_holes_typed_by_position.case` (G-D14) |
| 2.2 | SQL expression holes need one `Operand` slot chosen by hole type. Separate `Value` and `Name` slots collide | design §8.4 | planned: G-D14 |
| 2.3 | HTML picks the escaping with a run-time state machine. It has no rule for `on*`, `style`, `srcdoc` or `srcset`, and passes a `URL` hole as is | `Core/Text/HTML.jet:115-205` | planned: `Tests/Cases/GrammarLiterals/html_head_escapes_by_position.case` (G-D21); ballot B8 |
| 2.4 | Sh splits on whitespace (newline included), so `a{x}b` gives three items; a `String` may be the program | `Core/Process/Process.jet:142-164` | `Tests/Cases/CoreLibPartsPlatform/core_process_sh_typed_text_keeps_each_hole_one_argv_item.case` (exists); planned: G-D23; ballot B7 |
| 2.5 | URL parses again through a nonce marker | `Core/Net/URL.jet:171-298` | planned: G-D24b |
| 2.6 | DateTime parses again in `build` | `Core/Time/Time.jet:1182-1199` | planned: G-D26 |
| 2.7 | Regex runs `core.regex` in the compiler process | `Constructors.jet:2340-2393`; `Core/Regex/Regex.jet:706-1066` | `Tests/Cases/DSLBlocks/regex_typed_head_owns_backslashes_but_rejects_holes.case` (exists); planned: G-D30 |
| 2.8 | spec.md:97 says `^` where the code escapes `&` | `Docs/Spec/spec.md:97`; `Core/Text/HTML.jet:186-189` | planned: G-C2 |
| 2.9 | HTML attribute classes and the URL scheme rule follow Go's `html/template`: `attrTypeMap` and `attrType` (the `data-` and `prefix:` stripping, `on*` as script, and the `src`/`uri`/`url` heuristic), and `isSafeURL` (`http`, `https` and `mailto` only, when a `:` comes before any `/`) | Go `src/html/template/attr.go`, `url.go` (read 2026-11-25) | planned: G-D20b, G-D21 |
| 2.10 | The SQL fallback keywords already exist as data in the Lemon port, so the grammar's `fallback_keyword` rule is checked against them, not copied | `Core/DB/Engine/ParseTables.jet:1-14, 6013` | planned: `Core/DB/Tests/SQLGrammar.jet` (G-D1) |

## 3. Plan mechanics

| # | Behavior | Source | Proof |
|---|---|---|---|
| 3.1 | Test filters match repository-relative row IDs; a filter that matches nothing fails. `audit`, `spec`, `reference` and `db_policy` are invalid filters | `Docs/Spec/Reference/cli.md:1270-1298`; `Compiler/JetTestKit/Source/Exec.jet:53-67` | every §15 proof cell rewritten |
| 3.2 | `jet self devtools grammars` has no `--check`; a case is the guard | `Compiler/JetCLI/Source/CLI/Front.jet:3370`; `EditorGrammars.jet:118` | `Tests/Cases/Grammar/editor_grammars_match_generated_sections.case` (exists) |
| 3.3 | Diagnostics are declared in `Compiler/Prelude/Diagnostics.jet`. The generated rows refuse unreported codes, so each code lands with its reporter | `Tools/Agent/DiagnosticRows.jet:1-38` | `jet Tools/Agent/DiagnosticRows.jet --check` |
| 3.4 | `Tests/Cases/Grammar/` is Jet's own grammar; new cases go under `Tests/Cases/GrammarLiterals/` | `Tests/Cases/Grammar/` | — |
| 3.5 | A new Core module needs a layer and `Core.rows` rows | `Core/package.jet:7-12`; `Compiler/Prelude/Core.rows:196-197` | `jet Tools/Agent/CoreSurfaceLedger.jet --check` (G-A1) |
| 3.6 | The compile-throughput gate exists and judges CPU and instructions against a seed | `Tools/Perf/CompileThroughput/Throughput.jet:71-94` | planned: G-P1, G-P2 |
| 3.6a | A compile-time value is drawn from an algebra (`Int`, `Float`, `Bool`, `Char`, `String`, enums, lists, structs; no maps or handles). `GrammarPlan` is designed inside it. `DateTime` fits it | `Docs/Spec/Reference/metaprogramming.md:86-94, 976-983`; `Core/Time/Time.jet:979-982` | planned: `Core/Grammar/Tests/Plan.jet` (G-A13) |
| 3.6b | `Examples/Text/CheckedText/` holds seven files that implement or call the trait, not the four the draft listed | `Examples/Text/CheckedText/` | planned: `jet test Compiler --profile golden Examples/Text/CheckedText` (G-B3c) |
| 3.7 | The compile-time step limit is 10,000,000 per call | `Docs/Spec/Reference/metaprogramming.md:180-220` | planned: `Core/Grammar/Tests/Budget.jet` (G-A16); G-D11 |

## 4. Notation (owner direction: the industry standard)

The rule form is `name : alternatives ;`, the form of ANTLR 4 and of
yacc/Bison. Lark uses the same form without the `;`.

Taken from the peers:

- **ANTLR 4:** labels `x=`/`x+=`, `# Alt`, `fragment`, `-> skip`, `import`,
  `EOF`, and operator precedence by direct left recursion.
- **W3C:** both quote styles and `[…]`/`[^…]` classes.
- **Lark:** `"x"i`.

The one Jet addition is `HOLE<slot=Name>`, in ANTLR's element-option syntax.

Sources:

- ANTLR `doc/parser-rules.md`, `lexer-rules.md` and `left-recursion.md`;
- the GNU Bison manual, "Syntax of Grammar Rules";
- the Lark grammar reference;
- W3C XML 1.0 §6;
- the pest book, "Syntax".

## 5. Peers, fairly

| Peer | Strongest point | Where Jet differs | Source |
|---|---|---|---|
| ANTLR 4 | ALL(*) parses any non-left-recursive CFG; typed contexts per rule and label | Jet makes conflicts build errors instead of resolving them by order. Jet's types are nominal and checked at build time | antlr.org ALL(*) report; antlr4 docs |
| Bison | LALR(1) and GLR; mature precedence declarations | No types come from the grammar; semantic values are written by hand | GNU Bison manual |
| lark | Earley handles any CFG; contextual lexer | Jet has a typed tree and no run-time grammar | lark docs |
| pest | PEG with clear left-recursion errors | Ordered choice hides ambiguity; pest has a generic `Pair` tree | pest book |
| Raku | Grammars in the language, action classes | Backtracking; untyped match objects | docs.raku.org grammars |
| tree-sitter | Incremental GLR, error recovery | A concrete syntax tree only | tree-sitter docs |
| nom | Zero-copy, streaming, the author's own types | Code, not a grammar; no ambiguity check | docs.rs nom |
| Hand-written Core parsers (Lemon SQL, JSON, XML, HTTP) | Tuned for one format | Each deletion is gated by a paired benchmark | §10 of the design |

## 6. Findings by severity

- **Critical:**
  - R-C1: staging needed a second whole compile.
  - R-C2: the CheckedText change broke `from`, `raw` and the run-time path,
    and its cutover list was incomplete.
  - R-C3: HTML holes in script, style and URL contexts.
  - R-C4: SQL slot collision.
- **High:**
  - R-H1: a spelling list, meaning in the compiler, decisions not faced.
  - R-H2: an invented notation.
  - R-H3: an over-claimed LL(k) analysis.
  - R-H4: the `BETWEEN` operand.
  - R-H5: print injection.
  - R-H6: Sh program and newline.
  - R-H7: invalid proofs and paths.
  - R-H8: oversized items.
  - R-H9: generated types becoming public surface.
- **Medium:** R-M1–R-M9.
- **Low:** R-L1.

Each finding's repair is in §17 of the design and in the repaired sections.

## 7. Verdicts

| Claim | Verdict |
|---|---|
| The smallest addition, not a second mechanism (I8) | Holds within stated limits after R-H1 |
| Registration can wait on a compile-time value | Fails as drafted; repaired, unproven until G-B8a |
| The CheckedText slot change | Fails as drafted; holds within stated limits after R-C2 |
| LL(k) fits SQLite and is fast | Holds within stated limits (SLL(3); G-D12; pairs) |
| Analysis cost fits the compile budget | Fails as drafted; holds within stated limits pending G-A16 and G-P1 |
| Build errors for left recursion and ambiguity | Holds within stated limits |
| One meaning on every tier (I9) | Holds; the tier list was repaired |
| SQL holes typed by position | Fails as drafted; holds after R-C4 |
| HTML escaping by position | Fails as drafted; holds within stated limits after R-C3, with B8 decided as A |
| Sh: one hole, one argv item | Holds; B7 decided as A |
| URL, DateTime, Path and Regex on grammars | Holds within stated limits |
| One SQL grammar replaces three readers | Holds within stated limits |
| Items at most one hour, with runnable proofs | Fails as drafted; holds after repair (except G-C4's colors) |
| Peer comparison | Holds within stated limits (Jai unverified) |

## Open

- B7 (D-SH-ARGV1) and B8 (D-HTML-SCRIPTATTR1) were decided as their safe options (A) under the owner's P31 approval, and the Core bodies record was ruled not a compile cache; see the design's §14.
- [INFERENCE] items, each settled by a named plan item:
  - pre-registration staging (G-B8a);
  - one `TypeId` per hole in the CheckedText request (G-B4);
  - whether the Regex program's `[I64]`/`[U8]` lists and `priv` fields embed
    as compile-time values (G-D30; there is a run-time fallback);
  - whether a struct can hold itself (G-A11; there is a single-case-enum
    fallback);
  - Core.rows handling of generated `priv` items (G-B8c);
  - SQL in SLL(3) (G-D12);
  - SWAR (only if a pair needs it).

## Run

Nothing was built, tested or measured. The review read the source, the spec,
Tower decisions (read-only) and the peers' public documentation. It also read
these external sources: ANTLR 4's `doc/*.md`, the grammars-v4
`SQLiteParser.g4`, Go's `html/template/attr.go` and `url.go`, the Bison
manual, the Lark reference, the pest book and W3C XML §6. One read-only
count (§10 of the design: 315 parser-named functions in 77 Core files) ran
as an inline `node -e` with no files written. Every *planned* proof above is
unrun.

## 8. Core grammar inventory and kept hand-written parsers

All Core checked-text heads and Core text format/protocol grammars live in
deferrable private `Syntax/*.jet` parts registered with empty `owns` in
`Compiler/Prelude/CoreSourceParts.tsv` (24 `Syntax/*.jet` parts) plus the
inline private `Grammar{…}` items in `Core/DB/Engine/Parse.jet`,
`Core/DB/DB.jet`, `Core/DB/SQL.jet`, `Core/Time/Time.jet`,
`Core/Browser/Browser.jet`, `Core/Encoding/Binary.jet`,
`Core/Encoding/Plist.jet`, `Core/Package/Package.jet`,
`Core/Predicate/Predicate.jet`, `Core/Data/JMESPath.jet`, and
`Core/Text/Template.jet`:

- **Checked-text heads:** `Core/Process/Syntax/Sh.jet` (`Sh`),
  `Core/Text/Syntax/HTML.jet` (`HTML`), `Core/DB/Syntax/SQL.jet` (`SQL`),
  `Core/Net/Syntax/URL.jet` (`URL`, plus `QueryList` at line 673 driving
  `Core/Net/URL.jet`'s `parse_qsl` and `parse_qs`), `Core/Time/Syntax/RFC3339.jet`
  (`DateTime`, also driving `Core/Time/Time.jet`'s `parse_rfc3339`,
  `parse_zoned`, and `civil_parse_offset` via `parse_rfc3339_parts`, alongside
  `CivilDate`, `IsoWeekDate`, and `CivilTime` `Grammar{…}` rules at
  `Core/Time/Time.jet:3481, 3523, 3552` for `civil_parse_date`,
  `parse_iso_week_date`, and `civil_time_parts`/`parse_time`),
  `Core/Files/Syntax/Path.jet` (`Path`), and `Core/Regex/Syntax/Regex.jet`
  (`Regex`). The remaining hand-written checked literal heads in `Core/` are:
  - the three numeric hypercomplex `impl DSL` heads `Complex`
    (`Core/Math/Math.jet:8212-8268`), `Complex32`
    (`Core/Math/Math.jet:8526-8582`), and `Quaternion`
    (`Core/Math/Math.jet:13657-13719`), backed by `Core/Math/DSL.jet:86-238`;
  - the three compiler-integrated `impl DSL` heads `Migration`
    (`Core/Encoding/Migration.jet:55-104`, parser at `363-499`), `States`
    (`Core/States/States.jet:64-113`, parser at `263-336`), and `Protocol`
    (`Core/Tasks/Protocol.jet:56-92`, parser at `450-524`);
  - the two `impl Literal.Text` (`#run from_literal`) checked string heads
    `HeaderName` (`Core/HTTP/HTTP.jet:323-356`, `impl Literal.Text` at
    `338-345`, checker `header_name_fault` at `405-415`) and `HeaderValue`
    (`Core/HTTP/HTTP.jet:361-401`, `impl Literal.Text` at `384-390`, checker
    `header_value_fault` at `419-427`),
  all kept hand-written as recorded below.
- **SQL engine and query parsers:** `Core/DB/Engine/Parse.jet` (`Step: Grammar{…}`
  at line 77 with zero-copy `SQLSink` driving `SQLBuilder` / `ast.AST`; Lemon
  LALR tables in `ParseTables.jet` and the hand-written lexer in `Tokenize.jet`
  deleted), `Core/DB/DB.jet` (`WordStream: Grammar{…}` at line 1792 with
  zero-copy `SQLWordSink` replacing its hand-written `sql_tokens` byte
  scanner), `Core/DB/Engine/Func.jet` (SQLite `json()`/`jsonb()` JSON5
  text-to-JSONB translation running exclusively on
  `Core/Encoding/Syntax/JSON5.jet`'s checked `Document` grammar via
  `translate_to_jsonb`, with the hand-written JSON5 fallback parser deleted),
  and `Core/DB/SQL.jet` (`TokenStream` at line 96 and `QueryStmt` at line 248
  replacing the hand-written `sql_tokens` and `parse_sql_query` readers, with
  `Core/DB/Query.jet`'s `analytics_sql_columns` reading through
  `parse_sql_query`).
- **Format, query, and protocol grammars:** `Core/Net/Syntax/{MIME,IP,URL}.jet`
  (with `Core/Net/Net.jet:2845-2859` `parse_ipv4_bytes`/`parse_ip_bytes`
  delegating through `core.net.ip` and `Core/Net/URL.jet`'s
  `parse_qsl`/`parse_qs` driven by `QueryList`),
  `Core/Encoding/Syntax/{Ini,JSON,CSV,TOML,XML,JSON5}.jet` (with
  `Core/Encoding/JSONC.jet` reading comments via
  `Core/Encoding/Syntax/JSON.jet` `json_parse_text(..., comments: true)` and
  `Core/Encoding/JSONL.jet` reading each line record via `json.parse`),
  `Core/Encoding/Binary.jet` (`FormatSpec` at line 430 for `parse_fmt`),
  `Core/Encoding/Plist.jet` (`PlistCharRef`, `PlistDate`, `PlistInteger`,
  `PlistReal`, `PlistAttrs`, and `PlistDoc` at lines 674-774),
  `Core/Log/Syntax/Filter.jet`, `Core/Crypto/Syntax/{UUID,PEM}.jet`,
  `Core/HTTP/Syntax/{Head,Route}.jet`,
  `Core/App/Syntax/{Cron,SyncDocument}.jet`, `Core/UI/Syntax/Xkb.jet`,
  `Core/Service/Syntax/Record.jet`, `Core/Browser/Browser.jet` (`LockDoc` at
  line 3482 for `parse_locked`), `Core/Package/Package.jet` (`SpdxGrammar` at
  line 331 for SPDX `LicenseExpr.parse`), `Core/Predicate/Predicate.jet`
  (`PredGrammar` at line 296 for `lift`), `Core/Data/JMESPath.jet`
  (`JpGrammar` at line 209 for JMESPath expressions), and
  `Core/Text/Template.jet` (`TemplateDoc`, `TagBody`, and `RawTagBody` at
  lines 213, 246, and 267 for `parse_html` and `parse_text`).

### Kept hand-written parsers and rationale

| File(s) | Reason kept hand-written |
|---|---|
| `Core/Math/Math.jet:8212-8268` (`Complex`), `Core/Math/Math.jet:8526-8582` (`Complex32`), `Core/Math/Math.jet:13657-13719` (`Quaternion`), `Core/Math/DSL.jet:86-238` | Numeric hypercomplex component accumulation (`a + bi + cj + dk`) with IEEE-754 float parsing, arbitrary term order/sign folding, runtime expression holes (`y * i`), and zero-alloc compile-time numeric evaluation where a generic grammar AST adds overhead without structural ambiguity |
| `Core/Encoding/Migration.jet:55-104, 363-499` (`Migration`) | Compiler-integrated `ExpandItems` schema-migration head embedding arbitrary Jet type annotations and raw default/converter expressions (`add field: Type = default`, `change field: Old -> New via { … }`) with balanced-delimiter scanning and verbatim byte-span mapping (`copied`/`copied_from`) so Jet type/expression errors point into the literal |
| `Core/States/States.jet:64-113, 263-336` (`States`) | Resilient line-oriented typestate declaration head (`Draft -> Confirmed, Canceled`, `Open: Draft \| Confirmed`) that recovers per-entry so a syntax error never hides sibling declarations, supplies exact `DSLSpan` coordinates to sema typestate checking, and directly drives canonical `States.format` and editor tokens |
| `Core/Tasks/Protocol.jet:56-92, 450-524` (`Protocol`) | Compiler-integrated `ExpandItems` session-protocol head embedding arbitrary Jet field type annotations inside `client`/`server` steps and mapping verbatim byte spans (`copied`/`copied_from`) into generated `#Linear` typestate handles and message structs |
| `Core/HTTP/HTTP.jet:323-356, 405-415` (`HeaderName`), `Core/HTTP/HTTP.jet:361-401, 419-427` (`HeaderValue`) | Plain string-literal heads (`impl Literal.Text` / `#run from_literal`) performing single-pass RFC 9110 token/field-value byte-class checks with exact offending-byte and 1-based offset diagnostics, where a grammar AST would add unnecessary overhead |
| `Core/Text/HTML.jet` | WHATWG error-recovering non-CFG HTML5 tree builder (adoption agency algorithm, foster parenting, active formatting elements, and foreign-content namespace switching); checked `HTML{…}` literals run on `Core/Text/Syntax/HTML.jet` |
| `Core/Encoding/YAML.jet` | Indentation- and context-sensitive block/flow layout outside context-free grammars |
| `Core/Encoding/Stream.jet` | Incremental resumable pull/push codec over chunked `Reader`/`Writer` streams |
| `Core/Encoding/CSV.jet` (custom delimiter path) | Runtime-selected delimiter, quote, and header policy; default RFC 4180 comma CSV runs on `Core/Encoding/Syntax/CSV.jet` |
| `Core/UI/Draw.jet` (`parse_atlas`) | Permissive line-oriented texture-atlas manifest (`atlas:`/`texture:`/`region:`) that tolerates unknown or malformed lines and derives fallback texture paths from the atlas filename |
| `Core/HTTP/HTTP.jet` (`cookies_parse`) | Permissive `Cookie` request-header `name=value` semicolon splitter that tolerates malformed segments without failing; HTTP head/route parsing runs on `Core/HTTP/Syntax/{Head,Route}.jet` |
| `Core/Text/Parse.jet`, `Core/Math/DecimalKernels.jet:72` (`decimal_parse`), `Core/Web/{Forms,Router}.jet` (`parse_kind`, `parse_int_text`, `parse_float_text`, `parse_json_query`) | Primitive scalar number parsers called by grammar tree lowerers and thin scalar/JSON web parameter adapters |
| `Core/Files/Runtime/KernelPathComponents.jet` | Byte-level OS path separator and drive/UNC prefix splitting (`Path{…}` literals run on `Core/Files/Syntax/Path.jet`) |
| `Core/Data/Data.jet` (`parse_format`) | Fixed format-name keyword lookup table, not a grammar |
| `Core/DB/DB.jet` (`table_parse_policy_join`, `parse_trace`), `Core/DB/Engine/Func.jet:1958-2350` (`parse_date_or_time`, `parse_modifier`, `parse_modifier_amount`) | Compiler-emitted tab-delimited `__guard_plan` wire strings (`join\t…` / `table\t…` / `col\t…`), test-only VFS trace log helper, and SQLite's permissive byte-prefix date/time scalar-function modifier reader |
| `Core/Time/Time.jet` (`civil_parse_*_format`, `civil_codec_datetime`, `civil_tz_rule`) | Runtime `strftime` format-string interpreter, permissive `Dyn` wire codec (`2024-02-29T01:02:03.1a2Z`), and TZif binary footer POSIX rule decoder; public RFC 3339, RFC 9557, offset, civil-date, ISO week-date, and civil-time parsing run on `Core/Time/Syntax/RFC3339.jet` and `CivilDate` / `IsoWeekDate` / `CivilTime` |
| `Core/Args/Args.jet` | Operates on already-split `[String]` argv lists, not raw text |
| Binary format modules (`Core/Crypto/{ASN1,X509*,PKCS*,Jetc}`, `Core/Net/SSL/*`, `Core/Data/Parquet.jet`, `Core/Archive/*`, `Core/Encoding/{Beve,BSON,CBOR*,Binary,Eetf,MsgPack}`, `Core/DB/Engine/{Btree,Record}`, `Core/DB/Engine/Func.jet` JSONB binary blob renderer, `Core/Image/*`, `Core/UI/Font.jet`) | Binary wire and container layouts, not text grammars (note: `Core/Encoding/Binary.jet`'s text format descriptor `parse_fmt` runs on `FormatSpec: Grammar{…}`) |
| `Core/Encoding/XMLEngine.jet`, `Core/Regex/Regex.jet`, `Core/HTTP/{HTTP,Server}.jet`, `Core/Service/Service.jet`, `Core/UI/Xkb.jet`, `Core/Crypto/PEM.jet` | Lossless lexical/UTF-16/C14N/entity-policy engines, constant-time secret decoding, and diagnostic fallback paths retained where exact UTF-8 byte/scalar offsets or nesting beyond `GRAMMAR_MAX_DEPTH` are required alongside their checked `Syntax/*.jet` grammars |
| `Core/Compiler/Compiler.jet` | Jet's own language frontend parser |

### Paired parse-speed inventory (`Tools/Perf/GrammarPair/` and `Tools/Gauntlet/measurement-manifest.json`)

Every Core text-format parser replaced by a `Grammar{…}` literal has a paired
`Hand` vs `Grammar` benchmark under `Tools/Perf/GrammarPair/` registered in
`Tools/Gauntlet/measurement-manifest.json` (`grammar_pairs.pairs`, 34 pairs
total):

| Pair ID | Directory | Replaces | Timed gate command |
|---|---|---|---|
| `url` | `Tools/Perf/GrammarPair/URL` | `Core/Net/URL.jet` (`parse`) | `jet Tools/Perf/GrammarPair.jet --pair url --output Tools/Perf/GrammarPair/URL/evidence.json` |
| `regex` | `Tools/Perf/GrammarPair/Regex` | `Core/Regex/Regex.jet` (`PatternParser`) | `jet Tools/Perf/GrammarPair.jet --pair regex --output Tools/Perf/GrammarPair/Regex/evidence.json` |
| `csv` | `Tools/Perf/GrammarPair/CSV` | `Core/Encoding/CSV.jet` (comma `parse_rows_with`) | `jet Tools/Perf/GrammarPair.jet --pair csv --output Tools/Perf/GrammarPair/CSV/evidence.json` |
| `toml` | `Tools/Perf/GrammarPair/TOML` | `Core/Encoding/TOML.jet` (`TOMLParser`) | `jet Tools/Perf/GrammarPair.jet --pair toml --output Tools/Perf/GrammarPair/TOML/evidence.json` |
| `http_head` | `Tools/Perf/GrammarPair/HTTPHead` | `Core/HTTP/{HTTP,Server,Client}.jet` head readers | `jet Tools/Perf/GrammarPair.jet --pair http_head --output Tools/Perf/GrammarPair/HTTPHead/evidence.json` |
| `route` | `Tools/Perf/GrammarPair/Route` | `Core/HTTP/Server.jet` (`route_parse`) | `jet Tools/Perf/GrammarPair.jet --pair route --output Tools/Perf/GrammarPair/Route/evidence.json` |
| `cron` | `Tools/Perf/GrammarPair/Cron` | `Core/App/App.jet` (`cron_parse`) | `jet Tools/Perf/GrammarPair.jet --pair cron --output Tools/Perf/GrammarPair/Cron/evidence.json` |
| `service_record` | `Tools/Perf/GrammarPair/ServiceRecord` | `Core/Service/Service.jet` authority record reader | `jet Tools/Perf/GrammarPair.jet --pair service_record --output Tools/Perf/GrammarPair/ServiceRecord/evidence.json` |
| `sync` | `Tools/Perf/GrammarPair/SyncDocument` | `Core/App/App.jet` `SyncDocument` body reader | `jet Tools/Perf/GrammarPair.jet --pair sync --output Tools/Perf/GrammarPair/SyncDocument/evidence.json` |
| `mime` | `Tools/Perf/GrammarPair/MIME` | `Core/Net/MIME.jet` media-type reader | `jet Tools/Perf/GrammarPair.jet --pair mime --output Tools/Perf/GrammarPair/MIME/evidence.json` |
| `ip` | `Tools/Perf/GrammarPair/IP` | `Core/Net/IP.jet` IPv4, CIDR, IPv6 readers | `jet Tools/Perf/GrammarPair.jet --pair ip --output Tools/Perf/GrammarPair/IP/evidence.json` |
| `uuid` | `Tools/Perf/GrammarPair/UUID` | `Core/Crypto/UUID.jet` UUID reader | `jet Tools/Perf/GrammarPair.jet --pair uuid --output Tools/Perf/GrammarPair/UUID/evidence.json` |
| `log_filter` | `Tools/Perf/GrammarPair/LogFilter` | `Core/Log/Log.jet` filter-entry reader | `jet Tools/Perf/GrammarPair.jet --pair log_filter --output Tools/Perf/GrammarPair/LogFilter/evidence.json` |
| `pem` | `Tools/Perf/GrammarPair/PEM` | `Core/Crypto/PEM.jet` header stepping | `jet Tools/Perf/GrammarPair.jet --pair pem --output Tools/Perf/GrammarPair/PEM/evidence.json` |
| `xkb` | `Tools/Perf/GrammarPair/Xkb` | `Core/UI/Xkb.jet` byte lexer | `jet Tools/Perf/GrammarPair.jet --pair xkb --output Tools/Perf/GrammarPair/Xkb/evidence.json` |
| `xml_open_tag` | `Tools/Perf/GrammarPair/XMLOpenTag` | `Core/Encoding/XMLEngine.jet` (`Scanner.open`) | `jet Tools/Perf/GrammarPair.jet --pair xml_open_tag --output Tools/Perf/GrammarPair/XMLOpenTag/evidence.json` |
| `xml_prolog` | `Tools/Perf/GrammarPair/XMLProlog` | `Core/Encoding/XMLEngine.jet` (`doctype_fields`, declaration fields) | `jet Tools/Perf/GrammarPair.jet --pair xml_prolog --output Tools/Perf/GrammarPair/XMLProlog/evidence.json` |
| `rfc3339` | `Tools/Perf/GrammarPair/RFC3339` | `Core/Time/Time.jet` (`parse_rfc3339`) | `jet Tools/Perf/GrammarPair.jet --pair rfc3339 --output Tools/Perf/GrammarPair/RFC3339/evidence.json` |
| `json5` | `Tools/Perf/GrammarPair/JSON5` | `Core/DB/Engine/Func.jet` (`json_translate_text_to_blob`) | `jet Tools/Perf/GrammarPair.jet --pair json5 --output Tools/Perf/GrammarPair/JSON5/evidence.json` |
| `json` | `Tools/Perf/GrammarPair/JSON` | `Core/Encoding/JSON.jet` (`Parser.parse_value`) | `jet Tools/Perf/GrammarPair.jet --pair json --output Tools/Perf/GrammarPair/JSON/evidence.json` |
| `net_ip` | `Tools/Perf/GrammarPair/NetIP` | `Core/Net/Net.jet` (`parse_ipv4_bytes`, `parse_ip_bytes`) | `jet Tools/Perf/GrammarPair.jet --pair net_ip --output Tools/Perf/GrammarPair/NetIP/evidence.json` |
| `sql_engine` | `Tools/Perf/GrammarPair/SQLEngine` | `Core/DB/Engine/Parse.jet`, `ParseTables.jet`, `Tokenize.jet` | `jet Tools/Perf/GrammarPair.jet --pair sql_engine --output Tools/Perf/GrammarPair/SQLEngine/evidence.json` |
| `ini` | `Tools/Perf/GrammarPair/Ini` | `Core/Encoding/Ini.jet` INI line scanner | `jet Tools/Perf/GrammarPair.jet --pair ini --output Tools/Perf/GrammarPair/Ini/evidence.json` |
| `sql_policy` | `Tools/Perf/GrammarPair/SQLPolicy` | `Core/DB/DB.jet` (`sql_tokens`, `sql_simple_target`, `sql_insert_shape`) | `jet Tools/Perf/GrammarPair.jet --pair sql_policy --output Tools/Perf/GrammarPair/SQLPolicy/evidence.json` |
| `browser_lock` | `Tools/Perf/GrammarPair/BrowserLock` | `Core/Browser/Browser.jet` (`parse_locked`) | `jet Tools/Perf/GrammarPair.jet --pair browser_lock --output Tools/Perf/GrammarPair/BrowserLock/evidence.json` |
| `civil_time` | `Tools/Perf/GrammarPair/CivilTime` | `Core/Time/Time.jet` (`civil_parse_date`, `parse_iso_week_date`, `civil_time_parts`) | `jet Tools/Perf/GrammarPair.jet --pair civil_time --output Tools/Perf/GrammarPair/CivilTime/evidence.json` |
| `sql_query` | `Tools/Perf/GrammarPair/SQLQuery` | `Core/DB/SQL.jet` (`sql_tokens`, `parse_sql_query`) | `jet Tools/Perf/GrammarPair.jet --pair sql_query --output Tools/Perf/GrammarPair/SQLQuery/evidence.json` |
| `binary_fmt` | `Tools/Perf/GrammarPair/BinaryFmt` | `Core/Encoding/Binary.jet` (`parse_fmt`) | `jet Tools/Perf/GrammarPair.jet --pair binary_fmt --output Tools/Perf/GrammarPair/BinaryFmt/evidence.json` |
| `url_query` | `Tools/Perf/GrammarPair/URLQuery` | `Core/Net/URL.jet` (`parse_qsl`, `parse_qs`) | `jet Tools/Perf/GrammarPair.jet --pair url_query --output Tools/Perf/GrammarPair/URLQuery/evidence.json` |
| `spdx` | `Tools/Perf/GrammarPair/SPDX` | `Core/Package/Package.jet` (`LicenseParser`) | `jet Tools/Perf/GrammarPair.jet --pair spdx --output Tools/Perf/GrammarPair/SPDX/evidence.json` |
| `template` | `Tools/Perf/GrammarPair/Template` | `Core/Text/Template.jet` (`compile`, `parse_html`, `parse_text`) | `jet Tools/Perf/GrammarPair.jet --pair template --output Tools/Perf/GrammarPair/Template/evidence.json` |
| `predicate` | `Tools/Perf/GrammarPair/Predicate` | `Core/Predicate/Predicate.jet` (`PredicateParser`) | `jet Tools/Perf/GrammarPair.jet --pair predicate --output Tools/Perf/GrammarPair/Predicate/evidence.json` |
| `jmespath` | `Tools/Perf/GrammarPair/JMESPath` | `Core/Data/JMESPath.jet` (`Parser`) | `jet Tools/Perf/GrammarPair.jet --pair jmespath --output Tools/Perf/GrammarPair/JMESPath/evidence.json` |
| `plist` | `Tools/Perf/GrammarPair/Plist` | `Core/Encoding/Plist.jet` XML property-list scanner | `jet Tools/Perf/GrammarPair.jet --pair plist --output Tools/Perf/GrammarPair/Plist/evidence.json` |

Verification commands for the non-timed build, output-parity, manifest, and doc
checks:

- Check every pair arm: `jet check Tools/Perf/GrammarPair/<Pair>/{Hand,Grammar}/main.jet`
- Run every pair arm at `n = 1` and verify byte-exact stdout against `expected.out`: `jet run Tools/Perf/GrammarPair/<Pair>/{Hand,Grammar}/main.jet -- --corpus Tools/Perf/GrammarPair/<Pair>/<corpus> --n 1`
- Validate manifest schema: `node --test Tools/Gauntlet/Harness/measurement-manifest.test.mjs`
- Validate documentation policy and flag references: `jet Tools/Agent/AgentDocFlags.jet -- --policy-only`
