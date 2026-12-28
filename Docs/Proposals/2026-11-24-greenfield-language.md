# A greenfield language, and what Jet should take from it

Date: 2026-11-25.
Evidence and adversarial review: `Docs/Audits/2026-11-24-greenfield-language-review.md`.

This document has three parts. Part 1 is a summary. Part 2 lists each
proposal for Jet side by side with Jet as it stands today. Part 3 teaches the
full language by example, explains where its syntax follows or departs from
Jet's, and sets its complete syntax beside Jet's.

Jet status in Part 2 comes from the dev branch's code
(`Compiler/`, `Core/`, `Examples/`) and from the Tower board (cards and
ratified decisions), read on 2026-11-25. Each entry separates three cases:
*built* (code or an example shows it), *ratified* (a decision exists and the
code was not checked or lacks it) and *planned* (a live card in `planning`
or `ready`).

---

## Part 1. Summary

**The bar.** The language is meant to be the obvious first choice for a
person or an AI agent, in every domain from scripts to kernels. Its compiled
code should meet or beat hand-optimized machine code for the same job.

**The thesis: closed grammar, open vocabulary.** The grammar is small and
fixed: 16 reserved words, a handful of sigils, and seven *slots* that
libraries fill with ordinary, typed, compile-time code. No library can add
syntax, so any tool or agent can parse any program without loading its
dependencies. Every feature that other languages build as a keyword or a
compiler special case is a library value that fills one of these slots:

| Slot | Filled by | Replaces |
|---|---|---|
| `#Name(args)` marker | a typed struct whose methods run at compile time | attributes, decorators, derive, macros, test/job/route/CLI keywords, policies, typestate, protocols, validation and migration sublanguages |
| `Type{…}` literal head and unit suffix | a type's checked literal parser | SQL/HTML/regex/shell/grammar literals, units, money, dates |
| `.a.b` key path | a typed path into a value | field-name strings in sorting, forms, patches, queries, errors, migrations |
| `-[E]>` effect row | effect traits | exceptions, async, DI, mocks, permissions, allocators, determinism |
| `#Context(…) { }` block | handler and key values | `with`, `using`, dynamic scope, DI containers, test doubles |
| `<T>` compile-time parameter | ordinary values at compile time | generics, const generics, templates |
| operator traits and `\|>` | trait implementations | operator overloading, method chaining |

Underneath sit five ideas. **Values**: a variable holds its data, with no
hidden aliasing, so the compiler knows every write. **Effects**: everything a
function does beyond computing goes through an effect trait, and the context
is the set of installed handlers. **Phases**: compile time runs the same
language, and markers are compile-time functions. **Layouts**: how data sits
in memory is chosen apart from its type. **Predicates**: one predicate value
serves refinement, validation, contracts, queries, schemas and test inputs.

**How it relates to Jet.** Jet already holds most of this design. Its
markers are typed structs with compile-time `expand` bodies whose power is
set by their effect row; it has effect rows, provider traits, an implicit
context, `^`/`^^` parameter marks, last-use moves, pools with typed IDs,
checked literal heads and unit suffixes, record and replay, durable
workflows, delivery contracts and sandboxed foreign code. Part 3's syntax
table shows that most constructs are spelled the same. Where Jet differs, it
is mostly in places that kept a special mechanism instead of the general one.

**Is this just Jet's syntax?** Mostly, on purpose, and after checking. Each
of Jet's spellings was set against the strongest alternative in other
languages (Part 3.18), and Jet's punctuation won almost everywhere. The
language departs where Jet has a special word or a one-feature grammar (the
17 contextual words of item 1, plus `yield`, `it`, `task` and `extern`), and
where its semantics differ: no stored links or mutable globals, a required
`?` on failing calls, generators as an effect, key paths, and fields shared
by every case of an enum.

**What Jet should take, in rank order** (Part 2 has the evidence):

1. Turn Jet's remaining contextual-keyword sublanguages (`policy`/`wrap`,
   `state`, `protocol`, `validate`/`check`, `migration` and its five verbs,
   `defer`, `freeze`, `distinct`) into marker vocabularies. That removes 17
   words and their grammar, and every one of them becomes ordinary library
   code.
2. Make marker roles explicit, let a marker wrap a function without rewrite
   power (replacing `policy`), and add a lens to `jet expand` that prints the
   final generated source.
3. Make each effect the same thing as its provider trait.
4. Use one boundary contract for CLI, HTTP, MCP, jobs, tests and exports.
5. Use one predicate value for invariants, ranges, validation, `#Pre`/`#Post`,
   filters and test generation.
6. Add run modes: preview, apply and undo for any program.
7. Add safety classes to effect leaves.
8. Add typed key paths: the address of a field as a checked value, used for
   sorting, forms, error locations, undo and queries (Part 3.9 teaches it).
9. Reopen stored links (D-MEMREF1, unbuilt) in favour of handles and views.
10. Reopen mutable module globals in favour of context slots.

Items 11 to 36 are smaller (Part 2.1).

