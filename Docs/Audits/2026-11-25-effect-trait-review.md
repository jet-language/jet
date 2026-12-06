# Adversarial review: a service's provider trait becomes its effect

Date: 2026-11-25. Card: #7030.

Subject: owner ballot D-EFFECT-TRAIT1 (greenfield proposal item P3,
`Docs/Proposals/2026-11-24-greenfield-language.md` lines 279-296 and Part
3.6). The ballot asks whether each outside service is declared once, as a
trait that implements `Effect`, so its operations, effect name, leaves,
facts, context slot and fakes share one name. The owner direction of
2026-11-25 is binding. Every downside must be engineered away. Jet must be
able to do everything other languages can as an end result. The design must
be easy to reason about, with friction in proportion to how often a thing is
done, a small and safe beginner surface, and expert control that is opt-in.

Sites were read at dev `35cc4235d3b` (`.agent-worktrees/Main-dev-collectall`).
Probes ran on the installed `jet a0.0.46`, from single files in a scratch
directory that was deleted afterwards. Dev was not built or probed.
Decisions and the card were read with `node Tools/Tower/tower.mjs decision
show` and `card show`. The open ballot D-EFFECT-CLASS1 was read for
consistency. A fresh agent made this review and repaired the ballot in place.
Each verdict below is for the repaired text, and the finding that forced each
repair is stated.

## The strongest existing solutions, at their best

