# Diagnostics

Vocabulary: [Jet vocabulary](vocabulary.md).

This page is the contract for user-facing diagnostics and their projections. It
covers registry ownership, terminal/LSP/machine rendering, the no-OS E3301
contract, and the checks for changing a diagnostic. The canonical source is
`Compiler/Prelude/Diagnostics.jet`; executable checks include
`Tests/Cases/Cross/`, `Tests/UI/`, and `Tests/Cases/DiagnosticsCoverage/`.

## One registry, many projections

Each diagnostic in
[`Diagnostics.jet`](../../Compiler/Prelude/Diagnostics.jet) is a struct that
implements Core `Diagnostic`. Its fields are the named holes; its constants
hold the stable code, stage, severity (`.Error` by default), timing, and
fix metadata; and `what`, `why`, and `fix` each return one string literal
whose `{self.field}` holes the report fills. `structured_fix` is the one
machine edit `jet fix` applies (`.Replace{from: "=", to: ":"}`,
`.Remove{text: ","}`, a named edit such as `.SourceEdit`, or, for a package
finding a build reports at a call, `syntax.rewrite(callee: f, replacement:
g)`), while the `fix` text stays the help a reader follows by hand. `tier`
says which commands a finding fails: `.Error` (the default) fails every
command, `.Tidy` fails `jet check` and `jet build` but never `jet run`,
`jet dev` or `jet test`, and
`.Report` is listed by `jet lint` and fails nothing. Preserve the code and its
meaning when changing an impl. The compiler reads the impls as source while it
builds (`Compiler/JetFoundation/Source/Registry/DiagnosticRows.jet`), so its
rows have no second copy; a source line outside the form stops the build,
naming the line. A code the compiler no longer reports has no row: its type is
deleted.

A diagnostic's name is its type path: `Jet.UnusedParameter` for Jet's own,
`web.BadPath` for a library's. The name is the one identifier a report prints:
its heading, its `More:` link, its closing `jet explain` hint, an `#Allow` and
a website page all name it, and `jet explain` accepts it. The code is a stable
alias: `jet explain E0113` resolves the row that `jet explain
Jet.ReturnTypeMismatch` does, and a machine report keeps it in its own field.
No lowercase `jet.` spelling of a name is accepted or printed. The current
registered code shapes are `E`
or `L` followed by four digits, `JT` followed by four digits for
source-migration reports, and `E-WORD-WORD` with two or more uppercase words. A
library diagnostic without a `code` constant uses its type path as its code.
The `L` prefix marks a lint: every new row with `severity: .Lint` takes an `L`
code, and no new row of any other severity does. A code registered before
this law keeps its letter even where the two disagree, because codes are never
renumbered: the lints `E2818`, `E2930`, `E2931`, `E2934` and `JT0101`
(D-REPORT-SEV1). The guard `Tests/Guards/CompilerGuards/DiagnosticRegistry/code_laws.jet`
enforces the law: it refuses a row whose letter disagrees with its severity
unless the code is in its frozen `DIAGNOSTIC_LETTER_LAW_EXCEPTIONS` list, and
it refuses an entry there that no longer names a disagreeing row, so the list
only shrinks.
Codes are stable identities: do not reuse or renumber one. Lexer, parser, and
semantic checks raise the row that owns the violated rule; a library rule
raises its own type with `reject(Value)` from a marker's `expand` body, which
reports at the marker's use site and reads the marker's arguments as `self`,
or from its `check` rule, which reports at a call of the marked declaration.
`reject` anywhere else is E0962. The CLI, LSP, machine reports, web
pages, and backends project those rows rather than defining a second message or
exposing raw backend text.

Known declaration heads such as `#Import c.<lib>: module` are parsed as items
before unresolved library marker heads are retained as file-level rule facts.

Lexical recovery does not end diagnostic collection: the retained token stream
is parsed so parser-owned teaching accompanies lexer errors. Failed
embedded-Core parses keep the Core source identity and text through
loader-error conversion, just as successful parses do.

## Plain-words rubric

Every row, and every message builder that fills one, reads in plain
words for the learner who hit it:

- **Meaning** says in the learner's words what situation the code names,
  apart from any one message: "a function that can end without returning its
  value". Every row writes its own; a meaning that repeats the row's
  What says nothing more.
- **What** names the specific problem with the names from the learner's code:
  "when `n` is `0`, `sign` reaches the end without a value", not a restatement
  of the rule's internal meaning.
- **Why** gives the reason in one or two plain sentences. A placeholder such as
  "The registered sema rule applies here" is not a reason.
