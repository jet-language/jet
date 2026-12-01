# Design review: one module graph for a workspace check (#6635)

Card: #6635. Source: structural review 2026-11-30, §3.1. Author: CheckOnce. Status: design for review before any build code (AGENTS.md "Design review before build").

## 1. The finding

`jet check Compiler` checks each workspace entry (a member that no other member depends on, `jet_cli_workspace_check_entries`, Compiler/JetCLI/Source/CLI/Entry.jet) as its own full, serial pipeline (`jet_cli_check_workspace`, Compiler/JetCLI/Source/CLI/Host.jet). The Compiler workspace has two entries: JetDevServer `Source/BrowserHost.jet` and JetCLI `run.jet`.

The dev baseline (C22, `jet check --keep-going Compiler`, trace `tp/work3/check.3`) shows two complete pipelines, each with load, grammar, register, comptime, sema.finalize, comptime.bodies and driver.check.facts:

| Pipeline | Span | Package | Diagnostic keys |
|---|---|---|---|
| 1 | 3–18869 ms | JetDevServer | 229 |
| 2 | 18887–45257 ms | JetCLI | 1186 |

Core, Prelude and every shared Compiler package are parsed, registered, checked and finalized twice. The two key sets are disjoint (1415 in the union) and all are lint warnings. Their kinds:

- **p1 (JetDevServer):** BranchArmTable 103, PositionalBoolParameter 68, DisplayMigration 40, SameSubjectDispatch 8, RedundantUnitBinding 3, UnusedParameter 3, FailureMarkUnused 2, FloatComparison 1, RawMultilineHtml 1.
- **p2 (JetCLI):** PositionalBoolParameter 1063, BranchArmTable 50, SameSubjectDispatch 32, DisplayMigration 21, FailureMarkUnused 10, WriteMarkNeverWritten 3, FloatComparison 2, TailCallBlocked 2, InferredNeverReturn 1, MapGroupRoundTrip 1, UnusedImport 1.

Required outcome:
- one pipeline, with Core loaded once;
- each package checked once;
- the same diagnostic set and text as today, after the order is normalized.

## 2. Prior art

| System | Mechanism | Source | What it shows |
|---|---|---|---|
| TypeScript | `ts.createProgram({rootNames: [...]})`: one `Program` with many roots, one checker, `getSemanticDiagnostics(sourceFile)` per file | TypeScript Compiler API wiki, "Using the Compiler API"; `src/compiler/program.ts` | Many roots in one graph is the standard shape. Diagnostics are produced per file and partitioned afterwards. |
| Go | `go vet ./...` / `golang.org/x/tools/go/packages.Load(cfg, patterns...)`: one load graph over every pattern; each package is type-checked once and shared by every importer | `go/packages` docs ("Load … returns the packages named by the patterns and their dependencies"); `cmd/go/internal/load` | Roots are a set. A shared dependency is checked once and its errors are reported once. |
| Cargo | `cargo check --workspace`: one unit graph; units are deduplicated by (package, profile, features, target) | Cargo book, "Workspaces" and `--workspace`; `cargo/core/compiler/unit_dependencies.rs` | Dedup is keyed on the configuration that changes the result. For us that is the policy that applies to a package (§4.2). |
| Bazel / Buck2 | Action-graph dedupe: identical configured targets reached from several top-level targets run once | Bazel docs, "Configurations" / "Action graph" | The same rule: dedupe on identical configuration and fork only where the configuration differs. |
| rust-analyzer | One `CrateGraph` for the whole workspace, with several roots; diagnostics per file | rust-analyzer `base-db` `CrateGraph` | An IDE-shaped single graph. Our dev server (JetDevServer) would benefit from the same shape later. |

Every one of these keeps one graph with a set of roots. None runs one pipeline per root. Cargo and Bazel show the one correctness hazard: a package must be checked under the configuration its root gives it. That is policy in Jet (§4.2).

## 3. Design: a root set in one graph

### 3.1 Snapshot and request

- `JetDriverAuthorizedSourceSnapshot` (Compiler/JetDriver/Source/Driver/Identity.jet) carries the workspace entries in workspace order.
  - The last entry is the primary root: today's `package_identity`/`entry_module_identity`.
  - The others are co-roots.
  - The snapshot's `roots` (source authorities) are the deduplicated union of every entry's authorities.
- The CLI prepares one snapshot for the workspace (`jet_cli_prepare_snapshot` over the entry list) instead of one per entry.

### 3.2 Load (Loader.jet `jet_driver_load_reach`)

