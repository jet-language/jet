# Adversarial review: the greenfield language and its mechanisms

**Date:** 2026-11-24. **Subject:**
`Docs/Proposals/2026-11-24-greenfield-language.md`. **Method:** nine rounds.
Each round attacked every claimed strength, changed the design wherever an
attack landed, and attacked the result again. Rounds 1 to 4 covered the
five underlying ideas. Rounds 5 and 6 covered the specific mechanisms the
owner asked for after the first draft. Rounds 7 to 9 covered the second
catalog, which is organized by programming practice (proposal sections 2.9
to 2.20), and the corrections the check against Jet forced. The review
stopped when a round produced no new item and no new failed claim.

**2026-11-25 rounds.** Rounds 10 to 15 were added after the proposal was
rewritten into one review surface (summary, side-by-side proposals, full
language). Section numbers in rounds 1 to 9 refer to the proposal's
2026-11-24 layout, which no longer exists; the claims keep their numbers.
Round 10 corrects the Jet status of earlier items against code and Tower.
Round 11 records the items the proposal no longer carries. Rounds 12 to 14
review the new marker design, ownership and effects, performance, and the
language's internal cohesion. Round 15 reviews the rewrite of Part 3 as
a worked tour and corrects errors that rewrite exposed.

**Limits of this review.** The language does not exist, so no claim could be
checked with a runnable probe. Each claim is checked instead against published
evidence from the strongest existing systems, named below. A claim that can
only be settled by a measurement says which one, and its verdict is "holds
only within stated limits" until that measurement exists. Under AGENTS.md,
missing context is a failure, not a pass. Claims that rest only on prose are
marked as such.

## Round 1: the core claims

### C1. Values give memory safety with no GC and no lifetimes

- **Best existing solutions.** Rust (ownership and borrowing: proven at scale,
  but lifetimes are its main cost to learn). Swift (value types with
  copy-on-write; performance hides in implicit copies). Hylo (mutable value
  semantics with projections; Racordon et al., "Implementation Strategies for
  Mutable Value Semantics", JOT 2022; still a research language). Go and Java
  (a GC: simple, but with pauses and memory overhead).
- **Attacks.** (a) Graphs, parent pointers, observers and caches need shared
  references. (b) Value semantics copies large data. (c) C interop is built on
  pointers. (d) Closures that capture mutable state. (e) No project at scale
  has proven this model.
- **Fixes adopted.** (a) `Store`/`Handle` for relationships and `Shared(T)` for
  real sharing, both explicit. (b) Parameters pass by address, results are
  built in place, and data that owns heap memory is never copied implicitly
  (`copy x` is written). This removes Swift's hidden copy-on-write cost.
  (c) Pointers live only in `unsafe` blocks, wrapped by owning types.
  (d) A non-escaping closure captures through a projection; an escaping one
  captures by move or copy.
- **Verdict: holds only within stated limits.** Graph-heavy code pays one
  indirection and one generation check per handle access. Whether the model
  scales to a million-line codebase is unproven (Hylo has not shown it); this
  is the design's largest bet.

### C2. One effect mechanism replaces exceptions, async, DI, mocks, allocators and permissions

- **Best existing solutions.** Koka (row-typed effects, with handlers compiled
  by evidence passing: Xie and Leijen, "Generalized Evidence Passing for
  Effect Handlers", ICFP 2021). OCaml 5 (untyped effects on fibers, which ship
  in production). Jai (an implicit context struct: allocator, logger, temp
  storage). Java checked exceptions (the main lesson in signature burden).
- **Attacks.** (a) Performance: general handlers need continuations.
  (b) Complexity: multi-shot continuations are hard to teach and debug.
  (c) Signature burden, as with checked exceptions. (d) Dynamic scope makes
  readers ask where a handler came from. (e) A permission system that can be
  bypassed through dynamic scope is not a permission system.
- **Fixes adopted.** (a, b) User effects are interfaces whose handlers return
  normally, compiled to calls (direct and inlinable when the handler is known
  statically). Only the built-in failure and suspension effects transfer
  control, and nothing in the language is multi-shot. (c) Ambient effects stay
  out of signatures; authority effects appear only on public functions, and
  the formatter writes them; callbacks pass effects through without
  annotation. (d) `explain` and the debugger show which handler is in force at
  any call. (e) Only code holding an authority can install a handler for it,
  and only a narrower one.
- **Verdict: holds only within stated limits.** The claim that the call
  overhead is close to zero must be measured on a dispatch-heavy benchmark
  before it can be stated publicly. The restriction to handlers that return
  normally gives up user-defined generators and backtracking; the review
  judged those rare and covered by built-ins and libraries.

### C3. "Inferred, but written" removes annotation burden while keeping facts visible

- **Best existing solutions.** `goimports` (tool-maintained text in source).
  TypeScript declaration emit (inferred facts written, but into separate
  files). Rust (everything written by hand).
- **Attacks.** (a) A deep change rewrites signatures across many files.
  (b) Merge conflicts appear in tool-written lines. (c) Generated text in
  hand-written files confuses ownership.
- **Answers.** (a) That churn is the point: a public function newly touching
  the network is a change reviewers must see. (b) Lines are regenerated after
  a merge, so a conflict there is resolved by rerunning the formatter. (c) The
  rule covers only `uses`, `fails` and placement on public declarations, all
  coarse-grained.
- **Verdict: holds.**

### C4. `try` and the `edit`/`take` call-site words make local reasoning possible

- **Best existing solutions.** Zig and Swift (`try` at every call that can
  fail; Swift's `&` for inout arguments). Rust (`?` plus `&mut` at call
  sites). Go (explicit `if err != nil`: visible but verbose).
- **Attacks.** (a) Noise. (b) Exempting the receiver is inconsistent: a
  changed receiver goes unmarked. (c) Agents forget the words.
- **Answers.** (a) Each mark is one word, and only where something happens.
  (b) Swift made the same choice (an unmarked mutating method, a marked inout
  argument); the receiver must be a variable, so `let`-style bindings still
  rule it out. (c) The compiler inserts missing marks with a safe fix.
- **Verdict: holds.** The receiver exemption is a named, accepted cost.

### C5. Compile-time-checked literal prefixes and `cmd`

- **Best existing solutions.** JavaScript tagged templates (run at run time,
  not checked). Scala string interpolators. Rust `sqlx::query!` (checks SQL at
  compile time against a live database). Python `shlex` and `subprocess` with
  argument lists.
- **Attacks.** (a) User prefixes become custom syntax that agents cannot know.
  (b) Errors inside literals are hard to place. (c) `cmd` cannot copy bash:
  `cd`, globbing of holes, `&&`, environment changes. (d) Windows argument
  quoting.
- **Fixes adopted.** (a) A prefix's body must be the embedded language's own
  standard syntax, and each prefix ships with its grammar documentation in the
  primer index. (b) The prefix function reports byte offsets, which are mapped
  to source columns. (c) `cmd` deliberately knows only words, quotes, pipes and
  redirects, and control flow stays in the host language; `cd` and `env` are
  library calls. (d) The runtime quotes each argument by the Windows
  `CreateProcess` rules.
- **Verdict: holds.**

### C6. Run modes (preview, apply, undo, replay against a build, simulate)

- **Best existing solutions.** Terraform plan/apply (proven, but limited to
  resources that declare a plan). FoundationDB simulation testing (Will
  Wilson, Strange Loop 2014) and TigerBeetle's VOPR (deterministic
  simulation, but hand-built for one system). Twitter's Diffy (differential
  testing of services against recorded traffic). rr and Pernosco (record and
  replay below the language, but with no knowledge of effects). Nix and
  container overlays (filesystem copy-on-write).
