# Jet metaprogramming

This page is for Jet programmers who need compile-time values, typed facts, or
build-time generation. It separates source forms exercised by the feature
examples from metadata and diagnostic contracts defined by the compiler.
The executable surface is registered in the
[syntax registry](../../../Compiler/JetFoundation/Data/Syntax/).
The runnable examples are the best guide to accepted source forms:
[`Examples/Metaprogramming/Comptime`](../../../Examples/Metaprogramming/Comptime) and
[`Examples/Metaprogramming/Reflection`](../../../Examples/Metaprogramming/Reflection).

## The authority model

Jet uses one language at every stage. A compile-time expression is still typed
Jet code, and a generated item must pass the ordinary checker before it can
become part of a program. The boundary is visible in source:

- `#run { ... }` is the explicit shared-preparation block (D-PREP-SURFACE2=A).
  Its body runs while building and emits no runtime code. In the binding form
  `name: #run { ... }`, the final expression supplies the prepared value.
  That value retains its checked initializer type: numeric widths, empty-list
  element types, optional elements, and function return types are not inferred
  again from the evaluator's erased value representation.
- `NAME: #run expression` forces a binding to evaluate during compilation (a
  plain `NAME: value` also folds while building when it can).
- Compiler facts use `x.reflect().fact` (such as `T.reflect().fields`) and the
  roots `#build`, `#package`, `#phase`, `#program`, `#here`, and `#caller`. They
  do not replace preparation or compile-time bindings.
- `#if` selects a compile-time branch.
- `#loop` repeats a typed body over a compile-time collection.
- Derive (`impl Trait.Derive`) and marker templates use ordinary items and
  statements rather than a string macro language.

The feature examples exercise these forms directly. For example, the block in
[`PrepBlock.jet`](../../../Examples/Metaprogramming/Comptime/PrepBlock.jet)
checks `cells` while compiling and then uses the resulting value in an
ordinary runtime expression:

```jet
WIDTH: #run 12
HEIGHT: #run 5

area: fn(width: Int, height: Int) -> Int { width * height }

run: fn() {
    cells: #run area(WIDTH, HEIGHT)
    #run {
        if cells > 100 { panic("the grid is too large") }
    }
    print("cells: {cells}")
}
```

A compile-time name remains an ordinary value at its use site. It does not
introduce a second type-position syntax or a runtime reflection object.

## Compile-time evaluation

Pure expressions are evaluated without a host authority grant. The examples
cover literal and arithmetic constants, Core math, parsing, and collection
construction. [`comptime_table.jet`](../../../Examples/Metaprogramming/Comptime/ComptimeTable.jet)
computes a list once and prints the baked value from `run: fn()`.

A module value may hold named functions as values, such as
`OPS: [Op]{Op{name: "double", f: double}}` with `f: fn(Int) -> Int`. A
`#run` that calls through it while building calls the same functions the
program calls at run time
([`comptime_record_of_function_values`](../../../Tests/Cases/ComptimeCorePureParity/comptime_record_of_function_values.case)).
The program makes each function value where it reads the module value, so
such a value is never placed in static data.

Compile-time code runs as native O0 code over the program's own runtime, so
what a run does works the same while building: Shared cells, tasks and
`#Task`, a select over channels, runtime kernels such as Core math and
SHA-256, and allocation in a fixed backing
([`native_o0_shared_tasks_select`](../../../Tests/Cases/Comptime/native_o0_shared_tasks_select.case)).
A foreign (`#FFI`) function is not linked into compile-time code, so a call
of one while building stops the build (E3010). The closures Core keeps for
later run the same way: scope guards, transaction commit and rollback hooks,
reactive derived values and effects, and UI click handlers and render
bodies. The typed-text heads (`HTML`, `Sh`, `URL`, `Path`, `DateTime`,
`SQL`) escape their holes while building as they do at run time
([`native_o0_closure_kinds`](../../../Tests/Cases/Comptime/native_o0_closure_kinds.case)).

