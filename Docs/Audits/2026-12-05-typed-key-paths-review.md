# Design review: typed key paths, `Path<T, V>` written `.field.sub` where one is expected (#7008 / P8)

- **Date:** 2026-12-05
- **Card:** #7008, criterion 1. The source is proposal item P8 ("typed key paths") in `Docs/Proposals/2026-11-24-greenfield-language.md`. That file is on master and not in this tree. Its examples are `books.sort_by(.title)`, `text_field("City", user, .address.city)`, `e.at == .address.country`, `history.set(doc, .title, "Draft 2")` and `db.books.where(.price < 20nzd)`, and it claims "a path costs nothing at run time; compiles to field offsets".
- **Base:** commit `f73530c55ea`, the a0.0.47 candidate tree (2026-12-05). Every `file:line` below was read from that tree. Line numbers drift: the cutover list (§6) is keyed to symbols, and its line numbers are only locators.
- **Settled inputs:**
  - The owner approved P8 on 2026-11-25.
  - **D-FORM-FIELD1=A** (2026-11-24): a form names a field one way, by a typed field value. It was ratified as `FieldRef<Model, T>`. FieldRef was later folded into `KeyPath` (efb8e1622f6).
  - **D-REFLECT-EDIT1=A:** `#Patchable` values get `parse_patch(path: String, text)`, for editor text. It is unbuilt.
  - **D-MIGRATION-SHAPE1=C:** the `Migration{ … }` DSL with `rename old -> new`.
  - **D-VALIDATE-ERRLIST1=B:** a failed validation is one `ValidationError` carrying every `FieldError`.
  - **#7006** (Predicate) is accepted. Its audit is `2026-12-03-predicate-check-review.md`.
- **Method:**
  - Read-only, apart from the forms cutover in §6.1, which this review authorises and which ships with it.
  - Counts come from `git grep` over the base tree.
  - One probe was run with the b22 compiler (`lightcheck.sh`), quoted where used. Nothing was timed, so every cost statement is structural and marked unmeasured.
  - Outside sources are cited by their public documentation and were not re-fetched.

## Verdict

**PASS with conditions.** P8's mechanism is built and sound:
- a compiler-built, typed field path;
- a leading-dot selector checked against the field chain where a path is expected;
- `value[path]` reads and writes;
- the path prints its field names.

The build has two faults: its name, and its cost claim. Several of P8's consumers still name fields by text.

The build may continue only when both of these hold:
1. **B1** (the name) is ratified, or the card's wording is changed to say `KeyPath`.
2. The §6.1 forms cutover lands in the same change as this review. It is the only consumer cutover this review can bind without a ballot.

Every other consumer (sort, validation locations, patches, migrations) has an open public-API choice. Each is a ballot in §5, not a row to build now.

**Process defect, recorded.** The type was built before any review passed:
- 296d500ef6f, then efb8e1622f6, "core,sema: delete FieldRef and unify typed field paths onto KeyPath<T, V>".
- The two reviews at the time were:
  - `2026-11-26-typed-key-paths-review.md`, verdict NEEDS BALLOT, with an open naming question;
  - `2026-11-27-typed-key-paths-implementation-review.md`, which called itself "READY TO BUILD" with no ballot ratified.
- Both were deleted in e72c67bac93 (2026-12-01) as "unreferenced OBE audits".

The naming question they raised was never put to the owner. This review re-raises it as B1. The rule it breaks is the repo's own: a design review must be in `Docs/Audits` and pass before any build commit.

## 1. Strongest existing solutions

