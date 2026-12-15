# Design review: DMA buffer ownership across timeout, device error, cancel and stop (#6518 c10, with c3 and the c2 prerequisite)

Date: 2026-12-14. Epoch G3. Review worktree at `743ace5c7a0` (`dev`, "Batch-21").
Scope: criterion c10 (hardware-active timeout and device-error buffer ownership) of
Tower card #6518, "core.hw: typed chip, register, pin and interrupt values; SVD
reader; derived vector table". It is read together with c3 (bounded buffers, release
after hardware stop) and c2 (volatile is not synchronization), because c10 cannot be
sound without them. The c8 coupling (comptime DMA) is covered where it constrains the
plan. The review was done read-only, from the stance of an embedded/DMA systems
architect. No build was run, no test was run and nothing was measured in this
session. Every claim about generated code is derived from reading the source and is
marked so. External sources are quoted only where they were fetched in this session
(§3).

## 0. Verdict

**CONDITIONAL GO for c10 and c3, gated on c2. NO-GO for any DMA code that touches a
real or modeled register before c2 lands.**

- c10 can be proved honestly on the host today, without new codegen targets and
  without a new public timeout API. The proof uses a deterministic device model
  driven by the same Core ownership protocol on O0, O1 and O2. The timeout trigger is
  the existing `task.timeout(duration)` deadline (`DeadlineBlown`), and the cancel
  trigger is the existing cancellation rail.
- The current ownership model cannot carry c10. In the embedded battery,
  ownership is an `Int` field that the CPU can rewrite. There is no timeout state, no
  error state, no stop state and no generation. There is a concrete ABA counterexample
  (CX1) in which ownership returns twice, once while hardware is active.
- c2 is a hard prerequisite, not a sibling. Today a volatile access lowers to an
  ordinary `Load`/`Store`. Reading the LICM source shows that a status-register poll
  loop can have its load hoisted on O2, the release tier, where no sentry call keeps
  the loop impure (CX6). Every "confirmed stop" in this design is a status poll, so
  without c2 the stop confirmation is unsound on a tier c10 must cover.
- Six owner gates (§7) must be balloted before the build. B1 (fence spelling), B2
  (volatile element types) and B3 (DMA ownership surface) block Phase A and Phase B.
  B4 (wedged channel policy) blocks the wedge rows of the trace matrix only.

## 1. Method

The review read the following files, with every line number taken at `743ace5c7a0`:

- **Tower (read-only):** `node Tools/Tower/tower.mjs card show 6518`, run from the
  main checkout, because the review worktree has no Tower data. It also read
  `decision show` for D-HW-DECLARE1, D-HOST-CAPS1, D-CORE-BOUNDARY1,
  D-TARGET-SURFACE1 and D-TARGET-ORDER1, and searched `card list` for DMA, MMIO,
  volatile, fence and interrupt cards. No other card owns DMA ownership; #6905 and
  #6626 are the flash cards.
- **Target facts:** `Compiler/JetFoundation/Source/Target/TargetFacts.jet`,
  `Compiler/JetFoundation/Source/Target/TargetMachine.jet`,
  `Compiler/JetFoundation/Tests/Target/TargetMachine.jet`.
- **Syntax registry:** `Compiler/JetFoundation/Data/Syntax/CoreSurface.jet`,
  `EffectsSurface.jet`, `PackageFiles.jet`, `Spellings.jet`.
- **IR and optimizer:** `Compiler/JetIR/Source/BuildSentry.jet`, `Build.jet`,
  `OptLicm.jet`, `OptScalar.jet`, `OptRange.jet`, `OptUnique.jet`.
- **Backend:** `Compiler/JetBackend/Source/X64/InlineAsm.jet` and the directory
  listing of `Compiler/JetBackend/Source/`.
- **Runtime:** `Compiler/JetRuntime/Source/Scheduler.jet`, `Deadline.jet`,
  `Sentry.jet`, `Int.jet`, `HostNetPoller.jet`, `HostSyscalls.jet`.
- **Sema:** `Compiler/JetSema/Source/Sema/TargetDenials.jet`, `MarkerRules.jet`,
  `Sema/Calls/Checking.jet`.
- **Prelude:** `Compiler/Prelude/Markers.jet`, `Compiler/Prelude/Diagnostics.jet`,
  `Compiler/Prelude/Core.rows`.
- **Core:** `Core/Mem/Mem.jet`, `Core/Mem/Native.jet`, `Core/Time/Time.jet`,
  `Core/DB/DB.jet` (the `#Linear` plus `impl Close` precedent),
  `Core/Builtins/Builtins.jet`.
- **Embedded battery:** `Jetpack/Provider/Batteries/embedded/embedded.jet`,
  `Examples/LowLevel/Embedded/Battery/run.jet` and its golden
  `Examples/LowLevel/Embedded/Battery.out` (a sibling of the `Battery/` package),
  `Tests/Guards/embedded_battery.jet`, `Examples/LowLevel/MMIOBoardWrite.jet`.
- **Examples:** `Examples/Concurrency/TaskTimeoutDeadline.jet`,
  `Examples/ErrorsAndEffects/Effects/Linear.jet`.
- **Spec:** `Docs/Spec/spec.md` 2562-2566 and 2589-2605 (scope cleanup, failing
  cleanup, cleanup at a process stop), 2829-2842 (`#Linear`), 4583-4610 (volatile),
  5413-5440 (task completion and cancellation).
- **Research and proposals (context only, not authority):**
  `Docs/Research/2026-12-01-ten-x-per-domain-specialization-analysis.md` 144-149 and
  338-343; `Docs/Research/declarative-jet-2026-10-31.md` §3.1;
  `Docs/Proposals/Jetpack/portable-platform-specification.md` 1045, 2476-2479,
  2643-2645, 2785, 2853-2857.
- **Tests:** `Tests/known-failing.tsv`, `Tests/Cases/TargetMachines/`,
  `Tests/Cases/Target/capability_matrix.case`, the `Tests/Cases/Cross/` cases
  named in c9, and the golden tier table `Compiler/JetTestKit/Source/Golden.jet`.
- **Fresh-context review:** a second reviewer re-checked every cited path, symbol
  and line against the same tree. Its findings are folded into this text: the
  golden path, the two buffer-returning transitions (§5.2), the per-channel busy
  rule (§5.1), the generation width, the stop-path cleanup conflict (CX14), the
  O2-only hoist (CX6, CX9) and the deterministic T8a/T8b split (§6).

## 2. Verified current state

### 2.1 Target facts carry DMA rows that nothing populates

- `TargetFacts.jet` declares the following:
  - `TargetRegisterFact{name, offset, width: RegisterWidth, access, volatile: Bool}`
    (40-46), where `RegisterWidth` is U8/U16/U32/U64;
  - `TargetInterruptFact{name, vector, forbidden_effects, bounded}` (55-60);
  - `TargetDMAOwnership{Borrowed, Transfer}` (62-65);
  - `TargetDMAChannelFact{name, channel, transfer_width, ownership, max_transfer_bytes: Int?}`
    (67-73);
  - `TargetDMAOwner{CPU, Device}` (75-78);
  - `TargetHardwareFacts{svd, register_blocks, interrupts, dma_channels}` (80-85),
    held at `TargetMachine.hardware` (263).
