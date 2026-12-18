# Design review: unified minimized failure-replay bundle (#6060, criterion c14)

- Date: 2026-12-14
- Epoch: G2. Card: #6060, "Mutation testing and coverage-guided fuzzing for jet test".
- Criterion under review (c14): "Unified minimized failure-replay bundle: combine `#6060`
  input shrinking, `#6012` schedule replay, allocation-fault injection, and seeded
  service substitutes (never capturing raw `#Secret` values) into one deterministic
  replay artifact."
- Tree read: the review worktree, detached at `743ace5c7a0` (dev Batch-21). Tower read
  from the master checkout, read-only.
- Kind: pre-build design review (AGENTS.md "Design review before build"). This review
  writes no code and makes no Tower changes. Every new spelling below is a ballot option,
  not a decision.

## 1. Verdict (summary)

**GO, with conditions.** Build the bundle as **one choice tape**: an ordered record of
every decision the test harness itself makes (generated-input draws, task-order choices,
injected faults). Store it in the **existing fuzz-corpus record**. Never use a capture of
host inputs. One shrinker, guarded by a failure fingerprint, minimizes all segments. The
bundle holds no host-derived value of any kind, so "never capture a raw `#Secret`" is a
structural property of the type, not a filtering rule.

Rejected:

- Reusing `.jetproof-replay` (it conflicts with D-JREPLAY1 and is identity-locked to one
  build).
- A sixth replay format.
- Ambient substitution of host providers in tests (it conflicts with the ExplicitSimulation
  contract).

Blocking conditions:

1. Owner ballots B1–B4 and B6 settle the format, location, composition, seed and
   allocation-selector surfaces (section 7).
2. Four existing defects found in this review (G1–G4) are fixed inside the c14 build,
   because the bundle cannot be deterministic or minimized without them.
3. One privacy defect in `jet run --record` (G5) is carded separately, once for both this
   review and the secret-taint review. No c14 code may reuse that recorder until G5 is
   fixed.

## 2. Scope and authority

Order of authority (AGENTS.md):

