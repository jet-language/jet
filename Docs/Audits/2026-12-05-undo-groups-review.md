# Adversarial Design Review: Undo Groups over Patches — `#UndoGroup("label") { … }` (`#7026` / P32)

- **Date:** 2026-12-05
- **Card:** `#7026` — *`#UndoGroup("Move 3 objects") { }` gathers the patches made inside into one undo step* (Proposal item P32, `Docs/Proposals/2026-11-24-greenfield-language.md`; first review `Docs/Audits/2026-11-24-greenfield-language-review.md` §C37, §C39, §C40 and Round 8 "Undo groups with transactions")
- **Audited baseline:** the a47 card worktree at commit `f73530c55ea` plus its uncommitted tree
- **Verdict:** **CONDITIONAL PASS — build after one owner ballot (B1), using the mechanism in §5 and rows R1–R8.** B1 decides the public surface: the new Core module, its history type, and the trait that lets generic code reach a `#Patchable` type's patch. Nothing in the mechanism needs a compiler change. The marker is a Core wrap marker, its failure rule is the existing `#Transact`, and the bare spelling `#UndoGroup` comes from the existing `bare_markers` row.

---

## 1. Executive Summary

P32 promises editors grouped undo built on the existing patch type: every patch made inside `#UndoGroup("label") { … }` becomes one labelled step that undoes and redoes as a unit. Nested groups merge into the outermost one, and a failed block leaves no partial group. The idea holds. The first review already settled the two hard semantic questions: an undo group refuses effects it cannot take back by the same rule as `#Transact` (C37, Round 8), and the history is bounded (C40). As the card text reads, though, it cannot be built against the live tree, for four reasons:

1. **F1 — nothing "makes" a patch.** `#Patchable` (`Core/Encoding/Patchable.jet`) generates `T.Patch`, `t.apply(patch) -> T`, `T.diff(new, old) -> T.Patch` and `patch.merge(other)`. All of them are pure value functions. `apply` returns a new `T` and records nothing, and a patch carries no identity of the value it was made for. So no seam exists where a block marker could "gather the patches made inside". A history that owns the edited values and applies each patch itself is the only place a patch can be recorded and later reversed. No such history exists in Core.
2. **F2 — generic code cannot reach a patch.** The `#Patchable` members are inherent methods generated per type, and no trait names them. So a Core history cannot be generic over "any patchable type". Associated types do exist (`ExpandItems { Data: type, … }`, `Core/Prelude/Prelude.jet:1283`), so a trait with `Patch: type` closes the gap. That trait is new public API.
3. **F3 — `merge` composes in one direction only.** `merge` keeps `self`'s field when it is set (`if self.f == None { other.f } else { self.f.copy() }`). A group that applies `p1` and then `p2` has the forward step `p2.merge(p1)` (the later edit wins) and the inverse step `inv1.merge(inv2)` (the earliest state wins). Neither the marker's doc nor the reference page says which side wins. Every hand-written undo stack would have to rediscover this. The history must do the composition, and the docs must state the rule.
4. **F4 — "a failed block leaves no partial group" needs rollback, not just discard.** If the group's records were dropped but the edited values kept their changes, the document would differ from what the history can undo to. That is worse than a partial group. `#Transact` (`Docs/Spec/spec.md:3499-3528`) already gives exactly the needed rule: `Shared` writes are buffered, and every exit other than a clean end rolls back. So the group must run its body as a transaction over a history held in `Shared`. The first review chose the same answer ("Undo groups with transactions … one rule (C37) serves both").

Two further findings shape the cutover:

- **F5 — "undo" already means transaction compensation.** `#Undo(inverse)` (`Compiler/Prelude/Markers.jet:298`) names the compensating function that a `#Transact` rollback calls for a foreign binding. Under this design an `#UndoGroup` is a `#Transact`. So a foreign call with `#Undo(inverse)` is allowed inside a group and is compensated when the group fails. A later *user* undo of that step does not call the inverse, because the step holds only patches. The rule, stated in §5.4, is: an undo step reverses exactly the patches it holds.
- **F6 — a research note already claims the feature shipped.** `Docs/Research/2026-12-01-ten-x-per-domain-specialization-analysis.md:415` says "`#UndoGroup` (`#7026`) already provide[s] first-class undo primitives". It does not exist (no hit for `UndoGroup` outside Tower and that note). Research notes are dated and are not edited, but the spec and reference pages must not repeat the claim until R1–R8 land.

The mechanism in §5 builds every criterion:

- a Core wrap marker;
- a `#ContextKey` that carries the open group;
- one bounded history type that owns its values in `Shared` and does the composition;
- a trait with an associated `Patch` type, implemented by the `#Patchable` expansion;
- the body run inside `#Transact`.

---

## 2. Strongest Existing Solutions & Primary-Source Lessons

