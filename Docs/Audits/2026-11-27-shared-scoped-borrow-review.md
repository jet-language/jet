# Adversarial Soundness Review: Zero-Refcount `Shared<T>` Borrow in Scoped Concurrency

Date: 2026-11-27  
Scope: Borrowing `Shared<T>` handles with zero atomic refcount traffic inside lexical `task.group`, `task.all`, `task.race`, and `task.any` (eliminating `h1`/`h2` shadow handle clones), verified against Jet Sema (`Compiler/JetSema/Source/Sema/Expressions/Lambdas.jet`, `Ownership/TaskGroups.jet`, `Ownership/Checks.jet`) and IR lowering (`Compiler/JetIR/Source/BuildExpr.jet`, `Build.jet`, `BuildSharedSites.jet`).

## 1. Problem Statement and Existing Mechanism

Today, capturing a `Shared<T>` handle inside a `task.group`, `task.all`, `task.race`, or `task.any` child hits `Lambdas.jet:2773` (`sema_copy_classify(..., Clone) -> accepted: true`), which places the capture into `cloned_captures`. In IR (`BuildExpr.jet:8952`), this emits:
- `jet_rt_native_shared_clone` (atomic refcount increment) at every child spawn, and
- `jet_rt_native_shared_drop` (atomic refcount decrement via closure drop glue) at every child completion.

Meanwhile, `JetIR` ALREADY has first-class support for zero-refcount borrowed handle captures (`BuildExpr.jet:8906–8910, 8945–8951, 9110–9115`):
- When `capture_facts.lent` contains the capture index, `ir_lambda_box` sets `slot.borrowed = true`, `body_owned = false`, `close = -1`, and stores the raw 8-byte `Shared` handle pointer straight into the task environment with **zero `jet_rt_native_shared_clone`** and **zero `jet_rt_native_shared_drop`**.
- Inside the task body (`BuildExpr.jet:9114–9115`), the capture is bound as `IRBinding{name, slot: value, owned: false}`.

Before extending `capture_facts.lent` to `Shared<T>` in scoped concurrency, we attack every possible soundness failure mode.

---

## 2. Adversarial Attack Matrix

### Attack 1: Opener Reassign / Move / Drop of `^hits` During Active `task.group` — REAL HAZARD FOUND!
- **Case**:
  ```jet
  ^hits: Shared{Counter{hits: 0}}
  task.group g {
      t1: task { hits.hits += 1 }
      hits = Shared{Counter{hits: 99}}   // drops old Shared cell while t1 runs!
      _: t1.join() ?? ()
  }
  ```
  or `consume(hits)` / `hits.move()` inside `task.group g` after spawning `t1`.
- **Hazard Discovered in `TaskGroups.jet:258`**:
  - `sema_taskgroup_publish_loans` currently filters with `if held.window { loans.push(...) }`!
  - If a `Shared<T>` borrow were pushed with `window: false`, `state.group_loans` would NOT contain `hits`, so `sema_ownership_report_group_loan_change` (`Checks.jet:3728–3737`) would **fail to fire `E1101`**, allowing `hits = Shared{...}` or `consume(hits)` to drop the old `Shared` cell to refcount 0 while `t1` holds an uncounted pointer -> **USE-AFTER-FREE!**
- **Mitigation (Mandatory)**:
  - Publish borrowed `Shared<T>` loans into `state.group_loans` (by setting a dedicated `pin_owner: Bool` / publishing non-window `Read` handle loans in `sema_taskgroup_publish_loans`) so ANY opener write/reassignment (`hits = ...`), `^hits` write borrow, or move (`consume(hits)`, `hits.move()`) while `g` is active is **rejected at compile time with `E1101`**.
  - Crucially, interior field/method access on `Shared<T>` in the opener (`hits.hits`, `hits.hits += 1`, `hits.read(...)`, `hits.edit(...)`, `^guard: hits.guard_edit()`) goes through `Shared`'s own lock/mutex and does NOT write the `hits` binding itself, so the opener AND multiple sibling tasks can all concurrently read and mutate the interior through `Shared`'s mutex!