- **Fix** gives a concrete edit or command. A placeholder such as "Follow the
  guidance for E0123" is not a step.
- Human fields carry no internal vocabulary: no decision IDs (`D-…`, `S…`), no
  constant names, no "unit", "source bytes", byte offsets, `key=value` dumps,
  or stage names. That material belongs to `jet explain CODE --verbose` and
  `--json`.

The registry reader enforces the mechanical half of this rubric on every row
of `Compiler/Prelude/Diagnostics.jet` while jet builds: it refuses an empty or
placeholder Why, a placeholder Fix, a decision ID in a written meaning, What,
Why, Fix or next fix, and a row with no written meaning or one equal to its
What, and names each offending line.

## Human rendering

The fixed headings are `Error: Jet.Name: what` and `Warning: Jet.Name: what`,
naming the diagnostic type; a tidy error (a lint on the `.Tidy` tier) heads
`Error: Jet.Name:` too, and a runtime stop heads `Stop: Jet.Name:`. A library
diagnostic heads with its own name, as in `Error: web.BadPath: what`, and a
build rule's finding with the code its `b.error` call gave, as in
`Error: ORG01: what`. A report
with a span includes its source location and
underline; a report without a span omits that block. Every report keeps `Why:`,
`Fix:`, and `More: jet-lang.dev/e/Jet.Name` in that order, with optional detail
before `More:`; a diagnostic whose code is its type path has no `More:` line,
and `jet explain web.BadPath` prints its impl's literals with their holes.
The closing hint reads "Run `jet explain Jet.Name` to learn more". Multiple diagnostics are
separated by one blank line. A lint on the `.Error` tier does not block
compilation by default. A tidy error never stops `jet run`, `jet dev` or
`jet test`, which show it only under `--verbose`; `jet check` and `jet build`
list every tidy error of the checked package and fail. A check with errors
prints its warnings and tidy errors first and its errors last, so one check
shows the whole list and the output ends with the errors; a build with errors
and `jet check --json` list the tidy errors before the errors. `jet check --deny-warnings` and `jet build
--deny-warnings` also fail, with the summary "N warnings denied by
`--deny-warnings`", when the check has no errors but shows a warning, so CI
gates refuse every warning by passing the flag while every other run,
`jet build --release` included, keeps them advisory. Warnings and errors stay
separate: no profile turns a warning into a failure on its own. An unused
import (L0103) and an unused private function (L0104)
are warnings, not tidy errors: `jet check` reports them and succeeds, `jet
build` succeeds, `jet run`, `jet dev` and `jet test` show them only under
`--verbose`, `--deny-warnings` refuses them, and `jet fix`
prunes them: it deletes the unused import row (`use` included when the row
stands alone; a member of a `.[…]` list naming several members is renamed
`_name` when aliased and otherwise left to the author) and a removable unused
private function (one it cannot remove whole is renamed `_name`). `jet fmt`
only lays out source and prunes nothing. Every correctness and safety
diagnostic stays an error on every verb and profile. The `.Tidy` tier holds
the lints that can hide a bug and the style-only rules with an exact automatic
fix: an unused local (L0101), a name that silently wins over another (L0538,
the prelude alias L0510, the fallback's `err` L0511), an arm an earlier arm
already covers (L0301), recursion with no way out (L0305), a Float seeded with
infinity that only ever holds Ints (L0306), a look-alike name (L0307), a
thrown-away value (L0508), a divisor that is always zero (L0532), a changeable
name only the `if` right after it sets (L0540), a local changed after a lambda
that outlives it copied it (L0541), unparenthesized mixed `&&` and `||`
(L0082), a word-cased lexicon acronym in a type name (L0358) and a `^` local
that nothing writes (L0544). Cleanup,
style and cost lints are warnings like L0103 and L0104: a struct field no
code reads (L0106), an enum case no code builds (L0107), an arm for a failure
type that can no longer arrive (L0304), a query run once per row (L0308), a
struct that only groups static functions (L0309), a `!` on a site that
cannot fail (L0537), a list rebuilt by `filter` into its own name that
`retain` keeps in place (L0542) and a hidden copy a loop repeats (L2511). `jet check`
reports them and succeeds, `jet build` succeeds, `--deny-warnings` refuses them, a
`--release` build keeps them advisory, and `jet fix` applies the Safe edit of
each one that has one (L0304 deletes the arm, L0537 removes the mark).
A dependency's lints are not reported. A binding whose
value acts when it goes (a resource, a guard, a child process, a temporary
directory, a task handle, the handle a scope head names) is used by being
held, so it is no unused local (L0101); nor is a binding read only in a call
that fails to check or in a `.skip` reason. A struct field no code reads is
the warning L0106 and an enum case no code builds is the warning L0107
(D-MEMBER-LIVE1=A): writing a field never reads it and matching a case never
builds it, while printing the value (`print`, an interpolation, `display`,
`debug`, `to_string`) reads every field it shows, a field path (`at: .email`)
reads the fields it names, and encoding or decoding,
derived equality, hashing or ordering, reflection (a user marker or derive on
the type counts, and a marker type's own fields are read), generic code the
type is handed to, a C layout, a foreign signature and an effect row (which
names an effect type's members) read every field and build every case; derived
cloning never reads. A value computed while compiling (a local's, a
`T.reflect()` record's) builds the cases and reflects the types its code
names, a body that reads the program's own compiler index (a build's
`b.program.types()` or `b.program.definitions()`) reflects every type the
program declares, an entry `run` reads the failure it returns (it is shown
when it escapes), and a `#Web.Form` model's fields are read as its form's
controls.
While a module's check is incomplete no member is judged, since a body that
failed to check records no uses. A library's
public members are exempt; an application's members and a library's private
ones are judged. The public-API lints L2402 (a wrapper over a private
worker), L2403 (a long positional list), L2405 (a text parameter that names a
policy), L2406 (a list every call writes in place), L2407 (a second name for
one function) and L2408 (a copy setter), the `api` group that `jet lint --api` lists, are `.Report` lints that only `jet lint`
lists; they and L2421
(inferred `Never`) judge only a library's public API: an entry file (a
written `run: fn` or top-level statements) and a dedicated test file (`#Test`
items in a test-named file) are exempt. `#Allow(Jet.Name, "why")` silences one lint, tidy error or
library warning inside its target (an `#Allow` that spells the package
lowercase `jet` is E0107, whose fix writes `Jet`), and a package may deny a named lint through
its lint policy, but a diagnostic code is never a policy value. JSON and LSP
`code` stays the registered code; a `jet.report/v4` diagnostic carries the
name in its `name` field beside `code`, its `severity` is `error` or `lint`,
a lint's `tier` is `warning` or, for a tidy error, `tidy`, and LSP reports a
tidy error at Error severity.

Every human report renders from its row through
`Compiler/JetFoundation/Source/Diagnostics/Render.jet`: `diagnostic_render`,
`diagnostic_render_all`, and the `Stop` line helpers (one of which reads a
`Stop` line back, for `jet test`). Extra lines go in the
diagnostic's detail. No other source file under `Compiler/`, `Core/` or
`Jetpack/` writes a heading such as `Error: Jet.UnknownFunction:` or
`Stop: {name}:`, or a
`jet-lang.dev/e/` link. Runtime reports cannot reach the registry while they
run, so their texts are generated from the rows by
`Tools/Agent/RuntimeGenerators.jet`. The stack-overflow report in the
runtime's assembly stays hand-written, because its handler runs on an exhausted
stack. `Tests/Guards/CompilerGuards/DiagnosticRegistry` fails on a hand-built report, on a
generated or assembly copy whose heading, Why or Fix differs from its row, on
a generated heading or link that names no diagnostic, and on a code a spec page
cites that names no row.
`Tests/Guards/DiagnosticNames` fails on any line under `Compiler/`, `Core/`,
`Docs/` or `Tests/` that keeps a bracketed heading or a lowercase `jet.` name.
`Docs/Audits/`, `Docs/Research/` and captured evidence (research assets and
proposal probe logs) keep the output they recorded.

Package-budget reports retain the authored callable witness's span and source
snapshot, including witnesses in dependency modules. A named witness must not
be rendered against the entry file merely because enforcement runs there.

A default-error entry report uses `Error: Jet.UnhandledEntryFailure:` with the registry-owned
What, Why, Fix, and More. The error value's own code remains report data rather
than replacing the diagnostic identity. A handled `Err` printed as a value is
not this unhandled-entry report.

In this report, journey locations retain columns supplied by their producer.
Unavailable source must not acquire an invented snippet, caret, path, or zero
column. Terminal escaping is display-only: it does not rewrite the error or
journey data. This does not change standalone journey transport's ordinary
text policy.

What, Why, and Fix are sentence-cased plain language. What names the rejected
operation or value, Why states the rule, and Fix gives an imperative next step.
A familiar non-canonical form may receive a teaching diagnostic, but a known
case must not be hidden behind a generic error.

Structured fixes are typed metadata. A raise site supplies source-derived or
suggested edits for the named span; the human Fix sentence is never parsed to
recover an edit. Machine JSON and LSP data carry the registered code,
What/Why/Fix, span, and structured edits without requiring consumers to parse
human prose. Safe edits may be applied automatically; suggested edits remain
advisory until accepted.

Borrowed-return repairs teach the provenance spelling `-> View<T> from source`
and a view derived from that source, not shared ownership as a substitute.
Build authority repairs use `--allow Effect` (for example `--allow Exec`);
action stderr is decoded from the structured report before terminal rendering,
so its line breaks remain actual lines rather than JSON escapes.

Memory sentries (`R0801`–`R0807`) are program-side faults, not unhandled entry
errors. Their `exit:` metadata is rendered from the same exit-code fact that
the returned runtime report carries: 70 under S36 / D-FAIL-EXIT1. Execution
boundaries deliver that report and preserve its status; they do not classify
the fault from its prose. An unresolved diagnostic row remains a host defect
with status 101. No row speaks for it, so it is not a report: it prints one
`internal error:` line that names the code, with no Why, Fix or More.

A native program's fatal signal is reported the same way under `jet run` and
`jet build`. The handler runs on a per-thread alternate stack, so an exhausted
stack is reported too. Every other handler the runtime installs, a subscribed
process signal's included, runs on that stack as well, so a signal that
arrives while a task is at its stack's guard is still handled
(Tests/Cases/ProcessSignalDrain/a_handler_runs_when_its_task_is_at_its_guard.case). A SIGSEGV within the guard region below the stack
pointer is a stack overflow: `Stop: Jet.StackOverflow:` names the Jet function and its
source line and exits 70. Deep recursion reaches it only past the thread's
total stack budget, since a recursive body moves onto stack segments as it
goes deeper (spec.md, `#MaxDepth`). Any other SIGSEGV, SIGBUS, SIGILL or SIGFPE prints
`Fault [SIGNAME]: invalid memory access at address 0x…` (or the signal's own
reason) and a backtrace: the runtime routines it faulted in, by their
function symbols (`.symtab`), up to the first Jet frame, then the Jet frames
(`name at file:line`, from the image's location table, `.debug_jetline`,
which the compiler writes beside the DWARF from the same rows). A fault
fetching its own instruction (a call to a bad address) names the calling
frame from the return address that call pushed. It then re-raises the signal with its default action, so the
status is the signal's (128 + number in a shell). Addresses other than the
faulting one are not printed, because they differ between the two tiers.

One thread reports: a second thread that faults meanwhile waits for the
process's end, and a fault inside the report itself takes the signal's
default action at once. After either report, a program with a task, a
recording or an observer names the faulting task (`Task: 2 (label)`, or
`Task: none (a runtime thread)`) and writes its recording's sync-order log,
so `jet run --record NAME` keeps a faulting run and `jet debug
--replay NAME` reruns it to the fault. Under `--observe` it writes the typed
dump (observability.md) at the faulting instruction, where `jet debug
<dump>` opens it.

Under `jet debug` the fault stops the program first, before its signal
reaches it, as a breakpoint does: every thread stops, and the session reads
`Program received SIGNAME  file:line  in function()` at the innermost Jet
frame, which is selected. Under it, `through …` names the runtime routines
it faulted in, outermost first, by their function symbols as the report
names them, and `fault address 0x40  pc 0x407203 <jet_rt_mem_move+163>  rep
movs BYTE PTR [rdi],BYTE PTR [rsi]` the address the fault touched (a
SIGSEGV's or SIGBUS's) and the faulting instruction. `bt` numbers those
routines' frames above the Jet frames (`#0  jet_rt_mem_move  at
0x407203`), so `frame`, `up` and `down` select them
too; `locals`, `tasks` and `disas` read the stack. The next run
command delivers the signal, so the report above runs and ends the program
(`Program stopped by SIGNAME`, or the stack overflow's status 70); the
report's re-raise goes on unstopped. The DAP adapter reports the stop as an
`exception` one.

A release image (`debug_info: split`) holds no location table, so its report
keeps the first line with the address in place of the name, then
`Build <id> (names and lines: jet crash)` and `Backtrace:` with the faulting
address and the return addresses. `jet crash < report.txt` names them from
the side debug file the build filed under that id in `.jet/symbols` and
prints the report the same program built with `debug_info: true` prints, so
a fault reads alike on every tier (D-RT-DEFECT-REPORT1). A report without the
`Build` line is E2114; a build id with no side file in the store is E2115.

## Machine reports and causes

The canonical machine envelope is `jet.report/v4` (D-DIAG-ONESHAPE1): the
compiler's one diagnostic record, CompilerDiagnostic version 3 (`code`,
`severity`, `message`, `why`, `fix`, `span`, `origin`, `fix_edits`), written by
the same writer `jet inspect compiler` prints, then the report extension
(`moment`, `name`, `tier`, `applicability`, `detail`, `denial_kind`,
`call_chain`, `scope_chain`, `nearest_granting_scope`, `line`, `col`,
`no_fix_reason`, `cause`, `labels`, `clears`, and a finding's own members).
A span is `{file, start, end}`; `origin` is `{path, source_digest}`, the
SHA-256 of the exact bytes checked, so a consumer whose current text hashes
differently knows the report is stale. A diagnostic with no span has a null
`span`, `origin`, `line` and `col`. Each `fix_edits` entry is
`{span, new_text, safety}` and names its own file in `span.file`; `fix_edits`
is always present, empty when a `no_fix_reason` explains why. Each diagnostic
carries its registered `code` and its `name` (`Jet.ReturnTypeMismatch`, or a
library's own type path). Its `cause` array is
nearest-first and contains `code`, `span`, `origin`, `line`, and `col` fields.
Repeated codes are not deduplicated. Every field comes from that cause's own
`DiagnosticCause` and originating source snapshot; unknown fields are `null`
and never inherit the root diagnostic's location. If a source snapshot is
unavailable, the projection must not invent a path, line, column, or `0:0`
position. An explicitly supplied byte span remains unchanged.

A report's file names (the root's `span.file` and `origin.path`, each cause's
and each `fix_edits` entry's) follow one rule for every code
(D-REPORT-PATH1). A file under the
folder jet ran in is named relative to that folder. Another file of the
project that folder belongs to (its workspace, repository or package root) is
named with `../` steps from it. Any other file keeps its absolute path. A
report therefore resolves from the folder jet ran in, and it does not carry
the machine's directory layout for a project's own files. LSP keeps absolute
`file://` URIs.

Registry-supplied machine next actions must apply to the actual diagnostic,
not leak a registry example's names. E0104's `no_fix_reason.next` directs the
learner to the called function or method's parameters and argument count;
an arity error for `List.pop`, `String.split` or `Map.get` never points to an
unrelated `show` definition. A row that writes no `fix_next` has no next step
of its own: its `no_fix_reason.next` is the diagnostic's `fix`, as the report
fills it, never the row's text with its holes.

Bundle checks retain the owning source snapshot when a later phase reports
against a module-local span. In particular, solved-effect boundary diagnostics
belong to the function's declaring module, not the bundle entry file. The
Jet checker attaches the module's source segments when publishing effect
reports; the reference checker attaches the same origin before merging them.
For a transitive unbounded trait dispatch (E0743), the witness is the actual
dispatch call in the callee's module, even when the effect ceiling belongs to
a caller elsewhere. If that witness has no identifiable source module, the
report remains unlocated instead of borrowing the caller's position.
When both the ceiling and its dispatch witness belong to the entry module,
the entry's existing supplied rendering context is retained unchanged.

## No-OS E3301 contract

E3301 is the registered rule for an OS-dependent API selected for a no-OS
target. The exact rendered snapshot is part of the contract and is kept in
`Tests/UI/freestanding_e3301.stderr`:

```text
Error: Jet.OsApiOnNoOsTarget: `files.read` is not available on a no-OS target.
  --> Tests/UI/freestanding_e3301.jet:5:11
    |
  5 |     _: fs.read("config.txt")
    |           ^^^^
 Why: No-OS targets have no OS; only `core`-level APIs are available.
 Fix: Embed the data at compile time with `@embed("file")`, or select a hosted target.
More: jet-lang.dev/e/Jet.OsApiOnNoOsTarget
```

`Tests/Cases/Cross/e3301_fs_read_in_freestanding.case` builds the same
`fs.read` fixture for the `wasm.no-os` target and checks E3301 and the `no-OS`
wording. The registry row is E3301 in
`Compiler/Prelude/Diagnostics.jet`; the checker raises it from the no-OS target
environment in `Compiler/JetSema/Source/Sema/Calls/Core.jet`. Hosted and no-OS
behavior therefore share the same diagnostic renderer while the target rule
remains explicit.

E3301 covers the modules no machine without an OS can serve (`core.files`,
the network and HTTP modules, `core.tasks`, `core.process`, `core.log`,
`core.watcher`, `core.crypto.vault`) and `#Live`. A Core operation a machine's
declared services can back, such as `core.time`'s clocks or `core.term`'s
reads and writes, is checked against the selected machine instead: each
service the operation needs that the machine's profile lacks is E3311 at the
first use in each module (`sema_target_capability_check` in
`Compiler/JetSema/Source/Sema/TargetDenials.jet`). `jet build --target <machine>`
and `jet check --target <machine>` select the machine; `board.sensor_v1`
declares a monotonic clock, so `time.instant()` is accepted for it and
`time.now()` is refused, as `Tests/UI/target_missing_capability_e3311.stderr`
shows.

E3301 and `#Live` are refused in the program's own code, the modules of the
package being built. A body outside it, in Core or a package alike, is judged
by reachability, with no exemption by name: a module that needs an OS which
the program's entries reach through Core or a package is E3301 at the
program's own call that leads to it (`sema_target_no_os_reach_check` in
`Compiler/JetSema/Source/Sema/TargetDenials.jet`), and a body the program
never reaches, such as Core's file handling in a program that never opens a
file, is never refused.

## No-heap E3303 contract

On a machine with no OS whose allocator provides no heap (`// @no-os`,
`board.sensor_v1`, `board.virt_aarch64`, `wasm.no-os`), nothing the program's
entries reach may allocate. The proof is the one behind `-[!Mem.Alloc]>`
(`sema_effect_memory_search` in `Compiler/JetSema/Source/Sema/Effects/Checks.jet`):
it starts at the entry module's `run` and each linked output, and it follows
calls into Core and packages as into the program's own code. It runs once the
program's bodies check, so an E3301 or other error is not repeated as a heap
use. An allocation in the program's own code is E3303 at the allocating
expression, as `Tests/UI/freestanding_e3303.stderr` shows. An allocation
inside Core or a package is E3303 at the program's own call that leads to it;
the note names the function and the line that allocates, and the call chain
lists each step from the entry, as `Tests/UI/no_heap_target_core_path.stderr`
shows. A foreign body is not followed, since it runs on the machine's own
memory, and neither is an open dispatch (a trait-value or function-value call
whose implementations this proof does not yet seal), so a call through one is
not refused.

## Effect-cap spelling E0785 contract

An effect cap has one spelling: `#FX(…)` written above its module, struct,
enum, trait or block, and `#FX()` for the pure, empty cap. E0785
(`EffectCapSpelling`, a parse-stage rule) refuses the two other shapes where
they are written, each with a behavior-preserving source edit:

- a bare `#FX` with no list, whose fix writes `#FX()`, as
  `Tests/UI/Effects/bare_fx_marker_is_refused.stderr` shows;
- an `#FX:` line inside a declaration's body, whose fix moves the cap above
  the declaration as `#FX(…)`, as
  `Tests/UI/Effects/inbody_fx_line_is_refused.stderr` shows.

The diagnostic is at the written marker, and it names the owning declaration
for a body line. A cap that is spelled correctly but names an effect its
members exceed is a different rule (E0749 and its siblings), never E0785.

## Explain and website output

`jet explain Jet.Name` and `jet explain <CODE>` resolve the same registry rows offline through
[`Explain.jet`](../../Compiler/JetCLI/Source/CLI/Explain.jet), and stay concise. The website is another
projection of that data: [`Docs/Site/generate.jet`](../Site/generate.jet) writes
the error index and one guide page per registered row. A guide page is
derived, never authored: What, Why and Fix come from the row; Causes give the
row's moment and stages and the distinct reports its UI snapshots show; Pitfalls
come from the row's tier, lint policy, fix or `no_fix` reason, `jet fmt`
behavior, safety class and expert path, plus the notes its reports add; the
exercised example is the first UI snapshot that names the row, with the source
that prints it, or an honest N/A; and the status line comes from
`Tests/diagnostics_uncovered.tsv` (a `dead` row is no longer emitted). An internal
error has no row and so no page. Neither CLI help nor a website page is an
alternate diagnostic catalog. `jet test Tests/Guards --filter
diagnostic_guide_pages` runs the generator and checks that every row has
exactly one guide page with every section, that each code page only sends a
reader on, and that every link resolves inside the site.

`jet explain <token>` answers a sigil or operator from the syntax dictionary
([`SyntaxDictionaryData.jet`](../../Compiler/JetCLI/Source/CLI/SyntaxDictionaryData.jet)) in
plain words: every meaning by position (`^^` on a parameter type takes the
value; between two values it is logical and), an example for each, what happens afterwards, and
related codes. The REPL `?` and LSP hover show the same text. The registry
constant and owning decision appear only with `--verbose`.

## Adding or changing a diagnostic

1. Confirm that the front end owns the rule, the code is not already registered,
   and the language rule is ratified. Add or edit one typed row in
   `Diagnostics.jet`.
2. At the raise site, provide only the row's named-hole values and any
   structured fix supported by the registry. Do not hand-write a second
   What/Why/Fix template.
3. Add or update the matching snapshot under `Tests/UI/` or `Tests/UILint/`.
   It must point at the actionable source span, preserve structured fields, and
   contain no raw backend error.
4. Run `jet test Tests/Guards --filter census` and
   `jet test Tests/Guards/CompilerGuards`. The census
   (`Tests/Guards/diagnostic_census.jet`) fails on a row nothing emits, an
   emitted row no rendered output shows, a compiler diagnostic with no ui
   snapshot, and an emitted code with no row, unless
   `Tests/diagnostics_census_baseline.tsv` admits the gap; that baseline only
   shrinks. `jet Tools/Agent/LaneCheck.jet` runs the same gate
   (`jet Tools/Agent/DiagnosticEmitters.jet --gate`), naming each code it
   refuses. `Tests/diagnostics_uncovered.tsv` lists each code no ui snapshot
   shows with every source line that emits it, or as `dead`; refresh it with
   `jet Tools/Agent/DiagnosticEmitters.jet --write`, and `--check` it.
   The row itself has no copy to regenerate: the build refuses a row
   with neither a structured edit nor a `no_fix` reason. The guide page
   `Docs/Site/Dist/e/<Jet.Name>/index.html`, and under
   `Docs/Site/Dist/e/<code>/index.html` a page that sends an older link to it,
   are written by `jet generate.jet` in `Docs/Site`; never edit them by hand.
5. Run the focused snapshot and coverage checks, then check
   `jet explain Jet.Name`. Test rendered behavior where applicable; do not add a
   persistent Markdown mirror.
   Machine-fix proofs also compare byte spans, secondary labels, edits, and
   their applicability and safety grades; matching prose alone does not prove
   that a machine fix edits the right source.

Coverage checks both directions: each emitted code has one registered row and
snapshot, and each row is emitted; a row nothing emits is deleted from
the source. Keep one meaning across AOT, `jet run`, the interpreter, LSP,
machine output, and web. Documentation and rendering changes must not mint a
new diagnostic or change compiler semantics.

### Running and blessing snapshots

From the checkout root, `jet test Compiler --profile ui` compares UI and lint
snapshots; a positional filter (`jet test Compiler --profile ui <repo-relative-name>`)
focuses the selection, and `JET_CI_EVIDENCE_DIR=<dir>` writes machine-readable
verdicts to `<dir>/ui.json`. `jet test Compiler --profile ui --diagnostic-coverage`
runs the suite's coverage entry instead of its rows: it checks
independently derived emitted and rendered code sets against the exceptions in
`Tests/diagnostics_coverage_allowlist.tsv` (lowering-only ceiling: 152).
Blessing that entry (the same command with `-u`)
rewrites the allowlist without its stale rows; it never adds one. The emission
scan reads the `.jet` sources under `Compiler/`, `Jetpack/` and `Core/`. The
allowlist is the suite's own ledger: the coverage entry fails on a listed code
that gained coverage and on an uncovered code it does not list, and the census
refuses a new compiler diagnostic with no ui snapshot.

Plain fixtures run `jet check` and record rendered stderr on failure, or
exactly `(no errors)` on success, even when advisory lints exist. Lint fixtures
run `jet check --verbose`: they must succeed and emit at least one warning.
The lint invocation is admitted only after a same-head comparison against
Cargo's `lint_snapshots` reports zero `.warn` mismatches; advisory differences
are not filtered out.
Only the CLI's final summary/explain envelope and volatile root paths are
normalized; diagnostic bodies are retained. Group directories are recursive;
project entries stop recursion. Fixed companions must check clean, build, and
run on each selected tier. Internal fixture directives without a public CLI
capability are `REFUSED`, never silently converted to ordinary checks.

After reviewing a compiler change, bless only the affected fixture:

```sh
jet test Compiler --profile ui Tests/UI/example.jet -u
```

Blessing creates or updates that fixture's snapshot from actual tool output.
A lower diagnostic count is refused unless the reviewed invocation names the
fixture in `--allow-shrink Tests/UI/example.jet`. A sharded profile refuses `-u`.
Expected files are read-only in ordinary runs.


## Latency and runtime-query boundaries

D-DEV3 is a wall-clock promise: a save gives diagnostic feedback in well under
200ms. No running test measures it yet (#6650). This is the user latency contract, not a
claim that every machine has one fixed runtime.

Layout infeasibility is deliberately different.
`Tests/Cases/Layout/infeasible_value_read_panics_loudly.case` records that
an infeasible constraint is a runtime query followed by a panic, not a static
diagnostic. Do not document it as a compile-time error or add a diagnostic row
for it without changing that contract and its tests.

## Method-call fallback diagnostics

The existing E0102 method fallback keeps the call span and registered
What/Why/Fix representation. When a generic type-parameter call matches a known
trait method, the checker reports that method's existing E0104 arity contract
and uses E0901 when the required trait bound is missing; it does not invent a
method or diagnostic code.

One-pass `Iter` and `ViewIter` values do not hold a cursor. A declined
cursor-style operation must say that pulling a value consumes the source. A
list-only operation must also say that `.to_list()` consumes the source and
allocates the materialized list. The fix names the loop, lazy adapter, or
materializer available to the programmer.

Core receiver types have a closed method surface. Their fallback fixes may
name a documented operation or a safe spelling edit, but must not suggest
adding an `impl` to a protected Core type. A user-defined type wins the
reserved-name guard and retains the ordinary user-type fix.

## Compiler ownership consumers

Native lowering and code generation detach copyable scalar IDs from owner
projections before requesting write access to that owner. A detached scalar
does not allocate or duplicate an aggregate. This keeps parameter debug binds,
result storage writes, reachability requests, sentry exits, and pattern-cache
block switching within the existing read/write loan contract.

Compiler comparisons against an already-bound optional ID or interpolated
symbol use parenthesized value expressions, not capture patterns. Decision
hashing passes byte ranges as `View<U8>` and projects only runtime-part variants
present in the canonical runtime inventory.

Prepared host Shared transfers validate the borrowed tree before committing
the owner alias. After that commit, adoption updates the original carrier
through write views; it does not copy containers, finalizers, or cleanup roots.
An adoption failure after alias commitment is a consumed failure, never a
rejection that pretends the original Source alias is still active.

Recursive host type-shape growth detaches the needed struct payload at a call
boundary before growing its owner vector. Compiler carriers whose tables move
into a separate program owner restore their empty moved fields before the
remaining carrier is borrowed again.

Boolean values returned by `Never!` helpers consume their checked failure
carrier before entering logical joins.

An internal IR build failure preserves its underlying reason and
source-byte span in the existing ICE report and exits 101 under I2.

An exhaustive value-form Result dispatch checks its subject once, including
when coverage visits an `.Err` arm before an `.Ok` arm. The ordinary condition
walk reuses the already checked carrier and its elaborated expression; coverage
must not repeat ownership effects and manufacture an earlier-loop E0121.
Native Jet already hoists dispatch subjects into one checked compiler local.
The regression restores the original Core service rollback body and executes
an Err-first taking subject with a single-use owner and a call counter.

Converting a checked String failure payload into the canonical Prelude `Err`
record also retains that checked message. The record checker still supplies
private defaults and applies visibility, field-type and view-escape rules;
it must not re-infer a taking call inside the synthesized message field.
Native Jet constructs the default-error record before checking its fields.
The same runtime regression exercises both outer and branch-local single-use
owners in deferred Err arms before the new taking dispatch.
When lowering such a value-if, the Err literal's absent success slot takes the
live sibling's checked carrier type, not the enclosing function's return type.

FileReader and FileWriter streams are neither Clone nor Debug, even
when their opaque checked type has no generic arguments. Enclosing records
must not gain those structural derives from an empty argument list. Checked
source value hooks, such as Debug, remain available.
Retained native config and Encode helpers use the canonical Dyn carrier.

Source-hook capability queries snapshot only the type identity, key and span
before a write-access call on the owning emission context. The hook lookup does
not require copying a full type definition or its field/variant lists, and
the checked program rows remain unchanged.

Manifestless script binding searches keep first-match root, entry-file and
import-reference indices. Missing roots or files return normally; missing
references append the existing E0003 diagnostic and continue to the next
admission. These statement exits are outside finite value-loop fallbacks, whose
exhaustion route cannot carry a multi-statement diagnostic block.
The run-suite regression
`Tests/Run/LanguageFeatures/MetadataAndDependencySearch.jet` exercises all three metadata
snapshots, unchanged definition payloads, absent roots/files, duplicate
first-match candidates and continuation after a missing reference.
