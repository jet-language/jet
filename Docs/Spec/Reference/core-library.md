# Jet Core library reference

`Core/` and `Compiler/Prelude/` are the source of truth for exact module
signatures, types, and behavior. This reference covers cross-cutting Core
contracts, generated collection/module indexes, non-obvious invariants, and
the declared signature of every public Core function.
(Full historical per-module prose lives in git history:
`git show 20be9d938a5:Docs/Spec/Reference/core-library.md`.)

Terms such as stream, reader and event are used as
[Jet vocabulary](../vocabulary.md) defines them.

<!-- FEATURE_CLAIMS:BEGIN -->
<!-- FEATURE_CLAIM: claim.core-foundation | Core foundations are reachable Jet software. -->
<!-- FEATURE_CLAIM: claim.core-concurrency | Tasks and events share one runtime. -->
<!-- FEATURE_CLAIM: claim.core-files-data | Files, paths, archives, compression, and DB APIs are production claims. -->
<!-- FEATURE_CLAIM: claim.core-encoding-text | Codecs and text follow published standards. -->
<!-- FEATURE_CLAIM: claim.core-network-http | Network and HTTP claims require live interoperability. -->
<!-- FEATURE_CLAIM: claim.core-security | Security APIs require fail-closed entropy. -->
<!-- FEATURE_CLAIM: claim.core-data-compute | Typed data claims require real documented semantics. -->
<!-- FEATURE_CLAIM: claim.core-ui-web | UI and web share one typed component model. -->
<!-- FEATURE_CLAIM: claim.game-product | Game claims require a playable runtime and editor. -->
<!-- FEATURE_CLAIM: claim.plugin-ffi | Plugins and FFI use one typed interop structure. -->
<!-- FEATURE_CLAIMS:END -->

## Importing modules and conventions

- Import Core modules with `use` aliases (e.g., `use files: core.files` or
  `use { files: core.files, text: core.text }`) and call through the alias.
- `core.*` modules live under `Core/`; Prelude types (`Int`, `Float`, `Bool`,
  `String`, `Option`, `Result`, `[T]`, `[K:V]`, `#Error`) are in scope without
  an import.
- **Pay for what you call:** Checking or building a program loads and compiles
  only the Core declarations reachable from the program; `jet check Core` checks
  all of `Core/` including uncalled functions and Core's own lints.
- **Errors and optional values:** Fallible APIs return typed `#Error` results
  (`T E!`). Use `!` to pass a failure up and `!!` to recover it, and `?` /
  `??` / `Option` for absence; never use sentinel return values (`-1`, empty string) for failure.
- **Byte streams:** Streaming readers/writers implement the shared `Reader` and
  `Writer` contracts (`Core/IO/`) so codecs, compression, TLS, and files compose
  without buffering whole payloads into memory.
- **Time zones, DST, format patterns, and leap seconds (`core.time`):**
  - `time.zone(name)` resolves IANA zones from embedded TZif data,
    `JET_TZDB_DIR`, `TZDIR`, or system zoneinfo roots; a missing zone database,
    unknown zone, or invalid traversal name returns a typed `TimeError` and
    never crashes.
  - `time.zoned_local(date, time, zone, disambiguation)` resolves DST gaps and
    overlaps deterministically: `"compatible"` (default) shifts a gap forward
    across the transition (`"later"`) and picks the first occurrence of an
    overlap (`"earlier"`); `"earlier"` and `"later"` select the pre- or
    post-transition offset explicitly; `"reject"` returns a typed `TimeError`.
  - Formatting (`time.strftime`, `.format`, `.format_checked`) and pattern
    parsing (`.parse_format`) share one single-pass `%`-code pattern table
    (`%Y`/`%-Y`, `%m`, `%d`, `%H`, `%M`, `%S`, `%L`, `%f`, `%N`, `%z`, `%:z`,
    `%Z`, `%%`, composites `%F`/`%T`/`%R`/`%D`/`%c`). Literal text and emitted
    zone names are never re-scanned.
  - UTC leap seconds (`23:59:60`) are accepted only on valid IERS UTC leap
    dates, preserve `second() == 60` in formatting, and order strictly between
    `23:59:59` and the following `00:00:00` (`Examples/Systems/Time/{FormatPatterns,LeapSeconds}.jet`).
- **Measurement uncertainty:** The measurement operations in `core.units` use
  **first-order linear propagation with uncorrelated inputs**.
  **Correlated errors are out of scope**.
- **One semantic home:** Every Core API executes the same compiled Jet runtime
  implementation across O0, O1, O2, comptime, and web (I9).
- **Splittable randomness:** In `core.math.random`, a caller-owned `RNG`
  (`random.rng(seed)`) supports pure, order-independent keyed splitting via
  `rng.split(key, …)` and direct `random.rng(seed, key…)`, accepting both
  `Int` and `String` keys (`Int | String`). `RNG.split` takes immutable `self`
  and never mutates `self.state`; child streams depend solely on the parent's
  root seed and type-tagged, length-prefixed keys (never on call order, prior
  draws, task scheduling, or tier), and nested splits are associative
  (`r.split("chunk", x, y)` equals `r.split("chunk").split(x).split(y)`).
  `core.crypto.random` remains a separate fail-closed OS CSPRNG.
  See [`Examples/Math/SplittableRandom.jet`](../../../Examples/Math/SplittableRandom.jet).
- **Task-scoped working directory and environment (`#Context(dir:, env:)`):**
  `context.dir` (`String`) and `context.env` (`[String:String]`) carry the
  active task's working directory and environment. `#Context(dir: ..., env: {CC: "clang"}) { ... }`
  scopes both lexically (restoring on exit and inherited by spawned tasks);
  relative paths in `core.files`, `core.db`, and `core.process`, environment
  reads in `core.sys` and `core.process`, and spawned child processes resolve
  against the task context. Imperative mutators (`core.sys.set_current_dir`,
  `core.sys.set`, `core.sys.unset`)
  update only the current task's context frame — no Core API reads or mutates
  a shared process-wide working directory or environment outside the task
  context, so parallel tests and tasks setting different directories never
  interfere.
- **Global-state safety (`^name:` module globals):** Changeable module globals
  stay owned by the main task and are safe across concurrency, purity, caching,
  and tests: scoped `#Task(.Group)` workers may read module globals in parallel or
  borrow disjoint fields/indices for writing (`E1101` on overlap), while
  outliving tasks (`E1102`), detached group children (`E1106`), foreign C
  callbacks (`E3203`) and `#Export(c)` functions (`E3219`) are refused unless
  coordinated through `Shared{...}` (or raw word cells inside `#Raw`
  runtime code). Reading changeable module state reaches `State.Read` and
  changing it `State.Replace`, so a pure `-[]>` function that does either is
  `E0740`; `#Memo` functions cannot do either (`E0938`). A browser
  refuses task groups, so on the web only the main task touches a global; a
  `#run` value's group workers, `#Task` branches and `.para()` workers read
  globals while building as they do at run time. `jet test` resets mutable
  module globals, `Shared{...}` holders and `#Memo` caches between tests, which
  run in separate processes by default and in one process under `--serial`,
  so tests never leak state across runs. See
  [`Examples/Concurrency/GlobalStateSafety.jet`](../../../Examples/Concurrency/GlobalStateSafety.jet).
- **Typed key paths (`KeyPath<T, V>`):** The prelude's `KeyPath<T, V>` is a
  pure (`-[]>`), compiler-checked, copyable static descriptor for a stored
  field or nested stored-field chain on struct `T` (or shared field on an
  enum). Leading-dot selectors (`.title`, `.address.city`) construct a
  `KeyPath<T, V>` wherever expected, and `KeyPath<T, V>{.address.city}`
  constructs one explicitly. Key paths support pure `root[path]`,
  `root[path] = v`, `root[path] += delta`, `.get(root)`, `.set(^root, v)`,
  `.modify(^root, f)`, `.then(next)`, `.name()`, `.segments()`, `Equatable`,
  and `Display`; coerce directly to `fn(T) -[]> V` wherever a key or projection
  callback is expected (including `list.sort_by(path)`, `list.map(path)`, and
  `Query.sort_by(path)`); widen implicitly to `FieldPath<T>`; and power
  `#EveryField(of: T, except: [.cache])`. See
  [`Examples/Types/KeyPaths.jet`](../../../Examples/Types/KeyPaths.jet).
- **Typed field paths (`FieldPath<T>`), validation, and shallow patches:** The
  prelude's `FieldPath<T>` is a compiler-checked, copyable field address inside
  `T` for validation and error reporting without promising a total getter or
  setter. Leading-dot selectors (including dynamic list-index steps such as
  `.steps[i].title`, formatted as `"steps[{i}].title"`) construct `FieldPath<T>`
  wherever expected, and `FieldPath<T>{.steps[i].title}` constructs one
  explicitly; `FieldPath<T>` provides `.name()`, `.segments()`, `Equatable`,
  and `Display`, and any `KeyPath<T, V>` widens to `FieldPath<T>`.
  `FieldChecks.over(value).check(holds, at: .steps[i].title, reason: "…").finish()`
  checks `at:` as `FieldPath<T>` and returns `T ValidationError<T>!`.
  `ValidationError<T>` (`core.encoding.validate`) and
  `WebFormActionError<Model>` (`core.web.forms`) query errors by `FieldPath`
  via `.errors_at(path)` and `.has_error_at(path)` (plus
  `.with_error_at(path, message)` on `WebFormActionError<Model>`), and wire
  `FieldError` values match typed paths via `err.is_at<T>(.steps[i].title)` or
  `err.is_at(path)` with a typed `FieldPath<T>` / `KeyPath<T, V>`. On
  `#Patchable` structs, the generated `T.Patch` supports shallow
  `patch.set(.field, value)` (lowering to `patch.field = Val(value)` and
  refusing multi-segment or indexed paths). See
  [`Examples/Data/Validate.jet`](../../../Examples/Data/Validate.jet) and
  [`Examples/Apps/Web/AppFieldErrors.jet`](../../../Examples/Apps/Web/AppFieldErrors.jet).

## Collection operations

Generated from `Core/` by `Tools/Agent/CoreSourceRows.jet` (never hand-edited):

<!-- BEGIN GENERATED COLLECTION OPERATIONS -->
<!-- Source: Compiler/JetFoundation/Source/Collections.jet; regenerate with jet Tools/Agent/CoreSourceRows.jet -->

| Law | Timing | Result | Callbacks | Stop item | Failure channel | Buffering |
| --- | --- | --- | --- | --- | --- | --- |
| Measure | eager | a fresh scalar | none | an iterator receiver is consumed whole | none | none |
| Lookup | eager | an optional copy of the found item or index | none | an iterator receiver is consumed and cannot be resumed | absence is None | none |
| Mutate | eager, in place | Unit, a Bool, or the displaced item | none | not applicable | absence is None; no error channel | the receiver's own storage |
| TryMutate | eager, in place | a Result | none | not applicable | AllocError when storage cannot grow | the receiver's own storage |
| Build | eager | a fresh owned collection | none | the whole receiver is read | none | the whole output |
| Copy | eager | an independent value; storage is shared until the first write | none | not applicable | none | none until the first write |
| Adapt | lazy | an iterator that owns the adapted source | none | pulls only the items it yields or skips; drop_last reads its count ahead | none | none, except the items drop_last holds back and the copies repeat and a counted cycle replay |
| Window | lazy | an iterator of lists | none | pulls one window or chunk at a time | none | one window or chunk |
| Disjoint | eager proof, borrowed windows | tracked exclusive ViewMut slots; edit_disjoint returns Unit | edit_disjoint invokes a callback with two lent views; the other methods have none | no callback runs for an invalid selection | String error for invalid bounds or overlapping selections | view descriptors only; the owner's elements are never copied |
| Visit | eager on lists and maps, lazy on iterators | a List or Map on eager receivers, an iterator on iterator receivers | once per item, in source order | every item is visited | a callback Err is the whole result; no partial output | eager receivers buffer the output; iterators buffer nothing |
| Each | eager | Unit | once per item, in source order | every item is visited | none | none |
| Decide | eager | a Bool, Option or position | once per item, in source order, until the answer is known | the deciding item is consumed; later items are never read and an iterator receiver is dropped | none | none |
| Stream | lazy | an iterator | once per pulled item, in source order; intersperse_with's factory once per separator it yields | the item that ends take_while is consumed and not yielded | none | the current item or group |
| Fold | eager | the accumulator or chosen item; the seed or None when empty | once per item, in source order | every item is read; equal keys keep the last item | none | none |
| Group | eager | a fresh map, tuple or lists | once per item, in source order, when a key callback is given | every item is read | none | every item is buffered into the output |
| Drain | eager | a fresh value | none | the whole source is consumed | none | the output |
| Reorder | eager: the whole source is read before the first result | the reordered or trimmed items | none | the whole source is consumed | none | the whole source |
| SortBy | eager, in place | Unit, or a Result when the key callback can fail | key or comparator calls in the sort's order; count and order are unspecified | not applicable | the first callback Err is the result | the list and its keys |
| Retain | eager, in place | Unit, or a Result when the predicate can fail | once per item, in source order | every item is decided | the first predicate Err is the result and leaves the list untouched | the list's own storage; a fallible predicate's verdicts take one bit per item |
| Search | eager | an optional index | once per probed item, in binary-search order | stops at the match | absence is None | none |
| MergeEntries | eager | a fresh map | once per key present in both maps | every entry is read | none | the output map |
| Pull | one item per call | an Option of the next item | none | exactly the returned item is consumed; the remainder stays in the source | end is None | none |

| Receiver | Operation | Receiver ownership | Law | Empty result | Status |
| --- | --- | --- | --- | --- | --- |
| `Set<T>` | `map(fn(item) { T })` | borrows | Visit | empty list | current |
| `Set<T>` | `filter(fn(item) { Bool })` | borrows | Visit | empty list | current |
| `Set<T>` | `each(fn(item) { T })` | borrows | Each | Unit | current |
| `Set<T>` | `all(fn(item) { Bool })` | borrows | Decide | true | current |
| `Set<T>` | `flat_map(fn(item) { T })` | borrows | Visit | empty iterator | current |
| `Set<T>` | `fold(seed, fn(acc, item) { acc })` | borrows | Fold | the seed | current |
| `Set<T>` | `min()` | borrows | Lookup | None | current |
| `Set<T>` | `max()` | borrows | Lookup | None | current |
| `Set<T>` | `clear()` | exclusive, in place | Mutate | Unit | current |
| `Set<T>` | `bits()` | borrows | Measure | 0 | current |
| `Set<T>` | `to_set()` | borrows | Copy | empty Set | current |
| `Set<T>` | `add(item)` | exclusive, in place | Mutate | true | current |
| `Set<T>` | `insert(item)` | exclusive, in place | Mutate | true | current |
| `Set<T>` | `remove(item)` | exclusive, in place | Mutate | Unit | current |
| `Set<T>` | `discard(item)` | exclusive, in place | Mutate | Unit | current |
| `Set<T>` | `has(item)` | borrows | Measure | false | current |
| `Set<T>` | `contains(item)` | borrows | Measure | false | current |
| `Set<T>` | `pop(item)` | exclusive, in place | Mutate | None | current |
| `Set<T>` | `take(item)` | exclusive, in place | Mutate | None | current |
| `Set<T>` | `replace(item)` | exclusive, in place | Mutate | None | current |
| `Set<T>` | `union(same kind)` | borrows | Build | the argument | current |
| `Set<T>` | `intersection(same kind)` | borrows | Build | empty Set | current |
| `Set<T>` | `difference(same kind)` | borrows | Build | empty Set | current |
| `Set<T>` | `symmetric_difference(same kind)` | borrows | Build | the argument | current |
| `Set<T>` | `equal(same kind)` | borrows | Measure | true when both are empty | current |
| `Set<T>` | `is_subset(same kind)` | borrows | Measure | true | current |
| `Set<T>` | `issubset(same kind)` | borrows | Measure | true | current |
| `Set<T>` | `is_superset(same kind)` | borrows | Measure | true only for an empty argument | current |
| `Set<T>` | `issuperset(same kind)` | borrows | Measure | true only for an empty argument | current |
| `Set<T>` | `is_disjoint(same kind)` | borrows | Measure | true | current |
| `Set<T>` | `isdisjoint(same kind)` | borrows | Measure | true | current |
| `Set<T>` | `update(same kind)` | exclusive, in place | Mutate | Unit | current |
| `Set<T>` | `difference_update(same kind)` | exclusive, in place | Mutate | Unit | current |
| `Set<T>` | `intersection_update(same kind)` | exclusive, in place | Mutate | Unit | current |
| `Set<T>` | `symmetric_difference_update(same kind)` | exclusive, in place | Mutate | Unit | current |
| `Set<T>` | `len()` | borrows | Measure | 0 | current |
| `Set<T>` | `is_empty()` | borrows | Measure | true | current |
| `Set<T>` | `capacity()` | borrows | Measure | 0 or more | current |
| `Set<T>` | `to_list()` | borrows | Build | empty list | current |
| `Set<T>` | `first()` | borrows | Lookup | None | current |
| `Set<T>` | `values()` | borrows | Adapt | empty iterator | current |
| `Set<T>` | `sort()` | borrows | Reorder | empty list | current |
| `[K:V]` | `add(key, value)` | exclusive, in place | Mutate | None | current |
| `[K:V]` | `try_insert(key, value)` | exclusive, in place | TryMutate | Ok(None) | current |
| `[K:V]` | `add_new(key, value)` | exclusive, in place | Mutate | true | current |
| `[K:V]` | `remove(key)` | exclusive, in place | Mutate | None | current |
| `[K:V]` | `pop(key)` | exclusive, in place | Mutate | None | current |
| `[K:V]` | `get(key)` | borrows | Lookup | None | current |
| `[K:V]` | `has_key(key)` | borrows | Measure | false | current |
| `[K:V]` | `contains_key(key)` | borrows | Measure | false | current |
| `[K:V]` | `contains_value(value)` | borrows | Measure | false | current |
| `[K:V]` | `pop_first()` | exclusive, in place | Mutate | None | current |
| `[K:V]` | `update(map)` | exclusive, in place | Mutate | Unit | current |
| `[K:V]` | `merge(map, [fn(key, old, new) { value }])` | borrows | MergeEntries | the argument | current |
| `[K:V]` | `equal(map)` | borrows | Measure | true when both are empty | current |
| `[K:V]` | `intersection(map)` | borrows | Build | empty map | current |
| `[K:V]` | `slice([key])` | borrows | Build | empty map | current |
| `[K:V]` | `top_n(Int)` | borrows | Reorder | empty list | current |
| `[K:V]` | `map(fn(key, value) { T })` | borrows | Visit | empty map | current |
| `[K:V]` | `filter(fn(key, value) { Bool })` | borrows | Visit | empty map | current |
| `[K:V]` | `flat_map(fn(key, value) { map })` | borrows | Visit | empty map | current |
| `[K:V]` | `each(fn(key, value) { T })` | borrows | Each | Unit | current |
| `[K:V]` | `any(fn(key, value) { Bool })` | borrows | Decide | false | current |
| `[K:V]` | `all(fn(key, value) { Bool })` | borrows | Decide | true | current |
| `[K:V]` | `fold(seed, fn(acc, key, value) { acc })` | borrows | Fold | the seed | current |
| `[K:V]` | `clear()` | exclusive, in place | Mutate | Unit | current |
| `[K:V]` | `swap(key, key)` | exclusive, in place | Mutate | Unit | current |
| `View<T>` | `map(fn(item) { T })` | borrows | Visit | empty list | current |
| `View<T>` | `fold(seed, fn(acc, item) { acc })` | borrows | Fold | the seed | current |
| `[T]` | `push(item)` | exclusive, in place | Mutate | Unit | current |
| `[T]` | `append(item)` | exclusive, in place | Mutate | Unit | current |
| `[T]` | `try_push(item)` | exclusive, in place | TryMutate | Ok(Unit) | current |
| `[T]` | `try_reserve(Int)` | exclusive, in place | TryMutate | Ok(Unit) | current |
| `[T]` | `insert(Int, item)` | exclusive, in place | Mutate | Unit | current |
| `[T]` | `remove(item, [RemoveBy])` | exclusive, in place | Mutate | None | current |
| `[T]` | `pop()` | exclusive, in place | Mutate | None | current |
| `[T]` | `reverse()` | exclusive, in place | Mutate | Unit | current |
| `[T]` | `swap(Int, Int)` | exclusive, in place | Mutate | Unit | current |
| `[T]` | `fill(Range, item)` | exclusive, in place | Mutate | Unit | current |
| `[T]` | `fill_repeat(Range, [item])` | exclusive, in place | Mutate | Unit | current |
| `[T]` | `clear()` | exclusive, in place | Mutate | Unit | current |
| `[T]` | `get(Int)` | borrows | Lookup | None | current |
| `[T]` | `index_of(item)` | borrows | Lookup | None | current |
| `[T]` | `index(item)` | borrows | Lookup | None | current |
| `[T]` | `contains(item)` | borrows | Measure | false | current |
| `[T]` | `count(item)` | borrows | Measure | 0 | current |
| `[T]` | `update_first(fn(item) { Bool }, item)` | exclusive, in place | Decide | false | current |
| `[T]` | `retain(fn(item) { Bool })` | exclusive, in place | Retain | Unit | current |
| `[T]` | `drain(Range, fn(item) { DrainStep })` | exclusive, in place | Retain | Unit | current |
| `[T]` | `extract_if(fn(item) { Bool }, fn(item) { DrainStep })` | exclusive, in place | Retain | Unit | current |
| `[T]` | `splice(Range, [item], [fn(item) { SpliceStep }])` | exclusive, in place | Retain | Unit | current |
| `[T]` | `split_write(Int)` | exclusive, in place | Disjoint | Ok(two empty write views) at zero | current |
| `[T]` | `get_disjoint_write([Int])` | exclusive, in place | Disjoint | Ok(empty view list) for no indexes | current |
| `[T]` | `edit_disjoint([Int], fn(ViewMut<item>, ViewMut<item>) { T })` | exclusive, in place | Disjoint | Err for a selection that does not name two items | current |
| `[T]` | `replace(item, item)` | exclusive, in place | Decide | false | current |
| `[T]` | `binary_search(item)` | borrows | Lookup | None | current |
| `[T]` | `binary_search_by(fn(item) { the item's Ordering against the target })` | borrows | Search | None | current |
| `[T]` | `random()` | borrows | Lookup | None | current |
| `[T]` | `min_max()` | borrows | Lookup | None | current |
| `[T]` | `min_max_by(fn(item) { T })` | borrows | Fold | None | current |
| `[T]` | `sort_by(fn(item) { key or (a, b) -> Ordering })` | exclusive, in place | SortBy | Unit | current |
| `[T]` | `sort_by_desc(fn(item) { key })` | exclusive, in place | SortBy | Unit | current |
| `[T]` | `sort()` | exclusive, in place | Mutate | Unit | current |
| `[T]` | `sort_desc()` | exclusive, in place | Mutate | Unit | current |
| `[T]` | `lazy()` | borrows | Adapt | empty iterator | current |
| `[T]` | `to_set()` | borrows | Build | empty Set | current |
| `[T]` | `concat([item])` | borrows | Build | the argument | current |
| `[T]` | `extend([item])` | exclusive, in place | Mutate | Unit | current |
| `[T]` | `starts_with([item])` | borrows | Measure | true only for an empty prefix | current |
| `[T]` | `ends_with([item])` | borrows | Measure | true only for an empty suffix | current |
| `[T]` | `equal([item])` | borrows | Measure | true when both are empty | current |
| `[T]` | `union([item])` | borrows | Build | the argument's distinct items | current |
| `[T]` | `intersection([item])` | borrows | Build | empty list | current |
| `[T]` | `difference([item])` | borrows | Build | empty list | current |
| `[T]` | `slice(Int, Int)` | borrows | Build | empty list | current |
| `Iter<T>` | `to_list()` | consumes | Drain | empty list | current |
| `Iter<T>` | `collect()` | consumes | Drain | empty list | current |
| `Iter<T>` | `next()` | exclusive, in place | Pull | None | current |
| `[T]`, `Iter<T>` | `map(fn(item) { T })` | borrows a list; consumes an iterator | Visit | empty list or iterator | current |
| `[T]`, `Iter<T>` | `filter(fn(item) { Bool })` | borrows a list; consumes an iterator | Visit | empty list or iterator | current |
| `[T]`, `Iter<T>` | `each(fn(item) { T })` | borrows a list; consumes an iterator | Each | Unit | current |
| `[T]`, `Iter<T>` | `find(fn(item) { Bool })` | borrows a list; consumes an iterator | Decide | None | current |
| `[T]`, `Iter<T>` | `any(fn(item) { Bool })` | borrows a list; consumes an iterator | Decide | false | current |
| `[T]`, `Iter<T>` | `all(fn(item) { Bool })` | borrows a list; consumes an iterator | Decide | true | current |
| `[T]`, `Iter<T>` | `position(fn(item) { Bool })` | borrows a list; consumes an iterator | Decide | None | current |
| `[T]`, `Iter<T>` | `is_sorted_by(fn(item) { T })` | borrows a list; consumes an iterator | Decide | true | current |
| `[T]`, `Iter<T>` | `filter_map(fn(item) { T })` | borrows a list; consumes an iterator | Stream | empty iterator | current |
| `[T]`, `Iter<T>` | `flat_map(fn(item) { T })` | borrows a list; consumes an iterator | Visit | empty list or iterator | current |
| `[T]`, `Iter<T>` | `take_while(fn(item) { Bool })` | borrows a list; consumes an iterator | Stream | empty iterator | current |
| `[T]`, `Iter<T>` | `skip_while(fn(item) { Bool })` | borrows a list; consumes an iterator | Stream | empty iterator | current |
| `[T]`, `Iter<T>` | `dedup_by(fn(item) { T })` | borrows a list; consumes an iterator | Stream | empty iterator | current |
| `[T]`, `Iter<T>` | `chunk_while(fn(item, item) { Bool })` | borrows a list; consumes an iterator | Stream | empty iterator | current |
| `[T]`, `Iter<T>` | `scan(seed, fn(acc, item) { acc })` | borrows a list; consumes an iterator | Stream | empty iterator | current |
| `[T]`, `Iter<T>` | `min_by(fn(item) { key or (a, b) -> Ordering })` | borrows a list; consumes an iterator | Fold | None | current |
| `[T]`, `Iter<T>` | `max_by(fn(item) { key or (a, b) -> Ordering })` | borrows a list; consumes an iterator | Fold | None | current |
| `[T]`, `Iter<T>` | `count_where(fn(item) { Bool })` | borrows a list; consumes an iterator | Fold | 0 | current |
| `[T]`, `Iter<T>` | `reduce(seed, fn(acc, item) { acc })` | borrows a list; consumes an iterator | Fold | the seed | current |
| `[T]`, `Iter<T>` | `fold(seed, fn(acc, item) { acc })` | borrows a list; consumes an iterator | Fold | the seed | current |
| `[T]`, `Iter<T>` | `group_by(fn(item) { T })` | borrows a list; consumes an iterator | Group | empty map | current |
| `[T]`, `Iter<T>` | `count_by(fn(item) { T })` | borrows a list; consumes an iterator | Group | empty map | current |
| `[T]`, `Iter<T>` | `partition(fn(item) { Bool })` | borrows a list; consumes an iterator | Group | two empty lists | current |
| `[T]`, `Iter<T>` | `counts()` | borrows a list; consumes an iterator | Group | empty map | current |
| `[T]`, `Iter<T>` | `unzip()` | borrows a list; consumes an iterator | Group | one empty list per field | current |
| `[T]`, `Iter<T>` | `take(Int)` | borrows a list; consumes an iterator | Adapt | empty iterator | current |
| `[T]`, `Iter<T>` | `skip(Int)` | borrows a list; consumes an iterator | Adapt | empty iterator | current |
| `[T]`, `Iter<T>` | `step_by(Int)` | borrows a list; consumes an iterator | Adapt | empty iterator | current |
| `[T]`, `Iter<T>` | `repeat(Int)` | borrows a list; consumes an iterator | Adapt | empty iterator | current |
| `[T]`, `Iter<T>` | `cycle([Int])` | borrows a list; consumes an iterator | Adapt | empty iterator | current |
| `[T]`, `Iter<T>` | `drop_last(Int)` | borrows a list; consumes an iterator | Adapt | empty iterator | current |
| `[T]`, `Iter<T>` | `chunks(Int)` | borrows a list; consumes an iterator | Window | empty iterator | current |
| `[T]`, `Iter<T>` | `windows(Int)` | borrows a list; consumes an iterator | Window | empty iterator | current |
| `[T]`, `Iter<T>` | `dedup()` | borrows a list; consumes an iterator | Adapt | empty iterator | current |
| `[T]`, `Iter<T>` | `flatten()` | borrows a list; consumes an iterator | Adapt | empty list or iterator | current |
| `[T]`, `Iter<T>` | `indexed()` | borrows a list; consumes an iterator | Adapt | empty iterator | current |
| `[T]`, `Iter<T>` | `indexes()` | borrows a list; consumes an iterator | Adapt | empty iterator | current |
| `[T]`, `Iter<T>` | `intersperse(item)` | borrows a list; consumes an iterator | Adapt | empty iterator | current |
| `[T]`, `Iter<T>` | `intersperse_with(fn() { item })` | borrows a list; consumes an iterator | Stream | empty iterator | current |
| `[T]`, `Iter<T>` | `first()` | borrows a list; consumes an iterator | Lookup | None | current |
| `[T]` | `last()` | borrows | Lookup | None | current |
| `Iter<T>` | `to_set()` | consumes | Drain | empty Set | current |
| `[T]`, `Iter<T>` | `try_collect()` | borrows a list; consumes an iterator | Drain | Ok(empty list) | current |
| `[T]`, `Iter<T>` | `last_index_of(item)` | borrows a list; consumes an iterator | Lookup | None | current |
| `[T]`, `Iter<T>` | `min()` | borrows a list; consumes an iterator | Lookup | None | current |
| `[T]`, `Iter<T>` | `max()` | borrows a list; consumes an iterator | Lookup | None | current |
| `[T]`, `Iter<T>` | `sum()` | borrows a list; consumes an iterator | Drain | 0 | current |
| `[T]`, `Iter<T>` | `product()` | borrows a list; consumes an iterator | Drain | 1 | current |
| `[T]`, `Iter<T>` | `average()` | borrows a list; consumes an iterator | Drain | 0.0 | current |
| `[T]`, `Iter<T>` | `join(String)` | borrows a list; consumes an iterator | Drain | empty string | current |
| `[T]`, `Iter<T>` | `split(Int)` | borrows a list; consumes an iterator | Build | two empty lists | current |
| `[T]`, `Iter<T>` | `is_sorted()` | borrows a list; consumes an iterator | Decide | true | current |
| `[T]`, `Iter<T>` | `compare([item])` | borrows a list; consumes an iterator | Decide | 0 against an empty list | current |
| `[T]`, `Iter<T>` | `is_empty()` | borrows a list; consumes an iterator | Measure | true | current |
| `[T]`, `Iter<T>` | `len()` | borrows a list; consumes an iterator | Measure | 0 | current |
| `[K:V]` | `len()` | borrows | Measure | 0 | current |
| `[K:V]` | `is_empty()` | borrows | Measure | true | current |
| `[K:V]` | `replace(key, value)` | exclusive, in place | Mutate | None | current |
| `[K:V]` | `keys()` | borrows | Adapt | empty iterator | current |
| `[K:V]` | `values()` | borrows | Adapt | empty iterator | current |
| `[K:V]` | `first()` | borrows | Lookup | None | current |
| `[K:V]` | `min()` | borrows | Lookup | None | current |
| `[K:V]` | `max()` | borrows | Lookup | None | current |
| `[K:V]` | `to_list()` | borrows | Build | empty list | current |
| `[K:V]` | `items()` | borrows | Build | empty list | current |
| `View<T>` | `len()` | borrows | Measure | 0 | current |
| `View<T>` | `is_empty()` | borrows | Measure | true | current |
| `View<T>` | `get(Int)` | borrows | Lookup | None | current |
| `View<T>` | `index_of(item)` | borrows | Lookup | None | current |
| `View<T>` | `first()` | borrows | Lookup | None | current |
| `View<T>` | `last()` | borrows | Lookup | None | current |
| `View<T>` | `contains(item)` | borrows | Measure | false | current |
| `View<T>` | `join(String)` | borrows | Build | empty string | current |

<!-- END GENERATED COLLECTION OPERATIONS -->

### Destructive in-place iteration (`drain`, `extract_if`, `splice`)

`drain`, `extract_if`, and `splice` remove or replace list items in place over
an exclusive borrow of the list that lasts through the finish boundary, so live
views into the list conflict with the call and callbacks cannot read or mutate
the list while it is being edited. Each visitor may borrow the removed item or
take ownership of it (`^^T`), and may return a plain step or a `Result` carrying
that step (in which case the call returns `Unit E!`).

- **`drain(range, visit)`**: Removes every item in `range` in order, passing
  each removed item to `visit`, which returns `DrainStep` (`.Continue` or
  `.Stop`). Stopping early with `.Stop` or a visitor `Err` stops visiting,
  closes and drops all unread items remaining in `range`, and compacts the tail
  down over the whole `range`. An empty range leaves shared storage untouched.
- **`extract_if(pred, visit)`**: Scans the list in order. Items where `pred`
  returns `true` are removed and handed to `visit` (`DrainStep`); rejected items
  stay in place. Stopping early via `.Stop` or an `Err` from either callback
  commits prior extractions, leaves all unvisited items intact, and compacts the
  remaining items down. Shared storage stays shared if nothing is extracted.
- **`splice(range, replacements)` / `splice(range, replacements, visit)`**:
  Removes `range` (handing each removed item to `visit` when provided, which
  returns `SpliceStep`: `.Continue`, `.Stop`, or `.Cancel`) and inserts
  `replacements` in its place at the finish boundary. Returning `.Stop` drops
  unread items in `range` and still commits and inserts `replacements`
  (consuming owned `replacements` into the list). Returning `.Cancel` or a
  visitor `Err` (`!`) drops all unread items in `range`, compacts the tail down
  over the whole `range` without inserting `replacements`, and closes and drops
  owned `replacements` instead of consuming them into the list.

### Adjacent groups

Read adjacent equal-key runs incrementally without materializing each run with
`core.collections.iter.chunk_by(source, key)`, or split a source into owned
runs with `chunk_while(fn(a, b) { key(a) == key(b) })`. Keep the first item of
each run with `dedup()` (the item is the key) or `dedup_by(fn(item) { key })`.
All three compare an item only with its neighbor. They keep source order and
never merge equal keys that are not adjacent:
`["ox", "be", "cat", "an"].chunk_while(fn(a, b) { a.len() == b.len() })`
yields `[ox, be]`, `[cat]` and `[an]`. `chunk_while` holds only the open run,
and `dedup` and `dedup_by` hold only the previous key. A run is yielded as
soon as the next item ends it. To merge equal keys wherever they appear, use
`group_by`, which reads the whole source into a map.

### Borrowed cursors, pieces and ranked views

These `core.collections` producers read a list or view where it is stored.
Every item or piece they hand out is a view into the source, so nothing is
copied and nothing is allocated per piece, and the result may outlive the
cursor but not the source. A change to the source waits until the views'
last use.

| Receiver | Method | Gives | Holds |
| --- | --- | --- | --- |
| `[T]`, `View<T>` | `iter()` | `SliceIter<T>`, an `Iterator` of one-item `View<T>`s | `next_back()` reads from the back; `remaining()` is the unread middle as one view; `to_views()` collects the unread items as `[View<T>]` |
| `[T]`, `ViewMut<T>` | `iter_mut()` | `SliceIterMut<T>` of one-item `ViewMut<T>`s | a write reaches the source; the cursor stays lent to the item or `remaining()` view it handed out, so two write views never overlap |
| `View<T>` | `chunks(width)` | `SliceChunks<T>` | front to back, never overlapping, the last piece short; on a `[T]`, `chunks` keeps its owning form |
| `[T]`, `View<T>` | `rchunks(width)` | `SliceChunks<T>` | back to front, the short piece at the front |
| `[T]`, `View<T>` | `chunks_exact(width)` | `ExactChunks<T>` | full pieces only; `remainder()` is the short tail, `remaining()` the unread full pieces |
| `View<T>` | `windows(width)` | `SliceWindows<T>` | every run of `width` neighbors, overlapping, so read-only: there is no write form |
| `[T]`, `View<T>` | `chunk_by(same)`; `chunk_while(same)` on a `View<T>` | `ChunkBy<T>` | runs whose neighbors `same` joins |
| `[T]`, `ViewMut<T>` | `chunks_mut(width)` | `SliceChunksMut<T>` of `ViewMut<T>` pieces | never overlapping; one piece open at a time |
| `[T]`, `View<T>` | `smallest_views(n)`, `largest_views(n)` | `[View<T>]` | the n smallest or largest items in rank order, equal items in source order; the source keeps its order; a float NaN ranks last among the smallest and first among the largest |
| `[T]`, `View<T>` | `smallest_views_by(n, key)`, `largest_views_by(n, key)` | `[View<T>]`, or the key's failure | one key call per item in source order; the first failure ends the call with no partial result |

A width of zero or below stops the program, and so does a negative `n`; an
`n` of zero gives `[]` before any item is read. Every piece producer reads
from both ends with `next()` and `next_back()`, and `SliceChunks`,
`ExactChunks` and `SliceWindows` collect their unread pieces with
`to_views()`. A computed `Iter<T>` has no stored remainder, so it has no
`remaining()`.