A compile-time value must be data: the build keeps it and hands it to later
compile-time code and to the program. A runtime handle such as a
[reader](../vocabulary.md#reader) or a [stream](../vocabulary.md#stream) lives
only in the run that made it, so a `#run` value whose type holds one is E1018
at its name
([`comptime_dependency_handle_value.jet`](../../../Tests/UI/comptime_dependency_handle_value.jet)).
Work that needs the handle uses it inside one `#run`, such as a function it
calls, and keeps the data that work returns
([`sequential_comptime_reads_advance_one_reader`](../../../Tests/Cases/ComptimeDiff/sequential_comptime_reads_advance_one_reader.case)).

A `#run fn` runs while building, and never with the program. A literal
hook (`#run from_literal`) is computed while building for each literal that
takes it, and its value replaces the literal. A hook that panics stops the
build (E3010), and a hook that reaches an effect such as printing is refused
(E3410)
([`comptime_no_silent_fallback_literal_hook`](../../../Tests/Cases/ComptimeNoSilentFallback/comptime_no_silent_fallback_literal_hook.case)).
Only code that runs while building calls a `#run fn`: a `#run` value, a
`#run { … }` block, another `#run fn` body, `build: fn` and a module value.
A call from run-time code is E1019 at the call. The fix computes the value
with `value: #run T.f(…)`
([`comptime_no_silent_fallback_run_fn_call.jet`](../../../Tests/UI/comptime_no_silent_fallback_run_fn_call.jet),
[`comptime_no_silent_fallback_run_fn_call`](../../../Tests/Cases/ComptimeNoSilentFallback/comptime_no_silent_fallback_run_fn_call.case)).

Every command that compiles computes the `#run` values: `jet check`,
`jet test`, `jet run` at each profile and `jet build`, and a failure stops
each of them (E3010). A built program never runs them again: it keeps the
values its build took, so an input edited after the build changes nothing
it prints until the next build. `build: fn` runs only for a command that
makes an artifact (`jet run`, `jet test`, `jet build`); `jet check` runs it
only to load the modules it adds. Only a pure function keeps results
(`#Memo` on one that prints or reads/writes changeable module state is E0938),
so a cache hit never drops a print, reorders an effect, or returns a stale
answer after module state changes
([`meta_ladder_levels_run_build_artifacts_and_cache_hits`](../../../Tests/Cases/BuildEntry/meta_ladder_levels_run_build_artifacts_and_cache_hits.case)).

`jet debug --build` runs that build under the debugger: a breakpoint in a
prep value or block, a `#run fn`, a marker body or `build: fn` pauses the
build there and shows the call's locals, its call stack and the steps it
spent of its limit. The debugger only reads the code it pauses, so the
values, the step counts and the output are the ones `jet build` gives
([Debugging the build](../observability.md#debugging-the-build),
[`debug_build_stops_in_every_build_time_place`](../../../Tests/Cases/Debug/debug_build_stops_in_every_build_time_place.case)).

A local whose value only calls pure code is computed while compiling when
it can be, and the program reads the computed value; this automatic
evaluation never changes what the program prints. `#Runtime(mode)` on a
function, a method or a block sets how much of its code may run while
building:

- `#Runtime(.NoEager)` turns automatic evaluation off, so its locals are
  computed when the program runs. An explicit `#run` still runs while
  building.
- `#Runtime(.Only)` keeps the code to the running program. Automatic
  evaluation is off, and compile-time code may not run it: a `#run`, a
  `#run { … }` block or a computed `#if` inside it, a call of a function it
  marks from compile-time code, and a `#Runtime(.Only)` block that
  compile-time code reaches are each E1022. A local elsewhere that calls a
  marked function is computed when the program runs.

A `.NoEager` block inside `.Only` code stays `.Only`. Neither mode is an
optimizer setting: the optimizer still inlines and folds the lowered code
at `-O1` and above
([`comptime_policy_no_eager_keeps_explicit_run`](../../../Tests/Cases/ComptimeDiff/comptime_policy_no_eager_keeps_explicit_run.case),
[`comptime_policy_only_refuses_compile_time_code`](../../../Tests/Cases/ComptimeDiff/comptime_policy_only_refuses_compile_time_code.case),
[`comptime_policy_keeps_optimizer_folding`](../../../Tests/Cases/ComptimeDiff/comptime_policy_keeps_optimizer_folding.case)).

An immutable `name: value` local, in a function body or any block in it,
falls back to run time quietly, with no report, when it can't be
computed while building: it reads a run-time input such as a parameter, it
calls code that reaches the outside world, it holds a value no build can
keep (a function, a shared cell, a task or a channel endpoint, so
`worker: #Task f()` starts `f` when the program runs), computing it stops or
runs out of the evaluator's steps, or `#Runtime` keeps it to run time. Hover
on the local and `jet inspect semindex` give the reason it fell back, or the
value it holds when it was computed
([`comptime_fallback_reason_shows_in_inspect`](../../../Tests/Cases/Semindex/comptime_fallback_reason_shows_in_inspect.case),
[`comptime_fallback_reason_shows_in_hover`](../../../Tests/Cases/LSP/comptime_fallback_reason_shows_in_hover.case),
[`comptime_fallback_reason_names_the_runtime_mark`](../../../Tests/Cases/Semindex/comptime_fallback_reason_names_the_runtime_mark.case)).

A compile-time value that can't be computed is reported once, at the value
that owns the problem, and the values and code that read it report nothing
more. Each case has a UI snapshot:

| Problem | Code | Reported at | Snapshot |
| --- | --- | --- | --- |
| a value reads itself | E0338 | its expression | [`comptime_dependency_self_cycle.jet`](../../../Tests/UI/comptime_dependency_self_cycle.jet) |
| values read each other, also through a function | E0338, naming each value around the cycle | the value the cycle closes on | [`comptime_dependency_cycle_through_function.jet`](../../../Tests/UI/comptime_dependency_cycle_through_function.jet) |
| a value calls something that doesn't exist | E0102 | the call | [`comptime_dependency_missing.jet`](../../../Tests/UI/comptime_dependency_missing.jet) |
| a value reaches an effect such as printing | E3410 | the call | [`comptime_dependency_impure.jet`](../../../Tests/UI/comptime_dependency_impure.jet) |
| a value reads a module value the build can't compute | E0643 | the module value | [`comptime_dependency_runtime_value.jet`](../../../Tests/UI/comptime_dependency_runtime_value.jet) |
| a value it reads panics | E3010 | the call that panicked | [`comptime_dependency_panics.jet`](../../../Tests/UI/comptime_dependency_panics.jet) |
| a value holds a runtime handle | E1018 | its name | [`comptime_dependency_handle_value.jet`](../../../Tests/UI/comptime_dependency_handle_value.jet) |
| a value holds a function that running code made, such as a closure | E1020 | the call that made it | [`comptime_dependency_closure_value.jet`](../../../Tests/UI/comptime_dependency_closure_value.jet) |
| code reads the value as another type | E0112 | the code that reads it | [`comptime_dependency_consumer_type.jet`](../../../Tests/UI/comptime_dependency_consumer_type.jet) |

Compile-time work runs under a step limit, so a runaway loop can't stall
the build. Each compile-time call may take 10000000 steps; one that runs past
its limit stops the build with E0952, which names the limit
([`comptime_step_limit_default_stops_a_spin.jet`](../../../Tests/UI/comptime_step_limit_default_stops_a_spin.jet)).
`#StepLimit(n)` on a constant or module binding computed while building gives
the work of its value n steps instead, more or fewer
([`comptime_step_limit_lowered_stops_a_spin.jet`](../../../Tests/UI/comptime_step_limit_lowered_stops_a_spin.jet),
[`comptime_step_limit_raised_binding_builds.jet`](../../../Tests/UI/comptime_step_limit_raised_binding_builds.jet)).
It is a budget, not an effect, so raising it needs no grant; the limit is
part of the binding's source, so a changed limit computes the value again. A
limit that is not a whole number above 0 is E0930
([`comptime_step_limit_zero_is_refused.jet`](../../../Tests/UI/comptime_step_limit_zero_is_refused.jet)).
A step is one iteration of a loop or one entry into a recursive function's
body; a built-in operation, such as `count` on a `String`, spends no step of
its own. Steps are counted, never timed, so a limit gives the same result on
every machine and under any load.

Compile-time work runs in a process of its own, which ends with the `jet`
that started it however that `jet` ends, a kill included
([`comptime_child_dies_with_its_parent.case`](../../../Tests/Cases/RuntimeStops/comptime_child_dies_with_its_parent.case)).
When something outside jet ends that process with SIGHUP, SIGINT, SIGKILL
or SIGTERM (another process, or the system when memory runs out), the build
stops with E3007 at the call whose work it ran, and the command ends with
128 plus the signal, as a shell reports a process that signal ended
([`comptime_ended_by_an_outside_signal.jet`](../../../Tests/UI/comptime_ended_by_an_outside_signal.jet)).

`#if` performs compile-time selection. The selected arm is type-checked and
emitted; the other arm is name-resolved so misspelled names are still found.
Nested `#if` forms use the same rule. See
[`comptime_if.jet`](../../../Examples/Metaprogramming/Comptime/ComptimeIf.jet).

`#loop` is the one typed compile-time repetition mechanism used by derive
and marker bodies. [`derive_loop.jet`](../../../Examples/Metaprogramming/Comptime/PrepLoop.jet)
uses it to create methods from `T.reflect().fields`, to emit an `impl` for each type,
and to create measured test declarations from `CASES`.
A root `#loop` may run over a module value the build computes, such as
`#loop asset in ASSETS` over `ASSETS: #run { … embed_bytes(…) … }`: the
loop waits until that value is computed and then expands over it, so its
items are the same on every tier
([`comptime_root_loop_waits_on_run_value`](../../../Tests/Cases/ComptimeInputs/comptime_root_loop_waits_on_run_value.case)).
A loop whose value cannot be computed is E0956.

A `#Requires` condition written `#run { condition }` is decided for each call
while building, by the same evaluator, after the call's arguments are
substituted for the parameters. A call it holds for carries no run-time
check; a false answer, or a condition that reads an argument known only at
run time, is E0180 at the call. A `#Ensures` condition written the same way is
decided the same way, with `result` holding the call's own value, which
the evaluator computes while building from the same arguments; the body
checks it for no call. Only a call by name is computed again, so a method
or function-value call of such a function is E0180, and so is one whose
result can fail. `#run` in any other marker argument is E0391 for now.
[`RequiredPreDecidedWhileBuilding.jet`](../../../Tests/Run/Contracts/RequiredPreDecidedWhileBuilding.jet)
prints 10 for `sum(4, [1, 2, 3, 4])` under
`#Requires(#run { lanes == 4 || lanes == 8 }, "need 4 or 8")`, and
[`contract_required_pre_false.jet`](../../../Tests/UI/contract_required_pre_false.jet)
is `sum(3, …)` refused while building.
[`RequiredPostDecidedWhileBuilding.jet`](../../../Tests/Run/Contracts/RequiredPostDecidedWhileBuilding.jet)
prints 12 for `padded(4, 10)` under
`#Ensures(#run { result % lanes == 0 }, "a whole number of lanes")`, and
[`contract_required_post_false.jet`](../../../Tests/UI/contract_required_post_false.jet)
is `width(1)` refused while building. The refusal is a `check` rule
(D-CORE-CHECK1=A): the `Requires` and `Ensures` rules of the compiler's Prelude
rule module ([`Rules.jet`](../../../Compiler/Prelude/Rules.jet)) hear each
call one of whose clauses of that marker failed, once per marker, and reject
it with E0180. A compile whose program declares no `#run` clause does not
load that module
([`contract_rules_hear_failed_run_clauses.case`](../../../Tests/Cases/MarkerDeclarations/contract_rules_hear_failed_run_clauses.case)).

Inside a template a paste `#{name}` splices a template binding
(D-META-HASH1=A). `#{method}: fn(self)` and `impl #{type_name}` name a
declaration from the binding's text, `self.#{field}` reads the member a loop
value names, `.#{left}` matches the variant it names, and a bare `#{count}`
or a string hole `{count}` reads the binding's build-time value. A compiler
fact reads through the subject, `field.reflect().name`, inside a template as
anywhere else. A paste outside a derive or marker template is E0003, and so
is any `$` word in program source (the site values are `#here` and
`#caller`, D-SITE-CALLER1=A).

A paste stands for a whole name and is never glued to letters:
`get_#{field}` is E0003, so `pkg#1.4` and `[Int#4]` keep their meaning
inside a template. Build a compound name as a string first,
`method: "get_{field.name}"`, then paste `#{method}`. A local declared in
added code is private to that code, so it needs no reserved prefix: a
user's function of the same name keeps its meaning. A name the template
wrote resolves where the template was written, so a template in another
module calls that module's helpers (private ones too), and a pasted name
resolves at the marker's site. A template's own local (a binding or a
`#loop` name in `expand`) may not hide a `use` name of its file or a
Prelude name such as `print`: that is E0118, like a hidden inner local
([`template_local_hides_use_or_prelude_name.jet`](../../../Tests/UI/template_local_hides_use_or_prelude_name.jet),
[`TemplateHygiene.jet`](../../../Tests/Run/Comptime/TemplateHygiene.jet),
[`TemplateDefinitionSite`](../../../Tests/Run/Comptime/TemplateDefinitionSite/run.jet)).

## Effect tiers and reproducibility

Compile-time effects are classified by what they can observe:

| Tier | Allowed work | Reproducibility rule |
|---|---|---|
| 0 | Pure Jet values, effect-free Core calls, and task-context reads | No external input is read. A context read (`Context.Read`) sees the build's root context: `context.thread` is 0, `context.deadline` is `None` and every key holds its default. |
| 1 | `embed_file`, `embed_bytes`, `find(glob)`, `#Dir("path")`, and pinned `net.fetch(url, sha256:)` | File inputs and their hashes are recorded in `.jet/lock`, and a fetch's hash is the pin written in the source; equal inputs produce equal values. Each file read is an input of the build identity: editing it rebuilds under `jet build` and reruns under `jet dev`. |
| 2 | Ambient filesystem, environment, process, clock, random, or unpinned network access | The source uses `#Impure("reason")`, and the build invocation grants `impure`. |

The examples show the Tier 1 boundary: [`embed.jet`](../../../Examples/Metaprogramming/Comptime/Embed.jet)
and [`embed_bytes.jet`](../../../Examples/Metaprogramming/Comptime/Embed.jet) bake
text or raw `[U8]` data into the program, while
[`find.jet`](../../../Examples/Metaprogramming/Comptime/Find.jet) returns sorted
relative paths with their input identity. An empty `find` result is still a
typed empty `[String]`; the comptime tier-parity case
[`find_empty.jet`](../../../Tests/Cases/ComptimeCLIParity/Fixtures/TierParityExamplesRunThroughAOTJITAndO0/comptime_find_empty/find_empty.jet) proves it.

[`AssetDirs.jet`](../../../Examples/Metaprogramming/Comptime/AssetDirs.jet)
reads a folder as a value: `assets: #Dir("Assets")` is a named tuple with a
field for each file, an `Asset` (`assets.hero.path`, `assets.hero.read()`), and
each subfolder (`assets.levels.boss_fight`). The build ships the files with the
program, which finds them whatever folder it is started in
([`a_program_finds_its_files_from_any_folder.case`](../../../Tests/Cases/AssetDirs/a_program_finds_its_files_from_any_folder.case)).
The compiler reads the folder
while it loads the file, so the folder is a written string, and checks the
value as any tuple literal: a field the folder doesn't hold is E0302, so a
missing asset fails to compile
([`dir_missing_file_is_unknown_field.jet`](../../../Tests/UI/AssetDirs/dir_missing_file_is_unknown_field.jet)).
A field is the entry's name without its extension, its words in lower case
joined by `_`. An entry whose name starts with no letter, or whose extension
holds more than letters and digits, makes no field and does not ship; a keyword
or a field two entries share is E0458
([`dir_field_collision.jet`](../../../Tests/UI/AssetDirs/dir_field_collision.jet)),
a link is E0958
([`a_link_in_a_folder_is_refused.case`](../../../Tests/Cases/AssetDirs/a_link_in_a_folder_is_refused.case))
and a missing folder is E0955. The folder's sorted membership is recorded as
the glob `path/**`, so adding, removing or renaming a file rebuilds the
value and makes `jet dev` rebuild
([`dev_rebuilds_when_a_dir_folder_changes.case`](../../../Tests/Cases/AssetDirs/dev_rebuilds_when_a_dir_folder_changes.case)).
`#run embed_bytes(#Dir("Assets").hero)` bakes a file's bytes into the program
instead; the call names the folder itself, since a local value such as `assets`
isn't there yet while the program builds.

These Tier 1 inputs are ordinary effect-governed calls: `embed_file`,
`embed_bytes` and `find` read `FS.Read.Include` (a child of `FS.Read`, so
`deny: [FS]` and `deny: [FS.Read]` still refuse them, while a grant of
`FS.Read.Include` admits confined includes without opening ambient `FS.Read`),
and `net.fetch` reaches `Net`. A function that makes one carries that effect in
its row, so a plain helper may call one, `jet explain effects` lists it, and a
row that leaves it out or denies it (`-[IO]>`, `-[!Net]>`) refuses the call
([`build_io_net_denied.jet`](../../../Tests/UI/build_io_net_denied.jet),
[`comptime_input_fs_read_denied.jet`](../../../Tests/UI/comptime_input_fs_read_denied.jet)).
The compiler answers these calls only while it compiles, so code the running
program reaches can't make one, directly or through a helper: a call that
`run`, a test, or any function they call reaches is E0956 at check time
([`comptime_input_reached_at_run_time.jet`](../../../Tests/UI/comptime_input_reached_at_run_time.jet)).
A helper that only comptime code and `build: fn` call is prep code, and the
program reads its result through a prepared constant
(`GREETING: #run greeting()`).

`core.net.fetch(url, sha256:)` is the only Tier 1 network operation. It runs
only while compiling; code the running program reaches can't call it (E0956).
The URL is a String, written or computed by comptime code, and the `sha256:`
pin is a String literal; any other shape is E3414. The compiler fetches
`file://` (inside the source directory), `http://` and `https://` URLs from
public destinations only, and content that misses the pin is E3413. Because
the pin in the source fixes the value, the fetch is not recorded in
`.jet/lock`. Other `core.net` methods are unavailable at compile time (E3412).

`build: fn` reads its inputs through the same calls. `Build` has no `find`,
`embed` or `fetch` method of its own, and naming one is E0102. Each file and
glob a build reads lands in `.jet/lock` beside the generated inputs, a file as
its path and SHA-256, and `jet build --locked` refuses a build whose reads
drift. A build's `net.fetch` has no lock row, for the same reason as above.
The [`sprite_atlas.jet`](../../../Tests/Run/Preparation/Comptime/sprite_atlas.jet)
golden packs the files that `find` lists through a plain helper that calls
`embed_file` and `embed_bytes`, and the running program reads only the baked
atlas.

A Tier 2 operation does not become acceptable merely because it appears in a
compile-time expression. A compile-time ambient read needs both the source
gate and the expert effect `Meta.Host`, which the package's `package.jet`
names in its `authority: { allow: [Meta.Host] }` row:

```jet
package: {
    name: "impure_comptime"
    authority: { allow: [FS.Read, IO, Meta.Host] }
}

use fs: core.files

run: fn() {
    #Impure("read an explicitly approved ambient input") {
        config: #run { fs.read("config.txt") !! "default" }
        print(config.trim())
    }
}
```

A runtime-only statement inside `#Impure` is an ordinary runtime block; it does
not exercise a Tier 2 compile-time effect and does not by itself require
`Meta.Host`. The compile-time `fs.read` above requires both the source gate
and `Meta.Host` held by the package whose code makes the call (E3410, E3411).
`Meta.Host` is an expert effect, as `Meta.Code` is: no package holds it by
default or through `allow: [Meta]`, the main package holds it by naming it in
its `authority.allow` row, and it lends it to a dependency with an
`authority.grants` line. A `deny` row of the package, of the main package or
of the organization that covers `Meta` or `Meta.Host` refuses it whatever the
grant says. No command-line flag opens it: `--gate impure=allow` is refused
(E2104) with the line to write instead. With both, the call runs
natively in the compile-time child, as the same call runs in the program: the
child admits the file system calls of the `#Impure` block and of the functions
it calls, and every other host effect stays refused. The read happens once,
while building: the program keeps the text it read and never opens the file
again. The child starts with none of the compiler's environment, so reading or
changing the environment is refused (E3401) rather than answering None, and
launching a process is refused (E3401) before the process starts
([`comptime_diff_host_target_impure_admits_files_only`](../../../Tests/Cases/ComptimeDiff/comptime_diff_host_target_impure_admits_files_only.case);
[`comptime_diff_host_target_a_baked_read_outlives_its_input`](../../../Tests/Cases/ComptimeDiff/comptime_diff_host_target_a_baked_read_outlives_its_input.case)
builds this program). The block's authority is
checked first, so an effect the package or the row denies is E0749 at build
and at run alike. The `#Impure` marker is a
gate, not a blanket host permission. Keep declarations, grants, and resulting
inputs in the package and lock records rather than relying on ambient process
state. The executable policy is defined at the compiler boundary; the
source-facing effect names are registered through
the [syntax registry](../../../Compiler/JetFoundation/Data/Syntax/).

Compile-time code computes for the selected target, not for the compiler's
host: `sys.usize_max()` in a `#run` value is 2^32 - 1 for `board.sensor_v1`
and `web` and 2^64 - 1 for a hosted 64-bit target, and a call the target
can't make, such as `files.write` on a no-OS board, is E3301 at check, before
any compile-time code runs
([`comptime_diff_host_target_values_follow_the_target_layout`](../../../Tests/Cases/ComptimeDiff/comptime_diff_host_target_values_follow_the_target_layout.case),
[`comptime_diff_host_target_an_os_call_is_refused_before_it_runs`](../../../Tests/Cases/ComptimeDiff/comptime_diff_host_target_an_os_call_is_refused_before_it_runs.case)).

## Build entries and typed generation

A package may expose an ordinary `build: fn` that takes `Build`. It inspects
typed build facts, registers typed graph nodes, and hands the driver one plan;
it does not become a second configuration language. `Build` exposes typed
graph operations: `b.add_executable`,
`b.add_library`, `b.add_test`, `b.add_asset_bundle`, `b.add_doc`,
`b.add_install`, `b.add_package`, and `b.add_publish` register targets;
`b.run(name, tool, effects)` registers a step whose effects are `Effect`
cases (`[.Exec, .FS]`); `b.probe(name, kind, value)` registers a probe whose
kind is a `BuildProbeKind` (`.FindProgram`, `.FindFolder`, `.PkgConfig`,
`.Header` or `.CompileCheck`); and `b.generate(name) { ... }` registers an
additive generated module.
A target call may end with `toolchain: t` and
`options: { settings: { key: value } }`, which give that output its own
values for the package's declared settings and, on its own toolchain, that
triple's `#build.target.*` and `#build.cpu.*` facts
([`OutputSettings`](../../../Examples/Metaprogramming/BuildTime/OutputSettings/run.jet)).
`b.plan()` or `b.default(targets)` hands the graph to the driver. The
[programmable builds](packages-and-builds.md#programmable-builds) section of the spec owns
each operation's rules, including the generated-module diagnostics.

The checked example [`Reflect.jet`](../../../Examples/Metaprogramming/Reflection/Reflect.jet)
reads the program's reflection view from a build entry. The view holds the
program's own declarations and its dependencies'. Declarations the compiler
supplies, Core's and the Prelude's error and effect declarations, never
appear in it, even when a reflected record's layout loads their module:

```jet
build: fn(b: Build) {
    loop info in b.program.types() {
        if {
            info.name == "CustomerID" -> {
                if {
                    info.marker(Comparable) != None -> { skip }
                    else -> {
                        b.error(info.span, "REFLECT", "missing marker",
                            "#Comparable was lost",
                            "keep the marker in reflection")
                    }
                }
            }
            else -> { skip }
        }
    }
    app: b.add_executable("distinct_reflect", ["distinct_reflect.jet"], [])
    b.default(app)
}
```

A finding that `b.error` reports at a reflected `SourceSpan` points to the
span's `file` and line, beside the compiler's own diagnostics, which a finding
can't suppress. A code of the compiler's own, `E` or `W` followed only by
digits, is refused as E3530.

`b.program.foreign()` lists a `ForeignInfo` for every checked foreign
declaration: its `name`, the `symbol` it links, its `module`, `language`,
`library` and calling convention (`abi`), its checked `params` and `returns`
types, and its `span`. The evidence is the binding provider's boundary record
(`.jet/bindings/<lang>/<lib>.provenance`), read through the existing FFI
contract and never re-derived: `target`, the loaded `artifact` and the
`coverage` digest bind it to one artifact. Each `ForeignEvidence` row is a
receipt of one obligation (`abi`, `layout`, `ownership`, …). It states the
`checker` that examined it (a header, a symbol table, debug information or an
executable probe), its `basis` and the `assumptions` it rests on. A row is
`verified` only when its basis is `proved`, `enforced` or `contained`. A
`trusted` row is an assumption nothing checked, and an `unknown` row is
opaque, so neither ever reads as verified. A declaration is `verified` only
when it has evidence and every row verifies it. A binding with no boundary
record has no evidence and is never verified. A checker reports a mismatch
with `b.error`, which fails the build before anything runs. A generator feeds
the names it checked to `b.generate`:

```jet
build: fn(b: Build) Err! {
    ^checked: [String]{}
    loop binding in b.program.foreign() {
        if !binding.verified {
            b.error(binding.span, "FFI01", "`{binding.name}` has no verified evidence",
                "a foreign binding is used only when every obligation was checked",
                "regenerate the binding with `jet inspect bind`")
            skip
        }
        checked.push(binding.name)
    }
    b.generate("checked_bindings") {
        checked_bindings: fn() -> [String] { #{checked} }
    }!
}
```

Each action declares its capabilities. Execution proceeds only when package
and workspace policy permits them and the invocation supplies matching grants;
dependency build scripts do not inherit root authority. The execution runtime
rejects a selected action or probe when its grant is absent.

Only the root package's own build entry runs. Importing a package and calling
what it exports never runs that package's `build: fn`. Its entry is still
checked with its package, so an error in it fails every importer (E0626).

The graph and environment contracts that a build entry consumes are defined
in the [Jetpack reference](jetpack-epoch5.md). Build-side inspection is
read-only unless a ratified generation operation is used; a build entry cannot
silently rewrite an existing declaration.

The source registry reserves typed item-template generation. A marker's or a
trait derive's `expand` template and `b.generate(name) { ... }` carry ordinary
Jet item and statement grammar, and none of them accepts a source string or
re-lexes generated text. The old `derive T.Trait { ... }` provider declaration
is not Jet syntax; a trait's provider is its
`impl Trait.Derive { expand: fn(target: Target) { ... } }` block, and any other
provider is a marker.
A `b.generate` or `#code` block is the text of a file of its own, so it starts
with the `use` lines that file needs, and sees no other file's names without
one, the build entry's included:

```jet
b.generate("report") {
    use prices

    total: fn(count: Int) -> Int { prices.UNIT * count }
}!
```

This is the `D-META-CODE1` / `D-META-BODY1` rule in the [syntax decisions](../syntax-decisions.md).

A `#{name}` paste in a `b.generate` body that names a local of the build entry splices
that local's value into the generated items as a Jet literal, so build
reflection can feed generated code:

```jet
build: fn(b: Build) Err! {
    loop function in b.program.functions() {
        if function.name == "wrapped" {
            mod_name: function.module
            b.generate("reflection_values") {
                reflected_module: fn() -> String { #{mod_name} }
            }!
        }
    }
}
```

A spliced local is a `String`, `Int` or `Bool`, or a list of them; any other
type is E3502. The value goes where an expression goes; a generated
declaration's name comes only from a compile-time binding, such as the name
a `#loop` binds. A `#{name}` that names no build local stays a
compile-time name of the items.

## Typed reflection

Jet has two related reflection paths:

1. A compile-time fact read is a `$` member of its subject. Examples include
   `Severity.reflect().range`, `send_report.reflect().effects`, `T.reflect().layout`, and
   `#package.name`. These reads produce typed fact records that can be
   used in a compile-time binding or a derive body.
2. `T.reflect()` returns the aggregate `TypeInfo` record computed while
   compiling. It reads the same in a marker body, a `#run` value,
   `build: fn` and ordinary code; in the running program it is a constant.
   In a generic body it is the record of the type each instance fills `T`
   with, the record `X.reflect()` gives for that type: a program builds one
   for each type its calls fill `T` with, and a generic function no call
   reaches builds none. In a generic body, `Type{T}` is likewise the
   Type of the type each instance fills `T` with, which every type has,
   while `T.reflect()` over a type with no `TypeInfo` record (a `String`) is
   E0302 at the read. Compile-time code in a generic body that reads
   `T.reflect()` or `Type{T}`, a `#if` condition or a `name: #run value`,
   runs once for each of those types, and each instance reads its own
   answer. Such a `#if` checks both arms in the generic body, while each
   instance builds only the arm it takes: a `T.reflect()` read that only the
   other arm makes, written there or reached through a call made there,
   builds no record and reports nothing for that instance. Such a
   `name: #run value` is an ordinary local that holds the instance's answer.
   `reflect.of(value)` returns the runtime reflection floor for a value.

Each struct field's `FieldInfo` carries its `type`, a Type (below), its
`offset` in bytes (`None` where the layout is not computed) and its
`default`: `None` for a field without a written default, else a
`DefaultInfo` whose `source` is the `SourceSpan` of the default expression.
Reading `default` never runs the expression. A template that splices a
field's `default` (or any reflected record no program literal can name,
such as a Type) into generated code splices the record itself, so the
generated code matches it as it would in ordinary code. Every rung reads
the same answers, as
[`FieldFacts`](../../../Examples/Metaprogramming/Reflection/FieldFacts/run.jet)
shows: a marker body, a marker that adds a method to the type it marks, a
comptime constant, ordinary code through `Rock.reflect()` and fn build each
print a field's type, default span and offset. An enum's `fields` lists the
shared fields declared before its cases (empty when it declares none); its
cases are its `cases` (below). A template
compares a field's type by its `name` (`field.type.name == "Float"`) or,
across modules, by its `identity`. A TypeInfo's own `identity` is the Type
of the type it describes, the one a field of that type reads as its `type`,
so `field.type.identity == Ore.reflect().identity.identity` holds for a field
of type `Ore`.

A field's or case's `key(format)` is the key its `#Rename` gives it under a
codec format's label, or `None` when no label names that format:
`#Rename(name: "x_pos", msgpack: "px")` reads `Val("px")` for
`key("msgpack")` and `None` for `key("cbor")`. A format label is the `name` of
a `core.encoding.Format` impl, Core's or a package's, so a package that adds a
codec reads its own keys through `key`
([`MsgpackRename`](../../../Examples/Modules/Packages/MsgpackRename/run.jet)).

An enum's `cases` is a `[CaseInfo]`, one per leaf case in declaration order;
every other type's is empty. A case inside a group is one leaf: in
`P: enum { Quit, Action { Text(String) } }` the case `Action.Text` has the
`name` `Text` and the `path` `main.P.Action.Text`, the enum's canonical path
(`main.geo.P` for an enum in the inline module `geo`) and the group path.
Each `CaseInfo` also carries its `wire_name`, the name
serialization writes (the case's own `#Rename` text, else its name in the
enum's `#Rename(.Case)` casing); its `payload`, a `CasePayload`: `.Unit`,
`.Single(Type)` for one positional value, or `.Named([FieldInfo])` for
named fields in declaration order; its `index` among the enum's leaf cases;
its `discriminant`, the number the case writes (`Write = 4` reads `Val(4)`,
a case that writes none reads `None`); its `markers`; the `span` of its
name; and its `location` and `documentation`, as every declaration record
has (below). Reading a case builds no payload value
([`EnumCases`](../../../Examples/Metaprogramming/Reflection/EnumCases.jet)).
A derive or a marker template reads an enum's cases from `cases`: `#loop
case in target.reflect().cases` binds each `CaseInfo`, `.#{case}` matches the
case it names (a grouped one as `Fire.Burn`), and `case.reflect().fields`
lists its payload fields, a lone unnamed payload as the field `value`. A
marker on a case expands with that case's `CaseInfo` as its `target`.

A case has no visibility of its own; its enum's applies. Because an enum's
`TypeInfo` holds its whole case catalog, `T.reflect()` on an enum checks every
declaration detail its cases reach (each payload type, the fields of each
struct and the cases of each enum it names, through type arguments and
containers) from the module that asks. A detail that module can't read
refuses the whole query with E0605; no catalog is filtered. A generic enum
named without one type per parameter (`Slot.reflect()` for `Slot: enum<T>`)
is refused with E0904, since its payloads have no one type; `Slot<Int>.reflect()`
lists them at `Int`.

A `FunctionInfo` and a `MethodInfo` share one typed contract: `signature` is
a `CallableSignature`. Its `params` is a `[ParamInfo]` in declaration order,
the receiver included; its `return_type` is the success type the callable
returns, a `Type?` that is `None` when it returns no value; its `effects` is an `EffectInfo`;
its `calling_convention` is a `CallingConvention` (`Jet`, `Kernel` for a
`#Kernel` function, or `Foreign` for one whose body is inline foreign code); and
its `generic_bindings` is a `[GenericBindingInfo]`, empty on a declaration,
which binds no generic parameter, and on a specialization pairs each type
parameter with its argument. No record carries the signature as text.

A generic function's specialization reflects with the type arguments listed
as `types:`: `pick.reflect(types: [String])` is the `FunctionInfo` of `pick`
with `T` bound to `String`. Its parameter and return types read `String`
where the declaration writes `T`, its `identity` names the arguments (so
`pick.reflect(types: [Int])` has another), and its signature's
`generic_bindings` is `[T = String]`. Each element is a type written where a
value goes: a type name (`Int`, `Shelf`), a generic type (`Shelf<Int>`), or a
one-element list for a list type (`[Int]`). A list with a count other than the
function's type parameter count is E0119, as is an element that names no
type. A method of a specialized type (`Shelf<Int>.reflect().methods`) binds
its owner's parameters the same way.

Each `ParamInfo` carries the parameter's `name`; the `label` a call writes
(its public label, else its name); its `zone` (`ParamZone`: `PositionalOnly`,
`Either` or `LabelOnly`); its `type`, a Type; its `access` (`ParamAccess`: `Read`,
`Write` for a `^` parameter, or `Move` for a `^^` one); its `default`, a
`DefaultInfo?` read the same way as a field's and never run; and whether it is
`variadic`. A catalog reads a callable's parameters without parsing a
signature string (`Examples/Metaprogramming/Reflection/CallableCatalog/`).

The signature's `effects` is an `EffectInfo`, and the `effects` fact read
(`send.reflect().effects`) is that same record: it reads
`signature.effects`. `declared` is the row the signature writes, a
`[String]?` that is `None` when it writes none and the row is inferred.
`inferred` is the row the checker solved from the body: it is known after the
check, so `b.program.functions()` reads it, while a read folded inside the
check (`send.reflect().effects`, a marker body, a template) reads `None`.
`values` is the row known where it is read: the solved row once there is one,
else the written row.

A signature read depends on the callee's checked signature, never on a copy
kept from an earlier compile. When the callee's signature changes, the next
check of the code that reads it sees the new parameters, return type and
effect row. A constant folded from that read also changes, even when the
reading file itself is unchanged
(`Tests/Cases/Reflect/a_signature_read_follows_its_callee_when_the_callee_changes.case`).

A name bound once to a lambda reflects as a `ClosureInfo`: `keep.reflect()`
reads its `name`, its `signature` (a `CallableSignature` whose parameters are
positional and whose `effects` declares no row), the `span` and `location` of
the name, and its `captures`, a `[CaptureInfo]` in the order the captured
bindings are declared. Each `CaptureInfo` carries the binding's `name`, its
`type` (a Type), the `span` where it is declared, and its `mode`, the `CaptureMode` the
checker chose: `Read` in place, `Write` to the owner's binding, `Copy` into an
escaping closure, `Materialize` for an owned copy of a view, or `Move` when the
closure takes the value. Reading it is not a use of the closure value, so it
never makes the closure escape. A changeable name, which can be rebound to another
value, does not reflect as a closure.

Every declaration record names where its declaration is written: the
`location` of a `TypeInfo`, a `FieldInfo`, a `CaseInfo`, a `MethodInfo` and
a `FunctionInfo` is a `SourceLocation?` whose `file`, `line`
and `column` place the declaration's name, and whose `module` is the module
that declares it; `function` is empty. A function reflects as a type does:
`helper.reflect()` is its `FunctionInfo`. A generic type named with its
arguments reads its definition's location. A declaration the compiler
synthesized, such as a builtin number or a generated module's item, reads
`None`.

```jet
Point: struct { x: Int }

helper: fn() -> Int { 1 }

run: fn() {
    point_site: Point.reflect().location ?? panic("no declaration")
    helper_site: helper.reflect().location ?? panic("no declaration")
    print("Point {point_site.line}")   // Point 1
    print("helper {helper_site.line}") // helper 3
}
```

A `SourceSpan` names a stretch of source text: its `file` is the source file
of the module whose text holds it, the same path its `SourceLocation` names,
and `start` and `end` are byte offsets into that module's text. Every span a
declaration record, a `CommentInfo` or the semantic index carries names its
file. A span of a text that is no module's
file reads `file` as `""`: a token or node of a text given to `compiler.lex`
or `compiler.parse` as a value, and the call site of a failed compiler query.
A span a build session hands back keeps the `file` it was given.

Each declaration record also lists its `documentation`: the `///` lines
written directly above the declaration, in order, read up past its markers,
its `pub` or `priv` and any other comment, until a blank line or other code.
A `ModuleInfo` lists every comment written in its file as `comments`. Both
hold `CommentInfo` records: the comment's `text` without its `//`, `///` or
`/* */` and one space after the opening, its `span`, and its `kind`
(`CommentKind.Line`, `.Block` or `.Documentation`). The lexer finds the
comments, so a `//` inside a string or a marker's argument stays text: a
marker's arguments are read only through `marker(M)`.

```jet
/// A customer's order.
// Checked at checkout.
#Codable
Order: struct { id: Int }

run: fn() {
    docs: Order.reflect().documentation
    print(docs.len())     // 1
    print(docs[0].text)   // A customer's order.
}
```

A `TypeInfo` lists what the type implements, and its `identity` what it binds
and what kind of type it is:

- `traits` has one `TraitInfo` per trait the type implements, with its `name`,
  its `associated_types` (`AssociatedTypeInfo` `name` and `type`, a Type) and the
  `methods` the implementation gives. Ask whether a type implements a trait by
  looking for its name in `traits`; there is no string `implements` query.
- `constants` has one `ConstantInfo` per associated constant of those traits:
  its `name`, the `trait_name` that declares it, its declared `type` (a Type), and its
  `value` as `print` shows it (`None` when the value is not known at
  compile time, which is reported where the implementation gives it). A
  constant the implementation leaves out reads the trait's default.
- `identity.generic_bindings` pairs each type parameter with the type written
  for it (a `GenericBindingInfo` `name` and `type`, a Type)
  when the type is named with its arguments: `Pair<Int, String>.reflect()`
  binds `A` to `Int` and `B` to `String`. Naming the generic type alone, or
  reflecting its declaration in a marker body, gives an empty list. A type
  named with its arguments reflects that specialization, not the declaration:
  its `identity` names the arguments (`Pair<Int, String>` and
  `Pair<String, Int>` differ), and its fields, variant payloads and method
  signatures read each argument where the declaration writes its parameter
  (a field `first: A` reads `Int`).
- `identity.kind` is a number type's `.Number(signed, float)`: whether it is
  signed and whether it is a float, with its width as the `bits` binding. A
  builtin number reflects too: `I32.reflect().identity.kind` is
  `.Number(signed: true, float: false)` and binds `bits` to 32, `U8`'s is
  unsigned with 8 bits and `F32`'s is a 32-bit float. Its `identity` is the
  number type's `Type`, so `F64` and `Float` reflect one identity. A
  `distinct` type's kind is `.Distinct`, and it binds its base type as
  `base`.

[`TypeFacts`](../../../Examples/Metaprogramming/Reflection/TypeFacts/run.jet)
reads all three: a marker body, a comptime constant and fn build list the
same constants and values, `Pair<Int, String>` binds `A` and `B` at each
rung, and the builtin numbers and a `distinct` one's base report their form.

A type name is also a value of the compiler's `Type` wherever a `Type` is
expected: `counts[Position] = 2` keys a map by type, `if t == { Position -> … }`
switches on one, `Type{Rock}` names one explicitly and `type_of(p)` is the
static type of a name or field path. A builtin type's name is one too:
`counts[Int] = 1` works as `counts[Position] = 2` does. Two values are equal
exactly when they name one type, by its definition, module and generic
arguments, so `Box<Int>` and `Box<String>` are different keys.
[`TypeValues`](../../../Examples/Metaprogramming/Reflection/TypeValues.jet)
uses each form.

A `Type`'s members (`identity`, `name`, `signature`, `generic_bindings`,
`kind`, `field_names`) are compile-time facts: a marker body, a `#run`
constant, a DSL's `accepts` and fn build read them. The running program holds
a `Type` as one opaque word that compares, hashes, keys a map and displays
its path; a member read the running program reaches from `run`, `main` or an
exported function is **E0956**, so ordinary
code that needs a fact reads it in a `#run` constant, and a field's type
compares with `==` (`Pair<Int, String>.reflect().fields[0].type == Int`). No
word is promised to be the same in another process or build.

[`reflect.jet`](../../../Examples/Metaprogramming/Reflection/Reflect.jet) combines typed
fact reads with `T.reflect()`. [`reflect-value.jet`](../../../Examples/Metaprogramming/Reflection/ReflectValue.jet)
shows the runtime floor:

```jet
use reflect: core.reflect

Point: struct {
    x: Int(0..10),
    y: Int,
    level: Int(0..10),
}

run: fn() {
    point: Point{x: 3, y: 4, level: 2}
    value: reflect.of(point)
    print(value.type_name())
    print(value.path())
    print(value.display())
    loop field in value.fields() {
        print("{field.name()}:{field.value().type_name()}") }
}
```

`reflect.of(value)` is legal where value interpolation is legal. Its
`type_name`, `path`, and `display` operations are always available;
`type_name` is the type's leaf name and `path` its canonical path, the same
text as `T.reflect().name` and `T.reflect().path`. The path is the one the
name ledger gives the type: the module path, each inline module, then the
name, so `Point` declared in the inline module `geo` of `app.jet` is
`app.geo.Point` and never a name the compiler generates for it
([`ReflectPaths`](../../../Examples/Metaprogramming/Reflection/ReflectPaths.jet)).
An erased trait value (`[Shape]{Square{side: 2}}[0]`) reflects as the concrete
value its box holds: its `type_name` and `path` name the declared type whose
payload key the box carries. The key is a hash of the type's identity; a type
whose hash another implementer's key already holds takes its next hash, so no
two types share a key. A build that adds a module keeps each key unless a type
it adds held it first. A value of a builtin implementer (`impl Int.Shown`)
reflects as that builtin: its `type_name` and `path` are both `Int`, as for
any `Int`. A value of a generic implementer keeps the trait's own names.
`fields()` is populated for a struct and is empty for a non-struct value. A
struct field's `value()` lists that struct's own fields, so
`.fields()[i].value()` walks a nested value
level by level. A generic reflection value retains the substituted field
type, as the same example shows for `Box<Int>`.

A `Value` keeps the captured value typed, not only its display text:
`int()`, `float()`, `bool()`, `char()` and `string()` return `Some` with the
value when it is exactly an `Int` (a range-checked `Int(lo..hi)` included),
`Float`, `Bool`, `Char` or `String`, and `None` for any other type. No read
parses `display()`. A capture is complete or refused: `reflect.of(x)` retains
every stored field of `x`, and a stored field that can't be reflected the way
`x` itself is (one that does not show, or one bearing a secret) refuses the
whole call with E0112 naming the field. A capture is an ordinary copy of the
value, so a value that can't be copied (one holding a `#Linear` value,
resource state or a borrowed loan) is refused with E0112 too.

Reflection costs only what a program reflects. A program that imports
`core.reflect` and reflects nothing builds to the same bytes as the same
program without the import, and a program that reflects one root carries
that root's record and none for a type it declares and uses but never
reflects. The two paired size cells are `reflection_size_pairs` in the
canonical manifest
([`measurement-manifest.json`](../../../Tools/Gauntlet/measurement-manifest.json)),
each checked by its case:
[`reflection_size_none_is_byte_identical`](../../../Tests/Cases/Reflect/reflection_size_none_is_byte_identical.case)
and
[`reflection_size_one_root_keeps_no_door`](../../../Tests/Cases/Reflect/reflection_size_one_root_keeps_no_door.case).

An enum value's `case()` returns the case it held when it was captured as a
`Case`, an outcome value's its built-in case (below), and `None` for a value
of any other type. `Case.name()` is the case's
name (a grouped case's last segment), `path()` its `module.Enum.Case` path,
the same text as `T.reflect().cases[i].path`, and `fields()` its payload as
the `Field` list a struct value has: a lone unnamed payload is the field
`value`, and each field's `value()` is a `Value` of its own, an enum payload
with its own `case()`. A capture lists every case its enum could hold, so a
payload that can't be reflected (a `Shared` cell, a secret) refuses the value
whichever case it holds; an enum met again inside its own payload holds no
case there. [`enum_case_meta`](../../../Tests/Run/Reflect/enum_case_meta.jet)
walks each kind of case. `jet inspect expand --lens reflect` lists each call
with the type, field and case tree it retains.

An optional or result value holds the built-in case its patterns name: an
optional `Val` with the present value or `None`, a result `Ok` or `Err` with
its payload, and a result of an optional one flat three-state case, `Val`,
`None` or `Err`. A lone payload is the field `value`; a unit success holds
none. A case's path is the type's path, then the case (`Int?.Val`,
`Int? app.Lookup!.Err`), and an outcome type's name and path spell each
declared type it holds by its leaf name and its canonical path. These cases
show at every reflected boundary, a struct field, an enum payload and
another outcome's payload included. Absence is never another case: `None` of
`Int?` is not a named unit case like `Gate.Shut`, and the unit value `()`
holds no case. The language keeps them apart the same way: `()` is not an
absent `Int?` (E0113), bare `None` is not an enum's unit case (E0308), and a
unit case is not an optional's absence (E0305), as
[`enum_cases_no_unit_collapse`](../../../Tests/UI/enum_cases_no_unit_collapse.jet)
shows. A case catalog lists declared cases only: an enum with an `Int`
payload has its declared cases, never one per `Int`, and a codec writes a
present optional as its value, never as a tagged case
([`enum_cases_builtin_roles`](../../../Tests/Cases/Reflect/enum_cases_builtin_roles.case)).
[`OutcomeCases`](../../../Examples/Metaprogramming/Reflection/OutcomeCases.jet)
walks each outcome at each boundary.

`info.marker(T)` on a `TypeInfo`, `FieldInfo`, `CaseInfo`, `MethodInfo` or `FunctionInfo`
(and, in a marker body, on a module's `ModuleInfo`) reads the marker
`T` written on the reflected item as a `T?`: a `T` whose fields are the
marker's arguments, or `None` when the item does not carry it. `T` names a
marker struct (one with an `impl Marker` block) or a Prelude marker, so
`info.marker(Codable) != None` asks whether `#Codable` is written; any other
name is E1134. A string test by name (`has_marker("…")`) is gone. The
read gives the same answer in a marker body, a marker that adds methods, a
comptime constant and `build: fn`, as
[`ReflectionRungs`](../../../Examples/Metaprogramming/Reflection/ReflectionRungs/run.jet)
shows: each rung reads the type's name, kind, identity, module, field and
marker counts and `marker(Label)?.text`, and prints the same line; a marker
on the package record and fn build read the package's PackageInfo the same
way.
[`MarkerSites`](../../../Examples/Metaprogramming/Reflection/MarkerSites.jet)
reads `target.marker(T)` at every site kind a marker body runs on, and
[`PackageMarker`](../../../Examples/Metaprogramming/Reflection/PackageMarker/run.jet)
runs one on the package record: a header line above `package.jet`'s first
field.
`info.predicates()` on a `TypeInfo` lists the rules the type publishes as
core.predicate `PredicateInfo` values: each `#Check` rule, the type's first
and then each field's, then one `Range` rule per `Int(lo..hi)` field. Each
carries its `origin`, the `site` it is written on (`""` on the type), the key
`path` a failure is reported at (`""` for the value itself), its `message`
and its structure (`source()` spells it). These are the values the prover,
decode, the schema exports, form actions and the test generator read, and a
type with no rules lists none. The compiler answers it from the reflected
declaration, so the record is one it knows where the call is written (a
written `Booking.reflect()`, or a prepared constant's); a record it can't
name there is E0956. In a generic body, a `#run` site that reads
`T.reflect().predicates()` is answered per instance, with the rules of the
type that fills `T`. The list is built with `PredicateInfo.of` on every tier
and while compiling, as
[`Predicates`](../../../Examples/Data/Predicates.jet) shows.
A PackageInfo's `settings` lists the built package's settings, one
SettingInfo each: the setting's `name`, its `type` (a Type), its `default`,
the value this build `selected`, and its `contributions`, one ContributionInfo
per writer from least to most explicit. A ContributionInfo has the writer's
`value`, its `source`, the SourceSpan of the manifest entry that writes it
(the `settings:` entry for the default, the `build.<profile>.settings`
entry for a profile's value), its `kind` (`ContributionKind.Declaration`,
`.Profile`, `.Build` for the package's `build: fn`, or `.CommandLine` for
`--set`) and `selected`, true for the writer the contribution law chose. A
`build: fn` or `--set` writer has no source entry: its `source` names no file
and is empty. Every value is a PreparedValue of the setting's type.
The build reads settings from the built package alone, so a dependency's
PackageInfo lists none.
[`PackageSettings`](../../../Examples/Metaprogramming/Reflection/PackageSettings/run.jet)
prints each setting with its writers; under `--release` the profile's value
is selected.
A SettingInfo also names itself: its `identity` is the package's name and
its own (`declaration_facts.unit`), and its `scope` is the `identity` of the
PackageInfo that lists it.

fn build's `b.program.definitions()` lists every declaration the program
makes, each a CompilerDefinition with its `kind`, its `path` and its
`scope`. The `kind` is a CompilerSymbolKind whose own `kind` is a
DeclarationKind: `Module`, `Function`, `Method` (a function a type or trait
holds), `Struct`, `Enum`, `Distinct`, `Alias`, `Tag`, `UnitFamily`,
`ForeignHandle`, `AssociatedType`, `Builtin` (a type no module declares),
`Trait`, `Impl`, `Constant`, `Field`, `Variant`, `Parameter`, `Local`,
`Import`, `Foreign` or `Label`. The `path` is the declaration's dotted path
(`run.Point.norm`), and the `scope` is the path of the declaration that holds
it, or its module's name at module scope. Its `module` is that name too,
the one its `identity` carries (`shapes` in `fn:shapes.area`), and every
other record of the index (a reference, a call, a structural node) spells
its module the same way. The `path` of a function, method,
trait or constant is the `identity` of its record, and a type's is the
`identity` of its TypeInfo's Type. A type's record is
in `b.program.types()` and a function's in `functions()`. A method's
MethodInfo is in its type's or trait's `methods`. `traits()` lists a
TraitInfo for each trait a module declares, and `constants()` a ConstantInfo
for each constant declared at module scope. Each TraitInfo and ConstantInfo
carries its `identity` and `scope` as `definitions()` spells them. A trait
constant a type's `constants` lists has the type's path as its scope, and a
module constant's `trait_name` is empty. `b.program.complete()` is true when
every function body checked.
[`DeclarationFacts`](../../../Examples/Metaprogramming/Reflection/DeclarationFacts/run.jet)
prints each declaration's kind, path and scope beside the record its path
finds.

A Type names a type: `identity` qualifies each declared type it names by
its module, as TypeInfo's `identity` does (the `Point` of module `shapes`
is `shapes.Point`), so two Types name one type exactly when their
identities are equal; `name` is the type as the root module writes it, the
same wherever the type is reflected: each declared type by its leaf name
(`Point`), qualified only where the leaf names another type or none from
the root module (`geo.Point` for the `Point` of inline module `geo`,
`http.Request` through `use http: core.http`), and by its identity when the
root module can't name it; and
`signature` is a function type's `CallableSignature`, `None` for any other
type. A function type's signature reads as a FunctionInfo's does: a
`ParamInfo` per parameter type, the `return_type`, the effect row the type
bounds as `effects.declared` (`inferred` is `None`: a type has no body), the
`Jet` calling convention and no generic bindings. Each `ParamInfo` keeps
what the type writes: the label and zone a `/` or `*` gives it (positional
and unlabeled with neither, as in `step: fn(Int) -[]> String`) and the
access a `^` or `^^` mark gives it (`Read` with none); a written function
type has no defaults and no variadic parameters, while the type of a named
function keeps that function's parameter names, defaults and variadic
flags. Its `generic_bindings` list the type's arguments, one
`GenericBindingInfo` each, in the same way for every constructed type: a
declared generic names each argument by its type parameter
(`Transform<Screen, World>` binds `From` to `Screen` and `To` to `World`),
`[T]` binds `element`, `T?`, `Shared<T>` and a tagged type `inner`, `[K: V]`
`key` and `value`, `T E!` `ok` and `err`, a tuple each field by its name
(`0`, `1`, ... when positional), a union each member by position, a
function type each parameter by its label (else its position) and then
`result`, and a quantity `base`. A number argument is a size: its `type`
is `Int` and its `size` the number, as a fixed list's `length`, the `bits`
of `I32`, `U8`, `Float` and `F32`, and a ranged int's `lo` and `hi` beside
its `base`; a `distinct` type binds its `base`. Any other binding's `size`
is `None`. Any other declared type named without arguments, and a builtin
scalar, bind nothing. Its `kind` is a `TypeKind`, the closed Core enum of
what the type is: `Struct`, `Enum`, `Trait`, `Distinct` or `Builtin` for a
named type, by its declaration (an enum case type is its `Enum`), and
`Number(signed, float)`, `List`, `Map`, `Option`, `Result`, `Shared`,
`Tuple`, `Function`, `FixedList`, `Range`, `Quantity`, `Union` or
`TraitObject` for a constructed one; a tagged type is its inner type's kind.
`Bool`, `String` and `Char` are `Builtin`; `Int` and each sized number are a
`Number`. A
PreparedValue is a compile-time value with its type kept, one case per case
of the compile-time value algebra: `.Int(Int)`, `.Float(Float)`,
`.Bool(Bool)`, `.Char(Char)`, `.String(String)`, `.Enum(PreparedCase)` (the
enum's `type`, the `variant` and its `args`), `.List([PreparedValue])`,
`.Struct(PreparedStruct)` (the struct's `type` and its `fields`, each a
PreparedField with a `name` and a `value`) and `.Unit`. A value outside
that algebra, such as a map or setting text that is no value of the
setting's type, has no PreparedValue: reading it fails.
[`ConsoleRegistry`](../../../Examples/Metaprogramming/Reflection/ConsoleRegistry/run.jet)
builds a command registry this way in a plain library: `#CLI.Console` on a
type reads its methods marked `#CLI.Command` and writes `run`, which parses
each argument into the parameter's declared type before the call, and
`help`, which lists each command's typed parameters and its marker's help
text. The Command marker's own body rejects a parameter type no command line
parses. Only the marked type's own methods become commands, so importing a
package that declares commands adds none. A string hole in a template reads
a reflected fact, such as `{m.signature.params[1].name}` or
`{m.marker(Command)?.help ?? ""}`, as that fact's literal.
[`ReflectedInspector`](../../../Examples/Metaprogramming/Reflection/ReflectedInspector/run.jet)
is the editor demo the same way: `#Engine.Entity(version: N)` writes a
struct's inspector rows, an `Edit` impl that sets a field by name from text,
`diff` into a `Patch` that undo and redo replay through `Edit`, and a
positional text `save` and `load`, all from the struct's field rows. The
inspector leaves out a field marked `#Engine.Hidden` and grays a field equal
to the default-built value; `save` still writes a hidden field, so editor and
file policy stay apart. `load` skips a field marked
`#Engine.Since(version: N)` in a file older than N, which keeps it at its
default. A `value ?? fallback` expression in a template body over a reflected
fact, such as `f.marker(Since)?.version ?? 1`, is that fact's literal.

`M.reflect().uses` lists every use of the marker struct `M` in the whole
program, a library's uses in the app build included. Each entry is a
`{m: M, site: ItemInfo}` record: the marker's value at that use (its
arguments, then the declared defaults of the fields left out), under `M`'s
snake_case name (`route` for `Route`), and the carrying item's `ItemInfo`
(`name`, `path`, `module`, and `kind`: `struct`, `enum`, `distinct`,
`function`, `field`, `variant`, `method` or `module`). The list is in module
order, then source order. It folds to a constant after checking, so a program
reads it in a compile-time binding such as `ENTITY_COUNT: #run {
Entity.reflect().uses.len() }`. Only the package that declares `M` reads its
uses; any other package's read is E1136. A use whose marker argument has no
compile-time value is E0302. See
[`MarkerUses`](../../../Examples/Metaprogramming/Reflection/MarkerUses.jet).
A use on a struct a template writes is listed too.
[`EntityBuckets`](../../../Examples/Metaprogramming/Reflection/EntityBuckets/run.jet)
is an engine library that keeps no list of entity types: from the uses of its
own `#Engine.Entity` it derives the entity count and sorted names, and its
`add_world(meta)`, which the program's `build: fn` calls, adds a `World`
with a `Rows<T>` bucket and a default-building `spawn_<name>` per entity.
Marking one more struct, or generating one marked struct, is the only edit
that adds an entity. `World` exists in the program `jet build` compiles.

The fact plane is deliberately typed and closed. The feature examples read
range, dimension, state, effect, sendability, movedness, attribution, origin,
view provenance, and maturity facts; consumers must use the registered fact
record rather than infer a fact from a string. `fact_reads.jet` and
`reflect-value.jet` are executable examples of those member names.

A compiler fact plane is a field-less struct implementing the Prelude trait
`Fact`, written in `Compiler/Prelude/Facts.jet`; no `fact` word exists. The
plane's laws are the trait's constants: `holds` says what it attaches to
(`FactTarget.Value`, `.Scope` or `.Build`, one form for all three), `safe`
is the one direction it may move unaided (`FactDirection`), and `gates` lists
the escapes that move it the other way as `Gate` values: one case per escape
word, such as `.Approx` or `.PolicyAllow`, and `.Marker(Unsafe)` for an
escape written as a marker. `name` gives a dotted registry name,
`identity` marks a fact that is part of a type's identity, and `proved_by`
names the read-only prover that publishes it. The compiler's fact registry is
read from that file while the compiler builds.

```jet
Taint: struct {
    impl Fact {
        holds: .Value,
        safe: .Gain,
        gates: [.Marker(Scrub)],
    }
}
```

## Wrap markers

A marker whose `impl Marker` block holds a `wrap` member runs code around
each entry to what it marks:

```jet
Audit: struct {
    topic: String,

    impl Marker {
        sites: [.Function, .Expression],
        wrap: fn(self, call: fn() -> String) -> String { "{self.topic}:{call()}" }
    }
}

#Audit("users.load")
load: fn() -> String { "ok" }
```

`wrap` takes the marker's value and the marked body as a closure with no
parameters, and returns what the body returns; it may be generic over the
body's result and failure (`wrap: fn<R, F: Transient>(self, call: fn() -> R
F!) -[Time.Wait]> R F!`). A single-attempt wrap may type its thunk as
`#Once fn() -> R` or `#Once fn() -> R F!`: the compiler proves at the wrap
declaration that `call` is invoked at most once (E0121 on a second or loop
call, E0120 on storing it), and admits wrapped bodies that consume an owned
parameter or captured value when every enclosing wrap types `call` as `#Once`
(under a plain repeatable `fn()` wrap, moving a capture is E0121). Any other
shape is E0980, and a second `wrap` is E0105. The compiler lowers the marker
into the target, so `load` is checked and built as `load: fn() -> String {
Audit{topic: "users.load"}.wrap(fn() -> String { "ok" }) }`: every entry runs
the wrap (a direct call, a method value, recursion), the function keeps its
labels, defaults, effects and failures, and a plain `fn()` wrap may call `call`
once, many times or not at all. Markers wrap outer to inner in written order,
and a group's wrap members wrap where the group is written, in its order.

A wrap marker lists only sites with a body: `.Function`, `.Method`, `.Block`
and `.Expression`. Its body's jump class is derived from the wrap role rather
than declared, so listing another site or setting `inherits`, `resolution`,
`scopes` or `jumps` is E0978, and a wrap marker on a declaration with no body,
such as a trait method, is E0979. Globally across every marker site, `(`
attaches as the marker's arguments only when it touches the marker's name with
no intervening space: `#M(x) y` passes `x` to `M` on `y`, whereas `#M (x)`
applies bare `M` to the parenthesized value `(x)` (likewise a path segment
joins the name only when `.` touches it, so `#M .Red` applies `M` to `.Red`).
At `.Expression`, a bare marker (`#M expr`), a marker with arguments
(`#Audit("value") load()`), or a stacked marker list (`#[A, B] expr`, applied
outermost first) marks that one value with its whole postfix chain, as minus
reads one: calls, members, indexes and the failure marks `!` and `?` belong to
it, so `#M a.b(c)[i]` marks `a.b(c)[i]`, while binary operators, `!!` and `??`
included, stay outside, so `#M a + b` is `(#M a) + b`. At `.Block`, a marked
block or stacked marker list wraps the block outermost first: a value block
`x: #Audit("block") { … }` or `#[Deadline(200ms), Retry(attempts: 3, backoff:
1ms)] { … }` (where an outer `#Deadline` bounds the whole retry budget), whose
last value is what `call()` returns, or a block on its own line,
`#Audit("step") { … }`, whose last value the statement drops. When `call` is
fallible (`fn() -> R F!`), the marked value is the body of `call`, so a
fallible call in it writes its own `!` to pass each attempt's failure to the
wrap: `#Retry(…) load(id)!`. The marked value is the wrap's result, failure
included, so passing its last failure up takes a second mark outside,
`(#Retry(…) load(id)!)!`, and in `#Retry(…) load(id)! !! fallback` the
fallback runs once, after the last attempt. A failure in a marked block passes
to the wrap, which decides what to do with it; a `return`, or a `break` or
`skip` that would leave the block, is E0983, since it would leave the wrap
midway.

`apply(Audit("users.load"), load)` wraps a function value the same way,
outermost first; applying to a value that is already wrapped keeps its wraps
inside the new ones. A name in `apply` that is no wrap marker is E0982.
`jet expand FILE` (the `source` lens, `--lens source`) prints each checked
file whole as the compiler checks it, with what each marker made inlined
where it stands: each wrap lowered around a function, an expression or a
block, each generated item and each derived member (a derived codec's
body is generated only where a call demands it, and its label says so when
none does), under a comment naming the marker, its role and where it was
written. The text carries no timing,
so it is the same every run, and it is also written to the file's companion
`.jet/expanded/<path>.expanded.jet` beside the entry. `--marker Audit` keeps
what one marker made, and `--lens all` shows every other lens, one section
each ([`WrapMarkerSites.jet`](../../../Examples/Basics/Functions/WrapMarkerSites.jet)).

Core's `#Retry` marker (exported in the Prelude from `core.retry`, written
bare as `#Retry(attempts: n, backoff: d)`) is a wrap marker: it calls the
marked value again while its failure's `Transient.transient()` says the
failure may clear, waiting `d` and doubling the wait before each later call
([`TransientRetry.jet`](../../../Examples/ErrorsAndEffects/Errors/TransientRetry.jet)).

Core's `#UndoGroup(label)` (from `core.undo`) is one too: it runs the marked
code once, and every `History` change made inside becomes one labeled
step. The group travels to the changes in a `#ContextKey`, so functions the
block calls and tasks it starts belong to it, and a `#Defer(.Err)` in the wrap
marks a failed group, whose changes are then taken back
([`UndoGroups.jet`](../../../Examples/Types/UndoGroups.jet)).

Each application of a package marker is charged one marker role, a rung of
`Meta` in `core.compiler`, against the package that declares the marker:
`Meta.Note` for a marker with no `expand`, `check` or `wrap` member, which
only tags its target; `Meta.Check` for a `check:` member or an `expand`
template written `-[]>`; `Meta.Generate` for an `expand` template that may
write code; and `Meta.Wrap` for a wrap. `Meta.Rewrite`, replacing a
declaration's body, is the expert rung above them, which only the root
build's `Compiler` value reaches. The four role rungs are deny-only: no
grant has to name one, and a root `authority.deny` that names one, or the
declaring package's grant line denying it (`authority.grants: { "dep": {
deny: [Meta.Wrap] } }`), refuses the application with E1220. A grant line
written as a list, `"dep": [Net]`, is the shorthand of `"dep": { allow:
[Net] }`; a line with only `deny` keeps the root's budget as the
dependency's limit, less what it denies, and a denial wins over any grant.

## The metadata contract

The owner-controlled lexical ledger names these ratified fact roots
(D-META-ROOT3=A, D-BUILD-FACT3=A). Facts about a type, function, method,
closure or value are `$` members of that subject, such as `T.reflect().fields`, so no
query root exists for them. `@SOURCE` and `@TYPES` keep their registry
spelling until a ballot names their `$` root.

```text
#build  #package  #phase  #program
```

`#phase` is a `Phase` value (`core.prelude`) that Jet fills in for each
compiled copy, one of exactly `Preparation`, `Build`, and `Runtime`. A
`#run` block or binding reads `.Preparation`. A function body is compiled
once for each phase that runs it: its compile-time copy reads `.Preparation`,
its copy in the build entry (`build: fn` and what it calls) reads `.Build`,
and its copy in the program reads `.Runtime`. Each copy folds its own
`if #phase == ...`, so one helper called from a `#run` binding and from
`run` returns `.Preparation` to the first and `.Runtime` to the second, and
`print(#phase)` in `run` prints `Runtime` on every tier. A local in `run`
whose initializer reads `#phase`, itself or in a function it calls, is never
computed while compiling, so it holds `.Runtime` too.
[`Phase.jet`](../../../Examples/Metaprogramming/Comptime/Phase.jet) shows both
sites, and [`PhaseContract`](../../../Examples/Metaprogramming/Comptime/PhaseContract/run.jet)
adds the `build: fn` copy, a helper whose copies differ, and a prepared record
that keeps `.Preparation` while the program reads it. Do not confuse that language phase with
`CompilerStage`, which contains `Parsed`, `Resolved`, `Typed`, `Prepared`,
and `Emitted` and describes when a checked fact becomes available.

