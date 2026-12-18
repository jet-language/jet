# Design Review: Typed Key Paths (`KeyPath<T, V>`, `.field.sub`)

- **Date:** 2026-12-12
- **Supersedes / updates:** `Docs/Audits/2026-12-05-typed-key-paths-review.md`
- **Base:** `dev@13794c6afef`
- **Scope:** Full mechanism review of typed key paths (`KeyPath<T, V>`, written `.field.sub` where a key path is expected), every place in the tree where a field name of `T` is represented today, cutovers landed since 2026-12-05, copies deleted, remaining ballots, and exact compiler/Core/grammar follow-up patches.

## Verdict

**PASS — Core mechanism, forms/validation integration, comptime/multi-tier/WASM/Secret proofs, and spec/reference documentation are sound and verified; remaining public-API choices and compiler/grammar follow-ups are bounded to explicit ballots (B1–B6) and concrete patch rows (R1, R4).**

What is verified end-to-end on `dev@13794c6afef` + this change:
1. **Type & selector checking:** `KeyPath<T, V>` in `Core/Prelude/Prelude.jet:273` with leading-dot chain checking (`.title`, `.address.city`, enum shared fields `.at`) and explicit `KeyPath<T, V>{.a.b}` construction in `Compiler/JetSema/Source/Sema/Expressions/FieldRefs.jet`. Misspelt/unknown/computed/uppercase/call/non-struct selectors emit registered diagnostics (`E0302`, `E0605`, `E0505`, `E-SUBJECT-CALL`, `E2433`).
2. **Deferred generic-argument inference:** `Compiler/JetSema/Source/Sema/Calls/Direct.jet` settles root type parameters nested inside generic arguments (e.g. `typed_set(^form, .name, "Ada")`), verified by `Tests/UI/key_path_nested_generic_root.jet`.
3. **Reads, writes, composition, and printing:** `value[path]`, `value[.address.zip]` (direct zero-cost field access lowering), `value[path] = v`, `value[path] += delta`, `.get`, `.set`, `.modify`, `.then`, `.name()`, `.segments()`, `Equatable`, and `Display` work identically at compile time (`#run`) and runtime across `-O0`, `-O1`, `-O2`, native builds, and `--target web` (`wasm32-unknown-unknown` under `node`).
4. **Effect soundness & `KeyPath.then` allocation fix (`Core/Prelude/Prelude.jet:257-380`):**
   - Bounded `KeyPathOps` (`reader`, `writer`, `modifier`) and `KeyPath.get`/`set`/`then` to `-[Mem, Time.Wait]>`, eliminating the false `Exec`/`FFI` maximal-effect leak that previously blocked `KeyPath.then` on `--target web` (`wasm32-unknown-unknown`).
   - Simplified `KeyPath.then` `writer` and `modifier` to delegate directly through `get`/`set`, deleting the two per-call `Shared` heap allocations (`vslot`, `fslot`) and nested closure hops noted in §3.2 of the 2026-12-05 review.
5. **Refinement (`#Check`) write soundness:** `Compiler/JetSema/Source/Sema/Expressions/FieldRefs.jet:710-854` and `Compiler/JetSema/Source/Sema/Effects/Checks.jet:6878-6936` refuse `KeyPath` writes (`u[p] = v`, `p.set`, `p.modify`) into any `#Check`-constrained type or transitively `#Check`-constrained nominal (`E2433`), verified by `Tests/UI/E2433_check_keypath_and_nested_writes.jet` and `Tests/UI/E2433_check_keypath_methods.jet`.
6. **Secret isolation:** `Tests/UI/KeyPath/secret_field_refused.jet` proves constructing `KeyPath<Credentials, crypto.Secret>{.token}` is refused at compile time (`Jet.CopyNotSupported`), while `Tests/Cases/KeyPath/key_paths_secret_isolation.case` proves non-secret `KeyPath` reads/writes on structs holding a `core.crypto.Secret` field work cleanly across `-O0`/`-O1`/`-O2` without leaking secret bytes.
7. **Forms & validation cutover (`Core/Web/Forms.jet`, `Core/Encoding/Validate.jet`):**
   - All `WebFormTyped<Model>` field methods (`set`, `set_async_validator`, `validate`, `blur`, `focus`, `errors_at`, `has_error_at`) and all six `typed_*` free functions take `KeyPath<Model, T>` with no string overloads.
   - `FieldChecks.check(holds, at: KeyPath<T, F>, reason)` records canonical dotted paths (e.g. `"ship_to.country"`).
   - `ValidationError` (`Core/Encoding/Validate.jet:31-78`) now provides typed KeyPath queries `errors_at`, `has_error_at`, and `form_errors`, matching `WebFormTyped.errors_at`/`has_error_at` and `WebFormActionError.errors_at`/`has_error_at`/`with_error_at` (`Core/Web/Forms.jet:332-455`).
   - Nested `#Check(..., at: .ship_to.country)` publishes dotted paths through `TypeInfo.predicates()`, validates on `json.decode`, and feeds `web.form` HTML constraint attributes and `errors_at(.ship_to.country)` (`Tests/Run/Web/FormPredicatesAndNestedKeyPaths.jet`, `Tests/Cases/KeyPath/key_paths_validation_and_forms.case`).
