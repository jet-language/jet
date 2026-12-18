# Raw boundary review — 2026-12-16

The unit reviewed is a region, not a file or a line containing the word `Raw`. I compared the post-2026-11-15 cohort with the reason strings in `Tests/Guards/unsafe_regions_reviewed.jet`, the changes in `2833eeefb5` and `566d71f803`, and the live callers. The guard also lists older companions and zero-count deletions. Its literal `Unsafe("` search is not evidence for a `Raw` cutover. The following dispositions include those companions, not a claim that each was a new addition.

## Runtime and library boundaries

- **UIBackends** — No global publication is necessary for the two callback registries. Their vector headers fit in the host mapping under the host lock. The attached bit, scene and fresh bit use its other three reserved words; only the page thread replaces or borrows the scene. Atomic publication alone would not protect a scene borrowed across replacement. The two historical web text-buffer regions were already gone: the host supplies bytes and length at callback time. The leak witness follows the scene and both vector buffers explicitly because the host mapping is outside the image.
- **Secret** — The length/data and capacity/data redaction sites now use the same live list-header access as `jet_rt_secret_borrow`; the scrub uses it too. The registry supplies live headers, not arbitrary input addresses. Close unregisters before clearing, and during flight redaction the other threads wait in capture. A raw region per reader did not enforce either lifetime condition.
- **World** — The entry's directory and the store-list head are not frozen startup state. The device mutex covers replacement and lookups in a zeroed page; the displaced directory is released after unlocking. The witness visits both roots. **Channel** — The monotone escape flag belongs to the scheduler root; atomic load/store replaces the idempotent global write. **NetUnix** — The inherited-descriptor root is published by a marked initializer; no local region.
- **Linux / Sync** — Retain the typed futex crossing in `Compiler/JetBackend/Source/OS/Linux.jet`: the kernel can sleep on a live aligned four-byte word. Sync calls that wrapper and has no second futex contract. **Host** — Retain the CPUID assembly leaf: the register results are the processor identification being queried, not a calculation on Jet values.
- **Scheduler** — The stop-point fast path in `ir_x64_stop_point` and `web_stop_point` reads the externally addressed `jet_rt_checks_armed` word. Moving it to a private heap cell would disconnect those readers. `scheduler_checks_arm` sets held before armed; `scheduler_checks_arm_turns` sets only armed; `scheduler_checks_settle` is the sole clearer and orders its recheck of held with the locked add. These are concurrent publications, not initialization. The ordering requirement is stronger than saying that two writers store the same value. This is an ABI constraint, not a proof of race freedom from the annotations.
- **Core/Tasks/Tasks.jet** — `queued_task` transfers a submitted, not-yet-taken runtime handle back exactly once. The handle's provenance and lack of another carrier cannot be inferred from its integer representation. A safe constructor from arbitrary integers would invalidate that contract.
- **DebugEvalNative** — `fx_line`, `row_compose` and `unsafe_callee` were raw-write effect probes, not shipping dependencies. The retired proposal no longer contains the probes; no allowance for them.

## Fourteen fixture rows

1. `runtime_r0801`: an external address missing the live-allocation guarantee is the fault under test.
2. `runtime_r0801_misaligned_without_storage`: the odd address deliberately has no storage; a safe allocation changes the diagnostic.
3. `runtime_r0802`: the use after arena reset exercises quarantine.
4. `runtime_r0803`: the interior read starts one byte into a live integer, not at an aligned value.
5. `secret_read_requires_unsafe`: the former length-only escape region is gone. No key bytes need to escape.
6. `sink_needs_dsl_type`: the fixed literal is the accepted audited control for the rejected sink input.
7–10. `inline_always_foreign`: the register-only increment, matching scalar C definition, exit-status crossing and call of the audited contracts exercise foreign inlining. A Jet arithmetic substitute would miss the foreign boundary.
11–12. `NativeO0SharedTasksSelect.fixture/ffi.jet`: the scalar inline C definition and its call are the cross-tier foreign witness; neither is a general safe C API.
13–14. `Core/Tasks/queued_handle.jet` and `queued_task.jet` in the conformance corpus construct synthetic handles. They never submit those handles to the runtime queue; making the constructors safe to accept untrusted handles would defeat the test.

## Six out-of-kernel memory actions

The four `WaitCycle.jet` regions manipulated the armed vector (add, swap-remove, reader scan, waiting-writer scan). The existing wait lock keeps controls live for both scans. Its scheduler root can own the zeroed length/capacity/data header; `thread_words_grow` handles replacement. No per-scan list access region is needed.

The two `Core/Files/Files.jet` mappings are expert boundaries. For the shared read mapping an external writer can modify or truncate the backing bytes while borrowed. For a writable mapping truncation can invalidate pages and fault a later store. Copying bytes would not provide the same shared-file semantics. Both operations now propagate the `Raw` duty alongside their filesystem effects rather than declaring a function-site exemption. The caller must guarantee backing-file stability for the mapping lifetime. Neither mapping discharges this obligation locally.

