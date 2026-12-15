# Design Review: Independent Expected Traces Across Compiler Tiers (card 6971, criterion c11)

- **Date:** 2026-12-14
- **Card:** 6971, "One verified optimizer pipeline: O0 is the reference, passes are canonical and deterministic, stale facts fail closed, and adaptive rebuild is opt-in". Tower records it as epoch **G8**, phase `planning`, P2.
- **Criterion under review:** c11 (added 2026-12-14 by LindenAudit). It has no `proof` field yet.
- **Base:** commit `743ace5c7a0` (dev Batch-21), detached checkout.
- **Mode:** read-only. Nothing was built or written to Tower. Every claim below cites a file read in this session. The one executed claim is the §4.2 sketch: in its corrected form it was run with `jet run` on O0, O1 and O2 on a dev Batch-21 build (`jet@a0.0.47#c2e7ddaf…`), from a scratch directory outside the repository, and printed the oracle exactly. Section 8 lists the remaining commands as a plan; none of them has been run.

## Verdict

**PASS WITH GAPS.** c11 can be built on mechanisms the repository already ships, and it needs at most one small change to the testkit. Four things must be settled before the build commits:

1. **The harness c11 names does not exist yet.** c11 says "in the existing differential harness (c1/c7)". There is no `Tests/Cases/Optimizer/` group, and no case matches the proof filters of c1 (`Optimizer/o0_reference_differential`) or c7 (`Optimizer/SafePath`). The sema fuzz differential is the nearest existing harness, and it cannot hold c11 (§2, A2). This is a sequencing question for the card owner (gap G1). A worker must not reword the criterion to get around it.
2. **c7's proof command cannot cover web as written.** The golden profile has exactly three tiers (`o0`, `o1`, `o2`) and no web tier (`Compiler/JetTestKit/Source/Golden.jet:6-12`). This belongs to c7, but c11 inherits it because the two share a harness (gap G2).
3. **Blessing can turn a hand-written oracle into a copy of O0's output.** Every `= file` snapshot in the cases and golden suites is rewritten from the observed output under `--bless` (`Compiler/JetTestKit/Source/Expect.jet:78-84`, `StepsEvaluate.jet:261-269`). An "independent" trace stored that way stops being independent the first time someone blesses it. The design below makes the oracle file refuse blessing. The kit already has a precedent for this refusal (§4.3).
4. **A trace that spans two streams cannot show order.** If the cleanups print to stdout and the first error is reported on stderr, no assertion can check their relative order. The required oracle is therefore one stdout stream, recorded after the error is recovered. The unrecovered stderr report becomes a second, additive row (§4.2).

---

## 1. What c11 requires, broken into checkable obligations

| # | Obligation (from the c11 text) | How it is checked |
|---|---|---|
| O1 | One deterministic case with **two possible failures** and **a cleanup**. | The program has two fallible calls that can both fail, so exactly one of them must be reported first, plus several `#Defer` cleanups. |
| O2 | A **hand-written expected trace, independent of O0**. | The oracle is a checked-in fixture file. Nothing in the run writes it. It is derived from the source text and the spec, and it refuses `--bless`. |
| O3 | Check the **first error** and the **exact cleanup count and order**. | One in-band trace line per cleanup plus one first-error line, compared byte for byte. Byte equality implies both count and order. |
| O4 | Check on **O0, O1, O2 and web**. | Four explicit step groups. Each one asserts against the oracle directly. None asserts only against another tier. |
| O5 | **Test the comparator itself.** Equal correct traces pass. | A testkit `#Test` runs the case's real assertions against canned correct traces on every tier and expects PASS. |
| O6 | Two **identical** traces with the **wrong first error** fail. Two identical traces that both **miss a cleanup** fail. | The same `#Test` uses canned wrong traces, identical on every tier, and expects FAIL for each. |
| O7 | **Fixture data, not a second evaluator.** | Canned traces are bytes in fixture files, emitted with `cat`/`printf` (the pattern in `Compiler/JetTestKit/Tests/CaseRelations.jet`). Nothing models Jet semantics, and `#run` is not used to compute the oracle. |

