# Design review: run modes, `jet run --preview` / `--apply PLAN` / `--undo RUN` (#7007)

- **Date:** 2026-12-14
- **Card:** #7007, "Run modes: jet run --preview prints a program's plan, --apply PLAN performs exactly it, --undo RUN reverses it" (planning, P2, epoch G2, no ballots raised). Source: the greenfield-language proposal (item P6 and its worked example "Previewing what a program would do") and its first review (§C6 run modes, §C24 tool servers). Both are **untracked drafts in the owner's checkout, not in git**: no commit, including the review baseline, contains them. This review therefore does not cite their line numbers. The passages it relies on are quoted under "Quoted source passages" below, and the labels C6(a)–C6(f) in §4 refer to those quotes.
- **Baseline:** review worktree at `743ace5c7a0` (dev, Batch-21, which carries the #7030 effect-provider-trait work). Every `file:line` below was read from that tree in this session unless it is marked *unverified*. Line numbers are locators: cutover rows are keyed to symbols.
- **Supersedes:** `Docs/Audits/2026-12-05-run-modes-review.md` (CONDITIONAL PASS, F1–F5, B1–B2, R1–R9). Section 1.9 re-checks each of its findings. Where the two reviews disagree, this one is binding. Only the owner may delete the old file, so it stays.
- **Method:** read-only. Nothing was built, run or timed. Every cost statement is structural and unmeasured. Outside systems are cited from their public documentation as remembered; none was re-fetched.
- **Verdict:** **CONDITIONAL PASS.** The mechanism in §3 holds. Build it only after ballots B2 and B3, which block the runtime work, and B1 and B4, which block the CLI surface. B5 and B6 may follow, but they must settle before the Core type is published. Every other gap is a criterion row (R1–R22).

### Quoted source passages

Quoted from the untracked drafts as they stood on 2026-12-14, so this audit
stands on its own.

- **Proposal P6, "Language":** "Because every effect goes through a handler,
  the runner can give any program a different world: `run --preview` installs
  handlers that record destructive effects instead of doing them and prints
  the plan; `run --apply PLAN` performs exactly that plan, refusing if the
  world changed; `run --undo RUN` reverses what an undo-capable handler
  recorded." "Change for Jet": "Add `--preview`/`--apply`/`--undo` to
  `jet run`, built on D-CORE-PROVIDER1 providers and the safety classes of P7."
- **Proposal worked example (`cleanup.jet`):** a script that lists a
  directory and removes every file whose modified time is older than a given
  age, so it reads the clock and each file's `modified` time before deciding.
  Its preview prints one `would remove …` line per file, then
  `2 changes. Run with --apply to perform them.` (The draft's code is written
  in proposal-era names that are not ratified Jet API, so this review reuses
  only the example's behavior, not its code.)
- **First review §C6, attacks:** "(a) A network POST, a payment, or a launched
  program cannot be simulated. (b) A preview may differ from the real run,
  because time, randomness and the network change between them. (c) An undo
  journal grows without bound. (d) A run that diverges in effect order after
  any refactor makes replay against a build useless. (e) Recordings contain
  production data and secrets. (f) FFI calls bypass handlers."
- **First review §C6, adopted fix (b):** "Apply commits the exact overlay the
  preview showed when the preview ran to completion; otherwise it reruns for
  real and stops to confirm at the same step." (Ballot B3 option C.)
- **First review §C24 fix (b):** "The server runs under explicit grants, and
  destructive tools preview first by default."

---

## 0. Summary for the owner

1. **The premise "every effect goes through a handler" is false today, and the gap is bigger than the 12-05 review measured.**
   - `core.files` writes reach the runtime door directly: 212 `rt.<name>(` call sites on 208 lines of `Core/Files/Files.jet` (none in comments; counting rule in §1.1), and no `FS` trait dispatch.
   - The DB engine writes through `rt.vfs_*`.
   - Sealed files write through row-less `jetc_*` door functions.
   - `HostFS` is a public zero-field struct, so any safe code can construct it and write past a `#Context(FS: …)` recorder.
   - Recording therefore has to sit at the one layer safe code cannot get around: the Core-private runtime door.
2. **The door's effect rows cannot serve as the classifier yet.** It has 594 rows:
   - 75 `sys` rows are bare `Env`. They include `kill`, `setuid`, `clock_set` and `fd_write`.
   - All 25 `db` rows are bare `DB`.
   - No `net` row has a leaf.
   - Seven `jetc_*` writers carry no row at all.
   - The fix is an explicit world class per row, held by a guard.
3. **`--preview` already means four different things**, and "show changes without writing" has three spellings (`--preview`, `--dry-run`, and `--check` beside them). That collides with the ratified one-lexicon rule. This card is the cutover point, so the lexicon goes to a ballot (B4).
4. **Apply should be Terraform-style: apply the saved plan as data, never re-run the program.**
   - This is the only design in which a program cannot act differently between preview and apply.
   - It reuses the transactional engine Jet already has (`SourceTransaction.jet`) instead of building a fourth one.
   - Plans that stop early cannot be applied this way. B3 decides their fate.
5. **Call paths are now cheap to get.** `context.trace` landed (`Fault.jet`), so the 12-05 review's F5 is stale. Two traps remain: a per-call `mmap` stub, and divergence when a frame is inlined.

---

## 1. Grounded current state (verified at `743ace5c7a0`)

### 1.1 Providers exist; nothing forces Core through them

|Fact|Evidence|
|---|---|
|`FS`/`Net` are `#Effect` provider traits. Each has leaf sub-traits (`FSRead/FSAdd/FSReplace`, `NetRead/NetAdd/NetReplace`) and a default host provider.|`Core/Effects/Providers.jet:67-153`|
|The `FS` trait is three methods: `read_text`, `write_text -[FS.Replace, State.Replace]>` and `exists`. It has no remove, rename, append, mkdir, walk or stream.|`Core/Effects/Providers.jet:137-141`|
|`HostFS` is a **public zero-field struct**. Its doc examples call `HostFS{}.write_text(...)` directly. It writes through `rt_files.writer_refusal`, then `rt_files.fault_should_fail("FS.Replace")`, then `rt_files.write_bytes_os`.|`Core/Effects/Providers.jet:156-203`|
|`DB` has `get_row`/`put_row`. `HostDatabase` is a placeholder that answers `None`/`true`.|`Core/Effects/Providers.jet:817-822`|
|`core.files` imports `rt: jet.runtime.files` and calls the door at 212 sites (on 208 lines). 56 functions carry `FS.Add`/`FS.Replace` rows. None dispatches through the `FS` trait.|`Core/Files/Files.jet:17`. Count: `git grep -o -P '\brt\.[a-z_][a-z0-9_]*\(' -- Core/Files/Files.jet \| wc -l` gives 212; `git grep -c` with the same pattern gives 208 lines; filtering those lines for a leading `//` leaves 0 comment hits|
|The DB engine writes the door directly (`rt.vfs_write`, `vfs_truncate`, `vfs_unlink`, shm included).|`Core/DB/Engine/OS.jet:384, 452, 469, 654, 731, 928, 993, 1016, 1057, 1307`|
|Sealed files write through row-less door functions (`rt.jetc_write`, `jetc_create_named`, `jetc_link`).|`Core/Files/Sealed.jet:116, 175, 235, 335, 394, 447`; `Core/Files/Files.jet:1945`|
|Sema discharge: a concrete handler in `#Context` discharges the effect; a trait-object handler keeps the ceiling. `#Context(FS: …)` discharges the whole token by prefix coverage.|`Compiler/JetSema/Source/Sema/Statements/ContextBlocks.jet:185-207, 328-333`; `Effects/Library.jet:1065-1101`; `Effects/Checks.jet:884-893, 4488-4500, 14161-14202`; spec `Docs/Spec/spec.md:5854-5918` ("discharges every leaf of `FS`")|

### 1.2 The door is the lowest layer safe code can reach

- A `jet.runtime` member "is Core's alone": `Compiler/JetSema/Source/Sema/Calls/Core.jet:376-386`.
- The generated interface makes members `priv` and enforces this with E1001/E0605: `Compiler/JetDriver/Source/Driver/RuntimeInterface.jet:1-83`.
- So user code can reach the host only through Core (and so through the door), or through `#Unsafe`/FFI.

### 1.3 Door rows

`Compiler/JetFoundation/Source/Registry/RuntimeInterface.jet` has **594 rows** (606 at the 12-05 review).

|Family|Effect rows (count)|Problem for preview|
|---|---|---|
|files|FS.Read 41, none 30, FS.Replace 25, FS.Add 24, bare `FS` 19, Time.Wait 6, Env.Read 2, `FS.Read, FS.Replace` 2, Time 1|The bare `FS` rows include writers (`create_dir_all_raw :200`, `temp_directory_raw`) mixed with `walk_*` readers. `jetc_write/create_named/link/tmpfile/fsync/close/seek` (`:291-298`) have **no row**.|
|net|`Net, Time.Wait` 54, `Net` 34, none 13|No Read/Add/Replace leaf, so a GET cannot be told from a POST at the door.|
|process|none 26, Exec 23, `Exec, Time.Wait` 2, Exec.Args/Exec.Exit/FS.Read/IO 1 each|Spawn is distinguishable.|
|sys|bare `Env` 75, none 8, Env.Read 3, Env.Replace 2, Exec 2|`fd_write :426`, `shared_write :428`, `set_current_dir :438`, `kill :474`, `mkfifo`, `mknod`, `setuid`, `setgid`, `set_rlimit`, `clock_set`, `fd_close` are all bare `Env`. Process-local state is mixed with world-changing calls.|
|db|bare `DB` 25 (`vfs_*`, `job_publish_parts`, `job_sleep_ms`; `vfs_write :515`)|Reads and writes share one root.|
|other|data FS 1; watcher FS/Exec/Net/IO; log 26 `Log`; term 21 `IO`|stdout/stderr/log are pass-through.|

**Conclusion:** the declared rows cannot classify door calls as read, overlay or stop. Each row needs an explicit world class, held by a guard (R1).

### 1.4 The runtime already has three "runner world" mechanisms

- **Fault schedule.** `Compiler/JetRuntime/Source/FaultSchedule.jet:9-14, 86-90`.
  - An unarmed program pays one load of the `fault_check_code` cell, and the check's code and TLS are not linked in.
  - `jet_fault_should_fail(operation)` is keyed by **leaf selector strings** (`"FS.Replace"`).
  - It is called from `Public/Files.jet:49, 129` (`writer_refusal`), `FilesStreams.jet:9, 66`, `CompilerFS.jet:211`, `NetRoutes.jet:452`, `ProgressState.jet` and `RouteTerm.jet`.
  - It is a cheap door-level interposition point, but string-keyed and opt-in per call site.
- **Deterministic world.** `World.jet` (`jet_world_now/advance/wait_idle/history_into`; `RuntimeInterface.jet:548-551`; `HostTime.jet:165-175`).
- **Record/replay.** `RecordReplay.jet:1-38` defines modes `REPLAY_OFF/RECORD/REPLAY/SCHEDULE` and logs sync order and inputs (clock, entropy, env, args, file/pipe/socket reads), capped at `REPLAY_EVENTS_MAX 2097152`.
  - The mode comes from `JET_RECORD`/`JET_REPLAY` at observation start (`replay_start`, 184-207).
  - The runtime writes the recording file itself.
  - The CLI's `jet_cli_run_recorded` (`Compiler/JetCLI/Source/CLI/Host.jet:3417-3450`) is the exact launch template a preview needs:
    - child launch;
    - a scratch file named in the environment;
    - publication by the CLI after the child exits.
- **Conflicting binding text.** The #7030 Wave-3 cutover (`Docs/Audits/2026-11-25-effect-trait-review.md` Addendum §A.2, lines 479-499) disagrees with the 12-05 run-modes review's cutover item 8.
  - #7030 item 2 routes Core services through their providers.
  - #7030 item 3 specializes `ir_effect_call` statically (`Compiler/JetIR/Source/BuildTraits.jet:902-975`, which today always emits `jet_ctx_value_find`).
  - #7030 item 4 retires the `FaultSchedule` string hooks and the `World`/`LogicalEnvironment` TLS worlds into providers.
  - The 12-05 review's item 8 said to stop claiming that Core reaches the host through the traits.
  - §3.2 reconciles the two.

### 1.5 Confinement exists

- `x64_confine` (`Compiler/JetBackend/Source/Image/Loader.jet:1876-`) uses Landlock: read and write scopes under a path, with truncation handled from ABI 3.
- Its own comment (`:1873-1875`) states three limits, and each matters here:
  - access through an **already-open descriptor** is not confined;
  - **running programs** is not confined;
  - if confinement fails it returns a reason and **nothing is confined**.
- The launch passes `scope` (`Host.jet:3136-3161`, `jet_cli_launch_plan`). A write-confined run gets no temp folder (`Host.jet:3452-3459`).

### 1.6 Today's `--preview`, and its siblings

- **`jet run --preview` is static.**
  - `Compiler/JetCLI/Source/CLI/Front.jet` special-cases it at `:812`, puts it in `JET_CLI_RUN_PORTED_FLAGS` at `:2195`, and maps it to `JetCLIPlan.Inspect{action: "preview"}` at `:2336-2350`.
  - `InspectRights.jet:612-747` (`jet_cli_run_preview`) prints `Preview (not run):` and JSON `run.preview` with `"executed": false` and `tool_annotations`.
  - Spec: `Docs/Spec/spec.md:3875-3884`. Reference: `Docs/Spec/Reference/core-library.md:777`.
  - Tests: `Tests/Cases/Effects/run_preview_lists_adds_and_replaces.case:8-20` (the golden prints `FS.Replace("notes.txt")`, so static targets are already path-scoped) and `Compiler/JetCLI/Tests/RunPreviewAndToolAnnotations.jet`.
  - **#7035 is done**, and its c4 ("`--preview` lists every Adds and Replaces effect a run would reach … ToolAnnotations") is verified. A closed criterion must not be broken or reworded.
- **`jet dev --preview` renders named UI previews.** See `Front.jet:3673-3677` and `Previews.jet`.
- **`--preview` is also a flag on `new`, `bind --update` and `build --import`** (`CLICommands.jet:1077`). Its help text does not mention `run`. The command model has a `dev --preview` row (`:848`) but **no `run --preview` row** (`:818-861`).
- **`--dry-run` covers the same meaning** on `fix/fmt/package/import/inspect codemod/generate` (`:1141`). `ImportPlan.jet:94` even says "choose preview (--dry-run)".
- **`--apply` belongs to `self update`/`generate`/`new`** (`:1076`). `generate` takes `[--apply|--dry-run]` (`:303`). `self update` takes `--dry-run --apply` (`:247`).
- **A preview/apply/undo trio already exists, spelled as subcommands:** `codemod <plan.json> --dry-run`, `codemod apply <plan.json> [--yes]`, `codemod undo <log.json>` (`:209`).
- **`run --locked` is listed but not ported** (`:827`, `ported: false`).
- **Ratified law:** D-ONCE-CASE1=A says one lexicon governs CLI flags, and cites "dry-run is a flag on one command and a subcommand word on its sibling" as the defect class.

### 1.7 One transactional write engine already exists

`Compiler/JetCLI/Source/CLI/SourceTransaction.jet` (540 lines):

- `JetCLISourceChange{path, before, after}` with a 64 MiB cap (`JET_CLI_TRANSACTION_MAX_BYTES`) and `FileID` identity checks.
- `jet_cli_transaction_commit_locked` (235-297):
  - re-checks drift before staging and again before rename;
  - writes a durable 0600 journal;
  - has crash-injection hooks.
- `jet_cli_transaction_recover` (149).
- `jet_cli_undo_source_changes` (485-540) refuses on checkpoint mismatch with "zero files written".
- Its scope is the project only (`.jet/codemods`).
- `Codemod.jet` (2069 lines) keeps a legacy inverse-edit undo path at `:2014-2057`. That makes two undo mechanisms inside one tool.
- `NewApp.jet` (preview at `:570, :628`), `ImportPlan.jet` and `ImportUpdate.jet` each build their own plan structs.
- The runtime has `renameat2` (`HostFiles.jet:758`, `HostHeldDirectory.jet:677`, `HostSyscalls.jet:1167`).

### 1.8 Undo in the language is in-process only

- `#Undo(inverse)` attaches to foreign bindings only:
  - `Compiler/JetFoundation/Source/Policy/MarkerNames.jet:122`;
  - parser `Foreign.jet:200-204`;
  - IR `BuildDefer.jet:1271` registers it on the nearest `#Transact` rollback;
  - sema E0746 `Checks.jet:1903`; `Compiler/Prelude/Diagnostics.jet:8756-8769`.
- The `#Transact` keyword is `Compiler/JetFoundation/Data/Syntax/EffectsSurface.jet:105-112`.
- An in-process inverse closure cannot run in a later `jet run --undo` process, so run-level undo must work from data.
- D-UNDOKW1 (no `undo` keyword) is not touched, because `--undo` is a CLI flag.

### 1.9 Re-verification of the 2026-12-05 review

|12-05 item|Status now|
|---|---|
|F1: Core bypasses providers|**Still true, and wider.** The `jetc_*` row-less writers and the public `HostFS{}` bypass are new.|
|F2: rows can't classify|**Still true.** 594 rows; see §1.3.|
|F3: `--preview` already means static rights|**Still true, and wider.** Four meanings plus the `--dry-run`/`--apply` sprawl; #7035 is now closed.|
|F4: no run-level undo|Still true.|
|F5: no non-fatal call-path capture|**Stale.**<br>- `Fault.jet:198-242` provides `jet_rt_context_trace_into` / `trace_walk` / `trace_host`.<br>- `Fault.jet:281-296` provides `trace_capture_addresses`, which does not allocate.<br>- Both surface as `context.trace` (`spec.md:5773-5786`, `Core/Debug/Debug.jet:64`, golden `Examples/Concurrency/Context/Trace.jet`).<br>- New traps:<br>&nbsp;&nbsp;- `trace_read_rbp` (`Fault.jet:247-259`) maps, protects and unmaps a stub page on **every** call.<br>&nbsp;&nbsp;- The spec says an inlined caller "has no frame of its own", so paths differ between O0 and O2.|
|Cutover item 8: stop claiming Core reaches the host via traits|**Withdrawn.** It conflicts with #7030 §A.2 items 2 and 4; see §3.2.|
|B1: run vs static|Kept, with a new recommended option C that keeps #7035 c4 literally true.|
|B2: door vs `#Context`|Kept. The `HostFS{}` bypass and the discharge attack (§4, A3) make the door the stronger choice.|

---

## 2. Strongest existing solutions

|System|What it does|What Jet takes|What Jet rejects|
|---|---|---|---|
|**Terraform** `plan -out` / `apply PLAN` (developer.hashicorp.com/terraform/cli/commands/plan, …/apply)|Saves the plan as a file. `apply PLAN` executes the saved diff without re-planning and refuses a stale plan ("Saved plan is stale") when state changed.|Apply the saved plan as **data**, refuse on drift, and name what drifted.|Providers that only *declare* a plan: a provider bug makes plan and apply disagree. Jet records the plan by performing the writes on an overlay instead.|
|**Pulumi** `preview` / `up --plan`|Runs the real program against an engine that fakes resource registration. Unknown outputs propagate. Update plans constrain `up` to the previewed changes.|Run the real program; constrain apply to the plan.|Unknowns flowing into program logic make the plan diverge. Jet performs reads for real and stops at what it cannot simulate.|
|**Kubernetes** server-side dry-run (`dryRun=All`; admission webhooks declare `sideEffects: None/NoneOnDryRun`)|A component that cannot promise no side effects is excluded from dry-run, and the request fails.|A **Stop** class: an effect that cannot be simulated ends the preview and is named.|Nothing.|
|**PowerShell** `-WhatIf` / `SupportsShouldProcess`|Each cmdlet opts in. A cmdlet or .NET call that doesn't check `ShouldProcess` performs its effect for real under `-WhatIf`.|The negative lesson, and the core of B2: **opt-in recorders leak**. Jet's `HostFS{}` and the direct `rt.` calls are exactly this leak.|Recording at the provider level.|
|**Ansible** `--check`, **Chef** why-run|Modules without check-mode support are skipped. Why-run "assumes" results and diverges.|The plan must say where it stops and why.|Silent skips and assumed results.|
|**SQLite session extension** (`sqlite3session`, `sqlite3changeset_apply`, `sqlite3changeset_invert`)|Records logical changesets, applies them with a conflict handler, and inverts them for undo.|The shape for a later logical DB step. v1 treats a DB as a file-level overlay (§3.4).|Nothing. It is a follow-up model.|
|**overlayfs / container layers**|Copy-on-write upper directory; copy-up of the whole file on first write.|Per-target copy-on-write overlay.|Whole-file copy-up for appends. Jet records append tails.|
|**Landlock** (kernel.org userspace-api/landlock)|Unprivileged path confinement. Inherited open fds and exec are not covered. The ABI is versioned.|A backstop under the door recorder.|Landlock as the only mechanism: it fails open on old kernels and does not cover fds.|
|**rr**, Jet's own `RecordReplay.jet`|Records inputs and order below the language.|One shared turn counter orders plan steps across threads.|Recording as the plan itself: it logs inputs, not world changes.|
|**Roc platforms**|An app can do I/O only through its platform host, so a swapped "dry-run platform" sees every effect.|**The closest model of Jet's door.** Jet's runtime door is its platform boundary.|Nothing.|
|**Koka, OCaml 5 handlers, Eff**|A handler intercepts only effects performed through it. Ambient/FFI I/O bypasses it.|Providers remain the program- and test-scoped seam.|Providers as the completeness boundary for preview.|
|**Zig `std.Io`** (I/O passed as an interface value), **Rust cap-std**, **Go afero `CopyOnWriteFs`**|Capability or interface values make interposition possible, but `std.posix` / `std::fs` / `os` remain ambient and bypass it.|Same negative lesson as PowerShell.|Nothing.|
|**seL4 / object capabilities**|All authority is held through capabilities, so interposing a capability is complete.|Completeness requires interposing where *ambient* authority lives. For Jet that is the door.|Nothing.|
|**git `apply --check`, rsync `--dry-run`, make `-n`**|Each tool ships its own preview.|Nothing.|One preview per tool. Jet already has five (§1.6) and must collapse them.|
|**Transactional NTFS** (deprecated by Microsoft)|OS file transactions.|Nothing.|OS transactions: abandoned and not portable. Jet journals at the application level.|

---

## 3. Unified single-mechanism architecture

### 3.1 One mechanism

There is one runner world at the runtime door, plus one change-set engine:

- **Preview** runs the program once with door writes redirected to an overlay. Each redirected write becomes a plan step.
- **Apply** commits the plan's net changes through the engine, after drift checks. The program is never re-run.
- **Undo** commits the stored preimages of an applied run through the same engine.

### 3.2 Seam: the door world. Providers stay the program-scoped seam

- **Door world (runner scope).**
  - Fold `FaultSchedule`'s armed-cell technique into a single `door_world` cell. Unarmed, it costs one load and a branch in each classified door function. That is the cost the fault schedule already pays today, so this is not a new tax (R2 proves it structurally).
  - When armed, the cell is answered from a table indexed by **row id**, not by a selector string.
  - The fault schedule, preview recording and the deterministic `World` clock become modes of this one hook.
- **Providers (program and test scope).** `#Context(FS: MemoryFS)` remains the in-language swap.
  - A write to `MemoryFS` is not a world change, so it never appears in a plan. That is correct.
  - Once #7030 item 2 routes `core.files` through `FS`, `HostFS` is the default provider, and it still calls the door.
  - Preview is therefore complete **whether or not** #7030 item 2 lands. It also does not depend on fixing the `HostFS{}` constructibility leak.
- **Reconciling with #7030 §A.2 item 4.** Item 4 retires *string-keyed* door hooks and the *TLS* worlds. That is compatible with this design, provided item 4 keeps **one row-indexed door hook** instead of deleting it and adding a new one (cross-card row R15).
  - Program-visible fault injection (`#Test(faults:)`) moves to failing providers, as D-CORE-PROVIDER1 says.
  - Runner-level modes (preview, replay, the deterministic clock) stay at the door.
  - This replaces the 12-05 review's item 8.
- **Wording.** The card says "recording providers". The door world records under the same leaf names (`FS.Add`, `FS.Replace`) that the providers declare, but it is not a value of the `FS` trait. That is an owner wording gate: **B2**.

### 3.3 Door classification (truth source)

Add a `world` column to `RuntimeInterfaceRow` with three values:

- **Pass.** Performed for real.
  - Reads of regular files and directories. Opening anything else (a FIFO, a character or block device, a socket) can itself have an effect, so the door checks the type before it reads (`lstat`, then `fstat` on the descriptor opened `O_NONBLOCK`/no-follow) and makes such an open a **Stop** step.
  - Clock, entropy and env reads.
  - Process-local state (`set_current_dir`, env set, rlimits on self).
  - stdout, stderr, the terminal and `Log`.
  - The runtime's own scratch, including the `JET_RECORD` file. During a preview this scratch is not where a normal run puts it: it is relocated into the store's `scratch/` folder (§3.4), the only place outside the overlay the child may write.
- **Overlay.** Recorded as a plan step.
  - Every file write, create, remove, rename, link, mkdir, chmod and truncate.
  - DB VFS writes, truncates and unlinks.
  - The `jetc_*` writers.
- **Stop.** The preview halts before performing the call, and the step is named.
  - Process spawn.
  - Socket connect/send. Until the door rows carry Net leaves, every Net row is Stop.
  - `kill`, `setuid`/`setgid`, `clock_set`, `mkfifo`/`mknod`.
  - `fd_write` and `shared_write` to anything other than stdio or runtime-owned memory.
  - Writable mmap.
  - Every FFI call whose binding row is not pure.

The generator in `Compiler/JetDriver/Source/Driver/RuntimeInterface.jet` emits the class table. A guard fails on five conditions:

- a row with a write-capable effect and no explicit class;
- a door function with no row (the `jetc_*` gap);
- a bare root (`Env`, `DB`, `FS`) whose class is `Pass` unless that is justified on the row;
- a disagreement between the class and the effect leaf (an `FS.Add` row classed `Pass`);
- a Pass row whose implementation can write. The guard walks the call graph from each Pass door function and fails if it reaches a `host_sys_*` write-class call (write, pwrite, rename, unlink, mkdir, ftruncate, and so on) whose descriptor is not stdio, a runtime-owned descriptor, or a path under the store's `scratch/` folder. The row's effect label alone is not trusted.

### 3.4 Overlay store

- **Location.** `.jet/plans/<PLAN>/` in the project the script belongs to, created by the CLI at mode 0700. Blobs are 0600.
  - **No project.** A script run outside any project has no `.jet/` to hold the store. In v1, `--preview` refuses such a run with a registered diagnostic that names the cause and the fix (run it from inside a project). Picking a per-user fallback location is left to a later card; it is not invented here (R13).
- **Write scope of the preview child: exactly three places, all inside the store.** Landlock grants writes there and nowhere else:
  1. the store itself (`.jet/plans/<PLAN>/`), where the runtime writes overlay blobs and the incremental plan log (R12);
  2. a temp folder the CLI makes inside the store (`.jet/plans/<PLAN>/tmp/`, 0700) before confinement and passes as `JET_RUN_TEMP_DIR`. Today `jet_cli_run_temp_dir` makes no temp folder for a run whose writes are confined (`Host.jet:3458`, "A run whose writes are confined writes no temp folder"), so preview must make this one itself rather than rely on that function;
  3. the runtime's scratch (`.jet/plans/<PLAN>/scratch/`). When a preview is also recorded, the CLI points `JET_RECORD` at a file here instead of at the folder `jet_cli_run_recorded` makes today (`Host.jet:3422`). Any other runtime scratch write (for example a perf map) either moves here too or is classed Overlay; none is Pass at a path outside the store.
  - The CLI closes every non-stdio inherited fd before launch.
- **Targets.** Each is identified by its resolved absolute path; the resolution reuses the `HostHeldDirectory` held-fd walk.
  - Writes through a symlink record the resolved target.
  - Creating a symlink is an Overlay step that records the link text.
  - **Apply never re-resolves a path string.** Between preview and apply, a parent directory of a target could be replaced by a symlink that points elsewhere. So apply opens each target by walking from a held directory fd, one component at a time, with no-follow on every component (the same `HostHeldDirectory` walk), and writes relative to the held parent fd. The preview also records a fingerprint (device and inode) for every parent directory of every target as a **read premise** (§3.5). A parent whose identity changed is drift, so apply refuses and names it.
- **Reads redirect** for overlaid targets. Directory listings (`entries_*`, `walk_*`) merge overlay entries and removals.
- **Appends** record the tail only, so appending to a 10 GB log copies nothing. Any other write copies the target up once.
- **Cap.** A byte cap on the store, defaulting to the engine's 64 MiB, which a flag can raise. Exceeding it makes the step **Stop** with reason "plan store full".
- **DB in v1.** A VFS write copies the database file up under the engine's shared lock. The step is recorded as `FS.Replace` on the DB file, with a call path whose frame names `core.db`. Apply writes pages through the engine under its **exclusive** lock. It never rename-replaces a live database file. Logical changesets (the SQLite-session model) are a follow-up row, not v1.
- **Excluded targets.** Changes under the store's `tmp/` and `scratch/` folders are not world targets. They are dropped from the plan's net changes and listed as `scratch`. Nothing else is excluded.

### 3.5 Plan = steps (explanation) + net changes (what apply performs)

- Steps are the ordered door calls, numbered by the RecordReplay turn counter, which becomes a shared counter that does not require full input logging. Each step carries:
  - its effect leaf;
  - its target;
  - its call path.
- Net changes are computed by the CLI, per target, from the base fingerprint and the final overlay state.
  - A target created and then removed shows as steps with "no net change".
  - A rename whose content is untouched stays a rename; anything else becomes remove plus write.
  - Apply orders changes by path: directories are created parent-first and removed child-first.
- **Read premises.** Every file the preview read whose content fed the run gets a fingerprint. Apply refuses if a premise drifted, naming the file. This covers the proposal example `cleanup.jet`, which decides from `f.modified`.
- **Fingerprint.**
  - Identity is device, inode, size and mtime in nanoseconds.
  - SHA-256 is streamed while the preview reads or copies up anything at or below the cap.
  - For a remove of a larger file, identity alone; the step says so.
- **Program identity.** The plan records the program's build identity, argv and cwd for display and audit. Apply does not need them, because it never runs the program.
- **Reach section (for B1 option C).** The plan embeds the static Adds/Replaces listing and the ToolAnnotations. These come from the same `InspectRights.jet` producer, so #7035 c4 stays literally true and `inspect rights` keeps the static view.

Proposed Core type. The module and names are owner gate B5. The names follow the ratified `ProcessPlan`/`ProcessReceipt` family.

```jet
/// What `jet run --preview` saw: the steps the run took, the net change
/// to each target that `--apply` performs, and the reads it depended on.
RunPlan: struct {
    schema: Int,
    program: RunProgram,
    complete: Bool,
    steps: [RunStep],
    changes: [RunChange],
    premises: [RunPremise],
    stop: RunStop?,
    reach: RunReach,
}

/// One door call the preview recorded instead of performing.
RunStep: struct {
    turn: Int,
    effect: String,
    target: String,
    kind: RunChangeKind,
    call_path: [RunFrame],
}

RunChangeKind: enum {
    Create,
    Write,
    Append,
    Remove,
    Rename,
    CreateDir,
    RemoveDir,
    Link,
    SetMode,
}

/// The net change to one target: what it was, what it becomes, and
/// whether a later undo can put it back.
RunChange: struct {
    target: String,
    kind: RunChangeKind,
    before: Fingerprint,
    after: Fingerprint,
    blob: String?,
    reversible: Bool,
    steps: [Int],
}

Fingerprint: struct {
    exists: Bool,
    device: Int,
    inode: Int,
    size: Int,
    modified_ns: Int,
    sha256: String?,
}

RunPremise: struct {
    target: String,
    seen: Fingerprint,
}

/// The step a preview could not simulate; the run ended before it.
RunStop: struct {
    effect: String,
    target: String,
    reason: String,
    call_path: [RunFrame],
}

RunFrame: struct {
    function: String,
    file: String,
    line: Int,
    column: Int,
}

/// An applied run: what `--undo` reads.
RunReceipt: struct {
    run: String,
    plan: String,
    applied: [RunChange],
    preimages: [String?],
}
```

The plan file is the JSON codec of `RunPlan` and carries its own digest. Apply refuses on a schema or digest mismatch. Blob paths stay inside the plan directory, and apply checks each blob against `after.sha256`. These checks catch corruption, not tampering; tamper resistance comes from the 0700 store and R18 (A22).

### 3.6 One change-set engine

- Generalize `SourceTransaction.jet` from project files to absolute targets. Keep:
  - `FileID` identity;
  - the double drift check;
  - the 0600 durable journal;
  - recovery.
- Add a post-rename check: `renameat2(RENAME_EXCHANGE)` installs the new file, then verifies the displaced file still matches `before`, and swaps back on mismatch. This narrows the check-then-rename race but does not close it for writers holding an open fd. Document that residual window.
- Collect all drift before writing anything: a drift refusal names **every** differing target, and nothing is written.
- **Apply** journals preimages into `.jet/runs/<RUN>/`, bounded by a run-store cap. A change whose preimage exceeds the cap is marked `reversible: false` *in the plan at preview time*, so the user sees it before applying.
- **Undo** walks the receipt in reverse.
  - A target whose current fingerprint is not `after` is named "changed since the run" and skipped.
  - The reversible remainder commits as one transaction.
  - Every skipped or non-reversible change is named, and the exit code is 1 if any was skipped.
  - Stop steps were never applied, so they never appear here.
  - Net and Exec effects are named "not reversible" only if a future guarded mode (B3 option C) ever performs them.
- The applied-run record is a typed section on the one receipt (D-ECO-RECEIPT2=A, D-FOUND-RECEIPT1=A), not a new store family. It is coordinated with #6629.
- Codemod's `files[]` log and `codemod undo` migrate onto `RunChange`/`RunReceipt` and the same reverser. The legacy inverse-edit path (`Codemod.jet:2014-2057`) is deleted.

### 3.7 Call path

- Each Overlay or Stop step stores raw return addresses from `trace_capture_addresses` (`Fault.jet:281-296`), which does not allocate.
- The CLI symbolizes them once when it writes the plan, through the same resolver `context.trace` uses.
- Cache the `trace_read_rbp` stub page once per process instead of `mmap`/`mprotect`/`munmap` on every call (R7).
- Door call sites carry inline-frame descriptors, extending `ir_opt_inline_stop_frames` (`Compiler/JetIR/Source/OptInline.jet:1246-1250`). An O2 plan then names the same `function file:line` frames as an O0 plan.
- The acceptance golden compares call paths byte-for-byte across `-O0`, `-O1` and `-O2`.

### 3.8 Invariants and tiers

|Invariant|How the design holds it|
|---|---|
|I1|Preview never writes outside the store. Landlock is the backstop. Unconfined preview (old kernel, or `x64_confine` returned a reason) is **refused** if the program contains any `#Unsafe` or FFI outside vetted Core, and is otherwise allowed because the door is complete for safe code. Plan and receipt blobs are 0600 and hold digests in the printed plan, never contents.|
|I2/I3|No backend involvement. Classification is a registry column. Sema is untouched.|
|I4|Every refusal gets a registered code, what/why/fix text and a UI snapshot (R13).|
|I5|One golden example drives preview → apply → undo (R19).|
|I6|No external dependency.|
|I7|No new syntax. The flags and the Core type are owner gates (B4, B5), not syntax.|
|I8|One runner world (folds the fault schedule and the deterministic clock), one engine (folds codemod and source transactions), one plan type (folds codemod plans and the static run preview), one lexicon (B4).|
|I9|O0, O1 and O2 share the one runtime door. Call paths are identical by R7.<br>Web: `jet run` refuses web targets (E-WEB-RUN, `Front.jet:2330-2331`), so run modes are not applicable there.<br>Comptime: reaches no outside-world effect (`spec.md:880-887`), so a preview would be empty; not applicable.<br>The `RunPlan` codec is plain Core and is proven on every tier, comptime and web included (R19).|

---

## 4. Adversarial attack matrix

|#|Attack|Evidence|Outcome|
|---|---|---|---|
|A1|Safe code writes past a recording provider with `HostFS{}.write_text`.|`Providers.jet:156-203` (public, zero fields)|**Defeated** by recording at the door. Making `HostFS` unconstructible is a cross-card row (R15).|
|A2|`core.files`, the DB engine or Sealed bypass the traits entirely.|§1.1|**Defeated** at the door. The `jetc_*` rows are added by R1/R5.|
|A3|`#Context(FS: MemoryFS) { core.files.write(...) }` may *discharge* `FS` in sema while a real write happens, because `core.files` never reaches the trait.|`ContextBlocks.jet:328-333`, `Library.jet:1097-1101` ("charged … only where the token is still reached")|Not proven either way. It does not affect preview, since the door records the write. It is a possible soundness bug for #7030. Cross-card row R15: a case test that asserts the write is either still charged or provably routed.|
|A4|A program detects preview (handoff environment variable, Landlock status, timing) and behaves well, then misbehaves at apply.|—|**Defeated**: apply never re-runs the program. It performs the recorded bytes.|
|A5|The world changes between preview and apply.|Terraform stale plan|Drift of any change target or read premise is refused, naming every differing target. Nothing is written (R8, R13).|
|A6|A race between the drift check and the rename.|POSIX has no compare-and-swap rename|Narrowed by `RENAME_EXCHANGE` verify-and-swap-back. The residual window (writers holding an open fd) is documented and not claimed closed.|
|A7|Net send, payment, spawn.|C6(a)|**Stop.** The plan is incomplete and names the step and its call path. Apply refuses incomplete plans (B3).|
|A8|A GET is classed Stop, so most fetch-then-write scripts cannot be previewed.|Net rows have no leaves (§1.3)|An accepted v1 limit. Splitting the Net door rows into Read/Add/Replace is R17. Until then every write counts as destructive, per the card body.|
|A9|FFI writes files itself.|C6(f)|Impure FFI is **Stop**. Under Landlock a pure-declared binding that writes gets EACCES, which fails safe. The binding's row is already its trusted claim.|
|A10|Inherited fd: `fd_write` to fd 5 escapes Landlock.|`Loader.jet:1873-1875`|The CLI closes non-stdio fds before a preview launch. `fd_write` to non-stdio is Stop.|
|A11|An old kernel without Landlock silently runs unconfined.|`x64_confine` "nothing is confined"|Refuse when `#Unsafe` or FFI is present (§3.8). Otherwise the door alone is complete. The plan records `confined: false`.|
|A12|Preview mutates the toolchain: the build writes `.jet/lock` and caches.|`spec.md:893-898`; `run --locked` unported (`CLICommands.jet:827`)|The preview build must not write `.jet/lock`. If the lock would change, preview refuses and names `jet build` (R11). This needs `run --locked` semantics, which is R11's own work.|
|A13|The runtime's own writes (the record file, the perf map) get recorded as plan steps, or are blocked by the write confinement.|`RecordReplay.jet` writes its log; `jet_cli_run_recorded` puts it in a CLI-made folder outside any store (`Host.jet:3422`)|During a preview the runtime's scratch, the `JET_RECORD` file included, is relocated into the store's `scratch/` folder, which is inside the Landlock write scope (§3.4). Those rows are Pass only for that folder, and the R1 guard checks that their implementations write nowhere else. A runtime write that cannot be relocated is classed Overlay.|
|A14|Temp files make every plan unappliable, because the run temp folder is gone at apply; or the program has no temp folder at all, because `jet_cli_run_temp_dir` makes none for a write-confined run (`Host.jet:3458`).|`Host.jet:3452-3461`|The preview CLI makes `.jet/plans/<PLAN>/tmp/` itself before confinement and passes it as `JET_RUN_TEMP_DIR`. Changes under it are excluded from net changes and listed as `scratch`.|
|A15|Appending one line copies a 10 GB file.|overlayfs copy-up|Append steps record tails only. Other copy-ups count against the store cap, and exceeding it is a Stop.|
|A16|Two threads write the same file, so step order is ambiguous.|—|The overlay serializes per target, and steps take the shared turn counter. Apply uses the net change, which is independent of order across targets.|
|A17|Writable mmap changes the file with no door call.|—|Stop at the mapping call.|
|A18|Applying a DB plan rename-replaces a live SQLite-style file and corrupts concurrent readers.|`Core/DB/Engine/OS.jet` shm/lock|Page write-through under the engine's exclusive lock. Never rename-replace. A drift check on the DB file runs first.|
|A19|Undo after the target was edited by hand clobbers the edit.|—|The target must still equal `after`, otherwise it is named "changed since the run" and skipped.|
|A20|The undo journal grows without bound.|C6(c)|A run-store cap. Over-cap changes are marked `reversible: false` *at preview*. A run is evicted by an explicit removal command, never silently.|
|A21|Plans and receipts leak secrets (written content).|C6(e)|The printed plan holds digests and sizes only. Blobs are 0600 inside `.jet/plans`. Exporting a plan is explicit.|
|A22|A tampered plan (an agent edits the blob or the target list).|—|The plan's digest and the blob checks against `after.sha256` detect accidental corruption only. They do **not** resist tampering: anyone who can edit the plan can recompute an unkeyed digest, so this review makes no tamper claim for it. A keyed MAC would not help either, because its key would live under the same user's `.jet/` that the editing agent can already read. Tamper resistance rests on two things: the store is 0700 and owned by the invoker, so only that user's processes can edit it; and apply runs under the invoker's grants and refuses any change outside them before writing (R18, with `--allow`/`--deny` applying to `--apply`). A tampered plan can therefore do no more than the invoker could do directly.|
|A23|Agents relied on the static `"executed": false` JSON.|`InspectRights.jet:612-747`|Under B1 option C the program now runs. Greenfield cutover: migrate the case and tests, document that the static view lives in `jet inspect rights`, and delete the `run.preview` static shape.|
|A24|#7035 c4 is closed and verified, so redefining `--preview` breaks it.|#7035 done|Option C keeps the static Adds/Replaces listing and ToolAnnotations in the plan's `reach` section, so c4 stays literally true. Do not reword or reopen #7035.|
|A25|Four meanings of `--preview` plus `--dry-run`/`--apply`/`codemod apply\|undo` violate D-ONCE-CASE1 and I8.|§1.6|B4. The cutover lands in this batch (greenfield).|
|A26|The O2 call path differs from O0 because frames are inlined.|`spec.md` trace note; `OptInline.jet:1246-1250`|R7 inline descriptors plus the byte-identical golden across tiers.|
|A27|Per-step trace cost: an `mmap`/`munmap` syscall pair on every call.|`Fault.jet:247-259`|Cache the stub page (R7). The step cost is then one stack walk.|
|A28|The fault schedule and the door world both claim the same cell: two hooks, two copies.|`FaultSchedule.jet:9-14`|One `door_world` cell with modes (R2). FaultSchedule's string API is deleted.|
|A29|`#Undo(inverse)` and `#Transact` rollback already mean undo, so this is a second mechanism.|§1.8|Different scope: in-process rollback of a failed block, versus post-hoc reversal of a committed run from data. The two cannot share an implementation, because closures don't survive processes. Not an I8 duplicate. D-UNDOKW1 is untouched.|
|A30|Pillar 5 ("no names only Core may call"): the door world is a private hook.|`philosophy.md:23`|The door is the runtime platform boundary that I1 already permits ("vetted runtime internals"). The user surface is the public CLI and the public `RunPlan` type, which any package can read and produce. Package effects implemented over Core are recorded at the door. Packages with FFI stop.|
|A31|Preview of a program that never exits (a server).|—|The existing run deadline and SIGINT apply. The plan written so far is kept and marked incomplete with stop reason "interrupted". The runtime writes the plan log incrementally, not only at exit.|
|A32|`jet dev --preview` (UI previews) and `jet run --preview` mean different things.|`Front.jet:3673-3677`|B4.|
|A33|A Pass read has a side effect: opening a FIFO blocks or signals a writer, a character device read consumes input or moves a tape, a socket read drains a peer.|§3.3 Pass covers "reads"|Pass covers regular files and directories only. The door checks the type first (`lstat`, then `fstat` on the `O_NONBLOCK`, no-follow descriptor) and makes any other open a **Stop** step that names the path and its type. Alternatively the R1 guard must prove that a given read row cannot reach a special file. Case: a preview whose program opens a FIFO stops at that step and the FIFO's writer sees no reader.|
|A34|A row labeled Pass writes anyway, because its implementation calls a write syscall (a "read" helper that updates an access time file, a cache, or a lock).|Classes are labels on rows (§3.3)|The R1 guard's fifth condition: a call-graph walk from each Pass door function fails on any reachable `host_sys_*` write whose descriptor is not stdio, runtime-owned, or under the store's `scratch/` folder. The label is never trusted on its own.|
|A35|Between preview and apply, a parent directory of a target is swapped for a symlink, so apply writes outside the previewed tree (a symlink-race redirect).|Apply resolves targets at a later time than preview (§3.5)|Apply walks from a held directory fd with no-follow on every component and writes relative to the held parent (§3.4). Every parent directory's identity (device and inode) is a read premise recorded at preview, so a swapped parent is drift and apply refuses, naming it (R8, R13). Case: swap a parent for a symlink after preview; apply writes nothing and names the parent.|
|A36|A script run outside any project has no `.jet/` folder, so there is nowhere to put the plan store.|`.jet/plans/<PLAN>/` is project-relative (§3.4)|v1 refuses `--preview` there with a registered diagnostic (R13) that says why and how to fix it (run from inside a project). A per-user fallback location is a later card, not part of v1. Case and UI snapshot.|

---

## 5. Verdict and binding cutover

**CONDITIONAL PASS.** Build order:

1. B2 and B3 settle, which unblocks R1–R10.
2. B1 and B4 settle, which unblocks the CLI rows.
3. B5 and B6 settle before the `RunPlan` type is published.

### 5.1 Owner ballots

|Ballot|Question|Options|Recommendation|
|---|---|---|---|
|**B1**|What does `jet run --preview` mean?|**A.** Static rights listing (today).<br>**B.** Run the program; drop the static listing.<br>**C.** Run the program; the plan carries a `reach` section with the static listing and ToolAnnotations.|**C.** It is the only option that delivers c2 and keeps #7035 c4 true. The static-only view stays at `jet inspect rights`.|
|**B2**|Where does recording live, and may the card's "recording providers" be satisfied by a door-level recorder?|**A.** Door world (runner scope); providers stay the program scope.<br>**B.** Providers only (needs #7030 item 2, `HostFS` closure, and `DB`/Sealed/FFI routing; still bypassable through FFI).<br>**C.** Both, as two recorders.|**A.** C is two mechanisms (an I8 violation).|
|**B3**|Apply and incomplete plans.|**A.** Refuse an incomplete plan.<br>**B.** Apply only the prefix up to the Stop.<br>**C.** The first review's adopted fix (b): re-run for real under a guard that refuses any write not matching the next plan step, then stop and confirm at the Stop step. This needs an interactive confirm surface and E1803-style behavior without a terminal.|**A** for v1. B performs a state the program never reached. C re-opens A4 for everything after the confirmation. C can be a later ballot once Net leaves exist.|
|**B4**|One preview/apply/undo lexicon (D-ONCE-CASE1, I8).|**A.** `--preview`/`--apply`/`--undo` on every verb: `--dry-run` is retired from `fix/fmt/package/import/inspect codemod/generate/self update`, and `codemod apply\|undo` become flags. UI previews move to a different `dev` word chosen on this ballot.<br>**B.** Keep `--dry-run` as the static/tool word and `--preview` for run (two words, one meaning).<br>**C.** Defer.|**A.** `fmt --check`, which exits non-zero on a needed change, is a different meaning and stays.|
|**B5**|The public Core surface.|Module (`core.run` or under `core.process`), type names (`RunPlan`, `RunStep`, `RunChange`, `RunReceipt`, `Fingerprint`), and the JSON schema as a stable contract.|`core.run` with the §3.5 names, keeping the `ProcessPlan`/`ProcessReceipt` family (D-AGENT-EXEC2=A).|
|**B6**|Which runs `--undo` can reverse.|**A.** Only `--apply` runs.<br>**B.** Every `jet run` journals preimages (a cost on every write).<br>**C.** An opt-in flag on a plain run.|**A.** B taxes every run against the performance gate. C adds a flag without demand.|

### 5.2 Criterion rows (attach to #7007 unless marked cross-card)

|Row|Criterion (proof)|
|---|---|
|R1|Every `RuntimeInterfaceRow` carries a world class (Pass/Overlay/Stop). The `jetc_*` writers get rows. A new guard fails on an unclassified or row-less door function, an unjustified Pass on a bare root, a class that contradicts its leaf, or a Pass function whose call graph reaches a `host_sys_*` write outside stdio, runtime-owned descriptors and the store's `scratch/` folder (A34). Read rows are Pass only for regular files and directories; opening a FIFO, device or socket is a Stop step (A33). (Guard test plus the full 594-row sweep; a case for the FIFO Stop.)|
|R2|One `door_world` cell replaces `fault_check_code`. The unarmed cost is one load and branch per classified door function, proven by a deterministic IR/asm check on two different programs. The FaultSchedule selector-string API is deleted and its callers migrated.|
|R3|Overlay store: redirected reads and merged listings, append tails, symlink resolution, the cap leading to a Stop, and exclusion of the store's `tmp/` and `scratch/` folders from net changes. (A case for each.)|
|R4|DB v1: file-level overlay under the shared lock; apply by page write-through under the exclusive lock. A case runs concurrent-reader apply.|
|R5|Sealed `jetc_*` writes record as Overlay steps. (Case.)|
|R6|The `RunPlan`/`RunReceipt` Core types and codec, with schema version and digest. Reference doc in `Docs/Spec/Reference/core-library.md`.|
|R7|Call paths:<br>- `trace_capture_addresses` per step;<br>- the stub page cached once per process;<br>- inline-frame descriptors at door call sites.<br>Golden call paths are byte-identical at `-O0/-O1/-O2`.|
|R8|One change-set engine (generalized `SourceTransaction.jet`):<br>- absolute targets, each opened by a no-follow walk from a held directory fd and written relative to the held parent;<br>- every target's parent directories recorded at preview as read premises (device and inode), so a parent swapped for a symlink is drift (A35);<br>- collect-all drift refusal that writes nothing;<br>- `RENAME_EXCHANGE` verify-and-swap-back;<br>- the crash-recovery hooks kept.<br>Codemod migrates onto it, and `Codemod.jet:2014-2057` is deleted. (A case for the parent-symlink swap.)|
|R9|Run store `.jet/runs/<RUN>/`: bounded, with explicit eviction. `reversible` is computed at preview. The receipt is a typed section on the one receipt (cross-card: #6629).|
|R10|Confinement. The Landlock write scope is exactly the three store places of §3.4, with one case for each:<br>- the store itself (overlay blobs and the plan log): a case asserts that a program's write to a file outside the store becomes a plan step and leaves the file untouched, and that a raw write past the door (through `#Unsafe`) fails with EACCES;<br>- the CLI-made `tmp/` folder passed as `JET_RUN_TEMP_DIR`: a case asserts a program's temp file works during preview and is listed as `scratch`;<br>- the runtime's `scratch/` folder, with `JET_RECORD` pointed into it when a preview is also recorded: a case runs a recorded preview and asserts the log lands there.<br>Also: non-stdio fds closed; unconfined preview refused when `#Unsafe` or FFI is present; `confined` recorded in the plan.|
|R11|Preview never writes `.jet/lock` and refuses, naming `jet build`, when the lock would change. This includes porting the `run --locked` semantics it depends on.|
|R12|The runtime writes the plan log incrementally. An interrupted or crashed preview leaves an incomplete plan whose stop reason is "interrupted".|
|R13|Diagnostics, each with a registered code, what/why/fix text and a UI snapshot (`Compiler/Prelude/Diagnostics.jet`):<br>- plan drift (names every target, parent directories included);<br>- incomplete plan refused;<br>- plan schema or digest mismatch (corruption; not a tamper defense, see A22);<br>- unconfined preview refused;<br>- plan store full;<br>- preview outside a project, with no `.jet/` for the store (A36);<br>- undo partial (names what was skipped and why);<br>- unknown PLAN/RUN.|
|R14|`Tests/Cases/Effects/run_preview_lists_adds_and_replaces.case` and `Compiler/JetCLI/Tests/RunPreviewAndToolAnnotations.jet` are migrated to the B1 outcome. The #7035 c4 listing is asserted in the `reach` section.|
|R15|**Cross-card #7030.**<br>- §A.2 item 4 keeps one row-indexed door hook (R2) instead of deleting it.<br>- A case for A3 discharge soundness.<br>- `HostFS` and the other host providers become unconstructible outside Core (or are proven harmless). The `HostFS{}` doc examples are updated.|
|R16|Spec and docs:<br>- rewrite `Docs/Spec/spec.md:3875-3884`;<br>- add a run-modes section beside the effect-provider-traits section (`:5854-5918`);<br>- update `Docs/Spec/Reference/core-library.md:777`, `interactive-tools.md:246, 302` and `Packaging/toolchain-channel.md:114-133` (B4);<br>- fix the comment at `Examples/Basics/EffectAccess.jet:42`.|
|R17|Split the Net door rows into Read/Add/Replace. Afterwards a Net.Read row may be Pass (a follow-up gated on this row, not on v1).|
|R18|Apply runs under the invoker's grants (`--allow`/`--deny`/package holds) and refuses a change outside them before writing anything.|
|R19|Golden example `Examples/ErrorsAndEffects/RunModes/` (name per `Tests/Guards/example_names.jet`). A `.case` runs preview, apply, undo and a drift refusal at `-O0`, `-O1` and `-O2`. Its header states that web (E-WEB-RUN) and comptime (no outside-world effects) are not applicable. A second step proves the `RunPlan` codec on the comptime and web tiers.|
|R20|`CLICommands.jet` has command-model rows `run --preview/--apply/--undo` with `ported: true`, and the help text for `--apply`/`--preview` (`:1076-1077`) covers `run`. Editor grammars and completion data are regenerated. The token grammar shows no diff, because no syntax is added; that no-diff result is asserted.|
|R21|An end-to-end case for the A4 program: one that branches on its handoff environment variable. Apply output equals the previewed bytes.|
|R22|A case for a Stop step naming effect, target and call path for spawn, socket and impure FFI, with apply refused (B3=A).|

### 5.3 Files

|Action|Path / symbol|
|---|---|
|Add|`Core/Run/Run.jet` (`RunPlan` family and codec; module per B5)|
|Add|`Compiler/JetRuntime/Source/DoorWorld.jet` (the cell, the modes and the class-table dispatch), `Compiler/JetRuntime/Source/RunOverlay.jet` (the store)|
|Add|`Compiler/JetCLI/Source/CLI/RunModes.jet` (preview launch modeled on `jet_cli_run_recorded`, plan build and render, apply, undo)|
|Add|`Tests/Guards/door_world_classes.jet`; `Tests/Cases/RunModes/*.case` (R3–R5, R10–R12, R18, R21, R22); UI snapshots for R13; `Examples/ErrorsAndEffects/RunModes/*`|
|Modify|`Compiler/JetFoundation/Source/Registry/RuntimeInterface.jet` (class column, `jetc_*` rows), `Compiler/JetDriver/Source/Driver/RuntimeInterface.jet` (emit the class table)|
|Modify|Door families: `Public/Files.jet`, `FilesStreams.jet`, `CompilerFS.jet`, `NetRoutes.jet`, `ProgressState.jet`, `RouteTerm.jet`, plus the DB/sys/process door bodies (consult `door_world`)|
|Modify|`RecordReplay.jet` (shared turn counter; runtime scratch is Pass only inside the store's `scratch/` folder during a preview), `Fault.jet` (cached stub page), `OptInline.jet` and the IR door call sites (inline descriptors)|
|Modify|`Front.jet:812, 2195, 2336-2350, 3673-3677`; `InspectRights.jet:612-747` (becomes the `reach` producer); `Host.jet` `jet_cli_launch_plan` (preview handoff, write scope, fd closing)|
|Modify|`CLICommands.jet:209, 247, 303, 449, 776, 848, 1076-1077, 1141` and the command-model rows (R20, B4)|
|Modify|`SourceTransaction.jet` (generalized, then renamed to the engine's name), `Codemod.jet`, `ImportPlan.jet`, `ImportUpdate.jet`, `NewApp.jet` (B4 lexicon; plans onto `RunChange`)|
|Modify|`Core/Effects/Providers.jet` (the `HostFS` examples; constructibility per R15), the docs in R16, and the tests in R14|
|Delete|The `FaultSchedule.jet` selector-string API (`jet_fault_should_fail(String)`); the static `run.preview` JSON shape; `Codemod.jet:2014-2057` legacy inverse edits; the retired `--dry-run` and `codemod apply\|undo` spellings (per B4)|
|Keep|`Docs/Audits/2026-12-05-run-modes-review.md`: superseded by this file. Deleting it is the owner's call.|

### 5.4 Bootstrap staging

1. **Registry and guard.** Add the class column and the `jetc_*` rows, regenerate the runtime interface, and land the guard. No behavior changes.
2. **Runtime.** Add the `door_world` cell (unarmed), fold in the fault schedule, and migrate its callers in the same change. Rebuild with `jet build --profile dev Compiler -- --rebuild-core`. No new syntax is involved, so no seed bump is expected; verify that on the stage build rather than assuming it.
3. **Core and CLI.** Add the `RunPlan` types, the overlay, the engine generalization, and `RunModes.jet` with the preview, apply and undo flags.
4. **Cutovers.** After B4: the lexicon, the codemod migration, and the doc and test migrations. Do all of it in one batch with a collect-all sweep (`jet check --keep-going`, `jet test Tests/Guards`).
5. **Close gate for #7007.** The R19 golden on each named tier, the R13 snapshots, the guard, and a repo-wide check on the batch compiler with zero new failures.
