# Implementation Design Review: Typed Key Paths (`#7008`) & `#EveryField(..., except: [...])` (`#7018 c3`)

**Date:** 2026-11-27  
**Baseline:** `dev` (`64b7848f7dc`)  
**Builds on:** `Docs/Audits/2026-11-26-typed-key-paths-review.md` (`#7008`), `Docs/Audits/2026-11-26-every-field-check-review.md` (`#7018`)  
**Verdict:** **READY TO BUILD**

---

## 1. Resolved Cutover Decisions for `#7008` (`KeyPath<T, V>`)

1. **Prelude Name (`KeyPath<T, V>`):**
   - `Path` is already bound in `Compiler/Prelude/Core/prelude.jet` to `core.files.Path` and referenced across 437 files. Jet does not arity-overload nominal types (`Path` vs `Path<T, V>`).
   - The canonical prelude type for typed key paths is **`KeyPath<T, V>`** in `Core/Prelude/Prelude.jet` (exported in `Compiler/Prelude/Core.rows`).
   - Existing `FieldRef<Model, T>` remains intact for backwards compatibility with `Core/Web/Forms.jet`, `Tests/Conformance/Corpus/Core/Prelude/field_ref_name.jet`, and `Tests/UI/field_ref_*.jet`, while sharing ONE unified selector-resolution engine in `Compiler/JetSema/Source/Sema/Expressions/FieldRefs.jet` (zero duplicated visibility, typo-suggestion, or chain-parsing logic).

