# Design review: `#Assert(vectorized)`, named vectorization blockers and the read-only optimization advisor (#7021 c1–c5)

Date: 2026-12-14. Epoch G7. Branch `dev` at `743ace5c7a0` (Batch-21).
Reviewer role: principal compiler-optimization architect.
Scope: every criterion of Tower card #7021, "`#Assert(vectorized)` on a loop fails the
build and names what blocked vectorization" (P2, planning, feature). That includes c5,
the read-only optimization advisor added on 2026-12-14.

The review was done read-only. No build was run, nothing was measured, and nothing was
written to Tower or to any repository. Every line number below was read at
`743ace5c7a0` in this session. Only the proposal document the card cites was not: it
is an uncommitted local note, tracked on no branch (`git ls-files --error-unmatch`
fails and `git log --all` shows zero commits for it), so its line numbers are marked
"(uncommitted)" and the passage this review relies on is quoted in §1.

## 0. Verdict

**CONDITIONAL GO, with a NO-GO on c2 as currently worded.** The card rests on a
premise the code does not support.

The card body says "auto-vectorization by default (D-SIMD3)". At this commit the
native backend has **no general loop vectorizer**:

- `IROp` has no vector operation (`Compiler/JetIR/Source/IR.jet:103-155`).
- Every loop sema proves is reported as "lowered scalar" (`IR.jet:505-537`).
- The only SIMD a loop can reach is one of three idiom leaves (sum, count, fill) that
  the O1/O2 `reduce` pass substitutes after optimization
  (`Compiler/JetIR/Source/OptReduce.jet:365-417`).
- The web tier declines every one of those leaves (`Compiler/JetWeb/Source/Web/Leaf.jet:283-285`).
- O0, `jet run`, `jet dev` and comptime do not run the pass.

So "fails the build when the loop is not vectorized at O2" would fail on nearly every
loop a user writes, the proposal's own `blend` example included. The failure would
also name an IR-level reason of the form "the Loop holds a {op}", where {op} is an IR
operation name (a `Call` is one instance), with no source line.

The design below keeps the card's goal and makes every criterion provable without
violating I3 or I9:

1. **Sema certifies; lowering is obliged by construction.** Sema decides whether a
   loop is vectorizable and names every blocker with its span. A certified, asserted
   loop that native O1/O2 lowers scalar is an internal compiler error (exit 101, I2).
   The intent matches `#Inline(Always)` (`Compiler/Prelude/Markers.jet:193-208`): a
   guarantee that sema refuses when it cannot be kept. The analogy holds only if
   lowering keeps the guarantee by construction. The reduce matcher does not: it is a
   heuristic over optimized IR, and some of its declines depend on facts sema cannot
   see (§5.4). Ballot **B7** therefore decides how lowering keeps the obligation; the
   recommendation is that lowering emits the certified row's leaf directly. It is not
   E2128's shape, which runs a private O2 pipeline inside `jet check`.
2. **One capability table** of the loop shapes × element types the native lowering
   implements. Sema reads it to certify and JetIR reads it to lower. Today the table
   holds the reduce-leaf rows. A general vectorizer (a separate card) widens it. Until
   then, an eligible loop with no row is reported honestly as the blocker "Jet has no
   vector lowering for this shape yet".
3. **One advisor.** This extends `jet explain checks`. It adds the loop verdicts,
   the `why`/`fix` text that `KeptChecks` already computes, and pre-link
   disassembly rows from the same compile. It does not add a new command.

Owner gates (§6.1): **B1** spelling and home (`#Assert(vectorized)` against
`#Policy(vectorize)`, which #6520 c2 already owns), **B2** what "vectorized" means
while there is no general vectorizer, **B3** where the check lives (I3), **B4** tier
semantics (I9), **B5** the advisor command surface, **B6** Float reductions, **B7**
how lowering keeps a certified loop's obligation (constructive lowering against a
proved matcher precondition).

Phase A (§8) may start once B1, B2, B3 and B7 are ratified. Phase B may start after B5.

## 1. Method

**Card and decisions.** The review ran these commands:

- `node Tools/Tower/tower.mjs card show 7021 --json`, and the same for 6520, 4167,
  4168, 6970, 2261 and 6973.
- `decision show` for D-SIMD3, D-SIMD1, D-LANES1, D-DENY-COST1, D-SPEED-SIMDCHECK1,
  D-CODE-INSPECT1, D-CHECK-DEPTH1 and D-UB-BOUNDARY1.
- A keyword sweep of `card list --json` and `decision list --json` (338 decisions) for
  vectorization, SIMD, lanes, kept checks and advisor terms.

**Proposal (uncommitted local notes).**
`Docs/Proposals/2026-11-24-greenfield-language.md` is not tracked on any branch: P24 at
650-658 (uncommitted) and the worked example at 2034-2077 (uncommitted). P24 reads, in
full:

> P24. Cost and vectorization assertions (Tweak). Language: `-[!Mem.Alloc, !Dyn]>` on
> a function, and `#Assert(vectorized)` on a loop. Jet today: Six cost denials
> (D-DENY-COST1); auto-vectorization by default (D-SIMD3). Change for Jet: Add a
> vectorized assertion that fails the build and names the blocker. Why: Performance
> intent survives refactors.

The quote is proposal text, not Jet: `#Assert(vectorized)` is an unratified spelling
(B1), and `!Dyn` is not a registered effect at this commit (`Dyn` appears in
`Compiler/JetFoundation/Data/Syntax/` only as a math-layout type name). The cited
review, `Docs/Audits/2026-11-24-greenfield-language-review.md` (likewise uncommitted
local notes, on no branch), has no P24 section; a grep found no match.

**Sema:** `Compiler/JetSema/Source/Sema/LoopFacts.jet` (all 258 lines).

**Foundation:**

- `Compiler/JetFoundation/Source/AST/Statements.jet`: 38-98 (policy enums) and
  110-120, 226-234 (`AutoVectorizationFacts`).
- `Compiler/JetFoundation/Source/Policy/Policy.jet:1-91`.
- `Compiler/JetFoundation/Source/Registry/CLICommands.jet:173-220, 502-509, 684-702, 751+`.
- `Compiler/JetFoundation/Data/Syntax/Markers.jet:4-7, 26, 35` (the marker-name rule,
  `RULE_PREFIX`, `MARKER_INBODY_SEPARATOR`).

**JetIR:**

- `IR.jet`: 94-178, 354-403, 505-550.
- `OptReduce.jet`: 330-420, 541-950 (every decline reason).
- `Opt.jet`: 1-199.
- `KeptChecks.jet`: 23-170, 193-321.
- `BuildExpr.jet:2313-2409` (`ir_range_loop`).
- `BuildRoutes.jet`: 1788-1800, 5378-5415.
- `RuntimeRoutes.jet:180`.
- `X64Select.jet`: the SSE scalar-float comment at 3132 and the CPU probe at
  1331-1336, 1690.

**Backend:**

- `Compiler/JetBackend/Source/X64/`: `IntSum.jet`, `Count.jet`, `Fill.jet`.
- `Compiler/JetWeb/Source/Web/Leaf.jet:250-313`.

**Driver:**

- `Compiler/JetDriver/Source/Driver/PolicyChecks.jet:30-242`.
- `Compiler/JetDriver/Source/Driver/Pipeline.jet`: 9139-9168 and 9399-9438.
- `Compiler/JetDriver/Source/Driver/Identity.jet:541, 1261` (grep for `capture_cost_report`
  and `cost_report` only).

**CLI** (`Compiler/JetCLI/Source/CLI/`):

- `ExplainChecks.jet` (203 lines).
- `EmitAsm.jet`: 104-214, 359-433.
- `InspectDecisions.jet`: 109-228.
- `InspectCode.jet` (1010 lines).
- `InspectChoices.jet`.
- `Lint.jet:166-235`.
- `Perf/LineCosts.jet`.

**Prelude:**

- `Compiler/Prelude/Markers.jet`: 34-47, 117-142, 182-237.
- `Compiler/Prelude/Diagnostics.jet:18816-18844` (E2128).

**Core:**

- `Core/Math/Math.jet:8613-8643` (the `F64x4` lane struct over `[Float#4]`).
- A grep of Core and the Prelude for a `zip` method: none found.

**Tests:**

- `Tests/Cases/LoopProofs/checked_loop_proofs_reach_the_range_loop.case`, with its
  `.out` and fixture `main.jet`.
- `Tests/Cases/HotLoopChecks/*` (listing only).
- `Tests/Cases/SimdWitness/*` (listing only).
- `Tests/UI/policy_checks_forbid.stderr`.

**Spec and docs:**

