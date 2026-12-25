# Typed key paths: adversarial design review and binding cutover (#7008, G3)

Date: 2026-12-14. Card: #7008, "Typed key paths: Path<T, V>, written
.field.sub where one is expected, for sorting, forms, errors, patches, queries
and migrations" (G3, planning). This audit is the pre-build design review that
AGENTS.md "Design review before build" requires, and it is the evidence for
#7008 c1. It updates and supersedes
`Docs/Audits/2026-12-12-typed-key-paths-design-review.md` (verdict PASS,
ballots B1–B6, patch rows R1–R4) and
`Docs/Audits/2026-12-05-typed-key-paths-review.md`. Both were written before
D-KEYPATH-CONTRACT1 was ratified. Their ballot rows B1–B6 are now settled by
that decision or replaced by the rows below.

**Evidence method.** The evidence is source reading of the `dev`
checkout at `743ace5c7a0` ("dev: Batch-21 …"), plus the tests that exist in
that tree. I read Tower through `node Tools/Tower/tower.mjs` (the card and the
decisions D-KEYPATH-CONTRACT1, D-REFLECT-EDIT1, D-FORM-FIELD1, D-VALIDATE1,
D-VALIDATE-ERRLIST1, D-MIGRATION-SHAPE1 and D-PATCH1). I also read the
greenfield proposal's P8 and §3.9, which are uncommitted local proposal
notes, not in the tree.

I ran no compiler probes myself. The pre-commit review then probed on the
Batch-21 build (`jet@a0.0.47#c2e7ddafac0121ca37ca7bd8c0a41a742606749462ee45ac361969e6c796c209`),
with the same output on O0 and O2:
- A phantom root, `Tag: struct<T> {fields: [String]}` built as `Tag<User>{…}`,
  compiles and prints `2` (A10).
- `pure_title: fn(p: KeyPath<Book, String>, b: Book) -[]> String { p.get(b) }`
  compiles and prints `x`. A `-[]>` function calling a `-[Mem, Time.Wait]>`
  function compiles; calling a `-[IO]>` function is refused with
  `Jet.ImpureCallInPureContext` (E3401) (A2).
- `apply_key(b, p.get)`, passing the bound method value into a user
  `f: fn(Book) -> String`, compiles and prints `x` (A1).
