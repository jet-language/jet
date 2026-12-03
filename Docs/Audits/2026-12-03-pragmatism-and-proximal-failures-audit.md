# Pragmatism and Proximal Failures Audit

- **Date:** 2026-12-03
- **Tree:** `dev` collect-all worktree at `2d37d470a83`
- **Scope:** language and sema, Core library, Jetpack/toolchain, runtime and codegen fault paths.
- **Method:** Read-only. Registry, spec and source were read in this session. Counts come from `awk` over the 2257 non-test `.jet` sources listed by `git ls-files`. No compiler was built and nothing was run, so every behavior claim below comes from reading code, not from executing it.

## Lens

Two things are non-negotiable:

1. Memory safety in safe Jet: no use-after-free (UAF), no out-of-bounds access (OOB), no leaks.
2. No silent data corruption, and no silent fallback that hides a real defect.

Everything else is judged on one question: does it produce a **loud failure close to the defect** without causing **alert fatigue**?

## How to read the tiers

The tier model is in `Compiler/JetFoundation/Source/Registry/Diagnostics.jet:3-13,458-477`. Verb gating is in `Compiler/JetDriver/Source/Driver/Verbs.jet:250-261`.

| Tier | Effect |
|---|---|
| Hard errors (`sema_error`) | Block every verb, including `jet run`, `jet dev` and `jet test`. |
| `.Tidy` lints | Fail `jet check` and `jet build`. Hidden in `jet run`, `jet dev` and `jet test`. |
| `.Error`-tier lints (the default lint tier) | Warnings printed by `jet check` and `jet build`. |
| `.Report` lints | Appear only in `jet lint`. |

Each diagnostic row also states `safety_class: .Soundness | .Opinion` with a `safety_reason`. That self-classification is used heavily below.

## Snippet syntax

Snippets use only registered forms from `Compiler/JetFoundation/Data/Syntax/Spellings.jet` and `Markers.jet`:

- Bindings: `name: v`, `^name: v`.
- Error handling: `!`, `!!`, `??`, `.drop("…")`.
- Markers and effects: `#Unsafe("…")`, `#Transact`, `-[…]>`.
- Loops: `loop x in xs {}`.
- Map slot with a starting value: `m[k, or: 0] += 1`.

---

## 1. Executive summary

Jet's memory-safety core is strong and should be kept:

- Ownership marks.
- Checked arithmetic: user `+ - *` trap. `IR_OVERFLOW_TRAP` is the user-arithmetic default; `IR_OVERFLOW_WRAP` is used only on compiler-generated index walks (for example `Compiler/JetIR/Source/BuildExpr.jet:2212`).
- Bounds-checked indexing.
- Strong-cycle refusal.
- Arena escape rules.
- Explicit `.drop("reason")`.

The audit found **two systemic problems that point in opposite directions**.

### Problem 1: the stdlib and runtime swallow failures silently where they should be loud (Category B)

**Core and the toolchain substitute plausible values:**

- `String.from_bytes(...) !! ""` appears **592 times** in non-test source.
- `X.parse(...) !! 0` or `!! 0.0` appears **46 times**.
- The spec itself teaches this pattern in its examples.

**The runtime discards I/O failures that cause real data loss:**

- `print` write failures and the exit-time stdout flush are discarded (`Compiler/JetRuntime/Source/Host.jet:306-314,370`). SIGPIPE is ignored, so `prog | head` gets no signal.
- A `FileWriter` that leaves scope discards its final flush and close errors (`Compiler/JetRuntime/Source/HostFiles.jet:402,408`). For example, a full disk loses the data silently.

**Security-adjacent paths fail silently:**

- The secrets audit log is "Every failure is silent". It writes to a shared `/tmp/.jet/secrets-audit` with mode 0777 for directories, 0666 for the file, and no `O_NOFOLLOW` (`Compiler/JetRuntime/Source/VaultGet.jet:318-366`).
- `Secret` page guarding is best-effort and silent.

### Problem 2: the language is loud where it should be quiet (Categories A and C)

**Over-strict refusals:**

- The registry self-labels **126 hard errors as `safety_class: .Opinion`**: the program "would run safely". Every one of them blocks `jet run`, `jet dev` and `jet test`.
- Examples:
  - E0514: a `^` binding nothing writes. This breaks a run as soon as you comment out a write while debugging.
  - E0357 and E0358: casing and acronym casing.
  - E0164: `xs[i] += 1` is refused even on plain lists. The tree works around it with **388** hand-expanded `x[i] = x[i] op …` sites.
- Jet already has the right tier for these checks: `.Tidy` fails check, build and CI but never blocks a run.

**Noise:**

- L0502 fires on every float `==`, and its suggested fix is wrong at scale.
- L2401 is a printed warning whose own text says "No action required".
- Owner decision IDs (`(S8)`, `(S32)`, `(S61 labels)`, `(U4)` … `(U29)`) leak into user-facing diagnostic text.
- The effect notice prints on *every* run whenever stdin is not a TTY.

### Problem 3: `#Unsafe` is overloaded

`#Unsafe` gates memory-unsafe operations, and also crypto hazmat (E0510), `SQL.raw` and raw DSL construction (E0387). This dilutes the memory audit signal, and a `deny: [Unsafe]` memory policy also blocks unrelated APIs.

### Estimated payoff

The single highest-leverage change set is:

1. Make Core's decode and parse fallbacks loud. Add an infallible-or-panic constructor and sweep the 592 + 46 sites.
2. Make stdout and file-writer loss loud at exit.
3. Move `.Opinion` hard errors that have mechanical fixes to the `.Tidy` tier.

Together, these remove most silent-corruption risk and most "blocked from running by style" friction without weakening any soundness check.

---

## 2. Top 10 Pareto findings

Ranked by real-world author impact × severity.

