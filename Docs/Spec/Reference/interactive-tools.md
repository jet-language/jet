# Interactive and semantic tools

This page is part of the [Jet language specification](../spec.md). It covers
the REPL, `jet inspect expand`, the semantic index and codemods, semantic
source import, the web development dashboard, the Canvas visual editor, the
public front-end toolkit, and the command registry. The language contract
itself stays in the specification; vocabulary is defined in
[Jet vocabulary](../vocabulary.md).

## REPL state, authority, and editing

The REPL retains accepted statement ASTs and live `CtValue`s between turns.
Lists, maps, options, results, structs, enums, and closures remain values rather
than being rebuilt from display text. Explicit binding annotations remain
available to `:type`.

Pure Core calls run directly. A REPL session follows the program model of
"Application authority": every effect is allowed, and `--deny` wins. A turn
that reaches an effect the session has not used before first prints the
notice on stderr naming the new effects, so the session's effect set never
widens silently. A turn that reaches a `--deny`ed effect stops with E1803
before host state changes, and a piped session that was refused exits
nonzero. Calls inside a written `#FX` boundary or effect row are checked
against it as ceilings. Filesystem access stays below the project
root descriptor opened at session start. Later components open descriptor-
relative without following symlinks; a platform that cannot enforce this
confinement fails closed.

Ambient random draws require `Rand`; an explicitly seeded `RNG` is input data.
REPL-owned `print` and `eprint` capture does not need an `IO` grant. Process
execution opens the canonical executable before authorization and launches that
exact descriptor. Stdin is closed unless a separately authorized stream
surface supplies it. The child starts in the verified project directory with an
empty environment; stdout and stderr are captured. Interrupts target the
process group, which the REPL kills and reaps after 30 seconds. Every accepted
input runs on the shared checked path; the REPL refuses no feature by name.

### Multiline input

In a raw-terminal `jet repl`, Enter submits when the parser accepts the current
item, statement, or expression. If parsing stops at the end of the buffer,
Enter inserts a newline and draws each continuation with `· `. Invalid input
that already contains a parser problem submits immediately so the compiler can
report it.

Escape followed by Enter always inserts a newline, even for a complete input.
Enter on an empty continuation line force-submits. The editor repaints the
logical buffer after insertion, deletion, history, or cursor movement and
restores the source cursor position. Cooked and non-TTY sessions use bracket
balance and the `...  ` prompt; they do not claim raw parser-aware editing.

### Machine output

`jet repl --json` (or the setting `repl.json`) reads lines without the banner,
prompt, or raw editor. Each submission answers with one `jet.status/v1` line,
action `repl`, whose `repl` object holds `input`, the recorded `turn` and its
`status` (`ok`, `error`, `interrupted`, or null when the submission recorded no
turn), and the turn's `stdout` and `stderr` text. The turn's problems are the
line's `jet.report/v4` reports, and either a problem or a failed turn makes
`ok` false. Output a session prints before its first submission, such as a
preloaded file's, comes first as one line whose `input` is null.

### Interrupts

Ctrl-C during raw REPL evaluation cancels the current turn and restores the
prompt within 100 ms for Jet-controlled work. The interpreter polls before
each instruction and around runtime calls. A blocking external call follows
its own cancellation behavior and the REPL warns while it waits.

Cancellation is transactional for session state: bindings, moves, and statement
history from the interrupted turn do not commit. Host effects already completed
cannot be undone, so the REPL reports that external effects were performed.
`:turns` records the turn as `interrupted`, and the normal rerun mechanism can
replay it. A second Ctrl-C while stopping exits the REPL. Outside evaluation,
Ctrl-C clears nonempty editor input and exits from an empty prompt.

### Run-time failures

A turn that stops at run time keeps the session's earlier bindings. The
statements the turn finished before the stop also stay, when they bind no
name and move no session binding; the rest of the turn does not commit. A
panic, a stack overflow, a signal or a Jet defect restarts the session
instead: nothing is replayed, and the REPL names the bindings it lost.

### Packages and saving

