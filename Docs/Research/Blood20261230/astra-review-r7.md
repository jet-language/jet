# Blood competitive audit · Round 7 · 2026-12-30

**Publication blocked.** The [publication gate](astra-gate-r7.txt) exited **1**. All 94 cold concepts matched a ledger entry. Six mappings lost substantive details or overstated the source. These were the only gate errors. Gemini Neon has no clearance from Round 7 to write and publish the integrated report on master or in Tower. Re-mine the batch, get a fresh seeded review, then rerun the gate on the actual master handoff tree before publication.

## Blind sample

Seed `astra-6.3-blood-r7`, reviewer `gpt-6.3-astra`. I read all four raw segments and saved the [blind inventory](astra-cold-r7.json) before opening the ledger, claims or prior reviews. I credited shared rows where the mechanism and witness survived. The [audit](recall-audit.json) and [preserved copy](recall-audit-7.json) retain all cold concepts verbatim.

| Segment | Cold concepts | Ledger rows | Misses | Disputed rows |
|---|---:|---:|---:|---:|
| blood-lang.org/12 | 9 | 5 | 0 | 1 |
| blood-lang.org/01 | 13 | 4 | 0 | 1 |
| anomalyco/blood/guide-ownership | 39 | 10 | 0 | 3 |
| anomalyco/blood/compiler-prove | 33 | 23 | 0 | 1 |

## Six findings

1. **Concurrency L5.** [Lines 365–366](web/site-text.txt#L365) show how the code gathers results. Grouped fallible fetches produce a tuple for all or a single hit for either race. The bounded scope forks four fallible fetches and joins handles a, b, c, d into a tuple in declaration order. L5 and BL-W12 retain admission times and the final join time but lose that worked example. The illustrated timings remain distinct from measured performance.
2. **Onboarding L4 and BL-W01.** Restore [line 40](web/site-text.txt#L40) in both places. The command is `blood new hello && cd hello && blood test && blood run`. Omitting the directory change runs tests and the program from the parent directory.
3. **Ownership L3.** [Line 17](source/docs/guide/ownership.md#L17) permits passing items from `for x in move xs` with or without explicit `move`. Preserve this call-site choice alongside the separate rule that Vec.push and Map.insert store by move.
4. **Ownership L8.** [Line 37](source/docs/guide/ownership.md#L37) says Shared, Channel/Sink and std.sys.Waker use atomics. It gives no basis for an exclusive list of atomic reference counts. Keep the narrower statement and the separate no-hidden-refcounts or copy-on-write guarantee.
5. **Ownership L9.** [Lines 43–45](source/docs/guide/ownership.md#L43) pair new with release and new_mutex with release_mutex, show release_with consuming a payload and place x.share() inside fork. For a local linear option, `if x is .Some(v)` borrows unless the programmer moves x. The fresh case uses `let .Some(v) = x else { return }`. Naming “borrow vs move rules” leaves readers unable to recover the default or the exception.
6. **Prover L3 and BL-R08.** [Lines 9–12](source/compiler/prove/README.md#L9) name two immediate inference paths. Include plan_unit_bir alongside specializations. Its separate [inspection entry point](source/compiler/link/plan_unit.blood#L558) requests .Infer to inspect remaining checked traps. Access and Instance already describe deferred inference correctly.

## Round 6 repairs verified

All three corrected rows in tools-diff-fuzz map to BL-R11.

- **L12** preserves the [subtree condition](source/tools/diff-fuzz/README.md#L10). When no matched seed there can be reclassified, batch-only and isolated counts can overlap and exceed generated or compile_ok.
- **L27** preserves [width selection](source/tools/diff-fuzz/README.md#L60), including BLOOD_THREADS, affinity and quota fallback, carrier limit, deterministic width one and sampling only for multiple cases.
- **L29** preserves [explicit oracle precedence](source/tools/diff-fuzz/README.md#L57), [saved strict-bytes](source/tools/diff-fuzz/README.md#L68) and [empty STD_STORE omitting --std-store](source/tools/diff-fuzz/README.md#L73).

## Scope and preservation

The [partition check](astra-partition-r7.mjs) walked Blood Git tree db436f54ea4107b4c45441aced2f2c35706c5a08. Every one of 8,208 blobs had exactly one assignment. The 12 mined files matched Git byte for byte. The 482 disjoint exclusions covered 8,196 files, including 15 separately corroborated paths. The 13 contiguous website segments covered 414 lines and 3,265 words. [Recorded hashes](astra-partition-r7.txt) matched all six earlier audits against the Round 6 record. The Round 7 copy matches the submitted audit.

The gate counted 353 ledger rows and 32 claims with 17 criterion, 2 card, 0 ballot, 7 evidence, 1 rejected and 5 gap outcomes. This was a document review. No runtime results were newly tested. The registry used on integration 8bdea3e3eab was untracked and absent from master cb7c3aadab83. Include the registry in the eventual handoff. No Jet or Tower edits made.

## Reproduction from Jet root

```sh
D=/home/nate/.local/state/jet/scratch/mine/blood-2026-12-30
node .agents/skills/mine-for-jet-v3/scripts/check_coverage.mjs "$D" --sample astra-6.3-blood-r7
node .agents/skills/mine-for-jet-v3/scripts/check_coverage.mjs "$D" --audit --registry "$PWD/Docs/Spec/Reference/prior-art.md"
node "$D/astra-partition-r7.mjs"
```