- `TargetMachine.jet` 127-135 declares nine DMA errors. **Only three are ever
  constructed:** `DuplicateDMAChannel`, `DuplicateDMAChannelNumber` and
  `DMATransferSizeZero`, all in the DMA loop of `jet_target_hardware_validate_into`
  (1320-1336).
- Six variants are dead vocabulary: `UnknownDMAChannel`, `DMAOwnershipMismatch`,
  `DMAStartWhileInFlight`, `DMAWaitWithoutTransfer`, `DMABufferUnavailable` and
  `DMAWaitChannelMismatch`. Their messages exist (1745-1753), but the only code that
  constructs them is the debug-string test in
  `Compiler/JetFoundation/Tests/Target/TargetMachine.jet:353-361`.
- No target in the repo has a nonempty `dma_channels`. `board.sensor_v1` (1496) is
  built with `jet_target_hardware_empty()` (140-147), and the dossier case
  `Tests/Cases/TargetMachines/inspect_target_shows_the_machine_dossier.case` prints
  `"dma_channels":[]`.

### 2.2 The battery's DMA ownership is an advisory integer

From `Jetpack/Provider/Batteries/embedded/embedded.jet`:

- The `DMABuffer` struct is `{words: [Int#4], checksum, owner: Int, submitted: Bool,
  completed: Bool}` (275-281).
- `dma_submit` (303-312) refuses only when `owner != 0 || submitted`, then sets
  `owner = 1`. `dma_complete` (314-320) accepts any call with `owner == 1 &&
  submitted` and sets `owner = 0`. `dma_reuse` (324-330) clears the markers.
- Ownership is not a type, so the CPU still holds `^buffer` and can write `words` or
  `owner` at any time. There is no timeout, error, stop or generation state.
- `dma_checksum` (295-298) uses `mem.pin`, which the comment correctly says does not
  map memory for a device.
- `dma_mapping_status` (332) returns "target DMA mapping/provider boundary open", and
  the battery's open gates (506-516) include "G3: target DMA mapping and ownership
  provider is not exposed".
- The golden line 10 of `Examples/LowLevel/Embedded/Battery.out` prints the
  submit/complete/reuse sequence. `Tests/Guards/embedded_battery.jet` requires the
  replay to reach every battery function and print every gate. Any battery change
  must keep it green and update the golden in the same change.

### 2.3 Volatile is an ordinary load/store (the c2 defect)

- `Compiler/JetIR/Source/BuildSentry.jet:279-303` (`ir_core_volatile`) lowers
  `volatile_read` through `ir_load_at` and `volatile_write` through `ir_store_at`.
  These emit plain `IROp.Load`/`IROp.Store` (`Build.jet:5929-5966`). The IR has no
  volatile flag; the only load flag is `IR_LOAD_LENGTH` (`OptRange.jet:274`).
- With sentries on, the address first passes through `jet_rt_sentry_access`
  (`CallRuntime`). Sentries are on when `!checks.release || checks.harden`
  (`BuildSentry.jet:27`). The golden tiers build o1 with `-O1` and no `--release`,
  and o2 with `--release` (`Compiler/JetTestKit/Source/Golden.jet:5-10`). So O0, O1
  and hardened builds keep the sentry call, and only a release O2 access is a bare
  `Load`/`Store`.
- For an aggregate `T`, `ir_load_at` emits `IROp.Offset` and returns an address, not
  a snapshot. `ir_store_from` emits `CopyBytes`. A volatile access of a `#Layout(c)`
  register block is therefore neither single-width nor atomic with respect to the
  device.
- `OptLicm.jet` 10-15 and 142-163: LICM runs on O1 and O2 and hoists a load out of a
  "memory-pure" loop when the load runs before the first exit. A loop is memory-pure
  when it contains no `Store`, `StreamStore`, `CopyBytes`, `CallIndirect`, `Close`,
  unsafe `CallRuntime`, or `Call` to a non-stop-key callee. The loop-turn stop poll
  is a stop-key call (`Build.jet:4819-4833`), so it does not make the loop impure.
  A `CallRuntime` is safe only if its route is on `ir_licm_safe_routes` (106-131,
  checked at 158-160). `jet_rt_sentry_access` is not on that list, so on O1 and
  hardened builds, where the sentry call stays in the loop, the loop is not
  memory-pure.
- `OptScalar.jet` 205-272 scalar-replaces `Load`/`Store` on candidate stack roots.
  For lent storage it writes the fields back before each loan and reloads them
  right after it.
- `Core/Mem/Mem.jet:288` declares `volatile_read: fn<T>(pointer: *T) -> T`, and line
  301 declares `volatile_write`. `T` is unconstrained: `Sema/Calls/Checking.jet:1776-1786`
  checks only that the pointer and element types match.
  `Examples/LowLevel/MMIOBoardWrite.jet` uses `Ptr<Int>`. A Jet `Int` word is
  either an inline 63-bit value or a `bit62 | node` pointer (`JetRuntime/Source/Int.jet:1-40`,
  `jet_rt_int_clone` 441).
- No user-facing fence exists. `core.mem.native` has `LoadOrder`, `StoreOrder` and
  `Order` (`Core/Mem/Native.jet:315-342`) for atomic words only. The runtime uses
  internal fences (`HostSyscalls.jet:472` `host_sys_membarrier`), and the x64
  assembler knows `mfence`/`lfence`/`sfence` (`InlineAsm.jet:359-368`).
- The spec (`Docs/Spec/spec.md:4583-4610`) treats volatile only as a sentry-checked
  raw access and says nothing about ordering.

### 2.4 Sentry and sema do not model device memory

- `Compiler/JetRuntime/Source/Sentry.jet:831-839`: `jet_rt_sentry_access` calls
  `sentry_guard(..., strict=1, mode)`. A real MMIO address lies in no tracked
  storage, so it faults in dev and hardened builds, while a release build performs
  the access. The file has no notion of an MMIO or device region.
- `Compiler/JetSema/Source/Sema/TargetDenials.jet:209-263` (`sema_target_mmio_check`)
  judges only literal `Ptr.from_addr(0x…)` addresses, and only on no-OS machines
  (E3313). By its own comment, it does not judge computed addresses
  (`base + offset`).
- `sema_target_mmio_bytes` (329-338) answers `1` for aggregates (`else -> 1`).

### 2.5 Cancellation, deadline and cleanup semantics that DMA must live under

- `task.timeout(duration)` (`Core/Time/Time.jet:99-104`) moves the task deadline
  earlier. The next wait point or loop iteration past the deadline stops with
  `DeadlineBlown` (`Examples/Concurrency/TaskTimeoutDeadline.jet:6-8`).
- `scheduler_yield_policy` (`Scheduler.jet` 1200-1264) checks for cancellation
  before and after a park unless shielded. `jet_scheduler_shield_leave` (857-875)
  delivers a pending deadline and then a pending cancel at shield exit.
