# Formatting and tests

This page is part of the [Jet language specification](../spec.md). It covers
how `jet fmt` prints Jet source and how `jet test` finds, runs, and reports
tests. The language contract itself stays in the specification; vocabulary is
defined in [Jet vocabulary](../vocabulary.md).

## Formatting Jet source

`jet fmt <file.jet>` formats source in place. `jet fmt --check <file.jet>`
reports files that would change and exits nonzero without writing them;
`--diff` adds unified diffs and is itself a check, so it never writes either.
`jet fmt -` reads source from stdin
and writes formatted source to stdout; `--stdin-path <label>` supplies the
reported source name. These commands lay source out with the lexer, parser,
and printer, and insert the required marks from a checked compile of the
file's package, so a file that does not check keeps its text and reports why.

The formatter also accepts `--lang`, `--simplify` and `--changed`.
`--simplify` opts into the
ratified simplest spellings; the default output does not depend on it.
Among them, `--simplify` writes a value block's old tail shapes in the
current form: a fallback-free table whose arms each only `return` a value,
followed by a default `return`, becomes one table with that default as its
explicit `else` arm, and a last-line `return value`, whether it ends the
block itself or an arm of the block's last-line table, ends in the value.
Every early return stays as written, and comments stay where they were.
`jet check` reports the arm-table shape as L0513; a last-line `return` is
no report, because this rewrite is its only treatment.
It also writes a body that ends in a two-way `if`/`else`, one of whose
branches is a single statement that leaves the function (`return`,
`panic(…)`), as that statement's guard clause followed by the other
branch's statements: `if !ok { return err }`, then the work. A nested chain
unwinds one guard at a time. A body is left as written when the work would
bind a name the body already holds or holds a `#Defer`, or when a comment
sits in the part that moves.
`--changed` selects changed project files. As part of normal formatting
on files, `jet fmt` inserts missing failure marks (`!`, `loop!`, `(…!)`) and
removes stale `!` and `?` marks (L0537) in one checked compile per package. For a
write-free preview, use `--check` and optionally `--diff`; the public help
advertises `--check`.

Canonical style uses four-space indentation, an opening brace on the header
line, one statement per line, at most one blank line between top-level items,
spaces around binary operators, no space before `,` or a call `(`, and
trailing commas only on multiline comma lists. A `;` between statements is
the line break it means: `jet fmt` prints that line break and
drops every `;`. Comments are retained and reattached by source span. A real
parse error blocks formatting.

The width is 100 columns: a body, branch, arm or arm table that does not fit
on its line is expanded, while an expression itself is never split. An
`if`/`else` chain takes one shape: when every branch is one simple statement
and the whole chain fits, it sits on one line; otherwise every branch is
expanded. A record, list, lambda or collecting loop written on one line keeps
that line unless a value inside it would break the line; then the record or
list takes one member per line, and the lambda's value or the loop's item
takes its own line inside the body. A braceless arm whose statement would
break the line takes braces. A last argument that is a `fn` lambda or a
record literal hugs the call's parentheses: `rows.push(Row{` … `})`. In a
table where a `return` or `break` follows an arrow, every braceless arm keeps
its form, since braces there would change what the table means.

Source-edit migrations reject out-of-range, overlapping, or reversed spans and
spans that split a UTF-8 scalar. No edit is applied when the edit set is invalid.

`package.jet` is formatted by its typed closed-record formatter rather than the
ordinary Jet formatter. If that path cannot place an authored comment safely,
it fails closed instead of declaring the file clean. A leading inline package
carrier is preserved byte-for-byte, including its source spans; only the Jet
source after the carrier is formatted. The driver preflights every selected
file before writing any file, so one read or parse failure leaves the batch
unchanged. The formatter contract is exercised by
[`Tests/Cases/Fmt/`](../../../Tests/Cases/Fmt/); its idempotence law is
`fmt(fmt(source)) == fmt(source)`.

## Writing and running tests

A top-level `#Test("name") { ... }` block is a test claim. Its body has ordinary
function statements and uses `assert`, `assert_eq`, snapshots, or another
checked assertion. Duplicate names report E0105; a nested `#Test` reports
E0601. `jet run` and `jet build` ignore test claims, while `jet test` compiles
and runs them.

