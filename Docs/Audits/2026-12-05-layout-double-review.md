# Adversarial Design Review: Double-Buffered Stores — `#Layout(double)` (`#7029` / P35)

- **Date:** 2026-12-05
- **Card:** `#7029` — *`#Layout(double)` on a store gives a read copy and a write copy that swap at a step boundary* (Proposal item P35, `Docs/Proposals/2026-11-24-greenfield-language.md` "P35. Double-buffered layout"; first review `Docs/Audits/2026-11-24-greenfield-language-review.md` §C46 "Double-buffered state")
- **Audited baseline:** the a47 card worktree at commit `f73530c55ea` plus its uncommitted tree
- **Verdict:** **CONDITIONAL PASS — build after three owner ballots (B1–B3), with the mechanism in §5 and rows R1–R10.** Each ballot is recorded with a recommendation. Nothing in the live tree contradicts the feature, but P35's literal spelling (a `#Layout` argument) repeats a shape the owner already retired for struct-of-arrays, and P35 never says what a step is or what happens to elements a step does not write.

---

## 1. Executive Summary

P35 promises a store with two copies: reads in a step see the previous step's state, writes go to the next state, and the step boundary swaps the copies without copying. C46 attacked it once: scattered writes in a parallel step still race, so a parallel step may write only its own element, and scatter needs a reduction. That verdict stands. This review attacks the whole mechanism against the live tree and finds six problems:

1. **F1 — `#Layout` is a type-declaration marker, and a store is not a type declaration.** `Compiler/Prelude/Markers.jet:445-450` registers `#Layout` with `sites: [.Type]`. Its arguments describe the bytes of one value (`c`, `c, align(N)`, the enum backing widths, reserved `packed`). Double buffering is a property of a *collection value* (two buffers plus which one is current), not of an element type's bytes. "On a store" needs either a new marker site (bindings and fields) or a type.
2. **F2 — the owner has already retired the struct-marker shape for collection behaviour.** D-SOA-SITE1=A (ratified 2026-10-02) replaces whole-struct `#Layout(columnar)` with the per-collection `Columns<T>` (`#6314` c12, c16, c18). The live columnar marker shows why: one marker on the element struct forces a special case at every list operation, and the tree has them scattered over five sema files — `Calls/Collections.jet:410-411`, `Expressions/Literals.jet:1753-1754`, `Statements/Assignments.jet:1546-1555` and `:1766-1767`, `Statements/ForIn.jet:742`, `:1441-1444`, `:1774`, `:2106-2112` — plus `Expressions/FieldRefs.jet:115`. A struct-level `#Layout(double)` would repeat this. This is ballot B1.
3. **F3 — nothing defines a step.** No step or tick concept exists in sema or Core. `core.game` hands the frame loop to the runtime (`Core/Game/Game.jet:28-30`, `game_rt.game_run`). `Core/App/App.jet:2563` `tick` is an RPC call-tick counter, and `para_map`/`para_fold` (`Docs/Spec/spec.md` §"Parallel collection adapters") are single calls with no boundary. Without a defined boundary c3 ("inside a step") cannot be checked. This is ballot B2.
4. **F4 — the write copy holds stale data.** After a swap, the write copy holds the state from *two* steps ago. A step that writes only some elements publishes a mix of new and two-steps-old values at the next swap. That is a silent wrong answer, not a race, and P35 and C46 both miss it. Totality has to be guaranteed by construction, or the swap has to carry unwritten elements forward, which is the per-step copy P35 exists to delete. This is ballot B3.
5. **F5 — the C46 race is already closed in Jet, and only the own-element write is missing.** The parallel adapters reject mutable captures, hidden capture facts and writes to changeable globals with E1101/E1102 (`spec.md` §"Parallel collection adapters", last paragraph). So a parallel callback cannot scatter into a shared write copy today. What does not exist is an *own-element* writer: `para_map` builds a fresh list every call. C46's rule becomes one adapter that writes element `i` of the write copy from callback `i`, plus the existing `para_fold` (D-PAR-FOLD1) for scatter.
6. **F6 — the spec and the reference drifted on `#Layout`.** `Docs/Spec/spec.md` §"Struct layout" said "Reserved `packed`, `align(N)`, and `columnar` forms parse but report E1105 until their contracts are defined", but the parser accepts `columnar` (`Compiler/JetParser/Source/Parser/DeclarationMarkers.jet:226-231`, `:331-335`), the E1105 text names `columnar` as supported (`ReservedPackedLayout` in `Compiler/Prelude/Diagnostics.jet`), and `Docs/Spec/Reference/syntax-surface.jet:759` shows it in use. The spec never described `align(N)` either. Row R9 fixes the paragraph with this review.

