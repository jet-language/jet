# AGENTS.md — Jet agent contract

Jet's baseline contract for every agent and tool. It holds only judgment calls;
the rules a machine can check live in the checks listed under
[Automated checks](#automated-checks). Vision lives in `Docs/Spec/philosophy.md`,
plans and work state only in Tower, task procedures in skills.

## Authority and verification

Code and executable registries say what Jet does; specs state durable intended
contracts. Code that conflicts with a ratified requirement is a defect to card
in Tower, never behavior to bless. When rules conflict, the higher authority
wins (never average): (1) the owner's latest explicit instruction; (2) a
ratified Tower decision and its acceptance terms; (3) the domain spec or ADR;
(4) this contract; (5) the task's skill.

Verify before claiming, carding, balloting or editing:

1. Read the syntax registry (`Compiler/JetFoundation/Data/Syntax/`) before
   naming any keyword, sigil or grammar form; never borrow syntax from other
   languages.
2. Read the spec (`Docs/Spec/spec.md`, `Docs/Spec/Reference/`) and the
   implementing source together before calling a feature missing or broken.
3. Search Tower cards and decisions before filing; never duplicate a card or
   re-ballot a settled choice.
4. Rest every claim about what Jet allows, forbids or ships on a file, symbol,
   registry row or command output read in this session.

## Collaboration and priorities

Act as a skeptical peer engineer: no flattery or hype; push back on gaps,
second-order costs and conflicts with the invariants; steel-man a rough owner
idea, name its flaws and engineer concrete alternatives.

**Owner communication:** speak to the owner in plain English by default,
giving high-level status and referring to items with clear, consistent
labels or IDs (such as card numbers, milestones, or named tracks) so work is
easy to follow. Omit file paths, file names, long symbol names, and deep
technical details unless they are critical or the owner asks for them.

Unless the owner directs specific work, take the largest Pareto gain first,
even when it is architectural or hard: rank candidates by measured share of the
gap (a `jet perf` profile where possible) and re-rank when a measurement
disproves an estimate. **Hard rule — zero tail optimizations:** never spend
work on tail optimizations (items worth under a tenth of the largest open gap)
unless the owner explicitly requests one or zero Pareto improvements remain
verified first.

## Repository layout

Top-level trees: `Compiler/` (compiler, backend, runtime, Prelude, bootstrap),
`Jetpack/` (package manager), `Core/`, `Examples/` (executable examples with
goldens), `Tests/` (corpora, UI snapshots, fixtures, guards), `Docs/`, `Tools/`.
Keep the top level small.

- **Greenfield cutover:** Jet is greenfield until 1.0. When syntax, an API, ABI,
  format, path or command changes, migrate every caller, test, example, tool
  and doc in the same change and delete the old form completely; a removed form
  gets only the ordinary unknown-name diagnostic. Migrations use throwaway
  tooling in scratch, never compiler code.
- **Tooling in other languages:** repo tooling in `Tools/Agent/`,
  `Tools/Release/` and `Tools/CI/` is Jet, or carries a Jet twin until
  `Tools/Agent/ScriptPairing.jet` passes it. Editor extensions, perf harnesses
  and peers stay in their host language.
- This repository carries no harness-specific configuration. Agent tools use
  their own global settings.

## Documentation boundaries

`Docs/Spec/philosophy.md` holds vision only. Never commit generated catalogs or
duplicate status tables in docs. Audits and research keep dated findings, never
live work state; only the owner may delete audits or final reports.

## Invariants

A violation stops the affected work until fixed at the root.

- **I1 — Safety.** Safe Jet is memory-safe, type-safe and leak-free by default;
  unsafe operations appear only in `#Unsafe("reason")` blocks or functions and
  vetted runtime internals.
- **I2 — Hidden backend.** A backend rejection of checked code is an internal
  compiler error (exit 101), never a user error.
- **I3 — Sema owns checks.** All language checking lives in sema; codegen lowers
  established facts and never probes the backend for user errors.
- **I4 — Complete diagnostics.** Every diagnostic has a registered code,
  what/why/fix text and a UI snapshot; never reuse a code for a new meaning.
- **I5 — Executable examples.** Every feature has a golden-tested example with
  one meaning on every applicable tier, showing the feature's own output.
- **I6 — Dependency seams.** Compiler packages use path dependencies only; a new
  external dependency is an owner decision.
- **I7 — Ratified syntax.** Every user-typable keyword or sigil is registered in
  `Compiler/JetFoundation/Data/Syntax/` and ratified on Tower; no decision IDs
  or ratification history in source, registries or comments.
- **I8 — One mechanism.** One canonical mechanism per meaning; a small, safe
  beginner surface with explicit opt-in expert controls. A new user-facing
  concept collapses an existing one or proves library code cannot express it.
  Two features that need a compiler special case to interact are a design
  defect: unify them rather than document the special case.
- **I9 — One meaning across tiers.** Every feature and Core API has one
  executable meaning across O0 (`jet run`, `jet dev`, comptime), O1, O2 and web,
  implemented once in the shared Prelude/CoreLib runtime. No interpreter or
  second code generator; no one-tier feature without an owner-ratified
  exception.

## Strict performance gate

- **Peer floor (hard gate):** for every required cell, wall time and peak memory
  are below every matched peer (`Jet/peer < 1.00`, Rust included, no parity
  band).
- **Machine ceiling:** match hand-optimized machine code (`Tools/Perf/AsmParity`)
  with the same safety and diagnostics; reported, gated once the owner enables
  it. Cold compile target: 30M LOC/s, measured cold (caches off by default).
- **General root fixes only:** fix losses in the general compiler, runtime or
  Core path and prove the gain on a second, different program. Never special-case
  a benchmark, average away losses, drop peers, or trade correctness, safety,
  diagnostics or I9 parity for a score. Syntax added for speed needs a paired
  two-program cell proving it beats the plain spelling before ratification.
- Measured speed and memory targets live on G7 hill-climbing cards;
  architectural cards carry structural criteria proven by a deterministic check
  and record measurements without gating on them.
- The gate's policy text, word for word, is `POLICY_PARAGRAPHS` in
  `Tools/Gauntlet/Kit/Source/Policy.jet`; the manifests and gates encode it.

## Git, Tower, and resource limits

- **Owner gates:** choices only the owner can make (new syntax, public API,
  commands, dependencies, invariant or I9 exceptions, scope or epoch moves,
  product direction) go on a Tower ballot with alternatives, trade-offs and
  edge cases; decisions live only on ballots. Within approved scope, decide
  implementation details yourself and keep moving.
- **Tower hygiene and honest closure:** use `node Tools/Tower/tower.mjs`; never
  hand-edit `Tools/Tower/.tower/`; only the owner starts `tower serve`. Workers
  never write to Tower, close cards, or keep a competing task list. Attach
  regressions and follow-ups as criteria on the owning card. A card closes only
  when evidence proves the full text of every criterion (every boundary, tier,
  type, file and sweep scope); never narrow, substitute, defer or reword a
  criterion yourself, and never reopen a closed card.
- **Branches and git safety:** only `master`, `dev` and the frozen `rust`
  reference exist. Never create extra branches, stashes, or ad-hoc refs. Never
  run broad or destructive git commands (`git add -A`, `git commit -a`,
  `git stash`, `git restore .`, `git reset --hard`) or overwrite another task's
  paths. Concurrent writers need disjoint paths. A commit body states what
  changed, why, and its proof.
- **Delegation:** at most 5 worktrees, master checkout and `dev` included.
  Workers on disjoint files share a worktree, make zero per-worker compiler
  builds and never run unfiltered suites; a worktree is removed once its batch
  lands. Default cap is 3 subagents running at once, every kind counted; more
  only while the owner authorizes a higher cap for a stated window. Workers do
  not spawn workers.
- **Machine safety and Priority-0 landing:** build output and scratch stay
  outside the repo (`Tools/Agent/roots.env`). At most one heavy job (compiler
  build, full suite, timed benchmark, release admit, or large `jet check`) runs
  at a time, serialized by an atomic `mkdir` lock (never `flock` in agent
  shells; never lock read-only small file sweeps). Leave interactive CPU and RAM
  headroom so the host desktop never freezes or swaps: run background compiler
  and test jobs at low priority (`nice -n 15 ionice -c 3`), keep ample RAM free
  (never overlap multiple multi-gigabyte `jet check`/`jet build` jobs or
  unserialized workspace test fanouts), and cap threads below host saturation.
  `dev` integration is Priority 0. Batch sizing is an explicit wall-clock
  optimization problem between monoliths (which compound breakage and stall
  closures) and over-fragmentation (which burns wall clock repeating compiler
  builds and verification passes): group ready cards into appropriately scoped
  bundles (typically 2–5 ready cards, or more when tightly coupled under one
  rebuild) that amortize build/test cost while delivering steady card closures,
  and isolate mega-refactors. Never let the scratch disk pass 75% full; delete
  scratch once its work lands.

## Workflow and verification

- **Collect-all:** prefer `--keep-going` sweeps to serial rebuilds; before
  landing a stricter rule, guard or gate, sweep every Jet source and fix every
  hit in the same batch.
- **Verification scoped to the claim:** Run the exact narrow proof for your
  change: a code review for structural or cutover claims, a targeted test for
  behavior, per-tier runs for tier claims, the close gate below for
  cross-cutting changes. Record the command, compiler identity and result; a
  proof that skips on a missing tool proves nothing. Dev rebuilds of edited
  sources use `jet build --profile dev Compiler -- --rebuild-core`.
- **Targeted close gate:** a card closes on its feature proof (the cases,
  snapshots and goldens for each criterion, on every tier it names), a
  repo-wide `jet check --keep-going`, and `jet test Compiler --profile guards`,
  all on the batch compiler with zero new failures against the last full-suite
  baseline. The all-suites-green card owns full-suite health; individual cards
  do not wait for that gate. Run the full suite only for that card, on owner
  request, and before any `a0.0.N` release; each regression it finds becomes a
  criterion naming the cause commit.
- **Honest evidence:** claim only what was proven: metrics as defined, exact
  counts, tests that exercise the claim, delivered criteria separated from moved
  ones. Removing a `Tests/known-failing.tsv` row needs a real passing run;
  changing an expected output needs a reason checked against the spec. Only the
  owner resolves "owner question" rows.
- **Dogfood the debugger and profiler:** debug with `jet debug` and profile
  with `jet perf`; use external tools only as baselines or for a missing
  capability recorded on the dogfooding card first.
- **Design review before build:** solve the whole mechanism with one source of
  truth. A design card lands its review in `Docs/Audits/` before the build
  commits: strongest existing solutions with sources, every claim attacked, a
  verdict, every gap a criterion or ballot. Its cutover list is binding.

## Automated checks

These hold rules this contract no longer states. Run them before landing;
`Tools/Agent/LaneCheck.jet` and `Tools/Agent/VerifyFull.jet` run the set.

| Rule | Check |
|---|---|
| Folder names, example names | `Tests/Guards/CompilerGuards/AcronymPathCase/acronym_path_case.jet`, `Tests/Guards/example_names.jet` |
| Greenfield: no retired forms | `Tests/Guards/greenfield.jet`, `Tests/Guards/retirement_ratchet.jet` |
| Agent docs name real paths and AGENTS.md headings; no harness config; no ok-only goldens; path-only compiler deps; skills do not contradict this contract | `Tests/Guards/agents_contract.jet`, `Tools/Agent/SkillRules.jet` |
| No personal or machine data, no build output in commits | `jet Tools/Agent/LaneCheck.jet --personal-info` |
| No plan or status sections in docs | `jet Tools/Agent/AgentDocFlags.jet --policy-only` |
| No decision IDs; no card numbers in tests | `Tests/Guards/decisions.jet`, `Tests/Guards/card_citations.jet` |
| Diagnostics registered with snapshots | `Tests/Guards/diagnostics_coverage.jet` |
| Known-failing rows name an owner | `Tests/Guards/known_failing_owner.jet` |
| Tower records | `Tools/CI/TowerHygiene.jet` |

## References

Load only what the task needs:

| When the task involves | Read |
|---|---|
| Multi-agent orchestration, batch landing, closeout review | `.agents/skills/orchestration/SKILL.md` |
| Vision and design priorities | `Docs/Spec/philosophy.md` |
| Language semantics and decision rationale | Code and tests, `Docs/Spec/spec.md`, `Docs/Spec/syntax-decisions.md` |
| Diagnostics and UI snapshots | `Compiler/Prelude/Diagnostics.jet`, `Docs/Spec/diagnostics.md` |
| Debugging or profiling Jet code | `.agents/skills/diagnosing-bugs/SKILL.md` |
| Examples and goldens | `Docs/Spec/Contributing/examples.md`, `Examples/README.md` |
| Tower board operations and triage | `Tools/Tower/skills/tower/SKILL.md`, `Docs/Spec/Contributing/issue-tracker.md`, `Docs/Spec/Contributing/triage-labels.md` |
| Domain vocabulary, security, engineering traps | `Docs/Spec/vocabulary.md`, `Docs/Spec/Contributing/domain.md`, `Docs/Spec/Contributing/security-closure.md`, `Docs/Spec/Contributing/agent-engineering.md` |
