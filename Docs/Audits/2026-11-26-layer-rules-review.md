# Layer rules design review (2026-11-26, remediated)

Adversarial design review of P22 (*Layer rules*,
`Docs/Proposals/2026-11-24-greenfield-language.md:575`) and C47
(`Docs/Audits/2026-11-24-greenfield-language-review.md:700`), remediating
the initial implementation's unballoted syntax drift, duplicated Core layer
mechanism, and 25 copied compiler manifest tables.

**Verdict: holds after cutover** — adopt owner-approved P22 top-first ordered
list syntax `layers: [ui, app, domain, storage]` (with grouped multi-module
entries `[services: ["core.http", ...], ...]` inside the same ordered list),
fold `CoreLayers.jet` and `request.core_layers` into the single mechanism in
`PackageLayers.jet`, and replace the 25 drifting compiler manifest copies with
workspace `layers:` inheritance owned solely by `Compiler/package.jet`.

## 1. Prior art and why Jet's design takes this shape

| System | Mechanism | Strength | Failure mode Jet avoids |
|---|---|---|---|
| **Go `internal/`** | Compiler-enforced directory visibility rule (`a/b/internal/c` importable only under `a/b`). | Zero boilerplate; enforced directly by the compiler at load time. | Cannot express a multi-tier linear stack across sibling modules (`ui -> app -> domain -> storage`) without nesting every lower tier inside a higher one. |
| **Rust workspace crate DAGs** | Cargo refuses dependency cycles between workspace crates; `pub(crate)` scopes within a crate. | Prevents cycles across crate boundaries with zero runtime cost. | Has no single declarative layer order across crates or intra-crate modules; teams drift into ad-hoc `Cargo.toml` edges or bolt on external lints (`cargo-deny`, `cargo-depgraph`). |
| **ArchUnit** (JVM) | Declarative `layeredArchitecture()` rules asserted in unit tests over compiled bytecode. | Concise top-down layer declaration and expressive reporting across all violations. | Runs as reflection-based post-compile tests rather than compiler-enforced load checks, requires test scaffolding, and fails only when that specific test suite runs. |
| **Java JPMS** (`module-info.java`) | Explicit per-module `requires` / `exports` declarations checked by `javac` and the JVM. | Enforces hard module boundaries at compile and link time. | Forces every module to hand-maintain its own dependency allowlist instead of declaring one ordered stack; adds runtime module-layer complexity. |
| **Bazel package visibility** | Per-package `visibility` attributes and `package_group` lists in `BUILD` files. | Scales to large monorepos with fine-grained package boundaries. | Scatters layer policy across dozens of package files unless centralized—the exact drift trap Jet's initial 25-manifest copy repeated. |

Jet combines the strongest parts of these five systems without their failure
modes: a **single top-down ordered list** (`layers: [ui, app, domain, storage]`,
or grouped entries in workspaces/Core) declared **once** in `package.jet` (and
inherited by workspace members), enforced **by the compiler during load** in
one pass with zero runtime representation.

## 2. Where layer rules live and what gets deleted

### Existing surfaces before remediation

| Area | Location | Problem identified by audit |
|---|---|---|
| Manifest parser | `Jetpack/PackageModel/Source/Manifest/PackageParse.jet` | Parsed an unballoted lowest-first record form `layers: { storage: [...], ui: [...] }` instead of P22's top-first ordered list `layers: [ui, app, domain, storage]`. |
| Core layer checker | `Compiler/JetDriver/Source/Driver/CoreLayers.jet`, `Identity.jet` (`request.core_layers`), `Request.jet`, `Host.jet`, `Pipeline.jet` | Second independent layer checker and separate `request.core_layers` pipeline duplicating longest-prefix lookup and ordering logic outside `PackageLayers.jet`. |
| Compiler manifests | `Compiler/package.jet` plus 24 `Compiler/*/package.jet` files | Copied the 7-layer compiler table 25 times across member manifests so any layer edit drifted immediately across packages. |
| Package layer checker | `Compiler/JetDriver/Source/Driver/PackageLayers.jet`, `Loader.jet` | Enforced lowest-first ordering (`to_layer <= from_layer`) and had no workspace `layers:` inheritance from a parent workspace `package.jet`. |

