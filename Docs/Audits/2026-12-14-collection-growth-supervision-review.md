# Design & Verification Review: failed List growth, failure-mutation reasoning, supervision

Date: 2026-12-14. Tree: `dev@743ace5c7a0` ("dev: Batch-21 …"). Probe compiler:
the Batch-21 ship binary, `jet@a0.0.47#c2e7ddafac0121ca37ca7bd8c0a41a742606749462ee45ac361969e6c796c209`.
Its identity was never checked against `dev@743ace5c7a0`.

**Every probe result below (§1.3, §2.3, §3.3) is unverified.** A second, fresh-context reviewer could not reproduce the starting point with the installed `jet a0.0.47 (b818104241, 2026-12-06)`: under a refuse-all `#Context(allocator:)`, even `[Int].try_push` aborted with `memory allocation of 40 bytes failed` on O0, O1 and O2, before reaching `try_push`. So the binary used for the probes cannot be assumed to be this tree. The probe tables record what that binary printed. W1, W3 and W4 rerun each probe on the batch compiler and record that compiler's identity before any claim rests on it. Defects D1–D8 rest on the source locators cited with them, not on the probes.

Cards in scope:

* `#6314` c22: refused growth on a nonempty List.
* `#6640` c6: the "transfer" family in the reader/tool reasoning benchmark.
* `#6524`: service supervision and failure handling.

Prompt corrections:

* `#6640` is a G8 card, not G3/G2. `#6524` is G3.
* `#6524` is titled *Service supervision*. The prompt calls it "task supervision". The task-group supervisor (`core.tasks.SupervisedGroup`) is reviewed here as well, because it is one of the three restart mechanisms this card has to reconcile (§3.3).

Method:

* Every claim below rests on a file read in this tree, on a command shown with its result, or on a probe run with the binary above (unverified, see above).
* Probes were stdin scripts (`jet run -O0|-O1|-O2 -`), so no repository file was written.
* Cases that I found but did **not** run are marked "present, not run".
* Prior-art summaries come from the reviewer's knowledge of public documentation. I did not re-fetch them this session.

---

## 1. `#6314` c22: refused growth on a nonempty List

### 1.1 Criterion (verbatim)

> Exercise D-ALLOC-FAIL1 on a nonempty List, not just an error code (c8/c19). Under a controlled allocator force a real grow and refuse it. After catching AllocError, read the original length, order and values; then allow growth and append a fresh value exactly once. Count argument evaluations, moved-value cleanup and buffer releases: no implicit retry, leak or double drop. Include successful growth without refusal as control on O0, O1 and O2. Keep the existing ownership and error contract.

What D-ALLOC-FAIL1=C ratified:

* One operation name, recoverable by default, with `?? panic` as the explicit stop.
* Failed growth leaves the collection unchanged.
* Evaluated arguments are never retried.
* Moved values and partial destinations are cleaned exactly once.
* Error construction, transfer and emergency rendering need bounded, nonallocating storage.

### 1.2 What the tree does today

| Fact | Evidence |
|---|---|
| Plain `push` growth cannot fail. It goes through `ir_list_grow_buffer(..., false, ...)`, then `jet_rt_alloc`/`jet_rt_alloc_value_grow`, which abort on refusal. | `Compiler/JetIR/Source/BuildRoutes.jet` `ir_list_slot` 163-189, `ir_list_append` 758-797; `Compiler/JetRuntime/Source/Alloc.jet` `alloc_need` 2628 ("Allocation failure is terminal SIGABRT") |
| `try_push`/`try_reserve` use a separate route. The header is stored only on success, and the source is copied first (`ir_list_hold`). | `BuildRoutes.jet` `ir_list_try_reserve` 806-916 |
| `try_reserve`'s error contract is stated in the code: `Err(AllocError)` "naming the requested bytes", computed as `additional` × stride. | `BuildRoutes.jet` 799-800 (comment), 845-846 |
| There are two growth policies. `push` uses `ir_list_growth(stride)` (first-block fill, 2c+step). `try_reserve` uses max(2c, required) with no step. | `BuildRoutes.jet` `ir_list_growth`, 806-916 |
| The fault hook is also checked on the **no-grow** branch (887-891) and the impossible-size branch (852-855). | `BuildRoutes.jet` |
| When a fresh pushed value is refused, it is dropped (`IROp.Drop`) **without `ir_close_fresh`**. | `BuildRoutes.jet` 899-901, compared with `ir_allocator_method` 1066/1127 (close, then drop) |
| The refusal record is built from an element-stride byte count and the static allocator text `"List"`. | `BuildRoutes.jet` `ir_alloc_refusal` 925-942 |
| On the legacy `#Context(allocator:)` route, the user allocator's own `AllocError` is thrown away (`!! return 0`). That route is a shim: "Stage-1 bootstrap bridge … Stage 2 deletes this shim". The `#Context(Allocator: ^a)` `#Effect` route already exists. | `Core/Mem/Mem.jet` `__allocator_handler` 806-823 (`!! return 0` at 816), shim comment 799-805, `#Effect(access: .Reads, action: "allocates memory")` at 792 |
| `String.try_push` and `Map.try_insert` refuse **only** through the fault hook. Their real growth (`ir_append`, `map.insert`) cannot fail. | `BuildRoutes.jet` `ir_string_try_push` 948-981; `Compiler/JetIR/Source/BuildMaps.jet` `jet_map_try_insert` 2564-2594 |
| Building the error record does not refuse under a cap (it uses `jet_rt_alloc_report`). It returns 0 when a stop is being delivered. Cloning the error uses the aborting `jet_rt_alloc`. | `Compiler/JetRuntime/Source/AllocError.jet` 14, clone 29-34; `Alloc.jet` `jet_rt_alloc_report` 2647; `Compiler/JetRuntime/Source/Scheduler.jet` `jet_scheduler_native_propagate` 795-799 |
| A user block must lie inside a registered `mem.Region`. When a stop is pending, `alloc_user_take` falls back to `alloc_try_reserved` on the heap. User-allocator diversion is off in checked mode (`alloc_class_limit == 0`). | `Alloc.jet` `alloc_user_take` 2467-2487, `alloc_user_need` |
| `try_*` twins of growth operations still exist. | `Compiler/JetIR/Source/RouteBuiltin.jet` 309-313 (try_with_capacity, try_push, try_reserve, try_insert, String.try_push), with `try_new` at 308 |

