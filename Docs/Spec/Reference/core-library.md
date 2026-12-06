# Jet Core library reference

`Core/` and `Compiler/Prelude/` are the source of truth for exact module
signatures, types, and behavior. This reference covers cross-cutting Core
contracts, generated collection/module indexes, and non-obvious invariants.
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
  coordinated through `Shared{...}` (or raw word cells inside `#Unsafe`
  runtime code). Reading changeable module state reaches `State.Read` and
  changing it `State.Replace`, so a pure `-[]>` function that does either is
  `E0740`; `#Memo` functions cannot do either (`E0938`). A browser
  refuses task groups, so on the web only the main task touches a global; a
  `#run` value's group workers, `#Task` branches and `para_*` workers read
  globals while building as they do at run time. `jet test` resets mutable
  module globals, `Shared{...}` holders and `#Memo` caches between tests, which
  run in separate processes by default and in one process under `--serial`,
  so tests never leak state across runs. See
  [`Examples/Concurrency/GlobalStateSafety.jet`](../../../Examples/Concurrency/GlobalStateSafety.jet).
- **Typed key paths (`KeyPath<T, V>`):** The prelude's `KeyPath<T, V>` is a
  compiler-checked, copyable path to a stored field or nested stored-field
  chain on struct `T` (or shared field on an enum). Leading-dot selectors
  (`.title`, `.address.city`) construct a `KeyPath<T, V>` wherever expected,
  and `KeyPath<T, V>{.address.city}` constructs one explicitly. Key paths
  support `root[path]`, `root[path] = v`, `root[path] += delta`, `.get(root)`,
  `.set(^root, v)`, `.modify(^root, f)`, `.then(next)`, `.name()`,
  `.segments()`, `Equatable`, and `Display`, and power
  `#EveryField(of: T, except: [.cache])`. See
  [`Examples/Types/KeyPaths.jet`](../../../Examples/Types/KeyPaths.jet).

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
| Adapt | lazy | an iterator that owns the adapted source | none | pulls only the items it yields or skips; drop_last reads its count ahead | none | none, except the items drop_last holds back and the copies repeat and cycle replay |
| Window | lazy | an iterator of lists | none | pulls one window or chunk at a time | none | one window or chunk |
| Disjoint | eager proof, borrowed windows | tracked exclusive ViewMut slots; edit_disjoint returns Unit | edit_disjoint invokes a callback with two lent views; the other methods have none | no callback runs for an invalid selection | String error for invalid bounds or overlapping selections | view descriptors only; the owner's elements are never copied |
| Visit | eager on lists and maps, lazy on iterators | a List or Map on eager receivers, an iterator on iterator receivers | once per item, in source order | every item is visited | a callback Err is the whole result; no partial output | eager receivers buffer the output; iterators buffer nothing |
| Each | eager | Unit | once per item, in source order | every item is visited | none | none |
| Decide | eager | a Bool, Option or position | once per item, in source order, until the answer is known | the deciding item is consumed; later items are never read and an iterator receiver is dropped | none | none |
| Stream | lazy | an iterator | once per pulled item, in source order | the item that ends take_while is consumed and not yielded | none | the current item or group |
| Fold | eager | the accumulator or chosen item; the seed or None when empty | once per item, in source order | every item is read; equal keys keep the last item | none | none |
| Group | eager | a fresh map, tuple or lists | once per item, in source order, when a key callback is given | every item is read | none | every item is buffered into the output |
| Drain | eager | a fresh value | none | the whole source is consumed | none | the output |
| Reorder | eager: the whole source is read before the first result | the reordered or trimmed items | none | the whole source is consumed | none | the whole source |
| SortBy | eager, in place | Unit, or a Result when the key callback can fail | key or comparator calls in the sort's order; count and order are unspecified | not applicable | the first callback Err is the result | the list and its keys |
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
| `Set<T>` | `shuffle()` | borrows | Reorder | empty list | current |
| `Rank<T>` | `add(item)` | exclusive, in place | Mutate | true | current |
| `Rank<T>` | `remove(item)` | exclusive, in place | Mutate | Unit | current |
| `Rank<T>` | `has(item)` | borrows | Measure | false | current |
| `Rank<T>` | `union(same kind)` | borrows | Build | the argument | current |
| `Rank<T>` | `intersection(same kind)` | borrows | Build | empty Rank | current |
| `Rank<T>` | `difference(same kind)` | borrows | Build | empty Rank | current |
| `Rank<T>` | `symmetric_difference(same kind)` | borrows | Build | the argument | current |
| `Rank<T>` | `is_subset(same kind)` | borrows | Measure | true | current |
| `Rank<T>` | `is_superset(same kind)` | borrows | Measure | true only for an empty argument | current |
| `Rank<T>` | `is_disjoint(same kind)` | borrows | Measure | true | current |
| `Rank<T>` | `len()` | borrows | Measure | 0 | current |
| `Rank<T>` | `is_empty()` | borrows | Measure | true | current |
| `Rank<T>` | `to_list()` | borrows | Build | empty list | current |
| `Rank<T>` | `first()` | borrows | Lookup | None | current |
| `Rank<T>` | `last()` | borrows | Lookup | None | current |
| `Rank<T>` | `clear()` | exclusive, in place | Mutate | Unit | current |
| `Bits` | `add(Int)` | exclusive, in place | Mutate | true | current |
| `Bits` | `remove(Int)` | exclusive, in place | Mutate | Unit | current |
| `Bits` | `has(Int)` | borrows | Measure | false | current |
| `Bits` | `clear()` | exclusive, in place | Mutate | Unit | current |
| `Tally<T>` | `add(item)` | exclusive, in place | Mutate | true | current |
| `Tally<T>` | `remove(item)` | exclusive, in place | Mutate | Unit | current |
| `Tally<T>` | `has(item)` | borrows | Measure | false | current |
| `Tally<T>` | `count(item)` | borrows | Measure | 0 | current |
| `Tally<T>` | `any(fn(item) { Bool })` | borrows | Decide | false | current |
| `Tally<T>` | `len()` | borrows | Measure | 0 | current |
| `Tally<T>` | `is_empty()` | borrows | Measure | true | current |
| `Tally<T>` | `clear()` | exclusive, in place | Mutate | Unit | current |
| `Cache<K,V>` | `add(key, value)` | exclusive, in place | Mutate | None | current |
| `Cache<K,V>` | `add_new(key, value)` | exclusive, in place | Mutate | true | current |
| `Cache<K,V>` | `get(key)` | exclusive, in place | Lookup | None | current |
| `Cache<K,V>` | `remove(key)` | exclusive, in place | Mutate | None | current |
| `Cache<K,V>` | `has_key(key)` | borrows | Measure | false | current |
| `Cache<K,V>` | `len()` | borrows | Measure | 0 | current |
| `Cache<K,V>` | `capacity()` | borrows | Measure | the constructed capacity | current |
| `Cache<K,V>` | `is_empty()` | borrows | Measure | true | current |
| `Cache<K,V>` | `keys()` | borrows | Build | empty list | current |
| `Cache<K,V>` | `clear()` | exclusive, in place | Mutate | Unit | current |
| `Queue<T>` | `push_front(item)` | exclusive, in place | Mutate | Unit | current |
| `Queue<T>` | `push_back(item)` | exclusive, in place | Mutate | Unit | current |
| `Queue<T>` | `delete(item)` | exclusive, in place | Mutate | Unit | current |
| `Queue<T>` | `get(Int)` | borrows | Lookup | None | current |
| `Queue<T>` | `split(Int)` | exclusive, in place | Mutate | empty Queue | current |
| `Queue<T>` | `join(String)` | borrows | Build | empty string | current |
| `Queue<T>` | `contains(item)` | borrows | Measure | false | current |
| `Queue<T>` | `len()` | borrows | Measure | 0 | current |
| `Queue<T>` | `capacity()` | borrows | Measure | 0 or more | current |
| `Queue<T>` | `is_empty()` | borrows | Measure | true | current |
| `Queue<T>` | `peek_front()` | borrows | Lookup | None | current |
| `Queue<T>` | `peek_back()` | borrows | Lookup | None | current |
| `Queue<T>` | `to_list()` | borrows | Build | empty list | current |
| `Queue<T>` | `pop_front()` | exclusive, in place | Mutate | None | current |
| `Queue<T>` | `pop_back()` | exclusive, in place | Mutate | None | current |
| `Queue<T>` | `reverse()` | exclusive, in place | Mutate | Unit | current |
| `Queue<T>` | `clear()` | exclusive, in place | Mutate | Unit | current |
| `PriorityQueue<T>` | `remove(item, [RemoveBy])` | exclusive, in place | Mutate | None | current |
| `PriorityQueue<T>` | `push(item)` | exclusive, in place | Mutate | Unit | current |
| `PriorityQueue<T>` | `len()` | borrows | Measure | 0 | current |
| `PriorityQueue<T>` | `is_empty()` | borrows | Measure | true | current |
| `PriorityQueue<T>` | `pop()` | exclusive, in place | Mutate | None | current |
| `PriorityQueue<T>` | `peek()` | borrows | Lookup | None | current |
| `PriorityQueue<T>` | `to_sorted_list()` | borrows | Reorder | empty list | current |
| `PriorityQueue<T>` | `clear()` | exclusive, in place | Mutate | Unit | current |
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
| `[T]` | `shuffle()` | borrows | Reorder | empty iterator | current |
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
| `Iter<T>` | `shuffle()` | consumes | Reorder | empty iterator | current |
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
| `[T]`, `Iter<T>` | `min_by(fn(item) { T })` | borrows a list; consumes an iterator | Fold | None | current |
| `[T]`, `Iter<T>` | `max_by(fn(item) { T })` | borrows a list; consumes an iterator | Fold | None | current |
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
| `[T]`, `Iter<T>` | `cycle(Int)` | borrows a list; consumes an iterator | Adapt | empty iterator | current |
| `[T]`, `Iter<T>` | `drop_last(Int)` | borrows a list; consumes an iterator | Adapt | empty iterator | current |
| `[T]`, `Iter<T>` | `chunks(Int)` | borrows a list; consumes an iterator | Window | empty iterator | current |
| `[T]`, `Iter<T>` | `windows(Int)` | borrows a list; consumes an iterator | Window | empty iterator | current |
| `[T]`, `Iter<T>` | `dedup()` | borrows a list; consumes an iterator | Adapt | empty iterator | current |
| `[T]`, `Iter<T>` | `flatten()` | borrows a list; consumes an iterator | Adapt | empty list or iterator | current |
| `[T]`, `Iter<T>` | `indexed()` | borrows a list; consumes an iterator | Adapt | empty iterator | current |
| `[T]`, `Iter<T>` | `indexes()` | borrows a list; consumes an iterator | Adapt | empty iterator | current |
| `[T]`, `Iter<T>` | `intersperse(item)` | borrows a list; consumes an iterator | Adapt | empty iterator | current |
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
| `Bits` | `len()` | borrows | Measure | 0 | current |
| `Bits` | `count()` | borrows | Measure | 0 | current |
| `Bits` | `is_empty()` | borrows | Measure | true | current |
| `Bits` | `to_list()` | borrows | Build | empty list | current |

