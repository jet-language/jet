# Design review: `jet build Compiler` links a prebuilt Core (#6759)

Card: #6759. Source: structural review 2026-11-30, §3.2. Author: CheckOnce. Status: design for review before any build code.

The owner ruling bounds the design:
- No compile caching.
- One exception: `jet build Compiler` uses a prebuilt Core and does not recompile it unless the user explicitly asks.
- The prebuilt Core records its source digest and the layout/ABI identity it was built against.
- On a mismatch the build stops with a registered diagnostic naming the explicit rebuild command. It never rebuilds silently and never links a mismatched Core (I1).

## 1. What the build does today

`Compiler/build.jet` runs these steps:
1. prelude-sources
2. lexer-keywords
3. compiler-value-methods
4. x64-stencils
5. `jet-bare` (the compiler without Core)
6. runtime-pack
7. `runtime`: `RuntimePack.jet` `build`. It runs `jet-bare doc unit.jet` with `JET_FRONT_CORE_OBJECT_OUTPUT` and related variables. This compiles Core: the Core check, the IR, then x64 objects. It writes the Core parts (`core.bodies`, `core.seal`, the objects, `core.facts`…) and hashes them into `native.key` / provenance.json (`pack_identity`).
8. core-embed (`self devtools embed`): embeds those parts into the final `jet`.
9. toolchain

In the O0 build trace (`tp/work3/O0.2`) the Core work inside the runtime step is the largest serial block. Of the costs the review names:

| Cost | Where it comes from | Kind |
|---|---|---|
| `comptime.load` wait, 8.49 s | The Core check's first comptime run blocks on the runtime image (`JetCLICoreImageReader`, Compiler/JetCLI/Source/CLI/Request.jet) and is triggered by `Limits{timeout: Duration{1s}}` in Core/Plugin/Plugin.jet | a one-time load inside the Core check |
| Re-finalizes of `comptime.bodies`, 4.01 s and 3.98 s | The Core check and the Core library build each finalize Core bodies | Core work |
| `comptime.bodies` in the jet-bare compile, 16.92 s | Not Core: the sema splice | separate card (§6) |

## 2. Prior art

