# Design review: wait-cycle blind spots and effect-row busy-wait lint (#6926 c23)

Date: 2026-12-14. Scope: Tower card #6926 (`c0dbs1yh`, epoch G4, "Channels and streams…"),
criterion 23 only: *close `WaitCycle.jet` blind spots (read permits, full-channel send, `select`,
`Condition` reacquire, `#Transact` commit) and replace the hardcoded blocking-call name list in
`SharedAccess.jet` with effect-row (`Time.Wait`) checking.* c23 is `open` and has **no proof
command**. Evidence base: `dev` at `743ace5c7a0`, read-only. Nothing was built, run or measured
for this review.

This version includes the findings of an adversarial review of the first draft: two
blockers (a use-after-free on a stopping commit, and false deadlocks on a full channel's send),
eight major findings and fourteen minor ones. Each one is resolved in the section it affects.

## 1. What exists (read this session)

**Runtime detector** (`Compiler/JetRuntime/Source/WaitCycle.jet`, 452 lines). A task about to
park with no deadline and no shield *notes* `(kind, target)` on its control (`waitKind160`,
`waitTarget168`). The note becomes *armed* (`waitArmed176`) under the scheduler root's
`waitLock264`. Arming walks the holders, starting from the arming task. If the walk reaches only
armed tasks, and it also reached each of their holders, the arming task delivers one record
(`waitCycle184`) to every member, and each member stops with E3006.

There are four kinds, resolved by `wait_cycle_holder`/`wait_cycle_follow`:

- JOIN names the joined task.
- EDIT and READ name only the Shared writer word (`Shared.jet` Cell104 `writer32`).
- RECEIVE uses the sender ledger (`Channel.jet` `channel_senders`, State176 `ledger168`).

The file header lists the blind spots itself: "Read permits and writers queued ahead name none
… a transaction's commit, a Condition's reacquisition, a full channel's send or a select, which
never arm". `Docs/Spec/spec.md` §Deadlock stance (lines 6178-6222) states these limits as
current behavior, with one exception: its list (6218-6220) does not mention the `#Transact` commit.

| Blind spot | Cause (file:line) |
|---|---|
| Read permits | `readers24` is a bare count with no identity. `wait_cycle_holder` returns 0 when `writer <= 1` (WaitCycle.jet:127-131), so an edit blocked by readers ends the walk. |
| Writers queued ahead | A read blocked only by `writers-waiting40` (Shared.jet:189) also finds no holder. |
| Full-channel send | `jet_rt_native_sender_send` and `channel_reserve_send` park (Channel.jet:656, :898) with no `wait_cycle_note`. There is no receiver ledger: `receiver_clone`/`_drop` (:729/:765) only count. |
| `select` | `jet_rt_native_select_wait` parks via `scheduler_yield(…, -1)` (Channel.jet:1130) with no note. It parks unbounded even with timer arms, because timers wake the park slot. |
| `Condition` reacquire | `condition_reacquire` (Condition.jet:98-123) and `jet_rt_shared_guard_reacquire_and_refresh` (Shared.jet:1052-1094) are private permit loops that never arm. Together with `shared_acquire_wait` (Shared.jet:167) there are **three permit-wait loops, and only one of them arms**. |
| `#Transact` commit | `jet_rt_native_stm_commit` takes edit permits with the unchecked `shared_acquire` (SharedTransactions.jet:257), and so do the body's read permits (:149 in `read_txn`, :163 in `edit_txn`). The process-wide gate `stm_gate_enter` (:32-41) waits on a raw condition with `-1`, keyed by TCB, not by task control. |

**Lint** (`Compiler/JetSema/Source/Sema/SharedAccess.jet:908-1063`). L0207 (`Jet.SharedBusyWait`)
runs on the *parsed* loop, before checking (`Statements.jet:1100`, `:1154`). A loop counts as
waiting when the last name segment of any call is in `sema_shared_access_is_blocking_name`
(:1061): `join read read_line receive recv sleep sleep_until wait yield_now`. Reading the code
shows these defects:

- False negative: `parts.join(",")`, or any user method named `read` or `wait`, silences the lint.
- False positives: the lint fires on a user helper `pause()` that calls `time.sleep`. It also
  fires on a bounded `tx.send(v)` and on a `select`, although sema already gives send
  `Time.Wait` (`Calls/Concurrency.jet:322-323`).

**Reusable mechanism already in the effect phase.**

- `sema_effect_region_inferred` (`Effects/Checks.jet:11900`) computes the effects a span reaches:
  its own sites, the solved rows of its callees, and the maximal set when a call is unknown.
- `sema_effect_check_transact_calls` (:11936) runs per-span checks over
  `SemaEffectBodyFacts.transact_spans`.
- L0508 is already a lint emitted from the solved effect phase (:11834).
- `TEffectSpan` (`JetFoundation/Source/Facts/Declarations.jet:4`) already carries provenance bits
  (`held`, `storage`, `in_unsafe`).

## 2. Strongest existing solutions (sources)

- **Go `checkdead`** (`runtime/proc.go`): a global "all goroutines asleep" check. It is cheap
  but all-or-nothing, and it finds no partial cycles. Jet's per-cycle walk is already stronger,
  so keep it.
- **Java `ThreadMXBean.findDeadlockedThreads`** (javadoc, `java.lang.management.ThreadMXBean`):
  "cycles of threads that are in deadlock waiting to acquire object monitors or ownable
  synchronizers". An ownable synchronizer has an *exclusive* owner
  (`java.util.concurrent.locks.AbstractOwnableSynchronizer`). That covers a
  `ReentrantReadWriteLock` write holder, but **not read holders**, so Java does not find a cycle
  through read permits. The lock does count read holds per thread (`firstReader`,
  `cachedHoldCounter`, `ThreadLocalHoldCounter`), but only to answer `getReadHoldCount`. That
  bounded per-thread record is the precedent for the per-task slots below. Using it for detection
  goes beyond Java.
- **parking_lot `deadlock_detection`** (Rust): records resources per thread at acquire and builds
  the graph only on demand. The hot path is a thread-local push, which is the same cost shape
  proposed here.
- **GHC `BlockedIndefinitelyOnMVar`/`…OnSTM`**: GC reachability finds blocked threads that no
  live thread can wake. Jet has no tracing GC, so its analog is ledger accounting
  (`channel_senders`).
- **Effect-based lint**: Koka and Eff rows answer "does this region reach E", as
  `sema_effect_region_inferred` already does for `#FX` regions.

## 3. Design (verdict per blind spot)

### 3.1 One permit-wait loop (I8 root fix)

Merge the three loops into `shared_acquire_wait` and give it one `interrupt` mode:

- `NONE`: callback doors, guards and the transaction acquires of §3.5 (today's behavior).
- `CONDITION`: Condition reacquire. It gives up on `condition_interrupted` (Condition.jet:92-95):
  the task was canceled and is not shielded, or its context deadline has expired.
- `CONDITION_FLAG`: guard reacquire. It gives up on `CONDITION` or on the guard's `cancel_flag`.

With the merge, Condition reacquire and guard reacquire arm by construction. Delete
`condition_reacquire` and the private guard-reacquire loop. Callers keep their work after the
acquire, such as the guard refresh at Shared.jet:1080-1082.

**Arming rule, deadline-bounded waits excluded.** The loop arms only when the existing gate
holds: `checked`, `deadline_ns < 0` and `!scheduler_shielded()` (Shared.jet:186). For the two
reacquire modes it also requires `!jet_ctx_deadline_present()`. A context deadline bounds the
reacquire through `condition_interrupted`, so the wait is deadline-bounded, and deadline-bounded
waits are a non-goal (§5). Every exit (grant, interrupt, delivery, deadline) leaves an armed wait
through `wait_cycle_leave` before it returns.

**Record/replay and TestSchedule policy: reacquire is not a sync event, as today.** The current
loop calls `replay_log` (Shared.jet:176, :198, :211, :226) and `schedule_block` (:236). Under
`--record`, `replay_log` appends an event (RecordReplay.jet:423-437). Under replay, only
`replay_take` consumes turns (:351-403), and neither reacquire path takes a ticket. If the
merged loop logged reacquires, a recorded Condition program would diverge or stall on replay.
In both reacquire modes the loop therefore calls neither `replay_log` nor `schedule_block`, and
no caller takes a turn for them, so recordings stay byte-identical to today. The sole fast path
and the spin stay available in every mode; neither changes behavior. Recording reacquires as
sync events, with a take and a give around them, would be a separate replay-fidelity change
outside c23.

**Required ordering invariant: armed implies truly blocked.** Today the loop can take a permit
while still armed, then release the mutex, then leave (Shared.jet:190-200). That is harmless now
only because `wait_cycle_follow` refuses `holder == member` and READ never names readers. Under
the new holder rules the same window produces **false deadlocks**: an armed reader that has just
taken its permit is followed through `writers-waiting40` back to the queued writer. So the loop
must:

- **Leave before grant.** When the permit is available but the task is armed, unlock the cell
  mutex, call `wait_cycle_leave`, and check `wait_cycle_delivered` (delivered means stop). Then
  lock the mutex again and re-check. Take a permit only while unarmed. The cell mutex is always
  dropped before the wait lock is taken (WaitCycle.jet:13-14 lock order).
- **Re-walk on a notified wake.** When `sync_cond_wait` returns true and the permit is still
  unavailable, drop the cell mutex and walk again. A release by an unarmed holder can shrink the
  holder set into a cycle that nobody arms. This mirrors the sender-drop wake
  (Channel.jet:749-756). `sync_cond_wait` returns true for any result except a timeout (`-110`),
  so EAGAIN and spurious wakes also re-walk. That over-approximates harmlessly: an extra walk
  finds nothing new. Never re-walk on the 10 ms timeout.

### 3.2 Read permits and queued writers

**Per-task read record.** Grow Control from 232 to 296 bytes (`SCHEDULER_CONTROL_BYTES` and the
Control layout comment in Scheduler.jet:3-9). The new fields are `readCount232`,
`readUntracked240`, `readSlots248` (4 cell words, bytes 248-279), and `armedNext280` and
`armedPrev288`, an intrusive list of armed controls. The list head cannot use `spare272`, which
is **in use** for carrier records (Scheduler.jet:1521). Instead, grow `SCHEDULER_ROOT_BYTES` from
296 to 304 and use `armedHead296`, updating the Scheduler296 comments at Scheduler.jet:1266 and
:2124 to Scheduler304.

Push fills a free slot, or increments `readUntracked` when all 4 slots are full. Pop removes one
matching slot (swap-last) or decrements `readUntracked`. Every `readers24 ±1` site goes through
`shared_reader_enter`/`_leave`. Today those sites are Shared.jet:163, :196, :272 and :1079; grep
the cell code for `+ I64{24}` to find them all. Read permits of confined Cells
(Shared.jet:650, :680) are never tracked: no other task can wait on them.

**Read-slot owner (pop on the acquiring control).** Pushes and pops are plain stores, because
only the owning thread touches its record. A pop must not assume the current control is the
pusher. `jet_rt_transaction_hook_enter` runs `#Defer` bodies under a fresh root control
(SharedTransactions.jet:313-321). A guard released there would pop on the wrong control and leave
a stale slot naming the cell on the original task. If that task later armed, the stale slot
would count toward `readers24` while the real reader was still running: a false cycle. So:

- The Shared guard grows from Guard40 to Guard48 (Shared.jet:966 comment, the 40-byte
  allocation at :972 and every matching free). Its new word, `reader40`, holds the control whose
  record took the read permit. It is 0 for an edit guard, a confined Cell, or a holder outside
  any task.
- Guard release and suspension pop on `reader40`, and reacquire stores the reacquiring control
  there. The guard does not outlive the task that made it (it is thread-confined,
  Shared.jet:12-14), so `reader40` needs no reference count.
- Door and transaction read permits (Shared.jet doors; SharedTransactions.jet:149-151,
  :163-165) are acquired and released inside one runtime call on one control, so they pop on the
  current control.

A per-cell untracked-reader count was rejected as the alternative. Cell104 is full through
`replay id96`, and growing every Shared costs peak memory on every cell. A guard is transient.

**Holder rules** (under the wait lock, then the cell mutex):

| Wait and cell state | Holders | Cycle condition |
|---|---|---|
| EDIT, writer > 1 | the writer | as today |
| EDIT, writer 0, readers > 0 | every *armed* control whose slots name the cell | their slot count equals `readers24`; otherwise some reader is unarmed or untracked, so no cycle |
| READ, writer 0, `writers-waiting40` > 0 | every armed control noted EDIT on the cell | the count equals `writers-waiting40`; unchecked waiters (runtime holds, deadline-bounded guards) make it unequal, so no cycle |

The walk scans the armed list (O(armed)), never `liveTasks`. The records of armed tasks are
stable under the wait lock: an armed task is parked, and by §3.1 it acquires nothing.

**Self-hold.** Once §3.1 holds, a holder set that contains the member itself is a real cycle of
one: a read-then-edit upgrade, or a recursive edit. This matches the existing receive "cycle of
one" (WaitCycleTests.jet). Today such a wait hangs forever, polling every 10 ms. Drop the
`holder != member` refusal in `wait_cycle_follow` **for EDIT and READ only**. JOIN keeps it.

### 3.3 Full-channel send

Add a receiver ledger `ledgerRecv176`. The channel state grows from State176 to State184
(`CHANNEL_BYTES`, the `ChannelStateLayout` `#Layout(c)` struct at Channel.jet:13-36 gains
`ledger_recv`, and the Channel.jet:1-7 and :130 header comments change). The new ledger mirrors
the sender ledger's make, clone, drop, pass and take, with its own 32-byte
`ChannelLedgerLayout` allocation (Channel.jet:72).

Control's `leaky208` becomes a bitset: 1 = a Sender was left uncounted, 2 = a Receiver was. The
module flag `channel_senders_escaped` (Channel.jet:141) becomes the bitset
`channel_endpoints_escaped`. Each direction stays precise: an escaped Receiver hides only send
cycles, and an escaped Sender hides only receive cycles. `channel_holder_named`
(Channel.jet:300-302) tests the bit for its direction. Update the `leaky208` note in the
Scheduler.jet Control comment.

A parking send or reservation notes `WAIT_CYCLE_SEND` on the channel. Its holders are the
receiver ledger, and only while the channel is open, plain (`kind104` = 0), bounded,
**`len >= bound`, and `reservations80 == 0`**. The reservation clause is required:
`channel_reservation_drop` (Channel.jet:911-926) decrements `reserved` and wakes a sender. A
running, unarmed reservation holder can therefore unblock the sender, and that holder is in
neither ledger. This is the rule `channel_senders` already applies to receive (Channel.jet:317).
A full channel whose room is held by a reservation reports no cycle, even when the reservation
holder is itself armed. That missed cycle fails quiet and is listed as a limit.

A receiver drop that ends a task's ledger row while other receivers remain wakes blocked
senders, so they re-arm. This is the twin of Channel.jet:749-756.

**Capacity.** Jet has no zero-capacity (rendezvous) channel. A capacity below 1 is E0395
(`Jet.InvalidChannelCapacity`, Diagnostics.jet:23230-23246) at compile time, and a panic at run
time. The clamp at Channel.jet:591 is defensive only. Every bounded channel therefore has
`bound >= 1`, and the rule needs no special case.

**Send result.** A send stopped by E3006 keeps its value with the caller, as every failed send
does (Channel.jet:601-603). c21 on the same card changes send-error semantics. W2 reads c21's
current text and makes the E3006 stop of a blocked send agree with it (§6 G5).

### 3.4 `select`

Note `WAIT_CYCLE_SELECT` **only when `timer_count == 0`**, since timer arms bound the wait. The
target is a 16-byte record `{count0, receivers8}` that lives until the note clears. The holders
are the union of the sender holders of every *open* channel, with names de-duplicated across
channels. A closed, empty channel contributes nothing. An open channel with an unknown ledger
means no cycle. Sender-drop wakes already reach select nodes, because a select registers as a
receive waiter (Channel.jet:1097).

### 3.5 `#Transact`

**Commit (SharedTransactions.jet:257): the IR moves the state out before the call (I1).**
`ir_runtime` (Build.jet:4703-4708) emits `ir_stop_check` directly after any route whose stops
receipt says it can stop. Once commit can deliver a wait-cycle stop, that receipt says so. At
that point the Stm slot is still live: the commit's "the scope-end drop sees null" store at
BuildTransact.jet:58-59 comes after the call, and the transaction frame is still on
`b.transactions`. The stop edge (`ir_stop_return` → `ir_unwind_scopes_to` →
BuildDefer.jet:1152-1154) would then `Drop` the slot. That runs `jet_rt_native_stm_rollback` on
a state the commit has already freed, a double free.

The `exhausted` path has the same latent bug today: `stm_finish` runs, then
`shared_revision_stop()` (SharedTransactions.jet:309-310).

The fix is one change at the single commit site:

- BuildTransact.jet copies the Stm slot into a temporary, stores 0 into the slot, and then calls
  `jet_rt_native_stm_commit(temporary)`. The post-call `Const` at :58-59 is deleted.
- The commit consumes the state on every path: success, revision exhaustion, and a delivered
  wait-cycle stop.
- The automatic stop check then unwinds with a null slot. The scope-end `Drop` runs no rollback.
  The frame is still on `b.transactions`, so the scope unwinds as Err:
  `#Defer(.Err, scope: .Transact)` runs and `.Ok` does not.

The alternative was a stopping commit that leaves the state for the rollback drop. It was
rejected because commit has already popped the state and swapped its parts out
(SharedTransactions.jet:244-245), so rollback would see a half-consumed state.

**Commit acquire.** Use `shared_acquire_checked` in mode `NONE`. On false (delivered), release
the permits already taken. No clone exists yet, because the acquire loop (:255-259) runs before
preparation (:260-287). Then `stm_parts_drop(parts)`, `stm_finish(state)`, and return.
`shared_acquire_wait` has already called `wait_cycle_stop` (Shared.jet:215-216).

**Body acquires.** `read_txn` (:149) and the read permit inside `edit_txn` (:163) use the checked
acquire too. On a stop, `jet_rt_native_shared_read_txn` leaves `out` unwritten, invokes nothing
and drops nothing. `jet_rt_native_shared_edit_txn` returns before it writes the part's
staged/live/hook words (:171-176) or `out`. The part stays on the state, and the rollback drop
frees it.

**Gate.**

- Add `ownerControl32` to the stm Root: Root32 grows to Root40. Update the comment at
  SharedTransactions.jet:2 and the 32-byte `jet_rt_alloc`/`thread_zero` at :19 and :21.
- The owner is retained like `wait_cycle_writer`, and released *outside* the `stm_root` mutex,
  as `wait_cycle_writer_drop` does (Shared.jet:278), because the last reference frees the
  control.
- A gate waiter notes `WAIT_CYCLE_GATE` with target `stm_root`. Its holder is the owner
  control, and its wake is notify-all on `stm_root + 24`. The `-1` wait loop at :35-37 checks
  `wait_cycle_delivered` after every wake.
- This closes a real cycle that hangs today with both waits unarmed: A holds `guard_edit(X)` and
  enters `#Transact` while B, inside its transaction body, reads X.

**Begin.** No IR change is needed. `ir_runtime` adds the stop check after `jet_rt_native_stm_begin`
(BuildTransact.jet:38) once the computed stops receipt (BuildLibrary.jet `ir_stop_exports`)
shows that begin can stop, and the gate wait makes it able to. The runtime contract for a
stopping begin:

- `stm_gate_enter` reports the delivery.
- `jet_rt_native_stm_begin` returns 0 before it allocates the state (:85). The gate depth was
  never incremented, the owner was never set, and the gate is not half-entered.
- The stop check runs before `ir_bind_local` (:40) and before `b.transactions.push` (:50), so
  the stop edge sees no Stm binding and no transaction frame.
- The case asserts that a begin stop runs no `#Defer` of that transaction's body.

### 3.6 Per-kind dispatch in WaitCycle.jet

`wait_cycle_holder`, `wait_cycle_wake` and `wait_cycle_line` currently assume a Shared layout
(mutex +8, cond +16) for every non-park kind. Replace that with explicit per-kind dispatch:

- JOIN, RECEIVE, SEND and SELECT wake the park slot.
- EDIT and READ use the Shared cond.
- GATE uses the stm root cond.

New constants: `WAIT_CYCLE_SEND: 5`, `WAIT_CYCLE_SELECT: 6`, `WAIT_CYCLE_GATE: 7`. Fix the
WaitCycle.jet:43 comment: it says "Scheduler272", but the root is Scheduler296 today and
Scheduler304 after §3.2.

**Report lines.** E3006 keeps its code and meaning (I4: a deadlock cycle). Existing lines are
unchanged. The `task N (fn)` prefix and the trailing `file:line` keep their form. New lines,
with their singular or plural forms:

- `task 2  waits to edit a Shared value task 3 and task 4 read` (`task 3 reads`)
- `task 2  waits to read a Shared value task 5 waits to edit` (`task 5 and task 6 wait to edit`)
- `task 2  waits to send on a full channel only task 3 receives from` (`… receive from`)
- `task 2  waits in a select on channels only task 3 sends on` (`… send on`)
- `task 2  waits to start a transaction task 3 is running`

Commit, Condition reacquire and guard reacquire are EDIT or READ waits and print those lines.

**E3006 text and snapshot (I4).** The registered `why` (Compiler/Prelude/Diagnostics.jet:10063-10064)
lists only join, edit and receive waits. The `fix` (:10067-10068) offers "a `select` with another
way out", and a receive-only select in a cycle now stops. Both lines appear verbatim in
`Tests/UI/runtime_e3006.stderr:4-5`. The new text:

- **why:** "Each task of the cycle waits for the next one: to join it, to read or edit a Shared
  value it holds or is waiting to edit, to start a transaction it is running, to send on a full
  channel only it receives from, or to receive, alone or in a `select`, from a channel only it
  sends on. The main task is one of them, so the program could never finish. The `-->` line is
  where the main task waits; each line below names a task, what it waits for and where."
- **fix:** "Break the cycle: send before you receive, release a Shared value before you wait for
  another task, join a task only after the values it waits for are sent, or give one wait a
  deadline or an `after` arm."

Regenerate `Tests/UI/runtime_e3006.stderr` from a real run. `meaning`, `what` and
`safety_reason` stay. No docs page carries this text. The dated diagnostic-safety audits that
quote E3006 rows stay as written.

### 3.7 L0207 on effect rows

**Recording.** At the two Statements.jet sites, record a candidate instead of emitting it: the
loop span, the poll span, the body span, and the optional Condition `TextEdit`. The edit is
computed here because it needs `scopes`. Candidates live on `SemaCheckContext`
(`Compiler/JetSema/Source/Sema/Scopes.jet:1022`) beside `module_writes` (:1184), which already
carries body-check facts into the effect row. If the solved phase reads them from facts and not
from the context, they also go on `TEffectFacts` (Declarations.jet:43). Candidates in lambda and
task bodies attach to the node that owns that body.

**Emitting: exact `Time.Wait` only.** The solved effect phase emits L0207 for a candidate unless
the body's region reaches the `Time.Wait` leaf itself, using the `sema_effect_region_inferred`
shape. A row that reaches only the `Time` root does **not** count. Family-aware coverage would
silence the most common spin, `loop !flag.done { if instant() >= deadline { break } }`, because
`instant()` (Core/Time/Time.jet:4950), `now()` (:4918), `now_utc()` (:4902) and `elapsed`
(:674, :3043) are all `-[Time]>`. `Time.Wait` is the only Time leaf
(Compiler/JetFoundation/Data/Syntax/EffectsSurface.jet:34-38).

EffectsSurface.jet classes monotonic clock reads as `Time.Wait`. The lint therefore reads a
callee's *declared* row when it has one (`instant`'s `-[Time]>`), never the sites inferred in the
callee's body. The `instant()` warn fixture proves this. A maximal call (unknown, or through a
function value) counts as waiting, because the lint must fail quiet.