- **Case 1b: `Shared<T>` declared INSIDE `task.group g`**:
  ```jet
  task.group g {
      inner: Shared{Counter{hits: 0}}
      t1: task { inner.hits += 1 }
      // inner drops at block end BEFORE g closes unless joined!
  }
  ```
  - `TaskGroups.jet:816` checks `if place.root_span.start > active.handle_span.start`. Because `inner` was declared after `g`, it does NOT qualify for zero-refcount borrow and MUST fall back to a refcounted handle clone (`jet_rt_native_shared_clone`)!
- **Verdict**: **SAFE** once `sema_taskgroup_publish_loans` publishes `Shared<T>` handle loans AND inner-declared `Shared<T>` falls back to refcounted clone.

### Attack 2: Escaping into Detached Tasks, Escaping Closures, Returns, or `^^` Consumers
- **Cases**:
  - Task returns `hits`: `t1: task { hits }` (`Task<Shared<Counter>>`)
  - Task passes `hits` to a `^^Shared<Counter>` move parameter or stores `hits` into a struct/list
  - Task spawns a detached sub-task or escaping closure capturing `hits`
  - Task is explicitly detached (`group.detach(...)` or `task { ... }` outside any group)
- **Analysis**:
  - **Outside any lexical group/combinator** (detached `task { ... }`): `scoped_task` is `false` -> `Lambdas.jet` takes the standard `cloned_captures` path (`jet_rt_native_shared_clone`), giving the detached task its own owned refcounted handle.
  - **Detach inside a lexical `task.group`**: `TaskGroups.jet:648` calls `sema_taskgroup_note_detach_problem(^context, true)` whenever `borrowed == Val(true)` -> attempting to detach a task holding a borrowed `Shared<T>` is rejected with `E1103` (or uses explicit clone `h: hits.copy()`).
  - **Escaping FROM INSIDE a scoped task body** (`return hits`, `push(hits)`, `store(hits)`, nested detached `task { hits.hits += 1 }`):
    - Inside the task body (`BuildExpr.jet:9115`), the borrowed `Shared<T>` binding has `owned: false`.
    - In `Build.jet:3421–3426` (`ir_own`), `ir_movable_binding(b, slot)` is `false` whenever `owned == false`!
    - Therefore `ir_own` AUTOMATICALLY invokes `ir_clone(^m, ^b, slot, row)` -> `jet_rt_native_shared_clone`, minting a real owned refcounted handle for the returned/stored/detached escape!
    - Meanwhile, the task's own closure box has `body_owned = false`, `close = -1`, so task exit performs **zero** drop on the borrowed slot -> **zero double-free, zero UAF, zero leak**!
  - **Explicit `task ^^hits { ... }`**: `explicit_move` is handled at `Lambdas.jet:2769` BEFORE scoped borrow, moving ownership of `hits` into the task as before.
- **Verdict**: **SAFE**.

### Attack 3: Panic / Cancel / `?` Early-Exit Unwind Safety
- **Cases**:
  - A child task panics or fails with `Err(...)` inside `task.group g`, `task.all`, `task.race`, or `task.any`.
  - The opener hits `?` or `return` or panics before the closing `}` of `task.group g`.
  - `task.race` / `task.any` cancels the losing branch(es) as soon as one branch finishes.
- **Analysis**:
  - **`task.group g`**: The `Group` handle is bound at the start of the `task.group` block (`handle_span.start`), strictly AFTER every outer `Shared<T>` binding (`place.root_span.start <= active.handle_span.start`). Its armed close hook (`BuildExpr.jet:1382, 1418`) calls `jet_rt_native_task_group_close`, which **blocks until every child task has fully exited** on normal exit, `?`, `return`, `break`, and panic unwind. Only AFTER `jet_rt_native_task_group_close` returns can the enclosing scope unwind and drop `hits`.
  - **`task.all` / `task.race` / `task.any`**: All three combinators are structured call expressions whose runtime implementations wait for every spawned/cancelled branch to terminate completely before returning to the caller (including on error/cancellation). Because `hits` lives in the enclosing stack frame outside the combinator expression, `hits` is guaranteed live until after every branch has exited.
  - Because the borrowed capture in each child has `close = -1`, unwinding a panicked/cancelled child performs zero refcount decrement on the opener's `Shared` cell.
- **Verdict**: **SAFE**.

