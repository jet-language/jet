# Jet syntax and semantics decisions

Tower (`Tools/Tower/.tower/`) is the single source of truth for all ratified
decisions, alternatives, and rationale. Live spellings live in
`Compiler/JetFoundation/Data/Syntax/`. Historical prose narratives from earlier
slates remain in git history (`git show 20be9d938a5:Docs/Spec/syntax-decisions.md`).

This file holds the generated decision index and the teaching prose for
decisions that changed user-typeable syntax.

Terms such as stream, reader and event are used as
[Jet vocabulary](vocabulary.md) defines them.

## Ratified

The meaning of every written form is in the syntax registry
(`Compiler/JetFoundation/Data/Syntax/Spellings.jet`), and of every token in
the syntax dictionary; `jet primer --section syntax` prints them all, and
`jet explain <token>` prints one with its examples.

### Inline package carrier

**D-ECO-INLINEPACKAGE1=A — one optional leading inline `Package` carrier**
*(ratified 2026-08-30, card #2409)*: a single Jet entry file may begin with
`package: { … }`. The carrier is structural context only; its exact body bytes
are passed to the canonical `PackageFacts` parser, so `package.jet` and inline
source have one Package model, one field grammar, and one validation path. Only
whitespace, comments, or the byte-zero `#!/...` launch header may precede it. An
inline carrier after another top-level declaration, a duplicate carrier, an
unbalanced carrier, or a carrier beside `package.jet` is rejected with E1360,
E1361, E1362, or E1363. The word `package` remains contextual rather than a
lexer keyword, so `priv(package)` keeps its module-visibility meaning.

### Grammar literals

A module-level binding `Name: Grammar{…}` declares a grammar whenever its
head resolves through the module's `use` table to `core.grammar.Grammar` (never
by spelling alone). `Name` is the PascalCase name of the grammar's start rule,
not an ALL_CAPS constant. Lowercase rules define parser rules (`# Case`
alternatives, `name=…` fields, `name+=…` list fields, `<assoc=right>` for
right-associative operators); uppercase rules define lexer tokens (`fragment`
helpers, `-> skip` trivia, `'…'i` ASCII case-insensitive literals); and
`HOLE<slot=SlotName>` declares typed interpolation positions for `DSL`
heads (`parse_parts` and `check_parts`). Core surfaces that define a grammar
under `Syntax/` (such as `Core/Net/Syntax/URL.jet` and
`Core/Regex/Syntax/Regex.jet`) use that grammar directly as both parser and
checked-head validator without hand-written parser fallbacks.

### Inferred failure contracts

