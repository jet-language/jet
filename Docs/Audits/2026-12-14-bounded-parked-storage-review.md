# Design review: bounded parked-task storage, stack-frame waiters and the 7-way memory report (#6980 c18 + c19)

Date: 2026-12-14. Epoch G7. Tree: the `dev` checkout at `743ace5c7a0` ("Batch-21").
Scope: criteria c18 (the parked-payload probe) and c19 (strict bounded parked-task
storage, waiter nodes on the waiting frame, and the 7-way `jet inspect memory`
report) of Tower card #6980, "Memory placement…". The review was done read-only. No
build was run and no measurement was taken in this session, so every number here is
quoted from a source or audit named beside it. It is not a fresh measurement.

## 0. Verdict

**CONDITIONAL GO.** Build only after the five owner gates in §10 are balloted and
their answers are attached to #6980 as criteria. Phase A (§12) may start after
ballots B1, B2 and B3. Phase B may start after B4 and B5. B5 decides whether c19's
"eliminating per-park heap allocation" may be narrowed to waits with at most W
sources, as this design proposes.

c19 as written cannot be proved. Its formula `<= K * (S + header + guard)` leaves out
four kinds of storage the runtime owns today:

- stack segments;
- the per-task heap state;
- the reusable pool;
- per-park heap allocations.

It also mixes two different guarantees:

- **Storage ceiling.** This can be made hard by construction: an exact mapping, no
  segments, no halving, no carrier fallback, and admission that holds a fiber.
- **Freedom from stack overflow.** This is hard only when a static frame bound,
  runtime frames included, fits inside S. Today `X64Stack` leaves runtime frames out
  (`runtime_not_counted`).

The design below separates the two guarantees, so each can be claimed honestly. The
c18 probe reports measurements only and is never used as a bound.

## 1. Method

The review read the following, with every line number taken at `743ace5c7a0`:

- **Tower card:** `node Tools/Tower/tower.mjs card show 6980 --json`.
- **Runtime sources:**
  - `Compiler/JetRuntime/Source/`: `Fiber.jet`, `Scheduler.jet`, `Task.jet`, `TaskGroup.jet`, `Sync.jet`, `Channel.jet`, `WaitCycle.jet`, `StackSegment.jet`, `Thread.jet`, `Trap.jet`, `ObserveLive.jet`, `SchedulerMessages.jet`, `World.jet`.
  - `Compiler/JetIR/Source/`: `BuildLibrary.jet`, `BuildExpr.jet`, `Build.jet`, `X64Patch.jet`.
  - `Compiler/JetCLI/Source/CLI/`: `InspectMemory.jet`, `Inspect.jet`, `LiveReport.jet`.
  - `Compiler/JetFoundation/Source/Registry/CLICommands.jet:188` and `Compiler/JetFoundation/Data/Syntax/Spellings.jet:134-154`.
- **Spec:** `Docs/Spec/spec.md`, sections 3491-3573 (Mem.Stack, inspect memory) and 6000-6030 (task groups).
- **Tests:** `Tests/Cases/FiberLiveness/*.case` and their fixtures, and `Tests/Cases/TaskgroupStack/*`.
- **Earlier review:** `Docs/Audits/2026-11-21-d-place-default1-review.md`, with its c7 probe results.
- **History:** `git show 3cbcaa71a0:Docs/Audits/PlaceDefault20261121/Probes/tasks.jet`, the probe that has since been deleted.

## 2. Verified current state

### 2.1 Fiber stacks (`Fiber.jet`)

- **Layout** (lines 9-37, 538-609). One mapping holds the guard page, the stack, and
  then the header at the top. The header is `fiber_header_bytes()` =
  `(FIBER_TCB 320 + context_tcb_bytes() + 63) & -64` (line 43). With `STACK_TCB_END`
  at 1064 that makes 1408 B, and the header sits *inside* the requested `bytes`.
- **Pool.** `FIBER_POOL_CAP` = 64 idle fibers across every size class (line 72).
  Pooled fibers keep their touched pages (no `MADV_DONTNEED`) and their spare stack
  segment (`STACK_TCB_SPARE`). That is reusable storage nobody reports.
- **Size request.** `fiber_stack_class` (434-449) passes the request through
  `thread_stack_capped`, which keeps it under 1/100 of `RLIMIT_AS` (`Thread.jet:541-562`).
- **Silent halving.**
  - `fiber_prepare` (460-490) sets the fiber space to `RLIMIT_AS / FIBER_SPACE_SHARE (4)`.
  - `fiber_space_take_fit` (508-530) keeps halving the request down to
    `THREAD_STACK_FLOOR`, once a single stack would take more than
    `space / FIBER_SPACE_MAX_FRACTION (64)` or the space runs out.
  - `fiber_new` (549-609) halves *again* when `mmap` fails, and then files the fiber
    under the pool for the halved size.
  - Nothing reports or counts any of this.
  - The comment says "4 KiB page-aligned", but `THREAD_STACK_FLOOR` is 1 MiB
    (`Thread.jet:571`). The comment is wrong.
- **Segments.** `fiber_new` calls `stack_arm(tcb, mapping+4096, bytes)`, which gives
  every fiber segment room equal to the budget minus `bytes`. The budget is
  `RLIMIT_STACK` but at least 1 GiB, capped by `thread_stack_capped`
  (`StackSegment.jet`). A `stack: S` fiber can therefore grow well past S.
- **Intrusive structures.** The lot and timer structures are already intrusive in the
  header: `lotNext`@104, and the pairing-heap links at 160-176. They allocate nothing
  per park.

### 2.2 Carrier fallback

- `Scheduler.jet:2448-2461`: when `fiber_take` returns 0, the job runs inline on the
  carrier (`SCHEDULER_CARRIER_INLINE`). Its waits then block an OS thread, and the
  monitor may start more carriers, each with an OS thread stack of 8 MiB or more.
- `Task.jet:594-620`: `task_run_joined` returns false when no fiber is free.
- The fallback is silent and the spec does not mention it.

### 2.3 Spec drift

- **Stack size.** `spec.md:6016-6023` says `stack:` is capped at 8 GiB, and under a
  finite address-space limit at 1/100 of it. It says nothing about the 1/64 fiber-space
  halving, the `mmap` halving, or the carrier fallback. The behavior is
  undocumented (I4/I8 drift).
- **Limit clamp.** `limit:` below 1 is clamped to 1 (spec 6015; `TaskGroup.jet:28-30`).