- `Docs/Spec/spec.md:130-145`.
- `Docs/Spec/Reference/metaprogramming.md:1554-1578`.
- `Docs/Spec/Reference/cli.md:144`.
- Greps of `Docs/Spec` for `#Scalar`, `checks: .Forbid` and vectorization: none
  found, apart from `Reference/Surfaces/r-surface.json:314`.
- `Docs/Research/declarative-jet-2026-10-31.md:464, 485-501, 656`.

**Registry search for a free code:** `E2129` does not occur in
`Compiler/Prelude/Diagnostics.jet`, `Compiler/JetFoundation/Source/Registry/` or
`Docs/Spec/`. A repo-wide grep timed out and was not repeated, so the worker
re-verifies the code before using it (§7, X4).

## 2. Verified current state

### 2.1 What "vectorized" means today: three reduce leaves

- **The pass.** `ir_opt_reduce_loops` (`OptReduce.jet:368-417`) runs in the "reduce"
  pass at O1 and O2 and visits every `IROp.Loop` of an optimized function. A loop is
  replaced by a hand-written leaf when it matches one of three families:
  - int sum (`JetBackend X64/IntSum.jet`, SSE2);
  - count (`X64/Count.jet`, SSE2);
  - fill (`X64/Fill.jet`, `rep stos`).

  The kinds are `IR_REDUCE_SUM`=0 through `IR_REDUCE_FILL_INTS`=9.
- **The outcome is free text with no source position.** It is pushed as
  `"{what} reduction {fn}: vectorized"` or `"…: declined ({reason})"` (l.409, 412).
  `"-"` means "not a candidate" and gets no note. The note carries the function name
  only, although `IRFunction.code_line[at]` (`IR.jet:371-375`) holds each Loop's
  source line and inline site.
- **Decline reasons** (l.586-950, about 30 strings) are IR vocabulary. Some examples:
  - "the Loop holds a {op}" (645): any IR operation the matcher does not accept, named
    by its IR op name; a `Call` is one instance;
  - "the List's data changes in the Loop" (680): an alias or dependence;
  - "the element is not a whole Int word" (649): a type;
  - "a fault test the run does not rule out" (741, 749): a kept bounds or overflow check;
  - "an exit other than the index test" (716-719): an early exit;
  - "the index does not step by 1" (688);
  - "a slot lives past one pass" (782).

  None of these is a user-facing sentence, and none names a source span.
- **The Int sum leaf can bail out.** Its result is a sentinel, 2^62, which is never an
  inline Int. The scalar Loop after the leaf then runs (`Leaf.jet:283-285`). So
  "vectorized" for an Int loop already means "a vector fast path plus a checked scalar
  fallback".
- **The web tier** maps every reduce leaf to that sentinel, so each Loop always runs
  scalar (`Leaf.jet:285`).
- **The IR has no vector operation.** `IROp` (`IR.jet:103-155`) contains `Add` … `Sqrt`,
  `IntBig` and `StreamStore`, and nothing else. Scalar Float uses SSE scalar
  instructions (`X64Select.jet:3132`). The x86-64 baseline is SSE2 (`X64Select.jet:1690`).
  A general vectorizer therefore needs IR vector ops, packed encodings and XMM/YMM
  value allocation. That is a separate, large body of work (§6.2, C-a).
- **Lane types are plain structs.** `F64x4` and the other lane types are Core structs
  over fixed lists (`Core/Math/Math.jet:8622-8643`). Nothing in the IR lowers them to
  packed instructions.

### 2.2 Sema's loop proof (`LoopFacts.jet`)

- **What it proves, and for what.** The header (l.1-21) states the contract: "That fact
  is the only one JetIR's range loop reads (ir_range_loop); lowering never re-derives
  eligibility." This is the right one-source-of-truth shape. Today it is used only
  to drop bounds checks.
- **When it is skipped.** `sema_loop_facts` (l.62-81) returns early for a `#Scalar`
  function. It visits only `ForRange` and `Range`. `CountedLoop`, `ForIn`, `While` and
  `Loop` are skipped with no record (l.78).