- Cleanup frames are "one runtime cleanup scope plus Shield". Cancels and deadlines
  that arrive meanwhile are held until leave, and a new panic over a pending stop is
  process-fatal (`Scheduler.jet:732-748`).
- `#Linear` (spec 2837-2841): each value is consumed exactly once on every path
  (E0140/E0141/E0142; `consume` outside `#Unsafe` is E0143). Those lines say
  nothing about unwinding. The unwind behavior comes from the cleanup text: on
  every exit, value drops and `Close`s run in one reverse registration order (spec
  2562-2566), and a stop runs active `Close`s before the process ends, with
  lexical `Close` run before a runtime stop's report (spec 2599-2605). The
  `Core/DB/DB.jet:3045-3050` comment states the consequence for a `#Linear` value
  with `impl Close`: one dropped while still open, "by a canceled task or a stop
  unwinding past it", is rolled back by its `close` (3086-3104). `Task<T>` itself
  is `#Linear` (`Builtins.jet:477-482`, spec 5415-5429).
- Spec and runtime disagree on a failing stop-path cleanup. The spec (2589-2595)
  runs each stop-path cleanup masked, under its own 5-second deadline, and "a
  failure inside it … stops only that cleanup". The runtime comment
  (`Scheduler.jet:732-748`) holds every cancel and deadline until leave and makes
  a new panic over a pending stop process-fatal. CX14 and §5.3 are written to be
  safe under both.
- `HostNetPoller.jet:1-19`: "Events carry an ID, not a node pointer: stale kernel
  events cannot dereference freed nodes." This is the in-repo generation-ID
  precedent.

### 2.6 Targets and tiers

- `Compiler/JetBackend/Source/` holds only the x64, OS and image backends; the web
  target is a separate JetWeb select. There is no Thumb or AArch64 code generator.
- D-TARGET-ORDER1 (ratified A, 2026-10-28) puts embedded after wasm and aarch64.
- `board.virt_aarch64` names a `qemu-system-aarch64` emulator programmer
  (`TargetMachine.jet:1557-1558`), but no backend can produce its image. So the
  c1 emulator run is not reachable now, and c10's "controlled DMA traces" must be
  host-modeled.

### 2.7 Known-failing and c9

`Tests/known-failing.tsv` rows owned by #6518:

- 62 `Cross/freestanding_allows_core_json`;
- 63 `Cross/freestanding_allows_core_math`;
- 358 `TargetMachines/no_os_core_mem_try_allocation_compiles_with_fixed_allocator`;
- 359 `TargetMachines/selected_target_machine_validates_direct_mmio_accesses`.

The other three rows that c9 names exist as cases but are not in the file. This
review did not run them.

### 2.8 Smaller findings

- `Examples/LowLevel/MMIOBoardWrite.jet:4` cites `tests/target_machines.rs`, a
  retired Rust path. This is a greenfield leftover that belongs to the c5 port.
- c8 says the `#run` stop belongs to the "E3010 family". E3010 is
  `ArithmeticOrBoundsFailure` (`Compiler/Prelude/Diagnostics.jet:10096-10119`). The
  refusal needs its own registered code (I4: never reuse a code for a new meaning).
  The wording is an owner question; the implementation does not reword criteria.

## 3. Strongest existing solutions

Rows marked **fetched** were read in this session at the URL given. Rows marked
**known** are cited from established documentation that was not re-fetched; treat
their detail as unverified until the source is re-read.

| System | Mechanism | What Jet takes | What Jet rejects | Source |
|---|---|---|---|---|
| Linux dmaengine | `dmaengine_terminate_async()` "might not wait until the DMA has been fully stopped"; `dmaengine_synchronize()` "must be called before it is safe to free the memory accessed by the DMA transfer". `_sync` waits for the transfer and running callbacks. `dmaengine_submit` returns a `dma_cookie_t`, and after submit "the submitted transfer descriptor … belongs to the DMA engine". | Stop request is not stop proof. Release only after a synchronize step. Completion is matched by a per-submission cookie. | Unchecked: a free before synchronize is a bug only found at run time. | fetched: docs.kernel.org/driver-api/dmaengine/client.html |
| io_uring cancel | `IORING_OP_ASYNC_CANCEL` can answer `-EALREADY`: "the caller must wait for the canceled request to post its completion event." `-ENOENT` when it already completed. | Cancel is a request; the buffer stays owned until the target operation's own completion. Both orderings of cancel versus completion must be handled. | The user must keep the buffer alive by hand; the language cannot tell. | fetched: man7.org io_uring_prep_cancel(3) |
| tokio-uring / monoio | The runtime owns the buffer for the operation; on drop of an in-flight future the buffer moves into the runtime until the completion arrives. | Detach on cancel: the canceled waiter leaves, the buffer does not. | Heap ownership per operation; Jet needs a bounded pool. | known; in-repo summary at `Docs/Research/2026-12-01-ten-x-per-domain-specialization-analysis.md:144-149` |
| Embassy STM32 DMA | `Drop for Transfer` calls `request_reset()`, spins `while self.is_running() {}`, calls `clear_flags_and_unpend()`, then `fence(SeqCst)` (`dma_bdma/mod.rs` 1344-1352). Before reprogramming, `configure` reads `EN` back until it is clear (555-558). Completion poll does `compiler_fence` then `fence(Acquire)` (1363-1367). | Stop = request + read-back until idle. Clear stale flags and pending interrupts after stop (late notification hygiene). Explicit fences around the start and completion edges. | `Transfer<'a>` borrows a non-`'static` buffer, so soundness rests on `Drop` running; in Rust `mem::forget` is safe. The drop spin is unbounded: a wedged channel hangs the dropping task forever. | fetched: github.com/embassy-rs/embassy, `embassy-stm32/src/dma/dma_bdma/mod.rs` |
| embedded-dma | `unsafe trait WriteBuffer`; the blanket impl needs `B: DerefMut + StableDeref + 'static`. Its safety text says the buffer "must not be freed during the transfer as long as self is not dropped". | The buffer must outlive any task frame (`'static`) and have a stable address. | A `'static` bound pushes buffers into globals with no pool or reclaim story. | fetched: docs.rs/embedded-dma WriteBuffer |
| Rust `ptr::read_volatile` | Volatile accesses "are guaranteed to not be elided or reordered by the compiler across other externally observable events"; volatile "cannot be used for inter-thread synchronization". | Exactly c2: volatile keeps count and order of device accesses and implies no fence. | — | fetched: doc.rust-lang.org/std/ptr/fn.read_volatile.html |
| Linux `writel` vs `writel_relaxed`, `dma_wmb`/`dma_rmb` | `writel` orders prior normal writes before the MMIO write; `_relaxed` does not. DMA descriptor publishing uses the dedicated `dma_wmb`/`dma_rmb`. | A separate, named barrier at the publish and consume edges, owned by the driver. | Two MMIO families (ordered and relaxed) for one meaning (I8). | known: Documentation/memory-barriers.txt |
| Windows IRP cancel | `CancelIoEx` requests cancel; the `OVERLAPPED` and buffer may be freed only after the completion packet or `GetOverlappedResult` reports the operation finished. | Cancel and completion are distinct events; ownership returns on completion only. | — | known: Win32 CancelIoEx docs |
| Zephyr DMA | `dma_stop()` per channel; the completion callback reports a status for error versus done. | Error is a status of an event, not a stop. | Callback-driven; no typed ownership. | known: Zephyr DMA API |
| In-repo proposal | "A device-loss notification alone never releases retained charges or storage"; "a stop request is not proof"; "`fence_wait` timeout cancels only the wait"; `DmaFenceStatus{device_generation, fence_epoch}`. | The same rules, stated for a hosted broker. | Its record and resource syntax is not Jet syntax and is a proposal, not a ratified contract. | `Docs/Proposals/Jetpack/portable-platform-specification.md` 1045, 2476-2479, 2853-2857 |