### Stepped updates

`DoubleBuffer<E>` holds a list twice, for a step that must read the whole old
state while it builds the new one (simulations, cellular automata, relaxation).
It is exported by `core.collections`.

| Member | Gives |
| --- | --- |
| `DoubleBuffer<E>.new(start)` | a buffer whose current state is `start`, which it takes |
| `now()` | the current state as a `View<E>`, read in place; `now().len()` is its length |
| `step(rule)` | element `i` of the next state is `rule(old, i)`, called once for every `i` in order; then the next state becomes the current one, with no element copied. A failure of `rule` is the step's, and the current state stays as it was |
| `edit(change)` | changes the current state between steps; `change` gets the list with write access, so it may also add and remove elements. A failure of `change` is the edit's |

`old` is lent for reading, a rule that panics leaves the current state as it
was, and the rule's effects are those of the function that calls `step`.

### Rust's stable iterator surface in Jet

Each item of Rust's stable `std::iter` surface has one row here: the
`Iterator` trait's methods, the iterator traits, and the `std::iter` module's
types and functions. **Holds** is what Jet promises for that row;
**Does not hold** is what it does not promise or refuses. Status `current` is
shipped, `decided` is ratified but not shipped yet, and `none` has no Jet
surface, so the row says what to write instead. Every Jet adapter is an
`Iter<T>`: Jet has no public per-adapter type and no public iterator hierarchy.

| Rust item | Jet | Status | Holds | Does not hold |
| --- | --- | --- | --- | --- |
| `Iterator::Item` | `Item` of the Prelude `Iterator` trait; `Iter<T>` yields `T` | current | one checked item type per pull, which is also the `loop` binding's type | the built-in `Iter<T>` does not implement the `Iterator` trait yet (decided) |
| `Iterator::next` | `iter.next()` on a changeable `Iter<T>` binding | current | returns the next item or `None`; exactly that item is consumed and the rest stays in the source | a source is not promised to stay ended after its first `None` (see `fuse`) |
| `Iterator::size_hint` | `size_hint()` | decided | a lower bound and an optional upper bound; equal bounds mean an exact length | no hint today; a hint never permits unchecked access |
| `Iterator::count` | `len()` on an `Iter<T>`; `count_where(f)` | current | consumes the iterator and returns the number of items | no count without reading every item; the iterator can't be read afterwards |
| `Iterator::last` | `List.last()` | none | a List gives its last item without reading the rest | no `Iter<T>` terminal keeps only the last item; `to_list().last()` buffers every item |
| `Iterator::nth` | `skip(n).first()` | current | zero-based selection; out of range is `None` | `first()` consumes the source, so no remainder stays readable (borrowed reading is decided, see `by_ref`) |
| `Iterator::step_by` | `step_by(n)` | current | lazy: the first item, then every n-th | no backward or fractional step |
| `Iterator::chain` | `List.concat(list)` | none | two Lists join eagerly | no lazy chain of two iterators; `flatten()` reads List children, not iterator children (decided) |
| `Iterator::zip` | `zip_short(a, b)`, strict `zip`, `zip_pad` | current | `zip_short` stops at the shorter source; items are records `{a, b}` | strict `zip` refuses unequal lengths (E0128) and never truncates silently |
| `Iterator::map` | `lazy().map(f)` | current | lazy on `Iter`, eager on lists; one call per pulled item | a callback that can fail runs the whole source when `map` is called; a lazy failure at the pull still needs an owner decision |
| `Iterator::for_each` | `each(f)` | current | eager, in order; a failing callback stops at that item and its failure is the result | after a failure the remainder is dropped, not kept (decided, see `by_ref`) |
| `Iterator::filter` | `filter(f)` | current | lazy on `Iter`; the predicate runs once per item | the predicate can't change the item |
| `Iterator::filter_map` | `filter_map(f)` with an Option or Result callback | current | keeps `Val` and `Ok` payloads and drops `None` and `Err` | a dropped `Err` is data and never propagates |
| `Iterator::enumerate` | `indexed()` | current | items `{idx: Int, item: T}` from 0 | no start offset; no positional tuple |
| `Iterator::peekable` | `peekable()` | current | a `core.collections` `Peekable<T>` holding at most one pulled item: the first `peek()` after a consume is that item's one pull; `peek()` lends it as a one-item `View<T>?` and `peek_mut()` as a `ViewMut<T>?`, both loans of the Peekable; `next_if`, `next_if_map` (a `ReadStep<T, U>`: `Keep` gives the item or its replacement back, `Take` consumes it) and `next_if_map_mut` consume only on acceptance, without a copy | no multi-item lookahead or unbounded buffer; no `next_if_eq` |
| `Iterator::skip_while` | `skip_while(f)` | current | lazy; once f fails, later items are never tested | the first kept item can't be skipped afterwards |
| `Iterator::take_while` | `take_while(f)` | current | the item that ends `take_while` is consumed and not yielded | that item can't be recovered |
| `Iterator::map_while` | `take_while(f)` then `map(g)` | none | the two-adapter form stops at the first failing test | no single adapter stops at the first `None` |
| `Iterator::skip` | `skip(n)` | current | lazy; reads and drops n items at the first pull | skipped items are not observable |
| `Iterator::take` | `take(n)` | current | pulls at most n items | never reads ahead past the n-th item |
| `Iterator::scan` | `scan(seed, f)` | current | lazy; yields every accumulator value in order | no early stop by `None` and no emitted value separate from the state |
| `Iterator::flat_map` | `flat_map(f)` | current | f returns a List; its items are yielded in order | f returning an iterator is not accepted (decided with `flatten`) |
| `Iterator::flatten` | `flatten()` | current | flattens List items in order | iterator and view children are decided, not shipped |
| `Iterator::fuse` | `fuse()` | decided | an ended wrapper stays ended | no `fuse()` today; a source that can resume after an empty poll is never labeled ended for good |
| `Iterator::inspect` | `map(fn(x) { …; x })` | none | the map form observes each pulled item | no pass-through observation adapter |
| `Iterator::by_ref` | `by_ref()` | decided | a scoped loan whose consumer leaves the remainder in the source | no borrowed consumer today; consumers take the iterator |
| `Iterator::collect` | `to_list()` and `collect()` to a List; `to_set()`; `try_collect()` | current | List and Set destinations, in source order for List | other destinations (`FromIterator`) are decided; an expected type never picks the destination |
| `Iterator::partition` | `partition(f)` | current | one predicate call per item; returns `{false_: [T], true_: [T]}` in source order | typed destinations are decided, not shipped |
| `Iterator::try_fold` | `fold(seed, f)` with a failing callback | decided | the failure will end the fold at the failing item, and later items stay unread | `fold` refuses a callback that can fail today |
| `Iterator::try_for_each` | `each(f)` with a failing callback | current | stops at the failing item, later items are never read, and the failure is the result | the source is consumed; a borrowed remainder is decided |
| `Iterator::fold` | `fold(seed, f)` | current | seeded; an empty source gives the seed | no failing callback (see `try_fold`) |
| `Iterator::reduce` | `fold(seed, f)`; Jet's `reduce(seed, f)` is seeded | none | the seeded forms cover a known identity | no unseeded reduce that returns `None` on an empty source |
| `Iterator::all` | `all(f)` | current | stops at the first false; an empty source is true | items after the deciding one are never read |
| `Iterator::any` | `any(f)` | current | stops at the first true; an empty source is false | items after the deciding one are never read |
| `Iterator::find` | `find(f)` | current | returns the first match and stops there | the remainder is dropped, not kept |
| `Iterator::find_map` | `filter_map(f).first()` | current | lazy; stops at the first kept payload | no single-call form |
| `Iterator::position` | `position(f)` | current | the first matching index, or `None` | the remainder is dropped |
| `Iterator::rposition` | `last_index_of(item)` by value | none | the last index of an equal item | no predicate search from the back; reading from both ends is decided |
| `Iterator::max` | `max()` | current | `None` on an empty source | for a maximum by a comparator, see `max_by` |
| `Iterator::min` | `min()` | current | `None` on an empty source | for a minimum by a comparator, see `min_by` |
| `Iterator::max_by_key` | `max_by(key)` | current | the key runs once per item, in source order; on equal keys the last item wins, as in Rust; a Float key orders by IEEE 754 totalOrder | none |
| `Iterator::max_by` | `max_by(compare)` with a binary `Ordering` comparator, the shape `sort_by` takes | current | the comparator runs as `compare(item, best)` for each item after the first, n - 1 calls in source order; the item replaces the best unless the answer is `Less`, so `Equal` keeps the last item, as in Rust; `None` on an empty source, with no call | the comparator's answers are read as given: one that is no order still gives the scan's result, never a re-check |
| `Iterator::min_by_key` | `min_by(key)` | current | `None` on an empty source; the key runs once per item, in source order | on equal keys the last item wins, where Rust keeps the first |
| `Iterator::min_by` | `min_by(compare)` with a binary `Ordering` comparator | current | `compare(item, best)` for each item after the first, n - 1 calls in source order; the item replaces the best unless the answer is `Greater`; `None` on an empty source, with no call | on `Equal` the last item wins, where Rust keeps the first; the comparator answers `Ordering` and has no error channel, so a stop inside it ends the call at that item and a lazy source reads no later item |
| `Iterator::rev` | `Range.rev()`; `List.reverse()` and `Queue.reverse()` in place | none | a range counts down without building a list; lists and queues reverse their storage | no `Iter<T>` reversal; reading from both ends is decided, and a forward-only source is refused, never collected |
| `Iterator::unzip` | `unzip()` | current | two Lists in source order | no other destinations |
| `Iterator::copied` | none needed | none | items are values, so there is no reference item to copy | no implicit copy adapter; a costlier copy is written `.copy()` inside `map` |
| `Iterator::cloned` | none needed | none | items are values | no implicit clone adapter; write `.copy()` inside `map` |
| `Iterator::cycle` | `cycle()` (endless, from a source that can replay), `cycle(n)` (n items) and `repeat(n)` (n passes) | current | `cycle()` runs the source pipeline again on each pass, its callbacks once per item per pass, and keeps no item; `cycle(n)` keeps only the copies a later round replays | `cycle()` on a one-shot source is refused (`Jet.CycleOneShotSource`, or a stop when the source is only known at run time), never buffered |
| `Iterator::sum` | `sum()` | current | 0 on an empty source | no `Sum` trait for user number types |
| `Iterator::product` | `product()` | current | 1 on an empty source | no `Product` trait for user number types |
| `Iterator::cmp` | `compare(list)` | current | lexicographic -1, 0 or 1; stops at the first differing item | compares with a List, not with a second iterator |
| `Iterator::partial_cmp` | none | none | `compare(list)` for a total order | no partial-order result |
| `Iterator::eq` | `compare(list) == 0`; `List.equal(list)` | current | stops at the first differing item | no iterator-to-iterator equality |
| `Iterator::ne` | `compare(list) != 0` | current | stops at the first differing item | no iterator-to-iterator form |
| `Iterator::lt` | `compare(list) < 0` | current | lexicographic; a proper prefix is less | no iterator-to-iterator form |
| `Iterator::le` | `compare(list) <= 0` | current | lexicographic | no iterator-to-iterator form |
| `Iterator::gt` | `compare(list) > 0` | current | lexicographic | no iterator-to-iterator form |
| `Iterator::ge` | `compare(list) >= 0` | current | lexicographic | no iterator-to-iterator form |
| `Iterator::is_sorted` | `is_sorted()` | current | stops at the first decreasing pair | no partial-order sortedness |
| `Iterator::is_sorted_by` | `is_sorted_by(key)` with a key | none | a key function covers ordered keys | no binary comparator |
| `Iterator::is_sorted_by_key` | `is_sorted_by(key)` | current | stops at the first decreasing key | no cached keys; each key is computed when its item is read |
| `std::iter::Iterator` | the Prelude `Iterator` trait (`Item`, `Error`, `next`) | current | a user cursor is a `loop` source through `Iterable` | the standard adapters on a user cursor are decided, not shipped |
| `std::iter::IntoIterator` | the Prelude `Iterable` trait (`iter()`); `lazy()` on collections | current | `loop x in value` reads through `iter()` | no implicit conversion beyond `loop` and `lazy()` |
| `std::iter::DoubleEndedIterator` | `next_back()` on the borrowed list cursors and pieces (see Borrowed cursors, pieces and ranked views) | current | front and back pulls never duplicate or skip an item | no back pulls on an `Iter<T>`; a forward-only `Iter<T>` source will be refused (decided) |
| `std::iter::ExactSizeIterator` | `size_hint()` with equal bounds | decided | an exact length only where the source proves it | `len()` today consumes the iterator; no exact length is claimed from a bound |
| `std::iter::FusedIterator` | `fuse()` | decided | an ended wrapper stays ended | no fused marker today |
| `std::iter::FromIterator` | `to_list()`, `collect()`, `to_set()` | decided | one destination protocol is decided | no general destination today |
| `std::iter::Extend` | `List.extend(list)` | current for a List | appends a List in place | growing from any iterable is decided |
| `std::iter::Sum` | `sum()` on number items | current | the terminal on Int and Float items | no public `Sum` trait |
| `std::iter::Product` | `product()` on number items | current | the terminal on Int and Float items | no public `Product` trait |
| `std::iter::Chain` | none | none | see `Iterator::chain` | no lazy chain type |
| `std::iter::Cloned` | none needed | none | see `Iterator::cloned` | no adapter type |
| `std::iter::Copied` | none needed | none | see `Iterator::copied` | no adapter type |
| `std::iter::Cycle` | `Iter<T>` from `cycle(n)` | current | see `Iterator::cycle` | no public adapter type |
| `std::iter::Empty` | `[T]{}.lazy()` | current | an `Iter<T>` that ends at once | no named empty type |
| `std::iter::Enumerate` | `Iter<{idx: Int, item: T}>` from `indexed()` | current | see `Iterator::enumerate` | no public adapter type |
| `std::iter::Filter` | `Iter<T>` from `filter(f)` | current | see `Iterator::filter` | no public adapter type |
| `std::iter::FilterMap` | `Iter<U>` from `filter_map(f)` | current | see `Iterator::filter_map` | no public adapter type |
| `std::iter::FlatMap` | `Iter<U>` from `flat_map(f)` | current | see `Iterator::flat_map` | no public adapter type |
| `std::iter::Flatten` | `Iter<U>` from `flatten()` | current | see `Iterator::flatten` | no public adapter type |
| `std::iter::FromFn` | a user struct with `impl Iterable` and `impl Iterator` | current | a user cursor is a `loop` source | no closure-built iterator; adapters on a user cursor are decided |
| `std::iter::Fuse` | `fuse()` | decided | see `Iterator::fuse` | no public adapter type |
| `std::iter::Inspect` | none | none | see `Iterator::inspect` | no adapter type |
| `std::iter::Map` | `Iter<U>` from `map(f)` | current | see `Iterator::map` | no public adapter type |
| `std::iter::MapWhile` | none | none | see `Iterator::map_while` | no adapter type |
| `std::iter::Once` | `[x].lazy()` | current | an `Iter<T>` of one item | no named one-item type |
| `std::iter::OnceWith` | none | none | `[make()].lazy()` runs `make` when built | no lazily made single item |
| `std::iter::Peekable` | `Peekable<T>` from `core.collections` | current | see `Iterator::peekable` | it is not an `Iter<T>`: read it with `next()` and the peek methods |
| `std::iter::Repeat` | `cycle()` on a replayable source | current | an endless repeat only from a source that can replay | no public adapter type |
| `std::iter::RepeatN` | `[x].lazy().repeat(n)` | current | n copies of the item | no public adapter type |
| `std::iter::RepeatWith` | none | none | a user cursor calls a maker per pull | no closure-driven endless source |
| `std::iter::Rev` | `Range.rev()` | none | see `Iterator::rev` | no `Iter<T>` reversal |
| `std::iter::Scan` | `Iter<U>` from `scan(seed, f)` | current | see `Iterator::scan` | no public adapter type |
| `std::iter::Skip` | `Iter<T>` from `skip(n)` | current | see `Iterator::skip` | no public adapter type |
| `std::iter::SkipWhile` | `Iter<T>` from `skip_while(f)` | current | see `Iterator::skip_while` | no public adapter type |
| `std::iter::StepBy` | `Iter<T>` from `step_by(n)` | current | see `Iterator::step_by` | no public adapter type |
| `std::iter::Successors` | none | none | a user cursor holds the current value | no successor-function source |
| `std::iter::Take` | `Iter<T>` from `take(n)` | current | see `Iterator::take` | no public adapter type |
| `std::iter::TakeWhile` | `Iter<T>` from `take_while(f)` | current | see `Iterator::take_while` | no public adapter type |
| `std::iter::Zip` | `Iter<{a: A, b: B}>` from `zip_short(a, b)` | current | see `Iterator::zip` | no public adapter type |
| `std::iter::chain` | `List.concat(list)` | none | see `Iterator::chain` | no lazy free `chain` |
| `std::iter::empty` | `[T]{}.lazy()` | current | ends at once | no free `empty()` |
| `std::iter::from_fn` | a user struct with `impl Iterable` and `impl Iterator` | current | see `std::iter::FromFn` | no closure-built iterator |
| `std::iter::once` | `[x].lazy()` | current | one item | no free `once()` |
| `std::iter::once_with` | none | none | see `std::iter::OnceWith` | no lazily made single item |
| `std::iter::repeat` | `cycle()` on a replayable source | current | see `std::iter::Repeat` | no free function |
| `std::iter::repeat_n` | `[x].lazy().repeat(n)` | current | n copies | no free `repeat_n()` |
| `std::iter::repeat_with` | none | none | see `std::iter::RepeatWith` | no closure-driven endless source |
| `std::iter::successors` | none | none | see `std::iter::Successors` | no successor-function source |
| `std::iter::zip` | free `zip_short(a, b)` | current | stops at the shorter source; free calls keep their labels | strict free `zip` refuses unequal lengths |

## `core` — built Core modules

The canonical module registry is [`Core.rows`](../../../Compiler/Prelude/Core.rows),
and the loader's exported list is [`CoreModules.jet`](../../../Compiler/JetFoundation/Source/Registry/CoreModules.jet), which the compiler build computes from it.
The list below is the source-facing module inventory. A module may be a
namespace-only provider boundary; its presence in the registry does not imply
that every provider operation is available on every target.
The built-module inventory is a source-facing registry, not a missing-domain ledger. Memory management is ownership with no tracing collector: intentional cycles use `Shared.Weak` back-edges or `Slots`/`ID` handles.

