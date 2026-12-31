# Architecture review · 2026-12-30 · PLXgiJybdlzvk

**Morning recommendation.** Fix stale live results first. A reader can receive an old answer indefinitely after a newer one was already current. Next, repair aligned allocations and fixed-array inference. Put SQLite JSON on its existing conformance work. Keep the toolchain’s stronger privacy promise. Withdraw every ballot as written.

| Packet | Keep | Attach or merge | Redesign | Reject |
|---|---:|---:|---:|---:|
| 5 ballot drafts | 0 | 2 | 2 | 1 |
| 19 card drafts | 5 | 6 | 3 | 5 |

Zero separate ballot-to-card conversions. Five surviving cards include the extent repair. Other repairs below attach to existing work unless explicitly marked new. A merge means a witness or proposed criterion, never an assertion that the current criterion promises the whole draft. No permission to expand scope, start frozen work, change a public contract, publish, or mark anything complete follows from this review.

**Evidence boundary.** Reviewed the packet, dossier, merged outcomes, selected source transcripts and retained probes against Jet’s contract, philosophy, syntax registry, specs, tests, and live Tower. Captured integration `8bdea3e3eab` advanced to **`c74fc10fce3`** during review. Rechecked the changed paths including Host and Pipeline. No fix to the relevant Core, inference, diagnostic, or x64 sites in that delta. Dev `42f6f2b3513`, master `cb7c3aadab8`, Tower `120092`. Used `git log`, `git diff 8bdea3e3eab..c74fc10fce3` and `node Tools/Tower/tower.mjs` with `state`, `decision list --open` (none), targeted `decision show` including archived rulings, and `card show`. Searched active and frozen card bodies and acceptance text. A missing entry in the dossier is weak negative evidence. In particular it omits D-TELEMETRY1.

Runtime statements below refer only to retained `jet a0.0.47` (`b818104241`, Dec 6) results in `probes/probe_results*.json` and `shards/S03/probes/*.log`. No compiler built or run, no timing repeated, no cross-tier result inferred from one run. “Source” means verified execution path or counterexample in this checkout. Priority ranks impact if confirmed, independent of Tower’s card priority. P0 covers silent wrong results or a direct invariant conflict, P1 a material correctness, contract or frequent workflow gap, P2 a limited diagnostic, convenience or unmeasured opportunity.

**Publication remains gated.** At inspection, 70 distinct sources, 1,658 claims, 23 card claims grouped into 19 drafts, 5 ballot claims, 912 criterion claims, 670 evidence, 23 rejections, 25 gaps. Those are input counts. The first numbered recall artifact (`astra-recall-20261230`) has 20 unmapped concepts in 18 of 147 sampled segments. `node .agents/skills/mine-for-jet-v3/scripts/check_coverage.mjs "$CAPTURE_ROOT/merged" --audit --summary --registry Docs/Spec/Reference/prior-art.md` exited 1 with missing current recall artifact and 71 registry findings. Default path had incorrect case on this checkout. A scratch registry fragment and the ordinary merge PASS do not meet the publication gate. This is internal design feedback for revision. Resolve failed recall under the depth contract, recheck revised outcomes, and require the fresh audit and actual registry to pass before posting. This review does not substitute for that work.

## 1 · Twelve findings checked

### 1. P0 · Confirmed source race in live results

**Route to #6555 c6** for mutation invalidation and its consumers. Cross-reference #6554 c2 for compiler-selected invalidation, where J3PGI4yqta4-117 was filed in the draft. #6868 c1/c8/c11 is completed history. Preserve its bounds. Neither a new cache design nor reopening #6868 is justified.

`Core/Reactive/Reactive.jet`, `state` 1869–1883, `live_run_text` 1975–1986, `live_current` 2624–2656, `live_store` 2670–2709 and `live_invalidate` 2711–2738 trace the failure.

1. Read A starts at generation g. A write dirties the key and advances it to g+1.
2. B reads the new data, commits value 3 at g+1 and clears dirty.
3. A finishes with 2. It loads the new registry, writes 2 and increments changes, then notices the generation mismatch. Dirty stays false. The conditional registry replacement can succeed. With no poll or further write, the next read serves 2 as current.

**Repair the publication rule, including metadata.** Inside each replacement attempt compare the completion with the latest accepted generation for this binding. Prevent older success *and error* from replacing a newer accepted result, changing its timestamp, change count, hold or wake state. Guard against a second invalidation after B but before A. Checking only today’s dirty bit is insufficient. Preserve the bounded stale fallback when writes keep overtaking reads and there is no newer accepted result. Keep explicit pushes/resume (`started == None`) separate and test their authority against pending reads. Audit returned and page-resume values separately from the cached result. An in-flight caller may legitimately see its own snapshot.

**Proof.** Two barriers, one key, force A → invalidate → B commits → A finishes. Next two fresh reads must return 3 without another source run. Repeat with old failure, subsequent invalidation, caller separation and push. Preserve both `Tests/Cases/WebApp/live_rerun_overtaken_by_an_invalidation_stays_stale.case` and the sustained-writes fixture, which intentionally holds a stale answer. A blanket discard of every overtaken run breaks that job.

### 2. P1 · Confirmed false exhaustion

**#6314, add the boundary regression alongside c8/c11/c22** (UYLHA_Ey8Ys-05). No existing criterion specifically names this arithmetic. `Core/Mem/Mem.jet:628–650` promises a fitting aligned block. Take an 8-byte-aligned base, size 9, cursor 8, request 1 at alignment 8. Remaining 1, actual padding 0, mask 7. The current guard refuses it. This proves a false negative, with no evidence of an out-of-bounds grant.

Compute padding from the low address bits after validating alignment. Check `pad <= remaining` and `size <= remaining - pad` before advancing. Avoid forming an overflowing ceiling address. Test every residue, exact fit, one short, bad alignment, extreme sizes, unchanged cursor on refusal and correct linear block consumption. Keep both reserved and valid adopted storage covered.

### 3. P1 · Server limitation confirmed, performance conclusion unproved