### Exact deletions and cutover

| Action | Files / symbols | Rationale |
|---|---|---|
| **Delete** | `Compiler/JetDriver/Source/Driver/CoreLayers.jet` | Eliminate the second layer mechanism; fold Core's check into `PackageLayers.jet` using the same manifest-loaded `packages` table and top-first lookup. |
| **Delete** | `JetDriverCompileRequest.core_layers` (`Identity.jet`), `core_layers` parameter (`Request.jet`), `facts.layers` pass-through (`Host.jet`), stale rows in `Tests/Guards/copy_ratchet/ceilings.tsv`, `Compiler/JetCLI/hot-text.list`, `Tests/compiler_data.tsv` | Remove all parallel Core-only layer plumbing; `jet check Core` loads `Core/package.jet` directly into `catalog.packages[0]` like any other package. |
| **Delete** | Duplicate `layers:` blocks in 23 `Compiler/*/package.jet` member manifests (`JetFoundation`, `JetLexer`, `JetParser`, `JetSema`, `JetEval`, `JetBackend`, `JetIR`, `JetWasm`, `JetWeb`, `JetPlugin`, `JetSemIndex`, `JetDebug`, `JetLSP`, `JetCanvas`, `JetRepl`, `JetDriver`, `JetTestKit`, `JetCLI`, `JetRuntime`, `JetQueries`, `JetImpact`, `Migrations`, `Prelude`) | Eliminate copy-pasted drifting tables; `Compiler/package.jet` is the single workspace source of truth, inherited automatically via `JetDriverAuthorizedSourceSnapshot.workspace_manifest`. (`Compiler/JetDevServer/package.jet` sits in a separate disjoint path boundary and drops its duplicate copy in the Wave 2 post-bootstrap cleanup.) |
| **Update** | `Compiler/JetFoundation/Source/Rings/ModuleLayers.jet`, `Jetpack/PackageModel/Source/Manifest/PackageParse.jet`, `PackageFacts.jet`, `InlinePackage.jet` | Adopt P22 canonical top-first ordered list syntax `layers: [ui, app, domain, storage]` and grouped multi-module list entries `layers: [services: ["core.http", ...], ...]`. Retain a temporary, explicitly scoped reverse-into-top-first compatibility branch for legacy `{ ... }` solely so the pre-patch stage-1 seed compiler can read `Compiler/package.jet` during self-host bootstrap and read untouched `Compiler/JetDevServer/package.jet`; Wave 2 flips `Compiler/package.jet` to `[...]`, drops `JetDevServer/package.jet`'s copy, and deletes the temporary branch. |
| **Update** | `Compiler/JetDriver/Source/Driver/PackageLayers.jet`, `Loader.jet`, `Identity.jet`, `Pipeline.jet`, `Compiler/JetCLI/Source/CLI/Request.jet`, `Host.jet` | Invert ordering check to top-first (`to_layer_index < from_layer_index` is upward), add workspace `layers:` inheritance from enclosing `members:` workspace `package.jet`, and route `jet check Core` through `PackageLayers.jet` over `load.packages`. |
| **Update** | `Core/package.jet`, `Examples/Modules/Packages/LayerRules/package.jet`, `Tests/UI/import_points_up_a_layer/*`, `Tests/UI/CoreLayerUpwardName/*`, `Tests/Cases/Layers/*`, `Compiler/JetDriver/Tests/PackageLayers.jet`, `Compiler/Prelude/Diagnostics.jet` (+ regenerated `DiagnosticRows.jet` and `Docs/Site/Dist/e/*`), `Docs/Spec/spec.md`, `Docs/Spec/Reference/jetpack-epoch5.md` | Migrate all manifests, tests, examples, diagnostic wording (`"top to bottom"`), and spec/reference docs to the canonical P22 top-first syntax and single workspace table. |

## 3. Adversarial attacks on every design claim

