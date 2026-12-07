# Adversarial review: handles that read like links, `Shared` cells, and the retirement of `@T`

Date: 2026-11-25. Card: #7031, criterion 1.

Subject: owner ballot D-HANDLE-NAV1 (greenfield proposal item P9), which
reopens D-MEMREF1=A under the owner direction of 2026-11-25: free `@`, retire
live links `@T`, and engineer away two downsides rather than mitigate them.
Sharing an object must not need a pool first, and a handle to a removed item
must not be only a run-time stop. Option A makes `ID<T>` and `Row<T>` handles
follow through the one store in reach (`who.parent?.name`), shares single
objects through `Shared` cells, and turns stale handles into a compile-time
question through liveness proofs. Sites were read at dev `8f4309b5023`
(`.agent-worktrees/Main-dev-collectall`). Probes ran on the installed
`jet a0.0.46`, which still spells write marks `&` and `:=`, from single files
in a scratch directory that was deleted afterwards. Decisions were read with
`tower decision show`. This review was made by a fresh agent and repaired the
ballot in place; each verdict below is for the repaired text, and the
finding that forced each repair is stated.

## The strongest alternatives, at their best

- **Rust slotmap and generational arenas** (docs.rs/slotmap, crate docs,
  https://docs.rs/slotmap/latest/slotmap/). A key is a 32-bit index and a
  32-bit version, 8 bytes, and `Option<Key>` stays 8 bytes. Insert, lookup
  and remove are O(1); a removed key stays invalid; keys and maps serialize
  and stay valid after a round trip. `new_key_type!` gives each map its own
  key type, so a key from the wrong map is a compile error. Its stated
  limits: after 2^31 reuses of one slot the version wraps and a spurious
  match "could potentially occur", safely; a key used on another map of the
  same key type is "safe, but unspecified, and can not be detected at
  runtime"; every lookup names the map (`people[ben]`).
- **Bevy entities** (docs.rs/bevy 0.15, `bevy::ecs::entity::Entity`,
  https://docs.rs/bevy/0.15.0/bevy/ecs/entity/struct.Entity.html). An
  `Entity` is a 32-bit index plus a generation, 8 bytes (`to_bits` gives a
  `u64`). It is valid only in the world it came from; elsewhere a lookup
  "will either fail or return unexpected results". Lookups go through
  queries (`query.get(e)` returns a `Result`), and structural changes are
  deferred through `Commands`, so a despawn inside a system does not
  invalidate the entities that system is iterating.
- **Vale generational references** (verdagon.dev, "Generational
  References", https://verdagon.dev/blog/generational-references, and
  "Zero-Cost Borrowing with Vale Regions"). Every object carries a
  generation; a non-owning reference stores the generation it expects and
  checks it on dereference. Sharing needs no store at all, and regions
  remove the check for data a pure call cannot change. The cost is a check
  per use outside regions and a generation word per object.
- **Swift references** (The Swift Programming Language, "Automatic Reference
  Counting" and "Optional Chaining",
  https://docs.swift.org/swift-book/documentation/the-swift-programming-language/optionalchaining/).
  Classes are counted references, back edges are `weak` and read as `nil`
  once their object is gone, and optional chaining assigns: in
  `a?.b = f()` the right side is not evaluated when `a` is nil. Strong
  cycles leak silently.
- **Java references** (The Java Language Specification, chapter 4.3
  "Reference Types and Values" and 12.6 "Finalization of Class Instances").
  Every object is a reference under a tracing collector. Sharing and cycles
  cost nothing to write, and a reference never dangles. Every program pays
  for the collector and object headers, and aliasing is unchecked.
- **Pony** (Pony tutorial, "Reference Capabilities",
  https://tutorial.ponylang.io/reference-capabilities/; Clebsch et al.,
  "Orca: GC and Type System Co-Design for Actor Languages", OOPSLA 2017).
  Reference capabilities (`iso`, `val`, `ref`, `box`, `trn`, `tag`) decide
  who may read or write an object, so objects are shared without a store
  and without data races, and each actor collects its own heap with no
  stop-the-world pause. The cost is six capabilities to learn and a
  collector in every actor.
- **Project Verona** (Arvidsson et al., "Reference Capabilities for Flexible
  Memory Management", OOPSLA 2023). Objects live in regions; pointers inside
  a region are free, cycles included, and each region picks its own memory
  manager (arena, counting or tracing). A region moves between threads as a
  whole through one owning reference. The cost is that a region is a
  grouping the programmer creates and names, which is a store by another
  name, and its inner pointers still need its manager.

## Claim 1: handles read as short as links

The claim: `h.m` on a handle means that member of h's entry in the one store
of that type in reach (a parameter, a local, a captured name, or a field one
level inside one of those), so `who.parent?.name` replaces
`town.people[who].parent` plus a match.

Attack: what is "the one store" when two stores of one type are in reach,
when the code is generic, when a lambda captures the store, when a handle
member clashes with a member of T, and what about the other handle kinds the
language already ratified. The draft covered ambiguity (a compile error),
generics (resolved at the definition), clashes and lambdas. It did not cover
`[T#IX]` index-typed lists (D-ARRAY-INDEX1=A) or typed asset handles
(D-GAME-ASSET1=A), both unbuilt, so "a design is the whole mechanism" failed:
two handle kinds would have kept long-form lookups. Its fix for a second
store of one type, `Ghost: distinct Person`, cannot build: the probe shows
`Ghost` type-checks as a pool element, but `Ghost(p)`, `Ghost{p}` and
`Ghost.from(p)` all fail (`Jet.DistinctTypeMismatch`, `UnknownMethod`), and
`Docs/Spec/spec.md` shows `distinct` only over `Int` (lines 1157-1158).

Repair: rule 11 puts `[T#IX]` lists and asset handles under the same rule (a
`[T#IX]` list has one slot per index value, so its follows are always
proven). The second-store fix is a wrapper element type,
`Ghost: struct { person: Person }`, which builds today; slotmap's
per-map key type is named as the peer, with a Jet spelling left to its own
ballot. The search depth limit (one field inside a parameter) is now stated
as a cost.

Verdict: **holds only within stated limits.** The short form applies where
one store of the type is in reach; a second store of one type turns bare
follows into compile errors with a machine fix, and the wrapper avoids them.

## Claim 2: sharing one object needs no store

The claim: one object with many holders is `hero: Shared{Player{…}}` then
`alias: hero`, built today, so downside 1 is removed, not relabelled.

Probe: `hero: Shared{Player{…}}; alias: hero; alias.hp -= 1` prints
`hero=9 same=true`. A tree whose parent field is `Shared.Weak<Node>?`, set
from `downgrade()`, runs. So the single object, the tree built in place with
parent pointers, and observers held through `Weak` need no store.

Attack 1, the common graph cases. A node pushed into two parents of type
`Node{kids: [Shared<Node>]}` (a DAG, no loop) is refused with
`Jet.SharedReferenceCycle` (E0221: "This write can close a strong Shared
cycle through Node"). So is moving a node from one parent to another, the
basic GUI reparent. The rule is type-level: any store of an existing handle
into a self-reaching type is refused (`Docs/Spec/spec.md:2513-2531`). The
draft's answer for graphs was "use a store", which is downside 1 again. The
ratified answers exist but are unbuilt: D-SHARED-CYCLE2=A (prove safe writes
through helpers and aliases) and D-GC-OPTIN1=A (`#Policy(gc)` on a module
opts its types into a collector, and E0221 skips them). With the opt-in on
the probe, the write is still E0221.

Attack 2, cost against the performance gate. Every field read or write of a
cell takes a lock (`Docs/Spec/spec.md:2513-2520`). At `--release`, 20 million
`cell.hp += 1` writes took about 1.1 s; the same writes through
`pool[id].hp += 1` took about 20 ms, and through a plain struct 5-10 ms:
about 55 ns against 1 ns per write. Swift, Java, C# and Go pay no lock for a
one-thread object field. The draft called the one-thread form an optional
`#Local` marker; that leaves the default 50 times slower than every peer for
games and GUI trees.

Repair: the ballot now lists the cases (one object, trees, observers: built;
shared children and moves: D-SHARED-CYCLE2; real loops: D-GC-OPTIN1 opt-in,
with Weak, a handle or the opt-in line as E0221's fixes), makes A depend on
both being built, and moves D-MEMREF-TASK1=A's law from links to cells: a
type whose cells never reach a task uses a plain count and no lock, `#Local`
and `#Shared` pin the form, and `jet inspect` lists each switch, as
D-DATARACE1=C does for reactive boxes. A paired two-program cell is owed.
Verona-style regions and an everywhere collector (Java, Go, Pony) are now
named as rejected designs with reasons.

Verdict: **holds only within stated limits.** No case needs a store first,
and the single-object case is built and measured. The graph cases hold only
once D-SHARED-CYCLE2 and D-GC-OPTIN1 are built, and the cost claim holds only
once the one-thread form ships with its benchmark pair. Without those three,
downside 1 is relabelled for graphs and fails the performance gate.

## Claim 3: a stale handle is a compile-time question

The claim: plain `.` follows only a proven handle; every other handle uses
`?.`, `has`, or an explicit `store[h]`, so the only run-time stop left is one
the programmer writes.

Attack, soundness. Five holes in the draft's proof rules:

1. "Proven inside `loop h in store.ids()`" is unsound. `ids()` builds a new
   list before the loop (`Compiler/JetIR/Source/BuildPools.jet:164-195`).
   Probe: a loop that removes a later handle, then reads `pool[h]` when the
   loop reaches it, stops with "this ID no longer refers to a live value".
   The proof would have dropped that check.
2. The proof ended only at `remove` or a call that may remove. An assignment
   or move of the store, or of any value holding it (`town = load()`), and a
   call to a local lambda that captured the store writable
   (`Docs/Spec/spec.md:1863-1868`: a non-escaping lambda borrows what it
   writes) also invalidate.
3. A store inside a `Shared` cell is reached through any clone, invisible to
   the function, so a may-remove fact cannot see the remover; the draft
   limited this to tasks.
4. The parameter contract did not say the caller's proof must be in the
   store the caller passes; a handle proven in store A satisfied a call
   passing store B.
5. Handles returned from a call (`e: spawn(world)`) had no rule, so the most
   common game pattern started unproven.

Attack, precision. Walking handles kept in fields (tree children, graph
edges) always needs `?.` or `store[h]`, and there is no short "follow or
stop" form, so a programmer who wants a stop on a broken invariant writes the
long form. Bevy avoids mid-system staleness by deferring despawns; Jet's game
stages already merge commands at stage end (D-SYSSCHED1), so systems that
remove through commands keep their proofs [INFERENCE].

Attack, cost to compile. The facts are one flow pass per function over
handle locals and one published bit per store parameter, the same shape as
view facts and their invalidation (`Docs/Spec/spec.md:2438-2448`) and field
footprints (2478-2484). Not measured [INFERENCE].

Attack, tasks. A `Shared<Pool<T>>` may change between statements, so proofs
there last one statement or one `#Transact` block. That is sound and leaves
shared-store code mostly on `?.`, which the ballot names.

Repair: the `ids()` proof needs a body that removes nothing from that store
except h and calls nothing that may; the proof ends at any assignment, move
or replacement of the store or a value holding it, at writable calls that
may remove or replace, and at calls of lambdas that captured the store
writable; stores inside cells, contexts and statics have one-statement
proofs; a caller must prove the handle in the store it passes; "requires
live" and "returns proven" are inferred and published like may-remove; at a
join a handle is proven only if every path proved it; a proven follow drops
only the generation compare and keeps the bounds compare, so a defect in a
proof can never read outside the store (I1).

Verdict: **holds only within stated limits** after the repairs. The only
run-time stop left is `store[h]`, written on purpose. The named costs are
`?.` on field-held handles, one-statement proofs on shared stores, and
unmeasured compile cost.

## Claim 4: an 8-byte handle for every T is safe

The claim: `ID<T>` becomes a 32-bit slot and a 32-bit generation; stores
reuse slots; a slot whose generation would wrap is retired.

Attack: generation wrap (ABA within a store), wrong-store handles, the size
of `ID<T>?`, and the store limit. Today's `ID<T>` is two `I64`s with no store
stamp, `add` never reuses a slot, and `remove` bumps the generation
(`Compiler/JetIR/Source/BuildPools.jet:31-162`), so wrong-store detection is
no worse. Slotmap's documented weakness is a version wrap after 2^31 reuses
of one slot; retiring the slot removes that case at the cost of one slot per
about four billion reuses. A wrong-store handle reads another live entry of
the right type or is caught by the generation compare: a logic error, never
a memory error, as in slotmap and Bevy. The draft did not say whether
`ID<T>?` is 8 or 16 bytes; peers get 8 through a niche.

Repair: the all-ones generation is never live, so `ID<T>?` uses it for
`None` and stays 8 bytes; a store holds at most 4,294,967,295 slots, retired
ones included, and `add` past that stops, as `Rows.add` does
(`Core/Collections/Collections.jet:61-65`).

Verdict: **holds only within stated limits.** Memory-safe in every case;
wrong-store use is a logic error, as today and as in every peer.

## Claim 5: `?.` assignment, chain first

The claim: `a?.b = v`, `a?.b op= v` and writing calls through `?.` test the
chain left to right and evaluate the right side only when every step is
present, as Swift does.

Probe: plain assignment `xs[idx()] = val()` prints `value` then `place`, so
Jet evaluates the right side first. `x?.hp -= 1` is
`Jet.CompoundAssignNotPlace` and `x?.hp = 1` is `Jet.InvalidStatement`
today. Inside `if &x == .Val(p) { p.hp = wipe(x) }` the read of `x` is
`Jet.ReadDuringWriteWindow`.

Attack: the draft's order is the reverse of plain assignment, unstated as
such. Worse, it tests first and then runs the right side, so
`who.parent?.hp = kill(world, who.parent)` can test a slot, remove it in the
right side, and write a removed slot. That is a stale write the proofs never
see.

Repair: the spec states both orders, and the right side of a `?.` write may
read anything but may not write a place the chain passes through, remove
from a store the chain follows, or call something that may; the error's fix
binds the value on the line before. This is the written-match guard,
narrowed to writes.

Verdict: **holds** after the repair, with the order difference named.

## Claim 6: each superseded rule has a stated replacement

Attack: the draft's table omitted D-SHARED-CYCLE2=A and D-GC-OPTIN1=A (which
already narrowed D-MEMREF-LIFE1 and are now load-bearing for claim 2),
D-DATARACE1=C, D-SIGNAL1, D-ARRAY-INDEX1 and D-GAME-ASSET1; retired
D-MEMREF-TASK1 although its law is what makes cells fast; left D-REACT-REF1's
"served by tracked reads" with no mechanism; gave D-LINK-SIBLING1's use case
no replacement; and closed card #4500 but not #4756 (stored sibling links),
which the card body names. Card #4500's open criteria also include c9-c13,
two of which (c10, c11) record four ways safe code keeps a dangling link
today; the draft named only one hole.

Repair: the table now covers each: D-MEMREF-TASK1 amended (switch and pins
move to cells); D-DATARACE1 unchanged; D-MEMREF-LIFE1 retires for links while
D-SHARED-CYCLE2 and D-GC-OPTIN1 stand; D-REACT-REF1 amended (Signal stays per
D-SIGNAL1; subscriptions keyed by (store, slot, field) and (cell, field);
notify code only on types some reactive scope reads; `remove` notifies slot
readers); D-LINK-SIBLING1's kept slices become ranges; D-RAWPTR2 keeps `*T`;
both cards close as superseded; new diagnostics are listed for I4.

Verdict: **holds** after the repair. The reactive mechanism is design and
its notify cost unmeasured [INFERENCE].

## Claim 7: the compiler's own links become view fields

Attack: probe. A struct field typed `View<Tables>` cannot hold one table:
storing a `Tables` there is `BindingTypeMismatch`, and `.count` through it is
`UnknownField`. `View<T>` is a window type, not a single-value view, so the
draft's cutover cannot build.

Probe of the fallback: a plain value field `program: Tables` filled from a
read parameter works; `jet audit copies` reports one implicit read-view copy
of dynamic size; 2,000 inits sharing a one-million-element list took
13-25 ms at `--release`, so nothing is deep copied (the unmarked-use share
law, `Docs/Spec/spec.md:2318-2330`). A pattern search over
`Compiler/` for assignments and writing calls through `check.program` and
`check.environment` finds none, and 1,355 lines in 98 files read them.

Repair: `program: SemaProgramTables` and `environment: SemaScopeEnvironment`
value fields; reads drop `.*` and the five init sites drop `@`.

Verdict: **failed as drafted; holds after the repair**, with behavioral
equivalence left to the compiler's own tests [INFERENCE].

## Claim 8: the options are fair and none is missing

Attack: B (name the store once per chain) and D (search the context) are
stated at their best and rejected for real costs. C (keep links) understated
its open work: two safety criteria with four dangling-link cases, plus
c9, c12 and c13; the repaired text states them and grants that A's `?.`
writes, proofs and one-thread cells could be adopted under C. Its
recommendation reason no longer claims C uniquely needs counts and cycle
collection, since A's cells have both. Missing designs: branded per-store
handle types (slotmap `new_key_type!`) solve only the second-store case and
are named as a later ballot; Verona regions and Pony's per-actor collector
are named as rejected designs for downside 1, with reasons.

Verdict: **holds.**

## Claim 9: no cost against the performance gate

Attack: the gate wants every peer beaten on wall time and peak memory. A
proven follow is an indexed load plus a bounds compare; slotmap and Bevy pay
a generation compare too. A one-thread cell write is a load and a store; the
built cell pays about 55 ns. Handles at 8 bytes halve today's ID. None of
this is measured as a pair yet, and `ids()` allocates a list per loop.

Verdict: **open.** Card #7031 criterion 4 owes the paired benchmarks (proven
follow against hand-written index code, one-thread cell against a plain
field, locked cell across tasks).

## Summary

| Claim | Verdict |
|---|---|
| 1. Handles read like links | holds only within stated limits |
| 2. Sharing needs no store | holds only within stated limits (needs D-SHARED-CYCLE2, D-GC-OPTIN1 and the one-thread cell built) |
| 3. Stale handles are a compile-time question | holds only within stated limits, after five soundness repairs |
| 4. 8-byte handle is safe | holds only within stated limits |
| 5. `?.` assignment | holds after the order and right-side repair |
| 6. Superseded rules replaced | holds after the table repair |
| 7. Compiler cutover | failed as drafted; holds as value fields |
| 8. Option fairness | holds |
| 9. Performance gate | open until the paired benchmarks exist |

The design can meet the owner direction. Downside 1 is removed for single
objects today, for trees and observers today through `Weak`, and for DAGs,
moves and real loops once two ratified decisions are built; without them it
is only relabelled for graphs. Downside 2 is removed: the only run-time stop
left is the explicit `store[h]`.

Gaps that remain, each named in the ballot: D-SHARED-CYCLE2 and D-GC-OPTIN1
are unbuilt; the one-thread cell, the proofs, `has`, `?.` writes, slot reuse
and the 8-byte layout are unbuilt; the paired benchmarks and the compile cost
of the proofs are unmeasured; walking field-held handles has no short
"follow or stop" form; proofs on shared stores last one statement; a wrong
store or wrong table of one type is a logic error; the reactive notify cost
is unmeasured; and this audit must land in `Docs/Audits/` for criterion 1.
