# Packages and programmable builds

This page is part of the [Jet language specification](../spec.md). It covers
toolchain pins, package identity and manifest checks, sandboxed WASM packages,
and programmable builds. The language contract itself stays in the
specification; vocabulary is defined in [Jet vocabulary](../vocabulary.md).

## Toolchain pins and source channels

The top-level `jet:` field pins the Jet compiler channel used for a package:

```jet
name: "wordstats"
version: "0.3.1"
jet: "a0.0"
```

A pin is in Jet's own version spelling, `a0.0.N` (the leading letter is the
release stage, `a` for alpha): an `aMAJOR.MINOR` series such as `a0.0`, an exact
`aMAJOR.MINOR.PATCH` such as `a0.0.43`, or a named channel such as `main`,
`stable`, or `nightly`. Comparison and wildcard forms such as `>=a0.0.43` remain
minimum-version constraints and are not channel pins. A malformed channel pin,
including an unstaged `0.4`, is E1249. If `jet:` is absent, the running
compiler is used without a fetch.

The resolved exact version is recorded in `.jet/lock` as a `[[toolchain]]`
record containing channel, version, and envelope. `jet update jet [<channel>]`
is the only operation that moves that pin; ordinary runs read the lock. A
compiler from another series realizes the pinned compiler as a prebuilt object
and re-executes it. It never source-builds a compiler for this dispatch. A
platform cache miss is E1251. Under `--offline` or CI, an unlocked channel is
E1250. `jet self toolchain` reports the selected pin and lock facts, while
`jet self update` updates a signed toolchain installation. `jet init` writes a
pin for the running channel when creating a package. This compiler pin is
separate from the native build toolchain used to compile a `#Import rust`
bridge crate.

Source references may carry `#latest`, `#main`, or a major-series selector such
as `#v0.x`. A missing marker is pinned; `#latest` moves only through the
package-manager update operation; `#auto` opts into automatic movement. The
lock records the exact resolved source:

```text
rustc@nixpkgs
jq@nixpkgs#latest
omp@releases#auto
```

```toml
[[source_channel]]
name = "default"
channel = "latest"
exact = "acme/tool@github#v1.2.0"
```

`jetpack update [<source>]` is the operation that moves a source-channel
record. Neither it nor an automatic refresh rewrites the source declaration:
the lock is the one home of the exact version.
`jetpack outdated` compares lock facts with channel metadata without writing;
each row names the locked exact version, and a row whose metadata lookup fails
says `unknown`, never `current`. `jet build`, `jet run`, the environment view,
and `jet dev` read the exact lock entry; an unlocked channel is E1271,
including in CI and `--offline` mode.

### Package identity

The canonical Package identity consists of top-level `name:`, `version:`, and
`jet:` entries. A frozen-forward identity reader extracts those simple,
trimmed values before parsing the rest of the manifest. Unknown surrounding
keys and nested blocks are ignored by that identity reader so a later manifest
feature cannot prevent toolchain dispatch. The full manifest parser still
validates the complete manifest vocabulary; identity stays at the top level,
not inside a wrapper.

### Manifest import boundaries

A manifest can narrow the declaring package's resolved import graph:

```text
boundaries: {
    deny: [{ from: "app.ui", to: "app.db" }]
}
```

`from` and `to` are quoted exact module names or names with one trailing `*`
subtree wildcard. A matching denial is E0619; a rule that matches no loaded edge
is the non-blocking L0619 warning. With no `boundaries` key, ordinary import
behavior remains. Checked edges enter the `Structure.ImportEdge` and GateLedger
facts, while manifest policy is erased before native, interpreter, and web
lowering.

### Package layers

Any `package.jet` may order its modules (and, for a multi-package workspace or
entry package, its loaded dependency packages) into named layers, top layer
first:

```text
layers: [ui, app, domain, storage]
```

Each list entry is either a single module/package name (bare identifier or
quoted string, defining a layer with the same name) or a grouped entry mapping
a layer name to a list of module or package prefixes:

```text
layers: [
    services: ["core.http", "core.web"],
    system: ["core.files", "core.net"],
    data: ["core.text", "core.collections"],
    prelude: ["core.prelude", "core.mem", "core.sync"],
]
```

A listed name covers the modules under it (`storage` covers `storage.repo`;
`core.net` covers `core.net.tls`). The longest listed name decides a module's
layer; each layer name and each module name appears at most once. Unlisted
modules (such as an application entry point or an external dependency) are
unconstrained. In a multi-package workspace, the workspace root's `package.jet`
is the single source of truth: member packages listed in `members:` inherit the
workspace's `layers:` table automatically when they declare no `layers:` of
their own.

An import from a module in layer `L` may only target a module in layer `L` or a
lower (later) layer. An import pointing to a higher (earlier) layer is refused
with E0646 (`Jet.ImportPointsUpALayer`) at the `use`, naming both modules and
both layers. `jet check` reports every layer violation in a package in one pass.
Dedicated test files (under `Tests/` or `tests/`, named `test.jet` /
`*_test.jet` / `*Test.jet`, or containing only `#Test` items) are exempt so
tests can exercise code across layers; production modules with inline `#Test`
blocks remain subject to layer rules. Lower layers invoke higher-layer
behavior by defining a trait or function type in the lower layer and receiving
an implementation from above (dependency inversion). Checked layer edges enter
`Structure.ImportEdge` facts and have no runtime representation. See
`Examples/Modules/Packages/LayerRules/package.jet` and
`Examples/Modules/Packages/LayerRules.out`.

### Core layers

`Core/package.jet` uses the same top-first `layers:` list and the same driver
layer checker (`PackageLayers.jet`) to order Core's own modules:

```text
layers: [
    services: ["core.http", "core.web"],
    system: ["core.files", "core.net"],
    data: ["core.text", "core.collections"],
    prelude: ["core.prelude", "core.mem", "core.sync"],
]
```

In addition to import edges, `jet check Core` loads `Core/package.jet` through
the standard manifest loader and scans every `core.<area>` path written in Core
sources — in a `use`, in code, or in a private part of a higher area's module —
reporting each upward reference where it is written (E1012). Comments and
quoted text name nothing. Such a name still binds, so the check goes on and
reports Core's body errors as well.

### Data names

A package names the style its data is written in once, instead of on every
type:

```text
naming: { json: .Camel, db: .Snake }
```

A key is `json`, `cbor`, `csv`, `toml`, `yaml`, `xml` or `db`, named once; its
value is a `NamingCase`, as in `#Rename(.Camel)`. It applies to the fields and
enum cases of every type the package declares: `user_id` is written `userId`,
`FreeTier` `freeTier`. An acronym is written like any other word. The strongest
name wins: a field's or case's own `#Rename("…")`, then its type's
`#Rename(.Style)`, then the package's `naming:`, then the default for that place.
Data keys keep the Jet name as written. SQL columns use lowercase words joined
by underscores, without pluralization.
Flags (`--user-id`) and environment variables (`USER_ID`) keep their own fixed
styles. `jet inspect shapes` prints every outside name of a type.

### Permission purposes

An app package says why it asks for each device permission (`app.ask`):

```text
purposes: {
    camera: "Attach photos to tasks.",
    location: "Tag each task with where it was done.",
}
```

A key is `camera`, `location` or `notifications`, the cases of
`app.Permission`, named once; its value is non-empty quoted text, which the
system shows when it asks the person. Another key, an unquoted or empty value,
or a key named twice is a manifest error. `jet check` reports each `app.ask`
whose permission has no line at its argument (E-APP-PERMISSION-PURPOSE): a
literal permission needs its own line, and one chosen at run time needs a line
for every permission.

## Core version pin

Core is a versioned package that ships inside the toolchain as one
release-signed bundle. It is not a package graph node: it never appears in
`deps`, in a `[[package]]` lock record, or in dependency resolution. The
optional top-level `core:` field of the root `package.jet` pins its version:

```jet
name: "wordstats"
version: "0.3.1"
core: "0.0.1"
```

The value is an exact `major.minor.patch` version; any other value is E1215.
Only the root manifest's `core:` selects Core; a dependency's `core:` field is
ignored. A toolchain whose Core has another version refuses the project's
`run`, `build`, `test`, `check`, `fill`, and `jobs` with E1365; pin a `jet:`
toolchain that ships the wanted Core. With no `core:` field the project uses
the running toolchain's Core.

