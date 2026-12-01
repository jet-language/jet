# Environment variables

This page describes the environment variables that configure Jet tools,
generated Jet programs, and repository verification. It is for users writing
reproducible automation and maintainers passing explicit state to child
processes. Command-line flags remain the normal user interface. Every variable
has one row in
[`EnvironmentVariables.jet`](../../../Compiler/JetFoundation/Source/Registry/EnvironmentVariables.jet)
(`JET_ENVIRONMENT_VARIABLES`): its name, its section (User, Maintainer or
Internal), the file that reads it, the value it accepts and its effect. That
registry is the list; this page does not copy it. `jet env vars --all` shows
every registered variable set in the current environment, with secrets
redacted. `Compiler/Toolchain/EnvironmentRows.jet` generates from the
registry the names the readers spell a variable by: one `ENV_<VARIABLE>`
constant per row in the `jet_environment_names` package
([`Compiler/JetEnvironmentNames`](../../../Compiler/JetEnvironmentNames/package.jet)),
which `jet build Compiler` rewrites, and one `env_name_<variable>()` accessor
per row for the runtime
([`EnvironmentNames.jet`](../../../Compiler/JetRuntime/Source/EnvironmentNames.jet)),
which its `--write` rewrites after a registry edit.
[`Tests/Guards/environment_variables.jet`](../../../Tests/Guards/environment_variables.jet)
fails on a `JET_*` variable the compiler names with no row, and on a generated
file that differs from the registry. The effect surface is
[`EffectsSurface.jet`](../../../Compiler/JetFoundation/Data/Syntax/EffectsSurface.jet),
and the verification defaults are in
[`Tools/Agent/VerifyFull.jet`](../../../Tools/Agent/VerifyFull.jet).
Vocabulary: [Jet vocabulary](../vocabulary.md).

## Naming convention

Public Jet controls use `JET_<AREA>_<SETTING>` in uppercase ASCII with words
separated by underscores. A boolean uses `1` unless its row names another
value. Paths are native filesystem paths. Variables labeled **internal** are
compiler-to-child transport or fault-injection hooks: users must not set them,
and they carry no compatibility promise. Tests should use a public control when
one exists instead of adding another spelling for the same job.

## User and automation controls

The registry's `.User` rows are the variables a user or automation sets.

## Compiler controls

Each compiler control is one flag, one setting and one variable, spelled once
in [`CLIControls.jet`](../../../Compiler/JetFoundation/Source/Registry/CLIControls.jet).
Its value is its default, then the command settings
(`<command>.<name>`, such as `build.keep_going`, in the user settings file or
the package's `commands:` block, as the CLI reference's "Remembered flags"
section says), then its variable, then its
flag typed on the command line: each replaces the one before. A relative path
in a settings file is under that file's directory. A repeated flag
adds its values within the one place that wins. A boolean variable is on with
`1` or `true` and off with any other value; a boolean flag is on bare
(`--trace`) and off with its `--no-` form (`--no-trace`), and a flag's value is
always the next word (`--trace-file out.json`), never joined with `=`. A
control and the value flag of it (`--trace` and `--trace-file`) are one
setting: one place that sets it two ways (`--no-trace --trace-file out.json`,
or `JET_TRACE=0` with `JET_TRACE_FILE`) is refused with E2104. A list variable
separates its values with commas. `jet env vars` lists every control with its
value and the source that set it, and `jet env vars --command build -- --trace`
shows them as that command line would see them; `--json` writes them as the `env.vars` status
object. A URL's user and password never appear in that list.

| Flag | Variable | Commands | Accepted value | Effect |
| --- | --- | --- | --- | --- |
| `--[no-]keep-going` | `JET_KEEP_GOING` | build, run, check, test, emit | boolean | Goes on past the first failure through every phase, and reports every failure (on by default; pass `--no-keep-going` or set `<command>.keep_going = false` to stop at the first failing phase). |
| `--keep-going-report PATH` | `JET_KEEP_GOING_REPORT` | build, run, check, test, emit | path | Writes the `--keep-going` failure census, one TSV row per failure, to PATH. |
| `--keep-going-skip ITEM` | `JET_KEEP_GOING_SKIP` | build, run, check, test, emit | list | Leaves ITEM out of the `--keep-going` collector. |
| `--[no-]trace` | `JET_TRACE` | build, run, check, test, emit | boolean | Streams the compiler's phases and progress to stderr; `--no-trace` streams nothing. |
| `--trace-file FILE` | `JET_TRACE_FILE` | build, run, check, test, emit | path | Streams the compiler trace to FILE instead of stderr (each `%p` in it this process's id; `-` is stderr). |
| `--trace-detail DETAIL` | `JET_TRACE_DETAIL` | build, run, check, test, emit | `phases` or `functions` | Says what the trace shows: the phases, or each function as well. |
| `--[no-]phase-counters` | `JET_PHASE_COUNTERS` | build, run, check, test, emit | boolean | Also prints each trace counter on stderr. |
| `--opt-dump FUNCTION` | `JET_OPT_DUMP` | build, run, test, inspect decisions | list of function names | Prints the slot IR of each named function before and after the optimizer's passes, at O0 (the inline Int facts only), O1 and O2. |
| `--opt-disable PASS` | `JET_OPT_DISABLE` | build, run, test, inspect decisions | list of optimizer pass names | Skips the named optimizer passes; any other name is refused with the list of passes. |
| `--[no-]opt-verify` | `JET_OPT_VERIFY` | build, run, test, inspect decisions | boolean | Checks each function with IR Lint after every optimizer pass. |
| `--[no-]opt-ssa-stress` | `JET_OPT_SSA_STRESS` | build, run, test, inspect decisions | boolean | Moves every SSA value out of SSA through a fresh slot. |
| `--memory-ledger PATH` | `JET_MEMORY_LEDGER` | audit memory, fix memory | path | Reads the memory ledger at PATH. |

## Maintainer and CI controls

The registry's `.Maintainer` rows are the variables a maintainer or CI run
sets.

Golden stdout remains exact except for probes whose subject is a real host
observation. `foundations/realtime` checks the callback request, cancellation,
completed-frame accounting, and missed-deadline/jitter aggregate invariants.
`foundations/text` keeps every non-timing byte exact and parses only the two
non-negative `elapsed_ms` observations. Their expected files retain stdout
from successful real executions; they do not substitute invented timings or
normalize arbitrary numbers.

The capabilities foundation golden builds its guest Component from canonical
Jet source with the test's compiler before running the host. Its repository-
relative authority root and guest paths are mirrored under disk-backed scratch;
no checkout build artifact or precompiled canned guest can satisfy this probe.
Missing or failed sandbox tools are reported as fixture-build failures, never
as a successful skipped capability boundary.

## Internal transport and test hooks

The registry's `.Internal` rows are compiler-to-child transport, test-kit
isolation and fault-injection hooks. They have rows so a repository search
does not make them look like undocumented user controls. A name ending in `*`
is a family: every variable starting with the text before it.

The test kit starts every case child with `HOME`, `JET_HOME`, and the
`XDG_CONFIG_HOME`, `XDG_CACHE_HOME`, `XDG_DATA_HOME`, and `XDG_STATE_HOME`
roots under that case's scratch directory. A child whose `HOME` would be the
invoking user's home, or whose `JET_HOME` would be that user's `~/.jet`, is
not started and its row is `REFUSED`, so a suite run never reads or writes the
user's `~/.jet`, configuration, or caches.

Do not build scripts against internal variables. Their names and values may
change with the implementation; use a documented command-line flag or public
control instead.
