# Design Review: retiring `@T` live links for `Shared<T>` / `Shared.Weak<T>`

Date: 2026-11-30
Scope: card #7059 criterion 3. This review is checked against the parser
(`Parser/Types.jet`, `Parser/Expressions.jet`), Sema (`Sema/Links.jet`,
`Sema/Scopes.jet`, `Ownership/Checks.jet`, `Ownership/Crossings.jet`), JetIR
(`BuildLinks.jet`), the runtime (`Links.jet`, `Shared.jet`, `Sync.jet`), the
syntax registry (`Data/Syntax/Spellings.jet`) and the spec's "Named views and
places" and "Shared state" sections.

Three points frame it:

- **(a) The retirement is already ratified.** It follows the card's ratified
  text: "support direct field reads/writes through Shared<T> and Weak<T>
  (bob.parent?.hp -= 1) with proven single-thread fast path and thread-safe
  task crossing; retire @T live links cleanly (freeing @ in Spellings.jet)
  across Compiler/Core/Examples/Tests/Docs." This review decides how, not
  whether.
- **(b) Two replacements cover every live link.** A shared object or a link
  back to one becomes `Shared<T>` or `Shared.Weak<T>`. A record that held a
  borrow of one place becomes read parameters, as the 1330-function
  migration of Sema's own tables shows (§3.2).
- **(c) The remaining gap is a forward ballot, not a blocker.** A record
  field that borrows one place needs a single-place `View<T>`, a new feature
  with its own ballot. The retirement does not wait for it.

## 1. What exists today

1. **Two ways to share one object.** `@T` is a live link: a counted heap block
   (`@Player{…}`), or a brief, zero-allocation link to a place (`@x`,
   `@list[i]`) that the checker bounds to a range. It reads and writes fields
   through auto-deref, compares by value with `==` and by identity with
   `.same()`, and becomes thread-safe when it is `#Shared` or crosses a task.
   `Shared<T>` covers the same use for a whole object: a counted cell with
   field reads and writes, `.same()`, `Shared.Weak<T>` back-edges, and task
   crossing.
2. **The field surface on `Shared` is landed.** `counter.hits += 1` on a
   `Shared<Counter>` and `kid.parent?.hp -= 1` on a `Shared.Weak<Mob>` both
   work on every tier (`Examples/Memory/Shared/SharedFieldWrite`,
   `Examples/Memory/Shared/WeakFieldWrite`, the `WeakFieldWriteMatchesTiers`
   case). A `?.` write on anything other than a `Shared.Weak` link is E0178.
3. **The single-thread path still pays for locked instructions.**
   `shared_acquire_wait` elides the value's mutex while one thread runs Jet
   code (`sync_sole_enter`). The permit itself is still taken with `sync_add`
   (a `lock xadd`) for a reader, and released with `sync_swap` (`xchg`, which
   is locked) or `sync_add`. So each field read through a `Shared<T>` costs at
   least two full fences, even in a program that never spawns.
4. **The compiler holds two links.** `SemaBodyCheck` holds
   `program: @SemaProgramTables` and `environment: @SemaScopeEnvironment`, and
   `SemaOwnershipState` holds optional links to the same tables for the Copy
   judgment. These are the only `@T` uses in Compiler, Core and Jetpack.
   `Examples/Memory/LiveLinks.jet` is the only user example.

## 2. Strongest existing designs

- **Swift `class` with ARC.** A class reference is a single shared
  reference. A brief borrow of a stored property is a language feature
  (`borrowing`/`inout`), and no stored property can hold such a borrow.
- **Rust `Rc<RefCell<T>>` / `Arc<Mutex<T>>`.** These split ownership from
  access. A struct holding `&'a T` needs a lifetime parameter. In practice a
  context object either borrows for a function's span or is passed as
  separate arguments (rustc's `TyCtxt` is a copyable handle; checkers pass
  `tcx` and `param_env` as parameters).
