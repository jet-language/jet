# Choosing a State Holder

Jet's everyday model has three state holders. Reach for these first — every compiler diagnostic's first fix stays inside this set.

## The Three Everyday State Holders

1. **Plain value (`^place`)** — default for state owned by one scope or struct.
   - Pass unmarked for deep, call-long read access without copying.
   - Pass or bind with `^` for exclusive in-place edits, and move with `^^` or `.move()` when transferring ownership.
   - See `Examples/Memory/Ownership.jet` and `Examples/Memory/Views/PlaceWindows.jet`.

2. **`Shared<T>`** — state shared across tasks.
   - Construct with `Shared{value}`. Read and write fields directly (`state.hits += 1`), and group multi-step updates in `#Transact { ... }` so tasks observe atomic transitions.
   - Use `freeze` when tasks only need an immutable snapshot.
   - See `Examples/Memory/Shared/SharedConfig.jet` and `Examples/Memory/Shared/SharedTransact.jet`.

3. **`Pool` / `Slots<T>` with generational `ID<T>`** — graphs, cyclic structures, and entity tables.
   - Store nodes in one owner (`Slots<Node>` or a `Pool` allocator) and link them with generational `ID<Node>` values.
   - Removed slots advance their generation, so stale IDs never silently alias a reused slot and reference cycles cannot leak.
   - A copy of a store is a store of its own: an ID either side makes after the copy is missing on the other side, never another entry.
   - `world.get(id)?.hp -= 1` writes only when `id` is live in `world`; `world[id]` stops on a missing ID.
   - See `Examples/Memory/EntityWorld.jet`, `Examples/Memory/EntityTree.jet`, `Examples/Collections/PoolCopies.jet`, `Examples/Collections/OptionalGet.jet`, and `Examples/Memory/Allocation/PoolStaleID.jet`.

## Expert State Holders

Specialized holders live in `Examples/Memory/Expert/` and are intentionally kept out of everyday first fixes:

- **`Cell<T>`** (`Examples/Memory/Expert/CellCache.jet`) — single-thread interior mutability for lazy caches behind a read API.
- **`Atomic<T>`** (`Examples/Memory/Expert/AtomicCounter.jet`) — lock-free single-word counters and flags when contention profiling proves `Shared<T>` is a bottleneck.
- **Explicit `Shared` guards** (`Examples/Memory/Expert/SharedGuards.jet`) — `guard_read()` / `guard_edit()` with `.map(...)` and `.split(...)` when a helper must hold a projected view across a call.
- **`Shared.Weak<T>`** (`Examples/Memory/Expert/WeakBackEdge.jet`) — non-owning back-edges when a `Shared` graph cannot be represented with a `Pool` and generational IDs.