8. **Typed database column filters:** `Table.where(rule: ^^Predicate<T>)` (`Core/DB/DB.jet`, `Core/Predicate/Predicate.jet`, `Examples/Data/TableWhere.jet`) already turns leading-dot field comparisons (`.beds >= least && .floor < 3`) into typed SQL `WHERE` filters and fails closed at compile time on non-SQL expressions.

---

## 1. Inventory: Every Place "Field `f` of `T`" Lives Today

| # | Surface | Shape today (`dev@13794c6afef` + this change) | Location | Status |
|---|---|---|---|---|
| 1 | Key path type | `KeyPath<T, V>{priv path_name: String, priv ops: Shared<KeyPathOps<T, V>>}`; ops and `get`/`set`/`then` bounded to `-[Mem, Time.Wait]>` | `Core/Prelude/Prelude.jet:257-425` | Shipped + effect/alloc bug fixed |
| 2 | Selector checking & lowering | `.a.b` where `KeyPath` expected; `u[.a.b]` direct field access; `u[p]` -> `p.get(u)`; `u[p] = v` -> `p.set`; `u[p] += d` -> `p.modify`; `#Check` write refusal `E2433` | `Compiler/JetSema/Source/Sema/Expressions/FieldRefs.jet:95-905` | Shipped |
| 3 | Generic-arg deferred inference | Settles root type parameters nested inside generic arguments (`WebFormTyped<Model>`, `Box<T>`) | `Compiler/JetSema/Source/Sema/Calls/Direct.jet` | Shipped (`Tests/UI/key_path_nested_generic_root.jet`) |
| 4 | Diagnostics | `E0302` (`Jet.UnknownField`), `E0605` (`Jet.PrivateItem`), `E0505` (`Jet.InvalidIndexType`), `E-SUBJECT-CALL` (`Jet.MemberShorthandAsValue`), `E2433` | `Compiler/Prelude/Diagnostics.jet` | Shipped |
| 5 | Form fields (typed methods & free fns) | `WebFormTyped.{set,set_async_validator,validate,blur,focus,errors_at,has_error_at}`, `typed_{set,set_async_validator,blur,validate_field,focus,select_field}` all take `KeyPath<Model, T>` | `Core/Web/Forms.jet:166-455, 959-1260` | Cutover complete |
| 6 | Form action errors | `WebFormActionError.{errors_at,has_error_at,with_error_at}` take `KeyPath<Model, F>`; `action_field_error(error, field_name: String, message)` stays as wire/boundary helper | `Core/Web/Forms.jet:407-455, 877-946` | Typed KeyPath API shipped |
| 7 | Validation checks & error queries | `FieldChecks.check(holds, at: KeyPath<T, F>, reason)`; `ValidationError.{errors_at,has_error_at,form_errors}` | `Core/Encoding/Validate.jet:31-135` | Shipped |
| 8 | Validation error record | `FieldError{path: String, reason: String}` (compiler-owned builtin record; `FieldError.under` compiler-routed) | `Compiler/JetFoundation/Source/Registry/CoreRecordRows.jet:662-663`, `Compiler/JetSema/Source/Sema/Expressions/MethodRoutes.jet:102` | Boundary text; `FieldError.is_at` awaits B3(a1) |
| 9 | App field errors with index steps | `app.field_error(at: String, reason)` checked by `FieldErrors.jet` (`E2813`), supports `tasks[{i}].title` | `Core/App/App.jet`, `Compiler/JetSema/Source/Sema/Calls/FieldErrors.jet` | Separate boundary checker (ballot B3b) |
| 10 | Sorting (lists) | `List.sort_by` / `sort_by_desc` accept `.field` via function shorthand (`fn(T) -> K`), but reject stored `KeyPath<T, V>` values (`Jet.BindingTypeMismatch`) | `Compiler/JetFoundation/Source/Collections.jet:540-541`, `Compiler/JetSema/Source/Sema/Calls/Collections.jet` | Needs B2(A) coercion |
| 11 | Sorting (data queries) | `Query.sort_by(key: ^^fn(T) -[]> String)` | `Core/Data/Data.jet:593` | Covered automatically by B2(A) |
| 12 | Sorting (web tables) | `WebTable.sort_by(name: String)` names rendered UI columns, not struct fields | `Core/Web/Table.jet:227` | Out of scope (rendered column name) |
| 13 | Database query filters | `Table.where(rule: ^^Predicate<T>)` lifts `.price < 20` / `.beds >= least && .floor < 3` into typed SQL `WHERE` | `Core/DB/DB.jet`, `Core/Predicate/Predicate.jet`, `Examples/Data/TableWhere.jet` | Shipped (ballot B6) |
| 14 | Patches (`#Patchable`) | Generates `T.Patch` with `apply`, `diff`, `merge`; no `parse_patch` and no `T.Patch.set(path: KeyPath<T, V>, value: V)` yet | `Core/Encoding/Patchable.jet:51-123` | Needs B5(A) |
| 15 | Migrations (`Migration{ ... }`) | `rename old -> new`, `remove old`, `add f: T = v`, `change f: Old -> New` | `Core/Encoding/Migration.jet:52-120` | Out of scope for `KeyPath` (ballot B4) |
| 16 | Spec & reference docs | Full `KeyPath<T, V>` specification and Core library reference paragraphs (without false zero-cost value claim) | `Docs/Spec/spec.md:1503-1514, 5598-5624`, `Docs/Spec/Reference/core-library.md:104-113, 4300-4325` | Shipped |
| 17 | Editor grammars | `JET_HIGHLIGHT_TYPE_BUILTIN` omits `"KeyPath"` and `"Predicate"` | `Tools/Editors/TreeSitter/grammar.js:22`, `Compiler/JetFoundation/Data/Syntax/Spellings.jet`, `Compiler/JetCLI/Source/CLI/SyntaxDictionaryData.jet` | Needs R4 |

