# Design review: markers at every declared site, direct wrapping markers, and `Err.transient()`

- **Date:** 2026-12-03
- **Card:** #7011 criterion 1 (the design review before build). Related card #7004
  (the wrap role).
- **Grounding:** every file:line citation was re-verified at `dev`
  `10ac39395cf`, read with `git show <rev>:<path>`.
  - `dev` moved while this review was being written. It started at
    `400f3f17500`, which was in the middle of cherry-picking the `#Codable` move.
  - That pick landed as `49233403170`. `8b007a8d75c` then deleted `#Overflow`
    and made every policy rule tighten, and `10ac39395cf` folded `Describe`
    into the error Display/Debug.
  - Findings that the move changed are stated as of `10ac39395cf`.
  - `master` was at `36b8cd4e486`.
  - Revision 2 (same day) answers an adversarial critique of revision 1. Every citation it adds or changes was re-read in a checkout of `10ac39395cf`.
- **Inputs:**
  - Proposal `Docs/Proposals/2026-11-24-greenfield-language.md` P13.
  - Audit `Docs/Audits/2026-11-24-greenfield-language-review.md` C35.
  - The owner decisions logged on #7011 and #7004 on 2026-12-03.
- **Scope:** the six #7011 criteria.

## 1. Settled owner decisions this review builds on

| # | Decision | Binding consequence |
|---|---|---|
| Q1=A | A dedicated `Transient` trait (`transient: fn(self) -> Bool { false }`). | Core errors implement it conservatively and never return true on Canceled, ResourceLimit or Ambiguous. The value is captured into `Err` on lift (`?`/`!`) and preserved across `?("note")`. A manual `Err` with `.cause` defaults fail-closed to `false` **unless explicitly marked**, and the cause chain is never walked. The ruling does not say how a manual `Err` is marked; that public-API choice goes to Ballot B5 (§6.2). |
| Q2=A | Wrapped blocks yield a value like closures. | They refuse an escaping `return`/`break`/`skip`. #7004 wrap signatures stay plain `fn() -> R E!`. `#Retry` stays orthogonal to `#Transact` (`#Retry(3) { #Transact { … } }`). Multi-attempt wrappers lint unguarded outer `^` mutations. |
| Q3=A | Full `#M(args) expr` prefix syntax. Ruling text: "no-space arg attachment, unary-prefix over postfix precedence, stacking #[A, B] expr", plus `#M(args) { ... }` brace blocks for multi-expression scopes. | Arguments attach only with no space. `#[A, B] expr` stacks. Brace blocks are included. "Unary-prefix over postfix precedence" has two readings: (i) the marker is a unary prefix and postfix operators bind tighter, so `#M a.b()` marks `a.b()` (as `-a.b()` negates the call); (ii) the prefix binds tighter than postfix, so `#M a.b()` is `(#M a).b()`. Tower records no ballot text that settles it. §5.2 is written on reading (i), and Ballot B0 asks the owner to confirm the reading. |
| Q4=A | Delete the unused `Site.Text` and fold `Site.Operation` into `Site.Expression`. | The ruling's parenthetical says this leaves "19 genuinely implemented Site variants". Live `Site` minus those two has 20 variants, and four of the 20 have no application today. §4.1 traces the gap, and Ballot B0 puts the count to the owner. |
| Q5=B | `#Policy(...)` is strictly compile-time tightening (`jumps: .Transparent`, `resolution: .Tighten`, `inherits: true`). | Runtime wrappers are direct wrap markers; the ruling names `#Retry(...)`, `#Deadline(...)` and `#Audit(...)`, stacked as `#[Deadline(2s), Retry(3)] { … }`. `BodyFnValueKind.Policy` retires into #7004's single wrap mechanism, and criterion 4 gets reworded. §4.5 finds that `#Deadline` as a wrap breaks live code, so Ballot B2 asks the owner to **amend** Q5 for `#Deadline`. Until the owner rules, Q5's text stands. |
| #7004 Q1–Q5 | Wrap lives in `impl Marker {}`. | `#WrapMarker` lowers inside the target body. `apply(Name(args), f)` stays and bare `apply(f)` retires. The `Meta.*` effects are denied per dependency. `jet expand` defaults to `--lens source`. Debug coordinates are dual-source. The `policy … { wrap … }` form is removed in one cutover. |

## 2. Strongest existing solutions (primary sources)

