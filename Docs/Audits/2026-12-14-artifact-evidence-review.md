# Design review: one receipt, proof versus measurement, and link-time artifact verification

Date: 2026-12-14. Tree: the `dev` checkout at `743ace5c7a0`. Card: #6629 (open criteria c1,
c3, c4, c5, c6, c7, c8, c9; there is no c2). Neighbor: #6905 (`jet flash`; c3 and c4
verified, c5 open). This review is the design gate for #6629's build. Facts below rest on files read
in this session; anything not read here is marked as such. External sources are cited from
prior knowledge and were not fetched in this session.

## 1. What the open criteria demand

| Criterion | Demand, in the card's terms |
|---|---|
| c1 | `cases Receipts/one_kind_for_results_goldens_budgets_api`: test, golden, budget and API results are one receipt kind. |
| c3 | Guard `Tests/Guards --filter one_receipt_shape`: one receipt shape, the only one in the tree. |
| c4 | `Receipts/act_writes_receipt_unasked`. |
| c5 | `Receipts/same_act_same_inputs`. |
| c6 | Shared Prelude code writes the receipt on every tier; identical receipts on O0/O1/O2 under `jet test Compiler --profile cases --filter Receipts/`. |
| c7 | The same numeric budget, reported once as measured and once as proved, keeps both classes distinct; where proof is required only a matching proof suffices. Positive-control replay, then edit a linked helper in the locked closure without changing the caller's signature: the old proof no longer matches even though the measured number is unchanged. Use the shared receipt witness; no second format; never assume identity proves the new binary. |
| c8 | Structured compile facts in Jet objects and the runtime pack (closing `runtime_not_counted`). Verify hard promises (stack, `no_dispatch`, `no_alloc`, `no_inner_checks`, constant-time) in `Image/StaticLink.jet`, failing closed on unverified foreign/PLT symbols. Bind verified binary digests in receipts through `BuildVerify`. Add an independent post-link machine-byte cross-check. |
| c9 | Every `jet inspect` and receipt JSON tags facts with one of `declared`, `proved`, `measured`, `trusted`, `unknown`, plus `(revision, target, specialization, span, stable_id)`. |

## 2. What the tree does today

### 2.1 The canonical receipt and its writers

- `Compiler/JetDriver/Source/Driver/RunReceipt.jet:78` defines `JET_DRIVER_RUN_RECEIPT_MAGIC: "jet-receipt-v3"`
  plus `jet-receipt-sections-v1` and `jet-receipt-links-v1`. Its body has five parts:
  - a claim: `{act, closure, inputs:[{path, digest}]}`;
  - a witness: `{name, tool}`;
  - an outcome: `{status, stdout, stderr, sections}`;
  - sections: `{name, type_name, schema_digest, payload_digest, bytes}`;
  - `consumed`/`produced` links, with kinds receipt, replay, proof, evidence, comparison, trust and code.

  The digest is the sha256 of the body. The codec lives in JetDriver, which is compiler code, not
  Prelude.
- `Compiler/JetRuntime/Source/ReceiptSections.jet:1-41` is the in-program `receipt.attach` leaf.
  It frames its own records (`jet-receipt-section-record-v1`) and renders its own canonical JSON.
  The CLI twin `Compiler/JetCLI/Source/CLI/ReceiptSections.jet` parses them back. That makes two
  implementations of one byte format.
- `Compiler/JetCLI/Source/CLI/ActReceipts.jet:122-125`:
  - Only test, test-profile, budget and publish are acts; build, build-verify and run record nothing.
  - `jet_cli_act_record` returns the stored receipt whenever the closure matches (the comment calls
    this "first observation"). A later run under the same closure with a different outcome is never
    recorded.
- `Compiler/JetCLI/Source/CLI/ReceiptStore.jet`:
  - Objects are keyed by closure at `.jet/receipts/objects/<closure>`.
  - The witness comes from `JET_RECEIPT_WITNESS`, then `ci`, then `local`, and the tool is
    `jet_cli_compiler_identity()`.

### 2.2 The closure misses the code the claim depends on (the c7 soundness hole)

`Compiler/JetCLI/Source/CLI/ReceiptIdentity.jet:216-232` (`jet_cli_comparison_input_paths`) builds
the input set from:

- the target file;
- `package.jet`, `pkg.jet`, `workspace.jet`, `build.jet` and `.jet/lock` in each authority root;
- `.jet/generated`.

Imported source modules are never inputs. For `jet test --profile`, the target is the manifest, so no
source file is an input at all. Editing a helper in another file therefore keeps the receipt current.
`ProjectStatus.jet:84-88` then reports `state = "proven"`, `reason = "current receipt records success"`.
Two smaller defects:

- Inputs are `realpath`-absolute (`ReceiptIdentity.jet:238`), so the same act in two checkouts is two
  closures.
- The receipt id shown is the first 12 characters of the closure, not of the digest
  (`ProjectStatus.jet:98`).

### 2.3 Measurement presented as proof

- `ProjectStatus.jet:77-93` has one state word for every claim. A passing test, a passing budget
  measurement and a publish all become `proven`.
- The three Receipts cases assert that word:
  - `Tests/Cases/Receipts/act_writes_receipt_unasked.case:22-23`;
  - `one_kind_for_results_goldens_budgets_api.case:24,43,103`;
  - `same_act_same_inputs.case:34,43`.
- Budget rows carry `PerfEvidence` (`Pass|Regression|Inconclusive|Unavailable`,
  `Compiler/JetFoundation/Source/Performance/Budget.jet:247-252`) and providers:
  - `CompilerFacts` (static);
  - `BuildArtifact` (exact observation of bytes);
  - `ServiceProbe` (samples).

  See `BudgetProviders.jet:101-129` and `BudgetMeasure.jet:388-401`. The `budget` receipt section
  keeps none of this. It records only exit code, outcome and profile (`ActReceipts.jet`).
- The closed budget vocabulary (`Docs/Spec/performance-budget-decisions.md:149-164`) puts
  `AllocationBytes` and `MemoryHighWater` on measuring providers only. No provider yields a proved
  number today.
- The proof requirement already has a spelling: `policy: { claims: { min: .Proved } }`, with E2942
  (`Docs/Spec/Reference/formatting-and-tests.md:235-252`).
- Proved facts that carry numbers already exist: `!Mem.Stack(above: N)` and `!Mem.Alloc(above: N)`
  (spec.md `!Mem` rows, E0921), and the X64 selector ICEs on a frame over sema's bound
  (`Compiler/JetIR/Source/X64Select.jet:6563-6567`).

### 2.4 Build receipts and BuildVerify

`Compiler/JetCLI/Source/CLI/BuildVerify.jet` has these problems:

- It writes a second JSON shape, `jet.build.receipt` v1, to `.jet/build/receipts/<id>.json`, indexed
  as engine `jet-build-v1` in `.jet/records/index.jsonl`.
- `Tests/Cases/Records/build_verify_matched_native_identity.case:9` asserts that `.jet/receipts` is
  absent.
- `target_triple` is `jet_cli_prove_triple()` (`BuildVerify.jet:65`), which is the host triple
  (`ProveReport.jet:674-676`), not the build's `--target`. The same host-for-target substitution
  appears at:
  - `ProveReport.jet:611,965,1594,1679`;
  - `ProveReplay.jet:517`;
  - `InspectCode.jet:390`;
  - `CodeCapture.jet:107`.
- The delivered-file check is skipped when the file is missing (`BuildVerify.jet:285`,
  `if cli_files.exists(expected_bin)`). The case at lines 29-36 asserts `matched` after the binary
  is removed. The verdict is "a rebuild reproduces these bytes", not "the delivered artifact is
  verified".
- The digest is read back from disk after the `build.after_write` hooks run (`Host.jet:2897-2907`).
  Any byte change made before the record is blessed.
- There is no promise verification and no independent byte cross-check.

