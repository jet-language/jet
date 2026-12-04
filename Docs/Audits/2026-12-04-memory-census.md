# Memory-check census — 2026-12-04

Card: G4 #6066, "Memory checks accept every safe program". This census lists
every memory, ownership, borrow, aliasing and resource diagnostic Jet ships.
For each one it records a safe near miss the check must accept and an unsafe
program it must keep refusing. Each probe is a step of a case under
`Tests/Cases/MemoryCensus/`. Run them all with:

```
jet test Compiler --profile cases --filter MemoryCensus/
```

A safe probe passes when `jet check` exits 0 and `jet run` prints the same
stdout on O0, O1 and O2. An unsafe probe passes when `jet check` exits 1 with
the expected `Jet.<Name>` error at the expected line and column. Codes,
names and classes come from `Compiler/Prelude/Diagnostics.jet`. The class
column matches `Docs/Research/2026-12-04-diagnostic-safety-audit.md`.

## Method

1. Took every Soundness-class row in `Diagnostics.jet` whose meaning
   concerns moves, borrows, write access, views, windows, pins, guards,
   captures, task crossing, freezing, arenas, definite initialization,
   `#Linear`, `#Defer` hand-off or raw addresses.
2. For each row, wrote the closest program the rule must refuse, plus one
   or more near misses: programs that look like the refused one but are
   safe.
3. Checked every probe one file at a time. Each refused program shows only
   its own code. Incidental lints such as unused bindings, a needless `^` or
   a redundant `return` were removed from the probes. The one exception is
   the `UnreadField` warning on the `Group` field probe.
4. When a near miss was refused, decided whether the program was really
   safe. A refusal of a safe program is over-strict: it is fixed in sema, or
   it goes on the card with a ballot if fixing it needs new syntax. A refusal
   of an unsafe program means the probe was written wrong, and the probe was
   rewritten.

## Census

