# Blood competitive audit · Round 3 · 2026-12-30

**Publication blocked.** The exact checker exited 1 with 19 recall errors. Both website samples passed. The two guides lost failure behavior, provider requirements, API contracts and a worked example. The repository partition passes independently. One release claim is demonstrably false. Jet a0.0.47 ran a deterministic world in a fresh probe.

Return all 32 segments for re-mining under the depth contract. Keep all three failed audits, use a fresh reviewer and seed, and run the gate against the intended handoff tree. No report, recommendation, card or ballot is cleared for publication. This review changed only the capture directory.

## Cold recall

Reviewer gpt-6.3-astra. I used coverage for boundaries, read the four raw bodies in full and wrote [91 independent entries](astra-cold-r3.json) before opening the ledger or claims. Cold SHA-256 `eff6aae8fb5739fc3c726eb2a4a89fb285a55c9924287555c19ecddd99f85cab`. I credited multiple entries to one ledger row when the mechanism survived. A bare type name or line range cannot preserve a distinct failure contract or demo. Disputes count once per affected row and identify retained concepts whose mapping loses a witness or changes meaning.

| Sample | Cold | Ledger rows | Misses | Disputes |
|---|---:|---:|---:|---:|
| blood-lang.org/08 | 15 | 7 | 0 | 0 |
| blood-lang.org/10 | 5 | 2 | 0 | 0 |
| anomalyco/blood/guide-telemetry | 34 | 7 | 6 | 4 |
| anomalyco/blood/guide-http | 37 | 8 | 5 | 4 |
| Total | 91 | 24 | 11 | 8 |

[Audit as submitted](recall-audit.json) · [Preserved round 3](recall-audit-3.json) · [Combined gate output](astra-gate-r3.txt). The checker found 282 ledger items and 37 claims. Outcomes were 23 criterion, 2 card references to one unfiled draft, 0 ballot, 8 evidence, 1 rejected and 3 gap. No non-recall errors.

```sh
D=/home/nate/.local/state/jet/scratch/mine/blood-2026-12-30
node .agents/skills/mine-for-jet-v3/scripts/check_coverage.mjs "$D" --sample astra-6.3-blood-r3
node .agents/skills/mine-for-jet-v3/scripts/check_coverage.mjs "$D" --audit --registry "$PWD/Docs/Spec/Reference/prior-art.md"
```