A build of a project that has a lock records the Core it built against in a
`[core]` section beside the package records: the Core `version`, the
`bundle` that shipped it (`jet-<toolchain version>`, or `tree` for a toolchain
source tree's Core), and the bundle's `digest`, a SHA-256 over its manifest,
sources, and assets:

```toml
[core]
version = "0.0.1"
bundle = "jet-a0.0.46"
digest = "sha256:…"
```

A `--locked` build refuses a Core other than the locked one with E1365.
`jet inspect structure --core` names the Core package (`Package: core 0.0.1
(<bundle>, <digest>)`; `core.package` in `--json`).

## Sandbox packages

A native host loads an isolated `wasm32` Component Model guest and calls its
named exports across the Component boundary without a `#Raw` gate. This
application-sandbox world is distinct from PATH helpers and from the
compiler-extension world. Compiling Jet source directly into a `.jetmod`
sandbox guest is tracked on `#7092`; today a host loads a supplied `.wat` or
Component artifact directly.

A host grants an explicit `Authority` policy and releases the typed plugin
handle with `close(handle)` (or on scope exit), as in
[`Examples/Modules/Packages/SandboxMathKit/run.jet`](../../../Examples/Modules/Packages/SandboxMathKit/run.jet):

```jet ignore
use plugin: core.plugin

run: fn() {
    policy: Authority.from_rights([`FS.Read(".")`])
    mathkit: plugin.load("MathKit.wat", policy)
    area: mathkit.scale(6.0, 7.0) !! panic("scale failed")
    print("scale(6, 7) = {area}")
    close(mathkit)
}
```

`plugin.load(path, authority)` exposes only its Component's named exports. Sema checks
parameter and result contracts before code generation. There is no dynamic
export lookup or missing-export fallback. Each parameter and the result of an
export is `Int`, `Float`, `Bool`, or `Text`, mixed freely across positions, or
a recursively closed `#Codable` record, list, `Option`, or `Result` of those
(E1260). A result may also be a Component tuple of those scalars, such as
`tuple<s64, s64>`; the host reads it from the export's return area as the Jet
tuple `{part0: Int, part1: Int}`, the member `partN` holding the field at
position N. A
sandbox export must return a value; fixed widths, maps, tuple parameters,
unions, handles, and generic applications do not cross the Component boundary.
The `Examples/Modules/Packages/SandboxMathKit` golden exercises `Bool` results, UTF-8 text
round trips including a non-ASCII name, `close(mathkit)`, reload, and close after failure;
every named export the host uses comes from the guest Component it loads.

The path is a literal. The compiler reads a relative path under the package
root, takes the guest's interface from that Component on every compile, and
builds the guest into the host; no cached snapshot stands in for the
Component. At load the
host reads the same path from its working directory, so it runs from the
package root. The loader reads the component under explicit resource-scoped
`FS.Read` authority, checks that it matches the built guest, and preflights
every declared WIT import. Each import's right must be declared in the loading
package's `authority.needs` and held by the narrowed host authority before
linking or instantiation. Otherwise the load fails as `PluginError.Denied`
with export `load`, which every export call reports, and no guest code runs,
on every tier. The loading package is the entry package whose root the
artifact path is read under; a package with no `needs` loads only import-free
components. Unknown, wrong-shape, or missing imports fail closed before guest
code runs too. A guest with no declared imports has an explicit empty
authority set, never an ambient fallback. The host runs only `FS.Read`
imports (`read`, which returns a file's Text): an import whose right the
authority admits but the host has no adapter for, such as a `connect` that
would resolve a name, fails the load as `Guest` with export `load` before
guest code runs. Registered imports re-check
the same typed decision at the call edge and retain resource scope: a `read`
opens only below a granted `FS.Read` root, never follows a symlink, does not
wait on a named pipe or device, and reads only a regular file. Failure is a
clean `Err`, not a host crash. Guest-local `Mem` effects support Component text
ABI values but do not grant host authority.
The narrowed authority crosses the host boundary as its wire text (the sorted
rights, one per line). The compiler inserts that conversion once at the
`plugin.load` call; no source, Core source included, may name it (E0510).
Each export call returns `T PluginError!`. Match `Guest`,
`Denied`, `Budget(limit, fault)`, or `Defect` rather than reading the display text.
The `PluginFault` retains the export, message, and bounded guest frames, each a
`PluginFrame { function, component, offset }`; a propagated failure retains the
host call line through the ordinary failure journey. Loading a
malformed Component does not stop the host: its first call reports `Guest` with
export `load` and no frames. A failure in the host itself, such as a linear
memory it cannot reserve, reports `Defect`, through the first call with export
`load` when the load fails. `"{error}"` is the cause's caller-safe sentence and
`"{error:Debug}"` carries the fault. No cause is transient: retrying the same
call does not clear it.

Every call runs under budgets, and running past one fails as
`Budget(limit, fault)`. The optional `limits:` label of `plugin.load` sets
four of them for the component it loads, as in
`plugin.load("mathkit.wasm", policy, limits: plugin.Limits{fuel: 100_000})`;
a load without `limits:`, or a field it leaves out, takes the default
`plugin.Limits` declares:

- `.Fuel`: `fuel` units per call (default 10,000,000), spent at each function
  entry and loop iteration, and refilled before each call.
- `.Time`: `timeout` of wall-clock time per call (default 1 second), measured
  from the call's start. The deadline is checked each time the call has spent
  another 4,096 units of fuel, and a call found past it stops there with its
  guest frames; the host keeps running and the guest keeps serving calls. A
  host import's `read` checks it before opening the file and before each read
  of at most 64 KiB, and fails as `.Time` once the call is past it.
- `.Memory`: `memory_bytes` for each linear memory over the component's life
  (default 16,777,216, 256 pages of 64 KiB), in whole pages.
- `.Table`: `table_elements` for each table over the component's life
  (default 10,000).
- `.Wire`: 1,048,576 bytes for each string argument or result crossing the
  boundary. An argument over it fails before the guest's `realloc` is asked
  for room, and a result over it fails before the host copies it out. Neither
  failure has guest frames. A host import's `read` stops once the file passes
  the budget and fails as `.Wire` instead of reading the rest.

A field of zero or less, or `memory_bytes` above 4 GiB (4,294,967,296), fails
the load as `Guest` with export `load` before the component is read. A fault
keeps at most 32 guest frames.

The manifest `export:` target names the interface and defaults to the package
name. The frozen public interface is keyed as `plugin__<export>` in
`.jet/cache/api/`. E1257 is reserved for an incompatible change to that
frozen sandbox interface, such as removing an export or changing its signature.

At a host call, the compiler checks the sandbox interface supplied by a trait
or read from a literal Component path. E1370 means that the interface has no
export with the requested name. Check the name against the declared exports.
E1371 means that the compiler cannot determine the interface. Supply an
interface trait or a literal path to a readable Component. E1260 reports an
unsupported export shape at the sandbox Component or native `#Export(c)` boundary.

### Embedding artifacts

A native artifact exports the entry module's `#Export(c)` functions; a sandbox
artifact exports its top-level `pub fn` items. Each parameter and the result of
a native `#Export(c)` function is, independently, one C primitive: `Int`
(`int64_t`), `Float` (`double`), `Bool`, `Text` (the JetText pointer/length
pair), `I8`–`I64` and `U8`–`U64` (`int8_t`–`uint64_t`), or `F32` (`float`); a
unit result is `void`. A C caller passes every argument by value, so a native
export with a written (`^`) parameter is **E3203**. A sandbox export uses the
Component shapes above. Both boundaries publish the success value of a
function's failure contract.
Because foreign C callers may enter from any thread without Jet's structured
task ownership, an `#Export(c)` function (**E3219**) or foreign C callback
lambda (**E3203**) cannot directly or transitively read or write an ordinary
mutable module global. Share cross-thread state across the C boundary through a
`Shared{…}` holder, or use a raw word whose every write sits inside `#Raw`.

An executable is a native artifact too: it exports its `#Export(c)` functions
as `jet build --lib` does. Every native artifact links the program entry and the Jet
runtime, so two exports under one C symbol, or an export whose C symbol is
`main`, `_start`, `__jet_start` or a Jet runtime export, is **E1341** in every
build and in `jet check`; only a runtime provider hook (a scheduler provider's
run queue) may take a runtime symbol.

`jet build --lib` emits a linkable native static or shared library and a C
header. It needs no Component runtime, but the native artifact is trusted code:
the C host owns its ABI and authority. Text results are released with the
generated `jet_text_free` function.

A sandbox host supplies a Component runtime; the guest has no ambient Jet
authority, and future host rights must be explicit WIT imports. The
native and Component artifacts therefore offer different trust and runtime
guarantees.

## Programmable builds

`jet build` checks the root program and then evaluates at most one package-local
`build: fn(b: Build) -> BuildPlan` through the comptime interpreter. The
entry may live in any package source file or in `package.jet`; two candidates
name both sites and fail. An explicit Output `entry:` can select a rare layout.
For a workspace, member entries run in deterministic dependency order with
separate read-only plans; the workspace entry runs last with a fresh context
and can add only workspace-owned targets. Dependency entries are checked but
not run. With no package entry, the ordinary zero-configuration battery remains
the build path.

Build code registers typed values. Targets include
`b.add_executable`, `b.add_library`, `b.add_test`, `b.add_asset_bundle`,
`b.add_doc`, `b.add_install`, `b.add_package`, and `b.add_publish`. Each takes
a name and its sources; the steps it waits on, the targets it links, its
probes, toolchain and signing identity may be left out, and each left out is
empty (`b.add_executable("app", ["main.jet"])`). Each returns
a `BuildTarget`. `b.plan()` or `b.plan(default)` hands one
canonical graph to scheduling, caching, execution, queries, and LSP.
`b.toolchain(name, target_triple)` records target identity. `b.probe(name,
kind, value)` takes a `BuildProbeKind` of `core.build`: `.FindProgram`,
`.FindFolder`, `.PkgConfig`, `.Header` or `.CompileCheck`.
`b.args()` returns the words after `--` on the command line as a `[String]`
(`jet build -- release-notes` gives `["release-notes"]`; no `--` gives
`[]`), so a build entry can choose its default target or options from them.
A `jet build` that runs no `build: fn`, such as `jet build main.jet -- a`,
refuses the words with E2104 instead of dropping them.

`b.compiler(target)` returns the `Compiler` value that acts on one of the
build's targets. Only the root package's own build source can make it: a
`b.compiler` call written in any other package is E0776, even inside a
function the root hands its `Build` to. The value expires with the build that
made it. `#code { items }` is a `Code` value holding the items written in its
block, and `meta.add(code, scope: "name")` adds them to the value's target as
the generated module `name`, which the program checks like hand-written code.
A `#{name}` in the items that names a String build local pastes the name or
type it spells, through the same template paste a `b.generate` template uses
(`#{name}: fn(who: #{kind}) -> #{kind}`). A paste of any other build local
is refused where the code is written, and the build host refuses text that is
not one name or type's spelling (E0357).
`meta.add` writes declarations, so it uses the `Meta.Generate` effect: allowed
unless the calling function's row denies it (`-[!Meta.Generate]>`).
`meta.rewrite_body(f, code)` replaces the body of the top-level function `f`
with the statements of a `#code { statements }` block. The function keeps its
own declaration up to its body and becomes the generated source
`rewrite_body/f` of its package, which takes the place of the original text
in `f`'s file; the file's other code keeps its place. The new body is checked
like hand-written code of that file, so `f`'s markers, signature and body
name what they named there. `f` is named
directly or through its package's import (`orm.query`); a local value is
refused, and a function its package doesn't declare with a braced body fails
the build (E3502). One build rewrites a function's body once. A line
`#{f.body}` of the new body pastes the function's original body there, at
that line's indentation, so a rewrite can wrap the body it replaces. Replacing
a body uses the expert effect `Meta.Rewrite`, which the main package
names in `authority.allow` or lends a dependency in `authority.grants`
(E0777 otherwise) and a row denies the same way
(`-[!Meta.Rewrite]>`). The root package's own functions need no consent; a
dependency's function is rewritten only after the root writes
`meta.allow_rewrite(package: "orm")` on its value, and otherwise the call
fails the build (E3514). The consent names the dependency the build loads at
its locked version, and the rewrite changes only this build's copy of it.

`b.run(name, tool, effects)` declares one step and returns its
`BuildStepHandle`; its effects are cases of `core.compiler.lang`'s `Effect`
(`[.Exec, .FS]`), so a misspelt effect fails where it is written.
The tool is a `BuildFile`. `b.found(probe)` is the program a `find_program`
probe finds, and a step's `.output(path)` is a file that step makes, so one
step can build the tool the next one runs. `b.host(target)` is the executable
`target` built for the machine running the build, at
`.jet/build/host/<name>` and never installed; a step that runs it waits for it
to compile, and the one graph builds it whether or not it is selected. Only an
executable target with a source can be built so (E3502), and on a machine the
native backend doesn't write images for, a step that runs one is refused
before anything runs. `b.image(target)` is the same target built for the
build's selected platform, the image a step packs or ships, copied to
`.jet/build/image/<name>` once it compiles; a step that reads or runs it
waits for it, the one graph builds it whether or not it is selected, and only
an executable target with a source has one (E3502). When the build selects
the machine's own platform, a target's image and host build are one file,
built once. A step runs an image only where a sandbox can (Linux x86-64);
elsewhere it is refused before anything runs. Example:
[`Tests/Cases/BuildEntry/run_steps_read_an_image.case`](../../../Tests/Cases/BuildEntry/run_steps_read_an_image.case).
`b.jet()` is the compiler running the build; its step
runs it from its own folder, mounted read-only, so a step can check, run or
build Jet code. `.file(b.jet())` passes it to a step that runs another tool:
the step gets the path the compiler runs at in its sandbox, its folder
mounted read-only the same way, and its cache key covers the compiler.
`b.source_key()` is the source key of the Jet toolchain tree that holds the
build, the sha256 of one `<path>\t<sha256>` line per file of its
`Compiler/`, `Core/` and `Jetpack/` folders (the names that start with `.`
left out, a symlink in them refused, E3502), and
`b.jet_built_from(target)` is `b.jet()` when the running compiler was built
from those sources, its runtime pack naming that key, else
`b.host(target)`: a step it is passed to doesn't wait for `target` to compile
when the compiler running the build is the one it would build. Only an
executable target with a source can be named (E3502); a build outside a
toolchain tree has no source key (E3502). `b.dependency(name)` is the folder of the package package.jet
lists as `name` (an unlisted name is E3502), and `.file(path)` on it is a
file there: before any step runs, the build copies it to
`.jet/deps/<name>/<path>`, the path the step gets, so a step reads another
package's file without reaching outside its own folder. Example:
[`Tests/Cases/BuildEntry/run_steps_read_a_dependency_file.case`](../../../Tests/Cases/BuildEntry/run_steps_read_a_dependency_file.case).

A step is also a plain value. `build.action(name, run:, inputs:, outputs:,
allow:)` of `core.build` makes a `BuildAction`: the command `run` runs, the
files it reads and the files it makes, and the effects it may use, as cases
of `core.compiler.lang`'s `Effect` (`allow: [.Exec]`). Every option after the
name is written by its label, and one left out is empty. Making one runs
nothing; a function returns one for Jet to run, as a link or post-link hook
does (`link` and `post_link` in Output places, link inputs and targets).
`b.action(step)` declares the step a `BuildAction` describes and returns its
`BuildStepHandle`, as `b.run` declares the step it spells: the command's
program is found as a `find_program` probe of the same name finds it, its
other words are the step's arguments, each input is a file it reads and
each output one it makes, and `allow` are its effects. A link or post-link
hook's action is declared the same way. Examples:
[`Tests/Cases/BuildEntry/build_action_declares_a_step.case`](../../../Tests/Cases/BuildEntry/build_action_declares_a_step.case)
and
[`Tests/Cases/Build/action_labelled_options.case`](../../../Tests/Cases/Build/action_labelled_options.case).

A step can also read a whole folder. `b.folder(path)` is the folder at `path`
in the build's package (`.` is the package itself), `.folder(path)` on
`b.dependency(name)` is one in that package, at `.jet/deps/<name>/<path>`,
and `b.dependency(name)` itself is all of it. `.file(dir)` passes the
folder's path and binds the folder read-only at that path in the step's
sandbox; nothing is copied. The step's cache key covers every file in it, so
adding, removing or editing one runs the step again. A folder's `.jet/` and
`.git/` folders and what its `.gitignore` files exclude are not part of it,
and a link inside it that leads out of it fails the step. A folder is not a
tool, and no step's output may lie inside a folder a step reads (E3502).
A folder path is written plainly, as `dir/sub`: an empty part, a `.` part or
a trailing `/` is refused (E3502), as a path that leaves the package is.
Example:
[`Tests/Cases/BuildEntry/run_steps_read_a_folder.case`](../../../Tests/Cases/BuildEntry/run_steps_read_a_folder.case).

A `find_folder` probe finds a folder on the machine:
`b.probe("musl", .FindFolder, "libc.a")` looks for the file `libc.a` in
each absolute LIBRARY_PATH entry, then `/usr/local/lib`, `/usr/lib`, `/lib`,
`/usr/lib/musl/lib` and `/usr/local/musl/lib`, and chooses the first folder
where it fits. Any file fits, except that a `libc.a` fits only when it is
musl's: an ar archive holding musl's `__libc_start_main` and `__init_tls`
objects, with `crt1.o` beside it, so a glibc `libc.a` is passed over.
The probe names a file alone, not a path (E3502). `b.found(probe)` is the
folder it chose, read as `b.folder` is, at `.jet/found/<probe>`; a step that
reads it runs the probe first. A probe that finds no folder fails the build
before any step runs (E3505), naming each folder it looked in and why it
passed it over. Examples:
[`Tests/Cases/BuildEntry/run_steps_read_a_found_folder.case`](../../../Tests/Cases/BuildEntry/run_steps_read_a_found_folder.case),
[`Tests/UI/E3505_build_find_folder_missing.jet`](../../../Tests/UI/E3505_build_find_folder_missing.jet).

Calls on the step build its
command line in order. `.input(path)` and `.output(path)` declare a file and
pass its path as the next argument. `.reads(path)` and `.writes(path)`
declare a file without passing it. `.file(f)` passes another step's output
and orders the step after that one, and `.arg(text)` passes literal text.
`.input`, `.output` and `.file` take `flag:`, written before the path in the
same argument: `.output("gen.c", flag: "--out=")` passes `--out=gen.c`.
`.output` returns the new `BuildFile`, and `f.path()` is a made, host-built,
copied or folder file's package-relative path (a package's is
`.jet/deps/<name>`); a found program and `b.jet()`
have no path until the build runs, so their `.path()` is refused. `.file` on a
found program passes the path its probe finds when the step starts, the path
the program runs at in the step's sandbox, which shows it as it shows a step's
tool; on Linux that is a program in the Nix store (`/nix/store` is bound
read-only), so a compiler there finds its own `cc1`, `as`, `ld` and libraries.
The step's cache key covers the program's bytes and the path its probe found,
so another compiler at that name runs the step again. Example:
[`Tests/Cases/BuildEntry/run_steps_pass_a_found_program.case`](../../../Tests/Cases/BuildEntry/run_steps_pass_a_found_program.case).
An input a step reads reaches its sandbox runnable when its owner may run it,
so a step can run a host build it is passed. Example:
[`Tests/Cases/BuildEntry/run_steps_pass_a_runnable_input.case`](../../../Tests/Cases/BuildEntry/run_steps_pass_a_runnable_input.case).
`.toolchain(t)` and
`.sign(identity)` add toolchain and signing identity; a step that runs or is
passed `b.jet()` runs on the toolchain its compiler was built with, so
`.toolchain` on it is refused. A
step's result is cached. A step that
declares no output is refused at its `b.run` call (E3502), since only declared
outputs leave its sandbox, and `.arg` text that names a package file is
refused with the fix `.input(path)`, so the step can't read an undeclared file.
An output that would overwrite a file no build made, such as a committed one,
is refused before anything runs (E3502), as generated sources are: a step
replaces only what the last build's receipt lists as a step's output, or a
file in a package's build tree (`.jet/build/` of the package root, or of a
folder in it with its own `package.jet`), which only builds write. A
`.jet/build/` in a folder that is no package is not a build tree. Examples:
[`Tests/Cases/BuildEntry/run_steps_refuse_to_overwrite_a_file.case`](../../../Tests/Cases/BuildEntry/run_steps_refuse_to_overwrite_a_file.case),
[`Tests/Cases/BuildEntry/run_steps_replace_an_older_builds_file_in_the_build_tree.case`](../../../Tests/Cases/BuildEntry/run_steps_replace_an_older_builds_file_in_the_build_tree.case),
[`Tests/Cases/BuildEntry/run_steps_refuse_a_file_in_a_build_tree_that_is_no_packages.case`](../../../Tests/Cases/BuildEntry/run_steps_refuse_a_file_in_a_build_tree_that_is_no_packages.case).
`.output` and `.writes` take `kept: true` for a file that stays in git, such
as a generated table: the step may replace it though no build made it, and
the build writes it only when the step makes other bytes than it holds. When
it holds bytes that are neither those nor the ones the last build left there,
it was edited by hand: the step publishes none of its outputs and the build
fails with E3502, so the fix goes into the step's inputs instead. A fresh
checkout, with no receipt yet, writes a kept file only when its bytes differ.
A kept path under `.jet/`, which is never committed, is refused (E3502).
Example:
[`Tests/Cases/BuildEntry/run_steps_keep_a_committed_output.case`](../../../Tests/Cases/BuildEntry/run_steps_keep_a_committed_output.case).
`.timeout(10min)` bounds how long the step may run. The `action_timeout` build
option (stock `30s`; the profile field `action_timeout: 10min`, the call
`b.action_timeout(10min)` and the flag `--action-timeout 10min`) bounds every
step that sets no limit of its own. Both take a whole number and one unit
(`ns`, `us`, `ms`, `s`, `min` or `h`) that comes to at least 1ms, and no cache
key names the limit. On Linux the limit is CPU time: the step's process tree
may use that much on each of the host's cores, which other load on the host
does not raise, so a loaded host slows a step without failing it. Its wall
clock is only a hang guard at ten times the limit. Elsewhere the limit is wall
time. A step that runs past either is stopped and reported with E3505, which
names the limit it hit. Examples:
[`Tests/Cases/BuildEntry/run_steps_chain_a_found_tool_and_a_made_file.case`](../../../Tests/Cases/BuildEntry/run_steps_chain_a_found_tool_and_a_made_file.case),
[`Tests/Cases/BuildEntry/run_steps_stop_a_looping_step_at_its_cpu_limit.case`](../../../Tests/Cases/BuildEntry/run_steps_stop_a_looping_step_at_its_cpu_limit.case);
a generator built and run in one build, whose output another target compiles:
[`Tests/Cases/BuildEntry/run_steps_run_a_host_tool.case`](../../../Tests/Cases/BuildEntry/run_steps_run_a_host_tool.case).

