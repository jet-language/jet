---
name: orchestration
description: >-
  Coordinate bounded Jet delivery from worker brief through integration and
  honest closure. Use for disjoint implementation waves, card delivery, or
  milestone closeout; not for audits, research, or an unrequested phase override.
---

# Orchestration

Read `AGENTS.md` first. This root is a router; load only the reference that
matches the work:

| Need | Read |
|---|---|
| Brief a worker, dispatch a slice, or harvest a receipt | [`references/dispatch.md`](references/dispatch.md) |
| Take worker submissions, run a batch, or land on `dev` | [`references/intake.md`](references/intake.md) |
| Diagnose and batch failures, integrate, or gate `master` | [`references/closeout.md`](references/closeout.md) |
| Review a new, draft, or changed full ballot | [`references/ballot-review.md`](references/ballot-review.md) |
| Recover after a crash, timeout, or tangled integration | [`references/recovery.md`](references/recovery.md) |
| Shared artifacts and bounded build output | [`references/resources.md`](references/resources.md) |

## Authority and outcome

- Tower is the only work ledger. `AGENTS.md` is policy; these references
  describe dispatch and delivery mechanics.
- One named implementer owns each coherent patch. Concurrent slices have
  disjoint writable paths and one named close owner. Integrate the complete
  greenfield cutover: callers, tests, tools, docs, generated uses, environment
  variables, and CLI spellings that consume the changed contract.
- A worker returns a bounded patch, source evidence, a blocker, or a receipt. A
  worker never writes Tower, closes a card, claims unrun proof, or spawns a
  worker. The orchestrator owns integration, criteria evidence, Tower state,
  and closeout.
- Submissions and `DOCS ONLY` are receipts, not runtime or milestone proof.
  The exact focused criterion proof, linked-card token, composed sweep, and
  fresh-context review are defined only in `references/closeout.md`.
- The orchestrator works open epochs in Tower `order` within the `AGENTS.md`
  subagent cap (reviewers and helpers included). At the default cap of 3: two
  epoch workers on the first unfinished epoch and one Closer burning down open
  cards across any epoch, ranked smallest-first by estimated remaining workload
  (never criteria count). The orchestrator may also delegate the rolling landing
  cycle of `references/intake.md` (`jet Tools/Agent/Land.jet cycle`, the only
  landing loop) to one Lander within the same cap. Tower writes, owner gates,
  and dispatch stay with the orchestrator.

## Standing work order: implement, then batch-verify

This is the owner's durable order and the default for every wave. It is not
suspended near a deadline, after a crash, or for a release:

- **Code first.** Where a spec or criterion exists, the worker writes the code
  before anything else. It takes the card's unmet criteria directly, writes
  the code to the spec, runs only the cheap source checks for the files it
  touched (`jet check` and a single-file test), submits the patch to the
  orchestrator's inbox ([`references/intake.md`](references/intake.md)) with
  the criteria it addresses, and moves on to the next criterion at once. It
  never stops to prove rows, profile, or wait for the orchestrator. Workers
  never commit, build the compiler, or run suites, A/B comparisons, chains,
  release builds, or censuses.
- **Failures come back; the worker fixes them and moves on.** A batch failure
  goes to its owner as one fix list; the owner submits the fixes and returns to
  its next criterion without waiting for a re-run.
- **The orchestrator never gates a landing on proof.** It does not hunt
  evidence criterion by criterion mid-wave or hold workers for it; it keeps
  every worker writing code and does its proof only in the batches below.
- **The orchestrator verifies, in batches.** It collects the reported commits,
  builds once, and runs one collect-all verification covering every reported
  criterion's proof and the affected suites. It groups every failure by root
  and sends each owner its complete fix list in one message. Each criterion
  proven there is recorded as evidence, and its card is closed.
- **Disjoint workers share worktrees; zero per-worker builds.** Multiple coding
  workers editing strictly disjoint files share one worktree (avoiding worktree
  explosion) and deliver complete code, targeted single-file checks, and crisp
  wiring handoffs without running compiler builds or unfiltered suites.