### 2.4 Heap allocations on the park path

Each row below is a fresh heap allocation for one wait.

| Site | What it allocates |
|---|---|
| `Scheduler.jet:941-976` `scheduler_cancel_waiter_register` | A 32 B node, and it retains the control. It runs for every non-shielded park through `scheduler_yield_policy` (≈1220). |
| `Sync.jet:530-549` `sync_park_new` | A refcounted 32 B ParkSlot. It is created for every sleep and yield (`Scheduler.jet:2805, 2816, 2850`), every channel receive, send and reserve (`Channel.jet:560, 649, 891`), every select (1086), group admission (`TaskGroup.jet:178`), and the control park (`Scheduler.jet:263`). |
| `Channel.jet:512-521` `channel_wait_new` | A 24 B wait node (next0 park8 flags16). |
| `Channel.jet:1037-1160` select | count×24 B of registrations, plus timers×16 B, a slot, and a 48 B wheel node for each timer (`Scheduler.jet:2607-2622`). |
| `TaskGroup.jet:164-214` `task_group_admit` | A 32 B node, a slot, and the reason text. |
| `WaitCycle.jet:67-80, 143-154` | Each armed park allocates a 24 B walk plus 64 B of data, and frees them again. |
| `SchedulerMessages.jet` `scheduler_msg_*`, `Channel.jet:1173` `channel_text` | A heap string for each wait's kind text. `Task.jet:650/680` allocates and drops one for each join. |

Two paths already show the frame-safe pattern:

- **Wake under lock.** Channel lists are intrusive and every wake runs under the
  channel mutex (`Channel.jet:377-470`).
- **Synchronous timer cancel.** `scheduler_timer_cancel` (`Scheduler.jet:2626-2640`)
  unlinks under the wheel lock, and the wheel fires while holding that same lock
  (2660-2665). After cancel returns, nothing refers to the slot.

Three places keep a ParkSlot beyond the wait that created it:

- `World.jet:278, 295, 302`, the virtual-time world;
- `HostNetPoller.jet:180`;
- `ProcessExecutionCollect.jet:469, 692`.

### 2.5 `.Race`, `.Any` and `.All`

- `TaskGroup.jet:369-430` `task_selection` busy-polls with `fiber_spin_yield()`. A
  task waiting in a selection is runnable, not parked, so it burns CPU and never shows
  up as parked storage.
- `jet_rt_native_task_group` (450-494) then calls `jet_scheduler_drain()`
  (`Scheduler.jet:2538-2552`), which polls up to 5000 times at 1 ms each.
- The IR lowering is `BuildExpr.jet:1645-1715` `ir_task_group_value`, with kinds
  0 = all, 1 = any and 2 = race.

### 2.6 Per-task runtime overhead

- `Task.jet:1-31`: `task_state_bytes` is TASK_CONTEXT 280 + CONTEXT_RECORD_BYTES
  48 = 328 B of heap.
- On top of that each task has a control, a completion ParkSlot and an observe
  registration. Each group has a 104 B record (`TaskGroup.jet:3`).
- The group's children list keeps every child until the group closes. Per-group heap
  therefore grows with the number of tasks *spawned*, not with K. That is a second
  unbounded term that c19 does not mention.

### 2.7 Stack checks

- Checks are emitted only in bodies that lie on a call cycle or make indirect calls
  (`StackSegment.jet`). `STACK_SEGMENT_RED` = 256 KiB.
- O0 also checks frames larger than 32 KiB (`X64Patch.jet:3704`). O1 and O2 check
  cycles only (`Build.jet:5054` `ir_recursion_entry`). A chain of large frames that
  never recurses can therefore jump past a halved mapping's red zone on O1/O2 but not
  on O0. That is an I9 gap: the same program has different overflow behavior per tier.

### 2.8 `jet inspect memory`

- `InspectMemory.jet` (174 lines) prints a static report per entry point: stack
  (`ir_x64_stack_bounds`), heap, `unbounded`, `path` and `runtime_not_counted`.
- `--live PID` exists (`Inspect.jet:238` → `LiveReport.jet`) and reads the JETLIVE2
  snapshot that `ObserveLive.jet` writes. Its sections are tasks (1), channels (2),
  values (3), events (4), games (5) and end (0). The codec is
  `JetFoundation/Source/Devtools/LiveSnapshot.jet`.
- The registry row is `CLICommands.jet:188`, with usage
  `memory [TARGET] [--live PID]`. `--target` is refused (`Inspect.jet:327`).
- There is no task-group or runtime-storage row.

### 2.9 Frame-slot primitive

None exists for runtime Jet. The `BuildLibrary.jet` intrinsic shapes are exactly
`.FunctionAddress` (76 intrinsic rows of the form `{name: …, shape: .FunctionAddress}`;
the file's other 8 textual occurrences are the shape's declaration and dispatch sites), `.FloatBits`, `.FloatFromBits`, `.StaticText` and
`.FaultReport`. The IR already has frame out-slots (`ir_out_slot`, `BuildExpr.jet`).

### 2.10 c18 probe

- `Docs/Audits/PlaceDefault20261121/Probes/tasks.jet` was deleted in `e72c67bac93`
  ("docs: remove 186 owner-approved unreferenced OBE audit and research files"),
  together with `run.sh`. The 2026-11-21 review still links `tasks.jet` at lines
  264-284, and its lines 42 and 45 link `run.sh` and `run-p400.log`. Those links are
  historic and stay as they are: the owner deleted the files, and this design does
  not restore them (§8).
- The original is recoverable from `3cbcaa71a0`. It uses retired syntax (`task …`,
  `loop … ->`).
- The c7 baseline (review lines 269-278), as recorded and not re-measured:

  | Tasks | `none` VmSize / RSS | `heap` VmSize / RSS | `scratch` VmSize / RSS |
  |---|---|---|---|
  | 1,000 | 16.7 GB / 8.9 MB | 16.7 GB / 9.3 MB | 279 GB / 163 MB |
  | 10,000 | 164 GB / 70 MB | 164 GB / 73 MB | 1.74 TB / 450 MB |

  That is about 16.3 MiB reserved and about 8 KB resident per task.
- The c7 gate is: 10,000 tasks stay within 2× the `none` row's VmSize and RSS.

### 2.11 Syntax