Existing coverage, and why none of it meets c22:

* `Tests/Cases/UnsafeAndRuntime/alloc_error_reaches_err.case`:
  * Uses an **empty** list with `try_reserve(4_611_686_018_427_387_903)`.
  * That request takes the impossible-size branch, so the allocator is never called.
  * It runs only on `jet run`, `--release` and debug builds, not on a per-tier O0/O1/O2 matrix.
* `Tests/Cases/AllocatorFamilies/counting_program_allocator_refuses_past_its_cap_and_takes_back_freed_bytes.case`: covers `try_with_capacity` on an empty list.
* `Tests/Cases/Context/ContextAllocatorBuildsWhatLeavesInItsDestination.fixture/placed.jet`: covers `try_push` on an empty list with a refusing allocator.
* `Tests/Run/CollectionsAndMethods/PushOwnElementAcrossGrowth.jet`: covers successful growth only.
* No case uses the `#Context(Allocator: ^a)` `#Effect` route: `git grep -l '#Context(Allocator:'` hits only `Core/Mem/Mem.jet`.
* **No test in the tree refuses a real grow of a nonempty list.**

### 1.3 Probe results (unverified)

These results come from the unverified binary named in the header. W1 reruns them on the batch compiler.

The probe used a "Gate" allocator:

* Backed by a `mem.Region` and installed with the legacy `#Context(allocator:)` route.
* Refuses any request ≥ a size threshold while its refusal budget is above zero.
* Counts blocks taken and given back.

A threshold allocator lets small requests through, so it masks the early-abort path that a refuse-all allocator hit in the second reviewer's run (header). W1 adds a refuse-all variant.

The element was `Tracked{id, label: String}`, which implements `Close` and prints `close {id}` for ids ≥ 1000. A 128-element list was built with `try_push`, then the next `try_push` was refused at the grow to 256 elements.

| Observation | O0 | O1 | O2 |
|---|---|---|---|
| The allocator saw a real grow request (8208 bytes) and refused it | yes | yes | yes |
| Length and order kept after refusal (128, ids 0..127) | yes | yes | yes |
| Argument evaluated exactly once (call counter 128→129) | yes | yes | yes |
| Next `try_push` succeeds once (len 129, counter 130) | yes | yes | yes |
| taken == given at exit | yes | yes | yes |
| `AllocError.requested_bytes` / `.allocator` | 32 / `"List"` | same | same |
| Refused fresh `Tracked{1000}` printed `close 1000` | **no** | **no** | **no** |
| Refused named binding (`Tracked{3000}`) closed once, at scope end | yes | yes | yes |
| Total allocator call count | 522 | 394 | 394 |
| Plain `xs.push(i)` under the same refusing Gate | `memory allocation of 4080 bytes failed`, exit 134 | not run | exit 134 |
| `String.try_push` ×1000 and `Map.try_insert` ×1000 inside `#Context(allocator: gate)` | never refused; the Gate's largest request was 112 B (String) and 56 B (Map) | n/a | n/a |

### 1.4 Defects (each becomes a criterion or a ruling, §4)

* **D1: Close skipped on refusal.** A fresh value refused by `try_push` is dropped without `Close`.
  * This breaks the "clean moved values once" guarantee for any value whose cleanup is `Close`, such as file handles or task groups.
  * Memory stays balanced, so leak counters miss it. Only a `Close` side effect shows it.
  * Root cause: `BuildRoutes.jet` 899-901 emits `IROp.Drop` with no `ir_close_fresh`.
* **D2: The error reports the stride-based request and `"List"`, not the refusing allocator's request and identity.**
  * Per the unverified probe, the caught `AllocError` reports 32 B and `"List"` while the Gate refused 8208 B. The source agrees: `ir_alloc_refusal` builds a new record from the stride count and the text `"List"`, and the legacy `__allocator_handler` discards the allocator's own error.
  * The stride-based number **is** the existing contract. The comment at `BuildRoutes.jet:799-800` defines the error as "naming the requested bytes", computed as `additional` × stride (845-846). c22 says "Keep the existing ownership and error contract".
  * So reporting the allocator's grown request instead is a **contract change, not a fix within the contract**. It needs a ruling from the orchestrator or the owner (§4, c22-b; §6 gate 6).
  * The allocator name is part of the same ruling. `AllocError`'s own Debug text reads "…refused by allocator `X`" (`Mem.jet` 26-62), which names an allocator identity, while `"List"` names the collection.
* **D3: String and Map do not grow through the user allocator, and their `try_*` forms cannot really refuse.**
  * This is direct evidence that `#6314` c3 is still open. c3 reads: "A user-written allocator backs List, Map and String: each grows, shrinks and frees through it, with examples whose golden output matches on O0, O1 and O2." c21 covers Lists only.
  * It also means a c22-shaped test for String or Map cannot be written today.
* **D4: Synthetic refusals.** The fault hook can refuse a `try_push` that needs no growth (887-891).
  * A fail-nth sweep therefore reports refusals that no allocator would ever produce.
  * That makes the fault schedule alone unfit as c22's evidence that "a real grow" happened.
* **D5: Two growth policies (I8).** `push` and `try_reserve` grow by different rules.
  * The c8 cutover merges the two routes, and that will silently change `push`'s capacity sequence.
  * It has to be decided before c8 lands, not discovered afterwards.
* **D6: Plain `push` aborts (c8 not built).** This is expected at this commit. It is recorded so c22's case is not mistaken for c8 evidence.
* **D7: The refusal path can still allocate.**
  * `jet_rt_handle_clone_alloc_error` uses the aborting `jet_rt_alloc` (`AllocError.jet` 29-34), so copying an `AllocError` near a cap can abort.
  * The supervisor's `Err(report.copy())` pattern (§3.3) is one such copy site.
  * This is a residual hole in D-ALLOC-FAIL1's rule that error construction, transfer and emergency rendering need bounded nonallocating storage: a copy is a transfer. It belongs on c19.
* **D8: Null record under a stop.** `jet_rt_record_new_alloc_error` returns 0 while a stop is being delivered (`AllocError.jet` 14).
  * This is the runtime-wide idiom, not a quirk of this path: `git grep -l -F 'jet_scheduler_native_propagate()' -- Compiler/JetRuntime` lists 84 files, and 76 of them use the exact `jet_scheduler_native_propagate() != I64{0}` test.
  * The idiom relies on the caller unwinding before user code reads the result. I did not prove that for this caller.
  * A negative test is required (N-W2-3).