- `pending` is seeded with every entry unit, not one. Seeding the CompilerGenerated units is precedent: the loader already starts from several units.
- `sema_script_entry` and `jet_driver_expand_imported_cli_entry` apply to each entry unit.
- **Policy.** Today `package_policy` is org plus the primary package's `policy_declarations`, threaded into every unit. With a root set:
  - a unit of a root package takes org plus that root's policy;
  - any other unit takes org plus the policies of every root whose closure holds its package, in workspace order.
  - For Compiler only JetCLI has a `policy:` block, and every package JetDevServer reaches through the workspace is also reached by JetCLI. So each unit gets exactly the policy it gets today.

### 3.3 Registration and sema

- `jet_driver_registration_package_policies`: the organization denial rides on every root package's row, not only the primary's.
- `jet_driver_expert_policies`: a dependency's expert grants come from the roots that reach it.
- `sema_registration_prepare_graph` takes the root set (`entry_module_identities`, `root_packages`) beside the primary identity. Every sema site that asks "is this the entry module" or "is this the root package" asks the set. The full list:

| Site | Today | Root set |
|---|---|---|
| Liveness.jet `is_entry`, `sema_liveness_application`, entry-`run` error types | the primary entry module | each entry module |
| Finalize.jet `root_denials` / `denial_modules` | the primary package's `authority.deny` binds its modules | each root's denial binds that root's modules |
| Finalize.jet entry `run` | the primary entry | each entry |
| Effects/Checks.jet `main_package` | the primary package | each root package is "main" |
| CLISchema.jet | the entry module's CLI schema | each entry module |
| Outputs.jet (`lowered_name`, entry index) | Build/Program outputs of the entry | primary only (Check mode emits no outputs; justified) |
| ModuleChecks.jet `check_root_tests` | Program/Test mode only | unchanged (Check mode) |
| TraitLaws.jet | Test mode only | unchanged |
| Scopes.jet no-OS rule | `target_machine.no_os` only | each root (inert on host) |
| UserTemplates.jet rules / identity | primary entry's rules and markers | each root's rules over its own package |
| Calls/Resolution.jet, Calls/Methods.jet `caller_package` | the primary package as caller | unchanged: dependencies already resolve with the root as caller today, so this is not entry-specific |
| Comptime/Reflection.jet scope members, `scope` field | the primary entry | per caller module's root |
| CoreSeal, CoreBodies, CoreDemand, Guest, ComptimeUse, MarkerModules, Items.jet entry index, Calls/Build.jet | Core-check or build-only paths | unchanged: a workspace check is neither |

### 3.4 Check and summary

- `driver.check.entry` (`jet_driver_resolve_entry_key`) and the effect budget run for each root.
- `jet_driver_summarize_dependency_reports` partitions by root:
  - A diagnostic owned by a root package (or a `source-root:`) goes to that root's report, with E1293 decided by that root's `policy.lints.deny`.
  - Errors of a failing non-root package are held. Each root whose closure reaches that package gets them inline, followed by one E0626, exactly as today's per-root pipeline does.
- Display paths stay relative to the root that reports them (`jet_driver_present_origin`).
  - Example: `../base/Spare.jet:2:39` in Tests/Cases/ProjectCheck/workspace_check_covers_every_member_without_picking_an_entry.case.

### 3.5 CLI

- `jet_cli_check_workspace` runs one compile.
- It writes one outcome per entry, in workspace order, with the text it writes today: `OK: \`file\` has no errors (N warnings)` or the error report, each over that root's partition.
- The per-entry extras stay per entry: `lacks_run` (E0101), `--style`, the path-case rule and the Rust-foreign check. Each reads the shared snapshot filtered to that root.
- The exit status is the most severe outcome, as today.

## 4. Attacks

1. **"The diagnostics will be identical."**
   - Only if every root-sensitive site in §3.3 answers per root. Any site left on the primary changes JetDevServer's lints.
   - Example: Liveness treats a co-root entry's members as unreachable candidates.
   - The proof cannot be argued; it has to be measured: the normalized key set of `jet check --keep-going Compiler` must equal p1 ∪ p2 (1415 keys), with the same per-entry partition. This needs a built compiler, which this worker may not produce (no self-builds). The Orchestrator must run it. Until then the claim is unproven.
2. **"Each package is checked once."** A package reached from two roots under *different* effective policies is not the same check twice; it is two different checks.
   - Cargo and Bazel fork the unit in that case. The concatenated policy (§3.2) is not a fork: a shared dependency is checked once under the union of its roots' policies.
   - If two roots give a shared package conflicting `policy` rows, the union raises E0355 (conflict) where two pipelines raised none.
   - For Compiler this does not arise: only JetCLI has a `policy:` block. In general it is a behavior change. The review's answer: report the conflict. A dependency whose roots disagree on its policy is a real ambiguity, and silently forking would hide it (I4).
