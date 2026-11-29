# Design Review: Honest `Slots<T>` / `ID<T>` — copy lineage and the `get` place

Date: 2026-11-28
Scope: what a copied `Slots<T>` hands out, and the one optional lookup on
lists, maps, views and `Slots`. Checked against Jet IR
(`Compiler/JetIR/Source/BuildPools.jet`, `BuildExpr.jet`, `BuildMaps.jet`),
Sema (`Calls/SharedOwner.jet`, `Statements/Assignments.jet`,
`Expressions/Literals.jet`) and the parser
(`Parser/Statements.jet` `parser_expression_lvalue`). The memory-trio review
(`2026-11-27-zero-magic-memory-trio-review.md` §5) covers the pool's place in
the memory model; this review covers the two defects it did not: copies, and
the missing optional place.

## 1. What is broken today

Probed with the dev compiler at the base commit:

1. **A copy mints the IDs its source mints.** After `c: a.copy()`, `ai:
   a.add(x)` and `ci: c.add(y)` are equal, and `a.has(ci)`, `c.has(ai)` are
   both true. New entries inherit entry 0's tag, so every copy of one store
   shares one tag forever.
2. **A copy shares writes.** `c: a.copy(); c[x].v += 100` changes `a[x]`
   too, and `c.remove(x)` removes from both. The entries buffer is a counted
   list that copies share; `add`, `remove` and the `slots[id]` write place
   never make it unique, which every other list write does
   (`ir_make_unique`).
3. **No optional place.** `slots.get(id)` does not exist; `xs.get(i)?.v += 1`
   is E0165; `slots[id]?.name` is E0047 with a fix that does not lead
   anywhere.

## 2. Strongest existing designs

- **slotmap (Rust)** keys carry `(index, version)`; a `SlotMap` is `Clone`
  and the clone *does* accept the source's keys and mints the same new keys.
  It documents that keys are only meaningful against the map that made them
  and leaves cross-map use undetected. Jet's spec already promises more
  (an ID from another store reads as missing), so slotmap's answer is the
  bug, not the bar.
- **Bevy `Entity`** is `(index, generation)` scoped to one `World`; worlds are
  not cloned in practice, so the question never arises. A fork-able store
  needs a store identity in the key.
- **Generational arenas with arena ids** (`thunderdome`, `generational-arena`
  forks with an `ArenaId`) carry a per-arena id in every key and compare it
  on every access — the lineage design below, at whole-store granularity.
- **Optional chaining as a place.** Swift (`dict[k]?.field += 1`) and C#
  (`a?.b = c`) both treat `?.` on the left as "write when present, skip the
  right side otherwise"; Swift evaluates the base and key, tests, then the
  right side. Kotlin refuses `?.` on the left of compound assignment. Jet
  takes Swift's evaluation order and spells the lookup once, as `get`.

## 3. Design

### 3.1 Lineage (copies never mint each other's IDs)

- The store carrier becomes `(lineage: I64, entries: [Entry])`. `lineage` is
  the 32-bit tag every entry this store adds is stamped with (the high half
  of the entry's generation word; the low half counts removals). `0` means
  "not minted yet": a store mints at its first add, from the program-wide
  tag counter (an atomic add, stopping with a named error before it wraps).
- **Every mutation first owns the entries.** `add`, `remove`, the `slots[id]`
  write place and the `get` write place run one helper: if the entries
  buffer is shared (another copy holds it, or it is a frozen constant), the
  store resets its lineage to `0` and makes the buffer its own
  (`ir_make_unique`). Its next add mints a fresh tag.
- Entries keep their per-slot tags through a copy, so every ID made before
  the fork reads in both copies; every entry added after it carries a tag
  only that copy has. Hence after a fork where both sides add,
  `a.has(ci)`, `c.has(ai)` are false and `ai != ci` (the generation words
  differ).
- The stop path tells removed from foreign: an ID whose tag differs from the
  slot's, or whose index the store never reached, "was not made by this
  store"; a matching tag with a newer removal count "was removed".

### 3.2 `get` is the one optional lookup, and it is a place

- `Slots<T>.get(id) -> T?` joins the existing `List.get`, `Map.get` and view
  `get` rows. It is a value read on the find's live flag.
- `c.get(k)?.path (op)= value` is a write place on a list, view, map or
  `Slots`. The parser accepts it only in exactly that shape (one `?.`,
  directly after a one-argument `get`), and files it as an index of kind
  `Get` under the field path. Sema checks it as the plain `c[k].path` write
  — same access rules, same errors for a read-only receiver, a stored
  optional, a computed field — and then records the index as the guarded
  kind. A user type's own `get` is refused (only the four collections have
  the place).
