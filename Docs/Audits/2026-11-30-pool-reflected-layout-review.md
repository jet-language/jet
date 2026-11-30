# Design Review: reflected layouts of types that hold IDs and stores

Date: 2026-11-30
Scope: the reflection remainder of `2026-11-30-pool-one-lineage-review.md`
§7 and §9. `T.reflect().layout` must report the size of a type that holds
an `ID<E>` or a `Slots<E>`. Any two reads of the same layout in one program
must agree (AGENTS.md I9): at compile time and at run time, on O0, O1 and
O2. Checked against Sema reflection (`Target/Layout.jet`,
`Comptime/Reflection.jet`, `Expressions/FactReads.jet`), JetIR
(`BuildPools.jet`, `BuildExpr.jet`, `BuildMerge.jet`, `Build.jet`), the
driver's comptime flush (`Pipeline.jet`) and the CLI's program builds.

## 1. What is broken today

1. **No size.** `jet_target_layout_native_type` returns None for `ID<E>`
   and `Slots<E>`. A struct that holds one reports `size: null` and no
   field offsets. The card's proof needs "width follows capacity" to show
   in `reflect().layout`, and it cannot.
2. **Two answers in one program.** The ID's bytes follow whole-program
   facts: the widest store, add-only, the lineage count. Sema reflects
   while it checks bodies, before those facts exist. A constant answer
   from sema would disagree with the binary whenever the IR picks a
   narrower layout.

## 2. Strongest existing designs

- **Rust `size_of::<T>()` is a `const fn`.** The answer is fixed before
  codegen, so the layout cannot depend on whole-program facts. Rust picks
  "one answer" and gives up program-wide narrowing.
- **Zig `@sizeOf`.** This is also comptime. Zig lays a type out once and
  reuses that layout.
- **C++ `sizeof`.** This is a constant expression, with the same trade.

Each of these keeps one answer by computing the layout before anything
whole-program is known. Jet's IDs narrow on whole-program facts, so a
constant answer would be either wrong or pessimistic for every program.

## 3. The rule

Every read of `T`'s layout within one program gives the same answer.

1. Sema lays out a type that holds `ID<E>` or `Slots<E>` with each at its
   conservative layout: a 64-bit index, a generation, several lineages.
   That is 16 bytes for an ID and 40 for a store. The layout's guarantee
   is "set by the program's stores" (`LAYOUT_GUARANTEE_STORES`).
2. A fact read (`T.reflect().layout`, `T.reflect().fields`) of such a
   layout does not fold to a constant. It reads the field off the
   TypeInfo record, which the IR build answers. The constant fold of a
   compile-time item (`Comptime/Fold.jet`) likewise does not project
   `layout` or `fields` off such a record: that item is evaluated, which
   pins (rule 3). An item or computed local whose value is the whole
   record still folds to the record; nothing at compile time read its
   layout, and the program lays the record out with its own answer
   (rule 4).
3. **Compile-time code** that materializes such a TypeInfo record pins
   every element type `E` the reflected type holds
   (`IRModule.pool_pins`). This covers a `#run` item, a module value, and
   any helper either one calls. The driver carries the pins out of each
   comptime build (`JetDriverCompileTrace.pool_pins`) into the lowering
   inputs and `IRChecks.pool_pins`. The program build lays each pinned `E`
   out conservatively, so the binary matches what the compile-time code
   read.
4. **The program build** answers the record with its own layout of `T`:
   the size, alignment and stride, and each field's offset and size, from
   its type rows. If `E` was pinned, the answer is the conservative layout
   from rule 1. If `E` was not pinned, the answer is the narrowed layout
   the binary uses.

So a compile-time read and a run-time read never differ. Either nothing
read the layout at compile time, and only the program answers, or
something did, and the program uses that layout.

The Layout row of `jet inspect choices` names a pin: "index I64 (64
checked bits), a 64-bit generation and several lineages, pinned: the
layout of `Link`, which holds it, is read at compile time".

## 4. Why fold-time reads stay compile-time only

`T.reflect().layout` written directly in run-time code is E0302 ("fact
read `reflect().layout` is compile-time only"). This cut does not change
that. Run-time code reads the layout through a bound record
(`info: T.reflect()`, then `info.layout.size`). The proof uses that form.

## 5. Attacks

- **The pin is too coarse.** Materializing a TypeInfo at compile time
  pins even when only `.name` is read. This is conservative: the program
  loses narrowing for that `E`, and it never gets two answers. A finer
  rule would need field-level use tracking in the comptime evaluator. No
  existing pass gives that.
- **Merge order.** Parallel comptime parts each record pins, and the
  merge concatenates them. A pin is idempotent, so order does not matter.
- **A pin for an element type no store names.** That `E` has no fact
  row, so it is already conservative. The pin is skipped.
- **A field renamed in the layout shape.** The IR matches fields by their
  declared name. A field the row does not name keeps sema's value, which
  is conservative only when that field holds no ID. No layout shape renames
  a field today.
- **I9 across tiers.** The answer comes from type rows, which no
  optimization level changes. O0, O1 and O2 read the same record.

## 6. Verdict

Ship §3. The one-lineage review's remainder (§7, §9) is closed by this
cut.
