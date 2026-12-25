# Design Review: Double-Buffered State (`#7029`, proposal item P35)

- **Date:** 2026-12-14
- **Card:** `#7029`, "`#Layout(double)` on a store gives a read copy and a write copy that swap at a step boundary" (G3, planning). Criteria c1–c4 are all open. The card has no decisions and no questions, and its history ends at the 2026-11-25 criteria edit that moved the swap-cost half to `#6957` c19.
- **Audited tree:** the `dev` checkout at `743ace5c7a0` (Batch-21). Every `file:line` below was read in that tree during this session.
- **Probe compiler:** the Batch-21 build, IDENTITY `jet@a0.0.47#c2e7ddafac0121ca37ca7bd8c0a41a742606749462ee45ac361969e6c796c209`. Every probe piped its program into `jet run --no-prepare [-O0|-O1|-O2] -` on stdin, so no repository file was written. The installed seed `a0.0.47` (b818104241) was too old to use: it has no ambient `swap`.
- **Prior review:** `Docs/Audits/2026-12-05-layout-double-review.md` (landed in `0be88c8eac6`). It ended in CONDITIONAL PASS and proposed ballots B1–B3 and rows R1–R10, but **none of them reached Tower**: `tower decision list --card 7029` prints "no decisions match", and the card's criteria are unchanged. This review checks that one against the live tree, keeps what holds up, and replaces what does not (§8).
- **Verdict:** **PASS, with one redesign and three ballots.** P35's goal holds: read the old state, write the new one, swap at the end of the step, copy nothing. Its spelling, `#Layout(double)`, fails I8, Pillar 5 and a ratified precedent. The design below keeps the goal and drops the spelling. It is an ordinary Core type that gets every c2 and c3 guarantee from ownership rules that already exist, so it needs no new compiler rule, no new diagnostic code and no new syntax. Its semantics were prototyped and checked on O0, O1, O2 and comptime in this session. Web was not probed.

---

## 1. Summary of findings

1. **F1: Jet can already express double buffering as a library, and it already enforces c3.** A 20-line generic struct (§4.1) ran identically on O0, O1, O2 and comptime. Every refusal c3 asks for is already an existing sema error:
   - writing the read copy is E0205;
   - reaching the write copy by capturing the store inside its own step is E0204;
   - holding a read view across a step is E0212;
   - mutating outer state without stating it is E0232.

   Probes P2–P9. Under I8 ("a new user-facing concept … proves library code cannot express it"), the language-level `#Layout(double)` fails by its own test.
2. **F2: `#Layout(double)` is not a layout.** Every live `#Layout` argument describes the bytes of one type:
   - `Compiler/Prelude/Markers.jet:451-463` (`sites: [.Type]`, `kind: Layout`);
   - `Core/Compiler/Lang.jet:117-121` (`Layout: enum { C, Columnar }`);
   - `Compiler/JetFoundation/Source/AST/Items.jet:1114-1118` (`StructLayout`).

   Double buffering changes what a read returns. Under a marker, `cells[i]` after `cells[i] = v` in the same step yields the *old* value. That is the blocking-versus-nonblocking assignment trap in Verilog, now attached to a declaration far from the use (A3). The proposal that introduced P35 (`Docs/Proposals/2026-11-24-greenfield-language.md`, uncommitted local proposal notes that are not in the tree) says layout choices "change memory layout without changing the code that uses the type". That is false for `double`: code has to know where a step begins and ends.
3. **F3: The owner already rejected this shape once.** D-SOA-SITE1=A retired the whole-struct `#Layout(columnar)` for the per-collection `Columns<T>`. Its rejected option C said: "forbids AoS and SoA of one struct in one program". A `#Layout(double)` on a struct forbids single and double buffering of one struct in one program, for the same reason. The same proposal notes also list a whole-struct `soa` layout argument, which is already stale against that ruling (G3).
4. **F4: The prior review's write-only filler cannot be built as a library without new compiler rules.**
   - Its `step(fn(now, next) { next.fill(…) })` needs a sema rule that a step calls exactly one fill (its R3).
   - It also needs two Double-specific registered diagnostics (its R5).
   - Both are special cases only Core could earn, which Pillar 5 forbids (`Docs/Spec/philosophy.md:23`, "no diagnostics or optimizations that only Core can earn").
   - A write-only bracket type is also impossible today. `base[k] = v` routes through `IndexMut` only when the type also implements `Index` (`Compiler/JetSema/Source/Sema/Statements/Assignments.jet:1343-1350`), and `IndexMut` shares `Index`'s key and value types (`Compiler/Prelude/Traits.jet:326-339`, `Registration/Checked.jet:3856-3858`).

   The fix is to make the fill *be* the step: `step(rule)` with `rule: fn([E], Int) -> E`. Then exactly one write per element per step holds by construction, and the write copy has no name.

   The rule's parameter type writes no effect row, and that is deliberate. A non-escaping rowless `fn` parameter that `step` only calls passes its effects through to each caller of `step` (`Docs/Spec/spec.md:4465-4467`). The ambient `Panic` and `Mem.Alloc` need no row (`spec.md:3982-3990`), so rule 90's `old[i - 1]` may panic and a `String` rule may allocate its `.copy()`. Any other effect (for example `IO`) is charged to the `world.step(…)` call site, so a caller whose row is `-[]>` is refused there by the existing effect-row check; `step` needs no row variable and no special case. The rule runs in index order, so an effectful rule's effects are ordered too. This session did not probe an effectful rule, so which existing code fires is not recorded here; row R-G requires the case (A27).
