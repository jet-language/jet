# Builds and language tools

This page is part of the [Jet language specification](../spec.md). It covers
the build options, deep checks, size-oriented builds, fault reports, output
places, language server, and the hand-rolled parser contracts at compiler and
package boundaries. The language contract itself stays in the specification;
vocabulary is defined in [Jet vocabulary](../vocabulary.md).

## Size-oriented builds and language tooling

### Agent primer (`jet primer`)

`jet primer [--json] [--check] [--list-sections] [--section <name>]` prints a
single-source ~12,000-token orientation document for agents and cold-start
contributors covering Jet's syntax and semantics ledger, reserved and contextual
keywords, built-in types, effect vocabulary, registered markers, and a budgeted
Core library index. Every section is projected directly from the compiler's own
registries (`Compiler/JetFoundation/Data/Syntax/` via `SYNTAX_LEXICAL_LEDGER`,
each token's meaning from the syntax dictionary `jet explain` reads,
`EFFECT_VOCABULARY_ROWS`, `registration_marker_rules()`, and `CORE_MODULE_EXPORTS`
from `Core/` sources) with no hand-written duplicate copy. `jet inspect digest`
reuses the same single source in `Compiler/JetCLI/Source/CLI/Primer.jet` for its
primer sections while keeping full per-module Core listings and the complete
diagnostic catalog on demand (`jet explain <NAME|TOKEN>` and
`jet inspect digest --topic <name>`). `jet primer --check` and
`Tests/Guards/primer_drift.jet` fail if the primer drifts from the registries,
loses determinism, re-introduces duplicated primer prose, or exceeds its target
token band (`[8,000, 16,000]` estimated tokens). Adding `jet primer` introduces
no new Jet language tokens, so editor grammars (`Tools/Editors/`) require no
syntax-highlight changes. Example:
[`Examples/Tooling/Primer/Primer.jet`](../../../Examples/Tooling/Primer/Primer.jet).

### Source notes (`jet inspect notes`)

A line comment written `//@name` or `//@name(value)` is a note for people and
tools. The name is letters, digits, `_` and `-`, straight after `//@`; what
follows is the note's text:

```jet
total: fn(prices: [Int]) -> Int {
    prices.sum() //@owner(shop) ask before changing
}
```

`jet inspect notes [TARGET] [--tag NAME] [--module NAME] [--json]` lists the
notes of the project, or of the file or folder `TARGET`, each with its file and
line. It reads every folder but `.git`, `.jet`, `node_modules` and `target`, as
the editor's workspace search does. `--tag` and `--module` narrow the list, and
the two combine:

```text
$ jet inspect notes --tag owner
1 note
  shop.jet:2  @owner(shop)  ask before changing
```

The command compiles nothing, so it also answers for a program that doesn't
check. In an editor, the file outline shows a file's notes and the workspace
search finds them by tag. Notes are plain comments: added to lines that are
already there, they change no byte of the built program, its debug information
included.

### Build options

Build options come from one table (`JET_BUILD_OPTIONS`). Each row is
settable in three places that spell it the same way: a profile field in
`package.jet` (`build: { release: Build{ optimize: O2 } }`), a call in
`build: fn` (`b.optimize(.O2)`), and a flag (`-O2`). Layers apply in order
over the command's stock values (`jet build` optimizes `O2`; `jet run`,
`jet dev` and `jet test` optimize `O0`):
profile, then `build: fn`, then the flag. A flag that replaces a profile or
`build: fn` value prints one `note:` line naming the replaced value and where it
was written. `b.pin(.optimize, .O2)` fixes the value for every build; a flag
with another value is E2113. `jet run` reads profiles and flags, not
`build: fn`. Example:
[`Examples/Tooling/Build/BuildOptions`](../../../Examples/Tooling/Build/BuildOptions/run.jet).

