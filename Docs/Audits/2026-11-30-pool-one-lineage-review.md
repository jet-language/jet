# Design Review: one-lineage stores and compile-time IDs

Date: 2026-11-30
Scope: the lineage-count part of the honest pool. The ratified cross-ID
decision says "the tag's bytes are carried only when an element type can
have more than one lineage", and its lineage count is "conservative" and
"whole-program". `2026-11-29-pool-capacity-width-review.md` §7 left the
count out, and with it the bounds check. This review also covers the
compile-time `ID<T>` constant, which stopped the build with an internal
error. It is checked against JetIR (`BuildPools.jet`, `BuildOwn.jet`,
`BuildExpr.jet`, `Build.jet`, `BuildMerge.jet`), Sema reflection
(`Target/Layout.jet`) and the spec's `Slots` section.

## 1. What is broken today

1. **Every store carries a tag.** A program that makes one `Slots<Hero>`
   in `run` and never copies it still stamps each entry and each ID with
   a lineage tag. Every `pool[id]` compares two tags, and it still tests
   the index against the entries' length.
2. **A compile-time ID stops the build.** `FAR: #run far()` (where `far`
   adds to a local `Slots<Hero>` and returns the ID) passes sema. The IR
   then fails with `ir.build unlowered: struct constant field index`,
   because no case of `ir_comptime` takes an `ID<T>`.

## 2. Strongest existing designs

- **slotmap / generational-arena (Rust).** Every key carries its version.
  There is no whole-program view, so nothing can be left out.
- **EnTT / flecs.** A world is a single registry, and entity IDs carry a
  version. Cross-world misuse is not detected at all.
- **Whole-program devirtualization (LTO, Swift WMO).** A closed-world fact
  is assumed during lowering. A separate check guards it, and a wrong fact
  makes the build fail, not the program. That is the model here.

## 3. The rule

An element type `T` has **one lineage** when all of these hold in a
whole-program build (one with a program entry):

1. Exactly one store of `T` is made while the program runs. The one
   `Slots<T>.new()` (or `Slots<T, N>.new()`) that the build lowers sits in
   the program entry, outside every loop. No call and no function value
   names the entry, apart from the start-up code that runs it once.
2. No store of `T` is ever copied. No copy glue for a `Slots<T>` is
   reachable: not a copy of the store, not a copy of anything that holds
   one, and not a copy made inside a generic Core body.
3. No compile-time constant of `T` exists: no `Slots<T>` constant and no
   `ID<T>` constant, whether it is named or written inline with `#run`.

Every other element type, and every type in a build with no program
entry (a library, a test image, compile-time evaluation), has **several
lineages** and keeps today's layout.

## 4. How the build decides

Copies (rule 2) are only visible once the IR is built. The clone glue of a
generic Core body is made per instance. So the count is computed in two
steps:

1. **Before lowering** (`ir_pool_facts`), the checked bodies give a cheap
   candidate set. `T` is a candidate when the program's bodies hold
   exactly one `Slots<T>.new` node, and that node is in the entry
   function. No body makes a store of a type parameter. No constant and
   no compile-time literal has a type that holds `Slots<T>` or `ID<T>`.
   Every candidate is laid out with one lineage.
2. **After lowering**, the build checks the candidates against what it
   actually built (`ir_pool_verify`):
   - the lowered `new` sites of `T`: exactly one, in the entry, outside
     every loop;
   - the `#copy` glue of `T`'s entries list. Every copy of a store copies
     its entries through that helper (`ir_copy_fixup_at` →
     `ir_copy_helper`), so the helper is in the module exactly when some
     copy of a store of `T` is;
   - the `Call` and `FunctionAddress` ops that name the entry, of which
     only the start-up code's one call may exist;
   - compile-time stores and IDs of `T` that were lowered.

   A candidate that fails any check is marked several, with its cause, and
   the module is built again. Only programs whose stores need it pay for
   the second build, and the compiler itself makes no store.

The parts record what they lowered in `IRModule.pool_marks`. The merge
joins the marks, so the check never depends on which part built what.

## 5. The one-lineage layout

| | several lineages | several, add-only | one lineage | one, add-only |
|---|---|---|---|---|
| store | lineage, live, entries | lineage, live, entries | live, entries | live, entries |
| entry | generation, value | tag, value | value | value |
| ID | index, generation | index, tag | index | index |
| `pool[id]` live test | bounds + stamp | bounds + tag | value present | none |

With one lineage, every ID of `T` was made by the one store. Its index is
below the entries' length, because entries are never removed and the
store is never cleared or replaced. That is why the bounds check goes.
A removed slot keeps its place with no value, and slots are never reused,
so "the value is present" is the whole live test. With add-only as well,
no slot ever empties, so `pool[id]` is the address computation and the
load. `get` and `has` are the same test. A missing ID stops with "its
pool slot was removed", because no foreign ID can exist.

The Layout row of `jet inspect choices` names the lineage count and its
cause: "one lineage (one store, made once in `run`, never copied)", or
the first rule that failed ("several lineages: a store of it is copied",
"…made in a loop", "…made outside the program entry", "…made at N
sites", "…a compile-time store or ID of it", "…a store of a type
parameter").

## 6. Compile-time IDs

An `ID<T>` constant lowers to the ID record. Its index comes from the
constant's `index` field. Its stamp keeps the compile-time removal count
under lineage tag 0, and no run-time store ever mints tag 0. The ID
therefore reads as missing in every run-time store: `has` is false, `get`
and `remove` give `None`, and `pool[id]` stops saying another store made
it. That is the meaning the ratified decision gives a foreign lineage's
ID. A compile-time ID of `T` makes `T` several (rule 3), so the stamp is
always laid out.

## 7. Reflection

`T.reflect().layout` is computed while sema checks bodies, before the
whole program's stores are known. Sema reports no layout for `ID<T>` and
`Slots<T>` today (`jet_target_layout_native_type` returns None for both),
so it claims nothing that the IR's fact could contradict. The rule for
reflection: if reflection answers a layout for a type that holds `ID<T>`
or `Slots<T>`, the answer is the several-lineage, 64-bit layout, and the
IR must pin `T` to that layout (several lineages in both sema and IR).
This cut does not make reflection answer; `2026-11-30-pool-reflected-layout-review.md`
does, by pinning only what compile-time code reads.

## 8. Attacks

- **A store copied by generic Core code** (`[World].copy()`, an
  `Option<World>` box written after sharing). The clone glue is built per
  instance and reaches the entries list's `#copy` helper, so step 2 sees
  it.
- **The entry is called again** (recursion into `run`, `f: run` then
  `f()`). The `Call`/`FunctionAddress` scan sees it.
- **The store is made in a lambda, a task or a defer.** A lambda or task
  body is a function of its own, not the entry, so the `new` site fails
  the "in the entry" check. A defer is lowered inline, outside every loop
  unless it sits in one.
- **Bounded store at its limit.** The index width still comes from the
  widest store. `Spent` and `Full` are unchanged.
- **Threads.** One store can be shared by borrow or a `Shared` cell.
  There is still one lineage, and the IDs stay valid.
- **A wrong fact.** Step 2 makes the build lay `T` out again with several
  lineages. No build ships a one-lineage layout that the IR did not
  verify.

## 9. Verdict and remainders

Ship §3–§6. The reflection remainder (§7) is closed by
`2026-11-30-pool-reflected-layout-review.md`: compile-time code that reads
such a layout pins its element types, and the program build answers every
other read with the layout it uses.