| System | Primary source | Mechanism | Lesson for `#7026` |
|---|---|---|---|
| **Cocoa `NSUndoManager`** | Apple, *Undo Architecture* / `NSUndoManager` reference (`beginUndoGrouping`, `endUndoGrouping`, `groupsByEvent`, `levelsOfUndo`) | Registered inverse operations. Groups nest, and "an undo group nested inside another is undone as part of the outer group". By default it groups per run-loop event. A limit bounds the history. | Nested groups merge into the outermost, as criterion 3 says. The begin/end pair is the hazard: an unbalanced `endUndoGrouping` is a classic crash. A block marker removes the pair (first review C39: "No push/pop pairs in standard APIs"). |
| **Qt `QUndoStack`** | Qt docs, `QUndoStack::beginMacro`/`endMacro`, `QUndoCommand::mergeWith`, `setUndoLimit` | Command objects with `undo`/`redo`. Macros group commands, and `mergeWith` coalesces consecutive commands with the same id. | Grouping (macro) and coalescing (merge) are different. P32 is grouping only. Coalescing typing bursts is an editor policy built on top, and it is out of scope. |
| **ProseMirror history** | `prosemirror-history` docs (`history({depth, newGroupDelay})`, `closeHistory`) | Steps with inverse maps. Adjacent changes group by time. Depth bounds memory. | The inverse is computed when the change is made, not when it is undone. Our history computes `T.diff(old, new)` at `edit` time. |
| **Immer patches** | Immer docs, *Patches* (`produceWithPatches`, `applyPatches`, inverse patches) | A producer yields forward and inverse patches together. Undo applies the inverse patches. | Record forward and inverse patches as a pair. Undo is "apply inverse", and redo is "apply forward". Patches are data, so a step is serialisable for free (`T.Patch` is `#!Codable`). |
| **Database savepoints** | PostgreSQL `SAVEPOINT` / `ROLLBACK TO SAVEPOINT` | Nested scopes inside one transaction roll back as a unit. | Nested groups need no nested transaction: the outer transaction covers them, which matches "merge into the outermost". |

---

## 3. Every Place the Same Fact or Operation Lives Today

| Place | What it holds | Same fact? | Disposition |
|---|---|---|---|
| `Core/Encoding/Patchable.jet` | `T.Patch`, `apply`, `diff`, `merge` (D-PATCH1) | **The** patch type | Kept. Gains the trait implementation (R2). Its doc comment states the `merge` direction (R3). |
| `Core/Encoding/Patchable.jet:7-45` vs `Compiler/Prelude/Diagnostics.jet:4139-4177` | E0336/E0337 text, held twice | Same diagnostic, two texts | The Core copy is the one users see (`Tests/UI/patchable_generic.stderr`). It still said `` `#[Patchable]` ``, "isn't supported yet" and "generic patches are a follow-on". **Aligned in this change** with the registered wording (§6 item 1). Holding diagnostic structs in two places is a repo-wide Core convention (`App.jet`, `DB.jet`, `CLI.jet`, `Data.jet`), not this card's to change. |
| `#Transact` (`Markers.jet:648`, `spec.md:3499-3528`) | Buffered `Shared` writes, rollback on every non-clean exit, E0746 for irreversible effects | The failure rule criterion 3 needs | **Reused, not copied.** The group's wrap runs its body in `#Transact`. |
| `#Undo(inverse)` (`Markers.jet:298`) | Rollback compensation for a foreign binding | A different "undo" | Kept. The spec says that a group's failure compensates through it and that a user undo does not (F5). |
| `Examples/Metaprogramming/Reflection/ReflectedInspector/Engine/engine.jet` | A user-written `engine.Patch` of text `Change`s with `undo`/`redo` | Shows reflection, not Core's undo | Kept: its point is that a plain-Jet editor library can be generated from field metadata. Its header gains one line pointing to `core.undo` for the built-in history (R7). |
| `Jetpack/Provider/Batteries/ui/ui.jet:37-38, 192-330` | `EditorState.undo`/`redo` as `[String]` whole-text snapshots | Undo history, hand-rolled | **Cutover row for the Jetpack owner** (R8). Workers may not edit `Jetpack/**`. |
| `Core/Term/Term.jet:653-1060` | A ledger of undo bytes for terminal settings | Restores process state, not edits | Stays. Different domain. |
| `Compiler/JetCLI/.../SourceTransaction.jet`, `jet inspect codemod undo` | A journal of file preimages for codemods | Undoes file publishes | Stays. Different domain (`#7007` makes it the one planned-writes engine). |
| `Docs/Spec/Reference/canvas-protocol.md:94-523` | Local undo/redo of `source_text` in Canvas clients | Editor-client text undo | Stays. Protocol layer, not Jet values. |
| `Intrinsics.rows:122` `bare_markers core.encoding.patchable { Patchable }` | Bare `#Patchable` spelling | The seam for bare `#UndoGroup` | Reused (R1). |
| `Tools/Editors/{TreeSitter/grammar.js, Vscode/…/jet.tmLanguage.json, Zed/…/highlights.scm, jet.tmGrammar}` | Marker name lists | Must name `UndoGroup` | Updated with R1 (criterion 4). |