**D-FAIL-INFER-MARK1=A — inferred errors are opted into** *(ratified
2026-11-28, card #7054)*: an ordinary function that writes no failure contract
returns no errors, as `T Never!` does, and `jet fmt` drops a redundant
`Never!` on a function, a method and a function type. It keeps the one a
top-level `run` writes, since the entry's `run` that writes none has `Err!`
(the contract `run: fn() Err!` writes), and the one a lambda writes, since a
lambda that writes none has its errors inferred. A failure escaping a body
that writes no contract is E2429, once per function at its first failure,
with an edit that writes `Err!`. Only the program entry `run` and `#Test`
bodies may fail without writing a contract; a library function named `run`
and the helpers of a test file do not.

**Owner ruling on the inferred spelling, `Err!` everywhere** *(2026-11-28,
card #7054)*: the owner ruled "no put it everywhere for consistency. no plain
! for 'inferred error' it should be Err!". The contract whose errors are not
named is always written `Err!`, the same way after every arrow: `-> T Err!`
and `-[E]> T Err!` for a result, `fn(…) Err!` and `-[E]> Err!` for a unit
function. On a function with a Jet body the compiler infers the failures the
body lets escape; the set passes as `Err` wherever a caller reads the error
as `Err`, an exhaustive match sees the precise set, and an empty set returns
no errors. A function value keeps its set: like a function that names its
errors, it is not a `fn(…) Err!` value. A
trait method slot, an `#Import`/`#FFI` declaration and a function type have no
body, so there `Err!` passes any error. A lone `!` contract (`fn(…) !`,
`-[E]> !`) and `-> T!`/`-> T !` are not Jet syntax: E0003 refuses them with an
edit that writes `Err!`. `-[E]> C!` stays a unit function failing with `C`,
and a unit function with no effect row writes its contract after the
parameters, never after `->`.

### Composition laws

**Braced control bodies and collecting loops** *(2026-11-28, card #7049; arms
per D-ARM-ARROW1=A)*: `if`, `else` and `loop` take their bodies only as
`{ … }`. The `cond -> expr` body short form is gone from both, and one spelling
serves statement and value position (`x: if c { a } else { b }`). The parser
reads a `->` body after those heads only to report E0450, whose edit writes the
braces. Match arms, hole
tables, type tables, the `else ->` arm inside an arm block, and signatures keep
`->`. A collecting loop is written inside its container: `[loop x in xs { item }]`
builds a list, and `Set{loop …}` or `[K: V]{loop …}` builds a set or map. Its
body's last value is the item. The full rules are Laws 1, 2 and 7 of
`Docs/Spec/composition-laws.md`.

**Prefix markers and stacked lists** *(2026-11-28, card #7049)*: a marker is
written before what it marks, or inside a type or declaration body, and never
after its subject. `#Through` and `#CatchAll` are prefix-only, and a postfix
marker is E1807 (`Jet.PostfixMarker`). A marker list `#[A, B]` is accepted at
every marker slot and means `#A #B` in order.

### Writes through a link

**D-WEAK-STALE-WRITE1=A — a `?.` write is the `if` it means** *(card #7059)*:
`kid.parent?.hp -= log_hit(3)` on a `Shared.Weak<T>` link calls `log_hit`
only when the link finds its target, as `if kid.parent.upgrade() == .Val(p) {
p.hp -= log_hit(3) }` would. The question mark shows the guard; with the
target gone the write and its right side are both skipped. The opt-in lint
`link_write_skips_value` (L0209) highlights a right side that calls or can
fail; when the work must always happen, bind it before the guarded write (its
edit does, graded for review). The same `?.` reads a field
(`kid.parent?.name`); a `?.` write through anything but a `Shared.Weak<T>`
link is E0178, since it holds no link to share the change through. Its Safe
fix drops the `?` where the value is never missing (`cell?.hp = 9` on a
`Shared<T>` becomes `cell.hp = 9`) and writes out the `if` on an optional
(`if cell == .Val(item) { item.hp = 9 }`, with `in_place()` for a `T?` held
in a `^` binding); a fallible value gets none.

**Shared objects** *(card #7059)*: `Shared<T>` shares one object,
`Shared.Weak<T>` links back to it, and both reach fields directly
(`bob.parent?.hp -= 1`). A function that reads a place takes it as a read
parameter. Infix `@` names a package source.

### Scope cleanup

**D-DEFER-SPELL1=C — one cleanup marker, `#Defer(when, scope:)`**: `#Defer {
… }` is the one spelling of scope cleanup. Its optional first argument is
`.Always` (default), `.Ok`, or `.Err`; `scope:` is `.Block` (default), `.Fn`,
`.Transact` (D-DEFER-TXSCOPE1=A, the innermost enclosing `#Transact` body), or
the bare label of an enclosing loop. `#Transact` takes no name: its commit
and rollback work is `#Defer(.Ok, scope: .Transact)` and
`#Defer(.Err, scope: .Transact)` (D-DEFER-ORDER1=A, one reverse cleanup
order). A name declared inside the target scope's inner blocks moves into a
hand-over slot when its block ends (D-DEFER-CAPTURE1=A). A `#Defer` under a
loop with no known trip count allocates one record per pass and gets L2512
(D-DEFER-LOOP1=B). A failing cleanup follows one law (D-CLEANUP-FAIL1=A). A
foreign handle closes through `impl Close` on its type (D-CLOSE-MARKER1=A),
and `#Transact` restores what it writes from automatic snapshots only
(D-ROLLBACK-KEEP1=B).

### Toolchain-private modules

**D-CORE-PRIVATE-SEAM1=A — `priv(toolchain) name: module`** *(ratified
2026-11-01, card #4896)*: a top-level file module marked `priv(toolchain)` is
the Jet toolchain's own. Core and the packages of the Jet distribution that
supplied Core declare and reach it; a package is one of them when its source
root is one of that tree's own packages, the test a `toolchain:` comptime
input passes, and package names play no part. Anywhere else the qualifier is
E0414, where only `priv(package)` exists, and a `use` or path into the module
is E0605 (`core.files.toolchain` is private to the Jet toolchain). Completion
and the generated reference never list it. `core.files.toolchain` holds
`run_in(spec, folder)` and `link_into(source, folder, name)`, typed calls with
no `#Unsafe` region.

### Guard-pinned rulings

`Tests/Guards/syntax_reconciliation.jet` pins these rulings as they were
ratified. Tower holds each decision; where the generated ledger above or a later
ruling says otherwise, that later law wins.

**D-SHAPE-PIPE1=C — Bars mean alternatives, not general flow** *(ratified
2026-07-15, card #552; amended by D-SIGIL-ALGEBRA1=B, D-PIPE1=A and
D-BIT-SIGILS1=A)*: single `|` belongs to alternative-list grammar, including
structural or-patterns and choice arms. A bar has no general flow meaning; the
one flow form is the `|>` pipe step. **D-BITOREXPR1=A** *(2026-08-28, card
#2299)*: value-position `|` is bitwise OR, above comparisons and separate from
the type-position union separator.

**D-VERDICT-732-1 — Marker plane reconciliation** *(ratified 2026-07-23, card
#732)*, as ratified: "`#` is the sole prefix for attributes, instructions, and
properties. Prefix `@` is now the compile-time and fact-read mark; infix `@`
still separates a package target from its source. A leading `@Rule` in marker
position produces E0063 with the canonical `#Rule` fix." Its `#` half stands;
its `@` half is superseded: the ledger above gives `#run` as the compile-time
request.

**U3 / D-SHAPE-MODULEINTERNAL1=A — Module declarations and internal discovery**
*(ratified 2026-07-15, card #602)*: automatic discovery skips a module whose
declared name begins with one underscore. An explicit
`use project._name` remains allowed under ordinary visibility rules: the
underscore changes discovery, not access, and tools report it as skipped rather
than disabled.

**D-SHAPE8=A — Effects inside the arrow** *(ratified 2026-07-14,
owner-amended by D-ARROW-CONTROL1 on 2026-07-26; card #543)*: every explicit
function effect row is written inside the arrow, `-[Effects]>`, in
declarations, trait methods, function values and callback types; `-[]>` bounds
the row empty.

**Marker families** *(card #511 census)*: every marker is written with `#`, and
`@` is reserved for locations and sources. D-UNSAFE2 makes the reason the argument of the
`#Unsafe("reason")` gate. D-TESTPAREN1 spells a test `#Test("name") { … }`.
D-BENCH1, the region benchmark marker, is superseded by D-CLAIM-BENCH1=A.
D-CAPBUNDLE1 / D-CAPPLANE1=A *(card #762)* give each derived rule one
concept on every type. D-MARK-META1=B *(ratified 2026-07-12, card #509)* folds
the maturity trio into a `#Meta(maturity: …)` field. D-DET1: a
`#Nondeterministic("reason") { … }` block is the reason-gated escape from
determinism. `#Repeatable` is the one marker for work that may run again:
non-repeatable work it reaches is E0778. Move-only and must-consume types
are type-behavior markers: `#!Copy` makes a type's values move and never copy
(E0211, which also covers every holder; a bare `#Copy` is E0903), and `#Linear` makes each value one
that every path must consume exactly once (E0140-E0142). Per-type signed
markers (`#[!Debug, !Codable]`) are the only auto-derive refusal; no package
switch exists. A marker documents itself: the `///` doc on its struct is the
purpose that hover, go-to-definition and `jet explain` show.

**D-CHOOSE-TEST1=A** *(card #1651)*: a refutable test statement gives the
subject, its expected shape and the route for a miss. It
replaces S74's pattern-left refutable binding; no pattern-left parser path
exists. **D-ONCE-UITREE1=C**: the
ratified-but-unbuilt `.Button{ }` UI-tree spelling stays unbuilt; the spelling
decision reopens with card #1588's architecture result.

**D-VIA-FATE1=A — Delete `-[via f]>`** *(ratified 2026-11-28, card #7060)*:
`via` is an ordinary name, not an effect-row word or keyword. Any rowless
immutable `fn` parameter that a helper only calls or forwards passes its effects
through automatically so each caller pays for the callback it supplies; an
escaping callback parameter requires a written row (E0743).

**D-ROW-CALLBACK1=A — Helper own-work lists and lexical limits** *(ratified
2026-11-29, card #7060)*: a helper's written effect row covers its own work,
while the caller's chosen callback is charged at the supplying call. Explicit
parameter bounds (`fn(…) -[…]>`) and every enclosing `#FX(…)` / `#FX()` cap or
`-[!E]>` denial inside the helper still bind every callback the helper invokes.

**D-DYN-CEILING1=A — Trait-value pass-through and storage bounds** *(ratified
2026-11-28, card #7060)*: a non-escaping trait-value parameter passes through so
each caller pays for the concrete type it boxes, replacing whole-program
implementer unions. A trait value read from storage uses its trait method row,
else the trait's `#FX(…)` cap; with neither under a ceiling, E0743 reports the
missing bound (auto-fixing only when the trait and all implementations are local
and private).

**D-FNFIELD-ROW1=A — Struct function-field pass-through and storage bounds**
*(ratified 2026-11-28, card #7060)*: a lambda in a struct literal is charged
where written, and a non-escaping struct parameter passes through the fields it
calls. A struct read from storage or returned by a function uses its field's
written row, else its type's `#FX(…)` cap; with neither under a ceiling, E0743
reports the missing bound (auto-fixing only when the struct and every store to
the field are local and private).

**D-DEBUG-DENY1=A — Development `debug(...)` probe lifecycle** *(ratified
2026-11-28, card #7060)*: `debug(value)` carries zero effect in dev builds and
stays quiet in `jet run`, `jet dev`, and `jet test`. `jet check` emits lint
`L3405` (`debug_trace`) with a Safe unwrap edit for the package's own files;
`--deny-warnings` refuses it in `check`, `build`, and `test`; shipped/release
builds keep `E3405`; and `jet registry publish` refuses it even with `--force`.

**D-EUCLID-NAMES1=C — `div_nonneg` and `rem_nonneg` division method names**
*(ratified 2026-11-28, card #7065)*: Exact-`Int` Euclidean division and
non-negative remainder are named `div_nonneg` and `rem_nonneg`, keeping exact
Euclidean results unchanged across O0, O1, and O2 while keeping `/`, `/%`, `%`,
and `%%` intact.

**D-INBODY-OPTOUT1=B — Bare `#!X` opt-out lines inside bodies** *(ratified
2026-11-28, card #7065)*: Opting out of an auto-derived trait inside a
declaration body uses bare `#!Name` (matching `#!Name` above a declaration).
`#Name: false` is rejected with `E0900` and a structured Safe fix edit rewriting
it to `#!Name`.

**D-FREE-METHOD-DROP1=A — Two method placement sites only** *(ratified
2026-11-28, card #7065)*: Free top-level `Type.method: fn(...)` declarations are
removed; methods live only inside the type body or inside `impl Type { … }`.
Writing `Type.method: fn(...)` produces `E0003` pointing at the two valid sites.

**D-DISPLAY-DERIVE1=A — `Display` carries the structural derive** *(ratified
2026-11-28, card #7065)*: the text traits are `Display`, `Debug`, `Encode` and
`Decode`. A struct or enum whose fields all have `Display` derives it
(`"at {p}"`), a hand-written `impl Display` wins, and `#!Display` opts one type
out. No `Printable` trait or alias remains.

**D-DESCRIBE-KEEP1=B — error text lives in `Display` and `Debug`** *(ratified
2026-11-28, card #7065)*: an error's caller-safe text is its `Display`
(`"{error}"`) and its operator detail, causes included, is its `Debug`
(`"{error:Debug}"`); no separate `Describe` trait exists. An `#Error` type never
derives `Display`: a `Display` bound (E0905), a bare `{e}` or a failure
handler's `{err}` (E0915), and `print` all need its explicit `impl Display`, so
its internal fields never leak, while `{e:Debug}` keeps the derived operator
record. Core's boundaries take `<E: [Display, Debug]>` (`JobError.from_error`,
`JobQueue.fail_with_error`, `ArgsSpec.fail_with_error`).

**D-AUTODERIVE-POLICY1=B — only per-type derive choices** *(ratified
2026-11-28, card #7065)*: the package `deny: [auto_derive]` policy is gone; a
signed marker on the type (`#[!Debug, !Codable]`) is the only derive refusal.

**D-MOVEONLY-OPTOUT1=C — `#!Copy` and `#Linear`** *(ratified 2026-11-28, card
#7065)*: `#!Copy` replaces `#MoveOnly` (values move and never copy, E0211), and
`#SingleUse` is renamed `#Linear` (each value consumed exactly once,
E0140-E0142). Move-only and exactly-once stay two separate facts.

**D-REPLAYABLE-DROP1=C — `#Repeatable` replaces `#Replayable`** *(ratified
2026-11-28, card #7065)*: replayability folds into the `#Repeatable` family;
non-repeatable work it reaches is diagnosed (E0778) instead of being claimed
equivalent.

**D-UNITFAMILY-FORM1=A — unit families keep their model** *(ratified
2026-11-28, card #7065)*: the unit-family declaration, its dimension checker and
its public model stay as they are; no generated sealed `Unit` trait exists, and
generic code keeps quantity bounds.

### Tighten-only policy and the kernel boundary

**D-OVERFLOW-BLOCK1=A — Each operation marks its own overflow** *(ratified
2026-11-28, card #7061)*: the `#Overflow` block is removed. An integer
operation that may overflow says what it wants at the operation itself:
`wrapping(hi + lo)` wraps, `saturating(hi + lo)` clamps, and `checked(hi + lo)`
returns an optional the caller handles (`checked(hi + lo) ?? U8{0}`). A written
`#Overflow(…)` gets the ordinary `Jet.UnknownAppliedRule` any unknown marker
gets.

**Sentries follow the build profile** *(owner ruling 2026-12-03, card
#7061)*: `#Policy(sentries:)` and its policy key are removed; the build profile
alone decides whether sentries run. `#Policy(sentries: .Off)` gets the ordinary
`Jet.MarkerArgumentMismatch` of any unknown `#Policy` argument.

**`gc` is not a scoped policy** *(owner ruling 2026-11-27, card #7061)*:
`#Policy(gc)` is removed. Writing it is E0355 (`Jet.InvalidScopedPolicy`),
which says `gc` is not a scoped policy (UI `policy_gc_is_not_a_scoped_policy`).

**Policy only tightens** *(card #7061)*: every policy rule combines by
tightening, so an inner rung (package, module, item, block) may make a rule
stricter than its outer rung and never looser. A source `#Policy(…)` sets only
`explicit_units` and `copies: .Explicit`, both of which tighten. A rung that
would widen what its outer rung set is E0355, which names the outer rung and
the file that set it (UI `PolicyPackageWidening`: a `.Hardened` package's
`unsafe: .Obligations` refuses an `#Unsafe(…, obligations: .Skip)` block).

**D-ROLE-FACTS1=A — A closed kernel, and no Core constructor magic**
*(ratified 2026-12-02, card #7061)*: the checker may name only the 22 kernel
carriers it types itself, plus literal and precise types; every other Core
type is reached through a trait it implements, a marker it declares, or its
module identity. `Tests/Guards/kernel_types.jet` counts each remaining name
use, including one spelled through a constant, against a shrinking ceiling.
The Core-only `Type(...)` call rewrites are deleted: a Core type is built like
any user type, with its static method (`Vec3.new(1.0, 2.0, 3.0)`), a literal
(`Decimal{19.99}`), or its module's function
(`core.math.decimal("0.08")`).

**D-NEW-RETURN1=A — `new` is an ordinary method** *(ratified 2026-11-28,
card #7061)*: a static method named `new` may return any type, like any other
static method. The rule that `new` must return its owner, and its diagnostic,
are removed.

**D-DOT-STATIC1=A — A leading-dot call takes its owner from the slot**
*(ratified 2026-11-28, card #7061)*: in a value slot with one known owner,
`.name(…)` calls that owner's static method whatever its name, and the result
is checked against the slot like any call: `draw(.origin())` passes
`Point.origin()` to a `Point` parameter. An optional slot looks on the wrapped
type (`maybe(.origin())` for a `Point?` parameter).

**D-DYNDATA-ROLE1=A — Dynamic data uses the capability traits** *(ratified
2026-11-28, card #7061)*: each dynamic-data operation dispatches through the
trait that owns it: a codec is an `Encode`/`Decode` impl, and reading a tree
is `Dyn`'s own API, never a blanket role granted by codec membership. `Dyn` is
the one data tree: a format (JSON, TOML, YAML, CSV) is a Core module whose
`parse` returns a `Dyn` (`json.parse(text)!`), never a type of its own, so
`JSON`, `TOML`, `YAML` and `CSV` are not type names. Build a tree with
`Dyn.Text("ada")`, `Dyn.Null` or `Dyn.from(value)`, and read it into a type
with `tree.decode<T>()`.

## Awaiting a ballot

**One module declaration and one comptime parameter list** *(card #7065; the
spelling is built but not yet balloted)*: every module form is one
`Item.Module` — a code module, a configuration module, a foreign (`#Import`)
module, a generic module and an instance. A generic module takes one `<…>`
list whose casing gives each parameter's kind: a capitalized name is a type
(with an optional bound) or takes a module argument, and a lowercase name is a
value that states its type, `cache: module<K: Hash, capacity: Int> { … }`. An
instance lists its arguments in the same order, `int_cache: cache<Int, 64>`,
and a comparison inside an argument is parenthesized (`keyed<(1 < 2)>`). A
Core module is a value like any module: `m: math` after `use core.math` binds
its `core.meta` `Module` record.

## Enforcement

`Tests/Guards/decisions.jet` keeps decision IDs out of Compiler, Core and
Jetpack source, which states each rule itself.

## Ratified decision index

Generated from Tower by `jet Tools/Agent/DecisionIndex.jet` (never hand-edited):

<!-- BEGIN GENERATED RATIFIED INDEX -->

Generated by `Tools/Agent/DecisionIndex.jet` from the Tower store: 579 ratified decisions.
Do not hand-edit these rows. The decision lives in Tower; this is a lookup so that reading this
spec is enough to know the law. Sections above carry the teaching prose for decisions that changed
user-typeable syntax; a row here with no prose above it is still binding.

| Decision | Outcome | Card |
| --- | --- | --- |
| `B-E7-BASELINE1` | D | `c0gtqigv` |
| `B-E7-DESKTOPNS1` | E | `c0fp9sb3` |
| `D-A11Y-EXPORT1` | B | `c0u5tm84` |
| `D-ACCEL-LIB1` | A | `c084tcrl` |
| `D-ADAPTIVE-TIER1` | B | `c0nxupyn` |
| `D-ADOPT-CC1` | B | `c0wxdq1k` |
| `D-ADOPT-CCSPELL1` | A | `c0wxdq1k` |
| `D-ADOPT-TIER1` | A | `c0rfs1zh` |
| `D-ALIAS-BIND2` | B | `c06m6abh` |
| `D-ALIAS-GENERIC1` | A | `c0rqt0kq` |
| `D-ALLOC-DEFAULT1` | A | `c03ai7mm` |
| `D-ALLOC-FAIL1` | C | `c0ct4a0i` |
| `D-ALLOC-SITE1` | A | `c0ct4a0i` |
| `D-ALLOC-TRAIT1` | A | `c0ct4a0i` |
| `D-ALT-CASES1` | A | `c0rqt0kq` |
| `D-ALT-SUBSET1` | A | `c0rqt0kq` |
| `D-API-COMPOSE1` | A | `c0ov7lce` |
| `D-API-SURFACE1` | A | `c0oev2ib` |
| `D-ARCH-IR1` | A | `c022g7qw` |
| `D-ARM-ARROW1` | A | `c0aularf` |
| `D-ARRAY-CAPACITY1` | A | `c05gn07n` |
| `D-ARRAY-COLUMNS1` | A | `c05gn07n` |
| `D-ARRAY-COMPLEXT1` | A | `c05gn07n` |
| `D-ARRAY-CONJ1` | A | `c05gn07n` |
| `D-ARRAY-CONVERT1` | A | `c05gn07n` |
| `D-ARRAY-ENUMTABLE1` | A | `c05gn07n` |
| `D-ARRAY-INDEX1` | A | `c05gn07n` |
| `D-ARRAY-INIT1` | A | `c0s8gang` |
| `D-ARRAY-INVERSE1` | A | `c05gn07n` |
| `D-ARRAY-KEYED1` | A | `c05gn07n` |
| `D-ARRAY-LANEBCAST1` | A | `c05gn07n` |
| `D-ARRAY-LANESCMP1` | C | `c05gn07n` |
| `D-ARRAY-MAT21` | A | `c05gn07n` |
| `D-ARRAY-MATOPS1` | A | `c05gn07n` |
| `D-ARRAY-MATRESIZE1` | A | `c05gn07n` |
| `D-ARRAY-QUAT1` | A | `c05gn07n` |
| `D-ARRAY-SHUFFLE1` | B | `c05gn07n` |
| `D-ARRAY-WINDOW1` | A | `c05gn07n` |
| `D-AT-INFIX1` | A | `c0w6dky2` |
| `D-AUDIT-FOREIGN1` | A | `c0776o2m` |
| `D-AUTH-DEFAULT1` | A | `c0ihjl6a` |
| `D-AUTH-METHOD1` | A | `c07kbx9u` |
| `D-AUTOPIN1` | A | `c0tgtjtu` |
| `D-BIG-DIAGORIGIN1` | A | `c0dktg7a` |
| `D-BINARY-CANONICAL1` | A | `c0jd9jl3` |
| `D-BRACE-LAYOUT1` | A | `c0rqt0kq` |
| `D-BUILD-CORE1` | A | `c07glrub` |
| `D-BUILD-FACT2` | A | `c0w6dky2` |
| `D-BUILD-FACT3` | A | `c0w6dky2` |
| `D-BUILD-GRAPH1` | A | `c0crz3ra` |
| `D-BUILD-PROGRESS1` | A | `c0g5cadm` |
| `D-BUILD-TIER1` | A | `c0a0gmpl` |
| `D-BUILD-TOOLCHAIN1` | A | `c0rc40yf` |
| `D-BUILD-WATCH1` | A | `c0g5cadm` |
| `D-CACHE-CONTROL1` | A | `c038vt4s` |
| `D-CACHE-CONTROL2` | A | `c0x9nq8j` |
| `D-CALLSITE-MARK2` | A | `c0ofw8u4` |
| `D-CALLSITE-MARK3` | A | `c0hnoa1d` |
| `D-CAP-RECEIVER1` | D | `c0meo2tr` |
| `D-CASE-LAW1` | A | `c0itvqcw` |
| `D-CASE-LAW3` | C | `c0itvqcw` |
| `D-CFFI-DIAG1` | A | `c07kbx9u` |
| `D-CHANNEL-AUTO2` | A | `c0uwol3w` |
| `D-CHECK-DEPTH1` | C | `c011piog` |
| `D-CIMPORT1` | A | `c003mq4e` |
| `D-CLI-ALIAS1` | A | `c0wcsfeo` |
| `D-CLI-EVAL1` | A | `c0oev2ib` |
| `D-CLI-FOLD1` | A | `c0q38sm2` |
| `D-CLI-SETTINGS-HOME1` | A | `c015yc5v` |
| `D-CODE-INSPECT1` | A | `c0qecom2` |
| `D-CODE-INSPECT2` | A | `c0qecom2` |
| `D-COLLECT-ALL-DEFAULT1` | A | `c08i9ox6` |
| `D-COLUMNS1` | A | `c031o59x` |
| `D-COMMENT-SIGIL1` | A | `c0gelll3` |
| `D-COMPILER-EVENT1` | A | `c09ok528` |
| `D-COMPILER-NS1` | A | `c0w6dky2` |
| `D-COMPREHEND1` | A | `c0oev2ib` |
| `D-COMPTIME-BLOCK1` | A | `c0699zei` |
| `D-COMPTIME-WORD1` | A | `c0699zei` |
| `D-COMPUTE-TENSOR-STORE1` | A | `c06lvend` |
| `D-COMPUTED-ALIAS1` | A | `c0tsbf3w` |
| `D-CONC-ALLNAMED1` | A | `c0509i8n` |
| `D-CONFIG-EXPORT1` | A | `c098yuyt` |
| `D-CONSTGEN1` | A | `c0tsbf3w` |
| `D-CONSTGEN2` | A | `c0w6dky2` |
| `D-CONTEXT-CB1` | A | `c0dhc7rh` |
| `D-CONTEXT-EFFECT1` | F | `c0dhc7rh` |
| `D-CONTEXT1` | A | `c0dhc7rh` |
| `D-CONVERT-TRAIT1` | A | `c0vhdiiv` |
| `D-COPY-WORD1` | A | `c00rqc09` |
| `D-CORE-BOUNDARY1` | A | `c0gac1l5` |
| `D-CORE-BUILTINS1` | A | `c0s7shwh` |
| `D-CORE-CLI-MARKDOWN1` | A | `c0ym70o1` |
| `D-CORE-CODECSTREAM1` | A | `c0lt9o2a` |
| `D-CORE-DELREBOOT1` | A | `c0iiv9ft` |
| `D-CORE-DERIVE-HOME1` | A | `c0s7shwh` |
| `D-CORE-FEATURE-FLOW1` | A | `c0s7shwh` |
| `D-CORE-FILECLOSE1` | A | `c03ai7mm` |
| `D-CORE-FILEDIR1` | A | `c0iiv9ft` |
| `D-CORE-FILEERROR1` | A | `c0iiv9ft` |
| `D-CORE-FILELOCK1` | A | `c0iiv9ft` |
| `D-CORE-FILEOPEN1` | A | `c0iiv9ft` |
| `D-CORE-FILERENAME1` | A | `c0iiv9ft` |
| `D-CORE-FILESTAT1` | A | `c0iiv9ft` |
| `D-CORE-FILEXATTR1` | A | `c0iiv9ft` |
| `D-CORE-HANDLEFD1` | A | `c0iiv9ft` |
| `D-CORE-HEADER1` | A | `c0s7shwh` |
| `D-CORE-HELPERS1` | A | `c0w1wcfc` |
| `D-CORE-HTTPBODYLIMIT1` | A | `c0692z4s` |
| `D-CORE-HTTPDEST1` | A | `c0692z4s` |
| `D-CORE-HTTPREDIRECT1` | A | `c0692z4s` |
| `D-CORE-JSONLIMIT1` | A | `c0hrslld` |
| `D-CORE-LAWS1` | A | `c0s7shwh` |
| `D-CORE-LAYERS1` | A | `c0oev2ib` |
| `D-CORE-LAYOUT1` | A | `c0w1wcfc` |
| `D-CORE-LOWER1` | A | `c0w1wcfc` |
| `D-CORE-MODELDESC1` | D | `c0hrslld` |
| `D-CORE-NETINHERIT1` | A | `c0692z4s` |
| `D-CORE-NETPEER1` | A | `c0692z4s` |
| `D-CORE-NETPUBLIC1` | C | `c0692z4s` |
| `D-CORE-NUMFAMILY1` | A | `c0s7shwh` |
| `D-CORE-PLAINCONST1` | A | `c03ai7mm` |
| `D-CORE-PLUGINLIMITS1` | A | `c0hrslld` |
| `D-CORE-PLUGINPATH1` | A | `c0hrslld` |
| `D-CORE-PRIVATE-SEAM1` | A | `c0r8y1nt` |
| `D-CORE-PROCBYTES1` | A | `c0ufrhm0` |
| `D-CORE-PROCFILE1` | A | `c0ufrhm0` |
| `D-CORE-PROCGROUP1` | A | `c0ufrhm0` |
| `D-CORE-PROCIDENT1` | A | `c0ufrhm0` |
| `D-CORE-PROCINHERIT1` | A | `c0ufrhm0` |
| `D-CORE-PROCPOOL1` | A | `c0qe89cl` |
| `D-CORE-PROCREPLACE1` | A | `c0ufrhm0` |
| `D-CORE-PROCSIGNAL1` | A | `c0ufrhm0` |
| `D-CORE-PROVIDER1` | A | `c0s7shwh` |
| `D-CORE-RLIMIT-NAME1` | A | `c0qe89cl` |
| `D-CORE-RLIMIT1` | A | `c0qe89cl` |
| `D-CORE-ROLE1` | A | `c0s7shwh` |
| `D-CORE-TARSTREAM1` | A | `c0lt9o2a` |
| `D-CORE-TERMRAW1` | A | `c0hrslld` |
| `D-CORE-TERMSTDIN1` | A | `c0hrslld` |
| `D-CORE-ZSTDSOURCE1` | A | `c0lt9o2a` |
| `D-CPU-DISPATCH1` | A | `c0l389gj` |
| `D-CRYPTO-SALTROW1` | A | `c0hs3czc` |
| `D-CSRC-IMPORT1` | A | `c064zxf4` |
| `D-DATA-ARROW-IPC1` | A | `c081c9o8` |
| `D-DATA-CAUSE-NAME1` | A | `c01qas6i` |
| `D-DATA-EVOLVE1` | A | `c0oev2ib` |
| `D-DATA-FRAME1` | A | `c0kdgbf8` |
| `D-DATATREE-RULES1` | A | `c0hh2g28` |
| `D-DB-DEVCLI1` | A | `c0xgg9f1` |
| `D-DBPOLICY-CHECK1` | A | `c0h5ad4r` |
| `D-DEADLINE-ONE1` | A | `c0q38sm2` |
| `D-DECL-COLON1` | A | `c0ofw8u4` |
| `D-DECL-META1` | A | `c0w6dky2` |
| `D-DECL-ORIGIN1` | A | `c0yfcz0w` |
| `D-DECL-TYPES1` | A | `c03pi177` |
| `D-DEEP-CHECK1` | A | `c0cshs43` |
| `D-DEEP-SPELL1` | B | `c0cshs43` |
| `D-DENY-COST1` | A | `c0tgtjtu` |
| `D-DEPS-ENV1` | A | `c0wlxl44` |
| `D-DERIVE-PROVIDER1` | A | `c03pi177` |
| `D-DEV-SERVICES1` | A | `c07glrub` |
| `D-DEV-STATE1` | A | `c07glrub` |
| `D-DEVSERVER1` | A | `c0c209zc` |
| `D-DIAG-CORE-NAME1` | A | `c07kbx9u` |
| `D-DIAG-HEADER1` | A | `c03pi177` |
| `D-DIAG-LIBLINK1` | A | `c0wesey9` |
| `D-DROP-ASAP1` | A | `c00rqc09` |
| `D-EDITOR-DEV-PORT1` | B | `c0afjv0e` |
| `D-EFFECT-ARGS1` | A | `c09kjhit` |
| `D-EFFECT-PKGLEAF1` | A | `c03pi177` |
| `D-EFFTYPE-GRANT1` | A | `c09kjhit` |
| `D-EFFTYPE-KERNEL1` | A | `c09kjhit` |
| `D-EFFTYPE-MODEL1` | A | `c09kjhit` |
| `D-EFFTYPE-MODVALUE1` | A | `c09kjhit` |
| `D-EFFTYPE-TARGET1` | A | `c09kjhit` |
| `D-EFFTYPE-USES1` | A | `c09kjhit` |
| `D-EMBED-TOOLCHAIN1` | A | `c0qe89cl` |
| `D-EMBED-WALK1` | A | `c0qe89cl` |
| `D-ENDIAN-TYPES1` | A | `c0x9xmde` |
| `D-ENTRY-CTX1` | A | `c0hnphts` |
| `D-ENTRY-EXPLICIT2` | A | `c01231wx` |
| `D-ENTRY-NAMES1` | A | `c07glrub` |
| `D-ENTRY-RUN1` | A | `c0hnphts` |
| `D-ENTRY-SHAPE1` | A | `c07glrub` |
| `D-ENUM-BACKING1` | A | `c0vow6jh` |
| `D-ENUM-CASEMETA1` | A | `c0w7t4qu` |
| `D-ENUM-CASEVALUES1` | A | `c0xb6zik` |
| `D-ENUM-DOT1` | B | `c0rqt0kq` |
| `D-ENV-PATHDEP1` | A | `c0hn7w1n` |
| `D-ENV-SURFACE1` | A | `c015yc5v` |
| `D-ERR-CONTRACT1` | A | `c0oev2ib` |
| `D-EXEC-NOEXEC1` | A | `c0vsqf8a` |
| `D-EXEC-RELAUNCH1` | A | `c0vsqf8a` |
| `D-EXEC-TIERUP1` | A | `c0vsqf8a` |
| `D-EXEC3` | A | `c0vsqf8a` |
| `D-EXPORT-TARGET1` | A | `c0b4rnem` |
| `D-EXTEND-ARCH1` | A | `c0y4zfcp` |
| `D-FACT-MARKER1` | A | `c03pi177` |
| `D-FAULT-REACH1` | A | `c0nqr80d` |
| `D-FENCE1` | B | `c0oev2ib` |
| `D-FENCE2` | A | `c0w6dky2` |
| `D-FFI-AUDIT1` | A | `c0rkebo4` |
| `D-FFI-BINDER1` | A | `c08rdp62` |
| `D-FFI-CINPUT1` | A | `c08rdp62` |
| `D-FFI-CMAP1` | A | `c08rdp62` |
| `D-FFI-COMPTIME2` | A | `c0rkebo4` |
| `D-FFI-CONCUR1` | A | `c0rkebo4` |
| `D-FFI-EFFECTS1` | A | `c0oev2ib` |
| `D-FFI-EXPERT1` | A | `c0rkebo4` |
| `D-FFI-EXPORT3` | A | `c0rkebo4` |
| `D-FFI-FACTS1` | A | `c0rkebo4` |
| `D-FFI-LANG1` | A | `c0rkebo4` |
| `D-FFI-ONE1` | A | `c003mq4e` |
| `D-FFI-PLACE1` | A | `c0rkebo4` |
| `D-FFI-PRIMS1` | A | `c0rkebo4` |
| `D-FFI-PRIMS2` | A | `c0rkebo4` |
| `D-FFI-RUST1` | A | `c0aq16tk` |
| `D-FFI-RUSTIMPORT1` | A | `c08rdp62` |
| `D-FFI-TOOLS1` | A | `c0rkebo4` |
| `D-FFI-VOUCH1` | A | `c08rdp62` |
| `D-FIELD-DROP-ORDER1` | A | `c0a4g5k6` |
| `D-FIELD-READONLY1` | A | `c08tik7v` |
| `D-FIXED-WRAP1` | A | `c08s0ppt` |
| `D-FLOAT-INT1` | A | `c0w1wcfc` |
| `D-FNVAL-WRITE1` | A | `c0grmd0j` |
| `D-FOREIGN-TEACH1` | B | `c0t2t8gq` |
| `D-FRAME-ACCENT1` | A | `c0l39twq` |
| `D-FRAME-STYLE1` | A | `c0l39twq` |
| `D-FRAME-THEME1` | A | `c0l39twq` |
| `D-FRAME-TITLE1` | C | `c0l39twq` |
| `D-FS-SYNC1` | A | `c0g93joj` |
| `D-GAME-ASSET1` | A | `c9q0534j` |
| `D-GAME-BACKEND1` | A | `c9q0534j` |
| `D-GAME-BUDGET1` | A | `c9q0534j` |
| `D-GAME-ECS1` | B | `c9q0534j` |
| `D-GAME-ENTITY1` | A | `c9q0534j` |
| `D-GAME-INPUT1` | A | `c9q0534j` |
| `D-GAME-PLATFORM1` | A | `c0776o2m` |
| `D-GAME-REPLAY1` | A | `c9q0534j` |
| `D-GAME-SCREENS1` | A | `c9q0534j` |
| `D-GENERATED-STORAGE2` | B | `c04l6p7a` |
| `D-GPU-COMPUTE-LAUNCH1` | A | `c0za6zza` |
| `D-GPU-F32-STORAGE1` | A | `c0za6zza` |
| `D-GPU-INDEXED-RESOURCE1` | A | `c0za6zza` |
| `D-GPU-SHADER-SURFACE1` | B | `c0ce571w` |
| `D-GPU-UI1` | A | `c0u5tm84` |
| `D-GROUP-JUMP1` | A | `c0aularf` |
| `D-GUARD-LINT1` | A | `c06he0ee` |
| `D-HAS-VERB1` | A | `c0q38sm2` |
| `D-HOOK-LIFECYCLE1` | A | `c0yfcz0w` |
| `D-HOOK-ONE1` | A | `c0yfcz0w` |
| `D-HOOK-RUNTIME1` | A | `c0yfcz0w` |
| `D-HOOK-STAGES1` | A | `c0yfcz0w` |
| `D-HOST-CAPS1` | A | `c0aocd58` |
| `D-HOST-FACTS-VIEW1` | A | `c0qbikgx` |
| `D-HOST-LEAF1` | E | `c0w1wcfc` |
| `D-HOST-NONCE1` | A | `c0mf9ybj` |
| `D-HOTSTATE1` | A | `c0tgtjtu` |
| `D-HTTP-BODY1` | A | `c0tdf1ct` |
| `D-HTTP-BYTES-FORM1` | A | `c0f8tyz3` |
| `D-HTTP-DATE1` | A | `c04es5yq` |
| `D-HTTP-HEADER-BAD1` | A | `c047t3lg` |
| `D-HTTP-REQMEM1` | A | `c04es5yq` |
| `D-I18N1` | A | `c0u5tm84` |
| `D-IDENT-CHARS1` | A | `c0441rvj` |
| `D-IFHOLE1` | A | `c0p39lw2` |
| `D-IMAGE-ENCODE1` | A | `c0q6gm05` |
| `D-IMAGE-PACK1` | A | `c08r6ogl` |
| `D-IMPL-COND1` | A | `c0oev2ib` |
| `D-INDEX-COMPOUND1` | A | `c0r02x8n` |
| `D-INFER-LEVEL1` | A | `c0q38sm2` |
| `D-INFER-LINEAR1` | A | `c00sxc6r` |
| `D-INFER-RULE1` | A | `c0r2eell` |
| `D-INFRA1` | A | `c01ruyp3` |
| `D-INSPECT1` | A | `c0oev2ib` |
| `D-INT128-1` | B | `c066lqhv` |
| `D-INVALIDATE1` | A | `c0tgtjtu` |
| `D-ITER-BORROW1` | A | `c0m83e3n` |
| `D-ITER-COLLECT1` | A | `c02vmcbl` |
| `D-ITER-FUSED1` | A | `c0m83e3n` |
| `D-ITER-SELECTION1` | A | `c0u913de` |
| `D-ITER-SIZE1` | A | `c0m83e3n` |
| `D-JAI-BUILDOPT1` | A | `c0acg7c2` |
| `D-JAI-CODE1` | A | `c0jlyc69` |
| `D-JAI-COMPTIME1` | A | `c06y0cef` |
| `D-JAI-CONFIG1` | A | `c0otj2s1` |
| `D-JAI-CONTEXT1` | A | `c0dhc7rh` |
| `D-JAI-DEFER1` | A | `c0th2wgp` |
| `D-JAI-EVENTS1` | A | `c0gmf0y4` |
| `D-JAI-EXPERT1` | A | `c04pd50v` |
| `D-JAI-GENERIC1` | F | `c0ygtwb9` |
| `D-JAI-LAYOUT1` | A | `c09uai16` |
| `D-JAI-SITE1` | A | `c0dvyqnu` |
| `D-JAI-SMALL1` | A | `c0qrom2s` |
| `D-JET-EXPLAIN-EFFECTS1` | A | `c0ihjl6a` |
| `D-JET-HOME1` | A | `c0ake1k7` |
| `D-JET-RUN-REMOTE1` | A | `c0ihjl6a` |
| `D-JETPACK-SERVICE1` | A | `c09ok528` |
| `D-JOBS1` | A | `c0dv8dlk` |
| `D-JOS-APPMODULE1` | B | `c013gf7s` |
| `D-JOS-APPSTORE1` | D | `c0qqwe62` |
| `D-JOS-BACKUP1` | C | `c0i0ho3h` |
| `D-JOS-BOOTKERNEL2` | B | `c0cc6n6t` |
| `D-JOS-CONTAINER1` | A | `c0ppv63p` |
| `D-JOS-DISK1` | A | `c0txfavt` |
| `D-JOS-ETCMANAGE1` | A | `c039kz2t` |
| `D-JOS-FLATPAK1` | A | `c04du0jb` |
| `D-JOS-FLEETHEALTH1` | A | `c0q1ctbc` |
| `D-JOS-FLEETPRIV1` | A | `c0fdw5bn` |
| `D-JOS-FLEETROLLOUT1` | A | `c0nlrm12` |
| `D-JOS-FLEETTARGET1` | A | `c0nlrm12` |
| `D-JOS-HARDWARE1` | A | `c0rvu7rz` |
| `D-JOS-IMAGEFORMAT2` | A | `c0qs8j6u` |
| `D-JOS-INSTALLTRUST1` | A | `c0kwxkks` |
| `D-JOS-KERNELTUNE1` | A | `c05hqpe6` |
| `D-JOS-LIFECYCLE1` | A | `c0svh6c4` |
| `D-JOS-MIGRATIONVERB1` | A | `c0j57gh4` |
| `D-JOS-NETWORK1` | B | `c0pfsrnc` |
| `D-JOS-OPTIONSVERB1` | B | `c0om2gxe` |
| `D-JOS-PRIORITY-SURFACE2` | A | `c0by6tvm` |
| `D-JOS-PROVENANCE1` | A | `c0bzkfdl` |
| `D-JOS-SERVICELOG1` | A | `c0uzefny` |
| `D-JOS-STUDIO-LAUNCH1` | A | `c6q02qhw` |
| `D-JOS-STUDIO-PROOFGATE1` | B | `c6q02qhw` |
| `D-JOS-STUDIO-PROTOCOL1` | C | `c6q02qhw` |
| `D-JOS-STUDIO-STATE1` | A | `c6q02qhw` |
| `D-JOS-STUDIO-VIEW1` | A | `c6q02qhw` |
| `D-JOS-TAKEOVER1` | A | `c0dxl32d` |
| `D-JOS-THEME1` | A | `c0254elb` |
| `D-JOS-USERREMOVAL1` | A | `c06lehoq` |
| `D-JPK-EXECLEASE1` | A | `c0t4root` |
| `D-JPK-IMAGEFROM1` | A | `c04l6p7a` |
| `D-JPK-LEGACY1` | A | `c0nux77t` |
| `D-JPK-SERVICEPROBE1` | A | `c04l6p7a` |
| `D-KEY-TRAITS1` | A | `c0eo2mnm` |
| `D-LADDER-LAW1` | A | `c0qz3x03` |
| `D-LAMBDA-SHAPE1` | C | `c0rqt0kq` |
| `D-LAMBDA-STORED1` | A | `c0rqt0kq` |
| `D-LANES1` | A | `c0x2k4me` |
| `D-LANG-MIGRATE1` | A | `c0oev2ib` |
| `D-LAYOUT-SHOW1` | B | `c08idy63` |
| `D-LAYOUT2` | A | `c0u5tm84` |
| `D-LEARN-WEB1` | A | `c0a4r88y` |
| `D-LINK-ITEM1` | A | `c00rqc09` |
| `D-LINK-MODEL1` | A | `c0ba141x` |
| `D-LINK-SIBLING1` | A | `c00rqc09` |
| `D-LINK-STEP1` | A | `c0gmf0y4` |
| `D-LIST-PLUS1` | A | `c0q38sm2` |
| `D-LIST-RETAIN1` | A | `c04y8s7r` |
| `D-LIT-ADAPT1` | A | `c0oev2ib` |
| `D-LOCKFILE1` | A | `c0etvk8s` |
| `D-LOG-SPAN-SCOPE1` | A | `c0x5guom` |
| `D-LOOSE-GROW1` | A | `c0cwk90x` |
| `D-LSP-BUILDSAVE1` | A | `c09ok528` |
| `D-LSP-SESSION1` | A | `c09ok528` |
| `D-MACHINE1` | A | `c06he0ee` |
| `D-MANIFEST-ONE1` | A | `c05i2uiq` |
| `D-MAP-SLOT1` | A | `c00rqc09` |
| `D-MAPLIT-DUP1` | A | `c012s7jk` |
| `D-MAPSLOT-WINDOW1` | A | `c0r02x8n` |
| `D-MARKER-CALL1` | A | `c02m1p02` |
| `D-MARKER-DECL1` | A | `c0bs5inj` |
| `D-MARKER-DIAG1` | A | `c03pi177` |
| `D-MARKER-EXPAND1` | A | `c03pi177` |
| `D-MARKER-INBODY1` | A | `c03pi177` |
| `D-MARKER-LADDER1` | A | `c03pi177` |
| `D-MARKER-REFLECT1` | A | `c03pi177` |
| `D-MARKER-TARGETS1` | A | `c03pi177` |
| `D-MARKER-USES1` | A | `c03pi177` |
| `D-MARKUP1` | A | `c0q38sm2` |
| `D-MATH-BESSEL1` | A | `c028lxdd` |
| `D-MATH-BITS1` | A | `c0sg79an` |
| `D-MATH-NARROW1` | A | `c028lxdd` |
| `D-MEM-WIPE1` | A | `c011piog` |
| `D-MEMBER-LIVE1` | A | `c0eve9h3` |
| `D-MEMBER-NAMESPACE1` | A | `c00hgc5h` |
| `D-MEMREF-EXCL1` | A | `c0tgtjtu` |
| `D-MEMREF-LIFE1` | A | `c0tgtjtu` |
| `D-MEMREF-TASK1` | A | `c0tgtjtu` |
| `D-MEMREF1` | A | `c0tgtjtu` |
| `D-META-COMPILER1` | A | `c0jlyc69` |
| `D-META-CONTROL2` | A | `c0yfcz0w` |
| `D-META-CROSSPKG1` | A | `c04pd50v` |
| `D-META-HASH1` | A | `c0699zei` |
| `D-META-HASH2` | A | `c02m1p02` |
| `D-META-HOLD1` | A | `c04pd50v` |
| `D-META-LADDER1` | A | `c02m1p02` |
| `D-META-OPTIN2` | A | `c02m1p02` |
| `D-META-PARAMS1` | A | `c03pi177` |
| `D-META-PHASE1` | A | `c0yfcz0w` |
| `D-META-PUBLISH2` | A | `c0yfcz0w` |
| `D-META-RECONCILE1` | A | `c0yfcz0w` |
| `D-META-REFLECT2` | A | `c0yfcz0w` |
| `D-META-REG2` | A | `c0699zei` |
| `D-META-ROOT3` | A | `c0w6dky2` |
| `D-META-SPELL1` | A | `c0699zei` |
| `D-META-STAGING1` | A | `c02m1p02` |
| `D-METHOD-FOOTPRINT1` | A | `c00rqc09` |
| `D-MOBILE-UNDEFER1` | B | `c0u5tm84` |
| `D-MODULE-BUILD1` | A | `c0oev2ib` |
| `D-MODULE-VAR1` | A | `c0oev2ib` |
| `D-MOVE-SIGIL1` | A | `c0ofw8u4` |
| `D-MUT-NEVER1` | A | `c01vsb2c` |
| `D-NAME-SPLICE1` | B | `c0w6dky2` |
| `D-NATIVE-GAPS1` | A | `c086hhzb` |
| `D-NATIVE-PROCESS1` | C | `c0yp2785` |
| `D-NATIVE-UDP1` | A | `c0quz0xg` |
| `D-NATIVE-UIHOST1` | A | `c0lc8o01` |
| `D-NATIVEUI-ANDROID1` | C | `c0wqwqaq` |
| `D-NATIVEUI-DEV1` | C | `c0wqwqaq` |
| `D-NATIVEUI3` | A | `c0wqwqaq` |
| `D-NET-HOSTREADS1` | A | `c0bbj6h3` |
| `D-NET-READINTO1` | A | `c0iuv3zr` |
| `D-NIX-FREE1` | A | `c0svneex` |
| `D-NO-WARNINGS1` | A | `c0oev2ib` |
| `D-ONE-CODECS1` | A | `c0eymgfx` |
| `D-ONE-LIFECYCLE1` | A | `c0uasubv` |
| `D-ONE-OPERATIONS1` | A | `c0l0ygs4` |
| `D-ONE-TOOLS1` | A | `c0ep844r` |
| `D-ONEAPP-MODEL1` | A | `c0u5tm84` |
| `D-ONEAPP-RENDER1` | A | `c0u5tm84` |
| `D-ONEAPP-WEBOUT1` | A | `c0u5tm84` |
| `D-OP-CALL1` | A | `c0q38sm2` |
| `D-OP-NEG1` | A | `c0q38sm2` |
| `D-OPT-LEDGER-IR1` | A | `c022g7qw` |
| `D-OPTFLAG1` | A | `c0dp5efn` |
| `D-OPTIMISTIC1` | A | `c0tgtjtu` |
| `D-ORDER-BY1` | A | `c0eo2mnm` |
| `D-OS-FLOOR1` | A | `c0fi6uj5` |
| `D-OSPATH-NATIVE1` | A | `c0zgefsg` |
| `D-OTA1` | A | `c0u5tm84` |
| `D-OUTPUT-RETURNS1` | A | `c0yncw8c` |
| `D-OWES1` | A | `c0kz2hdf` |
| `D-PACKAGE-PACKS1` | A | `c0fo37ov` |
| `D-PARA-LIMIT1` | A | `c02a1ynr` |
| `D-PARAM-CONST1` | A | `c00rqc09` |
| `D-PAT-MAP1` | A | `c0q38sm2` |
| `D-PAT-NAMED-NEST1` | A | `c0flvd7x` |
| `D-PAT-RECORD1` | A | `c0q38sm2` |
| `D-PATH-CASE1` | A | `c0itvqcw` |
| `D-PATH-CASE2` | A | `c0itvqcw` |
| `D-PERF-MEMORY1` | A | `c0x9nq8j` |
| `D-PERF-RUNCELL1` | B | `c0vsqf8a` |
| `D-PERF-RUNCELL2` | A | `c0vsqf8a` |
| `D-PERSIST-BORROW1` | A | `c07kbx9u` |
| `D-PERSIST-ONLY1` | A | `c0oev2ib` |
| `D-PIPE-FIRST1` | A | `c0oev2ib` |
| `D-PLATFORM-OVERRIDE1` | A | `c0u5tm84` |
| `D-POOL-HAS1` | A | `c0grmd0j` |
| `D-PORTABLE-WEB1` | A | `c0qbikgx` |
| `D-PORTABLE1` | A | `c0aocd58` |
| `D-PORTABLE2` | A | `c0vsqf8a` |
| `D-PRE-COMPILE1` | A | `c0ygtwb9` |
| `D-PRELUDE-MINMAX1` | A | `c0wpwmka` |
| `D-PREP-BRANCH1` | A | `c0w6dky2` |
| `D-PREP-FN1` | A | `c0w6dky2` |
| `D-PREP-LOCAL1` | A | `c07kbx9u` |
| `D-PREP-SURFACE2` | A | `c0yfcz0w` |
| `D-PRIM-BOOLSIZE1` | A | `c02y3vkg` |
| `D-PRIM-TYPEKEY1` | A | `c02y3vkg` |
| `D-PRIM-TYPEKEY2` | A | `c02y3vkg` |
| `D-PRIM-USIZE1` | A | `c02y3vkg` |
| `D-PRINTSTYLE1` | A | `c0dhc7rh` |
| `D-PRIVATE-NATIVE-CARRIER1` | A | `c0ayfc4w` |
| `D-PROCESS-EXEC1` | A | `c0ufrhm0` |
| `D-PROGRAM-FORM1` | A | `c0p4qylf` |
| `D-RANGE-BACKWARD1` | A | `c0yvgmgj` |
| `D-RAWPTR2` | A | `c0tgtjtu` |
| `D-RAY-API1` | A | `c0awastn` |
| `D-RAYLIB-DRIVER-LOAD1` | A | `c0awastn` |
| `D-REACT-REF1` | A | `c0tgtjtu` |
| `D-READ-STATE1` | A | `c04lnbtj` |
| `D-REAPI1` | A | `c0fq2ryv` |
| `D-RECEIVER-MARK1` | A | `c0meo2tr` |
| `D-RECORD-BRACE1` | A | `c0rqt0kq` |
| `D-RECORD-ORDER1` | A | `c0rqt0kq` |
| `D-REFLECT-EDIT1` | A | `c0yfcz0w` |
| `D-REFLECT-EXPANDTYPE1` | A | `c03pi177` |
| `D-REFLECT-FIELDTYPE1` | A | `c0yfcz0w` |
| `D-REFLECT-TYPEINFO1` | A | `c0w7t4qu` |
| `D-REGION-ALLOC1` | F | `c0ct4a0i` |
| `D-REGISTRY-EXAMPLE1` | A | `c0uq7n80` |
| `D-REJECT-AT1` | A | `c0wesey9` |
| `D-RELEASE-DEBUG1` | A | `c08r6ogl` |
| `D-RELEASE-RECIPE1` | A | `c03habw5` |
| `D-REPL-FAIL1` | A | `c044vq6e` |
| `D-REPL-PKG1` | A | `c0bk3yid` |
| `D-RESOURCE-LIMIT1` | A | `c0vsqf8a` |
| `D-RESULT-BRANCH1` | C | `c0oev2ib` |
| `D-RESUME1` | A | `c0tgtjtu` |
| `D-ROUTE-FILES1` | A | `c0itvqcw` |
| `D-ROUTE-FILES2` | A | `c0itvqcw` |
| `D-ROUTE-METHOD1` | A | `c0scf8mn` |
| `D-ROUTE-ONE1` | A | `c0rtxw7u` |
| `D-RT-DEFECT-REPORT1` | A | `c08r6ogl` |
| `D-RUN-DEVICE1` | A | `c0u5tm84` |
| `D-RUN-TIER1` | B | `c0a0gmpl` |
| `D-SCRIPT-DESIGNATE1` | A | `c0w8kkg9` |
| `D-SCRIPT-FAIL1` | A | `c00ys8fj` |
| `D-SCRIPT-FIND1` | A | `c00ys8fj` |
| `D-SCRIPT-ISEXEC1` | A | `c00ys8fj` |
| `D-SCRIPT-LOCAL-CLOCK1` | A | `c0qe89cl` |
| `D-SCRIPT-NAMED1` | A | `c00ys8fj` |
| `D-SCRIPT-ONELINER1` | A | `c0z3glhp` |
| `D-SCRIPT-REAPPROVE1` | A | `c0wi8ere` |
| `D-SCRIPT-REGEXLINT1` | A | `c00ys8fj` |
| `D-SCRIPT-SCRIPTDIR1` | A | `c00ys8fj` |
| `D-SCRIPT-SLOTADD1` | A | `c00ys8fj` |
| `D-SCRIPT-TEMP1` | A | `c0w8kkg9` |
| `D-SCRIPT-TOPLEVEL1` | A | `c00ys8fj` |
| `D-SECRET-CT1` | A | `c0bnp1zw` |
| `D-SECRETEDGE1` | A | `c0tgtjtu` |
| `D-SEED-ROTATE1` | A | `c03pi177` |
| `D-SELFHOST-SCOPE1` | B | `c0vthf2x` |
| `D-SERDE-ABSENT-OPTIONAL1` | A | `c0eymgfx` |
| `D-SERVER-FN1` | A | `c0u5tm84` |
| `D-SERVICE-BATCH1` | A | `c0mhdm27` |
| `D-SERVICE-KEEP1` | A | `c0mhdm27` |
| `D-SERVICE-REPLY1` | A | `c0mhdm27` |
| `D-SERVICE-WORD1` | A | `c07glrub` |
| `D-SERVICE-WORKER1` | A | `c0mhdm27` |
| `D-SESSION-ENTRY1` | C | `c09ok528` |
| `D-SESSION-MCP1` | A | `c09ok528` |
| `D-SESSION-OWNER1` | A | `c09ok528` |
| `D-SESSION-UPDATE1` | A | `c07bi8ml` |
| `D-SESSION-WIRE1` | A | `c09ok528` |
| `D-SETTING-ORDER1` | A | `c07glrub` |
| `D-SETTINGS-CTOR2` | A | `c0l5ld15` |
| `D-SH-RUN1` | A | `c0yp2785` |
| `D-SHARED-CYCLE2` | A | `c0r02x8n` |
| `D-SHARED-TYPE1` | A | `c0oev2ib` |
| `D-SIG-ARROW1` | A | `c0oev2ib` |
| `D-SITE-CALLER1` | A | `c0699zei` |
| `D-SIZE-PAYUSE1` | A | `c08r6ogl` |
| `D-SLICE-OPEN1` | A | `c0q38sm2` |
| `D-STACKBOUND1` | A | `c0tgtjtu` |
| `D-STATE-HOLDERS1` | A | `c0oev2ib` |
| `D-STDOUT-BUFFER1` | A | `c0j8dr0e` |
| `D-STR-ESCAPE1` | A | `c0m1e5o0` |
| `D-STRICT-DIAL1` | A | `c0oev2ib` |
| `D-SURFACE-BUDGET1` | A | `c0bs5inj` |
| `D-SYNC2` | A | `c0u5tm84` |
| `D-SYSSCHED1` | A | `c0tgtjtu` |
| `D-TAG-MARKER1` | A | `c03pi177` |
| `D-TAKE-REPLACE1` | A | `c01sunrb` |
| `D-TARGET-DECL1` | A | `c09kjhit` |
| `D-TARGET-ONE1` | A | `c07glrub` |
| `D-TARGET-ORDER1` | A | `c0i0wm0m` |
| `D-TASK-SLICE1` | A | `c08u6j84` |
| `D-TASK-WINDOW1` | A | `c0r02x8n` |
| `D-TCP-WRITE1` | A | `c0iuv3zr` |
| `D-TERM-COMMANDS1` | A | `c0vqsfl8` |
| `D-TERM-INCREMENTAL1` | A | `c06hvmho` |
| `D-TEST-MUTFUZZ1` | A | `c0fvnyiq` |
| `D-TEST-READS1` | A | `c0slmlyv` |
| `D-TEST-SCHEDULES1` | A | `c09f1iks` |
| `D-TEXT-COLLATE1` | A | `c0qe89cl` |
| `D-TEXT-FIXED1` | A | `c0l7lwif` |
| `D-TEXT-NAMES1` | A | `c0l7lwif` |
| `D-TEXTHEAD-HOLES1` | A | `c0y4zfcp` |
| `D-THEME2` | A | `c0u5tm84` |
| `D-THREAD-STACK1` | A | `c0ih6z1d` |
| `D-TRUST-LAUNCH1` | A | `c05efrmn` |
| `D-TRUSTPUB1` | A | `c0uq7n80` |
| `D-TUI-ANSI1` | A | `c0m1e5o0` |
| `D-UB-BOUNDARY1` | A | `c0sg79an` |
| `D-UI-WINDOW-LIFE1` | A | `c030s933` |
| `D-VERDICT-3288-1` | A | `c0k9g7u2` |
| `D-VERDICT-480-1` | Defer mobile-native platform work; current burndown focuses the Jet language and Linux support. | `c0wqwqaq` |
| `D-VIEW-SET1` | C | `c0u5tm84` |
| `D-VIS-ITEM1` | A | `c0hmglyn` |
| `D-VIS-REEXPORT1` | A | `c06m6abh` |
| `D-WASISRV1` | A | `c0i0wm0m` |
| `D-WD7-WELCOME1` | B | `c0m3ug2h` |
| `D-WEB-CEILING1` | A | `c0j6lwuh` |
| `D-WEB-IMAGE1` | A | `c0q6gm05` |
| `D-WEB-NAME1` | C | `c0vxf4u0` |
| `D-WEB-SUITE-QUOTE1` | A | `c07kbx9u` |
| `D-WIRE-ACRONYM1` | A | `c0itvqcw` |
| `D-WIRE-CASE1` | A | `c0itvqcw` |
| `D-WIRE-MARKER1` | A | `c0wcsfeo` |
| `D-WIRESKEW1` | A | `c0tgtjtu` |
| `D-WORKSPACE-CMD1` | A | `c0vzmbkk` |
| `D-WRITE-TAKE1` | A | `c0r02x8n` |
| `D-WS-ROUTE1` | A | `c0iuv3zr` |
| `D-ZERO-LEAKS1` | A | `c0mj3ijb` |
| `NEW-D-LINT-DECL1` | A | `c0fymc7l` |

<!-- END GENERATED RATIFIED INDEX -->
