# Undo groups (`#UndoGroup("label") { … }`): whole-mechanism design review

Date: 2026-12-14
Card: #7026, criterion c1. Source items: proposal item P32 of the 2026-11-24 greenfield-language proposal, and attack C40 and Round 8 of that proposal's review. Both are uncommitted local proposal notes (untracked, ignored files), not files in the tree; this review restates what it uses from them.
Checkout read: `dev` at `743ace5c7a0` ("Batch-21 …"), with a clean tree.
Basis: static reading only; no probe was run. Each claim about Jet cites a file and line read at this checkout. Peer facts come from public documentation as remembered, not re-fetched for this review.
Rulings read: D-PATCH1 (`#Patchable` gives `T.Patch` with apply/diff/merge, and is Codable); D-REFLECT-EDIT1 (`parse_patch`; "undo is the existing diff"); D-UNDOKW1 (no `undo` keyword; `#Transact` is the reversal mechanism); D-RIGHTS1=C (the transaction rule "stays its own checker because it is a duty"; the same option text says "a compile-time block holds the row that allows only Mem"); D-ASSOC-PROJECTION1 (`S.Item` projection, ratified 2026-12-07); D-CONTEXT-READ2=A (2026-11-28: "Explicit source task-record reads add Context.Read at every tier, including build time"). D-CONTEXT-READ2 is the later ruling: it reverses the earlier implicit-context ruling and adds `Context.Read` to the compile-time row that D-RIGHTS1=C described as Mem-only. The shipped code follows it: `Core/Retry/Retry.jet:28-29, 49, 58` charges `Context.Read`, and `Docs/Spec/Reference/metaprogramming.md:280` puts task-context reads in comptime Tier 0.
Earlier review: `Docs/Audits/2026-12-05-undo-groups-review.md`, landed in `0be88c8eac6`. It gave a CONDITIONAL PASS with ballot B1 and rows R1–R8.

**Verdict: the 12-05 mechanism FAILS. The replacement in §3 is a CONDITIONAL PASS.** The 12-05 design rests on four claims the code refutes (§1.2):

- `#Transact` inside a wrap covers Shared writes made through calls;
- E0746 reaches the user's block through `call`;
- `T.Patch` can be written in a generic `History<T>`;
- the feature needs no compiler change.

The replacement drops `#Transact` from the group path. It makes the history's own journal the single source of undo, redo and abort. It needs three things before it can be built: the unbuilt `S.Item` projection, one new generated `#Patchable` member, and an owner ballot on the Core surface (§5.3).

## 0. Why c1 is still open

c1 asks for four things: an attack on the whole mechanism, every place the fact lives, the cutover list, and the copies the cutover deletes. The 12-05 review did list places and a cutover. But its mechanism cannot meet c3 ("a failed block leaves no partial group") for any state reached through a call, and its R5 fixture would fail. Its B1 ballot and rows R1–R8 also never became card rows: `tower card show 7026` shows only c1–c4 and no linked decision. This review replaces it as the c1 audit of record. §5 gives the rows and ballots to file.

## 1. Current state, grounded

### 1.1 Where the facts live today

