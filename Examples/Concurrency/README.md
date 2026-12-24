# Concurrency

Tasks, channels, cancellation, parallel work and services.

Run a lesson from the repository root, for example `jet run Examples/Concurrency/<Lesson>.jet`. Each lesson's expected output sits beside it as `<Lesson>.out`.

## Lessons

- [Actors](Actors.jet) — A counter actor and a supervised worker from `core.actor`, a Core library over tasks and channels.
- [AllFailFast](AllFailFast.jet) — All fail-fast cancels siblings when one task panics.
- [BusyTurns](BusyTurns.jet) — A task that never waits gives its thread to waiting tasks at its next loop iteration once its time slice is up.
- [CancelCleanup](CancelCleanup.jet) — Cancellation is preemptive at wait points and at loop checks.
- [ChannelBuiltin1560](ChannelBuiltin1560.jet) — channel<T>() is a builtin value with no import.
- [ContextTaskInherit](ContextTaskInherit.jet)
- [DeadlineContext](DeadlineContext.jet)
- [DeadlineStopsSleep](DeadlineStopsSleep.jet) — A `#Deadline` block stops a sleep that outlives it.
- [DetachedTask](DetachedTask.jet) — Fire-and-forget task with `.detach()`.
- [DeterministicWorld](DeterministicWorld.jet)
- [EventLifecycle](EventLifecycle.jet) — Synchronous Event registration order, priority, once, unsubscribe, scope cancellation and scope teardown, on every tier.
- [FreezeCapture](FreezeCapture.jet) — `x.freeze()` makes one owned snapshot that any task may read.
- [NativeResourceStreams](NativeResourceStreams.jet) — Channel, timer and file-line streams stay native.
- [Protocol](Protocol.jet) — Declare the exchange once; core.tasks.protocol's `Protocol` generates ordered Payment.Client / Payment.Server handles over #Linear + typestate (E0150 on out-of-order send/recv).
- [RaceCancel](RaceCancel.jet) — Race returns first success; losers cancel at runtime, a busy loser at its next loop iteration.
- [ScopedBorrowBands](ScopedBorrowBands.jet) — A task group joins every child, so a child may borrow a place its owner still gives access.
- [SelectChannel](SelectChannel.jet) — A readiness table waits on plain endpoints.
- [SharedStaleRevision](SharedStaleRevision.jet) — A publication must match the committed Shared revision it observed; the older result is rejected without overwriting new.
- [ShieldCommit](ShieldCommit.jet) — Cancellation is deferred inside `#Shield`.
- [SyncCRDT](SyncCRDT.jet) — Shipped CRDT values and the database row policy check.
- [TaskAllNamed](TaskAllNamed.jet) — Positional and named `#Task(.All)` run the same branches the same way; the named form returns a record of branch names.
- [TaskBlocked](TaskBlocked.jet) — A detached child blocked on a full channel when run returns is canceled at its send, and the process exits 0.
- [TaskCPUClock](TaskCPUClock.jet) — Each task has its own CPU clock, which advances only while the task runs.
- [TaskControls](TaskControls.jet) — Coroutine-grade control via task handles (internal substrate).
- [TaskGroup](TaskGroup.jet) — Structured `#Task(.Group)` with nested combinators.
- [TaskGroupParameter](TaskGroupParameter.jet) — Pass a task group to a named helper.
- [TaskMarker](TaskMarker.jet) — Start one task, join branches, or target an outer group with `#Task(group: g)` while the inner group stays live.
- [TaskPanic](TaskPanic.jet) — A joined child keeps its panic text and task identity on the TaskFailure rail.
- [TaskNestedJoin](TaskNestedJoin.jet) — `#Task f()` of a fallible `f` is a `Task<T E!>`; its join matches `.Ok(.Ok(v))`, `.Ok(.Err(e))` and `.Err(failure)` directly.
- [Tasks](Tasks.jet)
- [TasksJoinAll](TasksJoinAll.jet) — A bound `Task` handle owes `join`.
- [TaskStateDuty](TaskStateDuty.jet) — Task state and join duty are compiler facts.

## Context

- [EffectFLanding](Context/EffectFLanding.jet) — One program reads the context six ways: an inferred row, a written row, a spawned task, a `#Context` block, a `#Memo` function and compile time.
- [ReadFields](Context/ReadFields.jet) — Every `context` field read in source under `Context.Read`, outside and inside a block that sets it.
- [ScratchBlock](Context/ScratchBlock.jet) — A `#Context(allocator: context.scratch)` block serves its values from the task's scratch arena; what leaves moves out first.
- [Trace](Context/Trace.jet) — `context.trace` reads the calling task's frames, innermost first.
- [TypedKeys](Context/TypedKeys.jet) — `#ContextKey` constants set by `#Context` blocks, read by `context.get` and inherited by spawned tasks.

## Parallel

- [BoundedWorkers](Parallel/BoundedWorkers.jet)
- [ParallelIter](Parallel/ParallelIter.jet) — Explicit parallel collection adapters.
- [ParallelScan](Parallel/ParallelScan.jet) — Parallel file scan.
- [ParallelScanExpert](Parallel/ParallelScanExpert.jet) — Expert variant of ParallelScan.jet.
- [ParaMapStream](Parallel/ParaMapStream.jet) — Bounded parallel stream mapping with ordered (`.Source`) and completion-order (`.Completion`) delivery, failure cleanup, and cancel propagation.
- [Pipeline](Parallel/Pipeline.jet)
- [WorkerPoolStream](Parallel/WorkerPoolStream.jet) — Worker-pool stream built on channels, `#Task(.Group)`, and `Stream` with per-worker init/clone/drop telemetry and cancellation cleanup.

## Services

- [JobQueue](Services/JobQueue.jet) — One typed job flows through the durable queue lifecycle.
- [ServiceAuthority](Services/ServiceAuthority/) — Durable receipts use typed endpoint identity keys.
- [ServicePartitionReconcile](Services/ServicePartitionReconcile.jet)
- [ServiceProjection](Services/ServiceProjection.jet) — Runtime retention and delivery policy are explicit values.
- [ServiceTree](Services/ServiceTree.jet) — A typed tree promotes an ordinary function into a named worker.
- [ServiceWorkers](Services/ServiceWorkers.jet) — Typed, replying (`call`), stateful (`state:`), and batched (`batch:`/`wait:`) service workers.
- [ServiceWorkflowOutcome](Services/ServiceWorkflowOutcome.jet)
