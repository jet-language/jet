# Pre-build design and cutover review: sweep regressions, load-stable tests and API composition (#6367, #6772, #6839)

Date: 2026-12-14. Scope: the open criteria of Tower cards #6367 (G3, API
composition: primitives first), #6772 (G2, tests fail under machine load) and
#6839 (G2, sweep regressions), read from the live board with `tower card show`,
`tower decision show` (D-API-COMPOSE1, D-NO-WARNINGS1, D-PRIM-ANY1,
D-GATE-RANGE1, D-EXEC2) and a read of `tower.json` for decision and card
titles. Source is dev `743ace5c7a0` (Batch-21). This was a read-only review.
Source was read with file reads, `git grep`, `git log` and `git show`. No
compiler was built or run and no probe was re-run, so each "today" claim below
comes from source reading or from evidence already recorded on Tower, and says
which. Lines marked *[inference]* are reasoning that was not executed.

Criteria already `met` or `verified` are skipped: #6367 c1, c2; #6772 c1, c2,
c4, c10, c11, c13, c15, c16; and every #6839 criterion not named in §4 (38
met, including c23, c44, c46 (moved to #6962 c10), c47, c53, c57, c59, c60,
c62, c63).

## 1. Verdict

| Card | Open | Delivered, awaiting proof | Build needed | Blocked / owner or orchestrator |
|---|---|---|---|---|
| #6367 | c4–c9, c11, c12 (8) | c6, c9, c11 | c4 (the residue the existing `CoreSurfaceLedger --check` reports), c5, c7 (API sweep half) | c8 (tier conflict, §2.4), c12 (the orchestrator must mint 14 cards) |
| #6772 | c3, c5–c9, c12, c14 (8) | c5 code, c6 (E2202 retired by D-EXEC2=A; the orchestrator verifies, §3.1), c8, c14 | load harness for c3 and c5, c9 root, c12 blockers | c3 (row list lost, §4.6); every full-suite proof is an orchestrator heavy-slot run |
| #6839 | 26 | c65 program half | loan carriers (6), union/trait typing (13), effects c22, harness c65, units c61, KF rows c64 | c21 (row list gone from scratch, §4.6); c24 (the recorded re-sweep route, §4.6); c42 (waits on #6962 c10) |

Three cross-card facts shape the plan:

1. **The loan-carrier criteria gate a perf card.** #6839 c50, c51, c54 and c56
   each say "safe today only because views are copies". The pointer lowering
   moved to #6962 c10 (open, planning). #6962 c10 must not land before those
   four. #6839 c42's "no hidden copy" half is the same lowering. A card note
   recorded on 2026-11-16 says c42 "is met only if its proof is the E0212
   snapshot alone", but c42's text asks for the no-copy proof as well. Under
   honest closure, c42 stays open until #6962 c10 lands.