`post_link` steps and custom `link` hooks can legitimately replace the executable
(`Docs/Spec/Reference/build-and-language-tools.md:362-416`). A custom link runs an external program,
and Jet's linker never sees its output.

### 2.5 Facts the backend already has, and where they stop

- `Compiler/JetIR/Source/X64Stack.jet:116` (`ir_x64_stack_bounds`) computes a bound per entry with
  Tarjan SCC and `#MaxDepth`. It runs before the link, and the runtime symbols' frames are not
  counted: `IRX64StackBound.runtime`.
- `Compiler/JetCLI/Source/CLI/InspectMemory.jet:110` prints that gap as `runtime_not_counted`.
- `jet inspect memory` recompiles the module itself (`InspectMemory.jet:157-167`). It reports on a
  sibling compile, not on the delivered binary.
- Constant-time `.Fixed` is checked by IR Lint (`Compiler/JetIR/Source/Lint.jet:37,115`) and a
  selected-instruction validator (`Timing.jet`). The check is per function, before the link.
- Loop proofs that drop bounds checks are compiler decisions shown by `jet inspect decisions`
  (`Tests/Cases/LoopProofs/checked_loop_proofs_reach_the_range_loop.case:9-17`).
- No registry row, spec text or sema check defines `no_dispatch` or `no_inner_checks`. A grep of
  `Compiler/JetFoundation/Data/Syntax/`, `Docs/Spec/spec.md` and `Docs/Spec/syntax-decisions.md`
  found only unrelated uses of "dispatch".
- `Compiler/JetBackend/Source/Image/StaticLink.jet` (4898 lines) is the one engine: `link_executable_image` (4726),
  `link_load_inputs` (4517), `link_resolve_program` (4546), `link_shims` (1606), `link_collect`
  (1866), `link_build_id` (4086), `link_zone_spans` (1044).
  - Facts precedents: `.jet.zone_spans` (`Object.jet:327`) is read explicitly by `link_zone_spans`
    because `link_class` drops non-alloc sections (`StaticLink.jet:644`). Other precedents are the
    runtime pack's `.jet.bind`/`.jet.exports` (`RuntimePack.jet:737-745`) and image parts
    (`ELF.jet:65`, `jet.identity`, `jet.zone_sites`). `X64ResidentLinkFacts` (`StaticLink.jet:4589-4636`)
    is linker-produced symbol facts.
  - There is no PLT: the link is static and in-process. Foreign code is musl `libc.a`, Rust rlibs,
    `libgcc_eh`, the C closure, and linker-synthesized shims (`link_shims`, the alloc shim target,
    LFS64 aliases, `link_startup`/`link_owned_startup`, `link_eh_shims`).
- `Compiler/JetBackend/Source/X64/Decoder.jet:1-10` is a table-driven x86-64 decoder. The encoder
  and the template assembler do not read its table, so it is independent of the code producer.

### 2.6 Evidence vocabularies (c9)

Today there are at least six:

1. `DerivationMethod` and `DerivationDisposition` (`Compiler/JetFoundation/Source/DerivationTypes.jet`).
   The methods are StaticDerivation, FormalProof, RecordedExecution, SampledAgreement and
   ExternalAssumption, in a `#[Specified, Layout(U8)]` enum.
2. `EvidenceOutcome` (`Evidence/Evidence.jet`): eleven cases.
3. `ClaimsGrade` (`ProveReport.jet`).
4. `PerfEvidence`.
5. The `jet status` words.
6. Ad hoc `"origin":"declared"` (`InspectShapes.jet`).

The bindings are incomplete:

- `DerivationIdentity{source, build, run, target}` has no specialization, span or stable id.
- The semantic index already computes the identities c9 asks for
  (`Compiler/JetSemIndex/Source/SemIndex/Build.jet:3310-3322`):
  - `stable_id = "def:" + sha256(kind|identity)[0..16]`;
  - `signature_id`;
  - `content_id`;
  - `span`;
  - per-instance `SemInstance.full_key_hex` (`Types.jet:243-255`).
- The public Core rows `ProgramFact` and `RunFact` (`Core/Compiler/Compiler.jet:257-286`) carry
  `identity` and `source` but no class, target, specialization or span. `jet inspect facts` renders
  exactly these rows (`Docs/Spec/Reference/packages-and-builds.md:912-919`).
- Every inspect lens renders through `jet_cli_status_render` (`Status.jet:137-148`), with 25 or more
  `inspect.*` actions.

### 2.7 Receipt shapes other than `jet-receipt-v3` (c3 inventory)

