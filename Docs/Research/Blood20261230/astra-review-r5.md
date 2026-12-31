# Blood review · Round 5 · 2026-12-30

**Publication blocked.** The required gate exited **1** with one missed concept and six disputed mappings. All seven errors concern recall. Gemini Neon has no clearance from this review to publish the integrated report on master or in Tower. Return the batch for re-mining, retain the failed audits and run an independent review with a fresh seed after repairs.

## Independent sample

Seed `astra-6.3-blood-r5` selected four segments. I read each captured body in full and saved [98 cold concepts](astra-cold-r5.json) before opening the ledger or claims. Cold SHA-256 was `b897e822c26bbe1a3db50f4ddbfcf977bc8243c1c96207b4ad4588364438d829`. The brief disclosed earlier editor findings before sampling. I credited multiple concepts against a single row where the same mechanism and witness survived. A missing process gets a null match. A retained mechanism with a lost example or altered qualification gets a dispute.

| Segment | Cold | Ledger | Misses | Disputed rows |
|---|---:|---:|---:|---:|
| blood-lang.org/08 | 21 | 7 | 0 | 0 |
| blood-lang.org/03 | 10 | 5 | 0 | 2 |
| anomalyco/blood/editors | 37 | 30 | 0 | 2 |
| anomalyco/blood/security | 30 | 13 | 1 | 2 |
| Total | 98 | 55 | 1 | 6 |

[Submitted audit](recall-audit.json) · [Preserved Round 5](recall-audit-5.json) · [Gate output](astra-gate-r5.txt) · [Partition and audit hashes](astra-partition-r5.txt). Earlier audit files retained their initial hashes and counts of 85/9, 26/19, 11/8 and 12/10 misses/disputes. Samples and scope differ. This run has 352 ledger entries and 32 claims with 17 criterion, 2 card references to one draft, 0 ballot, 7 evidence, 1 rejected and 5 gap outcomes.

```sh
D=/home/nate/.local/state/jet/scratch/mine/blood-2026-12-30
node .agents/skills/mine-for-jet-v3/scripts/check_coverage.mjs "$D" --sample astra-6.3-blood-r5
node .agents/skills/mine-for-jet-v3/scripts/check_coverage.mjs "$D" --audit --registry "$PWD/Docs/Spec/Reference/prior-art.md"
node "$D/astra-partition-r5.mjs"
```

## Seven recall findings

