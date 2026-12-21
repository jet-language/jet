# Jet Agent Contract Reference

On-demand companion to [AGENTS.md](../../../AGENTS.md). Load only what the current task needs.

## Repository layout and cutover
Top-level trees: `Compiler/` (compiler, backend, runtime, Prelude, bootstrap), `Jetpack/` (package manager), `Core/`, `Examples/` (executable examples with goldens), `Tests/` (corpora, UI snapshots, fixtures, guards), `Docs/`, `Tools/`. Keep the top level small.

- **Greenfield cutover:** Jet is greenfield until 1.0. When syntax, an API, ABI, format, path, or command changes, migrate every caller, test, example, tool, and doc in the same change and delete the old form completely; a removed form gets only the ordinary unknown-name diagnostic. Migrations use throwaway tooling in scratch, never compiler code.
- **Tooling in other languages:** Repo tooling in `Tools/Agent/`, `Tools/Release/`, and `Tools/CI/` is Jet, or carries a Jet twin until `Tools/Agent/ScriptPairing.jet` passes it. Editor extensions, perf harnesses, and peers stay in their host language.

## Design review and performance notes
- **Design review before build:** Solve the whole mechanism with one source of truth. A design card lands its review in `Docs/Audits/` before build commits: strongest existing solutions with sources, every claim attacked, a verdict, and every gap turned into a criterion or ballot. Its cutover list is binding.
- **Performance card scoping:** Measured speed and memory targets live on G7 hill-climbing cards; architectural cards carry structural criteria proven by a deterministic check and record measurements without gating on them. Syntax added for speed needs a paired two-program cell proving it beats the plain spelling before ratification.
- **Full-suite cadence:** Run the full suite only for the all-suites-green card, on owner request, and before any `a0.0.N` release; each regression becomes a criterion naming the cause commit.

## Automated checks
Run before landing (`Tools/Agent/LaneCheck.jet` and `Tools/Agent/VerifyFull.jet` run the set):

| Rule | Check |
|---|---|
| Folder names, example names | `Tests/Guards/CompilerGuards/AcronymPathCase/acronym_path_case.jet`, `Tests/Guards/example_names.jet` |
| Greenfield: no retired forms | `Tests/Guards/greenfield.jet`, `Tests/Guards/retirement_ratchet.jet` |
| Agent docs name real paths and AGENTS.md headings; no harness config; no ok-only goldens; path-only compiler deps; skills do not contradict contract | `Tests/Guards/agents_contract.jet`, `Tools/Agent/SkillRules.jet` |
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