A target's sources are package-relative paths, and the first is its entry.
Listing a source makes it part of the target, not part of the entry's scope.
For `b.add_executable("app", ["main.jet", "helper.jet"], [])`, `main.jet`
can write `use helper` and call `helper.answer()`. Generated files from
`b.generate` are modules too. Before any action runs or the lock is
written, `jet build` refuses a selected target that lists a source which is
neither a file, a generated module, nor an output a build action declares
(E2105). An action's output is the action's to produce: the target compiles
it after the graph runs.

```jet
build: fn(b: Build) -[Exec, FS]> Err! {
    #Impure("run declared toolchain probe and step") {
        shell: b.probe("shell", .FindProgram, "sh")!
        native: b.toolchain("native", "x86_64-linux")!
        stamp: b.run("stamp", b.found(shell), [.Exec, .FS])!
        stamp.arg("-c")
        stamp.arg("cp assets/version.txt build/version.txt")
        stamp.reads("assets/version.txt")
        stamp.writes("build/version.txt")
        stamp.toolchain(native)
        app: b.add_executable("app", ["main.jet"], [stamp])!
        b.default(app)
    }
}

run: fn() { print("hello") }
```

`b.default(app, docs)` names every target a plain `jet build` builds, each with
what it depends on; without it `jet build` builds them all.