### Attack 1 (Syntax): Why P22's top-first ordered list beats lowest-first records, and how multi-module layers fit cleanly
- **Attack.** The earlier implementation rejected P22's `layers: [ui, app, domain, storage]`
  without ballot approval because `Core/package.jet` used a lowest-first `{ ... }`
  record. Conversely, a flat-only list `[ui, app, domain, storage]` cannot group
  multiple modules or workspace packages into one shared architectural layer
  (e.g. `Core`'s `services`/`system`/`data`/`prelude` or `Compiler`'s 7-layer
  stack of 24 packages) without forcing artificial arbitrary ordering between
  siblings in the same tier.
- **Resolution.** Use P22's top-first ordered list `[...]` as the **one**
  canonical syntax and allow both forms of list element inside `[...]`:
  1. Single-module shorthand (bare identifier or quoted string):
     `layers: [ui, app, domain, storage]` — each item `x` defines layer `x`
     covering module prefix `x`.
  2. Grouped multi-module entry: `layers: [services: ["core.http", "core.web"], ...]` —
     names a layer covering multiple sibling module/package prefixes at the same
     rank.
  In both forms, index `0` is the highest layer and later entries are lower
  layers; imports may only point to the same or a later index
  (`to_layer_index >= from_layer_index`). Reading top-to-bottom matches how
  architecture diagrams and dependency arrows (`ui -> domain -> storage`) are
  written and reasoned about.

### Attack 2 (Self-host bootstrap): Can Wave 1 migrate `Compiler/package.jet` immediately without breaking `s0 -> s1`?
- **Attack.** During stage-1 self-hosting, the pre-patch seed compiler `s0`
  compiles `Compiler/build.jet`, whose package root is `Compiler/`. `s0`'s
  `Loader.jet` calls `s0`'s `pkg_parse_layers`, which rejects `[...]`.
  Flipping `Compiler/package.jet` to `[...]` before `s1` exists would break
  stage-1 bootstrap immediately. In addition, `Compiler/JetDevServer/package.jet`
  lies in a disjoint path boundary in Wave 1 and still carries a legacy `{ ... }`
  copy.
- **Resolution.** Two-stage self-host cutover:
  - **Wave 1**: Land P22 top-first `[...]` in the parser, loader, checker,
    `Core/package.jet` (read only by `s1`, not `s0`), examples, tests, and docs;
    delete all 23 touched duplicate `Compiler/*/package.jet` copies; enable
    workspace inheritance from `Compiler/package.jet`; keep a small, isolated
    reverse-into-top-first fallback for legacy `{ ... }` in `pkg_parse_layers`
    strictly for `Compiler/package.jet` during `s0 -> s1` and untouched
    `Compiler/JetDevServer/package.jet`.
  - **Wave 2** (once `s1`/`s2` is the active seed and the DevServer boundary
    closes): flip `Compiler/package.jet` to top-first `[...]`, remove the last
    duplicate from `Compiler/JetDevServer/package.jet`, and delete the temporary
    `{ ... }` fallback so only `[...]` remains.

### Attack 3 (One mechanism): Does folding `CoreLayers.jet` into `PackageLayers.jet` weaken Core checking or break `E1012`?
- **Attack.** `CoreLayers.jet` existed separately because Core modules can name
  `core.<area>` directly (or private `__core_<area>_<part>` helpers) without a
  `use` import, and `jet check Core` must report upward references without
  halting Core body type-checking. Folding naively into import-edge-only checks
  would miss unqualified/qualified `core.<area>` paths without `use` and break
  `Tests/UI/CoreLayerUpwardName`.
- **Resolution.** Delete `CoreLayers.jet` and `request.core_layers` completely.
  `jet check Core` loads `Core/package.jet` into `catalog.packages[0]` via the
  standard `Loader.jet` manifest path. `PackageLayers.jet` becomes the single
  owner of:
  1. The top-first longest-prefix layer lookup (`jet_driver_layer_lookup`) and
     upward direction check (`to_layer < from_layer`),
  2. General package import-edge enforcement (`jet_driver_check_package_layers`,
     emitting `E0646` and `StructureFactKind.ImportEdge`), and
  3. Core's non-stopping source-token check (`jet_driver_check_package_core_layers`,
     emitting `E1012` using `load.packages`'s `"core"` layer table instead of a
     second `request.core_layers` field).
  One manifest loader, one table (`JetDriverPackageInfo.layers`), one ordering
  engine, one module (`PackageLayers.jet`).

