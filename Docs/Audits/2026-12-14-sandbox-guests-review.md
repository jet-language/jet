# G4 sandbox guests: pre-build adversarial design review

Date: 2026-12-14. Card: G4 "Restricted code and sandbox guests: one sandbox
package kind, lent Authority, scoped file access and the Capabilities run case".
Tree reviewed: `dev` worktree at `743ace5c7a0` (Batch-21), read-only. Every
file and line cited below was read in this session unless it is marked
**unverified**. No build, suite or benchmark was run, and nothing was written to
Tower.

Method: I read the card, its two ratified rulings (sandbox guest form and
workspace API) and the rulings they rest on (portable format, plugin engine,
`core.mod` retirement, file scope, sandbox word, authority roots, authority word,
embed surface). Then I read the live engine, host, Core, sema, package model,
spec, tests and examples, and attacked each claim the card makes against that
code.

---

## 0. Verdict in one paragraph

The card cannot close as written, and half of it should not be built yet.
Criteria c7, c8, c10, c11, c13 and c14 name Component artifacts. The ratified
sandbox-guest ruling explicitly says to amend those criteria before their proofs
change, and it requires a "verified portable Jet artifact" whose format belongs
to a G5 card that is **frozen**. That is an owner scope gate, not an
implementation detail.

Three parts can and should be built now, because they are defects in the shipped
`core.plugin` path whatever the artifact turns out to be:

- **c9: one file-policy kernel.** There are four implementations today, and two
  of them give the same path string different meanings.
- **c6: the sandbox diagnostics.** E1257 is reused for about ten meanings, and
  E1258/E1259 do not exist.
- **The import broker and lend semantics.** Rights are inferred from the leaf
  of an import's name. The needs ceiling is the *host's* manifest, or an
  environment variable. The artifact read and the guest's lent authority are one
  value.

The deepest finding is about confinement:

- **FileScope does not confine in-process code.** `Authority.from_rights` and
  `Authority.workspace` can be minted with no effect, and `FileScope` methods
  require bare `FS.Read` in the caller's row anyway. So "restricted code" holds
  no less ambient power than its row already gives it. FileScope is
  least-privilege hygiene, not confinement.
- **The two plugin load paths are isolated differently.** Literal-path guests
  are compiled into the host by the host optimizer with no machine-code check.
  Runtime-path guests go through the independent verifier, and that verifier
  only targets x86-64.

Each of these needs a ballot or a new criterion, listed in §5.4.

---

## 1. Grounded current state

### 1.1 Criteria evidence at `743ace5c7a0`

Each cell is a finding about the tree at that commit, not a work state.

| Criterion | What it needs | Evidence at `743ace5c7a0` |
|---|---|---|
| c1, c3, c5, c12, c18 | — | the card carries recorded evidence for these; this review did not re-run it. c12's interface wording is named for amendment by the guest ruling |
| c2 | `cases Authority/d_found_sandbox1_contract` | no such case exists (glob of `Tests/**/*andbox*`, `Tests/Cases/Authority`) |
| c4 | "wasm" only for the browser ISA; guard `sandbox_package_kind_word` | the guard exists, but the guest ruling keeps external WebAssembly Components in `core.plugin`, so the wording rule needs amending (§5.4 B7) |
| c6 | E1257/E1258/E1259 rows say sandbox | E1258/E1259 are absent from `Compiler/`; E1257 is overloaded (§1.8) |
| c7 | golden `Foundations/SandboxFSRead` | no `Examples/Foundations/` exists; no sandbox build target exists |
| c8 | Component guest exports a Codable record list | the engine has no list/record parameter lowering (§1.6) |
| c9 | one canonical resource, no-follow, IOError policy on every tier | four policies exist (§1.4) |
| c10 | `Foundations/Sandbox` golden + `sandbox_service_execution` | no target exists; the guest ruling amends this criterion |
| c11 | `Tests/Run/Foundations/Capabilities` loads `guest/build/capability_guest.wasm` | no target builds that file; the criterion also conflicts with c17 (§1.11) |
| c13 | `targets: [sandbox]` builds or is refused with a registered error | the manifest accepts it, but no build target exists (§1.2) |
| c14 | no prebuilt `.wasm` in Examples | 4 tracked `.wasm` files are in Examples (§1.12) |
| c15 | map four 2026-09-01 authority-boundary defects | `Docs/Audits/security-closure-2026-09-02.md` exists; **this review did not map the four entries** |
| c16 | 13 roots, FFI root, `FFI.Go` leaves | `Compiler/Prelude/Effects.jet:83-95` gives `FFI` `parent: Unsafe` (§1.9) |
| c17 | no "capability" word; guard `no_capability_word` | the guard's scope excludes the runtime and Core (§1.11) |
| c19 | 13 known-failing rows | most fail with `needs core.process.workspace (E1004)`; the workspace ruling says to keep `Authority.workspace()` and repair the callers |

The card's own 2026-12-04 log already records the second policy in
`pg_scoped_read`, the c16 owner question, and that c7, c8 and c10–c14 are blocked
on a sandbox target. This review confirms all three and adds §1.3–§1.7.

### 1.2 There is no sandbox build target

- **Registered and parsed, but never built.**
  - `Compiler/JetFoundation/Data/Syntax/JetpackConfig.jet:630` registers
    `TARGET_SANDBOX: "sandbox"`.
  - A **duplicate registry row** sits at
    `Jetpack/Foundation/Source/SyntaxRegistry.jet:975`. Two sources of truth for
    one word is an I8 smell; the duplicate belongs to whichever card owns
    registry dedup, and this review only flags it.
  - `Jetpack/PackageModel/Source/Manifest/Blocks/Targets.jet:257-262` parses
    `PackageTarget.Sandbox{export}`.
  - `PackageViews.jet:255` and `BudgetSpecs.jet:955-957` carry a `.Sandbox`
    class.
- **No CLI or driver route.** No code under `Compiler/JetFoundation/Source/Target`,
  `Compiler/JetDriver`, `Compiler/JetCLI/Source/CLI/Host.jet` or
  `BuildOptions.jet` routes a sandbox build. `CLICommands.jet:790` has only
  `repl --sandbox` (`ported: false`).
- **Already recorded as unbuilt.** The known-failing row for
  `LibraryOutputs/component_build_load_and_foreign_call_are_one_surface.case`
  records `jet build --target sandbox` as E2104 "not built yet".
- **What does exist: a Jet-emitted portable module.**
  - `Compiler/JetCLI/Source/CLI/BuildWasi.jet` and
    `Compiler/JetWeb/Source/Web/Wasi.jet:1-6,81` link the shared-IR program
    partition with the prebuilt runtime partition into one self-contained core
    module. Its only imports are `wasi_snapshot_preview1`, and every `rt.*`,
    `host.*` and `c.*` import resolves to merged internals or a WASI bridge.
  - This is the only path today from Jet source to a portable, verifiable code
    image produced by the one backend. §3 builds on it.

### 1.3 The engine, and two different isolation stories

- **`Compiler/JetPlugin/Source/Plugin/`:**
  - `Component.jet` (476 lines): flattens a Component subset to `PlugFlat`.
  - `Translate.jet` (1395 lines): Wasm → JetIR with bounds checks, fuel at
    entry and loop heads, and a depth bound.
  - `Verify.jet` (3037 lines): an independent **x86-64** machine-code verifier.
  - `Link.jet`, `Descriptor.jet`, `Interface.jet`.
- **Host:** `Compiler/JetRuntime/Source/PluginHost.jet` (3871 lines).
- **Literal-path guests are translated into the host module at build.**
  `Link.jet:1-46` (`jet_plugin_link`) reads each artifact under the entry
  package root, flattens and translates it into *this module's own functions*,
  and gives the guest entry a body. The host optimizer then compiles guest IR
  together with host code at the host's level.
- **Only runtime-path guests reach the verifier.** The one call to
  `plug_verify_module_helpers` in `Compiler/` is
  `Compiler/JetCLI/Source/CLI/Host.jet:5856`, inside the runtime-path
  verification child. It is followed by an export cross-check against the raw
  Component bytes (`:5859-5866`).
- **Consequence.** A bounds check the translator inserts in a literal guest can
  be removed or mis-moved by an O2 pass (bounds-check elimination, LICM, GVN),
  and nothing at the machine level catches it. The runtime-path ruling's safety
  argument ("74 unsafe mutations refused") applies only to the runtime path.