- **Attacks.** (a) A network POST, a payment, or a launched program cannot be
  simulated. (b) A preview may differ from the real run, because time,
  randomness and the network change between them. (c) An undo journal grows
  without bound. (d) A run that diverges in effect order after any refactor
  makes replay against a build useless. (e) Recordings contain production
  data and secrets. (f) FFI calls bypass handlers.
- **Fixes adopted.** (a) Preview stops at the first effect that cannot be
  simulated and reports it as the next step; launched programs are simulated
  only inside an OS overlay sandbox (namespaces on Linux), and elsewhere the
  preview stops. (b) Apply commits the exact overlay the preview showed when
  the preview ran to completion; otherwise it reruns for real and stops to
  confirm at the same step. (c) The journal is bounded, and undo refuses when
  files changed afterwards. (d) Effects are matched by key (path, host plus
  route, query text) instead of position, and noisy fields are declared.
  (e) `Secret` values are redacted in recordings, and exporting a recording
  needs an explicit flag. (f) FFI calls are recorded at the call boundary; the
  foreign code's own effects are listed as unknown in the plan.
- **Verdict: holds only within stated limits.** Preview covers files and
  reads fully, and everything else only up to the first step that cannot be
  simulated. Simulation covers code whose effects go through handlers, not
  foreign code's own effects.

### C7. Comptime as the same language (generics, reflection, build)

- **Best existing solutions.** Zig `comptime` (types as values; its generics
  are duck-typed until instantiated, which gives late errors and weak editor
  support). Jai `#run` and `#insert`. Rust traits plus proc macros (strong
  checking, slow compiles, macro complexity). C++ concepts.
- **Attacks.** (a) Late, confusing errors in generic code. (b) Editors cannot
  analyse unconstrained generic bodies. (c) Compile-time code can make builds
  non-reproducible or reach the network.
- **Fixes adopted.** (a, b) A `where` constraint is checked at definition and
  feeds the editor; without one, errors show the chain of uses. (c) Compile
  time has authority only from named grants, and its output must be
  deterministic.
- **Verdict: holds.**

### C8. Layouts separate from types

- **Best existing solutions.** Jai's early SOA feature (removed: the hard
  cases were a whole-element reference and passing an element to a function).
  Zig `MultiArrayList` (a library type). ISPC (SoA as a language feature for
  SIMD). Unity's DOTS (archetype storage).
- **Attacks.** (a) A whole element of a struct-of-arrays is not contiguous, so
  `edit p: Particle` needs a gather and a scatter. (b) Layout decisions spread
  through generic code.
- **Fixes adopted.** (a) Passing a whole element to a non-generic editing
  function is a compile error, with fixes (pass the fields, or make the
  function generic over the container). Field-path access works with every
  layout. (b) Layout is a property of the container's type, so generic code
  receives it like any type parameter.
- **Verdict: holds only within stated limits.** That fix is exactly where
  Jai's first attempt broke. The design survives by refusing the hard case
  instead of hiding a cost.

### C9. Web placement inferred from effects, with partial failure visible

- **Best existing solutions.** Next.js server actions and React Server
  Components (placement by annotation). Electric Clojure (placement inferred).
  Links/Ur/Hop (tierless languages of the 2000s that never reached the
  mainstream). Waldo et al., "A Note on Distributed Computing" (1994): hiding
  the network fails.
- **Attacks.** (a) Waldo's argument: latency and partial failure must not be
  hidden. (b) Inferred placement surprises the reader. (c) Values that cannot
  be serialized cross the boundary. (d) Secrets leak to the client.
- **Fixes adopted.** (a) Crossing the boundary adds `fails net`, which the
  caller must handle with `try` or `or`. (b) The formatter writes placement on
  public functions (rule 1). (c) Values are serializable by construction;
  handles and resources are not, and crossing with them is a compile error.
  (d) `Secret(T)` cannot be encoded towards the client.
- **Verdict: holds only within stated limits.** Latency still is not visible
  in types; `explain` lists every crossing so that a reviewer sees them.

### C10. Immediate-mode UI over a retained renderer

- **Best existing solutions.** Dear ImGui (immediate mode: simple, ideal for
  tools, weak on accessibility and layout). React and Svelte (retained,
  reconciliation or compiled reactivity). SwiftUI and Jetpack Compose
  (declarative, positional identity plus keys).
- **Attacks.** (a) Accessibility, focus and IME need stable identity.
  (b) Rerunning the whole UI each frame wastes CPU and battery on the web.
  (c) Animations need state across frames.
- **Fixes adopted.** (a) Identity is the call site plus an optional key, the
  same model Compose uses. (b) A subtree is skipped when its inputs are
  unchanged, tested with version stamps on stores instead of deep equality.
  (c) Per-identity state slots, as Compose provides.
- **Verdict: holds only within stated limits.** The battery and CPU claim on
  the web needs measuring against Svelte on a large list.

### C11. Vendored source dependencies

- **Best existing solutions.** Go modules with `go mod vendor` (optional
  vendoring; most projects do not use it). Chromium and Google's monorepo
  (everything vendored, with heavy tooling). Cargo with `cargo-vet` (a lock
  plus shared audit records).
- **Attacks.** (a) Repository size grows with every dependency. (b) The same
  dependency is duplicated across projects. (c) Security updates must still
  be pulled into each repository.
- **Verdict: fails as the default.** Attacks (a) and (b) landed. The proposal
  keeps a lock plus fetch, keeps vendoring as an option, and keeps the part
  that mattered, which is reviewing the source diff on update (proposal,
  Part 4.2).

### C12. A beginner and an agent can learn it in minutes

- **Attacks.** (a) The `::`/`:=`/`=` declarations are rare in training data
  (only Jai and Odin use them), so agents will mix them up. (b) Effects and
  conventions are unfamiliar concepts. (c) "Faster than Python startup" with
  no cache is unproven.
- **Fixes adopted.** (a, b) The primer, near-miss diagnostics and automatic
  fixes. (c) The claim became a measured target with a named comparison.
- **Verdict: holds only within stated limits.** No language design guarantees
  that agents will prefer it. The metrics in the proposal's section 10 must
  be run on a real task corpus before any public claim.

## Round 2: items and attacks that round 1 surfaced

New items added: targets as sets of handlers, data files, `explain`, denial
of ambient effects, code-diff review on update, `Secret(T)`, validating
constructors for decoding.

### C13. Targets are sets of handlers

- **Best existing solutions.** Rust `no_std` (a crate attribute plus feature
  flags). Zig freestanding targets. Cloudflare Workers (capability bindings).
- **Attacks.** (a) A handler installed dynamically can't be checked at compile
  time. (b) Target-specific code needs conditional compilation anyway.
- **Answers.** (a) The check compares `main`'s inferred effects (after any
  handlers installed statically) with the target's set, so it is a static
  check. (b) Conditional code is ordinary compile-time `if` on the target
  value (phases).
- **Verdict: holds.**

### C14. Data files replace YAML, TOML and JSON

- **Best existing solutions.** Dhall (total and typed; adoption limited by
  unfamiliar syntax). CUE (constraints plus data). Nix (a Turing-complete
  configuration language, with the debugging cost that brings). JSON5 and
  TOML.
- **Attacks.** (a) Computation in configuration makes it hard to read.
  (b) Tools in other languages cannot read it.
- **Fixes adopted.** (a) A data file has no effects, and its evaluation is
  bounded by fuel. (b) `lang eval file --json` emits JSON for other tools.
- **Verdict: holds.**

### C15. Automatic equality, hashing, printing and codecs on every value

- **Attacks.** (a) Float NaN breaks equality. (b) Printing leaks secrets.
  (c) Decoding bypasses invariants.
- **Fixes adopted.** (a) Float fields use total ordering in derived
  equality, and the generated code says so. (b) `Secret` prints as redacted.
  (c) Validating constructors.