2. **Safe, Copyable, I9-Uniform Representation (Zero New IR Ops):**
   - `KeyPath<T, V>` stores:
     - `priv path_name: String` — canonical dotted path (`"title"`, `"address.city"`).
     - `priv ops: Shared<KeyPathOps<T, V>>` — shared immutable operation record holding compiler-synthesized `reader: fn(T) -> V Never!`, `writer: fn(^T, ^^V) Never!`, and `modifier: fn(^T, ^^fn(^V) Never!) Never!`.
   - Why `Shared<KeyPathOps<T, V>>` (the same proven pattern used by `Core/HTTP/Server.jet`'s `HTTPHandler`):
     - `KeyPath<T, V>` is cheaply **copyable** (`p.copy()` is an O(1) refcount bump), so `addr.then(.city)` and `addr.then(.zip)` reuse `addr` without moving it.
     - Compiler-synthesized `reader`, `writer`, and `modifier` bodies are ordinary AST lambdas checked through standard `JetSema`, so they automatically inherit:
       - Nested struct field chains (`.a.b.c`), generic structs (`Box<User>`), and boxed recursive edges.
       - Enum shared fields (`#7017`) with full COW uniqueness isolation (`^ev[p] = v` never mutates `ev.copy()`).
       - Full ownership and `#7037` call-mark checking (`^` / `^^`) and `#Secret` taint preservation.
       - 100% I9 parity across `-O0`, `-O1`, `-O2`, comptime, and Web/WASM with zero new IR opcodes or unsafe pointer casts.
   - Public methods & traits on `KeyPath<T, V>`:
     - `name(self) -> String Never!`
     - `segments(self) -> [String] Never!`
     - `get(self, root: T) -> V Never!`
     - `set(self, root: ^T, value: ^^V) Never!`
     - `modify(self, root: ^T, f: ^^fn(^V) Never!) Never!`
     - `then<W>(self, next: KeyPath<V, W>) -> KeyPath<T, W> Never!`
     - `impl Equatable` (`==` / `!=` on canonical `path_name`)
     - `impl Display` (`"{path}"` formats `path_name`)
   - Private fields (`path_name`, `ops`) prevent user code from forging a `KeyPath` from arbitrary strings (`E0605`).

3. **Surface Syntax & Indexing:**
   - **Expected-type selector:** `.field` and nested `.address.city` where `KeyPath<T, V>` is expected (parameters, bindings, struct fields, returns, generic call arguments with `V` inferred from `T` and the field chain).
   - **Explicit typed literal:** `KeyPath<User, String>{.address.city}` (handled in `Constructors.jet` beside `Type{...}`).
   - **Indexing read & write:**
     - `u[p]` (where `p: KeyPath<T, V>`) lowers to `p.get(u)`.
     - `u[.address.city]` (literal selector on struct/enum `u`) lowers directly to `u.address.city` (zero-cost and directly visible to `#EveryField`).
     - `u[p] = v` (where `p: KeyPath<T, V>` and `u` is a mutable place) lowers to `p.set(^u, v)` (refusing immutable `u` with `E0111`).
     - `u[p] += delta` (compound assign) lowers to `p.modify(^u, fn(__v: ^V) Never! { __v += delta })`.
     - `u[.address.city] = v` / `u[.address.city] += delta` lower directly to field assignment on `u.address.city`.
   - **Strict stored-field writability:** Every `KeyPath<T, V>` names a visible chain of stored struct fields or `#7017` enum shared fields. Computed fields, private fields outside their module, unknown fields (with edit-distance typo suggestions), variant-only enum fields, calls (`.field()`), uppercase `.Variant`, and bindingless-loop `it` collisions (`E-SUBJECT-CALL`) are refused at compile time (`E0302` / `E0605`).

---

## 2. Resolved Cutover Decisions for `#7018 c3` (`#EveryField(of: T, except: [.cache])`)

1. **Prelude Marker Declaration (`Compiler/Prelude/Markers.jet` + `PreludeMarkers.jet` + `PreludeRows.jet`):**
   - Extend `EveryField: struct` with optional `except: Value{[]}` so existing `#EveryField(of: T)` stays 100% source-compatible and `#EveryField(of: T, except: [.cache, .memo])` parses cleanly via Jet's existing marker call grammar (`Expr.ListLit` of leading-dot `Expr.Field` selectors).
2. **Diagnostic (`E0976` `Jet.EveryFieldInvalidSkip`):**
   - Register `E0976` (`Jet.EveryFieldInvalidSkip`) in `Compiler/Prelude/Diagnostics.jet` and `Compiler/JetFoundation/Source/Registry/DiagnosticRows.jet`.
3. **Validation Rules in `Compiler/JetSema/Source/Sema/EveryField.jet`:**
   - `except:` must be a list literal (`[...]`) of direct stored-field key-path selectors (`.field`) on `T`.
   - Refuses with `E0976`:
     - Non-list `except:` argument or non-selector entry (strings, identifiers without `.`, uppercase `.Field`, calls).
     - Multi-segment nested path (`.address.city`) — `#EveryField(of: T)` checks direct stored fields of `T` only.
     - Nonexistent or deleted field on `T` (with edit-distance typo suggestion when within 2 edits).
     - Computed field on `T` (already excluded from `#EveryField`).
     - Duplicate entry in `except:` (`.cache, .cache`).
   - Validly skipped stored fields are excluded from `E0972` missed-field reports.
   - Direct key-path reads `u[.field]` count as reads of `field` on `T` automatically via direct field lowering.

---

## 3. Binding Cutover Checklist

1. Close `#7017 c5` & `#7032 c4/c5`: editor grammars (`Tools/Editors/Vscode/Syntaxes/jet.tmLanguage.json` & `Tools/Editors/jet.tmGrammar`) and `Docs/Spec/Reference/` global-state safety summary.
2. Land `KeyPath<T, V>` in `Core/Prelude/Prelude.jet` & `Compiler/Prelude/Core.rows`.
3. Extend `Compiler/JetSema/Source/Sema/Expressions/FieldRefs.jet`, `Expressions.jet`, `Expressions/Constructors.jet`, `Calls/Direct.jet`, `Expressions/Literals.jet`, and `Statements/Assignments.jet`.
4. Extend `EveryField` marker (`Markers.jet`, `PreludeMarkers.jet`, `PreludeRows.jet`), register `E0976` (`Diagnostics.jet`, `DiagnosticRows.jet`), and implement `except:` validation in `Sema/EveryField.jet`.
5. Add golden examples (`Examples/Types/KeyPaths.{jet,out}`, updated `Examples/Types/EveryField.{jet,out}`), UI snapshots (`Tests/UI/key_path_*.{jet,stderr}`, `Tests/UI/every_field_except_*.{jet,stderr}`), update `Docs/Spec/spec.md` & `Docs/Spec/Reference/core-library.md`, and prove `-O0`, `-O1`, `-O2`, `jet fmt --check`, and UI tests on the freshly built dev compiler.