`Spellings.jet:134-154` registers `#Task(.Group, limit: n, stack: bytes)`, `.All`,
`.Race` and `.Any`. c19 needs **no new user syntax**.

## 3. Strongest existing solutions

| System | Mechanism | Lesson for Jet |
|---|---|---|
| Rust async (rustc generator layout; `core::mem::size_of_val` on a future) | The waiting state is a state-machine value whose size the compiler knows exactly. Tokio's `Notify` and `Semaphore` waiters are intrusive nodes *inside the pinned future* (tokio `util/linked_list.rs`). | Waiter nodes belong in the waiter's own storage, and a byte bound comes from the compiler. Rust gives no bound on poll-time stack (rust-lang/rust#69826, future size bloat). |
| Zig (0.6-0.10 async; `@frameSize(func)`) | The async frame is a sized value the caller places anywhere. Recursion needs an explicit heap frame. Async was removed in 0.11, partly because frame-size analysis and recursion interact badly (ziglang/zig#6025). | An exact frame bound exists only when the call graph is closed and non-recursive. Jet's `#MaxDepth`/E0921 is the same rule. |
| Go (segmented stacks to 1.3, then contiguous copied stacks; `runtime/stack.go`; `sudog` in `runtime/runtime2.go`) | Hot-split thrash pushed Go off segments. Stacks start at 2 KiB and are *copied* to grow. Because stacks move, `sudog` waiter records cannot live on the stack; they come from a per-P cache (`acquireSudog`). `debug.SetMaxStack` stops the process at the cap. | Jet's stacks do not move, so frame-resident waiters are sound where Go's are not. A hard per-goroutine cap is a stop, not a shrink. Go's `runtime/metrics` splits `/memory/classes/heap/stacks`, `os-stacks`, `metadata`, `released` and `free`: the precedent for a 7-way taxonomy. |
| Swift concurrency (`swift/stdlib/public/Concurrency/TaskAlloc.cpp`, `StackAllocator.h`) | Each task owns a slab stack allocator. Async frames are bump-allocated in task-local slabs, with the first slab inline in the task allocation. Continuations live in the task's frame. | A per-task arena with a fixed first slab and counted overflow is the same shape as "W inline waiter slots + counted heap fallback". |
| C++20 coroutines (P0981R0, HALO; `await_suspend` awaiters) | The coroutine frame is heap-allocated unless the compiler proves the lifetime (HALO). The awaiter object lives in the frame for the whole suspension (cppcoro and folly `Baton` waiters are intrusive in the awaiter). | "The waiter lives in the suspended frame" is the standard idiom, and HALO shows elision has to be *proved*, not assumed. |
| Linux (`DECLARE_WAITQUEUE`, `wait_event`) and parking_lot (`ThreadData`) | Wait-queue entries sit on the sleeping thread's kernel stack, safe because the waker holds the queue lock and the sleeper unlinks under it before returning. parking_lot keeps per-thread waiter data in TLS. | This gives the exact safety rule Jet needs (§6.1). The TLS variant is the fallback if the frame primitive is rejected. |

## 4. Attacking c19's claims

1. **"`<= K * (S + header + guard)`" — false today, true only by construction.**
   - Segment room lets a fiber grow to the stack budget (at least 1 GiB without
     `RLIMIT_AS`).
   - The pool keeps up to 64 idle fibers of any size, with their spare segments.
   - Task state lives on the heap.
   - The fix is to define the ceiling as **fiber-stack address space admitted by the
     group** and make it hold by construction (§5.2). Heap overhead and pooled
     storage are separate categories with their own provenance.
2. **"`+ !Mem.Stack(above: S)` enforces" — the denial does not reach the children.**
   - The denial bounds the stack of the function that carries it. A child body runs
     on another fiber, entered through the runtime's indirect call, so a denial on the
     opener says nothing about the child.
   - The storage ceiling does not depend on it anyway: a child that overflows a
     segment-less, fixed mapping stops with E3012 at the guard page. Storage stays
     bounded.
   - What the denial can add is **freedom from overflow**. That needs every child
     body's bound, plus the runtime frames it reaches, plus the header, to fit in S.
     Runtime frames are `runtime_not_counted` today, so this claim cannot be proved
     until the runtime ships a frame table (W5).
3. **"Refusing admission cleanly instead of shrinking" — needs a defined refusal rail.**
   - A plain panic would be the wrong kind.
   - A process stop like `scheduler_first_worker_refused` (`Scheduler.jet:2941-2960`,
     exit 70) is clean but kills the whole process.
   - A fallible group open changes the public API.
   - → ballot B1.
4. **"Fix silent fallback": the fallbacks keep unbounded tasks alive.**
   - `large_stack_blocking_tasks_under_4_gb_cap_never_deadlock.case` exists *because*
     halving fixed a deadlock.
   - Removing halving and fallback everywhere would bring that deadlock back. They
     must be removed for bounded groups and made **counted and reported** for the
     others.
   - Whether unbounded tasks should also refuse is an owner choice (B2).
5. **"Eliminating per-park heap allocation" — true only for fixed arity.**
   - A select over N receivers or a `.Race` over N tasks needs N nodes. A frame
     cannot hold a dynamic N without dynamic frames, which would break
     `!Mem.Stack` bounds.
   - The design's claim: zero heap per park for every wait with at most W sources
     (W fixed, proposed 8). Above W, one heap block per *wait* (not per re-park),
     counted under heap fallback.
   - The three cross-wait retainers (World, HostNetPoller, ProcessExecutionCollect)
     stay heap, counted, unless they become synchronous.
   - This narrows c19's "eliminating per-park heap allocation" and "supporting
     `select`/`.Race`", and only the owner may narrow a criterion. So the narrowing
     is ballot **B5** (§10). Until B5 is answered, c19 cannot close on this design.
6. **"Parked fiber high-water" — only measurable.**
   - The exact live span of a parked fiber (top − saved SP) can be read at any
     moment.
   - A high-water value over time is either a counter on the hot park path (a perf
     cost against the peer gate) or a sampled maximum. Neither is a bound, and both
     are labeled *measured*.
   - The only *proved* parked bound is the per-slot mapping (§5.2).
7. **"Foreign/uncounted" — a residual by definition.**
   - It is VmSize/RSS from `/proc/PID/status` minus everything attributed.
   - Kernel page tables, libc and FFI mappings and the loader land here. Labeled
     *measured, residual*.
8. **`limit:` clamped to 1.** A group whose `limit:` evaluates to 0 or less runs one
   at a time. The reservation must use the clamped K, and the static report must say
   so.
9. **Descendants.** `limit:` counts *direct* children only, while `stack:` is
   inherited by nested groups and by tasks spawned outside any group
   (`TaskGroup.jet:32`; fixture `TaskgroupStack/Fixtures/Stack/deep.jet`).
   - Descendant fibers cannot be inside K×slot without either a deadlock (a parent
     holds its slot while it waits for a child that needs one) or a new rule.
   - Decision: the ceiling covers the group's direct children. Descendants are
     charged to their own bounded group, or else to the unbounded space, and
     `jet inspect memory` names the escaping spawn path (as it already does for
     unbounded stacks).
   - A whole-subtree hard ceiling needs a static "child reaches no spawn" fact:
     internal, no syntax, a future criterion.

## 5. Architecture

### 5.1 The seven categories

Every row is printed with one provenance:

- **proved**: a static bound from sema or IR;
- **reserved**: an exact runtime counter of address space admitted;
- **measured**: sampled or residual.

A row never mixes provenances.

| # | Category | Exactly what it counts | Static (`jet inspect memory TARGET`) | Live (`--live PID`) |
|---|---|---|---|---|
| 1 | sync stack | OS thread stacks: main, carriers, the timer, monitor and poller threads, plus jobs run inline on a carrier | proved: the existing per-entry `stack` bound (main) | reserved: threads × thread stack bytes; measured: inline-run count |
| 2 | parked fiber high-water | The live span (top − saved SP) of fibers in PARKED, summed, plus its sampled maximum | proved per slot only for bounded groups: ≤ slot bytes | measured |
| 3 | reserved pool | Fiber-stack address space that open bounded groups admitted, K × slot, whether mapped or not | proved when K and S are constants: K × slot | reserved (exact counter) |
| 4 | reusable pool | Idle pooled fibers (count, mapped bytes), spare segments, and the resident pages of both | — | reserved (mapped); measured (resident) |
| 5 | runtime overhead | Fiber headers and guard pages, task states, controls, completion slots, group records, observe nodes, the lot table (65,576 B), carrier records | proved per task: constant bytes from layout constants | reserved (count × layout bytes) |
| 6 | heap fallback | Heap that waits allocated beyond the frame's inline capacity, cross-wait retained slots, halved-fiber and segment bytes in unbounded tasks | proved 0 for bounded groups whose waits are all ≤ W; otherwise "unbounded: why" | reserved (exact counter) |
| 7 | foreign/uncounted | VmSize/RSS minus the sum of 1-6 | — | measured, residual |

### 5.2 Hard storage ceiling for bounded groups

A group is **bounded** when `limit:` and `stack:` are both given. The `stack:` must
be the group's own; one it inherits does not count.

- **Slot.** `slot = guard 4096 + round_up(S + header + 16, 4096)`, where
  `header = fiber_header_bytes()`. The header sits *above* S, not inside it, so a
  child really gets S bytes of stack. That fulfills "gives each child at least
  `bytes`" (spec 6016).
- **Reservation at open.**
  - `jet_rt_native_task_group_stack` is called after the limit is set
    (`BuildExpr.jet` group lowering). It reserves `K × slot` from the fiber space, all
    or nothing, as a counter with no mapping.
  - When the fiber space is unlimited, the reservation is still recorded, for
    reporting.
  - Failure → refusal (B1) raised in the opener *before the body runs*.
- **Admission holds a fiber.**
  - `task_group_admit` already blocks for a permit, and the permit now also *takes
    the fiber, in the spawner*, from the group's reservation.
  - An exact-class pooled fiber is reused when one exists. Its fiber-space charge
    moves to the group's reservation.
  - Otherwise `fiber_new` maps the slot exactly: no `fiber_space_take_fit` halving,
    and no `mmap` halving.
  - An `mmap` failure here (overcommit, `vm.max_map_count`) → the same refusal,
    raised in the spawner. The job carries its fiber, so the carrier never calls
    `fiber_take` for it and the inline path cannot happen.
- **No segments.**
  - A bounded fiber is armed with `STACK_TCB_ROOM = 0` and no spare, on *every* take,
    because pooled fibers may come from unbounded use.
  - A checked body that runs out calls `jet_rt_stack_grow`, which returns 0, so it
    runs in place to the guard page → E3012. Unchecked frames also hit the guard page
    → E3012.
  - Storage cannot exceed the slot.
- **Release.**
  - When a child finishes, its fiber goes back into the group's reservation (a free
    list of at most K entries).
  - When the group closes, each fiber goes to the global pool if the fiber space has
    room for its charge, and is unmapped otherwise. The reservation counter is then
    returned.
- **Theorem (by construction, not by measurement).** While a bounded group is open,
  the fiber-stack address space backing its direct children is at most
  `K × slot` = `K × (S + header + guard)`, rounded to pages. The proof: K permits,
  each holding at most one fiber of exactly `slot` bytes, no segment room, and no path
  that maps or runs a direct child outside its permit. The criterion's
  `header + guard` therefore holds exactly with header = `fiber_header_bytes()` and
  guard = 4096, up to page rounding, which the report prints.
- **Everything else stays outside the theorem, in its own category:**
  - task state heap: K live plus finished-but-unclosed children (category 5, §2.6);
  - descendants (§4.9);
  - pooled fibers after close (category 4).

### 5.3 Unbounded tasks (no `limit:` or no explicit `stack:`)

These keep their liveness behavior but lose the silence:

- Every halving (`fiber_space_take_fit`, the `fiber_new` `mmap` retry) adds to an exact
  counter of fibers halved and the bytes requested minus the bytes granted (category
  6). The `fiber_space_take_fit` comment is corrected to the 1 MiB floor.
- Every inline carrier run (`Scheduler.jet:2448-2461`, `Task.jet:594-620`) adds to a
  count in category 1.
- Spec 6016-6023 documents both fallbacks in one paragraph (W6).
- The I9 gap in §2.7 is closed. O1 and O2 get the O0 rule that checks any frame larger
  than 32 KiB. Without it, a halved mapping plus a chain of large unchecked frames
  overflows on O1/O2 where O0 would grow a segment. Owner: W1, as a separate commit
  with its own per-tier case.

### 5.4 Freedom from overflow (the `!Mem.Stack` half)

- **Static report.** For each bounded group site, `jet inspect memory` reports
  `child bound B + runtime bound R + header ≤ S`:
  - **proved** when every child body's bound is known (`ir_x64_stack_bounds` already
    computes it for closures and functions) and R is known;
  - otherwise **unproved**, naming why: an unbounded child path, or "runtime frames
    not counted".