**Row corrections that go with it.**

- `sleep_until` (Time.jet:4960) narrows from `-[Time]>` to `-[Time.Wait]>`: it waits and reads
  the monotonic clock. If the row check rejects its call to the private `civil_monotonic_ns`
  (:4933), that helper narrows to `-[Time.Wait]>` too, because it is a monotonic read. `instant`
  and the Stopwatch reads keep `-[Time]>`. Narrowing removes only the wall-clock root, so every
  caller that allows `Time` still allows it. Update the signature row at
  `Docs/Spec/Reference/core-library.md:3923` (the generated signature block).
- **A blocking `select` records `Time.Wait`.** Today receive arms record no effect, and only
  `after` arms record `Time` (`Compiler/JetSema/Source/Sema/Ownership/TaskGroups.jet:1683`,
  `sema_taskgroup_note_time_effect`). Without this change, a loop whose only wait is a
  receive-only `select` would newly warn. A select with no `else` records `Time.Wait` at the
  table's span, as `receive` does (`Calls/Concurrency.jet:667`). A select with `else` never
  parks and records nothing new. Because `Time.Wait` is a deny-only leaf, only bodies under a
  cap that forbids it can newly fail. The batch's repo-wide `jet check --keep-going` finds them,
  and each one is fixed in the same batch.