| System | Shape | What Jet should take | What Jet should refuse |
|---|---|---|---|
| Swift `KeyPath<Root, Value>` / `WritableKeyPath` (SE-0161), key-path-as-function (SE-0249) | `\.address.city` is a value. `root[keyPath: p]` reads and writes. A key path literal is accepted where `(Root) -> Value` is expected. | Read/write split by type; key path where a function is expected (B2). | A class hierarchy of path kinds (`PartialKeyPath`, `AnyKeyPath`). Jet has one generic type. |
| Kotlin `KProperty1<T, V>` | `User::name` is a property reference. `sortedBy(User::name)` works because a property reference is a function. | The same coercion as Swift's SE-0249. | Reflection-backed references. They need a runtime type system Jet lacks. |
| C++ pointer-to-member `V T::*` | `&User::name` is an offset. `u.*p` reads it. Zero cost, no composition. | The zero-cost lowering for a statically known path. | No composition and no name: the type can't print itself, and P8 needs both. |
| Rust `offset_of!` plus closures | No first-class path. Libraries such as `lens-rs` build paths from closures. | Nothing. | Closure-pair lenses as the only representation. That is what Jet's `KeyPath` is today (§3.2). |
| Haskell lenses (`lens`, `optics`) | `Lens s a` composes with `.`. There are traversals, prisms and index steps. | Composition (`then`) and index steps as a later kind (B3). | Van Laarhoven encoding and operator soup. |
| C# expression trees / LINQ | `x => x.Price < 20` is a lambda the compiler hands over as a syntax tree, which an ORM turns into SQL. | The path-to-column idea for queries. Jet's `Predicate<T>` (#7006) already does it (§3.8). | Untyped expression trees at run time. |

The common lesson: every mature system has one path value that is typed by root and leaf, composes, and converts to a function where a function is expected. None keeps a second, textual way to name a field next to it. That second way is P8's target.

## 2. Inventory: every place the fact "this names field `f` of `T`" lives

| # | Place | Shape today | File |
|---|---|---|---|
| 1 | The path type | `KeyPath<T, V>{priv path_name: String, priv ops: Shared<KeyPathOps<T, V>>}` with name, segments, get, set, modify, then, `Equatable` (by name), `Display` | `Core/Prelude/Prelude.jet:257-420` |
| 2 | Selector checking and lowering | `.a.b` where a `KeyPath` is expected: checked, built as a `KeyPath` value. `u[.a.b]` lowers to a direct field access. `u[p]` lowers to `p.get(u)`. A root mismatch is E0505. | `Compiler/JetSema/Source/Sema/Expressions/FieldRefs.jet` |
| 3 | Inference for a selector argument | Deferred until another argument settles the root | `Compiler/JetSema/Source/Sema/Calls/Direct.jet` `sema_call_collect_inference_facts` |
| 4 | Diagnostics | E0302 `Jet.UnknownField`, E0605, E-SUBJECT-CALL | `Compiler/Prelude/Diagnostics.jet` |
| 5 | Form fields, typed methods | `WebFormTyped.set/validate/blur/focus(key_path: KeyPath<Model, T>)` | `Core/Web/Forms.jet` |
| 6 | Form fields, exported free functions | `typed_set`, `typed_set_async_validator`, `typed_blur`, `typed_validate_field`, `typed_focus`, `typed_select_field`, each with `name: String`; `set_async_validator(name: String)` | `Core/Web/Forms.jet` |
| 7 | Validation checks | `FieldChecks.check(at: KeyPath<T, F>)` records `FieldError{path: at.name()}` | `Core/Encoding/Validate.jet:64` |
| 8 | Validation error location | `FieldError{path: String, reason}`, a compiler-owned record | `Compiler/.../CoreRecordRows.jet:663` |
| 9 | App field errors | `app.field_error(at: String, reason)`, checked by a second checker, E2813 `FieldErrorPathUnknown`. It accepts `[n]` index steps (`tasks[{index}].title`). | `Core/App/App.jet:586`, `Compiler/JetSema/Source/Sema/Calls/FieldErrors.jet` |
| 10 | Form action errors | `action_field_error(error, field_name: String, message)` and `action_validation`, which copy `FieldError.path` | `Core/Web/Forms.jet` |
| 11 | Sorting, lists | `sort_by` is a compiler builtin taking `fn(T) -> K`. `.when` works through the function shorthand. | `Compiler/JetFoundation/Source/Collections.jet:526` |
| 12 | Sorting, data queries | `Query.sort_by(key: fn(T) -> String)` | `Core/Data/Data.jet:591` |
| 13 | Sorting, web tables | `WebTable.sort_by(name: String)`. These are column names, not fields. | `Core/Web/Table.jet:227` |
| 14 | Queries | `#WhereSQL where(rule: ^^Predicate<T>)`. `PredicateNode.Path` holds the path as text. | `Core/DB/DB.jet:~2688`, `Core/Predicate/Predicate.jet` |
| 15 | Query lambdas | `Query.filter` lambdas lowered to SQL | `Compiler/JetSema/Source/Sema/Calls/DataFilterSQL.jet` |
| 16 | Patches | `#Patchable` generates `T.Patch` with apply/diff/merge. It has no path API. | `Core/Encoding/Patchable.jet` |
| 17 | Migrations | `Migration{ record T; rename old -> new; add …; remove …; change … }` | `Core/Encoding/Migration.jet`, `Compiler/JetSema/Source/Sema/Migrations.jet` |