* **Telemetry** [lines 12–82](source/docs/guide/telemetry.md#L12). Missing event context/defaults, the record_job example, histogram bucket choice, fallible registration, root vs timed span starts and the guide learning path. Rows L2/L4/L6/L7 lose manual span controls, sink-specific effects and failure, random vs seeded construction, queue capacity, draining, exporter dependencies and host sampling requirements. The guide documents trace and baggage propagation on HTTP headers. It supplies no W3C conformance evidence or equivalent gRPC header claim. Keep recursion avoidance and export of logs correlated with unsampled spans.
* **HTTP** [lines 18–80](source/docs/guide/http.md#L18). Missing raw and multi-value header handling, route identity and Answered failure, response variants, header ownership and the guide learning path. Rows L3/L5/L6/L8 obscure InvalidHeader and response error data, decompression bounds, explicit AWS-LC FFI permission, server failures and signal requirements, lifecycle controls, stream close and the three socket-free test levels. Separate the pure bridge from the chosen provider.
* I counted each guide's explicit related-command path as one teaching item. Even removing both leaves nine misses and eight disputes. The web ledger preserved six functions' dependencies and the order of fluid passes. Sequential slice calls do not demonstrate simultaneous loans.

Retain the complete audit history. Segment labels below use web numbers or repository suffixes from each round. Samples differ.

| Seed | Sample | Entries | Misses | Disputes | Result |
|---|---|---:|---:|---:|---|
| [astra-6.3-blood-r1](recall-audit-1.json) | 03, 02, pkg-crypto, compiler-own, docs | 118 | 85 | 9 | Fail |
| [astra-6.3-blood-r2](recall-audit-2.json) | 04, 03, blood-defaults, tools-diff-fuzz, compiler-prove | 126 | 26 | 19 | Fail |
| [astra-6.3-blood-r3](recall-audit-3.json) | 08, 10, guide-telemetry, guide-http | 91 | 11 | 8 | Fail |

## Scope and provenance

[Independent checker](astra-partition-r3.mjs) and [hashes and counts](astra-partition-r3.txt) reproduce with `node "$D/astra-partition-r3.mjs"`. I enumerated Git blobs with NUL delimiters at db436f54ea4107b4c45441aced2f2c35706c5a08 and required exactly one exact file or directory-boundary match per path. All 19 selected files matched their Git blobs byte for byte. All 653 exclusions were populated, with 8,189 files total. No overlaps or omissions among 8,208 blobs. The module list matched the union. This establishes a **19-file study with complete path accounting**. It cannot certify anyone's reading process. The repeated exclusion rationale states the chosen boundary but gives little selection rationale. Explain how the 19 were chosen and disclose lost Round 2 coverage including Windows, style and kernel material. Preserve earlier findings separately.

The 13 web slices tile lines 1–414 of the extracted text with 3,265 words and the stated headings. HTML, text and llms.txt digests match claims provenance. [llms.txt line 24](web/llms.txt#L24) labels examples 0.0.19. [Release note line 71](source/releases/v0.0.28.md#L71) names c3b7430d145ebedb7248e0b92a86780d14c8c211 for archive builds. This is a provenance cross-check outside the 19 files. The installed Blood compiler reports 0.0.28 (#de7e0ab5, store vintage #b6a0044a). Keep those identities separate when describing tests run against checkout packages.

Jet integration 8bdea3e3eab, dev 42f6f2b35138, master cb7c3aadab83 and Tower state rev 120092 matched provenance. The 812e1a7a porcelain hash covers paths and statuses only. The registry is untracked on integration, absent at that master commit and still pairs v0.0.28 with db436f54ea41. Its linked report is absent here. Correct the source label and verify the registry and report on the actual handoff tree. Do not infer publication readiness from the registry check on this checkout.

## Round 2 objections checked against current claims

**Corrections still required**

1. **BL-W07, claims.json line 239.** Remove the assertion that a0.0.47 lacks DeterministicWorld. [p1](astra-probes/p1_effects.jet) failed to import FaultingFS and never referenced the world. Release commit b818104241 defines it in Core/Testing/Testing.jet at 1695. I ran [a fresh program](astra-world-r3.jet) with `cd "$D" && nice -n 15 ionice -c 3 jet run astra-world-r3.jet`. [Jet a0.0.47 b818104241 printed 0 and exited 0](astra-world-r3.txt). This exercises a world clock only. Keep Blood's two passing filesystem tests separate from Jet scoped substitution, injected failed replacement and crash durability. Tower confirms #c05efrmn criterion 12 and #c0fvnyiq criterion 14 have distinct jobs.
2. **BL-W13A, claims.json line 450.** Replace “immutable” with “exploratory, hash-checked at review”. The runner removes prior output directories and overwrites results. No executed ISA trace, matched-ISA control or isolated explanation for input construction exists. Preserve whole-job and peak-memory numbers alongside scan time.
3. **BL-R02C/D.** The prose now recognizes static denial and runtime budgets differ. The outcomes still combine ISA floors, deployment and execution budgets under #c05efrmn, then package authority, TLS limitations and store activation under #c0nr5mre. Split by actual criterion. Those cards support authority and update checks. Keep unrelated controls as evidence or gaps until matched.
4. **BL-R07/R09B.** Repair the guide losses above. Remove unsupported W3C scope. Redaction belongs with #c0sttk1s. Keep transport parity and telemetry architecture unknown. A philosophy citation or a TaskGroup example cannot establish OTLP or resilience support. Use gap outcomes for unmatched work or cite a concrete evidence owner.
5. **BL-W04/R11.** One conditional draft is consistent. Say no exact general explorer owner was found in the search. #c0wz8yaf covers OS edges. Avoid a board-wide absence claim. State explicitly that folded safety can prove and folded liveness cannot. The [verify guide](source/pkg/verify/README.md#L70) distinguishes user bounds from the folded 32,768 concrete-state cap, which yields Unknown. Preserve Violated alongside Proved, Bounded, Sampled and Unknown.

**Corrections to keep**

* W01–03, W05–06, W08, W10–11 and W13B now distinguish upstream demos and claims from limited probes. Keep eight speed ratios separate from the Wasm headline. p6 shows basic JSON and two x values, p2 shrinks one scalar to 1, p3 has successful branches, and the view probes cover the left prefix and a live mutation refusal followed by success after last use. UI, browser execution, stateful vault replay, CLI derivation, route escaping, both lenders and actual move controls remain open.
* W09 withdrew the range draft. [Release results](astra-probes/results.txt) show Q1–Q4, invalid 13 refused and an uncovered case diagnosed. Keep diagnostic quality separate from nominal range design under spec lines 691–696. W12 correctly pairs Jet .Any with Blood race and .Race with race_ok, per spec lines 6457–6460 and Syntax/Spellings.jet lines 157–161. Keep the illustrated cancellation/return times and Group limit separate from exercised behavior.
* R01/R02A leave deployed keyed map hashing unknown. R01 has mixed evidence and its overall partial status must never be applied to hashing. R02B and R03–05 distinguish allocator defaults, target designs, release and platform documentation from Jet proof. R06 now correctly cites [14 rules, storage rule 13](source/docs/guide/ownership.md#L32). Blood refused a capturing local. Jet p4 printed closure=15. The separate unwind example intentionally exited 70 with caller_sees original and close original. Must-consume handles remain a design gap. No ballot.
* R08/R09A keep resilience unverified and isolate redaction. R10/R18 recover deferred verification, empty witness rules, CAP_LIMIT equal to 2^48 with valid lengths strictly below it, foreign trust, batch-only failures and overlapping counts, probe vs live timeouts and trusted replay. Keep source documentation distinct from running those tools. R12–17 and R19 retain provider limitations, two C shims, database exclusions, the older Blood/Rust Wasm row, upstream benchmark controls, bounded assurance and stated editor gaps. No production assurance, external tool approval, paired SQL test or current cross-editor win follows.

## Guardrails for Gemini Neon

Lead with two practical takeaways. First, measure the wait after editing one function and show exactly which tests rerun. Second, show the shortest reproducible sequence that breaks a rule and tell the reader when the search ran out of budget. Keep the following evidence close to those takeaways.

* [Recomputed checks](astra-bench-r3.txt) from `node "$D/astra-check-r2.mjs"` passed all 15 source/binary pairs and 77 trial outputs. The seven fresh-process body edits measured medians of 18.37 ms Blood and 141.12 ms Jet, with peak RSS medians of 44,172 and 343,372 KiB. Fixed order, repeated literals, no signature change, test selection, editor measurement or clean-build equivalence check. Do not generalize to incremental engine speed.
* Twenty passes reused one 50 MB buffer. Jet reserved vs Blood explicit SIMD measured scan 13.48 vs 24.15 ms, construction 51.11 vs 28.36 ms, wall 74.27 vs 56.34 ms, peak 48,640 vs 50,320 KiB. Independent medians are not additive. Compare allocation, first touch, conversion and append on a second program before assigning cause. Reserve controls were Jet-only. No peer-gate pass.
* [GNU objdump 2.46 excerpts](astra-disasm-r3.txt) show Jet dispatch and XMM/YMM/ZMM variants, Blood explicit YMM masks and popcount, and vectorization of Blood scalar source. Jet offsets use raw binary mode, Blood uses ELF disassembly. Jet Core/Math/Math.jet line 10813 and [p6](astra-probes/p6_simd_probe.jet) establish U8x32 and splat. Safe load, mask and reduction equivalence remain open.
* W04/R11 both say work none and name one unfiled extension of existing testing histories. Both checks preceded either airlock door opening. The live 19 + 11 tests exclude the site airlock and budget suite. Require stable action order, full state identity, all roots, predecessor replay, failure identity, required-site coverage and explicit resource limits. Compare against reference enumeration on the four-step failure, fixed model, capped run, unvisited site and a second model. Keep heuristic shrinking separate from shortest paths.
* Before handoff, retain the per-capability table, exact programs, expected and actual results, unknowns, owner questions, outcome counts, all failed audits and dated evidence. Recheck authority, draft duplication, branch and registry. This review ran one new Jet program and checked retained measurements. It did not build a compiler, rerun timed jobs or run broad suites.