**Lock exclusion is required.** Every non-scalar Shared protocol access records `Time.Wait`
(SharedAccess.jet:180-196). Without an exclusion, a body like `n: flag.ticks` would silence the
most common busy loop, a regression from today. So *direct* `Time.Wait` sites in the body that
come from a Shared protocol lock do not count. Mark them with `lock: Bool{false}` on
`TEffectSpan`; the lock sites are Calls/Methods.jet:232 and :1514, Calls/SharedOwner.jet:67
and Calls/ReactiveHandles.jet:385. `SharedGuard.wait` (Memory.jet:681) is a real wait and stays
unmarked. The solved rows of callees count in full. The resulting transitive false negative is
accepted, because lints fail quiet.

Delete `sema_shared_access_note_blocking_call` and `sema_shared_access_is_blocking_name` outright
(greenfield). Behavior changes to state in the fixtures:

- A loop whose only "wait" is `file.read_line()` (`-[FS.Read]>`) now warns, because it does not
  wait on another task.
- A loop that polls Shared state between calls declared with the `Time` root, such as the HTTP
  or TLS clients (§4.9), now warns.

## 4. Attacks on this design

1. *Hot-path and memory cost of tracking.* Every read permit, including the `sync_sole` fast
   path, gains a task-local push and pop: no atomic and no shared cache line, but a nonzero cost
   on Shared-read-heavy cells. Memory grows too:
   - every task control by 64 bytes (232 → 296);
   - every Shared guard by 8 bytes (40 → 48);
   - every channel by 8 bytes of state (176 → 184), plus one 32-byte receiver-ledger header and
     its rows.

   **Record** `jet perf` wall time and peak memory before and after, on the batch compiler, for
   one read-heavy cell, one task-heavy cell, one channel-heavy cell and a second program. The
   peer floor stays a hard gate on required cells. If the task-heavy record loses, fall back to
   a lazily allocated read record behind one Control word (232 → 256 with the armed links). Not
   measured here.