With the mechanism in §5, every criterion is buildable: a double store is one Core value; the step is a call on it whose callback gets a read view and a write-only filler; writes are total by construction; the boundary is the return of that call; and the swap exchanges two buffer headers.

---

## 2. Strongest Existing Solutions & Primary-Source Lessons

| System | Primary source | Mechanism | Lesson for `#7029` |
|---|---|---|---|
| **Verilog / SystemVerilog nonblocking assignment** | IEEE 1800-2017 §10.4.2 "Nonblocking procedural assignments"; §4.9.4 (NBA region scheduling) | `q <= d` evaluates the right side now and updates `q` in the NBA region at the end of the time step, so every read in the step sees the old value. Two nonblocking writes to the same variable in one step: the last one wins. | This is P35's semantics in production since the 1980s. Its known flaw is the double write, which lints catch. Jet's write side should make "one write per element per step" structural, not a lint. |
| **Game Programming Patterns, "Double Buffer"** | Robert Nystrom, *Game Programming Patterns*, ch. "Double Buffer" (gameprogrammingpatterns.com/double-buffer.html) | A current and a next buffer, writers touch only next, and a swap (pointer exchange) at a well-defined point. The chapter's own warning is that the swap must not happen while anyone reads. | The swap point must be a point the language knows: no read view may outlive it. In Jet that is a borrow that ends where the step ends. |
| **JAX functional updates and buffer donation** | JAX FAQ, "Buffer donation" (jax.readthedocs.io/en/latest/faq.html#buffer-donation) | Code is written as `new = f(old)`; `donate_argnums` lets XLA reuse the input buffer for the output, so a functional step costs no allocation. | Writing a step as `next = f(now)` is the safe spelling. Double buffering is the storage optimisation under it. Jet should keep the functional *shape* of the step and add the reuse, not expose raw mutable buffers. |
| **Rayon `par_iter_mut` + `zip`** | docs.rs/rayon, `IntoParallelRefMutIterator`, `IndexedParallelIterator::zip` | `next.par_iter_mut().zip(now.par_iter())` hands each worker a unique `&mut` to its own element. The borrow checker forbids scatter. | The own-element rule (C46) is best enforced by the shape of the API (one mutable element per callback), not by an analysis of index expressions. |
| **CUDA / OpenGL ping-pong buffers** | NVIDIA CUDA C++ Programming Guide (global memory, kernel launch ordering); OpenGL framebuffer-object ping-pong practice | Two device buffers. Each kernel launch or pass reads one and writes the other, and the host swaps the two pointers between launches. | The step boundary is the launch boundary: a whole-store, every-element pass. That matches a total fill (F4) and an explicit per-step call (F3). |

---

## 3. Live Inventory — every place the fact or operation lives today

### 3.1 The `#Layout` marker
- Syntax rows: `Compiler/JetFoundation/Data/Syntax/PackageFiles.jet:304` `LAYOUT_C`, `:307` `LAYOUT_PACKED` (reserved), `:310` `LAYOUT_ALIGN`, `:313-317` `LAYOUT_COLUMNAR` with its doc comment.
- Name: `NAME_COLUMNAR` in `Compiler/JetFoundation/Source/AST/Names.jet:841`.
- Parser: `Compiler/JetParser/Source/Parser/DeclarationMarkers.jet:64`, `:148`, `:226-231`, `:265`, `:268`, `:331-335`. The `columnar [T]` prefix is refused with E1107 in `Compiler/JetParser/Source/Parser/Types.jet:421`. Parser tests: `Compiler/JetParser/Tests/LayoutMarker.jet`.
- AST: `StructLayout` (`C`, `CAligned`, `Columnar`) in `Compiler/JetFoundation/Source/AST/Items.jet:1117-1121`, carried as `layout: StructLayout?` at `:1073`.
- Marker registration: `Compiler/Prelude/Markers.jet:445-450` (`sites: [.Type]`). Menu spelling: `Compiler/JetFoundation/Source/Policy/CoreMenus.jet:16`.
- Layout engine: `Compiler/JetFoundation/Source/Target/Layout.jet:3`, `:597`, `:1238`. Fact reads: `$layout` and `$fields` in `Compiler/JetFoundation/Source/Registry/FactReads.jet:50-52`.
- Diagnostics in `Compiler/Prelude/Diagnostics.jet`: E1104 `GrowableFieldInCLayout`, E1105 `ReservedPackedLayout` (its text lists the supported forms), E1107 and E1108 (the columnar refusals).
- Columnar sema special cases (F2): `Compiler/JetSema/Source/Sema/Calls/Collections.jet:410-411`, `Expressions/Literals.jet:1753-1754`, `Statements/Assignments.jet:1546-1555`, `:1766-1767`, `Statements/ForIn.jet:742`, `:1441-1444`, `:1774`, `:2106-2112`, `Expressions/FieldRefs.jet:115`.
- Docs: `Docs/Spec/spec.md:1817-1821` (stale, F6), `Docs/Spec/Reference/syntax-surface.jet:759`, `Examples/LowLevel/LayoutColumnar.jet`.
- Editor grammars: `Tools/Editors` (TreeSitter, Vscode, Zed, `jet.tmGrammar`) list no `#Layout` arguments, so a new argument changes no grammar. A new Core type or method changes none either.

### 3.2 The double-buffer operation, written by hand today
- Zero-copy exchange: `Core/Mem/Mem.jet:674-678` `swap(a: ^T, b: ^T)` and `:689-693` `replace(target: ^T, value: ^^T) -> T`, both move-based. The ownership checker already names them as the fix for a moved-out gap across a loop backedge (`Compiler/JetSema/Source/Sema/Ownership/Checks.jet:9501`, `:9523`).
- Functional step: `cells = cells.map(f)` or `cells = cells.para_map(f)` (`spec.md` §"Parallel collection adapters"). This is correct by construction, but it allocates and drops one N-element buffer per step.
- Copy-then-update: `next = cells.copy()` followed by in-place writes. This is one N-element copy per step.
- In-repo users: a search of `Examples`, `Tests`, `Tools/Gauntlet/Entries`, `Core` and `Compiler` finds no simulation that double-buffers a store. `Tools/Gauntlet/Entries/Nbody` and the `S5ColumnarWitness` particles update in place (explicit Euler, no read-old/write-new). `Tests/Cases/UIBackend/WaylandWindowsDrawJetsOwnFrame.fixture/main.jet:52` ("double-buffered state", `FakeChrome`) is the Wayland protocol's pending/current surface state applied on commit. It has protocol semantics (apply only what was set), not P35's whole-store semantics, and it is **not** a cutover candidate.

### 3.3 Steps, frames and parallel passes
- `Core/Game/Game.jet:28-30`: `run(scene, replay, backend, frames)`. The runtime owns the frame loop.
- `Core/App/App.jet:2563`: `tick(call)` is a call counter, not a simulation step.
- Parallel adapters: `para_map`, `para_filter`, `para_partition`, `para_fold` with deterministic chunking, plus E1101/E1102 capture refusals (`spec.md` §"Parallel collection adapters"), and D-PAR-FOLD1=A.
- Structured tasks: `#Task`, `#Task(.Group)` (`spec.md` §"Structured tasks and combinators").

### 3.4 Related plans and claims
- `#6314` c12/c16/c18: `Columns<T>` and the retirement of `#Layout(columnar)` (D-SOA-SITE1=A, D-ARRAY-COLUMNS1=A).
- `#6520`: `#Layout(packed)` and first-argument align (D-JAI-LAYOUT1), and size facts (D-LAYOUT-SHOW1).
- `#6957` c19: the swap-cost claim (`layout-double-swap` paired cell against hand-written double buffering).
- P9 (proposal): "store" means a collection addressed by handles (`Pool<T>` with generational `ID<T>`). Today `Core/Mem/Mem.jet:157` `Pool` is a runtime slot allocator, and `Core/DB/DB.jet:1947` `Store` is a database store, which is unrelated.

---

## 4. Attacks

| # | Attack | Verdict |
|---|---|---|
| A1 | **Parallel scatter race** (C46): workers write `next[j]` for computed `j`. | **Holds.** E1101/E1102 already forbid a parallel callback to capture the write copy mutably. The only parallel writer offered is the own-element fill (§5.3). Scatter goes through `para_fold` into per-chunk accumulators that are merged deterministically, and the merged result is then written in a fill. |
| A2 | **Partial writes** (F4): a step writes elements 0..9 of 100. The other 90 hold two-steps-old data after the swap. | **Fails as P35 is written.** Fixed by B3 (A): the write copy is written only by total fills. A step that wants to keep an element returns `now[i]`, which is a register move for plain elements and a written `.copy()` for non-plain ones. |
| A3 | **Double write in one step** (Verilog's last-wins). | **Holds under B3 (A).** A fill callback returns exactly one value per index. |
| A4 | **A read view outliving the swap**: a step stashes a view of `now` and reads it after the swap, seeing the new write copy. | **Holds.** The read view is a borrow scoped to the step callback, so the existing borrow rules refuse an escape. A test pins it (R6). |
| A5 | **Reading the write copy / writing the read copy** (c3). | **Holds** with two registered diagnostics (R5). `now` is a read borrow, and the filler has no read surface. A specific diagnostic replaces the generic unknown-method and read-borrow-write errors. |
| A6 | **Structural change inside a step** (push, remove, resize, `Pool` alloc or free). The copies would differ in length or in live slots. | **Holds.** The step callback receives no structural surface. Length and slot changes happen only between steps on the store as a whole, and they apply to both copies (R4). |
| A7 | **Handles** (P9): an `ID<T>` into a double `Pool<T>` must name the same slot in both copies. | **Holds.** Slot index and generation live in the store header, which both copies share. Only element payloads are doubled. |
| A8 | **Memory doubling.** | **Accepted cost** (C46). It must be visible: the size fact and `jet inspect shapes` report both copies (R8, under D-LAYOUT-SHOW1). |
| A9 | **Composition with `Columns<T>`.** | **Holds** if double buffering wraps a collection (B1 (A)): `Double<Columns<P>>` doubles every column, and the swap exchanges headers. Under a struct-marker spelling, `columnar` and `double` would be two markers changing one struct's list behaviour, which is F2 twice over. |
| A10 | **Record/replay and hot reload.** | **Holds.** Between steps only `now` is live, so snapshots, replay checkpoints and state migration carry one copy. A fill is deterministic (the chunk engine's order is fixed), so a replayed step yields identical bytes. |
| A11 | **"No copy" swap.** | **Holds.** The swap exchanges two buffer headers (`mem.swap` semantics) or flips a parity index. #6957 c19 measures it against hand-written double buffering. |
| A12 | **Web and single-thread tiers.** | **Holds.** The parallel fill runs on the caller thread when the plan has one chunk ("A one-chunk plan runs on the caller thread", `spec.md` §"Parallel collection adapters"), with the same output. |
| A13 | **Initialisation.** Both copies need a value before the first step. | **Holds.** The store is built from one value (`Double.new(cells)`), and the second buffer is allocated at the same length. Its contents are never readable before a fill writes them (B3 (A)), so nothing needs initialising. |
| A14 | **One way to do it**: does the feature duplicate `mem.swap` plus two lists? | **Holds within limits.** It deletes nothing that exists in the tree (§3.2). What it adds is the checked step (A2, A4, A5) and the reuse that `para_map` lacks. `mem.swap` stays the general exchange; the double store is the checked, structured use of it. |

---

## 5. Mechanism

### 5.1 The store (B1, recommended A)
`Double<S>` is a Core collection wrapper, where `S` is a growable collection (`[T]`, `Columns<T>`, and `Pool<T>` once P9 lands). It holds two `S` buffers of equal shape and the index of the current one. Outside a step it reads like `S` (index, `len`, iteration, `$fields` on the element), and structural operations (`push`, `resize`, `clear`, slot alloc and free) apply to both buffers.

### 5.2 The step (B2, recommended A)
`cells.step(fn(now, next) { … })` is the boundary. Inside the callback:
- `now` is a read borrow of the current buffer, typed as the collection's read view.
- `next` is a write-only filler for the other buffer.

When the callback returns normally, the store exchanges the two headers. When it fails, nothing swaps and the current buffer is unchanged, because the write copy is garbage by definition.

### 5.3 Writes (B3, recommended A)
The filler offers exactly two operations:
- `next.fill(fn(i: Int) -> T)`, sequential and in index order;
- `next.para_fill(fn(i: Int) -> T)`, on the parallel chunk engine with the same capture rules as `para_map`.

Every index is written exactly once (A2, A3), and each callback writes only its own element (C46). A step that calls neither fill, or calls a fill twice, is refused at compile time (R3). Scatter is `para_fold` over `now`, and its merged result feeds a fill.

### 5.4 Checks (c3)
- A read through `next`, such as `next[i]` or iterating `next`, gets a registered error naming the write copy and pointing to `now`.
- A write through `now`, such as `now[i] = v`, `now.push(v)` or a `^now` borrow, gets a registered error naming the read copy and pointing to `next.fill`.

Both replace the generic errors that the types alone would give.

### 5.5 Lowering
The store is two buffer headers plus an index. `step` is inlined. `fill` lowers to a counted loop writing slot `i`, and `para_fill` to the chunk engine writing in place. The swap is two header moves. No element is copied on any tier.

---

## 6. Binding Cutover List

1. **`#Layout` surfaces**, under B1 (A): no change, so `double` is never a `#Layout` argument. P35's text and `#7029`'s title are reworded to `Double<S>`. Under B1 (B), these all change in one landing: `PackageFiles.jet` (a new `LAYOUT_DOUBLE` row), `Names.jet`, `DeclarationMarkers.jet` (both parse sites), `Markers.jet:445` (sites gain bindings and fields), `CoreMenus.jet:16`, the E1105 text (`ReservedPackedLayout` in `Diagnostics.jet`), `LayoutMarker.jet` parser tests, `spec.md:1817-1821`, `syntax-surface.jet:759` and a syntax-decisions entry.
2. **Spec drift (F6):** done with this review (R9). Any later `#Layout` change edits that paragraph in its own landing.
3. **Copies deleted:** in user code, the per-step N-element allocation and drop of `cells = cells.para_map(f)` and the per-step N-element copy of `next = cells.copy()`. In-repo there are **no** such users today (§3.2), so the cutover deletes no in-repo copy. The hand-written `mem.swap` pattern is already copy-free. The feature's delta over it is the checked step (A2, A4, A5), and #6957 c19 holds the "costs no more" claim.
4. **Docs:** the spec gains a "Double-buffered stores" section next to "Parallel collection adapters". The Core reference page for the collection module documents `Double`, `step`, `fill` and `para_fill`. An example lives in `Examples/` with golden output.
5. **Diagnostics:** the two c3 refusals and the fill-count refusal (R3), each registered in `Compiler/Prelude/Diagnostics.jet`, with a UI snapshot each.
6. **Editor grammars:** no change under B1 (A), since no keyword or marker argument is added. `jet self devtools grammars` must still leave `Tools/Editors` clean.

---

## 7. Rows and Ballots

### Ballots (owner)
- **B1 — where double buffering is spelled.**
  - (A) *Recommended:* a Core collection wrapper `Double<S>`, chosen per store like `Columns<T>` (D-SOA-SITE1=A precedent). One type owns the behaviour, so there is no special case per list operation (F2).
  - (B) `#Layout(double)` on a store binding or field, as P35 is written. `#Layout` gains binding and field sites, and the marker selects the same representation as (A). This needs the F2 special cases or a hidden wrapper type behind the marker.
  - (C) `#Layout(double)` on the element struct, like columnar. Rejected by this review: it is the shape D-SOA-SITE1 retired.
- **B2 — what a step is.**
  - (A) *Recommended:* the call `store.step(fn(now, next) { … })`. The boundary is the callback's normal return.
  - (B) An explicit `store.swap()` statement, with sema tracking read and write phases between swaps by flow analysis.
  - (C) A runtime-owned frame (the `core.game` loop), which suits games only.
- **B3 — elements a step does not write.**
  - (A) *Recommended:* the write copy is written only by total fills (`fill`, `para_fill`). Keeping an element means returning `now[i]`.
  - (B) Arbitrary `next[i] = v`, with unwritten elements carried forward at the swap. That costs a copy or a dirty bitmap per step, which defeats P35.
  - (C) Arbitrary writes, with unwritten elements left stale. This is a silent wrong answer, and the review rejects it.

  B1–B3 gate c2–c4. c1 (this review) does not depend on them.

### Rows (new criteria on `#7029`)
- **R1** `Double<S>` for `[T]` and `Columns<T>`, with construction from one value, read access and structural operations applied to both buffers.
- **R2** `step(fn(now, next))` with the swap on normal return, no swap on failure, and a header exchange that copies no element on O0, O1, O2 and web.
- **R3** `next.fill` and `next.para_fill`. A step that writes no fill or writes two is refused with a registered diagnostic.
- **R4** Structural operations are refused inside a step and apply to both buffers outside one (A6).
- **R5** The two c3 diagnostics (reading the write copy, writing the read copy), each with a UI snapshot.
- **R6** A read view of `now` cannot escape its step (A4), shown by a case.
- **R7** Scatter through `para_fold` feeding a fill, shown in the example (C46).
- **R8** The size fact and `jet inspect shapes` show both buffers (A8, D-LAYOUT-SHOW1).
- **R9** The `#Layout` paragraph of `spec.md` §"Struct layout" states the live menu (F6). Built with this review: the stale sentence is replaced by the `align(N)` / `align(target, N)` rule and the `#Layout(columnar)` contract with its E1105, E1107 and E1108 refusals.
- **R10** `Double<Pool<T>>`, with shared slot and generation headers, follows P9's `Pool<T>`/`ID<T>` (A7). It is blocked on P9.

---

## 8. Verdict

**CONDITIONAL PASS.** Double buffering holds: the C46 race is already closed by Jet's capture rules, the swap is a header exchange, and the read and write roles can be enforced by the shape of one step call. P35 as written leaves three holes: where the feature is spelled (F1, F2), what a step is (F3), and what an unwritten element holds (F4). Build c2–c4 with rows R1–R10 after the owner decides B1–B3. R9 is built with this review.