- **Verdict: holds.**

### C16. Libraries for every domain, first-party

- **Best existing solutions.** Python's standard library (broad, but "dead
  batteries" had to be removed; PEP 594). Go's standard library (narrow and
  excellent). .NET (broad and first-party, which carries a heavy runtime).
- **Attacks.** (a) A large standard library goes stale. (b) Binary size.
  (c) Uneven quality.
- **Fixes adopted.** Two tiers: a stable core plus first-party packages with
  their own cadence (a). Only reached code is compiled (b). One performance
  gate and one test bar for both tiers (c).
- **Verdict: holds only within stated limits.** It depends on staffing. The
  promise is coverage of every domain, not every library a domain wants.

## Round 3: domain sweep

Each domain in section 1 was checked for a common task the design makes
harder than its incumbent. Findings and fixes:

- **Scripts:** `cd` and environment changes in a pipeline are library calls,
  not shell syntax. Accepted.
- **Data analysis:** notebooks need re-execution of dependent cells; adopted
  as `#cell` markers in plain source, with the runner re-running only
  downstream cells (the Pluto.jl and marimo model).
- **GPU:** a kernel is a function whose only allowed effect is `gpu`; memory
  spaces and recursion are compile errors with reasons. **Holds only within
  stated limits** (it suits array workloads, not arbitrary code).
- **Embedded:** interrupt handlers need `#deny(alloc, suspend)`. Already
  covered by C2 and C13.
- **Games:** lockstep netcode needs bit-identical floats across platforms:
  strict IEEE, no contraction into fused multiply-add without an explicit
  `fma`, and correctly rounded math functions. Fast-math only inside an
  explicit region. **Holds**, at some cost to throughput, which is opt-out.
- **Backend:** service graphs need supervision; it is a library on structured
  concurrency. **Holds.**

## Round 4: closure of the first draft

A pass over all sixteen claims found no new item and no new failed claim.

## Round 5: the specific mechanisms

The owner asked for mechanisms on the level of Jai's implicit context in
every area. Each mechanism the second draft added was attacked here.

### C17. Key paths as values and as the address space of a value

- **Best existing solutions.** Swift `KeyPath` (typed, used by SwiftUI
  bindings and sorting). Lenses in Haskell and Scala (composable, but a
  library with a steep learning curve). JavaScript string paths in form and
  state libraries (untyped). Immer and JSON Patch (patches of paths, untyped).
- **Attacks.** (a) `.age` collides with enum-case shorthand. (b) A dynamic
  path costs a lookup per step. (c) Patches to large lists by index break
  when items move. (d) A path into private fields leaks them.
- **Fixes adopted.** (a) The expected type decides; when both a path and a
  case fit, it is an error. (b) Only static paths are key paths; a path from
  a string is a separate `DynPath` with a checked parse. (c) Lists get
  position-aware insert and remove patches, a library concern.
  (d) Paths respect visibility.
- **Verdict: holds only within stated limits** (list patches are library work).

### C18. Context frames for errors, logs, traces and profiles

- **Best existing solutions.** Rust's `anyhow::Context` (per call). Java's MDC
  and Go's `slog` with context attributes (logs only). OpenTelemetry context
  propagation (traces only). Zig's error return traces (where, not what).
- **Attacks.** (a) Cost on hot paths. (b) Secrets reach logs through frames.
  (c) Frames lost across task spawns.
- **Fixes adopted.** (a) One pointer push per frame, formatted lazily.
  (b) `Secret` values are redacted. (c) A spawned task inherits its parent's
  frames, as it inherits the rest of the context.
- **Verdict: holds.**

### C19. Safety classes on effects

- **Best existing solutions.** HTTP method semantics (RFC 9110, by
  convention only). Stripe-style idempotency keys (per API). MCP tool
  annotations such as `readOnlyHint` and `destructiveHint` (hand-written
  hints).
- **Attacks.** (a) The class of an operation does not bind a remote server:
  an API can change state on GET. (b) Sessions and metrics write during GET
  requests. (c) Libraries with custom operations.
- **Fixes adopted.** (a) Accepted and stated: classes describe what the
  program asks for, not what the server does. (b) Logging and metrics are
  ambient effects, so they do not raise a class. A deliberate write is
  `#allow(write_on_get, "reason")`. (c) A library declares classes for its
  own operations.
- **Verdict: holds only within stated limits.**

### C20. Policy handlers (retry, rate, timeout, budget)

- **Best existing solutions.** Polly in .NET and resilience4j in Java
  (libraries wrapping calls). Envoy and service meshes (outside the process).
- **Attacks.** (a) Retrying around a block multiplies latency invisibly.
  (b) Nested retries multiply attempts. (c) Memory budgets need allocator
  accounting everywhere.
- **Fixes adopted.** (a) `explain` lists the policies in force at each
  effect. (b) An inner retry inside an outer one is a compile
  error unless one sets `nested: .allow`. (c) The allocator is an effect
  handler, so the budget handler wraps it.
- **Verdict: holds.**

### C21. Interaction effects rendered by the host

- **Best existing solutions.** PowerShell's `ShouldProcess` and `-Confirm`.
  Click and Inquirer prompts (terminal only). GitHub Actions inputs.
- **Attacks.** (a) A program with no host hangs. (b) Agents need a protocol.
- **Fixes adopted.** (a) With no host, an `ask` fails at once with an error
  naming the flag that answers it. (b) The tool server (C24) carries the
  question as a structured request.
- **Verdict: holds.**

### C22. Type providers from local files

- **Best existing solutions.** F# type providers (powerful; network-backed
  providers hurt build reproducibility and editor speed). Rust `sqlx`
  (compile-time checks against a live database, with an offline cache mode
  added later). Code generators such as `openapi-generator` (a build step
  whose output drifts).
- **Attacks.** (a) Reproducibility. (b) Editor latency. (c) Huge files.
- **Fixes adopted.** (a) Local files only, read under a named grant, and part
  of the program's inputs. (b, c) Providers read headers and schemas, not
  whole datasets; `row_type` samples a bounded prefix.
- **Verdict: holds only within stated limits.**

### C23. Cross-run memo for scripts

- **Best existing solutions.** Make (timestamps), Snakemake and Dagster
  (declared inputs and outputs), Bazel (content keys and hermetic actions),
  joblib's `Memory` in Python (argument keys; misses file changes).
- **Attacks.** (a) A missed input gives a stale result. (b) Code changes must
  invalidate results, and per-definition identity is excluded. (c) The
  AGENTS.md rule that compile caches are off by default.
- **Fixes adopted.** (a) Inputs are recorded by the effect handlers, not
  declared, and functions that read the clock, randomness or the network
  cannot be marked. (b) The program's whole build identity is part of the
  key, which is coarse but correct. (c) This caches a user program's results
  at the user's explicit request; it is not a compiler cache.
- **Verdict: holds only within stated limits** (coarse invalidation).

### C24. Every program is a tool server

- **Best existing solutions.** Hand-written MCP servers. FastAPI's schema
  generation from type hints. OpenAPI-to-tool converters.
- **Attacks.** (a) Protocols change quickly. (b) Exposing functions that hold
  authority to an agent. (c) Prompt injection through tool results.
- **Fixes adopted.** (a) The protocol is one host adapter among several.
  (b) The server runs under explicit grants, and destructive tools preview
  first by default. (c) Out of the language's scope; the agent host owns it.
- **Verdict: holds only within stated limits.**

### C25. Power asserts

- **Best existing solutions.** Groovy and Spock power asserts. pytest's
  assertion rewriting. Rust's `pretty_assertions` (diffs only).
- **Attacks.** (a) Evaluating subexpressions twice repeats their effects.
  (b) Cost in release builds.
