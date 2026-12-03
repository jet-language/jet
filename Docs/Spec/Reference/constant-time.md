# Constant-time values

This page is part of the [Jet language specification](../spec.md). It covers
the `timing:` and `protects:` settings of a tag, the checks on a `.Fixed`
value, masked branches and early returns, and the compiler's own checks of
the IR and the selected code. Taint tags themselves are specified in the
specification; vocabulary is defined in [Jet vocabulary](../vocabulary.md).

## Fixed values

A tag's `impl Marker` block may write `timing: .Free | .Fixed` and
`protects: .Secrecy | .Integrity` (core.compiler.lang `TagTiming`,
`TagProtects`). Left out, they are
`.Free` and `.Secrecy`; `Secret` is `.Fixed` and `Input` is `.Integrity`. A
`.Fixed` value must not decide a branch, a loop, a `&&` or `||` right side, an
index, a slice bound, a division, a shift amount, an exponent, an allocation
size, an indirect call target, a `?` or a `??` (E0737); must not be held in an
`Int` or a `Float` (E0738); and must not reach a checked `+`, `-` or `*` outside
`wrapping(...)`, `saturating(...)` or a wrapping or saturating arithmetic mode
(E0739). A list's or a string's length is public whatever its contents
carry.

## Masked branches and early returns

A branch on a `.Fixed` value whose arms are total is masked, not refused. A
total arm only binds names, assigns to local names, and reads literals, names
and fields. It may use operators that cannot stop (the bit sigils,
comparisons, a shift by a literal, wrapping arithmetic), the
wrapping methods, `len()` and `is_empty()`, and nested total branches. No
arm breaks, calls, stops or writes memory, and an arm returns only as an
early return (below). Both arms run. Each local
an arm assigns keeps its old value where the arm's test fails, and an `if`
value keeps the chosen arm's value. Both are chosen with a masked select and
no jump, and the result carries the test's tag. Only fixed-width integers and
`Bool` are selected. `jet inspect decisions` lists each masked branch. A
branch with an arm that is not total stays E0737.

An early return from a branch on a `.Fixed` value is masked too. This is an
`if` with no else whose arms are total except for a last `return` of a total
value. It becomes a secret flag, and the code after it still runs. From that
return on, and through a loop that holds one, each local assignment keeps its
old value where the flag is set. Every later return gives the value of the
first return taken. So `check_fast(expected: #Secret [U8], got: [U8]) ->
#Secret Bool` reads every byte with no jump on the secret. The code an early
return skips must be total: total statements, `if`s over total code, counted
loops `for i in a..<b` with total bounds, and returns of total values. There
`xs[i]` is total when `i` counts a loop to `xs.len()`. It is also total when
`i` counts a loop to `ys.len()` and both lists are read parameters that an
earlier `if xs.len() != ys.len() { return … }` proved the same length. If the
skipped code is not total (it calls, can stop, writes memory or loops on its
own), the early return stays E0737. So does an early `break` or `continue`.

## Tags inside types and across calls

A tag inside a type counts as the value's own. The elements' tag of
`[#Secret U8]` or `[#Secret U8#4]`, an `Option`'s or `Result`'s payload tag,
a Map's value tag and a tuple field's tag reach every read out of the value,
a slice of it included. So `Option<#Secret U8>` keeps whether it holds a
value secret too: `opt ?? d` on it is E0737. A struct field's tag reaches
every read of that field. A tagged struct value (`x: #Secret Limbs`) reads
and writes the struct's declared fields, and each read carries the value's
tag. Comparing two struct values (`==`, `!=`, `<`, `>`,
`<=`, `>=` or `<=>`) runs the struct's `equal` or `compare`, which leaves at
the first field that differs. So it is E0737 when either value carries a
`.Fixed` tag or its struct type declares one on a field. The derived
`equal` and `compare` bodies are not checked themselves, and a call of a
derived method that passes a `.Fixed` value is E0737.

A `.Fixed` value keeps its meaning across calls, so the check gives the same
answer at every optimization level, before any inlining. A call that passes
one to a parameter with no `.Fixed` tag is checked as if the parameter had
the tag: the callee's body is walked with it, and through every call that
body makes. If the body would decide a branch or an early return on it,
divide by it, index with it, or do anything else above, the call is E0737 at
the argument. The report's why gives the chain of callees down to the code
that steers. A total helper, one that only combines the value with
operators that cannot stop, takes it with no tag and no report. A parameter
written with a `.Fixed` tag is checked in its own body instead. A call
through a value with no known body cannot be checked, so a `.Fixed` argument
to one is E0737. That covers a local function value and any other callee
expression. A call resolves to the function its name binds there: the
module's own, an import's or the package's, or a method of the receiver's
type. A same-named function elsewhere never stands in, so a local function
value or another type's method neither reveals like a `#Scrub` function nor
returns that function's tags. A foreign import keeps the C rules.

A call's result carries the tags of the arguments it was computed from, so a
`??`, `?` or match on the result of a call that took a `.Fixed` value decides
on that value, even when only a public length picks the outcome. Code that
refuses on public lengths checks them before the value enters, then calls a
function that cannot fail.

## Core's constant-time code

Core's constant-time code is written under this check. The constant-time
kit, the symmetric ciphers, MACs and KDFs, the bignum and elliptic-curve limb
operations, the TLS key schedule and the CBC record MAC take their keys and
secret operands as `#Secret` parameters. A verdict that must become public,
such as a MAC check, a discarded random draw or an authentic record's length,
leaves only through a `#Scrub(Secret)` function.

## Compiler checks

The compiler keeps this check after its own lowering too. In the IR, a
fixed-width integer, `Bool` or `Char` whose type carries a `.Fixed` tag holds a
fixed bit. So does every value computed from one without a call. Before code
selection, and with the optimizer's verify mode after each of its passes, IR
Lint finds any fixed value that decides a branch, divides, sets a shift amount,
an address or an indirect call target, or meets arithmetic that can stop. Each
finding is a compiler bug (an ICE), never a user diagnostic. A routine that
reveals a fixed value (`#Scrub`) is not inlined where its result is public.

The selected instructions are checked too. For each function that holds a
fixed value, a validator reads the code selected for it on every target,
instruction by instruction. Each instruction a fixed value meets must be in
that target's table. x86-64's table holds the general-purpose instructions
on Intel's list of data operand independent timing instructions. It has no
division, no branch or stop the value decides, no memory access at a fixed
address, no string operation and no inline-asm template given the value.
wasm32's table is CT-Wasm's: integer constants, local and global access,
arithmetic without division or remainder, bit operations, shifts, rotates,
comparisons and width changes, but no branch, select, call target or
address. A finding is an ICE that names the function, the instruction and
its line.

The validators are a compiler component, built and versioned with the
compiler. The compiler gives them the fixed values it found and each
instruction's operands; they return what they refuse, and the compiler
reports each as an ICE. A target with no validator gets no unchecked code: a
function that holds a fixed value is refused there, also as an ICE.

## Host admission

A host runs that code in fixed time only if its processor's vendor says so.
Intel's guidance does for a processor without `IA32_ARCH_CAPABILITIES`; one
with it holds only while the operating system sets DOITM, which a program
cannot read. AMD and other vendors publish no such statement, and a
WebAssembly engine picks its own instructions. So a program with fixed values
runs on any host by default: `core.sys.timing_host()` says whether the host
it runs on is confirmed, and `jet inspect decisions` prints the build's
`Timing host:` row. A package that sets `policy.harden` admits only a
confirmed host: its native entry checks the host before `run` and refuses to
start anywhere else, giving the reason. A build of such a package for web or
another wasm32 target is E0744.