Every system that gets this right converges on four rules:

1. The buffer's storage must outlive any waiter.
2. A stop request is not proof; read-back of the idle state is.
3. Completions are matched to a submission by an ID.
4. Fences sit at the publish and consume edges, inside the driver.

No surveyed system makes "returns exactly once" a compile-time property; Jet's
`#Linear` can.

## 4. Counterexamples

The CX6-CX8 and CX10 items were derived from reading the source, not executed; each
one must become a probe case before its fix lands.

**CX1 — ABA double return (battery, today).**

1. `dma_submit` #1 sets `owner = 1`.
2. The wait times out. There is no timeout state, so the only way back to a
   submittable buffer is `dma_complete` (a lie), then `dma_reuse`, then
   `dma_submit` #2.
3. The late hardware completion of #1 now calls `dma_complete`. It sees
   `owner == 1 && submitted` and returns ownership while #2 is active.

Ownership returns twice, once with hardware live. The fix is a generation per
submission; a notification whose generation does not match the slot is dropped and
counted.

**CX2 — frame-owned buffer under cancel or deadline.**

1. A task holds the buffer in its frame and waits.
2. `task.timeout` fires at a loop-turn poll, or a cancel arrives (§2.5).
3. The frame unwinds and is freed.
4. The still-active device writes into recycled memory.

This is latent today only because no DMA path exists. Any design that lets frame
storage be a DMA target (`TargetDMAOwnership.Borrowed` read literally) has this
hazard unless its `Close` blocks until a confirmed stop, which leads to CX3.

**CX3 — the blocking close hangs or fails on a wedged channel.**

A `Close` that spins until idle (the Embassy shape) runs as stop-path cleanup
(§2.5). A wedged channel never reads idle. Under the runtime's reading, the shield
holds every later cancel and deadline, so the task never finishes and its group join
never returns. Under the spec's reading, the cleanup's own 5-second deadline stops
the spin, and the cleanup then ends with the device still active and the storage
about to be released, which is CX2. Embassy's `while self.is_running() {}` at line
1347 has the same unbounded spin. Storage that cannot be quarantined forces this
trade under either reading, so frame-owned DMA storage is rejected (§5.1).

**CX4 — the stop write treated as stop proof.**

The driver clears the enable bit and returns the buffer at once. The engine can
finish its current burst or FIFO drain after the write; that is why Embassy and the
STM32 configure procedure read `EN` back until it is clear (lines 555-558). Device
writes then land after the CPU has the buffer back. The fix is: stop is confirmed
only by a read of the idle state taken after the stop request.

**CX5 — a device error treated as a stop.**

An error status bit can be set while the channel keeps running or still holds bus
transactions. Releasing on error status alone repeats CX4. c10 states this
directly: "Neither event alone permits CPU reuse."

**CX6 — the status poll is hoisted on O2 (I9 divergence, derived).**

A busy-wait `loop mem.volatile_read(status) == 0 {}` is a `Load` before the loop's
first exit. On a release O2 build the loop's only call is the loop-turn stop poll.
That makes the loop memory-pure under `ir_licm_memory_pure`, so the load is hoisted
and the loop never sees the device flip the bit.

- On O2 (release, no sentry) this is a hang, or a deadline stop at the next turn
  poll if one is armed.
- On O0 there is no LICM. On O1 and on hardened builds the sentry keeps a
  `jet_rt_sentry_access` call in the loop, which is not a LICM safe route
  (§2.3), so the loop is not memory-pure. On those tiers the loop terminates.

Every confirmed-stop and wait in this design is such a poll. This is why c2 gates
c3 and c10.

**CX7 — `volatile_read<Int>` forges a heap pointer (derived).**

1. A 64-bit status register reads back with bit 62 set.
2. `volatile_read` returns it as an `Int` word.
3. `jet_rt_int_clone` or drop treats the word as `bit62 | node` and dereferences
   it.

The `#Unsafe` block is the read, but the forged value flows out into safe code, so
the I1 damage escapes the audited block. The fix restricts `T` (B2).

**CX8 — aggregate volatile tears and evades the region check (derived).**

`volatile_read<RegBlock>` returns an address (`Offset`), not a snapshot, and
`volatile_write<RegBlock>` lowers to `CopyBytes`. The sema region check counts such
an access as 1 byte (`sema_target_mmio_bytes`), so a struct-sized write at a
region's last byte passes E3313.

**CX9 — the sentry faults on legal MMIO in dev builds (I9).**

A board program that writes an in-region peripheral address passes on a release
O2 build (no sentry) but faults on O0, O1 and hardened builds, because
`jet_rt_sentry_access` knows no device ranges. This also breaks c1's "O0, O1, O2"
emulator run when it becomes possible.

**CX10 — scalar replacement hides device writes (risk, unverified).**

If a DMA target buffer is a stack aggregate whose address escapes once, for example
through `mem.address_of` into a source-address register, `OptScalar` reloads its
fields right after that loan. Later CPU reads would then come from the scalar
fields, not from the memory the device wrote. Whether `address_of` counts as a loan
here was not traced. The design removes the class by never letting stack storage be
a DMA target (§5.1); the probe still has to run.

**CX11 — the c8 trap.**

c8 requires that the change which first makes a DMA channel reachable (a
`board.<profile>` import plus a TargetMachine with `hardware.dma_channels`) also
handles DMAStart/DMAWait in comptime or refuses them with a registered `#run` stop
and snapshot. The host trace model needs channel facts to size its pool. If it adds
a TargetMachine with nonempty `dma_channels`, c8 lands in the same change, or that
change violates a ratified criterion.

**CX12 — dead vocabulary gives false assurance.**

Six DMA errors in §2.1 exist only as debug-string tests. A reviewer who sees
`DMAStartWhileInFlight` may assume double start is refused. It is refused by nothing.
Each variant must become live at its exact meaning or be deleted (greenfield).

**CX13 — quarantined and wedged slots must not grow the pool.**

A timed-out or wedged slot stays out of the pool until an idle read-back returns it.
On a wedged channel the slot never returns and the channel stays busy, so every
later start on it is refused (§5.1, B4). Acquire refuses once no slot is `Free`
(`DMABufferUnavailable` meaning) and never allocates. An unbounded orphan list
violates c3's "bounded".

**CX14 — the close runs under cleanup rules that the spec and the runtime state
differently.**

