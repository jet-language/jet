# Submission intake and batch integration

Workers write code and submit it. The orchestrator builds, tests and lands it.
A worker never commits, builds the compiler, or runs a suite, census, chain or
release.

## What a worker runs

`jet check` of the files it touched and a single-file `jet run` or `jet test`
of a test it wrote, one at a time, under `nice`, with the admitted seed or the
batch compiler the orchestrator last announced. A submission that touches
`Compiler/` or `Core/` also runs the three guards a census most often fails
on, on the worker's composed tree: `Tests/Guards/closed_lists.jet`,
`Tests/Guards/copy_ratchet.jet` and `Tests/Guards/core_builtins_door.jet`,
plus `Tests/Guards/comment_spellings.jet` when it touches comment markers or
generated Jet text, and writes their results in its `msg`. The orchestrator
refuses such a submission at intake when the results are missing; a census
should never be the first to find a guard row. Anything that needs a freshly
built compiler goes in the submission's `tests`.

A package's unit tests run with the environment the landing suite gives them:
`JET`, `JET_BIN` and `JET_COMPILER_IDENTITY` naming the batch compiler and
`JET_TOOLCHAIN_ROOT` the checked tree. A failure that names a missing
compiler identity or a toolchain input outside the tree is the run's setup,
never a finding to record.

The worker never builds the compiler and never runs the submission gate,
suites, censuses or chains. It submits and moves straight on to its next task.
At intake the orchestrator runs a quick, narrow, targeted check on each
submission: the lander's submission gate on the patch applied to the current
train's composed tree, with that train's already-built compiler. The gate runs
the guards, the Core coverage ratchet, the formatter pins, every generator's
`--check` and every `Jetpack/Bootstrap/Check.jet --area` in keep-going
mode. Every finding goes back to the worker as one list, and the worker fixes
the whole list in one pass alongside its new work. Only a submission with a
clean gate enters a train.

A change that makes sema, a guard or a gate stricter names the rule's reach in
its `msg`. The gate sweeps it against every Jet source it can reach (Core,
Compiler, Jetpack, Tools, Examples, every `tests/` tree, case fixture and
template), and every hit is fixed in one pass.

The census builds with the previous batch compiler, which lacks the new rule,
so it cannot see the rule's hits in the compiler's own build; the next cycle,
whose seed carries the rule, fails on them instead. So the hits are fixed in
the rule's own submission or in one it stacks on, and intake refuses a
rule-tightening submission that carries neither. A census failure that no
submission explains is this case: the previous cycle's rule broke `dev`'s
self-build, and the orchestrator fixes the hits on `dev` before any other
landing.

## The submission

One folder per submission in the orchestrator's inbox
(`$JET_SCRATCH_ROOT/lanes/<orchestrator>/inbox/<Worker>-<n>/`), never reused:

- `patch`: `git diff --binary --full-index` against a recent `dev`. The worker
  makes it with `git -C <its export> diff`, never by committing, and never with
  `GIT_DIR`, `GIT_INDEX_FILE` or `GIT_WORK_TREE` exported.
- `msg`: the commit message: what, why, evidence, disclosures.
- `tests`: one command per line, run from the tree root, with `jet` meaning
  the batch compiler. Name the narrowest proof.
- `cards`: one `#card cN claim` line per criterion claimed. `N` in `cN` is the
  criterion's stable `n` as `tower card show` prints it, never its place in
  the list: the two part once a row is deleted, and counting places meets the
  wrong row.
- `meta`: `base: <sha>`, `stack: <earlier submissions it needs, or none>`,
  `seed: none` or `seed: <what the seed must carry>`.

A patch that touches Compiler/JetIR, Compiler/JetBackend or
Compiler/JetRuntime lists `jet Tools/Perf/CodegenCeiling.jet --check` in its
`tests`, the codegen gate over the golden machine-code catalog. The gate needs
a compiler built from the patch, so it runs on the next batch compiler. A
count above golden fails the submission, and the gate prints each instruction
the row's golden listing lacks with its function and source line (GREW). A
patch that lowers a count carries the gate's `--update` of
`Tools/Perf/CodegenCeiling/golden.tsv` and `listing.tsv`, and its `msg` gives
the before and after counts.