### 1.5 Claims attacked

* *"`try_push` already meets c22."* No.
  * Per the unverified probe, length, order, single evaluation and balanced memory hold on three tiers. W1 reruns this.
  * D1 breaks "moved-value cleanup … no … double drop" in the cleanup direction, because `Close` never runs.
  * D2 does **not** break "keep the existing … error contract": the error matches today's stated contract. Changing it is the contract change in §1.4.
* *"A fault schedule (`#Test(faults: …)`) is enough control."* No.
  * The fault schedule can refuse a non-grow (D4), and the impossible-size path makes no allocator call.
  * A real grow is proven only when the allocator itself records the refused request. Keep fail-nth as a secondary sweep.
* *"Assert the allocator call totals."* No. In the unverified probe, totals varied by tier (522 vs 394).
  * Assert only tier-stable facts: taken == given, the count of requests ≥ threshold, length/order, argument-call counts, and `close` lines.
* *"Wait for c8 and write c22 on `push`."* No. c8 is a 27,821-site codemod, per the c8 census recorded on the card.
  * c22 on `try_push` today is the regression net that c8's cutover must keep green.
  * c8's codemod then rewrites it to `push`.
  * Record the c22 case on c8's binding cutover list (greenfield: no `try_*` survives).

### 1.6 Prior art

* **Rust `Vec::try_reserve`:**
  * Contents are unchanged on `Err`.
  * `TryReserveError` separates capacity overflow from allocator refusal and carries the requested `Layout`. That is one data point for the D2 ruling: Rust's error names the real request.
  * Plain `push` calls `handle_alloc_error`, which matches Jet before c8.
* **Zig `ArrayList`:**
  * `append` returns `error.OutOfMemory` with the list unchanged.
  * `errdefer` cleans partial work, which is the counterpart of Jet's `#Defer(.Err)`.
  * Allocators are explicit values, so a test allocator such as `FailingAllocator` fails the Nth call. That is the real-allocator control this review recommends over a global hook.
* **C++ `std::vector::push_back`:** the strong exception guarantee is conditional on nothrow move, so the guarantee depends on the element type. Jet must not inherit that; D-ALLOC-FAIL1 is unconditional.
* **SQLite fail-nth (`SQLITE_FAULT_INJECTION`, malloc tests):** sweeps every allocation index. The practice is right, but SQLite's sweep refuses at real call sites only, which is the D4 distinction.

### 1.7 Verdict

* Build c22 now on `try_push`, with fix D1.
* D2 is a contract change: it waits on a ruling from the orchestrator or the owner and does not block c22.
* Track D3 under c3, D7 under c19, and D5 as a pre-c8 criterion.
* The c22 case asserts the reported size and allocator under whichever contract stands when it lands, so a later D2 ruling shows up as a deliberate expected-output change.

---

## 2. `#6640` c6: transfer family for readers and tools

### 2.1 Criterion (verbatim)

> Add one matched transfer family to the existing c1/c2 reader and tool benchmark. Use runtime-selected entries with equal and distinct indices; compare rejection before writing, failure after a debit, and debit then restore with the same final balances as the first case. Publish the answer key and score disjointness, first source-level write (or none), escaping failure and resulting balances separately. Record reader accuracy/time and mechanical answers under the same peer protocol; distinguish unsupported answers from proved absence. Use existing checked access, not hypothetical syntax.

### 2.2 What exists

* **The "existing c1/c2 benchmark" does not exist.** `git ls-files 'Tools/Gauntlet/reasoning/*'` is empty, and c1–c5 are all open.
  * c6 is therefore blocked on c1/c2, or it has to be built as c1's first family.
  * Either way, c6 cannot be claimed as an "add to".
  * c1's proof is `git ls-files "Tools/Gauntlet/reasoning/*"`, so that directory is where the families go.
* **The runner already exists.** c4's and c5's proofs run `node Tools/Gauntlet/Harness/run.mjs --entry …`. Entries live under `Tools/Gauntlet/Entries/`, each known by the `name` in its `entry.json`.
  * `Tools/Gauntlet/Entries/SelfhostRun/` (entry `selfhost-run`) already checks reasoning captures against the `jet.selfhost.reasoning.capture.v1` schema (`Fixtures/capture-*.json`).
  * The schema file is `Tools/Perf/Selfhost/reasoning.schema.json`, also used by `Tools/Perf/Selfhost/Run.mjs`. It has explain/predict/modify/derive tasks with `evidenceClass` machine/model/human, and no accuracy, time or peer scoring.
  * c5 forbids "a second registry or runner". So c1 registers a harness entry and either extends this schema or replaces it in the same change (greenfield). It never adds a runner beside the harness.
* **Mechanical answers available today:** `jet inspect footprint <file.jet:line[-line]>` (reads/writes/takes, with `--json`) and `jet inspect impact`.

### 2.3 Probes: the three variants in shipped syntax (unverified)

These results come from the unverified binary named in the header. W4 reruns them on the batch compiler.

I ran three functions over `accounts: ^[Int]` with runtime `from`/`to`, on O0, O1 and O2. Results were identical on all three tiers.

* **A. Reject before writing:** guards, then `accounts[from] -= amount`, then `accounts[to] += amount`.
* **B. Debit, then fail:** debit first, then `return Err(...)` when `from == to` or the credit would exceed the limit.
* **C. Debit, then restore:** debit followed by `#Defer(.Err) { accounts[from] += amount }` (shipped: `Examples/Memory/DeferOutcomes.jet`), or an explicit restore before `return Err`.

Results, starting from `[50, 95, 10]` with amount 10:

* `from=2,to=1`: A gives Err, `[50,95,10]`; B gives Err, `[50,95,0]`; C gives Err, `[50,95,10]`.
* `from=1,to=2`: all three give Ok, `[50,85,20]`.
* `#Defer(.Err)` variant C with equal indices (`from=to=0`): Err, `[50,95,10]`.
* `#Defer(.Err)` variant C with distinct indices (`from=1,to=0`): Ok, `[60,85,10]`.

If they reproduce, these confirm the criterion's matched-final-balance property: A and C agree, and B differs.

Syntax notes found by probing:

* A unit fallible function is spelled `fn(...) TransferError!`.
* `-> Unit TransferError!` is rejected with `Jet.InvalidStatement`.

What the tools answer today:

* `footprint` gives the same answer for A, B and C over the whole function: `reads from, to, amount | writes ^accounts`.
* Per line it is useful: line 8 (the A guard) gives `reads from, to`, while the first B line gives `writes ^accounts`. So **"first source-level write" is mechanically answerable** by scanning lines in order.
* **Disjointness is unsupported by `footprint`.** Writes are reported at the root (`^accounts`), not per place (`accounts[from]` vs `accounts[to]`).
  * Sema does answer a related question conservatively. `mem.swap(^accounts[from], ^accounts[to])` is rejected on O0 and O2 with `Jet.UseWhileWriteActive` for any runtime indices.
  * Two live write places therefore never alias, but that is proved by rejecting the program, not by any index analysis.
  * The answer key must mark "tool: unsupported" for the dynamic `from == to` question. It must not record "proved disjoint".
* **Escaping failure** is partly answerable. The signature carries `TransferError!`, but `footprint` lists no `effects`/return-site entries for the `Err` paths, so "does B escape after a write?" is unsupported mechanically.

### 2.4 Claims attacked

* *"Use existing checked access."* This holds. Indexing, `^` parameters, `#Defer(.Err)` and the `UseWhileWriteActive` rejection are all shipped. No new syntax is needed.
* *"Score disjointness separately."* Separate scoring needs an answer key that lets a reader say "may alias when `from == to`". If the key only records "aliases / does not alias", a correct reader answer has nowhere to go.
* *"Mechanical answers under the same peer protocol."* Peers (c1 names Rust, Go, Python, TypeScript, Zig and C++) have to answer the same four questions with their own shipped tools. "No tool exists" must be scored as unsupported, distinct from a tool that proves absence.
  * This is the criterion's own rule, and the schema needs an explicit `unsupported` value.

### 2.5 Prior art

* Rust's `get_many_mut`/`split_at_mut`: disjointness proved by runtime check or split.
* Zig `errdefer`: the counterpart of `#Defer(.Err)`.
* Database transfer examples (the classic `BEGIN … ROLLBACK`) are the source of the A/B/C framing.
* Program-comprehension studies time readers on predict-output tasks. The c1 protocol needs fixed per-item time caps for timing to be comparable.

### 2.6 Verdict

c6 can be **designed now** and **built only as part of c1**:

1. The family source and its answer key are drafted (§2.3); W4 confirms the balances on the batch compiler.
2. The scoring schema needs `unsupported` vs `proved_absent` per question.
3. The tool-gap criterion is real: `footprint` lacks place-level writes and return-site facts. Owner question: is closing that gap in scope for `#6640` or a new tooling card? Do not narrow c6 to "tool answers what it can".

---

## 3. `#6524`: service supervision and failure handling

### 3.1 Criteria status (open on Tower; evidence in tree)

| Crit. | Required proof | In tree | Status |
|---|---|---|---|
| c1 Service record fields | `Service/record_fields_*` | none. No `Service: struct` in `Core/`; the `Service: struct` hits are user types in `Examples/Data`/`Examples/Serde` | **gap** |
| c2 readiness, port/socket conflict, dependency cycle | `Service/supervisor_readiness_*`, ui `service_dependency_cycle` | `Tests/Cases/Service/supervisor_readiness_separates_start_from_ready.case`, `…_address_conflict_is_typed.case`, `Tests/UI/service_dependency_cycle.{jet,stderr}` | present, not run |
| c3 bounded restarts/backoff/debounce/readiness/generation/failure | `Service/bounded_*` | 8 cases: `bounded_restart_budget_stops_after_max`, `bounded_restart_policy_outside_its_range_is_refused`, `bounded_readiness_wait_ends_at_its_deadline`, `bounded_watch_debounce_coalesces_a_burst`, `bounded_watch_restart_budget_exhausts`, `bounded_watch_tree_past_its_entry_limit_is_refused`, `bounded_generation_limit_refuses_a_start`, `bounded_failure_text_is_cut_to_its_limit` | present, not run |
| c4 start/stop order, process-tree cleanup, SERVICEAUTH failure path, no second scheduler | `Service/process_tree_cleanup*` | `process_tree_cleanup_on_stop.case`, `process_tree_cleanup_on_cancel.case` | cleanup present, not run. Start/stop order, the SERVICEAUTH failure path and the "no second scheduler" structural proof are not located: **gap** |
| c6 `tasks.pipeline(...)` | golden `Concurrency/Pipeline` | no `pipeline` in `Core/Tasks`. `Examples/Concurrency/Parallel/Pipeline.jet` is a channel fan-in, not this API | **ballot-blocked** (spelling) |
| c7 `restart:` field, delete `set_restart` | `Service/restart_intensity_*` | `set_restart` alive at `Core/Service/Service.jet` 619, 1079 | **ballot-blocked**, plus the I8 defect below |
| c8 `Service{ run: outputs.api }` | jetpack case + UI | none | **gap** (D-SERVICE-WORD1=A unbuilt) |

### 3.2 Three restart mechanisms for one meaning (I8 defect)

| Surface | Spelling | Evidence |
|---|---|---|
| Task groups | `tasks.RestartPolicy{limit: Int{3}, window: Duration{60s}, backoff: Duration{0ms}}`, one-for-one only, restart on `Err`, panic or blown deadline but not on normal return | `Core/Tasks/Tasks.jet` 786-790, `SupervisedGroup` 860-937, attempt loop 1078-1095 |
| In-process service tree | `ServiceRestart.{OneForOne, OneForAll, RestForOne}` via `set_restart`, plus `set_restart_policy(limit:, window:, backoff:)` | `Core/Service/Service.jet` 619-641, 891-895, 1079-1090 |
| Jetpack services | `restart: .Never` / `.OnFailure{max:, backoff_ms:, exponential:}` / `.Always{max:, backoff: .Exponential}` | `Jetpack/EnvModel/Source/ModuleEval/Plans.jet` 287, `DevServiceEval.jet` 386-408, 489-491 |

The three surfaces disagree on:

* the bound's name (`limit` vs `max`)
* units (`Duration` vs `backoff_ms: Int`)
* whether a window exists at all (Jetpack has none)
* whether backoff is fixed or exponential
* which strategies are available
* whether the per-child restart type is a choice at all