| Fact | Where | State |
|---|---|---|
| Patch type and its operations | `Core/Encoding/Patchable.jet:51-123` (the `#Patchable` expansion) | `T.Patch` has one `f: F?` per field. `apply` builds a new `T` from `(patch.f ?? self.f).copy()` for **every** field (:103). `diff(new, old)` compares every field with `==` (:114). `merge` keeps self's set fields, so `later.merge(earlier)` gives later-wins (:90; header fixed by the 12-05 cutover). Generic structs are refused (E0336) and so are fn fields (E0337). |
| `#Patchable` bare marker | `Compiler/Prelude/Intrinsics.rows:123` (`bare_markers core.encoding.patchable { Patchable }`), read by `Compiler/JetFoundation/Source/Registry/CoreModules.jet:274-292` | Shipped |
| Patchable docs | `Docs/Spec/architecture.md:167`, `Examples/Types/Patchable.jet`, `Tests/UI/patchable_fn_field.*`, `Tests/UI/patchable_generic.*` | **`Docs/Spec/spec.md` has no `#Patchable` section.** A grep for `Patchable` under `Docs/Spec` finds only architecture.md. |
| Wrap markers | `Docs/Spec/Reference/metaprogramming.md:1123-1168`. Reference Core wrap: `Core/Retry/Retry.jet:34-53`. Shapes: E0980 (`Compiler/Prelude/Diagnostics.jet:14085-14103`); E0983 refuses return/break/skip out of a wrapped block (:14125-14143) | A marked block lowers to `M{…}.wrap(fn() -> R { body })`. `#Once fn()` wraps exist (metaprogramming.md:1126-1131). |
| Infallible bodies | `Examples/Basics/Functions/WrapMarkerInferredFailure.jet:14`; `Docs/Spec/spec.md:2193-2206, 2373` | A `fn() -> R F!` wrap infers `F`. A `T Never!` call supplies `T` in a plain value position, so an infallible group body should yield a plain value. Unproven for a block wrap: see row R9. |
| Context keys | `Compiler/Prelude/Markers.jet:717-740` (`#ContextKey`, `#Context`, `context.get`); `Examples/Concurrency/Context/TypedKeys.jet`; Core use at `Core/Log/Log.jet:1498` | Shipped. A spawned task inherits its parent's values. |
| `#Transact` | `Compiler/Prelude/Markers.jet:670-678` (`jumps: .Unwinding`); spec `Docs/Spec/spec.md:3315-3322` | See §1.2 F1 and F2 |
| `#Undo(inverse)` | `Compiler/Prelude/Markers.jet:304-312` | FFI compensation. A different meaning with a confusingly similar name (§4 A17). |
| `#Defer(.Err)` | `Docs/Spec/spec.md:2518-2565` | Runs on a propagated failure and on every stop: panic, trap, cancellation, deadline, `process.exit`, `os.stop`. |
| Slots and IDs | `Docs/Spec/spec.md:3371-3430`; `bare_names core.collections { …, ID, Slots }` at `Intrinsics.rows:119` | "A removed slot's index is never handed out again." So undoing a `remove` cannot bring back the same `ID<T>`. |
| Swap without copying | `Core/Mem/Mem.jet:887-906` (`swap: fn<T>(a: ^T, b: ^T) -[!Panic]>`, `replace`) | Shipped. Moves only, and cannot panic. |
| Associated-type projection | `Tests/UI/bound_projection_has_no_spelling.jet` + `.stderr` ("`S.Item` names no type … has no written spelling yet"); `Tests/Run/Generics/BoundAssociatedTypeInBody.jet` | A generic body can *use* associated-typed values but cannot *write* `S.Item`. D-ASSOC-PROJECTION1=A ratifies the spelling, but it is **unbuilt** at this checkout. A search of card criteria for "projection" and "S.Item" found no build row. |
| Editor grammar marker lists | Generated by `jet self devtools grammars` (`Compiler/JetCLI/Source/CLI/EditorGrammars.jet:1-12, 342-370`) from `Compiler/Prelude/Markers.jet` plus `CORE_BARE_MARKERS`; guarded by `Tests/Guards/grammar.jet:39-49` | `UndoGroup` appears in none of the four lists (`Tools/Editors/jet.tmGrammar:300`, `Vscode/Syntaxes/jet.tmLanguage.json:300`, `TreeSitter/grammar.js:24`, `Zed/languages/jet/highlights.scm:100`). They are **generated, never hand-edited**. |
| Core module registration | `Core/package.jet:7-12` (layer table); `Compiler/Prelude/Core.rows:254-255` and `CoreUnits.rows:137` (the `core.retry` pattern, derived by `Tools/Agent/CoreRows.jet`); `Docs/Spec/Reference/core-library.md:691, 3380` | No `core.undo` yet |
| Other undo copies (the same fact, hand-rolled) | `Examples/Metaprogramming/Reflection/ReflectedInspector/Engine/engine.jet:53-88` (its own `Patch`, `undo`, `redo`) and `run.jet:48-53`; `Jetpack/Provider/Batteries/ui/ui.jet:37-38, 167-375` (`EditorState.undo/redo: [String]` whole-text snapshots; `undo` :281, `redo` :301) | Two hand-made stacks |
| Different meanings with the same word | `Core/Term/Term.jet:1033, 1098, 1308-1341` (TermUndo: restoring the terminal mode); `Tools/CanvasTest/EditScenarios.jet:282` and `Docs/Spec/Reference/canvas-protocol.md` (canvas protocol undo depth) | Not this fact. Keep them. |
| False claim | `Docs/Research/2026-12-01-ten-x-per-domain-specialization-analysis.md:415, 425-426, 578` | Says `#UndoGroup` shipped. It has not. |
| Typed key paths and patches | `Docs/Audits/2026-12-12-typed-key-paths-design-review.md` (B5: `T.Patch.set(path: KeyPath…)`) | Adjacent. It must not add a second patch-writing path (§4 A16). |

### 1.2 Findings that refute the 12-05 design

**F1. A wrapped `#Transact` begins no STM, so calls are not covered.** Sema `sema_stmt_check_transaction_core` (`Compiler/JetSema/Source/Sema/Statements/Assignments.jet:791-836`) creates the `stm` local only when the body *lexically* touches Shared. Both `sema_stmt_tree_expr_touches_shared` (:390-428) and `sema_stmt_row_touches_shared` (:578-628) return false for `.Call`, `.IndirectCall`, `.MethodCall` and `.Lambda`. IR `ir_transact` (`Compiler/JetIR/Source/BuildTransact.jet:26-63`) calls `jet_rt_native_stm_begin` only when `stm != None`. The runtime decides at run time whether to buffer an edit: `jet_rt_native_shared_edit` (`Compiler/JetRuntime/Source/Shared.jet:335-342`) asks `reactive_stm_current()` (TLS `stm_key`, `Reactive.jet:895-898`). If nothing began an STM, the write commits at once. So `#Transact { call() }` inside a Core wrap, and equally a user's `#Transact { helper(shared) }`, neither buffers nor rolls back Shared writes made through a call. That contradicts `spec.md:3315-3322` and the 12-05 A2 claim. Every Shared `#Transact` case in `Tests/` touches Shared lexically (for example `Tests/Cases/Globals/SharedHolderTransactionAndCancellation.fixture/run.jet`), so no test catches this. **This is a pre-existing `#Transact` defect, separate from this card** (gap G1).