2. *False positives are worse than hangs.* Every new holder rule is guarded by exact count
   accounting plus "every holder armed". The §3.1 ordering invariant is what makes "armed" mean
   "blocked"; without it the design is unsound, so reviewers must check it first. Two more
   guards keep the counts exact:
   - The read-slot owner rule (§3.2) keeps stale slots out of the count.
   - The `reservations == 0` clause (§3.3) keeps an unledgered reservation holder from being
     missed.
3. *Wait-lock contention from re-walks.* Re-walk only on notified wakes, never on the 10 ms
   poll. The walk stays bounded by `WAIT_CYCLE_STEPS`.
4. *Lock order.* Wait lock, then cell or channel mutex, never the reverse (WaitCycle.jet:13-14).
   §3.1's leave-before-grant and re-walk drop the cell mutex before taking the wait lock.
5. *More than 4 concurrent read permits per task.* These go untracked, so a cycle through them
   is missed, never misreported. The spec lists this as a limit.
6. *Ledger cap.* `CHANNEL_LEDGER_ROWS` (64) now applies to each direction. Past it, the ledger is
   lost and no cycle is reported, as today.
7. *Lint provenance bit vs. a new effect leaf.* A `Time.Wait.Lock` leaf would be precise
   transitively, but it is user-typable syntax and needs an owner ballot (I7). The bit is
   internal and local, so choose the bit. If the owner wants transitive precision, ballot it
   separately.