- **Runtime bound R.** It comes from a frame-bound table that the runtime build emits
  for each exported runtime entry (W5). Until W5 lands, the report prints
  `unproved: runtime frames not counted` and never claims proved.
- **Compile-time check (sema, I3).** When a child is a named function that declares
  `-[!Mem.Stack(above: N)]>`, and the group's `stack:` is a constant S, then
  `N + R + header > S` contradicts two stated constants. It is a compile-time sema
  error, refused by `jet check` before any code runs, never a runtime stop. It gets a
  new registered code (I4: what/why/fix, UI snapshot) in the E09xx memory-rights
  range beside E0921 (`Jet.MemoryDenialViolated`), taking the lowest free number when
  it lands (E0912, E0920 and E0922 are free at `743ace5c7a0`). No other new check is
  added. This is within the card's scope, but it is a new error, so it is listed as
  ballot B4 for visibility.

## 6. Stack-frame waiters

### 6.1 Safety rule (Linux wait-queue discipline)

A waiter's storage may live in the frame of the runtime function that waits only if
all of these hold:

- (a) the node is linked into any list only under that list's lock;
- (b) every waker reads the node and wakes its slot only while holding that lock;
- (c) the waiter unlinks under that lock, or observes the waker's unlink, before the
  frame is reclaimed, on **every** exit from the waiting frame, not only a normal
  return:
  - cancel-unwind of the parked task;
  - the B1 refusal task-stop, which can run while an admission node is still linked in
    the group's waiter list (§5.2);
  - `#Defer` cleanup that runs while the frame unwinds.

  Each of these paths takes the list lock and unlinks before the frame's storage is
  released;