`use pkg#version` resolves as a script's inline dependency does. A package
no local copy holds is fetched once into the Hangar, and the session's lock
and copy live in the session's private directory. The session keeps the
exact version the import resolved to, and the package's effects join the
session's effects through the same notice as any other turn's.
`:save <file.jet>` writes the session as a script: its imports with those
exact versions, its items, and its accepted statements as the body of `run`.
A `^` binding no saved statement writes is saved as `:`.

### Semantic assistance and history

REPL documentation and completion, and LSP hover and completion
read the shared `jet-semindex` facts. A fact carries stable module/member
identity, kind, signature, summary, examples, provenance, and an optional
source span. Definitions, members, parameters, locals, imports, and aliases
retain identity, so equal spellings from different owners remain distinct.
Builtins use the same index. Command help adds search categories, flags, and
cross-links as presentation metadata.

A raw-terminal completion inserts a unique match. Multiple matches open a
selectable list: Up and Down select, Tab advances, Enter inserts, and Escape
closes. Cooked terminals and `NO_COLOR` use the same candidates with a textual
selection marker.

The REPL retains the latest 2,000 successful submissions between sessions.
Failed turns and meta-commands are not stored. History is at
`repl-history` in Jet's config home: `$XDG_CONFIG_HOME/jet` or `~/.config/jet`
on Linux, `~/.jet` on macOS and Windows. The file is owner-only, and so is the
directory when Jet creates it. Inputs are stored
losslessly, including multiline, effectful, and secret-bearing text; Jet cannot
identify every secret.

Config-path traversal rejects symlink or reparse components and keeps the opened
history directory as the authority for later reads, replacement, and erasure.
Writes and clear operations take a bounded cross-process lock, reread current
history, and atomically replace durable data where supported. Concurrent
sessions therefore merge successful submissions, and a stale session cannot
resurrect an entry removed by `:history clear`.

F3 opens interactive history search. `:history search <text>` is the textual
path, and `:history clear` erases the file. `JET_REPL_HISTORY=off` makes history
session-only; `JET_REPL_HISTORY_LIMIT=N` changes the retained bound. A corrupt
or incomplete final record is discarded while the valid prefix is preserved
with a warning. If private storage cannot be opened or written, the REPL warns
and continues with session-only history.

## `jet inspect expand`

`jet inspect expand` is the single transparency command for compiler-inferred
facts. It reads the ordinary checked bundle; it does not run a second
analysis.

```text
jet inspect expand <file.jet>
jet inspect expand --lens <lens> <file.jet>
jet inspect expand --lens source --marker <name> <file.jet>
jet inspect expand --lens inline --json <file.jet>
```

The registered lenses are `source`,
`inline`, `memory`, `web`, `effects`, `layout`, `origin`, `reflect`, `derive`,
`templates`, `callable-signature`, and `all`.

- `source`, the bare form's lens, prints each checked file whole as the
  compiler checks it, with what each marker made (wraps, generated items,
  derived members) inlined under a comment naming the marker, its role and
  where it was written. It prints no check record, so its text is the same
  every run, and writes the same text to the file's companion
  `.jet/expanded/<path>.expanded.jet` beside the entry. `--marker <name>`
  keeps only what one marker made, piece by piece, and writes no companion.
- `all` shows every other lens, one section each.
- `inline` reports `#Inline` and `#Inline(Always)` contracts and the inlining
  decisions lowering made for them.
- `memory` reports transitive `Mem.*` denial facts, including bounded
  `Mem.Alloc(above: N)` facts.
- `web` reports checked routes, actions, mounts, and policy.
- `effects` reports resolved function rows, direct effects, callees, and
  provenance. Every function is named by its dotted source path
  (`pricing.rates`, `Receipt.render`), and a Core callee by its Core path
  (`core.files.exists`), so a provenance path steps into a Core call the way it
  steps into a user call.
- `layout` reports target-aware size, alignment, stride, and field offsets when
  the compiler has a physical layout; absent optional facts retain their reason.
- `origin` reports typed `#Track` provenance from the checked `OriginInfo?`
  projection; it adds no runtime metadata channel.