## 3. Attacks

### 3.1 The name `Path` collides

- **Claim attacked:** c2 says "Core adds `Path<T, V>`".
- **Finding:** `core.files.Path` (`Core/Files/Path.jet:27`) is the file-system path, used in about 437 files. `Core/Compiler/Lang.jet:153` declares another `Path`.
- **Consequence:** a prelude `Path<T, V>` would shadow or clash with the file path in every module that imports `core.files`. The tree already ships `KeyPath`, which is Swift's name for the same thing.
- **Result:** ballot **B1**.

### 3.2 "Costs nothing at run time; compiles to field offsets" is false for a path value

- **Claim attacked:** P8's cost sentence.
- **Finding:**
  - `u[.a.b]` with a written selector lowers to a direct field access. That part holds.
  - A selector used as a value (`form.set(.name, …)`, `read_field(user, .age)`) builds a `KeyPath` at run time: a `String` name plus `JetShared::new(KeyPathOps{reader, writer, modifier})` (`FieldRefs.jet:620-622`). That is one heap cell and three closures per evaluation [INFERENCE: read from the lowering, not measured].
  - `then` builds a further `Shared` cell, and its writer and modifier each allocate a `Shared` slot per call (`Prelude.jet` `then`).
  - `u[p]` on a stored path is an indirect closure call, not an offset.
- **Consequence:** the doc and spec may not repeat "costs nothing". Either the claim is proved for the cases it covers, or it is narrowed.
- **Result:** row **R1**: hoist each selector's `KeyPath` to a static once per site, and prove with a codegen fixture that `u[.a.b]` and a hoisted `u[p]` read at a fixed offset. Until then, spec text says "a written path reads like a field access; a path value is a small shared object".

### 3.3 A stored path does not sort

- **Claim attacked:** c4, "`sort_by` … takes Path values".
- **Finding:**
  - `books.sort_by(.when)` works, but through the function shorthand, not through `KeyPath`.
  - A stored path fails. b22 probe: `books.sort_by(p)` with `p: KeyPath<Book, String>` gives `Jet.BindingTypeMismatch: This needs fn(Book), but the value is KeyPath<Book, String>`.
  - `Query.sort_by` takes a `fn(T) -> String`. `WebTable.sort_by` takes a column name, which is a different fact (a rendered column, not a field) and stays out of scope.
- **Result:** ballot **B2**.

### 3.4 A validation error's location is text, and `e.at == .address.country` cannot be written