8. *Gate keyed by TCB.* Fibers own their TCB and TLS (Fiber.jet:116, :251-267), so the gate is
   per fiber today. W1 must still assert that the owner control equals the current control on
   re-entry.
9. *Exact-leaf lint vs. Core rows with the `Time` root.* Many Core functions that block on I/O
   declare the `Time` root (for example `Core/HTTP/Client.jet:269`, `Core/Net/TLS.jet:1025`). A
   polling loop that calls one of them now warns. This is the price of not counting the root,
   which M3 showed hides real spins. W3 sweeps the repo's own hits in the batch check:
   - Where the function's only time use is waiting, narrow its row.
   - Otherwise, record the case in the quiet/warn fixture as a stated lint limit.

   Do not add a name list back.
10. *Reacquire outside record/replay.* Reacquire order is not replayed, as today. A replay can
    therefore still differ in which waiter reacquires first. That is an existing fidelity limit,
    not a regression, and §3.1 keeps it explicit.

## 5. Verdict

**GO**, on three conditions:

- §3.1's ordering invariant lands in the same change as the holder rules of §3.2-3.5. Without
  it, those rules can report false deadlocks.
- The §3.5 commit move lands with, or before, the first route that lets commit stop.
- The §3.3 `reservations == 0` clause is part of the send rule from the start.