- **Fixes adopted.** (a) Values are captured as they are first evaluated.
  (b) Capture exists only in test builds.
- **Verdict: holds.**

### C26. Units through suffix literals

- **Best existing solutions.** F# units of measure (checked at compile time,
  erased at run time; proven). C++ `mp-units` (powerful, with heavy compile
  errors). Boost.Units.
- **Attacks.** (a) Generic code over units is complex. (b) Temperatures are
  affine, not linear. (c) Error messages.
- **Fixes adopted.** (a) Generic numeric code takes `Quantity($U)` as a plain
  type parameter. (b) Affine units are separate point types, as in
  `mp-units`. (c) Errors print units in source notation (`m/s`, not a type
  tree).
- **Verdict: holds only within stated limits.**

### C27. Export to Python and Node

- **Best existing solutions.** PyO3 and maturin, napi-rs, Cython, nanobind.
- **Attacks.** (a) Platform packaging. (b) Python's global interpreter lock
  and reference counting. (c) Moving large data across the boundary.
- **Fixes adopted.** (a) Follow maturin's proven wheel matrix. (b) The
  generated glue holds the lock only while converting values. (c) Buffers
  through Arrow or the buffer protocol, without a copy.
- **Verdict: holds only within stated limits** (packaging cost).

### C28. Live literals

- **Attacks.** (a) Literals folded into other constants or used at compile
  time cannot be patched in place. (b) A changed literal type.
- **Fixes adopted.** (a) The editor marks which literals can be patched; the
  rest fall back to hot reload. (b) A type change always falls back.
- **Verdict: holds only within stated limits.**

### C29. Trailing blocks and no mutable globals

- **Attacks on trailing blocks.** `return` inside the block is ambiguous.
  **Fix.** It returns from the enclosing function, and the block is inlined
  (Kotlin's rule). **Verdict: holds.**
- **Attacks on no mutable globals.** Interning tables, counters and
  singletons. **Fix.** They become context slots or stores. **Verdict: holds
  only within stated limits** (it is more ceremony for small programs).

## Round 6: closure

Round 6 rechecked everything against the Jet comparison and changed three
things:

- **UFCS was withdrawn** from the reopen list: Jet's ratified pipe (D-PIPE1=A)
  covers the chaining motive, and D-UFCS1's objection (two spellings for
  every call) holds.
- **The immediate-mode UI reopen was withdrawn.** Key-path observation
  (C17) serves the same need as Jet's D-REACT-REF1, and the choice depends
  on the stored-links reopen.
- **Typed holes and `??` on failure** were reclassified as Has
  (`cli.md:492-498`; the `??` sample cited in the proposal).

A final pass found no new item and no new failed claim, so the review of
the first catalog stopped there.

## Round 7: the second catalog

The owner asked for an exhaustive pass over programming practice. It had to
start from two ideas, the implicit context and metaprogramming in the
language itself, and judge each candidate as an engine programmer would.
About seventy candidates were drafted. Each was checked against Jet's syntax
registry (`Compiler/JetFoundation/Data/Syntax/Spellings.jet`, rendered in
`syntax-decisions.md:24-117`), the marker registry
(`Compiler/Prelude/Markers.jet`), `spec.md`, the core library reference,
the CLI reference and the Tower decisions. Twenty-two of them were already
in Jet and were moved to proposal section 2.19. Eighteen lost on merit and
are in section 2.20. The rest were attacked as follows.

**The check against Jet also caught two errors in the first catalog.**

- Units and suffix unit literals were called New. Jet has them:
  D-SHAPE-QUANTITY1=A and D-DIMENSION-OPEN1=D, with literals such as
  `500ms` and `12.50usd` (`syntax-decisions.md:1841-1856`). C26 still holds
  as a design claim, but its Jet status is now Has.
- The tool server was called New. Jet ratified a typed MCP SDK
  (D-MCP-SURFACE1=A) whose rejected option B was compiler-discovered tool
  markers. The proposal dropped its `#tool` marker, and the entry is now a
  Tweak.

Both are the kind of failure AGENTS.md calls missing context. The rest of
the "New" column was checked again in this round, and nothing else had to
change.

### C30. Fenced blocks

- **Best existing.** C++ lambdas called immediately, with explicit
  captures (`[&total, cart] { … }()`), which people already use for exactly
  this. Rust blocks give scope but no capture list.
- **Attacks.** (a) Noise. (b) A captured store handle reaches state the list
  does not name. (c) Nobody will maintain the lists.
- **Fixes.** (a, c) Fences are optional, and the formatter writes the list
  on request. (b) An optional `uses` clause narrows the fence's effects.
- **Verdict: holds.**

### C31. Shared-header variants

- **Best existing.** Ada records with discriminants and common components.
  TypeScript unions whose members share properties. The Rust idiom of a
  struct that holds a `kind` enum.
- **Attacks.** (a) A header field and a case field with the same name.
  (b) Interaction with a struct-of-arrays layout.
- **Fixes.** (a) It is a compile error. (b) Header fields become their own
  columns.
- **Verdict: holds.**

### C32. Lists that name their index type

- **Best existing.** Rust's `index_vec` and `typed-index-collections`
  crates, and the arenas in rust-analyzer (`la-arena`).
- **Attack.** Two lists that share an index type are not told apart.
- **Fix.** None short of branding each list instance, as GhostCell does,
  which was rejected as too heavy. The limit is stated.
- **Verdict: holds only within stated limits.**

### C33. "Considers every field" checks

- **Best existing.** Rust's exhaustive-destructuring idiom, and Go's
  `exhaustruct` linter.
- **Attack.** A read that does not really handle the field (`_ = p.x`)
  defeats the check.
- **Answer.** The check catches forgetting, not bad faith. A suspicious read
  like that is flagged.
- **Verdict: holds only within stated limits.**

### C34. Cleanup that runs only on failure

- **Best existing.** Zig's `errdefer`, and Go's named-error-result idiom.
- **Attack.** A failure that is recovered inside the block.
- **Answer.** Only an exit by failure or stop counts; a recovered failure
  does not.
- **Verdict: holds.**

### C35. Transient and permanent failures

- **Attack.** The same error type is transient or permanent depending on
  its value (HTTP 429 against 404). **This attack landed.**
- **Fix.** Classification became a method on the value.
- **Verdict: holds.**

### C36. Errors with two audiences

- **Best existing.** RFC 9457 problem details, which separate `title` from
  `detail`, and framework exception filters.
- **Attacks.** (a) A secret interpolated into the public text.
  (b) Translation.
- **Fixes.** (a) Secret and personal fields are refused in public text
  while compiling. (b) Public text goes through the translation layer.
- **Verdict: holds.**

### C37. Transactions refuse effects they cannot take back

- **Attacks.** (a) Logging inside a transaction. (b) Idempotent reads of
  other services. (c) Foreign code that cannot be classified.
- **Fixes.** (a) Ambient effects are exempt. (b) They are allowed.
  (c) Foreign code counts as destructive unless allowed with a reason.
- **Verdict: holds.**

### C38. Working directory and environment as context keys

- **Attack.** A C library that opens a relative path itself.
- **Fix.** Paths are resolved at the boundary, and child processes inherit
  the context. A library's own relative opens are a stated limit.
- **Verdict: holds only within stated limits.**

### C39. No push/pop pairs in standard APIs

- **Attack.** GPU command recording.
- **Answer.** Command buffers are recorded values, not push/pop state.
- **Verdict: holds.**

### C40. Undo groups over typed patches

- **Attacks.** (a) Undo while several people edit at once. (b) The memory
  of a long history.
- **Fixes.** (a) This needs merging (OT or CRDT) and is a stated limit.
  (b) The history is bounded.
- **Verdict: holds only within stated limits.**