- Evaluation order (IR): receiver place and key; the lookup (Slots: live
  flag; list and view: bounds test; map: `map.find`); a miss skips the rest
  of the statement; the right side; the receiver made unique; the element
  address from the index the lookup found; the write. One lookup — the
  address after the right side is index arithmetic, not a second search.
- A right side that writes or moves the collection (`f(^world)`, a writing
  method on it) is refused: the lookup's index must still name the entry.
  Reading the collection on the right is fine; a copy the right side keeps
  is split off by the make-unique that follows it.
- `c[k]?.member` stays E0047; when the `?.` follows an index, the fix
  rewrites it to `c.get(k)?.member`.

## 4. Attacks

| Attack | Outcome |
| --- | --- |
| Fork, add on both sides, cross `has` | Distinct tags → false both ways; covered by the fork golden on O0/O1/O2 |
| Fork, write through a pre-fork ID on one side | The write owns the entries first → the other side is unchanged (golden) |
| Copy, drop the copy, add on the source | Buffer unique again → the source keeps its tag; its old IDs stay valid |
| Comptime constant store, two uses | Each use is a copy of one store: its entries take the lineage the constant mints once per run (published by compare-exchange), the use itself has none, so an ID from one use reads in every use and each use's first add mints its own (golden) |
| Copy before the first add | Both lineages are 0 → each mints its own at first add |
| Two threads mint at once | Counter is an atomic add → distinct tags |
| Counter exhaustion | Stops with a named message before the 32-bit tag wraps |
| `world.get(b)?.hp = hit(^world)` | Refused in sema (right side writes the collection) |
| `world.get(b)?.hp = world.get(c)?.hp ?? 0` | Allowed: the right side only reads |
| `m: world.get(b)` then `m.hp -= 1` | `m` is a copy (`get` as a value is `T?`); `world` unchanged |
| read-only receiver | Same error `world[b].hp = …` gives |
| `[K: T?]`, `m.get(k)?.f = v` | `get` gives `T??`; the write is the `m[k].f` write and gets today's optional-field error |
| missing / removed / foreign key | Statement skipped; right side not run (golden counts calls) |

## 5. Verdict

Sound with the rules above. The two IR defects (shared tag, shared buffer)
are correctness bugs and are fixed together, because the fix for one (own the
entries before a write) is where the other's re-mint happens.

Not in this change, and kept open on the card: the whole-program layout
facts (index width from a compile-time capacity, generation-free append-only
stores, check-free indexing, tag bytes only for multi-lineage element types,
the layout report). They need a capacity spelling and a conservative
whole-program lineage count shared by sema `reflect()` and IR; the carrier
change here keeps IDs at 16 bytes.

## 6. Cutover (binding)

- `BuildPools.jet`: carrier tuple, lineage word, own-entries helper on every
  mutation, atomic mint, removed-vs-foreign stop text, `get` read, `get`
  place lookup.
- `BuildTypes.jet` / `BuildExpr.jet` comptime: the new carrier.
- AST `IndexKind.Get`, checked `TIndexKind.Get`; their codecs, closed-view
  list and formatter.
- Parser `parser_expression_lvalue`: the `get` place shape.
- Sema: `Slots.get` row; `Get` index check and the right-side refusal; the
  E0047 fix-it after an index.
- IR assignment path for a `Get` place.
- Spec Slots/ID section and the collections `get` row; Examples
  (`Memory/EntityWorld.jet`), JetCLI Slots tests; UI snapshots for every new
  or reworded diagnostic.
