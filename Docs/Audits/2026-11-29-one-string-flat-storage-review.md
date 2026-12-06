# One String, flat storage with two-ended growth: pre-build design review

Date: 2026-11-29. Scope: the ratified one-String design (option A, "flat
storage with two-ended growth") as cards #7055 (criteria 4 and 5) and #7059
(criterion 2) state it. This review lands before any build commit. It extends
`2026-11-27-zero-magic-memory-trio-review.md` (sections 2 and 10, which stay
binding where this review does not replace them) and replaces that review's
retention rule (section 2.2 item 2 and section 10.5), which this review shows
does not bound retention.

Every "today" claim cites a file and symbol read for this review, at dev
`4c887847c17`. Peer claims cite primary sources fetched for this review.

## 0. What exists today

| Piece | Today | Source |
|---|---|---|
| Carrier the compiler emits | One word, a pointer to a heap header `[data, len, cap]`; the `.String` IR row is an owned scalar with `jet_rt_string_drop` / `jet_rt_string_clone` glue | `Compiler/JetIR/Source/BuildTypes.jet:221` |
| Heap text | One 104-byte block (the 128-byte class): `[count][data, len, cap][cache][64 inline bytes]`; a longer text owns a separate buffer | `Compiler/JetRuntime/Source/Text.jet` `RT_TEXT_BLOCK`, `RT_TEXT_INLINE`, `rt_text_builder_from` |
| Static literal | Rodata handle `[data, len, 0]`, its own clone, never freed | `Text.jet` `rt_static_text`, `jet_rt_string_clone` |
| Slice | 64 bytes or fewer: copied into a new block. Longer: a 128-byte slice block `[count][data, len, -3][cache][root]` that retains the root | `Text.jet` `rt_text_slice`, `RT_TEXT_SLICE` |
| Frame view | Sema-proven local `trim`/`after`/`before` binding, 40-byte frame cell, no count | `Text.jet` `rt_text_frame_view`; `Compiler/JetSema/Source/Sema/Ownership/StringViews.jet` |
| Layout A values (bridge only) | The runtime already reads and writes the 24-byte forms (inline `0xC0\|len`, owned `0x80\|owner`, view `0x90\|owner`, static `0x90\|0`) and has 79 `_into` twins, but no compiled program produces a value | `Text.jet:16-315` (`rt_text_settle`, `rt_text_slice_into`, `jet_rt_string_clone_into`); trio review section 10.6 |
| Append | In place only on a sole heap owner with room; otherwise a fresh owner. No prepend reuse | `Text.jet` `rt_text_room`, `rt_text_append_owner`, `jet_rt_string_reopen` |
| Scalar facts | One cache word per heap block (ASCII prefix, scalar count), valid only for a value covering the whole owner | `Text.jet` `rt_text_cache_home` |
| C argument | Always a fresh NUL-terminated copy; an embedded NUL stops the program | `Text.jet` `jet_rt_c_string_pack`; `Compiler/JetIR/Source/BuildForeign.jet:369` |
| `capacity()` | The owner's room for a whole-owner value, 23 for inline, otherwise the length (which hides what a slice retains) | `Compiler/JetRuntime/Source/TextRoutes.jet` `jet_string_capacity` |

Three facts set the work:

1. **Retention is unbounded today.** A 65-byte slice of a 1 GiB text
   retains the whole GiB for as long as the slice lives (`rt_text_slice`
   shares every slice above `RT_TEXT_INLINE` whatever the root's size).
2. **The trio review's fix does not bound it either.** "A cut of at most 23
   bytes is inline" (trio section 10.5) still lets a 24-byte cut of 1 GiB
   pin the GiB. That is a 44,000,000x ratio. The reviewed model behind the
   ratified text compacted only when the source had another holder
   (`refs > 1`), so a sole remaining small slice kept the large buffer.
   Card #7055 criterion 5 names exactly that hole.
3. **Layout A is half built.** Stage A, the runtime bridge, landed in
   `91b33f7946f`. The partial flip (stage B) was saved against
   `8defd260767` and no longer applies to dev: 17 of its 32 files conflict.

## 1. What a string is for

| Job | What it needs | Design answer here |
|---|---|---|
| Literals and names | No allocation, no count traffic | Static values (immortal), inline values of 23 bytes or fewer |
| Parsing fields | Cheap pieces; a kept small field must not keep a huge input | Shared ranges plus the retention rule R (section 4) |
| Building reports | Linear growth, including with snapshots kept | Frontier claims at both ends (section 3) |
| Comparison, search, hash, IO | Contiguous bytes | Flat storage: every form has one `(data, len)` |
| Unicode | Valid UTF-8, cut only on scalar boundaries, character counts | Section 5 |
| C interop | NUL-terminated pointer for the call | Section 7 |
| Predictable memory | A stated retention bound, and a way to see it | Section 4 plus the reporting ballot (section 9) |

## 2. Peers (strongest existing designs)

| Peer | Value size | Inline | Shared slices | Retention answer | Source |
|---|---|---|---|---|---|
| Rust `String` / `&str` / `Cow` | 24 (`ptr, cap, len`) | none | `&str` borrows with a lifetime (no count); an owned piece copies | Borrowing cannot outlive the source; owning copies the piece, so there is no retention | https://doc.rust-lang.org/std/string/struct.String.html ("A String is made up of three components: a pointer to some bytes, a length, and a capacity"); https://doc.rust-lang.org/std/borrow/enum.Cow.html |
| Swift `String` / `Substring` | 16 | 15 UTF-8 bytes on 64-bit (`_SmallString.capacity`) | `Substring` shares storage | None: Apple's docs warn that a substring "holds a reference to the entire storage … even when there is no other reference to the original string" | https://github.com/swiftlang/swift/blob/main/stdlib/public/core/SmallString.swift (lines 81-94); https://developer.apple.com/documentation/swift/substring; https://www.swift.org/blog/utf8-string/ |
| C++ libstdc++ `std::string` | 32 | 15 chars (`_S_local_capacity = 15 / sizeof(_CharT)`) | none (`string_view` borrows, no ownership) | Copies on every owned substring | https://github.com/gcc-mirror/gcc/blob/master/libstdc%2B%2B-v3/include/bits/basic_string.h (line 232); size table: https://devblogs.microsoft.com/oldnewthing/20240510-00/?p=109742 |
| folly `fbstring` | 24 | 23 chars ("the rightmost byte stores the size"; a full 23-byte string ends in `\0`) | Strings of 255 chars and more are reference-counted and copied lazily; 24-254 are copied eagerly | No slices, so no retention; COW only for whole strings | https://github.com/facebook/folly/blob/main/folly/FBString.h (lines 214-240, 603-604) |
| Go `string` | 16 (`ptr, len`) | none | Every substring shares the backing bytes | The collector keeps the whole backing array; `strings.Clone` exists "when retaining only a small substring of a much larger string" | https://go.dev/blog/strings; https://github.com/golang/go/blob/master/src/strings/clone.go |
| Java 7u6+ `String.substring` | object | none | Stopped sharing: substring copies | Copy always (JDK-6924259) | cited in the trio review section 1 |
| Rust `compact_str` | 24 | 24 (last-byte tag `>= 0xC0`) | none | Copies | trio review section 1 |

What each teaches:

- **Inline capacity.** At 24 bytes, folly and `compact_str` show that 23 or
  24 inline bytes are the ceiling. Layout A keeps 23, because byte 23
  carries the tag that tells inline values from owned ones and views.
- **Slices.** Go and Swift share and leave retention to the user (`Clone`,
  `String(sub)`). Java and Rust copy. None of the five bounds retention
  automatically while also sharing. That bound is the property Jet adds
  (section 4).
- **Two-ended growth.** None of the five reuses room at the front.
  `VecDeque`-style front room is common for sequences, not for strings.
  Ropes (xi) and CFString's internal trees handle edits at any position by
  segmenting; the ratified decision chose flat storage instead.

## 3. Layout and room reuse

### 3.1 The value (24 bytes, alignment 8)

The forms are those of the trio review's section 10.6 table, minus the
handle rows, which stage C deletes:

| w2 | Form | w0, w1 | Counted? |
|---|---|---|---|
| top byte `0xC0 \| len`, len <= 23 | inline | the bytes themselves (bytes 0..len; bytes past len are zero; byte 23 is the tag) | no |
| `0x80 << 56 \| owner` | owned range | `data` inside the owner's buffer, `len` | holds one count of `owner` |
| `0x90 << 56 \| owner` | view | as owned | no: borrows a live counted holder (sema-proven frame view) |
| `0x90 << 56` (owner 0) | static | rodata bytes, `len` | no: immortal |
| `0x80 << 56 \| 1 << 48 \| block` | compact | `data` inside a 40-byte block of text with no header, `len` | holds one count of `block` |
| `0x90 << 56 \| 1 << 48 \| block` | view of a compact text | as compact | no |

The `0x90` view is compiler-internal; users only ever see `String`.

**Compact texts.** A fresh copy of 24 to 40 bytes that rule R makes (a kept
`trim()` of a large text, a short clone R refuses to share, a settle that
drops an oversized buffer) is a compact text: one counted block of 40
bytes holding only the bytes. Its count is the allocator's own count word,
as for a List's buffer, so it needs no owner header: the block is the
allocator's 64-byte class, where an owner with a header (3.2) is the
128-byte one. It has no frontiers and no cache word. An append to it grows
into a fresh owner (3.4). A C call copies it (section 7). A runtime entry
that takes a whole owner boxes a copy (`rt_text_lend`). It satisfies R
(4.1): 40 bytes are at most four times any holder of 24 or more. Bit 48 is
free in every owner address, because a heap address is below 2^47 on every
target (x86-64 user space, wasm32).

### 3.2 The owner (one allocation)

```
owner - 8 : count   (Refcount.jet protocol, unchanged)
owner + 0 : base    first byte of the buffer
owner + 8 : cap     buffer bytes
owner +16 : lo      published low frontier  (an address, only decreases)
owner +24 : hi      published high frontier (an address, only increases)
owner +32 : rank    scalar-rank table (0: none), section 5
owner +40 : flags   which ends have grown (sizing the next headroom)
owner +48 : the buffer, when it fits the block; otherwise base names a
            separate buffer of the same allocator
```

Published bytes `[lo, hi)` are immutable for the owner's life, with one
exception: a sole holder's edit (3.5). Every holder's range lies inside
`[lo, hi)`. Bytes outside `[lo, hi)` belong to nobody.

### 3.3 Room-reuse rule (append and prepend)

`s += t`, or `s.push(t)`, where `s` is an owned range `[d, d+n)` of owner
`O`, runs in place when all three hold:

1. **Frontier:** `d + n == O.hi`.
2. **Room:** `O.base + O.cap - O.hi >= len(t)`.
3. **Claim:** `O.hi` moves from `d+n` to `d+n+len(t)`. When `O`'s count is 1
   (`jet_rt_rc_unique`, a plain load), the move is a plain store: no other
   holder exists, and a view cannot append. Otherwise the move is one
   compare-and-swap, which fails if another holder claimed first.

The claimant then writes `t`'s bytes into `[d+n, d+n+len(t))` and sets its
own `len`. A prepend (`s = t + s`, or `s = "{t}{s}"` with `s` as the last
piece) mirrors this at `lo`: `d == O.lo`, `d - O.base >= len(t)`, and a
claim that moves `lo` down. Each side has its own word, so neither side
needs a two-word atomic.

What this gives the ratified example (`history.push(log.copy())` then
`log += "piece "`): the copy holds `[d, d+n)`, and the frontier is still
`d+n`. So the next append claims room without copying, and the snapshot's
bytes never change. Measured on the decision's model, this is the
48,996-byte versus 74,985,000-byte case. That count is a model figure, not
yet a Jet measurement.

### 3.4 When it copies (stated costs, not removed)

- **Forks.** Two holders whose ranges end at the same frontier cannot
  both put different bytes there. The first claim wins, and the second
  takes the growth path. Branching histories copy.
- **Exhausted room.** A new owner gets geometric headroom. The growing
  side gets room equal to the new length; the other side gets half the
  new length if its `flags` bit says it has grown before, otherwise none.
  So `cap <= 2.5 x len` before class rounding, and the size class is
  clamped so that `cap <= 4 x len` (rule R) always holds after rounding.
- **Middle edits.** `insert` and `remove` at a position edit in place only
  for a sole holder (3.5). Otherwise they copy.

### 3.5 Sole-holder edits

With count 1, the holder may rewrite its own bytes in place (`insert`,
`remove`, `truncate`, clear). It first resets `lo`/`hi` to its own range,
which reclaims the room, and drops the rank table. A shrinking edit
re-checks R (section 4.3).

### 3.6 Evaluation order, self-aliases, failure

- **Order.** Prepend and append lowering evaluate every other piece once,
  in source order, before the claim. A piece that reads `s` (`s = "{s}{s}"`)
  sees the old value. Its bytes stay where they are, because a claim only
  writes bytes outside `[lo, hi)`. The growth path reads `t` before it
  releases the old owner (the alias handling of today's `rt_text_append`
  is kept).
- **Failure.** A claim performs no allocation, so it cannot fail. The
  growth path allocates; on failure `s` keeps its old text and the ordinary
  recoverable-allocation rules apply (`try_push` returns `AllocError`; a
  plain `+=` stops as today). A claim that wins is never undone by a later
  failure, because nothing after the claim can fail.

## 4. Retention: rule R and its proof

### 4.1 Rule R

> Every counted holder `v` (an owned range) of owner `O` satisfies
> `cap(O) <= 4 x len(v)`, and `len(v) >= 24`.

Inline values hold nothing. Static values point at immortal rodata. A view
holds no count and is sema-proven not to outlive the counted holder it
borrows from.

### 4.2 Bound

Let `retained` be the sum of `cap(O)` over live owners, and `live` the sum
of `len(v)` over live counted holders. Every live owner has at least one
counted holder, because a count above 0 is what keeps it alive. Choose one
such holder `v_O` per owner. Then:

`retained = sum cap(O) <= sum 4 x len(v_O) <= 4 x live`.

The bound holds at every instant and in every case. It is not a per-drop
heuristic: no holder ever exists that violates R. In particular:

- **Sole remaining small slice.** A small counted slice of a large buffer
  never exists, because it was inline or copied when it was made (4.3).
  When the large holder drops, every remaining holder already satisfies R.
  The `refs > 1` hole of the reviewed model cannot occur, because R never
  consults the count.
- **Views** add no retention: the holder they borrow from is live and
  satisfies R.
- **`capacity()` and reserved room** are covered too: `with_capacity(n)`
  and `reserve(n)` make room the owner keeps. R holds because their owner
  is a sole holder whose clear and refill is the owner's own explicit
  request. Each is checked against R using the requested size:
  `cap <= 4 x max(len, requested)`. That is the one widening of "live
  text" this review makes, and the ballot (section 9) reports it
  separately. Without that widening, `reserve` would be a no-op.

What R bounds is text capacity: `cap`, the bytes reserved for text. The
owner header (48 bytes) and the allocator's size-class rounding are
per-allocation overhead. The report lists them separately. With
power-of-two classes, no 24-byte text can fit header, allocator metadata
and bytes in 96 bytes, so a total-allocation 4x bound is impossible for
short owned texts. The ballot states this edge case.

### 4.3 Where R is enforced (the compaction points)

Each point creates or shrinks a counted holder:

1. **Making an owned range from a range** (`rt_text_slice_into`; the clone
   of a view; returning, storing, sending or capturing a view): shared iff
   `cap(O) <= 4 x len`. Otherwise the bytes go inline (23 or fewer) or are
   copied into a fresh owner sized to the length: a compact text up to 40
   bytes (3.1), a heap owner above.
2. **A shrinking sole-holder edit** (`truncate`, `remove`, clear): when the
   result breaks R, the owner shrinks in place if it is the buffer's
   allocator's last block (direct-mapped buffers shrink by `mremap`, which
   copies no bytes). Otherwise the result moves into a fresh owner sized
   to the length, inline when it fits.
3. **Growth** sizes new owners within R (3.4).

**The copy that R costs is bounded.** A compaction copies `len < cap/4`
bytes, under a quarter of the buffer the holder would otherwise pin. It happens
once per counted holder, never on a read. The decision forbids hidden
relocation: R never moves another holder's bytes. It only decides, at the
point a new holder is made, whether that holder shares.

**A chain of pieces makes one holder.** In `line.after("=").before(";").trim()`
each step but the last is a temporary that only the next step reads, so it
is built as a frame view of the chain's first text (no count, no copy). R
is decided once, for the last result against that text's buffer. A step
that was its own counted holder would copy wherever R refuses to share, and
the kept result would then share that copy and pin bytes the copy holds
beyond the result.

### 4.4 Why not the alternatives

- **Compact only when the source has other holders (`refs > 1`).** This is
  the reviewed model, and it fails the sole-slice case by construction.
- **Inline-only threshold (trio 10.5).** It fails at 24 bytes (fact 2 in
  section 0).
- **Compact other holders when the large holder drops.** Holders are
  24-byte values copied into arbitrary places, so the runtime cannot find
  them. Relocating them would be the hidden relocation the decision
  forbids.
- **Page-trim the unused parts of a large buffer when its last large
  holder drops.** This needs a per-owner record of live ranges, and it
  leaves sub-page tails. It is a possible addition for direct-mapped
  buffers, not a replacement for R.

## 5. Unicode

- A String is always valid UTF-8. Slices cut only on scalar boundaries:
  `trim`/`before`/`after` find ASCII or whole-scalar separators;
  `byte_slice` repairs a broken cut (landed in `81400545a65`).
- `len()` counts scalars (`"héllo".len()` is 5, `count_bytes()` 6). It is
  not a grapheme count. Grapheme, normalization and case work stays in
  `Core/Text` and is unchanged.
- **Scalar rank table.** It replaces the whole-owner cache word, which
  shared ranges cannot use. It is built lazily for a range above 4 KiB that
  is asked for a character count or position. It stores, for each 4 KiB
  checkpoint in `[t_lo, t_hi)` (a published range at build time), the
  scalar count from `t_lo`. Published bytes never change (3.2), so the
  table stays true. A frontier claim only adds bytes outside it.
- **Range counts.** For `[a, b)`, the count is `rank(b) - rank(a)`, each
  endpoint scanning at most 4 KiB from its checkpoint. A part outside
  `[t_lo, t_hi)` (front or back growth since the build) is scanned
  directly. When that part passes 4 KiB, a wider table replaces the old one
  by compare-and-swap. The old table stays chained to the owner until the
  owner frees, so a concurrent reader never sees freed memory. Table
  memory is 8 bytes per 4 KiB plus the chain, which is geometric: under
  0.5% of `cap`.
- **Edits** (3.5) drop the table, because a sole holder has no concurrent
  reader.
- **Costs.** Today a whole-owner text answers a second `len()` from the
  cache word in O(1). With the table, a text above 4 KiB pays up to two
  4 KiB endpoint scans per call, and texts of 4 KiB or less count on the
  fly, ASCII a word at a time. This is a stated cost. The bench's Unicode
  cell measures it, and the review does not claim it removed.

## 6. Concurrency

- Counts stay atomic, with the sole-owner plain-store release, as today.
  The #7059 profile measured atomic count work at 4% or less of every
  cell, so thread-local counts were dropped on evidence (#7059 log,
  2026-11-28).
- The only new atomic is the frontier compare-and-swap. It is taken only
  when the count is above 1.
- **Publication.** A claimant writes its bytes before any other thread can
  hold its new value. Values reach another thread only through a send,
  `Shared` store, task capture or channel, all of which already order
  release before acquire. Readers of older ranges never read past their
  own `len`. So no reader sees unwritten bytes, and no published byte is
  ever written again.
- **No ABA.** `hi` only increases and `lo` only decreases for an owner's
  life (a sole-holder reset in 3.5 has no concurrent claimant), so a
  compare-and-swap cannot succeed on a recycled frontier.
- **Web** is single-threaded today, so every claim there is a plain store.
  The same rule applies if web gains threads.

## 7. C borrow

A `String` argument to a C function borrows a NUL-terminated pointer for
the call's duration. C must not keep it, which is the existing contract.

| Form | Pointer passed | Copy? |
|---|---|---|
| Static literal | Its rodata bytes; literals are emitted with a trailing NUL, and a literal with an interior NUL is refused at compile time | none |
| Inline, len <= 22 | The argument value's own bytes: byte `len` is 0 (bytes past `len` are zeroed) and the value is pinned in the caller's frame for the call | none |
| Inline, len 23 | Byte 23 is the tag, not NUL | temporary copy |
| Owned range ending at `O.hi` with room | Claim one byte (3.3), write 0, pass `data`, and after the call give the byte back by compare-and-swap if `hi` is still the claimed one. A range that covers its owner's whole text keeps the byte for good and marks the owner C-ready (below) | none |
| Anything else (interior range, a lost claim, no room, a view) | Fresh NUL-terminated temporary, freed after the call (today's `jet_rt_c_string_pack`) | one |

An embedded NUL stops the call, as today. That is the binding contract's
explicit rejection, and it still costs one byte scan. A length-aware C API
remains a binding-level choice, out of scope here. While the C call runs,
the frontier claim makes a concurrent appender copy instead of overwriting
the terminator.

**C-ready texts.** A text that is passed to C once is usually passed again,
so a whole-text claim is not given back. The owner's cache word gains a
C-ready bit once the 0 is written: the bytes hold no NUL, and the byte after
them is a claimed 0. From then on the call site checks the bit inline:
- the value is owned;
- its data and length equal its owner's;
- the owner's bit is set.

If all three hold, it passes `data` with no runtime call before or after
the C call. The kept claim makes other holders copy on append, as a live
claim does. The sole holder's own append in place clears the cache word and
so the bit. A store that loses the bit to a racing cache store costs only
speed: the kept claim stays, so the next call copies.

## 8. One meaning on every tier

The forms, rule R, the room rule and the C borrow live once, in
`Compiler/JetRuntime/Source/Text.jet` and its siblings. O1/O2 native, web
(rt.wasm is built from the same source) and the O0/comptime evaluator
(JetEval, which calls the same runtime exports) all use them. Comptime
string constants are static 24-byte cells. The layout report and retention
goldens run on O0, O1, O2, comptime and web, and must print identical
bytes.

## 9. Owner question: how retained bytes are shown (#7055 c5)

Criterion 5 requires a golden that "reports retained bytes". No current
public API reports what a String retains: `capacity()` answers the length
for a slice. Choosing a public surface is the owner's call, so it is a
ballot. The draft travels with the build stage notes. Until then the
golden uses an internal runtime probe, not a public name.

## 10. Attacks

1. **"Zero-copy trim/before/after/return line" is conditional.** Results
   of 24 bytes or more share with no byte copy when R allows it
   (`cap <= 4 x len`). A sema-proven local is a view and always shares.
   A result of 23 bytes or fewer is inline: three word stores, no
   allocation, no retention, which is the card's own "<= 23B inline SSO".
   A stored result under a quarter of its buffer copies, by design (R).
   The proof golden prints the form and the copied-byte counter for each
   case, not just the text.
2. **Short-cell memory.** Today every heap text is a 128-byte block. Inline
   values remove that for texts of 23 bytes or fewer. The #7059 log
   records the short-string cell at 409 MB against Rust's 167-174 MB; this
   is the largest single gap and the main reason for layout A.
3. **Value size.** 24 bytes is 8 more than Go or Swift. It is the
   decision's ratified cost.
4. **ABI blast radius.** The trio review's section 10.1 counts (104 text
   exports, 449 route rows, 97 `ir_string_row` users in 22 files) still
   stand. The stage-B partial patch shows that the flip is mechanical but
   wide.
5. **Rank-table cost** (section 5) and **NUL scans** (section 7) are
   stated, not removed.
6. **Peers.** Swift is not installed on the build host. The paired bench
   cannot include a Swift column until a Swift toolchain is provided,
   which is a gap to report, not to paper over.

## 11. Verdict

**Go, staged.** The layout and room rule match the ratified text. Rule R
closes the retention hole that the reviewed model and the trio review both
left, with a one-line proof. Its cost (a copy below a quarter of the
retention avoided, made only when a holder is made) is bounded and
visible. The owner decides only the reporting surface (section 9). Build
order: (1) the flip to 24-byte values on every tier (the trio review's
sections 10.4-10.5, rebased); (2) the owner block with frontiers, the room
rule and R; (3) prepend lowering; (4) the rank table; (5) the C borrow;
(6) goldens, the bench, and stage C deletions.

## 12. Binding cutover list

Runtime (`Compiler/JetRuntime/Source/`):

- `Text.jet`:
  - The owner block (3.2) replaces `RT_TEXT_BLOCK`'s heap header and the
    slice block (`RT_TEXT_SLICE`).
  - Delete `rt_text_slice`'s 64-byte copy threshold, `RT_TEXT_FRAME`
    handles after the flip, and the handle arms of `rt_text_settle`,
    `rt_text_lend`, `rt_text_hold` and `jet_rt_string_clone`.
  - Apply R in `rt_text_slice_into` and `jet_rt_string_clone_into`
    (view to owned).
  - Claims in `rt_text_append_owner`, `rt_text_room` and
    `jet_rt_string_reopen`.
  - New prepend entries.
  - Delete `rt_text_cache_home` and the cache word; add the rank table.
  - C borrow in `jet_rt_c_string_pack` and `jet_rt_c_string_free`.
- `TextMethods.jet`, `TextRoutes.jet` (`jet_string_capacity`, slicing
  routes), `TextBytes.jet`, `TextFmt.jet`, `TextWidth.jet`, `Display.jet`,
  `Unicode.jet`, `NativeTextNormalize.jet`, `CompilerNeededText.jet`,
  `Scan.jet`:
  - Retire handle exports that have `_into` twins.
  - Scalar counts move to the rank table.
- Column producers (`jet_string_lines`, `_split`, `_words`, `_chars`,
  `join`, `CodecCSV.jet`, `CodecEnv.jet`) use stride 24 only. Delete the
  stride-8 arms.
- `DynNative.jet`, `HostStartup.jet`, `ProcessRoutes.jet`, `RouteDNS.jet`:
  the strided twins from the stage-B patch.
- `Compiler/JetRuntime/Tests/Fragments.fixture/TextTests.jet`: values,
  frontiers, R, the rank table.

IR / backend / web / evaluator:

- `Compiler/JetIR/Source/BuildTypes.jet:221`: `.String` becomes an
  Aggregate of size 24 with value glue.
- The 22 `ir_string_row` files, `RuntimeRoutes.jet` (sret `_into` rows and
  `_strided` rows), `BuildRoutes.jet`, `BuildExpr.jet` (append and new
  prepend lowering, evaluation order per 3.6), `BuildLazy.jet`,
  `BuildAssert.jet`, `BuildDyn.jet`, `BuildMaps.jet`, `BuildForeign.jet`
  (C borrow), `BuildStatic.jet` (static 24-byte cells and NUL-terminated
  literals), `EntryOwned.jet`, `Opt*.jet`, `DropEarly.jet`, and
  `X64Select.jet`/`X64Module.jet`/`X64Patch.jet` (inline clone/drop on
  the tag).
- The test rows still at size 8: `JetIR/Tests/EvalPlace.jet:121`,
  `Lint/LintPlanted.jet:86`, `X64Programs.jet:78`.
- `Compiler/JetWeb/Source/Web/Select.jet` and the JS host's String reader.
- `Compiler/JetEval/Source/IR/{Host,Native,Values}.jet`.
- `Compiler/JetBackend/Source/Image/Object.jet` (static text emission).
- `Compiler/JetFoundation/Source/Registry/RuntimeCExports.jet`
  (regenerated).

Sema: `Compiler/JetSema/Source/Sema/Ownership/StringViews.jet` keeps frame
views as `0x90` values. The view-to-owned points apply R.

Core / Prelude: `Core/Text/String.jet` documentation of `capacity()` (the
buffer a whole holder may grow into). Retained bytes are reported only
through the surface the owner picks.

Examples, tests and docs:

- New `Examples/Text/StringLayout` (layout report: size 24, the form of
  each value, copied bytes for trim/before/after/return line).
- New `Examples/Memory/StringRetention` (one small slice of a large String;
  retained bytes before and after the large holder drops).
- New `Examples/Text/StringGrowth` (append and prepend snapshots; copied
  bytes).
- `Examples/Text/StringZeroCopySlice` re-blessed with the stated reason
  (the 64-byte threshold is gone).
- `Docs/Spec/spec.md` §"Zero-copy string views" (rule R, the forms) and the
  C ABI paragraph (borrowed argument pointer).
- Perf: a `Tools/Perf` String cell pairing Jet with Rust and C++ (Swift
  once installed): short texts, append with snapshots, prepend, parse and
  keep fields (shared and detached), Unicode count, C call. It reports
  wall time and peak RSS, median of 7, alternating runs.