1. **Security, missing process.** [Line 14](source/.github/SECURITY.md#L14) commits maintainers to acknowledging a report, working with the reporter and agreeing on disclosure timing. L2 describes private intake, report contents and supported releases. Nothing captures what happens between intake and publication.
2. **Security L12.** [Line 38](source/.github/SECURITY.md#L38) explicitly warns that the listed APIs will change. Preserve this compatibility warning separately from audit status.
3. **Security L13 → BL-R01.** [Line 44](source/.github/SECURITY.md#L44) states that arm64 lacks dynamic constant-time testing. Hardware-accelerated paths *may* lack it. L13 keeps this distinction. The claim groups hardware acceleration with definite omissions. Carry the qualifier through.
4. **Metaprogramming L3.** [Lines 103–105 and 119](web/site-text.txt#L103) show `orbit -n 3 --rings`. Short names and defaults alone lose the mixed short/long invocation and the boolean switch taking no explicit value.
5. **Metaprogramming L4.** [Lines 86, 107–111 and 121](web/site-text.txt#L107) connect draggable two-byte-field records to columns. Keep the two u8 fields and the paired projections x = [21,64,84,190,235], y = [109,25,73,22,105]. The Jet probe's two x values do not establish that mapping.
6. **Editors L22.** [Line 52](source/editors/README.md#L52) tests argument boundaries in `f(a < b, c > d)` and `foo(i < n, a < b, c > d, x < y >> 1)`. Isolated comparisons and shifts lose the comma ambiguity. L21's applied b<T> example exercises another case.
7. **Editors L24.** [Line 53](source/editors/README.md#L53) distinguishes `Mod<T>.run { x => ... }` from `xs.map<T> { x => ... }`. Type arguments on the receiver and method both matter. The current ordinary member and generic free function examples miss those placements.

[Incremental compilation](web/site-text.txt#L189) preserves the six functions' body and signature changes, direct caller sets and affected tests. Keep the fresh-process CLI measurement separate from the site's selective rerun illustration.

## Recheck against [Round 4](astra-review-r4.md)

- **BL-W05 fixed in the ledger.** Rows L4–L8 preserve [line 145](web/site-text.txt#L145), including tap/reset/stir, the play and dancing guard, generation invalidation, modulo-eight advance, strike and rescheduling, and both rest counters.
- **BL-W07 fixed.** [The p1 log](astra-probes/reruns.txt#L20) has one import, one method lookup, two FS name errors and two context field errors. It never exercised replacement or the world. The [separate world program](astra-world-r3.jet) [printed 0 and exited 0](astra-world-r3.txt) on Jet a0.0.47 b818104241. Release Core/Testing/Testing.jet line 1695 and integration Core/Effects/Providers.jet lines 862–915 support the source distinction. [Two Blood tests](benchmarks-v2/results.json#L1970) provide no Jet crash-persistence proof.
- **BL-R02C/D/E/F split fixed.** [Defaults](source/docs/blood-defaults.md#L74) support native without SHA and native max_steps, with callbacks still counted. The grant renewal criterion goes to #c0nr5mre. [TLS revocation](source/docs/blood-defaults.md#L138) remains a gap. Prebuilt store activation alone goes to #c0phknv8 c2.
- **BL-R04 fixed.** [All 20 profiles](source/docs/targets.md#L11) have individual rows. Aliases, macOS override, Apple app staticlib and IR, and Wasm link-only requirements appear in this segment.
- **BL-R12 substantially corrected.** VS Code breakpoint scope, query copy split, prescribed diff checks, separate mirror and SHA update, parser smoke test, local Zed and Neovim tests, Sublime regeneration and compiler deviations are present. Two worked scanner cases above remain incomplete. This review did not run editor tests.
- **BL-R09 verdicts fixed.** [Five verdicts](source/pkg/verify/README.md#L25) now include Violated in both fields. User limits, internal 32,768 cap and folded safety versus liveness remain distinct. [19 + 11 tests](benchmarks-v2/results.json#L1935) exclude the site airlock and budget suite. **Correct [BL-W04](claims.json#L141)** to name BL-R09 as its draft partner. [BL-R11](claims.json#L1065) now denotes differential fuzzing. Both actual draft claims share the same outcome and work none.
- **Other earlier findings.** BL-W13A retains [exploratory medians](astra-bench-r3.txt) and the lack of an executed ISA trace or isolated cause. BL-R07A/B separate redaction from unverified telemetry and avoid W3C or gRPC header parity claims. The prior resilience gap belonged to a file now outside the audited set. Current BL-R08 concerns the compiler prover.

## Scope and handoff

The [partition check](astra-partition-r5.mjs) compared the [manifest](manifest-r5.json) and coverage inventory with the entire git tree at db436f54ea4107b4c45441aced2f2c35706c5a08. All 8,208 blobs have exactly one assignment. The 12 selected files match HEAD byte for byte. The 482 nonempty exclusions cover 8,196 blobs. All 15 additional paths are distinct, byte-matched and inside the excluded set. This proves membership only. Seven files in the previous 19-file set moved outside this round, including resilience. Disclose that scope reduction. Thirteen contiguous website slices cover 414 lines and 3,265 words.

Gate ran on integration 8bdea3e3eab. Docs/Spec/Reference/prior-art.md is untracked here and absent from master cb7c3aadab83. Its Blood row still couples v0.0.28 with db436f54ea41. Distinguish the [archive build source c3b7430d145e](source/releases/v0.0.28.md#L71) from the audited checkout and rerun the gate against the actual handoff tree. These handoff issues are separate from the seven checker errors.

Review used retained captures, source and logs. No new timed runs, publication, Jet tree edits or Tower writes.