An extra point on O7: under I9, compile-time evaluation *is* the O0 tier (AGENTS.md I9, "O0 (`jet run`, `jet dev`, comptime)"). An oracle computed with `#run` would therefore come from O0 and would break O2 even though it is not a separate interpreter.

---

## 2. What exists today

| # | Mechanism | Location | Relevance to c11 |
|---|---|---|---|
| E1 | Golden tier table: `o0` runs `jet check` and then `jet run`; `o1` builds with `-O1`; `o2` builds with `--release`. | `Compiler/JetTestKit/Source/Golden.jet:3-12` | Defines O0/O1/O2. Has **no web**. |
| E2 | Per-tier golden override `<stem>.<tier>.out`. | `Golden.jet:121-131` | Lets one tier's expectation diverge legitimately. It is also a way to quietly accept one bad tier, so c11 must not use it. |
| E3 | Bless writes the observed output over the snapshot. It happens on the first tier only (`first_tier`). | `Expect.jet:67-88`, `:99-115` | The O2 hazard: blessing makes the "expected" file a recording of O0. |
| E4 | Bless refusal for `one-of` snapshots: "edit by hand". | `Compiler/JetTestKit/Source/Steps.jet:1016-1026` | **Precedent** for an oracle that refuses blessing. |
| E5 | Literal stream assertion `stdout: = "…"` never blesses (it returns before the bless path). | `StepsEvaluate.jet:258-260` | An existing assertion form that cannot bless. |
| E6 | Relation assertions `stdout: == <label>` compare against an earlier step. | `StepsEvaluate.jet:252-256` | Tier-to-tier parity only. If every tier is wrong the same way, this passes. |
| E7 | Cases run once and pick their tiers through explicit steps ("independent of the golden tier selection"). | `Compiler/JetTestKit/Source/Cases.jet:42-58` | c11 has to spell out its four tiers as steps. Cases can reach web; goldens cannot. |
| E8 | The kit sets `JET_OPT_VERIFY=1` for every case. | `Compiler/JetTestKit/Source/Exec.jet:266`, `:312`; `Tests/Cases/OptVerify/verified_builds_ship_the_machine_code_unverified_builds_do.case:1-8` | O1/O2 steps run with the verifier on. That case shows the verifier does not change machine code. |
| E9 | `requires: tool:node` gives `SKIP-HOST` when node is missing. | `Exec.jet:1135-1145` | A skipped web step proves nothing (AGENTS.md, "a proof that skips on a missing tool proves nothing"). |
| E10 | Sema fuzz differential: the first level must exit 0 and match an `exact-stdout` pin. Each later level must match the first level's exit code and stdout. | `Compiler/test.jet:976-1001`, `:1236-1257`; `Tests/Fuzz/Sema/Differential/manifest.tsv` | The only O0-relative differential in the tree. See A2 for why it cannot hold c11. |
| E11 | DefinedBehavior cases: a hand-written literal per tier (`jet run -O0/-O1/-O2`, `stdout: = "…"`). | `Tests/Cases/DefinedBehavior/argument_order.case`, `division_by_zero.case` | The **closest existing precedent** for independent per-tier oracles. It has no cleanup and no web. |
| E12 | FailureTierParity: the JIT run is checked against `expected.out`, then release and AOT are checked `== jit`. The web matrix uses JS and Wasm literals. | `Tests/Cases/FailureTierParity/failure_contract_matrix_matches_comptime_and_hosted_tiers.case`, `…_web_js_and_wasm.case` | Mixes one independent pin with relation-only tiers. Web runs as `node app.js`. |
| E13 | Web build: `app.wasm` plus the `app.js` host shim, built through the shared native program path. Plain `jet build` defaults to O2. | `Compiler/JetCLI/Source/CLI/BuildWeb.jet:44-104`; `Docs/Spec/Reference/build-and-language-tools.md:37-40` | The web tier is `jet build --target web` (O2) followed by `node .jet/build/app.js`. |
| E14 | `#Defer(when?, scope:?)` runs cleanups newest first. `.Always` is the default; `.Ok` and `.Err` also exist. | `Compiler/Prelude/Markers.jet:950-964`; `Examples/Memory/DeferOutcomes.jet`/`.out` | Gives the cleanup semantics the oracle is derived from. |
| E15 | Argument evaluation is left to right (defined behavior). | `Docs/Spec/spec.md:4917` | Gives "which failure comes first" a spec rule. The oracle does not depend on any implementation's choice. |
| E16 | Per-pass disable list `--opt-disable PASS` (`JET_OPT_DISABLE`), with 21 pass names. | `Compiler/JetIR/Source/Opt.jet:63-100`; `Docs/Spec/Reference/environment.md:74` | Narrows a failing tier down to one pass. c1 can reuse the c11 oracle for each pass. |
| E17 | Comparator self-tests run the kit with `jet` set to `/bin/sh` and use canned `printf` output. | `Compiler/JetTestKit/Tests/CasesSuite.jet:14-18`; `CaseRelations.jet:3-13` | Exactly the "fixture data, not a second evaluator" pattern O5-O7 need. |
| E18 | Tests must not cite card numbers. | `Tests/Guards/card_citations.jet:3-6` | c11's case and fixture comments must describe the behavior without naming the card. |