### C41. Splittable randomness

- **Best existing.** JAX's PRNG keys, Java's `SplittableRandom`, NumPy's
  `SeedSequence`.
- **Attack.** The statistical quality of keyed streams.
- **Answer.** Counter-based generators such as Philox pass BigCrush.
- **Verdict: holds.**

### C42. Queries as data

- **Best existing.** C# LINQ (`IQueryable`), Swift `#Predicate`, Polars
  expressions, SQLAlchemy Core, Diesel.
- **Attacks.**
  - (a) LINQ's best-known pain: a query the provider cannot translate fails
    at run time. **This attack landed** on the first draft.
  - (b) Meanings that differ between the language and SQL: three-valued
    NULL logic, collation, overflow.
  - (c) Hidden cost.
  - (d) Captured local variables.
- **Fixes.**
  - (a) Each receiver type declares the nodes it can translate, so the
    failure moves to compile time.
  - (b) Translation keeps the language's meaning (`IS NOT DISTINCT FROM`,
    explicit collation), and anything it cannot keep is a compile error.
  - (c) `explain` prints the SQL.
  - (d) Captured locals become bound parameters.
- **Item added.** Projections (`select(.id, .email)`) were added, because
  queries without them still load whole rows.
- **Verdict: holds only within stated limits** (the closed subset).

### C43. Asset folders as types

- **Attacks.** (a) Build reproducibility. (b) Huge trees. (c) Mods loaded
  at run time.
- **Fixes.** (a) The files are build inputs. (b) Only headers are read, and
  the index is built once per build. (c) Run-time loading keeps its own API.
- **Verdict: holds only within stated limits.**

### C44. Grammar literals

- **Best existing.** pest, nom, ANTLR, tree-sitter, Ohm.
- **Attacks.** (a) Printing is not unique once whitespace and comments
  matter. (b) Error recovery is hard; tree-sitter shows how hard. (c) The
  memory cost of packrat parsing.
- **Fixes.** (a) A lossless parse mode keeps trivia. (b) Recovery is a
  stated limit. (c) Grammars that need no lookahead memo skip the memo.
- **Verdict: holds only within stated limits.**

### C45. Relocatable data

- **Best existing.** rkyv with `bytecheck`, FlatBuffers, Cap'n Proto, Jai's
  relative pointers, Unreal's cooked assets.
- **Attacks.** (a) Untrusted files. (b) Byte order and alignment.
  (c) Writing to mapped data.
- **Fixes.** (a) A bounded linear check on open. (b) A fixed little-endian
  format with explicit alignment. (c) Mapped data is read only.
- **Verdict: holds only within stated limits.**

### C46. Double-buffered state

- **Attack.** Scattered writes in a parallel step still race. **This attack
  landed.**
- **Fix.** A parallel step may write only its own element. Scatter needs a
  reduction.
- **Verdict: holds only within stated limits** (double the memory).

### C47. Layer rules

- **Attacks.** (a) Callbacks that point up a layer. (b) Tests.
- **Fixes.** (a) The lower layer declares an interface and the upper one
  implements it, which is allowed. (b) Test files are exempt.
- **Verdict: holds.**

### C48. Typed links

- **Attack.** Links to outside sites, and routes made at run time.
- **Answer.** Those stay text.
- **Verdict: holds.**

### C49. Swapped arguments

- **Best existing.** Swift's labels by default, Python's keyword-only
  parameters, IntelliJ's parameter hints.
- **Attack.** The first draft required labels on every adjacent same-type
  pair. That fires on `pow(x, 2)`, `atan2(y, x)` and `max(a, b)`. **This
  attack landed, and the claim failed as drafted.**
- **Redesign.** It is an error only when an argument's name is the name of a
  different same-typed parameter. Authors who want labels have label-only
  parameters, which Jet already has (S61).
- **Consequence.** The item moved from Reopen to a small New item.
- **Verdict after the redesign: holds.**

### C50. Loop sections

- **Attack.** Confusion with Python's `for … else`, which runs when the
  loop did not `break`.
- **Fix.** The names `between` and `none` say what they do. There is no
  `else`.
- **Verdict: holds.**

### C51. Parentheses when mixing `&&` and `||`

- **Attack.** Noise.
- **Answer.** The formatter adds them.
- **Verdict: holds.**

### C52. Interpolation that keeps indentation

- **Attack.** A hole in the middle of a line.
- **Fix.** Use the line's leading indentation.
- **Verdict: holds.**

### C53. Durable functions

- **Best existing.** Temporal, Azure Durable Functions, Restate, DBOS
  (workflows stored in Postgres), AWS Step Functions.
- **Attacks.**
  - (a) Code between effects must be deterministic.
  - (b) Deploying while a run is in flight.
  - (c) The journal grows in loops.
  - (d) The cost of a write per effect.
- **Fixes.**
  - (a) Time and randomness are effects, so they are journalled.
  - (b) A run is keyed by build identity, with explicit version branches as
    Temporal does.
  - (c) `restart_with(state)`.
  - (d) DBOS shows the cost is acceptable for workflow steps. It is opt-in
    per function.
- **Verdict: holds only within stated limits.**

### C54. Idempotency keys

- **Attack.** The key is lost if the client crashes.
- **Fix.** It is journalled inside jobs and durable functions.
- **Verdict: holds only within stated limits.**

### C55. Peripherals handed out once

- **Best existing.** Rust's PAC `Peripherals::take()`, Embassy.
- **Attack.** Pins chosen from configuration at run time.
- **Answer.** A run-time take covers that case.
- **Verdict: holds only within stated limits.**

### C56. Widget identity from the call site

- **Best existing.** Jetpack Compose's positional memoization, which keys
  state by call site and group: this is the proven precedent. Dear ImGui's
  ID stack. React's rule about hook order.
- **Attack.** A loop over items without keys.
- **Fix.** Fall back to the index and warn.
- **Verdict: holds.**

### C57. Tensor shapes while compiling

- **Best existing.** jaxtyping, Dex, Hasktorch.
- **Attack.** Shape arithmetic needs a solver.
- **Fix.** Equalities and constants are checked while compiling; arithmetic
  is checked at the boundary.
- **Verdict: holds only within stated limits.**

### C58. Context reads shown at the boundary

- **Verdict: holds.** It is a compile-time fact only.

### The rejections, attacked too

Each rejection in section 2.20 was attacked from the other side.

- **R3 (tenant in the context).** Rails' `acts_as_tenant` and Django
  middleware are popular. But a policy-scoped store value gives the same
  convenience with one passed value, and it fails closed. The rejection
  holds.
- **R13 (records polymorphic in their rows).** TypeScript shows that
  structural typing is loved on the web. The rejection holds within this
  design, because key paths and projections (C42) cover the web uses, at
  some cost in flexibility. The cost is stated.
- **R1 and R2.** These are Jet owner rulings and stand.
- **The other rejections.** Nothing landed against them.

## Round 8: second-order effects

This round checked how the new items combine.

- **Durable functions with interaction effects.** Approval steps that wait
  for a person fall out with nothing new (an `ask` inside a durable
  function). This was added to C53.
- **Relocatable data with index-typed lists.** Offsets inside a relocatable
  file can be typed indices, so the two compose with nothing new.
- **Fences with effects.** The narrowing `uses` clause was added (C30).
- **Queries with key paths.** Projections were added (C42).
- **Undo groups with transactions.** Both refuse effects they cannot take
  back. One rule (C37) serves both.

One item was added (projections) and no claim failed.

## Round 9: closure

A final pass over C30 to C58 and the rejection list found no new item and no
new failed claim. The review stopped.

## Verdicts