2. **Only #6772 c3 and c5 need a load generator, and none exists.** `which
   stress-ng` finds nothing, and `rg -i 'load.?generator|stress-ng'` over
   `Tools/`, `Compiler/JetTestKit` and `Tests/Guards` finds only an unrelated
   build-workload generator. c3 ("while a load generator holds every core
   busy") and c5 ("with every core held busy by a load generator") name one; a
   proof that skips on a missing tool proves nothing, so the generator comes
   first (brief W-LOAD). The other load criteria name their own proof, and no
   generator may stand in for it: c7 "three consecutive full collect-all
   suite runs", c8 and c9 "5 consecutive full cases suites", c12 "50 times in
   a row under the cases runner while a full suite runs", c14 "the golden
   PASS in 5 full suites in a row".
3. **Scratch evidence the criteria cite has been deleted.** Under
   `$JET_SCRATCH_ROOT/lanes/` there is no `AnyReview3`–`AnyReview11` or
   `AnyBallot` probe directory, no orchestrator-lane `sweep162-new.tsv` and no
   `Lander/casesdiff-p35.grouped.tsv`, and the a0.0.45 admit `REPORT.md` was
   not found. Workers must rebuild probes from the criterion text, which is
   detailed enough for every #6839 type and loan item. c21 and #6772 c3, whose
   proofs are defined against those lists, need an orchestrator ruling; c24 already has
   a recorded route (§4.6).

## 2. #6367: API composition (D-API-COMPOSE1=A)

### 2.1 c4: undocumented workers (mostly done; the proof tool exists)

Source state of the audit's 20 F1 workers (`Docs/Audits/api-composition-2026-10-30.md:108-127`):

- **Promoted:** base64 `encode(data, *, alphabet:, padding:)`
  (`Core/Encoding/Base64.jet:79`; its old worker is still present, see
  below); regex `replace(…, *, limit: Int?{None})` (`Core/Regex/Regex.jet:982`;
  `replace_n` is gone); log `log(level: LogLevel, …)` (`Core/Log/Log.jet:137`).
- **Gone or made private:** `walk_impl`, `pad_mode`, `radix_signed_width`,
  `pad_side`, `parse_json`, `transfer_request`, `transfer_node`.
- **Still private with positional `Bool` flags, behind constant-sibling
  wrappers:** `encode_alphabet(data, alphabet: String, padded: Bool)`
  (Base64.jet:646), `decode_strict` (Base64.jet:744, 3 Bools; `decodebytes`
  at :404 forwards to it), `base85_encode`/`base85_decode` (:576/:607;
  `b85encode` and `z85encode` at :314/:330), `encode_component`
  (`Core/Net/URL.jet:1361`), `strip_affix` and `byte_find`
  (`Core/Text/String.jet:171`, `:118`), `split_at`
  (`Core/Text/Runtime/KernelUnicodeString.jet:792`), `render_json`
  (`Core/Encoding/JSON.jet:736`), `select_state_adapter`
  (`Core/Service/Service.jet:675`), `__request` (`Core/HTTP/HTTP.jet:1599`).

hex `encode(*, case:, prefix:, separator:)` (`Core/Encoding/Hex.jet:38`) is
not one of the audit's 20 workers; it is a c5 family (§2.2).

**The proof tool already runs.** c4's proof is `jet
Tools/Agent/CoreSurfaceLedger.jet --check reports no undocumented public
function`. `check_mode` (`Tools/Agent/CoreSurfaceLedger.jet:5069`) imports
`CoreCoverage` (:20) and, at :5091-5103, runs `core_coverage.census` and
`core_coverage.without_doc_example`, failing `--check` with "core doc
examples missing for N public function(s)". That landed in `a2191e33cf4`
(2026-12-04, #6899 c2). A public function without a runnable doc example is
the report c4 names, so no second report is needed (I8). The c4 proof is that
existing command on the batch compiler; whatever it lists is the residue, and
W-API sweeps it.

Attack: "a `priv` fn satisfies 'moved into a priv module'". It does for
reachability, since nothing outside the file can call it. The criterion's
real intent is the D-API-COMPOSE1 test, though: "no need without a
documented route". `decode_strict`'s relaxed-and-URL-with-whitespace
combination still has no route: `decode_url` takes `allow_whitespace:`
but cannot be relaxed. Fold each such worker into its public primitive's
options, with typed options rather than `Bool` (api-review.md Q4).

### 2.2 c5: unjoinable families

The proof grep `git grep -n -E '^[a-z_]+_with_[a-z_]*: fn' -- Core Jetpack`
prints 2 lines today: `Core/Crypto/ECJPAKE.jet:161 push_with_len` and
`Core/Crypto/RSA.jet:1098 pss_sign_with_salt`. Family state:

| Family | State at 743ace5c7a0 |
|---|---|
| period | done: `period(*, years:, months:, days:)` (`Core/Time/Time.jet:3294`); no `period_*` siblings |
| hex.encode | done (Hex.jet:38); `hexlify` (:168) is a Python alias that D-CORE-ONE-NAME1=A deletes |
| pad | **open**: `fmt.pad(…, *, fill:, align:)` (`Core/Text/Fmt.jet:120`) exists beside `pad_start`/`pad_end` in `Core/Text/String.jet:215,223` and `Core/Text/Text.jet:467,474`, over `KernelTextWidth.pad(…, left: Bool, right: Bool)` (:255). 79 call sites repo-wide |
| archive codecs | **partly open**: `Core/Compress/Gzip.jet` has `decompress_text` (:509), `compress_file` (:540) and `decompress_file` (:556); `Zstd.jet` has the same three at :1974, :1997 and :2013. `Core/Archive/Archive.jet` has `decompress`/`decompress_bounded` (:190/:208), and `unzip` (:361) is an identical twin of `zip_extract` (:345) |
| http session | **open**: the copy setters (`session_header`, `_timeout`, …) are gone, but the constant-sibling family remains: `session_request` (`Core/HTTP/Client.jet:512`) plus `session_get`, `session_post`, `session_put`, `session_patch`, `session_delete`, `session_head`, `session_json` and `session_form` (:623-702). The audit row at `Docs/Audits/api-composition-2026-10-30.md:190` names it (`session_request(…, body: String)` has no per-request headers or byte body). `Core/Auth/Auth.jet:759 session_cookie` is a getter, not this family |
| `_with_` methods | the column-0 grep is clean apart from the 2 lines above, but indented method sites remain: 27 in Core and 18 in Jetpack (listed below) |

The criterion names "the Jetpack _with_ families", so a grep that passes
because methods are indented does not close it. The brief covers method
families too. `git grep -n -E '^\s*[a-z_]+_with_[a-z_]*: fn' -- Core Jetpack`
(W-API's proof) prints 47 lines today: the 2 column-0 Core lines, 27 indented
Core lines and 18 indented Jetpack lines. Provisional classification, which
W-API confirms and records:

- **Core families:** `Core/Jobs/Jobs.jet:489 fail_with_error` and `:510
  fail_with_error_logged`, a real sibling pair beside `fail` (:463).
- **Core, probably kept:** `Core/Args/Args.jet:2377 fail_with_error`, a
  one-line wrapper over `report_error` (:2358) that exits; the compiler-internal
  builder hooks `__with_header`, `__with_body`, `__with_body_value` and
  `__with_json` (`Core/HTTP/HTTP.jet:845-871`, `:1140`), the 16 `__with_lanes`
  in `Core/Math/Math.jet` (:9453 … :11957), and `__with_menu` and
  `__with_web_menu` (`Core/UI/UI.jet:325`, `:335`); `Core/Prelude/Prelude.jet:782
  lift_with_note`, a local function inside a `#Test`.
- **Jetpack:** for example `Jetpack/Nix/Source/Boundary/DerivationBoundary.jet:77-103`
  (four `evaluate_*_with_import_authority`), `IndexClient.jet:77
  from_roots_with_mode(…, offline: Bool)` and `Resolver.jet:66
  open_with_hardlink_policy(…, allow_hardlinks: Bool)`.
  `Jetpack/PackageModel/Source/Foreign/Data/XMLSchemaBinder.jet:61
  starts_with_xml_declaration` is not a family and stays.

Copy setters such as `Core/TUI/TUI.jet:258,269 style_bold/style_dim(s,
enabled: Bool)` are F4 rows: fold them into struct field defaults.

### 2.3 c6, c7: build API and variadic tail