Non-goals, which the spec keeps listing as limits:

- `Condition` *waits* for a notify: any clone holder may notify, so no holder identity exists.
- The runtime's own `shared_acquire(root, …)` holds.
- Deadline-bounded and shielded waits, including a reacquire under a context deadline.
- Leaked or escaped endpoints.
- Untracked read permits (more than 4 per task).
- A full channel whose room is held by a reservation.

## 6. Gaps for the orchestrator (criteria and ballots; the reviewer is read-only)

- **G1. c23 lacks a proof.** Propose:
  - `jet test Compiler --profile cases --filter Concurrency/wait_cycle_` on O0, O1 and O2;
  - `jet test Compiler --profile ui --filter L0207`;
  - `jet test Compiler --profile ui --filter runtime_e3006`;
  - the WaitCycleTests registry fragment.

  **Web (I9):** the detector is shared runtime code, so the cases run wherever the web tier runs
  multi-task blocking programs. No existing `wait_cycle` case runs on web today. If the web case
  runner cannot run them, the case headers name that limit, and the orchestrator checks whether
  a ratified I9 exception covers it. This change adds no one-tier behavior.
- **G2. Scope beyond c23's literal text.** Three changes go beyond the text, and each needs an
  explicit criterion on #6926 (or a ballot, if the owner wants it out):
  - self-hold (a hang becomes E3006);
  - the queued-writer READ rule;
  - the transaction gate.

  W1 builds them only once those criteria exist. Otherwise the spec keeps listing them as limits.
  The spec says only that the runtime "stops the wait cycles it can see".
- **G3. Optional I8 follow-up.** The hold table in `TestSchedule.jet` (`holds152`) could read the
  per-task read record. Card it only if a measurement shows it matters.
- **G4. Existing revision-stop double free (I1).** The `exhausted` path of
  `jet_rt_native_stm_commit` (SharedTransactions.jet:309-310) has the §3.5 double free today.
  Attach it as a criterion on the card that owns `#Transact` lowering. The proof is a stopping
  commit on O0, O1 and O2 under `--checked-alloc`. A user program cannot reach revision
  exhaustion (2^63 commits), so the exhaustion path is proven in a runtime registry fragment
  that presets a cell's `revision48` to -1. The IR side is proven by the wait-cycle commit case,
  because both stops share the single post-commit stop edge.
- **G5. c21 interaction.** c21 on #6926 changes send-error semantics. W2 aligns the E3006 stop
  of a blocked send with c21's current text. If the two conflict, it goes to the owner, not to a
  silent choice.
- **G6. Owners outside the worker paths.** Each path below has exactly one owner:
  - `Docs/Spec/safety.md`: the orchestrator, §7.
  - JetDebug `Native.jet:7200` comment and RecordReplay.jet comments: W1.
  - RouteAInterval.jet comment: W2.
- **No ballot needed:** this design adds no syntax, public API surface or diagnostic code. C
  exports are internal ABI. E3006 keeps its meaning. The `sleep_until` and blocking-`select`
  `Time.Wait` rows narrow or complete existing rows under the existing `Time.Wait` definition.
  The orchestrator confirms that last point before landing.

## 7. Cutover list (binding)

- **ABI renames, old names deleted:**
  - `jet_rt_native_sender_leak` → `jet_rt_native_endpoint_leak(which: I64)` (1 = Sender,
    2 = Receiver);
  - `jet_rt_native_sender_escape` → `jet_rt_native_endpoint_escape(which: I64)`.
- **ABI additions:** `jet_rt_native_receiver_pass`, `jet_rt_native_receiver_take`.
- **Export registry:** `Compiler/JetFoundation/Source/Registry/RuntimeCExports.jet` is generated
  (its header says so; rows are sorted). Regenerate it with `Tools/Agent/RuntimeGenerators.jet`.
  Never hand-place rows.
- **IR callers and helpers (greenfield renames):**
  - In `JetIR/Source/BuildChannels.jet`: `ir_carries_sender` → `ir_carries_endpoint(…, which)`,
    `ir_type_carries_sender` → `ir_type_carries_endpoint`, `ir_sender_leak` →
    `ir_endpoint_leak`, `ir_hand_senders` → `ir_hand_endpoints`, `ir_sender_owned` →
    `ir_endpoint_owned`, `IR_SENDER_DEPTH` → `IR_ENDPOINT_DEPTH`.
  - Call sites: BuildChannels.jet:179, :265 and :313; `BuildShared.jet:51-53`;
    `BuildCoreClosures.jet:379-415`; `BuildExpr.jet:10014` (`ir_hand_senders`) and
    `:10143-10147` (the take site).
  - `ir_carries_sender` answers false for Receivers on purpose today (BuildChannels.jet:50):
    Receivers were not ledgered. With the receive ledger, that rule reverses for direction 2.
    Rewrite the BuildChannels.jet:26-31 comment to say so.