Tower search (read-only, `card list`/`decision list`): no other card or decision covers independent expected traces, comparator mutation tests or oracle bless policy. The two keyword hits (3593 c8, 6882 c24) are unrelated.

---

## 3. Strongest existing solutions, and what c11 takes from each

| Solution | What it does | What c11 takes |
|---|---|---|
| Csmith (Yang, Chen, Eide, Regehr, "Finding and Understanding Bugs in C Compilers", PLDI 2011) | Differential testing across compilers and optimization levels, with a majority vote as the oracle. | Its documented blind spot is **every implementation agreeing on a wrong answer**. c11 is the check that covers that case. Tier-to-tier relations (E6, E10) stay, but only in addition to the oracle. |
| EMI (Le, Afshari, Su, "Compiler Validation via Equivalence Modulo Inputs", PLDI 2014) | Mutates code that is dead for a given input, then compares the outputs. | Shows why one row should take an **opaque runtime input**, so the optimizer cannot fold the failure path away. |
| WebAssembly spec test suite (`.wast` with `assert_return`/`assert_trap`) | Hand-written expected results, run unchanged on every engine. | One oracle file shared by every tier. Expected traps are part of the oracle, not compared between engines. |
| rustc compiletest (`run-fail`, `--bless`) | Snapshot tests with an explicit bless step. Run-fail tests check panic output. | Blessing is a deliberate act. c11's oracle refuses it entirely, as the kit's `one-of` snapshots already do (E4). |
| Oracle-problem literature (Barr, Harman, McMinn, Shahbaz, Yoo, "The Oracle Problem in Software Testing: A Survey", IEEE TSE 2015) | Separates specified oracles from derived ones (pseudo-oracles, regression oracles). | A trace recorded from O0 is a regression oracle, not a specified one. c11 requires a specified oracle derived from the spec (E14, E15). |
| Mutation adequacy (DeMillo, Lipton, Sayward, "Hints on Test Data Selection", IEEE Computer 1978) | A test is only adequate if it kills mutants. | O5/O6 treat the comparator as the thing under test. "Wrong first error" and "missing cleanup" are the mutants it must kill. The design adds "reordered cleanup" and "extra cleanup". |

---

## 4. Design

### 4.1 Placement and names

- Group `Tests/Cases/Optimizer/`. This is the group the c1 filter already names, so c1 and c7 rows can join it later.
- Case files, in snake_case like their neighbors:
  - Required: `first_error_and_cleanup_match_a_hand_written_trace_on_every_tier.case`.
  - Additive, recommended: `unrecovered_first_error_reports_the_same_stop_on_every_tier.case`.
- Fixture `FirstErrorAndCleanupTrace.fixture/`, holding `main.jet` and the oracle `expected.trace`.
- Proof filter to attach to c11 (through TowerKeeper; workers do not write to Tower): `jet test Compiler --profile cases --filter Optimizer/first_error_and_cleanup`. The comparator test runs under `jet test Compiler/JetTestKit` (packages `#Tests`).
- Comments describe the behavior only, with no card numbers (E18).

### 4.2 The program: two possible failures, several cleanups, one in-band trace