**F2. E0746 does not reach the user's block through a wrap.** `Compiler/JetSema/Source/Sema/Effects/Checks.jet:11924-11935` states it directly: "A lambda's body and a call through a function value are no call of the block". The wall gate `sema_effect_check_transaction_wall` (:1918-1931) returns `Val(true)` when the row is absent or the wall depth is 0. That depth is lexical (Assignments.jet:808). Pass-through restrictions (`Compiler/JetSema/Source/Sema/Effects/PassThrough.jet`, `SemaEffectPassRestriction`, checked at Checks.jet:1886) carry only `#FX` caps and `-[!E]>` denials, never the transaction wall. Checks.jet:962-972 adds that Core records no erased calls. So the 12-05 R5 fixture ("E0746 … reached through call") would fail. Making it pass is a compiler change (gap G2).

**F3. STM staging clones the whole cell and serializes everything.** On the first edit, `stm_clone` / `coll_slot_clone` (`Compiler/JetRuntime/Source/SharedTransactions.jet:130-177`) clone the whole cell. With `Shared<Slots<T>>`, every group would clone the whole document, which is O(document) per group. `stm_gate_enter` (:29-50) holds a process-wide gate "from begin through commit/rollback, including all body execution", so every group in the process would serialize. Even with F1 fixed, `#Transact` is the wrong engine for document undo.

**F4. `T.Patch` cannot be written in a generic signature.** `Tests/UI/bound_projection_has_no_spelling.stderr` gives `Jet.UnknownType: S.Item names no type`. The 12-05 `History<T: Undoable>` needs `T.Patch` in `edit`'s parameter and in its entry storage. Its §5.1 claim that "associated types exist, so `Patch: type` closes the gap" is false today. D-ASSOC-PROJECTION1=A makes the spelling legal once built. Until then, the only spellings are a two-parameter `History<Shape, Shape.Patch>` (redundant, and greenfield churn once the projection lands) or type erasure (an allocation per entry). Recommendation: **block the build on the projection** (gap G3), not on an interim API that would be deleted later.

**F5. "Return `call()` unchanged when nested" breaks c3.** c3 says nested groups merge into the outermost *and* a failed block leaves no partial group. Suppose an inner `#UndoGroup` fails and the outer body handles that failure (`!!`, or `#Retry` inside the group). The inner block's edits stay in the outer step, so the failed block left a partial group. The inner wrap has to be a **savepoint**, as in SQL `SAVEPOINT`/`ROLLBACK TO`, not a no-op. The 12-05 design has no savepoint, and nested `#Transact` cannot provide one (it flattens).

**F6. Undoing add/remove is unsound on raw Slots.** spec.md:3371-3430 says a removed index is never reused. A history that calls `Slots.remove` cannot redo the add, or undo the remove, under the same `ID<T>`. The 12-05 design covers only edits. An editor's "Delete 3 objects" is as common as "Move 3 objects".

**F7. Marker groups cannot take parameters.** `Tests/Cases/MarkerGroupsModules/groups_require_two_members_no_parameters_and_no_hidden_forbidden_kinds.case` gives E0999 for a group with fields. So `#UndoGroup("label")` cannot be a marker group that includes `#Transact`. It has to be a wrap struct, as 12-05 also concluded.

**F8. `apply` and `diff` are the wrong primitives for a history.** Each edit through `apply` deep-copies every field of `T` (Patchable.jet:103), so moving a shape that owns a 10k-point path copies the path. Undo and redo copy it again. `diff` copies the changed fields once more to build the inverse. Peers pay O(1) or O(path) per edit (§2). A history built on `apply` would lose the peer floor on any large entity, and its abort would allocate in the middle of an unwind (§4 A3).

## 2. Strongest existing solutions

