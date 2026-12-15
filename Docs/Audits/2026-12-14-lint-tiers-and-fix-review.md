# Design review: #6858 no-warnings tiers, checked against D-6858-CRITERIA1

Date: 2026-12-14. Scope: Tower card #6858 ("Jet has no warnings: jet fmt
rewrites style, tidy errors never stop run or dev"), its ratified ballot
D-6858-CRITERIA1=A (ratified 2026-12-07), and the live source at dev
`743ace5c7a0`. Read-only review: Tower was read with `card show 6858 --json`,
`decision show D-6858-CRITERIA1 --json`, `decision show D-LINT-TIERS1 --json`
and `card list --json`; source was read with file reads and `git grep`. No
compiler was built or run in this session. Every per-tier claim below comes
from source reading or from evidence already recorded on Tower, and is marked
that way.

## 1. Verdict

The implementation mostly matches option A. The card does not. Tower still
holds the original texts of c1, c2, c3, c5 and c6, and the original title and
body. Four of them (c1, c2, c5, c6) are marked verified "under ratified
D-6858-CRITERIA1=A", but against wording that A replaced. Read literally, the
live c1 ("`jet fmt` rewrites") and c5 ("one E0927 per site … name the
declaring import") describe behavior the code does not have. Under honest
closure the card cannot close until the ratified texts are applied and these
criteria are verified again against those texts.

What is left to build is c3, the tier audit (35 L rows have no tier; 32 need one), c4, a
clean `jet check` over the whole repository, and c7, the devserver package.
There is also one cross-card conflict that needs an owner ballot: `jet fmt
--simplify` against the layout-only formatter (§4.1).

## 2. Ballot vs live Tower: clause-by-clause

| c | Live Tower text (summary) | Live status | A replacement (summary) | Live source | Gap |
|---|---|---|---|---|---|
| c1 | final return and positional Bool are `jet fmt` rewrites | verified 12-12 @109c83dcd23 | final return is cleaned by `jet fix`; fmt stays layout-only; Bool follows D-POSITIONAL-BOOL1=A (opt-in lint, `--rule`/deny, Safe label edit) | `FixCommands.jet:184-256` adds Safe, BehaviorPreserving final-return fixes. `Formatter.jet:2186-2200` leaves `.FinalReturn` alone. L2401 is gone and L2404 `PositionalBoolArgument` is `.OptIn` | Text not replaced. Case name `fmt_rewrites_former_style_lints` is now misleading |
| c2 | unused import is a tidy error; check/build fail | verified 12-12 | tidy errors: unused local, unreachable code. L0103/L0104 are warnings; they fail only with `--deny-warnings`; release stays advisory. **Reset c2 to open until the replacement proof passes** | `tidy_errors_run_vs_check.case:28-48` (import = Warning, locals/arms = Error). Matrix cases exist (§3) | Text not replaced, and A's mandated reset was never recorded. The c2 evidence already cites the replacement-text proofs (`unused_private_fn_warning_matrix_and_fix`, `unused_imports_warn_and_fix_prunes`, `unused_import_safe_fix_preserves_used_namespaces`), but the verification predates any reset |
| c3 | no active L code remains | open | every active L row has an audited tier (tidy, report, or ratified warning/opt-in); identities may remain; coverage guards run | 35 of 80 L rows are untiered, so they default to Warning (§3.2) | Text not replaced; the build work is open |
| c4 | `jet check` over Core, Compiler, Jetpack, Tools, Examples exits 0 | open | unchanged (A keeps c4) | not measured this session | open |
| c5 | marker use counts; E0927 for unknown or qualified; name the declaring import | verified 12-12 @c44d083bfd0 | bare E0927, qualified E1023, private E0605, ambiguous E0086; name an import only when one is known | evidence cites MarkerImport 3/3 and QualifiedMarker 7/7 | Text not replaced. Live text contradicts E1023 |
| c6 | used member-import namespaces are never unused; genuine unused is a tidy error | verified 12-12 | the same liveness and Safe-fix guarantees; genuine unused gets the L0103 warning; proof on UILint | evidence cites unused_import_member_owners / module_owners | Text not replaced |
| c7 | devserver tests check and pass | open | unchanged | the 11-19 log blocked it on #6839 c62, which is now `met` | needs a re-run |

Title and body still promise "no warnings". A's technical note requires
rewording them to describe the ratified warning exceptions (L0103, L0104,
debug_trace L3405, opt-in L2404).

Epoch: the card records `epoch: G2`. The request framed it as G4. Nothing in
Tower ties #6858 to G4; changing the epoch is an owner scope move.

## 3. Live source facts

### 3.1 Delivered (source read; proof cases exist)

- Final return → `jet fix`: `Compiler/JetCLI/Source/CLI/FixCommands.jet:184-256`
  (`jet_cli_fix_final_return_fixes`, reusing `parser_value_tails` and
  `parser_final_return_edit` from `Compiler/JetParser/Source/Parser/ValueTail.jet`).
  `Tests/Cases/Fmt/fmt_rewrites_former_style_lints.case:24-39` pins three
  things: plain fmt and `fmt --simplify` keep the final `return`, `jet fix`
  cleans it up with early returns kept, and a second `fix` makes no changes
  and output stays the same.
- Positional Bool: L2401 is deleted. L2404 `PositionalBoolArgument` has
  `tier: .OptIn` (`Compiler/Prelude/Diagnostics.jet`).
  `Tests/Cases/LintPositionalBool/positional_bool_argument_opt_in_and_fix.case`
  covers off-by-default, `--rule` listing, Safe label fix with later bare
  arguments labeled, idempotence, `policy.lints.deny` failing, and `#Allow`
  precedence. Together these satisfy A's c1 Bool clause.
- Tier enum: `Core/Prelude/Prelude.jet:1432-1444` defines `DiagnosticTier
  {Error, Tidy, Report, OptIn}`. It has no `Warning` case. A `.Lint` row with
  no `tier` prints as `Warning:`.
- Warning matrices for both families, as A's c2 requires:
  `Tests/Cases/Diagnostics/unused_private_fn_warning_matrix_and_fix.case`
  (run/dev/test/check/build pass, deny fails check/build/test, release is
  advisory, fix is idempotent) and
  `Tests/Cases/TidyErrors/unused_imports_warn_and_fix_prunes.case`.

### 3.2 The c3 gap: untiered rows

80 L rows are active. 25 are `.Tidy`, 19 `.Report`, 1 `.OptIn`, and 35 have
no tier. Of those 35, three are ratified warnings: L0103 UnusedImport and
L0104 UnusedPrivateFn (D-LINT-TIERS1=A) and L3405 DebugTraceLeft
(D-DEBUG-DENY1=A). That leaves **32 rows to dispose of**. Each has a live
emitter (`git grep` of code, struct name or `lint_name` outside the
registry). None is dead.

Proposed dispositions. They follow the 2026-11-18 card-log list where it
exists, D-NO-WARNINGS1=A elsewhere (tidiness → Tidy, advice → Report), and
D-LINT-TIERS1=A for fmt/fix. These are implementation choices within approved
scope, not owner gates:

| Tier | Rows |
|---|---|
| Tidy (13) | L0102 UnusedParameter, L0105 UnreachableExport, L0106 UnreadField, L0107 UnbuiltCase, L0153 UnreachableState, L0304 GoneFailureArm, L0536 AcronymPathCase, L0537 FailureMarkUnused, L0619 BoundaryRule, L2421 InferredNeverReturn, L2901 EmptyTest, L3102 ImpureReason, L3103 AllowReason |
| Report (19) | L0152 DivergentStatePaths, L0203 UnpinnedScriptDependency, L0204 UntranslatedFlakeField, L0205 UnsandboxedBuildFallback, L0208 TolerantFormDecode, L0308 SqlQueryInRowLoop, L0309 StaticOnlyStruct, L0507 BranchArmTable, L0533 TailCallBlocked, L0534 MapGroupRoundTrip, L0535 DetachedImpl, L0542 FilterRebuildToRetain, L0601 SoftPublicUse, L2001 DeprecatedItem, L2101 DoctorAdvisory, L2511 HiddenCopyInLoop, L2512 DeferUnboundedLoopAlloc, L2513 DeferFnOutcomeInTransact, L2608 RegistryNameLookalike |

Notes on the choices:

- **L0507 and L0535** were listed as "fmt" on 11-18, before D-LINT-TIERS1=A.
  The cleanup for L0507 lives in `fmt --simplify`
  (`Formatter/Expressions.jet:1880`, `Statements.jet:1071`). Report keeps c3
  satisfiable now. Retiring the row waits for the §4.1 ballot.
- **L2511** is the D-COPIES-LINT1=A hidden-copy lint, which must be
  deniable. The worker must show `policy.lints.deny: [hidden_copy_in_loop]`
  fails `jet check` on a Report row. If deny only covers OptIn, use `.OptIn`.
- **L2513** describes a defer that follows the function outcome instead of
  the transaction outcome. That may be a correctness hazard rather than
  advice. Report is the floor; promoting it to Tidy or Error needs the row
  owner's reading of `Compiler/JetSema/Source/Sema/Statements/Defer.jet`.
- **L0102 and L0104** have `meaning` text ending "(warning)". L0102's text
  changes with its tier.
- **Sweep cost of the Tidy promotions** (11-18 log, re-measure before
  building): L0102 about 300 sites, L2901 about 220. Under c4 these must
  reach 0 before or together with the tier flip. L2901 (a `#Test` with no
  assertion) cannot be fixed mechanically; each site needs an assertion or a
  deletion with its reason.

Outside c3's literal "L" scope, but under D-NO-WARNINGS1: five non-L `.Lint`
rows are also untiered: E2818 UnmountedHttpRoutes, E2930
MissingAccessibleLabel, E2931 DuplicateAccessibleLabel, E2934
DuplicateLayoutConstraint, JT0101 SourceImportTodo. On 11-18 these were
given Tidy (the four E rows) and Report (JT0101). They print as default
warnings today. Tracking gap: attach them as a criterion (§5).

### 3.3 Stale cutover remnants

- `Tests/UI/l2401_positional_bool.jet` and `.stderr` (`(no errors)`) are
  named after the deleted L2401. Greenfield cutover wants the name to state
  the claim (positional Bool is silent by default), not the retired code.
- The c1 proof case `Fmt/fmt_rewrites_former_style_lints` asserts that fmt
  does *not* rewrite. Rename it when c1's proof filter is re-pointed
  (optional; renaming costs a criterion proof edit).
- The 12-04 log says `jet fix` leaves a whitespace-only line where a removed
  import was. No criterion tracks this, and `unused_imports_warn_and_fix_prunes`
  only checks that the pruned file checks clean, so it cannot catch it.

## 4. Gaps that need an owner decision

### 4.1 `jet fmt --simplify` vs layout-only fmt (ballot)

D-LINT-TIERS1=A's owner scope says "fmt is layout-only and fix applies
pruning edits". D-6858-CRITERIA1=A's design-away resolution says only that A
"reuses existing `ValueTail` detection in `jet fix` so formatting stays
layout-only (I8)". The retirement wording, "Retire `fmt --simplify`",
appears in the ballot's `detail` paragraph and in its designAway
`attempts[0]`. Its recommendation mitigation says the opposite: "choose C
instead to retain `fmt --simplify` cleanly". The live `--simplify` catalog
still does semantic rewrites in fmt:

- guard clauses and inlined temporaries (`Formatter.jet:2205`, `:2413`)
- old value-tail shapes gaining an explicit else arm (`Formatter.jet:3229-3234`)
- dropping a redundant `Val(x)` (`:3240`)
- dropping a redundant struct-literal head (`Expressions.jet:2363`)
- else-if chain to arm table (`Expressions.jet:1880`)
- classic switch to guard dispatch (`Statements.jet:1071`)
- integer fence run to range (`Statements.jet:675`)

Card #6850 ("jet fmt --simplify: guard clauses, single-use temporaries and
one corpus migration", ready, G2) pins `--simplify` in five criteria:

| #6850 c | Status | What it pins |
|---|---|---|
| c1 | open | the corpus is migrated once with `jet fmt --simplify`, and `jet fmt --simplify --check Compiler Core Jetpack Tools Examples tests` exits 0 |
| c2 | met | `--simplify` rewrites nested if/else into guard clauses, applied across Compiler, Core and Jetpack |
| c3 | verified | `--simplify` inlines a single-use temporary only when evaluation order is unchanged |
| c4 | verified | `--simplify` rewrites the old arm-table shapes (proof `fmt_arm_table_rewrite`) |
| c5 | verified | one AST-equality and second-pass stability case per enabled simplify rewrite |

These contradict both rulings above. c1 under A only obliges moving the
final return, so #6858 is not blocked. The repository is, though: it cannot
both retire `--simplify` and gate on it. Workers and the orchestrator may
not reopen or reword verified or met criteria, so any option that withdraws
#6850 c2-c5 must put that withdrawal to the owner inside the ballot itself.

Ballot options for the orchestrator to draft:

- **(a)** Move the whole catalog to `jet fix` as Safe, BehaviorPreserving
  edits. Use the same pattern as `jet_cli_fix_final_return_fixes`. Delete
  `--simplify` in the same change. Cutover list:
  - CLI and host: `CLICommands.jet:1093`, `Front.jet:390,3140`,
    `Host.jet:4901-4959` and `:4986`, `CoreSurface.jet:455`;
  - formatter gates: every `simplify` gate in
    `Compiler/JetParser/Source/Formatter/Formatter.jet`, `Expressions.jet`
    and `Statements.jet` (`git grep -n -i simplify` over those files; the
    catalog above is the rewrite set, not the gate set);
  - comments: `Compiler/JetParser/Source/Parser/ValueTail.jet:3,70` and
    `Compiler/JetSema/Source/Sema/Statements/Lints.jet:758,761`;
  - tests: `Compiler/JetParser/Tests/Formatter/Entry.jet` (2 hits), 20 cases
    and 4 CLI census/completion files;
  - docs and tools: `formatting-and-tests.md` and `Tools/Agent/FmtCorpus.jet`.

  The owner also disposes of #6850: c1 is re-worded to `jet fix`, and c2-c5
  (met or verified) are withdrawn or re-pointed at `jet fix` by the owner.
  This option is the most consistent with I8 and both rulings.
- **(b)** Ratify `--simplify` as an explicit formatter exception. This is
  option C of D-6858-CRITERIA1, which the owner rejected. Only reasonable if
  the owner reverses that.
- **(c)** Keep `--simplify` until #6850 lands, then cut over. Defers the
  contradiction without resolving it.

Prior art (from general knowledge; these pages were not fetched this
session): `gofmt -s` is precedent for simplification inside a formatter (C).
Ruff splits `ruff format` (layout) from `ruff check --fix` (rewrites), and
Biome splits format from lint/fix similarly; both are precedent for (a). Go
and Zig make unused imports and locals hard compile errors with no
run-mode exemption. Jet's Tidy tier is stricter about listing and laxer
about stopping a run.

### 4.2 Optional: an explicit `.Warning` tier

An untiered `.Lint` row silently means "default warning". That is how 35
rows drifted out of audit. Adding `Warning` to `DiagnosticTier`
(`Core/Prelude/Prelude.jet:1439`) would make every row declare its tier, and
a guard could then forbid untiered rows. `DiagnosticTier` is a public
Prelude type, so this is an owner/API choice. The fallback in §5 W1 needs no
API change: a guard with the three-code ratified-warning set.

## 5. Worker briefs (disjoint paths)

Ordering: W2 and W3 sweeps land first. They are valid on today's compiler,
because the untiered rows already print as warnings and list every site. W1
flips the tiers once W2/W3 reach 0 so that c4 stays green. W4 is
independent. All workers use one batch compiler and make zero per-worker
builds (AGENTS.md delegation). The orchestrator runs the one rebuild.

**W1: tier registry, guard, snapshots (c3).** Owns
`Compiler/Prelude/Diagnostics.jet`, `Tests/Guards/diagnostics_coverage.jet`,
`Tests/UI/**`, `Tests/UILint/**`, `Docs/Spec/diagnostics.md`.

1. Set `tier:` on the 32 rows in §3.2 (and on E2818/E2930/E2931/E2934/JT0101
   if the orchestrator attaches that criterion). Fix L0102's `meaning` and
   `why` text: its `why` (`Compiler/Prelude/Diagnostics.jet:2373`) says
   "Jet keeps this warning-only so prototypes stay unblocked", which a Tidy
   tier contradicts. L0104's meaning, ending "(warning)", is correct and
   stays.
2. Extend `diagnostics_coverage.jet` so every `severity: .Lint` row either
   has a tier or belongs to the explicit warning set {L0103, L0104, L3405}.
   Every `.OptIn` row needs a UILint witness. Put no decision IDs in the
   guard.
3. Rename `Tests/UI/l2401_positional_bool.*` to a claim name.
4. Regenerate every UI or UILint snapshot whose label changes
   (Warning → Error for Tidy; dropped from check output for Report) in the
   same change. Check `ErrorsHideTidyErrors.fixture` behavior so tidy
   findings do not join real-error snapshots (the p208 regression: 773
   rows).

Proof: `jet test Tests/Guards --filter diagnostics_coverage`, then `jet test
Compiler --profile ui` with each touched code's filter, then once
unfiltered. The `ui` profile already runs the UILint suite;
`Compiler/package.jet` defines no `uilint` and no `guards` profile. Finish
with `jet test Tests/Guards`.

**W2: Compiler-tree sweep (c4).** Owns `Compiler/**` except
`Compiler/Prelude/Diagnostics.jet` and `Compiler/JetDevServer/Tests/**`.

1. Using the batch compiler's `JET_KEEP_GOING=1 jet check --keep-going
   Compiler` listing, drive every site of the 13 future-Tidy codes to 0.
   Use `jet fix --rule <lint_name>` where a Safe edit exists (L0102,
   L0537). Fix L2901 empty tests by hand with a real assertion, or delete
   them with the reason in the commit body.
2. Fix every existing check error in the tree.

Proof: `JET_KEEP_GOING=1 jet check --keep-going Compiler` exits 0 and the
future-Tidy codes have 0 rows (record the counts).

**W3: non-Compiler sweep (c4).** Owns `Core/**`, `Jetpack/**`, `Tools/**`
(excluding `Tools/Tower/.tower/`) and `Examples/**`. Same steps as W2.
Golden outputs change only when an example's own output changes, with the
reason checked against the spec.

Proof: `jet check --keep-going` over `Core Jetpack Tools Examples` exits 0.
Examples goldens pass on O0, O1, O2 and web for every touched example.

**W4: devserver package (c7).** Owns `Compiler/JetDevServer/Tests/**`.
Run the c7 proof. #6839 c62 is now `met`, so re-measure first. Port or
delete each stale test with its reason.

Proof, exactly as c7 states it: `JET_KEEP_GOING=1 jet check
Compiler/JetDevServer/Tests` rc=0, then `jet test
Compiler/JetDevServer/Tests/LiveInspect.jet` and `jet test
Compiler/JetDevServer/Tests/Canvas/DebugSourceGit.jet` pass. c7 needed more
than 6G on 12-04, so set `SLOT_MEMORY_MAX` to match and run it as the one
heavy job.

**Not assigned until the §4.1 ballot resolves:** the `--simplify` cutover.
Writing (a) now would collide with #6850's open c1.

## 6. Orchestrator Tower actions (workers never write Tower)

1. Apply A's exact replacement texts (in `decision show
   D-6858-CRITERIA1`, `detail` field, "Exact replacement texts for A") to
   c1, c2, c3, c5 and c6 with `card criteria 6858 --edit n --text …`. Reword
   the title and body as A's technical note says.
2. Reset c2 to open as A says. Then re-verify c1, c2, c5 and c6 against the
   new texts on a current dev compiler. The recorded evidence is on
   `109c83dcd23`/`c44d083bfd0`, 9+ commits behind `743ace5c7a0`. Re-use the
   cited cases: `Fmt/fmt_rewrites_former_style_lints`,
   `LintPositionalBool/positional_bool_argument_opt_in_and_fix`,
   `TidyErrors/tidy_errors_run_vs_check`, both warning matrices,
   MarkerImport and QualifiedMarker, and `unused_import_` on UILint.
3. Attach as criteria on #6858: the five non-L untiered `.Lint` rows (§3.2),
   and the `jet fix` whitespace-only-line defect (§3.3).
4. Draft the §4.1 ballot (layout-only fmt vs `--simplify` and #6850), and
   optionally §4.2.
5. Close order: c3 (W1, after W2/W3), c4 (W2+W3), c7 (W4), then the
   targeted close gate. That gate is a repo-wide `jet check --keep-going`
   plus `jet test Tests/Guards` on the batch compiler, with zero new
   failures against the last full-suite baseline. `jet test Tests/Guards`
   stands in for AGENTS.md's `jet test Compiler --profile guards`, because
   `Compiler/package.jet` defines no `guards` profile; record it that way.

## 7. Attacked claims

- *"c1/c2/c5/c6 are done."* Their substance holds in source and in the
  recorded cases. Their texts are not the ratified ones, and c2's mandated
  reset never happened. They are done only after §6.1–6.2.
- *"A requires retiring `--simplify`."* Only through the ballot's `detail`
  paragraph and its designAway `attempts[0]`; the design-away resolution
  says only that formatting stays layout-only, and the recommendation
  mitigation points the other way. The c1 replacement text itself obliges
  only the final-return move. Treating the full retirement as binding
  without a ballot would override #6850's open c1 and its verified c3-c5,
  so §4.1 goes to a ballot.
- *"Report-tier rows are deniable."* The tier doc comment
  (`Prelude.jet:1432-1438`) defines deny only for `.OptIn`. W1 must prove
  deny on L2511 before choosing Report over OptIn.
- *"Tidy promotion is cheap."* It is not. The 11-18 counts put L0102 and
  L2901 at about 520 sites combined, and p208 showed that tier flips without
  same-change snapshot regeneration cost hundreds of suite rows. Hence the
  sweep-first order.