- **Host and OS coverage.**
  - No aarch64/arm64 handling appears in `Link.jet`, and a search of
    `Compiler/`, `Core/Plugin` and `Docs/Spec` for aarch64/arm64 next to
    "plugin" found nothing.
  - The host uses Linux-only calls: `openat2` in `pg_open_beneath` (`:1216`) and
    a memfd seal (`pg_seal_and_map_code`, `:2798`).
  - **Unverified:** what `plugin.load` does today on a macOS, Windows or aarch64
    host.

### 1.4 File policy: four implementations, two meanings

| # | Where | Path meaning | Root symlink | Hard links | Changed during read | Portability | Error |
|---|---|---|---|---|---|---|---|
| P1 | `Core/Files/Files.jet` `scope_reads` 5380–5507; `scoped_read` / `_bytes` / `stat` / `list` 5519–5598 | request is relative **to the root**; `..` in a root skipped | refused (walks from `/` or `.` one component at a time, no-follow) | `links != 1` refused | id and size rechecked after the read | portable (`Directory`) | `IOError.PermissionDenied` |
| P2 | `PluginHost.jet` `pg_relative` 1042, `pg_open_dir` 1204, `pg_open_beneath` 1216, `pg_read_below` 1227, `pg_scoped_read` 1284 | a cwd-relative path must **start with the root text**; a root of `repo` or `.` admits any relative path | **followed** (`pg_open_dir`) | no check | no check | Linux `openat2` only | `PluginError` (Denied/Budget/Guest) + wire limit + deadline |
| P3 | `Jetpack/PackageModel/Source/Authority/SandboxAuthority.jet` (`NoFollowRoot`, `SandboxAuthority.lend`, `authorize_import`, `checked_file`) on `Authority/Resolver.jet` `AuthorityResolver` | resolver-defined | no-follow | resolver-defined | resolver-defined | Jet source | `SandboxAuthorityError` |
| P4 | runtime mediation of scoped rows (`Docs/Spec/spec.md` ~4180–4199) | as the kernel resolves it, **with links followed** | followed | — | — | per host | runtime stop |

- **P2 is live on three paths** (`PluginHost.jet:2860`, `:3037`, `:3823`):
  - the runtime-path artifact read;
  - the literal-path artifact re-read;
  - the guest's `read` import.
- **P3 has no caller.** No code calls `SandboxAuthority`. It is referenced by
  its own file and by four other places:
  - `Jetpack/Bootstrap/sources.list:279` (the source-list row);
  - `Tests/Guards/closed_lists/kernel.tsv:247` (a path row for
    `SandboxAuthorityError`);
  - a comment at `Compiler/JetFoundation/Source/Policy/Authority.jet:6`;
  - prose at `Docs/Proposals/Jetpack/portable-platform-specification.md:275`.

  It is also the only implementation of the *ratified* semantics:
  guest-declared needs, a tighten-only lend, and every lent right covered by a
  declared need. It is dead code holding the right design.
- **A concrete divergence the card's own run case trips.**
  `Tests/Run/Foundations/Capabilities/run.jet` lends
  `FS.Read("Tests/Run/Foundations/Capabilities")`, and the guest reads
  `inputs/allowed.txt`.
  - Under P1 that resolves to `…/Capabilities/inputs/allowed.txt` and is allowed.
  - Under P2 the path does not start with the root text and is denied.
  - The run case therefore encodes P1 semantics, while the code that would serve
    it is P2.
- **Multi-root ambiguity in P1.** A relative request is tried against each root
  in turn, so with two roots the file you get depends on the order of the
  canonical right list. That is not an escape, but it is a confused-deputy
  trap: a lender adding a second root can silently change which file an
  existing read returns.

### 1.5 Import authorization is a name heuristic

- **`pg_leaf_right` (`PluginHost.jet:1385-1410`)** maps an import's *leaf
  name* to a right:
  - `read`/`read_bytes` → FS.Read
  - `write` → FS.Replace
  - `connect`/`request` → Net
  - `run`/`exec` → Exec
  - Any other leaf is refused as "has no declared authority fact" (Guest).
  - So `wasi:io/streams.read` and `jet:host/files.read` reach the same file
    adapter, and the only thing standing between them is a shape check (one
    string in, string or `list<u8>` out, `:3804-3818`).
  - The spec says the opposite: new host imports require an explicit contract
    (`spec.md:6506-6507`).
- **`pg_preflight_with_needs` (`:1448-1499`)** checks each right against the
  **loading host package's** `authority.needs` and the lent wire authority, and
  refuses anything other than FS.Read as unsupported. It runs before start
  functions (correct).
  - The ratified model is the reverse: the *guest* declares needs, and the host
    lends a tightened Authority that must cover them.
  - `Link.jet:11-12` confirms the host-needs reading.
  - The card's own guest declares `authority: { needs: [FS.Read] }` in
    `Tests/Run/Foundations/Capabilities/guest/package.jet`, and nothing reads it.
- **`pg_host_needs` (`:1431-1446`)** reads the ceiling from the image part
  `jet.plugin.needs`, or under `jet run` from the `JET_PLUGIN_NEEDS`
  environment variable (gated on an auxv check). An environment variable
  setting a security ceiling is an ambient input. Impact is bounded, because the
  lent wire authority must still hold the right, but it is still a second
  source of truth.

### 1.6 Interface values: the spec promises more than the engine lowers

- **Scalars only.**
  - `Component.jet:394-403` (`plug_value_code`) supports primitives from Bool
    through String only.
  - `:445-456` (`plug_tuple_fields`) allows a tuple or record *result* only when
    every field is a non-char scalar.
  - `Interface.jet:93,130` reports list and option as interface gaps.
- **The spec claims more.** `Docs/Spec/Reference/packages-and-builds.md:254-256`
  says Codable records, lists, Option and Result cross the boundary.
- **The card's own run case is already beyond the engine.** The Capabilities
  run case calls `index(rows: [Row])`. c8 is a new engine feature (canonical-ABI
  list and record lift/lower with bounded copies), not a test.

### 1.7 Authority minting, FileScope, and confinement

- **Minting costs nothing.**
  - `Authority.from_rights` and `Authority.workspace` are `BuiltinStatics` rows
    (`Compiler/JetFoundation/Source/Registry/BuiltinStatics.jet:130-131`) with no effect
    requirement.
  - `Compiler/JetSema/Source/Sema/Statements/MarkedBlocks.jet:272` records their intrinsic effects as `[]`.
  - Their runtime routes are `jet_authority_from_rights`, `to_wire_into`,
    `with`, `without` and `workspace` (`Compiler/JetIR/Source/RuntimeRoutes.jet:165-169`).
- **Sema narrowing is real but only constrains narrowing.** E0712 lives in
  `JetSema/Source/Sema/Calls/Methods.jet:244-388`.
- **FileScope.**
  - `Core/Files/Files.jet:468` defines `FileScope{priv authority}`, with
    `scope(authority) -[FS]>` at `:1224`.
  - The scoped methods are `-[FS.Read]>` (bare).
- **Consequences:**
  1. **Restricted code can always go around the scope.** Code handed a
     `FileScope` (for example `index(lent: Authority)` in
     `Tests/Cases/Authority/DFilesScope1Contract.fixture/restricted.jet`) must
     already hold bare `FS.Read` in its row to call the scope. With that row it
     can call `core.files.read` directly, or mint
     `Authority.from_rights(["FS.Read(\"/\")"])`.
  2. **A narrowly granted dependency cannot use a FileScope at all.** Take a
     dependency limited by `grants: { lib: [FS.Read("docs/")] }`. A bare
     `FS.Read` need falls outside every scope (E0740 per `spec.md` ~4180), so
     the dependency cannot call `scope.read` at all. The two ratified mechanisms
     (scoped rows, opaque scopes) **do not compose**, which I8 calls a design
     defect.
  3. **Deriving a read scope costs too much.** `scope()` needs bare `FS`, which
     includes Replace, even though it performs no I/O.
- **Unverified:** whether the `Directory.open_directory` calls inside
  `scope_parents` are also checked against the run grant or a row in force. The
  cases in §5.3 must settle this.

### 1.8 Diagnostics (I4)