| Claim | Verdict | Remaining gap |
|---|---|---|
| C1 Values | holds within limits | scale of adoption unproven; handle indirection cost |
| C2 Effects | holds within limits | dispatch overhead must be measured |
| C3 Inferred but written | holds | none |
| C4 Call-site words | holds | the receiver exemption, accepted |
| C5 Literal prefixes and `cmd` | holds | none |
| C6 Run modes | holds within limits | effects that cannot be simulated; foreign code |
| C7 Comptime | holds | none |
| C8 Layouts | holds within limits | refuses whole-element edits through SoA |
| C9 Web placement | holds within limits | latency not in types |
| C10 UI | holds within limits | measure CPU against Svelte |
| C11 Vendoring by default | **fails** | dropped; code-diff review kept |
| C12 Learnable by agents | holds within limits | needs agent metrics on a corpus |
| C13 Targets as handlers | holds | none |
| C14 Data files | holds | none |
| C15 Automatic derivation | holds | none |
| C16 Libraries | holds within limits | depends on staffing |
| C17 Key paths | holds within limits | list patches are library work |
| C18 Context frames | holds | none |
| C19 Safety classes | holds within limits | remote servers can break the class |
| C20 Policy handlers | holds | none |
| C21 Interaction effects | holds | none |
| C22 Type providers | holds within limits | local files only |
| C23 Cross-run memo | holds within limits | coarse invalidation on code changes |
| C24 Tool server | holds within limits | protocol churn; agent-side injection; Jet status corrected to Tweak (D-MCP-SURFACE1=A) |
| C25 Power asserts | holds | none |
| C26 Units | holds within limits | generic unit code; Jet status corrected to Has (D-SHAPE-QUANTITY1=A) |
| C27 Python/Node export | holds within limits | packaging cost |
| C28 Live literals | holds within limits | folded literals fall back |
| C29 Trailing blocks / no globals | holds; within limits | ceremony for small programs |
| C30 Fenced blocks | holds | none |
| C31 Shared-header variants | holds | none |
| C32 Index-typed lists | holds within limits | two lists sharing an index type |
| C33 Every-field checks | holds within limits | catches forgetting, not bad faith |
| C34 Failure-only cleanup | holds | none |
| C35 Transient failures | holds | redesigned: per value, not per type |
| C36 Two-audience errors | holds | none |
| C37 Transactions refuse unrepeatable effects | holds | none |
| C38 Directory and environment in context | holds within limits | C libraries' own relative paths |
| C39 No push/pop APIs | holds | none |
| C40 Undo groups | holds within limits | multi-user undo needs merging |
| C41 Splittable randomness | holds | none |
| C42 Queries as data | holds within limits | closed translatable subset; projections added |
| C43 Asset folders as types | holds within limits | run-time loading keeps its own API |
| C44 Grammar literals | holds within limits | error recovery quality |
| C45 Relocatable data | holds within limits | no handles or closures; layout changes need migrations |
| C46 Double-buffered state | holds within limits | double memory; own-element writes only |
| C47 Layer rules | holds | none |
| C48 Typed links | holds | none |
| C49 Swapped arguments | **failed as drafted**; holds after redesign | narrowed to crossed names |
| C50 Loop sections | holds | none |
| C51 Parentheses for `&&`/`\|\|` | holds | none |
| C52 Indentation-keeping holes | holds | none |
| C53 Durable functions | holds within limits | in-flight deploys need version branches |
| C54 Idempotency keys | holds within limits | in-memory keys lost on crash |
| C55 Peripherals handed out once | holds within limits | run-time pin choice |
| C56 Widget identity | holds | none |
| C57 Tensor shapes | holds within limits | shape arithmetic checked at run time |
| C58 Context reads shown | holds | none |

Every gap above that applies to Jet was recorded in the proposal's
2026-11-24 Part 4; after the 2026-11-25 rewrite, the live items are the
proposals of its Part 2 (see rounds 10 and 11). No card or ballot was filed:
under AGENTS.md that is the orchestrator's job, after the owner's review.

## Round 10 (2026-11-25): Jet status, verified against code and Tower

Every item the proposal had called **New** was checked against the dev
branch's `Compiler/`, `Core/` and `Examples/`, and against the Tower board's
live and historical cards and decisions. Seventeen were already in Jet:

| Item | Evidence | State |
|---|---|---|
| Failure-only cleanup | D-DEFER-FAIL1=A (`scope.on_fail`); #4201 done | ratified; **missing from dev code** (no `on_fail` in `Core/`, `Compiler/`, `Examples/`) |
| Parentheses for mixed `&&`/`\|\|` | #3725 done | built |
| Context reads per function | #6823 done (`jet inspect choices`) | built |
| Index-typed lists | D-ARRAY-INDEX1=A (`[Node#NodeIX]`) | ratified |
| Relocatable data | D-JAI-LAYOUT1=A (`Rel<T, I32>` through `mem.Image`); #6520 planning | ratified, planned |
| Transactions with an outbox | #6825 done; D-JOB-STORE1; `#Transact` file effects are E0746 | built |
| Idempotency and retry | D-SERVICE-DELIVERY1=D (typed key, dead letters, `Ambiguous`) | ratified |
| Durable functions | D-SERVICE-WORKFLOW1=D; #1150 done | ratified, built |
| Typed links to endpoints | D-ENDPOINT-SHAPE1=A; #6865 planning | ratified, planned |
| Peripherals handed out once | D-HW-DECLARE1=A ("reused pins fail to compile"); #6518 planning | ratified, planned |
| Type providers | D-DX-LOADERS1=A; #6862 planning | ratified, planned |
| Foreign code in its own process | D-FFI-PLACE1=A (`foreign:` field) | ratified |
| Export to Python and Node | D-LIB-EXPORT1=C, D-ADOPT-PUB1=A; #1345 done | ratified, built before the self-hosting port |
| Recordings as fixtures | D-RECORD-SPELL1=D (`jet prove --save`) | ratified |
| Near-miss teaching for foreign words | D-FOREIGN-TEACH1=B, D-TEACH-RECONCILE1=A | ratified |
| Arena evacuation | D-CONTEXT1=A ("what leaves moves out") | ratified |
| Queries as data on tables | D-DB-TABLE1=A (`query()` with field-comparison filters) | ratified |

Three further corrections:

- **Literal prefixes.** D-UNIFYLIT1=A replaced `sql"…"`-style prefixes with
  typed heads (`Type{"…"}`), and unit suffixes resolve through
  `#UnitFamily` members in scope (`Compiler/JetFoundation/Data/Syntax/Predicates.jet:4-14`).
  Jet already has library-defined literals; the proposal no longer lists
  them as a gap.
- **Wrapping.** Jet has user-declared wrappers: `policy name(…) { wrap(call) { … } }`
  applied by `#Policy(…)` or `apply(…)`
  (`Examples/Basics/Functions/CallablePolicies.jet`). The proposal's P2 now
  folds that into the marker system instead of claiming it is missing.
- **Most keywords are already markers.** Test, Job, Transact, Todo, Unsafe,
  Impure, Context and State are capitalized marker spellings in the registry;
  the remaining contextual keywords are the clause sublanguages P1 targets
  (`PackageFiles.jet:417-492`).

**Defect to record.** `scope.on_fail` belongs on the area of #4201: the
card is done and its golden was met before the self-hosting port, but the
guard does not exist on dev. Under AGENTS.md this is a criterion on the
owning card, filed by the orchestrator.

## Round 11 (2026-11-25): items the proposal no longer carries

The proposal lists no rejected items, so they are recorded here.