<!-- END GENERATED COLLECTION OPERATIONS -->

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
| `Iterator::peekable` | none | none | write a cursor struct over `next()` | no public peek of the next item |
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
| `Iterator::max` | `max()` | current | `None` on an empty source | no maximum by a comparator; see `max_by` |
| `Iterator::min` | `min()` | current | `None` on an empty source | no minimum by a comparator; see `min_by` |
| `Iterator::max_by_key` | `max_by(key)` | current | on equal keys the last item wins, as in Rust | no binary comparator form |
| `Iterator::max_by` | `max_by(key)` with a key | none | a key function covers ordered keys | no binary `Ordering` comparator |
| `Iterator::min_by_key` | `min_by(key)` | current | `None` on an empty source | on equal keys the last item wins, where Rust keeps the first |
| `Iterator::min_by` | `min_by(key)` with a key | none | a key function covers ordered keys | no binary `Ordering` comparator |
| `Iterator::rev` | `Range.rev()`; `List.reverse()` and `Queue.reverse()` in place | none | a range counts down without building a list; lists and queues reverse their storage | no `Iter<T>` reversal; reading from both ends is decided, and a forward-only source is refused, never collected |
| `Iterator::unzip` | `unzip()` | current | two Lists in source order | no other destinations |
| `Iterator::copied` | none needed | none | items are values, so there is no reference item to copy | no implicit copy adapter; a costlier copy is written `.copy()` inside `map` |
| `Iterator::cloned` | none needed | none | items are values | no implicit clone adapter; write `.copy()` inside `map` |
| `Iterator::cycle` | `cycle(n)` (n items) and `repeat(n)` (n passes) | current; `cycle()` decided | bounded; only the copies a later round replays are kept | no unbounded `cycle()` today; a one-shot source will be refused, never buffered |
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
| `std::iter::DoubleEndedIterator` | none | decided | front and back pulls never duplicate or skip an item | no back pulls today; a forward-only source will be refused |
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
| `std::iter::Peekable` | none | none | see `Iterator::peekable` | no adapter type |
| `std::iter::Repeat` | `cycle()` on a replayable source | decided | an endless repeat only from a source that can replay | no endless repeat today |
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
| `std::iter::repeat` | `cycle()` on a replayable source | decided | see `std::iter::Repeat` | no endless repeat today |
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
- `core.auth`
- `core.build`
- `core.cli`
- `core.compiler`
- `core.compiler.lang`
- `core.collections`
- `core.collections.set`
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
- `core.db.sql`
- `core.db.query`
- `core.encoding`
- `core.encoding.base32`
- `core.encoding.base64`
- `core.encoding.binary`
- `core.encoding.bson`
- `core.encoding.cbor`
- `core.encoding.codable`
- `core.encoding.csv`
- `core.encoding.eetf`
- `core.encoding.hex`
- `core.encoding.ini`
- `core.encoding.migration`
- `core.encoding.patchable`
- `core.encoding.validate`
- `core.effects` — `#Effect` provider traits, host defaults (`default:`), and pure deterministic test fakes for `Clock`, `FileSystem`, `Random`, `Environment`, `Console`, `Logger`, `Network`, `Database`, and `ProcessRunner`, swappable via `#Context(...)` with static effect discharge (see [`Examples/ErrorsAndEffects/Effects/EffectProviderTraits.jet`](../../../Examples/ErrorsAndEffects/Effects/EffectProviderTraits.jet))
- `core.encoding.json`
- `core.encoding.jsonl`
- `core.encoding.jsonc`
- `core.encoding.toml`
- `core.encoding.xml`
- `core.event`
- `core.files`
- `core.files.data`
- `core.encoding.yaml`
- `core.files.path`
- `core.files.toolchain`
- `core.files.sealed`
- `core.game`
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
- `core.meta`
- `core.mod`
- `core.net`
- `core.net.mime`
- `core.net.url`
- `core.net.tls`
- `core.net.dtls`
- `core.net.ws`
- `core.net.ip`
- `core.package` — the checked values a package's metadata states: `LicenseExpr` SPDX license expressions over the bundled SPDX License List, with `LicenseRef-` custom licenses
- `core.perf` — patched-site `perf.zone` intervals, causal progress points, and heap marks unified with `#Frame(text) { … }` on the task's shared frame stack for `jet perf run` / `jet perf view`
- `core.plugin`
- `core.predicate` — `Predicate<T>`: one rule value that tests a row as a compiled function, spells its canonical source, and is read as SQL by `Table.where` and as the rules `#Check` generates `validate` from (see [`Examples/Data/TableWhere.jet`](../../../Examples/Data/TableWhere.jet) and [`Examples/Data/Check.jet`](../../../Examples/Data/Check.jet))
- `core.prelude`
- `jet_builtins` — the compiler-provided builtins module, first in the Core prelude ([`Core/package.jet`](../../../Core/package.jet))
- `core.process`
- `core.reactive`
- `core.reactive.loadable`
- `core.reflect`
- `core.regex`
- `core.retry` — the `#Retry.Retry(attempts:, backoff:)` wrap marker and `retry_run`, which call a value again while its failure's `Transient.transient()` answers true (see [`Examples/ErrorsAndEffects/Errors/TransientRetry.jet`](../../../Examples/ErrorsAndEffects/Errors/TransientRetry.jet))
- `core.rt`
- `core.service`
- `core.states` — `States`: Core's reading of a `States{…}` member of a struct or enum body into its owner's states, moves, and groups (see [`Examples/Types/StatesDSL.jet`](../../../Examples/Types/StatesDSL.jet))
- `core.sync`
- `core.sys`
- `core.tasks`
- `core.tasks.protocol`
- `core.target`
- `core.term` — stdio handles, terminal style, and the `Interaction` provider trait (`TerminalInteraction` default; `ask`, `readline`, `choose`, `confirm`, `secret`, `input_secret`, and `progress` dispatched via `context.interaction` / `#Context(interaction:)`; `guided_mode` and `guided_page` for guided typed pages, which `#CLI` parses use through `core.args.cli_guided`; see [`Examples/Systems/Terminal/InteractionProvider.jet`](../../../Examples/Systems/Terminal/InteractionProvider.jet))
- `core.testing` — deterministic tests, goldens, snapshots, and fake clocks; ambient `assert` renders aligned subexpression values on failure across `O0`/`O1`/`O2` with zero passing-path formatting, and `assert_eq` prints path-level structural diffs for structs, lists, maps, and text
- `core.text`
- `core.text.fmt`
- `core.text.html`
- `core.text.wrap`
- `core.text.parse`
- `core.time`
- `core.time.calendar`
- `core.time.expiring`
- `core.ui`
- `core.tui`
- `core.ui.host`
- `core.ui.host.clipboard`
- `core.ui.host.ime`
- `core.ui.host.drag_drop`
- `core.ui.host.shortcuts`
- `core.ui.host.accessibility`
- `core.ui.xkb`
- `core.ui.font`
- `core.units`
- `core.watcher`
- `core.web`
- `core.browser`
- `core.browser.host`
- `core.browser.storage`
- `core.browser.storage.local`
- `core.browser.storage.session`
- `core.web.devserver`
- `core.web.forms`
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

