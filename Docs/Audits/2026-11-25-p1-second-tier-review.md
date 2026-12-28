# Adversarial review: the second tier of greenfield item P1

Date: 2026-11-25. Card: #7003 (c0aq9dry).

Subject: four owner ballots for the second tier of greenfield proposal item
P1 (`Docs/Proposals/2026-11-24-greenfield-language.md` lines 227-238). Each
ballot decides one word on its own: D-FOREIGN-MARKER1 (`extern rust` against
a `#Foreign` marker), D-TASKS-SPAWN1 (`task` against `spawn` in a `#Tasks`
block), D-YIELD-EMIT1 (`yield` against an `Emit<T>` effect) and D-TABLE-IT1
(the table subject `it`). The owner direction is binding. Each word is judged
honestly: today's form stays where the change is worse for users, and
otherwise the change's downsides are engineered away. Friction is in
proportion to frequency, and the beginner surface stays small and safe.

Sites were read at dev `de8a554abe1` (`.agent-worktrees/Main-dev-collectall`).
Probes ran on the installed `jet a0.0.46 (c137227f92)`, from single files in
a scratch directory that was deleted afterwards. That build writes bindings
as `x := 0` where dev writes `^x: 0`; the probes used the installed spelling.
Dev was not built or probed. Decisions and cards were read with
`node Tools/Tower/tower.mjs decision show` and `card show`. Counts used
`git grep` on dev, outside comments and strings unless stated. A fresh agent
made this review and repaired each ballot in place. Each verdict below is for
the repaired text, and the finding that forced each repair is stated. All
four ballots lint with both gap lists empty.

## The strongest existing solutions, at their best

The ballots cite these sources; this review did not refetch them. Entries
marked as reviewer knowledge were not checked against a source.