The required row keeps the whole observable trace on **stdout**, so a single byte comparison checks order across both the cleanups and the first error. The first error is recovered at the `run` boundary and printed after every cleanup has run. `Examples/Memory/DeferOutcomes.jet:46-49` states that recovery does not skip or repeat cleanups. Every trace token is a **string literal in the source**, with no `:Debug` formatting, so a reviewer can derive the oracle from the source alone.

The sketch below uses only forms seen in `Examples/ErrorsAndEffects/Errors/TraitBoundFailure.jet`, `ConvertedErrMessage.jet` and `Examples/Memory/DeferOutcomes.jet`. It was run with `jet run -O0`, `jet run -O1` and `jet run -O2` on a dev Batch-21 build (`jet@a0.0.47#c2e7ddaf…`): each run printed exactly the five-line oracle below and exited 0. The recovery value is written `Int{-1}` on purpose. A bare `-1` on its own line continues the `print(…)` above it as a binary minus and fails with `Jet.MissingOperatorHook: No '-' operator is defined for 'Unit'`; `0 - 1` also works. The web tier was not run; it stays preflight work (§8).

```jet
#Error
Fault: enum {
    First,
    Second,

    impl Display {
        display: fn(self) -> String {
            if self == {
                .First -> "First"
                .Second -> "Second"
            }
        }
    }
}

check: fn(name: String, fault: Fault, fails: Bool) -> Int Fault! {
    #Defer { print("cleanup {name}") }
    if fails { return Err(fault) }
    Ok(1)
}

both: fn(fails: Bool) -> Int Fault! {
    #Defer { print("cleanup both") }
    #Defer(.Err) { print("cleanup both on failure") }
    check("first", Fault.First, fails)! + check("second", Fault.Second, fails)!
}

run: fn() {
    total: both(true) !! {
        print("first error: {err}")
        Int{-1}
    }
    print("result {total}")
}
```

The oracle `expected.trace`, derived by hand:

- Operands evaluate left to right (spec.md:4917), so `check("first", …)` runs first.
- That call fails, so `!` returns from `both` at once and `check("second", …)` never runs.
- Cleanups run newest first (Markers.jet:950-953): `check`'s own cleanup, then `both`'s `.Err` cleanup (registered last), then its `.Always` cleanup.
- Recovery then prints the error, and `run` prints the result.

```
cleanup first
cleanup both on failure
cleanup both
first error: First
result -1
```

What this catches:

- A pass that evaluates or hoists the right operand first (`licm`, `sink`, `effect`, `reduce` and so on) produces `cleanup second` / `Second`.
- A pass that drops or merges a cleanup on the failure edge changes the cleanup count.
- A pass that reorders cleanups changes their order.

Required inputs:

- **Literal gate** (`both(true)`, as above). This exercises constant folding and inlining. Folding must preserve the trace.
- **Opaque gate, additive, after the preflight check.** The same program, with `fails` read from `process.args().get(0)` as `Tests/Cases/DefinedBehavior/Rows.fixture/division_by_zero.jet:7` does. The optimizer cannot see this value (the EMI lesson). Whether the web host passes program arguments through `node app.js` has not been verified (preflight P3). If it does not, that is an I9 defect to card, not a reason to drop the web step.

Two clarifications:

- "Deterministic" here means no time, threads, hashing, filesystem or environment reads in the program.
- The additive row lets the error leave `run`. It checks the exit code and the exact stderr report on each tier against a second hand-written file, `expected.unrecovered.err`. It pins the report-rendering path, which the recovered row never reaches.

### 4.3 The oracle never blesses (O2)

The two candidate designs, compared:

| Option | Mechanism | Strength | Weakness |
|---|---|---|---|
| **A (chosen)** | One fixture file `expected.trace`. The kit refuses `--bless` on any `= <path>` assertion whose file name ends in `.trace`, with "REFUSED: hand-written trace oracle: edit by hand". This adds a single condition to the existing refusal in `kit_steps_bless_plan` (`Steps.jet:1016-1026`, E4). | One file shared by all four tiers, so no tier can quietly diverge. The comparator test reads that same file (§4.5). It extends an existing refusal rule rather than adding a new kind of rule (I8). | A small kit change, plus one `#Test` proving the refusal. |
| B | A literal `stdout: = "…"` on each of the four tier steps (E5, as in DefinedBehavior). | No kit change. | Four copies. Someone can "fix" one failing tier by editing only that tier's literal. The comparator test must parse the literals out of the case. |

