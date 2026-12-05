# Card and milestone closeout

This is the sole detailed cadence for the orchestration, Tower, and verify
skills. `AGENTS.md` remains the policy authority. The board is the work ledger;
chat, worker receipts, and local notes do not replace it.

## Diagnose, then batch fix

Before repairing a set of failures, diagnose the requested corpus once and
classify all visible blockers. Rank root causes by the items each blocks and
cumulative coverage (Pareto). Fix the highest-coverage set together, then run
one proof per batch. Do not loop one error at a time unless the owner orders
it. Keep the findings in Tower; this does not authorize unrelated broad proof.

## One integration line

All work lands directly on `dev`, the one integration line, in small commits
that stage only the writer's own paths. The repository has exactly two
branches, `master` and `dev`, and one dev worktree; never create another
branch, worktree, or ref (see `AGENTS.md`).

`master` advances only when an epoch or milestone is accomplished and its proof
gate passes. Use the commit-bound sweep and fresh review below; individual
patches do not substitute for milestone evidence.

## Compiler releases

The a0.0.N releases in `~/.local/share/jet-seeds` carry a validated compiler
from `dev` to `master`; `jet` on PATH runs `current`. `admit` refuses a HEAD
whose `JET_VERSION` (Jetpack/PackageModel/Source/Manifest/Manifest.jet) is not
the release it names, so the first landing after a release raises N. After landings, run
`jet run Tools/Release/Main.jet -- admit <dev HEAD>` on the newest HEAD, one run
at a time (it holds a lock and takes a build slot). It builds the self-host
chain from `current` without Rust and requires the fixed point, checks that the
runtime pack rebuilds byte for byte, runs the Jetpack census and the golden, ui
and cases suites against `current`, and reports every result. A row `current`
passes and the candidate loses needs a line in `--dispositions` naming its card.
It releases only with at least `--min-gains` (default 10) gained rows. On a pass
it assembles the next a0.0.N and publishes it, stopping at the first failure:
the commit must be on `origin/dev`, then the annotated tag (`TAG_MSG`) on it,
`git push origin a0.0.N`, `jet run Tools/Release/Main.jet -- candidate
<seeds>/a0.0.N` and `jet run Tools/Release/Main.jet -- publish <seeds>/a0.0.N`,
the one route to a GitHub release (jet, IDENTITY, checksums, the seed archive
and the signed candidate record). `candidate` signs with the `jet-release` key
(`jet registry keygen --registry jet-release` once; the run does not start
without it); `publish` refuses any release that no longer matches that record.
Only a published release gets its `current.env` and PASS; a failed step leaves
it unadmitted and prints the steps left. Main then runs the printed commands:
`jet-use a0.0.N`, `git merge --no-ff -F a0.0.N/MERGE_MSG` on `master` and the
push of `master`. The tool never moves `current`, merges or pushes `master`.
`jet-use` also rolls back, but only to a release whose evidence passed;
`jet-which` names the current one.

## Card loop

Repeat this sequence for each requested card or bounded slice:

1. Query Tower. If an actively claimed card has every criterion met and no open
   gate, close it and confirm a fresh query shows `done` before claiming or
   briefing anything else.
2. Brief and dispatch one bounded slice with one named implementer and a named
   close owner. Keep paths disjoint when independent slices are approved.
3. Harvest the worker's submission ([`intake.md`](intake.md)), or accept
   prose/static work with `DOCS ONLY`; return an incomplete submission with
   the exact missing item. Workers never commit, write Tower, close cards,
   claim unrun proof, or spawn workers.
4. Inspect the owned diff and integrate the complete cutover into the intended
   tree. Do not lose a coherent patch, overwrite another task's paths, or leave
   callers, tests, tools, docs, generated uses, environment variables, or CLI
   spellings on the obsolete contract.
5. Verify in three stages on the integrated tree after one batch build:
   (a) **Stage 1 (zero-token mechanical pre-flight):** run the exact focused
   proof named by each card's observable criterion, its named cases, UI
   snapshots and goldens, `.case` syntax checks (`# reason` on `~`, `!~` and
   `.filter(`; adjacent `unset:`), the `Tests/known-failing.tsv` rows, and the
   card's open ballots; bounce any `FAIL`/`REFUSED`/`0 selected` card straight
   to its owner, and skip review for a ballot-blocked card, without spending an
   adversarial reviewer. (b) **Stage 2 (one fresh-context adversarial pass):**
   run once per preflight-green card to catch missed edge cases, cutover
   leftovers, and tier drift, with a high-reasoning model for compiler, sema,
   IR, memory-safety and security cards and a lighter pass for docs, CLI and
   table cards. (c) **Stage 3
   (delta-only re-check):** after a surgical fix for an isolated blocker,
   re-check only the fixed blocker and its regression filter (mechanically for
   test/ledger/snapshot/wording fixes; targeted check for localized code fixes)
   rather than repeating a full-card audit. Group failures by root and return
   each owner's complete list in one message. A nearby suite, type-check,
   worker receipt, or absence of an error is not a substitute.
6. Record the command and its result as criteria evidence. Close immediately
   when the criteria are met, then query Tower again for `done`.
7. Refill only after `done` is confirmed. Keep blockers, owner gates, and
   handoffs in Tower; do not maintain a competing task ledger.

A source-only result can satisfy only source/static criteria. It cannot mark an
unrun runtime, execution tier, diagnostic, snapshot, golden, or generated
artifact proof green. If a proof was not run, record it as unknown or pending.

## Linked-card milestone

After **every linked card** for a milestone is `done`, freeze the integrated
source in a commit. The orchestrator records the commit-bound token with
Tower, then the gate checks it:

```sh
tower milestone closeout MILESTONE --commit "$(git rev-parse HEAD)" --by AGENT
jet Tools/Agent/CloseoutGate.jet check MILESTONE
```

The gate must select the frozen source commit, a qualified candidate at that
commit, and a review-ready milestone. Only that token authorizes **one composed
targeted sweep** and **one fresh-context integrated-diff review**, covering
every applicable I9 tier. Broad proof, an unfiltered conformance census, and `Tools/Agent/VerifyFull.jet` do not
substitute for card evidence and refuse without the token. Do not reuse a
token after the source changes.

The fresh reviewer receives the integrated milestone diff, acceptance criteria,
relevant authority and invariants, and implementation evidence. The review
checks concrete bugs, missed paths, false-green evidence, invariant breaks,
stale decisions, scope drift, duplicate mechanisms, orphaned work, and I9
drift. The reviewer does not implement. A finding reopens only its owning card
and affected criteria: fix it in the named implementation slice, integrate the
delta, run its affected focused proof, close the card, freeze the new source,
and open a new token before resuming the composed sweep.

## Batched verification and completion

Verification follows the standing work order in [`../SKILL.md`](../SKILL.md):
workers implement and commit; the orchestrator proves the batch. Source
receipts never become runtime proof.

Successful completion requires every requested path integrated, every
applicable criterion evidenced, and Tower showing the true completed state.
An honest blocked return is allowed only after all reachable work is finished
and every remaining path has a concrete owner gate or external blocker,
responsible party, and continuation condition in Tower. Agent-fixable failures
are work, not external blockers. Leave unmet criteria open and say blocked,
not done. In either outcome, account for every worker, proof, worktree, branch,
and handoff; nothing may remain unowned or silently in flight. Then delete the
scratch of every integrated item (exports, build trees, staged patches, test
scratch, logs and superseded compilers), as `AGENTS.md` requires, and report
the scratch disk's free space with the closeout.