5. **F5: `List.clear()` does not run `Close` on the elements it removes.** This is a resource-safety defect found while prototyping, and it lies outside this card. Probe P10: `xs.clear()` on a `[Token]` prints no `close`, on both O0 and O2. `xs = [Token]{}` and `xs.pop()` both close correctly, and memory is not leaked (P10b). Any double buffer that clears its write copy would silently skip `Close`, so the design below never calls `clear`. The defect still needs an owning card (§7, G1).
6. **F6: The existing refusals work but teach poorly, and the fixes belong to the general diagnostics.**
   - E0205's fix tells the user to write `old: ^[Int]` on a lambda whose parameter access is fixed by the callee's type (P4). Following it produces E0227. The text comes from `Compiler/JetSema/Source/Sema/Ownership/Checks.jet:4534-4538`.
   - E0204 and E0212 name the store's private fields (`world.back`, `world.front`) instead of the user's binding (P3, P6). The texts come from `Checks.jet:3824-3827` (the `UseWhileWriteActive` "being changed in this call" branch) and `:3017`.
   - A refused `step` call leaves a cascading E0514, "`world` never changes, so drop its `^`" (P6).

   Fixing these improves every library type, which is the I8-correct route. Double-specific diagnostic codes are not.
7. **F7: A parallel step is blocked on Pillar 5, not on a race.** C46's race is closed by construction, because a rule returns its own element and cannot reach another. But every `para_*` adapter is a compiler builtin, found by method-name string matches:
   - `Compiler/JetSema/Source/Sema/Calls/Concurrency.jet:341-400`
   - `Calls/Methods.jet:2279-2326`
   - `Expressions/MethodRoutes.jet:196`, `:246`, `:323`
   - `Compiler/JetIR/Source/BuildParallel.jet`
   - `RouteClosure.jet:230-233`

   So a Core type cannot add `para_fill` or `para_step` without a compiler hook. That makes it an owner choice (ballot B3).
8. **F8: The `#6957` c19 gate measures the wrong thing if it measures only the swap.** Swapping two list headers is three words. The real risk is the per-element callback: an indirect call per element defeats vectorization unless the rule inlines. The paired cell must time the whole step and check the release disassembly (§6.4).
9. **F9: The code name for `#Layout(double)` misleads today.** It is refused as `Jet.ReservedPackedLayout` E1105 with the text "isn't a known layout variant" (P12; `Compiler/JetParser/Source/Parser/DeclarationMarkers.jet:266-274`). One code carries both "reserved packed" and "unknown variant", which comes close to I4's "never reuse a code for a new meaning". Under the recommended design `double` stays unknown forever, so the name matters. It belongs to `#6520`, which owns E1105 and `packed` (G2).

---

## 2. Grounded current state

### 2.1 Every place the fact or operation lives today

| Concern | Location (`dev` at `743ace5c7a0`) | What it holds | Role under the recommended design |
|---|---|---|---|
| Zero-copy exchange | `Core/Mem/Mem.jet:887-891` `swap<T>(a: ^T, b: ^T) -[!Panic]>`; `:902-906` `replace` | Move-based exchange, ambient with no import (`Examples/Memory/TakeReplace.jet:62-74`) | **The** swap. The step calls it on the two list headers, and no second swap mechanism is added. |
| Element exchange, same word | `List.swap(i, j)`, `Map.swap(k1, k2)` (`TakeReplace.jet:86-97`) | Exchange of two elements | Unchanged. `DoubleBuffer` has **no** public `swap`, so the word does not get a third meaning. |
| Swap named in a repair | `Compiler/JetSema/Source/Sema/Ownership/Checks.jet:11256`, `:11278` (E0201 fix text) | Recommends `swap`/`replace` for a moved-out gap across a loop | Unchanged. |
| `#Layout` syntax rows | `Compiler/JetFoundation/Data/Syntax/PackageFiles.jet:292-317` (`MARKER_LAYOUT`, `LAYOUT_C`, reserved `LAYOUT_PACKED`, `LAYOUT_ALIGN`, `LAYOUT_COLUMNAR`) | The marker's menu | No `double` row. |
| `#Layout` marker declaration | `Compiler/Prelude/Markers.jet:451-463` (`kind: Layout`, `sites: [.Type]`, `owns_menu: true`) | Type-site only | Unchanged. |
| Layout kind enum | `Core/Compiler/Lang.jet:117-121` `Layout: enum { C, Columnar }` | Kinds visible to the compiler API | Unchanged. |
| AST fact | `Compiler/JetFoundation/Source/AST/Items.jet:1068-1070`, `:1114-1118` `StructLayout { C, CAligned, Columnar }` | Per-struct layout | Unchanged. |
| Parser | `Compiler/JetParser/Source/Parser/DeclarationMarkers.jet:150-258` (bare), `:294-354` (grouped), `:266-274` (unknown or reserved refusal) | Accepts `c`, `columnar`, `align`; refuses everything else with E1105 | `#Layout(double)` keeps the ordinary unknown-variant refusal (greenfield rule). |
| Layout engine | `Compiler/JetFoundation/Source/Target/Layout.jet:3`, `:595-598`, `:1249` | Facts per `StructLayout` | Unchanged. |
| Shapes report | `Compiler/JetCLI/Source/CLI/InspectShapes.jet:351-362` | Prints the layout kind | Unchanged. A `DoubleBuffer<E>` shows as two list headers, which is true. |
| Layout codec | `Compiler/JetCodec/Source/SyntaxCodec.jet:2402`, `:2414` | `StructLayout` tags | Unchanged. |
| Spec | `Docs/Spec/spec.md:1557-1592` (§Struct layout, including `columnar` and the E1105 menu). The prior review's R9 drift fix is present. | Contract | A new subsection beside `Rows<T>` (`spec.md:3479-3489`). |
| Collection precedent | `Core/Collections/Collections.jet:47-104` (`Row<T>`, `Rows<T>`), `:369-403` (`Queue<T>` with `priv` storage and a static `new`) | Core collections over `[T]` | The home for `DoubleBuffer<E>`. |
| Returned read views | `spec.md:2942-3003`; `Examples/Memory/Views/ReturnedViews.jet:19`; `Views/ViewFromParam.jet:80-91` (`-> View<Int> from self`) | Borrowed returns with provenance | `now()` returns `View<E> from self`, a zero-copy read (P7). |
| Index hooks | `Compiler/Prelude/Traits.jet:326-339`; `Statements/Assignments.jet:1343-1350` | `[k] = v` requires `Index` | This is why a write-only bracketed filler is impossible (F4). |
| Parallel adapters | `Compiler/JetFoundation/Data/Syntax/Spellings.jet:197-213` (`PARA_METHODS`); `spec.md:5946-5976`; the sema and IR sites in F7 | Compiler-routed `para_map`, `para_filter`, `para_partition`, `para_fold` | Parallel step is ballot B3. |
| Snapshots | `spec.md:3483` `rows.freeze()`; D-SHARED-REVISION1 (Shared snapshots) | Immutable snapshot for sharing | Different meaning (a copy to share, not a ping-pong). No overlap. |
| Frame loop | `Core/Game/Game.jet:31-33` `run(scene, replay, backend, frames)` → `game_rt.game_run` | The runtime owns frames | No step concept leaks into the runtime. A game calls `step` inside its frame. |
| In-repo double buffers | Search of `Examples`, `Tests/Cases`, `Tools/Gauntlet`: only `swap` demonstrations (`TakeReplace.jet`, `Views/ProjectedWriteWindows.jet:47`) and the Wayland fixture's protocol state (`Tests/Cases/UIBackend/WaylandWindowsDrawJetsOwnFrame.fixture/main.jet:52`, which has commit semantics, not P35) | none | **The cutover deletes no in-repo copy** (§6.3). |
| Measurement plan | `#6957` c19, entry `layout-double-swap`; no Gauntlet entry or manifest row exists (`git grep layout-double` finds only the prior audit) | Claim with no cell yet | §6.4. |