- `app`
- `core`
- `core.devtools`
- `core.debug`
- `core.context`
- `core.actor`
- `core.archive`
- `core.args`
- `core.args.layers`
- `core.auth`
- `core.build`
- `core.cli`
- `core.compiler`
- `core.compiler.lang`
- `core.collections`
- `core.collections.set`
- `core.collections.iter`
- `core.collections.cache`
- `core.color`
- `core.compress`
- `core.compress.gzip`
- `core.compress.zstd`
- `core.compute`
- `core.compute.solve`
- `core.crypto`
- `core.crypto.expert`
- `core.crypto.random`
- `core.crypto.uuid`
- `core.crypto.vault`
- `core.data`
- `core.data.jmespath`
- `core.data.arrow`
- `core.data.loader`
- `core.data.stream`
- `core.data.plot`
- `core.data.sketch`
- `core.data.sketch.cms`
- `core.data.sketch.hll`
- `core.data.sketch.reservoir`
- `core.data.sketch.tdigest`
- `core.db`
- `core.db.logictest`
- `core.db.sql`
- `core.db.query`
- `core.encoding`
- `core.encoding.base32`
- `core.encoding.base64`
- `core.encoding.beve`
- `core.encoding.binary`
- `core.encoding.bson`
- `core.encoding.cbor`
- `core.encoding.codable`
- `core.encoding.csv`
- `core.encoding.eetf`
- `core.encoding.hex`
- `core.encoding.ini`
- `core.encoding.migration` — `Migration`: library DSL for published `#Codable(published)` record migrations (`rename`, `remove`, `add`, `change`), read by the compiler before builds compare schema snapshots (see [`Docs/Spec/spec.md`](../spec.md#published-schemas-and-migrations))
- `core.encoding.msgpack`
- `core.encoding.patchable` — `#Patchable` struct marker generating nested `T.Patch` (each stored field wrapped `?` with default `None`), `t.swap(^patch)`, which trades the fields the patch sets with the value's own so that the patch undoes the change (`Patched`, the trait bound for it), `t.apply(patch)` (a copy with the patch swapped in; `T ValidationError<T>!` when `T` has `Validate`, e.g. `#Check` rules), `T.diff(new, old)`, `patch.merge(other)`, and shallow `patch.set(.field, value)` (`patch.field = Val(value)`; multi-segment or indexed paths are refused)
- `core.encoding.plist`
- `core.encoding.quoted_printable` — RFC 2045 quoted-printable over bytes: `encode`, `decode`, an incremental `decoder` and a streaming `reader`
- `core.encoding.validate` — `Validate` trait, `FieldChecks<T>` builder (`FieldChecks.over(value).check(holds, at: .steps[i].title, reason: "…").finish()`), and `ValidationError<T>` (`errors_at`, `has_error_at`, `form_errors`) keyed by `FieldPath<T>` (see [`Examples/Data/Validate.jet`](../../../Examples/Data/Validate.jet))
- `core.effects` — `#Effect` provider traits, host defaults (`default:`), per-operation leaf bounds on `FS`, `Env`, and `DB`, and pure deterministic test fakes for `Time`, `FS`, `Rand`, `Env`, `IO`, `Log`, `Net`, `DB`, `Exec`, and `Secret` (provider trait `SecretProvider`), swappable via `#Context(...)` with static effect discharge (see [`Examples/ErrorsAndEffects/Effects/EffectProviderTraits.jet`](../../../Examples/ErrorsAndEffects/Effects/EffectProviderTraits.jet) and [`Examples/ErrorsAndEffects/Effects/ServiceEffectProviders.jet`](../../../Examples/ErrorsAndEffects/Effects/ServiceEffectProviders.jet))
- `core.encoding.json`
- `core.encoding.jsonl`
- `core.encoding.jsonc`
- `core.encoding.toml`
- `core.encoding.xml`
- `core.events`
- `core.files`
- `core.files.data`
- `core.encoding.yaml`
- `core.files.path`
- `core.files.toolchain`
- `core.files.sealed`
- `core.game`
- `core.game.wav`
- `core.git`
- `core.grammar`
- `core.grammar.error`
- `core.grammar.plan`
- `core.grammar.runtime`
- `core.grammar.sink`
- `core.http`
- `core.http.client`
- `core.http.server`
- `core.image`
- `core.jobs`
- `core.log` — structured text and JSON logging, redaction, sinks, and `log.span` scopes unified with `#Frame(text) { … }` (`frames=[outer > inner]` in text output and `"spans":[...]` in JSON; see [`Examples/ErrorsAndEffects/Errors/FrameBreadcrumbs.jet`](../../../Examples/ErrorsAndEffects/Errors/FrameBreadcrumbs.jet))
- `core.math`
- `core.math.random`
- `core.math.combinatorics`
- `core.math.stats`
- `core.mem`
- `core.mem.native`
- `core.meta`
- `core.net`
- `core.net.mail` — reads mail that strangers wrote and never sends it: `reader` pulls a message from any `Reader` part by part, each part's decoded body streamed; `parse` holds a whole message as a tree; `addresses` splits an address list into local parts and domains. `MailLimits.safe()` bounds every size, count and depth, a broken message is a typed `MailError`, and what was accepted against a rule is in `MailReader.defects` (see [`Examples/Network/MailMessage.jet`](../../../Examples/Network/MailMessage.jet))
- `core.net.mime`
- `core.net.url`
- `core.net.tls`
- `core.net.dtls`
- `core.net.ws`
- `core.net.ip`
- `core.package` — the checked values a package's metadata states: `LicenseExpr` SPDX license expressions over the bundled SPDX License List, with `LicenseRef-` custom licenses
- `core.perf` — patched-site `perf.zone` intervals, causal progress points, and heap marks unified with `#Frame(text) { … }` on the task's shared frame stack for `jet perf run` / `jet perf view`
- `core.plugin`
- `core.predicate` — `Predicate<T>`: one rule value that tests a row as a compiled function, spells its canonical source, and is read as SQL by `Table.where` and as the rules `#Check` generates `validate` from; `PredicateInfo` is a rule a type publishes (`#Check`, `Int(lo..hi)`; `T.reflect().predicates()`), read by the prover, decode and form key paths, schema snapshots (`schema_line`), OpenAPI (`json_schema_field`), table `CHECK` constraints (`sql_check`) and property-test input ranges (`int_domain`) (see [`Examples/Data/TableWhere.jet`](../../../Examples/Data/TableWhere.jet), [`Examples/Data/Check.jet`](../../../Examples/Data/Check.jet) and [`Examples/Data/Predicates.jet`](../../../Examples/Data/Predicates.jet))
- `core.prelude`
- `jet_builtins` — the compiler-provided builtins module, first in the Core prelude ([`Core/package.jet`](../../../Core/package.jet))
- `core.process`
- `core.reactive`
- `core.reactive.loadable`
- `core.reflect`
- `core.regex`
- `core.retry` — the `#Retry(attempts:, backoff:)` wrap marker (exported in Prelude from `core.retry`) and `retry_run`, which call a value again while its failure's `Transient.transient()` answers true (see [`Examples/ErrorsAndEffects/Errors/TransientRetry.jet`](../../../Examples/ErrorsAndEffects/Errors/TransientRetry.jet))
- `core.rt`
- `core.service`
- `core.states` — `States`: Core's reading of a `States{…}` member of a struct or enum body into its owner's states, moves, and groups (see [`Examples/Types/StatesDSL.jet`](../../../Examples/Types/StatesDSL.jet))
- `core.sync`
- `core.sys`
- `core.tasks`
- `core.tasks.protocol` — `Protocol`: library DSL expanding a `Protocol{…}` two-party message exchange into `#Linear` typestate `Client` and `Server` handles, message structs, and a shared `Link` (see [`Examples/Concurrency/Protocol.jet`](../../../Examples/Concurrency/Protocol.jet) and [`Examples/Types/ClauseSublanguageMarkers.jet`](../../../Examples/Types/ClauseSublanguageMarkers.jet))
- `core.target`
- `core.term` — stdio handles, terminal style, and the `Interaction` provider trait (`TerminalInteraction` default; `ask`, `readline`, `choose`, `confirm`, `secret`, `input_secret`, and `progress(label)` dispatched via `context.interaction` / `#Context(interaction:)`; `guided_mode` and `guided_page` for guided typed pages, which `#CLI` parses use through `core.args.cli_guided`; see [`Examples/Systems/Terminal/InteractionProvider.jet`](../../../Examples/Systems/Terminal/InteractionProvider.jet)). `progress(items, description, template)` wraps a List or an Iter in a lazy Iter that reports each item as the consumer pulls it, with no bookkeeping by the caller: the count is the items actually pulled, never clamped or filled in; the total, percent and remaining time come from a source that knows its length and show `?` otherwise; the template's `{{description}}`, `{{unit}}`, `{{percent}}`, `{{count}}`, `{{total}}`, `{{elapsed}}`, `{{remaining}}` and `{{rate}}` are filled by the shared renderer, and an absent or empty template is its default line (including `{{unit}}` when non-empty). Explicit task progress uses `ProgressTask` and `ProgressStatus` (`Running`, `Finished`, `Failed`, `Canceled`) with `increment`, `set_total`, `set_unknown_total`, `set_label`, `set_column`, `set_transient`, `child`, `finish`, `fail`, and `cancel`, plus the scoped helpers `progress_task`, `progress_each`, and `progress_bytes` (unit `"B"`, counting each buffer's byte length only after its callback succeeds, settling `.Finished` on `Ok`, `.Failed` on `Err`, and `.Canceled` via `#Defer` if unwound while still running). On a terminal stderr the line is redrawn in place and closed with a newline (or cleared in place with `\u{1b}[2K` when transient) when finished; off a terminal each update is its own line; NO_COLOR strips the template's ANSI sequences, FORCE_COLOR keeps them, and `JET_MACHINE_OUTPUT=1` writes none (see [`Examples/IO/Progress.jet`](../../../Examples/IO/Progress.jet))
- `core.testing` — deterministic tests, goldens, snapshots, and fake clocks; ambient `assert` renders aligned subexpression values on failure across `O0`/`O1`/`O2` with zero passing-path formatting, and `assert_eq` prints path-level structural diffs for structs, lists, maps, and text
- `core.text`
- `core.text.diff` — the one text diff: `lines` (the smallest line edits, or a flagged coarser result past `max_cost`), `unified` (the format of GNU `diff -u`), `apply` (strict: a line that doesn't fit is a `PatchError`) and `distance_at_most` for names
- `core.text.fmt`
- `core.text.html`
- `core.text.wrap`
- `core.text.names` — splits Jet or foreign identifiers into lowercase words (`split_words`, `foreign_words`) and formats acronym-aware Jet type names (`type_name`) through the shared naming module
- `core.text.naming`
- `core.text.parse`
- `core.text.template` — bounded data templates: `parse_html` (escaped `{{name}}`, raw `{{{name}}}`) and `parse_text`, then `Template.render` over any `Encode` value; sections, comments, missing-field spans, and depth, output and step limits as `TemplateError`
- `core.time`
- `core.time.calendar`
- `core.time.expiring`
- `core.ui`
- `core.ui.host`
- `core.ui.host.clipboard`
- `core.ui.host.ime`
- `core.ui.host.drag_drop`
- `core.ui.host.shortcuts`
- `core.ui.host.accessibility`
- `core.ui.xkb`
- `core.ui.font`
- `core.undo` — `History<T>`, a document's values with the steps that undo and redo their changes, and the `#UndoGroup(label)` wrap marker that makes a block's changes one step (see [`Examples/Types/UndoGroups.jet`](../../../Examples/Types/UndoGroups.jet))
- `core.units`
- `core.watcher`
- `core.web`
- `core.browser`
- `core.browser.host`
- `core.browser.storage`
- `core.browser.storage.local`
- `core.browser.storage.session`
- `core.web.devserver`
- `core.web.forms` — headless typed forms (`WebFormTyped<Model>`), `#Check`/range predicate enforcement, and typed `WebFormActionError<Model>` (`errors_at`, `has_error_at`, `with_error_at` taking `FieldPath<Model>`)
- `core.web.query`
- `core.web.router`
- `core.web.store`
- `core.web.table`
- `core.web.virtual`

The sketch types are source-owned plain values: cloning one produces independent
storage, and mutating a sketch uses its `^self` receiver with an explicit `^` call.

### Grammar literals (`core.grammar`)

`core.grammar` exports the `Grammar` DSL head and `analyze(text, start, imports) -> GrammarPlan GrammarFaults!`. A top-level binding `Name: Grammar{…}` checks its rule notation while building and generates one struct or enum per parser rule, `{Name}Rule` and `{Name}Token` enums (plus `{Name}Slot` when `HOLE<slot=…>` is present), and methods `parse`, `parse_into`, `print`, and `print_into` (plus `parse_parts` and `check_parts` for hole-bearing grammars).

- `core.grammar.error` exports `GrammarError`, `TextPlace`, `TextSpot`, `GrammarFault`, `GrammarFaults`, and the `GrammarReport` fault variants reported by `Grammar{…}`.
- `core.grammar.plan` exports `GrammarPlan`, `GrammarSource`, `GrammarScanner`, `GrammarPrinter`, and the analyzed rule/lexer/shape tables.
- `core.grammar.sink` exports the `GrammarSink` trait consumed by `parse_into`.
- `core.grammar.runtime` supplies the generated parser, scanner, cursor, and printer runtime helpers.

Core's built-in DSL heads (`SQL`, `HTML`, `Sh`, `URL`, `DateTime`, `Path`, `Regex`) and format parsers keep their grammars in private `Syntax/` parts under their owning packages so the grammars are checked during builds and deferred unless the owning surface is used. `core.net.url` (`Core/Net/Syntax/URL.jet`) and `core.regex` (`Core/Regex/Syntax/Regex.jet`) run directly on those grammars for both runtime parsing and checked-head validation without hand-written parser fallbacks. See [`Examples/Text/Grammar/`](../../../Examples/Text/Grammar/) (`Ini.jet`, `Calc.jet`, `LogLine.jet`, `Heads.jet`).

### Two-audience error boundaries (`Display` and `Debug`)

Error types separate caller-safe text (`Display`: `"{error}"` / `error.display()`) from operator-facing diagnostics (`Debug`: `"{error:Debug}"` / `error.debug()`, including cause chains) on `Err` and Core's own error types (`IOError`, `DBError`, `HTTPError`, `NetError`, `AuthError`, `ServiceError`, `PluginError`, `EncodingError`, `DataError`, `TaskFailure`, `ParseError`, `SendError`, `RangeError`, `TextError`, `UTF8Error`, `EnvError`, `AllocError`, `RegexError`, `TimeError`, `URLError`, `MIMEError`, `WsError`, `ArchiveError`, `CryptoError`, `FileCryptoError`, `UUIDError`, `GitError`, `EventConfigError`, `ImageError`, `AppError`, `CallError`, `Notice`, `BlobError`). Core's HTTP, Web, CLI, Jobs, and MCP/tool boundaries accept `<E: [Display, Debug]>` (requiring an explicit `impl Display` on `#Error` types so caller text is never silently auto-derived), routing `Display` to external callers and `Debug` (with cause chains) to operators:

- `core.http.server` / `core.web`: `HTTPErrorRecord`, `HTTPMux.on_error`, `HTTPMux.error_records`, `HTTPMux.respond_error`, `HTTPServer.on_error`, `HTTPServer.error_records`, `App.on_error`, `App.error_records`, `App.respond_error`.
- `core.args`: `CLIErrorReport` (`from_error`, `log`, `emit`, `exit`), `ArgsSpec.report_error`, `ArgsSpec.fail_with_error`.
- `core.jobs`: `JobError.from_error`, `JobQueue.fail_with_error`, `JobQueue.log_failure`.
- `core.service`: `ToolErrorReport` (`ok`, `from_error`, `caller_json`, `log`).

See [`Examples/ErrorsAndEffects/Errors/TwoAudienceErrors.jet`](../../../Examples/ErrorsAndEffects/Errors/TwoAudienceErrors.jet).

### Effect access classes and repeatability (`EffectAccess`, `#Repeatable`)

Every Prelude and library effect declares its access class through `impl Effect { access: fn(self) -> EffectAccess { ... } }` alongside `irreversible: fn(self) -> Bool`:

- `EffectAccess.Reads` — inspects kept state or records observational telemetry (`FS.Read`, `DB.Read`, `Net.Read`, `Env.Read`, `State.Read`, `Context.Read`, `IO`, `Log`, `Time`, `Rand`, `Exec.Args`, `GPU`).
- `EffectAccess.Adds` — creates new kept data without overwriting existing records (`FS.Add`, `DB.Add`, `Net.Add`).
- `EffectAccess.Replaces` — overwrites, removes, or mutates existing kept state (`FS.Replace`, `DB.Replace`, `DB.Schema`, `Net.Replace`, `Env.Replace`, `State.Replace`, `Exec.Exit`, `FFI`, `Browser`). A bare family such as `FS` is as strong as its strongest leaf, so it `Replaces`.

Repeatability is checked separately through the `#Repeatable` marker (`Compiler/Prelude/Markers.jet`):

- Read-only functions (`EffectAccess.Reads`) are automatically repeatable.
- Leaf mutating operations audit their idempotency promise with `#Repeatable("reason")`: `sys.set`/`sys.unset` and `files.write`, `write_bytes`, `create_dir_all`, `remove`, `remove_dir`, `remove_all`, `copy`, and `truncate` carry it. Repeatability stays on operations rather than effect leaves so operations sharing one leaf keep distinct idempotency facts; [`Tools/Agent/RepeatableCensus.jet`](../../../Tools/Agent/RepeatableCensus.jet) generates the review census of every mutating public Core boundary (`Adds`/`Replaces`) and verifies audit reasons and test references (`jet Tools/Agent/RepeatableCensus.jet --check`, enforced by `Tests/Guards/repeatable_census.jet`).
- Checked `#Repeatable` functions are verified against every reached callee (`E0778` if a non-repeatable callee is reached).
- `#Repeatable(key: expr)` deduplicates retries using a stable idempotency key derived from parameters and constants (`E0779` if the key reaches `Rand` or `Time`).
- Retried `#App.Job` methods (`retries > 0`) and `#Retry` scopes must guard every reached non-repeatable operation (bare non-transactional `DB` writes, `State.Replace`, escaping child tasks, `Net`, `FS`, `Exec`, and mutating package effects) with `#Repeatable`, `#Repeatable(key: ...)`, or `app.enqueue`, unless a job opts into `at_least_once: true` (`E0780`). Work proven inside an atomic rollback scope (`db.transaction` for database writes, or `#Transact` for `Shared` memory) with no escaping non-transactional writes is automatically exempt because failed attempts roll back uncommitted writes.
- HTTP `GET` and `HEAD` routes enforce their declared handler effect row (`E0747`): a handler may read (`FS.Read`, `Env.Read`, `DB.Read`), use `Net`, `Time`, `Rand` and `Log`, and keep `State`. `GET`, `HEAD`, and `OPTIONS` routes refuse non-transport `Replaces` mutations, and `Adds` unless the marker writes `side_adds: true` (`E0781`). `PUT` and `DELETE` routes must reach only repeatable work (`E0786`). `#Transact` refuses irreversible effects, package ones included (`E0746`).
- Compile-time reflection exposes `EffectInfo.access`, `EffectInfo.open_world`, and `FunctionInfo.repeatable`, counting package effects a function reaches through callees; `jet run --preview` and `jet inspect rights --json` derive MCP `ToolAnnotations` from the same checked effect metadata, and `jet inspect rights` lists each reached package effect (`library_effects` in JSON).

### Writing Core in Jet

Jet source packages under [`Core/`](../../../Core/) are compiled by the Jet
compiler's normal frontend, like any other package.

`Core.rows` is the declaration registry, generated from `Core/**/*.jet` by
`Tools/Agent/CoreRows.jet`; `Core/**/*.jet` is the source for the
Jet-owned package surface, and provider code supplies operations that require
an external runtime or operating-system capability. A change to an exported
signature or to a Core type's `impl` blocks must update the source module,
regenerate the registry and `Compiler/Prelude/CoreTraits.rows`
(`jet Tools/Agent/CoreRows.jet --write`), and update the relevant conformance
corpus and any examples that exercise the contract. The registry and loader
list are the executable authority; this reference explains the durable rules
and points to those files instead of duplicating their generated details.
`jet check Core/<Module>/<File>.jet` loads that source as the Core module it
is, exactly as `jet test` does, so both report the same diagnostics;
`JET=<jet> jet Tools/Agent/CoreCheckParity.jet` checks this for every
`source_module` path in `Core.rows` and lists any doc example that only
`jet test` compiles and that fails.
The audited intrinsic/ABI kernel is the only provider seam; ordinary Core packages remain Jet source. Archive byte-format calls cross that seam only where the source implementation requires them.

`core.net.tls` separates `tls.connect(host, port)` (which dials TCP and runs a
TLS client handshake) from `tls.client(stream, server_name:, config:, deadline:)`
(which wraps an existing `TCPStream`), and `core.term` exposes `take_bytes`
directly, all as ordinary Jet declarations in `Core/` without dispatcher rows.
An App's route, mount and middleware registrations lower to its Jet `__http_*`
methods after the existing escaping-callback admission. The original effects and
resource conventions remain in force.

TLS and DTLS read the host through the ordinary leaves of each read's own
effect, so the rows say what a handshake touches and every denial form refuses
it. The engine's certificate and session clock is the wall clock (`Time`), its
DRBG seed is OS entropy (`Rand`, `core.crypto.random`), and a client's trust
store reads `SSL_CERT_FILE` and `SSL_CERT_DIR` (`Env.Read`) and the CA bundle
files and directories (`FS.Read`, through `core.files`). A client entry point
(`tls.connect`, `tls.client`, `dtls.connect`, every `core.http` request)
therefore declares `-[Net, Time, Rand, Env.Read, FS.Read, State.Replace]>`,
and a server one `-[Net, Time, Rand, State.Replace]>` (`FS.Read` too when a
DTLS server loads client roots from a file). These are conservative static
rows: a configuration with only in-memory roots keeps them. A check of a key
that runs before any connection seeds its generator from the key itself and
draws no entropy: `ClientIdentity.from_pem`, the identity check of
`app.bind(address, tls: server.tls(cert, key))`, and `core.app` push setup
(`push.configure`, and the push services an app graph names as it binds). So
`App.bind` is `-[Net, FS.Read, State]>`; a program that builds
`server.tls(cert, key)` still reaches its handshake's `Time` and `Rand`, and
each push draws OS entropy. Denying one of
these effects (`--deny`, a package `authority` row, a dependency's grants)
refuses the program at check time. A scoped `!FS.Read("…")` that covers a CA
path stops the handshake at run time with a `PermissionDenied` error naming
the path; the client never falls back to another bundle. Stream reads and
writes stay `-[Net, Time.Wait]>`: the engine never renegotiates, so no read or
write starts a handshake. A DTLS HelloVerifyRequest cookie dates itself with
the monotonic clock, so a server's record reads stay under `Time.Wait` as
well.

Network streams (`TCPStream`, `UnixStream`, `TLSStream`, `DTLSSession`,
`DTLSListener`, and `WsConn`) implement infallible `Close` (`close(handle)` and
scope-exit cleanup) with zero network or wait effects leaked at scope exit, and
separate explicit fallible goodbye operations (`shutdown(.Both)` on `TCPStream`
and `UnixStream`; `finish(...)` on `TLSStream`, `DTLSSession`, `DTLSListener`,
and `WsConn`) so resource ownership comes solely from `impl Close` declarations,
identical to any user-declared `Close` type.

A `TCPStream`, `UnixStream` or `TLSStream` is one byte stream with one error
type: its reads, writes, `shutdown`/`close_write`/`finish` take `^self` and
fail with `IOError`, and a `#Deadline` block bounds them; no read or write
takes a deadline of its own. `split()` consumes the stream into a read half
and a write half, so one task can read while another writes on the same
connection; the write half's `close_write()` ends the sending side and the
reader still reads to the end of the stream.

### File mappings (`core.files`)

`core.files.map(path)` returns a native `MappedFile` whose borrowed byte views
(`window`, `window_len`, `lines`, and `View<U8>` slices of `bytes`) read the
mapped pages directly without cloning the file onto the heap, while keeping
the bytes fixed against external writes and truncation (`MapKind.Clone`,
`MapKind.Held`, or `MapKind.Copy` reported by `mapped.kind()`). Reading
`mapped.bytes` as an owned `[U8]` copies the mapped bytes into a heap list.
For callers that explicitly require a direct live `MAP_SHARED` mapping without
clone, read-lease, or copy isolation, `core.files` provides `#Raw`
`map_raw(path: Path | String) -[FS.Read]> MappedFile IOError!`, which exposes
external writes live and requires every caller to vouch inside `#Raw("…")`
that no external writer modifies or truncates the file while the mapping or
any view into it is live.

A writable mapping is `#Raw`
`map_write(path: Path | String) -[FS.Read, FS.Replace]> MappedWrite IOError!`, a
shared writable mapping (`MAP_SHARED`) of an existing file at the length it has
when mapped. `write_at(offset, bytes)` and `map[i] = byte` store into the
file's pages at once; `sync()` makes the stores durable (`msync`). A store
outside the length is an `IOError` from `write_at` and a stop from an index
store; the map never grows or shrinks the file. Reading `map[i]` copies one
byte out, so no view of bytes a store changes leaves the map. While the map
lives every other map of the file (by any path, in this or another process)
is refused, and so is this process's writer of its path; closing or dropping
the map releases the file. A host that cannot share a writable mapping of a
file (a web page) reports `IOError.Unsupported`. Every caller vouches inside
`#Raw("…")` that no other process truncates or replaces the file while the
map lives: a store or read past a truncated end faults with `SIGBUS`, which
the fault report names.

### Child processes (`core.process`)

A started child's pipes carry raw bytes. `child.stdin.write_bytes(bytes)`
writes every byte, `write_some(bytes)` writes what the pipe takes in one write
and answers how many, `write(text)` writes text, and `close()` ends the
child's input. `child.stdout.read_bytes(limit)` (and the same on `stderr`)
reads up to `limit` bytes and an empty list at the end of input;
`chunks(size)` (65536 by default) is the loop form. A limit below one is
`IOError.InvalidInput` before any read, and a size below one ends a `chunks`
loop before any read.

`spec.keep_open(handle, at:)` takes a `FileReader`, `FileWriter`, `FileLock`
or `Directory` and keeps a duplicate of it open in every child the spec
starts, at descriptor `at` or at the handle's own number when `at` is left
out; the parent's copy closes when the spec is dropped and every other Core
handle stays closed in children. A pinned number below 3 or one the spec
already keeps is `IOError.InvalidInput` before any child starts.

`process.signals(kinds)` takes the listed signals as values: until the
subscription's `close()`, each one arrives on its `receiver` instead of taking
its earlier effect, at most one pending per kind, and the receiver ends once
its pending values are read. An empty list is `IOError.InvalidInput`.
`process.on_signal(signal)` instead cancels the process when the signal
arrives.

[`ProcessBytes`](../../../Examples/Systems/Process/ProcessBytes.jet),
[`ProcessKeepOpen`](../../../Examples/Systems/Process/ProcessKeepOpen.jet) and
[`ProcessSignals`](../../../Examples/Systems/Process/ProcessSignals.jet) show
each.

### Database crash consistency and storage model

`core.db` verifies whole-or-absent transaction crash recovery (`PRAGMA integrity_check = ok`)
in rollback-journal (`DELETE`, `TRUNCATE`, `PERSIST`) and write-ahead log (`WAL`) modes under
a local POSIX durable storage model with `PRAGMA synchronous` set to `NORMAL`, `FULL`
(default), or `EXTRA`, where the filesystem honors file `fsync` and directory `fsync`
barriers and per-inode write isolation. Between sync barriers, unsynced writes may be
dropped or reordered on crash. `core.db.open` does not probe mount types at runtime;
network and remote filesystems (such as NFS, SMB/CIFS, SSHFS, 9p, GlusterFS, Ceph, Lustre,
AFP, and WebDAV) receive **no untested atomicity or durability promise** and are refused by
the `db_crash_reopen` crash-consistency harness alongside timeouts, invalid oracles, unsafe
sync settings, and incomplete crash schedules.

### Service trees and typed workers

`core.service` builds supervised workers directly from top-level functions on a
`ServiceTree` (`service.tree(name)`):

- `tree.worker(name, handler, capacity:)` registers a worker whose handler
  `fn(Q) -> R Err!` (or infallible `fn(Q)` / `fn(Q) -> R`) runs once per
  message in send order on its own task and returns `Endpoint<Q, R> ServiceError!`.
- `tree.stateful_worker(name, handler, state:, capacity:)` keeps a `^S` first
  parameter across messages, restarts from `state:` if the worker fails, and
  returns `Endpoint<Q, R> ServiceError!`.
- `tree.batched_worker(name, handler, batch:, wait:, capacity:)` gathers up to
  `batch` waiting messages (waiting at most `wait`) and passes `[Q]` to the
  handler, returning `Endpoint<Q, ()> ServiceError!`.
- `endpoint.send(message)` accepts only the worker's message type `Q`
  (`Jet.ValueTypeMismatch` / `E0112` otherwise; an enum handler that omits a
  case fails with `Jet.NonExhaustiveDispatch` / `E0307`), refuses endpoints
  whose handler returns a non-`()` reply, guiding callers to `endpoint.call`,
  and returns `Refused<Q>!`.
- `endpoint.call(message)` waits for the handler's reply and returns
  `R Refused<Q>!`; if the worker fails mid-message, `call` returns a `Refused`
  whose `reason` is `ServiceError.Ambiguous`.
- For `Q: [Encode, Decode]`, `endpoint.send_durable(message, key:)` queues
  durable at-least-once deliveries under an idempotency key and returns
  `Delivery ServiceError!`.

### Examples in the repository

Executable examples are organized by capability. Useful entry points for this
part include:

- [`Examples/Text/TextCursor.jet`](../../../Examples/Text/TextCursor.jet)
  and [`binary-reader.jet`](../../../Examples/Data/Binary/BinaryReader.jet)
  for consuming scanners;
- [`Examples/Systems/Files/Files.jet`](../../../Examples/Systems/Files/Files.jet)
  and [`Examples/Systems/CLI/CLIArgs.jet`](../../../Examples/Systems/CLI/CLIArgs.jet)
  for authority-bound I/O;
- [`Examples/Data/JSON/JSONIntegerFidelity.jet`](../../../Examples/Data/JSON/JSONIntegerFidelity.jet)
  for typed encoding behavior;
- [`Examples/Concurrency/ServiceWorkers.jet`](../../../Examples/Concurrency/ServiceWorkers.jet)
  and [`Examples/Concurrency/Services/ServiceWorkers.jet`](../../../Examples/Concurrency/Services/ServiceWorkers.jet)
  for typed service workers, replies, kept state, and batching;
- [`Examples/Math/Compute/ComputeTensor.jet`](../../../Examples/Math/Compute/ComputeTensor.jet)
  and [`app_live.jet`](../../../Examples/Tooling/DevLoop/AppLive.jet)
  for compute and web surfaces;
- [`Tests/Conformance/Corpus/Core/`](../../../Tests/Conformance/Corpus/Core/)
  for small, checked examples of the exported Core contracts.

Use the source module and its conformance corpus together when documenting an
API: the source establishes the export and error boundary, while the corpus
shows the syntax and boundary behavior that a caller can rely on.

## Public Core function signatures

Each module below lists every top-level public function that its source
declares and [`Core.rows`](../../../Compiler/Prelude/Core.rows) assigns to it,
spelled as Core declares it: parameters, effect row, result and error type.
Type methods stay documented with their types in the module sources.
`Tests/Guards/core_declarations.jet` refuses a missing, extra or drifted line
and prints the declared line to use.

<!-- BEGIN CORE FUNCTION SIGNATURES -->

### `app`

```text
new_id: fn() -[Rand, Time]> String
notices: fn() -> [Notice]
remote: fn<S>(service: ^^S, client: String{""}) -> Remote<S>
remote_at: fn<S>(address: String, client: String{""}) -> Remote<S>
disconnect: fn(client: String)
reconnect: fn(client: String) -[Net, Time, Rand, Env.Read, FS.Read, State]>
pending: fn() -> Int
sign_in: fn(server: String, account: String, password: String, device: String) -[Env, Net, Time, Rand, FS.Read, State]> CallError!
signed_in: fn(server: String) -[Env, Net, Time, State]> Bool
as_caller: fn<R, E>(account: auth.AccountID, run: fn() -> R E!) -> R E!
as_system: fn<R, E>(run: fn() -> R E!) -> R E!
maybe_caller: fn() -> auth.AccountID?
caller: fn() -> auth.AccountID
new: fn(title: String) -> App
apns: fn(key_env: String, key_id_env: String, team: String, topic: String) -> APNs
fcm: fn(service_account_env: String) -> FCM
web_push: fn(key_env: String, contact: String) -> WebPush
item: fn(label: String, run: ^^fn() Notice!, key: String{""}, enabled: Bool{true}) -> MenuItem
separator: fn() -> MenuItem
quit_item: fn() -> MenuItem
menu: fn(title: String, items: [MenuItem]) -> Menu
edit_menu: fn() -> Menu
window_menu: fn() -> Menu
phase: fn() -> Phase?
ask: fn(permission: Permission) -[Env, Net, Time, State]> Grant
open_settings: fn() -[Env, Exec, State.Read]> Bool
open_file: fn(types: [FileType]) -[Env, FS.Read, Net, Time, State]> PickedFile?
kept_folder: fn(key: String) -[Env, FS.Read, State.Read]> PickedFolder?
open_folder: fn() -[Env, FS.Read, Net, Time, State]> PickedFolder?
copy_text: fn(text: String)
paste_text: fn() -[Env, Net, Time, State]> String?
share: fn(link: String)
drop_files: fn(body: UINode, types: [FileType], on_drop: ^^fn([PickedFile]) Notice!) -> UINode
context_menu: fn(body: UINode, items: [MenuItem]) -> UINode
draggable: fn<V: Encode>(body: UINode, value: V, label: String) -> UINode
drop_zone: fn<V: Decode>(body: UINode, label: String, on_drop: ^^fn(V) Notice!) -> UINode
save_file: fn(suggested: String, bytes: [U8], types: [FileType]) -[Env, FS.Replace, Net, Time, State]> Bool
take_photo: fn() -[Env, Exec, FS, Net, Time, State]> PickedFile?
location: fn() -[Env, Net, Time, State]> Place?
location_updates: fn() -[Env, Net, Time, State]> Stream<Place>
orientation_updates: fn() -[Env, Net, Time]> Stream<Orientation>
heading_updates: fn() -[Env, Net, Time]> Stream<Float>
blobs: fn(name: String) -> Blobs
blob_url: fn(id: BlobID) -> String
sync: fn(doc_show: String, over: String) -> String
endpoints: fn<S>() -> [String]
url_of: fn<V>(_view: V) -> String
presence: fn<V>(_view: V) -> [auth.AccountID]
go: fn<V>(_view: V) -[Net, FS.Read, State]>
notify: fn<V>(_open: V) -[Env, FS.Read, Net, Time, Rand, State]>
current: fn<V>() -> V?
enqueue: fn<R>(_run: fn() -> R)
```

### `core.devtools`

```text
publish: fn<T>(package: String, module_name: String, panel: String, field: String, value: T)
```

### `core.actor`

```text
spawn: fn<S, M>(state: ^^S, handler: ^^fn(S, M) -> S) -> Actor<M>
supervise: fn<S, M>(start: ^^fn() -> S Err!, handler: ^^fn(S, M) -> S Err!, strategy: Strategy) -> Actor<M> Err!
```

### `core.archive`

```text
crc32: fn(data: [U8]) -> Int
adler32: fn(data: [U8]) -> Int
deflate: fn(data: [U8]) -> [U8] ArchiveError!
inflate: fn(data: [U8]) -> [U8] ArchiveError!
compress: fn(data: [U8]) -> [U8] ArchiveError!
decompress: fn(data: [U8], *, max_output_bytes: Int?{None}) -> [U8] ArchiveError!
zip_decompress: fn(data: [U8]) -> [U8] ArchiveError!
zip_names_json: fn(archive: [U8]) -> String ArchiveError!
list: fn(archive: [U8]) -> [String] ArchiveError!
zip_open: fn(archive: [U8]) -> [U8] ArchiveError!
zip_next: fn(reader: [U8], index: Int) -> String ArchiveError!
zip_read: fn(reader: [U8], name: String) -> [U8] ArchiveError!
zip_write: fn(writer: [U8], name: String, data: [U8]) -> [U8] ArchiveError!
zip_close: fn(writer: [U8]) -> [U8] ArchiveError!
zip_extract: fn(archive: [U8], name: String) -> [U8] ArchiveError!
tar_add: fn(archive: [U8], name: String, data: [U8]) -> [U8] ArchiveError!
tar_get: fn(archive: [U8], name: String) -> [U8] ArchiveError!
tar_names_json: fn(archive: [U8]) -> String ArchiveError!
create: fn(name: String, data: [U8]) -> [U8] ArchiveError!
tar_reader: fn<R: Reader>(input: ^^R) -> TarReader<R>
tar_writer: fn<W: Writer>(output: ^^W) -> TarWriter<W>
```

### `core.args`

```text
decode: fn<T: CLIDecode>() -> T [FieldError]!
decode_argv: fn(argv: [String]) -> Dyn
get_text: fn(tree: Dyn, key: String) -> String
get_bool: fn(tree: Dyn, key: String) -> Bool
get_int: fn(tree: Dyn, key: String) -> Int
positionals: fn(tree: Dyn) -> [String]
program: fn(tree: Dyn) -> String
help_text: fn(name: String, summary: String) -> String
has: fn(tree: Dyn, key: String) -> Bool
define: fn(name: String, help: String, flag: Bool) -> ArgDef
dest: fn(def: ArgDef, dest_name: String) -> ArgDef
required: fn(def: ArgDef) -> ArgDef
default_value: fn(def: ArgDef, value: String) -> ArgDef
get_or: fn(tree: Dyn, key: String, fallback: String) -> String
get_choice: fn(tree: Dyn, key: String, choices: [String]) -> String?
missing_required: fn(tree: Dyn, defs: [ArgDef]) -> [String]
apply_defaults: fn(tree: Dyn, defs: [ArgDef]) -> Dyn
usage: fn(name: String, defs: [ArgDef]) -> String
help_from: fn(name: String, summary: String, defs: [ArgDef]) -> String
remainder: fn(tree: Dyn) -> [String]
count_flag: fn(tree: Dyn, key: String) -> Int
wants_help: fn(tree: Dyn) -> Bool
cli_spec: fn(table: String, help: String, version: String, has_version: Bool, envs: [String?]) -> CLISpec
program_name: fn(argv0: String) -> String
pad_column: fn(text: String, width: Int) -> String
is_int: fn(text: String) -> Bool
is_float: fn(text: String) -> Bool
is_bool: fn(text: String) -> Bool
edit_distance: fn(a: String, b: String) -> Int
format_unknown_option: fn(name: String, names: [String]) -> String
cli_parse_spec: fn(program_spec: CLISpec, argv: [String]) -> CLIParsed
cli_parse_spec_float: fn(program_spec: CLISpec, argv: [String]) -> CLIParsed
cli_merge_argv: fn(shape: CLISpec, argv: [String]) -> [String]
cli_guided: fn(program_spec: CLISpec, argv: [String], float: Bool) -[IO, Time.Wait, Context.Read, State.Read, State.Replace]> CLIParsed
cli_status: fn(parsed: CLIParsed) -> Int
cli_message: fn(parsed: CLIParsed) -> String
cli_command_name: fn(parsed: CLIParsed) -> String
cli_flag: fn(parsed: CLIParsed, name: String) -> Bool
cli_explicit: fn(parsed: CLIParsed, name: String) -> Bool
cli_typed: fn(parsed: CLIParsed, name: String) -> Bool
cli_value: fn(parsed: CLIParsed, name: String) -> String?
text_of: fn(value: String?) -> String
int_of: fn(value: String?) -> Int
float_of: fn(value: String?) -> Float
bool_of: fn(value: String?) -> Bool
text_opt_of: fn(value: String?) -> String?
int_opt_of: fn(value: String?) -> Int?
float_opt_of: fn(value: String?) -> Float?
bool_opt_of: fn(value: String?) -> Bool?
raw_argv: fn() -[Exec.Args]> [String]
format_usage: fn(argv: [String], help: String, *, message: String{""}) -> String
is_long_flag: fn(arg: String) -> Bool
is_short_flag: fn(arg: String) -> Bool
rest_bytes: fn(text: String, start: Int) -> String
slice_bytes: fn(text: String, start: Int, end: Int) -> String
eq_index: fn(text: String) -> Int
format_int_refusal: fn(name: String, value: String) -> String
format_float_refusal: fn(name: String, value: String) -> String
format_choice_refusal: fn(name: String, value: String, choices: String) -> String
format_flag_value_refusal: fn(name: String, value: String) -> String
format_surplus_refusal: fn(positional_values: [String], start: Int) -> String
format_missing_refusal: fn(names: [String]) -> String
spec: fn() -> ArgsSpec
```

### `core.args.layers`

```text
load_json_layers: fn<T: Decode>(paths: [Path], root: Path, include_key: String, limits: ConfigLimits{ConfigLimits.safe()}) -[FS.Read]> T ConfigError!
```

### `core.auth`

```text
auth: fn(users_table: String) -> Auth
auth_oauth: fn(settings: Auth, providers: String) -> Auth
auth_routes: fn(settings: Auth) -> String
auth_show: fn(settings: Auth) -> String
verify_jwt: fn(token: String, /, *, key: [U8], audience: String, issuer: String?{None}, clock_skew: Duration{0ms}) -[Time]> Claims AuthError!
verify_paseto: fn(token: String, /, *, key: [U8], audience: String, issuer: String?{None}, clock_skew: Duration{0ms}, footer: [U8]{[U8]{}}, implicit: [U8]{[U8]{}}) -[Time]> Claims AuthError!
register_user: fn(user_id: String, password_hash: String) -[DB, State]> Err!
password_login: fn(user_id: String, password_hash: String, now_ms: Int, ttl_ms: Int) -[DB, Rand, State]> Session Err!
session_validate: fn(session_key: String, now_ms: Int) -[DB, State.Read]> Session Err!
magic_link_issue: fn(user_id: String, now_ms: Int, ttl_ms: Int) -[DB, Rand, State]> String Err!
magic_link_consume: fn(token: String, now_ms: Int, ttl_ms: Int) -[DB, Rand, State]> Session Err!
oauth_begin: fn(provider: String) -[DB, Env, Time, Rand, State]> String Err!
oauth_finish: fn(state: String, assertion: String, now_ms: Int, ttl_ms: Int) -[DB, Env, Rand, State]> Session Err!
session_user: fn(session: Session) -> String
session_cookie: fn(session: Session) -> String
session_id: fn(session: Session) -> String
session_show: fn(session: Session) -> String
tokens_login: fn(user_id: String, password_hash: String, device: String, now_ms: Int, access_ms: Int, refresh_ms: Int) -[DB, Rand, State]> Tokens Err!
tokens_refresh: fn(refresh: String, now_ms: Int, access_ms: Int, refresh_ms: Int) -[DB, Rand, State]> Tokens Err!
devices: fn(user_id: String, now_ms: Int) -[DB, State.Read]> [String] Err!
revoke_device: fn(user_id: String, device: String) -[DB, State]> Bool Err!
```

### `core.build`

```text
action: fn(name: String, *, run: [String]{[]}, inputs: [String]{[]}, outputs: [String]{[]}, allow: [Effect]{[]}) -> BuildAction
graph: fn(plan: BuildPlan) -> BuildGraph
receipt_diff: fn(before: BuildGraph, after: BuildGraph) -> BuildGraphDiff
```

### `core.cli`

```text
encode_schema_payload: fn(spec: CLISchemaSpec) -> [U8]
```

### `core.compiler`

```text
lex: fn(source: String) -> CompilerLexed CompilerError!
parse: fn(source: String) -> CompilerSyntaxTree CompilerError!
check: fn(tree: CompilerSyntaxTree) -> CompilerChecked CompilerError!
source_map: fn(source: String) -> CompilerSourceMap CompilerError!
manifest: fn() -> CompilerManifest CompilerPackageError!
package: fn() -> CompilerPackage CompilerPackageError!
lock: fn() -> CompilerLock CompilerPackageError!
profiles: fn() -> CompilerProfileSet CompilerPackageError!
schema: fn() -> SchemaSnapshot
receipt: fn(path: String) -> RunReceipt MetadataError!
query: fn(source: FactSource, kind: FactKind, at: QueryTime?{None}, limit: Int?{None}) -> [Fact] MetadataError!
```

### `core.collections`

```text
counter: fn() -> Counter
counter_from: fn(keys: [String]) -> Counter
add: fn(c: Counter, key: String, n: Int) -> Counter
inc: fn(c: Counter, key: String) -> Counter
dec: fn(c: Counter, key: String) -> Counter
get: fn(c: Counter, key: String) -> Int
set_count: fn(c: Counter, key: String, n: Int) -> Counter
total: fn(c: Counter) -> Int
names: fn(c: Counter) -> [String]
elements: fn(c: Counter) -> [String]
most_common: fn(c: Counter, k: Int) -> Counter
subtract: fn(a: Counter, b: Counter) -> Counter
merge_add: fn(a: Counter, b: Counter) -> Counter
clear_counter: fn(_c: Counter) -> Counter
heapify: fn(xs: [Int]) -> [Int]
heappush: fn(xs: [Int], value: Int) -> [Int]
heappop: fn(xs: [Int]) -> {heap: [Int], value: Int?}
heappushpop: fn(xs: [Int], value: Int) -> {heap: [Int], value: Int}
heapreplace: fn(xs: [Int], value: Int) -> {heap: [Int], value: Int?}
nsmallest: fn(n: Int, xs: [Int]) -> [Int]
nlargest: fn(n: Int, xs: [Int]) -> [Int]
merge_sorted: fn(left: [Int], right: [Int]) -> [Int]
bisect_left: fn(xs: [Int], value: Int) -> Int
bisect_right: fn(xs: [Int], value: Int) -> Int
insort_left: fn(xs: [Int], value: Int) -> [Int]
insort_right: fn(xs: [Int], value: Int) -> [Int]
slice_clamped: fn<T>(items: [T], start: Int, end: Int) -> [T]
ordered_map: fn() -> OrderedMap
map_get: fn(m: OrderedMap, key: String) -> String?
map_set: fn(m: OrderedMap, key: String, value: String) -> OrderedMap
map_remove: fn(m: OrderedMap, key: String) -> OrderedMap
map_keys: fn(m: OrderedMap) -> [String]
map_values: fn(m: OrderedMap) -> [String]
map_contains: fn(m: OrderedMap, key: String) -> Bool
map_len: fn(m: OrderedMap) -> Int
chain: fn() -> Chain
chain_push: fn(c: Chain, keys: [String], values: [String]) -> Chain
chain_get: fn(c: Chain, key: String) -> String?
chain_contains: fn(c: Chain, key: String) -> Bool
```

### `core.collections.set`

```text
new: fn() -> StringSet
from_list: fn(items: [String]) -> StringSet
add: fn(s: StringSet, item: String) -> StringSet
discard: fn(s: StringSet, item: String) -> StringSet
remove: fn(s: StringSet, item: String) -> StringSet?
contains: fn(s: StringSet, item: String) -> Bool
len: fn(s: StringSet) -> Int
is_empty: fn(s: StringSet) -> Bool
to_list: fn(s: StringSet) -> [String]
clear: fn(_s: StringSet) -> StringSet
union: fn(a: StringSet, b: StringSet) -> StringSet
intersection: fn(a: StringSet, b: StringSet) -> StringSet
difference: fn(a: StringSet, b: StringSet) -> StringSet
symmetric_difference: fn(a: StringSet, b: StringSet) -> StringSet
issubset: fn(a: StringSet, b: StringSet) -> Bool
issuperset: fn(a: StringSet, b: StringSet) -> Bool
isdisjoint: fn(a: StringSet, b: StringSet) -> Bool
clone_set: fn(s: StringSet) -> StringSet
```

### `core.collections.iter`

```text
merge_sorted: fn<T: Comparable>(left: ^^Iter<T>, right: ^^Iter<T>) -> Stream<T IterError!>
merge_sorted_by: fn<T>(left: ^^Iter<T>, right: ^^Iter<T>, compare: fn(T, T) -> Ordering Err!) -> Stream<T IterError!>
merge_sorted_all: fn<T: Comparable>(sources: ^^[Iter<T>]) -> Stream<T IterError!>
merge_sorted_all_by: fn<T>(sources: ^^[Iter<T>], compare: fn(T, T) -> Ordering Err!) -> Stream<T IterError!>
interleave: fn<T>(first: ^^Iter<T>, second: ^^Iter<T>, end: InterleaveEnd{.Longest}) -> Stream<T>
cartesian: fn<A, B>(left: ^^Iter<A>, right: ^^[B]) -> Stream<{a: A, b: B}>
cartesian_all: fn<T>(dimensions: ^^[[T]]) -> Stream<[T]>
union_by: fn<T, K: Comparable>(left: ^^Iter<T>, right: ^^Iter<T>, key: fn(T) -> K) -> Stream<T>
intersection_by: fn<T, K: Comparable>(left: ^^Iter<T>, right: ^^Iter<T>, key: fn(T) -> K) -> Stream<T>
difference_by: fn<T, K: Comparable>(left: ^^Iter<T>, right: ^^Iter<T>, key: fn(T) -> K) -> Stream<T>
unique_by: fn<T, K: Comparable>(items: ^^Iter<T>, key: fn(T) -> K) -> Stream<T>
duplicates_by: fn<T, K: Comparable>(items: ^^Iter<T>, key: fn(T) -> K) -> Stream<T>
scan_emit: fn<T, S, U>(items: ^^Iter<T>, state: ^^S, step: fn(^S, T) -> U?) -> Stream<U>
chunk_by: fn<T, K: Equatable>(items: ^^Iter<T>, key: ^^fn(T) -> K) -> KeyRuns<T, K>
take: fn<T>(items: ^^Stream<T>, n: Int) -> Stream<T>
collect: fn<T>(items: ^^Stream<T>) -> [T]
try_collect: fn<T>(items: ^^Stream<T IterError!>) -> [T] IterError!
```

### `core.compress`

```text
compress_file: fn(src: String, dst: String, *, codec: Codec{.Gzip}) CompressError!
decompress_file: fn(src: String, dst: String, *, codec: Codec{.Gzip}) CompressError!
```

### `core.compress.gzip`

```text
compress: fn(data: String | [U8]) -> [U8] GzipFileError!
decompress: fn(data: [U8]) -> [U8] GzipFileError!
decoder: fn() -> GzipDecoder
reader: fn<R: Reader>(input: ^^R) -> GzipReader<R>
is_gzip: fn(data: [U8]) -> Bool
isize: fn(data: [U8]) -> Int
magic: fn() -> [U8]
crc: fn(data: [U8]) -> Int
decompress_text: fn(data: [U8]) -> String GzipFileError!
peek_isize: fn(data: [U8]) -> Int
```

### `core.compress.zstd`

```text
compress: fn(data: String | [U8]) -> [U8] ZstdFileError!
decompress: fn(data: [U8]) -> [U8] ZstdFileError!
decoder: fn(max_window: Int{C_WINDOW_MAX}) -> ZstdDecoder
reader: fn<R: Reader>(input: ^^R, max_window: Int{C_WINDOW_MAX}) -> ZstdReader<R>
is_zstd: fn(data: [U8]) -> Bool
magic: fn() -> [U8]
decompress_text: fn(data: [U8]) -> String ZstdFileError!
```

### `core.compute`

```text
zeros: fn(dims: [Int]) -> Tensor ComputeError!
ones: fn(dims: [Int]) -> Tensor ComputeError!
full: fn(dims: [Int], value: Float) -> Tensor ComputeError!
from_list: fn(values: [Float]) -> Tensor ComputeError!
vec: fn(length: Int, value: Float) -> Tensor ComputeError!
matrix: fn(rows: Int, cols: Int, value: Float) -> Tensor ComputeError!
shape: fn(tensor: Tensor) -> [Int]
rank: fn(tensor: Tensor) -> Int
numel: fn(tensor: Tensor) -> Int
to_list: fn(tensor: Tensor) -> [Float]
device: fn(tensor: Tensor) -> String
placement: fn(tensor: Tensor) -> String
get: fn(tensor: Tensor, index: [Int]) -> Float ComputeError!
set: fn(tensor: ^Tensor, index: [Int], value: Float) ComputeError!
reshape: fn(tensor: Tensor, new_shape: [Int]) -> Tensor ComputeError!
broadcast_to: fn(tensor: Tensor, new_shape: [Int]) -> Tensor ComputeError!
transpose: fn(tensor: Tensor) -> Tensor ComputeError!
sum_axis: fn(tensor: Tensor, axis: Int) -> Tensor ComputeError!
sum: fn(tensor: Tensor) -> Float ComputeError!
add: fn(a: Tensor, b: Tensor) -> Tensor ComputeError!
sub: fn(a: Tensor, b: Tensor) -> Tensor ComputeError!
mul: fn(a: Tensor, b: Tensor) -> Tensor ComputeError!
div: fn(a: Tensor, b: Tensor) -> Tensor ComputeError!
maximum: fn(a: Tensor, b: Tensor) -> Tensor ComputeError!
minimum: fn(a: Tensor, b: Tensor) -> Tensor ComputeError!
negate: fn(tensor: Tensor) -> Tensor ComputeError!
abs: fn(tensor: Tensor) -> Tensor ComputeError!
exp: fn(tensor: Tensor) -> Tensor ComputeError!
log: fn(tensor: Tensor) -> Tensor ComputeError!
sqrt: fn(tensor: Tensor) -> Tensor ComputeError!
matmul: fn(a: Tensor, b: Tensor) -> Tensor ComputeError!
matmul_f32_tile: fn(a: Tensor, b: Tensor) -> Tensor ComputeError!
profile_f32_strict: fn() -> String
profile_show: fn() -> String
kernel_bounds_ok: fn(dims: [Int], index: [Int]) -> Bool ComputeError!
device_cpu: fn() -> ComputeDevice
device_auto: fn() -> ComputeDevice
device_metal: fn() -> ComputeDevice
device_cuda: fn() -> ComputeDevice
device_vulkan: fn() -> ComputeDevice
device_webgpu: fn() -> ComputeDevice
accelerator: fn<A: Accelerator>(provider: A) -[GPU]> ComputeDevice ComputeError!
launch: fn<A: Accelerator>(provider: A, kernel: String, operands: [Tensor]) -[GPU]> Tensor ComputeError!
on_device: fn(tensor: Tensor, target: ComputeDevice) -> Tensor ComputeError!
transfer: fn(tensor: Tensor, target: ComputeDevice) -> Tensor ComputeError!
transfer_show: fn(tensor: Tensor) -> String
serialize: fn(tensor: Tensor) -> String ComputeError!
deserialize: fn(payload: String) -> Tensor ComputeError!
stream_new: fn() -> ComputeStream
stream_new_on: fn(target: ComputeDevice) -> ComputeStream ComputeError!
stream_sync: fn(stream: ComputeStream) ComputeError!
stream_show: fn(stream: ComputeStream) -> String
to_sparse: fn(tensor: Tensor) -> SparseTensor ComputeError!
sparse_nnz: fn(sparse: SparseTensor) -> Int
sparse_show: fn(sparse: SparseTensor) -> String
sparse_mv: fn(sparse: SparseTensor, vector: Tensor) -> Tensor ComputeError!
eye: fn(n: Int) -> Tensor ComputeError!
det: fn(tensor: Tensor) -> Float ComputeError!
inv: fn(tensor: Tensor) -> Tensor ComputeError!
solve: fn(a: Tensor, b: Tensor) -> Tensor ComputeError!
fft: fn(tensor: Tensor) -> Tensor ComputeError!
gradient: fn()
jvp: fn()
value_and_gradient: fn()
vjp: fn()
```

A `Tensor` is one value to every codec. `json.to_string(tensor)`,
`cbor.to_bytes(tensor)` and a `#Codable` record that holds one write the same
five fields: `tag` ("tensor"), `shape`, `layout` ("row-major"), `scalar`
("F64" or "F32") and `data`. `json.decode<compute.Tensor>` and its CBOR twin
read them back onto the CPU, and refuse a missing field, any other tag, layout
or scalar type, values that don't fill the shape and a value the scalar type
doesn't hold. `serialize` is that JSON text, and `deserialize` reads it. Where a
tensor was placed isn't part of it. See
[`Examples/Serde/TensorCodec.jet`](../../../Examples/Serde/TensorCodec.jet).

Networks, embeddings and chat services are a library on top of this module, not
part of Core: the toolchain ships it as the `inference` package
([`Jetpack/Provider/Batteries/inference`](../../../Jetpack/Provider/Batteries/inference/inference.jet)),
and [`Tests/Run/Inference/Battery`](../../../Tests/Run/Inference/Battery/run.jet)
uses it from training to a tool call.

### `core.compute.solve`

```text
dense: fn(a: Tensor, b: Tensor) -> Tensor ComputeError!
lu: fn(a: Tensor) -> LinearSolver ComputeError!
```

### `core.crypto`

```text
new: fn() -> Hasher
update: fn(hasher: ^Hasher, bytes: [U8])
digest: fn(hasher: ^^Hasher) -> String
sealed_bytes: fn(value: Sealed) -> [U8]
sha256: fn(input: String | [U8] | View<U8>) -> Digest256
sha224: fn(bytes: [U8]) -> String
sha1: fn(bytes: [U8]) -> String
sha384: fn(bytes: [U8]) -> String
sha512: fn(bytes: [U8]) -> Digest512
sha3_224: fn(bytes: [U8]) -> String
sha3_256: fn(bytes: [U8]) -> String
sha3_384: fn(bytes: [U8]) -> String
sha3_512: fn(bytes: [U8]) -> String
blake3: fn(bytes: [U8]) -> Digest256
hmac_sha256: fn(key: [U8], data: [U8]) -> [U8]
hkdf_sha256: fn(ikm: [U8], salt: [U8], info: [U8], len: Int) -> Secret CryptoError!
pbkdf2_hmac: fn(password: [U8], salt: [U8], iterations: Int, key_len: Int) -> [U8] CryptoError!
wipe: fn(bytes: ^[U8])
constant_time_equal_bytes: fn(a: [U8], b: [U8]) -> Bool
constant_time_equal: fn(a: Secret, b: Secret) -> Bool
seal: fn(recipients: [X25519PublicKey], bytes: [U8], aad: [U8]) -[Rand]> Sealed CryptoError!
open: fn(identity: X25519SecretKey, box: Sealed, aad: [U8]) -> [U8] CryptoError!
sign: fn(signing_key: SigningKey, bytes: [U8]) -> Signature CryptoError!
verify: fn(verify_key: VerifyKey, bytes: [U8], signature: Signature) -> Bool CryptoError!
x25519: fn(secret_key: X25519SecretKey, public_key: X25519PublicKey) -> SharedSecret CryptoError!
x25519_public: fn(secret_key: X25519SecretKey) -> X25519PublicKey CryptoError!
x25519_shared: fn(secret_key: X25519SecretKey, public_key: X25519PublicKey) -> SharedSecret CryptoError!
generatekey: fn() -[Rand]> X25519SecretKey CryptoError!
privateencrypt: fn(key: X25519SecretKey, bytes: [U8]) -[Rand]> Sealed CryptoError!
privatedecrypt: fn(key: X25519SecretKey, box: Sealed) -> [U8] CryptoError!
publicencrypt: fn(key: X25519PublicKey, bytes: [U8]) -[Rand]> Sealed CryptoError!
wrap: fn(key: Secret, recipient: X25519PublicKey) -[Rand]> WrappedKey CryptoError!
unwrap: fn(recipient: X25519SecretKey, wrapped: WrappedKey) -> Secret CryptoError!
password_hash: fn(password: Secret) -[Rand]> PasswordHash CryptoError!
password_verify: fn(password: Secret, stored: PasswordHash) -> Bool CryptoError!
hex_encode: fn(bytes: [U8]) -> String
```

### `core.crypto.expert`

```text
aes256gcm_seal: fn(key: [U8], nonce: [U8], plain: [U8], aad: [U8]) -> [U8] CryptoError!
aes256gcm_open: fn(key: [U8], nonce: [U8], cipher: [U8], aad: [U8]) -> [U8] CryptoError!
xchacha20poly1305_seal: fn(key: [U8], nonce: [U8], plain: [U8], aad: [U8]) -> [U8] CryptoError!
xchacha20poly1305_open: fn(key: [U8], nonce: [U8], cipher: [U8], aad: [U8]) -> [U8] CryptoError!
argon2id: fn(password: Secret, salt: [U8], memory_kib: Int, iterations: Int, lanes: Int, output_len: Int) -> Secret CryptoError!
ed25519_sign: fn(secret: [U8], bytes: [U8]) -> Signature CryptoError!
ed25519_verify_strict: fn(public: [U8], message: [U8], signature: [U8]) -> Bool CryptoError!
hkdf_sha256_raw: fn(ikm: [U8], salt: [U8], info: [U8], len: Int) -> Secret CryptoError!
x25519_raw: fn(secret_raw: [U8], public_bytes: [U8]) -> Secret CryptoError!
secret_bytes: fn(secret: Secret) -> [U8]
shared_secret_bytes: fn(secret: SharedSecret) -> [U8]
signing_key_bytes: fn(key: SigningKey) -> [U8]
x25519_secret_bytes: fn(key: X25519SecretKey) -> [U8]
open_v1: fn(key: [U8], envelope: [U8]) -> [U8] CryptoError!
```

### `core.crypto.random`

```text
bytes: fn(n: Int) -[Rand]> [U8] CryptoError!
u32: fn() -[Rand]> U32 CryptoError!
u64: fn() -[Rand]> U64 CryptoError!
int_range: fn(lo: Int, hi: Int) -[Rand]> Int CryptoError!
token_hex: fn(n: Int) -[Rand]> String CryptoError!
token_urlsafe: fn(n: Int) -[Rand]> String CryptoError!
choice: fn(items: [String]) -[Rand]> String CryptoError!
token_bytes: fn(n: Int) -[Rand]> [U8] CryptoError!
randbelow: fn(n: Int) -[Rand]> Int CryptoError!
randbits: fn(k: Int) -[Rand]> Int CryptoError!
compare_digest: fn(a: [U8], b: [U8]) -> Bool
choice_int: fn(items: [Int]) -[Rand]> Int CryptoError!
shuffle_ints: fn(items: [Int]) -[Rand]> [Int] CryptoError!
```

### `core.crypto.uuid`

```text
v4: fn() -[Rand]> String UUIDError!
v7: fn() -[Rand, Time]> String UUIDError!
v5: fn(namespace: String, name: String) -> String UUIDError!
uuid5: fn(namespace: String, name: String) -> String UUIDError!
parse: fn(text: String) -> String UUIDError!
```

### `core.crypto.vault`

```text
get: fn(name: String) -[Secret]> String?
load: fn<T>(key: KeyRef<T>) -[Secret]> T VaultError!
current: fn<T>(name: String) -[Secret]> KeyRef<T>? VaultError!
status: fn<T>(key: KeyRef<T>) -[Secret]> KeyStatus VaultError!
versions: fn<T>(name: String) -[Secret]> [KeyRef<T>] VaultError!
prepare_generate: fn<T>(name: String) -[Secret]> MutationPlan<T> VaultError!
prepare_store: fn<T>(name: String, key: ^^T) -[Secret]> MutationPlan<T> VaultError!
prepare_import_signing: fn(name: String, bytes: ^^[U8]) -[Secret]> MutationPlan<SigningKey> VaultError!
prepare_import_x25519: fn(name: String, bytes: ^^[U8]) -[Secret]> MutationPlan<X25519SecretKey> VaultError!
prepare_import_wrapped: fn<T>(name: String, wrapped: WrappedVaultKey, unlock: KeyUnlock) -[Secret]> WrappedImportPlan<T> KeyWrapError!
prepare_rotate: fn<T>(name: String) -[Secret]> MutationPlan<T> VaultError!
prepare_retire: fn<T>(key: KeyRef<T>, reason: String) -[Secret]> MutationPlan<T> VaultError!
prepare_revoke: fn<T>(key: KeyRef<T>, reason: String) -[Secret]> MutationPlan<T> VaultError!
authorize_write: fn<T>(plan: MutationPlan<T>, reason: String) -[Secret]> VaultWrite<T> VaultError!
authorize_wrapped_import: fn<T>(plan: WrappedImportPlan<T>, reason: String) -[Secret]> VaultWrite<T> KeyWrapError!
commit_generate: fn<T>(write: ^^VaultWrite<T>, plan: ^^MutationPlan<T>) -[Secret]> KeyRef<T> VaultError!
commit_store: fn<T>(write: ^^VaultWrite<T>, plan: ^^MutationPlan<T>) -[Secret]> KeyRef<T> VaultError!
commit_import_signing: fn(write: ^^VaultWrite<SigningKey>, plan: ^^MutationPlan<SigningKey>) -[Secret]> KeyRef<SigningKey> VaultError!
commit_import_x25519: fn(write: ^^VaultWrite<X25519SecretKey>, plan: ^^MutationPlan<X25519SecretKey>) -[Secret]> KeyRef<X25519SecretKey> VaultError!
commit_import_wrapped: fn<T>(write: ^^VaultWrite<T>, plan: ^^WrappedImportPlan<T>) -[Secret]> KeyRef<T> KeyWrapError!
commit_rotate: fn<T>(write: ^^VaultWrite<T>, plan: ^^MutationPlan<T>) -[Secret]> Rotation<T> VaultError!
commit_retire: fn<T>(write: ^^VaultWrite<T>, plan: ^^MutationPlan<T>) -[Secret]> VaultError!
commit_revoke: fn<T>(write: ^^VaultWrite<T>, plan: ^^MutationPlan<T>) -[Secret]> VaultError!
export_to_passphrase: fn<T>(key: KeyRef<T>, passphrase: Secret) -[Secret]> WrappedVaultKey KeyWrapError!
export_to_recipients: fn<T>(key: KeyRef<T>, recipients: [X25519PublicKey]) -[Secret]> WrappedVaultKey KeyWrapError!
```

### `core.data`

```text
data_error: fn(kind: DataErrorKind, message: String, operation: String) -> DataError
track: fn<T, K: Comparable>(rows: [T], key: ^^fn(T) -> K Err!) -> DataTracked<T, K> DataError!
query: fn<T>(rows: [T]) -> Query<T>
schema: fn<T>(_rows: [T]) -> [DataColumn]
file: fn<T>(path: String, format: String, limits: DataLimits) -> DataLoader<T> DataError!
file_member: fn<T>(path: String, member: String, format: String, limits: DataLimits) -> DataLoader<T> DataError!
url: fn<T>(href: String, format: String, authority: String, limits: DataLimits) -> DataLoader<T> DataError!
file_as: fn<T, F: Format>(path: String, limits: DataLimits) -> DataLoader<T> DataError!
url_as: fn<T, F: Format>(href: String, authority: String, limits: DataLimits) -> DataLoader<T> DataError!
database: fn<T>(sql: String, parameters: [String], authority: String, limits: DataLimits) -> DataLoader<T> DataError!
value: fn<T: Encode>(input: T, limits: DataLimits) -> DataLoader<T> DataError!
load_default: fn<T>(locator: String) -[FS, Net, DB]> DataLoader<T> DataError!
load: fn<T>(locator: String, limits: DataLimits) -[FS, Net, DB]> DataLoader<T> DataError!
data_decode_error: fn(errors: [FieldError], operation: String) -> DataError
csv: fn<T: Decode>(body: String) -> [T] DataError!
json: fn<T: Decode>(body: String) -> [T] DataError!
data_limits_check: fn(limits: DataLimits) DataError!
snapshot: fn<T: [Encode, Decode]>(loader: ^DataLoader<T>) -[FS, Net, DB]> DataSnapshot<T> DataError!
count: fn<T>(rows: [T]) -> Int
describe: fn(values: [Float]) -> DataSummary DataError!
sum: fn(values: [Float]) -> Float DataError!
mean: fn(values: [Float]) -> Float DataError!
min: fn(values: [Float]) -> Float DataError!
max: fn(values: [Float]) -> Float DataError!
variance: fn(values: [Float]) -> Float DataError!
stddev: fn(values: [Float]) -> Float DataError!
quantile: fn(values: [Float], q: Float) -> Float DataError!
rolling_mean: fn(values: [Float], window: Int) -> [Float] DataError!
inner_join: fn<T, U, E>(left: [T], right: [U], left_key: fn(T) -> String E!, right_key: fn(U) -> String E!) -> [DataJoin<T, U>] (DataError | E)!
left_join: fn<T, U, E>(left: [T], right: [U], left_key: fn(T) -> String E!, right_key: fn(U) -> String E!) -> [DataJoin<T, U?>] (DataError | E)!
pivot_sum: fn<T, E>(rows: [T], row_key: fn(T) -> String E!, column_key: fn(T) -> String E!, value_fn: fn(T) -> Float E!) -> [DataPivotCell] (DataError | E)!
plot: fn<T: Encode>(rows: [T]) -> JetDataPlot<T> DataError!
inspect: fn<T>(chart: JetDataPlot<T>) -> JetDataPlotInspection DataError!
inspect_json: fn<T>(chart: JetDataPlot<T>) -> String DataError!
text: fn<T>(chart: JetDataPlot<T>) -> String DataError!
svg: fn<T>(chart: JetDataPlot<T>) -> String DataError!
show: fn<T>(chart: JetDataPlot<T>) -> JetDataPlotRender DataError!
render: fn<T>(chart: JetDataPlot<T>, backend: JetDataPlotBackend) -> JetDataPlotRender DataError!
bar_text: fn(groups: [Group<String, Int>]) -> String DataError!
bar_svg: fn(groups: [Group<String, Int>]) -> String DataError!
line_text: fn(groups: [Group<String, Float>], options: DataLineOptions) -> String DataError!
line_svg: fn(groups: [Group<String, Float>], options: DataLineOptions) -> String DataError!
trim: fn(body: String) -> String
```

### `core.data.arrow`

```text
import: fn<T>(batch: ^^DataArrowBatch<T>) -> DataArrowBatch<T>
```

### `core.data.loader`

```text
bind: fn<T>(loader: ^DataLoader<T>, payload: [U8]) DataError!
bind_text: fn<T>(loader: ^DataLoader<T>, text: String) DataError!
authority: fn<T>(loader: DataLoader<T>) -> DataAuthority
status: fn<T>(loader: DataLoader<T>) -> DataLoaderStatus
ready: fn<T>(loader: DataLoader<T>) -> Bool
needs_refresh: fn<T>(loader: DataLoader<T>) -> Bool
snapshot_reusable: fn(previous: DataSnapshotIdentity, current: DataSnapshotIdentity) -> Bool
source_identity: fn<T>(loader: DataLoader<T>) -> DataSourceIdentity
cancel: fn<T>(loader: ^DataLoader<T>)
offline: fn<T>(loader: ^DataLoader<T>, enabled: Bool)
mark_stale: fn<T>(loader: ^DataLoader<T>, cause: DataInvalidationCause)
preview: fn<T: Decode>(loader: DataLoader<T>, limit: Int{5}) -> [T] DataError!
cleanup: fn<T>(loader: ^DataLoader<T>) -> DataLoaderStatus
stream: fn<T: Decode>(loader: DataLoader<T>) -> DataStream<T> DataError!
stream_as: fn<T: Decode, F: Format>(loader: DataLoader<T>) -> DataStream<T> DataError!
```

### `core.data.stream`

```text
from_items: fn<T>(items: ^^[T]) -> DataStream<T>
next: fn<T>(stream: ^DataStream<T>) -> T? DataError!
collect: fn<T>(stream: ^DataStream<T>) -> [T] DataError!
cancel: fn<T>(stream: ^DataStream<T>)
skip: fn<T>(stream: ^DataStream<T>, count: Int)
take_n: fn<T>(stream: ^DataStream<T>, count: Int) -> [T] DataError!
len: fn<T>(stream: DataStream<T>) -> Int
is_empty: fn<T>(stream: DataStream<T>) -> Bool
```

### `core.data.jmespath`

```text
compile: fn(expression: String, limits: JMESPathLimits{JMESPathLimits.safe()}) -[]> JMESPathExpr JMESPathError!
search: fn(expression: String, data: Dyn, limits: JMESPathLimits{JMESPathLimits.safe()}) -[]> Dyn JMESPathError!
```

### `core.data.plot`

```text
plot: fn(mark: JetDataPlotMark, labels: [String], values: [Float]) -> JetDataPlotPlan
bar_text: fn(labels: [String], values: [Int]) -> String
bar_svg: fn(labels: [String], values: [Int]) -> String
line_text: fn(labels: [String], values: [Int]) -> String
line_svg: fn(labels: [String], values: [Int]) -> String
inspect: fn(labels: [String], values: [Int]) -> String
inspect_json: fn(plan: JetDataPlotPlan) -> String
render: fn(plan: JetDataPlotPlan) -> JetDataPlotRender
svg: fn(plan: JetDataPlotPlan) -> String
text: fn(plan: JetDataPlotPlan) -> String
show: fn(plan: JetDataPlotPlan) -> String
```

### `core.data.sketch`

```text
empty: fn() -> String
merge: fn(left: String, right: String) -> String
```

### `core.data.sketch.cms`

```text
new: fn() -> CountMinSketch
merge: fn(a: CountMinSketch, b: CountMinSketch) -> CountMinSketch
```

### `core.data.sketch.hll`

```text
new: fn() -> HyperLogLog
```

### `core.data.sketch.reservoir`

```text
new: fn(capacity: Int) -> ReservoirSampler
```

### `core.data.sketch.tdigest`

```text
new: fn() -> TDigest
```

### `core.db`

```text
row_value: fn(row: [String:DBValue], column: String) -> DBValue DBError!
row_int: fn(row: [String:DBValue], column: String) -> Int DBError!
row_float: fn(row: [String:DBValue], column: String) -> Float DBError!
row_text: fn(row: [String:DBValue], column: String) -> String DBError!
row_bool: fn(row: [String:DBValue], column: String) -> Bool DBError!
policy: fn(table: String, expression: String) -[DB.Read]> RowPolicy DBError!
policy_show: fn(row_policy: RowPolicy) -> String
policy_allows: fn(row_policy: RowPolicy, *, user: String, owner: String) -> Bool
policy_audit: fn(scope: DBScope) -[DB.Read]> String
open: fn(path: String) -[DB.Read, State]> Store
open_memory: fn() -[DB.Read, State]> Store
transaction: fn(scope: DBScope, name: String, steps: [SQL]) -[DB, Time.Wait, State]> Int DBError!
migrate: fn(scope: DBScope, name: String, steps: [SQL]) -[DB.Read, DB.Add, DB.Replace, Time.Wait, State]> Int DBError!
migrate_schema: fn(scope: DBScope, name: String, steps: [SQLSchema]) -[DB.Read, DB.Add, DB.Replace, DB.Schema, Time.Wait, State]> Int DBError!
pool: fn(url: String, *, max: Int) -[DB]> DBPool DBError!
decode: fn<T: Decode>(row: [String:DBValue], names: [{db_name: String, key: String}]) -> T [FieldError]!
```

### `core.db.logictest`

```text
run: fn(name: String, script: String) -[DB]> LogicTestRun
```

### `core.db.query`

```text
query: fn<T: [Decode, Encode]>(path: String, sql: SQL) -[FS]> Query<T> [FieldError]!
```

### `core.db.sql`

```text
sql_tokens: fn(sql: String) -> [String] Err!
unquote: fn(value: String) -> String
identifier: fn(value: String?, role: String) -> String Err!
parse_sql_query: fn(sql: String) -> JetSQLQuery Err!
compare_sql_cell: fn(left: String, operator: String, right: String) -> Bool
sql_aggregate_value: fn<E>(group: [U64], function: JetSQLAggregate, field: String?, cell: fn(U64, String) -> JetSQLValue? E!) -> JetSQLValue E!
sql_output_value: fn(row: JetSQLResultRow, field: String) -> JetSQLValue?
execute_sql_rows: fn<E>(fields: [String], row_count: U64, query: JetSQLQuery, cell: fn(U64, String) -> JetSQLValue? E!) -> [JetSQLResultRow] (E | Err)!
```

### `core.encoding`

```text
hex_nibble: fn(n: Int) -> U8
hex_value: fn(b: U8) -> Int?
bytes_to_hex: fn(bytes: [U8]) -> String
hex_to_bytes: fn(text: String) -> [U8] HexError!
wrap32: fn(n: Int) -> Int
```

### `core.encoding.base32`

```text
encode: fn(data: [U8]) -> String
decode: fn(text: String) -> [U8] Base32Error!
encoded_len: fn(count: Int) -> Int
decoded_len: fn(src: [U8]) -> Int?
encode_to: fn(data: [U8], dst: ^[U8]) -> Int BufferError!
decode_to: fn(src: [U8], dst: ^[U8]) -> Int BufferError!
is_base32: fn(text: String) -> Bool
b32encode: fn(data: [U8]) -> String
b32decode: fn(text: String) -> [U8] Base32Error!
b32hexencode: fn(data: [U8]) -> String
b32hexdecode: fn(text: String) -> [U8] Base32Error!
```

### `core.encoding.base64`

```text
encode: fn(data: [U8], *, alphabet: Base64Alphabet{.Standard}, padding: Base64Padding{.Pad}) -> String
encode_url: fn(data: [U8]) -> String
decode: fn(text: String, *, allow_whitespace: Bool{false}, allow_missing_padding: Bool{false}) -> [U8] Base64Error!
decode_url: fn(text: String, *, allow_whitespace: Bool{false}, allow_padding: Bool{false}) -> [U8] Base64Error!
encoded_len: fn(count: Int) -> Int
decoded_len: fn(src: [U8]) -> Int?
encode_to: fn(data: [U8], dst: ^[U8]) -> Int BufferError!
decode_to: fn(src: [U8], dst: ^[U8]) -> Int BufferError!
b64encode: fn(data: [U8]) -> String
standard_b64encode: fn(data: [U8]) -> String
urlsafe_b64encode: fn(data: [U8]) -> String
b64decode: fn(text: String) -> [U8] Base64Error!
standard_b64decode: fn(text: String) -> [U8] Base64Error!
urlsafe_b64decode: fn(text: String) -> [U8] Base64Error!
b16encode: fn(data: [U8]) -> String
b16decode: fn(text: String) -> [U8] Base64Error!
b32encode: fn(data: [U8]) -> String
b32decode: fn(text: String) -> [U8] Base64Error!
b32hexencode: fn(data: [U8]) -> String
b32hexdecode: fn(text: String) -> [U8] Base64Error!
a85encode: fn(data: [U8]) -> String
a85decode: fn(text: String) -> [U8] Base64Error!
b85encode: fn(data: [U8]) -> String Base64Error!
b85decode: fn(text: String) -> [U8] Base64Error!
z85encode: fn(data: [U8]) -> String Base64Error!
z85decode: fn(text: String) -> [U8] Base64Error!
l64a: fn(value: Int) -> String Base64Error!
a64l: fn(text: String) -> Int Base64Error!
encodebytes: fn(data: [U8]) -> String
decodebytes: fn(text: String) -> [U8] Base64Error!
b2a_base64: fn(data: [U8]) -> String
a2b_base64: fn(text: String) -> [U8] Base64Error!
decode_base32: fn(text: String) -> [U8] Base64Error!
pad: fn(text: String) -> String
unpad: fn(text: String) -> String
is_base64: fn(text: String) -> Bool
decoder: fn() -> Base64Decoder
reader: fn<R: Reader>(input: ^^R) -> Base64Reader<R>
```

### `core.encoding.beve`

```text
parse: fn(bytes: [U8], limits: EncodingLimits{EncodingLimits.safe()}) -> Dyn EncodingError!
decode: fn<T: Decode>(bytes: [U8], limits: EncodingLimits{EncodingLimits.safe()}) -> T [FieldError]!
encode: fn<T: Encode>(value: T, limits: EncodingLimits{EncodingLimits.safe()}) -> [U8] EncodingError!
```

### `core.encoding.binary`

```text
pack_u8: fn(n: Int) -> [U8] BinaryError!
pack_i8: fn(n: Int) -> [U8] BinaryError!
pack_u16le: fn(n: Int) -> [U8] BinaryError!
pack_u16be: fn(n: Int) -> [U8] BinaryError!
pack_u32le: fn(n: Int) -> [U8] BinaryError!
pack_u32be: fn(n: Int) -> [U8] BinaryError!
pack_u64le: fn(n: Int) -> [U8] BinaryError!
pack_u64be: fn(n: Int) -> [U8] BinaryError!
unpack_u8: fn(data: [U8], offset: Int) -> Int?
unpack_u16le: fn(data: [U8], offset: Int) -> Int?
unpack_u16be: fn(data: [U8], offset: Int) -> Int?
unpack_u32le: fn(data: [U8], offset: Int) -> Int?
unpack_u32be: fn(data: [U8], offset: Int) -> Int?
unpack_u64le: fn(data: [U8], offset: Int) -> Int?
unpack_u64be: fn(data: [U8], offset: Int) -> Int?
sign_extend: fn(n: Int, bits: Int(1..64)) -> Int
byteswap: fn(data: [U8], byte_width: Int) -> [U8] BinaryError!
pack_f64le: fn(n: Float) -> [U8] BinaryError!
pack_f64be: fn(n: Float) -> [U8] BinaryError!
unpack_f64le: fn(data: [U8], offset: Int) -> Float?
unpack_f64be: fn(data: [U8], offset: Int) -> Float?
calcsize: fn(fmt: String) -> Int BinaryError!
pack: fn(fmt: String, values: [Int]) -> [U8] BinaryError!
unpack: fn(fmt: String, data: [U8]) -> [Int] BinaryError!
iter_unpack: fn(fmt: String, data: [U8]) -> [[Int]] BinaryError!
```

### `core.encoding.bson`

```text
parse: fn(bytes: [U8], limits: EncodingLimits{EncodingLimits.safe()}) -> Dyn EncodingError!
decode: fn<T: Decode>(bytes: [U8], limits: EncodingLimits{EncodingLimits.safe()}) -> T [FieldError]!
encode: fn<T: Encode>(value: T, limits: EncodingLimits{EncodingLimits.safe()}) -> [U8] EncodingError!
```

### `core.encoding.cbor`

```text
reader: fn<R: Reader>(input: ^^R, limits: EncodingLimits{EncodingLimits.safe()}) -> CBORReader<R> EncodingError!
writer: fn<W: Writer>(output: ^^W, limits: EncodingLimits{EncodingLimits.safe()}) -> CBORWriter<W> EncodingError!
to_bytes: fn<T: Encode>(value: T) -> [U8] CBORError!
to_bytes_canonical: fn<T: Encode>(value: T) -> [U8] CBORError!
encode: fn(value: Dyn, canonical: Bool) -> [U8] CBORError!
parse: fn(bytes: [U8], options: CBOROptions{CBOROptions{max_depth: 256, max_items: 1000000, max_bytes: 1073741824, require_canonical: false}}) -> Dyn CBORError!
decode: fn<Target: Decode>(bytes: [U8], options: CBOROptions{CBOROptions.safe()}) -> Target [FieldError]!
```

### `core.encoding.eetf`

```text
to_json: fn(bytes: [U8], limits: EncodingLimits{EncodingLimits.safe()}) -> String EncodingError!
decode: fn<T: Decode>(bytes: [U8], layout: TermLayout{.Map}, strings: StringEncoding{.UTF8Binary}, byte_arrays: ByteEncoding{.Binary}, limits: EncodingLimits{EncodingLimits.safe()}) -> T [FieldError]!
encode: fn<T: Encode>(value: T, layout: TermLayout{.Map}, strings: StringEncoding{.UTF8Binary}, byte_arrays: ByteEncoding{.Binary}, limits: EncodingLimits{EncodingLimits.safe()}) -> [U8] EncodingError!
```

### `core.encoding.csv`

```text
rows: fn(text: String, delimiter: String{","}, header: Bool{false}, skip_blank: Bool{true}) -> [CSVRow] EncodingError!
decode: fn<T: Decode>(text: String, match: HeaderMatch{.Exact}) -> [T] [FieldError]!
typed_records: fn(text: String) -> [[String]] TypedCSVError!
parse: fn(text: String, delimiter: String{","}, header: Bool{false}, skip_blank: Bool{true}) -> Dyn EncodingError!
to_string: fn<T: Encode>(records: T, formulas: CSVFormulas{CSVFormulas.Escape}) -> String
dict_rows: fn(text: String) -> [DictRow] EncodingError!
dict_get: fn(row: DictRow, key: String) -> String?
dict_get_or: fn(row: DictRow, key: String, fallback: String) -> String
write_dict: fn(records: [DictRow], formulas: CSVFormulas{CSVFormulas.Escape}) -> String
fieldnames: fn(records: [DictRow]) -> [String]
writer: fn<W: Writer>(target: ^^W, limits: EncodingLimits{EncodingLimits.safe()}, formulas: CSVFormulas{CSVFormulas.Escape}) -> CSVWriter<W> EncodingError!
reader: fn<R: Reader>(source: ^^R, limits: EncodingLimits{EncodingLimits.safe()}, delimiter: String{","}, header: Bool{false}, skip_blank: Bool{false}) -> CSVReader<R> EncodingError!
```

### `core.encoding.hex`

```text
encode: fn(data: [U8], *, case: HexCase{.Lower}, prefix: String{""}, separator: String{""}) -> String
decode: fn(text: String) -> [U8] HexError!
encoded_len: fn(count: Int) -> Int
decoded_len: fn(src: [U8]) -> Int?
encode_to: fn(data: [U8], dst: ^[U8]) -> Int encoding.BufferError!
decode_to: fn(src: [U8], dst: ^[U8]) -> Int encoding.BufferError!
is_hex: fn(text: String) -> Bool
hexlify: fn(data: [U8]) -> String
unhexlify: fn(text: String) -> [U8] HexError!
b2a_hex: fn(data: [U8]) -> String
a2b_hex: fn(text: String) -> [U8] HexError!
b2a_base64: fn(data: [U8]) -> String
a2b_base64: fn(text: String) -> [U8] HexError!
crc_hqx: fn(data: [U8], value: Int) -> Int
crc32: fn(data: [U8]) -> Int
b2a_uu: fn(data: [U8]) -> String
a2b_uu: fn(text: String) -> [U8]
dump: fn(data: [U8]) -> String
```

### `core.encoding.ini`

```text
parse: fn(text: String, limits: EncodingLimits{EncodingLimits.safe()}) -> Dyn EncodingError!
decode: fn<Target: Decode>(text: String, limits: EncodingLimits{EncodingLimits.safe()}) -> Target [FieldError]!
decode_interpolated: fn<Target: Decode>(text: String, limits: IniLimits{IniLimits.safe()}) -> Target [FieldError]!
decode_interpolated_extended: fn<Target: Decode>(text: String, limits: IniLimits{IniLimits.safe()}) -> Target [FieldError]!
to_string: fn<T: Encode>(value: T) -> String EncodingError!
```

### `core.encoding.json`

```text
parse: fn(text: String, limits: EncodingLimits{EncodingLimits.safe()}) -[]> Dyn EncodingError!
parse_allow_duplicates: fn(text: String, limits: EncodingLimits{EncodingLimits.safe()}) -[]> Dyn EncodingError!
decode: fn(text: String, limits: EncodingLimits{EncodingLimits.safe()}) -[]> Dyn EncodingError!
loads: fn(text: String) -> Dyn EncodingError!
load: fn(text: String) -> Dyn EncodingError!
to_string: fn<T: Encode>(value: T) -> String EncodingError!
dumps: fn(value: Dyn) -> String EncodingError!
dump: fn(value: Dyn) -> String EncodingError!
to_string_pretty: fn<T: Encode>(value: T) -> String EncodingError!
canonical: fn(value: Dyn) -> String EncodingError!
stringify: fn<T: Encode>(value: T, indent: Int{0}) -> String
reader: fn<R: Reader>(input: ^^R, limits: EncodingLimits{EncodingLimits.safe()}) -> JSONReader<R> EncodingError!
reader_allow_duplicates: fn<R: Reader>(input: ^^R, limits: EncodingLimits{EncodingLimits.safe()}) -> JSONReader<R> EncodingError!
writer: fn<W: Writer>(target: ^^W, limits: EncodingLimits{EncodingLimits.safe()}, canonical: Bool{false}) -> JSONWriter<W> EncodingError!
pointer: fn(tree: Dyn, path: String) -> Dyn EncodingError!
at: fn<T: Decode>(tree: Dyn, path: String) -> T [FieldError]!
patch: fn(doc: Dyn, ops: Dyn, *, limits: EncodingLimits{EncodingLimits.safe()}) -> Dyn EncodingError!
events: fn(value: Dyn) -> [DataEvent]
merge_patch: fn(target: Dyn, patch_doc: Dyn, limits: EncodingLimits{EncodingLimits.safe()}) -> Dyn EncodingError!
diff: fn(before: Dyn, after: Dyn, limits: EncodingLimits{EncodingLimits.safe()}) -> Dyn EncodingError!
merge_diff: fn(before: Dyn, after: Dyn, limits: EncodingLimits{EncodingLimits.safe()}) -> Dyn EncodingError!
select: fn<T: Encode>(value: T, fields: [String]) -> Dyn EncodingError!
to_string_selected: fn<T: Encode>(value: T, fields: [String]) -> String EncodingError!
update: fn<T: [Encode, Decode]>(current: T, patch_doc: Dyn, limits: EncodingLimits{EncodingLimits.safe()}) -> T [FieldError]!
exclude: fn<T: Encode>(value: T, fields: [String]) -> Dyn EncodingError!
to_string_excluding: fn<T: Encode>(value: T, fields: [String]) -> String EncodingError!
```

### `core.encoding.jsonl`

```text
writer: fn<W: Writer>(target: ^^W, limits: EncodingLimits{EncodingLimits.safe()}) -> JSONLWriter<W> EncodingError!
reader: fn<R: Reader>(input: ^^R, limits: EncodingLimits{EncodingLimits.safe()}) -> JSONLReader<R> EncodingError!
parse: fn(text: String) -> [Dyn] EncodingError!
to_string: fn(rows: [Dyn]) -> String EncodingError!
loads: fn(text: String) -> [Dyn] EncodingError!
dumps: fn(rows: [Dyn]) -> String EncodingError!
count_rows: fn(text: String) -> Int
append_line: fn(text: String, value: Dyn) -> String EncodingError!
first: fn(text: String) -> Dyn? EncodingError!
```

### `core.encoding.jsonc`

```text
parse: fn(text: String, limits: EncodingLimits{EncodingLimits.safe()}) -[]> Dyn EncodingError!
parse_allow_duplicates: fn(text: String, limits: EncodingLimits{EncodingLimits.safe()}) -[]> Dyn EncodingError!
decode: fn<Target: Decode>(text: String, limits: EncodingLimits{EncodingLimits.safe()}) -> Target [FieldError]!
to_string: fn<T: Encode>(value: T) -> String EncodingError!
```

### `core.encoding.msgpack`

```text
parse: fn(bytes: [U8], limits: EncodingLimits{EncodingLimits.safe()}) -> Dyn EncodingError!
decode: fn<T: Decode>(bytes: [U8], limits: EncodingLimits{EncodingLimits.safe()}) -> T [FieldError]!
encode: fn<T: Encode>(value: T, limits: EncodingLimits{EncodingLimits.safe()}) -> [U8] EncodingError!
```

### `core.encoding.plist`

```text
parse: fn(bytes: [U8], limits: EncodingLimits{EncodingLimits.safe()}) -> Dyn EncodingError!
parse_string: fn(text: String, limits: EncodingLimits{EncodingLimits.safe()}) -> Dyn EncodingError!
decode: fn<T: Decode>(bytes: [U8], limits: EncodingLimits{EncodingLimits.safe()}) -> T [FieldError]!
decode_string: fn<T: Decode>(text: String, limits: EncodingLimits{EncodingLimits.safe()}) -> T [FieldError]!
encode: fn<T: Encode>(value: T, limits: EncodingLimits{EncodingLimits.safe()}) -> [U8] EncodingError!
to_string: fn<T: Encode>(value: T, limits: EncodingLimits{EncodingLimits.safe()}) -> String EncodingError!
```

### `core.encoding.quoted_printable`

```text
encode: fn(data: [U8]) -> String
decode: fn(data: [U8]) -> [U8] QuotedPrintableError!
decoder: fn() -> QuotedPrintableDecoder
reader: fn<R: Reader>(input: ^^R) -> QuotedPrintableReader<R>
```

### `core.encoding.toml`

```text
parse: fn(text: String) -> Dyn EncodingError!
parse_allow_duplicates: fn(text: String) -> Dyn EncodingError!
decode: fn(text: String) -> Dyn EncodingError!
loads: fn(text: String) -> Dyn EncodingError!
load: fn(text: String) -> Dyn EncodingError!
to_string: fn<T: Encode>(value: T) -> String
```

### `core.encoding.xml`

```text
parse: fn(text: String) -> Dyn XMLError!
parse_with: fn(text: String, options: XMLParseOptions) -> Dyn XMLError!
parse_bytes: fn(bytes: [U8], options: XMLParseOptions{XMLParseOptions.safe()}) -> Dyn XMLError!
to_string: fn(tree: Dyn) -> String XMLError!
to_bytes: fn(tree: Dyn, options: XMLRenderOptions{XMLRenderOptions.safe()}) -> [U8] XMLError!
canonical: fn(tree: Dyn, options: XMLCanonical) -> String XMLError!
root: fn(tree: Dyn) -> Dyn XMLError!
expanded_name: fn(node: Dyn) -> {raw: String, prefix: String?, local: String, namespace_uri: String?} XMLError!
attribute: fn(element: Dyn, selector: String) -> String? XMLError!
content: fn(element: Dyn) -> [Dyn] XMLError!
decode: fn<T: Decode>(text: String, options: XMLParseOptions{XMLParseOptions.safe()}) -> T [FieldError]!
decode_bytes: fn<T: Decode>(bytes: [U8], options: XMLParseOptions{XMLParseOptions.safe()}) -> T [FieldError]!
reader: fn<R: Reader>(input: ^^R, limits: EncodingLimits{EncodingLimits.safe()}, xml: XMLParseOptions{XMLParseOptions.safe()}) -> XMLReader<R> EncodingError!
writer: fn<W: Writer>(output: ^^W, limits: EncodingLimits{EncodingLimits.safe()}, xml: XMLRenderOptions{XMLRenderOptions.safe()}) -> XMLWriter<W> EncodingError!
```

### `core.events`

```text
scope: fn() -> EventScope
new: fn<T>() -> Event<T>
with_policy: fn<T>(policy: EventPolicy) -> Event<T>
hook: fn<T, R>(fallback: R) -> Hook<T, R>
decision_hook: fn<T, E>(policy: HookPolicy) -> DecisionHook<T, E>
point: fn<T>() -> Event<T>
hook_point: fn<T, R>(fallback: R) -> Hook<T, R>
decision_point: fn<T, E>(policy: HookPolicy) -> DecisionHook<T, E>
policy_sync: fn() -> EventPolicy
async_result: fn<T, E>(policy: AsyncPolicy, failures: FailurePolicy) -> AsyncEvent<T, E> EventConfigError!
```

### `core.files`

```text
path_dsl_parse: fn(raw: String) -[]> DSLParseResult<[String], DSLSlot>
path_dsl_text: fn(parts: [String], holes: [String]) -> String
scope: fn(authority: Authority, links: LinkPolicy{.Refuse}) -[FS]> FileScope
open: fn(path: Path | String, links: LinkPolicy{.Follow}) -[FS.Read]> FileReader IOError!
open_nonblocking: fn(path: Path | String) -[FS.Read]> FileReader IOError!
create: fn(path: Path | String, mode: Int?{None}, links: LinkPolicy{.Follow}) -[FS.Replace]> FileWriter IOError!
create_new: fn(path: Path | String, mode: Int?{None}, links: LinkPolicy{.Follow}) -[FS.Add]> FileWriter IOError!
append: fn(path: Path | String, mode: Int?{None}, links: LinkPolicy{.Follow}) -[FS.Add]> FileWriter IOError!
keep_open_spec: fn(spec: ^^ProcessSpec, handle: ^^Directory | FileLock | FileReader | FileWriter, at: Int?{None}) -[FS]> ProcessSpec
open_directory: fn(path: String) -[FS.Read]> Directory IOError!
is_name_surrogate: fn(tag: U32) -> Bool
extended_attribute_names: fn(path: String) -[FS.Read]> [String] IOError!
extended_attribute: fn(path: String, name: String) -[FS.Read]> [U8]? IOError!
set_extended_attribute: fn(path: String, name: String, value: [U8]) -[FS.Replace]> IOError!
read_bytes: fn(path: Path | String) -[FS.Read]> [U8] IOError!
read: fn(path: Path | String) -[FS.Read]> String IOError!
read_or: fn(path: Path | String, fallback: String) -[FS.Read]> String
map: fn(path: Path | String) -[FS.Read]> MappedFile IOError!
map_raw: fn(path: Path | String) -[FS.Read]> MappedFile IOError!
map_write: fn(path: Path | String) -[FS.Read, FS.Replace]> MappedWrite IOError!
write: fn(path: Path | String, text: String) -[FS.Replace]> IOError!
write_bytes: fn(path: Path | String, bytes: [U8]) -[FS.Replace]> IOError!
append_all: fn(path: Path | String, text: String) -[FS.Add]> IOError!
write_atomic: fn(path: Path | String, bytes: [U8]) -[FS.Replace]> IOError!
read_at: fn(path: Path | String, offset: Int, count: Int) -[FS.Read]> [U8] IOError!
write_at: fn(path: Path | String, offset: Int, bytes: [U8]) -[FS.Replace]> IOError!
fsync: fn(path: Path | String) -[FS.Add]> IOError!
sync_filesystem: fn(path: Path | String) -[FS.Add]> IOError!
space: fn(path: Path | String) -[FS.Read]> DiskSpace IOError!
can_read: fn(path: Path | String) -[FS.Read]> Bool
can_write: fn(path: Path | String) -[FS.Read]> Bool
can_execute: fn(path: Path | String) -[FS.Read]> Bool
exists: fn(path: Path | String) -[FS.Read]> Bool
is_dir: fn(path: Path | String) -[FS.Read]> Bool
stat: fn(path: Path | String, links: LinkPolicy?{None}) -[FS.Read]> Stat IOError!
lstat: fn(path: Path | String) -[FS.Read]> Stat IOError!
set_mode: fn(path: Path | String, mode: Int) -[FS.Replace]> IOError!
set_times: fn(path: Path | String, modified: DateTime?{None}, accessed: DateTime?{None}, links: LinkPolicy{.Follow}) -[FS.Replace]> IOError!
chown: fn(path: Path | String, owner: Int, group: Int) -[FS.Replace]> IOError!
is_fifo: fn(path: Path | String) -[FS.Read]> Bool IOError!
is_abs: fn(path: String) -> Bool
split_slash: fn(path: String) -> [String]
collapse: fn(path: String) -> String
join: fn(a: String, b: String) -> String
normalize: fn(path: String) -> String
join_all: fn(parts: [String]) -> String
resolve: fn(path: String) -[FS, Env]> String IOError!
absolute: fn(path: Path | String) -[FS, Env]> String IOError!
mktemp: fn(prefix: String) -[FS, Env, Time]> String
canonicalize: fn(path: Path | String, missing_last: Bool{false}) -[FS.Read]> String IOError!
list_dir: fn(path: Path | String, matching: String?{None}) -[FS.Read]> [DirEntry] IOError!
list_dir_or: fn(path: Path | String, fallback: [DirEntry], matching: String?{None}) -[FS.Read]> [DirEntry]
dirname: fn(path: String) -> String
create_dir_all: fn(path: Path | String) -[FS.Add]> IOError!
remove: fn(path: Path | String) -[FS.Replace]> IOError!
remove_dir: fn(path: Path | String) -[FS.Replace]> IOError!
remove_all: fn(path: Path | String) -[FS.Read, FS.Replace]> IOError!
copy: fn(from: Path | String, to: Path | String) -[FS.Read, FS.Replace]> IOError!
copy_dir: fn(from: Path | String, to: Path | String) -[FS]> IOError!
rename: fn(from: Path | String, to: Path | String, if_exists: RenameIfExists{.Replace}) -[FS.Replace]> IOError!
symlink: fn(original: Path | String, link: Path | String, replace replace_existing: Bool{false}) -[FS.Replace, FS.Add]> IOError!
best_effort: fn() -> BestEffort
hard_link: fn(original: Path | String, link: Path | String) -[FS.Add]> IOError!
is_socket: fn(path: Path | String) -[FS.Read]> Bool IOError!
read_link: fn(path: Path | String) -[FS.Read]> String IOError!
glob_match: fn(pattern: String, path: String) -> Bool
relative: fn(path: String, start: String) -> String
walk: fn(root: Path | String, ignore: String?{None}, skip: [String]{[String]{}}) -[FS]> Walk
walk_files: fn(root: Path | String, ignore: String?{None}, skip: [String]{[String]{}}) -[FS]> Walk
glob: fn(pattern: Path | String) -[FS]> [String] IOError!
temp_dir: fn(prefix: String) -[FS, State]> TempDir IOError!
mkdtemp: fn(prefix: String) -[FS]> String IOError!
temp_file: fn(prefix: String) -[FS, State]> TempFile IOError!
lock: fn(path: Path | String, timeout: Duration?{None}) -[FS, Env]> FileLock IOError!
try_lock: fn(path: Path | String) -[FS, Env]> FileLock? IOError!
basename: fn(path: String) -> String
suffix: fn(path: String) -> String
stem: fn(path: String) -> String
with_suffix: fn(path: String, next: String) -> String
with_name: fn(path: String, name: String) -> String
is_absolute: fn(path: String) -> Bool
is_file: fn(path: String) -[FS.Read]> Bool
is_symlink: fn(path: String) -[FS.Read]> Bool
cwd: fn() -[FS, Env]> String IOError!
home: fn() -[FS, Env]> String IOError!
expanduser: fn(path: String) -[FS, Env]> String IOError!
touch: fn(path: String) -[FS]> IOError!
relocate: fn(from: String, to: String) -[FS.Replace]> IOError!
replace: fn(from: String, to: String) -[FS.Replace]> IOError!
relativeto: fn(path: String, start: String) -> String
chmod: fn(path: String, mode: Int) -[FS.Replace]> IOError!
copy2: fn(from: String, to: String) -[FS]> IOError!
copyfile: fn(from: String, to: String) -[FS]> IOError!
mkdir: fn(path: String, parents: Bool) -[FS.Add]> IOError!
joinpath: fn(a: String, b: String) -> String
scandir: fn(path: String) -[FS.Read]> [DirEntry] IOError!
gettempdir: fn() -[Env]> String
read_lines: fn(path: String) -[FS.Read]> [String] IOError!
write_lines: fn(path: String, lines: [String]) -[FS.Replace]> IOError!
commonpath: fn(paths: [String]) -> String
fnmatch: fn(name: String, pattern: String) -> Bool
which: fn(name: String) -[FS, Env]> String?
splitext: fn(path: String) -> {ext: String, root: String}
split: fn(path: String) -> {dir: String, name: String}
normpath: fn(path: String) -> String
getsize: fn(path: String) -[FS.Read]> Int IOError!
getmtime: fn(path: String) -[FS.Read]> Int IOError!
lexists: fn(path: String) -[FS.Read]> Bool
samefile: fn(a: String, b: String) -[FS.Read]> Bool IOError!
commonprefix: fn(paths: [String]) -> String
expandvars: fn(path: String) -[Env]> String IOError!
move: fn(from: String, to: String) -[FS.Replace]> IOError!
rmtree: fn(path: String) -[FS]> IOError!
makedirs: fn(path: String) -[FS.Add]> IOError!
listdir: fn(path: String) -[FS.Read]> [String] IOError!
glob_recursive: fn(pattern: String) -[FS]> [String] IOError!
fnmatch_filter: fn(names: [String], pattern: String) -> [String]
is_mount: fn(path: String) -[FS.Read]> Bool
ensure_parent: fn(path: String) -[FS.Add]> IOError!
readdir: fn(path: String) -[FS.Read]> [DirEntry] IOError!
walkdir: fn(root: String, ignore: String?) -[FS]> Walk
truncate: fn(path: String, size: Int) -[FS.Read, FS.Replace]> IOError!
createdirectory: fn(path: String) -[FS.Add]> IOError!
filesize: fn(path: String) -[FS.Read]> Int IOError!
cp: fn(from: String, to: String) -[FS]> IOError!
realpath: fn(path: String) -[FS, Env]> String IOError!
tmpdir: fn(prefix: String) -[FS]> String IOError!
topath: fn(path: String) -[FS, Env]> String IOError!
scoped_read: fn(file_scope: FileScope, path: String) -[FS.Read]> String IOError!
scoped_read_bytes: fn(file_scope: FileScope, path: String) -[FS.Read]> [U8] IOError!
scoped_stat: fn(file_scope: FileScope, path: String) -[FS.Read]> Stat IOError!
scoped_list: fn(file_scope: FileScope, path: String) -[FS.Read]> [DirectoryEntry] IOError!
```

### `core.encoding.yaml`

```text
parse: fn(text: String) -> Dyn EncodingError!
parse_allow_duplicates: fn(text: String) -> Dyn EncodingError!
decode: fn(text: String) -> Dyn EncodingError!
to_string: fn<T: Encode>(value: T) -> String
```

### `core.files.data`

```text
read: fn<T>(loader: ^DataLoader<T>) -[FS.Read]> DataError!
csv_reader: fn<T: Decode>(reader: ^^FileReader, limits: DataLimits) -[FS, IO, State.Replace]> DataStream<T> DataError!
json_reader: fn<T: Decode>(reader: ^^FileReader, limits: DataLimits) -[FS, IO, State.Replace]> DataStream<T> DataError!
status: fn() -[FS, Env]> [DataStatus]
require_bridge: fn(provider: String) -[FS, Env]> DataError!
```

### `core.files.path`

```text
of: fn(raw: String) -> Path
path: fn(raw: String) -> Path
from_parts: fn(segments: [String]) -> Path
cwd: fn() -[FS, Env]> Path IOError!
home: fn() -[FS, Env]> Path IOError!
join: fn(base: Path, other: String) -> Path
join_path: fn(base: Path, other: Path) -> Path
join_many: fn(base: Path, segments: [String]) -> Path
parent: fn(target_path: Path) -> Path
parents: fn(target_path: Path) -> [Path]
name: fn(target_path: Path) -> String
stem: fn(target_path: Path) -> String
suffix: fn(target_path: Path) -> String
suffixes: fn(target_path: Path) -> [String]
with_name: fn(target_path: Path, new_name: String) -> Path
with_suffix: fn(target_path: Path, new_suffix: String) -> Path
with_stem: fn(target_path: Path, new_stem: String) -> Path
with_segments: fn(target_path: Path, segments: [String]) -> Path
parts: fn(target_path: Path) -> [String]
drive: fn(target_path: Path) -> String
is_absolute: fn(target_path: Path) -> Bool
root: fn(target_path: Path) -> String
anchor: fn(target_path: Path) -> String
is_relative: fn(target_path: Path) -> Bool
is_empty: fn(target_path: Path) -> Bool
as_posix: fn(target_path: Path) -> String
as_windows: fn(target_path: Path) -> String
collapse: fn(target_path: Path) -> Path
resolve_pure: fn(target_path: Path) -> Path
as_uri: fn(target_path: Path) -> String
resolve: fn(target_path: Path) -[FS, Env]> Path IOError!
absolute: fn(target_path: Path) -[FS, Env]> Path IOError!
expanduser: fn(target_path: Path) -[FS, Env]> Path IOError!
relative_to: fn(target_path: Path, start: Path) -> Path
is_relative_to: fn(target_path: Path, start: Path) -> Bool
match_glob: fn(target_path: Path, pattern: String) -> Bool
match_path: fn(target_path: Path, pattern: String) -> Bool
exists: fn(target_path: Path) -[FS]> Bool
is_dir: fn(target_path: Path) -[FS]> Bool
is_file: fn(target_path: Path) -[FS]> Bool
is_symlink: fn(target_path: Path) -[FS]> Bool
stat: fn(target_path: Path) -[FS]> Stat IOError!
size: fn(target_path: Path) -[FS]> Int IOError!
mtime: fn(target_path: Path) -[FS]> Int IOError!
samefile: fn(a: Path, b: Path) -[FS]> Bool IOError!
read_text: fn(target_path: Path) -[FS]> String IOError!
read_bytes: fn(target_path: Path) -[FS]> [U8] IOError!
read_lines: fn(target_path: Path) -[FS]> [String] IOError!
write_text: fn(target_path: Path, text: String) -[FS]> IOError!
write_bytes: fn(target_path: Path, bytes: [U8]) -[FS]> IOError!
write_lines: fn(target_path: Path, lines: [String]) -[FS]> IOError!
append_text: fn(target_path: Path, text: String) -[FS]> IOError!
mkdir: fn(target_path: Path, create_parents: Bool) -[FS]> IOError!
ensure_dir: fn(target_path: Path) -[FS]> IOError!
rmdir: fn(target_path: Path) -[FS]> IOError!
rmtree: fn(target_path: Path) -[FS]> IOError!
unlink: fn(target_path: Path) -[FS]> IOError!
rename: fn(target_path: Path, to: Path) -[FS]> IOError!
replace: fn(target_path: Path, to: Path) -[FS]> IOError!
touch: fn(target_path: Path) -[FS]> IOError!
chmod: fn(target_path: Path, mode: Int) -[FS]> IOError!
symlink_to: fn(link: Path, target: Path) -[FS]> IOError!
hardlink_to: fn(link: Path, target: Path) -[FS]> IOError!
readlink: fn(link: Path) -[FS]> Path IOError!
copy_file: fn(target_path: Path, to: Path) -[FS]> IOError!
copy_into: fn(target_path: Path, dir: Path) -[FS]> Path IOError!
glob: fn(target_path: Path, pattern: String) -[FS]> [Path] IOError!
rglob: fn(target_path: Path, pattern: String) -[FS]> [Path] IOError!
iterdir: fn(target_path: Path) -[FS]> [Path] IOError!
walk: fn(target_path: Path) -[FS]> [Path] IOError!
which: fn(program: String) -[FS, Env]> Path?
open_read: fn(target_path: Path) -[FS]> FileReader IOError!
open_write: fn(target_path: Path) -[FS]> FileWriter IOError!
show: fn(target_path: Path) -> String
equals: fn(a: Path, b: Path) -> Bool
```

### `core.files.sealed`

```text
seal: fn(recipients: [X25519PublicKey], source: Path, destination: Path) -[FS, Rand]> FileCryptoError!
open: fn(identity: X25519SecretKey, source: Path, destination: Path) -[FS]> FileCryptoError!
migrate_v1: fn(key: [U8], source: Path, recipients: [X25519PublicKey], destination: Path) -[FS, Rand]> Bool FileCryptoError!
```

### `core.files.toolchain`

```text
run_in: fn(spec: ProcessSpec, folder: Directory) -[FS, Exec, Env]> ProcessSpec IOError!
link_into: fn(source: FileReader, folder: Directory, name: String) -[FS, Env]> Bool IOError!
```

### `core.game`

```text
run: fn(scene: Scene, replay: Replay?{None}, backend: Backend?{None}, frames: Int?{None}) -> String
```

### `core.game.wav`

```text
inspect: fn(data: [U8], limits: Limits{Limits.safe()}) -> WavInfo WavError!
read: fn(data: [U8], limits: Limits{Limits.safe()}) -> Clip WavError!
write: fn(clip: Clip) -> [U8] WavError!
```

### `core.git`

```text
repo: fn(dir: String) -> Repo
```

### `core.grammar`

```text
analyze: fn(text: String, start: String, imports: [GrammarSource]) -> GrammarPlan GrammarFaults!
```

### `core.grammar.error`

```text
grammar_error_text: fn(expected: [String], found: String) -> String
expected_list: fn(items: [String]) -> String
literal_name: fn(text: String) -> String
text_place: fn(text: String, offset: Int) -> TextPlace
grammar_error_at: fn(text: String, offset: Int, expected: [String], found: String) -> GrammarError
grammar_fault: fn(kind: GrammarFaultKind, offset: Int, message: String, fix: String) -> GrammarFault
grammar_faults: fn(faults: [GrammarFault]) -> GrammarFaults
grammar_report: fn(fault: GrammarFault) -> GrammarReport
grammar_fault_code: fn(kind: GrammarFaultKind) -> String
```

### `core.grammar.runtime`

```text
code_point_width: fn(lead: Int) -> Int
code_point_at: fn(bytes: [U8], at: Int) -> Int
push_code_point: fn(out: ^[U8], cp: Int)
code_point_text: fn(cp: Int) -> String
ascii_property_bits: fn(cp: Int) -> Int
property_bits: fn(cp: Int) -> Int
fold_code_point: fn(cp: Int) -> Int
fold_text: fn(text: String) -> String
is_word_byte: fn(b: Int) -> Bool
word_shaped: fn(text: String) -> Bool
word_end: fn(bytes: [U8], at: Int, stop: Int) -> Int
keyword_hash: fn(bytes: [U8], from: Int, to: Int) -> Int
keyword_slot: fn(hash: Int, shift: Int, size: Int) -> Int
keyword_spells: fn(keywords: GrammarKeywords, entry: Int, bytes: [U8], from: Int, to: Int) -> Bool
keyword_chain: fn(keywords: GrammarKeywords, entry: Int, bytes: [U8], from: Int, to: Int) -> Int
keyword_find: fn(keywords: GrammarKeywords, bytes: [U8], from: Int, to: Int) -> Int
keyword_next: fn(keywords: GrammarKeywords, entry: Int, bytes: [U8], from: Int, to: Int) -> Int
bounds_column: fn(lexer: GrammarLexer, cp: Int) -> Int
lexer_column: fn(lexer: GrammarLexer, cp: Int) -> Int
lexer_match: fn(lexer: GrammarLexer, kind: Int, bytes: [U8], at: Int) -> Int
lexer_match_to: fn(lexer: GrammarLexer, kind: Int, bytes: [U8], at: Int, stop: Int) -> Int
grammar_scanner_of: fn(lexer: GrammarLexer, keywords: GrammarKeywords, tokens: [GrammarToken], decisions: [GrammarDecision]) -> GrammarScanner
grammar_scanner: fn(plan: GrammarPlan) -> GrammarScanner
cursor_of: fn(text: String) -> GrammarCursor
cursor_of_parts: fn(parts: [String]) -> GrammarCursor
kinds_have: fn(kinds: [Int], kind: Int) -> Bool
literal_end: fn(scanner: GrammarScanner, kind: Int, bytes: [U8], at: Int, stop: Int) -> Int
skip_at: fn(scanner: GrammarScanner, bytes: [U8], at: Int, stop: Int, hole: Int) -> GrammarLexeme
scan_from: fn(scanner: GrammarScanner, cursor: GrammarCursor, at: Int, hole: Int, kinds: [Int]) -> GrammarLexeme
scan: fn(scanner: GrammarScanner, cursor: GrammarCursor, kinds: [Int]) -> GrammarLexeme
scan_after: fn(scanner: GrammarScanner, cursor: GrammarCursor, before: GrammarLexeme, kinds: [Int]) -> GrammarLexeme
cursor_take: fn(cursor: ^GrammarCursor, lexeme: GrammarLexeme)
lexeme_found: fn(scanner: GrammarScanner, cursor: GrammarCursor, lexeme: GrammarLexeme) -> String
expected_names: fn(scanner: GrammarScanner, kinds: [Int]) -> [String]
cursor_fail: fn(cursor: ^GrammarCursor, scanner: GrammarScanner, lexeme: GrammarLexeme, kinds: [Int])
cursor_expect: fn(cursor: ^GrammarCursor, scanner: GrammarScanner, kinds: [Int]) -> GrammarLexeme
cursor_enter: fn(cursor: ^GrammarCursor) -> Bool
cursor_leave: fn(cursor: ^GrammarCursor)
cursor_depth: fn(cursor: GrammarCursor) -> Int
cursor_resync: fn(cursor: ^GrammarCursor, scanner: GrammarScanner, stops: [Int]) -> GrammarLexeme
lexeme_text: fn(cursor: GrammarCursor, lexeme: GrammarLexeme) -> String
parse_decide: fn(cursor: ^GrammarCursor, scanner: GrammarScanner, decision: Int) -> Int
parse_token: fn(cursor: ^GrammarCursor, scanner: GrammarScanner, kind: Int) -> Bool
parse_text: fn(cursor: ^GrammarCursor, scanner: GrammarScanner, kind: Int) -> String?
parse_end: fn(cursor: ^GrammarCursor, scanner: GrammarScanner) -> Bool
parse_error: fn(cursor: GrammarCursor) -> GrammarError
into_skips: fn<S: GrammarSink>(cursor: GrammarCursor, scanner: GrammarScanner, to: Int, sink: ^S)
into_token: fn<S: GrammarSink>(cursor: ^GrammarCursor, scanner: GrammarScanner, kind: Int, sink: ^S) -> Bool
into_result: fn(cursor: GrammarCursor) -> Int GrammarError!
check_resync: fn(cursor: ^GrammarCursor, scanner: GrammarScanner, depth: Int, stops: [Int], separator: Int) -> Bool
check_errors: fn(cursor: ^GrammarCursor, scanner: GrammarScanner, ran: Bool) -> [GrammarError]
check_hole_span: fn(cursor: GrammarCursor) -> DSLSpan
check_dsl_errors: fn(cursor: ^GrammarCursor, scanner: GrammarScanner, ran: Bool) -> [DSLError]
check_shape: fn(parts: [String], errors: [DSLError]) -> [String]?
pen_of: fn(out: [U8]) -> GrammarPen
print_glued: fn(printer: GrammarPrinter, a: Int, b: Int) -> Bool
print_bytes: fn(out: ^[U8], pen: ^GrammarPen, printer: GrammarPrinter, kind: Int, bytes: [U8])
print_token: fn(out: ^[U8], pen: ^GrammarPen, printer: GrammarPrinter, kind: Int)
print_matches: fn(scanner: GrammarScanner, kind: Int, bytes: [U8]) -> Bool
print_text: fn(out: ^[U8], pen: ^GrammarPen, scanner: GrammarScanner, printer: GrammarPrinter, field: String, text: String, kind: Int) -> Bool
print_text_in: fn(out: ^[U8], pen: ^GrammarPen, scanner: GrammarScanner, printer: GrammarPrinter, field: String, text: String, kinds: [Int]) -> Bool
print_text_name: fn(text: String) -> String
print_missing: fn(out: [U8], pen: ^GrammarPen, field: String) -> Bool
print_extra: fn(out: [U8], pen: ^GrammarPen, field: String) -> Bool
print_ungrouped: fn(out: [U8], pen: ^GrammarPen, case: String) -> Bool
print_fail: fn(out: [U8], pen: ^GrammarPen, expected: String, found: String) -> Bool
print_error: fn(out: ^[U8], pen: GrammarPen) -> GrammarError
print_result: fn(out: [U8]) -> String
```

### `core.http`

```text
client_header_name: fn(name: String) -> Bool
client_header_value: fn(value: String) -> Bool
router: fn() -> HTTPRouter
parse: fn(raw: String) -> HTTPRequest
dispatch: fn(http_router: HTTPRouter, request: HTTPRequest) -> HTTPResponse HTTPError!
method_parse: fn(token: String) -> Method
method_text: fn(method: Method) -> String
version_text: fn(v: Version) -> String
version_parse: fn(token: String) -> Version
status: fn(code: Int) -> Status
status_ok: fn() -> Status
status_created: fn() -> Status
status_no_content: fn() -> Status
status_moved: fn() -> Status
status_found: fn() -> Status
status_bad_request: fn() -> Status
status_unauthorized: fn() -> Status
status_forbidden: fn() -> Status
status_not_found: fn() -> Status
status_timeout: fn() -> Status
status_server_error: fn() -> Status
status_continue: fn() -> Status
status_switching: fn() -> Status
status_accepted: fn() -> Status
status_non_authoritative: fn() -> Status
status_reset_content: fn() -> Status
status_partial: fn() -> Status
status_multi_status: fn() -> Status
status_already_reported: fn() -> Status
status_see_other: fn() -> Status
status_not_modified: fn() -> Status
status_temporary: fn() -> Status
status_permanent: fn() -> Status
status_payment_required: fn() -> Status
status_method_not_allowed: fn() -> Status
status_not_acceptable: fn() -> Status
status_conflict: fn() -> Status
status_gone: fn() -> Status
status_length_required: fn() -> Status
status_precondition_failed: fn() -> Status
status_payload_too_large: fn() -> Status
status_uri_too_long: fn() -> Status
status_unsupported_media: fn() -> Status
status_range_unsat: fn() -> Status
status_expectation_failed: fn() -> Status
status_teapot: fn() -> Status
status_unprocessable: fn() -> Status
status_locked: fn() -> Status
status_failed_dependency: fn() -> Status
status_too_early: fn() -> Status
status_upgrade_required: fn() -> Status
status_precondition_required: fn() -> Status
status_too_many: fn() -> Status
status_legal: fn() -> Status
status_not_implemented: fn() -> Status
status_bad_gateway: fn() -> Status
status_unavailable: fn() -> Status
status_gateway_timeout: fn() -> Status
status_http_version: fn() -> Status
is_informational: fn(s: Status) -> Bool
is_success: fn(s: Status) -> Bool
is_redirect: fn(s: Status) -> Bool
is_client_error: fn(s: Status) -> Bool
is_server_error: fn(s: Status) -> Bool
headers: fn() -> Headers
headers_get: fn(h: Headers, name: String) -> String?
headers_all: fn(h: Headers, name: String) -> [String]
headers_set: fn(h: Headers, name: HeaderName, value: HeaderValue) -> Headers
headers_append: fn(h: Headers, name: HeaderName, value: HeaderValue) -> Headers
headers_remove: fn(h: Headers, name: String) -> Headers
headers_encode: fn(h: Headers) -> [String]
headers_parse: fn(lines: [String]) -> Headers
body_empty: fn() -> Body
body_text: fn(text: String) -> Body
body_bytes: fn(bytes: [U8]) -> Body
body_typed_text: fn(text: String, _media_type: String) -> Body
body_form: fn(fields: [String:String]) -> Body
body_json: fn<T: Encode>(value: T) -> Body
body_reader: fn(reader: ^^FileReader) -[FS.Read, Time.Wait]> Body HTTPError!
body_reader_sized: fn(reader: ^^FileReader, length: Int) -[FS.Read, Time.Wait]> Body HTTPError!
body_multipart: fn(fields: [String:String]) -> Body
body_as_text: fn(body: Body) -> String HTTPError!
body_as_bytes: fn(body: Body) -> [U8]
body_len: fn(body: Body) -> Int
reason_phrase: fn(code: Int) -> String
trim: fn(text: String) -> String
get: fn(url: String) -[Net.Read, Time, Rand, Env.Read, FS.Read, State]> HTTPResponse HTTPError!
post: fn(url: String, body: String) -[Net.Add, Time, Rand, Env.Read, FS.Read, State]> HTTPResponse HTTPError!
put: fn(url: String, body: String) -[Net.Replace, Time, Rand, Env.Read, FS.Read, State]> HTTPResponse HTTPError!
patch: fn(url: String, body: String) -[Net.Replace, Time, Rand, Env.Read, FS.Read, State]> HTTPResponse HTTPError!
delete: fn(url: String) -[Net.Replace, Time, Rand, Env.Read, FS.Read, State]> HTTPResponse HTTPError!
head: fn(url: String) -[Net.Read, Time, Rand, Env.Read, FS.Read, State]> HTTPResponse HTTPError!
exchange: fn(method: String, url: String, body: String, header_lines: [String]) -[Net, Time, Rand, Env.Read, FS.Read, State]> HTTPResponse HTTPError!
send_request: fn(req: HTTPRequest) -[Net, Time, Rand, Env.Read, FS.Read, State]> HTTPResponse HTTPError!
parse_response: fn(url: String, raw: [U8]) -> HTTPResponse HTTPError!
parse_request: fn(raw: [U8]) -> HTTPRequest HTTPError!
find_double_crlf: fn(raw: [U8]) -> Int
strict_crlf: fn(raw: [U8], end: Int) -> Bool
query: fn() -> Query
query_get: fn(q: Query, key: String) -> String?
query_all: fn(q: Query, key: String) -> [String]
query_set: fn(q: Query, key: String, value: String) -> Query
query_encode: fn(q: Query) -> String
form_component_decode: fn(text: String) -> String
form_component_decode_strict: fn(text: String) -> String FormDecodeError!
query_decode: fn(text: String) -> Query
query_decode_strict: fn(text: String) -> Query FormDecodeError!
form_encode: fn(q: Query) -> String
form_decode: fn(text: String) -> Query
form_decode_strict: fn(text: String) -> Query FormDecodeError!
cookie: fn(name: String, value: String) -> Cookie
cookie_encode: fn(c: Cookie) -> String
cookies_parse: fn(header: String) -> [Cookie]
basic_auth: fn(user: String, password: String) -> String
bearer_auth: fn(token: String) -> String
with_header: fn(req: HTTPRequest, name: HeaderName, value: HeaderValue) -> HTTPRequest
with_body: fn(req: HTTPRequest, body: Body) -> HTTPRequest
with_query: fn(url: String, q: Query) -> String
status_class: fn(s: Status) -> String
request_with: fn(method: Method, url: String, h: Headers, body: Body) -> HTTPRequest
response_ok: fn(body: Body) -> HTTPResponse
response_json_headers: fn() -> Headers
response_text_headers: fn() -> Headers
has_header: fn(h: Headers, name: String) -> Bool
content_length: fn(h: Headers) -> Int
valid_method: fn(method: String) -> Bool
valid_target: fn(target: String) -> Bool
valid_header_name: fn(name: String) -> Bool
has_ctl: fn(bytes: [U8]) -> Bool
parse_decimal: fn(text: String) -> Int?
from_hex: fn(b: U8) -> Int
index_byte: fn(text: [U8], code: Int) -> Int
index_byte_str: fn(text: String, code: Int) -> Int
```

### `core.http.client`

```text
get: fn(url: String) -[Net.Read, Time, Rand, Env.Read, FS.Read, State]> HTTPResponse HTTPError!
post: fn(url: String, body: String) -[Net.Add, Time, Rand, Env.Read, FS.Read, State]> HTTPResponse HTTPError!
request: fn(method: String, url: String | URL) -[Net, Time.Wait]> HTTPRequest
send: fn(req: HTTPRequest) -[Net, Time, Rand, Env.Read, FS.Read, State]> HTTPResponse HTTPError!
header: fn(client: Client, name: http.HeaderName, value: http.HeaderValue) -> Client
set_header: fn(client: Client, name: http.HeaderName, value: http.HeaderValue) -> Client
with_proxy: fn(client: Client, proxy: Proxy) -> Client
timeout_redirects: fn(client: Client, n: Int) -> Client
session: fn(*, headers: [http.Header]{[]}, cookies: [String]{[]}, retries: Int{0}, redirects: Int{10}, user: String{""}, password: String{""}, proxy: String{""}) -> Session HTTPError!
cookie_header: fn(cookies: [String]) -> String
session_request: fn(s: Session, method: String, url: String, *, body: String | [U8]{""}, headers: [http.Header]{[]}) -[Net, Time, Rand, Env.Read, FS.Read, State]> HTTPResponse HTTPError!
redirect_limit: fn(policy: RedirectPolicy, fallback: Int) -> Int
user_agent: fn(client: Client, name: http.HeaderValue) -> Client
bearer: fn(client: Client, token: http.HeaderValue) -> Client
accept: fn(client: Client, mime: http.HeaderValue) -> Client
content_type: fn(client: Client, mime: http.HeaderValue) -> Client
jet_http_build_resolve: fn(host: String, port: Int) -[Net, Time.Wait]> [[U8]] Err!
jet_http_build_get: fn(host: String, authority: String, target: String, secure: Bool, addresses: [[U8]], port: Int, timeout_ms: Int, limit: Int) -[Net, Time, Rand, Env.Read, FS.Read, State.Replace]> [[U8]] __BuildHTTPFailure!
```

### `core.http.server`

```text
response: fn(status: Int, body: String) -> HTTPResponse
response_body: fn(status: Int, body: ^^Body, headers: ^^Headers) -> HTTPResponse
json: fn<T: Encode>(status: Int, body: T) -> HTTPResponse HTTPError!
static_file: fn(path: String, content_type: http.HeaderValue) -[FS.Read]> HTTPResponse HTTPError!
static_file_range: fn(request: HTTPRequest, path: String, content_type: http.HeaderValue) -[FS.Read]> HTTPResponse HTTPError!
tls: fn(cert: String, key: String) -> HTTPServerTLS
sse: fn(body: String) -> HTTPResponse
cors_policy: fn(origins: HTTPCorsOrigins | [String], methods: [String]{[String]{}}, headers: [String]{[String]{}}, credentials: Bool{false}, max_age: Int{86400}) -> HTTPCorsPolicy HTTPError!
access_log: fn(request: HTTPRequest, status: Int) -[Net]> String
access_log_path: fn(path: String) -> String
```

### `core.image`

```text
inspect: fn(data: [U8], limits: Limits) -> ImageInfo ImageError!
decode: fn(data: [U8], limits: Limits) -> Image ImageError!
encode: fn(image: Image, format: ImageFormat, limits: Limits) -> [U8] ImageError!
resize: fn(image: Image, width: Int, height: Int, filter: ResizeFilter, limits: Limits) -> Image ImageError!
```

### `core.jobs`

```text
queue: fn() -[DB, Env, FS, Rand, Time, State.Replace]> JobQueue ServiceError!
is_terminal: fn(state: JobQueueState) -> Bool
is_canceled: fn(state: JobQueueState) -> Bool
```

### `core.log`

```text
debug: fn(message: String?, fields: ...LogField, *, at: SourceLocation{#caller}) -[Log]>
info: fn(message: String?, fields: ...LogField, *, at: SourceLocation{#caller}) -[Log]>
warn: fn(message: String?, fields: ...LogField, *, at: SourceLocation{#caller}) -[Log]>
error: fn(message: String?, fields: ...LogField, *, at: SourceLocation{#caller}) -[Log]>
log: fn(level: LogLevel, message: String?, fields: ...LogField, *, at: SourceLocation{#caller}) -[Log]>
critical: fn(message: String?, fields: ...LogField, *, at: SourceLocation{#caller}) -[Log]>
fatal: fn(message: String?, fields: ...LogField, *, at: SourceLocation{#caller}) -[Log]>
field: fn(key: String, value: String) -> LogField
int: fn(key: String, value: Int) -> LogField
float: fn(key: String, value: Float) -> LogField
bool: fn(key: String, value: Bool) -> LogField
redact: fn(key: String) -> LogField
event: fn(key: String) -> LogField
span: fn(name: String) -[Log]> LogSpan
close: fn(log_span: ^^LogSpan) -[Log]>
set_sink: fn(kind: String, path: String) -[Log]>
sample_every: fn(n: Int) -[Log]>
counter: fn(name: String, value: Int) -> LogField
otlp_file: fn(path: String) -[Log, FS]>
stats: fn() -[Log]> LogStats
reset_stats: fn() -[Log]>
set_retention: fn(capacity: Int) -[Log]>
retained_records: fn() -[Log]> [String]
span_retention: fn(capacity: Int) -> SpanRetention
retain_span: fn(buffer: ^SpanRetention, log_span: ^^TraceSpan) -[Log]> Bool
export_otlp_traces_file: fn(path: String, service: String, spans: [TraceSpan]) -[Log, FS]> Bool
set_level: fn(level: LogLevel, path: String{""}, at: SourceLocation{#caller}) -[Log]>
set_trace_id: fn(id: String) -[Log]>
setup: fn(spec: String) -[Log]>
disable: fn() -[Log]>
flush: fn() -[Log]>
enabled: fn(level: LogLevel, at: SourceLocation{#caller}) -[Log]> Bool
set_source_site_mode: fn(mode: SourceSiteMode) -[Log]>
source_site_mode: fn() -[Log]> SourceSiteMode
source_site: fn(emitter: String{"core.log"}, at: SourceLocation{#caller}) -> SourceSite
source_site_redacted: fn(emitter: String{"core.log"}) -> SourceSite
source_site_unavailable: fn(emitter: String{"core.log"}) -> SourceSite
redact_source_site: fn(site: SourceSite) -> SourceSite
source_site_fields: fn(site: SourceSite) -> [LogField]
verify_source_site: fn(site: SourceSite, source_text: String) -> SourceLookupOutcome
lookup_source_site: fn(site: SourceSite, root_dir: String{""}) -[FS.Read]> SourceLookupOutcome
record: fn(level: LogLevel, message: String?, fields: [LogField]) -> LogRecord
record_at: fn(level: LogLevel, message: String?, fields: [LogField], emitter: String{"core.log"}, at: SourceLocation{#caller}) -> LogRecord
with_source_site: fn(log_record: LogRecord, site: SourceSite?) -> LogRecord
record_attributes: fn(log_record: LogRecord) -> [LogField]
formatter: fn(mode: String) -> Formatter
handler: fn(level: LogLevel) -> Handler
handler_format: fn(target: Handler, mode: String) -> Handler
format: fn(target: Formatter, log_record: LogRecord) -> String
handle: fn(target: Handler, log_record: LogRecord, at: SourceLocation{#caller}) -[Log]>
add: fn(log_record: LogRecord, log_field: LogField) -> LogRecord
group: fn(log_record: LogRecord, prefix: String) -> LogRecord
time: fn(log_record: LogRecord, timestamp: Int) -> LogRecord
clear: fn(log_record: LogRecord) -> LogRecord
otlp_traces_json: fn(service: String, spans: [TraceSpan]) -> String
```

### `core.math`

```text
abs: fn<T: Numeric>(n: T) -> T
abs_float: fn(n: Float) -> Float
is_even: fn(n: Int) -> Bool
is_odd: fn(n: Int) -> Bool
sign: fn(n: Int) -> Int
isqrt: fn(n: Int) -> Int?
gcd: fn(a: Int, b: Int) -> Int
lcm: fn(a: Int, b: Int) -> Int
acos: fn(n: Float) -> Float
acosh: fn(n: Float) -> Float
asin: fn(n: Float) -> Float
asinh: fn(n: Float) -> Float
atan: fn(n: Float) -> Float
atan2: fn(a: Float, b: Float) -> Float
atanh: fn(n: Float) -> Float
bessel_j: fn(n: Int, x: Float) -> Float
bessel_y: fn(n: Int, x: Float) -> Float
cbrt: fn(n: Float) -> Float
cos: fn(n: Float) -> Float
cosh: fn(n: Float) -> Float
exp: fn(n: Float) -> Float
exp2: fn(n: Float) -> Float
exp10: fn(n: Float) -> Float
exp_m1: fn(n: Float) -> Float
expm1: fn(n: Float) -> Float
exp2_m1: fn(n: Float) -> Float
exp10_m1: fn(n: Float) -> Float
erf: fn(n: Float) -> Float
erfc: fn(n: Float) -> Float
gamma: fn(n: Float) -> Float
lgamma: fn(n: Float) -> Float
floor: fn<T: Roundable>(n: T) -> T
ceil: fn<T: Roundable>(n: T) -> T
fract: fn(n: Float) -> Float
hypot: fn(a: Float, b: Float) -> Float
ln: fn(n: Float) -> Float
ln_1p: fn(n: Float) -> Float
log1p: fn(n: Float) -> Float
log2_1p: fn(n: Float) -> Float
log10_1p: fn(n: Float) -> Float
log: fn(n: Float, base: Float) -> Float
log10: fn(n: Float) -> Float
log2: fn(n: Float) -> Float
logb: fn(n: Float) -> Float
sin: fn(n: Float) -> Float
sinh: fn(n: Float) -> Float
sqrt: fn(n: Float) -> Float
rsqrt: fn(n: Float) -> Float
pow_n: fn(base: Float, exponent: Int) -> Float
pow_r: fn(base: Float, exponent: Float) -> Float
root_n: fn(x: Float, n: Int) -> Float
compound_n: fn(x: Float, n: Int) -> Float
sin_pi: fn(n: Float) -> Float
cos_pi: fn(n: Float) -> Float
tan_pi: fn(n: Float) -> Float
atan_pi: fn(n: Float) -> Float
asin_pi: fn(n: Float) -> Float
acos_pi: fn(n: Float) -> Float
atan2_pi: fn(a: Float, b: Float) -> Float
tan: fn(n: Float) -> Float
tanh: fn(n: Float) -> Float
trunc: fn<T: Roundable>(n: T) -> T
truncate: fn(n: Float) -> Float
cot: fn(n: Float) -> Float
copysign: fn(value: Float, sign_value: Float) -> Float
fma: fn(a: Float, b: Float, c: Float) -> Float
muladd: fn(a: Float, b: Float, c: Float) -> Float
f32_add: fn(a: Float, b: Float) -> F32
f32_sub: fn(a: Float, b: Float) -> F32
f32_mul: fn(a: Float, b: Float) -> F32
f32_div: fn(a: Float, b: Float) -> F32
f32_fma: fn(a: Float, b: Float, c: Float) -> F32
f32_sqrt: fn(x: Float) -> F32
inv: fn(n: Float) -> Float
signum: fn(n: Float) -> Float
degrees: fn(n: Float) -> Float
radians: fn(n: Float) -> Float
lerp: fn(a: Float, b: Float, t: Float) -> Float
fabs: fn(n: Float) -> Float
real: fn(n: Float) -> Float
imag: fn(n: Float) -> Float
conj: fn(n: Float) -> Float
is_nan: fn(n: Float) -> Bool
is_inf: fn(n: Float) -> Bool
is_finite: fn(n: Float) -> Bool
isnan: fn(n: Float) -> Bool
isinf: fn(n: Float) -> Bool
isfinite: fn(n: Float) -> Bool
is_normal: fn(n: Float) -> Bool
is_subnormal: fn(n: Float) -> Bool
is_canonical: fn(n: Float) -> Bool
is_signed: fn(n: Float) -> Bool
is_zero: fn(n: Float) -> Bool
is_integer: fn(n: Float) -> Bool
sign_bit: fn(n: Float) -> Bool
next_up: fn(n: Float) -> Float
next_down: fn(n: Float) -> Float
next_after: fn(n: Float, toward: Float) -> Float
nextafter: fn(n: Float, toward: Float) -> Float
significand: fn(n: Float) -> Float
ulp: fn(n: Float) -> Float
ilogb: fn(n: Float) -> Int?
ldexp: fn(n: Float, exponent: Int) -> Float
scaleb: fn(n: Float, exponent: Int) -> Float
radix: fn(n: Float) -> Int
round: fn<T: Roundable>(n: T) -> T
to_bits: fn(n: Float) -> Int
f32_to_bits: fn(value: F32) -> U32
f32_from_bits: fn(word: U32) -> F32
from_bits: fn(bits: Int) -> Float
sin_cos: fn(n: Float) -> {cos: Float, sin: Float}
modf: fn(n: Float) -> {fract: Float, whole: Float}
frexp: fn(n: Float) -> {exp: Int, frac: Float}
checked_abs: fn(n: Int) -> Int?
checked_neg: fn(n: Int) -> Int?
checked_add: fn(a: Int, b: Int) -> Int?
checked_sub: fn(a: Int, b: Int) -> Int?
checked_mul: fn(a: Int, b: Int) -> Int?
checked_div: fn(a: Int, b: Int) -> Int?
checked_rem: fn(a: Int, b: Int) -> Int?
checked_pow: fn(base: Int, exponent: Int) -> Int?
int_pow: fn(base: Int, exponent: Int) -> Int
saturating_add: fn(a: Int, b: Int) -> Int
saturating_sub: fn(a: Int, b: Int) -> Int
saturating_mul: fn(a: Int, b: Int) -> Int
factorial: fn(n: Int) -> Int?
binomial: fn(n: Int, k: Int) -> Int?
comb: fn(n: Int, k: Int) -> Int?
perm: fn(n: Int, k: Int) -> Int?
gcd_many: fn(values: [Int]) -> Int
lcm_many: fn(values: [Int]) -> Int
powmod: fn(base: Int, exponent: Int, modulus: Int) -> Int?
div_mod: fn(a: Int, b: Int) -> {quot: Int, rem: Int}
div_rem: fn(a: Int, b: Int) -> {quot: Int, rem: Int}
digits: fn(n: Int) -> Int
leading_ones: fn(n: Int) -> Int
trailing_ones: fn(n: Int) -> Int
cmp: fn(a: Float, b: Float) -> Int
abs_diff: fn(a: Int, b: Int) -> Int
even: fn(n: Int) -> Bool
odd: fn(n: Int) -> Bool
in_range: fn(value: Int, low: Int, high: Int) -> Bool
sum_int: fn(values: [Int]) -> Int
prod_int: fn(values: [Int]) -> Int
prod: fn(values: [Int]) -> Int
fmod: fn(a: Float, b: Float) -> Float
remainder: fn(a: Float, b: Float) -> Float
rem_quo: fn(a: Float, b: Float) -> {rem: Float, quo: Int}
isclose: fn(a: Float, b: Float, rel_tol: Float, abs_tol: Float) -> Bool
dist: fn(left: [Float], right: [Float]) -> Float
hypot3: fn(a: Float, b: Float, c: Float) -> Float
clamp_float: fn(value: Float, low: Float, high: Float) -> Float
min_float: fn(a: Float, b: Float) -> Float
max_float: fn(a: Float, b: Float) -> Float
midpoint: fn(a: Float, b: Float) -> Float
fsum: fn(values: [Float]) -> Float
sumprod: fn(left: [Float], right: [Float]) -> Float
random: fn() -[Rand]> Float
fraction: fn(numerator: Int, denominator: Int) -> Fraction?
decimal: fn(text: String) -> Decimal
copy: fn(n: Float) -> Float
round_even: fn<T: Roundable>(n: T) -> T
round_to_signed: fn(n: Float, mode: Rounding, bits: Int) -> Int?
round_to_unsigned: fn(n: Float, mode: Rounding, bits: Int) -> Int?
fdim: fn(a: Float, b: Float) -> Float
maximum: fn(a: Float, b: Float) -> Float
minimum: fn(a: Float, b: Float) -> Float
maximum_mag: fn(a: Float, b: Float) -> Float
minimum_mag: fn(a: Float, b: Float) -> Float
maximum_num: fn(a: Float, b: Float) -> Float
minimum_num: fn(a: Float, b: Float) -> Float
maximum_mag_num: fn(a: Float, b: Float) -> Float
minimum_mag_num: fn(a: Float, b: Float) -> Float
total_order: fn(a: Float, b: Float) -> Bool
total_order_mag: fn(a: Float, b: Float) -> Bool
is_signaling: fn(n: Float) -> Bool
canonicalize: fn(n: Float) -> Float
get_payload: fn(n: Float) -> Float?
set_payload: fn(payload: Float) -> Float?
set_payload_signaling: fn(payload: Float) -> Float?
```

### `core.math.random`

```text
seeded_next: fn(state: ^U64) -> U64
seed: fn(value: Int) -[Rand]>
rng: fn(seed_value: Int, keys: ...(Int | String)) -> RNG
int: fn(lo: Int, hi: Int) -[Rand]> Int
float: fn() -[Rand]> Float
float_range: fn(lo: Float, hi: Float) -[Rand]> Float
bool: fn() -[Rand]> Bool
bytes: fn(n: Int) -[Rand]> [U8]
pick: fn<T>(items: [T]) -[Rand]> T?
weighted_pick: fn<T>(items: [T], weights: [Float]) -[Rand]> T?
normal: fn(mean: Float, stddev: Float) -[Rand]> Float
exponential: fn(lambda: Float) -[Rand]> Float
random: fn() -[Rand]> Float
randint: fn(lo: Int, hi: Int) -[Rand]> Int
uniform: fn(lo: Float, hi: Float) -[Rand]> Float
normalvariate: fn(mean: Float, stddev: Float) -[Rand]> Float
gauss: fn(mean: Float, stddev: Float) -[Rand]> Float
expovariate: fn(lambda: Float) -[Rand]> Float
randbytes: fn(n: Int) -[Rand]> [U8]
getrandbits: fn(k: Int) -[Rand]> Int
randrange: fn(start: Int, stop: Int) -[Rand]> Int
choice: fn(items: [Int]) -[Rand]> Int?
choices: fn(items: [Int], n: Int) -[Rand]> [Int]
triangular: fn(low: Float, high: Float, mode: Float) -[Rand]> Float
gammavariate: fn(alpha: Float, beta: Float) -[Rand]> Float
betavariate: fn(alpha: Float, beta: Float) -[Rand]> Float
lognormvariate: fn(mean: Float, sigma: Float) -[Rand]> Float
paretovariate: fn(alpha: Float) -[Rand]> Float
weibullvariate: fn(alpha: Float, beta: Float) -[Rand]> Float
vonmisesvariate: fn(mu: Float, kappa: Float) -[Rand]> Float
binomialvariate: fn(n: Int, p: Float) -[Rand]> Int
```

### `core.math.combinatorics`

```text
permutations: fn<T>(items: ^^[T], k: Int) -> Stream<[T]>
combinations: fn<T>(items: ^^[T], k: Int, *, replacement: Bool{false}) -> Stream<[T]>
powerset: fn<T>(items: ^^[T]) -> Stream<[T]>
product: fn<T>(items: ^^[T], repeat: Int) -> Stream<[T]>
multinomial: fn(parts: [Int]) -> Int?
rising_factorial: fn(n: Int, k: Int) -> Int?
chain: fn<T>(lists: ...([T])) -> [T]
compress: fn<T>(items: [T], mask: [Bool]) -> [T]
unique: fn<T: Equatable>(items: [T]) -> [T]
count_from: fn(start: Int, step: Int, n: Int) -> [Int]
tee: fn<T>(items: [T], copies: Int) -> [[T]]
zip_longest: fn<T>(lists: ...([T]), *, fill: T) -> [[T]]
```

### `core.math.stats`

```text
sum: fn(xs: [Float]) -> Float
prod: fn(xs: [Float]) -> Float
mean: fn(xs: [Float]) -> Float?
fmean: fn(xs: [Float]) -> Float?
geometric_mean: fn(xs: [Float]) -> Float?
harmonic_mean: fn(xs: [Float]) -> Float?
median: fn(xs: [Float]) -> Float?
median_grouped: fn(xs: [Float], interval: Float) -> Float?
median_low: fn(xs: [Float]) -> Float?
median_high: fn(xs: [Float]) -> Float?
median_low_int: fn(xs: [Int]) -> Int?
median_high_int: fn(xs: [Int]) -> Int?
quantile: fn(xs: [Float], p: Float) -> Float?
percentile: fn(xs: [Float], pct: Float) -> Float?
mode: fn(xs: [Float]) -> Float?
multimode: fn(xs: [Float]) -> [Float]
pvariance: fn(xs: [Float]) -> Float?
pstdev: fn(xs: [Float]) -> Float?
variance: fn(xs: [Float]) -> Float?
stdev: fn(xs: [Float]) -> Float?
covariance: fn(xs: [Float], ys: [Float]) -> Float?
correlation: fn(xs: [Float], ys: [Float]) -> Float?
linear_regression: fn(xs: [Float], ys: [Float]) -> SlopeIntercept?
normal_dist: fn(mu: Float, sigma: Float) -> NormalDist
kde: fn(xs: [Float], bandwidth: Float) -> [Float]
kde_random: fn(xs: [Float], bandwidth: Float, n: Int) -[Rand]> [Float]
zscore: fn(xs: [Float]) -> [Float]
min: fn(xs: [Float]) -> Float?
max: fn(xs: [Float]) -> Float?
range: fn(xs: [Float]) -> Float?
cumsum: fn(xs: [Float]) -> [Float]
count: fn(xs: [Float]) -> Int
sumprod: fn(xs: [Float], ys: [Float]) -> Float?
weighted_mean: fn(xs: [Float], weights: [Float]) -> Float?
quantiles: fn(xs: [Float], n: Int) -> [Float]
iqr: fn(xs: [Float]) -> Float?
mad: fn(xs: [Float]) -> Float?
mean_abs_deviation: fn(xs: [Float]) -> Float?
skew: fn(xs: [Float]) -> Float?
kurtosis: fn(xs: [Float]) -> Float?
moving_average: fn(xs: [Float], window: Int) -> [Float]
ewma: fn(xs: [Float], alpha: Float) -> [Float]
cumprod: fn(xs: [Float]) -> [Float]
diff: fn(xs: [Float]) -> [Float]
rank: fn(xs: [Float]) -> [Float]
spearman: fn(xs: [Float], ys: [Float]) -> Float?
r_squared: fn(xs: [Float], ys: [Float]) -> Float?
residuals: fn(xs: [Float], ys: [Float]) -> [Float]
histogram: fn(xs: [Float], bins: Int) -> [Int]
describe: fn(xs: [Float]) -> {max: Float, mean: Float, median: Float, min: Float, n: Int, q1: Float, q3: Float, stdev: Float}
clip: fn(xs: [Float], lo: Float, hi: Float) -> [Float]
winsorize: fn(xs: [Float], p: Float) -> [Float]
pearson: fn(xs: [Float], ys: [Float]) -> Float?
covariance_population: fn(xs: [Float], ys: [Float]) -> Float?
```

### `core.mem`

```text
address_of: fn<T>(value: T) -> Int
pin: fn<T>(place: ^T) -> Pin<T>
from_addr: fn<T>(addr: Int) -> *T
volatile_read: fn<T>(pointer: *T) -> T
volatile_write: fn<T>(pointer: *T, value: T)
copy: fn<T>(to: *T, from: *T, count: Int)
fill: fn<T>(to: *T, value: T, count: Int)
list_append: fn<T>(values: ^[T], from: *T, count: Int) -> Bool
list_copy: fn<T>(to: *T, values: [T], start: Int, count: Int)
alloc_raw: fn(size: Int, align: Int) -> mem.Ptr<U8>?
free_raw: fn(pointer: ^^mem.Ptr<U8>)
mapped: fn(address: Int, bytes: Int)
unmapping: fn(address: Int, bytes: Int)
window: fn<T, O>(owner: O, pointer: *T, count: Int) -> View<T> from owner
stream_store: fn<T>(dst: ^T, value: T)
swap: fn<T>(a: ^T, b: ^T) -[!Panic]>
replace: fn<T>(target: ^T, value: ^^T) -[!Panic]> T
```

### `core.net`

```text
gethostname: fn() -[Env, FS.Read]> String
interfaces: fn() -[FS.Read]> [NetInterface]
ip_addr: fn(text: String) -> IPAddr NetError!
ip_to_string: fn(addr: IPAddr) -> String
ip_is_ipv4: fn(addr: IPAddr) -> Bool
socket_addr: fn(host: String, port: Int) -[Net, Time.Wait]> SocketAddr NetError!
socket_addrs: fn(host: String, port: Int) -[Net, Time.Wait]> [SocketAddr] NetError!
socket_addr_parse: fn(text: String) -> SocketAddr NetError!
socket_host: fn(addr: SocketAddr) -> String
socket_port: fn(addr: SocketAddr) -> Int
socket_to_string: fn(addr: SocketAddr) -> String
socket_type: fn(stream: TCPStream) -> String
tcp_listen: fn(addr: String) -[Net]> TCPListener NetError!
tcp_listen_addr: fn(addr: SocketAddr) -[Net]> TCPListener NetError!
tcp_accept: fn(listener: TCPListener) -[Net, Time.Wait]> TCPStream NetError!
tcp_connect: fn(addr: String) -[Net, Time.Wait]> TCPStream NetError!
tcp_connect_addr: fn(addr: SocketAddr) -[Net, Time.Wait]> TCPStream NetError!
tcp_connect_happy: fn(host: String, port: Int) -[Net, Time.Wait]> TCPStream NetError!
create_connection: fn(host: String, port: Int) -[Net, Time.Wait]> TCPStream NetError!
create_server: fn(host: String, port: Int) -[Net]> TCPListener NetError!
tcp_close: fn(stream: TCPStream) -[Net]> NetError!
tcp_ready: fn(stream: TCPStream, interest: NetReadyInterest, deadline_ms: Int) -[Net, Time.Wait]> NetReady NetError!
ready_readable: fn(ready: NetReady) -> Bool
ready_writable: fn(ready: NetReady) -> Bool
tcp_local_addr: fn(stream: TCPStream) -[Net]> String NetError!
tcp_peer_addr: fn(stream: TCPStream) -[Net]> String NetError!
tcp_local_socket_addr: fn(stream: TCPStream) -[Net]> SocketAddr NetError!
tcp_peer_socket_addr: fn(stream: TCPStream) -[Net]> SocketAddr NetError!
listener_local_socket_addr: fn(listener: TCPListener) -[Net]> SocketAddr NetError!
tcp_reply: fn(stream: ^^TCPStream, status: String, body: String) -[Net, Time.Wait]> NetError!
nodelay: fn(stream: TCPStream) -[Net]> Bool NetError!
set_nodelay: fn(stream: ^TCPStream, on: Bool) -[Net]> NetError!
ttl: fn(stream: TCPStream) -[Net]> Int NetError!
set_ttl: fn(stream: ^TCPStream, hops: Int) -[Net]> NetError!
sendfile: fn(stream: ^TCPStream, path: String) -[Net, Time.Wait]> Int NetError!
udp_bind: fn(addr: String) -[Net]> UDPSocket NetError!
udp_bind_addr: fn(addr: SocketAddr) -[Net]> UDPSocket NetError!
udp_local_addr: fn(socket: UDPSocket) -[Net]> SocketAddr NetError!
udp_send_to: fn(socket: UDPSocket, text: String, addr: SocketAddr) -[Net, Time.Wait]> Int NetError!
udp_recv_from: fn(socket: UDPSocket, limit: Int) -[Net, Time.Wait]> UDPPacket NetError!
udp_send_bytes_to: fn(socket: UDPSocket, bytes: [U8], addr: SocketAddr) -[Net, Time.Wait]> Int NetError!
udp_receive: fn(socket: UDPSocket, limit: Int) -[Net, Time.Wait]> UDPPacket NetError!
udp_packet_data: fn(packet: UDPPacket) -> String
udp_packet_addr: fn(packet: UDPPacket) -> SocketAddr
udp_packet_bytes: fn(packet: UDPPacket) -> [U8]
udp_packet_original_len: fn(packet: UDPPacket) -> Int
udp_packet_truncated: fn(packet: UDPPacket) -> Bool
unix_listen: fn(path: String) -[Net]> UnixListener NetError!
unix_accept: fn(listener: UnixListener) -[Net, Time.Wait]> UnixStream NetError!
unix_connect: fn(path: String, /, *, deadline: Duration?{None}) -[Net, Time.Wait]> UnixStream NetError!
unix_read: fn(stream: ^UnixStream) -[Net, Time.Wait]> String NetError!
unix_send: fn(stream: ^UnixStream, bytes: [U8], fds: [sys.Fd]) -[Net, Time.Wait]> NetError!
unix_receive: fn(stream: ^UnixStream, max: Int) -[Net, Time.Wait]> UnixMessage NetError!
unix_wait: fn(stream: ^UnixStream, timeout_ns: Int) -[Net, Time.Wait]> Bool NetError!
unix_wait_wake: fn(stream: ^UnixStream, wake: sys.Fd, timeout_ns: Int) -[Net, Time.Wait]> Int NetError!
unix_close: fn(stream: UnixStream) -[Net]> NetError!
unix_peer: fn(stream: UnixStream) -[Net]> UnixPeer NetError!
inherited_listeners: fn() -[Net, Env]> [InheritedListener] NetError!
dns_a: fn(name: String) -[Net, Time.Wait]> [IPAddr] NetError!
dns_aaaa: fn(name: String) -[Net, Time.Wait]> [IPAddr] NetError!
dns_a_at: fn(server: String, name: String) -[Net, Time.Wait]> [IPAddr] NetError!
dns_aaaa_at: fn(server: String, name: String) -[Net, Time.Wait]> [IPAddr] NetError!
dns_txt: fn(name: String) -[Net, Time.Wait]> [String] NetError!
dns_txt_at: fn(server: String, name: String) -[Net, Time.Wait]> [String] NetError!
dns_ptr: fn(addr: String) -[Net, Time.Wait]> [String] NetError!
dns_srv: fn(name: String) -[Net, Time.Wait]> [SRVRecord] NetError!
dns_srv_at: fn(server: String, name: String) -[Net, Time.Wait]> [SRVRecord] NetError!
gethostbyname: fn(name: String) -[Net, Time.Wait]> String NetError!
gethostbyaddr: fn(addr: String) -[Net, Time.Wait]> String NetError!
dns_srv_target: fn(record: SRVRecord) -> String
dns_srv_port: fn(record: SRVRecord) -> Int
dns_srv_priority: fn(record: SRVRecord) -> Int
dns_srv_weight: fn(record: SRVRecord) -> Int
getservbyname: fn(name: String) -[Net, Time.Wait]> Int NetError!
getservbyport: fn(port: Int) -[Net, Time.Wait]> String NetError!
error_operation: fn(failure: NetError) -> String
error_message: fn(failure: NetError) -> String
error_address: fn(failure: NetError) -> String?
error_name: fn(failure: NetError) -> String?
error_os_code: fn(failure: NetError) -> Int?
addressfamily: fn(addr: SocketAddr) -> String
```

### `core.net.mail`

```text
addresses: fn(text: String, limits: MailLimits{MailLimits.safe()}) -[]> [MailAddress] MailError!
reader: fn<R: Reader>(input: ^^R, limits: MailLimits{MailLimits.safe()}) -> MailReader<R>
parse: fn(input: ^^[U8], limits: MailLimits{MailLimits.safe()}) -[]> MailMessage MailError!
```

### `core.net.mime`

```text
parse: fn(text: String) -> MIME MIMEError!
from_extension: fn(ext: String) -> String?
extension: fn(mime: String) -> String?
```

### `core.net.tls`

```text
connect: fn(host: String, port: Int) -[Net, Time, Rand, Env.Read, FS.Read, State.Replace]> TLSStream IOError!
client: fn(stream: ^^TCPStream, /, *, server_name: String, config client_config: ClientConfig{ClientConfig{}}, deadline: Duration{Duration{ns: C_NO_DEADLINE}}) -[Net, Time, Rand, Env.Read, FS.Read, State.Replace]> TLSStream NetError!
sni: fn(stream: TLSStream) -[Net, State.Replace]> String
peer_port: fn(stream: TLSStream) -[Net, State.Replace]> Int IOError!
version_name: fn(v: TLSVersion) -> String
parse_version: fn(name: String) -> TLSVersion?
is_tls13: fn(v: TLSVersion) -> Bool
is_tls12: fn(v: TLSVersion) -> Bool
config: fn(host: String) -> ClientConfig
with_alpn: fn(cfg: ClientConfig, proto: String) -> ClientConfig
alpn_h2: fn(cfg: ClientConfig) -> ClientConfig
identity: fn(cert: String, key: String) -> ClientIdentity
roots: fn(path: String) -> RootCertificates
connect_host: fn(cfg: ClientConfig, port: Int) -[Net, Time, Rand, Env.Read, FS.Read, State.Replace]> TLSStream IOError!
flags: fn(cfg: ClientConfig) -> [String]
has_alpn: fn(cfg: ClientConfig, proto: String) -> Bool
valid_dns_name: fn(raw: [U8]) -> Bool
```

### `core.net.dtls`

```text
client_config: fn() -> DTLSClientConfig
version_name: fn() -> String
connect: fn(address: SocketAddr, /, *, server_name: String, config: DTLSClientConfig, deadline: Duration) -[Net, Time, Rand, Env.Read, FS.Read, State.Replace]> DTLSSession IOError!
client: fn(socket: ^^UDPSocket, peer: SocketAddr, /, *, server_name: String, config: DTLSClientConfig, deadline: Duration) -[Net, Time, Rand, Env.Read, FS.Read, State.Replace]> DTLSSession IOError!
listen: fn(addr: String, config: DTLSServerConfig) -[Net, Rand, FS.Read, State.Replace]> DTLSListener IOError!
listen_addr: fn(addr: SocketAddr, config: DTLSServerConfig) -[Net, Rand, FS.Read, State.Replace]> DTLSListener IOError!
server: fn(socket: ^^UDPSocket, config: DTLSServerConfig, /, *, deadline: Duration) -[Net, Time, Rand, FS.Read, State.Replace]> DTLSSession IOError!
read_bytes: fn(session: DTLSSession, n: Int) -[Net, Time.Wait, State.Replace]> [U8] IOError!
read: fn(session: DTLSSession, n: Int) -[Net, Time.Wait, State.Replace]> String IOError!
write_bytes: fn(session: DTLSSession, bytes: [U8]) -[Net, Time.Wait, State.Replace]> IOError!
write: fn(session: DTLSSession, text: String) -[Net, Time.Wait, State.Replace]> IOError!
close: fn(session: DTLSSession) -[Net, Time.Wait, State.Replace]> IOError!
```

### `core.net.url`

```text
literal: fn(literals: [String], holes: [String]) -> URL
parse: fn(text: String) -> URL URLError!
from_parts: fn(scheme: String, host: String, path: String, query_pairs: [[String]], fragment: String) -> URL URLError!
file: fn(path: String) -> URL
data: fn(mime: MIME, payload: String) -> URL
query: fn(pairs: [[String]]) -> String
percent_encode: fn(text: String) -> String
percent_decode: fn(text: String) -> String URLError!
geturl: fn(url: URL) -> String
unparse: fn(url: URL) -> String
urljoin: fn(base: String, rel: String) -> String URLError!
parse_qsl: fn(query_text: String) -> [[String]] URLError!
urlencode: fn(pairs: [[String]]) -> String
split_fragment: fn(url: String) -> {fragment: String, url: String}
quote: fn(text: String) -> String
quote_from_bytes: fn(bytes: [U8]) -> String
quote_plus: fn(text: String) -> String
unquote: fn(text: String) -> String URLError!
unquote_to_bytes: fn(text: String) -> [U8] URLError!
unquote_plus: fn(text: String) -> String URLError!
urlparse: fn(text: String) -> URL URLError!
urlsplit: fn(text: String) -> URL URLError!
urlunparse: fn(url: URL) -> String
urlunsplit: fn(url: URL) -> String
urldefrag: fn(text: String) -> {url: String, fragment: String}
parse_qs: fn(query_text: String) -> [[String]] URLError!
```

### `core.net.ws`

```text
connect: fn(url_text: String) -[Net, Time.Wait, Rand, State.Replace]> WsConn WsError!
connect_secure: fn(url_text: String, config: tls.ClientConfig{tls.ClientConfig.default()}) -[Net, Time, Rand, Env.Read, FS.Read, State.Replace]> WsConn WsError!
upgrade: fn(request: HTTPRequest) -[Net, Time.Wait, State.Replace]> WsConn WsError!
```

### `core.net.ip`

```text
ipv4: fn(a: Int, b: Int, c: Int, d: Int) -> IPv4 IOError!
parse_ipv4: fn(text: String) -> IPv4 IOError!
ipv4_to_string: fn(addr: IPv4) -> String
ipv4_int: fn(addr: IPv4) -> Int
ipv4_from_int: fn(n: Int) -> IPv4 IOError!
is_private: fn(addr: IPv4) -> Bool
is_loopback: fn(addr: IPv4) -> Bool
is_link_local: fn(addr: IPv4) -> Bool
is_multicast: fn(addr: IPv4) -> Bool
is_reserved: fn(addr: IPv4) -> Bool
is_unspecified: fn(addr: IPv4) -> Bool
is_global: fn(addr: IPv4) -> Bool
is_public_destination: fn(addr: IPv4) -> Bool
network: fn(cidr: String) -> Network IOError!
network_contains: fn(net: Network, addr: IPv4) -> Bool
network_broadcast: fn(net: Network) -> IPv4
network_hosts: fn(net: Network) -> Int
parse_ipv6: fn(text: String) -> IPv6 IOError!
ipv6_to_string: fn(addr: IPv6) -> String
ipv6_is_loopback: fn(addr: IPv6) -> Bool
ipv6_is_unspecified: fn(addr: IPv6) -> Bool
ipv6_is_link_local: fn(addr: IPv6) -> Bool
packed_ipv4: fn(addr: IPv4) -> [U8]
from_packed_ipv4: fn(bytes: [U8]) -> IPv4 IOError!
reverse_pointer: fn(addr: IPv4) -> String
with_prefixlen: fn(net: Network) -> String
with_netmask: fn(net: Network) -> String
with_hostmask: fn(net: Network) -> String
num_addresses: fn(net: Network) -> Int
network_first: fn(net: Network) -> IPv4
network_last: fn(net: Network) -> IPv4
network_overlaps: fn(a: Network, b: Network) -> Bool
subnet_of: fn(inner: Network, outer: Network) -> Bool
supernet_of: fn(outer: Network, inner: Network) -> Bool
supernet: fn(net: Network) -> Network
subnets: fn(net: Network, new_prefix: Int) -> [Network]
hosts: fn(net: Network) -> [IPv4]
interface: fn(text: String) -> IPv4Interface IOError!
is_carrier_grade_nat: fn(addr: IPv4) -> Bool
is_benchmarking: fn(addr: IPv4) -> Bool
is_documentation: fn(addr: IPv4) -> Bool
is_shared: fn(addr: IPv4) -> Bool
ipv6_is_multicast: fn(addr: IPv6) -> Bool
ipv6_is_private: fn(addr: IPv6) -> Bool
ipv6_is_global: fn(addr: IPv6) -> Bool
ipv6_is_public_destination: fn(addr: IPv6) -> Bool
ipv6_packed: fn(addr: IPv6) -> [U8]
ipv6_compressed: fn(addr: IPv6) -> String
compare_ipv4: fn(a: IPv4, b: IPv4) -> Int
ipv4_equals: fn(a: IPv4, b: IPv4) -> Bool
```

### `core.package`

```text
spdx_list_version: fn() -> String
spdx_license_ids: fn() -> [String]
spdx_exception_ids: fn() -> [String]
```

### `core.perf`

```text
fidelity: fn() -[Env]> Float
default_fidelity: fn() -> Float
override_fidelity: fn(value: Float) -[Env]> PerfError!
reset_fidelity: fn() -[Env]>
heap_mark: fn(name: String) -[Env]>
of: fn(level: Float) -> Perf
is_full: fn(perf: Perf) -> Bool
is_low: fn(perf: Perf) -> Bool
scale: fn(perf: Perf, work: Int) -> Int
zone: fn(name: String) -> Zone
frame: fn()
plot: fn(name: String, value: Float)
progress: fn(name: String)
profile: fn(meta: Compiler)
```

### `core.plugin`

```text
load: fn(path: String, authority: Authority, /, *, limits: Limits{Limits{}}) -[Exec]> Plugin
```

### `core.predicate`

```text
lift: fn(source: String, subject: String, captures: [PredicateCapture]?) -> PredicateExpr
sql_fix: fn() -> String
sql_where: fn(expr: PredicateExpr, prefix: String) -> PredicateSQL PredicateSQLError!
sql_check: fn(rule: PredicateInfo, prefix: String) -> String?
json_schema_field: fn(rules: [PredicateInfo], field: String, list_items: Bool{false}) -> String
json_schema_object: fn(rules: [PredicateInfo]) -> String
schema_line: fn(rule: PredicateInfo) -> String
int_domain: fn(rules: [PredicateInfo], field: String, low: Int, high: Int) -> {low: Int, high: Int}
linear_facts: fn(expr: PredicateExpr) -> [PredicateLinear]
linear_rule: fn(expr: PredicateExpr) -> [PredicateLinear]?
prove: fn(rule: PredicateExpr, fields: [PredicateBinding], guards: [PredicateExpr]) -> PredicateVerdict
decide: fn(facts: [PredicateLinear], goal: PredicateLinear) -> PredicateVerdict
```

### `core.prelude`

```text
keep: fn<T>(value: T) -> T
identity: fn(value: ^^String) -> String
always: fn(value: Bool) -> Bool
identity_int: fn(value: Int) -> Int
identity_float: fn(value: Float) -> Float
identity_bool: fn(value: Bool) -> Bool
const_int: fn(value: Int, ignored: Int) -> Int
const_bool: fn(value: Bool, ignored: Bool) -> Bool
not_bool: fn(value: Bool) -> Bool
min: fn<T: Comparable>(a: T, b: T, rest: ...T) -> T
max: fn<T: Comparable>(a: T, b: T, rest: ...T) -> T
clamp: fn<T: Comparable>(x: T, lo: T, hi: T) -> T
option_or_err: fn<T>(value: ^^T?, why: ^^String) -> T Err!
```

### `core.process`

```text
signals: fn(kinds: [ProcessSignal]) -[Exec]> SignalSubscription IOError!
args: fn() -[Exec.Args]> [String]
check: fn(receipt: ProcessReceipt) IOError!
stdin_text: fn(spec: ProcessSpec, text: String) -[Exec, Time.Wait]> IOError!
getstatusoutput: fn(spec: ProcessSpec) -[Exec, Time.Wait]> {status: Int, output: String} IOError!
shell: fn(line: String) -[Exec, Env]> ProcessSpec
arg: fn(spec: ProcessSpec, extra: String) -> ProcessSpec
args_extend: fn(spec: ProcessSpec, extra: [String]) -> ProcessSpec
cmd: fn(argv: [String]) -[Exec]> ProcessSpec
run: fn(argv: [String], authority: Authority?{None}) -[Exec]> ProcessReceipt IOError!
current_pid: fn() -[Env]> Int
cwd: fn(spec: ProcessSpec, path: String) -> ProcessSpec
env: fn(spec: ProcessSpec, key: String, value: String) -> ProcessSpec
env_get: fn(name: String) -[Env]> String?
exit: fn(code: Int) -[Exec.Exit]> Never
fail: fn(code: Int, message: String) -[Exec.Exit, IO, Time.Wait]> Never
exec: fn(argv: [String], env env_vars: [String:String]{[String:String]{}}) -[Exec, IO, Time.Wait]> Never
exit_unmapped: fn(code: Int) -[Exec.Exit]> Never
on_signal: fn(signal: ProcessSignal) -[Exec]>
pipeline: fn(steps: [ProcessSpec]) -[Exec, Time.Wait]> ProcessReceipt IOError!
run_spec: fn(spec: ProcessSpec) -[Exec, Time.Wait]> ProcessReceipt IOError!
run_all: fn(specs: [ProcessSpec], jobs: Int) -[Exec, Time.Wait]> [ProcessReceipt IOError!] IOError!
status_ok: fn(receipt: ProcessReceipt) -> Bool
which: fn(name: String) -[FS, Env]> String?
call: fn(spec: ProcessSpec) -[Exec, Time.Wait]> Int IOError!
capture: fn(spec: ProcessSpec) -[Exec, Time.Wait]> ProcessReceipt IOError!
check_call: fn(spec: ProcessSpec) -[Exec, Time.Wait]> ProcessReceipt IOError!
check_output: fn(spec: ProcessSpec) -[Exec, Time.Wait]> String IOError!
combined_output: fn(receipt: ProcessReceipt) -> String
env_get_or: fn(name: String, fallback: String) -[Env]> String
env_nonempty: fn(name: String) -[Env]> String?
env_keys: fn() -[Env]> [String] EnvError!
env_set: fn(spec: ProcessSpec, key: String, value: String) -> ProcessSpec
env_truthy: fn(name: String) -[Env]> Bool
failed: fn(receipt: ProcessReceipt) -> Bool
list2cmdline: fn(argv: [String]) -> String
signal_number: fn(signal: ProcessSignal) -> Int
stderr_lines: fn(receipt: ProcessReceipt) -> [String]
stdout_lines: fn(receipt: ProcessReceipt) -> [String]
exited: fn(receipt: ProcessReceipt) -> Bool
exit_status: fn(receipt: ProcessReceipt) -> Int
```

### `core.reactive`

```text
unsubscribe: fn(e: Effect) -> Effect
is_active: fn(e: Effect) -> Bool
signal: fn<T>(value: T) -> Signal<T>
set: fn<T>(sig: Signal<T>, value: T) -> Signal<T>
set_if_changed: fn(sig: Signal<Int>, value: Int) -> Signal<Int>
changed: fn(sig: Signal<Int>, value: Int) -> Bool
computed_update: fn(c: Computed<Int>, delta: Int) -> Computed<Int>
computed_version: fn<T>(c: Computed<T>) -> Int
effect_run_if: fn(e: Effect, value: Int) -> Effect
effect_changed: fn(e: Effect, value: Int) -> Bool
get: fn<T>(sig: Signal<T>) -> T
version: fn<T>(sig: Signal<T>) -> Int
update: fn(sig: Signal<Int>, delta: Int) -> Signal<Int>
computed_get: fn<T>(c: Computed<T>) -> T
computed_set: fn<T>(c: Computed<T>, value: T) -> Computed<T>
effect_run: fn(e: Effect, value: Int) -> Effect
effect_last: fn(e: Effect) -> Int
computed: fn<T>(compute: fn() -> T) -> Computed<T>
derived: fn<T>(compute: fn() -> T) -> Derived<T>
autorun: fn(body: fn()) -> Effect
live_encode_arg_strict: fn<A: Encode>(source: String, arg_index: Int, value: A) -> String LiveKeyError!
state: fn<T: [Encode, Decode], E: [Encode, Decode]>(binding: Live<T, E>) -> Loadable<T, E>
watch: fn<T: [Encode, Decode], E: [Encode, Decode]>(socket: WsConn, binding: Live<T, E>) -[Net, State.Read, State.Replace]>
live_stats: fn() -> String
live: fn<T: [Encode, Decode], E: [Encode, Decode]>(run: ^^fn() -[DB.Read, Net, Time, Rand, Env.Read, FS.Read, State]> T E!) -> Live<T, E>
subscribe: fn<T: [Encode, Decode], E: [Encode, Decode]>(run: ^^fn() -[DB.Read, Net, Time, Rand, Env.Read, FS.Read, State]> T E!, every: Duration?{None}) -> Live<T, E>
push: fn<S>(_source: S)
invalidate: fn<S>(_source: S)
```

### `core.reactive.loadable`

```text
idle: fn<T, E>() -> Loadable<T, E>
loading: fn<T, E>() -> Loadable<T, E>
loaded: fn<T, E>(value item: T) -> Loadable<T, E>
failed: fn<T, E>(reason cause: E) -> Loadable<T, E>
is_idle: fn<T, E>(state: Loadable<T, E>) -> Bool
is_loading: fn<T, E>(state: Loadable<T, E>) -> Bool
is_loaded: fn<T, E>(state: Loadable<T, E>) -> Bool
is_failed: fn<T, E>(state: Loadable<T, E>) -> Bool
value: fn<T, E>(state: Loadable<T, E>) -> T?
reason: fn<T, E>(state: Loadable<T, E>) -> E?
retry: fn<T, E>(state: Loadable<T, E>) -> Loadable<T, E>
```

### `core.reflect`

```text
of: fn<T>(value: T) -> Value
inspect: fn(value: String) -> ReflectValue
```

### `core.regex`

```text
flags: fn(ignore_case: Bool, multiline: Bool, dot_matches_newline: Bool) -> RegexFlags
escape: fn(text: String) -> String
compile: fn(pattern: String) -> Regex RegexError!
compile_with: fn(pattern: String, regex_flags: RegexFlags) -> Regex RegexError!
is_match: fn(pattern: Regex, text: String) -> Bool
full_match: fn(pattern: Regex, text: String) -> Bool
match_full: fn(pattern: Regex, text: String) -> Match?
match: fn(pattern: Regex, text: String) -> Match?
finditer: fn(pattern: Regex, text: String) -> [Match]
find: fn(pattern: Regex, text: String) -> String?
find_all: fn(pattern: Regex, text: String) -> [String]
matches: fn(pattern: Regex, text: String) -> [Match]
count: fn(pattern: Regex, text: String) -> Int
named_captures: fn(pattern: Regex) -> [String]
split: fn(pattern: Regex, text: String) -> [String]
split_limit: fn(pattern: Regex, text: String, n: Int) -> [String]
replace: fn(pattern: Regex, text: String, replacement: String, *, limit: Int?{None}) -> String
expand: fn(m: Match, template: String) -> String
regex: fn(pattern: String) -> Regex RegexError!
join: fn(pattern: Regex) -> String
search: fn(pattern: Regex, text: String) -> Match?
findall: fn(pattern: Regex, text: String) -> [String]
fullmatch: fn(pattern: Regex, text: String) -> Bool
sub: fn(pattern: Regex, text: String, replacement: String) -> String
subn: fn(pattern: Regex, text: String, replacement: String) -> {text: String, count: Int}
```

### `core.retry`

```text
retry_run: fn<R, F: Transient>(policy: Retry, call: fn() -> R F!) -[Time.Wait, Context.Read]> R F!
```

### `core.rt`

```text
callback: fn(rate_hz: Int, frames_per_buffer: Int, on_buffer: fn([Float]) -[]>) -> RealtimeStream
```

### `core.service`

```text
tree: fn(name: String) -> ServiceTree
runtime: fn(store: String, retention: Duration) -> ServiceRuntime
state_store: fn(path: String) -[FS.Read]> ServiceStateStore ServiceError!
restart_one_for_one: fn() -> ServiceRestart
restart_one_for_all: fn() -> ServiceRestart
restart_rest_for_one: fn() -> ServiceRestart
delivery_at_most_once: fn() -> ServiceDelivery
delivery_durable: fn() -> ServiceDelivery
```

### `core.sync`

```text
text_new: fn(replica: String, value: String) -> SyncText
text_set: fn(doc: SyncText, replica: String, value: String) -> SyncText
text_edit: fn(doc: SyncText, replica: String, index: Int, delete_count: Int, value: String) -> SyncText
text_merge: fn(left: SyncText, right: SyncText) -> SyncText
text_show: fn(doc: SyncText) -> String
text_metadata: fn(doc: SyncText) -> String
counter_new: fn(replica: String, value: Int) -> SyncCounter
counter_inc: fn(counter: SyncCounter, replica: String, delta: Int) -> SyncCounter
counter_merge: fn(left: SyncCounter, right: SyncCounter) -> SyncCounter
counter_value: fn(counter: SyncCounter) -> Int
map_new: fn() -> SyncMap
map_set: fn(map: SyncMap, key: String, value: String) -> SyncMap
map_delete: fn(map: SyncMap, key: String) -> SyncMap
map_get: fn(map: SyncMap, key: String) -> String?
map_merge: fn(left: SyncMap, right: SyncMap) -> SyncMap
map_show: fn(map: SyncMap) -> String
list_new: fn() -> SyncList
list_push: fn(list: SyncList, replica: String, value: String) -> SyncList
list_merge: fn(left: SyncList, right: SyncList) -> SyncList
list_show: fn(list: SyncList) -> String
policy_new: fn() -> RowPolicy
policy_grant: fn(policy: RowPolicy, action: String) -> RowPolicy
policy_deny: fn(policy: RowPolicy, action: String) -> RowPolicy
policy_revoke: fn(policy: RowPolicy, action: String) -> RowPolicy
policy_allows: fn(policy: RowPolicy, action: String) -> Bool
policy_show: fn(policy: RowPolicy) -> String
text_clock: fn(doc: SyncText) -> Int
```

### `core.sys`

```text
usize_max: fn() -> U64
get: fn(var_name: String) -[Env.Read]> String?
set: fn(var_name: String, value: String) -[Env.Replace]> EnvError!
unset: fn(var_name: String) -[Env.Replace]> Bool EnvError!
vars: fn() -[Env.Read]> [String] EnvError!
environment: fn() -[Env.Read]> [String:String]
current_dir: fn() -[FS, Env]> String IOError!
home_dir: fn() -[Env]> String?
cache_dir: fn() -[Env, FS.Read]> String?
data_dir: fn() -[Env, FS.Read]> String?
config_dir: fn() -[Env, FS.Read]> String?
name: fn() -> String
family: fn() -> String
arch: fn() -> String
temp_dir: fn() -[Env]> String
executable: fn() -[Env]> String
hostname: fn() -[Env, FS]> String
username: fn() -[Env]> String
release: fn() -[Env, FS, Exec, Time.Wait]> String
version: fn() -[Env, FS, Exec, Time.Wait]> String
expand: fn(value: String) -[Env]> String
env_file: fn(path: String) -[Env, FS.Read]> [String:String] IOError!
env_text: fn(text: String, env_vars: [String:String], source: String{"env text"}) -> [String:String] IOError!
pid: fn() -[Env]> Int
getpid: fn() -[Env]> Int
cpu_count: fn() -[Env]> Int
timing_host: fn() -[Env]> TimingHost
getppid: fn() -[Env]> Int
getuid: fn() -[Env]> Int
geteuid: fn() -[Env]> Int
getgid: fn() -[Env]> Int
getegid: fn() -[Env]> Int
getpgrp: fn() -[Env]> Int
umask: fn(mask: Int) -[FS, Env]> Int
exitcode: fn(code: Int) -> Int
success: fn(code: Int) -> Bool
uptime: fn() -[Time, Env, FS]> Float
getgroups: fn() -[Env]> [Int]
loadavg: fn() -[Env]> [Float]
times: fn() -[Env]> [Float]
cpu_time_limit: fn() -[Env]> {soft: Duration?, hard: Duration?} IOError!
memory_limit: fn() -[Env]> {soft: Int?, hard: Int?} IOError!
open_file_limit: fn() -[Env]> {soft: Int?, hard: Int?} IOError!
core_file_limit: fn() -[Env]> {soft: Int?, hard: Int?} IOError!
stack_limit: fn() -[Env]> {soft: Int?, hard: Int?} IOError!
set_cpu_time_limit: fn(soft: Duration?, hard: Duration?) -[Env, Exec]> IOError!
set_memory_limit: fn(soft: Int?, hard: Int?) -[Env, Exec]> IOError!
set_open_file_limit: fn(soft: Int?, hard: Int?) -[Env, Exec]> IOError!
set_core_file_limit: fn(soft: Int?, hard: Int?) -[Env, Exec]> IOError!
set_stack_limit: fn(soft: Int?, hard: Int?) -[Env, Exec]> IOError!
usage: fn(of: UsageOf{.Program}) -[Env]> ResourceUsage IOError!
lock_memory: fn(future: Bool{false}) -[Env]> IOError!
scheduling: fn(target_pid: Int{0}) -[Env]> Scheduling IOError!
set_scheduling: fn(policy: Scheduling, target_pid: Int{0}) -[Env, Exec]> IOError!
round_robin_interval: fn(target_pid: Int{0}) -[Env]> Duration IOError!
cpu_time: fn(target_pid: Int{0}) -[Env]> Duration IOError!
tree_cpu_time: fn(target_pid: Int{0}) -[Env, FS.Read]> Duration IOError!
set_wall_clock: fn(time: DateTime) -[Env]> IOError!
getpgid: fn(target_pid: Int) -[Env]> Int IOError!
getsid: fn(target_pid: Int) -[Env]> Int IOError!
getpriority: fn(which: Int) -[Env]> Int IOError!
setpriority: fn(which: Int, priority: Int) -[Env]> IOError!
sync: fn() -[FS, Env]>
stop: fn(code: Int) -[Env, Exec]>
set_current_dir: fn(path: String) -[FS, Env]> IOError!
pipe: fn() -[FS, Env]> [Int] IOError!
close_fd: fn(fd: Int) -[FS, Env]>
open_pipe: fn() -[Env]> [Fd] IOError!
open_socket_pair: fn() -[Env]> [Fd] IOError!
open_pseudoterminal: fn() -[Env]> PseudoTerminal IOError!
shared_memory: fn(size: Int(1..1073741824)) -[Env]> SharedMemory IOError!
atexit: fn(handler: fn()) -[Env]>
on_interrupt: fn(handler: fn()) -[Env]>
mkfifo: fn(path: String, mode: Int) -[FS, Env]> IOError!
mknod: fn(path: String, mode: Int, kind: DeviceKind, major: Int, minor: Int) -[FS, Env]> IOError!
fork: fn() -[Env, Exec]> Int IOError!
setsid: fn() -[Env, Exec]> Int IOError!
wait: fn() -[Env, Time.Wait]> Int IOError!
waitpid: fn(target_pid: Int, options: Int) -[Env, Time.Wait]> Int IOError!
setuid: fn(uid: Int) -[Env]> IOError!
setgid: fn(gid: Int) -[Env]> IOError!
user_ids: fn() -[Env]> Ids IOError!
group_ids: fn() -[Env]> Ids IOError!
set_user_ids: fn(real: Int?{None}, effective: Int?{None}, saved: Int?{None}) -[Env]> IOError!
set_group_ids: fn(real: Int?{None}, effective: Int?{None}, saved: Int?{None}) -[Env]> IOError!
users: fn() -[FS.Read]> [User] IOError!
user: fn(user_name: String) -[FS.Read]> User? IOError!
user_by_id: fn(uid: Int) -[FS.Read]> User? IOError!
groups: fn() -[FS.Read]> [Group] IOError!
group: fn(group_name: String) -[FS.Read]> Group? IOError!
group_by_id: fn(gid: Int) -[FS.Read]> Group? IOError!
setpgrp: fn() -[Env]> IOError!
setpgid: fn(target_pid: Int, pgid: Int) -[Env]> IOError!
kill: fn(target_pid: Int, signal: Int) -[Env]> IOError!
reset_signal: fn(number: Int) -[Env]> IOError!
initgroups: fn(user_name: String, gid: Int) -[Env]> IOError!
platform: fn() -> String
is_windows: fn() -> Bool
is_unix: fn() -> Bool
is_linux: fn() -> Bool
is_macos: fn() -> Bool
uname: fn() -[Env, FS, Exec, Time.Wait]> String
sysname: fn() -[Env]> String
machine: fn() -[Env]> String
pathsep: fn() -[Env]> String
linesep: fn() -[Env]> String
decode: fn<T: Decode>(prefix: String{""}, file: String{".env"}, allow: [String]{}) -[FS, Env, Exec]> T [FieldError]!
```

### `core.tasks`

```text
after: fn<T>(delay: time.Duration, value: T) -[Time.Wait]> Receiver<T>
interval: fn(period: time.Duration) -[Time.Wait]> Receiver<Int>
yield_now: fn() -[Time.Wait]>
current_task: fn() -> TaskID
queued_task: fn(handle: Int) -> QueuedTask
queued_handle: fn(task: QueuedTask) -> Int
cpu_ns: fn() -[Time]> Int
recv: fn<T>(rx: Receiver<T>) -[Time.Wait]> T?
get: fn<T>(rx: Receiver<T>) -[Time.Wait]> T?
result: fn<T>(rx: Receiver<T>) -[Time.Wait]> T?
wait: fn<T>(rx: Receiver<T>) -[Time.Wait]> T?
waitall: fn<T>(receivers: [Receiver<T>]) -[Time.Wait]> [T?]
waitany: fn<T>(receivers: [Receiver<T>]) -[Time.Wait]> {index: Int, value: T?}
quiesce: fn() -[Exec, Time.Wait]> Bool
is_timer: fn<T>(rx: Receiver<T>) -> Bool
is_interval: fn<T>(rx: Receiver<T>) -> Bool
is_canceled: fn<T>(rx: Receiver<T>) -> Bool
is_ready: fn<T>(rx: Receiver<T>) -> Bool
delay_ms: fn<T>(rx: Receiver<T>) -> Int
try_recv: fn<T>(rx: Receiver<T>) -> T?
cancel: fn<T>(rx: Receiver<T>) -[Time]> Receiver<T>
supervised_group: fn(policy: RestartPolicy) -> SupervisedGroup
channel: fn(buffer_size: Int) -> TaskState TaskStateError!
put: fn(state: TaskState, value: Int) -> TaskState TaskStateError!
clear: fn(state: TaskState) -> TaskState
shutdown: fn(state: TaskState) -> TaskState
stop: fn(state: TaskState) -> TaskState
reset: fn(state: TaskState) -> TaskState
lock: fn() -> TaskState
acquire: fn(state: TaskState) -> TaskState TaskStateError!
release: fn(state: TaskState) -> TaskState
notify: fn(state: TaskState) -> TaskState
start: fn<T>(rx: Receiver<T>) -> Receiver<T>
run: fn() -[Time.Wait]>
is_closed: fn(state: TaskState) -> Bool
is_locked: fn(state: TaskState) -> Bool
size: fn(state: TaskState) -> Int
capacity: fn(state: TaskState) -> Int
generation: fn(state: TaskState) -> Int
spawn_name: fn(name: String) -> String
map_concurrent: fn<T, U>(source: ^^Stream<T>, work: ^^fn(T) -> U, *, limit: Int, order: StreamOrder{StreamOrder.Source}) -[Time.Wait]> Stream<U>
```

### `core.term`

```text
print: fn(text: String) -[IO, Time.Wait]>
eprint: fn(text: String) -[IO, Time.Wait]>
ask: fn(prompt: String{""}) -[IO, Time.Wait, Context.Read, State.Replace]> String IOError!
readline: fn(prompt: String{""}) -[IO, Time.Wait, Context.Read, State.Replace]> String IOError!
secret: fn(prompt: String) -[IO, Time.Wait, Context.Read, State.Replace]> String IOError!
input_secret: fn(prompt: String) -[IO, Time.Wait, Context.Read, State.Replace]> String IOError!
guided_mode: fn() -[IO, Context.Read]> GuidedMode
guided_page: fn<E>(title: String, fields: [GuidedField], check: fn(Int, String) -> String E!, submit: fn([String]) -> GuidedIssue? E!) -[IO, Time.Wait, Context.Read, State.Replace]> GuidedEnd (E | IOError)!
read_all_input: fn() -[IO, Time.Wait]> String IOError!
read_until: fn(delimiter: String) -[IO, Time.Wait]> String IOError!
take_bytes: fn(n: Int) -[IO, Time.Wait]> [U8] IOError!
binread: fn(path: String) -[FS, IO, Time.Wait]> [U8] IOError!
binwrite: fn(path: String, bytes: [U8]) -[FS, IO, Time.Wait]> IOError!
confirm: fn(prompt: String) -[IO, Time.Wait, Context.Read, State.Replace]> Bool
choose: fn(prompt: String, options: [String]) -[IO, Time.Wait, Context.Read, State.Replace]> String IOError!
stdin: fn() -> StdinHandle
stdout: fn() -> Stdout
stderr: fn() -> Stderr
buffered: fn() -> StdinHandle
terminal_width: fn() -[IO]> Int
terminal_height: fn() -[IO]> Int
style: fn(style_name: String, text: String) -[IO]> String
style_force: fn(style_name: String, text: String) -> String
keys: fn() -[IO, Time.Wait]> Receiver<Key>
execute: fn(commands: ...Command) -[IO, Time.Wait, State]> IOError!
restore: fn() -[IO, Time.Wait, State]> [Command] IOError!
progress: fn(label: String) -[IO, Time.Wait, Context.Read, State.Replace]> IOError!
progress_each: fn<T, E>(items: [T], description: String, work: fn(T) E!, *, template: String{""}, unit: String{""}, transient: Bool{false}, enabled: Bool{true}) -[IO]> Int E!
progress_bytes: fn<E>(chunks: [[U8]], description: String, work: fn([U8]) E!, *, total: Int?{None}, template: String{""}, transient: Bool{false}, enabled: Bool{true}) -[IO]> Int E!
progress_task: fn<R, E>(description: String, work: fn(^ProgressTask) -> R E!, *, total: Int?{None}, template: String{""}, unit: String{""}, transient: Bool{false}, enabled: Bool{true}) -[IO]> R E!
```

### `core.testing`

```text
assert_equal: fn(comparison: TestComparison) -> Bool
compare: fn<E>(cases: [Dyn], reference: fn(Dyn) -> Dyn E!, candidate: fn(Dyn) -> Dyn E!, relation: String) -> TestComparison E!
snap: fn(name: String, value: String) -[FS, Env]> Bool
golden: fn(name: String, value: String) -[FS, Env]> Bool
fixture: fn(name: String) -[FS]> String
skip: fn(reason: String)
temp_dir: fn(prefix: String) -[FS]> String
corpus: fn(glob: String) -[FS]> [String]
corpus_entries: fn(root: String, suffix: String) -[FS]> [CorpusEntry]
fake_data: fn(seed: Int) -> Fake
test_suite: fn() -> Test
histories: fn<T>(seed: Int, cases: Int, strategy: HistoryStrategy<T>?{None}, model: ^^fn([T]) -> Dyn Err!, actual: ^^fn([T]) -> Dyn Err!, observe: ^^fn(Dyn) -> Dyn Err!, __command_type: String{""}, __source: String{""}, __tool: String{""}, __target: String{""}, __unsupported: String{""}, __variants: [String], __make: [fn(Int, [Int], [Bool], [String]) -[]> T]) -> TestComparison Err!
world: fn(body: fn(DeterministicWorld))
status: fn(comparison: TestComparison) -> String
unified_diff: fn(expected_header: String, actual_header: String, expected: String, actual: String, max_body_lines: Int{0}) -> String
```

### `core.text`

```text
byte_count: fn(text: String) -> Int
is_ascii: fn(text: String) -> Bool
scalar_count: fn(text: String) -> Int
scalars: fn(text: String) -> [String]
casefold: fn(text: String) -> String
caseless_eq: fn(left: String, right: String) -> Bool
nfc: fn(text: String) -> String
nfd: fn(text: String) -> String
nfkc: fn(text: String) -> String
nfkd: fn(text: String) -> String
graphemes: fn(text: String) -> [String]
words: fn(text: String) -> [String]
sentences: fn(text: String) -> [String]
inspect: fn(text: String) -> [String]
char_indices: fn(text: String) -> [String]
display_width: fn(text: String) -> Int
grapheme_views: fn(text: String) -> [String]
word_views: fn(text: String) -> [String]
line_views: fn(text: String) -> [String]
byte_views: fn(text: String) -> [String]
is_alphabetic: fn(text: String) -> Bool
is_numeric: fn(text: String) -> Bool
is_whitespace: fn(text: String) -> Bool
is_blank: fn(text: String) -> Bool
is_graphic: fn(text: String) -> Bool
is_punctuation: fn(text: String) -> Bool
has_control: fn(value: String) -> Bool
trim: fn(text: String) -> String
trim_start: fn(text: String) -> String
trim_end: fn(text: String) -> String
decode_latin1: fn(bytes: [U8]) -> String
leading_int: fn(text: String) -> Int?
pad_start: fn(text: String, width: Int, fill: String) -> String
pad_end: fn(text: String, width: Int, fill: String) -> String
center: fn(text: String, width: Int, fill: String) -> String
starts_any: fn(text: String, prefixes: [String]) -> Bool
ends_any: fn(text: String, suffixes: [String]) -> Bool
splitn: fn(text: String, sep: String, n: Int) -> [String]
rsplitn: fn(text: String, sep: String, n: Int) -> [String]
encode_cp: fn(cp: Int) -> String
collate: fn(left: String, right: String) -> Ordering
collation_key: fn(value: String) -> [U8]
```

### `core.text.fmt`

```text
number: fn(n: Int) -> String
bin: fn(n: Int) -> String
oct: fn(n: Int) -> String
hex: fn(n: Int, width: Int) -> String
radix: fn(n: Int, base: Int, *, width: Int{0}) -> String
ordinal: fn(n: Int) -> String
plural: fn(n: Int, singular: String, many: String) -> String
pad: fn(text: String, width: Int, *, fill: String{" "}, align: Align{.Left}) -> String
grouped: fn(n: Float, frac: Int) -> String
decimal: fn(n: Float, frac: Int) -> String
shortest: fn(n: Float) -> String
percent: fn(n: Float, frac: Int) -> String
quantity: fn(n: Float) -> String
sci: fn(n: Float, frac: Int) -> String
pretty: fn(value: String) -> String
bytes: fn(n: Int) -> String
bytes_binary: fn(n: Int) -> String
duration: fn(n: Int) -> String
```

### `core.text.html`

```text
escape: fn(text: String) -> String
escape_quote: fn(text: String, quote: Bool) -> String
unescape: fn(text: String) -> String
strip_tags: fn(text: String) -> String
unescape_and_strip: fn(text: String) -> String
attr_escape: fn(text: String) -> String
text_escape: fn(text: String) -> String
parse: fn(text: String) -> Dyn HTMLError!
parse_with: fn(text: String, limits: HTMLLimits) -> Dyn HTMLError!
elements: fn(tree: Dyn, name: String) -> [Dyn]
text_content: fn(node: Dyn) -> String
```

### `core.text.wrap`

```text
wrap: fn(text: String, width: Int) -> [String]
fill: fn(text: String, width: Int) -> String
shorten: fn(text: String, width: Int, placeholder: String) -> String
indent: fn(text: String, prefix: String) -> String
dedent: fn(text: String) -> String
expand_tabs: fn(text: String, tabsize: Int) -> String
html_escape: fn(text: String, quote: Bool) -> String
html_unescape: fn(text: String) -> String
wrapper: fn(width: Int) -> Wrapper
wrap_with: fn(text: String, spec: Wrapper) -> [String]
fill_with: fn(text: String, spec: Wrapper) -> String
indent_with: fn(text: String, prefix: String, predicate_nonblank: Bool) -> String
wrap_paragraphs: fn(text: String, width: Int) -> String
hanging_indent: fn(text: String, first: String, rest: String, width: Int) -> String
```

### `core.text.parse`

```text
split: fn(text: String, sep: String) -> [String]
rsplit: fn(text: String, sep: String, maxsplit: Int) -> [String]
split_once: fn(text: String, sep: String) -> {found: Bool, head: String, tail: String}
partition: fn(text: String, sep: String) -> {head: String, sep: String, tail: String}
rpartition: fn(text: String, sep: String) -> {head: String, sep: String, tail: String}
find: fn(text: String, needle: String) -> Int?
rfind: fn(text: String, needle: String) -> Int?
count: fn(text: String, needle: String) -> Int
replace: fn(text: String, old: String, new: String, max_count: Int) -> String
starts_with: fn(text: String, prefix: String) -> Bool
ends_with: fn(text: String, suffix: String) -> Bool
strip_prefix: fn(text: String, prefix: String) -> String
strip_suffix: fn(text: String, suffix: String) -> String
parse_int: fn(text: String) -> Int?
parse: fn(text: String) -> Int?
parse_int_base: fn(text: String, base: Int) -> Int?
parse_float: fn(text: String) -> Float?
is_digit: fn(text: String) -> Bool
is_alnum: fn(text: String) -> Bool
join: fn(parts: [String], sep: String) -> String
splitlines: fn(text: String, keepends: Bool) -> [String]
lstrip: fn(text: String) -> String
rstrip: fn(text: String) -> String
strip: fn(text: String) -> String
ljust: fn(text: String, width: Int, fill: String) -> String
rjust: fn(text: String, width: Int, fill: String) -> String
center: fn(text: String, width: Int, fill: String) -> String
zfill: fn(text: String, width: Int) -> String
capitalize: fn(text: String) -> String
title: fn(text: String) -> String
capwords: fn(text: String) -> String
swapcase: fn(text: String) -> String
is_space: fn(text: String) -> Bool
is_blank: fn(text: String) -> Bool
is_graphic: fn(text: String) -> Bool
is_punctuation: fn(text: String) -> Bool
is_hex_digit: fn(text: String) -> Bool
is_lower: fn(text: String) -> Bool
is_upper: fn(text: String) -> Bool
is_title: fn(text: String) -> Bool
is_ascii: fn(text: String) -> Bool
is_identifier: fn(text: String) -> Bool
startswith: fn(text: String, prefix: String) -> Bool
endswith: fn(text: String, suffix: String) -> Bool
removeprefix: fn(text: String, prefix: String) -> String
removesuffix: fn(text: String, suffix: String) -> String
rindex: fn(text: String, needle: String) -> Int?
encode: fn(text: String) -> [U8]
isalpha: fn(text: String) -> Bool
isdecimal: fn(text: String) -> Bool
isnumeric: fn(text: String) -> Bool
isalnum: fn(text: String) -> Bool
isascii: fn(text: String) -> Bool
isdigit: fn(text: String) -> Bool
isidentifier: fn(text: String) -> Bool
islower: fn(text: String) -> Bool
isspace: fn(text: String) -> Bool
istitle: fn(text: String) -> Bool
isupper: fn(text: String) -> Bool
isprintable: fn(text: String) -> Bool
expandtabs: fn(text: String, tabsize: Int) -> String
find_from: fn(text: String, needle: String, start: Int) -> Int?
rfind_from: fn(text: String, needle: String, end: Int) -> Int?
index: fn(text: String, needle: String) -> Int?
contains: fn(text: String, needle: String) -> Bool
parse_bool: fn(text: String) -> Bool?
parse_kv: fn(text: String, sep: String) -> {key: String, ok: Bool, value: String}
split_ws: fn(text: String) -> [String]
unescape_c: fn(text: String) -> String
escape_c: fn(text: String) -> String
```

### `core.text.diff`

```text
lines: fn(old: String, new: String, max_cost: Int?{None}) -> LineDiff
unified: fn(diff: LineDiff, old_name: String{"old"}, new_name: String{"new"}, context: Int{3}) -> String
apply: fn(old: String, patch: String) -> String PatchError!
distance_at_most: fn(a: String, b: String, limit: Int) -> Int?
```

Lines compare byte for byte, each with its own ending, so a CRLF that becomes
LF is a change and so is a last newline that goes. In each changed place the
deleted lines come before the inserted ones. `apply(old, unified(lines(old,
new)))` is `new` for every pair of texts.

### `core.text.names`

Splits identifiers into lowercase words and formats Jet type names using the
rules owned by `core.text.naming`.

```text
split_words: fn(name: String) -[]> [String]
foreign_words: fn(name: String, after_digit: Bool{false}) -[]> [String]
type_name: fn(name: String) -[]> String
```

### `core.text.naming`

The toolchain's own: outside packages reach only `core.text.names`,
and a program changes an outside name with `#Rename`.

```text
words: fn(name: String) -[]> [String]
foreign_words: fn(name: String, after_digit: Bool{false}) -[]> [String]
split_words: fn(name: String) -[]> [String]
capitalized: fn(word: String) -[]> String
snake: fn(name: String) -[]> String
screaming: fn(name: String) -[]> String
kebab: fn(name: String) -[]> String
camel: fn(name: String) -[]> String
pascal: fn(name: String) -[]> String
title: fn(name: String) -[]> String
style_named: fn(word: String) -[]> NamingCase?
data_key: fn(name: String, style: NamingCase?) -[]> String
outside_name: fn(name: String, place: NamePlace) -[]> String
acronym_word: fn(word: String) -[]> String
type_name: fn(name: String) -[]> String
```

### `core.text.template`

```text
parse_html: fn(source: String, limits: TemplateLimits{TemplateLimits{}}) -> Template TemplateError!
parse_text: fn(source: String, limits: TemplateLimits{TemplateLimits{}}) -> Template TemplateError!
```

### `core.time`

```text
utcoffset: fn(time_zone: Zone) -> Int
gmtime: fn(seconds: Int) -> DateTime
ctime: fn(seconds: Int) -> String
asctime: fn(dt: DateTime) -> String
start: fn() -[Time]> Stopwatch
sleep: fn(duration: Duration) -[Time.Wait]>
unix_ns: fn() -[Time]> Int
is_leap_year: fn(year: Int) -> Bool
days_in_month: fn(year: Int, month: Int) -> Int
weekday: fn(date: LocalDate) -> Int
isoformat_date: fn(date: LocalDate) -> String
isoformat_time: fn(t: LocalTime) -> String
isoformat: fn(dt: DateTime) -> String
strftime: fn(format: String, dt: DateTime) -> String
unix_seconds: fn(dt: DateTime) -> Int
unix_ms: fn(dt: DateTime) -> Int
add_days: fn(date: LocalDate, days: Int) -> LocalDate
add_duration: fn(dt: DateTime, duration: Duration) -> DateTime
since: fn(later: DateTime, earlier: DateTime) -> Duration
duration_seconds: fn(seconds: Int) -> Duration
duration_ms: fn(ms: Int) -> Duration
duration_ns: fn(ns: Int) -> Duration
duration_as_seconds: fn(d: Duration) -> Int
elapsed: fn(watch: Stopwatch) -[Time]> Duration
compare_date: fn(a: LocalDate, b: LocalDate) -> Int
date_equals: fn(a: LocalDate, b: LocalDate) -> Bool
combine: fn(date: LocalDate, t: LocalTime) -> DateTime
date_of: fn(dt: DateTime) -> LocalDate
time_of: fn(dt: DateTime) -> LocalTime
replace_date: fn(dt: DateTime, date: LocalDate) -> DateTime
replace_time: fn(dt: DateTime, t: LocalTime) -> DateTime
isoweekday: fn(date: LocalDate) -> Int
weekday_sun0: fn(date: LocalDate) -> Int
duration_minutes: fn(minutes: Int) -> Duration
duration_hours: fn(hours: Int) -> Duration
duration_days: fn(days: Int) -> Duration
duration_as_ms: fn(d: Duration) -> Int
duration_as_minutes: fn(d: Duration) -> Int
duration_as_hours: fn(d: Duration) -> Int
add_seconds: fn(dt: DateTime, seconds: Int) -> DateTime
add_minutes: fn(dt: DateTime, minutes: Int) -> DateTime
add_hours: fn(dt: DateTime, hours: Int) -> DateTime
start_of_day: fn(date: LocalDate) -> DateTime
end_of_day: fn(date: LocalDate) -> DateTime
date_before: fn(a: LocalDate, b: LocalDate) -> Bool
date_after: fn(a: LocalDate, b: LocalDate) -> Bool
between: fn(dt: DateTime, range_start: DateTime, end: DateTime) -> Bool
duration_zero: fn() -> Duration
duration_is_zero: fn(d: Duration) -> Bool
duration_abs: fn(d: Duration) -> Duration
duration_add: fn(a: Duration, b: Duration) -> Duration
duration_sub: fn(a: Duration, b: Duration) -> Duration
min_date: fn(a: LocalDate, b: LocalDate) -> LocalDate
max_date: fn(a: LocalDate, b: LocalDate) -> LocalDate
days_between: fn(a: LocalDate, b: LocalDate) -> Int
fromhours: fn(hours: Int) -> Duration
before: fn(a: LocalDate, b: LocalDate) -> Bool
after: fn(a: LocalDate, b: LocalDate) -> Bool
dayofweek: fn(date: LocalDate) -> Int
todate: fn(dt: DateTime) -> LocalDate
totime: fn(dt: DateTime) -> LocalTime
new: fn(year: Int, month: Int, day: Int) -> LocalDate
local_time: fn(hour: Int, minute: Int, second: Int) -> LocalTime
time: fn(hour: Int, minute: Int, second: Int) -> LocalTime
period: fn(*, years: Int{0}, months: Int{0}, days: Int{0}) -> Period
datetime: fn(year: Int, month: Int, day: Int, hour: Int, minute: Int, second: Int) -> DateTime
from_timestamp: fn(seconds: Int) -> DateTime
from_unix_seconds: fn(seconds: Int) -> DateTime
from_unix_ms: fn(value: Int) -> DateTime
from_unix_microseconds: fn(value: Int) -> DateTime
from_unix_nanoseconds: fn(value: Int) -> DateTime
parse: fn(value: String) -> LocalDate TimeError!
from_iso_week: fn(year: Int, week: Int, iso_weekday: Int) -> LocalDate TimeError!
parse_iso_week_date: fn(value: String) -> LocalDate TimeError!
parse_time: fn(value: String) -> LocalTime TimeError!
parse_rfc3339: fn(value: String) -> DateTime TimeError!
utc: fn() -> Zone
zone: fn(name: String) -[Env, FS.Read]> Zone TimeError!
host_zone: fn() -[Env, FS.Read]> Zone
zoned: fn(value: DateTime, time_zone: Zone) -> ZonedDateTime
zoned_local: fn(date: LocalDate, t: LocalTime, time_zone: Zone, disambiguation: String{"compatible"}) -> ZonedDateTime TimeError!
parse_zoned: fn(value: String) -[Env, FS.Read]> ZonedDateTime TimeError!
now_utc: fn() -[Time]> DateTime
now: fn() -[Time]> DateTime
today: fn() -[Time]> LocalDate
instant: fn() -[Time]> Instant
sleep_until: fn(deadline: Instant) -[Time]>
```

### `core.time.calendar`

```text
isleap: fn(year: Int) -> Bool
leapdays: fn(y1: Int, y2: Int) -> Int
weekday: fn(year: Int, month: Int, day: Int) -> Int
monthrange: fn(year: Int, month: Int) -> {days: Int, weekday: Int}
monthcalendar: fn(year: Int, month: Int) -> [[Int]]
monthcalendar_start: fn(year: Int, month: Int, firstweekday: Int) -> [[Int]]
yearcalendar: fn(year: Int) -> [[[Int]]]
day_name: fn(weekday day: Int) -> String
day_abbr: fn(weekday day: Int) -> String
month_name: fn(month: Int) -> String
month_abbr: fn(month: Int) -> String
weekheader: fn(width: Int, firstweekday: Int) -> [String]
formatmonth: fn(year: Int, month: Int, width: Int) -> String
formatyear: fn(year: Int) -> String
timegm: fn(year: Int, month: Int, day: Int, hour: Int, minute: Int, second: Int) -> Int
```

### `core.time.expiring`

```text
expired: fn(expires_at_ms: Int, now_ms: Int) -> Bool
remaining_ms: fn(expires_at_ms: Int, now_ms: Int) -> Int
```

### `core.ui`

```text
point: fn(x: Float, y: Float) -> Point
size: fn(width: Float, height: Float) -> Size
rect: fn(x: Float, y: Float, width: Float, height: Float) -> Rect
constraint: fn(min_width: Float, min_height: Float, max_width: Float, max_height: Float) -> SizeConstraint
node: fn(label: String, width: Float, height: Float) -> UINode
box: fn(children: [UINode]) -> UINode
text: fn(value: String) -> UINode
button: fn(display: String) -> UINode
text_input: fn(state: String, ime: UIIMEMode) -> UINode
desktop: fn() -> UIPreviewViewport
phone: fn() -> UIPreviewViewport
tablet: fn() -> UIPreviewViewport
preview: fn(name: String, body: ^^fn() -> UINode, *, viewport: UIPreviewViewport?{None}, at: SourceLocation{#caller}) -> UIPreview
playground: fn(name: String, body: ^^fn() -> UINode, *, viewport: UIPreviewViewport?{None}, at: SourceLocation{#caller}) -> UIPreview
previews: fn(entries: ...UIPreview) -> UIPreviewRegistry UIPreviewError!
key_event: fn(code: String) -> InputEvent
resize_event: fn(width: Float, height: Float) -> InputEvent
tui_backend: fn() -[Browser, Env]> TUIBackend
null_backend: fn() -[Browser]> NullBackend
aria_role_button: fn() -> UIAriaRole
aria_role_container: fn() -> UIAriaRole
aria_role_label: fn() -> UIAriaRole
aria_role_text_input: fn() -> UIAriaRole
node_accessibility: fn(n: UINode, metadata: UIAccessibility) -> UINode
node_color: fn(label: String, width: Float, height: Float, color: Color) -> UINode
node_role: fn(label: String, width: Float, height: Float, role: UIAriaRole) -> UINode
mount: fn<B: UIBackend>(backend: B, tree: UINode, bounds: SizeConstraint?{None})
node_shortcut: fn(n: UINode, shortcut: UIShortcut) -> UINode
load_texture_atlas: fn(path: String) -[FS]> TextureAtlas
measure_text: fn(content: String, font_size: Int) -> Int
check_collision_recs: fn(rec1: Rect, rec2: Rect) -> Bool
check_collision_circles: fn(center1: Point, radius1: Float, center2: Point, radius2: Float) -> Bool
check_collision_circle_rec: fn(center: Point, radius: Float, rec: Rect) -> Bool
check_collision_circle_line: fn(center: Point, radius: Float, p1: Point, p2: Point) -> Bool
check_collision_point_rec: fn(test_point: Point, rec: Rect) -> Bool
check_collision_point_circle: fn(test_point: Point, center: Point, radius: Float) -> Bool
check_collision_point_triangle: fn(test_point: Point, p1: Point, p2: Point, p3: Point) -> Bool
check_collision_point_line: fn(test_point: Point, p1: Point, p2: Point, threshold: Int) -> Bool
check_collision_point_poly: fn(test_point: Point, points: [Point]) -> Bool
check_collision_lines: fn(start1: Point, end1: Point, start2: Point, end2: Point) -> Point?
get_collision_rec: fn(rec1: Rect, rec2: Rect) -> Rect
gen_image_color: fn(width: Int, height: Int, color: Color) -> Image
gen_image_checked: fn(width: Int, height: Int, checks_x: Int, checks_y: Int, first: Color, second: Color) -> Image
get_image_color: fn(image: Image, x: Int, y: Int) -> Color
image_clear_background: fn(image: ^Image, color: Color)
image_draw_pixel: fn(image: ^Image, x: Int, y: Int, color: Color)
image_draw_rectangle: fn(image: ^Image, x: Int, y: Int, width: Int, height: Int, color: Color)
image_draw_rectangle_rec: fn(image: ^Image, rec: Rect, color: Color)
image_crop: fn(image: ^Image, crop: Rect)
image_resize_nn: fn(image: ^Image, new_width: Int, new_height: Int)
image_flip_vertical: fn(image: ^Image)
image_flip_horizontal: fn(image: ^Image)
image_rotate_cw: fn(image: ^Image)
image_rotate_ccw: fn(image: ^Image)
image_color_tint: fn(image: ^Image, color: Color)
image_color_invert: fn(image: ^Image)
image_color_brightness: fn(image: ^Image, brightness: Int)
image_color_replace: fn(image: ^Image, color: Color, replace: Color)
open: fn(*, width: Int, height: Int, title: String) -[Env, Net, Time]> Window UIError!
headless: fn(*, width: Int, height: Int, script: [[UIEvent]]) -> Window UIError!
local: fn<T>(initial: T) -> Local<T>
saved: fn<T: [Encode, Decode]>(initial: T, key: String?{None}) -> Local<T>
saved_scope_begin: fn(scope: String)
saved_scope_end: fn()
saved_version: fn() -> Int
saved_clear: fn()
```

### `core.ui.host`

```text
capabilities: fn() -> UICapabilityFacts
provider_capability: fn(code: Int) -> Bool
open_file: fn(request: UIFileDialogRequest) -[FS]> UIFileDialogSelection UIHostError!
save_file: fn(request: UIFileDialogRequest) -[FS]> UIFileDialogSelection UIHostError!
open_request: fn(grant: UIFSGrant) -> UIFileDialogRequest
save_request: fn(grant: UIFSGrant) -> UIFileDialogRequest
provider_record_fields: fn(record: String) -> [String]?
file_filter: fn(label: String, extensions: [String], mime_types: [String]) -> UIFileFilter UIHostError!
file_filter_text: fn() -> UIFileFilter
fs_grant: fn(path: String, rights: UIFSRights) -> UIFSGrant UIHostError!
fs_rights_read: fn() -> UIFSRights
fs_rights_write: fn() -> UIFSRights
fs_rights_read_write: fn() -> UIFSRights
shortcut: fn(key: String, modifiers: UIShortcutModifiers) -[IO]> UIShortcut UIHostError!
accessibility: fn(name: String, description: String) -[IO]> UIAccessibility UIHostError!
```

### `core.ui.host.clipboard`

```text
read_text: fn() -[IO]> UIClipboardText UIHostError!
write_text: fn(text: String) -[IO]> UIClipboardWrite UIHostError!
clear: fn() -[IO]> UIClipboardWrite UIHostError!
is_empty: fn() -[IO]> Bool UIHostError!
```

### `core.ui.font`

```text
face: fn(bytes: [U8]) -> Face FontError!
regular: fn() -> Face
bold: fn() -> Face
license: fn() -> String
cache: fn() -> GlyphCache
cache_within: fn(budget: Int) -> GlyphCache
blend: fn(pixels: ^[U8], width: Int, height: Int, stride_bytes: Int, mask: GlyphMask, x: Int, y: Int, argb: Int, clip: UIRect)
draw_text: fn(pixels: ^[U8], width: Int, height: Int, stride_bytes: Int, glyph_cache: ^GlyphCache, font_face: Face, text: String, size_px: Float, x: Int, baseline_y: Int, argb: Int, clip: UIRect) -> Int
```

### `core.ui.host.ime`

```text
poll: fn() -[IO]> UIIMEEvent? UIHostError!
```

### `core.ui.host.drag_drop`

```text
poll: fn() -[IO]> UIDragEvent? UIHostError!
```

### `core.ui.host.shortcuts`

```text
binding: fn(shortcut: UIShortcut, action: String) -> UIShortcutBinding UIHostError!
register: fn(new_binding: UIShortcutBinding) -[IO, State]> UIShortcutBinding UIHostError!
dispatch: fn(shortcut: UIShortcut) -[IO, State.Read]> UIShortcutDispatch UIHostError!
poll: fn() -[IO, State.Read]> UIShortcutDispatch? UIHostError!
```

### `core.ui.host.accessibility`

```text
attach: fn(node: UINode, metadata: UIAccessibility) -[IO, Browser]> UINode UIHostError!
project: fn(node: UINode, node_id: UINodeID) -[IO]> UIAccessibilityProjection? UIHostError!
```

### `core.ui.xkb`

```text
keymap: fn(bytes: [U8]) -> Keymap UIError!
```

### `core.undo`

Undo and redo for a document's values. `History<T>` takes any `T: Patched`,
which every `#Patchable` struct is; a copy of it is another handle to the same
document. Import it with `use core.undo.[History]`. The marker
`#UndoGroup(label)` is written bare
(see [`UndoGroups.jet`](../../../Examples/Types/UndoGroups.jet)).

- `History<T>.new(limit: Int) -> History<T>`
- `history.add(value: ^^T) -> ID<T>?`
- `history.edit(id: ID<T>, patch: ^^T.Patch) -> Bool`
- `history.remove(id: ID<T>) -> Bool`
- `history.get(id: ID<T>) -> T?`
- `history.has(id: ID<T>) -> Bool`
- `history.undo() -> Bool`
- `history.redo() -> Bool`
- `history.undo_label() -> String?`
- `history.redo_label() -> String?`

What they answer when nothing changes:

- `add` is `None`, and `edit` and `remove` are `false`, while a group that is
  not around the call holds the history. `edit` is also `false` for a value
  that is gone and for a patch that breaks the type's rules.
- `undo` and `redo` are `false` when there is no step, inside a group, and
  while a group holds the history.
- An edit costs the fields it changes. A step is kept as the patch that undoes
  it, never as a copy of the document.

### `core.units`

```text
from: fn(magnitude: Float, unit: Float) -> Measurement<Float>
si: fn(magnitude: Float) -> Measurement<Float>
scale: fn(m: Measurement<Float>, factor: Float) -> Measurement<Float>
add: fn(a: Measurement<Float>, b: Measurement<Float>) -> Measurement<Float>
sub: fn(a: Measurement<Float>, b: Measurement<Float>) -> Measurement<Float>
mul: fn(a: Measurement<Float>, n: Float) -> Measurement<Float>
div: fn(a: Measurement<Float>, n: Float) -> Measurement<Float>
convert: fn(m: Measurement<Float>, new_unit: Float) -> Measurement<Float>
to_si: fn(m: Measurement<Float>) -> Float
abs: fn(m: Measurement<Float>) -> Measurement<Float>
show: fn(m: Measurement<Float>) -> String
meters: fn(n: Float) -> Measurement<Float>
kilometers: fn(n: Float) -> Measurement<Float>
grams: fn(n: Float) -> Measurement<Float>
kilograms: fn(n: Float) -> Measurement<Float>
seconds: fn(n: Float) -> Measurement<Float>
milliseconds: fn(n: Float) -> Measurement<Float>
bytes_of: fn(n: Float) -> Measurement<Float>
kibibytes: fn(n: Float) -> Measurement<Float>
equals: fn(a: Measurement<Float>, b: Measurement<Float>) -> Bool
ratio: fn(a: Measurement<Float>, b: Measurement<Float>) -> Float
is_zero: fn(m: Measurement<Float>) -> Bool
```

### `core.watcher`

```text
files: fn(path: String) -[FS]> WatchHandle IOError!
process_pid: fn(pid: Int) -> WatchHandle
port: fn(host: String, port_number: Int) -[Net]> WatchHandle
set: fn() -> WatchSet
add: fn(watch_set: WatchSet, handle: WatchHandle) -[IO]> WatchSet
contains: fn(watch_set: WatchSet, target_path: String) -> Bool
len: fn(watch_set: WatchSet) -> Int
kind: fn(handle: WatchHandle) -> String
target: fn(handle: WatchHandle) -> String
recursive: fn(path: String) -[FS]> WatchHandle IOError!
poll: fn(handle: WatchHandle) -[IO, State]> [WatchEvent]
events: fn(handle: WatchHandle) -[IO, State]> [WatchEvent]
cancel: fn(handle: WatchHandle) -[IO]>
is_active: fn(handle: WatchHandle) -> Bool
summary: fn(handle: WatchHandle) -> String
drain: fn(watch_set: WatchSet) -[IO, State]> [WatchEvent]
```

### `core.web`

```text
page: fn(title: String, body: String) -> WebPage
app: fn() -> App
under: fn(prefix: String, handler: ^^fn(HTTPRequest) -> HookDecision<HTTPRequest, HTTPResponse>) -[]> (fn(HTTPRequest) -> HookDecision<HTTPRequest, HTTPResponse>)
serve: fn<Settings: Decode>(*, prefix: String, build: fn(Settings) -> App Err!, port: Int?{None}, at: SourceLocation{#caller}) -[Env, IO, Net, FS, Exec, Time, Rand, State]>
bind: fn<Settings: Decode>(address: String, *, prefix: String, build: fn(Settings) -> App Err!, tls: HTTPServerTLS?{None}, deadline: Duration?{None}, at: SourceLocation{#caller}) -[Env, IO, Net, FS, Exec, Time, Rand, State]> HTTPServer HTTPError!
image: fn(src: String, *, alt: String) -> String
openapi: fn(source: App | HTTPRouter) -> String OpenAPIError!
form: fn<Model, Action>(_model: Model, action: Action) -> WebFormTyped<Model>
```

### `core.browser`

```text
config: fn() -> BrowserTestConfig BrowserError!
config_from_env: fn() -[Env, FS]> BrowserTestConfig BrowserError!
make_profile: fn(name: String) -> BrowserProfile BrowserError!
profile: fn(name: String) -> BrowserProfile BrowserError!
timeout: fn(ms: Int) -> BrowserTimeout BrowserError!
locked: fn(engine: String) -[FS, IO]> BrowserLocked BrowserError!
launch: fn(engine: String) -[Exec, FS, IO, Net, Time, Time.Wait, Rand, Env.Read, State]> Browser BrowserError!
connect: fn(endpoint: String) -[Net, Time, Rand, State.Replace]> Browser BrowserError!
connect_profile: fn(endpoint: String, p: BrowserProfile, t: BrowserTimeout) -[Net, Time, Rand, State.Replace]> Browser BrowserError!
connect_browser_profile: fn(p: BrowserProfile, t: BrowserTimeout) -[Net, Time, Rand, State.Replace]> Browser BrowserError!
fact_hash: fn(value: String) -> String
selected: fn(test_config: BrowserTestConfig, name: String) -> Bool
begin_named: fn(test_config: BrowserTestConfig, test: String, engine: String, attempt: Int, source_path: String, line: Int, column: Int) -[Env, Exec, FS, IO, Net, Time, Time.Wait, Rand, State]> BrowserTestFixture BrowserError!
fixture_context: fn(fixture: BrowserTestFixture) -> BrowserContext
fixture_page: fn(fixture: BrowserTestFixture) -> BrowserPage
run_case: fn(test_config: BrowserTestConfig, test: String, body: fn(BrowserPage) -[Env, Exec, FS, IO, Net, Time, Time.Wait]> BrowserError!, at: SourceLocation{#caller}) -[Env, Exec, FS, IO, Net, Time, Time.Wait, Rand, State]> BrowserTestCase
fixture_source: fn(name: String, body: String) -> String BrowserError!
generate_source: fn(name: String, body: String, base_url: String) -> String BrowserError!
report_new: fn(test_config: BrowserTestConfig) -> BrowserTestReport
report_add_case: fn(report: BrowserTestReport, case: BrowserTestCase) -> BrowserTestReport
report_exit_code: fn(report: BrowserTestReport) -> Int
report_failures: fn(report: BrowserTestReport) -> [String]
report_json: fn(report: BrowserTestReport) -> String
report_text: fn(report: BrowserTestReport) -> String
report_html: fn(report: BrowserTestReport) -> String
write_report: fn(report: BrowserTestReport, path: String) -[FS]> BrowserError!
server_start: fn(test_config: BrowserTestConfig) -[Exec, Net, Time, Time.Wait, State.Replace]> BrowserTestServer BrowserError!
watch_changed: fn(path: String, last_modified_ms: Int) -[FS, Net]> Bool BrowserError!
server_stop: fn(server: BrowserTestServer) -[Exec, Time.Wait, State.Replace]>
server_url: fn(server: BrowserTestServer) -> String
server_logs: fn(server: BrowserTestServer) -> String
```

### `core.browser.host`

```text
on: fn(path: String, title: String, handler: ^^fn(WebEvent)) -[Browser]>
value: fn(key: String) -[Browser]> String
```

### `core.browser.storage`

```text
local: fn() -> WebStorage
session: fn() -> WebStorage
kind_local: fn() -> String
kind_session: fn() -> String
```

### `core.browser.storage.local`

```text
get: fn(key: String) -[Browser]> String?
set: fn(key: String, value: String) -[Browser, State.Replace]>
remove: fn(key: String) -[Browser, State.Replace]>
clear: fn() -[Browser, State.Replace]>
get_or: fn(key: String, fallback: String) -> String
has: fn(key: String) -> Bool
```

### `core.browser.storage.session`

```text
get: fn(key: String) -[Browser]> String?
set: fn(key: String, value: String) -[Browser, State.Replace]>
remove: fn(key: String) -[Browser, State.Replace]>
clear: fn() -[Browser, State.Replace]>
get_or: fn(key: String, fallback: String) -> String
has: fn(key: String) -> Bool
```

### `core.web.devserver`

```text
app: fn() -> DevServer
for_app: fn(name: String) -> DevServer
url: fn(host: String, port: Int) -> String
is_local: fn(host: String) -> Bool
```

### `core.web.forms`

```text
new: fn(action: String) -> WebForm
field: fn(form: WebForm, name: String, kind: String, required: Bool) -> WebForm WebFormError!
set: fn(form: ^WebForm, name: String, value: String) WebFormError!
blur: fn(form: ^WebForm, name: String) WebFormError!
validate: fn(form: ^WebForm) WebFormError!
validate_async: fn(form: WebForm) -> WebForm
submit: fn(form: ^WebForm) -> String WebFormError!
no_script: fn(form: WebForm) -> String WebFormError!
html: fn(form: WebForm) -> String
show: fn(form: WebForm) -> String
input: fn(name: String, fields: [WebFormFieldSpec]) -> WebFormInput WebFormError!
input_rename: fn(form_input: WebFormInput, old_name: String, new_name: String) -> WebFormInput WebFormError!
input_exclude: fn(form_input: WebFormInput, name: String) -> WebFormInput WebFormError!
input_group: fn(form_input: WebFormInput, prefix: String, suffix: String) -> WebFormInput WebFormError!
input_replace: fn(form_input: WebFormInput, name: String, replacement: WebFormFieldSpec) -> WebFormInput WebFormError!
typed: fn<Model>(form_input: WebFormInput, action: String) -> WebFormTyped<Model> WebFormError!
typed_set: fn<Model, T>(form: ^WebFormTyped<Model>, key_path: KeyPath<Model, T>, value: String) WebFormError!
typed_set_async_validator: fn<Model, T, E>(form: ^WebFormTyped<Model>, key_path: KeyPath<Model, T>, timing: WebFormValidationTiming, delay_ms: Int, validator: fn(String) E!) (E | WebFormError)!
typed_set_action: fn<Model, E>(form: WebFormTyped<Model>, handler: fn(WebFormDecodedInput) -> String E!) E!
action_error: fn<Model>() -> WebFormActionError<Model>
action_form_error: fn<Model>(error: WebFormActionError<Model>, message: String) -> WebFormActionError<Model>
action_checked: fn<Model: Validate>(value: Model) -> Model WebFormActionError<Model>!
action_validation: fn<Model>(failed: ValidationError<Model>) -> WebFormActionError<Model>
typed_blur: fn<Model, T>(form: ^WebFormTyped<Model>, key_path: KeyPath<Model, T>) WebFormError!
typed_validate: fn<Model>(form: ^WebFormTyped<Model>) WebFormError!
typed_validate_async: fn<Model>(form: WebFormTyped<Model>) -> WebFormValidation<Model>
typed_validate_field: fn<Model, T, E>(form: WebFormTyped<Model>, key_path: KeyPath<Model, T>, timing: WebFormValidationTiming, validator: fn(String) E!) -> WebFormValidationChain<Model> (E | WebFormError)!
typed_validation_render: fn<Model>(chain: WebFormValidationChain<Model>) -> String
typed_submit: fn<Model>(form: ^WebFormTyped<Model>) -> String WebFormError!
typed_no_script: fn<Model>(form: WebFormTyped<Model>) -> String WebFormError!
typed_submit_async: fn<Model>(form: WebFormTyped<Model>) -> WebFormTypedSubmission<Model>
typed_post: fn<Model>(form: WebFormTyped<Model>, body: String) -> String WebFormError!
typed_decode_post: fn<Model>(form: WebFormTyped<Model>, body: String) -> WebFormDecodedInput WebFormError!
typed_html: fn<Model>(form: WebFormTyped<Model>) -> String
typed_show: fn<Model>(form: WebFormTyped<Model>) -> String
typed_state: fn<Model>(form: WebFormTyped<Model>) -> String
typed_lifecycle: fn<Model>(form: WebFormTyped<Model>) -> WebFormLifecycle
typed_errors: fn<Model>(form: WebFormTyped<Model>) -> WebFormErrorState
typed_focus: fn<Model, T>(form: ^WebFormTyped<Model>, key_path: KeyPath<Model, T>) WebFormError!
typed_cancel: fn<Model>(form: ^WebFormTyped<Model>)
typed_select_field: fn<Model, T>(form: WebFormTyped<Model>, key_path: KeyPath<Model, T>) -> WebFormFieldState WebFormError!
typed_validation_wait: fn<Model>(validation: ^WebFormValidation<Model>) WebFormError!
typed_validation_cancel: fn<Model>(validation: ^WebFormValidation<Model>)
typed_submission_wait: fn<Model>(submission: ^WebFormTypedSubmission<Model>) -> String WebFormError!
typed_submission_cancel: fn<Model>(submission: ^WebFormTypedSubmission<Model>)
form_field_kind_for_type: fn(type_name: String) -> {value_type: WebFormValueType, control: WebFormControl}?
form_schema_from_type_info: fn(info: TypeInfo) -> WebFormModelSchema
form_validate_model_schema: fn(schema: WebFormModelSchema, require_form_marker: Bool) -> [WebFormDescriptorError]
form_input_from_schema: fn(schema: WebFormModelSchema) -> WebFormInput WebFormError!
form_input_from_type_info: fn(info: TypeInfo) -> WebFormInput WebFormError!
form_typed_from_schema: fn<Model>(schema: WebFormModelSchema, action: String) -> WebFormTyped<Model> WebFormError!
form_validate_submission: fn<Model>(form_input: WebFormInput, submitted: [String:String]) -> ValidationError<Model>
form_render_schema: fn<Model>(schema: WebFormModelSchema, action: String, values: [String:String], validation: ValidationError<Model>?) -> String WebFormError!
```

### `core.web.query`

```text
new: fn(key: String, initial: WebQuerySeed) -> WebQuery
load: fn<E>(key: String, data: String, url: String, loader: fn() -> String E!) -> WebQuery E!
get: fn(q: WebQuery) -> String
show: fn(q: WebQuery) -> String
state: fn(q: WebQuery) -> WebQueryState
state_signal: fn(q: WebQuery) -> String
mutation_state: fn(q: WebQuery) -> WebMutationState
mutation_signal: fn(q: WebQuery) -> String
watch: fn(key: String) -> WebQuery
mark_stale: fn(q: ^WebQuery) -> Int
refresh: fn(q: ^WebQuery) WebQueryError!
cancel: fn(q: ^WebQuery) -> Bool
queue: fn(q: ^WebQuery, data: String) -> Int WebQueryError!
retry: fn<E>(q: ^WebQuery, replay: fn(String) E!) -> Int (E | WebQueryError)!
mutate: fn<E>(q: ^WebQuery, key: String, expected: String?, mutation: fn(String) -> String E!, *, invalidations: [String]{[]}) -> WebMutationState E!
set_online: fn(q: ^WebQuery, online: Bool)
set_mode: fn(q: ^WebQuery, mode: WebQueryNetworkMode)
facts: fn(q: WebQuery) -> String
```

### `core.web.router`

```text
new: fn() -> WebRouter
route: fn<E>(router: WebRouter, pattern: String, fields: [WebRouterField], search: [WebRouterField], handler: fn(WebNavigation) -> String E!, *, codec: WebRouterSearchCodec{.Query}) -> WebRouter (E | WebRouterError)!
not_found: fn<E>(router: WebRouter, handler: fn(String) -> String E!) -> WebRouter (E | WebRouterError)!
navigate: fn(router: WebRouter, path: String) -> WebNavigation WebRouterError!
preload: fn(router: ^WebRouter, path: String) -> WebNavigation WebRouterError!
abort: fn(router: ^WebRouter) -> Bool
stale: fn(router: WebRouter, path: String) -> Int
expire: fn(router: ^WebRouter, path: String) -> Int
collect: fn(router: ^WebRouter, path: String) -> Int
current: fn(router: WebRouter) -> WebNavigationState
link: fn(router: WebRouter, name: String, params: [String:String], search: [String:String]) -> String WebRouterError!
cache_show: fn(router: WebRouter) -> String
cache_state: fn(router: WebRouter, path: String) -> WebRouterCacheStatus
```

### `core.web.store`

```text
new: fn<T>(name: String, initial: T) -> WebStore<T>
with_history: fn<T>(name: String, initial: T, limit: Int) -> WebStore<T>
value: fn<T>(store: WebStore<T>) -> T
get: fn<T>(store: WebStore<T>) -> T
signal: fn<T>(store: WebStore<T>) -> Signal<T>
state_signal: fn<T>(store: WebStore<T>) -> Signal<T>
transaction: fn<T, E>(store: ^WebStore<T>, label: String, values: [String], apply: fn(^T) E!) -> WebStoreTransaction<T> E!
update: fn<T, E>(store: ^WebStore<T>, label: String, values: [String], apply: fn(^T) E!) -> WebStoreTransaction<T> E!
batch: fn<T, E>(store: ^WebStore<T>, label: String, values: [String], apply: fn(^T) E!) -> WebStoreTransaction<T> E!
set: fn<T>(store: ^WebStore<T>, next: T) -> WebStoreTransaction<T>
set_state: fn<T>(store: ^WebStore<T>, next: T) -> WebStoreTransaction<T>
optimistic: fn<T, E>(store: ^WebStore<T>, label: String, values: [String], apply: fn(^T) E!) -> WebStorePatch<T> E!
patch: fn<T, E>(store: ^WebStore<T>, label: String, values: [String], apply: fn(^T) E!) -> WebStorePatch<T> E!
patch_generation: fn<T>(pending: WebStorePatch<T>) -> Int
patch_active: fn<T>(pending: WebStorePatch<T>) -> Bool
patch_transaction: fn<T>(pending: WebStorePatch<T>) -> WebStoreTransaction<T>
patch_commit: fn<T>(pending: ^WebStorePatch<T>) -> WebStoreTransaction<T>
patch_rollback: fn<T>(pending: ^WebStorePatch<T>) -> WebStore<T>?
back: fn<T>(store: ^WebStore<T>) -> WebStore<T>?
forward: fn<T>(store: ^WebStore<T>) -> WebStore<T>?
restore: fn<T>(store: ^WebStore<T>) -> WebStore<T>?
jump: fn<T>(store: ^WebStore<T>, index: Int) -> WebStore<T>?
scrub: fn<T>(store: ^WebStore<T>, index: Int) -> WebStore<T>?
history: fn<T>(store: WebStore<T>) -> [WebStoreTransaction<T>]
history_at: fn<T>(store: WebStore<T>, index: Int) -> WebStoreTransaction<T>?
events: fn<T>(store: WebStore<T>) -> [WebStoreEvent]
events_since: fn<T>(store: WebStore<T>, since: Int) -> [WebStoreEvent]
clear_history: fn<T>(store: ^WebStore<T>)
set_history_limit: fn<T>(store: ^WebStore<T>, limit: Int)
history_enabled: fn<T>(store: WebStore<T>) -> Bool
history_limit: fn<T>(store: WebStore<T>) -> Int
cursor: fn<T>(store: WebStore<T>) -> Int
current_generation: fn<T>(store: WebStore<T>) -> Int
listen: fn<T, E>(store: ^WebStore<T>, callback: fn(T) E!) -> WebStoreSubscription E!
subscription_unsubscribe: fn(subscription: ^WebStoreSubscription)
subscription_active: fn(subscription: WebStoreSubscription) -> Bool
listen_selector: fn<T, U, E>(store: ^WebStore<T>, project: fn(T) -> U E!, callback: fn(U) E!) -> WebStoreSubscription E!
derived: fn<T, U, E>(store: WebStore<T>, project: fn(T) -> U E!) -> Derived<U> E!
selector: fn<T, U, E>(store: WebStore<T>, project: fn(T) -> U E!) -> Derived<U> E!
inspect: fn<T>(store: WebStore<T>) -> WebStoreInspection
facts_json: fn<T>(store: WebStore<T>) -> String
event_json: fn<T>(store: WebStore<T>) -> String
```

### `core.web.table`

```text
new: fn<T>(name: String, rows: [T]) -> WebTable<T>
new_keyed: fn<T, E>(name: String, rows: [T], key_fn: fn(T) -> String E!) -> WebTable<T> E!
column: fn<T>(#ColumnOf name: String, label: String, project: ^^fn(T) -> String) -> WebTableColumn<T>
with_column: fn<T>(table: ^WebTable<T>, col: ^^WebTableColumn<T>)
with_server_page: fn<T>(table: ^WebTable<T>, fetch: ^^fn(WebTableState) -> WebTablePage<T> WebTableError!)
state: fn<T>(table: WebTable<T>) -> WebTableState
facts: fn<T>(table: WebTable<T>) -> String
keys: fn<T>(table: WebTable<T>) -> [String] WebTableError!
page_state: fn<T>(table: WebTable<T>) -> WebTablePage<T> WebTableError!
sort: fn<T, E>(rows: [T], descending: Bool, key_fn: fn(T) -> String E!) -> [T] E!
filter: fn<T, E>(rows: [T], predicate: fn(T) -> Bool E!) -> [T] E!
page: fn<T>(rows: [T], index: Int, size: Int) -> WebTablePage<T> WebTableError!
sort_by: fn<T>(table: ^WebTable<T>, name: String, direction: WebTableSortDirection)
filter_by: fn<T>(table: ^WebTable<T>, name: String, value: String)
paginate: fn<T>(table: ^WebTable<T>, index: Int, size: Int)
set_rows: fn<T>(table: ^WebTable<T>, rows: [T]) WebTableError!
set_selected: fn<T>(table: ^WebTable<T>, key: String, on: Bool) WebTableError!
toggle_selection: fn<T>(table: ^WebTable<T>, key: String) WebTableError!
focus: fn<T>(table: ^WebTable<T>, key: String) WebTableError!
clear_focus: fn<T>(table: ^WebTable<T>)
focused_key: fn<T>(table: WebTable<T>) -> String?
clear_selection: fn<T>(table: ^WebTable<T>)
selected_keys: fn<T>(table: WebTable<T>) -> [String]
selected_rows: fn<T>(table: WebTable<T>) -> [WebTableRow<T>] WebTableError!
insert_row: fn<T>(table: ^WebTable<T>, row: T) -> String WebTableError!
replace_row: fn<T>(table: ^WebTable<T>, key: String, row: T) WebTableError!
update_row: fn<T, E>(table: ^WebTable<T>, key: String, transform: fn(T) -> T E!) (E | WebTableError)!
remove_row: fn<T>(table: ^WebTable<T>, key: String) -> T WebTableError!
first_page: fn<T>(table: ^WebTable<T>)
next_page: fn<T>(table: ^WebTable<T>)
last_page: fn<T>(table: ^WebTable<T>) WebTableError!
visible_rows: fn<T>(table: WebTable<T>, plan: WebVirtualPlan) -> [WebTableRow<T>] WebTableError!
```

### `core.web.virtual`

```text
window: fn(total_count: Int, scroll_offset: Int, viewport_size: Int, estimated_item_size: Int, overscan: Int) -> WebVirtualWindow
window_measured: fn(total_count: Int, scroll_offset: Int, viewport_size: Int, fallback_item_size: Int, overscan: Int, measurements: [Int]) -> WebVirtualWindow
slice: fn<T>(rows: [T], w: WebVirtualWindow) -> [T]
indices: fn(w: WebVirtualWindow) -> [Int]
plan: fn(total_count: Int, scroll_offset: Int, viewport_width: Int, viewport_height: Int, estimated_item_size: Int, overscan: Int) -> WebVirtualPlan
plan_measured: fn(total_count: Int, scroll_offset: Int, viewport_width: Int, viewport_height: Int, fallback_item_size: Int, overscan: Int, measurements: [Int]) -> WebVirtualPlan
plan_from_sizes: fn(total_count: Int, scroll_offset: Int, viewport_width: Int, viewport_height: Int, fallback_item_size: Int, overscan: Int, sizes: [Int]) -> WebVirtualPlan
plan_slice: fn<T>(rows: [T], p: WebVirtualPlan) -> [T]
plan_indices: fn(p: WebVirtualPlan) -> [Int]
plan_viewport: fn(p: WebVirtualPlan) -> WebVirtualPlanViewport
plan_measure: fn(p: WebVirtualPlan, index: Int, size: Int) -> WebVirtualPlan
plan_viewport_state: fn(v: WebVirtualPlanViewport) -> WebVirtualPlan
plan_scroll_to: fn(v: ^WebVirtualPlanViewport, scroll_offset: Int)
plan_resize: fn(v: ^WebVirtualPlanViewport, viewport_width: Int, viewport_height: Int)
plan_viewport_measure: fn(v: ^WebVirtualPlanViewport, index: Int, size: Int)
plan_facts: fn(p: WebVirtualPlan) -> String
```

<!-- END CORE FUNCTION SIGNATURES -->
