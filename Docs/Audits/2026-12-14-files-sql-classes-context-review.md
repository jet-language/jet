# Design and cutover review: core.files Windows facts and Jetpack restore, SQL statement classes, task-context reads (#3593, #4520, #5025)

Date: 2026-12-14. Tree: `dev` tip `743ace5c7a0` ("dev: Batch-21 — #7011 c2
marker sites, #7061 c3/c4/c8, #7030 effect provider traits, #7077 c5
SQL/DB/Data, and closure capture-copy fix").

This review was read-only. No repository file and no Tower record was changed,
and no compiler, test or build ran. Every behavioral claim is either a source,
git-object or Tower read made in this session, or it is marked **[not run]**
or **[unverified]**. The criteria below are the live open rows from
`node Tools/Tower/tower.mjs card show N`, and the decisions come from
`node Tools/Tower/tower.mjs decision show ID`. Verified and done rows are left
out, except one `met` row that needs a hygiene flag (§3.1).

This version folds in a same-day adversarial review of the first draft. That
review found a missed ratified decision (D-MAGIC-W2-SEAMS1), existing cases
under every #4520 proof filter, an incomplete Batch-21 inventory, misreported
proof fields, and gaps in the worker briefs. Each is corrected below.

Authority order applied (AGENTS.md): (1) owner instruction, (2) a ratified
decision, (3) spec, (4) contract, (5) skill. Where a later ratified decision
contradicts an open criterion's text, or two ratified decisions contradict each
other, the review says so and routes the fix to the orchestrator or the owner. Workers
never reword, narrow, defer or close criteria, and never write to Tower.

---

## 0. Verdict summary

| Card | Open | Verdict |
|---|---|---|
| #3593 core.files | c17, c20, c22 | **Blocked for c17/c20; c22 is a port, not a restore.** The Jet surface for c17/c20 is built. The provider is Linux-only and the Windows support card #525 is **frozen**, so no Windows runner can produce the proof the criteria name. For c22, 43 of the 45 cut Jetpack paths are present and listed in `Jetpack/Bootstrap/sources.list`; the other two were renamed or deleted on purpose. What remains is the `inspect sbom`/`build --sbom` port and a whole-Jetpack check with 0 errors **[not run]**. |
| #4520 SQL classes | c1–c6 (all) | **Do not build until the owner reconciles two ratified decisions.** D-SQL-CLASS1/GUARD1=A (2026-10-04) spell the classes `SQL.Query`… with `SQL.Mutation.all_rows{…}` plus an `omit_where` grant. D-MAGIC-W2-SEAMS1=A (2026-12-02) spells them `SQLQuery`… with `.allow_purge("reason")`. That is two mechanisms for one meaning (I8). Batch-21 built part of SEAMS1's surface, plus an unballotted remainder (`as_*`, `*_typed`, `execute_mutation`, `*_dynamic`, `migrate_schema`, `SQLDynamic.raw`, `purge_reason`, `from_sql`/`as_sql`). Existing cases already match the c1, c2, c3 and c6 proof filters while those criteria are unmet. c4 and c5 should become their own cards. |
| #5025 Context | c2, c13, c18, c19, c21, c22 (+ c9 flag) | **c2/c13/c19 contradict D-CONTEXT-READ2=A** (ratified 2026-11-28) and must be amended by the orchestrator before anyone builds them. The c21/c22 premises are stale: routing now exists, so they need a proof run plus one golden extension. c18 lacks only a bench row, and `spec.md:1310` still carries pre-READ2 "pure" wording. c9 sits at `met` with evidence "Moved to #6958 c12", which is a hygiene flag. |

---

## 1. #3593 — core.files store-grade primitives (G3 P1, phase ready)

### 1.1 Open criteria (live, verbatim)

- **c17** "On Windows, Stat.size_on_disk and Stat.changed follow the
  D-CORE-FILESTAT1=A definitions (they deviate since 3ec4f6b0c). Proof:
  `jet test Compiler --profile cases --filter Files/stat_windows_terms` on a
  Windows runner." Proof field: none.
- **c20** "Stat reports a Windows reparse-point fact, which the Jetpack registry
  needs, as the ballot D-STAT-REPARSE1 (on the ballot list (2026-11-15))
  settles its shape. Proof: `jet test Compiler --profile cases --filter
  Files/stat_reparse_point` on a Windows runner." Proof field: none.
- **c22** "The Jetpack files cut from the build for missing Core file APIs are
  restored on the APIs this card adds (or rewritten to the D-FSOPS1=A surface)
  and the Jetpack package checks with 0 errors." Proof field:
  `{"profile":"packages","filter":"Store"}`.

### 1.2 Findings

**c17/c20: the Jet layer is done; the Windows provider does not exist.**

- `Core/Files/Files.jet:403-424` declares `Stat` (struct head at :407) with
  `size_on_disk: Int`, `changed: DateTime` and `reparse_tag: U32?`.
- `:2128-2146` defines the `REPARSE_TAG_*` constants, and
  `is_name_surrogate(tag)` at `:2149` tests the `0x20000000` bit. This is
  exactly D-STAT-REPARSE1=A ("Stat.reparse_tag: U32?", a named predicate, no
  stored Boolean).
- `stat_from_row` (`:2164`) decodes slot 13.
- The Unix `#Test` at `:6243` covers the constants and the decoding.
- The only stat provider is `compiler_fs_stat_row`
  (`Compiler/JetRuntime/Source/CompilerFS.jet:612-644`). It reads the statx
  layout:
  - mode bits;
  - `blocks * 512` for `size_on_disk` (`:634-635`);
  - st_ctim for `changed`;
  - **a hard-coded `0` reparse tag** (`:641`).
- `Compiler/JetRuntime/Source/FilesPathOps.jet:704-705` says
  "cfg!(windows): this runtime is the Linux pack". Searching
  `Compiler/JetRuntime/Source` for `CreateFileW`, `kernel32` or
  `GetFileInformationByHandle` finds nothing.
- The Windows mapping that D-CORE-FILESTAT1=A asks for (volume serial,
  128-bit file id, NumberOfLinks, `ChangeTime`, `AllocationSize`) has no code.
  Neither does the `FileAttributeTagInfo` read needed for the reparse tag.
- `Tests/Cases/Files/` holds only `stat_follow_identity_ns.case`: no
  `stat_windows_terms` or `stat_reparse_point` case.
- Tower: #525 "macOS and Windows native support: C ABI runtime matrices, OS
  facts, …" is **frozen**. No other open card provides a Windows runtime pack
  or runner. A proof that skips without Windows proves nothing (AGENTS.md).

**The `Stat` doc comments describe Windows behavior nothing implements.**
`Files.jet:418` says `size_on_disk` is "`AllocationSize` from
`FileStandardInfo`" on Windows, and `:421` says `changed` is "`ChangeTime` from
`FileBasicInfo` on Windows". No provider produces either. That is a doc claim
ahead of the build, and it belongs with c17 (§1.4).

**c20's text is stale.** D-STAT-REPARSE1 was **ratified A on 2026-12-05**, but
the criterion still says "on the ballot list". Option A's text also requires:

- a no-follow object by default;
- a held-handle resolver for Refuse;
- unknown tags kept visible;
- `None` on Unix as a true absence.

The Unix half is built: `Files.jet:2731` consumes the tag in link refusal.

**Prior art for c20's shape.** REPARSE1=A matches the strongest existing
designs:

- Python exposes the raw tag as `os.stat_result.st_reparse_tag`, with
  `stat.IO_REPARSE_TAG_SYMLINK`, `IO_REPARSE_TAG_MOUNT_POINT` and
  `IO_REPARSE_TAG_APPEXECLINK` as named constants
  (<https://docs.python.org/3/library/os.html#os.stat_result.st_reparse_tag>,
  <https://docs.python.org/3/library/stat.html>). That is the same
  raw-tag-plus-constants shape as REPARSE1=A.
- Rust exposes the raw attribute word through
  `std::os::windows::fs::MetadataExt::file_attributes` and leaves the constants
  to the caller
  (<https://doc.rust-lang.org/std/os/windows/fs/trait.MetadataExt.html>). It
  has no reparse-tag field.

Jet's `reparse_tag: U32?` plus `is_name_surrogate` is Python's shape with a
true absence on Unix, which neither peer has.

**c22: the cut has a recorded origin, and the census is already answerable.**

- Commit `2b88dbdb228` (2026-10-05, "bootstrap: scope the shared Jetpack block
  to what type-checks without Core directory handles (A1)") removed exactly 45
  `Jetpack/` lines from `Compiler/Bootstrap/sources.list`. By package:
  PackageModel 26, Publication 5, Recipe 5, Foundation 3, TrustRoot 3, Store 2,
  Provider 1. Examples:
  - `Jetpack/PackageModel/Source/Authority/NoFollowWalk.jet`;
  - `Jetpack/Publication/Source/{SBOM,Sign,Advisory,Resolve,SemVer}.jet`;
  - `Jetpack/Store/Source/Lifecycle/PinnedDirectory.jet`;
  - `Jetpack/TrustRoot/Source/{Identities,CacheReceipts,Metadata}.jet`.
- Census of those 45 paths against today's tree:
  - **43 exist and every one is listed** in `Jetpack/Bootstrap/sources.list`;
  - `Jetpack/Recipe/Source/Build/ConfinedFs.jet` was renamed to
    `ConfinedFS.jet` in `ba783d11b91` (the TitleCase folder sweep) and is
    listed at `sources.list:554`;
  - `Jetpack/Foundation/Source/CoreImports.jet` was deleted on purpose in
    `a3436a9533c` ("each assembled file imports the Core modules it uses;
    delete CoreImports.jet").
- The same commit moved the `jet inspect audit|sbom` host port into
  `Compiler/JetCli/Source/Cli/InspectSupply.jet` (292 lines in that tree).
  Commit `2abbfb6dca2` deleted it, with the message "the audit/sbom host port
  stays in history (bf658e410) until D-FSDIR1". That pointer is wrong:
  `bf658e410` is an unrelated four-file commit (Evidence.jet,
  TestingComparison.jet, LintPolicy.jet, PackageFacts.jet) whose tree does not
  hold the file. The port is recoverable with
  `git show 2b88dbdb228:Compiler/JetCli/Source/Cli/InspectSupply.jet`. That is
  the pre-rename path; today's directory is `Compiler/JetCLI/Source/CLI/`.
- Current CLI state:
  - `jet inspect audit` is built (`Compiler/JetCLI/Source/CLI/InspectB.jet:891-911`);
  - `jet inspect sbom` is still `jet_cli_not_ported("inspect sbom")`
    (`InspectB.jet:913-919`);
  - the package form `<package build with --sbom>` is still unported
    (`Compiler/JetFoundation/Source/Registry/CLICommands.jet:781,877`).
- Both sbom rows name `card: 6418`, which Tower shows as **done**. They are
  not alone: **48** `ported: false` rows in `CLICommands.jet` name
  `card: 6418`, so 48 unported forms point at a closed owner.
- `Jetpack/Bootstrap/sources.list` lists 68 of the 69
  `Jetpack/Store/Source` `.jet` files. The one left out is `Build/package.jet`.
- So c22's remaining work is the `inspect sbom`/`build --sbom` port plus
  "the Jetpack package checks with 0 errors" **[not run]**. It is not a file
  restore. The old claim that nothing in the tree lists what was cut holds
  only for the old compiler list; the Jetpack list now covers every surviving
  path.
- Many Jetpack sources still carry "#3593" gate comments. `git grep -l '#3593'
  -- Jetpack` finds 23 files:
  - `Jetpack/Foundation/Source/TreeHash.jet` (`:565,914,947,1069,1075`);
  - `Jetpack/Foundation/Tests/TreeHashPublication.jet`;
  - 10 files under `Jetpack/Publication/Source/` (including
    `Registry/{Cache,Metadata,OCI,Trust,Verify}.jet`);
  - 9 files under `Jetpack/Publication/Tests/`;
  - `Jetpack/Provider/Tests/RegistryCLIComposition.jet:19`;
  - `Jetpack/Store/Tests/StoreCache.jet`.

  These comments mark Core-file debt that may or may not be paid. The test
  files sit outside `Tests/Guards/card_citations.jet`'s scan root
  (`CARD_CITE_ROOT: "Tests"` at `:7`), so no guard catches card numbers in
  `Jetpack/*/Tests`.

### 1.3 Claims attacked

- *"c22 is a restore."* Refuted by the census above. Every surviving cut path
  is back on the Jetpack list. The open work is the sbom port and a clean
  whole-Jetpack check.
- *"`packages Store` proves c22."* It does not cover the criterion. The cut
  files are mostly PackageModel, Publication, Recipe and TrustRoot, plus the
  CLI sbom/audit port, and the Store filter exercises none of them. The proof
  field is narrower than the text. The orchestrator should attach an extra proof row to
  c22: a whole-repo `jet check --keep-going` with 0 Jetpack errors, plus an
  `inspect sbom` case. Workers may not edit it.
- *"D-FSDIR1 gates the sbom port."* `tower decision show D-FSDIR1` returns
  "no decision". The only file-ops decision on record is D-FSOPS1=A
  (2026-07-07), which c22 already names. The gate name in the commit message
  is dead, and so is its history pointer.

### 1.4 Gates for the orchestrator and the owner

1. **Owner:** unfreeze #525, or charter a narrow Windows runtime-pack plus
   runner card, or rule c17/c20 out of #3593's scope (a scope move). Until then
   the orchestrator records c17/c20 as blocked by that card. Recording the dependency is not
   narrowing the criterion.
2. **Orchestrator:** record on c17 that the `Stat` doc comments (`Files.jet:418,421`)
   describe Windows behavior no provider implements. Either c17's build makes
   them true, or they must say the Windows terms are unbuilt.
3. **Orchestrator:** refresh c20's prose to cite the ratified D-STAT-REPARSE1=A. This is
   a factual update, not a scope change.
4. **Orchestrator:** re-home the 48 not-ported `card: 6418` rows from done #6418 to
   live owners. The two sbom rows go to c22 (or a new card), and W3 removes
   only those two once the port lands.
5. **Orchestrator:** attach the whole-Jetpack check and the `inspect sbom` case to c22
   as proof rows (§1.3).

---

## 2. #4520 — SQL statement classes (G3 P2, phase planning)

### 2.1 Open criteria (live, verbatim)

The `proof` field is the structured row Tower stores. Text-named proofs are
quoted inside the criterion text.

- **c1** "D-SQL-AUTHORITY1=A is built: DB.Schema is inferred and enforced on
  migration and table-change routes." Proof field:
  `{"profile":"cases","filter":"SQL/schema_authority_"}`.
- **c2** "D-SQL-GUARD1=A is built: a statement missing WHERE gets the reminder,
  purge intent is marked, and exact omission grants survive transport. Proof:
  `jet test Compiler --profile cases --filter SQL/guard_` and `jet test
  Compiler --profile ui --filter sql_missing_where`." Proof field: none (the
  proof is named in the text).
- **c3** "D-SQL-RAW1=A is built: SQL.raw is the one audited gate, it takes a
  reason, and its facts survive transport." Proof field:
  `{"profile":"cases","filter":"SQL/raw_gate_"}`.
- **c4** "D-SQL-SAFETY=A is built: a schema map with per-table ownership,
  offline `jet db pull`, `diff` and `migrate`, and jet-db.lock." Proof field:
  `{"profile":"cases","filter":"DB/schema_map_"}`.
- **c5** "D-LANG-IN-LIBS=A is built: Target and SQL-rules libraries are
  admitted through authority.trust.compiler with direct-dependency hash
  admission, data-only providers, duplicate refusal and offline execution."
  Proof field: `{"profile":"cases","filter":"Authority/lang_in_libs_"}`.
- **c6** "D-SQL-CLASS1=A is built: ordinary SQL{...} literals carry an inferred
  Query, Mutation, Schema or Dynamic class that every receiving method (query,
  execute and the rest) enforces; the class survives return, storage and web
  decode; forged tags, altered bindings and stale identities are refused.
  Proof: `jet test Compiler --profile cases --filter SQL/statement_class_` and
  `jet test Compiler --profile ui --filter sql_class_mismatch`." Proof field:
  none (the proof is named in the text).

The c4 and c5 filters match no file today (no `Tests/Cases/DB/*schema_map_*`,
no `Tests/Cases/Authority/*lang_in_libs_*`).

Decisions in play, all ratified A:

- D-SQL-CLASS1, -AUTHORITY1, -GUARD1, -RAW1 and -SAFETY (2026-10-04);
- D-LANG-IN-LIBS (2026-10-04);
- D-DB-TABLE1 (2026-11-15), relevant to c4 (§2.3);
- **D-MAGIC-W2-SEAMS1 (2026-12-02, card #7077)**, whose Choice 4 names the
  Batch-21 types and `allow_purge` (§2.2).

### 2.2 What the ratified texts fix, and where they conflict

**D-SQL-CLASS1=A** (option A body). The example in the decision:

```
fn deletion() -> SQL.Mutation { SQL.Mutation{"DELETE … RETURNING name"} }
scope.query_one(SQL.Query{"SELECT name FROM person WHERE id = 8"})
// execute(SQL.Schema{"DROP TABLE person"}): compile type refusal
```

The sinks it names:

- `query_one(scope, Query|Mutation|Dynamic)`;
- `query_all(…)`;
- `execute(scope, Mutation|Dynamic) -> Int`;
- `migrate(scope, name, steps: [Schema|Dynamic])`.

"Wrong known class/result kind fails compilation." The class is therefore a
**type**, spelled `SQL.Query`, `SQL.Mutation`, `SQL.Schema` and `SQL.Dynamic`,
and it flows through returns.

**D-SQL-RAW1=A** adds "one unchecked constructor `SQL.raw(text, omit_where:)`
inside lexical `#Unsafe(reason)`", recording site, reason and package digest.
Its example notes that a planned purge through `SQL.raw(text, omit_where: true)`
"still needs omission grant plus DB.Write and row policy".

**D-SQL-GUARD1=A** adds:

- `SQL.Mutation.all_rows{…}`;
- an `omit_where: true` grant under the package's `db` authority, checked on
  every execution;
- a teaching diagnostic with two repairs.

**D-MAGIC-W2-SEAMS1=A**, Choice 4 ("SQL statement classes and purge safety",
shared by options A, B and C), says: "`SQL{...}` produces class-typed values
(`SQLQuery`, `SQLMutation`, `SQLUnfilteredMutation`, `SQLSchema`,
`SQLDynamic`). `db.execute` rejects `SQLUnfilteredMutation` at compile time
unless `.allow_purge("reason")` converts it to `SQLMutation`." Every option's
code line ends `db.execute(SQL{DELETE FROM logs}.allow_purge("retention")!)!`.
Its source audit is `Docs/Audits/2026-12-02-magic-extraction-wave2-review.md`,
whose owner-ballot item 4 (`:46`) names `SQLQuery`/`SQLMutation`/`SQLSchema`.

**The conflict.** Two ratified decisions spell one meaning two ways:

- Class types: nested `SQL.Query`… (CLASS1) against flat `SQLQuery`…
  (SEAMS1).
- Purge intent: `SQL.Mutation.all_rows{…}` plus the `omit_where` grant
  (GUARD1, with RAW1's `omit_where:` parameter) against
  `SQLUnfilteredMutation.allow_purge("reason")` (SEAMS1). SEAMS1 does not say
  whether the omission grant survives.

The owner gate is therefore not "choose a spelling". It is "reconcile two
ratified decisions into one mechanism" (I8), with both IDs on the ballot. If
the owner keeps SEAMS1's flat names, the `SQL.Query` nesting question (§2.4)
is moot.

**History.** `allow_purge` and `purge_reason` first landed in `7623ed65d4f`
(2026-11-27, "land #4520 Wave 1"), were removed in `0be88c8eac6` (2026-12-07),
and came back in `743ace5c7a0`. The flat class types, `migrate_schema` and the
`*_typed`/`*_dynamic` sinks are new in `743ace5c7a0`. The churn is itself a
sign that the reconciliation is overdue.

### 2.3 Findings (`Core/DB/DB.jet`, 9889 lines)

**One runtime-tagged struct.** `SQL` (`:1146`) holds a runtime `SQLClass`
(`:635`). The version-1 Encode/Decode path re-verifies its facts through
`sql_verify` (`:981`). That covers part of c6: forged tags, bindings and stale
identities.

**Compile-time checking reaches literals only.**

- The `SQLRoute` marker (`:842`, misuse check `:890`, E2728 at `:858`) checks a
  `SQL{…}` written directly at the call. Anything else is checked at run time
  (`sql_run_facts`, `:803`).
- So the ratified `fn deletion() -> SQL.Mutation` → `execute(SQL.Schema…)`
  compile refusal is **not built**.
- `Tests/UI/sql_class_mismatch.jet:14` exercises only the literal form.

**Existing cases already match every live #4520 proof filter.** These exist,
each running `jet run`, `jet build -O1` and `jet build --release`:

- `Tests/Cases/SQL/statement_class_enforcement_and_transport.case` (c6);
- `Tests/Cases/SQL/guard_missing_where_and_all_rows_intent.case` (c2);
- `Tests/Cases/SQL/raw_gate_and_transport.case` (c3);
- `Tests/Cases/SQL/schema_authority_routes.case` (c1).

`Docs/Spec/Reference/core-domain-contracts.md:9-45` cites them as the
contract's evidence. Running the criteria's proofs today would therefore
likely **pass [not run]** while every criterion is still unmet: a proof that
proves nothing. What each case lacks against its criterion's text:

- `statement_class_…`: compile refusal through return and storage (its
  `return_store=` line shows the class surviving, not a refusal), and any web
  step.
- `raw_gate_…`: its expected stdout carries
  `"audit":{"site":"main.jet:13:16","reason":"","package_digest":""}`. The
  case encodes the unmet "takes a reason".
- `guard_…`: the fixture's authority is
  `{ allow: [DB, DB.Add, DB.Read, DB.Replace, IO] }` with no `omit_where`
  grant, and its expected stdout ends `purged_rows=3`. That contradicts
  GUARD1/RAW1 ("execution still needs omission grant"). This is a **live
  behavior defect against a ratified decision**, not only missing proof.
- `schema_authority_…`: covers which route accepts which class, not inference
  or enforcement of `DB.Schema` in effect rows.

Closing these criteria means **changing those expected outputs**, each with
its spec reason, not only adding cases.

**Batch-21 added a parallel class API** (commit `743ace5c7a0`, filed under
#7077 c5). Its full `Core/DB/DB.jet` inventory:

- types `SQLQuery`, `SQLMutation`, `SQLUnfilteredMutation`, `SQLSchema` and
  `SQLDynamic` (`:1566-1934`);
- `SQL.as_query/as_mutation/as_schema/as_dynamic` (`:1342-1351`), each
  returning `… DBError!`;
- `from_sql` and `as_sql` on `SQLQuery`, `SQLMutation`, `SQLSchema` and
  `SQLDynamic` (`:1596/1604`, `:1670/1678`, `:1801/1809`, `:1879/1896`);
- `allow_purge(reason)` on `SQL`, `SQLUnfilteredMutation` and `SQLDynamic`
  (`:1354`, `:1731`, `:1887`), and `purge_reason` (`:1690`);
- **a second raw gate `SQLDynamic.raw`** (`:1874`);
- sinks `query_typed`/`query_one_typed` (`:2880`, `:2885`, `:3020`, `:3025`)
  and `execute_mutation` (`:2891`, `:3030`);
- sinks `query_dynamic`/`execute_dynamic` (`:2896`, `:2901`, `:3035`,
  `:3040`);
- **a second schema route `migrate_schema`** (`:6231`) beside `migrate`
  (`:6212`);
- exports in `Compiler/Prelude/Core.rows`, `CoreTraits.rows` and
  `CoreUnits.rows`;
- cases `Tests/Cases/SQL/class_typed_sql_and_allow_purge.case` and
  `unfiltered_mutation_rejected_by_execute.case`.

Measured against the ratified texts:

- **Covered by SEAMS1:** the five flat type names, `allow_purge(reason)`, and
  `execute` refusing `SQLUnfilteredMutation`
  (`unfiltered_mutation_rejected_by_execute.case` checks that refusal with
  `jet check`).
- **Short of SEAMS1:** SEAMS1 says `SQL{...}` **produces** class-typed values.
  Batch-21 keeps `SQL{...}` returning `SQL` and narrows at run time
  (`as_query()` returns `DBError!`).
- **Unballotted (no decision names them):** `as_*`, `from_sql`/`as_sql`,
  `query_typed`/`query_one_typed`, `execute_mutation`,
  `query_dynamic`/`execute_dynamic`, `migrate_schema`, `SQLDynamic.raw` and
  `purge_reason`. #7077 c5's text ("SQLRowLoop.jet …, DataFilterSQL.jet, and
  DBPolicySQL.jet move to Core/DB & Core/Data") authorizes none of them.
- **I8 duplicates:** `SQLDynamic.raw` against RAW1's "one unchecked
  constructor"; `*_typed`, `execute_mutation` and `*_dynamic` against the one
  `query_one`/`query_all`/`execute` set; `migrate_schema` against `migrate`.

**The taint gate misses the second raw (static reading, [not run]).**

- `Compiler/JetSema/Source/Sema/Taint.jet:606-610` deny lists name `"SQL.raw"`,
  `"HTML.raw"` and `"Sh.raw"` only.
- A method destination is built in `sema_taint_method_destinations`
  (`:1337-1359`). For a bare identifier receiver it is
  `"<receiver ident>.<method>"` or `"<module row>.<method>"` (`:1340-1344`).
  For a module-qualified `.Field` receiver, such as the Batch-21 fixture's
  `db.SQLDynamic.raw(text)` (`ClassTypedSQLAndAllowPurge/main.jet:10`), the
  function adds no destination at all (`:1356`), assuming the call reaches it
  as a method call.
- The deny check is `sema_effect_covers` → `effect_scope_covers`
  (`Compiler/JetFoundation/Source/Policy/EffectScope.jet:228`), a dotted-scope
  cover. `"SQL.raw"` does not cover `"SQLDynamic.raw"`.
- So statically, a Net/FS/Env/Exec/FFI-tagged string reaches `SQLDynamic.raw`
  without E0721 in either spelling. A taint case must prove the refusal after
  the one-gate cutover.
- `SQLDynamic` has `impl DSL` at `:1907`, so E0387
  (`Compiler/JetSema/Source/Sema/Expressions/Constructors.jet:2504-2510`)
  does gate it. The `#Unsafe` half is fine.

**RAW1 is incomplete.**

- `SQL.raw` (`:1302`) needs `#Unsafe`: E0387 at `Constructors.jet:2504-2510`.
- But `SQLAudit` (`DB.jet:697-706`) is written with `reason: ""` and
  `package_digest: ""` (`:769`), and `raw_gate_and_transport.case` expects
  exactly that. c3's "takes a reason" is unmet.

**GUARD1 is unbuilt, and the guard case encodes the gap.**

- There is no `all_rows` intent constructor.
  - `DBScope.all_rows` (`:2760`) is a scope selector, not a statement.
  - No `omit_where` grant appears anywhere in package authority, so the guard
    fixture purges three rows with no grant (above).
- `Tests/UI/sql_missing_where.stderr` offers only "add a WHERE … or write
  `WHERE true`". It also rides the generic `Jet.DSLRejected` code instead of a
  dedicated registered code. I4 needs a registered code, what/why/fix text and
  a snapshot (`Tests/Guards/diagnostics_coverage.jet`) when the code is split.

**AUTHORITY1 is reached by a name special case.**

- `migrate` (`:6212`) declares `-[DB.Read, DB.Add, DB.Replace, Time.Wait, State]>`.
- `DB.Schema` is injected in sema by `sema_effect_core_db_schema_callee` →
  `callee_key.ends_with(".migrate")`
  (`Compiler/JetSema/Source/Sema/Effects/Checks.jet:5061-5063`, `:5084-5086`).
- The check does live in sema, so I3 holds. The finding is I8: a compiler
  string match on a library name where the library row should declare its own
  leaf.
- Batch-21's `migrate_schema` (`:6231`) already declares `DB.Schema` in its
  own row. That proves the root fix (declare the leaf on `migrate`, delete
  `sema_effect_core_db_schema_callee`) is expressible today. `migrate_schema`
  itself should then go, since it duplicates `migrate`.
- "Table-change routes" (ALTER and DROP through Dynamic) need the same declared
  route.
- `Tests/UI/db_schema_authority_required.*` must keep passing through the
  declared row once the special case is gone.

**The sink spelling differs from the ballot.**

- Code: `query` (`:2838`, `:2975`), `query_one` and `execute`.
- Ballot: `query_one`/`query_all`.
- c6's own text says "(query, execute and the rest)". This is
  **[unverified]**: no later decision found renaming `query_all` → `query`
  (`tower decision list` shows only D-SQL-SCRIPT1 for SQL).

**c4 and c5 have no code, and c4 carries a second decision conflict.**

- No `#DBTable` or schema map, no `jet db pull/diff`, no `jet-db.lock`.
- `jet db` exists with a different versioned workflow,
  `migrate new/preview/status/target/apply/step/rollback/resume`
  (`Compiler/JetFoundation/Source/Registry/CLICommands.jet:164-171`). The two
  must be reconciled.
- D-SQL-SAFETY=A's example declares a table with a row-type marker:
  `#DBTable("person") struct Person { #DBPrimary id: I64, … }`. D-DB-TABLE1=A
  (2026-11-15) chose a table **value**, `db.Table<K,T>` from
  `store.table(name, key:)`, over its option B, "a marker on the row type".
  That is a second conflict between ratified texts, and it must be settled
  before c4 is designed.
- There is no `authority.trust.compiler` (only `trust: {default/ci/services/require}`).

**No web tier.** No `Tests/Cases/SQL/*.case` has a web step. The cases that
run step `jet run`, `jet build -O1` and `jet build --release` only, and
`unfiltered_mutation_rejected_by_execute.case` steps `jet check` only. c6 says
"web decode". A build
alone proves nothing about decode. The repository form that runs web output is
a `jet build --target web` step followed by `step web: node app.js` with
`cwd: .jet/build` and an expected stdout, wrapped in `when tool node … end when`
(`Tests/Cases/AllocatorFamilies/checked_alloc_is_chosen_at_build_time.case:37-44`).
Because `when tool node` skips on a machine without node, the proof run must
record that node was present.

### 2.4 Claims attacked

- *"Batch-21 delivered statement classes."* No. It delivered part of SEAMS1's
  surface as a runtime narrowing API (`as_query()` fails at run time) and left
  `SQL{...}` returning the untyped `SQL`. Neither CLASS1's nor SEAMS1's
  compile-time refusal through returns exists.
- *"The Batch-21 public API has no ballot."* Half wrong. SEAMS1 ratifies the
  five flat type names and `allow_purge`. It names none of the remainder
  listed in §2.3.
- *"`SQL.Query` can be spelled today."* **[Unverified].** `SQL` is a struct
  (`:1146`). The spec speaks of structs inside module bodies, but no source
  found here declares a type nested in a struct. Batch-21's `SQLQuery` may
  reflect that wall. This matters only if the owner keeps CLASS1's spelling;
  if Jet cannot express it, the respelling or type nesting goes on the same
  reconciliation ballot. It is not a worker's call.
- *"Existing cases prove nothing is built."* Wrong in the other direction: they
  prove parts are built (runtime class, transport, literal refusal) and, in
  the guard case, they pin a defect as expected output.
- *"Strongest existing designs."* The prior art, with sources:
  - sqlx: `query!` checks SQL at compile time against a live database named by
    `DATABASE_URL` or against saved offline data
    (<https://docs.rs/sqlx/latest/sqlx/macro.query.html>).
  - jOOQ: statement kinds are types. Only `ResultQuery<R>` carries `fetch()`,
    but `Query.execute()` is on every query, selects included
    (<https://www.jooq.org/javadoc/latest/org.jooq/org/jooq/ResultQuery.html>).
  - Diesel: `RunQueryDsl::load` needs a query with a result type, so loading
    rows from an UPDATE without RETURNING is a type error. But `ExecuteDsl` is
    blanket-implemented for any `QueryFragment + QueryId`, so `execute` on a
    SELECT compiles
    (<https://docs.diesel.rs/2.2.x/diesel/query_dsl/methods/trait.ExecuteDsl.html>,
    <https://docs.diesel.rs/2.2.x/diesel/query_dsl/trait.RunQueryDsl.html>).
  - Go `database/sql`: `DB.Query` and `DB.Exec` take a plain string, so a wrong
    statement kind surfaces only at run time (<https://pkg.go.dev/database/sql>).

  The first draft said Diesel makes `execute` on a `SELECT` a type error. The
  ExecuteDsl blanket impl shows it does not. CLASS1=A, and SEAMS1's
  `SQLUnfilteredMutation` refusal, are **stricter** than every peer: they
  refuse in both directions (`execute` of a Query, `query` of a Mutation
  without RETURNING), they add purge intent as a type, and they add a sealed
  transport record. That is the right model under either spelling. The
  Batch-21 runtime `as_*` narrowing reproduces Go's weakness under typed names.

### 2.5 Gates for the orchestrator and the owner

1. **Owner (ballot):** reconcile D-SQL-CLASS1/GUARD1 (and RAW1's
   `omit_where:`) with D-MAGIC-W2-SEAMS1 Choice 4 into one mechanism. Both IDs
   go on the ballot. The ballot must settle:
   - the class type spelling: nested `SQL.Query`… (needs type nesting, §2.4)
     or flat `SQLQuery`…;
   - the purge-intent form: `SQL.Mutation.all_rows{…}`, or
     `SQLUnfilteredMutation.allow_purge("reason")`, or one of them plus the
     other deleted;
   - whether the `omit_where` grant survives under either form;
   - that `SQL{...}` yields the class type statically (both decisions agree on
     this; Batch-21 does not);
   - the fate of each unballotted Batch-21 name in §2.3: ratify or delete
     (greenfield).
2. **Orchestrator:** add a criterion to #4520 (or a regression criterion naming
   `743ace5c7a0`) for the unballotted Batch-21 remainder: delete or rename
   per the ballot, and migrate or delete
   `class_typed_sql_and_allow_purge.case` and
   `unfiltered_mutation_rejected_by_execute.case`.
3. **Orchestrator:** attach to c2 the live defect that
   `guard_missing_where_and_all_rows_intent.case` purges with no omission
   grant and expects it.
4. **Orchestrator:** note on c1, c2, c3 and c6 that their proof filters already match
   passing-shaped cases (§2.3), so the proof is the changed expected output.
5. **Orchestrator:** split c4 (schema map / `jet db pull|diff` / `jet-db.lock`) and c5
   (`authority.trust.compiler`) into their own design-review cards. Each is a
   product, not a slice of statement classes. The c4 card starts by
   reconciling D-SQL-SAFETY's `#DBTable` row marker with D-DB-TABLE1=A's table
   value (an owner question if they conflict), then with today's
   `jet db migrate …` verbs.
6. **Orchestrator:** settle `query` vs `query_all` against the ballot before the CLASS
   worker starts.

---

## 3. #5025 — Context parity with Jai (G3 P1, phase planning)

### 3.1 Open criteria (live)

- **c2**: field reads as implicit input "under D-CONTEXT-EFFECT1=F: a read adds
  nothing to an effect row and needs no grant, a pure -[]> function may read
  context". Proof: `jet test Compiler --profile golden --filter
  Context/ReadFields` (O0/O1/O2).
- **c13**: F cutover. "Context leaves EffectRoots, the named grant exemption,
  the package budget insertion and the deny path, and every -[Context]> row …
  is migrated", plus #Memo reach keys, a C-callback diagnostic, and a composed
  landing proof (`golden Context/EffectFLanding`,
  `ui Context/callback_without_context`).
- **c18**: #Memo key equality for every reached field, the spec fallback, and a
  bench row. Proof: `jet test Compiler --profile cases --filter
  Context/memo_key` plus the bench row in the canonical manifest.
- **c19**: the spec says pure code may read context. Proof:
  `git grep -n "may read context" -- Docs/Spec`.
- **c21**: allocator routing inside `#Context(allocator: a)`, library calls
  included, restored on exit. Premise: "ir_context_block only evaluates and
  releases the value, and the runtime jet_ctx_push_allocator has no caller".
  Proof: a golden on O0/O1/O2.
- **c22**: `Examples/Memory/Allocation/ContextAllocatorRead.jet` passes its
  golden on every tier (it printed `served by the counter: false` on p134).
  Proof: `jet test Compiler --profile golden --filter Memory/Allocation`.

**Hygiene flag: c9.** c9 (the paired scratch-escape perf cell) is in status
`met` with evidence "Moved to #6958 c12". #6958 c12 exists and is open with
the same text. A moved criterion is neither verified nor done, so `met` on
it misstates the card. Under the AGENTS.md honest-closure rule, the orchestrator should
record c9 as moved, not met. Workers do not touch it.

### 3.2 The controlling conflict

**D-CONTEXT-READ2=A, ratified 2026-11-28 on #7064**
(`Docs/Spec/syntax-decisions.md:494-497`), says source reads of the task
context are the `Context.Read` effect. It explicitly reverses option F's
no-read-effect clause, while keeping context-aware memoization. Built and
specified:

- `Docs/Spec/spec.md:3992-3997`: "a `-[]>` function that reads
  `context.deadline` is E0740";
- `spec.md:5640-5646` and `:882-885`;
- the sema read records in
  `Compiler/JetSema/Source/Sema/Expressions/Places.jet:1153,1183` and
  `Compiler/JetSema/Source/Sema/ContextKeys.jet:346`;
- E0740 itself is raised by the effect-row check
  (`Compiler/JetSema/Source/Sema/Effects/Checks.jet:2041`, and `:2188` for
  `State` leaves). `Compiler/JetSema/Source/Sema/Effects/PureRoot.jet:45-52`
  is the `jet eval --pure` impurity walk, which defers a pure function's
  `Context` reach to that row check;
- `Examples/Concurrency/Context/ReadFields.jet:13-18,27-57`, where readers
  declare `-[Context.Read]>`. One exception: `allocator_serves` (`:32`) is
  left to inference, because a call through a `mem.Allocator` value may reach
  any implementation.

Consequences:

- c2's "adds nothing to an effect row … a pure -[]> function may read context"
  clause is **contrary to a ratified decision**. The golden its proof names
  exists and already shows the READ2 meaning.
- c13's "Context leaves EffectRoots … every -[Context]> row migrated" is
  overtaken. READ2 *is* the migration: rows now say `Context.Read`.
- c19's grep `"may read context"` must find nothing under READ2. Today it
  finds nothing, and the spec states the opposite on purpose.

Under the authority order, the ratified decision wins. **The orchestrator** amends c2, c13
and c19 to their READ2 meaning, or records them as superseded with the decision
named. Workers must not build the F clauses and must not reword the criteria.

### 3.3 Findings on the surviving parts

**c18: the code and spec are mostly there, with one stale sentence.**

- `spec.md:1310-1329` already states:
  - the keyed fields;
  - the identity equality for `on_stop` and `interaction`;
  - the whole-program fallback when reach is unbounded;
  - the no-store fallback ("its body runs on every call") for a key with no
    equality;
  - why `allocator` and `scratch` are not in the key.
- But `spec.md:1310` opens "A pure function marked `#Memo` retains completed
  results by its argument tuple and the task context it can read". Under
  READ2 a context reader is not `-[]>`-pure:
  `context_reads_are_an_effect_and_memo_keys_on_them.case` proves E0740. That
  is F-era wording inside c18's own spec text. It should be fixed alongside
  c19 (W2, once the orchestrator amends c19).
- The IR side is `Compiler/JetIR/Source/BuildMemo.jet:1-86`; the reach
  fallback is `Checks.jet:3394-3436`.
- Cases matching `Context/memo_key` exist:
  - `memo_key_compares_function_and_trait_values_by_identity.case`;
  - `memo_keys_on_the_context_key_values_it_reads.case`;
  - `memo_keys_on_the_trace.case`;
  - `context_reads_are_an_effect_and_memo_keys_on_them.case`.
- **Missing:** the bench row. `Tools/Gauntlet/measurement-manifest.json` has no
  memo or context entry. The pass status of the cases is **[not run]**.

**c21: the premise is stale; routing is wired.**

- `Compiler/JetIR/Source/BuildScopes.jet` calls `jet_ctx_push_allocator`
  (`:230`) and `jet_ctx_pop_allocator` (`:543`); the design comment is at
  `:101-115`.
- The runtime is `Compiler/JetRuntime/Source/Context.jet:1186,1208`.
- `Tests/Cases/Context/context_allocator_serves_the_block_and_its_library_calls.case`
  asserts on O0/O1/O2: "inside … served true / outside … served false /
  through core.collections … served true / all released".
- The criterion asks for **a golden**. `Examples/Memory/Allocation/ContextAllocator.out`
  shows the inside-the-block serving but neither the outside negative nor a
  library call. One golden extension closes the gap honestly.

**c22: the premise is stale.**

- Sema now lends the allocator: "It lends `a` as `^`, and the block keeps `a`
  in place until it ends" (`Compiler/JetSema/Source/Sema/Statements/ContextBlocks.jet:668-673`).
  Batch-21 also carried a closure capture-copy fix.
- `ContextAllocatorRead.out` expects `served by the counter: true`.
- Whether it passes on every tier today is **[not run]**.

**c13 remnants still real under READ2:**

- The composed landing golden: no `Examples/**/EffectFLanding*` exists, and
  the name encodes the overtaken F.
- The C-callback diagnostic exists: `CallbackReadsContext`, **E3218**
  (`Compiler/Prelude/Diagnostics.jet:11010-11015`), with UI snapshot
  `Tests/UI/cffi_callback_context_read.jet` and two
  `Tests/UI/Cffi/ManagedCallback*` cases.
- The proof path c13 names (`ui Context/callback_without_context`) does not
  exist. The orchestrator must point the proof at the existing snapshot. A worker must not
  add a duplicate.

**I2 defect from the card log:** an intermittent O2 ICE (exit 101) in
`Examples/Concurrency/ContextOnStop.jet`, reproducible in isolation. It has no
owning criterion in the live open set; the orchestrator attaches it. The root is unknown,
so no file set can be assigned yet.

### 3.4 Claims attacked

- *"c21 needs IR work."* The source contradicts it (above). Building it again
  would create a second mechanism.
- *"c18 needs spec text."* The fallback text is already there
  (`spec.md:1310-1329`). Only the bench row and the one stale "pure" sentence
  at `:1310` are owed.
- *"Jai parity requires read-free context."* Peers split:
  - Jai's `context` is described as an implicit parameter with no effect
    system around it. Jai has no public language reference, so this is
    **[unverified]** against a primary source.
  - Odin's `context` is an implicit value passed by the Odin calling
    convention to every procedure call in scope. It does **not** appear in
    procedure types
    (<https://odin-lang.org/docs/overview/#implicit-context-system>).
  - Koka is the only peer that surfaces the dependency in types: a value
    declared as an effect (`effect val width : int`) puts `width` in the
    effect type of every function that reads it, such as
    `pretty : (d : doc) -> width string`
    (<https://koka-lang.github.io/koka/doc/book.html>, the value-operations
    section).

  READ2 chose Koka's visibility, which fits I1/I8 and Jet's effect rows.
  Parity with Jai and Odin is about capability (per-task allocator, logger,
  temp storage, inheritance), and every one of those is built.

---

## 4. Worker briefs (strictly disjoint file sets)

Rules for every brief:

- no Tower writes;
- no criterion rewording;
- no new public names beyond a ratified ballot;
- greenfield (migrate every caller, delete the old form);
- builds and suites go through the single heavy-job `mkdir` lock;
- dev rebuild with `jet build --profile dev Compiler -- --rebuild-core`;
- no per-worker compiler builds when sharing a worktree;
- no decision IDs in `Compiler/`, `Core/` or `Jetpack/` (the decision-ID-free
  roots in `Tests/Guards/decisions.jet:8`), and no card numbers in `Tests/`
  (`Tests/Guards/card_citations.jet`). A comment or case header states the
  rule, never the ID or card that ratified it.

Close gate per card, on the batch compiler: the AGENTS.md targeted close gate,
which is the card's own proof, a repo-wide `jet check --keep-going`, and the
compiler's guards test profile, with zero new failures against the last
full-suite baseline.

### W1 — #4520 c6 → c3 → c2 → c1 (one worker, sequential)

**Starts only after** §2.5 gate 1 (the owner's CLASS1/GUARD1-vs-SEAMS1
reconciliation ballot) and the orchestrator's gates 2, 3, 4 and 6. "Owner picks a
spelling" is not a separate gate; it is part of gate 1.

**Files (exclusive):**

- `Core/DB/DB.jet`, `Core/DB/SQL.jet`, `Core/DB/Syntax/SQL.jet`;
- generated rows, regenerated and never hand-edited:
  `Compiler/Prelude/Core.rows`, `Compiler/Prelude/CoreTraits.rows` and
  `Compiler/JetBackend/Source/CoreEnumABI.jet`. Their header reads "Generated
  by Tools/Agent/CoreRows.jet; do not edit". Regenerate with this command:
  - `jet Tools/Agent/CoreRows.jet --write`
- `Compiler/Prelude/CoreUnits.rows` (the hand-kept skeleton), edited only if
  a `core.db` module line changes;
- `Compiler/JetSema/Source/Sema/Effects/Checks.jet:5040-5090` (the `migrate`
  special case; no other worker edits `Checks.jet`);
- `Compiler/JetSema/Source/Sema/Expressions/Constructors.jet` (the raw-gate
  reason plumbing);
- `Compiler/JetSema/Source/Sema/Taint.jet`;
- `Compiler/Prelude/Diagnostics.jet`, for the dedicated GUARD diagnostic (a
  registered code with what/why/fix text and its UI snapshot);
- the package-authority grant parser for the `omit_where` grant (if the ballot
  keeps it). The orchestrator names its exact file before start; it must not overlap W3;
- `Docs/Spec/Reference/core-domain-contracts.md:9-45`. It says "`SQL.raw(…)`
  is the one audited raw-SQL escape", which Batch-21's `SQLDynamic.raw`
  already contradicts, and it cites the four cases whose expected outputs
  change;
- `Docs/Spec/spec.md:4052,4065-4067` (the `DB` row and the SQL safety
  paragraph). W1 holds `spec.md` only for these lines and only once W2's
  `:1310` edit has landed (see the disjointness check);
- `Tests/Cases/SQL/**`, including `Tests/Cases/SQL/Fixtures/**`;
- `Tests/UI/sql_*`, `Tests/UI/db_typed_sql_*` and
  `Tests/UI/db_schema_authority_required.*`;
- every caller of the removed forms, found by `jet check --keep-going`.

**Order:**

1. **CLASS:** `SQL{...}` yields the class type statically, in the spelling the
   ballot picks. Compile refusal through returns and storage, built in sema
   with the facts flowing from the type and not from the literal-only
   `SQLRoute`. Change `statement_class_enforcement_and_transport.case` (or add
   its UI twin) so return and storage refusals are asserted, and add the web
   form to it: `jet build --target web`, then `step web: node app.js` with
   `cwd: .jet/build` and an expected stdout that shows the decoded class.
2. **Delete or rename the Batch-21 remainder** per the ballot (§2.3 list).
   Migrate or delete `class_typed_sql_and_allow_purge.case` and
   `unfiltered_mutation_rejected_by_execute.case`.
3. **RAW:** exactly one raw gate. `SQL.raw` records the enclosing `#Unsafe`
   reason and the package digest. Change `raw_gate_and_transport.case`'s
   expected `"reason":""`/`"package_digest":""` to the real values, citing
   RAW1's text in the change. Add a taint case proving that origin-tagged text
   cannot reach the one remaining raw gate under any receiver spelling,
   module-qualified included.
4. **GUARD:** the purge-intent form the ballot picks, the omission check on
   every execution (if the grant survives), and a dedicated registered
   diagnostic offering the two repairs with its UI snapshot. `WHERE true`
   stays accepted. Change `guard_missing_where_and_all_rows_intent.case` so a
   purge with no grant is refused, and add a granted fixture that purges.
5. **AUTHORITY:** declare `DB.Schema` on the `migrate` and table-change rows,
   delete `sema_effect_core_db_schema_callee` and `migrate_schema`, and extend
   `schema_authority_routes.case` (or a UI snapshot) to show inference and
   refusal of `DB.Schema` in effect rows. `db_schema_authority_required` must
   still pass through the declared row.
6. Update `core-domain-contracts.md` and `spec.md:4052,4065-4067` to the
   ballot's surface in the same change.

**Proof** (each case runs O0, O1 and O2; the class case also runs web):

```
jet test Compiler --profile cases --filter SQL/statement_class_
jet test Compiler --profile ui --filter sql_class_mismatch
jet test Compiler --profile cases --filter SQL/raw_gate_
jet test Compiler --profile cases --filter SQL/guard_
jet test Compiler --profile ui --filter sql_missing_where
jet test Compiler --profile cases --filter SQL/schema_authority_
jet test Compiler --profile cases --filter SQL/class_typed_sql_and_allow_purge
jet test Compiler --profile cases --filter SQL/unfiltered_mutation_rejected_by_execute
jet test Compiler --profile ui --filter sql_
jet test Compiler --profile ui --filter db_schema_authority_required
jet test Compiler --profile core --filter Core/DB
```

The two Batch-21 filters must match nothing (deleted) or the migrated cases.
The generated rows must show no drift, checked with this command:

- `jet Tools/Agent/CoreRows.jet --check`

Record that node was present for the web step: `when tool node` skips
otherwise, and a skipped step proves nothing. Then run the close gate.

### W2 — #5025 c18 bench row and spec sentence, c21 golden, c22 proof (after the orchestrator amends c2/c13/c19)

**Files (exclusive):**

- `Examples/Memory/Allocation/ContextAllocator.jet` and `.out`. Extend it to
  print the outside-the-block negative and one library (core.collections) call
  served inside the block.
- `Examples/Memory/Allocation/ContextAllocatorRead.*` (edit only if the run
  fails and the root is in the example itself).
- `Tools/Gauntlet/measurement-manifest.json` plus one new bench program
  directory under `Tools/Gauntlet/`: a #Memo function whose reach is bounded
  (keyed) against the same function with unbounded reach (whole-context
  fallback).
- `Docs/Spec/spec.md:1310` only: drop "pure" from the `#Memo` sentence so it
  matches READ2 (a context reader declares `Context.Read`). This edit lands
  after the orchestrator amends c19.
- If, and only if, the orchestrator keeps the composed landing proof:
  `Examples/Concurrency/Context/<name the orchestrator sets>.jet` and `.out`.

If the c22 run fails, the root fix is in `ContextBlocks.jet`, `BuildScopes.jet`
or `Context.jet`. Stop and report; the orchestrator assigns those files (no other brief
holds them).

**Proof:**

```
jet test Compiler --profile golden --filter Memory/Allocation
jet test Compiler --profile golden --filter Context/ReadFields
jet test Compiler --profile cases --filter Context/memo_key
jet test Compiler --profile cases --filter Context/context_reads_are_an_effect_and_memo_keys_on_them
jet test Compiler --profile cases --filter Context/context_allocator_
git grep -n "may read context" -- Docs/Spec
```

The grep must stay empty under READ2. Run the bench row once under the
heavy-job lock, then the close gate. Goldens run O0/O1/O2 per the golden
profile.

### W3 — #3593 c22 sbom port and Jetpack check (independent of W1/W2)

**Files (exclusive):**

- `Compiler/JetCLI/Source/CLI/InspectB.jet` (sbom);
- `Compiler/JetFoundation/Source/Registry/CLICommands.jet:781,877` rows only
  (the other 46 `card: 6418` rows are the orchestrator's re-homing, §1.4 gate 4);
- `Jetpack/PackageModel/**`, `Jetpack/Publication/**`, `Jetpack/Recipe/**`,
  `Jetpack/Store/Source/Lifecycle/**`;
- the remaining cut paths: `Jetpack/TrustRoot/Source/{Identities,CacheReceipts,Metadata}.jet`,
  `Jetpack/Provider/Source/Facts/ProviderPlanFacts.jet`,
  `Jetpack/Store/Source/Hangar/StoreError.jet`,
  `Jetpack/Foundation/Source/BuildEffect.jet`;
- the `#3593` citation sites outside those trees:
  `Jetpack/Foundation/Source/TreeHash.jet`,
  `Jetpack/Foundation/Tests/TreeHashPublication.jet`,
  `Jetpack/Provider/Tests/RegistryCLIComposition.jet` (`:19`, the `#3593`
  citation only), `Jetpack/Store/Tests/StoreCache.jet`;
- `Jetpack/Bootstrap/sources.list` and `tests.list`;
- new `Tests/Cases/` sbom cases.

**Steps:**

1. The census is done (§1.2): 43 of 45 cut paths are present and listed, one
   was renamed, one was deleted on purpose. Run `jet check --keep-going` and
   record the Jetpack error count by file. Fix each error on the D-FSOPS1=A
   and #3593 surfaces.
2. Port `jet inspect sbom` and `build --sbom` into `InspectB.jet`, starting
   from `git show 2b88dbdb228:Compiler/JetCli/Source/Cli/InspectSupply.jet`.
   Then delete the two not-ported rows (`CLICommands.jet:781,877`).
3. Replace the `#3593` gate comments with plain behavior comments where the
   debt is paid.

**Proof:**

```
jet test Compiler --profile packages --filter Store
jet check --keep-going
jet test Compiler --profile cases --filter <new sbom case>
```

`jet check --keep-going` must show 0 Jetpack errors. Then run the close gate.

### Not briefed

- **#3593 c17/c20:** owner gate §1.4.1. No worker can produce a Windows-runner
  proof.
- **#4520 c4/c5:** split per §2.5.5. Each needs its own design review before a
  build, and c4's starts with the SAFETY-vs-DB-TABLE1 reconciliation.
- **ContextOnStop O2 ICE:** The orchestrator first diagnoses it with `jet debug --record`
  on `Examples/Concurrency/ContextOnStop.jet` at O2, then assigns files once the
  root is known.

Disjointness check:

- W1 holds all of `Core/DB`, the generated Prelude rows and `CoreEnumABI.jet`,
  `CoreUnits.rows`, `Diagnostics.jet`, the sema files `Checks.jet`,
  `Constructors.jet` and `Taint.jet`, `core-domain-contracts.md`, the SQL/DB
  tests, and `spec.md:4052,4065-4067`.
- W2 holds the Examples under `Memory/Allocation` and `Concurrency/Context`,
  `Tools/Gauntlet`, and `spec.md:1310`.
- W3 holds the `Compiler/JetCLI` inspect file, two rows of `CLICommands.jet`,
  and the Jetpack paths listed.
- `Docs/Spec/spec.md` is the one shared file, so it has one writer at a time.
  W1 is gated on an owner ballot and normally starts after W2 lands. If both
  are live at once, the orchestrator gives the `:1310` edit to W1 instead.

No other path appears in two briefs. Callers that `jet check` finds outside a
worker's set go back to the orchestrator before being edited.