### 2.2 Probes run in this session (compiler as in the header)

| # | Program (gist) | Tiers | Result |
|---|---|---|---|
| P1 | Hand-written rule-90 with `^cur`, `^next: cur.copy()`, `next[i] = life(cur, i)`, `swap(^cur, ^next)` | O0 | `[0, 0, 1, 0, 1, 0, 0, 0]` … `[0, 0, 0, 0, 0, 0, 0, 0]`. Copy-free double buffering already works. A read of `next[j]` inside the loop compiles silently, which is the bug class c3 targets. |
| P2 | Library `Double<E>` with `priv` fields and `step(^self, rule: fn([E], Int) -> E)`: `back[i] = rule(front, i)`, then `swap(^self.front, ^self.back)` | O0 | Same four lines as P1. |
| P3 | `world.step(fn(old, i) { old[i] + world.len() })` | O0 | **E0204** `UseWhileWriteActive`, twice, naming `world.back` and `world.front` (private fields). |
| P4 | `world.step(fn(old, i) { old[i] = 3 … })` | O0 | **E0205** "Cannot write to `old` — it has read access only". Fix: "Change the parameter to `old: ^[Int]`", which cannot be built (F6). |
| P5 | Step lambda changes outer `n` without a header / with `fn(^t, old, i)` | O0 | **E0232** / runs and prints `3` (sequential step, ordered). |
| P6 | `view: world.now()`, then `world.step(…)`, then `print(view[0])` | O0 | **E0212** `OwnerMovedWhileViewed` ("`world.back` cannot be changed by `.step()` while `view` is still looking into it"), followed by a cascading **E0514**. |
| P7 | `Double<String>`, `now: fn(self) -> View<E> from self`, two steps | O0, O1, O2 | `ab! 3` on all three. |
| P8 | Identity rule `fn(old, i) { old[i] }` over `String` | O0 | **E0120**: the explicit `.copy()` law holds inside a step. |
| P9 | `BAKED: #run { sim() }` against a runtime `sim()` | comptime + O0 | `11 11`. |
| P10 | `[Token]` with a `Close` impl: `xs.clear()` / `xs = [Token]{}` / `_gone: xs.pop()` | O0, O2 | `clear` prints **no** close for `a` or `b`. Reassignment and pop close them (F5). |
| P10b | 40,000 iterations of push(50 KB string) then `clear()`, against reassignment | O2 | Peak RSS 1,094,048 KiB against 1,086,968 KiB (that number includes the in-process compile). No memory leak; only `Close` is skipped. |
| P11 | The full §4.1 implementation (`new` / `now` / `edit` / `step` with length reconciliation) over `Close` tokens; shrink and grow between steps | O0, O1, O2 | 12 tokens made, 12 `close` lines, each exactly once, identical on all three tiers. |
| P12 | `#Layout(double) World: struct { cells: [Int] }` | O0 | E1105 `Jet.ReservedPackedLayout`: "`#Layout(double)` isn't a known layout variant". |
| P13 | `xs[0] = Token{…}` over a `Close` element | O0, O2 | Closes the old element first, as expected. |
| — | Web | — | **Not probed.** `jet run --os web` is refused ("runs Linux x86-64 ELF images only"), and a `jet build --target web` writes artifacts, which this read-only review must not do. The acceptance case in §6.2 owns this. |

---

## 3. Strongest existing solutions