No second patch type, history type or group mechanism exists in Core or the compiler. The cutover therefore deletes no Core or compiler copy. It adds one module, reuses two mechanisms (`#Transact`, wrap markers), aligns one diagnostic text, and leaves one Jetpack row.

---

## 4. Attacks

- **A1. Unbalanced groups.** A begin/end API leaks an open group on an early exit. *Answer:* the block marker is the only way to open a group. Wrap markers refuse `return`, `break` and `skip` out of the marked block (E0983), and a failure passes to the wrap. No pair exists to unbalance.
- **A2. A failed block leaves the document changed.** *Answer:* `#Transact` rollback (F4). It covers `Shared` writes made anywhere under the body, through any call. Writes to *plain locals* of the function that holds the marker are closure captures, and the wrap's transaction does not snapshot them. The rule (spec, R6): a group protects what its history owns.
- **A3. Two groups in a row with the same label merge.** *Answer:* a group is identified by a serial number, not by its label. The label is only display text.
- **A4. A task spawned inside the group edits after the group ended.** Context keys are inherited by spawned tasks (`spec.md` §`#ContextKey`), so the task would carry the group's serial number. *Answer:* the history records a serial number only while the group is open. An edit carrying a closed group's serial number becomes its own step (R4 test).
- **A5. One group touches two histories.** *Answer:* each history gets one step for the group. Undoing one does not undo the other. A document should own one history; the reference page says so (R6).
- **A6. Irreversible effects inside a group.** *Answer:* E0746, as in `#Transact` (C37). A step the history cannot take back must not be in it. Effects after the group, or `#Defer(.Ok, scope: .Transact)`, stay available. R5 adds a case proving that the refusal reaches through the wrap's `call`.
- **A7. Unbounded memory.** *Answer:* the history has a step limit and drops the oldest step past it (C40b). It is a constructor argument with a default.
- **A8. Several users editing at once.** *Answer:* this is a stated limit (C40a): merging concurrent histories needs OT or CRDT and is out of scope.
- **A9. Shallow patches.** `T.Patch` replaces whole fields, so patching one element of a list field replaces the list. *Answer:* the history owns its values in `Slots<T>`, keyed by `ID<T>`. "Move 3 objects" is three entries on three IDs, not one patch on a list. A nested-patch derive is not part of P32.
- **A10. Generic structs.** `#Patchable` refuses generic structs (E0336), so `History<T>` holds only concrete patchable types. *Answer:* this is a stated limit, inherited from D-PATCH1.

---

## 5. Mechanism

### 5.1 Surface (ballot B1 decides names and home)

```jet
use { undo: core.undo }

#Patchable
Shape: struct { x: Int, y: Int, name: String }

run: fn() {
    doc: undo.History<Shape>.new(limit: 200)
    a: doc.add(Shape{x: 0, y: 0, name: "a"})
    b: doc.add(Shape{x: 5, y: 0, name: "b"})
    #UndoGroup("Move 2 objects") {
        doc.edit(a, Shape.Patch{x: 10})
        doc.edit(b, Shape.Patch{x: 15})
    }
    print(doc.undo_label() ?? "")   // Move 2 objects
    doc.undo()                       // both moves reverse together
    doc.redo()                       // both reapply together
}
```

- `core.undo` (new Core module, `Core/Undo/Undo.jet`) holds:
  - `UndoGroup` (wrap marker, `sites: [.Block]`);
  - `Undoable` (trait: `Patch: type`, `apply`, `diff`, plus `merge` on the patch);
  - `History<T: Undoable>`, a handle over `Shared` state: `Slots<T>` values, a step list, a redo list, a limit and the open group's serial number;
  - the `#ContextKey undo_group`.
- `Intrinsics.rows` gains `bare_markers core.undo { UndoGroup }`, the same seam as `#Patchable`.

### 5.2 The `#Patchable` expansion implements `Undoable`

The expansion adds `impl T core.undo.Undoable { Patch: T.Patch, … }`, forwarding to the generated `apply`, `diff` and `merge`. No second patch type exists. A `#Patchable` type becomes undoable with no further code.

### 5.3 Grouping

- `UndoGroup.wrap` reads `context.get(undo_group)`.
  - **A group is already open:** the wrap returns `call()` unchanged. Nested groups merge into the outermost.
  - **No group is open:** the wrap takes a fresh serial number and runs `#Context(undo_group: {serial, label}) { #Transact { call() } }`.