A top-level `#Test name: fn(p: T, ...) { ... }` is a property test. Each
parameter type must be generatable: `Int`, a sized integer, an inline range,
`Float`, `Float32`, `Bool`, `Char`, `String`, a list, fixed list, or
optional of a generatable type, or a non-generic, unvalidated struct whose
stored fields are all generatable and which does not hold itself; any other type reports E0613,
whose reason names the field that has no generator. `jet test` runs
the body on 200 generated cases, each behind the same unwind boundary as a
claim; the generated grade, `jet test --grade generated`, runs each property
on `--iterations <n>` cases instead (1000 when unset) from the base seed
`--seed <n>` (the fixed 0 when unset, unless `JET_PROP_SEED` names one), so a
graded run is reproducible; `iterations` or `time` without `grade` is refused.
Every generated value comes from one recorded sequence of bounded
choices. The first failing case is shrunk: spans of choices are deleted and
single choices lowered while the case still fails, so integers move toward
zero and lists toward fewer, simpler elements. The failure report names the
failing case, the run seed, the minimized inputs (`minimized_inputs: n = 50`,
each parameter as `name = value` in Debug form), and the minimized case's own
report; only that case's output is
captured. Outside the generated grade a seed is fresh entropy unless
`JET_PROP_SEED` (an integer from 0 to 2^63-1) names one; rerunning with the
printed seed reproduces the run.
The generated grade is coverage-guided: it records the branch arms each case
reaches in the package's own functions, and after its first 100 fresh cases
also runs variations of the inputs that reached a new arm. `--time <duration>`
bounds each property's run by wall-clock time (alone, it runs cases until the
time is up, and a failure reads `failed on case N within its time budget`).
The grade keeps every input that reached a new arm, and the minimized input of
a failure, in the fuzz corpus: one file per input under
`testdata/fuzz/<test>/`, or under the directory `--corpus <dir>` names, each the
line `jet test fuzz v1` and then the input's choices (`3,0,9`). Every later
`jet test` run, graded or not, replays a property's stored inputs before its
generated cases, outside the case budget; the report adds a row such as
`fuzz parse_header: replayed 2 stored inputs from testdata/fuzz/parse_header/`,
and a failing stored input fails the property with `property failed on the
stored input <file>`. A corpus file in any other form fails the run.
A `#Requires(condition, "reason")` marker on a property test is its precondition: a
generated case that fails it is rejected before the body runs, never counts
toward the case budget, and is never a shrink target; a failure report names
how many cases the precondition rejected, and a property whose rejections reach ten
times its budget fails with a fix instead of passing on too few cases. Each
property's evidence record counts only the cases that ran and attaches its
law: `precondition`, `partitions` (each parameter as `name: Type`),
`relation` (the body's assertions), `surfaces` (the functions and methods the
body calls), `sink` (a runtime stop of the body), `shrink_rule`, `seed` and
`rejected`.

A `#Test name: fn(a: Self, ...) { ... }` inside a trait body is a law of the
trait: a property every implementation must keep, such as Equatable's
`reflexive` (`assert(a == a)`) and `symmetric`, and Comparable's
`agrees_with_equal` and `reverses`. A law with no parameter is a parse error.
`jet test` runs every law against every impl of its trait written in the
package under test (a derived impl is not run), as a property test named
`Trait.law for Type` on generated values of the implementing type, so a broken
impl fails the run with the law's name and the shrunk inputs. An impl whose
type is not generatable, or whose operator compares with another type, lists
each law as a skipped test named `Trait.law for Type, not checked: <reason>`.
`#Waive(law, "reason")` written above an impl skips that one law for it,
listed as `Trait.law for Type, waived: <reason>`; the reason is required. A
law the compiler cannot make into a test is an internal compiler error, never
a skip: that law's test fails with the report, every other test still runs,
and `jet test` exits 101.

### Task orders

A unit test that starts tasks can pass in the order its tasks happened to run
and fail in another. `#Test("name", reruns: N)` runs it up to N times, each in
another order of its tasks' turns. Only one task the test follows runs at a
time; each runs until a pause point (its start, a spawn or join, a `Shared`
read or edit, a channel send or receive, a `select`), where the next order
picks which task takes the next turn. The orders are tried depth-first from
the one where each task runs on as long as it can, so a test with fewer
orders than N runs each once and passes as `name: pass (all K orders)`; one
that ran N orders passes as `name: pass (N reruns)`, and a test that starts
no task, which has one order, passes as `name: pass (1 run, no tasks take
turns)`. The first order that fails fails the test, and the failure report
begins with the rerun, the order number (its seed), each turn of that order
and the command that replays it:

