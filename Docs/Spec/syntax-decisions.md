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

**D-MARKER-EXPR-PREC1=A — a marker before an expression covers its postfix
chain** *(2026-12-04, card #7011)*: `#M(args) value` marks the value with
every postfix it takes, as minus does: `#M a.b(c)[i]` is `#M (a.b(c)[i])`,
and failure marks belong to the marked value, so `#Retry(3) fetch()!` passes
each attempt's failure to the retry. Binary operators stay outside, the
fallback operators included: `#M a + b` is `(#M a) + b`, and in
`#Retry(3) fetch()! !! "none"` the fallback runs once, after the last
attempt. The marked value is the body of the wrap's `call`, so the failure-mark
rule (E0434) holds inside it, and the wrap's own failure takes a mark outside:
`(#Retry(3) fetch()!)!`.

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

### File modules and explicit imports

**D-FILE-MODULE1=A** — Each file is a module. Package discovery does not
import siblings; a relative path and a canonical filename import name the
same file. Explicit `name: module { ... }` fragments extend the same path
within one package. Dependencies expose their root and exported children.
A `b.generate` or `#code` block is a file too, with its `use` lines at its top.

**D-GLOBIMPORT2=A** — No wildcard imports. Qualify or explicitly select
members. A Tidy lint flags public names that repeat the module or package
prefix; renames require checking callers and possible collisions.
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
no `#Raw` region.

### Update literals

**D-STRUCT-UPDATE1=A — one trailing `...base`** *(ratified 2026-11-22, card
#5085)*: an update literal writes one or more changed fields or puns, then one
`, ...base` last: `Config{port: 9090, ...base}` for a struct and
`{max: 100, ...bounds}` for a record. The written fields replace the base's,
and every other stored field comes from `base`, which has the literal's exact
struct or record type and is evaluated once, before the written fields. A
computed field is worked out from the new value, so writing one stays E0339,
and `state { … }` carries over from the base. Omitted fields keep their
`priv` visibility. They move out of a base that is a temporary, ends at the
literal, or is written `...base.move()`; a base still in use is copied only
when written `...base.copy()`, as every copy is written.
`{...base}` and `Config{...base}` write no field and are E0303 (a plain copy
is `base.copy()`), as are a base written before a field, a second base, and a
base for an enum case's payload, which is always written whole.

### Writes into a missing map entry

**Bare map writes start the entry** *(ratified 2026-12-24, card #5085, question
34c A)*: `counts["apple"] += 1` starts a missing entry at 0 and
`groups["fruit"].push("apple")` starts an empty list; text, maps and sets start
empty too. Only a read of a missing entry stops, and `m.get(key) ?? start`
names a read's fallback. This replaces D-MAP-SLOT1=A, whose form
`counts[key, or: 0]` is no longer Jet (E0003, which `jet fix --all` rewrites), and
the clause of D-SCRIPT-SLOTADD1=A that refused `m[key] += value`. That
decision's list part stays: a list index out of range stops before any write.
A type with no natural empty value, such as a struct, still stops.

### Comments

**D-COMMENT-SIGIL1=A — Comments keep `//`** *(ratified as amended
2026-11-04, card #6566)*: a line comment starts with `//`, a doc comment with
`///`, and a block comment is `/* … */`, which nests, so a region that holds
other comments can always be commented out. `##` is not a comment. `//` always
starts a comment, so `7 // 2` is `7` followed by a comment; whole-number
division is `/%` (below). `//!` is not a comment form of its own: the lexer
reads it as a plain `//` comment, and the sources that wrote it write `///`,
with no teaching error. The registry rows are `COMMENT_PREFIX`,
`DOC_COMMENT_PREFIX`, `BLOCK_COMMENT_OPEN` and `BLOCK_COMMENT_CLOSE` in
`Data/Syntax/CoreSurface.jet`, and the lexer, the formatter and the tools that
scan for comments read them.

### Whole-number division

**D-FLOORDIV1=A — Floor division `/%`** *(ratified 2026-08-05, card #1431)*:
`a /% b` divides and rounds down, toward negative infinity: `7 /% 2` is 3 and
`-7 /% 2` is -4. It is the whole-number companion of `/`, which always gives
the true quotient, and it pairs with the floored `%`, so
`a == b * (a /% b) + a % b`. The in-place form is `/%=`. The registry rows are
`OP_SLASH_PERCENT` and `OP_SLASH_PERCENT_EQ` in `Data/Syntax/MathLayout.jet`.

### Test reruns

**D-TEST-SCHEDULES1=A — `#Test("name", reruns: N)`** *(ratified 2026-11-06,
card #6012)*: a unit test that starts tasks can ask to run up to N times, each
in another order of
its tasks' turns at the pause points (a task's start, a spawn or join, a
`Shared` read or edit, a channel send or receive, a `select`, or a yield). The orders are
searched depth-first; the first that fails fails the test, and its report
prints the rerun, the order number, each step with its task and line, and the
command that replays it, `jet test FILE "name" --seed N`. A test with fewer
orders than N runs each once and passes with `(all K orders)`. N is a
whole-number literal of at least 1 (E0649), and a property test takes no
`reruns:` (E0650). The run's `reruns` setting (a TestProfile's `reruns:`,
`t.reruns(n)` in `test: fn`, `--reruns <n>`, in that order) replaces N for
every test that writes `reruns:` and changes no other test. The registry row
is `TEST_RERUNS_PARAM` in `Data/Syntax/MathLayout.jet`.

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
`#Raw("reason")` scrub. D-TESTPAREN1 spells a test `#Test("name") { … }`.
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
`#Name: false` is rejected with `E0900` and a behavior-preserving fix edit
rewriting it to `#!Name`.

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

**One module declaration; a Core module is a module value** *(owner-ratified
collapse, card #7065)*: a code module, a configuration module, a foreign
(`#Import`) module, a generic module and its instance are all one module
declaration. A Core module reads as a value like any module, so
`m: math` after `use core.math` binds its `core.meta` `Module` record
(`math.name`, `math.file`); reading a module as a value is no longer an error.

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

**`copies` is not a policy** *(card #7061)*: a copy is always written, so no
policy turns that rule on. `#Policy(copies: …)`, the package
`policy: { copies: … }` key and `jet fmt --explicit-copies` are removed; the
marker form gets the ordinary `Jet.MarkerArgumentMismatch` of any labeled
`#Policy` argument (UI `policy_copies_is_not_a_scoped_policy`).

**Policy only tightens** *(card #7061)*: every policy rule combines by
tightening, so an inner rung (package, module, item, block) may make a rule
stricter than its outer rung and never looser. A source `#Policy(…)` sets only
`explicit_units`, which tightens. A rung that
would widen what its outer rung set is E0355, which names the outer rung and
the file that set it (a `.Hardened` package's
`policy.raw: .GateOnly` refuses a looser `raw: .Default` or `raw: .Allow`).

**D-ROLE-FACTS1=A — A closed kernel, and no Core constructor magic**
*(ratified 2026-12-02, card #7061)*: the checker may name only the 23 kernel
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

**D-NO-HIDDEN-COPY1=A (`D-VERDICT-7061-1`, `D-VERDICT-7061-2`) — No hidden
deep copies; explicit `.copy()` everywhere** *(ratified 2026-12-01, card
#7061)*: the compiler never duplicates a value's backing data implicitly. Every
reuse of a value is a move or a borrow, or else a written `.copy()`; the rule is
always active, superseding `D-COPIES-LINT1`'s optional lint (`D-VERDICT-7061-1`).
Ordinary values carry no reference count and copy-on-write is removed. The only
unwritten copies are bitwise transfers whose cost matches a move (small scalars,
pointers); as amended in `D-VERDICT-7061-2`, arbitrary-precision heap `Int`
reuse counts shared limbs instead of deep-copying them, and `Shared<T>` keeps
its counted handle.

**D-STRING-SLICE-NOCOW1=A — Unique-owner `String` with zero-copy borrowed
slices and builder methods** *(ratified 2026-12-04, card #7061)*: `String` drops
copy-on-write reference counting for a unique-owner 24-byte SSO layout. Slices
(`trim`, `split`, `before`, `byte_slice`) stay the single `String` type as
zero-copy borrows of their source: local reads and helpers that return a slice
stay zero-copy (sema infers the source from the argument as for `View` returns),
while keeping a slice past its source requires a written `.copy()`
(`names.push(name.copy())`). Unique `^String` exposes first-class in-place
builder methods: `String.with_capacity(n)`, `^s.push_str(text)`,
`^s.push_byte(b)`, and `^s.clear()`.

**D-FX-EMPTY1=A — Visible empty cap `#FX()`** *(ratified 2026-11-29, card
#7064)*: a zero-argument invocation of a marker with a variadic tail is written
with empty parentheses, so the pure cap is `#FX()`. A bare `#FX` is refused
(E0785) with a Safe fix that adds the parentheses, and an `#FX:` line in a body
gets the same code with a fix that moves the cap above its declaration; a cap is
written above its declaration or around a block. With the arrow row and the
package `authority:` row, these are the three effect spellings.

**D-STARTUP-MARKER1=C — `#Startup` on runtime functions** *(ratified
2026-12-16, card #6976)*: bare `#Startup` marks an entry the host or runtime
calls directly. It schedules nothing. Both fields have defaults (`order: Int{none}`
and `if_linked: [Ident]{[]}`), so empty parentheses are invalid. A positional
constant from 0 through 65535 schedules a C-exported hook, lower numbers first.
`#[Export(c), Startup(0)]` is unconditional at order zero.
`#[Export(c), Startup(4, if_linked: [time_host_root])]` names the module
storage that can keep the call when unused code is dropped. Guards require
an order. A hook must tolerate a call per linked guard. The marker can appear
in a stack but not in a named marker group. Neither form exempts writes from
the start-up safety checks.

**D-EFFECT-PARAM1=A — Effect values in call form** *(ratified 2026-11-28, card
#7064)*: a row names one value of a library effect the way a call passes it:
`-[Bucket("photos")]>` for an effect with one field and
`-[Bucket(name: "photos", size: 2)]>` for several. Scopes use the same form
(`FS.Read("assets/")`).

**D-FFI-EFFECT-NAME1=B — One `FFI` root with package language kinds**
*(ratified 2026-11-28, card #7064)*: the Prelude declares one `FFI` root, a kind
of `Raw`; a binding package declares its language as its own kind of `FFI`
(`c.FFI`, `python.FFI`). `!Raw` refuses foreign calls; `FFI` stays
grantable, and `FFI("<lib>")` scopes a grant to one library.

**D-AMBIENT-SET1=B — Ambient effects are `Mem.Alloc` and `Panic`** *(ratified
2026-11-28, card #7064)*: every function may allocate and panic without a
row entry or grant. A deny-only entry written in a package's `allow` list is
refused with a checked deletion fix; it is never turned into a denial or
silently dropped.

**D-STATE-EFFECT1=A — `State.Read` and `State.Replace`** *(ratified
2026-11-28, card #7064)*: reading a module global reaches `State.Read`;
changing one, or a cell that may be one, reaches `State.Replace`; `State`
covers both. They need no grant and appear in rows, ceilings and denials, so
a `-[]>` function that reads a global is E0740 naming `State.Read`.

**D-CONTEXT-READ2=A — `Context.Read`** *(ratified 2026-11-28, card #7064)*:
an explicit source read of the task context (`context.<field>`,
`context.get(key)`) reaches `Context.Read` on every tier. It needs no grant;
context-aware `#Memo` keying stays.

**D-MODULE-COMPTIME-PARAM1=A — One comptime parameter list for generic modules**
*(ratified 2026-12-07, card #7065)*: a generic module takes one `<…>` comptime
parameter list with no extra keyword and no casing rule,
`cache: module<K: Hash, capacity: Int>`, applied as `cache<Int, 64>` with a
comparison inside an argument parenthesized (`keyed<(1 < 2)>`). What follows
`:` gives each parameter's kind: no annotation is an unbounded type or module
parameter, a Tier-0 value type (`Bool`, `Int`, `Char`, `String`, or a fieldless
enum) is a build-time value parameter, a declared trait or `[Traits]` bound
list is a bounded type or module parameter, and any other annotation is E0856.

### The `#Task` marker

`#Task expr`, `#Task { … }` and `#Task ^^name { … }` each start one task
and return its handle. `task` is an ordinary name. Joining branches always
takes a mode: `#Task(.All)`, `#Task(.Race)` or `#Task(.Any)`.
`#Task(.Group) { … }` opens a group, optionally taking `limit:` and `stack:`
after the mode. A bare spawn joins the innermost lexical group, or the
function's `Group` parameter when there is no lexical group. Name a group
to pass it to a helper or select it explicitly with `#Task(group: g)`.

### Terminal IO and truthful progress

`core.term` provides truthful progress reporting over one shared stderr
renderer:

- `progress(items, description, template)` wraps a `List` or `Iter` in a lazy
  iterator that counts actual pulls without clamping or fabricating counts.
- `ProgressTask` and `ProgressStatus` (`Running`, `Finished`, `Failed`,
  `Canceled`) represent explicit task progress with `increment`, `set_total`,
  `set_unknown_total`, `set_label`, `set_column`, `set_transient`, `child`,
  `finish`, `fail`, and `cancel`.
- Scoped helpers `progress_task`, `progress_each`, and `progress_bytes` (unit
  `"B"`, counting each buffer's byte length only after its callback succeeds)
  settle `.Finished` on `Ok`, `.Failed` on `Err`, and `.Canceled` via `#Defer`
  if unwound while still running, never fabricating remaining counts or
  clamping over-counts to `total`.
- Templates substitute `{{description}}`, `{{unit}}`, `{{percent}}`,
  `{{count}}`, `{{total}}`, `{{elapsed}}`, `{{remaining}}`, `{{rate}}`, and
  any custom columns set via `set_column`. On a terminal stderr, updates redraw
  in place and close once with a newline (or clear in place with `\u{1b}[2K`
  when transient); off a terminal each update is its own line; `NO_COLOR`
  strips ANSI styling, `FORCE_COLOR` keeps it, and `JET_MACHINE_OUTPUT=1`
  suppresses progress output.

**D-UNSAFE-SCOPE1=A — `Raw` duty, `#Raw` scrubber, and foreign-ABI vouches**:
raw operations require a `-[Raw]>` effect row on the function or an explicit
`#Raw("reason") { … }` block. The `-[Raw]>` row propagates raw duty across
callers as a deny-only effect (`-[!Raw]>`, `authority: { deny: [Raw] }`,
`--deny Raw`), while `#Raw("reason") { … }` scrubs the duty inside its lexical
region after the author states the invariant. Function-site `#Raw` is accepted
only as a foreign-ABI vouch paired with `#Import(lang)` or `#FFI(lang)`;
writing `#Raw` on a regular Jet function is E3115. Closures, lambdas, and
spawned tasks never inherit a surrounding `#Raw` scrubber. Package
policy uses `policy.raw` with `.GateOnly` and `.Forbid`.

**D-ESCAPE-REASONS1=A — Mandatory non-blank escape reasons and empty recovery**:
the seven escape hatches (`#Impure("…")`, `#Allow(…, "…")`, `#Raw("…")`,
`.drop("…")`, `#Waive(…, "…")`, `#Nondeterministic("…")`, and
`#Scrub(Tag, "…")`) require a non-blank string literal reason. Missing or
whitespace-only reasons emit Tidy lints `L3102`–`L3108` (`Jet.ImpureReason`,
`Jet.AllowReason`, `Jet.RawReason`, `Jet.DropReason`, `Jet.WaiveReason`,
`Jet.NondeterministicReason`, `Jet.ScrubReason`): `jet run` and `jet test`
succeed while printing the warnings, `jet check` and `jet build` fail, and
`#Allow` refuses to silence any of the seven reason lints with E0355. An empty
recovery block (`!! {}` or `!! { _: err }`) is a compile error (`E0459`,
`Jet.EmptyRecoveryBlock`); explicit discard uses `.drop("reason")`.

**D-UNDO-GROUP1=A — `#UndoGroup`, and `#Compensate` for foreign calls**:
`#UndoGroup("label") { … }` (`core.undo`) makes every `History` change inside
the marked code one labeled undo step. Nested groups merge into the outermost,
and a failed block takes back its own changes. The marker on a foreign binding
that names its reversing function is `#Compensate(inverse)`; it was `#Undo`.

**D-MODVAR-FNTYPE1=A — Module-global `State` arguments and `touches_unknown`**:
`State.Read(x)` and `State.Replace(x)` accept only module-level variables;
passing a local, parameter, field, or non-variable is E0788
(`Jet.StateArgumentNotModuleVariable`). Function types and trait objects carry
their `State` row honestly, and when an indirect call cannot name its exact
module globals, `jet inspect rights --json` and `jet doc` surface
`touches_unknown` so callers see that unknown module state may be touched.

### Typed package settings

A package declares a setting with the ordinary typed default syntax, such
as `tls: Bool{true}`. A build profile supplies `tls: false`, and the command
line uses `--set tls=false`. See [package settings](Reference/packages-and-builds.md)
for the allowed values and how the build selects a writer.

## Enforcement

`Tests/Guards/decisions.jet` keeps decision IDs out of Compiler, Core and
Jetpack source, which states each rule itself.

## Ratified decision index

Generated from Tower by `jet Tools/Agent/DecisionIndex.jet` (never hand-edited):

<!-- BEGIN GENERATED RATIFIED INDEX -->

Generated by `Tools/Agent/DecisionIndex.jet` from the Tower store: 321 ratified decisions.
Do not hand-edit these rows. The decision lives in Tower; this is a lookup so that reading this
spec is enough to know the law. Sections above carry the teaching prose for decisions that changed
user-typeable syntax; a row here with no prose above it is still binding.

| Decision | Outcome | Card |
| --- | --- | --- |
| `D-6858-CRITERIA1` | A | `c0gbe4aj` |
| `D-ACCEL-LIB1` | A | `c084tcrl` |
| `D-ADAPTIVE-TIER1` | B | `c0nxupyn` |
| `D-ADOPT-CC1` | B | `c0wxdq1k` |
| `D-ADOPT-CCSPELL1` | A | `c0wxdq1k` |
| `D-ADOPT-TIER1` | A | `c0rfs1zh` |
| `D-ALLOC-FAIL1` | C | `c0ct4a0i` |
| `D-ALLOC-SITE1` | A | `c0ct4a0i` |
| `D-ALLOC-TRAIT1` | A | `c0ct4a0i` |
| `D-AMBIENT-SET1` | B | `c0mvk3ul` |
| `D-API-COMPOSE1` | A | `c0ov7lce` |
| `D-APP-ID1` | A | `c0m0czk2` |
| `D-ASSET-HANDLE1` | A | `c0m16kro` |
| `D-ASSOC-PROJECTION1` | A | `c00zrgpr` |
| `D-AUTOPIN1` | A | `c0tgtjtu` |
| `D-BOUNDARY-JOBS1` | A | `c0xdphrk` |
| `D-BOUNDARY-NAME1` | A | `c0xdphrk` |
| `D-BOUNDARY-TOOL1` | A | `c0xdphrk` |
| `D-BOUNDARY-TRAIT1` | A | `c0xdphrk` |
| `D-BUILD-IMPLEMENTATION1` | A | `c0g5cadm` |
| `D-BUILD-PROGRESS1` | A | `c0g5cadm` |
| `D-BUILD-TIER1` | A | `c0a0gmpl` |
| `D-BUILD-WATCH1` | A | `c0g5cadm` |
| `D-BYTE-TRAITS2` | A | `c0ssy5wy` |
| `D-BYTESLICE-UTF81` | A | `c0mre4fl` |
| `D-C-CAP-UNSAFE1` | A | `c0zvan7c` |
| `D-C7-COLLECTION1` | A | `c0tgtjtu` |
| `D-CALLSITE-RULE-OUTPUT1` | A | `c0y1077q` |
| `D-CASE-LAW1` | A | `c0itvqcw` |
| `D-CASE-LAW3` | C | `c0itvqcw` |
| `D-CELL-LOCAL1` | A | `c0mvk3ul` |
| `D-CHANNEL-METHODS1` | A | `c0s1y48e` |
| `D-CHECK-DEPTH1` | C | `c011piog` |
| `D-CIMPORT1` | A | `c003mq4e` |
| `D-CLASSIFIED-SINKS1` | A | `c08o25e8` |
| `D-CLI-ALIAS1` | A | `c0wcsfeo` |
| `D-CLOCK-READ1` | A | `c09pfvak` |
| `D-CODABLE-CLASH1` | A | `c0pdkpef` |
| `D-CODABLE-ENUM-SPELL1` | A | `c0pdkpef` |
| `D-CODEC-ENDSTATE1` | A | `c0brgvda` |
| `D-CODEC-OUTPUT-BUDGET1` | A | `c0pdkpef` |
| `D-COLUMNS1` | A | `c031o59x` |
| `D-COMPUTE-TENSOR-STORE1` | A | `c06lvend` |
| `D-CONSTTIME-HOME1` | B | `c0im9zg7` |
| `D-CONTEXT-CALLBACK1` | A | `c0dhc7rh` |
| `D-CONTEXT-CB1` | A | `c0dhc7rh` |
| `D-CONTEXT-EFFECT1` | F | `c0dhc7rh` |
| `D-CONTEXT-READ2` | A | `c0mvk3ul` |
| `D-CONTEXT-THREAD1` | A | `c0dhc7rh` |
| `D-CONTEXT1` | A | `c0dhc7rh` |
| `D-COPIES-LINT1` | A | `c000ls9h` |
| `D-COPIES-POLICY1` | A | `c0tgtjtu` |
| `D-CORE-CODECSTREAM1` | A | `c0lt9o2a` |
| `D-CORE-DELREBOOT1` | A | `c0iiv9ft` |
| `D-CORE-FILE-ADAPTERS1` | A | `c0ssy5wy` |
| `D-CORE-FILEDIR1` | A | `c0iiv9ft` |
| `D-CORE-FILEERROR1` | A | `c0iiv9ft` |
| `D-CORE-FILELOCK1` | A | `c0iiv9ft` |
| `D-CORE-FILEOPEN1` | A | `c0iiv9ft` |
| `D-CORE-FILERENAME1` | A | `c0iiv9ft` |
| `D-CORE-FILESTAT1` | A | `c0iiv9ft` |
| `D-CORE-FILEXATTR1` | A | `c0iiv9ft` |
| `D-CORE-HANDLEFD1` | A | `c0iiv9ft` |
| `D-CORE-JSONLIMIT1` | A | `c0hrslld` |
| `D-CORE-MODELDESC1` | D | `c0hrslld` |
| `D-CORE-PLUGINLIMITS1` | A | `c0hrslld` |
| `D-CORE-PLUGINPATH1` | A | `c0hrslld` |
| `D-CORE-PRIVATE-SEAM1` | A | `c0r8y1nt` |
| `D-CORE-PROCBYTES1` | A | `c0ufrhm0` |
| `D-CORE-PROCFILE1` | A | `c0ufrhm0` |
| `D-CORE-PROCGROUP1` | A | `c0ufrhm0` |
| `D-CORE-PROCIDENT1` | A | `c0ufrhm0` |
| `D-CORE-PROCINHERIT1` | A | `c0ufrhm0` |
| `D-CORE-PROCREPLACE1` | A | `c0ufrhm0` |
| `D-CORE-PROCSIGNAL1` | A | `c0ufrhm0` |
| `D-CORE-TARSTREAM1` | A | `c0lt9o2a` |
| `D-CORE-TERMRAW1` | A | `c0hrslld` |
| `D-CORE-TERMSTDIN1` | A | `c0hrslld` |
| `D-CORE-ZSTDSOURCE1` | A | `c0lt9o2a` |
| `D-CPU-DISPATCH1` | A | `c0l389gj` |
| `D-CRYPTO-EXPERT-GATE1` | A | `c07py9jv` |
| `D-CSRC-IMPORT1` | A | `c064zxf4` |
| `D-DATA-CAUSE-NAME1` | A | `c01qas6i` |
| `D-DATA-FRAME1` | A | `c0kdgbf8` |
| `D-DB-TABLE1` | A | `c0429qak` |
| `D-DBPOLICY-CHECK1` | A | `c0h5ad4r` |
| `D-DEADLINE-TIGHTEN1` | A | `c0odknr4` |
| `D-DENY-COST1` | A | `c0tgtjtu` |
| `D-DEPS-ENV1` | A | `c0wlxl44` |
| `D-DEVSERVER1` | A | `c0c209zc` |
| `D-DIR-LOCK1` | A | `c0iiv9ft` |
| `D-DIR-READ1` | A | `c0m16kro` |
| `D-DIR-SPELLING1` | A | `c0m16kro` |
| `D-DISJOINT-WRITE1` | A | `c0fyhb2p` |
| `D-DOT-STATIC1` | A | `c000ls9h` |
| `D-DOUBLE-BUFFER1` | A | `c0r8fk73` |
| `D-DYNDATA-ROLE1` | A | `c000ls9h` |
| `D-EDPOINT-ORPHAN1` | A | `c0sttk1s` |
| `D-EFFECT-NAME1` | A | `c0on1be8` |
| `D-EFFECT-PARAM1` | A | `c0mvk3ul` |
| `D-EFFECT-TRAIT1` | A | `c0on1be8` |
| `D-ENUM-BACKING1` | A | `c0vow6jh` |
| `D-ERR-TRANSIENT-MARK1` | A | `c0odknr4` |
| `D-ESCAPE-REASONS1` | A | `c0mre4fl` |
| `D-EVENT-MODULE1` | B | `c0mvk3ul` |
| `D-EVIDENCE-CLAIMS1` | A | `c0ycgz3f` |
| `D-EVIDENCE-LAW1` | A | `c0ycgz3f` |
| `D-EVIDENCE-TIER1` | A | `c0ycgz3f` |
| `D-EXEC-CONTEXT1` | A | `c09pfvak` |
| `D-EXIT-TASKS1` | A | `c0q4s6en` |
| `D-EXPORT-TARGET1` | A | `c0b4rnem` |
| `D-FAULT-REACH1` | A | `c0nqr80d` |
| `D-FFI-BINDER1` | A | `c08rdp62` |
| `D-FFI-BRIDGE-SCOPE1` | A | `c0im9zg7` |
| `D-FFI-CINPUT1` | A | `c08rdp62` |
| `D-FFI-CMAP1` | A | `c08rdp62` |
| `D-FFI-EFFECT-NAME1` | B | `c0mvk3ul` |
| `D-FFI-FIRSTPARTY1` | B | `c0im9zg7` |
| `D-FFI-ONE1` | A | `c003mq4e` |
| `D-FFI-RUSTIMPORT1` | A | `c08rdp62` |
| `D-FFI-VOUCH1` | A | `c08rdp62` |
| `D-FIELDPATH-COERCE1` | A | `c0trylxd` |
| `D-FIELDPATH-OPTIONAL1` | A | `c0trylxd` |
| `D-FILES-READDIR-ERRORS1` | A | `c0iiv9ft` |
| `D-FILES-SET-MTIME1` | A | `c0iiv9ft` |
| `D-FILEWRITER-CLOSE1` | A | `c0mre4fl` |
| `D-FLASH-EPOCH1` | A | `c0hzex6k` |
| `D-FMT-DECIMAL-TIES1` | A | `c0r8ohhq` |
| `D-FMT-METHODS1` | A | `c0r8ohhq` |
| `D-FMT-SIMPLIFY2` | A | `c0gbe4aj` |
| `D-FNVAL-WRITE1` | A | `c0grmd0j` |
| `D-FOREIGN-BRIDGE1` | A | `c0im9zg7` |
| `D-FOREIGN-TEACH1` | B | `c0t2t8gq` |
| `D-FRAME-ACCENT1` | A | `c0l39twq` |
| `D-FRAME-STYLE1` | A | `c0l39twq` |
| `D-FRAME-THEME1` | A | `c0l39twq` |
| `D-FRAME-TITLE1` | C | `c0l39twq` |
| `D-FX-BLOCK-MEM1` | A | `c05efrmn` |
| `D-FX-EMPTY1` | A | `c0mvk3ul` |
| `D-GATE-RANGE1` | A | `c0oe96sn` |
| `D-GAUNTLET-COLD1` | A | `c0i42rgw` |
| `D-GPU-COMPUTE-LAUNCH1` | A | `c0za6zza` |
| `D-GPU-F32-STORAGE1` | A | `c0za6zza` |
| `D-GPU-INDEXED-RESOURCE1` | A | `c0za6zza` |
| `D-GPU-SHADER-SURFACE1` | B | `c0ce571w` |
| `D-GUARD-ESCAPE1` | A | `c0mvk3ul` |
| `D-HOST-CAPS1` | A | `c0aocd58` |
| `D-HOTSTATE1` | A | `c0tgtjtu` |
| `D-HTTP-BODY1` | A | `c0tdf1ct` |
| `D-HTTP-HANDLER-ENTRY1` | A | `c0y7zq8s` |
| `D-HW-DMA1` | A | `c09brw5t` |
| `D-IMAGE-ENCODE1` | A | `c0q6gm05` |
| `D-INFER-LINEAR1` | A | `c00sxc6r` |
| `D-INFRA1` | A | `c01ruyp3` |
| `D-INLINE-ALWAYS1` | A | `c0mre4fl` |
| `D-INTERRUPT-REFUSAL1` | A | `c09pfvak` |
| `D-INVALIDATE1` | A | `c0tgtjtu` |
| `D-JAI-BUILDOPT1` | A | `c0acg7c2` |
| `D-JAI-CONFIG1` | A | `c0otj2s1` |
| `D-JAI-CONTEXT1` | A | `c0dhc7rh` |
| `D-JET-HOME1` | A | `c0ake1k7` |
| `D-JOB-CACHE1` | A | `c0wf4a3e` |
| `D-JPK-EXECLEASE1` | A | `c0t4root` |
| `D-JSON-READER-NUMBERS1` | A | `c0pdkpef` |
| `D-JSON-STRINGIFY1` | A | `c0zutf08` |
| `D-KEYPATH-CONTRACT1` | A | `c0trylxd` |
| `D-LANES1` | A | `c0x2k4me` |
| `D-LEAK-FREEDOM1` | A | `c0q4s6en` |
| `D-LEAK-GATE1` | A | `c0q4s6en` |
| `D-LEARN-WEB1` | A | `c0a4r88y` |
| `D-LICENSE-VALUES1` | A | `c08o25e8` |
| `D-LINT-WARNING-TIER1` | A | `c0gbe4aj` |
| `D-LINUX-MIN-KERNEL1` | A | `c0wz8yaf` |
| `D-LIST-RETAIN1` | A | `c04y8s7r` |
| `D-LIVE-SOURCE-CONTRACT1` | A | `c0y1077q` |
| `D-LOCALE-API1` | C | `c0r8ohhq` |
| `D-LOCKFILE1` | A | `c0etvk8s` |
| `D-LOOSE-GROW1` | A | `c0cwk90x` |
| `D-LSP-CANCEL1` | A | `c0mbiq9g` |
| `D-LSP-HOSTDOC1` | E | `c0mbiq9g` |
| `D-LSP-HOSTFIND1` | A | `c0mbiq9g` |
| `D-LSP-TEST-HOST1` | A | `c0mbiq9g` |
| `D-MAGIC-W2-SEAMS1` | A | `c0y1077q` |
| `D-MAGIC-W3-SEAMS1` | A | `c0s1y48e` |
| `D-MAIL-PARSE1` | A | `c0qpy1t3` |
| `D-MANIFEST-ONE1` | A | `c05i2uiq` |
| `D-MARKER-EXPR-PREC1` | A | `c0odknr4` |
| `D-MEM-WIPE1` | A | `c011piog` |
| `D-MEMO-ACROSS-RUNS1` | A | `c082nifn` |
| `D-MEMREF-EXCL1` | A | `c0tgtjtu` |
| `D-MEMREF-LIFE1` | A | `c0tgtjtu` |
| `D-MEMREF-TASK1` | A | `c0tgtjtu` |
| `D-MEMREF1` | A | `c0tgtjtu` |
| `D-MIGRATION-SHAPE1` | C | `c0im9zg7` |
| `D-MODVAR-FNTYPE1` | A | `c0uxxmpm` |
| `D-NATIVEUI-ANDROID1` | C | `c0wqwqaq` |
| `D-NATIVEUI-DEV1` | C | `c0wqwqaq` |
| `D-NATIVEUI3` | A | `c0wqwqaq` |
| `D-NEW-RETURN1` | A | `c000ls9h` |
| `D-NIX-FREE1` | A | `c0svneex` |
| `D-NO-HIDDEN-COPY1` | A | `c000ls9h` |
| `D-NOTEBOOK-SHARE1` | A | `c0vtg2ov` |
| `D-OFFLINE-REQUIREMENT1` | A | `c0ozl5j4` |
| `D-OPINION-TIER1` | A | `c0mre4fl` |
| `D-OPTFLAG1` | A | `c0dp5efn` |
| `D-OPTIMISTIC1` | A | `c0tgtjtu` |
| `D-OSEDGE-PROOF1` | A | `c0wz8yaf` |
| `D-OSPATH-NATIVE1` | A | `c0zgefsg` |
| `D-OVERFLOW-BLOCK1` | A | `c000ls9h` |
| `D-PAR-FOLD1` | A | `c0mvk3ul` |
| `D-PARA-ADAPTER1` | A | `c0mvk3ul` |
| `D-PARA-LIMIT1` | A | `c02a1ynr` |
| `D-PATH-CASE1` | A | `c0itvqcw` |
| `D-PATH-CASE2` | A | `c0itvqcw` |
| `D-PATH-COMPONENTS1` | A | `c0iiv9ft` |
| `D-PLACE-DEFAULT1` | A | `c0py34oh` |
| `D-PLACE-RETURN1` | A | `c0py34oh` |
| `D-PLACE-SYNTAX1` | A | `c0py34oh` |
| `D-PLAN-LAW1` | A | `c06pkzn5` |
| `D-POOL-HAS1` | A | `c0grmd0j` |
| `D-PORTABLE1` | A | `c0aocd58` |
| `D-POSITIONAL-BOOL1` | A | `c0gbe4aj` |
| `D-PQ-TLS-SURFACE1` | A | `c0ejfsdq` |
| `D-PREDICT-JOB1` | A | `c0manzdq` |
| `D-PREDICT-PIN1` | A | `c0manzdq` |
| `D-PRELUDE-MINMAX1` | A | `c0wpwmka` |
| `D-PRINTSTYLE1` | A | `c0dhc7rh` |
| `D-PROCESS-ENV1` | A | `c0ufrhm0` |
| `D-PROCESS-EXEC1` | A | `c0ufrhm0` |
| `D-PROTOCOL-HOME1` | C | `c0im9zg7` |
| `D-PYTHON-MODE1` | A | `c0im9zg7` |
| `D-RANGE-BACKWARD1` | A | `c0yvgmgj` |
| `D-RAW-INVENTORY-UNIT1` | A | `c07py9jv` |
| `D-RAWPTR2` | A | `c0tgtjtu` |
| `D-REACT-REF1` | A | `c0tgtjtu` |
| `D-READ-PLAN-COVERAGE1` | A | `c0ozl5j4` |
| `D-REAPI1` | A | `c0fq2ryv` |
| `D-REGION-ALLOC1` | F | `c0ct4a0i` |
| `D-REGISTRY-EXAMPLE1` | A | `c0uq7n80` |
| `D-REPL-FAIL1` | A | `c044vq6e` |
| `D-REPLAY-BUNDLE1` | A | `c0fvnyiq` |
| `D-REPLAY-FAULTS1` | A | `c0fvnyiq` |
| `D-REPLAY-RAW-INPUTS1` | A | `c0fvnyiq` |
| `D-RESUME1` | A | `c0tgtjtu` |
| `D-RETAIN-BOUND1` | A | `c0q4s6en` |
| `D-RETRY-MODULE1` | B | `c0odknr4` |
| `D-REVIEW-THREE1` | A | `c0ozqnbt` |
| `D-ROLE-FACTS1` | A | `c000ls9h` |
| `D-ROUTE-FILES1` | A | `c0itvqcw` |
| `D-ROUTE-FILES2` | A | `c0itvqcw` |
| `D-RUN-TIER1` | B | `c0a0gmpl` |
| `D-SANDBOX-API1` | D | `c0dlrfkp` |
| `D-SANDBOX-ARTIFACT1` | A | `c05nw9a0` |
| `D-SANDBOX-CONFINEMENT1` | A | `c05nw9a0` |
| `D-SANDBOX-GUEST1` | A | `c05nw9a0` |
| `D-SCRIPT-DESIGNATE1` | A | `c0w8kkg9` |
| `D-SCRIPT-FAIL1` | A | `c00ys8fj` |
| `D-SCRIPT-FIND1` | A | `c00ys8fj` |
| `D-SCRIPT-HELPERS1` | A | `c00ys8fj` |
| `D-SCRIPT-ISEXEC1` | A | `c00ys8fj` |
| `D-SCRIPT-NAMED1` | A | `c00ys8fj` |
| `D-SCRIPT-REGEXLINT1` | A | `c00ys8fj` |
| `D-SCRIPT-SCRIPTDIR1` | A | `c00ys8fj` |
| `D-SCRIPT-SLOTADD1` | A | `c00ys8fj` |
| `D-SCRIPT-TEMP1` | A | `c0w8kkg9` |
| `D-SCRIPT-TOPLEVEL1` | A | `c00ys8fj` |
| `D-SECCOMP-DEFAULT1` | A | `c0wz8yaf` |
| `D-SECRETEDGE1` | A | `c0tgtjtu` |
| `D-SERVICE-AUTH-KEY1` | A | `c0sttk1s` |
| `D-SERVICE-RESTART1` | A | `c0s9rdnu` |
| `D-SETTINGS-CTOR2` | A | `c0l5ld15` |
| `D-SLOTS-LINEAGE1` | A | `c0s1y48e` |
| `D-SPEED-DATAPAR1` | A | `c031o59x` |
| `D-SPEED-LINEAR1` | A | `c031o59x` |
| `D-SPEED-NOAST1` | A | `c031o59x` |
| `D-SPEED-OSCOST1` | A | `c031o59x` |
| `D-SPEED-SIMDCHECK1` | A | `c031o59x` |
| `D-SQL-SCRIPT1` | A | `c0429qak` |
| `D-STACKBOUND1` | A | `c0tgtjtu` |
| `D-STARTUP-MARKER1` | C | `c07py9jv` |
| `D-STARTUP-STATE1` | A | `c07py9jv` |
| `D-STAT-REPARSE1` | A | `c0iiv9ft` |
| `D-STATE-EFFECT1` | A | `c0mvk3ul` |
| `D-STATE-TEACH1` | B | `c0im9zg7` |
| `D-STREAM-HELPERS1` | A | `c0dbs1yh` |
| `D-STREAM-REGION1` | A | `c02vkuef` |
| `D-STRING-SLICE-NOCOW1` | A | `c000ls9h` |
| `D-STRUCT-UPDATE1` | A | `c00ys8fj` |
| `D-SYSSCHED1` | A | `c0tgtjtu` |
| `D-TARGET-ORDER1` | A | `c0i0wm0m` |
| `D-TASK-FREE1` | A | `c0mvk3ul` |
| `D-TENSOR-DIMS1` | A | `c0jadvdk` |
| `D-TERM-INCREMENTAL1` | A | `c06hvmho` |
| `D-TEST-MUTFUZZ1` | A | `c0fvnyiq` |
| `D-TEXT-DIFF1` | A | `c0r8ohhq` |
| `D-TRANSIENT-SUBCASES1` | A | `c0odknr4` |
| `D-TRUST-LAUNCH1` | A | `c05efrmn` |
| `D-TRUSTPUB1` | A | `c0uq7n80` |
| `D-UI-WINDOW-LIFE1` | A | `c030s933` |
| `D-UNDO-GROUP1` | A | `c0ybu1ut` |
| `D-UNSAFE-SCOPE1` | A | `c0mre4fl` |
| `D-VALIDATE-ERRLIST1` | B | `c0im9zg7` |
| `D-VALIDATE-NAME1` | A | `c0im9zg7` |
| `D-VERDICT-480-1` | Defer mobile-native platform work; current burndown focuses the Jet language and Linux support. | `c0wqwqaq` |
| `D-VERDICT-7061-1` | No hidden deep copies (the owner's rule as stated in the 2026-11-30 session, ratified instead… | `c000ls9h` |
| `D-VERDICT-7061-2` | Owner, verbatim (2026-11-30): (16:25) "One of my fucking hard rules is no hidden copies poten… | `c000ls9h` |
| `D-WAIT-CARRIER1` | A | `c0mvk3ul` |
| `D-WAIT-WITHIN1` | B | `c0mvk3ul` |
| `D-WARM-SET1` | A | `c0ozl5j4` |
| `D-WASISRV1` | A | `c0i0wm0m` |
| `D-WEB-BATTERY-HOME1` | A | `c0y7zq8s` |
| `D-WEB-CEILING1` | A | `c0j6lwuh` |
| `D-WEB-IMAGE1` | A | `c0q6gm05` |
| `D-WEB-RUNTIME-API1` | A | `c0y7zq8s` |
| `D-WIRE-ACRONYM1` | A | `c0itvqcw` |
| `D-WIRE-CASE1` | A | `c0itvqcw` |
| `D-WIRE-MARKER1` | A | `c0wcsfeo` |
| `D-WIRESKEW1` | A | `c0tgtjtu` |
| `D-WORKSPACE-API1` | A | `c05nw9a0` |
| `D-XZ-DECODE1` | A | `c0pdkpef` |
| `D-ZERO-LEAKS1` | A | `c0mj3ijb` |

<!-- END GENERATED RATIFIED INDEX -->