**No current persistent-server repair owner.** #6959 c13 owns a matched server workload, #6957 c15 read-into, #6772 c7 a flaky lifecycle case. None changes the connection policy. See C14 for the owner choice. `Core/HTTP/Server.jet:166–168,937–952,2648ff,3400` limits simultaneous admissions to 10,000 total and 256 per peer address, processes one ordinary request and writes close. An upgrade is different. Both lifecycle fixtures, including the deceptively named `plain_http11_keepalive_pipelines_in_order_and_closes_at_boundaries`, assert this. Users, sockets and requests per second are different quantities. A single load source may hit 256 first.

**P2 poller hypothesis.** `HostNetPoller.jet:143–145` waits for up to 64 epoll events. That is already batching readiness. #6502 c6 owns the batching survey, #6703 c11–12 the OS constraints. Linux floor is **5.14**, D-LINUX-MIN-KERNEL1=A. `ProcessSandboxLinux.jet:313–315` is a specific filter, not evidence of universal availability or denial. No missing-backend defect.

### 4. P1 · SQLite function gap confirmed, privacy behavior correct

**#6894 c3 and c5**, with c2 for WAL interoperability. `Core/DB/Engine/Catalog.jet:429` registers `json_object`, `Prepare.jet:3075` already records a reference result, `Func.jet:2693–2697` dispatches JSON remove but sends the unmatched object function to unsupported. Implement against the existing census and exercise the public policy-scoped query too. Test nested JSON, nulls, bad labels, absent functions, and a successful plain SELECT control. #7036 c10 owns SQL reader consolidation, distinct from execution.

`v4_05_sqlite_json.jet` exists, but `probe_results_v4.json` ends at v4_04. v4_02 failed checking. v3_06 sent schema through a mutation-only operation. Do not certify the reported v4_05 runtime cause without its exit and operator detail. `Core/DB/DB.jet:316–353` deliberately displays a generic public message and offers `message()` and Debug for operators. Verify locally with synthetic inputs, keep response text redacted. `OS.jet:18–21,716–723` and `Pager.jet:8` confirm a stored mmap limit without mapped page I/O. `Wal.jet:120` is a header constant. An in-memory query cannot establish mapped file performance. File-backed measurements belong to #6736 c4, no mmap mandate.

### 5. P2 · Some repeated work confirmed

**#7078 c3** for the shared container path, #6957 for paired performance evidence. `Core/Collections/Map.jet:141–149,534–546,606–612,789–793,836–866`. Find then start hashes again and seeks an empty bucket **without repeating key equality**. Try-room then insert and group miss then insert can repeat the lookup. Ordinary insert already uses its probe’s bucket until growth. The duplicated shifts are in Map at 797 and Set at 1058. `Core/Mem/Mem.jet` supplies trailer, scan and swap-pop operations. No third identical deletion loop established.

Reuse hash and vacant slot within a single exclusive mutation, recompute the slot after relocation, preserve failure atomicity and ordering. Share only the common cluster repair. Count hashes, comparisons, probes and allocations on hits, misses, collisions, wrap, growth and refusal. Check word counts and grouping. No measured crossover for a separate small-map representation.

### 6. P2 · Check result confirmed, new hard error unwarranted

**#6858 c2–3** for existing diagnostic tiers. `p04b_dead_store` checked clean, p04a failed for a never-changed binding. Both stored results are unread. This does not isolate an overwritten initializer whose replacement is read. `Walk/Texts.jet:11–30` explicitly skips a written local, `Ownership/Checks.jet:7808ff` tracks references, and `Docs/Spec/diagnostics.md:130–142` distinguishes L0101 and L0544. Compare unreferenced, written-only, overwritten-then-read and conditional overwrite. Keep effects, possible stops, captures and cleanup. If justified, use existing opt-in lint reporting, with no unsafe deletion or unapproved warning.

### 7. P2 · Specific lane method missing

**#4167 c2–3** under D-LANES1, #6642 c1 for measured expressibility. v2_02 only checks `.fma` and reports unknown method. No `.mul_add` probe. v2_01 multiplies then sums scalars manually, v2_03 checks `.sum()`. `Core/Math/Math.jet:3198,3279,8774–8972` includes scalar fused operations, vector sum and scalar arithmetic. Add one explicit single-round operation to the common lane design if approved. Compare hard rounding cases, signed zero, infinities, NaN, tails and a non-hardware fallback against the scalar contract. Never silently fuse ordinary arithmetic. The Go transcript at 12:04–13:13 describes lane math, with no instruction trace.

### 8. P2 · No demonstrated deadlock defect

**No static check required.** `Core/Tasks/Channel.jet:11–25` calls the default channel **unbounded**. `v4_01_deadlock_static` only checked. An unused `_keep` does not independently prove the sender remains live through the wait. Keep a subsequent sender use as in `Tests/Cases/Tasks/WaitCycleStopsWithTheCycle.fixture/unstarted.jet`. Contrast sender closed, child sends, deadline and cancellation. `spec.md:5939ff,6628–6695` requires runtime detection for visible cycles and describes schedule testing. Verify the main-cycle E3006/70 with a bounded harness. #6060 c14 owns replay, not static progress analysis.

### 9. P2 · Entry rejection consistent with written rule

**No repair card.** s10_01 fails E0621. `spec.md:475–483,875–881` distinguishes a prepared binding and a statement block. `ScriptEntries.jet:163,175–191` detects a generated script entry beside the explicit entry. D-PREP-SURFACE2 and `Reference/metaprogramming.md:18–26` guarantee evaluation during preparation, without explicitly exempting top-level statements. Demonstrate the already supported in-function check or prepared constant first. Any new exception changes the entry rule.

### 10. P2 · Accurate unit error, misleading proposed fix

**D-FOREIGN-TEACH1=B**, frozen #4670 is related history, #6752 c3 covers snapshots. s10_02 and `Expressions/Literals.jet:1233` agree on E0134. A suffix can be a real unit. A generic note can distinguish units from numeric type constructors if useful. Never assume the writer meant F32, create a foreign spelling table or silently change precision. Test a valid imported unit and an unknown suffix. No new repair.

