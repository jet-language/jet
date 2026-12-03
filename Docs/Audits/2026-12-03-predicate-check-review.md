# Adversarial Design Review: One `Predicate` Value and `#Check` (`#7006` / P5)

- **Date:** 2026-12-03
- **Card:** `#7006` — *One Predicate value: `#Check` replaces `validate`, `check` and `#Invariant`, and feeds the prover, decode, forms, db filters, schema and tests* (Proposal item P5 / Part 3.10)
- **Audited baseline:** `dev` at commit `907b4caaae7`
- **Verdict:** **CONDITIONAL PASS (`NEEDS BALLOTS` + criterion amendment + cross-card reconciliation with `#7066` and `#7008`) — DO NOT BUILD AS WRITTEN.**

---

## 1. Executive Summary

Proposal P5's core intuition is sound and high-leverage: Jet currently duplicates domain constraints across **eight disconnected compiler and Core mechanisms** (`validate { check(...) }`, `Validate.over(...)`, `InlineRange` `Int(lo..hi)`, `#Pre`/`#Post`, Sema's interval prover + IR `OptRange` + `jet prove --lens solver`, `DataFilterSQL.jet` + `DBPolicySQL.jet`, `Core/Web/Forms.jet`, and `BuildTests.jet` property test generation). Writing a constraint once and projecting it cleanly to static proof, runtime validation, SQL pushdown/constraints, schema metadata, and property test generation would eliminate real drift and shrink the language surface.

However, implementing `#7006` as literally worded would **violate Jet invariants I1, I3, I4, I8, and I9**, collide head-on with **newer owner-ratified decisions on `#7066`**, and fail on fundamental decidability and soundness boundaries:

1. **Direct contradiction with newer owner-ratified `#7066` decisions (`D-VALIDATE-NAME1=A`, `D-VALIDATE-ERRLIST1=B`):** `#7006` was filed on 2026-11-25 (`#Check` replaces `validate`, `check`, and `#Invariant`). On 2026-11-28, the owner ratified `#7066`'s `D-VALIDATE-NAME1=A` (`FieldChecks`) and `D-VALIDATE-ERRLIST1=B` (`impl T.Validate { validate: fn(self) ValidationError! }` with `[FieldError]` inside `ValidationError`). Shipping both independently would create two competing validation mechanisms (violating I8) or silently revert a newer owner ruling. Section 5 engineers a **layered unification** where `#Check` publishes inspectable `Predicate<T>` facts and synthesizes `#7066`'s `impl T.Validate`.
2. **Stale cutover premise (`#Invariant` is already deleted):** `#7006 c2` asks to remove `#Invariant` in one cutover, but `D-TYPE2-REFINE1` (Ratified P14) already removed `#Invariant` completely (`Tests/Cases/RatifiedP14/d_type2_refine1_contract.case` proves `#Invariant` is `E0927` `UnknownAppliedRule` with zero teaching text, and `distinct Int(1..6)` is live). Likewise, `validate` and `check` are contextual spellings in `Spellings.jet:98-99`, not lexer-reserved keywords.
3. **"One `Predicate` value" spans four mathematically incompatible domains:**
   - **Prover:** `ProveSolver.jet` / `ProveObligations.jet` is strictly straight-line affine Presburger arithmetic (`+`, `-`, `*` by constant, comparisons, `&&`/`||`, `<= 256` vars, `I128` coefficients). Arbitrary pure Jet `Bool` expressions (`email.contains("@")`, helper calls, nonlinear products) are undecidable for it.
   - **Validation & Forms:** Requires multi-error accumulation (`ValidationError{fields: [FieldError]}`), arbitrary pure Jet checks, and key-path error attribution (`at: .field` — blocked on `#7008`). Multi-field checks (`#Check(.end > .start, "...")`) have no unambiguous field error path without an explicit attribution rule.
   - **SQL `WHERE` & `CREATE TABLE ... CHECK(...)`:** `Core/DB/DB.jet:2613` currently emits **zero** `CHECK` constraints, stores rows as JSON in `jet_row` alongside top-level scalar columns, and `DataFilterSQL.jet` silently falls back to full-table scans on untranslatable predicates (the exact bug EF Core 3.0 outlawed). Furthermore, Jet `String.len()` / Unicode / two-valued logic diverge subtly from SQL `LENGTH()` / `NULL` three-valued logic.
   - **Property Test Generation:** Live `Tests.jet:55` explicitly **refuses** structs with `validate` blocks, and `BuildTests.jet:415-445` uses rejection sampling for `#Pre` (`PROPERTY_REJECT_FACTOR = 10` in `TestProperty.jet:33`). Rejection sampling over arbitrary relational or string predicates (`end > start`, `password.len() >= 12`, `a + b == 100`) starves immediately; generating *invalid* cases for error paths requires constructive inversion, not opaque closures.
4. **Type-invariant soundness trap (construction + mutation):** Proposal P5 claims `#Check` is an invariant checked at construction and assumed by the prover. Today Jet struct literals `Booking{...}` are infallible and mutable fields (`^b.end = ...`) can be overwritten directly. Unless construction and field mutation both preserve `#Check` (or `#Check` is scoped cleanly as a boundary validator), the prover **cannot soundly assume** `#Check` holds on arbitrary `Booking` parameters (violating I1).
5. **Operator-overloading conflict with `#7008` Typed Key Paths:** As `#7008`'s audit already proved, `.price < 20 && .year > 2000` cannot be operator overloading on `KeyPath<T, V>` because `e.at == .address.country` must return `Bool` and `&&`/`||`/`!` are non-overloadable short-circuit operators. `Predicate<T>` requires **expected-type compiler lifting**, not key-path operator overloading.
6. **Missing schema exporter:** `#7006 c3` names "schema export" (Proposal §3.10 cites JSON Schema and OpenAPI), but live `Schema.jet` / `SchemaCommands.jet` only manages `.jet/cache/schema/` `#Codable(published)` migration snapshots. Zero JSON Schema or OpenAPI exporter exists anywhere in `Compiler/` or `Core/`.

---

## 2. Strongest Existing Solutions & Primary-Source Lessons