`Tools/Perf/CodegenCeiling.jet --check` refuses a stale `listing.tsv` (STALE).
A recording in AT&T syntax is stale. So is a row whose counts equal golden
but whose instructions differ from what was recorded. So a patch that keeps
the counts but changes a recorded function's instructions also carries the
gate's `--update`.

A patch that adds Prelude or registry rows (a dispatcher row, a fixed
signature, a new reserved member, a runtime export) and also uses them from
Core cannot pass the census, because the census checks Core with the admitted
seed. Split it: part a adds the rows, runtime and tables with no Core use;
part b uses them, says `seed: <part a>`, and lands on the first seed that
carries part a.

Generated files (a `generated by Tools/…; do not edit` header) are left out of
a patch: integration discards their hunks and reruns their generators. A patch
whose only conflicts are in whole generated files still lands: the lander
applies it without those hunks and their generators rewrite the files. A
patch that changes a diagnostic row carries the explain pages
`jet generate.jet` writes for it under `Docs/Site/Dist/e`. A worker
that moves a line of a Core file regenerates every golden citing
`<corelib>/<that file>:LINE`.

## A batch

Batches run as a rolling train, and trains overlap: the next train's census
starts on the current train's composed tree while the current train tests, so
it launches already clean when the current train lands. Trains run
continuously. When a train's preflight or census finds failures, every
failure is collected in one pass and goes to its owner as one list. After the
fixes, the train retests only the affected rows and continues. It never
restarts to find the next failure. A train leaves about every 45 minutes, or
sooner when a heavy slot is free, with every ready submission that is not
waiting on a seed, in stack order. It lands whatever passed. One failing
submission is set aside and the rest land in the same cycle; a train is never
rebuilt from the start for one submission. A submission whose patch changes no
build input of the compiler, the runtime or Core is tested with the last
train's compiler and lands without a census. The orchestrator may hand the
train to the Lander it names (AGENTS.md, Delegation):

1. Export `dev` and apply every ready submission, excluding generated files.
   A conflict only in whole generated files drops their hunks and reruns
   their generators; a conflict inside a generated region keeps the base side
   and is regenerated; a conflict in a `.tsv` row table keeps both sides'
   rows. Only a conflict in hand-written source, or a failed stack
   dependency, sets the submission aside.
2. Rerun every generator the batch touched, on the composed tree.
3. One collect-all census: check, build, guards, runtime pack, self-check,
   Core self-check, and the codegen gate with the built compiler
   (`jet Tools/Perf/CodegenCeiling.jet --check --jet <built jet>`, about two
   seconds). Then the repository ratchets, every submission's `tests` with the
   built compiler, and every golden that cites a touched Core or Prelude line.
4. If the census fails, set aside every submission its rows name, with that
   worker's later submissions, and rerun the rest in the same cycle.
5. Send each author every failure attributed to it, in one message. Announce
   the batch compiler's path for workers' checks.
6. Land each passing submission on `dev` as its own commit (its rebased patch,
   with a `Lane:` trailer), then one commit with the regenerated tables. Refuse
   to land if `dev` moved in build inputs since the batch's base. Meet each
   `cards` claim on Tower with the batch as evidence, then delete the landed
   inbox folders.

Part b submissions join the first batch after a seed carrying their part a is
published.

A train that changes the version, the engine protocol or a C dependency makes
the admitted seed's `jetpack` disagree with the batch compiler. The batch then
tests with the `jetpack` its own census built, placed beside the batch
compiler, never with the seed's.

## Train speed

A train's cost is its repeats, not its stages. One build and census take about
20 minutes, but t22 (2026-11-11) took more than two hours across seven census
runs and one 39-minute full test pass. These rules bind every train:

1. **Gate before the build.** After composing, run a keep-going `jet check`
   with the admitted seed on every package a submission touches. A row that is
   new in a touched file sets that submission (and its stack) aside before the
   build. Rows already red on the base, and rows a `seed:`-split part b
   expects, don't count.
2. **One build per train.** A failure after the build never restarts the
   train. Set the failing submission aside and land the rest on the same build.
   Rebuild only when a set-aside submission changed compiler, runtime or Core
   build inputs, and then only once for all of them.