**What verification removed.** Seventeen candidate items are
already built, ratified or planned in Jet: failure-only cleanup (D-DEFER-FAIL1), parentheses for mixed
`&&`/`||` (#3725), context reads per function (#6823), index-typed pools
(D-ARRAY-INDEX1), relative pointers (D-JAI-LAYOUT1), job outbox (#6825),
idempotency and retry (D-SERVICE-DELIVERY1), durable workflows
(D-SERVICE-WORKFLOW1, #1150), typed endpoint clients (D-ENDPOINT-SHAPE1,
#6865), peripherals (D-HW-DECLARE1), typed data loaders (D-DX-LOADERS1),
foreign code in its own process (D-FFI-PLACE1), exports to Python and Node
(D-LIB-EXPORT1, D-ADOPT-PUB1), recordings as test fixtures (D-RECORD-SPELL1),
near-miss teaching for foreign words (D-FOREIGN-TEACH1), scratch memory that
moves escaping values out (D-CONTEXT1), and database filters on typed tables
(D-DB-TABLE1). They are not proposals.

**One defect found.** D-DEFER-FAIL1 ratified `scope.on_fail(fn)`, and card
#4201 is done, but no `on_fail` exists anywhere in the dev branch's `Core/`,
`Compiler/` or `Examples/` (searched 2026-11-25). The guard looks lost in the
self-hosting port. This belongs on #4201's area as a defect, not a ballot.

**Performance.** The design is built to reach hand-written machine code
because its compiler knows what a hand-writer knows and more: no aliasing
anywhere, the purity and effects of every call, exact integer ranges, and
data layout as a separate choice. It is a target, not a measured result.
Part 3.14 shows each mechanism, where it can beat hand code, the costs that
remain, and how each is mitigated.

**Is anything missing?** Absolute completeness cannot be proven. A final
pass went construct by construct through Jet's syntax registry, its keyword
list, its marker registry, and the Tower cards and decisions that topic
searches found on markers, effects, literals, memory, boundaries and
tooling. It found the unifications above. Part 3.20 lists the questions
that still have no answer here.

---

## Part 2. Proposals for Jet

Each entry gives the language's form, Jet today, the change for Jet, and
why. **New** means Jet has nothing for it. **Tweak** means Jet has a related
mechanism that the change generalizes or completes. **Reopen** means the
change reverses a ratified decision. Any change to surface syntax needs a
ballot and its own adversarial review first (AGENTS.md).

### 2.1 Ranking

| # | Proposal | Kind | Reach |
|---|---|---|---|
| 1 | Clause sublanguages become marker vocabularies | Tweak | every declaration that uses one; 15 words leave the language |
| 2 | Marker roles, a wrap role, and a source lens | Tweak | every marker author and reader |
| 3 | An effect is its provider trait | Tweak | every effect and every test double |
| 4 | One boundary contract | Tweak | every CLI, server, tool, job and export |
| 5 | One predicate value | Tweak | validation, refinement, contracts, queries, tests |
| 6 | Run modes: preview, apply, undo | New | every program with effects; agent safety |
| 7 | Safety classes on effect leaves | Tweak | servers, retries, previews, transactions, tools |
| 8 | Typed key paths | New | UI, data, forms, patches, queries, migrations |
| 9 | Handles and views instead of stored links | Reopen | the memory model |
| 10 | Context slots instead of mutable globals | Reopen | test isolation, parallel tests |
| 11 | One frame for errors, logs, traces and profiles | Tweak | every service and CLI |
| 12 | Errors with two audiences | New | every server and CLI |
| 13 | Policies on blocks, and transient failures | Tweak | resilience code |
| 14 | `jet primer` | New | every agent session |
| 15 | Power asserts | New | every test |
| 16 | Interaction as a provider | Tweak | CLIs, GUIs, agents, tests |
| 17 | One rule for execution contexts | Tweak | targets, GPU, interrupts, comptime, browser |
| 18 | Working directory and environment in the context | Tweak | scripts, build tools, tests |
| 19 | Fields shared by every case of an enum | New | compilers, events, messages |
| 20 | Every-field checks | New | hand-written save, compare and migrate code |
| 21 | Footprints on blocks | Tweak | long functions |
| 22 | Layer rules | New | large codebases |
| 23 | Crossed argument names | New | every call; one diagnostic |
| 24 | Cost and vectorization assertions | Tweak | hot loops |
| 25 | Splittable randomness | Tweak | games, simulation, tests |
| 26 | Memo across runs | Tweak | scripts and pipelines |
| 27 | Live literals | Tweak | games and UI tuning |
| 28 | Code diffs on dependency update | Tweak | every dependency update |
| 29 | Named tensor dimensions | Tweak | numeric code |
| 30 | Asset folders as types | Tweak | games, sites |
| 31 | Grammar literals | New | tools and formats |
| 32 | Undo groups over patches | Tweak | editors |
| 33 | Interpolation that keeps indentation | New | code generators |
| 34 | Paired corpus | Tweak | model training |
| 35 | Double-buffered layout | New | simulations |
| 36 | Explicit failure marks by default | Reopen | every fallible call |

### 2.2 The vocabulary mechanism

#### P1. Clause sublanguages become marker vocabularies (Tweak)

- **Language.** Nothing inside a declaration body is grammar except fields,
  methods and markers. Every clause is a marker whose argument is an
  ordinary value:

  ```
  Order: struct {
      id: OrderID,
      total: Money,
      #States({Pending: [.Paid, .Cancelled], Paid: [.Shipped]}),
      #Check(.total >= Money.zero, "total can't be negative"),
      #Migration(from: 3, steps: [rename(V3.cost, to: .total), add(.note, default: "")]),
  }
  #Policy(retry(3)) fetch: fn(url: URL) -[Net]> Page FetchError! { … }
  #Defer { file.close() }
  snapshot: nodes.freeze()
  ```

- **Jet today.** Test, Job, Transact, Todo, Unsafe, Impure, Context and
  State are already markers (`CoreSurface.jet`, `EffectsSurface.jet`,
  `MathLayout.jet`). Eight
  clause forms remain contextual keywords with their own grammar, listed in
  `JET_KEYWORD_LIST` (`Compiler/JetFoundation/Data/Syntax/PackageFiles.jet:417-492`):
  `policy`/`wrap` (`CoreSurface.jet:478-483`, used in
  `Examples/Basics/Functions/CallablePolicies.jet`); `state { A -> B }`
  (`EffectsSurface.jet:60-69`); `protocol { client: … server: … }`
  (`EffectsSurface.jet:71-80`); `validate { check(…) }` (`PackageFiles.jet:194-214`,
  D-VALIDATE1); `migration { rename add remove change via }`
  (`PackageFiles.jet:216-243`); `defer` (`CoreSurface.jet:493-499`);
  `freeze` (`Spellings.jet:158`); and `distinct` (`PackageFiles.jet:77`).
- **Change for Jet.** Replace each with a Prelude marker that takes an
  ordinary value: `#States({…})` takes a record of transitions; `#Protocol([…])`
  takes a list of message steps; `#Check(predicate, text)` replaces
  `validate`/`check` (see P5); `#Migration(from:, steps:)` takes a list of step
  values built with key paths (P8); `#Defer { }` is a block marker beside
  `#Context { }` and `#Transact { }`; `x.freeze()` becomes a method like
  `x.copy()`; `distinct T` becomes `Distinct<T>` with `#Check` for the
  invariant D-REFINE1 attaches. `policy` and `wrap` go with P2. The
  generated handle types, checks and diagnostics stay the same; only the
  front end changes. One cutover, per the greenfield rule.
- **Why.** Fifteen words leave `JET_KEYWORD_LIST` (`policy`, `wrap`,
  `state`, `protocol`, `client`, `server`, `validate`, `check`, `migration`,
  `rename`, `add`, `remove`, `change`, `via`, `defer`), plus `freeze` and
  `distinct`. That shrinks the counted surface of D-SURFACE-BUDGET1 by 17
  words. A learner meets one rule (a marker before its target, an ordinary
  value as its argument) instead of eight small grammars. Tools parse every
  body the same way. A library can ship its own clause (a `#Schema`, an
  `#Fsm` with timeouts) at the same level as Core's, which D-READERMACRO1's
  fixed grammar allows because no syntax is added.
- **Second tier, same rule.** Five more words fit the rule at lower gain:
  `extern rust "base64@0.22" { }` (`Examples/Interop/FFI/FFI.jet:11`)
  becomes `#Foreign(.Rust, "base64@0.22")` on a module; `task { }`
  (`Spellings.jet:154`) becomes a Prelude `spawn(fn() { })` inside a
  `#Tasks { }` block that joins its tasks; `yield` in a function returning
  `Stream<T>` (`CoreSurface.jet:505-510`,
  `Examples/Collections/Iterators/Generators.jet`) becomes the `emit`
  operation of an `Emit<T>` effect, so generators use the same suspension
  as tasks and any function can emit (Part 3.6 shows it); and `it`, the
  lexer word for an anonymous table subject (`EffectsSurface.jet:222`),
  goes away in favour of a bound name. They touch ratified spellings, so they
  belong in the same ballot as separate questions.

#### P2. Marker roles, a wrap role, and a source lens (Tweak)

- **Language.** A marker's power is the effect row of its compile-time
  methods. The roles form a ladder; only the last needs consent:

  | Role | Method and row | Can | Consent |
  |---|---|---|---|
  | note | none | be read by reflection and tools | none |
  | check | `expand -[]>` with `reject` | refuse code with a diagnostic | none |
  | generate | `expand -[Meta.Generate]>` | add items beside its target | none |
  | wrap | `wrap(call)` | run code around a call or block at run time | none; the body is unchanged |
  | rewrite | `expand -[Meta.Rewrite]>` | replace a body | the root grants it per package |

  `lang expand FILE` prints the file as the compiler checks it, with every
  marker's output inlined and labelled with its marker. The debugger steps
  through that text. A root can deny any role per dependency.
- **Jet today.** Built: markers are typed structs (`Compiler/Prelude/Markers.jet`);
  `expand -[]>` with `reject` is a user lint and adding code under `-[]>` is
  E0775 (`Examples/Metaprogramming/Reflection/ReadOnlyLint.jet`); meta
  effects `Generate`, `Include`, `Rewrite`, `Types` and `Raw` with grants
  and deny rows that win (E0777); `meta.rewrite_body` needs
  `meta.allow_rewrite(package:)` (E3514). Wrapping is a separate mechanism,
  the `policy … { wrap(call) { … } }` declaration applied with
  `#Policy(audit(…))` or `apply(…)` (`CallablePolicies.jet`). `jet expand`
  shows fact lenses (inline, memory, web, effects, layout, origin, reflect,
  derive, templates, callable-signature; `Compiler/JetCLI/Source/CLI/Expand.jet:34-43`,
  D-EXPANDCLI1) but no lens prints the generated source.
- **Change for Jet.** A marker struct may implement a `wrap` method; then
  `#Name(args)` on a function or block wraps it, and `apply(Name(args), f)`
  keeps working. `policy` and `wrap` leave the grammar. Add a `source` lens
  to `jet expand` that prints the checked file with derive, template and
  marker output inlined and each piece labelled; make `jet debug` step it.
  Name the ladder in `metaprogramming.md`.
- **Why.** Wrapping (retry, trace, cache, audit, timing) is a common use of
  decorators in other languages. Today it needs a second declaration
  form. As a marker method it is one mechanism with one consent ladder. The
  source lens answers "what does this marker do to my code?" by showing it,
  which is the audit the owner asked for.

#### P3. An effect is its provider trait (Tweak)

- **Language.** An effect is declared once, as a trait. A handler is any
  value of that trait. The row names the trait; `#Context(clock: fake)`
  installs a handler; a test passes one. There is no separate effect name.
- **Jet today.** Two declarations exist for one service. Effects are names
  in a tree: machine powers built into the compiler, the rest declared in
  Core, packages adding leaves as structs that implement `Effect` with a
  parent (D-EFFTYPE-KERNEL1, D-EFFECT-PKGLEAF1, D-EFFTREE1). Who serves the
  effect is a provider trait such as `Clock`, `Files`, `Transport` or
  `LogSink`, named by board profiles, `#Context` blocks and tests
  (D-CORE-PROVIDER1).
- **Change for Jet.** Let the provider trait be the effect: `Clock` in a row
  means "calls the installed `Clock`". Leaves become sub-traits, so
  D-EFFTREE1's subsumption is trait inheritance. Keep the root spellings as
  the traits' names.
- **Why.** One name per service, one place to read its operations, one way
  to fake it. A user effect is an ordinary trait plus nothing.

### 2.3 Boundaries

#### P4. One boundary contract (Tweak)

- **Language.** A function's signature is the schema at every edge of a
  program. A boundary marker (`#CLI`, `#HTTP.Get(path)`, `#Tool`, `#Job`,
  `#Test`, `#Export(.Python)`) implements one `Boundary` trait: decode the
  arguments from a wire, call, encode the result, and map failures to the
  right audience (P12). From the same trait come the typed client, the
  schema, the docs, the form and the help text.
- **Jet today.** Each edge has its own derivation: `#CLI` reads an `Args`
  struct's fields (D-CLI-FIELD-MARKERS1; #6497 planning); HTTP routes are
  `#server.Get` on struct methods (D-HTTP-ROUTE-EXPOSE1) with clients
  derived from handlers (D-ENDPOINT-SHAPE1); #6865 (planning) makes "one
  checked contract drive dispatch, the typed client, schema, form and
  OpenAPI" for endpoints only; MCP is a typed SDK and compiler-discovered
  tool markers were rejected (D-MCP-SURFACE1); exports generate bindings per
  language (D-LIB-EXPORT1).
- **Change for Jet.** Widen #6865's one contract into a Core `Boundary`
  trait that `#CLI`, routes, jobs, tests and exports implement. MCP keeps its
  SDK; its builder accepts any `Boundary` value, which needs no compiler
  discovery and so stays within D-MCP-SURFACE1.
- **Why.** One decoder, one error mapping and one schema generator, instead
  of five. A function becomes a CLI command, a route and an agent tool by
  adding markers, with identical validation.

### 2.4 Predicates and paths

#### P5. One predicate value (Tweak)

- **Language.** A predicate is a pure `Bool` expression over a value and its
  key paths. One marker family consumes it: `#Check(p, text)` on a type is
  an invariant, checked at construction and decode, proved where the prover
  can; on a field it validates; `#Pre(p)` and `#Post(p)` on functions; a
  range type `Int(0..150)` is a predicate in type position. The same value
  feeds SQL `CHECK` and `WHERE`, form validation with key-path error
  locations, schema export and generated test inputs.
- **Jet today.** Five spellings: `#Invariant(pred)` on `distinct` with an
  integer prover (D-REFINE1); inline ranges `Int(0..100)` (D-TYPE2-SPELL1);
  `validate { check(cond, at: field, "msg") }` that decode runs
  (D-VALIDATE1, D-VALIDATE2, D-VALIDATE-DECODE1); `#Pre`/`#Post` checked at
  compile time when inputs are known (D-PRE-COMPILE1); and table filters
  built from field comparisons (D-DB-TABLE1).
- **Change for Jet.** Make `#Check` the one invariant and validation marker
  (it replaces `validate`, `check` and `#Invariant`), keep `#Pre`/`#Post`
  and ranges, and let all of them produce one `Predicate` value that the
  prover, decode, forms, `db` filters, schema export and the test generator
  read.
- **Why.** A rule written once is enforced everywhere the value travels. The
  greenfield rule (one canonical form) removes three spellings.

#### P8. Typed key paths (New)

- **Language.** A key path is the address of a field, written as a value
  you can pass to a function. `.title` means "the title field";
  `.address.city` means "the address field, then its city field". The
  function that receives it can read that field from any value of the type,
  write it, print its name, or turn it into a database column. A misspelt or
  renamed field is a compile error. Its type is `Path<T, V>`: `.title` on a
  `Book` is a `Path<Book, String>`.

  ```
  books.sort_by(.title)                          // sort on the title field
  text_field("City", user, .address.city)        // show and edit user.address.city
  e.at == .address.country                       // where a validation error is
  history.set(doc, .title, "Draft 2")            // undo can put the old title back
  db.books.where(.price < 20nzd)                 // becomes SQL: WHERE price < 20.00
  ```

  Part 3.9 teaches it with eight worked examples.
- **Jet today.** Field names travel as text: `value.parse_patch(path, text)`
  takes a dotted string (D-REFLECT-EDIT1); `FieldError` carries a path
  string (D-VALIDATE1); forms name a field with `.carrier` in one API
  (D-FORM-FIELD1). No decision or card uses typed key paths (Tower search
  2026-11-25).
- **Change for Jet.** Add `Path<T, V>` to Core, written as a leading-dot
  path where one is expected (the leading dot already names enum cases by
  expected type, so this is the same rule), and `value[path]` to read and
  write through one. Move `sort_by`, patches, forms, validation errors and
  migrations to it.
- **Why.** A function can be told *which field* without being handed a
  string nothing checks. Renames stay safe, typos fail to compile, and five
  APIs share one value.

### 2.5 Effects and context

#### P6. Run modes: preview, apply, undo (New)

- **Language.** Because every effect goes through a handler, the runner can
  give any program a different world: `run --preview` installs handlers that
  record destructive effects instead of doing them and prints the plan;
  `run --apply PLAN` performs exactly that plan, refusing if the world
  changed; `run --undo RUN` reverses what an undo-capable handler recorded.
- **Jet today.** Pieces exist for single tools: `jet generate` previews and
  applies a `#Job` generator (#6952, ready); scripts prompt for undecided
  authority (D-SCRIPT-CONFIRM1); runs can be recorded and replayed
  (D-TIMETRAVEL3, D-RECORD-SPELL1). Tower has no decision for a preview of
  any program.
- **Change for Jet.** Add `--preview`/`--apply`/`--undo` to `jet run`,
  built on D-CORE-PROVIDER1 providers and the safety classes of P7.
- **Why.** An agent or a person can see what a script will do before it does
  it. This is the largest safety gain available for agent-run code.

#### P7. Safety classes on effect leaves (Tweak)

- **Language.** Each effect operation is *read*, *idempotent write* or
  *destructive*. The compiler refuses a destructive effect in a GET handler,
  in a retry policy without a key, or in a transaction; previews, agent tool
  hints and retry use the class.
- **Jet today.** The effect tree has read and write leaves (`FS.Read`,
  `DB.Read`; D-EFFTREE1, D-EFFDBREAD1); durable retry requires an
  idempotency key (D-SERVICE-DELIVERY1); file effects in `#Transact` are
  E0746.
- **Change for Jet.** Split write leaves into idempotent and destructive,
  and let routes, policies, `#Transact` and previews check the class.
- **Why.** One fact powers five checks that today are separate or missing.

#### P11. One frame for errors, logs, traces and profiles (Tweak)

- **Language.** `#Frame("importing {file.name}") { … }` pushes one frame.
  Every error, log line, trace span and profile sample inside carries it.
- **Jet today.** Errors carry context frames (`Err.__jet_ErrorMetadata.context_frames`,
  `Compiler/Prelude/Errors.jet:76-86`) added with `?("note")`
  (`Examples/ErrorsAndEffects/Errors/ConvertedErrMessage.jet:26`); log
  spans close with their block (D-LOG-SPAN-SCOPE1); profiler zones are
  separate (D-PERF-ZONES1).
- **Change for Jet.** One block frame that feeds all four.
- **Why.** One breadcrumb answers "what was the program doing" in every
  output.

#### P13. Policies on blocks, and transient failures (Tweak)

- **Language.** `#Policy(retry(3, backoff: .exponential(100ms)), deadline(2s)) { … }`
  wraps a block. An error answers `transient()`, which retry reads.
- **Jet today.** Policies wrap functions (`CallablePolicies.jet`); block
  `#Policy` carries settings such as `failures: .Explicit`
  (D-FAIL-VISIBLE1); delivery has typed `Ambiguous` and `Full` results
  (D-SERVICE-DELIVERY1).
- **Change for Jet.** Allow wrapping policies on blocks (P2's wrap role
  makes this the same code), and add `transient()` to `Err`.
- **Why.** Resilience wraps the work, not each call site.

#### P16. Interaction as a provider (Tweak)

- **Language.** `ask`, `choose`, `confirm`, `secret` and `progress` call an
  installed `Interaction` handler: a terminal, a GUI dialog, an agent's tool
  call or a test script answers.
- **Jet today.** `io.confirm`, `io.choose` and `io.input_secret` are
  functions over the terminal (D-IO-PROMPT1); guided input from `#CLI` is
  planned (#6891).
- **Change for Jet.** Make them a provider trait under D-CORE-PROVIDER1.
- **Why.** One script runs in a terminal, a GUI and under an agent.

#### P17. One rule for execution contexts (Tweak)

- **Language.** A context (a target, the browser, a GPU kernel, an
  interrupt handler, a realtime audio callback, compile time) is a set of
  available handlers. Code can run there if its effect row is covered.
- **Jet today.** Each has its own decision: target profiles and freestanding
  providers (D-TARGET-SURFACE1, D-FREESTAND-TIME1, D-FREESTAND-SCHED1),
  compute placement (D-COMPUTE-PLACE1), `#Kernel` (D-CODEGEN-HINTS1),
  board profiles (D-CORE-PROVIDER1).
- **Change for Jet.** State the one subset rule and give it one diagnostic
  that names the uncovered effect and the call path.
- **Why.** One rule to learn; a new context is a new handler set.

#### P18. Working directory and environment in the context (Tweak)

- **Language.** `#Context(dir: build_root, env: {CC: "clang"}) { … }`.
- **Jet today.** Process specs take `env` and `cwd`; environment ownership is
  planned (#4275); context visibility and task edges are planned (#3502).
- **Change for Jet.** Make both context keys, so relative paths and
  environment reads resolve against the context and tests run in parallel.
- **Why.** Removes the last process-global state scripts touch.

#### P25. Splittable randomness (Tweak)

- **Language.** `rng.split(seed, chunk.x, chunk.y)` gives the same stream
  for the same key in any order.
- **Jet today.** Explicit random state exists (#3388 done).
- **Change for Jet.** Add keyed split to `core.random`.
- **Why.** Deterministic worlds and parallel tests without ordering bugs.

### 2.6 Memory

#### P9. Handles and views instead of stored links (Reopen D-MEMREF1)

- **Language.** A value never stores a reference. Relationships are handles
  into a store (`Pool<T>` with generational `ID<T>`); short-lived access is a
  view that cannot outlive the statement or the call that made it.
- **Jet today.** D-MEMREF1 ratified live links `@T`; their build (#4500) and
  stored sibling links (#4756) are both in `planning`, so no code depends
  on them yet. Pools with IDs are taught as the way to hold graphs
  (D-STATE-HOLDERS1).
- **Change for Jet.** Reverse D-MEMREF1 before #4500 starts; give
  D-REACT-REF1's use (reactive reads) a handle form.
- **Why.** One way to hold a relationship. No provenance analysis, no
  aliasing exception to "the compiler sees every write" (Part 3.5), so the
  optimizer keeps `noalias` everywhere.

#### P10. Context slots instead of mutable globals (Reopen)

- **Language.** Module-level bindings are constants. Program-wide changing
  state lives in a context slot or a value passed in.
- **Jet today.** `name := value` at file scope is a mutable module global
  computed at build time (`Spellings.jet:14`, D-JAI-COMPTIME1); pinned
  shared globals are planned (#4761).
- **Change for Jet.** Replace mutable globals with context slots that have
  the same baked starting value.
- **Why.** Every test is isolated and tests run in parallel by
  construction; purity facts hold without a global-state exception.

#### P20. Every-field checks (New)

- **Language.** `#EveryField(of: T)` on a function fails to compile when the
  function never reads one of `T`'s fields.
- **Jet today.** Derives cover generated code; no check exists for
  hand-written save, compare or copy code (Tower search 2026-11-25).
- **Why.** Adding a field can no longer silently skip hand-written code.

#### P21. Footprints on blocks (Tweak)

- **Language.** `#Touches(^total, items) { … }` names what a block may read
  and write; the compiler checks it.
- **Jet today.** Methods state receiver footprints, `^self.[a, b]`
  (`Spellings.jet:75`).
- **Change for Jet.** Allow the same footprint on a block.
- **Why.** Long functions get checked, local reasoning.

#### P35. Double-buffered layout (New)

- **Language.** `#Layout(double)` on a store gives a read copy and a write
  copy that swap at a step boundary.
- **Jet today.** Layout control is planned (#6314, #6520); nothing double
  buffers.
- **Why.** Simulations that read the old state while writing the new one,
  with no copying by hand.

### 2.7 Errors, data and types

#### P12. Errors with two audiences (New)

- **Language.** An error type implements `Describe`, with `public()` text
  safe for a user and `detail()` for the operator. Boundaries pick by
  audience.
- **Jet today.** `Err` has one `message`, an optional `code`, a `cause` and
  metadata (`Compiler/Prelude/Errors.jet:76-86`).
- **Why.** Servers and CLIs stop leaking internals or hiding causes.

#### P19. Fields shared by every case of an enum (New)

- **Language.** An enum says a value is one of several cases. Often every
  case carries the same data: every event has a time, every syntax node a
  source position. A field written at the top of the enum belongs to every
  case, so it is written once and read without a match:

  ```
  Event: enum {
      at: Time,                   // every Event has a time
      Click{x: Int, y: Int},
      Key{code: Int},
  }
  e: Event.Click{at: now(), x: 10, y: 20}
  print(e.at)                     // works for any case; no match needed
  ```

  Part 3.4 shows the two workarounds this replaces and what it compiles to.
- **Jet today.** An enum body holds only cases (`Spellings.jet:18`). A
  shared field is either repeated in every case and read through a pattern
  table, or the enum is wrapped in a struct that holds the shared fields. No
  decision or card proposes shared fields (Tower search 2026-11-25).
- **Change for Jet.** Allow fields before the cases in an enum body; each
  case's constructor and patterns include them.
- **Why.** Event, message and syntax-tree types lose a wrapper or a
  repeated field, and reading the common data costs one load with no
  branch.

#### P22. Layer rules (New)

- **Language.** `layers: [ui, app, domain, storage]` in the package file;
  imports may only point down.
- **Jet today.** No layer rule in Tower; D-RINGLAYER1 is about runtime
  layers, not imports.
- **Why.** Architecture is checked, not documented.

#### P23. Crossed argument names (New)

- **Language.** Passing a variable named like a *different* parameter of the
  same type is an error: `copy(dst, src)` into `fn(src, dst)`.
- **Jet today.** No decision or card.
- **Why.** Catches a common swapped-argument bug at no cost to correct code.

#### P29. Named tensor dimensions (Tweak)

- **Language.** `Tensor<F32, [batch, 784]>`; static shapes checked at
  compile time, dynamic ones once at the boundary.
- **Jet today.** `Tensor<T>` with optional static shape facts (D-COMPUTE-TYPE1).
- **Change for Jet.** Add dimension names to those facts.
- **Why.** Shape errors name the dimension, not an index.

#### P30. Asset folders as types (Tweak)

- **Language.** `assets: #Dir("Assets")` is a value whose fields are the
  files, so a missing asset fails to compile.
- **Jet today.** Typed asset handles through `scene.assets` (D-GAME-ASSET1).
- **Change for Jet.** Let a compile-time directory read generate the handle
  names.
- **Why.** Typos in asset paths become compile errors.

#### P31. Grammar literals (New)

- **Language.** `Ini: Grammar{"""…"""}` declares a grammar once and gives a
  parser, a printer and a typed tree.
- **Jet today.** Checked literal heads exist (`Name{"…"}`, `Spellings.jet:77`,
  D-UNIFYLIT1) with build-time literal hooks (`#run fn`, `Spellings.jet:35`);
  no grammar type.
- **Change for Jet.** A Core `Grammar` type over those hooks. No language
  change.
- **Why.** Formats get round-trip parsers without a generator tool.

#### P32. Undo groups over patches (Tweak)

- **Language.** `#UndoGroup("Move 3 objects") { … }` gathers the patches made
  inside into one undo step.
- **Jet today.** `@[Patchable]` gives `T.Patch` with diff and merge (D-PATCH1).
- **Change for Jet.** A block marker that collects patches.
- **Why.** Editors get grouped undo from the existing patch type.

#### P33. Interpolation that keeps indentation (New)

- **Language.** A multi-line value in a multi-line string indents its later
  lines to the hole's column.
- **Jet today.** No decision or card.
- **Why.** Generated code and reports stay aligned without helpers.

### 2.8 Tools and agents

#### P14. `jet primer` (New)

- **Language.** `lang primer` prints the language and a Core index in about
  12,000 tokens, generated from the syntax registry and Core sources.
- **Jet today.** No decision or card (Tower search 2026-11-25).
- **Why.** Every agent session starts correct on its first try.

#### P15. Power asserts (New)

- **Language.** A failing `assert` prints each subexpression's value and a
  structural diff.
- **Jet today.** `assert`/`assert_eq` everywhere (D-CLAIM-WORD1); no
  subexpression report in Tower.
- **Why.** Most test failures are diagnosed from the report alone.

#### P24. Cost and vectorization assertions (Tweak)

- **Language.** `-[!Mem.Alloc, !Dyn]>` on a function, and `#Assert(vectorized)`
  on a loop.
- **Jet today.** Six cost denials (D-DENY-COST1); auto-vectorization by
  default (D-SIMD3).
- **Change for Jet.** Add a vectorized assertion that fails the build and
  names the blocker.
- **Why.** Performance intent survives refactors.

#### P26. Memo across runs (Tweak)

- **Language.** `#Memo(across_runs)` keys results on arguments and every
  input the function's effects read.
- **Jet today.** `#Memo` keys on arguments and reachable context
  (D-CONTEXT-EFFECT1).
- **Change for Jet.** Persist entries keyed by recorded effect inputs.
- **Why.** A script becomes its own build system.

#### P27. Live literals (Tweak)

- **Language.** In a dev run, editing a number, string or colour literal
  patches the running program within a frame.
- **Jet today.** Hot reload keeps `#Persist` state (D-PERSIST-ONLY1, #6625
  planning).
- **Change for Jet.** Patch literal-only edits in place.
- **Why.** Tuning games and UIs without a reload.

#### P28. Code diffs on dependency update (Tweak)

- **Language.** An update lists the changed functions the project reaches,
  with diffs.
- **Jet today.** Capability diff on update (#5459 done; #5457 planning).
- **Change for Jet.** Add reached-code diffs to #5457.
- **Why.** Reviewing an update becomes reading the code that runs.

#### P34. Paired corpus (Tweak)

- **Language.** Tasks solved in the language and its peers, published.
- **Jet today.** #6641 (planning) works on concise code for common tasks.
- **Change for Jet.** Publish the pairs under a permissive licence.
- **Why.** Models learn the language from examples.

#### P36. Explicit failure marks by default (Reopen D-FAIL-VISIBLE1)

- **Language.** A call that can pass a failure up is written `f()?`.
- **Jet today.** Failures pass up implicitly; editors and `jet review` show
  them; `#Policy(failures: .Explicit)` makes marks required
  (D-FAIL-VISIBLE1).
- **Change for Jet.** Flip the default.
- **Why.** Every early exit is visible in plain text, for reviewers without
  tools and for models. Cost: one formatter pass, more marks in fallible
  code. Ranked last because Jet's tools already show the marks.

---

## Part 3. The language

### 3.1 How to read this part

Every section shows code first, then explains what happens. Lines that begin
`// prints:` show output. Lines that begin `// error:` show what the
compiler says; the wording is illustrative, since no compiler exists. Where
the language spells a construct as Jet does, 3.19 says so with the Jet
source.

Five principles hold the design together:

1. **Closed grammar, open vocabulary.** The grammar never grows. New
   features arrive as library values in seven slots (markers, literal heads
   and units, key paths, effect rows, context blocks, compile-time
   parameters, operator traits).
2. **One mechanism per meaning** (3.17 lists them).
3. **The compiler sees every write.** A value has one owner and no hidden
   aliases, and every effect is in a row. Safety and speed both follow.
4. **Facts are inferred, and shown where they are read.** Private effect
   rows are inferred; the formatter writes public ones into the source.
5. **Power is opt-in and auditable.** Rewriting markers, raw memory and
   foreign code each need a named grant, and one command lists every grant.

### 3.2 A first program

A small bookmark manager with a command line, a JSON file and a test. Each
numbered note below the code explains one feature.

```
use { fs, json }

Bookmark: struct {
    url: URL,
    title: String,
    tags: [String],
    #Check(.title.len() > 0, "a bookmark needs a title"),          // (1)
}

Command: enum {
    Add{url: URL, title: String, tags: [String]{[]}},              // (2)
    List{tag: String},
}

load: fn(path: Path) -[FS.Read]> [Bookmark] (IOError | DecodeError)! {   // (3)
    if !fs.exists(path) { return [] }
    json.decode<[Bookmark]>(fs.read(path)?)?("reading {path}")     // (4)
}

save: fn(path: Path, items: [Bookmark]) -[FS.Write]> IOError! {
    fs.write(path, json.encode(items))?
}

#CLI                                                               // (5)
main: fn(command: Command) -[FS, Console]> (IOError | DecodeError)! {
    path: Path{"bookmarks.json"}
    items := load(path)?
    if command == {                                                // (6)
        .Add{url, title, tags} -> {
            items.push(Bookmark{url, title, tags})                 // (7)
            save(path, items)?
        }
        .List{tag} -> {
            loop b in items.filter(fn(b) { b.tags.contains(tag) }).sorted_by(.title) {   // (8)
                print("{b.title}  {b.url}")
            }
        }
    }
}

#Test adding_keeps_older_items: fn() {                             // (9)
    #Context(FS: MemoryFS{}) {
        main(.Add{url: URL{"https://a.example"}, title: "A"})?
        main(.Add{url: URL{"https://b.example"}, title: "B"})?
        assert(load(Path{"bookmarks.json"})?.map(.title) == ["A", "B"])
    }
}
```

```
$ bookmarks add https://jet.example "Jet home" --tags lang
$ bookmarks list lang
Jet home  https://jet.example
$ bookmarks add https://x.example ""
error: title: a bookmark needs a title
```

1. `#Check` states a rule about the type. Decoding, construction and the
   command-line parser all enforce it, and the error names the field.
2. `tags: [String]{[]}` gives the field a default, so `--tags` is optional.
3. The signature says everything the function can do: read files
   (`-[FS.Read]>`), return a list, or fail with one of two errors (`!`).
4. `?` passes a failure up. `?("reading {path}")` adds a line to the error's
   story. A failing call without `?` or `??` does not compile.
5. `#CLI` turns `main`'s parameter into a command-line parser with help
   text: each `Command` case is a subcommand and each field a flag.
6. `if value == { … }` is a pattern table: one arm per case, every case
   covered.
7. `items` was declared with `:=`, so it can change. `push` changes it in
   place.
8. `.title` is a key path: it names the field to sort by (3.9).
9. The test swaps the real file system for an in-memory one with a context
   block (3.6). Nothing in `main` or `load` was written for testing.

### 3.3 Words and symbols

Sixteen words are reserved:

```
fn  struct  enum  trait  impl  module  use  priv
if  else  loop  in  break  next  return  self
```

Everything else is a name. `true`, `false` and `None` are Prelude constants
that cannot be shadowed. There is no `match`, `async`, `await`, `yield`,
`try`, `defer`, `unsafe`, `const`, `static`, `where` or `test`; each meaning
is a marker, a method, an effect or an existing form, and the compiler
teaches the replacement when a programmer types one.

| Symbol | Meaning |
|---|---|
| `:` / `:=` | immutable / mutable binding and declaration |
| `^T` / `^^T` | in a signature: the function writes / takes the argument |
| `-[E]>` | effect row, then the result |
| `E!` | failure contract |
| `T?` | optional |
| `?` after a call | pass the failure or absence up |
| `??` | fallback on failure or absence |
| `\|>` and `<>` | pipe step and its value |
| `#` | marker, compile-time form, template paste |
| `.name` | enum case or key path, chosen by the expected type |
| `..` / `..<` | range including / excluding its end; `..` is also the rest pattern |
| `...` | struct update: `T{x: 1, ...base}` |
| `<: … :>` | statement fence: one written line stands for several |
| `->` | arm, result, computed field, yielding loop |
| `//`, `///` | comment, doc comment |

Strings use `"…"` with `{expr}` holes, `"""` for multi-line text and a
backtick fence for raw text. Names may use any script. There are no
semicolons.

### 3.4 Declarations and types

Every declaration has the same shape, `name: value`, so a search for
`^name:` finds any definition:

```
Point: struct { x: F64, y: F64 }               // a type
origin: Point{x: 0, y: 0}                      // a constant
count := 0                                     // a variable
area: fn(w: F64, h: F64) -> F64 { w * h }      // a function
geo: module { … }                              // a module
Meters: Distinct<F64>                          // a new type with F64's representation
Percent: Int(0..100)                           // an Int that is always 0 to 100
```

```
d: Meters{5.0}
e: d + 2.0
// error: can't add `Meters` and `F64`
//   help: `d + Meters{2.0}`

p: Percent{150}
// error: 150 is outside Percent (0..100)
```

**Fields.** A default is `name: T{value}`. A computed field is
`name: T -> expr`. Methods live in `impl` blocks or attach from outside as
`Type.method: fn(self) …`. Declarations are public unless `priv`.

```
Rect: struct {
    w: F64,
    h: F64,
    color: Color{.Black},                  // default
    area: F64 -> self.w * self.h,          // computed on read
}
impl Rect {
    grow: fn(^self, by: F64) {
        self.w += by
        self.h += by
    }
}
```

**Enums.** An enum value is one of several cases; a case can carry data.

```
Shape: enum {
    Circle(F64),
    Rect{w: F64, h: F64},
}
s: Shape.Circle(2.0)
draw(.Rect{w: 3, h: 4})            // `draw` takes a Shape, so `.Rect` is Shape.Rect
```

**Enums with shared fields.** Many enums carry the same information in every
case: every event has a time, every syntax node has a source position, every
message has a sender. Fields declared at the top of an enum belong to every
case. Without them there are two workarounds, both clumsy:

```
// Workaround 1: repeat the field in every case, and match to read it.
Event: enum {
    Click{at: Time, x: Int, y: Int},
    Key{at: Time, code: Int},
    Scroll{at: Time, dy: F64},
}
time_of: fn(e: Event) -> Time {
    if e == {
        .Click{at, ..} -> at
        .Key{at, ..} -> at
        .Scroll{at, ..} -> at
    }
}

// Workaround 2: wrap the enum in a struct, and go through `.kind` every time.
Event: struct { at: Time, kind: EventKind }
EventKind: enum { Click{x: Int, y: Int}, Key{code: Int}, Scroll{dy: F64} }
```

With shared fields:

```
Event: enum {
    at: Time,                    // shared: every Event has `at`
    source: DeviceID,            // shared
    Click{x: Int, y: Int},
    Key{code: Int},
    Scroll{dy: F64},
}

e := Event.Click{at: now(), source: mouse, x: 10, y: 20}
print(e.at)                      // any case; no match needed
e.at = e.at + 5ms                // writable, if `e` is
if e == {
    .Click{x, y} -> press(x, y)
    .Key{code} -> type(code)
    .Scroll{dy} -> scroll(dy)
}
recent: events.filter(fn(e) { e.at > cutoff })
```

A shared field sits at the same offset in every case, right after the tag,
so `e.at` is one load with no branch. Building a case requires every shared
field, and a pattern may bind them like any field (`.Key{at, code}`).
TypeScript gets the same effect from unions of object types with common
fields; Rust, Swift and OCaml need workaround 2.

**Other types.** Integers of fixed width trap on overflow and offer `.wrap`,
`.saturate` and checked forms; decimals are exact by default; `F32`, `F64`,
`Bool`, `Char`, `String`; lists `[T]`; fixed arrays `[T#N]` with element-wise
math and swizzles (`v.xy`); maps `[K: V]`; records `{x: Int, y: Int}`;
optionals `T?`; functions `fn(T) -[E]> U`.

**Typestate.** `#States` lists a type's states and the moves between them.
The state is part of the value's type, so calling a method in the wrong
state does not compile:

```
Door: struct {
    name: String,
    #States({Closed: [.Open, .Locked], Open: [.Closed], Locked: [.Closed]}),
}
impl Door {
    open: fn(^^self: Door.Closed) -> Door.Open { … }
    lock: fn(^^self: Door.Closed) -> Door.Locked { … }
}
d: Door.Closed{name: "front"}
o: d.open()
o.lock()
// error: `lock` needs a `Door.Closed`; `o` is a `Door.Open`
```

### 3.5 Ownership, by example

**The rule in one sentence.** Every value lives in exactly one place (a
variable, a field or a list slot), and a function can borrow it for the
length of one call or be given it, but nothing can keep a pointer to it
after the call returns.

Everything else in this section follows from that rule. Because no hidden
pointer exists, the compiler sees every change to every value. That gives
four things at once: memory is freed without a garbage collector or lifetime
annotations, data races cannot happen, every pointer the compiler emits is
known not to overlap with any other (which makes loops faster), and any
value can be copied, sent, saved or compared without asking who else is
looking at it.

#### Values behave like numbers

```
a: [1, 2, 3]
b := a.copy()
b.push(4)
print(a)        // prints: [1, 2, 3]
print(b)        // prints: [1, 2, 3, 4]
```

Changing `b` never changes `a`, just as changing a copy of a number never changes the number.
There is no way to give one list two names.

#### Moving, and the error that teaches it

```
a: [1, 2, 3]
b := a          // `a` moves into `b`; nothing is copied
b.push(4)
print(a)
// error: `a` was moved into `b` on line 2 and used again here
//   help: keep both with `b := a.copy()`, or stop using `a`
```

Handing a value to a new place moves it, which costs nothing. If the old
name is used again, the compiler asks the programmer to choose: copy it, or
stop using it. Numbers, `Bool`, `Char` and small structs made only of those
copy silently, because a copy costs the same as a move.

#### Lending to a function: read, write, take

```
Account: struct { owner: String, balance: Money }

describe: fn(acct: Account) -> String {             // read: borrowed for the call
    "{acct.owner}: {acct.balance}"
}
deposit: fn(acct: ^Account, amount: Money) {        // write: changed in place
    acct.balance += amount
}
close: fn(acct: ^^Account) -[DB.Write]> {            // take: the caller gives it up
    db.archive(acct)
}

acct := Account{owner: "Ana", balance: 0nzd}
print(describe(acct))     // prints: Ana: 0.00 NZD
deposit(acct, 50nzd)      // the editor shows this call as `deposit(^acct, 50nzd)`
print(acct.balance)       // prints: 50.00 NZD
close(acct)
print(acct.owner)
// error: `acct` was taken by `close` on line 15 and used again here
```

The signature carries the mark; the call is written plainly and the editor
shows the mark at the call. Two more errors guard the marks:

```
fixed: Account{owner: "Bo", balance: 0nzd}
deposit(fixed, 5nzd)
// error: `deposit` writes its first argument, but `fixed` is declared with `:`
//   help: declare it with `fixed :=`
```

What the machine does for each call:

| Call | Passed as | Copies | Freed by |
|---|---|---|---|
| `describe(acct)` | a pointer, known not to overlap any other | none | the caller, later |
| `deposit(acct, …)` | a pointer, known not to overlap any other | none | the caller, later |
| `close(acct)` | the pointer, handed over | none | `close`, or whatever it gives the value to |

Small values (up to a few machine words) pass in registers instead of by
pointer. The programmer never chooses; the meaning is the same either way.

A method states its mark on `self`:

```
impl Account {
    deposit: fn(^self, amount: Money) { self.balance += amount }
}
acct.deposit(10nzd)
```

#### One writer at a time

```
merge: fn(into: ^[Int], from: [Int]) {
    loop x in from { into.push(x) }
}
xs := [1, 2]
merge(xs, xs)
// error: `xs` is written through `into` and read through `from` in the same call
//   help: pass a copy: `merge(xs, xs.copy())`
```

In C, `merge(xs, xs)` reads a list while growing it: it may never stop, or
read memory the list just freed when it grew. Here the call is refused, and
because such calls are always refused, the compiler can promise the machine
that `into` and `from` never overlap. That promise is what lets the loop be
vectorized without a run-time overlap check.

Different fields of one value are different places, so this is allowed:

```
Game: struct { players: [Player], map: Map }
step: fn(players: ^[Player], map: Map) { … }

g := load_game()
step(g.players, g.map)      // fine: `players` is written, `map` is read
```

Two elements of one list are different places too, once the compiler knows
the indexes differ:

```
swap: fn<T>(a: ^T, b: ^T) { … }
{first, second}: team.pair(0, 1)    // two write views; checks 0 != 1 once
swap(first.hp, second.hp)
```

#### Views: looking without copying

A *view* is a window into a value: part of a string, a slice of a list, a
cursor. A view never outlives the value it looks into, and that value cannot
change while the view is in use. Views live in local variables and
parameters.

```
first_word: fn(s: String) -> StrView {
    s.split(" ").first() ?? s.view()
}

line := "hello world"
w: first_word(line)       // `w` looks into `line`; nothing is copied
print(w)                  // prints: hello
line.push("!")
print(w)
// error: `line` changes on line 4 while the view `w` still looks into it (used on line 5)
//   help: copy the word first: `w: first_word(line).to_string()`
```

`first_word` returns a view into its only parameter, so no annotation is
needed. When a function has two possible sources, it says which:

```
#ViewOf(haystack)
find: fn(haystack: String, needle: String) -> StrView? { … }
```

That is the information Rust writes as lifetime names
(`fn find<'a>(haystack: &'a str, needle: &str) -> Option<&'a str>`), without
the names.

A struct may hold views if it is marked `#View`; it then follows the same
rules as a view. That is how a zero-copy parser works:

```
#View Token: struct { kind: Kind, text: StrView }

lex: fn(src: String) -> [Token] { … }       // every token looks into `src`

src: fs.read(path)?
tokens: lex(src)
loop t in tokens { print(t.text) }           // no string was copied
```

A view cannot go anywhere that outlives its source:

```
Index: struct { words: [StrView] }
// error: `Index` stores views but is not a `#View` type, so it could outlive the text they look into
//   help: store `Span`s (start and length) and make the view when you read it
```

```
Index: struct { text: String, words: [Span] }
impl Index {
    word: fn(self, i: Int) -> StrView { self.text.at(self.words[i]) }
}
```

Storing spans costs one addition per read.

#### Relationships: IDs into a pool

When one thing must refer to another (a parent, the next item in a list, an
edge in a graph), it stores an *ID*, not a pointer. A pool owns all the
items; an ID is like a row number that also remembers which version of the
row it meant, so it can tell when its row was deleted.

```
Person: struct { name: String, parent: ID<Person>?, children: [ID<Person>] }

family := Pool<Person>{}
ana: family.add(Person{name: "Ana", parent: None, children: []})
ben: family.add(Person{name: "Ben", parent: ana, children: []})
family[ana].children.push(ben)

p: family[ben].parent ?? return
print(family[p].name)          // prints: Ana

family.remove(ana)
print(family.contains(p))      // prints: false
print(family[p].name)
// run-time failure: ID<Person> 0 refers to a removed item
```

`family[id]` stops the task on a removed ID, like an out-of-range index;
`family.get(id)` returns an optional instead. The check is one comparison.
The compiler removes repeated checks when no call between them can remove
items (it knows, because removing needs `^family`).

Trees with parent links, doubly linked lists, LRU caches, graphs with
cycles, scene graphs and entity systems are all pools. A pool keeps its items
together in memory, which is usually faster than separate allocations.

#### Sharing between tasks

There are three ways for tasks to see the same data, and each is visible in
the code.

```
// 1. A frozen value: immutable, any task may read it.
config: load_config()?.freeze()

// 2. Shared<T>: one value, changed under a lock.
hits: Shared<[String: Int]>{[:]}

// 3. Atomic<T>: a single number changed without a lock.
pages: Atomic<Int>{0}

#Tasks {
    loop url in urls {
        spawn(fn() {
            page: fetch(url, timeout: config.timeout)?
            hits.write(fn(m) { m[page.host] = (m[page.host] ?? 0) + 1 })
            pages.add(1)
        })
    }
}
```

A lock cannot be forgotten or held too long, because the only way in is a
function whose row must be empty:

```
hits.write(fn(m) { m[url] = fetch(url)?.size })
// error: the function passed to `Shared.write` may wait (`Net`), and a lock can't be held across a wait
//   help: fetch first, then write the result
```

A plain local cannot be shared by accident:

```
count := 0
#Tasks {
    loop url in urls { spawn(fn() { count += 1 }) }
}
// error: two tasks write `count` at once
//   help: use `Atomic<Int>`, or return a value from each task and add them up
```

#### Closures

A function passed for the length of a call may change the caller's locals.
A function that is kept for later may not, because the local could be gone
when it runs. The parameter's mark says which:

```
each: fn<T>(xs: [T], f: fn(T)) { … }              // `f` is only used during the call
on_click: fn(b: ^Button, handler: ^^fn() -[UI]>)  // `handler` is taken and kept

total := 0
each(items, fn(x) { total += x })                  // fine
print(total)

on_click(button, fn() { total += 1 })
// error: `on_click` keeps this function, so it can't write `total`, a local of `main`
//   help: keep the count in the app's state and send it a message, or move a value in
```

#### Regions: many small allocations, freed at once

```
result: #Context(alloc: arena()) {
    tree: parse(source)?            // thousands of nodes, each a pointer bump
    evaluate(tree)                  // the block's value leaves the block…
}                                   // …so it is moved out; everything else is freed in one step
print(result)
```

Every allocation inside the block, including those inside libraries, goes to
the arena. A value that leaves the block (by being its result, or by being
stored into something older) is moved out first, so nothing points into
freed memory and no code has to check.

#### Resources and cleanup

```
copy_file: fn(from: Path, to: Path) -[FS]> IOError! {
    src: fs.open(from)?
    dst: fs.create(to)?
    #OnFail { fs.remove(to) }      // only if this function fails
    src.pipe_to(dst)?
}                                   // `dst` closes, then `src`: reverse order, on every exit
```

Memory is freed after a value's last use. Resources (files, sockets, locks)
close at the end of their scope, in reverse order, so closing is
predictable. A `#MustUse` type must be used, and a `#SingleUse` type used
exactly once (a transaction must be committed or rolled back).

#### Unsafe code

```
#Unsafe("the C library guarantees `buf` holds `len` bytes")
from_c: fn(buf: Ptr<U8>, len: Int) -> [U8] { … }
```

Raw pointers, unchecked indexing and foreign calls exist only inside
`#Unsafe`. Each reason is listed by `lang explain --unsafe`, and a package
that uses `#Unsafe` shows that grant to every package that depends on it.

#### What can be expressed, and what it costs

| Pattern | How | Run-time cost against hand-written C |
|---|---|---|
| Tree with owned children | `children: [Node]` | none |
| Tree with parent links | pool; a child stores its parent's ID | one compare per access, removed when the ID is checked once per scope |
| Doubly linked list, LRU | pool with `prev`/`next: ID<T>?` | as above |
| Graph with cycles | pool of nodes; edges as IDs or adjacency lists | as above |
| Two mutable elements | `xs.pair(i, j)` | one compare, removed when provable |
| Disjoint fields at once | separate places by field path | none |
| Disjoint slices at once | `xs.split(at: k)` | none |
| Changing a list while walking it | `retain`, `drain`, an index loop, or a change list applied after | none |
| Text plus slices into it | store spans; `text.at(span)` | one add |
| Zero-copy parsing | `#View` structs | none |
| Callbacks and observers | kept closures capture IDs or moved values | one allocation per kept closure |
| Closure changing local state | functions used during the call may write locals | none |
| Tasks reading parent data | tasks in `#Tasks` read the parent's locals until the block joins | none |
| Shared mutable state | `Shared<T>`, `Atomic<T>`, channels | an atomic count and a lock, as in C |
| Copy-on-write | `Shared<T>` with `make_unique` | one count check |
| Interning | an interner in the context returns `Sym` IDs | one hash per new string |
| Caches | `#Memo`, or a map in a context slot | one hash |
| Memory-mapped data | `mem.Image` with relative offsets `Rel<T>` | bounds and type check once at open |
| Arena-built structures | `#Context(alloc: arena())` | a pointer bump; a copy only for values that escape |
| Lock-free structures | written inside `#Unsafe` in Core, used safely | as hand-written |
| Foreign memory | `Ptr<T>` inside `#Unsafe`, wrapped in safe types | none |
| Intrusive lists over raw pointers | not expressible safely; use a pool, or `#Unsafe` | n/a |

### 3.6 Effects, by example

**The idea in one sentence.** An effect is anything a function does besides
computing its result (reading a file, asking the time, writing a log,
waiting on the network, failing), and a function's *row* lists the effects
it can cause.

```
greet: fn(name: String) -> String { "hello, {name}" }       // pure: no row
stamp: fn(msg: String) -[Clock]> String { "{Clock.now()} {msg}" }
log_in: fn(user: User) -[DB.Write, Clock, Log]> Session { … }
```

A reader knows from the signature alone that `greet` cannot touch the disk,
the network or the clock, and the compiler knows it too.

#### Rows are inferred, and written where readers look

A `priv` function needs no written row; the compiler works it out. For a
public function, `lang fmt` writes the inferred row into the source, so a reader
without tools sees it and a change to it shows up in review:

```
// before `lang fmt`
report: fn(day: Date) -> Report { build(load_sales(day)) }

// after `lang fmt`
report: fn(day: Date) -[DB.Read]> Report { build(load_sales(day)) }
```

If a later change makes `build` send email, the formatter adds `Mail` to the
row and the diff shows it.

#### Declaring an effect, and replacing it in a test

An effect is a trait marked `#Effect`. Calling one of its methods calls
whichever *handler* is installed for the current context.

```
#Effect Clock: trait { now: fn(self) -> Time }

elapsed: fn(start: Time) -[Clock]> Duration { Clock.now() - start }

FixedClock: struct { at: Time }
impl FixedClock.Clock { now: fn(self) -> Time { self.at } }

#Test one_minute: fn() {
    #Context(Clock: FixedClock{at: Time{"2026-01-01T00:00Z"}}) {
        assert(elapsed(Time{"2025-12-31T23:59Z"}) == 1min)
    }
}
```

A program's target installs the real handlers when `main` starts. A
`#Context` block installs others for everything it calls, however deep. No
function had to take a clock parameter, and production code pays nothing for
the test's ability to swap it: when the handler is known at compile time,
the call is a direct call, inlined like any other.

A handler can keep state. This test checks what was logged:

```
#Test logs_failed_login: fn() {
    lines: CaptureLog{}
    #Context(Log: lines, DB: MemoryDB{users: [alice]}) {
        assert_fails(log_in(User{name: "alice", password: "wrong"}))
    }
    assert(lines.text().contains("failed login for alice"))
}
```

#### Effects pass through higher-order functions

```
map: fn<T, U, E>(xs: [T], f: fn(T) -[E]> U) -[E]> [U] { … }

names: users.map(.name)                  // pure, so `map` is pure here
pages: urls.map(fetch)                   // `fetch` uses `Net`, so this `map` does too
```

A function that takes a function has that function's row inside its own,
so one `map` serves pure and effectful callers and the compiler still knows
exactly what each call does.

#### Forbidding effects

```
mix: fn(a: [F32], b: [F32]) -[!Mem.Alloc]> [F32#64] { … }
// error: `mix` may allocate: `mix` → `normalize` → `[F32].push` (line 12)
//   help: write into a fixed array, or take an output buffer
```

A `!` in a row forbids an effect, and the error names the call chain that
reaches it. Packages deny effects the same way for everything they import:
a parser library denied `Net` cannot reach the network, however deep the
call.

#### Failure is an effect

```
parse_port: fn(s: String) -> Int(1..65535) ParseError! { … }

port: parse_port(arg)?                   // pass the failure up
port: parse_port(arg) ?? 8080            // or fall back
port: parse_port(arg)?("reading --port") // or pass it up with a note
if parse_port(arg) == {                  // or handle each case
    Ok(p) -> p
    Err(.Empty) -> 8080
    Err(e) -> return Err(e)
}
```

Failure compiles to an ordinary return value checked by the caller: no
unwinding tables and no hidden jumps. Every place a failure can leave a
function carries a visible `?`.

#### Waiting is an effect nobody writes

```
fetch_both: fn(a: URL, b: URL) -[Net]> {a: Page, b: Page} NetError! {
    #Tasks {
        pa: spawn(fn() { fetch(a) })
        pb: spawn(fn() { fetch(b) })
    }
    {a: pa.value()?, b: pb.value()?}
}
```

There is no `async` or `await`. A function that waits looks like any other
function, and any function may call it. On native targets each task has a
small stack that grows on demand; on targets that cannot switch stacks
(WebAssembly), the compiler turns the functions that can wait into state
machines. The source is the same either way.

#### Generators are an effect too

```
#Effect Emit<T>: trait { emit: fn(self, item: T) }

walk: fn(t: Tree) -[Emit<Int>]> {
    if t == {
        .Leaf(v) -> emit(v)
        .Node(l, r) -> {
            walk(l)
            walk(r)
        }
    }
}

loop v in stream(fn() { walk(tree) }) { print(v) }    // pulls one value at a time
```

`emit` suspends `walk` until the loop asks for the next value. Recursion,
early exits and loops all work, because suspension is the same mechanism
tasks use. A simple generator is the yielding loop: `loop x in xs -> x * 2`.

#### Previewing what a program would do

Because every side effect goes through a handler, a run can swap all of them
for handlers that record instead of act:

```
cleanup: fn(dir: Path, older_than: Duration) -[FS, Clock]> IOError! {
    loop f in fs.list(dir)? {
        if Clock.now() - f.modified > older_than { fs.remove(f.path)? }
    }
}
```

```
$ lang run cleanup.jet --preview -- /var/log 30d
would remove /var/log/app-2026-09-01.log
would remove /var/log/app-2026-09-02.log
2 changes. Run with --apply to perform them.
```

#### What it compiles to

| Effect | Machine code |
|---|---|
| An ordinary effect, handler known at compile time | a direct call, usually inlined |
| An ordinary effect, handler chosen at run time | one indirect call through the context |
| Failure | a return value and a branch in the caller |
| Waiting | a stack switch (native) or a state machine (WebAssembly) |
| Generators | the same suspension as waiting; a yielding loop is a plain iterator |
| A denied effect | nothing at run time; the check is at compile time |

#### What effects express

| Need | Mechanism | Cost |
|---|---|---|
| Exceptions | the failure effect | an error return |
| Async I/O | waiting, never written | a stack switch or a state machine |
| Generators | `Emit`, or a yielding loop | a suspension, or an iterator |
| Dependency injection, mocks | handlers in the context | none when known at compile time |
| Logging, tracing | `Log`, `Trace` and `#Frame` | the handler's work |
| Allocators | `Alloc` in the context | none when known |
| Permissions | rows, and denials per package | none at run time |
| Determinism, replay, time-travel debugging | recording handlers | the recording |
| Transactions | `#Transact` | the log |
| Deadlines, cancellation | context values read at each wait | a check at each wait |
| Retries and timeouts | wrap markers such as `#Policy(retry(3))` | the policy's work |
| Previews | recording handlers | the plan |
| Purity for the optimizer | an empty row | none |
| Backtracking with resumable continuations | not supported; write the search, or use `Emit` | n/a |

Continuations that resume more than once are left out, because supporting
them makes every program keep frames on the heap. A callback from foreign
code has no context; it installs one, or gets the handlers captured when it
was registered.

### 3.7 Errors

An error type is an ordinary enum or struct that implements `Describe`. It
gives two texts: `public()` is safe to show an end user, and `detail()` is
for the operator. `transient()` says whether retrying can help.

```
LoadError: enum {
    NotFound(Path),
    Corrupt{path: Path, line: Int},
}
impl LoadError.Describe {
    public: fn(self) -> String { "your settings couldn't be loaded" }
    detail: fn(self) -> String {
        if self == {
            .NotFound(p) -> "missing file {p}"
            .Corrupt{path, line} -> "{path}:{line}: not valid settings"
        }
    }
    transient: fn(self) -> Bool { false }
}
```

```
$ app                              # what the user sees
error: your settings couldn't be loaded

$ app --verbose                    # what the operator sees
error: /etc/app.json:12: not valid settings
  while reading settings (main.jet:40)
  while starting the server (main.jet:12)
```

The "while" lines are the notes added with `?("…")` on the way up. An HTTP
boundary returns `public()` in the response and logs `detail()`. `panic`
stops the task with a report; it is for broken invariants, never for
expected failures.

### 3.8 Control flow

```
sign: if x > 0 { 1 } else if x < 0 { -1 } else { 0 }       // `if` is an expression

area: if shape == {                                         // pattern table
    .Circle(r) -> r * r * PI
    .Rect{w, h} -> w * h
}

size: if bytes == {                                         // ranges and guards
    0 -> "empty"
    1..1024 -> "small"
    n if n < 1mib -> "medium"
    else -> "large"
}

kind: if n % <> == 0 {                                      // hole table: `<>` takes each arm's value
    15 -> "FizzBuzz"
    3 -> "Fizz"
    5 -> "Buzz"
    else -> "{n}"
}

loop { … }                                 // forever, until `break`
loop queue.len() > 0 { … }                 // while
loop item in items { … }                   // each item
squares: loop n in 1..10 -> n * n         // yields a list
```

A pattern table must cover every case. `break`, `next` and `return` leave
loops and functions. Mixed `&&` and `||` need parentheses.

### 3.9 Key paths, by example

**The idea in plain English.** A key path is the *address* of a field,
written as a value you can pass around. `.title` means "the title field".
`.address.city` means "the address field, and inside it the city field". On
its own a key path does nothing; you hand it to a function, and the function
uses it on whatever values it has. It is like a column name in a
spreadsheet, except that the compiler checks it: a misspelt or renamed field
is a compile error, not a bug found later.

**Why not just write a function?** `fn(b) { b.title }` can only *read* the
title. A key path can read it, write it, print its own name
(`"title"`), be compared with another path, become a database column, or
mark where an error is. Every example below uses one of those abilities.

**Its type.** `.title` on a `Book` is a `Path<Book, String>`: a path from a
`Book` to a `String`. `.address.city` on a `User` is a
`Path<User, String>`. Writing `.name` where a `Path` is expected makes one;
writing it where an enum case is expected names the case. If neither is
expected, the compiler asks for `Path<Book, String>{.title}`.

The examples use these types:

```
Address: struct { street: String, city: String, country: Country }
User: struct { name: String, email: Email, age: Int, address: Address }
Book: struct { title: String, author: Author, year: Int, price: Money }
```

#### 1. Sorting, grouping and finding

```
books.sort_by(.title)                       // A to Z by title
by_author: books.group_by(.author.name)     // [String: [Book]]
oldest: books.min_by(.year)
users_by_city: users.group_by(.address.city)
```

Each call reads one field from every item. The same calls accept a function
when the key is computed: `books.sort_by(fn(b) { b.title.lowercase() })`.

#### 2. Reading and writing through a path

```
field: Path<User, String>{.address.city}

u := User{name: "Ana", …, address: Address{city: "Auckland", …}}
print(u[field])               // prints: Auckland
u[field] = "Wellington"       // writes u.address.city
print(field)                  // prints: address.city
```

`u[field]` reads or writes the place the path names, exactly as
`u.address.city` would; it compiles to the same field offset. The difference
is that the path was chosen somewhere else, so one function can edit any
field it is given.

#### 3. Errors that point at the field

```
Signup: struct {
    email: Email,
    age: Int(13..150),
    address: Address,
    #Check(.address.country.ships_to(), "we don't ship there yet"),
}

if decode<Signup>(form) == {
    Ok(s) -> create(s)
    Err(e) -> show(at: e.at, e.public())      // e.at is a Path<Signup, _>
}
```

```
POST /signup → 422
{"errors": [{"at": "address.country", "message": "we don't ship there yet"},
            {"at": "age", "message": "must be between 13 and 150"}]}
```

The check wrote `.address.country`, so the error carries that path. A web
form highlights that input; a JSON API returns `"address.country"`; a
command-line tool prints `--address-country`. Nobody wrote the field name as
text.

#### 4. Forms that bind to fields

```
profile_form: fn(p: ^User) -[UI]> {
    text_field("Name", p, .name)
    text_field("City", p, .address.city)
    number_field("Age", p, .age)
}
```

`text_field` reads `p[.name]` to show the current value and writes
`p[.name]` when the user types. Its signature is
`text_field: fn<T>(label: String, value: ^T, at: Path<T, String>)`, so
passing `.age` (an `Int`) to `text_field` is a compile error.

#### 5. Undo

```
doc := Doc{title: "Draft 1", body: "…"}
history := History<Doc>{}

history.set(doc, .title, "Draft 2")     // records (.title, "Draft 1")
history.set(doc, .body, "New text")     // records (.body, "…")
history.undo(doc)                       // body goes back
history.undo(doc)                       // title goes back
print(doc.title)                        // prints: Draft 1
```

The history stores each change as a path and the old value. Because the path
is data, the history can also be saved, shown ("changed title"), merged with
another user's changes, or sent to a server.

#### 6. Watching for changes

```
store.watch(.cart.items, fn(items) { redraw_cart(items) })
store.watch(.user.name, fn(name) { set_title("Hello, {name}") })
```

The store calls each watcher only when a change touches its path. A change
to `.cart.total` does not redraw the user's name.

#### 7. Database queries

```
cheap: db.books
    .where(.price < 20nzd && .year > 2000)
    .order_by(.title)
// sent as: SELECT … FROM books WHERE price < 20.00 AND year > 2000 ORDER BY title
```

Where a predicate on `Book` is expected, `.price < 20nzd` builds a
predicate *value* instead of running a comparison: a path, an operator and a
constant. The database library turns it into SQL with the literal as a
parameter. The same predicate filters a list in memory with
`books.where(.price < 20nzd)`.

#### 8. Schema changes

```
User: struct {
    email: Email,
    #Migration(from: 2, steps: [rename(V2.mail, to: .email), add(.age, default: 18)]),
}
```

Old saved data with a `mail` field loads into `email`. If someone renames
`email` later, the migration fails to compile instead of silently losing
data.

#### The rules

- A path can step through fields (`.address.city`), computed fields
  (read-only), list elements (`.items[0]`), map entries
  (`.scores["ana"]`) and optional fields (`.parent?.name`, which reads as
  absent if `parent` is).
- Paths join: `.address` followed by `.city` is
  `Path<User, Address>{.address}.then(.city)`.
- A path costs nothing at run time; it compiles to the field offsets.
- Swift has the same idea (`\Book.title`), as does Kotlin (`Book::title`);
  JavaScript libraries use strings (`"address.city"`), which nothing checks.

### 3.10 Predicates

A predicate is a pure true-or-false expression over a value's fields. Like a
key path, it is data as well as code: the compiler can prove it, run it,
print it, turn it into SQL, or generate test inputs from it. One rule
written once is enforced everywhere the value travels.

```
Booking: struct {
    start: Date,
    end: Date,
    guests: Int(1..12),                                  // a range type is a predicate
    #Check(.end > .start, "the stay must end after it starts"),
}

#Pre(nights > 0)
#Post(result.end == start + nights * 1day)
book: fn(start: Date, nights: Int, guests: Int) -> Booking { … }
```

| Where the rule is used | What happens |
|---|---|
| construction | `Booking{…}` checks it; when the inputs are constants, the compiler checks it instead |
| decoding JSON, forms, command lines | the error names the field by path |
| the database | becomes a `CHECK` constraint; filters become `WHERE` clauses |
| tests | `#Test(for_all: Booking)` generates valid bookings, and invalid ones for error paths |
| documentation and schemas | JSON Schema, OpenAPI and docs show the rule |
| the optimizer | a proved range removes bounds and overflow checks |

### 3.11 Markers, by example

A marker is `#Name` or `#Name(arguments)` written right before its target. A
marker is a struct; its arguments are its fields. What it may do is set by
its methods and their effect rows, from least to most power:

| Role | Declared by | Can | Needs consent |
|---|---|---|---|
| note | no method | be read by tools and reflection | no |
| check | `expand -[]>` that calls `reject` | refuse code, with a registered diagnostic | no |
| generate | `expand -[Meta.Generate]>` | add new items beside its target | no |
| wrap | a `wrap(call)` method | run code around each call at run time | no |
| rewrite | `expand -[Meta.Rewrite]>` | replace the target's body | yes: the root package grants it |

#### A note

```
Owner: struct { team: String, impl Marker { sites: [.Module, .Function] } }

#Owner("payments")
charge: fn(card: Card, amount: Money) -[Net]> Receipt PayError! { … }
```

```
$ lang explain --marker Owner
payments   billing.charge   src/billing.jet:14
```

#### A check

```
NoPrintInLib: struct {
    impl Marker { sites: [.Module] }
    expand: fn(self, target: Module) -[]> {
        loop call in target.calls_to(print) {
            reject(call, "libraries log through `Log`, not `print`")
        }
    }
}
```

```
#NoPrintInLib
parser: module { … print(token) … }
// error: libraries log through `Log`, not `print`  (from #NoPrintInLib)
```

#### Generating code

```
#Describe
Point: struct { x: F64, y: F64 }
```

```
$ lang expand point.jet
Point: struct { x: F64, y: F64 }
// generated by #Describe (point.jet:1)
impl Point.Describe {
    describe: fn(self) -> String { "Point{x: {self.x}, y: {self.y}}" }
}
```

The generated code is ordinary source. It is checked like hand-written code,
the debugger steps through it, and an error inside it is reported at the
marker with the generated line shown.

#### Wrapping calls

```
Retry: struct {
    times: Int,
    impl Marker { sites: [.Function, .Block] }
    wrap: fn<R, E, F: Describe>(self, call: fn() -[E]> R F!) -[E, Clock]> R F! {
        loop attempt in 1..self.times {
            if call() == {
                Ok(r) -> return r
                Err(e) if e.transient() && attempt < self.times -> sleep(100ms * attempt)
                Err(e) -> return Err(e)
            }
        }
    }
}

#Retry(times: 3)
fetch_rates: fn() -[Net]> Rates NetError! { … }
```

```
$ lang expand rates.jet
fetch_rates: fn() -[Net, Clock]> Rates NetError! {
    Retry{times: 3}.wrap(fn() { … original body … })    // from #Retry (rates.jet:14)
}
```

The wrapper's row joins the function's row, so `fetch_rates` now shows
`Clock` (it sleeps between attempts), and a reader learns that from the
signature.

#### Rewriting a body

```
// package.jet of the application
grants: { rewrite: [profiler] }
```

```
#profiler.Count
hot_loop: fn(xs: [F64]) -> F64 { … }
```

```
$ lang expand --marker profiler.Count hot.jet
hot_loop: fn(xs: [F64]) -> F64 {
    profiler.enter(#here)                         // from #profiler.Count
    … each loop body begins with profiler.tick(#here.line) …
}
$ lang explain --grants
profiler   rewrite   granted by package.jet:3
```

A rewrite marker can change what a body does, so the root package must
grant it by name, `lang expand` prints the body that will run, and
`lang explain --grants` lists every grant. Any package can deny any role to
any dependency, and a denial always wins.

#### Markers that hold a clause

Information that other languages put in special grammar is a marker with an
ordinary value as its argument:

```
Order: struct {
    id: OrderID,
    total: Money,
    #States({Pending: [.Paid, .Cancelled], Paid: [.Shipped]}),
    #Check(.total >= Money.zero, "total can't be negative"),
    #Migration(from: 3, steps: [rename(V3.cost, to: .total)]),
}
Handshake: struct {
    #Protocol([Client(Hello), Server(Welcome), Client(Ready)]),
}
```

Before a statement or block, a marker applies to it: `#Defer { … }` runs at
the end of the scope, `#OnFail { … }` only when the scope fails,
`#Transact { … }` rolls back on failure, `#Unsafe("why") { … }` allows raw
operations, `#Context(…) { … }` installs handlers, and `#Tasks { … }` joins
the tasks started inside.

### 3.12 Compile time

The compiler runs the same language while building:

```
CRC_TABLE: #run make_crc_table()          // computed while building, stored in the program

#if target.os == .Windows {
    line_end: "\r\n"
} else {
    line_end: "\n"
}

#loop n in [8, 16, 32, 64] {               // writes four functions
    #{"read_u{n}"}: fn(b: Bytes) -> #{"U{n}"} { … }
}

fields: Point.reflect().fields             // ordinary data about the type
print(fields.map(.name))                   // prints: ["x", "y"]
```

`#code { … }` builds typed code and `#{name}` pastes a value into it.
Compile-time code has no ambient effects: reading a file or the environment
needs a declared grant, and every grant is listed. Markers (3.11) are
compile-time functions over this same machinery.

### 3.13 Concurrency

```
urls: ["https://a.example", "https://b.example", "https://c.example"]

sizes: #Tasks {
    tasks: loop url in urls -> spawn(fn() { fetch(url)?.body.len() })
    loop t in tasks -> t.value()?          // the block's value: each size, in order
}

{send, recv}: channel<Job>()
#Tasks {
    loop i in 1..4 {                      // four workers share one queue
        spawn(fn() { loop job in recv { run(job) } })
    }
    loop job in jobs { send.put(job) }
    send.close()                           // workers finish; the block ends
}
```

- `spawn` starts a task. A `#Tasks` block waits for every task started in it
  before it ends, so tasks may read the block's locals. If one fails, the
  others are cancelled and the failure passes up.
- A detached task, `spawn(…, detached: true)`, may only capture moved,
  frozen or shared values.
- `channel<T>()` gives a sender and a receiver; `select` waits on several.
- `Shared<T>`, `Atomic<T>` and `x.freeze()` are the only ways to share
  (3.5).
- A task inherits its parent's context; a handler says how it splits
  (`impl Fork`), so a per-request log or an arena is split or copied as the
  handler decides.
- `items.par_map(f)` runs a pure function in parallel; the empty row is the
  proof that this is safe.
- Tests run task schedules from a seed, and a failing schedule replays
  exactly.

### 3.14 Performance: reaching hand-optimized machine code

The target is the one Jet's performance gate sets: for each workload, the
compiled program must match or beat hand-written, maximally optimized
machine code in cycles and bytes. No measurement of this design exists; the
claim is a target, judged by Jet's gate as each mechanism is built. The
design is built to reach it in three ways: it gives the optimizer the facts
a hand-writer has, it lets the programmer state what a hand-writer would
choose, and it makes every remaining cost visible and deniable.

#### A worked example

```
#Assert(vectorized)
blend: fn(dst: ^[F32], src: [F32], a: F32) {
    loop i in 0..<dst.len() {
        dst[i] = dst[i] * (1 - a) + src[i] * a
    }
}
```

```
$ lang explain cost blend
blend.jet:4  bounds check on src[i]: src.len() is not known to equal dst.len()
  help: add #Pre(src.len() == dst.len()), or loop over dst.zip(src)
```

```
#Assert(vectorized)
#Pre(src.len() == dst.len())
blend: fn(dst: ^[F32], src: [F32], a: F32) { … }
```

```
$ lang explain cost blend
blend.jet:5  no checks in the loop (one length check at entry, from #Pre)
blend.jet:5  vectorized: 8 lanes (AVX2), 16 lanes (AVX-512), chosen at load time
blend.jet:5  no overlap check: `dst` is written and `src` is read, so they cannot overlap
```

The C version needs `restrict` on both pointers (which nothing checks) or a
run-time overlap test, and a hand-written length check. Here the ownership
rule supplies the first, the `#Pre` the second, and `#Assert(vectorized)`
fails the build if a later change breaks either.

The same facts reach whole programs:

```
#Layout(soa)
Particle: struct { pos: [F32#3], vel: [F32#3], mass: F32 }

step: fn(ps: ^[Particle], dt: F32) -[]> {
    ps.each(fn(p: ^Particle) { p.pos += p.vel * dt })
}
```

`#Layout(soa)` stores the list as one array per field, so the loop reads
only positions and velocities, in lanes. The code that uses `Particle` does
not change. The empty row `-[]>` tells the compiler that `step` touches
nothing but its arguments, so it may split the loop across cores.

#### Facts the optimizer gets for free

| Fact | Comes from | What it enables |
|---|---|---|
| No two pointers overlap, outside `Cell`, `Shared` and `Atomic` interiors | ownership (3.5) | vectorization, reordering of loads and stores, values kept in registers: what C needs `restrict` for and rarely gets |
| Which calls are pure, and what each call touches | effect rows (3.6) | hoisting, removal of repeated work, reordering across calls, parallel loops proved safe |
| Integer ranges | range types, pools with range indexes, predicates | bounds and overflow checks removed; narrower types and cheaper division |
| The exact handler at each call | handlers known at compile time | clocks, allocators and logs inline to direct code |
| The last use of every value | moves | no reference counts or collector; buffers reused in place |
| The whole program | one compilation of the program and its libraries | inlining across modules, no virtual calls where one target exists, layout decided across the program |

#### Choices the programmer states, apart from the logic

- **Layout.** `#Layout(soa)`, `#Layout(packed)`, `#Layout(c, align(64))`,
  hot/cold field splits and `#Layout(double)` change memory layout without
  changing the code that uses the type.
- **Allocation.** Arenas and scratch regions through the context (3.5).
- **Specialization.** Compile-time parameters and `#run` produce code for
  known sizes, types and tables.
- **Lanes and kernels.** Portable SIMD lane types, vectorization by default,
  per-CPU code chosen at load time, and `#Kernel` for accelerators.
- **The last step.** Intrinsics and inline assembly inside the ordinary
  function contract, so a hand-written inner loop sits inside safe code with
  its effects declared.

#### Costs made visible and deniable

- A row can forbid costs: `-[!Mem.Alloc, !Dyn, !Lock]>` fails the build and
  names the call chain that would allocate, call through a pointer or lock.
- `#Assert(vectorized)` on a loop fails the build and names what blocks it.
- `lang explain cost FUNCTION` lists every remaining check, copy, count and
  indirect call, by line.
- Every performance claim is a paired measurement against peer languages and
  against a hand-written assembly reference, compiled from cold.

#### Where it can beat hand-written code

A hand-writer can in principle do anything a compiler does, so "beat" means:
for the same engineering time, on real programs. The compiler applies,
everywhere and on every build, what a hand-writer applies only to the hottest
loop: specialization per call site, layout changes across the whole program,
per-CPU code paths, overlap facts on every pointer, and profile-guided
placement. In the hottest kernels, where a hand-writer does spend the time,
the gap closes with the hand-writer's own tools: lane types, intrinsics and
inline assembly.

#### Costs that remain, and their mitigations

| Cost | When it is paid | Mitigation |
|---|---|---|
| Bounds checks | an index the compiler cannot prove in range | range types, `#Pre`, pools with range indexes, one check hoisted out of a loop; unchecked access in `#Unsafe` as the last resort |
| Overflow traps | arithmetic not proved in range | ranges; explicit `.wrap` and `.saturate` |
| Pool ID checks | each access through an ID | removed between accesses when nothing can remove items |
| Reference counts | `Shared<T>` only | plain counts inside one task; atomic only for types that cross tasks |
| Indirect handler calls | a handler chosen at run time | specialization when known; one indirect call otherwise |
| Task stacks | tasks that may wait | small growable stacks; state machines where stacks cannot switch |
| Code size from specialization | many instantiations | shared bodies in debug builds; size-aware specialization in release |
| Safety reports | a failing check | the report code is shared and kept out of the hot path; the assembly reference carries the same feature |

### 3.15 Boundaries

A function's signature is the schema at every edge of a program. Boundary
markers all implement one `Boundary` trait:

```
UserID: Distinct<Int>

#CLI #HTTP.Get("/users/:id") #Tool
user: fn(id: UserID, verbose: Bool{false}) -[DB.Read]> User NotFound! { … }
```

```
$ app user 42 --verbose
Ana  ana@example.com  Auckland

$ curl localhost:8080/users/abc
400 {"errors": [{"at": "id", "message": "expected a whole number"}]}

$ app tools
user(id: integer, verbose: boolean = false)  reads: DB   changes nothing
```

From one signature come the command-line parser and its help, the route and
its OpenAPI entry, the agent tool and its schema, a typed client for other
programs, a browser form, argument checks from the types' rules, and error
texts by audience (3.7). Safety classes (Part 2, P7) let the route refuse a
destructive effect on GET and let the tool tell an agent which calls change
the world. `#Job(every: 1h)`, `#Test` and `#Export(.Python)` are boundaries
of the same kind.

### 3.16 Tools and agents

- `lang fmt` writes inferred public facts (effects, failures) into
  signatures.
- `lang expand` prints the code as checked, with markers and generated items
  inlined.
- `lang explain` answers why a fact holds: an effect, a cost, a check, a
  failure path, a marker's output, an unsafe block, a grant.
- `lang primer` prints the language and the Core index in about 12,000
  tokens.
- `lang run --preview`, `--apply` and `--undo`; `--record` and `--replay`.
- `lang debug` with reverse steps over a recording; `lang perf` with causal
  and top-down views.
- `lang test` with fault injection, seeded task schedules and inputs
  generated from predicates; a failing `assert` prints every subexpression.
- Every diagnostic has a code, what/why/fix text, a machine form, and a
  teaching note for words from other languages.

### 3.17 One mechanism per meaning

| Meaning | The one mechanism |
|---|---|
| data about code; code from code | markers |
| behaviour around a block or call | a block marker or a marker's `wrap` |
| scoped settings, services, fakes | `#Context` and effect handlers |
| a domain value written in source | a literal head or unit suffix |
| a place inside a value | a key path |
| a rule about values | a predicate |
| a relationship between values | an ID into a pool |
| short-lived access | a view |
| sharing | `Shared<T>`, `Atomic<T>`, `freeze()` |
| everything beyond computing | an effect |
| failure | the failure effect, `E!`, `?`, `??` |
| waiting and generators | suspension, which no code writes; `Emit` for generators |
| an edge of the program | a boundary marker |
| a repeated declaration | `#loop` |
| a repeated statement | the `<: … :>` fence |
| compile-time computation | `#run` |

### 3.18 Syntax choices against Jet

The language takes most of Jet's punctuation, and that is a finding, not a
shortcut: each Jet spelling was set against the best alternative in other
languages, and in most cases Jet's was the better choice. The language
departs from Jet in two kinds of place: where Jet has a special word or a
small grammar for one feature, and where its semantics differ (memory,
failure, generators).

**Where Jet's spelling was kept, and why**

| Construct | Jet | Strongest alternative | Why Jet's wins |
|---|---|---|---|
| Declarations | `name: value`, `name := value` | `let`/`var` (Swift, Rust); `name :: value` (Jai, Odin) | one shape for types, functions, constants and variables, no words, and any definition is found by searching `^name:` |
| Effect row | `-[FS.Read]>` | `uses FS.Read` after the result (Koka writes `<fs> t`) | sits on the arrow, so it is read with the result; no extra word |
| Failure | `-> T E!` | `Result<T, E>` (Rust); `throws E` (Swift) | short, reads as "T, or failure E", and keeps failure out of the result type |
| Write and take | `p: ^T`, `p: ^^T` | `inout p`, `sink p` (Swift, Hylo) | words teach better on first sight, but the marks are short and appear identically in function types (`fn(^T)`) |
| Generics | `fn<T: Ord>`, `decode<User>(…)` | parentheses, types as compile-time arguments (Zig) | parentheses would free `<` from one of its several uses, but generic functions need their type arguments inferred, which a separate list gives cleanly |
| Branching | `if x == { … }` tables | `match x { … }` (Rust); `when` (Kotlin) | one word covers conditions, value tables, type tables and hole tables; the cost is that `==` reads as equality while arms also destructure |
| Lambdas | `fn(x) { … }` | `x => …` (C#, JS); `{ it }` (Kotlin) | one form for every function; key paths (`.title`) and bound methods (`user.save`) cover the shortest cases |
| Typed literals | `SQL{"…"}`, `[Int]{…}`, `Point{…}` | string prefixes `sql"…"` (Scala) | one rule builds structs, collections and checked text |
| Ranges | `1..10` inclusive, `0..<n` exclusive | `..` and `..=` (Rust) | the common case is shortest, and `..<` says what it does |
| Compile time | `#` before the form | `comptime` (Zig), `const fn` (Rust) | one sigil for markers, compile-time code and pastes; all three run while building |
| Pipelines | `\|>` with `<>` | `\|>` passing a first argument (Elixir, F#) | `<>` can go in any argument position |

**Where the language departs from Jet**

| Jet | The language | Why | Proposal |
|---|---|---|---|
| clause grammars: `state`, `protocol`, `validate`/`check`, `migration`, `policy`/`wrap`, `defer` | markers with ordinary values: `#States({…})`, `#Protocol([…])`, `#Check(…)`, `#Migration(…)`, wrap markers, `#Defer { }` | one rule for every clause; libraries can add their own at the same level | P1, P2 |
| `freeze(x)`, `distinct T` | `x.freeze()`, `Distinct<T>` | a method and a type, like their neighbours `x.copy()` and `Shared<T>` | P1 |
| `yield` in a function returning `Stream<T>` | the `Emit<T>` effect | generators use the same suspension as tasks, and any function can emit | P1 |
| `task { }` | `spawn(fn() { })` inside `#Tasks { }` | a library function and a block marker instead of a word | P1 |
| `extern rust "crate" { }` | `#Foreign(.Rust, "crate")` on a module | a marker instead of two words | P1 |
| `it`, the name of an anonymous table subject | none | bind a name instead | P1 |
| `@T` stored links | IDs into pools, and views | keeps "the compiler sees every write" true | P9 |
| mutable globals | values in the context | the same reason | P10 |
| `?` optional on failing calls | `?` required | every way out of a function is visible | P36 |
| no key paths | `.a.b` as `Path<T, V>` | one value for "a place in a value" | P8 |
| fields repeated in every enum case | shared enum fields | write common data once | P19 |
### 3.19 The complete syntax, beside Jet

Jet's spellings come from the syntax registry
(`Compiler/JetFoundation/Data/Syntax/`), the lexer's keywords
(`Compiler/JetLexer/Data/Lexer/Keywords.jet`), the Prelude and examples on
the dev branch, and the decisions named. "Same" means the same spelling and
meaning.

| Construct | Language | Jet today | Status |
|---|---|---|---|
| Line and doc comments | `//`, `///` | same | Same |
| Text with holes | `"a {x}"` | same (`CallablePolicies.jet:5`) | Same |
| Multi-line and raw text | `"""`, backtick fence | same (`Spellings.jet:80-81`) | Same |
| Escapes | `\n`, `\u{H}` | same (`Spellings.jet:82`) | Same |
| Names | any script | same (`Spellings.jet:94`) | Same |
| Statement end | none | none; `;` retired (`Spellings.jet:92`) | Same |
| Trailing comma | allowed everywhere | same (`Spellings.jet:83`) | Same |
| Reserved words | 16 | 21 in the lexer, including `it`, `yield`, `extern` and `None` (`Compiler/JetLexer/Data/Lexer/Keywords.jet`), plus the contextual words of `JET_KEYWORD_LIST` (`PackageFiles.jet:417-492`) | Differs (P1) |
| `true`, `false`, absence | Prelude constants `true`, `false`, `None` | the same spellings, reserved in the lexer (`Keywords.jet`; `CoreSurface.jet:463` spells the absence literal `None`) | Same spelling; Jet reserves them |
| Binding | `name: value` | same (`Spellings.jet:12`) | Same |
| Mutable binding | `name := value` | same (`Spellings.jet:13`) | Same |
| Mutable module global | none; context slots | `name := value` at file scope (`Spellings.jet:14`) | Differs (P10) |
| Function | `name: fn(a: T) -[E]> U F! { … }` | same | Same |
| Lambda | `fn(x) { … }` | same (`Spellings.jet:64`) | Same |
| Bound method value | `value.method` | same (`Spellings.jet:65`) | Same |
| Struct, enum, trait | `Name: struct { … }` etc. | same (`Spellings.jet:18`, `:89`) | Same |
| Enum case by expected type | `.A` | same (`Spellings.jet:18`) | Same |
| Fields shared by all variants | fields on the enum | none | Jet lacks (P19) |
| Impl, structural impl | `impl T.Trait`, `impl [T].Trait` | same (`Spellings.jet:89-90`) | Same |
| Outside method | `Type.method: fn(self)` | same (`CoreSurface.jet:471-474`) | Same |
| Trait constant | `name: Type{default}` | same (`Spellings.jet:89`) | Same |
| Module, import | `name: module { }`, `use { }` | same (`Spellings.jet:12`, `:15`) | Same |
| Visibility | public unless `priv` | same | Same |
| Field default | `name: T{v}` | same (`Spellings.jet:76`) | Same |
| Computed field | `name: T -> expr` | same (`Spellings.jet:17`) | Same |
| Distinct type | `Distinct<T>` | `distinct T` (`PackageFiles.jet:77`; `distinct Int(0..100)` in `Examples/Data/Serde/CodecFieldErrors.jet:11`) | Differs (P1) |
| Range type | `Int(0..100)` | same (D-TYPE2-SPELL1) | Same |
| Ranges | `1..10` inclusive, `0..<n` exclusive | same (`MathLayout.jet:417-422`) | Same |
| Compile-time parameters | `fn<T: Ord>`, `<N: Int>`, explicit `decode<User>(…)` | same (`Spellings.jet:38`; `Examples/Basics/Functions/CallableCategories.jet:8`; `Examples/Data/CodableAutoRules.jet:51`) | Same |
| Computed type | `Name<N: Int>: Bound #run { … }` | same (`Spellings.jet:39`) | Same |
| Typestate | `#States({A: [.B]})` | `state { A -> B }` (`Spellings.jet:19`) | Differs (P1) |
| Protocol | `#Protocol([Client(M), Server(N)])` | `protocol { client: … }` (`EffectsSurface.jet:71-80`) | Differs (P1) |
| Validation and invariants | `#Check(pred, text)` | `validate { check(…) }`; `#Invariant` on `distinct` (D-VALIDATE1, D-REFINE1) | Differs (P1, P5) |
| Contracts | `#Pre(p)`, `#Post(p)` | same (D-PRE-COMPILE1) | Same |
| Schema migration | `#Migration(from: n, steps: […])` | `migration { rename add remove change via }` (`PackageFiles.jet:216-243`) | Differs (P1) |
| Optional, failure contract | `T?`, `E!`, `(A \| B)!` | same (`Spellings.jet:67-68`) | Same |
| List, map, fixed array | `[T]`, `[K: V]`, `[T#N]` with swizzles | same (`Spellings.jet:20`, `:86`) | Same |
| Index-typed pool | `[T#IX]`, `Pool<T>` with `ID<T>` | same (D-ARRAY-INDEX1, D-STATE-HOLDERS1) | Same |
| Record | `{x: 1}` | same (`Spellings.jet:78`) | Same |
| Function type with marks | `fn(^T)`, `fn(^^T)` | same (`Spellings.jet:74`) | Same |
| Stored link | none; handles and views | `@T` (`Spellings.jet:31`, D-MEMREF1; #4500 planning) | Differs (P9) |
| Shared, atomic | `Shared{v}`, `Atomic<T>` | same (D-SHARED-TYPE1, `Spellings.jet:30`) | Same |
| Byte-order numbers | `U32be` | same (D-ENDIAN-TYPES1) | Same |
| Unit literal | `500ms` | same (`Predicates.jet:4-14`, D-UNITLIT1) | Same |
| Checked text head | `SQL{"…"}`, `URL{"…"}` | same (`Spellings.jet:77`, D-UNIFYLIT1; used in `Examples/` and `Core/`) | Same |
| Struct literal, update | `T{x: 1}`, `T{x: 1, ...base}` | same (D-STRUCT-UPDATE1) | Same |
| Empty collection | `[]` | same (D-EMPTYLIT1) | Same |
| Keyed array literal | `{0: 1, 3..5: 9, else: 0}` | same (D-ARRAY-KEYED1) | Same |
| Key path | `.a.b` as `Path<T, V>`; `value[path]` | none | Jet lacks (P8) |
| Pipe | `\|>` with `<>` | same (`Spellings.jet:70-71`) | Same |
| Fallback | `??` | same (`Spellings.jet:69`) | Same |
| Pass failure up | `f()?`, required | implicit; `?` optional unless `#Policy(failures: .Explicit)` (D-FAIL-VISIBLE1) | Differs (P36) |
| Failure frame | `f()?("text")` | same (`ConvertedErrMessage.jet:26`) | Same |
| Copy, early take | `x.copy()`, `x.move()` | same (`Spellings.jet:16`, `:72`) | Same |
| Snapshot | `x.freeze()` | `freeze(x)` (`Spellings.jet:158`, `Examples/Collections/Rows.jet:34`) | Differs (P1) |
| Write and take marks | `p: ^T`, `p: ^^T`, `^self`, in signatures only | same (`Spellings.jet:73`, D-CALLSITE-MARK2; `Examples/Apps/Game/ResourceSchedule/run.jet:7`) | Same |
| Views | `StrView`, `#View` structs, `#ViewOf(param)` | windows exist (list rest patterns, `Spellings.jet:85`); the rest was not checked | Not checked |
| Footprint | `^self.[a, b]` on methods and `#Touches` on blocks | methods only (`Spellings.jet:75`) | Jet lacks blocks (P21) |
| Comparison | `<=>` and the usual operators | same (`MathLayout.jet:531`) | Same |
| Mixed `&&`/`\|\|` | parentheses required | same (#3725) | Same |
| Discard | `.drop("reason")` | same (`PackageFiles.jet:404-411`) | Same |
| Reflection | `x.reflect()` | same (`Spellings.jet:42`) | Same |
| If, pattern table | `if c { }`, `if x == { pat -> … }` | same (`Examples/Basics/PatternMatching.jet:12-14`) | Same |
| Type and hole tables | `if T == { … }`, `if f(<>) > k { … }` | same (`Spellings.jet:87-88`) | Same |
| Loops | `loop`, `loop cond`, `loop x in xs` | same (`FizzBuzz.jet:19`, `AppImages.jet:28`) | Same |
| Yielding loop | `loop x in xs -> e` | same (`Spellings.jet:79`) | Same |
| Generator functions | the `Emit<T>` effect, consumed with `stream(…)` | `yield` in a function returning `Stream<T>` (`CoreSurface.jet:505-510`, `Examples/Collections/Iterators/Generators.jet`) | Differs (P1) |
| Pattern guards | `n if n < 10 -> …` | not checked | Not checked |
| Leave | `break`, `next`, `return` | same | Same |
| Anonymous table subject | none | `it` (`EffectsSurface.jet:222`) | Differs (P1) |
| Statement fence | `<: … :>` | same (`Spellings.jet:96-97`, D-FENCE1) | Same |
| Scope-exit cleanup | `#Defer { }` | `defer` (`CoreSurface.jet:493-499`) | Differs (P1) |
| Failure-only cleanup | `#OnFail { }` | `scope.on_fail` ratified (D-DEFER-FAIL1), absent from dev code | Differs; Jet defect |
| Effect row, pure, deny | `-[FS.Read]>`, `-[]>`, `-[!Mem.Alloc]>` | same (`Spellings.jet:66-67`, D-DENY-COST1) | Same |
| Effect declaration | a trait marked `#Effect` | a struct implementing `Effect` plus a separate provider trait (D-EFFECT-PKGLEAF1, D-CORE-PROVIDER1) | Differs (P3) |
| Context and handlers | `#Context(k: v) { }` | same (`Examples/Concurrency/ContextKeys.jet:25`) | Same |
| Scratch region | `#Context(alloc: scratch) { }` | same meaning (D-CONTEXT1) | Same |
| Unsafe, transaction | `#Unsafe("why") { }`, `#Transact { }` | same (`CoreSurface.jet:521`, `EffectsSurface.jet:154`) | Same |
| Wrapping | a marker with `wrap(call)` | `policy n(…) { wrap(call) { } }` with `#Policy(n(…))` (`CallablePolicies.jet`) | Differs (P2) |
| Frame block | `#Frame("…") { }` | none; `?("…")` and log spans | Jet lacks (P11) |
| Markers | `#N`, `#N(args)`, `#[A, B]`, `#m.N` | same (`Spellings.jet:21`, `:24`, D-MARK-FORM1) | Same |
| Marker declaration, group | struct with `impl Marker`; group | same (`Prelude/Markers.jet`, `Spellings.jet:23`) | Same |
| Marker roles | note, check, generate, wrap, rewrite | same without wrap | Differs (P2) |
| Compile time | `#run`, `#if`, `#loop` | same (`Spellings.jet:35-37`) | Same |
| Code values | `#code { }`, `#{name}`, `meta.*` | same (`Spellings.jet:41`, `:50-59`) | Same |
| Build-time facts, config env | `#here`, `#caller`, `$NAME` in config | same (`Spellings.jet:40`) | Same |
| Spawn | `spawn(fn() { })` inside `#Tasks { }` | `task { }` (`Spellings.jet:154`, `AppImages.jet:68`) | Differs; see P1 |
| Channels | `channel<T>()` | same (`ChannelBuiltin1560.jet:1`) | Same |
| Tests, faults, holes, jobs | `#Test`, `#Test(faults: [])`, `#Todo`, `#Job` | same (D-TESTFAULT1, `EffectsSurface.jet:8`, `MathLayout.jet:885`, `:921`) | Same |
| Assertions | `assert`, `assert_eq`, with a subexpression report | same words (D-CLAIM-WORD1); no report | Jet lacks the report (P15) |
| Foreign code | `#Foreign(.Rust, "base64@0.22") name: module { }` | `extern rust "base64@0.22" { }` (`Examples/Interop/FFI/FFI.jet:11`) | Differs; see P1 |

### 3.20 What remains open

Nothing here proves completeness. These questions have no settled answer:

- Whether `Distinct<T>` and `Int(a..b)` should be one form (a range is a
  distinct type with a predicate).
- How far the predicate prover should go before a check stays at run time;
  the answer sets how many bounds checks remain.
- Whether a `#View` value may be kept in a container owned by an arena, so
  that a parser's tokens can outlive one function call without spans.
- How a handler's `Fork` rule should treat handlers that hold open
  resources.
- How hot patches that change only literals interact with constants the
  optimizer has folded.