### Attack 4 (Single source of truth): How workspace inheritance avoids 25 drifting copies without leaking across unrelated packages
- **Attack.** Deleting `layers:` from 23 `Compiler/*/package.jet` manifests
  would silently disable layer enforcement on `jet check Compiler/JetCLI` and
  `jet check Compiler` unless member checks inherit `Compiler/package.jet`'s
  table. Conversely, naively inheriting any ancestor `package.jet` could leak
  an unrelated outer repo's layers into nested standalone fixtures or examples.
- **Resolution.** In `jet_cli_prepare_snapshot`, walk upward only to find an
  enclosing `package.jet` whose `members:` list explicitly contains the checked
  package's canonical root directory (matching Jetpack's depth-1 membership
  authority). Attach that manifest as `snapshot.workspace_manifest`. `Loader.jet`
  parses its `layers:` through the canonical `jet_driver_read_package_layers`
  and applies it to `packages[0]` whenever the member declares no `layers:` of
  its own. Standalone nested projects (like `Examples/` or `Tests/UI/` fixtures)
  are not listed in any enclosing `members:` list and never inherit outer layers.

### Attack 5 (C47a): Upward callbacks and dependency inversion
- **Attack.** Lower layers frequently need to invoke higher-layer behavior
  (progress callbacks, persistence hooks, UI notifications) without statically
  importing upward.
- **Resolution.** Holds as C47 noted: the lower layer defines a trait (or
  function type) and accepts an implementation injected from above; the higher
  layer imports the lower layer and implements the trait. Every static `use`
  points downward. Proved in `Examples/Modules/Packages/LayerRules/` and
  `Compiler/JetDriver/Tests/PackageLayers.jet`.

### Attack 6 (C47b): Test exemption vs inline `#Test` bypass
- **Attack.** Exempting any file containing `#Test` would allow a production
  module to evade layer enforcement by appending a single `#Test` block.
  Refusing upward imports in dedicated test files would block cross-layer
  integration tests.
- **Resolution.** Exempt only dedicated test files: paths under `Tests/` or
  `tests/`, files named `test.jet` / `*_test.jet` / `*_tests.jet` / `*.test.jet`
  / `*Test.jet` / `*Tests.jet`, or modules whose top-level items consist
  exclusively of `#Test` blocks (with no script body). Production modules with
  inline `#Test` blocks remain fully checked.

### Attack 7: One-pass reporting, duplicate assignment, unlisted modules, and zero runtime cost
- **Attack.** Stopping on the first violation slows architectural refactors;
  ambiguous layer assignments break determinism; forcing every entry point or
  external crate into a layer adds boilerplate; runtime layer checks would add
  cost and risk tier divergence.
- **Resolution.**
  - `jet_driver_check_package_layers` scans every loaded import edge and
    reports every `E0646` violation in one pass.
  - `pkg_parse_layers` rejects duplicate layer names, empty entries, and any
    module listed in more than one layer at manifest parse time.
  - Unlisted modules (e.g. `run.jet` or external dependencies) remain
    unconstrained.
  - Layer rules run strictly at load time before lowering and emit only
    `StructureFactKind.ImportEdge` facts; zero runtime code is emitted, and
    `-O0` / `-O1` / `-O2` execute identically.

## 4. Verdict

**Holds.** With P22's top-first `layers: [...]` syntax, unified enforcement in
`PackageLayers.jet` (deleting `CoreLayers.jet` and `request.core_layers`), and
workspace `layers:` inheritance owned solely by `Compiler/package.jet`, the
feature has one syntax, one checker, one source of truth per workspace, and
clean bootstrap safety across Wave 1 and Wave 2.