## Reconciling syscall counts

The earlier 182 syscall-class regions were not 182 distinct numbers. Of 162 distinct literal `os_syscall_i64` numbers in `Linux.jet`, six (9, 10, 11, 25, 28 and 319) classify as mapping actions instead. The OS subtotal was 156 literal syscall rows + three shims (signal mask, writev, arch control) + two dynamic-number contracts (seccomp reissue and forwarding) + five assembly leaves (generic syscall, writev, signal action, signal mask, arch control) = 166. Fourteen more rows were in `Image/Loader.jet`, one in `CLI/SessionSocket.jet` and one in the `AllocTests.jet` runtime fragment.

The five sandbox calls bring that count to 187. Moving the contracts to `HostSyscalls.jet` does not remove a kernel crossing. `open_tree` clones from a pinned descriptor, `mount_setattr` adds restrictions using the live attribute block, `move_mount` attaches by descriptor with empty paths, `chroot` changes the child root before the working-directory reset, and `capset` passes the v3 header and zeroed capability data. Each number has one typed wrapper; no policy code issues the call directly. This does not establish uniqueness of unrelated assembly or dynamic-number paths.

## Startup scope

A check based solely on a reason mentioning startup also catches one-thread fixtures, observation turns, signal publication, lazy indexing and even exit-time teardown. Those are not evidence of a once-only phase. The process admission word distinguishes an in-progress registration, a sticky second-thread admission and an inherited parent PID. The leader publishes the initial allocator page under serialized loader initialization. This does not by itself span the whole generated init array. A helper reached later from loaded-image main, foreign attachment or a witness cannot inherit startup authority merely because one caller is marked. Retaining the historical inventory heuristic exposes these distinctions rather than declaring every remaining candidate shared state by fiat.

Of 54 startup candidates, 11 local regions disappear. The scheduler and process roots and the checked ledger table publish under `startup_claim` during scheduled initialization. The ledger arm bit shares the late fault-schedule writer. The process root also owns the two dev-state vectors (six former regions); the log root owns the filter slots (two former regions). The entry finishes those writes before their consumers, not necessarily before the observation thread. The scheduled root publication, not a later vector append or filter change, is the place to claim startup.

The remaining 43 candidates have different lifetimes:

- **HostStartup (2)**: the primitive publishes the first allocator page before its admission word exists; lazy environment indexing uses the pending snapshot's once state after registration.
- **CompilerMapped, Fiber, Thread (1 each)**: lazy mapping registry, wait-lot setup and thread-registry installation can be reached after startup. Their own synchronization or installation protocol is required.
- **ComptimeServe (2), Fault (2)**: the server publishes the signal cookie and shared request state around signal setup. Fault entry can repeat and publishes handler/backtrace state. Installation of a signal handler is an admission barrier, not a startup-only call tree.
- **PerfSamples (19), RecordReplay (3)**: sampling setup, timer arming, stop, reconfiguration, syscall table and zone state belong to sampling turns. Replay and recording run at observation time. Neither is frozen for the process lifetime.
- **Sentry (3)**: the witness hides and restores the root and uses a separate watch latch even while the root is absent. Publishing a permanent snapshot would break those reads.
- **ProveJournal, TestContracts, TestSuite (1 each)**: harness entry and journal setup occur after process initialization, not under the loader's single-writer guarantee.
- **CollectionsStopTests (2), PerfRingTests (2), SecretTests and ScalarGlobalFixtures (1 each)**: isolated stop snapshots, sampler-free ring manipulation, retained-secret setup and the scalar-write fixture need their test-local state changes. They are not loader hooks.

## Baseline changes reviewed with the cutover

The allocator's three medium-list regions need the shard lock and mapped link words even on purged pages. The channel receiver count uses the channel mutex. The fault allocation hook installs a fixed code address; leaf injection needs a live process slot and both set and clear operations on its shared arm word. These are not once-only startup writes. Jetpack's two signing boundaries exercise the Ed25519 expert contract. The individual Core proofs in `Docs/Spec/safety.md` cover frame ownership, handle adoption and borrowing, dense table initialization and the locked memo-cell operations; an effect on a callback is not a proof for its enclosing function.

The test baseline moved from 680 to 700: five removed, 25 added. These are witnesses, not production exemptions:

- `DOnceGate1Contract` (2) and `MixedGuarantees` (1) require actual authority scopes and a raw dependency. `TemporaryTableStorage` (1) constructs a null pointer without dereferencing it.
- `FdLedgerCheckedModeStops` (7) needs the six deliberate descriptor-ledger violations and their driver. `ExitObligations` (6) tests cleanup across direct, nested tuple and result exits, including a failing cleanup.
- `RawDuty` (5) tests closure non-inheritance, denial, invalid function placement, foreign vouching and local discharge. `raw_function_site` (1) snapshots invalid placement, `runtime_r0815` (1) deliberately restarts after thread admission and `blank_escape_reasons` (1) must keep the blank reason to trigger the lint.
