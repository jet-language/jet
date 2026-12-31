# Blood review · Round 4 · 2026-12-30

**Publication blocked.** The required checker exited **1**. All 22 errors concern recall. Gemini Neon has no clearance from this review to publish the integrated report on master or in Tower. Return all 32 segments for re-mining, preserve all four failures and use a fresh reviewer and seed after repair.

## Independent recall

I used the coverage index for boundaries, read all four raw samples in full and recorded [101 cold concepts](astra-cold-r4.json) before opening the ledger and claims. Cold SHA-256 was `efa702eaa680f975d2aee462a8527f0b5cc851d64e0ff3a4b4937858950b87eb`. Multiple concepts can match one row. I credited recognizable mechanisms, marked absent items null and disputed each retained row at most once where it changed meaning or lost a distinct example or condition.

| Seed astra-6.3-blood-r4 | Cold | Ledger | Misses | Disputed rows |
|---|---:|---:|---:|---:|
| blood-lang.org/05 | 14 | 4 | 2 | 1 |
| blood-lang.org/07 | 8 | 3 | 0 | 0 |
| anomalyco/blood/targets | 39 | 7 | 1 | 4 |
| anomalyco/blood/editors | 40 | 8 | 9 | 5 |
| Total | 101 | 22 | 12 | 10 |

[Submitted audit](recall-audit.json) · [Preserved Round 4](recall-audit-4.json) · [Combined gate output](astra-gate-r4.txt). Prior failures remain unchanged at [85/9](recall-audit-1.json), [26/19](recall-audit-2.json) and [11/8](recall-audit-3.json) misses/disputes. Samples differ. The 372 ledger entries and 38 claims yielded 22 criterion, 2 card references to one draft, 0 ballot, 8 evidence, 1 rejected and 5 gap outcomes.

```sh
D=/home/nate/.local/state/jet/scratch/mine/blood-2026-12-30
node .agents/skills/mine-for-jet-v3/scripts/check_coverage.mjs "$D" --sample astra-6.3-blood-r4
node .agents/skills/mine-for-jet-v3/scripts/check_coverage.mjs "$D" --audit --registry "$PWD/Docs/Spec/Reference/prior-art.md"
```

## What to repair

* **Drum machine** [line 145](web/site-text.txt#L145). Toggle sets the tapped cell, resets tap and calls stir. Play advances generation every time but only posts the first tick while playing and not dancing. A valid tick advances modulo eight, strikes, then posts another tick with the same generation at the current tempo. Preserve the difference between starting a timer, invalidating it and continuing the sequence.
* **Effects** [lines 156–188](web/site-text.txt#L156). All eight concepts matched. Keep the separate Jet probe correction below.
* **Targets** [lines 9–47](source/docs/targets.md#L9). Keep one row per target with canonical triple, outputs, floor, toolchain and validation level. Preserve the macOS override in this segment even though defaults also mentions it. Restore the alias destinations and link conditions recorded in the audit. BL-R05 and L7 incorrectly say Apple apps are staticlib-only. They emit staticlib and IR. Wasm IR needs no link step.
* **Editors** [lines 7–91](source/editors/README.md#L7). Restore the local parser smoke test, operator and generic ambiguities with worked cases, explicit vs implicit closure rules, local Zed mirror test and Sublime regeneration path. Distinguish VS Code breakpoint support and two stages of Zed pinning. In BL-R19 only highlights copy to Neovim, while Zed receives all shared queries. The guide prescribes diff checks. Avoid implying a reviewer ran them. Even dropping the Sublime documentation pointer leaves eleven misses.

The [override source](r4_atomic_overrides.mjs#L137) still groups 20 profiles into four data rows and [three dense parser paragraphs](r4_atomic_overrides.mjs#L174) into one row. Check the remaining segments against source conditions, examples and exceptions. Row counts alone cannot detect these losses.

## Five revisions checked against [Round 3](astra-review-r3.md)

1. **BL-W07 partially fixed.** The [world clock](astra-world-r3.txt) printed 0 and exited 0 on Jet a0.0.47. Release b818104241 defines DeterministicWorld at Core/Testing/Testing.jet line 1695. Integration has host-backed fault injection at Core/Effects/Providers.jet lines 862–915. Keep #c05efrmn c12 scoped substitution and #c0fvnyiq c14 replay distinct from crash persistence. The [two passing Blood tests](benchmarks-v2/results.json#L1970) include a failed second save after an ordinary write. Replace “failed only on unresolved FaultingFS/Time imports” in [BL-W07](claims.json#L239). The [p1 log](astra-probes/reruns.txt#L20) reports six diagnostics covering the FaultingFS import, Time.now_ms lookup, FS names and FS/Time context fields. It never exercised replacement or the world.
2. **BL-W13A fixed on the requested evidence.** Re-running `node "$D/astra-check-r2.mjs"` reproduced [15 hash pairs and 77 trial checks](astra-bench-r3.txt). Jet reserved vs Blood explicit SIMD medians were 13.48 vs 24.15 ms scan, 51.11 vs 28.36 ms construction, 74.27 vs 56.34 ms wall and 48,640 vs 50,320 KiB peak RSS. [Disassembly](astra-disasm-r3.txt) supports emitted variants. Keep exploratory status, independent medians, no executed ISA trace and no isolated cause. The [site loop](web/site-text.txt#L387) shows eight instructions after the label.
3. **BL-R02C/D/E split present, evidence scope still mixed.** Read-only Tower checks confirm D-FX-BLOCK-MEM1 addresses static memory denial. Keep runtime budget differences as comparison and ISA floors as benchmark context. #c0nr5mre c3 fits authority widening on updates. #c0phknv8 c2 measures Core activation. It cannot carry a TLS revocation finding. Keep [TLS limitations](source/docs/blood-defaults.md#L138) separate from store activation with a matching record or gap. In R02C qualify native helper selection with “without SHA” and the native runtime exclusion with “max_steps” per lines 74–78 and 95–98.
4. **BL-R08/R09B outcomes fixed.** Both are gaps. BL-R09A keeps redaction on #c0sttk1s. The revised HTTP and telemetry rows now include the prior missing headers, errors, lifecycle, socket-free tests, field defaults, worked job, registration failure, span starts and guide links. No W3C conformance or gRPC header parity follows. For R08 use “no direct owner identified in this review” unless stronger evidence exists.
5. **BL-W04/R11 main claims fixed.** The search statement is scoped, #c0wz8yaf concerns OS leaves and both claims share one unfiled draft with work none. [Verify lines 26–33, 70, 88 and 121–122](source/pkg/verify/README.md#L26) support all five verdicts, folded safety proof, folded liveness limits, user bounds returning Bounded and the internal 32,768 cap returning Unknown.BudgetExceeded. Restore Violated in [R11 incremental_contribution](claims.json#L1042), which still lists four verdicts. The [19 + 11 tests](benchmarks-v2/results.json#L1935) exclude the site airlock and budget suite.

## Scope and handoff

Re-running `node "$D/astra-partition-r3.mjs"` verified 19 byte-matched files plus 653 disjoint exclusions covering 8,189 other blobs at db436f54ea41, and 13 web slices covering 414 lines and 3,265 words. This establishes path accounting for 8,208 files and body selection for 19. The audit ran on integration 8bdea3e3eab. The registry is untracked there and absent at master cb7c3aadab83. Separate the checkout from [release archive source c3b7430d145e](source/releases/v0.0.28.md#L71) in the registry and recheck on the actual handoff tree. This review wrote only to the capture directory. It checked retained results without rerunning timed workloads or changing Tower.