- c6: `Core/Build/Build.jet:48 action(name, *, run:, inputs:, outputs:,
  allow: [Effect])` takes label-only options and typed effects, `probe(…, kind:
  BuildProbeKind, …)` is typed (:314), and every `add_*` has `deps:
  [BuildTarget]{}` defaulted. The proof case exists
  (`Tests/Cases/Build/action_labelled_options.case`). **Verify now.** A
  residue outside c6's text: `output(self, path, flag: String{""}, kept:
  Bool{false})` (:639) still takes a positional `Bool`. That belongs on the
  research note's follow-up cards, not on c6.
- c7: the language half exists (`Tests/Cases/Calls/label_only_after_variadic.case`,
  `Tests/UI/variadic_tail_label_missing.jet/.stderr`). For the "variadic APIs
  the audit named" half (audit F8), only `combinatorics.chain` and
  `zip_longest(lists: ...([T]), *, fill:)` are converted
  (`Core/Math/Combinatorics.jet:238,315`). Still open: `files.join(a, b)`
  (`Core/Files/Files.jet:3043`) and `Path.join` (`Core/Files/Path.jet:298`);
  `Set.union(a, b)` (`Core/Collections/Set.jet:124`); `Iter.cartesian(left,
  right)` (`Core/Collections/Iter.jet:299`); `b.default(target)`
  (Build.jet:474); log fields; and `ui.previews`/`playgrounds`.

### 2.4 c8: the lint group and its tier (conflict)

What exists: `Docs/Spec/Contributing/api-review.md`, the group
`Compiler/JetFoundation/Source/Policy/APILints.jet` (L2402
`constant_sibling`, L2403 `long_positional_list`), sema emission
(`Compiler/JetSema/Source/Sema/FunctionHeaders.jet:144-169`), and the guard
`Tests/Guards/APILints/api_lints.jet` with a ceiling ledger
(`Tests/Guards/APILints/ceilings.tsv`) of 309 file rows (312 lines, 3 of them
comments) totaling 1,233 findings. Law 9 in
`Docs/Spec/stdlib-api-laws.md:193` is the pillar-9 text. The proof `jet test
Tests/Guards --filter api_` matches the guard's test names (`api_lints: …`,
:130 and :142). `Tests/Guards/APILints/` is its own package
(`package.jet`, `jet-api-lints-guard`), like `Tests/Guards/DiagnosticRegistry/`;
whether a run of the top `Tests/Guards` package reaches a nested one was not
run here, so the dependable form is `jet test Tests/Guards/APILints --filter
api_`. If the top-package filter selects nothing, the orchestrator amends c8's proof path.

Two gaps that a worker must not narrow away:

1. **Tier.** c8 says "(lints are errors under D-NO-WARNINGS1=A)". L2402 and
   L2403 are `tier: .Report` (`Compiler/Prelude/Diagnostics.jet:20588`), and
   `Docs/Spec/diagnostics.md:26` says `.Report` "is listed by `jet lint` and
   fails nothing". Making them `.Tidy` fails `jet check` on every one of the
   309 ledger files. There are three honest routes: (a) fold the 1,233
   findings, then flip the tier, which costs most of a G3 epoch; (b) flip to
   `.Tidy` with a per-file `#Allow(Jet.ConstantSibling, "…")` ratchet, which
   is churn I8 dislikes; (c) an orchestrator or owner ruling on whether `.Report`
   meets "errors". **Recommendation: (c) first.** The ceilings guard already
   holds the property the parenthetical is after (a finding count that only
   falls). The orchestrator should put the question on a ballot, not on a worker.
2. **Lint list.** D-API-COMPOSE1=A's technical text names L2401 plus
   `constant_siblings`, `string_policy`, `long_positional`,
   `list_literal_param`, `identical_twin` and `copy_setter`. D-POSITIONAL-BOOL1=A
   (2026-12-01) replaces L2401 with opt-in L2404 at the call site
   (`Compiler/JetSema/Source/Sema/Calls/Binder.jet:589`). `string_policy`,
   `list_literal_param`, `identical_twin` and `copy_setter` are not built. c8's
   text says "the `api` lint group", so the closer must decide whether the
   group is the ratified list (4 more rules) or what was built. That is the orchestrator's
   call. A worker can build the four rules inside `APILints.jet` (they are
   syntactic, like L2402) once the orchestrator says so.

### 2.5 c9, c11, c12: research (done; the orchestrator closes)

`Docs/Research/2026-12-05-build-outputs-declared-two-ways.md` (recommends B,
lists 3 follow-up cards) and `Docs/Research/2026-12-05-library-usage-survey.md`
(9 ecosystems, usage sources cited by URL, 14 ranked gaps, 6 out-of-scope rows,
14 proposed cards) both exist, so c9 and c11 can be verified with their
`git ls-files` proofs. c12 also asks for "a card per accepted gap". A title
search of the live board for PostgreSQL, Protobuf, Markdown, Redis, JSON
Schema, rate limit, env file, `b.target` and `b.output` found no card. The
survey leaves acceptance to the orchestrator or the owner, so c12 is the orchestrator's minting
step and needs no worker.

## 3. #6772: tests fail under load

### 3.1 Design

The shared root was fixed in c1: a step is bounded by the CPU time of its
process tree, and wall time is only a far-out hang guard (`f15ece1132f`,
`95319bfdc3a core.sys.tree_cpu_time`). Build actions have the same bound
(`fe131e30c37`; `Compiler/JetCLI/Source/CLI/BuildExecute.jet:1085 .OverCPU`,
case `Tests/Cases/BuildEntry/run_steps_stop_a_looping_step_at_its_cpu_limit.case`).
Prior art agrees on the split. cargo-nextest has `slow-timeout` with
`terminate-after`, Bazel has a `--test_timeout` wall budget with
`--flaky_test_attempts` reported as FLAKY (Bazel docs, "Test encyclopedia"),
and none of them meters CPU. Jet's CPU-time bound is stricter than those peers
and correct for "judge the work". The remaining risk is **product deadlines**:
runtime and Core waits that still count wall time.

Remaining criteria:

| c | State | What is left |
|---|---|---|
| c3 | open | Needs the generator, the row list (lost, §4.6) and the sweep. Product-deadline audit: `Core/Browser/Browser.jet:1885 remaining_ms` (wall `started.elapsed_millis()` per command) and `:3007 server_wait_ready`, plus any `elapsed_millis` deadline in Core that is not the user's own |
| c5 | code landed | Proof only: `jet build --profile dev Compiler` under the generator (heavy slot) and the existing case |
| c6 | Orchestrator verification | c6 accepts "a working Jet implementation or an owner-ratified retirement", and its proof allows "the decision ID is cited". **E2202** (the `jet dev` step budget) is retired by D-EXEC2=A (ratified 2026-10-05, "Retire the old run engine now"): commit `3b17b1be651` (#6571 c1) says "E2202 (dev step budget) is retired: native jet dev has no step budget (D-EXEC2=A)", and the row stayed `status: .Retired` until `2b9f9b0c66a` deleted every non-Active row. No ballot is needed; re-balloting a settled choice is forbidden. **E1802** (the REPL) was removed in `c02e60d5c23` ("the shared-path REPL contract stands"); the working path is the REPL itself, 208 entries under `Tests/Cases/Repl`. **E2203** now means the native debugger is unavailable (`Compiler/Prelude/Diagnostics.jet:18846`), with the Debug cases (for example `Tests/Cases/Debug/image_without_jet_debug_info_is_e2203.case`). The orchestrator cites D-EXEC2 for E2202 and the REPL and Debug cases for E1802 and E2203 |
| c7 | evidence | The C toolchain unpack race was fixed in `187928c306e` (#6933 c18). The listed rows exist. What remains is the criterion's own proof, "three consecutive full collect-all suite runs" list none (heavy, orchestrator) |
| c8 | evidence | The case already claims `limit: cpu=1` with `time=30` kept as the hang guard (`56e3d956956`, 2026-11-20, "Bound a case step by its process tree's CPU time with limit: cpu=SEC"). Proof: 5 consecutive full cases suites |
| c9 | root unknown | The failure text "browser protocol failed" comes from `BrowserError.debug`'s `else` arm (Browser.jet:89). There are 65 `kind: "protocol"` sites, most with no `detail`, so the failing site cannot be identified. Step 1: every protocol site carries a code-only detail; then reproduce. Proof: 5 consecutive full cases suites |
| c12 | blocked | Case is already CPU-bounded (`within 250ms` = CPU budget, StepsSessions.jet:13). The 2026-12-04 card log records two blockers: the StepsSessions unit test panics because a `recv ~` lacks `# reason`, and the case hits a `jet debug` `ast_tag_at` bounds stop, exit 70 (`Compiler/JetFoundation/Source/AST/Nodes.jet:306`, reached from the held-check evaluation path `jet_cli_debug_eval_held_append`). Proof: 50 runs in a row under the cases runner while a full suite runs, with no load generator beside it |
| c14 | evidence | The 1-hour job and 10-minute wait landed in `52ca01d9a25` (2026-11-21, "Let the parent-death example wait out a loaded host"). Proof: the golden PASS in 5 full suites in a row |

### 3.2 Load generator (c3 and c5 only)

Add `Tools/Agent/LoadSweep.jet`. AGENTS.md requires `Tools/Agent` tooling to be
Jet. It is **not** a dependency on stress-ng. It spawns `2 × nproc` busy
children (tight integer loop, `nice 0`), waits until the 1-minute load average
reaches `nproc` or more, and runs a given list of `jet test … --filter <row>`
invocations N times each. It writes a TSV of rows × runs × verdicts plus the
load samples and stops the spinners on exit, including on SIGINT. It is a heavy
job: it takes the `mkdir` lock and never runs beside a build or a suite. The
result goes to `Docs/Audits/<date>-load-sweep.md` as dated findings. It sizes
its spinners from `nproc` at run time, checks the scratch disk against
AGENTS.md's 75% limit before it starts, and cleans its work directories on
exit.

It serves only c3 (the row sweep) and c5 (the dev Compiler build under load).
c7, c8, c9, c12 and c14 are proved only by the full-suite runs their own text
names; a LoadSweep run does not substitute for them.

## 4. #6839: sweep regressions (26 open)

### 4.1 Loan carriers (c41, c45, c50, c51, c54, c56): one mechanism

**Today (source):** a view fact is keyed by a carrier *binding name*:
`sema_ownership_record_view_fact(state, carrier: String, …)`
(`Compiler/JetSema/Source/Sema/Ownership/Checks.jet:2371`), with
`record_binding_view` (:2619), `record_pattern_views` (:2427) and
`record_call_view_batch` (:2667). A view that reaches a non-binding carrier
loses the fact. The carriers named are a struct field, an enum payload, a list
built in a loop, a tuple field, a map value, a lambda capture (c50), a
`defer`, a bound method value, a `Shared` cell (c51, c54), and the value of an
`if` or table join (c56).

**Prior art.** Rust NLL and Polonius carry loans in *origins* attached to
types, and an aggregate inherits the origins of its parts (rustc-dev-guide,
"Region inference" and "Polonius"). Swift SE-0446 `~Escapable` with lifetime
dependencies (`dependsOn`) does the same for non-escaping values. Both
propagate by **value flow**, not by binding name.

**Design.** Jet has no lifetimes in types. Keep it that way: a type-level
lifetime would be new syntax (I7) and an owner ballot. Instead, compute a
per-expression **loan set** in sema and give every value-producing node one
rule. The loan set of a struct, enum, tuple or list literal, a lambda (its
captures), a bound method value, an `if` or table (union of the branches), a
`defer` body, a `push`/map write (into the target's set) and a `Shared` cell
is the union of its operands' loan sets. Binding a value records its set under
the binding, which is today's fact. A move or write of an owner refuses
(E0212) while any live carrier's set contains a loan on it. This is the same
one-mechanism shape as the existing per-binding fact, generalized from
"binding" to "carrier". It replaces the per-carrier special cases instead of
adding six (I8).

- c41: `Val(s)` of a read parameter with no `from` is the E0120 rule (Jet never
  hides a clone). The check belongs where a constructor wraps a place. Sweep
  every enum and optional constructor.
- c45: `from` naming a `&&` (owned) parameter is a new registered refusal at
  the declaration. It needs a new code, and Diagnostics.jet is single-writer
  per wave.
- c42: the E0212 half is met (card log 2026-11-16). The no-copy half waits for
  #6962 c10.

Attack: "union over `if` branches over-refuses". Polonius's location-sensitive
analysis is precise and NLL is not. Jet's spec already unions branch sources:
`Docs/Spec/spec.md:3014-3020` says "branches and compatible trait
implementations union their sources", and makes open dynamic dispatch without
a proven contract, temporary owners, captured mutable views and incompatible
access paths E2305; a captured or returned view crossing a task or channel
boundary is E1102 (:3007-3008). c56's own citations (`spec.md:2057-2058`,
`2068-2069`) are stale. So over-approximation is the ratified behavior, and a
carrier whose source set cannot be bounded is refused with E2305, the code the
spec states, not a new one. Attack: "a lambda that clones its captures is not
a loan". The c50 text settles it: "D-PRIM-ANY1 ballot ¶48 at round 10: every
holder keeps the owner borrowed".

### 4.2 Union and trait typing (c25, c26, c30, c32, c34, c37, c38, c39, c40, c49, c52, c55, c58)

Three roots:

1. **IR lowering of anonymous unions in generic and container position**
   (c26 `[Int | String]`, c49 a union parameter in a generic function, c39
   `impl geo2.Point.Shown` boxed, and the sema totality ICE c34). All of these
   are I2 (exit 101). The ICE census path is `Compiler/JetCLI/Source/CLI/Host.jet:904,2157`.
   Lowering is in `Compiler/JetIR/Source/Build*.jet`. Root fix: one
   union-layout query that the IR asks for in every argument, element and
   instance position. Do not special-case each position. For c34 the outcome
   is fixed by a ratified decision: D-PRIM-ANY1=C's technical text says "A
   union passed as a trait value boxes its member (#6839 c34)", so the call
   must work. A diagnostic there would narrow the decision.
2. **User spelling in diagnostics and arms** (c52, c55; c27 shares the root,
   per the 2026-11-16 log). Fix texts render internal identities
   (`.M_Box_Int_`, `<filestem>.Point`). For a union (c55), `spec.md:761-764`
   settles the spelling: an arm spells a generic member's type arguments
   (`.Box<Int>(b)`, `.geo.Box<Int>(b)` through a module), and the bare
   `.Box(b)` is E0305. `spec.md:1139-1141` states the same rule for trait
   values. One renderer, "how this member is written at this use site", serves
   E0305 (`Expressions/FactReads.jet:280`, `HeadPatterns.jet:109`), E0307
   (`Coverage.jet:541-637`) and E0641 (`Coverage.jet:1250-1294`). Arm
   resolution must refuse a mangled name. rustc's type printer works this way:
   diagnostics never print symbol mangling.
3. **Resolution of aliases, trait impls and Core traits** (c25, c30, c32,
   c37, c38, c40, c58). Aliases of inline-module types
   (`Compiler/JetSema/Source/Sema/InlineModules.jet`) must resolve to their
   target before calls, arms and type tables see them, as file modules
   already do (c37, c38). Trait-impl admission is in `Registration/Items.jet`
   and `Registration/Checked.jet` (E0301: c30 must accept, c58 must refuse).
   Core traits in type position are boxed trait values (`spec.md:1132`;
   D-PRIM-ANY1=C, "type arms over a trait value") (c32). A union with a trait
   member gets one registered refusal or works (c40). Distinct types over
   structs (`Registration/Items.jet`, E0129) are c25.

### 4.3 c22: effects through route registration

The card cites `sema_effect_merge_lambda` at `Effects/Checks.jet:2605`,
called at :3370; both lines are stale. Today the function is at
`Compiler/JetSema/Source/Sema/Effects/Checks.jet:5452` and is called at :6092,
:9153 and :13536. It folds a lambda's call edges into the function that writes
it, so `route()` with a pure handler is charged FS.Read, Net and Time.Wait.

The fix the criterion names: a `TEffectFacts` field that keeps edges from
lambdas filling closed-row slots apart from **a Core function's** own calls,
charged where the lambda runs (`app.serve()`), not at registration.
`TEffectFacts` is declared at
`Compiler/JetFoundation/Source/Facts/Declarations.jet:43` and named in 31
tracked files (`git grep -l TEffectFacts`). The package budget consumer is
`jet_driver_package_effect_rows`
(`Compiler/JetDriver/Source/Driver/Pipeline.jet:10114`, called at :9110,
:9377 and :9403).

The recorded ruling of 2026-11-14 on the card bounds the change:

- A Core-built lambda's effects are charged where it can run, at
  `app.serve()`, which still carries FS.Read, Net and Time.Wait, so a serving
  program's main row is unchanged. A case pins both halves.
- **A user handler's value edges still count.**
- `app.serve()`'s reads of JET_APP_PORT and JET_DEV are toolchain reads,
  exempt like the CLI-parse reads and scoped to exactly those two names; a
  user `env.get` still charges Env. Today they are `__app_port` and
  `__app_dev` (`Core/Web/Web.jet:1310`, `:1325`, roles `AppPortEnv` and
  `AppDevEnv`), exempted at `Pipeline.jet:9811-9816` and
  `Effects/Checks.jet:9810-9812`; the ruling's `Web.jet:528-542` is stale.

The interim effect declarations in the send_fn_lowering and app-handler
fixtures (`Tests/Cases/SendFnLowering/AppHandlersLowerToVerifiedIR.fixture`)
must be deleted in the same change.

### 4.4 c65: tier split is a harness gap, not a compiler one

`L0508 ValueThrownAway` is a `.Tidy` lint (Diagnostics.jet:6366).
D-NO-WARNINGS1=A and `diagnostics.md:24,112-114` say a tidy error fails
`jet check`/`jet build` and never `jet run`. The golden runner skips the
check on O0 in two places, and the cutover removes both:

1. `Compiler/JetTestKit/Source/Golden.jet:342` pushes the default build step
   only when `plan.compile_only || !tier.direct`, and for O0
   `kit_golden_build` (:182) would run `check`.
2. `Golden.jet:421-427` marks the build done without running it when
   `command == "built" && !state.built_once && golden.implicit &&
   golden.tier.direct` ("a run the kit implied needs no build first").

So an O0 implicit golden runs untidy code that O1 and O2 refuse. The fix is to
always push the default step (`check` on O0, `build` on O1/O2) and delete the
second short-circuit, so every tier gates on the same tidy set. Go's `go test`
runs a vet subset on every test run for the same reason. The program half is
done: the example moved to
`Examples/Tooling/Testing/DeterministicWorld.jet:45-46` and uses the result,
and `Tests/Run/CoreTimeFoundations/TimeCoreWitnesses.jet:117` binds
`_advanced_to`. DeterministicWorld has an explicit `.case` (`step: built`
plus a web build run under node), so it already reaches the check path at
:428 and does not exercise the change. The proof uses an implicit golden such
as `TimeCoreWitnesses`, plus the collect-all sweep. Cost: one extra `jet
check` per implicit O0 golden. Before landing, sweep every golden for new O0
failures (collect-all).

### 4.5 c61, c64: packages and known-failing rows

- c61: the "suite units leg" the criterion names exists as two profiles of
  `Compiler/package.jet`: `quick` (`suites: [tests]`, each workspace member's
  own `#Test`s) and `packages` (`Compiler/test.jet:188-203`: "each member's
  `Tests` package, the tool packages beside the members, every Jetpack
  package, the Tests/Guards packages", with `Compiler/Prelude` and
  `Compiler/JetRuntime` as skipped ASSEMBLED rows, :82). The proof is `jet
  test Compiler` plus `jet test Compiler --profile packages` on the batch
  compiler, each mapped to c61's units; the orchestrator amends c61's path wording if it
  needs to. A hand loop of per-package runs would be a second mechanism, and
  its count does not reproduce (16 members declare a `#Test` under `Source/`;
  Prelude is assembled, not run). The fault list is re-derived from that run,
  not from the criterion text, because some named faults are stale:
  `c04164d2a31` (2026-12-04, #7071 c21) records "JetFoundation/Tests 203 -> 0
  errors, 284/284", and `Compiler/JetFoundation/Tests/Trace/JetTrace.jet:295`
  is now `_: jettrace_test_valid(skeleton)`, not a typed literal in a loop
  header. Faults still to confirm on that run: the `#Test` at
  `Compiler/JetIR/Source/BuildCore.jet:697` (the criterion cites :665) and
  `Compiler/JetTestKit/Tests/NoNix.jet:51,68` (L2511). The JetDevServer row
  was fixed by c62.
- c64: 15 of the 18 rows are still in `Tests/known-failing.tsv` (lines 40, 41,
  42, 43, 58, 61, 66, 69, 70, 73, 76, 180, 187, 209, 305). Roots:
  **E2417** (a `String` failure domain is not an Error type) covers 6 rows
  (40, 42, 43, 66, 70, 76): the fixtures predate the rule, so migrate them
  (greenfield). **Row 58** follows D-GATE-RANGE1=A (ratified 2026-12-07):
  `range_param` and `range_neg` become *success*, unary minus on a plain
  range returns `Int`, and distinct `range_add` stays E0156. That is a sema
  fix plus an expectation change the decision authorizes. The other rows are
  single roots: merge garbage in a bound lambda at row 41 (I1-grade); row 73
  E0332 vs E0304; row 305 symbolic `join` length; rows 180 (a `~` stream
  predicate), 187 (an empty capture path resolves to `Run/.jet`) and 209 (the
  step-name capture file `canonical.stdout` is not created), all in
  JetTestKit step and capture code; row 69 the F32 round-trip in
  `Core/Perf/Perf.jet:107` (`override_fidelity`, :102); row 61 duplicate
  E0105. Each row's owner is named in §5.

### 4.6 Lost evidence (orchestrator ruling needed for c21 and #6772 c3)

c21's proof is "each listed case passes" against `casesdiff-p35.grouped.tsv`.
That file is gone. #6772 c3's row list (the a0.0.45 admit's TIMEOUT, ERROR and
retry rows) was not found either. A worker cannot rebuild these lists, and a
collect-all sweep today does not equal "the rows that failed then". The orchestrator has
to rule on how these two criteria get proved without narrowing them, for
example by recovering the lists from the suite archives, if any remain, or by
taking it to the owner. Until then they stay open.

c24's list (`sweep162-new.tsv`) is gone too, but c24 already has a route
recorded on the card on 2026-11-15: "c24 is met by a full re-sweep showing no
new rows against p126." Its proof is that full re-sweep in the heavy slot; no
new ruling is needed.

## 5. Worker briefs

Rules for every brief: workers make no compiler builds, write nothing to
Tower and run no unfiltered suites. The orchestrator builds one batch compiler per wave
(`jet build --profile dev Compiler -- --rebuild-core`) and runs each proof on
it. Path ownership below is exclusive within a wave. New test files go in new
directories named in the brief. `Compiler/Prelude/Diagnostics.jet` and
`Tests/known-failing.tsv` have one writer per wave, named below:

| Wave | `Diagnostics.jet` writer | `known-failing.tsv` writer (removes rows only after a passing run) |
|---|---|---|
| 1 | W-LOAN | W-UNION-IR (row 41) |
| 2 | W-TYPES | W-TYPES (rows 61, 73, 305) |
| 3 | none planned | W-HARNESS (rows 40, 42, 43, 58, 66, 69, 70, 76, 180, 187, 209) |

A worker that needs a new diagnostic code in a wave where it is not the writer
sends the row text to the writer through the orchestrator; a worker that clears a row it
does not write sends the passing run to the tsv writer through the orchestrator. At most 3
workers run at once (AGENTS.md default cap), so the waves are ordered by gain:
soundness and I2 first, load reliability second, API cutover last.

### Wave 1

**W-LOAN: #6839 c41, c45, c50, c51, c54, c56** (gates #6962 c10)
- Owns: `Compiler/JetSema/Source/Sema/Ownership/**`,
  `Compiler/JetSema/Tests/ViewFieldProvenance.fixture/**`,
  `Compiler/Prelude/Diagnostics.jet` (sole writer this wave; one new code for
  c45), new `Tests/UI/loan_*.jet|.stderr`, new `Tests/Cases/LoanCarriers/**`,
  and each `Core/**` file the E0212 sweep flags, except `Core/Browser/**`
  (W-LOAD), claimed file by file through the orchestrator before the edit.
- Do: implement the loan-set rule of §4.1 at one site that every
  value-producing node calls. Delete the per-carrier special cases it
  subsumes. Rebuild each probe from the criterion text (e01/e01b, e05–e11,
  h01–h12, a01/a01b, a03/a03b, e02/e03, v08/v08b, n15b, y07b) as UI snapshots
  for refusals and cases rows for legal uses on O0/O1/O2. Check whether
  `Tests/UI/defer_reads_a_view_whose_owner_moves_on_an_early_return` already
  covers the c54 defer carrier before adding a duplicate.
- Proof: `jet test Compiler --profile ui --filter loan_` ;
  `jet test Compiler --profile cases --filter LoanCarriers/` ;
  `jet test Compiler/JetSema/Tests` ; repo `jet check --keep-going` (the rule
  will find new E0212s in Core: W-LOAN fixes them in this batch, in the files
  it claimed).

**W-UNION-IR: #6839 c26, c34, c39, c49 (+ c64 row 41)**
- Owns: `Compiler/JetIR/Source/**`, `Compiler/JetSema/Source/Sema/Calls/Checking.jet`
  (c34 totality), `Tests/known-failing.tsv` (sole writer this wave), new
  `Examples/Types/AnonymousUnionLists.jet|.out`, new
  `Tests/Cases/UnionLowering/**`.
- Do: add one union-layout query used by every IR position (argument, list
  element, generic instance, boxed trait impl receiver). Fix the c34 sema path
  so the call works, boxing the member as D-PRIM-ANY1=C states, never
  "checked incomplete without a report". Find the root of row 41
  (`left.merge(right, conflict: conflict)` with a bound lambda stores
  garbage, which is I1) and fix it. Map `merge` is a compiler builtin
  (`Compiler/JetIR/Source/BuildMaps.jet:157` maps `map.merge`; sema checks
  `conflict:` in `Compiler/JetSema/Source/Sema/Calls/ValueMethods.jet:74`), so
  the root may lie in sema or runtime map code outside this claim; if it does,
  the orchestrator hands that file to W-UNION-IR for the wave before the edit. Sweep IR
  argument lowering for union types, as c49 requires.
- Proof: `jet test Compiler --profile golden --filter AnonymousUnionLists` (all
  tiers) ; `jet test Compiler --profile cases --filter UnionLowering/` ;
  `jet test Compiler --profile cases --filter TypedErrorCarriers/generic_collection_kernels_adapt_jet_callable_carriers`.

**W-LOAD: #6772 c3/c5 harness + c9 instrumentation**
- Owns: new `Tools/Agent/LoadSweep.jet` (+ its `#Test`s),
  `Core/Browser/Browser.jet`, `Tests/Cases/WebBrowser/**`.
- Do: build the generator of §3.2. In Browser.jet, give every
  `BrowserError{kind: "protocol"}` site a code-only `detail` (the method and
  the missing field; never page text, per the struct comment at :56-58), and
  make the browser test report print `debug()`, not `display()`, for
  attempts. Replace wall-clock `remaining_ms` per-command deadlines that
  load can exhaust with the user's `BrowserTimeout` measured as the session
  requested. Document any remaining wall deadline as the user's.
- Proof: the tool's own `#Test` units (spinner start/stop, TSV shape, cleanup
  on interrupt) ; `jet test Compiler --profile core --filter browser`. The orchestrator
  then runs, as heavy jobs, `jet Tools/Agent/LoadSweep.jet --rows <list>
  --runs 5` for c3 once its row list is ruled (§4.6) and the dev Compiler
  build under LoadSweep for c5. c9 is proved only by 5 consecutive full cases
  suites.

### Wave 2

**W-PATTERNS: #6839 c40, c52, c55** (with c27's shared root)
- Owns: `Compiler/JetSema/Source/Sema/Coverage.jet`, `Patterns.jet`,
  `HeadPatterns.jet`, `Expressions/FactReads.jet`, new `Tests/UI/union_arm_*`,
  new `Tests/Cases/UnionArms/**`.
- Do: add one use-site spelling renderer (§4.2 root 2) for E0305/E0307/E0641
  fix text. Arm resolution refuses mangled names (`.M_Box_Int_`). A union
  with a trait member is refused where it is written, with one registered code
  (an existing one if its meaning fits; do not reuse a code for a new
  meaning), or works.
- Proof: `jet test Compiler --profile ui --filter union_arm_` ;
  `jet test Compiler --profile cases --filter UnionArms/`.

**W-TYPES: #6839 c25, c30, c32, c37, c38, c58** (+ c64 rows 61, 73, 305)
- Owns: `Compiler/JetSema/Source/Sema/Registration/**`, `InlineModules.jet`,
  `TypeRelations.jet`, `Calls/Resolution.jet`, `Calls/Methods.jet`,
  `Calls/Direct.jet`, `Calls/Checking.jet` (released by wave 1),
  `Compiler/Prelude/Diagnostics.jet` and `Tests/known-failing.tsv` (sole
  writer of each this wave), new `Tests/Cases/TraitsAndAliases/**`, new
  `Tests/UI/trait_impl_*`.
- Do: resolve inline-module aliases to their targets before calls, arms and
  type tables. `impl Decimal.Shown {}` is accepted (c30) and
  `impl lib8.Shown.Back {}` is refused with E0301 (c58). Core traits in type
  position box (c32, `spec.md:1132`). Fix the three distinct-type defects on
  O0/O1/O2 (c25). The E0904 "No trait named X is in scope" for a declared
  trait (c30, c58) is one resolution bug: fix it once. Row 305 (`join`'s
  symbolic additive length `[T#(N + M)]` is not carried) belongs here because
  the length relation sits in type relations *[inference: `TypeRelations.jet`
  is one of the sema files that handle symbolic lengths; confirm the root
  before the edit and route it through the orchestrator if it lies elsewhere]*.
- Proof: `jet test Compiler --profile cases --filter TraitsAndAliases/` ;
  `jet test Compiler --profile ui --filter trait_impl_` ; each c64 row it
  touches by its own `--filter`.

**W-DEBUG: #6772 c12 blockers, c6 evidence**
- Owns: `Compiler/JetTestKit/Source/StepsSessions.jet`,
  `Compiler/JetCLI/Source/CLI/Debug*.jet`, `Compiler/JetDebug/**`,
  `Compiler/JetFoundation/Source/AST/Nodes.jet`.
- Do: fix the StepsSessions unit panic (a `recv ~` without `# reason`). Find
  why the held-check evaluation reads an AST id outside its table (exit 70 at
  `ast_tag_at`, Nodes.jet:306). *[inference: the image's sliced table is read
  against the session's ids; confirm with `jet debug` before fixing.]* Fix the
  id mapping and do not widen the bound. List the existing REPL and Debug
  cases that prove E1802's and E2203's working paths for the orchestrator's c6
  verification (§3.1); E2202 is retired by D-EXEC2=A.
- Proof: `jet test Compiler/JetTestKit` ;
  `jet test Compiler --profile cases --filter Debug/first_print_nonentry_under_250ms` ;
  then the orchestrator runs c12's own proof: the case 50 times in a row under the cases
  runner while a full suite runs, in the heavy slot, with no LoadSweep beside
  it.

### Wave 3

**W-API: #6367 c4 (residue), c5, c7 (Core and Jetpack half); c64 row 69**
- Owns: `Core/**` except `Core/Browser/**`, `Core/Build/**`, `Core/Web/**`;
  `Jetpack/**`; existing call sites of each renamed symbol in `Examples/`,
  `Tests/`, `Tools/`; `Tests/Guards/APILints/ceilings.tsv` (lower only).
  Files that W-TOOLS or W-HARNESS own are excluded: a renamed symbol in one
  of them is migrated by that file's owner, from the rename list W-API posts
  to the orchestrator first.
- Do (greenfield cutover, old names deleted, callers migrated in the same
  change, with throwaway rewrite tooling kept in scratch): sweep the public
  functions `CoreSurfaceLedger --check` reports without a doc example (c4
  residue). Fold `pad_start`/`pad_end` into `pad(…, *, fill:, align:)` (79
  call sites). Fold `KernelTextWidth.pad`'s `left`/`right` Bools into `Align`.
  Fold `encode_alphabet`, `decode_strict`, `base85_*` and `encode_component`
  into typed options on their public primitive. `compress_file`,
  `decompress_file` and `decompress_text` each become one codec-valued
  function. `decompress_bounded` becomes `decompress(…, *, max_output_bytes:)`.
  Delete the `unzip` twin. Fold the `session_*` constant siblings into
  `session_request` options. Move `push_with_len` and `pss_sign_with_salt` to
  options or `priv`. Fold `Jobs.fail_with_error`/`fail_with_error_logged` and
  the Jetpack `_with_` method families. Make `files.join`, `Path.join`,
  `Set.union` and `Iter.cartesian` variadic with label-only options after `*`.
  Fix row 69's F32 round-trip (`Core/Perf/Perf.jet:107`) and send the passing
  run to W-HARNESS. Lower every ceiling the sweep earns.
- Proof: `jet Tools/Agent/CoreSurfaceLedger.jet --check` (c4) ;
  `git grep -n -E '^\s*[a-z_]+_with_[a-z_]*: fn' -- Core Jetpack` shows only
  non-family names (47 lines today, §2.2; record each one kept and why) ;
  `jet test Tests/Guards/APILints` ; `jet test Compiler --profile golden --filter <each touched example>` ;
  `jet test Compiler --profile cases --filter DevPartsRoutine/resident_jit_fidelity_matches_runtime_contract` ;
  repo `jet check --keep-going`.

**W-TOOLS: #6367 c7 `b.default`; #6839 c22**
- Owns: `Core/Build/Build.jet`, `Core/Web/Web.jet` (only where the c22 charge
  moves to `app.serve()`), `Compiler/JetSema/Source/Sema/Effects/**`,
  `Compiler/JetFoundation/Source/Facts/Declarations.jet` (the new
  `TEffectFacts` field), `Compiler/JetDriver/Source/Driver/Pipeline.jet`
  (`jet_driver_package_effect_rows` and its exemption), the send_fn_lowering
  and app-handler fixtures, new
  `Tests/Cases/Effects/route_registration_charges_only_registration.case`. Any
  other file among the 31 that name `TEffectFacts` that the new field forces
  to change is claimed through the orchestrator first.
- Do: `b.default(targets: ...BuildTarget, *, at:)`. c22 per §4.3, keeping a
  user handler's value edges and the two toolchain env reads as ruled, and
  deleting the interim fixture effect declarations.
- Proof: `jet test Compiler --profile cases --filter Build/action_labelled_options` ;
  `jet test Compiler --profile cases --filter Calls/label_only_after_variadic` ;
  `jet test Compiler --profile ui --filter variadic_tail_label_missing` ;
  `jet test Compiler --profile cases --filter Effects/route_registration_charges_only_registration` ;
  `jet test Compiler --profile cases --filter SendFnLowering/app_handlers_lower_to_verified_ir`.

**W-HARNESS: #6839 c61, c64 (rows 40, 42, 43, 58, 66, 70, 76, 180, 187, 209), c65**
- Owns: `Compiler/JetTestKit/Source/Golden.jet`,
  `Compiler/JetTestKit/Source/Steps*.jet` (rows 180, 187 and 209;
  `StepsSessions.jet` released by wave 2), `Compiler/JetTestKit/Tests/NoNix.jet`,
  `Compiler/JetFoundation/Tests/Trace/**`,
  `Compiler/JetIR/Source/BuildCore.jet` (released by wave 1), the fixtures of the
  E2417 and range rows, `Compiler/JetSema/Source/Sema/Expressions/**` except
  `FactReads.jet` (for the unary range fix), `Tests/known-failing.tsv` (sole
  writer this wave; it removes rows only after a passing run, including row 69
  on W-API's run).
- Do: make both Golden.jet changes (:342 and :421-427, §4.4), then a
  collect-all golden sweep for new O0 failures, fixed in this batch. Make the
  unit packages pass, with the fault list taken from the `quick` and
  `packages` runs. Apply D-GATE-RANGE1=A to row 58 (sema plus expectation).
  Migrate the 6 E2417 fixtures to an Error type.
- Proof: `jet test Compiler --profile golden --filter TimeCoreWitnesses` (an
  implicit golden, on every tier) ; `jet test Compiler --profile golden` with
  `--keep-going` (the c65 sweep, heavy, so the orchestrator runs it) ; `jet test Compiler`
  and `jet test Compiler --profile packages` (c61) ; each c64 row by
  `--filter`.

### Orchestrator-only (no worker)

- Ballots: the #6367 c8 tier route (§2.4 (c)) and whether the "api lint
  group" is the ratified 7-rule list. No ballot for #6772 c6: D-EXEC2=A
  settles E2202.
- Verifications: #6772 c6 (cite D-EXEC2 for E2202; the REPL and Debug cases
  for E1802 and E2203); #6367 c6, c9 and c11 with their proofs; mint #6367
  c12's accepted cards.
- Rulings: proofs for #6839 c21 and #6772 c3 now that their lists are lost
  (§4.6). #6839 c24 follows the recorded full re-sweep route.
- Heavy slot, one job at a time: the c3 load sweep and the dev Compiler build
  under load (c5); "5 consecutive full cases suites" (#6772 c8, c9); "the
  golden PASS in 5 full suites in a row" (#6772 c14); "three consecutive full
  collect-all suite runs" (#6772 c7); c12's 50 runs while a full suite runs;
  the #6839 c24 full re-sweep.
- Ordering: #6962 c10 stays behind W-LOAN. #6839 c42 closes only after
  #6962 c10.

## 6. Close gate per wave

The feature proofs above for each wave, plus repo-wide `jet check
--keep-going`, `jet test Tests/Guards` and `jet test
Tests/Guards/DiagnosticRegistry` (a nested guard package), all on that wave's
batch compiler, with zero new failures against the last full-suite baseline
(AGENTS.md "Targeted close gate"). `Compiler/package.jet:108-162` defines no
`guards` test profile (its profiles are quick, golden, ui, cases, registries,
packages, core, fuzz, selfhost, inline_census, perf, sqllogictest, full and
corpora), so the guard packages are run by path.
