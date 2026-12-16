# Memory

Ownership, views, shared state, allocation and the unsafe tier.

Run a lesson from the repository root, for example `jet run Examples/Memory/<Lesson>.jet`. Each lesson's expected output sits beside it as `<Lesson>.out`.

## Lessons

- [CallMarks](CallMarks.jet) — Every call writes `^` before each named argument it changes (`append_step(^ledger, …)`, `^<>`), method receivers stay plain (`ledger.append(…)`), and whole-name takes accept a plain last use or checked `^^name`.
- [ComputedField](ComputedField.jet) — A marked computed field keeps its answer until a stored sibling in its dependency graph changes.
- [CopyVerb](CopyVerb.jet) — `x.copy()` — the one copy sigil.
- [DeferConsume](DeferConsume.jet) — `#Defer { close(resource) }` consumes its resource when the scope exits.
- [DeferNoAlloc](DeferNoAlloc.jet) — Block and run-once `scope: .Fn` `#Defer` cleanups live in the frame, so a `-[!Mem.Alloc]>` function may use them.
- [DeferOutcomes](DeferOutcomes.jet) — `#Defer(.Ok/.Err, scope: .Fn)` outcome filters and target scopes, including a bare loop label.
- [DoublyLinkedList](DoublyLinkedList.jet) — Doubly linked list with generational `Slots<Node>` and checked `ID<Node>?` prev/next links.
- [EffectDenials](EffectDenials.jet) — Memory floors are effect denials.
- [EntityTree](EntityTree.jet)
- [EntityWorld](EntityWorld.jet) — Slots: `Slots<T>`/`ID<T>` — a generational value store.
- [ExpiringSecret](ExpiringSecret.jet)
- [HandleNavigation](HandleNavigation.jet) — A relationship held as an `ID<T>` handle is followed through its store at every hop (`people[who].parent`); `get` with `?.` and `??` skips a removed entry on reads and writes, and `people[id]` stops on one.
- [HandleNavigationReactive](HandleNavigationReactive.jet) — Fine-grained reactive subscriptions over `Shared<T>` fields and `Slots<T>` handle navigation, `#Transact` batching/rollback, and untracked `peek`/`untracked` reads.
- [InspectMemoryReport](InspectMemoryReport.jet) — `jet inspect memory` prints the worst-case stack and heap of each entry point.
- [IntrusiveList](IntrusiveList.jet) — Intrusive ready-queue links embedded directly in `Job` records inside `Slots<Job>`.
- [LocalCache](LocalCache.jet)
- [Memoize](Memoize.jet) — Pure function-result memoization has one bounded default and one explicit unbounded spelling.
- [MethodFootprint](MethodFootprint.jet) — Sema infers the record fields each method reads or changes through `self`; an expert may state them on the receiver with `^self.field` or the member spread…
- [Observers](Observers.jet) — Observer list backed by `Shared.Weak<Listener>` with automatic dead-subscriber pruning.
- [Ownership](Ownership.jet) — Ownership: unmarked is read by default, `^` to write/change, `^` to move, `x.copy()` to copy.
- [ParameterModes](ParameterModes.jet)
- [Pin](Pin.jet) — `Pin<T>` is the address-stability contract.
- [ReadParamConst](ReadParamConst.jet) — An unmarked parameter is Jet's const: deep, call-long, no-copy read access, even when the caller's binding is mutable.
- [ReceiverMarks](ReceiverMarks.jet) — Mark the value, not the call.
- [ResourceClose](ResourceClose.jet) — Explicit deferred close transfers ownership beside acquisition and runs once in reverse order when the scope exits.
- [CloseInList](CloseInList.jet) — User `Close` cleanup runs on concrete and trait-object list elements identically across O0, O1, O2, release, and web, with and without `--checked-alloc`.
- [ScopeCloseSafetyNet](ScopeCloseSafetyNet.jet) — Automatic scope-end cleanup is the safety net.
- [ScopeCloseSafetyNetPanic](ScopeCloseSafetyNetPanic.jet) — A panic still runs the automatic scope-end close for every live `Close` local of the stopping function before the process stops, in reverse declaration order.
- [SharedLinks](SharedLinks.jet) — Shared links: one `Shared<T>` object reached from many places, with direct field reads and writes, identity through `.same()`, a `Shared<Node>?` chain and a `Shared.Weak<T>` link back written through with `?.`.
- [StreamStore](StreamStore.jet) — `mem.stream_store(dst, value)` is `dst = value` written without filling the cache.
- [StringStorage](StringStorage.jet) — Where a String's bytes live: in the String itself up to 23 bytes, in the program image for a literal, else a range of a buffer that String alone owns; a local slice view reads its source's bytes, a slice that leaves owns a copy, and appends and prepends grow into the owner's room.
- [TakeLastUse](TakeLastUse.jet) — Call-site moves: an unmarked argument to a take (`^^T`) parameter moves when the call is the name's last use, exactly as `name.move()` would.
- [UncheckedBoundsScope](UncheckedBoundsScope.jet) — `#Unchecked(bounds)` inside `#Unsafe` drops the list bounds checks of its own block on O1 and O2; O0 keeps them, and an index after the block stops on every tier.
- [ZeroCopyParser](ZeroCopyParser.jet) — A zero-copy parser and a borrowing deserializer hand back `View<U8>` tokens and fields into the caller's buffers, with no copy, raw pointer or lifetime syntax.