Error types separate caller-safe text (`Display`: `"{error}"` / `error.display()`) from operator-facing diagnostics (`Debug`: `"{error:Debug}"` / `error.debug()`, including cause chains) on `Err` and Core's own error types (`IOError`, `DBError`, `HTTPError`, `NetError`, `AuthError`, `ServiceError`, `PluginError`, `EncodingError`, `DataError`, `TaskFailure`, `ParseError`, `SendError`, `RangeError`, `TextError`, `UTF8Error`, `EnvError`, `AllocError`, `RegexError`, `TimeError`, `URLError`, `MIMEError`, `WsError`, `ArchiveError`, `CryptoError`, `FileCryptoError`, `UUIDError`, `ModError`, `GitError`, `EventConfigError`, `ImageError`, `AppError`, `CallError`, `Notice`, `BlobError`). Core's HTTP, Web, CLI, Jobs, and MCP/tool boundaries accept `<E: [Display, Debug]>` (requiring an explicit `impl Display` on `#Error` types so caller text is never silently auto-derived), routing `Display` to external callers and `Debug` (with cause chains) to operators:

- `core.http.server` / `core.web`: `HTTPErrorRecord`, `HTTPMux.on_error`, `HTTPMux.error_records`, `HTTPMux.respond_error`, `HTTPServer.on_error`, `HTTPServer.error_records`, `App.on_error`, `App.error_records`, `App.respond_error`.
- `core.args`: `CLIErrorReport` (`from_error`, `log`, `emit`, `exit`), `ArgsSpec.report_error`, `ArgsSpec.fail_with_error`.
- `core.jobs`: `JobError.from_error`, `JobQueue.fail_with_error`, `JobQueue.fail_with_error_logged`.
- `core.service`: `ToolErrorReport` (`ok`, `from_error`, `caller_json`, `log`).

