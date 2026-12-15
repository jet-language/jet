# Safety

This specification defines Jet's default safety boundary and its audited
expert escape. It is for Jet users, library authors, and reviewers. The
executable spelling lives in the [syntax registry](../../Compiler/JetFoundation/Data/Syntax/);
sema checks the gate and its obligations in
[`UnsafeObligations.jet`](../../Compiler/JetSema/Source/Sema/UnsafeObligations.jet).
The focused [`unsafe_ratchet` cases](../../Tests/Cases/GuardSelftest/) and the
[`ratchet checker`](../../Tools/Agent/UnsafeRatchet.jet) provide the
repository proof; gated examples live under
[`Examples/`](../../Examples/). Terms such as stream and
reader follow the [Jet vocabulary](vocabulary.md).

## The audited escape

Safe Jet code cannot perform a raw memory operation, call an unsafe function,
or cross an unsafe foreign boundary without an enclosing audited gate. Write
the gate with Pascal-case `Unsafe` and a string reason:

```jet
cell: 1
#Unsafe("`cell` is live on this stack frame and the pointer never escapes") {
    ptr: *cell
    value: ptr.*
}
```

The same contract applies to a whole function:

```jet
#Unsafe("the foreign ABI preserves the scalar contract") add: fn(a: Int, b: Int) -> Int {
    a + b
}
```

The reason belongs to `#Unsafe` itself. Bare `#Unsafe { … }` and
`#Unsafe name: fn …` are rejected (E3112). Lowercase `unsafe` is recognized only to
teach the foreign-spelling diagnostic; it is not Jet syntax. An unsafe function
body is an audited region, but calling an unsafe function still requires an
enclosing `#Unsafe` region.

`use core.mem` is the import gate for the low-level memory names. It does not
replace the audit gate: raw-pointer formation, dereference, address-based
pointer construction, and volatile access also require `#Unsafe`. The sema
obligation pass can require `assert valid_ptr, aligned, no_alias` immediately
after a tracked operation. Those assertions are meaningful only inside the
gate and are removed before the IR is built.

Inline `#FFI(c)`, `#FFI(cpp)`, and `#FFI(asm)` bodies require an enclosing
`#Unsafe("reason")` gate. The same boundary covers foreign calls whose
signature transfers ownership or exposes raw memory. A package or
organization policy may forbid unsafe code; a lexical gate cannot raise that
safety floor. Under a per-site policy, the gate chooses
`obligations: .Track` or `.Skip` according to the governing policy.

Generated code may contain unsafe operations only for an approved audited Jet gate or
inside vetted runtime, standard-library, and memory-internal implementations.
The generated code is not a new user escape hatch; the gate and sema proof are
the source-level authority.

## Standing native safety gate

`jet Tools/Agent/SafetyGate.jet OUT ARTIFACTS_JSON [SEED COUNT]` runs the
Core unsafe-region/safe-abstraction audit and the two unsafe-wrapper diagnostic
fixtures, generates independent-model programs plus stateful Core API programs,
and checks admitted native **O0, O1 and O2** outputs. The Core programs exercise
map replacement/removal/lookup, list growth/pop/copy isolation and strict UTF-8
decoding, including invalid sequences. The golden slice includes successful
memory, collections, strings, low-level, safety and concurrency examples.
Native stdout, stderr and status must agree with the model or golden.
Agreement at every tier also implies tier-to-tier
agreement on those observables. Each case also needs an independent post-sema
check receipt; none exists yet (see below), so that leg reports a gap.

The native artifact producer adds `native_safety.tiers.O0`, `.O1` and `.O2`
to the admitted artifacts JSON. Each tier has `fuzz` and `golden` objects with
`directory` and `runtime`. Each directory uses the existing backend harness
layout (`results.tsv`, `run/*.stdout`, `*.stderr`, `*.status.json`,
`lower/*.asan.o`, `lint.tsv`) and a `native-safety-input.json` binding
`head`, `backend: "jet-native"`, `tier`, `corpus_sha256`, `seed`, `count`,
`frontend_language` and `compiler_language`. `--prepare` writes the generated
corpus and its hash without running checks; the full run records the golden
case list/hash too. Producers must compile the newly generated corpus for each
seed, not relabel an old run. A release build of the harness driver is **not**
evidence of native O2.

`runtime` binds `library`, `sha256`, `head`, `language`, and
`instrumentation: "address"`. Its `negative_control` binds `receipt` and
`sha256`; that JSON receipt names the same `head`, `runtime_sha256` and
`detected` error kinds (`heap-buffer-overflow`, `heap-use-after-free`, `leak`).
Only an exact-head, hash-matched, negatively tested archive is admitted.
No native code sanitizer exists on the JetIR backend, so every admitted tier
records its `sanitize` leg as an explicit coverage gap rather than a pass.
Missing objects, missing references, empty corpora, timeouts/crashes and
missing receipts likewise fail or stay open; none is silently passed.

Additional instrumentation/self-build producers publish
`native_safety.additional_coverage[NAME]` with a receipt path and SHA-256.
That receipt must bind the admitted `head`, exact `coverage` name, `verdict:
"PASS"`, a positive `checked_cases` count and an empty `failures` array.
Absent, stale, empty or failing receipts leave the named coverage gap open.
The #4754 regression additionally requires exact coverage named
`inline moved-payload/Option-unwrap and backedge aliases`: the producer's
whole-class instrumented matrix, including the backedge-alias control and the
native `memory/last_use_moves` golden. The ordinary tier golden slice also
includes `memory/last_use_moves` and `memory/last_use_field_moves`. A golden
pass alone is not a substitute for the whole-class receipt.

The caller is `Tools/Agent/VerifyFull.jet`: its `safety-gate` row runs the
full gate into its scratch directory when `JET_SAFETY_ARTIFACTS` names the
admitted artifacts JSON. Without it, the row runs
`SafetyGate.jet --source OUT JET [SEED COUNT]`: the two unsafe-wrapper
fixtures against the exact-head compiler VerifyFull has pinned, plus the
generated corpus checked against its model. That source leg covers no native
tier, so it never stands in for the full gate. VerifyFull pins the source tree;
there is no hosted CI, nightly job or watcher. `COUNT` sets each of the two
generated case families (default 50; `SEED` defaults to 4).

The gate records `PASS` (exit 0), findings `FAIL` (1), infrastructure error
(2), or unavailable coverage `GAP` (3). An owner-authorized gap receipt
remains non-green; it is never converted to a success. Receipts bind artifact
hash, source head, seed, corpus hash, all findings and every coverage gap.

The checker is the registry's current-head debug compiler while a stale
release entry remains; a native producer can instead bind
`native_safety.checker` with `path` and `head`. Core source is embedded in the
compiler, so an older release cannot prove a newly audited wrapper.

Current limits: the JetIR backend emits no ASan Load/Store checks, stack
redzones/use-after-return, uninitialized-memory/UB or data-race checks.
The gate explicitly lists these, sanitized native compiler self-build and
mutation-control proofs for the IR checker's `alias.exclusive`, `view.valid` and
`send.boundary` as missing. No native O1/O2
producer has been admitted, and no current runtime pack is recorded in the
shared artifact registry. The standing gate can exercise the audit/model legs
now and consume actual native outputs when admitted; it cannot manufacture
that proof. The gate remains open until native tier producers,
the instrumented Jet runtime and the missing instrumentation/self-build proofs
exist.

## The native safety argument

The native safety argument requires two independent checks before code is
generated. Sema owns every user-facing check (I3) and reports each violation as
a registered diagnostic. The back end needs an independent second checker
over JetIR, alongside its runtime instrumentation
receipts, that backs:

- use-after-move (E0121);
- in-call aliasing (E0204), closures that keep a write live, and overlapping
  task-group loans (E1101);
- views whose owner changed (E0212), owners changed while lent to a task
  (E1101), and views that escape their owners (E2305);
- mutable or borrowed captures that cross a task or parallel boundary (E1101)
  and Cell, view, or function values that cross one (E1102);
- writes through a frozen value (E1113).

That checker does not exist yet. Until it lands, the native backend relies
on sema alone for these rules, and its controls must be independent mutation
controls (clean and planted programs that bypass sema), not receipts obtained by
deleting semantic checks in a compiler build.

## Unsafe-region ratchet

The repository records every user-written semantic unsafe region in the
baseline below. Each row records its owner, source file, marker position, and
reason. The owner is the region's top-level repository directory (`Compiler`,
`Core`, `Jetpack`, `Tools`, `Examples`, `tests`, …); the per-owner counts are
what the ratchet compares. The JSON data and Markdown tables are one generated
registry; do not edit either representation by hand.

[`UnsafeRatchet.jet`](../../Tools/Agent/UnsafeRatchet.jet)
recursively scans `.jet` files while excluding its configured generated and
build directories. It recognizes block and whole-function
`#Unsafe("reason")` gates and grouped
`#[Unsafe("reason"), …]` function gates. It skips comments, strings, malformed
or incorrectly placed markers, and generated FFI files below `.jet/bindings/`.
A lone declaration gate is bare `#Unsafe("reason")`; the bracket form is for
two or more markers, such as `#[Unsafe("reason"), FFI(asm)]`.

Run the checker without `--update` to compare source with this baseline. A
larger count fails and reports each unmatched semantic region. When a new
region is approved, refresh the baseline in the same change with:

```sh
jet Tools/Agent/UnsafeRatchet.jet --update
```

If source removes only recorded regions, the checker lowers and rewrites the
baseline automatically. A new semantic region cannot hide behind a net
decrease. A count-preserving edit that changes a recorded file, position, or
reason is stale and fails until the baseline is refreshed. The
`unsafe-ratchet` block is intentionally kept byte-stable between such
refreshes.

`--check` compares without ever writing: a pure decrease fails too, naming the
`--update` run that records it. `jet Tools/Agent/LaneCheck.jet` runs
`UnsafeRatchet.jet --check` on every lane check, so an unrecorded region, a
stale row or a failed CoreLib audit stops the check before commit.

Signal handlers stay inside the vetted runtime boundary, whatever the baseline
records. That boundary is `SIGNAL_BOUNDARY`: the runtime
(`Compiler/JetRuntime/`) and the image loader
(`Compiler/JetBackend/Source/Image/Loader.jet`), which sets the loaded program's
initial dispositions. The checker fails on every `#Unsafe` region outside it
whose code installs a signal handler. That covers `rt_sigaction` by name, by its
syscall number or by its `OS_SYS` constant; the C `signal`/`sigaction` family;
and the Core calls that register a handler. It fails with `--update` too.
`core.sys.reset_signal` only restores the default action; it stays a gated
POSIX control. Programs reach signals through `core.process.signals`,
`core.process.on_signal` and `core.sys.on_interrupt`, which the runtime's
signal hub serves.

Every region kind lowers to its own sentry (D-MEM-SENTRY1): a block, a gated
`#Unsafe fn` body, and a gated `#FFI`/`#Import(c)` declaration, whose sentry
wraps each call.
A source-level gate does not itself require a raw unsafe operation: expert
crypto calls may use safe, source-owned Core Jet bodies while sema still requires
`#Unsafe` for nonce, algorithm, and secret-exposure obligations (E0510).

The same scan counts the `#Unsafe` regions in Compiler, Core and Jetpack that
perform a raw memory action outside their package's kernel files (the files
`policy.memory` names; a file no `package.jet` holds is its own kernel). The
`memory-kernel:outside` line above the generated section records that count.
A rise fails. A fall fails `--check` and lowers the line on a plain run. The
memory kernel cutover takes it to zero. `jet Tools/Agent/UnsafeRatchet.jet
--inventory` lists each region with its actions and kernel, and
`--inventory --json` prints the same for tools. A region that performs no raw
memory action carries a class instead: syscall, CPU instruction, start-up
state, shared state, layout view, process control, crypto expert, secret
owner, host leaf, private carrier, unchecked text, DSL hook, ownership
transfer, kernel call (it calls an `#Unsafe` function that performs a raw
memory action), contract call (it calls only functions without an `#Unsafe`
of their own), or no operation. A region whose own code fits none of the
first thirteen takes the class of an `#Unsafe` function it calls, or of an
OS-layer function whose body holds a classified region. The inventory counts
each class per area, and a region no class fits counts as `other`. A package
under a `Tests/` directory is test-only, and the inventory marks it so: its
kernel may name only `*Tests.jet` test files, and a shipped package's kernel
may not name a file in a `Tests/` tree. The ratchet refuses either.

<!-- memory-kernel:outside 0 -->
<!-- unsafe-ratchet:begin -->
<!-- unsafe-ratchet:data
{
  "schema": 1,
  "total": 1819,
  "counts": {
    "Compiler": 848,
    "Core": 201,
    "Docs": 7,
    "Examples": 51,
    "Jetpack": 4,
    "Tests": 680,
    "Tools": 28
  },
  "regions": [
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 272,
      "column": 5,
      "reason": "`address` is the fresh mapping just made, page-rounded past the NUL"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 540,
      "column": 9,
      "reason": "a private read-only view of the memfd aliases nothing writable"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 610,
      "column": 17,
      "reason": "loader_map_file mapped this segment private and writable at its vaddr above"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 632,
      "column": 5,
      "reason": "MAP_FIXED_NOREPLACE never replaces an existing mapping"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 675,
      "column": 5,
      "reason": "MAP_FIXED replaces only the image's own reserved pages"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 680,
      "column": 9,
      "reason": "the bytes lie in the segment's last file page, mapped private and writable above"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 690,
      "column": 1,
      "reason": "the caller mapped [from, to) + delta private and writable"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 752,
      "column": 5,
      "reason": "MAP_FIXED replaces only the view's own fresh pages"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 756,
      "column": 5,
      "reason": "the bytes lie in the view's last image page, mapped private and writable above"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 759,
      "column": 5,
      "reason": "the view's image pages are mapped private and writable above"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 763,
      "column": 9,
      "reason": "MAP_FIXED replaces only the view's own fresh pages; the memfd is never written again"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 769,
      "column": 9,
      "reason": "MAP_FIXED replaces only the view's own fresh pages past the program part; the table goes to more of them, the ELF header to the view's first page, mapped private and writable above"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 1227,
      "column": 5,
      "reason": "the timespec lies in the fresh zeroed page; nanosleep only reads it"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 1235,
      "column": 1,
      "reason": "the caller owns the stack bytes below `at`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 1245,
      "column": 1,
      "reason": "the caller owns the stack bytes below `at`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 1368,
      "column": 1,
      "reason": "the map's 104 bytes lie in the caller's data page, in its mm-map room; brk(0) only reports the current break"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 1460,
      "column": 1,
      "reason": "the caller's executor page is its own fresh read+write mapping of one page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 1507,
      "column": 5,
      "reason": "the data page is this plan's own fresh mapping"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 1520,
      "column": 5,
      "reason": "`executor` is the one-page read+write mapping just made for it"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 1546,
      "column": 13,
      "reason": "the scratch's first word is the action rt_sigaction just wrote"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 1563,
      "column": 5,
      "reason": "a fresh anonymous reservation aliases nothing"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 1585,
      "column": 5,
      "reason": "getrandom fills the 16 stack bytes at `random`, and each string goes below them, in the fresh main stack this plan owns"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 1650,
      "column": 5,
      "reason": "the words lie in the stack mapping, above its guard page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 1653,
      "column": 5,
      "reason": "the data page's mm-map room is this plan's own"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 1676,
      "column": 5,
      "reason": "the block is this plan's own fresh mapping of plan_size bytes"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 1698,
      "column": 5,
      "reason": "the executor's records only reset process state; it then enters the loaded image on its own stack"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 1778,
      "column": 5,
      "reason": "`executor` is the one-page read+write mapping just made for it"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 1794,
      "column": 5,
      "reason": "the block is this plan's own fresh mapping of plan_size bytes"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 1826,
      "column": 5,
      "reason": "the record block holds its count, then that many records of eight words; madvise only marks whether a fork copies the mappings the child unmaps; the executor's first record forks, and the child runs only the executor and enters the image, whose pages and the plan's it keeps"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 1890,
      "column": 5,
      "reason": "landlock_create_ruleset reads the 8-byte handled-access word at the start of the fresh page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 1900,
      "column": 9,
      "reason": "`page` is this function's fresh scratch page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 1907,
      "column": 13,
      "reason": "`page` is this function's fresh scratch page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 1934,
      "column": 1,
      "reason": "landlock_add_rule reads the packed 12-byte rule this writes at the start of the caller's scratch `page`; openat reads the NUL-terminated path at `name`, and the O_PATH fd is this function's"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 1961,
      "column": 5,
      "reason": "wait4 writes one int status to the fresh page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 2050,
      "column": 5,
      "reason": "the bytes below `at` and the two arrays lie in the fresh block mapped above, sized for every string and word"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 2416,
      "column": 9,
      "reason": "PTRACE_SETOPTIONS on the helper's own stopped tracee"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 2439,
      "column": 5,
      "reason": "PTRACE_SETOPTIONS on the helper's own stopped tracee"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 2487,
      "column": 9,
      "reason": "fork copies this thread alone; the helper and the program it starts make only system calls on words computed before the fork and on the shared scratch page, allocating nothing, so no lock another thread held at the fork can stop them; execve reads the argument block"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 2543,
      "column": 9,
      "reason": "the program stored its refused PTRACE_TRACEME's result in the shared scratch page before it exited"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 2562,
      "column": 1,
      "reason": "`call` is the call words of the trace's scratch page, which the helper shares with this process; the helper makes the system calls the words name"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 2584,
      "column": 1,
      "reason": "`call` is the call words of the trace's scratch page, which the helper shares with this process; wait4 and PTRACE_GETREGS write only the scratch page's status word, rusage and register block"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 2609,
      "column": 5,
      "reason": "the helper's step writes the status word, the rusage and the register block of the trace's scratch page, which are read once it answers"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 2641,
      "column": 5,
      "reason": "socketpair and pipe2 each write their two int descriptors to the trace's scratch word, which is read before the next call"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 2678,
      "column": 1,
      "reason": "fcntl, dup2, dup3, close_range and exit_group of the helper's own descriptors and itself"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 2726,
      "column": 9,
      "reason": "fork copies this thread alone; the helper makes only system calls on words computed before the fork and on the shared scratch page, allocating nothing, so no lock another thread held at the fork can stop it"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 2771,
      "column": 5,
      "reason": "the helper's PTRACE_SEIZE and PTRACE_INTERRUPT of a thread of the program it is to trace"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 2785,
      "column": 5,
      "reason": "the helper's PTRACE_DETACH of its own stopped tracee"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 2794,
      "column": 1,
      "reason": "the helper makes the system call as given; an argument that points into memory points into the trace's scratch page, the only memory it shares with this process"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 2799,
      "column": 5,
      "reason": "the call's number and arguments fill the first seven words of the trace's call; sendto reads its signal byte"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 2821,
      "column": 5,
      "reason": "read writes one byte to the trace's call signal byte; the helper stored the result before it answered"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 2837,
      "column": 5,
      "reason": "the helper's wait4 writes one int status to the trace's scratch word"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 2855,
      "column": 5,
      "reason": "the helper's wait4 writes one int status to the trace's scratch word"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 2877,
      "column": 9,
      "reason": "the helper's wait4 writes one int status to the trace's scratch word; poll reads and writes the one pollfd at LOADER_TRACE_POLL, in the scratch page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 2909,
      "column": 5,
      "reason": "PTRACE_SETOPTIONS on a stopped thread of the helper's own tracee"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 2942,
      "column": 5,
      "reason": "the helper's PTRACE_CONT, PTRACE_SINGLESTEP or PTRACE_SYSCALL on its own stopped tracee"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 2951,
      "column": 5,
      "reason": "the helper's PTRACE_PEEKDATA stores the tracee's word to the trace's scratch word"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 2962,
      "column": 5,
      "reason": "the helper's PTRACE_POKEDATA writes one word of its own stopped tracee"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 2978,
      "column": 9,
      "reason": "process_vm_readv reads the two iovecs at LOADER_TRACE_IOV and writes at most `want` bytes from LOADER_TRACE_BYTES, inside the trace's scratch page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 3009,
      "column": 5,
      "reason": "the mem file's NUL-terminated path, then each piece of `bytes`, at most `chunk` long, are copied to LOADER_TRACE_BYTES of the trace's scratch page, inside it, and openat and pwrite64 read them there"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 3044,
      "column": 5,
      "reason": "the helper's PTRACE_GETREGS writes the register block at the start of the trace's scratch page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 3056,
      "column": 5,
      "reason": "the helper's PTRACE_GETFPREGS writes the 512-byte block at LOADER_TRACE_BYTES of the trace's scratch page, inside it, and the block is copied from there"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 3072,
      "column": 5,
      "reason": "the helper's PTRACE_SETREGS reads the register block written at the start of the trace's scratch page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 3084,
      "column": 5,
      "reason": "the helper's PTRACE_PEEKUSER stores one word of its own stopped tracee's user area to the trace's scratch word"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 3097,
      "column": 5,
      "reason": "the helper's PTRACE_POKEUSER writes one debug register of its own stopped tracee"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 3115,
      "column": 5,
      "reason": "the helper's PTRACE_GETEVENTMSG stores the message to the trace's scratch word"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 3131,
      "column": 5,
      "reason": "the helper's PTRACE_GETSIGINFO writes the 128-byte siginfo at the start of the trace's scratch page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 3148,
      "column": 5,
      "reason": "the helper's wait4 writes one int status to the trace's scratch word"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 3171,
      "column": 9,
      "reason": "the helper's wait4 writes one int status to the trace's scratch word; nanosleep reads the timespec at LOADER_TRACE_SLEEP, in the scratch page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 3210,
      "column": 17,
      "reason": "the helper's PTRACE_CONT of a stopped thread of its own tracee, which the kill ends"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 3369,
      "column": 5,
      "reason": "`attr` is the fresh zeroed page just mapped: the attribute block at its start, the clock's two words at its middle"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 3381,
      "column": 1,
      "reason": "the caller's zeroed attribute block `attr`, LOADER_PERF_ATTR_SIZE bytes"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 3421,
      "column": 1,
      "reason": "clock_gettime writes two words at the caller's `scratch`, read before the next"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 3435,
      "column": 9,
      "reason": "the ring is this sampler's live shared mapping: its header page, then `size` data bytes the kernel wrote up to data_head, read before data_tail lets it write there again"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 3562,
      "column": 5,
      "reason": "the attribute block goes to the command's fresh page's attribute words"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 3575,
      "column": 5,
      "reason": "clock_gettime writes the command's page's read words"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 3716,
      "column": 5,
      "reason": "each pipe2 writes its two descriptors to the fresh page's status word, which is read before the next"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 3731,
      "column": 9,
      "reason": "fork copies this thread alone; the child makes only system calls on words computed before the fork and on its copy of the page, allocating nothing, so no lock another thread held at the fork can stop it; execve reads the argument block"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 3772,
      "column": 5,
      "reason": "read fills the failed execve's word of the command's page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 3800,
      "column": 5,
      "reason": "the command's page holds the wait status and rusage its reap wrote"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 3829,
      "column": 5,
      "reason": "the attributes go to the command's fresh page's attribute words"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 3853,
      "column": 5,
      "reason": "each read goes to the command's page's read words"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 3867,
      "column": 1,
      "reason": "pipe2 writes two int descriptors to the caller's word `word`, read at once"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 3881,
      "column": 1,
      "reason": "close, read, write, execve and exit_group of the child's own descriptors and itself; `page` is its copy of the counted run's page, and execve reads the argument block"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 3902,
      "column": 1,
      "reason": "the attributes go to the caller's zeroed counted-run page `page`, which perf_event_open only reads"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 3934,
      "column": 5,
      "reason": "the attributes go to the fresh page's attribute words"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 3954,
      "column": 5,
      "reason": "each read goes to the counters' own page's read words"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/Loader.jet",
      "line": 3967,
      "column": 1,
      "reason": "read fills three words of the caller's counted-run page `page`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/SessionHost.jet",
      "line": 66,
      "column": 9,
      "reason": "the scratch mapping is the child's own, made above"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/SessionHost.jet",
      "line": 153,
      "column": 9,
      "reason": "getrandom wrote the scratch page's first word"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/SessionHost.jet",
      "line": 190,
      "column": 1,
      "reason": "pipe2 writes two descriptors into the first word of the caller's scratch page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/SessionHost.jet",
      "line": 240,
      "column": 1,
      "reason": "the caller owns the `size` bytes at `buffer`, a multiple of 8"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/SessionHost.jet",
      "line": 262,
      "column": 5,
      "reason": "the buffer is the child's scratch mapping past its first page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/SessionHost.jet",
      "line": 287,
      "column": 9,
      "reason": "the poll set is our scratch page's first three entries, which poll reads and writes"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/SessionHost.jet",
      "line": 300,
      "column": 9,
      "reason": "poll wrote the entries' returned events"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/SessionHost.jet",
      "line": 314,
      "column": 13,
      "reason": "os_read_i64 just wrote `moved` bytes past the scratch page's first page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/SessionHost.jet",
      "line": 340,
      "column": 9,
      "reason": "the poll set is our scratch page's first two entries"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/SessionHost.jet",
      "line": 351,
      "column": 9,
      "reason": "poll wrote the entries' returned events"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/SessionHost.jet",
      "line": 372,
      "column": 5,
      "reason": "os_read_i64 just wrote `moved` bytes past the scratch page's first page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/SessionHost.jet",
      "line": 386,
      "column": 1,
      "reason": "the caller's `count` bytes at `address` lie in our mapping"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/SessionHost.jet",
      "line": 414,
      "column": 5,
      "reason": "wait4 wrote the status word"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/SessionHost.jet",
      "line": 856,
      "column": 5,
      "reason": "the scratch page is this call's own, mapped above"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/Image/SessionHost.jet",
      "line": 881,
      "column": 9,
      "reason": "os_read_i64 just wrote `moved` bytes into the buffer mapped above"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 199,
      "column": 5,
      "reason": "the caller owns `address .. address + size` when it names one, so a fixed mapping replaces only its own pages; the pages mapped are the caller's alone"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 209,
      "column": 5,
      "reason": "the caller owns the mapping and nothing uses it any more"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 223,
      "column": 5,
      "reason": "the caller owns `address .. address + size` when it names one, so a fixed mapping replaces only its own pages; the pages mapped are the caller's alone"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 231,
      "column": 5,
      "reason": "the caller owns the mapping and nothing uses it any more"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 241,
      "column": 5,
      "reason": "the caller owns the mapping and keeps no pointer into it past this call but the result"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 250,
      "column": 5,
      "reason": "read(2) writes at most `count` bytes into the caller's live buffer at `buffer`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 256,
      "column": 5,
      "reason": "write(2) reads at most `count` bytes from the caller's live buffer at `buffer`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 262,
      "column": 5,
      "reason": "open(2) reads the caller's NUL-terminated path string at `path`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 268,
      "column": 5,
      "reason": "openat(2) reads the caller's NUL-terminated path string at `path`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 274,
      "column": 5,
      "reason": "close(2) closes descriptor `fd` owned by this process"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 280,
      "column": 5,
      "reason": "mprotect(2) changes page permissions on whole pages owned by the caller in `address .. address + bytes`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 290,
      "column": 5,
      "reason": "rt_sigprocmask(2) reads the new mask from one stack word and writes the old into another; neither outlives the call"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 301,
      "column": 5,
      "reason": "rt_sigaction(2) installs `handler`, which is SIG_DFL, SIG_IGN or a C-ABI export of this image whose signature `flags` names, returning through `restorer`, an rt_sigreturn rail, or with SIG_ERR installs nothing; `old` is zero or the caller's live four-word buffer"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 315,
      "column": 5,
      "reason": "writev(2) reads `length` bytes from the caller's live buffer at `bytes` (none when zero) and at most eight from a stack-local word; it retains neither pointer"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 327,
      "column": 5,
      "reason": "clone(2) starts a raw child on the caller's seeded stack; the documented precondition makes the child run only Jet and system calls and keeps the TID words live"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 333,
      "column": 5,
      "reason": "pwrite64(2) reads at most `count` bytes from the caller's live buffer at `buffer`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 339,
      "column": 5,
      "reason": "sched_yield(2) takes no pointers and yields the current thread"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 345,
      "column": 5,
      "reason": "madvise(2) advises the kernel on pages owned by the caller in `address .. address + bytes`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 351,
      "column": 5,
      "reason": "getpid(2) takes no pointers and returns this process's id"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 357,
      "column": 5,
      "reason": "socketpair(2) writes two file descriptors into the caller's live 8-byte buffer at `sv`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 363,
      "column": 5,
      "reason": "fork(2) clones this thread into a child process; the caller obeys async-signal-safe rules in the child"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 369,
      "column": 5,
      "reason": "kill(2) sends `signal` to `pid` and retains no memory"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 375,
      "column": 5,
      "reason": "fcntl(2) acts on descriptor `fd` and any live argument buffer `arg` required by `command`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 381,
      "column": 5,
      "reason": "getcwd(2) writes at most `size` bytes into the caller's live buffer at `buffer`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 387,
      "column": 5,
      "reason": "readlink(2) reads the NUL-terminated path at `path` and writes at most `size` bytes at `buffer`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 393,
      "column": 5,
      "reason": "getrusage(2) writes a struct rusage into the caller's live buffer at `usage`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 405,
      "column": 5,
      "reason": "arch_prctl(2) sets a segment base to `value`, which the caller vouches is its live TCB or zero, or writes the base into one stack word that does not outlive the call"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 411,
      "column": 5,
      "reason": "gettid(2) takes no pointers and returns this thread's id"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 417,
      "column": 5,
      "reason": "timer_create(2) reads the caller's live sigevent and writes the timer id at `timerid`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 423,
      "column": 5,
      "reason": "timer_settime(2) reads the caller's live itimerspec at `new_value` and writes `old_value` when non-zero"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 429,
      "column": 5,
      "reason": "clock_gettime(2) writes two timespec words at the caller's live `timespec`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 435,
      "column": 5,
      "reason": "exit_group(2) terminates all threads in this process with `status`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 441,
      "column": 5,
      "reason": "tgkill(2) sends `signal` to thread `tid` of thread group `tgid`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 447,
      "column": 5,
      "reason": "perf_event_open(2) reads the caller's live perf_event_attr words at `attr`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 453,
      "column": 5,
      "reason": "getcpu(2) writes the 32-bit CPU id into the caller's live word at `cpu`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 459,
      "column": 5,
      "reason": "process_vm_readv(2) copies between the caller's live local and remote iovec arrays"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 465,
      "column": 5,
      "reason": "memfd_create(2) reads the caller's NUL-terminated name string at `name`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 471,
      "column": 5,
      "reason": "pread64(2) writes at most `count` bytes into the caller's live buffer at `buffer`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 477,
      "column": 5,
      "reason": "dup2(2) duplicates descriptor `oldfd` onto `newfd` for this process"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 483,
      "column": 5,
      "reason": "execve(2) reads the caller's live NUL-terminated path and NULL-ended argument/environment arrays"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 489,
      "column": 5,
      "reason": "wait4(2) writes child wait status at `status` and rusage at `rusage` when non-zero"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 495,
      "column": 5,
      "reason": "ptrace(2) acts on traced process `pid` with caller-vetted `addr` and `data`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 501,
      "column": 5,
      "reason": "personality(2) queries or sets this process's execution domain flags"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 507,
      "column": 5,
      "reason": "dup3(2) duplicates descriptor `oldfd` onto `newfd` with `flags` for this process"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 513,
      "column": 5,
      "reason": "close_range(2) closes this process's descriptors in `first ..= last`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 519,
      "column": 5,
      "reason": "pause(2) takes no pointers and sleeps this thread until a signal arrives"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 525,
      "column": 5,
      "reason": "umask(2) takes no pointers and sets this process's file mode creation mask"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 531,
      "column": 5,
      "reason": "getrlimit(2) writes a two-word struct rlimit into the caller's live buffer at `limit`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 537,
      "column": 5,
      "reason": "sysinfo(2) writes a struct sysinfo into the caller's live buffer at `info`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 543,
      "column": 5,
      "reason": "getuid(2) takes no pointers and returns this process's real user id"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 549,
      "column": 5,
      "reason": "getgid(2) takes no pointers and returns this process's real group id"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 555,
      "column": 5,
      "reason": "geteuid(2) takes no pointers and returns this process's effective user id"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 561,
      "column": 5,
      "reason": "getegid(2) takes no pointers and returns this process's effective group id"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 567,
      "column": 5,
      "reason": "setpgid(2) takes no pointers and moves process `pid` into process group `group`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 573,
      "column": 5,
      "reason": "getppid(2) takes no pointers and returns this process's parent id"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 579,
      "column": 5,
      "reason": "getpgrp(2) takes no pointers and returns this process's group id"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 585,
      "column": 5,
      "reason": "setsid(2) takes no pointers and makes this process a new session's leader"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 591,
      "column": 5,
      "reason": "getgroups(2) writes at most `size` 32-bit group ids into the caller's live buffer at `list`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 597,
      "column": 5,
      "reason": "getresuid(2) writes one 32-bit user id at each of the caller's live words `real`, `effective` and `saved`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 603,
      "column": 5,
      "reason": "getresgid(2) writes one 32-bit group id at each of the caller's live words `real`, `effective` and `saved`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 609,
      "column": 5,
      "reason": "getpgid(2) takes no pointers and returns process `pid`'s group id"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 615,
      "column": 5,
      "reason": "getsid(2) takes no pointers and returns process `pid`'s session id"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 621,
      "column": 5,
      "reason": "sigaltstack(2) reads the caller's live stack_t at `stack` and writes the old one at `old`, each when non-zero; the stack it names stays mapped while installed"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 627,
      "column": 5,
      "reason": "prctl(2) with an option whose word arguments the caller vets; a pointer argument names the caller's live buffer"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 633,
      "column": 5,
      "reason": "sched_setaffinity(2) reads `size` bytes of CPU mask from the caller's live buffer at `mask`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 639,
      "column": 5,
      "reason": "sched_getaffinity(2) writes at most `size` bytes of CPU mask into the caller's live buffer at `mask`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 645,
      "column": 5,
      "reason": "ioctl(2) `request` on descriptor `fd`; a pointer `arg` names the caller's live buffer of the size `request` reads or writes"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 651,
      "column": 5,
      "reason": "socket(2) takes no pointers and opens a descriptor this process owns"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 657,
      "column": 5,
      "reason": "mount(2) reads the caller's live NUL-terminated `source`, `target` and `kind` strings and `data_value` options, each when non-zero"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 663,
      "column": 5,
      "reason": "unshare(2) takes no pointers and detaches this thread's `flags` namespaces and contexts"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 669,
      "column": 5,
      "reason": "msync(2) writes back the caller's live file mapping in `address .. address + bytes` and retains no pointer"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 675,
      "column": 5,
      "reason": "mlock(2) changes only the residency of the caller's pages in `address .. address + bytes`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 681,
      "column": 5,
      "reason": "mlockall(2) takes no pointers and changes only the residency of this process's pages"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 687,
      "column": 5,
      "reason": "membarrier(2) takes no pointers and only orders memory across this process's threads"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 693,
      "column": 5,
      "reason": "sendfile(2) reads and advances the caller's live 8-byte offset at `offset` when it is non-zero"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 699,
      "column": 5,
      "reason": "connect(2) reads `length` bytes of the caller's live sockaddr at `address`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 705,
      "column": 5,
      "reason": "sendto(2) reads `length` bytes of the caller's live buffer at `buffer` and, when `address` is non-zero, `address_length` bytes of its live sockaddr"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 711,
      "column": 5,
      "reason": "recvfrom(2) writes at most `length` bytes into the caller's live buffer at `buffer` and, when `address` is non-zero, the sender's sockaddr there within the live 4-byte length at `address_length`, which it updates"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 717,
      "column": 5,
      "reason": "sendmsg(2) reads the caller's live msghdr at `message` and every buffer and control block it names"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 723,
      "column": 5,
      "reason": "recvmsg(2) writes into the live buffers and control block the caller's msghdr at `message` names, and updates that msghdr's lengths and flags"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 729,
      "column": 5,
      "reason": "shutdown(2) takes no pointers and ends the `how` directions of socket `fd`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 735,
      "column": 5,
      "reason": "bind(2) reads `length` bytes of the caller's live sockaddr at `address`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 741,
      "column": 5,
      "reason": "listen(2) takes no pointers and marks socket `fd` passive"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 747,
      "column": 5,
      "reason": "getsockname(2) writes the socket's sockaddr at `address` within the caller's live 4-byte length at `length`, which it updates"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 753,
      "column": 5,
      "reason": "getpeername(2) writes the peer's sockaddr at `address` within the caller's live 4-byte length at `length`, which it updates"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 759,
      "column": 5,
      "reason": "setsockopt(2) reads `length` bytes of the caller's live option value at `value`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 765,
      "column": 5,
      "reason": "getsockopt(2) writes the option value at `value` within the caller's live 4-byte length at `length`, which it updates"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 771,
      "column": 5,
      "reason": "accept4(2) writes the peer's sockaddr at `address`, when it is non-zero, within the caller's live 4-byte length at `length`, which it updates"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 777,
      "column": 5,
      "reason": "copy_file_range(2) reads and advances the caller's live 8-byte offsets at `in_offset` and `out_offset`, each when non-zero"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 783,
      "column": 5,
      "reason": "stat(2) reads the NUL-terminated path at `path` and writes a struct stat into the caller's live buffer at `buffer`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 789,
      "column": 5,
      "reason": "fstat(2) writes a struct stat into the caller's live buffer at `buffer`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 795,
      "column": 5,
      "reason": "lstat(2) reads the NUL-terminated path at `path` and writes a struct stat into the caller's live buffer at `buffer`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 801,
      "column": 5,
      "reason": "poll(2) reads and updates `count` pollfd records in the caller's live array at `fds`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 807,
      "column": 5,
      "reason": "lseek(2) takes no pointers and moves descriptor `fd`'s offset"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 813,
      "column": 5,
      "reason": "access(2) reads the NUL-terminated path at `path`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 819,
      "column": 5,
      "reason": "pipe(2) writes two 4-byte descriptors into the caller's live buffer at `fds`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 825,
      "column": 5,
      "reason": "nanosleep(2) reads the caller's live timespec at `request` and, when `remaining` is non-zero, writes the unslept time there"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 831,
      "column": 5,
      "reason": "flock(2) takes no pointers and locks or unlocks descriptor `fd`'s open file"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 837,
      "column": 5,
      "reason": "fsync(2) takes no pointers and flushes descriptor `fd`'s file"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 843,
      "column": 5,
      "reason": "ftruncate(2) takes no pointers and sets descriptor `fd`'s file length"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 849,
      "column": 5,
      "reason": "chdir(2) reads the NUL-terminated path at `path` and changes this process's working directory"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 855,
      "column": 5,
      "reason": "fchdir(2) takes no pointers and changes this process's working directory to descriptor `fd`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 861,
      "column": 5,
      "reason": "rename(2) reads the NUL-terminated paths at `from` and `to`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 867,
      "column": 5,
      "reason": "mkdir(2) reads the NUL-terminated path at `path`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 873,
      "column": 5,
      "reason": "rmdir(2) reads the NUL-terminated path at `path`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 879,
      "column": 5,
      "reason": "link(2) reads the NUL-terminated paths at `from` and `to`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 885,
      "column": 5,
      "reason": "unlink(2) reads the NUL-terminated path at `path`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 891,
      "column": 5,
      "reason": "chmod(2) reads the NUL-terminated path at `path`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 897,
      "column": 5,
      "reason": "fchmod(2) takes no pointers and sets descriptor `fd`'s file mode"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 903,
      "column": 5,
      "reason": "chown(2) reads the NUL-terminated path at `path`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 909,
      "column": 5,
      "reason": "fchown(2) takes no pointers and sets descriptor `fd`'s file owner"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 915,
      "column": 5,
      "reason": "times(2) writes a struct tms into the caller's live buffer at `buffer` when it is non-zero"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 921,
      "column": 5,
      "reason": "mknod(2) reads the NUL-terminated path at `path`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 927,
      "column": 5,
      "reason": "statfs(2) reads the NUL-terminated path at `path` and writes a struct statfs into the caller's live buffer at `buffer`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 933,
      "column": 5,
      "reason": "fstatfs(2) writes a struct statfs into the caller's live buffer at `buffer`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 939,
      "column": 5,
      "reason": "getpriority(2) takes no pointers"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 945,
      "column": 5,
      "reason": "setpriority(2) takes no pointers and sets the nice value of `which` and `who`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 951,
      "column": 5,
      "reason": "sched_getparam(2) writes a struct sched_param into the caller's live buffer at `param`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 957,
      "column": 5,
      "reason": "sched_setscheduler(2) reads a struct sched_param from the caller's live buffer at `param`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 963,
      "column": 5,
      "reason": "sched_getscheduler(2) takes no pointers"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 969,
      "column": 5,
      "reason": "sched_rr_get_interval(2) writes a timespec into the caller's live buffer at `interval`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 975,
      "column": 5,
      "reason": "setrlimit(2) reads a struct rlimit from the caller's live buffer at `limit`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 981,
      "column": 5,
      "reason": "sync(2) takes no arguments and flushes every file system"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 987,
      "column": 5,
      "reason": "lsetxattr(2) reads the NUL-terminated path at `path` and name at `name`, and `size` bytes of the caller's live value at `value`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 993,
      "column": 5,
      "reason": "lgetxattr(2) reads the NUL-terminated path at `path` and name at `name`, and writes at most `size` bytes into the caller's live buffer at `value`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 999,
      "column": 5,
      "reason": "llistxattr(2) reads the NUL-terminated path at `path` and writes at most `size` bytes into the caller's live buffer at `list`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1005,
      "column": 5,
      "reason": "getdents64(2) writes at most `count` bytes of dirent64 records into the caller's live buffer at `buffer`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1011,
      "column": 5,
      "reason": "fadvise64(2) takes no pointers and only advises the page cache"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1017,
      "column": 5,
      "reason": "timer_delete(2) takes no pointers and deletes POSIX timer `timer`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1023,
      "column": 5,
      "reason": "clock_settime(2) reads the caller's live timespec at `timespec`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1029,
      "column": 5,
      "reason": "epoll_wait(2) writes at most `count` epoll_event records into the caller's live array at `events`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1035,
      "column": 5,
      "reason": "epoll_ctl(2) reads the caller's live epoll_event at `event` when it is non-zero"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1041,
      "column": 5,
      "reason": "ioprio_set(2) takes no pointers and sets the I/O priority of `which` and `who`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1047,
      "column": 5,
      "reason": "mkdirat(2) reads the NUL-terminated path at `path`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1053,
      "column": 5,
      "reason": "newfstatat(2) reads the NUL-terminated path at `path` and writes a struct stat into the caller's live buffer at `buffer`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1059,
      "column": 5,
      "reason": "unlinkat(2) reads the NUL-terminated path at `path`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1065,
      "column": 5,
      "reason": "renameat(2) reads the NUL-terminated paths at `from` and `to`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1071,
      "column": 5,
      "reason": "linkat(2) reads the NUL-terminated paths at `from` and `to`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1077,
      "column": 5,
      "reason": "readlinkat(2) reads the NUL-terminated path at `path` and writes at most `size` bytes into the caller's live buffer at `buffer`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1083,
      "column": 5,
      "reason": "faccessat(2) reads the NUL-terminated path at `path`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1089,
      "column": 5,
      "reason": "ppoll(2) reads and updates `count` pollfd records in the caller's live array at `fds`, and reads the live timespec at `timeout` and signal mask at `mask`, each when non-zero"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1095,
      "column": 5,
      "reason": "utimensat(2) reads the NUL-terminated path at `path`, when it is non-zero, and the caller's two live timespecs at `times`, when non-zero"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1101,
      "column": 5,
      "reason": "fallocate(2) takes no pointers and allocates or frees descriptor `fd`'s file space"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1107,
      "column": 5,
      "reason": "epoll_create1(2) takes no pointers and opens an epoll descriptor"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1113,
      "column": 5,
      "reason": "pipe2(2) writes two 4-byte descriptors into the caller's live buffer at `fds`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1119,
      "column": 5,
      "reason": "prlimit64(2) reads the caller's live rlimit at `limit` and writes the old one at `old`, each when non-zero"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1125,
      "column": 5,
      "reason": "syncfs(2) takes no pointers and flushes descriptor `fd`'s file system"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1131,
      "column": 5,
      "reason": "kcmp(2) takes no pointers and compares two processes' kernel objects"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1137,
      "column": 5,
      "reason": "renameat2(2) reads the NUL-terminated paths at `from` and `to`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1143,
      "column": 5,
      "reason": "seccomp(2) reads the caller's live filter program at `args` for SECCOMP_SET_MODE_FILTER, and installs it for this thread for life"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1149,
      "column": 5,
      "reason": "getrandom(2) writes at most `count` bytes into the caller's live buffer at `buffer`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1155,
      "column": 5,
      "reason": "statx(2) reads the NUL-terminated path at `path` and writes a struct statx into the caller's live buffer at `buffer`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1161,
      "column": 5,
      "reason": "pidfd_open(2) takes no pointers and opens a descriptor for process `pid`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1167,
      "column": 5,
      "reason": "openat2(2) reads the NUL-terminated path at `path` and `size` bytes of the caller's live open_how at `how`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1173,
      "column": 5,
      "reason": "faccessat2(2) reads the NUL-terminated path at `path`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1179,
      "column": 5,
      "reason": "futex(2) reads, and for a wait sleeps on, the caller's live aligned 4-byte word at `address`, and reads the live timespec at `timeout` and word at `address2` when `operation` uses them"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1185,
      "column": 5,
      "reason": "fdatasync(2) takes no pointers and flushes descriptor `fd`'s file data"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1191,
      "column": 5,
      "reason": "symlink(2) reads the NUL-terminated strings at `target` and `path`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1197,
      "column": 5,
      "reason": "setuid(2) takes no pointers and changes only this thread's credentials"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1203,
      "column": 5,
      "reason": "setgid(2) takes no pointers and changes only this thread's credentials"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1209,
      "column": 5,
      "reason": "setgroups(2) reads `count` 4-byte group IDs from the caller's live list at `list` and changes only this thread's credentials"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1215,
      "column": 5,
      "reason": "setresuid(2) takes no pointers and changes only this thread's credentials"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1221,
      "column": 5,
      "reason": "setresgid(2) takes no pointers and changes only this thread's credentials"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1227,
      "column": 5,
      "reason": "brk(2) moves this process's program break to `address`, or with 0 only reports it; the caller owns the heap past the break"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1233,
      "column": 5,
      "reason": "signalfd4(2) reads `size` bytes of signal mask from the caller's live buffer at `mask` and returns or updates a descriptor this process owns"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1239,
      "column": 5,
      "reason": "landlock_create_ruleset(2) reads `size` bytes of ruleset attributes from the caller's live buffer at `attr` (none when zero) and returns a descriptor this process owns"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1245,
      "column": 5,
      "reason": "landlock_add_rule(2) reads one rule of `kind` from the caller's live buffer at `attr` into the ruleset descriptor this process owns"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1251,
      "column": 5,
      "reason": "landlock_restrict_self(2) takes no pointers and only narrows this thread's own access"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1260,
      "column": 5,
      "reason": "the trapped call's words come from the interrupted thread's own registers, so they name what the call itself named; the filter admits the reissue only with the cookie, and only for the file calls it allows"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1267,
      "column": 1,
      "reason": "forwards a vetted runtime Linux x86-64 syscall number and its machine-word arguments"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1272,
      "column": 1,
      "reason": "stores one word at an address the caller owns and has mapped writable"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1279,
      "column": 1,
      "reason": "reads one word at an address the caller owns and has mapped readable"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1286,
      "column": 1,
      "reason": "reads one byte at an address the caller owns and has mapped readable"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1293,
      "column": 1,
      "reason": "stores one byte at an address the caller owns and has mapped writable"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1304,
      "column": 1,
      "reason": "the caller owns `bytes.len()` rounded up to 8 bytes at `address`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1310,
      "column": 1,
      "reason": "the caller owns `count` rounded up to 8 bytes at `address`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1319,
      "column": 1,
      "reason": "calls machine code; the caller vouches for the code and its System V signature"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1332,
      "column": 1,
      "reason": "calls machine code; the caller vouches for the code and its two-word System V signature"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1347,
      "column": 1,
      "reason": "calls machine code; the caller holds the mapping and its checked zero-argument Unit System V signature"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1357,
      "column": 1,
      "reason": "calls machine code; the caller holds the mapping and its checked three-word Unit System V signature"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1373,
      "column": 1,
      "reason": "calls machine code; the caller holds the mapping and its checked one-word Unit System V signature"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1385,
      "column": 1,
      "reason": "calls machine code; the caller holds the mapping and its checked two-word Unit System V signature"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1406,
      "column": 1,
      "reason": "a raw Linux x86-64 syscall; the caller supplies the syscall's valid machine-word arguments"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1423,
      "column": 1,
      "reason": "reads one aligned machine word in live allocator-owned mapped memory"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1430,
      "column": 1,
      "reason": "stores one aligned machine word in live allocator-owned mapped memory; x86 TSO makes this a release store"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1439,
      "column": 1,
      "reason": "atomically compares and exchanges one aligned live machine word; every non-atomic access to protected data holds its lock"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1459,
      "column": 1,
      "reason": "reads one aligned live 4-byte word"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1467,
      "column": 1,
      "reason": "stores one aligned 4-byte word in storage the caller owns and has not published"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1476,
      "column": 1,
      "reason": "atomically compares and exchanges one aligned live 4-byte word and returns its previous value"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1491,
      "column": 1,
      "reason": "atomically adds to one aligned live 4-byte word and returns its previous value"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1504,
      "column": 1,
      "reason": "atomically exchanges one aligned live 4-byte word; xchg has an implicit full barrier"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1517,
      "column": 1,
      "reason": "x86 pause only hints that this thread is waiting in a spin loop"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1527,
      "column": 1,
      "reason": "cpuid only reports processor identification; rbx is saved and restored"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1540,
      "column": 1,
      "reason": "cpuid only reports processor identification; rbx is saved and restored"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1554,
      "column": 1,
      "reason": "cpuid only reports processor identification; rbx is saved and restored"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1567,
      "column": 1,
      "reason": "cpuid only reports processor identification; rbx is saved and restored"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1582,
      "column": 1,
      "reason": "xgetbv only reads an extended control register; the caller has seen CPUID.1:ECX.OSXSAVE"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1596,
      "column": 1,
      "reason": "rdtsc only reads the time-stamp counter; the caller has seen it enabled for this process"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1612,
      "column": 1,
      "reason": "reads 32 state bytes at state, 64 block bytes at data and 272 table bytes at table, and writes the 32 state bytes; the caller has seen the SHA extensions"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1809,
      "column": 1,
      "reason": "reads 176 round-key bytes at keys and 64 bytes at src and at mask, and writes 64 bytes at out; the caller has seen AES-NI"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1887,
      "column": 1,
      "reason": "reads 208 round-key bytes at keys and 64 bytes at src and at mask, and writes 64 bytes at out; the caller has seen AES-NI"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 1975,
      "column": 1,
      "reason": "reads 240 round-key bytes at keys and 64 bytes at src and at mask, and writes 64 bytes at out; the caller has seen AES-NI"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 2073,
      "column": 1,
      "reason": "reads 176 round-key bytes at keys and 64 bytes at src and at mask, and writes 64 bytes at out; the caller has seen AES-NI"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 2151,
      "column": 1,
      "reason": "reads 208 round-key bytes at keys and 64 bytes at src and at mask, and writes 64 bytes at out; the caller has seen AES-NI"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 2239,
      "column": 1,
      "reason": "reads 240 round-key bytes at keys and 64 bytes at src and at mask, and writes 64 bytes at out; the caller has seen AES-NI"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 2341,
      "column": 1,
      "reason": "reads 176 round-key bytes at keys and 16 bytes at src, pre and post, and writes 16 bytes at chain and at out; the caller has seen AES-NI"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 2377,
      "column": 1,
      "reason": "reads 208 round-key bytes at keys and 16 bytes at src, pre and post, and writes 16 bytes at chain and at out; the caller has seen AES-NI"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 2417,
      "column": 1,
      "reason": "reads 240 round-key bytes at keys and 16 bytes at src, pre and post, and writes 16 bytes at chain and at out; the caller has seen AES-NI"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 2470,
      "column": 1,
      "reason": "reads and writes 16 bytes at y and reads 16 bytes at data and at h and the 16-byte mask at table; the caller has seen PCLMULQDQ and SSSE3"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 2545,
      "column": 1,
      "reason": "reads and writes 16 bytes at y and reads 64 bytes at data and at powers and the 16-byte mask at table; the caller has seen PCLMULQDQ and SSSE3"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 2669,
      "column": 1,
      "reason": "reads the stack pointer register after one balanced push; no memory is read"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 2685,
      "column": 1,
      "reason": "the caller owns count readable bytes at source and count writable bytes at target; an overlap has target below source"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 2706,
      "column": 1,
      "reason": "the caller owns count readable bytes at source and count writable bytes at target, and count is 1 through 3"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 2729,
      "column": 1,
      "reason": "the caller owns count readable bytes at source and count writable bytes at target, and count is 4 through 7"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 2744,
      "column": 1,
      "reason": "the caller owns count readable bytes at source and count writable bytes at target, and count is 8 through 16"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 2759,
      "column": 1,
      "reason": "the caller owns count readable bytes at source and count writable bytes at target, and count is 16 through 32"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 2774,
      "column": 1,
      "reason": "the caller owns count readable bytes at source and count writable bytes at target, and count is 32 through 64"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 2793,
      "column": 1,
      "reason": "the caller owns count readable bytes at source and count writable bytes at target, and count is 64 through 128"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 2822,
      "column": 1,
      "reason": "the caller owns 64 readable bytes at source and 64 writable bytes at target"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 2840,
      "column": 1,
      "reason": "the caller holds 64 readable bytes at left and at right"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 2869,
      "column": 1,
      "reason": "the caller holds the 32 bytes at at readable"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 2887,
      "column": 1,
      "reason": "the caller owns count writable words starting at target"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 2907,
      "column": 1,
      "reason": "the caller owns count writable bytes at target, and count is 1 through 3"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 2923,
      "column": 1,
      "reason": "the caller owns count writable bytes at target, and count is 4 through 7"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 2935,
      "column": 1,
      "reason": "the caller owns count writable bytes at target, and count is 8 through 16"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 2946,
      "column": 1,
      "reason": "the caller owns count writable bytes at target, and count is 16 through 32"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 2959,
      "column": 1,
      "reason": "the caller owns count writable bytes at target, and count is 32 through 64"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 2976,
      "column": 1,
      "reason": "the caller owns count writable bytes at target, and count is 64 through 128"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 3002,
      "column": 1,
      "reason": "the caller owns 64 writable bytes at target"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 3018,
      "column": 1,
      "reason": "the caller owns count writable bytes at target"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 3033,
      "column": 1,
      "reason": "reads one byte from a live readable mapped address supplied by the caller"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 3040,
      "column": 1,
      "reason": "writes one byte to a live writable mapped address supplied by the caller"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 3051,
      "column": 1,
      "reason": "bytes lends length readable bytes; the second iovec lends a stack-local word; writev retains neither pointer and every push is balanced"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 3088,
      "column": 1,
      "reason": "the syscall reads the four stack words of the action and writes the old action at `old` when non-zero; it retains no pointer and all pushes are balanced before return"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 3134,
      "column": 1,
      "reason": "the syscall reads one stack word and writes another; it retains no pointer and all pushes are balanced before return"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 3165,
      "column": 1,
      "reason": "the calling thread is attached and GS points at its live Jet TCB"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 3176,
      "column": 1,
      "reason": "a get writes one initialized aligned stack word only during this syscall; a set installs `value` as the segment base; no TLS or heap is read"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 3207,
      "column": 1,
      "reason": "base is a live self-addressed Jet TCB the calling thread runs on until the next switch, and the kernel enabled FSGSBASE"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 3221,
      "column": 1,
      "reason": "only a signal restorer's own frame calls this, on the stack its handler returned to"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 3239,
      "column": 1,
      "reason": "save is a writable word the resumer reads; target is a stack this switch or a fresh fiber seed left, owned by no running thread"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 3264,
      "column": 1,
      "reason": "atomically adds to one aligned live word and returns its previous value"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 3277,
      "column": 1,
      "reason": "atomically exchanges one aligned live word; xchg has an implicit full barrier"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 3290,
      "column": 1,
      "reason": "calls executable System V code with one raw word argument"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 3303,
      "column": 1,
      "reason": "calls a Jet closure's code with the live closure header and one raw word argument"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 3321,
      "column": 1,
      "reason": "calls C code; the caller vouches for the code and its word-argument System V signature"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 3348,
      "column": 1,
      "reason": "raw clone child runs only Jet/syscall code, never Rust or musl; supplied stack contains entry and argument"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 3389,
      "column": 1,
      "reason": "calls checked System V Unit code; the caller lends one live raw machine-word argument"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 3401,
      "column": 1,
      "reason": "calls checked System V Unit code; the caller vouches for both raw machine-word arguments"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 3415,
      "column": 1,
      "reason": "calls checked System V Unit code; the caller vouches for all three raw machine-word arguments"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 3431,
      "column": 1,
      "reason": "calls a checked native runtime callback with one machine-word argument"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 3444,
      "column": 1,
      "reason": "calls a checked native runtime callback with two machine-word arguments"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 3459,
      "column": 1,
      "reason": "calls a checked native runtime callback with three machine-word arguments"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 3476,
      "column": 1,
      "reason": "calls a checked native runtime callback with four machine-word arguments"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 3495,
      "column": 1,
      "reason": "calls a checked native runtime callback with five machine-word arguments"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 3518,
      "column": 1,
      "reason": "calls a checked System V void(void) process entry that remains executable for the entire call"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetBackend/Source/OS/Linux.jet",
      "line": 3536,
      "column": 1,
      "reason": "calls machine code; the caller vouches for its three-word System V signature"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetCLI/Source/CLI/Host.jet",
      "line": 3113,
      "column": 9,
      "reason": "I2: jet alone among Jet programs ends a Jet defect with status 101, which process.exit maps to 1 for every program, so its ICE exit takes the unmapped process exit"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetCLI/Source/CLI/SessionSocket.jet",
      "line": 139,
      "column": 1,
      "reason": "caller provides a live mapped buffer with at least 4 writable bytes at addr"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetCLI/Source/CLI/SessionSocket.jet",
      "line": 148,
      "column": 1,
      "reason": "caller provides a live mapped buffer with at least 2 writable bytes at addr"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetCLI/Source/CLI/SessionSocket.jet",
      "line": 155,
      "column": 1,
      "reason": "caller provides a live mapped buffer with at least 4 readable bytes at addr"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetCLI/Source/CLI/SessionSocket.jet",
      "line": 165,
      "column": 1,
      "reason": "caller provides a live mapped buffer with at least 2 readable bytes at addr"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetCLI/Source/CLI/SessionSocket.jet",
      "line": 180,
      "column": 1,
      "reason": "caller provides a live mapped buffer of size `cap` >= `path.bytes().len() + 1`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetCLI/Source/CLI/SessionSocket.jet",
      "line": 197,
      "column": 5,
      "reason": "buf is a freshly mapped 4096-byte writable page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetCLI/Source/CLI/SessionSocket.jet",
      "line": 215,
      "column": 5,
      "reason": "buf is a freshly mapped 4096-byte writable page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetCLI/Source/CLI/SessionSocket.jet",
      "line": 233,
      "column": 5,
      "reason": "buf is a freshly mapped 4096-byte writable page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetCLI/Source/CLI/SessionSocket.jet",
      "line": 253,
      "column": 5,
      "reason": "buf is a freshly mapped 4096-byte writable page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetCLI/Source/CLI/SessionSocket.jet",
      "line": 291,
      "column": 9,
      "reason": "reading 32 filled random bytes from mapped page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetCLI/Source/CLI/SessionSocket.jet",
      "line": 352,
      "column": 1,
      "reason": "caller provides a live mapped sockaddr_un page with at least 110 writable bytes"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetCLI/Source/CLI/SessionSocket.jet",
      "line": 370,
      "column": 5,
      "reason": "buf is a freshly mapped 4096-byte writable page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetCLI/Source/CLI/SessionSocket.jet",
      "line": 425,
      "column": 5,
      "reason": "buf is a freshly mapped 4096-byte writable page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetCLI/Source/CLI/SessionSocket.jet",
      "line": 486,
      "column": 5,
      "reason": "buf is a freshly mapped 4096-byte writable page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetCLI/Source/CLI/SessionSocket.jet",
      "line": 517,
      "column": 5,
      "reason": "getsockopt(SO_PEERCRED) into a live mapped ucred buffer"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetCLI/Source/CLI/SessionSocket.jet",
      "line": 539,
      "column": 5,
      "reason": "the 8-byte sigset goes at the start of the fresh page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetCLI/Source/CLI/SessionSocket.jet",
      "line": 571,
      "column": 5,
      "reason": "buf is a freshly mapped 4096-byte page holding up to 3 pollfd structs"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetCLI/Source/CLI/SessionSocket.jet",
      "line": 607,
      "column": 13,
      "reason": "reading revents fields of up to 3 pollfd structs from mapped page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetCLI/Source/CLI/SessionWire.jet",
      "line": 101,
      "column": 5,
      "reason": "buf holds `got` readable bytes from os_read_i64 within its mapped page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetCLI/Source/CLI/SessionWire.jet",
      "line": 174,
      "column": 9,
      "reason": "buf holds `chunk_cap` writable bytes and `step <= chunk_cap`"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 324,
      "column": 5,
      "reason": "the root and span tables are process-lifetime mappings, zero where nothing is registered, whose aligned words are read atomically on x86"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 355,
      "column": 5,
      "reason": "the caller holds the page lock, which serializes every table write; a fresh table is zero-filled before the aligned store that publishes it"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 380,
      "column": 5,
      "reason": "the root and span tables of the range are mapped for the process's lifetime, and each unit's aligned word is written only by the range's owner"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 510,
      "column": 9,
      "reason": "row is the running TCB's own run stack of this class, and the link word of a run on it is this thread's alone"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 585,
      "column": 5,
      "reason": "row is the running TCB's own run stack of this class, and the ended run's link word is no other thread's"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 759,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists; the fresh state page is private to initialization, which precedes every allocation"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 776,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 805,
      "column": 5,
      "reason": "initialization wrote the arena table word once, before any allocation"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 824,
      "column": 5,
      "reason": "GS:0 is the attached thread's TCB or, unattached, the readable zero word; an unattached thread only reads its stack pointer register"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 847,
      "column": 9,
      "reason": "the live totals are process-lifetime arena words; the quiescent caller needs no lock to read them"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 876,
      "column": 5,
      "reason": "root is an aligned lock word in the process-lifetime state mapping; CAS/xchg acquire all metadata it protects and the futex wait only reads that word"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 897,
      "column": 5,
      "reason": "the calling thread holds this lock; xchg publishes its completed metadata updates and reports sleepers, and the futex wake only names the word"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 946,
      "column": 5,
      "reason": "slab and its linked neighbors are live heap-owned headers protected by the held heap lock"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 964,
      "column": 5,
      "reason": "head and slab are live heap-owned metadata protected by the held heap lock"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1204,
      "column": 5,
      "reason": "the slab is this arena's alone: fresh from its region or off the free-slab stack; the held arena lock excludes all list readers"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1248,
      "column": 5,
      "reason": "the held arena lock protects the class list, the slab's free links, carve word and live count, the retained count and the arena live total; row is the caller's exclusive cache row; the blocks leave the slab before any caller sees them"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1297,
      "column": 5,
      "reason": "the held arena lock protects the slab's free links, carve word, live count, class list, retained count and live total; the block is no longer any payload or cache entry"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1330,
      "column": 5,
      "reason": "the held arena lock makes the arena's scratch row exclusive; it is emptied again before the lock is released"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1339,
      "column": 5,
      "reason": "block is this caller's exclusive block; its two cached words are read before the payload header overwrites them"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1354,
      "column": 5,
      "reason": "row is this thread's private cache row"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1372,
      "column": 5,
      "reason": "row is this thread's private cache row; the flag is idempotent: every writer stores the same 1"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1387,
      "column": 5,
      "reason": "row is this thread's private cache row and block its cached head; both cached words are read before the payload header overwrites them"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1402,
      "column": 5,
      "reason": "row is this thread's private cache row; each cached block's slab is live while the block is cached, so its arena word is readable, and the block returns under that arena's lock"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1434,
      "column": 9,
      "reason": "row is one of this thread's eight private cache rows"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1457,
      "column": 5,
      "reason": "tcb is a live TCB whose eight cache rows start at @320"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1466,
      "column": 9,
      "reason": "row is one of the TCB's eight cache rows, which only the thread running on it touches"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1491,
      "column": 13,
      "reason": "row is one of the running TCB's eight private cache rows"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1534,
      "column": 9,
      "reason": "row is one of the switched-out fiber's eight cache rows, which no thread runs on now"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1625,
      "column": 9,
      "reason": "row is one of the running TCB's kept-mapping rows, which only the thread running on it touches"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1647,
      "column": 9,
      "reason": "row is one of the running TCB's kept-mapping rows, which only the thread running on it touches"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1665,
      "column": 5,
      "reason": "the shard's lock owns its class lists; the mapping's first word is no live payload once it is freed"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1736,
      "column": 13,
      "reason": "the shard's lock owns its class lists and their link words"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1779,
      "column": 5,
      "reason": "pointer's two header words and the aligned payload are wholly within this page-rounded class mapping"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1802,
      "column": 5,
      "reason": "pointer is a live direct allocation of exactly `size` bytes at align 1 whose two header words name its mapping and the mapping's bytes; the mode and tracked-count words are aligned words read atomically on x86, as alloc_reserve and alloc_untrack read them; a refused mremap leaves the mapping as it was"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1840,
      "column": 9,
      "reason": "row is this thread's private cache row"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1858,
      "column": 5,
      "reason": "the caller holds the policy lock and cell is a counter in alloc_root"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1870,
      "column": 5,
      "reason": "the aligned mode word is read atomically on x86; system allocation needs no policy lock"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1876,
      "column": 5,
      "reason": "the policy lock exclusively owns the mode, cap and accounting words"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1905,
      "column": 5,
      "reason": "the policy lock exclusively owns live bytes; restoration does not erase outstanding tracked blocks"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1919,
      "column": 5,
      "reason": "the held policy lock serializes all native allocator configuration and reservations"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1936,
      "column": 5,
      "reason": "the policy lock serializes restoration with native reserve and free; tracked blocks remain in the side table"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1950,
      "column": 5,
      "reason": "the policy lock protects this bounded fact word in alloc_root"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1965,
      "column": 5,
      "reason": "the private raw-heap node is fully initialized before linking under the policy/tracker lock"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1978,
      "column": 5,
      "reason": "the process-lifetime tracker count is an aligned x86 word; a zero count avoids any lookup or lock"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 1985,
      "column": 5,
      "reason": "the policy/tracker lock exclusively owns all side-table links and count"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 2290,
      "column": 5,
      "reason": "reads the stack pointer register only; nothing is dereferenced"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 2607,
      "column": 13,
      "reason": "GS:0 is the attached thread's TCB or, unattached, the readable zero word (thread_base); the aligned mode word is read atomically on x86, as alloc_reserve reads it; row is this thread's private cache row (TCB @320 + 16 per class, alloc_cache_row) and block its cached head, whose two cached words are read before the payload header overwrites them; an align <= 8 payload at block + 16 is aligned because blocks start 32-aligned"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 2676,
      "column": 13,
      "reason": "as in jet_rt_alloc: GS:0 is the attached thread's TCB or the readable zero word; the aligned mode word is read atomically on x86; row is this thread's private cache row and block its cached head, whose two cached words are read before the payload header overwrites them; an align <= 8 payload at block + 16 is aligned because blocks start 32-aligned"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 2707,
      "column": 13,
      "reason": "GS:0 is the attached thread's TCB or, unattached, the readable zero word (thread_base); the tracked count and the page-map root are aligned words read atomically, as alloc_untrack and alloc_page_region read them; row is this thread's private cache row; the lowering frees exactly once with the allocation's original layout, so the payload header is read before the block's cached words overwrite it"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 2761,
      "column": 17,
      "reason": "GS:0 is the attached thread's TCB or, unattached, the readable zero word (thread_base); the aligned mode word is read atomically on x86, as alloc_reserve reads it; row is this thread's private cache row of the size's class and block its cached head, whose two cached words are read before the payload header overwrites them; the payload at block + 16 is 8-aligned because blocks start 32-aligned"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 2793,
      "column": 21,
      "reason": "GS:0 is the attached thread's TCB or, unattached, the readable zero word (thread_base); the tracked count and the page-map root are aligned words read atomically, as alloc_untrack and alloc_page_region read them; row is this thread's private cache row of the size's class; the lowering frees exactly once with the allocation's original layout, so both payload header words are read before the block's cached words overwrite them"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 2830,
      "column": 13,
      "reason": "GS:0 is the attached thread's TCB or, unattached, the readable zero word (thread_base); the aligned mode word is read atomically on x86, as alloc_reserve reads it; row is this thread's private cache row (TCB @320 + 16 per class, alloc_cache_row) and block its cached head, whose two cached words are read before the payload header overwrites them; an align <= 8 payload at block + 16 is aligned because blocks start 32-aligned"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 2870,
      "column": 17,
      "reason": "GS:0 is the attached thread's TCB or, unattached, the readable zero word (thread_base); the aligned mode word is read atomically on x86, as alloc_reserve reads it; row is this thread's private cache row of the size's class and block its cached head, whose two cached words are read before the payload header overwrites them; the payload at block + 16 is 8-aligned because blocks start 32-aligned"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 2913,
      "column": 13,
      "reason": "GS:0 is the attached thread's TCB or, unattached, the readable zero word (thread_base); the aligned mode word is read atomically on x86, as alloc_reserve reads it; row is this thread's private cache row of the size's class and block its cached head, whose two cached words are read before the payload header overwrites them; an align-1 payload at block + 16 needs no alignment"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 2941,
      "column": 13,
      "reason": "GS:0 is the attached thread's TCB or, unattached, the readable zero word (thread_base); the tracked count and the page-map root are aligned words read atomically, as alloc_untrack and alloc_page_region read them; row is this thread's private cache row of the size's class; the caller frees exactly once with the allocation's original layout, so the payload header is read before the block's cached words overwrite it"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 2979,
      "column": 9,
      "reason": "row is this thread's private cache row; the lowering frees exactly once with the allocation's original layout, so the payload header is read before the block's cached words overwrite it"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 2995,
      "column": 5,
      "reason": "the lowering returns this still-live direct allocation with exactly its original size and alignment"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3007,
      "column": 5,
      "reason": "the caller's live payload header names its slab, whose arena word is fixed when the slab is created"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3012,
      "column": 5,
      "reason": "the lowering frees exactly once with the allocation's original layout; its slab remains live until this last payload is returned under its arena's lock"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3078,
      "column": 5,
      "reason": "the fresh state page is private to initialization, which precedes every allocation"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3083,
      "column": 5,
      "reason": "checked-heap start runs during runtime-init, before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3098,
      "column": 5,
      "reason": "the state page's stub word, written only here"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3105,
      "column": 5,
      "reason": "the fresh stub page is private until its address is stored; it becomes read+execute before any call"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3124,
      "column": 5,
      "reason": "the frame stub (alloc_frames_start) only copies rbp to rax and returns; a missing stub leaves no chain"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3132,
      "column": 13,
      "reason": "frame is an active caller's [saved rbp][return address] pair on this thread's stack: each followed link ascends by less than 16 MiB or crosses a stack segment's bridge frame"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3137,
      "column": 9,
      "reason": "out lends count writable words: a checked block's chain words or a trap's scratch page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3152,
      "column": 5,
      "reason": "the frame stub (alloc_frames_start) only copies rbp to rax and returns; a missing stub leaves no chain"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3161,
      "column": 9,
      "reason": "frame is an active caller's [saved rbp][return address] pair on this thread's stack: each followed link ascends by less than 16 MiB or crosses a stack segment's bridge frame"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3168,
      "column": 13,
      "reason": "into lends count writable words: a host call row's site words"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3202,
      "column": 5,
      "reason": "block is this caller's fresh heap block of prefix + size + 8 bytes; every word written lies in block .. pointer + size + 8"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3244,
      "column": 5,
      "reason": "a checked payload's canary word precedes it; the quarantine lock orders racing frees of one block and guards the live list"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3258,
      "column": 5,
      "reason": "the live canary proves pointer is a checked payload whose header and tail this free now owns"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3274,
      "column": 5,
      "reason": "the quarantine lock owns the ring and its counters; every parked block is freed and owned by the quarantine"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3309,
      "column": 5,
      "reason": "aligned whole-word stores; each checked take or give loads its observer word once"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3322,
      "column": 5,
      "reason": "the observation start runs before the entry; a take links a block of the runtime's own until the entry starts the list"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3340,
      "column": 5,
      "reason": "an aligned whole-word store; a take on the observation's writer thread that loads the switch before it links no block, which its free leaves alone"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3368,
      "column": 5,
      "reason": "an aligned whole-word store; a take that loads the word before it is a take of another thread's"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3383,
      "column": 5,
      "reason": "GS:0 is the attached thread's TCB or, unattached, the readable zero word (thread_base); only an attached TCB's own-takes word is read"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3405,
      "column": 5,
      "reason": "GS:0 is the attached thread's TCB, whose own-takes word only this thread writes; an unattached thread's takes link no block, so it keeps no count"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3416,
      "column": 5,
      "reason": "pointer is this take's fresh checked payload, whose freeing-chain words are unused while it lives; the held quarantine lock guards the list and its blocks' link words"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3429,
      "column": 5,
      "reason": "the live canary proves pointer a checked payload; the held quarantine lock guards the list and its blocks' link words"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3447,
      "column": 5,
      "reason": "the held quarantine lock guards the count"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3465,
      "column": 1,
      "reason": "pointer is 0 or a tracked live payload of the held live list"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3475,
      "column": 1,
      "reason": "pointer is a tracked live payload of the held live list"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3486,
      "column": 1,
      "reason": "the caller holds the live list (alloc_check_track_hold), or is a snapshot's forked child, whose one thread is the holder, and puts the head back before it lets the list go"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3498,
      "column": 5,
      "reason": "the frame stub (alloc_frames_start) only copies rbp to rax and returns; a missing stub leaves no chain"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3504,
      "column": 5,
      "reason": "frame is this call's live [saved rbp][return address] pair on this thread's stack"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3512,
      "column": 5,
      "reason": "the freeing caller owns size payload bytes at pointer"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3527,
      "column": 5,
      "reason": "pointer is a parked checked payload owned by the quarantine; its header, payload and tail stay mapped until retired"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3554,
      "column": 5,
      "reason": "the freed canary proved the checked header"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3563,
      "column": 5,
      "reason": "pointer is an inspected parked checked payload; its header still names the enclosing block and layout"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3648,
      "column": 5,
      "reason": "the quarantine lock owns the ring and its counters"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3798,
      "column": 5,
      "reason": "the held quarantine lock guards the live list and its blocks' link words"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3834,
      "column": 5,
      "reason": "sorted is this walk's fresh mapping of count entries; the held lock guards the list"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3848,
      "column": 9,
      "reason": "index is below count: its entry, its mark and the stack's next slot lie in the walk's mapping, and its block is a live payload of the held list"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3861,
      "column": 5,
      "reason": "the held quarantine lock guards the head, which goes back below"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3867,
      "column": 5,
      "reason": "image is a read-only private mapping of this executable's ELF64 file; its program header table lies inside it"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3877,
      "column": 9,
      "reason": "each program header lies inside the image's table"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3889,
      "column": 5,
      "reason": "the head this walk took from the live list goes back before the list is let go"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3899,
      "column": 9,
      "reason": "the held registry mutex guards its live-TCB list"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3907,
      "column": 13,
      "reason": "at + 1 is below the live-TCB list's length"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3925,
      "column": 9,
      "reason": "the stack and index words lie in this walk's mapping"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3967,
      "column": 9,
      "reason": "slot is a word of a loaded writable segment, of a runtime root or TCB, or of a live payload of the held list"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 3991,
      "column": 9,
      "reason": "middle is below count, an entry of the witness's index"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 4001,
      "column": 5,
      "reason": "found is below count; its entry, mark and the stack's next slot lie in the witness's mapping"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 4223,
      "column": 9,
      "reason": "index is below count; its entry and mark lie in the witness's mapping"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 4244,
      "column": 9,
      "reason": "index is below count; its entry and mark lie in the witness's mapping"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 4252,
      "column": 17,
      "reason": "other is below count; its entry and mark lie in the witness's mapping, and its block is a live payload of the held list"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 4286,
      "column": 1,
      "reason": "first and second are live payloads of the held list"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 4359,
      "column": 5,
      "reason": "path is a fresh private page; the image is mapped read-only and only read"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 4386,
      "column": 5,
      "reason": "image is a read-only private mapping of this executable's ELF64 file; its program header table lies inside it"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 4415,
      "column": 9,
      "reason": "image is a read-only private mapping of this executable's ELF64 file; every offset read comes from its own section and symbol tables"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 4458,
      "column": 9,
      "reason": "words lends count readable chain words"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Alloc.jet",
      "line": 4504,
      "column": 9,
      "reason": "the live canary proved the checked header"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Authority.jet",
      "line": 405,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/CABISession.jet",
      "line": 21,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/CABISession.jet",
      "line": 27,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Channel.jet",
      "line": 76,
      "column": 5,
      "reason": "channel_value is freshly allocated and unpublished"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Channel.jet",
      "line": 101,
      "column": 5,
      "reason": "last channel refcount dropped to zero; channel_value is exclusively owned"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Channel.jet",
      "line": 146,
      "column": 5,
      "reason": "channel_ledger_drop runs only from channel_release with exclusive ownership"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Channel.jet",
      "line": 166,
      "column": 5,
      "reason": "caller holds the channel mutex"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Channel.jet",
      "line": 181,
      "column": 5,
      "reason": "caller holds the channel mutex"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Channel.jet",
      "line": 192,
      "column": 5,
      "reason": "caller holds the channel mutex"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Channel.jet",
      "line": 203,
      "column": 5,
      "reason": "caller holds the channel mutex"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Channel.jet",
      "line": 214,
      "column": 5,
      "reason": "caller holds the channel mutex"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Channel.jet",
      "line": 250,
      "column": 5,
      "reason": "caller holds the channel mutex"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Channel.jet",
      "line": 291,
      "column": 5,
      "reason": "an idempotent flag: every writer stores the same 1"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Channel.jet",
      "line": 312,
      "column": 5,
      "reason": "channel mutex is held for channel_senders"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Channel.jet",
      "line": 378,
      "column": 5,
      "reason": "caller holds the channel mutex"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Channel.jet",
      "line": 396,
      "column": 5,
      "reason": "caller holds the channel mutex"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Channel.jet",
      "line": 422,
      "column": 5,
      "reason": "caller holds the channel mutex"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Channel.jet",
      "line": 442,
      "column": 5,
      "reason": "caller holds the channel mutex"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Channel.jet",
      "line": 474,
      "column": 5,
      "reason": "channel mutex is held for channel_select_remove"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Channel.jet",
      "line": 517,
      "column": 5,
      "reason": "node is freshly allocated and unpublished"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/CompilerHost.jet",
      "line": 12,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/CompilerMapped.jet",
      "line": 92,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/CompilerMapped.jet",
      "line": 730,
      "column": 9,
      "reason": "written under the map registry mutex, before any lease can name a slot"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Comptime.jet",
      "line": 18,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/ComptimeServe.jet",
      "line": 107,
      "column": 5,
      "reason": "the filter is installed once, on the image's only thread, before any call it traps"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/ComptimeServe.jet",
      "line": 153,
      "column": 13,
      "reason": "the step word is set on the image's only serving thread, before the call that spends it"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/ComptimeServe.jet",
      "line": 201,
      "column": 13,
      "reason": "the compiler admits between calls of the one thread it drives; the handler only reads the flag"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/ComptimeServe.jet",
      "line": 216,
      "column": 5,
      "reason": "the serve entry runs once, on the image's only thread, before it serves"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Context.jet",
      "line": 1262,
      "column": 5,
      "reason": "an idempotent install: every writer stores the same code address"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Coverage.jet",
      "line": 37,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/CryptoAES.jet",
      "line": 26,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/CryptoAES.jet",
      "line": 71,
      "column": 5,
      "reason": "the caller holds (rounds + 1) round keys at keys and four blocks at src, mask and out"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/CryptoAES.jet",
      "line": 99,
      "column": 5,
      "reason": "the caller holds (rounds + 1) round keys at keys and one block at src, pre, post, out and chain"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/CryptoAES.jet",
      "line": 242,
      "column": 5,
      "reason": "y and h hold one block, the range check keeps every block inside the length borrowed bytes, and the powers table holds four"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/CryptoEntropy.jet",
      "line": 23,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Deadline.jet",
      "line": 20,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/DevState.jet",
      "line": 47,
      "column": 5,
      "reason": "the entry restores its cells before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/DevState.jet",
      "line": 174,
      "column": 9,
      "reason": "only the entry's restores, before any other thread, grow the table"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/DevState.jet",
      "line": 186,
      "column": 5,
      "reason": "only the entry's restores, before any other thread, add cells"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/DevState.jet",
      "line": 203,
      "column": 9,
      "reason": "only the entry's restores, before any other thread, grow the holder table"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/DevState.jet",
      "line": 211,
      "column": 5,
      "reason": "only the entry's restores, before any other thread, add holders"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/DevState.jet",
      "line": 223,
      "column": 5,
      "reason": "the entry restores its holders before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/DynCodec.jet",
      "line": 137,
      "column": 9,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/DynCodec.jet",
      "line": 167,
      "column": 9,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/FFICallback.jet",
      "line": 56,
      "column": 9,
      "reason": "published under thread_tls_registry lock and never freed"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Fault.jet",
      "line": 67,
      "column": 5,
      "reason": "the image's entry calls this before it starts any other thread"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Fault.jet",
      "line": 86,
      "column": 9,
      "reason": "jet_rt_main calls this on the main thread before the entry runs"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Fault.jet",
      "line": 120,
      "column": 5,
      "reason": "stack is a fresh private mapping; sigaltstack copies its first three words (ss_sp, ss_flags, ss_size)"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Fault.jet",
      "line": 140,
      "column": 5,
      "reason": "stack is this thread's registered alternate stack, unused outside a handler; sigaltstack copies its first three words"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Fault.jet",
      "line": 251,
      "column": 5,
      "reason": "stub is a fresh private page that holds `mov rax, rbp; ret` and becomes read+execute before the call"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Fault.jet",
      "line": 263,
      "column": 5,
      "reason": "frame is an active caller's [saved rbp][return address] pair on this thread's stack"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Fault.jet",
      "line": 271,
      "column": 5,
      "reason": "each followed link ascends by less than 16 MiB or crosses a stack segment's bridge frame, so frame stays on this thread's chain"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Fault.jet",
      "line": 323,
      "column": 9,
      "reason": "path is a fresh private page; the executable is mapped read-only and only read"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Fault.jet",
      "line": 557,
      "column": 5,
      "reason": "image is a read-only mapping of this executable's ELF64 file; every offset read comes from its own header and section table"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Fault.jet",
      "line": 643,
      "column": 9,
      "reason": "frame is an active caller's [saved rbp][return address] pair on this thread's stack"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Fault.jet",
      "line": 656,
      "column": 9,
      "reason": "each followed link ascends by less than 16 MiB or crosses a stack segment's bridge frame, so frame stays on this thread's chain"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Fault.jet",
      "line": 731,
      "column": 9,
      "reason": "block + 12 is inside this block, which lies in the read-only table"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Fault.jet",
      "line": 838,
      "column": 5,
      "reason": "at lies in a mapping the trace reads: the executable's read-only ELF header, program or section table, notes or location table, or the page the host's frames were written to"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/FaultAllocation.jet",
      "line": 21,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/FaultSchedule.jet",
      "line": 37,
      "column": 9,
      "reason": "an idempotent install: every writer stores the same code address"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Fiber.jet",
      "line": 133,
      "column": 5,
      "reason": "the carrier saved its stack at carrier+16 when it switched to this fiber and runs nothing else until this switch resumes it"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Fiber.jet",
      "line": 232,
      "column": 9,
      "reason": "base is a live self-addressed TCB this carrier runs on until its next switch, and the kernel reported FSGSBASE"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Fiber.jet",
      "line": 268,
      "column": 9,
      "reason": "the fiber's saved stack is owned by no running thread: it is fresh, pooled or committed PARKED/RUNNABLE, and this carrier alone took it"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Fiber.jet",
      "line": 354,
      "column": 9,
      "reason": "an idempotent install: every writer stores 1, and a carrier that read the old 0 left its slice unstamped, which the read below stamps"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Fiber.jet",
      "line": 481,
      "column": 13,
      "reason": "written once, under the scheduler root lock, before any fiber can wait; a reader sees 0 (no fiber waiter exists) or the lot"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/FilesWalk.jet",
      "line": 66,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Host.jet",
      "line": 58,
      "column": 5,
      "reason": "runtime startup publishes the root before any program thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Host.jet",
      "line": 130,
      "column": 5,
      "reason": "cpuid only reports processor identification"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Host.jet",
      "line": 148,
      "column": 5,
      "reason": "jet debug patches host_stdout_direct out of band through X64_DEBUG_EVAL_STORAGE"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Host.jet",
      "line": 459,
      "column": 5,
      "reason": "an idempotent install: every writer stores the same code address"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/HostDBVfs.jet",
      "line": 400,
      "column": 5,
      "reason": "serialized under Core/DB init_os_trace exclusive guard"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/HostDescriptors.jet",
      "line": 40,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/HostHeldDirectory.jet",
      "line": 19,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/HostNetPoller.jet",
      "line": 45,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/HostParallelism.jet",
      "line": 559,
      "column": 9,
      "reason": "the probe answer is fixed for the process; a racing probe stores the same word"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/HostParallelism.jet",
      "line": 574,
      "column": 9,
      "reason": "xgetbv only reports the OS-enabled state, which CPUID.1:ECX has just shown the OS reports (OSXSAVE)"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/HostStartup.jet",
      "line": 43,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/HostStartup.jet",
      "line": 104,
      "column": 5,
      "reason": "host argument registration is single-threaded and precedes user code"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/HostStartup.jet",
      "line": 114,
      "column": 5,
      "reason": "host argument registration is single-threaded and precedes user code"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/HostStartup.jet",
      "line": 146,
      "column": 5,
      "reason": "registration is single-threaded and precedes user code"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/HostStartup.jet",
      "line": 225,
      "column": 5,
      "reason": "the index is published once: by single-threaded registration, or inside host_environment_require's once before it completes"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/HostStartupOutputFacts.jet",
      "line": 113,
      "column": 5,
      "reason": "Host startup already initialized its process-lifetime mapping; the held lock owns ioctl scratch32..47 and FIRST raw lookup only borrows the immutable captured index"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/HostTime.jet",
      "line": 19,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/HostTiming.jet",
      "line": 28,
      "column": 9,
      "reason": "the probe answer is fixed for the process; a racing probe stores the same word"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Int.jet",
      "line": 481,
      "column": 13,
      "reason": "the final owner has reached zero; the remaining shared hazard domain decides immediate free or retirement"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/IntHazard.jet",
      "line": 21,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/JourneyTLS.jet",
      "line": 26,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/LeakWitness.jet",
      "line": 84,
      "column": 5,
      "reason": "one-time publication of lazily mapped witness state page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/LogicalEnvironment.jet",
      "line": 123,
      "column": 5,
      "reason": "host argument registration is single-threaded and precedes user code"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Main.jet",
      "line": 27,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Main.jet",
      "line": 56,
      "column": 5,
      "reason": "an idempotent install: every writer stores the same code address"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Main.jet",
      "line": 72,
      "column": 5,
      "reason": "an idempotent flag: every writer stores the same 1"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Main.jet",
      "line": 87,
      "column": 5,
      "reason": "a whole-word setting: each setter stores one aligned word and the last setter wins, which is what setting it means"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Main.jet",
      "line": 133,
      "column": 5,
      "reason": "an idempotent install: every writer stores the same code address"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Main.jet",
      "line": 139,
      "column": 5,
      "reason": "an idempotent install: every writer stores the same code address"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Main.jet",
      "line": 148,
      "column": 5,
      "reason": "an idempotent install: every writer stores the same code address"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Main.jet",
      "line": 229,
      "column": 5,
      "reason": "only the main thread running jet_rt_main writes its root control"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Main.jet",
      "line": 321,
      "column": 5,
      "reason": "only the main thread running jet_rt_main writes its root control"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Main.jet",
      "line": 325,
      "column": 5,
      "reason": "an idempotent install: every writer stores the same code address"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Main.jet",
      "line": 337,
      "column": 5,
      "reason": "only the main thread running jet_rt_main writes its root control"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Main.jet",
      "line": 364,
      "column": 5,
      "reason": "the entry has returned and drained its workers; only the main thread runs here"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/MemRegistry.jet",
      "line": 22,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/NativeLayoutABI.jet",
      "line": 112,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/NativeLayoutText.jet",
      "line": 62,
      "column": 5,
      "reason": "runtime-init (jet_rt_layout_init) runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Observe.jet",
      "line": 29,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Observe.jet",
      "line": 35,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Observe.jet",
      "line": 235,
      "column": 5,
      "reason": "an idempotent flag: every writer stores the same 1"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Observe.jet",
      "line": 485,
      "column": 9,
      "reason": "an idempotent install: every writer stores the same code address"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/ObserveLive.jet",
      "line": 83,
      "column": 9,
      "reason": "an idempotent install: every writer stores the same code address"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/ObserveLive.jet",
      "line": 182,
      "column": 9,
      "reason": "an idempotent install: every writer stores the same code address"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/ObserveLive.jet",
      "line": 232,
      "column": 9,
      "reason": "an idempotent install: every writer stores the same code address"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/ObserveLive.jet",
      "line": 712,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 711,
      "column": 5,
      "reason": "the observation start runs before the timer whose handler reads these is armed"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 729,
      "column": 9,
      "reason": "no timer is armed yet, so no handler reads these before they are set"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 743,
      "column": 9,
      "reason": "no timer is armed, so no handler reads the descriptor"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 757,
      "column": 5,
      "reason": "only the exit reads it, and no exit runs before the start returns"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 819,
      "column": 5,
      "reason": "clock_gettime writes the sampler's two words of the thread-owned TCB; no pointer escapes"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 979,
      "column": 5,
      "reason": "only the observation writer changes it, under the flight recorder's lock; a starting thread reads it again after it arms"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 1024,
      "column": 5,
      "reason": "set once, before the table is published; a host call or spawn that reads perf_system 0 keeps no row"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 1305,
      "column": 9,
      "reason": "the table and the depth are set before the first sampler is armed, so no handler reads them before"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 1315,
      "column": 17,
      "reason": "no sampler is armed yet, so no thread reads the source or its period"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 1322,
      "column": 21,
      "reason": "no sampler is armed yet, so no thread reads the source"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 1331,
      "column": 13,
      "reason": "no sampler is armed yet, so no thread reads the source"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 1338,
      "column": 13,
      "reason": "no sampler is armed, so no handler reads the table"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 2577,
      "column": 5,
      "reason": "the exit and a window's close, under the flight recorder's lock, alone clear it; a handler reads it only while it holds its buffer, which the claims below order"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 2808,
      "column": 9,
      "reason": "registrations never overlap, since constructors run one at a time, and the fence below orders this store before a turn reads the tables"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 2852,
      "column": 9,
      "reason": "registrations never overlap, and a turn reads the page only once it is stored"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 2867,
      "column": 5,
      "reason": "the observation start, before the entry, and then its writer store the same roots"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 2883,
      "column": 9,
      "reason": "turns run one at a time, the observation start's before the entry and then its writer's, and a registration reads the code only after the zones word"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 2891,
      "column": 9,
      "reason": "turns run one at a time, the observation start's before the entry and then its writer's, and a zone route reads the rings' head and a registration the lock only after the zones word"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 2896,
      "column": 5,
      "reason": "turns run one at a time; the lock orders their patches with a registration's"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 3046,
      "column": 5,
      "reason": "rdtsc only reads the time-stamp counter, which the zones' calibration found invariant and enabled for this process"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 3063,
      "column": 5,
      "reason": "the first turn of zones runs alone, before it stores the zones word that every zone route reads first"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 3097,
      "column": 9,
      "reason": "x86 pause only hints that this thread is waiting in a spin loop"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 3618,
      "column": 5,
      "reason": "this thread holds the live list, or is the fork's child, whose copy of it its one thread held"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 3629,
      "column": 9,
      "reason": "block is a tracked live payload of the held live list"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 3642,
      "column": 9,
      "reason": "block is a tracked live payload of the held live list"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 3700,
      "column": 5,
      "reason": "this thread holds the live list, or is the fork's child, whose copy of it its one thread held"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 3713,
      "column": 5,
      "reason": "this thread holds the live list, or is the fork's child, whose copy of it its one thread held"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 3724,
      "column": 5,
      "reason": "this thread holds the live list, or is the fork's child, whose copy of it its one thread held"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 3729,
      "column": 9,
      "reason": "block is a tracked live payload of the held live list"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 3755,
      "column": 9,
      "reason": "block is a tracked live payload of the held live list"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 3786,
      "column": 9,
      "reason": "link is a live [saved rbp][return address] pair of this thread's frame pointer chain, above the snapshot's own frames"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 3813,
      "column": 9,
      "reason": "link is a live [saved rbp][return address] pair of this thread's frame pointer chain, above the snapshot's own frames"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 3845,
      "column": 5,
      "reason": "this thread holds the live list, or is the fork's child, whose copy of it its one thread held; the head goes back below"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 3885,
      "column": 5,
      "reason": "the head this scan took from the live list goes back before the list is let go"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 4065,
      "column": 5,
      "reason": "the observation start runs before the program's entry, whose takes read it"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 4161,
      "column": 5,
      "reason": "the held quarantine lock guards the count; every take reads it under the lock"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 4228,
      "column": 5,
      "reason": "the observation start runs before the entry, whose span closes read it"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 5009,
      "column": 5,
      "reason": "the observation start runs before the exit that reads these"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 5024,
      "column": 5,
      "reason": "the exit runs on one thread, after the start set these"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 5609,
      "column": 5,
      "reason": "the observation start runs before the timer whose handler reads these is armed"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 5794,
      "column": 9,
      "reason": "each followed link ascends by less than 16 MiB or crosses a stack segment's bridge frame, so frame stays on the thread's chain"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 5908,
      "column": 9,
      "reason": "only the observation writer opens a window, under the flight recorder's lock"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 5919,
      "column": 5,
      "reason": "only the observation writer opens a window, under the flight recorder's lock; a handler reads the descriptor once, and the buffering only while it holds its buffer (perf_samples_flush)"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 5930,
      "column": 5,
      "reason": "only the observation writer opens a window, under the flight recorder's lock"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 5962,
      "column": 5,
      "reason": "only the observation writer and the exit close a window, under the flight recorder's lock; a handler reads the descriptor once"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 6255,
      "column": 5,
      "reason": "the observation start runs before the writer and the stop that read it"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PerfSamples.jet",
      "line": 6974,
      "column": 9,
      "reason": "only the observation writer opens a window, under the flight recorder's lock, and a record reads the state only once it is stored"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/PluginHost.jet",
      "line": 1718,
      "column": 9,
      "reason": "process-lifetime plugin runtime state block, serialized under the host lock"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/ProcessExecutionCollect.jet",
      "line": 27,
      "column": 9,
      "reason": "written under the scheduler root mutex"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/ProcessSignal.jet",
      "line": 28,
      "column": 5,
      "reason": "the kernel enters this restorer only from a returning handler, on its signal frame"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/ProcessSignal.jet",
      "line": 61,
      "column": 9,
      "reason": "written under the scheduler root mutex"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/ProcessSignal.jet",
      "line": 225,
      "column": 5,
      "reason": "an idempotent install: every writer stores the same code address"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/ProcessSignal.jet",
      "line": 292,
      "column": 9,
      "reason": "written under the scheduler root mutex, after every word the handler and dispatcher read"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/ProveJournal.jet",
      "line": 104,
      "column": 5,
      "reason": "the harness main arms the journal before any test, so before any other thread reads it"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RawWords.jet",
      "line": 11,
      "column": 5,
      "reason": "address borrows an initialized aligned word in a live native layout the caller holds"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RawWords.jet",
      "line": 17,
      "column": 5,
      "reason": "address is an aligned word of native storage the caller owns or holds the lock for"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RawWords.jet",
      "line": 23,
      "column": 5,
      "reason": "address borrows an initialized byte inside the caller's live buffer"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RawWords.jet",
      "line": 29,
      "column": 5,
      "reason": "address is one exclusively owned writable byte and value is a byte"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RawWords.jet",
      "line": 34,
      "column": 1,
      "reason": "address is a valid aligned pointer to T owned or synchronized by the caller"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RawWords.jet",
      "line": 52,
      "column": 5,
      "reason": "native lowering owns both live ranges of count bytes; each leaf loads all its bytes before it stores any, and the steps run in the order the overlap requires"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RawWords.jet",
      "line": 99,
      "column": 5,
      "reason": "native lowering owns total writable bytes at target and period readable bytes at source, outside the target bytes"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RawWords.jet",
      "line": 149,
      "column": 5,
      "reason": "native lowering owns count writable bytes at target; each leaf stores only inside its class's count"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RawWords.jet",
      "line": 199,
      "column": 5,
      "reason": "C hands a NUL-terminated string at text; each 32-aligned block up to its terminator shares a page with one of its bytes"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RawWords.jet",
      "line": 217,
      "column": 5,
      "reason": "each 32-aligned block read holds a byte of the len readable bytes at data_value, and an aligned block never crosses a page"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RawWords.jet",
      "line": 269,
      "column": 5,
      "reason": "the caller (C, or the List equality's lowering) holds count readable bytes at left and at right"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RawWords.jet",
      "line": 293,
      "column": 5,
      "reason": "checked native value-returning callback; its raw argument stays valid for the synchronous call"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RawWords.jet",
      "line": 299,
      "column": 5,
      "reason": "checked native value-returning callback; both raw arguments stay valid for the synchronous call"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RawWords.jet",
      "line": 305,
      "column": 5,
      "reason": "checked unary closure adapter with borrowed environment, input and output slots"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RawWords.jet",
      "line": 311,
      "column": 5,
      "reason": "checked binary closure adapter with live environment, inputs and output slots"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RawWords.jet",
      "line": 317,
      "column": 5,
      "reason": "checked native Unit callback; its raw argument stays valid for the synchronous call"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RawWords.jet",
      "line": 323,
      "column": 5,
      "reason": "checked Unit clone callback; source remains live and target lends writable output storage"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RawWords.jet",
      "line": 329,
      "column": 5,
      "reason": "checked native entry or runtime export whose System V signature takes five words, all live for the synchronous call"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RawWords.jet",
      "line": 335,
      "column": 5,
      "reason": "checked executable System V void(void) address"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RawWords.jet",
      "line": 339,
      "column": 5,
      "reason": "checked native Unit callback; its three raw arguments stay valid for the synchronous call"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RawWords.jet",
      "line": 347,
      "column": 5,
      "reason": "checked code(box) address; the box stays live for the synchronous call"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RawWords.jet",
      "line": 353,
      "column": 5,
      "reason": "checked code(box, argument) address; the box and argument stay live for the synchronous call"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Reactive.jet",
      "line": 51,
      "column": 9,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Reactive.jet",
      "line": 58,
      "column": 9,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Reactive.jet",
      "line": 100,
      "column": 5,
      "reason": "the observer id is a label nothing reads back; a racing creator can only repeat a label"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RecordReplay.jet",
      "line": 192,
      "column": 5,
      "reason": "the observation start runs on the main thread before any task"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RecordReplay.jet",
      "line": 227,
      "column": 5,
      "reason": "the observation start runs on the main thread before any task"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RecordReplay.jet",
      "line": 271,
      "column": 5,
      "reason": "the observation start runs on the main thread before any task"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RecordReplay.jet",
      "line": 283,
      "column": 5,
      "reason": "the test harness runs one test at a time, with no task of it left"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RecordReplay.jet",
      "line": 290,
      "column": 5,
      "reason": "the test harness runs one test at a time, with no task of it left"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RouteAEncoding.jet",
      "line": 102,
      "column": 9,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RouteAFiles.jet",
      "line": 38,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RouteALog.jet",
      "line": 103,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RouteALog.jet",
      "line": 138,
      "column": 5,
      "reason": "the log start runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RouteALog.jet",
      "line": 145,
      "column": 5,
      "reason": "the entry function configures before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RouteAMath.jet",
      "line": 14,
      "column": 9,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RouteTerm.jet",
      "line": 397,
      "column": 13,
      "reason": "written under the host lock"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RouteTerm.jet",
      "line": 481,
      "column": 13,
      "reason": "core.term's ledger guard serializes every caller"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RouteTerm.jet",
      "line": 508,
      "column": 9,
      "reason": "core.term's ledger guard serializes every caller"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RouteTesting.jet",
      "line": 145,
      "column": 13,
      "reason": "written under the host lock"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/RouteTesting.jet",
      "line": 154,
      "column": 9,
      "reason": "written under the host lock"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/SHA256.jet",
      "line": 108,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/SHA256.jet",
      "line": 132,
      "column": 9,
      "reason": "the state holds eight U32 words and the block 64 readable bytes"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Scheduler.jet",
      "line": 54,
      "column": 5,
      "reason": "idempotent flags: every writer stores the same 1, the held one first"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Scheduler.jet",
      "line": 63,
      "column": 5,
      "reason": "an idempotent flag: every writer stores the same 1"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Scheduler.jet",
      "line": 77,
      "column": 5,
      "reason": "the monitor is the only thread that clears the flag; an arm it races restores it"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Scheduler.jet",
      "line": 256,
      "column": 9,
      "reason": "an idempotent install: every writer stores the same code address"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Scheduler.jet",
      "line": 456,
      "column": 5,
      "reason": "written under the scheduler root mutex"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Scheduler.jet",
      "line": 465,
      "column": 9,
      "reason": "written under the scheduler root mutex"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Scheduler.jet",
      "line": 479,
      "column": 9,
      "reason": "written under the scheduler root mutex"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Scheduler.jet",
      "line": 899,
      "column": 9,
      "reason": "an idempotent install: every writer stores the same code address"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Scheduler.jet",
      "line": 1058,
      "column": 9,
      "reason": "an idempotent install: every writer stores the same code address"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Scheduler.jet",
      "line": 1405,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Scheduler.jet",
      "line": 1777,
      "column": 5,
      "reason": "clock_gettime writes two words of thread-owned TCB scratch; no pointer escapes"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Scheduler.jet",
      "line": 2321,
      "column": 9,
      "reason": "x86 pause only hints that this thread is waiting in a spin loop"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Secret.jet",
      "line": 13,
      "column": 5,
      "reason": "address names bytes bytes of live storage the caller owns or is freeing; effectful asm stores wipe every byte before release or reuse"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Secret.jet",
      "line": 40,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Secret.jet",
      "line": 157,
      "column": 17,
      "reason": "secret is a registered live Secret header (Close unregisters before it clears); its buffer holds capacity bytes"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Secret.jet",
      "line": 198,
      "column": 17,
      "reason": "secret is a registered Secret header that stays live: only perf_flight_dump redacts, while every other thread waits in its capture, so no Close frees it; its length and data words are read"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Secret.jet",
      "line": 267,
      "column": 17,
      "reason": "secret is a registered Secret header that stays live: only perf_flight_dump redacts, while every other thread waits in its capture, so no Close frees it; its capacity and data words are read"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Secret.jet",
      "line": 318,
      "column": 5,
      "reason": "secret is fresh aligned24B storage this call owns exclusively"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Secret.jet",
      "line": 346,
      "column": 5,
      "reason": "secret is a live exclusively borrowed native24B Secret header; len/cap/data follow the native List layout and all byte owners remain inside its buffer"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Sentry.jet",
      "line": 74,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Sentry.jet",
      "line": 84,
      "column": 5,
      "reason": "the leak witness runs once every task has ended and puts sentry_root back right after the segment scan"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Sentry.jet",
      "line": 91,
      "column": 5,
      "reason": "restores sentry_root taken by sentry_witness_hide"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Sentry.jet",
      "line": 102,
      "column": 5,
      "reason": "the entry sets it before the program starts any task; every later access only reads it"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Shared.jet",
      "line": 106,
      "column": 5,
      "reason": "x86 pause only hints that this thread is waiting in a spin loop; no memory is touched"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Shared.jet",
      "line": 872,
      "column": 9,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/SharedTransactions.jet",
      "line": 20,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/SharedTransactions.jet",
      "line": 24,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/StackSegment.jet",
      "line": 115,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/StackSegment.jet",
      "line": 324,
      "column": 5,
      "reason": "the stack at top is the caller's own mapping and nothing runs on it: each entry seeds it afresh, and the entry switches back to save"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/StackSegment.jet",
      "line": 333,
      "column": 5,
      "reason": "resume is the pointer stack_enter saved on the stack it suspended, which only this switch or the fault handler's landing resumes"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/StackSegment.jet",
      "line": 343,
      "column": 1,
      "reason": "frame is a live [saved rbp][return address] pair of the calling thread's frame-pointer chain"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Sync.jet",
      "line": 12,
      "column": 5,
      "reason": "borrows an aligned live synchronization word"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Sync.jet",
      "line": 16,
      "column": 5,
      "reason": "publishes an aligned live synchronization word with x86 release ordering"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Sync.jet",
      "line": 22,
      "column": 5,
      "reason": "atomic exchange on an aligned live synchronization word"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Sync.jet",
      "line": 28,
      "column": 5,
      "reason": "atomic fetch-add on an aligned live synchronization word"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Sync.jet",
      "line": 34,
      "column": 5,
      "reason": "atomic compare-exchange on an aligned live synchronization word"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Sync.jet",
      "line": 43,
      "column": 5,
      "reason": "initializes caller-owned unpublished 4-byte word storage"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Sync.jet",
      "line": 47,
      "column": 5,
      "reason": "borrows an aligned live 4-byte atomic word"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Sync.jet",
      "line": 51,
      "column": 5,
      "reason": "atomic exchange on an aligned live 4-byte atomic word"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Sync.jet",
      "line": 55,
      "column": 5,
      "reason": "atomic fetch-add on an aligned live 4-byte atomic word"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Sync.jet",
      "line": 59,
      "column": 5,
      "reason": "atomic compare-exchange on an aligned live 4-byte atomic word"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Sync.jet",
      "line": 114,
      "column": 5,
      "reason": "the timed wait's timespec lives in this attached thread's reserved TCB scratch until the syscall returns"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Sync.jet",
      "line": 228,
      "column": 5,
      "reason": "base points into the kernel's vDSO image, mapped readable for the process lifetime"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Sync.jet",
      "line": 252,
      "column": 9,
      "reason": "an idempotent install: every writer stores the same resolved address"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Sync.jet",
      "line": 258,
      "column": 9,
      "reason": "the vDSO's clock_gettime(clockid_t, struct timespec *) writes the caller's two timespec words"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Sync.jet",
      "line": 272,
      "column": 5,
      "reason": "clock_gettime writes two words of thread-owned TCB scratch; no pointer escapes"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Sync.jet",
      "line": 281,
      "column": 5,
      "reason": "clock_gettime writes two words of thread-owned TCB scratch; no pointer escapes"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Sync.jet",
      "line": 325,
      "column": 9,
      "reason": "x86 pause only hints that this thread is waiting in a spin loop"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Sync.jet",
      "line": 383,
      "column": 5,
      "reason": "sync_sole_inflight is this sole thread's own count until sync_sole is cleared; sync_sole_end reads it only after a membarrier"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Sync.jet",
      "line": 393,
      "column": 5,
      "reason": "an elided section: only this thread has written the count since sync_sole_try"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Sync.jet",
      "line": 404,
      "column": 9,
      "reason": "an elided section: no other thread runs Jet code until it closes"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Sync.jet",
      "line": 416,
      "column": 5,
      "reason": "an elided section: only this thread has written the lock word since sync_sole_enter"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Sync.jet",
      "line": 455,
      "column": 5,
      "reason": "sync_sole only ever goes from 1 to 0 and sync_sole_drained from 0 to 1, and sync_sole_clearer names the process that cleared it"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Task.jet",
      "line": 174,
      "column": 5,
      "reason": "last task refcount dropped to zero; child is exclusively owned"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Task.jet",
      "line": 224,
      "column": 5,
      "reason": "child has not been submitted yet"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Task.jet",
      "line": 271,
      "column": 5,
      "reason": "child is freshly allocated and unpublished during task_state_new"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Task.jet",
      "line": 296,
      "column": 5,
      "reason": "child is not yet submitted; initializing identity and owned_world"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Task.jet",
      "line": 305,
      "column": 9,
      "reason": "child is not yet submitted; initializing owned_world"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Task.jet",
      "line": 940,
      "column": 9,
      "reason": "written once, zeroed first, under the TLS registry mutex"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/TerminalColor.jet",
      "line": 8,
      "column": 9,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/TerminalInput.jet",
      "line": 26,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/TestCapture.jet",
      "line": 34,
      "column": 9,
      "reason": "written under the TLS registry mutex"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/TestContracts.jet",
      "line": 31,
      "column": 5,
      "reason": "the harness main opens contracts before any test, so before any other thread observes one"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/TestSchedule.jet",
      "line": 118,
      "column": 5,
      "reason": "the test harness runs one test at a time, with no task of it left"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/TestSchedule.jet",
      "line": 127,
      "column": 5,
      "reason": "the test harness runs one test at a time, with no task of it left"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/TestSuite.jet",
      "line": 27,
      "column": 5,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/TestSuite.jet",
      "line": 89,
      "column": 5,
      "reason": "`test: fn` calls `t.run()` on the harness's main thread, before any test task exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Thread.jet",
      "line": 121,
      "column": 5,
      "reason": "every caller has attached before running Jet TLS code; an unattached thread's GS names the readable zero word, which the allocator alone treats as no TCB"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Thread.jet",
      "line": 264,
      "column": 9,
      "reason": "runtime-init runs before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Thread.jet",
      "line": 379,
      "column": 9,
      "reason": "the registry owns this live closure header whose code accepts header and one I64 value"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Thread.jet",
      "line": 505,
      "column": 5,
      "reason": "the caller transferred a System V I64->I64 code address and one argument to this thread"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Thread.jet",
      "line": 773,
      "column": 5,
      "reason": "the startup hands these over once, before the init arrays and any other thread"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Thread.jet",
      "line": 783,
      "column": 5,
      "reason": "the link's thread functions take words: the handle's live thread id word, jet_rt_thread_entry, its start record and a stack size, or a thread id"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/Thread.jet",
      "line": 1179,
      "column": 13,
      "reason": "written under the registry mutex, before any handler can run"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/UIBackends.jet",
      "line": 18,
      "column": 5,
      "reason": "a web page's module runs on one thread"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/UIBackends.jet",
      "line": 30,
      "column": 5,
      "reason": "only an attached web build records, on its one thread"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/UIBackends.jet",
      "line": 40,
      "column": 5,
      "reason": "a web page's module runs on one thread"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/UIBackends.jet",
      "line": 89,
      "column": 9,
      "reason": "written under the host lock"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/UIBackends.jet",
      "line": 102,
      "column": 9,
      "reason": "written under the host lock"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/VaultGet.jet",
      "line": 402,
      "column": 5,
      "reason": "a once latch: every writer stores the same 1, so at worst two first failures racing on two threads each warn"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/VaultTestHooks.jet",
      "line": 29,
      "column": 5,
      "reason": "written under the TLS registry mutex"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/VaultTestHooks.jet",
      "line": 34,
      "column": 5,
      "reason": "written under the TLS registry mutex"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/VaultTestHooks.jet",
      "line": 229,
      "column": 5,
      "reason": "written under the vault test backup mutex"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/World.jet",
      "line": 665,
      "column": 5,
      "reason": "the entry function sets the device store before any other thread exists"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Source/World.jet",
      "line": 738,
      "column": 5,
      "reason": "device_mutex is held"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 17,
      "column": 5,
      "reason": "the witnesses run one at a time on the main thread"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 24,
      "column": 5,
      "reason": "a failed allocator witness writes three process-static texts to stderr with raw writes, which take no heap, and terminates this isolated test process"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 45,
      "column": 5,
      "reason": "both allocations own count bytes; touching their endpoints must not alias each other or their metadata"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 104,
      "column": 5,
      "reason": "first's private header names its live slab, whose arena word is fixed"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 122,
      "column": 5,
      "reason": "the flushed cache left the slab linked at its class head; its live count and the class cell are stable while this thread is the heap's only user"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 129,
      "column": 9,
      "reason": "pointer's private header identifies its still-live slab, which must be the same mapping"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 134,
      "column": 9,
      "reason": "no other thread touches the slab or its class list"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 147,
      "column": 5,
      "reason": "first's private header holds its mapping base and length"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 229,
      "column": 9,
      "reason": "the test owns the full payload and can read its allocator header; the slab's live count and this thread's cache row hold still while it is the heap's only user"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 250,
      "column": 9,
      "reason": "the chain word remains readable until its payload is freed"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 257,
      "column": 5,
      "reason": "after all payloads are freed, the arena keeps emptied slabs linked up to ALLOC_RETAINED_EMPTY_SLABS across its classes and the class counts each it keeps; any further empty slab went onto the free-slab stack; a first slab the host's blocks share never empties, so it stays linked"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 289,
      "column": 9,
      "reason": "the test owns the full payload and keeps its chain word there"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 297,
      "column": 9,
      "reason": "the chain word remains readable until its payload is freed"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 305,
      "column": 5,
      "reason": "this thread is the heap's only user; the stack word is read once and the stacked slab's link word stays mapped"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 318,
      "column": 5,
      "reason": "the retired slab is the stack's top again; its pages were never unmapped"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 345,
      "column": 5,
      "reason": "the test owns this fresh align-8 block and its 16-byte header"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 370,
      "column": 5,
      "reason": "the test owns this fresh align-8 block of size bytes"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 378,
      "column": 5,
      "reason": "the test still owns this block"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 418,
      "column": 9,
      "reason": "the test owns the payload and keeps its chain word there"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 427,
      "column": 5,
      "reason": "row is this thread's own cache row"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 431,
      "column": 9,
      "reason": "the chain word remains readable until its payload is freed"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 437,
      "column": 9,
      "reason": "row is this thread's own cache row"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 444,
      "column": 5,
      "reason": "after the flush the row is empty"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 454,
      "column": 5,
      "reason": "row is this thread's own cache row"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 463,
      "column": 5,
      "reason": "the test owns this fresh align-8 block and its 16-byte header words"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 526,
      "column": 9,
      "reason": "the region owns its 64 KiB until its release below"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 540,
      "column": 5,
      "reason": "the region owns its 64 KiB until its release below"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 547,
      "column": 5,
      "reason": "the region owns its two units until its release below"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 554,
      "column": 5,
      "reason": "the run's pages were dropped at its release, and it stays writable for this region"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 568,
      "column": 5,
      "reason": "the region owns its two units until its release below"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet",
      "line": 603,
      "column": 5,
      "reason": "runs holds count words this test owns, and the window's link words stay mapped"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/CollectionsStopTests.jet",
      "line": 22,
      "column": 5,
      "reason": "the single-threaded fixture host owns the snapshot from a case to its check"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/CollectionsStopTests.jet",
      "line": 37,
      "column": 5,
      "reason": "the single-threaded fixture host owns the snapshot from a case to its check"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/PerfRingTests.jet",
      "line": 108,
      "column": 5,
      "reason": "the test runs on one thread and arms no sampler, so no handler reads these"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/PerfRingTests.jet",
      "line": 197,
      "column": 5,
      "reason": "the test runs on one thread and arms no sampler, so no handler reads these"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet",
      "line": 19,
      "column": 5,
      "reason": "header is fresh aligned24B storage owned by the test; data owns cap times the host U8 stride bytes or is zero for an empty List"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet",
      "line": 31,
      "column": 5,
      "reason": "the pointer is a live small allocation; this isolated test is the sole allocator user and can inspect its slab's class metadata"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet",
      "line": 47,
      "column": 5,
      "reason": "input and secret are distinct live headers; adoption leaves one live buffer owner and borrowed bytes alias only that parent's header"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet",
      "line": 68,
      "column": 5,
      "reason": "the test owns data and checks the initialized U8 slots, including epoch padding, before any release"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet",
      "line": 79,
      "column": 5,
      "reason": "secret still owns its live24B header after Close; the buffer was released, and no pointer into it is used"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet",
      "line": 91,
      "column": 5,
      "reason": "each block is a fresh live allocation this witness owns exclusively and chains through its first word; reused is the newly allocated buffer, not a read of freed storage"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet",
      "line": 140,
      "column": 5,
      "reason": "data is this test's live List allocation; every capacity byte is dirtied before the wipe"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet",
      "line": 148,
      "column": 5,
      "reason": "the same live allocation remains exclusively owned while this test checks all wiped bytes"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet",
      "line": 168,
      "column": 5,
      "reason": "data is this test's fresh live allocation of bytes bytes"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet",
      "line": 179,
      "column": 5,
      "reason": "frozen is a live Secret header over its own buffer"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet",
      "line": 193,
      "column": 5,
      "reason": "data is still untouched after closing the Secret copied from a frozen header"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet",
      "line": 242,
      "column": 5,
      "reason": "both buffers are this test's fresh live allocations of bytes bytes"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet",
      "line": 259,
      "column": 5,
      "reason": "the single-threaded fixture host owns the kept Secret from the entry to its ended check"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet",
      "line": 282,
      "column": 5,
      "reason": "kept is the live Secret header the entry registered and kept_data its live buffer; the process end only zeroed the buffer"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet",
      "line": 295,
      "column": 5,
      "reason": "this isolated native witness writes its17B success literal without introducing any text or collection runtime dependency"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetSema/Tests/Fixtures/GlobalStateExportSafety.fixture/ExportSafety.jet",
      "line": 10,
      "column": 5,
      "reason": "raw word"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetSema/Tests/ScalarGlobalFixtures.jet",
      "line": 33,
      "column": 5,
      "reason": "single-threaded test: plain module writes of each scalar type"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetSema/Tests/XMLCheckerRootsFixtures.jet",
      "line": 14,
      "column": 5,
      "reason": "no raw operations in this regression"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetSema/Tests/XMLCheckerRootsFixtures.jet",
      "line": 15,
      "column": 9,
      "reason": "nested tail retains its value grammar"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetTestKit/Assets/no_nix.jet",
      "line": 49,
      "column": 9,
      "reason": "the no-nix launcher passes its subject's status 101 through unchanged; process.exit would report it as 1"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetTestKit/Source/Exec.jet",
      "line": 653,
      "column": 13,
      "reason": "the testkit signals the child of its own step child, as the row's `@signal_child` asks"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetTestKit/Source/Exec.jet",
      "line": 746,
      "column": 5,
      "reason": "the testkit stops its own step child at a resource guard"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetTestKit/Source/Exec.jet",
      "line": 1035,
      "column": 9,
      "reason": "the testkit stops a process its own case left running in the case scratch"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetTestKit/Source/StepsControl.jet",
      "line": 193,
      "column": 5,
      "reason": "kill(pid, 0) observes the case-owned child without sending a signal"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetTestKit/Source/StepsSessions.jet",
      "line": 513,
      "column": 5,
      "reason": "the case explicitly authorizes signaling its own spawned child"
    },
    {
      "package": "Compiler",
      "file": "Compiler/JetTestKit/Tests/Fixtures/Golden/compiler.jet",
      "line": 32,
      "column": 9,
      "reason": "the CLI double stands in for jet, whose internal compiler error alone ends with status 101 (I2); process.exit would report it as 1"
    },
    {
      "package": "Core",
      "file": "Core/Auth/Auth.jet",
      "line": 307,
      "column": 5,
      "reason": "auth PASETO v4.public verification uses the fixed Ed25519 primitive"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Assurance.jet",
      "line": 910,
      "column": 1,
      "reason": "`key` and `iv` are a vector record's, used for that record only"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Assurance.jet",
      "line": 913,
      "column": 5,
      "reason": "a vector record's key and nonce, used for that record only"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Assurance.jet",
      "line": 919,
      "column": 1,
      "reason": "`key` and `iv` are a vector record's, used for that record only"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Assurance.jet",
      "line": 922,
      "column": 5,
      "reason": "a vector record's key and nonce, used for that record only"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Assurance.jet",
      "line": 928,
      "column": 1,
      "reason": "`key` and `iv` are a vector record's, used for that record only"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Assurance.jet",
      "line": 931,
      "column": 5,
      "reason": "a vector record's key and nonce, used for that record only"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Assurance.jet",
      "line": 937,
      "column": 1,
      "reason": "`key` and `iv` are a vector record's, used for that record only"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Assurance.jet",
      "line": 940,
      "column": 5,
      "reason": "a vector record's key and nonce, used for that record only"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Assurance.jet",
      "line": 947,
      "column": 5,
      "reason": "each record's key and IV are used for that record only"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Assurance.jet",
      "line": 988,
      "column": 13,
      "reason": "the record's key and IV are used for that record only"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Assurance.jet",
      "line": 1012,
      "column": 13,
      "reason": "the record's key and nonce are used for that record only"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Assurance.jet",
      "line": 1024,
      "column": 1,
      "reason": "`private` is a vector record's key, used for that record only"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Assurance.jet",
      "line": 1027,
      "column": 5,
      "reason": "a vector record's private key, used for that record only"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Assurance.jet",
      "line": 1034,
      "column": 1,
      "reason": "the arguments are a vector record's public key, message and signature"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Assurance.jet",
      "line": 1037,
      "column": 5,
      "reason": "verification of a vector record's public signature"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Assurance.jet",
      "line": 1050,
      "column": 13,
      "reason": "the record's private key is used for that record only"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Assurance.jet",
      "line": 1066,
      "column": 13,
      "reason": "the record's public key, message and signature"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Assurance.jet",
      "line": 1381,
      "column": 1,
      "reason": "`seed` is a timing run's test key, used for that run only"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Assurance.jet",
      "line": 1384,
      "column": 5,
      "reason": "a timing run's test key, used for that run only"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Assurance.jet",
      "line": 1400,
      "column": 5,
      "reason": "timing runs on test keys and nonces, each used for its run only"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Assurance.jet",
      "line": 1423,
      "column": 1,
      "reason": "a timing run's test key, used for that run only"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Assurance.jet",
      "line": 1431,
      "column": 1,
      "reason": "a timing run's test key, used for that run only"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Assurance.jet",
      "line": 1471,
      "column": 5,
      "reason": "timing runs on test keys, each used for its run only"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Assurance.jet",
      "line": 1719,
      "column": 5,
      "reason": "test keys and nonces, each used for this run only"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Assurance.jet",
      "line": 1722,
      "column": 1,
      "reason": "`r` draws test keys and nonces, each used for this run only"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Assurance.jet",
      "line": 1752,
      "column": 5,
      "reason": "test keys and nonces, each used for this run only"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Assurance.jet",
      "line": 1839,
      "column": 5,
      "reason": "constant-time audit: Argon2id with deterministic salt and derived key length checks"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Crypto.jet",
      "line": 627,
      "column": 5,
      "reason": "vault key import: construct the typed recipient unlock request"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Crypto.jet",
      "line": 633,
      "column": 5,
      "reason": "vault key import: construct the typed passphrase unlock request"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Crypto.jet",
      "line": 1396,
      "column": 5,
      "reason": "crypto expert: Argon2id password hashing"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Crypto.jet",
      "line": 1436,
      "column": 5,
      "reason": "crypto expert: Argon2id password verification"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Crypto.jet",
      "line": 1732,
      "column": 5,
      "reason": "crypto expert: the authenticated envelope owns the one-time Poly1305 key and MAC framing"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Crypto.jet",
      "line": 1830,
      "column": 5,
      "reason": "crypto expert: typed key agreement validates key widths and rejects all-zero shared secrets"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Crypto.jet",
      "line": 1839,
      "column": 5,
      "reason": "crypto expert: typed signing keys validate the Ed25519 seed width"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Crypto.jet",
      "line": 1845,
      "column": 5,
      "reason": "crypto expert: typed verification validates public key and signature widths before strict verification"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Expert.jet",
      "line": 339,
      "column": 1,
      "reason": "crypto expert: the caller vouches for the password it hands the hash; its bytes stay in this call"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Expert.jet",
      "line": 423,
      "column": 1,
      "reason": "crypto expert: the caller takes custody of the secret's raw bytes and wipes them"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Expert.jet",
      "line": 436,
      "column": 1,
      "reason": "crypto expert: the caller takes custody of the shared secret's raw bytes and wipes them"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Expert.jet",
      "line": 448,
      "column": 1,
      "reason": "crypto expert: the caller takes custody of the signing seed's raw bytes and wipes them"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Expert.jet",
      "line": 460,
      "column": 1,
      "reason": "crypto expert: the caller takes custody of the X25519 private key's raw bytes and wipes them"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Jetc.jet",
      "line": 121,
      "column": 5,
      "reason": "Core JETC2 applies the fixed XChaCha20-Poly1305 suite and protocol-owned nonce/AAD domains"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Jetc.jet",
      "line": 130,
      "column": 5,
      "reason": "Core JETC2 authenticates a bounded record before releasing its plaintext"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Jetc.jet",
      "line": 138,
      "column": 5,
      "reason": "Core JETC2 borrows shared material through expert, wiping its copy before propagating HKDF success or failure"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Jetc.jet",
      "line": 154,
      "column": 5,
      "reason": "Core JETC2 exposes only an operation-scoped key copy and wipes it before either seal outcome escapes"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Jetc.jet",
      "line": 170,
      "column": 5,
      "reason": "Core JETC2 exposes only an operation-scoped key copy and wipes it before either authentication outcome escapes"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Jetc.jet",
      "line": 186,
      "column": 5,
      "reason": "Core JETC2 copies its derived wrap nonce and file key only for sealing, wiping both copies on either outcome"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Jetc.jet",
      "line": 205,
      "column": 5,
      "reason": "Core JETC2 copies its derived wrap nonce only for authentication, wiping the copy on either outcome"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Jetc.jet",
      "line": 268,
      "column": 5,
      "reason": "Core JETC2 checks secret draw widths through the audited exposure and wipes the temporary copy"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Jetc.jet",
      "line": 313,
      "column": 5,
      "reason": "Core JETC2 copies a validated ephemeral Secret into a zeroizing X25519SecretKey; both owners retain their Close duty"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Tests/FileSeal.jet",
      "line": 64,
      "column": 5,
      "reason": "crypto expert: construct a legacy JETC v1 envelope for migration test"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Tests/FileSeal.jet",
      "line": 72,
      "column": 5,
      "reason": "crypto expert: exercise audited migrate_v1 no-overwrite and v1->v2 migration"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Vault.jet",
      "line": 363,
      "column": 1,
      "reason": "vault key import: the caller's unlock request borrows the private key's bytes for the unlock only"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Vault.jet",
      "line": 368,
      "column": 1,
      "reason": "vault key import: the caller's unlock request borrows the passphrase's bytes for the unlock only"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Vault.jet",
      "line": 413,
      "column": 5,
      "reason": "vault typed load provider boundary"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Vault.jet",
      "line": 430,
      "column": 5,
      "reason": "vault typed current provider boundary"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Vault.jet",
      "line": 439,
      "column": 5,
      "reason": "vault typed status provider boundary"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Vault.jet",
      "line": 449,
      "column": 5,
      "reason": "vault typed versions provider boundary"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Vault.jet",
      "line": 459,
      "column": 5,
      "reason": "vault typed generation provider boundary"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Vault.jet",
      "line": 469,
      "column": 5,
      "reason": "vault typed store provider boundary"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Vault.jet",
      "line": 480,
      "column": 5,
      "reason": "vault key import: signing key material"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Vault.jet",
      "line": 493,
      "column": 5,
      "reason": "vault key import: X25519 secret material"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Vault.jet",
      "line": 508,
      "column": 5,
      "reason": "vault wrapped import provider boundary"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Vault.jet",
      "line": 520,
      "column": 5,
      "reason": "vault typed rotation provider boundary"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Vault.jet",
      "line": 530,
      "column": 5,
      "reason": "vault typed retirement provider boundary"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Vault.jet",
      "line": 542,
      "column": 5,
      "reason": "vault typed revocation provider boundary"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Vault.jet",
      "line": 554,
      "column": 5,
      "reason": "vault write authorization provider boundary"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Vault.jet",
      "line": 566,
      "column": 5,
      "reason": "vault wrapped authorization provider boundary"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Vault.jet",
      "line": 577,
      "column": 5,
      "reason": "vault typed generation commit provider boundary"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Vault.jet",
      "line": 588,
      "column": 5,
      "reason": "vault typed store commit provider boundary"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Vault.jet",
      "line": 599,
      "column": 5,
      "reason": "vault key import commit: signing key material"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Vault.jet",
      "line": 610,
      "column": 5,
      "reason": "vault key import commit: X25519 secret material"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Vault.jet",
      "line": 621,
      "column": 5,
      "reason": "vault wrapped import commit provider boundary"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Vault.jet",
      "line": 632,
      "column": 5,
      "reason": "vault typed rotation commit provider boundary"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Vault.jet",
      "line": 643,
      "column": 5,
      "reason": "vault typed retirement commit provider boundary"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Vault.jet",
      "line": 654,
      "column": 5,
      "reason": "vault typed revocation commit provider boundary"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Vault.jet",
      "line": 665,
      "column": 5,
      "reason": "vault passphrase export provider boundary"
    },
    {
      "package": "Core",
      "file": "Core/Crypto/Vault.jet",
      "line": 679,
      "column": 5,
      "reason": "vault recipient export provider boundary"
    },
    {
      "package": "Core",
      "file": "Core/DB/Query.jet",
      "line": 283,
      "column": 5,
      "reason": "the exact owned query bytes passed the shared strict UTF-8 validator"
    },
    {
      "package": "Core",
      "file": "Core/DB/Query.jet",
      "line": 303,
      "column": 5,
      "reason": "dsl hook unit test"
    },
    {
      "package": "Core",
      "file": "Core/Data/Data.jet",
      "line": 5684,
      "column": 5,
      "reason": "inspect existing private Decode carriers only inside checked Core data source"
    },
    {
      "package": "Core",
      "file": "Core/Data/Data.jet",
      "line": 6091,
      "column": 5,
      "reason": "inspect existing private Decode carriers only inside checked Core data source"
    },
    {
      "package": "Core",
      "file": "Core/Encoding/CBOR.jet",
      "line": 273,
      "column": 5,
      "reason": "inspect private typed carriers without changing public Dyn variants"
    },
    {
      "package": "Core",
      "file": "Core/Encoding/CBOR.jet",
      "line": 348,
      "column": 5,
      "reason": "validated private carriers retain byte strings for typed Encode"
    },
    {
      "package": "Core",
      "file": "Core/Encoding/CBORStream.jet",
      "line": 248,
      "column": 9,
      "reason": "the retained key copies exactly the already validated text bytes"
    },
    {
      "package": "Core",
      "file": "Core/Encoding/CBORStream.jet",
      "line": 357,
      "column": 17,
      "reason": "the exact CBOR text allocation passed strict UTF-8 validation"
    },
    {
      "package": "Core",
      "file": "Core/Encoding/CSV.jet",
      "line": 1364,
      "column": 9,
      "reason": "each completed UTF-8 scalar was validated before its original bytes entered this field"
    },
    {
      "package": "Core",
      "file": "Core/Encoding/CSV.jet",
      "line": 1527,
      "column": 25,
      "reason": "every byte of the field is below 128, so it is whole UTF-8"
    },
    {
      "package": "Core",
      "file": "Core/Encoding/Eetf.jet",
      "line": 660,
      "column": 9,
      "reason": "inspect private typed carriers without changing public Dyn variants"
    },
    {
      "package": "Core",
      "file": "Core/Encoding/JSON.jet",
      "line": 701,
      "column": 13,
      "reason": "preserve the native compiler-private Dyn carriers in Core JSON event projection"
    },
    {
      "package": "Core",
      "file": "Core/Encoding/JSON.jet",
      "line": 706,
      "column": 13,
      "reason": "preserve the native compiler-private Dyn carriers in Core JSON event projection"
    },
    {
      "package": "Core",
      "file": "Core/Encoding/Stream.jet",
      "line": 24,
      "column": 5,
      "reason": "the shared parser validated this exact numeric lexeme"
    },
    {
      "package": "Core",
      "file": "Core/Encoding/Stream.jet",
      "line": 463,
      "column": 9,
      "reason": "the shared UTF-8 validator just accepted this owned byte allocation"
    },
    {
      "package": "Core",
      "file": "Core/Encoding/Stream.jet",
      "line": 582,
      "column": 9,
      "reason": "the shared UTF-8 validator just accepted this owned ASCII token"
    },
    {
      "package": "Core",
      "file": "Core/Encoding/Stream.jet",
      "line": 586,
      "column": 9,
      "reason": "retain a validated number lexeme in the private event carrier until typed decoding"
    },
    {
      "package": "Core",
      "file": "Core/Encoding/Stream.jet",
      "line": 804,
      "column": 9,
      "reason": "transfer already validated UTF-8 storage to inspect its actual owned capacity"
    },
    {
      "package": "Core",
      "file": "Core/Encoding/Stream.jet",
      "line": 814,
      "column": 9,
      "reason": "the private numeric event is projected only into the matching typed tree carrier"
    },
    {
      "package": "Core",
      "file": "Core/Encoding/Stream.jet",
      "line": 1863,
      "column": 5,
      "reason": "the shared UTF-8 validator accepted this exact owned formatter buffer"
    },
    {
      "package": "Core",
      "file": "Core/Encoding/Stream.jet",
      "line": 1878,
      "column": 13,
      "reason": "every byte before the closing quote is printable ASCII, so it is whole UTF-8"
    },
    {
      "package": "Core",
      "file": "Core/Encoding/Stream.jet",
      "line": 2041,
      "column": 13,
      "reason": "retain a validated number lexeme in the private event carrier"
    },
    {
      "package": "Core",
      "file": "Core/Encoding/Stream.jet",
      "line": 2046,
      "column": 13,
      "reason": "project the native compiler-private Bytes carrier into its event"
    },
    {
      "package": "Core",
      "file": "Core/Encoding/Stream.jet",
      "line": 2120,
      "column": 13,
      "reason": "classify the private Bytes carrier without borrowing or exposing its payload"
    },
    {
      "package": "Core",
      "file": "Core/Encoding/Stream.jet",
      "line": 2283,
      "column": 5,
      "reason": "owned validated UTF-8 allocation transfers in the encoding source seam"
    },
    {
      "package": "Core",
      "file": "Core/Encoding/Stream.jet",
      "line": 2319,
      "column": 5,
      "reason": "exercise the typed Encode byte carrier at the JSON preflight boundary"
    },
    {
      "package": "Core",
      "file": "Core/Encoding/XMLEngine.jet",
      "line": 275,
      "column": 5,
      "reason": "the caller selected a scalar-aligned window of validated UTF-8 bytes"
    },
    {
      "package": "Core",
      "file": "Core/Encoding/XMLEngine.jet",
      "line": 3431,
      "column": 5,
      "reason": "attribute whitespace compaction preserves the already validated UTF-8 byte sequence"
    },
    {
      "package": "Core",
      "file": "Core/Encoding/YAML.jet",
      "line": 642,
      "column": 5,
      "reason": "inspect compiler-private Bytes and typed carriers; public Dyn variants are unchanged"
    },
    {
      "package": "Core",
      "file": "Core/Files/Data.jet",
      "line": 329,
      "column": 9,
      "reason": "native path bytes originate from the host environment and are split at ASCII boundaries"
    },
    {
      "package": "Core",
      "file": "Core/Files/Files.jet",
      "line": 2366,
      "column": 1,
      "reason": "no external writer modifies or truncates the file while this raw shared mapping or any view into it is live"
    },
    {
      "package": "Core",
      "file": "Core/Files/Files.jet",
      "line": 2391,
      "column": 1,
      "reason": "no other process truncates or replaces the file while this writable shared mapping is live"
    },
    {
      "package": "Core",
      "file": "Core/Files/Sealed.jet",
      "line": 228,
      "column": 5,
      "reason": "the expert API explicitly authorizes authenticated legacy-v1 migration"
    },
    {
      "package": "Core",
      "file": "Core/Files/Tests/PathGrammar.jet",
      "line": 25,
      "column": 5,
      "reason": "dsl hook unit test"
    },
    {
      "package": "Core",
      "file": "Core/HTTP/Client.jet",
      "line": 1123,
      "column": 5,
      "reason": "checked resolver octets and port transferred into the socket carrier"
    },
    {
      "package": "Core",
      "file": "Core/HTTP/Client.jet",
      "line": 5377,
      "column": 5,
      "reason": "the test owns the FIFOs under its temporary directory"
    },
    {
      "package": "Core",
      "file": "Core/Jobs/Jobs.jet",
      "line": 695,
      "column": 13,
      "reason": "match the queue's existing raw wall-clock wait without advancing controlled scheduler time"
    },
    {
      "package": "Core",
      "file": "Core/Jobs/Jobs.jet",
      "line": 1013,
      "column": 5,
      "reason": "publish already committed queue observations through the existing validated Devtools event/sink boundary"
    },
    {
      "package": "Core",
      "file": "Core/Jobs/Jobs.jet",
      "line": 1031,
      "column": 5,
      "reason": "publish source-projected queue status through the existing validated Devtools event/sink boundary"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 274,
      "column": 1,
      "reason": "`addr` is the address of a live, aligned `T` that stays valid for every use of the returned pointer"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 287,
      "column": 1,
      "reason": "`pointer` names a live, aligned, readable `T` for the whole access"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 300,
      "column": 1,
      "reason": "`pointer` names a live, aligned, writable `T` for the whole access"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 313,
      "column": 1,
      "reason": "`to` and `from` each name `count` live, aligned `T`s, and a T that owns a resource has one owner after the copy"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 325,
      "column": 1,
      "reason": "`to` names `count` live, aligned, writable `T`s that hold no value to drop"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 338,
      "column": 1,
      "reason": "`from` names `count` live, aligned `T`s, and a T that owns a resource has one owner after the append"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 353,
      "column": 1,
      "reason": "`to` names `count` live, aligned, writable `T`s that hold no value to drop, and a T that owns a resource has one owner after the copy"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 367,
      "column": 1,
      "reason": "the storage is used only through pointers derived from the result, and `free_raw` releases it exactly once"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 379,
      "column": 1,
      "reason": "`pointer` came unchanged from `alloc_raw`, is not released yet, and no copy of it is used after"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 390,
      "column": 1,
      "reason": "`address` starts a mapping of `bytes` that the caller just made and alone owns"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 393,
      "column": 1,
      "reason": "`address` and `bytes` name pages of a mapping the caller owns, which it unmaps next, so nothing reads or writes them after"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 406,
      "column": 1,
      "reason": "`pointer` names `count` live, aligned Ts that `owner` keeps alive and unchanged by anything else while the View lives"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 414,
      "column": 1,
      "reason": "`pointer` names `count` live, aligned Ts that `owner` keeps alive, and `count` is not negative"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 464,
      "column": 1,
      "reason": "`pointer` and the T `count` elements past it lie in one live allocation"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 467,
      "column": 1,
      "reason": "`pointer` and the address `bytes` past it lie in one live allocation"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 480,
      "column": 1,
      "reason": "`pointer` names live, aligned, writable storage for a `T` that holds no value to drop"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 483,
      "column": 1,
      "reason": "`pointer` names a live, aligned `T` that holds a value, and nothing reads that value again until a write fills the storage"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 486,
      "column": 1,
      "reason": "`pointer` names a live, aligned `T` that holds a value, and nothing reads that value again until a write fills the storage"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 494,
      "column": 1,
      "reason": "the pages are fresh and private; the caller unmaps them once, with `__region_release` at the length it reserved"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 497,
      "column": 1,
      "reason": "`address` and `bytes` are a mapping `__region_reserve` answered, and nothing reads or writes its pages again"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 522,
      "column": 9,
      "reason": "the runtime maps fresh private pages that no other owner can see; the region unmaps them once, at close"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 540,
      "column": 5,
      "reason": "`address` names `bytes` of live, writable memory that nothing else reads or writes while the region and its blocks live"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 605,
      "column": 13,
      "reason": "the region mapped these pages at reserve, and no block of it is used after close"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 678,
      "column": 9,
      "reason": "`next`'s bytes now belong to this block, so its release duty is this block's"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 714,
      "column": 9,
      "reason": "the block is fresh and this buffer alone holds it, so its header slot holds no value to drop; the close releases it once"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 730,
      "column": 5,
      "reason": "the pointer is used only while the buffer lives, and a write through it ends the header's old value first"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 734,
      "column": 5,
      "reason": "the pointer is used only while the buffer lives, and is read only while the slot holds a value"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 743,
      "column": 5,
      "reason": "the pointer and the bytes past it are used only while the buffer lives, and only below `trailer_bytes`"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 747,
      "column": 5,
      "reason": "slot `index` holds no value"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 751,
      "column": 5,
      "reason": "slot `index` holds a value"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 755,
      "column": 5,
      "reason": "slot `index` holds a value"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 759,
      "column": 5,
      "reason": "the header holds a live value"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 766,
      "column": 5,
      "reason": "`at` lies in `0..<trailer_bytes / 8`"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 778,
      "column": 13,
      "reason": "the table ended every filled slot, the header holds its value until here, and the block came from `alloc_raw` and is released once"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 808,
      "column": 5,
      "reason": "the allocator is a place the `#Context(allocator:)` block keeps in place until it ends"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 813,
      "column": 9,
      "reason": "the runtime calls this only inside the block, while the allocator at `address` is live, in place and borrowed by nothing else"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 859,
      "column": 13,
      "reason": "the block's bytes went back to the allocator that served them"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 929,
      "column": 13,
      "reason": "the test counter local outlives every MemTestCloser pointing to it"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 943,
      "column": 13,
      "reason": "the test counter local outlives every MemTestOwnedCloser pointing to it"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 994,
      "column": 5,
      "reason": "each raw slot is freshly allocated at the type's size and alignment, initialized once before read or drop, and freed once"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 1078,
      "column": 5,
      "reason": "each slot is written once before reading or taking, and trailer words lie within 16 bytes"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 1098,
      "column": 5,
      "reason": "slots 0 and 1 are filled once and drained before close"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Mem.jet",
      "line": 1123,
      "column": 5,
      "reason": "the local counters outlive the test buffer, and each slot is filled once and drained before close"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Native.jet",
      "line": 168,
      "column": 5,
      "reason": "`pointer` names `length` live bytes that `owner` keeps alive and unchanged by anything else while the extent lives"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Native.jet",
      "line": 408,
      "column": 5,
      "reason": "`word` holds the published word of an exact Int, which the word owns"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Native.jet",
      "line": 479,
      "column": 5,
      "reason": "the cell holds the inline exact word of 42"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Native.jet",
      "line": 497,
      "column": 5,
      "reason": "`backing` holds 9 live bytes and outlives the extent"
    },
    {
      "package": "Core",
      "file": "Core/Mem/Native.jet",
      "line": 520,
      "column": 5,
      "reason": "the null pointer is never read: it is refused or names zero bytes"
    },
    {
      "package": "Core",
      "file": "Core/Net/Net.jet",
      "line": 1315,
      "column": 5,
      "reason": "checked IPv4/IPv6 octets transferred into the native address carrier"
    },
    {
      "package": "Core",
      "file": "Core/Net/Net.jet",
      "line": 1421,
      "column": 5,
      "reason": "validated IP octets, port and IPv6 numeric scope transferred into the socket carrier"
    },
    {
      "package": "Core",
      "file": "Core/Net/Tests/URLGrammar.jet",
      "line": 28,
      "column": 5,
      "reason": "dsl hook unit test"
    },
    {
      "package": "Core",
      "file": "Core/Process/Process.jet",
      "line": 625,
      "column": 5,
      "reason": "transfer a fully initialized Jet process plan into the temporary native ProcessSpec carrier; paired environment columns have equal length"
    },
    {
      "package": "Core",
      "file": "Core/Process/Process.jet",
      "line": 795,
      "column": 1,
      "reason": "process exit_unmapped: the caller reports a Jet defect and owns the 101 defect status"
    },
    {
      "package": "Core",
      "file": "Core/Process/Process.jet",
      "line": 2274,
      "column": 5,
      "reason": "test raw command"
    },
    {
      "package": "Core",
      "file": "Core/Sys/Sys.jet",
      "line": 1296,
      "column": 1,
      "reason": "posix umask: the caller owns the process file-creation mask and restores it when other code relies on it"
    },
    {
      "package": "Core",
      "file": "Core/Sys/Sys.jet",
      "line": 1602,
      "column": 1,
      "reason": "posix set_scheduling: the caller owns the CPU share of the process it changes"
    },
    {
      "package": "Core",
      "file": "Core/Sys/Sys.jet",
      "line": 1755,
      "column": 1,
      "reason": "posix set_wall_clock: the caller owns the machine's wall clock, which every process reads"
    },
    {
      "package": "Core",
      "file": "Core/Sys/Sys.jet",
      "line": 1866,
      "column": 5,
      "reason": "posix getpgid: inspect a process group"
    },
    {
      "package": "Core",
      "file": "Core/Sys/Sys.jet",
      "line": 1878,
      "column": 5,
      "reason": "posix getsid: inspect a process session"
    },
    {
      "package": "Core",
      "file": "Core/Sys/Sys.jet",
      "line": 1889,
      "column": 1,
      "reason": "posix getpriority: the caller vouches that `which` names this process or one it controls"
    },
    {
      "package": "Core",
      "file": "Core/Sys/Sys.jet",
      "line": 1905,
      "column": 1,
      "reason": "posix setpriority: the caller owns the scheduling priority of the process it changes"
    },
    {
      "package": "Core",
      "file": "Core/Sys/Sys.jet",
      "line": 1929,
      "column": 1,
      "reason": "posix stop: the caller accepts that the process ends here after the shared cleanup boundary"
    },
    {
      "package": "Core",
      "file": "Core/Sys/Sys.jet",
      "line": 1957,
      "column": 1,
      "reason": "posix pipe: the caller owns both returned descriptors and closes each exactly once"
    },
    {
      "package": "Core",
      "file": "Core/Sys/Sys.jet",
      "line": 1973,
      "column": 1,
      "reason": "posix close_fd: the caller owns `fd` and nothing uses it after this call"
    },
    {
      "package": "Core",
      "file": "Core/Sys/Sys.jet",
      "line": 2422,
      "column": 1,
      "reason": "posix mkfifo: the caller owns `path` and removes the named pipe it creates"
    },
    {
      "package": "Core",
      "file": "Core/Sys/Sys.jet",
      "line": 2447,
      "column": 1,
      "reason": "posix mknod: the caller owns `path` and grants every process that may open it access to the device it names"
    },
    {
      "package": "Core",
      "file": "Core/Sys/Sys.jet",
      "line": 2481,
      "column": 1,
      "reason": "posix fork: the caller handles both the parent and the child return and reaps the child"
    },
    {
      "package": "Core",
      "file": "Core/Sys/Sys.jet",
      "line": 2498,
      "column": 1,
      "reason": "posix setsid: the caller owns the process session topology it changes"
    },
    {
      "package": "Core",
      "file": "Core/Sys/Sys.jet",
      "line": 2512,
      "column": 1,
      "reason": "posix wait: the caller owns the child processes it reaps"
    },
    {
      "package": "Core",
      "file": "Core/Sys/Sys.jet",
      "line": 2526,
      "column": 1,
      "reason": "posix waitpid: the caller owns the child process it reaps"
    },
    {
      "package": "Core",
      "file": "Core/Sys/Sys.jet",
      "line": 2539,
      "column": 1,
      "reason": "posix setuid: the caller drops or changes process credentials deliberately"
    },
    {
      "package": "Core",
      "file": "Core/Sys/Sys.jet",
      "line": 2548,
      "column": 1,
      "reason": "posix setgid: the caller drops or changes process credentials deliberately"
    },
    {
      "package": "Core",
      "file": "Core/Sys/Sys.jet",
      "line": 2589,
      "column": 1,
      "reason": "posix set_user_ids: the caller drops or changes process credentials deliberately"
    },
    {
      "package": "Core",
      "file": "Core/Sys/Sys.jet",
      "line": 2604,
      "column": 1,
      "reason": "posix set_group_ids: the caller drops or changes process credentials deliberately"
    },
    {
      "package": "Core",
      "file": "Core/Sys/Sys.jet",
      "line": 2851,
      "column": 1,
      "reason": "posix setpgrp: the caller owns the process group topology it changes"
    },
    {
      "package": "Core",
      "file": "Core/Sys/Sys.jet",
      "line": 2861,
      "column": 1,
      "reason": "posix setpgid: the caller owns the process group topology it changes"
    },
    {
      "package": "Core",
      "file": "Core/Sys/Sys.jet",
      "line": 2874,
      "column": 1,
      "reason": "posix kill: the caller owns or is entitled to signal the target process"
    },
    {
      "package": "Core",
      "file": "Core/Sys/Sys.jet",
      "line": 2887,
      "column": 1,
      "reason": "posix signal reset: the caller owns the process signal disposition it resets"
    },
    {
      "package": "Core",
      "file": "Core/Sys/Sys.jet",
      "line": 2899,
      "column": 1,
      "reason": "posix initgroups: the caller changes supplementary groups deliberately"
    },
    {
      "package": "Core",
      "file": "Core/Sys/Sys.jet",
      "line": 3265,
      "column": 5,
      "reason": "the test owns the files under its temporary directory and its own process's settings, which it puts back"
    },
    {
      "package": "Core",
      "file": "Core/TUI/TUI.jet",
      "line": 116,
      "column": 5,
      "reason": "Core TUI reads owned encoded OS environment bytes from the current host; no UTF-8 assumption"
    },
    {
      "package": "Core",
      "file": "Core/Tasks/Tasks.jet",
      "line": 176,
      "column": 1,
      "reason": "`handle` is a task the runtime submitted that no carrier has taken, and it goes back to the runtime once"
    },
    {
      "package": "Core",
      "file": "Core/Testing/Testing.jet",
      "line": 2049,
      "column": 5,
      "reason": "all appended bytes came from complete UTF-8 strings or ASCII"
    },
    {
      "package": "Core",
      "file": "Core/Time/Tests/DateTimeGrammar.jet",
      "line": 25,
      "column": 5,
      "reason": "dsl hook unit test"
    },
    {
      "package": "Docs",
      "file": "Docs/Audits/PlaceDefault20261121/Probes/returns.jet",
      "line": 107,
      "column": 5,
      "reason": "a raw word stands in for the destination word of the task's context"
    },
    {
      "package": "Docs",
      "file": "Docs/Audits/PlaceDefault20261121/Probes/returns.jet",
      "line": 116,
      "column": 5,
      "reason": "a raw word stands in for the destination word of the task's context"
    },
    {
      "package": "Docs",
      "file": "Docs/Audits/PlaceDefault20261121/Probes/returns.jet",
      "line": 206,
      "column": 17,
      "reason": "a raw word stands in for the destination word of the task's context"
    },
    {
      "package": "Docs",
      "file": "Docs/Audits/PlaceDefault20261121/Probes/returns.jet",
      "line": 245,
      "column": 17,
      "reason": "a raw word stands in for the destination word of the task's context"
    },
    {
      "package": "Docs",
      "file": "Docs/Audits/PlaceDefault20261121/Probes/returns.jet",
      "line": 284,
      "column": 17,
      "reason": "a raw word stands in for the destination word of the task's context"
    },
    {
      "package": "Docs",
      "file": "Docs/Spec/Reference/syntax-surface.jet",
      "line": 649,
      "column": 1,
      "reason": "reads through a raw pointer; addr must be live and valid"
    },
    {
      "package": "Docs",
      "file": "Docs/Spec/Reference/syntax-surface.jet",
      "line": 652,
      "column": 5,
      "reason": "addr is the address of a live Int on this frame"
    },
    {
      "package": "Examples",
      "file": "Examples/Collections/BorrowedIteration.jet",
      "line": 135,
      "column": 5,
      "reason": "the counter's kept blocks were claimed from its region, which unmaps them all"
    },
    {
      "package": "Examples",
      "file": "Examples/Collections/ListRetainAllocations.jet",
      "line": 83,
      "column": 5,
      "reason": "the counter's kept blocks were claimed from its region, which unmaps them all"
    },
    {
      "package": "Examples",
      "file": "Examples/Concurrency/GlobalStateSafety.jet",
      "line": 47,
      "column": 5,
      "reason": "single-threaded setup of a raw word"
    },
    {
      "package": "Examples",
      "file": "Examples/Crypto/CryptoMigration.jet",
      "line": 35,
      "column": 5,
      "reason": "AES-256-GCM protocol interoperability"
    },
    {
      "package": "Examples",
      "file": "Examples/Crypto/CryptoSuite.jet",
      "line": 40,
      "column": 5,
      "reason": "known-answer check reads the RFC 7748 shared secret"
    },
    {
      "package": "Examples",
      "file": "Examples/Crypto/ExpertProjection.jet",
      "line": 36,
      "column": 5,
      "reason": "expert cryptography is an explicit opt-in"
    },
    {
      "package": "Examples",
      "file": "Examples/Crypto/RandomAPISplit.jet",
      "line": 36,
      "column": 5,
      "reason": "compare the typed and raw HKDF rungs"
    },
    {
      "package": "Examples",
      "file": "Examples/Crypto/VaultKeys.jet",
      "line": 44,
      "column": 5,
      "reason": "restore audited raw signing-key material"
    },
    {
      "package": "Examples",
      "file": "Examples/ErrorsAndEffects/Effects/AuditedGateLadder.jet",
      "line": 6,
      "column": 5,
      "reason": "the audited block has no low-level operation"
    },
    {
      "package": "Examples",
      "file": "Examples/ErrorsAndEffects/Effects/Linear.jet",
      "line": 85,
      "column": 5,
      "reason": "event canceled; the ticket admits to nothing, so voiding it is correct"
    },
    {
      "package": "Examples",
      "file": "Examples/Interop/FFI/InlineC.jet",
      "line": 7,
      "column": 1,
      "reason": "the scalar ABI contract matches the C definition"
    },
    {
      "package": "Examples",
      "file": "Examples/Interop/FFI/InlineC.jet",
      "line": 14,
      "column": 1,
      "reason": "the scalar ABI contract deliberately returns a mismatched result"
    },
    {
      "package": "Examples",
      "file": "Examples/Interop/FFI/InlineC.jet",
      "line": 20,
      "column": 5,
      "reason": "call the audited inline C contract"
    },
    {
      "package": "Examples",
      "file": "Examples/Interop/FFI/InlineC.jet",
      "line": 25,
      "column": 9,
      "reason": "call the audited inline C contract with bounded Int values"
    },
    {
      "package": "Examples",
      "file": "Examples/Interop/FFI/InlineC.jet",
      "line": 31,
      "column": 9,
      "reason": "call the audited inline C contract with a deliberately wrong C result"
    },
    {
      "package": "Examples",
      "file": "Examples/Interop/FFI/OpaqueHandles/run.jet",
      "line": 36,
      "column": 5,
      "reason": "fixed headers define handle close ownership, exclusive buffers, and bounded output lengths"
    },
    {
      "package": "Examples",
      "file": "Examples/LowLevel/InlineAsm.jet",
      "line": 9,
      "column": 1,
      "reason": "the operands are scalar registers and the early-written r10 clobber does not overlap live inputs"
    },
    {
      "package": "Examples",
      "file": "Examples/LowLevel/InlineAsm.jet",
      "line": 20,
      "column": 5,
      "reason": "call the audited register-only assembly contract"
    },
    {
      "package": "Examples",
      "file": "Examples/LowLevel/LowLevel.jet",
      "line": 8,
      "column": 5,
      "reason": "`cell` is live on this stack frame and the pointer never escapes"
    },
    {
      "package": "Examples",
      "file": "Examples/LowLevel/LowLevel.jet",
      "line": 22,
      "column": 5,
      "reason": "`cell` is a live Int on this stack frame; the pointer never escapes"
    },
    {
      "package": "Examples",
      "file": "Examples/LowLevel/MMIOBoardWrite.jet",
      "line": 9,
      "column": 5,
      "reason": "stand-in MMIO cell stays on this stack frame"
    },
    {
      "package": "Examples",
      "file": "Examples/LowLevel/PointerCastDeref.jet",
      "line": 11,
      "column": 5,
      "reason": "flag is live on this stack frame and the pointer never escapes"
    },
    {
      "package": "Examples",
      "file": "Examples/LowLevel/RawPointerTools.jet",
      "line": 7,
      "column": 5,
      "reason": "the block is used only through pointers derived from it, every index stays inside its four Ints, and it is released once"
    },
    {
      "package": "Examples",
      "file": "Examples/LowLevel/UnsafeObligations.jet",
      "line": 9,
      "column": 5,
      "reason": "cell stays live and the pointer remains local"
    },
    {
      "package": "Examples",
      "file": "Examples/Memory/Allocation/ContextAllocator.jet",
      "line": 57,
      "column": 5,
      "reason": "the counter's kept blocks were claimed from its region, which unmaps them all"
    },
    {
      "package": "Examples",
      "file": "Examples/Memory/Allocation/ContextAllocatorRead.jet",
      "line": 56,
      "column": 5,
      "reason": "the counter's kept blocks were claimed from its region, which unmaps them all"
    },
    {
      "package": "Examples",
      "file": "Examples/Memory/Allocation/Uninit.jet",
      "line": 12,
      "column": 5,
      "reason": "uninitialized plain-data storage is filled before every read"
    },
    {
      "package": "Examples",
      "file": "Examples/Memory/Allocation/UserAllocator.jet",
      "line": 72,
      "column": 5,
      "reason": "the pool's free blocks were claimed from its region, which unmaps them all"
    },
    {
      "package": "Examples",
      "file": "Examples/Memory/ExpiringSecret.jet",
      "line": 23,
      "column": 5,
      "reason": "vault key import: expiring secret lifetime"
    },
    {
      "package": "Examples",
      "file": "Examples/Memory/Pin.jet",
      "line": 42,
      "column": 5,
      "reason": "node storage is fixed for the returned pin; self_addr names this place"
    },
    {
      "package": "Examples",
      "file": "Examples/Memory/StringStorage.jet",
      "line": 18,
      "column": 5,
      "reason": "reads a storage word of a String the caller holds"
    },
    {
      "package": "Examples",
      "file": "Examples/Memory/UncheckedBoundsScope.jet",
      "line": 11,
      "column": 5,
      "reason": "every index is below the capacity the pop kept"
    },
    {
      "package": "Examples",
      "file": "Examples/Memory/Unsafe/UnsafeHardened.jet",
      "line": 12,
      "column": 5,
      "reason": "the first word is written before any read; the second never is"
    },
    {
      "package": "Examples",
      "file": "Examples/Memory/Unsafe/UnsafeSentries.jet",
      "line": 7,
      "column": 5,
      "reason": "pointer is used only after arena reset to prove quarantine"
    },
    {
      "package": "Examples",
      "file": "Examples/Memory/Unsafe/UnsafeSentriesProvenance.jet",
      "line": 8,
      "column": 5,
      "reason": "external address must be a live allocation"
    },
    {
      "package": "Examples",
      "file": "Examples/Systems/Files/FilesMapWrite.jet",
      "line": 26,
      "column": 5,
      "reason": "this program is the file's only process, and nothing truncates it while the map lives"
    },
    {
      "package": "Examples",
      "file": "Examples/Systems/Files/FilesMapWrite.jet",
      "line": 53,
      "column": 5,
      "reason": "this program is the file's only process"
    },
    {
      "package": "Examples",
      "file": "Examples/Systems/Process/OSCPUTime.jet",
      "line": 40,
      "column": 5,
      "reason": "posix set_wall_clock: a time before 1970 is refused before it reaches the kernel"
    },
    {
      "package": "Examples",
      "file": "Examples/Systems/Process/OSIDs.jet",
      "line": 17,
      "column": 5,
      "reason": "posix set_user_ids: the effective ID is set to the one it already is, and the out-of-range ID never reaches the kernel"
    },
    {
      "package": "Examples",
      "file": "Examples/Systems/Process/OSMknod.jet",
      "line": 29,
      "column": 5,
      "reason": "make a device file in the temporary directory and remove it"
    },
    {
      "package": "Examples",
      "file": "Examples/Systems/Process/OSProcessControl.jet",
      "line": 31,
      "column": 5,
      "reason": "POSIX process and pipe control for the core.sys surface"
    },
    {
      "package": "Examples",
      "file": "Examples/Systems/Process/OSScheduling.jet",
      "line": 26,
      "column": 5,
      "reason": "posix set_scheduling: the out-of-range priority never reaches the kernel"
    },
    {
      "package": "Examples",
      "file": "Examples/Systems/Process/OSScheduling.jet",
      "line": 38,
      "column": 5,
      "reason": "posix set_scheduling: this program moves itself to batch time sharing and back"
    },
    {
      "package": "Examples",
      "file": "Examples/Systems/Process/ProcessExitCleanup.jet",
      "line": 22,
      "column": 5,
      "reason": "the exit callback has no captured state"
    },
    {
      "package": "Examples",
      "file": "Examples/Systems/Process/ProcessExitUnmapped.jet",
      "line": 21,
      "column": 13,
      "reason": "this child reports a Jet defect status on purpose"
    },
    {
      "package": "Examples",
      "file": "Examples/Systems/Process/SystemPrivilegedEntry.jet",
      "line": 10,
      "column": 5,
      "reason": "run only inside a disposable user namespace with a dedicated test identity"
    },
    {
      "package": "Examples",
      "file": "Examples/Systems/Process/SystemProjection.jet",
      "line": 27,
      "column": 5,
      "reason": "fork and reap both children before returning"
    },
    {
      "package": "Examples",
      "file": "Examples/Text/DSL/DSLRuntimeHole.jet",
      "line": 21,
      "column": 5,
      "reason": "DSL example output"
    },
    {
      "package": "Examples",
      "file": "Examples/Text/DSL/DSLRuntimeHoleStop.jet",
      "line": 23,
      "column": 5,
      "reason": "DSL example output"
    },
    {
      "package": "Examples",
      "file": "Examples/Text/DSL/DSLSQL.jet",
      "line": 32,
      "column": 5,
      "reason": "audited static HTML fragment"
    },
    {
      "package": "Examples",
      "file": "Examples/Text/DSL/DSLType.jet",
      "line": 28,
      "column": 5,
      "reason": "DSL example output"
    },
    {
      "package": "Jetpack",
      "file": "Jetpack/Provider/Batteries/embedded/embedded.jet",
      "line": 183,
      "column": 5,
      "reason": "host replay uses a stack cell for the CMSDK UART0 control register and never dereferences the target address"
    },
    {
      "package": "Jetpack",
      "file": "Jetpack/Publication/Source/Sign.jet",
      "line": 67,
      "column": 5,
      "reason": "export a fresh Core signing seed only to descriptor-relative owner-only key publication; the Core key owner and temporary bytes are wiped on every outcome"
    },
    {
      "package": "Jetpack",
      "file": "Jetpack/Publication/Source/Sign.jet",
      "line": 136,
      "column": 5,
      "reason": "import the protected seed into Core signing; close the Core Secret and wipe temporary bytes on success and failure"
    },
    {
      "package": "Jetpack",
      "file": "Jetpack/Publication/Source/Sign.jet",
      "line": 165,
      "column": 5,
      "reason": "package author signatures require Core's strict Ed25519 verification; no raw verifier or helper process"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/AllocatorFamilies/ContextAllocatorInAFieldOrElementRunsOnEveryTier.fixture/main.jet",
      "line": 56,
      "column": 5,
      "reason": "each counter's kept blocks were claimed from its region, which unmaps them all"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Audit/RawTextCallsListing.fixture/main.jet",
      "line": 12,
      "column": 5,
      "reason": "sql audit"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Audit/RawTextCallsListing.fixture/main.jet",
      "line": 16,
      "column": 5,
      "reason": "html audit"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Audit/RawTextCallsListing.fixture/main.jet",
      "line": 20,
      "column": 5,
      "reason": "sh audit"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Audit/RawTextCallsListing.fixture/main.jet",
      "line": 24,
      "column": 5,
      "reason": "pattern audit"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Authority/RawPointerDependencyDenied.fixture/peek/peek.jet",
      "line": 7,
      "column": 5,
      "reason": "`cell` is live for the whole read"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/BackendIce/Fixtures/AsmRail/rail.jet",
      "line": 10,
      "column": 1,
      "reason": "the program claims the runtime's stack switch"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/BackendIce/Fixtures/AsmRail/rail.jet",
      "line": 36,
      "column": 1,
      "reason": "the program claims the runtime's TLS base"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/BackendIce/Fixtures/AsmRail/rail.jet",
      "line": 44,
      "column": 5,
      "reason": "call the leaf the build refuses"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/BackendIce/Fixtures/AsmRail/rail.jet",
      "line": 48,
      "column": 5,
      "reason": "call the leaf the build refuses"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/BackendIce/Fixtures/AsmRdtsc/stamp/stamp.jet",
      "line": 9,
      "column": 1,
      "reason": "rdtsc writes only rax and rdx, both declared"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/BackendIce/Fixtures/AsmRdtsc/stamp/stamp.jet",
      "line": 20,
      "column": 1,
      "reason": "lfence and rdtsc write only rax and rdx, and rdx is declared"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/BackendIce/Fixtures/AsmRdtsc/stamp/stamp.jet",
      "line": 32,
      "column": 5,
      "reason": "call the audited rdtsc contracts"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/BackendIce/Fixtures/AsmRdtsc/unencoded/unencoded.jet",
      "line": 12,
      "column": 1,
      "reason": "the body writes only its result register"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/BackendIce/Fixtures/AsmRdtsc/unencoded/unencoded.jet",
      "line": 20,
      "column": 1,
      "reason": "the body writes only its result register"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/BackendIce/Fixtures/AsmRdtsc/unencoded/unencoded.jet",
      "line": 28,
      "column": 5,
      "reason": "call the leaves sema refuses"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/BuildEntry/MetaCodeNeverAuthorizesUnsafe.fixture/added/main.jet",
      "line": 8,
      "column": 17,
      "reason": "generated"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/BuildEntry/MetaCodeNeverAuthorizesUnsafe.fixture/rewritten/main.jet",
      "line": 20,
      "column": 25,
      "reason": "generated"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/CLIPartsCore/Fixtures/GatePolicy/main.jet",
      "line": 2,
      "column": 5,
      "reason": "org refusal"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/CLIPartsInspect/Fixtures/Foreign/app/main.jet",
      "line": 4,
      "column": 5,
      "reason": "calls the audited dependency"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/CLIPartsInspect/Fixtures/Foreign/dep/dep.jet",
      "line": 3,
      "column": 1,
      "reason": "intentionally invalid address"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/CLIPartsInspect/Fixtures/Release/hardened/main.jet",
      "line": 7,
      "column": 5,
      "reason": "pointer is used only after arena reset to prove quarantine"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/CLIPartsInspect/Fixtures/Release/release/main.jet",
      "line": 7,
      "column": 5,
      "reason": "pointer is used only after arena reset to prove quarantine"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/CLIPartsInspect/Fixtures/Team/unsafe/main.jet",
      "line": 2,
      "column": 5,
      "reason": "audit"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/CLIPartsInspect/Fixtures/TestHardened/hardened/main.jet",
      "line": 5,
      "column": 5,
      "reason": "test deliberately reads after arena reset"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/CLIPartsInspect/Fixtures/TestHardened/release/main.jet",
      "line": 5,
      "column": 5,
      "reason": "test deliberately reads after arena reset"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Canvas/CanvasProjection.fixture/forms.jet",
      "line": 51,
      "column": 5,
      "reason": "the audited block has no low-level operation"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Cffi/CffiBorrowedByteViewCrossesForTheCall.fixture/main.jet",
      "line": 13,
      "column": 5,
      "reason": "the block holds the four bytes for the whole call, C keeps no pointer to it, and it is released once"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Cffi/CffiNullStringReturnReadsAsAbsent.fixture/main.jet",
      "line": 14,
      "column": 9,
      "reason": "a non-null result names a static NUL-terminated string C never frees"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Cffi/CffiPartialReadReturnsItsStatusAndLength.fixture/main.jet",
      "line": 14,
      "column": 5,
      "reason": "both blocks are live for the call, C writes at most `output_cap` bytes and keeps no pointer, and each is released once"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Cffi/CffiPointerAndCountCrossTogether.fixture/main.jet",
      "line": 13,
      "column": 5,
      "reason": "the block holds the three bytes for the whole call, C keeps no pointer to it, and it is released once"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Cffi/CffiRawStatusOutPointerReadsOnlyOnSuccess.fixture/main.jet",
      "line": 23,
      "column": 5,
      "reason": "store_load receives a live non-null slot; bytes are read only after status zero"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Cffi/CffiStatusAndWrittenCountBothReturn.fixture/main.jet",
      "line": 14,
      "column": 5,
      "reason": "both blocks are live for the calls, C writes at most `output_cap` bytes and keeps no pointer, and each is released once"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Cffi/FFICapabilityBoundaryIsSafeOnlyInsideUnsafe/Input/o2/run.jet",
      "line": 9,
      "column": 5,
      "reason": "the foreign call may write through the borrowed value"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Cffi/FFICapabilityBoundaryIsSafeOnlyInsideUnsafe/Input/o3/run.jet",
      "line": 9,
      "column": 5,
      "reason": "the foreign call may write through the borrowed value"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Cffi/RuntimeExitImportExitsWithItsArgument.fixture/main.jet",
      "line": 1,
      "column": 1,
      "reason": "this program owns the exit status it passes"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/CffiNativeMatrix/Fixtures/RequiredNativeCABIMatrix/default/matrix.jet",
      "line": 47,
      "column": 5,
      "reason": "live non-null out slot; read only after status zero"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/CffiNativeMatrix/Fixtures/RequiredNativeCABIMatrix/sysv64/matrix.jet",
      "line": 47,
      "column": 5,
      "reason": "live non-null out slot; read only after status zero"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/CollectionsAndMethods/SentryTypedIntStoreKeepsExactCarrier.fixture/main.jet",
      "line": 6,
      "column": 5,
      "reason": "the typed pointer refers to the live local cell for these stores"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Comptime/NativeO0SharedTasksSelect.fixture/ffi.jet",
      "line": 6,
      "column": 1,
      "reason": "the scalar ABI contract matches the C definition"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Comptime/NativeO0SharedTasksSelect.fixture/ffi.jet",
      "line": 12,
      "column": 5,
      "reason": "call the audited inline C contract"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/ComptimeCLIParity/ComptimeChildIsReapedBeforeTheProgramRuns.fixture/run.jet",
      "line": 15,
      "column": 5,
      "reason": "fork and reap the child before returning"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/ComptimeCLIParity/Fixtures/TierParityExamplesRunThroughAOTJITAndO0/tooling_dsl_type/dsl_type.jet",
      "line": 28,
      "column": 5,
      "reason": "DSL example output"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/ComptimeCorePureParity/CryptoExpertAeadSignArgonAOTStdoutMatchesKnownAnswers.fixture/main.jet",
      "line": 9,
      "column": 5,
      "reason": "fixed RFC interop vectors"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/ComptimeCorePureParity/CryptoValuesMatchAOTComptimeO0AndDefaultDev/Input/o1/run.jet",
      "line": 12,
      "column": 5,
      "reason": "fixed RFC interop vectors"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/ComptimeCorePureParity/CryptoValuesMatchAOTComptimeO0AndDefaultDev/Input/o2/run.jet",
      "line": 12,
      "column": 5,
      "reason": "fixed RFC interop vectors"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/ConcurrencyBoundaries/AGroupTaskReadsALentParameterInPlace.fixture/lend.jet",
      "line": 10,
      "column": 5,
      "reason": "reads the address of the graph's storage, not its bytes"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/ConcurrencyBoundaries/AGroupTaskReadsALentParameterInPlace.fixture/lend.jet",
      "line": 29,
      "column": 5,
      "reason": "reads the address of the graph's storage, not its bytes"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Context/ContextAllocatorMemoEntryMovesToTheHeap.fixture/memo.jet",
      "line": 63,
      "column": 5,
      "reason": "the reuser's kept blocks were claimed from its region, which unmaps them all"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Context/ContextAllocatorMovesTextThatLeavesTheBlock.fixture/text.jet",
      "line": 108,
      "column": 5,
      "reason": "the reuser's kept blocks were claimed from its region, which unmaps them all"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Context/ContextAllocatorMovesWhatLeavesTheBlock.fixture/moves.jet",
      "line": 124,
      "column": 5,
      "reason": "the reuser's kept blocks were claimed from its region, which unmaps them all"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Context/ContextAllocatorPanicInAllocateStopsTheTask.fixture/refuse.jet",
      "line": 38,
      "column": 5,
      "reason": "the picky allocator's kept blocks were claimed from its region, which unmaps them all"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Context/ContextAllocatorReadsBackTheUserAllocator.fixture/main.jet",
      "line": 52,
      "column": 5,
      "reason": "the counter's kept blocks were claimed from its region, which unmaps them all"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Context/ContextAllocatorServesBlockListsLentToCallees.fixture/lent.jet",
      "line": 89,
      "column": 5,
      "reason": "the counter's kept blocks were claimed from its region, which unmaps them all"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Context/ContextAllocatorServesTheBlockAndItsLibraryCalls.fixture/served.jet",
      "line": 61,
      "column": 5,
      "reason": "the counter's kept blocks were claimed from its region, which unmaps them all"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Context/ContextScratchBlockRewindsAndMovesWhatLeaves.fixture/scratch.jet",
      "line": 18,
      "column": 5,
      "reason": "only reads the address of an item the caller keeps alive"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/ControlAndData/ExplicitExitUnmappedKeeps101OnEveryTier.fixture/main.jet",
      "line": 5,
      "column": 5,
      "reason": "this case reports a Jet defect status on purpose"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/ControlAndData/ExplicitProcessExitCleanupGoldenMatchesAllExecutionTiers.fixture/process_exit_cleanup.jet",
      "line": 21,
      "column": 5,
      "reason": "the exit callback has no captured state"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/ControlAndData/ProcessExitLeavesHeapToKernelAfterUserCleanup.fixture/main.jet",
      "line": 39,
      "column": 5,
      "reason": "the exit callback has no captured state"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/CoreCryptoArgon2ID/Argon2IDParallelLanesMatchRfcVectorAcrossTiers/Input/run.jet",
      "line": 8,
      "column": 5,
      "reason": "fixed Argon2id parallel-lane known-answer vector"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/CoreFilesOpaqueHandles/ExplicitCloseMethodEndsTheValueLikeClose.fixture/main.jet",
      "line": 72,
      "column": 5,
      "reason": "the case owns its file"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/CoreLib/CoreMemRegionsHandOutBlocksAndAWindowChecksItsIndex.fixture/main.jet",
      "line": 16,
      "column": 5,
      "reason": "the caller's block holds the bytes and stays unused while the adopted region and its blocks live"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/CoreLib/CoreMemRegionsHandOutBlocksAndAWindowChecksItsIndex.fixture/main.jet",
      "line": 43,
      "column": 5,
      "reason": "the shelf's blocks were claimed from regions that are closed, and nothing reads them again"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/CoreLib/CoreMemRegionsHandOutBlocksAndAWindowChecksItsIndex.fixture/window.jet",
      "line": 6,
      "column": 5,
      "reason": "the four Ints are fresh heap storage, every access stays inside them, and they are released once"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/CoreLibNet/SharedMemoryWordsOrderAcrossProcesses.fixture/main.jet",
      "line": 25,
      "column": 5,
      "reason": "fork a peer that shares the mapping, and reap it"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/CoreLibPartsSystem/PosixProcessCallsReadTheirOwnSlots.fixture/main.jet",
      "line": 13,
      "column": 5,
      "reason": "fork a child that leads its own session, and reap it"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/CoreMem/FromAddrProvenance.fixture/expired.jet",
      "line": 6,
      "column": 5,
      "reason": "the address names an Int of a block already released"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/CoreMem/FromAddrProvenance.fixture/live.jet",
      "line": 7,
      "column": 5,
      "reason": "both Ints sit in a live 16-byte block"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/CoreMem/FromAddrProvenance.fixture/past.jet",
      "line": 6,
      "column": 5,
      "reason": "the third Int is past the 16-byte block"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Cross/WebBuildRefusesInlineCBeforeCodegen.fixture/main.jet",
      "line": 1,
      "column": 1,
      "reason": "the scalar ABI contract matches the C definition"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Cross/WebBuildRefusesInlineCBeforeCodegen.fixture/main.jet",
      "line": 7,
      "column": 5,
      "reason": "call the audited inline C contract"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Crypto/CryptoEnvelopeContract.fixture/expert_gated.jet",
      "line": 30,
      "column": 5,
      "reason": "crypto expert: fixed published test vector, never reused for real data"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Crypto/SecretWipedOnCloseAndCrash.fixture/verify_dump.jet",
      "line": 60,
      "column": 5,
      "reason": "test verifies recomputed shared secret bytes are absent from the crash dump"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Custom/Fixtures/FromAddrSentryIsTierParity/fixture.jet",
      "line": 5,
      "column": 5,
      "reason": "value is live on this stack frame and the pointer never escapes"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Custom/Fixtures/SentryFaultsAreTierParity/unsafe_sentries_alignment/unsafe_sentries_alignment.jet",
      "line": 5,
      "column": 5,
      "reason": "the tuple storage is live but this raw Int is misaligned"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Custom/Fixtures/SentryFaultsAreTierParity/unsafe_sentries_expired_recursive_stack/unsafe_sentries_expired_recursive_stack.jet",
      "line": 11,
      "column": 5,
      "reason": "the recursive address outlives its owning Jet frame"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Custom/Fixtures/SentryFaultsAreTierParity/unsafe_sentries_expired_stack/unsafe_sentries_expired_stack.jet",
      "line": 10,
      "column": 5,
      "reason": "the returned address outlives its owning Jet frame"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Custom/Fixtures/SentryFaultsAreTierParity/unsafe_sentries_misaligned_list/unsafe_sentries_misaligned_list.jet",
      "line": 5,
      "column": 5,
      "reason": "the list storage is live but this raw Int is misaligned"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Custom/Fixtures/SentryFaultsAreTierParity/unsafe_sentries_provenance/unsafe_sentries_provenance.jet",
      "line": 6,
      "column": 5,
      "reason": "external address must be a live allocation"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Custom/Fixtures/SentryFaultsAreTierParity/unsafe_sentries_quarantine/unsafe_sentries_quarantine.jet",
      "line": 7,
      "column": 5,
      "reason": "pointer is used only after arena reset to prove quarantine"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/DB/MetamorphicSQL.fixture/main.jet",
      "line": 125,
      "column": 5,
      "reason": "metamorphic SQL test harness"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/DB/TableChecksHoldPublishedRules.fixture/main.jet",
      "line": 24,
      "column": 5,
      "reason": "a raw write past the table's typed rows"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/DSL/DSLHooksCheckEncodeAndBuild.fixture/hooks.jet",
      "line": 65,
      "column": 5,
      "reason": "dsl hook unit test"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/DSL/DSLHooksCheckEncodeAndBuild.fixture/hooks.jet",
      "line": 78,
      "column": 5,
      "reason": "dsl hook unit test"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/DSL/DSLHooksCheckEncodeAndBuild.fixture/hooks.jet",
      "line": 88,
      "column": 5,
      "reason": "dsl hook unit test"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/DSL/DSLHooksCheckEncodeAndBuild.fixture/hooks.jet",
      "line": 110,
      "column": 5,
      "reason": "dsl hook unit test"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/DSL/DSLHooksCheckEncodeAndBuild.fixture/hooks.jet",
      "line": 121,
      "column": 5,
      "reason": "audited HTML fragment for encode_hole test"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/DSL/DSLHooksCheckEncodeAndBuild.fixture/hooks.jet",
      "line": 132,
      "column": 5,
      "reason": "audited HTML attribute fragment for test"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/DSL/DSLHooksCheckEncodeAndBuild.fixture/hooks.jet",
      "line": 150,
      "column": 5,
      "reason": "dsl hook unit test"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/DSL/TypedSQLAndHTMLBlocksRunOnEveryTier.fixture/main.jet",
      "line": 23,
      "column": 5,
      "reason": "audited raw SQL literal"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/DSL/TypedSQLAndHTMLBlocksRunOnEveryTier.fixture/main.jet",
      "line": 27,
      "column": 5,
      "reason": "audited raw HTML literal"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/DSLBlocks/TypedTextFormsCoverSQLHTMLShAndAuditedRaw/Input/run.jet",
      "line": 9,
      "column": 5,
      "reason": "audited raw SQL literal"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/DSLBlocks/TypedTextFormsCoverSQLHTMLShAndAuditedRaw/Input/run.jet",
      "line": 12,
      "column": 5,
      "reason": "audited raw HTML literal"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Debug/AFaultNamesItsRoutineAndTask.fixture/main.jet",
      "line": 6,
      "column": 5,
      "reason": "the program copies from an address it never mapped, to fault"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/DefinedBehavior/Rows.fixture/raw_expired/raw_expired.jet",
      "line": 11,
      "column": 5,
      "reason": "the returned address outlives its owning Jet frame"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/DefinedBehavior/Rows.fixture/raw_misaligned/raw_misaligned.jet",
      "line": 6,
      "column": 5,
      "reason": "the tuple storage is live but this raw Int is misaligned"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/DefinedBehavior/Rows.fixture/raw_outside/raw_outside.jet",
      "line": 6,
      "column": 5,
      "reason": "the address must be a live allocation"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/DefinedBehavior/Rows.fixture/uninit_read.jet",
      "line": 6,
      "column": 5,
      "reason": "the storage is written before it is read on one path only"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/DevPartsRoutine/JIT1216AdversarialRegressions.fixture/raw_alias/run.jet",
      "line": 5,
      "column": 5,
      "reason": "the pointer stays inside this stack frame"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/DevPartsRoutine/UnsafeBlocksAreEvaluatedWithLiveSentries.fixture/fault.jet",
      "line": 4,
      "column": 5,
      "reason": "mapped address is valid and aligned"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/DiagnosticsCoverage/SentryMetadataUsesTheReturnedFaultExitCode.fixture/app/main.jet",
      "line": 4,
      "column": 5,
      "reason": "calls the audited dependency"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/DiagnosticsCoverage/SentryMetadataUsesTheReturnedFaultExitCode.fixture/dep/dep.jet",
      "line": 3,
      "column": 1,
      "reason": "intentionally invalid address"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Effects/ProcessExitNeedsOnlyTheExitLeaf.fixture/exit.jet",
      "line": 7,
      "column": 1,
      "reason": "the case checks the leaf of the unmapped exit"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Effects/ProcessExitNeedsOnlyTheExitLeaf.fixture/exit.jet",
      "line": 13,
      "column": 9,
      "reason": "the case checks the leaf of the unmapped exit"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/FixturesCryptoBridgeEntropy/Argon2IDRfcAndExpertKnownAnswersKillArgon2IMutation.fixture/run.jet",
      "line": 44,
      "column": 5,
      "reason": "original public expert Argon2id KAT"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/FixturesCryptoBridgeEntropy/ExpertAES256GcmMatchesNistCavsVector.fixture/run.jet",
      "line": 41,
      "column": 5,
      "reason": "original published known-answer vector"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/FixturesCryptoBridgeEntropy/ExpertSurfaceMatchesReferenceVectorsAndBounds.fixture/run.jet",
      "line": 48,
      "column": 5,
      "reason": "original expert interoperability vectors"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/FixturesCryptoBridgeEntropy/ExpertXchacha20Poly1305MatchesCfrgVector.fixture/run.jet",
      "line": 41,
      "column": 5,
      "reason": "original published known-answer vector"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/FixturesCryptoBridgeEntropy/JetcV1ExpertOpenAcceptsOnlyThePinnedGrammar.fixture/run.jet",
      "line": 47,
      "column": 5,
      "reason": "original pinned JETC v1 migration grammar"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/FixturesCryptoBridgeEntropy/JetcV1MigrationResealsToVerifiedV2WithoutTouchingSource.fixture/run.jet",
      "line": 24,
      "column": 5,
      "reason": "crypto expert: the fixture seals a pinned JETC v1 envelope and migrates it"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/FixturesCryptoBridgeEntropy/KeygenZeroizesProviderCopyAndStackSeed.fixture/run.jet",
      "line": 46,
      "column": 5,
      "reason": "crypto expert: the test reads the generated seed to prove it is live and 32 bytes"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/FixturesCryptoBridgeEntropy/PriorCryptoSuiteStillUsesLiveEntropy.fixture/run.jet",
      "line": 49,
      "column": 5,
      "reason": "crypto expert: the test reads the generated seed length"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/FixturesCryptoBridgeEntropy/TypedSecretWrapSignKDFAndPasswordPathsPreserveRoles.fixture/run.jet",
      "line": 55,
      "column": 5,
      "reason": "crypto expert: the test derives from the secret's raw bytes"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Fmt/FmtPreservesDSLType/Input/run.jet",
      "line": 18,
      "column": 5,
      "reason": "formatter fixture"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Fmt/FmtPreservesUnsafeSiteModesAndPostfixObligations/Input/run.jet",
      "line": 3,
      "column": 1,
      "reason": "caller keeps address live"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Fmt/FmtPreservesUnsafeSiteModesAndPostfixObligations/Input/run.jet",
      "line": 13,
      "column": 5,
      "reason": "calling audited reader"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Fmt/FmtUnsafeReasonsEscapeStrings/Input/run.jet",
      "line": 3,
      "column": 1,
      "reason": "caller says \"ok\""
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Fmt/FmtUnsafeReasonsEscapeStrings/Input/run.jet",
      "line": 8,
      "column": 5,
      "reason": "path C:\\tmp"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/FmtProject/RawCImportsAndModuleBindingsRemainCleanThroughCLI.fixture/runtime.jet",
      "line": 7,
      "column": 1,
      "reason": "audited C boundary"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/FmtProject/RawCImportsAndModuleBindingsRemainCleanThroughCLI.fixture/runtime.jet",
      "line": 10,
      "column": 1,
      "reason": "audited C boundary"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/FmtRoundTripRegressions/RawCImportsAndModuleBindingMutabilityAreByteExactAndIdempotent/Input/run.jet",
      "line": 7,
      "column": 1,
      "reason": "audited C boundary"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/FmtRoundTripRegressions/RawCImportsAndModuleBindingMutabilityAreByteExactAndIdempotent/Input/run.jet",
      "line": 10,
      "column": 1,
      "reason": "audited C boundary"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/GateLedger/Fixtures/Gates/gates.jet",
      "line": 2,
      "column": 5,
      "reason": "test unsafe reason"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/GateLedger/InspectGatesCountsEachKindSecurityFirst.fixture/main.jet",
      "line": 4,
      "column": 5,
      "reason": "count the unsafe region"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/GlobalState/GlobalStateResetsPerTestAcrossTiers.fixture/main.jet",
      "line": 27,
      "column": 5,
      "reason": "test raw global write"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/GlobalState/GlobalStateResetsPerTestAcrossTiers.fixture/main.jet",
      "line": 47,
      "column": 5,
      "reason": "test raw global write"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Hardened/AliasedMutableWrite.fixture/main.jet",
      "line": 10,
      "column": 5,
      "reason": "writes the counter's word through the pointer it was given"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Hardened/AliasedMutableWrite.fixture/main.jet",
      "line": 17,
      "column": 5,
      "reason": "lends the counter it took from the heap to one call"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Hardened/DataRace.fixture/main.jet",
      "line": 8,
      "column": 1,
      "reason": "`address` is the word its parent shares with it"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Hardened/DataRace.fixture/main.jet",
      "line": 15,
      "column": 5,
      "reason": "shares one raw word with a task"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Hardened/DoubleRelease.fixture/main.jet",
      "line": 7,
      "column": 5,
      "reason": "releases the block once through each of two pointers"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Hardened/ForeignAliasedMutableWrite.fixture/main.jet",
      "line": 17,
      "column": 5,
      "reason": "C reads the counter's bytes through the pointer it was given and keeps no pointer to it"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Hardened/ForeignAliasedMutableWrite.fixture/main.jet",
      "line": 24,
      "column": 5,
      "reason": "lends the counter it took from the heap to one call"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Hardened/ForeignOutOfBounds.fixture/main.jet",
      "line": 14,
      "column": 5,
      "reason": "C sums the block's bytes during the call, keeps no pointer to it, and it is released once"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Hardened/ForeignUninitializedRead.fixture/main.jet",
      "line": 13,
      "column": 5,
      "reason": "C sums the block's bytes during the call, keeps no pointer to it, and it is released once"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Hardened/ForeignUseAfterRelease.fixture/main.jet",
      "line": 14,
      "column": 5,
      "reason": "C sums the block's bytes during the call and keeps no pointer to it; the block is released once"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Hardened/OutOfBounds.fixture/main.jet",
      "line": 6,
      "column": 5,
      "reason": "reads the one Int the arena allocated"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Hardened/UninitializedRead.fixture/main.jet",
      "line": 5,
      "column": 5,
      "reason": "reads the word it took from the heap"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Hardened/UseAfterRelease.fixture/main.jet",
      "line": 7,
      "column": 5,
      "reason": "reads the arena's cell after the arena is reset"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Hardened/WindowSentry.fixture/oob/main.jet",
      "line": 5,
      "column": 5,
      "reason": "window covers the block while it lives"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Hardened/WindowSentry.fixture/uaf/main.jet",
      "line": 5,
      "column": 5,
      "reason": "window covers live storage"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Hardened/WindowSentry.fixture/uninit/main.jet",
      "line": 5,
      "column": 5,
      "reason": "window covers initialized storage"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/JetTest/JetTestReportsEachFailingTestAndRunsTheRest.fixture/parked.jet",
      "line": 35,
      "column": 5,
      "reason": "the exit callback has no captured state"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/LanguageFeatures/CoreGroupImportNamesModuleTraitsAndTypes.fixture/main.jet",
      "line": 46,
      "column": 5,
      "reason": "the stack's kept block was claimed from its region, which unmaps it"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/LanguageFeatures/ImplMethodInheritsTraitEffectRowOnEveryTier.fixture/main.jet",
      "line": 33,
      "column": 5,
      "reason": "the case prints the DSL text"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Leaks/CheckedAllocWitnessReportsUnsafeLeakAndKeepsSafeZero.fixture/unsafe_leak.jet",
      "line": 7,
      "column": 5,
      "reason": "intentional unfreed raw allocation for leak witness negative control"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Linear/DropErasesNoUnsafeInCodegen.fixture/source-1.jet",
      "line": 11,
      "column": 5,
      "reason": "gone"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Linear/DropInsideUnsafeBlockSatisfiesLinear.fixture/source-1.jet",
      "line": 11,
      "column": 5,
      "reason": "the resource is already gone; nothing to release"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Linear/DropInsideUnsafeFnSatisfiesLinear.fixture/source-1.jet",
      "line": 9,
      "column": 1,
      "reason": "voids a freshly-acquired lock whose resource is already gone"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Linear/DropInsideUnsafeFnSatisfiesLinear.fixture/source-1.jet",
      "line": 16,
      "column": 5,
      "reason": "calling the audited voider"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Linear/HolderConsumedCompiles.fixture/main.jet",
      "line": 28,
      "column": 5,
      "reason": "the lease's job is done by hand here"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Linear/HolderConsumedCompiles.fixture/main.jet",
      "line": 35,
      "column": 5,
      "reason": "the slot's lease is done by hand here"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Linear/HolderDroppedIsE0140.fixture/main.jet",
      "line": 33,
      "column": 5,
      "reason": "the lease's job is done by hand here"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Linear/ReuseAfterDropIsE0121.fixture/source-1.jet",
      "line": 11,
      "column": 5,
      "reason": "done with it"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/LivenessLints/FallbackErrIsNeverAnUnusedLocal.fixture/main.jet",
      "line": 3,
      "column": 1,
      "reason": "probe"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/LivenessLints/FallbackErrIsNeverAnUnusedLocal.fixture/main.jet",
      "line": 9,
      "column": 5,
      "reason": "probe"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MarkerValueBlocks/MarkerValueBlockAndUnsafeExpr/main.jet",
      "line": 17,
      "column": 14,
      "reason": "read local cell address in value block"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MarkerValueBlocks/MarkerValueBlockAndUnsafeExpr/main.jet",
      "line": 19,
      "column": 16,
      "reason": "deref valid live local pointer"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MarkerValueBlocks/TailMarkedBlocksAndLocalDeclMarkers/main.jet",
      "line": 85,
      "column": 1,
      "reason": "writes to caller-supplied live local cell"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Mem/AddressOfWriteParamPreservesCallerStorage.fixture/main.jet",
      "line": 12,
      "column": 5,
      "reason": "target is a live caller place borrowed for write"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Mem/AddressOfWriteParamPreservesCallerStorage.fixture/main.jet",
      "line": 19,
      "column": 5,
      "reason": "c is a live local place"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Mem/AddressOfWriteParamPreservesCallerStorage.fixture/main.jet",
      "line": 22,
      "column": 5,
      "reason": "via_param is the live address of c"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Memory/CheckedAllocDirectDoubleFree.fixture/main.jet",
      "line": 7,
      "column": 5,
      "reason": "deliberate direct double free for checked-allocator negative control"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Memory/LeakWitnessNamesWhereALeftBlockWasMade.fixture/main.jet",
      "line": 6,
      "column": 5,
      "reason": "a raw block left on purpose, for the leak witness to find"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Memory/LeakWitnessStopsAtABlockFreedTwice.fixture/main.jet",
      "line": 6,
      "column": 5,
      "reason": "a raw block given back twice on purpose"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Memory/PerTestCheckedAllocResetSweep.fixture/main.jet",
      "line": 7,
      "column": 5,
      "reason": "a raw block left unfreed on purpose to prove per-test leak attribution"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Memory/PerTestCheckedAllocResetSweep.fixture/main.jet",
      "line": 17,
      "column": 5,
      "reason": "allocates and immediately frees one raw block"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryCensus/Linear.fixture/safe.jet",
      "line": 20,
      "column": 5,
      "reason": "the spare lock guards nothing yet"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryCensus/Raw.fixture/safe.jet",
      "line": 5,
      "column": 5,
      "reason": "the pointer reads `value` while it is in scope"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryCensus/Raw.fixture/unsafe_temporary.jet",
      "line": 6,
      "column": 5,
      "reason": "the pointer would name the call's result"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/AMappingIsLiveStorageUntilItIsUnmapped.fixture/after_close.jet",
      "line": 19,
      "column": 5,
      "reason": "the copy writes into pages the region unmapped, so the sentry stops it before any byte moves"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/AMappingIsLiveStorageUntilItIsUnmapped.fixture/after_close.jet",
      "line": 25,
      "column": 5,
      "reason": "the shelf's block was claimed from the closed region, and nothing reads it again"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/AMappingIsLiveStorageUntilItIsUnmapped.fixture/keeper.jet",
      "line": 6,
      "column": 5,
      "reason": "the program claims pages it never mapped"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/AMappingIsLiveStorageUntilItIsUnmapped.fixture/main.jet",
      "line": 15,
      "column": 5,
      "reason": "the block holds three Ints of the open region's fresh pages"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/AMappingIsLiveStorageUntilItIsUnmapped.fixture/main.jet",
      "line": 23,
      "column": 5,
      "reason": "the shelf's block was claimed from the closed region, and nothing reads it again"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/ARawBlockCopyAndFillMoveWholeRanges.fixture/copy_from_past.jet",
      "line": 4,
      "column": 5,
      "reason": "the copy reads one Int past the source block"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/ARawBlockCopyAndFillMoveWholeRanges.fixture/copy_to_past.jet",
      "line": 4,
      "column": 5,
      "reason": "the copy writes one Int past the target block"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/ARawBlockCopyAndFillMoveWholeRanges.fixture/main.jet",
      "line": 5,
      "column": 5,
      "reason": "every range stays inside the `values` tuple, which outlives each access"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/ARawBlockCopyAndFillMoveWholeRanges.fixture/main.jet",
      "line": 16,
      "column": 5,
      "reason": "both Strings stay inside `names`; the static texts they replace need no drop"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/ARawBlockCopyAndFillMoveWholeRanges.fixture/past.jet",
      "line": 5,
      "column": 5,
      "reason": "the fill runs one Int past the tuple, so the sentry stops it before any write"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/ARawByteFillWritesExactlyItsRange.fixture/main.jet",
      "line": 16,
      "column": 5,
      "reason": "every fill and read stays inside the block's `room` bytes, and the block is freed once after them"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/ARawByteMoveMatchesABufferedMoveAtEverySizeAndOverlap.fixture/main.jet",
      "line": 17,
      "column": 5,
      "reason": "every move and every byte written or read stays inside the block, which is freed once after the moves"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/ARawListAppendAndCopyMoveWholeRanges.fixture/main.jet",
      "line": 6,
      "column": 5,
      "reason": "every raw range stays inside the `values` tuple, which outlives each access"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/ARawListAppendAndCopyMoveWholeRanges.fixture/main.jet",
      "line": 17,
      "column": 5,
      "reason": "each append reads the Ints `many` holds, which move before their old buffer goes"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/ARawListAppendAndCopyMoveWholeRanges.fixture/main.jet",
      "line": 27,
      "column": 5,
      "reason": "both ranges stay inside `names`; every String is a static text, which needs no single owner"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/ARawListAppendAndCopyMoveWholeRanges.fixture/negative.jet",
      "line": 6,
      "column": 5,
      "reason": "the two Ints of `cell` take the copy"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/ARawListAppendAndCopyMoveWholeRanges.fixture/outside.jet",
      "line": 6,
      "column": 5,
      "reason": "the two Ints of `cell` take the copy"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/ARawListAppendAndCopyMoveWholeRanges.fixture/past_append.jet",
      "line": 6,
      "column": 5,
      "reason": "the append reads one Int past the tuple, so the sentry stops it before the List changes"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/ARawListAppendAndCopyMoveWholeRanges.fixture/past_copy.jet",
      "line": 6,
      "column": 5,
      "reason": "the copy writes one Int past the tuple, so the sentry stops it before any byte moves"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/ARawPointerCastReadsTheSameAddress.fixture/main.jet",
      "line": 6,
      "column": 5,
      "reason": "each cast names the live local cell, at an alignment its type allows"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/ARawPointerCastReadsTheSameAddress.fixture/misaligned.jet",
      "line": 6,
      "column": 5,
      "reason": "the cast Int starts one byte into the cell, so the sentry stops the read"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/ARawPointerStepsByElementsOrBytes.fixture/main.jet",
      "line": 5,
      "column": 5,
      "reason": "every step stays inside the `values` tuple, which outlives each read"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/ARawPointerStepsByElementsOrBytes.fixture/past.jet",
      "line": 6,
      "column": 5,
      "reason": "the step runs one Int past the local cell, so the sentry stops the read"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/ARawReadOrWriteNeedsALiveAlignedValue.fixture/fromaddrfreed.jet",
      "line": 4,
      "column": 5,
      "reason": "the address names an Int of a block already released"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/ARawReadOrWriteNeedsALiveAlignedValue.fixture/main.jet",
      "line": 6,
      "column": 5,
      "reason": "every address names a live, aligned value of the block, which outlives each access"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/ARawReadOrWriteNeedsALiveAlignedValue.fixture/misaligned.jet",
      "line": 4,
      "column": 5,
      "reason": "the read starts one byte into the block, so its Int is not aligned"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/ARawReadOrWriteNeedsALiveAlignedValue.fixture/readfreed.jet",
      "line": 4,
      "column": 5,
      "reason": "the read takes an Int of a block already released"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/ARawReadOrWriteNeedsALiveAlignedValue.fixture/readpast.jet",
      "line": 4,
      "column": 5,
      "reason": "the read takes the Int just past the block"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/ARawReadOrWriteNeedsALiveAlignedValue.fixture/writepast.jet",
      "line": 4,
      "column": 5,
      "reason": "the write stores the Int just past the block"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/ARawWindowChecksEachIndex.fixture/main.jet",
      "line": 5,
      "column": 5,
      "reason": "the window covers exactly the tuple's four Ints, which outlive it"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/ARawWindowChecksEachIndex.fixture/past.jet",
      "line": 5,
      "column": 5,
      "reason": "the window covers exactly the tuple's four Ints, which outlive it"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/ARawWindowChecksEachIndex.fixture/released.jet",
      "line": 10,
      "column": 9,
      "reason": "`base` names `count` live I64s while the capability lives"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/ARawWindowChecksEachIndex.fixture/released.jet",
      "line": 17,
      "column": 5,
      "reason": "the block is used only through this capability and released once by `release`"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/ARawWindowChecksEachIndex.fixture/released.jet",
      "line": 27,
      "column": 5,
      "reason": "`base` came from `alloc_raw` in `acquire`, and the capability is spent here, once"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/AllocResizeFreeFuzz.fixture/main.jet",
      "line": 26,
      "column": 5,
      "reason": "`address` starts a live block of `size` bytes"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/AllocResizeFreeFuzz.fixture/main.jet",
      "line": 38,
      "column": 5,
      "reason": "the block is written only inside its `size` bytes, and released once by `release`"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/AllocResizeFreeFuzz.fixture/main.jet",
      "line": 47,
      "column": 5,
      "reason": "`address` came unchanged from `alloc_raw` in `claim`, and its block is released here once"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/AllocResizeFreeFuzz.fixture/main.jet",
      "line": 91,
      "column": 13,
      "reason": "both blocks are live, `old` holds at least `shared` bytes and `fresh` holds `size`"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/RawHeapStorageIsTakenAndReleased.fixture/aliased.jet",
      "line": 4,
      "column": 5,
      "reason": "a second release through a copy of the pointer, which the ownership check cannot see, so the runtime stops it"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/RawHeapStorageIsTakenAndReleased.fixture/kept.jet",
      "line": 4,
      "column": 5,
      "reason": "a copy of the pointer is read after its block is released, so the sentry stops the read"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/RawHeapStorageIsTakenAndReleased.fixture/main.jet",
      "line": 4,
      "column": 5,
      "reason": "each block is used only through pointers derived from it, and released once"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemoryKernel/RawHeapStorageIsTakenAndReleased.fixture/twice.jet",
      "line": 4,
      "column": 5,
      "reason": "the second release is refused before the program runs"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemorySemantics/ClosureBoxesFreeAtTheirLastOwner.fixture/main.jet",
      "line": 312,
      "column": 5,
      "reason": "the exit callback only reads its captured List"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/MemorySemantics/UnsafeAddressKeepsStringAliveToBlockEnd.fixture/main.jet",
      "line": 9,
      "column": 5,
      "reason": "label is live on this frame until this block ends"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/ModuleStorage/ModuleGlobalsStartLaidOutUnlessTheyHoldAHandle.fixture/main.jet",
      "line": 114,
      "column": 5,
      "reason": "one task writes the globals"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/OSNative/CredentialsChangeOnEveryThread.fixture/main.jet",
      "line": 78,
      "column": 5,
      "reason": "the process is root of a disposable user namespace; it drops to a mapped user"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/OSNative/FilesMapRawLiveWritesAndMapKinds.fixture/main.jet",
      "line": 43,
      "column": 5,
      "reason": "test controls the sole external writer process, overwrites in place without truncating while raw is live, and drops raw before truncation"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/OSNative/ForkUnderLoadChildCompletes.fixture/main.jet",
      "line": 47,
      "column": 9,
      "reason": "the child only allocates, resolves and exits; the parent reaps it"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/OSNative/MapWriteIndexStop.fixture/main.jet",
      "line": 7,
      "column": 5,
      "reason": "this test is the file's only process"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/OSNative/MapWriteRefusals.fixture/main.jet",
      "line": 25,
      "column": 5,
      "reason": "this test is the only process that resizes data.bin, and it never does"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/OSNative/MapWriteWeb.fixture/main.jet",
      "line": 12,
      "column": 5,
      "reason": "this program is the file's only process"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/OSNative/MapWriteWhileBuilding.fixture/build.jet",
      "line": 7,
      "column": 9,
      "reason": "the build is the stamp file's only process, and nothing resizes it while the map lives"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Observe/PanicContextUsesOnlyLexicallyLiveLocals.fixture/unsafe/panic_lexical_unsafe.jet",
      "line": 4,
      "column": 5,
      "reason": "the region only binds and prints a local; it reads and writes no raw memory"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/OutputCallable/RunnableContractsAndSelectionFailInSema.fixture/probe3/main.jet",
      "line": 3,
      "column": 1,
      "reason": "raw boundary"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/PerfRun/NoCounters.fixture/main.jet",
      "line": 13,
      "column": 1,
      "reason": "`program` is the address of a live struct sock_fprog whose filter block outlives the call; the kernel copies the filter before it returns"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/PerfRun/NoCounters.fixture/main.jet",
      "line": 90,
      "column": 5,
      "reason": "the block holds the filter while seccomp copies it into the kernel, and is released once, after the call"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Pin/Fixtures/LibraryWiresSelfRefUnderUnsafeAndExposesSafePinAPI/fixture.jet",
      "line": 9,
      "column": 5,
      "reason": "node storage is fixed for the returned pin; self_addr names this place"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/PlaceWindowLifetimes/BorrowedWindowStaysCallerOwned.fixture/main.jet",
      "line": 5,
      "column": 5,
      "reason": "the borrowed value is live in the caller"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/PlaceWindowLifetimes/HeapElementWindowStaysAllocatorOwned.fixture/main.jet",
      "line": 6,
      "column": 5,
      "reason": "the list element remains heap-owned"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/PlaceWindowLifetimes/StackWindowUsesExpiringSentryAddress.fixture/main.jet",
      "line": 6,
      "column": 5,
      "reason": "cell is live on this stack frame"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/PolicyScope/E0355AndExplainNameTheOuterRungByFileLine.fixture/widen.jet",
      "line": 3,
      "column": 1,
      "reason": "reads one byte the caller keeps alive"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/PolicyScope/UnsafeObligationsAreCheckedBeforeCodegen.fixture/run.jet",
      "line": 5,
      "column": 5,
      "reason": "local pointer"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/ProcessSessions/Subjects/native/session_fixture.jet",
      "line": 54,
      "column": 5,
      "reason": "the fixture's descendant rejoins the process group of the tree that spawned it"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/ProcessSessions/Subjects/native/session_fixture.jet",
      "line": 96,
      "column": 9,
      "reason": "kill -0 only asks whether the killed descendant still exists"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/ProcessSignalDrain/AHandlerRunsWhenItsTaskIsAtItsGuard.fixture/main.jet",
      "line": 29,
      "column": 9,
      "reason": "the program signals itself: 0 only checks that it may, SIGINT is the subscribed signal"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/ResourceClose/ReplacedListElementMapValueAndModuleStorageCloseBeforeTheyDrop.fixture/main.jet",
      "line": 19,
      "column": 5,
      "reason": "the test runs one task"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/SQL/Fixtures/ClassTypedSQLAndAllowPurge/main.jet",
      "line": 9,
      "column": 5,
      "reason": "test audited SQLDynamic construction"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/SQL/Fixtures/GuardMissingWhereAndAllRowsIntent/main.jet",
      "line": 12,
      "column": 5,
      "reason": "test the run-time missing-WHERE guard on raw SQL"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/SQL/Fixtures/RawGateAndTransport/main.jet",
      "line": 12,
      "column": 5,
      "reason": "audited dynamic SQL test"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/SQL/Fixtures/StatementClass/main.jet",
      "line": 30,
      "column": 5,
      "reason": "classify dynamic SQL"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Taint/OriginFactsClearThroughScrubGate.fixture/main.jet",
      "line": 8,
      "column": 5,
      "reason": "audited raw SQL after scrub"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/TargetMachines/Fixtures/SelectedTargetMachineRejectsDirectMMIOOutsideRegion/main.jet",
      "line": 4,
      "column": 5,
      "reason": "this address is intentionally outside the board MMIO region"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/TargetMachines/Fixtures/SelectedTargetMachineValidatesDirectMMIOAccesses/main.jet",
      "line": 4,
      "column": 5,
      "reason": "timer register is mapped by board.sensor_v1"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Unsafe/AddressOfSharedListElement.fixture/guarded.jet",
      "line": 10,
      "column": 5,
      "reason": "the address names an element of the list the live guard holds"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Unsafe/RawAddressOfPlaceForms.fixture/main.jet",
      "line": 17,
      "column": 5,
      "reason": "each pointer names a live element or field of a local in this frame"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Unsafe/RawAddressOfPlaceTemporary.fixture/pointer.jet",
      "line": 6,
      "column": 5,
      "reason": "the pointer would name the call's result"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Unsafe/RawFaultPointsAtAccess.fixture/callee/main.jet",
      "line": 10,
      "column": 5,
      "reason": "the callee steps one Int past the tuple"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Unsafe/RawFaultPointsAtAccess.fixture/callee/reads.jet",
      "line": 4,
      "column": 1,
      "reason": "`first` names the first of two Ints"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Unsafe/RawFaultPointsAtAccess.fixture/lambda.jet",
      "line": 6,
      "column": 5,
      "reason": "the lambda's second read steps one Int past the tuple"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/Unsafe/RawFaultPointsAtAccess.fixture/steps.jet",
      "line": 5,
      "column": 5,
      "reason": "the second read steps one Int past the tuple, so the sentry stops it there"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/UnsafeAndRuntime/AnOptionalRawPointerIsNoneWhenNull.fixture/main.jet",
      "line": 12,
      "column": 5,
      "reason": "each pointer names the live local cell, or is null and never read"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/UnsafeAndRuntime/DerefPlaceLendsThePointeeToAWriteParameter.fixture/main.jet",
      "line": 13,
      "column": 5,
      "reason": "c lives in place until `run` returns"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/UnsafeAndRuntime/DerefPlaceReceivesATraitSelfMethodThroughAPointer.fixture/main.jet",
      "line": 21,
      "column": 5,
      "reason": "address is the address of a live A that outlives this call"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/UnsafeAndRuntime/DerefPlaceReceivesATraitSelfMethodThroughAPointer.fixture/main.jet",
      "line": 30,
      "column": 5,
      "reason": "c lives in place until `run` returns"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/UnsafeAndRuntime/EveryUnsafeRegionKindEntersItsOwnSentryScope.fixture/regions.jet",
      "line": 1,
      "column": 1,
      "reason": "the cell is live on this frame"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/UnsafeAndRuntime/EveryUnsafeRegionKindEntersItsOwnSentryScope.fixture/regions.jet",
      "line": 9,
      "column": 5,
      "reason": "call the gated reader"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/UnsafeAndRuntime/EveryUnsafeRegionKindEntersItsOwnSentryScope.fixture/regions.jet",
      "line": 13,
      "column": 5,
      "reason": "test region calls the gated reader"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/UnsafeAndRuntime/Fixtures/FFICapabilityEdgeUsesSharedSentryPrelude/main.jet",
      "line": 9,
      "column": 5,
      "reason": "the foreign call may write through the borrowed value"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/UnsafeAndRuntime/Fixtures/MemAddressOfNeverFoldsPlainOrParenthesized/paren/main.jet",
      "line": 3,
      "column": 1,
      "reason": "reads through a raw pointer; addr must be a live, valid Int"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/UnsafeAndRuntime/Fixtures/MemAddressOfNeverFoldsPlainOrParenthesized/paren/main.jet",
      "line": 12,
      "column": 5,
      "reason": "addr is the address of `cell`, a live Int on this stack frame"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/UnsafeAndRuntime/Fixtures/MemAddressOfNeverFoldsPlainOrParenthesized/plain/main.jet",
      "line": 3,
      "column": 1,
      "reason": "reads through a raw pointer; addr must be a live, valid Int"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/UnsafeAndRuntime/Fixtures/MemAddressOfNeverFoldsPlainOrParenthesized/plain/main.jet",
      "line": 12,
      "column": 5,
      "reason": "addr is the address of `cell`, a live Int on this stack frame"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/UnsafeAndRuntime/Fixtures/SentryKernelIsSharedByAOTAndRuntimeAdapters/main.jet",
      "line": 7,
      "column": 5,
      "reason": "the local cell is live for this raw read"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/UnsafeAndRuntime/Fixtures/UnsafeFnBlockAndPtrOps/main.jet",
      "line": 3,
      "column": 1,
      "reason": "reads through a raw pointer; addr must be a live, valid Int"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/UnsafeAndRuntime/Fixtures/UnsafeFnBlockAndPtrOps/main.jet",
      "line": 12,
      "column": 5,
      "reason": "addr is the address of `cell`, a live Int on this stack frame"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/UnsafeAndRuntime/Fixtures/UnsafeTierEmitIsByteExact/main.jet",
      "line": 3,
      "column": 1,
      "reason": "reads through a raw pointer; addr must be valid"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/UnsafeAndRuntime/Fixtures/UnsafeTierEmitIsByteExact/main.jet",
      "line": 12,
      "column": 5,
      "reason": "safe: cell is live"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/UnsafeAndRuntime/Fixtures/VolatileWriteEmitIsByteExact/main.jet",
      "line": 3,
      "column": 1,
      "reason": "UART TX register is mapped by the target machine"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/UnsafeAndRuntime/HardenedProfileStopsAnOutOfBoundsRawAccessAtEveryLevel.fixture/read/read.jet",
      "line": 6,
      "column": 5,
      "reason": "reads the one Int the arena allocated"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/UnsafeAndRuntime/HardenedProfileStopsAnOutOfBoundsRawAccessAtEveryLevel.fixture/write/write.jet",
      "line": 6,
      "column": 5,
      "reason": "writes the one Int the arena allocated"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/UnsafeAndRuntime/RawPointerToolsKeepTheirChecksInHardenedBuilds.fixture/freed.jet",
      "line": 4,
      "column": 5,
      "reason": "no copy of the pointer is read after the block is released"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/UnsafeAndRuntime/RawPointerToolsKeepTheirChecksInHardenedBuilds.fixture/misaligned.jet",
      "line": 5,
      "column": 5,
      "reason": "every Int read starts on an Int boundary"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/UnsafeAndRuntime/RawPointerToolsKeepTheirChecksInHardenedBuilds.fixture/range.jet",
      "line": 5,
      "column": 5,
      "reason": "the steps stay inside the tuple's four Ints"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/UnsafeAndRuntime/RawPointerToolsWorkTogether.fixture/main.jet",
      "line": 7,
      "column": 5,
      "reason": "the block holds four Ints, is read only inside them while it lives, and is released once"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/WebBuild/ModuleLocalDevIsValidatedAsWebRuntime.fixture/main.jet",
      "line": 5,
      "column": 9,
      "reason": "exercise the web gate"
    },
    {
      "package": "Tests",
      "file": "Tests/Cases/WrapMarkerTiers/OnceWrapMovesCaptures/main.jet",
      "line": 37,
      "column": 9,
      "reason": "consume linear token"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/AES/nist_gcm.jet",
      "line": 13,
      "column": 5,
      "reason": "published KAT or frozen seed AES-GCM fixture"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/AES/seed_differential.jet",
      "line": 13,
      "column": 5,
      "reason": "published KAT or frozen seed AES-GCM fixture"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/Expert/aes256gcm_open.jet",
      "line": 8,
      "column": 5,
      "reason": "fixed NIST AES-256-GCM vector"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/Expert/aes256gcm_seal.jet",
      "line": 7,
      "column": 5,
      "reason": "fixed NIST AES-256-GCM vector"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/Expert/argon2id.jet",
      "line": 10,
      "column": 5,
      "reason": "fixed Argon2id known-answer vector"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/Expert/ed25519_sign.jet",
      "line": 6,
      "column": 5,
      "reason": "fixed RFC 8032 Ed25519 vector"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/Expert/ed25519_verify_strict.jet",
      "line": 7,
      "column": 5,
      "reason": "fixed RFC 8032 Ed25519 vector"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/Expert/hkdf_sha256_raw.jet",
      "line": 8,
      "column": 5,
      "reason": "fixed RFC 5869 HKDF vector"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/Expert/open_v1.jet",
      "line": 7,
      "column": 5,
      "reason": "fixed JETC v1 AES vector"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/Expert/secret_bytes.jet",
      "line": 9,
      "column": 5,
      "reason": "inspect fixed secret bytes"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/Expert/shared_secret_bytes.jet",
      "line": 11,
      "column": 5,
      "reason": "inspect shared-secret length"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/Expert/signing_key_bytes.jet",
      "line": 9,
      "column": 5,
      "reason": "inspect generated signing-key bytes"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/Expert/x25519_raw.jet",
      "line": 7,
      "column": 5,
      "reason": "fixed RFC 7748 X25519 vector"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/Expert/x25519_secret_bytes.jet",
      "line": 9,
      "column": 5,
      "reason": "inspect generated X25519 secret bytes"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/Expert/xchacha20poly1305_open.jet",
      "line": 9,
      "column": 5,
      "reason": "fixed CFRG XChaCha20-Poly1305 vector"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/Expert/xchacha20poly1305_seal.jet",
      "line": 9,
      "column": 5,
      "reason": "fixed CFRG XChaCha20-Poly1305 vector"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/Vault/commit_import_signing.jet",
      "line": 5,
      "column": 5,
      "reason": "restore a fixed signing key into the vault"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/Vault/commit_import_x25519.jet",
      "line": 5,
      "column": 5,
      "reason": "restore a fixed X25519 secret into the vault"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/Vault/guard_errors.jet",
      "line": 33,
      "column": 5,
      "reason": "vault key import: fixed guard vectors that never hold key material"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/Vault/prepare_import_signing.jet",
      "line": 5,
      "column": 5,
      "reason": "restore a fixed signing-key vector"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/Vault/prepare_import_x25519.jet",
      "line": 5,
      "column": 5,
      "reason": "restore a fixed X25519 secret vector"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 15,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 19,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 32,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 36,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 49,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 53,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 66,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 70,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 83,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 87,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 98,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 109,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 120,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 131,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 142,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 153,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 164,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 175,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 186,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 197,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 208,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 219,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 230,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 241,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 252,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 263,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 274,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 285,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 296,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 307,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 323,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 334,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 350,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 361,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 377,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 388,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 404,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 415,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 431,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 442,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 458,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 469,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 485,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 496,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 512,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 523,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 539,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 550,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 566,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 577,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 593,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 604,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 620,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 631,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 647,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 658,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 674,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 685,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 701,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 712,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 728,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 739,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 755,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 766,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 782,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 793,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 809,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 820,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 836,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 847,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 863,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 874,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 890,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 901,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 917,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 928,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 944,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 955,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 971,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 982,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 998,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1009,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1025,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1036,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1052,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1063,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1079,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1090,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1106,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1117,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1133,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1144,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1160,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1171,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1187,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1198,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1214,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1225,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1241,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1252,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1268,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1279,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1295,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1306,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1322,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1333,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1344,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1355,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1366,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1377,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1388,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1399,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1410,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1426,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1442,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1458,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1476,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1480,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1493,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1497,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1510,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1514,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1527,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1531,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1544,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1548,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1561,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1565,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1578,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1582,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1595,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1599,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1612,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1616,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1629,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1633,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1646,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1650,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1663,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1667,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1680,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1684,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1697,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1701,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1714,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1718,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1731,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1735,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1748,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1752,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1765,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1769,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1782,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1786,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1799,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1803,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1816,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1820,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1833,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1837,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1850,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1854,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1867,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1871,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1884,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1888,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1901,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1905,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1918,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1922,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1935,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1939,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1952,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1956,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1969,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1973,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1986,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 1990,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 2003,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 2007,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 2020,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 2024,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 2037,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 2041,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 2054,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 2058,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 2071,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 2075,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 2088,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 2092,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 2105,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 2109,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 2122,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 2126,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 2139,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 2143,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 2156,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 2160,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 2173,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 2177,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 2190,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 2194,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 2207,
      "column": 5,
      "reason": "frozen Ed25519 sign witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 2211,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 2222,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet",
      "line": 2238,
      "column": 5,
      "reason": "public Ed25519 acceptance witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/ct_x25519.jet",
      "line": 5,
      "column": 5,
      "reason": "published/frozen X25519 test inputs"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Crypto/x25519.jet",
      "line": 11,
      "column": 5,
      "reason": "inspect shared-secret length"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Files/Sealed/migrate_v1.jet",
      "line": 12,
      "column": 5,
      "reason": "fixed JETC v1 source failure"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Mem/volatile_read.jet",
      "line": 6,
      "column": 5,
      "reason": "value is live on this stack frame and the pointer never escapes"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Mem/volatile_write.jet",
      "line": 6,
      "column": 5,
      "reason": "value is live on this stack frame and the pointer never escapes"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Sys/atexit.jet",
      "line": 5,
      "column": 5,
      "reason": "the exit callback has no captured state"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Sys/close_fd.jet",
      "line": 7,
      "column": 13,
      "reason": "close an invalid descriptor without changing process state"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Sys/fork.jet",
      "line": 5,
      "column": 5,
      "reason": "fork and let the child return immediately"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Sys/getpriority.jet",
      "line": 5,
      "column": 5,
      "reason": "read the current process priority"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Sys/initgroups.jet",
      "line": 5,
      "column": 5,
      "reason": "probe initgroups with a stable missing user"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Sys/kill.jet",
      "line": 5,
      "column": 5,
      "reason": "check the process group without sending a signal"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Sys/mkfifo.jet",
      "line": 5,
      "column": 5,
      "reason": "probe FIFO creation with an empty path"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Sys/mknod.jet",
      "line": 5,
      "column": 5,
      "reason": "probe device-file creation with a major number out of range"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Sys/pipe.jet",
      "line": 5,
      "column": 5,
      "reason": "open a pipe and observe its descriptor pair"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Sys/reset_signal.jet",
      "line": 5,
      "column": 5,
      "reason": "restore the default disposition of SIGUSR1, which this program never handles, then refuse signal 0"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Sys/set_group_ids.jet",
      "line": 5,
      "column": 5,
      "reason": "set the effective group ID to the one it already is, which needs no privilege, then refuse an ID out of range"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Sys/set_scheduling.jet",
      "line": 5,
      "column": 5,
      "reason": "move this short-lived witness to batch time sharing and back; neither needs privilege"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Sys/set_user_ids.jet",
      "line": 5,
      "column": 5,
      "reason": "set the effective user ID to the one it already is, which needs no privilege, then refuse an ID out of range"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Sys/set_wall_clock.jet",
      "line": 8,
      "column": 5,
      "reason": "a time before 1970 is refused before it reaches the kernel, so the clock never changes"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Sys/setgid.jet",
      "line": 5,
      "column": 5,
      "reason": "probe setgid with an invalid identifier"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Sys/setpgid.jet",
      "line": 5,
      "column": 5,
      "reason": "set the current process into its existing process group"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Sys/setpgrp.jet",
      "line": 5,
      "column": 5,
      "reason": "set the current process group"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Sys/setpriority.jet",
      "line": 5,
      "column": 5,
      "reason": "lower the current process priority for this short-lived witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Sys/setsid.jet",
      "line": 5,
      "column": 5,
      "reason": "create a session when the host permits it"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Sys/setuid.jet",
      "line": 5,
      "column": 5,
      "reason": "probe setuid with an invalid identifier"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Sys/stop.jet",
      "line": 7,
      "column": 13,
      "reason": "stop this dedicated witness successfully"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Sys/umask.jet",
      "line": 5,
      "column": 5,
      "reason": "set a deterministic mask for this short-lived witness"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Sys/wait.jet",
      "line": 5,
      "column": 5,
      "reason": "wait for a child that this witness does not have"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Sys/waitpid.jet",
      "line": 5,
      "column": 5,
      "reason": "poll for a child that this witness does not have"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Tasks/queued_handle.jet",
      "line": 17,
      "column": 5,
      "reason": "the handles stay in this program and never reach the runtime's queue"
    },
    {
      "package": "Tests",
      "file": "Tests/Conformance/Corpus/Core/Tasks/queued_task.jet",
      "line": 5,
      "column": 5,
      "reason": "the handle stays in this program and never reaches the runtime's queue"
    },
    {
      "package": "Tests",
      "file": "Tests/Fixtures/native_inline_c_shared_state.jet",
      "line": 4,
      "column": 1,
      "reason": "updates this program's private counter"
    },
    {
      "package": "Tests",
      "file": "Tests/Fixtures/native_inline_c_shared_state.jet",
      "line": 13,
      "column": 1,
      "reason": "reads the counter defined by fixture_bump"
    },
    {
      "package": "Tests",
      "file": "Tests/Fixtures/native_inline_c_shared_state.jet",
      "line": 25,
      "column": 5,
      "reason": "the counter is private to these two bodies"
    },
    {
      "package": "Tests",
      "file": "Tests/Fuzz/Sema/Differential/ex_crypto_crypto_migration.jet",
      "line": 29,
      "column": 5,
      "reason": "AES-256-GCM protocol interoperability"
    },
    {
      "package": "Tests",
      "file": "Tests/Fuzz/Sema/Differential/ex_safety_typed_sql.jet",
      "line": 19,
      "column": 5,
      "reason": "audited static HTML fragment"
    },
    {
      "package": "Tests",
      "file": "Tests/Fuzz/Sema/Valid/ex_crypto_crypto_suite.jet",
      "line": 40,
      "column": 5,
      "reason": "known-answer check reads the RFC 7748 shared secret"
    },
    {
      "package": "Tests",
      "file": "Tests/Fuzz/Sema/Valid/ex_lowlevel_lowlevel.jet",
      "line": 8,
      "column": 5,
      "reason": "`cell` is live on this stack frame and the pointer never escapes"
    },
    {
      "package": "Tests",
      "file": "Tests/Fuzz/Sema/Valid/ex_lowlevel_lowlevel.jet",
      "line": 22,
      "column": 5,
      "reason": "`cell` is a live Int on this stack frame; the pointer never escapes"
    },
    {
      "package": "Tests",
      "file": "Tests/Fuzz/Sema/Valid/ex_lowlevel_pointer_cast_deref.jet",
      "line": 11,
      "column": 5,
      "reason": "flag is live on this stack frame and the pointer never escapes"
    },
    {
      "package": "Tests",
      "file": "Tests/Run/Comptime/ForeignBranchNotTaken.jet",
      "line": 12,
      "column": 1,
      "reason": "the operands are scalar registers and the early-written r10 clobber does not overlap live inputs"
    },
    {
      "package": "Tests",
      "file": "Tests/Run/Comptime/ForeignBranchNotTaken.jet",
      "line": 24,
      "column": 9,
      "reason": "call the audited register-only assembly contract"
    },
    {
      "package": "Tests",
      "file": "Tests/Run/Comptime/MutableGlobalStartsFromAnyStorableValue.jet",
      "line": 56,
      "column": 5,
      "reason": "one task writes the globals"
    },
    {
      "package": "Tests",
      "file": "Tests/Run/CoreCryptoFoundations/CryptoAeadTamperingIsRejectedAcrossTiers.jet",
      "line": 64,
      "column": 5,
      "reason": "fixed AEAD tamper vector"
    },
    {
      "package": "Tests",
      "file": "Tests/Run/CoreCryptoFoundations/PrimitiveMatrix.jet",
      "line": 101,
      "column": 5,
      "reason": "known-answer check reads the RFC 7748 shared secret"
    },
    {
      "package": "Tests",
      "file": "Tests/Run/CoreCryptoFoundations/PrimitiveMatrix.jet",
      "line": 166,
      "column": 5,
      "reason": "expert known-answer vectors need raw key bytes"
    },
    {
      "package": "Tests",
      "file": "Tests/Run/CoreIO/CleanupMatrix.jet",
      "line": 34,
      "column": 5,
      "reason": "the stop runs the shared cleanup boundary"
    },
    {
      "package": "Tests",
      "file": "Tests/Run/CoreIO/CleanupMatrix.jet",
      "line": 82,
      "column": 5,
      "reason": "the exit callbacks have no captured state"
    },
    {
      "package": "Tests",
      "file": "Tests/Run/Dyn/NumberInUnsafe.jet",
      "line": 7,
      "column": 5,
      "reason": "the literal below is a valid JSON number lexeme"
    },
    {
      "package": "Tests",
      "file": "Tests/Run/FailureFoundation/TransactOSStop.jet",
      "line": 19,
      "column": 5,
      "reason": "the stop runs the shared cleanup boundary"
    },
    {
      "package": "Tests",
      "file": "Tests/Run/PatternsAndFields/FixedSizeListWidensAtCoreCall.jet",
      "line": 5,
      "column": 5,
      "reason": "fixed signature vector"
    },
    {
      "package": "Tests",
      "file": "Tests/Run/TextUnicode/StringSlicesShareBytes.jet",
      "line": 16,
      "column": 5,
      "reason": "reads a storage word of a String the caller holds"
    },
    {
      "package": "Tests",
      "file": "Tests/Run/UnsafeAndRuntime/AsmSevenInputsPushToTheStack.jet",
      "line": 7,
      "column": 1,
      "reason": "the syscall may read at most four initialized stack words and retains no pointer; all pushes are balanced before return"
    },
    {
      "package": "Tests",
      "file": "Tests/Run/UnsafeAndRuntime/AsmSevenInputsPushToTheStack.jet",
      "line": 54,
      "column": 5,
      "reason": "Linux getpid syscall 39 ignores all argument registers and retains no stack pointer"
    },
    {
      "package": "Tests",
      "file": "Tests/Run/UnsafeAndRuntime/CLayoutPtrFieldAndAdd.jet",
      "line": 11,
      "column": 1,
      "reason": "caller guarantees pointer references a live aligned Entry"
    },
    {
      "package": "Tests",
      "file": "Tests/Run/UnsafeAndRuntime/CLayoutPtrFieldAndAdd.jet",
      "line": 23,
      "column": 5,
      "reason": "table is live on the stack for the duration of the block and indices 0..3 stay in bounds"
    },
    {
      "package": "Tests",
      "file": "Tests/Run/UnsafeAndRuntime/MemFromAddrDirect.jet",
      "line": 11,
      "column": 5,
      "reason": "the borrowed value is live in the caller and the pointer never escapes"
    },
    {
      "package": "Tests",
      "file": "Tests/Run/UnsafeAndRuntime/NativeGlobalWord.jet",
      "line": 6,
      "column": 5,
      "reason": "run, the program's one thread, is the only writer"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/AuditedGateLadderForbidden/run.jet",
      "line": 3,
      "column": 5,
      "reason": "the organization policy refuses this audited escape"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/CheckRemovalGateForbiddenByOrganization/run.jet",
      "line": 7,
      "column": 5,
      "reason": "the caller passes a list with an item"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/E0455_unchecked_unknown_check.jet",
      "line": 5,
      "column": 5,
      "reason": "the caller passes a list with an item"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/E3113PackageWithoutKernelFiles/run.jet",
      "line": 6,
      "column": 1,
      "reason": "the caller releases the storage with `free_raw`, exactly once"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/E3113RawMemoryOutsideKernel/kernel.jet",
      "line": 4,
      "column": 1,
      "reason": "the caller releases the storage with `free_raw`, exactly once"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/E3113RawMemoryOutsideKernel/run.jet",
      "line": 5,
      "column": 1,
      "reason": "the caller releases the storage with `free_raw`, exactly once"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/E3113RuntimeUnitSourceOutsideKernel/run.jet",
      "line": 6,
      "column": 1,
      "reason": "each caller vouches for the address"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/E3113RuntimeUnitSourceOutsideKernel/run.jet",
      "line": 10,
      "column": 5,
      "reason": "the kernel's own leaf reads a word its caller lends"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/E3113RuntimeUnitSourceOutsideKernel/run.jet",
      "line": 16,
      "column": 5,
      "reason": "the host holds the word at this address"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/E3114RawAddressIntoKernel/run.jet",
      "line": 8,
      "column": 5,
      "reason": "the caller hands the address of a live Int"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/E3114RawAddressIntoKernel/run.jet",
      "line": 18,
      "column": 5,
      "reason": "kernel code hands the address of a live Int"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/Effects/export_c_touches_module_state_is_e3219.jet",
      "line": 10,
      "column": 5,
      "reason": "raw word"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/Effects/generic_trait_call_into_unsafe_gate_is_e0749.jet",
      "line": 9,
      "column": 41,
      "reason": "negation needs no check"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/Effects/prohibited_effect_denied_instance_row.jet",
      "line": 10,
      "column": 13,
      "reason": "an empty gate is still a gate"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/GatesLoadPackageCeiling/run.jet",
      "line": 2,
      "column": 5,
      "reason": "audited load-only gate"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/Ownership/linear_holder_dropped_owes_consume.jet",
      "line": 33,
      "column": 5,
      "reason": "the lease's job is done by hand here"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/Ownership/raw_window_read_after_its_owner_is_released.jet",
      "line": 11,
      "column": 5,
      "reason": "the cells hold no resource, so spending them frees nothing"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/Ownership/raw_window_read_after_its_owner_is_released.jet",
      "line": 16,
      "column": 5,
      "reason": "the window covers exactly the two Int fields, which `cells` keeps"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/PolicyPackageWidening/run.jet",
      "line": 5,
      "column": 5,
      "reason": "prints a constant"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/SecretsExpiry/expiring_secret_loan_rejects_move_variadic_and_drop_paths_3.jet",
      "line": 13,
      "column": 9,
      "reason": "attempt to discard a loan"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/Taint/external_boundaries_seed_origin_facts.jet",
      "line": 5,
      "column": 5,
      "reason": "audit"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/Taint/external_boundaries_seed_origin_facts_2.jet",
      "line": 5,
      "column": 5,
      "reason": "audit"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/Taint/external_boundaries_seed_origin_facts_3.jet",
      "line": 5,
      "column": 5,
      "reason": "audit"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/Taint/external_boundaries_seed_origin_facts_4.jet",
      "line": 6,
      "column": 5,
      "reason": "audit"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/Taint/external_boundaries_seed_origin_facts_5.jet",
      "line": 9,
      "column": 5,
      "reason": "audit"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/Taint/origin_facts_clear_only_after_typed_decode.jet",
      "line": 5,
      "column": 5,
      "reason": "audit"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/Taint/origin_facts_clear_only_after_typed_decode_2.jet",
      "line": 15,
      "column": 5,
      "reason": "audit"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/Taint/origin_marked_text_rejects_raw_sinks.jet",
      "line": 5,
      "column": 5,
      "reason": "audit"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/Taint/origin_marked_text_rejects_raw_sinks.jet",
      "line": 6,
      "column": 5,
      "reason": "audit"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/Taint/origin_marked_text_rejects_raw_sinks.jet",
      "line": 7,
      "column": 5,
      "reason": "audit"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/UnsafeAndRuntime/VolatileWriteEmitIsByteExact/run.jet",
      "line": 3,
      "column": 1,
      "reason": "UART TX register is mapped by the target machine"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/UnsafeAndRuntime/raw_address_of_a_temporary_is_refused.jet",
      "line": 6,
      "column": 5,
      "reason": "the pointer would name the call's result"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/UnsafeEffectBudget/unsafedep/unsafedep.jet",
      "line": 3,
      "column": 5,
      "reason": "audited peek"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/UnsafeForbidden/run.jet",
      "line": 2,
      "column": 5,
      "reason": "not allowed"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/UnsafeForbiddenByOrganizationPolicy/run.jet",
      "line": 5,
      "column": 5,
      "reason": "the organization policy forbids this escape"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/UnsafePerSite/run.jet",
      "line": 2,
      "column": 5,
      "reason": "selection required"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/UnsafePerSiteMissingChoice/run.jet",
      "line": 5,
      "column": 5,
      "reason": "selection required"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/cffi_e3202_export_pointer_result.jet",
      "line": 7,
      "column": 5,
      "reason": "the caller passes a slot followed by another Int"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/cffi_out_pointer_requires_unsafe.jet",
      "line": 14,
      "column": 1,
      "reason": "the local slot remains live for the complete C call"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/changeset_a_failed_handler_publishes_none.jet",
      "line": 28,
      "column": 25,
      "reason": "generated"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/crypto_argon2id_literal_policy.jet",
      "line": 9,
      "column": 5,
      "reason": "fixed password-hash vectors"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/crypto_argon2id_literal_policy_type_precedence.jet",
      "line": 9,
      "column": 5,
      "reason": "fixed password-hash vector"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/crypto_argon2id_literal_policy_valid.jet",
      "line": 9,
      "column": 5,
      "reason": "protocol-selected password policy"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/crypto_argon2id_literal_policy_valid.jet",
      "line": 17,
      "column": 5,
      "reason": "fixed password-hash vectors"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/crypto_expert_material_length.jet",
      "line": 12,
      "column": 5,
      "reason": "fixed interop vectors"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/crypto_expert_material_length_type_precedence.jet",
      "line": 5,
      "column": 5,
      "reason": "fixed interop vector"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/crypto_expert_material_length_valid.jet",
      "line": 5,
      "column": 5,
      "reason": "protocol-selected interop material"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/crypto_expert_material_length_valid.jet",
      "line": 17,
      "column": 5,
      "reason": "fixed interop vectors"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/crypto_expert_nonce_callback_bound_precedence.jet",
      "line": 13,
      "column": 5,
      "reason": "fixed interop vector"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/crypto_expert_nonce_correct.jet",
      "line": 5,
      "column": 5,
      "reason": "fixed interop vectors"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/crypto_expert_nonce_effect_bound_precedence.jet",
      "line": 10,
      "column": 5,
      "reason": "fixed interop vector"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/crypto_expert_nonce_effect_precedence.jet",
      "line": 10,
      "column": 5,
      "reason": "fixed interop vector"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/crypto_expert_nonce_effect_prohibition_precedence.jet",
      "line": 10,
      "column": 5,
      "reason": "fixed interop vector"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/crypto_expert_nonce_effect_unknown_precedence.jet",
      "line": 10,
      "column": 5,
      "reason": "fixed interop vector"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/crypto_expert_nonce_length.jet",
      "line": 5,
      "column": 5,
      "reason": "fixed interop vector"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/crypto_expert_nonce_region_authority_precedence.jet",
      "line": 9,
      "column": 5,
      "reason": "fixed interop vector"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/crypto_expert_nonce_trait_dispatch_precedence.jet",
      "line": 9,
      "column": 5,
      "reason": "fixed interop vector"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/crypto_expert_nonce_type_precedence.jet",
      "line": 5,
      "column": 5,
      "reason": "fixed interop vector"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/crypto_hkdf_output_length.jet",
      "line": 9,
      "column": 5,
      "reason": "fixed interop vector"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/crypto_hkdf_output_type_precedence.jet",
      "line": 5,
      "column": 5,
      "reason": "fixed interop vector"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/crypto_hkdf_output_valid.jet",
      "line": 8,
      "column": 5,
      "reason": "protocol-selected output length"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/crypto_hkdf_output_valid.jet",
      "line": 16,
      "column": 5,
      "reason": "fixed interop vectors"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/discarded_pure_quiet.jet",
      "line": 47,
      "column": 5,
      "reason": "the test deliberately keeps this stderr write behind its audit boundary"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/dsl_raw_requires_unsafe.jet",
      "line": 14,
      "column": 5,
      "reason": "audited literal"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/e3106_unsafe_skip_without_per_site.jet",
      "line": 3,
      "column": 5,
      "reason": "reads a checked constant"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/e3108_unsafe_assert_unattached.jet",
      "line": 3,
      "column": 5,
      "reason": "checks ordering"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/e3108_unsafe_assert_unknown.jet",
      "line": 6,
      "column": 5,
      "reason": "local pointer"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/ffi_asm_duplicate_clobber.jet",
      "line": 3,
      "column": 1,
      "reason": "each discarded register is named once"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/ffi_asm_float_signature.jet",
      "line": 3,
      "column": 1,
      "reason": "register-only increment"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/ffi_asm_missing_return_anchor.jet",
      "line": 3,
      "column": 1,
      "reason": "cycle counter"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/ffi_asm_no_mem.jet",
      "line": 1,
      "column": 1,
      "reason": "register-only increment"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/ffi_asm_return_clobber.jet",
      "line": 3,
      "column": 1,
      "reason": "the result register is overwritten by the body"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/ffi_asm_unencoded_mnemonic.jet",
      "line": 3,
      "column": 1,
      "reason": "the body writes only its result register"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/ffi_asm_unknown_clobber.jet",
      "line": 3,
      "column": 1,
      "reason": "the body declares only audited registers"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/ffi_body_not_string.jet",
      "line": 1,
      "column": 1,
      "reason": "demo"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/ffi_inline_asm_call_needs_unsafe_region.jet",
      "line": 3,
      "column": 1,
      "reason": "the operands are scalar registers and r10 is a declared clobber"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/ffi_inline_asm_call_needs_unsafe_region.jet",
      "line": 14,
      "column": 5,
      "reason": "call the audited register-only assembly contract"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/ffi_inline_c_call_needs_unsafe_region.jet",
      "line": 1,
      "column": 1,
      "reason": "the scalar ABI contract matches the C definition"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/ffi_inline_c_call_needs_unsafe_region.jet",
      "line": 7,
      "column": 5,
      "reason": "call the audited inline C contract"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/ffi_inline_c_mismatch.jet",
      "line": 1,
      "column": 1,
      "reason": "deliberate mismatch fixture"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/ffi_inline_cpp_call_needs_unsafe_region.jet",
      "line": 1,
      "column": 1,
      "reason": "the scalar ABI contract matches the C++ definition"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/ffi_inline_cpp_call_needs_unsafe_region.jet",
      "line": 7,
      "column": 5,
      "reason": "call the audited inline C++ contract"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/ffi_unknown_argument.jet",
      "line": 1,
      "column": 1,
      "reason": "demo"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/ffi_unknown_language.jet",
      "line": 1,
      "column": 1,
      "reason": "demo"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/inline_always_foreign.jet",
      "line": 5,
      "column": 1,
      "reason": "register-only increment"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/inline_always_foreign.jet",
      "line": 10,
      "column": 1,
      "reason": "the scalar ABI contract matches the C definition"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/inline_always_foreign.jet",
      "line": 15,
      "column": 1,
      "reason": "this program owns the exit status it passes"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/inline_always_foreign.jet",
      "line": 19,
      "column": 5,
      "reason": "call the audited foreign contracts"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/lowlevel_e3102.jet",
      "line": 2,
      "column": 5,
      "reason": "addr is valid"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/lowlevel_e3103.jet",
      "line": 3,
      "column": 1,
      "reason": "reads through caller-provided raw pointer"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/lowlevel_volatile_write_without_mem.jet",
      "line": 2,
      "column": 5,
      "reason": "addr is valid"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/lowlevel_volatile_write_wrong_ptr.jet",
      "line": 4,
      "column": 5,
      "reason": "plain ints are not raw pointers"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/lowlevel_volatile_write_wrong_value.jet",
      "line": 6,
      "column": 5,
      "reason": "slot is live and pointer never escapes"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/meta_ladder_add_never_authorizes_unsafe.jet",
      "line": 7,
      "column": 13,
      "reason": "generated"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/prohibited_effect_denial_only_row.jet",
      "line": 15,
      "column": 5,
      "reason": "an empty gate is still a gate"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/raw_ptr_field_and_add_require_unsafe.jet",
      "line": 20,
      "column": 5,
      "reason": "stack local h is live"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/runtime_r0801.jet",
      "line": 8,
      "column": 5,
      "reason": "external address must be a live allocation"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/runtime_r0801_misaligned_without_storage.jet",
      "line": 7,
      "column": 5,
      "reason": "a fixed odd address stands for a pointer with no storage"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/runtime_r0802.jet",
      "line": 7,
      "column": 5,
      "reason": "pointer is used only after arena reset to prove quarantine"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/runtime_r0803.jet",
      "line": 7,
      "column": 5,
      "reason": "the read starts one byte into a live Int"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/runtime_r0804.jet",
      "line": 6,
      "column": 5,
      "reason": "each copy of the pointer releases the block once"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/runtime_r0805.jet",
      "line": 15,
      "column": 1,
      "reason": "`address` is the word its parent shares with it"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/runtime_r0805.jet",
      "line": 22,
      "column": 5,
      "reason": "the task and its parent share one raw word"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/runtime_r0806.jet",
      "line": 12,
      "column": 5,
      "reason": "reads a word taken fresh from the heap"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/runtime_r0807.jet",
      "line": 16,
      "column": 5,
      "reason": "writes the counter's word through the pointer it was given"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/runtime_r0807.jet",
      "line": 23,
      "column": 5,
      "reason": "lends the counter it took from the heap to one call"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/secret_read_requires_unsafe.jet",
      "line": 8,
      "column": 5,
      "reason": "the length leaves this function, never the key bytes"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/sink_needs_dsl_type.jet",
      "line": 20,
      "column": 5,
      "reason": "audited: the text is a fixed literal"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/target_mmio_outside_region_e3313.jet",
      "line": 7,
      "column": 5,
      "reason": "this address is past the board's peripheral region"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/unchecked_gate_forbidden.jet",
      "line": 8,
      "column": 5,
      "reason": "every position is below xs.len()"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/unsafe_block_after_statement_parse_error.jet",
      "line": 8,
      "column": 5,
      "reason": "target outlives the read in this frame"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/unsafe_deny_root.jet",
      "line": 9,
      "column": 5,
      "reason": "`cell` is live for the whole read"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/unsafe_effect_module_cap.jet",
      "line": 4,
      "column": 5,
      "reason": "audited peek"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/unsafe_effect_prohibition_transitive.jet",
      "line": 4,
      "column": 5,
      "reason": "audited peek"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/unsafe_obligation_missing.jet",
      "line": 5,
      "column": 5,
      "reason": "local pointer"
    },
    {
      "package": "Tests",
      "file": "Tests/UI/unsafe_obligation_no_bleed.jet",
      "line": 6,
      "column": 5,
      "reason": "two independent pointer operations"
    },
    {
      "package": "Tests",
      "file": "Tests/UILint/inline_asm_reads_its_core_mem_gate.jet",
      "line": 8,
      "column": 1,
      "reason": "the operands are scalar registers and the early-written r10 clobber does not overlap live inputs"
    },
    {
      "package": "Tests",
      "file": "Tests/UILint/inline_asm_reads_its_core_mem_gate.jet",
      "line": 19,
      "column": 5,
      "reason": "call the audited register-only assembly contract"
    },
    {
      "package": "Tests",
      "file": "Tests/UILint/raw_pointer_reads_its_core_mem_gate.jet",
      "line": 10,
      "column": 5,
      "reason": "the local cell is live for this raw read"
    },
    {
      "package": "Tools",
      "file": "Tools/Agent/Cache/Lanes.jet",
      "line": 307,
      "column": 21,
      "reason": "the guard signals only compiler, build and test jobs of this user, chosen by name from /proc"
    },
    {
      "package": "Tools",
      "file": "Tools/Agent/Orchestrator/LaneCommit.jet",
      "line": 224,
      "column": 5,
      "reason": "signal 0 delivers nothing: it only asks whether a queued job's caller still runs"
    },
    {
      "package": "Tools",
      "file": "Tools/CI/CompiledWorkloadPeerLauncher.jet",
      "line": 656,
      "column": 9,
      "reason": "posix kill: every process in the sandbox's private PID namespace except its init and this supervisor belongs to the supervised command"
    },
    {
      "package": "Tools",
      "file": "Tools/CI/CompiledWorkloadPeerLauncher.jet",
      "line": 670,
      "column": 5,
      "reason": "posix signal reset + kill: restore SIG_DFL for one signal number, then re-raise it on this process so the caller observes the supervised command's signal"
    },
    {
      "package": "Tools",
      "file": "Tools/CI/CompiledWorkloadPeerProbe.jet",
      "line": 78,
      "column": 5,
      "reason": "posix kill: the probe ends itself with SIGTERM so the check observes the launcher propagating a signal death"
    },
    {
      "package": "Tools",
      "file": "Tools/Packaging/NativeCCompiler.jet",
      "line": 77,
      "column": 9,
      "reason": "re-raise the compiler's terminating signal on this process, as the parent shell expects"
    },
    {
      "package": "Tools",
      "file": "Tools/Perf/AsmParity/Allocfree/run.jet",
      "line": 48,
      "column": 5,
      "reason": "each slot holds the address of one block alloc_raw gave and nothing else does; the block is released once, before its slot takes the next one or after the passes"
    },
    {
      "package": "Tools",
      "file": "Tools/Perf/AsmParity/Memcopy/run.jet",
      "line": 64,
      "column": 5,
      "reason": "the block holds the source, the target and the moved bytes, LARGEST bytes and their room each, every offset stays inside its room, and the block is freed once after the passes"
    },
    {
      "package": "Tools",
      "file": "Tools/Perf/AsmParity/Memfill/run.jet",
      "line": 52,
      "column": 5,
      "reason": "the block holds LARGEST bytes and their room, every fill stays inside it, and the block is freed once after the passes"
    },
    {
      "package": "Tools",
      "file": "Tools/Perf/AsmParity/Rawword/run.jet",
      "line": 44,
      "column": 5,
      "reason": "the block holds WORDS words, every index is below WORDS, and the block is freed once after the passes"
    },
    {
      "package": "Tools",
      "file": "Tools/Perf/AsmParity/Resize/run.jet",
      "line": 54,
      "column": 5,
      "reason": "every append reads the first `op.size` of the 64 bytes `source` holds, and `source` neither grows nor drops while the appends run"
    },
    {
      "package": "Tools",
      "file": "Tools/Perf/CodegenCeiling/ZeroCost/Direct/main.jet",
      "line": 25,
      "column": 9,
      "reason": "each index is checked against the block's `count` words, and the block is released once, at the end of the turn"
    },
    {
      "package": "Tools",
      "file": "Tools/Perf/CodegenCeiling/ZeroCost/Direct/main.jet",
      "line": 47,
      "column": 5,
      "reason": "each index is checked against the block's `count` words, and each block is released once"
    },
    {
      "package": "Tools",
      "file": "Tools/Perf/CodegenCeiling/ZeroCost/Direct/main.jet",
      "line": 76,
      "column": 5,
      "reason": "both blocks hold WORDS words, each index is below WORDS, and each block is released once, at the end"
    },
    {
      "package": "Tools",
      "file": "Tools/Perf/CodegenCeiling/ZeroCost/Direct/main.jet",
      "line": 133,
      "column": 9,
      "reason": "each index is checked against the mapping's `count` words, and the region stays mapped until its close"
    },
    {
      "package": "Tools",
      "file": "Tools/Perf/CodegenCeiling/ZeroCost/Direct/main.jet",
      "line": 158,
      "column": 5,
      "reason": "the block holds `count` words, each index is below `count`, and the block is released once, at the end"
    },
    {
      "package": "Tools",
      "file": "Tools/Perf/CodegenCeiling/ZeroCost/Kernel/kernel.jet",
      "line": 14,
      "column": 9,
      "reason": "the block is used only through this owner, which releases it once, at close"
    },
    {
      "package": "Tools",
      "file": "Tools/Perf/CodegenCeiling/ZeroCost/Kernel/kernel.jet",
      "line": 24,
      "column": 9,
      "reason": "`at` is one of the owner's live words"
    },
    {
      "package": "Tools",
      "file": "Tools/Perf/CodegenCeiling/ZeroCost/Kernel/kernel.jet",
      "line": 29,
      "column": 9,
      "reason": "`at` is one of the owner's live words"
    },
    {
      "package": "Tools",
      "file": "Tools/Perf/CodegenCeiling/ZeroCost/Kernel/kernel.jet",
      "line": 36,
      "column": 9,
      "reason": "the owner keeps its `count` words alive while the View lives"
    },
    {
      "package": "Tools",
      "file": "Tools/Perf/CodegenCeiling/ZeroCost/Kernel/kernel.jet",
      "line": 43,
      "column": 9,
      "reason": "the owner's words are live I64s, which own nothing"
    },
    {
      "package": "Tools",
      "file": "Tools/Perf/CodegenCeiling/ZeroCost/Kernel/kernel.jet",
      "line": 51,
      "column": 9,
      "reason": "both owners hold at least `count` live I64s"
    },
    {
      "package": "Tools",
      "file": "Tools/Perf/CodegenCeiling/ZeroCost/Kernel/kernel.jet",
      "line": 59,
      "column": 9,
      "reason": "both owners hold `count` live I64s"
    },
    {
      "package": "Tools",
      "file": "Tools/Perf/CodegenCeiling/ZeroCost/Kernel/kernel.jet",
      "line": 72,
      "column": 9,
      "reason": "the fresh block takes the owner's words, and the old block is released once, here"
    },
    {
      "package": "Tools",
      "file": "Tools/Perf/CodegenCeiling/ZeroCost/Kernel/kernel.jet",
      "line": 86,
      "column": 13,
      "reason": "`base` came from `alloc_raw` at `claim` or `grow`, and the owner is spent here"
    },
    {
      "package": "Tools",
      "file": "Tools/Perf/CodegenCeiling/ZeroCost/Kernel/kernel.jet",
      "line": 122,
      "column": 9,
      "reason": "the region's pages stay mapped, private and writable until the owner closes it"
    },
    {
      "package": "Tools",
      "file": "Tools/Perf/CodegenCeiling/ZeroCost/Kernel/kernel.jet",
      "line": 132,
      "column": 9,
      "reason": "`at` is one of the mapping's words"
    },
    {
      "package": "Tools",
      "file": "Tools/Perf/CodegenCeiling/ZeroCost/Kernel/kernel.jet",
      "line": 139,
      "column": 9,
      "reason": "`at` is one of the mapping's words"
    }
  ]
}
-->

### Counts

| crate/package | regions |
| --- | ---: |
| Compiler | 848 |
| Core | 201 |
| Docs | 7 |
| Examples | 51 |
| Jetpack | 4 |
| Tests | 680 |
| Tools | 28 |
| **total** | **1819** |

### Regions

| crate/package | file | line | reason |
| --- | --- | ---: | --- |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 272:5 | "`address` is the fresh mapping just made, page-rounded past the NUL" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 540:9 | "a private read-only view of the memfd aliases nothing writable" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 610:17 | "loader_map_file mapped this segment private and writable at its vaddr above" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 632:5 | "MAP_FIXED_NOREPLACE never replaces an existing mapping" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 675:5 | "MAP_FIXED replaces only the image's own reserved pages" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 680:9 | "the bytes lie in the segment's last file page, mapped private and writable above" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 690:1 | "the caller mapped [from, to) + delta private and writable" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 752:5 | "MAP_FIXED replaces only the view's own fresh pages" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 756:5 | "the bytes lie in the view's last image page, mapped private and writable above" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 759:5 | "the view's image pages are mapped private and writable above" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 763:9 | "MAP_FIXED replaces only the view's own fresh pages; the memfd is never written again" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 769:9 | "MAP_FIXED replaces only the view's own fresh pages past the program part; the table goes to more of them, the ELF header to the view's first page, mapped private and writable above" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 1227:5 | "the timespec lies in the fresh zeroed page; nanosleep only reads it" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 1235:1 | "the caller owns the stack bytes below `at`" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 1245:1 | "the caller owns the stack bytes below `at`" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 1368:1 | "the map's 104 bytes lie in the caller's data page, in its mm-map room; brk(0) only reports the current break" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 1460:1 | "the caller's executor page is its own fresh read+write mapping of one page" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 1507:5 | "the data page is this plan's own fresh mapping" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 1520:5 | "`executor` is the one-page read+write mapping just made for it" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 1546:13 | "the scratch's first word is the action rt_sigaction just wrote" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 1563:5 | "a fresh anonymous reservation aliases nothing" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 1585:5 | "getrandom fills the 16 stack bytes at `random`, and each string goes below them, in the fresh main stack this plan owns" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 1650:5 | "the words lie in the stack mapping, above its guard page" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 1653:5 | "the data page's mm-map room is this plan's own" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 1676:5 | "the block is this plan's own fresh mapping of plan_size bytes" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 1698:5 | "the executor's records only reset process state; it then enters the loaded image on its own stack" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 1778:5 | "`executor` is the one-page read+write mapping just made for it" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 1794:5 | "the block is this plan's own fresh mapping of plan_size bytes" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 1826:5 | "the record block holds its count, then that many records of eight words; madvise only marks whether a fork copies the mappings the child unmaps; the executor's first record forks, and the child runs only the executor and enters the image, whose pages and the plan's it keeps" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 1890:5 | "landlock_create_ruleset reads the 8-byte handled-access word at the start of the fresh page" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 1900:9 | "`page` is this function's fresh scratch page" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 1907:13 | "`page` is this function's fresh scratch page" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 1934:1 | "landlock_add_rule reads the packed 12-byte rule this writes at the start of the caller's scratch `page`; openat reads the NUL-terminated path at `name`, and the O_PATH fd is this function's" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 1961:5 | "wait4 writes one int status to the fresh page" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 2050:5 | "the bytes below `at` and the two arrays lie in the fresh block mapped above, sized for every string and word" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 2416:9 | "PTRACE_SETOPTIONS on the helper's own stopped tracee" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 2439:5 | "PTRACE_SETOPTIONS on the helper's own stopped tracee" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 2487:9 | "fork copies this thread alone; the helper and the program it starts make only system calls on words computed before the fork and on the shared scratch page, allocating nothing, so no lock another thread held at the fork can stop them; execve reads the argument block" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 2543:9 | "the program stored its refused PTRACE_TRACEME's result in the shared scratch page before it exited" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 2562:1 | "`call` is the call words of the trace's scratch page, which the helper shares with this process; the helper makes the system calls the words name" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 2584:1 | "`call` is the call words of the trace's scratch page, which the helper shares with this process; wait4 and PTRACE_GETREGS write only the scratch page's status word, rusage and register block" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 2609:5 | "the helper's step writes the status word, the rusage and the register block of the trace's scratch page, which are read once it answers" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 2641:5 | "socketpair and pipe2 each write their two int descriptors to the trace's scratch word, which is read before the next call" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 2678:1 | "fcntl, dup2, dup3, close_range and exit_group of the helper's own descriptors and itself" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 2726:9 | "fork copies this thread alone; the helper makes only system calls on words computed before the fork and on the shared scratch page, allocating nothing, so no lock another thread held at the fork can stop it" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 2771:5 | "the helper's PTRACE_SEIZE and PTRACE_INTERRUPT of a thread of the program it is to trace" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 2785:5 | "the helper's PTRACE_DETACH of its own stopped tracee" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 2794:1 | "the helper makes the system call as given; an argument that points into memory points into the trace's scratch page, the only memory it shares with this process" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 2799:5 | "the call's number and arguments fill the first seven words of the trace's call; sendto reads its signal byte" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 2821:5 | "read writes one byte to the trace's call signal byte; the helper stored the result before it answered" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 2837:5 | "the helper's wait4 writes one int status to the trace's scratch word" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 2855:5 | "the helper's wait4 writes one int status to the trace's scratch word" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 2877:9 | "the helper's wait4 writes one int status to the trace's scratch word; poll reads and writes the one pollfd at LOADER_TRACE_POLL, in the scratch page" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 2909:5 | "PTRACE_SETOPTIONS on a stopped thread of the helper's own tracee" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 2942:5 | "the helper's PTRACE_CONT, PTRACE_SINGLESTEP or PTRACE_SYSCALL on its own stopped tracee" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 2951:5 | "the helper's PTRACE_PEEKDATA stores the tracee's word to the trace's scratch word" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 2962:5 | "the helper's PTRACE_POKEDATA writes one word of its own stopped tracee" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 2978:9 | "process_vm_readv reads the two iovecs at LOADER_TRACE_IOV and writes at most `want` bytes from LOADER_TRACE_BYTES, inside the trace's scratch page" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 3009:5 | "the mem file's NUL-terminated path, then each piece of `bytes`, at most `chunk` long, are copied to LOADER_TRACE_BYTES of the trace's scratch page, inside it, and openat and pwrite64 read them there" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 3044:5 | "the helper's PTRACE_GETREGS writes the register block at the start of the trace's scratch page" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 3056:5 | "the helper's PTRACE_GETFPREGS writes the 512-byte block at LOADER_TRACE_BYTES of the trace's scratch page, inside it, and the block is copied from there" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 3072:5 | "the helper's PTRACE_SETREGS reads the register block written at the start of the trace's scratch page" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 3084:5 | "the helper's PTRACE_PEEKUSER stores one word of its own stopped tracee's user area to the trace's scratch word" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 3097:5 | "the helper's PTRACE_POKEUSER writes one debug register of its own stopped tracee" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 3115:5 | "the helper's PTRACE_GETEVENTMSG stores the message to the trace's scratch word" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 3131:5 | "the helper's PTRACE_GETSIGINFO writes the 128-byte siginfo at the start of the trace's scratch page" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 3148:5 | "the helper's wait4 writes one int status to the trace's scratch word" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 3171:9 | "the helper's wait4 writes one int status to the trace's scratch word; nanosleep reads the timespec at LOADER_TRACE_SLEEP, in the scratch page" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 3210:17 | "the helper's PTRACE_CONT of a stopped thread of its own tracee, which the kill ends" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 3369:5 | "`attr` is the fresh zeroed page just mapped: the attribute block at its start, the clock's two words at its middle" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 3381:1 | "the caller's zeroed attribute block `attr`, LOADER_PERF_ATTR_SIZE bytes" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 3421:1 | "clock_gettime writes two words at the caller's `scratch`, read before the next" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 3435:9 | "the ring is this sampler's live shared mapping: its header page, then `size` data bytes the kernel wrote up to data_head, read before data_tail lets it write there again" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 3562:5 | "the attribute block goes to the command's fresh page's attribute words" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 3575:5 | "clock_gettime writes the command's page's read words" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 3716:5 | "each pipe2 writes its two descriptors to the fresh page's status word, which is read before the next" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 3731:9 | "fork copies this thread alone; the child makes only system calls on words computed before the fork and on its copy of the page, allocating nothing, so no lock another thread held at the fork can stop it; execve reads the argument block" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 3772:5 | "read fills the failed execve's word of the command's page" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 3800:5 | "the command's page holds the wait status and rusage its reap wrote" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 3829:5 | "the attributes go to the command's fresh page's attribute words" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 3853:5 | "each read goes to the command's page's read words" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 3867:1 | "pipe2 writes two int descriptors to the caller's word `word`, read at once" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 3881:1 | "close, read, write, execve and exit_group of the child's own descriptors and itself; `page` is its copy of the counted run's page, and execve reads the argument block" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 3902:1 | "the attributes go to the caller's zeroed counted-run page `page`, which perf_event_open only reads" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 3934:5 | "the attributes go to the fresh page's attribute words" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 3954:5 | "each read goes to the counters' own page's read words" |
| Compiler | Compiler/JetBackend/Source/Image/Loader.jet | 3967:1 | "read fills three words of the caller's counted-run page `page`" |
| Compiler | Compiler/JetBackend/Source/Image/SessionHost.jet | 66:9 | "the scratch mapping is the child's own, made above" |
| Compiler | Compiler/JetBackend/Source/Image/SessionHost.jet | 153:9 | "getrandom wrote the scratch page's first word" |
| Compiler | Compiler/JetBackend/Source/Image/SessionHost.jet | 190:1 | "pipe2 writes two descriptors into the first word of the caller's scratch page" |
| Compiler | Compiler/JetBackend/Source/Image/SessionHost.jet | 240:1 | "the caller owns the `size` bytes at `buffer`, a multiple of 8" |
| Compiler | Compiler/JetBackend/Source/Image/SessionHost.jet | 262:5 | "the buffer is the child's scratch mapping past its first page" |
| Compiler | Compiler/JetBackend/Source/Image/SessionHost.jet | 287:9 | "the poll set is our scratch page's first three entries, which poll reads and writes" |
| Compiler | Compiler/JetBackend/Source/Image/SessionHost.jet | 300:9 | "poll wrote the entries' returned events" |
| Compiler | Compiler/JetBackend/Source/Image/SessionHost.jet | 314:13 | "os_read_i64 just wrote `moved` bytes past the scratch page's first page" |
| Compiler | Compiler/JetBackend/Source/Image/SessionHost.jet | 340:9 | "the poll set is our scratch page's first two entries" |
| Compiler | Compiler/JetBackend/Source/Image/SessionHost.jet | 351:9 | "poll wrote the entries' returned events" |
| Compiler | Compiler/JetBackend/Source/Image/SessionHost.jet | 372:5 | "os_read_i64 just wrote `moved` bytes past the scratch page's first page" |
| Compiler | Compiler/JetBackend/Source/Image/SessionHost.jet | 386:1 | "the caller's `count` bytes at `address` lie in our mapping" |
| Compiler | Compiler/JetBackend/Source/Image/SessionHost.jet | 414:5 | "wait4 wrote the status word" |
| Compiler | Compiler/JetBackend/Source/Image/SessionHost.jet | 856:5 | "the scratch page is this call's own, mapped above" |
| Compiler | Compiler/JetBackend/Source/Image/SessionHost.jet | 881:9 | "os_read_i64 just wrote `moved` bytes into the buffer mapped above" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 199:5 | "the caller owns `address .. address + size` when it names one, so a fixed mapping replaces only its own pages; the pages mapped are the caller's alone" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 209:5 | "the caller owns the mapping and nothing uses it any more" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 223:5 | "the caller owns `address .. address + size` when it names one, so a fixed mapping replaces only its own pages; the pages mapped are the caller's alone" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 231:5 | "the caller owns the mapping and nothing uses it any more" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 241:5 | "the caller owns the mapping and keeps no pointer into it past this call but the result" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 250:5 | "read(2) writes at most `count` bytes into the caller's live buffer at `buffer`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 256:5 | "write(2) reads at most `count` bytes from the caller's live buffer at `buffer`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 262:5 | "open(2) reads the caller's NUL-terminated path string at `path`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 268:5 | "openat(2) reads the caller's NUL-terminated path string at `path`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 274:5 | "close(2) closes descriptor `fd` owned by this process" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 280:5 | "mprotect(2) changes page permissions on whole pages owned by the caller in `address .. address + bytes`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 290:5 | "rt_sigprocmask(2) reads the new mask from one stack word and writes the old into another; neither outlives the call" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 301:5 | "rt_sigaction(2) installs `handler`, which is SIG_DFL, SIG_IGN or a C-ABI export of this image whose signature `flags` names, returning through `restorer`, an rt_sigreturn rail, or with SIG_ERR installs nothing; `old` is zero or the caller's live four-word buffer" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 315:5 | "writev(2) reads `length` bytes from the caller's live buffer at `bytes` (none when zero) and at most eight from a stack-local word; it retains neither pointer" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 327:5 | "clone(2) starts a raw child on the caller's seeded stack; the documented precondition makes the child run only Jet and system calls and keeps the TID words live" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 333:5 | "pwrite64(2) reads at most `count` bytes from the caller's live buffer at `buffer`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 339:5 | "sched_yield(2) takes no pointers and yields the current thread" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 345:5 | "madvise(2) advises the kernel on pages owned by the caller in `address .. address + bytes`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 351:5 | "getpid(2) takes no pointers and returns this process's id" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 357:5 | "socketpair(2) writes two file descriptors into the caller's live 8-byte buffer at `sv`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 363:5 | "fork(2) clones this thread into a child process; the caller obeys async-signal-safe rules in the child" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 369:5 | "kill(2) sends `signal` to `pid` and retains no memory" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 375:5 | "fcntl(2) acts on descriptor `fd` and any live argument buffer `arg` required by `command`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 381:5 | "getcwd(2) writes at most `size` bytes into the caller's live buffer at `buffer`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 387:5 | "readlink(2) reads the NUL-terminated path at `path` and writes at most `size` bytes at `buffer`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 393:5 | "getrusage(2) writes a struct rusage into the caller's live buffer at `usage`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 405:5 | "arch_prctl(2) sets a segment base to `value`, which the caller vouches is its live TCB or zero, or writes the base into one stack word that does not outlive the call" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 411:5 | "gettid(2) takes no pointers and returns this thread's id" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 417:5 | "timer_create(2) reads the caller's live sigevent and writes the timer id at `timerid`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 423:5 | "timer_settime(2) reads the caller's live itimerspec at `new_value` and writes `old_value` when non-zero" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 429:5 | "clock_gettime(2) writes two timespec words at the caller's live `timespec`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 435:5 | "exit_group(2) terminates all threads in this process with `status`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 441:5 | "tgkill(2) sends `signal` to thread `tid` of thread group `tgid`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 447:5 | "perf_event_open(2) reads the caller's live perf_event_attr words at `attr`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 453:5 | "getcpu(2) writes the 32-bit CPU id into the caller's live word at `cpu`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 459:5 | "process_vm_readv(2) copies between the caller's live local and remote iovec arrays" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 465:5 | "memfd_create(2) reads the caller's NUL-terminated name string at `name`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 471:5 | "pread64(2) writes at most `count` bytes into the caller's live buffer at `buffer`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 477:5 | "dup2(2) duplicates descriptor `oldfd` onto `newfd` for this process" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 483:5 | "execve(2) reads the caller's live NUL-terminated path and NULL-ended argument/environment arrays" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 489:5 | "wait4(2) writes child wait status at `status` and rusage at `rusage` when non-zero" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 495:5 | "ptrace(2) acts on traced process `pid` with caller-vetted `addr` and `data`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 501:5 | "personality(2) queries or sets this process's execution domain flags" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 507:5 | "dup3(2) duplicates descriptor `oldfd` onto `newfd` with `flags` for this process" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 513:5 | "close_range(2) closes this process's descriptors in `first ..= last`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 519:5 | "pause(2) takes no pointers and sleeps this thread until a signal arrives" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 525:5 | "umask(2) takes no pointers and sets this process's file mode creation mask" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 531:5 | "getrlimit(2) writes a two-word struct rlimit into the caller's live buffer at `limit`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 537:5 | "sysinfo(2) writes a struct sysinfo into the caller's live buffer at `info`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 543:5 | "getuid(2) takes no pointers and returns this process's real user id" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 549:5 | "getgid(2) takes no pointers and returns this process's real group id" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 555:5 | "geteuid(2) takes no pointers and returns this process's effective user id" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 561:5 | "getegid(2) takes no pointers and returns this process's effective group id" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 567:5 | "setpgid(2) takes no pointers and moves process `pid` into process group `group`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 573:5 | "getppid(2) takes no pointers and returns this process's parent id" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 579:5 | "getpgrp(2) takes no pointers and returns this process's group id" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 585:5 | "setsid(2) takes no pointers and makes this process a new session's leader" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 591:5 | "getgroups(2) writes at most `size` 32-bit group ids into the caller's live buffer at `list`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 597:5 | "getresuid(2) writes one 32-bit user id at each of the caller's live words `real`, `effective` and `saved`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 603:5 | "getresgid(2) writes one 32-bit group id at each of the caller's live words `real`, `effective` and `saved`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 609:5 | "getpgid(2) takes no pointers and returns process `pid`'s group id" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 615:5 | "getsid(2) takes no pointers and returns process `pid`'s session id" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 621:5 | "sigaltstack(2) reads the caller's live stack_t at `stack` and writes the old one at `old`, each when non-zero; the stack it names stays mapped while installed" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 627:5 | "prctl(2) with an option whose word arguments the caller vets; a pointer argument names the caller's live buffer" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 633:5 | "sched_setaffinity(2) reads `size` bytes of CPU mask from the caller's live buffer at `mask`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 639:5 | "sched_getaffinity(2) writes at most `size` bytes of CPU mask into the caller's live buffer at `mask`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 645:5 | "ioctl(2) `request` on descriptor `fd`; a pointer `arg` names the caller's live buffer of the size `request` reads or writes" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 651:5 | "socket(2) takes no pointers and opens a descriptor this process owns" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 657:5 | "mount(2) reads the caller's live NUL-terminated `source`, `target` and `kind` strings and `data_value` options, each when non-zero" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 663:5 | "unshare(2) takes no pointers and detaches this thread's `flags` namespaces and contexts" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 669:5 | "msync(2) writes back the caller's live file mapping in `address .. address + bytes` and retains no pointer" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 675:5 | "mlock(2) changes only the residency of the caller's pages in `address .. address + bytes`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 681:5 | "mlockall(2) takes no pointers and changes only the residency of this process's pages" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 687:5 | "membarrier(2) takes no pointers and only orders memory across this process's threads" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 693:5 | "sendfile(2) reads and advances the caller's live 8-byte offset at `offset` when it is non-zero" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 699:5 | "connect(2) reads `length` bytes of the caller's live sockaddr at `address`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 705:5 | "sendto(2) reads `length` bytes of the caller's live buffer at `buffer` and, when `address` is non-zero, `address_length` bytes of its live sockaddr" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 711:5 | "recvfrom(2) writes at most `length` bytes into the caller's live buffer at `buffer` and, when `address` is non-zero, the sender's sockaddr there within the live 4-byte length at `address_length`, which it updates" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 717:5 | "sendmsg(2) reads the caller's live msghdr at `message` and every buffer and control block it names" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 723:5 | "recvmsg(2) writes into the live buffers and control block the caller's msghdr at `message` names, and updates that msghdr's lengths and flags" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 729:5 | "shutdown(2) takes no pointers and ends the `how` directions of socket `fd`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 735:5 | "bind(2) reads `length` bytes of the caller's live sockaddr at `address`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 741:5 | "listen(2) takes no pointers and marks socket `fd` passive" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 747:5 | "getsockname(2) writes the socket's sockaddr at `address` within the caller's live 4-byte length at `length`, which it updates" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 753:5 | "getpeername(2) writes the peer's sockaddr at `address` within the caller's live 4-byte length at `length`, which it updates" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 759:5 | "setsockopt(2) reads `length` bytes of the caller's live option value at `value`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 765:5 | "getsockopt(2) writes the option value at `value` within the caller's live 4-byte length at `length`, which it updates" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 771:5 | "accept4(2) writes the peer's sockaddr at `address`, when it is non-zero, within the caller's live 4-byte length at `length`, which it updates" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 777:5 | "copy_file_range(2) reads and advances the caller's live 8-byte offsets at `in_offset` and `out_offset`, each when non-zero" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 783:5 | "stat(2) reads the NUL-terminated path at `path` and writes a struct stat into the caller's live buffer at `buffer`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 789:5 | "fstat(2) writes a struct stat into the caller's live buffer at `buffer`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 795:5 | "lstat(2) reads the NUL-terminated path at `path` and writes a struct stat into the caller's live buffer at `buffer`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 801:5 | "poll(2) reads and updates `count` pollfd records in the caller's live array at `fds`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 807:5 | "lseek(2) takes no pointers and moves descriptor `fd`'s offset" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 813:5 | "access(2) reads the NUL-terminated path at `path`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 819:5 | "pipe(2) writes two 4-byte descriptors into the caller's live buffer at `fds`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 825:5 | "nanosleep(2) reads the caller's live timespec at `request` and, when `remaining` is non-zero, writes the unslept time there" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 831:5 | "flock(2) takes no pointers and locks or unlocks descriptor `fd`'s open file" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 837:5 | "fsync(2) takes no pointers and flushes descriptor `fd`'s file" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 843:5 | "ftruncate(2) takes no pointers and sets descriptor `fd`'s file length" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 849:5 | "chdir(2) reads the NUL-terminated path at `path` and changes this process's working directory" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 855:5 | "fchdir(2) takes no pointers and changes this process's working directory to descriptor `fd`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 861:5 | "rename(2) reads the NUL-terminated paths at `from` and `to`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 867:5 | "mkdir(2) reads the NUL-terminated path at `path`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 873:5 | "rmdir(2) reads the NUL-terminated path at `path`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 879:5 | "link(2) reads the NUL-terminated paths at `from` and `to`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 885:5 | "unlink(2) reads the NUL-terminated path at `path`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 891:5 | "chmod(2) reads the NUL-terminated path at `path`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 897:5 | "fchmod(2) takes no pointers and sets descriptor `fd`'s file mode" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 903:5 | "chown(2) reads the NUL-terminated path at `path`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 909:5 | "fchown(2) takes no pointers and sets descriptor `fd`'s file owner" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 915:5 | "times(2) writes a struct tms into the caller's live buffer at `buffer` when it is non-zero" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 921:5 | "mknod(2) reads the NUL-terminated path at `path`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 927:5 | "statfs(2) reads the NUL-terminated path at `path` and writes a struct statfs into the caller's live buffer at `buffer`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 933:5 | "fstatfs(2) writes a struct statfs into the caller's live buffer at `buffer`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 939:5 | "getpriority(2) takes no pointers" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 945:5 | "setpriority(2) takes no pointers and sets the nice value of `which` and `who`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 951:5 | "sched_getparam(2) writes a struct sched_param into the caller's live buffer at `param`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 957:5 | "sched_setscheduler(2) reads a struct sched_param from the caller's live buffer at `param`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 963:5 | "sched_getscheduler(2) takes no pointers" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 969:5 | "sched_rr_get_interval(2) writes a timespec into the caller's live buffer at `interval`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 975:5 | "setrlimit(2) reads a struct rlimit from the caller's live buffer at `limit`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 981:5 | "sync(2) takes no arguments and flushes every file system" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 987:5 | "lsetxattr(2) reads the NUL-terminated path at `path` and name at `name`, and `size` bytes of the caller's live value at `value`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 993:5 | "lgetxattr(2) reads the NUL-terminated path at `path` and name at `name`, and writes at most `size` bytes into the caller's live buffer at `value`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 999:5 | "llistxattr(2) reads the NUL-terminated path at `path` and writes at most `size` bytes into the caller's live buffer at `list`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1005:5 | "getdents64(2) writes at most `count` bytes of dirent64 records into the caller's live buffer at `buffer`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1011:5 | "fadvise64(2) takes no pointers and only advises the page cache" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1017:5 | "timer_delete(2) takes no pointers and deletes POSIX timer `timer`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1023:5 | "clock_settime(2) reads the caller's live timespec at `timespec`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1029:5 | "epoll_wait(2) writes at most `count` epoll_event records into the caller's live array at `events`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1035:5 | "epoll_ctl(2) reads the caller's live epoll_event at `event` when it is non-zero" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1041:5 | "ioprio_set(2) takes no pointers and sets the I/O priority of `which` and `who`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1047:5 | "mkdirat(2) reads the NUL-terminated path at `path`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1053:5 | "newfstatat(2) reads the NUL-terminated path at `path` and writes a struct stat into the caller's live buffer at `buffer`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1059:5 | "unlinkat(2) reads the NUL-terminated path at `path`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1065:5 | "renameat(2) reads the NUL-terminated paths at `from` and `to`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1071:5 | "linkat(2) reads the NUL-terminated paths at `from` and `to`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1077:5 | "readlinkat(2) reads the NUL-terminated path at `path` and writes at most `size` bytes into the caller's live buffer at `buffer`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1083:5 | "faccessat(2) reads the NUL-terminated path at `path`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1089:5 | "ppoll(2) reads and updates `count` pollfd records in the caller's live array at `fds`, and reads the live timespec at `timeout` and signal mask at `mask`, each when non-zero" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1095:5 | "utimensat(2) reads the NUL-terminated path at `path`, when it is non-zero, and the caller's two live timespecs at `times`, when non-zero" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1101:5 | "fallocate(2) takes no pointers and allocates or frees descriptor `fd`'s file space" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1107:5 | "epoll_create1(2) takes no pointers and opens an epoll descriptor" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1113:5 | "pipe2(2) writes two 4-byte descriptors into the caller's live buffer at `fds`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1119:5 | "prlimit64(2) reads the caller's live rlimit at `limit` and writes the old one at `old`, each when non-zero" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1125:5 | "syncfs(2) takes no pointers and flushes descriptor `fd`'s file system" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1131:5 | "kcmp(2) takes no pointers and compares two processes' kernel objects" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1137:5 | "renameat2(2) reads the NUL-terminated paths at `from` and `to`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1143:5 | "seccomp(2) reads the caller's live filter program at `args` for SECCOMP_SET_MODE_FILTER, and installs it for this thread for life" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1149:5 | "getrandom(2) writes at most `count` bytes into the caller's live buffer at `buffer`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1155:5 | "statx(2) reads the NUL-terminated path at `path` and writes a struct statx into the caller's live buffer at `buffer`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1161:5 | "pidfd_open(2) takes no pointers and opens a descriptor for process `pid`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1167:5 | "openat2(2) reads the NUL-terminated path at `path` and `size` bytes of the caller's live open_how at `how`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1173:5 | "faccessat2(2) reads the NUL-terminated path at `path`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1179:5 | "futex(2) reads, and for a wait sleeps on, the caller's live aligned 4-byte word at `address`, and reads the live timespec at `timeout` and word at `address2` when `operation` uses them" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1185:5 | "fdatasync(2) takes no pointers and flushes descriptor `fd`'s file data" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1191:5 | "symlink(2) reads the NUL-terminated strings at `target` and `path`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1197:5 | "setuid(2) takes no pointers and changes only this thread's credentials" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1203:5 | "setgid(2) takes no pointers and changes only this thread's credentials" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1209:5 | "setgroups(2) reads `count` 4-byte group IDs from the caller's live list at `list` and changes only this thread's credentials" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1215:5 | "setresuid(2) takes no pointers and changes only this thread's credentials" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1221:5 | "setresgid(2) takes no pointers and changes only this thread's credentials" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1227:5 | "brk(2) moves this process's program break to `address`, or with 0 only reports it; the caller owns the heap past the break" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1233:5 | "signalfd4(2) reads `size` bytes of signal mask from the caller's live buffer at `mask` and returns or updates a descriptor this process owns" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1239:5 | "landlock_create_ruleset(2) reads `size` bytes of ruleset attributes from the caller's live buffer at `attr` (none when zero) and returns a descriptor this process owns" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1245:5 | "landlock_add_rule(2) reads one rule of `kind` from the caller's live buffer at `attr` into the ruleset descriptor this process owns" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1251:5 | "landlock_restrict_self(2) takes no pointers and only narrows this thread's own access" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1260:5 | "the trapped call's words come from the interrupted thread's own registers, so they name what the call itself named; the filter admits the reissue only with the cookie, and only for the file calls it allows" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1267:1 | "forwards a vetted runtime Linux x86-64 syscall number and its machine-word arguments" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1272:1 | "stores one word at an address the caller owns and has mapped writable" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1279:1 | "reads one word at an address the caller owns and has mapped readable" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1286:1 | "reads one byte at an address the caller owns and has mapped readable" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1293:1 | "stores one byte at an address the caller owns and has mapped writable" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1304:1 | "the caller owns `bytes.len()` rounded up to 8 bytes at `address`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1310:1 | "the caller owns `count` rounded up to 8 bytes at `address`" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1319:1 | "calls machine code; the caller vouches for the code and its System V signature" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1332:1 | "calls machine code; the caller vouches for the code and its two-word System V signature" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1347:1 | "calls machine code; the caller holds the mapping and its checked zero-argument Unit System V signature" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1357:1 | "calls machine code; the caller holds the mapping and its checked three-word Unit System V signature" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1373:1 | "calls machine code; the caller holds the mapping and its checked one-word Unit System V signature" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1385:1 | "calls machine code; the caller holds the mapping and its checked two-word Unit System V signature" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1406:1 | "a raw Linux x86-64 syscall; the caller supplies the syscall's valid machine-word arguments" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1423:1 | "reads one aligned machine word in live allocator-owned mapped memory" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1430:1 | "stores one aligned machine word in live allocator-owned mapped memory; x86 TSO makes this a release store" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1439:1 | "atomically compares and exchanges one aligned live machine word; every non-atomic access to protected data holds its lock" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1459:1 | "reads one aligned live 4-byte word" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1467:1 | "stores one aligned 4-byte word in storage the caller owns and has not published" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1476:1 | "atomically compares and exchanges one aligned live 4-byte word and returns its previous value" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1491:1 | "atomically adds to one aligned live 4-byte word and returns its previous value" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1504:1 | "atomically exchanges one aligned live 4-byte word; xchg has an implicit full barrier" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1517:1 | "x86 pause only hints that this thread is waiting in a spin loop" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1527:1 | "cpuid only reports processor identification; rbx is saved and restored" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1540:1 | "cpuid only reports processor identification; rbx is saved and restored" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1554:1 | "cpuid only reports processor identification; rbx is saved and restored" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1567:1 | "cpuid only reports processor identification; rbx is saved and restored" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1582:1 | "xgetbv only reads an extended control register; the caller has seen CPUID.1:ECX.OSXSAVE" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1596:1 | "rdtsc only reads the time-stamp counter; the caller has seen it enabled for this process" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1612:1 | "reads 32 state bytes at state, 64 block bytes at data and 272 table bytes at table, and writes the 32 state bytes; the caller has seen the SHA extensions" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1809:1 | "reads 176 round-key bytes at keys and 64 bytes at src and at mask, and writes 64 bytes at out; the caller has seen AES-NI" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1887:1 | "reads 208 round-key bytes at keys and 64 bytes at src and at mask, and writes 64 bytes at out; the caller has seen AES-NI" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 1975:1 | "reads 240 round-key bytes at keys and 64 bytes at src and at mask, and writes 64 bytes at out; the caller has seen AES-NI" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 2073:1 | "reads 176 round-key bytes at keys and 64 bytes at src and at mask, and writes 64 bytes at out; the caller has seen AES-NI" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 2151:1 | "reads 208 round-key bytes at keys and 64 bytes at src and at mask, and writes 64 bytes at out; the caller has seen AES-NI" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 2239:1 | "reads 240 round-key bytes at keys and 64 bytes at src and at mask, and writes 64 bytes at out; the caller has seen AES-NI" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 2341:1 | "reads 176 round-key bytes at keys and 16 bytes at src, pre and post, and writes 16 bytes at chain and at out; the caller has seen AES-NI" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 2377:1 | "reads 208 round-key bytes at keys and 16 bytes at src, pre and post, and writes 16 bytes at chain and at out; the caller has seen AES-NI" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 2417:1 | "reads 240 round-key bytes at keys and 16 bytes at src, pre and post, and writes 16 bytes at chain and at out; the caller has seen AES-NI" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 2470:1 | "reads and writes 16 bytes at y and reads 16 bytes at data and at h and the 16-byte mask at table; the caller has seen PCLMULQDQ and SSSE3" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 2545:1 | "reads and writes 16 bytes at y and reads 64 bytes at data and at powers and the 16-byte mask at table; the caller has seen PCLMULQDQ and SSSE3" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 2669:1 | "reads the stack pointer register after one balanced push; no memory is read" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 2685:1 | "the caller owns count readable bytes at source and count writable bytes at target; an overlap has target below source" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 2706:1 | "the caller owns count readable bytes at source and count writable bytes at target, and count is 1 through 3" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 2729:1 | "the caller owns count readable bytes at source and count writable bytes at target, and count is 4 through 7" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 2744:1 | "the caller owns count readable bytes at source and count writable bytes at target, and count is 8 through 16" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 2759:1 | "the caller owns count readable bytes at source and count writable bytes at target, and count is 16 through 32" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 2774:1 | "the caller owns count readable bytes at source and count writable bytes at target, and count is 32 through 64" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 2793:1 | "the caller owns count readable bytes at source and count writable bytes at target, and count is 64 through 128" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 2822:1 | "the caller owns 64 readable bytes at source and 64 writable bytes at target" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 2840:1 | "the caller holds 64 readable bytes at left and at right" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 2869:1 | "the caller holds the 32 bytes at at readable" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 2887:1 | "the caller owns count writable words starting at target" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 2907:1 | "the caller owns count writable bytes at target, and count is 1 through 3" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 2923:1 | "the caller owns count writable bytes at target, and count is 4 through 7" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 2935:1 | "the caller owns count writable bytes at target, and count is 8 through 16" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 2946:1 | "the caller owns count writable bytes at target, and count is 16 through 32" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 2959:1 | "the caller owns count writable bytes at target, and count is 32 through 64" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 2976:1 | "the caller owns count writable bytes at target, and count is 64 through 128" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 3002:1 | "the caller owns 64 writable bytes at target" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 3018:1 | "the caller owns count writable bytes at target" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 3033:1 | "reads one byte from a live readable mapped address supplied by the caller" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 3040:1 | "writes one byte to a live writable mapped address supplied by the caller" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 3051:1 | "bytes lends length readable bytes; the second iovec lends a stack-local word; writev retains neither pointer and every push is balanced" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 3088:1 | "the syscall reads the four stack words of the action and writes the old action at `old` when non-zero; it retains no pointer and all pushes are balanced before return" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 3134:1 | "the syscall reads one stack word and writes another; it retains no pointer and all pushes are balanced before return" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 3165:1 | "the calling thread is attached and GS points at its live Jet TCB" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 3176:1 | "a get writes one initialized aligned stack word only during this syscall; a set installs `value` as the segment base; no TLS or heap is read" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 3207:1 | "base is a live self-addressed Jet TCB the calling thread runs on until the next switch, and the kernel enabled FSGSBASE" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 3221:1 | "only a signal restorer's own frame calls this, on the stack its handler returned to" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 3239:1 | "save is a writable word the resumer reads; target is a stack this switch or a fresh fiber seed left, owned by no running thread" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 3264:1 | "atomically adds to one aligned live word and returns its previous value" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 3277:1 | "atomically exchanges one aligned live word; xchg has an implicit full barrier" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 3290:1 | "calls executable System V code with one raw word argument" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 3303:1 | "calls a Jet closure's code with the live closure header and one raw word argument" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 3321:1 | "calls C code; the caller vouches for the code and its word-argument System V signature" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 3348:1 | "raw clone child runs only Jet/syscall code, never Rust or musl; supplied stack contains entry and argument" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 3389:1 | "calls checked System V Unit code; the caller lends one live raw machine-word argument" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 3401:1 | "calls checked System V Unit code; the caller vouches for both raw machine-word arguments" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 3415:1 | "calls checked System V Unit code; the caller vouches for all three raw machine-word arguments" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 3431:1 | "calls a checked native runtime callback with one machine-word argument" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 3444:1 | "calls a checked native runtime callback with two machine-word arguments" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 3459:1 | "calls a checked native runtime callback with three machine-word arguments" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 3476:1 | "calls a checked native runtime callback with four machine-word arguments" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 3495:1 | "calls a checked native runtime callback with five machine-word arguments" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 3518:1 | "calls a checked System V void(void) process entry that remains executable for the entire call" |
| Compiler | Compiler/JetBackend/Source/OS/Linux.jet | 3536:1 | "calls machine code; the caller vouches for its three-word System V signature" |
| Compiler | Compiler/JetCLI/Source/CLI/Host.jet | 3113:9 | "I2: jet alone among Jet programs ends a Jet defect with status 101, which process.exit maps to 1 for every program, so its ICE exit takes the unmapped process exit" |
| Compiler | Compiler/JetCLI/Source/CLI/SessionSocket.jet | 139:1 | "caller provides a live mapped buffer with at least 4 writable bytes at addr" |
| Compiler | Compiler/JetCLI/Source/CLI/SessionSocket.jet | 148:1 | "caller provides a live mapped buffer with at least 2 writable bytes at addr" |
| Compiler | Compiler/JetCLI/Source/CLI/SessionSocket.jet | 155:1 | "caller provides a live mapped buffer with at least 4 readable bytes at addr" |
| Compiler | Compiler/JetCLI/Source/CLI/SessionSocket.jet | 165:1 | "caller provides a live mapped buffer with at least 2 readable bytes at addr" |
| Compiler | Compiler/JetCLI/Source/CLI/SessionSocket.jet | 180:1 | "caller provides a live mapped buffer of size `cap` &gt;= `path.bytes().len() + 1`" |
| Compiler | Compiler/JetCLI/Source/CLI/SessionSocket.jet | 197:5 | "buf is a freshly mapped 4096-byte writable page" |
| Compiler | Compiler/JetCLI/Source/CLI/SessionSocket.jet | 215:5 | "buf is a freshly mapped 4096-byte writable page" |
| Compiler | Compiler/JetCLI/Source/CLI/SessionSocket.jet | 233:5 | "buf is a freshly mapped 4096-byte writable page" |
| Compiler | Compiler/JetCLI/Source/CLI/SessionSocket.jet | 253:5 | "buf is a freshly mapped 4096-byte writable page" |
| Compiler | Compiler/JetCLI/Source/CLI/SessionSocket.jet | 291:9 | "reading 32 filled random bytes from mapped page" |
| Compiler | Compiler/JetCLI/Source/CLI/SessionSocket.jet | 352:1 | "caller provides a live mapped sockaddr_un page with at least 110 writable bytes" |
| Compiler | Compiler/JetCLI/Source/CLI/SessionSocket.jet | 370:5 | "buf is a freshly mapped 4096-byte writable page" |
| Compiler | Compiler/JetCLI/Source/CLI/SessionSocket.jet | 425:5 | "buf is a freshly mapped 4096-byte writable page" |
| Compiler | Compiler/JetCLI/Source/CLI/SessionSocket.jet | 486:5 | "buf is a freshly mapped 4096-byte writable page" |
| Compiler | Compiler/JetCLI/Source/CLI/SessionSocket.jet | 517:5 | "getsockopt(SO_PEERCRED) into a live mapped ucred buffer" |
| Compiler | Compiler/JetCLI/Source/CLI/SessionSocket.jet | 539:5 | "the 8-byte sigset goes at the start of the fresh page" |
| Compiler | Compiler/JetCLI/Source/CLI/SessionSocket.jet | 571:5 | "buf is a freshly mapped 4096-byte page holding up to 3 pollfd structs" |
| Compiler | Compiler/JetCLI/Source/CLI/SessionSocket.jet | 607:13 | "reading revents fields of up to 3 pollfd structs from mapped page" |
| Compiler | Compiler/JetCLI/Source/CLI/SessionWire.jet | 101:5 | "buf holds `got` readable bytes from os_read_i64 within its mapped page" |
| Compiler | Compiler/JetCLI/Source/CLI/SessionWire.jet | 174:9 | "buf holds `chunk_cap` writable bytes and `step &lt;= chunk_cap`" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 324:5 | "the root and span tables are process-lifetime mappings, zero where nothing is registered, whose aligned words are read atomically on x86" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 355:5 | "the caller holds the page lock, which serializes every table write; a fresh table is zero-filled before the aligned store that publishes it" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 380:5 | "the root and span tables of the range are mapped for the process's lifetime, and each unit's aligned word is written only by the range's owner" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 510:9 | "row is the running TCB's own run stack of this class, and the link word of a run on it is this thread's alone" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 585:5 | "row is the running TCB's own run stack of this class, and the ended run's link word is no other thread's" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 759:5 | "runtime-init runs before any other thread exists; the fresh state page is private to initialization, which precedes every allocation" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 776:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 805:5 | "initialization wrote the arena table word once, before any allocation" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 824:5 | "GS:0 is the attached thread's TCB or, unattached, the readable zero word; an unattached thread only reads its stack pointer register" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 847:9 | "the live totals are process-lifetime arena words; the quiescent caller needs no lock to read them" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 876:5 | "root is an aligned lock word in the process-lifetime state mapping; CAS/xchg acquire all metadata it protects and the futex wait only reads that word" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 897:5 | "the calling thread holds this lock; xchg publishes its completed metadata updates and reports sleepers, and the futex wake only names the word" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 946:5 | "slab and its linked neighbors are live heap-owned headers protected by the held heap lock" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 964:5 | "head and slab are live heap-owned metadata protected by the held heap lock" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1204:5 | "the slab is this arena's alone: fresh from its region or off the free-slab stack; the held arena lock excludes all list readers" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1248:5 | "the held arena lock protects the class list, the slab's free links, carve word and live count, the retained count and the arena live total; row is the caller's exclusive cache row; the blocks leave the slab before any caller sees them" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1297:5 | "the held arena lock protects the slab's free links, carve word, live count, class list, retained count and live total; the block is no longer any payload or cache entry" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1330:5 | "the held arena lock makes the arena's scratch row exclusive; it is emptied again before the lock is released" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1339:5 | "block is this caller's exclusive block; its two cached words are read before the payload header overwrites them" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1354:5 | "row is this thread's private cache row" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1372:5 | "row is this thread's private cache row; the flag is idempotent: every writer stores the same 1" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1387:5 | "row is this thread's private cache row and block its cached head; both cached words are read before the payload header overwrites them" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1402:5 | "row is this thread's private cache row; each cached block's slab is live while the block is cached, so its arena word is readable, and the block returns under that arena's lock" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1434:9 | "row is one of this thread's eight private cache rows" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1457:5 | "tcb is a live TCB whose eight cache rows start at @320" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1466:9 | "row is one of the TCB's eight cache rows, which only the thread running on it touches" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1491:13 | "row is one of the running TCB's eight private cache rows" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1534:9 | "row is one of the switched-out fiber's eight cache rows, which no thread runs on now" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1625:9 | "row is one of the running TCB's kept-mapping rows, which only the thread running on it touches" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1647:9 | "row is one of the running TCB's kept-mapping rows, which only the thread running on it touches" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1665:5 | "the shard's lock owns its class lists; the mapping's first word is no live payload once it is freed" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1736:13 | "the shard's lock owns its class lists and their link words" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1779:5 | "pointer's two header words and the aligned payload are wholly within this page-rounded class mapping" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1802:5 | "pointer is a live direct allocation of exactly `size` bytes at align 1 whose two header words name its mapping and the mapping's bytes; the mode and tracked-count words are aligned words read atomically on x86, as alloc_reserve and alloc_untrack read them; a refused mremap leaves the mapping as it was" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1840:9 | "row is this thread's private cache row" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1858:5 | "the caller holds the policy lock and cell is a counter in alloc_root" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1870:5 | "the aligned mode word is read atomically on x86; system allocation needs no policy lock" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1876:5 | "the policy lock exclusively owns the mode, cap and accounting words" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1905:5 | "the policy lock exclusively owns live bytes; restoration does not erase outstanding tracked blocks" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1919:5 | "the held policy lock serializes all native allocator configuration and reservations" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1936:5 | "the policy lock serializes restoration with native reserve and free; tracked blocks remain in the side table" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1950:5 | "the policy lock protects this bounded fact word in alloc_root" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1965:5 | "the private raw-heap node is fully initialized before linking under the policy/tracker lock" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1978:5 | "the process-lifetime tracker count is an aligned x86 word; a zero count avoids any lookup or lock" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 1985:5 | "the policy/tracker lock exclusively owns all side-table links and count" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 2290:5 | "reads the stack pointer register only; nothing is dereferenced" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 2607:13 | "GS:0 is the attached thread's TCB or, unattached, the readable zero word (thread_base); the aligned mode word is read atomically on x86, as alloc_reserve reads it; row is this thread's private cache row (TCB @320 + 16 per class, alloc_cache_row) and block its cached head, whose two cached words are read before the payload header overwrites them; an align &lt;= 8 payload at block + 16 is aligned because blocks start 32-aligned" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 2676:13 | "as in jet_rt_alloc: GS:0 is the attached thread's TCB or the readable zero word; the aligned mode word is read atomically on x86; row is this thread's private cache row and block its cached head, whose two cached words are read before the payload header overwrites them; an align &lt;= 8 payload at block + 16 is aligned because blocks start 32-aligned" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 2707:13 | "GS:0 is the attached thread's TCB or, unattached, the readable zero word (thread_base); the tracked count and the page-map root are aligned words read atomically, as alloc_untrack and alloc_page_region read them; row is this thread's private cache row; the lowering frees exactly once with the allocation's original layout, so the payload header is read before the block's cached words overwrite it" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 2761:17 | "GS:0 is the attached thread's TCB or, unattached, the readable zero word (thread_base); the aligned mode word is read atomically on x86, as alloc_reserve reads it; row is this thread's private cache row of the size's class and block its cached head, whose two cached words are read before the payload header overwrites them; the payload at block + 16 is 8-aligned because blocks start 32-aligned" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 2793:21 | "GS:0 is the attached thread's TCB or, unattached, the readable zero word (thread_base); the tracked count and the page-map root are aligned words read atomically, as alloc_untrack and alloc_page_region read them; row is this thread's private cache row of the size's class; the lowering frees exactly once with the allocation's original layout, so both payload header words are read before the block's cached words overwrite them" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 2830:13 | "GS:0 is the attached thread's TCB or, unattached, the readable zero word (thread_base); the aligned mode word is read atomically on x86, as alloc_reserve reads it; row is this thread's private cache row (TCB @320 + 16 per class, alloc_cache_row) and block its cached head, whose two cached words are read before the payload header overwrites them; an align &lt;= 8 payload at block + 16 is aligned because blocks start 32-aligned" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 2870:17 | "GS:0 is the attached thread's TCB or, unattached, the readable zero word (thread_base); the aligned mode word is read atomically on x86, as alloc_reserve reads it; row is this thread's private cache row of the size's class and block its cached head, whose two cached words are read before the payload header overwrites them; the payload at block + 16 is 8-aligned because blocks start 32-aligned" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 2913:13 | "GS:0 is the attached thread's TCB or, unattached, the readable zero word (thread_base); the aligned mode word is read atomically on x86, as alloc_reserve reads it; row is this thread's private cache row of the size's class and block its cached head, whose two cached words are read before the payload header overwrites them; an align-1 payload at block + 16 needs no alignment" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 2941:13 | "GS:0 is the attached thread's TCB or, unattached, the readable zero word (thread_base); the tracked count and the page-map root are aligned words read atomically, as alloc_untrack and alloc_page_region read them; row is this thread's private cache row of the size's class; the caller frees exactly once with the allocation's original layout, so the payload header is read before the block's cached words overwrite it" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 2979:9 | "row is this thread's private cache row; the lowering frees exactly once with the allocation's original layout, so the payload header is read before the block's cached words overwrite it" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 2995:5 | "the lowering returns this still-live direct allocation with exactly its original size and alignment" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3007:5 | "the caller's live payload header names its slab, whose arena word is fixed when the slab is created" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3012:5 | "the lowering frees exactly once with the allocation's original layout; its slab remains live until this last payload is returned under its arena's lock" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3078:5 | "the fresh state page is private to initialization, which precedes every allocation" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3083:5 | "checked-heap start runs during runtime-init, before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3098:5 | "the state page's stub word, written only here" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3105:5 | "the fresh stub page is private until its address is stored; it becomes read+execute before any call" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3124:5 | "the frame stub (alloc_frames_start) only copies rbp to rax and returns; a missing stub leaves no chain" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3132:13 | "frame is an active caller's [saved rbp][return address] pair on this thread's stack: each followed link ascends by less than 16 MiB or crosses a stack segment's bridge frame" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3137:9 | "out lends count writable words: a checked block's chain words or a trap's scratch page" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3152:5 | "the frame stub (alloc_frames_start) only copies rbp to rax and returns; a missing stub leaves no chain" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3161:9 | "frame is an active caller's [saved rbp][return address] pair on this thread's stack: each followed link ascends by less than 16 MiB or crosses a stack segment's bridge frame" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3168:13 | "into lends count writable words: a host call row's site words" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3202:5 | "block is this caller's fresh heap block of prefix + size + 8 bytes; every word written lies in block .. pointer + size + 8" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3244:5 | "a checked payload's canary word precedes it; the quarantine lock orders racing frees of one block and guards the live list" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3258:5 | "the live canary proves pointer is a checked payload whose header and tail this free now owns" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3274:5 | "the quarantine lock owns the ring and its counters; every parked block is freed and owned by the quarantine" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3309:5 | "aligned whole-word stores; each checked take or give loads its observer word once" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3322:5 | "the observation start runs before the entry; a take links a block of the runtime's own until the entry starts the list" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3340:5 | "an aligned whole-word store; a take on the observation's writer thread that loads the switch before it links no block, which its free leaves alone" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3368:5 | "an aligned whole-word store; a take that loads the word before it is a take of another thread's" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3383:5 | "GS:0 is the attached thread's TCB or, unattached, the readable zero word (thread_base); only an attached TCB's own-takes word is read" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3405:5 | "GS:0 is the attached thread's TCB, whose own-takes word only this thread writes; an unattached thread's takes link no block, so it keeps no count" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3416:5 | "pointer is this take's fresh checked payload, whose freeing-chain words are unused while it lives; the held quarantine lock guards the list and its blocks' link words" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3429:5 | "the live canary proves pointer a checked payload; the held quarantine lock guards the list and its blocks' link words" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3447:5 | "the held quarantine lock guards the count" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3465:1 | "pointer is 0 or a tracked live payload of the held live list" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3475:1 | "pointer is a tracked live payload of the held live list" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3486:1 | "the caller holds the live list (alloc_check_track_hold), or is a snapshot's forked child, whose one thread is the holder, and puts the head back before it lets the list go" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3498:5 | "the frame stub (alloc_frames_start) only copies rbp to rax and returns; a missing stub leaves no chain" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3504:5 | "frame is this call's live [saved rbp][return address] pair on this thread's stack" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3512:5 | "the freeing caller owns size payload bytes at pointer" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3527:5 | "pointer is a parked checked payload owned by the quarantine; its header, payload and tail stay mapped until retired" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3554:5 | "the freed canary proved the checked header" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3563:5 | "pointer is an inspected parked checked payload; its header still names the enclosing block and layout" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3648:5 | "the quarantine lock owns the ring and its counters" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3798:5 | "the held quarantine lock guards the live list and its blocks' link words" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3834:5 | "sorted is this walk's fresh mapping of count entries; the held lock guards the list" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3848:9 | "index is below count: its entry, its mark and the stack's next slot lie in the walk's mapping, and its block is a live payload of the held list" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3861:5 | "the held quarantine lock guards the head, which goes back below" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3867:5 | "image is a read-only private mapping of this executable's ELF64 file; its program header table lies inside it" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3877:9 | "each program header lies inside the image's table" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3889:5 | "the head this walk took from the live list goes back before the list is let go" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3899:9 | "the held registry mutex guards its live-TCB list" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3907:13 | "at + 1 is below the live-TCB list's length" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3925:9 | "the stack and index words lie in this walk's mapping" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3967:9 | "slot is a word of a loaded writable segment, of a runtime root or TCB, or of a live payload of the held list" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 3991:9 | "middle is below count, an entry of the witness's index" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 4001:5 | "found is below count; its entry, mark and the stack's next slot lie in the witness's mapping" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 4223:9 | "index is below count; its entry and mark lie in the witness's mapping" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 4244:9 | "index is below count; its entry and mark lie in the witness's mapping" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 4252:17 | "other is below count; its entry and mark lie in the witness's mapping, and its block is a live payload of the held list" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 4286:1 | "first and second are live payloads of the held list" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 4359:5 | "path is a fresh private page; the image is mapped read-only and only read" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 4386:5 | "image is a read-only private mapping of this executable's ELF64 file; its program header table lies inside it" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 4415:9 | "image is a read-only private mapping of this executable's ELF64 file; every offset read comes from its own section and symbol tables" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 4458:9 | "words lends count readable chain words" |
| Compiler | Compiler/JetRuntime/Source/Alloc.jet | 4504:9 | "the live canary proved the checked header" |
| Compiler | Compiler/JetRuntime/Source/Authority.jet | 405:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/CABISession.jet | 21:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/CABISession.jet | 27:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/Channel.jet | 76:5 | "channel_value is freshly allocated and unpublished" |
| Compiler | Compiler/JetRuntime/Source/Channel.jet | 101:5 | "last channel refcount dropped to zero; channel_value is exclusively owned" |
| Compiler | Compiler/JetRuntime/Source/Channel.jet | 146:5 | "channel_ledger_drop runs only from channel_release with exclusive ownership" |
| Compiler | Compiler/JetRuntime/Source/Channel.jet | 166:5 | "caller holds the channel mutex" |
| Compiler | Compiler/JetRuntime/Source/Channel.jet | 181:5 | "caller holds the channel mutex" |
| Compiler | Compiler/JetRuntime/Source/Channel.jet | 192:5 | "caller holds the channel mutex" |
| Compiler | Compiler/JetRuntime/Source/Channel.jet | 203:5 | "caller holds the channel mutex" |
| Compiler | Compiler/JetRuntime/Source/Channel.jet | 214:5 | "caller holds the channel mutex" |
| Compiler | Compiler/JetRuntime/Source/Channel.jet | 250:5 | "caller holds the channel mutex" |
| Compiler | Compiler/JetRuntime/Source/Channel.jet | 291:5 | "an idempotent flag: every writer stores the same 1" |
| Compiler | Compiler/JetRuntime/Source/Channel.jet | 312:5 | "channel mutex is held for channel_senders" |
| Compiler | Compiler/JetRuntime/Source/Channel.jet | 378:5 | "caller holds the channel mutex" |
| Compiler | Compiler/JetRuntime/Source/Channel.jet | 396:5 | "caller holds the channel mutex" |
| Compiler | Compiler/JetRuntime/Source/Channel.jet | 422:5 | "caller holds the channel mutex" |
| Compiler | Compiler/JetRuntime/Source/Channel.jet | 442:5 | "caller holds the channel mutex" |
| Compiler | Compiler/JetRuntime/Source/Channel.jet | 474:5 | "channel mutex is held for channel_select_remove" |
| Compiler | Compiler/JetRuntime/Source/Channel.jet | 517:5 | "node is freshly allocated and unpublished" |
| Compiler | Compiler/JetRuntime/Source/CompilerHost.jet | 12:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/CompilerMapped.jet | 92:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/CompilerMapped.jet | 730:9 | "written under the map registry mutex, before any lease can name a slot" |
| Compiler | Compiler/JetRuntime/Source/Comptime.jet | 18:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/ComptimeServe.jet | 107:5 | "the filter is installed once, on the image's only thread, before any call it traps" |
| Compiler | Compiler/JetRuntime/Source/ComptimeServe.jet | 153:13 | "the step word is set on the image's only serving thread, before the call that spends it" |
| Compiler | Compiler/JetRuntime/Source/ComptimeServe.jet | 201:13 | "the compiler admits between calls of the one thread it drives; the handler only reads the flag" |
| Compiler | Compiler/JetRuntime/Source/ComptimeServe.jet | 216:5 | "the serve entry runs once, on the image's only thread, before it serves" |
| Compiler | Compiler/JetRuntime/Source/Context.jet | 1262:5 | "an idempotent install: every writer stores the same code address" |
| Compiler | Compiler/JetRuntime/Source/Coverage.jet | 37:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/CryptoAES.jet | 26:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/CryptoAES.jet | 71:5 | "the caller holds (rounds + 1) round keys at keys and four blocks at src, mask and out" |
| Compiler | Compiler/JetRuntime/Source/CryptoAES.jet | 99:5 | "the caller holds (rounds + 1) round keys at keys and one block at src, pre, post, out and chain" |
| Compiler | Compiler/JetRuntime/Source/CryptoAES.jet | 242:5 | "y and h hold one block, the range check keeps every block inside the length borrowed bytes, and the powers table holds four" |
| Compiler | Compiler/JetRuntime/Source/CryptoEntropy.jet | 23:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/Deadline.jet | 20:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/DevState.jet | 47:5 | "the entry restores its cells before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/DevState.jet | 174:9 | "only the entry's restores, before any other thread, grow the table" |
| Compiler | Compiler/JetRuntime/Source/DevState.jet | 186:5 | "only the entry's restores, before any other thread, add cells" |
| Compiler | Compiler/JetRuntime/Source/DevState.jet | 203:9 | "only the entry's restores, before any other thread, grow the holder table" |
| Compiler | Compiler/JetRuntime/Source/DevState.jet | 211:5 | "only the entry's restores, before any other thread, add holders" |
| Compiler | Compiler/JetRuntime/Source/DevState.jet | 223:5 | "the entry restores its holders before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/DynCodec.jet | 137:9 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/DynCodec.jet | 167:9 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/FFICallback.jet | 56:9 | "published under thread_tls_registry lock and never freed" |
| Compiler | Compiler/JetRuntime/Source/Fault.jet | 67:5 | "the image's entry calls this before it starts any other thread" |
| Compiler | Compiler/JetRuntime/Source/Fault.jet | 86:9 | "jet_rt_main calls this on the main thread before the entry runs" |
| Compiler | Compiler/JetRuntime/Source/Fault.jet | 120:5 | "stack is a fresh private mapping; sigaltstack copies its first three words (ss_sp, ss_flags, ss_size)" |
| Compiler | Compiler/JetRuntime/Source/Fault.jet | 140:5 | "stack is this thread's registered alternate stack, unused outside a handler; sigaltstack copies its first three words" |
| Compiler | Compiler/JetRuntime/Source/Fault.jet | 251:5 | "stub is a fresh private page that holds `mov rax, rbp; ret` and becomes read+execute before the call" |
| Compiler | Compiler/JetRuntime/Source/Fault.jet | 263:5 | "frame is an active caller's [saved rbp][return address] pair on this thread's stack" |
| Compiler | Compiler/JetRuntime/Source/Fault.jet | 271:5 | "each followed link ascends by less than 16 MiB or crosses a stack segment's bridge frame, so frame stays on this thread's chain" |
| Compiler | Compiler/JetRuntime/Source/Fault.jet | 323:9 | "path is a fresh private page; the executable is mapped read-only and only read" |
| Compiler | Compiler/JetRuntime/Source/Fault.jet | 557:5 | "image is a read-only mapping of this executable's ELF64 file; every offset read comes from its own header and section table" |
| Compiler | Compiler/JetRuntime/Source/Fault.jet | 643:9 | "frame is an active caller's [saved rbp][return address] pair on this thread's stack" |
| Compiler | Compiler/JetRuntime/Source/Fault.jet | 656:9 | "each followed link ascends by less than 16 MiB or crosses a stack segment's bridge frame, so frame stays on this thread's chain" |
| Compiler | Compiler/JetRuntime/Source/Fault.jet | 731:9 | "block + 12 is inside this block, which lies in the read-only table" |
| Compiler | Compiler/JetRuntime/Source/Fault.jet | 838:5 | "at lies in a mapping the trace reads: the executable's read-only ELF header, program or section table, notes or location table, or the page the host's frames were written to" |
| Compiler | Compiler/JetRuntime/Source/FaultAllocation.jet | 21:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/FaultSchedule.jet | 37:9 | "an idempotent install: every writer stores the same code address" |
| Compiler | Compiler/JetRuntime/Source/Fiber.jet | 133:5 | "the carrier saved its stack at carrier+16 when it switched to this fiber and runs nothing else until this switch resumes it" |
| Compiler | Compiler/JetRuntime/Source/Fiber.jet | 232:9 | "base is a live self-addressed TCB this carrier runs on until its next switch, and the kernel reported FSGSBASE" |
| Compiler | Compiler/JetRuntime/Source/Fiber.jet | 268:9 | "the fiber's saved stack is owned by no running thread: it is fresh, pooled or committed PARKED/RUNNABLE, and this carrier alone took it" |
| Compiler | Compiler/JetRuntime/Source/Fiber.jet | 354:9 | "an idempotent install: every writer stores 1, and a carrier that read the old 0 left its slice unstamped, which the read below stamps" |
| Compiler | Compiler/JetRuntime/Source/Fiber.jet | 481:13 | "written once, under the scheduler root lock, before any fiber can wait; a reader sees 0 (no fiber waiter exists) or the lot" |
| Compiler | Compiler/JetRuntime/Source/FilesWalk.jet | 66:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/Host.jet | 58:5 | "runtime startup publishes the root before any program thread exists" |
| Compiler | Compiler/JetRuntime/Source/Host.jet | 130:5 | "cpuid only reports processor identification" |
| Compiler | Compiler/JetRuntime/Source/Host.jet | 148:5 | "jet debug patches host_stdout_direct out of band through X64_DEBUG_EVAL_STORAGE" |
| Compiler | Compiler/JetRuntime/Source/Host.jet | 459:5 | "an idempotent install: every writer stores the same code address" |
| Compiler | Compiler/JetRuntime/Source/HostDBVfs.jet | 400:5 | "serialized under Core/DB init_os_trace exclusive guard" |
| Compiler | Compiler/JetRuntime/Source/HostDescriptors.jet | 40:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/HostHeldDirectory.jet | 19:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/HostNetPoller.jet | 45:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/HostParallelism.jet | 559:9 | "the probe answer is fixed for the process; a racing probe stores the same word" |
| Compiler | Compiler/JetRuntime/Source/HostParallelism.jet | 574:9 | "xgetbv only reports the OS-enabled state, which CPUID.1:ECX has just shown the OS reports (OSXSAVE)" |
| Compiler | Compiler/JetRuntime/Source/HostStartup.jet | 43:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/HostStartup.jet | 104:5 | "host argument registration is single-threaded and precedes user code" |
| Compiler | Compiler/JetRuntime/Source/HostStartup.jet | 114:5 | "host argument registration is single-threaded and precedes user code" |
| Compiler | Compiler/JetRuntime/Source/HostStartup.jet | 146:5 | "registration is single-threaded and precedes user code" |
| Compiler | Compiler/JetRuntime/Source/HostStartup.jet | 225:5 | "the index is published once: by single-threaded registration, or inside host_environment_require's once before it completes" |
| Compiler | Compiler/JetRuntime/Source/HostStartupOutputFacts.jet | 113:5 | "Host startup already initialized its process-lifetime mapping; the held lock owns ioctl scratch32..47 and FIRST raw lookup only borrows the immutable captured index" |
| Compiler | Compiler/JetRuntime/Source/HostTime.jet | 19:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/HostTiming.jet | 28:9 | "the probe answer is fixed for the process; a racing probe stores the same word" |
| Compiler | Compiler/JetRuntime/Source/Int.jet | 481:13 | "the final owner has reached zero; the remaining shared hazard domain decides immediate free or retirement" |
| Compiler | Compiler/JetRuntime/Source/IntHazard.jet | 21:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/JourneyTLS.jet | 26:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/LeakWitness.jet | 84:5 | "one-time publication of lazily mapped witness state page" |
| Compiler | Compiler/JetRuntime/Source/LogicalEnvironment.jet | 123:5 | "host argument registration is single-threaded and precedes user code" |
| Compiler | Compiler/JetRuntime/Source/Main.jet | 27:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/Main.jet | 56:5 | "an idempotent install: every writer stores the same code address" |
| Compiler | Compiler/JetRuntime/Source/Main.jet | 72:5 | "an idempotent flag: every writer stores the same 1" |
| Compiler | Compiler/JetRuntime/Source/Main.jet | 87:5 | "a whole-word setting: each setter stores one aligned word and the last setter wins, which is what setting it means" |
| Compiler | Compiler/JetRuntime/Source/Main.jet | 133:5 | "an idempotent install: every writer stores the same code address" |
| Compiler | Compiler/JetRuntime/Source/Main.jet | 139:5 | "an idempotent install: every writer stores the same code address" |
| Compiler | Compiler/JetRuntime/Source/Main.jet | 148:5 | "an idempotent install: every writer stores the same code address" |
| Compiler | Compiler/JetRuntime/Source/Main.jet | 229:5 | "only the main thread running jet_rt_main writes its root control" |
| Compiler | Compiler/JetRuntime/Source/Main.jet | 321:5 | "only the main thread running jet_rt_main writes its root control" |
| Compiler | Compiler/JetRuntime/Source/Main.jet | 325:5 | "an idempotent install: every writer stores the same code address" |
| Compiler | Compiler/JetRuntime/Source/Main.jet | 337:5 | "only the main thread running jet_rt_main writes its root control" |
| Compiler | Compiler/JetRuntime/Source/Main.jet | 364:5 | "the entry has returned and drained its workers; only the main thread runs here" |
| Compiler | Compiler/JetRuntime/Source/MemRegistry.jet | 22:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/NativeLayoutABI.jet | 112:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/NativeLayoutText.jet | 62:5 | "runtime-init (jet_rt_layout_init) runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/Observe.jet | 29:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/Observe.jet | 35:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/Observe.jet | 235:5 | "an idempotent flag: every writer stores the same 1" |
| Compiler | Compiler/JetRuntime/Source/Observe.jet | 485:9 | "an idempotent install: every writer stores the same code address" |
| Compiler | Compiler/JetRuntime/Source/ObserveLive.jet | 83:9 | "an idempotent install: every writer stores the same code address" |
| Compiler | Compiler/JetRuntime/Source/ObserveLive.jet | 182:9 | "an idempotent install: every writer stores the same code address" |
| Compiler | Compiler/JetRuntime/Source/ObserveLive.jet | 232:9 | "an idempotent install: every writer stores the same code address" |
| Compiler | Compiler/JetRuntime/Source/ObserveLive.jet | 712:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 711:5 | "the observation start runs before the timer whose handler reads these is armed" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 729:9 | "no timer is armed yet, so no handler reads these before they are set" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 743:9 | "no timer is armed, so no handler reads the descriptor" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 757:5 | "only the exit reads it, and no exit runs before the start returns" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 819:5 | "clock_gettime writes the sampler's two words of the thread-owned TCB; no pointer escapes" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 979:5 | "only the observation writer changes it, under the flight recorder's lock; a starting thread reads it again after it arms" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 1024:5 | "set once, before the table is published; a host call or spawn that reads perf_system 0 keeps no row" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 1305:9 | "the table and the depth are set before the first sampler is armed, so no handler reads them before" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 1315:17 | "no sampler is armed yet, so no thread reads the source or its period" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 1322:21 | "no sampler is armed yet, so no thread reads the source" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 1331:13 | "no sampler is armed yet, so no thread reads the source" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 1338:13 | "no sampler is armed, so no handler reads the table" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 2577:5 | "the exit and a window's close, under the flight recorder's lock, alone clear it; a handler reads it only while it holds its buffer, which the claims below order" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 2808:9 | "registrations never overlap, since constructors run one at a time, and the fence below orders this store before a turn reads the tables" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 2852:9 | "registrations never overlap, and a turn reads the page only once it is stored" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 2867:5 | "the observation start, before the entry, and then its writer store the same roots" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 2883:9 | "turns run one at a time, the observation start's before the entry and then its writer's, and a registration reads the code only after the zones word" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 2891:9 | "turns run one at a time, the observation start's before the entry and then its writer's, and a zone route reads the rings' head and a registration the lock only after the zones word" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 2896:5 | "turns run one at a time; the lock orders their patches with a registration's" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 3046:5 | "rdtsc only reads the time-stamp counter, which the zones' calibration found invariant and enabled for this process" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 3063:5 | "the first turn of zones runs alone, before it stores the zones word that every zone route reads first" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 3097:9 | "x86 pause only hints that this thread is waiting in a spin loop" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 3618:5 | "this thread holds the live list, or is the fork's child, whose copy of it its one thread held" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 3629:9 | "block is a tracked live payload of the held live list" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 3642:9 | "block is a tracked live payload of the held live list" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 3700:5 | "this thread holds the live list, or is the fork's child, whose copy of it its one thread held" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 3713:5 | "this thread holds the live list, or is the fork's child, whose copy of it its one thread held" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 3724:5 | "this thread holds the live list, or is the fork's child, whose copy of it its one thread held" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 3729:9 | "block is a tracked live payload of the held live list" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 3755:9 | "block is a tracked live payload of the held live list" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 3786:9 | "link is a live [saved rbp][return address] pair of this thread's frame pointer chain, above the snapshot's own frames" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 3813:9 | "link is a live [saved rbp][return address] pair of this thread's frame pointer chain, above the snapshot's own frames" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 3845:5 | "this thread holds the live list, or is the fork's child, whose copy of it its one thread held; the head goes back below" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 3885:5 | "the head this scan took from the live list goes back before the list is let go" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 4065:5 | "the observation start runs before the program's entry, whose takes read it" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 4161:5 | "the held quarantine lock guards the count; every take reads it under the lock" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 4228:5 | "the observation start runs before the entry, whose span closes read it" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 5009:5 | "the observation start runs before the exit that reads these" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 5024:5 | "the exit runs on one thread, after the start set these" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 5609:5 | "the observation start runs before the timer whose handler reads these is armed" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 5794:9 | "each followed link ascends by less than 16 MiB or crosses a stack segment's bridge frame, so frame stays on the thread's chain" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 5908:9 | "only the observation writer opens a window, under the flight recorder's lock" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 5919:5 | "only the observation writer opens a window, under the flight recorder's lock; a handler reads the descriptor once, and the buffering only while it holds its buffer (perf_samples_flush)" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 5930:5 | "only the observation writer opens a window, under the flight recorder's lock" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 5962:5 | "only the observation writer and the exit close a window, under the flight recorder's lock; a handler reads the descriptor once" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 6255:5 | "the observation start runs before the writer and the stop that read it" |
| Compiler | Compiler/JetRuntime/Source/PerfSamples.jet | 6974:9 | "only the observation writer opens a window, under the flight recorder's lock, and a record reads the state only once it is stored" |
| Compiler | Compiler/JetRuntime/Source/PluginHost.jet | 1718:9 | "process-lifetime plugin runtime state block, serialized under the host lock" |
| Compiler | Compiler/JetRuntime/Source/ProcessExecutionCollect.jet | 27:9 | "written under the scheduler root mutex" |
| Compiler | Compiler/JetRuntime/Source/ProcessSignal.jet | 28:5 | "the kernel enters this restorer only from a returning handler, on its signal frame" |
| Compiler | Compiler/JetRuntime/Source/ProcessSignal.jet | 61:9 | "written under the scheduler root mutex" |
| Compiler | Compiler/JetRuntime/Source/ProcessSignal.jet | 225:5 | "an idempotent install: every writer stores the same code address" |
| Compiler | Compiler/JetRuntime/Source/ProcessSignal.jet | 292:9 | "written under the scheduler root mutex, after every word the handler and dispatcher read" |
| Compiler | Compiler/JetRuntime/Source/ProveJournal.jet | 104:5 | "the harness main arms the journal before any test, so before any other thread reads it" |
| Compiler | Compiler/JetRuntime/Source/RawWords.jet | 11:5 | "address borrows an initialized aligned word in a live native layout the caller holds" |
| Compiler | Compiler/JetRuntime/Source/RawWords.jet | 17:5 | "address is an aligned word of native storage the caller owns or holds the lock for" |
| Compiler | Compiler/JetRuntime/Source/RawWords.jet | 23:5 | "address borrows an initialized byte inside the caller's live buffer" |
| Compiler | Compiler/JetRuntime/Source/RawWords.jet | 29:5 | "address is one exclusively owned writable byte and value is a byte" |
| Compiler | Compiler/JetRuntime/Source/RawWords.jet | 34:1 | "address is a valid aligned pointer to T owned or synchronized by the caller" |
| Compiler | Compiler/JetRuntime/Source/RawWords.jet | 52:5 | "native lowering owns both live ranges of count bytes; each leaf loads all its bytes before it stores any, and the steps run in the order the overlap requires" |
| Compiler | Compiler/JetRuntime/Source/RawWords.jet | 99:5 | "native lowering owns total writable bytes at target and period readable bytes at source, outside the target bytes" |
| Compiler | Compiler/JetRuntime/Source/RawWords.jet | 149:5 | "native lowering owns count writable bytes at target; each leaf stores only inside its class's count" |
| Compiler | Compiler/JetRuntime/Source/RawWords.jet | 199:5 | "C hands a NUL-terminated string at text; each 32-aligned block up to its terminator shares a page with one of its bytes" |
| Compiler | Compiler/JetRuntime/Source/RawWords.jet | 217:5 | "each 32-aligned block read holds a byte of the len readable bytes at data_value, and an aligned block never crosses a page" |
| Compiler | Compiler/JetRuntime/Source/RawWords.jet | 269:5 | "the caller (C, or the List equality's lowering) holds count readable bytes at left and at right" |
| Compiler | Compiler/JetRuntime/Source/RawWords.jet | 293:5 | "checked native value-returning callback; its raw argument stays valid for the synchronous call" |
| Compiler | Compiler/JetRuntime/Source/RawWords.jet | 299:5 | "checked native value-returning callback; both raw arguments stay valid for the synchronous call" |
| Compiler | Compiler/JetRuntime/Source/RawWords.jet | 305:5 | "checked unary closure adapter with borrowed environment, input and output slots" |
| Compiler | Compiler/JetRuntime/Source/RawWords.jet | 311:5 | "checked binary closure adapter with live environment, inputs and output slots" |
| Compiler | Compiler/JetRuntime/Source/RawWords.jet | 317:5 | "checked native Unit callback; its raw argument stays valid for the synchronous call" |
| Compiler | Compiler/JetRuntime/Source/RawWords.jet | 323:5 | "checked Unit clone callback; source remains live and target lends writable output storage" |
| Compiler | Compiler/JetRuntime/Source/RawWords.jet | 329:5 | "checked native entry or runtime export whose System V signature takes five words, all live for the synchronous call" |
| Compiler | Compiler/JetRuntime/Source/RawWords.jet | 335:5 | "checked executable System V void(void) address" |
| Compiler | Compiler/JetRuntime/Source/RawWords.jet | 339:5 | "checked native Unit callback; its three raw arguments stay valid for the synchronous call" |
| Compiler | Compiler/JetRuntime/Source/RawWords.jet | 347:5 | "checked code(box) address; the box stays live for the synchronous call" |
| Compiler | Compiler/JetRuntime/Source/RawWords.jet | 353:5 | "checked code(box, argument) address; the box and argument stay live for the synchronous call" |
| Compiler | Compiler/JetRuntime/Source/Reactive.jet | 51:9 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/Reactive.jet | 58:9 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/Reactive.jet | 100:5 | "the observer id is a label nothing reads back; a racing creator can only repeat a label" |
| Compiler | Compiler/JetRuntime/Source/RecordReplay.jet | 192:5 | "the observation start runs on the main thread before any task" |
| Compiler | Compiler/JetRuntime/Source/RecordReplay.jet | 227:5 | "the observation start runs on the main thread before any task" |
| Compiler | Compiler/JetRuntime/Source/RecordReplay.jet | 271:5 | "the observation start runs on the main thread before any task" |
| Compiler | Compiler/JetRuntime/Source/RecordReplay.jet | 283:5 | "the test harness runs one test at a time, with no task of it left" |
| Compiler | Compiler/JetRuntime/Source/RecordReplay.jet | 290:5 | "the test harness runs one test at a time, with no task of it left" |
| Compiler | Compiler/JetRuntime/Source/RouteAEncoding.jet | 102:9 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/RouteAFiles.jet | 38:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/RouteALog.jet | 103:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/RouteALog.jet | 138:5 | "the log start runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/RouteALog.jet | 145:5 | "the entry function configures before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/RouteAMath.jet | 14:9 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/RouteTerm.jet | 397:13 | "written under the host lock" |
| Compiler | Compiler/JetRuntime/Source/RouteTerm.jet | 481:13 | "core.term's ledger guard serializes every caller" |
| Compiler | Compiler/JetRuntime/Source/RouteTerm.jet | 508:9 | "core.term's ledger guard serializes every caller" |
| Compiler | Compiler/JetRuntime/Source/RouteTesting.jet | 145:13 | "written under the host lock" |
| Compiler | Compiler/JetRuntime/Source/RouteTesting.jet | 154:9 | "written under the host lock" |
| Compiler | Compiler/JetRuntime/Source/SHA256.jet | 108:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/SHA256.jet | 132:9 | "the state holds eight U32 words and the block 64 readable bytes" |
| Compiler | Compiler/JetRuntime/Source/Scheduler.jet | 54:5 | "idempotent flags: every writer stores the same 1, the held one first" |
| Compiler | Compiler/JetRuntime/Source/Scheduler.jet | 63:5 | "an idempotent flag: every writer stores the same 1" |
| Compiler | Compiler/JetRuntime/Source/Scheduler.jet | 77:5 | "the monitor is the only thread that clears the flag; an arm it races restores it" |
| Compiler | Compiler/JetRuntime/Source/Scheduler.jet | 256:9 | "an idempotent install: every writer stores the same code address" |
| Compiler | Compiler/JetRuntime/Source/Scheduler.jet | 456:5 | "written under the scheduler root mutex" |
| Compiler | Compiler/JetRuntime/Source/Scheduler.jet | 465:9 | "written under the scheduler root mutex" |
| Compiler | Compiler/JetRuntime/Source/Scheduler.jet | 479:9 | "written under the scheduler root mutex" |
| Compiler | Compiler/JetRuntime/Source/Scheduler.jet | 899:9 | "an idempotent install: every writer stores the same code address" |
| Compiler | Compiler/JetRuntime/Source/Scheduler.jet | 1058:9 | "an idempotent install: every writer stores the same code address" |
| Compiler | Compiler/JetRuntime/Source/Scheduler.jet | 1405:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/Scheduler.jet | 1777:5 | "clock_gettime writes two words of thread-owned TCB scratch; no pointer escapes" |
| Compiler | Compiler/JetRuntime/Source/Scheduler.jet | 2321:9 | "x86 pause only hints that this thread is waiting in a spin loop" |
| Compiler | Compiler/JetRuntime/Source/Secret.jet | 13:5 | "address names bytes bytes of live storage the caller owns or is freeing; effectful asm stores wipe every byte before release or reuse" |
| Compiler | Compiler/JetRuntime/Source/Secret.jet | 40:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/Secret.jet | 157:17 | "secret is a registered live Secret header (Close unregisters before it clears); its buffer holds capacity bytes" |
| Compiler | Compiler/JetRuntime/Source/Secret.jet | 198:17 | "secret is a registered Secret header that stays live: only perf_flight_dump redacts, while every other thread waits in its capture, so no Close frees it; its length and data words are read" |
| Compiler | Compiler/JetRuntime/Source/Secret.jet | 267:17 | "secret is a registered Secret header that stays live: only perf_flight_dump redacts, while every other thread waits in its capture, so no Close frees it; its capacity and data words are read" |
| Compiler | Compiler/JetRuntime/Source/Secret.jet | 318:5 | "secret is fresh aligned24B storage this call owns exclusively" |
| Compiler | Compiler/JetRuntime/Source/Secret.jet | 346:5 | "secret is a live exclusively borrowed native24B Secret header; len/cap/data follow the native List layout and all byte owners remain inside its buffer" |
| Compiler | Compiler/JetRuntime/Source/Sentry.jet | 74:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/Sentry.jet | 84:5 | "the leak witness runs once every task has ended and puts sentry_root back right after the segment scan" |
| Compiler | Compiler/JetRuntime/Source/Sentry.jet | 91:5 | "restores sentry_root taken by sentry_witness_hide" |
| Compiler | Compiler/JetRuntime/Source/Sentry.jet | 102:5 | "the entry sets it before the program starts any task; every later access only reads it" |
| Compiler | Compiler/JetRuntime/Source/Shared.jet | 106:5 | "x86 pause only hints that this thread is waiting in a spin loop; no memory is touched" |
| Compiler | Compiler/JetRuntime/Source/Shared.jet | 872:9 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/SharedTransactions.jet | 20:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/SharedTransactions.jet | 24:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/StackSegment.jet | 115:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/StackSegment.jet | 324:5 | "the stack at top is the caller's own mapping and nothing runs on it: each entry seeds it afresh, and the entry switches back to save" |
| Compiler | Compiler/JetRuntime/Source/StackSegment.jet | 333:5 | "resume is the pointer stack_enter saved on the stack it suspended, which only this switch or the fault handler's landing resumes" |
| Compiler | Compiler/JetRuntime/Source/StackSegment.jet | 343:1 | "frame is a live [saved rbp][return address] pair of the calling thread's frame-pointer chain" |
| Compiler | Compiler/JetRuntime/Source/Sync.jet | 12:5 | "borrows an aligned live synchronization word" |
| Compiler | Compiler/JetRuntime/Source/Sync.jet | 16:5 | "publishes an aligned live synchronization word with x86 release ordering" |
| Compiler | Compiler/JetRuntime/Source/Sync.jet | 22:5 | "atomic exchange on an aligned live synchronization word" |
| Compiler | Compiler/JetRuntime/Source/Sync.jet | 28:5 | "atomic fetch-add on an aligned live synchronization word" |
| Compiler | Compiler/JetRuntime/Source/Sync.jet | 34:5 | "atomic compare-exchange on an aligned live synchronization word" |
| Compiler | Compiler/JetRuntime/Source/Sync.jet | 43:5 | "initializes caller-owned unpublished 4-byte word storage" |
| Compiler | Compiler/JetRuntime/Source/Sync.jet | 47:5 | "borrows an aligned live 4-byte atomic word" |
| Compiler | Compiler/JetRuntime/Source/Sync.jet | 51:5 | "atomic exchange on an aligned live 4-byte atomic word" |
| Compiler | Compiler/JetRuntime/Source/Sync.jet | 55:5 | "atomic fetch-add on an aligned live 4-byte atomic word" |
| Compiler | Compiler/JetRuntime/Source/Sync.jet | 59:5 | "atomic compare-exchange on an aligned live 4-byte atomic word" |
| Compiler | Compiler/JetRuntime/Source/Sync.jet | 114:5 | "the timed wait's timespec lives in this attached thread's reserved TCB scratch until the syscall returns" |
| Compiler | Compiler/JetRuntime/Source/Sync.jet | 228:5 | "base points into the kernel's vDSO image, mapped readable for the process lifetime" |
| Compiler | Compiler/JetRuntime/Source/Sync.jet | 252:9 | "an idempotent install: every writer stores the same resolved address" |
| Compiler | Compiler/JetRuntime/Source/Sync.jet | 258:9 | "the vDSO's clock_gettime(clockid_t, struct timespec *) writes the caller's two timespec words" |
| Compiler | Compiler/JetRuntime/Source/Sync.jet | 272:5 | "clock_gettime writes two words of thread-owned TCB scratch; no pointer escapes" |
| Compiler | Compiler/JetRuntime/Source/Sync.jet | 281:5 | "clock_gettime writes two words of thread-owned TCB scratch; no pointer escapes" |
| Compiler | Compiler/JetRuntime/Source/Sync.jet | 325:9 | "x86 pause only hints that this thread is waiting in a spin loop" |
| Compiler | Compiler/JetRuntime/Source/Sync.jet | 383:5 | "sync_sole_inflight is this sole thread's own count until sync_sole is cleared; sync_sole_end reads it only after a membarrier" |
| Compiler | Compiler/JetRuntime/Source/Sync.jet | 393:5 | "an elided section: only this thread has written the count since sync_sole_try" |
| Compiler | Compiler/JetRuntime/Source/Sync.jet | 404:9 | "an elided section: no other thread runs Jet code until it closes" |
| Compiler | Compiler/JetRuntime/Source/Sync.jet | 416:5 | "an elided section: only this thread has written the lock word since sync_sole_enter" |
| Compiler | Compiler/JetRuntime/Source/Sync.jet | 455:5 | "sync_sole only ever goes from 1 to 0 and sync_sole_drained from 0 to 1, and sync_sole_clearer names the process that cleared it" |
| Compiler | Compiler/JetRuntime/Source/Task.jet | 174:5 | "last task refcount dropped to zero; child is exclusively owned" |
| Compiler | Compiler/JetRuntime/Source/Task.jet | 224:5 | "child has not been submitted yet" |
| Compiler | Compiler/JetRuntime/Source/Task.jet | 271:5 | "child is freshly allocated and unpublished during task_state_new" |
| Compiler | Compiler/JetRuntime/Source/Task.jet | 296:5 | "child is not yet submitted; initializing identity and owned_world" |
| Compiler | Compiler/JetRuntime/Source/Task.jet | 305:9 | "child is not yet submitted; initializing owned_world" |
| Compiler | Compiler/JetRuntime/Source/Task.jet | 940:9 | "written once, zeroed first, under the TLS registry mutex" |
| Compiler | Compiler/JetRuntime/Source/TerminalColor.jet | 8:9 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/TerminalInput.jet | 26:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/TestCapture.jet | 34:9 | "written under the TLS registry mutex" |
| Compiler | Compiler/JetRuntime/Source/TestContracts.jet | 31:5 | "the harness main opens contracts before any test, so before any other thread observes one" |
| Compiler | Compiler/JetRuntime/Source/TestSchedule.jet | 118:5 | "the test harness runs one test at a time, with no task of it left" |
| Compiler | Compiler/JetRuntime/Source/TestSchedule.jet | 127:5 | "the test harness runs one test at a time, with no task of it left" |
| Compiler | Compiler/JetRuntime/Source/TestSuite.jet | 27:5 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/TestSuite.jet | 89:5 | "`test: fn` calls `t.run()` on the harness's main thread, before any test task exists" |
| Compiler | Compiler/JetRuntime/Source/Thread.jet | 121:5 | "every caller has attached before running Jet TLS code; an unattached thread's GS names the readable zero word, which the allocator alone treats as no TCB" |
| Compiler | Compiler/JetRuntime/Source/Thread.jet | 264:9 | "runtime-init runs before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/Thread.jet | 379:9 | "the registry owns this live closure header whose code accepts header and one I64 value" |
| Compiler | Compiler/JetRuntime/Source/Thread.jet | 505:5 | "the caller transferred a System V I64-&gt;I64 code address and one argument to this thread" |
| Compiler | Compiler/JetRuntime/Source/Thread.jet | 773:5 | "the startup hands these over once, before the init arrays and any other thread" |
| Compiler | Compiler/JetRuntime/Source/Thread.jet | 783:5 | "the link's thread functions take words: the handle's live thread id word, jet_rt_thread_entry, its start record and a stack size, or a thread id" |
| Compiler | Compiler/JetRuntime/Source/Thread.jet | 1179:13 | "written under the registry mutex, before any handler can run" |
| Compiler | Compiler/JetRuntime/Source/UIBackends.jet | 18:5 | "a web page's module runs on one thread" |
| Compiler | Compiler/JetRuntime/Source/UIBackends.jet | 30:5 | "only an attached web build records, on its one thread" |
| Compiler | Compiler/JetRuntime/Source/UIBackends.jet | 40:5 | "a web page's module runs on one thread" |
| Compiler | Compiler/JetRuntime/Source/UIBackends.jet | 89:9 | "written under the host lock" |
| Compiler | Compiler/JetRuntime/Source/UIBackends.jet | 102:9 | "written under the host lock" |
| Compiler | Compiler/JetRuntime/Source/VaultGet.jet | 402:5 | "a once latch: every writer stores the same 1, so at worst two first failures racing on two threads each warn" |
| Compiler | Compiler/JetRuntime/Source/VaultTestHooks.jet | 29:5 | "written under the TLS registry mutex" |
| Compiler | Compiler/JetRuntime/Source/VaultTestHooks.jet | 34:5 | "written under the TLS registry mutex" |
| Compiler | Compiler/JetRuntime/Source/VaultTestHooks.jet | 229:5 | "written under the vault test backup mutex" |
| Compiler | Compiler/JetRuntime/Source/World.jet | 665:5 | "the entry function sets the device store before any other thread exists" |
| Compiler | Compiler/JetRuntime/Source/World.jet | 738:5 | "device_mutex is held" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 17:5 | "the witnesses run one at a time on the main thread" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 24:5 | "a failed allocator witness writes three process-static texts to stderr with raw writes, which take no heap, and terminates this isolated test process" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 45:5 | "both allocations own count bytes; touching their endpoints must not alias each other or their metadata" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 104:5 | "first's private header names its live slab, whose arena word is fixed" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 122:5 | "the flushed cache left the slab linked at its class head; its live count and the class cell are stable while this thread is the heap's only user" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 129:9 | "pointer's private header identifies its still-live slab, which must be the same mapping" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 134:9 | "no other thread touches the slab or its class list" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 147:5 | "first's private header holds its mapping base and length" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 229:9 | "the test owns the full payload and can read its allocator header; the slab's live count and this thread's cache row hold still while it is the heap's only user" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 250:9 | "the chain word remains readable until its payload is freed" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 257:5 | "after all payloads are freed, the arena keeps emptied slabs linked up to ALLOC_RETAINED_EMPTY_SLABS across its classes and the class counts each it keeps; any further empty slab went onto the free-slab stack; a first slab the host's blocks share never empties, so it stays linked" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 289:9 | "the test owns the full payload and keeps its chain word there" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 297:9 | "the chain word remains readable until its payload is freed" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 305:5 | "this thread is the heap's only user; the stack word is read once and the stacked slab's link word stays mapped" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 318:5 | "the retired slab is the stack's top again; its pages were never unmapped" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 345:5 | "the test owns this fresh align-8 block and its 16-byte header" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 370:5 | "the test owns this fresh align-8 block of size bytes" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 378:5 | "the test still owns this block" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 418:9 | "the test owns the payload and keeps its chain word there" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 427:5 | "row is this thread's own cache row" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 431:9 | "the chain word remains readable until its payload is freed" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 437:9 | "row is this thread's own cache row" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 444:5 | "after the flush the row is empty" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 454:5 | "row is this thread's own cache row" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 463:5 | "the test owns this fresh align-8 block and its 16-byte header words" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 526:9 | "the region owns its 64 KiB until its release below" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 540:5 | "the region owns its 64 KiB until its release below" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 547:5 | "the region owns its two units until its release below" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 554:5 | "the run's pages were dropped at its release, and it stays writable for this region" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 568:5 | "the region owns its two units until its release below" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/AllocTests.jet | 603:5 | "runs holds count words this test owns, and the window's link words stay mapped" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/CollectionsStopTests.jet | 22:5 | "the single-threaded fixture host owns the snapshot from a case to its check" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/CollectionsStopTests.jet | 37:5 | "the single-threaded fixture host owns the snapshot from a case to its check" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/PerfRingTests.jet | 108:5 | "the test runs on one thread and arms no sampler, so no handler reads these" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/PerfRingTests.jet | 197:5 | "the test runs on one thread and arms no sampler, so no handler reads these" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet | 19:5 | "header is fresh aligned24B storage owned by the test; data owns cap times the host U8 stride bytes or is zero for an empty List" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet | 31:5 | "the pointer is a live small allocation; this isolated test is the sole allocator user and can inspect its slab's class metadata" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet | 47:5 | "input and secret are distinct live headers; adoption leaves one live buffer owner and borrowed bytes alias only that parent's header" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet | 68:5 | "the test owns data and checks the initialized U8 slots, including epoch padding, before any release" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet | 79:5 | "secret still owns its live24B header after Close; the buffer was released, and no pointer into it is used" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet | 91:5 | "each block is a fresh live allocation this witness owns exclusively and chains through its first word; reused is the newly allocated buffer, not a read of freed storage" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet | 140:5 | "data is this test's live List allocation; every capacity byte is dirtied before the wipe" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet | 148:5 | "the same live allocation remains exclusively owned while this test checks all wiped bytes" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet | 168:5 | "data is this test's fresh live allocation of bytes bytes" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet | 179:5 | "frozen is a live Secret header over its own buffer" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet | 193:5 | "data is still untouched after closing the Secret copied from a frozen header" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet | 242:5 | "both buffers are this test's fresh live allocations of bytes bytes" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet | 259:5 | "the single-threaded fixture host owns the kept Secret from the entry to its ended check" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet | 282:5 | "kept is the live Secret header the entry registered and kept_data its live buffer; the process end only zeroed the buffer" |
| Compiler | Compiler/JetRuntime/Tests/Fragments.fixture/SecretTests.jet | 295:5 | "this isolated native witness writes its17B success literal without introducing any text or collection runtime dependency" |
| Compiler | Compiler/JetSema/Tests/Fixtures/GlobalStateExportSafety.fixture/ExportSafety.jet | 10:5 | "raw word" |
| Compiler | Compiler/JetSema/Tests/ScalarGlobalFixtures.jet | 33:5 | "single-threaded test: plain module writes of each scalar type" |
| Compiler | Compiler/JetSema/Tests/XMLCheckerRootsFixtures.jet | 14:5 | "no raw operations in this regression" |
| Compiler | Compiler/JetSema/Tests/XMLCheckerRootsFixtures.jet | 15:9 | "nested tail retains its value grammar" |
| Compiler | Compiler/JetTestKit/Assets/no_nix.jet | 49:9 | "the no-nix launcher passes its subject's status 101 through unchanged; process.exit would report it as 1" |
| Compiler | Compiler/JetTestKit/Source/Exec.jet | 653:13 | "the testkit signals the child of its own step child, as the row's `@signal_child` asks" |
| Compiler | Compiler/JetTestKit/Source/Exec.jet | 746:5 | "the testkit stops its own step child at a resource guard" |
| Compiler | Compiler/JetTestKit/Source/Exec.jet | 1035:9 | "the testkit stops a process its own case left running in the case scratch" |
| Compiler | Compiler/JetTestKit/Source/StepsControl.jet | 193:5 | "kill(pid, 0) observes the case-owned child without sending a signal" |
| Compiler | Compiler/JetTestKit/Source/StepsSessions.jet | 513:5 | "the case explicitly authorizes signaling its own spawned child" |
| Compiler | Compiler/JetTestKit/Tests/Fixtures/Golden/compiler.jet | 32:9 | "the CLI double stands in for jet, whose internal compiler error alone ends with status 101 (I2); process.exit would report it as 1" |
| Core | Core/Auth/Auth.jet | 307:5 | "auth PASETO v4.public verification uses the fixed Ed25519 primitive" |
| Core | Core/Crypto/Assurance.jet | 910:1 | "`key` and `iv` are a vector record's, used for that record only" |
| Core | Core/Crypto/Assurance.jet | 913:5 | "a vector record's key and nonce, used for that record only" |
| Core | Core/Crypto/Assurance.jet | 919:1 | "`key` and `iv` are a vector record's, used for that record only" |
| Core | Core/Crypto/Assurance.jet | 922:5 | "a vector record's key and nonce, used for that record only" |
| Core | Core/Crypto/Assurance.jet | 928:1 | "`key` and `iv` are a vector record's, used for that record only" |
| Core | Core/Crypto/Assurance.jet | 931:5 | "a vector record's key and nonce, used for that record only" |
| Core | Core/Crypto/Assurance.jet | 937:1 | "`key` and `iv` are a vector record's, used for that record only" |
| Core | Core/Crypto/Assurance.jet | 940:5 | "a vector record's key and nonce, used for that record only" |
| Core | Core/Crypto/Assurance.jet | 947:5 | "each record's key and IV are used for that record only" |
| Core | Core/Crypto/Assurance.jet | 988:13 | "the record's key and IV are used for that record only" |
| Core | Core/Crypto/Assurance.jet | 1012:13 | "the record's key and nonce are used for that record only" |
| Core | Core/Crypto/Assurance.jet | 1024:1 | "`private` is a vector record's key, used for that record only" |
| Core | Core/Crypto/Assurance.jet | 1027:5 | "a vector record's private key, used for that record only" |
| Core | Core/Crypto/Assurance.jet | 1034:1 | "the arguments are a vector record's public key, message and signature" |
| Core | Core/Crypto/Assurance.jet | 1037:5 | "verification of a vector record's public signature" |
| Core | Core/Crypto/Assurance.jet | 1050:13 | "the record's private key is used for that record only" |
| Core | Core/Crypto/Assurance.jet | 1066:13 | "the record's public key, message and signature" |
| Core | Core/Crypto/Assurance.jet | 1381:1 | "`seed` is a timing run's test key, used for that run only" |
| Core | Core/Crypto/Assurance.jet | 1384:5 | "a timing run's test key, used for that run only" |
| Core | Core/Crypto/Assurance.jet | 1400:5 | "timing runs on test keys and nonces, each used for its run only" |
| Core | Core/Crypto/Assurance.jet | 1423:1 | "a timing run's test key, used for that run only" |
| Core | Core/Crypto/Assurance.jet | 1431:1 | "a timing run's test key, used for that run only" |
| Core | Core/Crypto/Assurance.jet | 1471:5 | "timing runs on test keys, each used for its run only" |
| Core | Core/Crypto/Assurance.jet | 1719:5 | "test keys and nonces, each used for this run only" |
| Core | Core/Crypto/Assurance.jet | 1722:1 | "`r` draws test keys and nonces, each used for this run only" |
| Core | Core/Crypto/Assurance.jet | 1752:5 | "test keys and nonces, each used for this run only" |
| Core | Core/Crypto/Assurance.jet | 1839:5 | "constant-time audit: Argon2id with deterministic salt and derived key length checks" |
| Core | Core/Crypto/Crypto.jet | 627:5 | "vault key import: construct the typed recipient unlock request" |
| Core | Core/Crypto/Crypto.jet | 633:5 | "vault key import: construct the typed passphrase unlock request" |
| Core | Core/Crypto/Crypto.jet | 1396:5 | "crypto expert: Argon2id password hashing" |
| Core | Core/Crypto/Crypto.jet | 1436:5 | "crypto expert: Argon2id password verification" |
| Core | Core/Crypto/Crypto.jet | 1732:5 | "crypto expert: the authenticated envelope owns the one-time Poly1305 key and MAC framing" |
| Core | Core/Crypto/Crypto.jet | 1830:5 | "crypto expert: typed key agreement validates key widths and rejects all-zero shared secrets" |
| Core | Core/Crypto/Crypto.jet | 1839:5 | "crypto expert: typed signing keys validate the Ed25519 seed width" |
| Core | Core/Crypto/Crypto.jet | 1845:5 | "crypto expert: typed verification validates public key and signature widths before strict verification" |
| Core | Core/Crypto/Expert.jet | 339:1 | "crypto expert: the caller vouches for the password it hands the hash; its bytes stay in this call" |
| Core | Core/Crypto/Expert.jet | 423:1 | "crypto expert: the caller takes custody of the secret's raw bytes and wipes them" |
| Core | Core/Crypto/Expert.jet | 436:1 | "crypto expert: the caller takes custody of the shared secret's raw bytes and wipes them" |
| Core | Core/Crypto/Expert.jet | 448:1 | "crypto expert: the caller takes custody of the signing seed's raw bytes and wipes them" |
| Core | Core/Crypto/Expert.jet | 460:1 | "crypto expert: the caller takes custody of the X25519 private key's raw bytes and wipes them" |
| Core | Core/Crypto/Jetc.jet | 121:5 | "Core JETC2 applies the fixed XChaCha20-Poly1305 suite and protocol-owned nonce/AAD domains" |
| Core | Core/Crypto/Jetc.jet | 130:5 | "Core JETC2 authenticates a bounded record before releasing its plaintext" |
| Core | Core/Crypto/Jetc.jet | 138:5 | "Core JETC2 borrows shared material through expert, wiping its copy before propagating HKDF success or failure" |
| Core | Core/Crypto/Jetc.jet | 154:5 | "Core JETC2 exposes only an operation-scoped key copy and wipes it before either seal outcome escapes" |
| Core | Core/Crypto/Jetc.jet | 170:5 | "Core JETC2 exposes only an operation-scoped key copy and wipes it before either authentication outcome escapes" |
| Core | Core/Crypto/Jetc.jet | 186:5 | "Core JETC2 copies its derived wrap nonce and file key only for sealing, wiping both copies on either outcome" |
| Core | Core/Crypto/Jetc.jet | 205:5 | "Core JETC2 copies its derived wrap nonce only for authentication, wiping the copy on either outcome" |
| Core | Core/Crypto/Jetc.jet | 268:5 | "Core JETC2 checks secret draw widths through the audited exposure and wipes the temporary copy" |
| Core | Core/Crypto/Jetc.jet | 313:5 | "Core JETC2 copies a validated ephemeral Secret into a zeroizing X25519SecretKey; both owners retain their Close duty" |
| Core | Core/Crypto/Tests/FileSeal.jet | 64:5 | "crypto expert: construct a legacy JETC v1 envelope for migration test" |
| Core | Core/Crypto/Tests/FileSeal.jet | 72:5 | "crypto expert: exercise audited migrate_v1 no-overwrite and v1-&gt;v2 migration" |
| Core | Core/Crypto/Vault.jet | 363:1 | "vault key import: the caller's unlock request borrows the private key's bytes for the unlock only" |
| Core | Core/Crypto/Vault.jet | 368:1 | "vault key import: the caller's unlock request borrows the passphrase's bytes for the unlock only" |
| Core | Core/Crypto/Vault.jet | 413:5 | "vault typed load provider boundary" |
| Core | Core/Crypto/Vault.jet | 430:5 | "vault typed current provider boundary" |
| Core | Core/Crypto/Vault.jet | 439:5 | "vault typed status provider boundary" |
| Core | Core/Crypto/Vault.jet | 449:5 | "vault typed versions provider boundary" |
| Core | Core/Crypto/Vault.jet | 459:5 | "vault typed generation provider boundary" |
| Core | Core/Crypto/Vault.jet | 469:5 | "vault typed store provider boundary" |
| Core | Core/Crypto/Vault.jet | 480:5 | "vault key import: signing key material" |
| Core | Core/Crypto/Vault.jet | 493:5 | "vault key import: X25519 secret material" |
| Core | Core/Crypto/Vault.jet | 508:5 | "vault wrapped import provider boundary" |
| Core | Core/Crypto/Vault.jet | 520:5 | "vault typed rotation provider boundary" |
| Core | Core/Crypto/Vault.jet | 530:5 | "vault typed retirement provider boundary" |
| Core | Core/Crypto/Vault.jet | 542:5 | "vault typed revocation provider boundary" |
| Core | Core/Crypto/Vault.jet | 554:5 | "vault write authorization provider boundary" |
| Core | Core/Crypto/Vault.jet | 566:5 | "vault wrapped authorization provider boundary" |
| Core | Core/Crypto/Vault.jet | 577:5 | "vault typed generation commit provider boundary" |
| Core | Core/Crypto/Vault.jet | 588:5 | "vault typed store commit provider boundary" |
| Core | Core/Crypto/Vault.jet | 599:5 | "vault key import commit: signing key material" |
| Core | Core/Crypto/Vault.jet | 610:5 | "vault key import commit: X25519 secret material" |
| Core | Core/Crypto/Vault.jet | 621:5 | "vault wrapped import commit provider boundary" |
| Core | Core/Crypto/Vault.jet | 632:5 | "vault typed rotation commit provider boundary" |
| Core | Core/Crypto/Vault.jet | 643:5 | "vault typed retirement commit provider boundary" |
| Core | Core/Crypto/Vault.jet | 654:5 | "vault typed revocation commit provider boundary" |
| Core | Core/Crypto/Vault.jet | 665:5 | "vault passphrase export provider boundary" |
| Core | Core/Crypto/Vault.jet | 679:5 | "vault recipient export provider boundary" |
| Core | Core/DB/Query.jet | 283:5 | "the exact owned query bytes passed the shared strict UTF-8 validator" |
| Core | Core/DB/Query.jet | 303:5 | "dsl hook unit test" |
| Core | Core/Data/Data.jet | 5684:5 | "inspect existing private Decode carriers only inside checked Core data source" |
| Core | Core/Data/Data.jet | 6091:5 | "inspect existing private Decode carriers only inside checked Core data source" |
| Core | Core/Encoding/CBOR.jet | 273:5 | "inspect private typed carriers without changing public Dyn variants" |
| Core | Core/Encoding/CBOR.jet | 348:5 | "validated private carriers retain byte strings for typed Encode" |
| Core | Core/Encoding/CBORStream.jet | 248:9 | "the retained key copies exactly the already validated text bytes" |
| Core | Core/Encoding/CBORStream.jet | 357:17 | "the exact CBOR text allocation passed strict UTF-8 validation" |
| Core | Core/Encoding/CSV.jet | 1364:9 | "each completed UTF-8 scalar was validated before its original bytes entered this field" |
| Core | Core/Encoding/CSV.jet | 1527:25 | "every byte of the field is below 128, so it is whole UTF-8" |
| Core | Core/Encoding/Eetf.jet | 660:9 | "inspect private typed carriers without changing public Dyn variants" |
| Core | Core/Encoding/JSON.jet | 701:13 | "preserve the native compiler-private Dyn carriers in Core JSON event projection" |
| Core | Core/Encoding/JSON.jet | 706:13 | "preserve the native compiler-private Dyn carriers in Core JSON event projection" |
| Core | Core/Encoding/Stream.jet | 24:5 | "the shared parser validated this exact numeric lexeme" |
| Core | Core/Encoding/Stream.jet | 463:9 | "the shared UTF-8 validator just accepted this owned byte allocation" |
| Core | Core/Encoding/Stream.jet | 582:9 | "the shared UTF-8 validator just accepted this owned ASCII token" |
| Core | Core/Encoding/Stream.jet | 586:9 | "retain a validated number lexeme in the private event carrier until typed decoding" |
| Core | Core/Encoding/Stream.jet | 804:9 | "transfer already validated UTF-8 storage to inspect its actual owned capacity" |
| Core | Core/Encoding/Stream.jet | 814:9 | "the private numeric event is projected only into the matching typed tree carrier" |
| Core | Core/Encoding/Stream.jet | 1863:5 | "the shared UTF-8 validator accepted this exact owned formatter buffer" |
| Core | Core/Encoding/Stream.jet | 1878:13 | "every byte before the closing quote is printable ASCII, so it is whole UTF-8" |
| Core | Core/Encoding/Stream.jet | 2041:13 | "retain a validated number lexeme in the private event carrier" |
| Core | Core/Encoding/Stream.jet | 2046:13 | "project the native compiler-private Bytes carrier into its event" |
| Core | Core/Encoding/Stream.jet | 2120:13 | "classify the private Bytes carrier without borrowing or exposing its payload" |
| Core | Core/Encoding/Stream.jet | 2283:5 | "owned validated UTF-8 allocation transfers in the encoding source seam" |
| Core | Core/Encoding/Stream.jet | 2319:5 | "exercise the typed Encode byte carrier at the JSON preflight boundary" |
| Core | Core/Encoding/XMLEngine.jet | 275:5 | "the caller selected a scalar-aligned window of validated UTF-8 bytes" |
| Core | Core/Encoding/XMLEngine.jet | 3431:5 | "attribute whitespace compaction preserves the already validated UTF-8 byte sequence" |
| Core | Core/Encoding/YAML.jet | 642:5 | "inspect compiler-private Bytes and typed carriers; public Dyn variants are unchanged" |
| Core | Core/Files/Data.jet | 329:9 | "native path bytes originate from the host environment and are split at ASCII boundaries" |
| Core | Core/Files/Files.jet | 2366:1 | "no external writer modifies or truncates the file while this raw shared mapping or any view into it is live" |
| Core | Core/Files/Files.jet | 2391:1 | "no other process truncates or replaces the file while this writable shared mapping is live" |
| Core | Core/Files/Sealed.jet | 228:5 | "the expert API explicitly authorizes authenticated legacy-v1 migration" |
| Core | Core/Files/Tests/PathGrammar.jet | 25:5 | "dsl hook unit test" |
| Core | Core/HTTP/Client.jet | 1123:5 | "checked resolver octets and port transferred into the socket carrier" |
| Core | Core/HTTP/Client.jet | 5377:5 | "the test owns the FIFOs under its temporary directory" |
| Core | Core/Jobs/Jobs.jet | 695:13 | "match the queue's existing raw wall-clock wait without advancing controlled scheduler time" |
| Core | Core/Jobs/Jobs.jet | 1013:5 | "publish already committed queue observations through the existing validated Devtools event/sink boundary" |
| Core | Core/Jobs/Jobs.jet | 1031:5 | "publish source-projected queue status through the existing validated Devtools event/sink boundary" |
| Core | Core/Mem/Mem.jet | 274:1 | "`addr` is the address of a live, aligned `T` that stays valid for every use of the returned pointer" |
| Core | Core/Mem/Mem.jet | 287:1 | "`pointer` names a live, aligned, readable `T` for the whole access" |
| Core | Core/Mem/Mem.jet | 300:1 | "`pointer` names a live, aligned, writable `T` for the whole access" |
| Core | Core/Mem/Mem.jet | 313:1 | "`to` and `from` each name `count` live, aligned `T`s, and a T that owns a resource has one owner after the copy" |
| Core | Core/Mem/Mem.jet | 325:1 | "`to` names `count` live, aligned, writable `T`s that hold no value to drop" |
| Core | Core/Mem/Mem.jet | 338:1 | "`from` names `count` live, aligned `T`s, and a T that owns a resource has one owner after the append" |
| Core | Core/Mem/Mem.jet | 353:1 | "`to` names `count` live, aligned, writable `T`s that hold no value to drop, and a T that owns a resource has one owner after the copy" |
| Core | Core/Mem/Mem.jet | 367:1 | "the storage is used only through pointers derived from the result, and `free_raw` releases it exactly once" |
| Core | Core/Mem/Mem.jet | 379:1 | "`pointer` came unchanged from `alloc_raw`, is not released yet, and no copy of it is used after" |
| Core | Core/Mem/Mem.jet | 390:1 | "`address` starts a mapping of `bytes` that the caller just made and alone owns" |
| Core | Core/Mem/Mem.jet | 393:1 | "`address` and `bytes` name pages of a mapping the caller owns, which it unmaps next, so nothing reads or writes them after" |
| Core | Core/Mem/Mem.jet | 406:1 | "`pointer` names `count` live, aligned Ts that `owner` keeps alive and unchanged by anything else while the View lives" |
| Core | Core/Mem/Mem.jet | 414:1 | "`pointer` names `count` live, aligned Ts that `owner` keeps alive, and `count` is not negative" |
| Core | Core/Mem/Mem.jet | 464:1 | "`pointer` and the T `count` elements past it lie in one live allocation" |
| Core | Core/Mem/Mem.jet | 467:1 | "`pointer` and the address `bytes` past it lie in one live allocation" |
| Core | Core/Mem/Mem.jet | 480:1 | "`pointer` names live, aligned, writable storage for a `T` that holds no value to drop" |
| Core | Core/Mem/Mem.jet | 483:1 | "`pointer` names a live, aligned `T` that holds a value, and nothing reads that value again until a write fills the storage" |
| Core | Core/Mem/Mem.jet | 486:1 | "`pointer` names a live, aligned `T` that holds a value, and nothing reads that value again until a write fills the storage" |
| Core | Core/Mem/Mem.jet | 494:1 | "the pages are fresh and private; the caller unmaps them once, with `__region_release` at the length it reserved" |
| Core | Core/Mem/Mem.jet | 497:1 | "`address` and `bytes` are a mapping `__region_reserve` answered, and nothing reads or writes its pages again" |
| Core | Core/Mem/Mem.jet | 522:9 | "the runtime maps fresh private pages that no other owner can see; the region unmaps them once, at close" |
| Core | Core/Mem/Mem.jet | 540:5 | "`address` names `bytes` of live, writable memory that nothing else reads or writes while the region and its blocks live" |
| Core | Core/Mem/Mem.jet | 605:13 | "the region mapped these pages at reserve, and no block of it is used after close" |
| Core | Core/Mem/Mem.jet | 678:9 | "`next`'s bytes now belong to this block, so its release duty is this block's" |
| Core | Core/Mem/Mem.jet | 714:9 | "the block is fresh and this buffer alone holds it, so its header slot holds no value to drop; the close releases it once" |
| Core | Core/Mem/Mem.jet | 730:5 | "the pointer is used only while the buffer lives, and a write through it ends the header's old value first" |
| Core | Core/Mem/Mem.jet | 734:5 | "the pointer is used only while the buffer lives, and is read only while the slot holds a value" |
| Core | Core/Mem/Mem.jet | 743:5 | "the pointer and the bytes past it are used only while the buffer lives, and only below `trailer_bytes`" |
| Core | Core/Mem/Mem.jet | 747:5 | "slot `index` holds no value" |
| Core | Core/Mem/Mem.jet | 751:5 | "slot `index` holds a value" |
| Core | Core/Mem/Mem.jet | 755:5 | "slot `index` holds a value" |
| Core | Core/Mem/Mem.jet | 759:5 | "the header holds a live value" |
| Core | Core/Mem/Mem.jet | 766:5 | "`at` lies in `0..&lt;trailer_bytes / 8`" |
| Core | Core/Mem/Mem.jet | 778:13 | "the table ended every filled slot, the header holds its value until here, and the block came from `alloc_raw` and is released once" |
| Core | Core/Mem/Mem.jet | 808:5 | "the allocator is a place the `#Context(allocator:)` block keeps in place until it ends" |
| Core | Core/Mem/Mem.jet | 813:9 | "the runtime calls this only inside the block, while the allocator at `address` is live, in place and borrowed by nothing else" |
| Core | Core/Mem/Mem.jet | 859:13 | "the block's bytes went back to the allocator that served them" |
| Core | Core/Mem/Mem.jet | 929:13 | "the test counter local outlives every MemTestCloser pointing to it" |
| Core | Core/Mem/Mem.jet | 943:13 | "the test counter local outlives every MemTestOwnedCloser pointing to it" |
| Core | Core/Mem/Mem.jet | 994:5 | "each raw slot is freshly allocated at the type's size and alignment, initialized once before read or drop, and freed once" |
| Core | Core/Mem/Mem.jet | 1078:5 | "each slot is written once before reading or taking, and trailer words lie within 16 bytes" |
| Core | Core/Mem/Mem.jet | 1098:5 | "slots 0 and 1 are filled once and drained before close" |
| Core | Core/Mem/Mem.jet | 1123:5 | "the local counters outlive the test buffer, and each slot is filled once and drained before close" |
| Core | Core/Mem/Native.jet | 168:5 | "`pointer` names `length` live bytes that `owner` keeps alive and unchanged by anything else while the extent lives" |
| Core | Core/Mem/Native.jet | 408:5 | "`word` holds the published word of an exact Int, which the word owns" |
| Core | Core/Mem/Native.jet | 479:5 | "the cell holds the inline exact word of 42" |
| Core | Core/Mem/Native.jet | 497:5 | "`backing` holds 9 live bytes and outlives the extent" |
| Core | Core/Mem/Native.jet | 520:5 | "the null pointer is never read: it is refused or names zero bytes" |
| Core | Core/Net/Net.jet | 1315:5 | "checked IPv4/IPv6 octets transferred into the native address carrier" |
| Core | Core/Net/Net.jet | 1421:5 | "validated IP octets, port and IPv6 numeric scope transferred into the socket carrier" |
| Core | Core/Net/Tests/URLGrammar.jet | 28:5 | "dsl hook unit test" |
| Core | Core/Process/Process.jet | 625:5 | "transfer a fully initialized Jet process plan into the temporary native ProcessSpec carrier; paired environment columns have equal length" |
| Core | Core/Process/Process.jet | 795:1 | "process exit_unmapped: the caller reports a Jet defect and owns the 101 defect status" |
| Core | Core/Process/Process.jet | 2274:5 | "test raw command" |
| Core | Core/Sys/Sys.jet | 1296:1 | "posix umask: the caller owns the process file-creation mask and restores it when other code relies on it" |
| Core | Core/Sys/Sys.jet | 1602:1 | "posix set_scheduling: the caller owns the CPU share of the process it changes" |
| Core | Core/Sys/Sys.jet | 1755:1 | "posix set_wall_clock: the caller owns the machine's wall clock, which every process reads" |
| Core | Core/Sys/Sys.jet | 1866:5 | "posix getpgid: inspect a process group" |
| Core | Core/Sys/Sys.jet | 1878:5 | "posix getsid: inspect a process session" |
| Core | Core/Sys/Sys.jet | 1889:1 | "posix getpriority: the caller vouches that `which` names this process or one it controls" |
| Core | Core/Sys/Sys.jet | 1905:1 | "posix setpriority: the caller owns the scheduling priority of the process it changes" |
| Core | Core/Sys/Sys.jet | 1929:1 | "posix stop: the caller accepts that the process ends here after the shared cleanup boundary" |
| Core | Core/Sys/Sys.jet | 1957:1 | "posix pipe: the caller owns both returned descriptors and closes each exactly once" |
| Core | Core/Sys/Sys.jet | 1973:1 | "posix close_fd: the caller owns `fd` and nothing uses it after this call" |
| Core | Core/Sys/Sys.jet | 2422:1 | "posix mkfifo: the caller owns `path` and removes the named pipe it creates" |
| Core | Core/Sys/Sys.jet | 2447:1 | "posix mknod: the caller owns `path` and grants every process that may open it access to the device it names" |
| Core | Core/Sys/Sys.jet | 2481:1 | "posix fork: the caller handles both the parent and the child return and reaps the child" |
| Core | Core/Sys/Sys.jet | 2498:1 | "posix setsid: the caller owns the process session topology it changes" |
| Core | Core/Sys/Sys.jet | 2512:1 | "posix wait: the caller owns the child processes it reaps" |
| Core | Core/Sys/Sys.jet | 2526:1 | "posix waitpid: the caller owns the child process it reaps" |
| Core | Core/Sys/Sys.jet | 2539:1 | "posix setuid: the caller drops or changes process credentials deliberately" |
| Core | Core/Sys/Sys.jet | 2548:1 | "posix setgid: the caller drops or changes process credentials deliberately" |
| Core | Core/Sys/Sys.jet | 2589:1 | "posix set_user_ids: the caller drops or changes process credentials deliberately" |
| Core | Core/Sys/Sys.jet | 2604:1 | "posix set_group_ids: the caller drops or changes process credentials deliberately" |
| Core | Core/Sys/Sys.jet | 2851:1 | "posix setpgrp: the caller owns the process group topology it changes" |
| Core | Core/Sys/Sys.jet | 2861:1 | "posix setpgid: the caller owns the process group topology it changes" |
| Core | Core/Sys/Sys.jet | 2874:1 | "posix kill: the caller owns or is entitled to signal the target process" |
| Core | Core/Sys/Sys.jet | 2887:1 | "posix signal reset: the caller owns the process signal disposition it resets" |
| Core | Core/Sys/Sys.jet | 2899:1 | "posix initgroups: the caller changes supplementary groups deliberately" |
| Core | Core/Sys/Sys.jet | 3265:5 | "the test owns the files under its temporary directory and its own process's settings, which it puts back" |
| Core | Core/TUI/TUI.jet | 116:5 | "Core TUI reads owned encoded OS environment bytes from the current host; no UTF-8 assumption" |
| Core | Core/Tasks/Tasks.jet | 176:1 | "`handle` is a task the runtime submitted that no carrier has taken, and it goes back to the runtime once" |
| Core | Core/Testing/Testing.jet | 2049:5 | "all appended bytes came from complete UTF-8 strings or ASCII" |
| Core | Core/Time/Tests/DateTimeGrammar.jet | 25:5 | "dsl hook unit test" |
| Docs | Docs/Audits/PlaceDefault20261121/Probes/returns.jet | 107:5 | "a raw word stands in for the destination word of the task's context" |
| Docs | Docs/Audits/PlaceDefault20261121/Probes/returns.jet | 116:5 | "a raw word stands in for the destination word of the task's context" |
| Docs | Docs/Audits/PlaceDefault20261121/Probes/returns.jet | 206:17 | "a raw word stands in for the destination word of the task's context" |
| Docs | Docs/Audits/PlaceDefault20261121/Probes/returns.jet | 245:17 | "a raw word stands in for the destination word of the task's context" |
| Docs | Docs/Audits/PlaceDefault20261121/Probes/returns.jet | 284:17 | "a raw word stands in for the destination word of the task's context" |
| Docs | Docs/Spec/Reference/syntax-surface.jet | 649:1 | "reads through a raw pointer; addr must be live and valid" |
| Docs | Docs/Spec/Reference/syntax-surface.jet | 652:5 | "addr is the address of a live Int on this frame" |
| Examples | Examples/Collections/BorrowedIteration.jet | 135:5 | "the counter's kept blocks were claimed from its region, which unmaps them all" |
| Examples | Examples/Collections/ListRetainAllocations.jet | 83:5 | "the counter's kept blocks were claimed from its region, which unmaps them all" |
| Examples | Examples/Concurrency/GlobalStateSafety.jet | 47:5 | "single-threaded setup of a raw word" |
| Examples | Examples/Crypto/CryptoMigration.jet | 35:5 | "AES-256-GCM protocol interoperability" |
| Examples | Examples/Crypto/CryptoSuite.jet | 40:5 | "known-answer check reads the RFC 7748 shared secret" |
| Examples | Examples/Crypto/ExpertProjection.jet | 36:5 | "expert cryptography is an explicit opt-in" |
| Examples | Examples/Crypto/RandomAPISplit.jet | 36:5 | "compare the typed and raw HKDF rungs" |
| Examples | Examples/Crypto/VaultKeys.jet | 44:5 | "restore audited raw signing-key material" |
| Examples | Examples/ErrorsAndEffects/Effects/AuditedGateLadder.jet | 6:5 | "the audited block has no low-level operation" |
| Examples | Examples/ErrorsAndEffects/Effects/Linear.jet | 85:5 | "event canceled; the ticket admits to nothing, so voiding it is correct" |
| Examples | Examples/Interop/FFI/InlineC.jet | 7:1 | "the scalar ABI contract matches the C definition" |
| Examples | Examples/Interop/FFI/InlineC.jet | 14:1 | "the scalar ABI contract deliberately returns a mismatched result" |
| Examples | Examples/Interop/FFI/InlineC.jet | 20:5 | "call the audited inline C contract" |
| Examples | Examples/Interop/FFI/InlineC.jet | 25:9 | "call the audited inline C contract with bounded Int values" |
| Examples | Examples/Interop/FFI/InlineC.jet | 31:9 | "call the audited inline C contract with a deliberately wrong C result" |
| Examples | Examples/Interop/FFI/OpaqueHandles/run.jet | 36:5 | "fixed headers define handle close ownership, exclusive buffers, and bounded output lengths" |
| Examples | Examples/LowLevel/InlineAsm.jet | 9:1 | "the operands are scalar registers and the early-written r10 clobber does not overlap live inputs" |
| Examples | Examples/LowLevel/InlineAsm.jet | 20:5 | "call the audited register-only assembly contract" |
| Examples | Examples/LowLevel/LowLevel.jet | 8:5 | "`cell` is live on this stack frame and the pointer never escapes" |
| Examples | Examples/LowLevel/LowLevel.jet | 22:5 | "`cell` is a live Int on this stack frame; the pointer never escapes" |
| Examples | Examples/LowLevel/MMIOBoardWrite.jet | 9:5 | "stand-in MMIO cell stays on this stack frame" |
| Examples | Examples/LowLevel/PointerCastDeref.jet | 11:5 | "flag is live on this stack frame and the pointer never escapes" |
| Examples | Examples/LowLevel/RawPointerTools.jet | 7:5 | "the block is used only through pointers derived from it, every index stays inside its four Ints, and it is released once" |
| Examples | Examples/LowLevel/UnsafeObligations.jet | 9:5 | "cell stays live and the pointer remains local" |
| Examples | Examples/Memory/Allocation/ContextAllocator.jet | 57:5 | "the counter's kept blocks were claimed from its region, which unmaps them all" |
| Examples | Examples/Memory/Allocation/ContextAllocatorRead.jet | 56:5 | "the counter's kept blocks were claimed from its region, which unmaps them all" |
| Examples | Examples/Memory/Allocation/Uninit.jet | 12:5 | "uninitialized plain-data storage is filled before every read" |
| Examples | Examples/Memory/Allocation/UserAllocator.jet | 72:5 | "the pool's free blocks were claimed from its region, which unmaps them all" |
| Examples | Examples/Memory/ExpiringSecret.jet | 23:5 | "vault key import: expiring secret lifetime" |
| Examples | Examples/Memory/Pin.jet | 42:5 | "node storage is fixed for the returned pin; self_addr names this place" |
| Examples | Examples/Memory/StringStorage.jet | 18:5 | "reads a storage word of a String the caller holds" |
| Examples | Examples/Memory/UncheckedBoundsScope.jet | 11:5 | "every index is below the capacity the pop kept" |
| Examples | Examples/Memory/Unsafe/UnsafeHardened.jet | 12:5 | "the first word is written before any read; the second never is" |
| Examples | Examples/Memory/Unsafe/UnsafeSentries.jet | 7:5 | "pointer is used only after arena reset to prove quarantine" |
| Examples | Examples/Memory/Unsafe/UnsafeSentriesProvenance.jet | 8:5 | "external address must be a live allocation" |
| Examples | Examples/Systems/Files/FilesMapWrite.jet | 26:5 | "this program is the file's only process, and nothing truncates it while the map lives" |
| Examples | Examples/Systems/Files/FilesMapWrite.jet | 53:5 | "this program is the file's only process" |
| Examples | Examples/Systems/Process/OSCPUTime.jet | 40:5 | "posix set_wall_clock: a time before 1970 is refused before it reaches the kernel" |
| Examples | Examples/Systems/Process/OSIDs.jet | 17:5 | "posix set_user_ids: the effective ID is set to the one it already is, and the out-of-range ID never reaches the kernel" |
| Examples | Examples/Systems/Process/OSMknod.jet | 29:5 | "make a device file in the temporary directory and remove it" |
| Examples | Examples/Systems/Process/OSProcessControl.jet | 31:5 | "POSIX process and pipe control for the core.sys surface" |
| Examples | Examples/Systems/Process/OSScheduling.jet | 26:5 | "posix set_scheduling: the out-of-range priority never reaches the kernel" |
| Examples | Examples/Systems/Process/OSScheduling.jet | 38:5 | "posix set_scheduling: this program moves itself to batch time sharing and back" |
| Examples | Examples/Systems/Process/ProcessExitCleanup.jet | 22:5 | "the exit callback has no captured state" |
| Examples | Examples/Systems/Process/ProcessExitUnmapped.jet | 21:13 | "this child reports a Jet defect status on purpose" |
| Examples | Examples/Systems/Process/SystemPrivilegedEntry.jet | 10:5 | "run only inside a disposable user namespace with a dedicated test identity" |
| Examples | Examples/Systems/Process/SystemProjection.jet | 27:5 | "fork and reap both children before returning" |
| Examples | Examples/Text/DSL/DSLRuntimeHole.jet | 21:5 | "DSL example output" |
| Examples | Examples/Text/DSL/DSLRuntimeHoleStop.jet | 23:5 | "DSL example output" |
| Examples | Examples/Text/DSL/DSLSQL.jet | 32:5 | "audited static HTML fragment" |
| Examples | Examples/Text/DSL/DSLType.jet | 28:5 | "DSL example output" |
| Jetpack | Jetpack/Provider/Batteries/embedded/embedded.jet | 183:5 | "host replay uses a stack cell for the CMSDK UART0 control register and never dereferences the target address" |
| Jetpack | Jetpack/Publication/Source/Sign.jet | 67:5 | "export a fresh Core signing seed only to descriptor-relative owner-only key publication; the Core key owner and temporary bytes are wiped on every outcome" |
| Jetpack | Jetpack/Publication/Source/Sign.jet | 136:5 | "import the protected seed into Core signing; close the Core Secret and wipe temporary bytes on success and failure" |
| Jetpack | Jetpack/Publication/Source/Sign.jet | 165:5 | "package author signatures require Core's strict Ed25519 verification; no raw verifier or helper process" |
| Tests | Tests/Cases/AllocatorFamilies/ContextAllocatorInAFieldOrElementRunsOnEveryTier.fixture/main.jet | 56:5 | "each counter's kept blocks were claimed from its region, which unmaps them all" |
| Tests | Tests/Cases/Audit/RawTextCallsListing.fixture/main.jet | 12:5 | "sql audit" |
| Tests | Tests/Cases/Audit/RawTextCallsListing.fixture/main.jet | 16:5 | "html audit" |
| Tests | Tests/Cases/Audit/RawTextCallsListing.fixture/main.jet | 20:5 | "sh audit" |
| Tests | Tests/Cases/Audit/RawTextCallsListing.fixture/main.jet | 24:5 | "pattern audit" |
| Tests | Tests/Cases/Authority/RawPointerDependencyDenied.fixture/peek/peek.jet | 7:5 | "`cell` is live for the whole read" |
| Tests | Tests/Cases/BackendIce/Fixtures/AsmRail/rail.jet | 10:1 | "the program claims the runtime's stack switch" |
| Tests | Tests/Cases/BackendIce/Fixtures/AsmRail/rail.jet | 36:1 | "the program claims the runtime's TLS base" |
| Tests | Tests/Cases/BackendIce/Fixtures/AsmRail/rail.jet | 44:5 | "call the leaf the build refuses" |
| Tests | Tests/Cases/BackendIce/Fixtures/AsmRail/rail.jet | 48:5 | "call the leaf the build refuses" |
| Tests | Tests/Cases/BackendIce/Fixtures/AsmRdtsc/stamp/stamp.jet | 9:1 | "rdtsc writes only rax and rdx, both declared" |
| Tests | Tests/Cases/BackendIce/Fixtures/AsmRdtsc/stamp/stamp.jet | 20:1 | "lfence and rdtsc write only rax and rdx, and rdx is declared" |
| Tests | Tests/Cases/BackendIce/Fixtures/AsmRdtsc/stamp/stamp.jet | 32:5 | "call the audited rdtsc contracts" |
| Tests | Tests/Cases/BackendIce/Fixtures/AsmRdtsc/unencoded/unencoded.jet | 12:1 | "the body writes only its result register" |
| Tests | Tests/Cases/BackendIce/Fixtures/AsmRdtsc/unencoded/unencoded.jet | 20:1 | "the body writes only its result register" |
| Tests | Tests/Cases/BackendIce/Fixtures/AsmRdtsc/unencoded/unencoded.jet | 28:5 | "call the leaves sema refuses" |
| Tests | Tests/Cases/BuildEntry/MetaCodeNeverAuthorizesUnsafe.fixture/added/main.jet | 8:17 | "generated" |
| Tests | Tests/Cases/BuildEntry/MetaCodeNeverAuthorizesUnsafe.fixture/rewritten/main.jet | 20:25 | "generated" |
| Tests | Tests/Cases/CLIPartsCore/Fixtures/GatePolicy/main.jet | 2:5 | "org refusal" |
| Tests | Tests/Cases/CLIPartsInspect/Fixtures/Foreign/app/main.jet | 4:5 | "calls the audited dependency" |
| Tests | Tests/Cases/CLIPartsInspect/Fixtures/Foreign/dep/dep.jet | 3:1 | "intentionally invalid address" |
| Tests | Tests/Cases/CLIPartsInspect/Fixtures/Release/hardened/main.jet | 7:5 | "pointer is used only after arena reset to prove quarantine" |
| Tests | Tests/Cases/CLIPartsInspect/Fixtures/Release/release/main.jet | 7:5 | "pointer is used only after arena reset to prove quarantine" |
| Tests | Tests/Cases/CLIPartsInspect/Fixtures/Team/unsafe/main.jet | 2:5 | "audit" |
| Tests | Tests/Cases/CLIPartsInspect/Fixtures/TestHardened/hardened/main.jet | 5:5 | "test deliberately reads after arena reset" |
| Tests | Tests/Cases/CLIPartsInspect/Fixtures/TestHardened/release/main.jet | 5:5 | "test deliberately reads after arena reset" |
| Tests | Tests/Cases/Canvas/CanvasProjection.fixture/forms.jet | 51:5 | "the audited block has no low-level operation" |
| Tests | Tests/Cases/Cffi/CffiBorrowedByteViewCrossesForTheCall.fixture/main.jet | 13:5 | "the block holds the four bytes for the whole call, C keeps no pointer to it, and it is released once" |
| Tests | Tests/Cases/Cffi/CffiNullStringReturnReadsAsAbsent.fixture/main.jet | 14:9 | "a non-null result names a static NUL-terminated string C never frees" |
| Tests | Tests/Cases/Cffi/CffiPartialReadReturnsItsStatusAndLength.fixture/main.jet | 14:5 | "both blocks are live for the call, C writes at most `output_cap` bytes and keeps no pointer, and each is released once" |
| Tests | Tests/Cases/Cffi/CffiPointerAndCountCrossTogether.fixture/main.jet | 13:5 | "the block holds the three bytes for the whole call, C keeps no pointer to it, and it is released once" |
| Tests | Tests/Cases/Cffi/CffiRawStatusOutPointerReadsOnlyOnSuccess.fixture/main.jet | 23:5 | "store_load receives a live non-null slot; bytes are read only after status zero" |
| Tests | Tests/Cases/Cffi/CffiStatusAndWrittenCountBothReturn.fixture/main.jet | 14:5 | "both blocks are live for the calls, C writes at most `output_cap` bytes and keeps no pointer, and each is released once" |
| Tests | Tests/Cases/Cffi/FFICapabilityBoundaryIsSafeOnlyInsideUnsafe/Input/o2/run.jet | 9:5 | "the foreign call may write through the borrowed value" |
| Tests | Tests/Cases/Cffi/FFICapabilityBoundaryIsSafeOnlyInsideUnsafe/Input/o3/run.jet | 9:5 | "the foreign call may write through the borrowed value" |
| Tests | Tests/Cases/Cffi/RuntimeExitImportExitsWithItsArgument.fixture/main.jet | 1:1 | "this program owns the exit status it passes" |
| Tests | Tests/Cases/CffiNativeMatrix/Fixtures/RequiredNativeCABIMatrix/default/matrix.jet | 47:5 | "live non-null out slot; read only after status zero" |
| Tests | Tests/Cases/CffiNativeMatrix/Fixtures/RequiredNativeCABIMatrix/sysv64/matrix.jet | 47:5 | "live non-null out slot; read only after status zero" |
| Tests | Tests/Cases/CollectionsAndMethods/SentryTypedIntStoreKeepsExactCarrier.fixture/main.jet | 6:5 | "the typed pointer refers to the live local cell for these stores" |
| Tests | Tests/Cases/Comptime/NativeO0SharedTasksSelect.fixture/ffi.jet | 6:1 | "the scalar ABI contract matches the C definition" |
| Tests | Tests/Cases/Comptime/NativeO0SharedTasksSelect.fixture/ffi.jet | 12:5 | "call the audited inline C contract" |
| Tests | Tests/Cases/ComptimeCLIParity/ComptimeChildIsReapedBeforeTheProgramRuns.fixture/run.jet | 15:5 | "fork and reap the child before returning" |
| Tests | Tests/Cases/ComptimeCLIParity/Fixtures/TierParityExamplesRunThroughAOTJITAndO0/tooling_dsl_type/dsl_type.jet | 28:5 | "DSL example output" |
| Tests | Tests/Cases/ComptimeCorePureParity/CryptoExpertAeadSignArgonAOTStdoutMatchesKnownAnswers.fixture/main.jet | 9:5 | "fixed RFC interop vectors" |
| Tests | Tests/Cases/ComptimeCorePureParity/CryptoValuesMatchAOTComptimeO0AndDefaultDev/Input/o1/run.jet | 12:5 | "fixed RFC interop vectors" |
| Tests | Tests/Cases/ComptimeCorePureParity/CryptoValuesMatchAOTComptimeO0AndDefaultDev/Input/o2/run.jet | 12:5 | "fixed RFC interop vectors" |
| Tests | Tests/Cases/ConcurrencyBoundaries/AGroupTaskReadsALentParameterInPlace.fixture/lend.jet | 10:5 | "reads the address of the graph's storage, not its bytes" |
| Tests | Tests/Cases/ConcurrencyBoundaries/AGroupTaskReadsALentParameterInPlace.fixture/lend.jet | 29:5 | "reads the address of the graph's storage, not its bytes" |
| Tests | Tests/Cases/Context/ContextAllocatorMemoEntryMovesToTheHeap.fixture/memo.jet | 63:5 | "the reuser's kept blocks were claimed from its region, which unmaps them all" |
| Tests | Tests/Cases/Context/ContextAllocatorMovesTextThatLeavesTheBlock.fixture/text.jet | 108:5 | "the reuser's kept blocks were claimed from its region, which unmaps them all" |
| Tests | Tests/Cases/Context/ContextAllocatorMovesWhatLeavesTheBlock.fixture/moves.jet | 124:5 | "the reuser's kept blocks were claimed from its region, which unmaps them all" |
| Tests | Tests/Cases/Context/ContextAllocatorPanicInAllocateStopsTheTask.fixture/refuse.jet | 38:5 | "the picky allocator's kept blocks were claimed from its region, which unmaps them all" |
| Tests | Tests/Cases/Context/ContextAllocatorReadsBackTheUserAllocator.fixture/main.jet | 52:5 | "the counter's kept blocks were claimed from its region, which unmaps them all" |
| Tests | Tests/Cases/Context/ContextAllocatorServesBlockListsLentToCallees.fixture/lent.jet | 89:5 | "the counter's kept blocks were claimed from its region, which unmaps them all" |
| Tests | Tests/Cases/Context/ContextAllocatorServesTheBlockAndItsLibraryCalls.fixture/served.jet | 61:5 | "the counter's kept blocks were claimed from its region, which unmaps them all" |
| Tests | Tests/Cases/Context/ContextScratchBlockRewindsAndMovesWhatLeaves.fixture/scratch.jet | 18:5 | "only reads the address of an item the caller keeps alive" |
| Tests | Tests/Cases/ControlAndData/ExplicitExitUnmappedKeeps101OnEveryTier.fixture/main.jet | 5:5 | "this case reports a Jet defect status on purpose" |
| Tests | Tests/Cases/ControlAndData/ExplicitProcessExitCleanupGoldenMatchesAllExecutionTiers.fixture/process_exit_cleanup.jet | 21:5 | "the exit callback has no captured state" |
| Tests | Tests/Cases/ControlAndData/ProcessExitLeavesHeapToKernelAfterUserCleanup.fixture/main.jet | 39:5 | "the exit callback has no captured state" |
| Tests | Tests/Cases/CoreCryptoArgon2ID/Argon2IDParallelLanesMatchRfcVectorAcrossTiers/Input/run.jet | 8:5 | "fixed Argon2id parallel-lane known-answer vector" |
| Tests | Tests/Cases/CoreFilesOpaqueHandles/ExplicitCloseMethodEndsTheValueLikeClose.fixture/main.jet | 72:5 | "the case owns its file" |
| Tests | Tests/Cases/CoreLib/CoreMemRegionsHandOutBlocksAndAWindowChecksItsIndex.fixture/main.jet | 16:5 | "the caller's block holds the bytes and stays unused while the adopted region and its blocks live" |
| Tests | Tests/Cases/CoreLib/CoreMemRegionsHandOutBlocksAndAWindowChecksItsIndex.fixture/main.jet | 43:5 | "the shelf's blocks were claimed from regions that are closed, and nothing reads them again" |
| Tests | Tests/Cases/CoreLib/CoreMemRegionsHandOutBlocksAndAWindowChecksItsIndex.fixture/window.jet | 6:5 | "the four Ints are fresh heap storage, every access stays inside them, and they are released once" |
| Tests | Tests/Cases/CoreLibNet/SharedMemoryWordsOrderAcrossProcesses.fixture/main.jet | 25:5 | "fork a peer that shares the mapping, and reap it" |
| Tests | Tests/Cases/CoreLibPartsSystem/PosixProcessCallsReadTheirOwnSlots.fixture/main.jet | 13:5 | "fork a child that leads its own session, and reap it" |
| Tests | Tests/Cases/CoreMem/FromAddrProvenance.fixture/expired.jet | 6:5 | "the address names an Int of a block already released" |
| Tests | Tests/Cases/CoreMem/FromAddrProvenance.fixture/live.jet | 7:5 | "both Ints sit in a live 16-byte block" |
| Tests | Tests/Cases/CoreMem/FromAddrProvenance.fixture/past.jet | 6:5 | "the third Int is past the 16-byte block" |
| Tests | Tests/Cases/Cross/WebBuildRefusesInlineCBeforeCodegen.fixture/main.jet | 1:1 | "the scalar ABI contract matches the C definition" |
| Tests | Tests/Cases/Cross/WebBuildRefusesInlineCBeforeCodegen.fixture/main.jet | 7:5 | "call the audited inline C contract" |
| Tests | Tests/Cases/Crypto/CryptoEnvelopeContract.fixture/expert_gated.jet | 30:5 | "crypto expert: fixed published test vector, never reused for real data" |
| Tests | Tests/Cases/Crypto/SecretWipedOnCloseAndCrash.fixture/verify_dump.jet | 60:5 | "test verifies recomputed shared secret bytes are absent from the crash dump" |
| Tests | Tests/Cases/Custom/Fixtures/FromAddrSentryIsTierParity/fixture.jet | 5:5 | "value is live on this stack frame and the pointer never escapes" |
| Tests | Tests/Cases/Custom/Fixtures/SentryFaultsAreTierParity/unsafe_sentries_alignment/unsafe_sentries_alignment.jet | 5:5 | "the tuple storage is live but this raw Int is misaligned" |
| Tests | Tests/Cases/Custom/Fixtures/SentryFaultsAreTierParity/unsafe_sentries_expired_recursive_stack/unsafe_sentries_expired_recursive_stack.jet | 11:5 | "the recursive address outlives its owning Jet frame" |
| Tests | Tests/Cases/Custom/Fixtures/SentryFaultsAreTierParity/unsafe_sentries_expired_stack/unsafe_sentries_expired_stack.jet | 10:5 | "the returned address outlives its owning Jet frame" |
| Tests | Tests/Cases/Custom/Fixtures/SentryFaultsAreTierParity/unsafe_sentries_misaligned_list/unsafe_sentries_misaligned_list.jet | 5:5 | "the list storage is live but this raw Int is misaligned" |
| Tests | Tests/Cases/Custom/Fixtures/SentryFaultsAreTierParity/unsafe_sentries_provenance/unsafe_sentries_provenance.jet | 6:5 | "external address must be a live allocation" |
| Tests | Tests/Cases/Custom/Fixtures/SentryFaultsAreTierParity/unsafe_sentries_quarantine/unsafe_sentries_quarantine.jet | 7:5 | "pointer is used only after arena reset to prove quarantine" |
| Tests | Tests/Cases/DB/MetamorphicSQL.fixture/main.jet | 125:5 | "metamorphic SQL test harness" |
| Tests | Tests/Cases/DB/TableChecksHoldPublishedRules.fixture/main.jet | 24:5 | "a raw write past the table's typed rows" |
| Tests | Tests/Cases/DSL/DSLHooksCheckEncodeAndBuild.fixture/hooks.jet | 65:5 | "dsl hook unit test" |
| Tests | Tests/Cases/DSL/DSLHooksCheckEncodeAndBuild.fixture/hooks.jet | 78:5 | "dsl hook unit test" |
| Tests | Tests/Cases/DSL/DSLHooksCheckEncodeAndBuild.fixture/hooks.jet | 88:5 | "dsl hook unit test" |
| Tests | Tests/Cases/DSL/DSLHooksCheckEncodeAndBuild.fixture/hooks.jet | 110:5 | "dsl hook unit test" |
| Tests | Tests/Cases/DSL/DSLHooksCheckEncodeAndBuild.fixture/hooks.jet | 121:5 | "audited HTML fragment for encode_hole test" |
| Tests | Tests/Cases/DSL/DSLHooksCheckEncodeAndBuild.fixture/hooks.jet | 132:5 | "audited HTML attribute fragment for test" |
| Tests | Tests/Cases/DSL/DSLHooksCheckEncodeAndBuild.fixture/hooks.jet | 150:5 | "dsl hook unit test" |
| Tests | Tests/Cases/DSL/TypedSQLAndHTMLBlocksRunOnEveryTier.fixture/main.jet | 23:5 | "audited raw SQL literal" |
| Tests | Tests/Cases/DSL/TypedSQLAndHTMLBlocksRunOnEveryTier.fixture/main.jet | 27:5 | "audited raw HTML literal" |
| Tests | Tests/Cases/DSLBlocks/TypedTextFormsCoverSQLHTMLShAndAuditedRaw/Input/run.jet | 9:5 | "audited raw SQL literal" |
| Tests | Tests/Cases/DSLBlocks/TypedTextFormsCoverSQLHTMLShAndAuditedRaw/Input/run.jet | 12:5 | "audited raw HTML literal" |
| Tests | Tests/Cases/Debug/AFaultNamesItsRoutineAndTask.fixture/main.jet | 6:5 | "the program copies from an address it never mapped, to fault" |
| Tests | Tests/Cases/DefinedBehavior/Rows.fixture/raw_expired/raw_expired.jet | 11:5 | "the returned address outlives its owning Jet frame" |
| Tests | Tests/Cases/DefinedBehavior/Rows.fixture/raw_misaligned/raw_misaligned.jet | 6:5 | "the tuple storage is live but this raw Int is misaligned" |
| Tests | Tests/Cases/DefinedBehavior/Rows.fixture/raw_outside/raw_outside.jet | 6:5 | "the address must be a live allocation" |
| Tests | Tests/Cases/DefinedBehavior/Rows.fixture/uninit_read.jet | 6:5 | "the storage is written before it is read on one path only" |
| Tests | Tests/Cases/DevPartsRoutine/JIT1216AdversarialRegressions.fixture/raw_alias/run.jet | 5:5 | "the pointer stays inside this stack frame" |
| Tests | Tests/Cases/DevPartsRoutine/UnsafeBlocksAreEvaluatedWithLiveSentries.fixture/fault.jet | 4:5 | "mapped address is valid and aligned" |
| Tests | Tests/Cases/DiagnosticsCoverage/SentryMetadataUsesTheReturnedFaultExitCode.fixture/app/main.jet | 4:5 | "calls the audited dependency" |
| Tests | Tests/Cases/DiagnosticsCoverage/SentryMetadataUsesTheReturnedFaultExitCode.fixture/dep/dep.jet | 3:1 | "intentionally invalid address" |
| Tests | Tests/Cases/Effects/ProcessExitNeedsOnlyTheExitLeaf.fixture/exit.jet | 7:1 | "the case checks the leaf of the unmapped exit" |
| Tests | Tests/Cases/Effects/ProcessExitNeedsOnlyTheExitLeaf.fixture/exit.jet | 13:9 | "the case checks the leaf of the unmapped exit" |
| Tests | Tests/Cases/FixturesCryptoBridgeEntropy/Argon2IDRfcAndExpertKnownAnswersKillArgon2IMutation.fixture/run.jet | 44:5 | "original public expert Argon2id KAT" |
| Tests | Tests/Cases/FixturesCryptoBridgeEntropy/ExpertAES256GcmMatchesNistCavsVector.fixture/run.jet | 41:5 | "original published known-answer vector" |
| Tests | Tests/Cases/FixturesCryptoBridgeEntropy/ExpertSurfaceMatchesReferenceVectorsAndBounds.fixture/run.jet | 48:5 | "original expert interoperability vectors" |
| Tests | Tests/Cases/FixturesCryptoBridgeEntropy/ExpertXchacha20Poly1305MatchesCfrgVector.fixture/run.jet | 41:5 | "original published known-answer vector" |
| Tests | Tests/Cases/FixturesCryptoBridgeEntropy/JetcV1ExpertOpenAcceptsOnlyThePinnedGrammar.fixture/run.jet | 47:5 | "original pinned JETC v1 migration grammar" |
| Tests | Tests/Cases/FixturesCryptoBridgeEntropy/JetcV1MigrationResealsToVerifiedV2WithoutTouchingSource.fixture/run.jet | 24:5 | "crypto expert: the fixture seals a pinned JETC v1 envelope and migrates it" |
| Tests | Tests/Cases/FixturesCryptoBridgeEntropy/KeygenZeroizesProviderCopyAndStackSeed.fixture/run.jet | 46:5 | "crypto expert: the test reads the generated seed to prove it is live and 32 bytes" |
| Tests | Tests/Cases/FixturesCryptoBridgeEntropy/PriorCryptoSuiteStillUsesLiveEntropy.fixture/run.jet | 49:5 | "crypto expert: the test reads the generated seed length" |
| Tests | Tests/Cases/FixturesCryptoBridgeEntropy/TypedSecretWrapSignKDFAndPasswordPathsPreserveRoles.fixture/run.jet | 55:5 | "crypto expert: the test derives from the secret's raw bytes" |
| Tests | Tests/Cases/Fmt/FmtPreservesDSLType/Input/run.jet | 18:5 | "formatter fixture" |
| Tests | Tests/Cases/Fmt/FmtPreservesUnsafeSiteModesAndPostfixObligations/Input/run.jet | 3:1 | "caller keeps address live" |
| Tests | Tests/Cases/Fmt/FmtPreservesUnsafeSiteModesAndPostfixObligations/Input/run.jet | 13:5 | "calling audited reader" |
| Tests | Tests/Cases/Fmt/FmtUnsafeReasonsEscapeStrings/Input/run.jet | 3:1 | "caller says \"ok\"" |
| Tests | Tests/Cases/Fmt/FmtUnsafeReasonsEscapeStrings/Input/run.jet | 8:5 | "path C:\\tmp" |
| Tests | Tests/Cases/FmtProject/RawCImportsAndModuleBindingsRemainCleanThroughCLI.fixture/runtime.jet | 7:1 | "audited C boundary" |
| Tests | Tests/Cases/FmtProject/RawCImportsAndModuleBindingsRemainCleanThroughCLI.fixture/runtime.jet | 10:1 | "audited C boundary" |
| Tests | Tests/Cases/FmtRoundTripRegressions/RawCImportsAndModuleBindingMutabilityAreByteExactAndIdempotent/Input/run.jet | 7:1 | "audited C boundary" |
| Tests | Tests/Cases/FmtRoundTripRegressions/RawCImportsAndModuleBindingMutabilityAreByteExactAndIdempotent/Input/run.jet | 10:1 | "audited C boundary" |
| Tests | Tests/Cases/GateLedger/Fixtures/Gates/gates.jet | 2:5 | "test unsafe reason" |
| Tests | Tests/Cases/GateLedger/InspectGatesCountsEachKindSecurityFirst.fixture/main.jet | 4:5 | "count the unsafe region" |
| Tests | Tests/Cases/GlobalState/GlobalStateResetsPerTestAcrossTiers.fixture/main.jet | 27:5 | "test raw global write" |
| Tests | Tests/Cases/GlobalState/GlobalStateResetsPerTestAcrossTiers.fixture/main.jet | 47:5 | "test raw global write" |
| Tests | Tests/Cases/Hardened/AliasedMutableWrite.fixture/main.jet | 10:5 | "writes the counter's word through the pointer it was given" |
| Tests | Tests/Cases/Hardened/AliasedMutableWrite.fixture/main.jet | 17:5 | "lends the counter it took from the heap to one call" |
| Tests | Tests/Cases/Hardened/DataRace.fixture/main.jet | 8:1 | "`address` is the word its parent shares with it" |
| Tests | Tests/Cases/Hardened/DataRace.fixture/main.jet | 15:5 | "shares one raw word with a task" |
| Tests | Tests/Cases/Hardened/DoubleRelease.fixture/main.jet | 7:5 | "releases the block once through each of two pointers" |
| Tests | Tests/Cases/Hardened/ForeignAliasedMutableWrite.fixture/main.jet | 17:5 | "C reads the counter's bytes through the pointer it was given and keeps no pointer to it" |
| Tests | Tests/Cases/Hardened/ForeignAliasedMutableWrite.fixture/main.jet | 24:5 | "lends the counter it took from the heap to one call" |
| Tests | Tests/Cases/Hardened/ForeignOutOfBounds.fixture/main.jet | 14:5 | "C sums the block's bytes during the call, keeps no pointer to it, and it is released once" |
| Tests | Tests/Cases/Hardened/ForeignUninitializedRead.fixture/main.jet | 13:5 | "C sums the block's bytes during the call, keeps no pointer to it, and it is released once" |
| Tests | Tests/Cases/Hardened/ForeignUseAfterRelease.fixture/main.jet | 14:5 | "C sums the block's bytes during the call and keeps no pointer to it; the block is released once" |
| Tests | Tests/Cases/Hardened/OutOfBounds.fixture/main.jet | 6:5 | "reads the one Int the arena allocated" |
| Tests | Tests/Cases/Hardened/UninitializedRead.fixture/main.jet | 5:5 | "reads the word it took from the heap" |
| Tests | Tests/Cases/Hardened/UseAfterRelease.fixture/main.jet | 7:5 | "reads the arena's cell after the arena is reset" |
| Tests | Tests/Cases/Hardened/WindowSentry.fixture/oob/main.jet | 5:5 | "window covers the block while it lives" |
| Tests | Tests/Cases/Hardened/WindowSentry.fixture/uaf/main.jet | 5:5 | "window covers live storage" |
| Tests | Tests/Cases/Hardened/WindowSentry.fixture/uninit/main.jet | 5:5 | "window covers initialized storage" |
| Tests | Tests/Cases/JetTest/JetTestReportsEachFailingTestAndRunsTheRest.fixture/parked.jet | 35:5 | "the exit callback has no captured state" |
| Tests | Tests/Cases/LanguageFeatures/CoreGroupImportNamesModuleTraitsAndTypes.fixture/main.jet | 46:5 | "the stack's kept block was claimed from its region, which unmaps it" |
| Tests | Tests/Cases/LanguageFeatures/ImplMethodInheritsTraitEffectRowOnEveryTier.fixture/main.jet | 33:5 | "the case prints the DSL text" |
| Tests | Tests/Cases/Leaks/CheckedAllocWitnessReportsUnsafeLeakAndKeepsSafeZero.fixture/unsafe_leak.jet | 7:5 | "intentional unfreed raw allocation for leak witness negative control" |
| Tests | Tests/Cases/Linear/DropErasesNoUnsafeInCodegen.fixture/source-1.jet | 11:5 | "gone" |
| Tests | Tests/Cases/Linear/DropInsideUnsafeBlockSatisfiesLinear.fixture/source-1.jet | 11:5 | "the resource is already gone; nothing to release" |
| Tests | Tests/Cases/Linear/DropInsideUnsafeFnSatisfiesLinear.fixture/source-1.jet | 9:1 | "voids a freshly-acquired lock whose resource is already gone" |
| Tests | Tests/Cases/Linear/DropInsideUnsafeFnSatisfiesLinear.fixture/source-1.jet | 16:5 | "calling the audited voider" |
| Tests | Tests/Cases/Linear/HolderConsumedCompiles.fixture/main.jet | 28:5 | "the lease's job is done by hand here" |
| Tests | Tests/Cases/Linear/HolderConsumedCompiles.fixture/main.jet | 35:5 | "the slot's lease is done by hand here" |
| Tests | Tests/Cases/Linear/HolderDroppedIsE0140.fixture/main.jet | 33:5 | "the lease's job is done by hand here" |
| Tests | Tests/Cases/Linear/ReuseAfterDropIsE0121.fixture/source-1.jet | 11:5 | "done with it" |
| Tests | Tests/Cases/LivenessLints/FallbackErrIsNeverAnUnusedLocal.fixture/main.jet | 3:1 | "probe" |
| Tests | Tests/Cases/LivenessLints/FallbackErrIsNeverAnUnusedLocal.fixture/main.jet | 9:5 | "probe" |
| Tests | Tests/Cases/MarkerValueBlocks/MarkerValueBlockAndUnsafeExpr/main.jet | 17:14 | "read local cell address in value block" |
| Tests | Tests/Cases/MarkerValueBlocks/MarkerValueBlockAndUnsafeExpr/main.jet | 19:16 | "deref valid live local pointer" |
| Tests | Tests/Cases/MarkerValueBlocks/TailMarkedBlocksAndLocalDeclMarkers/main.jet | 85:1 | "writes to caller-supplied live local cell" |
| Tests | Tests/Cases/Mem/AddressOfWriteParamPreservesCallerStorage.fixture/main.jet | 12:5 | "target is a live caller place borrowed for write" |
| Tests | Tests/Cases/Mem/AddressOfWriteParamPreservesCallerStorage.fixture/main.jet | 19:5 | "c is a live local place" |
| Tests | Tests/Cases/Mem/AddressOfWriteParamPreservesCallerStorage.fixture/main.jet | 22:5 | "via_param is the live address of c" |
| Tests | Tests/Cases/Memory/CheckedAllocDirectDoubleFree.fixture/main.jet | 7:5 | "deliberate direct double free for checked-allocator negative control" |
| Tests | Tests/Cases/Memory/LeakWitnessNamesWhereALeftBlockWasMade.fixture/main.jet | 6:5 | "a raw block left on purpose, for the leak witness to find" |
| Tests | Tests/Cases/Memory/LeakWitnessStopsAtABlockFreedTwice.fixture/main.jet | 6:5 | "a raw block given back twice on purpose" |
| Tests | Tests/Cases/Memory/PerTestCheckedAllocResetSweep.fixture/main.jet | 7:5 | "a raw block left unfreed on purpose to prove per-test leak attribution" |
| Tests | Tests/Cases/Memory/PerTestCheckedAllocResetSweep.fixture/main.jet | 17:5 | "allocates and immediately frees one raw block" |
| Tests | Tests/Cases/MemoryCensus/Linear.fixture/safe.jet | 20:5 | "the spare lock guards nothing yet" |
| Tests | Tests/Cases/MemoryCensus/Raw.fixture/safe.jet | 5:5 | "the pointer reads `value` while it is in scope" |
| Tests | Tests/Cases/MemoryCensus/Raw.fixture/unsafe_temporary.jet | 6:5 | "the pointer would name the call's result" |
| Tests | Tests/Cases/MemoryKernel/AMappingIsLiveStorageUntilItIsUnmapped.fixture/after_close.jet | 19:5 | "the copy writes into pages the region unmapped, so the sentry stops it before any byte moves" |
| Tests | Tests/Cases/MemoryKernel/AMappingIsLiveStorageUntilItIsUnmapped.fixture/after_close.jet | 25:5 | "the shelf's block was claimed from the closed region, and nothing reads it again" |
| Tests | Tests/Cases/MemoryKernel/AMappingIsLiveStorageUntilItIsUnmapped.fixture/keeper.jet | 6:5 | "the program claims pages it never mapped" |
| Tests | Tests/Cases/MemoryKernel/AMappingIsLiveStorageUntilItIsUnmapped.fixture/main.jet | 15:5 | "the block holds three Ints of the open region's fresh pages" |
| Tests | Tests/Cases/MemoryKernel/AMappingIsLiveStorageUntilItIsUnmapped.fixture/main.jet | 23:5 | "the shelf's block was claimed from the closed region, and nothing reads it again" |
| Tests | Tests/Cases/MemoryKernel/ARawBlockCopyAndFillMoveWholeRanges.fixture/copy_from_past.jet | 4:5 | "the copy reads one Int past the source block" |
| Tests | Tests/Cases/MemoryKernel/ARawBlockCopyAndFillMoveWholeRanges.fixture/copy_to_past.jet | 4:5 | "the copy writes one Int past the target block" |
| Tests | Tests/Cases/MemoryKernel/ARawBlockCopyAndFillMoveWholeRanges.fixture/main.jet | 5:5 | "every range stays inside the `values` tuple, which outlives each access" |
| Tests | Tests/Cases/MemoryKernel/ARawBlockCopyAndFillMoveWholeRanges.fixture/main.jet | 16:5 | "both Strings stay inside `names`; the static texts they replace need no drop" |
| Tests | Tests/Cases/MemoryKernel/ARawBlockCopyAndFillMoveWholeRanges.fixture/past.jet | 5:5 | "the fill runs one Int past the tuple, so the sentry stops it before any write" |
| Tests | Tests/Cases/MemoryKernel/ARawByteFillWritesExactlyItsRange.fixture/main.jet | 16:5 | "every fill and read stays inside the block's `room` bytes, and the block is freed once after them" |
| Tests | Tests/Cases/MemoryKernel/ARawByteMoveMatchesABufferedMoveAtEverySizeAndOverlap.fixture/main.jet | 17:5 | "every move and every byte written or read stays inside the block, which is freed once after the moves" |
| Tests | Tests/Cases/MemoryKernel/ARawListAppendAndCopyMoveWholeRanges.fixture/main.jet | 6:5 | "every raw range stays inside the `values` tuple, which outlives each access" |
| Tests | Tests/Cases/MemoryKernel/ARawListAppendAndCopyMoveWholeRanges.fixture/main.jet | 17:5 | "each append reads the Ints `many` holds, which move before their old buffer goes" |
| Tests | Tests/Cases/MemoryKernel/ARawListAppendAndCopyMoveWholeRanges.fixture/main.jet | 27:5 | "both ranges stay inside `names`; every String is a static text, which needs no single owner" |
| Tests | Tests/Cases/MemoryKernel/ARawListAppendAndCopyMoveWholeRanges.fixture/negative.jet | 6:5 | "the two Ints of `cell` take the copy" |
| Tests | Tests/Cases/MemoryKernel/ARawListAppendAndCopyMoveWholeRanges.fixture/outside.jet | 6:5 | "the two Ints of `cell` take the copy" |
| Tests | Tests/Cases/MemoryKernel/ARawListAppendAndCopyMoveWholeRanges.fixture/past_append.jet | 6:5 | "the append reads one Int past the tuple, so the sentry stops it before the List changes" |
| Tests | Tests/Cases/MemoryKernel/ARawListAppendAndCopyMoveWholeRanges.fixture/past_copy.jet | 6:5 | "the copy writes one Int past the tuple, so the sentry stops it before any byte moves" |
| Tests | Tests/Cases/MemoryKernel/ARawPointerCastReadsTheSameAddress.fixture/main.jet | 6:5 | "each cast names the live local cell, at an alignment its type allows" |
| Tests | Tests/Cases/MemoryKernel/ARawPointerCastReadsTheSameAddress.fixture/misaligned.jet | 6:5 | "the cast Int starts one byte into the cell, so the sentry stops the read" |
| Tests | Tests/Cases/MemoryKernel/ARawPointerStepsByElementsOrBytes.fixture/main.jet | 5:5 | "every step stays inside the `values` tuple, which outlives each read" |
| Tests | Tests/Cases/MemoryKernel/ARawPointerStepsByElementsOrBytes.fixture/past.jet | 6:5 | "the step runs one Int past the local cell, so the sentry stops the read" |
| Tests | Tests/Cases/MemoryKernel/ARawReadOrWriteNeedsALiveAlignedValue.fixture/fromaddrfreed.jet | 4:5 | "the address names an Int of a block already released" |
| Tests | Tests/Cases/MemoryKernel/ARawReadOrWriteNeedsALiveAlignedValue.fixture/main.jet | 6:5 | "every address names a live, aligned value of the block, which outlives each access" |
| Tests | Tests/Cases/MemoryKernel/ARawReadOrWriteNeedsALiveAlignedValue.fixture/misaligned.jet | 4:5 | "the read starts one byte into the block, so its Int is not aligned" |
| Tests | Tests/Cases/MemoryKernel/ARawReadOrWriteNeedsALiveAlignedValue.fixture/readfreed.jet | 4:5 | "the read takes an Int of a block already released" |
| Tests | Tests/Cases/MemoryKernel/ARawReadOrWriteNeedsALiveAlignedValue.fixture/readpast.jet | 4:5 | "the read takes the Int just past the block" |
| Tests | Tests/Cases/MemoryKernel/ARawReadOrWriteNeedsALiveAlignedValue.fixture/writepast.jet | 4:5 | "the write stores the Int just past the block" |
| Tests | Tests/Cases/MemoryKernel/ARawWindowChecksEachIndex.fixture/main.jet | 5:5 | "the window covers exactly the tuple's four Ints, which outlive it" |
| Tests | Tests/Cases/MemoryKernel/ARawWindowChecksEachIndex.fixture/past.jet | 5:5 | "the window covers exactly the tuple's four Ints, which outlive it" |
| Tests | Tests/Cases/MemoryKernel/ARawWindowChecksEachIndex.fixture/released.jet | 10:9 | "`base` names `count` live I64s while the capability lives" |
| Tests | Tests/Cases/MemoryKernel/ARawWindowChecksEachIndex.fixture/released.jet | 17:5 | "the block is used only through this capability and released once by `release`" |
| Tests | Tests/Cases/MemoryKernel/ARawWindowChecksEachIndex.fixture/released.jet | 27:5 | "`base` came from `alloc_raw` in `acquire`, and the capability is spent here, once" |
| Tests | Tests/Cases/MemoryKernel/AllocResizeFreeFuzz.fixture/main.jet | 26:5 | "`address` starts a live block of `size` bytes" |
| Tests | Tests/Cases/MemoryKernel/AllocResizeFreeFuzz.fixture/main.jet | 38:5 | "the block is written only inside its `size` bytes, and released once by `release`" |
| Tests | Tests/Cases/MemoryKernel/AllocResizeFreeFuzz.fixture/main.jet | 47:5 | "`address` came unchanged from `alloc_raw` in `claim`, and its block is released here once" |
| Tests | Tests/Cases/MemoryKernel/AllocResizeFreeFuzz.fixture/main.jet | 91:13 | "both blocks are live, `old` holds at least `shared` bytes and `fresh` holds `size`" |
| Tests | Tests/Cases/MemoryKernel/RawHeapStorageIsTakenAndReleased.fixture/aliased.jet | 4:5 | "a second release through a copy of the pointer, which the ownership check cannot see, so the runtime stops it" |
| Tests | Tests/Cases/MemoryKernel/RawHeapStorageIsTakenAndReleased.fixture/kept.jet | 4:5 | "a copy of the pointer is read after its block is released, so the sentry stops the read" |
| Tests | Tests/Cases/MemoryKernel/RawHeapStorageIsTakenAndReleased.fixture/main.jet | 4:5 | "each block is used only through pointers derived from it, and released once" |
| Tests | Tests/Cases/MemoryKernel/RawHeapStorageIsTakenAndReleased.fixture/twice.jet | 4:5 | "the second release is refused before the program runs" |
| Tests | Tests/Cases/MemorySemantics/ClosureBoxesFreeAtTheirLastOwner.fixture/main.jet | 312:5 | "the exit callback only reads its captured List" |
| Tests | Tests/Cases/MemorySemantics/UnsafeAddressKeepsStringAliveToBlockEnd.fixture/main.jet | 9:5 | "label is live on this frame until this block ends" |
| Tests | Tests/Cases/ModuleStorage/ModuleGlobalsStartLaidOutUnlessTheyHoldAHandle.fixture/main.jet | 114:5 | "one task writes the globals" |
| Tests | Tests/Cases/OSNative/CredentialsChangeOnEveryThread.fixture/main.jet | 78:5 | "the process is root of a disposable user namespace; it drops to a mapped user" |
| Tests | Tests/Cases/OSNative/FilesMapRawLiveWritesAndMapKinds.fixture/main.jet | 43:5 | "test controls the sole external writer process, overwrites in place without truncating while raw is live, and drops raw before truncation" |
| Tests | Tests/Cases/OSNative/ForkUnderLoadChildCompletes.fixture/main.jet | 47:9 | "the child only allocates, resolves and exits; the parent reaps it" |
| Tests | Tests/Cases/OSNative/MapWriteIndexStop.fixture/main.jet | 7:5 | "this test is the file's only process" |
| Tests | Tests/Cases/OSNative/MapWriteRefusals.fixture/main.jet | 25:5 | "this test is the only process that resizes data.bin, and it never does" |
| Tests | Tests/Cases/OSNative/MapWriteWeb.fixture/main.jet | 12:5 | "this program is the file's only process" |
| Tests | Tests/Cases/OSNative/MapWriteWhileBuilding.fixture/build.jet | 7:9 | "the build is the stamp file's only process, and nothing resizes it while the map lives" |
| Tests | Tests/Cases/Observe/PanicContextUsesOnlyLexicallyLiveLocals.fixture/unsafe/panic_lexical_unsafe.jet | 4:5 | "the region only binds and prints a local; it reads and writes no raw memory" |
| Tests | Tests/Cases/OutputCallable/RunnableContractsAndSelectionFailInSema.fixture/probe3/main.jet | 3:1 | "raw boundary" |
| Tests | Tests/Cases/PerfRun/NoCounters.fixture/main.jet | 13:1 | "`program` is the address of a live struct sock_fprog whose filter block outlives the call; the kernel copies the filter before it returns" |
| Tests | Tests/Cases/PerfRun/NoCounters.fixture/main.jet | 90:5 | "the block holds the filter while seccomp copies it into the kernel, and is released once, after the call" |
| Tests | Tests/Cases/Pin/Fixtures/LibraryWiresSelfRefUnderUnsafeAndExposesSafePinAPI/fixture.jet | 9:5 | "node storage is fixed for the returned pin; self_addr names this place" |
| Tests | Tests/Cases/PlaceWindowLifetimes/BorrowedWindowStaysCallerOwned.fixture/main.jet | 5:5 | "the borrowed value is live in the caller" |
| Tests | Tests/Cases/PlaceWindowLifetimes/HeapElementWindowStaysAllocatorOwned.fixture/main.jet | 6:5 | "the list element remains heap-owned" |
| Tests | Tests/Cases/PlaceWindowLifetimes/StackWindowUsesExpiringSentryAddress.fixture/main.jet | 6:5 | "cell is live on this stack frame" |
| Tests | Tests/Cases/PolicyScope/E0355AndExplainNameTheOuterRungByFileLine.fixture/widen.jet | 3:1 | "reads one byte the caller keeps alive" |
| Tests | Tests/Cases/PolicyScope/UnsafeObligationsAreCheckedBeforeCodegen.fixture/run.jet | 5:5 | "local pointer" |
| Tests | Tests/Cases/ProcessSessions/Subjects/native/session_fixture.jet | 54:5 | "the fixture's descendant rejoins the process group of the tree that spawned it" |
| Tests | Tests/Cases/ProcessSessions/Subjects/native/session_fixture.jet | 96:9 | "kill -0 only asks whether the killed descendant still exists" |
| Tests | Tests/Cases/ProcessSignalDrain/AHandlerRunsWhenItsTaskIsAtItsGuard.fixture/main.jet | 29:9 | "the program signals itself: 0 only checks that it may, SIGINT is the subscribed signal" |
| Tests | Tests/Cases/ResourceClose/ReplacedListElementMapValueAndModuleStorageCloseBeforeTheyDrop.fixture/main.jet | 19:5 | "the test runs one task" |
| Tests | Tests/Cases/SQL/Fixtures/ClassTypedSQLAndAllowPurge/main.jet | 9:5 | "test audited SQLDynamic construction" |
| Tests | Tests/Cases/SQL/Fixtures/GuardMissingWhereAndAllRowsIntent/main.jet | 12:5 | "test the run-time missing-WHERE guard on raw SQL" |
| Tests | Tests/Cases/SQL/Fixtures/RawGateAndTransport/main.jet | 12:5 | "audited dynamic SQL test" |
| Tests | Tests/Cases/SQL/Fixtures/StatementClass/main.jet | 30:5 | "classify dynamic SQL" |
| Tests | Tests/Cases/Taint/OriginFactsClearThroughScrubGate.fixture/main.jet | 8:5 | "audited raw SQL after scrub" |
| Tests | Tests/Cases/TargetMachines/Fixtures/SelectedTargetMachineRejectsDirectMMIOOutsideRegion/main.jet | 4:5 | "this address is intentionally outside the board MMIO region" |
| Tests | Tests/Cases/TargetMachines/Fixtures/SelectedTargetMachineValidatesDirectMMIOAccesses/main.jet | 4:5 | "timer register is mapped by board.sensor_v1" |
| Tests | Tests/Cases/Unsafe/AddressOfSharedListElement.fixture/guarded.jet | 10:5 | "the address names an element of the list the live guard holds" |
| Tests | Tests/Cases/Unsafe/RawAddressOfPlaceForms.fixture/main.jet | 17:5 | "each pointer names a live element or field of a local in this frame" |
| Tests | Tests/Cases/Unsafe/RawAddressOfPlaceTemporary.fixture/pointer.jet | 6:5 | "the pointer would name the call's result" |
| Tests | Tests/Cases/Unsafe/RawFaultPointsAtAccess.fixture/callee/main.jet | 10:5 | "the callee steps one Int past the tuple" |
| Tests | Tests/Cases/Unsafe/RawFaultPointsAtAccess.fixture/callee/reads.jet | 4:1 | "`first` names the first of two Ints" |
| Tests | Tests/Cases/Unsafe/RawFaultPointsAtAccess.fixture/lambda.jet | 6:5 | "the lambda's second read steps one Int past the tuple" |
| Tests | Tests/Cases/Unsafe/RawFaultPointsAtAccess.fixture/steps.jet | 5:5 | "the second read steps one Int past the tuple, so the sentry stops it there" |
| Tests | Tests/Cases/UnsafeAndRuntime/AnOptionalRawPointerIsNoneWhenNull.fixture/main.jet | 12:5 | "each pointer names the live local cell, or is null and never read" |
| Tests | Tests/Cases/UnsafeAndRuntime/DerefPlaceLendsThePointeeToAWriteParameter.fixture/main.jet | 13:5 | "c lives in place until `run` returns" |
| Tests | Tests/Cases/UnsafeAndRuntime/DerefPlaceReceivesATraitSelfMethodThroughAPointer.fixture/main.jet | 21:5 | "address is the address of a live A that outlives this call" |
| Tests | Tests/Cases/UnsafeAndRuntime/DerefPlaceReceivesATraitSelfMethodThroughAPointer.fixture/main.jet | 30:5 | "c lives in place until `run` returns" |
| Tests | Tests/Cases/UnsafeAndRuntime/EveryUnsafeRegionKindEntersItsOwnSentryScope.fixture/regions.jet | 1:1 | "the cell is live on this frame" |
| Tests | Tests/Cases/UnsafeAndRuntime/EveryUnsafeRegionKindEntersItsOwnSentryScope.fixture/regions.jet | 9:5 | "call the gated reader" |
| Tests | Tests/Cases/UnsafeAndRuntime/EveryUnsafeRegionKindEntersItsOwnSentryScope.fixture/regions.jet | 13:5 | "test region calls the gated reader" |
| Tests | Tests/Cases/UnsafeAndRuntime/Fixtures/FFICapabilityEdgeUsesSharedSentryPrelude/main.jet | 9:5 | "the foreign call may write through the borrowed value" |
| Tests | Tests/Cases/UnsafeAndRuntime/Fixtures/MemAddressOfNeverFoldsPlainOrParenthesized/paren/main.jet | 3:1 | "reads through a raw pointer; addr must be a live, valid Int" |
| Tests | Tests/Cases/UnsafeAndRuntime/Fixtures/MemAddressOfNeverFoldsPlainOrParenthesized/paren/main.jet | 12:5 | "addr is the address of `cell`, a live Int on this stack frame" |
| Tests | Tests/Cases/UnsafeAndRuntime/Fixtures/MemAddressOfNeverFoldsPlainOrParenthesized/plain/main.jet | 3:1 | "reads through a raw pointer; addr must be a live, valid Int" |
| Tests | Tests/Cases/UnsafeAndRuntime/Fixtures/MemAddressOfNeverFoldsPlainOrParenthesized/plain/main.jet | 12:5 | "addr is the address of `cell`, a live Int on this stack frame" |
| Tests | Tests/Cases/UnsafeAndRuntime/Fixtures/SentryKernelIsSharedByAOTAndRuntimeAdapters/main.jet | 7:5 | "the local cell is live for this raw read" |
| Tests | Tests/Cases/UnsafeAndRuntime/Fixtures/UnsafeFnBlockAndPtrOps/main.jet | 3:1 | "reads through a raw pointer; addr must be a live, valid Int" |
| Tests | Tests/Cases/UnsafeAndRuntime/Fixtures/UnsafeFnBlockAndPtrOps/main.jet | 12:5 | "addr is the address of `cell`, a live Int on this stack frame" |
| Tests | Tests/Cases/UnsafeAndRuntime/Fixtures/UnsafeTierEmitIsByteExact/main.jet | 3:1 | "reads through a raw pointer; addr must be valid" |
| Tests | Tests/Cases/UnsafeAndRuntime/Fixtures/UnsafeTierEmitIsByteExact/main.jet | 12:5 | "safe: cell is live" |
| Tests | Tests/Cases/UnsafeAndRuntime/Fixtures/VolatileWriteEmitIsByteExact/main.jet | 3:1 | "UART TX register is mapped by the target machine" |
| Tests | Tests/Cases/UnsafeAndRuntime/HardenedProfileStopsAnOutOfBoundsRawAccessAtEveryLevel.fixture/read/read.jet | 6:5 | "reads the one Int the arena allocated" |
| Tests | Tests/Cases/UnsafeAndRuntime/HardenedProfileStopsAnOutOfBoundsRawAccessAtEveryLevel.fixture/write/write.jet | 6:5 | "writes the one Int the arena allocated" |
| Tests | Tests/Cases/UnsafeAndRuntime/RawPointerToolsKeepTheirChecksInHardenedBuilds.fixture/freed.jet | 4:5 | "no copy of the pointer is read after the block is released" |
| Tests | Tests/Cases/UnsafeAndRuntime/RawPointerToolsKeepTheirChecksInHardenedBuilds.fixture/misaligned.jet | 5:5 | "every Int read starts on an Int boundary" |
| Tests | Tests/Cases/UnsafeAndRuntime/RawPointerToolsKeepTheirChecksInHardenedBuilds.fixture/range.jet | 5:5 | "the steps stay inside the tuple's four Ints" |
| Tests | Tests/Cases/UnsafeAndRuntime/RawPointerToolsWorkTogether.fixture/main.jet | 7:5 | "the block holds four Ints, is read only inside them while it lives, and is released once" |
| Tests | Tests/Cases/WebBuild/ModuleLocalDevIsValidatedAsWebRuntime.fixture/main.jet | 5:9 | "exercise the web gate" |
| Tests | Tests/Cases/WrapMarkerTiers/OnceWrapMovesCaptures/main.jet | 37:9 | "consume linear token" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/AES/nist_gcm.jet | 13:5 | "published KAT or frozen seed AES-GCM fixture" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/AES/seed_differential.jet | 13:5 | "published KAT or frozen seed AES-GCM fixture" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/Expert/aes256gcm_open.jet | 8:5 | "fixed NIST AES-256-GCM vector" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/Expert/aes256gcm_seal.jet | 7:5 | "fixed NIST AES-256-GCM vector" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/Expert/argon2id.jet | 10:5 | "fixed Argon2id known-answer vector" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/Expert/ed25519_sign.jet | 6:5 | "fixed RFC 8032 Ed25519 vector" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/Expert/ed25519_verify_strict.jet | 7:5 | "fixed RFC 8032 Ed25519 vector" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/Expert/hkdf_sha256_raw.jet | 8:5 | "fixed RFC 5869 HKDF vector" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/Expert/open_v1.jet | 7:5 | "fixed JETC v1 AES vector" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/Expert/secret_bytes.jet | 9:5 | "inspect fixed secret bytes" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/Expert/shared_secret_bytes.jet | 11:5 | "inspect shared-secret length" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/Expert/signing_key_bytes.jet | 9:5 | "inspect generated signing-key bytes" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/Expert/x25519_raw.jet | 7:5 | "fixed RFC 7748 X25519 vector" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/Expert/x25519_secret_bytes.jet | 9:5 | "inspect generated X25519 secret bytes" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/Expert/xchacha20poly1305_open.jet | 9:5 | "fixed CFRG XChaCha20-Poly1305 vector" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/Expert/xchacha20poly1305_seal.jet | 9:5 | "fixed CFRG XChaCha20-Poly1305 vector" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/Vault/commit_import_signing.jet | 5:5 | "restore a fixed signing key into the vault" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/Vault/commit_import_x25519.jet | 5:5 | "restore a fixed X25519 secret into the vault" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/Vault/guard_errors.jet | 33:5 | "vault key import: fixed guard vectors that never hold key material" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/Vault/prepare_import_signing.jet | 5:5 | "restore a fixed signing-key vector" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/Vault/prepare_import_x25519.jet | 5:5 | "restore a fixed X25519 secret vector" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 15:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 19:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 32:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 36:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 49:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 53:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 66:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 70:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 83:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 87:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 98:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 109:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 120:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 131:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 142:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 153:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 164:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 175:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 186:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 197:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 208:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 219:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 230:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 241:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 252:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 263:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 274:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 285:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 296:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 307:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 323:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 334:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 350:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 361:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 377:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 388:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 404:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 415:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 431:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 442:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 458:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 469:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 485:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 496:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 512:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 523:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 539:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 550:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 566:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 577:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 593:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 604:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 620:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 631:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 647:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 658:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 674:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 685:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 701:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 712:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 728:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 739:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 755:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 766:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 782:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 793:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 809:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 820:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 836:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 847:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 863:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 874:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 890:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 901:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 917:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 928:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 944:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 955:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 971:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 982:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 998:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1009:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1025:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1036:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1052:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1063:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1079:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1090:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1106:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1117:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1133:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1144:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1160:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1171:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1187:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1198:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1214:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1225:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1241:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1252:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1268:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1279:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1295:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1306:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1322:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1333:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1344:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1355:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1366:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1377:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1388:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1399:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1410:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1426:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1442:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1458:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1476:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1480:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1493:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1497:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1510:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1514:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1527:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1531:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1544:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1548:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1561:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1565:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1578:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1582:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1595:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1599:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1612:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1616:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1629:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1633:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1646:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1650:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1663:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1667:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1680:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1684:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1697:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1701:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1714:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1718:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1731:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1735:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1748:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1752:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1765:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1769:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1782:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1786:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1799:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1803:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1816:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1820:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1833:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1837:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1850:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1854:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1867:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1871:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1884:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1888:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1901:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1905:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1918:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1922:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1935:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1939:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1952:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1956:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1969:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1973:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1986:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 1990:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 2003:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 2007:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 2020:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 2024:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 2037:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 2041:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 2054:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 2058:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 2071:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 2075:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 2088:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 2092:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 2105:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 2109:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 2122:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 2126:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 2139:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 2143:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 2156:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 2160:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 2173:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 2177:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 2190:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 2194:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 2207:5 | "frozen Ed25519 sign witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 2211:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 2222:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_ed25519.jet | 2238:5 | "public Ed25519 acceptance witness" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/ct_x25519.jet | 5:5 | "published/frozen X25519 test inputs" |
| Tests | Tests/Conformance/Corpus/Core/Crypto/x25519.jet | 11:5 | "inspect shared-secret length" |
| Tests | Tests/Conformance/Corpus/Core/Files/Sealed/migrate_v1.jet | 12:5 | "fixed JETC v1 source failure" |
| Tests | Tests/Conformance/Corpus/Core/Mem/volatile_read.jet | 6:5 | "value is live on this stack frame and the pointer never escapes" |
| Tests | Tests/Conformance/Corpus/Core/Mem/volatile_write.jet | 6:5 | "value is live on this stack frame and the pointer never escapes" |
| Tests | Tests/Conformance/Corpus/Core/Sys/atexit.jet | 5:5 | "the exit callback has no captured state" |
| Tests | Tests/Conformance/Corpus/Core/Sys/close_fd.jet | 7:13 | "close an invalid descriptor without changing process state" |
| Tests | Tests/Conformance/Corpus/Core/Sys/fork.jet | 5:5 | "fork and let the child return immediately" |
| Tests | Tests/Conformance/Corpus/Core/Sys/getpriority.jet | 5:5 | "read the current process priority" |
| Tests | Tests/Conformance/Corpus/Core/Sys/initgroups.jet | 5:5 | "probe initgroups with a stable missing user" |
| Tests | Tests/Conformance/Corpus/Core/Sys/kill.jet | 5:5 | "check the process group without sending a signal" |
| Tests | Tests/Conformance/Corpus/Core/Sys/mkfifo.jet | 5:5 | "probe FIFO creation with an empty path" |
| Tests | Tests/Conformance/Corpus/Core/Sys/mknod.jet | 5:5 | "probe device-file creation with a major number out of range" |
| Tests | Tests/Conformance/Corpus/Core/Sys/pipe.jet | 5:5 | "open a pipe and observe its descriptor pair" |
| Tests | Tests/Conformance/Corpus/Core/Sys/reset_signal.jet | 5:5 | "restore the default disposition of SIGUSR1, which this program never handles, then refuse signal 0" |
| Tests | Tests/Conformance/Corpus/Core/Sys/set_group_ids.jet | 5:5 | "set the effective group ID to the one it already is, which needs no privilege, then refuse an ID out of range" |
| Tests | Tests/Conformance/Corpus/Core/Sys/set_scheduling.jet | 5:5 | "move this short-lived witness to batch time sharing and back; neither needs privilege" |
| Tests | Tests/Conformance/Corpus/Core/Sys/set_user_ids.jet | 5:5 | "set the effective user ID to the one it already is, which needs no privilege, then refuse an ID out of range" |
| Tests | Tests/Conformance/Corpus/Core/Sys/set_wall_clock.jet | 8:5 | "a time before 1970 is refused before it reaches the kernel, so the clock never changes" |
| Tests | Tests/Conformance/Corpus/Core/Sys/setgid.jet | 5:5 | "probe setgid with an invalid identifier" |
| Tests | Tests/Conformance/Corpus/Core/Sys/setpgid.jet | 5:5 | "set the current process into its existing process group" |
| Tests | Tests/Conformance/Corpus/Core/Sys/setpgrp.jet | 5:5 | "set the current process group" |
| Tests | Tests/Conformance/Corpus/Core/Sys/setpriority.jet | 5:5 | "lower the current process priority for this short-lived witness" |
| Tests | Tests/Conformance/Corpus/Core/Sys/setsid.jet | 5:5 | "create a session when the host permits it" |
| Tests | Tests/Conformance/Corpus/Core/Sys/setuid.jet | 5:5 | "probe setuid with an invalid identifier" |
| Tests | Tests/Conformance/Corpus/Core/Sys/stop.jet | 7:13 | "stop this dedicated witness successfully" |
| Tests | Tests/Conformance/Corpus/Core/Sys/umask.jet | 5:5 | "set a deterministic mask for this short-lived witness" |
| Tests | Tests/Conformance/Corpus/Core/Sys/wait.jet | 5:5 | "wait for a child that this witness does not have" |
| Tests | Tests/Conformance/Corpus/Core/Sys/waitpid.jet | 5:5 | "poll for a child that this witness does not have" |
| Tests | Tests/Conformance/Corpus/Core/Tasks/queued_handle.jet | 17:5 | "the handles stay in this program and never reach the runtime's queue" |
| Tests | Tests/Conformance/Corpus/Core/Tasks/queued_task.jet | 5:5 | "the handle stays in this program and never reaches the runtime's queue" |
| Tests | Tests/Fixtures/native_inline_c_shared_state.jet | 4:1 | "updates this program's private counter" |
| Tests | Tests/Fixtures/native_inline_c_shared_state.jet | 13:1 | "reads the counter defined by fixture_bump" |
| Tests | Tests/Fixtures/native_inline_c_shared_state.jet | 25:5 | "the counter is private to these two bodies" |
| Tests | Tests/Fuzz/Sema/Differential/ex_crypto_crypto_migration.jet | 29:5 | "AES-256-GCM protocol interoperability" |
| Tests | Tests/Fuzz/Sema/Differential/ex_safety_typed_sql.jet | 19:5 | "audited static HTML fragment" |
| Tests | Tests/Fuzz/Sema/Valid/ex_crypto_crypto_suite.jet | 40:5 | "known-answer check reads the RFC 7748 shared secret" |
| Tests | Tests/Fuzz/Sema/Valid/ex_lowlevel_lowlevel.jet | 8:5 | "`cell` is live on this stack frame and the pointer never escapes" |
| Tests | Tests/Fuzz/Sema/Valid/ex_lowlevel_lowlevel.jet | 22:5 | "`cell` is a live Int on this stack frame; the pointer never escapes" |
| Tests | Tests/Fuzz/Sema/Valid/ex_lowlevel_pointer_cast_deref.jet | 11:5 | "flag is live on this stack frame and the pointer never escapes" |
| Tests | Tests/Run/Comptime/ForeignBranchNotTaken.jet | 12:1 | "the operands are scalar registers and the early-written r10 clobber does not overlap live inputs" |
| Tests | Tests/Run/Comptime/ForeignBranchNotTaken.jet | 24:9 | "call the audited register-only assembly contract" |
| Tests | Tests/Run/Comptime/MutableGlobalStartsFromAnyStorableValue.jet | 56:5 | "one task writes the globals" |
| Tests | Tests/Run/CoreCryptoFoundations/CryptoAeadTamperingIsRejectedAcrossTiers.jet | 64:5 | "fixed AEAD tamper vector" |
| Tests | Tests/Run/CoreCryptoFoundations/PrimitiveMatrix.jet | 101:5 | "known-answer check reads the RFC 7748 shared secret" |
| Tests | Tests/Run/CoreCryptoFoundations/PrimitiveMatrix.jet | 166:5 | "expert known-answer vectors need raw key bytes" |
| Tests | Tests/Run/CoreIO/CleanupMatrix.jet | 34:5 | "the stop runs the shared cleanup boundary" |
| Tests | Tests/Run/CoreIO/CleanupMatrix.jet | 82:5 | "the exit callbacks have no captured state" |
| Tests | Tests/Run/Dyn/NumberInUnsafe.jet | 7:5 | "the literal below is a valid JSON number lexeme" |
| Tests | Tests/Run/FailureFoundation/TransactOSStop.jet | 19:5 | "the stop runs the shared cleanup boundary" |
| Tests | Tests/Run/PatternsAndFields/FixedSizeListWidensAtCoreCall.jet | 5:5 | "fixed signature vector" |
| Tests | Tests/Run/TextUnicode/StringSlicesShareBytes.jet | 16:5 | "reads a storage word of a String the caller holds" |
| Tests | Tests/Run/UnsafeAndRuntime/AsmSevenInputsPushToTheStack.jet | 7:1 | "the syscall may read at most four initialized stack words and retains no pointer; all pushes are balanced before return" |
| Tests | Tests/Run/UnsafeAndRuntime/AsmSevenInputsPushToTheStack.jet | 54:5 | "Linux getpid syscall 39 ignores all argument registers and retains no stack pointer" |
| Tests | Tests/Run/UnsafeAndRuntime/CLayoutPtrFieldAndAdd.jet | 11:1 | "caller guarantees pointer references a live aligned Entry" |
| Tests | Tests/Run/UnsafeAndRuntime/CLayoutPtrFieldAndAdd.jet | 23:5 | "table is live on the stack for the duration of the block and indices 0..3 stay in bounds" |
| Tests | Tests/Run/UnsafeAndRuntime/MemFromAddrDirect.jet | 11:5 | "the borrowed value is live in the caller and the pointer never escapes" |
| Tests | Tests/Run/UnsafeAndRuntime/NativeGlobalWord.jet | 6:5 | "run, the program's one thread, is the only writer" |
| Tests | Tests/UI/AuditedGateLadderForbidden/run.jet | 3:5 | "the organization policy refuses this audited escape" |
| Tests | Tests/UI/CheckRemovalGateForbiddenByOrganization/run.jet | 7:5 | "the caller passes a list with an item" |
| Tests | Tests/UI/E0455_unchecked_unknown_check.jet | 5:5 | "the caller passes a list with an item" |
| Tests | Tests/UI/E3113PackageWithoutKernelFiles/run.jet | 6:1 | "the caller releases the storage with `free_raw`, exactly once" |
| Tests | Tests/UI/E3113RawMemoryOutsideKernel/kernel.jet | 4:1 | "the caller releases the storage with `free_raw`, exactly once" |
| Tests | Tests/UI/E3113RawMemoryOutsideKernel/run.jet | 5:1 | "the caller releases the storage with `free_raw`, exactly once" |
| Tests | Tests/UI/E3113RuntimeUnitSourceOutsideKernel/run.jet | 6:1 | "each caller vouches for the address" |
| Tests | Tests/UI/E3113RuntimeUnitSourceOutsideKernel/run.jet | 10:5 | "the kernel's own leaf reads a word its caller lends" |
| Tests | Tests/UI/E3113RuntimeUnitSourceOutsideKernel/run.jet | 16:5 | "the host holds the word at this address" |
| Tests | Tests/UI/E3114RawAddressIntoKernel/run.jet | 8:5 | "the caller hands the address of a live Int" |
| Tests | Tests/UI/E3114RawAddressIntoKernel/run.jet | 18:5 | "kernel code hands the address of a live Int" |
| Tests | Tests/UI/Effects/export_c_touches_module_state_is_e3219.jet | 10:5 | "raw word" |
| Tests | Tests/UI/Effects/generic_trait_call_into_unsafe_gate_is_e0749.jet | 9:41 | "negation needs no check" |
| Tests | Tests/UI/Effects/prohibited_effect_denied_instance_row.jet | 10:13 | "an empty gate is still a gate" |
| Tests | Tests/UI/GatesLoadPackageCeiling/run.jet | 2:5 | "audited load-only gate" |
| Tests | Tests/UI/Ownership/linear_holder_dropped_owes_consume.jet | 33:5 | "the lease's job is done by hand here" |
| Tests | Tests/UI/Ownership/raw_window_read_after_its_owner_is_released.jet | 11:5 | "the cells hold no resource, so spending them frees nothing" |
| Tests | Tests/UI/Ownership/raw_window_read_after_its_owner_is_released.jet | 16:5 | "the window covers exactly the two Int fields, which `cells` keeps" |
| Tests | Tests/UI/PolicyPackageWidening/run.jet | 5:5 | "prints a constant" |
| Tests | Tests/UI/SecretsExpiry/expiring_secret_loan_rejects_move_variadic_and_drop_paths_3.jet | 13:9 | "attempt to discard a loan" |
| Tests | Tests/UI/Taint/external_boundaries_seed_origin_facts.jet | 5:5 | "audit" |
| Tests | Tests/UI/Taint/external_boundaries_seed_origin_facts_2.jet | 5:5 | "audit" |
| Tests | Tests/UI/Taint/external_boundaries_seed_origin_facts_3.jet | 5:5 | "audit" |
| Tests | Tests/UI/Taint/external_boundaries_seed_origin_facts_4.jet | 6:5 | "audit" |
| Tests | Tests/UI/Taint/external_boundaries_seed_origin_facts_5.jet | 9:5 | "audit" |
| Tests | Tests/UI/Taint/origin_facts_clear_only_after_typed_decode.jet | 5:5 | "audit" |
| Tests | Tests/UI/Taint/origin_facts_clear_only_after_typed_decode_2.jet | 15:5 | "audit" |
| Tests | Tests/UI/Taint/origin_marked_text_rejects_raw_sinks.jet | 5:5 | "audit" |
| Tests | Tests/UI/Taint/origin_marked_text_rejects_raw_sinks.jet | 6:5 | "audit" |
| Tests | Tests/UI/Taint/origin_marked_text_rejects_raw_sinks.jet | 7:5 | "audit" |
| Tests | Tests/UI/UnsafeAndRuntime/VolatileWriteEmitIsByteExact/run.jet | 3:1 | "UART TX register is mapped by the target machine" |
| Tests | Tests/UI/UnsafeAndRuntime/raw_address_of_a_temporary_is_refused.jet | 6:5 | "the pointer would name the call's result" |
| Tests | Tests/UI/UnsafeEffectBudget/unsafedep/unsafedep.jet | 3:5 | "audited peek" |
| Tests | Tests/UI/UnsafeForbidden/run.jet | 2:5 | "not allowed" |
| Tests | Tests/UI/UnsafeForbiddenByOrganizationPolicy/run.jet | 5:5 | "the organization policy forbids this escape" |
| Tests | Tests/UI/UnsafePerSite/run.jet | 2:5 | "selection required" |
| Tests | Tests/UI/UnsafePerSiteMissingChoice/run.jet | 5:5 | "selection required" |
| Tests | Tests/UI/cffi_e3202_export_pointer_result.jet | 7:5 | "the caller passes a slot followed by another Int" |
| Tests | Tests/UI/cffi_out_pointer_requires_unsafe.jet | 14:1 | "the local slot remains live for the complete C call" |
| Tests | Tests/UI/changeset_a_failed_handler_publishes_none.jet | 28:25 | "generated" |
| Tests | Tests/UI/crypto_argon2id_literal_policy.jet | 9:5 | "fixed password-hash vectors" |
| Tests | Tests/UI/crypto_argon2id_literal_policy_type_precedence.jet | 9:5 | "fixed password-hash vector" |
| Tests | Tests/UI/crypto_argon2id_literal_policy_valid.jet | 9:5 | "protocol-selected password policy" |
| Tests | Tests/UI/crypto_argon2id_literal_policy_valid.jet | 17:5 | "fixed password-hash vectors" |
| Tests | Tests/UI/crypto_expert_material_length.jet | 12:5 | "fixed interop vectors" |
| Tests | Tests/UI/crypto_expert_material_length_type_precedence.jet | 5:5 | "fixed interop vector" |
| Tests | Tests/UI/crypto_expert_material_length_valid.jet | 5:5 | "protocol-selected interop material" |
| Tests | Tests/UI/crypto_expert_material_length_valid.jet | 17:5 | "fixed interop vectors" |
| Tests | Tests/UI/crypto_expert_nonce_callback_bound_precedence.jet | 13:5 | "fixed interop vector" |
| Tests | Tests/UI/crypto_expert_nonce_correct.jet | 5:5 | "fixed interop vectors" |
| Tests | Tests/UI/crypto_expert_nonce_effect_bound_precedence.jet | 10:5 | "fixed interop vector" |
| Tests | Tests/UI/crypto_expert_nonce_effect_precedence.jet | 10:5 | "fixed interop vector" |
| Tests | Tests/UI/crypto_expert_nonce_effect_prohibition_precedence.jet | 10:5 | "fixed interop vector" |
| Tests | Tests/UI/crypto_expert_nonce_effect_unknown_precedence.jet | 10:5 | "fixed interop vector" |
| Tests | Tests/UI/crypto_expert_nonce_length.jet | 5:5 | "fixed interop vector" |
| Tests | Tests/UI/crypto_expert_nonce_region_authority_precedence.jet | 9:5 | "fixed interop vector" |
| Tests | Tests/UI/crypto_expert_nonce_trait_dispatch_precedence.jet | 9:5 | "fixed interop vector" |
| Tests | Tests/UI/crypto_expert_nonce_type_precedence.jet | 5:5 | "fixed interop vector" |
| Tests | Tests/UI/crypto_hkdf_output_length.jet | 9:5 | "fixed interop vector" |
| Tests | Tests/UI/crypto_hkdf_output_type_precedence.jet | 5:5 | "fixed interop vector" |
| Tests | Tests/UI/crypto_hkdf_output_valid.jet | 8:5 | "protocol-selected output length" |
| Tests | Tests/UI/crypto_hkdf_output_valid.jet | 16:5 | "fixed interop vectors" |
| Tests | Tests/UI/discarded_pure_quiet.jet | 47:5 | "the test deliberately keeps this stderr write behind its audit boundary" |
| Tests | Tests/UI/dsl_raw_requires_unsafe.jet | 14:5 | "audited literal" |
| Tests | Tests/UI/e3106_unsafe_skip_without_per_site.jet | 3:5 | "reads a checked constant" |
| Tests | Tests/UI/e3108_unsafe_assert_unattached.jet | 3:5 | "checks ordering" |
| Tests | Tests/UI/e3108_unsafe_assert_unknown.jet | 6:5 | "local pointer" |
| Tests | Tests/UI/ffi_asm_duplicate_clobber.jet | 3:1 | "each discarded register is named once" |
| Tests | Tests/UI/ffi_asm_float_signature.jet | 3:1 | "register-only increment" |
| Tests | Tests/UI/ffi_asm_missing_return_anchor.jet | 3:1 | "cycle counter" |
| Tests | Tests/UI/ffi_asm_no_mem.jet | 1:1 | "register-only increment" |
| Tests | Tests/UI/ffi_asm_return_clobber.jet | 3:1 | "the result register is overwritten by the body" |
| Tests | Tests/UI/ffi_asm_unencoded_mnemonic.jet | 3:1 | "the body writes only its result register" |
| Tests | Tests/UI/ffi_asm_unknown_clobber.jet | 3:1 | "the body declares only audited registers" |
| Tests | Tests/UI/ffi_body_not_string.jet | 1:1 | "demo" |
| Tests | Tests/UI/ffi_inline_asm_call_needs_unsafe_region.jet | 3:1 | "the operands are scalar registers and r10 is a declared clobber" |
| Tests | Tests/UI/ffi_inline_asm_call_needs_unsafe_region.jet | 14:5 | "call the audited register-only assembly contract" |
| Tests | Tests/UI/ffi_inline_c_call_needs_unsafe_region.jet | 1:1 | "the scalar ABI contract matches the C definition" |
| Tests | Tests/UI/ffi_inline_c_call_needs_unsafe_region.jet | 7:5 | "call the audited inline C contract" |
| Tests | Tests/UI/ffi_inline_c_mismatch.jet | 1:1 | "deliberate mismatch fixture" |
| Tests | Tests/UI/ffi_inline_cpp_call_needs_unsafe_region.jet | 1:1 | "the scalar ABI contract matches the C++ definition" |
| Tests | Tests/UI/ffi_inline_cpp_call_needs_unsafe_region.jet | 7:5 | "call the audited inline C++ contract" |
| Tests | Tests/UI/ffi_unknown_argument.jet | 1:1 | "demo" |
| Tests | Tests/UI/ffi_unknown_language.jet | 1:1 | "demo" |
| Tests | Tests/UI/inline_always_foreign.jet | 5:1 | "register-only increment" |
| Tests | Tests/UI/inline_always_foreign.jet | 10:1 | "the scalar ABI contract matches the C definition" |
| Tests | Tests/UI/inline_always_foreign.jet | 15:1 | "this program owns the exit status it passes" |
| Tests | Tests/UI/inline_always_foreign.jet | 19:5 | "call the audited foreign contracts" |
| Tests | Tests/UI/lowlevel_e3102.jet | 2:5 | "addr is valid" |
| Tests | Tests/UI/lowlevel_e3103.jet | 3:1 | "reads through caller-provided raw pointer" |
| Tests | Tests/UI/lowlevel_volatile_write_without_mem.jet | 2:5 | "addr is valid" |
| Tests | Tests/UI/lowlevel_volatile_write_wrong_ptr.jet | 4:5 | "plain ints are not raw pointers" |
| Tests | Tests/UI/lowlevel_volatile_write_wrong_value.jet | 6:5 | "slot is live and pointer never escapes" |
| Tests | Tests/UI/meta_ladder_add_never_authorizes_unsafe.jet | 7:13 | "generated" |
| Tests | Tests/UI/prohibited_effect_denial_only_row.jet | 15:5 | "an empty gate is still a gate" |
| Tests | Tests/UI/raw_ptr_field_and_add_require_unsafe.jet | 20:5 | "stack local h is live" |
| Tests | Tests/UI/runtime_r0801.jet | 8:5 | "external address must be a live allocation" |
| Tests | Tests/UI/runtime_r0801_misaligned_without_storage.jet | 7:5 | "a fixed odd address stands for a pointer with no storage" |
| Tests | Tests/UI/runtime_r0802.jet | 7:5 | "pointer is used only after arena reset to prove quarantine" |
| Tests | Tests/UI/runtime_r0803.jet | 7:5 | "the read starts one byte into a live Int" |
| Tests | Tests/UI/runtime_r0804.jet | 6:5 | "each copy of the pointer releases the block once" |
| Tests | Tests/UI/runtime_r0805.jet | 15:1 | "`address` is the word its parent shares with it" |
| Tests | Tests/UI/runtime_r0805.jet | 22:5 | "the task and its parent share one raw word" |
| Tests | Tests/UI/runtime_r0806.jet | 12:5 | "reads a word taken fresh from the heap" |
| Tests | Tests/UI/runtime_r0807.jet | 16:5 | "writes the counter's word through the pointer it was given" |
| Tests | Tests/UI/runtime_r0807.jet | 23:5 | "lends the counter it took from the heap to one call" |
| Tests | Tests/UI/secret_read_requires_unsafe.jet | 8:5 | "the length leaves this function, never the key bytes" |
| Tests | Tests/UI/sink_needs_dsl_type.jet | 20:5 | "audited: the text is a fixed literal" |
| Tests | Tests/UI/target_mmio_outside_region_e3313.jet | 7:5 | "this address is past the board's peripheral region" |
| Tests | Tests/UI/unchecked_gate_forbidden.jet | 8:5 | "every position is below xs.len()" |
| Tests | Tests/UI/unsafe_block_after_statement_parse_error.jet | 8:5 | "target outlives the read in this frame" |
| Tests | Tests/UI/unsafe_deny_root.jet | 9:5 | "`cell` is live for the whole read" |
| Tests | Tests/UI/unsafe_effect_module_cap.jet | 4:5 | "audited peek" |
| Tests | Tests/UI/unsafe_effect_prohibition_transitive.jet | 4:5 | "audited peek" |
| Tests | Tests/UI/unsafe_obligation_missing.jet | 5:5 | "local pointer" |
| Tests | Tests/UI/unsafe_obligation_no_bleed.jet | 6:5 | "two independent pointer operations" |
| Tests | Tests/UILint/inline_asm_reads_its_core_mem_gate.jet | 8:1 | "the operands are scalar registers and the early-written r10 clobber does not overlap live inputs" |
| Tests | Tests/UILint/inline_asm_reads_its_core_mem_gate.jet | 19:5 | "call the audited register-only assembly contract" |
| Tests | Tests/UILint/raw_pointer_reads_its_core_mem_gate.jet | 10:5 | "the local cell is live for this raw read" |
| Tools | Tools/Agent/Cache/Lanes.jet | 307:21 | "the guard signals only compiler, build and test jobs of this user, chosen by name from /proc" |
| Tools | Tools/Agent/Orchestrator/LaneCommit.jet | 224:5 | "signal 0 delivers nothing: it only asks whether a queued job's caller still runs" |
| Tools | Tools/CI/CompiledWorkloadPeerLauncher.jet | 656:9 | "posix kill: every process in the sandbox's private PID namespace except its init and this supervisor belongs to the supervised command" |
| Tools | Tools/CI/CompiledWorkloadPeerLauncher.jet | 670:5 | "posix signal reset + kill: restore SIG_DFL for one signal number, then re-raise it on this process so the caller observes the supervised command's signal" |
| Tools | Tools/CI/CompiledWorkloadPeerProbe.jet | 78:5 | "posix kill: the probe ends itself with SIGTERM so the check observes the launcher propagating a signal death" |
| Tools | Tools/Packaging/NativeCCompiler.jet | 77:9 | "re-raise the compiler's terminating signal on this process, as the parent shell expects" |
| Tools | Tools/Perf/AsmParity/Allocfree/run.jet | 48:5 | "each slot holds the address of one block alloc_raw gave and nothing else does; the block is released once, before its slot takes the next one or after the passes" |
| Tools | Tools/Perf/AsmParity/Memcopy/run.jet | 64:5 | "the block holds the source, the target and the moved bytes, LARGEST bytes and their room each, every offset stays inside its room, and the block is freed once after the passes" |
| Tools | Tools/Perf/AsmParity/Memfill/run.jet | 52:5 | "the block holds LARGEST bytes and their room, every fill stays inside it, and the block is freed once after the passes" |
| Tools | Tools/Perf/AsmParity/Rawword/run.jet | 44:5 | "the block holds WORDS words, every index is below WORDS, and the block is freed once after the passes" |
| Tools | Tools/Perf/AsmParity/Resize/run.jet | 54:5 | "every append reads the first `op.size` of the 64 bytes `source` holds, and `source` neither grows nor drops while the appends run" |
| Tools | Tools/Perf/CodegenCeiling/ZeroCost/Direct/main.jet | 25:9 | "each index is checked against the block's `count` words, and the block is released once, at the end of the turn" |
| Tools | Tools/Perf/CodegenCeiling/ZeroCost/Direct/main.jet | 47:5 | "each index is checked against the block's `count` words, and each block is released once" |
| Tools | Tools/Perf/CodegenCeiling/ZeroCost/Direct/main.jet | 76:5 | "both blocks hold WORDS words, each index is below WORDS, and each block is released once, at the end" |
| Tools | Tools/Perf/CodegenCeiling/ZeroCost/Direct/main.jet | 133:9 | "each index is checked against the mapping's `count` words, and the region stays mapped until its close" |
| Tools | Tools/Perf/CodegenCeiling/ZeroCost/Direct/main.jet | 158:5 | "the block holds `count` words, each index is below `count`, and the block is released once, at the end" |
| Tools | Tools/Perf/CodegenCeiling/ZeroCost/Kernel/kernel.jet | 14:9 | "the block is used only through this owner, which releases it once, at close" |
| Tools | Tools/Perf/CodegenCeiling/ZeroCost/Kernel/kernel.jet | 24:9 | "`at` is one of the owner's live words" |
| Tools | Tools/Perf/CodegenCeiling/ZeroCost/Kernel/kernel.jet | 29:9 | "`at` is one of the owner's live words" |
| Tools | Tools/Perf/CodegenCeiling/ZeroCost/Kernel/kernel.jet | 36:9 | "the owner keeps its `count` words alive while the View lives" |
| Tools | Tools/Perf/CodegenCeiling/ZeroCost/Kernel/kernel.jet | 43:9 | "the owner's words are live I64s, which own nothing" |
| Tools | Tools/Perf/CodegenCeiling/ZeroCost/Kernel/kernel.jet | 51:9 | "both owners hold at least `count` live I64s" |
| Tools | Tools/Perf/CodegenCeiling/ZeroCost/Kernel/kernel.jet | 59:9 | "both owners hold `count` live I64s" |
| Tools | Tools/Perf/CodegenCeiling/ZeroCost/Kernel/kernel.jet | 72:9 | "the fresh block takes the owner's words, and the old block is released once, here" |
| Tools | Tools/Perf/CodegenCeiling/ZeroCost/Kernel/kernel.jet | 86:13 | "`base` came from `alloc_raw` at `claim` or `grow`, and the owner is spent here" |
| Tools | Tools/Perf/CodegenCeiling/ZeroCost/Kernel/kernel.jet | 122:9 | "the region's pages stay mapped, private and writable until the owner closes it" |
| Tools | Tools/Perf/CodegenCeiling/ZeroCost/Kernel/kernel.jet | 132:9 | "`at` is one of the mapping's words" |
| Tools | Tools/Perf/CodegenCeiling/ZeroCost/Kernel/kernel.jet | 139:9 | "`at` is one of the mapping's words" |
<!-- unsafe-ratchet:end -->

## CoreLib unsafe audit

The ratchet checker also audits the CoreLib (`Core/**`), independently of
sema. Two rules hold there:

- Every raw operation sits inside an audited gate: postfix dereference
  `p.*`, `Ptr<T>.from_addr`, `core.mem.volatile_read`/`volatile_write`, and
  the POSIX controls sema gates with E3101 (`core.sys.fork`, `kill`, `setuid`,
  …). The scan ignores comments and string literals.
- A CoreLib function that opens an `#Unsafe` block without being an `#Unsafe`
  function discharges the obligation for every caller. Unless it is recorded
  below as a safe abstraction with its proof, it fails: a plain public `fn`
  around a gated operation would let safe code reach that operation with no
  gate of its own. A wrapper whose caller must vouch for the operation is
  written `#Unsafe("<caller contract>") name: fn …` instead, so every call needs its own
  `#Unsafe` region (E3103), whether it goes through the module alias or a
  direct import. `core.mem.from_addr`, `volatile_read`, `volatile_write` and
  the `core.sys` POSIX controls are such functions.

The registry below is written by reviewers, one row per safe abstraction:
its file, function, and the proof that no caller can break memory safety
through it. The checker never writes a proof; it fails on a missing row and on
a row whose function no longer opens a gate.
Default-value literals in function parameters are part of the signature, not
the function body; they do not exempt a wrapper from the proof requirement.

<!-- unsafe-abstractions:begin -->
```json
[
  {"file": "Core/Auth/Auth.jet", "function": "verify_paseto", "proof": "The strict Ed25519 verifier only reads `key`, the PAE-encoded message and the 64-byte signature, all owned byte lists sliced and length-checked above; it returns a Bool and exposes no key material."},
  {"file": "Core/Crypto/Crypto.jet", "function": "password_hash", "proof": "Password length is bounded (<= 1 MiB) and a 16-byte random salt is drawn before Argon2id runs with fixed parameters (m=65536, t=3, p=1, 32-byte output); the derived key stays in a Secret that only feeds the PHC encoding."},
  {"file": "Core/Crypto/Crypto.jet", "function": "password_verify", "proof": "Every PHC field is parsed and bounded (memory, iterations, lanes, salt and digest lengths) before Argon2id runs; the derived key is compared in constant time and never leaves the function."},
  {"file": "Core/Crypto/Jetc.jet", "function": "seal", "proof": "Expert AEAD seal is safe here because the nonce is unique per (key, record): writer (:265-313) seals under a fresh random file key and 16-byte prefix that the coordinator draws for every container (crypto.jet:915-919); each record's nonce = prefix ∥ LE64(index) (:62-65), with the header tag at index 0 (:306) and chunks at index 1.. (:312) strictly increasing (:326), bounded by MAX_RECORDS (:317), and a final record ends the state (:317, :327). Per-recipient wraps use their own HKDF-derived key and nonce (seal_wrap). AAD is a fixed domain per record kind (:73-94). Key / nonce lengths are enforced by expert (expert.jet:273-276)."},
  {"file": "Core/Crypto/Jetc.jet", "function": "open_record", "proof": "The gate (:104-106) calls expert.xchacha20poly1305_open, which bounds key/nonce/cipher/AAD widths and returns plaintext only after the Poly1305 tag verifies in constant time (expert.jet:279-285, 195-197); every failure becomes FileCryptoError.OpenFailed. Its only caller open_key (:144) lends an operation-scoped key copy that it wipes on both outcomes. open_key's callers bound their input first: reader checks the header length, recipient count and stanza layout (:340-346) before the wrap and header-tag opens (:374-377), and open_chunk checks record shape, cipher width and remaining length (:385-389) before a record open (:390); the plaintext becomes a Secret, and the coordinator writes it only after authentication and publishes only after finish sees the final record (crypto.jet:672-677)."},
  {"file": "Core/Crypto/Jetc.jet", "function": "derive_key", "proof": "expert.shared_secret_bytes (expert.jet:351) copies the SharedSecret; the copy only feeds hkdf_sha256 and is zeroized on both the Ok and Err paths before return (:113-123), while the SharedSecret keeps its own zeroizing Close (crypto.jet:285-289). The result is a Secret. jetc.jet is the private part __core_crypto_jetc (its Compiler/Prelude/CoreSourceParts.tsv row), so its callers are Core: writer (:293, :297) and reader (:372-373), which derive the 32-byte wrap key and 24-byte wrap nonce with distinct domain labels over ephemeral ∥ recipient public key and the file id as salt."},
  {"file": "Core/Crypto/Jetc.jet", "function": "seal_key", "proof": "expert.secret_bytes (expert.jet:349) copies the key; the copy only feeds seal (the registered nonce-uniqueness proof above) and is zeroized on both outcomes before return (:128-138); the Secret owner keeps its Close. Its Core callers supply the protocol nonces that proof covers: the header tag at nonce(prefix, 0) (:306), each chunk at nonce(prefix, index ≥ 1) (:321-322), and seal_wrap's per-recipient HKDF nonce under that recipient's own derived key (:160)."},
  {"file": "Core/Crypto/Jetc.jet", "function": "open_key", "proof": "expert.secret_bytes (expert.jet:349) copies the key; the copy only feeds open_record (authenticated open, proof above) and is zeroized on both outcomes before return (:143-153); the Secret owner keeps its Close. Callers are Core only (private part __core_crypto_jetc): reader's header tag (:377), open_wrap (:177) and open_chunk (:390), each after the bounds checks listed for open_record."},
  {"file": "Core/Crypto/Jetc.jet", "function": "seal_wrap", "proof": "Copies the derived wrap nonce and the file key through expert.secret_bytes, passes them to seal_key, and zeroizes both copies on Ok and Err (:157-171); the Secret owners keep their Close duty. Its only caller writer (:301) runs it once per recipient with a key and nonce from derive_key over a fresh ephemeral X25519 key (:270-273) and that recipient's public key, so each derived key seals exactly one message under one nonce. A wrong nonce width is refused by expert (expert.jet:274; test :257)."},
  {"file": "Core/Crypto/Jetc.jet", "function": "open_wrap", "proof": "Copies the derived wrap nonce through expert.secret_bytes, passes it to open_key (authenticated open), and zeroizes the copy on both outcomes (:175-187). Its only caller reader (:374) supplies the stanza bytes after the header-shape checks (:340-346); the opened file key is wrapped in a Secret and must be exactly 32 bytes (:376)."},
  {"file": "Core/Crypto/Jetc.jet", "function": "secret_length", "proof": "The gate (:233-238) copies the Secret through expert.secret_bytes, reads only its length, and zeroizes the copy before returning that Int; no byte of the secret leaves the function and the original owner keeps its Close (#Test :241-246). Callers are writer (:269) and reader (:376) width checks."},
  {"file": "Core/Crypto/Jetc.jet", "function": "writer", "proof": "The gate (:271-273) copies the ephemeral Secret through expert.secret_bytes straight into X25519SecretKey.from_bytes, which takes the copy and accepts exactly 32 bytes (crypto.jet:244-247); :269 already checked that width, so the refusal path is unreachable. The copy then lives only in the zeroizing X25519SecretKey (Close wipes, crypto.jet:254-258) and the moved ephemeral Secret keeps its own Close. Only the derived public key (:274) and per-recipient wraps leave; the coordinator draws the four inputs fresh for each container (Core/Files/Sealed.jet:372-375)."},
  {"file": "Core/Files/Sealed.jet", "function": "migrate_v1", "proof": "The checker refuses a migrate_v1 call outside #Unsafe with E0510 (JetSema Sema/Calls/Core.jet:209-214), so every caller audits the raw key. The legacy buffer is bounded (≤1 GiB + 34, :144-150); expert.open_v1 authenticates before any plaintext exists (:155-157), and that plaintext sits in a JetcBytes buffer wiped at close; the staged v2 output is re-opened and verified (:402, :429-451) before publication."},
  {"file": "Core/Crypto/Crypto.jet", "function": "__vault_unlock_recipient", "proof": "vault.__key_unlock_recipient (vault.jet:203-205) builds KeyUnlock{kind: 1, secret: identity.bytes[0..<len]}: a read View of the caller's X25519SecretKey bytes, not a copy, so no second copy of the identity exists and the owner keeps its zeroizing Close. The gate performs no raw memory operation; the view's lifetime is ordinary type checking of the view-carrying KeyUnlock (vault.jet:198-201; emitted as the borrowing JetVaultKeyUnlock<'_>, Emit/Types.jet:3201). Its consumer is vault.prepare_import_wrapped (vault.jet:275). Users reach it only as KeyUnlock.Recipient(identity), whose BuiltinStatics rows call the VaultUnlockRecipient role this function fills."},
  {"file": "Core/Crypto/Crypto.jet", "function": "__vault_unlock_passphrase", "proof": "vault.__key_unlock_passphrase (vault.jet:206-208) builds KeyUnlock{kind: 2, secret: passphrase.bytes[0..<len]}: a read View of the caller's Secret, not a copy, so the passphrase owner keeps its zeroizing Close. The gate performs no raw memory operation; the view's lifetime is ordinary type checking of the view-carrying KeyUnlock (vault.jet:198-201; emitted as the borrowing JetVaultKeyUnlock<'_>, Emit/Types.jet:3201). Its consumer is vault.prepare_import_wrapped (vault.jet:275). Users reach it only as KeyUnlock.Passphrase(secret), whose BuiltinStatics rows call the VaultUnlockPassphrase role this function fills."},
  {"file": "Core/Crypto/Crypto.jet", "function": "poly1305", "proof": "Not a core.crypto export (Core.rows:44), so its callers are crypto.jet's chacha_poly_seal (:2209) and chacha_poly_open (:2228). Both pass otk = chacha20_block(key, nonce, 0) (:2200, :2220), the RFC 8439 §2.6 one-time key, over the AEAD framing aad ∥ pad16 ∥ ct ∥ pad16 ∥ le64(aad) ∥ le64(ct); the 64-byte block covers the 32 key bytes fixedcrypto.poly1305 reads (expert_ct.jet:628). The key is therefore one-time per (key, nonce): xchacha_seal's callers use a random 24-byte nonce for the payload (:466, :506) and HKDF nonces under fresh ephemeral keys for wraps (:486-496, :1161-1174, :1190). open compares tags in constant time before decrypting (:2229)."},
  {"file": "Core/Crypto/Crypto.jet", "function": "x25519_scalarmult", "proof": "Not a core.crypto export (Core.rows:44). Its callers are x25519 (:1012), which first requires 32-byte secret and public keys (:1009-1010) and rejects an all-zero shared secret (:1013), x25519_public (:1019) after a 32-byte check (:1018), and X25519SecretKey.public_key (:251) with the fixed 32-byte base point. fixedcrypto.x25519 panics on any other width rather than reading past its inputs (expert_ct.jet:150), wipes its workspace (:201), and returns a fresh 32-byte list."},
  {"file": "Core/Crypto/Crypto.jet", "function": "ed25519_sign_raw", "proof": "Not a core.crypto export (Core.rows:44). Its only caller sign (:998) requires a 32-byte SigningKey seed first (:997). fixedcrypto.ed_sign hashes the seed into a private workspace, wipes it (expert_ct.jet:355-385), and returns the 64-byte signature; the seed is never copied out."},
  {"file": "Core/Crypto/Crypto.jet", "function": "ed25519_verify_raw", "proof": "Not a core.crypto export (Core.rows:44). Its only caller verify (:1005) requires a 32-byte public key and a 64-byte signature (:1002-1004); fixedcrypto.ed_verify rejects other widths itself (expert_ct.jet:512). Only public inputs are read and only a Bool returns."},
  {"file": "Core/Crypto/Vault.jet", "function": "load", "proof": "`validate_key` rejects a forged or foreign key reference before the typed provider runs; the provider returns the typed key value, never raw key bytes."},
  {"file": "Core/Crypto/Vault.jet", "function": "__current_key", "proof": "`priv`, so only core.crypto.vault reaches it, and its one call is `current` (:294-297), which runs `validate_name` and refuses an invalid vault name before the call; the compiler lowers that call as the VaultCurrent provider intrinsic (JetIR Build.jet:1455, role InlineVaultCurrent), and the body is the same typed provider call. The result is a typed key reference, not key material."},
  {"file": "Core/Crypto/Vault.jet", "function": "status", "proof": "`validate_key` rejects a forged or foreign key reference before the provider runs; the result is a KeyStatus value."},
  {"file": "Core/Crypto/Vault.jet", "function": "versions", "proof": "`validate_name` rejects an invalid vault name before the provider runs; the result is a list of typed key references."},
  {"file": "Core/Crypto/Vault.jet", "function": "prepare_generate", "proof": "`validate_name` runs first; the provider returns a MutationPlan that only `authorize_write` and a commit can act on."},
  {"file": "Core/Crypto/Vault.jet", "function": "prepare_store", "proof": "`validate_name` runs first and the key moves into the provider (`key: ^^T`), so the caller keeps no copy; the result is a MutationPlan."},
  {"file": "Core/Crypto/Vault.jet", "function": "prepare_import_signing", "proof": "`validate_name` runs and the material must be exactly 32 bytes; the bytes move into the provider (`bytes: ^^[U8]`), so no raw copy remains with the caller."},
  {"file": "Core/Crypto/Vault.jet", "function": "prepare_import_x25519", "proof": "`validate_name` runs and the material must be exactly 32 bytes; the bytes move into the provider (`bytes: ^^[U8]`), so no raw copy remains with the caller."},
  {"file": "Core/Crypto/Vault.jet", "function": "prepare_import_wrapped", "proof": "`validate_name` runs and the wrapped blob is bounded to 16..8192 bytes before the provider decrypts it under `unlock`; the result is a WrappedImportPlan."},
  {"file": "Core/Crypto/Vault.jet", "function": "prepare_rotate", "proof": "`validate_name` runs first; the provider returns a MutationPlan that only `authorize_write` and a commit can act on."},
  {"file": "Core/Crypto/Vault.jet", "function": "prepare_retire", "proof": "`validate_key` and `validate_reason` run first; the provider returns a MutationPlan, not key material."},
  {"file": "Core/Crypto/Vault.jet", "function": "prepare_revoke", "proof": "`validate_key` and `validate_reason` run first; the provider returns a MutationPlan, not key material."},
  {"file": "Core/Crypto/Vault.jet", "function": "authorize_write", "proof": "`validate_plan` and `validate_reason` run first; the plan is lent read-only and the result is a single-use VaultWrite token."},
  {"file": "Core/Crypto/Vault.jet", "function": "authorize_wrapped_import", "proof": "`validate_wrapped_plan` and `validate_reason` run first; the result is a single-use VaultWrite token."},
  {"file": "Core/Crypto/Vault.jet", "function": "commit_generate", "proof": "The write token and plan are validated and both move into the provider, so each is used once; the result is a typed key reference."},
  {"file": "Core/Crypto/Vault.jet", "function": "commit_store", "proof": "The write token and plan are validated and both move into the provider, so each is used once; the result is a typed key reference."},
  {"file": "Core/Crypto/Vault.jet", "function": "commit_import_signing", "proof": "The write token and plan are validated and both move into the provider, so each is used once; the result is a typed key reference."},
  {"file": "Core/Crypto/Vault.jet", "function": "commit_import_x25519", "proof": "The write token and plan are validated and both move into the provider, so each is used once; the result is a typed key reference."},
  {"file": "Core/Crypto/Vault.jet", "function": "commit_import_wrapped", "proof": "The write token and wrapped plan are validated and both move into the provider, so each is used once; the result is a typed key reference."},
  {"file": "Core/Crypto/Vault.jet", "function": "commit_rotate", "proof": "The write token and plan are validated and both move into the provider, so each is used once; the result is a Rotation of typed key references."},
  {"file": "Core/Crypto/Vault.jet", "function": "commit_retire", "proof": "The write token and plan are validated and both move into the provider, so each is used once; nothing is returned but the error."},
  {"file": "Core/Crypto/Vault.jet", "function": "commit_revoke", "proof": "The write token and plan are validated and both move into the provider, so each is used once; nothing is returned but the error."},
  {"file": "Core/Crypto/Vault.jet", "function": "export_to_passphrase", "proof": "`validate_key` runs first and the passphrase is lent read-only; the result is passphrase-encrypted wrapped bytes, never the plain key."},
  {"file": "Core/Crypto/Vault.jet", "function": "export_to_recipients", "proof": "`validate_key` runs and the recipient list is bounded to 1..16; the result is recipient-encrypted wrapped bytes, never the plain key."},
  {"file":"Core/Files/Data.jet","function":"bridge_tool_on_path","proof":"data_rt.host_path_is_file's provider, jet_data_host_path_is_file (Compiler/JetRuntime/Source/RouteAEncoding.jet), stats the raw path bytes as the host's encoded name, refusing an embedded NUL, so its input must retain native encoded-byte provenance. data.jet:1090 obtains PATH from the current host's encoded environment; :1092-1108 split only at ASCII colon/semicolon and remove Windows ASCII quotes. :1111-1117 append only ASCII separators and valid UTF-8 tool text, preserving that host encoding. The metadata leaf borrows the owned list and returns Bool/error, not a pointer; the caller cannot supply an unrelated byte allocation to this helper or retain a host borrow."},
  {"file":"Core/Data/Data.jet","function":"data_loader_render","proof":"The gate at data.jet:1729 only matches the compiler-private Dyn Number, TypedText and Bytes variants. Each payload is accessed after its matching discriminant at :1730, :1734 or :1738, then read through ordinary String/List operations into the caller's exclusively borrowed output; no unchecked memory, forged carrier or raw pointer is created. Other variants leave the gate for normal recursive rendering. Any typed Dyn input remains a valid enum; callers cannot select a mismatched native payload."},
  {"file":"Core/Data/Data.jet","function":"data_schema_value_type","proof":"Not a core.data export (Compiler/Prelude/Core.rows:69). Its #Unsafe block (Data.jet:3674-3677) only pattern-matches the compiler-private Dyn carriers .Number and .Bytes to name their schema type; it reads no memory, builds or mutates no carrier and returns a static String, so no caller can break those carriers' invariants through it. Every other Dyn shape is matched through the public variants (:3678-3688)."},
  {"file":"Core/Process/Process.jet","function":"cmd","proof":"The jet.runtime.process.spec_fields binding is layout transfer into ProcessSpec, not process execution (jet_process_spec_fields_raw in Compiler/JetRuntime/Source/ProcessRoutes.jet). process.jet:92 takes all fields from default_fields(:419-428): paired environment columns are both empty; optional cwd, stdin, timeout, resource limits, terminal and policy are accompanied by their actual presence flags at :95-104, with valid typed placeholders. The sole present numeric limit is 67108864. argv is a typed owned String list; even empty argv is deferred to checked spawn, not indexed here. No descriptor or memory address is supplied or returned, and callers cannot alter the hidden initialized field set."},
{"file":"Core/Net/Net.jet","function":"ip_addr","proof":"jet.runtime.net.ip_from_bytes expects exactly four or sixteen octets. net.jet:136 accepts only parse_ip_bytes success: parse_ipv4_bytes(:960-979) checks four decimal octets <=255, and the IPv6 parser(:982-1048) checks eight 16-bit words including compression before expanding to sixteen bytes. The exact owned list is lent at :138; callers cannot substitute a differently sized list after validation."},
{"file":"Core/Net/Net.jet","function":"socket_addr_parse","proof":"At net.jet:182-189 parsing produces exactly sixteen IPv6 bytes or four IPv4 bytes, with the IPv6 length checked at :183. parse_port(:846-856) bounds decimal port to 0..65535 and parse_scope(:1144-1154) bounds scope to 0..4294967295 before :193-194 lend the octets and IP to jet.runtime.net.ip_from_bytes/socket_from_parts. Flow is the constant zero. Callers cannot select uninitialized representation fields or overflow the U16/U32 transfer."},
{"file":"Core/HTTP/Client.jet","function":"__build_socket","proof":"Reserved __ name; it copies the resolver octets into a fresh owned list (Client.jet:653-654) and lends it to jet.runtime.net.ip_from_bytes, whose runtime refuses any length but 4 or 16 before allocating (JetRuntime HostNetAddress.jet:31-32), so a malformed address cannot overrun the native carrier. U16{port} stops with E3010 when the port does not fit (core-library.md:4172-4173), and jet_http_build_get already rejects ports outside 0..65535 (:590). It returns an owned SocketAddr; no pointer or borrow escapes."},
{"file":"Core/Jobs/Jobs.jet","function":"wait","proof":"The db_rt.job_sleep_ms leaf (jet_job_queue_sleep_ms in Compiler/JetRuntime/Source/RouteACore.jet) reads its signed milliseconds as an unsigned host delay. jobs.jet:386-387 reject negative/oversized timeout and :393 clamps the exact delay passed at :395 to 1..25, independently of wall-clock movement. No caller can reach the conversion with a negative or oversized delay; the leaf only sleeps and exports no memory."},
{"file":"Core/Jobs/Jobs.jet","function":"queue_publish_transition","proof":"jobs.jet:486 constructs owned JSON fields and :487 clamps negative timestamps before db_rt.job_publish_parts(:489). Its provider, jet_job_queue_publish_parts in Compiler/JetRuntime/Source/RouteACore.jet, reads only the timestamp: the native runtime installs no devtools event sink, so it builds no event and keeps none of the strings past the call. No native pointer, callback or mutable queue storage is transferred to a sink; caller-chosen observation text reaches no observer."},
{"file":"Core/Jobs/Jobs.jet","function":"queue_publish_status","proof":"jobs.jet:499-502 assemble owned status fields/entity and nonnegative timestamp, then db_rt.job_publish_parts(:504) calls jet_job_queue_publish_parts (Compiler/JetRuntime/Source/RouteACore.jet), which reads only the timestamp and keeps no argument, because the native runtime installs no devtools event sink. The leaf holds no reference into JobQueueStatus, so callers cannot make event storage outlive a borrowed source value."},
{"file":"Core/Testing/Testing.jet","function":"testing_owned_text","proof":"__bytes_into_text at testing.jet:376 requires valid UTF-8. The only callers are testing_unified_diff(:503) and testing_ascii_name(:517). Diff output appends complete String bytes or scalar-aligned prefixes chosen by testing_boundary(:362-366,423-424,450-451); marker fragments are ASCII. Name output(:508-515) appends only ASCII alphanumerics, hyphen or underscore. Each exact owned list is copied into a String with no mutation between construction and transfer; arbitrary caller bytes cannot reach this local helper."},
{"file":"Core/TUI/TUI.jet","function":"capability_env_bytes","proof":"tui_rt.cap_env_bytes at tui.jet:101 borrows a String name and returns an owned optional byte list. Its provider, jet_tui_cap_env_bytes in Compiler/JetRuntime/Source/RouteACore.jet, copies the host environment value's encoded bytes into a fresh [U8]; no borrowed environment storage is returned and source does not assume UTF-8 (capability_text uses checked String.from_bytes at :112). Arbitrary names cannot manufacture a native pointer or invalidate returned storage."},
  {"file":"Core/Encoding/CBOR.jet","function":"validate","proof":"The cbor.jet:95 gate only matches Dyn's private Number/TypedText variants to reject them(:97-98), and recursively validates initialized Array/Object payloads(:99-104). Discriminant matching precedes payload access; ordered Object storage is borrowed through object_entries while value remains live. No raw address, variant transmute or payload reference escapes in the error/unit result."},
  {"file":"Core/Encoding/CBOR.jet","function":"encode_value","proof":"The cbor.jet:157 gate grants access to private Dyn.Bytes only after its matching branch(:171); all byte reads iterate the owned list length(:173). Object entry views are taken only in the Object branch(:179-180) and retain the value borrow throughout bounded index ordering. encode(:111) validates the tree first, rejecting internal Number/TypedText. The caller's exclusively borrowed output receives copied bytes, never native payload references."},
  {"file":"Core/Encoding/CBORStream.jet","function":"retain_key","proof":"__bytes_into_text at cbor_stream.jet:208 copies stored, which :205 fills with exactly text.count_bytes() bytes obtained through bounds-checked stream.byte_at from a valid String. It neither truncates a scalar nor edits its encoding. Only that exact copy becomes the retained key; arbitrary wire bytes cannot reach this transfer."},
  {"file":"Core/Encoding/CBORStream.jet","function":"next_inner","proof":"For a CBOR text item cbor_stream.jet:303 obtains the owned payload, :306 strictly validates that exact list's UTF-8 and returns Syntax on failure, then :308 immediately copies it through __bytes_into_text. No mutation intervenes, and binary items(:304) never use the text transfer. Host/wire callers cannot bypass the validator with malformed payload bytes."},
  {"file":"Core/Encoding/Eetf.jet","function":"term","proof":"A method of the private TermWriter (Eetf.jet:521), which is not among core.encoding.eetf's exports (Compiler/Prelude/Core.rows:103), and depth-bounded (:548). Its #Unsafe region (:549-603) only pattern-matches the compiler-private Dyn carriers .Number and .Bytes to encode them; every byte is written through the bounds-checked put, put_u32 and payload helpers after item() length limits, and object entries come from stream.object_entries, itself a recorded safe abstraction. No carrier is constructed or mutated and no memory is addressed."},
  {"file":"Core/DB/Query.jet","function":"query_text","proof":"csv.jet:315-316 enforce the bounded read's size/list limits and :317 validates sample.bytes with the strict shared UTF-8 validator. The gate at :318-319 immediately copies that same owned list through __bytes_into_text; failures return FieldError before conversion. A caller's arbitrary file contents cannot produce an invalid String or retain a native read-buffer borrow."},
  {"file":"Core/Encoding/CSV.jet","function":"finish_field","proof":"CSVReader.character(:725-744) validates lead width, all continuation bytes, overlong/surrogate/out-of-range cases before next_inner(:880-882) calls push. push(:798-874) appends each entire validated scalar or only ASCII quote/CRLF escapes. Consequently finish_field's __bytes_into_text(:769) copies only complete UTF-8 storage, then resets field(:771). Partial/invalid wire scalars fail without reaching this gate."},
  {"file":"Core/Encoding/CSV.jet","function":"__take_plain","proof":"The gate at Csv.jet:1040-1042 copies buffer[start..<end] into a String. The scan at :1031 advances end only while stops[byte] == 0, and stops (a priv field, built once by reader at :1141 and never written again) is 1 for every byte from 128, so each byte of the slice is ASCII and the slice is whole UTF-8. start..<end lies inside buffer: end < start + room <= buffer.len() (:1033)."},
  {"file":"Core/Encoding/JSON.jet","function":"append_events","proof":"json.jet:707-709 match each private Dyn.Number/TypedText/Bytes discriminant before projecting its initialized String/list into the corresponding typed DataEvent. Only owned enum payloads are returned; no mismatched variant access, pointer formation or borrowed backing view escapes. Public variants are recursively handled outside the gate(:712-735)."},
  {"file":"Core/Encoding/Stream.jet","function":"typed_number","proof":"The gate at stream.jet:33-34 constructs the compiler-private Number enum from a consuming typed String; it does not reinterpret memory. Its source caller json.jet:562 is in Parser.number after numeric grammar validation and checked String construction(:561). The owned lexeme is retained for typed decoding, never used as an address or unchecked index; consumers use normal checked numeric parsing. Callers cannot corrupt enum layout or retain the moved String's storage."},
  {"file":"Core/Encoding/Stream.jet","function":"read_string","proof":"stream.jet:294 validates the exact decoded byte list, returning Syntax and releasing tracked capacity on failure(:295-296). The __bytes_into_text gate(:299-300) immediately copies that same list without intervening mutation. Escaped or raw wire bytes therefore cannot bypass UTF-8 validation or expose a dangling parser buffer."},
  {"file":"Core/Encoding/Stream.jet","function":"number","proof":"Both gates discharge separate obligations: stream.jet rejects invalid JSON numeric grammar and invalid UTF-8 before transferring that exact byte list into a String. Only after those checks does number construct DataEvent.Number. The valid initialized lexeme moves into its matching carrier; no unchecked numeric payload reinterpretation or raw buffer reference reaches callers."},
  {"file":"Core/Encoding/Stream.jet","function":"fold_text","proof":"stream.jet:555 consumes a valid String into __text_into_bytes solely to measure allocation capacity. That byte list is not modified; :557 can fail before reconstruction, otherwise :559 immediately copies the unchanged UTF-8 list through __bytes_into_text. Budget checks affect retention, not validity; no caller receives the intermediate storage or can mutate it between conversions."},
  {"file":"Core/Encoding/Stream.jet","function":"fold","proof":"stream.jet:566 checks the private DataEvent.Number discriminant before moving its initialized String through fold_text(:567) into matching Dyn.Number(:568). fold_text preserves UTF-8 while accounting allocation ownership. No other event variant reaches Dyn.Number; recursion and ordinary event handling occur outside the gate and no native payload borrow escapes."},
  {"file":"Core/Encoding/Stream.jet","function":"ascii_text","proof":"Despite its formatter-oriented name, ascii_text admits no unchecked caller assumption: stream.jet:1402 runs strict __utf8_validate on the exact owned list and panics on invalid UTF-8. Only the succeeding path at :1404-1405 copies it through __bytes_into_text, with no intervening write. Malformed formatter output cannot create an invalid String."},
  {"file":"Core/Encoding/Stream.jet","function":"jsonl_tree_size","proof":"The gate at stream.jet:1648-1653 runs only in the fallback branch, after every public variant was sized (:1620-1644). It tests the private Dyn.Bytes discriminant without binding its payload (`.Bytes(_)`) and only chooses the error reason and kind; the branch always returns Err (:1654-1656). No payload, pointer or backing view is read or escapes."},
  {"file":"Core/Encoding/Stream.jet","function":"write_tree","proof":"Stream.jet is the Core-internal __core_encoding_stream package, whose reserved name keeps it out of user imports. The two #Unsafe regions (Stream.jet:1722-1724, :1727-1729) build the private DataEvent.Number and DataEvent.Bytes carriers from the payload of the Dyn .Number or .Bytes just matched, which was validated when that Dyn was built, and pass it on unchanged; nothing is read from or written to raw memory."},
  {"file":"Core/Encoding/Stream.jet","function":"plain_quoted","proof":"The gate at Stream.jet:1675-1677 copies bytes[open + 1..<at] into a String. The loop at :1672-1681 reaches it only at the first quote after open, and every earlier byte passed :1679 (no backslash, 32..126), so the slice is printable ASCII and whole UTF-8; open is a checked index (:1670) and at < bytes.len()."},
  {"file":"Core/Encoding/XMLEngine.jet","function":"byte_text","proof":"__bytes_into_text at xml_engine.jet:174 receives a copy of source[start..<end]. Every local caller slices bytes of an existing String (DOCTYPE/entity/declaration helpers) or Scanner.source, whose sole construction path parse_document_with(:667-669) takes String.bytes(). Boundaries are zero/end or offsets adjacent to ASCII XML delimiters, quotes and whitespace, which cannot lie inside a UTF-8 continuation sequence. Checked list accesses(:172) prevent out-of-storage copies; the exact copied scalar-aligned allocation becomes the String with no intervening mutation or escaping borrow."},
  {"file":"Core/Encoding/XMLEngine.jet","function":"normalize_attribute_text","proof":"xml_engine.jet:2204 starts with bytes of a valid String. The in-place loop(:2207-2215) replaces only ASCII CR/LF/tab with ASCII space and removes the ASCII LF following CR; all non-ASCII bytes keep their order and membership. write never exceeds read, and :2217 truncates only the finished compacted sequence. Thus __bytes_into_text(:2219) copies valid complete UTF-8 for every caller text, not an assumed-valid wire allocation."},
  {"file":"Core/Encoding/YAML.jet","function":"yaml_leaf","proof":"yaml.jet:320 grants private carrier matching. Number/TypedText explicitly panic(:326); Bytes are read only after their matching discriminant over 0..<bytes.len()(:328-333). Object payload views are obtained only in the Object branch(:344-347), retaining the owner; arrays recurse on typed values. The caller receives an owned String and cannot request a mismatched payload or retain native storage references."},
  {"file": "Core/Sys/Sys.jet", "function": "getpgid", "proof": "A read-only POSIX query: it changes no process state, touches no memory the caller owns, and returns an Int or IOError."},
  {"file": "Core/Sys/Sys.jet", "function": "getsid", "proof": "A read-only POSIX query: it changes no process state, touches no memory the caller owns, and returns an Int or IOError."},
  {"file": "Core/Mem/Mem.jet", "function": "reserve", "proof": "A size of zero or less is an AllocError before the gate (Mem.jet:105). __region_reserve maps `bytes` of fresh private pages that no other owner can see, and a refusal answers 0, which is an AllocError too, so a Region never holds address 0. The Region alone keeps the address and length, with `mapped` set, and `close` unmaps them once at that length. A Block holds an address and a size, not a borrow: reading or writing its bytes takes an #Unsafe pointer whose caller vouches for the region."},
  {"file": "Core/Mem/Mem.jet", "function": "close", "proof": "Unmaps only a region that `reserve` mapped (`mapped` is false for `adopt`), at the address and length reserve recorded. `close` takes the Region (`^^self`), so the pages are unmapped once and no later call names them. A Block left over holds an address and a size, not a borrow; its bytes are reachable only through an #Unsafe pointer whose caller vouches that the region is still open."},
  {"file": "Core/Mem/Mem.jet", "function": "join", "proof": "The gate only consumes `next`, a #Linear Block, after the neighbor check (Mem.jet:177) has stopped with a panic unless `next` starts where this block ends. This block's size then grows over exactly `next`'s bytes, so those bytes keep one owner and one release. No memory is read or written."},
  {"file": "Core/Mem/Mem.jet", "function": "__allocator_handler", "proof": "A reserved `__` name: only the compiler's lowering of a `#Context(allocator: a)` block calls it, never user code. It takes the address of `allocator`, a place that block borrows for its whole extent. The closure follows that address only when the runtime calls it inside the block (JetRuntime Alloc.jet alloc_user_call), while the borrow keeps the allocator live, in place and borrowed by nothing else. Op 1 rebuilds exactly the Block that op 0 answered, at its address and size."},
  {"file": "Core/Mem/Mem.jet", "function": "release", "proof": "The method of __ContextAllocator, the stateless allocator behind `context.allocator`. `block` moves in (`^^Block`), and __context_give hands its address and size back to the allocator that served it; a user allocator's block keeps the size its `allocate` was asked for, since `resize` never changes one (its room is 0). The gate then only consumes that #Linear Block, so the bytes are released once and no copy of the block lives on. No memory is read or written."},
  {"file": "Core/Mem/Mem.jet", "function": "new", "proof": "RawTableBuf.new (Mem.jet:391) refuses a negative count and any size that would reach 2^62 before the gate (:392-398), so the offsets it computes cannot overflow. Inside the gate (:403-408) alloc_raw answers a fresh block of at least `size` bytes at the widest of H's and E's alignment (at least a word), or None, which returns None with `header` dropped normally. The header is written with __ptr_write_uninit into that fresh block's first bytes, which hold no value to drop and fit H, since the slots start at H's stride rounded up to E's alignment. The buffer alone holds the block (RawTableBuf is `priv` and `Close`, so it cannot be copied), and its close releases it once."},
  {"file": "Core/Mem/Mem.jet", "function": "close", "proof": "RawTableBuf's close (Mem.jet:448-455) takes the buffer (`^^self`), so it runs once. The header holds a value from `new` until here (`header` hands out only an #Unsafe pointer whose writer ends the old value first), so __ptr_drop_in_place ends it exactly once; the block came unchanged from alloc_raw in `new`, and free_raw releases it once. The slots are not touched: RawTableBuf is `priv` to Core, and every slot `put` fills is emptied by `take` or `drop_at`, each an #Unsafe method whose Core caller vouches that the slot holds a value, before the buffer closes."}
]
```
<!-- unsafe-abstractions:end -->