- **Flix library effects** (https://doc.flix.dev/library-effects.html and
  https://doc.flix.dev/filesystem.html). `Fs.FileSystem`, `Fs.FileRead`,
  `Fs.FileWrite`, `Time.Clock`, `Net.Http` and others are effects with
  operations, and each has a default handler, so `main` needs no setup.
  `FileSystem.withInMemoryFS` handles `FileSystem` and removes it from the
  signature, though it adds `Clock` for timestamps. Middleware handlers such
  as `withReadOnly`, `withChroot`, `withDenyList` and `withMemoryOverlay`
  re-raise the operations they allow to the outer handler. This is the
  closest peer to option A, and the draft missed it. Its weakness for Jet is
  that it has no grants or denials over the names: a handler is the only
  control, and nothing like `--allow` exists.
- **Koka** (https://koka-lang.github.io/koka/doc/book.html#sec-handlers;
  Xie and Leijen, "Generalized Evidence Passing for Effect Handlers", ICFP
  2021). An effect is its operations; a handler removes the effect from the
  type of the code it wraps. Evidence passing compiles tail-resumptive
  handlers to a vector lookup and an indirect call. Its weakness is that the
  handler is a closure in scope, not a target-wide default, so the "real
  disk" is itself a handler at `main`.
- **Effekt** (https://effekt-lang.org). Capabilities are passed implicitly as
  second-class values, so a handler cannot escape its scope. That rules out
  the closure-capture problem by construction, at the price of second-class
  functions. Not fetched for this review; reviewer knowledge.
- **Unison abilities**
  (https://www.unison-lang.org/docs/fundamentals/abilities/). An ability
  declares operations, a function's type lists them, and a handler
  interprets them. IO is handled by the runtime. There is no ability
  hierarchy, so read-only files is a separate ability. The draft's sample
  wrote the operation as `now : Nat`; ability operations carry the ability
  in their type, `now : {Clock} Nat`.
- **OCaml 5 effects** (https://ocaml.org/manual/5.3/effects.html). Untyped
  effects with deep and shallow handlers. Fast and general, but nothing in a
  type says which effects a function performs, so a denial has nothing to
  check.
- **Scala ZIO 2 and Kyo**
  (https://zio.dev/guides/migrate/zio-2.x-migration-guide/ and
  https://getkyo.io). `ZIO[R, E, A]` lists services in `R`, provided by
  layers. ZIO 2 removed the built-in `Clock`, `Console`, `Random` and `System`
  from `R` ("default services ... are eliminated from the environment");
  `ZIO.withClock` overrides one for a scope and `TestClock` replaces it in
  tests. That is A's install, untracked. The draft said ZIO is "closest to B";
  that was wrong for ZIO 2, and the note is repaired. Kyo tracks pending
  effects in a type and handles them one at a time.
- **Haskell effectful and mtl** (https://hackage.haskell.org/package/effectful).
  A dynamic effect is a GADT of operations interpreted by a handler; static
  effects skip the handler for speed. A dynamic effect needs `type instance
  DispatchOf Clock = Dynamic`, which the draft's sample omitted.
- **Rust cap-std** (https://docs.rs/cap-std). Capabilities are values: a
  `Dir` handle grants access below it, and ambient functions are not used.
  Option E at its best. Its weakness is threading every handle by hand.
- **Swift swift-dependencies**
  (https://github.com/pointfreeco/swift-dependencies). One key per
  dependency, a live default, and `withDependencies` overrides for a scope;
  `continuousClock` is an `ImmediateClock` in tests. Ergonomic, but nothing
  in a type says a function touches the clock.
- **Go `io/fs` and `testing/fstest`** (https://pkg.go.dev/io/fs and
  https://pkg.go.dev/testing/fstest). `fs.FS` is the interface and `MapFS`
  the in-memory fake, passed as a value. Its weakness: `os.ReadFile` still
  reaches the real disk, and nothing stops it.

## What was settled before this ballot

- D-CORE-PROVIDER1 (ratified): Clock, Files, Transport and LogSink provider
  traits beside the effects, with the stated reason that effects stay
  separate.
- D-EFFECT-HANDLE1 (A): one task-local slot per service, keys `http`, `fs`
  and `process` with traits HTTPTransport, FileSystem and ProcessRunner.
  "Authority stays orthogonal"; "effect leaves are permission names, not
  operations"; release `.Deny` profiles compile the lookup out.
- D-JAI-CONTEXT1: the `#Context` menu holds `allocator`, `logger` and
  `on_stop`.
- D-DECL-TYPES1: an effect is any type with an in-body `impl Effect`.
- D-EFF3 and D-EFFECT-OMIT1: inferred rows; a trait call charges the bound,
  a static call the implementation's own row.
- D-DET1: deterministic code gets an injected Clock.
- D-LINK-MODEL1: static linking is the default; `--linkage dynamic` exists.
- D-EXEC1: Prelude and Core are compiled once per Jet version and linked.
- D-CONTEXT-EFFECT1 = F: the context is an implicit input to every function,
  and reading it is not an effect.
- D-FREESTAND-FACTS1 (A): closed typed profile fields with provider
  identities.
- D-TESTFAULT1 (A): `#Test(faults: [...])`, where the harness fails each
  reachable site once.
- D-EFFECT-ROOT-WORDS1: `Time`, not `Clock`, is the root word.
- D-EFFECT-CLASS1 (open): access facts on leaves, split FS, DB, Net and Env
  leaves, `#Repeatable`.

## Claim 1: one declaration gives each service one name everywhere

Attack. Today a service's facts sit in up to ten places. The draft listed
seven and missed four stores: the runtime World and its drivers
(`Compiler/JetRuntime/Source/World.jet:1-110`,
`Core/Testing/Testing.jet:1685-1708`); the controlled monotonic clock and the
wall and replay overrides (`World.jet:88-100`,
`Compiler/JetRuntime/Source/HostTime.jet:183-200`,
`Compiler/JetCLI/Source/CLI/ProveReplay.jet:153-164`), all consulted by
`Core/Time/Time.jet:2771-2791`; the target capability lists
(`Compiler/Prelude/Facts.jet:358-504`,
`Compiler/JetFoundation/Source/Target/TargetMachine.jet:7-43`); and the
fault schedule with its partial modes (`Compiler/JetRuntime/Source/FaultSchedule.jet`,
98 hooks in 29 files, `Core/Files/Sealed.jet:282-323`). A "one name" claim
that leaves those as second copies is false.

Repair. The table now lists every store. Under A the world, controlled clock
and overrides become installed providers so `now_utc` has one path; slot
faults, including Sealed's modes, become modes of the generated failing
provider; capability rows are generated; allocation faults stay with the
allocator.

Verdict: **failed in the draft; holds after repair.**

## Claim 2: installing a fake drops its effect from the row, soundly

Attack. The draft said the block's row is its body's row without FS, plus the
provider's methods' row, and that soundness rests on a rule that only a
provider may call a runtime leaf. Each case was tried against that text:

- A provider whose operation does more than the bound. The draft's own
  `LoggedFS` printed inside `read_bytes` with a row `-[FS.Read, IO]>`. On
  `jet a0.0.46` this is refused (E0742, `Jet.ImplEffectBoundExceeded`), and
  the draft did not say E0742 would be lifted or kept. If lifted, a call to
  `files.read`, declared `-[FS.Read]>`, would print inside a `!IO` row, a
  `#Transact` body (E0746) and access checks. If kept, `LoggedFS` was invalid.
- A fake that forwards. The draft ran a provider "with the enclosing block's
  provider current", so `context.fs` inside it reached the outer provider. That
  needs a slot swap around every dispatched call, and the forwarded call's FS
  was not charged anywhere the draft named.
- FFI, open-world calls and unknown function values. The draft kept FS for
  FFI and open-world calls but not for a call through an unknown function
  value, which can reach a direct runtime call.
- Tasks started inside the install. They keep the provider, but the draft did
  not say how their bodies are charged.
- Closures that capture a provider and outlive the block. Not addressed.
- Partial grants. A read-only wrapper must leave `FS.Read`, which the draft's
  "drop FS, add the provider's row" happens to give, but only if the wrapper's
  forwarding is charged.
- The "union" of every implementation for a trait value. The spec does not
  say union: a dynamic call is charged the operation's declared row
  (`Docs/Spec/spec.md:3518-3522`).

Repair. E0742 stays: every provider operation fits its declared row, counting
`#FX` lists (`spec.md:2944-2949`). Inside `#Context(fs: v)`, a call that
reaches the fs slot is charged v's own operation's row, which fits the bound,
so an install can only narrow. A trait value's calls count with the declared
row, so FS stays. Every path that does not go through the slot keeps its
effect: direct runtime calls, FFI, open-world calls, unknown function values.
A provider's operations may not reach their own slot; a wrapper holds its
inner provider, read before the block (`ReadOnlyFS{inner: context.fs}`), so
its forwarded call is a trait-value call and keeps `FS.Read`. Tasks keep their
provider and are charged as the block is; a closure called after the block is
charged where it is called. The example code was rewritten to use
`ReadOnlyFS`. A wrapper holding a trait-typed field and a trait operation
with a default body both check and run on `jet a0.0.46` (probe).

Verdict: **failed in the draft; holds after repair.**

## Claim 3: only a provider may call a runtime leaf, and soundness rests on it

Attack. The rule was stated as a sema check over Core with no list of the
runtime rows it covers, and host reads break it: name resolution reads
`/etc/hosts` under Net (`Docs/Spec/Reference/host-reads.md`). If soundness
rested on it, every missed runtime call would be a hole.

Repair. Soundness no longer rests on the rule; Claim 2's per-call rule makes
any direct runtime call keep its effect. Routing Core's services through
providers is a completeness goal of the cutover, and host reads stay with
their own effect's provider, as the ballot now says.

Verdict: **failed in the draft; holds after repair** (as a completeness goal).

## Claim 4: a program that installs nothing keeps today's direct calls

Attack. The draft said the slot is "a link-time constant" when no
`#Context` in the whole program installs a provider, bound "as Scheduler is
bound today" (`Core/Tasks/Tasks.jet:100-114`). Three checks:

- D-EXEC1 compiles Prelude and Core once per version. Core's `files.write`
  can't be specialized per program, so "constant" must mean a symbol the
  linker binds.
- The scheduler binding is weak hooks resolved at static link
  (`Compiler/JetDriver/Source/Driver/SchedulerProvider.jet:1-17, 105-135`),
  not code in `Tasks.jet`. That mechanism works per slot operation.
- `--linkage dynamic` (D-LINK-MODEL1) and `jet dev` live replacement can add
  an install after link, and WASM plugins are separate images.

The draft's cost line, "one slot load and a branch over the provider types",
also needs a type switch the linked Core cannot contain.

Repair. Each slot operation in Core calls one hook symbol. With no install of
that slot in the image the static link binds it to the target provider: the
same direct call as today. Otherwise it binds a generated dispatcher: a TCB
load, a provider-set word load and an indirect call. The task record
(`Compiler/JetRuntime/Source/Context.jet:1-35`) gains one word pointing to an
immutable provider set, so spawn copies one word. `--linkage dynamic` and
`jet dev` always dispatch; `.Deny` release profiles keep hooks direct;
plugins keep their own providers. The build card owes a paired two-program
cell (direct against installed), and the peer-floor cells must not move.

Verdict: **failed in the draft; holds after repair** (unmeasured until the
paired cell runs).

## Claim 5: a static call on a provider charges the trait's bound today

Attack. Probe: a `Store` trait with `save: -[FS.Write]>`, a `Memory`
implementation written `-[]>`, and `Memory{}.save(...)` called from a
`-[!FS]>` function. It checks on `jet a0.0.46`. A static call charges the
implementation's own row (D-EFF3), so the claim was false. A generic
`note<S: Store>` call fails E0749 (`Jet.ProhibitedEffectReached`), and so
does a call on a `Store` value.

Repair. The gap is restated as calls through the trait, in the detail,
explainer, story, option D and the surface's current code, which now defines
`Memory` and the generic `note`.

Verdict: **failed in the draft; holds after repair.**

## Claim 6: a test can run with the disk denied

Attack. The draft's story and gains had a test "run under `--deny=FS`".
`jet test --help` on `jet a0.0.46` has no `--deny` flag, and `#Test`
(`Compiler/Prelude/Markers.jet:681-689`) has only `name`, `faults` and
`expected_fail`. A `#FX(!FS) { ... }` block, which the spec allows
(`spec.md:2905-2908`), fails today (Gap 2).

Repair. The denial is a `-[!FS, !Time]>` row on a test helper that installs
the fakes, and the test calls the helper. This checks today's rules and needs
no new flag.

Verdict: **failed in the draft; holds after repair.**

## Claim 7: denials keep working where no install is visible

Attack. A function `quiet: fn() -[!FS]>` that calls `log.info` checks on
`jet a0.0.46` (probe). Under the draft, if logging reaches a provider slot,
what does the denial see when the caller's install is unknown? The draft was
silent, so it either broke this or let any install escape a library denial.

Repair. Outside a known install, a slot call counts every provider the build
can put in that slot: the target's plus each type installed there anywhere in
the program. That is the sealed set executable builds already use for trait
calls (`spec.md:2698-2704`). Summaries record slot calls as slot calls, and
the executable build rechecks dependency denials with its own set. An install
that breaks a denial elsewhere is an error naming the install; the ballot
lists that as a loss.

Verdict: **failed in the draft (missing); holds after repair.**

## Claim 8: provider state and lifetime are simple

Attack. The draft did not say whether `context.fs` lends or copies, how a
fake records writes the test reads afterwards, or what happens when a task
outlives the block.

Repair. `context.fs` returns a copy, as `context.get` does
(`spec.md:4697`). Fakes keep state in a `Shared` cell (`spec.md:2513-2520`),
so the installed copy and the test's value see one store. Providers are not
lent by reference as allocators are, because tasks keep their provider after
the block.

Verdict: **failed in the draft (missing); holds after repair.**

## Claim 9: the trait form needs no new syntax

Attack. The draft said no keyword or marker is added. Probes on `jet
a0.0.46`: case lines at the top of a trait body, and an `impl Effect` block
inside a trait body, both fail with `Jet.InvalidStatement: Expected a trait
method, associated type or trait constant`. Both are new grammar, so I7 needs
syntax rows ratified with the ballot. `provider:` is a new fact form the
vocabulary scanner refuses today
(`Compiler/JetFoundation/Source/Registry/EffectVocabulary.jet:264-462`, E3010).

Repair. The ballot now says both forms are new and fail today, ratifies them
as syntax rows beside `Compiler/JetFoundation/Data/Syntax/Spellings.jet:83`,
names `provider:` as a scanner change, and lists the loss.

Verdict: **failed in the draft; holds after repair.**

## Claim 10: snake_case slot names fit existing rules

Attack. Context keys are snake_case (`Spellings.jet:280`), and the reserved
names live at `spec.md:4704-4706`. A user key named `fs` would clash. E0761's
text lists the fixed menu ("`#Context` sets `allocator`, `logger` and
`on_stop`", probe).

Repair. Slot names join the reserved names, and E0761's text names them.

Verdict: **holds** (with the reserved-name repair).

## Claim 11: many-instance services stay values

Attack. DB and GPU have many live handles. `Driver` operations
(`Compiler/Prelude/Traits.jet:267-276`) have no rows today, and
`Accelerator.launch` is `-[GPU]>` (`Core/Compute/Compute.jet:472-481`).
Metadata operations such as a device's name or kind need empty rows, which an
effect trait allows since a row may be narrower than its leaf.

Verdict: **holds within limits** (no ambient slot; handles are trait values,
charged the declared row).

## Claim 12: the cutover is complete and its counts are right

Attack. Counts were re-run over git-tracked `.jet` files at dev. `Clock`
358 matches in 107 files; `Clock.new` 91 in 60; `Clock.system` 26 in 24;
`fake_clock` 23; `fake_rng` 15; `#Context(logger` 8; `context.logger` 6;
`faults: [` 100 in 48; `Driver` 151 in 59; rows 12,521 in 2,392 files;
`testing.world(` 12 in 10. The draft's "about 150 uses" of Clock understated
the rewrite. Its "41 FS checks" holds for `Core/Files/Files.jet` only; the
fault hooks are 98 in 29 files. The draft's table missed the stores of Claim
1, `CoreSurface.jet:906-918`, the reserved names, `SchedulerProvider.jet` and
the run notice.

Repair. The cutover table lists every site with today and under A, and the
counts are stated with their scope.

Verdict: **failed in the draft; holds after repair.**

## Claim 13: every amended decision is named

Attack. The draft named four amendments. It missed D-DECL-TYPES1 (a new
declaration form), D-EFF3 (installed-row charging), D-FREESTAND-FACTS1
(generated service rows), D-EFFECT-HANDLE1's orthogonality rule and its keys
`http` and `process`, and the spec's statement that declarations have no
runtime representation (`spec.md:2982`).

Repair. Seven decisions are named with what changes in each.

Verdict: **failed in the draft; holds after repair.**

## Claim 14: it is consistent with D-EFFECT-CLASS1

Attack. That open ballot splits FS, DB, Net and Env leaves, puts access and
`irreversible` facts on leaves, and puts `#Repeatable` on Core's public
functions. The draft did not say where the split leaves live, or how a Net
trait whose operations are sockets meets per-leaf access.

Repair. If both pass, the split leaves are the trait's cases; each operation's
row names the leaf CLASS1 gives the Core function calling it; facts stay in
`impl Effect`; `#Repeatable` also sits on the trait operations and providers
are checked against it. Net keeps D-EFFECT-HANDLE1's level: one exchange
operation per access leaf beside its socket operations, so E0742 stops a fake
from widening an access. If only one ballot passes, the other's leaves stand
unchanged.

Verdict: **holds after repair.**

## Claim 15: the options are fair and none is missing

Attack. The cheapest one-declaration design was missing: A's traits, names,
slots, generated lists and binding, with no row narrowing, which is
D-EFFECT-HANDLE1's ratified rule. Without it the ballot compared A only
against designs that keep two names or drop slots. Option D's code comment
`// t=5` was checked and is correct. Its "still charged FS.Write" comment on
a static call implied the trait's bound is charged; that call is charged the
implementation's own row, which there says FS.Write (Claim 5). Option E said D-CONTEXT-EFFECT1's implicit context
input is lost; only its service role is.

Repair. Option F is added with an honest case: no new row rule and no sealed
set for slot denials, at the cost of the card's gap. D's and E's texts were
corrected, and every option has a reason not chosen in both the main and the
surface recommendation.

Verdict: **failed in the draft; holds after repair.**

## Claim 16: peers are stated fairly

Attack. Flix, the closest peer, was missing; the ZIO note described ZIO 1;
the Unison and effectful samples were not valid code.

Repair. Flix is first in the comparisons and the in-the-wild block; the ZIO
note cites the ZIO 2 migration guide; the samples are fixed.

Verdict: **failed in the draft; holds after repair.**

## Claim 17: the plain-language text is clear

Attack. The explainer and story said a test "runs under `--deny`" (false) and
that an install "drops FS" (only for a fake that does no file work). Lint
found sentences over 32 words and surface prose over its limit.

Repair. The text says a fake narrows the row and a forwarding wrapper keeps
what it forwards. Lint now reports both gap lists empty.

Verdict: **holds after repair.**

## Gaps

1. The plain-word table (`Compiler/JetFoundation/Source/Policy/Authority.jet:288-321`)
   stays a hand map for every effect. Moving it is outside this ballot and is
   stated there.
2. Today's code, `jet a0.0.46`: `#FX(!FS) { ... }` fails with
   `Jet.MarkerArgumentMismatch: \`#FX\` arguments do not match
   \`FX(Effect...)\``, though `spec.md:2905-2908` allows `!E` in block lists.
   The marker is `FX: struct { grant: [Effect] }`
   (`Compiler/Prelude/Markers.jet:574-580`). A positive `#FX(IO) { }` block
   works. Not probed on dev. It needs its own card.
3. Dev was not built or probed; every probe ran on `jet a0.0.46`.
4. A denial covers Core's file functions. A child process is checked as Exec
   and foreign code as FFI; neither is confined by an install.
5. The build card owns the full operation list of each trait and the paired
   direct-against-installed performance cell.
6. Sealed's partial-fault modes (short reads, early ends, interruptions) need
   a design as modes of the generated failing provider; the ballot names the
   move, not the mode set.
7. Effekt and OCaml were not fetched; their entries are reviewer knowledge.
8. This audit must move to `Docs/Audits/` for card #7030.

## Cutover owned by this ballot

The Prelude service effects become traits with leaf cases and operations;
GPU and Accelerator, and DB and Driver, merge; Log and Secret become traits.
The Clock struct goes, with every use rewritten (358 matches in 107 files),
and `fake_clock` and `fake_rng` become FixedTime and SeededRand providers.
The world, controlled clock, wall and replay overrides become providers.
String-keyed fault hooks (98 in 29 files) and Sealed's modes become the
generated failing provider. The `#Context` menu, E0761 text,
`CTX_FIELD_LOGGER`, reserved names, MachineFacts `row()`, the Facts and
TargetMachine capability lists are generated or deleted. The vocabulary
scanner learns the trait form and `provider:`. Each slot operation gets a
link-bound hook beside the scheduler's. Core service bodies call
`context.<slot>`. `jet inspect rights` and the run notice list installs.
The spec's effect, trait-effect and context chapters and the syntax rows are
rewritten. Rows, manifests and flags keep their spelling. The ballot's
cutover table lists each with paths and line ranges.

## Summary

The draft had the right core, one declaration per service with fakes that
narrow the row. Its soundness argument did not hold: a provider could print
inside an operation it was bound to, forwarding ran through a slot swap,
dynamic calls were misread as a union, and denials without a visible install
were undefined. Its claim that a static call charges the bound was false. It
said no new syntax was needed, and `jet test` has no `--deny`. It missed four
second stores, three amended decisions, the closest peer and the
one-declaration option without narrowing.

All of it is repaired in the ballot, which now lints with both gap lists
empty. A stays recommended over F because only A closes the card's gap, and
keeping E0742 makes its narrowing sound. The ballot is ready to post once
this audit lands in `Docs/Audits/`.

---

## Addendum (2026-12-03): Wave 3 alignment with ratified `D-EFFECT-TRAIT1=A`

This audit has been ported verbatim from `master` to `dev` (closing Gap 8). Since 2026-11-25, owner ballot **`D-EFFECT-TRAIT1=A`** ("One `#Effect` trait per service") was ratified and three foundation waves landed on `dev`. This addendum records what landed in Waves 1–2b and sets the binding Wave 3 cutover list required to finish `#7030 #2–#4` honestly.

### A.1 What already landed on `dev` (Waves 1, 2a, 2b)

| Wave | Commit (`dev`) | Date | Landed scope |
|---|---|---|---|
| **Wave 1** | `db2a7b236ba` | 2026-11-26 | Compiler `#Effect` provider traits, `#Context` discharge plumbing, and generic `Emit<T>` foundation. |
| **Wave 2a** | `15047772263` | 2026-11-26 | Added `Core/Effects/Providers.jet` with 9 `#Effect` provider traits (`Clock`, `FileSystem`, `Random`, `Environment`, `Console`, `Logger`, `Network`, `Database`, `ProcessRunner`) and ambient `default:` providers (`SystemClock`, `HostFS`, `SystemRandom`, `HostEnvironment`, `HostConsole`, `HostLogger`, `HostNetwork`, `HostDatabase`, `HostProcessRunner`); single-source effect prose; golden `Examples/ErrorsAndEffects/Effects/EffectProviderTraits.{jet,out}`; UI snapshots `context_effect_non_swappable_trait_e0782`, `context_effect_handler_mismatch_e0762`, `context_effect_borrow_pin_e0204`; spec/reference updates. |
| **Wave 2b** | `8a6b0004817` | 2026-11-26 | Deleted bespoke `Compiler/JetDriver/Source/Driver/SchedulerProvider.jet` (146 lines) and replaced it with table-driven `TargetProviders.jet`; consolidated `Compiler/JetFoundation/Source/Target/TargetMachine.jet:jet_target_capability_name` and `Core/Target/Target.jet:MachineFacts.row()` onto `Compiler/Prelude/Facts.jet`; marked `core.tasks.Scheduler` and `core.mem.Allocator` as `#Effect`; added `SteppingClock`, `ReplayClock`, and `WorldClock` provider adapters in `Core/Effects/Providers.jet`; moved `action`/`root_action` to inherent methods so `EFFECT_CANONICAL_MODULE` parses with zero `E0907` errors. |

### A.2 Binding Wave 3 cutover list (remaining gap to close `D-EFFECT-TRAIT1=A` & `#7030 #2–#4`)

Waves 1–2b proved the `#Effect` trait + `#Context` mechanism in parallel with the legacy effect declarations, leaving four concrete gaps on live `dev` that Wave 3 MUST close before `#7030` can complete:

1. **Unify duplicate `Prelude/Effects.jet` vs `Core/Effects/Providers.jet` names into single `#Effect` traits + sub-traits:**
   - Live `dev` still declares two separate names per service:
     - `Compiler/Prelude/Effects.jet` (`Net`, `FS`, `IO`, `Time`, `Rand`, `Env`, `Exec`, `GPU`, `FFI`, `Browser`, `Panic`, `Mem`, `Unsafe`) + `Core/Effects/Effects.jet` (`DB`, `Log`, `Secret`)
     - vs `Core/Effects/Providers.jet` (`Clock`, `FileSystem`, `Random`, `Environment`, `Console`, `Logger`, `Network`, `Database`, `ProcessRunner`).
   - Wave 3 must collapse each service into **one `#Effect` trait** (with leaf sub-traits aligned to `D-EFFECT-CLASS1=A`'s `Reads`/`Adds`/`Replaces` leaves on `#7035`) so effect rows, manifests, `--allow`/`--deny`, and `#Context` install the exact same name, deleting the parallel duplicate definitions.
2. **Wire Core service functions through `#Effect` providers so `#Context` discharges them:**
   - Today Core service modules (`Core/Files/`, `Core/Time/`, `Core/Random/`, `Core/Sys/`, `Core/Net/`, `Core/DB/`, `Core/Log/`) still invoke direct runtime leaves rather than dispatching through their `#Effect` provider trait. As a result, `#Context(Clock: FixedClock{...})` only discharges direct `Clock.now()` calls, not `time.now()` / `files.read()` / etc.
   - Wave 3 must route Core service operations through their unified `#Effect` provider trait so installing a fake in `#Context` discharges the corresponding Core calls while keeping `E0742` (`ImplEffectBoundExceeded`) narrowing strict (Claim 2).
3. **Static specialization in `Compiler/JetIR/Source/BuildTraits.jet:902-975` + paired performance cell:**
   - Live `ir_effect_call` (`Compiler/JetIR/Source/BuildTraits.jet:922-975`) unconditionally emits a runtime `jet_ctx_value_find` context-chain lookup (`:957`) and branches to the stack-allocated `default:` provider (`:968-975`) or dynamic `TraitBox`/local-handler dispatch.
   - Wave 3 must add static specialization at O1/O2 (binding direct/inlined calls when no `#Context` install for that `#Effect` exists in the program or when the handler type is statically known in lexical scope, preserving dynamic dispatch under `--linkage dynamic` and `jet dev` per Claim 4) and run the paired two-program performance cell (direct vs installed, plus peer-floor verification) owed by Claim 4 and Gap 5.
4. **Retire duplicate runtime/test stores & the Stage-1 `AllocatorHandler` bridge:**
   - **`Compiler/JetRuntime/Source/World.jet` & `Core/Testing/Testing.jet:284,288,1699`:** migrate callers of `testing.fake_clock` (`:284`), `testing.fake_rng` (`:288`), and `DeterministicWorld` TLS clock/env/store cells (`World.jet:38-69`, `LogicalEnvironment.jet:6-186`) onto `#Context` providers (`SteppingClock`/`FixedClock`/`WorldClock`, `SeededRandom`, `MemoryEnvironment`), then delete the duplicate TLS state.
   - **`Compiler/JetRuntime/Source/HostTime.jet:7-200` & `ProveReplay.jet`:** retire separate `time_host_root` wall/replay override hooks once `ProveReplay` installs `ReplayClock` via `#Context`.
   - **`Compiler/JetRuntime/Source/FaultSchedule.jet` (`:10-109`):** retire string-keyed runtime fault-schedule hooks (and `Core/Files/Sealed.jet` partial-fault branches) into modes of the generated failing `#Effect` provider.
   - **Stage-1 `AllocatorHandler` bridge:** delete `#Builtin.Role(.AllocatorHandler) priv __allocator_handler` (`Core/Mem/Mem.jet:370`), `AllocatorHandler` (`Core/Builtins/Builtins.jet:326`), and `sema_stmt_context_allocator_handler` (`Compiler/JetSema/Source/Sema/Statements/ContextBlocks.jet:479,580-590`) once `core.mem.Allocator` dispatches purely through the unified `#Effect` provider path.
5. **Repo-wide migration & proof (`#7030 #3–#4`):** Migrate every effect row, manifest authority list, diagnostic text, example, spec section, reference page, and editor grammar to the unified names in one cutover; prove O0/O1/O2/comptime/web parity plus the targeted close gate.