| Peer | Mechanism | What Jet should take / avoid |
|---|---|---|
| Java annotations | `@Target(ElementType[])` is one closed enum the compiler checks. `ElementType` has TYPE, FIELD, METHOD, PARAMETER, CONSTRUCTOR, LOCAL_VARIABLE, ANNOTATION_TYPE, PACKAGE, TYPE_PARAMETER, TYPE_USE, MODULE and RECORD_COMPONENT. There is no expression or statement target. Source: <https://docs.oracle.com/en/java/javase/21/docs/api/java.base/java/lang/annotation/ElementType.html> | **Take:** one enum, checked once by the compiler, with every target implemented. **Avoid:** Java never shipped targets it could not apply. Jet's `Site` lists `Text` and `Operation`, which nothing implements (§4.1). |
| C# attributes | `AttributeUsage(AttributeTargets)` includes Assembly, Module, ReturnValue and GenericParameter, with no statements or expressions. Source: <https://learn.microsoft.com/dotnet/api/system.attributetargets> | Same lesson: the target list is the implementation's list. |
| Kotlin | Annotations have use-site targets (`@get:`, `@field:`, `@param:` …). Expression annotations exist and are **unary prefixes** in the grammar (`unaryPrefix: annotation \| label \| prefixUnaryOperator`). Sources: <https://kotlinlang.org/docs/annotations.html>, <https://kotlinlang.org/docs/reference/grammar.html> | **Take:** this is exactly Q3's precedence. Kotlin restricts `AnnotationTarget.EXPRESSION` to `SOURCE` retention; Jet's expression markers carry runtime meaning, so Jet's test burden is higher. |
| Rust | `#[attr]` on arbitrary expressions has been unstable since 2014 (`stmt_expr_attributes`, <https://github.com/rust-lang/rust/issues/15701>). The Reference allows outer attributes only before statements, array and tuple elements, call arguments and tail expressions, and **never before binary-operator or range operands**. Source: <https://doc.rust-lang.org/reference/expressions.html#expression-attributes> | **The strongest attack on Q3:** Rust refused `#[a] x + y` because readers disagree on what it marks. Jet settled on prefix-binding (Q3), so Jet must make the binding visible (§5.2). |
| Swift | Attributes apply to declarations and types only. Source: <https://docs.swift.org/swift-book/documentation/the-swift-programming-language/attributes/> | Shows that block and expression wrapping is not a common attribute feature. Jet's claim is new and needs its own proof. |
| Go | `errors.Is`/`errors.As` walk a wrap chain (<https://pkg.go.dev/errors#Is>). `net.Error.Temporary()` is **deprecated** because "Temporary errors are not well-defined" (<https://pkg.go.dev/net#Error>, <https://github.com/golang/go/issues/45729>). `Timeout()` survives. | **The strongest attack on Q1:** a vague "temporary" bit rotted in Go. Jet must define `transient` exactly (§6.1) and classify per variant with a table, not by taste. Q1's fail-closed, no-chain-walk rule avoids Go's chain-walk surprises. |
| Rust reqwest / std | `reqwest::Error::is_timeout`, `is_connect`, `is_request` and `status()` (<https://docs.rs/reqwest/latest/reqwest/struct.Error.html>). `std::io::ErrorKind::{TimedOut, Interrupted, WouldBlock}` (<https://doc.rust-lang.org/std/io/enum.ErrorKind.html>). | Classification is a set of narrow predicates. Retry crates compose the policy from them. HTTP statuses (429/503) are a **response** property that reqwest turns into an error only through `error_for_status()`. Jet has no such lift today (§6.3). |
| resilience4j Retry | `retryOnException(Predicate<Throwable>)`, `retryExceptions`/`ignoreExceptions`, `retryOnResult(Predicate)` and `IntervalFunction.ofExponentialBackoff`. Source: <https://resilience4j.readme.io/docs/retry> | **Take:** the retry decides with a predicate, and the default predicate is one classification. **Note:** the result predicate exists because statuses arrive as values. |
| Polly v8 | A pipeline runs its strategies in the order they are added: outermost first, total timeout → retry → per-attempt timeout. Source: <https://www.pollydocs.org/pipelines/> | **Take:** `#[A, B]` order must have a stated outer-to-inner meaning (§5.4). |
| Tower (Rust) `retry::Policy` | `retry(&mut self, req, result) -> Option<Future>` and `clone_request(&mut self, req) -> Option<Req>`. Returning `None` from `clone_request` means "cannot replay; do not retry". Source: <https://docs.rs/tower/latest/tower/retry/trait.Policy.html> | **The strongest attack on Q2:** a replay must be proven safe, not assumed. Jet already has the static analogue, E0780/E0778 (§5.5). The design must reuse it, not add a second one. |
| gRPC / AWS SDK | gRPC retries only configured status codes, with `UNAVAILABLE` the canonical transient code (<https://grpc.github.io/grpc/core/md_doc_statuscodes.html>). The AWS SDKs keep a fixed table of transient and throttling errors (<https://docs.aws.amazon.com/sdkref/latest/guide/feature-retry-behavior.html>). | **Take:** a closed, per-code table owned by the library, which is what §6 builds. |

## 3. Where every fact lives today

### 3.1 The site list: one fact, seven copies

1. `Core/Prelude/Prelude.jet:1027` `Site: enum`. It has 22 variants: Package, File, Module, Function, Method, Block, Statement, Expression, Type, Impl, Trait, Declaration, Constant, Field, Variant, Parameter, Test, Operation, Text, Arm, TypeUse, FunctionType. It also leaves an orphan comment at :1052.
2. `Compiler/JetFoundation/Source/AST/Items.jet:150` `RuleSite`. It is a hand mirror ("closed-list mirror ledger") and leaves an orphan comment at :175.
3. `Compiler/JetSema/Source/Sema/ScopeMembers.jet:125-127` `sema_scope_members_site_is_known`, a string OR-chain. The card cites `:83`, which is stale.
4. `Compiler/JetSema/Source/Sema/MarkerRules.jet:250-273` `MARKER_RULE_SITES`, which maps RuleSite to name.
5. `Compiler/JetCodec/Source/SyntaxCodec.jet:5086-5165` (`body_codec_put_rulesite`/`body_codec_get_rulesite`), a numeric codec whose `else` falls back to `RuleSite.Package` (:5164). That fallback silently decodes an unknown site.
6. `Compiler/JetFoundation/Source/AST/Names.jet:947-956`, the interned site-name strings.
7. `Compiler/JetParser/Tests/Parser/MarkerRegistryCoverage.jet:22-24` `mrc_site_is_source_renderable`, a third hand-kept subset (excluding Package, Operation and Text).

### 3.2 Inheritance and resolution: two tables for one rule

- **Marker rows.** `Compiler/Prelude/Markers.jet` sets `inherits`, `resolution` and `scopes` on **exactly one row**, `Policy` (lines 38-42: `inherits: true`, `resolution: .Tighten`, `scopes: [.Package, .Module, .Function, .Block]`).
- **Policy keys.** `Compiler/JetFoundation/Source/Policy/Policy.jet:150-172` `POLICY_RULES` carries a second per-key table of scope and combine rules:
  - `PolicyScope` mirrors `MarkerScope`.
  - `PolicyCombine` (:127-129) mirrors `MarkerResolution`. Only a count guard checks it (`POLICY_COMBINE_COUNT`, :135), not names.
  - Since `8b007a8d75c`, `PolicyCombine` has one case, `Tighten`, and a test asserts every row tightens (:182-186). The second table now repeats one constant per row.
  - `Runtime` is scoped to `POLICY_BODY_SCOPES` (:148).
  - `Unsafe`, `Impure` and `Nondeterministic` cover all scopes.
- **The rows disagree with the behaviour.**
  - The `Runtime` (Markers.jet:50-56), `Unsafe` (:59-65), `Impure` (:555-558) and `Nondeterministic` (:598-601) rows declare neither `inherits` nor `resolution`, so they read as site-bound and non-inheriting. Yet `POLICY_RULES` gives each of them a tightening, inherited reach.
  - `Deadline` (:651) says in a comment that "a nested deadline can only shorten; the earliest wins". That is `.Tighten`, but the row declares nothing.

Today the declaration does **not** decide reach for any marker except `#Policy`. That is a direct gap against criterion 3.

### 3.3 Body markers: one parser dispatch and 14 AST statement kinds

- **Parser.** `Compiler/JetParser/Source/Parser/Statements.jet:3240-3528` `parser_parse_marked_statement` reads the marker name and branches on it:
  - Persist (E0145).
  - Shield with parentheses (E0430).
  - Context with `=` (E0760).
  - Track/Meta/Local/Shared attach to a binding.
  - Allow gives a Statement site.
  - Unsafe without a reason (E3112).
  - Off/On build `Switched` (and two of them is E0344).
  - Each body marker builds its own statement kind (:3410-3520): Unsafe, Impure, Reactive, Shield, Defer/DeferClose, Off/On→Switched, FX→AuthorityScope, Policy, Runtime→Policy, Region, Transact, Context/Deadline/Frame→ContextBlock, Live, Nondeterministic→AssumeDet. Any other name becomes ScopeMember.
- **Duplicated statement constructors.** `Compiler/JetParser/Source/Parser/ExpressionForms/Loops.jet:384-528` holds a second copy of the `ast_add_stmt_*` constructors.
- **AST kinds.** `Compiler/JetFoundation/Source/AST/Nodes.jet:288-308`: Unsafe=15, Impure=16, Reactive=17, Shield=18, Region=20, Policy=21, TaskGroup=22, Layout=23, AuthorityScope=24, ContextBlock=28, Live=29, AssumeDet=30, Transact=31, Defer=35.
- **Sema walk.** `ScopeMembers.jet:528` `sema_scope_members_walk_children` switches over those kinds again. `SemaScopeMembersMarkerRegistry` keeps name lists only for Function and Block (`function_allowed_markers`, `block_allowed_markers`, :82-83, filled at :212-215 and :236-239).
- **Marker meanings.** `Compiler/JetFoundation/Source/Policy/MarkerHooks.jet` has 35 `MarkerHook` rows of per-marker meaning.
- **`#Task` is outside the one registry.** `#Task` is a marker (`Spellings.jet` `MARKER_TASK`) with its own expression path (`Compiler/JetParser/Source/Parser/Expressions.jet:1361-1364`) but **no row** in `Compiler/Prelude/Markers.jet`. That contradicts `Compiler/JetFoundation/Data/Syntax/Markers.jet`'s header, which says each marker is a struct of the one registry.

### 3.4 Expression position: three meanings share one path

`Expressions.jet:1368` sends `#Ident` to `parser_parse_marker_value` (:1488-1542), which does the following:

- It hardcodes `Meta` (:1501, E0349), `Off`/`On` (E0343) and `Todo` (:1516, it builds `.Todo`).
- It pushes the **only** `RuleSite.Expression` application in the compiler (:1527), but only for an unregistered name with **no** following expression.
- Otherwise it parses one operand and builds `.Tainted`, which is a **value tag**.
  - Sema then calls `sema_taint_validate_tag` (`Compiler/JetSema/Source/Sema/Expressions.jet:735-741`, `Taint.jet:1137`).
  - That reports **E0733 "there's no tag called `M`"** for any non-tag marker.
  - So a user marker declaring `sites: [.Expression]` cannot be applied to an expression at all.
- The operand rule is inconsistent:
  - A bare identifier takes postfix operators inside the marker (`#M a.b()` marks `a.b()`).
  - A parenthesised or literal operand does not (`#M (a).b()` marks `(a)`, and `.b()` then applies to the marked value).
- `parser_parse_marker_args` (`Declarations/Markers.jet:674`) does not check that `(` is adjacent to the name.

### 3.5 Callable policies: the copies Q5 retires

- **`Compiler/JetSema/Source/Sema/CallablePolicies.jet`:**
  - `sema_policy_builtin` hardcodes `cache|retry|trace|registration|route` and **skips** them. `#Policy(retry(3))` and `apply(retry(3), f)` build no wrapper, so they retry nothing.
  - Wrapper synthesis is `__jet_policy_{policy}_{target}`.
  - `sema_policy_wrap` builds `TFnValueKind.Policy`.
  - `sema_policy_unsupported_applications` and `sema_policy_statement_form` exist.
- **`BodyFnValueKind.Policy`** is defined at `Compiler/JetFoundation/Source/Facts/Body.jet:548` and used at:
  - `Body.jet:1427`
  - `Facts/BodyRemap.jet:213`
  - `Compiler/JetCodec/Source/BodyCodec.jet:7045-7076`
  - `Compiler/JetSema/Source/Sema/BodyFlatten.jet:909, 1495`
  - `Compiler/JetIR/Source/BuildRoutes.jet:2273-2278` (the `ir_fn_value` doc comment), `:2294-2343` (its `.Policy` arm) and `:2355-2357` (`ir_policy_arg`, used only by that arm)
  - `Compiler/JetSema/Source/Sema/Effects/Checks.jet:7785, 10372`
- **`TFnValueKind.Policy`**, the sema-side twin, is defined at `Compiler/JetSema/Source/Sema/Tree.jet:531`, built at `Compiler/JetSema/Source/Sema/CallablePolicies.jet:194` (the file's header comment at :2 names it), and matched at:
  - `Tree.jet:1139`
  - `Compiler/JetSema/Source/Sema/Footprint.jet:1405`
  - `Compiler/JetSema/Source/Sema/Expressions/Lambdas.jet:2428`
  - `Compiler/JetSema/Source/Sema/Statements/Assignments.jet:541, 732`
  - `Compiler/JetSema/Tests/BurnDownFixtures.fixture/BurnDownFixtures.jet:72`
- **The type-level carrier.** `CallablePolicy`, `callable_policy_display` and `CallablePolicyChain` are at `Compiler/JetFoundation/Source/Types/Types.jet:568-580`. The chain is built at three places: `Compiler/JetFoundation/Source/Types/TypeNodes.jet:673-677`, `Compiler/JetSema/Source/Sema/Declarations.jet:209-225` (`sema_callable_policies`), and `Compiler/JetSemIndex/Source/SemIndex/Build.jet:430-446` (`semindex_callable_policies`). `semindex_policy_display` (`Build.jet:449-452`) is a byte-identical duplicate of `callable_policy_display`.
  - Carrier sites: `FunctionCallMetadata.policies` (`Types.jet:590`), `CallArgFlags.callable_policy` (`Compiler/JetFoundation/Source/AST/Expressions.jet:118`), the codec routines at `Compiler/JetCodec/Source/BodyCodec.jet:6632-6661` and `Compiler/JetCodec/Source/SyntaxCodec.jet:5583-5592`, and the SemIndex field `policies: [CallablePolicy]` (`Compiler/JetSemIndex/Source/SemIndex/Types.jet:74`).
- **Parser.** `Compiler/JetParser/Source/Parser/Declarations/Policies.jet`:
  - `parser_policy_file_decl_ahead` (:43) decides that `#Policy(name(` is a "callable policy" **by token shape**.
  - `parser_policy_block_stmt` (:80), `parser_runtime_block_stmt` (:92) and `parser_callable_policy_marker` (:136) are the other entry points.
  - `Compiler/JetParser/Source/Parser/Items.jet:2365-2381`: the function-marker `.Policy` arm. Its callable-chain branch (:2369-2375) keeps `#Policy(retry(3))` as a marker and refuses a second chain with E0355 (:2371). Its scoped branch (:2376-2379) stays.
- **Users:**
  - `Examples/Basics/Functions/CallablePolicies.jet` (+`.out`)
  - `Docs/Spec/Reference/syntax-surface.jet:128-133`
  - `Tests/UI/user_policy_valid.jet`, `Tests/UI/user_policy_bad_args.jet`
  - `Tests/Cases/UserPolicies/*`
  - `Compiler/JetParser/Tests/Entry.jet:341,392`
  - `Compiler/JetSema/Tests/BurnDownFixtures.fixture/BurnDownFixtures.jet:65`
  - `Tests/UI/callable_policy_invalid.jet` (+`.stderr`)
  - `Compiler/JetFoundation/Tests/Registry/ToolFacts.jet:4, 14, 25-29` (`callable_policy_display` tests)
- **Counts at `10ac39395cf`:** `#Policy(` appears on 87 lines (90 matches) in 72 `.jet` files. `#Policy(retry(`/`apply(retry(` appears 5 times in 5 files, and `trace(` 2 times in 2 files.

### 3.6 Retry, transient and replay safety: the facts already present

- **`Core/HTTP/Client.jet:425` `retryable_error`.** This is a private classification of `HTTPError` in which only `.IO(_)` returns true; `Timeout` and `Connect` are false. Together with `retryable_method` (RFC 9110 safe/idempotent methods), it drives one invisible stale-connection retry (:398-413).
- **`Core/DB/DB.jet:4515-4529` `DBPool.acquire`.** This is a pool wait loop, not a retry of failures: it polls `pool_claim` for a free connection, sleeping 1ms between claims, until the deadline. Any failure returns at once (:4521).
- **E0780 `Jet.RetryReachesUnkeyedIrreversible`** (`Compiler/JetSema/Source/Sema/Effects/Checks.jet:11330-11390`, `Tests/UI/Effects/retry_reaches_unkeyed_irreversible_is_e0780.*`).
  - It is a **static replay-safety check** for `#App.Job(retries: N)`.
  - It walks the call graph for a non-`#Repeatable`, unkeyed, irreversible call, with E0778 as its `#Repeatable` sibling.
  - It is keyed on the per-function fact `rare.job_retry`. Blocks are not covered.
- **The `Err` ABI lives in at least five places:**
  1. `Compiler/Prelude/Errors.jet:51-95`
  2. `Compiler/JetIR/Source/BuildExpr.jet:5676` `IR_DEFAULT_ERR_ABI`
  3. `Compiler/JetSema/Source/Sema/PreludeRows.jet:1266-1298`
  4. `Compiler/JetRuntime/Source/ErrReport.jet:166-208`
  5. `Compiler/JetRuntime/Tests/err-report.c`
- **Duplicate conversion.** `impl DBError -> Err` exists twice: `Compiler/Prelude/Errors.jet:139` and `Core/DB/DB.jet:201`. The header of `Errors.jet` lets the module copy win.
- **`IOError` has no Core source.** It is compiler-owned rows (`Compiler/JetFoundation/Source/Registry/CoreEnumPayloadRows.jet:10-20`).
- **No `Transient` trait and no `transient` method exist anywhere** in `Core` or `Compiler/Prelude` at `400f3f17500`. A recheck of `Core/Prelude/Prelude.jet` at `10ac39395cf` finds no `Transient` declaration either.

## 4. Attacks on the claims

### 4.1 "Q4 leaves 19 genuinely implemented sites"

- **Arithmetic.** `Site` has 22 variants (`Core/Prelude/Prelude.jet:1027-1050`, `FunctionType` at :1049). Removing `Text` and `Operation` leaves **20**, not 19.
- **Where the owner's 19 comes from.** The card body cites `ScopeMembers.jet:83` and lists 21 sites: "Package, File, Module, Function, Method, Block, Statement, Expression, Type, Impl, Trait, Declaration, Constant, Field, Variant, Parameter, Test, Operation, Text, Arm and TypeUse". That list omits `FunctionType`, and 21 − 2 = 19, so the 19 most likely counts the card body's list, not the live enum. Revision 1's explanation ("20 minus `Expression`") is withdrawn, because nothing in the ruling or the card supports it.
- **What each of the 20 has today.** "Application" means a parser or sema site that creates a marker application for that site.

| Site | Application created at |
|---|---|
| Package | `Compiler/JetSema/Source/Sema/MarkerModules.jet:906` |
| File | `Compiler/JetParser/Source/Parser/Entry.jet:1931, 2286` |
| Module | `Compiler/JetSema/Source/Sema/MarkerRules.jet:1810, 1813` |
| Function | `MarkerRules.jet:1762` |
| Method | `MarkerRules.jet:1770`; `Compiler/JetParser/Source/Parser/Items.jet:3490` |
| Block | `Compiler/JetParser/Source/Parser/Statements.jet:3407` |
| Statement | `Statements.jet:3341, 3367, 3377` |
| Expression | only `Compiler/JetParser/Source/Parser/Expressions.jet:1527`, for an unregistered name with no operand (§3.4), so effectively unimplemented |
| Type | `MarkerRules.jet:1765, 1780, 1795` |
| Impl | `MarkerRules.jet:1773, 1788, 1798`; `Compiler/JetSema/Source/Sema/FailureLaw.jet:1009, 1030` |
| Trait | `MarkerRules.jet:1804` |
| Declaration | `Entry.jet:1960` |
| Field | `MarkerRules.jet:1767` |
| Variant | `MarkerRules.jet:1782` |
| Parameter | `Items.jet:1134` |
| Arm | `Statements.jet:1675, 1693, 1723` |
| Constant, Test, TypeUse, FunctionType | none |

- **The four with no application.** Their `RuleSite` names appear only in the name table (`MarkerRules.jet:250-273`) and the codec (`Compiler/JetCodec/Source/SyntaxCodec.jet:5154-5163`).
  - Rows in `Compiler/Prelude/Markers.jet` still declare them: `.Constant` by `Inline` (:162), `Meta` (:527), `Static` (:792) and `StepLimit` (:805); `.Test` by `Test` (:715); `.TypeUse` by `Input`, `PII`, `Secret` and `Credential` (:846, :854, :861, :869); `.FunctionType` by `Once` (:380).
  - Those markers take effect through hook rows (for example `Compiler/JetFoundation/Source/Policy/MarkerHooks.jet:88, 91, 99` for `Static`, `Once` and `StepLimit`), not through site legality.
  - So 15 sites are implemented, `Expression` is partly implemented, and four are declared but have no application.
- **No dead users.** `Text` has zero row users in compiler or Core rows. Its only user is `Docs/Spec/Reference/syntax-surface.jet:458`. `Operation` has exactly one user, `Unsafe` (`Markers.jet:64`), and no emitter, so `#Unsafe` on an operation can't be written today.
- **Verdict.** Deleting `Text` and `Operation` is not in doubt. The resulting count is 20 if `FunctionType` stays, and 19 only if `FunctionType` is also removed. That would be a deletion the ruling doesn't name, of a site `#Once` declares. A builder can't settle this, so Ballot B0 puts the count to the owner. C-1 takes its number from B0's answer, and C-4 requires an application for every site that remains.

### 4.2 Criterion 2: "parsed, checked and applied from the declaration alone; no per-marker special case"

**Attack 1 — sites that are declared but have no application.** `sema_marker_rules_item_applications` (`MarkerRules.jet:1759`) attaches nothing for 16 item kinds (:1818): TypeAlias, UnitFamily, Tag, EffectDecl, Const, Test, ExternRust, CModule, ErrorConv, Migration, ProtocolDecl, TemplateLoop, GenericModule, ModuleAlias, MarkerDecl and FactDecl.

- A user marker declaring `.Constant` or `.Test` gets no sema application from this path.
- Separately, `sema_marker_rules_validate_sites` (:2163) skips any application whose `site` is `None` (`site: application.site ?? skip`, :2168 and :2201).
- The criterion fails on both counts today.

**Attack 2 — sites that are declared but have no route.** `MarkerModules.jet:958-985` `sema_marker_module_check_unbuilt_rules` reports **E2104 "`#X` is not built yet"** for a builtin at a legal site with no route. Criterion 2 forbids that state, so this path and its use of E2104 must go. The registered meaning of E2104 is also "A command has missing, malformed, or conflicting input", which is an I4 reuse.

**Attack 3 — per-marker special cases in the attachment mechanics.**

- `attach_impl_markers` skips `#Target` on impls.
- `attach_without_cap` skips `#FX` on module, struct, enum and trait.
- `sema_marker_module_check_builtin_sites` (`MarkerModules.jet:987`) has `#FX`-specific E0355 text and skips `MARKER_ALLOW` (:997).
- The parser dispatch and the 14 AST kinds are per-marker (§3.3).

**Attack 4 — "no special case" contradicts per-marker meaning.** The 35 `MarkerHook` rows are the markers' **meanings**: `#Unsafe` changes checking and `#Transact` changes lowering. They are not attachment special cases. Read literally, the criterion would ask every marker meaning to become declarative, which is #7004's role system and well beyond this card.

- Narrowing the criterion's text myself is forbidden.
- It therefore goes to **Ballot B1**. The recommended reading covers:
  - attachment, site legality, scope reach, jump class and inheritance are derived from the row with no marker name in that code;
  - the meaning is dispatched through the hook or role named by the row.

**Attack 5 — the existing coverage guard proves too little.** `MarkerRegistryCoverage.jet`:

- breaks on the first reachable site per marker, not every site;
- checks only the parser rejection codes E0927/E0355, not sema application;
- excludes Package, Operation and Text by its own hand list;
- has known failures #6191 (Local/Shared) and #6192 (Commutative).

It cannot prove criterion 2, so a replacement guard is required (C-6).

**Attack 6 — I4 code reuse on the refusal path.**

- **E0355.** Its registered meaning is "Invalid scoped policy: unknown key, prohibited scope, conflict, or widening". Its uses that match that meaning are `Compiler/JetParser/Source/Parser/Declarations/Policies.jet:197-214`, `Compiler/JetDriver/Source/Driver/PolicyLoad.jet:29` and `Compiler/JetSema/Source/Sema/UnsafeObligations.jet:943`. It also carries:
  - marker site legality for every marker (`MarkerRules.jet:1661, 1671`), in-body marker placement (`Compiler/JetParser/Source/Parser/Items.jet:1619`, `Statements.jet:3250`), and the `#FX`-specific site text (`Compiler/JetSema/Source/Sema/MarkerModules.jet:1004`);
  - the `#Allow` cannot-suppress-`Jet.AllowReason` error (`MarkerRules.jet:2155`);
  - a second `#Meta` rule on one function (`Items.jet:2384`);
  - three callable-policy errors: an unknown callable policy setting (`Compiler/JetSema/Source/Sema/CallablePolicies.jet:116`), an invalid policy passed to `apply` (:269), and a second `#Policy` callable chain (`Items.jet:2371`). These three are deleted with their code under Q5 (cutover items 16 and 21), not split under C-5.
- **E0999.** Its registered meaning is "Rules stacked on separate `#[…]` lines instead of one list". It also covers group-with-fields (`Declarations/Markers.jet:447`), a group with fewer than two members (:651), a singleton bracket (:781, `Items.jet:737-741`), empty parentheses (`Items.jet:753`), and a repeated non-repeatable marker (`Modules.jet:320`, `Entry.jet:2312`, `MarkerRules.jet:2023`).

Criterion 2 says "refused with a registered diagnostic", so the refusal codes must mean one thing each (C-5).

### 4.3 Criterion 3: "declared scopes and inheritance decide reach, one rule for all markers"

- **Attack 1 — two rule tables.** `POLICY_RULES` and the marker rows disagree (§3.2). The single source must be the marker row. `PolicyScope` and `PolicyCombine` become views derived from `MarkerScope` and `MarkerResolution`, or are deleted. With every policy rule now `Tighten`, `PolicyCombine` carries no information beyond the `Policy` row's `resolution: .Tighten`. The `Runtime`, `Deadline`, `Unsafe`, `Impure` and `Nondeterministic` rows must declare the reach they actually have (C-7).
- **Attack 2 — no Statement site.**
  - The criterion's example adjusts a function policy "on a block and a statement". `#Policy` has no `.Statement` site (`Markers.jet:38`), and `MarkerScope` has no `Statement` either.
  - Recommendation: a Statement-site application is a block scope over exactly that statement. `#Policy` gains `.Statement` and `MarkerScope` gains no variant, so no new concept is added (C-8).
- **Attack 3 — Method maps to nothing.** `#Policy` lists `.Method` in its sites, but `scopes` has no Method. The Method→Function scope mapping is implicit. It must be one derived table, not code (C-8).
- **Attack 4 — a package marker can't declare reach.**
  - A package marker can't set `inherits`, `resolution`, `scopes` or `jumps` (E0936; `Docs/Spec/spec.md:343-345`).
  - That is consistent with Q5: `#Policy` tightening is Prelude-only, and package wrap markers stay site-bound.
  - But it means a **package wrap marker's jump class can't be declared** (§5.1).

### 4.4 Criterion 4 as written conflicts with Q5

- Criterion 4's text names `#Policy(retry(3, backoff: .exponential(100ms)), deadline(2s)) { … }`, which Q5 forbids.
- Workers don't edit Tower. The orchestrator or owner must reword it as Q5 directs, for example "`#[Deadline(2s), Retry(3, backoff: .exponential(100ms))] { … }` wraps a block at runtime through the #7004 wrap role" (Ballot B0, administrative).
- Also note that the current built-in `retry` does nothing (§3.5), so no runtime behaviour regresses when it is deleted.

### 4.5 `#Deadline` as a wrap marker (Q5) conflicts with live semantics

- **Today `#Deadline` is a context block.** It is `[.Block, .Function]` with `jumps: .Transparent`, and the parser lowers it to `ContextBlock` through `parser_context_fields`.
- **It is widely used.** At `10ac39395cf` it appears 94 times in 71 `.jet` files, and those blocks **return through it**:
  - `Examples/Concurrency/ContextReads.jet:26` `#Deadline(3600s) { return task deadline_or_none() }`
  - `Examples/Concurrency/ContextTaskInherit.jet:19` `#Deadline(20ms) { return task nap(0) }`
- **The wrap reading breaks those blocks.** Under Q2 a wrapped block refuses an escaping `return`, so making `#Deadline` a wrap marker turns every such block into an error.
- **The wrap reading also adds nothing.** A deadline needs no re-execution or around-advice: every wait already reads the context deadline. "Earliest wins" is plain `.Tighten` on the context field.
- This premise conflict goes to **Ballot B2** as an **owner amendment to Q5**. Q5's text names `#Deadline(...)` as a direct wrap marker, so option A changes a ratified ruling, and only the owner can make that change. Until B2 is decided, Q5 stands as written:
  - (A) `#Deadline` stays a context marker that declares `inherits: true, resolution: .Tighten`, and composes with wraps because a wrap inside reads the context.
  - (B) `#Deadline` becomes a wrap marker; migrate every `return`/`break`/`skip` inside a `#Deadline` block and lose `.Transparent`.
  - Recommended: **A**. `#[Deadline(2s), Retry(3)] { … }` still reads naturally: the outer context bounds every attempt.

## 5. Wrapped-block semantics (Q2, Q3, Q5)

### 5.1 The jump class of a wrapped body is not one of the three that exist

- **The existing classes.** `MarkerJumps` is `{Sealed, Unwinding, Transparent}` (`Core/Prelude/Prelude.jet:1067`). `.Sealed` forbids failure leaving the body (E0519, spec.md:203-205).
- **What a wrapped body needs.** Under Q2 the failure **must** leave: `fn() -> R E!` returns it to the wrapper. Only `return`, `break` and `skip` are refused.
- **Why the row can't declare it.** `Compiler/JetFoundation/Source/Policy/MarkerSource.jet:353-357` requires every Block/Statement row to declare `jumps`, and package markers can't set `jumps` (E0936).
- **Recommendation.** The jump class of a marker that has a `wrap` is **derived from the wrap role** and is never declared. The body is lowered as the closure the wrap receives, so closure jump rules apply by construction. That adds no fourth `MarkerJumps` variant, and nothing is user-typable.
- **Diagnostic.** An escaping jump inside the body gets one registered diagnostic naming the wrap marker (C-10).

### 5.2 Precedence of `#M(args) expr` (Q3)

| Source | Meaning |
|---|---|
| `#M a.b(c)[i]` | `#M (a.b(c)[i])`: postfix binds tighter, for every operand kind (reading (i) of Q3; B0 confirms). This fixes the inconsistency in §3.4. |
| `#M a + b` | `(#M a) + b`: prefix binds tighter than binary, as for `-a + b` and Kotlin's `unaryPrefix`. |
| `#M(x) y` | M with argument `x`, applied to `y`. |
| `#M (x)` | M **without** arguments, applied to `(x)`. Adjacency is decided from token spans, as Q3 settled. |
| `#M(x)(y)` | Arguments `(x)`, applied to `(y)`. |
| `#M .Red` | M with no arguments, applied to the enum literal `.Red`. A path segment joins the marker name only when it is adjacent (`#mod.M`), by the same span rule as arguments. Today the loop at `Expressions.jet:1493-1498` takes `.Ident` regardless of spacing, so `#M .Red` reads as the marker `M.Red`. |
| `#[A, B] e` | `#A #B e`: A is outermost, matching `Statements.jet:3256`'s existing statement rule. |
| `#M(args) { … }` | A value-giving marker block. The brace reading follows the existing `Spellings.jet:84` rule for value-giving marker blocks, so `{x: 1, y: 2}` after a marker is a record only under that rule. |
| `#M` followed by nothing an expression can start with | An Expression application with no operand is a parse error, except for markers whose row says they stand alone (`#Todo`, which becomes a row property, not a name check). |

**Attack (Rust's reason for refusing this).** A reader may expect `#Retry(3) a + b` to retry the sum.

- Q3 is settled, so the mitigation is visibility, not a new rule.
- `jet expand --lens source` (#7004 Q4) and the formatter print the marked span.
- A UI snapshot pins the case where the marked operand of a binary operator is narrower than the whole expression (C-11).

**Other `#` forms already on this path.** `parser_parse_marker_value` (`Expressions.jet:1488-1542`) is reached only after several `#` forms have been taken as values. The new rule must keep that order, and those forms are operands, never markers:

- **Site and compiler values.** `#here`, `#caller`, `#package`, `#build`, `#phase` and `#program` are values (`Expressions.jet:1350-1360`; the word list is `parser_site_value_ahead`, `Entry.jet:2443-2457`). `#here.Name` with an uppercase segment stays a marker path. `#M #here` must mark the value `#here`.
- **`#code { … }`** is a template value (`Expressions.jet:1349`, `parser_code_value_ahead`; `Compiler/JetParser/Source/Parser/BuildTemplates.jet:26-33`).
- **`#run`.** It is lexed as `TOKEN_PREP` (`Entry.jet:647`), not as a marker. `#run fn` and `#run use` (`Spellings.jet:36-37`) are item heads, so a marker in front of them is a declaration marker. In a value position, `#run { … }` is refused with E0391 (`Expressions.jet:1221-1239`), and `#M #run { … }` gets the same refusal.
- **Template paste `#{name}`** (`Spellings.jet:43`). The lexer reads it as one name word (`Compiler/JetParser/Source/Parser/State.jet:640-645`), so `#{` never starts a marker, and `#M #{x}` is M applied to the pasted name.
- **Arguments are not parsed today.** `parser_parse_marker_value` reads no `(args)`, so today `#M(x)` takes `(x)` as its operand. The `#M(x) y` and `#M (x)` rows above are new behaviour, not a restatement of current behaviour.

**`?` inside the operand.** `?` is postfix, so in `#Retry(3) f()?` it binds inside the operand. Each attempt's failure goes to the wrapper (§5.3), not to the enclosing function. Propagating the wrapper's final failure takes a `?` outside the marked expression, for example `(#Retry(3) f())?`. The two look alike and mean different things, so a parser test and a UI snapshot pin both (C-11).

**Lambda operand.** `#M fn(x) { … }` (`Expressions.jet:1372`) marks the expression that creates the closure, not each call of it. Creating a closure cannot fail, so a retry wrap there is dead configuration and is refused under C-19. A marker meant for every call belongs at the Function site or on the call.

**The no-space rule is global.** It must hold at **every** marker site, including declarations and statements (I8: one argument rule), or `#Inline (x)` means different things in different places. A repo sweep for `#Name (` is part of the cutover (C-12).

**Adjacency stacking (owner decision, B6).** The statement parser accepts `#A #B { … }` as nesting (`Statements.jet:3256`). The declaration parser refuses adjacent bare markers (E0999, `Declarations/Markers.jet:803`; formatter teaching `Compiler/JetParser/Tests/Formatter/Teaching.jet:16`). Q3 ratifies `#[A, B] expr` stacking but does not say whether adjacency survives at statement sites. Refusing it would remove a spelling that compiles today, which goes beyond Q3, so it is Ballot B6 and not a cutover item. Whether `#A #B e` also parses at expression sites follows the same answer.

**Value tags and Expression markers share syntax.** One `Marked{markers, operand}` node replaces both `.Tainted` and the special names. Sema dispatches by declaration:

- **A tag declaration** (`sites: [.TypeUse]`) applied to a value is today an unchecked exception to the site list. The tag rows must also list `.Expression`, so that the site check is uniform (C-13).
- **Anything else** is checked against its declared sites like every other marker, and E0733 applies only to names that resolve to nothing at all.

### 5.3 Value flow and failure of a wrapped body

- **Type.** The block has the type `R` of its tail, and its failure row is `E!`, exactly as for a closure `fn() -> R E!`. The wrapper's result type is the block's type at the use site.
- **Errors.** `?` inside the block propagates to the **wrapper** (the attempt fails), never to the enclosing function. The wrapper's final failure then propagates normally.
- **Effects.** The block's effect row is the wrapper's capture, and #7004's `Meta.Wrap` effect denial applies per dependency.
- **Tiers.** This must be proven on O0, O1, O2, comptime and web with one golden (C-16).

### 5.4 Ordering and composition

- **Ordering.** `#[Deadline(2s), Retry(3)] { … }` means one 2s budget over all attempts. `#[Retry(3), Deadline(2s)] { … }` means 2s per attempt. This matches Polly's outer-first pipeline, and the golden must show both (C-16).
- **Retry around Transact.** `#Retry(3) { #Transact { … } }` (Q2) runs a fresh transaction per attempt. This is the useful shape only if the database **classifies serialization and deadlock failures as transient**, and today it cannot (§6.3, Ballot B4).
- **Retry inside Transact.** `#Transact { #Retry(3) { … } }` retries statements inside one transaction, which most engines have already aborted after the first failure (PostgreSQL `25P02`). A multi-attempt wrap directly inside `#Transact` whose body reaches the transaction's DB effects gets a lint (C-15).

### 5.5 Replay safety: reuse E0780/E0778, don't add a second check

- **What Q2 covers.** Q2's lint covers outer `^` mutations, which is local state.
- **What it misses.** External effects such as a non-idempotent `Net` call or a DB write are covered for `#App.Job(retries:)` by E0780 and E0778 (§3.6), but not for blocks.
- **One mechanism (I8).** The same analysis must apply to every multi-attempt wrap:
  - generalise `rare.job_retry` to a "multi-attempt wrapper" fact on the lowered block or function;
  - reword E0780's registered meaning from "A retried `#App.Job`" to cover any multi-attempt wrapper (I4: keep the registry text in step) (C-14).
- **What counts as multi-attempt is open.** Q2 keeps wrap signatures plain `fn() -> R E!`, so the compiler must decide which wraps are multi-attempt. That goes to **Ballot B3**:
  - (A) Infer it: sema proves whether the wrap body can call `f` more than once, reusing the at-most-once analysis that backs `#Once` (`Markers.jet`, `Once [.FunctionType]`).
  - (B) An author opt-in: a wrap parameter typed `#Once fn() -> R E!` is single-shot, and anything else is multi-attempt.
  - (C) Treat every wrap as multi-attempt.
  - Recommended: **A**. It has no surface, the fact is computed by sema (I3), and `#Audit` and `#Deadline` (if B2=B) don't pay a false lint.

## 6. `Transient` (Q1) and the classification table

### 6.1 The definition (it must be exact, or it rots as in Go)

`transient()` is **true only when the failure names a condition outside the program that the library knows may clear without any change to the request, and the failure is not a cancellation, a resource-limit stop, or an outcome the library knows is ambiguous.**

- **What "knows is ambiguous" means.** Either the failure itself says the exchange was cut off after its bytes may have reached the peer (a broken or reset connection: EPIPE, ECONNRESET, ECONNABORTED), or the variant says so by name (`ServiceError.Ambiguous`). A timeout does not say this, because it can expire before connect, mid-send or while waiting for the reply. Timeouts therefore stay `true`, matching Go's surviving `Timeout()` and reqwest's `is_timeout` (§2). gRPC is stricter: its canonical transient code is `UNAVAILABLE` alone (§2), so on timeouts this table is looser than that peer. Replaying a request that may have been delivered is still caught by E0780/E0778 (§5.5).
- **A variant that can't be classified is `false`.** A free-text variant that groups failures from both sides of that line, such as `IO(operation: String)`, can't establish "may clear", so it reads `false`. This is the conservatism Q1 asks for.
- **A local closed handle is `false`.** Repeating the operation on the same closed handle never clears it.
- It says nothing about replay safety, which belongs to E0780/E0778 (§5.5). `true` never means "safe to replay"; the ambiguity exclusion can only force `false`.
- It says nothing about budget, which belongs to `#Deadline` and the retry's own count.

### 6.2 Capture and preservation (one place)

- **Where it is stored.** If B5 picks a public field, the bit is that field on `Err`. Otherwise it lives in `__jet_ErrorMetadata`, the hidden metadata `Errors.jet:47-50` says "copy, context and conversion retain". Either way, `?("note")` preserves it with no extra code, and C-17's golden proves it for the store B5 picks.
- **Where it is written.** It is written by the **lift** (`?`/`!` conversion of a source error into `Err`) after the conversion routine runs, from `source.transient()` when the source type implements `Transient`, and `false` otherwise.
  - Neither the shipped conversions nor user conversions need to forward it.
  - The duplicate `impl DBError -> Err` (§3.6) collapses to one as part of the cutover.
- **How it is read.** `Err` implements `Transient` by reading the stored bit. A manual `Err(...)`, including one with `.cause`, reads `false` unless it is explicitly marked, and the cause chain is never walked (Q1).
- **Explicit marking.** Q1 allows a manual `Err` to be marked transient but doesn't say how. The marking surface is public API, so it goes to **Ballot B5** (§9). Revision 1's "no setter" rule contradicted the ruling and is withdrawn.
- **ABI copies.** Adding the field touches all five ABI copies in §3.6, and they must change together (C-18).
- **Retry markers.** A retry wrap reads `E.transient()` through the trait. A wrapped body whose error type does not implement `Transient`, or a body that cannot fail (such as the closure-creating operand in §5.2), is **refused at the marker** (not silently `false`), because a retry that can never fire is dead configuration (C-19).

### 6.3 Classification of the Core error family

The Err family is listed in `Compiler/Prelude/Errors.jet:97-248`. The table also covers the typed errors a retry wrap may see directly.

**One rule decides every row:** §6.1, applied variant by variant. A wait that expired or a connection that was refused is `true`. Everything else is `false`: a cut-off exchange, a local closed handle, a free-text catch-all, a cancellation, a resource or backpressure stop, and any deterministic failure. A variant that nothing in Core constructs is also `false`, until it has a producer to classify.

| Type (source) | `true` | `false` | Notes |
|---|---|---|---|
| `IOError` (`CoreEnumPayloadRows.jet:10-20`, compiler-owned) | `TimedOut` | `InvalidInput`, `NotFound`, `PermissionDenied`, `Canceled`, `Closed`, `Protocol`, `Other`, `ResourceLimit`, `AlreadyExists`, `Unsupported` | There is no Core source, so the impl sits beside its conversion in `Compiler/Prelude/Errors.jet`. `Closed` is false under both §6.1 rules. The runtime maps EPIPE and ENOTCONN to it (`Compiler/JetRuntime/Source/CompilerFS.jet:12`), which is a cut-off exchange. It also reports a locally closed handle (`Compiler/JetRuntime/Source/HostHeldDirectory.jet:158`, `FilesPathOps.jet:724`, `ProcessExecutionCollect.jet:458`). |
| `NetError` (`Core/Net/Net.jet:276`) | `ConnectionRefused`, `Timeout` | `ConnectionReset`, `InvalidInput`, `PermissionDenied`, `AddressInUse`, `AddressUnavailable`, `NotConnected`, `Closed`, `Canceled`, `Unsupported`, `TLS`, `Protocol`, `Other`, `DNS(_)` | `ConnectionReset` is false for the same reason as `IOError.Closed`: the runtime maps EPIPE, ECONNABORTED and ECONNRESET to it (`Compiler/JetRuntime/Source/NetRoutes.jet:161`), and a zero-byte `write all` reports it too (`NetHandleRoutes.jet:476`). `Closed` is a local closed socket (`NetHandleRoutes.jet:7`). `DNS(Failure(String))` can't tell EAI_AGAIN/SERVFAIL from a permanent failure (`Net.jet:257`), so it stays false until it is structured (B4; `NetDNSError` is at `Net.jet:255`). Go's `DNSError.IsTemporary` is the peer. |
| `HTTPError` (`Core/HTTP/HTTP.jet:55`) | `Timeout(_)` | `Connect(_)`, `IO(_)`, `ResourceUnavailable(_)`, `InvalidMethod`, `InvalidURL`, `InvalidHeader`, `InvalidStatus`, `BodyConsumed`, `InvalidFraming`, `UnsupportedEncoding`, `Canceled`, `BodyTooLarge(_)`, `Resolve(_)`, `TLS(_)`, `Proxy(_)`, `Redirect(_)`, `Protocol(_)`, `Policy(_)`, `Internal(_)`, `UnsupportedTarget(_)` | `Connect(_)` is false under §6.1's can't-classify rule: `Core/HTTP/Client.jet:2117-2123,2243` wraps an arbitrary `NetError`, including `PermissionDenied`, `AddressUnavailable`, `InvalidInput`, `Unsupported` and deterministic address errors, so the variant can't establish "may clear". If Core later splits transient connect errors (refused, timed out) into structured variants, those variants can opt into `true`. `IO(operation: String)` (:72) is false for the same reason as `WsError.IO`: it is free text that does not tell a failure before the request was sent from one after it. `ResourceUnavailable(resource: String)` (:74) is false because nothing in Core constructs it (only its declaration, its Display text "Service temporarily unavailable." at :91, and match arms) and it sits next to the owner's ResourceLimit exclusion; B4(a) classifies it together with 503. **429/503 are not errors**: they arrive as `HTTPResponse`, and there is no response-to-error lift (only `is_success`, `HTTP.jet:1466`). B4 decides this. |
| `WsError` (`Core/Net/Ws.jet:10`) | `Timeout` | all other variants | `IO(operation: String)` (:19) is false because it is unstructured: the runtime sends every write-side failure, timeouts and resets included, to `IO` (`Compiler/JetRuntime/Source/WsRoutes.jet:71`). `Closed` (:15) is false: on a read it folds reset, closed and not-connected together (`WsRoutes.jet:73-74`). |
| `DBError` (`Core/DB/DB.jet:172`) | none | `Failed(String)`, `Exists`, `Denied` | `Failed` is stringly typed: SQLITE_BUSY/LOCKED and SQLSTATE 40001/40P01 can't be told apart, so the Q2 `#Retry { #Transact }` story **cannot work today** (B4). |
| `ServiceError` (`Core/Service/Service.jet:32`) | `Partitioned` | `Unavailable`, `Full`, `Ambiguous` (owner rule), `Unknown`, `NotStarted`, `Policy`, `Revoked`, `Stale`, `Expired` | `Unavailable` is false under §6.1's can't-classify rule: `Service.jet:1397,1410,1449,1471,1807` fill it with arbitrary `IOError` Debug strings, permission failures included. `Full` is backpressure, so the caller decides. |
| `TaskFailure` (`Core/Prelude/Prelude.jet:399`) | none | `Canceled`, `DeadlineBlown`, `Panicked` | Outside the Err family. Retrying past a blown deadline breaks the budget. |
| `GroupFailure` (`Core/Tasks/Tasks.jet:321`) | none | all | |
| `AllocError`, `SendError`, `SendRefused`, `Refused` | none | all | Resource-limit and backpressure class (owner rule). |
| Deterministic families: `Archive`, `Base32/64`, `Build`, `Browser`, `CBOR`, `Compute`, `Crypto`, `FileCrypto`, `Data`, `Encoding`, `Env`, `Hex`, `MIME`, `Mod`, `Perf`, `Plugin`, `Range`, `Regex`, `Text`, `Time`, `UIHost`, `URL`, `UTF8`, `UUID`, `XML`, `App` | none | all | Default `false`. `UIHostError`, `BrowserError` and `PluginError` should be re-checked when they gain transport cases. |

**HTTP's private rule stays separate.** `Core/HTTP/Client.jet:425` `retryable_error` must **not** be replaced by `transient()`. It is the narrower fact "a stale pooled connection; the request never reached the server" behind an invisible automatic retry, and widening it would silently retry timeouts. It is renamed and documented as that fact, so the two meanings are no longer one ambiguous classification (C-20).

## 7. Binding cutover list

The card can't close while any item remains. Each item lands with its UI snapshot, golden or guard.

### Core and Prelude

1. `Core/Prelude/Prelude.jet:1027` `Site`: delete `Text`, delete `Operation` (its user moves to `.Expression`), and fix the orphan comment at :1052. The final variant count is the one B0 confirms (20 if `FunctionType` stays).
2. Add `Transient` to `Core/Prelude/Prelude.jet` (Q1), implement it on every type in §6.3, implement it on `Err` by reading the stored bit, and add the explicit-mark surface B5 picks.
3. Rows in `Compiler/Prelude/Markers.jet`:
   - `Unsafe` (:64): `.Operation` → `.Expression`.
   - `Policy` (:38): add `.Statement`.
   - `Runtime`, `Deadline`, `Unsafe`, `Impure` and `Nondeterministic` declare the `inherits`/`resolution`/`scopes` they actually have.
   - Value-tag rows (`Input`, `PII`, `Secret`, `Credential` and the user tag path) add `.Expression`.
   - `Todo` gets its stand-alone property as a row setting, not a name check.
   - `#Task` gets a row.
   - The new wrap markers `Retry` and `Audit`, plus `Deadline` per B2, are added through #7004's wrap role.
4. `Compiler/Prelude/Errors.jet`: add the `IOError` Transient impl; remove the duplicate `impl DBError -> Err` (keep exactly one, in `Core/DB/DB.jet` or `Errors.jet`).
5. Add the metadata field in all five `Err` ABI copies: `Errors.jet:78-95`, `JetIR/Source/BuildExpr.jet:5676`, `JetSema/Source/Sema/PreludeRows.jet`, `JetRuntime/Source/ErrReport.jet`, `JetRuntime/Tests/err-report.c`.
6. `Core/HTTP/Client.jet:425`: rename and document the stale-connection rule (§6.3).

### Foundation (one site source)

7. `Compiler/JetFoundation/Source/AST/Items.jet:150` `RuleSite`: delete the mirror and use or generate it from `Site`. Fix the orphan comment at :175.
8. `Compiler/JetFoundation/Source/AST/Names.jet:947-956`: delete the site-name strings, or derive them.
9. `Compiler/JetCodec/Source/SyntaxCodec.jet:5086-5165`: derive the numbering from `Site`, and turn the `else → Package` fallback into a refusal.
10. `Compiler/JetFoundation/Source/Policy/Policy.jet:127-186`: derive `PolicyScope`, `PolicyCombine` and `POLICY_RULES` from the marker rows, or delete them.
11. Delete into #7004's wrap lowering, at every use listed in §3.5: `BodyFnValueKind.Policy` (`Body.jet:548`), `TFnValueKind.Policy` (`Tree.jet:531`), the IR arm and `ir_policy_arg` (`BuildRoutes.jet:2273-2278, 2294-2343, 2355-2357`), and the type-level `CallablePolicy`/`CallablePolicyChain`/`callable_policy_display` carrier (`Types.jet:568-580`) with its three builders (`TypeNodes.jet:673-677`, `sema_callable_policies` at `Declarations.jet:209-225`, `semindex_callable_policies` at `SemIndex/Build.jet:430-446`), the duplicate `semindex_policy_display` (`SemIndex/Build.jet:449-452`), its carrier sites (`FunctionCallMetadata.policies` at `Types.jet:590`, `callable_policy` at `AST/Expressions.jet:118`, `BodyCodec.jet:6632-6661`, `SyntaxCodec.jet:5583-5592`, `SemIndex/Types.jet:74`) and the `ToolFacts.jet` tests.
12. `Compiler/JetFoundation/Source/AST/Nodes.jet:288-308` and `AST/Statements.jet`: the 14 marker statement kinds collapse into one marked block/statement/expression node, to the extent Ballot B1 sets.

### Parser

13. `Compiler/JetParser/Source/Parser/Expressions.jet:1361-1364, 1488-1542`: build the one `#M(args) expr` / `#[A,B] expr` / `#M(args) { … }` rule with the §5.2 precedence. Delete the `Meta`/`Off`/`On`/`Todo` name checks (they become row data or ordinary site refusals) and delete the `.Tainted`-by-default path.
14. `Compiler/JetParser/Source/Parser/Statements.jet:3240-3528`: delete the per-name dispatch. Adjacent `#A #B` at statement sites follows B6.
15. `Compiler/JetParser/Source/Parser/ExpressionForms/Loops.jet:384-528`: delete the duplicate statement constructors.
16. `Compiler/JetParser/Source/Parser/Declarations/Policies.jet`: delete the token-shape `parser_policy_file_decl_ahead` callable-policy detection, `parser_callable_policy_marker`, the `policy … { wrap … }` declaration form (#7004), and the block builders folded into item 14. In `Compiler/JetParser/Source/Parser/Items.jet`, delete the callable-chain branch at :2369-2375 and its E0355 (:2371).
17. `Compiler/JetParser/Source/Parser/Declarations/Markers.jet:674`: enforce argument adjacency at every site.

### Sema

18. `Compiler/JetSema/Source/Sema/ScopeMembers.jet:82-83, 125-127, 212-239`, and `walk_children` (:528): delete the site chain and the Function/Block-only name lists, and walk the one marked node.
19. `Compiler/JetSema/Source/Sema/MarkerRules.jet:250-273` (derive), `validate_sites` (no site-less skip), `attach_impl_markers` and `attach_without_cap` (no name skips), and `item_applications` (every site-bearing item kind attaches).
20. `Compiler/JetSema/Source/Sema/MarkerModules.jet:958-985`: delete the "not built yet" path. In `sema_marker_module_check_builtin_sites` (:987), remove the `#FX` text and the `MARKER_ALLOW` skip.
21. `Compiler/JetSema/Source/Sema/CallablePolicies.jet`: delete it into #7004, including `sema_policy_builtin`, the `__jet_policy_*` synthesis and its two E0355 uses (:116, :269).
22. `Compiler/JetSema/Source/Sema/Effects/Checks.jet:11330+`: generalise E0780 and E0778 from `rare.job_retry` to multi-attempt wraps.

### Diagnostics (`Compiler/Prelude/Diagnostics.jet` + UI snapshots)

23. Split E0355 (site legality vs scoped-policy; the other meanings listed in §4.2) and E0999 (the six meanings in §4.2). Remove the marker use of E2104.
24. New or reworded diagnostics, each with a snapshot:
    - escaping jump from a wrapped body;
    - `#M (args)` written with a space where arguments were meant;
    - a retry wrap over a non-`Transient` error or over a body that cannot fail;
    - the outer `^` mutation lint (Q2);
    - retry directly inside `#Transact`;
    - E0780 meaning text.

### Examples, tests and docs

25. `Examples/Basics/Functions/CallablePolicies.jet` (+`.out`) and siblings (#7004); `Docs/Spec/Reference/syntax-surface.jet:128-133` (callable policy) and `:458` (`sites: [.Text]`); `Tests/UI/user_policy_*.jet`; `Tests/UI/callable_policy_invalid.jet` (+`.stderr`); `Tests/Cases/UserPolicies/*`; `Compiler/JetParser/Tests/Entry.jet:341,392`; `Compiler/JetSema/Tests/BurnDownFixtures.fixture/BurnDownFixtures.jet:65, 72`; `Compiler/JetFoundation/Tests/Registry/ToolFacts.jet:4, 14, 25-29`.
26. Every `#Deadline` block that returns through it (§4.5), if B2=B.
27. Replace `Compiler/JetParser/Tests/Parser/MarkerRegistryCoverage.jet` with a guard driven by the rows (C-6). Resolve the `Tests/known-failing.tsv` rows for #6191 and #6192 only by real passing runs.
28. `Docs/Spec/spec.md:197-215` and `:335-350` (marker settings, derived wrap jump class, Statement scope); `Compiler/JetFoundation/Data/Syntax/Spellings.jet` (`#` row: the expression form and its precedence); `Docs/Spec/Reference/metaprogramming.md`; the editor grammars under `Tools/Editors/`.
29. Sweeps, all collect-all:
    - `#Name (` with a space;
    - `sites:` lists naming `.Text`/`.Operation`;
    - adjacent `#A #B` at statement sites, if B6 refuses it;
    - zero hits for `BodyFnValueKind.Policy`, `TFnValueKind.Policy`, `CallablePolicy`, `CallablePolicyChain` and `callable_policy_display`;
    - bare `apply(f)` (#7004);
    - a repo-wide `jet check --keep-going`;
    - `jet test Compiler --profile guards`.

## 8. New criteria rows (to be attached to #7011 by the orchestrator)

| ID | Criterion |
|---|---|
| C-1 | After the cutover `Site` has exactly the number of variants B0 confirms (20 if `FunctionType` stays), every one with an emitter, a sema application and a golden. `Text` and `Operation` are gone from all seven copies in §3.1. |
| C-2 | `Site` is the only hand-written site list: `RuleSite`, the names, the codec numbering, `site_is_known` and the coverage subset are derived or deleted, proven by code review plus a guard that fails on a new hand list. |
| C-3 | No attachment, site-check, scope or jump code names a marker. A census of the §3.3/§4.2 functions finds zero marker-name literals outside hook/role dispatch (scope per B1). |
| C-4 | Every site-bearing item kind (including Const, Test and TypeAlias) creates an application, and no application skips site validation. |
| C-5 | E0355, E0999 and E2104 each carry one registered meaning. The other meanings (§4.2) move to new codes with snapshots, except the three callable-policy E0355 uses, which are deleted with their code. |
| C-6 | A guard driven by the rows proves, for every marker row and every declared site, parse → sema application → applied meaning, and for every undeclared site the registered refusal. The guard runs in `--profile guards`. |
| C-7 | `POLICY_RULES` is deleted or derived. Every lexically reaching marker declares `inherits`/`resolution`/`scopes`, and an audit finds no reach that is undeclared. |
| C-8 | A Statement-site application is a one-statement block scope. `#Policy` declares `.Statement`. Method→Function scope mapping is one derived table. The criterion-3 example (function, block and statement adjustment, plus a widening refusal) is a golden. |
| C-9 | `#Task` has a marker row, and its expression path is the generic one. |
| C-10 | A marker with a `wrap` role derives its body's jump class from the wrap. Escaping `return`/`break`/`skip` is refused with one registered diagnostic, and failures propagate to the wrapper. |
| C-11 | §5.2's precedence table is implemented on the reading B0 confirms and pinned by parser tests, including the value forms (`#here` and the other site values, `#code`, `#run`, `#{name}`), path adjacency (`#M .Red`), `?` inside vs outside the operand, and a lambda operand. A UI snapshot shows a marked binary operand. |
| C-12 | Argument adjacency holds at every site, proven by a `#Name (` sweep with zero hits after migration. Stacking follows B6. |
| C-13 | Value tags declare `.Expression`, and the expression-position path has one node, with no `.Tainted` default. |
| C-14 | E0780/E0778 cover every multi-attempt wrap (per B3), not only `#App.Job`, and the registry text matches. |
| C-15 | The retry-inside-`#Transact` lint and the outer-`^`-mutation lint (Q2) ship with snapshots. |
| C-16 | One golden shows on O0, O1, O2, comptime and web: `#[Deadline(…), Retry(…)]` vs the reversed order, a value-yielding wrapped block, `?` inside an attempt, and `Retry` over `#Transact`. |
| C-17 | The spec states §6.1's definition, the lift-time capture, the preservation through `?("note")`, the fail-closed manual `Err` with no cause walk, and the explicit-mark surface B5 picks. A golden shows a marked and an unmarked manual `Err`. |
| C-18 | The five `Err` ABI copies change together. A guard (or derivation) keeps them in step. |
| C-19 | A retry wrap over an error type without `Transient`, or over a body that cannot fail, is refused at the marker. |
| C-20 | Every row of §6.3 is implemented and unit-tested per variant. `Client.jet`'s stale-connection rule is renamed and documented as a distinct fact. |

## 9. Ballots (owner decisions; never decided here)

- **B0.** Three confirmations of ratified text:
  - Reword criterion 4 as Q5 directs (§4.4). Administrative.
  - The reading of Q3's "unary-prefix over postfix precedence" (§1): (i) postfix binds tighter, so `#M a.b()` marks `a.b()`; or (ii) the prefix binds tighter, so `#M a.b()` is `(#M a).b()`. Recommended: **(i)**, which matches `-a.b()` and Kotlin's `unaryPrefix` and makes every operand kind behave the same (§3.4).
  - Q4's site count (§4.1): (A) 20, keeping `FunctionType`; or (B) 19, also deleting `FunctionType` and moving `#Once` to another site. Recommended: **A**, because B deletes a site the ruling doesn't name.
- **B1.** The scope of "no per-marker special case" (criterion 2):
  - (A) Mechanics only: attachment, sites, reach, jumps and inheritance come from the row, and meanings dispatch through `MarkerHook` or #7004 roles.
  - (B) Also convert every hook meaning into declared roles.
  - Recommended: **A**. B is a separate epoch-scale card.
- **B2.** An owner amendment to Q5, which names `#Deadline(...)` as a direct wrap marker (§4.5):
  - (A) Amend Q5: `#Deadline` stays a `.Tighten` context marker that composes with wraps.
  - (B) Keep Q5 as written: `#Deadline` becomes a wrap marker, and every return through it migrates.
  - Recommended: **A**.
- **B3.** What makes a wrap multi-attempt (§5.5):
  - (A) Sema infers it from the wrap body.
  - (B) A `#Once fn()` parameter opts out.
  - (C) Every wrap counts as multi-attempt.
  - Recommended: **A**.
- **B4.** Structured transient cases in Core error APIs (public API). Each part has options A (add), B (keep as is) or C (defer and document as non-transient):
  - (a) `HTTPError.Status(code, retry_after)` plus a response-to-error lift such as reqwest's `error_for_status()`, for 429/502/503/504 with RFC 9110 `Retry-After`, and the fate of the never-constructed `HTTPError.ResourceUnavailable(_)` (fold into the status case, or delete);
  - (b) `DBError` cases for busy, locked, serialization and deadlock, so `#Retry { #Transact }` works;
  - (c) a temporary DNS case in `NetDNSError`.
  - Recommended: **A for (a) and (b)**, since without them the card's own showcase retries nothing real. **A for (c)**.
- **B5.** How a manual `Err` is explicitly marked transient (Q1 allows it but names no surface; public API). The options use only existing forms:
  - (A) A public `Bool` field on `Err` that defaults to `false`, written in the struct literal like `code` and `cause`. Lift writes it from `source.transient()`. It is one visible field, but it adds a field to all five ABI copies (C-18).
  - (B) No `Err`-level surface: the only way to mark is to declare a typed `#Error` that implements `Transient` and lift it. This adds no new API, but it reads "explicitly marked" as "lifted from a marked type", which the owner must confirm; a quick ad hoc transient failure then needs a type declaration.
  - (C) A method on `Err` that returns a marked copy. It reads fluently, but it is a second way to build an `Err` next to the struct literal (I8).
  - Recommended: **A**. It is the one place a reader looks for `Err`'s fields, and it needs no new concept.
- **B6.** Adjacent markers `#A #B` at statement and expression sites (§5.2):
  - (A) Refuse them; `#[A, B]` is the only stacking spelling at every site, as at declarations. This removes a spelling that compiles today. A line-start search of repo sources at `10ac39395cf` finds statement-site adjacency only in the `doubled` refusal fixtures for duplicate switches (`Tests/UI/off_debug_doubled_attr.jet`, whose snapshot is `Jet.DuplicateSwitchOff`, and the `doubled/main.jet` steps of `Tests/Cases/MarkerCutover/off_release_erases_only_in_release_builds.case` and `on_deep_runs_only_where_deep_checks_select.case`), so no passing program needs migrating.
  - (B) Keep adjacency as nesting at statement sites and allow it at expression sites. This leaves two spellings and a site-dependent rule.
  - Recommended: **A** (I8, one spelling).

## Verdict

**Sound only with criteria (PASS-WITH-CRITERIA).**

The direction is right and well supported by peers:

- one closed site enum checked once (Java, C#);
- marker as a unary prefix (Kotlin);
- classification as a per-variant method with a fail-closed default (reqwest, AWS and gRPC tables, avoiding Go's deprecated `Temporary()`);
- wraps as composable outer-first layers (Polly, Tower).

As written, the card would not hold:

- **Expression is not implemented.** Today a non-tag `#M expr` fails with E0733.
- **The rule is split.** Reach is decided by a second table that contradicts the marker rows.
- **Diagnostic codes are reused.** Three refusal codes carry several meanings (I4).
- **The showcase has nothing to retry.** Its two headline uses can't work. As a wrap, `#Deadline` would refuse the `return` that existing blocks make through it (two shown in §4.5, out of 94 uses), and `#Retry { #Transact }` has no transient DB failure to retry.
- **Replay safety is not covered.** It would get a second, weaker mechanism next to E0780.

Building may start on items 7–9 and 18–20 of the cutover, and on item 1's deletion of `Text` and `Operation`, once C-2…C-10 and C-13 are attached. Item 1's final count and C-1 wait for B0. Items 13–14, C-11 and C-12 wait for B0's Q3 reading and B6. The wrap and transient items (2, 5, 21–22, 24 and the C-14…C-20 rows) wait for ballots B2–B5 and #7004. The card closes only when every cutover item in §7 is gone and C-1…C-20 are proven on the batch compiler, with the targeted close gate.

**Landing.** This review sits in scratch. Criterion 1 is met only when it is committed under `Docs/Audits/` (as `2026-12-03-marker-sites-and-transient-review.md`) in a commit before any build commit for #7011.