3. **Affected rows first, then the whole suite.** Each submission's own
   `tests` lines run first. Then the rows its paths reach: a `Compiler/`
   submission reaches the ui and golden profiles, and any other package
   reaches its own tests. Run them in parallel shards sized to MemAvailable
   minus 12 GiB, with each jet capped at 16 GiB. The submissions that pass
   land. Then, on the train's compiler, the whole suite runs in collect-all
   mode (the cases profile beside ui, golden and core) while the next train
   composes and gates. Its failing rows are compared with the previous
   cycle's run, and every new one goes back at once to its candidate
   submissions, so a regression is found within one cycle, never across
   several.
4. **Fail fast.** The moment one of a submission's rows is red, mark it set
   aside and keep testing the others. Triage never waits for the whole pass.
5. **Independent trains.** Compose the next train on `dev` plus its own
   submissions whenever its paths are disjoint from the current train's, and
   gate it while the current train builds and tests. Rebase only overlapping
   submissions, after the current train lands.
6. **Small trains.** About eight submissions, grouped so one owner's stack
   can't hold the others.
7. **A sealed tree.** The composed tree lives in a sealed subdirectory that is
   read-only for the length of the run. Nobody but the lander writes, moves or
   deletes anything under the train directory, and nobody copies from it:
   workers compose their own trees from git objects or a published seed.
   Area checks and tests run with an empty scratch directory as their working
   directory, never the tree.
8. **Timings in every report.** Each train `REPORT.md` has a stage table
   (compose, gate, build, census, tests, regen, land) with wall minutes, and
   every restart names its cause.
9. **Two trains in flight.** While MemAvailable stays above 12 GiB, the next
   train composes, gates and builds alongside the current one, on disjoint
   paths. Cut trains back to back, so the build slot is never empty while the
   inbox holds ready submissions.
10. **Direct lands.** A submission that changes no build input of the
    compiler, the runtime or Core is tested with the last train's compiler and
    lands on `dev` at once as its own commit, without joining a train. Sweep
    the inbox for such submissions at every landing.
11. **Priority-0 `dev` integration — never starve closure behind branch builds.**
    Do not run N branch integrators concurrently fighting over one global build
    lock while `dev` waits and zero Tower cards close. Consume disjoint
    zero-build worker output in small closeable waves directly onto `dev`
    (Priority 0), build once, fan out parallel read-only fresh-context
    verifiers, and close every verified card on Tower before kicking off the
    next wave's build.
12. **Lock hygiene (builds only, FD-free, atomic updates).** Acquire the heavy
    build lock *only* for compiler builds and runtime packs — never for
    read-only `jet check`, file sweeps, or targeted tests. Use an FD-free atomic
    `mkdir` lock with dead-PID and empty-dir recovery (never `flock` inside
    agent shells), and update any live lock wrapper via atomic `mv`, never
    in-place truncation.
13. **No unfiltered suites in worker runs.** Workers and single-card polish runs
    must always pass `--filter` for targeted proof; unfiltered `--profile
    golden`, `ui`, or `cases` runs are reserved for the full-suite cadence.
14. **Release every train.** After a train that changes a compiler, runtime
    or Core build input lands, `jet run Tools/Release/Main.jet -- admit
    COMMIT` runs on that commit in the next free build slot, alternating with
    trains. Admit writes the owner's current release, so the owner's `jet`
    stays at most one train behind `dev`. A failed admit reports every lost
    row in one pass, routes each root to its owner and leaves `dev` and the
    previous release untouched; it never holds the next train.
12. **Never retest what passed.** Every train carries the next JET_VERSION
    bump as its first submission, and its census writes the `Land.jet
    receipt`, so the landed train commit is the release commit and admit
    needs no extra preflight. Admit always runs with `--reuse` naming the
    previous admit's work directory: only rows whose files changed run again.
    Admit's own new work is the fixed point, the pack and the pinned tool
    checks.
13. **No reds reach a train.** Before staging, the worker runs every row its
    `tests` file names on the newest published seed and writes the pass line
    for each in `msg`. A row that needs the submission's own compiler change
    is named as such, and the lander runs those rows first on the train's
    built compiler, returning any red at once. A train that sets a submission
    aside has paid a whole census and test pass for nothing.