- **Claim attacked:** c4, "validation error locations … take Path values", and P8's `e.at == .address.country`.
- **Finding:**
  - `FieldError.path` is a `String`. `FieldChecks.check(at:)` takes a `KeyPath` and flattens it with `name()`.
  - `FieldError` is not generic over the root, so it cannot hold a `KeyPath<T, V>`. A validation error crosses wire and form boundaries as text (#7005's boundary review keeps `FieldError` as the shared failure currency).
  - The comparison P8 writes needs a typed root at the comparison site.
- **Result:** ballot **B3**.

### 3.5 A second field-path checker with index steps

- **Finding:**
  - `app.field_error(at: String, …)` is checked by its own sema pass (`FieldErrors.jet`, E2813). It accepts `[n]` index steps, which `KeyPath` cannot express.
  - So the same fact, "this names a field of the model", has two checkers, two diagnostics (E0302, E2813) and two grammars.
- **Consequence:** either `KeyPath` gains index steps and `field_error` takes one, which deletes `FieldErrors.jet` and E2813, or the string form stays as the documented text boundary.
- **Result:** ballot **B3**, part (b).

### 3.6 Migrations name fields that no longer exist

- **Claim attacked:** c4, "migrations take Path values".
- **Finding:** a migration's `rename old -> new` and `remove f` name fields of the old shape, which the current type no longer declares. `KeyPath<T, V>` can only name fields `T` has. Only `add f` and the new side of `rename` and `change` name current fields. #7003 plans `#Migration`.
- **Result:** ballot **B4**.

### 3.7 Patches come from runtime text

- **Claim attacked:** c4, "value patches (D-REFLECT-EDIT1, a dotted string today)", and P8's `history.set(doc, .title, "Draft 2")`.
- **Finding:**
  - D-REFLECT-EDIT1=A ratified `parse_patch(path: String, text)` because the path comes from an editor at run time, and a `KeyPath` is compiler-built only ("no text becomes a `KeyPath`", `Prelude.jet`).
  - Neither API exists yet: `#Patchable` has no path entry point, and there is no `history.set`.
- **Result:** ballot **B5**.

### 3.8 Typed query filters already exist as `Predicate`

- **Claim attacked:** c5.
- **Finding:**
  - `db` `where(rule: ^^Predicate<T>)` lifts `.beds >= least && .floor < 3` to a typed predicate and renders SQL (`Examples/Data/TableWhere.jet:33`, `Predicate.sql_where`).
  - The leaf is a typed field selector; the node keeps its path as text, because SQL needs the column name.
- **Consequence:** c5's behaviour exists, built by #7006, not by `Path`. A second mechanism here would be a copy.
- **Result:** ballot **B6**: record c5 as met by #7006's mechanism, or move it to #7006.

### 3.9 Tiers, compile time and secrets are unproved

- **Finding:**
  - `Examples/Types/KeyPaths.{jet,out}` is the example. No fixture proves it at each optimisation tier, at compile time, or under the native-app and wasm targets.
  - It is also unchecked whether a path into a `#Secret` field leaks through `name()` or `Display`. The name is not the value, so no leak is expected [INFERENCE], but it is not tested.
- **Result:** rows **R2** and **R3**.

### 3.10 Generic inference of a selector argument is incomplete

- **Finding:**
  - A selector argument whose root another argument settles through a generic type failed. Example: `typed_set(form, .name, …)` with `form: ^WebFormTyped<Model>`.
  - b22 probe: "`.jet` names no field: `Model` has no stored fields this code knows".
  - The deferred-selector pass matched only a bare type parameter (`root: T`), not a parameter nested in a generic (`WebFormTyped<Model>`, `Box<T>`).
- **Result:** fixed with this review (§6.1), with UI fixture `Tests/UI/key_path_nested_generic_root.jet`.

## 4. Copies the cutover deletes

| Copy | Deleted by |
|---|---|
| The six `typed_*` free functions taking `name: String`, and `set_async_validator(name: String)` | §6.1 (now) |
| The method-to-function `key_path.name()` hop in `WebFormTyped` | §6.1 (now) |
| The empty-name guards in `typed_focus` / `typed_set_async_validator` (a `KeyPath` name is never empty) | §6.1 (now) |
| `FieldErrors.jet` and E2813, if B3(b) picks index steps | B3 |
| `Query.sort_by(key: fn(T) -> String)` string-only key, if B2 picks path coercion | B2 |

## 5. Ballots

- **B1. Name.** c2 says `Path<T, V>`, which collides with `core.files.Path`. Options:
  - (A) Keep `KeyPath<T, V>`, which is shipped, and reword c2/P8. *Recommended.*
  - (B) Rename to `Path<T, V>` and rename the file path type. This touches about 437 files.
  - (C) Rename to `FieldPath<T, V>`.
- **B2. Stored paths where a function is expected.** Options:
  - (A) A `KeyPath<T, V>` is accepted where `fn(T) -> V` is expected, as in Swift SE-0249. That covers `sort_by`, `map`, `Query.sort_by` and every other function-taking API at once. *Recommended.*
  - (B) Add `KeyPath` overloads to each sorting API.
  - (C) Leave stored paths out. Written selectors already work through the function shorthand.
- **B3. Validation error locations.** Options:
  - (a1) Keep `FieldError.path: String` as the boundary text, and add `FieldError.is_at(path: KeyPath<T, V>) -> Bool`, so `e.is_at(.address.country)` is typed. *Recommended.*
  - (a2) Make `FieldError` generic over the root.
  - (b1) `KeyPath` gains index steps (`.tasks[i].title`), and `app.field_error` takes a `KeyPath`. This deletes `FieldErrors.jet` and E2813. It needs a syntax ballot for an index step in a selector.
  - (b2) Keep `app.field_error(at: String)` as the one text form, documented as the boundary. *Recommended until (b1) has a syntax ballot.*
- **B4. Migrations.** Options:
  - (A) Out of P8's scope. Old names are not fields of `T`. *Recommended.*
  - (B) Only the current-name side (`add`, the new side of `rename`/`change`) takes a selector, with old names left as text.
- **B5. Patches and history.** Options:
  - (A) Keep D-REFLECT-EDIT1=A (`parse_patch(path: String, text)`) for editor text, and add a typed `T.Patch.set(path: KeyPath<T, V>, value: V)` for code. *Recommended.*
  - (B) Text only, as ratified. P8's `history.set(doc, .title, …)` example is dropped.
- **B6. Query filters (c5).** Options:
  - (A) Record c5 as met by #7006's `Predicate` lift. *Recommended.*
  - (B) Move c5 to #7006 and close it there.

## 6. Binding cutover

### 6.1 Built with this review: forms name a field one way (D-FORM-FIELD1=A)

- `Core/Web/Forms.jet`:
  - `WebFormTyped.set_async_validator` takes `key_path: KeyPath<Model, T>`.
  - `typed_set`, `typed_set_async_validator`, `typed_blur`, `typed_validate_field`, `typed_focus` and `typed_select_field` take `key_path: KeyPath<Model, T>` in place of `name: String`.
  - The typed methods pass the path through. The doc examples use `.name`.
  - There are no string overloads and no aliases.
- `Compiler/JetSema/Source/Sema/Calls/Direct.jet`: the deferred-selector pass binds type parameters nested in a generic argument (§3.10).
- Callers migrated:
  - `Examples/Apps/Web/StateSurface.jet`;
  - `Tests/Cases/Callbacks/CompilerTypedCallbackFailure.fixture/main.jet`;
  - the nine conformance files under `Tests/Conformance/Corpus/Core/Web/Forms/` (`chain_render`, `form_set_async_validator`, `typed_set`, `typed_blur`, `typed_focus`, `typed_select_field`, `typed_set_async_validator`, `typed_validate_field`, `typed_validation_render`).
- `Compiler/JetParser/Tests/Formatter/Entry.jet` holds the same calls as formatter input text. It is not type-checked and stays.

### 6.2 After the ballots

| Ballot | Cutover |
|---|---|
| B1 (A) | Reword c2 and P8. No code change. |
| B2 (A) | Sema coercion of `KeyPath<T, V>` to `fn(T) -> V`; `sort_by(p)` fixture; spec text. |
| B3 (a1) | `FieldError.is_at`; P8 example rewritten to `e.is_at(.address.country)`. |
| B3 (b1) | Selector index-step syntax ballot; `app.field_error(at: KeyPath)`; delete `FieldErrors.jet` and E2813. |
| B5 (A) | `T.Patch.set(path:, value:)` in `Patchable.jet`, built with D-REFLECT-EDIT1's `parse_patch`. |

## 7. Rows

- **R1.** Hoist each selector-built `KeyPath` to one static per site. Add a codegen fixture proving that `u[.a.b]` and a hoisted `u[p]` read at a fixed offset. Narrow the spec's cost text until the fixture passes.
- **R2.** Run `Examples/Types/KeyPaths.jet` at every tier, at compile time (a `comptime` read through a path) and on the native-app and wasm targets, each with golden output.
- **R3.** Add a UI or run fixture showing that a path into a `#Secret` field prints its name and never the value.
- **R4.** Add `KeyPath` (and `Predicate`) to the type-builtin syntax registry, then regenerate the editor grammars (`Tools/Editors/**`, `SyntaxDictionaryData.jet`). Neither type is in `JET_HIGHLIGHT_TYPE_BUILTIN` today. Leading-dot selectors need no grammar change.
- **R5.** Reference pages: describe the forms cutover's single way to name a field. The spec's `KeyPath` paragraph gained the generic-argument inference of §3.10 with this review.
