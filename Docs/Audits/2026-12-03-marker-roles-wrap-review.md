# Design review: the marker role ladder, the `wrap` role, the `jet expand` source lens and dual-source `jet debug` (#7004)

- **Date:** 2026-12-03
- **Card:** #7004, criterion 1 (proposal item P2)
- **Base:** `dev` at `10ac39395cf`. Every `file:line` below was read at that commit with `git show 10ac39395cf:<path>` or `git grep … 10ac39395cf`. Census counts exclude `Docs/Audits/`, `Docs/Research/` and `Tools/Tower/.tower/` unless stated.
- **Settled inputs:** #7004 Q2=A, Q1=A, Q3=B, Q4=A, then Q3 (refined) and Q5=A, in that log order (all 2026-12-03). #7011 Q1=A, Q2=A, Q3=A, Q4=A, Q5=B. #7077 Wave 2 seam S2 (`ExpandItems`). D-META-LADDER1.
- **Supersedes:** the 2026-11-26 review (`Docs/Audits/2026-11-26-marker-roles-wrap-lens-review.md`). That review is on `master`, was never landed on `dev`, and was written against `41e06744a41`. §1.2 lists its claims that are now false.

## Verdict

**PASS, with conditions.** The build may start once the 23 criterion rows in §8.1 are on #7004 (plus the 3 rows in §8.2 on #7011) and ballots B2–B4 in §8.3 are filed.

- One ballot asks the owner to amend a settled choice, and says so. B4 asks to amend #7011 Q2's "wrap signatures stay plain `fn() -> R E!`" so that a single-call wrap may type its thunk `#Once` (§4.3). No other gap reopens a settled choice.
- The rewrite rung's name is not a ballot. #7004's log rules Q1=A ("`Meta.Code.Rewrite` stays on build: fn hooks only") before Q3=B and the refined Q3, which both name `Meta.Rewrite`. The newer ruling wins on the name, and Q1's placement (build hooks only) stands. The rename is binding cutover (§4.4 item 5, S3, R22).
- Each other gap is either an implementation law inside the approved scope (which this review fixes as a row) or a naming/surface choice only the owner can make (B2, B3).
- No slice waits on a ballot to start. Only R4's final rule waits on B4, and only `Meta.jet`'s `Include` case waits on B3.

---

## 1. What is settled, and what the old review got wrong

### 1.1 The settled design (owner decisions, 2026-12-03)

| Q | Ruling | Binding consequence |
|---|---|---|
| Q1=A | `wrap` lives inside `impl Marker { … }` next to `expand`/`check`/`row`. It uses today's automatic pass-through of effects, not the deleted `-[via f]>`. `Meta.Code.Rewrite` stays on `build: fn` hooks only. | Today the parser accepts only settings, `check`, `row` and `expand` (`Compiler/JetParser/Source/Parser/Declarations/Markers.jet:109-155`, error text "expected a marker setting, `expand: fn`, `check: fn` or `row: fn`"). `wrap:` becomes the fourth member. The newer Q3 renames the rung to `Meta.Rewrite`; Q1's placement on build hooks stands (§4.4 item 5). |
| Q2=A | Lower `#WrapMarker` inside the target body. Keep `apply(Name(args), f)`. Retire bare `apply(f)` unwrapping. | Deletes call-site wrapping (`CallablePolicies.jet:231-246`) and the unwrap path (`:248-274`). |
| Q3=B, then Q3 (refined) | Q3=B: "Meta.Note, Meta.Check, Meta.Generate, Meta.Wrap, Meta.Rewrite in Core/Compiler/Meta.jet". Refined: unified `Meta.Note/Check/Generate/Wrap/Rewrite` effects in `Core/Compiler/Meta.jet`. Per-dependency `{ allow: [...], deny: [...] }` inside `authority.grants`. The list shorthand `[E]` stays allow-only. Root `allow`/`deny` stay separate. No `MarkerRole` enum. | §4.4–§4.6. The rewrite rung is `Meta.Rewrite`, and every `Meta.Code.Rewrite` migrates (R22). |
| Q4=A | Bare `jet expand FILE` defaults to `--lens source`. Keep the `--facts` alias. Add `--marker <Name>`. | §4.7 |
| Q5=A | Dual-source coordinates. User code keeps its `.jet` lines. Generated or wrapped code points at `.jet/expanded/<path>.expanded.jet`. | §4.8 |
| #7011 Q5=B | `#Policy(...)` is compile-time tightening only. Run-time wrappers are direct wrap markers (`#Retry`, `#Deadline`, `#Audit`), stacked as `#[Deadline(2s), Retry(3)] {…}`. `BodyFnValueKind.Policy` retires into #7004's mechanism. | The `#Policy(callable(...))` chain route is deleted: the callable branch of the parser's `.Policy` arm (`Parser/Items.jet:2367-2381`, branch `:2369-2375`), `Parser/Declarations/Policies.jet:1-4,48-51,134-145`, and the chain's copy in function-type metadata (W12). |
| #7011 Q2=A | Wrapped blocks yield a value like closures and refuse escaping `return`/`break`/`skip`. Wrap signatures stay plain `fn() -> R E!`. Multi-attempt wrappers lint on unguarded outer `^` mutation. | §4.2, §4.3. Ballot B4 asks to amend the "plain" clause for single-call wraps. |
| #7011 Q4=A | Deletes `Site.Text` and folds `Site.Operation` into `Site.Expression`, "leaving 19 genuinely implemented Site variants". | §4.2 (R2's code sites). |

**History note.** D-MARKER-DECL1 (ratified A on 2026-10-06, archived 2026-11-17) retired `apply()` outright, on the grounds that "a marker is not a value". #7004 Q2=A is the newer owner ruling and keeps `apply(Name(args), f)`. Under the precedence rules Q2 governs. D-MARKER-DECL1's proposed "retired-word teaching errors" (`policy x(` → `marker X(`) are **not** carried over. The current greenfield rule gives a removed form only the ordinary unknown-name diagnostic.

### 1.2 Corrections to the 2026-11-26 review

1. **"bare `jet expand FILE` returns `not_ported_output`" is false at `10ac39395cf`.** Bare `jet inspect expand FILE` prints all ten lenses (`Compiler/JetCLI/Source/CLI/Inspect.jet:1990-2013`; per-lens dispatch at `:1974-1988`). Q4 therefore *removes* an existing behaviour, the all-lens view, and needs a replacement spelling or an explicit drop (ballot B2).
2. **The `-[via call]>` signatures are obsolete.** `spec.md:3959-3967` says a non-escaping rowless `fn` parameter passes its effects through automatically, and that `-[via f]>` is E0748 with a Safe fix to `-[]>`.
3. **Its Q3 options (a `MarkerRole` enum, or synthetic effects in a root-wide deny map) are superseded** by the refined Q3.
4. **Its inventory missed the type-level copy of the chain.** Its count of 8 `policy` declarations in 6 `.jet` files still holds at `10ac39395cf`: `git grep -n -E '^\s*(pub )?policy [a-z_]+\(' 10ac39395cf -- '*.jet'` finds 3 in `Examples/Basics/Functions/CallablePolicies.jet`, 1 in `Docs/Spec/Reference/syntax-surface.jet`, 2 in `Tests/Cases/UserPolicies/*.fixture`, and 1 in each of `Tests/UI/user_policy_{valid,bad_args}.jet`, plus 1 inline string in `Compiler/JetSema/Tests/BurnDownFixtures.fixture/BurnDownFixtures.jet:65`. But it never mentions `CallablePolicyChain` or `FunctionCallMetadata.policies`, the copy of the `#Policy` callable chain stored in function-type metadata (W12). §5 has the full list.
5. **It missed three findings that change the cutover:**
   - two independent parsers for `authority.grants` (§4.5);
   - `ExpandItems` generating items under a `-[]>` row (§4.6);
   - the existing `.jet/generated/` tree, which already gives build-hook output real file coordinates (§4.8).

---

## 2. Strongest existing solutions (primary sources)