`#program` is where the running program lives, a `RunningProgram` value
(`core.files`) with two `Path` fields: `#program.path` is the program's own
file and `#program.dir` its directory. Under `jet run`, `jet dev` or as a script
that is the entry source file with its links followed; a built program names
its executable. It is read when the code runs, which needs `Env`, and no path
of the build machine is stored. So `#program.dir.join("config.toml")` finds the
file beside the program from any working directory.

`#here` is where the code is written: the `SourceLocation` of the site, with
`#here.line`, `#here.column`, `#here.function` and `#here.module`. `#here.file`
and `#here.dir` are `Path` values: the source file and its directory, relative
to the package root (`tools/gen.jet` and `tools`; the directory of a file at
the root is the empty path). They are constants of the site and read nothing,
so they work in every program and store no path of the build machine. They
name the source for logs and reports. They open a file only while the working
directory is the package root: for a file kept beside the source, use
`embed_file("name")`, which resolves from the source file while building, and
for one kept beside the running program use `#program.dir`.

Metadata queries use typed records and typed failure. The closed failure
variants are:

- `Unavailable { required_stage, reason }`;
- `Unsupported { capability }`;
- `Stale { requested, current }`;
- `Invalid { diagnostics }`;
- `Denied { scope, reason }`; and
- `Truncated { limit, observed }`.

