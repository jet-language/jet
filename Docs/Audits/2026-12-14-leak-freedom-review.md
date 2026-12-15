# Leak freedom is structural: design review (2026-12-14)

Card G4 #6567 ("Leak freedom is structural: safe Jet cannot leak", P0, ready).
This is the pre-build design review that AGENTS.md ("Design review before
build") requires. Findings are dated evidence, read in the review worktree at
dev `743ace5c7a0` ("dev: Batch-21 …"). They are not live status. Open
criteria: c1, c2, c3, c7. Verified: c4, c5, c8–c13. c6 moved to #6543 c5.

Ratified terms this review must honor (read with `tower why show`):
D-LEAK-GATE1=A (opt-in `--checked-alloc`, structured versioned result,
missing means not clean, the ownership verifier stays mandatory, Core's
internal unsafe code does not exempt safe callers, real Shared edges, web
stays open), D-EXIT-TASKS1=A, D-RETAIN-BOUND1=A (the witness frees globals,
memo stores and task results before it counts), D-CHECKED-BUILD1=A,
D-ZERO-LEAKS1=A, D-SHARED-CYCLE1=C, D-MEMREF-LIFE1=A, D-CONC-JOIN1=A,
D-GROUP-CANCEL1=A, D-CANCELMODEL1=C.

---

## 1. Grounded current state

### 1.1 The ownership verifier exists, but nothing calls it

- `Compiler/JetIR/Source/VerifyOwn.jet` (1207 lines) is a forward dataflow
  pass over one function's IR slots.
  - Rules: `own.leak`, `own.double_drop`, `own.use_after_move`,
    `own.overwrite`, `own.branch_skew`.
  - Lattice: UNINIT, LIVE, DEAD, MAYBE, IMMORTAL, BORROWED, UNSAFE.
  - Entry points: `ir_verify_own_module` (l.203) and `ir_verify_own_assert`
    (l.268), which panics with "internal compiler error: IR ownership
    verification failed in {pass}".
- **No production caller.** A repo-wide grep finds `ir_verify_own*` only in
  that file and in `Compiler/JetIR/Tests/VerifyOwn.jet`. Those 8 unit tests
  (l.167–339) use IR built by hand, not lowered IR. No driver, CLI, web, wasi
  or eval route runs the verifier. `Tests/Cases/IRVerify/` does not exist, so
  c1's proof filter `IRVerify/leak_shapes_negative_control` matches nothing.

### 1.2 The verifier's model is unsound in ways that hide exactly this card's bugs

| Location | What it does | Consequence |
|---|---|---|
| `ir_verify_own_param_is_consumed` l.187–199; used by `ir_verify_own_state_new` l.316–321 | Treats a param as consumed when the callee body Drops/Closes/Moves/Returns it | Circular. A callee that forgets to drop a taken param is classed as *borrowing*, so its leak disappears. This is the bug class of the Core.rows moved/lent mask defect in the card log. |
| `.Drop | .Close` l.920–944 | No finding when the state is BORROWED or IMMORTAL | Dropping a `Load`ed field of a live owner (a real double free) passes. |
| `.Return` l.842–854 | Checks only DEAD reads | Returning a BORROWED value as owned passes. The caller then frees memory it does not own. |
| `.Load` l.952–966, `Store` l.981–997 | Load yields BORROWED; Store moves into untracked memory | Heap and aggregate member ownership is not tracked, and drop glue completeness is never checked. |
| `CallIndirect` l.1121–1145, `CallRuntime` l.1146–1194 | Never consumes arguments. Runtime results are classed by name: `_into`, `_retain`, three hard-coded borrow names, `#copy<`/`#clone<`/`#unique<` | Every new runtime route is silently misclassified. There is no single source of truth shared with the builder. |
| `ir_verify_own_copy_bytes_has_fixup` l.587–609 | Decides move vs copy for `CopyBytes` by looking up to 16 instructions ahead for a fixup | Spacing decides correctness. A fixup 17 instructions away flips the verdict. |
| Loop fixed point, `loop round < 3` l.697 | Caps iteration at 3 rounds | Not guaranteed to converge, so loop-carried leaks can be missed. |
| Unsafe detection l.141–142, l.1148–1155 | Keyed on `jet_rt_sentry_scope_enter/leave` CallRuntime | See 1.3: the marker is missing in release builds and in Core. |

### 1.3 The unsafe-region marker depends on the profile

`Compiler/JetIR/Source/BuildSentry.jet`:

- `ir_checks_sentries` (l.27) is `!checks.release || checks.harden`. It does
  not mention `checked_alloc`.
- `ir_unsafe_scope` (l.45–52) emits no gate when `!p.sentries`.
- `ir_sentry_function_gate` (l.59–66) skips Core `#Unsafe` functions
  (`module_is_core`).

So a verifier keyed on sentries would treat user `#Unsafe` as safe in every
plain release build and raise a false ICE. It would never see Core
`#Unsafe` bodies as unsafe. The runtime witness provenance has the same
defect: `jet_rt_leak_provenance_record` (LeakWitness.jet l.166–169) reads the
user gate at `thread_base()+128..168`. Under `--release --checked-alloc` no
gate is ever entered, so every intentional user `#Unsafe` leak is reported as
a safe leak. A grep of `Compiler/JetIR/Source` for `checked_alloc` finds no
term that forces sentries on.

### 1.4 The builder discharges ownership by hand at hundreds of sites

- `Compiler/JetIR/Source/Build.jet` `IRBuilder` (l.157–381) carries separate
  ad hoc ownership mechanisms: `fresh`, `closes`, `places`, `moved`,
  `part_closes`, `lent`, `statement_guards`, `handovers`, `defer_entries`,
  `cleanup_skips`, `transactions`, `moving` and `assert_held_fresh`.
- A temporary is "fresh" only when a site sets the bit: `ir_fresh_temp`
  l.4571, `ir_release` l.4597–4603.
- Counted across `Compiler/JetIR/Source/*.jet`: **367** hand writes of
  `b.fresh[…] = true|false` in **34** files, **425** `ir_release(` calls,
  **179** `IROp.Drop` emits and **13** `ir_disown(` calls.
- The default is therefore "leaks unless a site remembers to release". The
  2026-11-05 census (about 1170 of 4715 golden rows leaking, 507 of them real)
  and the per-family fixes in c3 (f2ba7d34bf for fresh temporaries) are the
  symptom.
- Path joins: `ir_own_states` l.4310, `ir_meet_paths` l.4355,
  `ir_join_owned` l.4366. The guard `Tests/Guards/ir_branch_ownership_join.jet`
  is a syntactic census of these helpers, not a semantic check.
- `Compiler/JetIR/Source/DropEarly.jet` moves String drops to the last use at
  every level, comptime included. That is after any `ir.build` check could
  run.
- The entry skips its drops (`ir_entry_ending` l.3665–3667 →
  `jet_rt_process_entry_return`, `Compiler/JetRuntime/Source/Main.jet`
  l.97–99). It skips them unless `alloc_check_witness_on()`. The checked heap
  therefore runs code the unchecked heap does not, and entry double drops are
  only observable under `--checked-alloc`.

### 1.5 Coverage of each pipeline route

| Route | Where | IR check today |
|---|---|---|
| O0 fast path (`jet run` and `jet dev` default) | `Compiler/JetCLI/Source/CLI/Host.jet` `jet_cli_native_o0` l.2312–2341. `fast_o0` is true when `level <= 0 && !opt_verify && !stress` (l.2242). | **None** |
| O1/O2 | `jet_cli_native_optimize` l.2281–2305 | One `ir_lint_module(…, "ir.opt")` after optimizing. No ownership rules. |
| `jet emit --ir` | `Emit.jet:98` | `ir_lint_module("ir.build")` |
| Core library and runtime images | `CoreLibrary.jet:188`, `Request.jet:677` | lint |
| Comptime batches | `Compiler/JetEval/Source/IR/Native.jet` `jet_eval_native_load` l.700 | **None.** The `Lint.jet` header l.47–53 claims eval lint exists; no call does. |
| Web, WASI | `BuildWeb.jet:72`, `BuildWasi.jet:46` (ICE census) | lint/census only |

The ICE mechanism is `jet_cli_ice_trap` (Host.jet l.1278). It records a
census row and traps the function, and `jet_cli_ice_census`/`_report`
(l.1294–1306) exit 101. It is the right sink for I2.

The case kit forces `JET_OPT_VERIFY=1` (`Compiler/JetTestKit/Source/Exec.jet`
l.266, l.312). **No case exercises the fast O0 emitter**, which is the
default path users run.

### 1.6 The runtime witness and the suite gate

- **Witness on/off:** `alloc_check_witness_on` (`Alloc.jet` l.3351) is
  `alloc_check_tracking==1 && perf_samples_fd<0`. **Profiling silently turns
  the witness off.**
- **Missing image:** `alloc_check_witness` (l.3781) returns with no report
  when `image==0`. It reports on stderr only, and the exit status is
  unchanged.
- **Reachability is conservative:** `alloc_check_witness_walk` (l.3831) is a
  Boehm-style scan. Roots are writable PT_LOAD segments, the thread registry
  and TCBs, three harness roots, and blocks tagged `LINKED_BEFORE` or
  `_REPORTED`. Any pointer-shaped word keeps a block alive, so stale words
  hide leaks: List spare capacity, map tombstones, dead stack words. This
  contradicts D-RETAIN-BOUND1=A, whose technical text has the witness
  *free* globals, memo stores and task results before counting.
- **Fixed tables:** `LeakWitness.jet` l.31–44 caps handles at 2048,
  provenance at 4096, Shared cells at 2048 and the cycle scan at 1024. They
  fail in silent and mixed directions:
  - A full handle table leaves `target = -1` and skips registration
    (l.412–447), so a foreign-handle leak goes unseen.
  - A full provenance table drops the record (l.186–229), so a user
    `#Unsafe` block is reported as safe. That fails closed, but the result is
    not marked invalid.
  - The cycle scan stops at 1024 cells and 16 edges per cell, and returns 0
    cycles when its workspace map fails (l.907–916).
  - Shared edges are inferred from pointer-shaped words, not from real
    ownership edges, so D-LEAK-GATE1's Shared-cycle term is unmet.
- **Package tests are structured and fail closed.**
  - `jet_rt_test_checked_sweep` (`TestHarness.jet` l.196–232) sets
    `TEST_FLAG_CHECKED_SWEEP` only when the sweep completes.
  - `jet_cli_native_test_records` (`NativeTests.jet` l.192, l.237) rejects a
    checked record without that flag.
  - Records reach the test image through the internal
    `ENV_JET_NATIVE_TEST_RECORDS_PATH` (`EnvironmentNames.jet` l.359;
    `BuildTests.jet` l.871). This is existing plumbing worth reusing.
- **Programs run by the golden and cases suites have no structured result.**
  - The kit only forwards the flag: `kit_steps_with_checked_alloc`
    (`Steps.jet` l.1134–1209). It silently returns argv unchanged for web
    targets, C sources and help/verify verbs, so those rows pass as
    "unchecked" without saying so.
  - A grep of `Compiler/JetTestKit/Source` finds no consumer of witness
    output.
  - Leak cases assert by stderr absence (for example
    `Tests/Cases/Leaks/lowering_families_leave_zero_leaks_under_checked_alloc.case`,
    `stderr: !~ "live at exit"`). A witness that never ran passes these
    cases. That is exactly "missing means clean", which D-LEAK-GATE1 forbids.
- **Existing proofs:**
  - `Tests/Cases/Leaks/` holds 24 cases.
  - `Tests/Cases/Memory/` holds `leak_witness_*` (4),
    `checked_alloc_direct_double_free`, and
    `per_test_checked_alloc_reset_sweep`.
  - `Tests/known-failing.tsv` has no row naming 6567 or "leak".

### 1.7 Spec gaps

- `Docs/Spec/philosophy.md:33-34` states the promise.
- `Docs/Spec/spec.md` §"Unbounded stores and retention audits" (l.4866–4874)
  scopes it to unreachable memory and E0221/`Shared.Weak`.
- The spec does not state the verifier contract, what the witness result
  means, or the unwind rule for a dropped Task handle.

---

## 2. Strongest existing solutions

Sources read this session: the Swift Ownership SSA doc and the Clang
LeakSanitizer doc. All other sources are cited from their published form and
were not re-fetched.

| System | Mechanism | What Jet should take | What Jet must not copy |
|---|---|---|---|
| **Swift OSSA** (swiftlang/swift `docs/SIL/Ownership.md`; `LinearLifetimeChecker`) | Every SIL value has an ownership kind (None/Owned/Guaranteed/Unowned). Every operand is a lifetime-ending or non-ending use. The verifier checks "exactly one lifetime ending use along all reachable program paths, preventing leaks and use-after-frees". | Ownership is **data on values and operands**, never inferred from callee bodies or names. Verify against declared conventions (`@owned`/`@guaranteed` params). | Full SSA-ization, which was a multi-year migration in Swift. Jet's slot IR can carry modes without becoming SSA. |
| **Rust MIR** (rustc-dev-guide "Drop elaboration"; `rustc_mir_build/.../scope.rs`; `rustc_mir_dataflow` move paths) | MIR building *schedules* a drop for every local and temporary in its scope, and unwind edges come from the same scope tree. Drop elaboration uses move-path dataflow and drop flags to turn the schedule into exact drops, partial moves included. | **Default-drop by construction**: a temporary is dropped at its scope end unless provably moved. Move paths give per-field ownership (the missing Load/take model). | Rust does *not* guarantee leak freedom: `mem::forget` is safe and `Rc` cycles leak. Jet's promise is stronger, so it also needs the runtime witness and E0221. |
| **Koka Perceus** (Reinking, Xie, de Moura, Leijen, PLDI 2021) and **Lean 4** (Ullrich & de Moura, "Counting Immutable Beans", IFL 2019; Lean `IR.ExplicitRC`, `IR.Checker`) | One dedicated pass inserts every dup/drop from explicit owned/borrowed parameter facts, and the pass is proved "garbage free". Lean checks the result with an IR checker. | One insertion point and one checker, both reading the same parameter-mode facts. | Inferring borrowed params (Lean) is fine *only* when the inference result is recorded as a fact both sides read. VerifyOwn's body inference is consumed only by the checker, which is circular. |
| **Zig** (`std.testing.allocator`, `std.heap.DebugAllocator`/GPA) | The test allocator records every allocation exactly. Anything still live at `deinit` fails the test, with an allocation stack. No reachability guessing. | **Exact counting after teardown** beats conservative scanning. Run D-RETAIN-BOUND1's "free globals/memo/task results, then count" literally. | Zig has no ownership, so the check is purely dynamic. Jet keeps the static verifier as the proof and the witness as the bug finder. |
| **LLVM LeakSanitizer** (clang.llvm.org/docs/LeakSanitizer.html) and **Valgrind memcheck** (definitely/indirectly/possibly lost, still reachable) | Conservative scan from globals, stacks, TLS and registers at exit. Suppressions and `__lsan_disable` regions. | Direct/indirect leak attribution, and "still reachable" as a separate class (which matches D-RETAIN-BOUND1). | Suppression files and disable regions are exactly the "flag-shaped exemption" D-LEAK-GATE1 forbids. The conservative scan is a false-negative source and must not be the verdict. |
| **seL4 translation validation** (Sewell, Myreen, Klein, PLDI 2013); **CompCert** validated register allocation (Rideau & Leroy, CC 2010) | Validate each compiler output instead of proving the compiler correct. | c1 is translation validation of an ownership property. The validator must be independent of the transformation and run on *the IR that is selected*. | Full machine-checked proof is out of scope. |
| **Swift `async let`** (SE-0317), **Trio nurseries**, **Kotlin structured concurrency** | A child task bound to a scope is implicitly canceled *and awaited* when the scope exits, unwinding included. | The recommended answer to the open Task-handle-on-unwind question (§5, B1), consistent with D-GROUP-CANCEL1=A. | Go's unstructured goroutines (`uber-go/goleak` checks for stray ones after the fact). |

---

## 3. Unified single-mechanism architecture

There is one source of truth, **ownership facts recorded in IR**, produced
once from sema's checked signatures and read by three consumers: the builder
(to emit drops), the verifier (to check them) and the witness (to attribute
provenance). Nothing infers ownership from names, from callee bodies or from
instruction spacing.

### 3.1 Ownership facts in IR (`Compiler/JetIR/Source/IR.jet`)

Add columns to `IRFunction` and `IRModule`. These are internal IR data, not
user syntax.

- `param_mode: [U8]` per parameter: Lend, Write or Take. This mirrors the
  checked `x` / `^x` / `^^x`.
- `result_mode: U8`: Owned, View (a `from` return) or Immortal.
- `copies: [Int]`: the instruction indexes of `CopyBytes` that copy (source
  stays live), written by `ir_copy_fixup`. An unlisted `CopyBytes` over an
  owned row is a move. This deletes the 16-instruction lookahead.
- `unsafe_ranges: [Int]`: pairs of instruction indexes recorded by
  `ir_unsafe_scope`, by `ir_sentry_function_gate` and by Core `#Unsafe`
  bodies, **whether or not `p.sentries` is set**. Sentry emission becomes
  one consumer of this fact instead of being the fact.
- Runtime route modes. The per-argument lend/take and result
  owned/borrowed/immortal masks for every `CallRuntime` symbol come from the
  rows that already feed the builder: the RuntimeInterface `^^` bindings and
  the Core.rows masks checked by `Tests/Guards/runtime_leaf_exports.jet`.
  `CallIndirect` reads the modes of its function-type signature row.
- `IRLint` checks that the facts agree with the checked types.

### 3.2 Builder: one obligation ledger, default drop

- Replace the `fresh` bit protocol with a statement-scoped obligation ledger
  in `IRBuilder`.
  - `ir_fresh_temp` registers an obligation.
  - Consuming operations discharge it: a call argument with Take mode, a
    store into an owner, a return, a bind or a move.
  - `ir_stmt` end and every exit edge (`ir_unwind_scopes_to`, stop polls,
    `ir_emit_return`) drop undischarged obligations in reverse order.
- `b.fresh` becomes a derived view of the ledger for the migration and is
  deleted at cutover.
- The 367 hand writes turn into discharges or are deleted. This is Rust's
  scheduled-drop discipline. It makes the root fix for the fresh-temporary
  family structural instead of per site.
- `IRBuilder.lent`, `moved`, `part_closes` and `handovers` fold into the same
  ledger as move paths (base slot plus member offset), so partial takes are
  explicit. This closes the Load-then-Drop hole without a heuristic.

### 3.3 Verifier: an independent checker over the facts

`VerifyOwn.jet` rewritten to read facts only:

1. Param initial state comes from `param_mode`: Take means LIVE and must be
   discharged; Lend/Write means BORROWED. Delete
   `ir_verify_own_param_is_consumed`.
2. Dropping, moving or returning-as-owned a BORROWED value is
   `own.double_drop` or `own.use_after_move`, unless it goes through a
   recorded move path whose base is then partially dead.
3. `CallRuntime` and `CallIndirect` consume exactly their Take arguments.
   Results take `result_mode`. Delete every `_into`/`_retain`/name helper.
4. Loops iterate to a true fixed point. The per-slot lattice has finite
   height, and guards widen to 0 after one change. Delete the 3-round cap.
5. Drop glue completeness. For every type row with a drop, the glue must
   discharge exactly the owned members its `IRMember` layout lists.
6. State is a bitset over the dense index of owned slots, not per-slot
   `[Int]` clones. Functions with no owned slots are skipped (already done).
7. Findings go to `jet_cli_ice_trap`: exit 101 under I2, never a user
   diagnostic (I3: sema still owns the user checks).

**Wiring.** One call, `ir_verify_own_module(m, "ir.build", threads)`, right
after IR building on every route. The IR builder entries are
`ir_build_program` (`Build.jet:2448`), `ir_build_all` (`Build.jet:3036`,
called from `Emit.jet:82`), `ir_build_tests` (`BuildTests.jet:109`, via
`Host.jet:2152`), `ir_build_library` (`BuildLibrary.jet:322`),
`ir_build_core_library` (`BuildCore.jet:240`), the comptime builder
`ir_build_roots_in` (`Build.jet:2559`, called from JetEval `IR/Values.jet:117`)
and the `ir_build_waves*` entries (`BuildWaves.jet:89/106/119/219`). The
routes are:

- the native program, both the fast O0 path and the optimizing path;
- test images;
- web and wasi;
- comptime batches before `jet_eval_native_load`;
- Core library and runtime images;
- `jet emit --ir`.

A new `Tests/Guards/ir_verify_routes.jet` guard fails if any caller outside
tests of any IR builder entry listed above (`ir_build_program`,
`ir_build_all`, `ir_build_tests`, `ir_build_library`,
`ir_build_core_library`, `ir_build_roots_in`, `ir_build_waves*`) lacks a
verify call. Keying on `ir_build_program` alone would let a route skip the
verifier while the guard stays green. That is the I9 structural proof: one
IR, one checker, every tier.

**Post-optimization.** DropEarly runs at every level, and inlining,
scalar replacement and return-slot passes rewrite drops. A second check
point, at the per-function selection boundary (the IR that is actually
selected, after DropEarly), closes the gap that remains after `ir.build`.
Stage it after a zero-false-positive census (§5). Until then, run it after
every pass under the existing `opt_verify` control.

### 3.4 Runtime witness: exact, structured, fail-closed

1. **Exact verdict.** At checked exit, after D-EXIT-TASKS1's cancel and
   drain:
   - run the same world reset `jet test` uses (globals, Shared holders, memo
     caches, task results);
   - then count every live block allocated after runtime init that is not
     user-`#Unsafe` provenance and not owned by a named abandoned task.
   That count is the verdict. The conservative walk only attributes
   (direct vs indirect, sites).
2. **Structured record.** Append one versioned record (`witness` v1) through
   the existing native-test records channel. Fields:
   - schema version and a complete flag;
   - live safe blocks and bytes, live unsafe blocks, unreleased handles,
     Shared cycles (from real ownership edges registered at
     `Shared`/`Weak` construction), abandoned tasks, double-drop seen;
   - a truncated flag.
   The record is written even when every count is zero.
3. **Fail closed.** The record is *invalid* (never clean) when:
   - `image==0`;
   - profiling took the perf fd (`perf_samples_fd>=0`);
   - any table overflowed (handle, provenance, Shared, scan);
   - the workspace map failed;
   - the process died before writing.
4. **Provenance from IR.** `--checked-alloc` forces the gate entry and
   leave for user `#Unsafe` ranges (from `unsafe_ranges`) in every profile,
   release included. Core `#Unsafe` keeps its caller's gate, which matches
   D-LEAK-GATE1's operation-level provenance.
5. **Fewer false negatives.** Checked builds poison vacated List and Map
   capacity and freed slots, so stale words stop keeping blocks alive.
6. **Release builds carry nothing.** A guard checks that a release image
   links no `jet_rt_leak_*` or `alloc_check_*` witness symbols.
7. **Web.** Either the same runtime witness over wasm linear memory (one
   meaning) or an owner-ballot I9 exception. It is never silently skipped
   (§5, B2).

### 3.5 The suite gate

- For every native step that ran a checked program, `JetTestKit` reads the
  witness record.
  - A missing or invalid record fails the row.
  - A live safe block fails the row at its tier (o0, o1, o2).
- Steps the kit cannot check (web, C sources) are counted and printed as
  `unchecked`, not passed.
- The stderr-absence assertions in `Tests/Cases/Leaks` and
  `Tests/Cases/Memory` are migrated to record assertions and the old
  `!~ "live at exit"` form is deleted (greenfield).
- `jet test` steps keep the per-test sweep flag, which is already structured.

### 3.6 Checking the invariants

- **I1:** the static proof plus the dynamic bug finder.
- **I2/I3:** a verifier finding is always exit 101; sema stays the only
  source of user diagnostics.
- **I4:** no new user diagnostic. The verifier's rule names are internal ICE
  text.
- **I5:** examples are not needed for an ICE-only checker. The witness
  record shape is shown by `Memory/leak_witness_*` goldens.
- **I6:** no new dependency.
- **I7:** no new syntax.
- **I8:** one mechanism replaces 13 builder ad hoc mechanisms and the name
  heuristics.
- **I9:** one IR check on every route; the web witness goes to ballot.
- **No new flags or environment variables:** this reuses `--checked-alloc`,
  `opt_verify` and the native-test records path.

---

## 4. Adversarial attack matrix

| # | Claim attacked | Attack | Evidence | Mitigation |
|---|---|---|---|---|
| A1 | "A verifier exists" | It is never called | grep: no caller outside `VerifyOwn.jet` and its tests | Wire it on every route, with the `ir_verify_routes` guard |
| A2 | "The checker is independent of the builder" | Consumption is inferred from callee bodies, so a forgotten drop becomes "borrow" | `VerifyOwn.jet` l.187–199, l.316–321 | `param_mode` from sema (3.1) |
| A3 | "Drop-once is checked" | A double free of a Loaded member passes | Drop handler l.920–944 ignores BORROWED | Move paths plus rule 3.3.2 |
| A4 | "Returned values are owned" | A borrowed value returned as owned passes | `.Return` l.842–854 | `result_mode` |
| A5 | "Runtime calls are modeled" | Name heuristics; a new route is misread | l.1121–1194 | Route modes shared with `runtime_leaf_exports` |
| A6 | "Loops converge" | The 3-round cap leaves a stale header state | l.697 | True fixed point with widening; a test with a 4-deep loop-carried leak |
| A7 | "CopyBytes is understood" | A fixup 17 instructions away flips the verdict | l.587–609 | `copies` column |
| A8 | "#Unsafe is exempt, only #Unsafe" | Release builds drop gates, Core never has them, and `--release --checked-alloc` mis-attributes provenance | `BuildSentry.jet` l.27, l.45–66 | `unsafe_ranges` independent of sentries; checked-alloc forces gates |
| A9 | "It runs on every compile at O0" | The fast O0 path runs no lint, and the kit forces opt_verify so no case covers fast O0 | Host.jet l.2242, l.2312–2341; Exec.jet l.266, l.312 | Verify at `ir.build` before the O0/opt fork; a kit row family without `JET_OPT_VERIFY` |
| A10 | "It runs on every tier" | Comptime batches are never linted, and the Lint.jet header claims otherwise | `Lint.jet` l.47–53; no lint call in JetEval | Wire the eval route; fix the header |
| A11 | "Lowering is verified, so the output is" | DropEarly and other passes move drops after the check | `DropEarly.jet`, all levels | Check at the selection boundary (staged); per-pass under opt_verify meanwhile |
| A12 | "Leaks are fixed per family" | 367 hand `fresh` writes leave the default at leak | §1.4 counts | Obligation ledger with default drop (3.2) |
| A13 | "0 live at exit proves no leak" | The conservative scan keeps blocks alive through stale words | `alloc_check_witness_walk` l.3831 | Exact count after world reset; poisoning; the walk only attributes |
| A14 | "A missing result is never clean" | Profiling disables the witness, `image==0` returns silently, and stderr-absence cases pass | Alloc.jet l.3351, l.3781; Leaks case | Versioned record; invalid means failure |
| A15 | "Overflow is invalid" | A full handle table silently skips registration, and cycle-scan workspace failure returns 0 | LeakWitness.jet l.412–447, l.907–916 | A truncated flag makes the record invalid; size tables dynamically outside the tracked heap |
| A16 | "Shared cycles have real edges" | Edges are pointer-shaped words | LeakWitness.jet l.898–938 | Register edges at Shared/Weak construction and store |
| A17 | "Web is not silently passed" | The kit returns argv unchanged for web | Steps.jet l.1152–1203 | Count `unchecked`; ballot B2 |
| A18 | "Checked equals unchecked behavior" | The entry runs drops only under the witness, so an entry double drop is only visible when checked | Main.jet l.97–99 | CI runs both modes (D-LEAK-GATE1). Whether entry drops may run only under the witness is a contract choice this review does not make: owner ballot B4 (§5.4) |
| A19 | "A dropped task handle cannot leak or dangle" | On unwind, `jet_rt_native_task_drop` drops state with no cancel and no drain, so the child may outlive frame borrows (I1, not only leaks) | Card log owner question | Ballot B1 (recommend cancel+drain) |
| A20 | "The ICE is harmless to users" | A false positive turns every valid program into exit 101 | I2 | Census to zero findings over all corpora before flipping to ICE (5.2) |
| A21 | "Bootstrap is safe" | The stage-2 self-build runs the new verifier over the compiler's own sources; any finding bricks `dev` rebuilds. Worse, Stage B (the ledger cutover) can over-drop: an over-drop is a use-after-free inside the stage-2 compiler that builds the next compiler, and a zero verifier census does not detect it | `jet build --profile dev Compiler -- --rebuild-core` | Stage A report-only; Stage B lands only after a checked-allocator self-build plus a stage-2 → stage-3 fixpoint (identical output); Stage C flips to ICE only after the compiler census is zero (5.2) |
| A22 | "Compile speed is unaffected" | Per-construct state clones are O(constructs × slots); settled comptime bodies may reach 64M instructions (`IR_BUILD_SETTLED_INSTRUCTION_BUDGET`) | Build.jet l.4556; VerifyOwn state | Bitsets over owned slots; record `jet perf` self-build cost on the card (architectural: recorded, not gated) |
| A23 | "The negative control proves catching reverted fixes" | Hand-built IR tests do not prove lowered IR is caught | Tests/VerifyOwn.jet l.167–339 | Build the 2026-11-05 shapes from source, then delete the fix's Drop (3.3, §5) |

---

## 5. Verdict and binding cutover

**Verdict: build, with redesign.** The card's goal is sound, and the parts
built so far (c4/c5/c8–c13, the per-test sweep, the double-free trap) are
worth keeping. But c1 cannot close on today's `VerifyOwn.jet`. It is dead
code, and its model hides the very leak classes the card targets. c7 and c2
cannot close on a conservative, stderr-only witness. The fix is one
mechanism: ownership facts in IR, consumed by a default-drop builder, an
independent verifier and a fail-closed witness.

### 5.1 Binding cutover table

| Action | Path | What |
|---|---|---|
| Modify | `Compiler/JetIR/Source/IR.jet` | Add `param_mode`, `result_mode`, `copies`, `unsafe_ranges`; route-mode table on `IRModule` |
| Modify | `Compiler/JetIR/Source/Build.jet`, `BuildOwn.jet` and the 34 files with `b.fresh` writes | Obligation ledger; delete `fresh`, `lent`, `moved`, `part_closes` and `handovers` as separate mechanisms at cutover |
| Modify | `Compiler/JetIR/Source/BuildSentry.jet` | Record `unsafe_ranges` always; `ir_checks_sentries` is also true when `checked_alloc` |
| Rewrite | `Compiler/JetIR/Source/VerifyOwn.jet` | Fact-driven rules 3.3.1–7; delete the name heuristics, the lookahead and the 3-round cap |
| Modify | `Compiler/JetIR/Source/Lint.jet` | Facts-vs-types agreement rule; fix the stale eval claim at l.47–53 |
| Modify | `Compiler/JetCLI/Source/CLI/Host.jet` (`jet_cli_native_o0`, `jet_cli_native_optimize`, the shared build step, the `ir_build_tests` route at l.2152), `BuildWeb.jet`, `BuildWasi.jet`, `Emit.jet` (`ir_build_program` and `ir_build_all` at l.82), `CoreLibrary.jet`, `Request.jet`, `Compiler/JetEval/Source/IR/Native.jet`, `Compiler/JetEval/Source/IR/Values.jet` (`ir_build_roots_in` at l.117), and every production caller of `ir_build_library`, `ir_build_core_library` and `ir_build_waves*` | Call the verifier at `ir.build`; findings go to `jet_cli_ice_trap` |
| Modify | `Compiler/JetCLI/Source/CLI/InspectDecisions.jet` (calls `ir_build_program` at l.126), `Compiler/JetCLI/Source/CLI/DebugCompile.jet` (calls `jet_cli_native_optimize` at l.1011) | Same verifier call on these inspection and debug routes; findings go to `jet_cli_ice_trap` |
| Modify | `Compiler/JetCLI/Source/CLI/EmitAsm.jet` (l.397–407), `Compiler/JetCLI/Source/CLI/InspectMemory.jet` (l.156–166) | ICE-census consumers: verifier findings join the `JetDriverIceRow` census and print through `jet_cli_ice_census` |
| Modify | `Compiler/JetIR/Source/DropEarly.jet` and the opt pass driver | Stage D check at the selection boundary |
| Modify | `Compiler/JetRuntime/Source/Alloc.jet`, `LeakWitness.jet`, `TestHarness.jet`, `Main.jet` | World reset then exact count; v1 record; invalid on profiling, `image==0` or overflow; dynamic tables; real Shared edges; poisoning |
| Modify | `Compiler/JetTestKit/Source/Steps.jet`, `Exec.jet`, `Golden.jet` | Consume witness records; an `unchecked` tally; a row family run without `JET_OPT_VERIFY` |
| Migrate | `Tests/Cases/Leaks/*.case`, `Tests/Cases/Memory/leak_witness_*.case` | Record assertions; delete the stderr-absence form |
| Add | `Tests/Guards/ir_verify_routes.jet` | Every production caller of `ir_build_program`, `ir_build_all`, `ir_build_tests`, `ir_build_library`, `ir_build_core_library`, `ir_build_roots_in` and `ir_build_waves*` verifies |
| Add | `Tests/Guards/release_image_no_witness.jet` | A release image links no witness symbols |
| Add | `Compiler/JetCLI/Tests/VerifyOwnNegativeControl.jet` | Source-built 2026-11-05 shapes: zero findings, then deleting the fix's Drop gives `own.leak` at the shape's line. Uses `ir_build_program` as in `OnceFnEndToEnd.jet`. |
| Add | `Tests/Cases/IRVerify/leak_shapes_negative_control.case` | Runs the test above; one step per census family |
| Add | `Tests/Cases/IRVerify/` siblings | Borrowed double drop, borrowed return, 4-deep loop-carried leak, CopyBytes far fixup, release `#Unsafe` exemption, Core `#Unsafe` caller not exempt |
| Add | `Tests/Cases/Memory/leak_witness_record_*` | Zero record present; profiling gives invalid; overflow gives invalid; `--release --checked-alloc` provenance; `jet dev` record equals `jet test` record |
| Modify | `Docs/Spec/spec.md` §memory | Verifier contract (ICE), witness result meaning; the entry-drop behavior under checked builds only as ballot B4 decides it |

### 5.2 Bootstrap staging

Each stage is one batch, under the heavy-job lock, with no new flags or
environment variables.

- **Stage A, report only.**
  1. Land the IR facts and the rewritten verifier.
  2. Call it only from `jet emit --ir` and `opt_verify`. Both already print
     lint findings.
  3. Run a `--keep-going` census over every corpus: golden, cases, Examples,
     Core, and the compiler self-build.
- **Stage B, ledger.** Cut the builder over to the obligation ledger. Fix
  each census family under c3, one `Leaks/` case per shape. Delete `fresh`.
  This is the riskiest stage: an over-drop introduced here is a
  use-after-free inside the stage-2 compiler that builds the next compiler,
  and the verifier census (which looks for missing drops) does not catch it.
  Landing proof for this batch, before it lands:
  1. a checked-allocator (`--checked-alloc`) self-build of the compiler,
     clean;
  2. a stage-2 → stage-3 fixpoint: the stage-3 compiler built by stage 2 is
     identical to stage 2.

  A zero census at Stage C does not replace this proof.
- **Stage C, ICE.** Once the census reaches zero, wire every route and flip
  findings to `jet_cli_ice_trap`. Rebuild with
  `jet build --profile dev Compiler -- --rebuild-core`. The stage-2
  compiler must verify its own sources clean.
- **Stage D, post-optimization.** Add the selection-boundary check after its
  own zero census.
- **Stage E, witness.** The v1 record and the kit gate, then the full
  checked and unchecked o0/o1/o2 suites, then the checked compiler over Core
  and the compiler (c2, D-ZERO-LEAKS1), then 9 REPL turns flat.

### 5.3 Acceptance proofs per criterion

| Criterion | Proof |
|---|---|
| c1 | `IRVerify/leak_shapes_negative_control` plus siblings; `ir_verify_routes` guard; fast-O0 rows without opt_verify |
| c2 | Kit fails on a missing or leaking record at o0/o1/o2; checked `jet check` and `jet build` over Core and the compiler record zero; `Repl/repl_core_data_query_plans_and_typed_joins` flat across 9 turns |
| c3 | `--filter leaks/` one case per family; full suites show zero leak rows |
| c7 | `Memory/leak_witness_*`: exact zero, double-drop failure, `jet dev`/`jet test` parity, release-image guard |

Each needs the close gate: repo-wide `jet check --keep-going` and
`jet test Tests/Guards`.

### 5.4 Gaps that need an owner ballot

- **B1.** What a dropped, unjoined Task handle does on unwind. This is the
  card's open owner question, and it is an I1 safety issue as well as a
  leak.
  - Options: (a) cancel and drain (structured, Swift `async let`, consistent
    with D-GROUP-CANCEL1); (b) refuse any handle that an unwind can drop
    (stricter than D-CONC-JOIN1, with high false-refusal cost); (c) today's
    detach, which conflicts with I1.
  - Recommendation: (a).
- **B2.** Web witness.
  - Options: (a) build it over wasm linear memory, one meaning, recommended;
    (b) an I9 exception ballot. D-LEAK-GATE1 keeps it open until decided.
- **B3 (only if wanted public).** A Core-readable live-allocation counter.
  Recommendation: none public. Tests read the witness record, and the VmRSS
  fallback in leak cases is deleted.
- **B4.** Entry drops under the witness only. Today the entry runs drops
  only under the witness (`Main.jet` l.97–99), so an entry double drop is
  visible only in checked builds (A18). Whether that divergence between
  checked and unchecked behavior is acceptable is a contract choice, and no
  ratified ruling read for this review settles it.
  - Options: (a) run entry drops in every build, so checked and unchecked
    behavior agree (one meaning; costs exit-time work in release);
    (b) keep witness-only entry drops and document the divergence in the
    spec, with CI running both modes (D-LEAK-GATE1).
  - Recommendation: (a), unless a `jet perf` measurement shows the exit
    cost matters.

### 5.5 Gaps for new card criteria

These are proposed for the orchestrator to attach. Workers do not write to
Tower.

- **N1** IR ownership facts (`param_mode`, `result_mode`, route modes,
  `copies`) agree with checked types, proven by a lint rule and a guard.
- **N2** `unsafe_ranges` does not depend on sentries, and `--checked-alloc`
  forces provenance gates in every profile.
- **N3** The witness verdict is an exact count after world reset, as
  D-RETAIN-BOUND1's technical text requires.
- **N4** Witness table overflow or workspace failure gives an invalid
  record.
- **N5** Profiling with `--checked-alloc` gives an invalid record, never a
  silent clean.
- **N6** The case kit has a row family that exercises the fast O0 emitter.
- **N7** Comptime eval batches are verified; the `Lint.jet` header is fixed.
- **N8** The kit tallies web and C steps as `unchecked`, never passed.
- **N9** The selection-boundary check after optimization (Stage D), with its
  compile-time cost recorded via `jet perf` on the compiler self-build.
- **N10** The builder ledger replaces the hand `fresh` protocol (zero
  `b.fresh[…] =` writes outside the ledger), proven by a guard.