### 11. Split into three independent findings

- **P1, new extent repair C15.** `spec.md:1993–2015` promises inference from argument types. S03 `Extent.log` fails to infer N, `ExtentExplicit.log` and `Packet.log` print 4. `Inference/Solver.jet:418–420` requires equal lengths before unifying elements. `Substitution.jet:93–100,251–265` can substitute an already bound measure. D-INFER-LINEAR1 governs complexity. The spec supplies the positive requirement.
- **P2, named mismatch.** `Label.log` reports argument 15 for the second written argument, `timeout: true`. `LabelOk.log` prints 8. `Calls/Checking.jet:878` formats declaration index plus one. The refusal is correct. **New small diagnostic repair if pursued**. No active criterion specifically owns this wording. #6752 alone covers snapshots. Use the resolved label and written span, retain ordinal for positional calls, test defaults, reordering, CLI/LSP agreement and positional controls.
- **P1, documentation repair on #6899.** Correct **both** `spec.md:2110–2113` and `2273–2276` under D-FNVAL-WRITE1=A. `Marked.log` prints 2 and 20 through stored named writers. Preserve access exactly and reject erasure. D-CAPTURE-MARK1 and S03 E0232/E0233 concern a separate question, borrowing a captured name. No evidence that escaping borrowed writers became legal.

### 12. Split layout from code generation

- **P1, ratified layout unfinished. #6314 c12, c16–18**, #6957 c13 paired measurement. `Core/Collections/Collections.jet:70–88` stores a list of rows. `Expressions/Places.jet:453–481` synthesizes a collecting loop with a copy. `spec.md:3683–3693` describes later column layout. D-COLUMNS1=A and D-SOA-SITE1=A require the shared column layout. Prove stored stride, actual generated loads, allocations, snapshot behavior and handle validity for projecting one field and consuming multiple fields. A compiler may remove a temporary. S03 `Rows.jet` is a nested array test. Neither proves a zero-copy column scan. Avoid tiled layout until the ordinary case wins.
- **P0 architecture conflict, #6795 c1–4.** `X64Select.jet:9205–9248` routes eligible fast O0 functions to `X64Patch.jet:4379`. `X64Alloc.jet:2450` selects the fast allocator. This contradicts the completed-state wording in `architecture.md:21–24` and the c2 target. No wrong output demonstrated. Review the common emitter and allocator first, retain low-cost pass schedules, delete the second path with bootstrap, route canaries and two-program compile-cost evidence. **#6798 c2 still asks for the superseded patch path.** Reconcile its acceptance explicitly with #6795 before closure. Preserve its warm-child and transfer goals.

## 2 · Five proposed ballots

These are review dispositions. Tiny jobs below describe observable outcomes, with proposed behavior marked explicitly. No new spelling is assumed.

### B1 · `draft:D-STREAM-BUF-INTERFACE1` · ATTACH-EXISTING

**w74rC-6caxE-04 → #6593 c1**, with #6444 c1 and #6957 c15 as controls. D-CORE-FILE-ADAPTERS1 and D-BYTE-TRAITS2 already let custom readers fill caller storage and writers implement all-bytes-or-error plus flush. `Compiler/Prelude/Traits.jet:285–306` is the contract. A generic call alone proves neither indirect dispatch nor a syscall.

**Tiny job.** Decode a document from a short-reading pipe, then write one complete record to a custom sink and flush. Zig’s example puts the common path in an interface buffer. Jet already refills buffers in `Encoding/Stream.jet:341` and `CSV.jet:1303`. `TerminalInput.jet:17,69–80` already requests 65,536 bytes. The historical 3,300× stdin finding is not a current measurement. Real opportunities include `Term.jet:121–125` creating a temporary, and `CBORStream.jet:70,123` reading one byte to preserve precise failure offsets.

**Recommendation.** Keep source and trait implementations unchanged. Profile copies, call sites and refill sizes first. Make the consumer own a single bounded cursor where needed, reuse existing buffers, and pass large contiguous data straight through where valid. Keep borrows local to consumption, never across refill, reallocation or task suspension. No leaked writable capacity or uninitialized length. Preserve read limits, short-read liveness, nonseekable continuation, error offsets, allocation accounting, immediate custom-sink effects, partial-progress operations and final flush failures. A blocking reader may wait for the entire requested limit. Increasing it blindly can stall a complete message. Require identical bytes, counters and errors on short, split, canceled and failing input before any speed claim. No ballot unless measured, general use requires changing that contract.

### B2 · `draft:D-DEV-INFORM-DONT-BLOCK1` · REDESIGN

**w74rC-6caxE-57.** The speakers at 103:51–106:01 describe a hypothesis and a plan. Avoid presenting two shipped implementations. D-LINT-TIERS1=A, D-LINT-WARNING-TIER1=A, D-6858-CRITERIA1=A, #6858 c2–3 and `diagnostics.md:111–127` already give the prototype its quick path. Tidiness permits run/dev/test. Check/build fail on tidy errors. Authorized warnings remain advisory unless explicitly denied, including on release. Preserve this exact matrix.

**Tiny job.** A valid price test and a broken receipt function share a package. Current check rejects the bad call. Separate workspace members already fan out and aggregate exits (`CLI/Host.jet:519–548,5907ff`). Roc’s proposal generates a panic for the bad branch. **Candidate A** keeps present package isolation and runs other valid members. **Candidate B, preferred only after proof**, also runs a selected price test if its entire necessary program is independently checked. Show one passed, one blocked with the original source diagnostic, whole invocation failed. If both depend on broken setup, neither runs. No false green.

**Why remove traps.** The driver already lowers some clean and trapped items in memory for a census and writes no binary (`Host.jet:1701–1715`). Executing these can perform writes before failure, change cleanup and error semantics, hide missing tests, or leak a defective artifact. A compiler-generated trap is not automatically an I2 or I3 violation. Letting codegen decide what was safe to run, misclassifying backend rejection, or giving one tier runnable invalid code would violate those boundaries.