See [`Examples/ErrorsAndEffects/Errors/TwoAudienceErrors.jet`](../../../Examples/ErrorsAndEffects/Errors/TwoAudienceErrors.jet).

### Effect access classes and repeatability (`EffectAccess`, `#Repeatable`)

Every Prelude and library effect declares its access class through `impl Effect { access: fn(self) -> EffectAccess { ... } }` alongside `irreversible: fn(self) -> Bool`:

- `EffectAccess.Reads` — inspects kept state or records observational telemetry (`FS.Read`, `DB.Read`, `Net.Read`, `Env.Read`, `State.Read`, `Context.Read`, `IO`, `Log`, `Time`, `Rand`, `Exec.Args`, `GPU`).
- `EffectAccess.Adds` — creates new kept data without overwriting existing records (`FS.Add`, `DB.Add`, `Net.Add`).
- `EffectAccess.Replaces` — overwrites, removes, or mutates existing kept state (`FS.Replace`, `DB.Replace`, `DB.Schema`, `Net.Replace`, `Env.Replace`, `State.Replace`, `Exec.Exit`, `FFI`, `Browser`). A bare family such as `FS` is as strong as its strongest leaf, so it `Replaces`.

Repeatability is checked separately through the `#Repeatable` marker (`Compiler/Prelude/Markers.jet`):