| System | Primary source | Strongest idea | What Jet takes, and what it must beat |
|---|---|---|---|
| Python decorators | PEP 318 (peps.python.org/pep-0318), PEP 3129 (class decorators), `functools.wraps` (docs.python.org/3/library/functools.html) | One application syntax. Stacking is bottom-up in application, so `@A @B def f` = `A(B(f))` and the top decorator is outermost. The decorated name *is* the wrapped function, so recursion and direct calls see the wrapper. | Take the stacking law (top = outer) and "the name is the wrapped function". Beat two weaknesses. (a) A Python decorator may replace `f` with anything: signature, effects and failures go unchecked, and `functools.wraps` copies only metadata. Jet's wrap keeps the signature by construction because it receives a nullary thunk and returns its result type. (b) `__wrapped__` lets any caller reach the undecorated body. That is exactly what Q2 removes by retiring bare `apply(f)`. |
| Spring AOP / AspectJ around advice | Spring Framework reference, "Understanding AOP Proxies" (self-invocation is not advised); Kiczales et al., ECOOP 1997 | `proceed()` around advice: retry, transactions, tracing. | Spring proxies wrap at the *call boundary*, so a call from inside the object bypasses the advice. Jet's current `sema_policy_direct_value` (`CallablePolicies.jet:231-246`) is the same call-site design. AspectJ pointcuts apply advice at a distance. Jet must forbid both: lowering goes in the body (Q2), and a wrap may not `inherit` into scopes (§4.2, R2). |
| Swift macros | SE-0382 (expression macros), SE-0389 (attached macros), SE-0415 (function body macros), on github.com/swiftlang/swift-evolution | Macro *roles* are declared up front (`@attached(peer/member/accessor/body)`). Body macros replace a body while keeping the signature. Macro plug-ins run in a sandboxed process. Xcode shows each expansion as a buffer the debugger can step into. | Roles declared on the marker: Jet derives them from the `impl Marker` members (R6). Expansion buffers for the debugger correspond to the `.expanded.jet` companion (Q5). Beat one weakness: `Package.swift` has no per-dependency field that limits which macro roles a dependency may use; the sandbox is the same for every macro. Q3 gives a per-dependency line. Per-dependency control itself is not new (LavaMoat and cackle below). |
| Rust procedural macros | The Rust Reference, "Procedural Macros" (doc.rust-lang.org/reference/procedural-macros.html); RFC 1566; `cargo-expand` (github.com/dtolnay/cargo-expand) | `cargo expand` prints the crate after expansion. | Rust proc macros run unsandboxed native code and have no role ladder, and Cargo itself has no per-dependency permission field; cackle (below) adds one as an external tool. `cargo expand` output has no per-macro provenance, and debug info for macro-generated code collapses onto the invocation site. Jet's source lens labels each block with its marker (c4), and dual-source coordinates (Q5) give generated code its own lines. |
| Scala 3 `inline` and macros | docs.scala-lang.org/scala3/reference/metaprogramming/inline.html, …/macros.html; `scala.annotation.MacroAnnotation` (experimental) | `inline` gives guaranteed call-site expansion with typed quotes and splices. Macro annotations can transform definitions. | Typed, hygienic generation matches Jet's checked templates. Scala keeps macro annotations experimental precisely because definition rewriting breaks separate compilation and tooling. This matches Q1 keeping rewrite on build hooks only. |
| Koka effect handlers | Leijen, "Koka: Programming with Row-Polymorphic Effect Types" (MSFP 2014, arXiv:1406.2061); the Koka book (koka-lang.github.io/koka/doc/book.html), `with` statement | `with h` desugars the rest of the block into a function passed to `h`, exactly a nullary-thunk wrapper. Row polymorphism threads the thunk's effects through the handler without annotation. | Jet's `wrap(self, call: fn() -> R F!)` with automatic pass-through is the same structure. Koka shows the two laws Jet must state: (a) the wrapper's own effects add to the row of the code it wraps, and (b) a wrapper that may run its continuation more than once cannot be given a continuation that consumes a linear resource. Koka handles (b) by distinguishing linear effects. Jet already has a once-only function type, `#Once fn(...)` (`Compiler/Prelude/Markers.jet:376-382`; a second call is E0121, `Tests/UI/once_fn_second_call.{jet,stderr}`), so (b) is a choice of how a wrap types `call`, not a missing feature (R4, ballot B4). |
| LavaMoat | LavaMoat policy guide (lavamoat.github.io/guides/policy/); github.com/LavaMoat/LavaMoat README | A generated `policy.json` lists, per package, the globals, builtins, native modules and packages it may reach; a hand-written `policy-override.json` widens or narrows it. Packages are keyed by their canonical path through the dependency graph, so a look-alike name cannot take another package's grant. The application itself is unrestricted. Install scripts are off by default and allow-listed per package (`@lavamoat/allow-scripts`). | Per-dependency allow/deny, written by the root over an unrestricted root, is exactly the refined Q3 grant line; take it. Beat two weaknesses. (a) LavaMoat enforces at run time in SES compartments, and the guide says "automatic Policy generation is imperfect"; Jet charges each role at each marker application (R7), so a denied role is a compile error, not a run-time exception. (b) Its policy is a snapshot of observed use that must be re-audited on each change; Jet's line is written intent, checked against declared rows. |
| cackle (`cargo acl`) | github.com/cackle-rs/cackle, README and CONFIG.md | `cackle.toml` grants each crate the API classes it may use (`[pkg.crab1] allow_apis = ["fs", "process"]`, `allow_unsafe`), separately for build scripts (`build.allow_apis`) and test-only code (`from.test.allow_apis`). Build scripts and tests run in a per-script bubblewrap sandbox. | The closest Rust prior art for Q3: per-dependency permission, split by the phase that runs it, which matches Jet charging compile-time roles apart from run-time effects (R6–R8). Beat its stated limits: it is linker-level analysis where "a determined person could circumvent detection", and its proc-macro sandbox "is currently not granular, so if one proc macro needs more access it needs to be granted to all". Jet charges each role per marker against its declaring package (R7), the granularity cackle lacks. |
| JSR-45 SMAP | JSR 45, "Debugging Support for Other Languages" (jcp.org/en/jsr/detail?id=45, final 2003); the `SourceDebugExtension` attribute (JVM Specification §4.7.11) | A class file carries a source map (SMAP) in `SourceDebugExtension` that maps bytecode lines to lines in one or more *strata*, for example the JSP source and the generated Java. The debugger picks the stratum, so generated code keeps real coordinates in each view. | This is Q5's dual-source design: user lines in the `.jet` stratum, generated lines in the `.expanded.jet` stratum. Take the stratum idea: one record maps every generated node to its file and line (R15). Beat its weakness: SMAP is a side table that a consumer must choose to read, so tools that read only the primary line table see the generated file. R15 makes the same record feed `.debug_line`, `.debug_jetline` (fault reports), `.debug_jetsource`, the web source map and diagnostics. |
| C `#line` | ISO/IEC 9899:2011 §6.10.4 "Line control"; en.cppreference.com/w/c/preprocessor/line | A generator writes `#line N "file"` into its output, so diagnostics and debug info attribute the following lines to the original file. | The simplest dual-source scheme, and its failure mode: each output line gets *one* coordinate, so either the generated text or the original is visible, never both, and generated code with no source line is pinned to the nearest directive. Take: coordinates are attached by the generator at generation time, not recovered later (R14, R15). Beat: Q5 keeps both views, with user code on `.jet` lines and generated or wrapped code on the companion, plus a sha256-verified companion file (`.debug_jetsource`), not just remapped lines. |

---

## 3. Every place the same fact or operation lives today

### 3.1 "Run code around a function or block" (the wrap operation)