- The runtime comment (`Scheduler.jet:732-748`): a cleanup frame is one cleanup
  scope plus Shield, cancels and deadlines that arrive meanwhile are held until
  leave, and a new panic over a pending stop is process-fatal.
- The spec (`Docs/Spec/spec.md:2589-2595`): on the stop path each cleanup runs
  with the unwinding stop masked and under its own 5-second deadline, and a
  failure inside it (a panic, a trap, its deadline) stops only that cleanup.
- They disagree on a panic inside a stop-path cleanup (process-fatal, or that
  cleanup only) and on deadlines (all held, or a per-cleanup deadline). Under
  AGENTS.md "Authority and verification", code that conflicts with ratified spec
  text is a defect to card, not behavior to rely on. The conflict is criterion C-i
  (§8).
- The design is safe under both readings. The DMA `Close` is constant-time and
  panic-free: one compare-and-swap, then one volatile stop write, with no wait
  point, no bounds check on an unvalidated index and no allocation. Neither a panic
  nor a deadline can interrupt it halfway. That favors a constant-time "hand to
  channel" close over any close that does work.

**CX15 — ISR versus waiter race.**

On a single core, the completion interrupt can preempt the task exactly while it
handles a timeout. Both try to return the buffer. Without an atomic
compare-and-swap on a `(generation, state)` word (or a critical section on cores
without exclusive load and store), both succeed and ownership returns twice.

**CX16 — a notification-free sweep frees a quarantined slot.**

A sweep (a timer, or the next acquire) that finds a slot `Quarantined` and moves it
straight to `Free` skips the idle read-back. The device may still be writing, so
this is CX4 again. The design has no such edge: `Quarantined` returns only through
`Stopping` and an idle read-back (§5.2). The probe drives a quarantined slot whose
model device keeps writing with no notification, runs channel operations against
it, and asserts that the model records the device writes (the device was active),
that `late_device_write` stays 0, and that acquire never hands out that slot before
an idle read-back (T10).

**CX17 — a close that fails halfway frees an in-flight buffer.**

If a `Close` frees or releases the slot first and then fails, the buffer is reusable
while the device writes it. The quarantine CAS `InFlight(g) → Quarantined(g)` is
the close's first action and its single linearization point; the stop write comes
after it. A failure after the CAS leaves the slot `Quarantined`, and the channel
service still writes the stop and confirms idle before `Free` (T11). A failure
before the CAS means the close changed nothing: the slot stays `InFlight(g)` with
no handle, out of the pool and never `Free`. Neither case frees a buffer the device
may still write.

**CX18 — a `#Linear` token inside an error is dropped by a fallback.**

`wait` returns its token inside `DMAFault` on the `!` rail (§5.3). Nothing cited
here shows that sema accepts a `#Linear` payload inside an error value, or that a
fallback that discards the error reports the dropped token. The probe is a UI case:
`buffer: transfer.wait() !! return` must be **E0140** (the token inside `err` is
dropped), and a `!! { … }` fallback that consumes the token inside `err` (by
calling its `stop`) must be accepted. If sema refuses a `#Linear` error payload
outright, B3 must choose a shape without one, for example a result enum with a
`Done(DMABuffer)` case and a `Fault(DMATransfer, …)` case, returned off the `!`
rail.

## 5. Design

### 5.1 Storage: buffers live in a channel-owned bounded pool, never in a frame

- Each DMA channel in `TargetDMAChannelFact` gets a fixed pool of `slots` buffers of
  at most `max_transfer_bytes`, with `slots >= 1` from a new fact field. The pool
  lives in static storage that the linker regions place in DMA-capable memory
  (D-TARGET-LINKER1).
- There is no heap, no growth and no frame storage. This answers CX2, CX3 and CX10,
  and it makes c3's "bounded" structural: the number of buffers in any state never
  exceeds `slots`.
- **A channel runs at most one transfer at a time.** Each channel has a busy word:
  `Idle`, or `Busy(slot, g)` from a start until that slot's buffer is returned. A
  `Wedged` slot keeps its channel busy (B4). The other slots can still be acquired
  and filled by the CPU, but a start on a busy channel is refused. Because of
  `#Linear`, no CPU handle exists for a slot that is in flight, quarantined,
  stopping or wedged, so "start that slot again" cannot be written; the refusal a
  program can reach is a start of *another* slot on a busy channel.
- `TargetDMAChannelFact` needs the slot-count field, and the `Borrowed` ownership row
  is either deleted or redefined (B3). As read today, `Borrowed` names the CX2 hazard.

### 5.2 Ownership: static exactly-once plus a runtime generation

The design has two layers, because the type system can prove one thing and the
runtime must prove the other.

- **Static (compile time).** A CPU-owned buffer handle and an in-flight transfer
  token are both `#Linear`.
  - Starting a transfer takes the buffer (`^^`) and returns the token, so the CPU
    has no handle to read, write or restart. A use after start is the ordinary
    E0121; a dropped token on a normal path is E0140. No new diagnostic is needed
    for "no CPU access before stop".
  - Every way out of the token (complete, stop-confirmed, recovered, wedged)
    consumes it. Each returns the buffer handle exactly once, except the wedged
    outcome, which returns none and leaves the slot out of the pool. "Returns at
    most once, and only through the token" is then a sema fact; "never before
    confirmed idle" is the runtime's job below.
- **Runtime (per slot).** Each slot has an atomic state word (`core.mem.native`
  `AtomicWord64` exists, with `compare_exchange`) packing a 3-bit state and a
  61-bit generation.
  - States: `Free`, `CPU`, `InFlight`, `Stopping`, `Quarantined`, `Wedged`. Six
    states fit in 3 bits.
  - The generation advances by one on every return and wraps modulo 2^61. Wrap is
    accepted and out of scope: an ABA needs 2^61 returns of one slot while one
    stale notification from the first is still outstanding, which at one return
    per nanosecond takes about 73 years. No runtime check is added.
  - **Exactly two transitions return the buffer**, each a compare-and-swap that one
    caller wins (CX15):
    - `(g, InFlight) → (g+1, CPU)`, after completion is observed and idle is
      confirmed;
    - `(g, Stopping) → (g+1, CPU)` when the token holder stopped the transfer, or
      `(g+1, Free)` when the slot was quarantined, after idle is confirmed directly
      or after the reset sequence.
  - `Quarantined → Stopping` does **not** return the buffer. A quarantined slot
    never returns without passing through `Stopping` and an idle read-back (CX4,
    CX16).
  - A notification carries the generation it was raised under. A mismatch, a slot
    already past `g`, or a return CAS that loses is dropped and counted in
    `stale_notifications` (CX1, late duplicates, the losing side of CX15). The
    precedent is HostNetPoller's "events carry an ID".
  - The channel's busy word is released after the slot's return CAS, so the slot
    CAS stays the single linearization point. A start that runs between the two
    sees the channel busy and is refused, which is safe.

### 5.3 The state machine