They also mix two axes. Jetpack's `Never`/`OnFailure`/`Always` is not a strategy. It is OTP's per-child restart **type**: `Never` is `temporary`, `OnFailure` is `transient` (restart only on abnormal exit) and `Always` is `permanent`. `SupervisedGroup` hard-codes the `transient` type (a normal return ends the loop at `Tasks.jet` 1084 and 1095). The service tree's `ServiceRestart` is the strategy axis (`one_for_one`/`one_for_all`/`rest_for_one`).

c7's proposed `restart: .OneForOne(max:, within:)` would be a **fourth** spelling, and it covers only the strategy axis.

Verdict: c7's ballot must offer **one Core restart-policy value** with every axis: **strategy + intensity + window + backoff + per-child restart type**, used by all three surfaces. F2 (§3.3) collapses into the restart-type axis: `OnFailure`/`transient` already means "restart on any `Err` or panic", so there is no separate Transient-aware option to ballot.

Its cutover list must cover every hit of `git grep -n -E 'RestartPolicy|set_restart|ServiceRestart|restart_one_for|restart_rest_for|supervised_group'`, plus the Jetpack `restart:` spellings:

* Core:
  * `Core/Tasks/Tasks.jet` `RestartPolicy`
  * `Core/Service/Service.jet` `set_restart`/`set_restart_policy`/`restart_one_for_*`
* Compiler and runtime:
  * `Compiler/JetBackend/Source/CoreEnumABI.jet:120`
  * `Compiler/JetFoundation/Source/Registry/RuntimeCExports.jet:2233-2235` (generated: regenerate with `jet Tools/Agent/RuntimeGenerators.jet`, then verify with `--check`)
  * `Compiler/JetFoundation/Source/Registry/RuntimeHandles.jet:182,315`
  * `Compiler/JetFoundation/Source/Registry/RuntimeLayouts.jet:261`
  * `Compiler/JetRuntime/Source/ServiceEnums.jet:23-31`
* Rows and tools:
  * `Compiler/Prelude/Core.rows` 258-259 (`core.service`) and 268-269 (`core.tasks`). The file is generated: regenerate with `jet Tools/Agent/CoreRows.jet --write`, then `--check`.
  * `Compiler/Prelude/CoreUnits.rows` 144
  * `Tools/Agent/CoreRows.jet:134`
  * `Tools/Agent/core-coverage-ratchet.json:2301`
* Jetpack:
  * `Jetpack/EnvModel/Source/ModuleEval/Plans.jet` `RestartPolicy` (287)
  * `Jetpack/EnvModel/Source/ModuleEval/DevServiceEval.jet` 386-408, 489-491
  * `Jetpack/CLI/Source/Env/EnvInfo.jet` 75-76, 127-128
  * `Jetpack/Services/Source/Supervisor/Lifecycle.jet` 419
  * `Jetpack/Services/Source/Supervisor/Resolve.jet` 204-219
  * `Jetpack/EnvModel/Tests/ModuleEvalEnv.jet` 11, 571, 576
  * `Jetpack/Services/Tests/Services.jet` 294
  * `Jetpack/CLI/Tests/ServicesProcess.jet` 124
* Docs:
  * `Docs/Spec/Reference/core-library.md` 3398-3400, 3574
  * `Docs/Spec/Reference/jetpack-epoch5.md` 441
  * `Docs/Proposals/Jetpack/portable-platform-specification.md` 3927, 3955
  * The dated `Docs/Research` hits are history and stay as they are.
* Cases and fixtures:
  * `Tests/Cases/Concurrency/group_restart_policy.case` and `group_cancel_stops_restarts.case`, with their `Group*.fixture` directories
  * `Tests/Cases/Service/restart_policy_limit_window_backoff.case` and `restart_policy_window_expiry_and_strategies.case`, with their `RestartPolicy*.fixture` directories
  * `Tests/Cases/Service/bounded_restart_budget_stops_after_max.env.template` and `bounded_restart_policy_outside_its_range_is_refused.{max,backoff}.template`
  * `Tests/Cases/JetpackServices/ServicesRestartExhaustionCleansState.fixture/env.jet`
  * `Tests/Cases/CoreLib/Fixtures/CorePreludeValuesRender/fixture.jet`
  * `Tests/Cases/CoreLibNet/NetHTTPServicePolicyTestsPass.fixture/main.jet`
  * `Tests/Cases/ServicesRuntime/ServiceRuntimeExportsTypedCountersOnAllTiers.fixture/main.jet`
* Conformance and closed lists:
  * `Tests/Conformance/Corpus/Core/Service/restart_one_for_one.jet`, `restart_one_for_all.jet`, `restart_rest_for_one.jet` and `tree_with_strategy.jet`
  * `Tests/Conformance/fixture-bindings.tsv`
  * `Tests/Guards/closed_lists/kernel.tsv`

This is an owner gate (public API). Workers must not pick the spelling.

### 3.3 Failure handling in `SupervisedGroup`

Probe (unverified; W3 reruns it on the batch compiler): a worker whose body returns `try_reserve(huge)!`, under `RestartPolicy{limit: 2, window: 5s, backoff: 1ms}`. O0 and O2 behaved the same:

* 3 attempts were made.
* The group failed with ``worker `grow` exhausted restart limit (2 in 5000ms): memory allocation refused``.

Findings:

* **F1: The typed error is flattened to text.** `Tasks.jet` 1085 stores `failure.debug()`, and `GroupFailure.RestartExhausted.last_failure` is a `String` (795).
  * The caller cannot match on `AllocError` or on a domain error.
  * In the probe, even the Debug text lost the byte count. It printed "memory allocation refused", not `AllocError`'s "memory allocation of N bytes refused by allocator …", so the error had already passed through the generic `Err` conversion.
  * This matters for `#6640`'s "escaping failure" question and for D2.
