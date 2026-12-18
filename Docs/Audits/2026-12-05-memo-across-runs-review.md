# Design Review: `#Memo(across_runs)` (`#7023` / P26)

- **Date:** 2026-12-05
- **Card:** `#7023`, *`#Memo(across_runs)` persists results keyed on arguments
  and every input the function's effects read* (Proposal
  `2026-11-24-greenfield-language.md` Part 2, item P26, owner-approved
  2026-11-25)
- **Audited baseline:** the a0.0.47 candidate tree at `f73530c55ea`
- **Verdict:** **PASS, BUT DO NOT BUILD until ballots B1–B6 are ratified.**
  - P26 is sound and it removes real duplication.
  - As written, it contradicts the ratified `D-MEMO1=A`, which says
    `#Memo` takes only a function whose effect row is empty. It also uses
    a marker argument that has no D-row.
  - Every gap below is a card row (R1–R8) or a ballot (B1–B6).

---

## 1. Summary

P26 lets a function's results outlive the process. The cache key is:

- the arguments;
- every input the function's effects read, such as file contents,
  environment values and clock reads.

A changed input misses. In P26's words, the script "becomes its own build
system".

Most of the machinery already exists in the tree, in five places:

1. **In-run memo store.** `#Memo` keeps one in-memory store per function. The
   key is the argument tuple plus the context it can read.
   - Lowering: `Compiler/JetIR/Source/BuildMemo.jet`.
   - Runtime: `Compiler/JetRuntime/Source/Memo.jet`.
   - Spec: "Computed fields, tags, and applied rules", `spec.md:1569-1588`.
2. **Input recorder.** The record/replay runtime already logs, as typed
   events with their values, every input the program reads: clock reads,
   entropy, environment values, process arguments, and the bytes of file,
   pipe and socket reads (`Compiler/JetRuntime/Source/RecordReplay.jet:1-40`).
3. **Build read records.** A `build: fn` already writes each file and glob it
   reads into `.jet/lock` as a path and SHA-256. `jet build --locked` then
   refuses a build whose reads have drifted (`Reference/metaprogramming.md:335-339`).
4. **Bounded record store.** `.jet/records` already has an index, a byte
   budget (`JET_RECORD_BUDGET_BYTES`) and oldest-first eviction
   (`Compiler/JetCLI/Source/CLI/DevCapture.jet`).
5. **Job cache rule.** `#Job(cache: …)` already declares a ratified rule
   (`D-JOB-CACHE1=A`): `.Uncached`, `.Local` or `.Shared`.
   - Declared at `Compiler/Prelude/Markers.jet:257`.
   - Parsed into `JobMetadata.cache` (`Compiler/JetFoundation/Source/AST/Items.jet:822`, `:838-842`).
   - But it is only *printed* (`Compiler/JetCLI/Source/CLI/Jobs.jet:88-157`). No job is ever served from a cache.

P26 is therefore one consolidation:

- one store with two tiers (the in-run store in front, a persisted store
  behind);
- one input recorder, scoped to each memoized call;
- one read-record codec, shared with `.jet/lock`;
- one bounded-retention policy, shared with `.jet/records`.

The open design questions are six:

- the spelling;
- which effects may be inputs at all;
- whether the key covers code identity;
- how keys and results are serialized;
- where the store lives and how it is bounded;
- secrets.

## 2. Strongest existing solutions