| # | Finding | Cat. | Primary citation | Verdict |
|---|---|---|---|---|
| 1 | 592× `String.from_bytes(...) !! ""` and 46× `.parse(...) !! 0` in Core and the toolchain; the spec models the pattern | B | `Core/Browser/Browser.jet:1638`, `Core/DB/DB.jet:2151`, `Core/Encoding/Stream.jet:1034`, `Docs/Spec/spec.md:3817` | [Fix Now / Quick Win] |
| 2 | `print` and exit-time stdout flush failures are discarded; SIGPIPE is ignored, so stdout EPIPE is never surfaced | B | `Compiler/JetRuntime/Source/Host.jet:306-314,370`; `Host.jet:43-49` | [Fix Now / Quick Win] |
| 3 | `FileWriter` scope exit drops the final flush and close error, so data is lost silently | B | `Compiler/JetRuntime/Source/HostFiles.jet:399-409`; `Core/Files/Files.jet:655-660` | [Design Ballot Needed] |
| 4 | 126 hard errors are self-classified `.Opinion` but still block `jet run`, `jet dev` and `jet test` | A | `Compiler/Prelude/Diagnostics.jet` rows; e.g. `:5932`, `:4426`, `:4451` | [Design Ballot Needed] |
| 5 | E0164 refuses `xs[i] += 1` even on lists; 388 manual expansions in the tree | A | `Compiler/JetSema/Source/Sema/Statements/Assignments.jet:1508-1517` | [Design Ballot Needed] |
| 6 | Secrets audit: silent on failure, skipped on control characters, shared `/tmp` path with 0777/0666 modes and no `O_NOFOLLOW` (symlink-append risk) | B | `Compiler/JetRuntime/Source/VaultGet.jet:318-366` | [Fix Now / Quick Win] |
| 7 | Statement-form `!! {}` drops a failure silently (L0539 is off by default), while `.drop` requires a reason | B | `Docs/Spec/spec.md:2330-2340`; `Compiler/Prelude/Diagnostics.jet:6801-6825` | [Design Ballot Needed] |
| 8 | `#Unsafe` gates crypto hazmat, `SQL.raw` and DSL `.raw`, diluting the memory-safety audit and `deny: [Unsafe]` | A | `Compiler/JetSema/Source/Sema/Calls/Core.jet:253,257`; `Calls/Checking.jet:1479`; `Expressions/Constructors.jet:2508`; `Docs/Spec/spec.md:3709-3713` | [Design Ballot Needed] |
| 9 | L0502 float `==` lint fires on every float equality, including `x == 0.0` sentinels; its suggested fix is wrong at scale | C | `Compiler/JetSema/Source/Sema/Expressions/Operators.jet:540-543` | [Fix Now / Quick Win] |
| 10 | SQL purge grant: any comment that *contains* `@purge` (case-insensitive) silences the missing-`WHERE` guard; it is also a second mechanism alongside `.allow_purge(reason)` | B/C | `Core/DB/Syntax/SQL.jet:1073-1114`; `Docs/Spec/spec.md:3704-3708` | [Design Ballot Needed] |

Next five, just below the cut:

- `#Transact` rollback-hook failure lets the program continue (B).
- `byte_slice` replaces split scalars with U+FFFD silently (B).
- `Secret` mlock/madvise is best-effort, silent, and never unlocked (B).
- Decision-ID jargon in diagnostics (C).
- The effect notice repeats in non-TTY runs (C).

---

## 3. Category A: over-pure or anti-pragmatic restrictions

### A1. 126 `.Opinion` hard errors block `jet run`, `jet dev` and `jet test` — [Design Ballot Needed] (Top-10 #4)

**Evidence**

- An `awk` census of `safety_class:` in `Compiler/Prelude/Diagnostics.jet` gives **759 `.Soundness` and 127 `.Opinion`** rows.
- Of those, 126 are hard-error rows. In every one, the `safety_reason` text itself says the program "would run safely".
- At least 24 of the 126 rows declare a structured source edit. E0514's Safe edit is attached at the emission site, so that count is a lower bound.

Representative rows:

| Code | Row | `safety_reason` / effect |
|---|---|---|
| E0514 MutableNeverReassigned | `:5929-5948` | "runs exactly like a `:` name". Emitted as `sema_error` at `Compiler/JetSema/Source/Sema/Ownership/Checks.jet:3301-3315`, comment "Any checked write counts, whether or not it can run". |
| E0357 CasingMismatch | `:4423-4443` | "Casing changes no behavior". |
| E0358 AcronymCasing | `:4445-4467` | Applies the closed lexicon in `Compiler/JetFoundation/Data/Syntax/Acronyms.jet:11-…` to user code, so `DbPool` must become `DBPool` and `CiRunner` must become `CIRunner`. |
| E0082 MixedLogicWithoutParentheses | `:422` | Refuses `a && b \|\| c`. |
| E0164 CompoundAssignToIndex | `:1890-1911` | See A2. |
| E0919 InlineAlwaysTooLarge | `:12475-12494` | See A4. |
| E0118 NameAlreadyTaken (no shadowing) | `:1178-1196` | See A6. |

**Snippet**

```jet
main: fn() {
    ^total: 0
    loop x in [Int]{1, 2, 3} {
        // total += x      // commented out while bisecting a bug
        print(x)
    }
    print(total)
}
```

Today this is E0514 and the program does not run. The author has to edit a second line (`^total` becomes `total`) just to debug, then put it back.

**Why it is a problem**

- These checks are style and intent checks, not safety checks.
- Blocking the *run* loop on them is the "alert fatigue" failure mode the lens rejects: authors learn to fight the compiler instead of reading it.
- Jet already built the right tool: `.Tidy` lints fail `jet check`, `jet build` and CI, so the codebase still converges on one canonical form, but `jet run`, `jet dev` and `jet test` proceed.

**Pragmatic fix**

1. Add one rule: an `.Opinion`-class row whose fix is a mechanical Safe edit is emitted at `.Tidy` severity, not as a hard error.
2. Start with E0514, E0357, E0358 and E0082. `jet fix` and `jet fmt` already apply their edits.
3. Keep as hard errors the `.Opinion` rows that catch likely logic bugs. Examples: E0117 and E0508 (duplicate map key), E0365 (duplicate arm), E0402 (fallible call ignored), E0601 (no tests found).
4. Keep as hard errors the rows that are supply-chain or reproducibility gates: E1202, E1217, E1218, E2601, E2605.

This is a tier move with a single source of truth (the row), not a new mechanism. It needs a ballot because it changes when user builds stop.

### A2. E0164 refuses compound assignment through any index, including lists — [Design Ballot Needed] (Top-10 #5)

**Evidence**

- `Compiler/JetSema/Source/Sema/Statements/Assignments.jet:1508-1517` refuses `op=` on *every* `.Index` target unless the slot is the map form `m[k, or: start]`.
- The row's own reason is about maps only (`Compiler/Prelude/Diagnostics.jet:1896`): "A missing key would stop with a defined panic".
- The tree's own workaround: **388** non-test lines of the form `x[i] = x[i] op …`. Examples:
  - `Core/Encoding/Zlib.jet:612,635,647`
  - `Core/Crypto/MD.jet:697-701`
  - `Core/Compress/Zstd.jet:405,468,522`
  - `Core/Math/Math.jet:6318`
  - `Core/DB/Engine/Btree.jet:3915-3922`