- `reflect` reports, for each checked `reflect.of(x)` call, the type identity
  it retains and every stored field captured with it (name, type name and
  identity, nested fields included), read from the checked call's own
  arguments.
- `derive` reports behavior already attached to checked types and spans.
- `templates` reports checked `@loop` marker expansions, including `impl`,
  `#Test`, and `.measure` rows.
- `callable-signature` reports labels, local names, defaults, access modes,
  zones, types, variadics, effects, errors, returned-view provenance, identity,
  and policy chain.

The removed stored-reference field mechanism has no `refs` lens. Asking for it
is an unknown lens, not a compatibility path.

An unknown lens is E2941, lists the registered choices, and exits nonzero. A
missing lens or entry path is E2104. A source that fails the ordinary check
prints its normal diagnostics and exits nonzero. A clean program with no facts
for a requested lens exits successfully.

`--json` keeps the canonical semantic-index document and adds one `expand`
projection. The projection records the selection (`all` for `--lens all`),
lens name and summary, structured facts, and source locations where available.
The checked bundle and sema facts are shared with human output. Human output
of a lens other than `source` retains the stable `roles: effect` header and
grouped lens lines including `inline —`, `effects —`, `layout —`, and
`callable-signature —`. In JSON, a usage error starts with the
`jet.status/v1` envelope and an unknown lens carries `"code":"E2941"`.

Lenses live in one static registry in `Compiler/JetCLI/Source/CLI/Expand.jet`. A future ratified
projection adds a row rather than a new subcommand or mechanism-specific flag.

## Semantic index and codemods

`jet inspect semindex --json <file.jet>` emits the semantic-index document whose
current version, fact shape and version history
[Semantic index: current version and fact shape](semantic-index.md)
records:
definitions, references, call edges, effects, member facts, and typed package
and workspace-overlay facts. Member facts unify fields, variants, inline
methods, external inherent methods, trait methods, and trait requirements under
stable owner order. Resolved references carry definition identity; unresolved
or ambiguous references carry no target. Structural `expr`, `stmt`, `item`,
and written `type` boundaries support refactoring without spelling guesses.

`jet inspect semindex --audit <before.jet> <after.jet>` checks both revisions
of one program and prints the structural audit between their indexes: the
declarations `after.jet` added, removed, or changed the structural signature
of. A declaration is matched by its human identity (`fn:audit.score`), and it
changed when its `signature_id` did; moving it within the file, editing its
body or reformatting it changes nothing. Each list is sorted by identity.
Under `--json` the audit is the `audit` member (`before`, `after`, `added`,
`removed`, `changed`) of the `inspect.semindex` status line. A revision that
fails its check stops the command with that revision's report. A file's name
is part of its identities, so the two revisions are one module at two paths,
such as `base/main.jet` and `head/main.jet`.

`jet inspect semindex --blame <file.jet>` checks the file and names, for each
definition, the recorded semantic operation that gave it its meaning: the
first codemod or `jet fix` receipt under `.jet/codemods` that is bound to the
file's current or previous source hash and names the definition, through a
recorded target or a rename's new name. A hand edit records no operation, so
a definition no receipt names shows none, and a file edited by hand after its
last recorded operation no longer matches any receipt. Under `--json` the
report is the `blame` member (`file`, `definitions` with `stable_id`,
`identity`, `kind` and `operation`) of the `inspect.semindex` status line.

The registry exposes semantic projections through `semindex`, `output`, and
related inspect actions; it has no dossier route. Tools consume the checked
index and command/output schemas rather than reconstructing field mappings. LSP
scattered-method breadcrumbs are editor overlays with source links and do not
edit source.

The codemod commands use one replay engine:

```text
jet inspect codemod <plan.json> --dry-run
jet inspect codemod apply <plan.json> [--yes]
jet inspect codemod undo <log.json>
```

A missing `version` or `version: 1` is the semantic rename form:

```json
{"name":"RenameReport","entry":"main.jet","operation":"rename","from":"report","to":"summarize"}
```

