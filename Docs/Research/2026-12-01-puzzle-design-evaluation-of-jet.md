# Puzzle-Design Evaluation of Jet

**Date:** 2026-12-01  
**Vocabulary:** [Jet vocabulary](../Spec/vocabulary.md).  
**Executable & spec authority verified:** `Compiler/JetFoundation/Data/Syntax/Spellings.jet`, `Compiler/JetFoundation/Data/Syntax/CoreSurface.jet`, `Compiler/JetFoundation/Data/Syntax/EffectsSurface.jet`, `Compiler/JetFoundation/Data/Syntax/Markers.jet`, `Compiler/JetFoundation/Data/Syntax/MathLayout.jet`, `Compiler/JetFoundation/Data/Syntax/Highlights.jet`, `Compiler/JetFoundation/Source/Policy/MarkerHooks.jet`, `Compiler/Prelude/Markers.jet`, `Compiler/Prelude/Effects.jet`, `Compiler/Prelude/Errors.jet`, `Compiler/Prelude/Derives.jet`, `Compiler/Prelude/Diagnostics.jet`, `Compiler/JetSema/Source/Sema/MarkerRules.jet`, `Compiler/JetParser/Source/Parser/Items.jet`, `Compiler/JetParser/Source/Parser/DeclarationMarkers.jet`, `Compiler/JetIR/Source/Timing.jet`, `Core/Mem/Mem.jet`, `Core/Effects/Providers.jet`, `Core/Time/Time.jet`, `Core/Jobs/Jobs.jet`, `Core/App/App.jet`, `Docs/Spec/philosophy.md`, `Docs/Spec/spec.md`, `Docs/Spec/composition-laws.md`, and `Examples/` (note: `Docs/Spec/Reference/syntax-surface.jet` is non-executable and not parse-checked, so it is cited only where flagging stale doc drift).

---

## Executive Verdict

Evaluating Jet as a systemic puzzle game—by the standards of *The Witness*, *Stephen's Sausage Roll*, *Baba Is You*, *Portal*, and *Zachtronics*—produces a sharp, structural diagnosis:

**Jet has a genuinely rare, orthogonal puzzle core—currently obscured by two deep architectural fault lines and a trail of incomplete greenfield cutovers.**

When Jet's core axioms click, they deliver real *Witness*-style combinatorial elegance:
- Three ownership states (`T`, `^T`, `^^T`) scaling uniformly across bindings (`^x: 0`), parameters (`fn(x: ^T)`), receivers (`^self`), and task captures (`task ^^name`) without lifetime-annotation syntax.
- Two disjoint outcome rails (`?` / `?.` / `??` for `T?` absence; `!` / `!!` / `Err!` for `T E!` failure) enforced by `E0403`.
- `Docs/Spec/composition-laws.md`: a nine-law algebraic specification—blocks as expressions, `Never` as a lift-exempt bottom type, flow-binding pattern algebra (`&&`, `||`, `!p`), top-down expected-type propagation, uniform postfix chains, and a three-class jump model (`.Sealed`, `.Unwinding`, `.Transparent`).
- End-to-end constant-time `#Secret` verification backed by live IR/instruction checks (`Compiler/JetIR/Source/Timing.jet`), two-audience `Describe` errors (`public()` vs. `detail()`), and colorless structured concurrency (`task.group`, `#SingleUse` `Task<T>`, `freeze`).

**However, five systemic root causes currently fracture Jet's puzzle coherence:**

1. **Root Cause #1 — "The marker struct is the schema" is currently a façade:** `Compiler/Prelude/Markers.jet:5` declares *law zero* ("a marker exists exactly when it is written here"). Live code contradicts this: `Compiler/JetFoundation/Source/Policy/MarkerHooks.jet:22–59` hardcodes **35 compiler hooks** (33 Prelude markers plus `#Import` and `#Export`, which have no Prelude struct at all); JetParser/JetSema name-check **49+ marker strings** directly; `#Task` and a dead `#Default` parser path (`DeclarationMarkers.jet:71`) have no Prelude struct; and `FX`, `On`, `Target`, and `Context` all accept sites or arguments absent from their own struct declarations. Moving domain markers out of the Prelude fixes nothing until marker schemas and compiler hooks are made honest and public.
2. **Root Cause #2 — Two parallel effect hierarchies & a one-letter case ontology switch:** Prelude machine effects (`Compiler/Prelude/Effects.jet`: `Net`, `FS`, `IO`, `Time`, `Rand`, `Env`, `Exec`) live beside `core.effects` `#Effect` provider traits (`Core/Effects/Providers.jet`: `Clock`, `FileSystem`, `Random`, `Environment`, `Console`, `Logger`, `Network`, `Database`, `ProcessRunner`). Crucially, base APIs bypass the providers (`time.now()` calls `rt.wall_sample()` directly at `Core/Time/Time.jet:3236`), so `#Context(Clock: FixedClock{...})` **does not fake `time.now()`**—creating three separate clock-faking seams (`FixedClock`/`SteppingClock`, `time.Clock.new`, `testing.fake_clock`). Even sharper, a **single capital letter** inside `#Context(...)` switches between two incompatible worlds: `#Context(logger: h)` sets a zero-effect `#ContextKey` (which `spec.md:5390` forbids user code from naming, violating Pillar 5), while `#Context(Logger: x)` installs an `#Effect` provider with static discharge; `#Context(allocator: a)` is a "legacy" stage-1 shim (`Core/Mem/Mem.jet:362–368`) sitting beside `#Context(Allocator: ^a)`.
3. **Six live dual mechanisms violating `I8` ("one mechanism"):** `#Task` vs. `task.*` (where `#Task { ... }` flips meaning inside a group), `#Defer` vs. `defer`, `#States` vs. `state { ... }`, `#Protocol` vs. `protocol { ... }`, `#Context(allocator:)` vs. `#Context(Allocator:)`, `#SQL(Row) { ... }` vs. `SQL{...}`, plus `#Policy` overloading static tightening policies onto runtime callable wrappers (`policy name { wrap(call) }`), two live SoA mechanisms (`#Layout(columnar)` and `Rows<T>`), three scheduling/job surfaces (`#Job`, `#App.Job`/`#App.Every`, `JobQueue`), and three overflow spellings. Usage counts in `Core/`, `Examples/`, and `Tests/` settle the cutover direction decisively for the keyword-vs.-marker pairs.
4. **Live safety & spec contradictions:**
   - Scoped `#FX(FS.Read("data/"))` runtime path mediation **silently vanishes** inside lambdas (`Docs/Spec/spec.md:4089–4091`), turning a simple refactor into a security-check bypass.
   - Mutating closures shared in `task.group` secretly acquire a **hidden invocation lock** (`spec.md:2108–2110`)—directly contradicting the ratified rule *"there is no implicit serialization or capture merge (D-PARCAPTURE1=D)"* (`spec.md:5660–5661`) and risking deadlocks across wait points.
   - `Docs/Spec/spec.md` contradicts itself in four places on `^`/`^^` call marks and `fn(^T)`/`fn(^^T)`, and exhibits a deeper copy-vs.-move asymmetry: an unmarked non-last use copies silently into a binding (`spec.md:2559, 2702`) but errors (`E0209`) into a `^^` parameter (`spec.md:2644–2650`).
   - `T??` is banned syntactically (`E0309`, `CoreSurface.jet:408`, whose diagnostic text at `Diagnostics.jet:3626–3641` claims *"an optional optional has no meaning of its own"*), yet `c.get(key)` on `[T?]` yields `T??` (`spec.md:3226`) and generic parametricity (`fn<T>(x: T) -> T?` at `T = Int?`) requires `T??`.
