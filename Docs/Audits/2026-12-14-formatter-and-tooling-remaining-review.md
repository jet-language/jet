# Design review: grammar-literal cutover remainder, one diagnostic prose source and formatter single sources (#7036 c4/c9, #6752, #6898)

- **Date:** 2026-12-14. **Snapshot:** dev `743ace5c7a0` (Batch-21).
- **Method:** read-only. I read the Tower export of every open G2 and G3 card, the G4/G2/G3 execution blueprint and the G2 and G3 wave-1 worker briefs, every staged review, the named sources, the guards and the fixtures. I built nothing and ran no test, perf cell or gate. Nothing was written to git or Tower. Every count below comes from `git grep`, `grep` or a file read on this snapshot, and each count a ratchet or ceiling will be set from prints its command beside it. Lines marked *[inference]* are reasoning I did not execute.
- **Cards:** #7036 (G3, P0, building; c4 and c9 open). Then the top two open G2/G3 cards with no staged review: **#6752** (G2, P1, planning; blueprint W1 worker 2F, the registry steward) and **#6898** (G2, P1, ready; blueprint W1 worker 2A).

## 0. How the two extra cards were chosen

- **Ranking rule.** First by priority (P0, then P1). Then by the earliest scheduled wave. Then by whether the remaining work is a single-source cutover. AGENTS.md "Design review before build" requires a review for those, and a cutover is where an unreviewed build costs most.
- **Already covered by a staged or ready review:**
  - 3559, 6445, 6060 c14, 6629, 6903, 6911 c15, 6921 c19–c21, 7005, 7007, 7008, 7015, 7023–7026, 7029.
  - 6871 c15, 6518 c10, 6880, 6885, 6905 c5, 6314/6524 (collection growth, supervision).
  - Written while this review was in progress: 6877, 6922, 6858.
  - Running in parallel when this was written (their prompts exist): 6889; 3593/4520/5025; 6367/6772/6839; the concurrency wait-cycle review.
  - `Docs/Audits/context-implicit-input-review-2026-11-12.md` already reviews #5025.
- **Result.** The open P1 cards left with no review are #6752, #6898, #5931, #6896 (G2) and #3594, #5085 (G3).
  - #6752 and #6898 are the only two of these scheduled in their epoch's **first** wave, and both are single-source cutovers. They are reviewed here.
  - Next in line: #5931 (P1, G2 W2, a port), #4913 (P2, but W1 2D with 24 open criteria and X6), and #7081 (0 criteria; the blueprint says the orchestrator must add criteria first).

---

## 1. #7036: grammar literals, remaining c4 and c9

### 1.1 Criteria under review (Tower text, unchanged)

- **c4:** "Every hand-written text-format parser in Core that a grammar can express is replaced by its grammar; the parse-speed pair for each replacement is on #6957."
- **c9:** "Grammar literals cost no compile speed: with every Core head on its grammar, `JET=<candidate jet> jet Tools/Perf/CompileThroughput/Throughput.jet --against <seed jet> --modes check,O0` shows no loss in lines per second against the seed (plan items G-P1 and G-P2), and no grammar is evaluated by a second whole-program compile."

### 1.2 Findings

**F1. Hand-written head lexers sit beside the derived ones (c4, I8).** Seven heads (SQL, Path, URL, Sh, Regex, HTML, DateTime) keep 11 private lexer and brace-scanner functions:

- `Core/DB/DB.jet:1936 sql_dsl_scan_end`, `:1996 sql_dsl_is_keyword` (a hard-coded keyword list that copies the grammar's keywords), `:2016 sql_dsl_tokens`
- `Core/Files/Files.jet:148 path_dsl_tokens`
- `Core/Net/URL.jet:394 url_dsl_tokens`
- `Core/Process/Process.jet:367 sh_dsl_scan_end`, `:419 sh_dsl_tokens`
- `Core/Regex/Regex.jet:465 regex_dsl_scan_end`, `:504 regex_dsl_tokens`
- `Core/Text/HTML.jet:317 html_dsl_tokens`
- `Core/Time/Time.jet:2342 datetime_dsl_tokens`

The replacement already exists and is derived from the plan:

- `Core/Grammar/Grammar.jet:421 grammar_dsl_scan_end` and `:480 grammar_dsl_tokens`.
- The public `Grammar.dsl_parse_opt:164`, `dsl_scan_end_opt:182`, `dsl_tokens:195` and `dsl_scan_end:206`.
- The DSL trait's optional `grammar()` hook (`Compiler/Prelude/Core/prelude.jet:64-90`).

No Core head declares `grammar()`. Two consequences:

- Editor highlighting and literal-end scanning for these heads are a second reading of the language, separate from the grammar that checks it.
- The two readings can disagree on where a literal ends. That disagreement is a correctness bug, not a cosmetic one: scan_end decides where Jet code resumes.

**F2. Five SQL grammars in one package (I8).** `Core/DB/Syntax/SQL.jet:35 Script`, `Core/DB/Engine/Parse.jet:77 Step`, `Core/DB/DB.jet:2282 WordStream`, `Core/DB/SQL.jet:96 TokenStream` and `Core/DB/SQL.jet:248 QueryStmt`, each declared `priv X: Grammar{`. The audit verdict "One SQL grammar replaces three readers" (`Docs/Audits/2026-11-25-grammar-literals-review.md` §8) does not hold. Each grammar has its own lexical rules for quotes, comments and identifiers, so a string such as `'a--b'` is classified five times by five rule sets.

**F3. Policy scoping still runs on tokens, not on the tree. Plan items G-D15/G-D16 are not done.**

- `policy_apply` (`Core/DB/DB.jet:2522-2548`) reasons over `sql_tokens(sql.text)` (:2534) and `tokens[0].word` (:2540).
- Hand byte scanners remain beside it: `sql_skip_quoted:2266`, `sql_find:2243`, `sql_has_control:2252`, `sql_has_comment:2323`, `sql_word_index:2343`, `sql_count:2350`, `sql_clause_word:2358`, `sql_clause_start:2363`.
- `DBScope.live` (`:2945`) tokenizes again.

**F4. `sql_tokens` fails open (security).** At `Core/DB/DB.jet:2317-2321`, `if WordStream.parse_into(text, ^sink) == .Err(_) {}` throws the error away and returns the tokens read before the failure. The policy checker then judges a prefix of the statement.

- Existing mitigations narrow the hole. Before tokenizing, `policy_apply` refuses any `;` byte (`sql_find(raw, 0, 59)`), control bytes, comments and inputs over 1 MiB (`DB.jet:2524-2527`). So a smuggled second *statement* is already refused.
- The remaining hole is a byte sequence that stops `WordStream` early but that SQLite accepts. `WordStream` (`:2282-2292`) has terminals for whitespace, words, `'…'` strings and every other byte run, so the only way it stops is an unterminated `'`. *[inference: not executed]* A single `'` inside a double-quoted identifier, as in `select x from t where "a'b" = 1 or 1 = 1`, is an identifier to SQLite but an unterminated string to `WordStream`; every clause after it is hidden from scoping.
- This is the most urgent item on the card. It must fail closed, even before the tree-scoping cutover.

**F5. Token classes are guessed from substrings of the token name.** `grammar_dsl_classify_token` (`Core/Grammar/Grammar.jet:464-477`) decides the LSP class with `name.contains("STR" | "NUM" | "INT" | "ID" | "TAG" | "TYPE" | "COMMENT" …)`. A declared keyword returns class 0 first (`is_keyword`, :469), so the misfires hit only **non-keyword** terminals, for example a pattern terminal named:

- `STRICT` → string
- `POINT` / `PRINT` → number
- `STAGE` → type
- `VALID` / `WIDTH` → identifier

The derived highlighter is therefore wrong for ordinary keyword-like names on pattern terminals. That is another reason no head adopted it, and it would block F1's cutover.

**F6. Brace scanning does not see holes.** The derived and hand `scan_end` both count `{`/`}` with the DSL lexer alone. A `}` inside a Jet string inside a hole, for example `SQL{select {f("}")}}`, is not handled by scanning that knows about holes. *[inference: not executed.]*

**F7. The cutover typing gap.** `dsl_parse_opt` returns `DSLParseResult<[String], DSLSlot>`, so heads with a typed Shape (SQLShape/SQLSlot) cannot use the derived parse. They can still use the derived `dsl_tokens` and `dsl_scan_end` today. Only parse needs a generic `Shape` parameter.

**F8. Evidence is missing.**

- `Tools/Perf/GrammarPair/` has 34 pair directories. Each holds only `Grammar`, `Hand`, `corpus.*` and `expected.out`. **No `evidence.json` exists under `Tools/Perf/GrammarPair/`**, although every command in the audit's pair inventory writes one there (for example `--output Tools/Perf/GrammarPair/SQLEngine/evidence.json`, `2026-11-25-grammar-literals-review.md:292`). The tree's tracked evidence files are elsewhere: six `*-evidence.json` under `Tools/Gauntlet/` and `Tools/Perf/Selfhost/evidence.json`.
- #6957 has no grammar-pair timing.
- The audit's §8 "kept hand parsers" list leaves out the DB policy token helpers (F3).
- The audit says the `Tokenize.jet` hand lexer was deleted. The file remains: 397 lines of `TK_*` constants plus `id_char`, documented as driven by the grammar in `Parse.jet`.

**F9. The c9 proof as written cannot detect what c9 is about.** `Tools/Perf/CompileThroughput/Throughput.jet` defines the `--against` gate:

- Both compilers compile **the same corpus**. With `--rebuild-core` in non-check modes, both build Core **from the same tree** (`:690-693`). Any cost of grammar literals in the corpus or in Core is therefore paid by both arms and cancels out of the ratio. The gate measures the compiler's code change since its seed, not the cost of grammar literals.
- The gate judges CPU, instructions and phase CPU with a +10% bound. "Wall time and lines/s are reported, never judged" (`:83`). c9 asks for "no loss in lines per second", which is a reported quantity with no bound. A `speed gate: PASS` therefore does not prove the criterion's text.
- `<seed jet>` is open:
  - With today's batch seed, which already has grammar heads, the run is vacuous.
  - With a seed from before the grammar heads, the run likely cannot build today's Core under `--rebuild-core`, because the Grammar machinery postdates it. *[inference: not executed.]*
- The second clause, "no grammar is evaluated by a second whole-program compile", is structural. No timing proves it. It needs a trace count.

### 1.3 Strongest existing solutions

- **tree-sitter:** one grammar produces the parser. Highlight, injection and locals *queries* attach to named node types that the grammar **declares**, never to guessed names. Editors never re-lex.
- **ANTLR:** lexer rules declare token *types* and *channels* (for example a `HIDDEN` channel for comments). Tools read the declared channel; they do not pattern-match rule names.
- **Lark / pest:** one grammar file, with terminals declared once and imported (`%import`) instead of copied. Lark's contextual lexer serves several grammars from one terminal set. That is exactly the collapse F2 needs.
- **Compile-time cost isolation:** Zig and Rust measure comptime/const-eval cost with self-profiles (`-Z self-profile`, `--time-trace`) attributed to the evaluation sites, never as a whole-compiler A/B. For F9, the equivalent here is `jet perf` counts attributed to the grammar-plan spans, on one compiler, over two corpora.

### 1.4 Claims attacked

| Claim | Verdict | Evidence |
|---|---|---|
| "All heads and formats are on grammars" (audit §8) | False for lexing and scan_end | F1: 7 heads, 11 hand functions |
| "One SQL grammar replaces three readers" | False | F2: five grammars |
| G-D15/16 "policy scoping on the tree" done | False | F3 |
| `sql_tokens` replacement is safe | False: fails open past the existing byte checks | F4 |
| The derived highlighter is ready to adopt | False | F5: name-substring classes on non-keyword terminals |
| Pairs prove every deletion is as fast | Unproven | F8: no `evidence.json` under `Tools/Perf/GrammarPair/`, nothing on #6957 |
| The `--against` command proves c9 | Necessary, not sufficient | F9 |

### 1.5 Verdict

- **c4 is not met.**
- **c9 has never run, and its stated command cannot tell a grammar-cost regression from noise in the seed delta.** It needs an orchestrator amendment (M1 below); a worker may not reword it.
- Do not close the card. F4 is a security defect and goes first. The rest of the cutover is mechanical once F5 and F7 are fixed in `Core/Grammar`.

### 1.6 Binding cutover list (ordered)

1. **Fail closed (F4).** `sql_tokens` returns `[SQLToken] DBError!` (or the policy path's error type), and `policy_apply` refuses a statement that `WordStream` does not read to its end. Add a case with no `;` in which a `'` inside a double-quoted identifier is followed by a further clause (F4's example), and one with a lone unterminated `'`.
2. **Declared token categories (F5).** A grammar terminal declares its category (keyword, string, number, comment, type, name, punctuation) in the grammar notation, with one default. `grammar_dsl_classify_token` reads that declaration and the substring heuristic is deleted.
   - Any new user-typable spelling in the grammar notation is an I7 owner gate → **ballot B1**.
   - Implementation-only alternative with no new syntax: classify by the terminal's own pattern (a quoted-literal pattern means string, a digit class means number, a skip terminal means comment). This alternative needs no ballot.
3. **Scanning that sees holes (F6).** `grammar_dsl_scan_end` skips hole bodies with Jet's own lexer, not the DSL lexer. Add one case per head with `}` inside a string inside a hole.
4. **Delete the hand head lexers (F1).** Each head implements `highlight` and `scan_end` by calling `Grammar.dsl_tokens` / `dsl_scan_end` on its plan. All 11 functions in F1 are deleted, including `sql_dsl_is_keyword`. Generic Shape for `dsl_parse_opt` (F7) is a follow-up; it is not a precondition.
5. **One SQL lexical layer (F2).** `Core/DB/Syntax/SQL.jet` owns the SQL terminals. `Parse.jet Step`, `DB.jet WordStream`, `SQL.jet TokenStream` and `SQL.jet QueryStmt` import its terminals, or become rules or sinks over `Script`. Whether `Step`, the engine's statement grammar, stays a separate rule set is a design decision inside approved scope. It must still share the terminals.
6. **Tree scoping (F3, G-D15/16).** `policy_apply` and `DBScope.live` walk the `Script` tree. Delete `sql_skip_quoted`, `sql_find`, `sql_has_control`, `sql_has_comment`, `sql_word_index`, `sql_count`, `sql_clause_word`, `sql_clause_start`, and `sql_tokens` itself once nothing calls it.
7. **The audit's kept list (G-E13).** Correct §8: the `Tokenize.jet` state, the policy helpers until step 6 lands, and every hand parser still kept, each with its reason.
8. **Pairs (F8).** The orchestrator alone runs all 34 GrammarPair cells in the serial heavy slot, writes each `evidence.json` and records them on #6957. A pair slower than its hand parser blocks that parser's deletion, per the owner order of 2026-11-25.
9. **c9 run.** In the heavy slot, after steps 1–6: the literal c9 command with 3+ rounds, plus the isolation cell and the structural trace in M1.

**File claims follow the K11 split.** The G3 wave-1 worker briefs supersede the blueprint row ("3E: `Core/Grammar/**`, Throughput.jet"). They give 3E `Core/Grammar/**`, `Core/{HTTP,Net,Time,Crypto,Log,Data}/**`, `Core/UI/Syntax/**`, `Core/App/Syntax/**` and `Tools/Perf/CompileThroughput/**`, give 3A `Core/Regex/**` and `Core/Text/**`, and their K11 row says "#7036 c4 is split **by module** across W1 3A/3E and W2 4F (no shared files)". So each step lands with the worker that owns its files, with no new staging scheme:

- **3E (W1):** steps 2 and 3 in `Core/Grammar/**`; the URL head (`Core/Net`) and the DateTime head (`Core/Time`) in step 4; step 9's cells in `Tools/Perf/CompileThroughput/**`.
- **3A (W1):** the Regex head (`Core/Regex`) and the HTML head (`Core/Text`) in step 4, after 3E's steps 2 and 3 land in the same wave.
- **4F (W2):** the Path head (`Core/Files`) in step 4.
- **The W2 `Core/DB/**` owner (4C in the W1 briefs' wave-2 table):** the SQL head in step 4, and steps 1, 5 and 6. F4 is a security defect and no W1 worker claims `Core/DB/**`, so the orchestrator may hand `Core/DB/DB.jet` to 3E for step 1 alone in W1.
- **The W2 `Core/Process/**` owner (4E in the same table):** the Sh head in step 4.

The briefs' row for #7036 sends "the rest" to W2 4F, but 4F's claim lists only `Core/Encoding/**` and `Core/Files/**`. The orchestrator confirms that the SQL and Sh heads go with the `Core/DB/**` and `Core/Process/**` owners.

### 1.7 Proof commands

- `jet test Core/Grammar/Tests` (each test in the directory). Add new tests for declared categories and hole-aware scan_end.
- `jet test Compiler --profile cases --filter GrammarLiterals/`, plus new cases `GrammarLiterals/scan_end_string_brace_in_hole_<head>` and `DB/policy_rejects_unparsed_tail`.
- Structural: `git grep -n -E '_dsl_(tokens|scan_end)|sql_dsl_is_keyword' -- Core` prints only `Core/Grammar/Grammar.jet`. `git grep -n -E 'name\.contains\("(STR|NUM|INT|ID)' -- Core/Grammar` prints nothing. `git grep -n -E '^(priv )?[A-Za-z]+: Grammar\{' -- Core/DB` prints one SQL terminal home (today it prints the five F2 grammars; the form without `(priv )?` matches nothing, because all five are `priv`).
- Orchestrator only, heavy slot: `jet Tools/Perf/GrammarPair.jet --pair <name> --output Tools/Perf/GrammarPair/<Dir>/evidence.json` for all 34 pairs, then `JET=<candidate> jet Tools/Perf/CompileThroughput/Throughput.jet --against <seed> --modes check,O0 --runs 3`.

---

## 2. #6752: every diagnostic has a snapshot; one prose source (c11, D-REPORT-HOME1=A)

### 2.1 State

- c3 and c13 are met. c6, c7, c8, c9, c11 and c16 are open.
- Guards exist for c8 (`Tests/Guards/diagnostic_guide_pages.jet:171`), c9, c11 (`Tests/Guards/DiagnosticRegistry/generated_from_registry.jet:183`, in the nested package `Tests/Guards/DiagnosticRegistry/`) and c16 (`Tests/Guards/ui_nodiag_census.jet:155`).
- **c9's guard exists:** `Tests/Guards/diagnostic_text_ratchet.jet` holds `TEXT_RATCHET_NO_UI: 158`, `TEXT_RATCHET_GENERIC_WHY: 0` and `TEXT_RATCHET_DECISION_ID: 0` (:14-18), each an exact ceiling that may only fall. c9's real remainder is the 158 active rows without a UI snapshot, as the G2 wave-1 brief for 2F already says.

### 2.2 Findings

**F1. Two prose sources per code. This is the core of c11.** The typed rows exist: 1,023 `impl Diagnostic` structs in `Compiler/Prelude/Diagnostics.jet`, whose fields are the holes. But the raise path ignores their text:

- `Compiler/JetFoundation/Source/Registry/Diagnostics.jet:525-529` says "The raise site owns the filled prose and span; the registry row owns protocol metadata and static edits". `diagnostic_from_registry(code, span, what, why, fix)` renders the caller's strings.
- `sema_error(code, span, what, why, fix)` (`Compiler/JetSema/Source/Sema/Diagnostics.jet:342`) is called with **literal prose on 1,606 lines in 152 files, covering 412 distinct codes**. Count: `git grep -n -E 'sema_error\("[A-Z]+[0-9]{4}", [^,]+, "' -- Compiler | wc -l` (no match falls under a `Tests` directory; four lines hold two calls, so `git grep -o` prints 1,610). Across every `sema_error("<code>"` call in Compiler, tests included, there are 495 distinct codes.
- A third, untyped hole mechanism exists: `row.what.replace("{{check}}", check)` (`Sema/Diagnostics.jet:355-380`). A misspelled hole name stays in the output silently.
- Result: `jet explain` and the guide pages render the **row's** text, while users and UI snapshots see the **raise site's** text. Example, E3502:
  - Row (`Compiler/Prelude/Diagnostics.jet:11661-11671`): "Build plan is invalid, build evaluation returned an error, or generated source could not materialize."
  - Emitted (`Compiler/JetDriver/Source/BuildSession/Session.jet:578`): "build plan is invalid: {what}", with a different Why and Fix.
- c8's guide pages would therefore document text no user sees. c6's "snapshot matches its live producer" is a symptom of the same split.

**F2. Library-declared diagnostics are outside the registry's coverage.**

- Core declares 61 `impl Diagnostic` blocks. Examples: `Core/Encoding/Codable.jet` 10, `Core/HTTP/HTTP.jet` 10, `Core/Grammar/Error.jet` 10, `Core/CLI/CLI.jet` 10.
- `Tests/Guards/diagnostics_coverage.jet:16` reads only `DiagnosticRows.jet` and `Compiler/Prelude/Diagnostics.jet`.
- Six `Codable.jet` structs reuse `E0930` with six different texts (`Core/Encoding/Codable.jet:16-122`). They render under the compiler row's name, `Jet.MarkerArgumentMismatch` (`Tests/UI/enum_adjacent_content_collides.stderr:1,10`), whose own what/why/fix (`Compiler/Prelude/Diagnostics.jet:13071-13078`) never appear.
- Whether that counts as "a new meaning" under I4 is a judgment call. "Marker arguments mismatch" is broad. Either way it is F1's two-source split again.

**F3. Non-numeric codes evade the guards.** 16 rows use codes like `E-WEB-ABI-TYPE` (`Compiler/Prelude/Diagnostics.jet:8996`), `E-WEB-CROSS-PARTITION` (`:9019`) and `E-SUBJECT-CALL` (`:4425`). The bypass guard's patterns (`generated_from_registry.jet:32-33`) match only `(E|L|R|W|JT)[0-9]{4}`. The sweep that produced the 397-uncovered figure keyed on `[Exxxx]`. These rows are invisible to both. I4 says "registered code", so the guards need one code grammar. How to get there is not a worker's call: `Tests/Guards/DiagnosticRegistry/code_laws.jet:1-6` says "codes are never renumbered", and I4 keeps a code's meaning stable (§2.6, M7).

**F4. A row with frozen example text: one more instance of F1, on the explain and guide side.** `WebBoundaryTypeNotAllowed` (`Compiler/Prelude/Diagnostics.jet:8994-9005`) has no fields, and its What hard-codes `` `Point` `` and `#Export(wasm)`. Its raise site, `sema_web_abi_type` (`Compiler/JetSema/Source/Sema/WebPartition.jet:644`), calls `sema_error("E-WEB-ABI-TYPE", span, "`{sema_web_type_show(…)}` cannot cross…")`, so **users see their own type**. The frozen `` `Point` `` appears only where the row's What renders: `jet explain` and the guide pages. A typed-row design rejects a What with a backticked identifier that no hole fills.

**F5. c7 names a code that was deleted on purpose, and a registration place that contradicts the single-source rule.**

- `E3501` appears in no `.jet` file. `b41fd1d2b9e` (2026-11-11, "diagnostics: remove 17 registered codes that nothing emits (#4260 c29, #6752 c2 batch 1)") removed `code: "E3501"` (InvalidBuildSignature: "nothing selects on it"). E3502–E3505, E3512 and E3530 are registered (`:11653`, `:11677`, `:11704`, `:11729`, `:11964`, `:12096`).
- c7 also requires each code to be "registered in diagnostics.md". `Docs/Spec/diagnostics.md:27-31` says the compiler reads the impls in `Compiler/Prelude/Diagnostics.jet` as source, "so its rows have no second copy". A diagnostics.md registration would be that second copy.
- The G2 wave-1 brief tells 2F to add E3502–E3505, E3512 and E3530 to `Docs/Spec/diagnostics.md`. That instruction carries the same conflict.
- Under greenfield, a worker may neither re-register E3501 nor drop it from c7. Both clauses go to the orchestrator (M2).

**F6. Scope conflict with the blueprint.** W1 2F claims `Compiler/Prelude/Diagnostics.jet`, `Tests/UI/**` and `Compiler/JetDevServer/Tests/**`. c11's raise-site migration touches 152 files in every compiler package, overlapping every other W1 worker. c11 cannot run in W1 2F as one change; it needs a new two-stage constraint (proposed S-D below).

### 2.3 Strongest existing solutions

- **rustc:** diagnostics moved from free-form `struct_span_err!(…, "text")` to `#[derive(Diagnostic)]` structs with Fluent slugs. The text lives once in `.ftl` resources, and the fields are typed arguments. Internal lints (`untranslatable_diagnostic`, `diagnostic_outside_of_impl`) ratchet the remaining free-form sites down to zero, crate by crate.
- **Clang:** `Diagnostic*Kinds.td`. One TableGen row per diagnostic, the format string with typed `%0` arguments and `%select{…}`. Raise sites pass arguments only (`Diag(Loc, diag::err_x) << T`) and can never supply prose.
- **Swift:** `DiagnosticsSema.def`. Rows are typed by argument list (`(Type, Identifier)`), and the compiler rejects a raise with the wrong argument types.
- **Jet already has the target shape in Core:** `reject(CodableTagFieldNeedsKey{}, at: self.__site_span)` (`Core/Encoding/Codable.jet:250`) raises a typed row value whose `what(self)` is the only text. c11 is a cutover to an existing mechanism (I8), not a new design.

### 2.4 Claims attacked

- **"The registry is typed rows" means c11 is nearly done.** False. Typed rows exist, but they are not the text source (F1).
- **"`diagnostics_generated_from_registry` proves single-source projection."** Only partly. It checks that four projection files do not bypass the registry. It does not check raise sites, which hold the shown prose (F1), or non-numeric codes (F3).
- **"Coverage counts are code-keyed and complete."** False. Library rows and `E-…` codes are uncounted (F2, F3).
- **"c9 needs a new ratchet test."** False. The ratchet exists with two of its three counts at 0 (§2.1). A second ratchet for raise sites would be a duplicate mechanism (I8); the new count belongs in the same guard.

### 2.5 Verdict

- c11 is the root. Adding c9's 158 snapshots or building c8's guide pages before it fixes the wrong text source and doubles the later work. **Order: c11 stage 1 → c6, c7, c9 → c8 → c11 stage 2 completion.**
- Stage 1 fits W1 2F's claim: the API, the guard and the Prelude/Foundation files.
- Stage 2 cannot fit: it migrates call sites in each owning package's wave. That is the proposed S-D constraint.

### 2.6 Binding cutover list

1. **Raise by value (stage 1).** Add `report(row: D, at: Span)` for `D: Diagnostic` in `Compiler/JetFoundation/Source/Registry/Diagnostics.jet`. It renders `row.what()/why()/fix()`; this is the Core `reject` shape. `diagnostic_from_registry` keeps metadata projection only.
2. **A fourth ceiling in the existing ratchet (stage 1).** Add `TEXT_RATCHET_LITERAL_RAISE` to `Tests/Guards/diagnostic_text_ratchet.jet`, beside its three ceilings, counting literal-prose raise sites (`sema_error`/`sema_lint`/`sema_error_optional`/`diagnostic_from_registry` called with a string literal, and coded records with `what: "` outside the registry). Set the ceiling from a printed command; today `git grep -n -E 'sema_error\("[A-Z]+[0-9]{4}", [^,]+, "' -- Compiler | wc -l` prints 1,606, and `git grep -n -E 'code: "[A-Z]+[0-9]{4}".*what: "' -- Compiler ':!Compiler/Prelude/Diagnostics.jet' | wc -l` prints 65 one-line coded records (32 of them in `Compiler/JetFoundation/Source/Registry/BuildOptions.jet`; test sources included). The guard's own count replaces both once it exists. Do not add a second ratchet test. `Tests/Guards/DiagnosticRegistry/report_sites.jet`, which already reads every raise file for hand-built report headings, is the other natural home; pick one.
3. **Stage 2, per package, in each owning wave.** Replace each literal raise with its row struct; add fields where a hole is needed. Delete the `.replace("{{hole}}")` helpers (`Sema/Diagnostics.jet:355-380` and their kin). When the count reaches 0, delete `sema_error(code, span, what, why, fix)`, `sema_lint` and the 5-argument `diagnostic_from_registry`. No alias stays (greenfield).
4. **Library rows (F2).** The registry is the union of every `impl Diagnostic` reachable from Prelude and Core, generated into `DiagnosticRows`. `diagnostics_coverage.jet` reads that generated set, not two hard-coded paths. Each library struct gets its own registered code, or is the compiler row itself, so one code has one What.
5. **Hole lint (F4).** A row whose What/Why/Fix contains a backticked identifier that no field interpolates fails the guard. Fix `WebBoundaryTypeNotAllowed` with `type_name` and `attribute` fields, so `jet explain` and its guide page no longer name a fixed `Point`.
6. **c7.** The orchestrator settles both c7 clauses (M2) before 2F touches E35xx; 2F does not add rows to diagnostics.md meanwhile.

Not binding until the orchestrator or the owner rules (M7): the one code grammar for the 16 `E-…` rows (F3). Renumbering them contradicts `code_laws.jet` ("codes are never renumbered") and I4's code stability. It can proceed only as a greenfield cutover that changes `code_laws.jet` in the same batch, with the orchestrator's or the owner's approval; the alternative is to keep the codes and teach both guards the `E-…` form.

### 2.7 Proof commands

- `jet test Tests/Guards/diagnostics_coverage.jet`
- `jet test Tests/Guards/DiagnosticRegistry --filter diagnostics_generated_from_registry` (the test lives in that nested package; c11's card proof, `jet test Tests/Guards --filter …`, probably selects nothing: M6)
- `jet test Tests/Guards --filter diagnostic_text_ratchet` (the existing guard, with the fourth ceiling at 0 when c11 closes; its `#Test` names read `diagnostic text ratchet: …`, :123 and :149, so the orchestrator checks that this filter selects them: M6)
- `jet test Tests/Guards --filter diagnostic_guide_pages`
- `jet test Tests/Guards --filter ui_nodiag_census`
- `jet test Compiler --profile ui --filter E35`
- Structural, at stage 2 end: `git grep -n -E 'sema_(error|lint)(_optional)?\("' -- Compiler` prints nothing.

---

## 3. #6898: jet fmt is safe; single sources for literals, comments and the meaning oracle

### 3.1 State

- c4, c7 and c12 are met.
- c2, c3, c8, c9, c10, c13, c14, c15, c17, c19, c20, c21 and c22 are open.
- The blueprint puts c2–c22 (except c17) in W1 2A and c17 in W2. 2A's claim is `Compiler/JetParser/Source/Formatter/**` (G2 wave-1 brief).

### 3.2 Findings

**F1. c13: the formatter still re-spells literals from values, through its own tables; its reserved-name half looks done.**

- Escape logic lives in `Compiler/JetParser/Source/Formatter/Formatter.jet:836-901`: `jfmt_control_at`, `jfmt_push_scalar_escape`, `jfmt_escape_str_multiline`, `jfmt_escape_str_lit`. It hard-codes bytes 9, 13, 92, 123, 125, 127 and the C1 lead byte 194.
- It also borrows a third table, `ast_comptime_debug_escape`, the comptime Debug formatter (`:826`, `:862`, `:880`).
- Float spelling appends `".0"` (`:818-821`).
- The source-slice fast path for floats (`:812-815`) shows the better design is already half there: when a literal has source text, keep it byte for byte.
- c13 also requires the formatter to spell "reserved names from the lexer … and no `__jet_` prefix test". Its proof is `git grep -n '__jet_' -- Compiler/JetParser` showing no formatter prefix test. Today that grep prints 15 lines. The only formatter hit is a comment (`Compiler/JetParser/Source/Formatter/Structure.jet:108`); the others are parser sites (`Parser/ExpressionForms/Loops.jet:564,650`, `Parser/Types.jet:87,499,506`, `Parser/Declarations/Foreign.jet:144`) and tests. The formatter's reserved-name checks already go through shared readers: `jfmt_is_generated_label` (`Formatter.jet:516`) calls `classify_identifier` (`Compiler/JetFoundation/Source/Syntax/Spellings.jet:12`), and `jfmt_member_name_prefix` (`Formatter/Items.jet:401`) calls the `ast_comptime_generated_*` helpers. So this half looks satisfied in source; the closer runs the grep and the cutover keeps it so.

**F2. c17: the proof as written can never pass without changing non-Jet meanings.** Quoted `"//"`/`"///"` hits in Compiler non-test sources: 13 in 9 files.

| Kind | Hits | Sites |
|---|---|---|
| Registry rows: the source rows and their generated projection | 4 | `Compiler/JetFoundation/Data/Syntax/CoreSurface.jet:216,220` (the registry's own source rows, `COMMENT_PREFIX` and `DOC_COMMENT_PREFIX`); `Compiler/JetFoundation/Source/Registry/SyntaxRegistry.jet:8,12`, the only generated file here (its line 1: generated by `Tools/Agent/JetpackSyntax.jet`) |
| Generated embedded prelude words | 1 | `Compiler/JetSema/Source/Sema/PreludeRows.jet:6598` |
| C/HTML header scanning or URL checks | 7 | `Compiler/JetCLI/Source/CLI/ImportBindings.jet:362,413`; `ImportHeaders.jet:42`; `Compiler/JetDevServer/Source/EditorHost.jet:917`; `WatchService.jet:768`; `WebErrorPage.jet:878,966` |
| Real Jet comment scanner | 1 | `Compiler/JetSema/Source/Sema/Calls/Resolution.jet:172`, a line-prefix scan of `prelude.jet` |

- The scanners named in the criterion largely already import `COMMENT_PREFIX`/`DOC_COMMENT_PREFIX` (DebugCompile, Docs, Doctests, EditorGrammars, LogExplain, StyleCheck, GraphJSON, EditActions).
- "git grep … finds only the registry rows" cannot hold while C headers and URLs legitimately contain `//`.

**F3. c20/c22: two meaning oracles with separate, unregistered allow-lists (I8).**

- `Compiler/JetCLI/Tests/FmtLossless.jet:248-308` compares tokens, with hand `skip` rules for commas, semicolons and so on.
- `Compiler/JetParser/Source/Formatter/Structure.jet:105-138` compares the Program's `:Debug` string after byte-pattern blanking (`"id: "`, `"Span {{ start: "`, `block_spans`, `else_arms`, `call_closes`, `arrow_body`, `Paren`, `Never!`).
- c20 wants the oracle to accept "only rewrites a spec line ratifies". Today the ratified rewrites are spread across two code lists, and neither cites a spec line.
- c20's structured proof on the card is `{"profile":"cmd","args":["Tools/Agent/FmtLossless.jet"]}`. That file does not exist; the tool is `Compiler/JetCLI/Tests/FmtLossless.jet`. This review uses the real path in §3.7, but a worker may not swap a proof: the orchestrator amends it (M5).
- *[inference]* Blanking every `id: ` by byte pattern also blanks any meaningful record field that happens to be named `id`. A format that changed such a value would pass.
- c22's name-text expansion is present (`Structure.jet:90-97` writes interned names as text), so part of c22 may already hold. A verifier must run its stated proofs.

**F4. Status conflicts to settle before work starts.**

- c12 (corpus formatted, `FmtCorpus --check` exits 0) is **met**. c21 says `BuildExpr.jet`/`BuildTypes.jet` are not fixed points, and blueprint S10 still schedules the corpus reformat in W5. Either c21 is a later regression, or those files are excluded.
- c21 already has its proof case, `Tests/Cases/Fmt/fmt_repository_fixed_point.case` (the card's structured proof filters `fmt_repository_fixed_point`).
- Running `jet Tools/Agent/FmtCorpus.jet --excluded Compiler/JetIR` and `--check` once is a read-only sweep, not a heavy job. It settles which, before 2A starts.

### 3.3 Strongest existing solutions

- **gofmt (`go/printer`):** prints `BasicLit.Value`, the literal's **source text**, verbatim. It never re-spells a literal from its value, so it has no escape table and cannot change a literal's meaning.
- **rustfmt:** likewise keeps literal source text, and normalizes only whitespace and layout.
- **Prettier:** normalizes only quote style, through one documented option, and keeps escapes as written.
- **Meaning oracles:** rustfmt and gofmt test AST equality after formatting with **one** comparator that ignores spans structurally (by type), not by text pattern.
- **One canonical-rewrite table:** Black's documented "AST-equivalent except for these listed transformations", checked by `--safe` mode through a single `assert_equivalent`.

### 3.4 Claims attacked

- **"c13 needs a lexer-owned escape table the formatter calls."** Over-engineered. The formatter should not re-spell source literals at all; copying token bytes removes the table. Only **synthesized** literals (from `--simplify` rewrites or fixes) need spelling. That one function is the inverse of the lexer's decoder, with a property test `lex(spell(v)) == v`.
- **"c17 is a grep-to-zero."** False as written (F2). The real offender is a single Jet-source line scanner, and that scanner is a hand parser of `prelude.jet` (see #7036 c4's intent). The right fix reads prelude declarations from the parsed AST.
- **"FmtLossless plus the structure check are two independent safety nets."** They are two allow-lists with no common authority (F3). Disagreement between them is exactly how the c20 finds (comments moved, grouping parentheses dropped) slipped through.

### 3.5 Verdict

The card is buildable, but three criteria need a design change or an orchestrator amendment first:

- **c13:** source-byte literals plus one inverse of the lexer's decoder, with an owner for the lexer half.
- **c17:** the proof scope (M3).
- **c20:** one rewrite table that both oracles read, and a proof path that exists (M5).

Everything else is ordinary bug fixing under the existing cases.

### 3.6 Binding cutover list

1. **Literals are copied; reserved names stay shared (c13).** The formatter writes a literal token's source bytes whenever the token has a source span. Delete `jfmt_escape_str_lit`, `jfmt_escape_str_multiline`, `jfmt_push_scalar_escape` and `jfmt_control_at`, and the `ast_comptime_debug_escape` uses in the formatter. For synthesized literals, one `spell_literal`, the inverse of the lexer's decoder, with a `#Test` property over every escape class (C0, DEL, C1, braces, backslash, CR, tab, `\u{…}`) and float specials. `jfmt_float_literal_spelling` keeps only its source-slice path plus a call to that function. The formatter keeps reading reserved names through `classify_identifier` and the generated-name helpers, and gains no `__jet_` prefix test.
   - **Where `spell_literal` lives needs an owner.** The decoder is `Compiler/JetLexer/Source/Lexer/Payload.jet` (`decode_string_content` :902, `decode_char` :1254), outside 2A's claim (`Compiler/JetParser/Source/Formatter/**`), and no G2 brief claims `Compiler/JetLexer/**`. Either the orchestrator names a wave owner for `Payload.jet` and the function goes there, or the inverse stays inside `Formatter/**` and its property test imports the lexer's decoder. The orchestrator picks one before 2A starts.
2. **One rewrite registry (c20, c22).** A table in `Compiler/JetParser/Source/Formatter/` lists each canonicalizing rewrite: id, the ratifying `Docs/Spec` line, and the token-delta shape. Both the `FmtLossless` skip rules and the `Structure.jet` blank list come from it. A skip or blank that names no row fails a test. The structure comparator blanks by AST field type (`Span`, node id), not by the byte pattern `"id: "`.
3. **Comment sigils (c17).** `Resolution.jet:172` reads prelude names from the parsed prelude, not a line-prefix scan. Every Jet-comment scanner imports the registry constants. The C, HTML and URL sites keep their own literals under a named foreign-syntax rule in the guard, once the orchestrator amends c17's proof (M3).
4. **Fixed points (c15, c21).** Run the F4 sweep first. Each non-fixed point gets a minimal Fmt case before its fix; c21's two files (`Compiler/JetIR/Source/BuildExpr.jet` and `BuildTypes.jet`) are proved by `Tests/Cases/Fmt/fmt_repository_fixed_point.case`. c15's three sources left out for instability (`Jetpack/Store/Tests/StoreIngestLate.jet` and two `Tests/Conformance/Corpus/Core/Web` files) rejoin the corpus only when their cases pass.

### 3.7 Proof commands

- `jet test Compiler --profile cases --filter Fmt/`
- `jet test Compiler --profile cases --filter fmt_repository_fixed_point` (c21)
- `jet test Compiler/JetCLI/Tests/FmtLossless.jet` (c13's own proof; c20's card proof names `Tools/Agent/FmtLossless.jet`, which does not exist: M5)
- `jet test Compiler/JetParser/Tests` (Structure.jet, the new spell/lex property, the rewrite-registry test)
- `jet Tools/Agent/FmtCorpus.jet --check` (with `--excluded` once, for F4)
- Structural: `git grep -n -E 'jfmt_(escape_str|push_scalar_escape|control_at)' -- Compiler` prints nothing; `git grep -n 'ast_comptime_debug_escape' -- Compiler/JetParser/Source/Formatter` prints nothing; `git grep -n '__jet_' -- Compiler/JetParser/Source/Formatter` prints no prefix test (today: the comment at `Structure.jet:108` only).

---

## 4. Gaps → criteria, orchestrator amendments and ballots

Workers do not write Tower. The orchestrator attaches these.

| # | Card | Gap | Kind | Proposed text |
|---|---|---|---|---|
| C1 | #7036 | F4 fail-open policy tokens | criterion | "SQL policy scoping refuses a statement the SQL grammar does not read to its end. With no `;` in the input, a `'` inside a double-quoted identifier followed by a further clause, and a lone unterminated `'`, are each refused. Proof: `jet test Compiler --profile cases --filter DB/policy_rejects_unparsed_tail`." |
| C2 | #7036 | F1 hand head lexers | criterion | "No Core head keeps a private DSL lexer or brace scanner: highlight and scan_end come from its grammar's plan. Proof: `git grep -n -E '_dsl_(tokens\|scan_end)\|sql_dsl_is_keyword' -- Core` prints only Core/Grammar/Grammar.jet." |
| C3 | #7036 | F5 name-substring classes | criterion | "Derived token classes come from a declared or pattern-derived category, never the terminal's name; a non-keyword terminal named STRICT, POINT or STAGE highlights by its declared or pattern-derived category. Proof: a Core/Grammar #Test per case." |
| C4 | #7036 | F6 holes in scan_end | criterion | "A `}` inside a Jet string inside a hole does not end any head's literal. Proof: one GrammarLiterals case per head." |
| C5 | #7036 | F2 five SQL grammars | criterion | "Core/DB has one SQL terminal set; every SQL rule set imports it. Proof: `git grep -n -E '^(priv )?[A-Za-z]+: Grammar\{' -- Core/DB` shows one terminal home, plus `jet test Compiler --profile cases --filter DB/`." |
| C6 | #7036 | F3 tree scoping (G-D15/16) | criterion | "DB policy scoping walks the SQL Script tree; the byte scanners sql_find, sql_skip_quoted, sql_has_control, sql_has_comment, sql_word_index, sql_count, sql_clause_word and sql_clause_start are deleted." |
| M1 | #7036 | F9 c9 proof cannot isolate grammar cost | Orchestrator amendment | Name the seed explicitly, add a one-compiler isolation cell (the same corpus with N head literals vs equivalent plain String calls, `jet perf attach --lens counts`, grammar-plan spans attributed), and add the structural trace proof (one plan evaluation per grammar per compile; zero for Core heads served from the Core bodies record). Keep the `--against` run as a no-regression check. |
| C7 | #7036 | F8 audit drift | criterion | "Docs/Audits/2026-11-25-grammar-literals-review.md §8 lists every kept hand parser with its reason and the pair evidence path that exists." |
| S-D | #6752 | F6 scope | blueprint constraint | c11 stage 1 (typed `report`, the fourth ratchet ceiling) in W1 2F; stage 2 (raise-site migration) per package inside each owning wave; final deletion of the 5-argument raise API when the ceiling reads 0. |
| C8 | #6752 | F1 two prose sources | criterion | "The text a user sees for a code is its row's What/Why/Fix filled from the row's fields; no raise site passes prose. Proof: the literal-raise ceiling in `Tests/Guards/diagnostic_text_ratchet.jet` reads 0, run by `jet test Tests/Guards --filter diagnostic_text_ratchet`." |
| C9 | #6752 | F2 library rows | criterion | "The coverage and ratchet guards read every `impl Diagnostic` reachable from Prelude and Core, and each code has one What. Proof: `jet test Tests/Guards/diagnostics_coverage.jet`, with a planted library row." |
| C11 | #6752 | F4 frozen text | criterion | "No row text names a backticked identifier that no field fills; WebBoundaryTypeNotAllowed's `jet explain` and guide-page text name the type through a field, never a fixed `Point`. Proof: the hole lint in the registry guard, and the E-WEB-ABI-TYPE guide page." |
| M2 | #6752 | F5 c7's two clauses | Orchestrator amendment | (a) E3501 was removed on purpose in `b41fd1d2b9e` ("remove 17 registered codes that nothing emits"): drop it from c7, citing that commit. (b) "registered in diagnostics.md" contradicts `Docs/Spec/diagnostics.md:27-31` (the impls are the only copy): amend it to "registered in Compiler/Prelude/Diagnostics.jet". (c) Correct the G2 wave-1 brief, which tells 2F to add E35xx rows to diagnostics.md. |
| M6 | #6752 | proof paths | Orchestrator amendment | c11's proof `jet test Tests/Guards --filter diagnostics_generated_from_registry` does not reach the nested package `Tests/Guards/DiagnosticRegistry/` (own `package.jet`); amend it to `jet test Tests/Guards/DiagnosticRegistry --filter diagnostics_generated_from_registry`. Also confirm that c9's `--filter diagnostic_text_ratchet` selects the guard's tests, whose names read `diagnostic text ratchet: …`. |
| M7 | #6752 | F3 non-numeric codes | Orchestrator or owner ruling | The 16 `E-…` rows evade code-keyed guards. Renumbering them contradicts `code_laws.jet:1-6` ("codes are never renumbered") and I4. Options: (A) renumber as a greenfield cutover, changing `code_laws.jet`, callers and snapshots in the same batch; (B) keep the codes and make both guards' code grammar admit the `E-…` form. If A changes a stated law, it is an owner ballot. Until ruled, no criterion asks for renumbering. |
| C12 | #6898 | F1 literal tables | criterion (refines c13's means; c13's text unchanged) | "jet fmt copies every source literal token byte for byte; a synthesized literal is spelled by the inverse of the lexer's decoder, and `lex(spell(v)) == v` holds for every escape class; the formatter has no `__jet_` prefix test and reads reserved names through the shared identifier classifier. Proof: the property #Test, `git grep -n '__jet_' -- Compiler/JetParser` with no formatter prefix test, and `jet test Compiler/JetCLI/Tests/FmtLossless.jet`." |
| C13 | #6898 | F3 two oracles | criterion | "FmtLossless and the structure oracle read one rewrite table whose rows cite a Docs/Spec line; an unlisted skip or blank fails. Proof: a JetParser #Test with a planted unlisted rewrite." |
| M3 | #6898 | F2 c17 proof | Orchestrator amendment | Scope c17's grep to Jet-comment scanning: exempt the registry rows and their generated projection and the named C, HTML and URL sites by rule, or make it a guard that lists them. |
| M4 | #6898 | F4 c12 vs c21 vs S10 | Orchestrator check | Run `jet Tools/Agent/FmtCorpus.jet --check` and `--excluded` on the batch compiler. Then decide whether c21 is a regression of met c12, and drop the reformat from S10 if it is done. |
| M5 | #6898 | F3 c20 proof path | Orchestrator amendment | c20's structured proof runs `Tools/Agent/FmtLossless.jet`, which does not exist; amend it to `jet test Compiler/JetCLI/Tests/FmtLossless.jet`. c12's proof text also spells `Tools/agent/` in lowercase (`Tools/Agent/FmtCorpus.jet` is the real path); c12 is met, so this is a record correction only. |
| M8 | #6898 | F1 lexer owner | Orchestrator assignment | Name the owner of `spell_literal`: a wave owner for `Compiler/JetLexer/Source/Lexer/Payload.jet`, or keep the inverse inside `Compiler/JetParser/Source/Formatter/**` (2A) with a property test over the lexer's decoder. |
| B1 | #7036 | C3 via a new notation spelling | ballot (only if chosen) | A declared terminal category in the grammar notation is user-typable syntax (I7). Options: (A) a category annotation in the notation; (B) categories derived from terminal patterns, with no syntax. B needs no ballot; recommend B unless a head needs an override. |

## 5. What this review does not prove

- Nothing was built or run. Every "fails"/"misfires" claim in §1 F4–F6 and §3 F3 is from reading the code.
- The F9 seed-compatibility claim is an inference.
- The count of 1,606 literal-prose raise lines is a regex count: `git grep -n -E 'sema_error\("[A-Z]+[0-9]{4}", [^,]+, "' -- Compiler | wc -l`. It undercounts sites that pass a variable or a formatted string, and it covers `sema_error` only; the ratchet's own count (§2.6 step 2) also covers `sema_lint`, `sema_error_optional` and `diagnostic_from_registry`.
- The 65 one-line coded records (`git grep -n -E 'code: "[A-Z]+[0-9]{4}".*what: "' -- Compiler ':!Compiler/Prelude/Diagnostics.jet' | wc -l`) include 32 rows in `Compiler/JetFoundation/Source/Registry/BuildOptions.jet` that still need classifying as emit text or tables, and miss records split across lines.
- Whether a run of the top `Tests/Guards` package reaches a nested guard package was not run; M6 rests on the package layout and the G2 brief's reading of it.
- #7036 G-E12 (duplicate integer parsers moved to `core.text.parse`) was not re-verified on this snapshot.