Reuse ordinary sema, existing test isolation and one compiler. Require a complete clean dependency closure including initializers, generated items, dispatch targets, effects, grants, globals, fixtures and compile-time execution. Any uncertain edge blocks the affected unit. No execution of invalid code, stale artifact, build output, coverage credit for blocked tests, or automatic dev reload of invalid work. Preserve all diagnostics, exit 1 for user rejection, 101 for compiler failure. Compare time to first correct answer and extra analysis cost. If independent checked execution cannot be demonstrated cheaply, keep A. A new vote concerns only **whether a failed same-package check may still run independent tests**, never lax CI.

### B3 · `draft:D-CORE-V2-EVOLUTION1` · ATTACH-EXISTING

**yE5Tpp2BSGw-31 → #6860 c1–3**. #6068 c11/c13 is frozen migration history. D-API-SURFACE1, D-LANG-MIGRATE1 and `release-policy.md:35–93` already distinguish promise diffs, additive changes, edition-gated breaks and explicit migration. The post-1.0 guarantee awaits the owner’s boundary. D-BYTE-TRAITS2 addresses the concrete stdout regret.

**Tiny job.** A package depends on an old decoder and its effect contract. Go can opt into a v2 import. Jet should still build the supported old edition, show the precise promise delta, then migrate by explicit rewrite and edition selection. Check unchanged outputs and old imports, the new edition, and a mixed graph. If semantics genuinely differ, never auto-rewrite without proof. A second version namespace forks types, fixes and docs, conflicts with #6880 c1, and solves no exhibited migration failure. Independently evolving domain packages use normal package versions.

### B4 · `draft:D-TELEMETRY-OPTIN1` · REJECT

**yE5Tpp2BSGw-24** contradicts **D-TELEMETRY1=A, “Zero telemetry, forever”** and **#6939 c11**. The cited `Reference/network-policy.md:1–12,26–42` states the rule. `Tests/Guards/report.jet:5–18` checks documentation, not packet traffic. A user-requested operation may send only its necessary inputs. A user can inspect a local failure bundle and choose to share it. Neither grants standing usage collection. Do not add a consent prompt, identifier, background sender or opt-in exception. Retain the trust story as corroboration.

### B5 · `draft:package-git-hooks-and-staged-check` · REDESIGN

**J37YeB63LVI-06.** The missing capability is an exact index input. Jetpack already has `git_hooks_path` in `JetpackConfig.jet:513`, `EnvModel/Source/Environment/FactReaders.jet:231–234`, `TrustGate.jet:52–54`, `ComposeEnv.jet:577–594` and `ShellHook.jet:32–55`. The activated process receives Git’s hook path. D-ECO7 and #6937 c1–2/c7 own lifecycle and trust. D-MANIFEST-ONE1 and #5969 own the environment declaration’s eventual home in `package.jet`. #6934 owns build graphs. Git invocation stays with Git, activation with Jetpack, semantic checks with Jet. No second hooks table, global installation or automatic grant.

**Tiny job.** Stage `timeout: true`, then fix only the working copy to `timeout: 7`. A file-path check sees 7. Vite+ demonstrates a staged precommit gate, without proving this partial-file case. **A** uses the current trusted hook and an explicitly assembled snapshot. **B, preferred if needed**, lets the existing check pipeline consume the exact proposed commit snapshot. Both must fail on `true`, leave index and working copy byte-identical, then pass when 7 is staged. Only B’s public input selection would need a vote. First prove the job with existing project tools.

**Constraints.** Read the actual commit transaction’s index. `Core/Git/Git.jet:18–37` deliberately removes `GIT_INDEX_FILE`, so blindly calling its normal worktree helper may examine the wrong tree. Do not weaken that default. Bind checks to an immutable tree plus declared locked inputs. Include renames, deletions, generated inputs, manifests and semantic dependents. Fall back to the full staged project for uncertain reach. Handle unmerged entries and index changes explicitly. No implicit fetch, untrusted hook execution, auto-stage, stash, rewrite or loss of partial hunks. Existing hook conflicts must be visible. Keep CI authoritative outside the activated environment. Offer a separate reviewed repair under D-PLAN-LAW1 only if asked. Compare snapshot cost with full checks. If a small trusted job already suffices, retire B.

## 3 · All 19 proposed cards

Identifiers below omit the shared `draft:` prefix. Each row has one disposition. The five kept items are distinct jobs, subject to normal owner gates for changes to public contracts. For all five, retain a minimal example with expected output, boundary and failure cases, migration of existing callers where relevant, and applicable tier proofs. #3559 c1–3 inventories gaps and requires owning implementation work. It is not an owner for every unfinished Core function.

### C01 · `bounded-history-exploration` · KEEP-NEW-CARD

**GIL1i7oURWo-23. Find the shortest failing sequence in a small explicit state model.** Extend `Core/Testing/Testing.jet:1027–1108,1768–1780`. Today a strategy generates cases from a stream, then the campaign checks observations and shrinks mismatches. Neither #6060’s branch campaign nor #6703 c3’s kernel-model random traces provide bounded breadth-first coverage.

Start from month 11 with previous and next. A broken December rollover must return `next → next → 13`. Include an initial-state failure, repeated states, colliding hashes, deterministic tie order and a second model such as reserve/cancel. Use exact equality on the full state that determines future transitions and the invariant. Never collapse distinct histories using a partial observation. Count visited states, edges, depth and memory. Report exhausted, failed, or inconclusive on truncation, never a universal proof. Store parent links, reconstruct the shortest witness in the existing failure format, and replay before reporting. No implicit scheduler exploration, model language or new command.

### C02 · `card-grammar-fuzz-smith` · MERGE-INTO-EXISTING(#6060)

**w74rC-6caxE-33.** Use c5/c11/c14’s parser fixture, branch feedback and minimized replay, consuming #7036 c2’s grammar plan where built. `Core/Grammar/Grammar.jet:160–203,421–536` already derives parsing and scanning. Spend bounded choices on productive alternatives and recursive depth. Mix valid trees with targeted malformed inputs. Compare equal-budget deep branch reach, planted fault discovery and replay after shrinking against byte mutation. Well-formed text can still fail binding and types. Drop “any grammar” and the separate full compiler generator. **#7102 is frozen by owner order**, scoped to independent integer answers.