| Code | Name | Unsafe probe (refused) | Safe near miss (accepted, O0/O1/O2) | Case |
|---|---|---|---|---|
| E0120 | ReadOnlyValueNotOwned | a read parameter returned as-is | a field moved out of an owned holder and refilled | `move_gap` |
| E0121 | UseAfterMove | `measure(^^name)` then a read of `name` | a moved binding refilled before its next read | `move` |
| E0140 | LinearDropped | a `#Linear` lock never released | a lock moved to its release | `resources` |
| E0141 | LinearConsumedOnOneBranch | released on one `if` branch only | released on both branches | `linear` |
| E0142 | LinearLent | a `#Linear` lock lent to a reader | a lock moved to its release | `resources` |
| E0143 | LinearConsumeOutsideUnsafe | `consume(t)` with no audited reason | `consume` inside `#Unsafe("…")` | `linear` |
| E0176 | GetPlaceReceiver | `.get(k)?.` write on a type whose `get` computes its value | `.get(k)?.` write on a list and on `Slots` | `get_place` |
| E0177 | GetPlaceValueWritesCollection | the written value removes from the same `Slots` | a written value that leaves the collection alone | `get_place` |
| E0178 | LinkPlaceNotShared | `?.` write through a plain `Hero?` | — (the plain form, a `Shared.Weak` link write, is the golden `Examples/Memory/Shared/WeakFieldWrite`) | `shared_cell` |
| E0201 | MissingMoveMarker | a borrowed field moved out across a call that can stop | a manual swap refilled before anything can stop | `move_gap` |
| E0204 | UseWhileWriteActive | an argument reads what another argument of the same call writes | a write and a read of two different places in one call | `write_access` |
| E0205 | FieldWriteWithoutMarker | `.push` through a read parameter | a write through a `^` parameter | `write_access` |
| E0208 | RawPointerOutsideUnsafe | `*value` outside `#Unsafe` | `*value` read inside `#Unsafe("…")` | `raw` |
| E0209 | MoveWithoutMarker | an unmarked hand-over inside a loop | a marked move refilled before its next read | `move` |
| E0211 | CopyNotSupported | a resource copied out of its place | a resource moved out of an owned holder | `move_gap` |
| E0212 | OwnerMovedWhileViewed | `xs.push` while a view into `xs` is still read | the owner grows after the view's last use | `views` |
| E0213 | WriteMarkerNotOnPlace | `make()[0..1].in_place()` | a window on a named place | `write_access` |
| E0215 | InvalidGuardMap | guard mapped to a computed field | guard mapped to a stored field | `shared_cell` |
| E0216 | InvalidGuardSplit | guard split onto one field twice | guard split onto two different fields | `shared_cell` |
| E0218 | PinWithoutWriteWindow | `mem.pin` of a temporary | a pin of a named place | `pin` |
| E0219 | PinnedPlaceMoved | the pinned place moves while the pin is used later | the move comes after the pin's last use | `pin` |
| E0220 | ReadDuringWriteWindow | the owner is read beside its live window | reads and edits go through the window | `write_window` |
| E0221 | SharedReferenceCycle | a link that can close a strong `Shared` cycle | a child built by a helper with no handle, linked under `root` | `shared_cycle` |
| E0222 | PersistentPartMoved | a static's part moved out | a copy of the part; a static lent to a `^` parameter | `static_part` |
| E0227 | MarkedFunctionValue | a `^`-parameter function used where the type does not mark it | a marked function value whose type marks it alike | `write_access` |
| E0229 | SharedEditArgumentMayLock | a writing call's argument may lock the same cell | the argument computed first as its own statement | `shared_cell` |
| E0231 | InvalidReceiverFootprint | a method uses a field outside its stated footprint | a method that stays inside its footprint | `write_access` |
| E0233 | EscapingWriteCapture | a lambda that changes a local is returned | the lambda called where it is made, or passed to a call that runs it one call at a time | `captures` |
| E0234 | WriterSharedWithTasks | a writing lambda handed to tasks | — (the safe form is a sequential callback, above) | `captures` |
| E0235 | RawAddressNotOnPlace | `*seven()` inside `#Unsafe` | `*value` on a named place | `raw` |
| E0236 | LambdaCarriesGuard | a returned lambda that holds a cell guard | the lambda bound to a local that only direct calls reach | `cell_guard_bound_lambda`, `shared_cell` |
| E0420 | UninitializedRead | one path leaves a `Type{ uninit }` value unwritten | every path writes before the read | `uninit` |
| E0421 | UntypedUninit | bare `uninit` | `Type{ uninit }` | `uninit` |
| E0423 | UninitNotPlainData | `uninit` of a non-plain-data type | `uninit` of plain data | `uninit` |
| E0424 | UninitWithoutMemoryTier | `uninit` without `use core.mem` | with `use core.mem` | `uninit` |
| E0524 | DeferCaptureNotMovable | function-scope `#Defer` captures a region value | function-scope `#Defer` reads an inner local | `resources` |
| E0525 | DeferCaptureWriteInner | function-scope `#Defer` writes an inner local | the same `#Defer` only reads it | `resources` |
| E0526 | DeferCaptureTakenAfterHandOff | a value taken after its hand-off to `#Defer` | an inner resource closed once by one function-scope `#Defer` | `resources` |
| E0631 | ArenaViewEscapes | an arena value returned past its arena | an arena value copied out before the arena ends | `arena` |
| E0632 | ArenaViewAfterReset | an arena value read after a reset | a new value read after the reset | `arena` |
| E0647 | PersistSharedHandleChangeable | `#Persist ^h: Shared{…}` | — (a `#Persist` handle without `^`) | `shared_cell` |
| E1101 | ConcurrentCaptureNotOwned | a task captures a writer of shared state | a task that takes its own copy | `tasks` |
| E1102 | ValueNotSendable | a view shared into a task | a task over an owned list | `tasks` |
| E1103 | DetachUnsendableTask | a task holding an unsendable `fn()` detached | — (a joined task) | `tasks` |
| E1106 | DetachWithView | a detached task holding a view | a task joined before its result is read | `tasks` |
| E1110 | TaskOutsideGroup | a `Group` stored in a struct field | — (a `Group` parameter used in place, covered by `Tests/UI/taskgroup_*`) | `tasks` |
| E1113 | FrozenValueWrite | a write through a frozen snapshot | reading a frozen snapshot | `tasks` |
| E1114 | FreezeNotSnapshotable | freezing a value that holds a lock-backed `Shared` | freezing plain data | `tasks` |
| E2305 | ViewOutlivesOwner | a view into a local returned | a view into the caller's list returned | `views` |