- **Lock elision in single-threaded runtimes (CPython's GIL fast paths,
  glibc's `SINGLE_THREAD_P`).** These take plain loads and stores while one
  thread exists, and switch for good before a second thread starts. Jet's
  `sync_sole` already works this way for mutexes.

## 3. Decisions

### 3.1 Replacement for each `@` shape

| Today | Replacement | Fix-it grade |
| --- | --- | --- |
| type `@T` (field, parameter, return, `[@T]`, `@T?`) | `Shared<T>` | Safe (BehaviorPreserving) |
| fresh object `@Name{…}`, `@Name<A>{…}`, `@call()` | `Shared{…}` around the operand | Safe (BehaviorPreserving) |
| brief place link `@x`, `@x.field`, `@list[i]` | pass `x` as a read parameter where it is used | NeedsReview (Suggested) |

The first two rewrites keep the meaning a program has when it still compiles:
a counted object with auto-deref field reads and writes, identity through
`.same()`, and task crossing. The differences between `@T` and `Shared<T>`
never change a program silently. Each one is reported at the rewritten code:

- `==` on a `Shared<T>` is an error, since two cells are never equal.
- Binding a `Shared<T>` moves the handle; a second handle is a `.copy()`.
- A strong cycle is E0221 and asks for a `Shared.Weak<T>` back-edge.

The parser cannot tell a place from a fresh value for every operand, so it
decides by the operand's form. A name, a field path or an index is a place.
Anything else (a typed literal, a call) is a fresh object.

### 3.2 The gap: a record that holds a borrow of one place

A brief place link stored in a record field gave "a record that borrows one
object" (Sema's own `SemaBodyCheck`). `Shared<T>` is not a replacement,
because it moves the value into a cell. A `View<T>` field is not one either,
since today a view is a range of a list or a string. A probe confirmed it:
`program[0..1]` on a struct is "Only lists and strings can be sliced", and a
`View<Tables>` field refuses a `Tables` value.

The replacement is **read parameters**. The record keeps only the parts it
owns, and the borrowed objects travel as read parameters ahead of the
record. The compiler's own migration shows this works at scale. A one-off
codemod (not part of the tree) threaded `program` and `environment` through
1330 Sema functions, rewrote 3564 reads and 4079 calls, and left 20 sites to
fix by hand: the five places that make a check, the two default checks that
run in another module's environment, and the Copy judgment. The parallel body
pass keeps reading the tables under its read guards, with no lock taken per
read.

A single-place `View<T>` that a record could hold would close this gap. That
is a new feature with its own ballot (a forward ballot). It does not block
this retirement, and the retirement does not depend on it. The NeedsReview
fix for a brief place link points at the parameter rewrite.

### 3.3 One diagnostic for the retired spelling

`E0183` `Jet.LiveLinkRetired`, a parse error at the `@`. It has a source edit
graded per shape (§3.1), and what, why and fix text that names the shape. For
recovery the parser reads the program as if the `@` were absent, so later
errors are not cascades of the retired form. Only prefix `@` is freed. The
infix `@` in an ABI string (`c@system`) is unrelated and stays.
`Data/Syntax/Spellings.jet` keeps a row for `@` that reads "retired live
link", so the spelling ledger and `jet explain @` teach the replacement.

### 3.4 Removal

With no producer left for `Type.Apply{name: "@"}` or `__jet_link`, these go
in the same change:

- the link machinery in Sema (`Sema/Links.jet` and its hooks);
- JetIR (`BuildLinks.jet` and its hooks);
- the runtime (`Links.jet` and its eighteen `jet_rt_link_*` exports);
- the Foundation type helpers;
- the formatter;
- the CLI syntax dictionary entry.

`.same()` on `Shared<T>` has its own path (`Calls/SharedOwner.jet`) and stays.
The `[@T]` paragraph in the spec, the syntax-decisions ledger row and the
`LiveLinks.jet` lesson are rewritten for `Shared<T>`; the lesson is renamed
`SharedLinks.jet`, since it no longer shows a live link.

### 3.5 Single-thread fast path

While `sync_sole` holds, every word a field read or write touches is updated
with a plain load and store: the strong and pin counts
(`shared_count_retain`, `shared_count_release`), the borrow count
(`shared_borrow_pin`, `shared_borrow_unpin`), the permit (`shared_sole_take`,
the elided branch of `shared_release`) and the condition sequence the release
bumps (`sync_cond_notify_all_in`). The futex wake is skipped, because no other
thread can be waiting. A clone, a guard's owner pin and a weak `?.` upgrade
update the strong count outside the cell's mutex; they open an elided section
of their own (`sync_sole_try`, closed by `sync_sole_leave`) through
`shared_count_retain_unlocked`, so they are plain too.

Every plain update sits inside an elided section: `sync_sole_try` counts the
section in `sync_sole_inflight` before it reads `sync_sole`, and
`sync_sole_end` clears the flag, fences with membarrier and waits for that
count to reach zero before a second thread runs Jet code. So the switch to
locked operations cannot interleave with a plain update. Either the sole
thread read the cleared flag and takes the locked path, or the drain sees its
section and waits for it to close. A permit taken under elision and released
after the switch still balances, because the counters are plain words that
the locked path reads with the same layout. The helpers that pick plain or
locked (`sync_sole_add`, `sync_sole_swap`, `sync_cond_notify_all_in`) take
the `sole` answer from `sync_sole_enter`.

Two races that a plain path invites are closed:

- *Concurrent clearers.* A second host thread that attaches while the first
  is still draining finds the flag already cleared. If it ran Jet code at
  once, its compare-and-swap on a strong count could race the main thread's
  plain update in a section the drain has not yet seen close, and a count
  would be lost (a double free or a leak). `sync_sole_drained` is set only
  after the drain, and every later caller of `sync_sole_end` waits for it.
  The early return of `thread_sole_check` tests it too. `sync_sole_try`
  leaves the count alone once the flag is clear, so only the sole thread ever
  writes `sync_sole_inflight`, and only before the drain.
- *A wake inside the section.* Fibers parked on this same thread can still be
  waiting, so the release must wake them through the fiber lot. Readying a
  fiber may start the first carrier thread, and that start runs
  `sync_sole_end`, which waits for this thread's own open section: a
  self-deadlock. `sync_cond_notify_all_in` therefore only bumps the sequence
  and reads the lot's waiter count with a plain load, which is safe because
  only this thread's fibers write it while the thread is sole.
  `shared_release` wakes them (`sync_cond_wake_fibers`) after
  `sync_sole_exit`.

What stays locked: a weak handle's own count (downgrade, weak drop),
retaining the task control when an edit permit is taken inside a task, and
the contended path of `shared_acquire_wait`. None of these is part of a field
access outside a task. Spawning a thread from inside an elided section still
deadlocks, as it did before this change, and no field access does that.

Proof: build a single-thread field read and write program at O2 and list the
runtime functions on its path with `jet debug <image> --do 'disas
unit.shared_release'` (also `unit.shared_borrow_pin`, `unit.shared_borrow_unpin`,
`unit.shared_count_release`, `unit.shared_sole_take`, `unit.shared_retain`,
`jet_rt_native_shared_weak_upgrade`). `jet emit --asm` cannot reach runtime
functions. In each listing, every `lock`-prefixed instruction and `xchg` must
sit only on a branch taken when `sync_sole` reads 0 or when a task control is
current. A timed loop of field writes on one thread is compared with the base
compiler.

### 3.6 Thread-safe task crossing

`Examples/Memory/Shared/SharedTaskCrossing.jet` runs on O0, O1, O2 and web:

- a guard held across the first spawn, so the switch from the elided path to
  the locked path happens while a permit is live. The writer task waits
  until the guard is gone, and the release after the switch balances;
- a `Shared<T>` captured by four spawned tasks that each write a field a
  thousand times, with the joined total checked;
- a `Shared.Weak<T>` passed into a task and written through with `?.`. Before
  this change a weak link could not cross ("no registered ownership facts for
  `Shared.Weak`"). It is a counted handle on the same lock-backed cell as
  `Shared<T>`, and its upgrade is a checked retain, so `Ownership/Crossings.jet`
  now lets it cross on exactly the terms `Shared<T>` does: it is refused only
  into a frozen snapshot.

## 4. Attacks

1. *"`@T` → `Shared<T>` as a Safe edit can break a program."* It can stop
   it compiling (`==`, a reused moved handle, a strong cycle), but it cannot
   change what a compiled program does. Every difference is reported at the
   rewritten code. Rewrites that make a program fail to compile are graded
   this way elsewhere too (E0440's removal of an empty `<>`).
2. *"Read parameters make every checker signature longer."* Two parameters
   are added to each function that reads the tables. The alternative,
   `Shared<SemaProgramTables>`, would take a lock on 2733 read sites inside
   the parallel body pass. Read parameters cost nothing at run time and make
   the borrow visible in each signature.
3. *"Plain permit updates race with `sync_sole_end`."* No. `sync_sole_end`
   clears the flag, fences every thread's earlier stores and waits for
   `sync_sole_inflight` to reach zero before the new thread runs. A plain
   update sits inside an open section, so it is either complete and visible
   before the new thread starts, or it never ran in elided mode.
4. *"A Copy judgment that used to see no tables now sees them."* A state made
   outside a body check used the representation-only rule. Every function
   that reaches the judgment is now given the caller's tables. The UI suite
   and the repo sweep are the check that no verdict moved.