`MetadataError` carries the failure, the query spelling, and an optional
`SourceSpan`. A missing fact is therefore distinguishable from a checked empty
collection. Opaque `SnapshotId`, `Type`, `DeclarationHandle`, `ScopeId`,
`NodeId`, and `ValueHandle` values are compiler-issued identities; source names
and casts cannot manufacture them. The compiler defines the canonical names
and fields; this page is not a catalog of them.

Root inputs and scopes are also part of the contract. A root may accept a type
expression, callable selection, method name, method handle, authorized
snapshot handle, runtime value, or integer. Its scope is one of evaluation
site, lexical snapshot, authorized program, lexical package, lexical source,
runtime value, or retained runtime type catalog. A result has a typed success
value and, when applicable, a `MetadataError` record.

Parsing, checking, evaluation, and runtime retention use their own compiler
seams. The feature examples show exercised forms, and the syntax ledger names
ratified roots.

Every row of the contract registry (`MetadataContract.jet` in JetFoundation's
registries) names the witness test that proves it, and every Jai
metaprogramming peer family, J01 to J40, names the Jet witnesses that prove
Jet's answer to it in
[`manifest.tsv`](../../../Tests/Cases/MetaSuite/JaiFamiliesAndMetadataRowsEachPassAWitness.fixture/manifest.tsv).
The manifest keeps historical Jai evidence, the author's dated demos, apart
from behavior observed through pinned community sources.
`jet test Compiler --profile cases --filter meta_suite` runs every witness on
its tiers and fails on a family with no row, an Owed contract row, or a
witness that fails, is skipped or misses a tier.