| System | Source | Mechanism | What it teaches Jet |
|---|---|---|---|
| Verilog/SystemVerilog nonblocking assignment; VHDL signals | IEEE 1800-2017 §10.4.2 and the NBA scheduling region; IEEE 1076 signal and variable assignment; C. Cummings, "Nonblocking Assignments in Verilog Synthesis, Coding Styles That Kill!" (SNUG 2000) | `q <= d` reads old values all step and commits at the end of the time step | This is exactly P35's semantics, and its known cost: **two assignment meanings on one spelling** became the field's best-known bug source and needed a style guide to contain. A declaration-site `#Layout(double)` repeats that trap (A3). The Jet design keeps one meaning of `=` everywhere. |
| Synchronous dataflow (Halbwachs et al.) | Halbwachs, Caspi, Raymond, Pilaud, "The synchronous data flow programming language …", Proc. IEEE 79(9), 1991 | `pre x` names the previous instant explicitly, and the compiler allocates the state | The previous state is a *named, distinct value*, never a reinterpretation of the current name. Jet's `old` parameter is that value. |
| Futhark | Futhark compiler, the `DoubleBuffer` module of its memory passes; uniqueness types `*[]t` | Programs write `loop xs = … for i < n do map (f xs) …`, and the compiler double-buffers loop-carried arrays so the loop allocates nothing | Keeping the functional shape (`new[i] = f(old, i)`) and doing reuse underneath is proven at scale. Jet gets the reuse from `swap`, with no compiler pass. |
| JAX | JAX FAQ, "Buffer donation" (`donate_argnums`) | `new = f(old)`, and XLA reuses the donated input buffer | The same lesson: functional step, storage reuse underneath. |
| Halide | Ragan-Kelley et al., PLDI 2013; `Func::fold_storage` | The algorithm and the schedule are separate, so a schedule never changes results; storage folding cuts a time dimension to a ring of two | Shows what a *layout* choice may do: change storage, never meaning. `double` changes meaning, so it is not a layout (F2). |
| Unity DOTS jobs | Unity Manual, "Job system: NativeContainer" ([ReadOnly]/[WriteOnly], `IJobParallelFor` writes only index *i* unless `[NativeDisableParallelForRestriction]`) | Per-field read and write attributes plus own-index writes, **checked at run time by the safety system, in the Editor and development builds only** | Confirms C46's rule (own element only) is the industry rule. Unity cannot check it statically and drops the check in release. Jet checks it structurally at compile time, at no run-time cost. |
| Bevy ECS | `bevy_ecs::event::Events<E>` docs ("double-buffered"; `Events::update` swaps two buffers each frame) | A **library** type that owns two buffers and an update call | Production double buffering as a library type, not a language feature: Pillar 5's shape. |
| Rust / Rayon | `std::mem::swap`; `rayon` `par_iter_mut().zip(par_iter())` | `step(old: &[T], new: &mut [T])`; borrowck stops writes to `old`, but reads of `new` stay legal | Rust reaches c3's write half for free and misses the read half. Jet's rule form closes both, because `new` is never named. |
| Koka / Roc | Reinking, Xie, de Moura, Leijen, "Perceus: Garbage Free Reference Counting with Reuse", PLDI 2021; Roc's in-place updates of unique values | Functional-but-in-place reuse of unique values | Does not fit stencils: the step needs `old` and `new` alive at once, so in-place reuse of a single buffer is impossible. Two buffers are inherent. |
| Zig, Go, C | `std.mem.swap`; plain slices | Manual ping-pong | No checks at all. This is the baseline for the `#6957` c19 cell. |
| Game Programming Patterns | Nystrom, ch. "Double Buffer" | Current and next buffers with a swap at a defined point; the swap must not happen while anything reads | The rule that no read view may outlive the swap is already E0212 in Jet (P6). |

---

## 4. Unified single-mechanism design

### 4.1 The one mechanism: `DoubleBuffer<E>` in `core.collections`

This is the implementation prototyped as P11 (name per ballot B2):

```jet
/// Two copies of a list for stepped updates: a step reads the current copy,
/// writes every element of the other one, then exchanges the two with no copy.
/// Memory is two lists once the first step has run.
DoubleBuffer: struct<E> {
    priv front: [E],
    priv back: [E],

    /// A buffer whose current state is `start`. Nothing is copied.
    new: fn(start: ^^[E]) -> DoubleBuffer<E> { DoubleBuffer<E>{front: start.move(), back: [E]{}} }

    /// How many elements the current state holds.
    len: fn(self) -> Int { self.front.len() }

    /// The current state, read in place.
    now: fn(self) -> View<E> from self { self.front[0..<self.front.len()] }

    /// Changes the current state between steps: set values, add or remove elements.
    edit: fn(^self, change: fn(^[E])) { change(^self.front) }

    /// One step: element `i` of the next state is `rule(current, i)`, for every `i`
    /// in order; then the next state becomes current. The rule's effects are charged
    /// to the caller of `step`; panics and allocation are ambient.
    step: fn(^self, rule: fn([E], Int) -> E) {
        count: self.front.len()
        loop self.back.len() > count { _stale: self.back.pop() }
        loop i in 0..<count {
            if i < self.back.len() { self.back[i] = rule(self.front, i) } else { self.back.push(rule(self.front, i)) }
        }
        swap(^self.front, ^self.back)
    }
}
```

User program:

```jet
use core.collections.[DoubleBuffer]

rule90: fn(old: [Int], i: Int) -> Int {
    left: if i == 0 { old[old.len() - 1] } else { old[i - 1] }
    right: if i == old.len() - 1 { old[0] } else { old[i + 1] }
    left ~ right
}

run: fn() {
    ^world: DoubleBuffer<Int>.new([Int]{0, 0, 0, 1, 0, 0, 0, 0})
    loop _ in 0..<3 {
        world.step(rule90)
        print("{world.now()[2]}{world.now()[4]}")
    }
}
```

### 4.2 How each criterion is met, with no compiler change