Under Option A, `.trace` is a file-name convention for test oracles. It is not user-typable Jet syntax, so it does not need registration under I7. If the orchestrator considers a bless-policy change to need a ballot, Option B is the fallback that needs no decision, at the cost of the drift risk above.

The derivation in §4.2 should sit as a comment at the top of the case, in plain words, citing the spec rules. A reviewer can then check the oracle without running anything. Some risk remains: an author could still run O0 and paste its output. No mechanism can rule that out. The derivation comment plus review is the control.

### 4.4 The tier steps (O4)

Each tier asserts **directly against the oracle**. A `== o0` relation may be added after that assertion, but it never replaces it (Csmith lesson).

```
fixture: FirstErrorAndCleanupTrace.fixture
env: NO_COLOR=1
env: JETPACK_ROOT={work}/jetpack
requires: tool:node
step o0: jet run -O0 main.jet
exit: 0
stdout: = expected.trace
stderr: empty
step: jet build -O1 main.jet
exit: 0
step o1: built
exit: 0
stdout: = expected.trace
stderr: empty
step: jet build --release main.jet
exit: 0
step o2: built
exit: 0
stdout: = expected.trace
stderr: empty
step: jet build --target web main.jet
exit: 0
step web: node .jet/build/app.js
exit: 0
stdout: = expected.trace
```

Why each tier is spelled this way:

- **O0** is `jet run -O0`, the stock level of `jet run`.
- **O1 and O2** are the AOT images that the golden tier table defines (`-O1`, `--release`; `Golden.jet:8-10`). This keeps the case's tiers identical to the kit's own tier table.
- **Web** is the stock `jet build`, which is O2 (E13).

`stderr: empty` on web is left out until preflight P2 shows that node prints no warnings there.

The native and web steps do not build under the same allocator checking. When the kit's `checked_alloc` setting is on, `kit_steps_with_checked_alloc` adds `--checked-alloc` to native `jet run`, `jet build` and `jet test` steps and skips web targets (`Steps.jet:1130-1206`), so the O0 run and the O1 and O2 images use checked allocation and the web image does not. This trace has no allocation-dependent output, so the single oracle holds on all four tiers. A later trace row whose output depends on allocation (a size, a count, an out-of-memory path) must not reuse this case's shape without accounting for that difference, or it inherits a hidden tier split.

`requires: tool:node` is good hygiene, but the **closing evidence must record the web step as PASS, never SKIP-HOST** (E9).

A failing tier is narrowed to one pass by rebuilding with `--opt-disable <pass>` (E16). Record that procedure in the case comment, not as extra steps.

### 4.5 Testing the comparator (O5, O6, O7)

New file `Compiler/JetTestKit/Tests/IndependentTrace.jet`, following the `CaseRelations.jet` pattern with `jet` set to `/bin/sh` (E17):

1. **Use the real case, not a copy.** The test reads the real `.case` file from the checkout and parses it with `kit_steps_parse_case`. It asserts the case's shape:
   - four run steps labeled `o0`, `o1`, `o2` and `web`;
   - each with an `exit: 0` and a `stdout: = expected.trace` assertion;
   - no tier whose only stdout check is a `==` relation.

   It then replaces each step's argv with canned commands, keeping every assertion byte for byte: build steps become `jet -c 'exit 0'`, run steps become `jet -c 'cat <canned>'`. It executes the result through `kit_steps_context`/`kit_steps_execute`. The assertions under test are therefore exactly the ones the real case runs.
2. **Canned fixtures**, stored as bytes under `Compiler/JetTestKit/Tests/Fixtures/Steps/IndependentTrace/`:
   - `correct.trace` is byte-identical to the oracle. The test asserts this, so the two files cannot drift apart.
   - `wrong_first_error.trace` has `cleanup second` and `first error: Second` in place of `cleanup first` and `first error: First`.
   - `missing_cleanup.trace` lacks the line `cleanup both on failure`.
   - Recommended extra mutants: `reordered_cleanup.trace` and `extra_cleanup.trace`.