- (d) no third party holds a reference (refcount) to the node after the wait returns.

Fiber stacks never move, which is why this is sound in Jet and not in Go.

Checked builds enforce it:

- frame slots get a sentinel refcount;
- `sync_park_retain` on a frame slot is a runtime defect stop;
- on the waiting function's exit the node's linked bit and the slot state are
  asserted clear (the debug-only poison pattern).

### 6.2 The primitive

- A runtime-only intrinsic shape in `JetIR/Source/BuildLibrary.jet` returns the
  address of a 16-aligned, zeroed, fixed-size frame slot in the *calling* function's
  frame. Its size is a literal number of words. It is lowered through the existing
  out-slot machinery (`ir_out_slot`).
- Its bytes are part of the frame, so `X64Stack` counts them and `!Mem.Stack` bounds
  stay exact.
- It is an internal runtime name, like the `rt_static_text`/`.StaticText` shape. It is
  never user-typable: a user program naming it gets the ordinary unknown-name
  diagnostic. That makes it no I7 syntax and no ballot.
- The name is the W0 worker's choice, under the existing `rt_*` convention.
- **Rejected alternative:** fixed waiter records in the fiber header, as parking_lot
  does with TLS. It needs no compiler change, but every fiber header would grow by
  about 7 × 32 B, plus W × 24 B for select, whether the fiber waits or not, and it
  cannot nest. It is kept as the fallback only if W0 fails review.

### 6.3 What moves to the frame

| Wait | Frame storage (W = 8) | Stays heap |
|---|---|---|
| `scheduler_yield_policy` cancel waiter (`Scheduler.jet:941-976`) | 32 B node | — |
| sleep and yield (`Scheduler.jet:2795-2855`) | ParkSlot | — |
| channel receive, send, reserve (`Channel.jet:525-580, 604-674, 851-910`) | ParkSlot + 24 B node | — |
| select (`Channel.jet:1037-1160`) | slot + W×24 B registrations + W×16 B timers + W×48 B wheel nodes | arms beyond W: one block per wait, counted |
| group admission (`TaskGroup.jet:164-214`) | slot + 32 B node | — |
| wait-cycle walk (`WaitCycle.jet:143-154`) | 24 B header + 8 inline words | growth past 8: heap, counted |
| `.Race`/`.Any`/`.All` (`TaskGroup.jet:369-430`) | slot + W×(24 B) child completion nodes | children beyond W: counted |
| wait-kind text (`SchedulerMessages.jet`, `channel_text`) | `rt_static_text`, which allocates nothing | — |
| World, HostNetPoller, ProcessExecutionCollect retained slots | — | heap, counted (the rule in §6.1(d) fails). Making them synchronous is a follow-up criterion. |

For wait-kind text, the existing precedent is `scheduler_deliver_deadline(rt_static_text("a loop"))`
(`Scheduler.jet:1166`). W2 must check that every consumer of a kind (observe, perf,
deadline report) treats a static box (zero header, `Alloc.jet:34`) as borrowed and
never frees it.

### 6.4 A real multi-source park for `.Race`/`.Any`/`.All`

- Each task state gains an intrusive completion-waiter list head, guarded by the task
  mutex. Completion wakes the list under that mutex, then the existing completion
  park.
- `task_selection` registers one frame node per child, parks once, and on wake
  unlinks every node under the respective mutexes.
- The spin loop is deleted.
- `jet_scheduler_drain`'s 5000×1 ms poll at the end of a group is a separate latency
  defect. It is recorded as a criterion candidate (§10) and is out of the c19 scope.

## 7. `jet inspect memory`

- **No new flags or commands.**
  - The static scope (`TARGET`) adds a "Task groups" section, with one row per
    `#Task(.Group, limit:, stack:)` site that is reachable from an entry point. Each
    row has:
    - the site (`file:line`);
    - K (or `limit (dynamic)`) and S;
    - the slot bytes and the ceiling K × slot (proved or symbolic);
    - the overflow line: proved, or unproved with its reason and path.
  - The live scope (`--live PID`) gains the 7 rows from §5.1, each with its
    provenance.
  - The JSON output adds an array `storage` of
    `{category, bytes_reserved, bytes_resident?, count?, provenance}` and an array
    `groups`.
  - Existing fields are unchanged.