3. **Without `--keep-going`, one graph stops at the first failing phase across all roots.** Today an error in JetDevServer's closure still lets JetCLI's pipeline run.
   - Answer: that is the documented meaning of not passing `--keep-going`, which already stops at the first failing phase within one root.
   - The text of the outcome for the root that failed is unchanged. A root that did not reach a failing phase reports what it reached.
4. **E0626 multiplicity.** Today a failing dependency reached by both roots is reported once in each root's outcome. Holding it per root (§3.4) keeps that.
   - Reporting it once overall would be cleaner. But the fixture's `count … = 1` holds only because `base` is reached by one root. Changing multiplicity is out of scope for a "same text" card.
5. **Memory.** One graph holds the union of the two closures at once.
   - Today pipeline 1's state is released aside (`release_state_aside`) before pipeline 2 starts, so the peak is max(closure) plus Core twice over time.
   - The union adds only JetDevServer's own modules plus jet_impact (JetCLI's closure is a superset of the rest), so peak RSS should rise by roughly that delta. [INFERENCE] This is not measured.
6. **`source-root:` packages.** A loose script entry has no package. A workspace entry is always a member with a manifest, so `source-root:` cannot be a co-root. Assert it.
7. **One more mechanism?** No. The single-entry compile becomes the one-root case of the root set; the per-entry loop is deleted (I8).

### Alternatives rejected

- **A synthetic aggregator entry** that imports every entry. It turns co-roots into dependencies: their warnings are dropped by the summary ("a dependency's warnings stay with its own check") and their policies stop applying. That fails the identical-diagnostics requirement outright.
- **Parallel per-entry pipelines.** Core still loads twice and peak RSS doubles. This is the same mechanism with more threads.
- **Reusing the first pipeline's Core/dependency results in the second.** That is a compile cache, ruled out by the owner (#6759 ruling).

## 5. Verdict

The root-set graph is the right design and the only one that meets "one pipeline, Core once, identical diagnostics". It is the shape TypeScript, Go and Cargo all use.

Its cost is real:
- one load-seeding change and one policy-assignment change in the loader;
- registration-policy and summary changes in Pipeline.jet;
- a root-set field on the sema registration graph, plus the per-site generalizations in §3.3 (contended JetSema files);
- a CLI rewrite of `jet_cli_check_workspace`.

The identical-diagnostics claim stays **unproven until the Orchestrator builds the patch and runs the comparison** (§6, "Proof").

## 6. Complete cutover

- **Delete:**
  - the per-entry loop in `jet_cli_check_workspace` (Host.jet);
  - the `prior_exit` parameter of `jet_cli_compile_check`, which only that loop passes;
  - the workspace use of `release_state_aside` on `jet_cli_compile_check` (the parameter goes if no other caller passes it);
  - the `last`/`finish` juggling.
- **Doc comments:**
  - Front.jet `CheckWorkspace` (says each entry checks in its own compile);
  - Host.jet `jet_cli_check_workspace`;
  - Loader.jet "the entry package's policy apply to the entire user-source closure";
  - Pipeline.jet summary and registration-policy comments.
- **Registry text:**
  - `Tests/Guards/closed_lists/kernel.tsv` row `JetCLIWorkspaceCheck`. The text stays valid, since it still holds "the member entries".
  - No new diagnostic code.
- **Snapshots and tests:**
  - Tests/Cases/ProjectCheck/workspace_check_covers_every_member_without_picking_an_entry.case keeps passing as written. Its two roots, app and tool, become one compile.
  - Add a step asserting one pipeline: `JET_TRACE_FILE` holds one `load` span.
- **`Tests/compiler_data.tsv`:** the rows of every touched file are recomputed with `jet Tools/Agent/CompilerData.jet --write`.
- **Sweep:**
  - `grep -n "entry_module_identity ==\|== graph.entry_module_identity\|== graph.package_identity"` over Compiler/JetSema: every hit is in §3.3's table with a stated answer.
  - `grep jet_cli_compile_check(` for remaining `prior_exit`/`release_state_aside` callers.
- **Proof (Orchestrator, needs a built compiler):**
  1. `JET_TRACE_FILE=t.json jet check --keep-going Compiler 2> err`
  2. One `load` and one `comptime.bodies` span in `t.json`.
  3. The normalized diagnostic keys of `err`, partitioned at its `OK:` lines, equal the dev baseline's p1 and p2 (229 and 1186 keys).
