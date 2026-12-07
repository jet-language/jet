# Adversarial Design Review: Run Modes — `jet run --preview`, `--apply PLAN`, `--undo RUN` (`#7007` / P6)

- **Date:** 2026-12-05
- **Card:** `#7007` — *Run modes: `jet run --preview` prints a program's plan, `--apply PLAN` performs exactly it, `--undo RUN` reverses it* (Proposal item P6, `Docs/Proposals/2026-11-24-greenfield-language.md` P6 and the "Preview, apply, undo" example; first review `Docs/Audits/2026-11-24-greenfield-language-review.md` §C6 and C24)
- **Audited baseline:** the a47 card worktree at commit `f73530c55ea` plus its uncommitted tree
- **Verdict:** **CONDITIONAL PASS — build after one owner ballot (B1), with the mechanism below and rows R1–R9.** The one ballot is the meaning of `jet run --preview`, which today is a different, shipped feature. Ballot B2 is recorded only in case the owner reads "providers" in the card text as Core's `#Context` service traits; the review recommends against that reading.

---

## 1. Executive Summary

P6 promises three run modes over one recorded plan: preview a program's world-changing effects without changing the world, apply exactly that plan or refuse when the world moved, and undo a run. The idea holds and the strongest prior art (Terraform's saved plans, Kubernetes server-side dry-run, overlay file systems, rr) shows which parts are tractable. Implemented as the card text reads, it fails on five findings in the live tree:

1. **F1 — the premise "every write effect goes through a provider" is false.** The `D-CORE-PROVIDER1` service traits in `Core/Effects/Providers.jet` are tiny (`FileSystem` has `read_text`, `write_text`, `exists`; `Network` has `resolve`; `ProcessRunner` has `run_status`). Core's real services never dispatch through them: `Core/Files/Files.jet` reaches the OS through `jet.runtime.files` directly, and so do `core.net`, `core.process` and the DB engine. Installing recording `#Context` providers would record almost nothing.
2. **F2 — the one real door is under-classified.** Every Core service reaches the OS through the 606 `jet.runtime.*` members declared once in `Compiler/JetFoundation/Source/Registry/RuntimeInterface.jet`, each with an effect row. That registry is the natural recording seam, but its rows cannot drive a preview yet: `jet.runtime.sys` declares `fd_write`, `kill`, `mkfifo`, `mknod`, `utime`, `clock_set`, `setuid`, `set_rlimit` and `shared_write` as bare `Env`, and the DB storage door (`jet.runtime.db` `vfs_write`, `vfs_truncate`, `vfs_unlink`, `vfs_sync`) declares the bare `DB` root. Only 196 of 606 rows carry a write leaf today (files 68, net 88, process 27, mod 6, watcher 3, sys 2, tasks 1, data 1).
3. **F3 — `jet run --preview` already exists and means something else.** `#7035` c4 shipped a static preview: `Compiler/JetCLI/Source/CLI/Front.jet:2242-2256` routes `run --preview` to `jet_cli_run_preview` (`Compiler/JetCLI/Source/CLI/InspectRights.jet:613-748`), which lists the `Adds`/`Replaces` effects a run *could* reach, highlights `Replaces`, prints MCP `ToolAnnotations` and reports `"executed":false`. `Docs/Spec/spec.md:4015-4024` documents it. P6's preview runs the program. Two meanings cannot share one flag; that is owner ballot B1.
4. **F4 — three plan-then-apply engines exist or are planned, and P6 would add a fourth.** `SourceTransaction.jet` (journaled multi-file publish plus undo for `jet fix`/codemods), `jet new --preview` (`NewApp.jet`), `jet build --import --preview` (`ImportPlan.jet`), and the unbuilt `jet generate --apply` (`#6952` c2/c5: atomic writes plus a receipt). P6 has to land as the one planned-writes engine, not beside them.
5. **F5 — nothing captures a call path outside a fault.** The only stack walk is the fault report (`Compiler/JetRuntime/Source/Fault.jet`, `Assets/FaultReport/report.S`: frame-pointer chain resolved through `.debug_jetline`) and `trap_backtrace` in `Trap.jet`. Criterion 2's "its call path" needs a non-fatal walk on every recorded step.

With the mechanism in §5 (record at the runtime door; the door's rows are the one source of which members record; an in-runtime overlay so reads see the preview's own writes; preview stops at the first effect it cannot simulate; plans are a typed Core value; apply checks preimages and identities and publishes through the one journaled engine; undo restores preimages from a bounded run store), every criterion is buildable.

