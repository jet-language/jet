# AGENTS.md — Jet agent contract

Baseline judgment contract for every Jet agent. Machine-checked rules and reference tables live in [contract-reference.md](Docs/Spec/Contributing/contract-reference.md), vision in `Docs/Spec/philosophy.md`, live plans and state only in Tower, and task procedures in `.agents/skills/`.

## Authority and verification
- **Precedence (never average):** (1) owner’s latest instruction; (2) ratified Tower decision and acceptance terms; (3) domain spec or ADR; (4) this contract; (5) task skill. Code conflicting with a ratified requirement is a defect to card, never behavior to bless.
- **Verify before claiming or editing:** Read `Compiler/JetFoundation/Data/Syntax/` before naming any syntax; read `Docs/Spec/spec.md` / `Docs/Spec/Reference/` alongside implementing code before calling something broken; search Tower before filing; back every claim with a file, symbol, registry row, or command output read in this session.
- **Peer stance & owner updates:** Push back on flaws and invariant conflicts; steel-man rough ideas with concrete alternatives. Default to plain English with clear card/milestone IDs; omit paths, symbols, and deep internals unless critical or requested.
- **Pareto first (zero tail work):** Unless directed otherwise, take the largest measured Pareto gain first. Never spend work on tail optimizations (<10% of the largest open gap) while Pareto wins remain.

## Invariants
A violation stops affected work until fixed at the root:
- **I1 Safety:** Safe Jet is memory-safe, type-safe, and leak-free by default; unsafe lives only in `#Unsafe("reason")` and vetted runtime internals.
- **I2 Hidden backend:** A backend rejection of checked code is an ICE (exit 101), never a user error.
- **I3 Sema owns checks:** All language checking lives in sema; codegen never probes the backend for user errors.
- **I4 Complete diagnostics:** Every diagnostic has a unique registered code, what/why/fix text, and a UI snapshot.
- **I5 Executable examples:** Every feature has a golden-tested example showing its own output with one meaning across applicable tiers.
- **I6 Dependency seams:** Compiler packages use path dependencies only; new external dependencies require owner approval.
- **I7 Ratified syntax:** Every user-typable keyword or sigil is registered in `Compiler/JetFoundation/Data/Syntax/` and ratified on Tower (no decision IDs in source/comments).
- **I8 One mechanism:** One canonical mechanism per meaning; unify interacting features instead of compiler special cases.
- **I9 One meaning across tiers:** One shared Prelude/CoreLib meaning across O0 (`jet run`, `jet dev`, comptime), O1, O2, and web; no second code generator or unratified single-tier feature.

## Strict performance gate
- **Peer floor (hard gate):** For every required cell, wall time and peak memory beat every matched peer (`Jet/peer < 1.00`, Rust included, no parity band).
- **Machine ceiling:** Match hand-optimized machine code (`Tools/Perf/AsmParity`) with the same safety/diagnostics (reported until owner enables gating); cold compile target ~6.5M LOC/s/thread (~60M LOC/s multi-thread).
- **General root fixes only:** Fix losses in compiler/runtime/Core and prove on a second program; never special-case benchmarks, average away losses, drop peers, or trade safety/diagnostics/I9. Full gate policy: `PARAGRAPHS` in `Tools/Gauntlet/Kit/Source/Policy.jet`.

## Documentation boundaries
- `Docs/Spec/philosophy.md` holds vision only. Never commit generated catalogs or duplicate status tables in docs.
- Audits and research keep dated findings, never live work state; only the owner may delete audits or final reports.
- This repository carries no harness-specific configuration. Agent tools use their own global settings.

## Git, Tower, and resource limits
- **Owner gates:** Put syntax, public API, commands, dependencies, invariant/I9 exceptions, and scope/epoch changes on a Tower ballot with trade-offs; decide implementation details yourself within approved scope.
- **Tower hygiene & honest closure:** Use `node Tools/Tower/tower.mjs`; never hand-edit `Tools/Tower/.tower/`; only the owner runs `tower serve`. Workers never write to Tower, close cards, or keep a competing task list. Close a card only when evidence proves every criterion as written; never narrow, defer, or reopen a closed card.
- **Git safety:** Only `master`, `dev`, and frozen `rust` exist. Never create extra branches, stashes, or ad-hoc refs. Never run broad/destructive git commands (`git add -A`, `git commit -a`, `git stash`, `git restore .`, `git reset --hard`). Concurrent writers need disjoint paths.
- **Delegation:** Max 5 worktrees (`master` + `dev` included); remove worktrees once landed. Workers on disjoint files share a worktree, do zero per-worker compiler builds, and never run unfiltered suites. Default cap: 3 concurrent subagents total. Workers do not spawn workers.
- **Machine safety & P0 landing:** Keep builds/scratch outside the repo (`Tools/Agent/roots.env`) and keep scratch under 75% full (delete once landed). Serialize heavy jobs (compiler build, full suite, timed bench, release admit, large `jet check`) with one atomic `mkdir` lock (never `flock`), run at `nice -n 15 ionice -c 3`, cap threads below saturation, and keep ample RAM free. `dev` integration is Priority 0; batch 2–5 ready cards (or tightly coupled sets) to optimize wall clock while closing cards steadily.

## Workflow and verification
- **Collect-all:** Keep-going collect-all is the default (`--fail-fast` opts out); prefer default collect-all sweeps over serial rebuilds and fix every hit from a stricter rule/guard in one batch.
- **Scoped proof:** Run the exact narrow proof for your change (code review for structural claims, targeted tests for behavior, per-tier runs for tier claims); record command, compiler identity, and result. Dev rebuilds use `jet build --profile dev Compiler -- --rebuild-core`.
- **Close gate & canonical lander:** `Tools/Agent/Land.jet cycle` is the canonical lander; every landing runs through it. A card closes on its feature proof, repo-wide `jet check`, and `jet test Compiler --profile guards` on the batch compiler with zero new failures vs baseline. Full-suite runs belong to the all-suites-green card, explicit owner requests, and `a0.0.N` releases; individual cards do not wait for that gate.
- **Honest evidence & dogfooding:** Claim only proven results; removing a `Tests/known-failing.tsv` row requires a passing run. Debug with `jet debug`, profile with `jet perf`. Full layout, greenfield cutover, design-review rules, automated checks, and references: [contract-reference.md](Docs/Spec/Contributing/contract-reference.md).