Schema 2 is an ordered batch over typed Jet templates. `project` is relative to
the plan object. Each root is one `.jet` file or directory below `Examples/` or
`Tests/UI/`; absolute, parent, and symlink escapes fail. Rules are
`symbol_rename` or `ast_rewrite` over `expr`, `stmt`, `item`, or `type` nodes.
`$value` captures one subtree and `$values...` captures a list. Matching uses
compiler-owned AST boundaries and resolved definition anchors, not token
spelling.

Every rule declares its exact match count. Duplicate IDs, unknown fields,
ambiguous names, unused captures, unresolved replacement names, zero matches,
and overlapping edits fail before writes. Rule N+1 sees a compiler-reindexed
overlay containing rule N's output.

```json
{
  "version": 2,
  "name": "ReportV2",
  "project": "..",
  "roots": [
    {"path":"Examples/Tooling","validate":"clean"},
    {"path":"Tests/UI/report_type.jet","validate":"fixture"}
  ],
  "rules": [
    {"id":"rename","kind":"symbol_rename","from":{"name":"report","symbol_kind":"function"},"to":"summarize","matches":4},
    {"id":"call","kind":"ast_rewrite","node":"expr","match":"legacy_parse($input)","replace":"parse_int($input, base: 10)","matches":2}
  ],
  "snapshot_after": {"Tests/UI/report_type.jet":"migrations/report_type.after.stderr"}
}
```

Clean roots must finish without front-end errors. Fixture roots must reproduce
their paired `.stderr` exactly. An intentional snapshot change names a
non-symlink project file in `snapshot_after`; the engine verifies the compiler-
rendered result and includes the paired stderr in the same transaction. A
code-only fixture change is refused.

Dry-run holds the codemod lock through discovery, staged compilation,
validation, input rehash, and diff output, but writes no source, snapshot, log,
temporary file, or journal. Apply requires `--yes`. Same-directory temporary
files are fsynced, parent directories are fsynced, and a recovery journal wraps
each rename. Replacement reopens parents without following links and renames
relative to the checked handle. Unix uses an OS advisory lock; Windows uses a
delete-on-close exclusive file. Concurrent byte changes stop and preserve the
journal. Schema-2 logs contain byte-exact before/after images. Undo verifies
every after-hash before writing and uses the same journal protocol. Schema-1
inverse-edit logs remain readable. Unified dry-run output marks non-newline-
terminated sides explicitly.

## Semantic source import

`jet import LANG DIR` parses foreign constructs it can prove, emits ordinary
editable Jet, and records every other construct as a structured JT01xx omission
in `import-report.json`. Unsupported code is neither guessed nor silently
dropped.

The initial `py` subset covers annotated top-level functions over `int`,
`float`, `str`, `bool`, and `None`; straight-line local assignment, return,
calls, arithmetic/comparison/boolean expressions, and equality asserts.
Parameterless Python `test_` functions become Jet Test functions. Unsupported
imports, signatures, expressions, and nested control flow stay out of callable
Jet and appear in the omissions report with construct, reason, fix, source,
generated target, and migration status.

Dry-run prints the same plan without writing. A rerun is byte-idempotent.
`--update` uses the last generated baseline: untouched generated files advance,
owner-edited files remain when foreign source is unchanged, and simultaneous
edits conflict before any conflicted file is written. Directory walks are
deterministic and do not follow symlinks.

The fixed corpus under `Tests/Fixtures/SourceImport` and the
`Tests/Cases/SourceImport` cases run imported Jet against Python 3, compare oracle
output, pin generated bytes, prove a second import is byte-identical, and
prove that a three-way conflict writes no conflicted file. The language
boundary is published in the [migration tier map](migration-tier-map.md):
Python, Java, C#, TypeScript/JavaScript, and Go use the scalar-function subset;
C and C++ use the explicit binder-plus-overlay boundary. Foreign source remains
authoritative until each JT0101 omission is resolved.

## Web development dashboard

`jet dev <file.jet> --target web` exposes one status snapshot at
`/__jet_dev_status`. The terminal dashboard and browser corner strip render the
same status words, client count, build time, and diagnostic. Browser clients use
tab-scoped identities with a short polling lease, so the count represents live
tabs rather than transient HTTP connections.