- **Priority-0 `dev` landing — balanced closer bundles, isolated mega-waves (3-stage verification):**
  Never launch multiple branch integrators concurrently fighting over the single
  global compiler build lock while `dev` starves and zero cards close on Tower.
  **Optimize batch size against build/test wall clock:** balance between
  monoliths (which compound failures and stall all closures) and
  over-fragmentation (which burns wall clock repeating identical compiler builds
  and verification sweeps). Group ready, compatible cards into appropriately
  scoped bundles that amortize build/verify cost while still closing cards
  steadily, and keep multi-thousand-file or syntax-bootstrapping mega-waves in
  their own isolated batch. After rebuilding the compiler **once**, verify in
  three stages:
  1. **Zero-token mechanical pre-flight:** Check live Tower open ballots and run
     every landed card's named cases, UI snapshots, goldens, `.case` syntax
     checks (`# reason` and adjacent `unset:`), and ledger grep first. Bounce
     any `FAIL`/`REFUSED`/`0 selected` card straight to a fixer and skip full
     closeout review on ballot-blocked cards—never spawn an adversarial verifier
     on broken proofs.
  2. **One fresh-context adversarial pass** on each preflight-green, unblocked
     card (use high-reasoning models for compiler/sema/IR/memory-safety/security
     cards and lighter passes for straightforward docs/CLI/table cards), then
     **flip every passing criterion/card to `verified`/`done` on Tower before
     starting the next batch's build**.
  3. **Delta-only re-verification** after surgical fixes (zero-token mechanical
     check for test/ledger/snapshot/wording fixes; targeted blocker-only check
     for localized code fixes; never repeat full-card audits).
  Keep zero-build coding workers running in parallel on the next epochs/waves so
  the queue never goes idle while builds and verification complete.
- **Build-lock discipline.** Serialize only heavy builds (`jet build Compiler`,
  `runtime-pack`, release admit) with an FD-free atomic `mkdir` lock that
  recovers stale PIDs and stale empty lock dirs — never use `flock` in agent
  shells (embedded shells leak FDs and deadlock siblings), never wrap read-only
  `jet check` or file sweeps in the build lock, and never overwrite a running
  lock script in-place (always replace via atomic `mv`).
- **Pre-build & fast-iteration gates (durable anti-bottleneck rules).**
  1. *Targeted package pre-check before full rebuild:* Before launching any full
     `jet build Compiler/JetCLI` rebuild, run `jet check` (collect-all by default) on the
     modified packages first (15–30 s) and clear every compile error so full
     builds never burn 4–8 minutes discovering 1-line typos or dependency
     cycles.
  2. *Pre-build criterion audit:* Before building a closeout candidate for a
     card, run a read-only adversarial code audit against the exact Tower
     criterion text so source-visible gaps (leftover hardcoded names, unmigrated
     rows, missing web-execution assertions) are fixed *before* the build and
     proof sweep instead of bouncing afterward.
  3. *Reuse packed runtime on frontend-only rebuilds & sweep whole workspaces:*
     When a bootstrap or compiler iteration touches only frontend packages (no
     edits under `JetRuntime/`, `Core/`, `JetIR/`, `JetBackend/`, `JetWeb/`, or
     `JetWasm/`), reuse the existing packed runtime directory and only rebuild
     `jet-bare` + re-embed (cutting rebuild wall clock in half). Always sweep
     the entire affected workspace with `jet check` (collect-all by default; `--fail-fast` opts out) to collect all remaining
     errors in one pass rather than iterating one package at a time.
- Never call an unrun runtime, tier, diagnostic, snapshot, or golden criterion
  green.

## Standing work order: close an epoch in one sweep

This is the owner's required process for closing an epoch or milestone. Follow
it every time; never drift into one-blocker-at-a-time work:

1. **Collect every closure blocker at once.** List every open criterion on
   every open card of the epoch, and run each one's census in collect-all mode
   in the same pass: `jet check` checks of every package it names (and
   of every sibling the same rule covers), an inventory of every file it
   names, and the suite or fresh-clone run it names. The complete list exists
   before the first fix.
2. **Fix the whole list in one sweep.** Group the rows by root. The
   orchestrator writes the code to spec for the roots it owns. Each root in a
   subagent's area goes to that subagent as one focused prompt naming the
   exact rows, files and criterion text.
3. **Land at once and move on.** A ready submission lands on `dev` as soon
   as its checks pass; a compiler, runtime or Core change lands on its
   touched-file checks. Nothing ready waits in a pending list, fix pass or
   stack for a later build. Every landed commit goes on the batch queue with
   the proof its criterion names, and the orchestrator moves to the next
   epoch's work without waiting.
4. **Close from the batch.** When the batch reports, record each proven
   criterion as evidence and close its card. Every failure goes back to its
   owner as one focused prompt, and the orchestrator moves on again.

Only code work and closure count toward the sweep. Merging, carving or
reshuffling cards is not progress.

Successful completion requires every requested path integrated and evidenced,
with Tower reflecting the real state. If no agent-actionable work remains,
return an honest blocked result only when every unfinished path has a concrete
owner gate or external blocker recorded in Tower. Never close an unmet
criterion. In either outcome, account for every worker, proof, worktree,
branch, and handoff; leave nothing unowned or silently in flight. Follow the
terminal conditions in `references/closeout.md`.