- Read-only functions (`EffectAccess.Reads`) are automatically repeatable.
- Leaf mutating operations audit their idempotency promise with `#Repeatable("reason")`: `sys.set`/`sys.unset` and `files.write`, `write_bytes`, `create_dir_all`, `remove`, `remove_dir`, `remove_all`, `copy`, and `truncate` carry it.
- Checked `#Repeatable` functions are verified against every reached callee (`E0778` if a non-repeatable callee is reached).
- `#Repeatable(key: expr)` deduplicates retries using a stable idempotency key derived from parameters and constants (`E0779` if the key reaches `Rand` or `Time`).
- Retried `#App.Job` methods (`retries > 0`) must guard reached irreversible operations, including package effects whose `irreversible` returns `true`, with `#Repeatable`, `#Repeatable(key: ...)`, or `app.enqueue`, unless opted into `at_least_once: true` (`E0780`).
- HTTP `GET` and `HEAD` routes enforce their declared handler effect row (`E0747`). `GET`, `HEAD`, and `OPTIONS` routes refuse non-transport `Replaces` mutations, and `Adds` unless the marker writes `side_adds: true` (`E0781`). `PUT` and `DELETE` routes must reach only repeatable work (`E0786`). `#Transact` refuses irreversible effects, package ones included (`E0746`).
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

### File mappings (`core.files`)

`core.files.map(path)` returns a native `MappedFile` whose borrowed byte views
(`window`, `window_len`, `lines`, and `View<U8>` slices of `bytes`) read the
mapped pages directly without cloning the file onto the heap, while keeping
the bytes fixed against external writes and truncation (`MapKind.Clone`,
`MapKind.Held`, or `MapKind.Copy` reported by `mapped.kind()`). Reading
`mapped.bytes` as an owned `[U8]` copies the mapped bytes into a heap list.
For callers that explicitly require a direct live `MAP_SHARED` mapping without
clone, read-lease, or copy isolation, `core.files` provides `#Unsafe`
`map_raw(path: Path | String) -[FS.Read]> MappedFile IOError!`, which exposes
external writes live and requires every caller to vouch inside `#Unsafe("…")`
that no external writer modifies or truncates the file while the mapping or
any view into it is live.

A writable mapping is `#Unsafe`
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
`#Unsafe("…")` that no other process truncates or replaces the file while the
map lives: a store or read past a truncated end faults with `SIGBUS`, which
the fault report names.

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
  for capability-bound I/O;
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
