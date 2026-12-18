# Design review: `#Memo(across_runs)` (G3, card #7023)

**Date:** 2026-12-14. **Card:** #7023 (planning; c1–c4 open, unchanged since
2026-11-25). **Baseline:** `dev` at `743ace5c7a0` (Batch-21).
**Supersedes:** `Docs/Audits/2026-12-05-memo-across-runs-review.md`
(baseline `f73530c55ea`). This review corrects that one; the errors are listed
in §4, attack A16.
**Method:** every claim below rests on a file, symbol, registry row, Tower
record or command output read in this session. Claims I did not probe by
running code are marked *(code-read)*.

**Verdict: BLOCKED. DO NOT BUILD.** The owner ruled NoReuse on 2026-12-01,
after P26 was approved on 2026-11-25. Read literally, NoReuse forbids what P26
proposes. Ballot **B0** must reconcile the two before any code lands. If B0
admits P26, the mechanism in §3 passes, but only with ballots B1–B4 and the
criterion rows R1–R18 in §5. The 12-05 review's verdict ("PASS, do not build
until B1–B6") is withdrawn. It missed the NoReuse conflict. Its admission rule
and its trace source are both unsound (A2, A3). None of its ballots or rows was
ever filed: card #7023 has no decisions and an empty log.

---

## 1. Grounded current state

### 1.1 What the card and proposal ask

| Item | Source | Text / fact |
|---|---|---|
| Proposal | P26 in the 2026-11-24 greenfield-language proposal (uncommitted local proposal notes; not in the tree, so the needed text is quoted here) | P26: "`#Memo(across_runs)` keys results on arguments and every input the function's effects read… Persist entries keyed by recorded effect inputs. Why: a script becomes its own build system." Cites D-CONTEXT-EFFECT1. |
| Approving review | C23 in the 2026-11-24 greenfield-language review (uncommitted local review notes; not in the tree, so its fixes are quoted and summarized here) | Fixes it adopted: (a) inputs are recorded by the effect handlers; clock, randomness and network readers cannot be marked; (b) the key includes "the program's whole build identity… coarse but correct"; per-definition identity is excluded; (c) "not a compiler cache." Verdict: holds within limits. |
| Card c2 | Tower #7023 | "persists, keyed on arguments and recorded inputs of read effects (files, env, **clock**); a changed input misses." |
| Card c3 | Tower #7023 | documented bounded state root; off for measured compiles; can be cleared and inspected. |
| Card c4 | Tower #7023 | executable golden example on every applicable tier, plus spec, reference pages and editor grammars. |
| Card body | Tower #7023 | Cites D-CONTEXT-EFFECT1, which D-CONTEXT-READ2=A (2026-11-28) supersedes. The body is stale. |

c2 lists the **clock** as a keyed input, but C23 fix (a) says a clock reader
cannot be marked. A clock value cannot be re-validated: keying on it means
every run misses. Workers may not reword criteria, so this goes to the owner
(B0, part c).

### 1.2 Owner rulings that bound the design

| Ruling | Date | Text | Consequence |
|---|---|---|---|
| NoReuse, as stated in D-JOB-CACHE1=A | 2026-12-01 | D-JOB-CACHE1's situation: "The owner ruled that Jet keeps no caches, except a prebuilt Core that is rebuilt only on request. The ruling is recorded in the NoReuse notes and is not yet on Tower." Its ratified option A deletes `#Job(cache:)`, which its lesson calls "the last result cache in Jet." | `#Job(cache:)` was also a user-declared, opt-in result cache keyed on inputs. It is the closest precedent to P26, and the owner ruled it deleted. NoReuse itself has no Tower record, so B0 (d) asks for one. |
| #6966 (implement) | live | "Caches are off by default… unless the user opts in through an existing switch"; "any new public opt-in spelling goes to a ballot." Proposed reword: "no kept program, result cache, job record, build store or incremental state serves a run, and no switch turns one on." | `across_runs` is a new opt-in spelling that serves a run from kept state. |
| D-GAUNTLET-COLD1=A | 2026-12-01 | Jet keeps no store; measured runs are cold. | Any measured cell must see an empty or disabled store. |
| #6679 c5 | 2026-11-07 | Owner direction: "no cached or incremental work now." | A second reuse card the owner parked. |
| D-CADEFS1=C | 2026-06-27 (retired 07-10) | Content-addressed definition identity is far-horizon research. "don't design it now." | A per-function code digest revives D-CADEFS1. Use whole-build identity (C23 b). |
| D-CONTEXT-READ2=A | 2026-11-28 | Context.Read is an effect; `#Memo` keys on the context it reads. | Context fields enter the across-runs key (A4). |
| D-EFFECT-TRAIT1=A | 2026-11-26 | An effect is its provider trait; `#Context(Effect: handler)` installs a provider. | A candidate seam for the store (B3). It is **not** a complete read chokepoint (A3). |
| D-MAGIC-W3-SEAMS1=A / #7078 c5 (open) | 2026-12-02 | `#Memo` LRU storage moves from `JetIR/Build*.jet` + `JetRuntime/Memo*.jet` into Core. | A persisted tier built before c5 lands would build on code that is about to be deleted. |
| D-JET-HOME1=A | 2026-10-05 | Disposable cache root is `$XDG_CACHE_HOME/jet` (fallback `~/.cache/jet`). Protected config is separate. | The only ratified disposable root that works outside a project. |
| D-RETAIN-BOUND1=A | 2026-11-13 | `jet audit retention` lists unbounded stores. | A persisted store must be byte-bounded and visible there. |
| D-NATIVE-IMPURE-GATE1=A, D-CTIO1 | — | Comptime reads are tiered; each allowed read is recorded with its content hash. | This is the existing classification of re-validatable inputs (§1.4). |

### 1.3 Today's `#Memo`: marker, checks, key, store

