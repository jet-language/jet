# Typed program input and outputs

This reference documents `#CLI` program entry schemas, field mapping, commands,
and `Output` declarations alongside
[the language specification](../spec.md).

A program states its command input and its outputs as checked Jet values.
The `jet` command registry itself is described in
[Interactive and semantic tools](interactive-tools.md#command-registry).

## Typed entry signatures

A typed entry's resolved parameter type is its CLI specification; no separate
flag DSL is required. Plain `run: fn()` is the zero-input entry. A program opts
into typed input with one parameter whose type is a `#CLI` struct:

```jet
#CLI
ServeArgs: struct {
    #[Doc("port to listen on"), Arg(env: "PORT")] port: Int{3000},
    #Arg(short: "v") verbose: Bool,
    config: String?,
}

run: fn(args: ServeArgs) {
    print("127.0.0.1:{args.port} verbose={args.verbose} config={args.config ?? "default"}")
}
```

`#CLI` is a sibling derive of `#Codable`. `#Doc` on a struct describes the
program, on a field describes its option, and on a callable member describes
its command. Descriptions preserve embedded line breaks. `#Arg(flag_only:,
short:, env:, secret:, multiline:)` is the one command-input field marker. `#CLI(Standard)` additionally registers
`--verbose`/`-v`, `--quiet`/`-q`, `--color auto|always|never`, and `--version`.
Plain `#CLI` always registers `--help`.

`run` is the reserved program entry name. A typed `run: fn(args: T)` is an
explicit request for command input; a `main` function has no entry meaning.
Raw argument access remains explicit through `core.process.args()`. An
`Output.Executable` entry uses the same contract. There is no variadic typed
entry. An App-returning typed entry decodes the one argument, calls `run(args)`,
and serves the returned App; it does not change the CLI schema.

## Field mapping

Each supported `#CLI` field maps to exactly one long flag. Required scalar
fields also fill bare positional values in declaration order unless
`#Arg(flag_only: true)` opts that field out. Named input wins over a positional value. The supported
shapes are:

| Field shape | Named form | Bare form | Missing value |
| --- | --- | --- | --- |
| `Bool` | `--name` | none | `false` |
| `T?` for a supported scalar | `--name VALUE` | none | `None` |
| scalar with `{expr}` | `--name VALUE` | none | `expr` |
| required scalar with `#Arg(flag_only: true)` | `--name VALUE` | rejected | runtime `core.args` error |
| other supported scalar | `--name VALUE` | declaration-order positional | runtime `core.args` error |

Supported scalar types are `Int`, including inline ranges, `Float`, `Bool`,
`String`, and `Path`. A map, closure, list, or nested `#CLI` struct is E1305.
Field names convert underscores to dashes. Every field accepts its named form.
`#Arg(flag_only: true)` on a bool, optional, or defaulted field is E1309. Declaration order is
part of the command interface and is represented in the checked `CLISchema`.
A field named `help` collides with generated `--help` and is E1306.

`#Arg(short: "n")` adds `-n` to the long form and must be one unique ASCII
letter. `#Arg(env: "PORT")` is read only when command input is absent. The
precedence is command input, then environment, then field default. Invalid or
duplicate short names are E1318; `#Arg` outside a `#CLI` struct and
`env:` on a presence-only bool are E1319. Nested `#CLI` structs are deliberately not
supported in this contract; grouped prefix decoding would require its own
shape and diagnostics.

A parse that only lacks inputs (a missing required input, or a program with
commands run without one) asks for them on guided pages when a person can
answer (`core.term.guided_mode`): the command, then the root inputs and the
command's own that the command line left out, each starting at its
environment value or default and labeled with its `#Doc`. The answers become
command-line words for the same parse, so a guided run accepts exactly what
the command line would, and no command runs before the entry dispatches.
The generated `T.merge(parsed, settings)` reads those words too, so only the
inputs the printed `next time:` command line gives override `settings`.
`#Arg(secret: true)` shows a `String`, `Path`, `String?` or `Path?` field's
text masked and `#Arg(multiline: true)` lets it take line breaks; either on
another field is E1319. With no terminal, in CI, or with piped standard input
nothing is asked, and the missing input is the ordinary refusal.

A `#CLI` struct with `#Check` rules is validated after every parse: a value
that breaks a rule is refused (exit status 2) with one line per failing rule,
at its field's `--flag` or, for a rule over several fields, at `arguments`.
`args.decode<T>()` and the generated `T.merge(parsed, settings)` return those
failures as `[FieldError]`s instead.

## Program commands and Output

One `#CLI` program struct owns root flags. The same root flags are legal before
or after a command. Callable members are commands; a method receives a
read-only `self` containing parsed shared fields. A binding `name = function`
can bind an existing function whose first parameter is the program struct. The
member name is lowercased for the command word, and `#Doc` supplies its summary.
Callable members are behavior, not data: they are not serialized or exposed as
positional fields. A callable member on a `#Codable` struct is E1346. Invalid
bindings, parameters, mutable receivers, duplicate command words, and
root-command collisions use E1345, E1347, and E1344 as applicable. A program
with commands and no command token prints root help; an unknown command is an
error.

An `Output` is a closed sum with `Library`, `Executable`, `Service`, `Check`,
`Environment`, `Image`, `Bundle`, `System`, and `Fleet`. Every value has a
text `name:`. Executable, Service, and Check also have an `entry:` reference.
The reference follows normal scope, import, visibility, rename, and editor
navigation rules; it is never a string lookup and a lock cannot rescue a stale
reference:

```jet
CLI: Output.Executable{name: "todo", entry: launch}
API: Output.Service{name: "todo-api", entry: serve}
RELEASE: Output.Check{name: "release", entry: verify_release}

launch: fn() {}
serve: fn() {}
verify_release: fn() {}
```

An Executable takes zero or one supported typed CLI parameter; a Service or
Check takes no parameters. Each returns `Unit` or `Unit ?`. Sema resolves and
validates the reference before the IR is built and publishes its definition
and effect row to semantic tooling. Each `Output.Check` runs after the test
batch with fresh module state (after the test harness resets mutable module
globals, `Shared{…}` holders, and `#Memo` caches), verifying persisted outputs
such as files written by the tests rather than mutated in-memory globals.
With no explicit selection, a `run: fn` wins; otherwise one compatible
Executable is selected. Multiple candidates are E1321 with a sorted list.

Code generation and the hand-written `core.args` `ArgsSpec` builder, whose
schema may be assembled at run time, parse through the one `core.args`
parser; typed CLI is a checked layer on it, not a second implementation. A
builder command, and every command below it, inherits its parent's inputs.
Runtime bad-flag messages remain the `core.args` voice. Compile-time shape
diagnostics include E1305, E1306, E1308, E1309, and E1344–E1347.