- **E1257 is reused.** `SandboxInterfaceChanged` is defined at
  `Compiler/Prelude/Diagnostics.jet:17189-17210`, meaning "interface changed
  incompatibly since the last frozen build". It is reported at
  `JetSema/Source/Sema/Calls/Plugin.jet:247, 250, 256, 439, 451, 458, 471, 555,
  575, 581` for different meanings: no export, not a method, trait must be
  concrete, and more. That breaks I4 ("never reuse a code for a new meaning"),
  and c6 cannot be met by rewording one row.
- **E1258 and E1259 are absent from `Compiler/`.**
  `Docs/Proposals/plugin-wasm-engine-2026-10-29.md:186-187` records them as
  retired. c6 names codes that no longer exist.
- **Codes that do exist:** E1260 `UnsupportedExportSignature` at `:17212`,
  E0711 `AuthorityHandleEscapes` at `:8372/8376`, and E0712
  `EffectWithoutAuthority` at `:8397/8401`.

### 1.9 Effect vocabulary (c16)

- `Core/Effects/Providers.jet` declares the service roots as `#Effect` traits
  with a host default and pure fakes. Its header comment (lines 4–11) says
  "declared ONCE here".
- The roots declared there: Net, FS, IO, Time, Rand, Env, Exec, DB, Log and
  Secret. Secret also appears in `EffectVocabulary.jet:187-221`.
- `Compiler/Prelude/Effects.jet:83-95` gives `FFI` `parent: Unsafe`, and binding
  packages declare `c.FFI` and `python.FFI`. c16's "FFI root with `FFI.Go`
  leaves" contradicts this. I did not re-derive the count of 13.

### 1.10 Effects and artifacts of `plugin.load`

- **The signature.** `Core/Plugin/Plugin.jet:46`:
  `load(path, authority, limits) -[Exec]>`.
  - `Limits` defaults: fuel 10M, memory 16 MiB, table 10k, timeout 1s.
  - `PluginError{Guest, Denied, Budget(PluginLimit{…}), Defect}`.
  - The module description still says "sandboxed WASM Component".
- **Exec is the wrong effect.** Running verified, fenced, in-process code does
  not start another program, yet the user must grant the broadest root
  (`Exec`) to run *untrusted* code. The example's comment even teaches this:
  "the package grants Exec". The incentive points the wrong way.
- **One Authority value serves two purposes.** The host reads the artifact with
  the lent authority (`pg_load_runtime` `:2852-2860` and `pg_load` `:3031-3037`
  both require FS.Read on the *lent* wire). The guest's `read` import is checked
  against that same authority (`:3823`). So:
  - To load `guest/build/x.wasm`, the host must lend the guest read access to
    the artifact's folder.
  - `Examples/Modules/Packages/SandboxMathKit` lends `FS.Read("repo")`, which is
    the whole working tree.