| Requirement | How it holds | Evidence |
|---|---|---|
| c2: reads see the previous state | `rule` receives `front` as a read-only `[E]` | P2, P7, P11 |
| c2: writes go to the next state | The only write in a step is `back[i] = rule(…)` (or `push` on the first step, or after growth) | P11 |
| c2: swap with no copy | `swap(^self.front, ^self.back)` moves two list headers (`Core/Mem/Mem.jet:887-891`) | P2; cost is `#6957` c19 |
| c3: refuse a write to the read copy | E0205 on any write through `old` | P4 |
| c3: refuse a read of the write copy | The write copy has **no name** inside a rule. The only way to reach it is through the store, which `step(^self, …)` holds for writing, so that is E0204. Holding a view across the step is E0212. | P3, P6 |
| C46: own-element writes only | A rule returns exactly one `E` for its own index. Scatter has no surface, so it is written as `para_fold` (or a sequential fold) over `now()` that feeds a rule. | By construction |
| F4 of the prior review: stale elements | Every index of the next state is written every step, so a two-steps-old element is never published | By construction |
| Explicit copy | Keeping an element unchanged is `old[i]` for copyable `E` and `old[i].copy()` otherwise (E0120) | P8 |
| Close and drop exactness | Overwrites close the replaced element (P13); `pop` closes surplus elements; `clear` is never used (F5) | P11: 12 of 12 |
| Structural change | Only between steps, through `edit` on the current state. The next step reconciles the write copy's length (pops surplus, pushes on growth), so no hidden copy and no `E: copy` bound. | P11 shrink and grow |
| Effects of the rule | `rule`'s type writes no row, so its effects pass through to the `step` call site (`spec.md:4465-4467`); `Panic` and `Mem.Alloc` are ambient (`spec.md:3982-3990`). A caller whose row omits an effect the rule performs is refused by the existing row check. | Spec only; unprobed (R-G, A27) |

### 4.3 Tiers (I9)

The type is ordinary Jet in Core, so O0, O1, O2, comptime and web all run the same source through the shared Prelude/CoreLib path, with no second implementation. O0, O1 and O2 were probed (P7, P11), and comptime too (P9). Web is an acceptance case (§6.2).

### 4.4 What is deliberately not added

- No syntax, keyword, marker argument or registry row, so I7 does not apply and the editor grammars do not change.
- No sema rule and no new diagnostic code (I3, I4, I8). The c3 refusals are existing codes, snapshotted in this new context.
- No compiler hook or `__` name. The prototype uses only `priv`; user code is refused `__` names (`Jet.ReservedDunderName`), and Core's `Rows.__rows` hook is not needed (Pillar 5).
- No public `swap` on the type, and no parity-index representation (A10).
- No parallel step in v1 (B3).

---

## 5. Attack matrix

Covers P35 as written, the prior review's design ("prior"), and §4 ("this").