### Attack 4: Multiple Concurrent Scoped Children Sharing the Same `Shared<T>`
- **Case**:
  ```jet
  hits: Shared{Counter{hits: 0}}
  task.group g {
      t1: task { hits.hits += 1 }
      t2: task { hits.hits += 1 }
      ...
  }
  ```
- **Analysis**:
  - Both `t1` and `t2` register `AccessConvention.Read` loans on the `hits` binding (`sema_taskgroup_admit_scoped_borrow` only conflicts when `access == Write || held.access == Write`, line 822).
  - Neither child mutates the `hits` local binding itself (interior mutation goes through `Shared`'s mutex, so `hits` is NOT in `capture_facts.mutable`).
  - Therefore BOTH `t1` and `t2` (and `N` loop-spawned children!) receive `AccessConvention.Read` scoped loans, zero `E1101` conflict between siblings, and zero atomic refcount increments/decrements!
  - What if a child task DOES try to reassign `hits = Shared{...}` inside the task? Then `writes == true` (`hits` is in `capture_facts.mutable`), so `Lambdas.jet` / `TaskGroups.jet:622, 641` does NOT borrow it zero-refcount (it falls back to refcounted clone of its own local copy!).
- **Verdict**: **SAFE**.

### Attack 5: Lock-Order Tracking & Strong Cycle Guards
- **Analysis**:
  - Lock-order analysis (`Compiler/JetSema/Source/Sema/LockOrder`, `BuildSharedGuards.jet`, `BuildSharedSites.jet`) tracks the `Shared<T>` cell's static type/site and runtime lock identity pointer (`s11`).
  - A zero-refcount borrowed `Shared<T>` passes the **exact same** 8-byte `Shared` handle pointer value (`ir_read_binding` -> `IROp.Store` into task box -> `ir_load_at` in task body) as a cloned handle does.
  - Therefore lock-order tracking, deadlock prevention, and `Shared.Weak` downgrade/upgrade behave identically.
- **Verdict**: **SAFE**.

### Attack 6: ABI / Codegen & Optimization Parity (`-O0`, `-O1`, `-O2`)
- **Analysis**:
  - `IRCaptureSlot{borrowed: true, by_ref: false, body_owned: false, close: -1}` is an existing, battle-tested IR lowering path (`BuildExpr.jet:8909, 8945, 9110`, `BuildCoreClosures.jet:183`).
  - Because `Shared<T>` is a pointer-sized handle (`kind != .Aggregate`), `lent` is `false`, `by_ref` is `false`, `borrowed` is `true`, `size` is 8 bytes.
  - Emitted IR for `task.group` / `task.all` / `task.race` / `task.any` drops from `N` pairs of `jet_rt_native_shared_clone` + `jet_rt_native_shared_drop` to **0**!
- **Verdict**: **SAFE**.

---

## 3. Soundness Conclusion & Required Implementation Invariants

Zero-refcount `Shared<T>` borrowing in `task.group`, `task.all`, `task.race`, and `task.any` is **SOUND** **if and only if** all five invariants below hold:

1. **Scoped-only admission**: In `Lambdas.jet:2772`, a `Shared<T>` capture is deferred to `left_captures` ONLY when `scoped_task` is true, `!explicit_move`, `!writes` (`!mut_captures.contains(name)`), and the binding is a live local/parameter from an enclosing scope. Detached tasks and escaping closures MUST continue using `jet_rt_native_shared_clone`.
2. **Outer-scope dominance**: `sema_taskgroup_admit_scoped_borrow` (`TaskGroups.jet:816`) MUST reject zero-refcount borrowing for any `Shared<T>` declared inside the `task.group` block (`place.root_span.start > active.handle_span.start`); when `borrowed == None`, `Shared<T>` falls back cleanly to refcounted clone (`cloned_captures`, NOT moving the owner!).
3. **Opener mutation/move/drop refusal (`E1101`)**: `sema_taskgroup_publish_loans` (`TaskGroups.jet:253`) MUST publish scoped `Shared<T>` handle loans into `state.group_loans` so reassigning `^hits = ...`, taking `^hits`, or moving `hits` during an active `task.group` is rejected at compile time with `E1101`, while interior `Shared` accesses (`hits.field += 1`, `hits.edit(...)`, `hits.read(...)`) remain allowed.
4. **No detaching tasks holding borrowed `Shared<T>`**: `sema_taskgroup_note_detach_problem(^context, true)` MUST continue marking tasks with borrowed `Shared<T>` as non-detachable.
5. **Safe escape cloning inside task body**: Inside the task body, `IRBinding{owned: false}` guarantees `ir_own` automatically calls `jet_rt_native_shared_clone` if the task returns, stores, or passes the `Shared<T>` to a `^^` consumer, while task exit performs zero drop on the borrowed handle.

## 4. Verification on the built Stage 1 compiler

Evidence from a Stage 1 compiler built from this change (`jet build --profile dev Compiler`, identity `jet a0.0.46-dev`):

- **Behaviour on every tier**: `Tests/Run/Concurrency/SharedScopedBorrow.jet` covers `task.group` children that write and read through the borrowed handle, `task.all`, `task.race`, `task.any`, and a `Shared` declared inside a group. Its output is identical at `-O0` (`jet run`), `-O1` and `-O2` (`jet build`).
- **Zero refcount traffic for outer-scope handles (IR)**: `jet emit --ir Tests/Run/Concurrency/SharedScopedBorrow.jet` contains no `jet_rt_native_shared_clone` for the `task.group`, `task.all`, `task.race` or `task.any` captures of the outer `counter`. The IR has exactly one `jet_rt_native_shared_clone`, for the handle declared inside the inner group. That is invariant 2: an inner-declared handle is not admitted as a scoped borrow, so the child gets a safe counted clone. Behaviour is correct (`inner 11`), but this case is not zero-refcount.
- **Escapes still mint owned handles (IR)**: a probe whose group child returns the borrowed handle (`t: task { counter }`) shows `jet_rt_native_shared_clone` inside the child body (invariant 5). A detached `task { … }` outside any group clones at spawn (invariant 1). Both printed the expected values.
- **Opener refusal**: `Tests/UI/Ownership/shared_scoped_borrow_rejects_opener_reassign_and_move.jet` pins `E1101` (`Jet.ConcurrentCaptureNotOwned`) for reassigning the opener's handle and for moving it (`^^counter`) while the group is active (invariant 3).
- **Handles not lendable by address keep the counted clone**: a `Shared<T>` whose value `sema_ownership_crossing_problem` refuses to lend by reference does not take the zero-refcount path. One example is `Shared<SemaPrecheckShared>`, which holds a trait value, passed to `task sema_comptime_precheck_claimed(shared_state, plan)` in `ComptimePrecheck.jet`. `sema_taskgroup_check_lambda_captures` in `TaskGroups.jet` records it as cloned before admission, as base did. Without this, the first Stage 1 build rejected that compiler source with `Jet.ValueNotSendable`. With it, `jet check --keep-going Compiler` exits 0.
- **Micro-timing at `-O2`**: two programs run `task.all {peek(counter), peek(counter)}` 5000 times. The first borrows `counter`. The second gives each branch its own handle with `h1: counter.copy()` / `h2: counter.copy()`. IR: 0 versus 2 `jet_rt_native_shared_clone` calls per iteration. Wall time over 31 alternating runs pinned to 4 cores (`taskset -c 4-7`) on a shared host with load average about 13:
  - borrow: min 89.5 ms, q1 105.6 ms, median 340.1 ms
  - copy: min 95.8 ms, q1 114.4 ms, median 393.0 ms

  The distribution is bimodal because of host contention, and task spawn dominates each iteration. The roughly 7% lower min/q1 is directional, not a quiet-host gate measurement.

  A second run of 31 alternating runs on the final Stage 2 compiler, inside a memory-capped worker scope, gave:
  - borrow: min 493.5 ms, q1 904.2 ms, median 1099.8 ms
  - copy: min 557.0 ms, q1 863.8 ms, median 1078.8 ms

  Only the minimum favours the borrow (about 11%); q1 and median are within noise. The wall-time benefit is therefore unproven on this host. The proven effect is the removed refcount traffic in the IR.
- **Not exercised at runtime**: invariant 4 (no detaching a task that holds a borrowed handle) rests on code review of `sema_taskgroup_note_detach_problem` in `TaskGroups.jet`. No test in this change detaches such a task.