```
Free --acquire--> CPU(g)
CPU(g) --start, channel Idle--> InFlight(g); channel Busy(slot, g)
InFlight(g) --complete(g) observed AND idle confirmed--> (g+1, CPU)                [return]
InFlight(g) --device error status--> InFlight(g) (error latched; NO return)
InFlight(g) --wait timeout (DeadlineBlown) / cancel: token Close--> Quarantined(g) (stop written)
InFlight(g) --token holder calls stop--> Stopping(g)
Quarantined(g) --channel service: channel interrupt or next channel operation--> Stopping(g) (no return)
Stopping(g) --idle read-back after the request--> (g+1, CPU) if stopped by the holder, (g+1, Free) if quarantined [return]
Stopping(g) --no idle within the channel's stop bound--> reset sequence --> idle read-back --> same return
reset sequence fails --> Wedged(g): slot never returns; channel stays Busy (policy: B4)
any return --> channel Idle
any slot --notification or CAS with gen != g, or a lost CAS--> unchanged; stale += 1
start while the channel's slot is InFlight, Quarantined, Stopping or Wedged --> refused (channel busy; DMAStartWhileInFlight meaning)
```

- **Start refusal.** A start is refused while the channel's current slot is
  `InFlight`, `Quarantined`, `Stopping` or `Wedged`. A `CPU` slot on an `Idle`
  channel starts normally. A `Free` slot cannot start: it has no handle, which sema
  catches statically.
- **Normal completion** is also gated on idle read-back. For engines whose
  completion flag implies idle, the read-back is one status read, so the comparison
  row in c10 costs nothing extra.
- **Timeout.** The wait polls under the task's deadline. `task.timeout(d)` makes a
  turn poll stop with `DeadlineBlown`, unwinding past the token. The token's `Close`
  does two constant-time, panic-free things, in this order: the CAS `InFlight(g) →
  Quarantined(g)`, then one volatile write of the channel's stop request (CX14,
  CX17). It never spins, so the task finishes promptly (CX3). The **channel
  service** then completes the stop. It runs on the channel's interrupt, or on the
  next operation on that channel (an acquire, a start attempt or a poll),
  whichever comes first. It moves the slot `Quarantined(g) → Stopping(g)`, writes the
  stop request again (covering a close that failed after its CAS), and returns the
  slot to `Free` exactly once after an idle read-back. If neither event ever comes,
  the slot stays quarantined: bounded, counted and never `Free`. No new public
  timeout API exists or is needed.
- **A caller who wants to recover rather than unwind** writes the wait inside a
  `#Shield` block and calls the token's `stop` method. `stop` requests the stop
  and waits for an idle read-back within the channel's stop bound. If the bound
  passes, it runs the reset sequence **automatically**, because the caller could do
  nothing more useful with the token. It returns the buffer after a confirmed idle.
  Only when the reset fails does it return an error, and that error carries neither
  the buffer nor the token: the slot is `Wedged` and stays out of the pool. This
  uses only ratified forms: `#Shield`, `^^self` consuming methods and the `!` rail.
- **Device error** is a status inside the wait's result, never a release. The
  wait's error, `DMAFault`, hands the token back with the error latched (CX18 pins
  that this is accepted). The caller must call `stop` or drop the token, which takes
  the timeout path. Either way the return happens only after confirmed idle (CX5).

### 5.4 Fences (needs c2)

- The start path does: CPU writes to the buffer, then a release fence, then any
  cache clean that the facts require for non-coherent memory, then the volatile
  doorbell write.
- The completion path does: idle read-back (volatile), then an acquire fence, then
  any cache invalidate, then the buffer handle is returned.
- These fences live inside the Core driver, not in user code. The user-facing fence
  (B1) exists for hand-written MMIO, as c2 requires.
- On the x64 host the fences lower to compiler barriers for Acquire/Release on
  write-back memory, plus `mfence` for SeqCst. Every IR pass must treat the fence as
  a full barrier for loads, stores and volatile accesses.

### 5.5 The c2 lowering

- Volatile becomes a property of the IR operation: a flag on `Load`/`Store`, or
  dedicated ops. Every pass must preserve the number and order of volatile accesses
  relative to each other and to fences:
  - LICM must not hoist them and must treat the loop as impure (CX6);
  - OptScalar must not scalar-replace a root that is the base of a volatile access;
  - no CSE, DCE, forwarding or merging of volatile accesses.
- The width is restricted per B2 to one machine access of the `RegisterWidth` types
  (CX7, CX8).
- The fence is a separate operation and adds nothing to a volatile access, which is
  c2's "a volatile access implies no fence".
- The sentry learns the target's MMIO regions as device ranges. An in-region access
  passes on dev and hardened builds and an out-of-region access faults, so all tiers
  agree (CX9).

### 5.6 Register access seam and the host device model

- The Core channel driver reaches registers through one provider seam per
  D-HOST-CAPS1:
  - on hardware, the provider is volatile MMIO at the fact addresses;
  - on the host, it is a deterministic device model.
- The model is a scripted event list advanced one step per register access. It can
  express every c10 row: busy for k reads, then complete; error-while-busy; ignore
  stop for k reads, then idle; raise a late or duplicate completion under an old
  generation after return; wedge.
- The model also records each device write into the slot's bytes and fails the run
  if a device write lands after the driver returned that slot. This is the run-time
  witness of "no CPU reuse before confirmed stop", alongside the type-level one.
- The driver code is the same source on every tier, and the model is the target, not
  a tier, so I9 holds.
- Caveat: the model path does not exercise the volatile lowering. That is c2's proof
  (CX6 probe plus a structural MIR check), kept separate and required first.

### 5.7 Illustrative shape (not compiled; every name here is ballot material for B3)

The sketch uses only ratified forms: `#Linear`, `struct`, `enum`, `fn(^^self)`,
`impl Close`, `priv`, the `!` rail.

```
#Linear DMABuffer: struct {
    priv slot: Int,
    priv generation: U64,   // the 61-bit generation; below 2^61
}

#Linear DMATransfer: struct {
    priv slot: Int,
    priv generation: U64,   // the 61-bit generation; below 2^61

    // Waits for completion and confirmed idle; returns the buffer exactly once,
    // or hands the token back inside DMAFault with the device error latched.
    wait: fn(^^self) -> DMABuffer DMAFault!

    // Requests a stop and waits for idle read-back within the channel's stop
    // bound; past the bound it runs the reset sequence itself. Returns the buffer
    // after confirmed idle. DMAWedged carries neither buffer nor token.
    stop: fn(^^self) -> DMABuffer DMAWedged!

    impl Close {
        // Unwind path only: hand the slot to the channel, request a stop, return.
        // Constant time, no allocation, no panic.
        close: fn(^^self) { /* CAS InFlight(g) -> Quarantined(g); then write stop */ }
    }
}
```

The build must take the real spellings from the B3 outcome and from the syntax
registry, not from this sketch.

## 6. c10 trace matrix (the proof)

Every row runs on O0 (`jet run`), O1 and O2 against the host device model, prints
one line, and has a golden. Columns:

- `returns`: CPU-ownership returns for the slot;
- `stale`: stale notifications dropped;
- `late_device_write`: model-detected device writes after return;
- `refused`: refused second starts;
- `final`: the final slot state.