* **F2: `Transient` must not enter the restart predicate; F2 collapses into the restart type.** `AllocError`'s and `GroupFailure`'s `transient()` both answer false (`GroupFailure` 823-834), and the supervisor restarts every failure up to the limit without reading them.
  * Making the restart decision read `Transient` is ruled out by ratified law, not left open as an I8 question. D-ERR-TRANSIENT-MARK1 says Transient "feeds #Retry … never grants permission to replay". D-TRANSIENT-SUBCASES1 says "the condition may clear … not idempotent".
  * A supervisor restart re-runs the body, which is a replay. So a Transient-gated restart contradicts both rulings.
  * The OTP behavior people reach for here, "restart only on abnormal exit", is the per-child restart type `transient`, which is Jetpack's `OnFailure` and `SupervisedGroup`'s fixed behavior today: restart on any `Err`, panic or blown deadline, never on normal return. It already exists on the restart-type axis of the c7 ballot (§3.2).
  * Any option that restarts only on `Transient` errors must be named on the ballot as an amendment to D-ERR-TRANSIENT-MARK1 and D-TRANSIENT-SUBCASES1.
* **F3: Panics are restarted; aborts are not.**
  * `.Err(.Panicked(reason))` is restarted (1090).
  * Allocation failure in plain `push` is an abort (exit 134 in the unverified probe of §1.3; `alloc_need` is "terminal SIGABRT" in source), which takes the whole process and every supervisor down.
  * Until `#6314` c8 lands, supervision cannot contain memory refusal except through `try_*`. This interplay must appear on c8's acceptance as a case: a supervised worker whose `push` is refused restarts instead of killing the process.
* **F4: Restart bookkeeping is sound for the window.** Restart timestamps are pruned to the window, and the limit check is `restarts.len() >= limit` (1098-1116). This matches the doc comment. Backoff is fixed-interval, and there is no exponential option, unlike Jetpack.
* **F5: Cancel during backoff is not shown to be prompt.** `time.sleep(policy.backoff)` (1119) is followed by a `supervised_stopped` check at the loop head.
  * `Tests/Cases/Concurrency/group_cancel_stops_restarts.case` (`GroupCancelStopsRestarts.fixture`) exists with backoff 15 ms. It is present, not run.
  * No case uses a backoff long enough to prove the sleep itself is interrupted.
* **F6: Allocation refusal under a stop is unproven** (D8). A worker canceled while its allocation is refused may see a 0 record.

### 3.4 Prior art

* **Erlang/OTP `supervisor`:**
  * Strategies `one_for_one`/`one_for_all`/`rest_for_one`.
  * Intensity `MaxR` within `MaxT` seconds.
  * Per-child restart type `permanent`/`transient`/`temporary`.
  * Shutdown order is the reverse of start order.
  * This is the strongest model for c3, c4 and c7. It keeps one policy value per supervisor plus one restart type per child, which supports §3.2's verdict.
* **systemd:**
  * `Restart=on-failure`, `RestartSec=`, `StartLimitBurst=`/`StartLimitIntervalSec=` (intensity/window).
  * `Type=notify` readiness, which matches c2's start ≠ ready.
  * `KillMode=control-group` (process-tree cleanup via cgroup), which matches c4.
* **s6/runit:** readiness fd notification; supervision trees as directories.
* **Kotlin `SupervisorJob` / structured concurrency:** a child failure does not cancel its siblings. Jet's `SupervisedGroup` does cancel siblings when the budget is exhausted, which matches OTP intensity semantics.

### 3.5 Verdict

* c2/c3 and c4-cleanup look built. They need a recorded run on the batch compiler before anyone claims them.
* c1, c8 and the rest of c4 are real gaps.
* c6/c7 wait on the ballot, and the c7 ballot must be widened to unify all three restart mechanisms across all five axes.
* F1, F3, F5 and F6 are new criteria. F2 is folded into the c7 ballot's restart-type axis.

---

## 4. Criteria, rulings and ballots to attach (orchestrator files; workers do not write Tower)

On `#6314`:

* **c22-a (D1):** A value whose cleanup is `Close`, refused by a growth operation, is closed exactly once, on O0/O1/O2.
* **c22-b (D2): contract change, needs a ruling from the orchestrator or the owner before it is attached.** Should the caught `AllocError` report the refusing allocator's own requested byte count and identity, instead of today's stated contract (`additional` × stride and `"List"`, `BuildRoutes.jet:799-800`)? c22 says "Keep the existing ownership and error contract", so this is not a plain criterion.
* **c19-x (D7):** Cloning or copying an `AllocError` under an exhausted cap neither aborts nor allocates from the capped allocator.
* **c8-x (D5):** Before cutover, `push` and `try_reserve` share one growth policy. The chosen capacity sequence is pinned by a test.
* **c8-y (F3):** A supervised worker whose plain `push` is refused restarts under its policy. The process does not exit 134.
* **c3-x (D3):** `String` and `Map` growth under a user allocator reaches that allocator, and a real refusal reaches `try_push`/`try_insert`.
* **fault-x (D4):** The allocation fault hook refuses only at real allocator calls. A no-grow `try_push` is never refused by it.

On `#6640`:

* c6 is sequenced into c1 (no c1/c2 tree exists).
* c1's families live under `Tools/Gauntlet/reasoning/` and run through a registered `Tools/Gauntlet/Harness/run.mjs` entry, not a second runner (c5).
* The scoring schema carries `unsupported` vs `proved_absent` for each question.
* Owner question: does `#6640` own place-level `footprint` writes and `Err` return-site facts?

On `#6524`:

* **c7 ballot widened (§3.2):** one Core restart-policy value across tasks, the service tree and Jetpack, covering strategy, intensity, window, backoff and per-child restart type, with the cutover list above.
* **F1:** `GroupFailure.RestartExhausted` keeps the last failure typed (owner gate: public API shape).
* **F2:** no separate criterion. It is the restart-type axis of the c7 ballot. A Transient-gated option appears on that ballot only as a named amendment to D-ERR-TRANSIENT-MARK1 and D-TRANSIENT-SUBCASES1.
* **F5:** cancel interrupts the backoff sleep within a bounded time.
* **F6:** refusal under cancel ends as `Canceled` or as a complete `AllocError`, never a crash.

---

## 5. Worker briefs (disjoint paths)

At most 3 workers run at once, sharing one worktree. No worker builds the compiler; the orchestrator runs one batch build. The briefs use disjoint paths, apart from one handoff for `ir_alloc_refusal` (W2 → W1), which happens only after the D2 ruling.

Tiers are `step:` lines inside each `.case` file (`step: jet run -O0 main.jet`, then `-O1` and `-O2`), never flags to `jet test`. Where a case applies to web, it follows `Tests/Cases/Context/context_allocator_serves_block_lists_lent_to_callees.case`: `requires: tool:node`, then `step: jet build --target web main.jet` and `step: node .jet/build/app.js`, with the same expected stdout.