That is 49 codes, each with a refused probe in a case step. A dash in the
safe column means the code's near miss is the plain form of the same
feature, which other probes in the same case already exercise.

E0217 CellGuardEscapes was retired after this census was taken. `Cell<T>`
became the thread-confined spelling of `Shared<T>`, and a Cell guard is now
a `SharedGuard<T>`. A bare guard holds its cell, so a guard that is stored
or returned moves as a read capability. A lambda that holds a guard is
refused by E0236 when it is returned, stored, or handed to a task. Its type
does not show the guard, so it would keep the cell locked for as long as
it lives. That code's refused probes are `cell_guard_bound_lambda` step
`returned` and `shared_cell` step `guard_returned`.

Out of scope, with the reason:

- E0225 UnusedPlaceMark, E0228 CallMarkRequired, E0232 WriteCaptureHeader.
  These are Opinion class: they govern how a mark is spelled, not whether
  the access is sound. Their UI snapshots are `e0225_*`, `e0228_*`,
  `writes_policy_call_marks` and `E0232_*`.
- E1104, E1105, E1107, E1108, E1119 (layout); E1112, E1116, E1117 (task
  API shape); E0174 (typestate). These diagnostics are about layout, API
  shape or typestate, not ownership or aliasing.

## Over-strict rejections found

| # | Program | Refused with | Verdict | Disposition |
|---|---|---|---|---|
| 1 | A lambda bound to a local that only direct calls reach reads a Cell guard (`read: fn() -> Int { guard.value }; read() + read()`) | E0217 at the lambda | Over-strict. Only direct calls reach the lambda, so it ends inside the guard's scope. Each call is checked against the guard's own moves, as for any capture a bound lambda reads in place. A view capture in the same position is already accepted. | Fixed in sema: `sema_expression_lambda_bound_capture_escapes` treats a capture that holds a guard (`SharedGuard<T>`, Shared or Cell) like a view capture, so the bound lambda borrows the guard and does not escape, even beside a copyable capture. The same lambda returned, stored, or handed to a task is refused with E0236. Probes: case `cell_guard_bound_lambda` (accepted, O0/O1/O2; the returned form refused) and UI snapshots `LocalCellTiers/local_cell_guard_bound_lambda_called_reads` and `local_cell_guard_bound_lambda_returned_escapes`. |
| 2 | A lambda called where it is written reads a Cell guard | E0217 | Over-strict | Fixed earlier (`local_cell_guard_immediately_called_lambda_reads`) |
| 3 | A module static lent to a `^Int` write parameter (`bump(^count)`) | an earlier static-escape code | Over-strict | Already accepted on the current compiler. The old code is deleted. Pinned by `static_part` step `safe_borrow` |
| 4 | A write receiver's resource field refilled through a call that can stop | E0211 / E0201 | Not over-strict: the refusal is correct. A stop inside the callee would close the value twice. | The safe spelling is `mem.replace`. Pinned by `Tests/Cases/Memory/stop_refill_closes_once` |

These near misses were refused only because the probe was written wrong.
Each was rewritten; none is over-strict:

- Writing a field through a `^^` parameter without rebinding it `^`
  (E0205). A `^^` parameter is owned but read-only until rebound.
- Freezing `Shared{…}` (E1114). Freezing is refused by design because the
  lock-backed handle would keep shared mutation.
- Reading a split guard through `.get()`. Guard projections read through
  `.value`.

No over-strict rejection found here needs new syntax, so no ballot is owed.
