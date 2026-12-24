# Collections

Lists, maps, sets, queues and the iterator adapters over them.

Run a lesson from the repository root, for example `jet run Examples/Collections/<Lesson>.jet`. Each lesson's expected output sits beside it as `<Lesson>.out`.

## Lessons

- [ArrowOwnership](ArrowOwnership.jet)
- [DynamicArrayView](DynamicArrayView.jet) — A bare range place is a checked read window, `^place` is an exclusive write window, and `place.copy()` makes independent owned storage.
- [BorrowedCollect](BorrowedCollect.jet) — `to_views()` collects a borrowed cursor's unread items as a list of one-item read views into the source; `to_list()` still copies.
- [BorrowedIteration](BorrowedIteration.jet) — Owned, shared and exclusive iteration, and borrowed `chunks`, `rchunks`, `chunks_exact`, `windows` and `chunks_mut` views that allocate nothing per piece.
- [DoubleBuffer](DoubleBuffer.jet) — `DoubleBuffer<E>` steps a list: a rule reads the state before the step and gives each element of the next one.
- [DestructiveIter](DestructiveIter.jet) — `drain`, `extract_if`, and `splice` remove or replace list items in place through a scoped exclusive borrow.
- [FixedArrays](FixedArrays.jet)
- [FnDispatchMap](FnDispatchMap.jet)
- [GroupBy](GroupBy.jet) — `xs.group_by(key)` puts every item in the group of its key: a Map from key to the items with that key, in their source order.
- [IndexedMutation](IndexedMutation.jet)
- [IndexHook](IndexHook.jet)
- [IndexOfByValue](IndexOfByValue.jet) — `index_of(item)` on a list or a view returns the position of the first item equal to `item`, or None.
- [IterDemand](IterDemand.jet) — Every lazy consumer pulls only up to its semantic stop.
- [IterRemaining](IterRemaining.jet) — `remaining()` is the unread middle of a borrowed cursor, one view into the source that outlives the cursor.
- [KeyedPriorityQueue](KeyedPriorityQueue.jet) — `PriorityQueue.by(key)` pops the item with the smallest key first and `by_desc(key)` the one with the largest; items with equal keys pop in the order they went in.
- [KeyedRank](KeyedRank.jet) — `Rank.by(key)` keeps the item with the smallest key first and `by_desc(key)` the one with the largest; items with equal keys stay in the order they went in, and set operations keep the receiver's order.
- [ListBounds](ListBounds.jet)
- [ListFill](ListFill.jet) — `xs.fill(range, value)` sets a span of a list to one value, and `xs.fill_repeat(range, pattern)` tiles a pattern across it.
- [ListFillBounds](ListFillBounds.jet) — `fill` does not clamp: a range that runs past the list stops with the same bounds fault as `xs[range]`.
- [ListPredicateOps](ListPredicateOps.jet) — List predicate traversal and first-match replacement.
- [ListRangeSlice](ListRangeSlice.jet) — List range slices copy the selected items.
- [ListRemoveSelector](ListRemoveSelector.jet) — A literal `.Slot` or `.Val` selector picks the removal form at compile time.
- [Lists](Lists.jet)
- [MapCompositeKey](MapCompositeKey.jet) — Tuples and structs with key-eligible fields are value-semantic ordered map keys.
- [MapMerge](MapMerge.jet) — Map.merge - right wins by default; optional conflict callback.
- [MapOwnedItems](MapOwnedItems.jet) — A mapper over an iterator's owned items may take each one.
- [MapSetMethods](MapSetMethods.jet) — Every Map and Set method once, the in-place `update` forms among them (`m.update(other)`, `s.update(t)`, `s.difference_update(t)` and so on).
- [MapSlot](MapSlot.jet) — `counts[w] += 1` counts with one lookup: a write into a missing map entry starts it empty (0 here, `[]` for a list); only a read of a missing entry stops.
- [MapsNested](MapsNested.jet)
- [MemberSpread](MemberSpread.jet) — Member spread expands a shared prefix into field reads.
- [NamedTupleOrder](NamedTupleOrder.jet) — Named tuples order member by member in written order.
- [OperationContract](OperationContract.jet) — Each collection operation follows its checked row in the operation contract (Docs/Spec/Reference/core-library.md).
- [OptionalGet](OptionalGet.jet) — `c.get(key)` is the one optional lookup on lists, maps, views and `Slots`; `c.get(key)?.field = value` writes only where the lookup finds the element.
- [Peekable](Peekable.jet) — `it.peekable()` looks at the next item without consuming it.
- [PoolCopies](PoolCopies.jet) — A copy of a `Slots<T>` store is a store of its own: IDs made before the copy work in both, IDs made after it only where they were made.
- [PoolHandles](PoolHandles.jet) — A `Slots<T>` store's `ID<T>`s go stale on removal and never reach another store's values; `has` asks first.
- [PopTable](PopTable.jet) — Pop removes and returns from each collection.
- [Queue](Queue.jet) — Queue<T> — ring-buffer double-ended queue.
- [ReadExact](ReadExact.jet) — `it.read_exact(width)` reads one fixed-width group from a held iterator and keeps a short final group.
- [ReceiverMethodSurface](ReceiverMethodSurface.jet) — Map, Set, List, View and Iter receiver methods from the canonical collection table.
- [Rows](Rows.jet) — `Rows<T>` is an add-only table of rows reached through the 4-byte `Row<T>` handles `add` returns.
- [Set](Set.jet) — Set<T> — hash-backed unordered set.
- [Sketch](Sketch.jet) — core.data.sketch — approximate data structures.
- [SortByKey](SortByKey.jet) — sort_by and sort_by_desc reorder the marked list in place by a key closure.
- [TicketStore](TicketStore.jet) — A coat check uses `Lineage<T>` to tell tickets apart after a store is copied, even when two parcels have the same position.
- [TopkViews](TopkViews.jet) — `smallest_views(n)` and `largest_views(n)` rank a list in place, as one-item read views of the ranked items.
- [WordCount](WordCount.jet)

