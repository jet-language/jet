# Design Review: bounded `Slots<T, N>`, `Refused<T>` and the per-type index width

Date: 2026-11-29
Scope: the capacity, refusal and index-width part of the honest pool
(`2026-11-28-honest-pool-id-review.md` §5 deferred the layout facts). It is
checked against Sema (`Calls/Static.jet`, `Calls/SharedOwner.jet`,
`Expressions/Literals.jet`), JetIR (`BuildPools.jet`, `BuildTypes.jet`,
`Build.jet`), the `jet inspect choices` report (`JetCLI InspectChoices.jet`)
and Core (`Core/Mem/Mem.jet`). The ratified pool-capacity decision is the
contract. This review records how the compiler meets it and which parts
are left.

## 1. What is broken today

1. **A store has no bound.** `Slots<T>` grows until memory runs out, so a
   program cannot say "at most 1024 heroes". `add` never refuses.
2. **Every ID is two words.** `ID<T>` is `{index: I64, generation: I64}`
   whatever the program holds. A store that can never hold more than 1024
   values still spends 8 bytes on an index whose top 54 bits are zero.
3. **No size facts.** No report says how wide a type's IDs are or why.
   `len()` and `capacity()` do not exist.

## 2. Strongest existing designs

- **Fixed-capacity pools** (EnTT, slotmap's `HopSlotMap` with reserved
  capacity, Bevy's `Entities`): the capacity is the index range, so the
  index takes the narrowest integer that holds it. A full pool refuses at
  insertion and hands the value back (Rust's `try_insert` →
  `Err(value)`). The refusal is a value, not a panic.
- **Whole-program layout** (MLton, Zig's comptime-known sizes): a width a
  closed program can prove is chosen once for the whole program and shared
  by every use. It is never chosen per function, so two functions never
  disagree.

## 3. Design

### 3.1 Spelling the limit

`Slots<T, N>` with `N` a whole-number literal is a bounded store. It holds
at most `N` values at once. `Slots<T>` stays unbounded. An alias works as
the type does: `Heroes: Slots<Hero, 1024>`, then `Heroes.new()`. A limit
that is not a whole number is E0119 ("the `Slots` limit `x` is not a
whole number"). That code already covers a type argument of the wrong
kind, so no new code is minted. `capacity()` exists only on a bounded
store. `len()` exists on every store and counts the live values.

### 3.2 Refusal

A bounded `add` returns `ID<T> | Refused<T>`, as the Result
`Result<ID<T>, Refused<T>>`. `Refused<T>` is a prelude error struct
`{value: T, reason: RefusedReason}`, beside the channel's `SendRefused<T>`:
`Slots` needs no `use`, so neither does what its `add` fails with.
`RefusedReason` is `Full | Spent`:

- `Full`: `len() >= capacity()`.
- `Spent`: the store has used every index its element type's IDs can
  name.

The refused value comes back owned: `heroes.add(h) !! { keep(err.value) }`.
`Refused` joins the standard error family (`impl Refused -> Err`), so `!`
propagates it. An unbounded `add` keeps returning a bare `ID<T>`.

### 3.3 The index width fact

The width is a property of the element type, not of one store: an
`ID<Hero>` may meet any store of `Hero`. The fact is computed once per
build over the whole program (`IRProgram.pools`, in `ir_build_program`).
Every type the build interned is scanned:

- Each `Slots<E, N>` raises `E`'s bits to the narrowest unsigned width
  that numbers `N` positions (8, 16, 32 or 64).
- Each unbounded `Slots<E>` raises them to 64.
- A `Slots<X>` whose element names a type parameter may be any element's
  store, so its bits reach every element type.
- An element type no store names keeps 64 bits.

`ID<E>` is laid out as `{index: U<bits>, generation: I64}`. A width of 64
keeps the signed word it had. Every ID load widens the index to a word
first, so all comparisons and addressing stay word-sized. Every store of
an index narrows it once.

A build with no program entry, such as compile-time evaluation, the
runtime library or a test image, has no closed program. It lays every
element type out at 64 bits, as the dev compiler does today.

### 3.4 When a store runs out

A store's positions are append-only: a removed slot is never reused, as
before. When the next position is `2^bits` (bits < 64), a bounded add is
refused `Spent`. When the live count is the limit, it is refused `Full`.
An unbounded store's element type is always 64 bits wide, so an unbounded
add needs no `Spent` check.

### 3.5 The layout report

`jet inspect choices` gains a `Layout` kind. It has one row per element
type that a store of the program names, in this form:

`ID<Hero>: index U16 (16 checked bits) because its widest store is
Slots<Hero, 1024>; ID 16 bytes, entry stride 24 bytes`

The cause is one of three:

- the widest bounded store;
- an unbounded store `Slots<E>`;
- a store of a type parameter.

The decision says layout is not identity budget, so checked bits, ID
bytes and stride are reported separately.

## 4. Attacks

- **Two functions disagree on the width.** They cannot: there is one fact
  per build, read by `ir_value_type_laid` for every `ID<E>` and
  `Slots<E…>` row.
- **A generic body narrows an ID it should not.** `Slots<T>` in a generic
  body is interned with `T` unresolved, so it raises every element type's
  bits.
- **A bounded store under an unbounded type.** Any `Slots<E>` anywhere in
  the program makes `E` 64 bits wide. A store reached through the
  unbounded type then never needs `Spent`.
- **The comptime image lays a store out differently.** Compile-time
  evaluation is always 64 bits wide. A compile-time store crosses into the
  program as its entries (`ir_pool_comptime`), not as IDs, and an ID
  constant is refused already.
- **I9.** The width changes only the bytes, never a result. O0, O1, O2 and
  web read the same fact.

## 5. Verdict and remainders

Ship 3.1–3.5. These parts of the decision are not in this cut:

- `new(limit:)`, a runtime limit below `N`;
- window reclaim of retired front rows (positions stay append-only, so
  `Spent` is reached at `2^bits` positions);
- a `Memory` refusal (allocation failure stays ordinary propagation);
- narrowing a refusal away under a room proof;
- `ID<T>.reflect()` reporting the width (reflection runs before the
  whole-program fact exists).

Generation omission for add-only element types and the bounds check are
reviewed in §6–§7, which follow in this cut.

## 6. Add-only element types (no generation)

An element type is add-only when no `remove` names a store of it in any
body of the program and no generic body removes from a type-parameter
store. Its slots and IDs carry no generation word:

- entry `{tag: U32, value: T?}`;
- ID `{index: U<bits>, tag: U32}`.

The tag is the store's lineage tag (the high half of today's generation
word). It is kept because a copy of a store must still tell its IDs from
the original's. It is a lineage check, not a generation check: a slot of
an add-only store never empties at run time, so a live check is only
`index < length && tag == id.tag`, two 32-bit tags compared. `get`, `has`
and `pool[id]` emit no generation compare. The value stays `T?` so
`ids()` and a compile-time store read one entry shape: a compile-time
store of an add-only type crosses as its values, each entry stamped with
the constant's lineage tag (`ir_pool_comptime`); an entry the compile-time
run removed stays empty, and no run-time ID can name it, since IDs do not
cross from compile time and `ids()` skips it.

## 7. The bounds check

The bounds check guards the entries buffer. It can only go when every ID
of the element type provably indexes inside every store of it. That needs
either one lineage per element type, or storage reserved for the whole
index range. A conservative whole-program lineage count (one `new` site
that runs once, and no copy of any value that holds such a store) is not
sound against clone glue generated inside generic Core bodies. So this
cut keeps the bounds check everywhere. That remainder is stated in the
card's evidence.

Superseded by `2026-11-30-pool-one-lineage-review.md`. The lineage count
is now taken from what the build lowered: every copy of a store, clone
glue included, passes through one copy fixup that marks it, and a refuted
count rebuilds the program with the type at several lineages. With one
lineage the bounds check goes; with several it stays.
