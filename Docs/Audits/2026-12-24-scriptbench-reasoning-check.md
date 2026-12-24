# ScriptBench reasoning check: hidden behaviours, Jet against its peers

Date: 2026-12-24. Programs: `Tools/Perf/Scriptbench/W01Hello` to `W15Sleep`,
`run.jet` against each `peer.*`, run by the peers `manifest.json` pins.

**Verdict: in all 15 programs the Jet source has fewer hidden behaviours than
every peer: 0 in Jet, 1 to 4 in each peer.** The margin is thin where a program
only prints (W01, W10, W12, W14, W15): there the one difference to Python, PHP,
Perl or bash is that another line of the process can change what `print` does.

## The rule

A hidden behaviour is something the program does, or fails to do, that its own
source doesn't show. Every construct of a source that has one is counted once
for that program, whether or not this input triggers it, and Jet is read by the
same rule. Five kinds count:

- **conversion**: a value changes type, or loses exactness, without a word;
- **failure**: something can fail and the program goes on as if it hadn't;
- **state**: a line means something else because of a mutable global of the
  process or the environment it was started in;
- **untyped**: data from outside, or a misspelt name, is used with no check of
  its type or its presence;
- **quoting**: text is read again as a command or an option.

Not counted, for any language: writing a value as text inside a `print` or a
format string; looking a program up in `PATH`; dynamic typing as such, where a
wrong value stops the program. node, bun and deno run one source and have one
column; deno stops on a lost print, so its count is one lower there and still
at least 1.

## Counts

| Program | Jet | Python | JavaScript | PHP | Perl | Ruby | Lua | bash |
|---|---|---|---|---|---|---|---|---|
| W01 | 0 | 1 | 2 | 1 | 1 | 2 | 2 | 1 |
| W02 | 0 | 2 | 2 | 1 | 3 | 4 | 4 | 3 |
| W03 | 0 | 2 | 3 | 2 | 3 | 3 | 3 | 2 |
| W04 | 0 | 2 | 3 | 3 | 2 | 2 | 3 | 3 |
| W05 | 0 | 2 | 4 | 3 | 3 | 4 | 3 | - |
| W06 | 0 | 3 | 3 | 2 | 4 | 3 | - | - |
| W07 | 0 | 1 | 3 | 2 | 3 | 3 | 4 | 3 |
| W08 | 0 | 2 | 3 | 3 | 2 | 4 | - | 3 |
| W09 | 0 | 1 | 4 | 3 | 2 | 3 | 4 | 4 |
| W10 | 0 | 1 | 2 | 1 | 1 | 2 | 3 | - |
| W11 | 0 | 2 | 3 | - | - | 4 | - | - |
| W12 | 0 | 1 | 2 | 1 | 2 | 2 | 2 | - |
| W13 | 0 | 2 | 2 | 3 | 1 | 2 | 3 | - |
| W14 | 0 | 1 | 3 | 2 | 2 | 2 | 3 | 2 |
| W15 | 0 | 1 | 2 | 1 | 1 | 2 | 3 | 2 |

`-` means the workload has no such peer.

Every peer counts at least 1: `print`, `console.log`, `echo` and `puts` write
through something any line of the process can replace (state). Node, bun, Ruby
and Lua also exit 0 when standard output takes nothing (failure).

## What else was counted