- **Manifests hold versions; source only imports.** Swift Package Manager
  (https://docs.swift.org/package-manager/PackageDescription/PackageDescription.html),
  Go modules with cgo (https://pkg.go.dev/cmd/cgo) and Cargo keep every
  version in one manifest. A tool reads all dependencies without scanning
  source. Rust's `extern "C" { }` block
  (https://doc.rust-lang.org/reference/items/external-blocks.html) names an
  ABI, never a crate or a version. Zig's `@cImport`
  (https://ziglang.org/documentation/master/#cImport) and Kotlin/Native's
  cinterop (https://kotlinlang.org/docs/native-c-interop.html) declare C
  through a builtin or tool. None gives one foreign language its own keyword.
- **Go's `go` statement** (https://go.dev/ref/spec#Go_statements). One
  keyword before a call starts work with no lambda. It is the shortest form
  for the most frequent concurrency line.
- **Kotlin structured concurrency**
  (https://kotlinlang.org/docs/coroutines-basics.html). `coroutineScope { }`
  and `launch { }` are library functions taking lambdas, so the language has
  no concurrency syntax. The scope joins its children.
- **Swift concurrency**
  (https://docs.swift.org/swift-book/documentation/the-swift-programming-language/concurrency/).
  `async let` covers a fixed set with no closure; task groups take closures
  for a dynamic set.
- **Delegating generators.** Python's `yield from` (PEP 380) and
  JavaScript's `yield*` let a generator hand its caller a helper's values in
  one line. Reviewer knowledge: in CPython each value still passes through
  every delegating frame, so the cost per value grows with depth, though each
  step is cheap.
- **Kotlin sequences and flows** (https://kotlinlang.org/docs/sequences.html).
  `sequence { yield(x) }` and `flow { emit(x) }` are library calls. A helper
  written as an extension on the scope yields into the caller's sequence, so
  recursion hands each value over once.
- **Effect handlers.** Effekt, Koka and OCaml 5 build generators from an
  effect and a handler; a handler turns any function that performs the
  effect into a stream. Reviewer knowledge; not fetched.
- **Named match subjects.** Kotlin binds a `when` subject with
  `when (val x = f())` and keeps `it` for lambdas
  (https://kotlinlang.org/docs/control-flow.html). Rust and Swift name a
  matched value with an identifier pattern or `case let`. None gives a match
  subject an implicit name.

## What was settled before these ballots

- D-FFI-RUSTIMPORT1=A (2026-10-30, card c08rdp62, plan lane): hand-written
  imports use one form for every language, the dependency in package.jet and
  the rows in `#Import module <lang>.<name>`. Not built. Card #6951 (frozen)
  cites it, but its criteria c2 and c4 still say `extern rust`. Card
  c0ru6u3t, user Rust crates, is frozen.
- D-FFI-EFFECTS1: a C call records `FFI.C("<lib>")`; a written `#Import`
  with no row descriptor reaches every effect and needs a library grant
  (`Docs/Spec/spec.md:5250-5271`).
- D-FFI-INLINE1, D-FFI-ONE1, D-FFI-BINDER1, D-FFI-LANG1, D-FFI-EXPORT3,
  D-FFI-VOUCH1 and D-FFI-CAP1: the rest of the foreign family.
- D-CONC-SPAWN1=D (2026-08-06): `task`, `task.all`, `task.race`, `task.any`
  and `task.group`, from the owner's own feedback. Its text says "Only task
  becomes a reserved word". Its option B, a block plus a library spawn with
  a lambda per child, lost.
- D-STREAMYIELD1=A (2026-07-01): the keyword `yield` and the type
  `Stream<T>`. D-ONCE-WORD1=A (2026-08-07): `stream` and `yield` each mean
  one thing, and a collecting loop is never called yielding.
- D-CONC-STREAM1=A, D-COROUTINE1=A and D-ITERATOR-FAIL1=A stand under every
  option.
- D-UNSAFE-EFFECT (ratified): at a reviewed boundary only the known
  component leaves a row, and an unknown row `E` stays `E`. Not built.
- D-LOOP-SUBJECT1=A (2026-08-04): bare members for bindingless loops; its
  "named `it` subject" option lost. D-SCRIPT-ONELINER1 (2026-10-29) and
  D-LAMBDA-SHAPE1 (2026-11-01) refused an implicit `it` elsewhere.
- D-IFHOLE2=A (2026-11-15): the plain header `if subject == {` for any
  subject, with no existing table changing.
- D-SURFACE-BUDGET1=A: ballots show before and after counted surface
  (`Tools/Agent/surface_budget.tsv`: keywords 21, markers 80, lexical forms
  87, facts 54).

## Cross-cutting claim: retiring a word frees it

Attack. Every draft that frees a word said it "leaves the reserved words".
`Compiler/JetLexer/Data/Lexer/Keywords.jet:2` says "A retired word stays
reserved in the lexer, but no grammar rule accepts it". A probe of a retired
word, `take: 1`, gives `Jet.InvalidStatement: Expected a value, found
'take'`. Marking a row `retired: true` frees nothing. `Tools/Agent/SurfaceBudget.jet`
counts only rows with `retired: false`, so the count would drop while the
name stayed unusable.

Repair. Each option that frees a word now deletes the lexer row. The old
spelling is taught by the registered `jet fix` rewrite
(`Compiler/JetFoundation/Data/Syntax/Spellings.jet:101-109`), not by a
reserved word. Each ballot states before and after counts.

Verdict: **failed in the drafts; holds after repair.**

## D-FOREIGN-MARKER1

### Claim 1: the proposal re-asks a settled choice, and A reaffirms it

Attack. `node Tools/Tower/tower.mjs decision show D-FFI-RUSTIMPORT1` gives
option A as quoted above. The draft said "No card builds it". Card c08rdp62
holds the ruling in the plan lane, and no build card has a criterion for it.
Probes: `#Import rust.base64: module { }` fails with Jet.InvalidStatement
(E0003), "A C module path starts with `c.`, found `rust`". The draft wrote
only "E0003".

Repair. The ballot names the cards and their lanes and the full diagnostic.

Verdict: **holds after repair.**

### Claim 2: use counts

Attack. Recount: line-start `extern rust` blocks are Tests 51, Examples 1,
Tools 1 (`Tools/AgentEval/DomainFoundations/PrimBridges/Pkg/rust_run.jet:1`),
Docs 1 (`Docs/Spec/Reference/syntax-surface.jet:694`), 54 in all; 16 `.case`
lines in 12 files; one `extern c { }` refusal fixture. These match. The
`#Import c.` count missed one Jetpack block
(`Jetpack/Integrations/Source/Foreign/Binders/Octave.jet`).

Repair. The count is Examples 13, Tests 108, Tools 3 and Jetpack 1.

Verdict: **holds after repair.**

### Claim 3: the cutover is a parser change and a rewrite

Attack. The draft said the implementation names the form in 18 Compiler
files and 6 Jetpack files. That counts the text `extern rust`. The AST item
behind it, `Item.ExternRust`, appears on 358 lines in 124 Compiler files and
in 7 Jetpack files, mostly arms of exhaustive item matches such as
`Compiler/JetSema/Source/Sema/Calls/Direct.jet:1470` and
`Compiler/JetSema/Source/Sema/Effects/Checks.jet:2062`. The cost was
understated about sevenfold.

Repair. The ballot gives the 124-file count, lists the Jetpack readers and
the diagnostics, and adds the merged item to A's costs.

Verdict: **failed in the draft; holds after repair.**

### Claim 4: A gives one foreign form (I8)

Attack. "A design is the whole mechanism." The draft's A let the `#Import`
head accept a rust root but kept two AST items:
`CModule{kind, lib, path_span, functions: [ExternFn], span}`
(`Compiler/JetFoundation/Source/AST/Items.jet:428`) and
`ExternRustBlock{crate_spec, crate_span, functions: [ExternFn], span}`
(`Items.jet:831`). One spelling over two mechanisms is a second mechanism.

Repair. A merges them into one import-module item keyed by language root,
which they already nearly are since both hold `[ExternFn]`, and deletes
`Item.ExternRust` with its arms.

Verdict: **failed in the draft; holds after repair.**

### Claim 5: A builds the ratified ruling

Attack. The ruling says `<lang>`, every language. The draft's A covered rust
only, which narrows the ruling without saying so.

Repair. The head accepts any root the FFI list names
(`Compiler/Prelude/Effects.jet:73-98`, 24 languages). A root with no bridge
for hand-written rows is refused with a new error naming the roots that have
one, today c and rust.

Verdict: **failed in the draft; holds after repair.**

### Claim 6: A changes nothing but the shape

Attack. Missing context is a failed claim. Under one form the C grant rule
(`spec.md:5250-5271`) applies to rust rows. A Rust call records
`FFI.Rust("<crate>")`, and a written `#Import` with no row descriptor needs
the grant. Today's typed Rust rows charge no FFI leaf: `FFI.Rust` appears
nowhere in `Compiler/JetSema` [INFERENCE from the search; not probed, since
this machine has no cargo]. So A changes behaviour: every package calling a
crate gains a grant. The C overlay rule (`spec.md:5229-5242`), where an
`#Import` overlays the generated `#Bindgen` union, was also unstated.

Repair. A's example grants `FFI.Rust("base64")`, `jet fix` adds the grant,
and the grant is listed as a loss with its mitigation. The overlay rule is
stated for a future Rust binder.

Verdict: **failed in the draft; holds after repair.**

### Claim 7: extern and rust leave the language

Attack. Only `extern` is a lexer word. `rust` is a listed registry word
(`PackageFiles.jet:423-425`) and a reserved import root: `use b64:
rust.base64` with no `#Import` gives Jet.ReservedRootShadowed, "'rust' is
reserved for first-party or foreign packages". It stays reserved under every
option.

Repair. The ballot says `extern` stops being reserved and `rust` stays an
import root, as `c` is. Keywords: A 20, B 20 with markers 81, C 21.

Verdict: **failed in the draft; holds after repair.**

### Claim 8: the deps row works

Attack. Jetpack already parses `lang@"ref"` into `DepSource.Foreign`
(`Jetpack/PackageModel/Source/Manifest/Blocks/Dependencies.jet:177-192`) and
locks `LockSource.Foreign{language: "rust", reference: "base64@0.22.1"}`
(`Jetpack/Integrations/Source/Foreign/RustBridge/BridgeCache.jet:600`,
`Jetpack/PackageModel/Tests/LockRoundTrip.jet:534`). A probe with an
in-file header `deps: { base64: rust@"base64@0.22" }` beside a C import ran
and printed 7. No Rust call ran: cargo is absent here, and today's form gives
Jet.MissingCargo.

Repair. The ballot cites the parser and lock form.

Verdict: **holds within limits** (the row parses; the bridge reading it is
unbuilt).

### Claim 9: B is stated at its best

Attack. The draft's B left two forms but did not say that `#Foreign` could
also take C. That would give one form at the cost of about 125 `#Import c`
blocks and versions kept in source. Probe: `#Foreign(.Rust, "base64@0.22")
b64: module { ... }` fails with "Something unexpected appeared after this
line, found `=`", so B's marker and row grammar are both new.

Repair. The ballot states B's best case and its marker count.

Verdict: **holds after repair.** A stays recommended: it is the owner's own
ruling, it reuses the C form and the deps rows Jetpack already locks, and it
adds no marker.

## D-TASKS-SPAWN1

### Claim 1: re-asking D-CONC-SPAWN1 is fair, and A reaffirms it

Attack. The decision record confirms option D came from the owner's
feedback and that its option B, the lambda-per-child shape, lost. The
proposal's best case, concurrency as a library with no syntax as in Kotlin,
is stated.

Verdict: **holds.**

### Claim 2: task is a reserved word

Attack. D-CONC-SPAWN1's text and the comments at
`Compiler/JetFoundation/Data/Syntax/Spellings.jet:153` and
`PackageFiles.jet:461` call `task` reserved. The lexer's 21 words do not
include it, and the parser reads it only before a task form
(`Compiler/JetParser/Source/Parser/Statements.jet:659`, `2154`). Probes:
`task: "write the report"` prints; a user `fn task(n)` gives `task(4)` 8,
`task (size("abc"))` 6, and `task size("abc")` joined 3. Retiring the word
frees no name. The draft did not reconcile the ruling's text with the build.

Repair. A confirms the contextual status and corrects the two comments.

Verdict: **failed in the draft; holds after repair.**

### Claim 3: use counts

Attack. The draft gave about 1,150 spawn forms. A broader pattern finds
about 1,270 (Compiler 263, Core 43, Jetpack 30, Tools 43, Examples 94,
Tests 779, Docs 20). Combinators are about 490. The compiler has 233 lines
`name: task …`, 99 of them `head: task`.

Repair. Both counts are given with their patterns.

Verdict: **holds after repair.**

### Claim 4: spawn would still be compiler-owned

Attack. `Compiler/JetFoundation/Source/AST/Expressions.jet:619-676` lowers
each task form to a one-argument call on a receiver no source can spell, and
says "The language owns them": the lambda gets task capture rules. A Prelude
`spawn` would need the same rules.

Verdict: **holds.**

### Claim 5: B shrinks the surface

Attack. B keeps keywords at 21 and adds `#Tasks`, markers 80 to 81. The
draft did not state this.

Repair. The counted surface is stated per option.

Verdict: **failed in the draft; holds after repair.**

### Claim 6: B's other costs

Attack. A named `task.all {first: …, second: …}` returns a record that a
library function could build only from a typed record of lambdas, and no
such generic exists [INFERENCE]. Probe: B's program gives
Jet.UnknownAppliedRule for `#Tasks` and Jet.UnknownFunction for `spawn`, as
expected for unbuilt syntax. Both forms lower to the same hidden call, so
performance is equal [INFERENCE from the lowering].

Verdict: **holds within limits.** A stays recommended: the change is worse
for users on the most frequent concurrency line, and it was rejected in
this shape before.

## D-YIELD-EMIT1

### Claim 1: deep re-yield is quadratic (5427 ms against 50 ms)

Attack. Reproduced as whole `jet run` wall times, build included:

| Program | This review | Drafter |
|---|---|---|
| recursive re-yield, depth 3000 | 4797 ms, 5085 ms | 5427 ms, 5093 ms |
| recursive re-yield, depth 1500 | 1111 ms, 1098 ms | not run |
| flat loop of 3000 values | 100 ms, 99 ms | 50 ms, 48 ms |
| plain `1..3001` loop, no generator | 134 ms | not run |

Doubling the depth gives about 4.4 times the time, which is the quadratic
copy. The flat loop costs no more than the plain loop, so its generator work
is hidden in build time, and "a hundredfold" compared a build-dominated time.
Memory was not measured.

Repair. The ballot gives the measured figures, drops "hundredfold" and owes
the build card a paired two-program cell (depth-3000 walk against the flat
loop, before and after).

Verdict: **failed in the draft; holds after repair.**

### Claim 2: generators already use task suspension

Attack. `Compiler/JetRuntime/Source/Generator.jet:1-6` runs each producer as
a scheduler child task, and `Compiler/JetIR/Source/BuildGenerator.jet:1-8`
builds the factory. The proposal's first gain already holds.

Verdict: **holds.**

### Claim 3: Emit<T> is no second mechanism (I8)

Attack. `Emit<T>` would be the only effect with a type argument, and the
argument may name an in-scope type parameter, which `spec.md:1132-1139`
refuses as E0104. A Stream body must remove Emit from its published row,
which no effect does today. Those are two new rules.

Repair. The ballot names both. Removal reuses D-UNSAFE-EFFECT's ratified
rule (only the known component goes; unbuilt, card c08rdp62). The type
argument takes `Stream<T>`'s per-instance rule [INFERENCE], and user effects
gain no type arguments. If D-EFFECT-TRAIT1 passes, Emit is declared in its
effect form with the Stream body as its one provider.

Verdict: **holds within limits** (two new rules, named and tied to existing
ones).

### Claim 4: the options are fair and complete

Attack. The draft lacked a keep-the-word option that gives helpers the same
reach, and its B (speed up delegation) understated what a compiler rewrite
could do.

Repair. Option D keeps `yield` with a declared `Yield<T>` effect for
helpers. B's best case now states that helpers become Stream functions
joined by a one-line delegation loop that the compiler can collapse at no
copy cost [INFERENCE: equal semantics, including cancellation order].

Verdict: **failed in the draft; holds after repair.** A stays recommended:
it keeps the beginner form, frees the word and makes delegation linear.

### Claim 5: counts and rulings

Attack. Recount: Core 11, Examples 7, Tests 71, Tools 20, Docs 1, about
110; the one Compiler hit is JavaScript inside a string. D-STREAMYIELD1's
keyword half and D-ONCE-WORD1's `yield` half lapse under A and C. Proposal
line 1499 calls a collecting loop "the yielding loop", which D-ONCE-WORD1
forbids. The proposal's cite `CoreSurface.jet:505-510` holds a comment;
`KW_YIELD` is at 510.

Verdict: **holds.**

### Claim 6: edge cases and cutover

Attack. A lambda passed to `each` carrying Emit through an open row is
[INFERENCE]. The draft's cutover list missed lexer, registry, tool and sema
sites.

Repair. The cutover list now runs from the lexer to the spec, with
Jet.YieldOutsideStream becoming Jet.EmitOutsideStream in the right order.

Verdict: **holds after repair.**

## D-TABLE-IT1

### Claim 1: an existing fix names the value

Attack. The draft cited an E0950 fix from D-IFHOLE2. E0950 is now the
field and method clash (`Compiler/JetSema/Source/Sema/Expressions/Places.jet:1441`).
The hole-header fix shipped as Jet.HoleHeaderEffect (E0442,
`Compiler/JetSema/Source/Sema/Expressions/HoleHeaders.jet:108-135`), and it
fires only for an effectful call in a hole header. Probe: a hole header
calling an effectful function gives that error with the fix "Name the value
first: `value: tick()` on the line above".

Repair. A new `jet fix` rewrite reuses E0442's naming helper, applied only
where the table starts its statement.

Verdict: **failed in the draft; holds after repair.**

### Claim 2: freeing it is a lexer change

Attack. The compiler itself names the subject and the bindingless loop item
`it`. Bare `.age` is checked as `it.age`
(`Compiler/JetSema/Source/Sema/Expressions.jet:8164-8172`), and the parser
marks a bindingless loop by naming its item `it`
(`Compiler/JetParser/Source/Parser/ExpressionForms/Loops.jet:377`). Once
`it` is free, `loop it in nums` would be misread as bindingless.

Repair. Every internal use moves to a name no source can spell, and the
cutover lists the parser, formatter and sema sites.

Verdict: **failed in the draft; holds after repair.**

### Claim 3: it is rarely written and was refused elsewhere

Attack. Recount: Examples 2 (`Examples/Basics/ValueDispatch.jet:23`, `49`),
Tests 1. The loop meaning lost in D-LOOP-SUBJECT1 but is built: `loop nums
-> it * 2` prints `[2, 4, 6]`, and `loop nums -> if it * 10 == { 10 ->
"ten"; else -> "x{it}" }` gives `[ten, x20]`, two meanings in one line. A
plain-name subject has no `it` (Jet.UnknownName).

Verdict: **holds.**

### Claim 4: A narrows D-IFHOLE2 honestly

Attack. A keeps the plain header for every subject and changes three written
tables, which the ballot states as a narrowing of "no table changes".

Verdict: **holds.**

### Claim 5: no option is missing

Attack. A binding arm, `decade -> …`, cannot work: a probe shows a bare
name arm compares (`limit ->` hit). A header binding like Kotlin's would add
a counted lexical form for three uses.

Repair. Both are stated as considered and left out, with reasons.

Verdict: **holds after repair.** A stays recommended.

## Gaps

1. Dev was not built or probed; every probe ran on `jet a0.0.46`.
2. No Rust call ran: this machine has no cargo. Today's Rust rows charging no
   FFI leaf is inferred from a search.
3. YIELD times include build time, memory was not measured, and the paired
   cell is owed by the build card. Emit's per-instance rule is [INFERENCE];
   the removal rule is unbuilt (card c08rdp62).
4. TASKS: the library generic for a named `task.all` under B is [INFERENCE].
5. Today's code, unrepaired here (read-only):
   - `Compiler/JetSema/Source/Sema/Statements/Loops.jet:196`: E0805
     Jet.YieldOutsideStream tells the user to declare `Stream<T> ->`; Jet
     writes `-> Stream<T>`. Mirrored in `Tests/UI/yield_outside_generator.stderr:6-7`
     and `Docs/Site/Dist/e/Jet.YieldOutsideStream/index.html:45`. Probe: a
     helper `fn(n: Int) { yield n }`.
   - `Compiler/JetFoundation/Data/Syntax/Spellings.jet:153` and
     `PackageFiles.jet:461` call `task` reserved; the lexer does not. Probe:
     `task: "write the report"` prints.
   - `Compiler/JetSema/Source/Sema/Diagnostics.jet:381-382` teaches the loop
     `it` that D-LOOP-SUBJECT1 rejected, and the loop `it` is built.
   - D-IFHOLE2's planned E0950 was reused for the field and method clash
     (`Places.jet:1441`); the hole-header fix shipped as E0442.
   - Card #6951's criteria c2 and c4 still say `extern rust` against
     D-FFI-RUSTIMPORT1=A.
6. The proposal's stale cites: `EffectsSurface.jet:222` (now `FOREIGN_AS`;
   `KW_IT` is at 219), `CoreSurface.jet:505-510` (`KW_YIELD` at 510), and
   line 1499's "yielding loop".
7. Effekt, Koka, OCaml and the CPython delegation cost are reviewer
   knowledge; no source was fetched.
8. This audit must move to `Docs/Audits/2026-11-25-p1-second-tier-review.md`,
   the path each ballot's reports name.

## Cutover owned by these ballots

FOREIGN under A: merge `CModule` and `ExternRustBlock` into one
import-module item; delete `Item.ExternRust` and its arms in 124 Compiler
files; read the merged item in 7 Jetpack files; delete the `KW_EXTERN`
lexer row and the S50 registry rows; accept every FFI root in the `#Import`
head; move E0701 to the deps row; rewrite 54 blocks and 16 case lines with
`jet fix`, adding deps rows and `FFI.Rust` grants; rewrite the spec section
and card #6951's criteria.

TASKS under A: correct two comments; respell the proposal's examples.

YIELD under A: delete the `KW_YIELD` lexer row; add `emit` and `Emit<T>`
with the two rules; move sema's generator checks; lower `emit` in
BuildGenerator; rename E0805 with the right order; rewrite about 110 sites.

IT under A: delete the `KW_IT` lexer row and registry rows; move internal
uses to an unspellable name; add the naming rewrite; rewrite three uses,
the E0107 test and `spec.md:711-713` and `4174`.

## Summary

The four drafts recommended the right options. FOREIGN and TASKS reaffirm
recent owner rulings with honest reasons; YIELD and IT retire words whose
change is better for users. Each draft had gaps. Retiring a word in the
lexer frees nothing, so each now deletes the row. FOREIGN understated its
cutover sevenfold, kept two AST items under one spelling, narrowed the
ratified ruling to rust, and missed the grant rule. YIELD's headline ratio
compared a build-dominated time and its new effect rules were unnamed. IT
cited a fix that is a different error and missed the compiler's own use of
the name. TASKS did not reconcile the ruling's "reserved" with the build.

All of it is repaired in the ballots, which lint with both gap lists empty.
They are ready to post once this audit lands in `Docs/Audits/`.