`jet build` runs steps and targets as one graph. A step waits for the steps
that make its inputs, the targets it runs as `b.host` tools, and its target's
dependencies' steps; a target waits for its own and its dependencies' steps
and the steps that make its sources. Every step's grant is checked and every
probe runs before anything else does. Then whatever is ready runs as soon as
it is: the ready steps together, up to `--threads` at once, and up to two
ready targets at once, which share the `--threads` cap; a ready target
compiles while steps run when it reads nothing they write (a script target
reads only its own file, any other target every file under its source root);
otherwise it compiles after them. Each jet a step starts keeps to the
build's `--threads` cap. A failure stops only what waits on it, the rest of
the graph still runs, and every failure is reported, in the graph's order
whatever order the work finished in. Steps and targets that wait on each other are
refused (E3502) before anything runs. A step's key covers its declared input
content, argv, authority, toolchain, probes, signing identity, and
generated-source hashes.

No step is reused: every `jet build` runs every step, whatever its effects, and
opens no store, so a step's outputs are always the ones this build made. Reusing
a step's stored record is off, and no flag, variable or setting turns it on.
`FS`, `Exec` and `Env` are not ambient effects: the sandbox lets the step read
only its declared inputs, write only its tree, run only its tool and what is
mounted (each identified by content in the key), and see only its declared
variables (their values in the key). `Net`, `Time`, `Rand`, `IO`, `DB`, `Log`
and `GPU` are. A step must write an output. No step runs outside the sandbox: a
read of an undeclared file fails the step on every build. Example:
[`Tests/Cases/BuildEntry/run_steps_run_again_on_every_build.case`](../../../Tests/Cases/BuildEntry/run_steps_run_again_on_every_build.case).