- W02 Python: os.walk passes over a folder it cannot read (failure).
- W02 Perl: `-s _` reads the last file test (state); find passes over a folder it cannot read (failure).
- W02 Ruby: Dir.glob passes over a folder it cannot read (failure); Dir.glob passes over dot files (failure).
- W02 Lua: the exit status of `find` is never read (failure); the command is one shell string (quoting).
- W02 bash: a failed `find` in `< <(…)` counts as an empty tree (failure); text to number in `$((…))` (conversion).
- W03 Python: `open` decodes by the environment's locale (state).
- W03 JavaScript: sums are doubles, exact only to 2^53 (conversion).
- W03 PHP: a failed fopen goes on (failure).
- W03 Perl: `$1` holds the last match of the program (state); text to number in `+=` (conversion).
- W03 Ruby: `to_i` makes 0 of any text (conversion).
- W03 Lua: integers wrap silently (conversion).
- W03 bash: awk adds text (conversion).
- W04 Python: `open` decodes by the environment's locale (state).
- W04 JavaScript: sums are doubles, exact only to 2^53 (conversion).
- W04 PHP: a failed fopen goes on (failure); a numeric word becomes an integer key (conversion).
- W04 Perl: sort hands its operands over in the globals `$a` and `$b` (state).
- W04 Lua: a missing or misspelt key reads nil (untyped).
- W04 bash: awk adds text (conversion); the counts are lines of text (untyped).
- W05 Python: `open` decodes by the environment's locale (state).
- W05 JavaScript: parseInt takes the number a text starts with (conversion); a missing field is undefined, then NaN (untyped).
- W05 PHP: a failed fopen goes on (failure); `(int)` makes 0 of any text (conversion).
- W05 Perl: text to number in `+=` and `*` (conversion); a missing field is undef, then 0 (untyped).
- W05 Ruby: `to_i` makes 0 of any text (conversion); a missing field is nil, then 0 (untyped).
- W05 Lua: integers wrap silently (conversion).
- W06 Python: `open` decodes by the environment's locale (state); the dataclass never checks its field types (untyped).
- W06 JavaScript: records have no shape (untyped).
- W06 PHP: records have no shape (untyped).
- W06 Perl: `local $/` changes every read below it (state); records have no shape (untyped); text to number in `+=` (conversion).
- W06 Ruby: the struct never checks its field types (untyped).
- W07 JavaScript: a program that is missing gives status null, no error (failure).
- W07 PHP: proc_open gives false, no exception (failure).
- W07 Perl: a program that is missing gives -1, no error (failure); no `use strict`: a misspelt name is a new global (state).
- W07 Ruby: a program that is missing gives nil, no error (failure).
- W07 Lua: a program that is missing gives nil, no error (failure); the command is one shell string (quoting).
- W07 bash: a program that is missing counts as one that said no (failure); text to number in `$((…))` (conversion).
- W08 Python: the request goes through the proxy the environment names (state).
- W08 JavaScript: an answer of 404 or 500 counts as a page (failure).
- W08 PHP: a failed request goes on (failure); strlen(false) is 0 (conversion).
- W08 Perl: the request goes through the proxy the environment names (state).
- W08 Ruby: the request goes through the proxy the environment names (state); an answer of 404 or 500 counts as a page (failure).
- W08 bash: the request goes through the proxy the environment names (state); text to number in `$((…))` (conversion).
- W09 JavaScript: `Number("")` is 0 (conversion); a missing option is undefined, then NaN (untyped).
- W09 PHP: `(int)` makes 0 of any text (conversion); an unknown option is taken (failure).
- W09 Perl: a missing option is undef, then 0 (untyped).
- W09 Ruby: a missing option is nil (untyped).
- W09 Lua: an unknown option is taken (failure); an option is a text or a Bool (untyped).
- W09 bash: a missing --a or --b is 0 (failure); text is evaluated in `$((…))` (conversion); echo eats a text such as `-n` (quoting).
- W10 Lua: number to text in `..` (conversion).
- W11 Python: the request goes through the proxy the environment names (state).
- W11 JavaScript: a slot never written stays empty (untyped).
- W11 Ruby: the request goes through the proxy the environment names (state); `rescue break` ends the worker on any error (failure).
- W12 Perl: no `use strict`: a misspelt name is a new global (state).
- W13 Python: `open` decodes by the environment's locale (state).
- W13 PHP: a failed fopen goes on (failure); a numeric line becomes an integer key (conversion).
- W13 Lua: a missing or misspelt key reads nil (untyped).
- W14 JavaScript: sums are doubles, exact only to 2^53 (conversion).
- W14 PHP: an integer that overflows becomes a float (conversion).
- W14 Perl: an integer that overflows becomes a float (conversion).
- W14 Lua: integers wrap silently (conversion).
- W14 bash: integers wrap silently (conversion).
- W15 Lua: the C declaration is a text nobody checks (untyped).
- W15 bash: a failed sleep goes on (failure).

## Why Jet counts 0

- **print**: no line of a program can change another line's `print`, except a
  `#Context(print: …)` block written around the call. When standard output
  takes nothing, the program ends with status 1 and says why (spec.md, "`print`
  returns no error").
- **failure**: opening, reading, parsing, starting a program and asking a
  server each give a result the source must answer; the programs that do so
  answer with `!!`.
  W08 checks each answer's status since this check: before it, a 404 counted as
  a page, as in the JavaScript and Ruby programs.
- **conversion**: `Int.parse("12abc")` is a failure, not 12; an `Int` past
  64 bits keeps its exact value (9223372036854775807 + 1 prints
  9223372036854775808 at O0 and O2); no operator turns text into a number.
- **untyped**: W06 decodes into `[Person]` and fails on a wrong type, and W05
  stops on a missing field. A misspelt name doesn't compile.
- **state**: `core.http` reads `http_proxy` as the peers' clients do. W08 and
  W11 name that right in their own first lines (`Env.Read` in `authority`), so
  the source shows it; the peers' sources don't.
- **quoting**: `process.cmd(["true"])` starts a program from a list, with no
  shell between. A program that is missing stops it ("spawn failed").

W04 now counts with `counts[word] += 1`: a missing entry starts at 0.

## How each claim was checked

The ones that decide the thin margins were run in the pinned peers and are
below; the rest is each language's documented behaviour, read off its source.

| Command | Prints |
|---|---|
| `python3 -c 'import builtins; builtins.print = lambda *a: None; print("hello")'` | nothing, status 0 |
| `perl -e '$\ = "X"; $, = "-"; print "a", "b"'` | `a-bX` |
| `php -r 'ob_start(fn($s) => ""); echo "hello\n";'` | nothing, status 0 |
| `bash -c 'echo() { :; }; echo hello'` | nothing, status 0 |
| `ruby -e '$stdout = File.open("/dev/null", "w"); puts "hello"'` | nothing, status 0 |
| `lua peer.lua > /dev/full` (W01; also ruby, node, bun) | status 0, the line is lost |
| `node -e 'console.log(Number.parseInt("12abc", 10))'` | `12` |
| `ruby -e 'p "x".to_i, nil.to_i'` | `0`, `0` |
| `php -r '$s["10"] = 1; var_dump(array_keys($s));'` | an integer key |
| `python3 -c 'import os; …os.walk("d")'` with an unreadable folder | the folder is passed over |