---

## 2. Strongest Existing Solutions & Primary-Source Lessons

| System | Primary source | Mechanism | Lesson for `#7007` |
|---|---|---|---|
| **Terraform plan / apply** | [Terraform CLI: `plan`](https://developer.hashicorp.com/terraform/cli/commands/plan), [`apply` with a saved plan](https://developer.hashicorp.com/terraform/cli/commands/apply) | `plan -out=FILE` saves a plan; `apply FILE` performs exactly it and refuses a stale plan when state changed ("Saved plan is stale"). | Apply must check the plan against the world *before* the first write and refuse, naming the drift. A saved plan is a versioned, opaque-to-users but machine-readable file (`terraform show -json`). |
| **Kubernetes server-side dry-run and `kubectl diff`** | [Kubernetes: dry-run](https://kubernetes.io/docs/reference/using-api/api-concepts/#dry-run) | The server runs admission and validation but does not persist; clients may only send `dryRun` to handlers that declare `sideEffects: None/NoneOnDryRun`. | A dry run is only honest when *every* handler on the path declares how it behaves under dry-run. Unknown handlers must refuse, not pretend: Jet's door rows play the role of `sideEffects`. |
| **PowerShell `-WhatIf` / `ShouldProcess`** | [about_Functions_CmdletBindingAttribute](https://learn.microsoft.com/en-us/powershell/module/microsoft.powershell.core/about/about_functions_cmdletbindingattribute), [Everything about ShouldProcess](https://learn.microsoft.com/en-us/powershell/scripting/learn/deep-dives/everything-about-shouldprocess) | Each cmdlet opts in by calling `ShouldProcess`; native executables and cmdlets that forget it run for real under `-WhatIf`. | Opt-in previews leak. Jet must intercept at a layer the program cannot skip (the runtime door) and must stop on anything it cannot intercept (child processes, foreign code). |
| **Chef why-run, Puppet `--noop`, Ansible `--check`** | [Chef why-run](https://docs.chef.io/chef_client_overview/#why-run-mode), [Puppet noop](https://www.puppet.com/docs/puppet/7/configuration.html#noop), [Ansible check mode](https://docs.ansible.com/ansible/latest/playbook_guide/playbooks_checkmode.html) | Simulate each resource independently; Chef documents that why-run "assumes" earlier resources succeeded, so dependent steps diverge from the real run. | A preview that does not let later reads see earlier simulated writes lies about dependent steps. Jet's preview needs read-after-write consistency, i.e. an overlay, not just a log. |
| **rsync `--dry-run`, `git apply --check`** | [rsync(1)](https://download.samba.org/pub/rsync/rsync.1), [git-apply(1)](https://git-scm.com/docs/git-apply) | Compute the full change list against the live target and print it; `--check` validates a patch against preimages. | Plan entries key on the target plus a preimage fingerprint, so apply can validate every entry before touching any. |
| **overlayfs, Linux namespaces, Landlock** | [overlayfs](https://docs.kernel.org/filesystems/overlayfs.html), [Landlock](https://docs.kernel.org/userspace-api/landlock.html) | A copy-on-write upper layer over the real tree; Landlock denies writes outside allowed paths without privileges. | A kernel overlay needs privileges and is Linux-only and loses call paths; an in-runtime overlay is portable and keeps call paths. Landlock is the right *backstop*: a preview process that somehow bypasses the door gets `EACCES`, never a changed world. |
| **rr / Pernosco record–replay** | [rr project](https://rr-project.org/) | Record nondeterministic inputs at the syscall boundary, replay deterministically. | Jet already records inputs and sync order (`RecordReplay.jet`); preview must reuse that event stream, not invent a second input log. |
| **Pulumi preview** | [pulumi preview](https://www.pulumi.com/docs/iac/cli/commands/pulumi_preview/) | Runs the real program with resource registration intercepted by the engine. | Running the real program (not static analysis) is what P6 asks for; interception must sit in the engine every resource registration passes through. |

---

## 3. Live Inventory — every place the fact or operation lives today

### 3.1 The world-changing operations (the doors)
- `Compiler/JetFoundation/Source/Registry/RuntimeInterface.jet`: 606 `jet.runtime.*` members with their declarations and effect rows. Members whose row carries a write leaf: `jet.runtime.files` 68 of 148 (e.g. `entries_mkdir -[FS.Add]>`, `entries_copy -[FS.Replace]>`), `jet.runtime.net` 88 of 101, `jet.runtime.process` 27 of 53, `jet.runtime.mod` 6, `jet.runtime.watcher` 3, `jet.runtime.sys` 2, `jet.runtime.tasks` 1, `jet.runtime.data` 1.
- Under-classified door rows (F2): `jet.runtime.sys` `fd_write`, `fd_close`, `kill`, `mkfifo`, `mknod`, `utime`, `clock_set`, `setuid`, `setgid`, `set_rlimit`, `setpriority`, `sched_set`, `set_current_dir`, `shared_write*`, `shared_store` are bare `Env`; `jet.runtime.db` `vfs_open`, `vfs_write`, `vfs_truncate`, `vfs_unlink`, `vfs_sync`, `vfs_lock`, `job_publish_parts` are bare `DB`.
- Implementations: `Compiler/JetRuntime/Source/Public/Files.jet`, `HostHeldDirectory.jet` (`jet_fs_remove_at` through `unlinkat`, `jet_fs_rename_at` through `renameat`/`renameat2`), `HostFiles.jet`, and the net, process and DB VFS modules beside them.
- Core callers: `Core/Files/Files.jet` (about 60 write functions: `write`, `write_bytes`, `remove`, `rename`, `create`, `set_mode`, `symlink`, …) call `rt: jet.runtime.files` directly; `core.net`, `core.process` and `core.db` do the same with their doors.

### 3.2 Providers (`D-CORE-PROVIDER1`)
- `Core/Effects/Providers.jet`: `#Effect` traits `Clock`, `FileSystem` (`read_text`, `write_text`, `exists`), `Random`, `Environment`, `Console`, `Logger`, `Network` (`resolve`), `Database` (`get_row`, `put_row`), `ProcessRunner` (`run_status`), each with a host default and test fakes, installed through `#Context`. `Compiler/JetFoundation/Source/Registry/EffectVocabulary.jet:140-152` reads the file as the provider vocabulary.
- No Core service dispatches through these traits (F1).

### 3.3 Effect classes
- `Compiler/Prelude/Effects.jet`: `EffectAccess` `.Reads`/`.Adds`/`.Replaces`, `irreversible`, `tool_annotations`. `D-EFFECT-CLASS1=A` is ratified (Read/Add/Replace leaves with checked `#Repeatable`); its build is `#7035`. The card's clause "until P7 is settled every write effect counts as destructive" is satisfied by reading the class from this one place: `Adds` and `Replaces` both count as writes, and only `Reads` passes.

### 3.4 Static preview and tool annotations (`#7035` c4)
- `Compiler/JetCLI/Source/CLI/Front.jet:771` (special case), `:2104` (`JET_CLI_RUN_PORTED_FLAGS` lists `--preview`), `:2242-2256` (`run --preview` becomes `JetCLIPlan.Inspect{action: "preview"}`).
- `Compiler/JetCLI/Source/CLI/InspectRights.jet:613-748` `jet_cli_run_preview`.
- `Compiler/JetCLI/Tests/RunPreviewAndToolAnnotations.jet`.
- `Docs/Spec/spec.md:4015-4024`.
- `Compiler/JetFoundation/Source/Registry/CLICommands.jet:1049`: the `--preview` flag help names only `new`, `bind --update` and `build --import`, not `run`; `:1048` `--apply` names `self-update`/`generate`/`new`. The command-model rows near `:814-835` list `run --record` but no `run --preview`, `run --apply` or `run --undo` form.

### 3.5 Plan-then-apply engines (F4)
- `Compiler/JetCLI/Source/CLI/SourceTransaction.jet`: durable journal before the first rename, preimage bytes, `FileID` identity checks at publish, `jet_cli_undo_source_changes` (`:469`), used by `Codemod.jet:2011`. Bound: `JET_CLI_TRANSACTION_MAX_BYTES` (64 MiB). Scope: project-rooted source files only.
- `Compiler/JetCLI/Source/CLI/NewApp.jet`: `jet new --preview`.
- `ImportPlan.jet`: `jet build --import --preview`.
- `#6952` c2, c3, c5 (open): `jet generate --apply` writes declared outputs atomically, records a receipt, leaves no partial outputs.

### 3.6 Recording, replay and call paths
- `Compiler/JetRuntime/Source/RecordReplay.jet`: `JET_RECORD`/`JET_REPLAY` input and sync-order log (no writes recorded).
- `Compiler/JetCLI/Source/CLI/Host.jet:3307-3347` `jet_cli_run_recorded`; artifact `.jet/replays/NAME.jetproof-replay` (`ProveReplay.jet`); `Docs/Spec/observability.md:2010-2051`; `Docs/Spec/proof-replay-decisions.md:371-375`.
- Call paths: `Compiler/JetRuntime/Source/Fault.jet` with `Assets/FaultReport/report.S` (frame pointers plus `.debug_jetline`), `Trap.jet` `trap_backtrace`.

### 3.7 Launch and confinement
- `Compiler/JetCLI/Source/CLI/Host.jet` `jet_cli_launch`, `jet_cli_launch_child_wait`, `jet_cli_launch_plan` (`:3035`).
- `Compiler/JetBackend/Source/Image/Loader.jet:1843-` Landlock rights; `Compiler/JetFoundation/Source/Policy/EffectScope.jet:157` `EffectScopePaths`.

---

## 4. Attacks

| # | Claim attacked | Attack | Resolution |
|---|---|---|---|
| A1 | "Run the program with recording providers for every write effect." | F1: Core does not go through the provider traits, so `#Context` recorders miss every real write. Rebuilding Core on the traits duplicates the 606-member door as a second surface (a second copy of one fact). | Record at the runtime door, where every service already passes. The preview is a build profile whose providers for the door's write members are recorders (§5.1). The door is the host provider; no Core code changes its calls. |
| A2 | "Every write effect" is knowable. | F2: rows like `fd_write: Env` and `vfs_write: DB` hide writes. | Row R1: reclassify every door row to its true leaf and add a `preview` column; a guard refuses a write-capable row without one. |
| A3 | A recording preview tells the truth about later steps. | Chef why-run's divergence: if step 2 reads what step 1 wrote, a log-only preview reads the old world. | In-runtime copy-on-write overlay: preview writes land in a private store, reads and directory listings consult it first (§5.2). |
| A4 | Every effect can be simulated. | Network sends, child processes, signals, foreign calls and writable memory maps cannot be simulated in-process. PowerShell's native executables are the cautionary case. | Such members are class `Stop`: the preview ends at the first one and the plan names it as the next step with its call path. Plans that end at a stop are marked incomplete. |
| A5 | The preview cannot change the world. | Foreign code or a raw syscall in unsafe code can bypass the door. | The preview child runs under Landlock denying every file write outside its overlay store (and network connect/bind where the kernel's Landlock ABI has it). A bypass fails with `EACCES`. A foreign call is itself a `Stop` step. Where Landlock is unavailable, a program that links foreign code is refused in preview mode with a named diagnostic. |
| A6 | Apply performs "exactly" the plan. | Time, randomness and input differ on a rerun; Terraform reruns nothing and applies the saved diff. | A complete plan is applied from the plan alone: its recorded bytes and operations, never by rerunning the program. An incomplete plan reruns the program in apply mode: each write is matched to the plan by key (target plus operation, not position, per the first review's fix (d)), a mismatch stops with the differing step named, and the stop step asks to confirm before it runs. |
| A7 | Apply refuses when a target changed. | Check-then-write races (TOCTOU). | Each plan entry stores a preimage fingerprint (absent, or kind, size, mode, SHA-256, link target). Apply checks every entry before the first write and refuses, listing every difference. It then rechecks identity at publish using the `FileID` method `SourceTransaction.jet` already uses. |
| A8 | Undo reverses every effect. | Journals grow without bound (first review fix (c)); later edits make undo destructive; appends, deletes of huge trees, sends and spawns are not reversible. | Undo restores preimages in reverse order from `.jet/runs/<RUN>/`. It refuses each target whose current fingerprint differs from what the run left, and names every step it cannot reverse (stop-class steps, steps whose preimage exceeded the store bound). The store is bounded by size and count, and an evicted run is refused by name. |
| A9 | Plans are safe to print and keep. | Written bytes may contain secrets (first review fix (e)). | The printed and JSON plan carry digests and sizes, never contents. Content blobs live in `.jet/plans/<id>/blobs/`, written mode 0600. |
| A10 | Order is well defined. | Tasks write concurrently. | Steps are numbered in the runtime's existing sync order (`RecordReplay.jet` turn order), so the plan's order is the order apply uses. |
| A11 | One preview concept. | F3 and F4. | B1 decides the flag. One planned-writes engine (R6) serves run apply/undo, codemods, `jet new`, `jet generate` and imports. |
| A12 | Agents can request preview. | No agent-facing tool server exists in `Core` or `Compiler` today (no `tools/call` anywhere); C24's "every program is a tool server" is unbuilt. | Agents and tool runners invoke `jet run --preview --json FILE` and decode stdout as the documented `core.run.Plan` value. A Jet tool runner gets the same through `core.process` plus `Plan.decode`. No runner-specific protocol is added. |
| A13 | Editor grammars change. | The feature adds CLI flags and a Core type, not syntax. | The grammar part of criterion 6 is met by regenerating the grammars and showing no diff. That proof is stated explicitly rather than claimed silently. |

---

## 5. Mechanism

### 5.1 Recording seam: the runtime door, classified once
Each `RuntimeInterfaceRow` gains one `preview` class, and the row's effect leaf and its class are the single source of what the preview does:
- `Pass`: reads, clock, entropy, environment reads. These run for real; their results enter the existing input log so an incomplete plan's apply rerun can detect divergence.
- `Overlay`: file and DB-VFS writes (`jet.runtime.files` write members, `jet.runtime.db` `vfs_*` writes, `jet.runtime.sys` `fd_write` to a file descriptor the overlay owns, `mkfifo`/`mknod` excluded). These perform into the overlay and record a plan step.
- `Stop`: network sends and listens, process spawn/fork/kill/signal, foreign module load and call (`jet.runtime.mod` `open_context`, `resolve_*`), writable maps, clock set, privilege changes, writes to inherited descriptors that are not stdout or stderr. These end the preview with a stop step.

stdout and stderr writes run for real: the preview shows the program's own output, and console output is not a world change the plan applies. A guard (R1) fails when a row with a write leaf has no class, or when a `Pass` row carries a write leaf.

`jet run --preview` builds the program with the preview profile, which links the recorder implementations (in `Compiler/JetRuntime/Source/Public/Preview*.jet`) for every `Overlay` and `Stop` member. Normal builds are untouched and pay nothing.

### 5.2 Overlay
Per preview a private store `.jet/plans/<id>/overlay/` holds whole-file copies made on first write, tombstones for removes, and a rename map. Path resolution in the held-directory functions consults the overlay first. Directory listings merge the overlay. Stat answers from the overlay entry. The DB VFS reads and writes pages through the same store. A program sees its own writes. The real tree is never opened for writing.

### 5.3 Plan value (`core.run.Plan`)
A documented, `#Codable` Core type, also written to `.jet/plans/<id>.jetplan` as JSON:
- `Plan{version, id, program: PlanProgram{path, source_digest, build}, args: [String], complete: Bool, steps: [PlanStep], stop: PlanStop?}`
- `PlanStep{index, effect: String, access: EffectAccess, target: String, call_path: [PlanFrame], change: PlanChange, before: Fingerprint}`
- `PlanChange` cases: `Write{blob, size, mode}`, `Append{blob, size}`, `Remove`, `RemoveDirectory`, `MakeDirectory{mode}`, `Rename{to}`, `SetMode{mode}`, `Link{to}`, `Symlink{to}`, `DatabasePages{blob}`
- `Fingerprint` cases: `Absent`, `File{size, mode, sha256}`, `Directory{mode}`, `Symlink{to}`
- `PlanStop{effect, target, call_path, reason}`
- `PlanFrame{function, file, line}`

The human output is one line per step (`effect  target  ← call path`), then the stop, then a count.

### 5.4 Call path
A non-fatal variant of the fault reader walks the frame-pointer chain and resolves each frame through `.debug_jetline` (R4). Preview builds always keep the location tables.

### 5.5 Apply and undo
`jet run --apply PLAN` loads the plan and checks the program's source digest and every step's `before` fingerprint. Any mismatch refuses before any write, with a registered diagnostic listing each difference. It then publishes through the one journaled engine (R6, generalised from `SourceTransaction.jet` beyond project roots). The run gets an id and a record `.jet/runs/<RUN>/` with the plan, the preimage blobs and the post-state fingerprints.

`jet run --undo RUN` reverses the recorded steps in reverse order with the same engine. It refuses each target whose state differs from what the run left, names the steps no provider can reverse, and exits non-zero when anything was not reversed.

---

## 6. Binding Cutover List

1. **Static preview (`#7035` c4)**, per B1. Under the recommended option, `jet_cli_run_preview` (`InspectRights.jet:613-748`) and the `run --preview` route to `JetCLIPlan.Inspect` (`Front.jet:2242-2256`, `:771`) are deleted. The static effect listing and `ToolAnnotations` stay on `jet inspect rights` (which already prints them). `RunPreviewAndToolAnnotations.jet` moves its annotation assertions to `jet inspect rights`, and `Docs/Spec/spec.md:4015-4024` is rewritten for the run mode. `#7035` c4's wording changes accordingly.
2. **Flag and command registry:** `CLICommands.jet:1048-1049` help text names `run`; a new `--undo` flag row; `run --preview`, `run --apply`, `run --undo` command-model rows; `JET_CLI_RUN_PORTED_FLAGS` (`Front.jet:2104`) gains `--apply` and `--undo`.
3. **Runtime door rows:** every row in `RuntimeInterface.jet` reclassified to its true leaf (F2), plus the `preview` column. Core declarations whose rows change follow in the same cutover.
4. **One planned-writes engine:** `SourceTransaction.jet`'s journal, preimage and identity logic becomes the engine for run apply/undo. `jet new --preview`, `jet build --import --preview` and `#6952`'s `jet generate --apply` use it, and their private apply code is deleted.
5. **One input log:** preview `Pass` results go through the `RecordReplay.jet` event writer, with no second log.
6. **One stack walker:** the fault report's frame and line resolution is shared by faults, traps and plan call paths.
7. **Diagnostics:** stale plan, program changed since preview, undo target changed, unknown or evicted run, preview refused (foreign code without Landlock), and preview stopped (an exit status, not an error). All are registered in `Compiler/Prelude/Diagnostics.jet`, with UI snapshots.
8. **`Core/Effects/Providers.jet`:** its doc comments stop claiming the traits are how Core's services reach the host. The traits remain the `#Context` replacement seam for tests (`D-EFFECT-HANDLE1`).

---

## 7. Rows and Ballots

### Ballots (owner)
- **B1 — what `jet run --preview` means.**
  - (A) *Recommended:* the P6 run mode. The static listing and `ToolAnnotations` live only on `jet inspect rights`, and `#7035` c4 is reworded to name that command.
  - (B) Keep the static listing on `--preview` and give the run mode another flag. This contradicts `#7007`'s title and criteria.
  - (C) `--preview` runs the program and prints the static "may reach" listing as the plan's header. That keeps both, at the cost of two answers in one output.

  B1 gates criteria 2 and 5 and cutover 1.
- **B2 — where recording happens** (only if the owner reads the card's "providers" as the `#Context` traits).
  - (A) *Recommended:* the runtime door, classified per member (§5.1). It covers every Core service and adds no second surface.
  - (B) Rebuild every Core service on full `#Context` provider traits and record there. That duplicates the door and still misses the DB VFS and foreign code.

### Rows (new criteria on `#7007`)
- **R1** Every `jet.runtime.*` row carries its true effect leaf and a preview class; a guard refuses a write-capable row without one.
- **R2** Preview build profile: recorder implementations for every `Overlay` and `Stop` member, linked only into preview builds.
- **R3** In-runtime overlay with read-after-write consistency for files, directories and the DB VFS.
- **R4** Non-fatal call-path capture shared with the fault report.
- **R5** The preview child runs under Landlock with writes denied outside its overlay store. A program linking foreign code is refused in preview where Landlock is unavailable.
- **R6** One planned-writes engine (journal, preimages, identity-checked publish, undo) used by run apply/undo, codemods, `jet new`, `jet build --import` and `jet generate`.
- **R7** A bounded run store `.jet/runs/` with eviction, and refusal of evicted runs by name.
- **R8** Plans print and serialise digests and sizes only; blobs are stored mode 0600.
- **R9** Diagnostics for stale plans, changed programs, changed undo targets and unknown or evicted runs, each with a failure-path case.

---

## 8. Verdict

**CONDITIONAL PASS.** The mechanism is sound once recording moves to the one door every service already uses, the door's rows say truthfully which members change the world, and the preview gets an overlay and a stop rule. Build criteria 2–6 with rows R1–R9 after the owner decides B1 (and B2, if raised). Until B1 is decided, the shipped static `jet run --preview` stays as it is.