### C03 · `card-ice-flush-diagnostics` · REDESIGN

**w74rC-6caxE-46. Preserve completed reports when compilation also fails internally.** `CLI/Host.jet:3143–3159` already preserves test rows. At 5844–5857 and 5880–5886 a check renders diagnostics, then may replace its output with the ICE when there are no errors. A result containing errors plus an internal problem needs an explicit precedence test. `Driver/Pipeline.jet` already has `keep_going_flush`. No reproduced loss in the packet.

Inject one finished user finding and one subsequent controlled compiler failure for text, JSON and keep-going. Check each once, ordered, machine-readable and exit 101 for genuine compiler failure, with error-only and warning-only controls. If a reachable loss exists, repair the shared result projection at the stage boundary. No formatting from a signal handler, acquiring locks during a stop, exposing partial speculative reports or promising output after a hard process kill. #6752 is coverage, not an owner of mixed-result logic.

### C04 · `card-raw-uninit-poison` · REJECT

**w74rC-6caxE-49.** 0xAA is valid data and provides no portable access check. Filling memory can hide a real uninitialized-read detector, touch every page and change failure timing. Preserve E0420 and actual dev/hardened sentries (`spec.md:5279–5286`, `Runtime/Sentry.jet:1220`). Use genuine unwritten/read-after-write controls in sanitizer evidence. #4309 is frozen. No blanket fill or claim that every bad integer or pointer will fault.

### C05 · `card-static-deadlock-checks` · REJECT

**yE5Tpp2BSGw-30.** The evidence shows no missing ratified diagnostic. A potential lock cycle does not establish simultaneous reachability. Alias escape, task lifetime, closure, deadlines and cancellation change progress. Use the main-task and sender-lifetime control from finding 8, plus an order-dependent case for #6060 c14. No general proof claim, new check mode or default rejection.

### C06 · `comptime-top-level-run-block` · REJECT

**Gfx7e8WQKCk-49.** Reject as a repair under current entry rules. First prove 40 accepted and 41 rejected during preparation with the existing `#run` inside the entry (`Examples/Metaprogramming/Comptime/PrepBlock.jet`) and a prepared constant where the value is defined. #6899 can retain the example. If proximity still warrants module statements, an entry-semantics ballot must settle scope, imports, generated files, evaluation multiplicity and visibility of names after the block. No extra assertion keyword.

### C07 · `core-collections-enum-table` · REJECT

**Gfx7e8WQKCk-42.** For two player colors use the exhaustive case table (`spec.md:1113–1118`). Adding a player must catch the missing mapping. `s10_04_enum_reflect_len` fails on `.variants` on the installed build. `Set.jet:401–410` uses private roles. Neither substantiates a public, generic, constant-space ordinal mechanism. Backing integers may be sparse. Measure a real mutable total-table workload against the existing map before revisiting. Do not expose a compiler-only fast path or promise unchecked indexing.

### C08 · `core-color-hsv` · KEEP-NEW-CARD

**Gfx7e8WQKCk-45. Convert a normalized HSV value through the existing color type.** A small standard conversion for pickers, image transforms and game palettes. HSL lightness and HSV value differ. No second stored color engine, palette package or graphics binding. Follow `Color.jet:3–14,117–157,228–247`, share hue reduction after C11 and the existing clamp, alpha and rounding rules. Require red at 0° and 360°, blue at −120° with full saturation/value, grays with defined achromatic hue, black, alpha round-trip, nonfinite controls, and independent sRGB examples. Cross-check quantized round-trips. Low priority, keep separate from the numerical bug.

### C09 · `core-db-group-commit-writer` · MERGE-INTO-EXISTING(#6736)

**QGWKCaglSBI-06.** Attach a database throughput experiment to c4’s database cells. #6889 c1 owns pool checkout, reset and drain. #6894 c2 owns WAL recovery. Neither promises automatic cross-request batching. Compare individual commits and an **explicitly shared transactional batch** in an example, using the existing transaction API, bounded admission, one writer and count/time bounds. Same durability and authorization domains, ordered replies after commit, rollback results for every affected request. Exercise cancellation before and after admission, failed commit and recovery. Independent transactions cannot silently become all-or-nothing siblings. No public writer actor pending a measured benefit and an independent isolation contract.

### C10 · `core-debug-break-here` · REJECT

**Gfx7e8WQKCk-18.** `CLI/Debug.jet:6,560,585` and `DebugDap.jet:55–80` already give source breaks, conditions and log points. `Core/Debug/Debug.jet:17–44` describes a stop, not a resumable breakpoint. A native trap without a debugger can terminate the process while a browser may continue. Keep the test job “pause at this line, inspect x, resume” in the debugger. No target-dependent source primitive or implied ARM/web support.

### C11 · `core-math-fmod-nonneg` · KEEP-NEW-CARD

**Gfx7e8WQKCk-48. Repair cyclic reduction for finite values before adding names.** A precise second finding emerged. For `x = 2^60` degrees the exact integer remainder modulo 360 is **136**. Binary64 evaluation of `x - 360 * floor(x / 360)` gives **128** in an independent JavaScript arithmetic check here. `Color.jet:231` uses that expression. This is a reference counterexample to verify in Jet, not a Jet execution result.

Use `Math.jet:4581`’s existing exact signed remainder, then normalize for a finite positive period. Preserve ordinary signed `fmod`. Specify canonical zero, the near-period value that rounds up to the period, subnormals, invalid periods and nonfinite inputs. Keep Color’s existing nonfinite-to-zero boundary. Verify −7.5 with period 2 gives 0.5, both signs of 2^60, exact turns, adjacent values, and one independent periodic animation/angle example. Prefer one internal operation first. Reuse existing remainder vocabulary under #6880 c1 if a public operation earns its place. No second spelling for the same job.