| # | Mechanism | Where | Fate |
|---|---|---|---|
| W1 | `policy name(...) { wrap(call) { … } }` declaration | Parser `Compiler/JetParser/Source/Parser/Items.jet:209-246` (`ParsedUserPolicy` :209; `parser_user_policy_ahead` :214 matches **any** top-level identifier `policy`; `parser_parse_user_policy` :220); `Parser/Entry.jet:1346-1358,1921-1923` | Delete (S2). |
| W2 | `UserPolicyDecl` carrier | `Compiler/JetFoundation/Source/AST/Items.jet:41,269,1590`; `AST/Remap.jet:1489-1493,2084`; `AST/Views.jet:5920`; `Tools/Agent/ASTCopyHelpers.jet:695`; `Compiler/JetCodec/Source/SyntaxCodec.jet:72,77,157,182,5067-5083`; `Compiler/JetParser/Tests/ASTCodec.jet:337`; parser imports `Parser/Entry.jet:33,38`; the `Program` debug print `Formatter/Structure.jet:107`; driver `Driver/ForeignProviders.jet:36,1095,1448,1464`, `Driver/Pipeline.jet:288,7628`, `Driver/Loader/Namespaces.jet:109`; sema `Sema/PreludeRows.jet:1275,1494` | Delete (S2). |
| W3 | Per-target wrapper clone `__jet_policy_{p}_{t}` | `Compiler/JetSema/Source/Sema/CallablePolicies.jet:17,89-139`. It clones `policy.body` and types `call` as the *target's full signature*, so `call()` cannot compile for a target with parameters. The synthetic name is special-cased at `Sema/FunctionCheck.jet:854` and `Sema/Registration/Items.jet:5371-5374`. | Delete (S2), including both name checks. |
| W4 | Call-site wrapping | `CallablePolicies.jet:173-196` (`sema_policy_wrap` builds `TFnValueKind.Policy`) and `:231-246` (`sema_policy_direct_value`), called from `Sema/Calls/Direct.jet:2413` | Delete (S2). Replace with body lowering (S1). |
| W5 | `apply` special form | `CallablePolicies.jet:248-274`, called from `Calls/Direct.jet:2591`. It is recognised by the unshadowed name `apply` (`:249`), and the name is not in any `Compiler/JetFoundation/Data/Syntax/` registry. E0104 "`apply` needs a callable value" (:253); E0355 for an invalid policy (:269). Bare `apply(f)` yields the unwrapped `NamedFn`. | Keep `apply(Name(args), f)` and register it (R17). Delete bare `apply(f)` (S2). |
| W6 | Silent no-op built-in policies | `CallablePolicies.jet:13-15` `sema_policy_builtin` skips `cache`/`retry`/`trace`/`registration`/`route`. `#Policy(trace(...))` and `apply(retry(3), f)` do nothing. | Delete (S2). `Retry`/`Deadline`/`Audit` become wrap markers under #7011. |
| W7 | Fn-value kind `Policy` | `Sema/Tree.jet:531,1139`; `JetFoundation/Source/Facts/Body.jet:548,1427` (`BodyFnValueKind.Policy(fn_type, policy_args, policy_conventions, wrapper, captures, callee)`); `Facts/BodyRemap.jet:213`; `JetCodec/Source/BodyCodec.jet:7045,7076`; `Sema/BodyFlatten.jet:909,1495`; `Sema/Effects/Checks.jet:7464,7623,7767-7792 (arm :7785),7824,10372`; `Expressions/Lambdas.jet:2428`; `Footprint.jet:1405`; `Statements/Assignments.jet:541,732`; `FunctionHeaders.jet:370-371` (comment) | Delete every arm (S2). |
| W8 | IR lowering per call | `Compiler/JetIR/Source/BuildRoutes.jet:2294-2350` synthesises a `BodyLambda` **per call site**. `ir_policy_arg` at `:2355`. `BuildExpr.jet:5131` (comment). | Delete (S2). One lowering per target body (S1, R5). |
| W9 | `#Policy(callable(...))` chain marker | `Parser/Items.jet:2367-2381`, callable branch `:2369-2375` (E0355 "a function can have only one `#Policy` callable chain" at :2371; `callable_policy_seen` declared at :2287); `Parser/Declarations/Policies.jet:1-4` (comment), `:48-51` (lookahead), `:134-145` (`parser_callable_policy_marker`); `CallablePolicies.jet:28` (`sema_policy_calls`); parser tests `Compiler/JetParser/Tests/Entry.jet:340,391` | Delete. Scoped `#Policy(settings)` tightening stays (#7011 Q5), including the scoped `else` branch at `Parser/Items.jet:2376-2380`. |
| W10 | Compiler-owned "around" hooks | `Compiler/JetFoundation/Source/Policy/MarkerHooks.jet:98` (`MarkerHook.Deadline`) plus `StepLimit`, `Context`, `Memo`, `Undo` rows; `Compiler/Prelude/Markers.jet:647-655` `Deadline` (`sites: [.Block, .Function]`, `jumps: .Transparent`); parser projection `Parser/Statements.jet:3497`; formatter `Formatter/Statements.jet:336` | #7011 owns migrating `#Deadline` to a wrap marker (§8.2). `#Memo` cannot be a wrap because it needs the arguments and a wrap sees only a thunk. It stays a hook, ordered by R1. |
| W11 | `meta.rewrite_body` | `Sema/Calls/Build.jet:721-826` (`rewrite_body`, charged as `Compiler.rewrite_body` at :807 under `Meta.Code.Rewrite`), `:828-874` (`allow_rewrite`, E0764 at :862). Output goes to `.jet/generated/<pkg>/rewrite_body/<f>.jet` (`JetDriver/Source/BuildSession/Session.jet:947`). | Stays (Q1), under the renamed `Meta.Rewrite` (R22). Its order relative to wraps is fixed by R1. |
| W12 | The `#Policy` callable chain copied into function *type* metadata | `Compiler/JetFoundation/Source/Types/Types.jet:568-580` (`CallablePolicy` :568, `callable_policy_display` :574, `CallablePolicyChain` :578) and `FunctionCallMetadata.policies` (:590); type interning `Types/TypeNodes.jet:320-326,502-508,673-680` (round-trip test literal :796); producer `Sema/Declarations.jet:172-224` (`sema_callable_policy_*` text helpers, `sema_callable_policies` :209), used at :282, imports :14-15; metadata copy `Sema/Calls/ComputeModels.jet:589` (`policies: metadata.policies`); empty-chain literals `Sema/Calls/Resolution.jet:836`, `Sema/Comptime/Reflection.jet:2546`, `Sema/Expressions/Constructors.jet:1626`, `Sema/Expressions/Lambdas.jet:4419`, `Sema/Registration/Items.jet:1801,2945,2963`, `JetParser/Source/Parser/Types.jet:944`, `JetIR/Source/CoreRecords.jet:49` (each file also imports the type: `:10-11`, `:11-12`, `:13-14`, `:10-11`, `:16-17`, `:7-8`, `:3`); `CallArgFlags.callable_policy` (`AST/Expressions.jet:118,237`) with 82 `callable_policy: None` literals on 67 lines of `Sema/PreludeRows.jet`; codecs `BodyCodec.jet:6603,6612,6632-6661` and `SyntaxCodec.jet:5583-5596,5614,5636`; SemIndex `callable_policies` (`JetSemIndex/Source/SemIndex/Build.jet:22,328,385,429-465,1455,1542`; `SemIndex/Types.jet:9,74`) and its `policies=[…]` signature print (`SemIndex/Build.jet:546-548`); CLI readers of `callable.policies` via `semindex_policy_display`: `JetCLI/Source/CLI/SemIndexJSON.jet:45,164-165` (writes the `"policies"` JSON key) and `JetCLI/Source/CLI/Expand.jet:15,419,432`; hot list `hot-text.list:1684`; tests `JetFoundation/Tests/Registry/ToolFacts.jet:4,14,25-29` and `Tests/Cases/CLIPartsExpand/expand_callable_signature_uses_one_checked_fact_document.case:9,18` (asserts `policies=[trace(…)]` and `"policies":[…]`) | Delete (S2, R23). A wrap lives on the target body, not in its callers' view of the type, so no type-level chain survives (#7011 Q5); SemIndex reports wraps from the R6 role record. |

### 3.2 Marker power (roles) and its effect rows

| # | Fact | Where |
|---|---|---|
| R-a | The Meta effect family | `Core/Compiler/Meta.jet` (50 lines): `Meta: enum { Generate, Include, Code, Host }` (`:20-36`). Expert = `Code`, `Host`. Access: `Generate`=Adds, `Code`=Replaces, else Reads. `MetaCode { Raw, Types, Rewrite }` (`:41-50`, `Rewrite` at :44), all expert. Header lines 1-18; lines 2-3: "Reading the program needs no Meta effect, so a read-only lint's row is `-[]>`." Line 6 names `Meta.Code.Rewrite`. |
| R-b | Extension-point catalogue (a second copy of the role→row fact) | `Core/Compiler/Compiler.jet:40-51` `EXTENSION_POINTS`: Marker expansion and Derive → `Meta.Generate`; Lint, Tool stage, `#run` → `[]`. Golden: `Tests/Cases/Effects/meta_marker_rows.case`. |
| R-c | Marker declaration record | `JetFoundation/Source/AST/Items.jet:314-339` `MarkerDecl`: `row` (None ⇒ "the row of `Marker.expand`, `Meta.Generate`"), `is_derive`, `check: Span?`, `pairs: Span?`. There is no `wrap`. |
| R-d | Applied-rule catalogue row | `JetFoundation/Source/Policy/AppliedRules.jet:34-46` `TAppliedRule` (sites, repeatable, owns_menu, inherits, resolution, jumps). There is no role. Built by `Sema/MarkerRules.jet:447` `sema_marker_rules_applied_row`. |
| R-e | Row classification of templates | `Sema/Registration/UserTemplates.jet:663-672` (`META_GENERATE`, `META_REWRITE` at :666, `META_TYPES`, `META_RAW`, the only `"Meta.*"` string constants in compiler sources besides `Pipeline.jet:7856 JET_DRIVER_META_HOST`). `:855-863` `sema_user_rule_row_generates` (:857): **no written row ⇒ generates**. `:865-884` E0774 (any non-Generate entry). `:939-944` E0775. |
| R-f | `ExpandItems` (Seam S2) | `Core/Prelude/Prelude.jet:779-783`: `expand_items: fn(self, name: String) -[]> ExpandItemsResult` (:781). This **adds items under an empty row**. Sema: `Sema/Registration/ExpandItems.jet:1-10`; driver `Pipeline.jet:7418-7709` (`jet_driver_comptime_expansions`). |
| R-g | Build-hook Meta charges | `Sema/Calls/Build.jet:607` (`Meta.Generate` performed), `:678` (Generate+Types), `:721-826` (Rewrite). Session `BuildSession/Session.jet:856-927` (E3514). Tests: `Tests/Cases/BuildEntry/a_root_denial_of_meta_generate_holds_through_dependencies.case`, `an_organization_denial_of_meta_holds_over_every_package.case`. |
| R-h | Marker-template charge against the declaring package | **None found.** `SemaUserRule.generates` (`UserTemplates.jet:648`) is read only at `:942` (E0775). No path charges a dependency's `expand -[Meta.Generate]>` against that dependency's grant line. Today a root `deny: [Meta.Generate]` stops `meta.add` (the R-g case) but not a dependency's marker template. |
| R-i | Deny-only effects (hard-coded name list) | `JetFoundation/Source/Policy/Authority.jet:36-43` `authority_is_deny_only` (Panic, Mem, Unsafe, Time.Wait); `:24` `AUTHORITY_AMBIENT_BASIC_EFFECTS`. |
| R-j | `Meta.Include` | Declared in `Meta.jet` and listed at `spec.md:3586`. `git grep` finds no compiler-source operation that performs it, only two UI comments (`Tests/UI/meta_comptime_host_meta_family_leaves_it_out.jet:1`, `meta_expert_leaf_root_only_meta_leaves_code_out.jet:3`). |

### 3.3 Per-dependency authority (`authority.grants`): two parsers, many readers

| Role | Where |
|---|---|
| Parser 1 (compiler) | `Compiler/JetDriver/Source/Driver/Loader/ManifestAuthority.jet:356-389` `jet_driver_parse_authority_grants`. List-only, with the error "`authority.grants:` must be a record like `{ "image-codec": [FS.Read] }`". Field list `:391+`. |
| Parser 2 (Jetpack) | `Jetpack/PackageModel/Source/Manifest/Blocks/Authority.jet:38` `PackageGrant{package, rights}`, `:322-333` `pkg_parse_grants` |
| Lock | `Jetpack/PackageModel/Source/Lock/Write.jet:312-316`, `Lock/Parse.jet:290`, `Lock/Schema.jet:93-95` (`effect_grants`) |
| Budget | `Jetpack/PackageModel/Source/Policy/EffectBudget.jet:442-446` (`pkg_effect_enforce[_with_written_allow]`), `:525-526` (a grant line is the dependency's ceiling unless expert-only), `:601` |
| Expert lending | `Compiler/JetDriver/Source/Driver/Pipeline.jet:7815-7852` (`jet_driver_expert_policies` :7823; `expert_held = grant.rights` :7847); budget diagnostics `:10321-10352` |
| Other readers | `Driver/Identity.jet:878-880`; `Loader/PackageRoot.jet:203,344,651`; `Jetpack/PackageModel/Source/Manifest/FactsDebug.jet:260`; `Jetpack/Provider/Source/Core/CanonicalPackageFacts.jet:257`; `Compiler/JetCLI/Source/CLI/GateProjection.jet:84-97` (prints a hard-coded `denied effects: none` at :96); `CLI/InspectRights.jet:123,301`; `CLI/SemIndexPackageJSON.jet:53` |
| Answer | `JetFoundation/Source/Policy/Authority.jet:163-207`: `authority_answer` (:163, deny wins), `authority_expert` (:172), `authority_expert_only` (:186), `authority_expert_answer` (:199) |
| Diagnostics | E1220 `Compiler/Prelude/Diagnostics.jet:15757-15784` (code :15762): its `why` says "a dependency's grant line is its whole limit, in place of `allow`" (:15777), and its fix says only "add … to `{dep}`'s line". E0777 `Sema/Effects/Checks.jet:1847-1875` (registry row `Prelude/Diagnostics.jet:9325`). |
| Registry | `Predicates.jet:44` `MANIFEST_BLOCK_GRANTS`; `Jetpack/Foundation/Source/SyntaxRegistry.jet:1482` `AUTHORITY_FIELD_GRANTS` |
| Tests | `Jetpack/PackageModel/Tests/EffectBudget.jet:161-265`, `LockRoundTrip.jet:396`, `PkgIntegrationManifest.jet:159`; `Compiler/JetSema/Tests/OrganizationAuthorityDeny.jet:39` |

### 3.4 Expansion views and generated-code coordinates

| Fact | Where |
|---|---|
| Expand command row | `Compiler/JetFoundation/Source/Registry/CLICommands.jet:201`: under `inspect`, `also_canonical_top_level: false`. Its usage lists 8 lenses; precedents for top-level promotion are `:204` (`audit`) and `:206` (`bind`). |
| Flag rows | `CLICommands.jet:1267` `--lens` (today "With prove: …"), `:1270` `--facts` (help lists 8 of the 10 lenses) |
| Lens table | `Compiler/JetCLI/Source/CLI/Expand.jet:33-44` `JET_CLI_EXPAND_LENSES` (10 lenses, no `source`). Header `:1-2`: "Projections of facts from the already checked program. No lens performs another analysis." |
| Arg parse | `Expand.jet:465-497`: knows only `--facts`. E2104 / E2941 fix texts repeat the lens list by hand. `else -> {}` (`:482`) **silently drops unknown flags**, so `--lens source FILE` today is swallowed (`--lens` is a value flag) and the all-lens view prints. |
| Bare command | `CLI/Inspect.jet:1990-2013` (all lenses; lens dispatch by name `:1974-1988`); `InspectB.jet:46,827-829`; `CLI/Registry.jet:281`; `Front.jet:468`; tests `Compiler/JetCLI/Tests/EmitAsm.jet:34-58` |
| Producers the source lens must render | Derives (`Registration/Derives.jet`, `SemaTemplateOrigin` at `:372-376`); user templates (`UserTemplates.jet`); `ExpandItems` (`Registration/ExpandItems.jet`); lazy and moved derives (`#Codable` now lives in `Core/Encoding/Codable.jet:183`, moved by #7077-2B in `49233403170`); wraps (new); build-hook modules (`.jet/generated/…`, `Session.jet:800,845,947`) |
| Generated-file dirs | `BuildSession/Declarations.jet:104-110,185` (`.jet/found`, `.jet/build/host`, `.jet/build/image`, `.jet/deps`); `.jet/generated/` path literals in `Session.jet:800,845,947,1131` and the owner check in `BuildSession/Graph.jet:217`. There is no `.jet/expanded/` anywhere. |
| Diagnostic coordinates | `Sema/Diagnostics.jet:59-75` `SemaSourceOrigin { Snapshot, CompilerGenerated }`, `SemaSourceSegment` |
| Debug coordinates | `JetBackend/Source/Image/Dwarf.jet:32-51` (`.debug_line`, `.debug_jetline`, `.debug_jetsource` = path + sha256), `:1820,1883-1895,2148`; `Image/Jetline.jet` (fault report / `jet crash`); `Image/Object.jet:1590`; `Image/Emission.jet:289`; `Image/StaticLink.jet:4152` |
| Debugger lookup | `Compiler/JetDebug/Source/Native.jet:1148-1197` `source_file` (a relative path is tried from the working dir, breakpoint roots, then up from the image to the first `.git`; the sha256 must match `.debug_jetsource`), `:2871`; `NativeDump.jet:577` |
| Web coordinates | `Compiler/JetCLI/Source/CLI/BuildWeb.jet:5,169` (`app.wasm.map`) |

---

## 4. Attacks

### 4.1 Composition order: one law, every spelling

**Claim attacked:** stacking "just works".

There are six spellings that put more than one wrapper around one body:
- `#A #B f`
- `#[A, B] f`
- a marker group that expands to `A, B`
- `apply(A, B, f)`
- `apply(A, f)` where `f` is itself `#B`
- `#A #B { block }` / `#A #B expr`

There are also three non-wrap transforms on the same body: `#Memo` (hook), `meta.rewrite_body` (build hook), and `#Inline`.

Today's example *relies on* replacement semantics: `apply(audit("outer"), audit("inner"), audited_load)` prints `audit:outer:audit:inner:ok` and drops the declared `#Policy(audit("users.load"))` (`Examples/Basics/Functions/CallablePolicies.jet:17`, golden line 3).

**Law (R1).**
1. Written order is outer-to-inner, the same for every spelling: top-to-bottom, left-to-right, group members in declared order, and `apply`'s leading arguments in order. All of them wrap *outside* whatever the operand already carries.
2. `apply` stacks; it never replaces.
3. A wrap runs on **every entry** to the body it marks, and nothing skips it: no caller, method value, `apply`, recursion, inlining, `#Memo` cache hit or `rewrite_body`. In practice:
   - wraps are applied to the final body after all rewrites, so a rewrite's `#{f.body}` paste sees the unwrapped body and the wrap stays outermost;
   - `#Memo` caches inside the wraps;
   - a recursive call re-enters the wrapped function, as in Python.

This law is what Q2's "callers can never bypass `#Audit`/`#Auth`" requires. Any other order for `#Memo` would let a cache hit skip `#Auth`.

### 4.2 Where a wrap may sit

**Attack:** the `Marker` trait lets a declaration list any of 22 `Site`s, `inherits: true`, `resolution`, `scopes` and `jumps` (`Core/Prelude/Prelude.jet:1007-1023` trait, `:1027-1050` sites, `:1067-1071` jumps), and the trait's default is `jumps: .Transparent` (`:1022`). #7011 Q4=A deletes `Site.Text` and folds `Site.Operation` into `Site.Expression`, which does not change R2's code-site list. A wrap marker declared with
- `sites: [.Module]`,
- `inherits: true`, or
- `jumps: .Transparent`

is AspectJ pointcut-at-a-distance, or a block whose `return` escapes through a closure (#7011 Q2 forbids that).

A wrap on a bodiless declaration (trait requirement, `extern fn`, `FunctionType` site) has nothing to wrap.

**Rule (R2):**
- A marker with a `wrap:` member may list only code sites: `Function`, `Method`, `Block`, and `Expression` (the last per #7011 Q3/Q4).
- It may not set `inherits`, `resolution` or `scopes`.
- Its jumps are `Sealed` whatever the trait default. Writing another value is refused.
- Applying it to a bodiless declaration is refused.
- Each refusal is a registered diagnostic with a UI snapshot (I4).

### 4.3 Effects, failures and moves through the thunk

**Claim attacked:** "wraps the function … without changing its body" (c2) implies the signature is unchanged.

**Effects.** `wrap(self, call: fn() -> R F!) -> R F!` uses automatic pass-through (`spec.md:3959-3962`), so `call`'s effects reach the caller. The wrapper's own written row, for example `-[Time.Wait]>` in a `Retry`, is ordinary effects of the target body, because lowering puts the call in the body.

**Rule (R3):**
- The target's written row must cover them, by the ordinary effect check.
- The diagnostic carries a secondary label at the marker. There is no new code, but a new UI snapshot is required.
- A wrap that escapes `call` (stores it, or spawns a task capturing it) needs a written row under E0743, as any callback does (`spec.md:3988-3990`).
- Today's `values.wrappers` pass (`Effects/Checks.jet:7767-7792`) is deleted rather than ported.

**Failures.**
- A target `fn() -> Int` instantiates the wrap with the infallible failure.
- A wrap whose `F` carries a bound (`Retry` bounds `F: Transient` under #7011 Q1) is refused on infallible targets by the ordinary bound check. This is the intended outcome, not a special case.
- A wrap that adds its own failure, such as a deadline error, must return a type that the target's declared failure accepts by the ordinary return rules. There is no implicit widening.

**Moves (R4).** A wrap may call `call` zero, one or many times. If the wrapped body consumes a parameter (`^^p`) or an outer binding, a second `call()` uses a moved value. Parameters are bound once per entry to the target, and every `call()` in that entry re-uses that one binding, so a second call sees the value the first call moved.

Jet already has the type that says "called at most once": `#Once fn(...)`. It is a registered marker (`Compiler/Prelude/Markers.jet:376-382`, sites `[.FunctionType]`, "allowing lambdas passed to it to move captures"; `Compiler/JetCLI/Source/CLI/SyntaxDictionaryData.jet:278`), specified at `spec.md:1977-1979,1994-1996`, carried as `FunctionCallMetadata.once` (`JetFoundation/Source/Types/Types.jet:591`) and parsed by `parser_parse_function_type_with_once` (`Parser/Types.jet:797`). Sema already proves single-call at the declaration that receives it: a second call or a call in a loop is E0121 "`cb` is `#Once` and can only be called once" (`Tests/UI/once_fn_second_call`, `once_fn_loop_call`), storing it is E0120 (`once_fn_call_scoped_store`), and a once/repeatable mismatch is E0113 (`once_fn_repeatable_mismatch`). So the open question is not whether Jet *can* prove single-call, but whether a wrap's `call` may be typed `#Once`.

**Cost of a blanket refusal.** Refusing every consuming body makes single-call wraps such as `#Audit`/`#Auth` unusable on any function that consumes a by-value parameter (forwarding a request, handing off a buffer). Those are the handlers Q2's "callers can never bypass `#Audit`/`#Auth`" is written for. Users would drop the marker or copy the value, which defeats the point.

**Options (ballot B4).**
- **A.** Keep the blanket refusal: a wrapped body that consumes a value it does not own afresh on each `call()` is refused at the application site, with a new registered code and snapshot.
- **B.** A wrap may declare `call: #Once fn() -> R F!`. The existing E0121/E0120 checks run on the wrap body once, at its declaration. A consuming body is admitted only when *every* wrap around it types `call` as `#Once`; `#Retry #Audit f` still refuses, because `Retry` re-runs `Audit`'s thunk. Under a plain-`fn` wrap the refusal of option A applies. No new syntax. Cost: it amends #7011 Q2's "wrap signatures stay plain `fn() -> R E!`" for this one parameter, so it is the owner's call.

Recommendation: B. In both options, #7011 Q2's lint on unguarded outer `^` mutation covers the mutation half.

### 4.4 The ladder: what each `Meta.*` rung charges, and to whom

**Claim attacked:** "a marker's power is the effect row of its compile-time methods".

1. **Note and Check have no operation today.** `Meta.jet:2-3` (in the header `:1-18`) says reading needs no Meta effect. `check:` takes no row (`MarkerDecl.check` is a span only), and a lint is `expand -[]>`. A rung that no operation performs cannot be denied meaningfully.

   **Rule (R6, R7):** a role effect is charged by the compiler **at each application** of a marker:
   - Note when the marker's fact is recorded;
   - Check when its `check:` rule or row-less-of-Generate `expand` runs;
   - Generate when its template adds items;
   - Wrap when its wrap is lowered into a body.

   Each is charged against the **declaring package** of the marker. Written rows keep describing what the method body itself does:
   - `expand -[Meta.Generate]>` keeps its row;
   - `wrap`'s row stays its run-time row;
   - `Meta.Wrap` is a compile-time charge, never part of a run-time row.

   `Meta.jet`'s header (`:1-18`) must be reworded in the same cutover.
2. **One classification source.** The role set must be derived once from `MarkerDecl` and stored on `TAppliedRule` (R6). It is read by sema charging, `jet expand --marker`, `EXTENSION_POINTS` (`Compiler.jet:40-51`) and the docs. The derivation:
   - no body / `check` / `wrap` ⇒ Note;
   - `check:`, or `expand -[]>` ⇒ Check;
   - `expand` with no row or `-[Meta.Generate]>` ⇒ Generate (keeping `UserTemplates.jet:855-863`'s default);
   - `wrap:` ⇒ Wrap.

   A marker may hold several roles and is charged for each one it uses. There is no `MarkerRole` enum (Q3).
3. **Laundering.**
   - Through a group: root depends on `a`, and `a` re-exports a group whose members are declared in `b`. Charging the group's package would let `a` launder `b`'s denied markers.
   - Through `apply`: applying a wrap marker counts as an application in the caller's code.

   **Rule:** each member and each `apply` operand is charged to the package that declares that marker. Deny wins (`authority_answer`).
4. **Default budget.** If role rungs were ordinary grantable effects, every package with a written `authority.allow` ceiling (`Pipeline.jet:10338-10346`) would hit E1220 the moment its dependencies' markers start being charged.

   D-META-LADDER1 says Meta effects are "allowed unless denied". **Rule (R8):** `Meta.Note`, `Meta.Check`, `Meta.Generate` and `Meta.Wrap` are **deny-only**, so allow ceilings never need to name them.
   - `Meta.Rewrite` (item 5), `Meta.Code.Raw`, `Meta.Code.Types` and `Meta.Host` stay expert.
   - `authority_is_deny_only` (`Authority.jet:40-43`) reads deny-only-ness from one place, not a second name list.
   - `git grep` finds no `allow: [... Meta.Generate ...]` or `Meta.Include` allow entry in any `.jet`/`.case`/`.md` at `10ac39395cf`, so this breaks no written manifest.
5. **The rewrite rung's name is settled by precedence, not by ballot.**
   - #7004's log rules Q1=A ("`Meta.Code.Rewrite` stays on build: fn hooks only") first, then Q3=B and the refined Q3, which both list `Meta.Rewrite` among `Meta.Note/Check/Generate/Wrap/Rewrite`. The newer ruling wins on the name. Q1's placement (rewrite only from `build: fn` hooks) stands, because Q3 does not move it.
   - Keeping both names would be two names for one right (I8), so this is binding cutover (S3, R22). `Meta.Rewrite` becomes an expert case of `Meta` with the `.Replaces` access `Meta.Code` has today (`Meta.jet:31`). The `MetaCode.Rewrite` leaf (`Meta.jet:44`, named at `:6,38-39`) is deleted, and `Meta.Code` keeps `Raw` and `Types`.
   - Every `Meta.Code.Rewrite` is migrated: 96 lines in 57 files (`git grep -n -F 'Meta.Code.Rewrite' 10ac39395cf -- . ':!Docs/Audits' ':!Docs/Research' ':!Tools/Tower/.tower'`), listed in S3. They include `Calls/Build.jet:730`, `UserTemplates.jet:666`, E0777's registry text and `metaprogramming.md:1190-1249`.
6. **`Meta.Include` has no operation** (§3.2 R-j). A ladder that documents every Meta effect must either give it its operation or remove it. Removing a public effect name is an owner call. → **Ballot B3.**

### 4.5 Per-dependency `{ allow, deny }`: two parsers, one fact

**Attack:**
- `authority.grants` is parsed twice, by `ManifestAuthority.jet:356-389` and `Blocks/Authority.jet:322-333`, and both accept only lists.
- The lock writes `grant.rights` as a list (`Lock/Write.jet:314`).
- every reader listed in §3.3 takes `.rights`.

Teaching only one parser the record shape gives `jet check` and `jetpack` different answers for one manifest.

**Rule (R11):**
- **One parser** for the grant line, shared by both sides. The other is deleted. This is a binding cutover item.
- `PackageGrant` becomes `{package, allow: [String]?, deny: [String]}`.
- The list shorthand `[E]` means `{allow: [E]}`, which is today's meaning: the line is the dependency's ceiling unless it is expert-only (`EffectBudget.jet:525-526`).
- `{deny: [...]}` alone means "the root budget, minus `deny`".
- Expert lending reads `allow` only (`Pipeline.jet:7847`).
- Deny wins over allow, over expert lending, and over `Meta.Host` comptime lending (`Pipeline.jet:7854-7878`).
- The lock schema (`Lock/Schema.jet:93-95`) carries both lists.
- `GateProjection.jet:96` prints the real denials.
- E1220's text and fix (`Diagnostics.jet:15757-15784`) are reworded to name the deny list (R12, I4: registry text in step).

### 4.6 `ExpandItems` is a generate role without the effect (pairwise gate with #7077 S2)

`ExpandItems.expand_items` returns item source text that registration expands (`Registration/ExpandItems.jet:1-10`), under a declared `-[]>` row (`Prelude.jet:781`). So a dependency can add items to the root's program through an `ExpandItems` binding while the root denies `Meta.Generate` for it. Two generate mechanisms with different authority laws fail the I8 pairwise gate.

**Rule (R9):**
- `expand_items`'s row becomes `-[Meta.Generate]>`.
- Each expansion is charged to the declaring package of the implementing type (`SemaExpandItemsProvider.package_identity`).
- Its output is a source-lens producer.
- `expand_data` stays `-[]>`, since it binds data and adds no items.

### 4.7 `jet expand`: surface, default, determinism

1. **Top level.** Q4 names `jet expand FILE`, which today exists only as `jet inspect expand` (`CLICommands.jet:201`). Set `also_canonical_top_level: true`, as `audit`/`bind` do (R13).
2. **Bare default.** Bare `jet expand FILE` → `--lens source` replaces the all-lens view (`Inspect.jet:1990-2013`). That view either needs a spelling or is dropped. → **Ballot B2.**
3. **Flags.**
   - `--lens` is already the registered spelling for `jet prove` lenses (`CLICommands.jet:1267`, `Prove.jet:212`), so it becomes canonical for expand.
   - `--facts` is the owner-sanctioned alias (Q4, the owner's explicit instruction over the greenfield no-alias default), kept as one registry row resolving to `--lens`.
   - `--marker <Name>` is a new flag row.
   - Unknown flags must be refused. Today `Expand.jet:482` `else -> {}` drops them.
4. **One lens list.** Usage (`:201`), `--facts` help (`:1270`) and the E2104/E2941 fix texts each list lenses by hand, and the two registry texts are missing `origin`/`reflect`. `Inspect.jet:1974-1988` dispatches on the lens names once more. Derive every list from `JET_CLI_EXPAND_LENSES` (R13).
5. **One producer.**
   - The `derive` and `templates` lenses already render part of what `source` renders. They must project from the same expansion record, or fold into `source --marker`, so that two renderers cannot drift (R13).
   - The `Expand.jet:1-2` contract ("no lens performs another analysis") binds `source`: it renders recorded expansions and never re-expands.
6. **Determinism (R14).**
   - Output goes through the JetFormatter.
   - Provenance comments name marker, declaring package and application site.
   - Output is byte-identical across runs and across O0/O1/O2. The test runs twice and compares hashes.

### 4.8 `jet debug` and dual-source coordinates

**Claim attacked:** "`jet debug` can step through that text" (c4).

1. **Four consumers, one fact.** File/line pairs feed:
   - `.debug_line`, `.debug_jetline` (fault reports, `jet crash`) and `.debug_jetsource` (`Dwarf.jet:32-51`);
   - the web source map (`BuildWeb.jet:169`);
   - diagnostics (`SemaSourceSegment`).

   If only DWARF learns about the companion file, `jet crash` and web traces disagree with `jet debug`. **R15:** one coordinate record per generated node (companion path, line), read by all four.
2. **Two directories for compiler-made code.** `.jet/generated/` already holds build-hook modules and `rewrite_body` output as real sources with real lines (`Session.jet:800,845,947`). Q5 ratified `.jet/expanded/<path>.expanded.jet` for per-file companions.

   **Rule (R14):**
   - `.jet/generated/` modules stay where they are and are *referenced*, not copied, by the companion.
   - `.jet/expanded/` holds only in-file expansions.
   - Its path is one constant beside the `BUILD_SESSION_*_DIR` rows (`Declarations.jet:104-110`), registered with the generated-path owner check (`Graph.jet:217`).
3. **Lookup works unchanged.** `Native.jet:1148-1197` resolves a relative path from the working directory and verifies sha256 against `.debug_jetsource`. A companion written by the same renderer as `jet expand --lens source` and hashed into `.debug_jetsource` is found with no debugger special case. A stale companion is reported as "has changed since this build" (`:1190`).
4. **Wrapped bodies.**
   - The wrapper call and thunk entry map to the companion line that shows `// wrapped by #Retry (…)`.
   - The body's own statements keep their original lines.
   - A step from the wrapper line lands on the first original body line. This needs a case on native O0, O1 and O2 (R15).
   - Web: the source map carries the same pairs. Stepping on web is not claimed, because `jet debug` is native.

### 4.9 `apply` as a special form (I7)

`apply` is recognised by name when unshadowed (`CallablePolicies.jet:249`). Users define their own `apply` freely: `spec.md:3970`, `Compiler/JetSema/Tests/FnLambdaFixtures.jet:15-49`, `Examples/Data/JSON/JSONPatch.jet:23` (declaration) and `:47-57` (calls).

Q2 keeps it, and library code cannot replace it because Jet has no variadic generics to forward an arbitrary arity. That justifies a compiler form under I8 (1-in/1-out: it replaces bare `apply(f)` and call-site policy wrapping).

**Rule (R17):**
- `apply(Name(args), …, f)` is registered in `Data/Syntax/Spellings.jet` with its shadowing rule (a user `apply` wins).
- Its leading arguments bind through the **same** binder as `#Name(args)` (`Sema/MarkerRules.jet:602`, `sema_marker_rules_marker_signature_bindings`).
- Only markers holding the Wrap role are accepted. The E0104/E0355 texts are replaced by one registered diagnostic.

### 4.10 Comptime and web (I9)

- A wrapped function evaluated by `#run` runs its wraps, because lowering is in the body and the body is the one implementation.
- A wrap whose row is not admissible at compile time is refused by the ordinary comptime effect rules, with no wrap-specific rule.
- **R16:** the executable example runs on O0 (`jet run`), O1, O2 (`jet build`), comptime (a `#run` call of a wrapped function) and web.

### 4.11 Pairwise orthogonality with #7011

- **Expression markers (#7011 Q3).** `#Retry(3) fetch()` is a wrap at `Site.Expression`. The thunk is the expression. No new law is needed (R2).
- **`#Deadline` (#7011 Q5).** Today it is a compiler hook with `jumps: .Transparent` (`Markers.jet:647-655`), written on 118 lines in 81 `.jet` files, comments included (`git grep -c -E '#Deadline\b' 10ac39395cf -- '*.jet'`). As a wrap marker it becomes `Sealed` (#7011 Q2), so any `return`/`break`/`skip` inside a `#Deadline` block must be found and rewritten in the same batch. This is a row on #7011 (§8.2).
- **`#Retry` and `#Transact`** stay orthogonal (#7011 Q2). A wrap does not know about transactions; `#Transact` remains its own marker.

### 4.12 c5 cannot hold without restructuring the example

The golden (`CallablePolicies.out`) has these lines:
- `audit:users.load:ok`
- `audit:users.load:ok`
- `audit:outer:audit:inner:ok`
- `ok`
- `user:6`
- `user:7`
- `user:8`
- `7`
- `users.load:ok`

Under Q2=A:
- line 1 would stack to `audit:users.load:audit:users.load:ok`;
- line 3 would gain the declared audit;
- line 4's `apply(audited_load)` is deleted;
- `trace`/`retry` were no-ops, so lines 5-7 never showed wrapping.

The golden can stay byte-identical only if the source is restructured (R18):
- an unmarked `load_ok` is the operand of `apply` and the "ok" line;
- `#Audit("users.load")` marks a function that calls it;
- the trace/retry no-ops are deleted (they had no output).

The header comment "replacements" becomes "stacking", and the file moves to `Examples/Basics/Functions/WrapMarkers.{jet,out}`, because the name "callable policies" describes the deleted mechanism and the §6.3 `callable_?polic` census would otherwise hit it. This satisfies c5's text. It is a migration, not a semantics change of the golden.

---

## 5. Binding cutover list

Each item must be gone or migrated before #7004 closes. Census commands are in §6.

### S1 — `wrap` role (build)

- **Parser:** `Parser/Declarations/Markers.jet:109-155` accepts `wrap: fn<…>(self, call: fn() -> R F!) -> R F! { … }`, and the error text lists `wrap: fn`. Formatter support goes in the same file family (`Formatter/Items.jet`).
- **AST:** `MarkerDecl` (`AST/Items.jet:314-339`) gains the wrap member. Codec (`SyntaxCodec.jet`), `AST/Remap.jet`, `AST/Views.jet` and `Tools/Agent/ASTCopyHelpers.jet` copy it.
- **Sema:** role derivation (R6) on `TAppliedRule` (`AppliedRules.jet:34-46`, `MarkerRules.jet:447`); body lowering; R1–R4 checks; `apply` re-implemented on the marker binder (R17).
- **IR:** none new. The wrapped body is ordinary IR.
- **Core:** `EXTENSION_POINTS` (`Core/Compiler/Compiler.jet:40-51`) gains the Wrap and Check rows, and `ExpandItems` gets its row. Golden `Tests/Cases/Effects/meta_marker_rows.case` updated.

### S2 — `policy` declaration and call-site wrapping (delete)

- `KW_POLICY`, `KW_WRAP` rows:
  - `Compiler/JetFoundation/Data/Syntax/CoreSurface.jet:452-457` (with its ratification-history comment, which I7 forbids anyway);
  - `Jetpack/Foundation/Source/SyntaxRegistry.jet:71-75,1268-1269`;
  - `Data/Syntax/Highlights.jet:137,141`;
  - `Data/Syntax/PackageFiles.jet:427-428`;
  - `Compiler/JetCLI/Source/CLI/SyntaxDictionaryData.jet:65-66`.
- Parser: `Parser/Items.jet:209-246` (`ParsedUserPolicy`, `parser_user_policy_ahead`, `parser_parse_user_policy`), the callable-chain branch `:2369-2375` and `callable_policy_seen` (`:2287`); `Parser/Entry.jet:33,38,1346-1358,1921-1923`; `Parser/Declarations/Policies.jet` callable-chain parse (`:1-4` comment, `:48-51` lookahead, `:134-145` `parser_callable_policy_marker`); parser tests `JetParser/Tests/Entry.jet:340,391` (with the duplicate-chain E0355 assertion at `:396`).
- Formatter: `Formatter/Items.jet:68,905` (`jfmt_fmt_user_policy_decl`), `Formatter/Formatter.jet:3315-3324`, `Formatter/Structure.jet:107`.
- AST and plumbing: every W2 site in §3.1.
- Type-level chain: every W12 site in §3.1 (`CallablePolicy`, `CallablePolicyChain`, `callable_policy_display`, `FunctionCallMetadata.policies`, the `TypeNodes.jet` interning, `sema_callable_policies` and its text helpers, the `ComputeModels.jet:589` metadata copy, every empty-chain literal and import, `CallArgFlags.callable_policy` and the 82 `PreludeRows.jet` literals, the codec rows, SemIndex `callable_policies` and its `policies=[…]` print (`SemIndex/Build.jet:546-548`), the CLI `callable.policies` readers (`SemIndexJSON.jet:45,164-165`, `Expand.jet:15,419,432`), `ToolFacts.jet:25-29`).
- Sema `CallablePolicies.jet`:
  - delete `:8-274` entirely (`SemaPackagePolicies`, `sema_policy_builtin`, `…_wrapper_name`, `…_wrapper_function`, `…_calls`, `SemaPolicyUses`, `…_note_use`, `…_materialize`, `…_wrappers`, `…_declarations_checked`, `…_package_declarations`, `…_wrap`, `…_registered_calls`, `…_local_calls`, `…_direct_value`, `…_try_apply`);
  - **move, do not delete,** `:282-333` (`sema_policy_has_unsupported_applications`, `…_unsupported_applications`, `…_statement_form`), which is general applied-rule routing, into `MarkerRules.jet`, renamed out of the `sema_policy_` prefix so the census in §6.3 can reach 0.
- Callers: `Calls/Direct.jet:2413,2591`; `CheckProgram.jet:44-49`; `Registration/Items.jet:4311,4405,4837,4934-4935,5018-5019,6174-6184`; the `__jet_policy_` checks `FunctionCheck.jet:854` and `Registration/Items.jet:5371-5374`; `MarkerModules.jet:959,989` (callers of the moved functions, re-pointed) and its comment at `:954`; `ModuleChecks.jet:984`.
- Fn-value carrier: every W7 site, plus `TFnValueKind.Policy` and `BodyFnValueKind.Policy` themselves.
- IR: `BuildRoutes.jet:2294-2350` and `ir_policy_arg` `:2355`; the `BuildExpr.jet:5131` comment.
- Hot list: `Compiler/JetCLI/hot-text.list:402,1058,1526-1527,1622-1626,1684,3296,7762,8873-8874` deleted; `:2028` renamed with the function that moves to `MarkerRules.jet`.
- Copy-ratchet ledgers: `Tests/Guards/copy_ratchet/ceilings.tsv:778` and `implicit.tsv:468` (rows for the deleted `CallablePolicies.jet`).
- Tests:
  - `Tests/Cases/UserPolicies/` (2 fixtures, 2 cases);
  - `Tests/UI/user_policy_bad_args.{jet,stderr}` and `user_policy_valid.{jet,stderr}`;
  - `Tests/UI/callable_policy_invalid.{jet,stderr}`: it runs `apply(nope(1), load)`, and its stderr is `Jet.InvalidScopedPolicy` "Unknown callable policy setting `nope`" with the fix "Declare `policy nope(...) { wrap(call) { … } }`";
  - `Compiler/JetTestKit/Tests/CasesPolicies.jet`;
  - `Compiler/JetSema/Tests/BurnDownFixtures.fixture/BurnDownFixtures.jet:64-77` (`bd_policy`) and its call at `:80`;
  - `Compiler/JetFoundation/Tests/Registry/ToolFacts.jet:25-29` (W12);
  - `Tests/Cases/CLIPartsExpand/expand_callable_signature_uses_one_checked_fact_document.case:4,13`, which names `Examples/Basics/Functions/CallablePolicies.jet` and follows the example's move (R18), and its `:9,18` assertions of `policies=[trace(…)]` and `"policies":[…]`, which are deleted with the W12 chain.

  Each of these is rewritten to the wrap form or deleted. None is kept to test the removed form.

  Not affected: `Compiler/JetParser/Tests/Formatter/LiteralsAndIdempotency.jet:148` calls the `apply` its own source declares (`:122`). So do the 15 other single-argument free-function `apply(x)` lines in 11 files: `Compiler/JetSema/Tests/Fixtures/GlobalStateSoundnessRefusals.fixture/SoundnessRefusals.jet:25,28,40`; `Examples/Basics/Functions/NamedArgs.jet:103`; `Tests/Cases/CLIPartsCommands/Fixtures/FixedSize/higher_order_isolation.jet:13` and `higher_order_valid.jet:8`; `Tests/Run/FailureFoundation/FnValueCarriers.jet:96` (two calls); `Tests/Run/LanguageFeatures/NamedArgs.jet:27`; `Tests/UI/Effects/module_state_fn_value_and_non_sendable_refusals.jet:25,31,49`; `Tests/UI/Effects/named_callback_flows_through_to_caller.jet:7`; `Tests/UI/dead_key_take_collapse.jet:26`; `Tests/UI/fn_type_zone_call.jet:5`; `Tests/UI/fn_type_zone_misplaced.jet:4`. The remaining `apply(x)` matches of `git grep -n -E '\bapply\([a-z_]+\)' 10ac39395cf -- '*.jet'` are method calls (`.apply(x)`), `CallablePolicies.jet:253` itself, and the `BurnDownFixtures.jet:65` string. Only `Examples/Basics/Functions/CallablePolicies.jet:18,20` use the special form's bare `apply(f)`.
- Ledgers: `Tests/Guards/core_surface_ledger.jet:12-13,31-33`; `Tools/Agent/CoreSurfaceLedger.jet:145-146,758,2879,4477`.
- Editor grammars (`policy` and `wrap` keyword entries):
  - `Tools/Editors/TreeSitter/grammar.js:18,276`, regenerating `src/grammar.json`;
  - `Tools/Editors/Vscode/Syntaxes/jet.tmLanguage.json:268`;
  - `Tools/Editors/jet.tmGrammar:268`;
  - `Tools/Editors/Zed/languages/jet/highlights.scm:54`, rebuilding `Zed/grammars/jet.wasm`.
- Docs: `Docs/Spec/Reference/syntax-surface.jet:125-137` (its comment at `:125` carries decision IDs, which I7 forbids in source, and goes with the block); `Examples/Basics/README.md:56`.

### S3 — Ladder and authority

- `Core/Compiler/Meta.jet`: add the rungs `Note`, `Check`, `Wrap` and `Rewrite` to `Meta` (`:20-36`), delete `MetaCode.Rewrite` (`:44`), and reword the header (`:1-18`) and the `MetaCode` comment (`:38-39`). B3 decides `Include`.
- Rename cutover (R22): every `Meta.Code.Rewrite`, 96 lines in 57 files.
  - Compiler: `Sema/Registration/UserTemplates.jet:666` (`META_REWRITE`); `Sema/Calls/Build.jet:730`; `JetDriver/Source/BuildSession/Session.jet:127,949`; `Data/Syntax/Spellings.jet:58`; E0777's `what` text (`Prelude/Diagnostics.jet:9332`); tests `JetFoundation/Tests/Registry/EffectAccess.jet:62` and `JetCLI/Tests/InspectBuild.jet:169,176`.
  - Core: `Core/Compiler/Meta.jet:6,39`.
  - Docs and examples: `metaprogramming.md:1190,1191,1193,1222,1249`; `packages-and-builds.md:370,373`; `Examples/Tooling/Performance/InstrumentEveryFunction/package.jet:7`.
  - Tests: 49 lines in 30 files under `Tests/Cases/BuildEntry/`; 28 lines in 16 `Tests/UI/` snapshots.
  - `MetaCode` rows that count its leaves: `Tests/Guards/closed_lists/kernel.tsv:203` ("the three expert ways … replacing a body") is reworded.
- Deny-only from one source (`Authority.jet:36-43`).
- Charging at application (R7): `UserTemplates.jet:855-944`, the check-rule runner, wrap lowering, note recording, `ExpandItems` (`Registration/ExpandItems.jet`, `Prelude.jet:781`).
- Grants: collapse the two parsers (`ManifestAuthority.jet:356-389`, `Blocks/Authority.jet:322-333`) to one; `PackageGrant` (`Blocks/Authority.jet:38`); lock (`Lock/Write.jet:312-316`, `Lock/Parse.jet:290`, `Lock/Schema.jet:93-95`); every reader in §3.3.
- E1220 reword (`Diagnostics.jet:15757-15784`). New snapshots per role (§7).
- `metaprogramming.md`: the ladder section (c3), plus `:1152-1154` and `:1180-1199`.

### S4 — `jet expand` source lens

- `CLICommands.jet:201` (top-level and usage), `:1267` (`--lens` help covers expand), `:1270` (`--facts` becomes an alias row); a new `--marker` row.
- `Expand.jet:33-44` (add `source`), `:465-497` (parse; refuse unknown flags; lens lists derived).
- `Inspect.jet:1973-2013` (per B2); `InspectB.jet:46,827-829`; `Registry.jet:281`; `Front.jet:468`.
- Docs: `Docs/Spec/Reference/interactive-tools.md:102-161`; `spec.md:641,1316,6546,6794`; `metaprogramming.md:847`.
- Tests: `Compiler/JetCLI/Tests/EmitAsm.jet:34-58`, `InspectParse.jet:31`.

### S5 — Dual-source debug

- Renderer output written to `.jet/expanded/` (constant in `BuildSession/Declarations.jet`, owner check in `Graph.jet:217`).
- Coordinate record consumed by `Dwarf.jet` (`.debug_line`, `.debug_jetsource`), `Image/Jetline.jet`, `BuildWeb.jet` source map, and `SemaSourceSegment`.
- `JetDebug/Source/Native.jet`, `NativeListing.jet`, `NativeFacts.jet`: no special case expected. The case proves it (R15).

### S6 — Examples, spec, reference

- `Examples/Basics/Functions/CallablePolicies.{jet,out}`, restructured and moved to `WrapMarkers.{jet,out}` (R18), with `Examples/Basics/README.md:56` and the CLIPartsExpand case following.
- A new wrap example with golden output showing stacking, `apply`, a block wrap and an expression wrap (c6, R16).
- `spec.md` has **no** callable-policy section at `10ac39395cf` (`git grep` finds none), so c6 adds the wrap contract to `spec.md` and the reference pages.

---

## 6. Sweeps and census (run on the batch compiler)

1. `jet check --keep-going` over every Jet package in the repo (targeted close gate b).
2. `jet test Compiler --profile guards` (gate c).
3. Zero-hit census. Every command below adds `-- . ':!Docs/Audits' ':!Docs/Research' ':!Tools/Tower/.tower'` and must print nothing. Tower's own store (`Tools/Tower/.tower/tower.json`, `history.json`) records card text that contains `wrap(call)`, `#Policy(retry(` and `Meta.Code.Rewrite`, is never hand-edited, and is therefore excluded.
   - `git grep -n -E '^\s*(pub )?policy [a-z_]+\('`
   - `git grep -n 'wrap(call)'`
   - `git grep -n -E 'UserPolicyDecl|user_policy|ir_policy_arg|__jet_policy_'`
   - `git grep -n -E 'SemaPackagePolicies|SemaPolicyUses|sema_policy_(builtin|wrapper_name|wrapper_function|calls|note_use|materialize|wrappers|declarations_checked|package_declarations|wrap|registered_calls|local_calls|direct_value|try_apply|has_unsupported_applications|unsupported_applications|statement_form)\b'`. A bare `sema_policy_` pattern cannot reach 0: it also matches unrelated live code such as `Calls/DBPolicySQL.jet` (200 lines).
   - `git grep -n -E '(TFnValueKind|BodyFnValueKind)\.Policy|Policy\(fn_type'`
   - `git grep -n -E '\.Policy\(([a-z0-9_]+, ){5}[a-z0-9_]+\)'`: every six-field fn-value `.Policy` arm, wildcards included. At `10ac39395cf` it matches exactly the 13 arms in W7/W8 (`BodyCodec.jet:7045`, `Body.jet:1427`, `BodyRemap.jet:213`, `BuildRoutes.jet:2294`, `BodyFlatten.jet:909,1495`, `Checks.jet:7785,10372`, `Lambdas.jet:2428`, `Footprint.jet:1405`, `Assignments.jet:541,732`, `Tree.jet:1139`) plus `BurnDownFixtures.jet:72`. The one-field statement arms `.Policy -> {` belong to scoped `#Policy`, which stays, and are deliberately not matched.
   - `git grep -n -i -E 'callable_?polic'` (W12, the `callable_policy_invalid` snapshot, the copy-ratchet rows, the CLIPartsExpand case and `Examples/Basics/README.md:56` once the example follows R18)
   - `git grep -n -E 'callable\.policies|metadata\.policies|semindex_policy_display|\bpolicies='` (W12: `SemIndex/Build.jet:450,546-548`, `SemIndexJSON.jet:45,164`, `Expand.jet:15,419,432`, `ComputeModels.jet:589`, `TypeNodes.jet:321,324-325,503,506-507`, the CLIPartsExpand case `:9`)
   - `git grep -n -E '\\?"policies\\?"'` (the `"policies"` JSON key: `SemIndexJSON.jet:165` and the CLIPartsExpand case `:18`)
   - `git grep -n -E 'KW_POLICY|KW_WRAP'`
   - `git grep -n -E '#Policy\([a-z_]+\('`
   - `git grep -n -E 'Meta\.Code\.Rewrite|MetaCode\.Rewrite'` (R22)
4. `#Deadline` escaping-jump sweep (owned by #7011; §8.2): every `return`/`break`/`skip` inside a `#Deadline` block across the 81 files.
5. Manifest sweep: every `authority.grants` line in `*.jet`, `package.jet` and fixtures parses under the one parser, and the lock round-trips (`LockRoundTrip.jet`).
6. Determinism: run `jet expand --lens source` twice on each example that has derives, templates, `ExpandItems` and wraps, and require byte-identical hashes.

---

## 7. New and changed diagnostics (each needs registry text and a UI snapshot, I4)

| Rule | Code | Snapshot |
|---|---|---|
| A wrap marker lists a non-code site, `inherits`, `resolution`, `scopes`, or non-`Sealed` jumps (R2) | new | `Tests/UI/wrap_marker_bad_site.{jet,stderr}` |
| A wrap applied to a bodiless declaration (R2) | new | `wrap_marker_bodiless.{jet,stderr}` |
| A malformed `wrap:` signature, not `fn<R, F>(self, call: fn() -> R F!) -> R F!`-shaped (R3) | new | `wrap_marker_signature.{jet,stderr}` |
| A wrap's row is not covered by the target's written row | ordinary effect code, with a marker label | `wrap_marker_effect_outside_row.{jet,stderr}` |
| A wrap's failure does not fit the target's failure | ordinary return/failure code, with a marker label | `wrap_marker_failure_mismatch.{jet,stderr}` |
| A wrapped body consumes a value under a wrap whose `call` is not `#Once` (R4; under B4=A, any consuming body) | new | `wrap_marker_consumes_value.{jet,stderr}`, including a `#Retry #Audit` stack under B4=B |
| `apply` operand is not a wrap marker (R17) | new; replaces the E0104/E0355 texts for `apply` | `apply_needs_wrap_marker.{jet,stderr}` |
| A dependency's marker uses a role its grant line denies (R7) | E1220, reworded | one snapshot per rung: note, check, generate, wrap |
| `Meta.Rewrite` not granted (R22) | E0777, text reworded: its registry `what` (`Prelude/Diagnostics.jet:9332`) names `Meta.Code.Rewrite` | existing snapshots, migrated in S3 |
| `jet expand` unknown flag / unknown `--marker` | E2104 / E2941, texts derived from the lens table | CLI snapshots |

Removed: the parser errors "expected `wrap` in a policy declaration" and "a policy wrapper must receive `call`" (`Parser/Items.jet:228,234`), and the three E0355 uses for policy chains and unknown policy settings (`Parser/Items.jet:2371`, `CallablePolicies.jet:116,269`), with the `callable_policy_invalid` snapshot. E0355 (`InvalidScopedPolicy`, `Prelude/Diagnostics.jet:4348-4350`) **stays registered**: `git grep -n -F '"E0355"' 10ac39395cf -- Compiler ':!Compiler/Prelude' ':!*/Tests/*'` finds 16 lines in 8 files, and after S2 13 lines in 7 files remain, all scoped-policy and marker-rule refusals (`Driver/PolicyLoad.jet:29`; `Parser/Declarations/Policies.jet:197,200,207,214`; `Parser/Items.jet:1619,2384`; `Parser/Statements.jet:3250`; `Sema/MarkerModules.jet:1004`; `Sema/MarkerRules.jet:1661,1671,2155`; `Sema/UnsafeObligations.jet:943`). Its other snapshots stay.

---

## 8. Gaps turned into rows and ballots

### 8.1 Criterion rows to add to #7004

| Row | Text (proposed) |
|---|---|
| R1 | Wrappers compose outer-to-inner in written order for every spelling (`#A #B`, `#[A,B]`, groups, `apply(A,B,f)`, blocks, expressions). `apply` stacks and never replaces. A wrap runs on every entry: recursion, method values, `#Inline`, `#Memo` hits and `rewrite_body` output all run it. Proven by a golden. |
| R2 | A marker with `wrap:` may list only Function/Method/Block/Expression sites, sets no `inherits`/`resolution`/`scopes`, and is `Sealed`. Application to a bodiless declaration is refused. Registered diagnostics and UI snapshots. |
| R3 | The wrap's own effects and failures are checked against the target's written row and failure by the ordinary checks, with a marker label. Infallible targets instantiate the infallible failure. UI snapshots for both. The `values.wrappers` pass in `Effects/Checks.jet:7767-7792` is deleted. |
| R4 | A wrapped body that consumes a parameter or outer value is refused at the application site (registered code and snapshot), unless B4=B is ratified and every wrap around that body types `call` as `#Once fn() -> R F!`, whose single call E0121 proves at the wrap declaration. Parameters are bound once per entry, and every `call()` in that entry re-uses that binding. |
| R5 | A wrap is lowered once per target body, as a non-escaping thunk with no heap allocation, proven by a footprint/`jet perf` check on two different programs. Per-call synthesis in `BuildRoutes.jet:2294-2350` is gone. |
| R6 | One function derives a marker's role set from `MarkerDecl` and records it on `TAppliedRule`. Sema charging, `jet expand --marker`, `EXTENSION_POINTS` and the docs read only it. |
| R7 | Each role is charged at each application against the marker's declaring package (group members and `apply` operands included). Deny wins. A case proves a group re-export cannot launder a denied marker. |
| R8 | `Meta.Note/Check/Generate/Wrap` are deny-only, from one source (not the `authority_is_deny_only` name list). `Meta.Rewrite`, `Meta.Code.Raw`, `Meta.Code.Types` and `Meta.Host` stay expert. |
| R9 | `ExpandItems.expand_items` has row `-[Meta.Generate]>`, is charged to the implementing type's package, and its output appears in the source lens. |
| R10 | `Core/Compiler/Meta.jet`'s header and `EXTENSION_POINTS` describe the ladder. `meta_marker_rows.case` is updated on O0/O1/O2. |
| R11 | One parser for `authority.grants` serves the compiler and Jetpack. `{allow, deny}` semantics are as in §4.5. The lock schema carries both lists. Every reader in §3.3 is migrated. `GateProjection` prints real denials. |
| R12 | E1220's registry text and fix name the grant line's `deny` list. Snapshot updated. |
| R13 | `jet expand` is canonical at top level. `--lens` is canonical, with `--facts` as one alias row and `--marker <Name>` added. Unknown flags are refused. Every lens list (usage, help, E2104/E2941) is derived from `JET_CLI_EXPAND_LENSES`. The `derive`/`templates` lenses project from the same expansion record as `source`. |
| R14 | Source-lens output is formatter-rendered, provenance-labelled and byte-identical across runs and tiers. The `.jet/expanded/` path is one constant with the generated-path owner check. `.jet/generated/` modules are referenced, not copied. |
| R15 | One coordinate record per generated node feeds `.debug_line`, `.debug_jetline`, `.debug_jetsource`, the web source map and diagnostics. A `jet debug` case on native O0/O1/O2 breaks on a companion line and steps from a wrapper into the original body lines. |
| R16 | The wrap example's golden is identical on O0, O1, O2, comptime (`#run`) and web. |
| R17 | `apply(Name(args), …, f)` is registered in `Spellings.jet` with its shadowing rule. It binds arguments through the marker binder and accepts only Wrap-role markers. |
| R18 | `CallablePolicies` is restructured as in §4.12 so its `.out` is byte-identical, and moves to `Examples/Basics/Functions/WrapMarkers.{jet,out}` with its README entry and the CLIPartsExpand case. The trace/retry no-ops are deleted. |
| R19 | The S2 zero-hit census (§6.3) is clean, including the `CallablePolicy*` and six-field `.Policy(…)` patterns, with Tower's store excluded. `Tests/UI/callable_policy_invalid.{jet,stderr}` is deleted. The `:282-333` applied-rule routing has moved to `MarkerRules.jet` under non-`sema_policy_` names, not been deleted. |
| R20 | A `jet check --keep-going` repo sweep and `jet test Compiler --profile guards` pass on the batch compiler with zero new failures. |
| R21 | `spec.md` gains the wrap contract (c6). `metaprogramming.md` gains the ladder (c3). Editor grammars drop `policy`/`wrap` as keywords. |
| R22 | The rewrite rung is `Meta.Rewrite` (refined Q3, newer than Q1): an expert case of `Meta` with `.Replaces` access, still performable only from `build: fn` hooks (Q1). The `MetaCode.Rewrite` leaf is deleted. All 96 `Meta.Code.Rewrite` lines in 57 files (S3) are migrated, including E0777's text, `kernel.tsv:203` and the docs. The R22 census line in §6.3 is clean. |
| R23 | The `#Policy` callable chain's type-level copy is gone: `CallablePolicy`, `CallablePolicyChain`, `callable_policy_display`, `FunctionCallMetadata.policies` and its `ComputeModels.jet:589` copy, its `TypeNodes.jet` interning, `sema_callable_policies`, `CallArgFlags.callable_policy`, the codec rows, SemIndex `callable_policies` and its `policies=[…]` print (`SemIndex/Build.jet:546-548`), the CLI `callable.policies` readers (`SemIndexJSON.jet:45,164-165` with its `"policies"` JSON key, `Expand.jet:15,419,432`), the `ToolFacts.jet:25-29` test and the CLIPartsExpand case's `:9,18` `policies` assertions (W12). |

### 8.2 Rows for the owning card #7011

| Row | Text |
|---|---|
| D1 | `#Deadline` becomes a wrap marker. Its `MarkerHook.Deadline` row (`MarkerHooks.jet:98`), parser projection (`Parser/Statements.jet:3497`) and formatter row (`Formatter/Statements.jet:336`) are deleted. Every escaping `return`/`break`/`skip` across the 118 `#Deadline` lines in 81 `.jet` files is rewritten (now `Sealed`). |
| D2 | `Retry` and `Audit` ship as Core wrap markers. `Retry` bounds its failure by `Transient` (Q1). |
| D3 | `#Policy` keeps only compile-time settings. The `MarkerHook.Policy` projection loses its callable-chain branch. |

### 8.3 Ballots

| Ballot | Question | Options | Recommendation |
|---|---|---|---|
| **B2** | What happens to the all-lens view now that bare `jet expand` means `--lens source`? | **A.** A registered `all` lens. **B.** Drop it; each lens is named explicitly and `--json` lists names. | **A.** One table row, and no capability is lost. The bare `--json` view already names itself `"all"` (`Inspect.jet:2009`). |
| **B3** | `Meta.Include` has no operation. | **A.** Give it its operation (a file include at compile time) in this card. **B.** Delete it with its docs row (`spec.md:3586`) and the two UI comments. | **B.** No caller exists, and a ladder should not document an effect nothing performs. |
| **B4** | May a single-call wrap type its thunk `#Once`, so that bodies which consume a parameter stay wrappable? This amends #7011 Q2 ("wrap signatures stay plain `fn() -> R E!`") for the `call` parameter only. | **A.** Keep R4's blanket refusal. One rule, but `#Audit`/`#Auth` cannot mark a function that consumes its argument (forwarding a request, handing off a buffer), so users drop the marker or copy. **B.** A wrap may declare `call: #Once fn() -> R F!`. The shipped E0121/E0120 checks prove single-call at the wrap declaration. A consuming body is admitted only when every enclosing wrap is `#Once`-typed; under a plain-`fn` wrap such as `Retry`, including `#Retry #Audit f`, it is refused at the application site. No new syntax: `#Once` is a registered `.FunctionType` marker. | **B.** It reuses a shipped proof (E0121), adds one signature shape, and keeps Q2's "callers can never bypass `#Audit`/`#Auth`" usable on the handlers it was written for. |

B2 and B3 are unchanged from the earlier draft. That draft's B1 (the rewrite rung's name) is withdrawn: it contradicted the newer Q3, and precedence settles it (§4.4 item 5).

---

## 9. Pareto order of the build

Ranked by share of the risk and of the gap. Nothing is a tail item; each slice closes at least one criterion.

1. **S1 + S2 together:** body lowering and deletion of the call-site machinery. This fixes the arity defect (W3), the silent no-ops (W6), the bypass (W5) and per-call synthesis (W8). It closes c2 and c5. It is the largest surface: every W1–W9 and W12 site in §3.1. Only R4's final rule depends on B4; the rest of the slice does not wait.
2. **S3:** the ladder, the `Meta.Rewrite` rename and authority. It needs no ballot to start; B3 only decides whether `Meta.Include` gains an operation or is deleted. It closes c3, and R9 closes the `ExpandItems` hole. It touches two packages (compiler and Jetpack) plus the lock format.
3. **S4:** `jet expand`. It closes c4's first half. It depends on S1 for the wrap provenance and on S3 for `--marker` roles.
4. **S5:** dual-source debug. It closes c4's second half and depends on S4's renderer.
5. **S6:** example, spec and grammars. It closes c6.

**Out of scope, for their owning cards:** E0748 for `-[via f]>` (`spec.md:3966`) and the "removed `refs` lens" wording in `interactive-tools.md` are retired machinery under the greenfield rule. They belong to the open greenfield-cutover card, not #7004.