- **Live data source.**
  - A new tagged JETLIVE section, "storage", is written by `ObserveLive.jet` and
    decoded by `LiveSnapshot.jet`.
  - Today's reader rejects any section it does not know
    (`LiveSnapshot.jet:487`, "live runtime snapshot has an unknown section"). The
    writer, the codec and the reader therefore change together in one cutover, and
    B3 decides whether that bumps the `JETLIVE2` version.
  - The counters for categories 3, 5 and 6 are exact atomics, updated off the park
    path: at group open and close, at fiber map and unmap, and on fallback.
  - Category 2 is computed **at snapshot time** by walking the registered fiber TCBs
    (the `thread_register_tcb` registry) and reading state + saved SP. This adds zero
    cost to the park path.
  - Category 7 is computed by the CLI from `/proc/PID/status`.
- **Spec.** §3544-3556 gains the taxonomy table and the provenance rule. The registry
  row's summary ("Show worst-case stack per entry point") is widened in the same
  change. That is the greenfield cutover, made once.

## 8. The c18 probe

c18 asks for an extended c7 probe. It stays a *measurement* that relates to c6 and
c12 and never becomes a bound.

- **Files.** The owner deleted the old probe files, so nothing is restored under
  `Docs/Audits/`. The probe gets a non-audit home, `Tools/Perf/ParkedPayload/`,
  following the `Tools/Perf/<Name>/run.jet` layout of the other perf harnesses:
  - `tasks.jet`: the c7 probe recovered from `3cbcaa71a0` and rewritten in current
    syntax, with its `none`/`heap`/`scratch` modes and its 1,000/10,000 task counts
    unchanged, so the c7 baseline and threshold stay comparable;
  - `parked.jet`: the new payload probe below;
  - `run.jet`: the driver. Its pinning is stated, not inherited: it pins to the CPU
    list named by `JET_CPU_AFFINITY` (the Gauntlet convention,
    `Docs/Spec/Reference/environment.md:200`), records that list in the report, and
    gives each run a 120 s timeout. No machine-specific core list is written down.
  - A small correctness case, `Tests/Cases/FiberLiveness/parked_payload_probe_checksums.case`,
    runs `parked.jet` at a small N on every tier, so the probe keeps compiling and
    its checksums stay right. It asserts no numbers.
- **Modes and counts.**
  - Mode `none`: tasks hold no payload.
  - Mode `payload`: each task fills a fixed local array of P words before the barrier
    (P = 512, i.e. 4 KiB), computes a checksum, waits, then re-reads the array and
    checks the checksum after resume.
  - Task counts: 1,000 and 10,000. Each count runs unbounded and in a bounded
    `#Task(.Group, limit: K, stack: S)` with K = count.
- **Barrier.**
  - Every task signals "parked" on one channel, then receives on its own gate
    channel.
  - The driver waits for every signal, samples, then opens the gates.
- **Samples.** VmSize and RSS from `/proc/self/status` at three points: before
  spawning, with every task parked, and after join. With W3 landed, also the
  `--live` 7-way rows at the all-parked point.
- **Cancel variant.**
  - The same run, but the driver cancels the group at the all-parked point instead of
    opening the gates.
  - Cleanup once per task is verified the way the `Fixtures/Leaks` case does it: all
    N joins report the cancel, and the address space and thread count return within
    the threshold.
  - With W3, the live rows also show parked = 0, and the reserved pool returns to 0
    after close.
- **Report.** A dated results table in a new dated audit file under `Docs/Audits/`.
  Each cell carries a relation:
  - c6: thread stacks × 64 threads vs category 1;
  - c12: exit resets mean the payload is not retained after join;
  - the c7 rows, unchanged.
  Live payload (P × 8 × N, expected Δ RSS) is shown separately from reserved space
  (Δ VmSize) and reusable space (the after-join residue). The report states that the
  numbers are measurements, not bounds.

## 9. Hard guarantees vs measurements: summary

- **Proved, by construction plus the source invariant:** the bounded-group fiber
  stack ceiling (§5.2), and zero per-park heap for waits with at most W sources
  (§6.3; enforced by a guard, §11 C7).
- **Proved statically, conditionally:** child overflow freedom, only once W5 exists.
- **Measured only:** parked high-water, resident pages, foreign residual, and every
  c18 number.

## 10. Gaps → ballots and criteria

Owner ballots: Tower, by the orchestrator. This review files nothing.

- **B1 — refusal rail.**
  - A: a task stop of the opener or spawner on the existing trap-stop rail, with a new
    registered E30xx code. It is joinable as a failure and works like E3012.
  - B: a process stop with exit 70, like `scheduler_first_worker_refused`.
  - C: a fallible group open (a public API change).
  - Recommend A: one mechanism (I8), and the "cleanly" of c19.
- **B2 — unbounded tasks.**
  - A: keep halving and the carrier fallback, counted, reported and spec'd.
  - B: refuse there too, which brings back the LargeStackCap deadlock class.
  - Recommend A.
- **B3 — JETLIVE.** Decides whether the new "storage" section bumps the format
  version. A reader that sees an unknown section fails (`LiveSnapshot.jet:487`).
  Recommend bumping, with a `JETLIVE2` snapshot read by the new CLI refused through
  the existing unknown-format error.
- **B4 — sema contradiction error.** Decides on the `!Mem.Stack(above: N)` vs `stack:`
  error (§5.4): a compile-time sema error (I3) with a new code in the E09xx
  memory-rights range beside E0921, never a runtime stop. Recommend yes.
- **B5 — c19's heap wording.** c19 says "eliminating per-park heap allocation" and
  "supporting `select`/`.Race`". This design keeps heap in two places: one counted
  block per wait above W = 8 sources (§4.5, §6.3), and the World, HostNetPoller and
  ProcessExecutionCollect retained slots (§6.3, C-c). Only the owner may narrow a
  criterion.
  - A: accept the narrowed wording, "zero per-park heap for waits with at most W
    sources; above W, one counted heap block per wait; the three cross-wait
    retainers stay heap and counted". Cost: c19 then promises less than its text.
  - B: keep the full wording, and require a design with no heap at any arity: for
    example, an arena carved from the bounded slot for arms beyond W, and synchronous
    retainers. Cost: the slot formula of §5.2 grows by the arena, every bounded fiber
    pays for it, and the three retainers must be redesigned inside this card.
  - Recommend A, with B's retainer work kept as C-c. Until B5 is answered, c19 cannot
    close on this design (§13).

Criteria to attach to #6980 or the owning cards. This review cannot write them.

- **C-a — I9 frame-check parity.** The O1/O2 check for frames over 32 KiB. Owner card:
  the stack-segment card.