| System | Mechanism | What Jet takes | What Jet rejects |
|---|---|---|---|
| Cocoa `NSUndoManager` | `beginUndoGrouping`/`endUndoGrouping` nest, and only the outermost group becomes a step. `undoNestedGroup` reverts an open group on cancel. `levelsOfUndo` sets the limit. Empty groups are dropped. Run-loop auto-grouping. | Outermost-merge, abort through the same inverse records, empty groups make no step, a limit in steps | Unbalanced begin/end calls (a block scope makes them impossible); closures registered as inverse records (Jet stores typed patches) |
| Swift `UndoManager.registerUndo(withTarget:handler:)` | The inverse is a closure registered at mutation time | Record the inverse at the moment of the edit | Closure capture of mutable targets (a lifetime hazard; Jet stores data, which is also Codable) |
| Qt `QUndoStack` | `beginMacro`/`endMacro`, `QUndoCommand::mergeWith` (an id-based merge of consecutive commands), `setUndoLimit`, `QUndoGroup` (one active stack per document) | One stack per document; a limit; merging as optional compaction | `mergeWith` as a required protocol; unbalanced macro calls |
| ProseMirror `prosemirror-history` | Steps carry inverted maps. `newGroupDelay` groups by time. `closeHistory` forces a boundary. `depth` limit. | Inverse stored per step; explicit boundary | Grouping by time (hidden and nondeterministic; Jet groups by scope) |
| Immer `produceWithPatches` | Returns forward patches and inverse patches from one recipe; structural sharing | **Forward and inverse produced by the same write**, with no second diff pass | JSON-path patches (Jet's are typed) |
| SQLite rollback journal / ARIES undo log | Before-images are logged as writes happen; rollback replays them newest-first; savepoints are log marks | Journal of before-images, newest-first abort, **savepoint = mark** | WAL durability (out of scope: in memory) |
| PostgreSQL `SAVEPOINT` / `ROLLBACK TO` | A nested failure reverts only the nested work; the outer transaction continues | The nested-failure semantics c3 needs | — |
| Yjs `UndoManager` / Automerge | Tracks only changes from local origins; `captureTimeout` merges; stack-item events | Undo reverses only this history's edits | Multi-user undo (non-goal: §4 A15) |
| Rust RAII guards (`scopeguard`, `Transaction` drop) | The guard's `Drop` rolls back unless committed | Cleanup on every exit path (Jet: `#Defer(.Err)`) | A guard value the user must hold. Jet's block scope cannot be leaked or forgotten. |

The strongest prior art is Cocoa's group model with ARIES-style before-image journaling and SQL savepoints. Every peer keeps undo in the **document's own log**. None of them routes it through a general STM.

## 3. The mechanism

### 3.1 One sentence

A `History<T>` owns its values and an undo journal of typed patches. `#UndoGroup("label") { … }` is a Core wrap marker that opens (or joins) a group token carried in the task context. Every `History.edit` inside the block journals the displaced values under that token. The block's end seals one labeled step per touched history. A failure or stop rolls the journal back to the block's savepoint.

### 3.2 Parts

1. **`swap`, one new generated `#Patchable` member (ballot B1.b).** `swap: fn(^self, patch: ^T.Patch) -[!Panic]>`. For each field set in the patch, it exchanges the value in `self` with the value in the patch through `core.mem.swap` (`Core/Mem/Mem.jet:887`). Afterwards `patch` holds exactly the displaced old values. The cost is O(set fields), with no allocation, no copy and no panic. `apply` is then redefined as `copy + swap`, so the field write lives in one place. `diff` and `merge` stay as they are for D-PATCH1's other uses. D-REFLECT-EDIT1's "undo is the existing diff" keeps its *meaning*: the swapped-out patch restores the same state as `diff(before, after)`. The only difference is that it can also carry fields whose value did not change, and swapping those back is the identity. Changing the *mechanism* is why B1 has to be ratified.
2. **`History<T: Patched>` in a new `core.undo`** (`Core/Undo/Undo.jet`, data layer). `Patched` is a placeholder name (B1.b): a trait `{ Patch: type, swap }` that lives in `core.encoding.patchable`, whose `#Patchable` expansion implements it. The dependency then runs one way, from history to patch; in the 12-05 design the patch derive knew about undo. Writing the bound's `T.Patch` needs the projection (G3). The history is a handle whose state is a `Shared` record: `Slots<Entry<T>>` (value plus a `live` flag), `done: [Step]`, `undone: [Step]`, `open: OpenStep?`, `limit`. `Step` is `{label: String?, entries: [Change]}`, and `Change` is a named enum in `core.undo` with the cases `Edit(id, patch)`, `Add(id)` and `Remove(id)`.
   - `edit(id, patch)`: swap the patch into the value and journal the displaced patch. Returns false for a dead ID, or when the one-open-token rule (part 3) refuses it.
   - `add(value) -> ID<T>?`: journals `.Add`. Returns `None` when the one-open-token rule (part 3) refuses it.
   - `remove(id)`: clears `live` (a **tombstone**) and journals `.Remove`. The ID stays stable. Storage is really freed (`Slots.remove`) only when no step can revive the entry: when the step that removed it falls off the limit, or when a redo branch holding its add is cleared.
   - `undo()` / `redo()`: walk one step's entries newest-first or oldest-first. Each `.Edit` is undone and redone by **the same swap**, because swapping twice is the identity. Each returns `Bool`. Both are refused (they return false and do nothing) while this history has an open step.
   - `undo_label()` / `redo_label()`: return `String?`. `get(id) -> T?` returns a copy, and `has(id)` reads `live`. No mutable view escapes, so every change goes through the journal.
3. **The group token.** `#ContextKey undo_group: UndoGroupToken?{None}` (the form `Examples/Concurrency/Context/TypedKeys.jet:15` uses). A token is `{serial: Int, label: String, seq: Shared<Int>, members: Shared<[HistoryRef]>, state: Shared<UndoGroupState>}`, where `UndoGroupState: enum {Open, Sealed, Aborted}` is a named Core enum in `core.undo`. Each history records the token serial and `seq` on every entry it journals while a token is open. **A history never references the token**, so there is no Shared cycle (I1).
   - **One open token per history.** A history's `open` step belongs to exactly one token serial. While it is open, an `edit`, `add` or `remove` that carries a different token, or no token, returns false (`add` returns `None`) and journals nothing. Without this rule, two groups would interleave entries in one `open` step and abort would lose another group's edit (§4 A24).
4. **The wrap**, shaped like `Core/Retry/Retry.jet:34-53`, with `#Once` so a body may move its captures:
   - Outermost (the context holds no open token): build the token; `#Defer(.Err) { token.abort_to(0) }`; run `#Context(undo_group: token) { call()! }`; then `token.seal()`. Seal closes every member's open step into one `done` step under the label, clears that member's `undone` (freeing tombstones only the redo branch could revive), and enforces the limit. An empty member step makes no step.
   - Nested (an open token is present): `mark: token.seq`; `#Defer(.Err) { token.abort_to(mark) }`; return `call()!` under the same token. A successful inner block therefore merges into the outermost step (c3). A failed one reverts only its own entries, even when the outer body handles the failure (F5).
   - `abort_to(mark)`: snapshot `members` under the token lock, release it, then for each member reverse the entries with `seq > mark`, newest-first, under that member's lock. Locks are never nested, so there is no edit/abort lock-order cycle (§4 A9). Reversal is a `swap` or a flag flip, so abort cannot allocate or panic in the middle of an unwind.
5. **Edits outside any group** are each a one-change step with no label, when the history has no open step. An edit whose token is `Sealed` or `Aborted` also becomes its own step (§4 A5). If another group holds the history's open step at that moment, either edit is refused by the one-open-token rule.
6. **Inferred rows.** The history's state is a `Shared` record, and every `Shared` protocol access other than the wait-free scalar `read`/`get`/`set`/`replace` rail and `try_guard_*` infers `Time.Wait` (`Compiler/JetSema/Source/Sema/SharedAccess.jet:180-197`). So, as sketched, `edit`, `add` and `remove` infer `-[Time.Wait, Context.Read]>` (the history lock plus the `undo_group` read), plus `Mem.Alloc` for the journal push. `undo` and `redo` infer `-[Time.Wait]>` plus `Mem.Alloc` when a step moves between lists. The execution-contexts review (2026-12-14, §2.2 and 4.1) proposes a `NoSuspend` bundle that denies `Time.Wait` and `Mem.Alloc`, so code under that bundle, such as a realtime or interrupt callback, could not call any `History` operation. This is intended: undo is document state, not realtime state. R3's golden records the actual rows.

### 3.3 Example (proposed surface, subject to B1)

```jet
use { undo: core.undo }

#Patchable
Shape: struct {
    x: Int,
    y: Int,
    name: String,
}

nudge: fn(doc: undo.History<Shape>, ids: [ID<Shape>], dx: Int) {
    #UndoGroup("Move {ids.len()} objects") {
        loop id in ids {
            at: doc.get(id) ?? skip
            doc.edit(id, Shape.Patch{x: at.x + dx})
        }
    }
}

run: fn() {
    doc: undo.History<Shape>.new(limit: 100)
    a: doc.add(Shape{x: 0, y: 0, name: "a"}) ?? return
    b: doc.add(Shape{x: 5, y: 5, name: "b"}) ?? return
    nudge(doc, [a, b], 10)
    print(doc.undo_label() ?? "none")   // Move 2 objects
    doc.undo()
    print(doc.get(a)?.x ?? -1)          // 0
    doc.redo()
    print(doc.get(b)?.x ?? -1)          // 15
}
```

Note: `skip` inside a wrapped block is E0983 only when it leaves the block. Here it continues the inner `loop`, which R9's example must prove.

### 3.4 Why this is one mechanism (I8) and not a second `#Transact`

`#Transact` reverses *arbitrary memory* through STM snapshots. `History` reverses *its own document* through its own journal. Undo, redo and group abort all run on that one journal through one primitive (`swap`), so there is no second rollback engine for the same state. D-PATCH1 names "an undo stack" as a patch use case. D-UNDOKW1 rejected a *language keyword* for undo and leaves library history open. A user who also wants Shared memory outside the history rolled back nests `#Transact` inside the group. That nesting will be sound once G1 is fixed.

## 4. Attack matrix

| # | Attack | Result | Mitigation or disposition |
|---|---|---|---|
| A1 | Unbalanced begin/end (the classic Cocoa bug) | Impossible: the block scope is the group, and E0983 forbids jumping out | None needed |
| A2 | The body fails after editing 2 of 3 objects | `#Defer(.Err)` → `abort_to(0)` reverts both edits newest-first, and the history equals its pre-block state (c3) | Fixture `undo_group_failure_leaves_history_unchanged` (R4) |
| A3 | A panic, cancellation, deadline or `process.exit` in the middle of the block | `.Err` defers run on every stop (spec.md:2518-2565). Abort is swaps and flag flips: no allocation, no panic, bounded by the entries made. | Fixture with a panic and with task cancellation (R4). A hard kill loses only in-memory state, which is consistent. |
| A4 | Nested groups, inner failure handled by the outer body (F5) | The savepoint reverts only the inner entries. The outer group seals with the rest under the *outer* label. | Fixture `undo_group_nested_savepoint` (R5) |
| A5 | A task spawned in the group outlives it, then edits | The context token is inherited, but its state is `Sealed`/`Aborted`, so the edit becomes its own step and never reopens a sealed step | Fixture (R6). Documented as "a group holds what finished inside it". |
| A6 | A task edits concurrently *inside* an open group, then the group aborts | The task carries the same token, so its journaled entries carry the serial and are reverted. An edit landing after abort becomes its own step (A5). | Same fixture, joined and unjoined variants |
| A7 | Two groups with the same label | Group identity is the serial; the label is display only, so two steps result | Fixture (R6) |
| A8 | One block edits two histories | One step per history, both under the label. Undo on one does not undo the other (Qt `QUndoGroup` model). | Documented: one history per document. Cross-document undo is a non-goal. |
| A9 | Lock order: edit holds history → registers with token; abort holds token → each history | Deadlock risk | Edit registers with the token *before* taking the history lock. Abort snapshots members and releases the token lock first. No nested locks. Code review row R7. |
| A10 | Add/remove inside a group (F6) | Tombstones keep IDs stable across undo and redo | Fixture `undo_add_remove_keeps_id` (R8) |
| A11 | Memory grows without bound | `limit` counts steps, and tombstones are freed when their reviving step drops or the redo branch clears. The open step is never dropped. | Fixture: limit 2, three groups, the oldest is gone and its tombstones are freed (leak check under I1) |
| A12 | Cost per edit (F8) | One context read, one token register (cached last member), one history lock, a swap of O(set fields), and one entry push (amortized). There is no copy of `T`. The lock and the context read are visible in the row: `edit` infers `Time.Wait` and `Context.Read` (§3.2 part 6). | Measure with `jet perf` against a `Qt`-style command stack on a second program (AGENTS "general root fixes"). Recorded, not gated (architectural card). |
| A13 | Swap on fields whose value did not change bloats the inverse patch, and Codable output differs from `diff` | Undo results are identical; only the serialized inverse differs | State in docs. Optional compaction via `merge` later; no criterion now. |
| A14 | I9: every tier | No STM and no compiler intrinsic, only Shared, Context and Defer, which already run on O0/O1/O2/web | Golden on O0, O1, O2 and web (R10). **Comptime applies.** The rows are `Time.Wait`, `Context.Read` and `Mem.Alloc` (§3.2 part 6). `Context.Read` is a Tier 0 comptime effect (D-CONTEXT-READ2=A; `metaprogramming.md:280`). Compile-time code runs as native O0 over the program's runtime, so Shared cells, tasks and scope guards work while building (`metaprogramming.md:72-83`). One limit: a compile-time value must be data (`metaprogramming.md:85-93`), so a `#run` uses a `History` inside one `#run` and keeps only the data it returns. R10 proves this. |
| A15 | Multi-user or collaborative undo | Out of scope; Yjs-style origin tracking is a different mechanism | Non-goal, stated in the spec |
| A16 | Typed key paths add `T.Patch.set(path)`, a second way to write fields | That would be a second writer | B5 of the key-path review must build on `swap` (cross-row) |
| A17 | `#UndoGroup` vs `#Undo(inverse)` vs D-UNDOKW1: three "undo" names | Confusion only; the meanings differ | The spec section disambiguates in one sentence. B1.e offers a rename option. |
| A18 | E0746 (irreversible effects inside a group) | Not required by c1–c4 and unenforceable through a wrap today (F2) | Ballot B2: either a stated non-goal ("a step reverses exactly the history edits it holds") or a compiler change that adds a transaction-wall kind to `SemaEffectPassRestriction` |
| A19 | Dynamic label `"Move {n} objects"` | Unproven: no wrap example interpolates a run-time argument | R9 proves it on every tier, or it goes to the ballot |
| A20 | Infallible body under a `fn() -> R F!` wrap | Should infer `F = Never` (spec.md:2373); unproven for a statement-position block | R9 |
| A21 | Reactive UI sees intermediate states during a group | Renders scheduled after the handler see only final state. A concurrent reader can see intermediate values, and abort emits edit-then-revert notifications. | Documented limit. Wrap in `#Transact` for atomic visibility once G1 lands. |
| A22 | The 12-01 research note says `#UndoGroup` shipped | False | A dated erratum line in the same change (research keeps dated findings) |
| A23 | Generic `#Patchable` structs are refused (E0336), so a `History<Box<T>>` is impossible | Accepted: same limit as D-PATCH1 | None |
| A24 | Two tasks, each inside its own `#UndoGroup`, edit one `History` at once | With a single `open: OpenStep?` per history (§3.2 part 2), both groups' entries would interleave in one open step. Reversal is swap-based, so if group B edits field `x` after group A did and A then aborts, A's before-image is swapped over B's value. B's edit is lost, and the order of undo and redo for the merged step is undefined. | The one-open-token rule (§3.2 part 3): the second group's edit returns false and journals nothing. Fixture `undo_group_concurrent_groups_one_history` (R13): two tasks, two groups, one history; the second group's edits are refused, A's abort restores exactly A's before-state, and B's retry after A ends lands as its own step. |

## 5. Verdict, cutover and gaps

### 5.1 Verdict

The 12-05 mechanism (`#Transact` inside the wrap, no compiler change): **FAIL** on F1, F2, F4 and F5.
This mechanism: **CONDITIONAL PASS**. Conditions:
- G3 (the projection) is built;
- B1 is ratified;
- rows R1–R13 are filed on the card;
- G1 and G2 are carded on their own owners. They do not block this card, because this mechanism does not depend on them.

### 5.2 Binding cutover

| Action | Path | What |
|---|---|---|
| Add | `Core/Undo/Undo.jet` | `UndoGroup` wrap marker, `History<T>`, `UndoGroupToken`, the `undo_group` context key |
| Modify | `Core/Encoding/Patchable.jet:51-123` | Declare the `{ Patch: type, swap }` trait (named in B1.b) and implement it in the expansion. Generate `swap`. Redefine `apply` as copy + swap (one field writer). |
| Modify | `Compiler/Prelude/Intrinsics.rows` (after :124) | `bare_markers core.undo { UndoGroup }` |
| Modify | `Core/package.jet:10` | `core.undo` in the `data` layer (it depends on `core.collections` and `core.encoding`) |
| Regenerate | `Compiler/Prelude/Core.rows`, `CoreUnits.rows` | via `Tools/Agent/CoreRows.jet`; never hand-edit |
| Regenerate | the 4 editor grammar files | `jet self devtools grammars`; never hand-edit; guard `Tests/Guards/grammar.jet` |
| Modify | `Docs/Spec/spec.md` | New section on patches, histories and undo groups. It also covers the missing `#Patchable` section, the one-open-token rule, the inferred rows and comptime use inside one `#run`. |
| Modify | `Docs/Spec/Reference/core-library.md` (near :691 and :3380) | `core.undo` entry and section |
| Modify | `Docs/Spec/Reference/metaprogramming.md:1123-1168` | `#UndoGroup` as the second Core wrap example |
| Modify | `Docs/Spec/architecture.md:167` | Add the `swap` member, and a `core.undo` row |
| **Delete a copy** | `Examples/Metaprogramming/Reflection/ReflectedInspector/Engine/engine.jet:53-88`, `run.jet:48-53` | Remove its own `Patch`/undo/redo and use `core.undo.History`. Update the golden with a reason. |
| **Delete a copy, or record a ballot** | `Jetpack/Provider/Batteries/ui/ui.jet:37-38, 167-375` | `EditorState` text-snapshot undo moves to `History`, or the Jetpack owner records why text undo stays separate (B3) |
| Modify | `Docs/Research/2026-12-01-ten-x-per-domain-specialization-analysis.md:415` | Dated erratum |
| Keep | `Core/Term/Term.jet` TermUndo, `Tools/CanvasTest`, `canvas-protocol.md` | Different meanings |
| Add | `Examples/Types/UndoGroups.jet` + `.out` | Golden on O0, O1, O2 and web, plus a comptime case using a `History` inside one `#run` |
| Add | `Tests/Cases/Undo/…` (the R4–R9 fixtures) | See below |
| UI snapshots | none | Refusals are run-time `Bool` results. A new compile diagnostic would need a code and a snapshot (I4). |

### 5.3 Rows to file on the card (each one is a gap → criterion)

- **R1** Block the build on G3 (the D-ASSOC-PROJECTION1 build). No interim two-parameter history.
- **R2** `#Patchable` generates `swap` with no allocation and no panic, and `apply` = copy + swap. Proof: cases on every tier, plus the existing Patchable golden unchanged.
- **R3** `History` edits, adds and removes, with undo and redo per step. Proof: golden.
- **R4** A failure, a panic or a cancellation in a group leaves the history equal to its pre-block state, with the redo list untouched. Proof: cases on every tier.
- **R5** Nested savepoint: a failed inner group that the outer body handles reverts only its own entries.
- **R6** Same-label groups make two steps; a task's edit after the seal makes its own step.
- **R7** The lock-order code review (A9) is recorded.
- **R8** Undoing and redoing add/remove keeps the `ID<T>`, and tombstones are freed when their step drops (I1 leak check).
- **R9** A dynamic label and an infallible body each give a plain value, on every tier.
- **R10** The example golden on O0, O1, O2 and web, plus a comptime case that uses a `History` inside one `#run` and keeps only the data it returns (A14).
- **R11** The ReflectedInspector copy is deleted.
- **R12** The spec, the reference pages, the regenerated grammars and the research erratum land in the same change.
- **R13** Concurrent groups on one history: the one-open-token rule holds, and a fixture proves that an abort never overwrites another group's edit (A24).

### 5.4 Ballots

- **B1** (replaces the 12-05 B1): (a) module `core.undo`; (b) the generated `swap` member as public `#Patchable` surface (the alternative, diff + apply, costs O(|T|) copies and allocates during abort); (c) the `History` API names, its `Bool` refusals and the one-open-token rule; (d) tombstone add/remove in scope, or edits only; (e) ratify the `#UndoGroup` marker name itself on Tower, as every user-typable marker requires (I7): keep `#UndoGroup`, or rename it away from `#Undo`. Until B1.e is ratified, the marker is not buildable.
- **B2**: refusing irreversible effects inside a group. Non-goal (recommended), or a compiler change to the pass-through wall.
- **B3**: whether the Jetpack ui `EditorState` undo moves to `core.undo` (recommended for I8).

### 5.5 Separate defects (card on their owners, not here)

- **G1**: `#Transact` must begin an STM whenever its body makes any call that may edit Shared, not only on a lexical touch (Assignments.jet:390-428, 578-628, 791-836; BuildTransact.jet:26-63). Proof: a Shared write through a helper rolls back on O0, O1, O2 and web.
- **G2**: the E0746 transaction wall does not reach through pass-through closure parameters (Checks.jet:1886, 1918-1931, 11924-11935).
- **G3**: D-ASSOC-PROJECTION1 has no build criterion that I could find. `Tests/UI/bound_projection_has_no_spelling.*` still refuses `S.Item`.

## 6. As built, 2026-12-24

The ratified ballot kept this mechanism. The build differs from §3 in these points; none is easier than what §5.3 asks.

- **How a group ends.** A group is a label and one state (open, done, aborted) that every history it touched reads at its next operation. There is no token registry and no list of touched histories: ending a group touches no history, so a panic or a cancel needs only the one write of its `#Defer(.Err)`.
- **Lock order (R7).** A history holds its own lock while it asks a group's state, and it asks with a read that never waits; a state being written counts as open. A group writes its state without holding any other lock. So no two locks are ever waited for at once, and no cycle is possible.
- **Names.** The trait every `#Patchable` type implements is `Patched { Patch, swap }`. `#Undo(inverse)` on foreign functions is now `#Compensate(inverse)`, so the two meanings share no word.
- **`apply`** is a copy with the patch swapped in: one writer of a patch's fields (R2).
- **Attack: two histories of one type in one group.** Each history keeps its own marks, so each gets its own step (case `undo_steps_on_every_tier`).
- **Attack: an outside change while a group is open.** It is refused, so taking the group back never overwrites it (A24; case `undo_groups_across_tasks`).

Compiler causes found and fixed on the way, each with its own case: a type whose field is `T.Patch` lost its copy and crossing facts and the failure type of a block that captured it; a `Slots<T>` that only generic code names stopped the build; a wrapped block that can't fail was refused; an associated type that names itself overflowed the compiler's stack; compile-time code could not call a bound's method from a generic type's method.

### 6.1 Where each condition of §5.1 stands

- **G3** is built (D-ASSOC-PROJECTION1) and **B1** is ratified (D-UNDO-GROUP1).
- **R1–R13** did not become criteria of their own; each is part of a criterion the card already has, and is proven here:

| Row | Criterion | Proof |
|---|---|---|
| R1, R3 | c2 | `core.undo` is generic over `T: Patched` alone; golden `Examples/Types/UndoGroups` |
| R2 | c2 | case `patch_swap_on_every_tier`; the Patchable golden is unchanged |
| R4, R5 | c3 | cases `undo_steps_on_every_tier`, `undo_groups_across_tasks`, `undo_nested_groups_end_every_way` |
| R6, R8, R9 | c2 | case `undo_steps_on_every_tier` |
| R7 | c1 | "Lock order" above |
| R10, R12 | c4 | the example's golden, its web case, the comptime half of `undo_steps_on_every_tier`; spec, reference, grammars |
| R11 | c1 | `ReflectedInspector` and the ui battery use `History` |
| R13 | c3 | case `undo_groups_across_tasks` |

- **G1 and G2** are older faults of `#Transact`, not of this mechanism, and were not on the board when this review first said so. G1 belongs to the open criterion that a `Shared` write inside `#Transact` rolls back on every exit; G2 to the one rule for execution contexts, whose diagnostic names the call path to an uncovered effect.
- **Registry.** `#UndoGroup` is a marker declared by a Core library, as `#Retry` is, so its word stands in `Compiler/Prelude/Intrinsics.rows` and its meaning in the syntax dictionary; `Compiler/JetFoundation/Data/Syntax/` lists only words the language itself owns.