```text
rerun 3 of 20
order number (seed): 2
1  task 2  start
2  task 3  start
3  task 2  read of Shared value 1   race.jet:11
...
replay: jet test race.jet "two bumps keep both increments" --seed 2
```

`jet test FILE "name" --seed N` runs that one order once and fails the same
way. When every task the test follows is blocked, the rerun fails as a
deadlock, naming each task, the `Shared` values it holds and what it waits
for; a rerun of more than 100000 turns fails as a suspected livelock. A wait
the reruns don't order (a sleep, IO, a `Condition`, a timer) lets every task
run freely for the rest of that rerun, and the pass says so: `, then a wait
the reruns can't order`.

N is a whole-number literal of at least 1 (E0649), and a property test takes no
`reruns:` (E0650). The run's `reruns` setting, `--reruns <n>`, replaces N for
every test that writes `reruns:` and changes no other test; `--seed <n>` runs
the one order it numbers. Under `jet run --record` or `jet debug --replay`
the test runs once, in the recording's order.

For an explicit file, `jet test <file.jet>` builds one generated AOT harness for
that file. Each claim runs behind a process-local unwind boundary, and the
harness emits one result per claim plus a summary. Human output names `pass`,
`FAIL`, `skip`, expected-fail, and unexpected-pass outcomes; JSON mode emits the
same result categories. `jet test` exits with status 1 when any selected claim
fails. A failing assertion carries the E3001 report and Jet
source location. A test target with no tests or doctests reports E0601; bare
package testing skips source members with neither, then reports the resolved
package contains no testable member at all. (R9)

### Power assertions and structural diffs

A failing `assert(condition[, message])` renders the runtime value of every
evaluated non-literal subexpression on the assertion's source line aligned
directly under its source column across every optimization tier (`-O0`, `-O1`,
`-O2`), the web target (`--target web`), and compile-time `#run` evaluation.
Subexpressions evaluate once in Jet's normal left-to-right short-circuiting
order: unevaluated branches of `&&`, `||`, or `??` are neither evaluated nor
printed, moved non-copyable temporaries are omitted rather than copied, types
with custom `Debug` render hooks dispatch through their hook, and arbitrarily
deep or recursive nominal types render through per-type helpers with no
artificial depth cutoff. Formatting runs strictly on the failure path, so
passing assertions perform zero string formatting.

A failing `assert_eq(got, expected)` on structs, lists, maps, tuples, payload
enums, structured optionals/results, or text appends a `diff:` section naming
each differing path (`field`, `outer.inner`, `[index]`, `["key"]`, extra and
missing list/map entries, multi-line `line N:` unified entries, and single-line
`at char N:` offsets), bounded to 32 leaf differences. Plain top-level scalars
and `--backtrace off` keep their compact stop output unchanged, and raw stop
messages (`.expect_fail(message:)`) preserve `expected: <right>, got: <left>`.
`assert` and `assert_eq` remain standard ambient builtins in the editor
grammars (`Tools/Editors/jet.tmGrammar`, `Tools/Editors/TreeSitter/grammar.js`,
and `Tools/Editors/Zed/languages/jet/highlights.scm`) with zero new syntax.

Each `#Test` and `Output.Check` starts with fresh module state. After each test
finishes, the runtime settles any leftover tasks started by that test, and the
test harness resets every mutable module global (`^name: value` and
`#Persist ^name: value`) by dropping its live value and restoring its starting
value (or clearing deferred-start storage to re-initialize on next use), resets
module `Shared{…}` holders and declared event points, and clears every `#Memo`
cache (entries and `name.cache()` counts). Shipped `jet run` and `jet build`
artifacts emit none of this test-reset code or template data. Unless the file
has an `Output.Check`, `jet test` runs each `#Test` in its own child process,
as many side by side as the cores and free memory allow; `--serial` runs them
one after another in one process, where this reset keeps a test's writes from
reaching the next.

A package's `policy: { claims: { min: <rung> } }` sets its claims floor. The rungs, weakest first, are `.Unchecked`, `.Checked`,
`examples(n)`, `generated(n)` and `.Proved`; a count is part of the rung. When
nothing failed but the run's grade is below the floor, `jet test` and
`jet prove` report E2942 and exit 1. Its fix names the evidence to add: more
passing `#Test` examples, property tests (200 generated cases each), or
`jet prove FILE --lens solver`. A run with a failure gets no E2942, because the
failure already fails it and names its own fix. `jet prove` reaches `.Proved`
only when the solver proves every obligation it found; its ProofReport carries
`summaries.claims.floor` and `floorMet` when a floor is declared. `jet inspect
claims` shows the grade of the newest `.jet/evidence` report for the target's
current source, the floor, and whether it is met.