- `History.edit(id, patch)`:
  1. applies the patch to the value;
  2. computes the inverse with `T.diff(old, new)`;
  3. records `{id, forward, inverse}`.
  - Inside an open group: if the newest step carries this group's serial number, the history appends to that step. Otherwise it opens a step with the group's label.
  - Outside a group: the history opens a step of its own.
- A new step clears the redo list.
- `undo()` applies the step's inverse patches newest first, and `redo()` applies its forward patches oldest first.
- Within one step, the history composes the entries for each ID with `merge` in the direction F3 states.

### 5.4 Failure

The group's body runs in `#Transact`. The history's state and values are `Shared`, so a failure, panic or cancellation rolls them back to the state before the group: no partial step and no changed value. Effects the transaction refuses are refused inside a group (E0746). A user undo reverses exactly the patches in the step. A foreign call compensated by `#Undo(inverse)` is compensated only when the group *fails*.

### 5.5 No compiler change

- Wrap markers, `#Transact`, `#ContextKey`, associated types and `bare_markers` exist today.
- No new diagnostic is needed. Misuse is already refused by existing checks:
  - a `return` out of the block (E0983);
  - an irreversible effect inside it (E0746);
  - a marker on a non-block site (the site check).

---

## 6. Cutover List

1. **Done in this change:** the Core copy of E0336/E0337 in `Core/Encoding/Patchable.jet` uses the registered wording. It now says `#Patchable`, and the "isn't supported yet", "follow-on" and "for now" text is gone. Its header names `merge`'s direction. Two UI snapshots change (`Tests/UI/patchable_generic.stderr`, `Tests/UI/patchable_fn_field.stderr`).
2. `Core/Undo/Undo.jet` (new), `Core.rows`/`CoreUnits.rows` rows and `Intrinsics.rows` `bare_markers`.
3. `#Patchable` expansion: `impl … core.undo.Undoable`.
4. `Examples/Types/UndoGroups.jet` and `.out` (criterion 4 golden).
5. Spec: the paragraph on wrap markers and `#Transact` gains `#UndoGroup`. `Docs/Spec/Reference/core-library.md` lists `core.undo`. The `#Patchable` reference states the direction `merge` composes in.
6. Editor grammars: `UndoGroup` in the four marker lists.
7. Jetpack `ui` battery: replace `EditorState`'s text-snapshot stacks with `core.undo.History` (Jetpack owner).

---

## 7. Rows and Ballots

### Ballot (owner)

- **B1 — the public surface of undo groups.**
  - (A) *Recommended:* the new Core module `core.undo` with `History<T: Undoable>` (owning `Slots<T>` in `Shared`), the trait `Undoable { Patch: type, … }` implemented by `#Patchable`, and the wrap marker `UndoGroup`, bare-spelled like `#Patchable`.
  - (B) The same pieces in `core.encoding.patchable`, so the patch type and its history share one module. This needs fewer modules, but a codec module would then own run-time editing state.
  - (C) The history lives in the Jetpack `ui` battery (by analogy with D-UI-HOME1=A), and Core ships only the trait and the marker. Undo is not UI-only (scene editors, CLI tools, DB-backed tools), and the marker would then name a type it cannot see.

  B1 gates criteria 2–4 and rows R1–R7.

### Rows (new criteria on `#7026`)

- **R1** `core.undo` module, `bare_markers` row and editor grammar entries. `#UndoGroup` is spelled bare.
- **R2** The `#Patchable` expansion implements `core.undo.Undoable`.
- **R3** `History` composes patches within a step in the stated `merge` direction. A test: one ID edited twice in a group undoes to the value before the group and redoes to the last value.
- **R4** Group identity is a serial number, not a label. Tests:
  - two consecutive groups with one label are two steps;
  - a task spawned inside a group that edits after the group ended makes its own step.
- **R5** Failure:
  - a group whose body fails leaves the history and its values exactly as before the group (no step, redo list unchanged);
  - a UI fixture shows E0746 for an irreversible effect inside `#UndoGroup`, reached through `call`.
- **R6** Spec and reference pages:
  - an undo step reverses exactly its patches;
  - a group protects what its history owns;
  - one history per document;
  - the bounded limit;
  - multi-user editing is a stated limit.
- **R7** `Examples/Types/UndoGroups.jet` with golden output on `-O0`, `-O1` and `-O2`: a nested group, a failed group and undo/redo of a labelled step. The `ReflectedInspector` header points to `core.undo`.
- **R8** (Jetpack owner) `ui` battery `EditorState` moves to `core.undo.History`.

---

## 8. Verdict

**CONDITIONAL PASS.** The design needs no compiler change, reuses `#Transact` for its failure rule and wrap markers for its block form, and adds one history type with one trait. The only open question is where the public surface lives and what it is called (B1). After B1, build criteria 2–4 through rows R1–R7. R8 follows in Jetpack.
