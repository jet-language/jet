# Blood review · Round 6 · 2026-12-30

**Publication blocked.** The [publication gate](astra-gate-r6.txt) exited **1**. All 109 independently recorded concepts matched ledger entries. Three mappings lost conditions that affect differential testing. Gemini Neon has no clearance to issue the integrated report on master or in Tower. Re-mine the full batch and obtain a fresh seeded review. After a pass, rerun the gate on the actual master handoff tree before publishing.

## Three disputed mappings in BL-R11

1. **L12, failure counts.** [Line 10](source/tools/diff-fuzz/README.md#L10) explains when a batch-only failure overlaps with isolated failures. No matched seed in that subtree can be reclassified. Keep this condition so readers can tell when totals can exceed generated or compiled programs.
2. **L27, worker sizing.** [Line 60](source/tools/diff-fuzz/README.md#L60) samples width only for multiple cases. BLOOD_THREADS can supply width in place of affinity and quota discovery. Preserve the carrier limit as well. The explicit jobs flag sets wave size separately. This matters when reproducing a run under controlled parallelism.
3. **L29, replay.** [Lines 57 and 68](source/tools/diff-fuzz/README.md#L57) let an explicit oracle override the saved one. Saved strict byte checking still applies. [Line 73](source/tools/diff-fuzz/README.md#L73) lets an empty STD_STORE omit the store argument. Both controls change replay inputs. The row currently describes unconditional oracle restoration and leaves out the empty override.

## Independent recall

Seed `astra-6.3-blood-r6`. Read the four declared raw segments in full and saved [cold inventory](astra-cold-r6.json) before opening ledger, claims or prior reviews. Credited shared rows where the same mechanism and example survived. The repository sample covers the two named documents. No fuzzer executions or new performance claims.

| Segment | Cold concepts | Ledger rows | Misses | Disputes |
|---|---:|---:|---:|---:|
| blood-lang.org/05 | 11 | 8 | 0 | 0 |
| blood-lang.org/13 | 10 | 5 | 0 | 0 |
| anomalyco/blood/blood-defaults | 43 | 39 | 0 | 0 |
| anomalyco/blood/tools-diff-fuzz | 45 | 37 | 0 | 3 |

[Audit](recall-audit.json) · [Preserved Round 6](recall-audit-6.json) · [Partition and audit hashes](astra-partition-r6.txt). Rounds 1–5 match the prior recorded hashes. The gate counted 353 ledger rows and 32 claims, with 17 criteria, 2 references to one draft card, 0 ballots, 7 evidence, 1 rejected and 5 gaps. Only the three recall disputes failed.

## Round 5 repairs verified

- [Security](source/.github/SECURITY.md#L14) L3 retains acknowledgment, joint repair and disclosure timing. L13 retains API instability. L14 and BL-R01 distinguish the missing arm64 dynamic check from possible hardware-path omissions.
- [Metaprogramming](web/site-text.txt#L103) L3–L4 and BL-W03 retain the mixed short and valueless long flag invocation, both byte fields and all five paired coordinates projected into columns.
- [Editors](source/editors/README.md#L52) L22 and L24 retain both comma-sensitive comparison examples, including the shift, and distinguish generic receiver from generic method.
- BL-W04 names BL-R09. Both reference the same model explorer draft. BL-R11 covers differential testing.

## Scope and version identity

[Partition verification](astra-partition-r6.mjs) checked manifest-r5.json and coverage.json against Blood db436f54ea4107b4c45441aced2f2c35706c5a08. Each of 8,208 blobs has exactly one assignment. The 12 mined files matched Git byte for byte. The 482 disjoint exclusions account for 8,196 files, including all 15 separately corroborated paths. Disclose the reduction from 19 to 12 mined files recorded in [Round 5](astra-review-r5.md). Thirteen contiguous site slices cover 414 lines and 3,265 words.

The local prior-art registry lines 9–12 separate the checkout, [archive build source c3b7430d145e](source/releases/v0.0.28.md#L71), [recorded binary 0.0.28 #de7e0ab5](benchmarks-v2/results.json#L13) and [0.0.19 examples](web/llms.txt#L24). The retained Linux x86-64 archive hash matches release line 74. The registry is untracked on integration 8bdea3e3eab and absent from master cb7c3aadab83. Ensure the handoff includes the corrected registry. No Jet repository or Tower edits made.

## Reproduction

```sh
D=/home/nate/.local/state/jet/scratch/mine/blood-2026-12-30
node .agents/skills/mine-for-jet-v3/scripts/check_coverage.mjs "$D" --sample astra-6.3-blood-r6
node .agents/skills/mine-for-jet-v3/scripts/check_coverage.mjs "$D" --audit --registry "$PWD/Docs/Spec/Reference/prior-art.md"
node "$D/astra-partition-r6.mjs"
```