## Relationship Matrix

Every graph and shared-object relationship shape expressed in Jet's ratified `Slots<T>` / `ID<T>` and `Shared<T>` / `Shared.Weak<T>` model:

| Relationship shape | Ratified Jet mechanism | Runnable golden example(s) |
| --- | --- | --- |
| Parent pointers | `Slots<T>` + `parent: ID<T>?` or `Shared.Weak<T>` back-edge | [EntityTree.jet](EntityTree.jet), [SharedLinks.jet](SharedLinks.jet), [WeakFieldWrite.jet](Shared/WeakFieldWrite.jet) |
| Cycles | Mutual `ID<T>?` handles in `Slots<T>` or `Shared.Weak<T>` back-edges | [EntityWorld.jet](EntityWorld.jet), [SharedWeakCycle.jet](Shared/SharedWeakCycle.jet), [WeakBackEdge.jet](Expert/WeakBackEdge.jet) |
| Doubly linked lists | `Slots<Node>` with checked `prev: ID<Node>?` / `next: ID<Node>?` links | [DoublyLinkedList.jet](DoublyLinkedList.jet) |
| Observers | `[Shared.Weak<Listener>]` with `.upgrade()` and dead-entry pruning | [Observers.jet](Observers.jet) |
| Shared objects | `Shared<T>` with direct field reads/writes, `?.`, and `.same()` identity | [SharedLinks.jet](SharedLinks.jet), [SharedConfig.jet](Shared/SharedConfig.jet), [SharedFieldWrite.jet](Shared/SharedFieldWrite.jet) |
| Intrusive lists | Embedded `prev`/`next: ID<T>?` link fields inside records owned by `Slots<T>` | [IntrusiveList.jet](IntrusiveList.jet) |
| Cross-task sharing | `Shared<T>` and `Shared.Weak<T>` shared across spawned `task`s | [SharedTaskCrossing.jet](Shared/SharedTaskCrossing.jet) |

## Allocation