| Item | Why it left the proposal |
|---|---|
| Reopen trailing blocks (D-TRAILBLOCK2) | Block markers (`#Defer`, `#Tasks`, `#Frame`, `#Policy`, `#Context`) cover scoped behaviour without trailing blocks; control flow stays grammar. The language keeps Jet's `fn() { }` arguments. |
| Reopen call-site marks (D-CALLSITE-MARK2) | The owner chose `^`/`^^` in signatures only, matching Jet. |
| Inferred facts written by the formatter, as a Jet change | D-HONEST-SIG2 and D-FAIL-VISIBLE1 show the facts through views and allow required marks by policy. The language keeps written public rows; for Jet only P36 (the failure-mark default) remains. |
| Loop sections `between`/`none` | They needed trailing-block clause labels; D-ITER-SEPARATOR1's demanded separators and #6882's intersperse cover the job. |
| Immediate-mode widget identity | Jet's UI model was not checked in this session; no proposal without evidence. |
| Every program as an MCP tool server by compiler discovery | D-MCP-SURFACE1=A rejected compiler-discovered tool markers; P4 reaches the same goal through an explicit `Boundary` value. |
| Data files replacing configuration formats | Jet's project and package files are Jet already (#6368 done); a general rule was not verified. |
| Cells in plain source | D-NOTEBOOK-DOC1=D chose a `.jetnb` container. |
| Startup target | Covered by the performance gate and #6759. |
| User-defined literal heads | Present: typed heads and `#run fn` literal hooks (`Spellings.jet:35`, `:77`). |
| Deprecation that carries its fix | Present for inlinable functions: `#Deprecated(inline: true)` (`Compiler/Prelude/Markers.jet`). |
| Implicit failure propagation as the top reopen | Lowered to P36: Jet's tools already show each failure point. |
| Earlier rejected options R1 to R18 | Unchanged; see rounds 1 to 9. |

## Round 12 (2026-11-25): markers with full power, and the closed grammar

### C59. A closed grammar with an open vocabulary lets any tool parse any program

- **Best existing solutions.** Swift macros: typed, sandboxed, with attached
  roles (peer, member, accessor, and function bodies since SE-0415) and the
  expanded source shown in the editor. Rust procedural macros: arbitrary
  token streams, the most expressive and the hardest for tools. Zig and Jai:
  compile-time execution with no syntax extension; Jai's `#insert` and
  `#modify` edit code. Lisp and Racket: full syntax extension.
- **Attack.** Parsing without libraries is not understanding: a marker's
  meaning still needs its library to type-check. Rust and Lisp do more: they
  admit new syntax inside a macro call, which this design refuses
  (D-READERMACRO1 agrees for Jet). Clause vocabularies as values read worse
  than grammar: `#States: {Closed: [.Open]}` is less direct than
  `state { Closed -> Open }`.
- **Check.** Jet's registry already fixes the grammar and expresses DSL
  blocks inside it (`Examples/Metaprogramming/Attributes/DSLBlocks.jet`:
  "third-party markers cannot extend the grammar").
- **Verdict.** Holds within limits: parse and format without libraries;
  meaning needs them. The readability cost of value-shaped clauses is real
  and named in P1; the formatter can align transition records.

### C60. Full marker power, including rewrite, can be made auditable

- **Best existing solutions.** Swift macros (expansion visible, sandboxed,
  roles declared up front). Kotlin compiler plugins and KSP (generation
  without rewrite). Scala 3 inline and macros (typed trees). Jet's own
  ladder: `expand -[]>`, meta effects, `meta.allow_rewrite` (E3514), deny
  rows (E0777).
- **Attack.** (a) A rewrite marker can still break local reasoning: the
  body a reader sees is not the body that runs. (b) Generated code can fail
  in ways the user cannot fix. (c) A wrap marker hides control flow: a retry
  runs the body several times. (d) Expansion costs compile time.
- **Engineering.** (a) The `source` lens prints the body that runs, the
  debugger steps it, and the root must grant rewrite per package. (b) Each
  failure is reported at the marker with the generated line shown. (c) The
  wrap method's effect row joins the function's row, so a retry policy that
  sleeps shows `Clock`; the marker name is in the source. (d) Expansion is
  part of the measured cold compile.
- **Check.** Jet's `jet expand` lenses (`Compiler/JetCLI/Source/CLI/Expand.jet:34-43`)
  show facts, not generated source, so the source lens is a real gap.
- **Verdict.** Holds within limits: a reader must still check which
  packages hold rewrite grants; `lang explain --grants` lists them.

### C61. Effects are their provider traits (P3)

- **Best existing solutions.** Koka and Effekt (effects are interfaces,
  handlers are values); Unison abilities; Jet's split between effect names
  (D-EFFTYPE-KERNEL1, D-EFFECT-PKGLEAF1) and provider traits
  (D-CORE-PROVIDER1).
- **Attack.** Some effects have no single provider: `Net` covers sockets,
  HTTP and DNS, each with its own provider. Merging could force one huge
  trait.
- **Engineering.** A root effect is a trait with sub-traits; each leaf is a
  provider. Subsumption is trait inheritance, which is D-EFFTREE1's rule.
- **Verdict.** Holds.

## Round 13 (2026-11-25): ownership, effects and performance

### C62. Nothing is unexpressible under the ownership model

- **Best existing solutions.** Rust: references stored in structs with named
  lifetimes, so a zero-copy parser can return a borrowed tree up the stack
  and store it in a longer-lived struct. Hylo (mutable value semantics,
  projections) and Swift (`~Escapable` with lifetime dependencies, SE-0446)
  take the second-class route this design takes. C and Zig: anything, with
  no checks.
- **Attack.** As an absolute, the claim fails: intrusive lists over raw
  pointers cannot be written safely, and a long-lived struct cannot hold
  views into a buffer it does not own.
- **Engineering.** The proposal's table states each pattern's mechanism and
  its cost. Views can be returned from the function that received the source
  (`#ViewOf`), which covers parsers returning borrowed trees; long-lived
  storage keeps spans and remakes views for one add each.
- **Verdict.** Holds within stated limits: everything is expressible
  safely, at the costs in the table; zero-overhead intrusive structures need
  `#Unsafe`.

### C63. Every pointer is `noalias`

- **Attack.** `Cell`, `Shared` guards and `Atomic` contents can be reached
  through two paths, as Rust's `UnsafeCell` can.
- **Verdict.** Holds outside those interiors, which are explicit types; the
  proposal now says so.

### C64. Atomic reference counts only when a value crosses a task

- **Attack.** Knowing that a particular value never crosses needs
  whole-program escape analysis. A per-type decision is simpler but makes
  every count of a type atomic once one value of it is sent.
- **Verdict.** Holds within limits: per type by default, per allocation site
  where escape analysis proves it.

### C65. Handler calls cost nothing when the handler is known

- **Best existing solutions.** Koka's evidence passing (Xie and Leijen,
  2021), Effekt's capability passing, OCaml 5's dynamic handlers with fibers.
- **Attack.** A handler chosen at run time (from configuration) is not known.
  Specializing each function per handler grows code.
- **Verdict.** Holds within limits: one indirect call when unknown; code
  growth is bounded by specializing only where the handler is fixed.

### C66. No function colouring

- **Best existing solutions.** Go goroutines, Java virtual threads, OCaml 5.
- **Attack.** Stacks cost memory per task; foreign calls need a big stack;
  Wasm cannot switch stacks, so the state-machine transform returns there and
  costs code size.
- **Verdict.** Holds within limits: the source never shows colour; the cost
  moves to stack memory or, on Wasm, code size.

### C67. The design meets or beats hand-optimized machine code

- **Attack.** There is no implementation and no measurement. Hand-written
  code can always match a compiler given enough time.
- **Engineering.** The proposal states the claim as a target, defines "beat"
  as "for the same engineering time", lists the remaining costs with their
  mitigations, and keeps intrinsics and inline assembly as the last step.
- **Verdict.** Unproven; holds only as a design argument until paired cells
  against an assembly reference exist for each mechanism.