| System | Source | Mechanism | Lesson for Jet |
|---|---|---|---|
| *Build Systems à la Carte* (Shake's verifying traces) | <https://www.microsoft.com/en-us/research/publication/build-systems-a-la-carte/>, <https://shakebuild.com/> | A trace records each dependency a task read with a hash of its value. A rebuild re-checks those hashes; any difference reruns the task. Dependencies are discovered while the task runs. | This is exactly the miss rule c2 asks for. A trace is a list of input events with digests, checked before reuse. Dynamic discovery fits Jet, because the solved effect row bounds what a body *can* read, and the recorder logs what it *did* read. |
| apenwarr `redo` | <https://redo.readthedocs.io/en/latest/> | A script declares each dependency as it reads it (`redo-ifchange`), and the next run reruns only when one of them changed. | This is the "script becomes its own build system" P26 cites. It also shows the risk: undeclared reads make results stale. Jet's effect rows close that hole, but only for reads that go through an effect. |
| joblib `Memory` | <https://joblib.readthedocs.io/en/stable/memory.html> | `@memory.cache` persists a function's results on disk. The key is the arguments *and a hash of the function's code*. It has `memory.clear()`, a chosen `location`, and `reduce_size(bytes_limit=…)`. | The key must include code identity (B3); otherwise editing the body serves stale results. The store also needs clear and size-bound operations (c3). |
| Salsa | <https://salsa-rs.github.io/salsa/> | Incremental queries carry revision-stamped inputs, and a red-green check re-validates their dependencies. | Validation should be cheap and bottom-up: check the inputs' digests before running anything. |
| Bazel action cache | <https://bazel.build/remote/caching> | An action's key is the digest of its command and all declared inputs. Outputs are stored by digest, and the cache is local or remote. | This maps onto `#Job(cache: .Local / .Shared)`. A shared tier needs content-addressed results and no secrets in the key (B6). |
| Python `functools.cache` | <https://docs.python.org/3/library/functools.html#functools.cache> | An in-process, argument-keyed cache. | This is Jet's current `#Memo` (D-MEMO1). It shows the stop line P26 crosses: in one process, purity is enough; across runs, the inputs must be recorded. |

## 3. Live inventory: where each fact or operation lives today

| # | Fact or operation | Lives at | Relation to P26 |
|---|---|---|---|
| 1 | `#Memo` marker and its fields | `Compiler/Prelude/Markers.jet:100-109` (`bound: MemoBound{.Default}`); `Core/Compiler/Lang.jet:123-127` (`MemoBound`) | Gains the across-runs field (B1). |
| 2 | Purity rule (E0938) | `Compiler/JetSema/Source/Sema/Effects/Checks.jet:2073-2086`, `:9043-9060`, `:9521` | P26 needs read effects allowed under across-runs (B2). As ratified, E0938 refuses them. |
| 3 | Key legality (E0939 not hashable, E0940 lazy `Iter`) | `Compiler/JetSema/Source/Sema/MarkerRules.jet:3041-3074` | Across runs, the key and result must also serialize (B4). |
| 4 | In-run store: layout, compare, copy, evict | `Compiler/JetIR/Source/BuildMemo.jet:1-247`; `Compiler/JetRuntime/Source/Memo.jet`; stats `Compiler/JetRuntime/Source/MemoStats.jet` | Becomes the front tier. The persisted tier is looked up on a front miss and written by `ir_memo_file`. |
| 5 | Context fields in the key | `BuildMemo.jet:56-84` (`effects.context`, `context_keys`) | `deadline` and `trace` change on every run, so across runs they would always miss (attack 4). |
| 6 | Memo stores cleared between tests | `BuildMemo.jet:146-161` (`IRTestMemoReset`); `spec.md:1587-1588` | The persisted tier must be isolated under `jet test` (R6). |
| 7 | Input events with values | `Compiler/JetRuntime/Source/RecordReplay.jet` (clock, entropy, env, args, file, pipe and socket reads) | The one recorder. A memo trace is the slice of input events from a memoized call's entry to its return. |
| 8 | Build read records (path + SHA-256, drift refused) | `.jet/lock` writer for `build: fn` reads (`Reference/metaprogramming.md:335-339`); `Compiler/JetDriver/Source/Driver/BuildAdapter.jet` | Same fact: a recorded read with a digest. One record type and codec. |
| 9 | Bounded, indexed on-disk store with oldest-first eviction | `.jet/records/index.jsonl`, `JET_RECORD_BUDGET_BYTES` (`Reference/environment.md`); `Compiler/JetCLI/Source/CLI/DevCapture.jet` | Same retention policy. One budgeted store implementation. |
| 10 | Cached-job rule (D-JOB-CACHE1=A) | `Markers.jet:257`; `Items.jet:822`, `:838-842`; `Compiler/JetFoundation/Source/CLISchema/Schema.jet:110`; printed only at `Jobs.jet:88-157` | A cached job is a memo across runs with no arguments. It is declared but never served (R7). |
| 11 | Effects that only read | `#Effect(access: .Reads)` metadata (`spec.md` "Effect provider traits"); `Core/Effects/Providers.jet` | The admission rule for inputs (B2) reads this field. Nothing is hardcoded. |
| 12 | Project cache root | `.jet/cache/` (gitignored by the project template, `Compiler/JetCLI/Source/CLI/Host.jet:4400`; used by `.jet/cache/api` and `.jet/cache/schema`) | The natural root for the store (B5). |
| 13 | Measured compiles | `jet budget` (`Compiler/JetCLI/Source/CLI/Budget.jet:147-215`) | The persisted tier must be off while a compile is measured (c3). |

## 4. Attacks

1. **"Every input the function's effects read" includes writes.** It must
   not. A hit skips the body, so a skipped `FS.Add`, `print`, `Net` send or
   `Exec` silently never happens.
   - Only effects whose `#Effect` access is `.Reads` can be inputs.
   - Any other effect in the row refuses the marker at check time. That
     needs a new registered code.
2. **Clock and entropy reads never repeat.** A recorded `Time` read or
   `Rand.Draw` differs on every run, so a function that reads one can never
   hit. Caching it is either useless or a lie. The honest options are:
   - refuse at check time, unless the function runs under an installed
     deterministic provider (`#Context(Clock: FixedClock{…})` discharges
     `Clock`, and the provider value joins the key);
   - accept a store that always misses (B2).
3. **Network reads can't be re-validated cheaply.** Checking a recorded
   response needs a fetch. Only a pinned `core.net.fetch(url, sha256:)`
   has a digest known ahead of time. Everything else must be refused or
   treated as never matching (B2).
4. **Context keys that change every run.** `deadline` and `trace`
   (`BuildMemo.jet:56-61`) are in today's key. Across runs they would
   always miss, so the persisted key must leave out the per-run fields
   (R2).
5. **Stale code.** P26 keys on arguments and inputs only. Edit the body,
   or any function it calls, and the old result is served. The key must
   include a digest of the checked code the function reaches. The compiler
   already builds per-body facts it could digest; there is a body codec in
   `Compiler/JetCodec/Source/BodyCodec.jet` (B3).
6. **Serialization.** The in-run store copies raw layouts. A persisted entry
   must survive a rebuild, so the key and result must serialize stably.
   - The existing route is `#Codable`.
   - A non-serializable argument or result needs a registered refusal, the
     across-runs counterpart of E0939 (B4).
   - A handle, a `Shared` cell or a channel can never be persisted.
7. **Secrets on disk.** The recorder logs environment *values*, and the
   result may hold a `#Secret`-tagged value.
   - Persisted traces must hold digests, never raw values.
   - A function whose arguments or result carry `#Secret` or `#PII` must be
     refused (B6).
   - A digest of a low-entropy secret can still be guessed by brute force.
     B6 has to weigh a keyed digest against no key at all.
8. **Concurrency and corruption.**
   - Two processes may file the same entry at once. Writes must go through
     a temporary file and an atomic rename.
   - A torn or foreign entry must read as a miss, never as a crash or a
     wrong value.
   - Entries are trusted data under the project's own `.jet/`. A shared
     tier (`#Job(cache: .Shared)`) needs content addressing plus the
     receipt and witness rules Jetpack's shared caches already follow
     (`D-JPK-CACHEAUTH1`), which is out of this card's scope (R7).
9. **Bounded root.** c3 says "bounded".
   - The store needs a byte budget that evicts oldest-first, like
     `.jet/records`, and must not grow without limit like `#Memo(bound:
     none)`.
   - The in-run `bound:` counts entries. The persisted bound should count
     bytes. These are two different units, and the two must not be
     conflated.
10. **Measured compiles and tests.**
    - A `#Memo(across_runs)` function called from `#run` would make
      compile-time cost depend on what is on disk. It must be off under
      `jet budget` and under the compiler-speed probes.
    - Under `jet test`, the in-run stores already clear between tests.
      The persisted tier must use the test's scratch root, or tests leak
      into each other and into the developer's cache.

## 5. Ballots

- **B1: Spelling.**
  - **A:** `#Memo(across_runs)`, exactly as P26 writes it. The marker gains
    a field that a bare identifier sets. No existing `#Memo` argument is
    written that way (`bound:` is a named field), so the parser and
    formatter need a new marker-argument shape.
  - **B:** `#Memo(keep: .AcrossRuns)`. This is an enum field in the existing
    named style; `.InRun` is the default.
  - **C:** a separate marker `#Persist…`. Rejected: `#Persist` is already
    taken by hot reload (`Markers.jet:548`).
- **B2: Which effects may be inputs.**
  - **A (recommended):**
    - Admitted: only `.Reads` effects the runtime can re-validate from a
      digest, which are `FS.Read`, `Env.Read`, `Context.Read`, and reads
      of `#Effect` provider traits whose installed provider is
      `#Codable`.
    - `Time`, `Rand` and unpinned `Net` are refused at check time unless a
      `#Context` provider discharges them.
    - Every non-read effect is refused.
  - **B:** admit every `.Reads` effect. Clock and entropy simply never
    hit.
  - **C:** pure only. The key is the arguments plus code identity, and
    nothing else from P26.
- **B3: Code identity in the key.**
  - **A (recommended):** include a digest of every checked body the
    function can reach.
  - **B:** include a digest of the compiler and the package versions only.
    This is coarser, and an edit reuses stale entries until a version bump.
- **B4: Serialization.**
  - **A (recommended):** the key and the result must be `#Codable`. A new
    code refuses anything else at the marker.
  - **B:** a raw layout dump tied to the build identity. This is
    invalidated by every rebuild, which defeats P26.
- **B5: Root, bound and tools.**
  - **A (recommended):**
    - Root: `<project>/.jet/cache/memo/`. A single-file script keeps it
      beside the script, in its `.jet/`.
    - Bound: a new `JET_MEMO_BUDGET_BYTES`, evicting oldest-first through
      the `.jet/records` retention code.
    - Tools: inspect and clear through `jet clean`. Its verb and flags are
      a CLI choice for the owner.
  - **B:** `$XDG_CACHE_HOME/jet/memo/<project digest>`. Clearing the user
    cache would clear every project's store.
- **B6: Secrets.**
  - **A (recommended):** traces store digests only. A `#Secret` or `#PII`
    argument or result refuses the marker.
  - **B:** A, with the digest keyed by a per-project salt.

## 6. Gaps → card rows

| Row | Gap | Evidence |
|---|---|---|
| R1 | D-MEMO1's empty-row rule (E0938) must be amended for across-runs, or P26 can only be pure (B2 C). This is a recorded decision change, not a silent relaxation. | `Checks.jet:2073-2086`; D-MEMO1 option A text |
| R2 | The per-run context fields (`deadline`, `trace`) must leave the persisted key. | `BuildMemo.jet:56-61` |
| R3 | The input recorder is wired only to the replay log. It needs a per-call sink. | `RecordReplay.jet` |
| R4 | The `.jet/lock` read records and the memo traces need one record type and one codec. | `metaprogramming.md:335-339`, `BuildAdapter.jet` |
| R5 | Bounded retention exists only for `.jet/records`. It needs to become the one budgeted store. | `DevCapture.jet`, `JET_RECORD_BUDGET_BYTES` |
| R6 | The persisted tier is not isolated under `jet test`, and it is not off under `jet budget`. | `BuildMemo.jet:146-161`, `Budget.jet:147-215` |
| R7 | `#Job(cache: .Local / .Shared)` is ratified (D-JOB-CACHE1=A), parsed and printed, but never served. A job cache should ride on the same store. | `Markers.jet:257`, `Jobs.jet:88-157` |
| R8 | New refusals need registered codes with what/why/fix text and UI fixtures: a non-read effect under across-runs, an input that can't be re-validated, a non-`#Codable` key or result, and a secret-tagged key or result. | §4 attacks 1–3, 6, 7 |

## 7. Binding cutover list

1. **Ratify B1–B6.** Amend D-MEMO1 with the ratified outcome in
   `Docs/Spec/syntax-decisions.md`. Register the spelling in
   `Compiler/JetFoundation/Data/Syntax/`, then regenerate the grammars and
   check the formatter round trip.
2. **One recorder.** Give `RecordReplay.jet` one input-event sink that both
   the replay log and the memo trace consume. Don't add a second set of
   hooks in `core.files` or `core.sys`.
3. **One read-record codec.** Make the `.jet/lock` build reads and the memo
   traces one type with one digest rule, and delete the build adapter's
   private copy.
4. **One budgeted store.** Generalize the `.jet/records` retention into one
   store with one index and a budget per kind. Memo entries are one kind.
   Delete DevCapture's private eviction.
5. **Two-tier `#Memo`.**
   - `BuildMemo.jet`'s miss path consults the persisted tier.
   - `ir_memo_file` writes both tiers.
   - The key is the arguments, the run-stable context, the code digest
     (B3) and the trace digests.
   - `name.cache()` reports both tiers.
6. **Sema.** Add the B2 admission rule (reading `#Effect` access, with no
   hardcoded effect names), the B4 and B6 refusals, and the R8 codes. Each
   code gets a UI fixture.
7. **Jobs.** Serve `#Job(cache: .Local)` from the same store, and delete the
   print-only path in `Jobs.jet`. `.Shared` waits for the shared-cache
   authority rules.
8. **Docs (c4).**
   - Extend `spec.md` "Computed fields, tags, and applied rules".
   - Add a reference row to `Reference/environment.md` for the budget
     variable.
   - Add a `Reference/cli.md` entry for the clear and inspect verb.
   - Add an executable example with golden output that reads a file, hits
     on the second run, and misses after the file changes, on every tier
     that persists state.

## 8. Verdict

**PASS. DO NOT BUILD until B1–B6 are ratified.**

- P26 is a consolidation of five mechanisms that already exist:
  - the in-run store;
  - the input recorder;
  - the lock read records;
  - the budgeted record store;
  - the never-served job cache.
- What is new is the persisted tier and its admission rules.
- Building before B1 (spelling) and B2 (effects versus D-MEMO1) would
  either add unratified syntax or quietly break D-MEMO1's ratified
  empty-row rule.
- Rows R1–R8 go on `#7023`.