3. **Matrix:**

| Every tier emits | Expected verdict | Proves |
|---|---|---|
| `correct.trace` | PASS | Equal correct traces pass (O5). |
| `wrong_first_error.trace`, identically on all four | FAIL | All tiers agreeing on a wrong first error still fails (O6). |
| `missing_cleanup.trace`, identically on all four | FAIL | All tiers missing the same cleanup still fails (O6). |
| correct on three tiers, `wrong_first_error.trace` on one | FAIL | A single bad tier is caught. |
| `reordered_cleanup.trace` / `extra_cleanup.trace` | FAIL | Cleanup order and count are checked exactly. |
| **Control:** a relation-only variant (`o1`/`o2`/`web` assert `stdout: == o0`) with `wrong_first_error.trace` everywhere | **PASS** | Shows that independence is what catches the defect. Relation-only parity cannot (Csmith blind spot). |
| **Bless control:** `--bless <id>` with `wrong_first_error.trace` | REFUSED, and the oracle file is byte-unchanged | Blessing cannot launder a wrong trace (Option A). |

No step in this test runs a compiler or models Jet. The traces are fixture bytes (O7).

---

## 5. Claims attacked

| # | Claim | Attack | Result |
|---|---|---|---|
| A1 | "Tier parity (`== o0`) proves the tiers are correct." | When every tier is wrong in the same way, a relation-only check passes. The §4.5 control row demonstrates it. | Rejected as an oracle. Allowed only in addition. |
| A2 | "The fuzz differential already does c11." | It requires the O0 run to exit 0 (`test.jet:1239`). It compares later levels only on exit code and stdout, never stderr (`:1249-1255`). It pins O0 alone (`:1241`). It has no web tier. Its levels are `jet run -O0/-O1/-O2` (`:1075-1077`, `CORE_LEVELS` at `:777`). | Rejected as c11's home. It stays a useful wide-coverage relation check. |
| A3 | "Golden `.out` files are independent oracles." | They are blessed from the first tier's output (`Expect.jet:78-84`). Per-tier overrides (`Golden.jet:121-131`) can quietly accept a bad tier. | Rejected for c11. §4.3 Option A fixes this. |
| A4 | "Exact equality checks cleanup count and order." | True only within a single stream. Order between stdout cleanups and a stderr error report cannot be observed. | Accepted, with the requirement that the trace is in-band (§4.2). |
| A5 | "A hand-written oracle is independent." | Not if the author recorded O0's output and pasted it. | Partly mitigated by the bless refusal, the literal-only tokens and the derivation comment. The remaining risk is stated in §4.3. |
| A6 | "The case is deterministic on every host." | Things that could vary: node warnings on stderr, checked-alloc flags added to native steps but not web steps (`Steps.jet:1130-1206`), `JET_OPT_VERIFY` (E8), color output. | Mitigated by `NO_COLOR=1`, no host reads, the web `stderr` check held back until P2, and the kit's fixed environment. The checked-alloc split is harmless here only because the trace has no allocation-dependent output (§4.4); an allocation-sensitive row must account for it. |
| A7 | "The web step proves the web tier." | A missing node gives SKIP-HOST (E9). The web step also runs at O2 only, so it cannot separate an O0 web backend defect from an optimizer defect. | Closing evidence must show PASS. A web `-O0` row is recommended but not required by the c11 wording (G5). |
| A8 | "c11 covers O0 completely." | Under I9, O0 includes comptime. c11 lists only O0, O1, O2 and web, and a comptime row would need a pure trace (a returned `String`, not `print`). | Out of c11's wording. Offered to the owner as an extra criterion (G4). This review does not widen c11. |
| A9 | "Testing the kit's `=` assertion is testing the comparator." | Only if the assertions tested are the case's own. A hand-copied set of assertions can drift from the real case. | Fixed by §4.5 step 1, which parses and rewrites the real case. |
| A10 | "The kit's tier table and the case agree on what O1 and O2 are." | `jet run -O1` (used in DefinedBehavior and fuzz) and an `-O1` AOT image are different code paths. | The case uses the AOT images, matching `Golden.jet:8-10`. A `jet run -O1/-O2` row is additive and optional. |