---

## 2. Copies Deleted & Cutovers Landed

| Copy / defect removed | Where | Status |
|---|---|---|
| Six `typed_*` form functions taking `name: String` and `WebFormTyped.set_async_validator(name: String)` | `Core/Web/Forms.jet` | Deleted |
| Empty-name runtime guards on `typed_focus` / `typed_set_async_validator` (impossible with `KeyPath`) | `Core/Web/Forms.jet` | Deleted |
| Per-call `Shared{[W]}` (`vslot`) and `Shared{[fn(^W)]}` (`fslot`) heap allocations and nested indirect closures in `KeyPath.then` | `Core/Prelude/Prelude.jet:351-380` | Deleted in this change |
| Unbounded `KeyPathOps` effect rows that leaked `Exec`/`FFI` into `KeyPath.then` callers | `Core/Prelude/Prelude.jet:257-261, 310-380` | Fixed in this change |
| Manual string matching on `ValidationError.fields` and `WebFormActionError` construction | `Core/Encoding/Validate.jet:31-78`, `Core/Web/Forms.jet:340-455` | Replaced by `errors_at`, `has_error_at`, `form_errors`, `with_error_at` |

---

## 3. Open Owner Ballots

- **B1 (Type name: `KeyPath<T, V>` vs `Path<T, V>`):** `core.files.Path` is used across ~437 files. **Recommendation: Option A** — keep `KeyPath<T, V>` (already shipped across Prelude, Sema, Spec, and Core) and update card/proposal wording.
- **B2 (Stored `KeyPath<T, V>` in function position, e.g. `books.sort_by(p)`):** **Recommendation: Option A** — coerce `KeyPath<T, V>` to `fn(T) -> V` (Swift SE-0249 style) in Sema so `List.sort_by`, `List.sort_by_desc`, `List.map`, `Query.sort_by`, and every function-taking API accept stored key paths with one mechanism.
- **B3 (Validation error locations):**
  - **(a1, recommended):** Keep `FieldError.path: String` as the cross-boundary wire currency; pair the Core `ValidationError.errors_at`/`has_error_at`/`form_errors` + `WebFormTyped`/`WebFormActionError` methods with compiler-routed `FieldError.is_at(path: KeyPath<T, V>) -> Bool`.
  - **(b2, recommended until syntax ballot):** Keep `app.field_error(at: String)` (`FieldErrors.jet`, `E2813`) for indexed paths (`tasks[{i}].title`) until index-step selector syntax is balloted.