- `books.sort_by(p.get)` is refused on both tiers with
  `Jet.MethodReadWithoutCall` ("`get` is a method of `KeyPath`, not a field;
  call it"). `books.sort_by(k.key)`, with an ordinary bound method
  `Keyer.key: fn(self, b: Book) -> String`, is refused the same way (A1).

Every remaining claim marked **(unverified)** is a reading of source, not an
observed run, and the worker who builds on it proves it first. Peer facts
come from the cited projects' public documentation as I know it. I did not
re-fetch any of them in this session.

## 1. Verdict

**PASS with conditions.** The core mechanism is sound and is already shipped
on four tiers: a compiler-checked leading-dot field chain, read and written
through `root[path]`. The ratified contract is buildable once the five
conditions below are resolved. Three need an owner or orchestrator action
before any worker starts. Two are binding design rules this review fixes
within the approved scope.

1. **The ratified ballot contradicts itself. The owner's comment wins, and
   the technical text is superseded.**
   - D-KEYPATH-CONTRACT1=A's name and owner comment say: `ValidationError<T>`,
     `FieldPath<T>`, typed `.steps[i].title`, and retiring `app.field_error`
     and E2813.
   - Its `technical` and `designAway` text and the recommendation's losses say
     the opposite. In that text `ValidationError` stays non-generic,
     `FieldError.is_at(path: KeyPath<T, V>)` is the only addressing method,
     and "app.field_error (E2813) stays until index-step selectors are
     balloted".
   - By the AGENTS authority order, the owner's latest explicit instruction
     (rank 1) beats the ballot body (rank 2), so this review builds the
     owner's text. One seam is left open: how a stored `KeyPath` reaches a
     `FieldPath` parameter. That becomes owner ballot **B-1** (§7).
   - **Superseded signature, listed so the owner sees it.** The ratified
     checkInstructions name `FieldError.is_at(path: KeyPath<T, V>)`. This
     review changes it to `FieldError.is_at<T>(path: FieldPath<T>)` (W2,
     §5.3), because an error address can carry index steps and a `KeyPath`
     cannot (verdict 4). B-1 asks the owner to confirm this change together
     with the seam.
2. **The card's criteria text is stale.** c2 still says `Path<T, V>`. c4
   still lists migrations and "instead of strings". c5 does not name
   `Predicate`. The ratified checkInstructions order the rewording ("update
   #7008 c2, c4, and c5 wording to match this contract"), and workers cannot
   write to Tower. So the orchestrator applies the wording in §8 before
   claiming any criterion. No worker may treat c4's literal "migrations take
   Path values" as binding.
3. **I7 is open.** No row in `Compiler/JetFoundation/Data/Syntax/` registers
   any of these three spellings: the leading-dot selector in a key-path slot,
   `root[path]` / `root[.a.b]`, or the index step `.steps[i].title`. The
   leading dot already has four expected-type meanings, and this contract adds
   a fifth. Registering the rows is criterion work (§6, G3). It is not a new
   ballot, because the owner ratified the spellings in the comment above.
4. **KeyPath stays a pure static descriptor, and FieldPath carries the
   indexes (binding rule).** The owner asked for both "pure static
   descriptors" and typed `.steps[i]`. An index step whose value is known only
   at run time cannot live in a static descriptor. Swift stores captured
   subscript arguments inside the key-path object for exactly this reason.
   This review therefore:
   - confines index steps to the address-only `FieldPath<T>`;
   - keeps `KeyPath<T, V>` free of index steps, and refuses them there with
     the existing E0302 refusal;
   - so no static descriptor is ever data-dependent.
5. **There is one field-chain resolver, and the copies are deleted (binding
   rule).** Three independent field-path resolvers exist today (§3, rows 2,
   9, 10). The ratified `.steps[i].title` would make a fourth. The cutover
   routes every typed field address through
   `Compiler/JetSema/Source/Sema/Expressions/FieldRefs.jet` and deletes the
   others.

The most important corrections to the ballot's own claims are in §4: A1
(bound method values do not reach collection slots, for any method), A2 (the
real cost of the impure row is under a denying policy), A5 (the
unconstrained-root holes are real) and A9 (`parse_patch` does not exist
although the card that owns it is closed).

## 2. Strongest existing solutions

|System|Mechanism|What Jet takes|What Jet rejects, and why|
|---|---|---|---|
|Swift SE-0161 key paths (https://github.com/swiftlang/swift-evolution/blob/main/proposals/0161-key-paths.md)|`KeyPath<Root, Value>` class hierarchy, written `\Root.a.b`. `WritableKeyPath` and `ReferenceWritableKeyPath` split mutability. Subscript components store their `Hashable` index arguments in the key-path object.|A typed root and value, composition (`appending` ≈ `then`) and equality.|The class hierarchy: Jet's write gate is the place (`^root`), not the path's type. Index arguments inside the key path: that makes the object data-dependent and heap-allocated. Jet keeps indexes in `FieldPath<T>` (verdict 4).|
|Swift SE-0249 key path as function (https://github.com/swiftlang/swift-evolution/blob/main/proposals/0249-key-path-literal-function-expressions.md)|A key-path literal is accepted where `(Root) -> Value` is expected. The proposal handles only literals and leaves stored key-path values to explicit closures.|The literal case is the subject shorthand Jet already has (`BareMembers.jet:148-207`).|Nothing, but note the difference: D-KEYPATH-CONTRACT1 goes further than Swift by coercing stored values (`books.sort_by(p)`). A1 attacks that.|
|Kotlin property references (https://kotlinlang.org/docs/reflection.html#property-references)|`User::name` is a `KProperty1<User, String>` that is also a `(User) -> String`.|Precedent that one value can be both a path and a function without a second spelling.|The runtime-reflection backing. Jet's descriptor is compiler-built and static.|
|Haskell `lens` (https://hackage.haskell.org/package/lens)|Van Laarhoven lenses: composable getter and setter pairs, with traversals for indexed focus.|The get/set/modify triple, and composition as a plain function.|Profunctor generality: it fails the beginner-surface rule of I8.|
|Rust `core::mem::offset_of!` (https://doc.rust-lang.org/std/mem/macro.offset_of.html)|A compile-time field offset with no runtime value.|The proposal's "compiles to the same field offset" is true for literal selectors (`root[.a.b]`), and Jet already lowers them that way (`FieldRefs.jet:675`).|Exposing raw offsets in safe code (I1).|
|TypeScript react-hook-form `Path<T>` (https://react-hook-form.com/ts)|Template-literal types type-check `"steps.${number}.title"` against the form model, including array indexes.|The strongest precedent for **typed error and form addresses with index steps**, which is `FieldPath<T>`.|Stringly-typed paths. Jet checks the selector syntactically, not as text.|
|Zod issue paths (https://github.com/colinhacks/zod)|`issue.path: (string \| number)[]`, a runtime address for each validation failure.|Error addresses are data. The wire form stays text (`FieldError.path`).|An untyped address on the producer side.|
|C# LINQ expression trees / EF Core (https://learn.microsoft.com/en-us/dotnet/csharp/advanced-topics/expression-trees/)|A lambda in an `Expression<Func<T, bool>>` slot becomes data translated to SQL.|This is how c5 is met, by `Predicate<T>` (`Core/Predicate/Predicate.jet`) and `Table.where` (`Core/DB/DB.jet:3711`).|Silent client-side evaluation (an EF Core 2 footgun), which `Predicate` refuses.|
|Swift Foundation `#Predicate` (https://developer.apple.com/documentation/foundation/predicate)|A macro-built predicate over key paths.|Confirms that predicates and key paths are separate values sharing field resolution.|Nothing new for this card.|

## 3. Inventory: every place "field f of T" lives today

This corrects the 12-12 inventory's line numbers and adds rows 9–14, which
the earlier audits missed.

|#|Place|Representation today|Checked?|Fate in this cutover|
|---|---|---|---|---|
|1|`Core/Prelude/Prelude.jet:257-414` `KeyPath<T, V>`|`{priv path_name: String, priv ops: Shared<KeyPathOps<T, V>>}`. The reader and writer are `-[Mem, Time.Wait]>` because of `guard_read()` (lines 258-260, 310-311, 323). `then` (line 359) allocates a new `Shared` that captures both paths.|yes|**Change:** drop `Shared`, make the ops pure `-[]>`, keep `then` as a capturing composition (A4).|
|2|`Compiler/JetSema/Source/Sema/Expressions/FieldRefs.jet` (906 lines)|The canonical resolver: `sema_field_ref_chain`, `sema_field_ref_find_in_fields` (E0302 with a nearest name, E0605 private), `sema_field_ref_refused` (E0302 "without calls or indexes"), and `sema_key_path_value` (483-651), which synthesizes three lambdas, a `JetShared` StaticCall and a StrLit **at every evaluation site**.|yes|**Keep as the single resolver.** Add index steps for FieldPath only. Emit static descriptors (R1).|
|3|`Expressions.jet:1175-1212` expected-type dispatch|Predicate lift → type value → `wanted.ends_with("KeyPath")` prefilter (line 1190) → Err coercion → bare-member chain. The prefilter is not a bug: `sema_key_path_resolve` (`FieldRefs.jet:103-110`) then accepts only `sema_key_path_name` (`:112-114`, `.KeyPath` in `core.prelude`), so a user `MyKeyPath` falls through unhandled.|—|**Change:** add the FieldPath slot and the KeyPath→fn coercion here. Replacing the prefilter with `sema_key_path_name` is an optional cleanup.|
|4|`BareMembers.jet:148-207` subject shorthand|Where `fn(T)` is expected, `.a.b` becomes `(__jet_subject: T) -> __jet_subject.a.b`. This is what makes `books.sort_by(.title)` work today.|yes (ordinary member check)|**Keep.** It stays the literal case. The coercion covers stored values only (A1).|
|5|`Compiler/JetFoundation/Data/Syntax/Spellings.jet:68` bound method value|`value.method` where a fn type is expected binds the receiver. The pre-commit probe confirms it for a user callback (`apply_key(b, p.get)` prints `x`), but **collection slots refuse every bound method value**: `books.sort_by(p.get)` and `books.sort_by(k.key)` both give `Jet.MethodReadWithoutCall`.|partly|**Change:** collection slots accept every bound method value (row 12, G19). The coercion then lowers *as* this bound method value (A1).|
|6|`Core/Encoding/Validate.jet`|`#Error ValidationError: struct {fields: [FieldError]}`. `errors_at<T, F>` and `has_error_at<T, F>` take an **unconstrained `T`**. `FieldChecks<T>.check<F>(…, at: KeyPath<T, F>, …)` pushes `FieldError{path: at.name()}`.|root unchecked|**Change:** `ValidationError<T>`. Root-bound `errors_at`/`has_error_at` take `FieldPath<T>`.|
|7|`Core/Web/Forms.jet`|`WebFormTyped<Model>` with `path_errors: [String:[String]]`, and KeyPath setters and validators. `#Error WebFormActionError` is non-generic, with unconstrained `errors_at<Model, F>`, `has_error_at` and `with_error_at`. `action_field_error(error, field_name: String, message)`, backed by the runtime export `jet_web_forms_action_field_error` (`Compiler/JetRuntime/Source/UIFormActionError.jet:121`). `action_validation(failed: ValidationError)` at line 973.|partly|**Change:** `WebFormActionError<Model>`. Delete the string `action_field_error` with its runtime export, export row, C witness, example use and conformance corpus file (§5.3). The `with_error_at`/`errors_at` family takes `FieldPath<Model>`.|
|8|`Core/App/App.jet:587` `app.field_error(at: String, reason: String) -> FieldError`|A dotted string with `[n]` / `[{i}]` index text.|by #9|**Delete** (ratified).|
|9|`Compiler/JetSema/Source/Sema/Calls/FieldErrors.jet` (267 lines, `SEMA_FIELD_ERROR_CODE: "E2813"` at line 38), called from `Calls/Core.jet:442` and `Calls/Direct.jet:1351`|A **second field-path resolver**: it parses string literals with index steps. Diagnostic `Jet.FieldErrorPathUnknown` (`Compiler/Prelude/Diagnostics.jet:21829-21834`).|yes, as text|**Delete** the file, the row, its UI snapshot and its case.|
|10|`Compiler/JetSema/Source/Sema/Registration/Checks.jet:350-387` `sema_checks_validate_at_path`, plus `:418-420` and `:451-469` `sema_checks_at_keypath_verify`|A **third resolver** with its own E0302 texts for `#Check(at: .a.b)`. For a path that crosses into an imported type, it emits a **runtime statement** `_: FieldChecks.over(self).check(true, at: <path>, reason: "")` into every generated `validate`, only to get a compile-time check. Each call copies `self` and builds a KeyPath (a `Shared` allocation today).|yes|**Delete both.** Resolve `at:` through row 2 at the check-expansion site. No runtime verification statement.|
|11|`Core/Data/Data.jet:594` `Query.sort_by(key: ^^fn(T) -[]> String)`|A pure key function **with String keys only**.|—|**Unchanged.** It is reachable by coercion only for a `KeyPath<T, String>` (A2).|
|12|`Compiler/JetFoundation/Source/Collections.jet:505-506, 921, 933-939`|`List.sort_by` takes a `CollectionArg.Comparator` (a one-argument key unless `accepts_comparator` holds). `sort_by_desc` takes `SortKey`. `.ItemFn \| .SortKey` → `fn(element)`. (The ballot cites 540-541; these are the current lines.) The classification passes no expected fn type to a bound method value, so `p.get` and `k.key` are refused here (row 5).|—|**Change:** `.ItemFn`, `.SortKey` and key-mode `.Comparator` accept every bound method value, for any receiver type (G19). A `KeyPath<E, V>` argument then needs no classification of its own (A1).|
|13|`Core/Encoding/Patchable.jet` (123 lines)|A Marker `expand` template that generates `T.Patch` (all-`?` fields), `merge`, `apply` and `diff`, with E0336 and E0337. It has **no `set`**, and **`parse_patch` exists nowhere** (`git grep parse_patch` matches only audits and Jetpack's unrelated `pkg_overlay_parse_patch_list`).|—|**Change:** add a compiler-assisted `set` (A8). `parse_patch` is a separate defect (A9).|
|14|`Core/Encoding/Encoding.jet:983-984` `decode_under`|The canonical renderer for wire paths: `steps[2].title`. A segment starting with `[` is joined without a dot. `FieldError.under` lowers through it (`Compiler/JetIR/Source/BuildDyn.jet:703-713`).|n/a|**Keep.** FieldPath renders through this one rule (A6).|
|15|`Core/Encoding/Migration.jet`|A library DSL with text field names. The E0910 snapshot comparison checks it at build time.|by E0910|**Out of scope** (ratified A; D-MIGRATION-SHAPE1=C). Rename and remove steps name fields that no longer exist on `T`.|
|16|`Core/Predicate/Predicate.jet:230` `Predicate.__lift(source: String, …)`|Predicate field references are carried as canonical source text and re-read at run time.|by sema lift|**Not this card.** The predicate card owns it. Recorded so the orchestrator sees the second carrier of field names.|
|17|`Core/Web/Table.jet:351` `sort_by(table, name: String, …)`, `column(id, label, accessor)`|A column id is a UI key over a possibly computed accessor.|no|**Out of scope, and not a gap.** A column is a rendered view, not a field address. A `KeyPath<T, String>` already fits the `accessor: fn(T) -> String` slot once A1 lands.|
|18|`Examples/Metaprogramming/Reflection/ReflectedInspector/Engine/engine.jet`|A user-library marker writes `Edit.set(field: String, text)` (D-REFLECT-EDIT1's option C, implemented as user code).|no|**Unchanged.** It is user-space library code demonstrating markers, not a Core copy. The ratified editor path is A9's `parse_patch`.|

## 4. Adversarial attacks

Each attack states the claim, the attack, and the result. "Criterion" means a
row in §6. "Ballot" means a row in §7.

### A1. "Coerce `KeyPath<T, V>` to `fn(T) -> V`" adds a third mechanism

- **Attack.** Two mechanisms already cover a function slot. The literal
  `.title` is subject shorthand (row 4). A stored `p` is reachable as
  `p.get`, a bound method value (row 5). A coercion with its own lowering
  would be a third way to spell one meaning (I8). It would also be a hidden
  conversion of the kind spec.md:605 forbids for user conversions. The
  difference is that this one is a Core prelude rule, not a user `From`.
- **Result: accepted with a binding constraint, and a general defect
  found.** The owner ratified the coercion, so it stays. Sema must lower it
  *exactly* as the bound method value `p.get`: same closure, same
  receiver-evaluated-once rule, same effect row. It must not be a new
  `TFnCoerce` variant. `TFnCoerce{ty, already_boxed}`
  (`Compiler/JetFoundation/Source/Facts/Checked.jet:280`) is fn boxing only
  and gains no KeyPath case. The spec states it as one sentence: "a
  `KeyPath<T, V>` value where a function type is expected reads as its bound
  `get`".
- **The bound-method route does not reach collection slots today.** The
  pre-commit probe shows `apply_key(b, p.get)` accepted in a user callback,
  but `books.sort_by(p.get)` refused with `Jet.MethodReadWithoutCall`. An
  ordinary bound method, `books.sort_by(k.key)`, is refused the same way. So
  the gap is not KeyPath-specific: `CollectionArg` classification
  (`Compiler/JetFoundation/Source/Collections.jet:921, 933`) passes no
  expected fn type to a bound method value, contradicting
  `Spellings.jet:68` ("where a function type … is expected"). Under I8 the
  fix is general: `.ItemFn`, `.SortKey` and key-mode `.Comparator` accept
  every bound method value. A KeyPath-only classification would be the
  special case I8 forbids. Once the general fix lands, the KeyPath coercion
  reduces to "`p` reads as `p.get`" and applies in:
  - `Calls/Collections.jet` classification (row 12), through the general
    bound-method rule;
  - `Calls/Checking.jet` argument checking;
  - `Expressions.jet` expected-type dispatch (row 3).

  The general fix is #7008 row G19, owned by W1 because W1 already owns both
  collection files. Its cases use an ordinary bound method in `sort_by`,
  `sort_by_desc` and `map`. A mismatch of `V` (for example a
  `KeyPath<Book, String>` into `fn(Book) -> Int`) is the ordinary argument
  type mismatch, not a new code. Criteria G5 and G19.

### A2. "Query.sort_by stays pure, so stored paths work everywhere"

- **Claim refuted by probe.** The draft argued that `KeyPath.get`, being
  `-[Mem, Time.Wait]>` (`Prelude.jet:310`), cannot pass into a `-[]>` slot
  such as `Query.sort_by` (`Data.jet:594`). The pre-commit probe shows that
  `p.get` inside a `-[]>` function compiles, and that a `-[]>` function may
  call a `-[Mem, Time.Wait]>` one. `spec.md:3982-3990` says why: `Mem.Alloc`
  and `Panic` are ambient, and `Mem` and `Time.Wait` are deny-only, so the
  empty row admits them while `IO` still violates it.
- **Attack, restated.** The real cost of `Time.Wait` in the reader row is
  under a denial: a package whose policy denies `Time.Wait` (the `deny:`
  form of `Compiler/Prelude/Effects.jet:31`) cannot use KeyPath reads or
  writes at all, although a field read never waits. The `Time.Wait` comes
  only from `guard_read()` on the `Shared` ops (`Prelude.jet:258-260`), so
  dropping `Shared` removes it.
- **Attack, part 3.** `Query.sort_by` accepts only **String** keys, so the
  ballot's "covered automatically" holds only for `KeyPath<T, String>`.
- **Result: criterion G4.** The reader, writer and modifier are all `-[]>`,
  carrying no `Time.Wait` and no `Mem` leaf beyond what the field copy itself
  needs. Two cases prove it: the positive `key_path_pure_in_pure_fn` (`get`
  and `set` inside `-[]>`), and `key_path_under_time_wait_denial`, where a
  package denying `Time.Wait` reads and writes through a stored path with no
  diagnostic (today's row predicts a refusal; the worker records the
  before-state **(unverified)**). The checkInstructions' coercion matrix (`List.sort_by`,
  `List.sort_by_desc`, `List.map`, `Query.sort_by`, user callbacks) adds a
  negative case: `query.sort_by(int_path)` gives the ordinary mismatch, with
  no special text. If `modify<E>`'s callback must stay effect-polymorphic,
  its row is the callback's row, not a fixed `Mem`.

### A3. "Pure static descriptors" is not true today, and R1 was never done

- **Attack.** `sema_key_path_value` (FieldRefs.jet:483-651) builds three
  lambdas, a `JetShared` StaticCall and a string literal at every evaluation.
  A selector evaluated in a loop therefore allocates on every iteration.
  `then` allocates per composition.
- **Result: criterion G6 (= R1).** These conditions must hold together:
  - `KeyPath` has no `Shared` field;
  - the compiler-built reader, writer and modifier capture nothing;
  - the descriptor is a constant that the backend may hoist;
  - `then` stays a run-time composition whose lambdas capture the two
    operand paths by copy. Copying a composed path copies its captures under
    spec.md:2121's law. That is honest and still pure.

  The structural proof is deterministic. Prelude has no `Shared<KeyPathOps`,
  FieldRefs emits no `JetShared` call, and a codegen fixture pins the hoisted
  constant. A `jet perf` allocation view of a loop that builds 10^6
  selectors is recorded as a measurement, not a gate (AGENTS:
  architectural cards record measurements without gating on them).
- **added 2026-12-24, as built:** removing `Shared` was not enough. Measured
  before this change, one path literal still made three heap boxes each time
  it was evaluated, for its reader, writer and modifier. The fix is general: a
  function value that captures nothing (a lambda or a named function) is one
  static box with an immortal count (JetIR `ir_closure_constant`), so a path
  literal's parts are constants. The `KeyPath` value itself, which points at
  them, is still filled in where the literal is evaluated. The fixture is
  `Tests/Cases/KeyPath/key_paths_are_constants.case`: no `jet_rt_alloc` in the
  emitted code of a loop over path literals at O0 and O2, and the program
  passes `-[!Mem.Alloc, !Time.Wait]>`, `--deny Time.Wait` and eight tasks that
  evaluate the same constants at once.

### A4. Dropping `Shared` changes copy and equality semantics

- **Attack.** With `Shared`, copying a composed path is a refcount bump.
  Without it, a copy duplicates the captured operand paths.
- **Result: accepted.** Leaf paths capture nothing, so their copy is a
  struct copy. Composed paths copy O(depth) small structs. Equality stays by
  `path_name` (`Prelude.jet` Equatable), which is sound because `==` is only
  typed between identical `KeyPath<T, V>`. No gap.

### A5. The unconstrained-root holes (`errors_at<T, F>` and friends)

- **Attack.** These methods all take a generic root that nothing ties to
  the error's origin, so `err.errors_at(KeyPath<Order, String>{.note})` on a
  `User` failure type-checks and silently returns `[]`:
  - `ValidationError.errors_at<T, F>` and `has_error_at<T, F>`
    (Validate.jet);
  - `WebFormActionError.errors_at<Model, F>`, `has_error_at` and
    `with_error_at` (Forms.jet).

  The library's own doc examples have to write the meaningless
  `KeyPath<ValidationError, [FieldError]>{.fields}`, because a bare `.x`
  cannot infer `T`.
- **Result: fixed by the ratified `ValidationError<T>` and
  `WebFormActionError<Model>`.** The root comes from the receiver, so
  `err.errors_at(.address.city)` infers. Criterion G9 adds a negative UI test:
  a cross-root address gives E0302 against the receiver's root.

### A6. `FieldPath<T>` is a second path type (I8)

- **Attack.** Two path types for "a place in a value" violate "one canonical
  mechanism per meaning".
- **Result: refuted, with a binding representation.** The meanings differ.
  A `KeyPath<T, V>` is a static *accessor* (it reads, writes and coerces to
  a fn). A `FieldPath<T>` is an *address* that is never dereferenced.
  - It may carry run-time indexes (verdict 4).
  - It may name a `Secret` or non-copyable field. Today the KeyPath refusal
    for such a field is E0211 at the selector
    (`Tests/UI/KeyPath/secret_field_refused.stderr`), and it exists because
    `get` copies. An address never copies.
  - Its only data is the rendered wire text. That text is built by row 14's
    `decode_under` join rule, so `FieldError.path`, decode errors and
    FieldPath share **one renderer**. That representation is binding:
    `priv` text, compiler-built only, and a direct literal is E0605, as for
    KeyPath.

  Criteria G7 and G13. Owner ballot B-1 covers the one open seam: a *stored*
  `KeyPath` handed to a `FieldPath` parameter.

### A7. The index-step grammar is new syntax (I7)

- **Attack.** `.steps[i].title` in an expected-type slot is a new form. The
  parser already produces index nodes on a member chain: FieldRefs refuses
  them as "without calls or indexes". The *meaning* is new, and no Spellings
  row records it. The ballot's own designAway refused to bundle this syntax.
- **Result: ratified by the owner's comment, but registration is missing.**
  Criterion G3 registers three Spellings rows:
  - the leading-dot key-path selector;
  - `root[path]` / `root[.a.b]`;
  - the FieldPath index step.

  These are the semantic rules, binding within scope:
  - an index expression is `Int`-typed;
  - it is allowed only over a `List` or fixed-list field;
  - it is evaluated once, where the FieldPath is built;
  - a map-keyed step is refused with E0505, the existing "wrong index/key
    type or bad slice target" code;
  - any index in a `KeyPath` slot keeps today's E0302 refusal.

  If the owner wants map keys, that is a new ballot. Nothing here pre-empts
  it (G12).

### A8. "Compiler-lowered shallow `T.Patch.set(.field, val)`" collides with a library Marker template

- **Attack.** `T.Patch` is generated by a Core Marker template
  (Patchable.jet), not by the compiler. A generic
  `set<V>(^self, path: KeyPath<T, V>, value: ^^V)` cannot assign `value: V`
  to a field of concrete type in template code: string branching on
  `path.name()` cannot be typed. The checkInstructions forbid that branching.
- **Result: one lowering, through the existing write path.**
  - The template declares the signature.
  - Sema rewrites a call whose argument is a literal one-step selector
    `.f` of `T` into the existing literal-selector write
    `patch[.f] = Val(value)` on the `T.Patch` struct. That is
    `sema_key_path_try_assign`'s literal branch (FieldRefs.jet:805-906), so
    there is no new write mechanism.
  - A nested selector (`.address.city`), a stored `KeyPath` value, or a
    field that `T.Patch` omits (E0337 fn fields) is refused with **one new
    registered diagnostic**, with what/why/fix text and a UI snapshot (I4).
  - The nested refusal is deliberate. A `T.Patch` field holds a whole
    optional field value, so a nested set would need a nested patch type
    (D-PATCH1 shape).

  Criterion G10.

### A9. `parse_patch` does not exist, but its card is closed

- **Attack.** D-REFLECT-EDIT1=A ratified `value.parse_patch(path: String,
  text: String) -> T.Patch PatchError!` and its `PatchError` cases. Its card
  (#3520, "Complete reflection and metaprogramming public contract") is in
  phase `done`. `git grep parse_patch` and `git grep PatchError` find no
  implementation.
- **Result: cross-card defect, outside #7008.** Code that conflicts with a
  ratified requirement is a defect to card. Workers cannot write to Tower, so
  the orchestrator cards it. #7008's c4 "value patches" clause is met by the
  typed `set` (A8). The editor's run-time text path stays D-REFLECT-EDIT1's
  `parse_patch`, which owns the irreducibly stringly half. G11 records this
  for the orchestrator. It does not block this card.

### A10. `ValidationError<T>` ripples through compiler-owned shapes

- **Attack.** `ValidationError` is wired into the compiler as a plain
  `Named` type in every one of these places:
  - `Registration/Checks.jet:429, 438` (it is built by name with no type
    arguments);
  - `Registration/Derives.jet:2022, 2184`;
  - `Registration/Items.jet:1427-1436` (SemaDecodeShape.Validation);
  - `Registration/OwnedTraitContracts.jet:325`;
  - `Expressions/Dyn.jet:65-80`;
  - `Compiler/JetFoundation/Source/Registry/OwnedTraitRows.jet:63`;
  - `Compiler/JetIR/Source/BuildRoutes.jet:6444`;
  - `Compiler/JetDriver/Source/Driver/Loader/CoreIdentifierDemand.jet:346`;
  - `Compiler/Prelude/Core.rows:160-161` (`ValidationError:plain`). That
    file is generated by `Tools/Agent/CoreRows.jet` ("do not edit"), so the
    migration edits its inputs, `CoreUnits.rows:90` and `Intrinsics.rows:114`,
    and regenerates it.

  The `Validate` trait is `validate: fn(self) -[]> ValidationError!`
  (D-VALIDATE-ERRLIST1=B). It must become
  `validate: fn(self) -[]> ValidationError<Self>!`. Phantom type parameters
  are accepted: the pre-commit probe built `Tag: struct<T> {fields: [String]}`
  as `Tag<User>{…}` and printed `2` on O0 and O2.
- **Result: criterion G8.**
  - Every row above is migrated in the same change (greenfield cutover).
  - The wire stays `[FieldError]` of `{path: String, reason: String}`
    (CoreRecordRows, RuntimeLayouts and the runtime codecs are unchanged). So
    the codec is root-agnostic, and a client decodes
    `WebFormActionError<Model>` with no root data on the wire.
  - `ValidationError: struct<T> {fields: [FieldError]}` with `T` unused
    needs no language change and no ballot.

### A11. E0505 reuse for a root mismatch (I4)

- **Attack.** I4 forbids reusing a code for a new meaning. FieldRefs.jet:696
  and :846 emit E0505 when `u[p]` has the wrong root.
- **Result: not a reuse.** `InvalidIndexType`'s registered meaning
  (Diagnostics.jet:5751-5758) is "an index or key of the wrong type". A key
  path of the wrong root is exactly that, and A7's map-key refusal fits the
  same meaning. Only A8 needs a new code. No gap.

### A12. Secret and `#Check` interactions

- **Attack.** Coercing a KeyPath to a fn could leak `Secret` material.
- **Result: safe as designed.** A `KeyPath` to a non-copyable field is
  already refused at construction (E0211,
  `Tests/UI/KeyPath/secret_field_refused.stderr`), so no such fn can exist.
  `#Check` roots keep the E2433 write refusal
  (`sema_key_path_check_write_diagnostic`). `FieldPath` to a `Secret` field
  is allowed and reads nothing (A6). A positive case proves it, and a
  negative case proves `KeyPath<Credentials, Secret>` still fails (G13).

### A13. Tier claims are thinner than the card needs (I9)

- **Attack.** c6 and the checkInstructions require O0, O1, O2, comptime and
  web for the example *and* the validation/forms cases. The tree has:
  - `key_paths_example_tiers.case`: O0, O1, O2 and native only. No comptime,
    no web.
  - `key_paths_web_tier.case`: its fixture omits `.then`.
  - `key_paths_validation_and_forms.case` and
    `key_paths_secret_isolation.case`: O0, O1 and O2 only.
  - `requires: tool:node` lets the web case skip. AGENTS: "a proof that
    skips on a missing tool proves nothing."
- **Result: criterion G14.** Every case in the per-tier matrix (§5.5) runs
  on every tier, the web steps run with node present, and `.then` is in the
  web fixture. `jet dev` is O0, so `jet run -O0` covers it, but one
  `jet dev` step is added to the example case so the claim rests on a run.

### A14. Leading-dot meaning count (I8 "special case" smell)

- **Attack.** `.x` would carry five expected-type meanings: enum case, fn
  subject shorthand, KeyPath, FieldPath and Predicate (row 3). Two features
  needing a special case to interact is a design defect.
- **Result: one rule, one dispatcher.** All five are one rule: the leading
  dot takes its meaning from the expected type. One dispatcher implements
  it, `Expressions.jet:1175-1212`. The defect would be a sixth site deciding
  the meaning by itself. That is why rows 9 and 10 must be deleted.
  The `ends_with("KeyPath")` test at `Expressions.jet:1190` is a cheap
  prefilter, not a bug: `sema_key_path_resolve` (`FieldRefs.jet:103-110`)
  then accepts only `sema_key_path_name` (`:112-114`), so a user type named
  `MyKeyPath` falls through unhandled. Replacing the prefilter with the exact
  check is an optional cleanup and is no part of G5's evidence. The spec
  gains one paragraph stating the rule and listing the five slots (G3).

## 5. Binding cutover and implementation plan

**Ground rules.**
- One worktree, and workers on disjoint paths. Workers make zero compiler
  builds: the orchestrator builds once per wave with
  `jet build --profile dev Compiler -- --rebuild-core` under the heavy-job
  `mkdir` lock.
- At most 3 workers run at once. Wave A runs W1 ∥ W3. Wave B runs W2 ∥ W4
  after Wave A lands.
- No snippet, test or comment carries a card number or decision ID.
- Every deleted form leaves only the ordinary unknown-name diagnostic.
- `Compiler/JetCLI/hot-text.list` is generated by `node Tools/Perf/HotText.mjs`
  from profiled runs. Its stale line for `FieldErrors.sema_app_field_error_refused`
  (line 9927) is not hand-edited. It leaves with the next HotText refresh.
  The orchestrator confirms that `jet build` tolerates an absent symbol
  **(unverified)**.

### 5.1 W1 (Wave A): descriptor, purity, coercion, FieldPath resolver

Paths (exclusive):
- `Core/Prelude/Prelude.jet` (the KeyPath block 257-414; a new `FieldPath<T>`
  beside it);
- `Compiler/JetSema/Source/Sema/Expressions/FieldRefs.jet`;
- `Compiler/JetSema/Source/Sema/Expressions.jet` (only the 1175-1212
  dispatch);
- `Compiler/JetSema/Source/Sema/Calls/Collections.jet`;
- `Compiler/JetSema/Source/Sema/Calls/Checking.jet`;
- `Compiler/JetSema/Source/Sema/Calls/Direct.jet` (only the selector-inference
  sites ~1765-1860 and the `SemaCallInferenceFacts.failed_expected` doc
  comment at 1658, which names the KeyPath field-selector case and is
  updated if that error path changes);
- `Compiler/JetFoundation/Source/Collections.jet`;
- `Compiler/JetSema/Source/Sema/Effects/Checks.jet` (only its KeyPath code,
  7301-7480: the E2433 `#Check` write refusal for `KeyPath.set`/`modify`
  receivers at 7301, 7366 and 7389, and the call-edge propagation of KeyPath
  rows noted at 7477). W1 changes no rule there. It re-points the receiver
  recognition if the `set`/`modify` bodies move onto the inline writer and
  modifier, and the existing E2433 snapshots stay byte-identical;
- `Compiler/Prelude/Core.rows`, regenerated with
  `jet Tools/Agent/CoreRows.jet --write` and never hand-edited
  (`--check` gates drift), together with any `FieldPath` row in its inputs
  `CoreUnits.rows` and `Intrinsics.rows`, and
  `Compiler/JetDriver/Source/Driver/Loader/CoreIdentifierDemand.jet`, but
  only the rows that register `FieldPath`;
- new tests under `Tests/UI/KeyPath/`, `Tests/UI/key_path_*`,
  `Tests/Cases/KeyPath/`, plus the one new case
  `Tests/Cases/CollectionsAndMethods/bound_method_value_in_collection_slots.case`.

Work:
1. **Purity.** Replace `priv ops: Shared<KeyPathOps<T, V>>` with inline,
   capture-free `reader`, `writer` and `modifier` fields, all `-[]>`.
   `modify<E>` keeps the callback's row. `then` composes by capture.
   `name()`, `segments()`, `Equatable` and `Display` are unchanged.
2. **Descriptors.** `sema_key_path_value` emits no `JetShared` call. It
   emits a constant descriptor that codegen may hoist (R1).
3. **Coercion and bound method values (G5, G19).** First the general fix:
   `CollectionArg` `.ItemFn`, `.SortKey` and key-mode `.Comparator`
   classification accepts every bound method value, for any receiver type,
   so `books.sort_by(k.key)` works. Then a `KeyPath<T, V>` argument or value
   where `fn(T) -> V` (or `#!Copy fn`, or an optional fn) is expected lowers
   as the bound method value `p.get` (A1), with no KeyPath-specific
   classification.
4. **FieldPath.** Declare `FieldPath: struct<T> {priv text: String}` with
   `Display` and `Equatable`. Its text is rendered by Encoding.jet:983's
   join rule (W1 calls a Prelude-visible helper. If that rule must move into
   Prelude, W1 moves it and leaves `decode_under` calling it: one renderer).
   The FieldRefs resolver accepts index steps only for a FieldPath slot:
   - an `Int` index evaluated once;
   - a `List` or fixed-list field only;
   - a map gives E0505;
   - `Secret` and non-copyable leaves are allowed.

   A KeyPath slot keeps the E0302 refusal of indexes.

Negative UI tests (each with a `.stderr` snapshot):
- `key_path_coerce_value_mismatch`: `KeyPath<Book, String>` into
  `fn(Book) -> Int` gives the ordinary mismatch.
- `key_path_query_sort_non_string`: `Query.sort_by` with an `Int` path.
- `key_path_index_step_refused`: `KeyPath<Order, String>{.steps[0].title}`
  gives E0302.
- `field_path_map_key_refused`: E0505.
- `field_path_non_int_index`: E0505.
- `field_path_direct_construction`: E0605.
- `field_path_unknown_field`: E0302 with a nearest-name TextEdit.
- `key_path_pure_in_pure_fn`: positive. `get`/`set` inside `-[]>` with no
  diagnostic, a `.jet` and `.out` pair.

Positive cases:
- `Tests/Cases/CollectionsAndMethods/bound_method_value_in_collection_slots.case`
  (G19): an ordinary bound method value `k.key` passed to `List.sort_by`,
  `List.sort_by_desc` and `List.map` compiles and gives the same output as
  the equivalent lambda, on every tier of §5.5.
- `Tests/Cases/KeyPath/key_path_fn_coercion.case`, covering `List.sort_by`,
  `List.sort_by_desc`, `List.map`, `Query.sort_by` and a user callback
  `fn<T, V>(f: fn(T) -> V)` with a stored path.
- `Tests/Cases/KeyPath/key_path_under_time_wait_denial.case` (G4): a
  package whose policy denies `Time.Wait` reads, writes and modifies through
  stored and literal paths with no diagnostic.
- `Tests/Cases/KeyPath/field_path_index_and_secret.case`.
- The R1 codegen fixture: a structural pin that the selector descriptor is
  a hoisted constant with no `Shared` allocation. W1 uses the tree's existing
  codegen-fixture mechanism and names it in its report, plus the
  deterministic source check that `Shared<KeyPathOps` is absent.

### 5.2 W3 (Wave A): Patch.set, syntax registry, editor grammars

Paths (exclusive):
- `Core/Encoding/Patchable.jet`;
- a new `Compiler/JetSema/Source/Sema/Calls/PatchSet.jet` (the lowering
  hook, called from the method-call route that W3 adds in
  `Compiler/JetSema/Source/Sema/Expressions/MethodRoutes.jet`. W3 owns that
  file in Wave A; W2 owns it in Wave B);
- `Compiler/Prelude/Diagnostics.jet` (Wave A owner: the new Patch.set
  refusal row only);
- `Compiler/JetFoundation/Data/Syntax/Spellings.jet`, `MathLayout.jet`
  (add `TYPE_KEY_PATH`, `TYPE_FIELD_PATH`, `TYPE_PREDICATE` beside
  `TYPE_SHARED` at 334) and `Highlights.jet` (TypeBuiltin rows from 255);
- `Tools/Agent/SyntaxDictionaryRows.jet` → regenerated
  `Compiler/JetCLI/Source/CLI/SyntaxDictionaryData.jet`;
- the editor grammars regenerated by `jet self devtools grammars`:
  `Tools/Editors/TreeSitter/grammar.js`,
  `Tools/Editors/Zed/languages/jet/highlights.scm`,
  `Tools/Editors/Vscode/Syntaxes/jet.tmLanguage.json`,
  `Tools/Editors/jet.tmGrammar`;
- tests under `Tests/UI/patch_set_*` and `Tests/Cases/Patchable/`.

Work:
1. The template declares `set<V>(^self, path: KeyPath<T, V>, value: ^^V)`.
   Sema lowers a literal one-step selector to the existing literal-selector
   write on `T.Patch` (A8).
2. Register one new refusal (nested selector, stored path value, or a field
   absent from the Patch). Choose the code from the next free E-number, with
   what/why/fix text and a snapshot.
3. Add three Spellings rows: the leading-dot selector in a KeyPath or
   FieldPath slot; `root[path]` and `root[.a.b]`; and the FieldPath index
   step. Each row states the meaning and the expected-type rule of A14. None
   carries a decision ID.
4. Add TypeBuiltin highlight rows for `KeyPath`, `FieldPath` and
   `Predicate` (R4), then regenerate the grammars. Never hand-edit them.

Negative UI tests:
- `patch_set_nested_refused`;
- `patch_set_stored_path_refused`;
- `patch_set_fn_field_refused`;
- `patch_set_generic_struct` (E0336 is unchanged, proving no regression).

Positive case: `Tests/Cases/Patchable/patch_set_typed.case` (set, then
`apply`, then `diff`, round trip).

Guard proof: the grammar regeneration is clean, so
`jet self devtools grammars` followed by `git diff --exit-code` on
`Tools/Editors/` is empty.

### 5.3 W2 (Wave B): typed error addressing; app.field_error and its copies deleted

Paths (exclusive):
- `Core/Encoding/Validate.jet`;
- `Core/Web/Forms.jet`;
- `Core/App/App.jet` (only the `field_error` declaration at 587 and its doc
  block);
- delete `Compiler/JetSema/Source/Sema/Calls/FieldErrors.jet`, plus its
  callers at `Calls/Core.jet:442` and `Calls/Direct.jet:1351`;
- `Compiler/JetSema/Source/Sema/Registration/Checks.jet` (delete
  `sema_checks_validate_at_path` 350-387 and `sema_checks_at_keypath_verify`
  451-469 together with their call at 418-420; resolve `at:` through
  FieldRefs; build `ValidationError<Self>` at 429/438);
- `Registration/Derives.jet` (2022, 2184), `Registration/Items.jet`
  (1427-1436), `Registration/OwnedTraitContracts.jet` (325);
- `Expressions/Dyn.jet` (65-80);
- `Expressions/MethodRoutes.jet` (receiver-routed
  `FieldError.is_at<T>(path: FieldPath<T>) -> Bool` beside the `under`
  route at 102; Wave B owner);
- `Compiler/JetFoundation/Source/Registry/OwnedTraitRows.jet` (63);
- `Compiler/JetIR/Source/BuildRoutes.jet` (6444);
- `Compiler/JetDriver/Source/Driver/Loader/CoreIdentifierDemand.jet` (346;
  Wave B owner);
- `CoreUnits.rows` (90) and `Intrinsics.rows` (114), then
  `Compiler/Prelude/Core.rows` (160-161) regenerated with
  `jet Tools/Agent/CoreRows.jet --write`, never hand-edited (Wave B owner);
- `Compiler/Prelude/Diagnostics.jet` (delete the `FieldErrorPathUnknown`
  row at 21829; Wave B owner);
- the `action_field_error` runtime path, deleted with the Core function:
  `#Export(c) jet_web_forms_action_field_error`
  (`Compiler/JetRuntime/Source/UIFormActionError.jet:121`), its row in
  `Compiler/JetFoundation/Source/Registry/RuntimeCExports.jet:3029`, its
  uses in the C witness `Compiler/JetRuntime/Tests/UIFormActionErrorWitness.c`
  (lines 17, 43 and 71), the conformance file
  `Tests/Conformance/Corpus/Core/Web/Forms/action_field_error.jet`, and the
  example use `Examples/Apps/Web/StateSurface.jet:202`, which moves to the
  typed `with_error_at` (its `.out` changes only with a spec-checked reason);
- **added 2026-12-24:** the rest of `Compiler/JetRuntime/Source/UIFormActionError.jet`
  with its witness: `jet_web_forms_action_error`, `jet_web_forms_action_form_error`
  and `jet_rt_handle_{clone,drop,eq}_jet_web_form_action_error`. Reason:
  `Core/Web/Forms.jet` builds and drops the error as an ordinary Jet struct, so
  only the witness called them. The compiler composes `jet_rt_handle_drop_{atom}`
  names from the rows of `IR_RUNTIME_HANDLES` and `IR_NATIVE_PROVIDER_HANDLES`
  alone, and neither has a row for this type;
- delete `Tests/UI/web_app_field_error_unknown_path.{jet,stderr}`,
  `Tests/Cases/WebApp/field_error_path_is_checked.case` and
  `Tests/Cases/WebApp/FieldErrorPathIsChecked.fixture/`;
- migrate the users: `Examples/Apps/Web/AppFieldErrors.jet` (34, 38, 43:
  `"steps[{index}].title"` becomes a typed `.steps[index].title`),
  `Examples/Data/Validate.jet`, `Examples/Data/Predicates.jet`,
  `Examples/Data/Serde/CodecFieldErrors.jet`, `Examples/Serde/JSONUpdate.jet`
  (and their `.out` files only where output text changes, each with a
  spec-checked reason), the Tests/UILint L0531 files, and the Tests/UI
  `validate_*` and E2431 fixtures;
- the E2813 entries in `Tests/diagnostics_census_baseline.tsv` and the
  allowlist files, if any row names it.

Work:
1. `ValidationError<T>` and `WebFormActionError<Model>` get root-bound
   `errors_at(path: FieldPath<T>)`, `has_error_at` and `with_error_at`.
   `FieldChecks<T>.check(…, at: FieldPath<T>, …)` replaces the
   `KeyPath<T, F>` parameter. Phantom `T` needs no probe step: the
   pre-commit probe already showed it accepted (A10). Until B-1 is
   answered, call sites pass literal selectors.
2. Delete the string `action_field_error`, with the runtime export, export
   row, witness lines, conformance file and example use listed above.
   `action_validation` takes `ValidationError<Model>`.
3. Replace each `app.field_error(at: "steps[{index}].title", reason: why)`
   with the **existing** typed builder over the method's argument:
   `FieldChecks.over(draft).check(holds, at: .steps[index].title, reason: why)`
   chained per rule, then `.finish()`. Its `ValidationError<TaskDraft>`
   supplies the `[FieldError]` the method's error carries today. No new
   public name is introduced, because a shorter constructor would be a new
   API and needs an owner gate. A raw `FieldError{path: "…"}` literal stays
   the decode and wire record. It is not taught as the method path, and the
   example stops using it.

Negative UI tests:
- `validation_error_cross_root_refused`: E0302 against the receiver root.
- `form_action_error_cross_root_refused`.
- `check_at_unknown_nested_field`: the E0302 text is now produced by
  FieldRefs. The snapshot moves, and a review note confirms the meaning is
  unchanged.
- `app_field_error_removed`: ordinary unknown name.

Sweep proof: `git grep -n "field_error(\|FieldErrorPathUnknown\|E2813\|sema_checks_validate_at_path\|sema_checks_at_keypath_verify\|action_field_error"`
returns only Docs/Audits and Docs/Research history. That includes
`jet_web_forms_action_field_error`, so the runtime, registry, witness,
conformance and example deletions above are what let this sweep pass.

### 5.4 W4 (Wave B): spec, reference, example, tier matrix

Paths (exclusive):
- `Docs/Spec/spec.md` (5193-5219 key-path section; 1241-1253 and 1284-1289
  `#Check at:` text; the new expected-type paragraph of A14; 2121-2131 only
  if the copy text for composed paths needs one sentence);
- `Docs/Spec/Reference/core-library.md` (104-113 prose; the generated
  signature block that `Tests/Guards/core_declarations.jet` checks,
  including the `app.field_error` line in the `### app` listing);
- `Examples/Types/KeyPaths.jet` and `.out` (add a FieldPath with an index
  step, a coercion into `sort_by` with a stored path, and `T.Patch.set`; the
  output shows each feature's own result, I5);
- `Tests/Cases/KeyPath/*.case` step lists, plus fixtures
  `KeyPathsWeb.fixture/main.jet` (add `.then`) and
  `KeyPathsValidationForms.fixture`.

### 5.5 Per-tier proof matrix (binding for G14)

Every case runs O0 (`jet run -O0`), O1, O2, comptime (`#run` in the
fixture, compared to the runtime line) and web
(`jet build --target web` + `node .jet/build/app.js`, with node required).
The example case also runs one `jet dev` step.

|Case|O0|`jet dev`|comptime|O1|O2|web|
|---|---|---|---|---|---|---|
|`key_paths_example_tiers` (Examples/Types/KeyPaths)|✓|✓|✓ (new)|✓|✓|✓ (new)|
|`key_paths_comptime_and_tiers`|✓|—|✓|✓|✓|✓ (new)|
|`key_paths_web_tier` (+ `.then`)|✓|—|✓ (new)|✓ (new)|✓ (new)|✓|
|`key_paths_validation_and_forms`|✓|—|✓ (new)|✓|✓|✓ (new)|
|`key_paths_secret_isolation`|✓|—|✓ (new)|✓|✓|✓ (new)|
|`key_path_fn_coercion` (W1)|✓|—|✓|✓|✓|✓|
|`bound_method_value_in_collection_slots` (W1)|✓|—|✓|✓|✓|✓|
|`key_path_under_time_wait_denial` (W1)|✓|—|✓|✓|✓|✓|
|`field_path_index_and_secret` (W1)|✓|—|✓|✓|✓|✓|
|`patch_set_typed` (W3)|✓|—|✓|✓|✓|✓|

The close gate on the batch compiler is: the matrix above, every UI snapshot
in §5.1-5.3, repo-wide `jet check --keep-going`, and
`jet test Tests/Guards` (which covers `diagnostics_coverage`,
`greenfield`, `core_declarations`, `decisions` and `card_citations`), all
with zero new failures against the last full-suite baseline. Record the
command, compiler identity and result for each.

## 6. Gap → criterion mapping

|Gap|Source|Maps to|
|---|---|---|
|G1 Ballot body contradicts the ratified comment|§1.1|c1 (this review); no worker action|
|G2 c2/c4/c5 wording is stale|§1.2|orchestrator applies §8 under the ratified checkInstructions|
|G3 Three Spellings rows plus the expected-type paragraph are missing|A7, A14|c2 (rows), c6 (spec)|
|G4 The reader, writer and modifier carry `Time.Wait` (and `Mem`), so a package policy denying `Time.Wait` cannot use KeyPath; they become `-[]>`|A2|c2 (`key_path_pure_in_pure_fn`, `key_path_under_time_wait_denial`)|
|G5 The KeyPath coercion lowers as the bound `get`, with no KeyPath-specific classification|A1|c4 ("sort_by"; `key_path_fn_coercion`)|
|G6 R1 static descriptor plus codegen fixture|A3|c2|
|G7 `FieldPath<T>` with index steps and one renderer|A6, A7|c4 ("validation error locations")|
|G8 `ValidationError<T>` ripple through compiler-owned rows|A10|c4|
|G9 The unconstrained-root holes are closed|A5|c4 ("form fields", "validation error locations")|
|G10 Typed `T.Patch.set` plus one registered refusal|A8|c4 ("value patches")|
|G11 `parse_patch` is unbuilt under a closed card|A9|#7008 pointer row, so c1's "every gap becomes a row" holds: the fix is not #7008 work, and the orchestrator files it on the reflection track and links it here|
|G12 Map-keyed index steps are refused|A7|c2 (refusal snapshot); a new ballot only if the owner asks|
|G13 Secret fields: refused in KeyPath, allowed in FieldPath|A6, A12|c3|
|G14 Tier matrix: comptime and web for every case, `.then` on web, no skipping|A13|c6|
|G15 Duplicate resolvers deleted (FieldErrors.jet, Checks.jet at-path and its runtime verification)|row 9, row 10|c4 ("in one cutover") and c1 (copies deleted)|
|G16 R4 TypeBuiltin rows and grammars|§5.2|c6 ("editor grammars")|
|G17 Migrations out of scope|row 15|c4 rewording (§8)|
|G18 Predicate source text re-read at run time|row 16|#7008 pointer row: the fix is owned by the predicate card (#7006), which the orchestrator links here; no #7008 worker action|
|G19 Collection slots refuse every bound method value (`sort_by(k.key)`), against `Spellings.jet:68`|A1, rows 5 and 12|#7008 row, W1: c4 ("sort_by") needs it; proof `bound_method_value_in_collection_slots`. The orchestrator may instead card it separately, provided #7008 c4 waits on it|
|#7006 c3, "form validation with key-path error locations" (open, blocked by #7008)|G7, G9; ratified checkInstructions ("before closing #7008 and #7006 c3")|Shared proof with #7008 c4: `Tests/Cases/KeyPath/key_paths_validation_and_forms.case` on every tier of §5.5, plus the `validation_error_cross_root_refused` and `form_action_error_cross_root_refused` snapshots. After this cutover the locations are `FieldPath<T>` addresses written as leading-dot selectors, which is the change B-1 asks the owner to confirm, so #7006 c3 closes on that wording|

## 7. Owner ballots

- **B-1: how error addresses are typed, and how a stored `KeyPath<T, V>`
  reaches a `FieldPath<T>` parameter** (`errors_at`, `has_error_at`,
  `with_error_at`, `FieldChecks.check(at:)`, `FieldError.is_at`).
  - **First, confirm the signature change.** The ratified checkInstructions
    name `FieldError.is_at(path: KeyPath<T, V>)`. This review builds
    `FieldError.is_at<T>(path: FieldPath<T>)` instead (verdict 1, §5.3),
    because an error address can carry index steps. The same change defines
    #7006 c3's "key-path error locations" as `FieldPath<T>` addresses.
  - **(A) Expected-type coercion KeyPath → FieldPath.** It follows the same
    rule as the ratified fn coercion and is lossless: a static path's address
    has no indexes. Cost: a second implicit conversion out of `KeyPath`.
  - **(B) An explicit method on `KeyPath` returning its address.** Cost: a
    new public name. Benefit: no hidden conversion.
  - **(C) Overload each addressing API for both types.** Cost: two
    signatures per meaning, which violates I8. Not recommended.
  - Edge cases: a composed `then` path coerces to its joined text; a
    `KeyPath` to a field whose type is a list keeps no index.
  - **Recommendation: confirm the change, then A.** It is the ratified
    direction applied once more, with no new name.

The draft's conditional ballot B-2 (phantom root parameters) is withdrawn:
the pre-commit probe showed phantom parameters accepted (A10).

## 8. Required criterion wording (for the orchestrator; ratified checkInstructions)

- **c2:** "Core keeps `KeyPath<T, V>` as a pure static descriptor (no
  `Shared`; reads and writes are `-[]>`; selector descriptors are hoisted,
  proven by a codegen fixture) and adds address-only `FieldPath<T>`. A
  leading-dot path such as `.address.city` type-checks against the field
  chain where either is expected; index steps such as `.steps[i].title`
  type-check where a `FieldPath` is expected. A wrong field or index is a
  registered diagnostic, and the spellings are registered syntax rows."
- **c4:** "In one cutover: a `KeyPath<T, V>` is accepted where `fn(T) -> V`
  is expected (`List.sort_by`, `sort_by_desc`, `map`, `Query.sort_by`, user
  callbacks); `T.Patch.set(.field, value)` sets a patch field with types
  checked (editor text stays on `parse_patch`); form fields and validation
  error locations are typed by their root (`ValidationError<T>`,
  `WebFormActionError<Model>`, `FieldError.is_at`); `app.field_error` and
  E2813 are deleted; migrations keep the checked `Migration` DSL."
- **c5:** "`db` queries turn a comparison such as `.price < 20` into a typed
  column filter through `Predicate<T>` and `Table.where`" (proof shared with
  the predicate card's c3, per the ratified checkInstructions).

c1, c3 and c6 are unchanged. This document is c1's evidence once it lands
in `Docs/Audits/`.