Like `contain` and `harden`, the floor is a package-only key with no
`#Policy` mirror (`#Policy(claims)` is E0355), and it only tightens. A member
of a Package root with `members:` inherits the root's floor when it sets none
and may raise it; a member whose `claims.min` is below the root's is E1215 in
`jet test`, `jet prove` and `jet inspect claims`. No organization scope holds
a floor.

A fenced ```` ```jet ```` block in a `///` doc comment is a doctest: a claim
named `doctest <n> of <item> in <file>` in the same harness, where `<item>` is
the item the comment documents (`Outer.name` for a member) and `<n>` counts
that item's doctests from 1; a comment that documents no named item gives
`doctest <n> of <file>`. An edit elsewhere in the file keeps the name. The
claim is compiled after the file's own items so it can call them. Its lines
run in order; each `EXPR // => VALUE` line compares the Display rendering of
`EXPR` with `VALUE` exactly, and a mismatch fails the doctest with E2901 at
that line. With
`--update-snapshots` a mismatched one-line rendering rewrites the claimed
`VALUE` in the file instead.

`expect(value).snapshot()` in a `#Test` asserts that the Display text of
`value` equals the snapshot `__snapshots__/<file>_<line>.snap` beside the test
(`run.jet` line 8 is `run_jet_8.snap`). It is
`assert(core.testing.snap(name, "{value}"))` and needs no import: the first
run writes a missing snapshot and passes, a different value fails with
`snapshot differs: <name>` and a unified diff while the file stays as it was,
and `jet test -u` (`--update-snapshots`) rewrites the snapshot with the new
value. A local or function named `expect` shadows the builtin.

Bare `jet test` and `jet test <package dir>` discover every source member in the
package's checked project set, not only the entry file, and run the aggregate
`#Test` and contract harness exactly once. Documentation examples remain
file-local and run once per member. A directory without a package manifest is
walked recursively for `*.jet` files. A package-level `test: fn` override owns
the command unless `--show-default` requests the stock harness: the tests run
where it calls `t.run()`, which answers their failure count, and a
`testing.test_suite()` taken afterwards holds the run's `iteration` and
`result`. An override that never calls `t.run()` runs no test.
The default child-output policy is `--capture failed`; choose `all` or `none`
explicitly. Every `jet test` runs its tests: no result is stored, and no
stored result stands in for a run. `--docs` selects checked documentation examples.
`--watch`, `--where <expr>`, `--filter <substring>`, `--shuffle <seed>`,
`--serial`, `--coverage`, `--update-snapshots` (or `-u`),
`--release`, and `--profile <name>` select the corresponding test-run behavior.
The browser tests run by default; `--no-browser` skips every one for one run
(each counts as skipped), and the saved setting `test.browser: false` or
`t.browser(false)` turns them off until `--browser` turns them back on. One
layer that turns them off and also picks `--browser-engines` sets one setting
two ways and is refused (E2104).
Browser claims use `--browser-engines <engine>` (once per engine),
`--browser-retries <n>` (0 to 5, 0 for none),
`--browser-reporter <text|json|html>`, `--browser-ui`, `--browser-visual`, and
`--browser-trace`. `jet test --browser-scaffold <name>` runs no test: it
creates the project `<name>` as `jet new` does, with an app that `jet dev`
serves, a `browser-tests.conf` naming its browsers and that `jet dev` server
(reused when it is already serving, else started for the run), and a first
passing browser test. A test opens only a browser `.jet/lock` pins, so the
next step is `jetpack browser lock <engine>`, then `jet test`.

A package names test profiles in `package.jet`, and `--profile <name>` or
`defaults: { test: <name> }` selects one. Test and build profiles share one
namespace, so a test profile can't take the name of a stock or declared build
profile. `tests` is the built-in suite, every `#Test` of the package; stock
suites are declared in `suites:`, and code suites by `t.suite("<name>", body)`
in `test.jet`'s `test: fn`. A profile naming a suite none of these declares, or
a name declared twice, is a manifest error (E1215) that `jet check` and every
command loading the package report, as is a `defaults.test` that names neither
a test profile nor a Check output.

