# Foreign bridges and data-schema binders

This reference documents Jet's foreign-bridge architecture and its built-in
data-schema binders, built on the foreign-boundary model in
[the language specification](../spec.md#foreign-function-interfaces).

## Compiler boundary and `jet inspect bind`

The compiler ships **no** built-in foreign-language or header binders. Running
`jet inspect bind` (or its alias `jet bind`) dispatches only data-schema
binders:

```text
jet inspect bind <json|csv|sql|xml|proto> <input> [--type <Type>] [-o <output>]
```

Foreign languages and native headers are bound by external bridge packages
declared in `package.jet` `deps:`. The CLI dispatch and usage text live in
[`InspectB.jet`](../../../Compiler/JetCLI/Source/CLI/InspectB.jet).

## External foreign bridge packages

A foreign bridge is an ordinary Jet package that combines three Core
primitives:

1. **Child `FFI` effect.** The bridge declares a child effect of the Prelude
   root `FFI` effect (`#Effect(parent: FFI) FFI: trait {}`). Because `FFI` is a
   child of `Unsafe` in the effect hierarchy, calls carrying `<lang>.FFI` or
   `<lang>.FFI("<lib>")` inherit `FFI` and `Unsafe`: denying `FFI` (`!FFI`) or
   `Unsafe` (`!Unsafe`) rejects every foreign call regardless of bridge package,
   while denying `<lang>.FFI` or `<lang>.FFI("<lib>")` narrows to that package
   or library.
2. **Pure compile-time expansion (`DSL` + `ExpandItems`).** The bridge defines
   a declarative `DSL` type implementing `ExpandItems` with
   `Data: ForeignLinkRequest`. Both `expand_items` and `expand_data` stay pure
   (`-[]>`) with zero host tool execution: `expand_items` emits checked Jet
   records, `#Import` extern declarations, and typed safe wrappers;
   `expand_data` emits typed native link inputs and compile-time provenance.
3. **Typed native link contract (`core.compiler.foreign_link`).**
   [`ForeignLink.jet`](../../../Core/Compiler/ForeignLink.jet) defines
   `ForeignLinkRequest` and `ForeignLinkKind` (`Static`, `System`,
   `BuildArtifact`). `ForeignLinkRequest` carries the logical `library`,
   `dep_key`, `archive`, `headers`, `search_paths`, `direct_links`,
   `transitive_links`, `link_args`, `bridge_package`, `bridge_version`,
   `source_digest`, `target`, and `toolchain_fingerprint`. The build stage
   resolves declared `package.jet` `deps:` and authorized `build.jet` producers
   under `Exec` and `FS`, folding toolchain and header fingerprints into native
   archive provenance while keeping Jet source compilation uncached.

Three reference bridge packages ship under `Jetpack/Bridges/`:

### C (`Jetpack/Bridges/C`)

- **Package:** [`Jetpack/Bridges/C`](../../../Jetpack/Bridges/C) (`package: "c"`).
- **Effect:** `#Effect(parent: FFI) FFI: trait {}` (`c.FFI("<lib>")`).
- **Surface:** `CHeader` (`DSL` + `ExpandItems<Data: ForeignLinkRequest>`) parses
  C header declarations in pure Jet and emits `#Layout(c)` structs, opaque
  handle wrappers, `#Import c.<lib>: module { ... }` extern declarations, and
  typed `-[c.FFI("<lib>")]>` wrappers. When zero prototypes bind, `expand_items`
  reports `E3208` naming each skipped declaration and its reason.

### Python (`Jetpack/Bridges/Python`)

- **Package:** [`Jetpack/Bridges/Python`](../../../Jetpack/Bridges/Python) (`package: "python"`).
- **Effect:** `#Effect(parent: FFI) FFI: trait {}` (`python.FFI("<mod>")`).
- **Surface:** `PyBridge` (`DSL` + `ExpandItems<Data: ForeignLinkRequest>`)
  accepts top-level typed scalar `def name(p: int|float|bool, ...) -> int|float|bool:`
  declarations with bridge directives (`module:`, `dep:`, `mode:`, `runtime:`,
  `source:`, `target:`, `toolchain:`).
- **Boundary:** Supervised out-of-process worker isolation
  (`PyExecutionMode.SupervisedWorker`) is the default; in-process CPython
  embedding (`PyExecutionMode.InProcess`) is opt-in via `mode: inprocess`.
  Generated code scrubs `Unsafe` once inside the bridge wrapper while keeping
  `python.FFI("<mod>")` visible on every public wrapper and laundering worker
  faults into `PythonError` (`CallFailed`, `WorkerCrashed`, `Timeout`,
  `InvalidResponse`). `expand_data` emits a `ForeignLinkRequest` referencing
  `python3` (`c@system`).

### Rust (`Jetpack/Bridges/Rust`)

- **Package:** [`Jetpack/Bridges/Rust`](../../../Jetpack/Bridges/Rust) (`package: "rust"`).
- **Effect:** `#Effect(parent: FFI) FFI: trait {}` (`rust.FFI("<crate>")`).
- **Surface:** `RustBridge` (`DSL` + `ExpandItems<Data: ForeignLinkRequest>`)
  parses crate declarations referencing `rust@"<path>"` or pinned
  `rust@"<crate>@<version>"` dependencies, owned foreign handles with
  infallible `Close.close(^^self)` and optional consuming `finish(^^self)`, and
  typed `#Import rust.<crate>: module` bindings with `-[rust.FFI("<crate>")]>`
  wrappers, preserving the canonical `E0701`–`E0705` Rust foreign diagnostics.

## Data-schema binders

`jet inspect bind json|csv|sql|xml|proto <input> [--type <Type>] [-o <output>]`
reads a data schema or sample and writes ordinary Jet source. The output uses
one `#Codable` struct per record and adds `#Rename` when a wire key is not a
valid Jet name. The default destination is
`.jet/bindings/<sanitized-input-stem>.jet` under the selected project root;
`-o` selects another path. The binder does not import the file for the author:
read it, commit it, and own it as source, including any hand edits.

Each generated file begins with provenance containing the exact command, input
path, input `sha256`, format, and one `inference` line for every rule applied.
Command and path fields are escaped so a hostile file name cannot inject Jet
source. Regeneration is explicit. Writing the default destination with a
different recorded command is `E2104`, an unreadable input or unwritable output
is `E2105`, and an invalid schema or input with no record is `E3208`. The
data-schema binder implementation and CLI dispatch live in
[`Bindings.jet`](../../../Compiler/JetCLI/Source/CLI/Bindings.jet) and
[`InspectB.jet`](../../../Compiler/JetCLI/Source/CLI/InspectB.jet).