| Concern | Where | Fact | Gap for across_runs |
|---|---|---|---|
| Marker type | `Compiler/Prelude/Markers.jet:106-115` | `Memo: struct { bound: MemoBound{.Default} }` | No persistence field. |
| Bound enum | `Core/Compiler/Lang.jet:123-127` | `MemoBound: enum {Default, Unset}`; doc says "`None` means do not memoize". | The doc contradicts `bound: none` = unbounded (audit-retention semantics). |
| Argument parser | `Compiler/JetSema/Source/Sema/FunctionHeaders.jet:206-223`, `sema_function_header_memo_config` | Matches the magic interned IDs `Name{id: U32{197}}` (bound) and `U32{222}` (none) and returns `SemaMemoConfig{bound: Int?, unbounded: Bool}`; `SEMA_DEFAULT_MEMO_BOUND: 128`. | Two sources of truth for the marker's fields: the Prelude struct and the magic-ID matcher. Adding a field to both doubles an I8 defect. |
| Purity check | `Compiler/JetSema/Source/Sema/Effects/Checks.jet:11713-11729` | E0938 on the solved row, skipping `sema_effect_is_state_or_context`. | across_runs *wants* read effects. The empty-row rule must be replaced by an admission table for this mode only. |
| Secret reach | `Checks.jet:11710,11738` | `sema_effect_check_node(…, secret_reached: Bool, …)` | This fact is the hook for refusing persistence of secret-derived values (R10). |
| Hashable/lazy checks | `Compiler/JetSema/Source/Sema/MarkerRules.jet:3038-3066`, `sema_check_memoized_function` | E0939 (unhashable argument), E0940 (lazy iterator) | across_runs also needs key/result **serializability** and run-stability. No code exists for either. |
| Diagnostics | `Compiler/Prelude/Diagnostics.jet:13218-13270` | E0938 `MemoNotPure`, E0939 `MemoArgumentNotHashable`, E0940 `MemoLazyIter` | New meanings need new codes (I4); none may be reused. |
| Key build | `Compiler/JetIR/Source/BuildMemo.jet:56-84` | Keys on `function.effects.context` (`deadline` as `Option<Int>`, `trace` as `String`, others `Int`) and `context_keys`. | `deadline`, `thread`, `on_stop`, `interaction` are per-process or compared by identity (`Docs/Spec/spec.md:1310-1329`). They are meaningless across runs. |
| Lookup | `BuildMemo.jet`, `ir_memo_enter` | **Linear scan** over entries. | Not viable for a persisted tier holding thousands of entries. |
| Test reset | `BuildMemo.jet:148-161`, `Compiler/JetIR/Source/BuildTests.jet:120,1004` (`IRTestMemoReset`, `m.test_reset`) | In-run stores reset between tests (`spec.md:448`). | A persisted tier needs an isolated per-test store. |
| Runtime store | `Compiler/JetRuntime/Source/Memo.jet` | 48-byte static cell `[mutex, count, capacity, entries, hits, misses]`, LRU pointer order. | Moves to Core under #7078 c5. |
| Comptime | `Compiler/JetSema/Source/Sema/ComptimeItems.jet:818-819,937-938` | A `#Memo` call is not folded at build time ("a `#Memo` function whose result store the running program keeps"). | Comptime must never read the persisted store (A12). |
| Retention audit | `Compiler/JetCLI/Source/CLI/AuditRetention.jet:1-20` | Lists `memo` rows for `#Memo(bound: none)` (`FnBody.memo_unbounded`). | No row kind exists for a disk store. |
| Example and tests | `Examples/Memory/Memoize.jet/.out`; `Tests/UI/memo_*`; `Tests/Cases/Context/memo_*.case`, `context_reads_are_an_effect_and_memo_keys_on_them.case`; `Tests/Cases/MemorySemantics/memo_*`; `Tests/Cases/AuditRetention/unbounded_memo_and_global_are_listed.case`; `Tests/Cases/Fmt/fmt_preserves_memo_bound_marker.case`; `Tests/Cases/RatifiedP12/d_memo1_contract.case`; `Compiler/JetSema/Tests/Fixtures/GlobalStateMemoReads.fixture/` | The in-run contract, run on O0/O1/O2. | None of these covers persistence. `across_runs` appears nowhere in code (grep, live tree). |
| Editor grammars | `Tools/Editors/jet.tmGrammar:300`, `Tools/Editors/Vscode/Syntaxes/jet.tmLanguage.json:300`, `Tools/Editors/TreeSitter/grammar.js:24`, `Tools/Editors/Zed/languages/jet/highlights.scm:100` | List the marker `Memo`. Field names are not highlighted as keywords. | Only a new marker or keyword would change them (B1). |

### 1.4 Existing sources of truth for "an input whose change we can detect"

| Concern | Where | Fact |
|---|---|---|
| Comptime tier ladder | `Docs/Spec/Reference/metaprogramming.md:274-345` | Tier 0: pure plus context. Tier 1: `embed_file`, `embed_bytes`, `find(glob)`, `#Dir`, pinned `net.fetch(url, sha256:)`, recorded path+SHA-256, under `FS.Read.Include`, with `--locked` refusing drift. Tier 2: ambient FS/env/process/clock/random/net under `#Impure` + `Meta.Host`. |
| Comptime input record | `Compiler/JetDriver/Source/Driver/ComptimeInputs.jet:44-54` | `JetDriverComptimeInputRecord{path, file, sha256, glob}`: a file read carries the SHA-256 of its bytes; a `find` carries the SHA-256 of its sorted membership ("a file added to or removed from a glob, an empty one too, invalidates", :9-12). |
| Record sinks | `ComptimeInputs.jet:81` (`jet_driver_comptime_input_record`); `Compiler/JetDriver/Source/Driver/Loader/AssetDirs.jet:124,135,149` (`jet_driver_comptime_glob_record`, `jet_driver_comptime_members_digest`); `Compiler/JetDriver/Source/Driver/Identity.jet:562,1292` (`comptime_input_log`, `comptime_inputs`) | One record type and one log. This is the verifying-trace codec to share (§3.3). |
| Pinned fetch | `ComptimeInputs.jet:18-23` | Not an input record: "the pin is written in the source." |
| Build identity | `Compiler/JetCLI/Source/CLI/RecordIndex.jet` (`JetCLIRecordIdentity{target_inputs_sha256, tool_version, engine}`) | The existing whole-build identity triple. |