| # | Attack | Applies to | Verdict and mitigation |
|---|---|---|---|
| A1 | **The library route already exists.** Does Jet need a feature at all, given P1? | all | **Partly lands.** P1 is copy-free but unchecked: reading `next[j]` compiles. The type's added value is that the check comes from structure, at zero cost. It replaces nothing in-tree (§6.3) and earns its place only by c3. Keep it small (five members). |
| A2 | **I8 / Pillar 5: can a library express it?** | P35 | **Lands against P35.** It can (F1, P2–P11). The marker fails I8's entry test. |
| A3 | **Two meanings of `=` and of reads** (Verilog). Under a marker, `cells[i] = v; print(cells[i])` prints the old value inside a step and the new one outside. | P35 | **Lands. This is the decisive attack against the marker.** In the design, `old` and the store are different names and `=` always writes now. |
| A4 | **What is a step?** | P35 | **Lands against P35.** No step concept exists. `core.game` frames are runtime-owned (`Core/Game/Game.jet:31-33`), and `para_*` calls are single calls. In this design a step is one call, `step(rule)`, and its boundary is the return, with no new scope construct. |
| A5 | **Partial writes publish two-steps-old data** | P35, prior B3(B/C) | **Closed by construction**: the rule covers every index. |
| A6 | **Double write in one step** (last one wins) | P35 | **Closed**: one return per index. |
| A7 | **Reading the write copy** (c3) | prior | Prior: a write-only filler plus a Double-specific error, and a bracketed write-only filler is impossible (F4). **This design: the copy has no name. Reaching it means capturing the store, which is E0204 (P3).** |
| A8 | **Writing the read copy** (c3) | all | E0205 (P4). **The fix text is wrong** (F6). Repair the general emitter (`Checks.jet:4534-4538`) for lambda parameters whose access is fixed by the expected callable type, and name the lending callee instead of suggesting `^`. |
| A9 | **A read view outlives the swap** | all | E0212 (P6). The message names the private `world.back`, and a cascading E0514 follows (F6, row R-D2). |
| A10 | **Parity-index swap instead of header swap** (prior A11, "flip a parity index") | prior | **Rejected.** A parity bit makes every `now()`, `len` and rule read select between two headers, adding a load and a select per access in the hot loop. Exchanging the headers moves three words, once per step. |
| A11 | **Uninitialized back buffer** (prior A13: "allocated at the same length … nothing needs initializing") | prior | **Lands against the prior design.** Safe Jet cannot make an `[E]` of length *n* without *n* values, and doing it under `#Unsafe` in Core would make a safety claim the library form does not need. This design fills the write copy lazily, pushing on the first step. |
| A12 | **Structural ops apply to both buffers** (prior R4) | prior | **Lands against the prior design.** `push(v)` onto both copies needs `v.copy()`: a hidden copy (against the explicit-copy law) or an `E: copy` bound. Here only the current copy changes, through `edit`, and the next step reconciles length. P11 proves `Close` stays exact across shrink and grow. |
| A13 | **`clear` in the reconcile path skips `Close`** | any implementation using `clear` | **Lands (F5).** The implementation uses `pop` and overwrite. G1 files the defect, and a row requires the `Close` count in the type's tests. |
| A14 | **Per-element indirect call defeats vectorization** | this | **Open risk, measured on `#6957` c19.** The rule is a function value and the type is generic. The release build must inline a statically known rule into `step`'s loop. Gate: the paired cell times the whole step against P1's hand-written loop, and a cases check asserts no indirect call in the release step loop. If it loses, the fix goes in the general inliner or specializer (AGENTS "General root fixes only"), never a `DoubleBuffer` special case. |
| A15 | **No-alias between `front` and `back`** | this | Two distinct owned lists are disjoint by ownership. Whether the backend gets `noalias` facts for two fields of one struct is unverified, so the same cell's disassembly check covers vector ops where P1 has them. |
| A16 | **Bounds checks on neighbor reads** | all | Same as hand-written code (`old[i - 1]`). Parity is required, not elimination. |
| A17 | **Panic in a rule mid-step** | this | `front` is untouched, and `back` holds a mix of overwritten and stale elements, each owned exactly once. Unwind drops both lists normally. If execution continues (a task boundary), the next step overwrites every index. Row R-C requires a case. |
| A18 | **Sequential rule with changed captures** (`fn(^t, old, i)`) | this | Allowed and deterministic: index order is part of the contract (P5). Under a future `para_step`, E0234/E1101 refuse it, as `para_*` already do. |
| A19 | **C46 parallel race** | this | Closed by construction. A parallel engine for the rule form is B3. Until then a parallel solver uses `para_map` plus `DoubleBuffer.new` and pays one allocation per step; the docs must say so. |
| A20 | **Memory is doubled** | all | Inherent (C46 verdict). The type's doc and the spec state it. Peak memory is measured in the `#6957` c19 cell. The prior R8 (`jet inspect shapes` shows both copies) is dropped: shapes are static header facts, and a `DoubleBuffer<E>` correctly shows two list headers. |
| A21 | **Name collision**: Swift's and Kotlin's `Double` is a 64-bit float, and C/Java's `double` too | prior `Double<S>` | **Lands.** `Double<Cell>` reads as a float type to most migrants. B2 recommends `DoubleBuffer<E>`. |
| A22 | **"Store" means `Slots<T>`/`Pool<T>` with handles** (`spec.md:3371-3430`) | P35 wording | v1 covers fixed-shape lists. A handle store needs a rule over live IDs (`fn(old: Slots<T>, id: ID<T>) -> T`), and the lineage and generation facts must name the same slot in both copies. Gap G4, blocked on the `Slots`/`Pool` work. |
| A23 | **`Columns<T>` composition** | all | `Columns<T>` is not built yet (no `Columns` declaration in `Core` or `Compiler/Prelude`; `#6314` c12). Once it is, a rule over columns needs a column-view `old`. Gap G5, blocked on `#6314` c12. Not generalizing early avoids a speculative container trait. |
| A24 | **Hot reload and record/replay** | this | The write copy is garbage between steps. Hot-state migration (D-HOTSTATE1) migrates it harmlessly; replay carries `now`. Nothing is required for v1. |
| A25 | **Compile time and bootstrap** | this | One generic Core type instantiated per `E`, used by no compiler source, so there is no seed staging and no measurable compile-speed effect. |
| A26 | **Card text says `#Layout(double)`** | process | Workers may not reword criteria. c2's spelling, the card title and c4's "editor grammars describe it" (nothing to describe without syntax) are rewritten **only** by the owner's B1 ruling. The same holds for `#6957` c19, whose text opens "`#Layout(double)`: the step-boundary swap costs no more than hand-written double buffering…": under B1 = A no `#Layout(double)` exists, so c19 is unsatisfiable as written until B1 rewords it too (R-F). |
| A27 | **Effectful rules** (the rule's row is unstated) | this | Rule 90 indexes `old[i - 1]`, so a rule may panic; that is ambient and admitted (A17 covers the unwind). A rule may allocate (`.copy()`, P8), also ambient. Any other effect, such as `IO`, passes through `step` to its caller (F4), so `step` is effect-polymorphic over its rule by the general higher-order rule, with no `DoubleBuffer` special case. A sequential rule's effects run in index order. Unprobed in this session: row R-G requires a case where an `IO` rule is accepted under a caller row that grants `IO` and refused under `-[]>`. Which effects a parallel step may admit belongs to B3's own design, not to v1. |

---

## 6. Verdict and binding cutover

### 6.1 Verdict

**PASS** for the mechanism in §4, conditional on ballot B1 = A (owner). The build of c2–c4 waits for B1 and B2 and does not wait for B3. If the owner picks B1 = B (marker), this review's verdict on that option is **FAIL** on I8, A3 and A4, and a new design review would have to define a step construct and a deferred-write semantics before any build.

### 6.2 Cutover under B1 = A

| Action | File | Content |
|---|---|---|
| Add | `Core/Collections/Collections.jet` (after `Rows`, at `:104`) | `DoubleBuffer<E>` exactly as §4.1 (name per B2), with `///` doc examples (`// =>`) for `new`, `len`, `now`, `edit` and `step`. |
| Add | same file, `#Test` blocks | (a) rule-90 output; (b) a `Close` count with shrink and grow between steps, every element closed exactly once (the P11 transcript); (c) a `String` step with `.copy()`; (d) the result baked through `#run { … }` equals the runtime result. |
| Add | `Examples/Collections/DoubleBuffer.jet` and `DoubleBuffer.out` | Rule-90 automaton plus a one-line integer heat diffusion (integers keep the bytes identical across tiers), printing its own state per step (I5). Add a row in `Examples/Collections/README.md` next to the `Rows` entry (`:48`). |
| Add | `Tests/Cases/CollectionsAndMethods/double_buffer_rule_effects_pass_to_the_caller.case` | R-G: a rule that prints runs under a caller whose row grants `IO`, printing in index order on O0, O1 and O2, and the same call under a `-[]>` caller is refused with the existing effect-row code, recorded from the run. |
| Add | `Tests/Cases/CollectionsAndMethods/double_buffer_example_matches_its_golden_on_web.case` | `requires: tool:node`; `copy:` the example; `step: jet build --target web main.jet`; `step: node .jet/build/app.js`; `stdout: = …/DoubleBuffer.out` (pattern of `Tests/Cases/AllocatorFamilies/fixed_backing_example_matches_its_golden_on_web.case`). |
| Add | `Tests/UI/double_buffer_write_read_copy.jet` and `.stderr` | E0205 inside a step rule, after the R-D1 repair. |
| Add | `Tests/UI/double_buffer_reach_write_copy.jet` and `.stderr` | E0204 from capturing the store in its own step, after the R-D2 repair. |
| Add | `Tests/UI/double_buffer_view_across_step.jet` and `.stderr` | E0212, with no cascading E0514 (R-D2). |
| Modify | `Compiler/JetSema/Source/Sema/Ownership/Checks.jet:4534-4538` | E0205 fix for a lambda parameter whose access is fixed by the expected callable type: name the callee's parameter type and say "return the new value"; never suggest `^`. This is a general repair, and any library callback benefits. |
| Modify | `Checks.jet:3824-3827` (E0204, the "being changed in this call" branch) and `:3017` (E0212) | When the conflicting place is a private field of a type from another module, name the caller-visible root binding (`world`) instead. |
| Modify | the E0514 `MutableNeverReassigned` emitter | Suppress it for a binding whose only writing use was a refused call. |
| Modify | `Docs/Spec/spec.md`, after `:3489` | A "Double buffers" paragraph covering what a step reads, the write totality, `edit` between steps, memory ×2, the refusals (E0204, E0205, E0212) and the example link. |
| Modify | `Docs/Spec/Reference/core-library.md` | `core.collections` entry for the type. |
| Add (owned by `#6957` c19) | `Tools/Gauntlet/Entries/<LayoutDoubleSwap>/` and a `measurement-manifest.json` row `layout-double-swap` | Two programs with identical output: P1 hand-written and §4.1. Wall time, peak memory and allocations for the whole step loop. |
| Delete | nothing in-tree | `#Layout(double)` keeps the ordinary E1105 unknown-variant refusal, with no teaching row (greenfield). P35's text and the "Choices the programmer states" bullet in the greenfield-language proposal (uncommitted local proposal notes, not in the tree) are the owner's to amend with B1. |
| No change | `Tools/Editors/*`, `Compiler/JetFoundation/Data/Syntax/*` | No syntax is added. `jet self devtools grammars` must leave `git status --short Tools/Editors` empty. |

**Bootstrap:** single stage. No compiler source uses the type. The diagnostic repairs use no new syntax. Rebuild with `jet build --profile dev Compiler -- --rebuild-core`.

### 6.3 Copies the cutover deletes

- **In-repo: zero.** No simulation in `Examples`, `Tests/Cases`, `Tools/Gauntlet` or `Core` double-buffers state (§2.1). The prior review reached the same result, and it was re-checked here.
- **User-side patterns the type replaces:**
  - the functional step `cells = cells.map(f)`, which allocates and drops *n* elements per step;
  - copy-then-update `next = cells.copy()`, which copies *n* elements per step;
  - the hand-written P1 pair, which copies nothing but has no check that reads of `next` are refused.

### 6.4 Acceptance proofs (recorded with compiler identity)

1. `jet test Compiler --profile golden --filter Collections/DoubleBuffer` (O0, O1, O2).
2. `jet test Compiler --profile cases --filter double_buffer` (web leg and comptime equality).
3. `jet test Compiler --profile ui --filter double_buffer`, plus the existing snapshots of E0204, E0205 and E0212 re-blessed only where R-D1/R-D2 change the text, each checked against its emitter.
4. Core `#Test` blocks in `Core/Collections/Collections.jet` through the `core` suite.
5. `#6957` c19, once B1 has reworded it (R-F): `node Tools/Gauntlet/Harness/run.mjs --entry layout-double-swap`, with Jet/hand-written < 1.00 on wall time and peak memory for the **whole step**. Add a Jet-side release disassembly check that the step loop has no indirect call and has vector ops wherever P1's loop has them. No such Jet check exists today; the Rust-era columnar `vmulpd`/`vaddpd` witness was retargeted on Tower and never rebuilt, so this check is new work.
6. Close gate: repo-wide `jet check --keep-going` and `jet test Tests/Guards`, with zero new failures against the last baseline.

---

## 7. Gaps: ballots and rows

### Ballots (owner; none exist on Tower today)

- **B1: where double buffering is spelled** (this supersedes the prior B1–B3):
  - **A (recommended):** the Core type of §4.1. `world.step(rule90)`; `world.now()`; `world.edit(fn(cells) { … })`.
    - Gains: no syntax, no new sema rule, refusals by construction, one meaning of `=`.
    - Losses: double buffering is chosen per value, not per struct; parallel steps wait for B3.
  - **B:** `#Layout(double)` on a binding or field, plus a new step block in which reads see the old state and `=` writes the new.
    - Gains: P35's literal spelling.
    - Losses: a second meaning of `=` and of reads (A3); a new scope construct; new sema phase tracking; parser, AST, codec, layout-engine and E1105 changes (`DeclarationMarkers.jet`, `Items.jet:1114`, `Lang.jet:117`, `SyntaxCodec.jet:2402`, `Layout.jet:595`, `InspectShapes.jet:351`); a syntax row and grammars.
  - **C:** the prior review's `Double<S>` with `step(fn(now, next) { next.fill(…) })`.
    - Gains: a named write side.
    - Losses: needs a fill-exactly-once sema rule and Double-specific diagnostics (Pillar 5), and a bracketed write-only filler is impossible (F4).

  The ruling's acceptance terms reword the card title, c2 ("`DoubleBuffer<E>` keeps …"), c4 (grammars: "no change, proven clean") and `#6957` c19. c19 today reads "`#Layout(double)`: the step-boundary swap costs no more than hand-written double buffering in a paired two-program cell under the performance gate. Proof: `node Tools/Gauntlet/Harness/run.mjs --entry layout-double-swap`." Under B1 = A it would name `DoubleBuffer<E>.step` and carry R-F's whole-step terms. Without that rewording c19 stays unsatisfiable after B1.
- **B2: the name.**
  - **A (recommended):** `DoubleBuffer<E>`, the pattern's standard name, with no float reading.
  - **B:** `Stepped<E>`, which names the use, not the storage.
  - **C:** `Double<E>`, short, but read as a float by Swift, Kotlin and Java users (A21).
- **B3: parallel step.**
  - **A:** expose the bounded indexed chunk engine as a public Core primitive, with `para_*` re-expressed over it (Pillar 5 destination; its own design card).
  - **B:** a fifth compiler-routed adapter, `para_step`, under the `para_` prefix law (`Spellings.jet:197-213`). This is a Core-only privilege.
  - **C (recommended for `#7029`):** no parallel step in v1. Document `para_map` plus `DoubleBuffer.new` and measure it. Pursue A on its own card (search Tower for an existing chunk-engine card before filing).

### Rows to add to `#7029` (the orchestrator files these; workers do not write Tower)

- **R-A** `DoubleBuffer<E>` (per B1/B2) in `core.collections` with `new`, `len`, `now`, `edit` and `step`. Every index of the next state is written once per step, in index order. The swap is a header exchange. The example's golden matches on O0, O1, O2, web and comptime.
- **R-B** `Close` and drop exactness: across steps and across shrink and grow between steps, every element is closed exactly once on O0, O1, O2 and web. The implementation never calls `List.clear` while F5 is open.
- **R-C** A panic inside a rule leaves the current state intact. Unwind drops each element once, and a following step overwrites every index. Shown by a case.
- **R-D1** E0205 inside a lambda whose parameter access is fixed by the expected callable type gives a fix that names the callee and never suggests `^`. UI snapshot.
- **R-D2** E0204 and E0212 name the caller's binding, not a foreign type's private field, and a refused writing call leaves no cascading E0514. UI snapshots.
- **R-E** Spec paragraph and `core-library.md` entry. `jet self devtools grammars` leaves `Tools/Editors` clean.
- **R-F** (proposed rewording of `#6957` c19 under B1, owner-only; not added to `#7029`) `DoubleBuffer<E>.step` costs no more than hand-written double buffering in the paired two-program cell `layout-double-swap`: the cell times the whole step, not only the swap, and a release cases check shows no indirect call in the step loop.
- **R-G** The rule's effects pass through to the `step` call site: an `IO` rule runs, in index order, under a caller row that grants `IO`, and is refused under a `-[]>` caller; panics and allocation stay ambient. Shown by a case on O0, O1 and O2.

### Gaps outside this card

- **G1** `List.clear()` skips `Close` on removed elements (P10, O0 and O2). Attach it as a criterion to the card that owns `Close` or collection drop semantics, or file it if none exists. It needs a case on O0, O1, O2 and web counting closes for `clear` against reassignment.
- **G2** E1105 `Jet.ReservedPackedLayout` covers both "reserved packed" and "unknown variant" (P12). Route it to `#6520`, which owns `packed` and E1105.
- **G3** The greenfield-language proposal (uncommitted local proposal notes, not in the tree) still lists a whole-struct `soa` layout argument, which conflicts with D-SOA-SITE1. The owner amends it with B1.
- **G4** Double buffering for a handle store (`Slots<T>`/`Pool<T>`), with identical ID lineage and generation in both copies. Blocked on that store work.
- **G5** A `Columns<T>` rule form with column views. Blocked on `#6314` c12.

---

## 8. Disposition of the 2026-12-05 review

| Prior item | Disposition |
|---|---|
| F1, F2, F3 (type-site marker, retired shape, no step) | **Kept**, re-verified at `Markers.jet:451-463` and §2.1. Its line cites drifted (for example `Mem.jet:674` is now `:887`, `Items.jet:1117` is now `:1114`). |
| F4 (stale elements) | **Kept.** Closed by construction (§4.2). |
| F5 (C46 closed) | **Kept.** The own-element writer is the rule itself. |
| F6 / R9 (spec drift) | **Done.** `spec.md:1577-1592` states the live menu. |
| B1 | **Superseded** by B1 above. Option C is now the prior design itself. |
| B2 (what a step is) | **Folded** into B1-A: one call, boundary at return. |
| B3 (unwritten elements) | **Dissolved**: totality comes from the rule form. No ballot needed. |
| R1 (`Double<S>` over `[T]` and `Columns<T>`) | **Narrowed** to `[E]` (R-A). `Columns<T>` becomes G5. |
| R2 (swap on return; no swap on failure) | **Kept** as R-A and R-C. |
| R3 (fill-count sema rule) | **Rejected**: a Core-only rule (Pillar 5). Unnecessary under the rule form. |
| R4 (structural ops on both buffers) | **Rejected** (A12). Replaced by `edit` plus reconciliation (R-A, R-B). |
| R5 (two Double-specific diagnostics) | **Rejected** (I8, Pillar 5). Replaced by general repairs R-D1 and R-D2. |
| R6 (view escape) | **Kept**, proven by P6, in the `double_buffer_view_across_step` snapshot. |
| R7 (scatter through `para_fold`) | **Kept** as documentation in the example and spec. |
| R8 (`inspect shapes` shows both copies) | **Dropped** (A20). |
| R10 (`Double<Pool<T>>`) | **Kept** as G4. |
| A12 (web "holds") | **Unproven** there, and still unproven here. Owned by the R-A web case. |

---

## 9. Where each gap lives (2026-12-24)

`DoubleBuffer<E>` was built as B1-A and B2-A ratified it. The gaps of §7 are rows on these cards:

| Gap | Where |
|---|---|
| R-A | `#7029` c9. The ratified ballot names no `len`, so the length is `now().len()`. |
| R-B | `#7029` c5 |
| R-C | `#7029` c6 |
| R-D1, R-D2 | `#7029` c7 |
| R-E | `#7029` c4 |
| R-F | `#6957` c19 |
| R-G | `#7029` c8 |
| G1 | `#6567` c14 |
| G2 | `#6520` c9 |
| G3 | Settled by D-SOA-SITE1. |
| G4, G5 | `#6314` |