| Row | Trace | returns | stale | late_device_write | refused | final |
|---|---|---|---|---|---|---|
| T0 | Normal completion (the comparison row) | 1 | 0 | 0 | 0 | CPU |
| T1 | Normal completion, then a duplicate completion under the old generation | 1 | 1 | 0 | 0 | CPU |
| T2 | Wait times out via `task.timeout` while the device is busy; unwind; the close quarantines the slot and writes the stop; the model ignores the stop for k steps, then raises the channel interrupt; the interrupt's channel service reads idle | 1 (to pool) | 0 | 0 | 0 | Free |
| T3 | T2, plus the late completion of the timed-out transfer after the stop is confirmed | 1 | 1 | 0 | 0 | Free |
| T4 | T2, plus a start on the same channel with another CPU slot B while slot A is quarantined or stopping (before the interrupt) | 1 | 0 | 0 | 1 (channel busy) | A: Free; B: CPU |
| T5 | Device error while busy; the token comes back in `DMAFault`; `stop` confirmed after k reads | 1 | 0 | 0 | 0 | CPU |
| T6 | Device error while busy; `stop` misses its bound; `stop` runs the reset sequence itself; idle | 1 | 0 | 0 | 0 | CPU |
| T7 | Cancel (c3) during in-flight; unwind; the close quarantines the slot; no interrupt; the next channel operation (an acquire) runs the channel service, which reads idle | 1 (to pool) | 0 | 0 | 0 | Free |
| T8a | CX15, ISR step first: completion and deadline are due at the same scripted step; the completion interrupt confirms idle and wins `(g, InFlight) → (g+1, CPU)`; the waiter's own return CAS loses; `wait` returns the buffer; the state is recorded at `wait`'s return | 1 | 1 | 0 | 0 | CPU |
| T8b | CX15, timeout step first: the deadline poll stops `wait`; the close wins `InFlight(g) → Quarantined(g)` and writes the stop; the interrupt's return CAS from `InFlight(g)` loses; the same interrupt then runs the channel service, which reads idle | 1 | 1 | 0 | 0 | Free |
| T9 | Timeout on a channel that never reads idle and whose reset fails; the slot goes `Wedged` and the channel stays busy; a start with a second CPU slot; acquires until no slot is `Free`; one more acquire | 0 for the wedged slot | 0 | 0 | 1 start and 1 acquire | Wedged (B4) |
| T10 | CX16: a quarantined slot whose model device keeps writing, with no notification; channel operations run against it; then the device stops and the interrupt's channel service reads idle | 1 (to pool) | 0 | 0 | 0 | Free |
| T11 | CX17: the model fails the close after its CAS and before its stop write; the next channel operation runs the channel service, which writes the stop and reads idle | 1 (to pool) | 0 | 0 | 0 | Free |

Each row pins one final state on the scripted deterministic model. T8a and T8b
each assert `returns == 1`.

Compile-time rows are UI snapshots using existing codes, and need no new
diagnostic:

- `Tests/UI/Ownership/linear_dma_buffer_used_after_start.jet` and `.stderr`:
  a buffer used after start is E0121;
- `Tests/UI/Ownership/linear_dma_transfer_dropped.jet` and `.stderr`: a token
  dropped on a normal path is E0140;
- `Tests/UI/Ownership/linear_dma_fault_token_dropped_by_fallback.jet` and
  `.stderr`: `buffer: transfer.wait() !! return` is E0140 (CX18).

Snapshots for the new codes:

- `Tests/UI/Hw/volatile_element_not_register_width.jet` and `.stderr`: the B2
  restriction (C-b);
- `Tests/UI/Hw/dma_start_refused_in_run.jet` and `.stderr`: the c8 `#run`
  refusal (K8).

Case names:

- `Tests/Cases/Hw/dma_cancel_bounded*.case` for c3 (T7, T9);
- `Tests/Cases/Hw/dma_timeout_active_ownership*.case` for c10 (T0-T6, T8a, T8b,
  T10, T11);
- `Tests/Cases/Hw/mmio_volatile_not_sync*.case` for c2.

## 7. Owner gates (ballots; the orchestrator files them, this review files nothing)

- **B1 — fence spelling (c2, public API in `core.mem.native`).**
  - A: one fence function taking the existing `Order`, which orders all memory
    accesses including volatile device accesses, and is a full barrier for every
    optimizer pass.
  - B: two functions, a CPU fence and a separate device fence (the Linux
    `wmb`/`dma_wmb` split).
  - C: no user fence; the fences stay Core-private inside the drivers.
  - Recommend A. It is one mechanism (I8), reuses the ratified `Order` enum, and
    satisfies c2's "a fence needs its own call". C fails c2 for hand-written MMIO.
- **B2 — volatile element types (public API change to `Core/Mem/Mem.jet:288,301`).**
  - A: restrict `T` to the `RegisterWidth` set (U8/U16/U32/U64) with a new registered
    diagnostic and snapshot. Greenfield cutover of `MMIOBoardWrite.jet`, the battery
    `mmio_replay` and every caller.
  - B: also allow I8-I64.
  - C: keep `T` open and only reject `Int` and aggregates.
  - Recommend A: the hardware has no other single-access widths, and A closes CX7
    and CX8 outright.
- **B3 — DMA ownership surface in `core.hw` (new public API; D-HW-DECLARE1 option A
  lists chip, peripheral, register, field, pin, clock and interrupt, not DMA).**
  - A: channel-owned bounded pool plus `#Linear` buffer and transfer tokens (§5).
    Delete `TargetDMAOwnership.Borrowed` and the battery's `DMABuffer` int-owner
    model in the same change.
  - B: A, plus a `Borrowed` mode whose close blocks until idle (accepts CX3).
  - C: keep the battery's advisory model and add a generation.
  - Recommend A. Also ballot the method names; the sketch's names are placeholders.
- **B4 — wedged channel policy (I1 reading).**
  - A: the slot stays `Wedged` forever in static storage, is counted, is shown by
    `jet inspect target`/memory reporting, and its channel stays busy and refuses
    starts.
  - B: a process stop with a registered code.
  - C: retry resets without limit.
  - Recommend A. The owner must rule whether a bounded, reported, never-reused static
    slot counts as a leak under I1. It is not heap and is reclaimed at the next
    reset, but I1 is the owner's to read.
- **B5 — device-model surface.**
  - A: the model is reachable only from tests (Core-private, driven by cases), with
    no public API.
  - B: a public `core.hw` testing model for users' own driver tests.
  - Recommend A now (c10: "without requiring a new public timeout API"; no API in
    general) and B as a later card.
- **B6 — c8 wording.** "E3010 family" names `ArithmeticOrBoundsFailure`. The owner
  should confirm that a new registered `#run` refusal code is meant. Owner question;
  the implementation does not reword it.

## 8. Criteria to attach (the orchestrator attaches them; this review cannot write Tower)

- **C-a — volatile is preserved on every pass.** Structural proof:
  `jet inspect code poll.jet --symbol poll --view mir` at O2 shows the volatile load
  inside the loop body, and there are as many volatile ops as source accesses.
  Behavioral probe for CX6 on O0/O1/O2. Owner: c2.
- **C-b — the volatile `T` restriction (B2),** with its code, what/why/fix text and
  a UI snapshot. Owner: c2.