- **C-b — per-group heap.** Release finished children whose handles were dropped, so
  per-group heap is O(K) (§2.6).
- **C-c — retained ParkSlots.** World, HostNetPoller and ProcessExecutionCollect hold
  slots across waits; make them synchronous or keep them counted.
- **C-d — drain poll.** `jet_scheduler_drain` polls 5000×1 ms.
- **C-e — subtree ceiling.** A "child reaches no spawn" static fact, which would let
  the ceiling cover the whole subtree (§4.9).
- **C-f — c18 probe home.** The PlaceDefault review's links to `tasks.jet`, `run.sh`
  and `run-p400.log` stay historic. The probe lives in `Tools/Perf/ParkedPayload/`
  (§8), and W4 records that location in its results audit.

## 11. Binding cutover list

Each item lands in the same change as its feature. Old forms are deleted, not kept
alongside.

| ID | Change |
|---|---|
| C1 | `fiber_space_take_fit` and the `fiber_new` `mmap` halving never run for bounded fibers. In unbounded fibers they increment the category-6 counters. The "4 KiB" comment is corrected. |
| C2 | Bounded jobs carry their fiber. The `SCHEDULER_CARRIER_INLINE` path and `task_run_joined`'s no-fiber return are unreachable for them, and count category 1 for everything else. |
| C3 | Bounded fibers are armed with room 0 and no spare on every take. |
| C4 | The group reservation is taken at stack-set time and returned at close. Refusal uses the B1 rail, with a code registered in `Compiler/Prelude/Diagnostics.jet`, what/why/fix text, and a UI snapshot. |
| C5 | Every per-park allocation in §2.4 that §6.3 marks "frame" is deleted. `channel_wait_new` and `scheduler_cancel_waiter_register`'s `jet_rt_alloc` disappear from the park path. |
| C6 | Wait-kind texts on the park path become static. The `jet_rt_string_drop(kind)` calls on those paths are deleted. The generated `scheduler_msg_*` entries that are used only as kinds are removed from `Tools/Agent/RuntimeGenerators.jet` and regenerated. |
| C7 | A guard (`Tests/Guards/`, a Jet file) that fails if any function reachable from `scheduler_yield_policy`/`sync_park` in the runtime calls `jet_rt_alloc`, except the named fallback functions. This is the deterministic structural check for "zero per-park heap". |
| C8 | The `task_selection` spin loop is deleted and replaced by the multi-source park. |
| C9 | `jet inspect memory`: the static "Task groups" section and the live 7-way rows; the JSON fields `storage` and `groups`; the summary in `CLICommands.jet:188`; `spec.md` 3544-3556 and 6000-6030 (the fallbacks and the bounded semantics); `Docs/Spec/diagnostics.md` if a new runtime code needs a row there. |
| C10 | `Tools/Perf/ParkedPayload/` holds `tasks.jet` (the c7 probe in current syntax), `parked.jet` and the `run.jet` driver, plus the correctness case `FiberLiveness/parked_payload_probe_checksums.case`. Nothing is restored under `Docs/Audits/`. |
| C11 | Cases: new cases under `Tests/Cases/FiberLiveness/` (§12). Every existing FiberLiveness and TaskgroupStack case stays green unchanged, and `TaskgroupStack/Fixtures/Stack/deep.jet` keeps passing. Its 400,000-deep recursion is about 25 MiB, inside its 512 MiB slot, with no segments needed; W1 verifies this. |

## 12. Worker briefs (strictly disjoint, at most 3 concurrent)

The orchestrator owns the one dev build per phase, under the `mkdir` lock:
`jet build --profile dev Compiler -- --rebuild-core`. Workers make no builds, run no
unfiltered suites, and work in one shared worktree. They own files exclusively within
a phase. A file changes owner only between phases.

### Phase A (after B1, B2 and B3)

**W0 — frame-slot intrinsic (JetIR).**
- Paths:
  - `Compiler/JetIR/Source/BuildLibrary.jet`: the shape enum and the intrinsic table
    rows near the `.StaticText` shape;
  - `Compiler/JetIR/Source/BuildExpr.jet`: the out-slot helpers next to `ir_out_slot`;
  - the RuntimeLower lowering for the new shape, in the file that lowers `.StaticText`.
- Deliver: the runtime-only shape; the frame bytes counted by `X64Stack`; the
  unknown-name diagnostic for user code.
- Verify:
  - `jet check --keep-going Compiler/JetIR`;
  - after the phase build, a runtime unit case where a function's frame slot address
    lies between the current SP and the frame top, at O0, O1 and O2;
  - `jet inspect memory` on a fixture shows the frame growth.

**W1 — bounded storage (runtime).**
- Paths:
  - `Compiler/JetRuntime/Source/Fiber.jet` (434-609: class, prepare, space, new; plus
    counters);
  - `Compiler/JetRuntime/Source/TaskGroup.jet` (1-60 record and stack set; 164-214
    admission holds the fiber);
  - `Compiler/JetRuntime/Source/Task.jet` (594-620);
  - `Compiler/JetRuntime/Source/StackSegment.jet` (the arming entry);
  - `Compiler/JetRuntime/Source/Thread.jet` (comments 530-571 only);
  - `Compiler/JetRuntime/Source/Scheduler.jet` (2440-2520: carrier inline and fiber
    stats; this phase only);
  - `Compiler/Prelude/Diagnostics.jet` (the B1 code);
  - its UI snapshot;
  - `Compiler/JetIR/Source/Build.jet` (5054: the frame-check parity commit, C-a);
  - `X64Patch.jet`, read only, as the rule to copy.
- Deliver: C1-C4 and C-a.
- New cases in `Tests/Cases/FiberLiveness/`, one per claim, at `jet run`, O0, O1
  and O2:
  - a bounded group under `RLIMIT_AS` refuses cleanly with the code and never
    shrinks: the fixture prints the granted slot via `jet inspect memory --live`
    after W3, or via the test-only fiber stats before;
  - a bounded child recursing past S stops with E3012 and does not grow;
  - bounded jobs never run inline;
  - an unbounded halving is counted.
- Verify: `jet check --keep-going`; after the build,
  `jet test Compiler --profile cases --filter FiberLiveness/` and
  `jet test Compiler --profile cases --filter TaskgroupStack/`.