14. **Direct lands run the guards they reach.** A direct land runs the
    submission's rows plus every `Tests/Guards` row whose inputs its paths
    touch, in shards, before it lands. A guard red found on `dev` later is
    a lander defect. A direct that touches `Core/`, `Compiler/` or
    `Tools/Agent/` also runs the cheap ratchets of its reach (CoreCoverage
    and CoreSurfaceLedger `--check`) and lands only when all pass, so a
    direct never lands a census red.
15. **The speed gate.** Every release admit (rule 11) runs the train speed
    gate on its commit: `Tools/Perf/CompileThroughput/Throughput.jet
    --against` the seed that built it, three interleaved rounds of
    `jet build Compiler` per compiler, judged on user plus system CPU
    seconds, instructions:u and each top-level phase's CPU from the
    compiler's own trace. A rise over 10%, or a verdict it can't judge,
    fails the admit, and its `speed` row names the quantities that grew.
    The new compiler then compiles the corpus at check, O0 and release.
    Every compile is a row of the release's `evidence/throughput.tsv`, the
    throughput ledger of every wave. Every batch build is gated too:
    `Throughput.jet --batch` with the previous batch's build directory
    and its own, judged on CPU, traced CPU and each process's phase CPU
    from the two builds' traces; a rise over 10% fails the batch.
16. **Census by reach, sized to memory.** The census runs check, build and
    the guard shards at once, then self-checks beside the Jetpack areas. It
    runs only the areas a submission's paths reach. The area budget is
    MemAvailable at launch minus 12 GiB, capped at 32 GiB. Each REPORT
    records every phase's seconds.
17. **The latency target is 15 minutes.** Each REPORT records, per
    submission, the minutes from staging to landing, split into inbox wait,
    gate, census, build, tests, set-aside and land. A submission over 15
    minutes names the stage that cost it.