## Publication and advanced providers

Standard metadata inspection is read-only. The syntax ledger reserves
`compiler.generate(name, value)` for explicit additive publication of the
existing `Generated` value. Generation cannot replace an existing body,
signature, or type.

More powerful operations are effects, not a separate opt-in. The `Meta`
effects in `core.compiler` (the role rungs `Note`, `Check`, `Generate` and
`Wrap`; and the expert `Rewrite`, `Code` with its `Code.Types` and `Code.Raw`,
and `Host`) are allowed unless a row denies them, except that an expert one is
held only by the root package naming it, and reading the program needs
none. Operations above checked generation also need the `Compiler` value,
which only the root package's own build source makes (`b.compiler(app)`). A
`b.compiler` call written in any other package is E0776, even when the root
passed that package its `Build`, so a dependency can't make one. A function
that receives the value acts for the root, and the value expires with the
build that made it. A second compile (a workspace) is another `Compiler`
value from the same `b.compiler(output)`, one per call; there is no separate
workspace API. Every such session is checked like any compile. `#code { items }` is a `Code` value holding its items,
and `meta.add(code, scope: "name")` adds them to the value's target as the
generated module `name`, checked with the program like hand-written code.
Like any other file, a source reads a generated module after `use name`
(`use greeting`, then `greeting.hello()`).
A `#{name}` in the items that names a String build local pastes the name or
type it spells, as a template paste does, and the build host refuses text
that is not one name or type's spelling (E0357).
`meta.add` uses `Meta.Generate`, so a function whose row denies that effect
(`-[!Meta.Generate]>`) can't call it. A root package's
`authority: { deny: [Meta.Generate] }` refuses it wherever the root's build
reaches it, a dependency's function included, and a dependency's own `allow`
row widens nothing for its importer.
`meta.add_struct("Name", fields, scope: "name")` declares the struct `Name`
of `fields`, a list of `CompilerField{name:, type:}` values, as the
generated module `name`, and returns the new struct's Type. A field's
name may be computed, and the build host refuses one that is not one
snake_case identifier (E0357). Its type is a Type, which only the
compiler makes: a type the build file sees written as a value, bare
(`type: I64`, `type: [String]`, `type: geo.Point`) or as `Type{Point}`
and checked where it is written, a reflected field's `type`, the Type an
earlier `meta.add_struct` returned, or one `meta.find_type` found. A
String there is a mismatch (E0108). The generated
module shares the root module's namespace and imports nothing, so the
field is written with the bare name each type has there: a type of the
root module or its namespace, one the prelude names, or a struct this
build made. A type it can't see, such as `geo.Point` of a module only the
root imports, is refused when the build runs (E3502). It uses
`Meta.Generate` and `Meta.Code.Types`, but not `Meta.Code.Raw`, since no
code a build computes is written. `meta.add` of source text uses
`Meta.Code.Types` and `Meta.Code.Raw` as well.
`meta.find_type(text)` reads `text` as one type's spelling and gives its
Type, each type it names read as the root module reads it (`geo.Point`
through its `use geo`) or as a struct the value's target already made.
Text that is not one type, or that names a type neither knows, gives
`None`. It only reads, so it needs no Meta effect.
`meta.rewrite_body(f, code)` replaces the body of the top-level function `f`
with the statements of a `#code { statements }` block. `f` is named directly,
through its package's import (`orm.query`), or by a `FunctionInfo` value such
as the `f` a `meta.events` handler hears.
The rewritten function, its own declaration with the new body, is the
generated source `rewrite_body/f` of `f`'s package. It takes the place of the
original text in `f`'s file, so the new body reads the names and imports of
that file, and callers call `f` as before. A line `#{f.body}`
in the block, written with the name the call gives `f`, pastes the original
body there, so a rewrite can wrap it. Rewrites of one function compose in the
order they run: a later rewrite's paste is the body the earlier ones made, so
the last rewrite registered is the outermost. It uses `Meta.Rewrite`,
which a row denies with `-[!Meta.Rewrite]>`.
`Meta.Code`, its leaves `Meta.Code.Raw` and `Meta.Code.Types`, and
`Meta.Rewrite` are expert effects: no package holds one by default, and
holding `Meta` holds none of them. The main package holds one by naming it,
or `Meta.Code`, in its `authority.allow` row, and a dependency holds one only
through the main package's `authority.grants` line for it; a function that
uses one its package doesn't hold is refused (E0777), and a `deny` row always
wins. An expert entry sets no ceiling on the other effects a package may use.
`Meta.Host`, which compile-time code needs to reach the host, is expert the
same way.
Standard mode needs no row: reading facts, a `#run` value of them and
checked code a marker or `meta.add` adds. Each operation above it (a type
made from facts, code from text, a rewrite of written code) is refused by
`jet check`, `jet run` and `jet build` alike until the package names its
effect
([`meta_ladder_levels_standard_mode_and_the_opt_in`](../../../Tests/Cases/BuildEntry/meta_ladder_levels_standard_mode_and_the_opt_in.case)).
The root package's own functions need no consent. A dependency's function is
rewritten only after the root writes `meta.allow_rewrite(package: "orm")` on
its value, naming that dependency, which the build loads at its locked
version; without it the call fails the build with E3514, which names the
package, the function and the line to add. The rewrite changes only this
build's copy of the dependency, never its cached source.
A report in code a `Compiler` value made ends with a note that names the call
and the function that made it, with its place: the root's own `build`, or a
dependency's function the root handed the value to. The build's provenance
records the same handoff as the module's `made_by`, in `jet inspect graph
--json` and in `jet inspect explain-build <module>`.
The authority and the consent a build grants freeze when `build` returns:
every later call on its `Build` or `Compiler` values is refused, so the
actions and compiles after it read the frozen state. A module a `Compiler`
value made records both: its `authority`, the Meta effect its call performed
(`Meta.Generate` for `meta.add`, `Meta.Rewrite` for `meta.rewrite_body`), and
its `consent`, the dependency a `meta.allow_rewrite` line allowed (null for
the root's own code). Both appear in its provenance, and both are inputs of
its check node, so a change to either is a new identity for that module and
for every compile and link node after it (`jet inspect explain-build
<file> --json`).
`meta.events(watch: .Functions{marked: Traced{}}, handler)` on the value calls
the handler with `.Checked(.Function(f))`, a `CompilerEvent`, once for each
function of the build's checked program that carries the marker of the
watched value's type, in the order the program lists them; the value's fields
filter nothing, and a value that is no marker struct's is E1134. A marker
written on the package record (a `package.jet` header line) is carried by
every function of the built package when its rule also allows a function
site, so one header line marks a whole package for a watch and for each
FunctionInfo's `markers`; a package-only marker reaches no function.
`meta.events(watch: .Calls{to: print}, handler)` calls the handler with
`.Checked(.Call(c))` once for each checked call written in the root package's
own source (outside its `build: fn`) whose resolved callee is the watched one,
in the order the checker met them; `c` is a `CompilerCall` (caller, callee,
module, span, then the `name` it was written with, its `args` and its
`receiver`); an event's `caller` and `callee` are written as the semantic
index writes them, after their kind (`fn:main.run`). A watched call's record
keeps no argument facts: its `name` is the callee's own name over the call's
span, `args` is empty and `receiver` is `None`; a marker's `check` rule hears
all three. The watched name is a function, or an ambient call such as
`print` that no name in scope hides; a function or method of the same name
elsewhere is another callee, and any other name is refused (E0104). Watching
only reads, so it needs no Meta effect, and the build refuses a value whose
build has returned. A handler that rewrites a heard function `f` uses
`Meta.Rewrite` like any other caller; `f.package` is the identity of the
package that declares it.
`meta.stages()` lists the moments the build's checked program reached before
its build ran, each a `compiler.Event` (so the program writes `use
compiler: core.compiler`; without it the call is E0119): each file
`.Parsed`, then each module other than the entry `.Imported`, both by file
path and each under its module's source name (`shapes` for `shapes.jet`);
each declaration written in the program `.Declared`, by module path and
declaration order, with the declarations it calls; then `.Checked` with the
whole program and `.Settled` with its one round. Modules the compiler supplies
(Core and the Prelude) and declarations it adds are not listed. The order is
the same whatever the thread count the compile ran on, and `jet build --json`
lists the same moments in its `events`. It only reads, so it needs no Meta
effect, and the build refuses a value whose build has returned.
A handler runs inside the build's own call, so it spends the build's
compile-time step budget, the one every compile-time call has: the build and
all its handlers share it. A build that runs out stops there with E0952, and
the build publishes nothing: no handler's `meta.add` lands and nothing is
compiled. Only a program run (`jet eval`, like a built binary) has no budget.
Code that `meta.add` or `meta.rewrite_body` hands the compiler can't write
`#Raw`: it is never audited where it lands, so the call is refused (E3503)
and the build publishes nothing. An unsafe operation stays in a function of
the package's source, with its own `#Unsafe("reason")` block, and the code
calls that function. A body pasted in through `#{f.body}` is the function's
own source, and it keeps the blocks that source wrote.
`meta.report(finding, at: c)` raises the value `finding` at the call `c` that
a call watch heard. The finding's type has an `impl Diagnostic`: its `code`
constant names the report (the type path, such as `mypkg.NoPrintInLib`, when
it writes none), its `tier` says what the report fails, and `what`, `why`
and `fix` word it. When the build returns, an `.Error` finding fails the
build; a `.Tidy` one fails `jet build` and `jet check` but not `jet run`,
`jet dev` or `jet test`; a `.Report` one is advice for lint alone and fails
nothing. The watches run under every command that runs the package's build,
`jet check` and `jet run` as `jet build`, and a handler that panics stops
each of them with E3010
([`meta_events_run_under_check_and_run`](../../../Tests/Cases/BuildEntry/meta_events_run_under_check_and_run.case)). A
value whose type has no `impl Diagnostic` is refused (E0905). Reporting
needs no Meta effect, and the build refuses a value whose build has returned.
A finding can carry a machine fix: `structured_fix: syntax.rewrite(callee:
print, replacement: note)` in its `impl Diagnostic` names two functions,
resolved where the finding is reported. At each reported call of the
callee, `jet fix --all` rewrites the call's callee to the replacement and
keeps its arguments and the use of its result. The replacement must take
what the callee takes (the same leading parameter types; any further
parameter has a default) and return what it returns; otherwise the build
refuses the report (E1135). `jet fix` rolls back a rewritten call that no
longer checks.
A package's lint group is an ordinary function over the root build's
`Compiler` value, such as `install: fn(meta: Compiler)`, whose body registers
call watches and reports findings. A root enables the group once, from its
own build: `lints.install(b.compiler(app))`. Importing the package never
turns its lints on: only the root package's build makes a `Compiler` value,
a dependency's `build: fn` never runs, and a call watch hears only the root
package's own source. A root can also write the same watch and
`meta.report` in its own build.
A Meta effect is not a filesystem, process, FFI, network, or secret
permission. Those authorities remain on their own effect and package-policy
rails.