### 1.5 Effect facts the 12-05 review relied on

| Effect | `Core/Effects/Providers.jet` | `access:` | What it does |
|---|---|---|---|
| `IO` | :287 | `.Reads` | "prints text or reads input" |
| `Time` / `Time.Wait` | :353 / :360 | `.Reads` | reads the clock / waits |
| `Rand` / `Rand.Draw` | :582 / :588 | `.Reads` | draws random numbers (advances state) |
| `Log` | :924 | `.Reads` | "writes logs" |
| `Secret` | :995 | `.Reads` | reads secrets |
| `Env.Read` | :666 | `.Reads` | reads environment variables; `Core/Sys/Sys.jet:117` routes `get` through the provider |
| `Exec.Args` | :723 | `.Reads` | reads arguments |
| `FS.Read` | :144 | `.Reads` | reads files |
| default | `Compiler/Prelude/Markers.jet:748` | `access: EffectAccess{.Reads}` | a user `#Effect` that omits `access:` is `.Reads` |
| allocator | `Core/Mem/Mem.jet:792` | `.Reads` | allocation |

`access: .Reads` does **not** mean "observation with no visible change".
Printing, logging and RNG draws are all `.Reads`.

### 1.6 Where file reads actually go

- The `FS` provider trait (`Providers.jet:137-140`) has `read_text` and
  `exists` only.
- In `Core/Files/Files.jet`, only `read` (:2320, `effects.FS.read_text`) and
  `exists` (:2681, `effects.FS.exists`) go through the provider.
- `read_bytes` (:2304-2307, `rt.read_bytes_os`), `read_at` (:2524-2527),
  `list_dir` (:3195-3198, `rt.list_dir_raw`), `read_link` (:3646-3649),
  `map_raw`/`map_shared_raw` (:2351,2370), `stat` (:2729, `rt.stat_at`) and
  `open_reader` (:1238) all call the runtime directly.
- A `FileReader`'s `read` is `-[Time.Wait]>` (:1009). It carries no `FS.Read`
  per chunk.
- The one table of host file leaves is
  `Compiler/JetRuntime/Source/Public/Files.jet`. It has about 30
  `#Import(c) … -[FS.Read]>` rows: `read_bytes_os` :114, `read_text_os` :116,
  `read_at_os` :132, `read_link_os` :137, `map_raw` :245, `canonicalize_raw`
  :287, `open_reader` :291, `stat_at` :312, `xattr_get` :332, `space` :403,
  `list_dir_raw` :416, and others. Their bodies are runtime exports, for
  example `jet_files_read_bytes_os` at `Compiler/JetRuntime/Source/CompilerFS.jet:237`.
- Side finding *(code-read)*: under `#Context(FS: <in-memory provider>)`,
  `files.read_bytes` still reads the host disk. That is an effect-honesty
  question for the D-EFFECT-TRAIT1 owner, separate from this card. It is noted
  here because it disproves "the provider sees every read."

### 1.7 Recording, stores and roots

| Concern | Where | Fact | Gap |
|---|---|---|---|
| Record/replay log | `Compiler/JetRuntime/Source/RecordReplay.jet:113-114` | `REPLAY_INPUT` logs "a file, pipe or socket read: its result, and the bytes it filled" at fd level. `REPLAY_ENV`=256, `REPLAY_CLOCK`=224, `REPLAY_ENTROPY`=240. | No path or query, only answers. It cannot re-validate a trace. |
| Budgeted index | `Compiler/JetCLI/Source/CLI/RecordIndex.jet:18-23,74` | `.jet/records/index.jsonl`; `JET_RECORD_BUDGET_BYTES` defaults to and caps at 256 MiB; FIFO eviction `jet_cli_record_index_evict`. DevCapture and CodeCapture already use it. | JetCLI-layer code: a running O1/O2/web program cannot link it. |
| Project cache dir | `Compiler/JetCLI/Source/CLI/Host.jet:4514` (gitignore template); `.jet/cache/api` (`ActReceipts.jet:90`, `Publish.jet:637`); `.jet/cache/schema` (`Compiler/JetDriver/Source/Driver/Schema.jet:38,105`) | Tooling caches under the project. | A shipped binary has no project. |
| Hot-reload state | `Markers.jet:551-558` (`#Persist`), `Compiler/JetRuntime/Source/DevState.jet:1-20` | `<key>\t<type>\t<word>` rows piped through `jet dev`; resets on a key or type-name mismatch. | Not a disk store. The name is taken. |
| Web | `Docs/Spec/architecture.md:96,132-134` | `core.files` is host-bound. Browser storage is `core.browser.storage.local`/`.session` (localStorage via `core.ui.host`, "else a process store"). | Persistence on web needs a backend or an I9 exception (B4). |
| CLI | `Compiler/JetFoundation/Source/Registry/CLICommands.jet:650` (`clean`: "Remove unused package-store data"), :210 (`audit retention`), :174 (`inspect`) | — | No verb clears or inspects a program's memo store (B3). |
| Determinism check | `Checks.jet:1349-1379` (`sema_effect_nondeterministic_core`), :1398-1419 (E3403) | Flags `Time`/`Rand` roots in pure bodies. | Does not flag run-relative pure values (A7). |
| Run-relative pure value | `Compiler/JetFoundation/Source/Registry/BuiltinMethods.jet:94-97`; `Examples/Text/StringHash.jet:1-4` | `String.hash` is `-[]>` but "stable within one process run only, never across runs or compiler versions." | A pure function can return a value that is wrong in the next run. |
| Map order | `spec.md:4918` | Map iteration is ascending key order. | Deterministic: no hazard. |