18. **Sweep the cards daily.** Each lane spends 20 minutes a day on every
    open criterion of its epoch's cards. It sends the orchestrator `MEET
    #card cN: evidence` for each one already met by the code or an existing
    test, and `DROP #card cN: reason` for each one that's obsolete or
    superseded (not for one that's merely unmet). The orchestrator records
    them in batches.
19. **Speed work names its step.** A speed submission names the step of the
    compile-speed plan it serves (#5479). Until the language is stable,
    architectural steps and regression fixes land, and a gain from tuning
    one function, loop or constant waits.
20. **Express trains and set-aside by reach.** A staged submission enters
    the express queue at once and never waits for a batch. A direct
    submission (docs, tools or tests only, with no `Compiler/`, `Core/`,
    `Jetpack/` or `Examples/` path) runs its own rows and every guard on the
    current train compiler, then lands under the shared land lock. Any other
    submission starts its own one-submission train, with its own build,
    census and rows, and is never held by another owner's red. At most two
    run at once, each only while the declared memory caps leave its census
    inside 40 GiB and MemAvailable minus 12 GiB stays at 16 GiB or more. A
    clean train lands at once. In a multi-submission train, a submission that
    goes red after the build is set aside. If it touched no compiler input,
    the rest lands on the same build. If it did, the tree is rebuilt and
    re-censused by reach (build, guards, self-checks and the Jetpack areas
    its paths reach), never in full, and then the rest lands. Whole-profile
    ui and golden runs are sharded four ways.
21. **Built on the dev tip.** A patch is a diff against the `dev` tip of the
    hour it was written, never against a train tree, a batch export or another
    worker's stack that has not landed. Intake runs `git apply --check` on the
    current `dev` tip (plus the patch's declared `stack:`) and refuses a patch
    that fails, before it is staged. A refused patch goes straight back to its
    worker to rebase; it never costs a train.
22. **A Core half proves itself on the seed.** A submission that changes
    `Core/` runs, on the newest batch compiler and before it is submitted,
    `jet Compiler/Toolchain/PreludeRows/Main.jet --check` (it checks all of
    Core) and a single-file `jet run` of a program that calls every Core
    function the patch adds or changes, so the lowering of each one runs. Both
    pass lines go in its `msg`. A `seed:` part b names the batch compiler that
    carries its part a and runs both checks on that compiler. The lander runs
    the same PreludeRows check on the composed tree before the build and sets
    aside any submission it refuses. A part b that the seed cannot compile or
    lower goes back to its part a's owner as a compiler fix, never into a
    train to find out.
23. **Guards and ratchets before the build.** On the composed tree and with
    the seed, the lander runs every repository ratchet `--check` (after
    regenerating the generated files) and `jet test Tests/Guards`, and
    compares the guard findings row by row with `dev`'s last run. A new row
    (a spelling, a copy over its ceiling, a decision ID, an example grant)
    sets aside the submission whose paths it names. A guard red found on
    `dev` after a landing is a lander defect. The unit tests of every compiler
    package a train touches run beside its suites, and a new red there holds
    the submission that caused it, like any suite row.
24. **Close in the same hour.** When a train lands, the orchestrator meets
    every criterion its rows proved within the hour, with the landed commit as
    evidence. Then it reports to the owner in criteria met and open criteria
    left per epoch, never in activity. A submission sitting in the inbox while
    the build slot is idle, or a proven criterion left unmet, is an
    orchestrator failure, fixed the same hour.
25. **Refuse stale patches on arrival.** A patch is checked with `git apply
    --check` against the current train tip (or the `dev` tip when no train
    is composing) the minute it arrives, and goes straight back to its worker
    if it fails. A stale patch is never discovered when the train is
    composed: on 2026-11-25 two such patches cost a full recompose.
26. **A train freezes when its gate starts.** Nothing joins a train once
    its preflight has begun. A submission that arrives later starts the
    next train, which launches the moment this one's build compiles. Adding
    late patches to a composed train cost batch 49 four recomposes and two
    regenerations.
27. **The gate is the seed's build, not a check.** The preflight before the
    launch is `Land.jet census`, which includes the seed's keep-going `jet
    build` and its Core body recheck. A `jet check`-only preflight passed
    batch 49 while the seed's self-hosted checker could not read a Core
    marker the batch added, and its stage-1 build failed.
28. **The split comes from the submission, never a guess.** A submission
    whose Core, Prelude or test half needs the compiler half it ships names
    the split in `meta` (`seed: <part a>`), and the orchestrator places part
    a before the stage-1 tip and part b after it exactly as named. A Core
    marker, contract or row is a part b by default. A submission without
    the line is refused at intake.
29. **Land on the build.** The moment the train's final compiler builds,
    its commits land on `dev` and `master` is merged. The suites, proofs and
    gates then run on the landed commit, and a new red goes back to its
    owner the same hour. No train ever waits for its suite to land.
30. **The orchestrator composes nothing by hand that a tool can do.**
    Composing, regenerating, splitting into stages, the preflight, the
    build and the landing are one script run per train. A step the script
    lacks is added to the script the same day it is first done by hand, so
    it is never done by hand twice.


`Tools/Agent/Land.jet batch` runs rules 1 to 4, 7 and 8 itself: the seed gate
of every touched package from an empty directory, one `precommit`, the
affected rows in memory-sized waves on a sealed export with an immediate
rerun on `HEAD`, the set-aside of a red job (with only the jobs whose patches
no longer apply without it; a negative test fixture is never gated), and the
stage table at the end of `batch-land.log`. Rules 5 and 6 are the lander's
when it cuts and schedules the trains.

`jet Tools/Agent/Land.jet cycle` is the only landing loop; nobody hand-runs a
cycle or suite script. Each cycle lands every queued submission as one batch
with the full census (bisecting a failed batch, so only the submissions a
census row's file names are held back), picks the batch compiler (the census
build when the landed tip's tree is the census snapshot's tree, else one
census build of the tip; the cycle log names which, with both trees), runs
the landed `tests` lines and the cases, ui, golden and core profiles on it,
and writes `$JET_RUN_ROOT/cycles/<id>/{cycle.log,fails.txt,new.txt,fixed.txt}`
against the previous cycle. Each new row names its candidate submissions, and
their result files get it.

A batch that is joined, built and tested already lands through the same loop
in two steps. `cycle ready COMMIT JET_DIR RESULTS BEFORE REMOTE` judges the
finished commit with its compiler and results against those of `dev`
(`Tools/Agent/LandReady.jet` says how the folders look), writes the same cycle
folder and stops. The results hold the landing page with what checking costs
beside `dev`'s compiler; more than 5 % dearer stands in its first line. `cycle
land ID COMMIT WHO` is the owner's or the
orchestrator's word: it judges everything again, moves `dev` by a fast-forward
and reads it back. A finding that is let through stands by name in
`accepted.tsv`, with who and why.