1. The owner's latest instruction (this review task).
2. Ratified decisions:
   - D-TEST-MUTFUZZ1=A (#6060): `grade: generated`, corpus at `testdata/fuzz/<test>/`,
     "later runs replay them as ordinary rows".
   - D-TEST-SCHEDULES1=A (#6012): `#Test(..., reruns: N)`, replay by `--seed`.
   - D-TEST1: property tests, "replays the run under JET_PROP_SEED"
     (`Tests/Cases/TestingTiers/property_tests_generate_shrink_and_replay.case:1`).
   - D-JREPLAY1=A (`Docs/Spec/proof-replay-decisions.md`).
3. Specs:
   - `Docs/Spec/Reference/formatting-and-tests.md` L88–120 and L178–190.
   - `Docs/Spec/core-library-native-contract.md` (ExplicitSimulation, about L787–802).
4. The invariants: I1, I4, I7, I8, I9.

Sibling criteria on #6060 that constrain c14 (read from Tower in this session):

- c5 (open): shrunk failures are kept under the corpus directory, and "later runs replay
  them as ordinary rows".
- c8 (open): a planted parser crash is saved "as a regression case that later plain
  `jet test` runs replay".

c14 must therefore be the **same** record that c5 and c8 keep. A second artifact beside
it would break I8.

## 3. Verification evidence (read this session)

### 3.1 Input shrinking — `Compiler/JetRuntime/Source/TestProperty.jet` (770 lines)

- Every generated value is a bounded draw on one choice sequence
  (`jet_rt_test_property_draw` L130–144). A draw at or above its bound is clamped to
  `bound-1`. A replay prefix that runs out yields 0 (mode 1, header L40–41).
- `property_shrink` L252–299 works in two passes:
  - It deletes spans of size 8, 4, 2 and 1.
  - It then zeroes each choice, or binary-searches it lower.
  - Order is shortlex (`property_simpler` L116–127). The budget is
    `PROPERTY_SHRINK_RUNS` = 2000 (L52).
- **Defect G1 (slippage).** `property_try` L240–249 accepts a candidate when *any*
  unskipped failure occurs (`failed: trap_word(run) != 0 && skip == 0`, L244). Nothing
  checks that it is the *same* failure. A shrink can therefore slip from the original bug
  to a different one. Hypothesis guards against exactly this. The hardening reducer's
  ratified requirement (#6035 c49, "Reduction preserves the same mismatch") has no
  counterpart in the test shrinker.
- Seed:
  - `property_seed` L323: `JET_PROP_SEED`, otherwise fresh entropy.
  - The report prints `replay with JET_PROP_SEED=<seed>` (L395, L430). The same hint is
    echoed at `Compiler/JetCLI/Source/CLI/ProveReport.jet:1910`.
  - The report is parsed back by `Compiler/JetCLI/Source/CLI/TestOutcome.jet`
    L144–162, which attaches `seed` as an evidence attachment at L204 and L356.
- Keep channel: `property_keep` L614–635 appends `<test>\t<kind>\t<choices>` lines to
  `JET_FUZZ_KEEP`. Stored inputs replay first (`property_stored_entries` L487).

### 3.2 Corpus record — `Compiler/JetCLI/Source/CLI/TestFuzzCorpus.jet` (216 lines)

- Header: `JET_CLI_FUZZ_HEADER: "jet test fuzz v1"` (L31). A file holds that header and
  one choice line (`jet_cli_fuzz_input_choices` L83–90).
- Functions: root `jet_cli_fuzz_root` L45, reader `jet_cli_fuzz_stored` L104, writer
  `jet_cli_fuzz_keep` L155, row text `jet_cli_fuzz_replayed` L191.
- The format is spec text (`formatting-and-tests.md` L111–120). It is proven by
  `Tests/Cases/TestingTiers/fuzz_corpus_replays_as_rows.case`, which has fixture inputs
  that start with `jet test fuzz v1`.
- No `testdata/fuzz` tree is committed anywhere in the repo (glob returned none). The only
  migration surface is the fixtures and spec text.

### 3.3 Schedule replay — `Compiler/JetRuntime/Source/TestSchedule.jet` (1345 lines)

- The schedule is already a choice tape internally:
  - `schedule_choose` L361–384 reads a forced choice per depth from the array at state
    +80 and clamps it to `choices-1` (L372).
  - It records the chosen digit (+56) and the candidate count (+64).
  - The order number (the "seed") is only the mixed-radix encoding of that array
    (header L13–24, accumulator L380).
- Hard limits:
  - `SCHEDULE_DEPTH_MAX` 4096 (L61).
  - `SCHEDULE_SEED_LIMIT` 2^62 (L64). Past this limit every decision takes candidate 0
    (L365–367, flag +184). Orders that need deeper choices are **not addressable** by a
    seed.
  - `SCHEDULE_STEPS_MAX` 100000 (L66).
  - `SCHEDULE_STALL_NS` 2 s (L82). A stall lets every task go on unpaused.
- Parallel DFS reruns fork workers (`SCHEDULE_WORKERS_MAX` 4, L95;
  `schedule_parallel_reruns` about L992). The report prints `replay: <cmd> --seed <n>`
  (`schedule_report` L1306–1345, command from `NativeTests.jet:171`).
- Proof of today's contract: `Tests/Cases/TestSchedules/seed_replays_order.case`.

### 3.4 Fault injection

- `Compiler/JetRuntime/Source/FaultSchedule.jet` (124 lines):
  - One TLS schedule: a list of selector rows, one active row and one `fail_nth`
    (`fault_schedule_arm` L54–75).
  - Prefix matching by `fault_schedule_covers` L77–83.
  - Operation 0 is the allocation channel (L95–98).
- `Compiler/JetRuntime/Source/TestHarness.jet` `jet_rt_test_unit_faults` L75–135:
  1. A clean run counts each selector's checkpoints.
  2. Then, one rerun per (row, nth), single-fault exhaustive.
  3. The first failing injected run wins.
  4. `test_fault_report` L144 heads it with `fault injected: <selector> call <nth>`.
  - **The report carries no replay address.**
- **Defect G4 (allocation channel unreachable from tests).**
  - The allocation channel is armed only when `active == count` (FaultSchedule.jet L70).
  - The harness always arms `row < count` (TestHarness.jet L96 with -1, L111 with
    `row`).
  - Fallible allocation rails do consult the channel: `Alloc.jet` L2025, L2530, L2896,
    `MemStorage.jet` L221/L311/L378/L486, `Int.jet` L310, and the IR list-growth refusal
    in `BuildRoutes.jet` L854/L888/L964.
  - No test, case or example writes `faults: [Mem…]` (grep found none).
  - So today, "allocation-fault injection" is reachable only from the runtime fixtures
    (`Compiler/JetRuntime/Tests/Fragments.fixture/FaultScheduleTests.jet`), not from
    `#Test(faults:)`.
  - Not run: what `faults: [Mem.Alloc]` does today. My code-read inference is that it
    counts zero checkpoints and passes vacuously, because allocation never goes through
    selector text.
- The `faults:` marker parameter is registered as `TEST_FAULTS_PARAM`
  (`Compiler/JetFoundation/Data/Syntax/MathLayout.jet` L822–836), beside
  `TEST_RERUNS_PARAM`. Selectors are checked effect paths
  (`Compiler/JetFoundation/Source/Facts/TestArtifacts.jet` `checked_test_faults`
  L150–164).

### 3.5 I8 special cases between the three searches

- **Defect G2 (silent drop).** `Compiler/JetIR/Source/BuildTests.jet` `ir_test_unit`
  L649–662 is an if / else-if chain: `faults` wins, then `reruns`, then property/unit.
  A unit test that writes both `faults:` and `reruns:` silently loses `reruns:`.
- Sema (`Compiler/JetSema/Source/Sema/MarkerRules.jet`
  `sema_marker_rules_check_test_reruns` L1635–1647) rejects only property + `reruns:`
  (E0650, "one test does not search both at once"). It accepts faults + reruns.
- **Defect G3 (non-reproducible combination).**
  - Faults on a property test run the full property engine once per injected run
    (`test_fault_run` L137–140).
  - Each call re-seeds from fresh entropy unless `JET_PROP_SEED` is set (`property_seed`
    L323).
  - Result: the generated inputs differ between the clean run and each injected run, and
    the fault ordinal observed in the clean run need not match the injected run's input.
  - This is a correctness problem for the exhaustive fault search itself, not only for
    replay.

### 3.6 Seed and setting surface

- One `seed` row (`Compiler/JetFoundation/Source/Registry/TestSettings.jet:136`) carries
  two meanings:
  - the generated grade's base PRNG seed (`JET_PROP_SEED`); and
  - the order number a `reruns:` test replays (`JET_TEST_RERUN_SEED`).
  - Code: `TestSettingLayers.jet` L374–392, `Host.jet` L3886–3892,
    `Core/Testing/Testing.jet:804–806`.
- Env registry rows: `Compiler/JetFoundation/Source/Registry/EnvironmentVariables.jet`
  L76 and L255. Names: `Compiler/JetEnvironmentNames/Source/EnvironmentNames.jet` L57
  and L415, mirrored in `Compiler/JetRuntime/Source/EnvironmentNames.jet` L57 and L419.
  Docs: `Docs/Spec/Reference/environment.md` L110 and L330.
- Other rows: `corpus` (L140, Path) already names "the fuzz corpus directory … that
  every run replays". `record` (L142) records a named replay. `shuffle` (L92) is a third
  seed (test order). There is no `mutate` row yet (c3, open).

### 3.7 Existing replay and repro formats (I8 inventory)

There are already five replay or repro artifacts. c14 must not add a sixth.

| Artifact | Code | Meaning |
|---|---|---|
| `jet test fuzz v1` corpus file | TestFuzzCorpus.jet | one input's choices; replayed by every run |
| `.jetproof-replay` (JREPLAY) | ProveReplay.jet (3609 lines) | host-input capture bound to a MIR identity; E3620–E3630 |
| `JETRPLY1` sync-order log | RecordReplay.jet (916 lines) | `jet run --record` journal, shipped inside JREPLAY as RunSync 0x1002 |
| `jet.testing.history` | Core/Testing/Testing.jet L1742–1782 | history-campaign artifact with its own SplitMix64 `HistoryRNG` (L899–940) and shrinker; `HistoryValue.Redacted` (L953–961) |
| `jet.hardening.repro.v1` | Tools/Hardening/Repro.jet L1–56 | hardening finding: exact source, raw channels, seed, mutation |

D-JREPLAY1 has two rules relevant here:

- `proof-replay-decisions.md` L403–408: "Safe capture records Time only and refuses
  reachable raw Rand, I/O, terminal input, or network data with E3627."
- L422–424: "No … allocation, scheduler, lock … field is a replay record."

Readers reject any change in identity (E3621).

### 3.8 Privacy defect G5 in the existing recorder (blocks reuse)

- `RecordReplay.jet` copies raw input bytes into the log's data region:
  - `replay_append_bytes` L512–520.
  - `replay_text` L579–596 (environment values).
  - `replay_bytes` L550–569 (entropy).
  - `replay_read` L618+ (stdin and host reads).
- Hook sites: `EnvironmentLeaves.jet:5` (`std_env_value`) and `CryptoEntropy.jet:132`.
- `Core/Effects/Providers.jet` has `HostSecret.read`, which reads the secret through
  `rt_sys.env_value`. A host secret therefore flows through the same REPLAY_ENV hook.
- `jet run --record` / `jet debug --record` (`Host.jet` `jet_cli_run_recorded`
  L3410–3450) publish that log unfiltered as RunSync frames
  (`ProveReplay.jet` `jet_cli_replay_record_finish` L1214–1219).
- The run is labeled safe: `sensitive: false, roots: ["Time"]` (L1181–1182). No
  E3627 preflight runs; the comment at L1127–1134 asserts "nothing else is recorded".
- `Docs/Spec/Reference/environment.md:313` documents that the log holds "each input's
  value (a clock read, entropy, an environment value)".
- Conclusion: a program that reads a host secret under `jet run --record` stores the raw
  secret, mode-0600, under a "safe" label. This contradicts the ratified D-JREPLAY1 L403
  rule. Under AGENTS.md "Authority", that makes it a defect to card, not behavior to
  bless.
- Evidence level: code read, **not proven by execution**. The secret-taint review
  (`2026-12-14-secret-taint-review.md`, p15) ran `jet run --record` over `env.get` on
  a0.0.47 and found no plaintext, because there `env.get` read the startup snapshot
  rather than the `REPLAY_ENV` leaf. So the leak is shown by reading the source, not by
  running it, and `HostSecret.read` through `rt_sys.env_value` still needs a probe. A
  failing case is the first deliverable of the fix.
- **One owner.** The secret-taint review found the same defect (its K5, R5 and W3). It
  is carded once, as this review's G5 (§8), with one criterion and one policy ballot
  (B8, which carries that review's alternatives). That review cites G5 and does not
  card it again.

### 3.9 Service substitutes

- Effects are `#Effect` traits with `default:` host providers (`Core/Effects/Providers.jet`).
- Deterministic fakes already exist:
  - Time: `FixedClock` L395, `SteppingClock` L420, `ReplayClock` L510–575.
  - `SeededRandom` L623–653 (LCG; a fourth PRNG).
  - `MemoryFS` L206, `MemoryEnvironment` L689, `StubNetwork` L111, `BufferConsole` L307,
    and the `MemorySecret` family.
- They are installed with `#Context(...)`.
- `core-library-native-contract.md` (ExplicitSimulation): simulation providers are
  selected by the caller or test tool and are never a hidden production substitution.
- Under `reruns:` the clock is already virtual (`RecordReplay.jet` L528–530,
  `schedule_virtual_clock`). Entropy, env, FS and net are not.

### 3.10 Secret surface

- `#Secret` is a tag marker: `"Secret"` sits among `Integrity`/`PII`/`Credential` in
  `Compiler/JetFoundation/Source/AST/Names.jet:962`, and the `Secret` effect root is in
  `Registry/EffectVocabulary.jet` L197–218.
- I7 registration: marker names are not syntax rows. The header of
  `Compiler/JetFoundation/Data/Syntax/Markers.jet` says each marker is a struct of
  `Compiler/Prelude/Markers.jet`, "the one marker registry". `#Secret` is registered
  there at `Markers.jet:986–995` (`#FX(!DB, !Exec, !Net)`, `timing: .Fixed`). The
  related syntax rows are `MARKER_REDACT` (`EffectsSurface.jet:130`) and `KW_SCRUB`
  (`EffectsSurface.jet:42`).
- This review introduces no use of `#Secret` beyond the criterion's own wording.
- #6925 c7 (verified on Tower): a secret cannot be printed, compared, reflected or
  serialized in ordinary code.
- **Risk G6 (unverified).** Generated property inputs are rendered with
  `ir_render_push(..., IRRender.Debug, ...)` over `ir_untag`ged types
  (`BuildTests.jet` L425–452, generators at L512–528). That is IR-generated code outside
  sema's print checks. A property parameter of type `#Secret T` may have its synthetic
  value printed in `minimized_inputs:`.
  - These are generated values, not host secrets.
  - Still, the rule says a secret value is never rendered.
  - **One owner.** The redaction mechanism belongs to the secret-taint review's W2
    (#6557), which owns derived-render redaction, including this report. c14 only
    consumes it: its proof case asserts the report never shows the value, and c14 adds
    no redaction code of its own.

### 3.11 CLI, LSP and CI entry points

- CLI orchestration is in `Host.jet`:
  - `record` binding: L3770–3780.
  - Fuzz corpus load: L3801–3817.
  - Env handoff: L3882–3932 (`fuzz_in` / `fuzz_keep` at L3923–3932).
  - Native run: L3953–3960.
- LSP: `Compiler/JetLSP/Source/LSP/Commands.jet` `lsp_code_lens_response` L42–62 emits
  one "Run test" lens per `#Test` with command `jet.testFile` and the document URI only
  (L64–70).
- VS Code: `Tools/Editors/Vscode/extension.js:863–868` runs `jet test <file>`. There is
  no per-test or replay lens.
- CI runs `jet test`. The `results` setting (`TestSettings.jet:118`) writes verdict JSON.
  Evidence records already carry `EvidenceAttachment{name, value}`
  (`JetFoundation/Source/Evidence/Evidence.jet` L86–89; `seed` is attached today).

## 4. Prior art (strongest existing solutions)

1. **Hypothesis**
   - Sources: MacIver and Donaldson, "Test-Case Reduction via Test-Case Generation:
     Insights from the Hypothesis Reducer", ECOOP 2020; Hypothesis docs on the example
     database and `@reproduce_failure`.
   - Every random decision is a draw on one choice sequence. Shrinking happens on the
     sequence ("internal reduction"), so generators never need shrinkers, and
     composition is free.
   - Candidates must reproduce the same "interesting origin" (exception type plus
     location). This blocks slippage.
   - Failures persist in a database keyed by test and replay first on every run.
     Database entries are reinterpreted after code changes, never rejected.
   - `@reproduce_failure` is the opposite trade: an exact blob bound to the library
     version.
   - Jet already copies the core idea (3.1) but lacks the slippage guard and the
     database-versus-exact split.
2. **FoundationDB simulation and Antithesis**
   - Sources: Zhou et al., "FoundationDB: A Distributed Unbundled Transactional Key Value
     Store", SIGMOD 2021, §simulation; Antithesis docs on its deterministic hypervisor.
   - All nondeterminism (network, disk, clock, scheduling, BUGGIFY faults) comes from one
     seeded simulator. Same seed means the same run.
   - Lesson 1: seeds are brittle across code edits.
   - Lesson 2: determinism requires the simulator to own *every* source. FoundationDB
     gets this by construction (Flow actors, simulated I/O). Antithesis gets it by
     virtualizing the whole machine. Jet has neither by default, which is why ballot B5
     exists.
3. **rr**
   - Source: O'Callahan et al., "Engineering Record and Replay for Deployability",
     USENIX ATC 2017.
   - Records syscall results and signals and serializes threads onto one core. The
     replay is exact but bound to one binary and machine class.
   - It records every input byte, secrets included. It is the model for JREPLAY and
     RunSync, and its privacy property is exactly G5's problem.
   - A test bundle that must be committed and shared should not be an rr-style trace.
4. **Loom** (tokio-rs/loom)
   - Exhaustive DPOR over atomics and locks, with bounded preemptions
     (`LOOM_MAX_PREEMPTIONS`).
   - Can checkpoint the explored path to a file for resumption or replay.
   - Exhaustive and bounded, like Jet's DFS reruns.
5. **Shuttle** (awslabs/shuttle)
   - Randomized PCT scheduling (Burckhardt et al., ASPLOS 2010) plus DFS.
   - A failing schedule prints as an encoded string; `shuttle::replay(test, "<schedule>")`
     replays it.
   - The string is the decision list, not a number, so it has no address-space ceiling.
     Jet's mixed-radix seed does have one (`SCHEDULE_SEED_LIMIT`, 3.3).
   - Like every schedule encoding, it breaks when task structure changes.
6. **CHESS**
   - Source: Musuvathi and Qadeer, "Iterative Context Bounding for Systematic Testing of
     Multithreaded Programs", PLDI 2007.
   - Most concurrency bugs need few preemptions, and few-preemption traces are easiest
     to read.
   - So shrinking a schedule should move toward non-preemptive choices. Jet's candidate 0
     ("the task that took the last turn") is exactly non-preemptive, so shortlex toward 0
     is CHESS-style minimization for free.
7. **proptest**
   - `proptest-regressions/*.txt` stores seeds (`cc <hex>`), not values, and replays them
     before new cases.
   - Known weakness: a stored seed regenerates a different value when the strategy
     changes. A stored choice sequence degrades more gracefully, which is Hypothesis's
     argument.
8. **Go native fuzzing**
   - `testdata/fuzz/FuzzX/<hash>` files headed `go test fuzz v1`, replayed by every
     plain `go test`.
   - Jet's corpus layout and header deliberately mirror this.
   - Lesson: the regression record lives in source control and survives refactors
     because it stores inputs, not traces.
9. **cargo-mutants and libFuzzer/AFL**
   - cargo-mutants shows that mutation outcomes must be reproducible from a named
     record. This matters for c3/c4 killer inputs, which should be bundles too.
   - libFuzzer's `-minimize_crash` and AFL's `afl-tmin` minimize raw byte inputs under a
     "same crash" predicate. Same lesson as Hypothesis.
   - SQLite's malloc-failure loop ("fail the Nth allocation, for N = 1…") is the model
     for Jet's existing exhaustive single-fault harness.

What the prior art agrees on, and what this design keeps:

- Record decisions, not observations.
- Guard shrinking with a failure identity.
- Keep an edit-tolerant regression record separate from an exact, identity-bound trace.
- Never put raw host input into a shareable test artifact.

## 5. Proposed design for c14

### 5.1 One tape, three segments

A test run's harness decisions form one tape. The tape has three segments, all
bounded-choice words with the clamp semantics that both engines already share (3.1, 3.3):

- **input**: the property draws (unchanged `jet_rt_test_property_draw`).
- **schedule**: one word per `schedule_choose` decision. The forced-choice array at
  state +80 is fed from this segment, and the mixed-radix seed becomes only an optional
  encoding (ballot B4). No `SCHEDULE_SEED_LIMIT` applies to a bundle. `DEPTH_MAX` stays,
  and a truncated run is marked.
- **fault**: a sparse list of `(selector, nth)` pairs. `Mem.Alloc` names the allocation
  channel if B6 is chosen.
  - Sparse, because a dense per-checkpoint draw would add a tape access to every
    allocation of every faulted test. Allocations stay at today's one load when nothing
    is armed (FaultSchedule.jet L9–14).
  - Search stays single-fault exhaustive as ratified. The bundle allows more than one
    pair, so shrinking and a future multi-fault search need no format change.

Seeded service substitutes are **not a fourth segment**:

- A substitute's seed is either a source literal (`#Context(Rand: SeededRandom.new(7))`,
  pinned by source identity) or a generated parameter (`fn(seed: Int)`, already on the
  input segment).
- Recording provider identities would duplicate the source identity, and I8 forbids
  that.
- What the bundle adds is a **host-read tally**: per runtime input kind (clock, entropy,
  env, stdin/file read, net), how many host reads the minimized run made. Counts only,
  never values.
- A non-zero tally marks the bundle "host-dependent". The replay then reports that it
  may not reproduce and names the root to substitute.
- Fail closed: an exact-replay claim requires an all-zero tally, no schedule escape (the
  `free`/stall flag at state +184 or SCHEDULE_STALL_NS), and matching identity.

### 5.2 Failure fingerprint (slippage guard)

- The fingerprint is `(stop name, project-relative file:line)`: the same pair
  `JetCLITestStop` names today (TestOutcome.jet L62–67).
- **It is taken from the structured stop record, never from rendered text.**
  `JetCLITestStop` is "the first `Stop: Jet.Name: message` of a failed test's stderr",
  plus the `-->` line under it, and that parse runs over the test's whole stderr. A test
  that writes `eprint("Stop: Jet.IndexOutOfBounds: x\n  --> src/parse.jet:41")` before
  its real stop forges the fingerprint, and so does a value whose `Display` renders a
  `-->` line. Every shrink candidate that prints the same text would then "reproduce"
  it, which defeats the slippage guard. The harness therefore reads the stop code and
  source location from the stop record the runtime already holds (the stop words plus
  the span table), and the stderr parse stays a display concern only.
- It never includes message text. A digest of a message that interpolates a
  low-entropy secret could be brute-forced, salt or not.
- The fingerprint is fixed by the first failure. Every shrink candidate in every segment
  must reproduce it (fixes G1).

### 5.3 Minimization

One shared budget, the existing 2000 runs, iterated to a fixpoint in this order:

1. Fault segment: delete pairs, then lower `nth`.
2. Schedule segment: span deletion and lowering toward 0, which is non-preemptive
   (CHESS).
3. Input segment: the existing passes.

The order puts the dimensions that cost readers most first. Every pass uses the same
fingerprint predicate, and the result is shortlex-minimal per segment. The report prints
the minimized inputs as today, and must not render `#Secret`-tagged parameters (G6), using
the redaction that the secret-taint review's W2 owns.

### 5.4 Record and location

The bundle is the corpus record of c5/c8, extended (format: ballot B1). Proposed shape
for option B1-A (spellings are ballot text, not decisions):

```text
<header line chosen by ballot B1>
input 3,0,17
schedule 0,1,0,2
fault FS.Read 2
fault Mem.Alloc 5
host env 1
failure Jet.IndexOutOfBounds src/parse.jet:41
identity <sha256 of toolchain + checked-source identity>
```

- **Exact versus reinterpreted.** If the identity matches and the host tally is zero, a
  replay claims exact reproduction. Otherwise it replays as a regression input
  (Hypothesis-database semantics) and the row says it ran against changed sources.
  - Outcomes: a pass means the bug is fixed; a different fingerprint is reported as
    "fails differently than kept".
  - This is why the JREPLAY container is wrong here: it must refuse on any edit (E3621).
- **Where it goes** (ballot B2):
  - Under the generated grade it goes to `testdata/fuzz/<test>/`, as ratified.
  - A failure outside the grade writes to a non-committed project directory and prints
    its replay command. B2-A reuses the existing `corpus` setting
    (`jet test FILE "name" --corpus <dir>`), so no new flag is needed.
  - Promoting to a regression row means moving the file into `testdata/fuzz/<test>/`.
- **No host value can enter.** The writer's input is integer lists plus registry names
  (selectors, stop names, root kinds) and a project-relative path. It never sees runtime
  `String`s. This holds only because the `failure` line's stop name and path come from
  the structured stop record (5.2); a stderr-parsed path would be program output. A
  codec test enforces this at the type level.

### 5.5 One entry point

- Replace the three runtime rails (`jet_rt_test_unit_faults`, `jet_rt_test_unit_reruns`,
  and the `jet_rt_test_property` / `jet_rt_test_unit` split dispatched by
  `BuildTests.jet` L649–662) with one harness entry that takes the tape and the test's
  search request.
- That deletes the IR if/else special case (G2).
- Composition semantics follow ballot B3.
- G3 is fixed either way: the property seed is drawn once per test and held across every
  injected or rerun pass.

### 5.6 Same replay from CLI, LSP and CI

- **CLI**: every `jet test` replays committed bundles first (c5). A printed bundle
  replays with the command the report prints (B2-A: an existing setting only).
- **LSP / VS Code**: the existing "Run test" lens runs `jet test <file>` and so replays
  committed bundles with no change.
  - A per-bundle "Replay failure" lens is optional (B7).
  - The recommended option reuses `jet.testFile` with extra arguments (test name, corpus
    dir) that the extension forwards to the same CLI command. One code path.
- **CI**: the same `jet test` command.
  - The verdict JSON (`results`) gets an `EvidenceAttachment{name: "replay", value:
    "<project-relative path>#<sha256>"}` beside today's `seed`, in TestOutcome.jet
    L204/L356.
  - CI keeps the file as an artifact. Replaying it anywhere is the same command with
    `--corpus`.
- **Proof**: one case drives the CLI command, the LSP lens command argument list
  (snapshot of `lsp_code_lens_response`), and a `--results` run. It asserts the same
  fingerprint and identical stderr report bytes.

### 5.7 Tiers (I9)

- The tape, shrinker and fault list live in the shared Jet runtime, and generators are
  IR-built once (`BuildTests.jet`). O0, O1 and O2 therefore share one implementation.
- **Required proof**: the same bundle yields the same fingerprint and the same fault
  ordinals on O0, O1 and O2 (`optimize` setting, `TestSettings.jet:99`).
  - An optimizer that elides or merges a *fallible* allocation or an effect checkpoint
    would change `nth` across tiers. That is an I9 violation to fix in the optimizer,
    never a per-tier bundle.
- **Web**: I did not verify that `jet test` runs property/schedule/fault harnesses on
  the web tier. Forked parallel reruns (3.3) cannot run there. The closer must state the
  tier matrix with evidence. A web gap needs an owner-ratified I9 exception or a card.

## 6. Adversarial review (every claim attacked)

1. **"One tape replays deterministically."** It does so only when the harness owns every
   nondeterministic source.
   - Host reads, hash or address-dependent iteration, tasks beyond `SCHEDULE_TASKS_MAX`
     (64, which run unpaused) and stall releases all escape the tape.
   - Answer: the host tally and escape flags make determinism a checked claim. A bundle
     never says "exact" unless the run had zero escapes.
   - Residual risk: address- or hash-seed-dependent behavior is not tallied. The closer
     must check whether Jet's `Map` iteration or any runtime path depends on ASLR or a
     per-process hash seed, and card it if so.
2. **"Survives code edits."** It survives only as a regression input. Schedule and fault
   segments misalign when task or checkpoint structure changes. Clamp semantics keep the
   replay total but may test a different interleaving. That is honest only if the row
   says so (5.4). Proptest and Shuttle show that pretending otherwise produces false
   "fixed" signals.
3. **"Minimized."** The result is minimal per segment under shortlex, not globally
   minimal. A fault deletion can enable a shorter schedule that the fixpoint loop
   revisits only within budget. Accept this; state "locally minimal under budget N" in
   the report.
4. **"Parallel reruns are deterministic."** Forked workers race to report. If several
   orders fail, the one reported, and therefore the start point of the shrink, can
   change from run to run (G7).
   - Answer: the search reports the lowest-numbered failing order among those explored.
     A count-bounded DFS split explores a deterministic set.
   - Time- and stall-bounded searches are not deterministic, and the report must say so.
5. **"Never captures a raw secret."** True for values, by construction.
   - The tape's *shape* depends on control flow: how many draws, which checkpoints were
     reached, tally counts. Control flow that branches on a host secret leaks a few bits
     through lengths. JREPLAY has the same residual and documents it (L413–415).
   - Answer: any host `Secret` read appears in the tally (as env), so the bundle is
     marked host-dependent. The spec must state the residual length disclosure. The
     report's minimized-inputs rendering must redact `#Secret` parameters (G6), through
     the one redaction mechanism the secret-taint review owns.
6. **"Reuse `.jetproof-replay`; it already has frames and privacy rules."** Rejected.
   - It is identity-locked (E3621), which is wrong for committed regressions.
   - D-JREPLAY1 L422–424 excludes scheduler and allocation records.
   - Its RunSync path is the G5 leak.
   - Reusing it would need a ratified amendment and would still be the wrong semantics.
   - If the owner prefers one container anyway, that is ballot B1-B, with these costs
     stated.
7. **"Extending the corpus record is a sixth format in disguise."** No. It is the same
   record c5 and c8 already require, with versioned segments, and v1 is deleted
   (greenfield).
   - The real I8 debt is elsewhere: `jet.testing.history` has its own RNG, shrinker and
     artifact (G9), and RunSync's sync order duplicates the schedule segment's meaning
     (G10).
   - Both are carded here, not silently merged into c14.
8. **"Seeded service substitutes should be automatic (FDB/Antithesis)."** That violates
   ExplicitSimulation and changes every existing test that reads `SystemRandom` or the
   clock. It is a product decision (B5). Recommended: explicit substitutes plus the
   fail-closed tally.
9. **"`faults: [Mem.Alloc]` is not new syntax."** It is an existing effect path, but it
   gives an accepted spelling a new runtime meaning (arming the allocation channel). That
   needs owner confirmation (B6). Never add a new marker parameter for it: that would be
   new syntax, which I7 forbids without ratification.
10. **"Composing searches is free on one tape."** Replay composes for free; search does
    not.
    - Faults × orders × cases multiplies runtime.
    - E0650 is ratified sema behavior.
    - So B3 must fix both the semantics and the budget meaning ("`reruns: N` is N total
      runs").
    - Whatever B3 decides, the silent drop (G2) is a defect today.
11. **Bundle size.**
    - Schedule is at most 4096 words. Fault pairs are few. Input length is bounded by
      generators.
    - Cap the record at 1 MiB, the same per-payload ceiling as D-JREPLAY1.
    - An oversize minimized run is reported, not truncated silently. The existing
      corpus-problem code path (Host.jet L3808, E2105 "why") is reused; I4 forbids
      inventing a code for an existing meaning.
12. **Retiring `JET_PROP_SEED` / `--seed` replay hints.** D-TEST1 and D-TEST-SCHEDULES1
    ratified those hints, and `seed_replays_order.case` (#6012 c3, done) proves them.
    Retiring them is an owner choice (B4). Closed cards are never reopened, so B4-B
    migrates those cases under c14's cutover, not by editing #6012.
13. **"The fingerprint is the real failure."** Not if it is parsed from rendered text.
    - Attack: a test writes `eprint("Stop: Jet.IndexOutOfBounds: x\n  --> src/parse.jet:41")`
      before its real stop, or renders a value whose `Display` prints a `-->` line. A
      parse of "the first `Stop:` and its `-->` line" over the test's whole stderr then
      takes the forged pair. Every shrink candidate that prints the same text
      "reproduces" it, so G1's slippage guard is defeated, and the bundle's `failure`
      line carries a path that came from program output.
    - Answer: the fingerprint comes from the structured stop record the runtime already
      holds (the stop words plus the span table), never from rendered text (5.2).
    - Expected result of the adversarial case: the fingerprint names the real stop's
      code and site, and a candidate that prints the forged text but stops elsewhere,
      or does not stop, is rejected.

## 7. Owner ballots required (alternatives, trade-offs, edge cases)

Each needs its own ballot.

- **B1 Bundle record.**
  - A (recommended): a versioned successor of the corpus file (`jet test fuzz v1` →
    header text chosen on the ballot) with `input`/`schedule`/`fault`/`host`/`failure`/
    `identity` lines. v1 reader deleted. Spec `formatting-and-tests.md` L111–120
    updated.
  - B: new JREPLAY extension frame kinds. Needs a D-JREPLAY1 amendment of L422–424 and
    identity-relaxed reading. Costs as in 6.6.
  - C: a new standalone format (violates I8).
  - Edge cases: CRLF, trailing newline, unknown line kinds (refuse), duplicate segments
    (refuse), an empty segment omitted versus written.
- **B2 Where a failure outside the generated grade goes, and how it replays.**
  - A (recommended): a non-committed project directory (name chosen on the ballot,
    beside `.jet/replays/`). The report prints `jet test FILE "name" --corpus <dir>`, an
    existing setting.
  - B: always write into `testdata/fuzz/<test>/`. This writes to the source tree on every
    red run.
  - C: a new `--replay <file>` flag (new command surface).
- **B3 Combining searches.**
  - A (recommended): compose `faults:`, `reruns:` and property inputs over one tape and
    one budget. E0650 retires. `reruns: N` is N total runs.
  - B: keep the searches separate and reject `faults:` + `reruns:` with a new registered
    code and a UI snapshot (I4).
  - Either option deletes the silent drop.
- **B4 Replay address.**
  - A: keep `--seed` order numbers and the `JET_PROP_SEED` hint as compact encodings of
    one-segment tapes. The report additionally names the bundle.
  - B (recommended for I8): the bundle is the only failure address. `seed` keeps only
    "base seed of fresh choices", and the order-number meaning and the env replay hint
    retire.
  - Migrated under B: `seed_replays_order.case`, the four TestingTiers cases that assert
    `replay with JET_PROP_SEED=`, `environment.md` L110/L330, `TestSettings.jet`
    L127–136, `Testing.jet` L804–806.
- **B5 Host nondeterminism.**
  - A (recommended): explicit substitutes only, with a fail-closed host tally.
  - B: the harness installs tape-backed Time/Rand by default in `jet test`. Needs an
    ExplicitSimulation amendment and new public providers.
- **B6 Allocation-fault selector.**
  - A (recommended): `faults: [Mem.Alloc]` arms the fallible-allocation channel, and
    `Mem` covers it by prefix.
  - B: every `faults:` list also sweeps allocations (much larger search, and it changes
    existing tests).
  - C: a new marker parameter (new syntax; not recommended).
- **B7 Editor surface.**
  - A (recommended): no new command. Optional per-bundle lens through `jet.testFile`
    with forwarded arguments.
  - B: a new `jet.replayFailure` command.
- **B8 (prerequisite clarification, not c14 scope).** For D-JREPLAY1 L403 versus
  RunSync raw inputs (G5). This is the one ballot for that choice; the secret-taint
  review's B3 points here, and its alternatives are merged in:
  - A: raw-value roots (Rand, Env, IO, Secret) in `jet run --record` need the
    sensitive-capture consent path, decided by a record-specific predicate; every
    other site records as today.
  - B: exclude `REPLAY_ENV`/`REPLAY_ENTROPY` payloads from the log (replay then
    diverges on those inputs).
  - C: encrypt the log's input payloads.
  - D: amend the rule to exempt RunSync, with the disclosure stated.
  - Edge case for every option: `jet_cli_replay_capture_preflight` cannot be reused
    wholesale. It ends any FS, Exec, non-terminal IO, non-HTTP Net or Env site in
    E3625 "cannot model", even with consent, so `jet debug --replay` would stop working
    for any program that reads a file.

## 8. Gaps and new criteria

Attach each to its owning card. Workers never write Tower.

| ID | Gap | Proposed criterion text (owner/orchestrator to attach) | Home |
|---|---|---|---|
| G1 | Shrinker slippage | "Every shrink candidate must reproduce the first failure's stop name and file:line, read from the runtime's structured stop record and never from rendered stderr; a planted two-bug property shrinks to the first bug, and a test that prints a forged `Stop:`/`-->` pair before its real stop is fingerprinted by the real stop." | #6060 c14 |
| G2 | `faults:` + `reruns:` silently drops `reruns:` | "A unit test with both `faults:` and `reruns:` runs as ballot B3 decides; no marker argument is ever silently ignored." | #6060 c14 |
| G3 | Faults on a property test re-seed per injected run | "A faulted property test draws one seed per test, held across the clean run and every injected run." | #6060 c14 |
| G4 | `#Test(faults:)` cannot arm the allocation channel | "A `#Test(faults: [Mem.Alloc])` (per B6) fails the Nth fallible allocation for each N the clean run reached, on O0/O1/O2." | #6060 c14 |
| G5 | `jet run --record` stores raw env/entropy/stdin under a safe label | "A safe recording refuses reachable raw Rand/Env/IO/Secret with E3627 before the run, or records them per B8, through a record-specific predicate that leaves every other site recording as today; a planted host-secret read is never in the artifact, and a file-reading program still records and replays." | one new card, shared with the secret-taint review (#6012 is done and cannot be reopened) |
| G6 | `#Secret` property inputs may render in Debug form | "A property over a `#Secret`-tagged parameter never renders its value in the report, keep file or bundle." | #6557 owns the redaction (the secret-taint review's W2); #6060 c14 consumes it and carries only the proof case |
| G7 | Parallel-rerun failure choice is racy | "With a count budget, the reported failing order is the same at any worker count." | #6060 c14 |
| G8 | Cross-tier fault-ordinal parity is unproven | "The same bundle yields the same fingerprint and fault ordinals on O0, O1 and O2; web per the tier matrix." | #6060 c14 |
| G9 | `core.testing` history campaigns have a third RNG, shrinker and artifact | "History campaigns draw from and shrink on the test tape, or the owner records why not." | new G2 card |
| G10 | RunSync order and the schedule segment duplicate one meaning | ballot after B8 | new card |
| G11 | c14 has no proof filter | add `Proof: jet test Compiler --profile cases --filter replay_bundle_` | #6060 c14 |

## 9. Binding cutover list (greenfield)

Everything here migrates in the c14 batch. Old forms are deleted, never aliased.

Deleted or replaced:

- `jet_rt_test_unit_faults` / `jet_rt_test_unit_reruns` as separate rails (→ one entry).
- The `jet test fuzz v1` reader and writer (B1-A).
- `fault injected: …` without an address (→ report naming the bundle).
- If B4-B: the `replay with JET_PROP_SEED=` text, `replay: … --seed <n>` as the failure
  address, and the `seed` order-number meaning.
- If B3-A: E0650.

Files:

- Runtime:
  - `Compiler/JetRuntime/Source/TestProperty.jet`
  - `Compiler/JetRuntime/Source/TestSchedule.jet`
  - `Compiler/JetRuntime/Source/TestHarness.jet`
  - `Compiler/JetRuntime/Source/FaultSchedule.jet`
  - `Compiler/JetRuntime/Source/RecordReplay.jet` (tally only)
  - new `Compiler/JetRuntime/Source/TestTape.jet`
  - `Compiler/JetFoundation/Source/Registry/RuntimeCExports.jet`: the `RUNTIME_C_EXPORTS`
    table rows for `jet_rt_test_unit_faults` and `jet_rt_test_unit_reruns`, and the new
    tape exports. The file is generated by `Tools/Agent/RuntimeGenerators.jet` from every
    `#Export(c)` runtime function ("do not edit"), so it is regenerated, never
    hand-edited.
  - runtime fragments under `Compiler/JetRuntime/Tests/Fragments.fixture/`
- IR and sema:
  - `Compiler/JetIR/Source/BuildTests.jet` L633–666
  - `Compiler/JetSema/Source/Sema/MarkerRules.jet` L1632–1647
  - `Compiler/JetFoundation/Source/Facts/TestArtifacts.jet` L133–164 (comment and E0650
    mention)
- CLI:
  - `Compiler/JetCLI/Source/CLI/TestFuzzCorpus.jet` (whole file)
  - `Host.jet` L3795–3960
  - `TestSettingLayers.jet` L374–392
  - `NativeTests.jet` L171
  - `TestOutcome.jet` L81–162, L204, L356
  - `ProveReport.jet` L1910 (if B4-B)
- Registries and Core:
  - `Compiler/JetFoundation/Source/Registry/TestSettings.jet` L127–140
  - `EnvironmentVariables.jet` L76, L255
  - both `EnvironmentNames.jet` (if B4-B)
  - `Core/Testing/Testing.jet` L804–806
- LSP and editor:
  - `Compiler/JetLSP/Source/LSP/Commands.jet` L42–70
  - `Tools/Editors/Vscode/extension.js` L863–868 (B7)
- Docs:
  - `Docs/Spec/Reference/formatting-and-tests.md` L88–120, L178–190
  - `Docs/Spec/Reference/environment.md` L110, L313, L330
  - `Docs/Spec/observability.md` about L2029–2054 (if B8)
- Tests and examples:
  - `Tests/Cases/TestingTiers/{fuzz_corpus_replays_as_rows, fuzz_finds_planted_parser_crash, generated_grade_shrinks_a_planted_reverse_bug, property_pre_rejects_cases_and_records_its_law, property_tests_generate_shrink_and_replay}.case`
    plus the `FuzzCorpusReplaysAsRows.fixture` inputs
  - `Tests/Cases/TestSchedules/*.case`
  - the CLI help, man and completion snapshots in `Tests/Cases/CLIPartsCommands/` and
    `CLIPartsRuntime/` if any help text changes
  - UI snapshots for every changed or new diagnostic
  - new example `Examples/Tooling/Testing/ReplayBundle.jet` + `.out` (I5), golden on
    O0/O1/O2
- Guards: if the greenfield or retirement guards track retired spellings, add the retired
  header and report texts there (check `Tests/Guards/greenfield.jet` and
  `Tests/Guards/retirement_ratchet.jet`).

## 10. Disjoint worker briefs

Rules for every brief:

- At most 3 run at once. Workers share one worktree with disjoint files.
- Zero per-worker compiler builds. Workers run only read-only `jet check <file>`.
- The orchestrator does one dev build per stage of the dependency order below:
  `jet build --profile dev Compiler -- --rebuild-core`, under the heavy-job `mkdir`
  lock.
- The orchestrator then runs the listed filtered proofs plus the close gate:
  `jet check --keep-going` and `jet test Tests/Guards`.
- No decision IDs or card numbers in source or tests.

### Dependency order

The order is a property of the design, not a schedule:

1. Owner ballots B1–B7, plus B8 for G5. The ballot-independent fixes (W1–W3) do not
   depend on them; W4–W6 do.
2. Ballot-independent defect fixes: W1, W2 and W3, on disjoint files.
3. After the ballots and after W1–W3 have landed: W4, W5 and W6.

#### Ballot-independent defect fixes (W1–W3)

**W1 — runtime fingerprint and seeds** (files:
`Compiler/JetRuntime/Source/TestProperty.jet`, `Compiler/JetRuntime/Source/TestHarness.jet`,
new `Compiler/JetRuntime/Tests/Fragments.fixture/TestTapeTests.jet`)

1. G1: capture the first failure's fingerprint (stop code plus project-relative
   file:line) when the failing case is found, in `property_case` L203–229 or its caller.
   Take it from the runtime's structured stop record, never from the run's stderr text:
   the stop code that `jet_rt_test_record_stop` (`TestScope.jet:182`) already stores in
   the test state, plus the stop site from the span table. That record holds the code
   and message today but no site, so W1 adds the site word to it. Make `property_try`
   L240–249 accept a candidate only with an equal fingerprint.
2. G3: in `jet_rt_test_unit_faults` L75–135 / `test_fault_run` L137–140, draw the
   property seed once (`property_seed` L323) and pass it to every injected run. Do not
   re-read entropy.
3. Proof (orchestrator, after build): new cases
   - `Tests/Cases/TestingTiers/replay_bundle_shrink_keeps_failure_identity.case` (a
     planted two-bug property; the shrunk report names the first bug's site);
   - `replay_bundle_forged_stop_text_keeps_real_fingerprint.case` (the test prints
     `Stop: Jet.IndexOutOfBounds: x` and a `-->` line before its real stop; the
     fingerprint and the shrunk report name the real stop's code and site);
   - `replay_bundle_faulted_property_keeps_one_seed.case`.

   Run them with `jet test Compiler --profile cases --filter replay_bundle_`.

**W2 — host-read tally and recorder privacy** (files:
`Compiler/JetRuntime/Source/RecordReplay.jet`, `Compiler/JetCLI/Source/CLI/ProveReplay.jet`
L1127–1186 only, `Docs/Spec/Reference/environment.md` L313)

1. Add per-kind host-read counters, incremented in `replay_words` L524, `replay_bytes`
   L550, `replay_text` L579, `replay_word` L600 and `replay_read` L618 independent of
   `replay_mode`. Counts only, never data. Export one reader and one arm/clear pair for
   W3/W4. Fix the names in this brief before starting; they reach `RUNTIME_C_EXPORTS`
   through W3's regeneration of that file.
2. G5, only if the orchestrator attached the shared G5 criterion (one card for this
   review and the secret-taint review): in `jet_cli_replay_record_begin`, compute
   `jet_cli_replay_sites(members)`, which is already computed at L1172. Apply a
   **record-specific** predicate: when capture is safe and the sites reach a raw-value
   root (Rand, Env, IO, Secret), refuse with E3627 before the run or route them through
   the sensitive path, per B8; every other site records as today. Do not call
   `jet_cli_replay_capture_preflight` wholesale: it ends FS, Exec, non-terminal IO,
   non-HTTP Net and Env sites in E3625 "cannot model", even with consent, which would
   break `jet debug --replay` for any program that reads a file. Correct the
   L1127–1134 comment and environment.md L313.
3. Proof: a runtime fragment counting one env read and one entropy read. For G5, new
   `Tests/Cases/Replay/run_record_refuses_raw_inputs_in_safe_capture.case`: plant a
   `HostSecret` read and assert the refusal and that no artifact exists; a second row
   records and replays a file-reading program unchanged. Run with
   `jet test Compiler --profile cases --filter run_record_refuses_raw_inputs`. The
   secret-taint review's W3 lists the remaining acceptance rows for the same card.

**W3 — generated `#Secret` redaction proof and export table** (files:
`Compiler/JetFoundation/Source/Registry/RuntimeCExports.jet`, regenerated only, and the
new case below)

1. G6: the redaction itself is owned by the secret-taint review's W2 (#6557), which
   edits `BuildTests.jet` L420–452. This brief writes no redaction code. It writes the
   case that consumes that mechanism. #6557 is owner-paused, so the case lands in the
   same batch as that W2 or after it, and G6 stays open on c14 until then.
2. Regenerate `RUNTIME_C_EXPORTS` with `Tools/Agent/RuntimeGenerators.jet` so W2's new
   `#Export(c)` symbols appear; never hand-edit the table.
3. Proof: `Tests/Cases/TestingTiers/replay_bundle_never_renders_secret_inputs.case`. Run
   with `jet test Compiler --profile cases --filter replay_bundle_never`.

#### After the ballots (W4–W6; W1–W3 landed)

**W4 — tape, faults, composition** (files: new `Compiler/JetRuntime/Source/TestTape.jet`,
`TestSchedule.jet`, `FaultSchedule.jet`, `TestHarness.jet`, `TestProperty.jet`, and a
regeneration of `RuntimeCExports.jet` with `Tools/Agent/RuntimeGenerators.jet`)

1. A tape with input, schedule and fault segments (5.1). `schedule_choose` L361–384
   reads and writes the schedule segment. The mixed-radix seed becomes an encoder only if
   B4-A.
2. A fault list replaces the single active row and nth (`fault_schedule_arm` L54–75,
   `jet_rt_fault_check` L95–122). `Mem.Alloc` arms operation 0 per B6 (G4).
3. One harness entry replaces `jet_rt_test_unit_faults` and `jet_rt_test_unit_reruns`,
   per B3.
4. A minimization fixpoint over the three segments (5.3), with one budget.
5. G7: report the lowest-numbered failing order (`schedule_parallel_reruns` about L992).
6. Emit the minimized bundle lines on the keep channel (`property_keep` L614–635
   generalized), plus the tally and escape flags.
7. Proof: cases `replay_bundle_combines_inputs_schedule_faults`,
   `replay_bundle_allocation_fault_from_test_faults`,
   `replay_bundle_parallel_reruns_report_one_order`, and the migrated
   `Tests/Cases/TestSchedules/*.case`. Run with
   `jet test Compiler --profile cases --filter replay_bundle_` and
   `--filter TestSchedules`.

**W5 — CLI record, settings, report, docs** (files: `TestFuzzCorpus.jet`, `Host.jet`
L3795–3960, `TestSettingLayers.jet` L374–392, `NativeTests.jet` L171, `TestOutcome.jet`
L81–162/L204/L356, `ProveReport.jet` L1910, `TestSettings.jet` L127–140,
`EnvironmentVariables.jet` L76/L255, both `EnvironmentNames.jet`,
`Core/Testing/Testing.jet` L804–806, `Docs/Spec/Reference/formatting-and-tests.md`,
`environment.md` L110/L330, the TestingTiers cases and fixtures listed in section 9, the
CLI help/man/completion snapshots)

1. The B1 record codec: parse, write, and refuse malformed input (existing E2105 "why"
   path). Delete v1.
2. The B2 location and the printed replay command.
3. The `replay` evidence attachment, and exact-versus-reinterpreted row text.
4. B4 migration.
5. Proof: `replay_bundle_cli_lsp_ci_same_command.case` (CLI plus `--results` JSON
   attachment), the migrated fuzz cases, and
   `jet test Compiler --profile cases --filter TestingTiers`.

**W6 — sema, IR dispatch, LSP, editor, example** (files: `Compiler/JetSema/Source/Sema/MarkerRules.jet`
L1632–1647, `Compiler/JetIR/Source/BuildTests.jet` L633–666,
`Compiler/JetFoundation/Source/Facts/TestArtifacts.jet` L133–145,
`Compiler/JetLSP/Source/LSP/Commands.jet` L42–70, `Tools/Editors/Vscode/extension.js`
L863–868, new `Examples/Tooling/Testing/ReplayBundle.jet`/`.out`, UI snapshots under
`Tests/UI/`)

1. Dispatch to W4's single entry. Delete the if/else chain (G2).
2. E0650: retire it (B3-A), or add the B3-B rejection code with what/why/fix and a UI
   snapshot (I4).
3. The B7 lens.
4. The golden example on O0/O1/O2 (I5, I9).
5. Proof:
   - `jet test Compiler --profile ui --filter test_reruns` (or the new code's snapshot);
   - `jet test Compiler --profile cases --filter replay_bundle_replays_same_on_every_tier`
     (G8: same fingerprint and ordinals with `--optimize O0,O1,O2`);
   - the example golden;
   - an LSP code-lens response snapshot.

Closing c14 requires all of the following on the batch compiler:

- Every listed case green on every named tier.
- The tier matrix stated with evidence (web included or excepted by the owner).
- G1–G4, G6–G8 and G11 met. G6 is met by c14's consuming proof case once the
  secret-taint review's W2 (#6557) has landed the redaction.
- `jet check --keep-going` and `jet test Tests/Guards` with zero new
  failures against the last full-suite baseline.

G5 must be met, on its own card (shared with the secret-taint review), before any code
reads RunSync for test bundles.