Every filter in §12 names a real `Tests/Cases` directory or case prefix
(24 FiberLiveness, 4 TaskgroupStack, 2 Channels and 5 LiveInspect cases, and the 3
`BuildEntry/inspect_memory_*` cases, at `743ace5c7a0`). Each worker report states
the number of cases each filter matched; a filter that matched zero cases is a failed
verification, not a pass.

**W3 — reporting.**
- Paths:
  - `Compiler/JetCLI/Source/CLI/InspectMemory.jet` (whole file);
  - `Compiler/JetCLI/Source/CLI/LiveReport.jet` (the memory plane);
  - `Compiler/JetCLI/Source/CLI/Inspect.jet` (around 238, the live route);
  - `Compiler/JetFoundation/Source/Devtools/LiveSnapshot.jet` (the storage section);
  - `Compiler/JetRuntime/Source/ObserveLive.jet` (the section writer and the TCB
    walk);
  - `Compiler/JetFoundation/Source/Registry/CLICommands.jet:188`;
  - `Docs/Spec/spec.md` 3544-3556.
- It reads W1's counters through accessor functions whose names are agreed before the
  phase starts. W1 adds them in `Fiber.jet`; W3 only calls them.
- Deliver: C9, without the 6000-6030 text.
- UI snapshots for the static text and JSON output, and for the live text and JSON
  output.
- Verify: `jet check --keep-going`;
  `jet test Compiler --profile cases --filter BuildEntry/inspect_memory`;
  `jet test Compiler --profile cases --filter LiveInspect/`;
  `jet test Tests/Guards --filter census`.

### Phase B (after Phase A lands, B4 and B5)

**W2 — frame waiters.**
- Paths:
  - `Compiler/JetRuntime/Source/Sync.jet` (530-549, plus the retain sentinel);
  - `Compiler/JetRuntime/Source/Channel.jet` (377-560 lists and receive; 604-674
    send; 851-910 reserve; 1037-1173 select and text);
  - `Compiler/JetRuntime/Source/Scheduler.jet` (930-1260 cancel waiter and yield
    policy; 2595-2640 timer nodes; 2790-2860 sleep and yield);
  - `Compiler/JetRuntime/Source/WaitCycle.jet` (56-154);
  - `Compiler/JetRuntime/Source/SchedulerMessages.jet`;
  - `Tools/Agent/RuntimeGenerators.jet` (C6);
  - `Compiler/JetRuntime/Source/TaskGroup.jet` (164-214 admission node; 369-430
    selection; this phase only);
  - `Compiler/JetRuntime/Source/Task.jet` (649-682 join kind, plus the completion list);
  - the new guard file `Tests/Guards/park_path_alloc.jet` (C7).
- Deliver: C5-C8. It audits §6.1 for every `sync_park_wake` caller and lists any
  exception in the commit body.
- New case for §6.1(c):
  `Tests/Cases/FiberLiveness/cancelled_frame_waiter_unlinks_before_reclaim.case`, at
  `jet run`, O0, O1 and O2. It parks tasks on frame waiters in a `select` and in group
  admission, then leaves each frame by every non-return exit: cancel-unwind, the B1
  refusal task-stop while the admission node is linked, and a `#Defer` cleanup. It
  asserts that every waiter list is empty afterwards and, under `--checked-alloc`,
  that no use-after-free occurs.
- Verify:
  - `jet check --keep-going`;
  - after the build: `jet test Compiler --profile cases --filter FiberLiveness/`,
    `jet test Compiler --profile cases --filter Channels/` (the select and channel
    cases), `jet test Compiler --profile cases --filter TaskgroupStack/`;
  - `jet test Tests/Guards`;
  - a checked-alloc run of `hundred_thousand_parked_tasks_all_complete.case`'s
    fixture shows zero park-path allocations (`jet test --checked-alloc`);
  - `jet perf run --lens alloc` on a channel ping-pong program and on a second,
    different program (a select fan-in), recorded per the strict performance gate.

**W4 — c18 probe.**
- Paths: `Tools/Perf/ParkedPayload/` (`tasks.jet`, `parked.jet`, `run.jet`),
  `Tests/Cases/FiberLiveness/parked_payload_probe_checksums.case`, and a new dated
  results audit. Nothing under `Docs/Audits/PlaceDefault20261121/`.
- Deliver: C10 and C-f.
- Verify: `jet check Tools/Perf/ParkedPayload`;
  `jet test Compiler --profile cases --filter FiberLiveness/parked_payload_probe`
  (one match); then one run of `jet Tools/Perf/ParkedPayload/run.jet` as the only
  heavy job, under the lock.

**W6 — sema contradiction and spec.**
- Only if B4 = yes.
- Paths:
  - the sema file that checks `#Task(.Group …)` arguments (it consumes
    `JetSema/Source/Sema/Tree.jet:230`);
  - `Compiler/Prelude/Diagnostics.jet` (the new code; Phase B owner);
  - its UI snapshot;
  - `Docs/Spec/spec.md` 6000-6030 (bounded semantics, both fallbacks, the slot
    formula).
- Verify: `jet check --keep-going`;
  `jet test Compiler --profile cases --filter TaskgroupStack/`;
  `jet test Tests/Guards --filter census`.

**W5 — runtime frame table.** This makes the overflow freedom of §5.4 provable.
- Paths: the runtime build step that already calls `ir_x64_stack_bounds`, and the
  consumer in `InspectMemory.jet` (owned by W3 in Phase A; it moves to W5 in a later
  phase).
- Separable: c19's storage ceiling closes without it. The report must say "unproved"
  until it lands.

## 13. Close gate (c18 + c19)

1. The feature proof: every case in §12, on every tier it names.
2. The C7 guard.
3. UI snapshots for the new codes and reports.
4. A repo-wide `jet check --keep-going` and `jet test Tests/Guards` on the
   batch compiler, with zero new failures against the last full-suite baseline.
5. `jet Tools/Agent/LaneCheck.jet --personal-info`.
6. The perf records from W2 on two programs.

c19 closes only when its whole text is proved, as worded after ballot B5: the hard
ceiling (§5.2 theorem plus its cases), the absence of shrinking and fallback in
bounded groups, frame waiters including select and `.Race`, and all seven categories
printed with their provenance. If the owner picks B5-A, the heap clause is proved in
its narrowed form (zero heap for waits with at most W sources, counted fallback
above); if B5-B, it is proved at every arity. Before B5 is answered, c19 does not
close.
c18 closes on the W4 audit, with the c7 rows unchanged.