### W1: c22 case and Close-on-refusal fix (`#6314` c22, D1, D4)

Files:

* `Compiler/JetIR/Source/BuildRoutes.jet`: only `ir_list_try_reserve` 806-916 and `ir_alloc_refusal` 925-942.
* New case `Tests/Cases/AllocatorFamilies/refused_growth_keeps_a_nonempty_list.case`, with its fixture directory `Tests/Cases/AllocatorFamilies/RefusedGrowthKeepsANonemptyList.fixture/`.
* New case `Tests/Cases/AllocatorFamilies/refuse_all_allocator_reaches_try_push.case`, with `Tests/Cases/AllocatorFamilies/RefuseAllAllocatorReachesTryPush.fixture/`.

Work:

1. Emit `ir_close_fresh`, then the drop, on the refusal branch (899-901), following `ir_allocator_method` 1066/1127.
2. Remove the fault-hook check from the no-grow branch (887-891).
3. Rerun the §1.3 probe on the batch compiler and record the compiler identity (`jet --version`) beside the results. Report any difference from §1.3 to the orchestrator before writing expected output.
4. Write the threshold case. It uses a Gate allocator in `#Context(allocator:)` (Region-backed, size threshold, refusal budget, taken/given counters), with `step:` lines for O0, O1, O2 and web:
   * Build 128 `Tracked` elements, then refuse a `try_push` of a fresh `Tracked{1000}`.
   * Assert len 128 and ids 0..127 in order.
   * Assert argument calls increased by exactly 1.
   * Assert `close 1000` printed once.
   * Lift the refusal, push `Tracked{1001}` once, and assert len 129.
   * Assert taken == given at exit.
   * Assert that exactly one request ≥ threshold was refused.
   * Assert `requested_bytes` and `allocator` under today's contract (stride count and `"List"`).
   * Add a control run with no refusal.
