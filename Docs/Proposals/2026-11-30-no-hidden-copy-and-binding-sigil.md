# No hidden copies (option A′) and the changeable-binding sigil (`^name:` vs `:^`)

This answers three questions:
- the corrected syntax for my earlier copy examples;
- how option A's performance costs can be engineered away before you vote on ballot D-NO-HIDDEN-COPY1;
- why the changeable binding is `^name:` rather than `:^`.

## 1. Corrected syntax

My earlier `a: ^[...]` and `b := a` were wrong:
- `:=` was removed on 2026-11-25 (commit 8a7697824fe).
- `^` never sits on a value.

The example, written correctly:

```
^names: ["Ann"]
b: names                  // option A: share (count += 1, no copy)
team.roster = names       // a share is created here
...
names.push("Bob")         // under A: refused, because names may be shared
```

Receivers stay unmarked (`names.push(...)`). A call marks each argument it changes (`grow(^xs)`).

## 2. Engineering away option A's performance costs

Every cost of A comes from one source: ordinary values carry a runtime reference count. The redesign removes the count.

**A′, rule 1: a copy of a value becomes a move or a borrow, never a count bump.** For `b: a` on a heap value (list, String, map, or a struct holding one):
- If `a` is not used afterwards, it is a **move**. It costs nothing.
- If both names only read and `b` does not outlive `a`, then `b` is a **borrow**: a pointer alias with no count. This is the same analysis Jet already runs for read parameters.
- Otherwise it is a **compile error**. The Safe fix-it writes `a.copy()` at that binding, or moves the last use. The cost of duplicating becomes visible exactly where it is paid.

**Rule 2: no count word in value storage.**
- List, String and map buffers lose their 8-byte reference count. That saves memory and cache traffic, and it is the same rule as #6793's "no RC in compiler data".
- Copy-on-write is deleted.
- One mechanism remains: move, borrow, or a written `.copy()`.

**Rule 3: atomics only where you write them.** Crossing a task boundary already needs a `^^` take (a move) or an explicit `Shared<T>`. With no implicit sharing, an ordinary value never needs an atomic count. Only `Shared<T>` pays for atomics, and it is spelled out in the code.

**Rule 4: writes happen in place, by construction.**
- A `^` name is always the unique owner. A write needs no runtime uniqueness check and no hidden copy-on-write split.
- "A refused write may be far from the share" goes away in that form. A conflict is now a borrow conflict, reported at the write *and* at the live borrow it conflicts with, both spans named, with a fix-it. This is Rust's "borrow later used here".

### What A′ still costs (honest list)

- **More written `.copy()`, but only where a real duplication happens.** That is a value stored somewhere (`team.roster = names`) and then used again, or kept alive past its source.
  - How many sites this hits is not measured.
  - The compiler's 12,547 implicit-copy sites are an upper bound. Many of them become moves or borrows under rule 1.
- **Arbitrary-precision `Int`.**
  - Small values copy bitwise.
  - The heap form (over 62 bits) needs either a count or a deep copy.
  - Proposal: make explicit copies required only for a separate `BigInt` type, so `Int` stays bitwise.
  - That changes `Int` itself, so it is your call and would be its own ballot line.
- **Borrow errors replace silent sharing.** The user experience is stricter, with fix-its.

### Prior art

- **Koka's Perceus** (Reinking et al., PLDI 2021) and **Lobster's compile-time reference counting** remove most count operations statically, but keep a runtime count for what they cannot prove.
- **A′ goes further**: where they keep a count, A′ refuses to compile and offers a fix-it.
- **Rust** is the model: move by default, borrow, or an explicit `.clone()`.

### A′ against B

A′ is close to B (strict) in effect. The difference: A′ infers moves and borrows automatically and keeps `Int` bitwise, so you write far fewer `.copy()` than under B.

**Proposed next step (waiting on you):** redraft D-NO-HIDDEN-COPY1 as A′ (recommended), B, C, have it adversarially re-reviewed, then re-post it for your vote. I have not edited the ballot yet.

## 3. Why `^name:` and not `:^` (or another sigil)

**Where it was decided.**
- Ballot D-BIND-MARK1 (card #7000), 2026-11-25.
- Review: `Docs/Audits/2026-11-25-binding-and-body-syntax-review.md`, section "Idea 1b".

**What the review compared:**

| Form | Verdict |
|---|---|
| `count: ^0` | Clashed with the old named write window (since replaced by `.in_place()`) |
| `^count: 0` | Chosen |
| `count^: 0` | Rejected: `count:` no longer finds it; mid-line; reads as a Pascal pointer |
| `count ^: 0` | Rejected as "`:=` with another glyph" |
| a keyword (`var` / `mut`) | Rejected: a new keyword |
| no mark | Rejected: loses the accidental-write error |

**`:^` itself was never on the list.** `count ^: 0` was the closest entry.

**The case made for `^count: 0`:**
- One binding symbol, `:`. Every declaration is found by `name:`.
- The mark is at the start of the line, the most scannable place, like Rust's `let mut`.
- One rule for `^`: it sits on what can be written.
  - `^count` for the name's own value.
  - `p: ^T` for the caller's storage.
  - `^self` for the receiver.
  - `grow(^xs)` at a call.
- Per-name choice in destructuring: `{^lo, hi}: bounds()`.
- The "never changed" fix becomes "delete the `^`".

**Your grep objection is real, and the review never weighed it.**
- Plain grep `count:` finds both fixed and changeable bindings.
- Finding only the changeable ones needs an escaped regex, `\^\w+:`, which still misses destructured `{^a, b}:`.
- With `:^` it is one literal search: `grep ':^'`.
- `^name:` reuses `^`, which already means three other things (write type, call mark, `^self`). `:^` would be a sigil only for binding, like `:=` was but without the `=` confusion.

**What `:^` (`count:^ 0`) costs:**
- The mark moves mid-line, which loses the scan-at-line-start property. That was the main argument for `^name`.
- `p:^T` (changeable binding) and `p: ^T` (write-typed parameter) differ by one space. `jet fmt` can normalize spacing and parameters can refuse `:^`, but the two still look nearly the same.
- It cannot mark one name inside `{a, b}:^ v`. Either every destructured name becomes changeable, or `{^a, b}` survives as a second spelling, which breaks I8 (one mechanism).
- Another cutover of about 78k sites, mechanical with `fmt`, a week after the last one.

**Alternative if grep is the real pain:** add a query, `jet find --changeable`, that lists every changeable binding exactly (destructured names included), with no respelling.

**Options for a ballot, if you want to change it:**
- (A) keep `^name:`;
- (B) `name:^ value`;
- (C) keep `^name:` and add the query.

This is a syntax choice, so it is yours. I will draft the ballot with these trade-offs if you say so.
