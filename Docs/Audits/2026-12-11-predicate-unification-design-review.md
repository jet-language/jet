# Design review: one `Predicate` value and `#Check` (`#7006` / P5)

- **Date:** 2026-12-11
- **Card:** `#7006`, criterion 1 — proposal item P5 (*"One `Predicate` value: `#Check` replaces `validate`, `check` and `#Invariant`, and feeds the prover, decode, forms, db filters, schema and tests"*).
- **Audited baseline:** `dev` at commit `7b38e65d166`. Every `file:line` reference and compiler probe below was verified directly against this tree. Line numbers drift over time; the cutover list (§5) is keyed to symbols as well as current line locators.
- **Prior review & process record:** `Docs/Audits/2026-12-03-predicate-check-review.md` (audited at `907b4caaae7`) returned `CONDITIONAL PASS (NEEDS BALLOTS) — DO NOT BUILD AS WRITTEN`. Despite that hold, the `#Check` / `core.predicate` implementation landed across commits `9c6bde84473`, `cbd97a3c3dd`, `dab242f923c`, `a80c7958cf2`, and `85b260101d7` without a passing design review or resolved owner ballots on the open semantics and API gates. This review supersedes the stale pre-build snapshot by attacking the whole mechanism **as actually built on `dev`**, cataloging every remaining duplicate copy, proving active soundness and integration failures on the live compiler, and binding the exact remedial criteria and owner ballots required to close `#7006`.
- **Method:** Read-only code inspection across `Compiler/`, `Core/`, `Examples/`, and `Tests/`, plus live read-only probes with the built `jet` compiler (`jet check`, `jet prove --lens solver`, and `jet run` on scratch probes). Outside peer systems are cited from their primary public documentation.

---

## Verdict

**PASS WITH CONDITIONS (remedial criteria `R1`–`R9` and owner ballots `B1`–`B5`).**

The core unifying mechanism is sound in shape and already replaces two retired forms cleanly:

- `core.predicate` defines one inspectable value (`Predicate<T>{expr: PredicateExpr, holds: fn(T) -[]> Bool}`) and one published-rule record (`PredicateInfo` with `PredicateOrigin`: `Check`, `Range`, `Pre`, `Post`).
- Expected-type compiler lifting (`PredicateLift.jet`) converts a leading-dot pure expression into `Predicate<T>` without overloading `KeyPath` operators.
- `#Check(condition, "message", at?: .field)` generates `impl T.Validate` (reusing `#7066`'s `Validate` / `ValidationError` protocol) and publishes rules to `TTypeDef.predicates` and `TypeInfo.predicates()`.
- Both legacy forms named in P5 (`validate { check(...) }` and `#Invariant`) are already deleted from the parser, formatter, Sema, and diagnostics.

However, `#7006` **cannot close as built**. Adversarial inspection and live probes on `7b38e65d166` uncovered:

1. **Three active I1 soundness breaks in `#Check` refinement:** Sema (`Contracts.jet:1205-1217`) and `jet prove --lens solver` (`ProveObligations.jet:290-314`) trust `#Check` to elide runtime `#Pre` checks and discharge `-[!Panic]>`, yet safe Jet breaks `#Check` via mutable field borrows (`corrupt(^s.idx)`), mutated/shadowed `if`-guard variables, and nested-field writes (`o.inner.age = 5`). Live probes proved both a silently elided `#Pre(s.idx <= 2)` printing `99` and a `-[!Panic]>` function panicking at runtime.
2. **One broken golden example (`Examples/Data/TableWhere.jet:33`):** `jet check Examples/Data/TableWhere.jet` fails with `E2430` (`Jet.PredicateNotSQL: This rule has no SQL condition: least`) because `#WhereSQL` (`Core/DB/DB.jet:2657`) passes `captures: None` to `predicate.lift`, and `predicate.sql_where` (`Core/Predicate/Predicate.jet:1068`) refuses every `.Capture` node. Every `Table.where` call capturing a local variable is currently broken.
3. **One P5 × P8 interaction defect (I8 violation):** Constructing **any** `KeyPath<T, V>` to a `#Check`-constrained field — even a read-only path or `WebFormTyped<Booking>.set(.guest, "Ada")` — fails `jet check` with `E2433` because `FieldRefs.jet:562-583` unconditionally generates an unchecked field-writer lambda.
4. **Surviving duplicate mechanisms, dead plumbing, and semantic drift:** `DataFilterSQL.jet` duplicates AST-to-SQL lowering with silent full-table-scan fallback; `FnBody.predicates` is serialized with zero readers; `OptRange.jet` ignores `TTypeDef.predicates`; `WebFormTyped` ignores `#Check` and `InlineRange`; `PredicateSource.jet` and `Predicate.jet` disagree on string escapes; `DB.jet` `table_checks` drops valid SQL `CHECK` conjuncts and leaves columns nullable; `Predicate.jet` JSON Schema mis-routes `at:` field rules and emits `minLength` on lists; and `Spellings.jet` lacks `#Check` and `Predicate<T>` entries (I7).

Every gap maps to a binding remedial criterion (`R1`–`R9`) or an owner ballot (`B1`–`B5`) in §§4–5.

---

## 1. Strongest Existing Peer Solutions

| Peer system | Primary source | Mechanism | Take for Jet | Refuse for Jet |
|---|---|---|---|---|
| **LiquidHaskell** | [LiquidHaskell Docs](https://ucsd-progsys.github.io/liquidhaskell/), [Refinement Types Tutorial](https://ucsd-progsys.github.io/liquidhaskell-tutorial/) | Attaches SMT-decidable logical refinements (`{v:Int \| 0 <= v}`) to types and function contracts, verified by Z3. | Explicit separation between the decidable logical fragment and opaque host code; explicit `unknown` when outside the fragment. | Allowing arbitrary pure host functions into solver assumptions without soundness bounds. |
| **Dafny** | [Dafny Reference Manual](https://dafny.org/latest/DafnyRef/DafnyRef) | Subset types (`type T = x: Base \| P(x) witness w`) plus `requires`/`ensures`; prover trusts subset predicates across all values of `T`. | Soundness of trusting a type invariant demands preservation across **every** construction, aliasing/borrow, nested mutation, and control-flow update. | Assuming a type invariant in the prover while mutable borrows or stale control-flow guards can violate it. |
| **Swift Foundation `Predicate` / `#Predicate`** | [Apple Developer — `Predicate`](https://developer.apple.com/documentation/foundation/predicate), [`PredicateExpressions`](https://developer.apple.com/documentation/foundation/predicateexpressions) | Compile-time macro lifts a key-path expression into a typed expression AST used by native evaluation and SwiftData SQL pushdown. | Typed, compiler-constructed expression trees with zero runtime source re-parsing and a clear, closed node vocabulary. | Re-lexing and re-parsing serialized text at runtime on every call (what Jet's `Predicate.__lift` does today). |
| **C# Expression Trees & EF Core 3.0+** | [Microsoft Learn — Expression Trees](https://learn.microsoft.com/en-us/dotnet/csharp/advanced-topics/expression-trees/), [EF Core Client vs. Server Evaluation](https://learn.microsoft.com/en-us/ef/core/querying/client-eval) | Expected-type conversion turns a lambda into `Expression<Func<T, bool>>` (inspectable AST + compiled delegate). EF Core 3.0 outlawed silent full-table client fallback for untranslatable `Where` queries. | Expected-type lifting (without overloading `KeyPath` operators) and fail-closed SQL pushdown (`E2430`). | Keeping a second silent-fallback SQL filter path (`DataFilterSQL.jet`) alongside the fail-closed one. |
| **Elixir `Ecto.Changeset` & `Ecto.Query`** | [Hexdocs — `Ecto.Changeset`](https://hexdocs.pm/ecto/Ecto.Changeset.html), [Hexdocs — `Ecto.Query`](https://hexdocs.pm/ecto/Ecto.Query.html) | Separates parameterized SQL query predicates (pinned `^var` bindings) from accumulating multi-field validation with field paths and `check_constraint/3` mapping. | Strict parameterization of captured values (`?` bindings, never interpolated text) and accumulating multi-field `ValidationError`. | Forcing mutually exclusive all-or-nothing separation between declarative field checks and imperative cross-field/contextual validation. |
| **Effect `Schema` (TypeScript)** | [Effect Docs — Schema](https://effect.website/docs/schema/introduction) | One schema value derives decode, encode, JSON Schema, pretty-printing, and `Arbitrary` property-test generators. | Single declaration driving decode, JSON Schema, and property-test generators so constraints cannot drift. | Requiring a hand-written runtime schema object parallel to the static type declaration. |
| **Rust `garde` + `proptest`** | [docs.rs — `garde`](https://docs.rs/garde/latest/garde/), [docs.rs — `proptest`](https://docs.rs/proptest/latest/proptest/) | `garde` derives struct/field validators; `proptest` generates and shrinks inputs via constructive `Strategy` combinators. | Constructive per-field domain narrowing before sampling, preserving shrinking, instead of blind rejection over 64-bit domains. | Rejecting every relational or string-constrained struct out of hand instead of narrowing + bounded residual sampling. |

---

## 2. Live Codebase Inventory (at `dev` `7b38e65d166`)

Every place where a predicate, type invariant, validation check, range constraint, contract, SQL filter, form validation rule, schema rule, or property-test domain lives today:

| # | Fact or operation | Live implementation on `dev` (`7b38e65d166`) | Exact files & symbols |
|---|---|---|---|
| 1 | Core `Predicate<T>` & `PredicateExpr` | Dual representation (`expr: PredicateExpr` flat 20-kind node arena + `holds: fn(T) -[]> Bool`), `PredicateCapture`, `PredicateOrigin` (`Check\|Range\|Pre\|Post`), `PredicateInfo`, runtime text parser `lift`, `sql_where`, `sql_check`, `json_schema_field`, `json_schema_object`, `schema_line`, `int_domain`, `linear_facts`, `linear_rule`, `prove`, `decide`. | `Core/Predicate/Predicate.jet:28-1737`; `Compiler/Prelude/Core.rows:240` |
| 2 | Syntax, markers & diagnostics | `#Pre`, `#Post`, `#Check` declared in Prelude (`#Invariant` and `validate { check(...) }` already deleted). Diagnostics `E2430`–`E2435` registered (`E0353`/`E0354` already deleted). `JetpackConfig.jet` and `SyntaxDictionaryData.jet` list `"Check"`. **Missing** from `Data/Syntax/Spellings.jet`. | `Compiler/Prelude/Markers.jet:114-152`; `Compiler/Prelude/Diagnostics.jet:19740-19890`; `Compiler/JetFoundation/Data/Syntax/JetpackConfig.jet:256`; `Compiler/JetCLI/Source/CLI/SyntaxDictionaryData.jet:220`; `Compiler/JetFoundation/Data/Syntax/Spellings.jet:1-108` |
| 3 | Expected-type lifting & source serializer | Expressions reading a bare `.member` where `Predicate<T>` is expected lower to `Predicate<T>.__lift(source, captures, holds)` via a bindingless loop over `[__jet_subject.copy()]`. Call-rule hook passes `source: String` to `#WhereSQL`. | `Compiler/JetSema/Source/Sema/Expressions/PredicateLift.jet:81-213`; `Compiler/JetSema/Source/Sema/Expressions.jet:1093-1096`; `Compiler/JetSema/Source/Sema/PredicateSource.jet:57-287`; `Compiler/JetSema/Source/Sema/Calls/CheckRules.jet:343, 628` |
| 4 | `#Check` expansion & `Validate` protocol | Expands `#Check` on structs/fields into `impl T.Validate { validate: fn(self) -[]> ValidationError! }` (refusing coexisting written `impl T.Validate` with `E2431`, bad shape `E2432`, unknown `at:` `E0302`). Publishes `SemaCheckRule` -> `TTypeDef.predicates` (with `InlineRange` fields appended as `.Range` rules). Manual checks use `Validate` trait + `FieldChecks<T>` (`at: KeyPath<T, F>`). | `Compiler/JetSema/Source/Sema/Registration/Checks.jet:132-425`; `Compiler/JetSema/Source/Sema/Registration/Items.jet:929-932`; `Compiler/JetSema/Source/Sema/Registration/Checked.jet:3321, 3408`; `Compiler/JetFoundation/Source/Facts/Declarations.jet:184-205, 318`; `Core/Encoding/Validate.jet:25-90` |
| 5 | Decode validation (`Serde`) | Derived `Decode` checks `sema_lazy_struct_validates` and calls `T.validate()`. Still carries the dual `SemaDecodeShape` (`[FieldError]` vs `ValidationError`) transitional bridge (`Examples/Data/Predicates.jet:69-70` still receives `[FieldError]`). | `Compiler/JetSema/Source/Sema/Registration/LazyDerives.jet:1064-1080`; `Compiler/JetSema/Source/Sema/Registration/Derives.jet:2049, 2211`; `Compiler/JetSema/Source/Sema/Expressions/Dyn.jet:65-80`; `Compiler/JetSema/Source/Sema/Registration/Items.jet:1415-1424`; `Compiler/JetSema/Source/Sema/Registration/OwnedTraitContracts.jet:325` |
| 6 | Refinement checker (construction & writes) | Checks `T{...}` literals (`E2434`/`E2435`) and direct `place.field = expr` writes (`E2433`/`E2435`) against `#Check` rules using `core.predicate.prove` and lexical `refinement_guards` from `if` and `switch` arms. | `Compiler/JetSema/Source/Sema/Refinement.jet:1-376`; `Compiler/JetSema/Source/Sema/Expressions/Constructors.jet:862-866`; `Compiler/JetSema/Source/Sema/Statements/Assignments.jet:2347-2349`; `Compiler/JetSema/Source/Sema/Expressions/Control.jet:4050-4052, 4166-4167, 4227`; `Compiler/JetSema/Source/Sema/Statements/Switches.jet:494-502, 759-779` |
| 7 | Function contracts (`#Pre` / `#Post`) & Sema interval prover | Checks `#Pre`/`#Post` clauses, writes `FnBody.predicates` (serialized in `BodyCodec.jet` — **zero readers**). `sema_contract_field_interval` trusts `TTypeDef.predicates` to derive `TIntegerRange`, which feeds `sema_contract_expr_proven` (eliding `#Pre`) and `sema_contract_index_interval` (discharging `-[!Panic]>`). | `Compiler/JetSema/Source/Sema/Contracts.jet:158-170, 1194-1378`; `Compiler/JetSema/Source/Sema/FunctionCheck.jet:1374`; `Compiler/JetFoundation/Source/Facts/Body.jet:794`; `Compiler/JetCodec/Source/BodyCodec.jet:249-260, 347, 1349-1381`; `Compiler/JetIR/Source/BuildContracts.jet` |
| 8 | CLI Presburger solver (`jet prove --lens solver`) | Reads `definition.predicates` via `predicate.linear_facts` for immutable struct parameters (`jet_cli_solver_field_facts`). Reads `function.pre` directly from `BodyTree` (ignores `FnBody.predicates`). | `Compiler/JetCLI/Source/CLI/ProveObligations.jet:261-317`; `Compiler/JetCLI/Source/CLI/ProveSolver.jet` |
| 9 | IR SSA range optimizer | SSA interval widening/narrowing over `Int` and fixed-width words (`[-2^62, 2^62-1]`). **Does not read `TTypeDef.predicates`.** | `Compiler/JetIR/Source/OptRange.jet:1-120` |
| 10 | Database `Table.where`, `Query.filter`, row policies & DDL `CHECK` | `Table.where(Predicate<T>)` guarded by `#WhereSQL` (`E2430`) and `predicate.sql_where`; `table_write` emits SQL `CHECK` via `#run T.reflect().predicates()` and `predicate.sql_check`. **Duplicate:** `DataFilterSQL.jet` lowers `Query.filter(fn(row) ...)` lambdas via a separate AST walker with silent full-table-scan fallback. `DBPolicySQL.jet` handles orthogonal cross-table `EXISTS` semi-joins (`__guard_plan`). | `Core/DB/DB.jet:2649-2681, 2956-2960, 3603-3611, 3685-3704`; `Compiler/JetSema/Source/Sema/Calls/DataFilterSQL.jet:1-340`; `Compiler/JetSema/Source/Sema/Calls/DBPolicySQL.jet` |
| 11 | Web forms | `action_checked<Model: Validate>` and `action_validation(ValidationError)` convert `FieldError.path` strings into `WebFormActionError`. `WebFormTyped<Model>` (`set`, `blur`, `validate`, `submit`) **does not read `#Check`, `Validate`, or `InlineRange`**. | `Core/Web/Forms.jet:418-515, 787-860` |
| 12 | Reflection, schema snapshots & OpenAPI JSON Schema | `TypeInfo.predicates()` folds `TTypeDef.predicates` into `[PredicateInfo]` at compile time (`E0956` if dynamic). `Schema.jet` emits `check <path>: <source>` lines into `.jet/cache/schema/`. `HTTPMount.jet` merges `sema_predicate_json_members` into OpenAPI 3.1/3.2 property and object schemas. | `Compiler/JetSema/Source/Sema/Calls/Reflection.jet:1020-1085`; `Compiler/JetSema/Source/Sema/Schema.jet:18-35, 113-128`; `Compiler/JetSema/Source/Sema/Calls/HTTPMount.jet:2401-2430` |
| 13 | Property test generation | `Tests.jet` admits `#Check` structs only when every rule is single-field `Int` literal bounds (`sema_predicate_bounds_only`); refuses relational rules (`.end > .start`), string rules, and manual `impl Validate`. `BuildTests.jet` narrows `Int`/`Int(lo..hi)` draw bounds via `sema_predicate_int_domain`. No invalid-input synthesis exists. | `Compiler/JetSema/Source/Sema/Tests.jet:38-105`; `Compiler/JetSema/Source/Sema/Refinement.jet:180-221`; `Compiler/JetIR/Source/BuildTests.jet:575, 591-609`; `Compiler/JetRuntime/Source/TestProperty.jet` |

---

## 3. Adversarial Attacks & Verified Findings

### Attack 1 (CRITICAL — I1 Soundness): Safe Jet breaks `#Check` in three live ways while Sema and the solver trust it

- **Claim attacked:** `Refinement.jet:1, 23` states *"a value of a type with `#Check` rules satisfies them wherever it exists... The prover trusts `#Check`"*, and both `Contracts.jet:1205-1217` and `ProveObligations.jet:290-314` use `TTypeDef.predicates` to elide `#Pre` checks and discharge `-[!Panic]>` fixed-list bounds obligations.
- **Finding (three live soundness bypasses reproduced on `7b38e65d166`):**
  1. **Mutable field borrow bypass (`^s.field`):** `Assignments.jet:2347` checks only direct `place.field = expr` assignments. Passing `^s.idx` to a mutating function `corrupt: fn(x: ^Int) { x = 99 }` (or invoking a mutating method on a constrained collection/struct field) is completely unchecked.
     - *Live probe 1 (silently elided `#Pre`):*
       ```jet
       #Check(.idx >= 0 && .idx <= 2, "valid index")
       Slot: struct { idx: Int }
       corrupt: fn(x: ^Int) { x = 99 }
       #Pre(s.idx <= 2, "idx must be <= 2")
       trusted_use: fn(s: Slot) -> Int { s.idx }
       run: fn() { ^s: Slot{idx: 1}; corrupt(^s.idx); print(trusted_use(s)) }
       ```
       `jet check` returned `OK` (0 errors) and `jet run` printed **`99`** — Sema marked `#Pre(s.idx <= 2)` as `TContractDisposition.Proven` and elided the runtime check on a broken value in 100% safe Jet.
     - *Live probe 2 (defeated `-[!Panic]>` and `jet prove`):* With `read_slot: fn(table: [Int#3], s: Slot) -[!Panic]> Int { table[s.idx] }` called on the same corrupted `s`, `jet check` returned `OK` (discharging `-[!Panic]>`), `jet prove --lens solver` returned `RESULT pass`, and `jet run` stopped at runtime with `Jet.ArithmeticOrBoundsFailure: the list has 3 items, so position 99 doesn't exist` inside a `-[!Panic]>` function.
  2. **Stale `if` / `switch` guard after mutation or shadowing:** `Control.jet:4167` pushes the raw AST `ExprNode` of `condition` into `check.context.refinement_guards` for the entire lexical span of the arm, and `Predicate.jet:1502-1508` matches local names by plain unqualified string (`$x`). Neither reassigning `x` nor shadowing `x` inside the arm invalidates the guard.
     - *Live probe:*
       ```jet
       #Check(.age >= 18, "adult")
       Adult: struct { age: Int }
       run: fn() { ^x: 20; if x >= 18 { x = 5; p: Adult{age: x}; print(p.age) } }
       ```
       `jet check` returned `OK` (0 errors) and `jet run` printed **`5`**.
  3. **Nested-field write bypass:** `Assignments.jet:2347` checks `#Check` rules only on `receiver.ty` (the immediate struct holding the field), never on enclosing structs whose `#Check` reads a dotted path (`.inner.age >= 18`).
     - *Live probe:* Decoding `Outer` (`#Check(.inner.age >= 18, "adult")`) via `json.decode<Outer>`, then executing `o.inner.age = 5`, compiled with 0 errors and printed `age=5` followed by `validate failed: adult`. (Meanwhile, `Outer{inner: Inner{age: 20}}` cannot even be constructed with literals because `Predicate.jet:1642` returns `None` for any dotted path in `predicate_substituted`.)
  4. **Additional completeness gaps in `Refinement.jet`:** `Constructors.jet:864` passes only syntactically written `fields` (ignoring field default values, causing false `E2434` on valid defaults); `Control.jet` pushes no negated guard for `else` arms or post-`if !cond { return }` continuations.
- **Consequence:** Direct violation of **I1 (Safety)** and **I3 (Sema owns checks)**. The prover cannot soundly assume `#Check` unless every construction, field borrow, nested write, and guard invalidation preserves it — or `#Check` is explicitly scoped as a boundary validator while the prover trusts only sealed `InlineRange` / `distinct` / `#Pre` / `#Post`.
- **Result:** Ballot **`B1`** + remedial criteria **`R1`** and **`R2`**.

### Attack 2 (CRITICAL — Live Broken Example): `Table.where` refuses every captured variable (`E2430`)

- **Claim attacked:** `Examples/Data/TableWhere.jet:3-5` and `Core/DB/DB.jet:2645-2648` claim `Table.where` pushes captured local names down as SQL `?` parameters.
- **Finding (live compiler failure on `7b38e65d166`):**
  Running `jet check Examples/Data/TableWhere.jet` fails with exit code 1:
  ```text
  Error: Jet.PredicateNotSQL: This rule has no SQL condition: `least`
    --> TableWhere.jet:33:24
      |
   33 |     found: rooms.where(.beds >= least && .floor < 3) !! panic("where")
      |                        ^^^^^^^^^^^^^^^^^^^^^^^^^^^^
   Why: `Table.where` runs its rule in the database, and `least` has no exact SQL form (an unbound capture has no SQL value)
  ```
- **Root cause:** `Core/DB/DB.jet:2657` (`#WhereSQL.check`) calls `predicate.sql_where(predicate.lift(source, "", None), TABLE_ROW_COLUMN)` with `captures: None`. `lift` turns every captured name (`least`) into `PredicateKind.Capture`, and `predicate_sql_operand` (`Core/Predicate/Predicate.jet:1068`) plus `predicate_sql_bool` (`:994`) unconditionally reject `.Capture` with `"an unbound capture has no SQL value"`.
- **Second-order defect in `#WhereSQL`:** Even after adding a compile-time shape check mode that permits `.Capture` placeholders, `sema_predicate_rule_heard` (`PredicateLift.jet:109-116`) passes `#WhereSQL` only the untyped `source: String`. `#WhereSQL` therefore cannot statically detect:
  1. A captured value whose runtime `Dyn` encoding is `DateTime`, `Bytes`, `Array`, or `Object` — which `predicate_capture_node` (`Predicate.jet:842`) turns into `.Opaque` at runtime, causing a runtime `DBError` despite `#WhereSQL` passing at compile time.
  2. A top-level field of `T` that has no projected scalar SQL column (e.g., a nested struct, list, `#Rename`d field, or migrated row type).
- **Result:** Remedial criterion **`R3`**.

### Attack 3 (CRITICAL — I8 Interaction Defect): `KeyPath` cannot address any `#Check`-constrained field, breaking `WebFormTyped`

- **Claim attacked:** `#7006 c3` promises `#Check` feeds *"form validation with key-path error locations (proposal item P8)"*, and `Examples/Data/Predicates.jet` pairs `#Check` with `core.web.forms`.
- **Finding (two live compiler failures on `7b38e65d166`):**
  1. Passing `.age` as a read-only `KeyPath<Adult, Int>` to `read_field: fn<T, V>(value: T, path: KeyPath<T, V>) -> V { value[path] }` fails `jet check`:
     ```text
     Error: Jet.CheckFieldWriteUnproved: Writing `age` may break `Adult`'s check `.age >= 18`
     ```
  2. Calling `form.set(.guest, "Ada")` on `WebFormTyped<Booking>` (using the exact `Booking` struct from `Examples/Data/Predicates.jet:14-20`) fails `jet check`:
     ```text
     Error: Jet.CheckFieldWriteUnproved: Writing `guest` may break `Booking`'s check `.guest.len() > 0`
     ```
- **Root cause:** `FieldRefs.jet:562-608` unconditionally synthesizes a `writer_lambda` (`__kp_root.field = __kp_val.move()`) and a `modifier_lambda` (`__kp_fn(^__kp_root.field)`) inside every `KeyPath<T, V>` value. Sema checks `writer_lambda` through `Assignments.jet:2347`, which rejects any write to a `#Check`-constrained field with `E2433` — even when the caller only reads the path or uses `key_path.name()` for form binding or `FieldChecks.check(..., at: .guest, ...)`. (Conversely, `modifier_lambda` takes `^__kp_root.field`, which would be an unchecked Attack-1 borrow hole if `writer_lambda` did not fail first.)
- **Consequence:** Direct violation of **I8 (One mechanism)** — P5 (`#Check`) and P8 (`KeyPath`) cannot compose on the very `Booking` type that demonstrates P5.
- **Result:** Ballot **`B2`** + remedial criterion **`R4`**.

### Attack 4 (Representation, Runtime Cost & Escape Mismatch): Runtime text re-parsing in `Predicate.__lift`

- **Claim attacked:** `PredicateLift.jet:1-20` and `Predicate.jet:1-26` treat `PredicateExpr` as the single typed structure shared by all consumers.
- **Finding:**
  1. **Runtime lex/parse on every call:** `PredicateLift.jet:121, 145` serializes the already type-checked AST back into text (`sema_predicate_source`), and `Predicate.__lift` (`Predicate.jet:226-228`) lexes and parses that text from scratch at runtime (~515 lines in `Predicate.jet:291-849`). `TypeInfo.predicates()` (`Reflection.jet:1050-1085`) likewise emits `PredicateInfo.of(...)` calls that re-parse source strings at runtime on every invocation. This violates Jet's zero-overhead/peer-floor architecture (and parallels P8's unhoisted `KeyPath` allocation issue).
  2. **Type loss across the text boundary:** Because `PredicateNode` has no type field, downstream consumers guess types from syntax: `predicate_sql_bool` (`Predicate.jet:986`) assumes any bare `.Path` is `Bool`; `json_schema_field` (`Predicate.jet:1258`) assumes any `.Len` is `String.len()` (emitting `minLength`/`maxLength` even when the field is a `[T]` list, where JSON Schema requires `minItems`/`maxItems`).
  3. **Live escape mismatch bug:** `sema_predicate_escape` (`PredicateSource.jet:170`) emits `\r` and `{{`/`}}` escapes, whereas `predicate_tokens` (`Predicate.jet:439, 448-453`) rejects `{`, `}`, and `\r` as `PredicateTokKind.Bad`, collapsing the **entire** predicate into a single `Opaque` leaf whenever any string literal contains a brace or carriage return.
- **Result:** Remedial criterion **`R5`**.

### Attack 5 (SQL `CHECK` Correctness & `DataFilterSQL.jet` Duplicate)

- **Claim attacked:** `#7006 c4` states "`db` table filters and SQL `CHECK` and `WHERE` generation read the same `Predicate` value."
- **Finding (four concrete gaps):**
  1. **Mixed-rule SQL `CHECK` drop bug (`Core/DB/DB.jet:3688-3700`):** `table_checks` filters generated `CHECK` clauses by checking whether every path in `reads[index]` (`rule.expr.paths()` over the **entire** rule) exists in `fields`. If a rule mixes a SQL-translatable conjunct with a non-projected one (e.g. `.end > .start && .address.city == "Oslo"`), `sql_check` correctly emits `CHECK ("jet_row.end" > "jet_row.start")`, yet `table_checks` sees `address.city` in `reads[index]` and drops the entire `CHECK` constraint.
  2. **SQLite `NULL` three-valued logic bypass (`Core/DB/DB.jet:3601-3610`):** `table_write` creates projected columns as `", \"jet_row.{key}\""` with **no `NOT NULL` constraint**. In SQL, `CHECK ("jet_row.seats" >= 1 AND "jet_row.seats" <= 8)` evaluates to `UNKNOWN` (and **passes**) if `"jet_row.seats"` is `NULL`. A raw SQL `INSERT` omitting `"jet_row.seats"` bypasses the `CHECK` constraint silently (`Tests/Cases/DB/TableChecksHoldPublishedRules.fixture/main.jet:35` only tests non-null `start=5, end=4`).
  3. **Duplicate SQL filter lowering with conflicting pushdown contract (`Compiler/JetSema/Source/Sema/Calls/DataFilterSQL.jet:1-340`):** `Query.filter(fn(row) ...)` keeps a separate ~300-line Sema AST walker that re-spells lambdas into placeholder captures for `predicate.sql_where` and **silently falls back to `""` (full-table scan)** whenever a field is `Float`, nested, `#Rename`d, migrated, or uses any method — directly contradicting `Table.where`'s fail-closed EF Core 3.0 contract (`E2430`).
  4. **Table writes do not call `T.validate()`:** `table_write` (`Core/DB/DB.jet:3595-3632`) relies solely on `Refinement.jet` plus partial SQL `CHECK`. Under Attack 1 (or if `B1` chooses Option B), invalid rows with non-SQL `#Check` rules can be written to tables unvalidated.
- **Result:** Ballot **`B3`** + remedial criterion **`R6`**.

### Attack 6 (Consumer Gaps: Dead `FnBody.predicates`, `OptRange`, `WebFormTyped`, OpenAPI, `decode`, Property Testgen & Registry)

- **Claim attacked:** P5 / `#7006 c3–c4` claim one `Predicate` value feeds the prover, decode, forms, db filters, schema export, and test generator across all tiers.
- **Findings (verified on `7b38e65d166`):**
  1. **`FnBody.predicates` is dead write-only data:** `Contracts.jet:1322-1377`, `FunctionCheck.jet:1374`, and `BodyCodec.jet:347` build and serialize `FnBody.predicates` for `#Pre`/`#Post`, but **zero consumers read it** (`ProveObligations.jet:261` reads `function.pre` directly from `BodyTree`; `BuildContracts.jet` and `BuildTests.jet` read `function.pre`/`post`).
  2. **`OptRange.jet` ignores `TTypeDef.predicates`:** IR range optimization (`Compiler/JetIR/Source/OptRange.jet:1-120`) does not seed field loads from `TTypeDef.predicates` (even for sealed `InlineRange` fields).
  3. **`WebFormTyped<Model>` ignores `#Check` and `InlineRange`:** `Core/Web/Forms.jet:418-515, 838-860` only checks `required` and primitive parsing in `blur` / `validate` / `submit`. Only standalone helpers `action_checked` and `action_validation` (`Forms.jet:806-826`) bridge `Validate` to `WebFormActionError`.
  4. **OpenAPI / JSON Schema edge bugs:**
     - `json_schema_field` (`Predicate.jet:1160`) matches rules solely by `rule.path == field`. A struct-level `#Check(.end > .start && .seats >= 2, "...", at: .end)` attaches to `end`, silently dropping `minimum: 2` from `seats`.
     - `HTTPMount.jet:2405-2415` emits JSON Schema properties under `field.symbol.name` instead of the `#Rename` wire key and skips non-public fields (`visibility != 2`) without honoring `#Codable` visibility rules.
  5. **Transitional `decode` failure shape:** `Examples/Data/Predicates.jet:69-70` still manually wraps `json.decode<Booking>`'s `Err(errors: [FieldError])` into `ValidationError{fields: errors}` before calling `forms.action_validation`, because `SemaDecodeShape` (`Dyn.jet:65-80`, `Items.jet:1415-1424`, `OwnedTraitContracts.jet:325`) still bridges the old `[FieldError]` return type alongside `ValidationError`.
  6. **Property testgen refuses P5's own canonical `Booking` struct:** `Tests.jet:88-105` and `Refinement.jet:192-221` admit `#Check` structs **only** when every rule is single-field `Int` literal bounds (`PropertyInputsDrawFromPublishedRules.fixture/relational.jet` explicitly tests refusing `#Check(.end > .start)`). Relational rules, string rules (`.len() > 0`), and invalid-input generation for error paths are all unimplemented.
  7. **Syntax registry (I7) & tier parity (I9):** `Compiler/JetFoundation/Data/Syntax/Spellings.jet` has no entry for `#Check` or `Predicate<T>` lifting. `Schema.jet:126` writes `check` lines into `.jet/cache/schema/` snapshots, but schema-diff regression coverage for tightened `#Check` rules and full O0/O1/O2/comptime/web parity proofs for `Predicates.jet` / `TableWhere.jet` are missing.
- **Result:** Ballot **`B4`** + remedial criteria **`R7`**, **`R8`**, and **`R9`**.

### Attack 7 (Ergonomics & I8 Reconciliation with `#7066`): `E2431` All-or-Nothing Cliff

- **Claim attacked:** `Checks.jet:139-143` refuses any struct with both `#Check` and a written `impl T.Validate` (`E2431`).
- **Finding:** Under `#7066`, `impl T.Validate` is the canonical place for multi-step or imperative checks that cannot be written cleanly as inline `#Check` attributes (or that compute an intermediate value once and check several conditions). Refusing `#Check` beside `impl T.Validate` creates a cliff: adding one imperative check forces deleting **all** `#Check` rules on the struct, immediately losing prover facts, SQL `CHECK` constraints, OpenAPI JSON Schema keywords, and testgen domains for every declarative rule on that type.
- **Result:** Ballot **`B5`**.

---

## 4. Owner Ballots Required

No build commits should finalize `#7006`'s public semantics or close the card until these five owner gates are resolved on Tower:

- **`B1` — `#Check` enforcement and prover trust model (resolves Attack 1 / I1):**
  - **(A) Sealed refinement type (keep current direction, close all soundness holes):** Prohibit mutable borrows (`^s.field`) and mutating methods on `#Check`-constrained fields; check enclosing-struct `#Check` on nested field writes; track `refinement_guards` by symbol ID and invalidate on mutation/shadowing; pair with `B2(A)` for `KeyPath`. Sema and `jet prove` soundly trust `#Check`.
  - **(B) Boundary validator + sealed `InlineRange`/`distinct` invariants:** `#Check` generates `impl T.Validate` (run by `decode`, `WebForm`, `Table.add`/`put`, and `.validate()`); struct literals remain infallible and fields remain freely mutable; delete `E2433`–`E2435` and stop trusting `#Check` (trusting only sealed `InlineRange`, `distinct`, `#Pre`, `#Post`) in `Contracts.jet` and `ProveObligations.jet`. *Lowest friction with `KeyPath`, `WebForm`, and DTO construction.*
  - **(C) Runtime-checked construction and mutation:** Keep prover trust in `#Check`, but lower unproved constructions and constrained field writes to runtime checks (trapping `E3005` or returning `T ValidationError!`) instead of static `E2433`/`E2434` refusals.

- **`B2` — `KeyPath<T, V>` composition with `#Check` (resolves Attack 3 / I8; coupled to `B1`):**
  - **(A) Split read-only `KeyPath<T, V>` from `WritableKeyPath<T, V>`:** `KeyPath<T, V>` omits `writer`/`modifier`, so forms (`WebFormTyped`), reflection, `FieldChecks.at:`, and read-only selectors work on `#Check` structs; `WritableKeyPath<T, V>` rejects `#Check`-constrained fields under `B1(A)`. *Recommended if `B1(A)` is chosen.*
  - **(B) Checked `KeyPath.set` / `modify`:** `KeyPath` writes return `ValidationError!` (or re-run `#Check`) when `T` has `#Check`. *Compatible with `B1(B)` or `B1(C)`.*
  - **(C) Unchanged `KeyPath<T, V>` under `B1(B)`:** Because `B1(B)` does not forbid field writes on `#Check` structs, `KeyPath<T, V>` composes with zero special cases. *Recommended if `B1(B)` is chosen.*

- **`B3` — `Query.filter` vs. `Table.where` SQL pushdown policy (resolves Attack 5):**
  - **(A) Single SQL pushdown path (delete duplicate `DataFilterSQL.jet` walker):** `Table.where(Predicate<T>)` is the one fail-closed SQL pushdown API (`E2430`); `Query.filter(fn(row) ...)` runs in memory (or routes explicitly through `Predicate<T>`), deleting `DataFilterSQL.jet`'s silent-fallback lambda scraper. *Recommended under I8.*
  - **(B) Keep both APIs:** Keep `Table.where(Predicate<T>)` fail-closed and `Query.filter(fn(row) ...)` best-effort SQL pushdown in `DataFilterSQL.jet`, documenting both contracts.

- **`B4` — Property testgen scope for `#7006 c4` (resolves Attack 6.6):**
  - **(A) Full P5 generator:** Extend `Tests.jet` + `BuildTests.jet` to narrow `String` length/affix domains, apply bounded rejection sampling for relational `#Check` rules (so `Booking`'s `.end > .start` generates), and synthesize single-clause-negated invalid values for error-path tests. *Recommended.*
  - **(B) Narrow `c4` to shipped single-field `Int` bounds:** Accept single-field `Int`/`Int(lo..hi)` narrowing as `c4` and move relational, string, and invalid-input generators to a dedicated follow-up card.

- **`B5` — `#Check` beside a written `impl T.Validate` (`E2431`, resolves Attack 7):**
  - **(A) Keep `E2431` (current rule):** One struct uses either `#Check` or a written `impl T.Validate`, never both.
  - **(B) Compose `#Check` before written `impl T.Validate`:** Run generated `#Check` checks first and append any `FieldError`s from the written `validate` body into one `ValidationError`, retiring `E2431` so declarative metadata is never lost when adding an imperative rule. *Recommended.*

---

## 5. Binding Cutover List & Copies Deleted

### 5.1 Already deleted on `dev` (`7b38e65d166`, verified absent)

- `#Invariant` marker (retired under `D-TYPE2-REFINE1`; guarded by `Tests/Cases/RatifiedP14/d_type2_refine1_contract.case`).
- `validate { check(...) }` struct syntax, parser/formatter branches, `Compiler/JetSema/Source/Sema/Registration/Validate.jet`, and legacy diagnostics `E0353` and `E0354`.
- `FieldRef<Model, T>` (unified onto `KeyPath<T, V>`).

### 5.2 Remaining duplicate copies and bridges to delete

| Copy / bridge | Location | Deleted by |
|---|---|---|
| Duplicate `Query.filter` lambda-to-SQL AST walker with silent full-table-scan fallback | `Compiler/JetSema/Source/Sema/Calls/DataFilterSQL.jet:108-338` (`sema_data_filter_sql`, `sema_data_filter_spell`, `sema_data_filter_compare`) | `B3(A)` |
| Transitional `SemaDecodeShape` `[FieldError]` vs `ValidationError` dual return bridge | `Compiler/JetSema/Source/Sema/Expressions/Dyn.jet:65-80`, `Registration/Items.jet:1415-1424`, `Registration/OwnedTraitContracts.jet:325`, `Registration/Derives.jet:2049, 2211` | `R8` (with `#7066`) |
| Runtime string re-lexing/re-parsing for compiler-lifted `Predicate<T>` and `TypeInfo.predicates()` | `PredicateLift.jet:121-145` & `Reflection.jet:1071-1085` emitting text for `Predicate.jet:226, 274` `lift(...)` | `R5` |
| Write-only `FnBody.predicates` serialization (if not wired to `ProveObligations.jet` / function reflection) | `Body.jet:794`, `Contracts.jet:1322-1377`, `FunctionCheck.jet:1374`, `BodyCodec.jet:347` | `R7` |
| `E2431` refusal of `#Check` + `impl T.Validate` (if `B5(B)` is chosen) | `Compiler/JetSema/Source/Sema/Registration/Checks.jet:139-143`, `Compiler/Prelude/Diagnostics.jet:19770-19790`, `Tests/UI/E2431_check_beside_written_validate.*` | `B5(B)` |
| `Refinement.jet` construction/write refusals `E2433`–`E2435` and `#Check` prover trust (only if `B1(B)` is chosen) | `Compiler/JetSema/Source/Sema/Refinement.jet:223-376`, `Diagnostics.jet:19822-19890`, `Contracts.jet:1205-1209` (`#Check` rows), `ProveObligations.jet:290-314` (`#Check` rows) | `B1(B)` |

### 5.3 Binding remedial criteria (`R1`–`R9`)

- **`R1` — Close `#Check` mutation & aliasing soundness holes (I1, per `B1`):**
  - Under `B1(A)`: forbid mutable borrows (`^s.field`) and mutating method calls on any `#Check`-constrained field, check enclosing-struct `#Check` rules on nested writes (`o.inner.age = 5`), and add UI + case regressions proving neither `#Pre` elision nor `-[!Panic]>` bounds discharge can be defeated in safe Jet.
  - Under `B1(B)`: restrict `Contracts.jet:1205-1209` and `ProveObligations.jet:290-314` to sealed `InlineRange` (`PredicateOrigin.Range`), `distinct`, `#Pre`, and `#Post`, and run `T.validate()` in `table_write` (`Core/DB/DB.jet:3595`).
- **`R2` — Fix control-flow guard tracking and defaults (`Refinement.jet`, `Control.jet`, `Switches.jet`, `Constructors.jet`, under `B1(A)`):**
  - Key `refinement_guards` to binding symbol IDs and invalidate any guard naming a variable that is mutated or shadowed before the checked construction/write.
  - Include struct field default expressions in `sema_refinement_check_construction` and propagate negated guards into `else` arms and after diverging `if !cond { return }` guards.
- **`R3` — Fix `Table.where` captured variables (`#WhereSQL`, `DB.jet:2657`, `Predicate.jet:994, 1068`):**
  - Support compile-time SQL-shape checking with `.Capture` placeholders while verifying that each captured expression's type encodes to a SQL scalar (`Int`, `Float`, `Bool`, `String`, `Option` thereof) and each referenced field is a projected top-level scalar column of `T`.
  - Verify `Examples/Data/TableWhere.jet` passes `jet check` and runs green on O0, O1, and O2, plus UI tests for rejected non-scalar captures and non-projected fields (`E2430`).
- **`R4` — Fix `KeyPath` × `#Check` composition (`FieldRefs.jet:562-608`, per `B2`):**
  - Ensure `read_field(p, .age)`, `FieldChecks.over(v).check(..., at: .field, ...)`, and `WebFormTyped<Booking>.set(.guest, "Ada")` compile and run cleanly on `#Check` structs without spurious `E2433` or unchecked `modifier_lambda` holes.
- **`R5` — Fix escape parity and eliminate runtime text re-parsing for compiler-lifted predicates:**
  - Align `PredicateSource.jet:170` (`\r`, `{{`, `}}`) with `Predicate.jet:439, 448-453` so string literals with braces or carriage returns never silently collapse a predicate to `Opaque`.
  - Carry field/node value kinds (`Int`, `Float`, `Bool`, `String`, `List`) in `PredicateNode` (or emit `PredicateExpr` nodes statically from Sema) so compiler-lifted `Predicate<T>` and `TypeInfo.predicates()` do not re-lex/re-parse strings at runtime and consumers stop guessing `Bool` / `String` from syntax.
- **`R6` — Fix SQL `CHECK` conjunct filtering and `NULL` safety (`Core/DB/DB.jet:3601-3611, 3685-3704`):**
  - Check column presence in `table_checks` against only the paths referenced by the conjuncts kept by `sql_check`, never dropped conjuncts.
  - Emit `NOT NULL` on non-optional projected columns (or explicit `IS NOT NULL` in `CHECK`) so raw SQL `NULL` inserts cannot bypass `CHECK` under SQL three-valued logic; add a regression case to `TableChecksHoldPublishedRules`.
- **`R7` — Close prover and IR consumer plumbing:**
  - Either consume `FnBody.predicates` in `ProveObligations.jet` (and expose function contract rules via reflection) or delete the dead field and its `BodyCodec` rows.
  - Feed sealed `InlineRange` (and trusted `TTypeDef.predicates` under `B1(A)`) field bounds into `Compiler/JetIR/Source/OptRange.jet` so SSA range optimization reads the same facts.
- **`R8` — Close Web forms, OpenAPI JSON Schema, and `decode` integration:**
  - Wire `WebFormTyped<Model>` (`Core/Web/Forms.jet`) to run `Model`'s `#Check` / `Validate` and `InlineRange` constraints during `blur` / `validate` / `submit`, attributing errors by `KeyPath`.
  - Fix `Predicate.jet:1160` (extract per-field JSON Schema keywords by each conjunct's referenced field path rather than only `rule.path`), emit `minItems`/`maxItems` for list `.len()` instead of `minLength`/`maxLength`, and use `#Rename` wire keys in `HTTPMount.jet:2411`.
  - Remove the transitional `SemaDecodeShape` `[FieldError]` bridge in coordination with `#7066` so `json.decode<Booking>` returns `ValidationError` directly into `forms.action_validation`.
- **`R9` — Syntax registry, schema-diff tests, and cross-tier verification (I4, I5, I7, I9):**
  - Register `#Check` and expected-type `Predicate<T>` lifting in `Compiler/JetFoundation/Data/Syntax/Spellings.jet`.
  - Add a schema-snapshot diff test proving a tightened `#Check` rule is caught as a breaking schema change.
  - Prove `Examples/Data/Predicates.jet` and `Examples/Data/TableWhere.jet` across O0, O1, O2, comptime, and web (where applicable), with UI snapshots for every added or updated diagnostic, plus the repo-wide `jet check --keep-going` and `jet test Compiler --profile guards` close gate.