5. Write the refuse-all case: an allocator that refuses every request, installed with `#Context(allocator:)`, around `[Int].try_push` on an empty list and on a nonempty list built outside the block. Expected on every tier: `try_push` returns `Err(AllocError)` and the program continues. An abort before `try_push` is reached (the second reviewer's `memory allocation of 40 bytes failed`) is a defect to report, not an expected output.
6. Web: c22 names O0, O1 and O2; the web steps are there for I9, because `#Context(allocator:)` already runs on web in the context-allocator case. If web refuses either case with a registered diagnostic, record that code in the case and report it; an unregistered failure goes to the orchestrator as an I9 gap.
7. Only after the D2 ruling and W2's propagation: pass the runtime's refusal record into `ir_alloc_refusal`, and change the expected `requested_bytes` and `allocator` as the ruling says.

Negative tests:

* **N-W1-1:** A named binding passed to a refused `try_push` is not consumed. It closes once, at scope end (no double `close 3000`).
* **N-W1-2:** A `try_push` with spare capacity under an active fault schedule never fails (D4).
* **N-W1-3:** The impossible-size `try_reserve` on a nonempty list makes **zero** allocator calls, returns Err, and leaves the list unchanged.
* **N-W1-4:** Plain `push` under the refusing Gate still exits 134. This records that c8 is not built and that the case must flip when c8 lands.
* **N-W1-5:** No test asserts total allocator call counts (they differed by tier in the probe).
* **N-W1-6:** The refuse-all allocator reaches `try_push`: no abort happens before the operation under test.

Proof: `jet test Compiler --profile cases --filter AllocatorFamilies/refused_growth_keeps_a_nonempty_list` and `jet test Compiler --profile cases --filter AllocatorFamilies/refuse_all_allocator_reaches_try_push` on the batch compiler. Each case carries its O0, O1, O2 and web steps; record the compiler identity with the result.

### W2: AllocError storage and identity on the Effect route (`#6314` D7, D8; D2 after its ruling)

Identity propagation goes on the `#Context(Allocator: ^a)` `#Effect` route only (I8). The legacy `#Context(allocator:)` route runs through `__allocator_handler`, which `Mem.jet` 799-805 calls a "Stage-1 bootstrap bridge" that Stage 2 deletes; W2 does not extend it.

Files:

* `Core/Mem/Mem.jet`: the `#Context(Allocator: ^a)` `#Effect` route (`#Effect(access: .Reads, action: "allocates memory")` at 792) and the code it calls. `__allocator_handler` 806-823 is read, not extended.
* `Compiler/JetRuntime/Source/Alloc.jet`: `alloc_user_take`/`alloc_user_need`.
* `Compiler/JetRuntime/Source/AllocError.jet`.
* New cases under `Tests/Cases/AllocatorFamilies/`: `alloc_error_copy_at_an_exhausted_cap_does_not_abort.case` and `canceled_task_with_a_refused_allocation_ends_cleanly.case`, each with its `PascalCase` fixture directory; after the D2 ruling, `effect_route_refusal_names_its_allocator.case`.

Work:

1. First, confirm that List growth on the Effect route reaches the user allocator. No case uses that route today (`git grep -l '#Context(Allocator:'` hits only `Core/Mem/Mem.jet`). If List growth does not reach the user allocator on that route, stop and report the gap to the orchestrator: it is a c3 gap, not W2's to fill.
2. Make `jet_rt_handle_clone_alloc_error` use reserve storage instead of the aborting `jet_rt_alloc` (D7).
3. Prove D8 for this caller: a task canceled while its allocation is refused unwinds before user code reads the record.
4. Only after the D2 ruling, and only on the Effect route: keep the refusing allocator's `AllocError` in bounded storage that does not allocate, and expose it to the IR refusal route. W1 makes the one `ir_alloc_refusal` call change.

Negative tests:

* **N-W2-1 (after the D2 ruling, Effect route only):** A refusal by `mem.Counting.over(mem.Heap, cap:)` reports what the ruling says: the cap allocator's name and the real request size, or today's contract.
* **N-W2-2 (both routes):** Copying the caught error 1000 times at an exhausted cap does not abort.
* **N-W2-3 (D8/F6, both routes):** A task canceled while its allocation is refused ends as `Canceled` or with a complete `AllocError`. Reading `requested_bytes` never faults.
* Cases on the legacy route assert only route-independent properties (no abort, no fault, unchanged collection). They never pin allocator identity.

Web: each W2 case carries the web steps. If the Effect route or task cancelation refuses on web with a registered code, the case records it; otherwise report the I9 gap.

Proof:

* `jet test Compiler --profile cases --filter AllocatorFamilies/alloc_error_copy_at_an_exhausted_cap_does_not_abort` and `--filter AllocatorFamilies/canceled_task_with_a_refused_allocation_ends_cleanly` (later also `effect_route_refusal_names_its_allocator`), with their O0, O1, O2 and web steps;
* the existing `alloc_error_reaches_err.case` and `counting_program_allocator_…case`, unchanged and green.

### W3: Restart-mechanism inventory and supervision negatives (`#6524`, no spelling choices)

Files: new cases only, under `Tests/Cases/Concurrency/`:

* `supervised_cancel_interrupts_backoff.case`, with `SupervisedCancelInterruptsBackoff.fixture/`
* `supervised_refused_growth_restarts.case`, with `SupervisedRefusedGrowthRestarts.fixture/`

Work:

1. Rerun the §3.3 probe on the batch compiler and record the compiler identity beside the result.
2. Write the two cases, with `step:` lines for O0, O1 and O2.
3. Web: no Concurrency case runs on web today (`git grep -l 'target web' -- 'Tests/Cases/Concurrency/*.case'` is empty), and I found no registered web refusal for tasks in `Compiler/Prelude/Diagnostics.jet`. Add the web steps to both cases. If they match the golden, keep them; if web fails with a registered code, record it; an unregistered failure goes to the orchestrator as an I9 gap.
4. Run, and record the results of, the present-but-unrun `#6524` cases on the batch compiler: `Tests/Cases/Service/{supervisor_readiness_*,bounded_*,process_tree_cleanup_*}.case`, `Tests/Cases/Concurrency/group_cancel_stops_restarts.case` and `Tests/UI/service_dependency_cycle`.
5. Draft the widened c7 ballot text from §3.2 for the orchestrator, with all five axes and the F2 collapse.

Negative tests:

* **N-W3-1 (F5):** `RestartPolicy{backoff: 10s}`; cancel 50 ms after the first failure. `wait()` returns `.Err(.Canceled)` within 1 s, and there is no second attempt.
* **N-W3-2 (F3):** A `try_reserve` refusal in a worker restarts exactly `limit` times, then fails the group, and siblings are joined. A plain-`push` variant is recorded as exit 134 until c8.
* **N-W3-3 (F1):** The test asserts today's text-only `last_failure`, so a typed change shows up as a deliberate expected-output change.
* **N-W3-4:** `limit: 0` fails on the first failure with no restart. A negative `window` is treated as 0 (1098).
* **N-W3-5 (F2):** A worker that returns normally is not restarted, and a worker whose error answers `transient() == true` is restarted exactly like one that answers false.

Proof: `jet test Compiler --profile cases --filter Concurrency/supervised_` on the batch compiler (each case carries its tier and web steps), plus the recorded Service, Concurrency and UI results and the compiler identity.

### W4: `#6640` c1 skeleton with the transfer family first (after the orchestrator confirms c1 scope)

Files:

* new `Tools/Gauntlet/reasoning/`, c1's proof path: the Jet sources and the family directory `transfer/`
* new `Tools/Gauntlet/Entries/<Name>/entry.json` (with its `check.jet` and expected output, following `Tools/Gauntlet/Entries/SelfhostRun/`): one harness entry for the reasoning benchmark, not one per family
* `Tools/Perf/Selfhost/reasoning.schema.json`: extend it in place, or migrate it (greenfield; one registry per c5), together with `Tools/Gauntlet/Entries/SelfhostRun/` if the schema moves

Work:

* Rerun the §2.3 probes on the batch compiler and record the compiler identity before the answer key is written.
* Variants A/B/C from §2.3, with runtime seeds covering `from == to` and distinct indices.
* An answer key that scores four questions separately: disjointness, first write line or none, escaping failure, final balances.
* `answer` ∈ {value, `unsupported`, `proved_absent`}.
* Mechanical answers taken from `jet inspect footprint --json`, per line.
* Register the harness entry, so the family runs through `node Tools/Gauntlet/Harness/run.mjs --entry <name>`. Never add a runner beside the harness.
* Peer programs follow c1's peer set: Rust, Go, Python, TypeScript, Zig and C++.

Negative tests:

* **N-W4-1:** A tool answer of "disjoint" for `from == to` scores wrong.
* **N-W4-2:** "No tool" scores `unsupported`, never `proved_absent`.
* **N-W4-3:** A and C must have identical final balances in the key. A key edit that breaks this fails the family's self-check.
* **N-W4-4:** Sources use no syntax outside `Compiler/JetFoundation/Data/Syntax/`. The family compiles on O0, O1, O2 and web.

Proof: `git ls-files "Tools/Gauntlet/reasoning/*"` names the transfer family; `node Tools/Gauntlet/Harness/run.mjs --entry <name>` passes and runs the family on O0, O1, O2 and web; the schema validates; the compiler identity is recorded.

W5 is not staffed. String and Map refusal routes (D3, c3-x) touch `BuildRoutes.jet` 948-981, which is W1's file. Queue D3 after W1 lands, with `BuildMaps.jet` 2564-2594 and its runtime callee in the same brief.

### Close gate for every brief

Each brief closes on its feature proof above plus the targeted close gate, on the batch compiler, with zero new failures against the last full-suite baseline:

* `jet check --keep-going` over the whole repository;
* `jet test Tests/Guards`.

---

## 6. Open owner gates (ballots and rulings, not worker decisions)

1. A single restart-policy value across tasks, the service tree and Jetpack, covering strategy, intensity, window, backoff and per-child restart type, plus its spelling (c7, widened).
2. The `tasks.pipeline` spelling (c6). Note the collision with the existing golden name `Examples/Concurrency/Parallel/Pipeline`.
3. A typed `last_failure` in `GroupFailure` (public API).
4. A Transient-gated restart option, only if someone wants it: it must be a named amendment to D-ERR-TRANSIENT-MARK1 and D-TRANSIENT-SUBCASES1. Otherwise F2 is settled by the restart-type axis of gate 1.
5. Whether `#6640` owns the `footprint` place-level and return-site extensions.
6. The `AllocError` contract on refused growth (c22-b, D2): today's `additional` × stride and `"List"`, or the refusing allocator's request and identity. The orchestrator or the owner rules.
