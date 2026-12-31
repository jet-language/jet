# Blood review · Round 8 · 2026-12-30

**PASS.** [Publication gate](astra-gate-r8.txt) exited **0**. Gemini Neon is cleared by this review to write the integrated plain-English report and publish on `master` and in Tower after rerunning the gate successfully on the actual `master` handoff tree. The registry used here was untracked on `integration` at c74fc10fce3e and absent from `master` at cb7c3aadab83. Include it in the handoff. This review made no Jet or Tower changes and ran no new runtime tests.

## Blind recall

Reviewer `gpt-6.3-astra`, seed `astra-6.3-blood-r8`. I read all four sampled bodies in full and saved the [cold inventory](astra-cold-r8.json) before consulting the ledger, claims or prior reviews. The [audit](recall-audit.json) retains all 101 concepts and locators. Each mapped to a row and linked claim within its own segment.

| Segment | Concepts | Ledger rows | Misses | Disputes |
|---|---:|---:|---:|---:|
| blood-lang.org/05 | 11 | 8 | 0 | 0 |
| blood-lang.org/09 | 6 | 3 | 0 | 0 |
| anomalyco/blood/compiler-prove | 34 | 23 | 0 | 0 |
| anomalyco/blood/blood-defaults | 50 | 39 | 0 | 0 |

I credited grouped rows that kept the same mechanism and witness. For example, defaults L19 distinguishes the generic Wasm target from explicitly passing the LLVM disable flag. The [source](source/docs/blood-defaults.md#L66) and audit spell out the consequence for the generic target. SIMD operations still lower without simd128. Keep that detail when discussing portability.

The gate counted 353 ledger entries and 32 claims. Outcomes were 17 criterion, 2 card, 0 ballot, 7 evidence, 1 rejected and 5 gap. Counts refer to claims, including shared destinations.

## All six Round 7 repairs verified

1. [Concurrency](web/site-text.txt#L365) L5 and BL-W12 preserve grouped fallible fetches, tuple versus single hit, and four handles joined in declaration order under a two-task cap. Times are illustrative.
2. [Onboarding](web/site-text.txt#L40) L4 and BL-W01 restore `blood new hello && cd hello && blood test && blood run`.
3. [Ownership](source/docs/guide/ownership.md#L17) L3 preserves optional explicit move when passing items from `for x in move xs` and separate sink storage by move.
4. [Ownership](source/docs/guide/ownership.md#L37) L8 names atomic users without claiming exclusivity or assigning all atomics to reference counting.
5. [Ownership](source/docs/guide/ownership.md#L43) L9 restores both Shared constructor/release pairs, consuming release_with, sharing inside fork and the local borrow, explicit move and fresh destructuring cases for linear options.
6. [Prover](source/compiler/prove/README.md#L9) L3 and BL-R08 include immediate inference for specializations and [plan_unit_bir](source/compiler/link/plan_unit.blood#L558), separate from deferred Access and Instance inference.

## Scope and preservation

[Partition verification](astra-partition-r8.txt) checked every blob at Blood db436f54ea4107b4c45441aced2f2c35706c5a08. Each of 8,208 files had exactly one assignment. The 12 mined files matched Git byte for byte. The 482 disjoint exclusions covered 8,196 files, including 15 separately corroborated paths. Describe the 19-to-12 scope reduction in the report. Only 12 files were mined in the final repository corpus. The 13 website segments cover all 414 lines and 3,265 words.

All seven numbered audits match the SHA-256 values recorded in Round 7, using the then-current audit digest for Round 7 itself. Preserve all seven failures and their seeds, samples, misses and disputes in the report. The [verification script](astra-partition-r8.mjs) also checks the cold inventory against the submitted mappings.

## Reproduction from Jet root

```sh
D=/home/nate/.local/state/jet/scratch/mine/blood-2026-12-30
node .agents/skills/mine-for-jet-v3/scripts/check_coverage.mjs "$D" --sample astra-6.3-blood-r8
node "$D/astra-partition-r8.mjs"
node .agents/skills/mine-for-jet-v3/scripts/check_coverage.mjs "$D" --audit --registry "$PWD/Docs/Spec/Reference/prior-art.md"
```