### C12 · `executable-core-spec-oracle` · MERGE-INTO-EXISTING(#6955)

**FUP5dAbThvY-01/-03.** For c1–3 use a small table of normative inputs and independently justified outputs, stops or refusals. Reuse #6899’s runnable blocks for presentation. Plant a common-mode wrong result in the comparison fixture and ensure the expected-answer check fails even if all tiers agree. The 136° example is a useful first row. Running the production implementation as its own oracle cannot find that defect. Keep #6971’s pass comparisons distinct and leave #7102 frozen. Delete the proposed second interpreter and specification language.

### C13 · `http-multipart-body-parts` · KEEP-NEW-CARD

**Nffwh5uB-JQ-059. Send a file and repeated text fields in one bounded request.** The existing chained text builder already retains duplicates. The map helper cannot. `HTTP.jet:1048,3163–3181,3236`, `Client.jet:1615–1640,1881–1884,2008–2028` and `Net/Syntax/Multipart.jet:83` expose a text concatenation path beside an existing streamed upload path. D-HTTP-BODY1 governs one-shot consumption. #4776 is frozen and concerns Body representation.

Extend the ordered builder so every part uses one body with optional filename and media type. Send two tags plus a binary file with NUL and non-UTF-8 octets to an independent receiver. Require exact bytes/order, validated names and headers, safe delimiter handling across chunks, bounded memory, size accounting, short reads, cancellation and one close. Preserve current retry and redirect rules including bounded replay or explicit refusal when a consumed body cannot replay. Do not buffer a whole upload silently. Route text through the same framer, keep old goldens, and remove redundant concatenation.

### C14 · `http-server-keepalive-and-scalable-limits` · REDESIGN

**QGWKCaglSBI-03.** Connection behavior is observable and tested. D-HTTP-HANDLER-ENTRY1 assigns framing and limits to Core and routing to the web layer. It does not ratify a new reuse default. First record #6959 c13 load controls for plain/TLS, one/many peers, client reuse, bytes, errors, p95/p99, CPU, wall and peak RSS. Keep auth, durability, peer mix, deadlines and response work equal. Separate connection churn from SQL, framing and poller cost.

**Possible vote after evidence.** Send two sequential HTTP/1.1 GETs on one socket, second requesting close. Current Jet requires a reconnect. A keeps this default and allows bounded explicit reuse. B prefers bounded reuse for unambiguously framed healthy connections, then closes after reply two. Prefer B only if it wins under both ordinary and adverse mixes. Serialize responses, preserve leftover bytes, isolate request identity and authority, close on ambiguous framing, incompletely consumed body, shutdown, idle expiry or cap. Preserve upgrades, HTTP/1.0 boundaries and streaming cancellation. Test pipelined requests, slow peers and overload. Migrate both lifecycle fixtures intentionally. Tune admission separately under measured memory and fairness budgets. Do not hardcode 64k users or lift defensive defaults to win a demo.

### C15 · `infer-fixed-list-extents` · KEEP-NEW-CARD

**RIJtKO8Bywc-11. Infer a bare constant length during ordinary call inference.** The smallest implementation job with a clear normative mismatch. Re-run the four S03 cases from finding 11 on an identified integration compiler. Bind the declared numeric measure as the fixed-list element types unify. Reuse substitution, equality, conflict provenance and linear-work counters. No arithmetic solver, declaration-specific workaround or result-based overload search. Require `width(xs)` and `width<2>(xs)` both print 4. Keep `Packet<2>` working. Add inferred equal and conflicting repeated N, nested dimensions, N=0, explicit disagreement, erased dynamic length and unbound N. `WidthMismatch` currently only checks the explicit case. Exercise both checking routes and all applicable tiers. No matching open criterion found. #4601 supplies a scaling guard.

### C16 · `jetlsp-interactive-code-actions` · MERGE-INTO-EXISTING(#6903)

**NiiPvSdkVtk-01/-03/-04.** c5, c7, c12–13 and c20 own checked identity, capability negotiation, editor evidence and freshness. Use the already shipped extraction path (`LSP/CodeActions.jet:66–73,218–226`) to prove identical edits with and without deferred resolution. #6913 c2–3 consumes the same preview. Verify the negotiated client protocol before advertising a form extension. Preserve a useful one-shot fallback and normal completion of already started requests under D-LSP-CANCEL1. Never apply an edit to a different document revision.

A missing-method edit must derive exactly the unsatisfied signatures, modes, effects and errors. Reject ambiguous, generated or read-only targets. A signature change also needs checked call identities, preserved left-to-right evaluation and side effects, defaults, labels, function values and transactional preview with stale rejection. Keep these as distinct follow-on jobs if justified. The existing matrix does not authorize a new forms platform or promise either new feature.

### C17 · `repl-code-introspection-commands` · REDESIGN

**9YYbCQWnRDU-04/-10.** #6543 c1–4 is a latency and retention gate, **not** a command owner. `CLI/Repl.jet:253–257` exposes saving, history and types. `Reference/cli.md:145–168` already has code views by symbol and artifact. Today save a session and inspect the compiled script, which can differ from the interactive instance. First demonstrate a way to pass the selected successful turn’s exact specialization, tier and generation to that inspector. Reject stale or unavailable generations honestly. No re-execution of effects, implicit rebuild presented as observed code or retention on every turn. Compare time to see the actual multiply instruction with Julia’s interactive job. Only consider a command vote if selection cannot fit an existing entry point. Reject parallel disassemblers and two new aliases.

### C18 · `runtime-linux-io-uring-net-poller` · MERGE-INTO-EXISTING(#6502)

**QGWKCaglSBI-07.** c6 explicitly names this survey. Reuse `Docs/Research/2026-12-01-ten-x-per-domain-specialization-analysis.md:144–166`. Compare existing batched epoll, fewer copies/syscalls and a completion implementation only after attribution. Require task cancellation to retain kernel-owned storage until completion, exact-once retirement, descriptor reuse isolation, bounded pinned bytes, and identical errors, deadlines and fallback. Determine availability under the actual policy before selection. A trapping denial is not a recoverable runtime probe. Do not broaden grants. #6703 owns OS proof. No backend commitment from another program’s user count.