---

## 2. Strongest existing solutions

| System | Mechanism | What Jet should take | What to reject |
|---|---|---|---|
| **Shake / "Build Systems à la Carte"** (Mokhov, Mitchell, Peyton Jones, ICFP 2018) | Verifying traces: store (key, result, [(dep, hash)]); on rebuild, re-check each dep's hash; dynamic deps recorded as they are discovered. | The exact trace model: record each question with a digest of its answer, re-validate in order, and stop at the first mismatch. | Shake's early cut-off on a matching result hash: Jet re-runs the body and never needs cut-off. |
| **redo** (djb design; apenwarr/redo) | `redo-ifchange` plus `redo-ifcreate` for **negative** dependencies (a file that must *not* appear). | Record "not found" and empty directory results as dependencies (A9). | Shell-driven declaration. |
| **Bazel action cache / remote cache** | Content-addressed action key = hash(command, inputs, env allowlist); hermetic sandbox. | Content digests, never mtimes alone; whole-input hashing. | Declared inputs (Jet records them), sandboxing (too heavy for a function), a remote cache (NoReuse, D-JPK-CACHECONFIG1). |
| **Nix** | Input-addressed derivations; the store path is a hash of every input, including the toolchain. | Toolchain identity is in the key. | A global immutable store and GC roots: far more than a bounded cache. |
| **joblib `Memory`** (Python) | Disk memo keyed on argument hash plus function *source* hash; `bytes_limit`; `clear()`. | A byte bound, an explicit clear, and code identity in the key. | It misses file reads entirely (C23's critique) and hashes only the function's own source, not its callees, which is stale on a callee edit. |
| **Salsa / rustc incremental** (red-green) | In-process query graph with revision-validated memo; persisted dep graph in rustc incremental. | Validate inputs before reuse; result fingerprints. | A whole-compiler query framework, and rustc's on-disk state, which NoReuse rejects for the compiler. |
| **ccache / sccache direct mode** | Hash the source plus every included header recorded from the preprocessor; a manifest of (path, hash) re-checked on a hit. | The manifest model is a verifying trace over files, with a stat fast path guarded by a "too new" rule. | Compiler-specific. |
| **git index "racy clean"** | A stat-equal file whose mtime ≥ the index write time is re-hashed. | The only sound way to add a stat fast path later (R16). | — |
| **Turborepo / Nx** | Task hash = inputs glob + env allowlist + lockfile; local plus remote cache. | Explicit env-name recording. | Declared globs and a remote cache. |
| **Unison** | Definitions identified by content hash. | — | Explicitly deferred for Jet (D-CADEFS1=C). |
| **Koka / Eff handlers** | Effects are handled by installed handlers, so a recording handler can interpose. | The store as a provider (B3, option A). | A handler as the trace source: Jet's file reads bypass the provider (§1.6). |
| **Python `functools.cache`, Jetpack Compose `remember`** | In-process memo, positional or argument keys. | Jet already has this (D-MEMO1). | — |

Net lesson: every sound cross-run cache uses (1) content digests of the bytes
actually used, (2) recorded **negative** results, (3) toolchain and code
identity in the key, (4) a hard byte bound with explicit clear, and (5) a
recorder at the true I/O chokepoint, not at a convenience API.

---

## 3. Unified architecture (conditional on B0 admitting P26)

The design makes one mechanism per meaning and adds no compiler special case
between features (I8).

### 3.1 Meaning

`across_runs` changes only *where* the existing `#Memo` store lives. It
changes neither which calls are equal nor what a call returns. A hit is
observably equal to running the body at the moment the trace was validated.
The only visible differences are `name.cache()` statistics and time, as for
in-run `#Memo`. The in-run tier stays the front tier. The persisted tier is a
second tier behind the **Core-extracted** store from #7078 c5, never behind
`JetIR/Source/BuildMemo.jet`.

### 3.2 Admission (sema, I3)

The 12-05 review admitted functions by `#Effect(access: .Reads)`. That is
replaced by **one closed internal table of re-validatable leaves**. It is the
runtime analog of comptime Tier 0/1:

- Admitted: `FS.Read` and `FS.Read.Include` (whole-file content, link target,
  directory membership, path kind or existence), `Env.Read` (by name),
  `Exec.Args`, and `Context.Read` restricted to run-stable fields (A4).
  `State` and `Context` keep today's in-run treatment.
- Refused with a registered code: `IO`, `Log`, `Time` (including `Time.Wait`),
  `Rand`, `Net`, `DB`, `Secret`, every non-read leaf, and any user-declared
  `#Effect` (its answers have no codec).
- The table is a column in the internal effect vocabulary registry, not a new
  `#Effect` field. That keeps the user surface unchanged. B2 asks the owner to
  confirm that user effects stay refused.
- Sema also refuses:
  - key or result types that are not `#Codable`, or that hold handles,
    `Shared`, function or trait values, or identity-compared context;
  - a reach of run-relative pure builtins: a new `run_stable` column on
    builtin rows, with `String.hash` false (A7);
  - a reach of secret-tagged values (`secret_reached`, `Checks.jet:11738`) (A10);
  - use inside `Compiler/`, `Core/`, `Jetpack/` (a guard, not a diagnostic) (A11).

### 3.3 Trace: one recorder at the real chokepoint, one codec

- **Recorder.** A per-task trace frame stack lives in JetRuntime. It is pushed
  on a persisted-tier miss and popped on return. The host file leaves in
  `Compiler/JetRuntime/Source/Public/Files.jet`, plus the `Env`/`Args` host
  leaves, report to it. One hook sits at each export body, shared by O0, O1
  and O2 (I9), and is a no-op when the stack is empty.
- **Closed traceable set.** Each row has a query and a digest of its answer:
  - `read_bytes_os`/`read_text_os`: path and SHA-256 of the bytes returned;
  - `read_link_os`: path and target;
  - `list_dir_raw`: path and membership digest, as `find`;
  - `stat_at`/`path_kind`/`exists`: path and kind, including NotFound;
  - `canonicalize_raw`;
  - env get: name and keyed digest;
  - args: digest.
- **Poisoning.** Every other `FS.Read` leaf (streams, `read_at`, maps, handle
  ops, xattr, `space`, locks) marks the frame **untraceable**. The result is
  returned and kept in the in-run tier but never persisted. `name.cache()`
  counts it.
- **Codec.** One record type and codec are shared with
  `JetDriverComptimeInputRecord` (`ComptimeInputs.jet:49-54`). That type moves
  to Core (path, sha256, glob/membership), the driver uses the Core type, and
  the runtime trace adds the env and args kinds. RecordReplay keeps its
  fd-level answer log. The chokepoint table is shared; the sinks stay
  separate.
- **Paths.** Paths are recorded absolute (cwd resolved at read time).

### 3.4 Key and entry

- **Entry key** = (build identity, function symbol, canonical `#Codable`
  bytes of arguments and run-stable context fields).
  - Build identity = `JetCLIRecordIdentity`'s triple: target inputs SHA-256,
    tool version and engine, plus target. This is coarse but correct, per C23
    (b) and D-CADEFS1=C.
  - The digest only picks a bucket. A lookup decodes the stored key and
    compares with the **same equality** the in-run tier uses (A8).
- **Entry** = key bytes, result `#Codable` bytes, ordered trace, a checksum
  over all of it, and the codec version.
- **Hit.** Re-validate the trace in order. The first mismatch, a missing
  file, a decode failure or a checksum failure is a miss. A miss re-runs the
  body and overwrites the entry.

### 3.5 Store

- **Engine.** One budgeted store engine moves out of
  `Compiler/JetCLI/Source/CLI/RecordIndex.jet` into Core, so both the CLI
  records and the memo store use it. That makes one eviction policy and one
  budget mechanism.
- **Layout.** One file per entry, content-addressed by key digest, under the
  root chosen in B3. Writes go to a temp file followed by an atomic rename. A
  torn or foreign file reads as a miss. Eviction keeps the byte budget under
  an atomic `mkdir` lock. Lookup is a hash path, never a scan.
- **Off by construction** for:
  - comptime and `#run`: the body runs live and the store is never touched;
  - `jet test`: each test gets an isolated empty store;
  - `jet perf`, `jet budget` and every Gauntlet/peer cell: the store is
    disabled, and the run prints that it is.
- **Visibility.** `jet audit retention` gains a `memo-store` row kind
  carrying the byte bound. Inspect and clear go through the verb chosen in B3.

### 3.6 Tiers

O0, O1 and O2 share the runtime recorder and the Core store. Comptime never
persists. Web persists through B4's choice. Until B4 is decided the marker is
refused on web targets with a registered code. A silent no-op would change
`name.cache()` output and break I9.

---

## 4. Adversarial attack matrix

| # | Attack | Evidence | Severity | Mitigation |
|---|---|---|---|---|
| A1 | **NoReuse forbids it.** A user-declared, opt-in, input-keyed result cache that serves a run is what D-JOB-CACHE1=A deleted. C23's "not a compiler cache" argument applied equally to `#Job(cache:)`. | §1.2 | **Blocking** | B0. Under the authority order, the owner's later explicit instruction wins; workers cannot carve the exception. |
| A2 | **`access: .Reads` admits prints, logs and RNG draws.** A hit would skip a `print` (`IO`), a `Log` write, or a `Rand` state advance. The default `access` is `.Reads`, so any user `#Effect` slips in. | §1.5 | Unsound | §3.2 closed table, with user effects refused (B2). |
| A3 | **Recorder misses reads.** The provider sees only `read` and `exists`. `read_bytes`, `list_dir`, streams and maps bypass it. RecordReplay is fd-level with no queries. Either source would give stale hits. | §1.6, §1.7 | Unsound | §3.3 runtime-chokepoint recorder with a closed traceable set; everything else poisons the frame. R4 adds a guard: every `-[FS.Read]>` import row is classified traceable or poisoning. |
| A4 | **Per-process context in the key.** `deadline`, `thread`, `on_stop`, `interaction` (identity) mean nothing in the next run. Keying on them misses forever or, worse, collides by pointer value. | `BuildMemo.jet:56-84`, `spec.md:1310-1329` | Unsound / useless | Refuse across_runs when context reach includes these (new code). Key run-stable fields (`trace`, value-equatable `#ContextKey`s) by `#Codable` bytes. |
| A5 | **Stale code.** A callee edit leaves an old result. joblib's own-source hash has exactly this bug. | §2 | Unsound | Whole-build identity in the key (C23 b). Any source, Core or toolchain change misses everything. A per-function digest is out of scope under D-CADEFS1=C. |
| A6 | **Layout or codec drift.** A new compiler decodes old bytes into a changed type. | `DevState.jet` resets on a type mismatch | Unsound | Build identity covers types. The entry also carries the codec version and checksum; a decode failure is a miss. |
| A7 | **Pure but run-relative.** `String.hash` is `-[]>` yet differs per run. A persisted result containing it breaks a table keyed by this run's hashes. The determinism check (E3403) looks only at `Time`/`Rand`. | `BuiltinMethods.jet:94-97`, `Checks.jet:1349-1379` | Unsound | A `run_stable` column on builtin rows; sema refuses reach of a false row (new code). R7 sweeps every builtin and Core intrinsic for run-relative values: addresses, `Type` tokens, task IDs. |
| A8 | **Equality divergence.** Byte-equal keys versus `==`: `-0.0` vs `0.0` (spurious miss, harmless); NaN (in-run never hits, byte-equal would hit). | — | Semantic divergence | Decode the stored key and compare with the in-run equality; the digest only buckets. A case covers NaN. |
| A9 | **Negative and membership dependencies.** A body that checks `exists("cfg.local")` (false) must miss once the file appears. A directory scan must miss when a file is added. | redo `ifcreate`; `ComptimeInputs.jet:9-12` | Unsound if omitted | Record NotFound and kind answers, plus membership digests (§3.3). |
| A10 | **Secrets on disk.** Arguments, results or env values land in plaintext. A plain SHA-256 of a low-entropy env value can be brute-forced. | `Checks.jet:11738` | Leak | Refuse on `secret_reached` or a `#Secret`/`#PII` tag on key or result (new code). Env answers use an HMAC keyed by a per-store random key held in the root at mode 0600. Results are never logged. |
| A11 | **Toolchain becomes a cache.** A compiler or Core function marked across_runs would make `jet build` reuse state, violating NoReuse and the cold-compile target. | AGENTS.md (30M LOC/s measured cold) | Policy breach | Guard under `Tests/Guards/`: no `across_runs` in `Compiler/`, `Core/`, `Jetpack/`, `Tools/`. |
| A12 | **Comptime reads the store.** Build output would depend on a prior run's state, making builds non-reproducible. | `ComptimeItems.jet:818-819` | Determinism | Comptime runs the body live and never opens the store. A case proves that a `#run` reaching the function prints the same bytes with a pre-filled store. |
| A13 | **Benchmark gaming.** A second timed round hits. | D-GAUNTLET-COLD1; strict performance gate | Policy breach | The store is disabled in `jet perf`, `jet budget` and the Gauntlet. A guard asserts the disable path is taken in each runner. |
| A14 | **Concurrency and corruption.** Two processes write the same key; a crash mid-write leaves a torn file; a file changes between validation and use. | — | Corruption / race | Temp file plus rename, a checksum, and last writer wins; a torn file is a miss. The validation point is the linearization point, so a hit equals running the body then. The digest is taken of the bytes actually returned, never re-read. |
| A15 | **Scale.** A linear scan over persisted entries. | `ir_memo_enter` | Perf | Hash-addressed entry files; a `jet perf` proof on two programs with 10⁴ entries (R15). |
| A16 | **The 12-05 review is wrong in five places.** (1) It claimed `.Uncached/.Local/.Shared` were ratified and proposed serving `#Job` from the memo store (its R7, cutover item 7); D-JOB-CACHE1=A deletes `cache:`. That deletion has not landed: `Markers.jet:263` (`cache: Value{.Uncached}`), `Jetpack/CLI/Source/Jobs/JobCache.jet` and `AccessTrace.jet` still exist, which is a #6966/D-JOB-CACHE1 cutover defect, not this card's. (2) Its admission rule used `access: .Reads` (A2). (3) Its trace source was RecordReplay (A3). (4) It called DevCapture's eviction private; DevCapture uses `RecordIndex.jet`. (5) It chose `.jet/cache/memo/`, which does not exist for a shipped binary. | §1 | Review defect | This review supersedes it. Item (1)'s leftovers are reported to the #6966 owner, not built on. |
| A17 | **Marker parsing has two sources of truth.** Adding a field to the magic-ID matcher deepens an I8 defect. | `FunctionHeaders.jet:206-223` vs `Markers.jet:106-115` | I8 | Sema reads `Memo` fields from the Prelude struct's typed values; delete the `U32{197}`/`U32{222}` matching. Fix the `MemoBound` doc (`Lang.jet:123-127`). This is prerequisite R1. |
| A18 | **Validation cost.** A hit re-hashes every input; a 2 GB input costs a 2 GB read per hit. | — | Perf | v1 hashes content (sound). A stat fast path only with the racy-clean rule (ctime, size, inode, and mtime older than the entry write) after a `jet perf` proof (R16). Stat alone is rejected, as D-BUILD-NOCHANGE1 rejected timestamps alone. |
| A19 | **Determinism of the golden example.** The harness runs a program once, and a shared store would make the golden flaky. | `Tests/Cases/Context/context_reads_are_an_effect_and_memo_keys_on_them.case` (multi-step cases exist) | Test design | Acceptance lives in a `.case`: run, run, edit the input, run, each per tier, with the store root pointed into `{work}` through B3's mechanism. The example's own `.out` shows a first-run miss, which is deterministic on an empty store. |
| A20 | **Web silent no-op.** Different `name.cache()` output per tier breaks I9. | `architecture.md:96,132-134` | I9 | Refused on web until B4; never silently in-run only. |

---

## 5. Verdict and binding cutover

**Verdict: BLOCKED on B0.** If B0 is A or C, close or park #7023 with this
review as its record, and nothing below is built. If B0 is B, the design
passes with ballots B1–B4 decided and rows R1–R18 attached to #7023, and build
waits for #7078 c5 (Core memo store).

### 5.1 Owner ballots (never decided by workers)

| Ballot | Question | Options and trade-offs | Recommendation |
|---|---|---|---|
| **B0** (blocking) | (a) Does NoReuse cover program-level opt-in result persistence? (b) Update the card body's stale D-CONTEXT-EFFECT1 cite. (c) c2 lists "clock" as a keyed input, which contradicts C23 (a). (d) NoReuse is known only through D-JOB-CACHE1's situation text ("recorded in the NoReuse notes and is not yet on Tower"). Whichever option wins, the ruling and any exception to it go on Tower, as D-JOB-CACHE1's own option B required for an exception. | **A** Withdraw P26: close #7023 as superseded by NoReuse. Consistent with the `#Job(cache:)` deletion, zero new surface. Loses "script as its own build system." **B** Carve-out: NoReuse governs the toolchain (compile, run, build, jobs, tests); a program may persist its own results only via this marker, with §3's conditions (never in toolchain code, off in measured runs, tests and comptime). Keeps P26 at the cost of 4 more ballots and about 18 criteria, and reopens the argument D-JOB-CACHE1 closed. **C** Park post-1.0 beside D-CADEFS1: capture this review, build nothing now. | **C.** The owner ruled the closest precedent deleted on 2026-12-01 (D-JOB-CACHE1=A). The feature needs a Core store (#7078 c5) and a runtime recorder that do not exist yet. Its value is real but not on the 1.0 critical path. If the owner prefers B, c2 must drop "clock" (refused, not keyed). |
| B1 | Spelling. | **A** `#Memo(across_runs)` as proposed. A bare word already parses: a probe of `#Memo(across_runs)` on a `fn` with a dev Batch-21 build (`a0.0.47-dev`) reports ``Jet.MarkerArgumentMismatch: `#Memo` has no `MemoBound` called `across_runs` `` and "`MemoBound` is a closed menu: `Default`, `none`". The word is read as a positional value of the first field, `bound`. So A needs no new grammar form; it means adding a `MemoBound` case or a new positional first field. A `MemoBound` case mixes a persistence scope into the size-bound enum, so a persisted memo could no longer also state its bound; a new positional first field reorders the marker's fields and changes what every existing positional `#Memo(...)` argument means. **B** A typed field on the existing struct, e.g. a scope enum with a run-only default. It rides the typed-field path R1 creates; no new grammar form, and the bound stays independent. **C** A separate marker: a second concept for one meaning, violating I8. | B, spelled by the owner. Register it in `Compiler/JetFoundation/Data/Syntax/`. |
| B2 | Admission vocabulary. | **A** A closed internal table (§3.2); user `#Effect` traits refused. **B** A new public `#Effect` field declaring re-validatable ops plus a user codec: more power, a new public concept, and users can write unsound codecs. | A. |
| B3 | Store root and controls (c3). | **A** The store is a provider effect: a host default under D-JET-HOME1's cache home, `#Context` installs an in-memory or directory store for tests, examples and web, and measured runners install none. Inspect and clear are provider methods plus `jet audit retention`. This reuses D-EFFECT-TRAIT1, but the store effect must be ambient deny-only or every caller's row changes. **B** An env var for the root and disable switch, plus a `jet clean` action: familiar, but adds an env var and CLI action, and a shipped binary's users get a Jet-named env var. **C** Project `.jet/cache/memo/`: broken for shipped binaries. | A, with the ambient deny-only status ballotted explicitly. The budget default comes from the moved RecordIndex engine (256 MiB). |
| B4 | Web. | **A** A browser-storage backend (`core.browser.storage.local`) under B3's provider: I9 holds, but quota and eviction are browser-defined. **B** An owner-ratified I9 exception: refused on web. | A if B0=B; otherwise moot. |

### 5.2 Criterion rows to attach to #7023 (only if B0 = B)

| Row | Criterion (proof) |
|---|---|
| R1 | Sema reads `#Memo` fields from the Prelude `Memo` struct's typed values. The magic-ID matching in `FunctionHeaders.jet:206-223` is deleted, and the `MemoBound` doc in `Lang.jet:123-127` states `bound: none` truthfully. Proof: `Tests/Cases/Fmt/fmt_preserves_memo_bound_marker.case` and all `Tests/UI/memo_*` unchanged and green. |
| R2 | The persisted tier is built on the Core memo store from #7078 c5; no persisted code in `Compiler/JetIR/Source/BuildMemo.jet` or `Compiler/JetRuntime/Source/Memo.jet`. Proof: code review plus `memory_kernel_single_home.jet` green. |
| R3 | A closed admission table in the effect vocabulary registry. Sema refuses every leaf outside it, user `#Effect` traits included, with a new registered code and UI snapshot. Proof: UI snapshots for `IO`, `Log`, `Rand`, `Time` and a user effect. |
| R4 | A runtime trace recorder at the host-leaf exports behind `Compiler/JetRuntime/Source/Public/Files.jet` plus env and args. A guard classifies every `-[FS.Read]>` import row as traceable or poisoning, and a new unclassified row fails the guard. |
| R5 | One trace record type and codec in Core, used by both `JetDriverComptimeInputRecord`'s sinks (`ComptimeInputs.jet`, `AssetDirs.jet`) and the runtime trace. Proof: a comptime lock case and a memo case both pass; grep shows one type. |
| R6 | across_runs is refused (new code plus snapshot) when context reach includes `deadline`, `thread`, `on_stop` or `interaction`, or when a key or result type is not `#Codable` or holds handles, `Shared`, fn or trait values. |
| R7 | A `run_stable` column on builtin and intrinsic rows (`String.hash` = false), with a sweep of every row. A reach of a false row is refused (new code plus snapshot). |
| R8 | The key includes the whole-build identity (target inputs, tool version, engine, target). A case proves that editing any source file, including one the function never calls, misses. |
| R9 | Lookup compares decoded keys with in-run equality. A case covers NaN and `-0.0` arguments, with identical `name.cache()` output on O0/O1/O2. |
| R10 | A reach of secrets or `#Secret`/`#PII` tags is refused (new code plus snapshot). Env answers are stored as keyed digests, and a case proves no env value or secret appears in the store bytes. |
| R11 | NotFound, path kind and directory membership are traced. Cases: a file appears and misses; a file is added to a listed dir and misses; a link is retargeted and misses. |
| R12 | Untraceable reads (stream, map, `read_at`, handle ops, xattr, `space`) keep the result in-run only. `name.cache()` reports it, and the case proves run 2 recomputes. |
| R13 | Store engine: the RecordIndex budget engine moves to Core and serves both CLI records and the memo store. Temp-plus-rename writes, checksum, torn file as a miss (a fault-injection case), byte budget eviction under a `mkdir` lock, and a `jet audit retention` `memo-store` row with a snapshot. |
| R14 | Off by construction: comptime/`#run` never opens the store (a case with a pre-filled store); `jet test` isolates per test; `jet perf`, `jet budget` and Gauntlet cells disable it. A guard asserts each runner's disable path. |
| R15 | A hash-addressed lookup, with a `jet perf` proof on two different programs with 10⁴ entries: a hit costs no more than one validation pass. |
| R16 | A stat fast path, only with the racy-clean rule and a `jet perf` proof. Otherwise content hashing stays the only path. |
| R17 | Guard: no `across_runs` (or B1's spelling) in `Compiler/`, `Core/`, `Jetpack/` or `Tools/`. |
| R18 | c4 deliverables: an example under `Examples/Memory/` with `.out` (a first run on an empty store), plus a `.case` that runs, runs (hit), edits the input, runs (miss), and changes an env var it reads, runs (miss), on O0, O1 and O2 (and web per B4). Spec section next to `spec.md:1310-1331`, a reference page section, and editor grammars only if B1 adds a keyword. |

### 5.3 Binding cutover table (only if B0 = B)

| Action | Path | Purpose |
|---|---|---|
| Modify | `Compiler/Prelude/Markers.jet` (`Memo`, :106-115) | B1 field (R1) |
| Modify | `Core/Compiler/Lang.jet:123-127` | `MemoBound` doc; B1 enum if chosen |
| Modify | `Compiler/JetSema/Source/Sema/FunctionHeaders.jet:206-223` | Typed field read; delete magic IDs (R1) |
| Modify | `Compiler/JetSema/Source/Sema/Effects/Checks.jet` (:11713-11729, :11738) | Admission table, secret refusal (R3, R10) |
| Modify | `Compiler/JetSema/Source/Sema/MarkerRules.jet:3038-3066` | Codable, context and run-stable refusals (R6, R7) |
| Modify | `Compiler/JetFoundation/Source/Registry/BuiltinMethods.jet` (+ intrinsic registry) | `run_stable` column (R7) |
| Modify | Effect vocabulary registry in `Compiler/JetFoundation/Source/Registry/` | Re-validatable column (R3) |
| Modify | `Compiler/Prelude/Diagnostics.jet` (after E0940) | New codes with what/why/fix (I4) |
| Add | `Tests/UI/memo_across_runs_*.jet/.stderr` | One snapshot per new code |
| Add | Core memo persisted tier beside #7078 c5's Core memo module | Store, entry codec, validation (R2, R13) |
| Move | `Compiler/JetCLI/Source/CLI/RecordIndex.jet` engine to Core; CLI keeps a thin caller | One budgeted store (R13) |
| Move | `JetDriverComptimeInputRecord` (`Compiler/JetDriver/Source/Driver/ComptimeInputs.jet:49-54`) to Core | One trace codec (R5) |
| Modify | `Compiler/JetDriver/Source/Driver/ComptimeInputs.jet`, `AssetDirs.jet`, `Identity.jet:562,1292` | Use the Core record type (R5) |
| Modify | `Compiler/JetRuntime/Source/Public/Files.jet` export bodies (`CompilerFS.jet`, `CompilerFileLeaves.jet`, `FilesPathOps.jet`, `FilesStreams.jet`, `CompilerMapped.jet`, …) and env/args host leaves | Recorder hooks (R4) |
| Modify | `Compiler/JetIR/Source/BuildTests.jet:120,1004` (or its Core successor) | Per-test isolated store (R14) |
| Modify | `Compiler/JetCLI/Source/CLI/Budget.jet`, the `jet perf` runner, `Tools/Gauntlet/` runners | Store disabled (R14) |
| Modify | `Compiler/JetCLI/Source/CLI/AuditRetention.jet` | `memo-store` row (R13) |
| Add | `Tests/Guards/` guard for R4 (import classification), R14 (runner disable), R17 (no toolchain use) | Automated checks |
| Add | `Examples/Memory/<name>.jet/.out` plus `.case`; `Tests/Cases/Memo/` cases for R8–R12, R14 | I5 acceptance |
| Modify | `Docs/Spec/spec.md` (near :448 and :1310-1331), `Docs/Spec/Reference/` memo page, `Docs/Spec/Reference/metaprogramming.md:274-345` (cross-link the shared classification) | Spec and reference |
| Modify (only if B1 adds a keyword) | `Tools/Editors/jet.tmGrammar`, `Tools/Editors/Vscode/Syntaxes/jet.tmLanguage.json`, `Tools/Editors/TreeSitter/grammar.js`, `Tools/Editors/Zed/languages/jet/highlights.scm` | c4 |
| Delete | Nothing in this card. The `#Job(cache:)` leftovers (`Markers.jet:263`, `Jetpack/CLI/Source/Jobs/JobCache.jet`, `AccessTrace.jet`) belong to D-JOB-CACHE1's cutover and must not be reused. | — |

### 5.4 Bootstrap staging

1. **Prerequisites:** B0 = B; B1–B4 decided; #7078 c5 landed (Core memo
   store).
2. **Stage 1, no behavior change.** R1 (typed marker fields), plus R5 and the
   RecordIndex engine move to Core. The Core record type changes Core, so
   rebuild with `jet build --profile dev Compiler -- --rebuild-core`. Run the
   comptime-lock and record cases, the Fmt and memo UI snapshots, and
   `jet test Tests/Guards`.
3. **Stage 2, sema refusals.** Admission table, new codes, snapshots, and R6,
   R7, R10. Stages 2 and 3 land in one batch, so no state ships in which B1's
   field is registered but does nothing.
4. **Stage 3, runtime.** Recorder (R4), store (R13), the off-switches (R14),
   and cases R8–R12 on O0/O1/O2.
5. **Stage 4, docs and example.** Docs, the example (R18), and web per B4.
6. **Close gate.** The feature cases per tier, repo-wide
   `jet check --keep-going`, and `jet test Tests/Guards` on the
   batch compiler, with zero new failures against the last full-suite
   baseline.