In a TTY, a two-row header stays pinned above the scrolling log. `v` toggles
request and rebuild detail; `--verbose` starts with detail open. The scroll
region is installed only after raw input and its cleanup guard are active.
`NO_COLOR` uses a bracketed state word while retaining controls. Non-TTY output
is plain and append-only.
During a rebuild the browser dims the last good page. A failed build expands the
strip into an overlay with the verbatim front-end diagnostic while serving the
last good artifacts. Escape collapses the overlay without hiding error status;
the next clean build clears it and reloads. Failed polls and expired leases
produce a shared reconnecting state that overrides ready, building, and error
while retaining the last build time and diagnostic. A renewed lease reveals
that retained state, and recovery reloads even if a restarted server reuses a
previous numeric version.

Revisions are numbered: `/__jet_dev_version` serves the last accepted build.
The watcher takes its baseline before the first build, so a save made the
moment the server reports ready still rebuilds, and a save is compiled only
after its content stops changing (an in-place save that briefly reads empty is
not compiled as an empty file). While a build is in flight or rejected,
`/__jet_dev_status` reports `candidate`, the revision that build would publish.
A rejected build's diagnostic carries `diagnostic_revision` (that candidate),
and `accepted_revision` and `last_good_revision` equal the revision still
served. Recovery publishes the candidate. With `--json`, every watch-cycle build
emits one `jet.status/v1` record with action `dev.rebuild`, its `jet.report/v4`
diagnostics and the same revision fields.

## Canvas visual editor

The web development server serves Canvas at `/canvas`; its versioned JSON
endpoints are also available under `/__jet_canvas`. Canvas is a projection of
checked Jet source, not a graph asset. `/__jet_canvas/graph` emits
`jet.canvas.graph` schema v1 with one function graph per checked function,
deterministic source-order layout, structural nodes, typed pins, data and
fallible wires, inline pure expressions, source byte spans, and semantic-index
handles.

`POST /__jet_canvas/transaction` accepts `jet.canvas.edit` schema v1. A
transaction carries the current source revision; stale revisions fail with a
conflict. Supported edits include rename, inline expression edit, binding
promotion, call insertion, function/signature edits, trait implementation
creation, wire break/move, source replacement, structural rail insertion,
comment/collapse regions, action preview, and no-op/reprojection. Successful
writes go through `jet fmt`, re-check through the front end, replace ordinary
`.jet` source, and reproject.

The Code lens is read-only by default. `Edit Source` enables an explicit source
editor, and `Apply Source` sends a `replace_source` transaction through the
same format/check/reproject path. Canvas never writes a graph asset and never
owns a second parser or checker.

`POST /__jet_canvas/query` accepts read-only query schema v1 for find,
references, source-to-graph, rename preview, action palette, and Core catalog
browsing. `GET /canvas/core-catalog` exposes the read-only `core.*` catalog
from the canonical Core library reference. Entries carry
`canvas.catalog:core.read` authority and `writes:"none"`; browsing never claims
that a Core call ran.

`GET /canvas/proof` reports the selected revision's front-end check, Git text
state, local debug persistence, and command receipt status. Missing or stale
build/run receipts stay missing or stale; a graph projection is never proof
that code ran. Run opens the real `jet run <source>` authority card. The
whitelisted command endpoint runs only check, run, or build cards for the
current revision and records the receipt; build output requires confirmation.
The public field contract is pinned in
[`Reference/canvas-protocol.md`](canvas-protocol.md), and the AST
coverage ratchet in [`Reference/canvas-parity.md`](canvas-parity.md).
Unknown request fields are ignored by v1; unknown operations fail as edit
errors, and unknown future graph fields cannot carry hidden semantics.

## Public front-end toolkit

The compiler toolkit is a read-only value facade over the front end,
`core.compiler`; the public values are stable data, not AST handles or
mutable compiler state. It provides:

- `lex(source)`: token views with stable kinds, byte ranges, and
  line/column positions;