### C19 · `sibling-buffer-placement` · MERGE-INTO-EXISTING(#6980)

**Al6sU3CfkyQ-11.** Use c1/c4/c10–12 for a measured placement case. Three arrays, one proven lifetime, known final capacities. Compare ordinary construction, shared destination region and coalesced storage. Prove compatible alignment, ownership, failure and drop order, no escaped views, and no observable change to a custom allocator’s calls or refusal points. Preserve normal storage when any sibling grows, moves out or must release independently. #6314 c19–22 controls allocation behavior, #6567 leak freedom. `RawTableBuf` owns its whole block, which independently owned fields do not. No joint-reserve syntax or silent conversion to shared ownership.

## 4 · Strategic audit across the playlist

**No universal peer win is established.** A speaker’s experience, a language rule, a single successful alpha run and a matched peer result answer different questions. The corpus contains no common executable comparison across all named peers. Even a structural advantage needs the same job, equivalent guarantees and working implementations on both sides. Treat the following as defensible strengths and specific contests. Source IDs refer to the run’s merged claims and captured transcripts, not external release verification.

### Shipped witnesses and the limits of each comparison

| Job | Observed on the installed alpha | Where to defend the advantage |
|---|---|---|
| Grow a count, then deliberately constrain its width | `p03a_bigint_exact` prints 9223372036854775808 and 2^100. `p03b_i64_overflow` stops at the addition with a line, cause and fix, exit 70. | Combine Python-like ordinary integer reach with explicit machine bounds for the C++, Zig, Rust, Go, Jai and Odin workloads. Compare exact outputs, overflow location, code size and cost at the same width and safety level. No claim that those peers lack checked alternatives. |
| Change caller state through a callback without losing the access contract | S03 `Marked` writes 2 and 20 through fields. `Capture` prints 1. E0232 names missing write captures, E0233 rejects escaping writers. | Rust/Blood exclusivity, Jai closure visibility and C++ action-table jobs in one source model. Ask a reader to predict writes, ownership and an invalid escape. Fix the contradictory prose first. |
| Read two of five, release owners, keep an escaping result usable | `p01_lazy_iter` pulled exactly two. S03 `ReleaseDeferLifo` closes second then first. `v3_04_arena_context_run` reads 4 after closing an arena. | Go iterator, Python generator, Goose placement and Zig allocator tasks. Correct output alone cannot prove placement, absence of copies or leak freedom. Exercise early exits, failed creation and cancellation with allocation traces. |
| Track logical identity and accidental absence | `v4_03_slots_prelude` reads an inherited ID in a copied store, second removal and a divergent ID return null. `v2_06_json_merge_patch_3state` keeps Ada on omission and clears the name on null. | Preserve explicit logical-ID checks alongside borrow rules (Rust, Blood, C++). Compare Python patch handlers and Solid/ReactiveScript state changes on a deleted row and late answer. These two outputs cannot establish freshness, which finding 1 breaks. |

**Implemented in source, unexercised here.** Typed byte contracts, trusted hook-path activation, a shared editor footprint, retained-code inspection, coverage-guided testing surfaces and live read tracking are concrete starting points. They need working job proofs against Zig, Vite+, the Go tooling demonstration, Julia, Blood and Solid/ReactiveScript respectively. A missing command-line flag such as the failed `cli_mutate_probe` does not establish a missing feature when D-TEST-MUTFUZZ1 chooses a settings row.

**Ratified, incomplete or unverified.** D-LANES1/#4167 native and exact lanes, D-SOA-SITE1 and D-COLUMNS1/#6314 real columns, D-PLACE-DEFAULT1 and D-PLACE-RETURN1/#6980 destination placement, D-INVALIDATE1/#6554 automatic invalidation, D-TEST-MUTFUZZ1/#6060 and D-REPLAY-BUNDLE1 integrated replay, D-MANIFEST-ONE1/#5969 and #6795’s one-generator objective do not qualify as shipped wins. Individual supporting features can exist before the end-to-end promise holds.

### Seven high-leverage contests

Ranked by damage and reach first, then quality of evidence. A demonstrated peer workflow is a credible target. Whole-job speed leadership remains unmeasured here.

| Priority | Rival job and evidence | Jet response and decisive check |
|---|---|---|
| 1 | Solid/ReactiveScript’s source, derived value and action model makes temporal errors visible as a design problem (J3PGI4yqta4-027/-117). No proof that a rival solves this race. | Close finding 1, then replay the stale-reply, authorization and deletion scenarios across native and web. Compare final state, recomputation count, cleanup and time to first correct render, including invalidation during a hold. |
| 2 | Jai’s edit/build loop and Zig’s feedback goals (YqMbR9taT4o, XRxg7sOHOfE, w74rC-6caxE). Different source trees and hardware preclude a speed ratio. | Remove repeated preparation and ownership work within one compile. Share immutable inputs, retain one verifier and one emitter. Compare clean and edited game and service jobs with full checking and the same outputs. Record wall, RSS, cold start, executable size and interactive latency. Never count a cache hit as cold. |
| 3 | C/Go/Rust server demonstrations sustain many open clients and batch durable work (QGWKCaglSBI-01/-02/-03/-06/-07). Python’s upload example exposes convenient file parts (Nffwh5uB-JQ-059). | Repair SQL function parity, ship C13, isolate persistence, batching and JSON costs, then test C14. Match a real independent client and SQLite receiver with the same response bytes, permissions, durability, cancellation, limits and offered load. Report timeouts and rejected clients. |
| 4 | C++ and Jai retain array dimensions in typed code, Odin demonstrates enum-keyed lookup, Go demonstrates lane multiply-add (RIJtKO8Bywc-06/-11, Gfx7e8WQKCk-42, vkg9p3sEqT0-08). | C15 restores inference. Prove exhaustive mappings with existing case tables. Use one lane contract for scalar-reference dot products and the columnar particle case. Inspect actual loads and rounding, including tails and exceptional values. |
| 5 | Zig’s buffered helpers and single-lookup update pattern, Goose’s allocation discipline (w74rC-6caxE-04, CqjKPaO3VV4-014, QbreudgYgrw-05). | Fix region fit, measure stream boundaries and probe duplication, then remove confirmed work at its owner. Compare a pipe decoder and a grouping workload. Include short reads, custom sinks, collision-heavy keys, failed growth and peak retained bytes. |
| 6 | Julia inspects specialized code interactively, the Go/Dart/Gleam demo collects refactor choices, Vite+ checks a staged change (9YYbCQWnRDU-04/-10, NiiPvSdkVtk-01/-03/-04, J37YeB63LVI-06). | Make each tool consume the correct revision through existing engines. Test a redefined function, unsaved document changes and a half-staged file. Score time to the first **correct** edit or inspection, stale answers, undo integrity, p95 and memory. No new protocol before #6903’s current-version and cancellation checks. |
| 7 | Blood’s calendar exploration and Rust’s proposed executable rules (GIL1i7oURWo-23/-24, FUP5dAbThvY-01/-03). The latter is a goal. | C01 finds a shortest counterexample. C02 reaches deeper parser states. C12 catches common-mode errors. Require independent expected answers, replay, planted failures and honest bounded results. Do not generalize a finite search into a correctness theorem. |