- [Arena](Allocation/Arena.jet) — Explicit arena allocators under `core.mem`.
- [ArenaRegions](Allocation/ArenaRegions.jet) — Real bump-allocated arenas with scope-bound regions.
- [CacheLinePadding](Allocation/CacheLinePadding.jet) — `#build.cpu.cache_line` is the cache-line size of the selected CPU in bytes.
- [ContextAllocator](Allocation/ContextAllocator.jet) — A user allocator serving a block: inside `#Context(allocator: a)`, the values the code makes come from `a`.
- [FixedBacking](Allocation/FixedBacking.jet) — `mem.Fixed.over(bytes)` allocates typed values inside a caller-owned buffer.
- [PoolForeignID](Allocation/PoolForeignID.jet) — Slots: indexing with an ID another store made (a copy's included) stops the program and says so, apart from a removed slot.
- [PoolStaleID](Allocation/PoolStaleID.jet) — Slots: a stale `Id<T>` — its slot was removed — panics at runtime, mirroring the array-out-of-bounds panic precedent (jet_index_vec/jet_pool_get): a…
- [ProgramAllocator](Allocation/ProgramAllocator/) — package.jet wraps the hidden system heap once for the whole hosted program.
- [TryAllocation](Allocation/TryAllocation.jet) — Fallible allocation is a value.
- [Uninit](Allocation/Uninit.jet) — `^name: Type{ uninit }` opts out of automatic zero-fill for a binding, skipping the default initialization for raw performance.
- [UserAllocator](Allocation/UserAllocator.jet) — A user-written allocator: `mem.Allocator` over a `mem.Region`.

## Expert

Specialized state holders kept outside everyday first fixes (prefer a plain value, `Shared<T>`, or `Pool` / `Slots<T>` with generational IDs first — see [state-holders.md](../../Docs/Spec/Guides/state-holders.md)):

- [AtomicCounter](Expert/AtomicCounter.jet) — Lock-free single-word synchronization with `Atomic<T>`.
- [CellCache](Expert/CellCache.jet) — Single-thread interior mutability with `Cell<T>`.
- [SharedGuards](Expert/SharedGuards.jet) — Explicit `guard_read()` / `guard_edit()` projections on `Shared<T>`.
- [WeakBackEdge](Expert/WeakBackEdge.jet) — Non-owning `Shared.Weak<T>` back-edges.

## Shared

- [SharedConfig](Shared/SharedConfig.jet)
- [SharedFieldChain](Shared/SharedFieldChain.jet)
- [SharedFieldClose](Shared/SharedFieldClose.jet)
- [SharedFieldWrite](Shared/SharedFieldWrite.jet)
- [SharedGuardProjection](Shared/SharedGuardProjection.jet) — Map and split an edit guard into direct fields.
- [SharedGuardQueue](Shared/SharedGuardQueue.jet)
- [SharedOptionalHandles](Shared/SharedOptionalHandles.jet) — `?.` reads through a `Shared<T>?` or `Shared.Weak<T>?`, and edits through a link with a method.
- [SharedSame](Shared/SharedSame.jet)
- [SharedTaskCrossing](Shared/SharedTaskCrossing.jet)
- [SharedTransact](Shared/SharedTransact.jet)
- [SharedWeakCycle](Shared/SharedWeakCycle.jet)
- [RetainedCopy](RetainedCopy.jet) — Plain data is kept without a written copy; every other retained copy is written `.copy()`; a read call borrows and a last use moves.

## Unsafe

- [UnsafeHardened](Unsafe/UnsafeHardened.jet) — A hardened build watches raw heap storage: a raw read of bytes no write reached is a located R0806 runtime fault, in a release build too.
- [UnsafeSentries](Unsafe/UnsafeSentries.jet) — Default dev-tier sentries quarantine and poison an arena allocation before a raw pointer can read it again.
- [UnsafeSentriesProvenance](Unsafe/UnsafeSentriesProvenance.jet) — A raw write from an address with no allocation provenance is a located R0801 runtime fault; `harden: true` keeps the sentry in a release build too.

## Views

- [PlaceWindows](Views/PlaceWindows.jet) — A particle/grid update using bare reads, `^` edits, and `.copy()` copies.
- [ProjectedWriteWindows](Views/ProjectedWriteWindows.jet) — `^place` is the exclusive write window for any place, a name followed by field or index projections.
- [ReturnedViews](Views/ReturnedViews.jet) — Named View boundaries carry inferred owner provenance; `.copy()` materializes a view at an output boundary that requires Display.
- [StringView](Views/StringView.jet) — Views: `.trim()`/`.after(sep)`/`.before(sep)` bound to a local return a zero-copy view — a genuine borrow into the receiver's own buffer, not a fresh…
- [ViewFromParam](Views/ViewFromParam.jet)
- [ViewMoveCopy](Views/ViewMoveCopy.jet) — The compiler chooses when a name is unmarked, and a mark gives exact control.
- [ViewReturnLifetimes](Views/ViewReturnLifetimes.jet) — A returned view borrows the owners sema proved for it, and every tier keeps that relation.
- [ViewSubranges](Views/ViewSubranges.jet) — A subrange of a declared view reborrows that view's owner.
