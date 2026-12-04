# Safe Jet leak constructs and their structural rules (2026-12-04)

Card #6567 criterion 4. Every construct that can keep memory alive in safe
Jet, the structural rule that keeps it from leaking, and the case that holds
the rule. Findings are dated evidence on dev 63c43e8168a with the admitted
`jet a0.0.46` (`IDENTITY` sha256 `73f1e7cc…`), not live status.

## Terms and method

- **Leak**: an allocation that nothing in the program can reach any more and
  that is still taken. Ratified D-RETAIN-BOUND1=A draws the line: memory a
  live global, cache or task still reaches is the program's own data.
- **Witness used here**: `jet perf run --lens alloc` builds the program with
  the checked heap (`--checked-alloc`), which traps a double free, a bad free
  and a write after free (`Compiler/JetRuntime/Source/Alloc.jet`, "Checked
  mode") and keeps a live list. `core.perf.heap_mark(name)` writes a heap
  snapshot of every block allocated since the entry started and still live,
  grouped by allocating source line. Each case marks the heap after the
  construct's last owner has gone and asserts what is live, at `-O0`, `-O1`
  and `-O2`. Blocks with no source line, and the 5 to 8 task records at a
  `task` spawn line, are the scheduler's reusable state: their count does
  not grow with the rounds. The task cases assert on the task body's lines.
- **Not covered here**: `#Unsafe` code may leak by I1 and is out of scope.
  The per-program exit witness (criterion 7) and the suite-wide leak gate
  (criteria 2 and 3) are separate criteria; this audit does not claim them.

## Constructs

| # | Construct | How it could keep memory alive | Structural rule | Language choice? | Case |
|---|---|---|---|---|---|
| 1 | `Shared<T>` values and reference cycles | Reference counting never frees a strong cycle. | A write that can close a strong `Shared` cycle is refused at check time (`Jet.SharedReferenceCycle`, spec.md "Shared" section, lines 3252-3268); back-edges are `Shared.Weak`, which keep nothing alive. | Settled language rule (spec.md 3252-3268; status at 5004-5007). | `Leaks/structural_rule_shared_cycle_needs_a_weak_back_edge` |
| 2 | Closures and captures | A function value keeps alive what it captures; a callback stored in a cell can capture the cell. | An escaping lambda owns its captures and drops them with itself (spec.md 2236-2240). A function value stored in a `Shared` cell may not capture a strong handle that reaches the cell (`Jet.SharedReferenceCycle`, spec.md 3263-3268); it captures a weak handle instead. | Settled language rule. | `Leaks/structural_rule_closure_owns_and_frees_its_captures` |
| 3 | Channels | Values queued in a channel nobody receives from. | `send` moves its value into the channel, which owns every queued value; when the last sender and receiver drop, the channel drops what is queued. A refused send hands the value back (`SendError<T>{value}`, spec.md 5736-5740). Capacity bounds queued memory (spec.md 5748-5760). | No (ownership law). | `Leaks/structural_rule_channel_drop_frees_queued_values` |
| 4a | Generators parked mid-stream | A producer suspended at `emit` when its consumer leaves the loop. | Leaving the loop cancels the producer, which unwinds at its emit, runs its cleanup and drops what its frame owns (`Compiler/JetRuntime/Source/Generator.jet:4-6`). | No. | `Leaks/structural_rule_generator_left_early_frees_its_frame` |
| 4b | Tasks parked at a wait (canceled mid-run) | A task canceled while it waits keeps its frame's owned values. | A cancel unwinds the task at its wait; the unwind drops what its frame owns and what the wait took, as a return would. | No. | `Leaks/structural_rule_canceled_waiting_task_frees_its_frame` — **fails today**, see finding F1 |
| 4c | Tasks parked when `run` returns | A detached task still live at exit. | Ratified D-EXIT-TASKS1=A: the runtime cancels every live task, drains until none is queued, ready or running or 1 s has passed, then exits with `run`'s status (spec.md 5703-5710; `Compiler/JetRuntime/Source/Task.jet` `jet_rt_task_exit_settle`). | Yes, ratified D-EXIT-TASKS1=A. | `FiberLiveness/run_return_cancels_every_live_task` (exit behavior); frame drops on cancel share rule 4b |
| 5 | Globals and caches | A module `Shared{…}` global or a `#Memo` cache that keeps growing. | Ratified D-RETAIN-BOUND1=A: reachable data is the program's own. A `#Memo` cache holds at most its bound (default 128); `jet audit retention` lists every store that can grow without one (spec.md 5009-5017). | Yes, ratified D-RETAIN-BOUND1=A. | `Leaks/structural_rule_reachable_stores_are_program_data`; listing also `AuditRetention/` (3 cases) |

Related constructs already held by their own cases on this card:

- A `Close` payload inside a discarded failure is closed once:
  `Leaks/discarded_failure_closes_its_close_payload_once` (criterion 11).
- A full `mem.Pool.try_alloc` closes or hands back its rejected input:
  `Leaks/try_alloc_refusal_closes_the_rejected_value_once` (criterion 10).
- A rebinding frees the value it replaces:
  `Leaks/loop_rebind_frees_old_value`,
  `Leaks/boxed_exact_int_drops_at_last_use_and_retains_on_copy`.
- Core host rows that lend an argument mark it lent, so the caller frees it:
  `MemorySemantics/core_host_rows_free_the_arguments_they_lend` (#6999).

## Findings

**F1. A task canceled at a wait leaks a block per cancel (defect, all
tiers).** The `structural_rule_canceled_waiting_task_frees_its_frame`
fixture spawns a task that binds an owned String and then waits on a
`receive` that never comes; the parent sleeps 1 ms, cancels it and joins it,
300 times. On this compiler the `done` snapshot holds:

| Tier | Line 8 (`held`, the frame's owned text) | Line 9 (`rx.receive()`) |
|---|---|---|
| `-O0` | 300 blocks, 28800 bytes (2 of 2 runs) | 300 blocks, 9600 bytes (2 of 2 runs) |
| `-O1` | 0 | 300 blocks, 9600 bytes (2 of 2 runs) |
| `-O2` | 0 | 300 and 299 blocks (2 runs) |

One 32-byte block per canceled receive survives on every tier, and at
`-O0` the frame's own String too (inference, not traced: at `-O1`/`-O2` the
String is built after the wait, so it does not exist yet when the cancel
lands). A task canceled before it starts (no sleep) leaks nothing, and a
generator canceled at its emit leaks nothing (rule 4a), so the gap is the
unwind from a blocking channel wait. A `#Defer` cleanup does run on that
unwind
(`FiberLiveness/run_return_cancels_every_live_task`, waiter step), so the
unwind reaches the frame's cleanup list but not its plain owned locals or
the wait's own allocation. This is criterion 3 work (fix at the root, per
family); the case is the regression proof and sits in
`Tests/known-failing.tsv` against #6567 until the fix lands.

**F2. Mixed scheduling exposed one more generator shape.** A probe that ran
the canceled-waiter loop and the left-early stream in the same rounds left
5 blocks at each of the producer's two lines after 200 rounds and 43 each
after 2000 (about 2% of rounds). Run alone, the stream leaves none over
2000 rounds on all three tiers. The probe is not a committed case: the rate
depends on scheduling, so the deterministic proof is F1's case, whose fix
should be re-probed against this mixed shape.

**F3. The exit snapshot keeps `print`'s result box.** Every probe's `exit`
snapshot holds one 16-byte `Unit ! Err` block at the last `print` line, plus
one runtime block with no line. Under the exit shortcut
(`main_process_ending`, Alloc.jet) frees after `run` returns are no-ops, so
this is not proof of a leak; criterion 7's exit witness must decide whether
the last statement's result is dropped before the process ends.

## Verdict

Every construct the criterion names has a structural rule. Two of them are
language choices, both ratified (D-EXIT-TASKS1=A, D-RETAIN-BOUND1=A); the
rest are ownership laws already in the spec. Each construct has a
`Leaks/structural_rule_` case. Rule 4b is stated but not yet held: F1 is a
live leak in safe Jet and stays a criterion-3 defect on #6567 until its case
passes on `-O0`, `-O1` and `-O2`.