5. **Context-overloaded markers, name collisions, & dead registry rows:** `#On`, `#Local`, and `#Target` pack unrelated schemas onto one name; `Target`, `Track`, `Shared`, `Job`, and `HTML` collide across namespaces; and dead pre-cutover rows (`REMOVED_PUB`, `MARKER_PUB_FILE`, `MARKER_PUBLIC_FILE`, `TEXT_HEAD_ON`, `MARKER_UNINIT`, `MARKER_AUDIT`, `#Default`) linger against `AGENTS.md`'s greenfield rule.

---

## 1. Jet's Core Mechanic Basis: Minimalist Gems vs. Architectural Drift

### 1.1 The True Core Basis (9 Axioms)

| Axiom | Canonical Spelling | Puzzle Role | Why It Works |
| :--- | :--- | :--- | :--- |
| **1. Uniform Binding** | `name: expr` / `^name: expr` / `=` | Everything (values, functions, structs, enums, traits, modules, aliases) uses `name: value`; `^` marks mutability (unused `^` is an error); `=` only reassigns. | Eliminates `let`/`var`/`const`/`def`/`type`/`class` keyword soup. |
| **2. Three-State Ownership** | `T` (read), `^T` (write), `^^T` (take) + `.copy()` / `.move()` / `.in_place()` / `View<T> from owner` | Exclusive write, shared read, explicit transfer, non-escaping borrowed views. | Captures most of Rust's memory safety without `'a` lifetime annotations or stored-reference fields. |
| **3. Two-Rail Outcomes** | `?` / `?.` / `??` (`T?`) vs. `!` / `!!` / `Err!` (`T E!`) + `Never` | Separates expected absence from typed failure completely (`E0403`). | Prevents null/exception conflation; lifts `T -> T?` cleanly while keeping `Never` lift-exempt. |
| **4. Two Control Verbs** | `if` (branch, pattern/hole/type tables) & `loop` (infinite, conditional, iterator, state, collecting `[loop ...]`) | Replaces `while`, `for`, `switch`/`match`, `elif`, comprehensions. | Unified under `Docs/Spec/composition-laws.md` Laws 1–3. |
| **5. Algebraic Data & Traits** | `struct`, `enum`, `T1 \| T2`, `distinct`, `[T#N]`, `trait`, `impl Type.Trait` | Nominal products/sums, structural unions, zero-cost distinct wrappers, inline fixed arrays, static/dynamic traits. | Clear value-by-default semantics with no implicit object identity headers. |
| **6. Effect & Authority Ladder** | `-[Effects]>`, `-[]>`, `-[via f]>`, `#FX(...)`, `package.jet authority` | Monotonic narrowing ladder from block → fn → type → trait → module → package → run. | Beginners write zero rows; enterprises enforce transitive denials (`!Net`, `!Unsafe`, `!Mem.Alloc`). |
| **7. Colorless Structured Concurrency** | `task`, `Task<T>` (`#SingleUse`), `task.group`, `channel<T>()`, `freeze(x)` | Structured parent-owned concurrency with loop/wait-point preemption and zero `async` coloring. | Avoids `async` function coloring and `Pin` contagion. |
| **8. Staged Metaprogramming & DSLs** | `#run`, `#if`, `#loop`, `#code`, `#{name}`, `x.reflect()`, `impl Marker`, `impl Trait.Derive`, `DSL`/`Grammar` | One Jet language runs at build time and runtime; derives and markers are structs/traits. | Realizes Pillar 5 ("The Language Is A Library") where hooks stay public and schema-honest. |
| **9. Audited Escape Ladder** | `use core.mem`, `#Unsafe("reason")`, `.Obligations`, `mem.Ptr<T>`, `Arena`/`Bump`/`Pool`/`Fixed` | Two-stage gate (discovery import + audited reason) with org → package → block tightening. | Makes unsafe code auditable, grep-able, and strictly contained. |

### 1.2 Quantified Marker & `#` Inventory (Verified on Live `dev`)

An exact count across live `dev` reveals both the inventory size and the hidden compiler-hook layer behind it:
- **`Compiler/Prelude/Markers.jet`: 89 marker structs** across **22 `RuleSite` slots** (`Compiler/JetSema/Source/Sema/MarkerRules.jet:215–236`):
  - **25** core semantics/ownership/contracts: `Policy`, `Overflow`, `Runtime`, `Unsafe`, `Pre`, `Post`, `EveryField`, `MustUse`, `Error`, `Deprecated`, `SingleUse`, `Once`, `MoveOnly`, `Open`, `Through`, `CatchAll`, `As`, `Allow`, `Todo`, `Commutative`, `Waive`, `Root`, `Defer`, `States`, `Protocol`.
  - **13** effects/context/transactions/concurrency: `FX`, `Effect`, `Context`, `ContextKey`, `Shield`, `Transact`, `Region`, `Deadline`, `Frame`, `Nondeterministic`, `Impure`, `Replayable`, `Repeatable`.
  - **19** layout/codegen/comptime/FFI/target: `Kernel`, `Inline`, `MaxDepth`, `Scalar`, `Layout`, `Specified`, `Static`, `StepLimit`, `FFI`, `Undo`, `Close`, `ABI`, `Target`, `Interrupt`, `NoPrelude`, `Recorded`, `On`, `Off`, `Memo`.
  - **5** taint/value-flow tags: `Input`, `PII`, `Secret`, `Credential`, `Scrub`.
  - **6** auto-derives & data traits: `Comparable`, `Equatable`, `Debug`, `Numeric`, `Printable`, `Redact`.
  - **21** domain/framework/tooling markers in Prelude: `Codable`, `Rename`, `Patchable`, `Receipt`, `CLI`, `Arg`, `Doc`, `Job`, `UnitFamily`, `HTML`, `SQL`, `Bindgen`, `Live`, `Reactive`, `Persist`, `Track`, `Local` *(binding role)*, `Shared`, `Meta`, `DevPanel`, `Test`.
- **`Core/` library markers: 41 `impl Marker` structs** (14 of which are `priv` internal check rules like `QueueJob` at `Core/Jobs/Jobs.jet:208` and six `priv Service*` rules at `Core/Service/Service.jet:1064–1153`, leaving **27 user-typable Core markers**).
- **Compiler-hardcoded `#` forms outside `Prelude/Markers.jet`:**
  - *Markers with no Prelude struct:* `#Import`, `#Export` (`MarkerHooks.jet:18–20`), `#Task` (`Spellings.jet:163`), `#Default` (dead parser/sema path at `DeclarationMarkers.jet:71`), plus `#!X` negation.
  - *Staged control & quoting:* `#run`, `#if`, `#loop`, `#code`, `#{name}` paste.
  - *Subjectless compiler fact roots:* `#build`, `#package`, `#phase`, `#program`, `#here`, `#caller`.
- **The hidden hook layer (`Compiler/JetFoundation/Source/Policy/MarkerHooks.jet:22–59`):** **35 `MarkerHook` enum variants** (33 Prelude markers + `#Import`/`#Export`), plus **49+ marker names** directly string/constant-matched in JetParser and JetSema, plus ~50 `MARKER_*` constants copied in `Data/Syntax/` despite `Data/Syntax/Markers.jet:4–6` claiming *"no list here copies them"* and `:14–18` claiming `#` has only *"three jobs"* (live code has 5–6: markers, staged verbs + `#{name}`, fact roots, `[T#N]`, and `pkg#version`).

**The crucial structural insight:** Extracting domain markers from `Prelude/Markers.jet` into `Core/*` **without** first making `MarkerHooks` honest and public would violate Philosophy Pillar 5 by leaving Core-only private compiler hooks behind. The root fix is **"the marker struct is the schema"**: every hooked marker declares its real sites and arguments in its struct, and every hook capability needed by Core is exposed through the public `impl Marker` contract.

---

## 2. Combinatorial Expansion Stress Test (Pairs & Triples)

### Test 1: `^`/`^^` Ownership × `Arena` × `task` / `task.group`
- **Gems:** `Arena`/`Bump`/`Pool`/`Fixed` are `#Local` (`spec.md:4497`), so `E1102` prevents moving allocators across tasks automatically. Lexical `task.group` borrows sendable owners with disjoint field/constant-range write proofs (`spec.md:5789–5807`), `freeze(x)` snapshots immutable data, and `arena.reset()` mutably borrows `arena` (`E0631`/`E0632`).
- **Cracks:**
  1. **`Group` vs. non-escaping lambdas (`EffectsSurface.jet:89–96`, `spec.md:5749`):** `g: Group` can be passed to direct function/method parameters (`add_work(g, 41)`), yet is refused in lambda captures—breaking `items.each(fn(x) { add_work(g, x) })`. **Clean fix by existing law:** `spec.md:2089–2098` already classifies lambdas as escaping vs. non-escaping; allowing non-escaping lambdas to capture `Group` resolves the wall without adding any new mechanism!
  2. **`#Context(allocator:)` is an incomplete legacy cutover (`Core/Mem/Mem.jet:351–368`, `spec.md:5394–5415`):** `spec.md:5397` documents that `Bump`/`Pool`/`Fixed` are evaluated and ignored while maps/sets/closures bypass `Arena`, and `spec.md:5413–5415` states a self-contradictory reason for `E0762` on `context.allocator` (the real reason is defensible: `context.allocator` is a stateless pass-through, so re-installing it is a no-op or self-loop). The root cause lives in `Core/Mem/Mem.jet:362–368`: `#Context(allocator:)` is a **"legacy" stage-1 shim** waiting to be deleted once `#Context(Allocator: ^a)` (the `#Effect Allocator: trait` at `Mem.jet:351`) completes Stage 2—at which point any type not implementing `mem.Allocator` gets `E0762` automatically!

### Test 2: `-[...]>` Effects × `#Effect` Provider Traits × `#Context` × Lambdas
- **Gems:** Monotonic narrowing ladder (`E0749`), `-[via f]>` higher-order effect pass-through (`spec.md:4143`), and concrete-handler static discharge (`#Context(Clock: FixedClock{...})`, `spec.md:5581–5593`) refusing non-swappable effects (`E0782`).
- **Cracks:**
  1. **Two parallel effect hierarchies (`Compiler/Prelude/Effects.jet` vs. `Core/Effects/Providers.jet`):** `time.now()` charges `Time` directly (`Core/Time/Time.jet:3236`) and never goes through `Clock`. Installing `#Context(Clock: FixedClock{...})` **does not fake `time.now()`**, leaving three competing clock-faking seams (`effects.FixedClock`/`SteppingClock`, `time.Clock.new`, and `testing.fake_clock`, with `Providers.jet:54–56` admitting `SteppingClock` mirrors `testing.fake_clock`). This breaks both `I8` and Pillar 9 (wrappers sit *beside* primitives instead of *on top* of them). Fix: route base Core APIs through providers with zero-cost host defaults (or drop providers), and honestly reword `spec.md:3466`/`9287` to *"tail-resumptive providers; no first-class continuations"* (covering `Stream<T>`/`Emit<T>` as one-shot suspension).
  2. **One-letter case switch between two ontologies inside `#Context(...)`:**
     - `#Context(logger: h)` sets `core.log`'s zero-effect `#ContextKey` (`spec.md:5457–5462`); `#Context(Logger: x)` installs the `Logger` `#Effect` provider (`Providers.jet:334`) with static effect discharge!
     - `#Context(allocator: a)` uses the legacy shim; `#Context(Allocator: ^a)` installs the `#Effect` trait (`Mem.jet:351–368`).
     - Worse, `spec.md:5390–5392` reserves `logger` as `E0761` for user `#ContextKey`s while Core itself declares `#ContextKey logger`—a name only Core may declare, violating Pillar 5!
  3. **Security hole — scoped `FS`/`Net` runtime mediation vanishes in lambdas (`spec.md:3874–3876`, `4089–4091`):** `files.read("data/{name}")` inside `#FX(FS.Read("data/"))` is runtime-checked against `../secret.txt` in a plain block, **but silently drops to build-time-only checking inside a lambda or escaping lambda**. Refactoring a block into a closure silently removes a security fence! Fix: either enforce runtime mediation in closures too or refuse scoped dynamic paths inside lambdas (`E0740`).

### Test 3: `!` Errors × `?` Optionals × `task` Cancellation × Jump Classes
- **Gems:**
  - **Law 8 (`composition-laws.md:262–297`):** Classifying block markers via `jumps: MarkerJumps` (`.Sealed`, `.Unwinding`, `.Transparent`) in `Prelude/Markers.jet` structurally catches missing jump rules—*with one honest caveat:* the four most-used block forms (`defer {}`, `#run {}`, `#Task`, `task.group`) remain compiler forms outside the registry (`composition-laws.md:294–296`).
  - **Two-audience `Describe` (`spec.md:2406–2456`)** and **ratified `task.group` exits (`composition-laws.md:276–284`):** Canceling on failure (`!`/`return Err`) while waiting on ok (`return`/`break`/`skip`/`?`) matches Trio/Kotlin/Swift and Jet's two-rail law (absence is not failure). Similarly, keeping `TaskFailure` outside the Prelude `Err` family (`Errors.jet:41–43`) prevents Kotlin's classic `CancellationException`-swallowing bug in generic `!!` handlers (any beginner ergonomic fix belongs at the `run` entry boundary, not by folding `TaskFailure` into `Err`).
- **Cracks:**
  1. **Unwritten propagation in `T? E!` tables (`spec.md:2251–2257`):** A table over `T? E!` with only `.Val`/`.None` arms silently propagates `.Err` *without* a `!` mark—contradicting Jet's explicit-propagation law (`E0434`) and contradicting the immediately preceding sentence (*"an else-less table over it must cover all three (E0307)"*). Require `call()!` before matching `.Val`/`.None`, or clarify the exact rule so there is no unmarked jump.
  2. **Four behaviors of `Err!` / omitted contracts (`spec.md:2204–2247`):** Named function with no contract → `Never!`; lambda with no contract → inferred errors; ordinary fn `Err!` → inferred precise error union; top-level `run` `Err!` → erased `Err`; trait/FFI/`fn(...) Err!` → erased any-error (incompatible with inferred `Err!` without conversion); plus `Err(e)` is also a shadowable constructor name.

### Test 4: `impl Marker` × `#run` Comptime × `DSL` / `Grammar`
- **Gems:** `Compiler/Prelude/Derives.jet` writes `Equatable` and `Comparable` derives in ordinary staged Jet (`impl Trait.Derive`), and `Grammar{"""..."""}` generates checked parsers/printers from a library trait.
- **Cracks:**
  1. **Schema bypasses via `MarkerHooks.jet`:** `FX` declares `sites: [.Block]` (`Markers.jet:631`), `EffectsSurface.jet:65–67` lists module/struct/enum, and `spec.md:3485, 4039–4172` attaches `#FX` to files, modules, structs, enums, and traits via a hardcoded bypass (`MarkerRules.jet:1701–1706`, `sema_marker_rules_attach_without_cap`). Likewise `#Target(OS.*)` attaches to `impl` (`CoreSurface.jet:584–588`) despite `Markers.jet:788` listing only `[.File, .Module, .Function]`, `#On` accepts function-site `(stage, Marker)`/`(moment)` arguments absent from `Markers.jet:762`, and `Context` lists only `allocator`/`logger` (`Markers.jet:670`) while accepting `print:`, `dir:`, `env:`, `#ContextKey`s, and `#Effect` traits.
  2. **Grammar-island Pillar 5 violation (`Examples/Metaprogramming/Attributes/DSLBlocks.jet:1–3`):** `#SQL(Row) { ... }` duplicates typed `SQL{...}`, and the example explicitly notes *"SQL and HTML blocks are fixed stdlib syntax islands... third-party markers cannot extend the grammar."*
  3. **Two compile-time type branches (`Spellings.jet:93` vs. `Derives.jet:23–25`):** `if T == { Int -> ... }` branches on a type parameter at compile time *without `#`*, while `#if target.reflect()...` uses `#if`. State the exact visual law (`if T ==` for generic type identity, `#if` for staged compile-time facts) or unify them.
  4. **In-body `#X: value` encoding quirks (`spec.md:1597–1616`):** While flexible placement itself is sanctioned by `philosophy.md:47–49` (*"Allow flexible code organization when it expresses the same meaning"*), the value encoding (`#X: true` = `#X`, `#X: false` = `#!X`, `#X: (true)` = `#X(true)`, `E0943`) is needlessly tricky—simplify the encoding rather than banning placement.

### Test 5: `Enum` / `Union` × Pattern Matching (`==`) × Ownership & Records
- **Gems:** Law 3 flow-binding algebra (`==`, `&&`, `||`, `!p`), mandatory leading-dot `.Case` preventing shadowing, owned single-consume tables (`spec.md:2571`), and unified `if HEAD == { ARMS }` covering value, type (`if T == {}`), and one-hole (`if n % <> == 0 {}`) tables.
- **Cracks:**
  1. **Law 9 coverage omission (`composition-laws.md:302–303`):** Law 9's uniform-coverage list omits hole tables and type tables, letting them escape the O0/O1/O2 golden matrix. Fix Law 9 rather than cutting hole tables.
  2. **Formatter normalizes *toward* the ambiguous record form (`Spellings.jet:84`, `spec.md:1997–2009`):** `jet fmt` actively strips outer braces `{ {width: w, height: h} }` → `{ width: w, height: h }` wherever the context-sensitive heuristic parses it as a record—making the binding-vs.-record-vs.-labeled-loop disambiguation rule the *canonical style*, not a corner case.
  3. **`#As` implicit field coercion probes (`Markers.jet:499–507`):** `#As at: Point` implicitly coerces a struct to `Point`—leaving three critical interaction questions to pin down with tests: (a) does it satisfy `T: Trait` when `Point: Trait`? (b) passing it to `^^Point` performs a hidden partial move, breaking the rule that field takes must be written `owner.field.move()` (`spec.md:2652`)? (c) how does it compose with `T -> T?` lifting and unions?
  4. **Read-place pattern probe (`Derives.jet:13–16` vs. `spec.md:2806`):** `Derives.jet:13–16` restructures derived `Equatable` to avoid matching `self` twice, citing `E0121` on non-copy payloads, whereas `spec.md:2806` states pattern payload bindings retain the matched place's owner (borrow). Verify with a targeted test whether read-place patterns move or the comment in `Derives.jet` is stale.

### Test 6: `[T#N]` × Generics × `Stream<T>` / `Emit<T>` × Data Layout
- **Gems:** `[T#N]` inline value storage + element-wise ops + swizzles, `mem.window(owner, p, len)`, and **shipped** `#Layout(columnar)` (`Examples/LowLevel/LayoutColumnar.jet`, `Tests/UI/layout_columnar_partial.jet`) + `#Layout(c, align(N))` (`Spellings.jet:31`).
- **Cracks:**
  1. **Two live SoA mechanisms + stale spec:** `spec.md:1740–1742` falsely states `#Layout(columnar)` and `align(N)` are reserved `E1105`, when both have shipped—leaving Jet with **two live columnar/SoA mechanisms** (`#Layout(columnar)` vs. `Rows<T>` at `spec.md:3249`) that need a clear relationship.
  2. **Coherence boundaries vs. `Emit<T>` (`spec.md:1244–1251`, `1290–1297`):** Unbounded structural impls (`impl [T].Describe`) and concrete-only parameterized trait arguments (`E0104`) are deliberate first-order coherence and cold-compile-speed choices (avoiding Rust's overlapping-impl specialization swamp). **Critical collision to test:** `Stream<T>` installs `#Effect Emit: trait<T>` (`vocabulary.md:42–43`); a generic `fn<T>(xs: [T]) -> Stream<T>` naming `-[Emit<T>]>` passes a type parameter `T` as a trait argument, which `E0104` (`spec.md:1294–1296`) explicitly forbids! This must be tested immediately.
  3. **Map write window asymmetry (`spec.md:2741–2747`):** Local `w: m[key].in_place()` edits `V` directly, whereas returning it as `ViewMut<V>` forces `s[0].push(1)`.

### Test 7: `#Unsafe("reason")` × `#Secret` × `String` Storage × Overflow
- **Gems:** `Compiler/JetIR/Source/Timing.jet` enforces `#Secret` constant-time rules down to machine instructions; `Pin<T>` stays cleanly inside `core.mem`; `String` (`spec.md:2887–2905`) uses 24-byte SSO (≤23 bytes) + refcounted slices with a **¼ retention rule** eliminating Go/Java substring leaks.
- **Cracks:**
  1. **`consume(x)` conflates linear drop with memory unsafety (`EffectsSurface.jet:181–188`):** Dropping a `#SingleUse` value emits a safe `drop(x)`, yet requires `#Unsafe("reason")` and charges `!Unsafe` (`spec.md:3698`) even though `spec.md:4335` already has a distinct `duty_drop` gate key!
  2. **`String` × `!Mem.Rc` probe:** Does copying a >23-byte `String` charge `Mem.Rc` under `-[!Mem.Rc]>` (`spec.md:3265`)? If yes, the rule is consistent; if no, `!Mem.Rc` has a hidden exception.
  3. **Three overflow spellings (`Examples/LowLevel/FixedOverflowModes.jet:30–35`, `spec.md:1479–1487`):** Expression `wrapping(e)`/`saturating(e)`/`checked(e)`, block `#Overflow(.Wrapping) {}` (missing from `spec.md` prose!), and wrapping methods. Unify expression ⊂ block ⊂ function into one Pillar 4 ladder and delete the methods (and clarify whether `wrapping(f(a + b))` crosses into `f`).

---

## 3. Contingency & Edge-Case Audit ("Anti-Softlock / No Invisible Walls")

### 3.1 Call-Site Ownership: Deeper Copy-vs.-Move Asymmetry + Live Spec Contradictions

Beyond the **four direct self-contradictions** in `Docs/Spec/spec.md` (`2549–2555` & `2707` "Calls carry no marks" vs. `2624–2632` required `^` arg marks and forbidden `^` receiver marks; `3403–3404` showing `^buf.push(x)` as valid; `2023–2026` & `2146` banning `fn(^T)`/`fn(^^T)` vs. `Spellings.jet:79` & `spec.md:2035`), live `dev` has a **deeper semantic asymmetry**:
- **Non-last unmarked use into a binding or owning destination:** *"a cloneable read value entering an owning destination is materialized automatically"* (`spec.md:2559`) and *"An unmarked use that is not the last one shares the value instead of moving it"* (`spec.md:2702`, so plain `^ys: xs` is legal and `.move()` is optional exact control).
- **Non-last unmarked use into a `^^` take parameter:** *"Jet never hides a clone to make that call work"* (`spec.md:2650` → `E0209`), while optional `^^name` is accepted on whole names (and `name.move()` is `E0225`), whereas struct fields MUST use `owner.field.move()` (`^^owner.field` is `E0225`).

**Root-cause puzzle fix:** First settle the copy-vs.-move asymmetry (why does a non-last use silently copy into a struct field or binding, yet error on a `^^` call?). Then collapse take syntax to **one** rule: `.move()` as the universal take verb in value positions (removing optional call-site `^^name`), reserving `^^` strictly for type signatures (`^^T`, `^^self`) and `task ^^name`.

### 3.2 Closures: Hidden Invocation Lock Violates `D-PARCAPTURE1=D` and Risks Deadlock

Reading `Docs/Spec/spec.md:2085–2145` exposes three closure capability types (`fn`, `Unique<fn>`, `#Once fn`), four capture modes, a stale non-canonical lambda spelling at `spec.md:2091` (`bump: (n: Int) -> { ... }`), and the **most dangerous hidden special case in the spec**:
- `spec.md:2108–2110`: *"A lambda that writes what it captures runs one call at a time: `task.group` children and their owner that call the same function value take turns under its invocation lock."*
- **Direct contradiction with ratified law:** `spec.md:5660–5661` explicitly rules: *"there is **no implicit serialization** or capture merge (D-PARCAPTURE1=D)"*!
- **Deadlock hazard:** Because Jet tasks yield at loop/wait points, a mutating closure that holds its hidden invocation lock and waits on a channel, `join`, or re-entrant child call can deadlock silently! Replacing the hidden lock with ordinary `E1101` (requiring explicit `Shared` or disjoint borrows) immediately restores both safety and `D-PARCAPTURE1=D`.

### 3.3 `T??` vs. Parametricity & `E0309` Diagnostic Drift

- `CoreSurface.jet:408` and `439` forbid `T??` (`E0309`), and `Compiler/Prelude/Diagnostics.jet:3626–3641` justifies `E0309` by claiming *"an optional optional has no meaning of its own."*
- Yet `Docs/Spec/spec.md:3226` explicitly says *"On a collection of `T?`, `get` gives `T??`"*, disproving `E0309`'s own `Why` text (an `I4` diagnostic drift!).
- **Stronger reason — parametricity:** In a generic language, `fn<T>(x: T) -> T?` instantiated at `T = Int?` *necessarily* yields `Int??` unless optional type arguments are banned globally. The clean puzzle decision (matching Swift): allow explicit `T??` while suppressing implicit `T -> T?` lifting when `T` is already optional (so `Val(None)` vs. `None` is unambiguous), and retire `E0309`.

### 3.4 `context.print` Edge Cases & `L0506` Spillover

- `#Context(print: PrintStyle{int_base: .Hex})` changes `print(255)` to `00ff`, **except** `U64` (`spec.md:5503`, *"other than a `U64`"*!) and **except** string interpolation `print("x = {255}")` (`spec.md:5509–5511`).
- Inside a `#Context` block that names *no* allocator (e.g., `#Context(logger: h)` or `#Context(request_id: 7)`), `spec.md:5444` triggers lint `L0506` on growing container calls (`push`/`insert`), punishing unrelated context blocks with an allocator lint.

---

## 4. Mechanic Redundancy, Collisions, & Dead-Weight Cut List

### 4.1 Live Dual Mechanisms — Usage Census Decides Direction

Empirical file counts on live `dev` settle which side of each keyword-vs.-marker duplicate to keep:

| Dual Pair | Usage Census (`Core` / `Examples` / `Tests`) | Defect | Clear Cutover Direction |
| :--- | :--- | :--- | :--- |
| **`task.*` vs. `#Task`** | `task.(all\|race\|any\|group)`: **5 / 29 / 187** vs. `#Task`: **0 / 2 / 4** | `#Task { ... }` also flips meaning inside groups (`Spellings.jet:159–162`). | **Keep `task.*`, delete `#Task`.** |
| **`defer` vs. `#Defer`** | `defer `: **4 / 9 / 47** vs. `#Defer`: **0 / 1 / 0** | Identical sealed LIFO cleanup (`Markers.jet:876`). | **Keep `defer`, delete `#Defer`.** |
| **`state {` vs. `#States(`** | `state {`: **2 / 9 / 72** vs. `#States(`: **0 / 1 / 0** | Identical typestate graph. | **Keep `state { ... }`, delete `#States`.** |
| **`protocol X` vs. `#Protocol(`** | `protocol X`: **0 / 1 / 5** vs. `#Protocol(`: **0 / 1 / 0** | Identical session handles. | **Keep `protocol`, delete `#Protocol`.** |
| **`#Context(Allocator: ^a)` vs. `#Context(allocator: a)`** | Stage-2 `#Effect` trait vs. Stage-1 "legacy" shim (`Core/Mem/Mem.jet:351–368`) | Green-field debt + `Bump`/`Pool`/`Fixed` silent ignore + case collision with `logger:`/`Logger:`. | **Finish Stage-2 cutover to `#Context(Allocator:)` / `#Context(Logger:)`, delete legacy shims.** |
| **`SQL{...}` vs. `#SQL(Row) { ... }`** | Typed DSL head vs. hardcoded syntax island (`DSLBlocks.jet:1–3`) | Hardcoded stdlib grammar island violating Pillar 5. | **Keep typed `SQL{...}`, delete `#SQL(Row) { ... }`.** |
| **Static `#Policy(...)` vs. `policy name { wrap(call) }`** | `Markers.jet:34–43` (`resolution: .Tighten`, `scopes: [.Package, ...]`) vs. `Parser/Items.jet:205` | `.Tighten` is undefined for composable callable wrappers; package-scope wrapping would hide behavior at massive scale (Pillar 8). | **Keep `#Policy` strictly for static audit/tightening settings; separate or replace `policy { wrap(call) }`.** |
| **Three Job / Schedule Surfaces** | Prelude `#Job(every:)` (workspace task runner, `Sema/Jobs.jet`) + `#App.Job`/`#App.Every(cron:)` (`Core/App/App.jet:166–195`) + `JobQueue` string-matching `"Job"` (`Core/Jobs/Jobs.jet:203`) | Ambiguous name resolution + duplicate `every:` / `Every(cron:)` scheduling. | **Unify naming and schema across workspace tasks vs. runtime service jobs.** |
| **Four Method Attachment Homes** | In-body, `impl Type {}`, external `Type.method: fn(self)`, and `#Root` free-fn UFCS (`spec.md:1155`, `Markers.jet:805`) | External `Type.method:` duplicates `impl Type {}`; `#Root` adds a 4th non-local lookup path. | **Consolidate via ballot (compare keeping `#Root` UFCS + dropping `Type.method:` vs. dropping both).** |

### 4.2 Name Collisions, Overloaded Markers, & Dead Registry Rows

- **Overloaded markers:** `#On` (`BuildCondition` on blocks vs. compiler/LSP hook on functions), `#Local` (reactive single-thread binding vs. `!Send` type), `#Target` (`Web` default vs. `Wasm|JS` partition vs. `OS.*` `impl` gating, bypassing `Markers.jet:788`).
- **Namespace collisions:** `Target` (Prelude marker struct `Markers.jet:785` vs. codegen enum `Core/Compiler/Lang.jet:198` vs. derive `expand` parameter `Derives.jet:20`), `#HTML(Path)` (build host-page config) vs. `HTML{...}` (DSL), `#Track` (reactive) vs. `compiler.Track` (`Lang.jet:207`), `#Shared` (reactive binding) vs. `Shared<T>` (cell).
- **Dead pre-cutover registry rows (violating `AGENTS.md` greenfield rule):** `CoreSurface.jet:80` (`REMOVED_PUB`), `:83` (`MARKER_PUB_FILE`), `:98` (`MARKER_PUBLIC_FILE`), `:581` (`TEXT_HEAD_ON`), `:660` (`MARKER_UNINIT`), `MathLayout.jet:639` (`MARKER_AUDIT`), and the `#Default` parser/sema path (`DeclarationMarkers.jet:71`).

---

## 5. Sequenced Findings & Proposed Tower Waves (Root Causes First)

*(Per `AGENTS.md`, `Docs/Research/` holds dated findings and recommendations, never live board status. Findings are sequenced in 6 dependency-ordered waves by surface shrunk per unit of effort, root causes first.)*

| Wave | Proposed Action / Finding | Kind | Exact Files & Spec Anchors | Rationale |
| :---: | :--- | :--- | :--- | :--- |
| **Wave 0** | **Truth sync & dead-row deletion (no ballot needed):** Fix contradictory/stale `spec.md` lines (`1615`, `1740–1742`, `2023–2026`, `2091`, `2146`, `2549–2555`, `2707`, `3226`/`E0309` text, `3403–3404`, `3466`/`9287`, `5413–5415`). Fix `syntax-surface.jet:133, 480`. Update `Data/Syntax/Markers.jet:14–18` ("three jobs"), Law 8 (list the 4 compiler exemptions), and Law 9 (add hole & type tables). Delete dead rows (`REMOVED_PUB`, `MARKER_PUB_FILE`, `MARKER_PUBLIC_FILE`, `TEXT_HEAD_ON`, `MARKER_UNINIT`, `MARKER_AUDIT`) and the dead `#Default` path. | Docs & registry cleanup | `Docs/Spec/spec.md`, `Docs/Spec/composition-laws.md`, `Docs/Spec/Reference/syntax-surface.jet`, `Compiler/JetFoundation/Data/Syntax/`, `Compiler/JetParser/Source/Parser/DeclarationMarkers.jet:71` | Hours of work; removes ~15 false rules readers otherwise have to memorize. |
| **Wave 1** | **Soundness & ratified-law enforcement (no new surface):** (a) Refuse or runtime-mediate scoped `FS`/`Net` effects inside lambdas (`spec.md:4089–4091`); (b) replace the hidden closure invocation lock (`spec.md:2108`) with `E1101`, enforcing ratified `D-PARCAPTURE1=D` (`spec.md:5660`); (c) complete the Stage-2 `#Context(allocator:)`/`logger:` → `#Context(Allocator:)`/`Logger:` cutover (`Core/Mem/Mem.jet:351–368`), deleting the legacy shim, the Pillar-5-violating reserved `logger` key exception, and `L0506` spillover on non-allocator `#Context` blocks. | Compiler / Sema / Runtime | `Docs/Spec/spec.md:2108,4089,5390–5445,5660`, `Core/Mem/Mem.jet:351–368`, `Compiler/JetSema/` | Safety outranks everything (Design Priority 1); closes a live security bypass, a deadlock hazard, and a case-switch ontology bug. |
| **Wave 2** | **Delete usage-settled duals (one ballot batch):** Delete `#Task`, `#Defer`, `#States`, `#Protocol` (≤2 example files each, 0 in Core), optional call-site `^^name` (`spec.md:2645`), and `#SQL(Row) { ... }`. Separate `#Policy` (static tightening) from runtime callable wrappers (`policy { wrap(call) }`). | Owner ballots (batch) | `Compiler/Prelude/Markers.jet:34,826,878–905`, `Compiler/JetFoundation/Data/Syntax/Spellings.jet:155–176`, `CoreSurface.jet:458`, `Examples/Metaprogramming/Attributes/DSLBlocks.jet` | Highest surface reduction per unit of effort; eliminates 6+ parallel mechanisms. |
| **Wave 3** | **"The marker struct is the schema" (architectural root cause):** Make all 35 `MarkerHooks.jet` entries declare their real sites and arguments in their structs (`FX`: File/Module/Type/Trait/Block; `Target`: split axes or add `.Impl`; `Context`: open-key schema). Split `#On` (block `BuildCondition` vs. function compiler hook) and `#Local` (`!Send` type vs. reactive binding). Publish the hook API so Core holds zero private power, resolve `Target`/`Track`/`Shared`/`Job`/`HTML` name collisions, **then** extract domain markers to their true homes (`#Job` workspace runner to build/Jetpack layer; `#App.Job`/`JobQueue` unified). | Architecture + ballots | `Compiler/JetFoundation/Source/Policy/MarkerHooks.jet`, `Compiler/Prelude/Markers.jet`, `Compiler/JetSema/Source/Sema/MarkerRules.jet`, `Core/Jobs/Jobs.jet`, `Core/App/App.jet` | Solves the single root cause behind 8+ surface defects (Pareto architectural gain first, `AGENTS.md`). |
| **Wave 4** | **Unify parallel hierarchies & ladders:** (a) Route base Core APIs (`time.now()`, `files.*`, etc.) through `#Effect` providers with zero-cost host defaults (or drop providers) and delete `time.Clock`/`testing.fake_clock` duplicates; (b) align `#Layout(columnar)` vs. `Rows<T>`; (c) unify the 3 overflow spellings into one expression ⊂ block ⊂ function ladder; (d) fix `T? E!` unwritten `.Err` jump (`spec.md:2255`), `consume(x)` charging `!Unsafe` instead of `duty_drop`, and `context.print` `U64`/interpolation edge cases. | Core & Spec | `Core/Effects/Providers.jet`, `Core/Time/Time.jet:3236`, `Core/Testing/Testing.jet:284`, `Examples/LowLevel/LayoutColumnar.jet`, `Examples/LowLevel/FixedOverflowModes.jet`, `Docs/Spec/spec.md:2255,3249,5503` | Eliminates the second mental model across effects, layouts, and overflow. |
| **Wave 5** | **Generics, ownership, & grammar probes (ballots + targeted tests):** (a) Allow explicit `T??` via parametricity (suppress lift on optional targets, retire `E0309`); (b) settle copy-vs.-move asymmetry (`spec.md:2559` vs. `2650`), then unify take syntax onto `.move()`; (c) allow non-escaping lambdas to capture `Group` via the existing escape classifier; (d) probe `Emit<T>` in generic `Stream<T>` against `E0104`, `#As` against traits/partial-moves/lifts, `String` copy against `!Mem.Rc`, and `Derives.jet:13–16` vs. `spec.md:2806`; (e) address `jet fmt` normalizing toward ambiguous single-field `{w: 1}` records, 4-way method-attachment consolidation (`Type.method:` / `#Root`), and in-body `#X: (true)` encoding; (f) if `#Target(OS.*)` is ever retired into `#if #build.target.os`, verify top-level item `#if` first. | Ballots & tests | `Docs/Spec/spec.md:1290,1597,2005,2559–2707,2806,3226,5749`, `Compiler/Prelude/Derives.jet:13`, `Compiler/Prelude/Markers.jet:499,805` | Highest design sensitivity; cleanly built on top of Waves 0–4 once stale rules are gone. |
| **Keep (Gems)** | **Protect Jet's core puzzle gems:** `composition-laws.md` Laws 1–9 (noting Law 8's 4 compiler-form exemptions), Law 3 flow-binding algebra, disjoint `?`/`!` rails, colorless `task.group` (with settled cancel-on-failure/wait-on-ok + `TaskFailure` outside `Err`), `Describe` two-audience errors, `String` ¼-retention slice rule, and `Compiler/JetIR/Source/Timing.jet` `#Secret` constant-time verification. | Regression guards | `Docs/Spec/composition-laws.md`, `Docs/Spec/spec.md`, `Compiler/JetIR/Source/Timing.jet`, `Examples/Concurrency/GroupExits.jet` | Preserve Jet's highest-craft differentiators on O0/O1/O2. |

---

## Appendix: Peer-Review Adjudication Log

Independent adjudication of the cooperative and adversarial peer review against live `dev` sources:

### A. Accepted & Applied (All Independently Verified on Live `dev`)
- **Five factual corrections applied:**
  1. `Core/` contains **41** `impl Marker` structs (not 44; 3 hits were doc comments), of which 14 are `priv` internal check rules (27 user-typable).
  2. Expanded the hardcoded `#` form inventory to include `#Import`, `#Export` (`MarkerHooks.jet:18–20`), dead `#Default` (`DeclarationMarkers.jet:71`), `#!X` negation, and separated markers from staged forms/fact roots.
  3. `#Layout(columnar)` and `#Layout(c, align(N))` are **shipped** (`Examples/LowLevel/LayoutColumnar.jet`, `Spellings.jet:31`); reframed the defect as stale `spec.md:1740–1742` plus two live SoA mechanisms (`#Layout(columnar)` vs. `Rows<T>`).
  4. Corrected `#Through` analysis (`|` or-patterns cannot express `A -> { a(); b() }`, `B -> { b() }`) and dropped `#Through` as low-impact.
  5. Corrected `#Job` (Prelude `Job` is a workspace task runner checked by `Sema/Jobs.jet`, distinct from `Core/Jobs` runtime `JobQueue` and `Core/App`'s `#App.Job`/`#App.Every`) and `#HTML`/`#SQL` (`#HTML(Path)` is build host config; `#SQL(Row){}` is a hardcoded stdlib island per `DSLBlocks.jet:1–3`).
- **Two supporting-evidence errors fixed:** Removed the false "local binding MUST write `.move()`" row (replaced with the deeper `spec.md:2559/2702` vs. `2650` copy-vs.-move asymmetry) and removed the invalid `syntax-surface.jet:668` citation for `TaskFailure` (and dropped non-executable `syntax-surface.jet` from the authority list).
- **Two headline root causes & missed collisions integrated:** Added **"The marker struct is the schema"** (`MarkerHooks.jet` 35 hooks, `MarkerRules.jet:1701–1706` bypass), **two parallel effect hierarchies** (`Core/Time/Time.jet:3236` bypassing `Clock`; 3 clock-faking seams), the **one-letter case switch** (`logger:`/`Logger:`, `allocator:` legacy shim at `Core/Mem/Mem.jet:362–368` vs. `Allocator:`), `D-PARCAPTURE1=D` (`spec.md:5660`) contradicting the hidden closure lock + deadlock risk, `T??` parametricity + `E0309` `I4` drift, `Emit<T>` vs. `E0104` probe, `#As` coercion probes, 3 overflow spellings, 2 compile-time type branches, `#Policy` `.Tighten` vs. wrappers, `jet fmt` normalizing toward ambiguous records, `Target`/`Track`/`Shared` name collisions, `Group` via existing escape classifier, `Derives.jet:13–16` vs. `spec.md:2806` probe, dead registry rows, and Wave 0–5 root-cause sequencing.
- **Steel-manning accepted (cuts dropped):** Dropped recommendations to cut in-body marker placement (`philosophy.md:47–49`), hole tables `<>` (kept; fix Law 9 coverage instead), `#Doc` (two-audience split mirroring `Describe`), `task.group` exit behavior (ratified `G8.2` + Trio/Kotlin/Swift), `TaskFailure` family exclusion (prevents Kotlin `CancellationException` swallowing), `#Through`, `#Inline`, and `String` shared slices (added the exact `!Mem.Rc` probe instead).

### B. Modified / Partially Accepted
- **In-body `#X: value` markers:** Accepted the steel-man preserving flexible placement per `philosophy.md:47–49`, while retaining the narrowed critique of its awkward value encoding (`#X: true` vs. `#X: (true)`, `E0943`) in Wave 5.
- **`#Root` vs. external `Type.method:`:** Accepted Opus's point that `Type.method:` duplicates `impl Type {}` while `#Root` preserves free-call + UFCS duality, **but** retained the puzzle critique that four distinct method-attachment homes remain excessive—reframed as a 4-way method-home consolidation question in Wave 5 rather than singling out `#Root` alone.
- **Structural impl bounds & concrete-only trait arguments:** Accepted Opus's coherence and cold-compile-speed rationale (avoiding Rust's specialization swamp), moving them from "close gap" to documented coherence boundaries while keeping the concrete `Emit<T>` vs. `E0104` collision probe in Wave 5.

### C. Rejected With Evidence
- **Wave 2 recommendation "Delete `#Target(OS.*)` impl form in favor of `#if #build.target.os`":** **Rejected as a Wave 2 drop-in deletion.** On live `dev`, `#if #build.target.os == { ... }` is an expression/statement switch (`Docs/Spec/spec.md:1639`), whereas `#Target(OS.*)` gates top-level `impl` declarations across OS targets (`spec.md:1633`). Deleting `#Target(OS.*)` without first verifying top-level item `#if` support would cause a regression. Kept `#Target`'s real defect (three-axis overloading bypassing `Markers.jet:788`) in Wave 3, and moved item-level `#if` unification to Wave 5 as a prerequisite-gated ballot.