- **C-c — sentry device ranges:** in-region MMIO passes and out-of-region faults
  identically on O0, hardened and release builds (CX9). Owner: c1/c2.
- **C-d — every DMA error in `TargetMachine.jet` 127-135 is constructed at its
  meaning, or deleted (CX12).** Owner: c3.
- **C-e — `sema_target_mmio_bytes` answers the real width of every accepted
  volatile `T` (CX8).** Owner: c4.
- **C-f — the §6 trace matrix rows T0-T11 (T8 as T8a and T8b), each on O0/O1/O2,
  with goldens, plus the three E0121/E0140 UI snapshots of §6.** Owner: c10 (T0-T6,
  T8a, T8b, T10, T11, and the snapshots) and c3 (T7, T9).
- **C-g — remove the `tests/target_machines.rs` reference in
  `Examples/LowLevel/MMIOBoardWrite.jet`.** Owner: c5.
- **C-h — the CX10 probe:** a stack aggregate whose address escapes is not
  scalar-replaced, or the probe shows it is unaffected. Owner: c2.
- **C-i — the stop-path cleanup conflict (CX14):** `Scheduler.jet:732-748` holds
  every cancel and deadline and makes a new panic over a pending stop
  process-fatal, while spec 2589-2595 gives each stop-path cleanup its own
  5-second deadline and stops only that cleanup on failure. One of them is
  corrected to match the other, with a run case for a panicking and an overrunning
  stop-path cleanup. Owner: the card that owns cleanup semantics; until it is
  attached, c10.

## 9. Binding cutover list

Each item lands in the same change as its feature. Old forms are deleted, not kept
alongside.

| ID | Change |
|---|---|
| K1 | IR volatile representation (flag or ops) replaces plain `Load`/`Store` in `ir_core_volatile`; every pass honors it. |
| K2 | User fence (B1) in `Core/Mem/Native.jet`, with its `Core.rows` export, syntax-registry row if the surface needs one, spec text in `Docs/Spec/spec.md` near 4583-4610 stating "volatile implies no fence", and an example with a golden (I5). |
| K3 | Volatile `T` restriction (B2), diagnostic and snapshot; `MMIOBoardWrite.jet` and the battery's `mmio_replay` migrated; `Examples/LowLevel/Embedded/Battery.out` updated. |
| K4 | Sentry device ranges taken from target memory regions of MMIO kind. |
| K5 | `TargetDMAChannelFact` gains the slot count (`TargetFacts.jet` 62-85); `Borrowed` is deleted or redefined per B3; the validator (`TargetMachine.jet` 1320-1336) checks the new field; the dossier case and the `TargetMachine` tests are updated. |
| K6 | The six dead DMA errors become live or are deleted. Deleting one removes its declaration (`TargetMachine.jet` 127-135), its debug-printer arm (1445-1460), its category arm (1694), its message (1745-1753) and its test row (`Compiler/JetFoundation/Tests/Target/TargetMachine.jet` 353-361). |
| K7 | Core DMA driver (pool, tokens, slot state word, channel busy word, fences, stop/reset, channel service) and the host device model. The battery's `DMABuffer`/`dma_submit`/`dma_complete`/`dma_reuse` (`embedded.jet` 275-330) are replaced by calls into it; `dma_mapping_status` (332) and the G3 open-gate text (506-516) change to match; `Examples/LowLevel/Embedded/Battery/run.jet` (66-73) follows; `Tests/Guards/embedded_battery.jet` stays green; `Examples/LowLevel/Embedded/Battery.out` is updated. |
| K8 | c8's comptime refusal with a new registered code and snapshot, in the same change as the first nonempty `dma_channels` (CX11). |
| K9 | `Tests/Cases/Hw/` with the c2, c3 and c10 cases of §6, and the UI snapshots named there. |

**Landing dependency.** K7's host-model pool reads the slot count from K5's field
and needs a machine with nonempty `dma_channels`, and CX11 puts K8 in the same
change as that machine. So K5 and K8 land before K7, or K5, K7 and K8 land in one
batch. K7 never lands alone.

## 10. Phases

- **Phase 0:** ballots B1-B5 and question B6. Nothing builds before B1, B2 and B3
  return.
- **Phase A (c2):** K1-K4, and C-e.
- **Phase B (c3 and c10):** after Phase A lands on the batch compiler. K5-K9,
  under the landing dependency of §9.
- **Close:** each criterion's feature proof, `jet check --keep-going`, and
  `jet test Tests/Guards` on the batch compiler, with zero new failures
  against the last full-suite baseline.

## 11. Proof commands

Each phase is proved after one build with
`jet build --profile dev Compiler -- --rebuild-core`, and every case row runs on O0,
O1 and O2.

**Phase A (c2):**

- `jet check --keep-going`;
- `jet test Compiler --profile cases --filter Hw/mmio_volatile_not_sync`. The case
  shows that the MIR of a polling loop keeps the volatile load in the loop at O2,
  that a volatile access emits no fence, and that a fence call emits one, on O0, O1
  and O2;
- the B2 snapshot `Tests/UI/Hw/volatile_element_not_register_width`;
- `jet test Compiler --profile cases --filter TargetMachines`;
- `jet test Tests/Guards`.

**Phase B (c3 and c10):**

- `jet check --keep-going`;
- `jet test Compiler --profile cases --filter Hw/dma_timeout_active_ownership`;
- `jet test Compiler --profile cases --filter Hw/dma_cancel_bounded`;
- `jet test Compiler --profile ui linear_dma_` (the three snapshots of §6) and the
  c8 snapshot `Tests/UI/Hw/dma_start_refused_in_run`;
- `jet test Compiler --profile golden --filter Embedded/Battery`;
- `jet test Compiler --profile cases --filter TargetMachines`;
- `jet test Tests/Guards`, which runs `Tests/Guards/embedded_battery.jet`.

Record each command with the compiler identity and the exact counts.

## 12. Close gate (c2, c3 and c10)

- **c2** closes on `Hw/mmio_volatile_not_sync` (structural MIR plus the fence
  witness, O0/O1/O2), C-a, C-b and C-c.
- **c3** closes on `Hw/dma_cancel_bounded` (T7, T9, O0/O1/O2) and C-d. The
  interrupt-buffer half of c3 (the bounded `InterruptQueue`, the vector-table seam)
  is outside this review and still needs its own proof.
- **c10** closes on `Hw/dma_timeout_active_ownership` (T0-T6, T8a, T8b, T10 and T11,
  O0/O1/O2) and the three E0121/E0140 snapshots of §6. Each row's golden shows
  `returns 1`, the stale count, `late_device_write 0` and the refusal count. The
  proof must use no public timeout API beyond `task.timeout`.
- **All three** additionally need `jet check --keep-going` and
  `jet test Tests/Guards` on the batch compiler, with zero new failures
  against the last full-suite baseline. Record the compiler identity with each
  result.
- **Not claimed by this design:** the c1 emulator run and any on-silicon trace. No
  Thumb or AArch64 backend exists (§2.6), and D-TARGET-ORDER1 schedules embedded
  last. The host model proves the protocol, not a specific chip's stop latency.