| Peer System | Primary Source | Architectural Mechanism | Direct Lesson for Jet `#7006` |
|---|---|---|---|
| **LiquidHaskell** (Refinement Types) | [LiquidHaskell Docs](https://ucsd-progsys.github.io/liquidhaskell/), [Programming with Refinement Types](https://ucsd-progsys.github.io/liquidhaskell-tutorial/) | Attaches SMT-decidable logical predicates (`{v:Int \| 0 <= v}`) to types and function contracts; verified statically by Z3. | Static verification **requires a stratified decidable logic** (linear arithmetic, booleans, verified measures). Arbitrary host functions cannot be fed directly to an SMT/Presburger solver without explicit `unknown` boundaries. |
| **Dafny** (Subset Types, `requires`/`ensures`, Witnesses) | [Dafny Reference Manual](https://dafny.org/latest/DafnyRef/DafnyRef) | `type T = x: Base \| P(x) witness w` plus method `requires`/`ensures`; prover assumes subset predicates hold on all values of `T`. | Soundness of a type invariant demands **inhabitation (witness) + preservation across every construction and mutation**. If user code can mutate a field past the invariant without re-checking, assuming the invariant in a prover is unsound. |
| **Swift Foundation `Predicate` & `#Predicate` Macro** | [Apple Developer — `Predicate`](https://developer.apple.com/documentation/foundation/predicate), [`PredicateExpressions`](https://developer.apple.com/documentation/foundation/predicateexpressions) | Compile-time macro lifts a closure over `KeyPath`s into a typed `PredicateExpressions` AST (`Conjunction`, `Comparison`, `Arithmetic`, `OptionalFlatMap`) used for both native evaluation and SwiftData SQL pushdown. | **Inspectable expression trees must be explicitly lifted over a closed node vocabulary**; arbitrary Swift control flow or opaque calls are rejected at compile time rather than silently failing downstream consumers. |
| **C# Expression Trees & EF Core 3.0+** | [Microsoft Learn — C# Expression Trees](https://learn.microsoft.com/en-us/dotnet/csharp/advanced-topics/expression-trees/), [EF Core Client vs. Server Evaluation](https://learn.microsoft.com/en-us/ef/core/querying/client-eval) | Expected-type conversion turns a lambda into `Expression<Func<T, bool>>` (inspectable AST + `.Compile()` native code) vs opaque `Func<T, bool>`. EF Core 3.0 banned implicit client-side fallback for untranslatable `Where` clauses. | Expected-type lifting cleanly separates `Predicate<T>` from `fn(T) -> Bool` without hijacking `KeyPath` operators. **Never silently fall back to full-table client scans on SQL `WHERE` pushdown** — require explicit opt-in (`AsEnumerable` / `.filter_in_memory`). |
| **Elixir `Ecto.Changeset` & `Ecto.Query`** | [Hexdocs — `Ecto.Changeset`](https://hexdocs.pm/ecto/Ecto.Changeset.html), [Hexdocs — `Ecto.Query`](https://hexdocs.pm/ecto/Ecto.Query.html) | Separates SQL-safe macro-quoted query predicates (`Ecto.Query` with pinned `^var` parameters) from multi-field accumulating changeset validations (`Ecto.Changeset`) and DB constraint mapping (`check_constraint/3`). | Multi-field validation (accumulating all errors with field paths + contextual rules) and SQL query pushdown (strict parameterization, zero injection) serve distinct ergonomics and failure contracts; DB `CHECK` constraints must map cleanly back to field errors. |
| **Rust `garde` + `proptest`** | [docs.rs — `garde`](https://docs.rs/garde/latest/garde/), [docs.rs/proptest](https://docs.rs/proptest/latest/proptest/) | `garde` derives struct/field validators; `proptest` generates and shrinks inputs via constructive `Strategy` combinators rather than boolean rejection filters. | Confirms P5's motivation (separate derives drift across validation, SQL, schema, and tests) AND proves that **boolean rejection sampling starves** on sparse relational/string predicates — generators must structurally invert supported predicate atoms (`InRange`, `StrLen`, `Eq`) into direct draws. |

---

## 3. Complete Live Codebase Inventory (at `dev` `907b4caaae7`)

Every place predicate, validation, invariant, range, contract, SQL filter, form validation, schema, or property-generator facts live today:

### 3.1 Syntax, Lexer, Parser, Formatter & Diagnostics
- `Compiler/JetFoundation/Source/Syntax/Spellings.jet:98-99`: registers contextual words `"validate"` and `"check"`.
- `Compiler/JetFoundation/Data/Syntax/PackageFiles.jet`: defines `TYPE_VALIDATE` (`"Validate"`) and `VALIDATE_CHECK_FN` (`"check"`).
- `Compiler/JetParser/Source/Parser/Items.jet:2577-2583`: contextually parses `validate { ... }` inside struct bodies (`value.validate_block`, `value.validate_span`).
- `Compiler/JetParser/Source/Parser/Declarations/Markers.jet:496`: checks `value.validate_span != None`.
- `Compiler/JetParser/Source/Formatter/Items.jet:112, 160, 2368-2374, 2623-2654, 2795`: formats `validate { ... }` blocks.
- `Compiler/JetParser/Source/Formatter/Expressions.jet:835-838`: formats `Type.InlineRange(base, lo, hi)` as `{base}({lo}..{hi})` (e.g., `Int(0..150)`).
- `Compiler/Prelude/Markers.jet:99-123`: defines `#Pre(condition: Value, message: String)` and `#Post(condition: Value, message: String)` (`sites: [.Function, .Method]`, `jumps: .Sealed`, `repeatable: true`). **`#Invariant` does NOT exist** — already retired by `D-TYPE2-REFINE1` (`Tests/Cases/RatifiedP14/d_type2_refine1_contract.case`, `p14_public_cutover_and_production_bypass.case`).
- `Compiler/Prelude/Diagnostics.jet:1543, 1680-1681, 4308, 4330`: `EmptyRangeType`, `#Pre` `result` refusal, `E0353` (malformed `validate` rule), `E0354` (unknown `at:` field).

### 3.2 Struct `validate { check(...) }` and `Validate.over(...)`
- `Compiler/JetSema/Source/Sema/Registration/Validate.jet:1-332`:
  - `sema_validate_blocks` (`:84-94`) rewrites every struct `validate { ... }` into a pure method `impl T { validate: fn(value: T) -> T [FieldError]! }` collecting failures into `__errors`.
  - `sema_validate_rule` (`:119-151`) enforces `check(cond, at: field, "msg")` with bare sibling field check (`E0353`/`E0354`).
  - `sema_validate_over_receiver` / `sema_validate_over_rule` / `sema_validate_over_has_field` (`:255-331`) special-case `Validate.over(v).check(cond, at: field, "msg")` by rewriting bare `at: field` into a string literal after checking the struct field exists.
- `Compiler/JetSema/Source/Sema/Registration/Items.jet:2027-2028, 4442` and `Compiler/JetSema/Source/Sema/Registration/Derives.jet:3278`: thread and expand `validate_block`.
- `Core/Encoding/Validate.jet:1-32`: defines `Validate<T>` (`over`, `check`, `finish -> T [FieldError]!`) — scheduled for rename to `FieldChecks<T>` under ratified `#7066` `D-VALIDATE-NAME1=A`.
- `Core/Prelude/Prelude.jet:207-217`: defines compiler-constructed `FieldRef<Model, T>` (scheduled for unification into `KeyPath<T, V>` under `#7008`) and `FieldError`.
- **In-repo callers (exact census):**
  - Examples (3): `Examples/Data/Validate.jet`, `Examples/Data/Serde/CodecFieldErrors.jet`, `Examples/Serde/JSONUpdate.jet`.
  - UI test pairs (4): `Tests/UI/validate_bad_rule_shape.{jet,stderr}`, `Tests/UI/validate_impure_rule.{jet,stderr}`, `Tests/UI/validate_unknown_field.{jet,stderr}`, `Tests/UI/validate_over_unknown_field.{jet,stderr}`.
  - Case fixtures (2): `Tests/Cases/CoreLib/Fixtures/GeneratedStructDecodeAccumulatesNestedErrorsAndValidation/fixture.jet`, `Tests/Cases/UILintStyle/RedundantFinalReturnSkipsValidateBlock.fixture/main.jet`.

### 3.3 Decode Validation (`Serde`)
- `Compiler/JetSema/Source/Sema/Registration/SerdeItems.jet:1640-1658, 1855`: generated struct `decode` checks `definition.validate_block.len() == 0`; when non-empty, calls `T.validate(decoded)` returning `T [FieldError]!` (scheduled to dispatch on owned trait `Validate` returning `ValidationError` under `#7066` `D-VALIDATE-ERRLIST1=B`).
- `Compiler/JetSema/Source/Sema/Registration/SerdeItems.jet:320, 1396, 3079`: handles `InlineRange` defaults/bounds during decode generation.

### 3.4 Contracts (`#Pre`/`#Post`), Interval Prover, Range Optimizer, & Presburger Solver
- `Compiler/JetSema/Source/Sema/Contracts.jet:159-250, 1142-1230`:
  - Pins `#Pre` arguments at call sites; wraps function bodies in `ContractScope` for `#Post`; evaluates `#run { ... }` contract clauses at compile time.
  - Sema's fast interval prover (`sema_contract_distinct_range`, `sema_contract_interval`, `sema_contract_index_interval`, `sema_contract_interval_comparison`, `sema_contract_expr_proven`) only understands integer literals, `distinct Int(lo..hi)` (and `.raw()`), `+`/`-`, comparisons, and `&&`/`||`.
- `Compiler/JetSema/Source/Sema/Expressions/Literals.jet:1424-1430`: records `TIndexProof` entries for fixed-list bounds proved by `InlineRange` / `distinct Int(lo..hi)`.
- `Compiler/JetIR/Source/BuildContracts.jet:1-173`: lowers unproved `#Pre`/`#Post` clauses to `E3005` runtime stops (and `jet_rt_test_contract` hooks in test builds).
- `Compiler/JetIR/Source/OptRange.jet:1-140`: SSA interval widening/narrowing pass over `Int` and fixed-width words (`[-2^62, 2^62-1]`), erasing overflow checks, bounds checks, and big-int guards.
- `Compiler/JetCLI/Source/CLI/ProveObligations.jet:1-160, 276-285` and `Compiler/JetCLI/Source/CLI/ProveSolver.jet:1-250`: `jet prove --lens solver` (`native-presburger`) extracts `fixed_index_bounds`, `call_precondition`, and `function_postcondition` from `BodyTree` into affine Presburger formulas (`constant + sum(coeff * var)`), refuting `assumptions && !claim` via Fourier-Motzkin + integer splits with certified proofs and counterexamples. Everything outside affine integer arithmetic (`Float`, `String`, struct fields, calls, variable multiplication, fixed-width overflow) becomes `unsupported_formula` or `machine_overflow`.

### 3.5 Web Forms (`Core/Web/Forms.jet`)
- `Core/Web/Forms.jet:424-520`: `WebFormTyped<Model>` validates fields via `typed_validate_field` (taking a `String` field name resolved via `FieldRef` and an ad-hoc `validator: fn(String) E!`) and accumulates errors into `WebFormActionError{field_errors: [String:[String]], form_errors: [String]}`. Forms do **not** currently read struct `validate { ... }` blocks or `InlineRange` constraints automatically.

### 3.6 Database Filters, Row Policies, & Schema (`Core/DB/`, `DataFilterSQL.jet`, `DBPolicySQL.jet`)
- `Compiler/JetSema/Source/Sema/Calls/DataFilterSQL.jet:1-180`: inspects `Query.filter(fn(row) ...)` lambda ASTs in Sema and lowers simple `&&`/`||` comparisons over top-level `Int`/`String`/`Bool` `#Codable` fields (without `#Rename` or `migration`) into parameterized SQL `WHERE` fragments (`__query_filter`). Any unsupported expression yields `""` (empty condition -> full table scan + in-memory Jet closure re-check).
- `Compiler/JetSema/Source/Sema/Calls/DBPolicySQL.jet:1-80`: lowers `Table.guard(policy)` into `EXISTS` semi-joins (`__guard_plan`), falling back to `per_row` reported by `jet inspect choices`.
- `Core/DB/DB.jet:2059-2085, 2595-2630`: `table_rows` executes `WHERE {filter}` (always re-checking the Jet predicate per row); `table_write` (`:2613`) emits `CREATE TABLE IF NOT EXISTS "{name}" ({keys}, jet_row TEXT NOT NULL{cols}, PRIMARY KEY ({keys}))` with **zero `CHECK` constraints**. (The embedded SQL parser in `Core/DB/Engine/Parse.jet:3275, 3466` already parses SQL `CHECK(...)`, so engine support exists, but `Table` DDL never generates `CHECK`.)

### 3.7 Schema Snapshots & Export
- `Compiler/JetSema/Source/Sema/Schema.jet` and `Compiler/JetCLI/Source/CLI/SchemaCommands.jet`: snapshot `#Codable(published)` structs into `.jet/cache/schema/` as `field name: Type` lines for breaking-change checks. **No JSON Schema or OpenAPI generator exists in `Compiler/` or `Core/`.**

### 3.8 Property Test Generation
- `Compiler/JetSema/Source/Sema/Tests.jet:35-86`: determines generatable parameter types for parameterized `#Test fn`. Line 55 explicitly refuses any struct with a `validate` block (`if definition.validate_span != None { return Val("'{name}' validates its values") }`).
- `Compiler/JetIR/Source/BuildTests.jet:412-565`: `ir_test_generate` draws `InlineRange(_, lo, hi)` directly in `[lo, hi]`; `ir_test_property_reject` executes `#Pre` clauses and calls `jet_rt_test_property_reject` on failure.
- `Compiler/JetRuntime/Source/TestProperty.jet:1-40, 374`: choice-sequence shrinking with `PROPERTY_CASES = 200`, `PROPERTY_REJECT_FACTOR = 10` (fails if >2,000 rejections occur). *(Incidental live bug: line 374 still prints stale syntax `Int[0..100]` instead of `Int(0..100)`.)*

---

## 4. Adversarial Attacks & Edge-Case Analysis

### Attack 1: Direct Collision with Newer Owner-Ratified `#7066` (`Validate` Trait + `FieldChecks` + `ValidationError`)
- **Claim attacked:** `#7006 c2` says "`#Check(predicate, text)` is the one invariant and validation marker; `validate { check(…) }` and `#Invariant` are removed in one cutover, and D-VALIDATE1/D-VALIDATE-DECODE1 behavior (decode runs the checks) is kept."
- **Conflict proven:** Three days after `#7006` was carded (2026-11-25), the owner ratified `#7066`'s `D-VALIDATE-NAME1=A` (renaming `Validate<T>` builder to `FieldChecks<T>` so `Validate` names **only the trait**) and `D-VALIDATE-ERRLIST1=B` (`impl T.Validate { validate: fn(self) ValidationError! }` with `ValidationError: struct { fields: [FieldError] }`, explicitly moving decode + validation to `ValidationError`).
- **Why `#Check` alone cannot replace `impl T.Validate` + `FieldChecks`:**
  1. Multi-step or helper-based validation (e.g., normalizing/parsing a checksum, computing derived values once and checking three conditions against them, or validating cross-field state machines) is awkward or unreadable crammed into repeated `#Check(...)` marker attributes.
  2. Context-dependent validation (like `Examples/Data/Validate.jet:31` `allow_short: Bool`, or checking against a loaded policy/config) cannot live on the struct declaration at all — that is why `FieldChecks.over(v)` exists.
  3. Under Jet's authority precedence (`AGENTS.md`), newer ratified Tower decisions (`#7066`, 2026-11-28) override earlier card text (`#7006`, 2026-11-25) unless explicitly reconciled by the owner.
- **Steel-manned reconciliation (see Q1):** Make `Validate` (`impl T.Validate { validate: fn(self) -[]> ValidationError! }`) the **one runtime validation protocol** read by `decode`, `WebForm`, and user code, and make `#Check(pred, "msg")` the **declarative `Predicate<T>` marker** that (a) publishes structured `Predicate<T>` metadata to prover/SQL/schema/testgen AND (b) automatically synthesizes `impl T.Validate` (accumulating all failing `#Check` rules into `ValidationError{fields: [FieldError]}`). Both `validate { check(...) }` and `#Invariant` stay deleted; zero duplicate runtime pipelines exist.

### Attack 2: "One `Predicate` Value" — Closures vs. Inspectable Expression Trees & Decidability Boundaries
- **Claim attacked:** `#7006` claims "A predicate is a pure `Bool` expression over a value and its key paths" and "all of them (`#Check`, `#Pre`, `#Post`, ranges) produce one Core `Predicate` value that the prover, decode, forms, `db` filters, schema export and the test generator read."
- **Why naive designs fail:**
  - If `Predicate<T>` is an **opaque closure** `fn(T) -[]> Bool`, then the prover, SQL generator, schema exporter, and test generator **cannot inspect it** — every downstream promise collapses.
  - If `Predicate<T>` is **only a restricted runtime AST interpreter**, then (a) O0/O1/O2 native evaluation pays AST-walking overhead (violating Jet's peer-floor performance bar), and (b) ordinary validations like `email.contains("@")` or `checksum_ok(iban)` become illegal unless every stdlib method is hard-coded into the AST enum.
  - Furthermore, `#Pre(nights > 0)` and `#Post(result.end == start + nights * 1day)` are **multi-parameter function contracts** (binding arguments + `result`), NOT single-value `Predicate<T>` over one struct's key paths! Forcing `#Pre`/`#Post` into a runtime `Predicate<T>` struct adds zero value to `jet prove` (which already reads Sema's typed `BodyTree` directly at `ProveObligations.jet:121-158`) unless `PredicateExpr` is parameterized cleanly over named/indexed inputs or a synthetic argument tuple.
- **Honest architectural boundary:** `Predicate<T>` must be a **dual-representation value** created by compiler expected-type lifting (like Swift `#Predicate` + C# `Expression<Func<T, bool>>`):
  - `ast: PredicateExpr` — a closed, serializable expression tree over typed key paths (`AnyKeyPath<T>`), typed constants, affine arithmetic (`+`, `-`, `* const`), comparisons, ranges (`lo..hi`), boolean connectives (`&&`, `||`, `!`), and a curated portable stdlib subset (`len`, `starts_with`, `ends_with`, `contains`, `is_present`, regex literal), plus an explicit `Opaque(source_text)` leaf (if Q3 allows opaque pure Jet calls).
  - `eval: fn(T) -[]> Bool` — the ordinary compiled Jet function evaluated at native speed with identical semantics across O0/O1/O2/comptime/web (I9).
  - Each consumer explicitly documents and checks its supported `PredicateExpr` fragment:
    - **Prover (`OptRange` / `ProveSolver`):** affine integer + `InlineRange` fragment only; any `Opaque`, `Float`, `String`, or nonlinear term reports `unknown` (`unsupported_formula`) honestly.
    - **SQL (`WHERE` / `CHECK`):** SQL-portable fragment only (see Attack 4).
    - **Testgen:** invertible fragment drawn constructively; residual clauses rejected with bounded retries (see Attack 5).
    - **Validation (`Validate` / `decode` / `forms`):** executes `eval` directly — 100% of pure Jet supported.

### Attack 3: Type-Invariant Soundness Trap — Construction, Mutation, and Prover Assumptions
- **Claim attacked:** Proposal P5 states "`#Check(p, text)` on a type is an invariant checked at construction and decode and proved where the prover can."
- **Three fatal edge cases:**
  1. **Infallible struct literals:** In Jet today, `Booking{start: s, end: e, guests: g}` has type `Booking` (infallible). If `#Check` runs at construction:
     - **Option 1 (Runtime contract stop `E3005`, like `#Pre`):** `Booking{...}` traps on failure unless statically proved. That silently turns user-facing validation errors (e.g., constructing a `Signup` from form input as in `Examples/Data/Validate.jet:54`) into **process-crashing panics**, breaking `Examples/Data/Validate.jet` completely!
     - **Option 2 (Fallible literal `Booking ValidationError!`):** Every struct literal for a checked type changes its type from `T` to `T ValidationError!`, breaking uniform struct construction across the language and forcing `!` on every internal construction.
     - **Option 3 (Boundary validation only):** Struct literals remain infallible (`Booking`), while `T.validate()`, `decode<T>`, `WebForm`, and `db` writes run `#Check`. Safe and ergonomic for domain/form structs — **but then the prover MUST NOT assume struct `#Check` holds on arbitrary `Booking` parameters** (only on values proved valid or on `distinct` / `InlineRange` types whose constructors/mutations are sealed!).
  2. **Mutable field writes (`^b.end = past_date`):** Even if `Booking{...}` checked `#Check` at construction, Jet allows direct field mutation on `^b: Booking`. Without re-checking `#Check` after every write to any field mentioned in `#Check` (or forbidding direct mutation of constrained fields outside methods that re-establish the invariant), any prover assumption that `b.end > b.start` is **unsound** (violates I1)!
  3. **Inhabitation / unsatisfiable predicates:** `#Check(.x > 10 && .x < 5, "impossible")` creates an uninhabited type. Unlike Dafny's `witness`, `jet prove` can warn/refuse provably unsatisfiable linear `#Check` clauses at compile time, while general predicates remain runtime-checked.
- **Resolution:** Ballot Q2 must explicitly separate (or choose between) **boundary validation** (`#Check` -> `Validate` / `decode` / `forms` / `db`, prover relies only on sealed `InlineRange` / `distinct` / `#Pre`) vs **strict runtime-enforced invariants** (sealed fields or checked construction+mutation).

### Attack 4: SQL `WHERE` Pushdown, `CREATE TABLE ... CHECK(...)`, Dialect Divergence, and Injection Safety
- **Claim attacked:** `#7006 c4` states "`db` table filters and SQL `CHECK` and `WHERE` generation read the same `Predicate` value."
- **Four concrete hazards exposed by live `Core/DB/`:**
  1. **Silent full-table-scan hazard (EF Core 3.0 lesson):** Live `DataFilterSQL.jet:16-17` silently returns `""` whenever a filter lambda uses an unsupported field type (`Float`, nested struct, `#Rename` field, migrated struct, or helper call), causing `table_rows` to load and deserialize **every row in the table**! If `db.books.where(.price < 20 && custom_fn(.title))` uses `Predicate<Book>` with silent fallback, production tables silently degrade from O(log N) indexed SQL to O(N) OOM scans. Per EF Core 3.0 and `Ecto.Query`, `Table.where(pred)` should either reject non-SQL-translatable predicates (with explicit `.filter_in_memory(...)` opt-in) or require explicit policy/acknowledgment (Ballot Q5).
  2. **Semantic mismatch between Jet and SQL:**
     - **String length:** Jet `String.len()` returns **UTF-8 byte length**; SQLite `LENGTH(s)` returns **Unicode character count** (and `OCTET_LENGTH(s)` is SQLite 3.43+ only). Emitting `LENGTH("jet_row.name") >= 12` makes Jet validation and SQL `CHECK` disagree on non-ASCII strings (violating I9 / one meaning)!
     - **`NULL` three-valued logic:** In SQL, `CHECK (end > start)` **PASSES** when either column is `NULL` (SQL `CHECK` fails only on `FALSE`, never `UNKNOWN`), whereas Jet `Option` comparisons are explicit. Generated SQL `CHECK` must pair non-optional columns with `NOT NULL` and compile `Option` predicates with explicit `IS NOT NULL` / `IS NULL` guards.
     - **Schema evolution & `jet_row` JSON storage:** `Core/DB/DB.jet:2613` stores rows as JSON in `jet_row` plus projected top-level scalar columns (`jet_row.<field>`). Nested key paths (`.address.zip`), enum fields, and migrated tables have no projected SQL column today — SQL `CHECK` can only attach to projected scalar columns unless `json_extract(jet_row, '$.address.zip')` is explicitly generated and indexed.
  3. **SQL injection boundary:** All literal/captured values inside `PredicateExpr` MUST emit parameterized `?` bindings (like live `DataFilterSQL.jet:146-154` and `Ecto.Query`'s `^var`), never interpolated SQL text. Column names must come strictly from checked `KeyPath` field metadata, double-quote escaped.
  4. **Duplicate SQL lowerers (`DataFilterSQL.jet` vs `DBPolicySQL.jet`):** Replacing `Query.filter`'s bespoke Sema lambda-AST scraper in `DataFilterSQL.jet` with a single `PredicateExpr -> SQL` compiler deletes ~400 lines of special-case Sema string/AST hacking (`DataFilterSQL.jet` lines 101-350), while `DBPolicySQL.jet` (cross-table `EXISTS` semi-joins over `Table.get`) remains orthogonal because row-level security joins across tables rather than single-row predicates.

### Attack 5: Property Test Generator Starvation & "Invalid Input" Synthesis
- **Claim attacked:** `#7006 c4` states "the test generator draws inputs from it", and Proposal §3.10 adds "`#Test(for_all: Booking)` generates valid bookings, and invalid ones for error paths."
- **Why live `BuildTests.jet` / `TestProperty.jet` breaks on this:**
  1. Live `Tests.jet:55` **hard-refuses** any struct with a `validate` block (`'T' validates its values`).
  2. Live `TestProperty.jet:33, 374` uses pure rejection sampling for `#Pre` with a 10× rejection ceiling (`2,000` max rejections for `200` cases). For `Booking` with `#Check(.end > .start)` over random 64-bit `Date` timestamps, rejection succeeds ~50% of the time; for `#Check(.password.len() >= 12 && .password != .email)` or `#Check(.subtotal + .tax == .total)`, rejection sampling has ~0% hit rate and **always starves**!
  3. Generating *invalid* inputs for error-path tests (`Booking` violating `#Check`) requires negating one clause at a time — if a struct has 3 `#Check` clauses and you reject-sample `!all_hold`, you rarely isolate each individual failure path, and you can never invert an `Opaque` pure function.
- **Concrete engineering solution:**
  - Lift `Tests.jet:55`'s blanket refusal for structs whose `#Check` constraints are structured `PredicateExpr`s.
  - Perform **per-field domain narrowing before drawing** in `BuildTests.jet`: intersect all single-field `InRange(lo..hi)`, `Ge`/`Gt`/`Le`/`Lt` literal bounds, `StrLen(min..max)`, and `Eq(const)` atoms per field path so the generator draws directly inside the narrowed domain (zero wasted rejections, preserving choice-sequence shrinking in `TestProperty.jet`!).
  - Apply bounded rejection sampling **only** for residual cross-field relational clauses (`.end > .start`) or `Opaque` leaves, surfacing a clear diagnostic naming the un-invertible clause if starvation hits `PROPERTY_REJECT_FACTOR`.
  - Support targeted invalid-case generation (negating one structured clause at a time) only for clauses whose negation narrows to a non-empty draw domain; keep custom user generators for arbitrary `Opaque` invariants.

### Attack 6: Key-Path Error Attribution & Form Validation Integration (`#7008` Seam)
- **Claim attacked:** `#7006 c3` requires "form validation with key-path error locations (proposal item P8)" from `#Check`.
- **Two concrete gaps:**
  1. **Multi-field ambiguity:** On a field (`guests: Int(1..12)` or `#Check(.len() >= 12, "...")` attached to `password`), the error path is unambiguously `.guests` / `.password`. On a struct-level cross-field rule (`#Check(.end > .start, "the stay must end after it starts")`), there are **two** key paths (`.end` and `.start`)! Without an optional `at: .end` parameter (defaulting to the unique referenced key path when exactly 1 path appears, or root/empty path when >1 appear without `at:`), `WebForm` cannot highlight the right field widget!
  2. **Key-path operator ambiguity (shared with `#7008` Attack 3):** Writing `#Check(.end > .start, ...)` and `db.books.where(.price < 20 && .year > 2000)` MUST be lowered by **expected-type predicate lifting** whenever `Predicate<T>` is expected — NOT by overloading `<`, `>`, `==` on `KeyPath<T, V>` — so `e.at == .address.country` continues to return `Bool`.
  3. **Disconnection in `Core/Web/Forms.jet`:** `WebFormTyped<Model>` today tracks string-typed `WebFormActionError` and manual per-field `fn(String) E!` callbacks (`Forms.jet:464-485`). Connecting forms to `#Check` / `Validate` requires `WebFormTyped<Model>` to consume `Model: Validate` (mapping `ValidationError.fields` by `KeyPath` to form field slots) AND run field-scoped `#Check` predicates on `.Blur` without requiring the user to duplicate every rule in `form.validate(.field, with: ...)`.

### Attack 7: Schema Export Gap (`#7006 c3`)
- **Claim attacked:** `#7006 c3` includes "schema export" reading `Predicate`, and Proposal §3.10 lists "JSON Schema, OpenAPI and docs show the rule."
- **Reality on `dev`:** `Schema.jet` and `SchemaCommands.jet` only read/write `.jet/cache/schema/` breaking-change snapshots (`field name: Type`). There is **no** JSON Schema or OpenAPI generator anywhere in `Compiler/` or `Core/`.
- **Risk:** Leaving "schema export" undefined inside `#7006 c3` either silently blocks closure of `#7006` behind a multi-thousand-line OpenAPI/JSON Schema library or encourages a throwaway stub. Ballot Q6 scopes `#7006 c3` cleanly to **reflection metadata (`TypeInfo.predicates()` / `FieldInfo.predicates()`) + `.jet/cache/schema/` constraint lines** (so any breaking constraint tightening is also caught by schema diffing!), while tracking JSON Schema / OpenAPI rendering on a dedicated Core library card.

---

## 5. Steel-Manned Target Architecture (One Mechanism Across All Consumers)

1. **Core `Predicate<T>` type (Prelude / `core.predicate`, consuming `#7008` `KeyPath`):**
   - Produced by Sema whenever an expression using bare `.field` references (or `InlineRange`) appears where `Predicate<T>` is expected (including `#Check(...)`, `Table.where(...)`, and explicit `p: Predicate<Booking> = .end > .start`).
   - Holds both `expr: PredicateExpr` (closed inspectable AST with typed `AnyKeyPath<T>` refs and typed bound values) and `eval: fn(T) -[]> Bool` (native compiled pure evaluator — zero runtime interpreter overhead, I9 parity across O0/O1/O2/comptime/web).
   - Pure effect row `-[]>` enforced by Sema on every predicate expression.
2. **Unified Validation Layer (reconciling `#7006` + `#7066`):**
   - `Validate` trait (`impl T.Validate { validate: fn(self) -[]> ValidationError! }` with `ValidationError{fields: [FieldError]}` — ratified `#7066` `D-VALIDATE-ERRLIST1=B`) is the **single runtime validation entry point** used by `decode<T>`, `WebFormTyped<T>`, and explicit `x.validate()` calls.
   - `FieldChecks<T>` (`FieldChecks.over(x)`, ratified `#7066` `D-VALIDATE-NAME1=A`) handles outside-context and imperative multi-step checks, taking `#7008` `KeyPath` in `at:`.
   - `#Check(pred, "msg", at?: .path)` on a struct or field records the `Predicate<T>` in type metadata AND automatically generates `impl T.Validate` (or prepends its checks to a manual `impl T.Validate`, per Q1) accumulating every failure into `ValidationError`.
   - `InlineRange` (`Int(lo..hi)`) emits the equivalent `InRange(lo, hi)` `PredicateExpr` into type/field metadata so prover, decode, forms, SQL `CHECK`, schema reflection, and testgen all read the exact same constraint.
   - `#Pre`/`#Post` stay on functions/methods; Sema exports their normalized `PredicateExpr` alongside `BodyTree` so `jet prove --lens solver`, `BuildContracts.jet`, and `BuildTests.jet` share one canonical representation where expressible, while keeping full pure-Jet `#Pre`/`#Post` support for multi-argument/post-`result` contracts.

---

## 6. Owner Ballots Required (`NEEDS BALLOT`)

No build commit for `#7006` may start until these six owner gates are resolved on Tower:

### Q1 — Reconciling `#7006` (`#Check`) with Newer Ratified `#7066` (`Validate` Trait + `FieldChecks` + `ValidationError`)
- **Option A (Recommended — Layered Unification):** Keep `#7066`'s ratified `impl T.Validate { validate: fn(self) -[]> ValidationError! }` and `FieldChecks<T>` as the single runtime validation protocol; make `#Check(pred, "msg")` the declarative `Predicate<T>` marker that publishes inspectable metadata (prover/SQL/schema/testgen) AND synthesizes `impl T.Validate` (composing before any manual `impl T.Validate` body). Delete `validate { check(...) }` once across both cards.
- **Option B:** Supersede `#7066`'s `Validate` trait — make `#Check` the sole type-level validation surface (keeping `FieldChecks` only for outside-context validation) and amend `#7066 c2`.

### Q2 — `#Check` Enforcement Semantics (Boundary Validator vs. Sealed Runtime Invariant)
- **Option A (Recommended — Boundary Validator + Sealed Range/Distinct Invariants):** `#Check` on structs runs in `Validate` / `decode` / `WebForm` / `db` writes (accumulating all errors in `ValidationError`); struct literals `T{...}` stay infallible and `^t.field = ...` stays legal. The static prover assumes only sealed `InlineRange` (`Int(lo..hi)`), `distinct Int(lo..hi)`, and `#Pre`/`#Post` (sound under I1).
- **Option B (Strict Runtime Invariant):** `T{...}` and any write to a constrained field check `#Check` at runtime (trapping with `E3005` unless statically proved), allowing the prover to assume `#Check` on every `T` value — requires migrating infallible struct-literal validation tests (including `Examples/Data/Validate.jet`) to separate raw DTOs or fallible constructors.
- **Option C (Fallible Construction):** Structs with `#Check` change literal construction `T{...}` to return `T ValidationError!` (and forbid direct mutation of constrained fields).

### Q3 — `Predicate<T>` Expressiveness Boundary (`Opaque` Fallback vs. Strict Closed Algebra)
- **Option A (Recommended — Closed Algebra + Explicit `Opaque` Leaf):** Any pure `Bool` Jet expression is valid in `#Check` / `Predicate<T>`; subexpressions inside the closed algebra lift to structured `PredicateExpr` nodes, while arbitrary pure calls lift to `PredicateExpr.Opaque(text)` so validation/decode always work and prover/SQL/testgen report explicit `unsupported` / `opaque` boundaries.
- **Option B (Strict Closed Algebra Only):** Refuse non-algebraic expressions in `Predicate<T>` / `#Check` with a registered compile error, routing arbitrary pure checks exclusively to manual `impl T.Validate`.

### Q4 — Multi-Field `#Check` Error Path Attribution (`at:`)
- **Option A (Recommended):** Support optional `at: .field` on `#Check(pred, "msg", at: .end)`. When omitted: a field-attached `#Check` uses that field's path; a struct-level `#Check` referencing exactly one key path attributes to that path; a struct-level `#Check` referencing zero or multiple paths attributes to the root/form-level path (`""`).
- **Option B:** Require explicit `at: .field` whenever a struct-level `#Check` references more than one key path (compile error otherwise).

### Q5 — SQL `WHERE` Pushdown Strictness & `CREATE TABLE ... CHECK(...)` Scope
- **Option A (Recommended — EF Core 3.0 Fail-Closed Pushdown):** `Table.where(pred: Predicate<T>)` requires every node of `pred` to be SQL-translatable (rejecting `Opaque` or unmapped columns with a registered diagnostic/error and directing callers to explicit `.all()!.filter(...)` for in-memory filtering). `CREATE TABLE` emits SQL `CHECK(...)` only for the provably Jet-equivalent fragment over projected scalar columns (handling `NOT NULL` and UTF-8 byte length explicitly).
- **Option B (Permissive Fallback):** Keep `DataFilterSQL.jet`'s silent full-table-scan fallback when a `Predicate<T>` contains non-SQL nodes, reporting pushdown vs per-row in `jet inspect choices`.

### Q6 — Schema Export Scope (`#7006 c3`)
- **Option A (Recommended):** Scope `#7006 c3`'s "schema export" to reflection metadata (`TypeInfo.predicates()` / `FieldInfo.predicates()`) + `.jet/cache/schema/` constraint lines for breaking-change checks; file JSON Schema / OpenAPI export as a separate Core library card consuming `TypeInfo.predicates()`.
- **Option B:** Expand `#7006` to design and ship a full `core.encoding.json_schema` / OpenAPI exporter in the same card.

---

## 7. Binding Cutover List

All items below are binding for `#7006` closure (pending resolution of Ballots Q1–Q6 and `#7008` `KeyPath` landing):

### A. Copies & Legacy Machinery to Delete (Zero Shims, Greenfield Cutover)
1. **Syntax & Parser/Formatter (`validate` / `check` block form):**
   - Remove `"validate"` and `"check"` from `Compiler/JetFoundation/Source/Syntax/Spellings.jet:98-99` and `VALIDATE_CHECK_FN` / `TYPE_VALIDATE` from `Compiler/JetFoundation/Data/Syntax/PackageFiles.jet`.
   - Delete `validate { ... }` parsing in `Compiler/JetParser/Source/Parser/Items.jet:2577-2583`, `StructDef.validate_block` / `validate_span` AST fields, `Markers.jet:496`, `Formatter/Items.jet:112, 160, 2368-2374, 2623-2654, 2795`, `Registration/Items.jet:2027-2028, 4442`, and `Registration/Derives.jet:3278`.
   - Delete `Compiler/JetSema/Source/Sema/Registration/Validate.jet` (`sema_validate_blocks` and bespoke `Validate.over` AST rewrite — superseded by `#Check` + `#7008` `KeyPath` + `#7066` `FieldChecks`).
   - Retire `E0353` and `E0354` (`Compiler/Prelude/Diagnostics.jet:4308, 4330`) and delete their UI snapshots (`Tests/UI/validate_bad_rule_shape.*`, `validate_unknown_field.*`, `validate_over_unknown_field.*`, `validate_impure_rule.*`) in favor of ordinary `#Check` / `Predicate` / `KeyPath` diagnostics.
   - Note: `#Invariant` is **already deleted** (`D-TYPE2-REFINE1`); amend `#7006 c2` wording to record it as already retired and keep `Tests/Cases/RatifiedP14/d_type2_refine1_contract.case` green.
2. **Duplicate SQL Filter Lowering:**
   - Replace `Compiler/JetSema/Source/Sema/Calls/DataFilterSQL.jet`'s bespoke `Query.filter` lambda-AST scraper with shared `PredicateExpr -> SQL` compilation (deleting the duplicated AST walker and keeping `DBPolicySQL.jet` strictly for cross-table `EXISTS` semi-joins).
3. **Duplicate Property-Test Range/Rejection Hacks:**
   - Delete the blanket `validate_span` refusal at `Compiler/JetSema/Source/Sema/Tests.jet:55`.
   - Fix stale syntax hint `Int[0..100]` -> `Int(0..100)` at `Compiler/JetRuntime/Source/TestProperty.jet:374`.

### B. New Canonical Mechanism to Build (Single Source of Truth)
1. **Prelude & Core (`Core/Prelude/`, `Core/Encoding/`):**
   - Define `Predicate<T>` and `PredicateExpr` (consuming `#7008` `KeyPath<T, V>` / `AnyKeyPath<T>`).
   - Register `#Check` in `Compiler/Prelude/Markers.jet` (`sites: [.Type, .Field]`, `repeatable: true`) and `Compiler/JetFoundation/Data/Syntax/Spellings.jet`.
   - Wire `#Check` to synthesize/compose with `#7066`'s `impl T.Validate { validate: fn(self) -[]> ValidationError! }` (per Q1) and expose `Predicate<T>` on reflection (`TypeInfo` / `FieldInfo`).
2. **Sema, Prover, & IR (`Compiler/JetSema/`, `Compiler/JetIR/`, `Compiler/JetCLI/`):**
   - Implement expected-type `Predicate<T>` lifting in Sema (pure `-[]>` check, key-path binding, `PredicateExpr` + compiled `eval` closure).
   - Lower `InlineRange` (`Int(lo..hi)`) into the same `PredicateExpr.InRange` fact so Sema `Contracts.jet`, IR `OptRange.jet`, `ProveObligations.jet` / `ProveSolver.jet`, `SerdeItems.jet`, `Core/DB/`, `Core/Web/Forms.jet`, and `BuildTests.jet` all read one canonical representation.
   - Connect `SerdeItems.jet` decode to `Validate` / `#Check` (preserving `D-VALIDATE1` / `D-VALIDATE-DECODE1` accumulation inside `ValidationError`).
   - Connect `Core/Web/Forms.jet` `WebFormTyped<Model>` to `Model: Validate` + field-scoped `#Check` predicates with `KeyPath` error locations.
   - Connect `Core/DB/DB.jet` `Table.where(Predicate<T>)` (parameterized `WHERE` per Q5) and `table_write` `CREATE TABLE` (`CHECK(...)` for the provably SQL-equivalent fragment).
   - Connect `BuildTests.jet` property generation to structurally narrow field domains from `PredicateExpr` before falling back to bounded rejection sampling.
   - Update `Compiler/JetSema/Source/Sema/Schema.jet` to record `#Check` / range constraints in schema metadata (per Q6).

### C. Migrations, Docs, Tooling & Verification
1. Migrate all 3 examples (`Examples/Data/Validate.jet`, `Examples/Data/Serde/CodecFieldErrors.jet`, `Examples/Serde/JSONUpdate.jet`) and both case fixtures (`GeneratedStructDecodeAccumulatesNestedErrorsAndValidation`, `RedundantFinalReturnSkipsValidateBlock`) to `#Check` / `Validate` / `FieldChecks`.
2. Add a new executable golden example proving one `#Check` + `Int(lo..hi)` rule enforced across decode, forms, `db` `CHECK`/`WHERE`, `jet prove --lens solver`, and property test generation across O0, O1, O2, comptime, and web (where applicable).
3. Add UI snapshots for every new/reworded `#Check` / `Predicate` diagnostic (I4).
4. Update `Docs/Spec/spec.md`, `Docs/Spec/syntax-decisions.md`, `Docs/Spec/Reference/`, and regenerate editor grammars (`jet self devtools grammars`).
5. Run targeted close gate (`AGENTS.md`): feature proofs on all applicable tiers + repo-wide `jet check --keep-going` sweep + `jet test Compiler --profile guards`.