| Shape | File | Kind |
|---|---|---|
| `jet-development-receipt-v1` text lines (act, closure, input, action, output, activation proof, parent, witness, outcome) | `Jetpack/Foundation/Source/DevelopmentReceipt.jet`, written by `Compiler/JetRuntime/Source/ProductionReceipt.jet` and `Compiler/JetCLI/Source/CLI/ProductionReceipt.jet` | A second complete five-part shape |
| `jet.build.receipt` v1 JSON | `Compiler/JetCLI/Source/CLI/BuildVerify.jet` | Act record |
| `.jet/build/receipt.json` (the build-graph JSON; `host_reads` per spec.md:4703-4710) and `.jet/build/options.json` | `jet_cli_build_record`, `Compiler/JetCLI/Source/CLI/BuildExecute.jet:597-606` | Act record |
| `.jet/generated/<kind>-<key>.receipt` migration receipts | Written by `jet_cli_new_app_run` (`Compiler/JetCLI/Source/CLI/NewApp.jet:522`); read by `jet_cli_new_app_read_receipt` (`NewApp.jet:443`) from `jet_cli_new_app_next_version` (`NewApp.jet:473-479`) to number the next migration | Act record |
| `.jet/flash/receipts/<sha>.json` | `Compiler/JetCLI/Source/CLI/Flash.jet:280-288` | Act record (#6905 c3/c4 evidence) |
| `jet.package.receipt` | `Jetpack/PackageModel/Source/Bundle/BundleSpec.jet:14` | Act record |
| `jet-ffi-source-receipt-v1` | `Jetpack/PackageModel/Source/Foreign/Bridge/BoundaryContract.jet:35` | Act record |
| `jet-cache-receipt-v1` (witness, builder, action, platform, sandbox, signature) | `Jetpack/Store/Source/Cache/CachePublication.jet:16,889` | Signed provenance record |
| Hangar entry receipts `receipts/<digest>` | `Jetpack/Store/Source/Hangar/EntryReceipt.jet` | Store record |
| Release runner receipts (verify-full.json, RELEASE.json) | `Tools/Release/Receipts.jet:20-34` | Act record |
| Process execution receipt facts | `Compiler/JetRuntime/Source/ProcessExecutionReceipt.jet` | Core runtime value |
| `jet-service-delivery-receipt-v2` | `Core/Service/Service.jet:6249` | User-domain Core value |
| `.jet/evidence` proof reports | `ProveReport.jet` | Act record (a proof act) |

`Tests/known-failing.tsv:253-254` already refuses two status cases
(`CLIPartsCommands/status_never_promotes_stale_receipt_to_proven`,
`CLIPartsCommands/status_renders_each_receipt_verb_without_a_claim_inventory`) because the receipt
store "publishes no records a case can inject or read". Both rows are owned by #6933, not #6629.
I have not run the Receipts cases in this review, so whether they currently pass is unknown. The
criteria are open.

## 3. Prior art

| System | What it gets right | What Jet takes, and what it rejects |
|---|---|---|
| in-toto ([spec](https://github.com/in-toto/docs/blob/master/in-toto-spec.md), [attestation](https://github.com/in-toto/attestation)) | Separates subject (artifact digests) from predicate (what was claimed). A layout states which steps and functionaries must have produced which materials and products, and the verifier rejects any product not chained to materials. | Take the subject-and-predicate split: the receipt's claim and closure are the subject, sections are typed predicates, and links chain materials to products. Reject making signatures mandatory here; witness authentication is ballot B9. |
| SLSA v1.0 provenance ([provenance](https://slsa.dev/spec/v1.0/provenance), [verifying](https://slsa.dev/spec/v1.0/verifying-artifacts)) | `subject[].digest` binds the artifact. `buildDefinition{buildType, externalParameters, resolvedDependencies}` names every input by digest, and verification compares expectations against provenance, never trusting the artifact's own claims. | Take `resolvedDependencies`: every file the compile read, by digest and relative path. Take verify-against-expectation: c7 requires the matching proof, not any proof. |
| Bazel / REAPI action key ([remote_execution.proto](https://github.com/bazelbuild/remote-apis/blob/main/build/bazel/remote/execution/v2/remote_execution.proto)) | The action digest is a Merkle tree over the command, environment and complete input tree. Nothing undeclared can leak in, and any input change misses the cache. | Take the complete input tree, built from the compile's own read set rather than a hand list of manifests. That is what §2.2 lacks. Paths are root-relative, so the key is portable. |
| Cargo fingerprints ([fingerprint docs](https://doc.rust-lang.org/nightly/nightly-rustc/cargo/core/compiler/fingerprint/index.html)), `-Z build-std`, [cargo-auditable](https://github.com/rust-secure-code/cargo-auditable) | The fingerprint folds the rustc version, target, profile, features and dep-info (every source rustc actually read) into the freshness key. cargo-auditable embeds the dependency set in a binary section. | Take dep-info-style read sets and the target/profile in the key. Take facts carried with the artifact, but as a digest in the image (see A6), with the blob in the store. |
| LLVM `-stack-size-section` / Rust `-Z emit-stack-sizes`, `llvm-readobj --stack-sizes`; GCC `-fstack-usage`, `-fcallgraph-info` | Per-function frame sizes ride in a non-alloc object section, and a separate tool composes them across the call graph after the link. | Direct precedent for c8's facts in objects and the runtime pack, composed at link. Jet adds callee edges and promise bits, and refuses edges into code with no facts. LLVM tools silently skip such code. |
| AbsInt StackAnalyzer ([product](https://www.absint.com/stackanalyzer/)) | Bounds worst-case stack from the final binary, with explicit annotations for indirect calls and foreign code. | Take the binary-level re-derivation as the cross-check, with foreign frames as explicit `trusted` annotations. |
| BOLT ([BAT](https://github.com/llvm/llvm-project/blob/main/bolt/docs/BAT.md), CFG verification between passes) | A post-link rewriter keeps an address-translation table, so facts about old addresses map to new bytes. It leaves alone any function it cannot prove "simple". | Take the rule that a post-link transform either preserves verified ranges or loses the claim, and that undecodable code is never assumed fine. |
| Translation validation (Necula, PLDI 2000; Sewell, Myreen, Klein, PLDI 2013 for seL4 binaries) | Check each compiler output independently instead of trusting the compiler. seL4 proves the binary refines the C. | The independent cross-check is a small, lightweight translation validator, not a proof of refinement. The review does not claim more. |
| Binary-level constant time (Binsec/Rel, S&P 2020; ct-verif, USENIX Security 2016; "What you get is what you C", EuroS&P 2018) | Compilers can break constant-time code. Only the final instruction stream is the ground truth. | Jet already validates the selected instruction stream. The cross-check binds those bytes to the delivered image. It does not re-derive constant-time from bytes (A8). |
| Reproducible Builds / diffoscope ([site](https://reproducible-builds.org/)) | Rebuild-and-compare proves reproducibility, not correctness. | This is exactly what BuildVerify proves today. Keep it as a `measured`, `reproduced` row, never as artifact verification. |

## 4. Architecture

### 4.1 One receipt model, one codec, every tier (c1, c3, c6)

1. **One codec.** The `jet-receipt-v3` body codec (framing, canonical JSON, digest, section and link
   tables, parser) moves out of `RunReceipt.jet` into one Prelude file, ballot B3, recommended
   `Compiler/Prelude/Receipts.jet`. JetDriver, JetCLI, Jetpack, `Tools/Release`, the Core reader
   `core.compiler.receipt(path)` and the in-program `receipt.attach` lowering all call it.
2. **Thin runtime leaf.** `Compiler/JetRuntime/Source/ReceiptSections.jet` keeps only the
   environment and syscall leaf (open, `O_EXCL`, write). It gets its bytes from the Prelude codec, so
   a program at O0, O1 or O2 renders the same bytes through the same source.
   `Compiler/JetCLI/Source/CLI/ReceiptSections.jet` parses only with the codec. Delete
   `jet-receipt-section-record-v1` as a separate format: a section record becomes a v3 section frame.
   `jet-receipt-section-id-v1` is not a stored shape. It is the domain-separation tag hashed into a
   section record's identity (`Compiler/JetCLI/Source/CLI/ReceiptSections.jet:45`,
   `Compiler/JetRuntime/Source/ReceiptSections.jet:221`). It survives as the v3 section-identity
   tag, defined once in the Prelude codec, and both current copies are deleted.
3. **One shape, everywhere.** Every act record in §2.7 that ballot B1 folds becomes a
   `jet-receipt-v3` receipt whose result is a typed section:
   - `build` replaces `jet.build.receipt` and `host_reads`;
   - `verify` replaces the BuildVerify outcome;
   - `flash` replaces `.jet/flash/receipts`;
   - `stop` replaces `jet-development-receipt-v1` production failures;
   - `bundle`, `ffi_source`, `cache` and `release_run` replace the Jetpack and Tools shapes;
   - `proof` replaces `.jet/evidence` reports.

   Each lives in the one store, `.jet/receipts`, or, for Jetpack's store-scoped records, the same
   object layout under the Hangar root.
4. **The guard.** `Tests/Guards/one_receipt_shape.jet` enforces c3 structurally:
   - every receipt magic string other than `jet-receipt-v3`, `jet-receipt-sections-v1`,
     `jet-receipt-links-v1` and the section-identity tag `jet-receipt-section-id-v1` fails, and
     those four are allowed only inside `Compiler/Prelude/Receipts.jet`;
   - any `"schema"` value ending in `.receipt` fails;
   - any file under `.jet/*/receipts` other than the store fails;
   - any path literal under `.jet/` ending in `.receipt` or naming `receipt.json` fails
     (today `BuildExecute.jet:597-606` and `NewApp.jet:522`);
   - any struct carrying all of `act`/`claim`, `closure`, `inputs`, `witness` and `outcome` outside
     the codec fails.

   A planted-violation self-test keeps the guard honest.
5. **Tier identity (c6).** The claim of a test, golden, budget or API act contains no optimization
   level: under I9 these acts have one meaning on every tier. Today the context does carry it:
   `jet_cli_receipt_argv_identity` (`ReceiptIdentity.jet:57-76`) frames every argv word verbatim
   except secrets, so `jet test -O0` and `jet test -O2` get different closures. For these four act
   kinds only, the canonical context therefore drops the optimization-level flags (`-O0`, `-O1`,
   `-O2`) and any other flag whose only effect is tier selection. The dropped flags are one table
   beside the argv framer, and a flag enters it only when I9 makes the act's meaning independent of
   it. The same act at O0, O1 and O2 then has the same closure, outcome and sections, and so
   identical receipt bytes and one store object. Level-bound facts (bytes, frames) live only in
   `build` receipts, whose context keeps every flag and whose closure includes level, target and
   options (§4.4). If two tiers disagree under one closure, that is an I9 defect, and the store
   records it as a conflict (§4.2) instead of keeping the first observation.

### 4.2 Acts, the closure and the store (c4, c5, c7)

**Closure.** The closure is a Merkle digest. The witness is not part of it. It covers:

- the act name;
- the canonical context: redacted argv, filtered environment and tool digests, as
  `jet_cli_receipt_context_identity` builds today, but with root-relative paths instead of the
  absolute path and cwd, and without the tier flags of §4.1 item 5 for test, golden, budget and API
  acts;
- every file the checked compile actually read, from the authorized source snapshot's read set
  (`JetDriverAuthorizedSourceSnapshot`, already digested by `SourceDigests.jet` and used by
  `BuildVerify.jet:43-48`), each as a root-relative path and sha256;
- the lock, the manifests and `.jet/generated`, as today;
- what the act's *run* may read. The read set above covers only what the compile read, while a test
  that opens a fixture file at run time depends on that file too. A test, golden or budget act whose
  solved effect row reaches `FS.Read` or `Env` (beyond the context's environment filter) gets
  `closure: open`: its receipt records the outcome, but `jet status` never reports it current and
  it never meets a proof floor. Recording the run's observed reads, so that such an act can become
  current, is a later refinement (§12 item 9), not part of this cutover;
- the compiler identity;
- the resolved target machine record (`options.target_machine` plus its dossier), never the host
  triple;
- for a `build` act, the optimize level and every recorded build option;
- for an act that consumes another receipt (a budget row over an artifact, a flash of an image), that
  receipt's digest as a `consumed` link. This is how the level reaches a budget without entering it
  as a tier-variant input.

A non-source act (publish) uses its declared inputs plus the manifest set, as today.
`jet_cli_comparison_input_paths` is deleted, and every act uses one closure function.

**Acts.** test, test-profile, golden, budget, publish, build, build-verify, prove and flash. A
`jet run` stop writes a `stop` receipt. Each act records unasked (c4). Recording is part of the verb
and is never behind a flag.

**Store.** The store changes in three ways:

1. Objects are keyed by receipt digest: `.jet/receipts/objects/<digest>`.
2. A closure index `.jet/receipts/closures/<closure>` lists the digests observed under that closure.
3. The same closure with the same outcome and sections writes nothing new (c5 holds). The same
   closure with a different outcome writes a new object, linked to the previous one through a
   `consumed` link of kind `receipt`. `jet status` then reports a conflict and never a success.
   Under a proof requirement a conflict fails closed.

### 4.3 Proof versus measurement (c7)

1. **Class is derived, never declared.** A section row's evidence class is derived from the
   producer and `DerivationMethod` (§4.5), never from payload fields. The payload is opaque typed
   data, so a user section type may have a field named `class` without reserving the name. The
   codec writes the derived class in the row *envelope*, beside `type_name` and the digests. The
   reader re-derives it from the producer and method, and refuses a row whose envelope class
   disagrees. This defeats a measurement that labels itself proved.
2. **Binding.** A `proved` row binds `(revision = receipt closure, target, specialization, span,
   stable_id)`. It matches a later act only when all five are equal. Because the closure covers the
   full read set, editing a linked helper changes the revision, even when the caller's `stable_id`
   and `signature_id` stay the same. The semantic index's own audit treats a body edit as leaving
   the signature id unchanged (`SemIndex/Audit.jet:1-5`), so the binding must never be
   identity-only.
3. **The same number, two ways.** Ballot B4, recommended option A: the proved side is an existing
   `!Mem.Alloc(above: N)` (or `!Mem.Stack(above: N)`) bound on a function, checked by sema and
   re-verified at link (§4.4). The measured side is an existing budget row on the same subject and
   quantity with a measuring provider (`AllocationProbe`). The budget section stores every row:
   `budget_id`, metric, point, bounds, `PerfEvidence`, provider identity, and the derived class. The
   `proof` section stores the bound's row. `jet status` shows both rows and their classes, side by
   side.
4. **Requirement.** With `policy: { claims: { min: .Proved } }`, a claim is met only by a current
   `proved` row whose binding matches the act being checked. A `measured`, `trusted`, stale or
   conflicting row never meets it. The refusal is a new registered diagnostic, with what, why and fix
   text and a UI snapshot. It never reuses E2906 or E2942, whose meanings differ (I4).
5. **Positive control.** `jet prove --replay` (`ProveReplay.jet`) over an unchanged closure
   reproduces the same proof row digest, and the case asserts equality before the edit, so the
   negative step is not vacuous.

### 4.4 Link-time artifact verification (c8)

1. **Facts in objects.** `X64Select.jet`, `X64Stack.jet` and the object writer (`Object.jet`) emit a
   non-alloc `.jet.facts` section, following the `.jet.zone_spans` precedent. It holds one record
   per function:
   - symbol and `stable_id` (one shared constructor, §4.5);
   - the selected-bytes digest, with relocation fields masked, and the mask offsets;
   - frame bytes and direct callee symbols;
   - indirect call sites, each sealed or open;
   - reach into allocator entry symbols;
   - the promises sema established (stack bound N, `!Mem.Alloc`, `.Fixed` validated);
   - the compiler decisions ballot B5 admits (sealed call sites, loop-proof unchecked access sites);
   - the class and binding of each.
2. **Facts in the runtime pack.** `RuntimePack.jet` emits the same records for every Jet-source
   runtime symbol, because the runtime is compiled by the same backend. Vetted foreign runtime
   callees (libc routines the runtime calls) get a `trusted` frame and callee table, kept beside the
   pack's `.jet.bind`, each row naming its source. This is what closes `runtime_not_counted`. The
   field is deleted from `inspect.memory`, and `jet inspect memory` reads the link-time bound of the
   artifact, not a sibling compile.
3. **Verification in StaticLink.** A new `Image/LinkFacts.jet` is called from `link_executable_image`
   and, for the in-memory O0 link, from `MemoryLink.jet`, so the check runs on every native tier.
   - It reads `.jet.facts` explicitly before `link_class` drops it.
   - After `link_resolve_program` it builds the image call graph from the resolved relocations and
     re-checks every promise root: the stack bound over the whole image (SCC, `#MaxDepth`) including
     runtime frames; no allocator reach for `!Mem.Alloc` roots; and that `.Fixed` functions'
     validated digests equal their linked bytes.
   - A symbol reached from a promise root that has neither Jet facts nor a `trusted` row fails
     closed. This covers musl, rlibs, `libgcc_eh`, C-closure code and linker shims without a facts
     row; `link_shims` and the other synthesizers emit rows for what they write.
   - Per I2 and I3, a violation of a promise sema accepted is an ICE (exit 101) naming the root, the
     path and the offending symbol. User-facing refusals stay in sema.
4. **Image part.** The linker writes a `jet.facts` image part holding only the sha256 of the
   canonical composed-facts blob. The blob itself goes to the receipt store as content, so a stripped
   or deployed binary carries 32 bytes of facts identity (A6).
5. **Digest binding through BuildVerify.**
   - The `build` act takes the artifact digest from the in-memory `X64Executable` bytes before
     writing.
   - It re-reads the file after `jet_cli_native_write` and compares. A mismatch is recorded and the
     act fails.
   - Each `post_link` step's input and output digests are `produced` links, in order.
   - The `build` section binds the Jet-link digest, the delivered digest, the facts blob digest, the
     target and the level.
   - `jet build --verify` becomes a `verify` act that reports two separate results (ballot B2): the
     rebuild reproduced, and the delivered file verified. A missing delivered file is `absent`, never
     `matched`.
6. **Independent post-link cross-check.** A new `Image/ImageVerify.jet` reads the delivered file
   from disk. It never reads the linker's in-memory structures, and a guard forbids it from
   importing `StaticLink.jet`, `Encoder.jet` or `InlineAsm.jet`. It decodes each fact range with
   `X64/Decoder.jet` and checks:
   1. the masked-bytes digest equals the facts record's;
   2. the decoded direct `call` targets are a subset of the recorded callees;
   3. indirect `call`/`jmp` instructions appear only at recorded open sites;
   4. the decoded prologue (pushes plus `sub rsp, imm`) equals the recorded frame;
   5. loop-proof ranges reach no bounds-trap symbol.

   Results:
   - When everything passes, the artifact's promise rows keep `proved`, bound to the delivered
     digest.
   - A `post_link` step that changed a verified range, or a custom `link` hook whose output has no
     `jet.facts` part, leaves the rows `unknown`. When the program carries a hard promise, the build
     fails with a new registered diagnostic. This is a user step's output, so it is a user error,
     not an ICE.
   - A signing step that only appends keeps every range, so it keeps the claim. That is the
     positive control.
7. **Scope.** The verifier is x86-64 native. Web/wasm artifacts and #6905 board images from other
   machines get `unknown` byte-binding rows. Program meaning does not change; only the evidence
   does. That posture needs ballot B8.

   #6905 c5 (nested-interrupt stack budget row) stays on #6905. It consumes these stack facts where
   the board's machine has a verifier, and is `unknown` elsewhere.

### 4.5 Five-class evidence schema (c9)

- **No parallel vocabulary.** Add `Declared` to `DerivationMethod`. This is a codec change made in
  the same cutover, and the `#[Specified, Layout(U8)]` value list migrates.
- **The projection.** `evidence_class(method, disposition)` is the only constructor of the
  five-case output enum:

  | Method or disposition | Class |
  |---|---|
  | `StaticDerivation`, `FormalProof` | `proved` |
  | `RecordedExecution`, `SampledAgreement` | `measured` |
  | `ExternalAssumption` | `trusted` |
  | `Declared` | `declared` |
  | an unavailable or unknown disposition | `unknown` |

  A guard fails any other construction.
- **Existing vocabularies map; they do not coexist as tags.**
  - `EvidenceOutcome`, `ClaimsGrade` (Examples and Generated are `measured`, Proved is `proved`,
    Unchecked is `unknown`) and `PerfEvidence` (always `measured` for probes, `proved` for
    `CompilerFacts` static rows) map into the projection by producer.
  - `"origin":"declared"` becomes the class.
  - Each lens keeps its own outcome words: pass or fail is not a class.
- **Binding.** A struct beside `DerivationIdentity`, which gains the missing fields:

  | Field | Value |
  |---|---|
  | `revision` | the receipt closure, or the program source digest for program facts |
  | `target` | the resolved target machine record |
  | `specialization` | `SemInstance.full_key_hex`, or JSON `null` for non-generic subjects |
  | `span` | path, start and end, or `null` |
  | `stable_id` | built by one JetFoundation function that SemIndex `Build.jet:3315`, sema and the backend all call |

- **Rendering.** One `Status.jet` helper renders a fact row as its value plus `class` and `binding`.
  Every lens and every receipt section row uses it.
  `Tests/Guards/evidence_classes.jet` enumerates every `InspectPlane` command in
  `Compiler/JetFoundation/Source/Registry/CLICommands.jet`, runs it with `--json` over a fixture,
  and fails any payload row object missing either key. A new lens cannot opt out.
- **Core rows.** `ProgramFact` and `RunFact` (`Core/Compiler/Compiler.jet`) gain the class and
  binding, so `jet inspect facts` and `query` still return the same rows. The field spelling is
  public API, ballot B6.

## 5. Attacks

| # | Attack | Answer |
|---|---|---|
| A1 | "`jet-receipt-v3` already is the one shape; c3 is done." | False. §2.7 lists at least eight act records in other shapes, including a complete second five-part shape (`DevelopmentReceipt.jet`). There is no guard file. |
| A2 | "The lock pins dependencies, so the manifest closure is enough." | The lock pins packages, not the project's own modules. `ReceiptIdentity.jet:216-232` omits every imported file, and `jet test --profile` omits every source file. That is the c7 failure mode verbatim. |
| A3 | "First observation stands is deterministic and cheap." | It hides flaky tests and tier disagreement, the very I9 defects receipts should expose. The fix costs one extra object only when the outcomes differ. |
| A4 | "BuildVerify already proves the artifact." | It proves that a rebuild reproduces some bytes. It reports `matched` with no binary present (`Records/build_verify_matched_native_identity.case:29-36`), records the host triple, and digests bytes after hooks ran. Reproducibility is a `measured` row, not artifact verification. |
| A5 | "The caller's stable id and signature are unchanged, so its proof transfers." | c7 forbids exactly this. SemIndex states that a body edit never changes `signature_id`. The binding uses the revision, which is the full read set. |
| A6 | "A facts section bloats binaries and moves BinarySize budgets and peer-gate cells." | Objects and the pack carry the full facts, which are not shipped. The image carries one 32-byte digest in a `jet.*` part, with the blob in the receipt store. The cost must be measured on the throughput cell and recorded, not assumed. |
| A7 | "Decoding with the debugger's decoder is not independent." | Independence is from the producer: `Decoder.jet` states that the encoder and the template assembler do not read its table. A residual common-mode error, a table bug matching an encoder bug, is covered by a backend baseline test comparing `Decoder.jet` with `llvm-objdump` on a corpus. External tools as baselines are allowed by the dogfooding rule. |
| A8 | "The cross-check cannot prove constant time from bytes." | Correct. Constant time stays `proved` about the validated instruction stream, and the cross-check proves that the delivered bytes are that stream. Binary re-derivation (Binsec/Rel style) is not claimed. |
| A9 | "Failing closed on foreign symbols breaks every program that touches libc." | Only promise-bearing roots are walked. Runtime-internal libc calls use the `trusted` table, so their class is `trusted`, honestly below `proved`. Whether `trusted` premises can meet a `.Proved` floor is ballot B7. |
| A10 | "Five classes erase detail such as exact versus statistical measurement." | The class is a tag. The derivation record keeps the method, rule and premises, and `PerfEvidence` stays on the row. |
| A11 | "Linker verification violates I3 (sema owns checks)." | The linker re-verifies facts sema established. Failure on Jet's own output is an ICE, as `X64Select.jet:6563` already does for frames. Only user hook output gets a user diagnostic, because the user's step changed the bytes. |
| A12 | "Tier-identical receipts contradict level-bound artifact facts." | They are different acts. Test, golden, budget and API acts are level-free by I9. Build acts include the level. A budget over an artifact consumes the build receipt by link. |
| A13 | "A forged section can claim `proved`." | The reader derives the class from the producer and `DerivationMethod`, and refuses a row whose envelope class disagrees. Payload fields are never read for the class, so no payload field name is reserved. The `measured_budget_never_satisfies_a_proof_floor` case plants a forged envelope and a payload field named `class`. |
| A14 | "`JET_RECEIPT_WITNESS` is just an environment string; anyone can claim `ci`." | True. The witness is a label, not an authentication. Signed witnesses, in the in-toto or SLSA style, are ballot B9. Nothing in this design treats the witness as proof. |
| A15 | "Hashing the read set per act is slow." | The compile already digests every authorized source (`SourceDigests.jet`), and the closure reuses those digests with no second read. |
| A16 | "The whole-image call-graph walk threatens the cold-compile target." | It is linear in relocations over promise roots only. It must be profiled with `jet perf` on two programs and recorded. Under the strict performance gate it is recorded, not gated, because this is an architectural card. |
| A17 | "Root-relative paths let two different files collide." | Paths are relative to the authority root and framed with their digests, and the root identity is in the context. Bazel and SLSA use the same rule. |

## 6. Verdict

Build it, with corrections. The receipt codec, store, section mechanism, stack analysis, image-part
precedents and independent decoder are the right primitives, so most of the work is cutover, not
invention. As written, the tree cannot meet c7 or c8:

1. The closure omits imported sources.
2. `jet status` turns every passing measurement into `proven`.
3. BuildVerify certifies reproducibility, uses the host triple, digests after hooks, and accepts a
   missing artifact.
4. Facts stop before the link, and the runtime is uncounted.

The design fixes these at their roots:

1. One Prelude codec.
2. One closure equal to the compile's read set plus target and options.
3. Classes derived from `DerivationMethod`.
4. Facts in objects and the pack, verified at link, bound by digest and re-checked from the delivered
   bytes with an independent decoder.

Two parts of c8 name promises that do not exist (`no_dispatch`, `no_inner_checks`). This review
invents no spelling for them and routes them to ballot B5.

## 7. Ballots (owner decisions)

| # | Question | Options and trade-offs | Recommendation |
|---|---|---|---|
| B1 | What "only one receipt shape in the tree" (c3) covers. | **A** All toolchain act records (CLI, Jetpack, Tools, runtime production stop, process facts when persisted) fold into v3. User-domain Core values that are not act records (service delivery) stay domain types but must not use the five-part shape or a receipt magic. The guard is structural. **B** A, plus rename or fold Core library values; this touches public Core API. **C** CLI acts only; this leaves Jetpack shapes and fails the criterion's "only one" wording. | A |
| B2 | CLI evidence words. | **A** `jet status` claims get `state` (`current`, `stale`, `failed`, `conflict`, `none`) plus per-row `class`. `proven` is removed. `jet build --verify` reports `reproduced` and `delivered` (`matched`, `mismatch`, `absent`) separately. **B** Keep `proven` only for `class=proved` rows and add `passed` for measured ones; this is fewer changes but keeps two words for one state. **C** Change nothing in the CLI and expose classes only in JSON; this fails c7's "keeps both distinct" on human output. | A |
| B3 | Home of the one codec (c6). | **A** `Compiler/Prelude/Receipts.jet`: literal "shared Prelude", present on every tier, and dead-stripped where unused. **B** A Core module (`core.compiler`): public, but it couples the compiler's own receipt writing to Core API stability. **C** JetFoundation: compiler-only, so in-program `receipt.attach` keeps a second encoder, which fails c6. | A |
| B4 | What makes "the same numeric budget, measured and proved" (c7) without new syntax. | **A** Pair an existing `!Mem.Alloc(above: N)` or `!Mem.Stack(above: N)` bound (proved) with an existing `AllocationProbe` budget row on the same subject and N (measured). No vocabulary change. **B** Let `CompilerFacts` supply `AllocationBytes` or `MemoryHighWater`; this changes the closed table in `performance-budget-decisions.md:149-164`. **C** A new provider spelling; this is new syntax and needs a paired two-program cell. | A |
| B5 | `no_dispatch` and `no_inner_checks` in c8. | **A** Verify the existing compiler decisions (sealed call sites; loop-proof unchecked accesses) as `proved` facts in bytes. They are not user promises, and no syntax is added. **B** Ratify user promise spellings (new syntax, I7, with a paired performance cell). **C** Drop both from c8; only the owner can reword a criterion. | A, with B as a separate later ballot if wanted |
| B6 | Spelling of class and binding on `ProgramFact` and `RunFact` (public Core API). | **A** Add the two fields to both rows. **B** A separate `evidence(fact)` lookup, which keeps the rows but adds a second reader and breaks "facts have one reader". **C** JSON only, which makes `jet inspect facts` and `query` diverge. | A |
| B7 | Can a result with `trusted` premises (foreign frame table) meet `claims.min: .Proved`? | **A** No; `trusted` is below `proved`, which is strict and may make libc-reaching stack promises unprovable. **B** Yes, when every trusted row is in a reviewed, digest-pinned table. **C** A separate floor rung; this is new syntax. | A, revisit with data |
| B8 | I9 posture for byte-level verification off x86-64 (web/wasm, board machines). | **A** Owner-ratified exception: meaning is identical, and evidence is `unknown` on targets without a verifier. **B** Build a wasm verifier on `Compiler/JetWasm/Source/Wasm/Decode.jet` in the same epoch. **C** Refuse hard promises on unverifiable targets, which breaks I9 for meaning. | A now, B as a criterion |
| B9 | Authenticated witnesses. | **A** Out of scope for #6629, and the witness stays a label. **B** Sign receipts with the cache-receipt key machinery (new keys and commands). | A, with B as its own card |

## 8. Binding cutover, file by file

Every row lands in the same batch as its callers. Old forms are deleted, not aliased.

| File | Change |
|---|---|
| `Compiler/Prelude/Receipts.jet` (new, per B3) | The v3 codec: frames, canonical JSON, digest, sections, links, parser, the one section-identity tag `jet-receipt-section-id-v1`, and the envelope class written from the derivation and re-derived on read. |
| `Compiler/JetDriver/Source/Driver/RunReceipt.jet` | Delete. Migrate every `JetDriverRunReceipt*` caller to the Prelude types. |
| `Compiler/JetRuntime/Source/ReceiptSections.jet` | Reduce to the environment and syscall leaf. Delete the `jet-receipt-section-record-v1` framing and its own JSON. |
| `Compiler/JetCLI/Source/CLI/ReceiptSections.jet` | Parse through the codec only. |
| `Core/Compiler/Compiler.jet` | `receipt(path)` reads through the codec. `ProgramFact` and `RunFact` gain class and binding (B6). |
| `Compiler/JetCLI/Source/CLI/ReceiptIdentity.jet` | Delete `jet_cli_comparison_input_paths`. One closure from the read set, root-relative, target and options in, witness out. |
| `Compiler/JetCLI/Source/CLI/ReceiptStore.jet` | Objects keyed by digest, closure index, conflict linking. |
| `Compiler/JetCLI/Source/CLI/ActReceipts.jet` | Add the acts build, build-verify, prove, flash and golden. Remove first-observation return. Budget section stores every row with its derived class. |
| `Compiler/JetCLI/Source/CLI/ProjectStatus.jet` | B2 states and per-row classes. Receipt id from the digest. Proof-floor matching. |
| `Compiler/JetCLI/Source/CLI/BudgetMeasure.jet`, `BudgetProviders.jet` | Rows carry provider-derived class. Refusal diagnostic under a `.Proved` floor. |
| `Compiler/JetCLI/Source/CLI/ProveReport.jet`, `ProveReplay.jet` | Proof results become a `proof` section of a `prove` act receipt. `.jet/evidence` reports fold in. `jet_cli_prove_triple` is replaced by the resolved target at all five call sites (with `CodeCapture.jet:107` and `InspectCode.jet:390`). |
| `Compiler/JetCLI/Source/CLI/BuildVerify.jet` | Delete the `jet.build.receipt` shape and `.jet/build/receipts`. `build` and `verify` sections. Remove the `jet-build-v1` index rows; W4 greps the other readers of `.jet/records/index.jsonl` first. Missing delivered file is `absent`. |
| `Compiler/JetCLI/Source/CLI/Host.jet` | Artifact digest from in-memory bytes, post-write re-read, and the record taken before hooks can alter bytes (lines 1635-1654, 2891-2907). |
| `Compiler/JetCLI/Source/CLI/LinkStep.jet` | Each `post_link` step records input and output digests as links. Calls `ImageVerify` on the final file. |
| `Compiler/JetCLI/Source/CLI/Flash.jet` | The flash receipt becomes a `flash` section consuming the build receipt. Delete `.jet/flash/receipts`. |
| `Compiler/JetCLI/Source/CLI/ProductionReceipt.jet`, `Compiler/JetRuntime/Source/ProductionReceipt.jet`, `Jetpack/Foundation/Source/DevelopmentReceipt.jet` | The production stop renders a v3 `stop` receipt through the codec. Delete `jet-development-receipt-v1`. |
| `Jetpack/PackageModel/Source/Bundle/BundleSpec.jet`, `Jetpack/PackageModel/Source/Foreign/Bridge/BoundaryContract.jet`, `Jetpack/Store/Source/Cache/CachePublication.jet`, `Jetpack/Store/Source/Hangar/EntryReceipt.jet` (and the `EnvEntryReceipt`/`CacheReceipts` siblings) | Fold per B1 into v3 sections. The cache keeps its signature as a `trust` link. |
| `Tools/Release/Receipts.jet` (and its Jet twin rules) | Runner reports become `release_run` receipts. |
| `Compiler/JetCLI/Source/CLI/BuildExecute.jet` (`jet_cli_build_record`, lines 597-606) | `.jet/build/receipt.json` (including `host_reads`) becomes rows of the `build` section in the store; `options.json` becomes part of that section. |
| `Compiler/JetCLI/Source/CLI/NewApp.jet` | The `.jet/generated/<kind>-<key>.receipt` writer (line 522) emits a v3 receipt into the store, and `jet_cli_new_app_next_version` (lines 464-483) reads migration versions from the store, not from `.jet/generated`. |
| `Compiler/JetIR/Source/X64Select.jet`, `Compiler/JetIR/Source/X64Stack.jet` | Emit the per-function facts records. Stack composition reads link facts. |
| `Compiler/JetBackend/Source/Image/Object.jet` | Write `.jet.facts`. |
| `Compiler/JetBackend/Source/Image/RuntimePack.jet` | Runtime facts plus the trusted foreign table. |
| `Compiler/JetBackend/Source/Image/LinkFacts.jet` (new) | Read, compose and verify facts. Fail closed. Rows for synthesized shims. |
| `Compiler/JetBackend/Source/Image/StaticLink.jet`, `MemoryLink.jet`, `ELF.jet` | Call `LinkFacts`. Shims emit rows. `jet.facts` digest part. |
| `Compiler/JetBackend/Source/Image/ImageVerify.jet` (new) | Independent cross-check over the delivered file with `X64/Decoder.jet`. |
| `Compiler/JetCLI/Source/CLI/InspectMemory.jet` | Delete `runtime_not_counted`. Report the link-time bound of the built artifact. |
| `Compiler/JetFoundation/Source/DerivationTypes.jet`, `Derivations.jet` | `Declared` method. Binding fields. |
| `Compiler/JetFoundation/Source/Evidence/Evidence.jet`, `Compiler/JetFoundation/Source/Evidence/EvidenceBinding.jet` (new) | Class projection, binding struct, shared `stable_id` constructor. |
| `Compiler/JetSemIndex/Source/SemIndex/Build.jet` | Call the shared `stable_id` constructor (line 3315). |
| `Compiler/JetCLI/Source/CLI/Status.jet` | Fact-row helper. |
| `Compiler/JetCLI/Source/CLI/Inspect*.jet`, `Docs.jet`, `Expand.jet` | Every lens emits fact rows through the helper. `InspectShapes.jet` drops `"origin"`. |
| `Compiler/Prelude/Diagnostics.jet` and `Tests/UI` | New codes: proof floor met only by a measurement; delivered image unverifiable after a user step; delivered-artifact mismatch on verify. Each has what, why, fix and a snapshot. |
| `Docs/Spec/spec.md`, `Docs/Spec/Reference/formatting-and-tests.md`, `build-and-language-tools.md`, `packages-and-builds.md`, `Docs/Spec/diagnostics.md` | State the closure, the classes, the verification and the CLI words chosen in B2. |
| `Tests/Cases/Receipts/*.case`, `Tests/Cases/Records/build_verify_*.case`, `Tests/Cases/Flash/*.case` (and `Tests/Cases/Flash/Fixtures/Firmware/check_receipt.py`), `Tests/Cases/ReceiptSections/`, `Tests/Cases/ProductionReceipt/`, `Tests/Cases/ReceiptStore/` | Migrate assertions to the one store, B2 words and v3 sections. The #6905 c3/c4 flash cases must stay green with the same evidence: image digest and programmer bound. |
| `Tests/known-failing.tsv:253-254` | These rows are owned by #6933. Remove them only after a real passing run, and record that evidence for #6933, not #6629. |
| `Examples/Tooling/Build/VerifiedStackPromise/` (new, I5) | A golden example whose receipt shows a verified stack promise and its class. Its name is checked by `example_names.jet`. |

## 9. Worker briefs

These are disjoint file sets, with three workers at most at once. Files no brief names are not
touched. If a lane needs one, the worker reports it to the orchestrator.

**Batch 1 (parallel):**

- **W1: codec and guard.** Files:
  - `Compiler/Prelude/Receipts.jet`;
  - `Compiler/JetDriver/Source/Driver/RunReceipt.jet`;
  - `Compiler/JetRuntime/Source/ReceiptSections.jet`;
  - `Compiler/JetCLI/Source/CLI/ReceiptSections.jet`;
  - `Core/Compiler/Compiler.jet` (reader only);
  - `Tests/Guards/one_receipt_shape.jet`;
  - `Tests/Cases/ReceiptSections/*`.

  W1 also edits the `use` lines, and only the `use` lines, of every caller of `RunReceipt.jet`
  symbols. It lands before W2, W4 and W1b start.
- **W5a: evidence foundation.** Files:
  - `Compiler/JetFoundation/Source/DerivationTypes.jet`;
  - `Compiler/JetFoundation/Source/Derivations.jet`;
  - `Compiler/JetFoundation/Source/Evidence/Evidence.jet`;
  - `Compiler/JetFoundation/Source/Evidence/EvidenceBinding.jet`;
  - `Compiler/JetSemIndex/Source/SemIndex/Build.jet` (the `stable_id` call only);
  - `Compiler/JetCLI/Source/CLI/Status.jet`;
  - `Tests/Guards/evidence_classes.jet` (the projection-only rule).
- **W3: facts and link verification.** Files:
  - `Compiler/JetIR/Source/X64Select.jet`;
  - `Compiler/JetIR/Source/X64Stack.jet`;
  - `Compiler/JetBackend/Source/Image/{Object,RuntimePack,StaticLink,MemoryLink,ELF}.jet`;
  - `Compiler/JetBackend/Source/Image/LinkFacts.jet`;
  - `Compiler/JetCLI/Source/CLI/InspectMemory.jet`;
  - `Compiler/JetBackend/Tests/LinkFacts.jet`;
  - `Tests/Cases/LinkFacts/*`.

**Batch 2 (parallel, after batch 1 lands):**

- **W2: closure, acts, classes and the c7 proof.** Files:
  - `Compiler/JetCLI/Source/CLI/{ReceiptIdentity,ReceiptStore,ActReceipts,ProjectStatus,BudgetMeasure,BudgetProviders,ProveReport,ProveReplay,CodeCapture}.jet`;
  - `Compiler/JetCLI/Source/CLI/InspectCode.jet`, only the `jet_cli_prove_triple` call at line 390;
  - `Tests/Cases/Receipts/{act_writes_receipt_unasked,one_kind_for_results_goldens_budgets_api,same_act_same_inputs,measured_budget_never_satisfies_a_proof_floor,linked_helper_edit_invalidates_the_proof,proof_for_another_target_does_not_match,disagreeing_outcome_is_a_conflict,receipt_is_identical_on_every_tier,run_time_file_read_keeps_the_closure_open}.case` and their fixtures. The tier case is W2's because the tier-flag rule lives in `ReceiptIdentity.jet`;
  - `Tests/Cases/ReceiptStore/*`;
  - `Tests/Cases/CLIPartsCommands/status_*.case`, except the two #6933 rows at `Tests/known-failing.tsv:253-254`. Those two cases and their rows belong to #6933's lane. The orchestrator coordinates with that lane before W2 starts, so the two lanes never edit the same case in one batch;
  - `Compiler/Prelude/Diagnostics.jet`, for all three new codes of §8 (the proof-floor code and W4's two artifact codes), so that only one worker edits the file. The orchestrator pins the three code names and their fields in both briefs before batch 2 starts. W2 writes the rows' what, why and fix text, using W4's wording for the artifact codes;
  - the proof-floor code's UI snapshot.
- **W4: artifact binding and cross-check.** Files:
  - `Compiler/JetCLI/Source/CLI/{BuildVerify,Host,LinkStep,Flash}.jet`;
  - `Compiler/JetBackend/Source/Image/ImageVerify.jet`;
  - `Compiler/JetBackend/Tests/ImageVerify.jet` (including the `llvm-objdump` baseline);
  - `Tests/Cases/Records/build_verify_*.case`;
  - `Tests/Cases/BuildVerify/*` (a new directory);
  - `Tests/Cases/Flash/*`, including `Tests/Cases/Flash/Fixtures/Firmware/check_receipt.py`;
  - the emitters and UI snapshots of the two artifact codes. Their `Diagnostics.jet` rows are W2's.
- **W5b: inspect sweep.** Files:
  - `Compiler/JetCLI/Source/CLI/Inspect*.jet` except `InspectMemory.jet` (W3's) and all of
    `InspectCode.jet`, whose line 390 W2 edits in this batch;
  - `Docs.jet` and `Expand.jet`;
  - `Core/Compiler/Compiler.jet` (`ProgramFact`/`RunFact` fields, after B6);
  - the evidence-class guard's lens sweep;
  - the inspect UI snapshots and cases asserting inspect JSON.

**Batch 3:**

- **W1b: fold the remaining shapes per B1.** Files:
  - `Jetpack/Foundation/Source/DevelopmentReceipt.jet`;
  - `Compiler/JetRuntime/Source/ProductionReceipt.jet` and `Compiler/JetCLI/Source/CLI/ProductionReceipt.jet`;
  - the Jetpack files in §8;
  - `Tools/Release/Receipts.jet`;
  - `Compiler/JetCLI/Source/CLI/BuildExecute.jet` (`jet_cli_build_record`) and
    `Compiler/JetCLI/Source/CLI/NewApp.jet` (migration receipts);
  - `Tests/Cases/ProductionReceipt/*`;
  - the Jetpack tests for those files.
- **W5b (continued): the `InspectCode.jet` lens sweep**, after W2's line-390 edit has landed.

  The guard (W1) runs in warn-list mode until W1b lands, then turns strict in W1b's commit. Spec
  edits go to the lane whose behavior they state.

Ordering: W4 needs W3's facts part. W2 and W4 need W1's codec and W5a's helper. Batch 1 is one
compiler build; batch 2 is one build; batch 3 is one build.

## 10. Negative and positive tests

| Case | Proves |
|---|---|
| `Tests/Cases/BuildVerify/post_link_tamper_is_refused.case` | A program with `!Mem.Stack(above: N)` builds, and the `build` receipt shows the promise `proved`, bound to the delivered digest. A fixture script flips one `.text` byte of the delivered file at a symbol the ELF symtab locates. `jet build --verify <id>` reports delivered `mismatch` naming the function, exits nonzero, and the store gains no success. A `post_link` step that rewrites a verified range fails the build with the new code and leaves no executable. Positive control: a `post_link` step that only appends (the `Examples/Tooling/Build/PostLinkManifest` pattern) keeps the rows `proved`. |
| `Tests/Cases/BuildVerify/missing_artifact_is_absent_not_matched.case` | Removing the delivered binary gives `delivered: absent`. This replaces the current `verify_after_remove` assertion. |
| `Tests/Cases/BuildVerify/hook_cannot_bless_altered_bytes.case` | A `build.after_write` hook that alters bytes yields a recorded digest mismatch, never a receipt for the altered bytes. |
| `Tests/Cases/Receipts/proof_for_another_target_does_not_match.case` | Prove and build for the default target, then `jet build --target <M>` for another x86-64 Linux machine taken from `jet inspect target`. The receipt's `binding.target` names M, not the host triple. The earlier proof row is `stale`, with a reason naming the target. Under `claims.min: .Proved` the act fails with the proof-floor code. |
| `Tests/Cases/Receipts/measured_budget_never_satisfies_a_proof_floor.case` | The B4=A fixture: a function with `!Mem.Alloc(above: N)` and an `AllocationProbe` budget at N, under `policy: { claims: { min: .Proved } }`. The proof row is `proved` and the budget row is `measured`, and both are shown. A planted row whose envelope says `proved` for a measuring producer is refused by the reader. A section type with a payload field named `class` holding `"proved"` is accepted and still classed `measured`. Passing tests alone never yield a `proved` row or the word `proven`. |
| `Tests/Cases/Receipts/linked_helper_edit_invalidates_the_proof.case` | Positive-control `jet prove --replay` reproduces the proof digest. Then edit a helper in a second file, keeping the caller's signature and the measured number. The `stable_id` and `signature_id` are unchanged (asserted with `jet inspect semindex`), the revision changes, the proof row becomes `stale`, the measured row stays `measured` and passing, and the floor fails. |
| `Tests/Cases/Receipts/disagreeing_outcome_is_a_conflict.case` | The same closure with a differing outcome, from a test made flaky through `Rand` or `Time` (neither is in the closure), writes a second object, and status shows `conflict`. |
| `Tests/Cases/Receipts/receipt_is_identical_on_every_tier.case` | One `jet test` run at `-O0`, then at `-O1` and `-O2`: the receipt objects are byte-identical, the closure index holds one closure, and the store holds one object. It fails today, because `jet_cli_receipt_argv_identity` puts `-O0`/`-O2` into the context (§4.1 item 5). |
| `Tests/Cases/Receipts/run_time_file_read_keeps_the_closure_open.case` | A test reads a fixture file at run time, passes and is recorded. Its receipt has `closure: open`, and `jet status` does not report it current, either before or after the fixture is edited. A test with no `FS.Read` or `Env` in its row is reported current. |
| `Tests/Cases/LinkFacts/runtime_frames_are_counted.case` | `jet inspect memory --json` has no `runtime_not_counted`, and its stack bytes equal the `build` receipt's verified bound, which includes runtime frames. |
| `Tests/Cases/LinkFacts/foreign_callee_fails_closed.case` | A stack-bounded root that reaches C-closure code with no facts or trusted row never produces a binary with a `proved` stack row. W3 first records whether sema refuses it, which is the expected user error. If sema accepts it, the link ICE (exit 101) is the expected result, and a sema card is filed by the orchestrator. |
| `Compiler/JetBackend/Tests/ImageVerify.jet` | Decoder-versus-`llvm-objdump` baseline on a corpus; each cross-check rule refuses a hand-built violating image. |
| `Tests/Guards/one_receipt_shape.jet` and `Tests/Guards/evidence_classes.jet` | Each has a planted-violation self-test. |

## 11. Proof per criterion

All proofs run on the batch compiler, recording its identity (`jet --version` and the compiler
digest) with each result:

| Criterion | Command |
|---|---|
| c1, c4, c5, c6, c7 | `jet test Compiler --profile cases --filter Receipts/` (c6 includes `receipt_is_identical_on_every_tier`; c7 includes the three c7 cases above; `run_time_file_read_keeps_the_closure_open` guards c5 and c7 against run-time inputs). |
| c3 | `jet test Tests/Guards --filter one_receipt_shape` |
| c8 | `jet test Compiler --profile cases --filter BuildVerify/`; `--filter LinkFacts/`; `--filter Records/build_verify`; `--filter Flash/`; and the backend tests `LinkFacts` and `ImageVerify`. |
| c9 | `jet test Tests/Guards --filter evidence_classes`, plus the inspect UI snapshots. |
| Close gate | Repo-wide `jet check --keep-going` and `jet test Tests/Guards`, with zero new failures against the last full-suite baseline. Performance of A6 and A16 is recorded with `jet perf` on two programs and not gated. |

## 12. Gaps to attach as criteria (orchestrator action; workers do not write Tower)

1. Build, prove, replay and code-capture receipts bind the resolved target, never the host triple.
   This applies at all eight `jet_cli_prove_triple()` call sites named in §2.4.
2. The artifact digest is taken from the in-memory image, the file is re-read after writing, and hooks
   cannot bless altered bytes.
3. A disagreeing outcome under one closure is recorded as a conflict and fails closed under a proof
   floor.
4. Receipt inputs are root-relative, so identical acts in two checkouts share a closure.
5. The decoder baseline against `llvm-objdump` exists for the cross-check.
6. An I5 example exists: `Examples/Tooling/Build/VerifiedStackPromise/`.
7. If B8=B, a wasm byte verifier. If B8=A, an owner-ratified I9 exception row.
8. If B5=B or B9=B, their own design cards.
9. Run-time reads recorded into the receipt (path and digest for each observed `FS.Read`/`Env` read, through the shared runtime leaf on every tier), so that a test reading fixtures can become `current`. Until then such acts stay `closure: open` (§4.2).