```text
test: {
    quick: TestProfile{ suites: [tests], time_limit: 60s },
    full: TestProfile{ suites: [tests, golden], optimize: [O0, O2] },
}
suites: { golden: TestSuite{ golden_corpus: "tests/golden" } }
defaults: { test: quick }
```

`time_limit:` (`ms`, `s` or `m`) stops and fails each test that runs longer.
`jet test --reuse` (off by default) reports the kept result of a passed row
while the compiler, the settings, the environment, the machine and everything
the row read are unchanged. A row whose program reads the clock or a file's
times, draws random numbers, asks for a process ID, opens a database or calls
foreign code is never kept, nor is a row that starts a program the run didn't
build (`date`, a shell, a tool built before): nobody sees what such a program
reads of the clock. The next run says why. Free memory and the machine's load are no input, so a kept
result also ends after seven days.
`optimize:` runs the `tests` suite once per listed level, and runs a golden
corpus at the matching tiers (none is `jet run`, basic `jet build`, full
`jet build --release`). Each run's rows are its baseline in
`.jet/test/<profile>/`. A failing test fails the run whatever the baseline
holds; the baseline names the rows that moved, a test that passed in it and
now fails or is gone is lost and also fails the run, and `-u` records the run
as the new baseline. A suite with
`golden_corpus:`, `ui_corpus:` or `cases_corpus:` runs in the `jet` process
itself, every entry of the corpus a row; `jobs:`, `memory:`, `filter:`,
`shard: I/N`, `opt_in:` and `baseline:` (a ledger of the rows accepted as
failing) shape that run, a filter argument after the package replaces
`filter:`, and `-u` rewrites the selected rows' expected output
(`Reference/cli.md`).

A code suite checks what no corpus folder describes, such as a binary-size
budget. Its name is a string literal (E0635), so a profile
run lists the suites without running code. `body` takes a `TestRows` and
reports each row as its check ends: `rows.pass(id)`, `rows.fail(id, detail)`
or `rows.skip(id, reason)`. A profile runs the suite in its own child, which
runs no `#Test`, so a package with no `#Test` still runs its code suites
(no E0601); a plain `jet test` skips it. The child's environment names
the `jet` running the profile in `JET` and the package's directory in
`JET_TEST_SUITE_ROOT`, so the suite drives the compiler under test. A run's
`filter` reaches the suite as `rows.selects(id)`, which holds only for an id
containing the filter. `pass` and `skip` drop every other id, and a suite asks
`selects` before doing a row's work; a failing row is always kept. The rows
are compared with the suite's baseline like a run's, a repeated id fails, and
a suite that panics keeps the rows it reported and adds the failing row
`stopped`.

```text
test: fn(t: Test) -> Int {
    t.suite("perf", perf_rows)
    t.run()
}

perf_rows: fn(rows: TestRows) {
    size: built_size("hello")
    if size <= 24_000 { rows.pass("size hello") } else { rows.fail("size hello", "{size} B > 24000 B") }
}
```

### Test scope members

A dot-prefixed scope member is a statement directly inside a marker that
publishes that vocabulary. `#Test` declares the members its `SCOPE_TEST_*`
syntax-registry rows spell: `.setup`, `.expect_fail`, `.timeout`, `.skip`,
`.measure` and `.cases`. Members cannot occur in an ordinary function, inside
a control block, or inside another member. E0614 reports an
unknown member, E0615 reports a member outside a vocabulary, E0616 requires
`.setup` to be first, E0617 reports the wrong argument shape, and E0618
reports nesting. The checker validates malformed members in every command mode,
but only `jet test` executes them.

- `.setup { ... }` is first, runs inline, and leaves its bindings visible to
  the rest of the test. It does not create a separate scope.
- `.expect_fail { ... }` requires a runtime stop. It may name one registered
  runtime stop and a non-empty string literal message, as in
  `.expect_fail(Jet.Panic, message: "fingerprint collision") { ... }` or
  `.expect_fail(message: "fingerprint collision") { ... }`. The stop's code is
  accepted as an alias of its name. The message is a
  plain, case-sensitive substring of the raw stop text, not a pattern or a
  match on the rendered frame or `panic:` prefix. A wrong
  stop, wrong message, or clean return fails the claim; a mismatch reports
  the expected stop and message and the actual stop's name and message.
  Empty or non-literal text is E0617. A matched stop is consumed and execution
  continues after the region.
  This does not change the whole-test `expected_fail` known-bug mark.
- `.timeout(duration) { ... }` takes one canonical duration value. Version 1
  compares elapsed time after the region completes; it does not interrupt a
  hung body.