When `jet build` runs the graph of a `build: fn`, it leaves two records under
`.jet/build/` beside the build entry, whether or not the build succeeded. `receipt.json` is
the `core.build` `BuildGraph` it ran: its targets, steps with their keys, files
and the compiler's own nodes, with each step that ran marked a cache miss in
`cache_hit` (`cache_hits` lists none, since no step's outputs come from the
store). A compile node's key covers the options its target was built with:
each option not at its stock value (`-O2`, `--inline off`, a `b.optimize`
of `build: fn` or of a dependency's function it calls, the `os` of the
target's toolchain) is one more input, `options:<name=value;...>`, and the
link node follows the compile node's key. Two builds whose options differ in
one such value have different keys; two builds with the same options have
the same keys, and a stock build's keys are the plan's (`jet inspect build`).
`times.json` is its `BuildTimes`: one `BuildTime` row (`name`, `kind`
`step`, `host`, `image` or `library`, `wall_ms`, `reused`) per step and target,
in the order each finished. A step's `wall_ms` is the time of the steps that ran
with it, and `reused` is false, since every image is built. Both are
JSON objects whose fields are the value's own, in declaration order; after
them `receipt.json` has `kept`, one `path` and `digest` (`sha256:<hex>`) per
kept output, of the bytes the build left there, then `generated`, one row per
module `build: fn` generated, as `jet inspect graph` shows it (`id`, `name`,
`path`, `digest`, `made_by`, `handoffs`, `authority`, `consent`). A hover in
`jet self lsp` anywhere in a module under `.jet/generated/` that the last
build's receipt lists names what made it: the `b.generate` call and its place,
or the `Compiler` value's call and function, each handoff of that value that
led there, root first, the `Meta` effect and consent it used, and its identity.
`jet inspect build --times` shows the last build's rows (`kind`, `name`,
`wall_ms`, and `made` or `reused`), or the record itself under `--json`;
before any build has recorded one it fails with E2104. Examples:
[`Tests/Cases/BuildEntry/run_steps_record_the_graph_and_times.case`](../../../Tests/Cases/BuildEntry/run_steps_record_the_graph_and_times.case),
[`Tests/Cases/LSP/lsp_hover_in_a_generated_module_names_what_made_it.case`](../../../Tests/Cases/LSP/lsp_hover_in_a_generated_module_names_what_made_it.case).

There is no ambient execution fallback. On Linux each sandboxed build action
runs inside Jet's native kernel sandbox (`Compiler/JetRuntime/Source/ProcessSandboxLinux.jet`)
with private user, mount, PID, IPC, UTS, and network namespaces, Landlock
filesystem rules, and a seccomp filter — with no external Bubblewrap launcher.
Only declared inputs enter its writable tree and only declared outputs leave
it. Network is unshared unless both source and policy grant `Net`. When the
host kernel disables unprivileged user namespaces, the build refuses with
E3505 naming the missing kernel feature rather than falling back to an
unsandboxed run. Example:
[`Tests/Cases/BuildEntry/build_step_without_kernel_sandbox_refuses.case`](../../../Tests/Cases/BuildEntry/build_step_without_kernel_sandbox_refuses.case).
Build authority uses the same
`--allow <RIGHTS>` and `--deny <RIGHTS>` surface as other commands. Every
effectful action or probe is inside an active `#Impure("reason")` region;
signature declaration and effective grant are checked before execution.

`b.generate(name) { ... }` produces the module
`.jet/generated/<package>/<name>.jet`. `b.generate(name, code)` produces it
from a `Code` value instead, so a helper function can write the items once as
`#code { items }` and return them: the module, its path, identity and digest
are byte for byte the ones the same items written in the call give, and the
package's hand-written code uses its items alike. The second argument is
never source text: `b.generate(name, "...")` is E3502 at that argument, since
items written as text would be read only when the build runs. Example:
[`Tests/Cases/BuildEntry/generate_helper_value_and_inline_block_are_one_mechanism.case`](../../../Tests/Cases/BuildEntry/generate_helper_value_and_inline_block_are_one_mechanism.case).
Action outputs ending in `.jet` follow
the same path. Built-in derives, user derives, and build entries share one
checked expansion pass. Build-only entries and imported build entries are
removed before runtime code generation, so build handles never reach the built program.
The `write_generated` build option (stock `off`) says whether `jet build`
writes each generated module to that path under the package root for
inspection: `on` writes them, `off` writes none. A module written there that
was edited by hand since, so its bytes are neither this build's module nor
the hash the lock records for it, stops the build with E3510 and stays as it
is. The option is the profile field
`write_generated: on`, the flag `--write-generated on` and the `build: fn` call
`b.write_generated(.On)`.
Example:
[`Examples/Metaprogramming/BuildTime/BuildWriteGenerated`](../../../Examples/Metaprogramming/BuildTime/BuildWriteGenerated/run.jet).

A problem in a generated module is reported against that module's own text,
under its virtual path `<build-generated>/<package identity>/.jet/generated/…`,
with a note naming the `b.generate` call that produced it and, for a `Code`
value, the `#code` its items are written at
(`` `b.generate("facts")` at main.jet:12 with the `#code` at main.jet:3 ``),
which `made_by` names alike.

`b.contribute(name, value)` gives a value to a setting the package declares in
`package.jet` (`settings: { cache_slots: Int{1} }`). Each setting uses an ordinary
typed default with one literal of type `Bool`, signed 64-bit `Int`, `Char`,
`String`, or a fieldless enum. A profile supplies `cache_slots: 2` and the
command line uses `--set cache_slots=2`. The manifest lists every
setting and its type, and `build: fn` only computes a value.
Before a package that declares settings compiles (`jet build`, `jet run`,
`jet test`), its `build: fn` runs, and the project lock records each
contribution as a `[[build.contribution]]` row. Every compile of the package
reads those rows: `#build.settings.cache_slots` folds to the contributed value
over the declared default and the selected profile's value. Example:
[`Examples/Metaprogramming/BuildTime/BuildContribution`](../../../Examples/Metaprogramming/BuildTime/BuildContribution/run.jet).

One `build: fn` can build the same source as several outputs, each with its
own values for the settings the root package declares:
`b.add_executable("lite", ["main.jet"], [], options: { settings: { max_particles: 500 } })`.
The `options:` and `toolchain:` labels follow a `b.add_*` call's positional
arguments. Each executable output's code reads
its own values through `#build.settings.<key>`, folded when that output is
built, and a value an output gives is an input of its compile key. A key the
package does not declare is E3541; a value of another type than the declared
one is E3542. An output on its own toolchain (`b.toolchain(name, triple)`)
reads that triple's machine through `#build.target.*` and `#build.cpu.*`, not
the machine running the build. Examples:
[`Examples/Metaprogramming/BuildTime/OutputSettings`](../../../Examples/Metaprogramming/BuildTime/OutputSettings/run.jet),
[`Tests/Cases/Cross/build_output_facts_follow_its_toolchain.case`](../../../Tests/Cases/Cross/build_output_facts_follow_its_toolchain.case).

An output can also build under its own profile, so one `jet build` makes a
debug, a release and a web build of the same program:

```jet
build: fn(b: Build) Err! {
    web: b.toolchain("web", "wasm32-unknown-unknown")!
    _: b.add_executable("game", ["run.jet"], [])!
    _: b.add_executable("game_release", ["run.jet"], [], options: b.profile("release"))!
    _: b.add_executable("page", ["run.jet"], [], toolchain: web, options: b.profile("small"))!
}
```

`b.profile(name)` names a stock profile or one the package declares in
`build:`. The output takes that profile in place of the one the command
selects; `build: fn`'s own option calls and flags such as `-O0` still go over
it, and an unknown name is E1219. `#build.profile` and the profile's settings
follow the output. A native output is the file `.jet/build/<name>`, a web
output the directory `.jet/build/<name>/`, and the build receipt of each names
its profile and target. Two outputs that would write over each other, a name
outside the build folder and a name of Jet's own build records are E3502. Jet
writes x86-64 Linux programs and web pages only: an output on a toolchain for
another machine reads that machine's facts, and the build says that its file
still runs on x86-64 Linux. Example:
[`Examples/Metaprogramming/BuildTime/OutputProfiles`](../../../Examples/Metaprogramming/BuildTime/OutputProfiles/run.jet).

`b.profile(name)` is a value, a `BuildOptions`, and so is `b.options()`, the
options of the command itself. Each has one field for each build option, spelled
as in the option table. Change a copy and give it to an output:

```jet
build: fn(b: Build) Err! {
    ^web: b.options()
    web.os = .Web
    web.optimize = .O1
    game: b.add_executable("game", ["run.jet"])!
    page: b.add_executable("page", ["run.jet"], options: web)!
    b.generate("game_label", #code { label: fn() -> String { "game" } }, into: game)!
    b.generate("page_label", #code { label: fn() -> String { "page" } }, into: page)!
}
```