- `parse(source)`: the compiler's syntax tree and diagnostics;
- `check(tree)`: the checked program: diagnostics, syntax, and a
  semantic-index snapshot when checking succeeds;
- `source_map(source)`: the generated-to-source line map, as
  `jet inspect compiler source-map` prints it.

A compile-time `CompilerChecked` value retains source text, checked function and
effect facts, optional semantic-index data, syntax, and diagnostics. The
`inspect compiler` command exposes the same operations as deterministic JSON
with `schema_version: 1` and `api_version: 1`; its operations are `lex`,
`parse`, `check`, and `source-map`. `inspect facts` likewise renders the fact
query `core.compiler.query` (see [Compiler and package model APIs](packages-and-builds.md#compiler-and-package-model-apis)).
Runtime calls to `core.compiler` are E0956.

Diagnostics are value records with code, severity (`error` or `lint`),
message, why, fix, span, origin and fix_edits. A span is
`{file, start, end}`: `file` names the file the command read, or is "" for the
text the query was handed. A diagnostic with a source span carries an origin
naming the text it came from: `path` is the file's root-relative path, or none
for the text the query was handed, and `source_digest` is the SHA-256 of the
exact bytes checked. A diagnostic with no span carries no origin. `fix_edits`
lists every repair the compiler knows, each `{span, new_text, safety}` with
its safety grade (formatting, behavior-preserving, api-changing,
target-changing or needs-review) and its own file in `span.file`. `jet
inspect compiler lex|parse|check` prints these records through the one writer
that also writes the first members of each `jet.report/v4` report. The value
records carry
their own `schema_version`, 3 since `fix_edits` was added. A `check` resolves the
handed text's imports among the sources the calling compile holds under its
root (`jet inspect compiler check <file>`: the sources `jet check <file>`
holds); it never rereads them from disk. Semantic facts reuse the existing
index schema: the `semantic_index` that `check` returns carries the
semantic-index `schema_version` ([Reference/semantic-index.md](semantic-index.md)), not the
envelope's 1. The API does not return
`Program`, `Item`, `Expr`, `Token`, mutable caches, parser state, or sema
internals, and modified syntax cannot be fed back into compilation.

A `check` with an error keeps its diagnostics and has no `semantic_index`.
When the error stops the check before its program is checked (an import that
does not resolve, for one), the result also lists no `functions` or
`effects`: nothing was checked, so no fact is read from the syntax alone. Jet
code and `jet inspect compiler check` read that one value.

## Command registry

The command registry is the one source for dispatch, help, manual pages,
completion, and typo suggestions. Daily commands such as `jet run`, `jet build`,
`jet test`, `jet fmt`, and `jet search` remain flat. Registry actions such as
`publish`, `login`, `keygen`, `key`, `yank`, and `vendor` use `jet registry`. Inspection
actions use `jet inspect`; among them are `semindex`, `output`, `expand`,
`schema`, `codemod`, `compiler`, `graph`, and `outdated`. A bare moved word is
E2101 and names its canonical route; it is not a compatibility alias. The
registry source is `Compiler/JetFoundation/Source/Registry/CLICommands.jet` and the runtime
dispatch is in `Compiler/JetCLI/Source/CLI/`.

### Command schemas and completions

Each compiled program carries a versioned `JetCommandSchema` in its artifact:
`.jet_command` in ELF, `.jetcmd` in PE, `__jetcmd` in Mach-O, and
`jet.command` in Wasm. Universal Mach-O slices each carry the record. The
record is part of artifact identity and is emitted before caching, packaging,
or signing. Readers use bounded section offsets and lengths; missing,
malformed, duplicate, unsupported-version, or disagreeing records fail closed.
External discovery opens one regular file and reads at most 512 MiB plus one
byte without executing it.

The external completion form is
`jet self completions <bash|zsh|fish|powershell> [--for PROGRAM]`. Without
`--for`, Jet's own completions are unchanged. With it, the reader uses only the
checked schema: root help, shared flags, command words, and the selected
command's local flags. It does not query application values and registers the
executable basename, rejecting control characters. A plain `run: fn()` still
has a valid built-in-only schema. Metadata failures are E2103.