## Iterators

- [Cartesian](Iterators/Cartesian.jet) — Cartesian products run rightmost fastest; the one-shot left side of `iter.cartesian` may be unbounded under `take`, and every replayed dimension is a list.
- [ChunkBy](Iterators/ChunkBy.jet) — `iter.chunk_by` hands out runs of adjacent equal keys one item at a time (A, A, B, A gives three runs); `key` runs once per item, a run must be finished before the next is asked for, and `collect` keeps a run.
- [Combinatorics](Iterators/Combinatorics.jet) — Combinations, permutations, powersets and products are lazy generators in lexicographic position order: width 0 gives one empty row, a width the items can't fill gives none.
- [DataJoin](Iterators/DataJoin.jet) — Joins live in `core.data`: duplicate keys give m × n pairs in left-then-right order, `left_join` keeps unmatched left rows, a one-shot source is collected first, and DataLimits bounds the pairs.
- [ExtremaComparator](Iterators/ExtremaComparator.jet) — `min_by` and `max_by` take a key or a binary `Ordering` comparator, as `sort_by` does; equal comparisons keep the last item, and a comparator runs n - 1 times, as `compare(item, best)`.
- [FilterMap](Iterators/FilterMap.jet) — filter_map and try_collect — failure-aware collection adapters.
- [FoldAssociation](Iterators/FoldAssociation.jet)
- [ForkReplay](Iterators/ForkReplay.jet) — Bounded fork and replay over a one-shot source, compared against cloned replayable sources.
- [FromKeepsSource](Iterators/FromKeepsSource.jet) — Building a collection from a List reads the List: `Set.from(xs)`, `xs.to_set()` and `PriorityQueue.from(xs)` copy the elements, and the source binding keeps…
- [Generators](Iterators/Generators.jet) — A generator returns `Stream<T>` and uses `emit(...)` (from Prelude `#Effect Emit: trait<T>`) to hand a value to the consumer, suspending until the next pull.
- [HeldCursor](Iterators/HeldCursor.jet) — A writable, held user-defined Iterator cursor yields successive items.
- [Interleave](Iterators/Interleave.jet) — `iter.interleave` alternates two one-shot sources by pull and states its end policy: `.Longest` drains the other source, `.Shortest` stops without pulling it again.
- [IterAdapters](Iterators/IterAdapters.jet) — Concrete collection map/filter are eager and return plain collections.
- [IterHook](Iterators/IterHook.jet)
- [IterResume](Iterators/IterResume.jet) — `next` pulls one item from the same source and leaves the exact remainder.
- [IterStreams](Iterators/IterStreams.jet) — Every Sequence method takes an Iter too, and runs as the items are pulled: nothing is collected first, and `find` stops pulling at its answer.
- [IterToolsAudit](Iterators/IterToolsAudit.jet) — Collection breadth and iterator adapter audit.
- [MergeSorted](Iterators/MergeSorted.jet) — Sorted merges hold one frontier item per source, the earlier source wins ties, and an unsorted source or a failing comparator ends the stream with a stated `IterError`.
- [ScanEmit](Iterators/ScanEmit.jet) — `iter.scan_emit` keeps its state private, hands out a different item type, runs once per demanded item, and stops at `None`.
- [SetOps](Iterators/SetOps.jet) — Keyed set operations over one-shot sources: first-pulled representatives, and traces of which side each operation consumes when.
- [UniqueVsDedup](Iterators/UniqueVsDedup.jet) — On A, B, A: `dedup` keeps all three, `iter.unique_by` keeps the first of each key, and `iter.duplicates_by` reports the later occurrences.
- [ZipFamily](Iterators/ZipFamily.jet)