- **Literal paths re-read the file at run time** (`:3034-3045`: "the bytes must
  still equal the built artifact") even though the code was translated into the
  binary at build.
  - That adds a working-directory dependency. `SandboxMathKit.case:1` says
    "runs from the package directory", and `Link.jet:8-11` says the same.
  - It also adds a filesystem read to a load that needs none.
  - Installed binaries break when run from any other directory.

### 1.11 Spec, docs and examples that contradict the rulings

- **`Docs/Spec/Reference/packages-and-builds.md:215-304`** ("Sandboxed WASM
  packages") says:
  - the compiler builds no sandbox Component;
  - `plugin.load` takes a literal path;
  - preflight runs against the loading package's `authority.needs`;
  - only `read` imports are served.
  The first three contradict the guest ruling or the guest-declared-needs
  ruling, and the "WASM" wording conflicts with c4.
- **`Docs/Spec/spec.md`:**
  - `:4113-4152` puts effect scopes and the one `covers` rule in
    `jet.runtime.authority`. That is the right home for the policy kernel's
    rights side.
  - `:6506-6507` says a guest has no ambient authority. `pg_leaf_right`
    contradicts it.
- **Examples:**
  - `Examples/Modules/Packages/SandboxMathKit/run.jet:1` and
    `SandboxSource/package.jet:1` carry `c81:` criterion citations and "wasm"
    wording.
  - Neither `SandboxSource/package.jet` nor
    `Tests/Run/Foundations/Capabilities/guest/package.jet` declares
    `targets: [sandbox]`.
  - `SandboxMathKit.case` runs only `jet run` (O0).
- **c11 and c17 contradict each other.** c17 retires the word "capability". c11
  names the run case `Tests/Run/Foundations/Capabilities` and its artifact
  `capability_guest.wasm`.
  - `Tests/Guards/no_capability_word.jet:15-26` scans only
    `Compiler/Prelude/Diagnostics.jet`, `Compiler/JetSema/Source`, the driver
    loader and devtools.
  - It does not scan `Compiler/JetRuntime` (the `PluginHost` messages users
    actually see) or `Core/`.
  - `SandboxAuthority.jet:3` says "unrelated capability".
  - A `git grep -ic capabilit` over `Compiler Core Jetpack Docs/Spec Examples
    Tests` returns 1963 hits in 571 files. Most of them fall outside the guard.

### 1.12 Tracked binaries

`git ls-files` shows these tracked `.wasm` files:

- **Examples (c14 violations):**
  - `Examples/Modules/Packages/SandboxMathKit/mathkit.wasm` (25911 B)
  - `Examples/Modules/Packages/PluginDynamic/{Good,Missing,WrongType}.wasm`
- **Tests:**
  - `Tests/Run/Foundations/Capabilities/guest/hostile/capability_guest.wasm`
  - `Tests/Cases/Plugin/LoadRuntimePathChecksTrait.fixture/*.wasm`
  - `Tests/Cases/Authority/PluginLoadFailsAsAGuestLoadFaultWhenTheArtifactChangesAfterTheBuild.fixture/malformed.wasm`.
    This is not only a binary: the fixture (`guest.wat`, `main.jet`,
    `malformed.wasm`, `package.jet`) backs the case
    `Tests/Cases/Authority/plugin_load_fails_as_a_guest_load_fault_when_the_artifact_changes_after_the_build.case`,
    which asserts the literal-path runtime re-read that §3.4 deletes (see the
    Stage 3 cutover row).
  - `Tests/Fixtures/CompilerExtension/*.wasm`
  - `Tests/Cases/WebDev/JetDevStaticGeneratorServesReloadsAndWatchesInputs.fixture/widget.wasm`
- **Tools:**
  - `Tools/AgentEval/DomainFoundations/PrimCapabilities/Pkg/PluginSrc/Hostile/run.wasm`

The WebDev `widget.wasm` and the AgentEval `run.wasm` are outside `Examples/`,
so neither breaks c14, but both belong in the per-fixture review (A31). The
other tracked `.wasm` files
(`Docs/Site/Assets/Wasm/`, `Tools/Editors/Zed/`, and the web fixtures under
`Tools/Gauntlet/Entries/RunStageEntry/Fixtures/web/`) are not plugin guests and
are out of this card's scope.

`PluginFailure` already moved to `failure_guest.wat`, which is the pattern to
copy. There are about 25 `Tests/Cases/Authority/plugin_*.case` files: denial,
each budget, symlink outside the root, re-entry, retention, tuple return.
`Docs/Audits/2026-12-04-plugin-retention-receipt.md` shows flat retention over
100k rounds on O0, O1 and O2.

### 1.13 Rulings that bind the design (paraphrased)

- **Sandbox guest form:** `core.plugin` runs *verified portable Jet guests*
  under granted Authority; WASI Components stay an external export.
  - Amend c8, c11, c13 and c14 (and the related parts of c2, c7, c10 and c12)
    *before* changing their proofs.
  - Keep every security proof.
  - No interpreter and no second code generator.
- **Workspace API:** keep `Authority.workspace()`, `spec.under(policy)`, `.run()`,
  `.run_checked()`, `.spawn()` and `process.run_spec`; repair the test callers.
- **Portable format:** the host checks the artifact, grants each power and
  compiles it locally. The owner noted it "needs a MASSIVE amount of design
  work". It lives on a **frozen G5 card**: "Portable sandboxed app format",
  criteria c2, c3, c5 and c6 open.
- **Plugin engine:** the runtime-path load translates in a child, a separate
  machine-code checker checks the result, and the guest runs fenced in the host.
  There is no I9 exception.
- **Retired forms:** `core.mod` is retired (`core.plugin` is the one loader). The
  file-scope ruling makes FileScope opaque. The sandbox-word ruling sets the
  package-kind word. The authority-word ruling retires "capability".

---

## 2. Strongest existing solutions

| System | Mechanism | What Jet should take | What Jet must not copy |
|---|---|---|---|
| **Rust cap-std** (Bytecode Alliance; docs.rs/cap-std) | `Dir` handle as the only file authority. On Linux, `openat2(RESOLVE_BENEATH)` with a portable manual component-by-component no-follow walk as fallback. Ambient functions are a separate opt-in crate (`cap-std::ambient_authority()`) | The **handle is the authority** (no path prefix strings); one portable walk with a fast-path syscall; minting ambient authority is a *named, greppable* act | Opt-in only by convention: Rust still has `std::fs`, so cap-std confines only code that chooses it. That is Jet's §1.7 problem; Jet has rows and can do better |
| **WASI preopens / Wasmtime `WasiCtxBuilder::preopened_dir`** | Host passes directory handles at instantiation; the guest names paths relative to a preopen fd; the import table is closed and typed (WIT); fuel and epoch interruption bound time | Closed, **fully qualified, typed** import table; the authority list fixed at instantiation; guest-relative paths; deterministic fuel | WASI path resolution historically had symlink-escape bugs in hosts that resolved with the OS (fixed by moving to cap-std). Do not resolve guest paths with the kernel's following resolver (P4) |
| **Capsicum** (Watson et al., USENIX Security 2010) | `cap_enter()` removes global namespaces; only descriptors (with rights masks) remain; `openat` beneath a directory descriptor; rights can only be narrowed (`cap_rights_limit`) | Monotone narrowing on the handle itself; **no global namespace after entry**: the sandbox's whole world is its descriptor table | Process-wide mode switch; FreeBSD only. Jet's per-call row model is finer |
| **seL4** (Klein et al., SOSP 2009) | Capability derivation tree; mint (copy with fewer rights) and revoke; proved integrity and confidentiality | Minting is an *operation on an existing capability*, never from nothing; revocation follows derivation | A formal proof is not in scope; do not promise revocation semantics Jet cannot test |
| **Koka** (Leijen, POPL 2017) / **Effekt** (Brachthäuser, Schuster, Ostermann, OOPSLA 2020, "Effects as capabilities") | Effects are rows (Koka) or second-class capabilities in scope (Effekt); handlers *discharge* effects | Effekt's insight: **a handler/provider value in scope *is* the permission**, and a function that is not handed it cannot perform it. Jet's `#Effect` + `#Context` providers (`Core/Effects/Providers.jet:4-11`) are already this mechanism | Effekt's second-class restriction is a big language change; Jet does not need it if providers are opaque and minting is row-checked |
| **Roc platforms** (roc-lang.org) | An app has *no* effects except those its platform supplies; the platform is the only effectful code | Guest = "app", host = "platform": the guest's world is exactly the host-supplied imports, decided at build | Roc's host is native trusted code with no isolation boundary; that is unsafe for untrusted guests |
| **Unison** (unison-lang.org) / **EYG** (eyg.run) | Content-hashed code; abilities provided by the host at run; EYG ships a checked program and the host supplies effects (named in the G5 card body) | Hash identity of the shipped code; host-supplied effects as the only world | Shipping checked *source* makes the whole type checker the isolation TCB (see JVM) |
| **JVM verifier and applets** (JVMS §4.10; SecurityManager deprecated by JEP 411) | Bytecode verification plus stack inspection as an in-process sandbox | The cautionary lesson: **an in-process sandbox whose TCB is a type system plus a large runtime library fails repeatedly**; it was removed rather than fixed | Do not make Jet sema (ownership, O2 bounds elimination) the guest-isolation boundary |
| **NaCl / PNaCl** (Yee et al., IEEE S&P 2009; PNaCl retired 2017–2020 for Wasm) | SFI with a small machine-code validator; PNaCl shipped portable LLVM bitcode translated on the client | A **small independent validator** over the final machine code is the right TCB; a portable IR translated on the host works | PNaCl died partly because its portable format was a second, LLVM-version-coupled IR. Do not invent a second portable IR when one already exists |
| **VeriWasm** (Johnson et al., NDSS 2021) | Abstract-interpretation verifier proving Lucet-compiled Wasm keeps SFI | Exactly what `Verify.jet` is. Its value is running on **every** guest, including AOT ones | VeriWasm was x86-64-only too. That needs an explicit per-arch story, not silent coverage |
| **RLBox** (Narayan et al., USENIX Security 2020) | Tainted types for every value crossing from the sandbox; validation at the boundary | Records and lists lifted from guest memory are *tainted until validated*; the host copies them out under a bound | Template-heavy C++ API; Jet's generated typed interface can do it implicitly |
| **Go `os.Root`** (Go 1.24, 2025) | Traversal-resistant file access rooted at a directory handle; refuses escape through symlinks and `..` | A shipping mainstream proof that a *portable* "root handle" API is enough for most users | Go keeps ambient `os.Open`, so it confines nothing by itself |
| **Zig `std.fs.Dir`** | Handle-relative operations by convention (`dir.openFile`) | Shape of the familiar API on a handle | No enforcement |
| **Swift / Apple App Sandbox** | OS entitlements per process; no language-level model | Declared needs in a manifest, checked by the OS loader before entry | Process-granular; no in-process story |
| **OCaml Eio** (OCaml 5) | `Eio.Path` values derived from `env#fs` / `env#cwd` capabilities; libraries receive paths, not ambient access; OCaml 5 effects underneath | Derive scopes from the provider the program was handed; the **familiar API on a path value** | Ambient `Unix`/`Stdlib` remain; confinement is convention |

Synthesis:

1. Confinement needs **removing the ambient path**, not adding a nicer one
   (Capsicum, WASI, Roc). Every "opt-in" design (cap-std, Go, Zig, Eio) confines
   nothing unless the language takes the ambient path away.
2. Untrusted guests need a **small machine-level TCB** applied to every guest
   (NaCl, VeriWasm). A type checker as TCB fails (JVM).
3. A portable format succeeds when it is the format the toolchain already
   targets (Wasm), and fails when it is a second IR (PNaCl).

Jet already has the pieces:

- rows as the removal mechanism;
- `#Effect` providers as handlers;
- a Jet-emitted portable module from the shared backend;
- a VeriWasm-class verifier.

The design work is wiring them into one path and deleting the rest.

---

## 3. Unified architecture

### 3.1 Principles

- **One file-policy kernel.** One implementation serves every reader: FileScope,
  guest file imports and Jetpack's resolver.
- **One import broker.** The guest's world is a closed, typed table of host
  imports defined in Jet source.
- **One loader.** Every guest, whether built from Jet source or an external
  Component, goes translate → verify → map.
- **One authority origin.** No Authority with rights is minted unless those
  rights are covered by the minting code's row.
- **Sema decides, backends lower** (I3). Every user-facing refusal is a
  registered sema diagnostic. The guest linker never discovers user errors.

### 3.2 The guest world is the effect-provider mechanism (I8)

- **Do not invent a "sandbox import world".**
  - Jet already declares each service once as an `#Effect` trait with a host
    default provider (`Core/Effects/Providers.jet:135-203`: `FS`, `HostFS`,
    `MemoryFS`).
  - It already swaps providers with `#Context`, discharging effects
    statically (header, `:4-11`).
- **A sandbox guest build = the same program built with each brokered service's
  default provider bound to a broker provider.** The broker provider's methods
  are the typed host imports (for example a `GuestFS` whose `read_text` is the
  host import that serves FS.Read). Services with no broker provider have no
  default in the guest build.
- **Sema rule for a `targets: [sandbox]` package**, with new registered codes:
  - every `pub` export's effect row ⊆ the guest's declared `authority.needs`
    ⊆ the set of services with a broker provider;
  - no `#Unsafe` and no `FFI`.
  - A need outside the brokerable set is a build error naming the service, not
    a link error.
- **Precondition, unverified:** this works only if Core's top-level file
  functions (`core.files.read` and siblings) dispatch through the `FS` provider
  rather than calling `jet.runtime.files` directly. The first build step must
  confirm this. If they bypass the provider, route them through it before
  anything else, and that change is also needed for `#Context` testing to be
  honest.

### 3.3 One artifact, one engine, two front doors

- **Front door 1, the guest artifact (Jet-owned):** shared IR → JetWeb wasm
  selection → the existing partition linker (`Wasi.jet`), with the WASI bridge
  swapped for the broker bridge, plus a Jet descriptor section holding:
  - the typed interface of the `pub` entry module (the embed-surface rulings);
  - the guest's declared needs;
  - source identity, toolchain identity and ABI version.

  This is the "verified portable Jet artifact". Its code is a portable,
  validated ISA that the one backend already emits, so it needs no second IR and
  no second code generator.
  - It is **not** a WASI Component and carries no WASI imports.
  - Whether the owner accepts core Wasm as the *encoding* of the portable Jet
    artifact is ballot **B2**.
- **Front door 2, external Components:** `Component.jet` flattening into the
  same `PlugFlat` plus descriptor, as today.
- **Shared by both doors:**
  - `Translate.jet` → `Verify.jet` → seal → fenced run (`PluginHost`).
  - The same broker and the same lend rules.
  - The same `PluginError` and the same limits.

### 3.4 Verify every guest, and stop re-reading literal artifacts

- **Literal-path guests:**
  - At build, translate each guest in the **same verifier child** used for
    runtime loads.
  - Compile guest functions **separately from host code**, so host passes never
    reorder guest bounds checks across host code, and so the verifier sees a
    closed guest image.
  - Embed the verified image. No runtime re-read of the file.
  - Integrity holds by construction: the bytes are inside the signed or hashed
    binary.
  - Delete the working-directory dependency (`Link.jet:8-11`,
    `PluginHost.jet:3034-3045`).
  - **This changes tested behavior.** The case
    `Tests/Cases/Authority/plugin_load_fails_as_a_guest_load_fault_when_the_artifact_changes_after_the_build.case`
    (fixture `PluginLoadFailsAsAGuestLoadFaultWhenTheArtifactChangesAfterTheBuild.fixture/`:
    `guest.wat`, `main.jet`, `malformed.wasm`, `package.jet`) asserts that a
    literal-path guest whose file changes after the build fails as a guest
    load fault. With an embedded image there is no re-read, so that fault can
    no longer happen. The case is rewritten in the same change to assert that
    the embedded image runs and the changed file is ignored (the integrity
    claim this design makes), and its `malformed.wasm` becomes a step-written
    input or `.wat` per A31.
- **Runtime-path guests:** unchanged pipeline.
- **Per-host coverage:** a host without a verifier for its ISA refuses
  `plugin.load` with a registered diagnostic at **check** time (a target-surface
  fact), never at run.
  - Today that is every non-x86-64 host.
  - An aarch64 verifier is the follow-up criterion.
  - The web tier cannot host native code generation, so `core.plugin` is a
    registered refusal on web until the owner rules (ballot **B5**).

### 3.5 The broker: a closed typed import table replaces name heuristics

- **One registry row per host import:** fully qualified name, canonical
  signature, required right, resource-argument position, budget class.
  - The table is Jet source under `Compiler/JetFoundation/Data/` (registry
    convention).
  - The guest build (sema) and the host (`PluginHost`) both read it.
- **`pg_leaf_right` is deleted.** An import not in the table is refused at load
  with the import's full name.
- **Lend semantics are `SandboxAuthority.lend`/`authorize_import`** (P3),
  moved into the runtime layer and made the only implementation:
  - every lent right ⊆ the guest's declared needs;
  - every declared need is covered by the lent authority, checked at load
    **before** start functions;
  - every import's right ∈ needs and ∈ the lent authority, checked again at each
    call against the resource.
- **Delete `pg_host_needs` and `JET_PLUGIN_NEEDS`.** The ceiling comes from the
  guest descriptor and the host's own row (sema-checked at the
  `plugin.load` call), never from the environment. Both ends go: the consumer
  (`PluginHost.jet:1430-1446`) and the producer, `jet run`'s handoff that
  pushes the variable (`Compiler/JetCLI/Source/CLI/Host.jet:3254`).

### 3.6 Separate the host's own access from the lent authority

- **`plugin.load` effect.** The row should state what the *host* does:
  - a runtime path: `FS.Read` of the artifact, scoped by the host's own row;
  - a literal path: nothing (embedded).
- **Exec is dropped.** The translation child is a runtime-internal mechanism,
  exactly like the GC or the thread pool, not a user-visible program launch.
  This changes a public Core signature, so it is ballot **B4**.
- **The lent Authority governs only the guest's imports.** It never governs how
  the host reads the artifact. The SandboxMathKit `FS.Read("repo")` lend
  disappears.

### 3.7 One file-policy kernel, in the runtime layer

- **Placement.** `PluginHost.jet` is runtime code, and the runtime cannot depend
  on `Core/`. So the kernel moves *down*:
  - the no-follow walk, `links == 1`, the id and size recheck, root-relative
    meaning, `..` refusal, and a wire and deadline bound;
  - into a runtime file (for example `Compiler/JetRuntime/Source/FilesScope.jet`),
    next to `jet.runtime.authority`'s `covers` (`spec.md:4113-4152`).
- **Callers:**
  - `Core/Files` `scope_reads` becomes a thin typed wrapper.
  - `PluginHost` calls the kernel and maps `IOError` → `PluginError` at the edge
    (PermissionDenied → Denied, deadline → Budget(Time), size → Budget(Wire)).
  - Jetpack's `AuthorityResolver` calls Core.
- **Portability.** `openat2` stays as a Linux fast path *inside* the kernel, with
  the portable walk as its exact semantic twin. The tests in §5.3 run both and
  compare results.
- **Multi-root rule.** A relative request must name exactly one root. The
  options are a scope per root, or refusal of ambiguous relative requests with a
  registered error. The choice is an implementation detail inside ratified scope;
  the recommendation is a scope per root.
- **Row mediation (P4)** keeps following-links semantics only because the spec
  says so for *ambient* scoped rows. c9's "one canonical resource on every tier"
  is about the FileScope API and guest imports, so P4 is out of the kernel. The
  review records that two resolution rules then remain (ballot **B6** on whether
  rows should also resolve no-follow).

### 3.8 Make confinement real for in-process restricted code

Ballot **B1** decides this, because it changes what users can write. The
recommended shape:

1. **Minting is row-checked.**
   - `Authority.from_rights(rights)` and `Authority.workspace()` publish the
     minted rights as the call's need, statically when the rights are
     sema-visible (the same visibility machinery as E0712,
     `Methods.jet:244-388`).
   - When the rights are not visible, the call needs the bare roots it names.
   - A dependency granted `FS.Read("docs/")` then cannot mint `FS.Read("/")`.
   - This is the seL4 rule: minting derives from held authority.
2. **An Authority-bound handle publishes its bound rights as its need.**
   - `FileScope` methods need `FS.Read(<scope roots>)`, not bare `FS.Read`.
   - Roots unknown statically are mediated at run against the row in force.
   - The same rule serves `spec.under(policy)` process specs and plugin handles.
   - This is one rule for three handle kinds, not a FileScope special case (I8),
     and it makes scoped rows and scopes compose (§1.7 consequence 2).
3. **`scope()` costs nothing.** `fs.scope(authority)` becomes `-[]>` (derivation
   is pure). The effect sits on use.

The alternative is option 2 without option 1: provide `FileScope` as an `FS`
provider installed with `#Context`, in the Effekt style. It is elegant, but a
`#Context` discharge marks the inner code pure while real I/O happens. That
needs a "provider performs effects in the installer's row" rule that does not
exist today. It is recorded in the ballot as an alternative, not the
recommendation.

### 3.9 Values across the boundary

- **Grow the descriptor value codes** to list, record, option, result and
  variant, with canonical-ABI lift and lower implemented in Jet source.
- **Host-side lift is RLBox-style:**
  - copy out of guest memory under the wire limit, then validate (UTF-8, enum
    tags, lengths);
  - only then construct host values;
  - never hand the host a view into guest memory past the call (matching the
    open c9 of the sandboxed-plugins card).
- **Guest-side lift** is generated from the same descriptor by the guest
  build, so one source of truth covers both directions.

### 3.10 Tiers (I9)

| Tier | Guest build | Load and run |
|---|---|---|
| O0 (`jet run`, `jet dev`) | the guest artifact built by the same driver | runtime-path pipeline (child translate + verify); literal guests embedded at build of the O0 image |
| O1 / O2 | same artifact | same pipeline; the guest's code is translated at the host's level but compiled as a closed guest image and verified |
| comptime | same as O0 (I9: comptime is O0) | `plugin.load` at comptime runs the same pipeline, or is a registered refusal. Either is one meaning. The recommendation is refusal until a case needs it |
| web | the artifact builds anywhere | **no native code generation in the browser** → registered refusal at check (ballot B5) |
| non-x86-64 hosts | builds | registered refusal at check until an aarch64 verifier lands (new criterion) |

---

## 4. Adversarial attack matrix

| # | Claim attacked | Attack | Evidence | Mitigation | Proof |
|---|---|---|---|---|---|
| A1 | Soundness: a guest cannot read outside its lent root | Relative-path prefix trick: lend `FS.Read("repo")` or `"."` | `pg_relative` `:1042` admits any relative path for those roots | Kernel §3.7: root-relative meaning; root handles only | `file_scope_policy_relative_is_below_root` on O0/O1/O2 |
| A2 | Soundness | Root symlink swapped to `/` before load | `pg_open_dir` `:1204` follows | Kernel walks no-follow from `/` or `.` | `file_scope_policy_root_symlink_refused` |
| A3 | Soundness | Hard link inside the root to a host file the user can read | P2 has no `links` check | Kernel `links == 1` (or same-device and owner rule, if UX cost bites: see A27) | `file_scope_policy_hardlink_refused` |
| A4 | Soundness (TOCTOU) | Replace the file during a long read (inode swap) | P2 has no recheck | Kernel id and size recheck on the open fd | `file_scope_policy_changed_while_reading` |
| A5 | Portability | macOS/Windows host: `openat2` absent | `pg_open_beneath` `:1216` | Portable walk is the semantics; `openat2` only an accelerator; both tested equal | `file_scope_policy_walk_equals_openat2` (Linux), same case on the other host |
| A6 | Authorization | Guest names an import `x:y/read` with a string → string shape | `pg_leaf_right` `:1385-1410` | Closed qualified import table §3.5 | `sandbox_import_unknown_name_refused` |
| A7 | Authorization | Needs ceiling raised via `JET_PLUGIN_NEEDS` under `jet run` | `pg_host_needs` `:1431-1446` | Delete; needs come from the guest descriptor | Guard: no `JET_PLUGIN_NEEDS` in tree; case `sandbox_needs_from_guest_descriptor` |
| A8 | Authorization | Guest uses a right that the *host* declared but the guest never did | `pg_preflight_with_needs` checks host needs (`Link.jet:11-12`) | Lend rule §3.5: right ∈ guest needs ∩ lend | `sandbox_lend_undeclared_right_refused` |
| A9 | Ordering | Missing grant discovered on first call, after side effects | Preflight at `:1448-1499` runs before start (good), but only on imports, not declared needs | Check needs ⊆ lend at load, before start | `sandbox_missing_need_fails_before_start` |
| A10 | Privilege conflation | Host must lend its artifact folder to load the guest | `:2852-2860`, `:3031-3037`; SandboxMathKit lends `"repo"` | §3.6: artifact read under the host's row; lend governs imports only | `sandbox_artifact_read_is_host_authority` |
| A11 | Isolation (O2) | Host optimizer removes or hoists a translator bounds check in a literal guest | Literal guests are linked into host IR (`Link.jet:1-46`); verifier only at `Host.jet:5856` | §3.4: closed guest image, verified at build | Mutation case: literal guest with a removed check is refused at build, on O1 and O2 |
| A12 | Isolation (verifier coverage) | aarch64 host runs unverified translated code | Verifier is x86-64; no arch gating found | Registered check-time refusal per host ISA | `plugin_load_refused_without_verifier_for_isa` (UI snapshot) |
| A13 | Isolation (TCB size) | Claim "verified portable Jet" means sema-checked source | the portable-format wording "host checks it" | §3.3: verification = Wasm validation + translate + machine verify; sema is never the isolation TCB (JVM lesson) | Design rule in spec; mutation corpus covers translator output only |
| A14 | Aliasing | Host keeps a view into guest memory after the call; guest rewrites it | Lift path today copies scalars and strings; lists would be new | §3.9 copy-then-validate; no borrowed view past the call | `sandbox_record_list_export` asserts the host value is unchanged after a guest re-entry writes the same memory |
| A15 | Lifetime | Use after `close`, or a stale handle after a failed load | Sandboxed-plugins card c7 is open | Keep `close` taking `&&`; stale handle fails before store access | Golden `Packages/SandboxMathKit` (load, call, close, reload) |
| A16 | Concurrency | Two tasks call one guest instance concurrently; fuel and deadline are per call; shared linear memory | **Unverified** whether `PluginHost` serializes calls per instance | Instance is not `Send`, or calls take an instance lock; one meaning on every tier | `sandbox_concurrent_calls_serialize` |
| A17 | Concurrency | Guest import blocks past the deadline (slow FS) | Deadline is passed to `pg_scoped_read` (`:3823`) | Kernel enforces the deadline between components and chunks | Existing `plugin_limit_` cases plus a FIFO-backed slow read |
| A18 | ABI | Descriptor and bundle version skew between the build and the verifier child | `JET_CLI_PLUGIN_BUNDLE_VERSION` at `Host.jet:5800` | Bump version in the same cutover; refuse mismatches with Defect | `plugin_bundle_version_mismatch_refused` |
| A19 | ABI | Guest artifact from an older toolchain with a different value-code set | No toolchain identity in the descriptor today (sandboxed-plugins c11 open) | Descriptor carries toolchain and ABI version; refused at load with a registered reason | `sandbox_artifact_wrong_abi_refused` |
| A20 | Bootstrap | The seed compiler must build the new target and runtime kernel | Kernel is runtime Jet code; target is driver code | No new syntax: `sandbox` is already registered (`JetpackConfig.jet:630`), so the seed needs no bump; land runtime kernel first (§5.2) | Dev rebuild `jet build --profile dev Compiler -- --rebuild-core` |
| A21 | Perf (load) | Verifying literal guests at build adds compile time | Verify.jet is ~3k lines of abstract interpretation | Cache by artifact hash plus toolchain identity (keyed, verified-on-hit like other caches); measure | Record build-time delta on two different guests (SandboxMathKit, Capabilities) |
| A22 | Perf (call) | Closed guest image loses cross-module inlining of guest code into the host | Today literal guests inline into host code | Intentional: an isolation boundary is a call boundary; measure call overhead | Paired cell: literal guest call before and after, two programs |
| A23 | Perf (I/O) | No-follow walk costs one open per component | P1 walks `/` down | `openat2` fast path on Linux; cache the root fd in the scope | Microbench in `Tools/Perf` on 2 depths |
| A24 | UX | Authors must grant Exec to run untrusted code | `Core/Plugin/Plugin.jet:46` | §3.6, ballot B4 | UI snapshot of the new load row |
| A25 | UX | Built binary works only from the package directory | `SandboxMathKit.case:1`, `Link.jet:8-11` | §3.4 embed, no re-read | Run the built example from a fresh temporary directory outside the package; golden identical |
| A26 | UX | Diagnostic for "export is not a method" says "interface changed" | E1257 reuse, `Plugin.jet:247…581` | Split into one code per meaning, each with what/why/fix and a snapshot | UI snapshots per new code; `diagnostics_coverage` guard |
| A27 | UX (hard links) | `links != 1` refuses legitimate hard-linked trees (store dedup, `cp -l` builds) | P1 rule | Keep refusal (safety wins), but name the cause in the IOError context and the fix (copy) in docs | Snapshot of the refusal text |
| A28 | Confinement (in-process) | Restricted code mints `Authority.from_rights(["FS.Read(\"/\")"])` | BuiltinStatics `:130-131`, `MarkedBlocks.jet:272` | §3.8 (B1) | `restricted_code_cannot_mint_wider_authority` on O0/O1/O2 |
| A29 | Composition | Dependency granted `FS.Read("docs/")` cannot call a FileScope method | Bare `FS.Read` need → E0740 | §3.8 bound-rights need | `scoped_grant_dependency_uses_file_scope` |
| A30 | Spec drift | Docs keep saying "Sandboxed WASM packages", "no sandbox target", and that records cross | `packages-and-builds.md:215-304`, `:254-256` | Rewrite in the same cutover | Doc review; `agents_contract` and greenfield guards |
| A31 | Greenfield | Committed `.wasm` binaries drift from their sources | §1.12 | Build guests from source in case steps; malformed inputs written by a step or kept as `.wat` | Guard: no tracked `.wasm` under `Examples/`; per-fixture review for `Tests/` |
| A32 | Word policy | "capability" survives in runtime messages users read | Guard scope `no_capability_word.jet:15-26` | Widen the guard to `Compiler/JetRuntime/Source` literals and `Core/`; rename the run case (B7) | Guard run |
| A33 | Tier | Web host claims `core.plugin` works | No in-browser native code generation | Check-time refusal (B5) | UI snapshot on the web target |
| A34 | Defense in depth | Translator bug plus verifier bug in the same pattern (correlated) | Same authoring org | Keep the mutation corpus; add differential fuzzing of translate against a reference Wasm validator's accept/reject | Fuzz receipt in `Docs/Audits/` |

---

## 5. Verdict and binding cutover

### 5.1 Verdict

- **Build now** (within ratified scope, no ballot needed):
  - **c9:** the runtime file-policy kernel; delete P2.
  - **c6:** split E1257 into one code per meaning; drop E1258/E1259 from c6's
    wording by amendment (B8).
  - The qualified import table and the lend semantics (§3.5).
  - Deleting the `JET_PLUGIN_NEEDS` environment ceiling, at both its producer
    and its consumer.
  - **c17 sweep:** widen the guard.
  - **c19:** repair the test callers per the workspace ruling.
  - **c15:** map the four defects.
- **Build now, but listed apart because it changes behavior an existing case
  asserts** (no ballot needed): verifying literal guests at build, with no runtime
  re-read (§3.4). This is the security fix for A11 and A25. It removes the
  "artifact changed after the build" load fault that an existing case asserts,
  so that case is rewritten in the same Stage 3 change (§5.2).
- **Ballot first, then build:** B1–B8 below.
- **Do not build** c7, c8, c10, c11, c13 and c14 against their current
  Component wording. The guest ruling requires amending them first, and the
  artifact format belongs to a frozen G5 card (B3).

### 5.2 Cutover table and bootstrap staging

Stage 1: policy kernel and broker. No format change, one dev rebuild.

| Action | Path | What |
|---|---|---|
| add | `Compiler/JetRuntime/Source/FilesScope.jet` (name to be picked under the runtime's naming rules) | no-follow walk, `links == 1`, id and size recheck, root-relative meaning, deadline and wire bound, `openat2` fast path |
| modify | `Core/Files/Files.jet:5380-5598` | `scope_reads` and the `scoped_*` functions call the kernel; one root per scope |
| modify | `Compiler/JetRuntime/Source/PluginHost.jet` | call the kernel at `:2860`, `:3037`, `:3823`; edge map `IOError` → `PluginError` |
| delete | `PluginHost.jet` `pg_relative` (1042), `pg_open_dir` (1204), `pg_open_beneath` (1216), `pg_read_below` (1227), `pg_scoped_read` (1284) | the second policy |
| delete | `PluginHost.jet` `pg_leaf_right` (1385–1410), `pg_host_needs` (1431–1446) | name heuristic; environment ceiling (consumer side) |
| modify | `Compiler/JetCLI/Source/CLI/Host.jet:3254` (and the `plugin_needs` field of the `.Launch` plan it reads, `:3246`) | stop pushing `JET_PLUGIN_NEEDS`; delete the field (producer side) |
| add | `Compiler/JetFoundation/Data/` host-import table (qualified name, signature, right, resource argument, budget class) | the broker's one source of truth |
| move and delete | `Jetpack/PackageModel/Source/Authority/SandboxAuthority.jet` → runtime lend and authorize (the only implementation); delete the Jetpack copy and its `Jetpack/Bootstrap/sources.list:279` row | P3 becomes canonical |
| modify | `Tests/Guards/closed_lists/kernel.tsv:247` | move the `SandboxAuthorityError` path row to the new runtime file (or delete it if the error type is renamed), in the same change, so the closed-list guard stays green |
| modify | `Compiler/JetFoundation/Source/Policy/Authority.jet:6` | the comment names the new runtime home, not `Authority/SandboxAuthority.jet` |
| modify | `Docs/Proposals/Jetpack/portable-platform-specification.md:275` | name the runtime lend implementation instead of the deleted Jetpack file |
| modify | `Jetpack/PackageModel/Source/Authority/Resolver.jet` | `AuthorityResolver` calls Core FileScope |

Stage 2: diagnostics.

| Action | Path | What |
|---|---|---|
| modify | `Compiler/Prelude/Diagnostics.jet:17189-17210` | E1257 keeps only "interface changed since the last frozen build" |
| add | `Compiler/Prelude/Diagnostics.jet` | one new code per meaning now reported as E1257 at `Plugin.jet:247, 250, 256, 439, 451, 458, 471, 555, 575, 581`, plus import-not-in-table, missing-need-at-load, and no-verifier-for-ISA |
| modify | `Compiler/JetSema/Source/Sema/Calls/Plugin.jet` | report the new codes |
| add | `Tests/UI/…` snapshots | one per new code (I4) |
| modify | `Tests/Guards/no_capability_word.jet:15-26` | add `Compiler/JetRuntime/Source` and `Core/` |

Stage 3: descriptor v2 and verify-every-guest. This is a format change, landed
in one cutover per greenfield.

| Action | Path | What |
|---|---|---|
| modify | `Compiler/JetPlugin/Source/Plugin/Descriptor.jet`, `Link.jet` | descriptor carries guest needs, qualified imports, toolchain and ABI identity; literal guests become a closed image verified at build; no root or working-directory read at run |
| modify | `Compiler/JetCLI/Source/CLI/Host.jet:5799-5913` | bundle version bump; the same verifier entry point for literal guests |
| modify | `Compiler/JetRuntime/Source/PluginHost.jet:3022-3061` | `pg_load` stops re-reading literal artifacts |
| rewrite and rename | `Tests/Cases/Authority/plugin_load_fails_as_a_guest_load_fault_when_the_artifact_changes_after_the_build.case` and its fixture `PluginLoadFailsAsAGuestLoadFaultWhenTheArtifactChangesAfterTheBuild.fixture/` (`guest.wat`, `main.jet`, `malformed.wasm`, `package.jet`) | today the case asserts `normal:Guest export=load frames=0` and "the artifact changed since this program was built" on the default and release tiers. With no re-read that fault cannot occur, so the case is rewritten to assert that the embedded image runs (`normal:Ok 42`) and the changed file is ignored on both tiers, and renamed to match its new claim (e.g. `plugin_load_runs_the_embedded_guest_when_the_artifact_changes_after_the_build`). `malformed.wasm` becomes a step-written input or `.wat` (A31). If the owner prefers, the case is deleted instead, with that reason in the commit body |
| modify | `Compiler/JetPlugin/Source/Plugin/Component.jet:394-476`, `Interface.jet` | list, record, option, result and variant value codes; copy-then-validate lift |
| modify | `Core/Plugin/Plugin.jet` | description wording; effect row per B4 |
| regenerate | every tracked `.wasm` under `Tests/` that encodes descriptor-dependent behavior | built from `.wat` or Jet source in case steps |

Stage 4: sandbox target. **Only after B2 and B3, and the criterion amendments.**

| Action | Path | What |
|---|---|---|
| add | `Compiler/JetCLI/Source/CLI/BuildSandbox.jet` | `jet build --target sandbox`; the CLI form is an owner gate (B3) |
| modify | `Compiler/JetFoundation/Source/Target/…`, `TargetMachine.jet`, `Pipeline.jet`, `CLICommands.jet` | route the target; drop the E2104 placeholder |
| add | `Compiler/JetWeb/Source/Web/Guest.jet` (sibling of `Wasi.jet`) | partition linker with the broker bridge instead of the WASI bridge; descriptor section |
| modify | `Compiler/JetSema/…` | sandbox-package rule §3.2 with new codes |
| modify | `Core/Effects/Providers.jet` | broker providers for brokered services (FS.Read first) |
| dedup | `Jetpack/Foundation/Source/SyntaxRegistry.jet:975` vs `Compiler/JetFoundation/Data/Syntax/JetpackConfig.jet:630` | one row (or record on the registry-dedup card) |
| modify | `Examples/Modules/Packages/SandboxMathKit/**`, `Examples/Modules/Packages/PluginDynamic/**` | guests built from source in case steps; remove `c81:` citations and "wasm" wording; lend only what the guest needs |
| delete | `Examples/Modules/Packages/SandboxMathKit/mathkit.wasm`, `Examples/Modules/Packages/PluginDynamic/{Good,Missing,WrongType}.wasm` | c14 |
| modify | `Tests/Run/Foundations/Capabilities/**` (renamed per B7) | `guest/package.jet` declares `targets: [sandbox]`; build step produces the artifact; hostile guest written by a step |
| modify | `Docs/Spec/Reference/packages-and-builds.md:215-304`, `Docs/Spec/spec.md:6506-6507` and nearby, `Docs/Spec/architecture.md:43` | one description of guests, broker and lend; no "WASM packages" heading |

Bootstrap note:

- No new user syntax lands, because `sandbox` is registered, so the seed
  compiler needs no bump.
- Stages 1–3 each fit one dev rebuild
  (`jet build --profile dev Compiler -- --rebuild-core`) under the heavy-job lock.
- Stage 3's bundle version and the verifier child must ship in the same
  compiler binary.

### 5.3 Acceptance proofs

Every proof below runs on O0, O1 and O2 unless marked, on the batch compiler.

- **Kernel (c9):** `cases Authority/file_scope_policy_`, one case per row of the
  §1.4 table:
  - relative-below-root
  - root-symlink
  - hardlink
  - changed-while-reading
  - `..` in the request
  - multi-root
  - deadline
  - wire limit
  - walk-equals-`openat2`

  Each runs for **both** the FileScope API and the guest `read` import, with the
  same expected `IOError` or edge-mapped `PluginError`.
- **Broker:**
  - `cases Authority/sandbox_import_unknown_name_refused`
  - `sandbox_needs_from_guest_descriptor`
  - `sandbox_lend_undeclared_right_refused`
  - `sandbox_missing_need_fails_before_start` (asserts no start-function side
    effect)
  - Guard: no `JET_PLUGIN_NEEDS` in tree (passes only once both the
    `PluginHost.jet` consumer and the `Host.jet:3254` producer are gone).
- **Isolation:**
  - Mutation case: a literal guest whose translator output loses a bounds check
    is refused at build on O1 and O2.
  - The rewritten artifact-changed case (Stage 3): the embedded image runs and
    the changed file is ignored, on the default and release tiers.
  - `plugin_load_refused_without_verifier_for_isa`: UI snapshot, check time.
- **Separation:**
  - `sandbox_artifact_read_is_host_authority`
  - The SandboxMathKit golden runs from a directory other than the package root
    with identical output.
- **Values (c8 as amended):** `cases Authority/sandbox_record_list_export`,
  covering:
  - a guest built from Jet source exporting `[Row]` with Codable `Row`;
  - an over-wire-limit list → Budget(Wire);
  - malformed UTF-8 in a record field → Guest.
- **Confinement (B1 if ratified):**
  - `restricted_code_cannot_mint_wider_authority`
  - `scoped_grant_dependency_uses_file_scope`
  - The existing `d_files_scope1_contract` still passes.
- **Diagnostics:** one UI snapshot per new code; the `diagnostics_coverage`
  guard.
- **Sandbox target (c13 as amended):**
  - `targets: [sandbox]` builds the guest artifact.
  - A sandbox package needing an unbrokered service fails with its registered
    code (snapshot).
- **Goldens (c7, c10 as amended):**
  - `Foundations/SandboxFSRead` and `Foundations/Sandbox` with guests built from
    source.
  - Prove the golden profile maps `Foundations/…` to `Tests/Run/Foundations`
    or add `Examples/Foundations`. **Unverified which**; fix the proof string by
    amendment if needed.
- **Close gate:** repo-wide `jet check --keep-going` and
  `jet test Tests/Guards`, with zero new failures against the last
  full-suite baseline.

### 5.4 Gaps: owner ballots and new criteria

**Owner ballots** (no implementation until ratified):

| ID | Question | Options | Recommendation |
|---|---|---|---|
| B1 | Confinement of in-process restricted code | (a) row-checked minting plus bound-rights needs for Authority-bound handles (§3.8); (b) FileScope as an `FS` provider via `#Context`, with a new "provider effects stay in the installer's row" rule; (c) accept hygiene-only and say so in the spec | (a). It is the only option that makes scoped rows and scopes compose without a special case |
| B2 | Encoding of the "verified portable Jet artifact" | (a) Jet-owned container with a validated core-Wasm code section emitted by the one backend, plus a Jet descriptor (reuses translate and verify); (b) serialized shared IR plus a new verifier; (c) checked source compiled by the host | (a). (b) is PNaCl's second-IR failure; (c) makes sema the isolation TCB |
| B3 | Scope and epoch: the portable format lives on a frozen G5 card; c7, c8 and c10–c14 need it | (a) thaw the G5 format design for the guest subset only; (b) move those criteria to the G5 card; (c) keep Component-based proofs and re-ballot the guest ruling | Owner choice. Also ratify the `--target sandbox` CLI form and the artifact file extension |
| B4 | `plugin.load` effect row | (a) host row only (FS.Read for runtime paths, none for literal); (b) keep Exec | (a) |
| B5 | Web tier and non-x86-64 hosts | (a) registered check-time refusal plus an aarch64 verifier criterion; (b) an I9 exception for web | (a) for both, with an exception ballot only for web if the owner wants plugins there |
| B6 | Two resolution rules (FileScope no-follow vs following ambient row mediation) | (a) keep both, documented; (b) make row mediation no-follow too | (b) eventually; it is out of this card's scope, but must be decided, not drifted into |
| B7 | c11 and c17 conflict: run case named `Capabilities` vs no "capability" word | rename the run case and artifact (for example `Foundations/Authority`), or exempt test paths | Rename |
| B8 | Criterion amendments required by the guest ruling: c2, c4, c6, c7, c8, c10, c11, c12, c13, c14 | owner-approved text per criterion; c6 drops E1258/E1259; c4 allows "WebAssembly" where it names an external format; c16 needs the FFI-root answer (FFI is `parent: Unsafe` today) | The guest ruling requires this before any proof changes |

**New criteria** (attach to this card, or to the owning card where noted):

1. Every guest, literal or runtime path, passes the machine-code verifier before
   its code is mapped. Proof: the mutation case in §5.3.
2. A literal-path load performs no filesystem read at run, and the built binary
   runs from any working directory.
3. One file-policy kernel: the four implementations in §1.4 reduce to one (plus
   the spec-mandated row mediation pending B6). A guard refuses `openat`-family
   path resolution outside the kernel in `PluginHost.jet` and `Core/Files`.
4. The qualified host-import table is the only import authorization source;
   `pg_leaf_right` and `JET_PLUGIN_NEEDS` are gone.
5. The lent Authority governs only guest imports; the artifact read uses the
   host's row.
6. Each E1257 meaning reported today gets its own registered code and UI
   snapshot.
7. Concurrent calls into one guest instance have one defined behavior on every
   tier (A16; current behavior unverified).
8. An aarch64 verifier, or a registered per-ISA refusal at check time
   (sandboxed-plugins card or a new G4 card; B5).
9. `no_capability_word` covers `Compiler/JetRuntime/Source` and `Core/`.
10. Registry dedup of `TARGET_SANDBOX` (owning registry card).
11. A differential fuzz receipt for translate+verify against a reference
    validator (A34).
12. Not covered here: c15's mapping of the four 2026-09-01 defects, which this
    review did not read. Confirm before stage 1 whether those defects overlap
    A1–A10.

**Not verified in this session** (each must be settled by the first build step):

- Whether `core.files` top-level functions dispatch through the `FS` provider.
- Whether `Directory.open_directory` in `scope_parents` is grant-mediated.
- `plugin.load` behavior on non-Linux or non-x86-64 hosts.
- Per-instance call serialization in `PluginHost`.
- How the golden profile resolves `Foundations/…`.
- The exact root count for c16.