- **Internal renames:** `channel_senders` → `channel_holders(channel, receivers: Bool, walk,
  text) -> I64` (called from WaitCycle.jet); `channel_senders_escaped` →
  `channel_endpoints_escaped` (bitset); `condition_reacquire` deleted; the guard-reacquire loop
  deleted.
- **Transaction lowering:** BuildTransact.jet:56-60 moves the Stm state into a temporary and
  nulls the slot before the commit call (§3.5).
- **Diagnostics:** the E3006 `why` and `fix` (Diagnostics.jet:10063-10068) and
  `Tests/UI/runtime_e3006.stderr` (§3.6).
- **Core rows:** `sleep_until` (and `civil_monotonic_ns` if needed) in Core/Time/Time.jet; the
  `Docs/Spec/Reference/core-library.md:3923` signature row.
- **Spec:** `Docs/Spec/spec.md` §Deadlock stance (6165-6222):
  - Add the new waits.
  - Keep the limits list accurate (§5 non-goals).
  - Add the `#Transact` commit, which is missing today.
- **Unsafe ratchet (`Docs/Spec/safety.md`):**
  - The rows at :3805 (JSON) and :13497 (table) record the reason "channel mutex is held for
    channel_senders" at `Channel.jet 312:5`. The rename and the line shifts invalidate them, and
    every other generated row for Channel.jet, Shared.jet, Condition.jet,
    SharedTransactions.jet, WaitCycle.jet and Scheduler.jet shifts as well.
  - New `#Unsafe` regions in the receiver ledger are growth, which the ratchet refuses without
    audited rows. LaneCheck runs `Tools/Agent/UnsafeRatchet.jet`.
  - One owner (the orchestrator) runs `jet Tools/Agent/UnsafeRatchet.jet --update` once, after W1
    and W2 finish. The resulting diff is reviewed: only line shifts, the renamed reason, and new
    rows that each carry a reviewed reason.
- **Layout comments to update** (struct sizes after this change):
  - Scheduler.jet:3-9: Control232 → Control296, plus the `leaky208` bitset note.
  - Scheduler.jet:1266 and :2124: Scheduler296 → Scheduler304.
  - WaitCycle.jet:6 (Control232 → Control296) and :43 (→ Scheduler304).
  - Channel.jet:1-7 (State176 → State184) and :130-138 (two ledgers, the bitset).
  - SharedTransactions.jet:2: Root32 → Root40.
  - Shared.jet:966: Guard40 → Guard48.
  - `Compiler/JetDebug/Source/Native.jet:7200`: Control232 → Control296.
  - `Compiler/JetRuntime/Source/RecordReplay.jet:27-28`: Control232 → Control296, and
    State176 → State184.
  - `Compiler/JetRuntime/Source/RouteAInterval.jet:6`: State176 → State184.
  - `Compiler/JetDebug/Source/NativeDump.jet:302` reads `waitCycle184`. It stays valid because
    the new Control fields all sit at 232 or above, and that offset does not move. Leave it as is.
- **Grep gate:** after the batch,
  `sender_leak|sender_escape|channel_senders|ir_hand_senders|ir_sender_owned|ir_carries_sender|IR_SENDER_DEPTH|condition_reacquire`
  has zero hits outside `Docs/Audits/` and `Docs/Research/`. Those dated records stay as written.

## 8. Worker briefs (disjoint paths, one shared worktree, zero per-worker builds)

The orchestrator runs one `jet build --profile dev Compiler -- --rebuild-core` for the batch. The
W1/W2 interface is fixed by this review, and no worker edits another worker's files.

**Interface.** W1 defines `WAIT_CYCLE_SEND/SELECT/GATE` and calls two W2 functions. Both are
called under the wait lock and use `wait_cycle_walk_add`/`wait_cycle_name`/`wait_cycle_push`.

- `channel_holders(channel_value: I64, receivers: Bool, walk: I64, text: I64) -> I64` reads the
  receiver ledger when `receivers` is true (a send wait) and the sender ledger otherwise. It
  returns the number of distinct holder tasks (at least 1) only when four things hold:
  - every endpoint of that direction is counted;
  - that direction's escape bit is clear;
  - each holder is armed and named;
  - the channel is in that direction's blocking state. For send, that means open, plain,
    bounded, `len >= bound` and `reservations == 0`. For receive, it is today's rule.

  Otherwise it returns 0.
- `channel_select_holders(record: I64, walk: I64, text: I64) -> I64` applies the same rules over
  the union of open channels. Its record is `{count0, receivers8}`.

### W1: permit, Condition and transaction waits (runtime, IR lowering, report)

**Owns:**