| System | Mechanism | Source | Lesson |
|---|---|---|---|
| rustc sysroot | `std` ships prebuilt in the sysroot. Loading crate metadata built by another compiler is refused: E0514 "found crate `std` compiled by an incompatible version of rustc". The identity is the rustc version hash (`-C metadata` / SVH plus the compiler's commit hash), not a layout hash. | rustc error index E0514; `rustc_metadata::locator` | The identity of a prebuilt standard library is **the compiler that produced it**, because its metadata is compiler-internal. This matches our `core.bodies`/`core.seal` exactly (§3). |
| rustc bootstrap `x.py` | `--keep-stage-std N` reuses a built std **without checking** that it still matches. It is documented as unsound and "use at your own risk". `-Zbuild-std` is the explicit rebuild. | rustc-dev-guide, "Building the compiler: `--keep-stage`" | Unchecked reuse is the trap I1 forbids. The checked variant has to refuse. |
| Go | Before Go 1.20, `GOROOT/pkg` shipped a precompiled std, and staleness was judged by build ID (content hash of the inputs plus toolchain ID). Go 1.20 dropped it for the build cache. | Go 1.20 release notes ("$GOROOT/pkg no longer stores pre-compiled package archives"); `cmd/go/internal/work/buildid.go` | The identity included the toolchain ID, not just sources. Go dropped the prebuilt std because a cache served it better. Our owner ruled the cache out, so the prebuilt form is the one that remains. |
| Swift | The stdlib ships as a binary module plus `.swiftinterface`. A `.swiftmodule` built by another compiler version is refused ("compiled with a different version of the compiler"). | Swift "Library Evolution" docs; `Serialization` module-format version checks | Same as rustc: a binary module's identity includes the producing compiler version. |
| Jet itself | `RuntimePack` `native.key` hashes the runtime trees. `b.jet_built_from(target)` (Compiler/JetDriver/Source/BuildSession/Declarations.jet) and `jet_cli_core_image_carried` (Request.jet) already let the build use the running `jet`'s embedded Core when it was built from the same source (`jet_cli_source_key`: sha256 over `jet-source/v1` and `<path>\t<sha256>` for each file under Compiler/, Core/ and Jetpack/). | in-tree | The in-tree precedent already keys on the **whole** compiler source, and it is the mechanism to reuse (I8). |

## 3. The identity: attacking "source digest plus layout/ABI"

The ruling names two parts: the Core source digest and a layout/ABI identity. The second part needs a definition.

- **Attack: a layout-only ABI identity is unsound.**
  - The Core parts are not only machine code:
    - `core.bodies` holds sema-internal typed-body packets (BodyCodec / SyntaxCodec / BodyPacketCodec);
    - `core.seal` holds sema summaries;
    - a user compile and the compiler build both load them through `CoreBodies.jet`.
  - Their compatibility context is only `"{triple} {profile} {os} {test_mode}"` (CoreBodies.jet). Any change to the codec schemas, the typed tree, the effect summaries or the IR lowering changes what those bytes mean, and the triple/profile check cannot see it.
  - So "ABI identity" must cover the code that **produced and reads** the parts: JetSema, JetIR, JetBackend, JetEval and the JetDriver pieces that write them. That is the rustc/Swift answer above.
- **Consequence the owner must see.**
  - Under the sound identity, any edit to Sema/IR/Backend/Driver makes the prebuilt Core mismatch. The build stops and names the rebuild command.
  - The saving appears on builds where only tool packages (JetCLI front, JetDevServer, Tools, docs) or nothing changed. It does not appear on a typical compiler-hacking build.
  - That is still the build the owner runs most often between Core-affecting edits. The refusal costs one explicit command, never a wrong binary.

**Identity scope options (owner gate):**

- **(A) Sound. Recommended.** Identity = sha256 over:
  - the Core sources (Core/, Compiler/Prelude/);
  - the Core-producing compiler trees (Compiler/ minus the tool packages that cannot affect Core parts: JetCLI's front-end-only sources, JetDevServer, Tools, Tests, Docs);
  - the runtime trees `RUNTIME_FILES` already hashes.

  It is cheap to compute and sound. It refuses on any Sema/IR edit.
- **(B) Narrow.** Identity = codec schema versions + the runtime ABI + layout files. This is **unsound**: a typing or lowering change that keeps the schema silently links a Core whose bodies or summaries disagree with the new compiler. It violates I1. Reject.
- **(C) Prebuild only the machine code.** Keep the Core check (sema) in every build and reuse only the x64 objects, keyed by the Core IR digest.
  - Sound, but it saves only the backend share (~10 s).
  - It does not remove the 8.49 s `comptime.load` wait or the re-finalizes, which sit in the Core check.

## 4. Design (behind option A)

- **Where the prebuilt Core comes from:** the running `jet`'s own embedded Core parts (`b.jet()`; `x64_executable_part`, Compiler/JetBackend/Source/Image/ELF.jet). Nothing new is stored on disk. This is the `jet_built_from` / `jet_cli_core_image_carried` precedent, so there is one mechanism (I8).
- **Recorded identity:** core-embed already writes provenance. Add one part, `core.identity`, holding:
  - the Core source digest;
  - the option-A producer digest;
  - the triple, profile and os.
- **Runtime step (`RuntimePack.jet` `build`):**
  - If the build was not asked to rebuild Core:
    - read `core.identity` from `b.jet()`;
    - compute the option-A identity of the tree being built;
    - on a match, write the carried Core parts as the step's Core output and skip `jet-bare doc unit.jet`'s Core work;
    - on a mismatch, **stop** with the new registered diagnostic.
  - If asked to rebuild, run today's path.
- **Explicit rebuild spelling (owner gate):** `jet build Compiler -- --rebuild-core`.
  - It reuses `b.args()`, the words after `--`, which Core/Build/Build.jet already exposes to a build script. No new CLI flag.
  - Alternatives for the owner:
    - an `Env` setting (`JET_REBUILD_CORE=1`): rejected, since hidden state violates "explicit";
    - a new top-level flag `jet build --rebuild-core`: a new flag, so a gate;
    - a profile (`--profile core`): it overloads profiles.
- **Diagnostic:** a new E-code in the E21xx maintenance band, beside E2105:
  - **what:** "the prebuilt Core in this `jet` was built from different sources";
  - **why:** it names which digest differs: Core sources, or compiler trees;
  - **fix:** "`jet build Compiler -- --rebuild-core`".

  It needs a Diagnostics.jet row, Docs/Spec/diagnostics.md text and a UI snapshot (I4).
- **Bootstrapping:** a `jet` without `core.identity` (any binary older than this change) mismatches, so the first build after the cutover needs `--rebuild-core`. Greenfield: there is no fallback that guesses.

## 5. Attacks on the rest of the card

1. **"Never links a mismatched Core."**
   - Enforced at one point: the runtime step compares before it writes any Core part.
   - `RuntimeEmbed.jet` already checks that IDENTITY matches jet-bare and that the facts agree with the exports (E2105). That check stays as the second line of defense.
2. **"No compile caching."** Is a carried Core a cache?
   - No store, no lookup and no eviction. It is the input binary's own parts, used only when the inputs are provably equal, as rustc uses its sysroot.
   - The owner's own exception names it.
3. **The `Limits.timeout` wait (8.49 s).**
   - It is real: the trace shows the Core check's first comptime run blocking on the runtime image reader.
   - With a carried Core the Core check does not run in a default `jet build Compiler`, so the wait is gone on that path.
   - On `--rebuild-core` it remains. Fixing it separately means loading the runtime image lazily on the reader's first byte, in Request.jet. That is outside this card.
4. **The duplicate re-finalizes (4.01 s, 3.98 s).** They are real and both inside the Core work, so they disappear with it on the default path.
5. **The jet-bare `comptime.bodies` (16.92 s).** Not Core and not removed by this card. Recommend a separate card against the sema splice (contended JetSema).
6. **c20 cross-check.**
   - #6759 c20 reads "Core and Prelude ship precompiled inside the jet binary … nothing to invalidate".
   - That concerns user compiles, and core-embed already meets it (NearB's notes reach the same conclusion).
   - This mechanism is the **build-side counterpart**: the compiler build reuses what c20 ships. It is **not** c20's first half. c20 is complete without it, and this card adds the refusal identity c20 never needed (a user's `jet` never rebuilds Core).

## 6. Verdict

- Build option A with the carried Core from `b.jet()`, a `core.identity` part, a registered refusal, and `-- --rebuild-core`.
- Owner gates: the identity scope (A recommended; B rejected as unsound) and the rebuild spelling.
- Expect savings only on Core-neutral builds. Say so plainly in the changelog.

## 7. Complete cutover

- **Code:**
  - build.jet runtime step;
  - RuntimePack.jet `build` (carried path, compare, refuse);
  - core-embed writes `core.identity`;
  - Host.jet `JET_CLI_RUNTIME_PART_FILES` gains `core.identity`.
- **Delete:** nothing is duplicated. The single Core-build path stays as the `--rebuild-core` path.
- **Registry:**
  - the diagnostic row (Compiler/Prelude/Diagnostics.jet) and Docs/Spec/diagnostics.md;
  - the runtime-part list wherever it is enumerated (Host.jet; the RuntimeEmbed checks);
  - Docs on building the compiler (`CONTRIBUTING`/Docs build pages) name the rebuild command.
- **Snapshots:** the UI snapshot of the refusal; a fixture that edits a Core file and expects the refusal.
- **Sweep:** `grep -rn "core.bodies\|core.seal" Compiler/JetCLI Compiler/build.jet` to confirm every Core-part consumer goes through the identity check.
- **Proof (Orchestrator):**
  1. Build once.
  2. Build again unchanged: the runtime step's Core spans are absent from the trace.
  3. Touch Core/Plugin/Plugin.jet: the build stops with the new code and the rebuild command.
  4. Run `-- --rebuild-core`: Core is rebuilt.

## 8. Owner rulings and what was built

- **Identity:** the full source key, `b.source_key()` (`jet-source/v1` over Compiler/, Core/ and Jetpack/, JetCLI Request.jet `jet_cli_source_key`), not option A's narrower digest. Any edit under those folders needs `-- --rebuild-core`.
- **Spelling:** `jet build Compiler -- --rebuild-core` (A2): Compiler/build.jet reads `b.args()`. No CLI flag, no environment variable, no setting, no new Build API.
- **Compile side unchanged:** `jet check`/`test`/`build` of a program still bind the Core built into `jet`, or the named tree's Core text under `JET_TOOLCHAIN_ROOT`, as before.
- **Where the stop is:** the carry and the comparison run in jet-bare's runtime-library compile (JetCLI Request.jet `jet_cli_runtime_core_carried`), which RuntimePack.jet's `build` runs with `JET_FRONT_CORE_CARRIED` (the running jet) and `JET_FRONT_CORE_SOURCE` (the tree's key) when build.jet passes `--core-from=`. A mismatch is E2127 (`Jet.PrebuiltCoreMismatch`) before any Core part is written. RuntimePack writes `core.identity` itself, from `--source-key=`, on both paths, and core-embed carries it as a part.
- **Every trust or fixed-point pipeline rebuilds Core:** Land's seed build and s2, Chain stages, Release Admit s2 and Build stages, test.jet's ship build, the census build.
- **Known edge:** `b.source_key()` is taken when build.jet runs, before the generator steps rewrite a stale kept file. A `--rebuild-core` build that regenerates a file therefore records the key from before that file was regenerated, and the next plain build stops with E2127 until one more `--rebuild-core`. The stop is sound: it never carries a Core of other sources.