Copies are independent, so a change to one shows in no other output. A field
left as it came follows the profile and `build: fn`'s own option calls; a field
that was changed goes over both, and a flag goes over it with a note. A field
that differs from what `b.pin` holds is E2113. `action_timeout` and
`write_generated` belong to the whole build and are no fields. `debug_info` is
a Bool, and `true` also stands for a profile's `split`.

An output can be shaped until `build: fn` returns: `b.set_options(output,
options)` replaces its options, `b.add_source(output, path)` adds a source, and
`b.generate(name, code, into: output)` gives a generated module to that output
alone, so two outputs may each have a module that declares the same name. A
command that builds no output (`jet check`, `jet run`) loads the modules of the
first output that has any. `#build.host.os` and `#build.host.arch` name the
machine that builds. Case:
[`Tests/Cases/Build/build_output_options_are_values.case`](../../../Tests/Cases/Build/build_output_options_are_values.case).

A compiler hook may still change an option once it has seen the program. The
payload of every compiler moment, `build.link`, `build.before_write` and
`build.after_write` has an `output`: its `name`, its `options()` as they stood
when the moment began, and one call for each option, `add_<option>` for a list:

```jet
use compiler: core.compiler

#On(compiler.declared) link_vulkan: fn(d: compiler.Declaration) {
    if d.calls.contains("vk_create_instance") { d.output.add_link_args([String]{"-lvulkan"}) }
}
```

An option may change until the first stage that reads it. `optimize`,
`debug_info`, `small`, `inline`, `backtrace`, `checked_alloc`, `zones` and
`temp_storage` are fixed when code is generated, so a hook of any compiler
moment up to `compiler.settled` may set them; `libs` and `link_args` when the
output is linked; `output_dir` when it is written, so a link hook may still
move it. Every other option is fixed when compiling starts, and only
`build: fn`, `package.jet` or a flag sets it. A later change is E2129, and so
is one a dependency's hook makes to anything but the first group and
`add_libs`. A hook's value goes over the profile and `build: fn`; a flag goes
over it with a note naming the hook; a pinned option is E2113; two hooks that
give one option different values are E2130. What hooks add to a list joins it
after every layer, each item once. The declarations listed inside a
`CheckedProgram` or a `Round` have no output of their own: change it through
the hook's payload. In a check or a run, which make no output, the calls do
nothing.

The build's receipt lists each change under `changed`: the option, its value
before and after, the moment, the hook and its place. `jet inspect build
--options` lists the options hooks may still change with those hooks, and
`jet explain build.link_args` shows an option's layers, the stage that fixes
it and who changed it. Examples:
[`Examples/Metaprogramming/BuildTime/OutputHooks`](../../../Examples/Metaprogramming/BuildTime/OutputHooks/run.jet),
[`Tests/Cases/Build/hooks_change_an_outputs_options.case`](../../../Tests/Cases/Build/hooks_change_an_outputs_options.case).

A dependency's settings are its options, given a value in the package that
uses it. Each package reads only its own settings:
`#build.settings.loud` in `tool` is tool's `loud`, and a root setting of the
same name does not change it. The beginner path keeps tool's defaults, which
takes nothing, or gives a value in tool's entry in `package.jet`:
`tool: { path: ../tool, settings: { loud: true } }`. An entry may give only
the settings the dependency declares, each a value of its declared type.
Anything else is E0302 at the entry's line, listing the settings the
dependency declares. The expert path writes the same setting by its qualified
name, `tool.loud`, wherever the root writes its own: a build profile
(`settings: { tool.loud: false }`), `b.contribute("tool.loud", false)` in
`build: fn`, and `--set tool.loud=false`. A qualified name the dependency does
not declare is E0302, which lists what it declares.

A setting has one value for each output of the build, chosen on seven rungs,
lowest first: the dependency's declared default, the entries other
dependencies write for it, the root's own entry, the root's selected profile,
the output's own `options:`, its `build: fn`, and `--set`. The most explicit
rung that writes the setting decides. Two dependency entries that disagree are
E3521, naming both lines,
unless a higher rung decides; with no value from the root, every build fails
until the root writes one. Two values on any other rung, such as a profile
that writes one setting twice, are E3521 whatever rung is above them. Code
behind an off value is still fetched and checked, so no combination of
settings ships unchecked, and the image carries none of it. A library that
needs several variants in one program offers a generic module with a value
parameter instead.

`jet explain "#build.settings.tool.loud"` lists every writer and marks the
deciding one effective and each other shadowed. A `jet build` receipt
(`.jet/build/receipt.json`) records each package's settings under `settings`:
the value and every writer, with its layer, source, value and state. A value
other than the default is an input of the check node of each source in its
package (`setting:tool.loud=true`), so the compile and link keys follow the
value. A build that keeps every default keeps its keys. Under a `build: fn`,
the project lock also lists each dependency entry another entry overrides, as
a `[[build.contribution]]` row at the `dependency entry` layer. Examples:
[`Tests/Cases/PackageOutputs/dependency_setting_on_its_entry.case`](../../../Tests/Cases/PackageOutputs/dependency_setting_on_its_entry.case),
[`Tests/Cases/PackageOutputs/dependency_setting_typo_names_the_entry.case`](../../../Tests/Cases/PackageOutputs/dependency_setting_typo_names_the_entry.case),
[`Tests/Cases/PackageOutputs/dependency_setting_from_profile_and_build.case`](../../../Tests/Cases/PackageOutputs/dependency_setting_from_profile_and_build.case),
[`Tests/Cases/CompilerAPI/provenance_a_dependency_setting_keys_the_build.case`](../../../Tests/Cases/CompilerAPI/provenance_a_dependency_setting_keys_the_build.case).

Generation is additive with one owner per managed path.
`b.generate(name) { items }` makes one module at
`.jet/generated/<package>/<name>.jet`; a name keeps
only letters, digits, `_` and `-` (every other character becomes `_`), so no
name leaves that folder. Every generated module joins the package's one checked
compile beside its hand-written sources, so generated modules can use each
other in any order. Generation follows a schedule built from what each
producer promises and each step declares it reads, never from the order of
the calls. Every `b.generate`, `meta.add` and `meta.rewrite_body` module is
round 1. A step that reads a path another producer promises waits on that
producer. Reading Jet source (a `.jet` path) is a typed barrier: the step runs
one round after its producer, once that source is checked. Reading any other
file is a file barrier in the producer's round. A module a selected step
reads is written and checked before any step runs, whatever
`write_generated` says. `jet inspect build --json` lists the schedule under
`schedule`, ordered by round, then kind (`module`, then `step`), then name.
Each row gives its round, kind and name, the call that made it and its place
in the build file (`made_by`, such as `` `b.generate("facts")` at main.jet:3 ``
or `` `b.run("render")` at main.jet:9 ``, or a `Compiler` value's call as the
`generated` rows name it), the outputs it promises, and what it waits on:
each wait's path, its producer and producer kind, and its barrier. The
schedule, each generated module's identity, digest and `made_by`, the lock's
`[[comptime_inputs]]` rows, and every refusal and rollback report come from
the declarations and the build file alone: two runs, a cold run, a warm one,
any `--threads`, and the same calls declared in another order (which moves
only each `made_by` place) give the same bytes.
A build generates in at most 17 rounds. A step that would
generate in round 18 or later is E3516, at its `b.run` call, naming the chain
of steps that leads to it. A module generated twice, two names that share one
path, and a step that writes a generated module's path are E3511, reported at
the call that makes the second claim, before any step runs or any generated
file is written; an empty name or item block is E3502. Steps that wait on Jet
source they make, alone or through other steps, are E3511 at the `b.run` call
of the step the cycle starts from; steps that wait on each other only through
other files are E3502 there. Both are reported before any step runs or any
file is written. A target source or an input under `.jet/generated/` that no
`b.generate`, `meta.add` or step output makes is E3515, at the call that
declared the target or step that uses it. A generated module that would shadow
a hand-written one is E3510, at its `b.generate` call. A build path that is
absolute or climbs out with `..`, such as a step's `.writes("../x.jet")`, is
E3502 at the call that names it, before any step runs or any module is
written. Each module is written to a staged `<path>.writing` file and renamed
over its path, so it is whole or absent. A module that can't be written is
E3502 at its `b.generate` call, and every module the same build had just
written is put back as it was, so a failed write leaves no module behind.
Nothing `build: fn` generates is published, written or recorded in the lock
until the whole function returns, so a build cut short midway, past its step
limit (E0952), canceled, or ended as memory runs out, leaves the modules,
program and lock of the last good build as they were, and the next run
starts clean. A signal from outside jet that ends only the compile-time
process `build: fn` runs in, as the system's SIGKILL when memory runs out,
is E3007. Either stop is reported first, ahead of any report on a name the
build never made.
When `run` or another hand-written function uses a module the build never
made because it refused a call, the refusal is reported first and the check
report follows: a check of the whole package without the modules the build
never made, so it covers members `build: fn` doesn't reach. The check
report on a name that a promised module declares carries a note naming both
ends of the broken promise: the call that promised the module
(`b.generate("facts")` at its line, or `meta.add` in the function that
called it) and the function that uses the name. An unknown name that no
promised module declares gets no such note. `--locked` checks generated input
and output hashes before materializing and records provenance after the
complete runtime bundle is checked.