---

## 6. Gaps: each becomes a criterion or a ballot (routed by the orchestrator through TowerKeeper)

| # | Gap | Proposed disposition |
|---|---|---|
| G1 | c11 assumes "the existing differential harness (c1/c7)", but neither exists yet. | Owner or orchestrator decides the order. Recommended: land the `Tests/Cases/Optimizer/` group with c11 as its first row, and record on the card that c1 reuses `expected.trace` as the oracle for each pass (O0 plus `--opt-disable` of every pass except one, E16). The other option is to block c11 on c1. Either way the c11 text stays unchanged. |
| G2 | c7's proof (`--profile golden … on web`) cannot run web, because the golden profile has no web tier. | Add a criterion on 6971 for c7: either move c7's proof to the cases profile or add a web tier to the golden tier table. The latter is a larger kit change. |
| G3 | c11 has no `proof` field. | Attach `{profile: cases, filter: Optimizer/first_error_and_cleanup}`, plus the packages `#Test` filter `IndependentTrace`. |
| G4 | The comptime (O0 under I9) trace is not covered by c11. | Offer an extra criterion. Do not widen c11. |
| G5 | Web runs at O2 only. | Recommended additive row `jet build --target web -O0`. Preflight P1 checks that the flag combination is accepted. |
| G6 | Option A changes testkit bless policy. | Implementation detail inside the card's scope. Option B is the fallback needing no decision if the orchestrator wants a ballot. |

---

## 7. Binding cutover list

| Path | Change |
|---|---|
| `Tests/Cases/Optimizer/first_error_and_cleanup_match_a_hand_written_trace_on_every_tier.case` | New. Four tier step groups, each asserting `= expected.trace`. A derivation comment, with no card numbers. |
| `Tests/Cases/Optimizer/FirstErrorAndCleanupTrace.fixture/main.jet` | New. The program from §4.2. |
| `Tests/Cases/Optimizer/FirstErrorAndCleanupTrace.fixture/expected.trace` | New. The hand-written oracle. |
| `Tests/Cases/Optimizer/unrecovered_first_error_reports_the_same_stop_on_every_tier.case` and `expected.unrecovered.err` | New, additive. Exit code and stderr report on each tier. |
| `Compiler/JetTestKit/Source/Steps.jet` (`kit_steps_bless_plan`) | Option A: refuse bless for `.trace` oracle assertions. |
| `Compiler/JetTestKit/Tests/IndependentTrace.jet` and `Compiler/JetTestKit/Tests/Fixtures/Steps/IndependentTrace/*.trace` | New. The comparator matrix, the relation-only control and the bless control. |
| `Tests/known-failing.tsv` | Only if a tier fails on first run. The row must name its owner, and it is removed only after a real passing run. |

Nothing is deleted: no existing mechanism has this meaning. The DefinedBehavior and FailureTierParity cases keep their own scope.

---

## 8. Preflight and close proof (not run in this review)

Preflight, read-only and cheap, on the batch compiler:

- P1. `jet build --target web -O0 main.jet` is accepted (G5).
- P2. `node .jet/build/app.js` prints nothing on stderr for the traced program.
- P3. The web host passes program arguments through (needed for the opaque-gate row).
- P4. `jet check main.jet` is clean for the §4.2 sketch. (Its `jet run` on O0, O1 and O2 already matched the oracle; see §4.2.)

Close proof (AGENTS.md, "Targeted close gate"):

- `jet test Compiler --profile cases --filter Optimizer/first_error_and_cleanup`. Every tier PASS, the web step PASS and not SKIP-HOST.
- `jet test Compiler/JetTestKit --filter IndependentTrace`. Every row in the matrix matches its expected verdict, including the relation-only control (PASS) and the bless control (REFUSED, oracle unchanged).
- A repo-wide `jet check --keep-going`, `jet test Tests/Guards` (which includes `card_citations`) and `jet test Tests/Guards/AcronymPathCase` (its own package, which the `Tests/Guards` run leaves out).

Each run is recorded with the command, the compiler identity and the result.