**Evidence standard for all contests.** Pin versions, target, machine, inputs, outputs, tier, grants, safety, warmup, concurrency and resource ceilings. Run matched independent workloads, include negative controls, report each cell and every applicable peer separately. #6483 attributes costs, #6756 c1 makes either wall or peak-memory ratio ≥1 a failure, and hand-written assembly remains a reported ceiling. A capability with no matched peer stays unranked. Do not average away a loss, replace a hard peer, or compare a rival’s ecosystem library with only Jet’s compiler kernel.

### What to remove or avoid

1. **Delete duplicate generation under #6795**, including its dedicated allocator and tooling once equivalence and cost gates pass. Use pass selection for iteration speed. Keep the useful preparation worker, discard its obsolete dependency on a second generator.
2. **Keep one meaning for data.** Share the map/set deletion walk and existing probe result, one signed remainder kernel plus explicit cyclic normalization, one multipart framer, one SQL reader under #7036 c10. Retire the old column marker only with the approved cutover. Avoid a tiny-map representation, enum-only container and fixed-width method explosion without evidence.
3. **Keep one meaning for failure.** Preserve sema findings through compiler failures, checked arithmetic at every tier, existing deadlock reports, deterministic close and controlled replay. Avoid trap-built broken programs, poison-as-proof, optional safety, dummy frees and release-only undefined arithmetic. See the packet’s srX5vUTTZCA-08, f4xO24jOtt4-09/-12, CeLrnycAKkY-02 and c13F-uwUaqI-05.
4. **Keep one project and one tool surface.** No parallel version paths, Git hooks table, telemetry switch, REPL disassembler, embedded foreign debugger statement or independent editor transformation engine. Reuse D-PLAN-LAW1 for actual writes. Do not turn an observation from an ecosystem into a product-specific adapter.
5. **Keep claims small enough to disprove.** Remove “every peer”, “unbuffered”, “all diagnostics lost”, “one syscall per trait call”, “64k users”, and “zero-copy” from findings that lack the corresponding evidence. Preserve the packet’s adoption, productivity, proxy-attribution and visual-code gaps as unknown.

## 5 · Execution order for the morning report

1. **Correct the report and protect ongoing work.** Rebase the evidence description on Wave 20. Preserve existing integration and owner-directed migration sequencing. Resolve the publication gate separately. Record the #6798 c2 versus #6795 c2 conflict before adding any dependence on the old path. No competing scheduler or change of epoch.
2. **First correctness batch.** #6555 c6 forced interleaving → generation-safe publication → sustained-write and page/consumer checks. #6314 exact-fit case → corrected padding → failure-atomic allocator cases. C15 installed controls → integration reproduction → inference and conflict tests. #6899 callable prose can accompany its existing examples. Keep independent defects separable if a blocked proof would delay the others.
3. **Protect semantic truth.** #6894 c3/c5 SQLite function census → policy-scoped public query with operator detail → WAL/crash controls before any batching. #6955 independent known answers and C03 mixed-error injection are cheap ways to detect false greens. Verify the hue counterexample before choosing C11’s surface. C11 precedes C08.
4. **Concentrate performance work.** The Dec 30 compile-speed research note, Wave 20 lines 111–117, records JetCLI O0 T20 **30.219 s → 29.431 s**. Its subsequent planning trace attributes about 9.5 s to preparation and 10.35 s to bodies, IR, verification and registration together. These are separate observations, not promised savings. Follow the existing preparation and shared-work plan, measure again, and preserve #6795 c4’s no-increase instruction check on both jobs. Give #6483 fresh measurements before ranking old #6444, #6593 or #6543 figures. No sub-10% tail optimization while larger measured losses remain.
5. **Build only demonstrated extensions.** C13 can use the current file-body feed. C01 uses current history artifacts. #7036’s working plans precede C02. B1 and C09 feed measured cases. Persistent connections require the C14 owner choice before changing fixtures. Only after those results revisit C18, C19, tiled layout or any further transport work.
6. **Return only narrow unresolved choices to the owner.** B2 same-package independent testing, B5 exact index selection, C14 reuse default, and C17 same-generation inspection only if existing paths fall short. Require a current and proposed same-job witness, supported alternative, public contract review, failure examples and measured cost before any vote. Keep #4670, #4776, #4309, #6068 and #7102 frozen.

**Proof and landing boundary.** This review supplies no closure evidence. For implementation, record the batch compiler identity, exact command, output and applicable tiers. Use focused cases and goldens first, then the canonical lander’s repo-wide `jet check --keep-going` and `jet test Compiler --profile guards` against baseline. No new failures, no weakened criteria, no claim of completion from a source inspection.