## Round 14 (2026-11-25): internal cohesion

Each check asks whether one spelling has one meaning and one meaning one
spelling.

| Check | Finding | Resolution |
|---|---|---|
| `->` has four uses (arm, result, computed field, yielding loop) | all read as "produces"; Jet has the same four | kept, named |
| `.name` is an enum case and a key path | both resolve by expected type; a generic expected type is ambiguous | an error asks for the qualified form |
| `#` covers markers, compile-time forms and template paste | all are compile-time | kept |
| `?` after a type and after a call | both mean absence or failure | kept |
| Block markers (`#Context`, `#Defer`, `#OnFail`, `#Transact`, `#Tasks`, `#Frame`, `#Policy`, `#Unsafe`) | all mean "run this block under X"; `#Defer` schedules instead of wrapping | kept; `#Defer` documented as a statement marker |
| Struct update spelled `..` and `...` in two places | inconsistent in the draft | fixed: `...base`, matching Jet's D-STRUCT-UPDATE1 |
| Cost denial as `#Deny(…)` and as `!E` in a row | two spellings in the draft | fixed: `!E` in a row only |
| `#Cli` beside Jet's acronym rule | inconsistent in the draft | fixed: `#CLI`, `#HTTP` |
| Range types and `Distinct<T>` with `#Check` | two ways to say "an `Int` with a rule" | left open in the proposal (3.18) |
| `spawn` detached and inside `#Tasks` | two modes | kept; detached needs an explicit argument and moved values |

The rewritten proposal was then re-read for the owner's content rules: no
chronology in the proposal, no rejected items, no item Jet already has
listed as a proposal, no duplicate entries. Items Jet has appear only in the
syntax table and in Part 1's verification note.

### Verdicts, rounds 10 to 14

| Claim | Verdict | Remaining gap |
|---|---|---|
| C59 Closed grammar, open vocabulary | holds within limits | meaning needs the library; value-shaped clauses read less directly |
| C60 Auditable full marker power | holds within limits | readers must check rewrite grants |
| C61 Effects are provider traits | holds | none |
| C62 Nothing unexpressible | holds within stated limits | intrusive raw structures need `#Unsafe` |
| C63 `noalias` everywhere | holds within limits | `Cell`, `Shared`, `Atomic` interiors |
| C64 Atomic counts only across tasks | holds within limits | per-type by default |
| C65 Free handler calls when known | holds within limits | one indirect call when unknown |
| C66 No colouring | holds within limits | stack memory, or code size on Wasm |
| C67 Beats hand-optimized code | unproven | paired cells per mechanism |

## Round 15 (2026-11-25): the rewrite of Part 3 as a worked tour

The owner asked for Part 3 to show the language in use, to explain
ownership, key paths and shared enum fields by example, and to say whether
copying Jet's syntax was a choice or a shortcut. Rewriting Part 3 that way
exposed errors in the previous version and added claims, reviewed here.

### Corrections to the previous version

| Error | Evidence | Fix |
|---|---|---|
| Marks written on the parameter name (`^p: Path`) and called "same as Jet" | Jet puts the mark on the type: `p: ^T` (`Compiler/JetFoundation/Data/Syntax/Spellings.jet:73`; `Examples/Apps/Game/ResourceSchedule/run.jet:7`) | the language now uses `p: ^T`, which also matches function types `fn(^T)` |
| `Sql{…}`, `Fs.Read`, `Db.Read` called "same as Jet" | Jet spells acronyms in capitals: `SQL{` (83 uses in `Examples/` and `Core/`), `FS.Read`, `DB.Read` | spellings corrected in the language and in Part 2's "Jet today" text |
| Jet's absence literal given as `null` | the lexer token `LIT_NULL` is spelled `None` (`CoreSurface.jet:463`) | the row now says `None` |
| `1..=10` used for inclusive ranges | Jet's `..` is inclusive and `..<` exclusive (`MathLayout.jet:417-422`) | the language takes Jet's spelling |
| P1 missed three lexer words | the lexer also reserves `it`, `yield` and `extern` (`Compiler/JetLexer/Data/Lexer/Keywords.jet`) | P1's second tier now covers `yield`, `it`, `task` and `extern rust` |
| Clause markers written as `#States: {…}` | no other marker takes its argument after a colon | now `#States({…})`, `#Protocol([…])`, `#Migration(from:, steps:)`; the example under C59 shows the old form |
| Rows of `main` omitted printing | public rows must be complete | `main` now lists `Console` |

### C68. Generators are the `Emit` effect

- **Best existing solutions.** Koka and Effekt express generators as an
  effect with a handler; OCaml 5 builds them from effects and fibers;
  Python, C# and Jet (`yield` in a `Stream<T>` function,
  `Examples/Collections/Iterators/Generators.jet`) compile a generator
  function into a state machine.
- **Attack.** On native targets, suspension means a stack per active
  generator, which costs more memory than a state machine for small
  generators. Recursive emitters (a tree walk) are where the effect form is
  simpler; flat ones gain nothing.
- **Engineering.** The compiler lowers an emitter whose suspension points
  are not inside recursion into a state machine, as it already does for
  WebAssembly; only recursive emitters get a stack.
- **Verdict.** Holds within limits: a recursive emitter costs one small
  stack.

### C69. `#View` structs replace lifetime names

- **Best existing solutions.** Rust stores references in structs with named
  lifetimes, including references from several sources with different
  lifetimes. Swift's non-escaping types with lifetime dependencies
  (SE-0446) take the same second-class route as this design.
- **Attack.** A struct holding views from two sources that die at different
  times cannot say which field depends on which without something like a
  lifetime name.
- **Engineering.** `#ViewOf(param)` on a field names its source, just as on
  a function result; the common one-source case needs nothing.
- **Verdict.** Holds within limits: the two-source case needs
  `#ViewOf` per field, which is a lifetime name in all but spelling; it is
  rare.

### C70. A lock cannot be held across a wait

- **Best existing solutions.** Rust makes a `MutexGuard` not sendable and
  has a lint for holding one across `.await`; Go relies on review.
- **Attack.** A function passed to `Shared.write` that calls a pure but
  slow function still holds the lock a long time.
- **Verdict.** Holds: waiting inside the lock is impossible, because the
  function's row must be empty; slow pure work is still possible and is
  visible in the profiler.

### C71. Parameter marks decide what a closure may capture

- **Best existing solutions.** Swift's `@escaping` (a closure parameter is
  non-escaping unless marked); Rust's `'static` and lifetime bounds on
  closure types.
- **Attack.** A library that only sometimes keeps a closure must take it,
  so callers lose local captures even on paths that would not keep it.
- **Verdict.** Holds, with the same limit as Swift's rule, which has worked
  at scale.

### C72. Jet's punctuation is the best choice in most places

- **Attack.** The comparison in Part 3.18 is one reviewer's judgment with no
  user study, and Jet's spellings had the advantage of being the reference
  point. Two of Jet's choices carry named costs: `if x == { … }` reads as
  equality while its arms also destructure, and the angle brackets serve
  comparison, generics, the pipe hole `<>`, the fence `<: … :>` and the end
  of an effect row `]>`.
- **Verdict.** Holds only as a reasoned judgment. A study with new users
  and with agents (time to a correct program, error rate) would settle it.

### Verdicts, round 15

| Claim | Verdict | Remaining gap |
|---|---|---|
| C68 Generators as an effect | holds within limits | a stack per recursive emitter |
| C69 `#View` structs | holds within limits | two sources need `#ViewOf` per field |
| C70 No lock across a wait | holds | none |
| C71 Marks decide closure captures | holds | sometimes-kept closures |
| C72 Jet's punctuation is best in most places | judgment only | a user and agent study |