### Remote execution and plugins

The remote cache and execution seam is transport-only. Cache and remote
execution require explicit policy and a complete sandbox proof binding action
key, toolchain digest, outputs, provenance, authorized builder, trust domain,
worker identity, platform, ABI, and a credential-bound worker receipt. Missing
worker or remote records are errors. `fallback_local` explicitly resumes the
same sandboxed local executor after remote failure. Timeouts write an
authenticated cancellation tombstone; late results cannot become cache records.

`jet remote bind`, `jet remote list`, and `jet remote remove` manage host
bindings; `jet build --builder <name>` selects one. Source text, ordinary flags,
and environment variables cannot create an endpoint, credential, or trust root.
Request, result, cache-record, and CAS-blob envelopes use authenticated
HMAC-SHA256 records. Blobs exist before request, result, or cache publication.
Every execution has a unique attempt ID bound into request, result, receipt,
and cancellation marker. Cancellation, publication, and reads share a
cross-process commit lock; an in-process mutex is not a correctness boundary.
Cache-only reads may use authenticated transport, but cache writes and
execution blob exchange require the host-bound worker identity.

WASM build plugins enter through the packaged manifest/component loader or the
typed in-memory test seam. The loader verifies regular non-symlink files, the
Component envelope, API version, and SHA-256 digest before application. It
checks authority per plugin and rolls back rejected contributions, so a plugin
cannot leave partial actions, targets, or generated modules. Packaged manifests
are bounded to 64 KiB and components to 64 MiB; request and response pipes are
bounded too. Production loaders reject symlinks and non-regular package files.

Fleet host overrides are typed values evaluated by the same pure comptime
engine and cycle checks as computed module fields. Results retain exact source,
dependency, and purity provenance.
Host-local generic fields take precedence over enclosing comptime values and
resolve before service and option expressions, independently of declaration
order. Option values that are unresolved names, dotted symbolic atoms, or
string literals retain their written spelling; computed option expressions
retain their evaluated display value. The referenced System plan is unchanged:
the host keeps its typed override fields alongside the System reference.

### Compiler and package model APIs

`core.compiler` is a typed, read-only compiler API. `lex`, `parse`, `check`, and
`source_map` are compile-time-only and retain source, spans, diagnostics,
semantic facts, and generated-line mappings. `jet inspect compiler` mirrors
these operations as deterministic JSON with envelope schema and API version 1
around value records of schema version 2. Runtime
calls are E0956.

Facts have one reader. `query(source: FactSource, kind: FactKind)` answers the
executable schema (`schema()`), a checked program (`b.program`) and a recorded
run (`receipt(path)`) as typed rows, and `jet inspect facts
--store <schema|program|run>` renders that same call: the command checks a
program that calls `query` and prints the rows it returns, so the command and a
build read the same rows, with the same identities and errors, on every
optimization level. No tool or command answers a fact question another way
(core-library.md, "Fact queries").

Package-model operations use separate schema version 1 views:

| Operation | Value | Ordering and composition |
| --- | --- | --- |
| `manifest()` | `CompilerManifest` with schema, file, optional `jet`, `edition`, description, license, repository, layer, target, and dependency/package/output/profile lists | Uncomposed `package.jet`; map keys sorted, declaration lists retain model order |
| `package()` | `CompilerPackage` with the same fields and optionality | Composed package facts after Config and authority validation; it does not add current-package identity |
| `lock()` | `CompilerLock` with schema, file, version, root dependencies, and locked packages | Lock model order; package records retain source and digest facts |
| `profiles()` | `CompilerProfileSet` with schema, file, and profiles | Profile and collision keys sorted; declaration-order extends, packages, and sources retained |

A package's `license` and each entry of `policy.licenses: .Allow([...])` is a
checked SPDX expression, not free text: `"MIT OR Apache-2.0"` becomes a
`core.package.LicenseExpr` when `package.jet` is read, and an unknown
identifier such as `"MTI"` is refused there (E1215). Policy and publication
compare those values and never parse the text again; the views above show the
canonical spelling.

Nested records are fixed: `CompilerDependency` requires `name` and `source`;
`CompilerPackageTarget` requires `name` and `targets`;
`CompilerPackageOutput` requires `name` and `kind` and may have `entry`; and
`CompilerBuildProfile` requires `name`, `optimize`, `debug_info`, and `small`
and may have `panic`. A locked package requires `name`, `version`, `source_kind`,
`fingerprint`, and `dependencies`, with optional `source`, `revision`,
`content_hash`, `layer`, and `inferred_layer`. Empty collections remain empty
lists. Optional source fields remain optional strings. Git sources redact
credentials, URL queries, and fragments. Current package identity remains
available through `#package.name` and `#package.version`, not as a
repeated field in each view.

Each operation returns a compile-time `Result`. Its error carrier is
`CompilerPackageError { code, message, file, cause }`. Missing, malformed, changed,
or escaping files keep their logical file and typed cause; the cause carries
actionability without absolute authority paths or secret material. Reads are
restricted to the pinned package root and never become empty views.
Every consumed manifest, Config, lock, or profile is a relative hashed build
input and contributes to the cache key. The model does not invent source
positions. Runtime calls remain E0956.

The selected target and dependency closure plus generated modules form one
fresh checked runtime bundle for native, cross, web, sandbox, and freestanding
lowering. `--locked` compares generated hashes before committing provenance;
drift is E3512 and action outputs roll back. `jet inspect graph`, `jet inspect
query build`, and `jet inspect explain-build` expose the same typed graph and
cache provenance without running actions. LSP checking uses the same root
signature and static graph facts.

## Composable environments, overlays, and vaults