- `Compiler/JetRuntime/Source/{WaitCycle,Shared,Condition,SharedTransactions}.jet`
- `Compiler/JetRuntime/Source/Scheduler.jet` (layout constants, comments and armed-list head only)
- `Compiler/JetRuntime/Source/RecordReplay.jet` (the :27-28 layout comment only)
- `Compiler/JetDebug/Source/Native.jet` (the :7200 comment only)
- `Compiler/JetIR/Source/BuildTransact.jet`
- `Compiler/Prelude/Diagnostics.jet` (the `Deadlock` struct's `why` and `fix` only)
- `Tests/UI/runtime_e3006.stderr`
- `Compiler/JetRuntime/Tests/Fragments.fixture/WaitCycleTests.jet`
- `Docs/Spec/spec.md` (§Deadlock stance, 6165-6222 only, including W2's sentences and the §3.6
  strings)
- `Tests/Cases/Concurrency/WaitCyclePermits.fixture/`
- `Tests/Cases/Concurrency/wait_cycle_{read_permits,queued_writer,condition_reacquire,condition_deadline_is_no_cycle,read_guard_released_in_hook_is_no_cycle,condition_record_replay,transact_commit,transact_gate,self_hold}.case`

**Do:**

- Implement §3.1, §3.2, §3.5 and §3.6, and rewrite the WaitCycle.jet header to state the new
  coverage and limits.
- Extend WaitCycleTests with these checks:
  - an edit armed against an armed reader (cycle);
  - the same pair with an unarmed reader (no cycle);
  - the grant-while-armed window (no false cycle);
  - a stale-slot attempt: a guard popped on another control (no false cycle);
  - a stopping commit whose cell has `revision48` preset to -1, freed exactly once (G4).
- Run every case on O0, O1 and O2, with `--checked-alloc` on the transact cases. Assert:
  - the exact report lines;
  - that tasks outside the cycle finish;
  - for transact, that `#Defer(.Err, scope: .Transact)` runs and `.Ok` does not, and that a
    begin stop runs no defer of the body.
- In `condition_deadline_is_no_cycle`, assert that a reacquire under a context deadline returns
  at its deadline with no E3006 (§3.1).
- In `condition_record_replay`:
  - record a Condition program and a guard `wait` program with `jet run --record`;
  - replay both with `jet debug --replay`, with no divergence and no stall;
  - run a `#Test(…, reruns: N)` with Condition and guard `wait` that passes every rerun.
- Regenerate the E3006 snapshot from a real run.

**Never:** Channel.jet, any other JetIR file, JetSema, Core, `Docs/Spec/safety.md`.

### W2: channel and select waits (runtime and IR)

**Owns:**

- `Compiler/JetRuntime/Source/Channel.jet`
- `Compiler/JetRuntime/Source/RouteAInterval.jet` (the :6 comment only)
- `Compiler/JetIR/Source/{BuildChannels,BuildShared,BuildCoreClosures}.jet`
- `Compiler/JetIR/Source/BuildExpr.jet` (:10014 and the take site at :10143-10147 only)
- `Compiler/JetFoundation/Source/Registry/RuntimeCExports.jet` (regenerated only)
- `Tests/Cases/Concurrency/WaitCycleChannels.fixture/`
- `Tests/Cases/Concurrency/wait_cycle_{full_channel_send,full_channel_reserved_is_no_cycle,reserve_send,select,select_with_timer_is_no_cycle,receiver_leak_is_no_cycle}.case`

**Do:**

- Implement §3.3, §3.4, the interface functions, and the §7 IR, helper and registry cutover.
  Read c21's current text first (§6 G5).
- In `full_channel_reserved_is_no_cycle`, cover a full channel whose room is held by a running
  reservation. It must not stop. After the reservation drops, the sender proceeds.
- Run the §7 grep gate, scoped to W2's names.
- Run the cases on O0, O1 and O2, asserting the exact §3.6 lines. Confirm that
  `Tasks/wait_cycle_stops_with_the_cycle` and `Concurrency/wait_cycles_stop_every_task_in_them`
  still pass.

**Never:** WaitCycle.jet, Shared.jet, spec.md, JetSema, `Docs/Spec/safety.md`.

### W3: L0207 on effect rows (sema and Core rows)

**Owns:**

- `Compiler/JetSema/Source/Sema/SharedAccess.jet`
- `Compiler/JetSema/Source/Sema/Statements.jet` (~1100 and ~1154 only)
- `Compiler/JetSema/Source/Sema/Scopes.jet` (`SemaCheckContext`: the candidate field only)
- `Compiler/JetSema/Source/Sema/Effects/Checks.jet`
- `Compiler/JetSema/Source/Sema/Ownership/TaskGroups.jet` (the blocking-select `Time.Wait` only)
- `Compiler/JetFoundation/Source/Facts/Declarations.jet` (`TEffectSpan.lock`, and the
  `TEffectFacts` candidate field if needed)
- `Compiler/JetSema/Source/Sema/Calls/{Methods,SharedOwner,ReactiveHandles}.jet` (lock marking only)
- `Core/Time/Time.jet` (the `sleep_until` row, and the `civil_monotonic_ns` row if needed)
- `Docs/Spec/Reference/core-library.md` (the `sleep_until` signature row only)
- `Tests/UILint/L0207_shared_busy_wait.jet/.warn`, `Tests/UILint/L0207_shared_busy_wait_quiet.jet/.warn`,
  and a new `Tests/UILint/L0207_shared_busy_wait_effects.jet/.warn`

**Do:** implement §3.7. The fixtures must:

- **warn** for:
  - `parts.join(",")` in the body;
  - `n: flag.ticks` (lock excluded);
  - a busy loop inside a task-body lambda;
  - `file.read_line()`;
  - `if instant() >= deadline { break }`;
  - a `now()` comparison;
  - a Stopwatch `elapsed` read.
- **stay quiet** for:
  - a user helper that calls `time.sleep`;
  - `tx.send(v)`;
  - a task `join`;
  - a receive-only `select` with no `else`;
  - a call through a function value;
  - `time.sleep_until`;
  - the existing quiet set;
  - `#Allow(Jet.SharedBusyWait, …)`.
- keep the Suggested `Condition` rewrite edit byte-identical on the empty-body case.

Report every repo hit the batch's `jet check --keep-going` shows for the new `Time.Wait` on
blocking selects and for §4.9, with the fix applied or the fixture limit recorded.

**Proof:** `jet test Compiler --profile ui --filter L0207`.

**Never:** JetRuntime, JetIR, `Compiler/Prelude/Diagnostics.jet`.

**Batch close (orchestrator):**

- one build;
- the §7 unsafe-ratchet update and its reviewed diff;
- the W1, W2 and W3 proofs above;
- the full §7 grep gate;
- a repo-wide `jet check --keep-going`;
- `jet test Tests/Guards`;
- the §4.1 perf and memory record;
- zero new failures against the last full-suite baseline.