- `.skip { ... }` or `.skip("reason") { ... }` type-checks but does not execute
  the region. A first `.skip` skips the entire claim; a later one skips only
  its region.
- `.measure { ... }` marks the containing claim for the measurement harness.
  The harness runs the region many times, so it is checked as a loop body:
  moving a binding declared outside it is E0121 at the move, as a move a
  `loop` body repeats is.

`jet new <name>` creates a new simple project directory and refuses an existing
path. It writes `package.jet`, a print-only `run.jet` with one test claim, a
`.gitignore`, and a toolchain lock record. `--template cli|ui|web|overrides`
selects a richer starter: a typed CLI entry, a native UI tree, the browser app,
or the print-only entry plus the commented command homes
`build.jet`/`dev.jet`/`test.jet` beside it, `run.jet` being the `jet run`
home itself; an unknown
name is E2104. `--annotated` includes commented example dependencies.
The same command family also provides `jet new service|route|job|migration`,
the app package's generators: each writes its files from explicit inputs (a
name, a route `--path`, a migration's `--up` SQL), never overwrites a file,
records the files and their hashes in a receipt under `.jet/generated/`, and
takes `--preview` (print the files, write nothing) and `--remove` (delete
exactly the receipt's files, refused when one was edited since; a migration
generated again keeps its number). The `new` command implementation is in
[`Front.jet`](../../../Compiler/JetCLI/Source/CLI/Front.jet), the generators in
[`NewApp.jet`](../../../Compiler/JetCLI/Source/CLI/NewApp.jet).

Inside a package, bare `jet run`, `jet dev`, `jet check`, `jet build`, and
`jet test` share one entry resolver: a selected command home first, then
`run.jet`, then `src/run.jet`, then `<package>.jet`. An explicit file or
directory stays explicit. In an ambiguous workspace, name the member with `-p`
or pass a path. A lone `main.jet` is moved to `run.jet` with a notice; a layout
that has both is ambiguous and fails with E2105.

### Measured test claims

`#Test("name") { .measure { ... } }` is the one claim form that supplies both
correctness and performance evidence. Plain `jet test` runs every claim once;
`jet test --measure` selects only measured claims. The measurement harness
builds an optimized AOT executable, performs five warmups, calibrates the
iteration count, and records twenty serial samples. Its records identify the
execution tier, profile, warmups, iterations, and serial mode. `--filter` still
selects measured claims by name. A standalone benchmark marker and command
are not a second test surface.

Each measured claim yields one record: its name, whether it passed, the tier,
profile, warmups, iterations, serial mode, sample count, and the minimum,
median, mean, and maximum time per iteration in nanoseconds. Text prints one
`measure NAME:` line per record, and `--json` prints the same fields in the
same order as one JSON object per line, with every sample in the order it was
taken as `sample_ns`. The record is also the evidence for
the file's typed budgets whose scope is `.Test(name)` (metric `BenchTime`,
provider `BenchMeasurement`), and they are evaluated in the same report frame.
For an `.AbsoluteFrom` `.AtMost` budget, the named percentile of the sample
times is compared with the limit. A miss is E2907, which fails the claim under
`.Fail` and is only reported under `.Warn`. A `.RelativeTo` budget needs a
recorded baseline, and `jet test` keeps none, so it reports E2906 and fails
nothing. Measurement writes no evidence store and feeds no other budget store.
`--measure` builds with the release profile unless `--profile` selects another.

The harness sends the region's result through `black_box`, but that sink does
not keep dead intermediate work alive. Put the operation's observable result or
the approved identity sink `keep(value)` inside the measured loop. The following traps can otherwise produce a measurement
of the optimizer rather than the intended work:

- a loop whose result is dropped can be eliminated;
- a lazy resource such as an mmap may not fault pages inside the region;
- loop-invariant work can be folded or hoisted; and
- the harness sink cannot make a value live after the region or force a lazy
  operation that occurs later.

The language example is
[`Examples/Tooling/Performance/Bench.jet`](../../../Examples/Tooling/Performance/Bench.jet),
and the test command contract is covered by
[`Tests/Cases/MeasurementTiers/`](../../../Tests/Cases/MeasurementTiers/). Compiler
build speed is measured separately, by the throughput lanes in
[Compile throughput](compiler-speed.md#compile-throughput), with
their own warmup and sampling policy. Do not use those numbers as a substitute
for the `.measure` claim's execution record.