These Jetpack deployment, adapter, overlay, service, and vault mechanics
build on the `module` contribution syntax in
[the language specification](../spec.md#composable-configuration-modules).

### Images and package adapters

An `image.<name>:` contribution describes a Jetpack OCI image. `from: env.<name>`
projects a typed environment into the image. Image records may carry `services`,
`target`, `user`, `entrypoint`, `health`, `expose`, `env_vars`, `files`, and
`base`. `files` explicitly layers project-relative non-secret paths; managed
environment files and dotenv inputs are omitted.

An environment package list may contain `Pkg.adapt(name:, source:, deps:,
recipe:)`. Dependencies are realized first, and only their verified executable
members are available to a `Recipe.build` `.exec` step. `Recipe.copy()`,
`Recipe.prebuilt(bin:, as:)`, and finite `Recipe.build` steps (`.fetch`,
`.exec`, `.install`, and `.install_tree`) produce ordinary hangar packages
through the same store and lock path as other packages. `jetpack add <ref>
--adapt` writes a draft adapter and does not execute upstream code.

Direct providers verify their source and closure before projection. For example,
the LuaRocks reference has the exact `<name>@luarocks#version=<version>` shape;
source SHA-256 values, dependency closure, and the qualified reference are
recorded in `.jet/lock`. Mutable refs, unsupported native-build metadata,
cycles, unsafe archive paths, source drift, and cache tampering fail closed.
Offline reuse verifies sealed Hangar output without contacting the repository.
Every provider whose metadata Jetpack federates is also a `@source` word. A
direct root without a native realization path, such as `@maven` or
`@homebrew`, fails closed instead of falling through to Nix.

Core and adapted packages can be realized without an installed Nix executable.
A reference without a pinned compatibility output reports **E1272**; foreign
flake projection uses the bounded native evaluator and reports **E1256** for
unsupported expressions. Package search and information commands read local
`.jet/discovery/index.jsonl`, provider fixtures, and Hangar metadata only;
they do not fetch. `jet env info [--env <name>] [--preset <name>] [--json]` is a
read-only report of one selected environment plan: package references, typed
service facts, jobs and checks, variables with source labels, managed files,
and integrations. It does not realize, start, or apply anything.
`jet env fetch-toolchain` downloads this jet's C toolchain pack into the Hangar
ahead of the first `jet cc`, so later C builds work offline
([`Reference/cc-driver.md`](cc-driver.md)).

The selected environment facts are also available through the existing LSP
resource bridge as `jet://environment` via `resources/list` and
`resources/read`; the bridge remains read-only and does not enter the lifecycle.

### Workspace overlays

`workspace.jet` may carry reviewed overlay policy inside `workspace: module`.
An `overlay <name> { ... }` records provider and channel swaps, package-local
source/version/flag/patch changes, and `allowUnfree` decisions. For example,
`Provider.nixpkgs(channel: "plasma-beta")` selects a provider channel and
`package("foo").patches += [patch("patches/foo.patch")]` records a deterministic
source patch. Workspace-wide unfree review uses `policy.allowUnfree`.
`jetpack override draft <ref> --patch <file>` writes source policy only; it
does not create hidden state. Patch application is deterministic unified-diff
application. `jetpack explain package-overlay:<overlay>:<package>` reports the
provider, channel, policy fingerprint, and update command from that source
policy.

### Explanations, provenance, and offline operation

Recipe failures retain per-step logs and scratch in Hangar-managed storage.
`jet logs <pkg>` and `--shell-on-fail` identify the failure surface.
`jet explain <ref>` reports store identity, provider facts, dependency and
closure edges, liveness roots, and rebuild checks. The causal forms
`jet explain why-depends|what-depends|closure|why-live|rebuild <ref>` select
one view, and `jet explain <ref> --json` emits the stable `jet.report/v4`
projection. `jet inspect provenance` reads the one lock-backed provenance
record for each dependency and shows integrity, transparency, publisher, and
build-attestation facts; present evidence is labeled `verified` or `recorded`.

Mutation output plans before applying. `-y` and `--yes` are equivalent; a
non-interactive mutation without either prints the plan and makes no change.
The plan rows use `+`, `-`, and `~` in colored and plain output.
One-shot Jetpack commands are user-owned and coordinate with file locks; they
do not require a resident daemon, a root-owned Hangar, or a privileged helper.
Recipe actions run in the same native sandbox as build actions. On a host
that cannot enforce it, a recipe action is refused with **E1275** and never
runs unsandboxed. When policy doesn't require the sandbox, **L0205** warns of
this beforehand.
A policy that requires the sandbox reports **E1275** before anything starts.

`jet trust list`, `jet trust explain [<grant>]`, `jet trust grant <grant>
[--scope user|repo]`, and `jet trust revoke <grant>` operate on package, build,
environment, service, image, and fleet authority grants. Trust decisions
are `allow`, `prompt`, or `deny`; provenance requirements are `none`, `logged`,
or `attested`. The grant store accepts the existing `hash:` and `pattern:`
records. A `package.jet` authority policy may set `authority.trust`
defaults and per-profile, service, provider, and `require` decisions. An absent
`require` means `none`; unknown authority fields are manifest errors.
Lock-backed provenance reports integrity, transparency, publisher, and
build-attestation facts; present evidence is labeled `verified` or `recorded`,
and integrity failures remain **E1204**. Lints warn by default, while
`package.jet` policy can deny named lints and produce **E1293**; a tidy error
(an unused local, an unreachable arm) never stops `jet run`, `jet dev` or
`jet test`, and fails `jet check` and `jet build`. An unused import (L0103),
an unused private function (L0104) and the other cleanup, style and cost lints
(../diagnostics.md) are warnings that `jet fix` prunes where a Safe edit
exists and that `--deny-warnings` refuses; a `--release` build keeps them
advisory. Host policy can narrow but not widen that rule.

Once a package is realized, realize-class operations can reuse it with
`--offline`. Network-class operations reject `--offline`; a missing local
object reports **E1276** rather than fetching.

### Services, secrets, and vault keys

An environment may declare project-local development services:

```jet
services: {
    database: { enable: true },
}
```

They are managed with `jetpack services up`, `down`, `health`, `logs`, and
`wait`. They are project-local processes, not system services.

A `secrets` map contains secret metadata or a read-time composition. The
compiler checks declaration types, duplicate names, environment labels,
policy/generator shapes, placeholders, input names, and composition cycles. A
known profile checks allowed environments; a dynamic profile defers that check
to activation. A missing required entry reports **E1263** with its name and
environment. Compositions resolve on each `core.crypto.vault.get` read and
derive the result in memory. Plans, diagnostics, logs, fixtures, snapshots,
and audit events contain names and sorted input names, never secret values.

`core.crypto.vault` persists `SigningKey` and `X25519SecretKey` behind immutable
`KeyRef<T>` handles. Reads, preparation, authorization, and commits require
`Secret`. Mutation is a compare-and-swap sequence: prepare a five-minute,
move-only `MutationPlan<T>`, authorize its exact native preview into a one-use
`VaultWrite<T>`, then consume the write and plan in order. Rotation creates a
new generation and retires the previous active generation; an exact retired
reference still loads, while a revoked reference fails before key bytes are
copied.

String secrets and typed keys share the age-encrypted `.jet/secrets.age`
artifact but use separate namespaces. Its authenticated plaintext is the
bounded `JVLT` version-2 format. The canonical `JVKW` version-1 envelope is the
portable backup format: recipient mode wraps an independent backup key for
1–16 sorted X25519 recipients, while passphrase mode uses fixed Argon2id
parameters. Both modes authenticate source repository, name, generation, record
hash, and concrete key type. Import decrypts into a short-lived
`WrappedImportPlan<T>` and then reuses native authorization and compare-and-swap
commit; same-origin imports are idempotent and revoked origins cannot reactivate.
Secret-dependent open failures collapse to `KeyWrapError.OpenFailed`. Raw
32-byte import is available only in an audited `#Raw` region. Headless
mutation requires `jet trust grant vault.write:<repository_uuid>`; source,
workspace, environment, DAP, and stdin are not write authority.


## Inline package context

A single-entry `.jet` file may carry package context in one leading `package`
block:

```jet
package: {
    name: "inline-demo"
    version: "0.1.0"
}

helper: fn() -> String {
    "same package"
}

run: fn() {
    print(helper())
}
```

The block is structural context, not a second Package grammar. The loader
extracts its body bytes and spans and passes the body to the same
`PackageFacts` parser used for `package.jet`. The ordinary parser, formatter,
and LSP mask only those bytes, preserving offsets; they do not reimplement
Package fields. `priv(package) module` keeps package-scoped privacy.

Only one inline block may appear, and it must precede every other top-level
declaration. A byte-zero `#!/...` launch header may precede it. An
unbalanced block is E1362, a non-leading block is E1360, and a duplicate is
E1361. A balanced block's field errors are the diagnostics `package.jet`
reports for the same body (an `authority:` field error is E1221 at the
carrier file), never a generic wrapper. Coexistence with a project
`package.jet` is E1363. The file otherwise
has normal single-file package context and does not create a synthetic
manifest.

## Inline script dependencies

A manifest-less `.jet` script may begin with an inline dependency:

```jet ignore
// stats.jet
use textkit#1.4

run: fn() {
    print(textkit.wrap(input.join("\n"), width: 72))
}
```

`pkg#version` is the `#` directive-plane selector. The selector is dotted
numeric text such as `1.4` or `1.4.2`, not an operator range, and applies only
to a single-segment package name. `core.files#1.0` is not a package dependency.

`jet run stats.jet` collects inline references from the entry file and resolves
them into the module search from a matching copy under
`.jet/inline-deps/<name>/<version>/` or the documented fixture override, and
last from the first-party battery of that name, when its package.jet declares a
version the selector matches, as a version dependency in package.jet resolves.
A loose file therefore uses a battery with `use web#0.1.0`. Jet carries its
batteries inside itself, as it does Core, and writes them once to
`<cache>/jet/sources/batteries/<hash>/`; a battery needs no network and no
source tree. `JET_TOOLCHAIN_ROOT` takes them from that tree's
`Jetpack/Provider/Batteries/` instead. On
its first run, a reference to a package no local copy knows is fetched through
the configured package registry on the same path as `jet fetch --lock`: the
artifact is verified, ingested into the Hangar, copied to
`.jet/inline-deps/<name>/<version>/` and locked in `stats.jet.lock`, with no
`jet add` step. Later runs resolve from that copy offline. A local package
stays authoritative: when it has no matching version, the registry is not
asked. Resolution never executes dependency code. A reference that still
doesn't resolve, or one `jet check` or `jet build` meets without a local copy,
is E1253.

An exact `major.minor.patch` selector is pinned. A looser selector such as
`1.4` is accepted but emits L0203 until
`jet fetch --lock stats.jet` writes `stats.jet.lock`. The sidecar records the
script content hash, resolved versions, and content hashes; editing the script
makes the lock stale. `jet init stats.jet` lifts inline references into the
manifest's `deps` block without discarding their declarations.