**Snippet**

```jet
^counts: [Int]{0, 0, 0}
loop b in bytes {
    counts[b % 3] += 1                         // E0164 today
    counts[b % 3] = counts[b % 3] + 1          // accepted; identical semantics
}
```

**Why it is a problem**

- For a list, the expanded form reads and writes the same bounds-checked slot and panics at the same place.
- The refusal adds no safety. It doubles the index expression, so a typo like `counts[a] = counts[b] + 1` becomes possible. That is *less* proximal, not more.
- For maps, the expanded `m[k] = m[k] + 1` is accepted and panics on a missing key in exactly the way `+=` would. So the rule does not stop the hazard it names; it only forces a longer spelling.

**Pragmatic fix**

- Allow `op=` on list, fixed-list and `IndexMut` targets.
- For maps, either:
  - allow it too (the missing-key panic is already a loud, proximal stop), or
  - keep E0164 only for `Map` targets, where `m[k, or: 0] += 1` (row `Compiler/Prelude/Diagnostics.jet:1899`; spec 2968 restates the E0164 rule) is a genuinely better spelling.
- Then sweep the 388 sites with throwaway tooling.

### A3. `#Unsafe` gates non-memory hazmat — [Design Ballot Needed] (Top-10 #8)

**Evidence**

- `Compiler/JetSema/Source/Sema/Calls/Core.jet:253` emits E0510: "`core.crypto.expert.*` requires an audited `#Unsafe` region". Line 257 does the same for vault key import.
- `Compiler/JetSema/Source/Sema/Calls/Checking.jet:1479` special-cases the module by string prefix: `callee.starts_with("core.crypto.expert.")`.
- `Compiler/JetSema/Source/Sema/Expressions/Constructors.jet:2508`: E0387, `Type.raw(text)` needs `#Unsafe`.
- `Docs/Spec/spec.md:3709-3713`: `SQL.raw(text, reason)` needs `#Unsafe`.
- `Core/Crypto/Expert.jet:259-325`: these functions are memory-safe Jet. They validate lengths and return `CryptoError!`.
- `Docs/Spec/spec.md:3689`: `Unsafe` is the deny-only right for "reaching `#Unsafe` code outside Core".

**Snippet**

```jet
verify_webhook: fn(public: [U8], body: [U8], sig: [U8]) -> Bool CryptoError! {
    #Unsafe("crypto expert: provider sends raw Ed25519 bytes") {
        return expert.ed25519_verify_strict(public, body, sig)!
    }
}
```

This marks the function as reaching `Unsafe`. A package that writes `deny: [Unsafe]` to forbid raw memory now cannot verify a webhook, run one raw SQL statement or build a raw DSL value.

**Why it is a problem**

- `#Unsafe` should mean "the compiler can no longer prove I1". Using it for hazmat that is perfectly memory-safe makes `jet audit` counts and `deny: [Unsafe]` mean two things.
- It also violates the I8 pairwise-orthogonality spirit: sema hard-codes Core module names (`Checking.jet:1479`).
- A typed safe door exists for Ed25519 (`Core/Crypto/Crypto.jet:238` `VerifyKey.from_bytes`, `:633` `verify`), so the gate adds friction for the expert path without protecting memory.

**Pragmatic fix**

1. Introduce one audited-gate kind for semantic hazmat, as a separate deny-only right on the existing `POLICY_RULES` ladder (`Compiler/JetFoundation/Source/Policy/Policy.jet:203-228`).
2. Keep the same mandatory reason sentence.
3. Declare the hazmat on the Core functions with a marker rather than through sema string prefixes.

This is a 1-in/1-out: crypto, SQL and DSL leave `#Unsafe`. It needs a ballot because it adds surface.

### A4. E0919 refuses an expert's explicit `#Inline(Always)` above 40 statements — [Design Ballot Needed]

**Evidence**

- `Compiler/JetSema/Source/Sema/MarkerRules.jet:2382`: `SEMA_INLINE_ALWAYS_MAX_STMTS: 40`.
- `MarkerRules.jet:2732` emits the hard error.
- Row `Compiler/Prelude/Diagnostics.jet:12475-12494` is `.Opinion`: "Inlining the larger body would run safely".

**Snippet**

```jet
#Inline(Always)
mix_round: fn(^state: [U32], block: [U32]) {
    // 48 straight-line quarter-round statements: E0919
}
```

**Why it is a problem**

- The marker is already the explicit expert opt-in.
- A fixed statement count is a poor proxy for code size: 40 one-op statements are smaller than 5 calls to generic builders.
- Hot crypto and SIMD kernels are exactly where the marker is used.

**Pragmatic fix**

Measure lowered size, not statements. Report the growth as a `jet inspect` or `.Report` advisory, and keep hard refusals only for the soundness-adjacent cases:

- recursion (E0919's siblings),
- taking an address,
- foreign bodies.

### A5. E0518 `^` parameter never written — [Track for G4/G5]

**Evidence**

- `Compiler/JetSema/Source/Sema/Ownership/Checks.jet:3325-3337` already emits it with `severity = DIAGNOSTIC_LINT`.
- It exempts trait methods, functions used as values (`:3344-3373`) and `_`-prefixed names.

**Snippet**

```jet
reset: fn(^cache: Cache) { }    // stub during development: E0518 lint
```

**Why it is a problem**

This finding is reduced from the earlier hypothesis: the check is already a lint, and the main false-positive classes are exempt. What remains is that a lint carries an `E` code.

**Pragmatic fix**

Re-code it as an `L` lint when the lint/E-code cleanup in C6 runs.

### A6. No shadowing (E0118) — [Track for G4/G5]

**Evidence**

`Compiler/Prelude/Diagnostics.jet:1178-1196`, `.Opinion`: "A second binding could shadow the first and run safely".

**Snippet**

```jet
port: args.get("port") ?? "8080"
port: Int.parse(port)!          // E0118: must invent `port_text` / `port_n`
```

**Why it is a problem**

- The parse-then-rebind idiom forces throwaway names. Rust's experience is that same-type-change shadowing is a net readability win.
- Unrestricted shadowing does hide bugs, so this is a genuine trade-off, not a clear defect.

**Pragmatic fix**

Consider allowing re-binding only when the type changes, in the same block, and with the old binding consumed. Ballot only if user feedback shows friction; low priority.

### A7. L0101 `unused_local_binding` is `.Tidy` — [Track for G4/G5]

**Evidence**

- Row `Compiler/Prelude/Diagnostics.jet:2396`.
- It fails `jet build` and `jet check` but not run, dev or test (`Compiler/JetDriver/Source/Driver/Verbs.jet:250-261`).

**Snippet**

```jet
main: fn() {
    debug_copy: load()      // unused while debugging: run is fine, build fails
    print("ok")
}
```

**Why it is a problem**

It is Go-like strictness at build time. It is acceptable because run and dev are unaffected; listed here only for calibration.

**Pragmatic fix**

Keep it. This is the tier model A1 proposes for the `.Opinion` errors.

### A8. Path and import escape rules — [Track for G4/G5]

**Evidence**

- E0602 `UsePathEscapesProject` (`Compiler/Prelude/Diagnostics.jet:6914-6931`).
- E1223 `PathDependencyEscape` (`:15830-15848`, "unless the root package declares the same directory").

**Snippet**

```jet
use "../shared/util.jet"     // E0602 from a script outside a project tree
```

**Why it is a problem**

There is mild friction for loose scripts next to a shared folder.

**Pragmatic fix**

Keep both. They are reproducibility and supply-chain boundaries, and the root-package escape hatch exists. Only document the workspace route in E0602's fix text.

---

## 4. Category B: silent fallbacks, coercions and hidden failures

### B1. Core substitutes `""` and `0` for decode and parse failures (592 + 46 sites) — [Fix Now / Quick Win] (Top-10 #1)

**Evidence: text decode**

An `awk` count finds 592 non-test occurrences of `String.from_bytes(...) !! ""`. Examples:

- `Core/Args/Args.jet:41,747`
- `Core/Browser/Browser.jet:1638,2287` (`json.to_string_pretty(document) !! ""`)
- `Core/DB/DB.jet:864,1071,1148,1344`
- `Core/Crypto/Bignum.jet:976`
- `Core/Crypto/OID.jet:602`
- `Core/Crypto/UUID.jet:111`
- `Core/Crypto/PEM.jet:461`
- `Core/DB/Engine/AST.jet:742`
- `Core/Encoding/Stream.jet:1056,1062,1073`

**Evidence: number parse**

There are 46 `.parse(...) !! 0` / `!! 0.0` sites. The worst ones:

| Site | What happens on failure |
|---|---|
| `Core/DB/DB.jet:2151` | `values.push(.Int(Int.parse(col.source_value) !! 0))` writes a fabricated `0` into a row. |
| `Core/DB/DB.jet:3139` | A failed job `UPDATE` becomes `changed: … !! 0`, indistinguishable from "no rows matched". |
| `Core/Encoding/Stream.jet:1034` (also 1151) | JCS canonical JSON (a signing input) computes its exponent as `Int.parse(String.from_bytes(exponent_bytes) !! "0") !! 0`. Any format drift in `jcs_shortest` silently produces a wrong canonical number. |
| `Core/Sys/Sys.jet:1063` | `Float.parse(fields[0]) !! 0.0` reports a fake load average. |
| `Core/Time/Time.jet:3310` | nanos fallback. |
| `Core/Args/Args.jet:609,1071,1073,1075` | Re-parse after `is_int`/`is_float`/`is_bool` validation (`:750-761,1032-1043`). The fallback is dead code that would hide a future validation bug. |

The same fallback also appears in toolchain code:

- `Compiler/JetSema/Source/Sema/Calls/Direct.jet:765`
- `Compiler/JetFoundation/Source/CoreDeclarations/Declarations.jet:434`
- `Compiler/JetFoundation/Source/Registry/TestSettings.jet:424`
- `Compiler/Toolchain/RuntimePack.jet:1050`
- `Compiler/JetBackend/Source/Image/StaticLink.jet:2268`
- `Jetpack/Store/Source/Cache/CacheEndpoints.jet:363`

The pattern is also *taught*:

- `Docs/Spec/spec.md:3817` (`files.read("assets/logo.txt") !! ""`), `:3982`, `:4039`.
- `Compiler/Prelude/Diagnostics.jet:21881` (`Int.parse(<>) !! 0`).

**Snippet**

```jet
// today (Core/DB/DB.jet:2151 shape)
values.push(.Int(Int.parse(col.source_value) !! 0))

// loud and proximal
values.push(.Int(Int.parse(col.source_value) !! panic("column {col.name}: not an Int: {err}")))
```

**Why it is a problem**

- When the input is "known good", a failure means a Jet bug. A fabricated `""` or `0` turns that bug into silent data corruption that surfaces far away: wrong DB rows, an empty rendered document, wrong signatures.
- The loud form already exists in Core: `Core/Encoding/Stream.jet:1100` (`!! panic("ASCII float candidate")`) and `Core/Net/SSL/TLS.jet:2993`.

**Pragmatic fix**

1. Add one Core constructor for bytes the caller knows are UTF-8, which stops with a coded panic naming the call site. Alternatively, make the internal builders return `String` directly.
2. Sweep the 592 + 46 sites. Classify each one:
   - known-good → panic;
   - user input → propagate with `!`;
   - genuinely optional → keep the fallback, with a comment.
3. Fix the spec examples at 3817, 3982, 4039 and Diagnostics `:21881`.
4. Optionally add a `.Report` lint for `!! <literal>` where the literal is the type's zero value.

Note that `Core/Web/Web.jet:1105` is the *good* pattern: a sentinel followed by a loud E2809 stop. `Core/Web/Web.jet:3003` (`Content-Length !! 0`) is unreachable because `Core/HTTP/Server.jet:2409-2412` already returns 400; clean it up in the sweep.

### B2. `print` and exit-time stdout flush failures are discarded; EPIPE never surfaces — [Fix Now / Quick Win] (Top-10 #2)

**Evidence**

| Location | What it does |
|---|---|
| `Compiler/JetRuntime/Source/Host.jet:363-371` | `jet_term_write_stdout_line` discards the failure: `^_: host_stdout_write(...)`. |
| `Host.jet:306-314` | `jet_rt_stdout_flush` (runtime fini) discards the final flush: `^_: host_stdout_flush_locked()`. |
| `Host.jet:262,274` | The stderr paths discard the pre-flush on purpose, which is reasonable. |
| `Host.jet:43-49` | SIGPIPE is ignored for program mains, so a closed reader produces EPIPE, which the line above discards. |
| `Docs/Spec/spec.md:707-718` | Defines the buffering but says nothing about write failure. |

**Snippet**

```jet
main: fn() {
    ^n: 0
    loop {
        print(n)
        n += 1
    }
}
```

`jet run gen.jet | head -3` prints 3 lines, then spins forever: each `print` hits EPIPE and the failure is discarded. With `jet run report.jet > /dev/full`, the program exits with status 0 and no output.

**Why it is a problem**

- This is silent data loss with a success exit status, in the most common I/O path.
- Go kills the process on stdout EPIPE. Python raises `BrokenPipeError`. C coreutils check `close_stdout` and exit non-zero.

**Pragmatic fix**

1. On EPIPE to stdout, exit the process quietly with the conventional status 141. Print no stack and no report, to avoid noise in pipelines.
2. On any other stdout write or final-flush failure, print one line on stderr (`error: stdout: No space left on device`) and force a non-zero exit status.

This keeps `print` infallible at the type level (no `!` ceremony) while being loud and proximal.

### B3. `FileWriter` scope exit swallows the last flush and close error — [Design Ballot Needed] (Top-10 #3)

**Evidence**

- `Core/Files/Files.jet:655-660`: `impl Close { close: fn(^^self) {} }`, with the comment "The runtime handle's drop flushes and closes the file after this close".
- `Compiler/JetRuntime/Source/HostFiles.jet:399-409`, in `jet_fd_drop_raw`:
  - `^_: fd_flush_locked(state)` at 402;
  - `^_: host_call(I64{3}, …)` (`close(2)`) at 408.
- `Core/Files/Files.jet:48`: "A writer's explicit `flush()` remains fallible", so only callers who remember to flush learn about failure.
- No lint or diagnostic covers an unflushed writer that leaves scope (grep for "unflushed" or "without flush" in Diagnostics and spec: no match).

**Snippet**

```jet
export: fn(rows: [Row]) -[FS.Write]> IOError! {
    ^out: files.create("report.csv")!
    loop row in rows { out.write_line(row.csv())! }
    // no out.flush()!: the last <=8 KiB buffer is flushed at scope exit;
    // ENOSPC/EDQUOT/EIO there is discarded and the function returns Ok
}
```

**Why it is a problem**

- This is the Rust `BufWriter` drop footgun, but worse: it is the *default* handle.
- The function returns `Ok`, and the file is silently truncated. On NFS, `close(2)` is where write errors are often reported.

**Pragmatic fix** (pick one by ballot)

- **(a)** A drop-time flush or close failure prints a coded runtime report to stderr and forces a non-zero exit status at process end. This is loud, has no new syntax and no `!` ceremony.
- **(b)** Make `close` fallible for writers (`close: fn(^^self) -> IOError!`) and add a `.Tidy` lint for a `FileWriter` that leaves scope with no `flush`, `fsync` or `close`.

(a) is the minimal pragmatic fix; (b) is the principled fix.

### B4. Secrets audit log: silent, shared `/tmp`, world-writable, follows symlinks — [Fix Now / Quick Win] (Top-10 #6)

**Evidence** (`Compiler/JetRuntime/Source/VaultGet.jet`)

| Lines | Problem |
|---|---|
| 330-332 | The comment says "Every failure is silent". |
| 334-336 | A name containing a control character skips the audit entirely. |
| 318-328 | The root is `JET_TEST_SCRATCH_DIR`, else `TMPDIR`, else `/tmp`, so the log lands in a directory shared across users. |
| 356 | Directories are created with mode `511` = 0777. |
| 362 | The file is opened with flags `1089` = `O_WRONLY\|O_CREAT\|O_APPEND` and mode `438` = 0666. There is **no `O_NOFOLLOW`**. |

**Snippet**

```jet
db_password: secrets.get("db_password")!    // appends "read output=db_password from=[…]" to /tmp/.jet/secrets-audit
```

**Why it is a problem**

- Another local user can pre-create `/tmp/.jet/secrets-audit` as a symlink to a file the victim owns, such as a shell rc file. Each secret read by the victim then *appends* to that file.
- The same user can also read which secrets were accessed.
- An audit trail that silently stops on errors, or on odd names, is not an audit trail.

**Pragmatic fix**

1. Put the log under `$XDG_STATE_HOME/jet/` with modes 0700 and 0600.
2. Open with `O_NOFOLLOW` (and `O_CLOEXEC`).
3. Escape control characters instead of skipping the entry.
4. On failure, print one stderr warning per process (not per read), so there is no fatigue.

### B5. Statement-form `!! {}` drops failures silently, while `.drop` demands a reason — [Design Ballot Needed] (Top-10 #7)

**Evidence**

- `Docs/Spec/spec.md:2330-2340`: "A statement recovery that goes on without reading `err` drops the failure without a word". L0539 `failure_dropped` is "allowed by default".
- Row `Compiler/Prelude/Diagnostics.jet:6801-6825` is `.Report` tier.
- By contrast, `.drop("reason")` requires a reason (spec 2454-2459; E0407 at Diagnostics `:5300`).

**Snippet**

```jet
save(state) !! {}                        // silent today
save(state).drop("best-effort cache")    // the spelled-out form Jet already has
```

**Why it is a problem**

- There are two spellings for "discard this failure". The short one is silent and needs no reason; the long one requires a reason. Authors will reach for `!! {}`.
- This also contradicts E0402's own reason (`:5174`): "so a failure is never lost without a trace".

**Pragmatic fix**

1. Make L0539 a `.Tidy` lint with its existing Safe edit, so `jet build` and CI catch it and `jet run` does not.
2. Better: rewrite to `.drop("…")` instead of `_: err`, so one mechanism remains (I8).

### B6. SQL purge grant via a substring match in any comment — [Design Ballot Needed] (Top-10 #10)

**Evidence**

- `Core/DB/Syntax/SQL.jet:1073-1114`, `sql_has_purge_comment`: any `--` or `/* */` comment whose lowercased text `.contains("@purge")` counts as a grant (`:1100,1107`).
- `Docs/Spec/spec.md:3704-3708` defines two mechanisms for the same intent: `.allow_purge(reason)` and `/* @purge */`.

**Snippet**

```jet
cleanup: SQL{DELETE FROM sessions -- TODO: never @purge here, add WHERE}
```

This counts as an explicit purge grant, so the missing-`WHERE` reminder is silenced.

**Why it is a problem**

- A comment changes semantics, and it matches loosely, so negated or explanatory text bypasses a data-destruction guard silently.
- The comment form carries no reason. `.allow_purge(reason)` does.

**Pragmatic fix**

1. Delete the comment form and keep `.allow_purge(reason)` (greenfield cutover; sweep in-tree uses).
2. If the comment form must stay, require an exact standalone token, `/* @purge: <reason> */`.

### B7. `#Transact` rollback-hook failure does not stop the program — [Design Ballot Needed]

**Evidence**

`Docs/Spec/spec.md:3078-3083`: a hook failure (panic, trap or its fixed 5 s deadline) "is never fatal … written to stderr … and the program goes on" when the rollback came from a propagated failure or an early exit.

**Snippet**

```jet
#Transact {
    on_rollback(fn() { ledger.unreserve(id)! })   // fails or times out
    charge(card)!                                  // fails -> rollback
}
// program continues with the reservation still held
```

**Why it is a problem**

- A failed compensating action leaves state half-rolled-back, which is exactly the inconsistency `#Transact` exists to prevent.
- A stderr line is easy to miss in services.
- The 5 s deadline is fixed and not configurable per hook.

**Pragmatic fix**

1. Escalate a failed rollback hook to the enclosing failure: return a composite error or make it a stop that callers can observe.
2. Let `on_rollback` take a deadline.

Leaving the transaction half-applied and continuing should require an explicit opt-out.

### B8. `byte_slice` replaces a split scalar with U+FFFD silently — [Design Ballot Needed]

**Evidence**

`Docs/Spec/spec.md:2889-2891`: `"hé".byte_slice(0..<2)` is `h` followed by U+FFFD.

**Snippet**

```jet
head: name.byte_slice(0..<64)    // truncating a DB column; last char silently becomes U+FFFD
```

**Why it is a problem**

- An off-by-one in byte arithmetic turns into visibly corrupted text that round-trips into storage. It is not a loud stop.
- `from_bytes_lossy` is the explicit lossy door; `byte_slice` makes lossiness implicit.

**Pragmatic fix**

1. Make `byte_slice` stop with a coded panic on a non-boundary offset, like OOB.
2. Add an explicit `byte_slice_floor` (or similar) that snaps to the previous scalar boundary for truncation use cases.

### B9. `Secret` page guard is best-effort, silent and never released — [Track for G4/G5]

**Evidence**

`Compiler/JetRuntime/Source/Secret.jet:291-303`:

- `madvise(MADV_DONTDUMP)` and `mlock` results are discarded (`^_:`).
- "The pages stay so after Close", so locked pages accumulate toward `RLIMIT_MEMLOCK`.

**Snippet**

```jet
loop i in 0..<100000 { key: Secret.from_bytes(random_bytes(32)) }
// early secrets are mlocked; once RLIMIT_MEMLOCK is reached, later ones silently are not
```

**Why it is a problem**

The guarantee degrades over the life of the process with no signal. The secrets most likely to be unguarded are those in long-running services.

**Pragmatic fix**

1. `munlock` on close.
2. On the first refused `mlock`, print one stderr warning per process.
3. Expose a `jet inspect` or runtime fact so security-conscious deployments can assert the guard.

### B10. Expert memory API conflates programmer bugs with runtime conditions — [Track for G4/G5]

**Evidence** (`Docs/Spec/spec.md`)

| Lines | Behavior |
|---|---|
| 4427-4428 | `mem.window` with `len < 0` gives an empty View. |
| 4387-4388 | `mem.list_append` returns `false` on failure. |
| 4395-4398 | `mem.alloc_raw` returns `None` for both bad alignment (a bug) and OOM. |

**Snippet**

```jet
view: mem.window(buf, start, end - start)   // end < start: empty view, no signal
```

**Why it is a problem**

A negative length or a non-power-of-two alignment is a programmer error. Folding it into "empty" or `None` hides the bug in exactly the tier where bugs are most costly.

**Pragmatic fix**

- Stop with a coded panic on negative length and on bad alignment.
- Keep `None`/`false` only for genuine resource exhaustion.

### B11. Smaller swallows worth fixing in the B1 sweep — [Fix Now / Quick Win]

- `Core/App/App.jet:4424` (`net.unix_wait(...) !! false`) and `:7337` (`waker.write(...) !! 0`): an event-loop wakeup failure looks like "nothing ready".
- `Core/App/Push.jet:570,598,618` (`response.text() !! ""`): a push-service error body is lost.
- `Core/Crypto/X509CRT.jet:284` and `Core/Crypto/X509CSR.jet:130` (`ext_type … !! 0`): an unparsed certificate extension type becomes 0. That is risky for critical-extension handling; it should reject.
- `Core/Sys/Sys.jet:1366`, `Core/Debug/Debug.jet:69`, `Jetpack/Integrations/Source/Foreign/C/ImportAssembly.jet:121`, `Jetpack/Provider/Batteries/game/game.jet:89`.
- **Acceptable as is:**
  - `Core/Auth/Auth.jet:256` (`ed25519_verify_strict(...) !! false`) fails closed.
  - `Compiler/JetRuntime/Source/ProcessExecutionReceipt.jet:336-346` best-effort receipt resolution is documented and diagnostic-only.

### B12. Unknown JSON fields are ignored by default — [Track for G4/G5]

**Evidence**

- `Core/Encoding/JSON.jet:1774-1775`: "default ignores them".
- `#Codable(unknown: .Deny)` opts in to strictness (`Core/Compiler/Lang.jet:47`; Diagnostics `:19131-19146`).

**Snippet**

```jet
Config: struct { timeout_s: Int{30} }
// {"timeout": 5} decodes to timeout_s == 30 with no signal
```

**Why it is a problem**

For wire protocols, the lenient default is right (Postel, serde and Go all agree). For *config files*, a typo silently becomes a default.

**Pragmatic fix**

Keep the lenient default for wire decode. Make config-loading entry points default to `.Deny`, or warn on unknown keys once per load.

---

## 5. Category C: alert fatigue and diagnostic/ceremony noise

### C1. L0502 `float_comparison` fires on every float `==` and `!=` — [Fix Now / Quick Win] (Top-10 #9)

**Evidence**

- `Compiler/JetSema/Source/Sema/Expressions/Operators.jet:540-543` fires whenever `lhs` is `Float` or `F32`, with no exemption for literals.
- The suggested fix is `(a - b).abs() < 1e-9`.
- Row `Compiler/Prelude/Diagnostics.jet:6151` is `.Error` tier, i.e. a printed warning.
- Core does exactly this itself: `Core/Encoding/Stream.jet:1008` (`value == (Float{0.0})`).

**Snippet**

```jet
if divisor == 0.0 { return Err(.DivideByZero) }   // correct code, warned
```

**Why it is a problem**

- Comparisons against an exact literal sentinel (`0.0`, `1.0`, `-1.0`) and `x != x` (NaN) are correct and common.
- The absolute-epsilon advice is wrong at large and small magnitudes, so the lint *teaches* a bug.
- High-volume false positives train authors to ignore all warnings.

**Pragmatic fix**

1. Exempt comparisons where either side is an exactly representable literal, and self-comparison.
2. Change the fix text to recommend a relative tolerance or `approx_eq`, if Core has one.
3. Consider moving the lint to `.Report`.

### C2. Advisory warnings that say "no action required" — [Fix Now / Quick Win]

**Evidence**

- L2401 `positional_bool_parameter`: row `Compiler/Prelude/Diagnostics.jet:19589-19604` says "No action required — this is advisory", yet the row is `.Error` tier (printed by check and build). It is emitted at `Compiler/JetSema/Source/Sema/FunctionHeaders.jet:152-170`.
- L2902 `cognitive_complexity`: row `:21391-21417`, emitted at `Compiler/JetCLI/Source/CLI/Lint.jet:288`.
- L2201 `undocumented_public_api`: row `:22219-22242`, emitted at `Compiler/JetCLI/Source/CLI/Host.jet:4334`.

**Snippet**

```jet
set_visible: fn(on: Bool) { }    // L2401 printed on every build of a public API
```

**Why it is a problem**

A warning whose own text says no action is needed is noise by definition.

**Pragmatic fix**

Move L2401, L2902 and L2201 to `.Report` (shown by `jet lint` only). Teams that want them can raise them with `policy.lints.deny` (E1293, Diagnostics `:17255`).

### C3. Decision IDs leak into user-facing diagnostic text — [Fix Now / Quick Win]

**Evidence**

- Row `meaning` strings in `Compiler/Prelude/Diagnostics.jet`:
  - `(U16)` at `:3180,16477`
  - `(U28)` at `:3205,17161`
  - `(U4)` at `:13305,13330,13354`
  - `(U12)` at `:13439,16547,16574`
  - `(U19)` at `:16429,16452`
  - `(U3)` at `:16522`
  - `(U14)` at `:16964,16990`
  - `(U20)` at `:17034`
  - `(U21)` at `:17060`
  - `(U23)` at `:17088`
  - `(U27)` at `:17138`
  - `(U29)` at `:17184`
- Sema message strings:
  - `(S32)` at `Compiler/JetSema/Source/Sema/Expressions/Control.jet:381,388`
  - `(S8)` at `Compiler/JetSema/Source/Sema/Expressions/ExpressionLints.jet:413,418`
  - `(S61 labels)` at `Compiler/JetSema/Source/Sema/FunctionHeaders.jet:168`

**Snippet**

```jet
greeting: name + "!"    // E0109 why: "there's one way to build text: interpolation (S8)"
```

**Why it is a problem**

- Users cannot resolve "S8" or "U28". It is jargon that makes the message look internal.
- AGENTS.md I7 forbids decision IDs in source, registries and comments.

**Pragmatic fix**

Strip the parenthesized IDs and refresh the affected UI snapshots. Add a guard that rejects `\([SU][0-9]+` in diagnostic strings.

### C4. The effect notice prints on every non-TTY run — [Fix Now / Quick Win]

**Evidence**

- `Compiler/JetCLI/Source/CLI/EffectNotice.jet:40`: `if notice_term.stdin().is_tty() && jet_cli_effect_store_seen(file, rights) { return None }`.
- `Docs/Spec/spec.md:3878-3879`.

**Snippet**

```jet
// cat urls.txt | jet run fetch.jet
// every invocation: "note: fetch.jet uses the network (-A hides this)" on stderr
```

**Why it is a problem**

- Shell loops, `xargs` and CI logs repeat an unchanged notice on every run.
- Gating on *stdin* is odd: stdin being a pipe says nothing about whether a human has already seen the notice.

**Pragmatic fix**

1. Use the effect-state store regardless of TTY. Fall back to printing only when the store cannot be written.
2. In CI, print once per job, for example keyed on the `CI` environment variable.

The "notice only on change" design (spec 3873) is good; apply it uniformly.

### C5. Inconsistent reason requirements across escape hatches — [Design Ballot Needed]

**Evidence**

- `#Unsafe` requires a reason: E3112, Diagnostics `:10093`.
- `.drop` requires a reason: E0407, `:5300`.
- `.allow_purge(reason)` requires a reason.
- `#Allow(Jet.Name, "why")` makes it optional, and L3103 `allow_reason` (`:10185`) then nags as a warning (spec 4306-4314).
- `!! {}` takes none (B5). `/* @purge */` takes none (B6).

**Snippet**

```jet
#Allow(Jet.PositionalBoolParameter)        // accepted, then warned (L3103)
legacy_toggle: fn(on: Bool) { }
```

**Why it is a problem**

There are two answers to the same question ("must an opt-out state why?"), plus a lint that patches over the gap.

**Pragmatic fix**

One rule: every opt-out of a check takes a reason string, enforced by the parser or sema, which deletes L3103. Alternatively, no opt-out requires one. The former matches the lens.

### C6. Lints registered with E codes — [Track for G4/G5]

**Evidence**

The lint census of `Compiler/Prelude/Diagnostics.jet` found lint rows registered with `E` codes: E2930, E2931, E2934, E2818. E0518 is a lint-severity emission (`Compiler/JetSema/Source/Sema/Ownership/Checks.jet:3334`).

**Snippet**

```jet
reset: fn(^cache: Cache) { }    // reports "E0518" at warning severity
```

**Why it is a problem**

Users and CI filters key on the `E` versus `L` prefix to decide what blocks.

**Pragmatic fix**

Re-code these as `L` rows during the I4 hygiene pass.

### C7. `safety_class` misclassification hides opinion behind "Soundness" — [Track for G4/G5]

**Evidence**

`Compiler/Prelude/Diagnostics.jet:928-932`: E0109 is `.Soundness` ("No rule defines the operator"), but its meaning includes "`+` on text", which is a language design choice. Spec and sema text: "there's one way to build text: interpolation".

**Snippet**

```jet
greeting: name + "!"    // E0109, classed .Soundness
```

**Why it is a problem**

The `.Opinion` census (A1) is only useful if the class is honest.

**Pragmatic fix**

Split text `+` into its own `.Opinion` row with a Safe `jet fix` edit to interpolation. It then becomes a candidate for the A1 Tidy move.

---

## 6. Category D: strict checks worth keeping

These checks earn their keep under the lens: each one either protects I1 or turns a silent hazard into a proximal, actionable stop, at low fatigue.

| Check | Citation | Why keep |
|---|---|---|
| Checked integer arithmetic by default | `Compiler/JetIR/Source/BuildExpr.jet:2212,2251` (`IR_OVERFLOW_TRAP`); wrapping/saturating opt-ins `Docs/Spec/spec.md:1465` | Overflow is a loud stop, not wraparound corruption. |
| No implicit narrowing | `Docs/Spec/spec.md:402-414` | Narrowing is `Target.from_int(value)` and fallible. Silent truncation is impossible. |
| E0228 call-site `^` write marks | `Compiler/Prelude/Diagnostics.jet:3053` | Mutation is visible in diffs. `jet fmt` writes them. |
| E0434 `!` propagation marks | `:5573`; spec 2317-2322 | Early exits are visible; Safe edit plus `jet fmt`. |
| E0402 fallible call ignored | `:5174` | The core no-silent-drop rule. |
| `.drop("reason")` and E0407 | `:5300` | Discarding is deliberate and documented. |
| E3112 `#Unsafe` reason | `:10093` | The audit sentence is the whole point of the gate. |
| E0209 no hidden clone on take | registry row E0209 | Cost and aliasing stay visible. |
| E0221 `Shared` strong-cycle refusal | registry row E0221 | Protects leak-freedom (I1). |
| E0631/E0632 arena view escape | registry rows | Prevents UAF (I1). |
| E0965 fixed-list index proven out of range | `:13084` | Moves a guaranteed runtime stop to compile time. |
| Map/`Slots` stop on a missing or foreign ID | `Docs/Spec/spec.md:3119-3130,3184-3192` | Proximal stop instead of a wrong-row read. |
| E0746 irreversible effects inside `#Transact` | registry row | Prevents unrecoverable partial commits. |
| E3401 `-[]>` functions can't touch mutable globals | registry row | Purity claims stay true. |
| Default-allow effects, notice only on change | `Docs/Spec/spec.md:3852-3911` | Already pragmatic; fix only C4's non-TTY gap. |
| Scoped FS/Net rows enforced by the runtime sandbox | `Docs/Spec/spec.md:3829-3848,3885-3886` | Real enforcement, not advisory. |
| Server Content-Length validation | `Core/HTTP/Server.jet:2399-2412` | Rejects malformed framing with 400, preventing request smuggling. |
| AllocError fallible family; abort by default | `Docs/Spec/spec.md:4457-4472` | Pragmatic default with an explicit expert path. |
| E2702 compile-time crypto bounds | `Compiler/JetSema/Source/Sema/Calls/Checking.jet:1463-1514` | Turns guaranteed runtime `CryptoError`s into check-time errors. |
| L0508 `discarded_pure_result` (`.Tidy`) | `Compiler/Prelude/Diagnostics.jet:6254` | Right tier: CI catches it, runs proceed. |
| E0117/E0508 duplicate map key; E0365 duplicate arm; E0601 no tests found | `:1165`, `:5798`, `:4610`, `:6898` | `.Opinion`, but each catches a likely logic bug or a false-green run; keep as errors. |
| Lock and SemVer gates E1202, E1217, E1218, E2601, E2605; E1223 path escape | `:15362`, `:15680`, `:15709`, `:19792`, `:19912`, `:15830` | Reproducibility and supply-chain integrity. |
| `core.event` explicit overflow and failure policies | `Core/Event/Event.jet:22-57,129-132` | No hidden default. Drops are reported via `DispatchState.DroppedNewest/DroppedOldest`. Capacity ≤ 0 is rejected before allocation. |
| `#Codable(unknown: .Deny)` available | `Core/Compiler/Lang.jet:47` | Strictness is one marker away (see B12 for config defaults). |
| `files.write`, `write_bytes`, `write_atomic` return `IOError!` | `Core/Files/Files.jet:1295,1302,1317` | Whole-file writes surface failure (contrast B3's streaming writer). |
| JetWasm/JetWeb decode and text front ends refuse unsupported forms with explicit errors | e.g. `Compiler/JetWasm/Source/Wasm/Decode.jet:447,537`; `Compiler/JetWasm/Source/Wasm/Text.jet:651` | No silent downgrade found on the web tier in this pass. |

---

## 7. Suggested batching

1. **Quick-win batch (no ballot):**
   - B1 sweep and the loud UTF-8 constructor.
   - B2 stdout EPIPE and exit-status handling.
   - B4 secrets-audit hardening.
   - B11.
   - C1 L0502 exemptions and fix text.
   - C2 tier moves.
   - C3 decision-ID strip plus a guard.
   - C4 notice gating.
   - Fix spec examples 3817, 3982, 4039 and Diagnostics `:21881`.
2. **One ballot covering the tier policy:** A1 (`.Opinion` + mechanical fix → `.Tidy`), A2 (E0164 for non-map targets), B5 (L0539 to `.Tidy` with `.drop` edit), C5 (uniform reason rule).
3. **Separate ballots:**
   - A3: hazmat gate split from `#Unsafe`.
   - B3: writer drop failure policy.
   - B6: delete `/* @purge */`.
   - B7: `#Transact` hook escalation.
   - B8: `byte_slice` boundary policy.
4. **Tracked:** A4–A8, B9, B10, B12, C6, C7.

## Limits of this audit

- Read-only. Nothing was compiled or executed, so runtime claims (B2 spin on EPIPE, B3 truncation) come from reading code paths, not from observed runs.
- Not audited in depth:
  - The `.Soundness` error rows (759).
  - Comptime restrictions.
  - Jetpack network and sandbox policy beyond rows L0205 and L0203.
- `Int.parse` acceptance of a leading `+` (relevant to B1's JCS site) was not verified. The finding stands on the latent-fallback shape alone.