## Design boundary

Jet takes compile-time power from systems such as Jai, but rejects invisible
string insertion and ambient build authority. Standard code, which every
program gets, computes typed values, inspects typed facts, generates checked
items additively and records external inputs; its written code means what the
file says. The approved root package's `Compiler` value is the advanced mode:
it may build types from facts, parse code into checked fragments, specialize
and rewrite written function bodies, each change rechecked with the callers it
affects and recorded in a receipt that does not promise equivalence. Some
limits hold in both modes: no token, tree or attribute macros, no custom
syntax, no message loop, no user macros, no mutable compiler nodes, no forged
facts, and no host permission carried by a Meta effect. `b.compiler`, `#code`,
`meta.add`, `meta.rewrite_body`, its `#{f.body}` paste, `meta.allow_rewrite`
and `meta.events` watching marked functions and resolved calls are built; the
other operations on the value are ratified contract and not yet built.
The source examples and the two executable registries linked above are the
evidence; this page does not turn a schema row into an implementation claim.

## DSL, grammar, and marker rule contracts

Detailed compile-time contracts for `DSL` types, `Grammar{…}` literals, and
`Marker` declarations (`check`, `row`, `lower`, `#On(compiler.settled)`, and
reflection info records), split from
[the language specification](../spec.md#lexical-structure).

### DSL types and grammar literals

- A DSL type is any nominal with one `DSL` impl. Its
  `parse: fn(raw: String) -[]> DSLParseResult<Shape, Slot>` receives the
  literal's raw body, holes included as written, and runs before the program
  runs. It returns `DSLParseResult{shape, holes, tokens, errors}`: `shape`
  (`Shape?`) is what it learned, embedded as constant data; `holes` lists one
  `DSLHoleSpec{span, slot}` per hole, the byte span of the hole's expression
  in the body and the kind of position it sits in; `tokens` are
  `DSLToken{span, kind, modifiers}` semantic tokens for editors; and
  `errors` are `DSLError{span, message, why, fix, code}`. `Shape` defaults to
  `[String]`, `Slot` to `DSLSlot` and `Hole` to `String`.
  `DSLSpan.split_holes` splits a body into its parts and hole spans for
  parsers that only need the text between holes. Every `DSLError` reports at
  the byte its span starts at in the body, with the error's message, `why`
  and `fix`, under its `code` when that names a registered diagnostic (an
  empty `why` then reads that row's) and as E2712 otherwise; a `Grammar{…}`
  literal reports each fault under its kind's code (E2716–E2725). Every
  refused literal reports in one build. A type may
  declare `grammar: fn() -[]> Grammar?` instead of `parse`; a type needs one
  of the two. A `distinct String` type's literal is the joined text, with
  each hole passed through `encode_hole(value, slot)`; the joined text is not
  parsed again. Any other DSL type binds `Hole: T` and declares
  `build: fn(shape: Shape, holes: [Hole]) -[]> Owner`, which keeps its holes
  as values: `Owner{a {x} b}` is `Owner.build(shape,
  [Owner.encode_hole(x, slot)])` with the shape and slot `parse` returned for
  `a {x} b`, so `build` never parses again at run time. A literal in code
  that runs while building (a module value, a `#run` operand) builds its holes
  the same way, from values known while building. For a
  type without `build` (a `distinct String`), `Owner.from(text)` runs `parse(text)` at run time
  and returns `Owner String!`, failing with the first error's message (a
  `parse` that itself fails stops the program at the call), and
  `Owner.raw(text)` skips `parse` and is E0387 outside `#Raw`. A literal
  adds no failure route to the function it is in: a failure of
  `encode_hole` or `build` stops the program at the literal, as a rejected
  run-time check does. A type that declares
  `accepts: fn(slot: Slot, hole: Type) -[]> String?` judges each hole of
  every literal before the program runs, given the slot the hole
  sits in and its type's Type; a reason it gives is E2715 at the hole, and
  a type without `accepts` accepts every hole. A `DSL` method whose
  signature does not match the trait is E0907, and a missing required method
  is E0906 (Examples/Text/DSL/DSLBoundHoles.jet,
  Examples/Text/DSL/UnifiedDSL.jet).
- A grammar literal `Name: Grammar{…}` (with `Grammar` resolved to
  `core.grammar.Grammar`) checks its rule notation while building and expands
  into one nominal struct or enum per parser rule, plus `NameRule` and
  `NameToken` enums (`Name` names the start rule in PascalCase). Lowercase
  rules are parser rules, uppercase rules are tokens (with `fragment` helpers
  and `-> skip` rules), `'…'i` matches ASCII case-insensitively, `<assoc=right>`
  marks right-associative left-recursive operator alternatives, and `# Case`
  labels enum alternatives; fields bind with `name=…` and list fields with
  `name+=…`. Each generated rule type carries `parse(text)` returning the value
  or `GrammarError`, `parse_into(text, ^sink)` streaming events into a
  `GrammarSink`, and `print()` / `print_into(^out)` formatting values back
  through the grammar's checked printer plan. A grammar that declares
  interpolation holes via `HOLE<slot=SlotName>` also generates a `NameSlot`
  enum plus `parse_parts(parts)` and `check_parts(parts)`; `check_parts`
  returns the `DSL` handshake's own `DSLParseResult<[String], NameSlot>`
  (one error per resync point, each hole's slot, the parts as the shape) for
  `DSL` impls to read. A `DSL` impl that declares `grammar()` instead of
  `parse` is checked by that grammar: its first parser rule must take the
  whole body, a `{expr}` hole only where the grammar has a `HOLE`.
  Grammar analysis refuses notation errors, undefined rules, start-rule
  mismatches, non-operator left recursion, ambiguity within three tokens,
  empty repeats, token clashes, invalid field shapes, and unprintable token
  pairs while building (`Examples/Text/Grammar/{Ini,Calc,LogLine,Heads}.jet`).
  Core's `URL` (`Core/Net/Syntax/URL.jet`) and `Regex`
  (`Core/Regex/Syntax/Regex.jet`) surfaces parse and validate directly through
  their `Grammar{…}` definitions without hand-written parser fallbacks.

### Marker declarations, call rules, and settled hooks

- A marker is a struct whose fields are its arguments, with one
  `impl Marker { … }` block in its body. `Marker` is a Core trait
  (core.prelude) whose constants are the settings: `sites: [Site]`,
  `repeatable: Bool{false}`, `owns_menu: Bool{false}`,
  `inherits: Bool{false}`, `resolution: MarkerResolution{.SiteBound}`,
  `scopes: [MarkerScope]{[]}` and `jumps: MarkerJumps{.Transparent}`. Every
  marker's legal attachment points (`sites`), lexical reach (`scopes`),
  inheritance (`inherits`), and combination rule (`resolution`: `.SiteBound`,
  `.Override`, `.Merge`, or `.Tighten`) are read uniformly from its
  declaration alone across every site, with no per-marker site exceptions; a
  `.Method` site maps into the `.Function` scope. `#Policy(...)` accepts
  `.Statement` as well as `.Package`, `.Module`, `.Function`, `.Method`, and
  `.Block`: a Statement-site `#Policy(...) stmt` application is a `.Block`
  scope covering that single statement alone (adding no extra `MarkerScope`
  variant) and joins the same outer-to-inner `.Tighten` ladder, so an inner
  block or statement may tighten an enclosing policy and never widen it
  (E0355; `Examples/Metaprogramming/Attributes/PolicyScopes.jet`). The
  `jumps` setting is the body's jump class under the composition laws' Law 8
  (`.Sealed`: no `return`, `break`, `skip` or failure may leave it, E0519;
  `.Unwinding`: jumps leave after the exited scopes' cleanup;
  `.Transparent`: jumps pass through). Every non-wrap Prelude marker with a
  `.Block` or `.Statement` site writes it, and the compiler build refuses one
  that does not, so a new body marker can't land unclassified. A marker with
  a `wrap` member never declares `jumps` (nor `inherits`, `resolution`, or
  `scopes`, E0978): its jump class is derived from the wrap role because its
  body lowers as the closure `call` passed to `wrap`, so failures (`!`/`?`)
  pass to `wrap` while `return`, `break`, and `skip` cannot leave a wrapped
  block (E0983). The block gives them as `name: value`
  (`sites: [...]`, `repeatable: true`, …), checked like any trait
  constants (E0933-E0937), and code reads them as `T.sites`
  (Examples/Metaprogramming/Attributes/MarkerSettings.jet). The `///` doc
  above a marker's struct is its purpose. For a marker of
  Prelude/Markers.jet the registration row carries it, so editor hover and
  `jet explain #Name` show it beside the marker's declaration, sites, scopes
  and jump class, and go-to-definition opens the struct in the toolchain's
  Markers.jet. Every marker the Prelude or Core declares has such a doc (the
  `marker_declarations` guard). `group` and
  `companion` are declaration syntax, not constants, and a group implements
  no `Marker`. The template
  is `expand: fn(self, target: Target) { … }`. A trailing list field
  takes its items as separate arguments at the use site. A
  `wrap: fn(self, call: fn() -> R) -> R` member makes a wrap marker: the
  compiler lowers it into each function, method, value, value block or
  marked block statement it marks as
  `M{…}.wrap(fn() { body })`, written markers outermost first, and
  `apply(M(…), f)` wraps a function value the same way (E0978-E0980, E0982,
  E0983; [Wrap markers](metaprogramming.md#wrap-markers),
  Examples/Basics/Functions/WrapMarkers.jet). Each application of a package
  marker charges its role, `Meta.Note`, `Meta.Check`, `Meta.Generate` or
  `Meta.Wrap`, to the package declaring it; the roles are deny-only, and a
  root `authority.deny` or the package's grant line `{ deny: [...] }`
  refuses the application (E1220).
  The block may also hold the marker's call rule,
  `check: fn(self, call: CompilerCall) { … }`. While the
  compiler checks a program it runs the rule at each call of a function or
  method that carries the marker, and at each method call on a type that
  carries it, a call of a member the type lacks included. A
  `web.form(Model, action: submit)` call is heard by the rules of the
  model's markers as `form` called on the model with the action alone; Core's
  `#Web.Form` rule rejects an action that does not take exactly the model
  (E2474). `call` is a
  CompilerCall: its written `name` (a CompilerName), its `args` in written
  order and its `receiver`, each a CompilerArg with its `label`, `type` (a
  Type; `_` when the argument's own check fails), `value`, the
  `function` it names, its `span`, the parts it is `written` with and its
  `expr`. `expr` is the argument's written expression as an ExprInfo tree:
  each node has a `kind` (`.Lambda`, `.Block`, `.Let`, `.Param`, `.Name`,
  `.Field`, `.Binary`, `.Unary`, `.Call`, `.Method`, `.Try`, a literal
  kind, `.Template`, `.List` or `.Other`), its `text` (the name, member,
  operator, literal or bound name), its `type` (`_` when the build does
  not know it), its `span` and its operands in `args`.
  `fn(u) { u.age >= 18 }` is a `.Lambda` over the `.Param` `u` and the
  `.Binary` `>=` of the `.Field` `age` and the `.Int` `18`, typed as the
  lambda's result; a lambda body of more than one expression is a `.Block`
  of its statements, each binding a `.Let` over its value. A String with
  holes is a `.Template` of its text runs (each a `.String`) and its holes'
  expressions, and `call()!` a `.Try` of `call()`. Each call
  in a FunctionInfo's `recorded` carries `loops`, the loops around it in
  its function's body, outermost first, each as the Type of the collection
  it walks (`_` for a range, counted or condition loop). A `check` or `lower`
  rule runs while the body around the call is still being checked, so
  `task_span` is always None on the call it hears and on the calls of a
  FunctionInfo that call carries; a settled hook reads it. An
  argument that names a declared
  function by its bare name, as `f.reflect()` resolves it, carries that
  function's FunctionInfo in `function`; any other argument's is None. A type
  name (`Checkout`) checks where a `Type` is expected and is heard as that
  `Type` value. `value` is the Dyn the
  argument's `encode()` returns when the build knows the argument (a
  literal, a module constant, also one that names another constant, or a
  struct, enum case or list literal of known parts): a Bool, an Int or
  fixed-width integer, a Float or F32, a Char or a String, a list of these,
  and a struct or enum whose Encode is the derived one with no codec option,
  its fields plain values and its cases without payload or with one value.
  A `Path{…}` literal has no Encode and is heard as the Text of its path, and
  a `Type` as the Text of the path it names (`"main.Checkout"`).
  Any other argument's `value` is None
  (an optional field, a byte list, a generic type, a written codec, a
  value only the run knows). An argument written as a String literal with
  at least one hole carries its parts in `written`, a
  `[CompilerWrittenPart]` in order: a `.Text{text}` for each run of text
  and a `.Hole{name, span}` for each hole, its `name` the hole's bare name
  or None for any other hole (`"/users/{id}"` is a Text and a Hole named
  `id`). Any other argument's `written` is None: a literal without holes,
  a constant, a local, a literal in parentheses. The call's `span` runs
  from its name to its last argument.
  `reject(finding, at: part)` ends the rule
  with a value whose type implements `Diagnostic`, raised at `part`'s span:
  the call, `call.name` or one argument, the call when `at:` is not written.
  An `.Error` finding rejects the call, and the rejection replaces the
  call's own errors; a `.Tidy` finding is a lint and a `.Report` finding
  reports nothing, and neither rejects the call. A call the rule lets
  through keeps its own checks. The calls one rule hears in a pass run as
  one batch, so a rule costs one evaluation per pass plus its body per
  call. Rules run with one meaning under `jet check`, `jet run` and
  `jet build` at every tier.
  `record(claim: text, rule: name, premises: list, payload: value, at: part)`
  ends the rule with evidence instead: what it proved about a call it lets
  through. `claim` is one short line, `rule` names the proof, `premises` are
  the facts it rests on, a `[String]` kept in the order given, and `payload`
  is any value with an `Encode` impl (E0905 otherwise). `at:` is the call,
  `call.name` or one argument, the call when it is not written. The compiler
  keeps one derivation record at that part, its producer the marker
  (`ecs.ScheduleCheck`), its payload canonical JSON: keys sorted, every
  number finite, at most 16 MiB (E0984). An editor's hover over the part shows
  `Known by ecs.ScheduleCheck · schedule · static derivation: 2 systems, 1
  wave`, and `jet explain main.on_tick --json` and `jet inspect semindex
  --json` print the record whole. A record is for reading only: it changes no
  type, no effect and no safety check. A marker of any package may record;
  `record` outside a `check` rule is E0962. A `check`
  whose signature differs is E0907, a second one E0105.
  A rule that pairs calls also declares
  `row: fn(self, call: CompilerCall) -> String? { … }` and takes the
  earlier call as `check: fn(self, call: CompilerCall, first:
  CompilerCall?)`. `row` names what a call adds to its table, or None for a
  call that adds nothing the build knows. A call's table is its receiver:
  one binding, a binding assigned from another, or one chain of calls; a
  function's calls have one table per body. `first` is the earliest call of
  the same table and row that always ran before this one, written earlier
  in the call's own block or a block around it, and None when no such call
  exists. A call one registering call makes in place of another (a marked
  method of a mounted value, or a convention file's page under
  `.routes(from:)`) is heard too, and its CompilerCall's `source` names the
  file it stands for; a written call's is None.
  `reject(finding, at: part, also: other, label: "…")` raises the finding
  at `part` with a second span `other` labeled `label`. A `row` without a
  three-parameter `check`, or a three-parameter `check` without `row`, is
  E0907; a second `row` is E0105. Core's HTTP and App route tables are one
  such rule: two routes of one table with one method and path shape are
  E2804, reported at the later one beside the earlier.
  A marker may also declare
  `lower: fn(self, call: CompilerCall) -> CompilerLowering? { … }`. At each
  direct call of a function the marker marks that its `check` lets
  through, `lower` answers None to keep the call as written, or a
  CompilerLowering: the `function` its own module declares and the `args`
  of the call that replaces it, each a `.Text`, `.Int` or `.Bool` literal
  or `.Written{expr}`, the part of the heard call an ExprInfo the rule read
  from `CompilerArg.expr` stands for. The replacement is checked in the
  call's place, as if written there, and runs at every tier. A
  `lower` whose signature differs is E0907, a second one E0105; a
  `function` the module does not declare, or a `.Written` expression that
  is no part of the call, is E0916.
  A function marked `#On(compiler.settled)` takes the `compiler.Round` and
  returns `[CompilerRejection]` (E0930 otherwise). Once the program checks
  with no errors, each such function of a loaded module (the package being
  compiled, a dependency package or a Core library they use) runs as
  compile-time code on the settled round, whose `functions` hold the
  FunctionInfo of every function and written method the program declares
  (its name, module, span, markers, `type_params` by name, effect rows,
  `calls` and `recorded` calls). `calls` holds a CompilerCall for each call
  the body makes and each function it names as a value, those in its lambdas
  and tasks included. The compiler keeps no argument facts for these, so a
  call in `calls` has only its `caller`, `callee`, `module`, `span`, `name`
  and `task_span`: its `args`, `type_args` and `loops` are always empty and
  its `receiver` and `source` always None, whatever the call was written
  with. Read those from `recorded`, which holds each call of a `#Recorded`
  function in full. On every call in the `calls`, `recorded` and `returns`
  of a function in the round, `task_span` is the body of the innermost
  `#Task` around the call, None outside every task. The `caller` and `callee` of a CompilerCall a hook
  or a marker's rule reads name a function by its FunctionInfo's `identity`
  (`main.double`, a method's `main.Point.norm`), so they compare. Each
  MarkerInfo names its `identity`, the module declaring the marker struct
  and the struct's name (`app.Job` for a written `#App.Job`), and
  each `reject(finding, at: part)` it returns is reported like a rule's,
  at `part`. In the hook, `at:` is required and `reject` makes the
  CompilerRejection value instead of ending the function. A hook reads the
  program; it does not change it. It may change the build options of the
  output being built through the round's `output` (packages-and-builds.md).
  `expand` runs at each site its `sites` names, and `target` is the record a
  derive reads there: a struct's or enum's TypeInfo, a field's FieldInfo, an
  enum case's CaseInfo, a method's MethodInfo, a function's FunctionInfo, an impl's
  TypeInfo, a code module's ModuleInfo (`name`, `identity`, `types`,
  `functions`, its written `markers` and its `comments`), the package's
  PackageInfo for a
  `.Package` marker, and a `.Block`'s text
  (Examples/Metaprogramming/Reflection/MarkerSites.jet). An `expand` body's
  `reject(finding)` raises the finding at the marker, and
  `reject(finding, at: part)` at the span of `part`, a reflected record of
  the target such as one of its fields' FieldInfo. A marker on the
  package record is a header line above `package.jet`'s first field
  (`#Stamp("package")`); it resolves in the entry
  module, is placed in `package.jet`, and what it generates joins the entry
  module (Examples/Metaprogramming/Reflection/PackageMarker). fn build's
  `b.program.packages()` holds one PackageInfo per package: its `name`,
  `identity` and `version`, the ModuleInfo of each of its file `modules`,
  all their `types` and `functions`, and its `settings`. Each SettingInfo
  names a declared setting, its `type` (a Type: the type's module-qualified
  `identity` and its printed `name`), its `default`, the value this build
  `selected`, and its `contributions`: one ContributionInfo per writer, least
  explicit first, with its `value`, its `source` (the SourceSpan of the
  manifest entry that writes it; a `build: fn` or `--set` writer's names no
  file and is empty), its
  `kind` (ContributionKind: `Declaration`, `Profile`, `Build` or
  `CommandLine`) and whether it is the `selected` writer. Every value is a
  PreparedValue of the setting's type: `.Int`, `.Float`, `.Bool`, `.Char`,
  `.String`, `.Enum` (a PreparedCase), `.List`, `.Struct` (a PreparedStruct)
  or `.Unit`, the cases of the compile-time value algebra. The build takes
  its settings from the built package alone, so any other package lists none
  (Examples/Metaprogramming/Reflection/PackageSettings).
  Comments, documentation and marker arguments stay distinct. A TypeInfo,
  FieldInfo, MethodInfo or FunctionInfo lists its declaration's
  `documentation`: the `///` lines written directly above it, read up past
  its markers, its `priv` and any other comment, until a blank line
  or other code. A ModuleInfo lists every comment written in its file as
  `comments`. Each is a CommentInfo: its `text` without the `//`, `///` or
  `/* */` and one space after the opening, its `span` (a SourceSpan: the
  module's source `file` and the byte offsets `start` and `end` into its
  text), and its `kind` (CommentKind: `Line`, `Block` or `Documentation`).
  The lexer finds comments, so a `//` inside a string or a marker argument
  is text
  (Examples/Metaprogramming/Reflection/CommentsAndDocs).
  `b.program.definitions()` lists every declaration with its DeclarationKind,
  its dotted `path` and the `scope` that holds it. The `path` of a type,
  function, method, trait or constant is its record's `identity`, and
  `traits()` and `constants()` list the TraitInfo and ConstantInfo a module
  declares, each with its `identity` and `scope`. A SettingInfo carries its
  `identity` and, as its `scope`, its package's identity; `complete()` says
  whether every body checked
  (Examples/Metaprogramming/Reflection/DeclarationFacts).
  The template's row is `Meta.Generate`, which `expand` may write as
  `-[Meta.Generate]>`; a read-only lint writes `-[]>` and may reject or warn
  but writes no declaration (E0775). Reading the program needs no effect,
  and any other row entry is E0774.
  The template holds the members it generates: on a type or impl site a
  `name: fn(…)` written directly in `expand` is a member of the marked
  type, with no nested `impl`, and on a function or block site it is a
  module item. A body-level `#if` expands only its chosen branch,
  and `#loop` writes its items once per value.
  A package marker reads its target, adds checked items and rejects code;
  only Jet's Prelude markers set the checking settings `scopes`,
  `inherits`, `resolution`, `owns_menu`, `companion`, `jumps` and
  `groupable`; in a package marker each is E0936 (`groupable` because the
  `Marker` trait does not declare it).
  A fixed named group instead is a field-less marker struct whose block sets
  `group: #[Inline, Scalar]`; it has at least two members and no parameters,
  and expands through the same
  argument, site and duplicate checks as its written members. A member whose
  Prelude row says `groupable: false` (the gates and refusals `#Raw`,
  `#Impure`, `#Nondeterministic`, `#Allow`, `#Scrub` and `#FX`), a negated
  member, an unregistered marker and another named group cannot be hidden
  inside it (E0400).
  Markers declared by the current module, or by another file of its package's
  namespace, may be bare; imported markers always
  name their local import alias in PascalCase, acronyms in caps, as in
  `#Web.Get(...)` through `use web: core.http.server`;
  a lowercase library part is E0087. A qualified marker that no imported
  module declares is E1023, one declared inside a `priv module` is E0605, and
  one whose import path reaches two declarations is E0086. Group members bind
  in the declaring module, not in whichever module applies the group. A public
  group cannot publish a private member.