- **B4 (Migrations):** **Recommendation: Option A** — out of scope for `KeyPath<T, V>` because `rename old -> new` and `remove old` name removed fields not declared on current `T`.
- **B5 (Patches):** **Recommendation: Option A** — add typed `T.Patch.set<V>(^self, path: KeyPath<T, V>, value: V)` in `Core/Encoding/Patchable.jet` alongside text `parse_patch(path: String, text)` for runtime editor strings.
- **B6 (Database query filters):** **Recommendation: Option A** — record as satisfied by `Predicate<T>` / `Table.where(rule: ^^Predicate<T>)` rather than duplicating query lifting in `KeyPath`.

---

## 4. Exact Follow-Up Patch Plan (Non-Owned Compiler / Core / Grammar Files)

1. **B2(A) — Coerce `KeyPath<T, V>` to `fn(T) -> V` (`sort_by(p)` and all function-taking APIs):**
   - `Compiler/JetSema/Source/Sema/Calls/Collections.jet` (around `SortKey` / `CollectionOp.SortBy` callback checking) and `Compiler/JetSema/Source/Sema/Calls/Checking.jet` (argument assignability / `TFnCoerce`): when an argument has resolved type `core.prelude.KeyPath<T, V>` and the expected parameter type is `fn(T) -> V` (or `CollectionArg.SortKey` with element `T`), synthesize a `fn(root: T) -> V { kp.get(root) }` wrapper (or lower via `TFnCoerce` in `Compiler/JetSema/Source/Sema/Tree.jet:99` + `Compiler/JetIR/`).
2. **B3(a1) — Compiler-routed `FieldError.is_at(path: KeyPath<T, V>) -> Bool`:**
   - `Compiler/JetSema/Source/Sema/Expressions/MethodRoutes.jet:102` (adjacent to `FieldError.under`) and `Compiler/JetSema/Source/Sema/Expressions/Dyn.jet:652`: accept instance method `err.is_at(path)` where `err: FieldError` and `path: KeyPath<T, V>`, lowering to `err.path == path.name()`.
3. **B5(A) — Typed `T.Patch.set` on `#Patchable`:**
   - `Core/Encoding/Patchable.jet:78-94`: generate `set: fn<V>(^self, path: KeyPath<#{patch_base}, V>, value: ^^V)` dispatching on `path.name()` (or generating typed setters per field) alongside `parse_patch(path: String, text: String)`.
4. **R1 — Static hoisting of selector-built `KeyPath` values:**
   - `Compiler/JetSema/Source/Sema/Expressions/FieldRefs.jet:625-646`: hoist `KeyPath` literals constructed from static selectors (no runtime captures) to a per-site module static so evaluating `.address.city` as a value does zero per-call heap allocation, and add a codegen fixture asserting fixed-offset reads for `u[.a.b]` and hoisted `u[p]`.
5. **R4 — Editor grammar `TypeBuiltin` entries:**
   - Add `"KeyPath"` and `"Predicate"` to `Compiler/JetFoundation/Data/Syntax/Spellings.jet` / `Tools/Agent/SyntaxDictionaryRows.jet` and regenerate `Compiler/JetCLI/Source/CLI/SyntaxDictionaryData.jet` and `Tools/Editors/TreeSitter/grammar.js:22` (`JET_HIGHLIGHT_TYPE_BUILTIN`) plus TextMate/Zed grammars.
6. **Rebuild `jet-runtime` (`core.interface`/`core.bodies`/`core.facts`):**
   - Once the compiler/runtime bundle is rebuilt with this change's `Core/Prelude/Prelude.jet`, `Core/Encoding/Validate.jet`, and `Core/Web/Forms.jet`, `Examples/Types/KeyPaths.jet` (including `.then`) also builds cleanly on `--target web` (`wasm32-unknown-unknown`) and user programs immediately see `ValidationError.{errors_at,has_error_at,form_errors}` and `WebFormActionError.{has_error_at,with_error_at}`.
