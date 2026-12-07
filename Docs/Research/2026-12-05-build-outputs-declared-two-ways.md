# Build outputs declared two ways

Card #6367, criterion 9. This note answers the open question in section 3 of
`Docs/Audits/api-composition-2026-10-30.md` ("Not ranked: build outputs
declared two ways"). It compares the two ways a package declares what it
builds and recommends one. It is research, not a ballot. The recommendation
changes no ratified decision. The one point that would need a ballot is listed
at the end.

## The two mechanisms

**Manifest outputs.** A package names its products in `package.jet`:
`outputs: { log: .Library{entry: log} }`. The value is the closed `Output` sum
(D-SHAPE5b=A, spec "An `Output` is a closed sum"). It has nine cases:
`Library`, `Executable`, `Service`, `Check`, `Environment`, `Image`, `Bundle`,
`System` and `Fleet`.

- Every case has a `name:`.
- `Executable`, `Service` and `Check` name an `entry:` function. That
  reference is checked like any other: it is never a string.
- The zero-configuration build, `jet run`, `jet test`, the typed CLI and
  package facts (`CompilerPackageOutput{name, kind, entry}`) all read these
  values.

**Build-graph targets.** A `build: fn(b: Build)` registers targets with eight
methods: `b.add_executable`, `add_library`, `add_test`, `add_asset_bundle`,
`add_doc`, `add_install`, `add_package` and `add_publish`.

- All eight have the same parameter list: `name`, `sources: [String]`,
  `actions`, `deps`, `probes`, `toolchain` and `signing`. They return a
  `BuildTarget`.
- Each forwards to its own build-host import (`Build.add_executable`, and so
  on). They differ only in the kind string the host records.

## Usage in the tree (2026-12-05, `git grep` over `*.jet`)

| Mechanism | Form | Uses |
|---|---|---|
| Manifest | `outputs:` blocks | 147 files |
| Manifest | `.Executable{` / `.Library{` / `.Image{` / `.Check{` / `.Service{` / `.System{` / `.Environment{` / `.Bundle{` | 146 / 101 / 27 / 14 / 14 / 7 / 6 / 1 |
| Manifest | `.Fleet{` | 0 |
| Graph | `b.add_executable(` | 327 |
| Graph | `b.add_library(` / `add_package(` | 26 / 18 |
| Graph | `add_install(` | 3 |
| Graph | `add_test(` / `add_asset_bundle(` / `add_doc(` / `add_publish(` | 2 each |

Almost every `add_*` call is in a build-test fixture or in `Compiler/build.jet`.
Packages say what they produce in the manifest.

## Where they overlap and where they differ

| Question | Manifest `Output` | `b.add_*` |
|---|---|---|
| What it names | A product a user runs, links or deploys | A node in the build graph |
| How the code is found | `entry:`, a checked reference | `sources:`, a list of path strings |
| Kinds | Deployment shapes (service, image, system, fleet) | Graph verbs (test, doc, install, package, publish) |
| Who reads it | Zero-config build, run, test, CLI, package facts, LSP | Only the build plan of a package with a `build: fn` |
| Extensible by a package | No: the sum is closed | No: the eight methods are fixed |

Only `Executable` and `Library` appear in both. A package with a `build: fn`
that also lists `outputs:` declares its executable twice: once as
`.Executable{entry: …}` and once as `b.add_executable(name, [path], …)`.
Nothing checks that the two agree, and the graph form loses the checked
`entry:` reference (pillar 2, pillar 8).

The eight `add_*` methods are the pattern pillar 9 retires. They are siblings
that differ only in a constant (the kind), so "a target of a kind chosen at
run time" has no route. The audit's `constant_siblings` lint would report
them.

## Options

**A. Keep both and document the layering.** The manifest is the product layer
and `b.add_*` is the graph layer. This is cheap, but the double declaration and
the unchecked `sources:` strings remain.

**B. One product declaration: the manifest. The graph refers to it.**

- `Output` values stay the only way to declare a product.
- A `build: fn` gets the `BuildTarget` of a declared output from
  `b.output(CLI)`. It then adds steps, probes, toolchains and signing to that
  target, and never declares the product a second time.
- Targets that are not products (a host-only tool, a generated-code step) use
  one graph primitive, `b.target(name, sources, *, kind: BuildTargetKind{.Executable}, actions:, deps:, probes:, toolchain:, signing:)`.
  It replaces the eight `add_*` siblings, as pillar 9 asks.

**C. One graph declaration: `b.add_*`.** The manifest `outputs:` is removed and
every product is declared in `build: fn`. This contradicts D-SHAPE5b=A. It also
loses the checked `entry:` reference, and it makes the zero-configuration
build need a `build: fn`. Rejected.

## Recommendation: B

- **It keeps one way to mean it** (Law 8, I8). A product is declared once, with
  a checked entry. The build graph adds only what the manifest cannot say:
  steps, probes, toolchains and signing.
- **It follows pillar 9.** One typed primitive with a kind option replaces
  eight constant siblings. The common call, `b.output(CLI)` or
  `b.target("tool", ["tool.jet"])`, stays short.
- **It costs little.** 327 of the 382 `add_*` calls are `add_executable`. Most
  sit in fixtures that already declare a matching `.Executable` output, or that
  can declare one.
- **It keeps D-SHAPE5b=A.** The `Output` sum stays closed, and
  `BuildTargetKind` lists only graph kinds.

Pillar 5's concern, that a closed sum means no package can add an output kind,
is left open by B. Opening the `Output` sum to package-defined kinds (for
example a `#Output` marker on a struct that implements an `OutputKind` trait)
would amend D-SHAPE5b=A. That needs an owner ballot of its own. It is
independent of B, because B neither opens nor closes the sum further.

## Proposed follow-up cards

1. Add `b.output(output) -> BuildTarget` and the single
   `b.target(…, kind:)` primitive. Migrate the `add_*` callers and delete the
   eight siblings (pillar 9, Law 8).
2. Report a `build: fn` that declares, with `b.target`, a product its package
   already lists in `outputs:`, naming both sites.
3. Ballot: package-defined output kinds (amends D-SHAPE5b=A, pillar 5).