No build option turns a runtime check off. Every list index is checked on O0,
O1, O2 and `--release`, and an index out of range stops the program; the one
place a check can go is an `#Unchecked(bounds)` block inside `#Raw` (see
[Unchecked blocks](../spec.md#unchecked-blocks)), the audited `check_removal`
gate. Jai's `null` and `casts` checks have no row: a
reference is never null and a raw pointer's validity is the `#Raw` author's
obligation, and a conversion is total or returns an Optional, so there is no check to switch. A profile field, flag or
`build: fn` call of either name is refused with that law. Example:
[`Tests/Cases/BuildEntry/build_option_refusals_name_their_law.case`](../../../Tests/Cases/BuildEntry/build_option_refusals_name_their_law.case).

The `debug_info` and `small` rows hold a Bool: a profile field writes
`debug_info: false`, `build: fn` writes `b.debug_info(false)`, and the flag
writes `--debug-info false` (its value is the next word, as `split` is one
too); `--small` means `true` and `--no-small` means `false`.
`debug_info` (stock `true`) says whether the image carries DWARF debug info
and the location table crash reports read (`.debug_jetline`). Both describe
only the functions the image holds: the link drops the debug records of the
functions nothing reaches.
With `false` the image has no `.debug_*` section; `.eh_frame` stays, and a
crash report prints the faulting address and the return addresses of its
frames instead of function names and lines.

An image's symbol table names each Jet function by its Jet path: its module
and its name joined by `.` (`fib_sum: fn` in `prog.jet` is `prog.fib_sum`),
so `nm`, `perf`, `gdb` and `lldb` show Jet names, and `fib_sum` in `prog`
stays apart from `sum` in `prog_fib`. A closure, an instance or a split part
adds its suffix after the name (`prog.fib_sum__lambda_<hash>`). The Core
library's exports and the runtime's keep their C names (`jet_core_fn_*`,
`jet_rt_*`).

`debug_info` also takes `split`, the value of the stock `release` profile
(`--release` is `optimize: O2` and `debug_info: split`; a `release` profile
in `package.jet` replaces both). Under `split`, `jet build` writes the DWARF,
the location table, the symbol table and the section headers to a side file
filed in the package's symbol store as
`.jet/symbols/.build-id/<first two hex digits>/<rest>.debug`, and
`<image>.debug` beside the image is a hard link to it, a second name of the
same file, so an output directory inside the package holds no symbolic link
for the next command's source walk to refuse (a copy across file systems,
or where the file system has no hard links). The image keeps its loaded
segments and a GNU build-id note under one `PT_NOTE` header, with section
headers naming that note and a `.gnu_debuglink` that gives the side file's
name, `<image>.debug`, and its CRC-32; it names no directory, so the image is
the same bytes wherever the package is built. The build id hashes both
files: a debugger given only the image (`lldb`, `gdb`) follows the debug
link into the store, and debuggers and profilers given the store (`gdb`'s
`debug-file-directory`, `perf`'s build-id lookup) find the side file by id. An
image that links no unwinder (no code of it unwinds the stack; a crash report
walks frame pointers) moves its call frame information to the side file too,
as `.debug_frame`, so its loaded segments hold no `.eh_frame`; with an
unwinder `.eh_frame` stays loaded. A crash report of the image prints
addresses: its first line, then `Build <id> (names and lines: jet crash)`
with the image's build id, then `Backtrace:` with the faulting address and,
under `backtrace: full` or for a stack overflow, the return addresses
(`backtrace: off` prints no frame). `jet crash < report.txt`, run in the
package that built the image or a directory below it, reads that report,
finds the side file in the symbol store and prints the report a
`debug_info: true` build of the program prints: the same functions, lines and
source. A report with no `Build` line is E2114, and a build id the store
doesn't hold is E2115.
`jet run`, `jet dev` and `jet test` keep the debug info in the image under
`split`, as under `true`, so their crash reports name functions and lines.
`backtrace: full` stays legal with `split`. A user who wants the debug info
in a release image writes `--debug-info true` or `debug_info: true` in a
`release` profile.
`jet debug` of an image without DWARF of its own follows its
`.gnu_debuglink`: it reads the named file beside the image, else, for an
image with a build id, `.jet/symbols/.build-id/<first two hex
digits>/<rest>.debug` in the image's directory, the working directory or
the nearest directory above either that holds one, else the same path under
`jet/symbols` in the user's cache home (`$XDG_CACHE_HOME`, else `~/.cache`).
Only a file whose CRC-32 is the link's is read: a file of that name from
another build is refused by name, and so is a link to a file in none of these
places (E2203), so the debugger never shows another build's frames. The toolchain's own `jet` is built this way: the compiler
build moves its DWARF to `jet.debug` beside it and keeps its symbols and
its Jet line table in `jet`, so `jet`'s fault reports and profiles name
their frames without the side file.

### Deep checks

Every deep check is off by default, in every profile. `jet
run`, `jet dev`, `jet test`, `jet build`, `jet debug` and `jet repl` take
`--deep-checks`: the bare
flag keeps every deep check of the program and its Jet libraries, and
`--deep-checks-in <scope>` keeps those of one declaration and everything under
it. A scope is a dotted path, `<package>(.<name>)*`: the package's declared
`package.jet` name, then its module, type and function names, all joined by
`.` (`--deep-checks-in tree`, `tree.run`, `tree.balance.rebuild`,
`tree.balance.Tree.rebalance`). Code outside a named package has no scope,
so only the bare flag keeps its deep checks. The flag repeats, and the
scopes add up. An empty or malformed scope, such as `tree::run` or
`tree..run`, is E2119 before the compile starts. After checking, a scope is
read as every dotted path is, at its longest prefix that names one module of
the program (the package, or the package and its file and inline modules):
a scope whose prefix names no module or more than one is E2122, one that
names no declaration is E2120, and one whose declarations hold no deep
check is E2121, even beside a bare flag or another scope that keeps one; the
E2120 and E2121 fix offers the scopes that do. The selection is part of the
compile's identity,
so a cached image built with one selection never serves another; equal
selections written in any order share it. Example:
[`Tests/UI/deep_checks_unmatched_scope`](../../../Tests/UI/deep_checks_unmatched_scope.jet).

A `--deep-checks` after a standalone `--` is the program's argument, never a
selection. The command line and a caller that embeds the compiler give the
same typed request, which the compiler resolves once. `jet debug` builds the
image it debugs with the selection. `jet dev` keeps its launch
selection across every rebuild, and a `jet repl` session keeps the one it
started with for every turn: another selection is another session, which
neither resets nor takes over the first.

A deep check is type-checked in every build, kept or not, and it may only
look. It reads the state around it but never changes it: a write to, a write
window on, or a move out of a local, parameter, `self` or module binding made
before the `#On(.Deep)` body is E0517, while a binding the body makes itself
changes freely. It reaches no effect but `Panic`, `Mem.*` and `Raw`,
itself or through any call, lambda or method it reaches: file, network,
clock, randomness, logging and the rest are E0713. Those three stay under the
function's own denials, as anywhere else. It never
leaves its body: a `return`, or a `break` or `skip` steering a loop outside
it, is E0515, and a `!`, `?` or propagating call that would pass out is
E0516. A lambda made in the body leaves only itself, and its writes to the
state around the check are still E0517. Examples:
[`Tests/UI/deep_check_changes_state`](../../../Tests/UI/deep_check_changes_state.jet),
[`Tests/UI/deep_check_effect`](../../../Tests/UI/deep_check_effect.jet),
[`Tests/UI/deep_check_break`](../../../Tests/UI/deep_check_break.jet),
[`Tests/UI/deep_check_try`](../../../Tests/UI/deep_check_try.jet).

An `#Off` body, a `#run { … }` block, and a `#Requires` or `#Ensures` condition are
sealed the same way: an `#Off` body is in some builds and not others, a `#run`
block runs while building, and a contract condition is a claim checked around
a call, so a `return`, a `break` or `skip` steering a loop outside the body,
or a failure passing out of it (a fallible call with no `!!` or `or`) is E0519
whether the body is kept or erased. A lambda made in the body leaves only
itself. A pattern test that binds names is a condition, never a value: as a
stored value, an argument, a field, or a returned value, `x == .Val(v)` is
E0520, while `x == .Val(_)` binds nothing and is a plain `Bool`. Across `&&`
the right side and the branch see the left side's names. Across `||` both
sides must bind the same names (E0521 otherwise), each at one type (E0522
otherwise); the branch then holds a
copy of each name from the side that matched, and the right side does not
see the left side's names. `!p` binds nothing in its own branch: its names
hold in its `else`, as if the test were `p` with the two branches exchanged
(`if !(x == .Val(v)) { 0 } else { v + 1 }`). A guard
`if !(x == .Val(v)) { … }` with no `else` whose body always leaves
(`return`, `break`, `skip`, `panic`) binds `v` for the rest of the block,
exactly as `x == .Val(v) ?? { … }` does. Examples:
[`Tests/UI/sealed_off_break`](../../../Tests/UI/sealed_off_break.jet),
[`Tests/UI/sealed_run_return`](../../../Tests/UI/sealed_run_return.jet),
[`Tests/UI/sealed_pre_return`](../../../Tests/UI/sealed_pre_return.jet),
[`Tests/UI/sealed_off_propagate`](../../../Tests/UI/sealed_off_propagate.jet),
[`Tests/UI/binding_test_not_condition`](../../../Tests/UI/binding_test_not_condition.jet),
[`Tests/UI/binding_test_argument`](../../../Tests/UI/binding_test_argument.jet),
[`Tests/UI/or_binding_mismatch`](../../../Tests/UI/or_binding_mismatch.jet),
[`Examples/Basics/FlowBindingAlgebra`](../../../Examples/Basics/FlowBindingAlgebra.jet).

### Size-oriented builds

`small` (stock `false`) favors a smaller binary: with `true` the optimizer
inlines only within the O1 limits (callee size and per-caller budget, and no
once-called callees) at any `optimize` level, so inlining grows the code no
more than `optimize: O1` does. `jet build --small` sets it `true` and
`--no-small` sets it `false`. Jai's
`min_size` has no row, since the native backend has no separate size pass. The
command-line help describes the flag as “Favor a smaller binary”; it does not
promise a particular byte-size ratio. Example:
[`Tests/Run/Tooling/BuildDebugInfo`](../../../Tests/Run/Tooling/BuildDebugInfo/run.jet).

`inline` says which unmarked callees the optimizer inlines at `optimize: O1`
and `O2`. `auto` (the stock) picks them by size, within the level's limits;
`always_marked` and `off` take none. A function marked `#Inline(Always)` is
inlined at every direct call under every value and on every tier, `O0`
(`jet run`, `jet dev`), `O1`, `O2`, the web build and compile-time code
alike, whatever its size and with no per-caller budget (`small` does not
limit it), or the program is refused: the mark is a guarantee, not a hint.
It also covers a body that writes a parameter or whose arithmetic can stop
in another file (the stop reports at the call's line). Sema refuses a mark
the inliner could not keep: a function that calls itself or another marked
function calling back (E0917), one taken as a value (E0918), a `#Scrub`
routine (E1016), one that reads
`context.trace` (E1017), and one with a foreign body, `#FFI(c)`,
`#FFI(asm)` or `#Import(c)` (E1021). A marked call left uninlined is a
compiler bug (exit 101). For an unmarked callee the inliner does not splice
a recursive callee, a callee that writes a parameter, an `#FFI(asm)` leaf,
or a callee from another file whose arithmetic can stop (a division by a
constant other than 0 and -1 cannot).
`build: fn` writes `b.inline(.AlwaysMarked)`, and the
flag writes `--inline always_marked`. Example:
[`Tests/Run/Tooling/BuildInline`](../../../Tests/Run/Tooling/BuildInline/run.jet).

### Fault reports and unreached functions

`backtrace` (stock `full`) says what a native fault report prints after its
first line. `full` prints every Jet frame with its file and line, read from the
image's debug info. `brief` prints only the faulting frame. A stack-overflow
report names the innermost Jet function and its line under both `full` and
`brief`. `off` prints no frame: the report is the stop line alone, for example
`Stop: Jet.StackOverflow: Stack overflow`. Naming frames needs `debug_info`, so writing
`backtrace: full` (in a profile, in `build: fn` or as `--backtrace full`)
together with `debug_info: false` is refused with E2104. The stock `full` under
`debug_info: false` prints the return addresses instead. A program stop (a
`panic`, a failed `assert` or `assert_eq`, a bounds or arithmetic stop)
follows the same rule: `brief` prints its stopping frame (location, source
line and locals), and `off` prints none of it, only the stop line and its Why,
Fix and More. A stop raised inside Core names the user's code, not a Core
line. Its location is the innermost calling frame outside Core, the user's
call that reached it, with no source line. A web build finds it the same way:
the program module carries its own location table (the `jet.lines` custom
section), and the page host reads the calling chain's Jet frames from it.
The Core site is printed only when the image has no location table to find
that frame in. Example:
[`Examples/Math/IntPowNegativeStop`](../../../Examples/Math/IntPowNegativeStop.jet).

`dead_code` (stock `remove`) says whether the image keeps functions the entry
never reaches. `remove` builds only the reached ones, and for `jet build`,
`jet run`, a script and `jet dev` it lowers only those of the package's own
modules: the ones its roots reach. The roots are the entry, its jobs, every
function under a marker (`#Export(c)` among them) or that the compiler
generates, and a foreign call's callback or `undo` function; a
function passed as a value is reached through the body that names it. `keep`
also builds every non-generic function of the package's own modules, so the
image carries them (a generic function is still built only for the instances
a call reaches), and links every runtime export the program never calls,
for code compiled later against the image (`jet debug`'s `fix` and its
evaluations). The runtime starts as the program's own code decides: a kept
export turns on no part of it (the checked heap stays off without
`--checked-alloc`). A dependency package's function is lowered only when a
lowered body reaches it, under either setting and in every command but
`jet test`, as a Core function is: an unreached one costs the build nothing
past its check.
`build: fn` writes `b.backtrace(.Brief)` and `b.dead_code(.Keep)`, and the
flags write `--backtrace brief` and `--dead-code keep`. Example:
[`Tests/Run/Tooling/BuildBacktrace`](../../../Tests/Run/Tooling/BuildBacktrace/run.jet).

`zones` (stock `keep`) says whether the image keeps its `core.perf` zone
sites. Under `keep` each zone open and close, and each frame mark or plot
with its arguments, moves to a stub after its function's other code, and its
place in the hot code is one instruction that falls through while zones are
off. The link lists the sites in a note of the image (the `jet.zone_sites`
part), so no code runs at startup to register them; `jet perf run` and `jet
perf attach` read the note and patch every listed site into a jump to its
stub, which makes the call and jumps back, so a zone costs one untaken
instruction until a profiler records it.
The link lays the runtime code that only zone stubs reach after all other
code, in a load segment of its own, so a run that records no zone maps none
of it; the code that patches the sites is reached only once a profiler
turns zones on.
Where the system refuses to rewrite the program's code, zones stay off and
the trace says why. `strip` leaves the zone sites out: the image never
records a zone, and no profiler can turn them on. Frame marks, plots and
`core.log` spans are kept under both. `build: fn` writes `b.zones(.Strip)`,
and the flag writes `--zones strip`. Cases:
[`Tests/Cases/Perf/zones_strip_setting_leaves_no_site.case`](../../../Tests/Cases/Perf/zones_strip_setting_leaves_no_site.case),
[`Tests/Cases/Perf/zone_sites_are_patched_jumps.case`](../../../Tests/Cases/Perf/zone_sites_are_patched_jumps.case),
[`Tests/Cases/Perf/zone_only_code_is_laid_after_hot_code.case`](../../../Tests/Cases/Perf/zone_only_code_is_laid_after_hot_code.case),
[`Tests/Cases/Perf/zone_sites_add_only_their_spans_to_hot_code.case`](../../../Tests/Cases/Perf/zone_sites_add_only_their_spans_to_hot_code.case).

`checked_alloc` (stock `false`) holds a Bool. With `true` the program links
the runtime's checked memory allocator and runs with it from its first
allocation: every heap block carries guard words and the call chain that
allocated it, and a double free, a free of a pointer the heap never handed
out, a free with another size or alignment than the allocation's, a write
past a block's end or a write into a freed block (freed blocks wait in a
quarantine and are checked as they leave it and when `main` returns) stops
the program with a report that names the block and the call sites, then
aborts. When `run` returns normally, the checked allocator's leak witness
looks at every block the program allocated that is still live: a block
nothing the program holds reaches (no global's value, no block of the
runtime's own, no block those reach) is a leak, and the witness writes
their count and bytes to stderr, then each allocating call chain with its
blocks. A task the exit abandons (still running a second after its cancel)
is named too, by the code it runs and where it was started. The witness
leaves the exit status as it is, and the entry's own drops run under it,
so `run`'s locals are freed before it looks. With `false` the image holds
none of the checked allocator or its witness, and the program reads
nothing at start to decide it. `jet build --checked-alloc`, `jet run --checked-alloc` and `jet test
--checked-alloc` are `true`, and so is a `jet test` profile whose suites
include a golden or cases corpus unless `--no-checked-alloc` is given;
`build: fn` writes `b.checked_alloc(true)`. The row is part of every build key, so a
checked build never reuses an unchecked one's outputs. A web build has no
checked allocator: `true` with `os: web` is refused (E2104).

### Output places, link inputs and targets

The `output_dir`, `libs`, `link_args`, `os` and `min_os` rows place the
executable, add native link inputs and name the target. `output_dir` and
`min_os` hold a string (`output_dir: "dist"`, `b.output_dir("dist")`,
`--output-dir dist`); `libs` and `link_args` hold a list of strings
(`libs: ["z"]`, `b.libs(["z"])`), and each flag adds one item
(`--libs z --libs bz2`). `build: fn` writes a string or list literal.

`output_dir` (stock `""`, which is `.jet/build`) is the directory `jet build`
writes its executables to, under the package root unless it is absolute. It
places a product without changing its bytes, so no cache key names it.
`jet run`, `jet dev` and `jet test` write no executable for it to place, and
a value written for them is refused with E2104.

`libs` names more C libraries the native link resolves foreign symbols
against. Each is a static archive, found like an undeclared `#Link` library:
in a `link_args` `-L` directory, then through `pkg-config`, then on the C
compiler's search path. `link_args` adds `-L<dir>` (a directory searched
first), `-l<name>` (a library, as in `libs`) and `.a` archive paths, under the
package root unless absolute. The native linker takes no flags and reads `ar`
archives only, so any other word is refused with E2104. Link inputs the
program's own declarations don't name are a `link_override` gate (see One
audited-gate law): `jet inspect gates FILE --link-args -lz` lists it, and a
package or organization `policy: { link_override: .Forbid }` refuses it with
E3415 before the program is linked.

`os` (stock `linux`; also `macos`, `windows`, `web` and `freestanding`) is the
operating system the image runs on. The native backend writes Linux x86-64 ELF
images, so every other value is refused with E2104. `min_os` (stock `""`) is
the oldest OS version the image runs on; a Linux ELF image has no versioned
ABI floor, so any value is refused with E2104. Example:
[`Examples/Tooling/Build/BuildLinkInputs`](../../../Examples/Tooling/Build/BuildLinkInputs/run.jet).

`link` (stock `default`) names the link step of each executable `jet build`
writes, and `post_link` (stock none) the steps run on each linked executable,
in order. `default` is Jet's own link. Any other value is a hook path: a
module path and a function name joined by `.`, naming a `#On(build.link)`
function for `link` and `#On(build.before_write)` functions for `post_link`.
A profile writes `link: tools.relink` and `post_link: [tools.sign]`, unquoted;
`build: fn` writes `b.link(tools.relink)` (`b.link(.Default)` for the stock)
and `b.post_link([tools.sign])`; the flags write `--link tools.relink` and
one `--post-link tools.sign` per step. A value that is no hook path, such as
`--link relink`, is refused with E2104.

`jet build` runs the link hook on each executable it writes, on every build.
It writes the link inputs, the program object, the runtime and any C or Core
libraries, under `.jet/build/link/<name>/`, and calls the hook on a
`LinkInputs` holding their paths, the `link_args` words, the output and the
`path` it is written to, each path relative to the package root. The hook
returns a `build.BuildAction`. One with no command (`inputs.default`, or
any action whose `run` is empty) is Jet's own link, in process, over the
action's `inputs` to its one output, the executable; it reads only relative
paths inside the project. Any other runs as a
build step: the program `run[0]` is found as a `find_program` probe finds
it, the rest of `run` are its arguments, it reads `inputs`, makes `outputs`,
which must hold the executable, and uses the effects in `allow`, which the
package, its workspace or `--allow` must grant (E3504 names one they
don't). It runs in the build sandbox, and the executable is the file it
wrote. A hook path no function marked `#On(build.link)` declares, a Jet
link input outside the project, and a step that fails or writes no
executable are E3506, naming the executable and where `link` was written;
Jet never links the executable another way. The hook itself runs as a
compile-time value, so it may only use what compile-time code may: a hook
that doesn't check, or reaches past that (a file read is E3410), stops with
that report's own code. Examples:
[`Tests/Cases/BuildEntry/custom_link_step.case`](../../../Tests/Cases/BuildEntry/custom_link_step.case),
[`Tests/Cases/BuildEntry/hook_stages_sandboxed.case`](../../../Tests/Cases/BuildEntry/hook_stages_sandboxed.case).
`jet run`, `jet test` and `jet dev` link their image in memory, and a web
build writes a WebAssembly module, so each refuses a link hook with E2104.

After the link, `jet build` runs each `post_link` step on the executable, in
order, on every build. It moves the linked file to
`.jet/build/link/<name>/post_link/<name>.0` and calls each hook on a
core.compiler `Artifact` whose `output` is the executable's name, `path` the
file before the step and `next` the file the step writes: the next
`<name>.<n>` in that folder, and the executable itself for the last step.
Each hook returns a `build.BuildAction` with a command, which runs as a link
step's does: it reads `path`, must list `next` in its outputs, and uses the
effects in `allow`, which the package, its workspace or `--allow` must
grant. A hook path no function marked `#On(build.before_write)` declares,
an action with no command, and a step that fails or writes no file are
E3506, naming the executable and where `post_link` was written; a hook that
doesn't run stops with its report's own code, as a link hook does. Each
leaves no executable. Examples:
[`Examples/Tooling/Build/PostLinkManifest`](../../../Examples/Tooling/Build/PostLinkManifest/tools.jet),
which embeds a manifest in the executable,
[`Tests/Cases/BuildEntry/post_link_step_signs_artifact.case`](../../../Tests/Cases/BuildEntry/post_link_step_signs_artifact.case).
Every other command, and a web build, refuses a post-link step with E2104.

### Compilation limits, scratch storage, and run-time type info

The `polymorph_depth`, `comptime_array_limit`, `temp_storage`, and `type_info`
rows belong to the same `JET_BUILD_OPTIONS` table and are settable from a
`package.jet` profile, `build: fn`, and the CLI:

- `polymorph_depth` (stock `64`, positive integer): caps both generic
  instantiation call-chain depth and generic type-argument nesting depth. A
  call that exceeds the limit is refused at compile time with E0909. Examples:
  [`Examples/Tooling/BuildOptions/PolymorphDepth`](../../../Examples/Tooling/BuildOptions/PolymorphDepth/run.jet),
  [`Tests/UI/polymorph_depth_exceeded`](../../../Tests/UI/polymorph_depth_exceeded.jet).
- `comptime_array_limit` (stock `1000000`, positive integer): caps the maximum
  element count of a compile-time array or list constructed during `#run`
  evaluation. Example:
  [`Examples/Tooling/BuildOptions/ComptimeArrayLimit`](../../../Examples/Tooling/BuildOptions/ComptimeArrayLimit/run.jet).
- `temp_storage` (stock `4096`, positive byte size such as `64KiB` or `4096`):
  sets the initial byte capacity of each task's scratch arena allocator.
  Example:
  [`Examples/Tooling/BuildOptions/TempStorage`](../../../Examples/Tooling/BuildOptions/TempStorage/run.jet).
- `type_info` (stock `reachable`; also `full` and `none`): selects which
  run-time type-information records the image retains. `reachable` keeps only
  types reachable from `reflect.of` calls and explicit retain roots; `full`
  retains every program-declared type; `none` strips run-time type info and
  refuses `reflect.of` at compile time with E2104. Examples:
  [`Examples/Tooling/BuildOptions/TypeInfo`](../../../Examples/Tooling/BuildOptions/TypeInfo/run.jet),
  [`Tests/UI/type_info_none_reflect`](../../../Tests/UI/type_info_none_reflect.jet).

### Output kinds, entry selection, CPU features, and diagnostic formats

- `output_kind` (stock `executable`; also `static_lib`, `dynamic_lib`,
  `object`, `check_only`): selects what `jet build` produces. `object` emits a
  relocatable ELF object (`<name>.o`); `check_only` runs checking without
  writing an artifact; `static_lib` writes a `.jetlib` library (`--lib` maps
  to `output_kind: static_lib`); `dynamic_lib` is refused with E2104 because
  Jet has no stable dynamic-library ABI. Non-build commands refuse any value
  other than `executable` with E2104.
- `output_name` (stock `""`, target or file stem): sets the base filename of
  the artifact `jet build` writes; path separators and non-build commands are
  refused with E2104.
- `entry` (stock `""`, default entry): names a dotted entry-point function path
  (such as `start` or `app.start`) to run or build from.
- `cpu_features` (stock empty, list of feature names such as `avx2` or
  `popcnt`): records additional target CPU features assumed for the build and
  exposed through `#build.cpu.features`. Unknown or target-incompatible feature
  names are refused with E2104.
- `diagnostic_format` (stock `human`; also `json` and `short`): selects
  standard human diagnostics, structured JSON compiler events, or concise
  one-line `file: code: message` diagnostics.
- Refused Jai option families: `null` and `casts` (memory safety and total or
  optional conversions), `backend` (Jet compiles through one compiler-owned native
  backend with no LLVM/C backend switch), `min_size` (use `--small`; the
  native backend has no separate size-only optimization pass), and
  `intermediate_dir` (intermediate artifacts are compiler-managed under
  `.jet/build` for deterministic, reproducible builds). Writing any refused
  name in a profile, `build: fn`, or CLI flag is refused with its law.
  Examples:
  [`Examples/Tooling/BuildOptions/OptionFamilies`](../../../Examples/Tooling/BuildOptions/OptionFamilies/run.jet),
  [`Tests/UI/build_option_null_refused`](../../../Tests/UI/build_option_null_refused.jet).

### Build-option recording and package policy

Every `jet build` records the resolved value, layer (`stock`, `profile`,
`build_fn`, or `flag`), pin state, and source site of every option row in
`.jet/build/options.json` and in `.jet/build/receipt.json`. `jet inspect build
--options` (and `--json`) prints the recorded table for the last build.

A package manifest or inline `package:` block can pin or forbid any row of the
build-option table under `policy: { build_options: { <option>: <value> | .Forbid } }`.
Any profile, `build: fn`, or CLI flag that sets a forbidden option or changes a
pinned option is refused with E2113, naming both the policy rule and where the
conflicting value was written. No option relaxes a safety check; an
`#Unchecked(bounds)` block is the source-level `check_removal` gate, subject to
`policy: { check_removal: .Forbid }` (E3415).
Examples:
[`Tests/UI/build_option_policy_forbid`](../../../Tests/UI/build_option_policy_forbid.jet),
[`Tests/Cases/BuildEntry/build_options_extended.case`](../../../Tests/Cases/BuildEntry/build_options_extended.case).

### Language server

`jet self lsp` speaks JSON-RPC over standard input and output. It uses the same
front end as checking, reads the import graph from disk, and overlays the open
buffer over those files. Diagnostics cover the complete document, and teaching
quick-fixes use `Diagnostic.edit`. Formatting is available through `jet fmt`.
The server's protocol loop accepts JSON-RPC requests and emits framed
`Content-Length` responses; clients do not need a second compiler process.
The LSP coverage is in `Compiler/JetLSP/Tests/LSP/` and
`Tests/Cases/LSP/`.

A name the check cannot resolve (E0102, E0107) gets one quick-fix per
declaration the document's module may reach under that name, each titled
with the identity the name then resolves to (`geo.area`): written through
the document's own import of the declaring module (`geo.area`), or added as
a `module.[name]` row to the document's imports. A re-export resolves to the
declaration it names. Which declarations a module may reach comes from the
check's name facts, never from the source text: a private declaration of
another package, a member, and a compiler-generated name are never offered,
and a name of the document's own package needs no import. The
`source.organizeImports` action drops the import rows and members the check
reports unused (L0103), keeps every other row as written, and keeps a row an
unresolved name's quick-fix writes through. A code action request whose
`context.only` names kinds gets the actions of those kinds alone.

The VS Code/Cursor client in `Tools/Editors/Vscode/` provides the TextMate grammar
and LSP transport. `install.sh` packages the extension. Server discovery uses
`jet.executablePath`, then `jet.languageServerPath`, then `jet` on
`PATH`.

### Hand-rolled parser contracts

The standard-library-only parsers at compiler and package boundaries accept
only the published grammars. They reject unsupported or ambiguous input rather
than guessing at a partial value.

| Boundary | Accepted input | Rejection rules |
| --- | --- | --- |
| LSP/DAP JSON and framing | UTF-8 RFC 8259 null, booleans, finite numbers, strings (including valid `\\u` surrogate pairs), arrays, and objects to depth 64. Object names are unique. LSP `Content-Length` bodies are capped at 1 MiB before allocation; DAP bodies at 16 MiB; framing headers at 8 KiB and 64 fields. JSON-RPC uses `jsonrpc: "2.0"`, a string `method`, object or array `params`, and a string or signed 64-bit `id`. DAP requests use `type: "request"`, a positive `u32` `seq`, a nonempty `command`, and optional object `arguments`; breakpoint lines are positive `u32` integers. LSP positions are nonnegative `u32` integers; `jet.impact` depth is limited to 1–64. | Oversized messages or headers, duplicate `Content-Length` headers, non-UTF-8 frames, duplicate JSON names, raw string control characters, malformed or overflowing numbers, lone surrogates, deeper nesting, non-object requests, fractional IDs/positions/sequences/lines, and scalar parameters. JSON-RPC syntax errors return `-32700`; invalid envelopes return `-32600` with a null id. Malformed DAP envelopes are not dispatched, and unknown string commands receive an unsuccessful response. |
| Project configuration | `package.jet` supplies package identity, `workspace.jet` supplies workspace membership, and `env.jet` supplies named source aliases and environment facts. Each uses Jet grammar and resolves from the nearest applicable project root. | `jetpack.toml` is not a configuration file; Jet reads no such file. |
| SemVer and dependency ranges | SemVer 2.0.0 versions and the documented comparator, caret, tilde, `x`, hyphen, whitespace-AND, and `||`-OR forms. A leading `v` is accepted for tag compatibility; an empty requirement means `*`. | Numeric overflow and leading zeroes, empty identifiers, invalid characters, wildcard-before-number forms, empty `||` alternatives, and ranges whose exclusive upper bound overflows `u64`. Pre-release numeric identifiers remain spec-unbounded and compare without integer conversion. |
| C bind prototypes | Top-level `return_type name(parameters);` declarations for the documented scalar, `char*`, and `void` subset. Empty lists and `(void)` are accepted; scalar parameters may be unnamed. Unsupported but structurally valid types are reported as skipped. | Bodies, pointers, variadics, unbalanced lists, empty comma fields, trailing declarators, non-ASCII identifiers, and declarations without a return type. No guessed binding is emitted. |
| Registry and advisory feeds | Each registry line is one UTF-8 JSON object with nonempty string `name`, `version`, `tier`, and `gate_status`, optional string `content_hash`, `fingerprint`, `public_key`, `signature`, and `publisher` (the verified trusted publisher, `issuer=..;repository=..;workflow=..;commit=..`), and optional boolean `yanked`; `tier` is `core` or `community`, and `gate_status` records the six named gate states and the doc-example coverage (`example_coverage=<covered>/<public>`), each key exactly once. The offline advisory file starts with `jet-advisory-feed-v1`, then a signed `feed|sequence|issued-unix|expires-unix|maturity-seconds|key-id|public-key|signature` header, exact `release|package#version|first-seen-unix|source-class` records, `advisory|id|package|affected|fixed-or-empty|title|severity` records, and exact `exception|package#version|reason|reviewer|expires-unix` records. Package source policy may add exact, expiring `PolicyException` records under `policy.exceptions`, with `id`, `scope`, `reason`, and `expires`. `key-id` is `sha256-` plus the hash of the decoded public-key bytes. `.jet/advisory-trust` pins the publisher key, minimum sequence, accepted digest, and revoked keys. The default third-party maturity window is 24 hours; first-party and workspace releases default to zero. See [registry tiers](../registry-tiers.md). | Malformed or duplicate or nested-fake JSON fields, unknown registry keys, wrong field types, partial registry records, invalid tier or gate status, unsigned, untrusted, stale, expired, rolled-back, or forked advisory feeds, compromised keys, missing remote release records, invalid exact targets, advisory field-count errors, empty required fields, invalid affected or fixed versions, malformed or expired source exceptions, or `|` inside fields. Reads fail closed with **E2607**, **E2609**, **E2610**, or **E2611** rather than skipping security metadata. |
| Registry API snapshots | `apis/<name>/<version>.api`, written once beside each published artifact: `api_version = 4`, `package = <name>`, `published_version = <version>`, then one sema-produced public API row per line, each starting with its kind (`cap`, `const`, `distinct`, `enum`, `field`, `fn`, `impl`, `require`, `struct`, `trait`, `type`, `unit`, `variant`) and its dotted name. A `cap` row is a written `#FX(…)` cap of a public type, trait or module (`cap Receipt #FX(IO, !FS)`); a file's head cap names its module, the entry file's the package. | A missing snapshot for an earlier published version, another `api_version`, a package or version that differs from the path, and a row with no kind are malformed (**E2607**); the publish stops before it mutates the registry. |