- **Which ranges it reads.** `sema_loop_range_facts` (l.85-100) requires:
  - no step;
  - Int-literal bounds;
  - `0 <= low`;
  - `high < SEMA_LOOP_EXTENT_LIMIT` (l.103).

  `loop i in 0..<dst.len()` (the proposal's example) gets no facts.
- **Failures lose the reason.** Any failure returns `None` with no reason (l.86-93,
  98), so a blocker cannot be named. Inside the scan, `.Call` clears `effect_free`
  (l.250). `MethodCall`, `IndirectCall` and other unread nodes set `readable=false`
  (l.254), and that discards the whole record.
- **The verdict booleans** are `early_exit`, `effect_free`, `independent` and
  `aliasing_free` (l.45-58). They are carried in `AutoVectorizationFacts`
  (`Statements.jet:226-234`): `element_type`, `no_aliasing`, `no_early_exit`,
  `effect_free_body`, `no_cross_iteration_deps`, `extent: Int?`, `proven_indexes: [Int]`.
- **Copies of the struct.** It sits on `LoopHead.For.auto_vectorization` (l.114) and
  `StmtKind.ForRange/Range/CountedLoop.vectorization`. An `AutoVectorizationFacts{`
  literal is built in only two places: `LoopFacts.jet:99` and the generated
  `Compiler/JetCodec/Source/BodyCodec.jet:7917`. The value is carried through:
  - the generated codecs `Compiler/JetCodec/Source/BodyCodec.jet:7139-7150, 7310-7335,
    7589-7592` and `SyntaxCodec.jet:6198-6222`. Both files say "do not edit" and are
    regenerated with `jet Compiler/Toolchain/BodyCodec/Main.jet --write`;
  - whole-value copies that need no edit when a field is added:
    `Compiler/JetSema/Source/Sema/BodyFlatten.jet:659-661, 1245-1247`,
    `Compiler/JetSema/Source/Sema/InlineModules.jet:2314`,
    `Compiler/JetSema/Source/Sema/Registration/Derives.jet:3085`,
    `Compiler/JetFoundation/Source/AST/Remap.jet:657` and
    `Compiler/JetFoundation/Source/AST/Views.jet:4437`.
- **The case pins it all.** `Tests/Cases/LoopProofs/checked_loop_proofs_reach_the_range_loop.case`
  checks the exact row text, including `lowered scalar` for every loop. It also checks
  that `#Scalar` records no proof and that a `return` inside the body records no row.
  Its fixture comment calls the facts "sema's checked loop proof (AutoVectorizationFacts)",
  so the type's name already misdescribes what it is used for.

### 2.3 The IR's copy of the loop proof

- **The record.** `ir_range_loop` (`BuildExpr.jet:2313-2409`) pushes an `IRLoopProof`
  (l.2388-2398) and uses `proven_indexes` to drop bounds checks. The type's doc
  (`IR.jet:505-511`) says "A loop lowers one scalar round per index".
- **The rows.** `ir_loop_proof_rows` (`IR.jet:528-537`) renders each proof as one
  string ending "…; lowered scalar, proven accesses {recorded}, unchecked {lowered}".
  The rows are taken **before** the optimizer runs (`InspectDecisions.jet:131`, then 135).
  The proof row and the reduce outcome for the same loop are therefore two unjoined
  strings. One is keyed by `file:line`, the other by function name only.

### 2.4 The optimizer report

- `IROptReport` (`Opt.jet:106-151`) holds:
  - `reduced` and `reductions_declined`;
  - `reductions: [String]`;
  - `steps`, `text_lengths`, `dumps` and `lint`.
- `ir_opt_report_text` (l.157-165) renders the reductions in text.
- `jet inspect decisions --json` leaves out `reduced`, `reductions_declined` and every
  reduction note (`InspectDecisions.jet:156-185`). Its `loop_proofs` field carries the
  pre-optimization strings.

### 2.5 The E2128 precedent: `#Policy(checks: .Forbid)`

- **When it runs.** `jet_driver_enforce_checks_policy` (`PolicyChecks.jet:50-163`) runs
  in the **check** stage (`Pipeline.jet:9159`) and after every non-Doc compile
  (`Pipeline.jet:9429-9435`). For each module that declares the policy it moves the
  sema tables into `ir_kept_checks_analyze` (`KeptChecks.jet:238-315`).
- **How it builds.** That function builds its own program with
  `IRChecks{…, keep: true}` and `release_program: false` (l.259, 298). It optimizes
  with a fixed `ir_opt_options(2)` (l.300), whatever level or profile was asked for,
  then classifies kept sites.
- **What it skips.** It skips every generic function, every owner-binder function and
  every intrinsic (l.277). A generic function under `#Policy(checks: .Forbid)` is never
  checked.
- **What it reports.** E2128 (`Diagnostics.jet:18816-18844`, `Jet.ForbiddenCheckKept`).
  The output has the shape this card wants (`Tests/UI/policy_checks_forbid.stderr`):
  - a primary label on the kept site;
  - a secondary label on the policy;
  - Why: from `IRKeptSite.why`;
  - Fix: from `IRKeptSite.fix` (`KeptChecks.jet:23-170`).
- **Conflicts.** The mechanism conflicts with **I3** ("codegen … never probes the
  backend for user errors"). It also conflicts with **D-CHECK-DEPTH1=C**, which is
  ratified: "Keep check sema-only … Build lowers and verifies before emission". It is
  a third O2 pipeline, beside the build's own and `inspect decisions`'.
  Copying it for vectorization would add a fourth.

### 2.6 The read-only readers that exist

| Reader | Source | Compile it uses | What it gives | Gap for this card |
|---|---|---|---|---|
| `jet explain checks FILE[:LINE] [--json]` | `ExplainChecks.jet` (203 lines) | `jet_cli_emit_compiled` (l.90; `EmitAsm.jet:371-409`): checked, lowered and optimized at the request's options, pre-link, not linked or run | `JetCLIExplainCheck{line, category, kind, function, inlined_from, count}` (l.32); envelope `explain.checks` (l.202) | Drops `IRKeptSite.why/fix`, although it calls `ir_kept_site_kind` (l.129). No loop rows, no code rows |
| `jet emit --asm [--symbol S]` | `EmitAsm.jet` | the same compile | source-mapped pre-link listing from `x64_listing` with the per-function line table (l.148-188) | none: this is the decoder the advisor reuses |
| `jet inspect decisions` | `InspectDecisions.jet` | its own `ir_build_program` plus `ir_optimize_module_measured` at `jet_cli_native_level(build)` (l.114-139) | opt report, pre-opt loop-proof strings, masked branches | JSON omits reductions; loop and reduce outcome unjoined; no spans |
| `jet inspect code` | `InspectCode.jet` (1010 lines) | none: it reads retained artifacts (receipt, `--artifact`, `--build`, `--run --generation`) | asm, disasm, mir, backend-ir and bridge views with status (available, stale, expired, …) and per-row source lines | identity-checked final code, but from a different compile than `explain checks` |
| `jet explain --cost FILE` | `Lint.jet:166-235` | sema cost report, tier `shared-tir` | typed cost sites, `explain.cost` | sema tier; `jet perf view` consumes it as a child (`Perf/LineCosts.jet`) |
| `jet inspect choices` | `InspectChoices.jet` | opt report | automatic choices (inlining), locked by `#Inline(Always)` | precedent: a locked choice fails the build in sema (E0917-E0919, E1016, E1017, E1021) |

D-CODE-INSPECT1=A ("Inspect exact generated code without exposing backend failures")
governs any code view. The advisor therefore labels pre-link code as pre-link. It
joins final-linked code only through `jet inspect code`'s identity rules.

### 2.7 Markers, policy keys and syntax registration

- **Marker names live in the Prelude.** `Compiler/JetFoundation/Data/Syntax/Markers.jet:4-7`
  states the rule: marker names are not syntax; each marker is a struct of
  `Compiler/Prelude/Markers.jet` (`MARKER_SOURCE`), the one marker registry. The
  Data/Syntax file holds only `RULE_PREFIX "#"` (l.26) and the in-body separator
  `MARKER_INBODY_SEPARATOR` (l.35). There is no `Assert` marker, and no marker site
  is specific to a loop. The sites in use include `.Statement`, `.Block`,
  `.Function`, `.Method` and `.Expression`.
- **`#Policy`** (`Markers.jet:34-47`) has:
  - sites `[.Package, .Module, .Function, .Method, .Block, .Statement]`;
  - `inherits: true` and `resolution: .Tighten`.

  A statement application is a `.Block` scope over that one statement
  (`metaprogramming.md:1564-1570`, `spec.md:136-138`). Policy keys are spelled in
  `JetFoundation/Source/Policy/Policy.jet:6-54`, not in `Data/Syntax`. `PolicyKey`
  (`Statements.jet:47-69`) has `Checks` but no vectorize or no-alloc key.
  `PolicyValue` (l.76-90) has `Enabled`, `Forbid` and others.
- **`#Scalar`** (`Markers.jet:223-230`, sites `[.Function, .Method]`) says: "Native
  auto-vectorization is the safe default". That is **false** at this commit (§2.1).
  It also disables sema's bounds proofs (`LoopFacts.jet:62-65`), which goes beyond
  "keeps scalar codegen". D-SIMD3 put the opt-out "on fn or block"; the registry has no
  block site.
- **`#Pre`** (`Markers.jet:117-129`) exists on functions and methods. Its struct is
  `Pre { condition: Value, message: String }`, so a message is required; the example
  `Examples/ErrorsAndEffects/Contracts/PreBreach.jet:5` writes
  `#Pre(cents > 0, "cents must be positive")`. A `zip` method was not found in Core or
  the Prelude, although the proposal's hint suggests `dst.zip(src)`.

### 2.8 Tiers

| Tier | Runs `reduce` | Vectorizes a loop today |
|---|---|---|
| O0 / `jet run` / `jet dev` | no | no |
| comptime | no (shared runtime, no optimizer) | no |
| O1 native | yes | reduce leaves only |
| O2 native | yes | reduce leaves only |
| web | the pass runs, the leaves decline (`Leaf.jet:285`) | no |

The selector is x86-64 only (`IR.jet:94-96`).

### 2.9 Float and Int exactness

- **Float.** The language's own order for `xs.sum()` and an `acc + x` fold is a fixed
  8-lane tree. Item i goes into lane `i & 7` and the lanes combine as
  `((l0+l1)+(l2+l3))+((l4+l5)+(l6+l7))` (`BuildRoutes.jet:5378-5415`). It is emitted as
  scalar adds through a frame lane array. A hand-written `total += xs[i]` loop has
  sequential semantics, so vectorizing it would change output, which I9 forbids.
- **Int.** Jet `Int` is inline with promotion; the 2^62 sentinel marks the slow path.
  Every Int loop needs the vector-plus-fallback form that IntSum already uses.

### 2.10 Decisions, cards and docs

- **D-SIMD3=B**, ratified 2026-08-27: "Auto-vectorize by default, plus a complete
  portable lane family". Its technical note targets rustc/LLVM ("Codegen emits loops
  in shapes LLVM can vectorize"). Card #2261, done, met it on that backend (c2, c4).
  The native backend that replaced it does not meet it. That is code conflicting with
  a ratified requirement, a defect to card (§6.2, C-a).
- **D-LANES1=A** (#4167 c1, verified): one generic lane type. #4167 c2 ("runs at the
  native width") is open.
- **D-CPU-DISPATCH1** (#4168, ready): the "chosen at load time" lanes in the proposal
  example depend on it.
- **D-DENY-COST1=A**: cost denials as effect rows (`!Mem.Alloc`, `!Mem.Check`, …).
  These are transitive call-graph facts, not a loop-lowering fact, so not the home
  for this card.
- **D-UB-BOUNDARY1=A**: a check is removed only by a written `#Unchecked` inside
  `#Unsafe`. A "safe" hint never proposes either.
- **#6520 c2, open:** "`#Policy(no_alloc)` and `#Policy(vectorize)` fail the build
  with a registered diagnostic naming the line that broke the promise." This is the
  **same fact** as #7021 c2 under a different spelling. #6520 c3 also sets the
  syntax-row and grammar proof for whatever spelling wins.
- **Spec and reference.** `Docs/Spec` has no vectorization section and no `#Scalar` or
  `checks: .Forbid` entry. `Docs/Spec/Reference/cli.md:144` documents `inspect code`
  but not `explain checks` or `inspect decisions`.
- **Proposal (uncommitted).** P24 says "on a loop", but its worked example (2047-2064,
  uncommitted) puts `#Assert(vectorized)` on a **function**. Its "lanes chosen at load
  time" output needs #4168.

## 3. Strongest existing solutions

| System | Mechanism | Lesson for Jet | Source |
|---|---|---|---|
| Clang/LLVM | `#pragma clang loop vectorize(enable)`; when the transform cannot be done, `-Wpass-failed` warns "loop not vectorized: the optimizer was unable to perform the requested transformation". `-Rpass-missed=loop-vectorize` and `-Rpass-analysis=loop-vectorize` give reasons such as "call instruction cannot be vectorized" and "cannot identify array bounds" | An outcome assertion is worth having, but LLVM's reasons are optimizer-internal and lose the source cause after inlining. Jet should give the cause in source terms, from sema | Clang manual, "Loop hint optimizations" and "Options to emit optimization reports"; LLVM Remarks documentation |
| LLVM opt-viewer / Compiler Explorer "Opt Remarks" | Structured remark records (pass, name, file:line:col, args) written as YAML; presenters are separate | Record structured rows keyed by source position; render them anywhere. Never parse free text | `llvm/tools/opt-viewer`; Compiler Explorer opt-remarks pane |
| GCC | `-fopt-info-vec-missed` prints "not vectorized: …" per loop | A missed report is per loop and source-anchored | GCC manual, "Developer options: -fopt-info" |
| Intel C/C++ (classic) | `#pragma vector always` (override the cost model); `#pragma simd`/`omp simd` with a warning when the loop is not vectorized; `-qopt-report-phase=vec` remarks with stable numeric IDs | Stable blocker IDs let tools attach fixed recommendations | Intel C++ Compiler Developer Guide, pragmas and optimization reports |
| Intel Advisor (Vectorization Advisor) | Joins the compiler's vectorization report with measured hot loops; gives a fixed recommendation per blocker (for example "use `restrict`", "align data"); never edits code | c5's exact shape. Recommendations come from a registered table keyed by blocker ID; advice is read-only | Intel Advisor User Guide, "Vectorization Advisor" and "Recommendations" |
| OpenMP `simd` | The programmer asserts there are no dependences; the compiler may still not vectorize | A **safety** assertion is not an **outcome** assertion. Jet should not let the user assert safety (an I1 risk); sema proves it | OpenMP 5.x specification, `simd` construct |
| ISPC | SPMD: vector execution is the semantics; "Performance Warning: Gather required …" | When vectors are the semantics, only the cost of the lowering is reported | ISPC User's Guide |
| Halide | `Func::vectorize(x, n)` is a schedule directive applied as a transform on a pure algorithm | Guarantees are easy when eligibility comes from the semantics and is not rediscovered | Halide tutorials, scheduling |
| Julia | `@simd` (permission to reorder and assume independence); LoopVectorization.jl `@turbo` falls back silently when `check_args` fails | Silent fallback is the failure mode this card exists to remove | Julia manual, `@simd`; LoopVectorization.jl docs |
| Mojo | `algorithm.vectorize[func, width](n)`: explicit library vectorization | Explicit lanes are the expert path; Jet has it as D-LANES1 | Mojo standard library, `algorithm.functional.vectorize` |
| Rust | No vectorization assertion; `std::simd` (nightly) and `#[target_feature]`; people read asm (cargo-show-asm, Compiler Explorer) | Without an assertion and an advisor, every user becomes an asm reader | Rust `std::simd` and reference, `target_feature` |
| Zig | `@Vector(N, T)` explicit; LLVM auto-vectorizes otherwise | Same as Rust | Zig language reference, Vectors |
| Go | `-gcflags=-d=ssa/check_bce/debug=1` prints every kept bounds check per line | The direct analog of `jet explain checks`; the per-line kept-check view is the proven useful core | Go compiler `cmd/compile` debug flags |
| Jet `#Inline(Always)` | Sema refuses a mark it cannot keep; lowering then guarantees it on every tier | The in-repo precedent for a sema-owned guarantee about a compiler choice (I3, I8). It holds because inlining a marked call is constructive. A heuristic matcher over optimized IR gives no such guarantee, which is why B7 matters | `Compiler/Prelude/Markers.jet:193-208` |

Overall: the strongest designs keep **eligibility** as semantic fact (Halide, ISPC,
Jet's own `LoopFacts` contract) and report **outcomes** as structured, source-anchored
records (LLVM remarks, Intel `-qopt-report` IDs). Recommendations come from a fixed
table (Intel Advisor). The weakest let an optimizer's internal decline be the user's
error message (Clang `-Wpass-failed`) or fall back silently (`@turbo`).

## 4. Attacking the claims

**A1. "Auto-vectorization by default (D-SIMD3)."** False for the native backend
(§2.1, §2.10). The card's design premise has to be restated as "D-SIMD3 is ratified
and unbuilt natively". The `#Scalar` doc comment has to be corrected.

**A2. "Fails the build when the loop is not vectorized at O2."**

- **As written, it fails almost everything.** Every asserted loop outside the three
  leaf idioms fails, the proposal's `blend` included.
- **Checking at O2 only gives two meanings.** If the check runs only on an O2 build, a
  program that `jet run` accepts is refused by `jet build`. That is two meanings for
  one source, against I9.
- **Checking always copies E2128.** If the check always runs, as E2128 does, every
  `jet check` and `jet run` pays a second O2 lowering, and the design breaks I3 and
  D-CHECK-DEPTH1=C.
- **Fix.** Make the check sema's (§5.3) and the outcome an obligation on lowering
  (§5.4) that lowering keeps by construction (B7). c2 then holds: an uncertified
  asserted loop fails the build on every tier, and a certified one always vectorizes
  at O2.

**A3. "Names the blocker (a call, a dependence, an alias, a type)."**

- **The IR cannot do this.** Its reasons are IR-speak, carry no span, and after
  inlining describe the inlined body, not the user's loop.
- **Sema can.** It has `.Call` with its callee span (`LoopFacts.jet:250`), the
  written and read-elsewhere lists (l.55-57, 94-96), and the element type (l.97-98).
  But it throws the reason away (`None`).
- **Fix.** Return a blocked verdict carrying the blocker rows. Report **every** blocker:
  the first in source order as the primary label, the rest as labels (collect-all), so
  a fix does not uncover the next blocker one rebuild at a time.

**A4. "Checked on every tier that vectorizes and a documented no-op where
vectorization does not apply" (c3).**

Only native O1/O2 vectorize. Under §5, the **check** is the same on every tier and the
**lowering** is a no-op on O0, comptime and web. Output is bit-identical by
construction:

- map loops have no cross-iteration dependence;
- Float reductions are certified only in the language's fixed-tree order (§5.5);
- Int loops keep the checked fallback.

This meets c3's text: the check runs on every vectorizing tier, and the no-op is
documented in the spec. It also gives one meaning (I9). B4 confirms the reading.

**A5. Float and Int.** A naive vectorizer changes Float sum results and Int overflow
behavior (§2.9). Certification must encode both. A Float `+=` reduction is the
blocker "Float reduction order", with the hint to use `xs.sum()`. An Int loop is
certified only with the fallback form.

**A6. Where the assertion attaches (c2 "on a loop").**

- **No loop site exists.** P24 puts the marker on a loop, but its example puts it on
  a function, and the marker system has no loop-specific site.
- **Under B1-A** (`#Assert`): a `.Statement` site plus a sema "must attach to a loop"
  check, which needs a registered code.
- **Under B1-B** (`#Policy(vectorize)`): the existing statement, block and function
  sites with `.Tighten` mean "every loop in this scope". That is the proposal's
  function example, and it needs no new site rule. But `#Policy` also has `.Package`
  and `.Module` sites and `inherits: true` (`Compiler/Prelude/Markers.jet:34-47`), so
  a package-level `#Policy(vectorize)` would assert every loop in the package. B1-B
  must state whether package and module scope are refused for this key (§6.1).

**A7. #6520 c2 duplicates the fact.** Two cards would build two spellings of one
promise (I8). AGENTS.md also forbids duplicate cards. B1 picks one spelling and the
orchestrator merges the other card's criterion. Workers do not edit Tower.

**A8. c5 "joins ExplainChecks, InspectCode …".** The two readers use different
compiles: pre-link from a fresh compile, against retained final artifacts. A join
across them is sound only when their identities match.

- By default the advisor takes code rows from **its own compile**, decoded the way
  `EmitAsm.jet:148-188` decodes them, and labels them `pre-link`.
- With `--build ID` or `--artifact SHA256`, it reads final code through
  `InspectCode.jet`'s record path and joins only if the source sha256 and compiler
  identity match. Otherwise it reports the existing `stale` status.
- This keeps D-CODE-INSPECT1=A intact.

**A9. "Safe, read-only candidate fix hints."**

- "Safe": a hint never proposes `#Unsafe`, `#Unchecked`, a policy relaxation or a
  flag (D-UB-BOUNDARY1).
- "Candidate": a hint may only name an API, marker or spelling that resolves at this
  commit. The proposal's `dst.zip(src)` does not, as far as this review found.
- "Read-only": the advisor writes no file (no receipt, no cache entry), runs no
  program and edits no source.
- All three are enforced by a guard over the hint table (§7, X9).

**A10. Generic functions.**

- **E2128 skips them** (`KeptChecks.jet:277`); a vectorization assertion must not
  inherit that hole.
- **Element type.** Sema checks a generic body once, so a loop over `[T]` is certified
  only if T is concrete or bound to a lane-capable type. Otherwise it is blocked with
  "element type is the type parameter `T`".
- **Instantiations.** Each instantiation the program uses is also checked, and the
  diagnostic names it.

**A11. Inlining changes the loop.** An asserted loop inlined into a caller is lowered
in the caller, so the obligation follows the inline site (`code_line` bits 44+,
`IR.jet:371-375`). A loop that the optimizer duplicates (OptVersion) is handled by
`ir_reduce_collapse_versioned`. The obligation is met when the fast copy is
vectorized.

**A12. `--opt-disable reduce` (`Opt.jet:93`).** With the reduce pass disabled, the
obligation cannot be met. Either refuse the combination with a registered CLI error,
or keep reduce running for asserted loops. Recommend the refusal: one rule, no hidden
override. This is a criterion, not a ballot; the flag is an existing debugging
surface.

## 5. Design

### 5.1 Every place the same fact lives (c1) and what happens to it

| # | Place | Holds | Fate |
|---|---|---|---|
| F1 | `JetSema/Source/Sema/LoopFacts.jet` | eligibility booleans; `None` on any blocker | **The one producer.** Returns `.Proven(facts)` or `.Blocked(blockers)` for every loop form |
| F2 | `AutoVectorizationFacts` (`Statements.jet:226-234`) plus its codec and whole-value copies (§2.2) | the proven payload | Kept, gains `lowering: LoopLaneRow?` (the capability row it was certified against). The two generated codecs are regenerated; the whole-value copy sites need no edit; no new copy sites |
| F3 | `IRLoopProof` (`IR.jet:505-523`) | build-time proof | Gains `asserted`, `certified_row` and `outcome` (scalar, or leaf kind and lanes), set after optimization from F4 |
| F4 | `report.reductions` strings (`OptReduce.jet:409, 412`) | outcome text, function name only | **Deleted.** Replaced by `IRLoopOutcome{function, source_file, line, inline_site, kind, taken, reason_id}` rows on `IROptReport`, keyed by `code_line[at]` |
| F5 | `reduced` / `reductions_declined` counters (`Opt.jet`) | totals | Derived from the F4 rows, no separate increment |
| F6 | `ir_loop_proof_rows` (`IR.jet:528-537`) | pre-optimization strings | **Deleted.** Presenters render F3 joined with F4 after optimization |
| F7 | `inspect decisions` text and JSON (`InspectDecisions.jet:131, 146, 173`) | the F6 strings; JSON without reductions | Per B5: per-loop rows move to the advisor; `inspect decisions` keeps pass totals, and its JSON gains `reduced`/`reductions_declined` |
| F8 | `IRKeptSite.why/fix` (`KeptChecks.jet:23-170`) | kept-check reason and hint | The one hint source for kept checks; `explain checks` shows them |
| F9 | E2128's private O2 pipeline (`KeptChecks.jet:238-315`) | a third O2 compile | **Not copied.** Recorded as a defect (C-c) |
| F10 | `#Scalar` doc (`Markers.jet:223-225`) | false claim | Corrected in the same change |
| F11 | P24 (uncommitted local notes), #6520 c2 | spelling | B1 picks one; the orchestrator merges the other card's criterion |
| F12 | `X64/IntSum.jet`, `Count.jet`, `Fill.jet` plus `OptReduce` matchers | the only vector lowering | Each leaf kind becomes a row of the capability table (§5.2). Under B7-A, a certified loop's leaf is emitted from its row and the matchers serve only uncertified loops |
| F13 | `jet explain --cost` sites (`Lint.jet:166-235`) | sema-tier cost | Separate fact (cost, not lowering); the advisor links to it, never duplicates it |

### 5.2 The capability table: one source of truth for "what can vectorize"

This is a new registry file, `Compiler/JetFoundation/Source/Registry/LoopLanes.jet`
(the name is the worker's choice, within W1). Each row is a `LoopLaneRow`:

- `shape`: Sum, Count, Fill, and later Map and Fold;
- `element`: the element type, such as Int, Bool, U8 or Float;
- `op`: where the shape needs one;
- `lowering`: the reduce-leaf kind constant;
- `tiers`: the tiers that lower it;
- `fallback`: whether a checked scalar fallback exists.

Readers:

- **Sema** certifies a loop only against a row.
- **Lowering** keeps the obligation per B7. Under B7-A (recommended), `ir_range_loop`,
  which already consumes the facts (`BuildExpr.jet:2388-2398`), emits the certified
  row's leaf at native O1/O2, and `OptReduce` keeps matching only uncertified loops.
  Under B7-B, `OptReduce` stays the lowering and asserts that the leaf kind it takes
  matches a row.
- **A guard** (X8) checks that:
  - every row has an emitter (B7-A) or a matcher (B7-B);
  - every row has a leaf;
  - every row has a case at O1 and O2;
  - every leaf kind has a row.

Today's rows are exactly the ten reduce kinds. A general vectorizer widens the table
and nothing else changes. That is how B2-C keeps c2 honest now and still useful later.

### 5.3 Sema certification (I3)

`LoopFacts.jet` is extended. It stays the only place that decides eligibility:

1. **Every loop form gets a verdict.** `ForRange`, `Range`, `CountedLoop` and `ForIn`
   over a list or fixed list are read. `While` and `Loop` are blocked with
   `LoopShape`. No loop returns a silent `None`.
2. **Non-literal extents.** `0..<xs.len()` for a list `xs` in scope is read, and its
   accesses at `i` are proven.
   - A second list `ys[i]` needs `ys.len() >= xs.len()` from a `#Pre` on the enclosing
     function, or a dominating comparison. Otherwise the blocker is `CheckedAccess(ys)`,
     with the hint "add `#Pre(ys.len() == xs.len(), "ys covers xs")`".
   - The proposal's hint idea is reused for this, with the message `#Pre` requires
     (`Pre { condition: Value, message: String }`, `Markers.jet:117-129`).
3. **Blockers are rows**, as `LoopBlocker{kind, span, subject}` with these kinds:
   - `LoopShape`, `Step` and `Extent`;
   - `EarlyExit` (break, return or continue);
   - `Call(callee)`: any call that is not a lane intrinsic, including a call to an
     `#Inline(Always)` callee (§5.8);
   - `Dependence(name)` and `Alias(name)`;
   - `ElementType(type)`, `Operation(op)`, `FloatOrder` and `CheckedAccess(list)`;
   - `Scalar` (inside `#Scalar`);
   - `TypeParameter(T)`;
   - `NoLowering(shape, element)`: eligible, but no row in §5.2 exists.

   The scan collects every blocker; it does not stop at the first.
4. **Certified** means no blockers and a matching row. The facts keep feeding
   bounds-check elision unchanged, so `proven_indexes` behavior and the LoopProofs case
   stay identical except for the new, more complete coverage. `#Scalar` still blocks
   vector lowering, but it **stops disabling bounds proofs** (C-b). That is a codegen
   improvement with identical output; it is proved by the LoopProofs case's `!~ "loop
   scalar_loop"` line flipping to a row that reads `lowered scalar (#Scalar)`.
5. **The assertion check.** For each asserted scope, every loop with a `.Blocked`
   verdict emits the new diagnostic in sema:
   - the primary label is the first blocker's span;
   - each further blocker gets a label;
   - the marker gets a label.

   The check runs wherever sema runs: `jet check`, `run`, `dev`, `test`, `build` and
   web builds. That gives one meaning on every tier.
6. **Capture for the advisor.** A driver request flag `capture_loop_verdicts` returns
   `result.loop_verdicts: [SemaLoopVerdictRow]` (file, line, span, verdict, blockers,
   row). It follows the `capture_cost_report` path exactly: the request flag and result
   field sit in `Compiler/JetDriver/Source/Driver/Identity.jet:541, 1261`, and the
   check stage fills the result in `Pipeline.jet:9141-9166`.
   There is one producer and two consumers: the assertion check and the advisor.

### 5.4 The lowering obligation (I2)

After optimization in the **build** (not the check), the driver joins F3 with F4.

- **Native O1 or O2:** a loop that is asserted and certified but whose outcome is not
  `taken` is an internal compiler error. It is recorded through `jet_driver_ice_record`
  with its census row and exits 101, as every other backend refusal of checked code
  does.
- **O0, comptime and web:** the obligation is a documented no-op.

**The obligation is only sound if lowering keeps it by construction.** The reduce
matcher is a heuristic over optimized IR, and some of its declines depend on facts
sema cannot see:

- "a fault test the run does not rule out" (`OptReduce.jet:741, 749`) depends on which
  checks survive LICM, loop versioning and inlining;
- "a slot lives past one pass" (`OptReduce.jet:782`) depends on how the optimizer
  assigned slots.

Both can differ between O1 and O2. A certified loop that the matcher declines for one
of these reasons is therefore a **user-reachable ICE**, which I2 forbids as much as a
silent fallback. X8's cases prove only one fixture per row, so they cannot show the
matcher accepts every loop sema certifies. Ballot B7 (§6.1) chooses the fix:

- **B7-A, constructive lowering (recommended).** `ir_range_loop` emits the leaf from
  the certified row; it already consumes sema's facts at `BuildExpr.jet:2388-2398`.
  The matcher stays only for uncertified loops. The ICE then means "the emitter for
  this row is broken", which a per-row case does prove. This is Halide's lesson
  (§3): the guarantee is easy when the transform follows from the semantic fact
  instead of rediscovering it.
- **B7-B, proved precondition.** Sema's certification predicate is made the matcher's
  exact precondition, and a differential guard over a generated corpus of certified
  loops, run at O1 and O2, proves the matcher takes every one. This keeps one lowering
  path, but the proof is statistical, and every optimizer change can reopen it.

### 5.5 Float, Int and fixed-width rules encoded in rows

- **Float map loops** (no carried value) are exact under lanes. They are rows only
  once a Map lowering exists.
- **A Float accumulation** (`total += xs[i]`) is `FloatOrder`, with the hint
  "use `xs.sum()` or `xs.fold(…)`, whose fixed lane order is the same on every tier".
  The fixed tree itself (`BuildRoutes.jet:5378-5415`) becomes a Sum/Float row when a
  packed lowering for it exists.
- **Int rows** require `fallback: true`.
- **Fixed-width integers** follow their overflow policy (`IR.jet:162-178`): a trapping
  op is `Operation(op)` unless the row's lowering preserves the trap.

### 5.6 The diagnostic (I4)

Up to three new codes, depending on B1 and B7. Each needs what/why/fix text and a UI
snapshot (I4), and each number is confirmed free before use:

1. `Jet.LoopNotVectorized`, in the E21xx block, always. E2129 was not found in the
   registry, the Prelude diagnostics or the spec at this commit, and the worker
   confirms it before use.
2. The `--opt-disable reduce` refusal (A12, C-m), a CLI error. It is needed while the
   reduce pass carries an asserted loop's lowering (B7-B), or under B7-A if the flag
   also turns off the row emitter.
3. The site error: under B1-A, "the assertion is not on a loop"; under B1-B, the
   package- or module-scope refusal for the vectorize key, if the owner refuses those
   scopes and no existing policy code already means that.

The `Jet.LoopNotVectorized` texts:

- **what:** "This loop in `fn {function}` must vectorize, but {blocker_phrase}."
  For example: "it calls `fn mix`", "it can exit early at `break`", "`total` carries
  a value from one round to the next", "`String` elements have no lane form", or
  "Jet has no vector lowering for a Float map loop yet".
- **why:** a fixed sentence per blocker kind, stating the reason in source terms.
- **fix:** a fixed hint per kind, safe by X9. For example: "compute `mix(…)` before the
  loop", "add `#Pre(src.len() == dst.len(), "src covers dst")`", "use `xs.sum()`", or
  "remove the assertion; this shape has no vector lowering yet".
- **UI snapshots:** one per blocker kind, plus the `#Scalar` contradiction and the site
  error of item 3. Their names follow B1: under B1-B they are `policy_vectorize_*`, so
  #6520 c2's proof (`{"profile":"ui","filter":"policy_"}`) selects them; under B1-A
  they are `loop_not_vectorized_*`. Without the `policy_` prefix, #6520 c2's filter
  selects only `policy_checks_forbid`.

The blocker phrase, why and fix texts are one table in `Diagnostics.jet`. The
advisor's hints read the **same** table, so there is no second copy of the hint text.

### 5.7 The advisor (c5)

Recommended form (B5-A): `jet explain checks FILE[:LINE] [--code] [--build ID |
--artifact SHA256] [--json]`. It makes one compile, through `jet_cli_emit_compiled`
with `capture_loop_verdicts`. Per source line it produces:

- **kept checks:** the existing rows plus `why` and `fix` from F8;
- **loops:** the verdict, every blocker with its span and hint (from §5.6's table),
  the certified row, and the outcome at the requested level from F4. When the level
  is O0, the outcome is "not lowered at O0 (the check is the same on every tier)";
- **code (`--code`):** pre-link instruction rows for that line, decoded as
  `EmitAsm.jet:148-188` does, labeled `stage: pre-link`. With `--build` or
  `--artifact`, final rows come through `InspectCode.jet`'s record reader, with its
  status values. The join happens only when source sha256 and compiler identity match;
  otherwise the status is `stale` and no rows are joined.

JSON stays the `explain.checks` envelope, with new `loops` and `code` arrays and a
version bump.

It is read-only by definition: no file written, no program run, no source edited.
`jet perf view` may later consume these rows the way `Perf/LineCosts.jet` consumes
`explain --cost` (C-o). That is not in this card.

### 5.8 Interactions

| With | Rule |
|---|---|
| `#Scalar` | An asserted loop inside is the `Scalar` blocker (one code, no new one). D-SIMD3's "block" opt-out site is out of scope and noted as C-b2 |
| `#Policy(checks: .Forbid)` | Independent. A loop can carry both; each reports its own code |
| `#Unchecked(bounds)` inside `#Unsafe` | Proven accesses make `CheckedAccess` vanish. Hints never suggest this route (X9) |
| `#Inline(Always)` | A call to a marked callee stays a `Call(callee)` blocker. `LoopFacts.jet:250-253` handles `.Call` by clearing `effect_free` and never reads the callee, so exempting marked callees would certify bodies sema never saw. Counterexample: `#Inline(Always) f: fn(x: Int) -> Int { if x < 0 { return 0 } … }` called in the loop body inlines an early exit; the callee could equally allocate, call an unmarked function or trap on overflow, and each case becomes an ICE under §5.4. No row today (sum, count, fill) can hold a call anyway. When a Map or Fold row exists, the follow-up C-p may run the same scan over the callee's checked body, transitively, and report the callee's blockers at the call span |
| `#Kernel(.parallel)` (`Markers.jet:182-191`) | Out of scope; a kernel's lowering is the core.compute card's |
| Lanes (`F64x4`, D-LANES1) | A loop whose body already uses lane values is a `NoLowering` row until #4167 c2 lowers lanes natively |
| Multiversioning (#4168) | "Lanes chosen at load time" is a later row attribute (`tiers` gains a CPU level). Not in this card |

## 6. Gaps → ballots and criteria

### 6.1 Owner ballots

The orchestrator files these on Tower. This review files nothing.

- **B1 — spelling and home (I7, I8).**
  - A: `#Assert(vectorized)`, a new `Assert` marker in `Compiler/Prelude/Markers.jet`
    with a `.Statement` site and a sema "loop only" rule. This is the card title's
    wording and P24's (uncommitted). Marker names are not syntax
    (`Compiler/JetFoundation/Data/Syntax/Markers.jet:4-7`): the Prelude marker struct
    is the registration, and no `Data/Syntax` row is added. Edge cases: a new marker
    family next to runtime `assert` (`BuildAssert.jet`) with a different meaning, a
    new site rule, and its not-on-a-loop error code (§5.6). UI snapshots are named
    `loop_not_vectorized_*`.
  - B: `#Policy(vectorize)`, a new `PolicyKey` in `Policy.jet:6-54`. It uses the
    existing statement, block and function sites, `.Tighten` and inheritance, so it
    covers both the loop form and P24's function example. It merges #6520 c2's
    vectorize half. Edge cases:
    - `#Policy` also has `.Package` and `.Module` sites with `inherits: true`
      (`Compiler/Prelude/Markers.jet:34-47`), so a package-level `#Policy(vectorize)`
      asserts every loop in the package. The ballot must say whether those two scopes
      are refused for this key; if they are, the refusal needs a registered code
      (§5.6 item 3) unless an existing policy code already means it.
    - UI snapshots must be named `policy_vectorize_*`, because #6520 c2's proof is
      `{"profile":"ui","filter":"policy_"}`. Under any other name that filter selects
      only `policy_checks_forbid`, and #6520 c2 would pass without these tests.
  - C: A now, with `#Assert` later absorbing `checks: .Forbid`, which is a larger cutover.
  - **Recommend B.** Policy is already the one carrier for "the compiler must prove
    this about a scope or refuse the build" (E2128), and #6520 c2 already chose the
    spelling. Under B, the policy-key word gets its `Data/Syntax` row and grammars in
    #6520 c3's proof form. Under A, the Prelude marker struct is the whole
    registration.
- **B2 — what "vectorized" means before a general vectorizer exists.**
  - A: only the §5.2 rows (today the reduce leaves), with `NoLowering` named.
  - B: block c2 on a new general-vectorizer card.
  - C: A now, plus that card, which widens the table.
  - **Recommend C.** c2 stays provable now, and no claim is overstated.
- **B3 — where the check lives (I3).**
  - A: sema certification plus the lowering obligation (§5.3-5.4).
  - B: a post-O2 analysis in check, like E2128.
  - C: only in an O2 build.
  - **Recommend A.** B breaks I3 and D-CHECK-DEPTH1=C and adds a fourth O2 pipeline.
    C breaks I9.
- **B4 — tier semantics (c3).** Confirm the reading in A4: the same check on every
  tier, and lowering as a documented no-op on O0, comptime and web. Web SIMD128 and
  non-x86 targets are future rows. **Recommend yes.**
- **B5 — advisor command surface (a command is an owner gate).**
  - A: extend `jet explain checks` with loops, `--code` and an artifact join, and move
    per-loop rows out of `inspect decisions`.
  - B: a new `jet explain loop FILE:LINE`.
  - C: a new `jet advise`.
  - **Recommend A.** No new command, and one per-line presenter (I8).
- **B6 — Float accumulation loops.**
  - A: `FloatOrder` blocker with the `xs.sum()` hint.
  - B: an asserted `+=` loop silently switches to the fixed-tree order. The marker
    would then change meaning.
  - **Recommend A.**
- **B7 — how lowering keeps a certified loop's obligation (I2, §5.4).**
  - A: constructive lowering. `ir_range_loop` emits the leaf from the certified
    `lowering` row, as it already consumes sema's facts (`BuildExpr.jet:2388-2398`);
    the `OptReduce` matcher stays only for uncertified loops.
  - B: the sema predicate is made the matcher's exact precondition, proved by a
    differential guard over a generated corpus of certified loops at O1 and O2.
  - Edge cases: the matcher's optimizer-dependent declines (`OptReduce.jet:741, 749,
    782`) can differ between O1 and O2; under B each optimizer change can reopen the
    proof; under A, `--opt-disable reduce` may no longer reach asserted loops (§5.6
    item 2).
  - **Recommend A** (Halide's lesson, §3). Without A or B, a certified loop the
    matcher declines is a user-reachable ICE.

### 6.2 Criteria and defect rows

The orchestrator attaches these to #7021 or to their owning cards.

- **C-a.** D-SIMD3=B's auto-vectorization default is unbuilt on the native backend.
  The IR has no vector ops and every proven loop is "lowered scalar". It needs a
  general-vectorizer card (IR vector ops, packed SSE2/AVX encodings, XMM value
  allocation, a Map row first) that widens §5.2, proved on two different programs
  under the strict performance gate.
- **C-b.** `#Scalar` doc comment corrected (F10). `#Scalar` stops disabling bounds
  proofs (§5.3 step 4).
  **C-b2.** D-SIMD3's block-site opt-out is unbuilt (sites are `[.Function, .Method]`).
- **C-c.** E2128 lowers and optimizes at O2 inside `jet check` (`Pipeline.jet:9159,
  9430`; `KeptChecks.jet:300`). That conflicts with I3 and D-CHECK-DEPTH1=C, and its
  O2 options ignore the requested profile. It goes to the owner of
  `#Policy(checks: .Forbid)`. This review does not fix it.
- **C-d.** E2128 skips generic functions (`KeptChecks.jet:277`).
- **C-e.** `inspect decisions --json` omits the reduce outcomes (`InspectDecisions.jet:156-185`).
- **C-f.** `explain checks` drops `IRKeptSite.why/fix` (`ExplainChecks.jet:129`).
- **C-g.** #6520 c2 and #7021 c2 are one fact; merge per B1.
- **C-h.** The spec has no vectorization, `#Scalar` or `checks: .Forbid` section.
  `Docs/Spec/Reference/cli.md` lacks `explain checks` and `inspect decisions`.
- **C-i.** The hint table guard (X9).
- **C-j.** Policy key words (`Policy.jet:6-54`) are user-typable but have no
  `Data/Syntax` row. That is an I7 registry gap, wider than this card, and belongs to
  the syntax-registry owner. Marker names are excluded: by the stated rule
  (`Compiler/JetFoundation/Data/Syntax/Markers.jet:4-7`) they are not syntax, and the
  Prelude marker registry is their registration.
- **C-k.** P24 sits in uncommitted local notes, tracked on no branch, and its cited
  review has no P24 section. #7021's evidence must cite this review, which lands in
  `Docs/Audits/` on `dev`.
- **C-l.** Generic loops are certified against each used instantiation (A10).
- **C-m.** `--opt-disable reduce` with an asserted loop is refused with a registered
  code (A12) while the reduce pass carries an asserted loop's lowering (B7-B, or B7-A
  if the flag also turns off the row emitter).
- **C-n.** Lanes chosen at load time depend on #4168 and are not in this card.
- **C-o.** `jet perf view` consuming advisor rows is a follow-up, not in this card.
- **C-p.** Calls to `#Inline(Always)` callees stay `Call(callee)` blockers (§5.8). Once
  a Map or Fold row exists, sema may certify such a call by running the same scan over
  the callee's checked body, transitively, and reporting the callee's blockers at the
  call span. Never by exemption alone.

## 7. Binding cutover list

Each item lands in the same change as its feature. Old forms are deleted, not kept
alongside.

| ID | Change |
|---|---|
| X1 | `sema_loop_range_facts` and `sema_loop_facts` return a verdict for every loop form; the bare-`None` returns at `LoopFacts.jet:86-93, 98` are deleted. `LoopBlocker` and `LoopLaneRow` are declared in `JetFoundation` (AST next to `AutoVectorizationFacts`, and the registry) |
| X2 | `AutoVectorizationFacts` gains `lowering`. The two generated codecs (`Compiler/JetCodec/Source/BodyCodec.jet`, `SyntaxCodec.jet`) are regenerated with `jet Compiler/Toolchain/BodyCodec/Main.jet --write`, with no hand edit. The whole-value copy sites (§2.2) need no edit; the only literal outside the generated codec is `LoopFacts.jet:99`. Any codec round-trip test that names the fields is updated |
| X3 | The chosen spelling (B1) is added. Under B1-A: the `Assert` marker struct in `Compiler/Prelude/Markers.jet`, which is its registration. Under B1-B: the `PolicyKey` and its `Data/Syntax` row. Either way: a `Docs/Spec/syntax-decisions.md` entry and regenerated `Tools/Editors` grammars. No decision IDs in source (I7) |
| X4 | Every new code of §5.6 (up to three; numbers re-verified free), each with what/why/fix and a UI snapshot under `Tests/UI/`: `Jet.LoopNotVectorized` with the blocker phrase table and a snapshot per blocker kind; the `--opt-disable reduce` refusal if B7 needs it; the B1 site error. Snapshot names follow B1 (`policy_vectorize_*` under B1-B) |
| X5 | `report.reductions: [String]` and its pushes (`OptReduce.jet:409, 412`) are deleted, replaced by `IRLoopOutcome` rows. `ir_opt_report_text` renders the rows. `reduced` and `reductions_declined` are derived |
| X6 | `ir_loop_proof_rows` is deleted. `IRLoopProof` gains `asserted`, `certified_row` and `outcome`. The `IR.jet:505-511` doc no longer says every loop is scalar |
| X7 | The driver's post-optimization obligation check in the build, with the ICE census row (§5.4), and the B7 lowering: under B7-A, `ir_range_loop` emits each certified row's leaf. The `--opt-disable reduce` refusal (C-m) where B7 needs it |
| X8 | The guard `Tests/Guards/loop_lanes_rows.jet`: every §5.2 row has an emitter (B7-A) or a matcher (B7-B), a leaf and an O1 and O2 case; every reduce kind has a row. Under B7-B, also the differential corpus guard |
| X9 | The guard `Tests/Guards/advice_hints.jet`: no hint text contains `#Unsafe`, `#Unchecked`, a policy relaxation or a CLI flag; every API a hint names resolves in Core or the Prelude |
| X10 | `jet explain checks`: `why`/`fix`, `loops`, `--code` and `--build/--artifact` join; JSON version bump; `CLICommands.jet` summary and usage updated |
| X11 | `jet inspect decisions`: per-loop rows removed (B5-A), totals kept, JSON gains `reduced` and `reductions_declined`. `Tests/Cases/LoopProofs/checked_loop_proofs_reach_the_range_loop.case` migrates its `stdout: ~` lines to `jet explain checks` with the new row text |
| X12 | `Markers.jet:223-225` (`#Scalar`) text corrected |
| X13 | Spec: a vectorization section in `Docs/Spec/spec.md` (the check on every tier; the lowering on native O1/O2; the documented no-op on O0, comptime and web; Float and Int rules). `Docs/Spec/Reference/cli.md` gains `explain checks` and `inspect decisions`. A `Docs/Spec/diagnostics.md` row for the new code if that file lists codes of its block |
| X14 | An example with goldens per tier (I5), for example `Examples/Tooling/Performance/VectorizedLoop.jet`. It is a loop that certifies and prints its result, with the same `.out` on O0, O1, O2 and web, plus an `explain checks` golden showing the certified loop, its row and a pre-link code excerpt |

## 8. Phases

- **Phase A** (after B1, B2, B3 and B7): W1 (sema and registry) and W2 (JetIR and driver)
  in parallel. Agree the interface first: the names of `LoopBlocker`, `LoopLaneRow`,
  `IRLoopOutcome` and the reduce-kind-to-row mapping, fixed before either worker starts.
  Then one phase build by the orchestrator.
- **Phase B** (after Phase A lands and B5): W3 (CLI advisor, docs, example, grammars).
- The general vectorizer (C-a) is a separate card. It widens §5.2 rows only.

## 9. Worker briefs (strictly disjoint, at most 3 concurrent)

The orchestrator owns the one dev build per phase, under the `mkdir` lock:
`jet build --profile dev Compiler -- --rebuild-core`. Workers make no compiler builds,
run no unfiltered suites, never write to Tower, and share one worktree. They own files
exclusively within a phase. Case, UI and golden runs go through the `Compiler`
profiles (`jet test Compiler --profile cases|ui|golden --filter …`,
`Docs/Spec/Contributing/examples.md:74-76`,
`.agents/skills/orchestration/references/dispatch.md:74`). Of the `Tests/` trees
used here, only `Tests/Guards` has its own `package.jet`, so guard runs keep
`jet test Tests/Guards --filter …`.

### Phase A

**W1 — sema certification, registry and diagnostic.**

- Paths:
  - `Compiler/JetSema/Source/Sema/LoopFacts.jet` (whole file);
  - `Compiler/JetFoundation/Source/AST/Statements.jet` (`AutoVectorizationFacts` and
    the new `LoopBlocker`, 226-234 and adjacent; under B1-B, also `PolicyKey` at 47-69);
  - `Compiler/JetFoundation/Source/Policy/Policy.jet` (B1-B only), or
    `Compiler/Prelude/Markers.jet` (B1-A only, plus the `#Scalar` text X12 in either case);
  - the new `Compiler/JetFoundation/Source/Registry/LoopLanes.jet`;
  - the regenerated `Compiler/JetCodec/Source/BodyCodec.jet` and `SyntaxCodec.jet`
    (generator output only, `jet Compiler/Toolchain/BodyCodec/Main.jet --write`; no
    hand edit);
  - `Compiler/Prelude/Diagnostics.jet` (the new codes and the phrase table);
  - the new UI snapshots, `Tests/UI/policy_vectorize_*` under B1-B or
    `Tests/UI/loop_not_vectorized_*` under B1-A (`.jet` and `.stderr` files);
  - `Compiler/JetDriver/Source/Driver/Identity.jet` (the `capture_loop_verdicts`
    request flag next to l.541 and the `loop_verdicts` result field next to l.1261
    only). W1 owns those two declarations. W2 owns every `Pipeline.jet` edit,
    including the line that fills `result.loop_verdicts`.
- Deliver: X1, X2, X4, X12, C-b, C-l, and the sema half of X3 (the `Data/Syntax` row
  under B1-B only; the Prelude marker struct under B1-A).
- Verify:
  - `jet check --keep-going Compiler/JetSema Compiler/JetFoundation Compiler/JetCodec`;
  - after the phase build:
    - `jet test Compiler --profile cases --filter LoopProofs` (expected text changes
      only where §5.3 step 4 says);
    - `jet test Compiler --profile ui --filter policy_vectorize_` under B1-B, or
      `--filter loop_not_vectorized` under B1-A;
    - `jet test Tests/Guards --filter diagnostics_coverage`;
    - `jet test Tests/Guards --filter syntax_reconciliation`.

**W2 — JetIR outcomes and the lowering obligation.**

- Paths:
  - `Compiler/JetIR/Source/OptReduce.jet` (368-417, and the matcher-to-row assertion
    under B7-B or the skip of certified loops under B7-A);
  - `Compiler/JetIR/Source/Opt.jet` (`IROptReport`, `ir_opt_report_text`,
    `ir_opt_report_add`);
  - `Compiler/JetIR/Source/IR.jet` (`IRLoopProof` and the deleted `ir_loop_proof_rows`,
    505-537);
  - `Compiler/JetIR/Source/BuildExpr.jet` (`ir_range_loop` 2388-2398, plus the row
    leaf emission under B7-A);
  - a new `Compiler/JetDriver/Source/Driver/LoopLowering.jet` (the build-stage
    obligation check and ICE census);
  - `Compiler/JetDriver/Source/Driver/Pipeline.jet` (two edits only: the check-stage
    line that fills `result.loop_verdicts` beside `result.cost_report` at l.9166, and
    the obligation call at the build stage, never the check stage);
  - the new guard `Tests/Guards/loop_lanes_rows.jet` (X8);
  - new cases under `Tests/Cases/LoopLanes/`: one per reduce row at O1 and O2, and
    an O0 and web run of each with the same output.
- Reads `LoopLanes.jet` (W1's) without editing it.
- Deliver: X5, X6, X7, X8, C-m.
- Verify:
  - `jet check --keep-going Compiler/JetIR Compiler/JetDriver`;
  - after the phase build:
    - `jet test Compiler --profile cases --filter LoopLanes`;
    - `jet test Compiler --profile cases --filter HotLoopChecks`;
    - `jet test Compiler --profile cases --filter SimdWitness`;
    - `jet test Tests/Guards`;
    - one perf record of an Int sum program and a byte-count program, to show the
      obligation adds no runtime cost.

### Phase B (after Phase A lands and B5)

**W3 — advisor, docs, example and grammars.**

- Paths:
  - `Compiler/JetCLI/Source/CLI/ExplainChecks.jet`;
  - `Compiler/JetCLI/Source/CLI/InspectDecisions.jet`;
  - `Compiler/JetCLI/Source/CLI/EmitAsm.jet` (exporting the decoder only, 148-188);
  - `Compiler/JetCLI/Source/CLI/InspectCode.jet` (a read-only record accessor for the
    join; no behavior change);
  - `Compiler/JetFoundation/Source/Registry/CLICommands.jet` (the `explain` and
    `inspect decisions` summaries);
  - `Tests/Cases/LoopProofs/*` (migration, X11);
  - new `Tests/Cases/ExplainChecks/*` cases for text and JSON, the `--code` rows, a
    stale `--build` join, and an O0 request;
  - the guard `Tests/Guards/advice_hints.jet` (X9);
  - `Docs/Spec/spec.md` (the new section only);
  - `Docs/Spec/Reference/cli.md`;
  - `Docs/Spec/syntax-decisions.md` (the B1 entry);
  - `Docs/Spec/diagnostics.md` if it applies;
  - `Examples/Tooling/Performance/VectorizedLoop.jet` and its goldens;
  - `Tools/Editors/` (regenerated only, by `jet self devtools grammars`).
- Deliver: X3 (docs and grammar half), X9, X10, X11, X13, X14, C-e, C-f, C-h.
- Verify:
  - `jet check --keep-going`;
  - after the phase build:
    - `jet test Compiler --profile cases --filter ExplainChecks`;
    - `jet test Compiler --profile cases --filter LoopProofs`;
    - `jet test Compiler --profile golden --filter VectorizedLoop`;
    - `jet test Tests/Guards --filter grammar`;
    - `jet test Tests/Guards --filter advice_hints`;
    - `git status --short Tools/Editors` is empty after regeneration.

## 10. Close gate (#7021)

1. **c1:** this review, landed in `Docs/Audits/` (dated), with every gap in §6 a
   ballot or an attached criterion.
2. **c2:**
   - the UI snapshot per blocker kind;
   - a `Tests/Cases/LoopLanes/` step where an asserted loop with a call fails
     `jet build -O2` with the code and names the call at its span;
   - a step where a certified asserted loop builds and its `explain checks` row reads
     `taken`.
3. **c3:** the same diagnostic from `jet run` (O0), `-O1`, `-O2` and a web build of
   the failing fixture. The passing fixture prints identical output on all four, and
   the spec section documents the no-op tiers.
4. **c4:** X14's goldens on every applicable tier, the spec and reference pages, and
   the regenerated grammars with a clean `git status --short Tools/Editors`.
5. **c5:**
   - `Tests/Cases/ExplainChecks/*` show kept checks with why and fix, loop verdicts
     with hints, and pre-link code rows for one line;
   - a `--build` join reports `stale` on a changed source;
   - X9 passes;
   - a check that the command writes no file: the case diffs the directory listing.
6. A repo-wide `jet check --keep-going` and `jet test Tests/Guards` on the
   batch compiler, with zero new failures against the last full-suite baseline, and
   `jet Tools/Agent/LaneCheck.jet --personal-info`.

c2 closes on B2-C's definition only if the ballot ratifies it. Under B2-B, c2 stays open,
blocked on the vectorizer card, and #7021 does not close until it lands; c1, c3, c4 and
c5 may each be met earlier on their own evidence. No criterion is narrowed to fit.
